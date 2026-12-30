# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Run the preregistered iteration 095 Plan 9 (MODEL). See STUDY_PLANS.md."""

import argparse
from concurrent.futures import FIRST_COMPLETED, ThreadPoolExecutor, wait
from contextlib import closing
import hashlib
import itertools
import json
import math
import os
from pathlib import Path
import random
import re
import signal
import sqlite3
import statistics
import subprocess
import tempfile
import threading
import time

from tools import v9_study, v10_joint_study as plan8, v10_study as plan7
from tools.experiments.stats import t_quantile
from tools.wire_v11_comparison import engine_csv


ROOT = Path(__file__).resolve().parents[1]
PREFLIGHT_ENGINE_COMMIT = "4cd018d"
FROZEN_ENGINE_COMMIT = None  # Set to the merged engine commit at the freeze after iteration 097.
ENGINE_DIR = Path("tools/experiments/engine")
ENGINE_INPUTS = ("src", "include", str(ENGINE_DIR))
ENGINE_LINK = (
    "src/app/adr_policy.cpp", "src/common/protocol/freshness_scheduler.cpp",
    "src/common/protocol/multiclient_protocol.cpp", "src/common/protocol/frame_codec.cpp",
    "src/common/radio/airtime_accountant.cpp",
)
GENERATOR_SEED = 934095001
PREFLIGHT_SEEDS = range(934095100, 934095104)
TUNING_SEEDS = range(934095200, 934095220)
EVALUATION_SEEDS = range(934095300, 934095324)


def default_queue_depth():
    config = (ROOT / "include/project_config.h").read_text(encoding="utf8")
    match = re.search(r"\bkPayloadQueueDepth\s*=\s*(\d+)\s*;", config)
    if not match or not 1 <= int(match[1]) <= 64:
        raise ValueError("Missing or unsupported default payload queue depth")
    return int(match[1])


def default_hold_newest(source=None):
    """1 if the sampler of the firmware holds the sample that its full queue refused, else 0."""
    if source is None:
        source = (ROOT / "src/app/firmware_runtime.cpp").read_text(encoding="utf8")
    match = re.search(r"^void FirmwareRuntime::offerSample\(.*?^}", source, re.MULTILINE | re.DOTALL)
    calls = set(re.findall(r"\b(?:hold|skip)Sample(?=\()", re.sub(r"//.*", "", match[0]))) if match else set()
    if not calls:
        raise ValueError("Cannot read what the firmware does with a refused sample")
    return int("holdSample" in calls)


def default_drain(rules=None, link=None):
    """1 if the slot planner of the firmware drains a queue (ERR-291), else 0. The engine has 0 unless a scenario asks for it."""
    if rules is None:
        rules = (ROOT / "src/common/protocol/span_schedule.h").read_text(encoding="utf8")
    if link is None:
        link = (ROOT / "src/app/multiclient_link.cpp").read_text(encoding="utf8")
    rules, link = (re.sub(r"//.*", "", source) for source in (rules, link))
    values = re.findall(r"\bbool drain\s*=\s*(true|false)\s*;", rules)
    # A planner without the rule does not name it. Anything else must be the one default that the Gateway takes.
    if len(values) != int(bool(re.search(r"\bdrain", rules))) or re.search(r"\bdrain\b", link):
        raise ValueError("Cannot read whether the firmware drains a queue")
    return int(values == ["true"])


DEPTHS = (0, default_queue_depth())
HOLD_NEWEST = default_hold_newest()
DRAIN = default_drain()
ARMS = ("v11", "v10", "dense")
GUARDS = (32, 200)
SHARES = (0, 25, 50, 75, 100)
STAGES = ((3, 12), (8, 4), (20, 1))
# Long holds with few syncs. Plan 8 has them only among its 24 extra settings, and 28 of its 40 winners came from there.
LONG_HOLDS = tuple(setting for setting in itertools.product((4, 8, 15), (0, 1, 2, 3), (0.25, 0.5), (0.5, 1), (3600, 7200), (30, 120))
                   if setting not in plan8.SETTINGS)
SEARCHES = ((plan8.SETTINGS, 32), (plan8.SETTINGS, 200), (LONG_HOLDS, 32))  # Each search is independent up to its winner.
METRICS = ("age", "worst10", "worst50", "best50", "delivery_share", "delivery_age_s", "over_two_periods")
PRIMARY = ("joint", DEPTHS[1], "dense", "age")
HOST_FIELDS = {"wall_s", "select_us_mean", "select_us_max"}
BUDGET_S = 4 * 3600
LOCK_WAIT_S = 600
TIMEOUT_S = 120
CALL_OVERHEAD_S = 0.05  # Files, lock and process start of one engine call, outside its own time.
STOP_REQUESTED = threading.Event()


