# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE

import json
import unittest

from tools import plan9_record
from tools.queue_judgement import check_record
from tools.wire_v11_comparison import read_rows


class Plan9RecordTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.rows = read_rows(plan9_record.ROWS)
        cls.settings = json.loads(plan9_record.SETTINGS.read_text(encoding="utf-8"))
        cls.tables = plan9_record.tables(cls.rows, cls.settings)

    def test_record_follows_from_the_saved_rows(self):
        check_record(plan9_record.RECORD.read_text(encoding="utf-8"), self.tables)

    def test_headline_is_that_of_the_run(self):
        self.assertIn("1.8126 [1.7420, 1.8859] | worse |", self.tables)

    def test_a_changed_missing_or_double_run_is_noticed(self):
        changed = [self.rows[0] | {"age": "9"}, *self.rows[1:]]
        self.assertNotEqual(self.tables, plan9_record.tables(changed, self.settings))
        with self.assertRaisesRegex(ValueError, "exactly one row"):
            plan9_record.tables(self.rows[1:], self.settings)
        with self.assertRaisesRegex(ValueError, "Duplicate"):
            plan9_record.tables(self.rows + self.rows[:1], self.settings)

    def test_an_undefined_age_at_delivery_is_shown(self):
        undefined = plan9_record.tables([self.rows[0] | {"delivery_age_s": "None"}, *self.rows[1:]], self.settings)
        self.assertIn("undefined", undefined)
        # The run counts once against each of the two baselines, in its cell, its stratum and all joint cells.
        self.assertIn("Undefined values: 6.", undefined)


if __name__ == "__main__":
    unittest.main()
