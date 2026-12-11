# SPDX-License-Identifier: GPL-3.0-only
"""Paired contrasts between any two policies of a finished experiment directory.

Reads `runs/*/run.csv` of a runner output directory, pairs the two policies
of each scenario by seed and prints, per scenario, the means, the paired
mean difference with its Student t interval and the seed counts favoring
each side. It never changes the experiment's own tables; it answers the
questions a reviewer asks after the preregistered comparisons (MODEL rows
only, like the runs it reads).

Usage:
    python -m tools.experiments.contrasts OUT --a SF/ACCESS --b SF/ACCESS [--metric aoi_norm_mean]
"""
import argparse
import csv
import json
import math
from pathlib import Path
import sys

from tools.experiments import stats


def load_runs(directory):
    rows = []
    for path in sorted(Path(directory, "runs").glob("*/run.csv")):
        with path.open(encoding="utf-8", newline="") as stream:
            rows.extend(csv.DictReader(stream))
    return rows


def fnv1a64(data):
    """The engine's scenario_hash: 64-bit FNV-1a of the scenario file bytes."""
    value = 14695981039346656037
    for byte in data:
        value = ((value ^ byte) * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return f"{value:016x}"


def scenario_sweeps(directory):
    """Map the engine's scenario_hash to the runner's sweep labels."""
    manifest = json.loads(Path(directory, "manifest.json").read_text(encoding="utf-8"))
    return {fnv1a64(Path(directory, entry["file"]).read_bytes()): entry["sweeps"] for entry in manifest["scenarios"]}


def contrasts(rows, a, b, metric):
    # A scenario where the firmware refuses either policy's network
    # (feasible=0) is not compared, as in the runner's own tables.
    refused = {row["scenario_hash"] for row in rows
               if (row["sf_policy"], row["access"]) in (a, b) and row.get("feasible") == "0"}
    by = {}
    for row in rows:
        policy = (row["sf_policy"], row["access"])
        if policy not in (a, b) or row.get(metric, "") == "" or row["scenario_hash"] in refused:
            continue
        by.setdefault(row["scenario_hash"], {}).setdefault(policy, {})[row["seed"]] = float(row[metric])
    out = []
    for scenario, values in sorted(by.items()):
        if a not in values or b not in values:
            continue
        seeds = sorted(set(values[a]) & set(values[b]), key=int)
        if not seeds:
            continue
        diffs = [values[a][s] - values[b][s] for s in seeds]
        mean, half = stats.mean_interval(diffs)
        low, high = (mean - half, mean + half) if half is not None else (math.nan, math.nan)
        out.append({
            "scenario_hash": scenario, "n": len(seeds),
            "mean_a": sum(values[a][s] for s in seeds) / len(seeds),
            "mean_b": sum(values[b][s] for s in seeds) / len(seeds),
            "difference": mean, "t_low": low, "t_high": high,
            "a_lower": sum(d < 0 for d in diffs), "a_higher": sum(d > 0 for d in diffs),
        })
    return out


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("out")
    parser.add_argument("--a", required=True, help="SF/ACCESS, for example LEGACY/FRESHNESS")
    parser.add_argument("--b", required=True, help="SF/ACCESS, for example LEGACY/ROTATION")
    parser.add_argument("--metric", default="aoi_norm_mean")
    args = parser.parse_args()
    a, b = tuple(args.a.split("/")), tuple(args.b.split("/"))
    runs = load_runs(args.out)
    labels = scenario_sweeps(args.out)
    writer = csv.writer(sys.stdout, lineterminator="\n")
    writer.writerow(["evidence", "scenario_hash", "n", "metric", "mean_a", "mean_b", "difference", "t_low",
                     "t_high", "a_lower", "a_higher", "sweeps"])
    for row in contrasts(runs, a, b, args.metric):
        sweeps = labels.get(row["scenario_hash"], {})
        label = ";".join(f"{key}={value['level']}" if isinstance(value, dict) else f"{key}={value}"
                         for key, value in sorted(sweeps.items()))
        writer.writerow(["MODEL", row["scenario_hash"], row["n"], args.metric, f"{row['mean_a']:.6g}",
                         f"{row['mean_b']:.6g}", f"{row['difference']:.6g}", f"{row['t_low']:.6g}",
                         f"{row['t_high']:.6g}", row["a_lower"], row["a_higher"], label or "base"])


if __name__ == "__main__":
    main()