def generate():
    rng = random.Random(GENERATOR_SEED)
    cells = {}
    for limits in ((8500, 4000, 5500, 7000, 9500), (10000, 11000, 14000, 20000, 30000)):
        for index, weak in enumerate(SHARES * 2):
            cell = f"N{len(cells) + 1:02d}"
            cells[cell] = {
                "clients": rng.choice((40, 64, 88, 104, 128)),
                "fast": rng.choice((50, 65, 75, 95, 110)),
                "slow": rng.choice((420, 570, 780, 990, 1170, 1350)),
                "fast_share": rng.randint(18, 82),
                "ppm": limits[index % len(limits)],
                "shift": rng.randint(1, 16) / 4,
                "walk": rng.randint(3, 17) / 10,
                "burst": rng.randint(1, 10) / 100,
                "drop": rng.randint(3, 21) / 100,
                "capture": rng.choice((0, 4, 6, 8)),
                "length_loss": index // len(SHARES),
                "weak": weak,
            }
    for anchor in ("N01", "N11"):
        for weak in SHARES[1:]:
            cells[f"{anchor}-W{weak}"] = cells[anchor] | {"weak": weak}
    return cells


CELLS = generate()
JOINT = tuple(cell for cell in CELLS if "-" not in cell)
SWEEPS = {anchor: (anchor, *(f"{anchor}-W{weak}" for weak in SHARES[1:])) for anchor in ("N01", "N11")}


def options_for(cell, depth, arm, setting=None):
    row = CELLS[cell]
    weak = row["weak"]
    options = v9_study.COMMON | {
        "clients": row["clients"], "period_mix": f"two_class:{row['fast']}:{row['slow']}:{row['fast_share'] / 100}",
        "profile": "MODEL_DUTY", "model_duty_ppm": row["ppm"],
        "rf": f"sf_mix:{(100 - weak) / 100:g}:0:0:{weak / 100:g}",
        "threshold_shift_db": row["shift"], "link_dynamics": f"random_walk:{row['walk']}",
        "interference_share": row["burst"], "interference_burst_s": 0.5,
        "interference_where": 0, "interference_capture_db": row["capture"],
        "control_loss": row["drop"], "length_loss": row["length_loss"],
        "clock_drift_ppm": 16, "queue_depth": depth, "count_refused": 1, "newest_first": int(depth > 0),
    }
    if depth and HOLD_NEWEST:  # The same for every arm. An engine without the option gets no unknown key.
        options["hold_newest"] = 1
    if arm == "dense":
        repeats, step, period_weight, slot_weight, hold, sync, guard = setting
        return options | plan7.ARMS["dense"][2] | {
            "fixed_repeats": repeats, "fixed_link_step": step, "fixed_weight": period_weight,
            "fixed_slot_weight": slot_weight, "fixed_hold_s": hold, "fixed_sync_s": sync,
            "fixed_guard_us": guard * hold, "fixed_launch": 1,
        }
    # Both arms have the planner of the firmware, at each depth. The calendar has none.
    planner = {"drain": 1} if DRAIN else {}
    return options | plan7.RULE | {"frame_format": "v10", "rescue": {"v10": 1, "v11": 3}[arm]} | planner


def check_design():
    seeds = [{GENERATOR_SEED}, set(PREFLIGHT_SEEDS), set(TUNING_SEEDS), set(EVALUATION_SEEDS)]
    old = set().union(plan8.PREFLIGHT_SEEDS, plan8.TUNING_SEEDS, plan8.EVALUATION_SEEDS, range(734109100, 734109404), range(890001, 897025))
    if sum(map(len, seeds)) != len(set().union(*seeds)) or set().union(*seeds) & old:
        raise ValueError("Overlapping seed blocks")
    signatures = [(row["clients"], row["fast"], row["slow"], row["fast_share"], row["ppm"]) for row in CELLS.values()]
    old_signatures = {(r["clients"], r["fast"], r["slow"], r["share"], r["ppm"]) for r in plan8.PROFILES.values()}
    if set(signatures) & old_signatures or len({tuple(row.values()) for row in CELLS.values()}) != 28:
        raise ValueError("Duplicate or previously used scenario")
    if len(plan8.SETTINGS) != 184 or len(set(plan8.SETTINGS)) != 184:
        raise ValueError("Calendar candidate set differs from Plan 8")
    if len(LONG_HOLDS) != 190 or not all(value in ladder for setting in LONG_HOLDS for value, ladder in
                                         zip(plan8.plan7_setting(setting), plan7.LADDERS["dense"], strict=True)):
        raise ValueError("Unexpected settings with long holds")


