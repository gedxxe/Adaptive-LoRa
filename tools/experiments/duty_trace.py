# SPDX-License-Identifier: GPL-3.0-only
"""Summarize the post-warm-up MODEL traces for iteration 064."""

import argparse
import csv
from collections import defaultdict
from pathlib import Path
from statistics import fmean


def rows(path):
    with path.open(newline="", encoding="utf-8") as stream:
        yield from csv.DictReader(stream)


def summarize(result):
    groups = defaultdict(list)
    for run in sorted((result / "runs").iterdir()):
        outcome, = rows(run / "run.csv")
        if outcome["evidence"] != "MODEL":
            raise ValueError("expected MODEL trace")
        clients = list(rows(run / "clients.csv"))
        warmup_s = float(outcome["hours"]) * 3600 * 0.2
        sent = [row for row in rows(run / "frames.csv")
                if float(row["time_s"]) >= warmup_s and row["beacon_tx"] == "1"]
        productive = [row for row in sent if int(row["requests"])]
        class_ages = [[float(row["aoi_norm_mean"]) for row in clients if float(row["period_s"]) == period]
                      for period in (60, 900)]
        groups[outcome["scenario_hash"], outcome["access"]].append((
            fmean(int(row["roster"]) for row in sent),
            len(productive) / len(sent),
            fmean(int(row["requests"]) for row in productive),
            fmean(int(row["delivered_distinct"]) for row in productive),
            *[fmean(ages) if ages else None for ages in class_ages],
        ))
    print("evidence,scenario_hash,access,seeds,roster,productive_share,requests_per_productive,"
          "distinct_per_productive,fast_norm_age,slow_norm_age")
    for (scenario, access), runs in sorted(groups.items()):
        metrics = ",".join(f"{fmean(value for value in values if value is not None):.6f}" for values in zip(*runs))
        print(f"MODEL,{scenario},{access},{len(runs)},{metrics}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("result", type=Path)
    summarize(parser.parse_args().result)
