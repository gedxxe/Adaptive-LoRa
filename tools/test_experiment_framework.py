# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Test the statistics and the claim table with synthetic data."""

import json
from pathlib import Path
import tempfile
import unittest

from tools.experiments import claims, stats


def write_test_json(path, data):
    path.write_text(json.dumps(data), encoding="utf-8")


class StatisticsTest(unittest.TestCase):
    def test_two_sided_student_t_quantiles(self):
        critical = {1: 12.706, 2: 4.303, 5: 2.571, 9: 2.262, 19: 2.093, 30: 2.042, 120: 1.980}
        for df, value in critical.items():
            with self.subTest(df=df):
                self.assertAlmostEqual(stats.t_quantile(0.975, df), value, places=3)
        self.assertAlmostEqual(stats.t_quantile(0.025, 200), -1.971896, places=6)
        self.assertEqual(stats.t_quantile(0.5, 5), 0)

    def test_holm_bonferroni(self):
        self.assertEqual(stats.holm_bonferroni([0.04, 0.01, None, 0.03, 0.001]),
                         [0.06, 0.03, None, 0.06, 0.004])

    def test_optional_scipy_crosscheck(self):
        try:
            from scipy import stats as scipy_stats
        except ImportError:
            self.skipTest("SciPy is unavailable in this interpreter")
        for df in range(1, 201):
            for probability in (0.005, 0.025, 0.75, 0.975, 0.995):
                with self.subTest(df=df, probability=probability):
                    self.assertAlmostEqual(stats.t_quantile(probability, df),
                                           scipy_stats.t.ppf(probability, df), places=8)


class ClaimsTest(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        self.source = self.root / "claims.json"
        self.output = self.root / "CLAIMS.md"
        (self.root / "result.csv").write_text("evidence\nMODEL\n", encoding="utf-8")
        self.claim = {"id": "test-claim", "text": "A model outcome.", "scope": "Synthetic data.",
                      "evidence": "MODEL", "physical": False, "status": "SUPPORTED",
                      "artifacts": [{"path": "result.csv", "evidence": "MODEL"}]}

    def generate(self, claim):
        write_test_json(self.source, {"claims": [claim]})
        claims.generate(self.source, self.output, root=self.root)

    def test_rejects_missing_artifact(self):
        with self.assertRaisesRegex(ValueError, "missing artifact missing.csv"):
            self.generate(self.claim | {"artifacts": [{"path": "missing.csv", "evidence": "MODEL"}]})

    def test_rejects_supported_physical_claim_with_model_evidence(self):
        for evidence in ("MODEL", "BENCH"):
            with self.subTest(evidence=evidence), self.assertRaisesRegex(ValueError, "SUPPORTED physical claim"):
                self.generate(self.claim | {"physical": True, "evidence": evidence})

    def test_renders_stable_matrix(self):
        self.generate(self.claim)
        original = self.output.read_bytes()
        self.generate(self.claim)
        self.assertEqual(self.output.read_bytes(), original)
        self.assertIn(b"| MODEL | SUPPORTED | [result.csv](result.csv) |", original)


if __name__ == "__main__":
    unittest.main()
