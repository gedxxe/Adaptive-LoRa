# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
import contextlib
import io
import json
import math
import os
from pathlib import Path
import statistics
import tempfile
import time
import unittest
from unittest import mock

from tools import v10_joint_study as study, v10_study as plan7


# The table of the plan: N, fast, slow, share, ppm, Q, W, J, B, C.
TABLE = """
128 105 360 54 3500 14 9 4 2 0
48 45 1260 25 6000 12 5 2 3 0
96 55 1260 49 6000 5 10 9 15 0
80 85 720 17 3500 4 7 7 9 0
80 45 360 58 3500 4 9 4 11 0
96 85 840 45 6000 11 12 7 22 6
32 70 540 16 3500 10 7 1 2 4
112 70 540 77 25000 10 15 3 16 4
112 105 1260 45 13000 8 2 2 8 9
96 105 1260 79 35000 1 10 4 7 5
128 70 360 43 25000 2 15 2 18 0
128 85 840 79 8500 6 2 3 4 0
64 70 1260 73 35000 14 15 1 16 0
128 70 1260 82 8500 4 13 9 15 0
128 105 360 44 8500 3 5 9 3 0
64 105 1080 61 13000 10 15 5 14 5
64 45 360 18 35000 2 9 8 6 7
64 55 540 32 25000 2 2 9 10 4
64 70 1260 32 35000 12 10 5 21 4
128 70 1080 30 8500 7 13 10 12 8
"""
IDENTITY = {"mode": "test"}


def outcome(job):
    """A made-up age that depends on the job only. The first settings of the grid are the best."""
    cell, arm, seed, setting = job
    noise = int(study.sha256(study.compact(job))[:6], 16) / 16 ** 6
    place = study.SETTINGS.index(setting) if setting in study.SETTINGS else 0
    return 1 + 0.1 * noise + place / 100


def fake_simulate(_, job):
    values = dict.fromkeys(plan7.FIELDS, 0.25) | {"age": outcome(job)}
    return {"job": job, "seconds": 0.01} | ({} if job[2] in study.PREFLIGHT_SEEDS else {"values": values})


class Direct(study.Supervisor):
    """Runs the jobs in this process. `stop_after` ends it like a killed session."""
    stop_after = math.inf

    def run(self, name, jobs, chunk):
        with self.rows_file.open("a", encoding="ascii") as stream:
            for job in dict.fromkeys(jobs):
                if job not in self.rows:
                    if len(self.rows) >= self.stop_after:
                        raise KeyboardInterrupt
                    self.rows[job] = fake_simulate(None, job)
                    stream.write(study.compact(self.rows[job]) + "\n")


class Manifest(unittest.TestCase):
    def test_generator_gives_the_table_of_the_plan(self):
        rows = [tuple(map(int, line.split())) for line in TABLE.split("\n") if line]
        self.assertEqual([tuple(row.values())[1:] for row in study.generate()], rows)
        self.assertEqual(list(study.PROFILES), [f"P{n:02}" for n in range(1, 21)])
        self.assertEqual([[study.PROFILES[p]["capture"] > 0 for p in stratum] for stratum in study.STRATA],
                         [[False] * 5, [True] * 5] * 2)

    def test_the_plan_prints_the_same_table(self):
        text = (study.ROOT / "tools/experiments/configs/STUDY_PLANS.md").read_text(encoding="utf-8")
        section = text.split("## Iteration 094, plan 8", 1)[1].split("\n## ", 1)[0]
        rows = [line.strip("| ").replace(" ", "").split("|") for line in section.splitlines() if line.startswith(("| P0", "| P1", "| P2"))]
        self.assertEqual(rows, [list(map(str, row.values())) for row in study.generate()])

    def test_options_are_those_of_plan_7_with_the_new_cells(self):
        with mock.patch.dict(plan7.CELLS, study.CELLS):
            for cell in ("P01-L0", "P20-L1"):
                self.assertEqual(study.options_for(cell, "v10"), plan7.options_for(cell, "v10"))
                for setting in study.SETTINGS:
                    self.assertEqual(study.options_for(cell, "dense", setting),
                                     plan7.options_for(cell, "dense", study.plan7_setting(setting)))
        options = study.options_for("P20-L1", "dense", (4, 2, 0.75, 0.5, 240, 60))
        expected = {"clients": 128, "period_mix": "two_class:70:1080:0.3", "model_duty_ppm": 8500, "threshold_shift_db": 1.75,
                    "link_dynamics": "random_walk:1.3", "interference_share": 0.1, "interference_capture_db": 8, "control_loss": 0.12,
                    "length_loss": 1, "fixed_repeats": 4, "fixed_link_step": 2, "fixed_weight": 0.75, "fixed_slot_weight": 0.5,
                    "fixed_hold_s": 240, "fixed_sync_s": 60, "fixed_guard_us": 48000, "fixed_dense": 1}
        self.assertEqual(options, options | expected)
        self.assertNotIn("newest_first", options)

    def test_settings_and_counts(self):
        self.assertEqual((len(study.GRID), len(study.SETTINGS), len(set(study.SETTINGS))), (160, 184, 184))
        self.assertEqual(study.compact((4, 3, 0.75, 0.25, 30, 120)), "[4,3,0.75,0.25,30,120]")
        self.assertEqual(study.SETTINGS[160], (4, 3, 0.75, 0.25, 30, 120))
        self.assertEqual(study.remaining_runs({}), {"v10": 960, "dense": 26400 + 960})
        self.assertEqual(len(study.preflight_jobs()), 16)
        self.assertEqual({(job[0][:3], job[2]) for job in study.preflight_jobs()},
                         {("P01", 734108100), ("P08", 734108101), ("P11", 734108102), ("P20", 734108103)})

    def test_manifest_checks(self):
        study.check_manifest()
        with mock.patch.dict(study.CELLS, {"P01-L0": plan7.CELLS["64-1-thr3"]}), self.assertRaisesRegex(ValueError, "plan 7"):
            study.check_manifest()
        with mock.patch.object(study, "EVALUATION_SEEDS", study.TUNING_SEEDS), self.assertRaisesRegex(ValueError, "seed"):
            study.check_manifest()
        # Defaults, spelling and switched-off interference do not make a new scenario.
        plain = plan7.CELLS["64-1"]
        self.assertEqual(study.normalized(plain), study.normalized(plain | {
            "control_loss": 0.0, "interference_share": 0, "interference_capture_db": 6, "period_mix": "two_class:60:900:0.20"}))