def preflight_jobs():
    for cell, seed in zip(("N06", "N08", "N16", "N19"), PREFLIGHT_SEEDS, strict=True):
        for depth in DEPTHS:
            for arm in ARMS[:2]:
                yield cell, depth, arm, seed, None
            for guard in GUARDS:
                yield cell, depth, "dense", seed, (*plan8.PREFLIGHT_SETTING, guard)


def run_counts():
    tuning = len(CELLS) * len(DEPTHS) * sum(len(settings) * 3 + 12 * 5 + 4 * 12 for settings, _ in SEARCHES)
    evaluation = len(CELLS) * len(DEPTHS) * len(ARMS) * len(EVALUATION_SEEDS)
    return len(list(preflight_jobs())), tuning, evaluation


def heavy(slot):
    return ["lockf", "-k", "-t", str(LOCK_WAIT_S), f"/tmp/heavy{slot}.lock"]


def stop_on_signal(signum, frame):
    STOP_REQUESTED.set()
    signal.default_int_handler(signum, frame)


def collect(process):
    deadline = time.monotonic() + LOCK_WAIT_S + TIMEOUT_S
    while True:
        try:
            return process.communicate(timeout=0.5)
        except subprocess.TimeoutExpired:
            if STOP_REQUESTED.is_set() or time.monotonic() >= deadline:
                # lockf starts a child. End the whole group before releasing the slot.
                try:
                    os.killpg(process.pid, signal.SIGKILL)
                except ProcessLookupError:
                    pass
                process.communicate()
                raise


def invoke(engine, options, arm, seed, slot):
    access, sf = plan7.ARMS["v10" if arm == "v11" else arm][:2]
    with tempfile.TemporaryDirectory(prefix="plan9-") as folder:
        folder = Path(folder)
        scenario = folder / "scenario.txt"
        scenario.write_text("".join(f"{key}={value}\n" for key, value in options.items()), encoding="ascii")
        # Time the engine inside the shared lock so other jobs do not inflate the projection.
        command = [*heavy(slot), "/usr/bin/time", "-p", engine, "--scenario", scenario, "--sf-policy", sf,
                   "--access", access, "--seed", str(seed), "--out", folder]
        with subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
                              start_new_session=True, env=os.environ | {"LC_ALL": "C"}) as process:
            stdout, timing = collect(process)
            if process.returncode:
                raise ValueError(f"Engine exited with code {process.returncode}")
        match = re.fullmatch(r"\s*real ([0-9.]+)\s+user [0-9.]+\s+sys [0-9.]+\s*", timing)
        if not match:
            raise ValueError("Invalid engine timing line")
        (run,), (power,), clients = (engine_csv(folder / f"{name}.csv") for name in ("run", "power", "power_clients"))
    if (run["evidence"], run["feasible"], run["seed"], run["access"], run["sf_policy"]) != ("MODEL", "1", str(seed), access, sf):
        raise ValueError("Wrong engine identity or infeasible scenario")
    if len(clients) != int(run["clients"]) or len(clients) != options["clients"]:
        raise ValueError("Incomplete client report")
    return ({key: value for key, value in run.items() if key not in HOST_FIELDS}, power, clients), stdout.splitlines(), float(match[1])


