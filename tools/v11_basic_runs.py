# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Development runs of iteration 101: wire v11 in the cells of plan 7, and calendars with another guard or wrong periods in the
joint cells of plan 9. Evidence class MODEL.

    lockf -k /tmp/heavy4.lock python -m tools.v11_basic_runs basic ENGINE ROWS.csv
    lockf -k /tmp/heavy4.lock python -m tools.v11_basic_runs joint ENGINE ROWS.csv v11,tuned,common32,common200,tuned200
    lockf -k /tmp/heavy4.lock python -m tools.v11_basic_runs joint PATCHED_ENGINE ROWS.csv wrong0,wrong20,wrong50

A stopped run goes on with the same command. Two engines run at once.
"""
from concurrent.futures import ThreadPoolExecutor
import csv
import gzip
import json
import os
from pathlib import Path
import sys
import tempfile

from tools import v10_study as plan7
from tools import v11_unseen_study as plan9

LOGS = Path(__file__).resolve().parents[1] / "logs/test"
PRESENT = {"rescue": 3, "drain": 1}
COMMON = (8, 2, 0.5, 0.5, 7200, 30)  # The common setting of iteration 095.
WRONG = {"wrong0": "0", "wrong20": "0.2", "wrong50": "0.5"}
BASIC_FIELDS = ("age", "delivery", "older_than_2", "older_than_3", "gateway_tx_s_h", "client_tx_s_h")
JOINT_FIELDS = ("age", "delivery_share", "over_two_periods")


def tuned200():
    """For each network the setting with 200 us that had the lowest score on all 20 tuning seeds of plan 9."""
    best = {}
    with gzip.open(LOGS / "iteration-095-plan-9-tuning.csv.gz", "rt", encoding="ascii") as stream:
        for row in csv.DictReader(stream):
            if (row["depth"], row["seeds"], row["guard_us_per_s"]) == ("8", "20", "200"):
                setting = tuple(json.loads(row[key]) for key in (
                    "repeats", "sf_step", "period_weight", "slot_weight", "hold_s", "sync_s", "guard_us_per_s", "airtime"))
                best[row["cell"]] = min(best.get(row["cell"], (float("inf"),)), (float(row["mean_log_age"]), setting))
    return {cell: setting for cell, (_, setting) in best.items()}


def basic(engine, job):
    cell, arm, seed = job
    options = plan7.options_for(cell, "v10") | PRESENT
    if arm != "v11":
        raise ValueError(arm)
    return plan7.study6.run_engine(engine, "/".join(map(str, job)), plan7.ARMS["v10"][:2], options, seed, plan7.FIELDS)


def joint(engine, job, settings={}):
    cell, arm, seed = job
    if not settings:
        winners = json.loads((LOGS / "iteration-095-plan-9-settings.json").read_text(encoding="ascii"))["winners"]
        settings.update(tuned={name[:-2]: tuple(value) for name, value in winners.items() if name.endswith(":8")}, tuned200=tuned200())
    schedule = arm == "v11"
    setting = None if schedule else COMMON + (int(arm[6:]), 1) if arm.startswith("common") else settings["tuned" if arm in WRONG else arm][cell]
    options = plan9.options_for(cell, 8, "v11" if schedule else "dense", setting)
    access, sf = plan7.ARMS["v10" if schedule else "dense"][:2]
    with tempfile.TemporaryDirectory(prefix="basic-") as folder:
        folder = Path(folder)
        (folder / "scenario.txt").write_text(plan9.scenario_text(options), encoding="ascii")
        environment = {key: value for key, value in os.environ.items() if key != "WRONG_PERIODS"}
        if arm in WRONG:
            environment["WRONG_PERIODS"] = WRONG[arm]
        import subprocess
        subprocess.run([engine, "--scenario", folder / "scenario.txt", "--sf-policy", sf, "--access", access, "--seed", str(seed),
                        "--out", folder], check=True, capture_output=True, env=environment, timeout=1200)
        (run,), (power,), clients = (plan9.engine_csv(folder / f"{name}.csv") for name in ("run", "power", "power_clients"))
    if (run["evidence"], run["feasible"], run["seed"]) != ("MODEL", "1", str(seed)) or len(clients) != options["clients"]:
        raise ValueError(f"{job}: invalid run")
    return plan9.metrics((run, power, clients), None)


def main():
    mode, engine, out = sys.argv[1], str(Path(sys.argv[2]).resolve()), Path(sys.argv[3])
    if mode == "basic":
        run, fields = basic, BASIC_FIELDS
        jobs = [(cell, "v11", seed) for seed in plan7.HELD_OUT_SEEDS for cell in plan7.CELLS]
    else:
        run, fields = joint, JOINT_FIELDS
        jobs = [(cell, arm, seed) for seed in range(902001, 902013) for arm in sys.argv[4].split(",") for cell in plan9.JOINT]
    done = set()
    if out.exists():
        with out.open(encoding="ascii", newline="") as stream:
            done = {(row["cell"], row["arm"], int(row["seed"])) for row in csv.DictReader(stream)}
    jobs = [job for job in jobs if job not in done]
    with out.open("a", encoding="ascii", newline="") as stream, ThreadPoolExecutor(2) as pool:
        writer = csv.writer(stream, lineterminator="\n")
        if not stream.tell():
            writer.writerow(("cell", "arm", "seed", *fields))
        for job, values in zip(jobs, pool.map(lambda job: run(engine, job), jobs)):
            writer.writerow((*job, *(f"{values[key]:.12g}" for key in fields)))
            stream.flush()


if __name__ == "__main__":
    main()
