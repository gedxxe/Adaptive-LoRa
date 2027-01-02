# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Tables of the results section of docs/research/README.md from the archived run, MODEL.

    python -m tools.v9_tables

Every ratio is the age with the adaptive schedule divided by the age with the other design, below 1 in its favor:
the geometric mean over 40 paired seeds. tools/test_v9_tables.py compares the report with these tables.
"""
import collections
import csv
import functools
import gzip
import math
from pathlib import Path
import statistics

from tools.v8_study import ratio_interval

ROOT = Path(__file__).resolve().parents[1]
RUNS = ROOT / "logs/test/iteration-090-wire-v9-runs.csv.gz"
BOUND = ROOT / "logs/test/iteration-090-wire-v9-bound.csv"
REPEATS = ROOT / "logs/test/iteration-090-wire-v9-calendar-15-repeats.csv"
KNOWN_TIMES = ROOT / "logs/test/iteration-090-wire-v9-calendar-known-sampling-times.csv"
CLIENTS = (16, 64, 128)
LIMITS = {"05": "0.5 %", "07": "0.7 %", "1": "1 %", "2": "2 %", "5": "5 %", "10": "10 %", "none": "No limit"}
ANCHORS = ("16-07", "16-2", "64-05", "64-1", "64-2", "128-07", "128-2", "128-none")
CHANGES = {"log": "Spread periods", "outage": "Power on and off", "loss": "Lost Beacons, blockage", "weak": "Weak links",
           "queue8": "Queue of 8", "poisson": "Random samples", "drift": "Drifting links"}
NAMES = {"v9": "Adaptive", "calendar": "Calendar", "even-calendar": "Calendar, equal slots", "aloha": "ALOHA", "slotted": "Slotted ALOHA",
         "v8": "Wire v8"}
PARTS = {"no-hint": "Announced samples", "fixed-span": "Variable span (16 frames instead)", "short-span": "Spans above 16 frames and repeats",
         "no-repeat": "Repeats", "no-open": "Open slots", "no-outer-loop": "Loss correction of the SF rule", "request": "Order by the index (due time instead)"}


@functools.cache
def runs():
    data = collections.defaultdict(dict)
    with gzip.open(RUNS, "rt", encoding="ascii", newline="") as file:
        for row in csv.DictReader(file):
            data[row["cell"], row["arm"]][int(row["seed"])] = {k: float(v) for k, v in row.items() if k not in ("cell", "arm", "seed")}
    return data


def pooled(cells, arm, field="age"):
    """Ratio and 95 % interval over the seeds, each seed the mean logarithm over the cells."""
    data = runs()
    seeds = sorted(data[cells[0], arm])
    logs = [statistics.fmean(math.log(data[c, "v9"][s][field] / data[c, arm][s][field]) for c in cells) for s in seeds]
    return ratio_interval(logs)


def read_ages(path, stage=None):
    """Ages of a check after the run, by cell and seed."""
    data = collections.defaultdict(dict)
    with path.open(encoding="ascii", newline="") as file:
        for row in csv.DictReader(file):
            if stage is None or row["stage"] == stage:
                data[row["cell"]][int(row["seed"])] = float(row["age"])
    return data


def ages(cell, arm):
    return {seed: row["age"] for seed, row in runs()[cell, arm].items()}


def paired(top, bottom):
    """Ratio of the ages in one cell and its 95 % interval over the seeds."""
    if top.keys() != bottom.keys():
        raise ValueError("the two designs need the same seeds")
    return ratio_interval([math.log(top[seed] / bottom[seed]) for seed in sorted(top)])


def plane(clients=CLIENTS, limits=LIMITS):
    return [f"{n}-{limit}" for n in clients for limit in limits]


def label(cell):
    clients, limit = cell.split("-")[:2]
    return f"{clients}, {LIMITS[limit].lower()}"


def markdown(head, rows):
    text = [head, ["---", *["---:"] * (len(head) - 1)], *rows]
    return "\n".join("| " + " | ".join(row) + " |" for row in text)


def map_table():
    rows = []
    for arm in ("calendar", "even-calendar", "aloha", "slotted", "v8"):
        for clients in CLIENTS:
            cells = []
            for limit in LIMITS:
                mean, low, high = pooled([f"{clients}-{limit}"], arm)
                bold = arm == "calendar" and low > 1
                cells.append(f"**{mean:.2f}**" if bold else f"{mean:.2f}")
            rows.append([f"{NAMES[arm]}, {clients}", *cells])
    return markdown(["Against, Clients", *LIMITS.values()], rows)


def calendar_table():
    rows = []
    for clients in CLIENTS:
        rows.append([str(clients), *("{:.3f} [{:.3f}, {:.3f}]".format(*pooled([f"{clients}-{limit}"], "calendar")) for limit in LIMITS)])
    return markdown(["Clients", *LIMITS.values()], rows)


def knowledge_table():
    """What the sampling times are worth: a calendar that has them, and the adaptive schedule without them."""
    known = read_ages(KNOWN_TIMES, "test")
    pairs = (("Against known sampling times", lambda cell: (ages(cell, "v9"), known[cell])),
             ("Without announced samples", lambda cell: (ages(cell, "no-hint"), ages(cell, "calendar"))))
    rows = [[f"{name}, {clients}", *("{:.3f} [{:.3f}, {:.3f}]".format(*paired(*pair(f"{clients}-{limit}"))) for limit in LIMITS)]
            for name, pair in pairs for clients in CLIENTS]
    return markdown(["Ratio, Clients", *LIMITS.values()], rows)


def change_table():
    rows = []
    for anchor in ANCHORS:
        values = []
        for change in CHANGES:
            cell = f"{anchor}-{change}"
            values.append(f"{pooled([cell], 'calendar')[0]:.2f} / {max(pooled([cell], arm)[0] for arm in ('aloha', 'slotted')):.2f}")
        rows.append([label(anchor), *values])
    return markdown(["Clients, limit", *CHANGES.values()], rows)


def service_table(cells=("64-1", "64-none", "128-05", "128-1", "128-none")):
    data = runs()
    rows = []
    for cell in cells:
        for arm in ("v9", "calendar", "aloha", "slotted"):
            mean = lambda field: statistics.fmean(row[field] for row in data[cell, arm].values())
            rows.append([label(cell), NAMES[arm], f"{mean('age'):.3f}", f"{mean('typical_age'):.3f}", f"{mean('p95_client_age'):.2f}",
                         f"{100 * mean('delivery'):.1f} %", f"{mean('gateway_tx_s_h'):.1f}", f"{mean('client_tx_s_h'):.1f}"])
    return markdown(["Clients, limit", "Design", "Mean age", "Typical Client", "95th percentile", "Delivered", "Gateway TX, s/h", "Client TX, s/h"], rows)


def part_table():
    strict = plane((64, 128), ("05",)) + ["128-07"]
    poisson = [f"{anchor}-poisson" for anchor in ANCHORS]
    rows = []
    for arm, name in PARTS.items():
        single = [pooled([cell], arm)[0] for cell in plane()]
        rows.append([name, "{:.3f} [{:.3f}, {:.3f}]".format(*pooled(plane(), arm)), f"{min(single):.2f} to {max(single):.2f}",
                     f"{pooled(strict, arm)[0]:.2f}", f"{pooled(poisson, arm)[0]:.2f}"])
    return markdown(["Without", "21 cells, pooled", "One cell", "64 and 128 Clients at 0.5 %, 128 at 0.7 %", "Random samples, 8 cells"], rows)


def bound_table():
    with BOUND.open(encoding="ascii", newline="") as file:
        rows = list(csv.DictReader(file))
    mean = lambda values: math.exp(statistics.fmean(map(math.log, values)))
    text = []
    names = {"loss": "lost Beacons, blockage", "outage": "power on and off", "weak": "weak links"}
    for cell in dict.fromkeys(row["cell"] for row in rows):
        part = [row for row in rows if row["cell"] == cell]
        value = lambda key: mean([float(row[key]) for row in part])
        ratio = lambda key: f"{value(key):.3f} ({mean([float(row[key]) / float(row['bound']) for row in part]):.2f})"
        extra = cell.split("-")[2:]
        text.append([label(cell) + (f", {names[extra[0]]}" if extra else ""), f"{value('received_with_blockage'):.3f}", f"**{value('bound'):.3f}**",
                     f"{value('greedy_without_gateway'):.3f}", ratio("v9"), ratio("calendar"),
                     min((ratio(arm) for arm in ("aloha", "slotted")), key=lambda x: float(x.split()[0]))])
    return markdown(["Clients, limit", "Every packet received", "**Relaxation estimate**", "Greedy, no Gateway", "Adaptive", "Static TDMA", "Better ALOHA"], text)


TABLES = {"map": map_table, "calendar": calendar_table, "knowledge": knowledge_table, "changes": change_table, "service": service_table, "parts": part_table, "bound": bound_table}


def main():
    for name, table in TABLES.items():
        print(f"## {name}\n\n{table()}\n")
    drift = [f"{anchor}-drift" for anchor in ANCHORS]
    typical = [pooled([cell], "calendar", "typical_age")[0] for cell in drift]
    print(f"Drifting links, typical Client against the calendar: {min(typical):.2f} to {max(typical):.2f}")
    repeats = read_ages(REPEATS)
    for change in ("loss", "drift", "poisson"):
        cells = [f"{anchor}-{change}" for anchor in ANCHORS]
        print(f"Calendar with 15 repeats, {CHANGES[change].lower()}, in the order of the rows. Its age to that of the calendar:",
              *(f"{paired(repeats[cell], ages(cell, 'calendar'))[0]:.3f}" for cell in cells), "Adaptive to it:",
              *("{:.3f} [{:.3f}, {:.3f}]".format(*paired(ages(cell, "v9"), repeats[cell])) for cell in cells))
    transmit = lambda cell, arm: statistics.fmean(row["client_tx_s_h"] for row in runs()[cell, arm].values())
    share = [transmit(cell, "v9") / transmit(cell, "calendar") for cell in plane()]
    print(f"Client transmit time against the calendar: {min(share):.2f} to {max(share):.2f}")
    print("all:", {f"{c}": round(x, 2) for c, x in zip(plane(), share)})


if __name__ == "__main__":
    main()
