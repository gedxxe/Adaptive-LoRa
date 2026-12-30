# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Run one scenario with the firmware on virtual boards and with the experiment engine.

The study uses the engine, which models the protocol. The virtual bench runs the complete firmware. Both have a
modeled channel, so agreement shows that the engine follows the firmware. It says nothing about radio.

    pio test -e native -f test_virtual_bench --without-testing
    python tools/compare_bench_model.py .pio/build/native/program .pio/engine/lora_experiment

Use --gap-table to compare the ten load and warm-up cases with simultaneous 95 % intervals.
Use --window START END to measure a single window in seconds since boot.
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
import csv
import math
import os
from pathlib import Path
import re
import statistics
import subprocess
import sys
import tempfile

if not __package__:
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from tools.experiments.stats import CONFIDENCE, t_quantile

# name: Clients, report period in s, Beacon loss, limit of 1 %, every record kept in flash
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
}
DEFAULT_SCENARIOS = tuple(SCENARIOS)
SCENARIOS.update({
    "128-60": (128, 60, 0.0, 1, 0),
    "96-60": (96, 60, 0.0, 1, 0),
    "64-60": (64, 60, 0.0, 1, 0),
    "128-90": (128, 90, 0.0, 1, 0),
    "128-120": (128, 120, 0.0, 1, 0),
    "128-60none": (128, 60, 0.0, 0, 0),
    "128-60q": (128, 60, 0.0, 1, 1),
    "64-60loss": (64, 60, 0.1, 1, 0),
})
GAP_CASES = (
    ("128-60", 0, 3600),
    ("128-60", 3600, 7200),
    ("128-60", 5400, 10800),  # The engine caps warm-up at half of the run.
    *((name, 0, 3600) for name in SCENARIOS if name not in DEFAULT_SCENARIOS and name != "128-60"),
)
ENGINE_SEED_OFFSET = 100_000


def bench(program, scenario, seed, start, end):
    clients, period, loss, duty, durable = scenario
    text = f"{clients},{clients},{end},{start},{period},{loss},{duty},{seed},{durable}"
    result = subprocess.run([str(program)], env=os.environ | {"ADAPTIVE_LORA_BENCH_SCENARIO": text},
                            capture_output=True, text=True, check=True, timeout=7200)
    row = dict(re.findall(r"(\w+)=([^,\s]+)", result.stdout))
    return float(row["age"]), float(row["delivery"])


def model(engine, scenario, seed, start, end):
    clients, period, loss, duty, durable = scenario
    options = {
        "clients": clients, "hours": end / 3600, "warmup_fraction": start / end,
        "payload": "fixed:32", "payload_ceiling": 32,
        "period_mix": f"fixed:{period}", "rf": "homogeneous:20", "traffic": "periodic", "control_loss": loss,
        "profile": "ID_920_923" if duty else "US_FCC_15_249", "frame_format": "v10", "rescue": 3, "paced_duty": 1,
        "tx_watchdog_reserve": 1, "queue_depth": 8 * durable, "newest_first": durable, "count_refused": durable,
        "hold_newest": durable, "drain": 1,
    }
    with tempfile.TemporaryDirectory(prefix="bench-model-") as temp:
        path = Path(temp, "scenario.txt")
        path.write_text("".join(f"{key}={value}\n" for key, value in options.items()), encoding="ascii")
        subprocess.run([str(engine), "--scenario", str(path), "--sf-policy", "OUTER_LOOP", "--access", "ADAPTIVE",
                        "--seed", str(seed), "--out", temp], check=True, capture_output=True, timeout=900)
        with Path(temp, "run.csv").open(encoding="ascii", newline="") as stream:
            row = next(csv.DictReader(stream))
        with Path(temp, "clients.csv").open(encoding="ascii", newline="") as stream:
            delivery = mean_client_delivery(csv.DictReader(stream))
    return float(row[AGE]), delivery


AGE = "aoi_norm_mean"


def mean_client_delivery(rows):
    """Match the bench's equal weighting of Clients."""
    return statistics.fmean(int(row["delivered_distinct"]) / int(row["generated"]) for row in rows)


