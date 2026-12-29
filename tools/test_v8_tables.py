# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""The archived runs of wire v8 give their reports and the claims V8."""
import io
import json
from pathlib import Path
import re
import tempfile
import unittest

from tools import v8_study, v8_tables

ROOT = Path(__file__).resolve().parents[1]
SEEDS = v8_study.SEEDS


class V8TablesTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.rows = v8_tables.load()
        assert {seed for *_, seed in cls.rows} == set(SEEDS)
        cls.verdicts, cls.ratios, cls.at_least_three = v8_tables.read_report()
        # Rule of the plan: evidence in the opposite direction in one comparison refutes a hypothesis.
        text = v8_tables.REPORT.read_text(encoding="utf-8")
        cls.opposite = set(re.findall(r"^(H\d),.*CI beyond margin in the opposite direction", text, re.M))

    def status(self, family):
        passed, total = self.verdicts[family]
        return "REFUTED" if family in self.opposite else "SUPPORTED" if passed == total else "PARTIAL"

    def test_previous_archives(self):
        for tag, first_seed, label, passed, at_least_three in (
                ("-first", 9100, "Earlier format", 26, 21), ("", 9200, "Earlier format", 26, 21),
                ("-v3", 9300, "Younger wire v7", 52, 20), ("-v4", 9400, "Younger wire v7", 52, 20)):
            with self.subTest(tag=tag):
                stem = v8_tables.ARCHIVE / f"iteration-089-wire-v8{tag}"
                rows = v8_tables.load(f"{stem}-runs.csv.gz")
                self.assertEqual({key[2] for key in rows}, set(range(first_seed, first_seed + 40)))
                self.assertTrue(any(f"{label} / Adaptive" in line for line in v8_tables.tables(rows)))
                verdicts, _, count = v8_tables.read_report(f"{stem}-report.txt")
                self.assertEqual(verdicts["H1"], (passed, passed))
                self.assertEqual(count, at_least_three)

    def test_claims(self):
        plan = json.loads((ROOT / "tools/experiments/claims.json").read_text(encoding="utf-8"))
        claims = {c["id"]: c for c in plan["claims"]}
        for family, (passed, total) in self.verdicts.items():
            with self.subTest(family=family):
                claim, = [c for key, c in claims.items() if key.startswith(f"V8-{family}-")]
                self.assertEqual(self.status(family), claim["status"])
                self.assertEqual([(str(passed), str(total))], re.findall(r"(\d+) of (\d+) passed", claim["scope"]))
        for claim, key, pattern in (
                ("V8-H2-fixed-TDMA", ("H2", "128-duty-on"), "{0:.2f} [{1:.2f}, {2:.2f}]"),
                ("V8-H3-ALOHA", ("H3", "64-walk"), "{0:.2f} [{1:.2f}, {2:.2f}]")):
            self.assertIn(pattern.format(*self.ratios[key]), claims[claim]["scope"])
        ratios = {}
        for (family, comparison), values in self.ratios.items():
            if family == "H1":
                cell = comparison.split("/", 1)[0]
                ratios[cell] = min(ratios.get(cell, values[0]), values[0])
        self.assertIn(f"Ratio {min(ratios.values()):.2f} to {max(ratios.values()):.1f}",
                      claims["V8-H1-earlier-format"]["scope"])
        self.assertIn(f"both lower bounds reach 3 in {self.at_least_three}",
                      claims["V8-H1-earlier-format"]["scope"])

    def test_report_and_tables_of_the_current_plan(self):
        seeds = v8_study.TEST_SEEDS
        arms = v8_study.study_arms()
        values = {"v7-rotation": 5, "v7-freshness": 4, "no-pacing": 2, "aloha-sf10": 3, "fixed-tdma-base": 1.5}
        rows = {(cell, arm, seed): dict.fromkeys(v8_study.FIELDS, values.get(arm, 1))
                for cell, arm in arms for seed in seeds}
        report = io.StringIO()
        v8_study.write_report(report, Path(__file__), rows, seeds, 1)
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "report.txt"
            path.write_text(report.getvalue(), encoding="utf-8")
            verdicts, ratios, at_least_three = v8_tables.read_report(path)
        self.assertEqual(verdicts["H1"], (52, 52))
        self.assertEqual(ratios["H1", "16-on/v7-rotation"], (5, 5, 5))
        self.assertEqual(ratios["H1", "16-on/v7-freshness"], (4, 4, 4))
        self.assertEqual(at_least_three, 26)
        lines = list(v8_tables.tables(rows))
        self.assertTrue(any("16, all on | 1.00 | 1.00 | 1.00 | 4.00 | 4.00" in line for line in lines))
        self.assertTrue(any("Fixed TDMA, Beacon-gated" in line for line in lines))
        sf, delay, step = v8_study.TUNED["16-on"]
        self.assertIn(f"| 16, all on | SF{sf}, {delay} s | 3.00 [3.00, 3.00] | 1.00 [1.00, 1.00] | {step} | "
                      "1.50 [1.50, 1.50] | 1.00 [1.00, 1.00] |", lines)
        self.assertTrue(any("Tuning" in line for line in v8_tables.tables(self.rows)))
        self.assertTrue(any("All 26 scenarios, pooled ratio" in line for line in lines))

    def test_longest_waits_of_the_bound_claim(self):
        plan = json.loads((ROOT / "tools/experiments/claims.json").read_text(encoding="utf-8"))
        scope, = [c["scope"] for c in plan["claims"] if c["id"] == "V8-bound"]
        waits = {duty: max(row["longest_poll_wait_s"] for (cell, arm, _), row in self.rows.items()
                           if arm == "adaptive" and ("duty" in cell) == duty) for duty in (False, True)}
        self.assertIn(f"longest wait was {waits[False]:,.0f} s without a limit", scope)
        self.assertIn(f"{waits[True]:,.0f} s at 1 %", scope)


if __name__ == "__main__":
    unittest.main()
