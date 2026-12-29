# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Lower bound on the age (Proposition 4) next to the designs of the study, MODEL.

    python -m tools.experiments.bounds.age_bound BOUND ENGINE --out FILE.csv

BOUND is age_bound.cpp, ENGINE the experiment engine (README.md of this directory). Seeds 1 to 5, no held-out seed.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
import csv
import math
from pathlib import Path
import statistics
import subprocess
import tempfile

from tools import v9_study as study

CELLS = ("16-05", "16-1", "64-05", "64-1", "64-none", "128-05", "128-07", "128-1", "128-2", "128-none",
         "64-1-loss", "64-2-outage", "64-2-weak")
ARMS = ("v9", "calendar", "aloha", "slotted", "v8")
BOUNDS = ("received_always", "received_with_blockage", "bound", "bound_without_position_in_frame", "greedy_without_gateway")


def bound(program, cell, seed):
    with tempfile.TemporaryDirectory(prefix="age-bound-") as temp:
        scenario = Path(temp) / "scenario.txt"
        scenario.write_text("".join(f"{key}={value}\n" for key, value in study.options_for(cell, "v9").items()
                                    if key not in ("access", "sf_policy")), encoding="ascii")
        out = subprocess.run([str(program), str(scenario), str(seed), "1", "10"], check=True, capture_output=True, text=True).stdout
    return [float(x) for x in out.split()[1:]]


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("bound", type=Path)
    parser.add_argument("engine", type=Path)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--jobs", type=int, default=4)
    options = parser.parse_args()
    settings = study.FROZEN_SETTINGS["settings"]

    def run(job):
        cell, seed = job
        ages = [study.simulate(options.engine.resolve(), cell, arm, seed, settings[cell].get(arm))["age"] for arm in ARMS]
        return [cell, seed, *bound(options.bound.resolve(), cell, seed), *ages]

    with ThreadPoolExecutor(options.jobs) as pool:
        rows = list(pool.map(run, [(cell, seed) for cell in CELLS for seed in range(1, 6)]))
    with options.out.open("w", encoding="ascii", newline="") as file:
        writer = csv.writer(file, lineterminator="\n")
        writer.writerow(("cell", "seed", *BOUNDS, *ARMS))
        writer.writerows([[x if isinstance(x, (str, int)) else f"{x:.6f}" for x in row] for row in rows])
    mean = lambda values: math.exp(statistics.fmean(map(math.log, values)))
    for cell in CELLS:
        part = [row[2:] for row in rows if row[0] == cell]
        limit = [row[2] for row in part]
        print(cell, *(f"{name} {mean([row[n] for row in part]):.3f}" for n, name in enumerate(BOUNDS) if n != 3),
              *(f"{arm} {mean([row[5 + n] for row in part]):.3f} ({mean([row[5 + n] / x for row, x in zip(part, limit)]):.2f})"
                for n, arm in enumerate(ARMS)))
    print(f"{len(rows) * len(ARMS)} runs, smallest age / bound {min(age / row[4] for row in rows for age in row[7:]):.3f}")


if __name__ == "__main__":
    main()
