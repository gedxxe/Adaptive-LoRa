# SPDX-License-Identifier: GPL-3.0-only
"""Check and summarize iteration 066 feedback traces and paired diagnostics."""

import argparse
import csv
import json
import sys
from pathlib import Path
from statistics import fmean

from tools.experiments.config import load_config
from tools.experiments.duty_trace import rows
from tools.experiments.runner import run_id
from tools.experiments.stats import STAT_FIELDS, holm_bonferroni, mean_interval, paired_summary
from tools.model_multiclient import CONTROL_PHY, airtime_us

BITMAP_US = tuple(airtime_us(95 + 4 * count, CONTROL_PHY) for count in range(9))


def feedback(path, access, warmup_s, hours):
    accepted, unconfirmed, bitmap_count, bitmap_seconds = 0, 0, 0, 0.0
    for row in rows(path):
        if float(row["time_s"]) < warmup_s:
            continue
        grants, tx, deliveries, missing = (
            int(row[name]) for name in ("granted", "bitmap_tx", "accepted_grants", "unconfirmed_grants")
        )
        air = float(row["bitmap_tx_s"])
        roster = int(row["roster"])
        expected_us = tx * BITMAP_US[roster]
        if not (0 <= missing <= deliveries <= grants and (0 if not grants else 1) <= tx <= 4):
            raise ValueError("inconsistent Grant, receipt or bitmap count")
        if (not grants and tx) or (grants and tx < 4 and
                                   (access != "FR_ACK_EARLY" or deliveries != grants)):
            raise ValueError("feedback ended before all Grant entries were accepted")
        # The preregistered grid has no restart or timing faults. Its warm-up
        # ends on the 15 s lattice and every sent frame fits its period.
        if access != "FR_ACK_COMPACT" and abs(air * 1e6 - expected_us) > 1:
            raise ValueError("full bitmap TX time disagrees with the scheduled PHY")
        if access == "FR_ACK_COMPACT":
            lower_us = tx * BITMAP_US[0]
            if not lower_us - 1 <= air * 1e6 <= expected_us + 1:
                raise ValueError("compact bitmap TX time is outside its valid range")
        accepted += deliveries
        unconfirmed += missing
        bitmap_count += tx
        bitmap_seconds += air
    if not accepted:
        raise ValueError("no accepted Grant entries for receipt diagnostic")
    return {
        "unconfirmed_fraction": unconfirmed / accepted,
        "bitmap_tx_per_h": bitmap_count / hours,
        "bitmap_tx_s_per_h": bitmap_seconds / hours,
    }


def summarize(plan_path, result):
    config = load_config(plan_path)
    manifest = json.loads((result / "manifest.json").read_text(encoding="utf-8"))
    if manifest["status"] != "complete" or manifest["config_hash"] != config.file_hash:
        raise ValueError("expected a complete run of the given plan")
    scenarios = {scenario.id: scenario for scenario in config.scenarios}
    entries = [(scenarios[entry["id"]], entry["seeds"], entry["stop"]) for entry in manifest["scenarios"]]
    fields = {scenario.id: dict(line.split("=", 1) for line in scenario.text.splitlines()
                                if line and not line.startswith("#"))
              for scenario, _, _ in entries}
    writer = csv.writer(sys.stdout, lineterminator="\n")
    writer.writerow(("evidence", "scenario_id", "profile", "duty_ppm", "clients", "control_loss",
                     "seeds", "stop"))
    for scenario, seeds, stop in entries:
        settings = fields[scenario.id]
        writer.writerow(("MODEL", scenario.id, settings["profile"], settings.get("model_duty_ppm"), scenario.clients,
                         settings["control_loss"], len(seeds), stop))

    context = ("evidence", "scenario_id", "access", "metric", "n")
    writer.writerow((*context, "mean", "t_low", "t_high"))
    comparisons = []
    for scenario, seeds, _ in entries:
        warmup = float(fields[scenario.id]["warmup_fraction"])
        by_policy = {}
        for policy in config.policies:
            if policy.access == "ALOHA":
                continue
            metrics = {}
            for seed in seeds:
                key = run_id(manifest["engine_source_hash"], scenario.text, policy, seed)
                trace = feedback(result / "runs" / key / "frames.csv", policy.access,
                                 scenario.hours * 3600 * warmup, scenario.hours * (1 - warmup))
                for name, value in trace.items():
                    metrics.setdefault(name, []).append(value)
            by_policy[policy] = metrics
            for name, values in metrics.items():
                mean, width = mean_interval(values)
                writer.writerow(("MODEL", scenario.id, policy.access, name, len(values),
                                 mean, mean - width, mean + width))
        reference = by_policy[config.reference_policy]
        for policy, metrics in by_policy.items():
            if policy == config.reference_policy:
                continue
            for name, values in metrics.items():
                stats = paired_summary(values, reference[name], "lower",
                                       config.bootstrap_resamples, config.bootstrap_seed)
                comparisons.append((("MODEL", scenario.id, policy.access, name, len(values)), stats))

    writer.writerow((*context, "reference_access", *STAT_FIELDS))
    for (key, stats), adjusted in zip(comparisons, holm_bonferroni([s["wilcoxon_p"] for _, s in comparisons])):
        stats["holm_p"] = adjusted
        writer.writerow((*key, config.reference_policy.access, *(stats[field] for field in STAT_FIELDS)))


def airtime():
    writer = csv.writer(sys.stdout, lineterminator="\n")
    writer.writerow(("evidence", "roster", "beacon_us", "grant_us", "bitmap_us", "four_bitmap_share",
                     "full_frame_us", "compact_bitmap_min_us", "frames_in_1pct_window"))
    for count in range(1, 9):
        beacon, grant, bitmap = (airtime_us(size, CONTROL_PHY)
                                  for size in (113 + 3 * count, 93 + 18 * count, 95 + 4 * count))
        total = beacon + grant + 4 * bitmap
        writer.writerow(("ANALYTICAL", count, beacon, grant, bitmap, 4 * bitmap / total, total,
                         BITMAP_US[0], 36_000_000 // total))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("plan", type=Path)
    parser.add_argument("result", type=Path)
    args = parser.parse_args()
    airtime()
    summarize(args.plan, args.result)