def metrics(reports, trace):
    run, power, clients = reports
    ranked = sorted(float(row["powered_age_s"]) / float(row["period_s"]) for row in clients)
    if any(not math.isfinite(age) or age < 0 for age in ranked):
        raise ValueError("Invalid Client age")
    half = len(ranked) // 2
    generated, delivered = int(run["generated"]), int(run["delivered_distinct"])
    if generated <= 0 or not 0 <= delivered <= generated or delivered != sum(int(row["delivered"]) for row in clients):
        raise ValueError("Invalid generated or accepted count")
    values = {
        "age": float(power["powered_age_norm"]), "worst10": statistics.fmean(ranked[-math.ceil(len(ranked) / 10):]),
        "worst50": statistics.fmean(ranked[-half:]), "best50": statistics.fmean(ranked[:half]),
        "delivery_share": delivered / generated, "over_two_periods": float(power["over_two_periods"]),
        "generated": generated, "delivered": delivered,
    }
    if trace is not None:
        ages = list(map(float, trace))
        if len(ages) != delivered or any(not math.isfinite(age) or age < 0 for age in ages):
            raise ValueError("Delivery observations differ from the accepted count")
        values["delivery_age_sum_s"] = math.fsum(ages)
        values["delivery_age_s"] = statistics.fmean(ages) if delivered else None
    if (values["age"] <= 0 or not math.isclose(values["age"], statistics.fmean(ranked), rel_tol=1e-7)
            or not 0 <= values["over_two_periods"] <= 1
            or any(v is not None and not math.isfinite(v) for v in values.values())):
        raise ValueError("Invalid metrics")
    return values


def simulate(engine, observer, job, slot):
    cell, depth, arm, seed, setting = job
    options = options_for(cell, depth, arm, setting)
    reports, extra, stock_s = invoke(engine, options, arm, seed, slot)
    if extra:
        raise ValueError("Unexpected stock engine trace")
    observer_s, trace = 0, None
    if seed in PREFLIGHT_SEEDS or seed in EVALUATION_SEEDS:
        observed, trace, observer_s = invoke(observer, options, arm, seed, slot)
        if reports != observed:
            raise ValueError("Observer changed model results")
    values = metrics(reports, trace)
    result = {"seconds": stock_s + observer_s, "stock_seconds": stock_s}
    if seed in TUNING_SEEDS:
        result["values"] = {"age": values["age"]}
    elif seed in EVALUATION_SEEDS:
        result |= {"values": values, "scenario_hash": reports[0]["scenario_hash"]}
    return result


def json_text(data):
    return json.dumps(data, indent=2, allow_nan=False) + "\n"


def publish(path, data, frozen=False):
    payload = json_text(data)
    if frozen and path.exists():
        if path.read_text(encoding="ascii") != payload:
            raise ValueError(f"{path.name} differs from the saved study")
        return
    new = path.with_suffix(".new")
    new.write_text(payload, encoding="ascii")
    new.replace(path)


def manifest():
    return {
        "evidence": "MODEL", "engine_base": FROZEN_ENGINE_COMMIT or PREFLIGHT_ENGINE_COMMIT, "generator_seed": GENERATOR_SEED,
        "preflight_seeds": list(PREFLIGHT_SEEDS), "tuning_seeds": list(TUNING_SEEDS),
        "evaluation_seeds": list(EVALUATION_SEEDS), "cells": CELLS, "joint": JOINT, "sweeps": SWEEPS,
        "depths": DEPTHS, "hold_newest": HOLD_NEWEST, "drain": DRAIN, "arms": ARMS, "primary": PRIMARY,
        "guards_us_per_s": GUARDS, "calendar_searches": SEARCHES, "stages": STAGES,
        "metrics": METRICS, "preflight_jobs": list(preflight_jobs()),
    }


def build(out):
    out.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=out, prefix="build-") as folder:
        scratch = Path(folder)
        source = ENGINE_DIR / "lora_experiment.cpp"
        (scratch / source.name).write_bytes((ROOT / source).read_bytes())
        header = (ROOT / ENGINE_DIR / "report.h").read_text(encoding="ascii")
        marker = "++node.distinct;"
        if header.count(marker) != 1:
            raise ValueError("Delivery trace insertion must match exactly once")
        (scratch / "report.h").write_text(
            header.replace(marker, marker + '\n                std::printf("%.17g\\n", at - taken);'), encoding="ascii")
        for name, unit in (("engine", source), ("observer", scratch / source.name)):
            subprocess.run([*heavy(1), "g++", "-std=c++17", "-O2", "-Iinclude", "-Isrc", f"-I{ENGINE_DIR}",
                            "-o", scratch / name, unit, *ENGINE_LINK], cwd=ROOT, check=True)
        for name in ("engine", "observer"):
            (scratch / name).replace(out / name)


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


