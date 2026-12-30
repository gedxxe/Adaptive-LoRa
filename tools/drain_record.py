# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Recompute the tables of the iteration 097 record (repair of ERR-291) from its saved rows."""

import argparse
import itertools
import math
import statistics
from pathlib import Path

from tools import queue_judgement
from tools.experiments.stats import t_quantile
from tools.wire_v11_comparison import ratio_text, read_rows

LOGS = Path(__file__).resolve().parents[1] / "logs/test"
RECORD = LOGS / "iteration-097-drain.md"
SEEDS = range(897001, 897025)
# Arm: wire, held sample, queue depth, drain. Wire v10 has the planner of the arm that it stands against.
COMPARISONS = (("v11:1:8:1", "v11:1:8:0"), ("v11:0:0:1", "v11:0:0:0"), ("v11:1:8:1", "v10:1:8:1"), ("v11:1:8:1", "v10:0:8:0"))
RULES = ("096", "drain")
BLOCKS = {"named": (895101, 895201), "fresh": (895401, 895501)}  # First seed of the cure and of the check for harm.
# Rule and seeds: those that found the loss, fresh ones, and the refused change of the guard on the same fresh ones.
NEIGHBOUR_BLOCKS = (("drain", range(895301, 895309)), ("drain", range(898101, 898117)), ("guard", range(898101, 898117)))
NEIGHBOUR_CELLS = 8
GUARD_BLOCK = 898301  # The refused change of the guard, one run.
GROUPS = {"stable": ("21 stable cells", 21), "four-clients": ("4 Clients, 5 to 60 s", 6), "larger": ("16 to 128 Clients, 30 to 60 s", 12)}


def cure_table(rows):
    """Runs in which the queue falls to one record or none in each of the six windows of 10 min."""
    found = {}
    for row in rows:
        key = row["rule"], int(row["period_s"]), int(row["data_lost_too"]), int(row["seed"])
        if key in found:
            raise ValueError(f"Duplicate run: {key}")
        found[key] = max(int(row[f"least_{window}"]) for window in range(1, 7)) <= 1
    seeds = {name: range(first, first + 10) for name, (first, _) in BLOCKS.items()}
    if found.keys() != set(itertools.product(RULES, (30, 60), (0, 1), itertools.chain(*seeds.values()))):
        raise ValueError("Unexpected set of runs of the cure")
    lines = ["| Case | Seeds | Rule of 096 | With drain |", "|---|---|---:|---:|"]
    for period, name in itertools.product((30, 60), seeds):
        met = [sum(found[rule, period, both, seed] for both in (0, 1) for seed in seeds[name]) for rule in RULES]
        lines.append(f"| {period} s, SF{7 if period == 30 else 9} | {seeds[name][0]} to {seeds[name][-1]} | {met[0]} of 20 | {met[1]} of 20 |")
    return "\n".join(lines)


def harm_table(rows, blocks=tuple(first for _, first in BLOCKS.values()), rule="drain", digits=3):
    """Age with the rule against that of 096: geometric mean over 8 seeds in each cell, then over the cells."""
    ages = {}
    for row in rows:
        key = row["group"], row["cell"], int(row["seed"]), row["rule"]
        if key in ages:
            raise ValueError(f"Duplicate run: {key}")
        ages[key] = float(row["age"])
    lines = ["| Cells | Seeds | Mean | Worst |", "|---|---|---:|---|"]
    used = 0
    for group, (label, count) in GROUPS.items():
        cells = sorted({key[1] for key in ages if key[0] == group})
        if len(cells) != count:
            raise ValueError(f"Expected {count} cells in {group}")
        for first in blocks:
            seeds = range(first, first + 8)
            ratios = {cell: math.exp(statistics.fmean(math.log(ages[group, cell, seed, rule] / ages[group, cell, seed, "096"])
                                                      for seed in seeds)) for cell in cells}
            used += 2 * len(cells) * len(seeds)
            worst = max(cells, key=ratios.__getitem__)
            lines.append(f"| {label} | {seeds[0]} to {seeds[-1]} | {statistics.geometric_mean(ratios.values()):.{digits}f} | {ratios[worst]:.{digits}f} ({worst}) |")
    if used != len(ages):
        raise ValueError("Unexpected development runs")
    return "\n".join(lines)


def neighbour_table(rows):
    """Age against the rule of 096, apart for the slow Clients (neighbours) and the fast ones. Student t over the paired seeds."""
    ages = {}
    for row in rows:
        key = row["cell"], int(row["seed"]), row["rule"]
        if key in ages:
            raise ValueError(f"Duplicate run: {key}")
        ages[key] = {part: float(row[part]) for part in ("neighbours", "fast", "all")}
    cells = sorted({cell for cell, _, _ in ages}, key=lambda cell: (int(cell.split()[0]), cell))
    expected = {(cell, seed, arm) for cell in cells for rule, seeds in NEIGHBOUR_BLOCKS for seed in seeds for arm in ("096", rule)}
    if len(cells) != NEIGHBOUR_CELLS or ages.keys() != expected:
        raise ValueError("Unexpected set of runs of the neighbours")
    lines = ["| Clients, fast / slow period in s | Rule | Seeds | Neighbours | Fast Clients | All |", "|---|---|---|---|---|---|"]
    for (rule, seeds), cell in itertools.product(NEIGHBOUR_BLOCKS, cells):
        texts = []
        for part in ("neighbours", "fast", "all"):
            logs = [math.log(ages[cell, seed, rule][part] / ages[cell, seed, "096"][part]) for seed in seeds]
            mean, margin = statistics.fmean(logs), t_quantile(0.975, len(logs) - 1) * statistics.stdev(logs) / math.sqrt(len(logs))
            texts.append(ratio_text((math.exp(mean), math.exp(mean - margin), math.exp(mean + margin))))
        lines.append(f"| {cell} | {rule} | {seeds[0]} to {seeds[-1]} | {' | '.join(texts)} |")
    return "\n".join(lines)


def tables():
    return "\n\n".join((
        "### Cure", cure_table(read_rows(LOGS / "iteration-097-drain-cure.csv")),
        "### Development cells, age with drain against the rule of 096",
        harm_table(read_rows(LOGS / "iteration-097-drain-development.csv.gz")),
        "### Neighbours in mixed networks, age against the rule of 096",
        neighbour_table(read_rows(LOGS / "iteration-097-drain-neighbours.csv.gz")),
        "### The refused change of the guard, age against the rule of 096",
        harm_table(read_rows(LOGS / "iteration-097-drain-guard.csv.gz"), (GUARD_BLOCK,), "guard", 4),
        "### Judged run", queue_judgement.summary(read_rows(LOGS / "iteration-097-drain-judged.csv.gz"), COMPARISONS, SEEDS)))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="stop when the record has other tables")
    args = parser.parse_args()
    try:
        result = tables()
        if args.check:
            queue_judgement.check_record(RECORD.read_text(encoding="utf-8"), result)
    except (OSError, ValueError, KeyError) as error:
        parser.error(str(error))
    print(result)


if __name__ == "__main__":
    main()
