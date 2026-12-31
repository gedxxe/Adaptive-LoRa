# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Rows of iteration 102: engines with and without the repairs in the cells of plan 9, arm v11. Evidence class MODEL.

    PYTHONPATH=. python logs/test/iteration-102-repairs/run.py ROWS.csv DEPTH FIRST-LAST joint|weak FOLDER ENGINE...

ENGINE is the name of a program in FOLDER: stock (c5998a88), first (41a9fc3d), repaired (f849e8d1), or only295 to only307, which
are c5998a88 with one patch of this folder. FIRST-LAST counts the evaluation seeds of plan 9 from 0. The basic networks use
`python -m tools.v11_basic_runs basic`. A stopped run goes on with the same command.
"""
from concurrent.futures import ThreadPoolExecutor
import csv
from pathlib import Path
import subprocess
import sys
import tempfile

from tools import v10_study as plan7
from tools import v11_unseen_study as plan9
from tools.wire_v11_comparison import engine_csv

FIELDS = ("age", "worst10", "best50", "delivery_share", "over_two_periods", "generated", "delivered")


def one(job):
    folder, engine, cell, depth, seed = job
    options = plan9.options_for(cell, depth, "v11", None)
    access, sf = plan7.ARMS["v10"][:2]
    with tempfile.TemporaryDirectory(prefix="repairs-") as work:
        work = Path(work)
        (work / "scenario.txt").write_text(plan9.scenario_text(options), encoding="ascii")
        subprocess.run([Path(folder).resolve() / engine, "--scenario", work / "scenario.txt", "--sf-policy", sf, "--access", access,
                        "--seed", str(seed), "--out", work], check=True, capture_output=True)
        (run,), (power,), clients = (engine_csv(work / f"{name}.csv") for name in ("run", "power", "power_clients"))
    values = plan9.metrics((run, power, clients), None)
    return {"engine": engine, "cell": cell, "depth": depth, "seed": seed} | {key: values[key] for key in FIELDS}


def main():
    out, depth, seeds, cells, folder, *engines = sys.argv[1:]
    first, last = map(int, seeds.split("-"))
    cells = plan9.JOINT if cells == "joint" else [cell for cell in plan9.CELLS if "-" in cell]
    done = set()
    if Path(out).exists():
        with open(out, encoding="ascii", newline="") as stream:
            done = {(row["engine"], row["cell"], row["depth"], int(row["seed"])) for row in csv.DictReader(stream)}
    jobs = [(folder, engine, cell, int(depth), seed) for seed in plan9.EVALUATION_SEEDS[first:last + 1] for cell in cells
            for engine in engines if (engine, cell, depth, seed) not in done]
    with open(out, "a", encoding="ascii", newline="") as stream, ThreadPoolExecutor(2) as pool:
        writer = csv.DictWriter(stream, ("engine", "cell", "depth", "seed", *FIELDS), lineterminator="\n")
        if not stream.tell():
            writer.writeheader()
        for row in pool.map(one, jobs):
            writer.writerow(row)
            stream.flush()


if __name__ == "__main__":
    main()
