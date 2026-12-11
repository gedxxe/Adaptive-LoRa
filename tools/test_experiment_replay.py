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

    def test_iteration_059_model_summary(self):
        published = (LOGS / "iteration-059-results-summary.txt").read_text(encoding="utf-8")
        self.assertEqual(published.split("\n", 1)[1], self._render_model_summary("059"))

    def test_iteration_064_model_summary(self):
        published = (LOGS / "iteration-064-results-summary.txt").read_bytes()
        self.assertEqual(published, self._render_model_summary("064").encode("utf-8"))

    def test_iteration_064_host_summary(self):
        with tempfile.TemporaryDirectory() as temp:
            runs = Path(temp) / "runs.csv"
            summary = Path(temp) / "summary.csv"
            with contextlib.redirect_stdout(io.StringIO()):
                self.assertEqual(parse_hostexp.main([
                    str(LOGS / "iteration-064-host-full.log"),
                    "--runs", str(runs), "--summary", str(summary),
                ]), 0)
            self.assertEqual((LOGS / "iteration-064-host-runs.csv").read_bytes(), runs.read_bytes())
            self.assertEqual((LOGS / "iteration-064-host-summary.csv").read_bytes(), summary.read_bytes())

    def test_unpack_refuses_an_existing_directory(self):
        with tempfile.TemporaryDirectory() as temp:
            with self.assertRaises(FileExistsError):
                replay.unpack(LOGS / "iteration-059-experiments", Path(temp))


if __name__ == "__main__":
    unittest.main()
