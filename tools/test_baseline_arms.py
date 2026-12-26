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
        for name in ("run", "live", "clients", *(["silence"] if values.get("silence_metrics") else [])):
            with (out / f"{name}.csv").open(encoding="ascii", newline="") as stream:
                tables.append(list(csv.DictReader(stream)))
        if len(tables) == 4:
            tables[1][0] |= tables[3][0]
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

    def test_the_transmit_reserve_defers_frames_under_a_duty_rule_only(self):
        for access in ("ROTATION", "FRESHNESS"):
            free = [self.run_model(access, hours=6, tx_watchdog_reserve=v)[0] for v in (0, 1)]
            self.assertEqual(*({k: v for k, v in run.items() if k not in TIMING | {"scenario_hash"}} for run in free))
            sent = [float(self.run_model(access, hours=48, profile="ID_920_923", tx_watchdog_reserve=v)[0]
                          ["frames_sent_per_h"]) for v in (0, 1)]
            self.assertLess(sent[1], sent[0])
            # 36 s an hour, 2 s kept free, at least 3.4 s of nominal airtime for a frame.
            self.assertGreater(sent[1], 0.7 * sent[0])

    def test_a_returned_client_delivers_again(self):
        scenario = {"hours": 24, "absent_clients": "2:2:8", "silence_metrics": 1}
        for access in ("ROTATION", "FRESHNESS", "FRESHNESS_SILENT_LIMIT"):
            _, live, clients = self.run_model(access, **scenario)
            self.assertEqual("0", live["clients_not_returned"])
            self.assertLess(0, float(live["return_delay_mean_s"]))
            self.assertLessEqual(float(live["return_delay_mean_s"]), float(live["return_delay_max_s"]))
            self.assertTrue(all(int(c["delivered_distinct"]) for c in clients))

    def test_the_window_age_equals_the_run_age_over_the_same_time(self):
        # Warm-up to hour 4 and an end at hour 8 make the run window hours 4 to 8.
        _, live, _ = self.run_model("ROTATION", hours=8, warmup_fraction=0.5, absent_clients="2:2:4", silence_metrics=1)
        _, whole, _ = self.run_model("ROTATION", hours=6, warmup_fraction=1 / 3, absent_clients="2:2:4",
                                     silence_metrics=1)
        self.assertAlmostEqual(float(live["others_age_during_norm"]), float(whole["others_age_during_norm"]), places=6)
        window = (float(whole["others_age_during_norm"]) + float(whole["others_age_after_norm"])) / 2
        self.assertAlmostEqual(window, float(whole["live_aoi_norm_mean"]), places=6)

    def test_invalid_returns_are_refused(self):
        path = self.work / "bad.txt"
        for text in ("absent_clients=2:8:2", "absent_clients=2:2:8\nclient_restarts=rate:1"):
            path.write_text(text + "\n", encoding="utf-8")
            result = subprocess.run([str(self.binary), "--scenario", str(path), "--sf-policy", "LEGACY", "--access",
                                     "ROTATION", "--seed", "1", "--out", str(self.work)], capture_output=True, text=True)
            self.assertEqual(2, result.returncode)
            self.assertTrue(result.stderr.startswith("absent_clients:"), result.stderr)

    def test_the_second_plan_is_registered_with_one_family_of_144_tests(self):
        sizes = {}
        for part in ("weight", "return", "reserve"):
            plan = load_config(PLAN.with_name(f"iteration_088_{part}.json"))
            sizes[part] = (len(plan.scenarios), len(plan.comparisons), plan.seed_start, plan.precision.start)
        self.assertEqual({"weight": (6, 6, 2800, 40), "return": (8, 3, 2800, 40), "reserve": (12, 3, 2700, 40)}, sizes)


if __name__ == "__main__":
    unittest.main()
