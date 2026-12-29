# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Wire v11 agreement correction, iteration 095, development seeds."""

import argparse
import csv
import gzip
import itertools
import json
import math
import random
import statistics
import subprocess
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from tools import v10_joint_study as joint

ROOT = Path(__file__).resolve().parents[1]
PLAN7 = joint.plan7
JOINT_SETTINGS = json.loads((ROOT / "logs/test/iteration-094-joint-settings.json").read_text())["settings"]
QUEUE_CELLS = ("P12-L0", "P17-L0", "P12-L1", "P10-L1")
AGREEMENT_CELLS = QUEUE_CELLS + ("P01-L0", "P03-L1", "P08-L0", "P09-L1", "P11-L1", "P16-L0", "P18-L0", "P20-L1")
ARMS = ("v10", "v11", "calendar", "calendar16")
METRICS = ("mean", "worst10", "worst25", "worst50", "best50")


def schedule(kind, cell, arm):
    calendar = arm.startswith("calendar")
    policy = "dense" if calendar else "v10"
    if kind == "plan7":
        options = PLAN7.options_for(cell, policy, PLAN7.FROZEN_SETTINGS["settings"][cell].get("dense") if calendar else None)
    else:
        options = joint.options_for(cell, policy, JOINT_SETTINGS[cell] if calendar else None)
    if arm == "calendar16":
        options["fixed_guard_us"] = options["fixed_guard_us"] * 16 // 100
    if arm in ("v11", "before", "after"):
        options["rescue"] = 3
    if kind == "queue":
        options.update(queue_depth=8, newest_first=1, count_refused=1)
    return options, PLAN7.ARMS[policy][:2]


def run(engine, kind, cell, arm, seed):
    options, (access, sf) = schedule(kind, cell, arm)
    with tempfile.TemporaryDirectory() as temp:
        scenario = Path(temp, "scenario")
        scenario.write_text("".join(f"{key}={value}\n" for key, value in options.items()))
        subprocess.run([engine, "--scenario", scenario, "--sf-policy", sf, "--access", access,
                        "--seed", str(seed), "--out", temp], check=True)
        with Path(temp, "power_clients.csv").open() as stream:
            ages = sorted(float(row["powered_age_s"]) / float(row["period_s"])
                          for row in csv.DictReader(line for line in stream if not line.startswith("#")))
    n = len(ages)
    groups = (ages, ages[-math.ceil(n / 10):], ages[-math.ceil(n / 4):],
              ages[-math.ceil(n / 2):], ages[:math.ceil(n / 2)])
    return kind, cell, arm, seed, options.get("model_duty_ppm", ""), *(statistics.fmean(group) for group in groups)


def jobs(mode):
    if mode == "queue":
        groups = (("queue", QUEUE_CELLS, ("v10", "v11"), range(883001, 883025)),)
    elif mode == "agreement":
        groups = (("agreement", AGREEMENT_CELLS, ("before", "after"), range(884001, 884025)),)
    else:
        groups = (("joint", joint.CELLS, ARMS, range(734109400, 734109404)),
                  ("plan7", PLAN7.CELLS, ARMS, range(31, 35)))
    for kind, cells, arms, seeds in groups:
        for cell, seed, arm in itertools.product(cells, seeds, arms):
            yield kind, cell, arm, seed


def paired_interval(logs):
    center = statistics.fmean(logs)
    margin = 2.06865761 * statistics.stdev(logs) / math.sqrt(len(logs))
    return tuple(math.exp(value) for value in (center, center - margin, center + margin))


def cluster_interval(logs):
    generator = random.Random(1)
    draws = sorted(statistics.fmean(generator.choices(logs, k=len(logs))) for _ in range(4000))
    return tuple(math.exp(value) for value in (statistics.fmean(logs), draws[100], draws[3899]))


