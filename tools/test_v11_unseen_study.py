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

from tools import compare_bench_model, v11_unseen_study as study


class DesignTests(unittest.TestCase):
    def test_design_and_controlled_sweeps(self):
        study.check_design()
        self.assertEqual(study.CELLS, study.generate())
        self.assertEqual(hashlib.sha256(json.dumps(study.CELLS, sort_keys=True).encode()).hexdigest(),
                         "bcc6692bf06fdf94dc8acba991e0a8439f01d4fb091c27c956d5330646f74ebe")
        self.assertEqual(study.run_counts(), (32, 111888, 4032))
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
            self.assertEqual((v10["frame_format"], v10["rescue"], v10.get("drain", 0)), ("v10", 1, study.DRAIN))
            for guard in study.GUARDS:
                dense = study.options_for(cell, depth, "dense", (*study.plan8.PREFLIGHT_SETTING, guard))
                self.assertEqual(dense["fixed_guard_us"], dense["fixed_hold_s"] * guard)
                self.assertNotIn("drain", dense)
                self.assertEqual(dense["fixed_launch"], 1)
                self.assertNotIn("fixed_launch", v10 | v11)
                for options in (v10, v11, dense):
                    self.assertEqual((options["queue_depth"], options["count_refused"], options["newest_first"]),
                                     (depth, 1, int(depth > 0)))
                    self.assertEqual(options.get("hold_newest", 0), study.HOLD_NEWEST if depth else 0)
                    self.assertEqual(options["clock_drift_ppm"], 16)
        scenario = (study.ROOT / study.ENGINE_DIR / "scenario.h").read_text()
        self.assertIn("s.firmwareLaunch = rescue == 1 || rescue == 3;", scenario)

    def test_held_sample_follows_the_firmware(self):
        sampler = "void FirmwareRuntime::offerSample(uint64_t now) {\n    if (result == QUEUE_FULL) %s;\n}\n"
        self.assertEqual(study.default_hold_newest(sampler % "holdSample(bytes, 32)"), 1)
        self.assertEqual(study.default_hold_newest(sampler % "skipSample()"), 0)
        self.assertEqual(study.default_hold_newest(sampler % "skipSample();  // not holdSample()"), 0)
        # The sampler before the held sample did not name the full queue.
        self.assertEqual(study.default_hold_newest("void FirmwareRuntime::offerSample(uint64_t now) {\n    if (result != QUEUED) skipSample();\n}\n"), 0)
        with self.assertRaisesRegex(ValueError, "refused sample"):
            study.default_hold_newest("void FirmwareRuntime::other() {}")
        self.assertEqual(study.manifest()["hold_newest"], study.HOLD_NEWEST)
        # The tool that compares firmware and engine describes the same queue.
        with (mock.patch.object(compare_bench_model.subprocess, "run", side_effect=self.keep_scenario),
              self.assertRaises(FileNotFoundError)):
            compare_bench_model.model("engine", (8, 60, 0, 1, 1), 890001, 0, 3600)
        for arm, setting in (("v11", None), ("v10", None), ("dense", (*study.plan8.PREFLIGHT_SETTING, 32))):
            options = study.options_for("N01", study.DEPTHS[1], arm, setting)
            self.assertEqual({key: str(options.get(key, 0)) for key in self.QUEUE},
                             {key: self.scenario.get(key, "0") for key in self.QUEUE})

    def test_drain_follows_the_firmware(self):
        self.assertEqual(study.default_drain("    bool drain = true;    // x\n    drain_ = rules_.drain;\n", ""), 1)
        self.assertEqual(study.default_drain("bool drain = false; // not bool drain = true;", ""), 0)
        self.assertEqual(study.default_drain("bool repeat = true;", "ss::Rules rules;"), 0)
        for rules, link in (("bool drain{true};", ""), ("drain_ = true;", ""), ("bool drain = true;", "rules.drain = false;")):
            with self.subTest(rules=rules, link=link), self.assertRaisesRegex(ValueError, "drains a queue"):
                study.default_drain(rules, link)
        self.assertEqual(study.manifest()["drain"], study.DRAIN)
        # The tool that compares firmware and engine describes the same planner. Its value is written there by hand.
        with (mock.patch.object(compare_bench_model.subprocess, "run", side_effect=self.keep_scenario),
              self.assertRaises(FileNotFoundError)):
            compare_bench_model.model("engine", (8, 60, 0, 1, 1), 890001, 0, 3600)
        for arm, depth in itertools.product(("v11", "v10"), study.DEPTHS):
            self.assertEqual(str(study.options_for("N01", depth, arm).get("drain", 0)), self.scenario.get("drain", "0"))

    QUEUE = ("queue_depth", "newest_first", "count_refused", "hold_newest")

    def keep_scenario(self, command, **_):
        text = Path(command[command.index("--scenario") + 1]).read_text(encoding="ascii")
        self.scenario = dict(line.split("=", 1) for line in text.splitlines())

    def test_dry_run_and_unfrozen_gate(self):
        with (mock.patch.object(study, "simulate") as simulate,
              mock.patch("sys.argv", ["study", "dry-run"]),
              contextlib.redirect_stdout(io.StringIO()) as stdout):
            study.main()
        simulate.assert_not_called()
        self.assertIn("120016 engine calls", stdout.getvalue())
        self.assertIn(f"hold_newest={study.HOLD_NEWEST}", stdout.getvalue())
        self.assertIn(f"drain={study.DRAIN}", stdout.getvalue())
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

    def test_scenarios_as_the_unit_and_count_of_cells(self):
        # v11 is 0.8 times as old in half of each stratum and 1.2 times in the other half. The seeds agree, the scenarios do not.
        rows = {}
        for cell, depth, arm, seed in itertools.product(study.CELLS, study.DEPTHS, study.ARMS, study.EVALUATION_SEEDS):
            values = dict.fromkeys(study.METRICS, .5)
            ratio = .8 if study.JOINT.index(cell[:3]) % 2 else 1.2
            values["age"] = ratio * (1 + seed % 3 / 1000) if arm == "v11" else 1
            rows[cell, depth, arm, seed, None] = {"values": values}
        found = study.summarize(rows)
        self.assertEqual((found["verdict"], found["verdict_over_scenarios"]), ("better", "worse"))
        (entry,) = [row for row in found["over_scenarios"] if (row["depth"], row["baseline"]) == study.PRIMARY[1:3]]
        # Log ratios +-0.202733 around -0.020411: s^2 = 20 * 0.202733^2 / 18, half = 2.100922 * s / sqrt(20).
        self.assertAlmostEqual(entry["interval"][0], .8872, places=3)
        self.assertAlmostEqual(entry["interval"][1], 1.0841, places=3)
        (cells,) = [row for row in found["joint_cells"] if (row["depth"], row["baseline"]) == study.PRIMARY[1:3]]
        self.assertEqual([len(cells[key]) for key in ("v11_younger", "v11_older", "open")], [10, 10, 0])

    def test_projection_uses_the_time_of_each_arm(self):
        def simulate(engine, observer, job, slot):
            slow = job[2] != "dense"
            return {"seconds": 1.2 if slow else .4, "stock_seconds": .6 if slow else .2}
        with tempfile.TemporaryDirectory() as folder, contextlib.closing(sqlite3.connect(":memory:")) as db:
            run = study.Study(Path(folder), db, 4)
            db.execute("CREATE TABLE runs (job TEXT PRIMARY KEY, data TEXT NOT NULL)")
            with (mock.patch.object(study, "simulate", simulate), contextlib.redirect_stdout(io.StringIO())):
                need = run.preflight()
        # Tuning runs only the calendar. A slow first run of v11 must not refuse the study.
        self.assertAlmostEqual(need, 1.25 * (111888 * .25 + 1344 * (1.2 + 1.2 + .4) + 2 * 4032 * .05) / 4 + 300)
        self.assertLess(need, study.BUDGET_S)

    def test_each_calendar_search_can_give_the_winner(self):
        self.assertEqual(study.SEARCHES[:2], tuple((study.plan8.SETTINGS, guard) for guard in study.GUARDS))  # Plan 8 stays whole.
        for best in ((*study.plan8.SETTINGS[7], 32), (*study.plan8.SETTINGS[170], 200), (*study.LONG_HOLDS[100], 32)):
            jobs = set()

            def run(found):
                rows = {job: {"values": {"age": 1 if job[4] == best else 2}} for job in found}
                jobs.update(rows)
                return rows
            with mock.patch.object(study, "CELLS", {"N01": study.CELLS["N01"]}):
                tuned = study.Study(Path("unused"), None, 1)
                with mock.patch.object(tuned, "run", run):
                    winners, _ = tuned.tune()
                self.assertEqual(len(jobs), study.run_counts()[1])
            self.assertEqual(winners, {("N01", depth): best for depth in study.DEPTHS})

    def test_manifest_rejects_changed_design_without_overwriting(self):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "manifest.json"
            study.publish(path, {"design": 1}, frozen=True)
            with self.assertRaisesRegex(ValueError, "differs from"):
                study.publish(path, {"design": 2}, frozen=True)
            self.assertEqual(json.loads(path.read_text()), {"design": 1})

    def test_fresh_study_builds_both_engines_before_recording_identity(self):
        with tempfile.TemporaryDirectory() as folder:
            out = Path(folder).resolve()
            (out / "build").mkdir()
            for name in ("engine", "observer"):
                (out / "build" / name).write_bytes(b"stale")

            def build(path):
                for name in ("engine", "observer"):
                    (path / name).write_bytes(b"built from checked source")

            args = ["study", "preflight", "--out", str(out)]
            with (mock.patch.object(study.v9_study, "git", return_value=""),
                  mock.patch.object(study, "build", side_effect=build) as builder,
                  mock.patch.object(study.Study, "preflight"),
                  mock.patch("sys.argv", args)):
                study.main()
                study.main()
                for name in ("engine", "observer"):
                    self.assertEqual((out / "build" / name).read_bytes(), b"built from checked source")
                builder.assert_called_once_with(out / "build")
                observer = out / "build" / "observer"
                observer.write_bytes(b"changed after identity")
                with self.assertRaisesRegex(SystemExit, "original clean commit, manifest and binaries"):
                    study.main()
                observer.unlink()
                with self.assertRaisesRegex(SystemExit, "original binaries"):
                    study.main()
                builder.assert_called_once_with(out / "build")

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
                with mock.patch.object(study, "build"):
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
