# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""The report holds the tables and the verdicts of the archived confirming run of wire v9."""
import ast
import collections
import csv
import gzip
import json
import math
from pathlib import Path
import statistics
import unittest

from tools import v9_study, v9_tables

ROOT = Path(__file__).resolve().parents[1]
ARCHIVE = ROOT / "logs/test"


class V9TablesTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.page = (ROOT / "docs/research/README.md").read_text(encoding="utf-8")
        with (ARCHIVE / "iteration-090-wire-v9-hypotheses.csv").open(encoding="utf-8", newline="") as file:
            cls.tests = list(csv.DictReader(file))

    def test_run(self):
        seeds = {key: set(rows) for key, rows in v9_tables.runs().items()}
        self.assertEqual({(cell, arm) for cell in v9_study.CELLS for arm in v9_study.ARMS}, set(seeds))
        self.assertTrue(all(value == set(v9_study.HELD_OUT_SEEDS) for value in seeds.values()))

    def test_every_row_of_the_report(self):
        lines = set(self.page.splitlines())
        for name in ("parts", "bound"):  # The page shows the other tables for wire v10.
            for line in v9_tables.TABLES[name]().splitlines():
                with self.subTest(table=name, line=line):
                    self.assertIn(line, lines)

    def test_calendars_of_the_later_checks(self):
        repeats = v9_tables.read_ages(v9_tables.REPEATS)
        self.assertEqual(set(v9_study.CELLS), set(repeats))
        ratio = {cell: v9_tables.paired(ages, v9_tables.ages(cell, "calendar"))[0] for cell, ages in repeats.items()}
        self.assertTrue(all(abs(ratio[cell] - 1) < 0.0005 for cell in v9_study.PLANE))
        self.assertTrue(all(0.976 <= ratio[f"{anchor}-loss"] <= 0.987 for anchor in v9_study.ANCHORS))
        for cell in v9_study.CHANGED:  # H2 against the stronger calendar.
            with self.subTest(cell=cell):
                self.assertLess(v9_tables.paired(v9_tables.ages(cell, "v9"), repeats[cell])[2], 1)

        # The calendar with known sampling times was judged with the setting that is best on the other seeds.
        with v9_tables.KNOWN_TIMES.open(encoding="ascii", newline="") as file:
            rows = list(csv.DictReader(file))
        for cell in v9_study.PLANE:
            logs = collections.defaultdict(list)
            for row in rows:
                if (row["cell"], row["stage"]) == (cell, "pick"):
                    logs[row["repeats"], row["sf_steps"]].append((int(row["seed"]), math.log(float(row["age"]))))
            with self.subTest(cell=cell):
                settings = {(str(repeats), str(sf_steps)) for repeats in (2, 3, 7, 15) for sf_steps in (0, 1)}
                self.assertEqual(settings, set(logs))
                for values in logs.values():
                    self.assertEqual(list(range(1, 11)), [seed for seed, _ in values])
                best = min(logs, key=lambda setting: statistics.fmean(value for _, value in logs[setting]))
                judged = [row for row in rows if (row["cell"], row["stage"]) == (cell, "test")]
                self.assertEqual({best}, {(row["repeats"], row["sf_steps"]) for row in judged})
                self.assertEqual(list(v9_study.HELD_OUT_SEEDS), [int(row["seed"]) for row in judged])

    def test_verdicts(self):
        count = collections.Counter((row["family"], row["supported"] == "True") for row in self.tests)
        claims = json.loads((ROOT / "tools/experiments/claims.json").read_text(encoding="utf-8"))["claims"]
        for number, family in enumerate(("calendar", "changed", "even-calendar", "irregular", "aloha", "parts", "drift"), 1):
            passed, total = count[family, True], count[family, True] + count[family, False]
            with self.subTest(family=family):
                self.assertRegex(self.page, rf"\| `H{number}` \| .* \| {passed} of {total} \|")
                claim, = [c for c in claims if c["id"].startswith(f"V9-H{number}-")]
                self.assertIn(f"{passed} of {total} passed", claim["scope"])
                self.assertEqual("SUPPORTED" if passed == total else "REFUTED", claim["status"])

    def test_aloha_of_the_first_run(self):
        """How much older ALOHA was with the settings of the first run than with the corrected ones, on its seeds."""
        with gzip.open(ARCHIVE / "iteration-090-wire-v9-first-runs.csv.gz", "rt", encoding="ascii", newline="") as file:
            first = {(row["cell"], row["arm"], row["seed"]): float(row["age"]) for row in csv.DictReader(file)}
        logs = collections.defaultdict(list)
        with (ARCHIVE / "iteration-092-wire-v9-first-run-aloha.csv").open(encoding="ascii", newline="") as file:
            for row in csv.DictReader(file):
                key = row["cell"], row["arm"]
                self.assertEqual(first[*key, row["seed"]], float(row["first_age"]))
                self.assertEqual(v9_study.FROZEN_SETTINGS["settings"][row["cell"]][row["arm"]], ast.literal_eval(row["corrected_setting"]))
                logs[key].append(math.log(float(row["first_age"]) / float(row["corrected_age"])))
        self.assertEqual({40}, {len(values) for values in logs.values()})
        ratio = {key: "{:.2f} [{:.2f}, {:.2f}]".format(*v9_study.ratio_interval(values)) for key, values in logs.items()}
        worst, second = sorted(logs, key=lambda key: -statistics.fmean(logs[key]))[:2]
        self.assertEqual((("16-07", "slotted"), ("64-07", "slotted")), (worst, second))
        self.assertIn(ratio[worst], self.page)
        self.assertIn(ratio[second], self.page)
        self.assertEqual("1.00", f"{math.exp(statistics.median(logs[worst])):.2f}")

    def test_earlier_runs_are_kept(self):
        for name, count in (("first", 77), ("second", 85)):
            with self.subTest(run=name), (ARCHIVE / f"iteration-090-wire-v9-{name}-hypotheses.csv").open(encoding="utf-8", newline="") as file:
                self.assertEqual([True] * count, [row["supported"] == "True" for row in csv.DictReader(file)])


if __name__ == "__main__":
    unittest.main()
