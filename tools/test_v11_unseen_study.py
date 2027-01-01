# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
from concurrent.futures import ThreadPoolExecutor
import contextlib
import hashlib
import io
import itertools
import json
import os
from pathlib import Path
import sqlite3
import subprocess
import sys
import tempfile
import threading
import time
import unittest
from unittest import mock

from tools import compare_bench_model, v11_unseen_study as study


class DesignTests(unittest.TestCase):
    def test_design_and_controlled_sweeps(self):
        study.check_design()
        self.assertEqual(study.CELLS, study.generate())
        self.assertEqual(hashlib.sha256(json.dumps(study.CELLS, sort_keys=True).encode()).hexdigest(),
                         "bcc6692bf06fdf94dc8acba991e0a8439f01d4fb091c27c956d5330646f74ebe")
        self.assertEqual(study.run_counts(), (48, 223776, 4032))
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
            for guard, airtime in itertools.product(study.GUARDS, (0, 1)):
                dense = study.options_for(cell, depth, "dense", (*study.plan8.PREFLIGHT_SETTING, guard, airtime))
                self.assertEqual(dense["fixed_guard_us"], dense["fixed_hold_s"] * guard)
                self.assertNotIn("drain", dense)
                self.assertEqual((dense["fixed_launch"], dense.get("fixed_airtime", 0)), (1, airtime))
                self.assertFalse({"fixed_launch", "fixed_airtime"} & (v10 | v11).keys())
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
        for arm, setting in (("v11", None), ("v10", None), ("dense", (*study.plan8.PREFLIGHT_SETTING, 32, 0))):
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
        self.assertIn("231936 engine calls", stdout.getvalue())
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
            return {"seconds": 1.2 if slow else .4, "stock_seconds": .6 if slow else .1}
        with tempfile.TemporaryDirectory() as folder, contextlib.closing(sqlite3.connect(":memory:")) as db:
            run = study.Study(Path(folder), db, 4)
            db.execute("CREATE TABLE runs (job TEXT PRIMARY KEY, data TEXT NOT NULL)")
            with (mock.patch.object(study, "simulate", simulate), contextlib.redirect_stdout(io.StringIO())):
                need = run.preflight()
        # Tuning runs only the calendar. A slow first run of v11 must not refuse the study.
        self.assertAlmostEqual(need, 1.25 * (223776 * .15 + 1344 * (1.2 + 1.2 + .4) + 2 * 4032 * .05) / 4 + 300)
        self.assertLess(need, study.BUDGET_S)

    def test_each_calendar_search_can_give_the_winner(self):
        self.assertEqual(study.SEARCHES[:2], tuple((study.plan8.SETTINGS, guard, 0) for guard in study.GUARDS))  # Plan 8 stays whole.
        for setting, airtime in itertools.product(((*study.plan8.SETTINGS[7], 32), (*study.plan8.SETTINGS[170], 200), (*study.LONG_HOLDS[100], 32)), (0, 1)):
            best = (*setting, airtime)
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
            for name in study.binary_names():
                (out / "build" / name).write_bytes(b"stale")

            def build(path):
                for name in study.binary_names():
                    (path / name).write_bytes(b"built from checked source")

            args = ["study", "preflight", "--out", str(out)]
            with (mock.patch.object(study.v9_study, "git", return_value=""),
                  mock.patch.object(study, "tree", return_value={"files": {}}),
                  mock.patch.object(study, "build", side_effect=build) as builder,
                  mock.patch.object(study.Study, "preflight"),
                  mock.patch("sys.argv", args)):
                study.main()
                study.main()
                for name in study.binary_names():
                    self.assertEqual((out / "build" / name).read_bytes(), b"built from checked source")
                builder.assert_called_once_with(out / "build")
                observer = out / "build" / study.binary_names()[1]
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
                self.enterContext(mock.patch.object(study, "tree", return_value={"files": {}}))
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


@contextlib.contextmanager
def small_study():
    """Two cells, one setting for each search and three evaluation seeds. The seeds are development seeds."""
    settings = (study.plan8.PREFLIGHT_SETTING,)
    with contextlib.ExitStack() as stack:
        for name, value in {
            "CELLS": {cell: study.CELLS[cell] for cell in ("N01", "N02", "N11", "N12")}, "JOINT": ("N01", "N02", "N11", "N12"),
            "SEARCHES": ((settings, 32, 0), (settings, 200, 1)), "STAGES": ((1, 1), (2, 1)),
            "PREFLIGHT_SEEDS": range(895931, 895932), "TUNING_SEEDS": range(895932, 895934),
            "EVALUATION_SEEDS": range(895934, 895937), "FROZEN_ENGINE_COMMIT": "frozen",
        }.items():
            stack.enter_context(mock.patch.object(study, name, value))
        stack.enter_context(mock.patch.object(study, "check_design"))
        stack.enter_context(mock.patch.object(
            study, "preflight_jobs", lambda: (("N01", 0, arm, 895931, (*settings[0], 32, 0) if arm == "dense" else None) for arm in study.ARMS)))
        yield


