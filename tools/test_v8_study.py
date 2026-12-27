# SPDX-License-Identifier: GPL-3.0-only
"""Check the wire-v8 study design and its reporting."""

import unittest

from tools import v8_study


class V8StudyTest(unittest.TestCase):
    def test_stock_fifo_counts_refused_samples(self):
        fifo = {name for name in v8_study.CELLS if name.endswith("-fifo")}
        self.assertEqual(fifo, {"64-on-fifo", "64-half-fifo", "128-on-fifo", "128-half-fifo"})
        for name in fifo:
            with self.subTest(cell=name):
                lines = v8_study.CELLS[name].splitlines()
                self.assertIn("queue_depth=8", lines)
                self.assertIn("keep_sample=1", lines)
                self.assertIn("count_refused=1", lines)
