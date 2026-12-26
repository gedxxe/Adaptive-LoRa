# SPDX-License-Identifier: GPL-3.0-only
"""The recorded prediction of the two-board study follows from the source."""
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))

import bench_selector  # noqa: E402

LOG = ROOT / "logs/test/iteration-088-bench-selector.log"


class BenchSelectorTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.output = bench_selector.predict()
        cls.rows = [line.split(",") for line in cls.output.splitlines()]

    def share(self, rule, registered, loss, first):
        return [float(r[6]) for r in self.rows if r[:5] == ["share", rule, registered, loss, first]][0]

    def test_log_matches_the_source(self):
        self.assertEqual(LOG.read_text(encoding="utf-8"), self.output)

    def test_the_sign_changes_during_the_run(self):
        for loss in ("0.0", "0.1", "0.2", "0.4"):
            self.assertGreater(self.share("FRESHNESS", "8", loss, "1"), self.share("ROTATION", "8", loss, "1"))
            self.assertLess(self.share("FRESHNESS", "8", loss, "481"), self.share("ROTATION", "8", loss, "481"))

    def test_one_registered_client_is_polled_in_every_frame(self):
        for rule in ("ROTATION", "FRESHNESS"):
            self.assertEqual(1.0, self.share(rule, "1", "0.4", "1"))


if __name__ == "__main__":
    unittest.main()
