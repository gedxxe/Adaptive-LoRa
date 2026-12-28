# SPDX-License-Identifier: GPL-3.0-only
"""Run one scenario with the firmware on virtual boards and with the experiment engine.

The study uses the engine, which models the protocol. The virtual bench runs the complete firmware. Both have a
modeled channel, so agreement shows that the engine follows the firmware. It says nothing about radio.

    pio test -e native -f test_virtual_bench --without-testing
    python tools/compare_bench_model.py .pio/build/native/program .pio/engine/lora_experiment
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
import csv
import os
from pathlib import Path
import re
import statistics
import subprocess
import tempfile

# name: Clients, report period in s, Beacon loss, limit of 1 %, every record kept in flash, SNR in dB if not 20
SCENARIOS = {
    "8-60s": (8, 60, 0.0, 1, 1),
    "8-60s-loss": (8, 60, 0.2, 1, 1),
    "16-300s": (16, 300, 0.0, 1, 1),
    "24-120s": (24, 120, 0.1, 1, 1),
    "16-60s-none": (16, 60, 0.0, 0, 1),
    "64-600s": (64, 600, 0.05, 1, 1),
    "128-900s": (128, 900, 0.0, 1, 1),
    "8-60s-latest": (8, 60, 0.2, 1, 0),
    "24-60s-latest": (24, 60, 0.1, 1, 0),
    # A short table that leaves samples out competes with the complete one here (ERR-232).
    "96-90s-none-latest": (96, 90, 0.1, 0, 0),
    "128-120s-none-latest": (128, 120, 0.1, 0, 0),
    # Spans of 8 frames are as long as the shortest time without a Beacon that restarts a radio (ERR-233).
    "30-60s-none-sf10": (30, 60, 0.0, 0, 1, -11),
    "32-60s-none-sf10-latest": (32, 60, 0.0, 0, 0, -11),
}


def bench(program, scenario, seed, hours):
    clients, period, loss, duty, durable, snr = (*scenario, 20)[:6]
    text = f"{clients},{clients},{hours * 3600},{hours * 600},{period},{loss},{duty},{seed},{durable},{snr}"
    result = subprocess.run([str(program)], env=os.environ | {"ADAPTIVE_LORA_BENCH_SCENARIO": text},
                            capture_output=True, text=True, check=True, timeout=7200)
    row = dict(re.findall(r"(\w+)=([^,\s]+)", result.stdout))
    return float(row["age"]), float(row["delivery"])


def model(engine, scenario, seed, hours):
    clients, period, loss, duty, durable, snr = (*scenario, 20)[:6]
    options = {
        "clients": clients, "hours": hours, "warmup_fraction": 1 / 6, "payload": "fixed:32", "payload_ceiling": 32,
        "period_mix": f"fixed:{period}", "rf": f"homogeneous:{snr}", "traffic": "periodic", "control_loss": loss,
        "profile": "ID_920_923" if duty else "US_FCC_15_249", "frame_format": "v9", "paced_duty": 1,
        "tx_watchdog_reserve": 1, "queue_depth": 8 * durable, "newest_first": durable, "count_refused": durable,
    }
    with tempfile.TemporaryDirectory(prefix="bench-model-") as temp:
        path = Path(temp, "scenario.txt")
        path.write_text("".join(f"{key}={value}\n" for key, value in options.items()), encoding="ascii")
        subprocess.run([str(engine), "--scenario", str(path), "--sf-policy", "OUTER_LOOP", "--access", "ADAPTIVE",
                        "--seed", str(seed), "--out", temp], check=True, capture_output=True, timeout=900)
        with Path(temp, "run.csv").open(encoding="ascii", newline="") as stream:
            row = next(csv.DictReader(stream))
    return float(row[AGE]), float(row["app_delivery_ratio"])


AGE = "aoi_norm_mean"


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("program", type=Path)
    parser.add_argument("engine", type=Path)
    parser.add_argument("--hours", type=int, default=3)
    parser.add_argument("--seeds", type=int, default=4)
    parser.add_argument("--jobs", type=int, default=3)
    parser.add_argument("--only", nargs="+", choices=SCENARIOS, default=list(SCENARIOS))
    args = parser.parse_args()
    seeds = range(1, args.seeds + 1)
    jobs = [(name, seed) for name in args.only for seed in seeds]
    with ThreadPoolExecutor(args.jobs) as pool:
        host = dict(zip(jobs, pool.map(lambda j: bench(args.program, SCENARIOS[j[0]], j[1], args.hours), jobs), strict=True))
        engine = dict(zip(jobs, pool.map(lambda j: model(args.engine, SCENARIOS[j[0]], j[1], args.hours), jobs), strict=True))
    print("scenario,host_sm_age,model_age,ratio,host_sm_delivery,model_delivery")
    for name in args.only:
        a, b = (statistics.fmean(rows[name, seed][0] for seed in seeds) for rows in (host, engine))
        c, d = (statistics.fmean(rows[name, seed][1] for seed in seeds) for rows in (host, engine))
        print(f"{name},{a:.4f},{b:.4f},{a / b:.3f},{c:.4f},{d:.4f}")


if __name__ == "__main__":
    main()
