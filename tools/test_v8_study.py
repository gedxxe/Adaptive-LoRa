# SPDX-License-Identifier: GPL-3.0-only
"""Check the wire-v8 study design and its reporting."""

import io
import math
from pathlib import Path
import unittest
from unittest.mock import patch

from tools import v8_study


class V8StudyTest(unittest.TestCase):
    def test_stock_fifo_counts_refused_samples(self):
        fifo = {name for name in v8_study.CELLS if name.endswith("-fifo")}
        self.assertEqual(fifo, {"64-on-fifo", "64-half-fifo", "128-on-fifo", "128-half-fifo"})
        for name in fifo:
            with self.subTest(cell=name):
                lines = v8_study.CELLS[name].splitlines()
                self.assertIn("queue_depth=8", lines)
                self.assertIn("keep_sample=1", lines)
                self.assertIn("count_refused=1", lines)


    def test_fourth_plan_schedules_all_ablation_cells_and_limits_gated_control(self):
        self.assertEqual(list(v8_study.SEEDS), list(range(9400, 9440)))
        self.assertEqual(list(v8_study.TEST_SEEDS), list(range(61, 66)))
        self.assertEqual(v8_study.ARMS["aloha"], ("ALOHA", "FIXED_LINK", "aloha_delay_max_s=15\n"))
        planned = set(v8_study.study_arms())
        self.assertEqual({cell for cell, arm in planned if arm == "fixed-tdma-gated"},
                         {"16-duty", "16-duty-on", "64-duty", "64-duty-on", "128-duty", "128-duty-on"})
        for arm in v8_study.ABLATION_ARMS.values():
            self.assertEqual({cell for cell, planned_arm in planned if planned_arm == arm}, set(v8_study.CELLS))

    def test_report_tests_both_v7_modes_and_includes_every_planned_arm(self):
        seeds = v8_study.TEST_SEEDS
        planned = v8_study.study_arms()
        ages = {"v7-rotation": 3.5, "v7-freshness": 2, "fixed-tdma": 4, "fixed-tdma-gated": 8}
        rows = {(cell, arm, seed): dict.fromkeys(v8_study.FIELDS, ages.get(arm, 1))
                for cell, arm in planned for seed in seeds}
        for seed in seeds:
            rows["16-on", "v7-freshness", seed]["age/T"] = 0.5
            for cell in v8_study.DUTY_CELLS:
                rows[cell, "no-pacing", seed]["age/T"] = 4

        families, _ = v8_study.paired_tests(rows, seeds)
        self.assertEqual(len(families["H1"][0]), 52)
        self.assertEqual(len(families["H2"][0]), 21)
        self.assertEqual(families["H2"][0]["64-duty"], [math.log(4)] * len(seeds))
        self.assertEqual(families["H5"][0]["pacing"], [math.log(4)] * len(seeds))
        with patch.object(v8_study, "holm_bonferroni", wraps=v8_study.holm_bonferroni) as adjust:
            output = io.StringIO()
            v8_study.write_report(output, Path(__file__), rows, seeds, 1)
        self.assertEqual(len(adjust.call_args_list[0].args[0]), 52)
        report = output.getvalue()
        self.assertIn("H1 NOT SUPPORTED (51/52 comparisons passed Holm)", report)
        self.assertIn("16-on,v7-freshness,0.5", report)
        self.assertIn(f"pacing,26,{4 ** (6 / 26):.6g},", report)
        means = report.split("Arithmetic means over seeds", 1)[1].split("Hypothesis tests", 1)[0]
        actual = {tuple(line.split(",")[:2]) for line in means.splitlines()[2:] if line}
        self.assertEqual(actual, set(planned))
