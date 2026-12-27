#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Tables of the research report from the archived runs of the wire-v8 study (MODEL).

    python -m tools.v8_tables            prints the tables of docs/research/README.md, section 8

test_v8_tables.py compares every printed row with the report.
"""
import csv
import gzip
import re
import statistics
from math import log
from pathlib import Path

from tools.v8_study import CELLS, DUTY_CELLS, H5_CELLS, ablation_ratios, pool_ratios, ratio_interval

ROOT = Path(__file__).resolve().parents[1]
# These tables reproduce the second study from its archived rows.
SEEDS = range(9200, 9240)
RUNS = ROOT / "logs/test/iteration-089-wire-v8-runs.csv.gz"
REPORT = ROOT / "logs/test/iteration-089-wire-v8-report.txt"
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
              re.findall(r"^(H\d),([\w-]+),([\d.]+,[\d.]+,[\d.]+),", text, re.M)}
    return verdicts, ratios, int(re.search(r"^H1 lower 95% bound >= 3 in (\d+)/", text, re.M)[1])


def name(cell):
    clients, kind = cell.split("-", 1)
    return f"{clients}, {NAMES[kind]}"


def number(value):
    return f"{value:.3f}" if value < 1 else f"{value:.2f}" if value < 10 else f"{value:.1f}"


def interval(values):
    mean, low, high = ratio_interval(values)
    digits = 2 if mean < 10 else 1
    return f"{mean:.{digits}f} [{low:.{digits}f}, {high:.{digits}f}]"


def tables(rows, seeds=SEEDS):
    mean = lambda cell, arm, field: statistics.fmean(rows[cell, arm, seed][field] for seed in seeds)
    ablations = ablation_ratios(rows, seeds, DUTY_CELLS)
    order = sorted(CELLS, key=lambda cell: list(NAMES).index(cell.split("-", 1)[1]))
    ratio = lambda cell, arm: interval([log(rows[cell, arm, s]["age/T"] / rows[cell, "adaptive", s]["age/T"]) for s in seeds])

    yield "Mean age"
    yield "| Clients, scenario | Adaptive | Fixed TDMA | ALOHA | Earlier format | Earlier format / Adaptive | Fixed TDMA / Adaptive | Rotation, wire v8 / Adaptive |"
    yield "|---|---:|---:|---:|---:|---:|---:|---:|"
    for cell in order:
        ages = " | ".join(number(mean(cell, arm, "age/T")) for arm in ("adaptive", "fixed-tdma", "aloha", "v7-rotation"))
        yield f"| {name(cell)} | {ages} | {ratio(cell, 'v7-rotation')} | {ratio(cell, 'fixed-tdma')} | {ratio(cell, 'v8-rotation')} |"

    yield "Cost and service"
    yield "| Clients, scenario | Design | Age, s | Above two periods | Delivered | Gateway TX, s/h | Client TX, s/h |"
    yield "|---|---|---:|---:|---:|---:|---:|"
    for cell in ("16-on", "64-half", "128-on", "128-duty-on"):
        for arm, label in (("adaptive", "Adaptive"), ("v8-rotation", "Rotation, wire v8"), ("fixed-tdma", "Fixed TDMA"),
                           ("aloha", "ALOHA"), ("v7-rotation", "Earlier format")):
            get = lambda field: mean(cell, arm, field)
            yield (f"| {name(cell)} | {label} | {get('age_s'):,.0f} | {100 * get('over_2T'):.1f} % | {100 * get('delivered'):.1f} % | "
                   f"{get('gw_tx_s/h'):.1f} | {get('client_tx_s/h'):.2f} |")

    yield "Parts"
    yield "| Part removed | Scenarios | Pooled ratio | Smallest and largest ratio of one scenario |"
    yield "|---|---:|---:|---:|"
    for part, label in (("hint", "Announced sample time"), ("pacing", "Spacing of the Beacons"), ("outer-loop", "Correction of the thresholds")):
        cells = [ablations[part][cell] for cell in H5_CELLS[part]]
        single = [ratio_interval(values)[0] for values in cells]
        yield f"| {label} | {len(cells)} | {interval(pool_ratios(cells))} | {min(single):.2f} to {max(single):.2f} |"


def main():
    for line in tables(load()):
        print(line)


if __name__ == "__main__":
    main()