class OneRunTests(unittest.TestCase):
    """The study can run once. Its tool must keep what it has and must not accept what it did not make."""

    def setUp(self):
        self.enterContext(small_study())
        self.out = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve() / "study"
        self.tree = {"commit": "head", "python": "3", "files": {"src/a.h": "1"}}
        self.enterContext(mock.patch.object(study, "tree", lambda: json.loads(json.dumps(self.tree))))
        self.enterContext(mock.patch.object(study.v9_study, "git", return_value=""))
        self.build = self.enterContext(mock.patch.object(study, "build", side_effect=self.write_binaries))
        self.simulate = self.enterContext(mock.patch.object(study, "simulate", side_effect=self.record))
        self.enterContext(mock.patch.object(study.signal, "signal"))

    @staticmethod
    def write_binaries(folder):
        folder.mkdir(exist_ok=True)
        for name in study.binary_names():
            (folder / name).write_bytes(name.encode())

    @staticmethod
    def record(engine, observer, job, slot):
        cell, depth, arm, seed, setting = job
        found = {"seconds": .01, "stock_seconds": .005, "values": {"age": 1.5}}
        if seed in study.EVALUATION_SEEDS:
            values = dict.fromkeys(study.METRICS, .5) | {"age": 1 + seed % 5 / 100 + (arm == "v11") / 10}
            found |= {"values": values, "scenario_hash": study.scenario_hash(study.options_for(cell, depth, arm, setting))}
        return found

    def main(self, stage="evaluation"):
        """Return the text of a passed run or raise its exit."""
        with (mock.patch("sys.argv", ["study", stage, "--out", str(self.out)]),
              contextlib.redirect_stdout(io.StringIO()) as stdout, contextlib.redirect_stderr(io.StringIO())):
            study.main()
        return stdout.getvalue()

    def refused(self, message, stage="evaluation"):
        with self.assertRaisesRegex(SystemExit, message):
            self.main(stage)

    def change(self, statement, *values):
        with contextlib.closing(sqlite3.connect(self.out / "runs.sqlite")) as db, db:
            self.assertGreater(db.execute(statement, values).rowcount, 0)

    def count(self, table):
        with contextlib.closing(sqlite3.connect(self.out / "runs.sqlite")) as db:
            return db.execute(f"SELECT COUNT(*) FROM {table}").fetchone()[0]

    def test_complete_study_is_made_again_from_its_rows(self):
        self.assertIn("Complete: 72 evaluation runs", self.main())
        saved = (self.out / "results.json").read_bytes()
        self.simulate.reset_mock()
        self.assertIn("Already complete and checked again: 72", self.main())
        self.simulate.assert_not_called()
        self.assertEqual((self.out / "results.json").read_bytes(), saved)
        self.build.assert_called_once()

    def test_results_that_do_not_follow_from_the_rows_are_refused(self):
        self.main()
        path = self.out / "results.json"
        good = path.read_text()
        for key, value in (("verdict", "better"), ("evaluation_runs", 71), ("settings_sha256", "0"), ("identity", {}), ("extra", 1)):
            with self.subTest(key=key):
                path.write_text(study.json_text(json.loads(good) | {key: value}))
                self.refused("results.json differs")
        path.write_text("{}")
        self.refused("results.json differs")
        path.write_text(good)
        self.main()
        settings = self.out / "settings.json"
        text = settings.read_text()
        settings.write_text(text.replace("7680", "7681") + " ")
        self.refused("settings.json differs")
        settings.unlink()
        self.refused("settings.json is missing")
        settings.write_text(text)
        self.change("DELETE FROM runs WHERE job LIKE '%895935, null]'")
        self.refused("evaluation rows")

    def test_empty_results_over_a_preflight_are_refused(self):
        self.main("preflight")
        (self.out / "results.json").write_text("{}")
        self.refused("lacks", "preflight")

    def test_results_without_a_database_stop_before_the_build(self):
        self.out.mkdir()
        for name in ("results.json", "settings.json", "failures.txt"):
            with self.subTest(name=name):
                (self.out / name).write_text("{}")
                self.refused(name)
                (self.out / name).unlink()
                (self.out / "runs.sqlite").unlink(missing_ok=True)
        self.build.assert_not_called()

    def test_evaluation_rows_must_have_the_winning_setting(self):
        self.main()
        (self.out / "results.json").unlink()
        with contextlib.closing(sqlite3.connect(self.out / "runs.sqlite")) as db:
            key, data = db.execute("SELECT job, data FROM runs WHERE job LIKE '[\"N01\", 8, \"dense\", 895934%'").fetchone()
        job = json.loads(key)
        job[4][0] = 15
        # An extra row, then a wrong key alone, then the right key with a run of another scenario.
        self.change("INSERT INTO runs VALUES (?, ?)", json.dumps(job), data)
        self.refused("not those of the winning")
        self.change("DELETE FROM runs WHERE job = ?", json.dumps(job))
        other = json.loads(data) | {"scenario_hash": study.scenario_hash(study.options_for(*job[:3], job[4]))}
        self.change("UPDATE runs SET data = ? WHERE job = ?", json.dumps(other), key)
        self.refused("another scenario")
        self.assertFalse((self.out / "results.json").exists())
        self.change("UPDATE runs SET data = ? WHERE job = ?", data, key)
        self.main()

    def test_scenario_hash_is_that_of_the_engine(self):
        self.assertEqual(study.scenario_hash({}), "cbf29ce484222325")
        with mock.patch.object(study, "scenario_text", return_value="foobar"):  # Published FNV-1a test value.
            self.assertEqual(study.scenario_hash({}), "85944171f73967e8")
        source = (study.ROOT / study.ENGINE_DIR / "scenario.h").read_text()
        self.assertIn("for (const unsigned char byte : raw) hash = (hash ^ byte) * 1099511628211ull;", source)

    def test_engine_receives_the_bytes_used_to_hash_the_scenario(self):
        options = {"clients": 1, "trace": 1}

        def run(_slot, command, **_options):
            path = command[command.index("--scenario") + 1]
            self.assertEqual(path.read_bytes(), b"clients=1\ntrace=1\n")
            return (1, "", "", 0.0) if os.name == "nt" else (1, "", "")

        runner = "run_windows" if os.name == "nt" else "locked"
        with mock.patch.object(study, runner, side_effect=run), self.assertRaisesRegex(ValueError, "Engine exited with code 1"):
            study.invoke(Path("engine"), options, "v11", 1, 1)

    def test_first_failure_keeps_the_runs_beside_it(self):
        self.main("preflight")
        self.change("DELETE FROM runs")
        jobs = list(itertools.islice(study.evaluation_jobs(dict.fromkeys(itertools.product(study.CELLS, study.DEPTHS), (0,) * 8)), 9))
        together = threading.Barrier(4)

        def simulate(engine, observer, job, slot):
            together.wait(10)
            if slot > 2:
                time.sleep(.3)  # They end after the failures.
                return self.record(engine, observer, job, slot)
            raise (ValueError("Engine exited with code 7") if slot == 1 else TypeError("private detail"))
        with contextlib.closing(sqlite3.connect(self.out / "runs.sqlite")) as db:
            run = study.Study(self.out, db, 4)
            with mock.patch.object(study, "simulate", side_effect=simulate) as called, self.assertRaises(ValueError) as caught:
                run.run(jobs)
            self.assertEqual(called.call_count, 4)
            self.assertEqual(run.failed_attempts(), 2)
        self.assertEqual((self.count("runs"), self.count("failures")), (2, 2))
        log = (self.out / "failures.txt").read_text()
        for text in (log, str(caught.exception)):
            self.assertIn("Engine exited with code 7", text)
            self.assertIn("TypeError", text)
            self.assertNotIn("private", text)
        self.assertEqual(len(log.splitlines()), 2)
        self.assertIn(json.dumps(jobs[0]), log)

    def test_full_database_leaves_the_text_and_resumes(self):
        self.main("preflight")
        connect = sqlite3.connect

        def small(path, **options):
            db = connect(path, **options)
            db.execute(f"PRAGMA max_page_count = {db.execute('PRAGMA page_count').fetchone()[0] + 2}")
            return db
        with mock.patch.object(study.sqlite3, "connect", small):
            self.refused("not saved, OperationalError")
        self.assertIn("not saved", (self.out / "failures.txt").read_text())
        before = self.count("runs")
        self.assertGreater(before, 3)
        self.main()
        self.assertGreaterEqual(json.loads((self.out / "results.json").read_text())["failed_attempts"], 1)

    def test_low_space_stops_in_order(self):
        usage = mock.Mock(free=study.START_FREE_BYTES - 1)
        with mock.patch.object(study.shutil, "disk_usage", return_value=usage):
            self.refused("Less than 1024 MiB free in the output folder. Nothing was started")
            self.build.assert_not_called()
            usage.free += 1
            self.main("preflight")

            def fill(*arguments):
                usage.free = study.STOP_FREE_BYTES - 1
                return self.record(*arguments)
            self.simulate.side_effect = fill
            before = self.count("runs")
            self.refused("Less than 256 MiB free.*finished run is saved")
        self.assertIn(self.count("runs") - before, range(1, 5))
        self.assertEqual(self.count("failures"), 0)
        self.simulate.side_effect = self.record
        self.main()

    def test_changed_tree_is_named_at_each_check(self):
        self.main("preflight")
        for key, value in (("commit", "other"), ("python", "4"), ("files", {"src/a.h": "2"}), ("files", {"src/a.h": "1", "src/b.h": "1"})):
            with self.subTest(key=key, value=value), mock.patch.dict(self.tree, {key: value}):
                self.refused("src/[ab].h" if key == "files" else key, "preflight")

        def simulate(engine, observer, job, slot):
            if job[3] in study.EVALUATION_SEEDS:
                self.tree["files"]["src/a.h"] = "2"
            return self.record(engine, observer, job, slot)
        self.simulate.side_effect = simulate
        self.refused("Changed: src/a.h")
        self.assertFalse((self.out / "results.json").exists())
        self.tree["files"]["src/a.h"] = "1"
        self.simulate.reset_mock()
        self.main()
        self.simulate.assert_not_called()

    def test_rows_without_their_identity_are_refused(self):
        self.main("preflight")
        self.build.reset_mock()
        self.change("DELETE FROM identity")
        self.tree["commit"] = "other"
        self.refused("rows without the identity")
        self.change("DELETE FROM runs")
        self.change("INSERT INTO failures VALUES ('a', 'b')")
        self.refused("rows without the identity")
        self.build.assert_not_called()

    def test_impossible_values_are_refused(self):
        self.main()
        (self.out / "results.json").unlink()
        with contextlib.closing(sqlite3.connect(self.out / "runs.sqlite")) as db:
            rows = [db.execute("SELECT job, data FROM runs WHERE job LIKE ?", (f'["N01", 8, "dense", {seed}%',)).fetchone()
                    for seed in (895932, 895934)]
        for (key, data), name, value in ((rows[0], "age", 0), (rows[0], "age", float("nan")), (rows[1], "age", -1), (rows[1], "age", "1"),
                                         (rows[1], "delivery_share", 2), (rows[1], "delivery_share", None), (rows[1], "over_two_periods", 1.1)):
            with self.subTest(name=name, value=value):
                bad = json.loads(data)
                bad["values"][name] = value
                self.change("UPDATE runs SET data = ? WHERE job = ?", json.dumps(bad), key)
                self.refused("not possible")
                self.change("UPDATE runs SET data = ? WHERE job = ?", data, key)
        job = tuple(json.loads(rows[1][0]))
        study.check_row(job, json.loads(rows[1][1]) | {"values": dict.fromkeys(study.METRICS, .5) | {"delivery_age_s": None}})
        # A new run with such a value is a failed run and not a row.
        self.change("DELETE FROM runs WHERE job = ?", rows[1][0])
        before = self.count("runs")
        self.simulate.side_effect = lambda *a: self.record(*a) | {"values": dict.fromkeys(study.METRICS, 2)}
        self.refused("not possible")
        self.assertEqual((self.count("runs"), self.count("failures")), (before, 1))

    def test_row_of_another_binary_is_not_saved(self):
        self.main("preflight")
        before = self.count("runs")

        def swap(*arguments):
            (self.out / "build" / study.binary_names()[0]).write_bytes(b"other")
            return self.record(*arguments)
        self.simulate.side_effect = swap
        self.refused("not saved, a binary changed")
        self.assertEqual(self.count("runs"), before)
        self.write_binaries(self.out / "build")
        self.simulate.side_effect = self.record
        self.main()

    def test_output_folder_must_survive_a_build(self):
        for place in (".pio/build/x", ".pio/libdeps", ".PIO/Build"):
            self.out = study.ROOT / place
            with self.subTest(place=place), mock.patch.object(Path, "mkdir") as mkdir:
                self.refused("firmware build can delete")
                mkdir.assert_not_called()
        study.check_place(Path("/home/build/plan9"))

    def test_lost_lock_is_no_failure(self):
        if os.name == "nt":
            attempted = threading.Event()
            lock = study.study_lock

            @contextlib.contextmanager
            def watch(path):
                with lock(path) as acquired:
                    if not acquired:
                        attempted.set()
                    yield acquired

            with (tempfile.TemporaryDirectory() as folder, ThreadPoolExecutor(1) as pool,
                  mock.patch.object(study.tempfile, "gettempdir", return_value=folder),
                  mock.patch.object(study, "study_lock", watch)):
                path = Path(folder) / "adaptive-lora-heavy1.lock"
                with lock(path) as acquired:
                    self.assertTrue(acquired)
                    result = pool.submit(study.locked, 1, [sys.executable, "-c", "print('ran')"])
                    self.assertTrue(attempted.wait(5))
                    self.assertFalse(result.done())
                self.assertEqual(result.result(timeout=10), (0, "ran\n", ""))
                self.assertEqual(study.locked(1, [sys.executable, "-c", "raise SystemExit(3)"])[0], 3)
            return
        with tempfile.TemporaryDirectory() as folder:
            mark = Path(folder) / "mark"
            busy = ["sh", "-c", f'test -e "{mark}" || {{ touch "{mark}"; echo busy >&2; exit {study.LOCK_LOST}; }}; exec "$@"', "sh"]
            with (mock.patch.object(study, "heavy", return_value=busy), contextlib.redirect_stdout(io.StringIO()) as stdout):
                self.assertEqual(study.locked(1, ["echo", "ran"]), (0, "ran\n", ""))
                self.assertEqual(study.locked(1, ["sh", "-c", "exit 3"])[0], 3)
            self.assertEqual(stdout.getvalue().count("busy"), 1)

    def test_text_names_open_cells_above_one(self):
        rows = [{"subset": cell, "depth": 8, "baseline": "dense", "metric": "age", "family": "bonferroni", "estimate": value}
                for cell, value in (("N01", 1.25), ("N02", .9))]
        rows.append({"subset": "joint", "depth": 8, "baseline": "dense", "metric": "age", "family": "primary",
                     "estimate": 1.01, "interval": [.9, 1.1]})
        text = study.describe({
            "comparisons": rows, "verdict": "worse", "verdict_over_scenarios": "worse", "failed_attempts": 0,
            "joint_cells": [{"depth": 8, "baseline": "dense", "v11_younger": [], "v11_older": [], "open": ["N01", "N02"]}]})
        self.assertIn("open: N01, N02\n  open with a ratio above 1: N01 1.2500\n", text)


