# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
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

    def test_a_table_full_of_the_group_has_no_room_for_a_list(self):
        # The proof rules such a table out by its score. A list would raise that score.
        model = wait_bound.span
        for frames in wait_bound.SPANS:
            for feedback in (46, 46 + 216, 46 + 216 + 8 * 31 + 32 + 72):
                for ppm in wait_bound.LIMITS_PPM:
                    option = wait_bound.capacity(frames, ppm, feedback, False)
                    if option is None or option.entries == model.MAX_ENTRIES:
                        continue
                    air = wait_bound.AIRTIME
                    size = model.BEACON_FIXED + (feedback + frames + 10 * (option.entries + 1) + 7) // 8
                    self.assertTrue(size > model.PACKET_LIMIT or wait_bound.pacing_frames(air[size], ppm) > frames)
        self.assertGreater(model.list_bits(1, clients=1), 10)
        self.assertRaises(ValueError, model.list_beacon_bytes, 1, 16, n=63)

    def test_feedback_covers_a_span_with_a_list(self):
        self.assertIn(46 + 216 + 8 * 31 + 32 + 72, wait_bound.FEEDBACK_BITS)

    def test_budget_reserves_the_maximum_encoded_beacon(self):
        self.assertEqual(wait_bound.Capacity(64, 7, 28, 2, 2), wait_bound.capacity(2, 0, 46, False))
        self.assertIsNone(wait_bound.capacity(18, 5000, 469, False))
        self.assertEqual(wait_bound.Capacity(53, 53, 53, 38, 38), wait_bound.capacity(32, 5000, 469, True))

    def test_report_limits(self):
        root = Path(__file__).resolve().parents[1]
        report = (root / "docs/research/README.md").read_text(encoding="utf-8")
        for ppm, expected in zip(wait_bound.LIMITS_PPM, (21, 21, 21, 24, 35), strict=True):
            with self.subTest(limit_ppm=ppm):
                label = f"{ppm / 10000:g} %" if ppm else "No limit"
                self.assertEqual(expected, wait_bound.wait_bound(ppm))
                self.assertTrue(f"| {label} | {expected} |" in report, "the report has another bound")


if __name__ == "__main__":
    unittest.main()