def ratio_interval(host, engine, family_size):
    """Approximate simultaneous intervals for ratios of independent arithmetic means."""
    ratio = statistics.fmean(host) / statistics.fmean(engine)
    # Delta method for log(mean) within each arm, followed by a Welch t interval.
    a, b = (statistics.variance(values) / (len(values) * statistics.fmean(values) ** 2)
            for values in (host, engine))
    if a + b == 0:
        return ratio, ratio, ratio
    df = (a + b) ** 2 / (a ** 2 / (len(host) - 1) + b ** 2 / (len(engine) - 1))
    probability = 1 - (1 - CONFIDENCE) / (2 * family_size)
    width = t_quantile(probability, int(df)) * math.sqrt(a + b)
    return ratio, ratio * math.exp(-width), ratio * math.exp(width)


def compare(program, engine, name, start, end, host_count, engine_count, engine_first_seed, pool):
    host_seeds = range(1, host_count + 1)
    engine_seeds = range(engine_first_seed, engine_first_seed + engine_count)
    scenario = SCENARIOS[name]
    host = list(pool.map(lambda seed: bench(program, scenario, seed, start, end), host_seeds))
    model_rows = list(pool.map(lambda seed: model(engine, scenario, seed, start, end), engine_seeds))
    return tuple(zip(*host, strict=True)), tuple(zip(*model_rows, strict=True))


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("program", type=Path)
    parser.add_argument("engine", type=Path)
    parser.add_argument("--hours", type=int, default=3)
    parser.add_argument("--seeds", type=int, default=4)
    parser.add_argument("--engine-seeds", type=int, help="number of engine runs, defaulting to --seeds")
    parser.add_argument("--engine-first-seed", type=int,
                        help="first engine seed, defaulting to 100001 with intervals or 1 otherwise")
    parser.add_argument("--jobs", type=int, default=3)
    parser.add_argument("--only", nargs="+", choices=SCENARIOS)
    parser.add_argument("--window", nargs=2, type=int, metavar=("START", "END"), help="measurement window in seconds")
    parser.add_argument("--gap-table", action="store_true", help="run the ten gap cases and report intervals")
    parser.add_argument("--intervals", action="store_true", help="report simultaneous 95 %% age ratio intervals")
    parser.add_argument("--family-size", type=int, help="total number of comparisons when running the table in parts")
    args = parser.parse_args()
    engine_count = args.seeds if args.engine_seeds is None else args.engine_seeds
    intervals = args.intervals or args.gap_table
    engine_first_seed = args.engine_first_seed
    if engine_first_seed is None:
        engine_first_seed = ENGINE_SEED_OFFSET + 1 if intervals else 1
    if min(args.seeds, engine_count) < (2 if intervals else 1) or args.jobs < 1:
        parser.error("need positive job and seed counts, and at least two seeds per side for intervals")
    if engine_first_seed < 1:
        parser.error("--engine-first-seed must be positive")
    if args.gap_table:
        if args.window or args.only:
            parser.error("--gap-table supplies its own scenarios and windows")
        cases = GAP_CASES
    else:
        start, end = args.window or (args.hours * 600, args.hours * 3600)
        if not (3600 <= end <= 720 * 3600 and 0 <= 2 * start <= end):
            parser.error("end must be 1 to 720 h and start must be between zero and half the end")
        cases = [(name, start, end) for name in (args.only or DEFAULT_SCENARIOS)]
    family_size = len(cases) if args.family_size is None else args.family_size
    if family_size < len(cases):
        parser.error("--family-size must cover every selected case")
    writer = csv.writer(sys.stdout, lineterminator="\n")
    header = ["scenario", "host_sm_age", "model_age", "ratio", "host_sm_delivery", "model_delivery"]
    if intervals:
        header.extend(["start_s", "end_s", "host_seeds", "engine_seeds", "ratio_low", "ratio_high"])
    writer.writerow(header)
    with ThreadPoolExecutor(args.jobs) as pool:
        for name, start, end in cases:
            (host, host_delivery), (engine, engine_delivery) = compare(
                args.program, args.engine, name, start, end, args.seeds, engine_count, engine_first_seed, pool)
            a, b = statistics.fmean(host), statistics.fmean(engine)
            c, d = statistics.fmean(host_delivery), statistics.fmean(engine_delivery)
            row = [name, f"{a:.4f}", f"{b:.4f}", f"{a / b:.3f}", f"{c:.4f}", f"{d:.4f}"]
            if intervals:
                ratio, lower, upper = ratio_interval(host, engine, family_size)
                row[3] = f"{ratio:.5f}"
                row.extend([start, end, args.seeds, engine_count, f"{lower:.5f}", f"{upper:.5f}"])
            writer.writerow(row)
            sys.stdout.flush()


if __name__ == "__main__":
    main()
