# SPDX-License-Identifier: GPL-3.0-only
"""Tests for the closed forms of the scheduler comparison (wire v7)."""
import json
import math
import random
import statistics
import unittest

import scheduler_comparison as comparison
from test_experiment_report_tables import GRID_REPORT

ROOT = comparison.ROOT


class SchedulerComparisonTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.rows = comparison.scenarios()

    def test_channel_constants_are_those_of_the_model(self):
        model = (ROOT / "tools/freshness_model.cpp").read_text(encoding="utf-8")
        threshold = ", ".join(f"{value}f" for value in comparison.THRESHOLD)
        self.assertIn(f"kDecodeThreshold[]{{{threshold}}}", model)
        clear, burst = comparison.OVERLAP
        self.assertIn(f"burst ? {burst} : {clear}", model)
        self.assertIn(f"- snr) / {comparison.WIDTH})", model)
        self.assertIn(f"(on ? {comparison.BURST_STAY} : {comparison.BURST_START})", model)

    def test_rotation_age_matches_a_direct_simulation(self):
        # One Client, one poll each 40 s, independent losses, report period 60 s.
        node, period, interval = (60.0, 7, -4.0), 60.0, 40.0
        chance = comparison.poll_success(7, -4.0)[1]
        rng = random.Random(1)
        area = clock = 0.0
        age = 0.5 * period + comparison.FRAME_DELAY_S
        for _ in range(200_000):
            gap = interval
            while rng.random() >= chance:
                gap += interval
            area += age * gap + gap * gap / 2
            clock += gap
        self.assertAlmostEqual(comparison.rotation_age([node], 1 / interval, 0.5), area / clock / period, delta=0.01)

    def test_ratios_of_a_hand_calculated_case(self):
        # (success, period) = (1, 1) and (1/4, 1): 1/(p T) is 1 and 4, (2 - p)/(p T) is 1 and 7.
        links = [(1.0, 1.0), (0.25, 1.0)]
        self.assertAlmostEqual(comparison.spacing_ratio(links), 5 / 8)
        self.assertAlmostEqual(comparison.allocation_ratio(links), 3 ** 2 / (2 * 5))
        # Unequal periods weight the links: 1/(p T) is 1/4 and 4, (2 - p)/(p T) is 1/4 and 7.
        links = [(1.0, 4.0), (0.25, 1.0)]
        self.assertAlmostEqual(comparison.spacing_ratio(links), 4.25 / 7.25)
        self.assertAlmostEqual(comparison.allocation_ratio(links), 2.5 ** 2 / (2 * 4.25))
        # Equal links and periods leave nothing to allocate.
        self.assertAlmostEqual(comparison.allocation_ratio([(0.5, 60.0)] * 3), 1.0)

    def test_ratios_multiply_to_the_reference_at_a_common_rate(self):
        delay, comparison.FRAME_DELAY_S = comparison.FRAME_DELAY_S, 0.0
        self.addCleanup(setattr, comparison, "FRAME_DELAY_S", delay)
        nodes = comparison.network(1, 64, "LOG_UNIFORM", "MIXED")
        links = [(comparison.poll_success(sf, snr)[1], period) for period, sf, snr in nodes]
        for polls in (0.01, 0.1):
            ratio = comparison.reference_age(nodes, polls, 0) / comparison.rotation_age(nodes, polls, 0)
            self.assertAlmostEqual(ratio, comparison.spacing_ratio(links) * comparison.allocation_ratio(links), places=9)

    def test_learned_load_is_the_estimator_inversion(self):
        self.assertAlmostEqual(comparison.learned_load(0.7, 1.0), 0.7)
        self.assertAlmostEqual(comparison.learned_load(1e6, 0.808), -math.log(1 - 0.808))

    def test_report(self):
        log = GRID_REPORT.read_text(encoding="utf-8")
        _, output = log.rsplit("\n$ ", 1)
        self.assertEqual(output.split("\n", 1)[1], comparison.report(self.rows))

    def test_claim_quotes_the_closed_form(self):
        plan = json.loads((ROOT / "tools/experiments/claims.json").read_text(encoding="utf-8"))
        scope = next(c["scope"] for c in plan["claims"] if c["id"] == "model-closed-form").replace("\N{MINUS SIGN}", "-")
        error = {duty: [100 * (r["closed"] / r["rotation"] - 1) for r in self.rows if r["duty"] == duty] for duty in (0, 1)}
        self.assertIn(f"Median absolute error {statistics.median(map(abs, error[0] + error[1])):.1f} %", scope)
        for duty, where in ((1, "at 1 % duty"), (0, "without a duty limit")):
            self.assertIn(f"{min(error[duty]):.1f} to {max(error[duty]):.1f} % {where}", scope)

    def test_grid_is_complete(self):
        self.assertEqual([sum(r["duty"] == duty for r in self.rows) for duty in (0, 1)], [24, 24])


if __name__ == "__main__":
    unittest.main()
