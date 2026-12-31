# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Pure ALOHA in the joint cells of plan 9, tuned for each cell with the ladders of plan 7. Evidence class MODEL, development.

    lockf -k /tmp/heavy4.lock python -m tools.v11_joint_aloha ENGINE ROWS.csv SETTINGS.json

Tuning: 80 settings on seeds 902101 to 902104, the best eight on 902101 to 902108, then steps of one value until none helps.
The winner runs on seeds 902001 to 902012, eight records as in plan 9.
"""
from concurrent.futures import ThreadPoolExecutor
import csv
import itertools
import json
import math
from pathlib import Path
import statistics
import subprocess
import sys
import tempfile

from tools import v10_study as plan7
from tools import v11_unseen_study as plan9

FIELDS = ("age", "delivery_share", "over_two_periods")
GRID = tuple((sf, delay, sends, gap, order) for sf in range(7, 11) for delay in (5, 15) for order in (0, 1)
             for sends, gap in ((1, 20), (2, 20), (2, 60), (4, 20), (4, 60)))


def options_for(cell, setting):
    sf, delay, sends, gap, order = setting
    row = plan9.CELLS[cell]
    options = plan9.options_for(cell, 8, "v10") | {"frame_format": "handshake"}
    for key in (*plan7.RULE, "drain"):
        options.pop(key, None)
    if not order:  # hold_newest needs newest_first.
        options.pop("hold_newest", None)
    assert options["clients"] == row["clients"]
    return options | {"newest_first": order, "aloha_sf": sf, "aloha_delay_max_s": delay, "aloha_sends": sends, "aloha_gap_s": gap}


def simulate(engine, cell, setting, seed):
    with tempfile.TemporaryDirectory(prefix="aloha-") as folder:
        folder = Path(folder)
        (folder / "scenario.txt").write_text(plan9.scenario_text(options_for(cell, setting)), encoding="ascii")
        result = subprocess.run([engine, "--scenario", folder / "scenario.txt", "--sf-policy", "FIXED_LINK", "--access", "ALOHA",
                                 "--seed", str(seed), "--out", folder], capture_output=True, text=True, timeout=1200)
        if result.returncode:
            raise ValueError(f"{cell} {setting}: {result.stderr.strip()}")
        reports = (next(iter(plan9.engine_csv(folder / "run.csv"))), next(iter(plan9.engine_csv(folder / "power.csv"))),
                   plan9.engine_csv(folder / "power_clients.csv"))
    return plan9.metrics(reports, None)


def steps(setting):
    for place, ladder in enumerate(plan7.ALOHA_LADDER):
        at = ladder.index(setting[place])
        for other in (at - 1, at + 1):
            if 0 <= other < len(ladder):
                yield (*setting[:place], ladder[other], *setting[place + 1:])


def main():
    engine, rows, settings = str(Path(sys.argv[1]).resolve()), Path(sys.argv[2]), Path(sys.argv[3])
    chosen = json.loads(settings.read_text(encoding="ascii")) if settings.exists() else {}
    with ThreadPoolExecutor(2) as pool:
        for cell in plan9.JOINT:
            if cell in chosen:
                continue
            ages = {}

            def score(candidates, count):
                candidates = list(dict.fromkeys(candidates))
                jobs = [(setting, seed) for setting in candidates for seed in range(902101, 902101 + count) if (setting, seed) not in ages]
                ages.update(zip(jobs, pool.map(lambda job: math.log(simulate(engine, cell, *job)["age"]), jobs)))
                return sorted((statistics.fmean(ages[setting, seed] for seed in range(902101, 902101 + count)), setting) for setting in candidates)

            ranked = score((setting for _, setting in score(GRID, 4)[:8]), 8)
            while True:
                best = ranked[0]
                ranked = sorted({*ranked, *score(steps(best[1]), 8)})
                if ranked[0] == best:
                    break
            chosen[cell] = ranked[0][1]
            settings.write_text(json.dumps(chosen), encoding="ascii")
            print(cell, chosen[cell], len(ages), flush=True)
        jobs = [(cell, seed) for seed in range(902001, 902013) for cell in plan9.JOINT]
        with rows.open("w", encoding="ascii", newline="") as stream:
            writer = csv.writer(stream, lineterminator="\n")
            writer.writerow(("cell", "arm", "seed", *FIELDS))
            for (cell, seed), values in zip(jobs, pool.map(lambda job: simulate(engine, job[0], tuple(chosen[job[0]]), job[1]), jobs)):
                writer.writerow((cell, "aloha", seed, *(f"{values[key]:.12g}" for key in FIELDS)))


if __name__ == "__main__":
    main()
