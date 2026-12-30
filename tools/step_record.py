# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Recompute the tables of the iteration 098 record (drain rule without the short step, refused) from its saved rows."""

import argparse
import itertools
import math
import statistics
from pathlib import Path

from tools.experiments.stats import t_quantile
from tools.queue_judgement import check_record
from tools.wire_v11_comparison import ratio_text, read_rows

LOGS = Path(__file__).resolve().parents[1] / "logs/test"
RECORD = LOGS / "iteration-098-step.md"
RULES = ("off", "097", "step")
KINDS = {"once": "single entries", "repeat": "repeated entries", "list": "a list", "turns": "turns"}
CURE_SEEDS, NETWORK_SEEDS = range(899201, 899211), range(899211, 899219)
MIXED_SEEDS, CELL_SEEDS = range(899101, 899117), range(899301, 899333)
GROUPS = {"mixed": ("8 mixed networks, longer report period", 8, MIXED_SEEDS), "stable": ("21 stable cells", 21, CELL_SEEDS),
          "four-clients": ("4 Clients, 5 to 60 s", 6, CELL_SEEDS), "larger": ("16 to 128 Clients, 30 to 60 s", 12, CELL_SEEDS)}


def indexed(rows, names, expected):
    found = {tuple(row[name] for name in names): row for row in rows}
    if len(found) != len(rows) or found.keys() != set(expected):
        raise ValueError("Missing, duplicate or unexpected run")
    return found


def interval(values):
    """Mean and 95 % interval, Student t over the seeds."""
    mean = statistics.fmean(values)
    margin = t_quantile(0.975, len(values) - 1) * statistics.stdev(values) / math.sqrt(len(values))
    return mean, mean - margin, mean + margin


def case(period):
    return f"{period} s, SF{7 if period == '30' else 9}"


def split(rows):
    """The runs with one Client and those with 16."""
    single = itertools.product(("1",), ("30", "60"), ("0", "1"), map(str, CURE_SEEDS), ("off", "step"))
    network = itertools.product(("16",), ("30", "60"), ("1",), map(str, NETWORK_SEEDS), RULES)
    found = indexed(rows, ("clients", "period_s", "data_lost_too", "seed", "rule"), itertools.chain(single, network))
    return [row for key, row in found.items() if key[0] == "1"], [row for key, row in found.items() if key[0] == "16"]


def cure_table(rows):
    lines = ["| One Client | Drain off | Without the short step |", "|---|---:|---:|"]
    for period in ("30", "60"):
        met = [sum(max(int(row[f"least_{window}"]) for window in range(1, 7)) <= 1
                   for row in rows if row["period_s"] == period and row["rule"] == rule) for rule in ("off", "step")]
        lines.append(f"| {case(period)} | {met[0]} of 20 | {met[1]} of 20 |")
    return "\n".join(lines)


def network_table(rows):
    lines = ["| 16 Clients | Rule | Stored records per Client at the end | Without the short step against 097 | Clients above one record through a full window |",
             "|---|---|---:|---|---:|"]
    for period in ("30", "60"):
        at_end = {rule: [float(row["end"]) for row in rows if row["period_s"] == period and row["rule"] == rule] for rule in RULES}
        for rule in RULES:
            stuck = sum(int(row["stuck"]) for row in rows if row["period_s"] == period and row["rule"] == rule)
            change = "%+.3f [%.3f, %.3f]" % interval([new - old for new, old in zip(at_end["step"], at_end["097"])]) if rule == "step" else ""
            lines.append(f"| {case(period)} | {rule} | {statistics.fmean(at_end[rule]):.3f} | {change} | {stuck} of 128 |")
    return "\n".join(lines)


def kind_table(single, network):
    lines = ["| Clients | Case | Rule | " + " | ".join(f"Tables with {name}, slots per Client in 32 frames" for name in KINDS.values()) + " |",
             "|---:|---|---|" + "---:|" * len(KINDS)]
    for clients, rows, period in (("1", single, "30"), ("1", single, "60"), ("16", network, "30"), ("16", network, "60")):
        for rule in RULES:
            chosen = [row for row in rows if row["period_s"] == period and row["rule"] == rule]
            if not chosen:
                continue
            cells = []
            for kind in KINDS:
                tables, slots, frames = (sum(int(row[f"{kind}_{name}"]) for row in chosen) for name in ("tables", "slots", "client_frames"))
                cells.append(f"{tables}, {32 * slots / frames:.1f}" if tables else "0")
            lines.append(f"| {clients} | {case(period)} | {rule} | {' | '.join(cells)} |")
    return "\n".join(lines)


def ratios(rows):
    """Age against the drain off, for each group and cell."""
    result = {}
    for group, (_, count, seeds) in GROUPS.items():
        chosen = [row for row in rows if row["group"] == group]
        cells = sorted({row["cell"] for row in chosen}, key=lambda cell: (int(cell.replace("x", " ").replace("-", " ").split()[0]), cell))
        if len(cells) != count:
            raise ValueError(f"Expected {count} cells in {group}")
        found = indexed(chosen, ("cell", "seed", "rule"), itertools.product(cells, map(str, seeds), ("off", "step")))
        for cell in cells:
            logs = [math.log(float(found[cell, str(seed), "step"]["age"]) / float(found[cell, str(seed), "off"]["age"])) for seed in seeds]
            result[group, cell] = tuple(map(math.exp, interval(logs)))
    if len(rows) != sum(2 * count * len(seeds) for _, count, seeds in GROUPS.values()):
        raise ValueError("Unexpected group")
    return result


def age_tables(rows):
    found = ratios(rows)
    summary = ["| Group | Seeds | Mean | Worst cell |", "|---|---|---:|---|"]
    detail = ["| Group | Cell | Age, step against off |", "|---|---|---|"]
    for group, (label, _, seeds) in GROUPS.items():
        cells = {cell: value for (name, cell), value in found.items() if name == group}
        worst = max(cells, key=lambda cell: cells[cell][0])
        summary.append(f"| {label} | {seeds[0]} to {seeds[-1]} | {statistics.geometric_mean(value[0] for value in cells.values()):.3f} | "
                       f"{ratio_text(cells[worst])} ({worst}) |")
        detail += [f"| {group} | {cell} | {ratio_text(value)} |" for cell, value in cells.items()]
    return "\n".join(summary), "\n".join(detail)


def tables():
    single, network = split(read_rows(LOGS / "iteration-098-step-cure.csv"))
    summary, detail = age_tables(read_rows(LOGS / "iteration-098-step-age.csv.gz"))
    return "\n\n".join(("### Outage, one Client", cure_table(single), "### Outage, 16 Clients", network_table(network),
                        "### Tables while a queue waited", kind_table(single, network),
                        "### Age against the drain off", summary, "### Age, each cell", detail))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="stop when the record has other tables")
    args = parser.parse_args()
    try:
        result = tables()
        if args.check:
            check_record(RECORD.read_text(encoding="utf-8"), result)
    except (OSError, ValueError, KeyError) as error:
        parser.error(str(error))
    print(result)


if __name__ == "__main__":
    main()
