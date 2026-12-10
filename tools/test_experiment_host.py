# SPDX-License-Identifier: GPL-3.0-only
"""Exercise the HOST_SM transcript with noisy, incomplete and paired synthetic input."""
import contextlib
import csv
import io
import math
from pathlib import Path
import statistics
from tempfile import TemporaryDirectory
import unittest

from tools.experiments.host import parse_hostexp as host


def log_line(rule, seed, age="1", recovery=""):
    return (f"HOSTEXP,evidence=HOST_SM,scenario=mixed,rule={rule},adr=LEGACY,seed={seed},"
            f"app_delivery_ratio=0.9,aoi_norm_mean={age},time_over_2T=0.1,"
            f"first_delivery_mean_s=1,first_delivery_max_s=2,restart_recovery_mean_s={recovery},"
            f"restart_recovery_max_s={recovery},data_tx=10,retries=1,gateway_tx_s=12,"
            "client_tx_s_mean=4,duplicates_at_app=0")


class HostExperimentParserTest(unittest.TestCase):
    def test_cli_writes_paired_intervals_and_sign_counts(self):
        lines = ["Building...", "\x1b[32m" + log_line("ROTATION", 1002, "8") + "\x1b[0m",
                 log_line("FRESHNESS", 1000, "1"), log_line("ROTATION", 1000, "2"),
                 log_line("FRESHNESS", 1001, "4"), log_line("ROTATION", 1001, "4"),
                 log_line("FRESHNESS", 1002, "11"), "All tests passed"]
        with TemporaryDirectory() as directory:
            log = Path(directory) / "pio.log"
            runs = Path(directory) / "host_runs.csv"
            summary = Path(directory) / "host_summary.csv"
            log.write_text("\n".join(lines), encoding="utf-8-sig")
            with contextlib.redirect_stdout(io.StringIO()):
                self.assertEqual(0, host.main([str(log), "--runs", str(runs), "--summary", str(summary)]))
            with runs.open(encoding="utf-8", newline="") as source:
                reader = csv.DictReader(source)
                self.assertEqual(list(host.RUN_COLUMNS), reader.fieldnames)
                raw = list(reader)
            with summary.open(encoding="utf-8", newline="") as source:
                summaries = {row["metric"]: row for row in csv.DictReader(source)}
        self.assertEqual(6, len(raw))
        self.assertEqual("1002", raw[0]["seed"])
        self.assertEqual("", raw[0]["restart_recovery_mean_s"])
        self.assertEqual(set(host.METRICS), summaries.keys())
        age = summaries["aoi_norm_mean"]
        self.assertEqual("HOST_SM", age["evidence"])
        self.assertEqual(("1", "1", "1"), (age["freshness_lower"], age["equal"], age["freshness_higher"]))
        for group, values in (("rotation", [2, 4, 8]), ("freshness", [1, 4, 11]), ("paired", [-1, 0, 3])):
            center = statistics.mean(values)
            half = 4.30265273 * statistics.stdev(values) / math.sqrt(3)
            self.assertEqual("3", age[f"{group}_n"])
            for field, expected in (("mean", center), ("low", center - half), ("high", center + half)):
                self.assertAlmostEqual(expected, float(age[f"{group}_{field}"]), places=6)
        missing = summaries["restart_recovery_mean_s"]
        self.assertEqual(("0", "", ""), (missing["paired_n"], missing["paired_mean"], missing["paired_low"]))

    def test_omits_unobserved_recovery_from_each_pair(self):
        rows = host.parse([log_line("ROTATION", 1, recovery="60"), log_line("FRESHNESS", 1, recovery="50"),
                           log_line("ROTATION", 2, recovery="80"), log_line("FRESHNESS", 2)])
        recovery = next(row for row in host.summarize(rows) if row["metric"] == "restart_recovery_mean_s")
        self.assertEqual((2, 1, 1), (recovery["rotation_n"], recovery["freshness_n"], recovery["paired_n"]))
        self.assertEqual("-10.000000", recovery["paired_mean"])
        self.assertNotIn("paired_low", recovery)

    def test_rejects_invalid_rows_and_unmatched_seeds(self):
        valid = log_line("ROTATION", 1001)
        for lines, problem in (([valid, valid], "line 2: duplicate run"),
                               ([valid.replace("data_tx=10,", "")], "missing \\[data_tx\\]"),
                               ([valid.replace("data_tx=10", "data_tx=2.5")], "nonnegative integer"),
                               ([valid.replace("time_over_2T=0.1", "time_over_2T=nan")], "finite"),
                               (["Building..."], "no HOSTEXP lines")):
            with self.subTest(problem=problem), self.assertRaisesRegex(ValueError, problem):
                host.parse(lines)
        rows = host.parse([valid, log_line("FRESHNESS", 1002)])
        with self.assertRaisesRegex(ValueError, "unmatched seed sets"):
            host.summarize(rows)


if __name__ == "__main__":
    unittest.main()
