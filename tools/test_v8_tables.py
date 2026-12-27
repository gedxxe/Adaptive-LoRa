# SPDX-License-Identifier: GPL-3.0-only
"""The tables of the report and of both READMEs hold the numbers of the archived runs."""
import json
from pathlib import Path
import re
import unittest

from tools import v8_tables

ROOT = Path(__file__).resolve().parents[1]
REPORT = ROOT / "logs/test/iteration-089-wire-v8-report.txt"
README_ROWS = ("16-on", "128-on", "64-half", "64-poisson", "16-duty-on", "128-duty-on")


class V8TablesTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.rows = v8_tables.load()
        cls.lines = [line for line in v8_tables.tables(cls.rows) if line.startswith("|")]
        cls.log = REPORT.read_text(encoding="utf-8")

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
        verdicts = re.findall(r"^(H\d) (NOT )?SUPPORTED \((\d+)/(\d+) comparisons", self.log, re.M)
        self.assertEqual(6, len(verdicts))
        for family, failed, passed, total in verdicts:
            word = "Not supported" if failed else "Supported"
            self.assertRegex(page, rf"\| `{family}` \| {word} \| {passed} of {total}")
        at_least_three = re.search(r"H1 lower 95% bound >= 3 in (\d+)/26", self.log)[1]
        self.assertIn(f"interval of the ratio is at least 3 in {at_least_three}.", page)

    def test_claims(self):
        plan = json.loads((ROOT / "tools/experiments/claims.json").read_text(encoding="utf-8"))
        scope = {c["id"]: c["scope"] for c in plan["claims"]}
        for claim, line, pattern in (
                ("V8-H2-fixed-TDMA", "H2,64-poisson,", "{0:.3f} [{1:.3f}, {2:.3f}]"),
                ("V8-H3-ALOHA", "H3,64-walk,", "{0:.2f} [{1:.2f}, {2:.2f}]")):
            values = [float(v) for v in re.search(rf"^{line}([\d.,]+)", self.log, re.M)[1].split(",")[:3]]
            self.assertIn(pattern.format(*values), scope[claim])
        ratios = {cell: float(v) for cell, v in re.findall(r"^H1,([\w-]+),([\d.]+)", self.log, re.M)}
        small = [v for cell, v in ratios.items() if cell.startswith("16-")]
        large = [v for cell, v in ratios.items() if not cell.startswith("16-")]
        self.assertIn(f"Ratio {min(small):.2f} to {max(small):.1f} with 16 Clients and {min(large):.2f} to {max(large):.1f} with",
                      scope["V8-H1-earlier-format"])

    def test_no_wait_exceeds_the_bound(self):
        """2W sent frames, with 13 slots at SF10 in a frame and one Beacon in 7 frames at 1 %."""
        for (cell, arm, _), row in self.rows.items():
            if arm == "adaptive" and "restart" not in cell:
                frames = 2 * -(-int(cell.split("-")[0]) // 13)
                self.assertLessEqual(row["longest_poll_wait_s"], frames * 15 * (7 if "duty" in cell else 1) + 1e-6)


if __name__ == "__main__":
    unittest.main()
