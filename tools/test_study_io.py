# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""The file operations of the study runners on the system that runs the test."""

from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))

from tools.experiments import study_io  # noqa: E402


class LockTests(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.lock = Path(folder.name) / "slot.lock"

    @unittest.skipIf(sys.platform == "win32", "Windows uses study_lock")
    def test_the_lock_program_of_this_system_runs_refuses_and_passes_exit_codes(self):
        command = study_io.lock_command(self.lock, 0)
        leave = [sys.executable, "-c", "raise SystemExit(3)"]
        self.assertEqual(subprocess.run([*command, *leave]).returncode, 3)
        # Run the same prefix while it holds the lock.
        inner = [sys.executable, "-c", "import subprocess, sys; sys.exit(subprocess.run(sys.argv[1:]).returncode)", *command, *leave]
        self.assertEqual(subprocess.run([*command, *inner], stderr=subprocess.DEVNULL).returncode, 75)

    def test_each_lock_program_gets_its_own_options(self):
        with mock.patch.object(study_io.shutil, "which", return_value="/usr/bin/lockf"):
            self.assertEqual(study_io.lock_command("x", 600), ["lockf", "-k", "-t", "600", "x"])
            self.assertEqual(study_io.lock_command("x"), ["lockf", "-k", "x"])
        with mock.patch.object(study_io.shutil, "which", return_value=None):
            self.assertEqual(study_io.lock_command("x", 600), ["flock", "-w", "600", "-E", "75", "x"])
            self.assertEqual(study_io.lock_command("x"), ["flock", "x"])

    def test_study_lock_is_exclusive(self):
        with study_io.study_lock(self.lock) as first, study_io.study_lock(self.lock) as second:
            self.assertEqual((first, second), (True, False))
        with study_io.study_lock(self.lock) as again:
            self.assertTrue(again)


if __name__ == "__main__":
    unittest.main()
