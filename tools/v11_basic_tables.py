# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Tables of the runs of iteration 101 from the archived rows, without an engine.

    uv run --no-project --with numpy==2.1.3 --with scipy==1.14.1 python -m tools.v11_basic_tables [FOLDER]

FOLDER holds basic.csv, joint.csv, wrong.csv and aloha.csv. Without it the archive in logs/test is read.
"""
import csv
import gzip
import math
from pathlib import Path
import sys

import numpy as np
from scipy import stats

LOGS = Path(__file__).resolve().parents[1] / "logs/test"
LIMITS = ("05", "07", "1", "2", "5", "10", "none")


def read(name, folder):
    path = LOGS / f"iteration-101-{name}-rows.csv.gz" if folder is None else folder / f"{name}.csv"
    if not path.exists():
        return {}
    with (gzip.open(path, "rt", encoding="ascii") if path.suffix == ".gz" else path.open(encoding="ascii")) as stream:
        return {(r["cell"], r["arm"], int(r["seed"])): r for r in csv.DictReader(stream)}


def interval(values, alpha=0.05):
    values = np.asarray(values)
    half = stats.t.ppf(1 - alpha / 2, len(values) - 1) * values.std(ddof=1) / math.sqrt(len(values))
    return np.exp([values.mean(), values.mean() - half, values.mean() + half])


def show(v):
    return "{:.3f} [{:.3f}, {:.3f}]".format(*v)


def logs(over, under, cells, a, b, seeds, field="age"):
    return np.array([[math.log(float(over[c, a, s][field]) / float(under[c, b, s][field])) for s in seeds] for c in cells])


def mean(rows, cells, arm, seeds, field):
    return np.mean([float(rows[c, arm, s][field]) for c in cells for s in seeds])


def basic(new):
    with gzip.open(LOGS / "iteration-093-wire-v10-runs.csv.gz", "rt", encoding="ascii") as stream:
        old = {(r["cell"], r["arm"], int(r["seed"])): r for r in csv.DictReader(stream)}
    seeds = [s for s in range(9900, 9940) if all((c, "v11", s) in new for c in {c for c, _, _ in old})]
    cells = list(dict.fromkeys(c for c, _, _ in old))
    print(f"Basic networks and variations, {len(cells)} cells, {len(seeds)} seeds")
    end = lambda *names: [c for c in cells if any(c.endswith("-" + n) for n in names)]
    plane = [f"{n}-{x}" for n in (16, 64, 128) for x in LIMITS]
    groups = {
        "all 21 basic": plane, **{f"{n} Clients": [f"{n}-{x}" for x in LIMITS] for n in (16, 64, 128)},
        "128 from 0.7 %": [f"128-{x}" for x in LIMITS[1:]], "128 at 0.5 %": ["128-05"],
        "all 60 s, 128": [c for c in end("all60") if c.startswith("128")], "all 60 s, 64": [c for c in end("all60") if c.startswith("64")],
        "half 60 s": end("half60"), "all 900 s": end("all900"), "random samples": end("poisson"), "thresholds 3 dB": end("thr3"),
        "drift": end("drift"), "weak links": end("weak"), "lost Beacons, blockage": end("loss"), "all 123": cells}
    print("| Cells | Number | v11 / calendar | v10 / calendar | v11 / v10 | v11 / ALOHA |\n|---|---:|---|---|---|---|")
    for name, group in groups.items():
        print(f"| {name} | {len(group)} | {show(interval(logs(new, old, group, 'v11', 'dense', seeds).mean(0)))} | "
              f"{show(interval(logs(old, old, group, 'v10', 'dense', seeds).mean(0)))} | {show(interval(logs(new, old, group, 'v11', 'v10', seeds).mean(0)))} | "
              f"{show(interval(logs(new, old, group, 'v11', 'aloha', seeds).mean(0)))} |")
    count = [0, 0, 0]
    changed = []
    for c in cells:
        v = interval(logs(new, old, [c], "v11", "dense", seeds)[0], 0.05 / 123)
        w = interval(logs(old, old, [c], "v10", "dense", seeds)[0], 0.05 / 123)
        sign = lambda x: 0 if x[2] < 1 else 1 if x[1] > 1 else 2
        count[sign(v)] += 1
        if sign(v) != sign(w):
            changed.append(f"{c} {show(w)} -> {show(v)}")
    print(f"\nSimultaneous count, younger / older / not distinguishable: {count}\nChanged against v10: {'; '.join(changed) or 'none'}")
    points = [interval(logs(new, old, [c], "v11", "dense", seeds)[0]) for c in (*(f"64-{x}" for x in LIMITS[2:]), *(f"128-{x}" for x in LIMITS[1:]))]
    print("Points of the claim:", ", ".join(f"{p[0]:.3f}" for p in points), "| largest upper end", f"{max(p[2] for p in points):.3f}")
    tail = sum(mean(new, [c], "v11", seeds, "older_than_2") > mean(old, [c], "dense", seeds, "older_than_2") for c in cells)
    print(f"Calendar has less time above two periods in {tail} of {len(cells)}")
    ages = [(mean(new, [c], "v11", seeds, "age"), mean(old, [c], "dense", seeds, "age")) for c in plane]
    print("Ages in the basic networks, v11", f"{min(a for a, _ in ages):.3f} to {max(a for a, _ in ages):.3f}, calendar {min(b for _, b in ages):.3f} to {max(b for _, b in ages):.3f}")
    for c in ("128-1",):
        print(c, "age and share, v11", *(f"{mean(new, [c], 'v11', seeds, k):.4f}" for k in ("age", "delivery")), "calendar", *(f"{mean(old, [c], 'dense', seeds, k):.4f}" for k in ("age", "delivery")))
    share = [mean(new, [c], "v11", seeds, "client_tx_s_h") / mean(old, [c], "dense", seeds, "client_tx_s_h") for c in plane]
    print(f"Client airtime against the calendar, basic: {min(share):.2f} to {max(share):.2f}")
    for arm in ("sense", "known-times"):
        print("v11 /", arm, show(interval(logs(new, old, plane, "v11", arm, seeds).mean(0))))
    print("\n| Cell | v11 / calendar |\n|---|---|")
    for c in cells:
        print(f"| {c} | {show(interval(logs(new, old, [c], 'v11', 'dense', seeds)[0]))} |")


def joint(rows):
    cells = [f"N{n:02d}" for n in range(1, 21)]
    for seeds in (range(902001, 902013), range(902007, 902013)):
        arms = [a for a in dict.fromkeys(a for _, a, _ in rows) if all((c, a, s) in rows for c in cells for s in seeds)]
        print(f"\nJoint networks, seeds {seeds[0]} to {seeds[-1]}\n| Arm | Mean age | Share delivered | v11 / arm | arm / tuned calendar |\n|---|---:|---:|---|---|")
        for a in arms:
            ratio = lambda x, y: show(interval(logs(rows, rows, cells, x, y, seeds).mean(0))) if x != y else "1"
            print(f"| {a} | {mean(rows, cells, a, seeds, 'age'):.1f} | {100 * mean(rows, cells, a, seeds, 'delivery_share'):.1f} | {ratio('v11', a)} | {ratio(a, 'tuned')} |")


def main():
    folder = Path(sys.argv[1]) if len(sys.argv) > 1 else None
    new = read("basic", folder)
    if new:
        basic(new)
    if folder:
        rows = read("joint", folder) | read("wrong", folder) | read("aloha", folder)
    else:
        rows = read("joint", None)
    if rows:
        joint(rows)


if __name__ == "__main__":
    main()
