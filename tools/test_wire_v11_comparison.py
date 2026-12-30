# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE

import math
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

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

    def test_depth_eight_arms_number_refused_samples(self):
        for cell in comparison.agreement.joint.CELLS:
            for arm in (*comparison.agreement.ARMS, "before", "after"):
                with self.subTest(cell=cell, arm=arm):
                    options, _ = comparison.agreement.schedule("queue", cell, arm)
                    self.assertEqual(options["queue_depth"], 8)
                    self.assertEqual(options["count_refused"], 1)
        for cell in comparison.agreement.PLAN7.CELLS:
            for arm in comparison.agreement.ARMS:
                options, _ = comparison.agreement.schedule("plan7", cell, arm)
                if options["queue_depth"] == 8:
                    self.assertEqual(options["count_refused"], 1)
        with patch.object(comparison, "measure_delivery", return_value=([1.0], {})) as measure:
            for cell in comparison.agreement.joint.CELLS:
                for arm, rescue in comparison.ARMS.items():
                    with self.subTest(cell=cell, arm=arm):
                        comparison.measured_queue(None, None, cell, arm, comparison.JOINT_SEEDS[0])
                        options = measure.call_args.args[2]
                        self.assertEqual(options["rescue"], rescue)
                        self.assertEqual(options["count_refused"], 1)
        for cell, (_, _, depth) in comparison.SHARE_CELLS.items():
            for arm in comparison.ARMS:
                with self.subTest(cell=cell, arm=arm):
                    self.assertEqual(comparison.share_options(cell, arm)["count_refused"], int(depth == 8))

    def test_sweep_keeps_all_plan7_arms_and_existing_conditions(self):
        keys = list(comparison.sweep_keys())
        self.assertEqual(len(keys), 1424 + 123 * 4 * 2)
        self.assertEqual(len(keys), len(set(keys)))
        self.assertTrue(set(comparison.keys("queue")) <= set(keys))
        self.assertTrue(set(key[3] for key in keys).isdisjoint(comparison.agreement.joint.EVALUATION_SEEDS))
        self.assertEqual(comparison.shard("2/3"), (2, 3))

    def test_sweep_parts_use_disjoint_keys(self):
        keys = list(comparison.sweep_keys())[:5]
        with tempfile.TemporaryDirectory() as temp, patch.object(comparison, "sweep_keys", return_value=keys):
            parts = []
            with patch.object(comparison, "sweep_row", side_effect=lambda _engine, _observer, key:
                              dict(zip(comparison.IDENTITY, key, strict=True))):
                for index in (1, 2):
                    out = Path(temp, f"part-{index}.csv.gz")
                    comparison.sweep_rows(None, None, out, 2, (index, 2))
                    parts.append([comparison.key_of(row) for row in comparison.read_rows(out)])
        self.assertEqual(parts, [keys[::2], keys[1::2]])

    def test_sweep_resumes_completed_runs(self):
        keys = list(comparison.sweep_keys())[:2]
        with tempfile.TemporaryDirectory() as temp, patch.object(comparison, "sweep_keys", return_value=keys):
            root = Path(temp)
            engine = root / "engine"
            engine.write_bytes(b"test engine")
            out = root / "sweep.csv.gz"
            with patch.object(comparison, "sweep_row", side_effect=lambda _engine, _observer, key:
                              dict(zip(comparison.IDENTITY, key, strict=True))) as run:
                comparison.sweep_rows(engine, engine, out, 2, None, root / "resume")
                first = out.read_bytes()
                comparison.sweep_rows(engine, engine, out, 2, None, root / "resume")
                self.assertEqual(run.call_count, len(keys))
                self.assertEqual(out.read_bytes(), first)

    def test_final_archives_reproduce_development_and_judgement(self):
        rows = comparison.read_rows(comparison.ARCHIVE)
        self.assertEqual(len(rows), 2568)
        for row in rows:
            part, cell, arm, _ = comparison.key_of(row)
            depth_eight = part == "queue" or part == "share" and comparison.SHARE_CELLS[cell][2] == 8
            if part == "plan7":
                options, _ = comparison.agreement.schedule(part, cell, arm)
                depth_eight = options["queue_depth"] == 8
            if depth_eight:
                self.assertEqual(row["count_refused"], "1")
        self.assertIn("0.665 [0.609, 0.730] | 38 / 0 / 2", comparison.summary(rows))
        judgement = comparison.read_rows(comparison.JUDGEMENT)
        self.assertIn("0.947 [0.918, 0.974]", comparison.judgement_summary(judgement))
        with self.assertRaisesRegex(ValueError, "every depth, cell, seed and arm"):
            comparison.judgement_summary(judgement[:-1])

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
