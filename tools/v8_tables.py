#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Tables of the research report from the archived runs of the wire-v8 study (MODEL).

    python -m tools.v8_tables                        reproduces the published tables
    python -m tools.v8_tables --runs rows.csv.gz     prints tables for a new run

test_v8_tables.py compares every printed row with the report.
"""
import argparse
import csv
import gzip
import re
import statistics
from math import log
from pathlib import Path

from tools.v8_study import CELLS, DUTY_CELLS, H5_CELLS, TUNED, V7_ARMS, ablation_ratios, pool_ratios, ratio_interval

ROOT = Path(__file__).resolve().parents[1]
ARCHIVE = ROOT / "logs/test"
RUNS = ARCHIVE / "iteration-089-wire-v8-v5-runs.csv.gz"
REPORT = ARCHIVE / "iteration-089-wire-v8-v5-report.txt"
NAMES = {
    "on": "all on", "half": "on and off", "weak": "weak links", "duty-on": "1 %, all on", "duty": "1 %, on and off",
    "poisson": "random reports", "log": "periods 60 to 3,600 s", "on-fifo": "all on, queue of 8",
    "half-fifo": "on and off, queue of 8", "restart": "Gateway restarts", "burst": "loss bursts", "walk": "drifting links",
    "threshold-low": "weak links, thresholds 4 dB too low", "threshold-high": "weak links, thresholds 4 dB too high",
}


def load(path=RUNS):
    rows = {}
    with gzip.open(path, "rt", encoding="ascii", newline="") as file:
        for row in csv.DictReader(file):
            values = {key: float(value) if value else None for key, value in row.items() if key not in ("cell", "arm", "seed")}
            rows[row["cell"], row["arm"], int(row["seed"])] = values
    return rows


def read_report(path=REPORT):
    """The only reader of the archived report: verdicts {family: (passed, total)}, ratios
    {(family, comparison): (ratio, low, high)} and the number of cells where H1 is at least 3."""
    text = Path(path).read_text(encoding="utf-8")
    verdicts = {family: (int(passed), int(total)) for family, passed, total in
                re.findall(r"^(H\d) (?:NOT )?SUPPORTED \((\d+)/(\d+) comparisons", text, re.M)}
    ratios = {(family, label): tuple(map(float, values.split(","))) for family, label, values in
              re.findall(r"^(H\d),([\w/-]+),([^,\n]+,[^,\n]+,[^,\n]+),", text, re.M)}
    count = re.search(r"^H1 (?:lower 95% bound|both lower 95% bounds) >= 3 in (\d+)/", text, re.M)
    return verdicts, ratios, int(count[1])


def name(cell):
    clients, kind = cell.split("-", 1)
    return f"{clients}, {NAMES[kind]}"


def number(value):
    return f"{value:.3f}" if value < 1 else f"{value:.2f}" if value < 10 else f"{value:.1f}"


def interval(values):
    mean, low, high = ratio_interval(values)
    digits = 2 if mean < 10 else 1
    return f"{mean:.{digits}f} [{low:.{digits}f}, {high:.{digits}f}]"


def younger_v7(rows, cell, seeds):
    return min(V7_ARMS, key=lambda arm: statistics.fmean(
        log(rows[cell, arm, seed]["age/T"] / rows[cell, "adaptive", seed]["age/T"]) for seed in seeds))


def tables(rows, seeds=None):
    if seeds is None:
        seeds = sorted({seed for _, _, seed in rows})
    third = any(arm == "fixed-tdma-gated" for _, arm, _ in rows)
    mean = lambda cell, arm, field: statistics.fmean(rows[cell, arm, seed][field] for seed in seeds)
    ablations = ablation_ratios(rows, seeds, CELLS if third else DUTY_CELLS)
    order = sorted(CELLS, key=lambda cell: list(NAMES).index(cell.split("-", 1)[1]))
    ratios = lambda cell, arm: [log(rows[cell, arm, s]["age/T"] / rows[cell, "adaptive", s]["age/T"]) for s in seeds]
    ratio = lambda cell, arm: interval(ratios(cell, arm))
    earlier = {cell: younger_v7(rows, cell, seeds) if third else "v7-rotation"
               for cell in CELLS}
    earlier_label = "Younger wire v7" if third else "Earlier format"

    yield "Mean age"
    yield (f"| Clients, scenario | Adaptive | Fixed TDMA | ALOHA | {earlier_label} | {earlier_label} / Adaptive | "
           "Fixed TDMA / Adaptive | Rotation, wire v8 / Adaptive |")
    yield "|---|---:|---:|---:|---:|---:|---:|---:|"
    for cell in order:
        ages = " | ".join(number(mean(cell, arm, "age/T")) for arm in ("adaptive", "fixed-tdma", "aloha", earlier[cell]))
        yield f"| {name(cell)} | {ages} | {ratio(cell, earlier[cell])} | {ratio(cell, 'fixed-tdma')} | {ratio(cell, 'v8-rotation')} |"

    if any(arm == "aloha-sf10" for _, arm, _ in rows):
        yield "Tuning of the baselines"
        yield ("| Clients, scenario | ALOHA SF, delay bound | ALOHA untuned / Adaptive | ALOHA tuned / Adaptive | "
               "Fixed TDMA SF steps | Fixed TDMA untuned / Adaptive | Fixed TDMA tuned / Adaptive |")
        yield "|---|---:|---:|---:|---:|---:|---:|"
        for cell in order:
            sf, delay, step = TUNED[cell]
            yield (f"| {name(cell)} | SF{sf}, {delay} s | {ratio(cell, 'aloha-sf10')} | {ratio(cell, 'aloha')} | "
                   f"{step} | {ratio(cell, 'fixed-tdma-base')} | {ratio(cell, 'fixed-tdma')} |")

    yield "Cost and service"
    yield "| Clients, scenario | Design | Age, s | Above two periods | Delivered | Gateway TX, s/h | Client TX, s/h |"
    yield "|---|---|---:|---:|---:|---:|---:|"
    for cell in ("16-on", "64-half", "128-on", "128-duty-on"):
        arms = [("adaptive", "Adaptive"), ("v8-rotation", "Rotation, wire v8"), ("fixed-tdma", "Fixed TDMA"),
                ("aloha", "ALOHA"), (earlier[cell], earlier_label)]
        if third and cell in DUTY_CELLS:
            arms.append(("fixed-tdma-gated", "Fixed TDMA, Beacon-gated"))
        for arm, label in arms:
            get = lambda field: mean(cell, arm, field)
            yield (f"| {name(cell)} | {label} | {get('age_s'):,.0f} | {100 * get('over_2T'):.1f} % | {100 * get('delivered'):.1f} % | "
                   f"{get('gw_tx_s/h'):.1f} | {get('client_tx_s/h'):.2f} |")

    yield "Parts"
    header = "| Part removed | Scenarios | Pooled ratio | Smallest and largest ratio of one scenario |"
    yield header + (" All 26 scenarios, pooled ratio |" if third else "")
    yield "|---|---:|---:|---:|" + ("---:|" if third else "")
    for part, label in (("hint", "Announced sample time"), ("pacing", "Spacing of the Beacons"), ("outer-loop", "Correction of the thresholds")):
        cells = [ablations[part][cell] for cell in H5_CELLS[part]]
        single = [ratio_interval(values)[0] for values in cells]
        line = f"| {label} | {len(cells)} | {interval(pool_ratios(cells))} | {min(single):.2f} to {max(single):.2f} |"
        yield line + (f" {interval(pool_ratios(ablations[part].values()))} |" if third else "")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--runs", type=Path, default=RUNS, help="gzip CSV of per-seed study rows")
    for line in tables(load(parser.parse_args().runs)):
        print(line)


if __name__ == "__main__":
    main()
