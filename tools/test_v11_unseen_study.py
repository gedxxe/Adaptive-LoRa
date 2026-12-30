# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
import contextlib
import hashlib
import io
import itertools
import json
from pathlib import Path
import sqlite3
import tempfile
import unittest
from unittest import mock

from tools import v11_unseen_study as study


class DesignTests(unittest.TestCase):
    def test_design_and_controlled_sweeps(self):
        study.check_design()
        self.assertEqual(study.CELLS, study.generate())
        self.assertEqual(hashlib.sha256(json.dumps(study.CELLS, sort_keys=True).encode()).hexdigest(),
                         "bcc6692bf06fdf94dc8acba991e0a8439f01d4fb091c27c956d5330646f74ebe")
        self.assertEqual(study.run_counts(), (32, 73920, 4032))
        self.assertEqual(sum(study.CELLS[cell]["ppm"] < 10000 for cell in study.JOINT), 10)
        self.assertEqual(study.CELLS["N11"]["ppm"], 10000)
        for anchor, cells in study.SWEEPS.items():
            for cell, weak in zip(cells, study.SHARES, strict=True):
                self.assertEqual(study.CELLS[cell], study.CELLS[anchor] | {"weak": weak})

    def test_launch_and_queue_invariants(self):
        for cell, depth in itertools.product(study.CELLS, study.DEPTHS):
            v10 = study.options_for(cell, depth, "v10")
            v11 = study.options_for(cell, depth, "v11")
            self.assertEqual(v11, v10 | {"rescue": 3})
            self.assertEqual((v10["frame_format"], v10["rescue"]), ("v10", 1))
            for guard in study.GUARDS:
                dense = study.options_for(cell, depth, "dense", (*study.plan8.PREFLIGHT_SETTING, guard))
                self.assertEqual(dense["fixed_guard_us"], dense["fixed_hold_s"] * guard)
                for options in (v10, v11, dense):
                    self.assertEqual((options["queue_depth"], options["count_refused"], options["newest_first"]),
                                     (depth, 1, int(depth > 0)))
                    self.assertEqual(options["clock_drift_ppm"], 16)
        scenario = (study.ROOT / study.ENGINE_DIR / "scenario.h").read_text()
        self.assertIn("s.firmwareLaunch = rescue == 1 || rescue == 3;", scenario)

    def test_dry_run_and_unfrozen_gate(self):
        with (mock.patch.object(study, "simulate") as simulate,
              mock.patch("sys.argv", ["study", "dry-run"]),
              contextlib.redirect_stdout(io.StringIO()) as stdout):
            study.main()
        simulate.assert_not_called()
        self.assertIn("82048 engine calls", stdout.getvalue())
        if study.FROZEN_ENGINE_COMMIT is None:
            with (mock.patch("sys.argv", ["study", "evaluation", "--out", "unused"]),
                  contextlib.redirect_stderr(io.StringIO()) as stderr,
                  self.assertRaises(SystemExit)):
                study.main()
            self.assertIn("engine freeze", stderr.getvalue())


class ReportingTests(unittest.TestCase):
    @staticmethod
    def reports():
        return (
            {"generated": "5", "delivered_distinct": "2"},
            {"powered_age_norm": "1.5", "over_two_periods": "0.125"},
            [{"powered_age_s": "10", "period_s": "10", "delivered": "1"},
             {"powered_age_s": "20", "period_s": "10", "delivered": "1"}],
        )

    def test_metrics_use_generated_denominator_and_acceptance_ages(self):
        values = study.metrics(self.reports(), ["10", "20"])
        self.assertEqual([values[key] for key in study.METRICS], [1.5, 2, 2, 1, .4, 15, .125])
        with self.assertRaisesRegex(ValueError, "accepted count"):
            study.metrics(self.reports(), ["10"])

    def test_preflight_discards_ages_and_compares_observer(self):
        reports = self.reports()
        job = next(study.preflight_jobs())
        with mock.patch.object(study, "invoke", side_effect=((reports, [], .03), (reports, ["10", "20"], .04))):
            self.assertEqual(study.simulate("engine", "observer", job, 1).keys(), {"seconds", "stock_seconds"})
        with mock.patch.object(study, "invoke", side_effect=((reports, [], .03), (reports[:2], ["10", "20"], .04))):
            with self.assertRaisesRegex(ValueError, "Observer changed"):
                study.simulate("engine", "observer", job, 1)

    def test_all_results_are_reported_with_one_primary(self):
        rows = {}
        for cell, depth, arm, seed in itertools.product(study.CELLS, study.DEPTHS, study.ARMS, study.EVALUATION_SEEDS):
            values = dict.fromkeys(study.METRICS, .5)
            values["age"] = {"v11": 1.04, "dense": 1, "v10": 2}[arm]
            if arm == "dense":
                values["delivery_age_s"] = None
            rows[cell, depth, arm, seed, None] = {"values": values}
        found = study.summarize(rows)
        self.assertEqual(found["secondary_family_size"], 867)
        self.assertEqual(found["verdict"], "level")
        (headline,) = [row for row in found["comparisons"] if row["family"] == "primary"]
        self.assertAlmostEqual(headline["estimate"], 1.04)
        self.assertEqual(headline["depth"], study.DEPTHS[1])
        self.assertTrue(any(row["interval"] is None for row in found["comparisons"]))
        rows.popitem()
        with self.assertRaisesRegex(ValueError, "exactly one row"):
            study.summarize(rows)
        self.assertEqual([study.decision(value) for value in (.99, 1, 1.05, 1.051)],
                         ["better", "level", "level", "worse"])

    def test_manifest_rejects_changed_design_without_overwriting(self):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "manifest.json"
            study.publish(path, {"design": 1}, frozen=True)
            with self.assertRaisesRegex(ValueError, "differs from"):
                study.publish(path, {"design": 2}, frozen=True)
            self.assertEqual(json.loads(path.read_text()), {"design": 1})

    def test_failed_run_leaves_completed_rows_for_resume(self):
        first, second = itertools.islice(study.preflight_jobs(), 2)
        record = {"seconds": .01, "stock_seconds": .005}
        with tempfile.TemporaryDirectory() as folder:
            db_path = Path(folder) / "runs.sqlite"
            with contextlib.closing(sqlite3.connect(db_path)) as db:
                run = study.Study(Path(folder), db, 1)
                for path in (run.engine, run.observer):
                    path.parent.mkdir(exist_ok=True)
                    path.write_bytes(b"fake binary")
                (run.out / "manifest.json").write_bytes(b"fake manifest")
                run.identify()
                with (mock.patch.object(study, "simulate", side_effect=(record, ValueError("fake engine failure"))),
                      self.assertRaisesRegex(ValueError, "study incomplete")):
                    run.run([first, second])
            with contextlib.closing(sqlite3.connect(db_path)) as db:
                run = study.Study(Path(folder), db, 1)
                run.identify()
                with mock.patch.object(study, "simulate", return_value=record) as simulate:
                    self.assertEqual(run.run([first, second]), {first: record, second: record})
                simulate.assert_called_once_with(run.engine, run.observer, second, 1)
                self.assertEqual(db.execute("SELECT COUNT(*) FROM failures").fetchone()[0], 1)


if __name__ == "__main__":
    unittest.main()
