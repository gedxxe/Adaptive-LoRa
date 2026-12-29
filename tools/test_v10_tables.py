# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""The archived run of plan 7, its verdicts, the claims and the report agree."""
import csv
import json
from pathlib import Path
import unittest

from tools import v10_study as study, v10_tables

ROOT = Path(__file__).resolve().parents[1]
FAMILIES = {"dense": "V10-H1-", "dense-wins": "V10-H2-", "v9": "V10-H3-", "parts": "V10-H4-", "aloha": "V10-H5-",
            "aloha-wins": "V10-H6-", "references-win": "V10-H7-"}


def archived(name):
    with (v10_tables.LOGS / f"iteration-093-wire-v10-{name}.csv").open(encoding="ascii", newline="") as file:
        return list(csv.DictReader(file))


class V10TablesTest(unittest.TestCase):
    def test_run(self):
        metadata = json.loads((v10_tables.LOGS / "iteration-093-wire-v10-metadata.json").read_text(encoding="ascii"))
        self.assertEqual(("confirm", False, study.design_id()), tuple(metadata[key] for key in ("mode", "git_dirty", "design_sha256")))
        rows = {(cell, arm, seed) for (cell, arm), seeds in v10_tables.runs().items() for seed in seeds}
        self.assertEqual(set(study.jobs_for(study.HELD_OUT_SEEDS)), rows)
        self.assertEqual(metadata["runs"], len(rows))

    def test_verdicts(self):
        tests = archived("hypotheses")
        table = [[cell.strip() for cell in line.strip("|").split("|")] for line in v10_tables.hypothesis_table().splitlines()[2:]]
        self.assertEqual([[row["family"], row["cell"], "{:.3f} [{:.3f}, {:.3f}]".format(*(float(row[key]) for key in ("ratio", "95_low", "95_high"))),
                           "yes" if row["supported"] == "True" else "no"] for row in tests],
                         [[row[0], row[1], row[5], row[7]] for row in table])
        claims = json.loads((ROOT / "tools/experiments/claims.json").read_text(encoding="utf-8"))["claims"]
        self.assertEqual(set(FAMILIES), {row["family"] for row in tests})
        for family, prefix in FAMILIES.items():
            results = [row["supported"] == "True" for row in tests if row["family"] == family]
            with self.subTest(family=family):
                claim, = [c for c in claims if c["id"].startswith(prefix)]
                self.assertIn(f"{sum(results)} of {len(results)} passed", claim["scope"])
                self.assertEqual("SUPPORTED" if all(results) else "REFUTED", claim["status"])

    def test_count(self):
        names = {"younger": "v10 younger", "older": "v10 older", "open": "open"}
        rows = {(row["arm"], row["result"]): row["cells"].split() for row in archived("counts")}
        for arm in ("dense", "v9", "aloha"):
            for key, cells in v10_tables.count_cells(arm).items():
                with self.subTest(arm=arm, result=key):
                    self.assertEqual(rows[arm, names[key]], cells)

    def test_simultaneous_count(self):
        """Wider intervals can only open a cell. The counts are those of the review, which used scipy."""
        single, joint = v10_tables.count_cells("dense"), v10_tables.count_cells("dense", v10_tables.simultaneous)
        self.assertEqual([69, 35, 19], [len(cells) for cells in joint.values()])
        for result in ("younger", "older"):
            self.assertLessEqual(set(joint[result]), set(single[result]))
        self.assertAlmostEqual(0.01378, v10_tables.largest_p(), places=5)

    def test_tails(self):
        self.assertEqual((93, 84, 22), v10_tables.tail_count("older_than_2"))
        self.assertEqual((95, 91, 17), v10_tables.tail_count("older_than_3"))

    def test_tables_of_the_report(self):
        """A table that the report shows is complete and has the values of the run."""
        lines = set((ROOT / "docs/research/README.md").read_text(encoding="utf-8").splitlines())
        for name, table in v10_tables.TABLES.items():
            rows = table().splitlines()[2:]
            if any(row in lines for row in rows):
                with self.subTest(table=name):
                    self.assertEqual([], [row for row in rows if row not in lines])


if __name__ == "__main__":
    unittest.main()
