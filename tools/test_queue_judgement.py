# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE

import unittest

from tools import queue_judgement as judgement


class QueueJudgementTest(unittest.TestCase):
    def setUp(self):
        self.rows = [
            dict(cell=cell, arm=arm, seed=seed, mean=age, best=age, worst10=age, share=0.5,
                 limit="5000" if cell.startswith("P01-") else "10000")
            for cell in judgement.CELLS for seed in judgement.SEEDS
            for arm, age in (("v11:0", 2), ("calendar:0", 1))
        ]
        self.comparisons = [("v11:0", "calendar:0")]

    def test_table_and_record(self):
        table = judgement.summary(self.rows, self.comparisons)
        self.assertIn("| Mean age | 2.000 [2.000, 2.000] | 2.000 [2.000, 2.000] | "
                      "2.000 [2.000, 2.000] | P01-L0 2.000 [2.000, 2.000] | 40 |", table)
        self.assertIn("| Share delivered | 1.000 [1.000, 1.000] |", table)
        record = f"MODEL\n\n{judgement.START}{table}{judgement.END}\n"
        judgement.check_record(record, table)
        with self.assertRaisesRegex(ValueError, "differs"):
            judgement.check_record(record.replace("2.000", "2.001", 1), table)

    def test_rejects_unpaired_duplicate_and_inconsistent_rows(self):
        for rows, error in (
            (self.rows[:-1], "exactly the 40 joint cells"),
            (self.rows + self.rows[:1], "Duplicate row"),
            ([self.rows[0] | {"limit": "9999"}, *self.rows[1:]], "Inconsistent Gateway limit"),
        ):
            with self.subTest(error=error), self.assertRaisesRegex(ValueError, error):
                judgement.summary(rows, self.comparisons)


if __name__ == "__main__":
    unittest.main()
