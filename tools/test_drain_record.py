# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE

import unittest

from tools import drain_record
from tools.queue_judgement import check_record
from tools.wire_v11_comparison import read_rows


class DrainRecordTest(unittest.TestCase):
    def test_record_follows_from_the_saved_rows(self):
        check_record(drain_record.RECORD.read_text(encoding="utf-8"), drain_record.tables())

    def test_a_changed_or_missing_run_is_noticed(self):
        cure = read_rows(drain_record.LOGS / "iteration-097-drain-cure.csv")
        table = drain_record.cure_table(cure)
        last = next(row for row in cure if row["rule"] == "drain")
        self.assertNotEqual(table, drain_record.cure_table([row | {"least_6": "2"} if row is last else row for row in cure]))
        with self.assertRaisesRegex(ValueError, "Unexpected set"):
            drain_record.cure_table(cure[1:])
        with self.assertRaisesRegex(ValueError, "Duplicate"):
            drain_record.cure_table(cure + cure[:1])
        cells = read_rows(drain_record.LOGS / "iteration-097-drain-development.csv.gz")
        with self.assertRaisesRegex(ValueError, "Unexpected development"):
            drain_record.harm_table(cells + [cells[0] | {"seed": "895209"}])
        with self.assertRaises(KeyError):
            drain_record.harm_table(cells[1:])
        mixed = read_rows(drain_record.LOGS / "iteration-097-drain-neighbours.csv.gz")
        with self.assertRaisesRegex(ValueError, "Unexpected set"):
            drain_record.neighbour_table(mixed[1:])
        with self.assertRaisesRegex(ValueError, "Duplicate"):
            drain_record.neighbour_table(mixed + mixed[:1])


if __name__ == "__main__":
    unittest.main()