class Study:
    def __init__(self, out, db, workers):
        self.out, self.db, self.workers = out, db, workers
        self.engine, self.observer = out / "build/engine", out / "build/observer"
        self.started = time.monotonic()

    def identify(self):
        self.db.execute("CREATE TABLE IF NOT EXISTS identity (id INTEGER PRIMARY KEY, value TEXT)")
        if not self.db.execute("SELECT 1 FROM identity WHERE id = 1").fetchone():
            build(self.engine.parent)
        elif not self.engine.is_file() or not self.observer.is_file():
            raise ValueError("Resume requires both original binaries")
        identity = {
            "commit": v9_study.git("rev-parse", "HEAD"), "engine_sha256": digest(self.engine),
            "observer_sha256": digest(self.observer), "manifest_sha256": digest(self.out / "manifest.json"),
        }
        self.db.execute("CREATE TABLE IF NOT EXISTS runs (job TEXT PRIMARY KEY, data TEXT NOT NULL)")
        self.db.execute("CREATE TABLE IF NOT EXISTS failures (job TEXT, error TEXT)")
        encoded = json.dumps(identity, sort_keys=True)
        self.db.execute("INSERT OR IGNORE INTO identity VALUES (1, ?)", (encoded,))
        self.db.commit()
        if self.db.execute("SELECT value FROM identity").fetchone()[0] != encoded:
            raise ValueError("Resume requires the original clean commit, manifest and binaries")
        return identity

    def run(self, jobs):
        """Persist each completed job and stop submitting on the first failure."""
        found = {}
        pending = []
        for job in jobs:
            key = json.dumps(job)
            cached = self.db.execute("SELECT data FROM runs WHERE job = ?", (key,)).fetchone()
            if cached:
                found[job] = json.loads(cached[0])
            else:
                pending.append(job)
        todo = iter(pending)
        with ThreadPoolExecutor(max_workers=self.workers) as pool:
            tasks = {pool.submit(simulate, self.engine, self.observer, job, slot): (job, slot)
                     for slot, job in enumerate(itertools.islice(todo, self.workers), 1)}
            while tasks:
                finished, _ = wait(tasks, return_when=FIRST_COMPLETED)
                for future in finished:
                    job, slot = tasks.pop(future)
                    key = json.dumps(job)
                    try:
                        record = future.result()
                    except (ValueError, RuntimeError, OSError, KeyError, ArithmeticError, subprocess.SubprocessError) as error:
                        # Error class and job identify the failed run without logging engine output.
                        self.db.execute("INSERT INTO failures VALUES (?, ?)", (key, type(error).__name__))
                        self.db.commit()
                        raise ValueError(f"{job}: {type(error).__name__}; study incomplete") from None
                    found[job] = record
                    self.db.execute("INSERT INTO runs VALUES (?, ?)", (key, json.dumps(record, allow_nan=False)))
                    self.db.commit()
                    if (next_job := next(todo, None)) is not None:
                        tasks[pool.submit(simulate, self.engine, self.observer, next_job, slot)] = (next_job, slot)
        return found

    def preflight(self):
        runs = self.run(list(preflight_jobs()))
        paired = {arm: max(row["seconds"] for job, row in runs.items() if job[2] == arm) for arm in ARMS}
        stock = max(row["stock_seconds"] for job, row in runs.items() if job[2] == "dense")
        n_pre, n_tune, n_eval = run_counts()
        engine_s = n_tune * stock + n_eval / len(ARMS) * sum(paired.values())
        need = 1.25 * (engine_s + (n_tune + 2 * n_eval) * CALL_OVERHEAD_S) / self.workers + 300
        print(f"Preflight: {n_pre} paired runs, {2 * n_pre} engine calls, {time.monotonic() - self.started:.2f} s wall",
              flush=True)
        print(f"Longest: {stock:.3f} s for a tuning run; paired "
              f"{', '.join(f'{arm} {value:.3f} s' for arm, value in paired.items())}; projected budget: {need / 60:.1f} min at {self.workers} workers", flush=True)
        return need

    def tune(self):
        winners, scores = {}, []
        for cell, depth in itertools.product(CELLS, DEPTHS):
            finalists = []
            for candidates, guard in SEARCHES:
                settings = [(*setting, guard) for setting in candidates]
                for n, keep in STAGES:
                    seeds = TUNING_SEEDS[:n]
                    runs = self.run((cell, depth, "dense", seed, setting)
                                    for setting, seed in itertools.product(settings, seeds))
                    ranked = sorted((statistics.fmean(math.log(runs[cell, depth, "dense", seed, setting]["values"]["age"])
                                                       for seed in seeds), setting) for setting in settings)
                    scores.extend((cell, depth, n, score, setting) for score, setting in ranked)
                    settings = [setting for _, setting in ranked[:keep]]
                finalists.append(ranked[0])
            winners[cell, depth] = min(finalists)[1]
        return winners, scores


