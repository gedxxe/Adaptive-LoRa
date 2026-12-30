# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE

import unittest

from tools import grid_move_record as record
from tools.queue_judgement import check_record
from tools.wire_v11_comparison import read_rows


class GridMoveRecordTest(unittest.TestCase):
    def test_record_follows_from_the_saved_rows(self):
        check_record(record.RECORD.read_text(encoding="utf-8"), record.tables())

    def test_a_changed_or_missing_row_is_noticed(self):
        restarts = read_rows(record.LOGS / "iteration-097-grid-move-restarts.csv.gz")
        clients = read_rows(record.LOGS / "iteration-097-grid-move-clients.csv.gz")
        with self.assertRaisesRegex(ValueError, "Missing Clients"):
            record.load(restarts, clients[1:])
        with self.assertRaisesRegex(ValueError, "Duplicate"):
            record.load(restarts, clients + clients[:1])
        with self.assertRaisesRegex(ValueError, "Duplicate"):
            record.load(restarts + restarts[:1], clients)
        forced = record.pick(record.load(restarts, clients), record.FORCED, "none")
        table = record.forced_table(forced)
        client = next(row for arms in forced.values() if arms["P"][0]["moves_after_first"]
                      for row in arms["P"][1].values() if record.is_stranded(row))
        client["outside"] += 40
        self.assertNotEqual(table, record.forced_table(forced))


if __name__ == "__main__":
    unittest.main()
