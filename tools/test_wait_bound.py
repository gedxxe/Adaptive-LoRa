# SPDX-License-Identifier: GPL-3.0-only
"""Checks for the analytical wait enumeration and its early-stop case."""
from pathlib import Path
import unittest

from tools.experiments.bounds import wait_bound


class WaitBoundTest(unittest.TestCase):
    def test_complete_candidate_can_stop_search(self):
        # The second candidate can fit the group at SF7, after which the
        # higher-scoring third candidate might never be evaluated.
        first = wait_bound.Capacity(1, 1, 1, 2, 2)
        possible_stop = wait_bound.Capacity(6, 2, 6, 3, 3)
        later = wait_bound.Capacity(9, 8, 9, 4, 4)
        self.assertEqual(1, wait_bound.guaranteed_service((first, possible_stop, later), 6))

    def test_all_candidates_required_when_group_cannot_fit(self):
        first = wait_bound.Capacity(1, 1, 1, 2, 2)
        later = wait_bound.Capacity(9, 8, 9, 3, 3)
        self.assertEqual(8, wait_bound.guaranteed_service((first, later), 10))

    def test_budget_reserves_the_maximum_encoded_beacon(self):
        self.assertEqual(wait_bound.Capacity(64, 7, 25, 2, 2), wait_bound.capacity(2, 0, 43, False))
        self.assertIsNone(wait_bound.capacity(18, 5000, 466, False))
        self.assertEqual(wait_bound.Capacity(53, 53, 53, 38, 38), wait_bound.capacity(32, 5000, 466, True))

    def test_report_limits(self):
        root = Path(__file__).resolve().parents[1]
        report = (root / "docs/research/README.md").read_text(encoding="utf-8")
        for ppm, expected in zip(wait_bound.LIMITS_PPM, (21, 21, 20, 26, 35), strict=True):
            with self.subTest(limit_ppm=ppm):
                label = f"{ppm / 10000:g} %" if ppm else "No limit"
                self.assertEqual(expected, wait_bound.wait_bound(ppm))
                self.assertIn(f"| {label} | {expected} |", report)


if __name__ == "__main__":
    unittest.main()