class Analysis(unittest.TestCase):
    def rows(self, effect):
        return {(cell, arm, seed): {"age": math.exp(effect(cell, seed)) if arm == "v10" else 1.0, "older_than_2": 0.2 if arm == "v10" else 0.3}
                for cell in study.CELLS for arm in study.ARMS for seed in study.EVALUATION_SEEDS}

    def test_estimates(self):
        found = study.analyse(self.rows(lambda cell, seed: (-0.1 if cell.endswith("L1") else -0.2) + 0.01 * (seed % 2)), draws=50)
        estimates = found["estimates"]
        self.assertAlmostEqual(estimates["primary"]["estimate"], math.exp(-0.145))
        self.assertAlmostEqual(estimates["headline_L1"]["estimate"], math.exp(-0.095))
        self.assertAlmostEqual(estimates["L1_over_L0"]["estimate"], math.exp(0.1))
        self.assertAlmostEqual(estimates["over_two_periods_points_v10_minus_dense"]["estimate"], -10)
        self.assertEqual((estimates["primary"]["profile_t"]["df"], estimates["headline_L1"]["profile_t"]["df"]), (16, 8))
        self.assertEqual(found["count"], {"win": 40, "loss": 0, "open": 0})
        self.assertEqual(len(found["scenarios"]), 40)

    def test_profile_interval_uses_the_variance_within_strata(self):
        # The strata differ by 100, which must not widen the interval. Each has the variance 2.5.
        table = {p: [k + 100 * h] for h, stratum in enumerate(study.STRATA) for k, p in enumerate(stratum)}
        found = study.profile_interval(study.STRATA, table)
        half = 2.1199052992 * math.sqrt(2.5 / 20)
        self.assertAlmostEqual(math.log(found["high"]) - math.log(found["low"]), 2 * half, places=6)
        self.assertAlmostEqual((math.log(found["high"]) + math.log(found["low"])) / 2, 152)

    def test_bootstrap_shares_its_draws_and_takes_whole_strata(self):
        by_stratum = {p: [h] * 24 for h, stratum in enumerate(study.STRATA) for p in stratum}
        noise = {p: [int(study.sha256(f"{p}{j}")[:4], 16) for j in range(24)] for p in study.PROFILES}
        found = study.bootstrap({"level": (study.STRATA, by_stratum), "a": (study.STRATA, noise), "b": (study.STRATA, noise)}, 20)
        self.assertEqual(set(found["level"]), {1.5})
        self.assertEqual(found["a"], found["b"])
        self.assertGreater(statistics.stdev(found["a"]), 0)
        self.assertEqual(study.percentile([0, 1, 2, 3], 0.5), 1.5)

    def test_verdicts(self):
        self.assertEqual([study.verdict(*pair) for pair in ((1.01, 1.1), (0.98, 1.1), (0.9, 0.97), (0.97, 1.1), (0.9, 0.98))],
                         ["reversal", "contradicted", "at least 3 % gain", "inconclusive at the 3 % margin", "inconclusive at the 3 % margin"])
        narrow, wide = {"low": 0.94, "high": 0.96}, {"low": 0.92, "high": 0.98}
        self.assertEqual(study.decide(narrow, wide), "inconclusive at the 3 % margin")
        self.assertEqual(study.decide(wide, narrow), "inconclusive at the 3 % margin")
        self.assertEqual(study.decide(narrow, narrow), "at least 3 % gain")


