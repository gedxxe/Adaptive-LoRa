# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Invariants of the calendar and window frames of iteration 068 in the MODEL engine."""
import csv
import math
from pathlib import Path
import subprocess
import tempfile
import unittest

from test_experiment_engine import build_engine


def read_rows(path):
    with path.open(encoding="ascii", newline="") as file:
        return list(csv.DictReader(file))


class DutyLeaseTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        work = tempfile.TemporaryDirectory(prefix="duty-lease-")
        cls.addClassCleanup(work.cleanup)
        cls.engine = build_engine(Path(work.name))

    def run_model(self, access, sf="FIXED_LINK", **overrides):
        scenario = {
            "clients": 16, "hours": 8, "warmup_fraction": 0, "rf": "homogeneous:20",
            "profile": "MODEL_DUTY", "model_duty_ppm": 10000, "period_mix": "fixed:900",
            "control_loss": 0.55, "duty_metrics": 1, "trace": 1, **overrides,
        }
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            source = root / "scenario.txt"
            source.write_text("".join(f"{key}={value}\n" for key, value in scenario.items()), encoding="ascii")
            subprocess.run([self.engine, "--scenario", source, "--sf-policy", sf,
                            "--access", access, "--seed", "91", "--out", root], check=True)
            return (read_rows(root / "run.csv")[0], read_rows(root / "duty.csv")[0],
                    read_rows(root / "clients.csv"), read_rows(root / "frames.csv"))

    def test_lost_feedback_deduplicates_and_recovery_requires_confirmation(self):
        for access in ("DUTY_WINDOW", "DUTY_CALENDAR", "DUTY_ADR_CALENDAR"):
            with self.subTest(access=access):
                sf = "LEGACY" if access == "DUTY_ADR_CALENDAR" else "FIXED_LINK"
                run, duty, clients, frames = self.run_model(access, sf=sf)
                first_epoch = next(row for row in frames if row["beacon_tx"] == "1")
                self.assertEqual(first_epoch["data_tx"], "0")
                self.assertGreater(int(run["delivered_distinct"]), 0)
                self.assertGreater(int(duty["duplicates"]), 0)
                self.assertEqual(int(run["data_rx_ok"]),
                                 int(run["delivered_distinct"]) + int(duty["duplicates"]))
                self.assertEqual(int(run["delivered_distinct"]),
                                 sum(int(row["delivered_distinct"]) for row in clients))
                self.assertTrue(all(int(row["data_tx"]) <= 16 for row in frames))

    def test_role_components_partition_airtime(self):
        for access in ("ROTATION", "FRESHNESS", "ALOHA", "DUTY_WINDOW", "DUTY_CALENDAR", "DUTY_ADR_CALENDAR"):
            with self.subTest(access=access):
                sf = "LEGACY" if access == "DUTY_ADR_CALENDAR" else "FIXED_LINK"
                run, duty, _, _ = self.run_model(access, sf=sf, warmup_fraction=0.213)
                for total, parts in (
                    ("gw_tx_s_per_h", ("beacon_s_per_h", "grant_s_per_h", "feedback_s_per_h")),
                    ("client_tx_s_per_h_mean", ("request_s_per_h_mean", "first_data_s_per_h_mean",
                                                "retry_data_s_per_h_mean")),
                ):
                    self.assertTrue(math.isclose(float(run[total]), sum(float(duty[key]) for key in parts),
                                                 rel_tol=1e-10))
                self.assertLessEqual(float(run["gw_tx_s_per_h"]), 36)
                self.assertLessEqual(float(run["client_tx_s_per_h_max"]), 36)

    def test_unbounded_delegates_to_freshness(self):
        scenario = {"model_duty_ppm": 1000000}
        for access in ("DUTY_WINDOW", "DUTY_CALENDAR", "DUTY_ADR_CALENDAR"):
            with self.subTest(access=access):
                sf = "LEGACY" if access == "DUTY_ADR_CALENDAR" else "FIXED_LINK"
                baseline, expected, _, trace = self.run_model("FRESHNESS", sf=sf, **scenario)
                run, duty, _, actual_trace = self.run_model(access, sf=sf, **scenario)
                for key, value in baseline.items():
                    if key not in ("access", "wall_s", "select_us_mean", "select_us_max"):
                        self.assertEqual(run[key], value, key)
                self.assertEqual(duty, expected)
                self.assertEqual(actual_trace, trace)

    def test_infeasible_gateway_never_sends(self):
        run, _, _, frames = self.run_model("DUTY_CALENDAR", model_duty_ppm=1)
        self.assertEqual(run["feasible"], "0")
        self.assertTrue(all(row["beacon_tx"] == "0" for row in frames))

    def test_adaptive_calendar_uses_higher_sf_for_weak_link(self):
        run, duty, clients, frames = self.run_model(
            "DUTY_ADR_CALENDAR", sf="LEGACY", clients=4, rf="homogeneous:-5",
            model_duty_ppm=100000, control_loss=0.1, period_mix="fixed:60",
        )
        self.assertGreater(float(duty["request_s_per_h_mean"]), 0)
        self.assertGreater(int(run["delivered_distinct"]), 0)
        first_epoch = next(row for row in frames if row["beacon_tx"] == "1")
        self.assertEqual(first_epoch["data_tx"], "0")
        self.assertTrue(all(int(row["final_sf"]) >= 9 for row in clients))

    def test_gateway_restart_requires_a_new_challenge(self):
        for access in ("DUTY_WINDOW", "DUTY_CALENDAR", "DUTY_ADR_CALENDAR"):
            with self.subTest(access=access):
                sf = "LEGACY" if access == "DUTY_ADR_CALENDAR" else "FIXED_LINK"
                _, _, _, frames = self.run_model(
                    access, sf=sf, clients=8, control_loss=0, gateway_restarts="at:4",
                )
                before = [row for row in frames if float(row["time_s"]) < 14400]
                after = [row for row in frames if float(row["time_s"]) >= 14400]
                self.assertTrue(any(int(row["delivered_distinct"]) for row in before))
                self.assertTrue(all(row["beacon_tx"] == "0" for row in after if float(row["time_s"]) < 18000))
                first = next(row for row in after if row["beacon_tx"] == "1")
                self.assertEqual(first["data_tx"], "0")
                self.assertTrue(any(int(row["delivered_distinct"]) for row in after))


if __name__ == "__main__":
    unittest.main()
