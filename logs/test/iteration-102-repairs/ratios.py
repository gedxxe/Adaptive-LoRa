# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Print the tables of iteration-102-repairs.md from the rows. Run in the root of the repository with Python 3 only."""
import csv
import gzip
import math
from pathlib import Path
import statistics

HERE = Path(__file__).parent
T = {20: 2.093, 24: 2.069, 40: 2.023}  # Student t, 95 %, for n values.


def read(path):
    with gzip.open(path, "rt", encoding="ascii") as stream:
        return list(csv.DictReader(stream))


def interval(values, ratio=False):
    mean = statistics.fmean(values)
    half = T[len(values)] * statistics.stdev(values) / math.sqrt(len(values))
    result = mean, mean - half, mean + half
    return tuple(map(math.exp, result)) if ratio else result


def compare(title, new, old, share, each=False):
    """new and old: {cell: {seed: row}}."""
    cells, seeds = list(new), list(next(iter(new.values())))
    age = {c: [math.log(float(new[c][s]["age"]) / float(old[c][s]["age"])) for s in seeds] for c in cells}
    points = {c: [100 * (float(new[c][s][share]) - float(old[c][s][share])) for s in seeds] for c in cells}
    over_seeds = interval([statistics.fmean(age[c][i] for c in cells) for i in range(len(seeds))], True)
    worst = max(cells, key=lambda c: statistics.fmean(age[c]))
    least = min(cells, key=lambda c: statistics.fmean(points[c]))
    text = "| {} | {} | {:.4f} [{:.4f}, {:.4f}] | {} {:.3f} [{:.3f}, {:.3f}] | {:+.2f} | {} {:+.2f} [{:+.2f}, {:+.2f}] |"
    print(text.format(title, len(cells), *over_seeds, worst, *interval(age[worst], True),
                      statistics.fmean(map(statistics.fmean, points.values())), least, *interval(points[least])))
    if len(cells) == 20:
        print("|   over the cells | | {:.4f} [{:.4f}, {:.4f}] |".format(*interval([statistics.fmean(v) for v in age.values()], True)))
    if each:
        for c in cells:
            print("| {} | {:.3f} [{:.3f}, {:.3f}] | {:+.2f} [{:+.2f}, {:+.2f}] |".format(
                c, *interval(age[c], True), *interval(points[c])))


def group(rows, want):
    result = {}
    for row in rows:
        if want(row):
            result.setdefault(row["cell"], {})[row["seed"]] = row
    return result


rows = read(HERE / "rows.csv.gz")
joint = lambda engine, depth: group(rows, lambda r: r["engine"] == engine and r["depth"] == depth and "-" not in r["cell"])
weak = lambda engine: group(rows, lambda r: r["engine"] == engine and "-" in r["cell"])
share = "delivery_share"
compare("eight records, all repairs", joint("repaired", "8"), joint("stock", "8"), share, True)
compare("newest only, all repairs", joint("repaired", "0"), joint("stock", "0"), share)
compare("eight records, first form", joint("first", "8"), joint("stock", "8"), share)
compare("all repairs against the first form", joint("repaired", "8"), joint("first", "8"), share)
for number in (295, 299, 300, 307):
    compare(f"only ERR-{number}", joint(f"only{number}", "8"), joint("stock", "8"), share)
compare("weak-link networks", weak("repaired"), weak("stock"), share, True)
new = group(read(HERE / "basic-rows.csv.gz"), lambda r: True)
old = group(read(HERE.parent / "iteration-101-basic-rows.csv.gz"), lambda r: r["arm"] == "v11")
compare("basic, all 123", new, old, "delivery")
compare("basic, plane", {c: v for c, v in new.items() if c.count("-") == 1}, old, "delivery", True)
for kind in sorted({c.split("-", 2)[2] for c in new if c.count("-") > 1}):
    compare(kind, {c: v for c, v in new.items() if c.endswith("-" + kind)}, old, "delivery")
