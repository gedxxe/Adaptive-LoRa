# SPDX-License-Identifier: GPL-3.0-only
"""Run study 6. See docs/research/plans/06-wire-v9.md."""

import argparse
from concurrent.futures import ThreadPoolExecutor
import csv
import gzip
import hashlib
import itertools
import json
import math
from pathlib import Path
import statistics
import subprocess
import tempfile
import time

from tools.experiments.stats import holm_bonferroni
from tools.v8_study import directional_p, ratio_interval, read_row


TUNE_SEEDS = range(1, 61)
EXPLORE_SEEDS = range(1, 21)
BENCHMARK_SEEDS = range(1, 3)
HELD_OUT_SEEDS = range(9600, 9640)
LIMITS = {"05": 5000, "07": 7000, "1": 10000, "2": 20000, "5": 50000,
          "10": 100000, "none": None}
HOURS = 8
ANCHORS = ("16-07", "16-2", "64-05", "64-1", "64-2", "128-07", "128-2", "128-none")
VARIANTS = {
    "log": {"period_mix": "log_uniform:60:2860"},
    "poisson": {"traffic": "poisson"},
    "weak": {"rf": "sf_mix:0.15:0.15:0.25:0.45"},
    "outage": {"machine_power": "8:0.5:2:2:60"},
    "queue8": {"queue_depth": 8, "count_refused": 1},
}
COMMON = {
    "hours": HOURS, "warmup_fraction": 0.25, "payload": "fixed:32", "payload_ceiling": 32,
    "period_mix": "two_class:60:900:0.2", "rf": "sf_mix:0.55:0.25:0.15:0.05",
    "traffic": "periodic", "machine_power": "1:0:2:2:0", "power_detail": 1,
    "paced_duty": 1, "tx_watchdog_reserve": 1, "queue_depth": 0,
}
CELLS = {}
for clients, (limit, ppm) in itertools.product((16, 64, 128), LIMITS.items()):
    profile = {"profile": "US_FCC_15_249"} if ppm is None else {
        "profile": "MODEL_DUTY", "model_duty_ppm": ppm,
    }
    CELLS[f"{clients}-{limit}"] = {**COMMON, "clients": clients, **profile}
for anchor, (name, changes) in itertools.product(ANCHORS, VARIANTS.items()):
    CELLS[f"{anchor}-{name}"] = CELLS[anchor] | changes

ARMS = {
    "v9": ("ADAPTIVE", "OUTER_LOOP", {"frame_format": "v9"}),
    "request": ("ADAPTIVE", "OUTER_LOOP", {"frame_format": "v9", "v9_order": "request"}),
    "no-open": ("ADAPTIVE", "OUTER_LOOP", {"frame_format": "v9", "v9_open": 0}),
    "fixed-span": ("ADAPTIVE", "OUTER_LOOP",
                   {"frame_format": "v9", "v9_frames_min": 16, "v9_frames_max": 16}),
    "v8": ("ADAPTIVE", "OUTER_LOOP", {"frame_format": "v8"}),
    "calendar": ("FIXED_TDMA", "FIXED_LINK", {"frame_format": "v8"}),
    "aloha": ("ALOHA", "FIXED_LINK", {"frame_format": "handshake"}),
    "slotted": ("ALOHA", "FIXED_LINK", {"frame_format": "handshake", "aloha_slotted": 1}),
}
BASELINES = ("calendar", "aloha", "slotted")
HYPOTHESES = {
    "6.1": (("64-05", "calendar", True), ("128-07", "calendar", True),
           ("64-2", "calendar", False), ("128-2", "calendar", False)),
    "6.2": (("64-05", "aloha", True), ("128-none", "aloha", False),
           ("128-none", "slotted", False)),
    "6.3": (("64-1", "v8", False), ("128-07", "no-open", False),
           ("16-2", "fixed-span", False)),
}
FIELDS = {
    "age": "powered_age_norm", "p95_client_age": "p95_age_norm",
    "delivery": "app_delivery_ratio", "gateway_tx_s_h": "gw_tx_s_per_h",
    "client_tx_s_h": "client_tx_s_per_h_mean",
}


def design_id():
    design = (CELLS, ARMS, HYPOTHESES, list(TUNE_SEEDS), list(HELD_OUT_SEEDS))
    return hashlib.sha256(json.dumps(design, sort_keys=True).encode("ascii")).hexdigest()


def options_for(cell, arm, setting=None, hours=None):
    options = CELLS[cell] | ARMS[arm][2]
    if options["frame_format"] == "v9" and options["queue_depth"]:
        options["newest_first"] = 1
    if setting is not None:
        if arm == "calendar":
            repeats, step, newest = setting
            options |= {"fixed_repeats": repeats, "fixed_link_step": step}
        else:
            sf, delay, sends, gap, newest = setting
            options |= {"aloha_sf": sf, "aloha_delay_max_s": delay, "aloha_sends": sends, "aloha_gap_s": gap}
        if newest:
            options["newest_first"] = 1
    if hours is not None:
        options["hours"] = hours
    return options