def evaluation_jobs(winners):
    for cell, depth, arm, seed in itertools.product(CELLS, DEPTHS, ARMS, EVALUATION_SEEDS):
        yield cell, depth, arm, seed, winners[cell, depth] if arm == "dense" else None


def decision(high):
    if high < 1:
        return "better"
    return "level" if high <= 1.05 else "worse"


def over_scenarios(rows, depth, baseline):
    """The age ratio with the scenario as the unit: t interval, variance within the two Gateway strata pooled."""
    means = {cell: statistics.fmean(math.log(rows[cell, depth, "v11", seed]["age"] / rows[cell, depth, baseline, seed]["age"])
                                    for seed in EVALUATION_SEEDS) for cell in JOINT}
    strata = [[means[c] for c in JOINT if (CELLS[c]["ppm"] < 10000) == below] for below in (True, False)]
    df = len(JOINT) - len(strata)
    variance = sum((len(part) - 1) * statistics.variance(part) for part in strata) / df
    half = t_quantile(0.975, df) * math.sqrt(variance / len(JOINT))
    center = statistics.fmean(means.values())
    return {"depth": depth, "baseline": baseline, "estimate": math.exp(center),
            "interval": [math.exp(center - half), math.exp(center + half)], "verdict": decision(math.exp(center + half))}


def count_cells(estimates, depth, baseline):
    """How many joint cells v11 wins, loses or leaves open, by their adjusted age intervals."""
    found = {"depth": depth, "baseline": baseline, "v11_younger": [], "v11_older": [], "open": []}
    for entry in estimates:
        if (entry["depth"], entry["baseline"], entry["metric"]) == (depth, baseline, "age") and entry["subset"] in JOINT:
            low, high = entry["interval"]
            found["v11_younger" if high < 1 else "v11_older" if low > 1 else "open"].append(entry["subset"])
    return found


