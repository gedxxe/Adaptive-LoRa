# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
import csv
import fnmatch
import math
from pathlib import Path
import tempfile
import unittest
from concurrent.futures import ThreadPoolExecutor
from unittest import mock

from tools import v9_study, v10_study as study


def middle(cell, arm):
    return study.study6_setting(cell, arm) or study.grid(cell, arm)[0]


def manifest():
    table = {cell: {arm: middle(cell, arm) for arm in study.baselines_of(cell)} for cell in study.CELLS}
    return {"design_sha256": study.design_id(), "baselines_sha256": "", "seed_range": [1, 60], "edges": study.edges(table), "limits": [], "settings": table}


class PlanSeven(unittest.TestCase):
    def test_cells(self):
        self.assertEqual(len(study.CELLS), 123)
        self.assertEqual(len({tuple(sorted(cell.items())) for cell in study.CELLS.values()}), 123)
        self.assertEqual({cell: study.CELLS[cell] for cell in v9_study.PLANE}, {cell: v9_study.CELLS[cell] for cell in v9_study.PLANE})
        # The boundary: four loads at four limits for two Client counts.
        for clients in (64, 128):
            for limit in ("05", "1", "2", "none"):
                self.assertEqual({study.CELLS[f"{clients}-{limit}{load}"]["period_mix"] for load in ("", "-all900", "-half60", "-all60")},
                                 {f"two_class:60:900:{share}" for share in (0, 0.2, 0.5, 1)})
                self.assertEqual(study.CELLS[f"{clients}-{limit}-length"]["length_loss"], 1)

    def test_arms_and_their_options(self):
        self.assertNotIn("known-times", study.arms_of("64-1-poisson"))
        self.assertEqual(study.arms_of("64-1"), tuple(study.ARMS))
        for cell in ("64-1-length", "64-1-jam5", "64-1-all300"):
            self.assertEqual(study.baselines_of(cell), ("dense", "aloha", "sense"))
        self.assertIn("slotted", study.arms_of("64-1-loss"))
        with mock.patch.dict(study.ARMS, {"no-x": study.ARMS["v10"]}), mock.patch.object(study, "PARTS", {"x": ({}, ("*-bloss",))}):
            self.assertEqual([("no-x" in study.arms_of(cell)) for cell in ("64-1", "64-1-bloss", "64-1-loss")], [True, True, False])
        dense = study.options_for("64-1", "dense", (4, 0, 0, 0.5, 0.25, 240, 60))
        self.assertEqual((dense["fixed_dense"], dense["fixed_hold_s"], dense["fixed_guard_us"], dense["fixed_sync_s"], dense["fixed_slot_weight"]),
                         (1, 240, 48000, 60, 0.25))
        self.assertEqual(study.options_for("64-1", "calendar", (2, 0, 0, 1)), v9_study.options_for("64-1", "calendar", (2, 0, 0, 1)))
        self.assertEqual(study.options_for("64-1", "aloha", (9, 5, 3, 60, 0)), v9_study.options_for("64-1", "aloha", (9, 5, 3, 60, 0)))
        self.assertEqual(study.options_for("64-1", "sense", (9, 5, 3, 60, 0))["aloha_sense"], 1)
        self.assertEqual(study.options_for("64-1-queue8", "dense", (4, 0, 1, 0.5, 0.5, 240, 0))["newest_first"], 1)
        self.assertEqual(study.options_for("64-1", "known-times", (7, 0, 0, -1))["fixed_phase"], 1)
        self.assertEqual(study.options_for("64-1", "known-times", (7, 0, 0, 0))["fixed_phase"], 2)
        self.assertNotIn("fixed_weight", study.options_for("64-1", "known-times", (7, 0, 0, 0)))

    def test_seeds(self):
        self.assertEqual(study.HELD_OUT_SEEDS, range(9900, 9940))
        self.assertTrue(set(study.HELD_OUT_SEEDS).isdisjoint({*v9_study.TUNE_SEEDS, *v9_study.HELD_OUT_SEEDS}))
        self.assertEqual(v9_study.seeds_for("confirm", held_out=study.HELD_OUT_SEEDS), study.HELD_OUT_SEEDS)

    def test_every_grid_lies_on_its_ladders_and_starts_with_study_6(self):
        for cell in study.CELLS:
            for arm in study.baselines_of(cell):
                settings = study.grid(cell, arm)
                self.assertTrue(all(study.valid(cell, arm, setting) for setting in settings), (cell, arm))
                old = study.study6_setting(cell, arm)
                if old is not None:
                    self.assertTrue(study.valid(cell, arm, old))
                    self.assertTrue(arm == "calendar" or old in settings)

    def test_search_leaves_the_grid_and_reports_an_end(self):
        # Age falls with more repeats without end, and is best at a hold of 1,920 s, which the grid does not hold.
        def run(cell, arm, seed, setting):
            return 2 - 0.01 * setting[0] + abs(math.log(setting[5] / 1920)) + 0.001 * sum(setting[1:2])
        with ThreadPoolExecutor(1) as pool:
            search = study.Search(pool, run)
            setting, score = search.tune("64-1", "dense")
        self.assertEqual((setting[0], setting[5]), (15, 1920))
        self.assertNotIn(1920, {candidate[5] for candidate in study.grid("64-1", "dense")})
        self.assertAlmostEqual(score, math.log(2 - 0.15))
        self.assertEqual(study.edges({"64-1": {"dense": setting}}), [["64-1", "dense", 0, 15]])
        self.assertEqual(study.edges({"64-1": {"dense": (0, 0, 0, 0, 0, 240, 0)}}), [])

    def test_a_looser_limit_gets_the_better_setting_of_a_stricter_one(self):
        chain = study.limit_chains()[0]
        self.assertEqual(chain, [f"16-{limit}" for limit in ("05", "07", "1", "2", "5", "10", "none")])
        good, bad = (9, 5, 3, 60, 0), (9, 5, 1, 20, 0)
        table = {cell: {arm: (bad if arm == "aloha" else middle(cell, arm)) for arm in study.baselines_of(cell)} for cell in study.CELLS}
        table["16-05"]["aloha"] = good
        ages = {good: 1.0, bad: 1.5}
        logs = {(cell, arm): math.log(ages.get(setting, 2) if arm == "aloha" else 2) for cell, arms in table.items() for arm, setting in arms.items()}
        self.assertIn(["16-05", "16-07", "aloha", 1.5], [[*fault[:3], round(fault[3], 9)] for fault in study.limit_faults(logs)])
        with ThreadPoolExecutor(1) as pool:
            study.Search(pool, lambda cell, arm, seed, setting: ages.get(setting, 2) if arm == "aloha" else 2).carry(table, logs)
        self.assertEqual({table[cell]["aloha"] for cell in chain}, {good})
        self.assertEqual(study.limit_faults(logs), [])

    def test_tuning_goes_on_where_it_stopped(self):
        few = {cell: study.CELLS[cell] for cell in ("16-05", "16-07")}
        with tempfile.TemporaryDirectory() as temp, ThreadPoolExecutor(1) as pool, mock.patch.object(study, "CELLS", few):
            out = Path(temp)
            engine, calls, shift = None, [], 0
            probes = study.PROBES | {"cells": ("16-05",)}
            def run(engine, cell, arm, seed, setting):
                calls.append((cell, setting))
                if stop and cell == "16-07":
                    raise RuntimeError("stopped")
                return {"age": 1 + shift + setting[0] / 100}
            with mock.patch.object(study, "simulate", run), mock.patch.object(study, "PROBES", probes), mock.patch("builtins.print"):
                stop = True
                with self.assertRaisesRegex(RuntimeError, "stopped"):
                    study.tune_to(pool, engine, out)
                stop = False
                calls.clear()
                study.tune_to(pool, engine, out)
                self.assertLessEqual({cell for cell, _ in calls[len(study.baselines_of("16-05")):]}, {"16-07"})
                settings = study.json.loads((out / "settings.json").read_text(encoding="ascii"))
                study.validate_settings(settings)
                with mock.patch.object(study, "FROZEN_SETTINGS", settings):
                    study.check_engine(engine)
                    shift = 1  # An engine with other baselines.
                    with self.assertRaisesRegex(ValueError, "baselines of this engine"):
                        study.check_engine(engine)
                with self.assertRaisesRegex(SystemExit, "other baselines"):
                    study.tune_to(pool, engine, out)
                # A repair of the calendar turns the order of its finalists. The other winners stay.
                turned = lambda engine, cell, arm, seed, setting: (calls.append((arm, seed)), {
                    "age": 3 - setting[0] / 100 if arm in study.REPAIRED else 1 + setting[0] / 100})[1]
                calls.clear()
                with mock.patch.object(study, "simulate", turned):
                    study.tune_again(pool, engine, out, out / "again")
                again = study.json.loads((out / "again/settings.json").read_text(encoding="ascii"))
                study.validate_settings(again)
                self.assertNotEqual(again["baselines_sha256"], settings["baselines_sha256"])
                finalists = study.finalists(out, "dense")
                for cell, arms in again["settings"].items():
                    for arm, setting in arms.items():
                        if arm in study.REPAIRED:
                            self.assertEqual(setting[0], max(found[0] for found in finalists[cell]))
                        else:
                            self.assertEqual(setting, settings["settings"][cell][arm])
                with (out / "tuning.csv").open(encoding="ascii") as stream:
                    lines = stream.readlines()
                (out / "tuning.csv").write_text("".join(line for line in lines if not line.startswith("16-07,dense,")), encoding="ascii")
                with self.assertRaisesRegex(SystemExit, "no finalists for 16-07/dense .1 in total"):
                    study.tune_again(pool, engine, out, out / "third")

    def test_settings_file(self):
        with self.assertRaisesRegex(ValueError, "no tuned settings"):
            study.validate_settings({})
        good = manifest()
        self.assertEqual(set(study.validate_settings(good)), set(study.CELLS))
        for key, value, message in (("design_sha256", "0", "cover this study"), ("edges", [["16-05", "dense", 0, 15]], "does not name")):
            with self.assertRaisesRegex(ValueError, message):
                study.validate_settings(good | {key: value})
        good["settings"]["16-05"]["aloha"] = (9, 5, 5, 60, 0)
        with self.assertRaisesRegex(ValueError, "invalid baseline setting"):
            study.validate_settings(good)
        if study.FROZEN_SETTINGS:
            study.validate_settings(study.FROZEN_SETTINGS)

    def test_each_part_of_the_rule_has_one_arm_without_it(self):
        self.assertEqual(set(study.RULE), set(study.PARTS))
        for part, (off, patterns) in study.PARTS.items():
            self.assertEqual(off, {part: 0})
            self.assertEqual(study.options_for("64-1", f"no-{part}"), study.options_for("64-1", "v10") | off)
            self.assertIn(f"no-{part}", study.arms_of("64-1"))
            for pattern in patterns:
                cells = [cell for cell in study.CELLS if fnmatch.fnmatchcase(cell, pattern)]
                self.assertTrue(cells, pattern)
                self.assertTrue(all(f"no-{part}" in study.arms_of(cell) for cell in cells))

    def test_confirmation_needs_the_rule_the_hypotheses_and_the_notes(self):
        settings = {"edges": [["16-05", "dense", 0, 15]], "limits": [["16-05", "16-07", "aloha", 1.01]]}
        plan = {"RULE": {}, "PARTS": {}, "HYPOTHESES": {}, "NOTES": {}, "FROZEN_SETTINGS": settings}
        for key, value, message in (("RULE", {"v9_open": 1}, "RULE and PARTS"), ("PARTS", {"open": ({"v9_open": 0}, ())}, "RULE and PARTS"),
                                    ("HYPOTHESES", {"dense": ()}, "hypotheses"), ("NOTES", {"*/dense": "-"}, "NOTES for 16-05/dense, 16-07/aloha")):
            with mock.patch.multiple(study, **plan), self.assertRaisesRegex(ValueError, message):
                study.require_plan()
            plan[key] = value
        with mock.patch.multiple(study, **plan), self.assertRaisesRegex(ValueError, r"NOTES for 16-07/aloha \(1 in total\)"):
            study.require_plan()
        with mock.patch.multiple(study, **plan | {"NOTES": {"*/dense": "-", "16-07/aloha": "-"}}):
            study.require_plan()

    def test_results_have_the_new_outcomes_and_no_known_times_with_random_samples(self):
        few = {cell: study.CELLS[cell] for cell in ("64-1", "64-2", "64-1-poisson")}
        with tempfile.TemporaryDirectory() as temp, mock.patch.multiple(study, CELLS=few, HYPOTHESES={}):
            seeds = (1, 2)
            rows = {job: dict.fromkeys(study.FIELDS, 1 + job[2] / 10 + (job[0] == "64-2")) for job in study.jobs_for(seeds)}
            # v10 / dense: younger in 64-1, older in 64-2, open in 64-1-poisson.
            for cell, ages in (("64-1", (0.5, 0.51)), ("64-2", (9.0, 9.1)), ("64-1-poisson", (0.5, 2.4))):
                for seed, age in zip(seeds, ages, strict=True):
                    rows[cell, "v10", seed] = rows[cell, "v10", seed] | {"age": age}
                    rows[cell, "dense", seed] = rows[cell, "dense", seed] | {"age": 2.0 if cell == "64-2" else 1.0}
            with mock.patch.object(study, "HYPOTHESES", {"dense": ((("64-1",), "dense", "younger"),)}):
                study.write_results(study, Path(temp), rows, seeds, "explore")
            with (Path(temp) / "counts.csv").open(encoding="ascii", newline="") as stream:
                counts = {(row["arm"], row["result"]): (int(row["count"]), row["cells"]) for row in csv.DictReader(stream)}
            with (Path(temp) / "map.csv").open(encoding="ascii", newline="") as stream:
                table = list(csv.DictReader(stream))
            with (Path(temp) / "limits.csv").open(encoding="ascii", newline="") as stream:
                faults = list(csv.DictReader(stream))
        self.assertEqual({key[1]: value for key, value in counts.items() if key[0] == "dense"},
                         {"v10 younger": (1, "64-1"), "v10 older": (1, "64-2"), "open": (1, "64-1-poisson"),
                          "no test": (2, "64-2 64-1-poisson")})
        self.assertEqual({arm for arm, _ in counts}, {"dense", "v9", "aloha"})
        self.assertEqual({row["cell"] for row in table if row["arm"] == "known-times"}, {"64-1", "64-2"})
        self.assertTrue({"older_than_2", "older_than_3", "v10_over_arm"} <= table[0].keys())
        self.assertEqual({row["arm"] for row in faults}, set(study.BASELINES))

    def test_hypotheses_use_only_pairs_that_the_plan_runs(self):
        runs = {(cell, arm) for cell, arm, _ in study.jobs_for((1,))}
        for family, tests in study.HYPOTHESES.items():
            self.assertEqual(len(set(tests)), len(tests), family)
            for cells, arm, direction in tests:
                self.assertIn(direction, ("younger", "older"))
                self.assertTrue(cells and cells in study.POOLED, (family, arm))
                self.assertEqual({(cell, name) for cell in cells for name in (arm, "v10")} - runs, set(), family)
        self.assertFalse(any(cell.endswith("-drift") for cells, _, _ in study.HYPOTHESES["dense"] for cell in cells))


if __name__ == "__main__":
    unittest.main()
