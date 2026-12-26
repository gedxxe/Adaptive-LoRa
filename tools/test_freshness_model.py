# SPDX-License-Identifier: GPL-3.0-only
"""Tests for the summary statistics of the freshness model driver."""
import csv
import gzip
import io
import os
import shutil
import tempfile
import unittest

import freshness_model


def row(policy, seed, age, over=0.1, jain=0.9, delivery=0.5, polls=100.0, offered=50.0):
    values = {m: "1" for m in freshness_model.METRICS}
    values.update({"clients": "16", "profile": "US_FCC_15_249", "traffic": "TWO_CLASS", "sf_mix": "MIXED",
                   "handoff": "FRESH", "policy": policy, "seed": str(seed), "mean_norm_age": str(age),
                   "p95_norm_age": str(age), "max_norm_age": str(age), "mean_over_2T": str(over),
                   "max_over_2T": str(over), "jain": str(jain), "delivery_ratio": str(delivery),
                   "polls_per_h": str(polls), "offered_per_h": str(offered)})
    return values


class SummaryTest(unittest.TestCase):
    def test_paired_difference_and_wins(self):
        rows = [row("ROTATION", 1, 1.0), row("ROTATION", 2, 2.0), row("ROTATION", 3, 3.0),
                row("FRESHNESS", 1, 0.5), row("FRESHNESS", 2, 1.5), row("FRESHNESS", 3, 3.5)]
        summary = {line["policy"]: line for line in freshness_model.summarize(rows)}
        fresh = summary["FRESHNESS"]
        self.assertEqual(fresh["seeds"], 3)
        self.assertEqual(fresh["mean_norm_age"], "1.8333")
        self.assertEqual(fresh["d_mean_norm_age"], "-0.1667")
        self.assertEqual(fresh["wins_mean_norm_age"], "2/3")
        # Paired differences -0.5, -0.5, +0.5: sd 0.57735, t(2) = 4.303.
        self.assertAlmostEqual(float(fresh["d_mean_norm_age_ci"]), 4.303 * 0.57735 / 3 ** 0.5, places=3)
        self.assertEqual(summary["ROTATION"]["d_mean_norm_age"], "+0.0000")
        self.assertEqual(fresh["load_per_rotation_poll"], "0.500")

    def test_higher_is_better_metrics_count_increases_as_wins(self):
        rows = [row("ROTATION", 1, 1.0, jain=0.5), row("FRESHNESS", 1, 1.0, jain=0.7)]
        fresh = [line for line in freshness_model.summarize(rows) if line["policy"] == "FRESHNESS"][0]
        self.assertEqual(fresh["wins_jain"], "1/1")
        self.assertEqual(fresh["wins_mean_norm_age"], "0/1")

    def test_report_counts_and_regret(self):
        rows = []
        for seed, (rr, fr, ma) in enumerate([(1.0, 0.5, 2.0), (1.2, 0.6, 2.4), (1.1, 0.55, 2.2)], start=1):
            rows += [row("ROTATION", seed, rr), row("FRESHNESS", seed, fr), row("MAX_AGE", seed, ma)]
        for r in rows:
            r["max_gap_turns"], r["bound_turns"] = "5", "10"
        rows[4]["max_gap_turns"] = "8"  # One FRESHNESS run comes closer to its bound.
        text = freshness_model.report(freshness_model.summarize(rows), rows)
        self.assertIn("mean_norm_age: lower in 1, lower with the 95 % interval below zero in 1", text)
        self.assertIn("largest gap / bound in one run = 8/10 = 0.800", text)
        self.assertIn("runs above the bound = 0 of 3", text)
        self.assertRegex(text, r"FRESHNESS\s+0\.0 %\s+0\.0 %")
        self.assertRegex(text, r"ROTATION\s+100\.0 %\s+100\.0 %")

    def test_grids_and_quantiles(self):
        self.assertEqual(len(freshness_model.scenarios("smoke")), 1)
        full = freshness_model.scenarios("full")
        self.assertEqual(len(full), 3 * 2 * 4 * 2 + 6)
        self.assertEqual(len(set(full)), len(full))
        self.assertEqual(freshness_model.t95(10), 2.262)
        self.assertNotEqual(freshness_model.t95(1), freshness_model.t95(1))  # NaN for one seed.


@unittest.skipUnless(shutil.which(os.environ.get("CXX", "g++")), "C++ compiler required")
class DutyLimitTest(unittest.TestCase):
    SCENARIO = (16, "ID_920_923", "HOMOGENEOUS", "SF7", "FRESH")
    POLICIES = ["ROTATION", "FRESHNESS"]

    @classmethod
    def setUpClass(cls):
        with tempfile.TemporaryDirectory() as directory:
            program = freshness_model.build(directory)
            cls.firmware, cls.nominal = (
                list(csv.DictReader(io.StringIO(freshness_model.header(program) + freshness_model.run_one(
                    program, 1, cls.SCENARIO, 168, cls.POLICIES, nominal)))) for nominal in (False, True))

    def test_every_run_completes(self):
        # The model stops if a Client sends DATA without a Grant, or if a packet starts while
        # another one of the same node is on air (ERR-164).
        for rows in (self.firmware, self.nominal):
            self.assertEqual([r["policy"] for r in rows], self.POLICIES)

    def test_a_run_repeats_the_archive(self):
        """Every field of the retained rows except the host times."""
        with gzip.open(freshness_model.ROOT / "logs/test/iteration-088-grid-grant-runs.csv.gz", "rt", encoding="utf-8", newline="") as stream:
            kept = {r["policy"]: r for r in csv.DictReader(stream) if r["seed"] == "1" and
                    (int(r["clients"]), *(r[k] for k in ("profile", "traffic", "sf_mix", "handoff"))) == self.SCENARIO}
        for row in self.firmware:
            for name in row.keys() - {"select_us", "select_max_us"}:
                with self.subTest(policy=row["policy"], field=name):
                    self.assertEqual(kept[row["policy"]][name], row[name])

    def test_transmit_watchdog_headroom_stays_free(self):
        # ERR-165. The firmware keeps the 2 s of the TX watchdog free in the 36 s of one hour.
        for firmware, nominal in zip(self.firmware, self.nominal):
            self.assertEqual((firmware["tx_headroom_s"], nominal["tx_headroom_s"]), ("2", "0"))
            self.assertLessEqual(float(firmware["gateway_used_max_s"]), 34)
            self.assertGreater(float(nominal["gateway_used_max_s"]), 34)
            self.assertLessEqual(float(nominal["gateway_used_max_s"]), 36)
            self.assertLess(float(firmware["frames_per_h"]), float(nominal["frames_per_h"]))

    def test_gaps_and_age_bins(self):
        for r in self.firmware + self.nominal:
            bins = [float(r[f"age_bin_{i}"]) for i in range(1, 9)]
            self.assertAlmostEqual(sum(bins) / 8, float(r["mean_norm_age"]), delta=2e-4)
            self.assertGreaterEqual(int(r["max_sweep_frames"]), int(r["sweep_frames"]))
            whole = int(r["max_gap_all_turns"])
            self.assertGreaterEqual(whole, int(r["max_gap_turns"]))
            self.assertGreaterEqual(whole, int(r["first_poll_max_turns"]))
            self.assertGreaterEqual(whole, int(r["open_gap_max_turns"]))
            if r["policy"] == "FRESHNESS":
                self.assertEqual(int(r["max_bound_turns"]), 2 * int(r["max_sweep_frames"]) + 15)
                self.assertLessEqual(whole, int(r["max_bound_turns"]))


if __name__ == "__main__":
    unittest.main()
