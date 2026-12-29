# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Checks for the independent stable-periodic model and its archive comparison."""

import csv
import subprocess
import sys
import unittest
from pathlib import Path

from tools.independent_model import compare, simulator

ROOT = Path(__file__).resolve().parents[1]
MODEL = ROOT / "tools" / "independent_model"
LOGS = ROOT / "logs" / "test"


class IndependentModelTests(unittest.TestCase):
    def test_data_airtime_and_capacity(self):
        expected = (
            (7, .143616, 11, 14),
            (8, .256512, 8, 10),
            (9, .472064, 5, 7),
            (10, .862208, 3, 4),
        )
        beacon = simulator.airtime(237, 9)
        for sf, airtime, first, later in expected:
            with self.subTest(sf=sf):
                self.assertAlmostEqual(simulator.airtime(81, sf), airtime, places=6)
                slot = simulator.SLOT[sf]
                self.assertEqual(int((simulator.BUDGET - beacon) / slot), first)
                self.assertEqual(int(simulator.BUDGET / slot), later)

    def test_perfect_periodic_delivery(self):
        period = 60
        age = simulator.Age([simulator.Link(period, 0, 7)], warm=0, end=4 * period)
        for number in range(4):
            age.accept(0, number, number * period)
        self.assertEqual(age.mean(), .5)

    def test_short_run_is_reproducible(self):
        command = [
            sys.executable, str(MODEL / "simulator.py"),
            "--hours", ".3", "--warm", ".05", "--seeds", "1", "--size", "64", "--duty", ".01",
        ]
        run = subprocess.check_output(command, cwd=ROOT, text=True)
        self.assertEqual(run, subprocess.check_output(command, cwd=ROOT, text=True))
        rows = list(csv.DictReader(run.splitlines()))
        self.assertEqual(len(rows), 1)
        self.assertEqual(rows[0]["seed"], "50100")
        for arm in ("adaptive", "calendar"):
            self.assertGreater(float(rows[0][arm]), 0)

    def test_comparison_matches_archived_summary(self):
        prefix = LOGS / "iteration-090-wire-v9"
        command = [
            sys.executable, str(MODEL / "compare.py"),
            f"{prefix}-runs.csv.gz", str(LOGS / "iteration-092-independent-model-tuned.csv"),
        ]
        output = subprocess.check_output(command, cwd=ROOT, text=True)
        table = [line.strip("|").split("|") for line in output.splitlines()[2:]]
        self.assertEqual(len(table), len(compare.CELLS))
        columns = {row[0].strip(): [value.strip() for value in row[1:]] for row in table}
        self.assertEqual(set(columns), set(compare.CELLS))
        with Path(f"{prefix}-map.csv").open(newline="") as file:
            summary = {
                row["cell"]: row for row in csv.DictReader(file)
                if row["arm"] == "calendar" and row["cell"] in compare.CELLS
            }
        self.assertEqual(set(summary), set(compare.CELLS))
        for cell, row in summary.items():
            with self.subTest(cell=cell):
                ratio, low, high = (float(row[key]) for key in ("v9_over_arm", "95_low", "95_high"))
                self.assertNotIn("pending", columns[cell])
                self.assertEqual(columns[cell][-1], f"{ratio:.4f} [{low:.4f}, {high:.4f}]")


if __name__ == "__main__":
    unittest.main()
