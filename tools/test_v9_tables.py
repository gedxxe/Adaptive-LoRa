# SPDX-License-Identifier: GPL-3.0-only
"""The report holds the tables and the verdicts of the archived confirming run of wire v9."""
import collections
import csv
import json
from pathlib import Path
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
        for name, table in v9_tables.TABLES.items():
            for line in table().splitlines():
                with self.subTest(table=name, line=line):
                    self.assertIn(line, lines)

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

    def test_earlier_runs_are_kept(self):
        for name, count in (("first", 77), ("second", 85)):
            with self.subTest(run=name), (ARCHIVE / f"iteration-090-wire-v9-{name}-hypotheses.csv").open(encoding="utf-8", newline="") as file:
                self.assertEqual([True] * count, [row["supported"] == "True" for row in csv.DictReader(file)])


if __name__ == "__main__":
    unittest.main()
