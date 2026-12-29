# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
import os
from pathlib import Path
import tempfile
import unittest
from unittest import mock

import reproducible_build


class ReproducibleBuildTests(unittest.TestCase):
    def test_checkout_supplies_a_numeric_commit_time(self):
        value = reproducible_build.commit_epoch(Path(__file__).resolve().parents[1])
        if value is None:
            self.skipTest("git or a checkout is not available")
        self.assertTrue(value.isdigit())

    def test_missing_checkout_keeps_an_ordinary_build(self):
        with tempfile.TemporaryDirectory() as directory, mock.patch.dict(os.environ, {}, clear=False):
            os.environ.pop("SOURCE_DATE_EPOCH", None)
            env = {"ENV": {}}
            with mock.patch.object(reproducible_build, "commit_epoch", return_value=None):
                self.assertIsNone(reproducible_build.apply(env, Path(directory)))
            self.assertNotIn("SOURCE_DATE_EPOCH", env["ENV"])
            self.assertIsNone(reproducible_build.commit_epoch(Path(directory)))

    def test_commit_time_reaches_the_compiler_environment(self):
        env = {"ENV": {}}
        with mock.patch.dict(os.environ, {}, clear=False):
            os.environ.pop("SOURCE_DATE_EPOCH", None)
            with mock.patch.object(reproducible_build, "commit_epoch", return_value="1796031965"):
                self.assertEqual("1796031965", reproducible_build.apply(env, Path(".")))
        self.assertEqual("1796031965", env["ENV"]["SOURCE_DATE_EPOCH"])

    def test_an_explicit_value_wins(self):
        env = {"ENV": {}}
        with mock.patch.dict(os.environ, {"SOURCE_DATE_EPOCH": "1700000000"}):
            with mock.patch.object(reproducible_build, "commit_epoch", return_value="1796031965"):
                self.assertEqual("1700000000", reproducible_build.apply(env, Path(".")))
        self.assertEqual("1700000000", env["ENV"]["SOURCE_DATE_EPOCH"])

    def test_prefix_maps_cover_both_separator_forms(self):
        flags = reproducible_build.prefix_maps(r"C:\tools\pio", "D:\\work\\repo\\")
        self.assertEqual([r"-ffile-prefix-map=C:\tools\pio=PLATFORMIO_CORE",
                          "-ffile-prefix-map=C:/tools/pio=PLATFORMIO_CORE",
                          r"-ffile-prefix-map=D:\work\repo=PROJECT",
                          "-ffile-prefix-map=D:/work/repo=PROJECT"], flags)
        self.assertEqual(["-ffile-prefix-map=/home/runner/.platformio=PLATFORMIO_CORE",
                          "-ffile-prefix-map=/w/repo=PROJECT"],
                         reproducible_build.prefix_maps("/home/runner/.platformio", "/w/repo"))


if __name__ == "__main__":
    unittest.main()
