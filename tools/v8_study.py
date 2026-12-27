#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Paired wire-v8 development study. All seeds are 31 through 36."""

import argparse
from concurrent.futures import ThreadPoolExecutor
import csv
import math
from pathlib import Path
import statistics
import subprocess
import tempfile


SEEDS = range(31, 37)
HOURS = "hours=72\nperiod_mix=two_class:60:900:0.2\npower_detail=1\n"
BLOCKAGE = "blockage=temporary:0.25:900:25\n"
ON = "machine_power=1:0:10:14:0\n"
DUTY = "profile=ID_920_923\ntx_watchdog_reserve=1\n"
GROUPS = {16: 3, 64: 8, 128: 12}
CELLS = {}
for n, groups in GROUPS.items():
    base = HOURS + f"clients={n}\n"
    outages = BLOCKAGE + f"machine_power={groups}:0.5:10:14:60\n"
    CELLS.update({
        f"{n}-on": base + ON,
        f"{n}-half": base + outages,
        f"{n}-weak": base + outages + "rf=sf_mix:0.5:0:0:0.5\n",
        f"{n}-duty": base.replace("hours=72", "hours=168") + outages + DUTY,
        f"{n}-duty-on": base.replace("hours=72", "hours=168") + ON + DUTY,
    })
CELLS["64-poisson"] = CELLS["64-half"] + "traffic=poisson\n"
CELLS["64-log"] = CELLS["64-half"].replace("two_class:60:900:0.2", "log_uniform:60:3600")

V8 = "frame_format=v8\n"
ARMS = {
    "v7-rotation": ("ROTATION", "LEGACY", ""),
    "v7-freshness": ("FRESHNESS", "LEGACY", ""),
    "aloha": ("ALOHA", "FIXED_LINK", ""),
    "fixed-tdma": ("FIXED_TDMA", "FIXED_LINK", V8),
    "v8-rotation": ("ROTATION", "LEGACY", V8),
    "v8-demand": ("DEMAND", "LEGACY", V8),
    "no-hint": ("DEMAND", "LEGACY", V8 + "v8_next_hint=0\n"),
    "no-pacing": ("DEMAND", "LEGACY", V8 + "v8_pacing=0\n"),
    "no-silence-sf": ("DEMAND", "LEGACY", V8 + "v8_silence_sf=0\n"),
    "span-2": ("DEMAND", "LEGACY", V8 + "v8_span=2\n"),
    "span-3": ("DEMAND", "LEGACY", V8 + "v8_span=3\n"),
    "empty-1": ("DEMAND", "LEGACY", V8 + "v8_empty=1\n"),
    "empty-2": ("DEMAND", "LEGACY", V8 + "v8_empty=2\n"),
    "echo-flag": ("DEMAND", "LEGACY", V8 + "v8_echo_flag=1\n"),
    "empty-4": ("DEMAND", "LEGACY", V8 + "v8_empty=4\n"),
}
FIELDS = {
    "age/T": "powered_age_norm",
    "unreset/T": "raw_age_norm",
    "age_s": "powered_age_s",
    "over_2T": "over_two_periods",
    "delivered": "app_delivery_ratio",
    "gw_tx_s/h": "gw_tx_s_per_h",
    "client_tx_s/h": "client_tx_s_per_h_mean",
    "return_s": "return_delay_mean_s",
}


def read_row(path):
    with path.open(encoding="ascii", newline="") as stream:
        return next(csv.DictReader(stream))


def simulate(engine, cell, arm, seed):
    access, sf, options = ARMS[arm]
    with tempfile.TemporaryDirectory(prefix="v8-run-") as tmp:
        path = Path(tmp)
        scenario = path / "scenario.txt"
        scenario.write_text(CELLS[cell] + options, encoding="ascii")
        command = [str(engine), "--scenario", str(scenario), "--sf-policy", sf,
                   "--access", access, "--seed", str(seed), "--out", tmp]
        result = subprocess.run(command, capture_output=True, text=True, timeout=120)
        if result.returncode:
            raise RuntimeError(f"{cell}/{arm}/{seed}: {result.stderr}")
        row = read_row(path / "run.csv") | read_row(path / "power.csv")
        if row["evidence"] != "MODEL" or row["feasible"] != "1":
            raise RuntimeError(f"{cell}/{arm}/{seed}: check feasibility and evidence")
        return {name: float(row[key]) if row[key] else math.nan for name, key in FIELDS.items()}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("engine", type=Path)
    parser.add_argument("--cells", nargs="+", choices=CELLS, default=list(CELLS))
    parser.add_argument("--jobs", type=int, choices=(1, 2), default=2)
    parser.add_argument("--raw", type=Path, help="Write the paired development rows as CSV")
    args = parser.parse_args()
    engine = args.engine.resolve()
    jobs = [(cell, arm, seed) for cell in args.cells for arm in ARMS for seed in SEEDS
            if arm not in ("span-2", "span-3", "no-pacing") or "duty" in cell]
    with ThreadPoolExecutor(args.jobs) as pool:
        rows = dict(zip(jobs, pool.map(lambda job: simulate(engine, *job), jobs)))

    if args.raw:
        with args.raw.open("w", encoding="ascii", newline="") as stream:
            writer = csv.writer(stream)
            writer.writerow(("cell", "arm", "seed", *FIELDS))
            for job, row in rows.items():
                writer.writerow((*job, *row.values()))

    print("MODEL. Six paired seeds per cell. Periodic floor: mean age/T >= 0.5 over complete powered periods.")
    print("cell,arm," + ",".join(FIELDS) + ",v7_rotation/arm,min_seed_gain,max_seed_gain")
    for cell in args.cells:
        for arm in ARMS:
            if (cell, arm, SEEDS[0]) not in rows:
                continue
            means = [statistics.mean(rows[cell, arm, seed][metric] for seed in SEEDS) for metric in FIELDS]
            gains = [rows[cell, "v7-rotation", seed]["age/T"] / rows[cell, arm, seed]["age/T"] for seed in SEEDS]
            print(f"{cell},{arm}," + ",".join(f"{x:.6g}" for x in
                  (*means, statistics.geometric_mean(gains), min(gains), max(gains))))


if __name__ == "__main__":
    main()