def summarize(records):
    """Pair arms within every seed. The seed is the unit for all intervals."""
    rows = {job[:4]: row["values"] for job, row in records.items()}
    if rows.keys() != set(itertools.product(CELLS, DEPTHS, ARMS, EVALUATION_SEEDS)) or len(rows) != len(records):
        raise ValueError("Evaluation requires exactly one row per cell, depth, arm and seed")
    subsets = {
        "joint": JOINT,
        "joint_below_1pct": tuple(c for c in JOINT if CELLS[c]["ppm"] < 10000),
        "joint_at_least_1pct": tuple(c for c in JOINT if CELLS[c]["ppm"] >= 10000),
        **{c: (c,) for c in CELLS},
    }
    comparisons = list(itertools.product(subsets, DEPTHS, ARMS[1:], METRICS))
    df = len(EVALUATION_SEEDS) - 1
    critical = t_quantile(0.975, df)
    adjusted = t_quantile(1 - 0.05 / (2 * (len(comparisons) - 1)), df)
    estimates = []
    for subset, depth, baseline, metric in comparisons:
        cells = subsets[subset]
        key = (subset, depth, baseline, metric)
        ratio = metric in METRICS[:4]
        percent = metric in ("delivery_share", "over_two_periods")
        scale = 100 if percent else 1
        series = {arm: [rows[cell, depth, arm, seed][metric] for seed in EVALUATION_SEEDS for cell in cells]
                  for arm in ("v11", baseline)}
        entry = {
            "subset": subset, "depth": depth, "baseline": baseline, "metric": metric,
            "effect": "ratio" if ratio else "percentage_points" if percent else "seconds",
            "family": "primary" if key == PRIMARY else "bonferroni",
            "undefined_runs": {arm: values.count(None) for arm, values in series.items()},
            "arm_means": {arm: (statistics.fmean(values) * scale if None not in values else None)
                          for arm, values in series.items()},
        }
        if any(entry["undefined_runs"].values()) or (ratio and any(min(values) <= 0 for values in series.values())):
            estimates.append(entry | {"estimate": None, "interval": None})
            continue
        v11, other = series.values()
        pairs = [math.log(a) - math.log(b) if ratio else (a - b) * scale for a, b in zip(v11, other, strict=True)]
        blocks = [statistics.fmean(pairs[i:i + len(cells)]) for i in range(0, len(pairs), len(cells))]
        center = statistics.fmean(blocks)
        half = (critical if key == PRIMARY else adjusted) * statistics.stdev(blocks) / math.sqrt(len(blocks))
        transform = math.exp if ratio else float
        interval = [transform(center - half), transform(center + half)]
        estimates.append(entry | {"estimate": transform(center), "interval": interval})
    headline = next(entry for entry in estimates if entry["family"] == "primary")
    pairs = list(itertools.product(DEPTHS, ARMS[1:]))
    scenarios = [over_scenarios(rows, *pair) for pair in pairs]
    return {"verdict": decision(headline["interval"][1]),
            "verdict_over_scenarios": next(row["verdict"] for row in scenarios if (row["depth"], row["baseline"]) == PRIMARY[1:3]),
            "effect": "v11 / baseline for ratios, v11 - baseline for differences",
            "over_scenarios": scenarios, "joint_cells": [count_cells(estimates, *pair) for pair in pairs],
            "secondary_family_size": len(comparisons) - 1,
            "comparisons": estimates}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("stage", choices=("dry-run", "preflight", "evaluation"))
    parser.add_argument("--out", type=Path)
    parser.add_argument("--workers", type=int, default=4, choices=range(1, 5))
    args = parser.parse_args()
    check_design()
    n_pre, n_tune, n_eval = run_counts()
    if args.stage == "dry-run":
        print(f"MODEL: {len(JOINT)} joint cells, {len(CELLS)} total, {len(DEPTHS)} depths, {len(EVALUATION_SEEDS)} evaluation seeds")
        print(f"Plan: {n_pre} preflight, {n_tune} tuning, {n_eval} evaluation runs; "
              f"{2 * (n_pre + n_eval) + n_tune} engine calls")
        print(f"Queue at depth {DEPTHS[1]}, all arms: hold_newest={HOLD_NEWEST}")
        print(f"Slot planner of v11 and v10, both depths: drain={DRAIN}")
        print(f"Manifest SHA-256: {hashlib.sha256(json.dumps(manifest(), sort_keys=True).encode('ascii')).hexdigest()}")
        return
    if not args.out:
        parser.error("--out is required after dry-run")
    if args.stage == "evaluation" and FROZEN_ENGINE_COMMIT is None:
        parser.error("evaluation requires the merged iteration 097 engine freeze")
    if v9_study.git("status", "--porcelain", "--untracked-files=no"):
        parser.error("preflight and evaluation require a clean commit")
    engine_commit = FROZEN_ENGINE_COMMIT or PREFLIGHT_ENGINE_COMMIT
    if v9_study.git("diff", "--name-only", engine_commit, "HEAD", "--", *ENGINE_INPUTS):
        parser.error(f"engine sources differ from {engine_commit}")
    import fcntl

    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    STOP_REQUESTED.clear()
    signal.signal(signal.SIGINT, stop_on_signal)
    signal.signal(signal.SIGTERM, stop_on_signal)
    try:
        with (out / "study.lock").open("w") as lock:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
            with closing(sqlite3.connect(out / "runs.sqlite")) as db:
                study = Study(out, db, args.workers)
                publish(out / "manifest.json", manifest(), frozen=True)
                identity = study.identify()
                if (out / "results.json").exists():
                    print("Study already complete.")
                    return
                need = study.preflight()
                if args.stage == "preflight":
                    return
                if need > BUDGET_S:
                    raise ValueError("Projection exceeds four hours. Study incomplete")
                winners, scores = study.tune()
                frozen = {"winners": [[*key, setting] for key, setting in winners.items()], "scores": scores}
                saved = out / "settings.json"
                publish(saved, frozen, frozen=True)
                records = study.run(evaluation_jobs(winners))
                publish(out / "results.json", {
                    "evidence": "MODEL", "on_air": "NOT MEASURED", "identity": identity,
                    "settings_sha256": digest(saved), "evaluation_runs": len(records),
                    "failed_attempts": db.execute("SELECT COUNT(*) FROM failures").fetchone()[0],
                    **summarize(records),
                })
    except KeyboardInterrupt:
        raise SystemExit("Stopped. Resume with the same command and folder.") from None
    except (BlockingIOError, ValueError) as error:
        raise SystemExit(str(error)) from None
    print(f"Complete: {len(records)} evaluation runs.")


if __name__ == "__main__":
    main()
