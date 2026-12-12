# SPDX-License-Identifier: GPL-3.0-only
"""Integration tests for the seeded capacity model and production calendar parity."""
import csv
import os
from pathlib import Path
import shutil
import subprocess
import sys
import unittest


@unittest.skipUnless(shutil.which(os.environ.get("CXX", "g++")), "C++ compiler required")
class CapacityModelTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        script = Path(__file__).with_name("secure_rotation_model.py")
        output = subprocess.check_output(
            [sys.executable, str(script), "--capacity", "--seed", "42", "--frames", "300"],
            text=True,
        ).splitlines()
        cls.metadata = output[0]
        cls.rows = {
            (int(row["population"]), row["mix"], row["option"]): row
            for row in csv.DictReader(output[1:])
        }

    def test_default_calendar_matches_published_homogeneous_sweeps(self):
        for population in (16, 64, 128):
            for sf, group in ((7, 3), (8, 2), (9, 2), (10, 1)):
                with self.subTest(population=population, sf=sf):
                    row = self.rows[population, f"SF{sf}", "baseline"]
                    sweep = (population + group - 1) // group
                    self.assertEqual(int(row["sweep_frames"]), sweep)
                    self.assertEqual(int(row["sweep_s"]), 15 * sweep)
                    self.assertEqual(int(row["max_group"]), group)

    def test_capacity_grid_reports_calendar_and_airtime(self):
        self.assertEqual(len(self.rows), 60)
        for key, row in self.rows.items():
            with self.subTest(scenario=key):
                period = int(row["period_s"])
                self.assertEqual(int(row["sweep_s"]), period * int(row["sweep_frames"]))
                self.assertLessEqual(int(row["max_group"]), 8)
                self.assertLessEqual(int(row["max_calendar_us"]), period * 1_000_000)
                self.assertLess(int(row["max_gateway_frame_tx_us"]), int(row["max_calendar_us"]))
                self.assertLessEqual(int(row["confirmations"]), int(row["deliveries"]))
                for metric in ("delivery", "confirmation"):
                    for quantile in ("p50", "p95", "max"):
                        self.assertEqual(int(row[f"{metric}_{quantile}_s"]) % period, 0)

    def test_reduced_feedback_keeps_single_erasure_recovery(self):
        self.assertIn("reduced_single_erasure_check=pass", self.metadata)
        stock = self.rows[128, "SF10", "baseline"]
        reduced = self.rows[128, "SF10", "fewer-bitmaps"]
        self.assertLess(int(reduced["max_client_frame_tx_us"]), int(stock["max_client_frame_tx_us"]))
        self.assertLessEqual(int(reduced["sweep_s"]), int(stock["sweep_s"]))

    def test_pairwise_tags_save_airtime_without_changing_client_packets(self):
        stock = self.rows[128, "SF10", "baseline"]
        tags = self.rows[128, "SF10", "tags-small"]
        self.assertLess(int(tags["max_gateway_frame_tx_us"]), int(stock["max_gateway_frame_tx_us"]))
        self.assertEqual(tags["max_client_frame_tx_us"], stock["max_client_frame_tx_us"])
