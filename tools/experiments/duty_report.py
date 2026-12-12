# SPDX-License-Identifier: GPL-3.0-only
"""Archive a duty sweep and report age gates from its paired observations."""

import argparse
import csv
import gzip
import io
import json
from pathlib import Path
import shutil

from .contrasts import fnv1a64
from .replay import gzip_file
from .stats import mean_interval

CANDIDATES = ("DUTY_WINDOW", "DUTY_CALENDAR", "DUTY_ADR_CALENDAR")
BASELINES = ("ROTATION", "FRESHNESS", "ALOHA")


def read(path):
    with path.open(encoding="utf-8", newline="") as stream:
        return list(csv.DictReader(stream))


def archive(root, output):
    manifest_path = root / "manifest.json"
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    if manifest["status"] != "complete":
        raise ValueError("sweep is incomplete")
    scenario_by_hash = {}
    for entry in manifest["scenarios"]:
        raw = (root / entry["file"]).read_bytes()
        scenario = dict(line.split("=", 1) for line in raw.decode().splitlines())
        budget = int(scenario.get("model_duty_ppm", 0))
        scenario_by_hash[fnv1a64(raw)] = (budget, int(scenario["clients"]), float(scenario["control_loss"]))
    rows = []
    for path in sorted((root / "runs").glob("*/run.csv")):
        run, = read(path)
        duty, = read(path.with_name("duty.csv"))
        if run["evidence"] != duty["evidence"] or duty["evidence"] != "MODEL":
            raise ValueError("unexpected evidence label")
        rows.append(run | duty)
    if len(rows) != manifest["run_count"]:
        raise ValueError("raw run count differs from manifest")
    output.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(manifest_path, output / "manifest.json")
    for name in ("aggregate", "stats"):
        gzip_file(root / f"{name}.csv", output / f"{name}.csv.gz")
    with (output / "runs.csv.gz").open("wb") as compressed:
        with gzip.GzipFile(filename="", mode="wb", fileobj=compressed, mtime=0) as binary:
            with io.TextIOWrapper(binary, encoding="utf-8", newline="") as stream:
                writer = csv.DictWriter(stream, fieldnames=list(rows[0]), lineterminator="\n")
                writer.writeheader()
                writer.writerows(rows)

    grouped = {}
    for row in rows:
        if row["feasible"] != "1":
            raise ValueError("unexpected infeasible row in duty sweep")
        scenario = scenario_by_hash[row["scenario_hash"]]
        grouped.setdefault(scenario, {}).setdefault(row["access"], {})[int(row["seed"])] = row
    report(grouped)


def ci(values):
    mean, half = mean_interval(list(values))
    return f"{mean:.2f} [{mean-half:.2f}, {mean+half:.2f}]"


def report(grouped):
    policies = [name for name in BASELINES + CANDIDATES if name in next(iter(grouped.values()))]
    print("MODEL | Budget | Clients | Extra control loss | Paired seeds | " + " | ".join(policies))
    for (budget, clients, loss), entries in sorted(grouped.items()):
        seeds = sorted(entries["FRESHNESS"])
        if any(set(group) != set(seeds) for group in entries.values()):
            raise ValueError("unpaired seeds")
        values = [ci(float(entries[policy][seed]["aoi_norm_mean"]) for seed in seeds) for policy in policies]
        print(f"| {budget / 10000:g}% | {clients} | {loss:g} | {len(seeds)} | " + " | ".join(values) + " |")
    print()
    print("MODEL | Budget | Clients | Loss | Policy | Age - 2*ALOHA | Age - freshness | Delivery ratio delta | Miss ratio delta | Worst age delta")
    for (budget, clients, loss), entries in sorted(grouped.items()):
        for policy in CANDIDATES:
            if policy not in entries:
                continue
            contrasts = [
                ("aoi_norm_mean", "ALOHA", 2),
                ("aoi_norm_mean", "FRESHNESS", 1),
                ("app_delivery_ratio", "FRESHNESS", 1),
                ("deadline_miss_ratio", "FRESHNESS", 1),
                ("worst_client_norm_age", "FRESHNESS", 1),
            ]
            values = [
                ci(float(row[metric]) - factor * float(entries[reference][seed][metric])
                   for seed, row in sorted(entries[policy].items()))
                for metric, reference, factor in contrasts
            ]
            print(f"| {budget / 10000:g}% | {clients} | {loss:g} | {policy} | " + " | ".join(values) + " |")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sweep", type=Path)
    parser.add_argument("archive", type=Path)
    args = parser.parse_args()
    archive(args.sweep, args.archive)