def seeds_for(mode, start=None, count=None):
    allowed = {"benchmark": BENCHMARK_SEEDS, "explore": EXPLORE_SEEDS, "confirm": HELD_OUT_SEEDS}[mode]
    if (start, count) == (None, None):
        return allowed
    if mode != "explore" or start is None or count is None or count < 2:
        raise ValueError("only exploration accepts a custom range of at least two seeds")
    requested = range(start, start + count)
    if requested[0] not in EXPLORE_SEEDS or requested[-1] not in EXPLORE_SEEDS:
        raise ValueError("exploration seeds must be in 1–20. Held-out seeds require --confirm")
    return requested


def simulate(engine, cell, arm, seed, setting=None, hours=None):
    access, sf, _ = ARMS[arm]
    options = options_for(cell, arm, setting, hours)
    with tempfile.TemporaryDirectory(prefix="v9-study-") as temp:
        path = Path(temp)
        scenario = path / "scenario.txt"
        scenario.write_text("".join(f"{key}={value}\n" for key, value in options.items()), encoding="ascii")
        command = [str(engine), "--scenario", str(scenario), "--sf-policy", sf,
                   "--access", access, "--seed", str(seed), "--out", temp]
        result = subprocess.run(command, capture_output=True, text=True, timeout=120)
        if result.returncode:
            raise RuntimeError(f"{cell}/{arm}/{seed}: {result.stderr.strip()}")
        row = read_row(path / "run.csv") | read_row(path / "power.csv")
        if row["evidence"] != "MODEL" or row["feasible"] != "1":
            raise RuntimeError(f"{cell}/{arm}/{seed}: invalid evidence or infeasible scenario")
        values = {name: float(row[key]) for name, key in FIELDS.items()}
        if values["age"] <= 0 or not all(map(math.isfinite, values.values())):
            raise RuntimeError(f"{cell}/{arm}/{seed}: invalid outcome")
        return values


def orders(cell):
    return range(2) if CELLS[cell]["queue_depth"] else (0,)


def screen_settings(cell, arm):
    if arm == "calendar":
        return list(itertools.product(range(3), range(3), orders(cell)))
    return list(itertools.product(range(7, 11), (0, 5, 15), (1, 3), (20,), orders(cell)))


def aloha_settings(cell, pairs):
    return [(sf, delay, sends, gap, order)
            for (sf, delay), sends, order in itertools.product(pairs, range(1, 5), orders(cell))
            for gap in ((20,) if sends == 1 else (5, 20, 60))]


def rank(pool, engine, cell, arm, candidates, seeds, hours, audit, stage):
    jobs = ((setting, seed) for setting in candidates for seed in seeds)
    logs = pool.map(lambda job: math.log(simulate(engine, cell, arm, job[1], job[0], hours)["age"]), jobs)
    scores = []
    for setting in candidates:
        score = statistics.fmean(next(logs) for _ in seeds)
        scores.append((score, setting))
        audit.writerow((cell, arm, stage, len(seeds), hours, json.dumps(setting), math.exp(score)))
    return [setting for _, setting in sorted(scores)]


def tune(pool, engine, audit):
    table = {}
    for cell in CELLS:
        table[cell] = {}
        for arm in BASELINES:
            screen = rank(pool, engine, cell, arm, screen_settings(cell, arm), range(1, 5), 2, audit, "screen")
            if arm == "calendar":
                candidates = screen[:4]
            else:
                pairs = list(dict.fromkeys(setting[:2] for setting in screen))[:2]
                candidates = aloha_settings(cell, pairs)
            narrowed = rank(pool, engine, cell, arm, candidates, range(1, 9), 3, audit, "narrow")
            selected = rank(pool, engine, cell, arm, narrowed[:2], TUNE_SEEDS, HOURS, audit, "final")
            table[cell][arm] = selected[0]
        print(f"Tuned {cell}", flush=True)
    return {"design_sha256": design_id(), "seed_range": [1, 60], "settings": table}


def load_settings(path):
    manifest = json.loads(path.read_text(encoding="ascii"))
    table = manifest["settings"]
    if manifest["design_sha256"] != design_id() or manifest["seed_range"] != [1, 60] or table.keys() != CELLS.keys():
        raise ValueError("settings must cover this study and use tuning seeds 1–60")
    for cell, settings in table.items():
        if set(settings) != set(BASELINES):
            raise ValueError(f"{cell}: expected settings for all three baselines")
        for arm, setting in settings.items():
            allowed = (screen_settings(cell, arm) if arm == "calendar"
                       else aloha_settings(cell, itertools.product(range(7, 11), (0, 5, 15))))
            if tuple(setting) not in allowed:
                raise ValueError(f"{cell}/{arm}: invalid baseline setting")
    return table


