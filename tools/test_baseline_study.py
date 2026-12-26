# SPDX-License-Identifier: GPL-3.0-only
"""The archived runs of iteration 088 give the recorded summaries."""
import io
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))

from tools import baseline_study, second_study  # noqa: E402


class BaselineStudyTests(unittest.TestCase):
    def test_summary_follows_from_the_archive(self):
        study = baseline_study.Study(baseline_study.load())
        self.assertEqual(24 * 8, len(study.data))
        self.assertTrue(all(sorted(rows) == list(range(2700, 2740)) for rows in study.data.values()))
        self.assertTrue(all(row["feasible"] == "1" for rows in study.data.values() for row in rows.values()))
        text = io.StringIO()
        baseline_study.summary(study, text)
        self.assertEqual((ROOT / "logs/test/iteration-088-baselines-summary.txt").read_text(encoding="utf-8"),
                         text.getvalue())

    def test_second_summary_follows_from_the_archives(self):
        text = io.StringIO()
        second_study.summary(text)
        self.assertEqual((ROOT / "logs/test/iteration-088-second-summary.txt").read_text(encoding="utf-8"),
                         text.getvalue())


if __name__ == "__main__":
    unittest.main()
