# SPDX-License-Identifier: GPL-3.0-only
import json
import math
from pathlib import Path
import tempfile
import unittest

from tools import v9_study as study


class StudyDesign(unittest.TestCase):
    def test_grid(self):
        self.assertEqual(len(study.CELLS), 61)
        self.assertEqual(len(study.ARMS), 8)
        self.assertEqual(len({tuple(s.items()) for s in study.CELLS.values()}), 61)
        for anchor in study.ANCHORS:
            for variant, change in study.VARIANTS.items():
                self.assertEqual(study.CELLS[f"{anchor}-{variant}"], study.CELLS[anchor] | change)
        for predictions in study.HYPOTHESES.values():
            for cell, arm, _ in predictions:
                self.assertIn(cell, study.CELLS)
                self.assertIn(arm, study.ARMS)

    def test_seed_ranges(self):
        self.assertEqual(list(study.seeds_for("benchmark")), [1, 2])
        self.assertEqual(study.seeds_for("confirm"), range(9600, 9640))
        self.assertTrue(set(study.HELD_OUT_SEEDS).isdisjoint(study.TUNE_SEEDS))
        self.assertTrue(set(study.EXPLORE_SEEDS).issubset(study.TUNE_SEEDS))
        self.assertEqual(study.seeds_for("explore", 18, 3), range(18, 21))
        for mode, start, count in (("explore", 9600, 2), ("explore", 20, 2),
                                   ("explore", 1, 1), ("benchmark", 9600, 2),
                                   ("confirm", 1, 20)):
            with self.subTest(mode=mode, start=start, count=count), self.assertRaises(ValueError):
                study.seeds_for(mode, start, count)

    def test_baseline_settings_and_queue(self):
        cell = "64-1-queue8"
        for arm in study.ARMS:
            options = study.options_for(cell, arm)
            self.assertEqual(options["queue_depth"], 8)
            self.assertEqual(options["paced_duty"], 1)
            self.assertEqual(options["tx_watchdog_reserve"], 1)
            self.assertEqual(options["model_duty_ppm"], 10000)
            if options["frame_format"] == "v9":
                self.assertEqual(options["newest_first"], 1)
        self.assertEqual(study.options_for(cell, "v8").get("newest_first", 0), 0)
        fixed = study.options_for(cell, "calendar", (2, 1, 1))
        self.assertEqual((fixed["fixed_repeats"], fixed["fixed_link_step"], fixed["newest_first"]), (2, 1, 1))
        slotted = study.options_for(cell, "slotted", (9, 15, 4, 60, 0))
        self.assertEqual((slotted["aloha_slotted"], slotted["aloha_sf"], slotted["aloha_sends"]), (1, 9, 4))
        self.assertEqual(study.options_for("64-1", "fixed-span")["v9_frames_min"], 16)
        self.assertEqual(study.options_for("64-1", "fixed-span")["v9_frames_max"], 16)
        self.assertEqual(study.options_for("64-1", "v9")["queue_depth"], 0)

    def test_manifest_requires_every_cell_and_valid_settings(self):
        settings = {cell: {arm: study.screen_settings(cell, arm)[0] for arm in study.BASELINES}
                    for cell in study.CELLS}
        manifest = {"design_sha256": study.design_id(), "seed_range": [1, 60], "settings": settings}
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "settings.json"
            path.write_text(json.dumps(manifest), encoding="ascii")
            self.assertEqual(set(study.load_settings(path)), set(study.CELLS))
            settings["16-05"]["aloha"] = (11, 5, 1, 20, 0)
            path.write_text(json.dumps(manifest), encoding="ascii")
            with self.assertRaisesRegex(ValueError, "invalid baseline setting"):
                study.load_settings(path)
            del settings["16-05"]
            path.write_text(json.dumps(manifest), encoding="ascii")
            with self.assertRaisesRegex(ValueError, "cover this study"):
                study.load_settings(path)

    def test_paired_direction_uses_v9_as_numerator(self):
        cell = "64-2"
        rows = {(cell, "v9", 1): {"age": 1}, (cell, "calendar", 1): {"age": 2},
                (cell, "v9", 2): {"age": 8}, (cell, "calendar", 2): {"age": 4}}
        first, second = study.compare(rows, (1, 2), cell, "calendar")
        self.assertAlmostEqual(first, -math.log(2))
        self.assertAlmostEqual(second, math.log(2))