def compare(rows, seeds, cell, comparator):
    return [math.log(rows[cell, "v9", seed]["age"]) - math.log(rows[cell, comparator, seed]["age"])
            for seed in seeds]


def write_results(out, rows, seeds, mode):
    with gzip.open(out / "rows.csv.gz", "wt", encoding="ascii", newline="") as stream:
        writer = csv.writer(stream)
        writer.writerow(("cell", "arm", "seed", *FIELDS))
        writer.writerows((*job, *(row[key] for key in FIELDS)) for job, row in rows.items())
    secondary = tuple(FIELDS)[1:]
    with (out / "map.csv").open("w", encoding="ascii", newline="") as stream:
        writer = csv.writer(stream)
        writer.writerow(("cell", "arm", "age_geomean", *secondary, "v9_over_arm", "95_low", "95_high"))
        for cell, arm in itertools.product(CELLS, ARMS):
            sample = [rows[cell, arm, seed] for seed in seeds]
            interval = ratio_interval(compare(rows, seeds, cell, arm))
            writer.writerow((cell, arm, math.exp(statistics.fmean(math.log(v["age"]) for v in sample)),
                             *(statistics.fmean(v[key] for v in sample) for key in secondary), *interval))
    with (out / "hypotheses.csv").open("w", encoding="ascii", newline="") as stream:
        writer = csv.writer(stream)
        writer.writerow(("mode", "family", "cell", "v9_vs", "direction", "ratio", "95_low",
                         "95_high", "one_sided_p", "holm_p", "supported"))
        for family, tests in HYPOTHESES.items():
            contrasts = [compare(rows, seeds, cell, arm) for cell, arm, _ in tests]
            p = [directional_p(values, 1, greater) for values, (_, _, greater) in zip(contrasts, tests, strict=True)]
            for test, values, raw, adjusted in zip(tests, contrasts, p, holm_bonferroni(p), strict=True):
                cell, arm, greater = test
                writer.writerow((mode, family, cell, arm, "older" if greater else "younger",
                                 *ratio_interval(values), raw, adjusted, mode == "confirm" and adjusted < 0.05))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("engine", type=Path)
    parser.add_argument("--out", required=True, type=Path)
    parser.add_argument("--settings", type=Path, help="Frozen settings manifest for study runs")
    parser.add_argument("--jobs", type=int, choices=range(1, 5), default=4)
    parser.add_argument("--seed-start", type=int)
    parser.add_argument("--seed-count", type=int)
    modes = parser.add_mutually_exclusive_group(required=True)
    for flag in ("--tune", "--benchmark", "--explore", "--confirm"):
        modes.add_argument(flag, dest="mode", action="store_const", const=flag[2:])
    args = parser.parse_args()
    if args.mode == "tune":
        if (args.seed_start, args.seed_count) != (None, None):
            parser.error("tuning uses the fixed screening and tuning seeds in 1–60")
    else:
        try:
            seeds = seeds_for(args.mode, args.seed_start, args.seed_count)
            if not args.settings:
                raise ValueError("--settings is required for study runs")
            settings = load_settings(args.settings)
        except (OSError, ValueError, KeyError, TypeError) as error:
            parser.error(str(error))
    engine = args.engine.resolve()
    args.out.mkdir(parents=True, exist_ok=True)
    started = time.monotonic()
    with ThreadPoolExecutor(args.jobs) as pool:
        if args.mode == "tune":
            with (args.out / "tuning.csv").open("w", encoding="ascii", newline="") as stream:
                audit = csv.writer(stream)
                audit.writerow(("cell", "arm", "stage", "n_seeds", "hours", "setting", "age_geomean"))
                manifest = tune(pool, engine, audit)
            (args.out / "settings.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="ascii")
            return
        jobs = list(itertools.product(CELLS, ARMS, seeds))
        rows = dict(zip(jobs, pool.map(lambda job: simulate(
            engine, *job, settings[job[0]].get(job[1])), jobs), strict=True))
    elapsed = time.monotonic() - started
    write_results(args.out, rows, seeds, args.mode)
    metadata = {"evidence": "MODEL", "mode": args.mode, "design_sha256": design_id(),
                "engine_sha256": hashlib.sha256(engine.read_bytes()).hexdigest(),
                "settings_sha256": hashlib.sha256(args.settings.read_bytes()).hexdigest(),
                "git_commit": subprocess.check_output(["git", "rev-parse", "HEAD"],
                                                       cwd=Path(__file__).resolve().parents[1], text=True).strip(),
                "jobs": args.jobs, "seeds": list(seeds), "runs": len(jobs), "wall_s": elapsed}
    if args.mode == "benchmark":
        metadata["confirm_estimate_s"] = elapsed * len(HELD_OUT_SEEDS) / len(seeds)
    (args.out / "metadata.json").write_text(json.dumps(metadata, indent=2) + "\n", encoding="ascii")
    print(f"{args.mode}: {len(jobs)} MODEL runs in {elapsed:.2f} s")


if __name__ == "__main__":
    main()