class Stages(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.out = Path(folder.name)
        for patch in (mock.patch.object(study, "DRAWS", 20), mock.patch.object(study.bootstrap, "__defaults__", (20,)),
                      mock.patch.object(study.analyse, "__defaults__", (20,))):
            patch.start()
            self.addCleanup(patch.stop)

    def session(self, until, stop_after=math.inf):
        supervisor = Direct(self.out, None, IDENTITY)
        supervisor.stop_after = stop_after
        printed, status = io.StringIO(), "stopped"
        with contextlib.redirect_stdout(printed):
            try:
                status = study.execute(supervisor, until)
            except KeyboardInterrupt:
                pass
        supervisor.save(status)
        return supervisor, printed.getvalue()

    def test_a_killed_study_goes_on_and_ends_the_same(self):
        self.session("evaluation", stop_after=16 + 5000)
        with (self.out / "rows.jsonl").open("a", encoding="ascii") as stream:
            stream.write('{"job":["P01-L0","de')  # The line that the kill cut.
        supervisor, printed = self.session("evaluation")
        self.assertEqual(len(supervisor.rows), 28336)
        self.assertEqual(supervisor.state["status"], "complete")
        self.assertNotIn("age", printed)
        result = json.loads((self.out / "results/results.json").read_text())
        self.assertTrue(result["completed"])
        self.assertEqual((result["sessions"], result["runs"]), (2, 28336))
        frozen = json.loads((self.out / "settings.json").read_text())
        self.assertEqual(set(frozen["settings"]), set(study.CELLS))
        # The best made-up setting is among the first ones. It lies on the grid, so no winner is at an end.
        self.assertTrue(all(study.SETTINGS.index(tuple(setting)) < 12 for setting in frozen["settings"].values()))
        self.assertEqual(frozen["edge_winners"], [])
        with self.assertRaises(SystemExit):
            Direct(self.out, None, IDENTITY)

    def verdicts(self):
        return [path.name for path in self.out.rglob("*") if path.name in ("scenarios.csv", "runs.csv", "results.json")]

    def test_the_deadline_at_the_output_leaves_no_verdict(self):
        supervisor = Direct(self.out, None, IDENTITY)
        analyse = study.analyse

        def slow(rows):
            supervisor.before = study.BUDGET_S
            return analyse(rows)
        with mock.patch.object(study, "analyse", slow), contextlib.redirect_stdout(io.StringIO()), \
                self.assertRaisesRegex(study.Stopped, "incomplete"):
            study.execute(supervisor, "evaluation")
        self.assertEqual(self.verdicts(), [])
        self.assertTrue((self.out / "rows.jsonl").stat().st_size)

    def test_a_kill_after_the_output_keeps_the_study_complete(self):
        supervisor = Direct(self.out, None, IDENTITY)
        with contextlib.redirect_stdout(io.StringIO()):
            study.execute(supervisor, "evaluation")
        self.assertEqual(json.loads((self.out / "state.json").read_text())["status"], "running")
        before = {path: path.read_bytes() for path in self.out.rglob("*") if path.name in self.verdicts()}
        self.assertEqual(len(before), 3)
        with self.assertRaisesRegex(SystemExit, "complete"):
            Direct(self.out, None, IDENTITY)
        self.assertEqual(json.loads((self.out / "state.json").read_text())["status"], "complete")
        self.assertEqual(before, {path: path.read_bytes() for path in before})

    def test_a_kill_during_the_freeze_does_not_block(self):
        winners, finalists = dict.fromkeys(study.CELLS, study.SETTINGS[0]), dict.fromkeys(study.CELLS, [study.SETTINGS[0]])
        whole = Path.write_text

        def half(path, text, **options):
            whole(path, text[:len(text) // 2], **options)
            raise KeyboardInterrupt
        with mock.patch.object(Path, "write_text", half), self.assertRaises(KeyboardInterrupt):
            study.freeze(self.out, IDENTITY, [], finalists, winners)
        self.assertFalse((self.out / "settings.json").exists())
        first = study.freeze(self.out, IDENTITY, [], finalists, winners)
        self.assertEqual(study.sha256((self.out / "settings.json").read_bytes()), first)

    def test_budget_and_identity(self):
        supervisor, printed = self.session("preflight")
        self.assertIn("feasible", printed)
        self.assertFalse(any("values" in row for row in supervisor.rows.values()))
        with self.assertRaises(SystemExit):
            Direct(self.out, None, {"mode": "other"})
        supervisor.before = study.BUDGET_S - study.WRITE_S
        with contextlib.redirect_stdout(io.StringIO()), self.assertRaises(study.Stopped) as caught:
            study.check_budget(supervisor, "refused")
        self.assertEqual(caught.exception.status, "refused")
        supervisor.before = study.BUDGET_S
        with self.assertRaises(study.Stopped) as caught:
            supervisor.tick()
        self.assertEqual(caught.exception.status, "incomplete")

    def test_frozen_settings_cannot_change(self):
        winners = dict.fromkeys(study.CELLS, study.SETTINGS[0])
        finalists = dict.fromkeys(study.CELLS, [study.SETTINGS[0]])
        first = study.freeze(self.out, IDENTITY, [], finalists, winners)
        self.assertEqual(study.freeze(self.out, IDENTITY, [], finalists, winners), first)
        with self.assertRaises(study.Stopped):
            study.freeze(self.out, IDENTITY, [], finalists, winners | {"P01-L0": study.SETTINGS[1]})

    def test_publish_retries_a_windows_sharing_violation(self):
        path = self.out / "settings.json"
        path.write_bytes(b"old")
        original = Path.replace
        busy = PermissionError("sharing violation")
        busy.winerror = 32
        attempts = []

        def replace(source, destination):
            attempts.append(source)
            if len(attempts) == 1:
                self.assertEqual(path.read_bytes(), b"old")
                raise busy
            return original(source, destination)

        with mock.patch.object(Path, "replace", replace):
            study.publish(path, "new\n")
        self.assertEqual(path.read_bytes(), b"new\n")
        self.assertEqual(len(attempts), 2)


@unittest.skipUnless(os.name == "posix", "process groups")
class Workers(unittest.TestCase):
    """The real supervisor and worker with a small program in the place of the engine."""

    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.out = Path(folder.name)
        patch = mock.patch.object(study, "lock_command", lambda lock: ["env"])
        patch.start()
        self.addCleanup(patch.stop)

    def supervisor(self, script):
        engine = self.out / "engine"
        engine.write_text("#!/bin/sh\n" + script, encoding="ascii")
        engine.chmod(0o755)
        supervisor = study.Supervisor(self.out, engine, IDENTITY)
        self.addCleanup(supervisor.close)
        return supervisor

    def run_jobs(self, supervisor):
        with contextlib.redirect_stdout(io.StringIO()):
            supervisor.run("preflight", study.preflight_jobs(), 4)

    def test_rows_without_ages(self):
        supervisor = self.supervisor("""while [ $# -gt 1 ]; do [ "$1" = --out ] && out=$2; shift; done
printf 'evidence,feasible,app_delivery_ratio,gw_tx_s_per_h,client_tx_s_per_h_mean\\nMODEL,1,1,1,1\\n' > "$out/run.csv"
printf 'powered_age_norm,p95_age_norm,over_two_periods,over_three_periods\\n7,1,0,0\\n' > "$out/power.csv"
printf 'powered_age_s,period_s\\n7,1\\n' > "$out/power_clients.csv"
""")
        self.run_jobs(supervisor)
        self.assertEqual(set(supervisor.rows), set(study.preflight_jobs()))
        self.assertTrue(all(set(row) == {"job", "seconds"} for row in supervisor.rows.values()))

    def test_an_error_blocks(self):
        supervisor = self.supervisor("echo broken >&2; exit 3\n")
        with self.assertRaisesRegex(study.Stopped, "blocked.*broken"):
            self.run_jobs(supervisor)
        self.assertIn("broken", (self.out / "errors.jsonl").read_text())

    def test_the_deadline_ends_the_engines(self):
        supervisor = self.supervisor(f"echo $$ >> '{self.out}/pids'; exec sleep 60\n")
        supervisor.before = study.BUDGET_S - 3
        with self.assertRaisesRegex(study.Stopped, "incomplete"):
            self.run_jobs(supervisor)
        supervisor.close()
        pids = [int(pid) for pid in (self.out / "pids").read_text().split()]
        self.assertTrue(pids)
        deadline = time.monotonic() + 5
        while any(map(alive, pids)) and time.monotonic() < deadline:
            time.sleep(0.05)
        self.assertFalse(any(map(alive, pids)))


def alive(pid):
    try:
        os.kill(pid, 0)
    except ProcessLookupError:
        return False
    return True


if __name__ == "__main__":
    unittest.main()
