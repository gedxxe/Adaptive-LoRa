# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE

import csv
from contextlib import redirect_stdout
from io import StringIO
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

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

    def test_checks_two_candidates_with_the_same_arm_names(self):
        second = [row | {"mean": 3} if row["arm"] == "v11:0" else row for row in self.rows]
        with TemporaryDirectory() as directory:
            first_csv, second_csv, record = (Path(directory) / name for name in
                                            ("first.csv", "second.csv", "record.md"))
            for path, rows in ((first_csv, self.rows), (second_csv, second)):
                with path.open("w", newline="") as stream:
                    writer = csv.DictWriter(stream, fieldnames=self.rows[0])
                    writer.writeheader()
                    writer.writerows(rows)
            first_table = judgement.summary(self.rows, self.comparisons)
            second_table = judgement.summary(second, self.comparisons)
            record.write_text(
                f"{judgement.START}### Candidate 1\n\n{first_table}\n\n"
                f"### Candidate 2\n\n{second_table}{judgement.END}\n"
            )
            argv = ["queue_judgement", str(first_csv), "--second-candidate", str(second_csv),
                    "--compare", *self.comparisons[0], "--check", str(record)]
            with patch("sys.argv", argv), redirect_stdout(StringIO()) as output:
                judgement.main()
            self.assertIn("### Candidate 2\n\n" + second_table, output.getvalue())


if __name__ == "__main__":
    unittest.main()
