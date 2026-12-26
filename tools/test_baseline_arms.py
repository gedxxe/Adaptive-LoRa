# SPDX-License-Identifier: GPL-3.0-only
"""Reference arms, absent Clients and live Client metrics of the iteration 088 plan."""
import csv
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))

from tools.experiments.config import load_config  # noqa: E402

PLAN = ROOT / "tools/experiments/configs/iteration_088_baselines.json"
TIMING = {"select_us_mean", "select_us_max", "wall_s", "access"}


class BaselineArms(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        work = tempfile.TemporaryDirectory(prefix="baseline-arms-")
        cls.addClassCleanup(work.cleanup)
        cls.work = Path(work.name)
        cls.plan = load_config(PLAN)
        cls.binary = cls.work / ("engine.exe" if os.name == "nt" else "engine")
        build = [token.replace("{cxx}", os.environ.get("CXX", "g++")).replace("{engine}", str(cls.binary))
                 for token in cls.plan.engine.build_command]
        subprocess.run(build, cwd=ROOT, check=True, capture_output=True, timeout=120)

    def run_model(self, access, seed=1, **scenario):
        values = {"live_metrics": 1, "period_mix": "two_class:60:900:0.2"} | scenario
        path = self.work / "scenario.txt"
        path.write_text("".join(f"{k}={v}\n" for k, v in values.items()), encoding="utf-8")
        out = Path(tempfile.mkdtemp(dir=self.work))
        result = subprocess.run([str(self.binary), "--scenario", str(path), "--sf-policy", "LEGACY", "--access", access,
                                 "--seed", str(seed), "--out", str(out)], capture_output=True, text=True, timeout=45)
        self.assertEqual(result.returncode, 0, result.stderr)
        tables = []
        for name in ("run", "live", "clients"):
            with (out / f"{name}.csv").open(encoding="ascii", newline="") as stream:
                tables.append(list(csv.DictReader(stream)))
        return tables[0][0], tables[1][0], tables[2]

    def test_plan_is_the_registered_design(self):
        self.assertEqual(24, len(self.plan.scenarios))
        self.assertEqual(8, len(self.plan.policies))
        self.assertEqual(14, len(self.plan.comparisons))
        self.assertEqual((2700, 40, 40), (self.plan.seed_start, self.plan.precision.start, self.plan.precision.maximum))

    def test_live_metrics_equal_the_run_metrics_when_all_clients_are_live(self):
        for access in ("ROTATION", "LRP_SKIP", "QUEUE_GREEDY"):
            run, live, _ = self.run_model(access, hours=6)
            self.assertAlmostEqual(float(run["aoi_norm_mean"]), float(live["live_aoi_norm_mean"]), places=9)
            self.assertAlmostEqual(float(run["app_delivery_ratio"]), float(live["live_delivery_ratio"]), places=9)
            self.assertGreaterEqual(float(live["live_gap_max_s"]), float(run["gap_max_s"]))
            self.assertGreater(float(live["live_age_p95_norm"]), float(live["live_aoi_norm_mean"]))
            self.assertEqual(0, float(live["absent_position_share"]))

    def test_absent_clients_deliver_nothing_and_leave_the_live_metrics(self):
        _, live, clients = self.run_model("ROTATION", hours=6, absent_clients="4:0")
        gone = [c for c in clients if c["delivered_distinct"] == "0"]
        self.assertEqual(4, len(gone))
        rest = [float(c["aoi_norm_mean"]) for c in clients if c not in gone]
        self.assertAlmostEqual(sum(rest) / 12, float(live["live_aoi_norm_mean"]), places=9)
        self.assertAlmostEqual(0.25, float(live["absent_position_share"]), delta=0.01)

    def test_the_percentile_of_a_sawtooth(self):
        # One reachable Client with a report each minute: age is close to uniform.
        _, live, _ = self.run_model("ROTATION", clients=1, hours=6, period_mix="fixed:60", rf="homogeneous:20")
        mean, high = float(live["live_aoi_norm_mean"]), float(live["live_age_p95_norm"])
        offset = mean - 0.5
        self.assertAlmostEqual(offset + 0.95, high, places=3)

    def test_the_candidate_equals_freshness_mode_while_no_client_is_silent(self):
        scenario = {"clients": 8, "hours": 6, "period_mix": "fixed:60", "rf": "homogeneous:20"}
        left, right = (self.run_model(a, **scenario) for a in ("FRESHNESS", "FRESHNESS_SILENT_LIMIT"))
        self.assertEqual(*({k: v for k, v in run[0].items() if k not in TIMING} for run in (left, right)))
        self.assertEqual(left[1], right[1])

    def test_one_estimate_reads_an_empty_queue_as_a_bad_link(self):
        # Clear links: each silent poll comes from an empty queue. The estimate p
        # moves polls away from the empty Clients, but less than a demand estimate.
        scenario = {"hours": 6, "rf": "homogeneous:20"}
        rows = {a: self.run_model(a, **scenario) for a in ("MAX_AGE", "WF_SILENT_LOSS", "FRESHNESS")}
        self.assertTrue(all(int(c["delivered_distinct"]) for c in rows["WF_SILENT_LOSS"][2]))
        age = {a: float(row[1]["live_aoi_norm_mean"]) for a, row in rows.items()}
        self.assertLess(age["WF_SILENT_LOSS"], age["MAX_AGE"])
        self.assertLess(age["FRESHNESS"], age["WF_SILENT_LOSS"])

    def test_the_candidate_keeps_polling_an_absent_client(self):
        _, live, _ = self.run_model("FRESHNESS_SILENT_LIMIT", hours=6, absent_clients="4:0")
        self.assertGreater(float(live["absent_position_share"]), 0.02)
        self.assertLess(float(live["absent_position_share"]), 0.25)


if __name__ == "__main__":
    unittest.main()
