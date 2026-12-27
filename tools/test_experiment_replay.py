# SPDX-License-Identifier: GPL-3.0-only
"""The archived experiment evidence reproduces the published summaries."""
import contextlib
import io
import re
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

    def test_iteration_067_changes_six_values(self):
        """The rerun on the integrated source changed ALOHA under a duty limit and nothing else.

        This test compares retained summaries. To replay the archive, check out
        0f961f8 in a separate worktree and run
        python -m unittest discover -s tools -p test_experiment_replay.py.
        """
        before = (LOGS / "iteration-066-results-summary.txt").read_text(encoding="utf-8").splitlines()
        after = (LOGS / "iteration-067-results-summary.txt").read_text(encoding="utf-8").splitlines()
        self.assertEqual(len(before), len(after))
        changed = {number: new.split(": ", 1)[1] for number, (old, new) in enumerate(zip(before, after), 1) if old != new}
        self.assertEqual({
            178: "n=50 a=53.07 b=2.338 d=50.73 [48.49, 52.97]",
            179: "n=60 a=8.058 b=1.331 d=6.727 [6.075, 7.379]",
            180: "n=60 a=8.058 b=1.331 d=6.727 [6.075, 7.379]",
            304: "n=50 a=0.01042 b=0.358 d=-0.3476 [-0.3578, -0.3374]",
            305: "n=60 a=0.08842 b=0.7368 d=-0.6483 [-0.6723, -0.6243]",
            306: "n=60 a=0.08842 b=0.7368 d=-0.6483 [-0.6723, -0.6243]",
        }, changed)
        for number in changed:
            self.assertEqual(before[number - 1].split(": ")[0], after[number - 1].split(": ")[0])
            section = next(line for line in reversed(after[:number]) if re.match(r"  \S.* on ", line))
            self.assertIn("FIXED_LINK/FRESHNESS - FIXED_LINK/ALOHA on ", section)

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
