# SPDX-License-Identifier: GPL-3.0-only
"""Run one batch of wave 092 X2. Seed values are restricted to 1 through 20."""

import argparse
import csv
from pathlib import Path
import subprocess
import tempfile

from tools.v8_study import read_row
from tools.v9_study import ARMS, DRIFT, EXPLORE_SEEDS, FROZEN_SETTINGS, PLANE, POISSON, options_for


ARMS_X2 = {
    "base": {},
    "diagnostics": {"v9_diagnostics": 1},
    "beacon-oracle": {"v9_beacon_oracle": 1},
    "data-oracle": {"v9_data_oracle": 1},
    "both-oracles": {"v9_beacon_oracle": 1, "v9_data_oracle": 1},
    "calendar": {},
    "rescue-beacon": {"v9_rescue_beacon": 1},
    "fast-open": {"v9_fast_open": 1},
    "weighted-open": {"v9_fast_open": 2},
    "defer-irregular": {"v9_defer_irregular": 1},
}


def simulate(engine, work, cell, arm, seed, metrics):
    protocol = "calendar" if arm == "calendar" else "v9"
    setting = FROZEN_SETTINGS["settings"][cell][protocol] if protocol == "calendar" else None
    options = options_for(cell, protocol, setting) | ARMS_X2[arm]
    if metrics:
        options["v9_diagnostics"] = 1
    scenario = work / "scenario.txt"
    scenario.write_text("".join(f"{key}={value}\n" for key, value in options.items()), encoding="ascii")
    access, sf, _ = ARMS[protocol]
    subprocess.run([str(engine), "--scenario", str(scenario), "--sf-policy", sf, "--access", access,
                    "--seed", str(seed), "--out", str(work)], check=True, timeout=120)
    run = read_row(work / "run.csv")
    power = read_row(work / "power.csv")
    if run["evidence"] != "MODEL" or run["feasible"] != "1":
        raise ValueError(f"infeasible run {cell}/{arm}/{seed}")
    diagnostics = {}
    if options.get("v9_diagnostics"):
        with (work / "v9_diagnostics.csv").open(newline="", encoding="ascii") as stream:
            diagnostics = {int(row.pop("client")): row for row in csv.DictReader(
                line for line in stream if not line.startswith("#"))}
    with (work / "power_clients.csv").open(newline="", encoding="ascii") as stream:
        clients = list(csv.DictReader(line for line in stream if not line.startswith("#")))
    return {
        "cell": cell, "arm": arm, "seed": seed, "age": power["powered_age_norm"],
        "data_tx": run["data_tx"], "data_rx": run["data_rx_ok"], "gw_tx_s_h": run["gw_tx_s_per_h"],
    }, [row | diagnostics[int(row["client"]) - 1] if diagnostics else row for row in clients]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("engine", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("arm", choices=ARMS_X2)
    parser.add_argument("group", choices=("drift", "poisson", "plane"))
    parser.add_argument("--seeds", type=int, nargs="+", choices=EXPLORE_SEEDS, default=list(EXPLORE_SEEDS))
    parser.add_argument("--metrics", action="store_true", help="include the diagnostic Client counters")
    parser.add_argument("--cell", action="append", help="run only this cell in the chosen group")
    args = parser.parse_args()
    cells = {"drift": DRIFT, "poisson": POISSON, "plane": PLANE}[args.group]
    if args.cell:
        if not set(args.cell) <= set(cells):
            parser.error("--cell must belong to the chosen group")
        cells = tuple(dict.fromkeys(args.cell))
    if args.metrics and args.arm == "calendar":
        parser.error("--metrics requires a v9 arm")
    args.out.mkdir(parents=True, exist_ok=True)
    prefix = args.out / f"{args.group}-{args.arm}-{min(args.seeds)}-{max(args.seeds)}"
    with tempfile.TemporaryDirectory(dir=args.out) as temp, \
            prefix.with_suffix(".csv").open("w", newline="", encoding="ascii") as runs, \
            prefix.with_suffix(".clients.csv").open("w", newline="", encoding="ascii") as clients:
        run_writer = client_writer = None
        for cell in cells:
            for seed in args.seeds:
                result, rows = simulate(args.engine.resolve(), Path(temp), cell, args.arm, seed, args.metrics)
                if run_writer is None:
                    run_writer = csv.DictWriter(runs, fieldnames=result)
                    client_writer = csv.DictWriter(clients, fieldnames=("cell", "arm", "seed", *rows[0]))
                    run_writer.writeheader()
                    client_writer.writeheader()
                run_writer.writerow(result)
                client_writer.writerows(dict(cell=cell, arm=args.arm, seed=seed) | row for row in rows)
                runs.flush()
                clients.flush()


if __name__ == "__main__":
    main()