def summarize(rows, mode):
    def values(ratio):
        return "%.3f [%.3f, %.3f]" % ratio

    def paired(cells, a, b, metric):
        return {cell: [math.log(arms[a][metric] / arms[b][metric]) for arms in seeds.values()]
                for cell, seeds in cells.items()}

    if mode != "repeat":
        a, b = ("v11", "v10") if mode == "queue" else ("after", "before")
        groups = paired(rows[mode], a, b, "mean")
        for cell, logs in groups.items():
            print(f"{cell} {values(paired_interval(logs))}")
        if mode == "agreement":
            shared_seeds = list(map(statistics.fmean, zip(*groups.values())))
            print("All 12", values(paired_interval(shared_seeds)))
        return

    for kind, cells in rows.items():
        def limit(cell):
            limit = next(iter(cells[cell].values()))["v11"]["limit_ppm"]
            return int(limit) if limit else math.inf

        subsets = {"all": list(cells),
                   "below 1%": [cell for cell in cells if limit(cell) < 10000],
                   "at least 1%": [cell for cell in cells if limit(cell) >= 10000]}
        if kind == "plan7":
            subsets["stable plane"] = [cell for cell in cells if cell in PLAN7.study6.PLANE]
        for label, selected in subsets.items():
            for baseline in ARMS:
                if baseline == "v11":
                    continue
                for metric in METRICS:
                    logs = paired({c: cells[c] for c in selected}, "v11", baseline, metric)
                    cell_means = {cell: statistics.fmean(series) for cell, series in logs.items()}
                    if kind == "joint":
                        profiles = {cell.split("-")[0] for cell in selected}
                        clusters = [statistics.fmean(value for cell, value in cell_means.items() if cell.startswith(profile))
                                    for profile in sorted(profiles)]
                    else:
                        clusters = list(cell_means.values())
                    print(kind, label, baseline, metric, values(cluster_interval(clusters)))
                    if metric == "mean":
                        younger = sum(value < math.log(.99) for value in cell_means.values())
                        older = sum(value > math.log(1.01) for value in cell_means.values())
                        counts = (younger, len(selected) - younger - older, older)
                        worst = sorted(cell_means, key=cell_means.get, reverse=True)[:3]
                        print("  younger/within 1%/older:", *counts, "worst:",
                              ", ".join(f"{c} {math.exp(cell_means[c]):.3f}" for c in worst))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("mode", choices=("queue", "agreement", "repeat"))
    parser.add_argument("rows", type=Path)
    parser.add_argument("--engine", type=Path)
    parser.add_argument("--before", type=Path)
    parser.add_argument("--reuse-baselines", type=Path)
    parser.add_argument("--workers", type=int, default=2)
    args = parser.parse_args()
    def open_rows(path, mode):
        opener = gzip.open if path.suffix == ".gz" else open
        return opener(path, mode, newline="")

    if args.engine:
        if args.mode == "agreement" and not args.before:
            parser.error("agreement requires --before")
        baselines = {}
        if args.reuse_baselines:
            if args.mode != "repeat" or args.reuse_baselines.resolve() == args.rows.resolve():
                parser.error("--reuse-baselines needs repeat mode and a separate input archive")
            with open_rows(args.reuse_baselines, "rt") as stream:
                for row in csv.DictReader(stream):
                    if row["arm"] != "v11":
                        key = row["set"], row["cell"], row["arm"], int(row["seed"])
                        baselines[key] = tuple(row.values())

        def execute(job):
            if args.reuse_baselines and job[2] != "v11":
                return baselines[job]
            binary = args.before if job[2] == "before" else args.engine
            return run(binary.resolve(), *job)

        with open_rows(args.rows, "wt") as stream, ThreadPoolExecutor(args.workers) as pool:
            writer = csv.writer(stream)
            writer.writerow(("set", "cell", "arm", "seed", "limit_ppm", *METRICS))
            writer.writerows(pool.map(execute, jobs(args.mode)))
    rows = {}
    with open_rows(args.rows, "rt") as stream:
        for row in csv.DictReader(stream):
            arm = rows.setdefault(row["set"], {}).setdefault(row["cell"], {}).setdefault(row["seed"], {})
            arm[row["arm"]] = {metric: float(row[metric]) for metric in METRICS} | {"limit_ppm": row["limit_ppm"]}
    summarize(rows, args.mode)


if __name__ == "__main__":
    main()
