# SPDX-License-Identifier: GPL-3.0-only
"""The archived experiment evidence reproduces the published summaries."""
import contextlib
import io
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))

from tools.experiments import replay, summarize  # noqa: E402
from tools.experiments.host import parse_hostexp  # noqa: E402

LOGS = ROOT / "logs/test"


class ReplayTests(unittest.TestCase):
    def _render_model_summary(self, iteration):
        with tempfile.TemporaryDirectory() as temp:
            out = Path(temp) / "replay"
            with contextlib.redirect_stdout(io.StringIO()):
                replay.unpack(LOGS / f"iteration-{iteration}-experiments", out)
            for plan in replay.PLANS:
                self.assertTrue((out / plan / "manifest.json").is_file())
                self.assertTrue((out / plan / "runs/replay/run.csv").is_file())
            buffer = io.StringIO()
            with mock.patch.object(sys, "argv", ["summarize", str(out)]), contextlib.redirect_stdout(buffer):
                summarize.main()
        return buffer.getvalue()

    def test_iteration_066_model_summary(self):
        published = (LOGS / "iteration-066-results-summary.txt").read_bytes()
        self.assertEqual(published, self._render_model_summary("066").encode("utf-8"))

    def test_iteration_067_keeps_the_model_conclusions(self):
        """The rerun on the integrated source changed ALOHA under a duty limit and nothing else."""
        before = (LOGS / "iteration-066-results-summary.txt").read_text(encoding="utf-8").splitlines()
        after = (LOGS / "iteration-067-results-summary.txt").read_text(encoding="utf-8").splitlines()
        self.assertEqual(len(before), len(after))
        section, changed = "", []
        for old, new in zip(before, after):
            if " on " in old and old.startswith("  ") and not old.startswith("    "):
                self.assertEqual(old, new)
                section = old.strip().split(" on ")[0]
            elif old != new:
                self.assertEqual(old.split(":")[0], new.split(":")[0])
                self.assertRegex(old, "profile=(ID_920_923|model_10000)")
                changed.append(section)
        self.assertEqual(["FIXED_LINK/FRESHNESS - FIXED_LINK/ALOHA"] * 6, changed)

    def _assert_host_summary(self, iteration):
        prefix = f"iteration-{iteration}-host"
        with tempfile.TemporaryDirectory() as temp:
            runs = Path(temp) / "runs.csv"
            summary = Path(temp) / "summary.csv"
            with contextlib.redirect_stdout(io.StringIO()):
                self.assertEqual(parse_hostexp.main([
                    str(LOGS / f"{prefix}-full.log"),
                    "--runs", str(runs), "--summary", str(summary),
                ]), 0)
            self.assertEqual((LOGS / f"{prefix}-runs.csv").read_bytes(), runs.read_bytes())
            self.assertEqual((LOGS / f"{prefix}-summary.csv").read_bytes(), summary.read_bytes())

    def test_iteration_066_host_summary(self):
        self._assert_host_summary("066")

    def test_iteration_067_host_summary(self):
        self._assert_host_summary("067")

    def test_unpack_refuses_an_existing_directory(self):
        with tempfile.TemporaryDirectory() as temp:
            with self.assertRaises(FileExistsError):
                replay.unpack(LOGS / "iteration-066-experiments", Path(temp))


if __name__ == "__main__":
    unittest.main()
