# SPDX-License-Identifier: GPL-3.0-only
"""Compare two engine builds on the old scenario keys: python regress.py OLD NEW. Host timing columns are ignored."""
import csv
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from presence_study import CELLS, DUTY, cell

TIMING = {"select_us_mean", "select_us_max", "wall_s"}
CASES = {name: scenario for part in CELLS.values() for name, scenario in part.items()}
CASES["absent"] = {"clients": "16", "hours": "24", "absent_clients": "4:6:12", "silence_metrics": "1", "live_metrics": "1"}
CASES["restarts"] = {"clients": "16", "hours": "24", "client_restarts": "rate:4", "gateway_restarts": "at:8,16",
                     "traffic": "bursty", "burst_rate_factor": "5", "burst_on_s": "600", "burst_off_s": "3000"}
CASES["gateway_restart_machines"] = cell(16, "3:0.5:10:14:60", gateway_restarts="at:30,50", **DUTY)


def run(engine, scenario, arm):
    with tempfile.TemporaryDirectory(prefix="redteam-") as work:
        path = Path(work) / "scenario.txt"
        path.write_text("".join(f"{k}={v}\n" for k, v in {**scenario, "hours": min(scenario["hours"], "48", key=int)}.items()))
        subprocess.run([engine, "--scenario", str(path), "--sf-policy", "LEGACY", "--access", arm, "--seed", "9240",
                        "--out", work], check=True)
        out = {}
        for file in sorted(Path(work).glob("*.csv")):
            rows = list(csv.reader(file.open(newline="")))
            keep = [i for i, name in enumerate(rows[0]) if name not in TIMING]
            out[file.name] = [[r[i] for i in keep] for r in rows]
        return out


bad = total = 0
for name, scenario in CASES.items():
    for arm in ("ROTATION", "FRESHNESS", "LRP_SKIP", "PRESENCE"):
        total += 1
        if run(sys.argv[1], scenario, arm) != run(sys.argv[2], scenario, arm):
            bad += 1
            print("DIFFERENT", name, arm)
print(f"{total} pairs of runs, {bad} different")
sys.exit(bad != 0)
