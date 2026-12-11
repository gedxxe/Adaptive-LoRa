# SPDX-License-Identifier: GPL-3.0-only
"""The recorded iteration 059 evidence regenerates the published summary byte for byte."""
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

EVIDENCE = ROOT / "logs/test/iteration-059-experiments"
SUMMARY = ROOT / "logs/test/iteration-059-results-summary.txt"


class ReplayTests(unittest.TestCase):
    def test_recorded_evidence_regenerates_the_published_summary(self):
        with tempfile.TemporaryDirectory() as temp:
            out = Path(temp) / "replay"
            with contextlib.redirect_stdout(io.StringIO()):
                replay.unpack(EVIDENCE, out)
            for plan in replay.PLANS:
                self.assertTrue((out / plan / "manifest.json").is_file())
                self.assertTrue((out / plan / "runs/replay/run.csv").is_file())
            buffer = io.StringIO()
            with mock.patch.object(sys, "argv", ["summarize", str(out)]), contextlib.redirect_stdout(buffer):
                summarize.main()
        published = SUMMARY.read_text(encoding="utf-8").replace("\r", "").split("\n", 1)[1]
        self.assertEqual(published, buffer.getvalue().replace("\r", ""))

    def test_unpack_refuses_an_existing_directory(self):
        with tempfile.TemporaryDirectory() as temp:
            with self.assertRaises(FileExistsError):
                replay.unpack(EVIDENCE, Path(temp))


if __name__ == "__main__":
    unittest.main()
