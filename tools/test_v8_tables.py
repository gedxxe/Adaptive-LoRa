# SPDX-License-Identifier: GPL-3.0-only
"""The tables of the report and of both READMEs hold the numbers of the archived runs."""
import json
from pathlib import Path
import re
import unittest

from tools import v8_tables

ROOT = Path(__file__).resolve().parents[1]
README_ROWS = ("16-on", "128-on", "64-half", "64-poisson", "16-duty-on", "128-duty-on")


class V8TablesTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.rows = v8_tables.load()
        cls.lines = [line for line in v8_tables.tables(cls.rows) if line.startswith("|")]
        cls.verdicts, cls.ratios, cls.at_least_three = v8_tables.read_report()

    def test_every_row_of_the_report(self):
        page = (ROOT / "docs/research/README.md").read_text(encoding="utf-8").splitlines()
        self.assertEqual(3 * 2 + 26 + 20 + 3, len(self.lines))
        for line in self.lines:
            with self.subTest(line=line):
                self.assertIn(line, page)

    def test_readme_rows(self):
        cells = {v8_tables.name(cell): cell for cell in v8_tables.CELLS}
        ages = {cells[line.split("|")[1].strip()]: "|".join(line.split("|")[2:6]) for line in self.lines
                if line.split("|")[1].strip() in cells and line.count("|") == 9}
        for name in ("README.md", "README.zh-CN.md"):
            text = (ROOT / name).read_text(encoding="utf-8")
            for cell in README_ROWS:
                with self.subTest(page=name, cell=cell):
                    self.assertIn(f"|{ages[cell]}|", text)

    def test_verdicts_of_the_plan(self):
        page = (ROOT / "docs/research/README.md").read_text(encoding="utf-8")
        self.assertEqual(6, len(self.verdicts))
        for family, (passed, total) in self.verdicts.items():
            word = "Supported" if passed == total else "Not supported"
            self.assertRegex(page, rf"\| `{family}` \| {word} \| {passed} of {total}")
        self.assertIn(f"interval of the ratio is at least 3 in {self.at_least_three}.", page)

    def test_claims(self):
        plan = json.loads((ROOT / "tools/experiments/claims.json").read_text(encoding="utf-8"))
        claims = {c["id"]: c for c in plan["claims"]}
        for family, (passed, total) in self.verdicts.items():
            with self.subTest(family=family):
                claim, = [c for key, c in claims.items() if key.startswith(f"V8-{family}-")]
                self.assertEqual("SUPPORTED" if passed == total else "PARTIAL" if passed else "REFUTED", claim["status"])
                self.assertEqual([(str(passed), str(total))], re.findall(r"(\d+) of (\d+) passed", claim["scope"]))
        for claim, key, pattern in (
                ("V8-H2-fixed-TDMA", ("H2", "64-poisson"), "{0:.3f} [{1:.3f}, {2:.3f}]"),
                ("V8-H3-ALOHA", ("H3", "64-walk"), "{0:.2f} [{1:.2f}, {2:.2f}]")):
            self.assertIn(pattern.format(*self.ratios[key]), claims[claim]["scope"])
        ratios = {cell: values[0] for (family, cell), values in self.ratios.items() if family == "H1"}
        small = [v for cell, v in ratios.items() if cell.startswith("16-")]
        large = [v for cell, v in ratios.items() if not cell.startswith("16-")]
        self.assertIn(f"Ratio {min(small):.2f} to {max(small):.1f} with 16 Clients and {min(large):.2f} to {max(large):.1f} with",
                      claims["V8-H1-earlier-format"]["scope"])
        self.assertIn(f"bound is at least 3 in {self.at_least_three}.", claims["V8-H1-earlier-format"]["scope"])

    def test_longest_waits_of_the_bound_claim(self):
        plan = json.loads((ROOT / "tools/experiments/claims.json").read_text(encoding="utf-8"))
        scope, = [c["scope"] for c in plan["claims"] if c["id"] == "V8-bound"]
        waits = {duty: max(row["longest_poll_wait_s"] for (cell, arm, _), row in self.rows.items()
                           if arm == "adaptive" and ("duty" in cell) == duty) for duty in (False, True)}
        self.assertIn(f"longest wait was {waits[False]:,.0f} s without a limit", scope)
        self.assertIn(f"{waits[True]:,.0f} s at 1 %", scope)

    def test_no_wait_exceeds_the_bound(self):
        """2W sent frames, with 13 slots at SF10 in a frame and one Beacon in 7 frames at 1 %."""
        for (cell, arm, _), row in self.rows.items():
            if arm == "adaptive" and "restart" not in cell:
                frames = 2 * -(-int(cell.split("-")[0]) // 13)
                self.assertLessEqual(row["longest_poll_wait_s"], frames * 15 * (7 if "duty" in cell else 1) + 1e-6)


if __name__ == "__main__":
    unittest.main()
