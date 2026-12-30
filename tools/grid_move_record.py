# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Recompute the tables of the record on the move of the rescue grid (ERR-292, ADR-124) from its saved rows."""

import argparse
import collections
import random
import statistics
from pathlib import Path

from tools.queue_judgement import check_record
from tools.wire_v11_comparison import read_rows

LOGS = Path(__file__).resolve().parents[1] / "logs/test"
RECORD = LOGS / "iteration-097-grid-move.md"
ARMS = ("P", "N", "H", "E")
WATCH_S = 2400.0  # A Client without a new record counts with this time.
SILENT_S = 480  # Without a Beacon for this long a Client is blind.
KEY = ("limit", "cell", "clients", "seed", "restart")
NATURAL, FORCED = ("L90", "W", "O"), ("F11", "F21", "F41")


def load(restarts, clients):
    """Return {restart: {arm: (counts, {client: row})}}. An arm that was not run is the same program with the same input as P."""
    runs = collections.defaultdict(dict)
    for row in restarts:
        key = tuple(row[name] for name in KEY)
        if row["arm"] in runs[key]:
            raise ValueError(f"Duplicate restart: {key}")
        runs[key][row["arm"]] = ({name: float(value) for name, value in row.items() if name not in (*KEY, "arm")}, {})
    for row in clients:
        found = runs[tuple(row[name] for name in KEY)][row["arm"]][1]
        if row["client"] in found:
            raise ValueError("Duplicate Client")
        found[row["client"]] = {name: float(value) for name, value in row.items() if name not in (*KEY, "arm", "client")}
    for key, arms in runs.items():
        if any(len(found) != int(key[2]) for _, found in arms.values()):
            raise ValueError(f"Missing Clients: {key}")
        for arm in ARMS:
            arms.setdefault(arm, arms["P"])
    return runs


def pick(runs, cells, limit):
    return {key: arms for key, arms in runs.items() if key[1] in cells and key[0] == limit}


def is_blind(row):
    return row["blind_s"] >= SILENT_S


def is_stranded(row):
    return not is_blind(row) and row["first_beacon"] and not row["beacon_in_480_s"]


def wait(row):
    return row["next_record_s"] if row["next_record_s"] >= 0 else WATCH_S


def worst_tenth(rows):
    waits = sorted(map(wait, rows), reverse=True)
    return statistics.fmean(waits[:max(1, round(len(waits) / 10))])


def mean_wait(rows):
    return statistics.fmean(map(wait, rows))


def by_seed(runs, arm, chosen, value):
    """The value for each seed. The class of a Client is that in arm P."""
    seeds = collections.defaultdict(list)
    for key, arms in runs.items():
        seeds[key[3]].extend(row for client, row in arms[arm][1].items() if chosen(arms["P"][1][client]))
    return {seed: value(rows) for seed, rows in sorted(seeds.items()) if rows}


def beacons_met(runs, arm):
    seeds = collections.defaultdict(lambda: [0, 0])
    for key, arms in runs.items():
        counts = arms[arm][0]
        seeds[key[3]][0] += counts["beacons_met_old"] + counts["beacons_met_outside"]
        seeds[key[3]][1] += counts["beacons"]
    return {seed: 100 * met / sent for seed, (met, sent) in sorted(seeds.items())}


def interval(values, digits):
    """Mean over the seeds and 95 % percentile bootstrap."""
    draw = random.Random(1)
    means = sorted(statistics.fmean(draw.choices(values, k=len(values))) for _ in range(2000))
    return f"{statistics.fmean(values):+.{digits}f} [{means[50]:.{digits}f}, {means[1949]:.{digits}f}]"


def total(runs, arm, *names):
    return sum(arms[arm][0][name] for arms in runs.values() for name in names)


def arm_table(runs):
    def line(label, values, digits):
        base = values("P")
        cells = [f"{statistics.fmean(base.values()):.{digits}f}"]
        for arm in ARMS[1:]:
            other = values(arm)
            cells.append(interval([other[seed] - base[seed] for seed in base], digits))
        return f"| {label} | {' | '.join(cells)} |"

    lines = ["| | P | N - P | H - P | E - P |", "|---|---:|---|---|---|"]
    for label, chosen, value in (("Next record, all Clients, s", lambda row: True, mean_wait), ("Blind at the restart, s", is_blind, mean_wait),
                                 ("Not blind, s", lambda row: not is_blind(row), mean_wait), ("Worst tenth, blind, s", is_blind, worst_tenth),
                                 ("Worst tenth, not blind, s", lambda row: not is_blind(row), worst_tenth)):
        lines.append(line(label, lambda arm, chosen=chosen, value=value: by_seed(runs, arm, chosen, value), 1))
    lines.append(line("Beacons met by old packets, %, then points", lambda arm: beacons_met(runs, arm), 2))
    return "\n".join(lines)


def size_table(groups):
    lines = ["| Restarts | Number | Seeds | Clients | Moved after the first Beacon, P / E | Stranded after such a move | Packets outside the slot, P |",
             "|---|---:|---:|---:|---|---:|---:|"]
    for label, runs in groups:
        moved = [sum(arms[arm][0]["moves_after_first"] > 0 for arms in runs.values()) for arm in ("P", "E")]
        stranded = sum(bool(is_stranded(row)) for arms in runs.values() if arms["P"][0]["moves_after_first"] for row in arms["P"][1].values())
        outside = sum(row["outside"] for arms in runs.values() for row in arms["P"][1].values())
        lines.append(f"| {label} | {len(runs)} | {len({key[3] for key in runs})} | {sum(int(key[2]) for key in runs)} | {moved[0]} / {moved[1]} | {stranded} | {outside:.0f} |")
    return "\n".join(lines)


def forced_table(runs):
    """The stranded Client in the restarts whose grid moved after the first Beacon."""
    moved = {key: arms for key, arms in runs.items() if arms["P"][0]["moves_after_first"]}
    lines = ["| Rule | Next record of the stranded Client, s | Packets outside, each | Beacons met by them | DATA met by them |", "|---|---:|---:|---:|---:|"]
    for arm in ("P", "N"):
        rows = [arms[arm][1][client] for arms in moved.values() for client, row in arms["P"][1].items() if is_stranded(row)]
        lines.append(f"| {arm} | {mean_wait(rows):.0f} | {statistics.fmean(row['outside'] for row in rows):.1f} | "
                     f"{total(moved, arm, 'beacons_met_outside'):.0f} of {total(moved, arm, 'beacons'):.0f} | {total(moved, arm, 'data_met_outside'):.0f} |")
    return "\n".join(lines)


def tables():
    runs = load(read_rows(LOGS / "iteration-097-grid-move-restarts.csv.gz"), read_rows(LOGS / "iteration-097-grid-move-clients.csv.gz"))
    natural, limited, forced = pick(runs, NATURAL, "none"), pick(runs, NATURAL, "1 %"), pick(runs, FORCED, "none")
    light = pick(runs, ("L0", "L30", "L60"), "none")
    if [len(group) for group in (natural, limited, forced, light)] != [747, 72, 208, 57] or len(runs) != 1084:
        raise ValueError("Unexpected set of restarts")
    return "\n\n".join((
        "### Restarts", size_table((("Poor downlinks, no limit", natural), ("0, 30 and 60 % loss, no limit", light),
                                    ("Poor downlinks, limit of 1 %", limited), ("Forced, no limit", forced))),
        "### Poor downlinks without a limit, the four rules", arm_table(natural),
        "### Poor downlinks at a limit of 1 %", arm_table(limited),
        "### Forced restarts whose grid moved after the first Beacon", forced_table(forced)))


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
