# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Check the wire-v8 study design and its reporting."""

import csv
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

    def test_every_cell_has_the_best_setting_of_the_archived_sweep(self):
        self.assertEqual(list(v8_study.TUNED), list(v8_study.CELLS))
        path = v8_study.ROOT / "logs/test/iteration-089-wire-v8-v5-selection.csv"
        with path.open(encoding="ascii", newline="") as stream:
            rows = list(csv.DictReader(stream))
        settings = {(cell, "aloha", str(sf), str(delay)) for cell in v8_study.CELLS for sf, delay in v8_study.ALOHA_SETTINGS}
        settings |= {(cell, "fixed-tdma", str(step), "") for cell in v8_study.CELLS for step in v8_study.TDMA_STEPS}
        self.assertEqual(len(rows), len(settings))
        self.assertEqual({(r["cell"], r["arm"], r["sf_or_step"], r["delay_max_s"]) for r in rows}, settings)
        self.assertEqual(v8_study.selected(rows), v8_study.TUNED)

    def test_sweep_runs_each_setting_with_the_test_seeds(self):
        def age(engine, cell, arm, seed, options):
            self.assertIn(seed, v8_study.TEST_SEEDS)
            best = "aloha_sf=8\naloha_delay_max_s=5\n" if arm == "aloha" else "fixed_link_step=2\n"
            return {"age/T": 0.5 if best in options else 1}
        with patch.object(v8_study, "simulate", side_effect=age) as simulate:
            rows = v8_study.select_settings(None, 1)
        self.assertEqual(set(v8_study.selected(rows).values()), {(8, 5, 2)})
        self.assertEqual(simulate.call_count, 24 * 31 * 5)  # The threshold cells repeat 64-weak.

    def test_arms_use_the_tuned_setting_and_the_references_do_not(self):
        for cell, (sf, delay, step) in v8_study.TUNED.items():
            with self.subTest(cell=cell):
                self.assertEqual(v8_study.arm_options(cell, "aloha"), f"aloha_sf={sf}\naloha_delay_max_s={delay}\n")
                self.assertEqual(v8_study.arm_options(cell, "aloha-sf10"), "aloha_delay_max_s=20\n")
                self.assertEqual(v8_study.arm_options(cell, "fixed-tdma"), f"{v8_study.V8}fixed_link_step={step}\n")
                self.assertEqual(v8_study.arm_options(cell, "fixed-tdma-gated"),
                                 f"{v8_study.V8}v8_fixed_gated=1\nfixed_link_step={step}\n")
                self.assertEqual(v8_study.arm_options(cell, "fixed-tdma-base"), v8_study.V8)

    def test_fifth_plan_schedules_all_ablation_cells_and_limits_gated_control(self):
        self.assertEqual(list(v8_study.SEEDS), list(range(9500, 9540)))
        self.assertEqual(list(v8_study.TEST_SEEDS), list(range(61, 66)))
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
        compared = {name.split("/")[-1] for family in families.values() for name in family[0]}
        self.assertFalse(compared & {"aloha-sf10", "fixed-tdma-base"})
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