class TreeTests(unittest.TestCase):
    def test_tree_holds_all_inputs_and_refuses_files_outside_git(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder).resolve()
            for name in (study.PLAN, "src/a.cpp", "include/a.h", "tools/experiments/engine/e.h", "tools/run.py"):
                (root / name).parent.mkdir(parents=True, exist_ok=True)
                (root / name).write_text(name)

            def git(*arguments):
                return subprocess.check_output(["git", "-C", root, "-c", "user.name=t", "-c", "user.email=t@example.invalid",
                                                *arguments], text=True).strip()
            git("init", "-q")
            (root / ".gitignore").write_text("*.h\n")
            git("add", "-f", ".")
            git("commit", "-qm", "x")
            with (mock.patch.object(study, "ROOT", root), mock.patch.object(study, "MODULES", (root / "tools/run.py",)),
                  mock.patch.object(study.v9_study, "git", git)):
                first = study.tree()
                self.assertEqual(set(first["files"]), {study.PLAN, "src/a.cpp", "include/a.h", "tools/experiments/engine/e.h", "tools/run.py"})
                (root / "tools/run.py").write_text("changed")
                self.assertNotEqual(study.tree(), first)
                (root / "src/.DS_Store").write_text("")
                (root / "include/__pycache__").mkdir()
                (root / "include/__pycache__/a.pyc").write_text("")
                self.assertEqual(study.tree()["files"].keys(), first["files"].keys())
                (root / "include/hidden.h").write_text("")  # Git ignores it, the compiler does not.
                with self.assertRaisesRegex(ValueError, "not in Git.*include/hidden.h"):
                    study.tree()
        used = {path.relative_to(study.ROOT).as_posix() for path in study.MODULES}
        self.assertLessEqual({"tools/v11_unseen_study.py", "tools/v10_joint_study.py", "tools/experiments/stats.py"}, used)


if __name__ == "__main__":
    unittest.main()
