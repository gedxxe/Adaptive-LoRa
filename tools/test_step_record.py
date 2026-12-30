# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE

import unittest

from tools import step_record
from tools.queue_judgement import check_record
from tools.wire_v11_comparison import read_rows


class StepRecordTest(unittest.TestCase):
    def test_record_follows_from_the_saved_rows(self):
        check_record(step_record.RECORD.read_text(encoding="utf-8"), step_record.tables())

    def test_a_changed_or_missing_run_is_noticed(self):
        cure = read_rows(step_record.LOGS / "iteration-098-step-cure.csv")
        _, network = step_record.split(cure)
        table = step_record.network_table(network)
        network[0]["stuck"] = str(int(network[0]["stuck"]) + 1)
        self.assertNotEqual(table, step_record.network_table(network))
        ages = read_rows(step_record.LOGS / "iteration-098-step-age.csv.gz")
        for check, rows in ((step_record.split, cure), (step_record.ratios, ages)):
            for changed in (rows[1:], rows + rows[:1]):
                with self.subTest(check=check.__name__, rows=len(changed)), self.assertRaises(ValueError):
                    check(changed)


if __name__ == "__main__":
    unittest.main()
