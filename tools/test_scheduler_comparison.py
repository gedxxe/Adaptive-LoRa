# SPDX-License-Identifier: GPL-3.0-only
"""Tests for the closed forms and the plot data of the scheduler comparison."""
import math
import random
import re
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

    def test_reference_factors(self):
        # Without the constant terms, equal links separate into even spacing and demand split.
        delay, comparison.FRAME_DELAY_S = comparison.FRAME_DELAY_S, 0.0
        self.addCleanup(setattr, comparison, "FRAME_DELAY_S", delay)
        nodes = [(60.0, 7, -4.0)] * 4 + [(900.0, 7, -4.0)] * 16
        chance = comparison.poll_success(7, -4.0)[1]
        split = sum(p ** -0.5 for p, _, _ in nodes) ** 2 / (len(nodes) * sum(1 / p for p, _, _ in nodes))
        self.assertAlmostEqual(split, 0.652, places=3)
        ratio = comparison.reference_age(nodes, 0.1, 0) / comparison.rotation_age(nodes, 0.1, 0)
        self.assertAlmostEqual(ratio, split / (2 - chance), places=9)

    def test_learned_load_is_the_estimator_inversion(self):
        self.assertAlmostEqual(comparison.learned_load(0.7, 1.0), 0.7)
        self.assertAlmostEqual(comparison.learned_load(1e6, 0.808), -math.log(1 - 0.808))

    def test_report(self):
        text = comparison.report(self.rows)
        for printed in ("all: median |error| 5.3 %", "range -21.0 to -1.2 %",
                        "lower mean age with FRESHNESS: 46 of 48",
                        "gain -1.9 to 28.4 %", "gain 7.7 to 16.9 %", "gain 11.3 to 21.0 %", "gain 17.7 to 26.1 %",
                        "demand weight -2.7 to +0.1 points", "below 0 in 10 of 16, above 0 in 0",
                        "longest gap 5.1 h with ROTATION and 9.2 h with FRESHNESS",
                        "longest gap 43 sent frames with ROTATION and 86 with FRESHNESS, bound 213",
                        "known periods 28.6 to 43.0 % below", "even spacing alone 20.4 to 21.2 %"):
            with self.subTest(printed=printed):
                self.assertIn(printed, text)

    def test_figures_name_the_model_version(self):
        self.assertIn(f"% Model version: {comparison.VERSION}, {comparison.RAW.relative_to(ROOT).as_posix()}",
                      comparison.DATA.read_text(encoding="utf-8"))
        self.assertIn(comparison.VERSION, (ROOT / "docs/references/README.md").read_text(encoding="utf-8"))
        self.assertIn("iteration-087", comparison.RAW.name)

    def test_page_quotes_the_report(self):
        """Every range, count and gap that the page takes from the grid is computed again from the rows."""
        page = " ".join(PAGE.read_text(encoding="utf-8").split()).replace("\N{MINUS SIGN}", "-")
        text = comparison.report(self.rows)
        quoted = ["R+N-1", "46 of 48"]
        quoted += re.findall(r"scenarios, load .*?gain (-?[\d.]+ to [\d.]+ %)", text)
        quoted += re.findall(r"scenarios, load .*?demand weight ([+-][\d.]+ to [+-][\d.]+) points", text)
        quoted += [f"| {n}, SF7 | {rotation} | {freshness} | {bound} |" for n, rotation, freshness, bound in re.findall(
            r"(\d+) Clients, SF7: longest gap (\d+) sent frames with ROTATION and (\d+) with FRESHNESS, bound (\d+)", text)]
        quoted += [f"{hours} h" for hours in re.search(
            r"longest gap ([\d.]+) h with ROTATION and ([\d.]+) h with FRESHNESS", text).groups()]
        self.assertEqual(15, len(quoted))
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
