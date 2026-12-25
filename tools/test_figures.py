# SPDX-License-Identifier: GPL-3.0-only
"""Keep the committed figures equal to their drawing code and to the model it reads."""
from pathlib import Path
import subprocess
import sys
import unittest

ROOT = Path(__file__).resolve().parents[1]


class FigureTest(unittest.TestCase):
    def test_figures_are_up_to_date(self):
        result = subprocess.run([sys.executable, "-m", "tools.figures.draw", "--check"], cwd=ROOT,
                                capture_output=True, text=True, encoding="utf-8")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)


if __name__ == "__main__":
    unittest.main()
