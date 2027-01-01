# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE

import csv
import gzip
import json
import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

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

    def test_a_change_too_small_for_the_tables_is_noticed(self):
        record = plan9_record.RECORD.read_text(encoding="utf-8")
        plan9_record.check_files(record)
        for name in ("generated", "age"):
            step = 1 if name == "generated" else 1e-12
            first = self.rows[0] | {name: str(type(step)(self.rows[0][name]) + step)}
            self.assertEqual(self.tables, plan9_record.tables([first, *self.rows[1:]], self.settings))
            with self.subTest(name), tempfile.TemporaryDirectory() as folder:
                path = Path(folder) / plan9_record.ROWS.name
                with gzip.open(path, "wt", newline="") as stream:
                    writer = csv.DictWriter(stream, first, lineterminator="\n")
                    writer.writeheader()
                    writer.writerows([first, *self.rows[1:]])
                with self.assertRaisesRegex(ValueError, "not the file"):
                    plan9_record.check_files(record, [path])

    def test_both_ways_to_call_it_work(self):
        root = Path(plan9_record.__file__).resolve().parents[1]
        env = os.environ | ({"PYTHONIOENCODING": "cp1252"} if os.name == "nt" else {})
        for call in (["tools/plan9_record.py"], ["-m", "tools.plan9_record"]):
            with self.subTest(call):
                result = subprocess.run([sys.executable, *call, "--check"], cwd=root, check=True, capture_output=True,
                                        env=env, encoding="utf-8")
                self.assertIn("√", result.stdout)

    def test_each_cell_stands_in_one_class_of_each_pair(self):
        section = self.tables.split("### Age ratio with each interval")[1].split("###")[0].strip().splitlines()
        lines = [line for line in section if line.startswith("|")][2:]
        self.assertEqual(len(lines), 4)
        for line in lines:
            self.assertEqual(sorted(word.strip(",") for word in line.split() if word.strip(",") in plan9_record.study.JOINT),
                             sorted(plan9_record.study.JOINT))
        self.assertIn("eight records against calendar: N12 (1.106).", section[-1])

    def test_an_undefined_age_at_delivery_is_shown(self):
        undefined = plan9_record.tables([self.rows[0] | {"delivery_age_s": "None"}, *self.rows[1:]], self.settings)
        self.assertIn("undefined", undefined)
        # The run counts once against each of the two baselines, in its cell, its stratum and all joint cells.
        self.assertIn("Undefined values: 6.", undefined)


if __name__ == "__main__":
    unittest.main()
