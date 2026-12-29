# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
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

    def test_every_figure_file_is_used(self):
        pages = [ROOT / "README.md", *(ROOT / "docs").rglob("*.md")]
        text = "".join(page.read_text(encoding="utf-8") for page in pages)
        for file in (ROOT / "docs/research/figures").iterdir():
            self.assertIn(f"figures/{file.name}", text)


if __name__ == "__main__":
    unittest.main()
