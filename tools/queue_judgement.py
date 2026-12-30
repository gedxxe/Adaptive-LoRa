# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Recompute paired MODEL ratios from the queue judgement rows of iterations 096 and 097."""

import argparse
import itertools
import math
import statistics
from pathlib import Path

from tools.wire_v11_agreement_study import cluster_interval, joint
from tools.wire_v11_comparison import ratio_text, read_rows

CELLS = tuple(sorted(joint.CELLS))
SEEDS = range(896001, 896025)
METRICS = {"mean": "Mean age", "best": "Best half age", "worst10": "Worst tenth age",
           "share": "Share delivered"}
START = "<!-- queue-judgement-start -->\n"
END = "\n<!-- queue-judgement-end -->"


def index_rows(rows, arms, seeds=SEEDS):
    indexed = {}
    limits = {}
    for row in rows:
        arm = row["arm"]
        if arm not in arms:
            continue
        cell = row["cell"]
        key = cell, int(row["seed"]), arm
        if key in indexed:
            raise ValueError(f"Duplicate row: {key}")
        limit = int(row["limit"]) if row["limit"] else None
        if limits.setdefault(cell, limit) != limit:
            raise ValueError(f"Inconsistent Gateway limit in {cell}")
        metrics = {metric: float(row[metric]) for metric in METRICS}
        if any(not math.isfinite(value) or value <= 0 for value in metrics.values()):
            raise ValueError(f"Expected positive finite metrics: {key}")
        indexed[key] = metrics
    if indexed.keys() != set(itertools.product(CELLS, seeds, arms)):
        raise ValueError("Each selected arm needs exactly the 40 joint cells and 24 judgement seeds")
    return indexed, limits


def profile_interval(cell_means, cells):
    profiles = {}
    for cell in cells:
        profiles.setdefault(cell.split("-")[0], []).append(cell_means[cell])
    if not profiles:
        raise ValueError("Expected joint cells on both sides of the 1 % Gateway limit")
    return ratio_text(cluster_interval([statistics.fmean(values) for values in profiles.values()]))


def cell_interval(logs):
    mean = statistics.fmean(logs)
    # Student t, 23 degrees of freedom, as in the judgement table script.
    margin = 2.069 * statistics.stdev(logs) / math.sqrt(len(logs))
    return math.exp(mean), math.exp(mean - margin), math.exp(mean + margin)


def summary(rows, comparisons, seeds=SEEDS):
    indexed, limits = index_rows(rows, {arm for pair in comparisons for arm in pair}, seeds)
    below = [cell for cell in CELLS if limits[cell] is not None and limits[cell] < 10000]
    above = [cell for cell in CELLS if cell not in below]
    lines = [
        "| Arm / reference | Metric | All cells | Below 1 % | At least 1 % |"
        " Extreme cell (paired 95 % interval) | Cells with age interval above 1.03 |",
        "|---|---|---:|---:|---:|---|---:|",
    ]
    for arm, baseline in comparisons:
        for metric, label in METRICS.items():
            intervals = {}
            cell_means = {}
            for cell in CELLS:
                logs = [math.log(indexed[cell, seed, arm][metric] /
                                 indexed[cell, seed, baseline][metric]) for seed in seeds]
                cell_means[cell] = statistics.fmean(logs)
                intervals[cell] = cell_interval(logs)
            extreme = (min if metric == "share" else max)(CELLS, key=cell_means.__getitem__)
            harms = sum(low > 1.03 for _, low, _ in intervals.values()) if metric == "mean" else "N/A"
            groups = " | ".join(profile_interval(cell_means, cells) for cells in (CELLS, below, above))
            lines.append(f"| `{arm}` / `{baseline}` | {label} | {groups} | "
                         f"{extreme} {ratio_text(intervals[extreme])} | {harms} |")
    return "\n".join(lines)


def check_record(record, expected):
    _, start, remainder = record.partition(START)
    actual, end, _ = remainder.partition(END)
    if not start or not end or actual != expected:
        raise ValueError("Queue judgement table differs from the record")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rows", type=Path, nargs="+", help="CSV or gzip CSV files")
    parser.add_argument("--second-candidate", type=Path, metavar="ROWS",
                        help="CSV or gzip CSV for a second candidate with the same arm labels")
    parser.add_argument("--compare", nargs=2, metavar=("ARM", "REFERENCE"),
                        action="append", required=True)
    parser.add_argument("--check", type=Path, metavar="RECORD")
    args = parser.parse_args()
    try:
        result = summary((row for path in args.rows for row in read_rows(path)), args.compare)
        if args.second_candidate:
            second = summary(read_rows(args.second_candidate), args.compare)
            result = f"### Candidate 1\n\n{result}\n\n### Candidate 2\n\n{second}"
        if args.check:
            check_record(args.check.read_text(encoding="utf-8"), result)
    except (OSError, ValueError, KeyError) as error:
        parser.error(str(error))
    print(result)


if __name__ == "__main__":
    main()
