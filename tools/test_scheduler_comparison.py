# SPDX-License-Identifier: GPL-3.0-only
"""Tests for the closed forms and the plot data of the scheduler comparison."""
import json
import math
import random
import re
import statistics
import unittest

import scheduler_comparison as comparison

ROOT = comparison.ROOT
PAGE = ROOT / "docs/research/README.md"


class SchedulerComparisonTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.rows = comparison.scenarios()

    def test_plot_data_is_current(self):
        self.assertEqual(comparison.DATA.read_text(encoding="utf-8"), comparison.plot_data(self.rows))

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
        text = comparison.report(self.rows)
        for printed in ("all: median |error| 5.2 %", "range -21.5 to -0.2 %",
                        "lower mean age with FRESHNESS: 46 of 48, interval below 1: 46, above 1: 2",
                        "gain -1.9 to 28.4 %", "gain 7.7 to 16.9 %", "gain 12.4 to 22.1 %", "gain 16.5 to 28.4 %",
                        "rate weight -1.7 to +0.6 points", "below 0 in 10 of 16, above 0 in 0",
                        "1 % duty, 64 and 128 Clients: MAX_AGE minus FRESHNESS -3.0 to +2.0 % of the age of FRESHNESS, "
                        "median -1.4 %, mean lower in 11, interval below 0 in 8, above 0 in 2",
                        "longest gap 5.1 h with ROTATION and 10.1 h with FRESHNESS",
                        "longest gap 43 sent frames with ROTATION and 86 with FRESHNESS, bound 213",
                        "known periods 29.4 to 41.0 % below", "SF7: gain +16.5 to +20.2 %, spacing 18.9 to 18.9 %, "
                        "allocation 0.0 to 34.7 %, poll rate -0.1 to 2.2 %"):
            with self.subTest(printed=printed):
                self.assertIn(printed, text)

    def test_claim_quotes_the_closed_form(self):
        plan = json.loads((ROOT / "tools/experiments/claims.json").read_text(encoding="utf-8"))
        scope = next(c["scope"] for c in plan["claims"] if c["id"] == "model-closed-form").replace("\N{MINUS SIGN}", "-")
        error = {duty: [100 * (r["closed"] / r["rotation"] - 1) for r in self.rows if r["duty"] == duty] for duty in (0, 1)}
        self.assertIn(f"Median absolute error {statistics.median(map(abs, error[0] + error[1])):.1f} %", scope)
        for duty, where in ((1, "at 1 % duty"), (0, "without a duty limit")):
            self.assertIn(f"{min(error[duty]):.1f} to {max(error[duty]):.1f} % {where}", scope)

    def test_grid_is_complete(self):
        self.assertEqual([sum(r["duty"] == duty for r in self.rows) for duty in (0, 1)], [24, 24])

    def test_figures_name_the_model_version(self):
        self.assertIn(f"% Model version: {comparison.VERSION}, {comparison.RAW.relative_to(ROOT).as_posix()}",
                      comparison.DATA.read_text(encoding="utf-8"))
        page = (ROOT / "docs/references/README.md").read_text(encoding="utf-8")
        self.assertIn(comparison.VERSION, page)
        self.assertIn(comparison.RAW.name, page)

    def test_grid_before_iteration_088_can_be_read(self):
        rows = comparison.scenarios(ROOT / "logs/test/iteration-087-slot-times-raw.csv.gz")
        self.assertTrue(all(math.isnan(r["max_age"]) for r in rows))
        self.assertIn("all: median |error| 5.3 %", comparison.report(rows))

    def test_page_quotes_the_report(self):
        """Every range, count and gap that the page takes from the grid is computed again from the rows."""
        page = " ".join(PAGE.read_text(encoding="utf-8").split()).replace("\N{MINUS SIGN}", "-")
        text = comparison.report(self.rows)
        quoted = ["R^{*}+N-1`$ sent frames", re.search(r"interval below 1: (\d+)", text).group(1) + " of 48", "4.1 to 28.4 %"]
        quoted += re.findall(r"scenarios, load .*?gain (-?[\d.]+ to [\d.]+ %)", text)
        quoted += re.findall(r"scenarios, load .*?rate weight ([+-][\d.]+ to [+-][\d.]+) points", text)
        quoted += [f"| {n}, SF7 | {rotation} | {freshness} | {bound} |" for n, rotation, freshness, bound in re.findall(
            r"(\d+) Clients, SF7: longest gap (\d+) sent frames with ROTATION and (\d+) with FRESHNESS, bound (\d+)", text)]
        quoted += [f"{hours} h" for hours in re.search(
            r"longest gap ([\d.]+) h with ROTATION and ([\d.]+) h with FRESHNESS", text).groups()]
        self.assertEqual(16, len(quoted))
        for name in (("16", "no duty", "POISSON", "SF7"), ("16", "no duty", "POISSON", "MIXED"),
                     ("64", "no duty", "TWO_CLASS", "MIXED"), ("128", "no duty", "TWO_CLASS", "SF7"),
                     ("128", "1 % duty", "TWO_CLASS", "SF7"), ("128", "1 % duty", "TWO_CLASS", "MIXED")):
            rotation, freshness = re.search(
                rf"^{' '.join(name)} +[\d.]+ +([\d.]+) +[\d.]+ +[+-][\d.]+ +([\d.]+) ", text, re.M).groups()
            quoted.append(f"| {rotation} | {freshness} |")
        for value in quoted:
            with self.subTest(value=value):
                self.assertIn(value, page)

    def test_readmes_give_the_ages_of_the_grid(self):
        ages = {}
        for clients, duty, rotation, freshness in re.findall(
                r"^(\d+) (no|1 %) duty \S+ \S+ +[\d.]+ +([\d.]+) +[\d.]+ +[+-][\d.]+ +([\d.]+) ",
                comparison.report(self.rows), re.M):
            group = ages.setdefault((duty, duty != "no" and clients == "16"), ([], []))
            group[0].append(float(freshness))
            group[1].append(float(rotation))
        self.assertEqual([24, 8, 16], [len(group[0]) for group in ages.values()])
        for name, to in (("README.md", "to"), ("README.zh-CN.md", "\u81f3")):
            text = (ROOT / name).read_text(encoding="utf-8")
            for group in ages.values():
                cells = " | ".join(f"{min(values):.3f} {to} {max(values):.3f}" for values in group)
                with self.subTest(page=name, cells=cells):
                    self.assertIn(cells, text)


if __name__ == "__main__":
    unittest.main()
