# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE

import math
import unittest

from tools import wire_v11_comparison as comparison


class WireV11ComparisonTest(unittest.TestCase):
    def test_ranked_groups_round_tail_size_up(self):
        ages = list(range(1, 12))
        self.assertEqual(comparison.age_groups(ages), {
            "mean": 6, "worst10": 10.5, "worst25": 10, "worst50": 8.5, "best50": 3.5,
        })

    def test_counts_include_band_edges_and_invert_for_delivery_share(self):
        logs = [math.log(value) for value in (.97, .98, .99, 1, 1.01, 1.02)]
        self.assertEqual(comparison.classify(logs), (2, 3, 1))
        self.assertEqual(comparison.classify(logs, higher_better=True), (1, 3, 2))

    def test_complete_matrix_requires_both_arms_and_no_evaluation_seeds(self):
        self.assertEqual([len(list(comparison.keys(part))) for part in comparison.PARTS],
                         [320, 320, 576, 208])
        rows = dict.fromkeys(comparison.keys("newest"))
        self.assertTrue(set(key[3] for key in rows).isdisjoint(comparison.agreement.joint.EVALUATION_SEEDS))
        comparison.check_keys(rows, ("newest",))
        rows.pop(("newest", "P01-L0", "v10", comparison.JOINT_SEEDS[0]))
        with self.assertRaisesRegex(ValueError, "Missing rows"):
            comparison.check_keys(rows, ("newest",))


if __name__ == "__main__":
    unittest.main()
