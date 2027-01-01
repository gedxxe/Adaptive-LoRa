# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Plan 8: the v10 schedule against the dense calendar in 40 joint scenarios.

Evidence class MODEL. Radio timing and range are NOT MEASURED. The plan is the
section "Iteration 094, plan 8" of experiments/configs/STUDY_PLANS.md. The arms
and the fixed inputs come from v10_study.py, the call of the engine from
v9_study.py.

    python -m tools.v10_joint_study .pio/engine/lora_experiment --out DIR --until evaluation

--until names the last stage: dry-run, preflight, tuning or evaluation. A stopped
run goes on with the same command, folder, commit and engine. No stage before
the evaluation prints an age.
"""

import argparse
from collections import deque
from concurrent.futures import ThreadPoolExecutor, as_completed
import csv
import hashlib
import io
import itertools
import json
import math
import os
from pathlib import Path
import queue
import random
import shutil
import signal
import statistics
import subprocess
import sys
import tempfile
import threading
import time
from types import SimpleNamespace

from tools import v9_study, v10_study as plan7
from tools.experiments.study_io import replace, stop_process_tree, study_lock
from tools.experiments.stats import t_quantile
from tools.v10_tables import bonferroni


ROOT = Path(__file__).resolve().parents[1]
ENGINE_COMMIT = "393e2d7"
ENGINE_SOURCES = ("src", "include", "tools/experiments/engine")

GENERATOR_SEED, BOOTSTRAP_SEED = 83124051, 83124052
PREFLIGHT_SEEDS = range(734108100, 734108104)
TUNING_SEEDS = range(734108200, 734108220)
EVALUATION_SEEDS = range(734108300, 734108324)
DRAWS = 20000

COLUMNS = ("profile", "clients", "fast", "slow", "share", "ppm", "shift", "walk", "burst", "drop", "capture")


def generate():
    """The 20 base profiles, five in each stratum, in the order of the plan."""
    r = random.Random(GENERATOR_SEED)
    rows = []
    for headline, capture in itertools.product((0, 1), (0, 1)):
        for _ in range(5):
            clients = r.choice((64, 128) if headline else (32, 48, 80, 96, 112, 128))
            fast = r.choice((45, 55, 70, 85, 105))
            slow = r.choice((360, 540, 720, 840, 1080, 1260))
            share = r.randint(15, 85)
            if headline:
                limits = (13000, 25000, 35000) if clients == 64 else (8500, 13000, 25000, 35000)
            else:
                limits = (3500, 6000) if clients == 128 else (3500, 6000, 8500, 13000, 25000, 35000)
            ppm = r.choice(limits)
            shift, walk, burst, drop = r.randint(1, 16), r.randint(2, 18), r.randint(1, 10), r.randint(2, 22)
            rows.append(dict(zip(COLUMNS, (f"P{len(rows) + 1:02}", clients, fast, slow, share, ppm, shift, walk, burst, drop,
                                           r.randint(4, 9) if capture else 0), strict=True)))
    return rows


PROFILES = {row["profile"]: row for row in generate()}
# Limits without and with a capture effect, then the headline load without and with it.
STRATA = tuple(tuple(PROFILES)[start:start + 5] for start in range(0, 20, 5))
HEADLINE = STRATA[2:]


def scenario(row, length):
    return v9_study.COMMON | {
        "clients": row["clients"], "period_mix": f"two_class:{row['fast']}:{row['slow']}:{row['share'] / 100}",
        "profile": "MODEL_DUTY", "model_duty_ppm": row["ppm"], "threshold_shift_db": row["shift"] / 4,
        "link_dynamics": f"random_walk:{row['walk'] / 10}", "interference_share": row["burst"] / 100, "interference_burst_s": 0.5,
        "interference_where": 0, "interference_capture_db": row["capture"], "control_loss": row["drop"] / 100, "length_loss": length}


CELLS = {f"{profile}-L{length}": scenario(row, length) for profile, row in PROFILES.items() for length in (0, 1)}
ARMS = ("v10", "dense")

# Repeats, SF step, weight of the period, weight of the slot length, hold (s), distance of the syncs (s).
GRID = tuple(itertools.product((2, 4), (0, 1, 2, 3), (0.5, 1), (0.5,), (60, 120, 240, 480, 960), (0, 60)))
EXTRA = 24
STAGES = (("screen", TUNING_SEEDS[:3], 12), ("narrow", TUNING_SEEDS[:8], 4), ("final", TUNING_SEEDS, 1))
PREFLIGHT_SETTING = (4, 2, 0.75, 0.5, 240, 60)
PREFLIGHT_PROFILES = ("P01", "P08", "P11", "P20")

LOCKS = ("/tmp/r094-A", "/tmp/r094-B")
JOBS_PER_LOCK = 2
BUDGET_S = 90 * 60
WRITE_S = 5 * 60
SAFETY = 1.25


def compact(value):
    return json.dumps(value, separators=(",", ":"), ensure_ascii=True)


def sha256(data):
    return hashlib.sha256(data if isinstance(data, bytes) else data.encode("ascii")).hexdigest()


def publish(path, text):
    """Writes a file as a whole or not at all."""
    fresh = path.with_name(path.name + ".new")
    fresh.write_text(text, encoding="ascii", newline="\n")
    replace(fresh, path)


def candidates():
    """The grid, then 24 other settings of the ladders of plan 7 in the order of their hash."""
    ladders = plan7.LADDERS["dense"]
    rest = set(itertools.product(*ladders[:2], *ladders[3:])) - set(GRID)
    return (*GRID, *sorted(rest, key=lambda setting: (sha256(compact(setting)), setting))[:EXTRA])


SETTINGS = candidates()


def plan7_setting(setting):
    """Plan 7 has the order of a queue in the third place. Here a Client keeps one value."""
    return (*setting[:2], 0, *setting[2:])


def options_for(cell, arm, setting=None):
    anchor = "64-1"  # An arm and its setting add the same options to every cell without a queue.
    options = plan7.options_for(anchor, arm, plan7_setting(setting) if setting else None)
    return CELLS[cell] | {key: value for key, value in options.items() if key not in plan7.CELLS[anchor]}


def normalized(options):
    """Options with the defaults of the engine and with numbers as numbers, to compare scenarios."""
    defaults = {"traffic": "periodic", "link_dynamics": "static", "blockage": "none", "loss": "independent", "count_refused": 0,
                "model_duty_ppm": 0, "control_loss": 0, "data_loss": 0, "fading_db": 1, "threshold_shift_db": 0, "length_loss": 0,
                "interference_share": 0, "interference_burst_s": 0.5, "interference_where": 0, "interference_capture_db": 0}

    def number(text):
        try:
            return float(text)
        except ValueError:
            return text
    options = defaults | options
    if not options["interference_share"]:
        options |= {key: 0 for key in options if key.startswith("interference_")}
    return tuple(sorted((key, tuple(map(number, str(value).split(":")))) for key, value in options.items()))


def check_manifest():
    """The assertions of the plan before an evaluation."""
    cells = {cell: normalized(options) for cell, options in CELLS.items()}
    blocks = [range(1, 101), range(9600, 9940), PREFLIGHT_SEEDS, TUNING_SEEDS, EVALUATION_SEEDS]
    checks = {
        "40 unique scenarios": len(cells) == len(set(cells.values())) == 40,
        "20 distinct profiles": len({tuple(row.values())[1:] for row in PROFILES.values()}) == 20,
        "both length settings of each profile": all([CELLS[f"{profile}-L{n}"].get("length_loss") for n in (0, 1)] == [0, 1] and
                                                    CELLS[f"{profile}-L0"] | {"length_loss": 1} == CELLS[f"{profile}-L1"]
                                                    for profile in PROFILES),
        "184 different settings": len(SETTINGS) == len(set(SETTINGS)) == 184 and all(
            plan7.valid("64-1", "dense", plan7_setting(setting)) for setting in SETTINGS),
        "disjoint seed blocks": sum(map(len, blocks)) == len(set().union(*blocks)),
        "no scenario of plan 7": not set(cells.values()) & {normalized(options) for options in plan7.CELLS.values()},
    }
    failed = [name for name, passed in checks.items() if not passed]
    if failed:
        raise ValueError(f"manifest: {', '.join(failed)}")


def design():
    arms = {arm: plan7.ARMS[arm] for arm in ARMS}
    return {"profiles": list(PROFILES.values()), "strata": STRATA, "cells": CELLS, "arms": arms, "settings": SETTINGS,
            "guard_us_per_s": plan7.GUARD_US_PER_S, "stages": [(name, list(seeds), keep) for name, seeds, keep in STAGES],
            "preflight": [PREFLIGHT_PROFILES, list(PREFLIGHT_SEEDS), PREFLIGHT_SETTING], "evaluation_seeds": list(EVALUATION_SEEDS),
            "generator_seed": GENERATOR_SEED, "bootstrap": [BOOTSTRAP_SEED, DRAWS], "budget_s": [BUDGET_S, WRITE_S, SAFETY]}


def preflight_jobs(profiles=PREFLIGHT_PROFILES):
    return [(f"{profile}-L{length}", arm, seed, PREFLIGHT_SETTING if arm == "dense" else None)
            for profile, seed in zip(PREFLIGHT_PROFILES, PREFLIGHT_SEEDS, strict=True) if profile in profiles
            for length in (0, 1) for arm in ARMS]


def evaluation_jobs(settings):
    return [(cell, arm, seed, settings[cell] if arm == "dense" else None)
            for arm in ARMS for cell in CELLS for seed in EVALUATION_SEEDS]


# The worker: one process under one lock.

def simulate(engine, job):
    """One run. What leaves this function depends on the seed: a preflight seed gives its time only."""
    cell, arm, seed, setting = job
    record = {"job": job}
    started = time.perf_counter()
    try:
        values = v9_study.run_engine(engine, f"{cell}/{arm}/{seed}/{compact(setting)}", plan7.ARMS[arm][:2],
                                     options_for(cell, arm, setting), seed, plan7.FIELDS)
    except (RuntimeError, ValueError, ArithmeticError, LookupError, OSError, subprocess.SubprocessError, StopIteration) as error:
        return record | {"error": f"{type(error).__name__}: {error}"}
    record["seconds"] = round(time.perf_counter() - started, 4)
    if seed in TUNING_SEEDS:
        record["values"] = {"age": values["age"]}
    elif seed in EVALUATION_SEEDS:
        record["values"] = values
    return record


def work(engine, path):
    jobs = [as_job(job) for job in json.loads(path.read_text(encoding="ascii"))]
    with ThreadPoolExecutor(JOBS_PER_LOCK) as pool:
        for future in as_completed([pool.submit(simulate, engine, job) for job in jobs]):
            print(compact(future.result()), flush=True)


def as_job(job):
    cell, arm, seed, setting = job
    return cell, arm, seed, None if setting is None else tuple(setting)


# The supervisor.

class Stopped(Exception):
    """The study cannot go on. `status` is what the state file says about it."""

    def __init__(self, status, reason):
        super().__init__(f"{status}: {reason}")
        self.status = status


def lock_command(lock):
    return ["lockf", "-k", lock]


def work_with_windows_lock(engine, jobs, path):
    while True:
        with study_lock(path) as acquired:
            if acquired:
                work(engine, jobs)
                return
        time.sleep(0.1)


class Supervisor:
    """Runs jobs in one worker for each lock, saves each row at once and counts the time of all sessions."""

    def __init__(self, out, engine, identity):
        self.out, self.engine, self.rows, self.workers = out, engine, {}, {}
        self.lines, self.started, self.saved = queue.Queue(), time.monotonic(), 0
        self.state_file, self.rows_file = out / "state.json", out / "rows.jsonl"
        self.state = json.loads(self.state_file.read_text(encoding="ascii")) if self.state_file.exists() else \
            {"identity": identity, "elapsed_s": 0, "sessions": 0, "status": "new"}
        if self.state["identity"] != identity:
            raise SystemExit(f"{out}: started with another plan, commit, engine or mode")
        self.before = self.state["elapsed_s"]
        if self.published() and self.state["status"] != "complete":
            self.save("complete")  # The last session ended between the output and this line of the state.
        if self.state["status"] in ("incomplete", "complete"):
            raise SystemExit(f"{out}: the study is {self.state['status']}")
        self.state["sessions"] += 1
        self.load()
        self.save("running")

    def load(self):
        if not self.rows_file.exists():
            return
        data = self.rows_file.read_bytes()
        whole = data[:data.rfind(b"\n") + 1]
        if whole != data:  # The last line of a session that was killed.
            with self.rows_file.open("r+b") as stream:
                stream.truncate(len(whole))
        for line in whole.splitlines():
            row = json.loads(line)
            self.rows[as_job(row["job"])] = row

    def published(self):
        return (self.out / "results").exists()

    def elapsed(self):
        return self.before + time.monotonic() - self.started

    def save(self, status, **more):
        self.state |= {"elapsed_s": round(self.elapsed(), 2), "status": status} | more
        publish(self.state_file, json.dumps(self.state, indent=1) + "\n")
        self.saved = time.monotonic()

    def tick(self):
        if self.elapsed() >= BUDGET_S:
            raise Stopped("incomplete", f"{BUDGET_S / 60:.0f} minutes are over")
        if time.monotonic() - self.saved > 2:
            self.save("running")

    def launch(self, lock, jobs):
        path = self.out / f"jobs-{Path(lock).name}.json"
        path.write_text(json.dumps(jobs), encoding="ascii")
        temporary = self.out / "tmp"
        temporary.mkdir(exist_ok=True)
        command = [sys.executable, "-m", "tools.v10_joint_study", str(self.engine), "--worker", str(path)]
        if os.name == "nt":
            slot = Path(tempfile.gettempdir()) / f"adaptive-lora-{Path(lock).name}.lock"
            command += ["--worker-lock", str(slot)]
        else:
            command = [*lock_command(lock), *command]
        with (self.out / "worker.log").open("ab") as log:
            process = subprocess.Popen(
                command,
                cwd=ROOT, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=log, text=True, start_new_session=True,
                env=os.environ | {"TMPDIR": str(temporary), "PYTHONDONTWRITEBYTECODE": "1"})
        self.workers[lock] = process, set(jobs)

        def read():
            with process.stdout:
                for line in process.stdout:
                    self.lines.put((lock, line))
            self.lines.put((lock, None))
        threading.Thread(target=read, daemon=True).start()

    def run(self, name, jobs, chunk):
        """Runs the jobs that have no row yet. The first fault stops the study."""
        todo = deque(job for job in dict.fromkeys(jobs) if job not in self.rows)
        print(f"{name}: {len(todo)} runs to do, {self.elapsed() / 60:.1f} min used", flush=True)
        with self.rows_file.open("a", encoding="ascii") as stream:
            while todo or self.workers:
                for lock in LOCKS:
                    if todo and lock not in self.workers:
                        self.launch(lock, [todo.popleft() for _ in range(min(chunk, len(todo)))])
                self.tick()
                try:
                    lock, line = self.lines.get(timeout=0.5)
                except queue.Empty:
                    continue
                process, open_jobs = self.workers[lock]
                if line is None:
                    code = process.wait()
                    if code or open_jobs:
                        raise Stopped("blocked", f"a worker ended with code {code} and {len(open_jobs)} open runs. See worker.log")
                    del self.workers[lock]
                    continue
                row = json.loads(line)
                job = as_job(row["job"])
                if "error" in row:
                    with (self.out / "errors.jsonl").open("a", encoding="ascii") as errors:
                        errors.write(line)
                    raise Stopped("blocked", row["error"])
                open_jobs.remove(job)
                self.rows[job] = row
                stream.write(line)
                stream.flush()

    def close(self):
        """Ends all workers with their engines."""
        for process, _ in self.workers.values():
            stop_process_tree(process)
            process.wait()
        self.workers.clear()
        for folder in ("tmp", "results.new"):
            shutil.rmtree(self.out / folder, ignore_errors=True)

    def value(self, cell, arm, seed, setting, field="age"):
        return self.rows[cell, arm, seed, setting]["values"][field]


def remaining_runs(rows):
    """Runs of the tuning and the evaluation without a row, for each arm."""
    tuned = sum(job[2] in TUNING_SEEDS for job in rows)
    evaluated = {arm: sum(job[1] == arm and job[2] in EVALUATION_SEEDS for job in rows) for arm in ARMS}
    seeds = [len(block) for _, block, _ in STAGES]
    sizes = (len(SETTINGS), *(keep for _, _, keep in STAGES))
    tuning = len(CELLS) * sum(size * (more - less) for size, more, less in zip(sizes, seeds, (0, *seeds)))
    pairs = len(CELLS) * len(EVALUATION_SEEDS)
    return {"v10": pairs - evaluated["v10"], "dense": pairs - evaluated["dense"] + tuning - tuned}


def predicted_s(rows):
    """Time of the remaining runs, from the longest run of each arm in the preflight."""
    longest = {arm: max(rows[job]["seconds"] for job in preflight_jobs() if job[1] == arm) for arm in ARMS}
    return sum(count * longest[arm] for arm, count in remaining_runs(rows).items()) / (len(LOCKS) * JOBS_PER_LOCK)


def check_budget(supervisor, status):
    predicted = predicted_s(supervisor.rows)
    needed, left = SAFETY * predicted + WRITE_S, BUDGET_S - supervisor.elapsed()
    print(f"Predicted {predicted / 60:.1f} min of runs. Needed {needed / 60:.1f} min, left {left / 60:.1f} min", flush=True)
    if needed > left:
        raise Stopped(status, "the budget is too small for the remaining runs")


def tune(supervisor):
    """The three stages, each for all scenarios. Returns the scores, the finalists and the winners."""
    scores = []
    search = plan7.Search(SimpleNamespace(map=map), supervisor.value, SimpleNamespace(writerows=scores.extend))
    kept, finalists = dict.fromkeys(CELLS, SETTINGS), {}
    for stage, seeds, keep in STAGES:
        supervisor.run(stage, [(cell, "dense", seed, setting) for cell in CELLS for setting in kept[cell] for seed in seeds], 200)
        finalists = kept
        kept = {cell: [setting for _, setting in search.score(cell, "dense", kept[cell], seeds, stage)[:keep]] for cell in CELLS}
    return scores, finalists, {cell: settings[0] for cell, settings in kept.items()}


def edges(table):
    """Settings at an end of the ladders of plan 7 that is no natural limit."""
    return [[cell, setting, place, value] for cell, settings in table.items() for setting in settings
            for _, _, place, value in plan7.edges({cell: {"dense": plan7_setting(setting)}})]


def write_csv(path, head, rows):
    stream = io.StringIO(newline="")
    writer = csv.writer(stream, lineterminator="\n")
    writer.writerow(head)
    writer.writerows(rows)
    publish(path, stream.getvalue())


def freeze(out, identity, scores, finalists, winners):
    """Saves the winners before the evaluation. A second call must give the same file."""
    write_csv(out / "tuning.csv", ("cell", "arm", "stage", "n_seeds", "setting", "age_geomean"), scores)
    text = json.dumps({"identity": identity, "seeds": list(TUNING_SEEDS), "settings": winners,
                       "edge_winners": edges({cell: [setting] for cell, setting in winners.items()}),
                       "edge_finalists": edges(finalists),
                       "finalists_outside_the_grid": [[cell, setting] for cell, settings in finalists.items() for setting in settings
                                                      if setting not in GRID]}, indent=1) + "\n"
    path = out / "settings.json"
    if path.exists() and path.read_text(encoding="ascii") != text:
        raise Stopped("blocked", "the frozen settings differ from the rows of the tuning")
    publish(path, text)
    return sha256(text)


# The analysis.

def percentile(ordered, p):
    """Linear interpolation at the index (B-1)*p."""
    at = (len(ordered) - 1) * p
    low = math.floor(at)
    high = min(low + 1, len(ordered) - 1)
    return ordered[low] + (at - low) * (ordered[high] - ordered[low])


def bootstrap(tables, draws=DRAWS):
    """Crossed bootstrap. tables: name -> (strata, {profile: value for each seed}). All names share the draws."""
    r = random.Random(BOOTSTRAP_SEED)
    found = {name: [] for name in tables}
    seeds = range(len(EVALUATION_SEEDS))
    for _ in range(draws):
        picks = {stratum: r.choices(stratum, k=len(stratum)) for stratum in STRATA}
        drawn = r.choices(seeds, k=len(seeds))
        for name, (strata, table) in tables.items():
            profiles = [profile for stratum in strata for profile in picks[stratum]]
            found[name].append(sum(sum(map(table[profile].__getitem__, drawn)) for profile in profiles) / (len(profiles) * len(drawn)))
    return found


def profile_interval(strata, table):
    """t interval with the profile as the unit: means within the strata and one pooled variance."""
    means = [[statistics.fmean(table[profile]) for profile in stratum] for stratum in strata]
    count, df = sum(map(len, means)), sum(len(group) - 1 for group in means)
    error = math.sqrt(sum((len(group) - 1) * statistics.variance(group) for group in means) / df / count)
    center, half = statistics.fmean(itertools.chain(*means)), t_quantile(0.975, df) * error
    return {"df": df, "low": math.exp(center - half), "high": math.exp(center + half)}


def verdict(low, high):
    if low > 1:
        return "reversal"
    if low > 0.97:
        return "contradicted"
    return "at least 3 % gain" if high <= 0.97 else "inconclusive at the 3 % margin"


def decide(first, second):
    """The verdict of two intervals of one ratio. If they disagree, the wider one on the log scale decides."""
    wider = max((first, second), key=lambda interval: math.log(interval["high"] / interval["low"]))
    verdicts = [verdict(interval["low"], interval["high"]) for interval in (first, second)]
    return verdicts[0] if verdicts[0] == verdicts[1] else verdict(wider["low"], wider["high"])


def analyse(rows, draws=DRAWS):
    """All estimates of the plan. rows: (cell, arm, seed) -> outcomes."""
    logs = {cell: [math.log(rows[cell, "v10", seed]["age"] / rows[cell, "dense", seed]["age"]) for seed in EVALUATION_SEEDS]
            for cell in CELLS}

    def both(values):
        return {profile: [statistics.fmean(pair) for pair in zip(values(f"{profile}-L0"), values(f"{profile}-L1"))] for profile in PROFILES}

    def tail(arm):
        return both(lambda cell: [100 * rows[cell, arm, seed]["older_than_2"] for seed in EVALUATION_SEEDS])
    tails = {arm: tail(arm) for arm in ARMS}
    tables = {
        "primary": (STRATA, both(logs.get)),
        "headline_L1": (HEADLINE, {profile: logs[f"{profile}-L1"] for profile in itertools.chain(*HEADLINE)}),
        "L1_over_L0": (STRATA, {profile: [on - off for off, on in zip(logs[f"{profile}-L0"], logs[f"{profile}-L1"])] for profile in PROFILES}),
        **{f"over_two_periods_percent_{arm}": (STRATA, table) for arm, table in tails.items()},
        "over_two_periods_points_v10_minus_dense": (STRATA, {
            profile: [a - b for a, b in zip(tails["v10"][profile], tails["dense"][profile])] for profile in PROFILES}),
    }
    estimates = {}
    for name, replicates in bootstrap(tables, draws).items():
        strata, table = tables[name]
        scale = float if name.startswith("over") else math.exp
        ordered = sorted(map(scale, replicates))
        center = statistics.fmean(statistics.fmean(table[profile]) for profile in itertools.chain(*strata))
        estimates[name] = {"estimate": scale(center), "bootstrap": {"low": percentile(ordered, 0.025), "high": percentile(ordered, 0.975)}}
    for name in ("primary", "headline_L1"):
        entry = estimates[name]
        entry["profile_t"] = profile_interval(*tables[name])
        entry["verdict"] = decide(entry["bootstrap"], entry["profile_t"])
        entry["verdict_is"] = "prespecified" if name == "headline_L1" else "descriptive"
    scenarios = []
    for cell, values in logs.items():
        ratio, low, high = bonferroni(values, len(CELLS))
        scenarios.append((cell, *(statistics.fmean(rows[cell, arm, seed]["age"] for seed in EVALUATION_SEEDS) for arm in ARMS),
                          ratio, low, high, "win" if high < 1 else "loss" if low > 1 else "open"))
    return {
        "estimates": estimates,
        "mean_age_periods": {arm: statistics.fmean(rows[cell, arm, seed]["age"] for cell in CELLS for seed in EVALUATION_SEEDS) for arm in ARMS},
        "strata_ratio_descriptive": {f"{stratum[0]}-{stratum[-1]}": math.exp(statistics.fmean(
            value for profile in stratum for value in tables["primary"][1][profile])) for stratum in STRATA},
        "count": {name: sum(row[-1] == name for row in scenarios) for name in ("win", "loss", "open")},
        "scenarios": scenarios,
    }


def write_results(supervisor, settings, settings_sha256):
    """Writes all files with ages or verdicts to a side folder. It gets its name `results` in one step, if there is time left."""
    rows = {(cell, arm, seed): supervisor.rows[cell, arm, seed, setting]["values"] for cell, arm, seed, setting in evaluation_jobs(settings)}
    fields = list(plan7.FIELDS)
    found = analyse(rows)
    side = supervisor.out / "results.new"
    shutil.rmtree(side, ignore_errors=True)
    side.mkdir()
    try:
        write_csv(side / "runs.csv", ("cell", "arm", "seed", *fields), ((*key, *(row[field] for field in fields)) for key, row in rows.items()))
        write_csv(side / "scenarios.csv", ("cell", "age_v10", "age_dense", "ratio", "low", "high", "result"), found.pop("scenarios"))
        publish(side / "results.json", json.dumps({
            "evidence": "MODEL", "completed": True, "identity": supervisor.state["identity"], "settings_sha256": settings_sha256,
            "runs": len(supervisor.rows), "run_seconds": sum(row["seconds"] for row in supervisor.rows.values()),
            "elapsed_s": round(supervisor.elapsed(), 1), "sessions": supervisor.state["sessions"], **found}, indent=1) + "\n")
        def check_time():
            if supervisor.elapsed() >= BUDGET_S:
                raise Stopped("incomplete", "the time ended before the output")

        replace(side, supervisor.out / "results", before_attempt=check_time)
    finally:
        shutil.rmtree(side, ignore_errors=True)


def execute(supervisor, until):
    jobs = preflight_jobs(PREFLIGHT_PROFILES[:2] if until == "dry-run" else PREFLIGHT_PROFILES)
    supervisor.run("preflight", jobs, 4)
    for job in jobs:
        print(f"{job[0]} {job[1]}: feasible, {supervisor.rows[job]['seconds']:.3f} s", flush=True)
    if until in ("dry-run", "preflight"):
        if until == "preflight":
            check_budget(supervisor, "refused")
        return "stopped"
    if any(job[2] in TUNING_SEEDS for job in supervisor.rows):
        check_budget(supervisor, "incomplete")
    else:
        check_budget(supervisor, "refused")
    scores, finalists, settings = tune(supervisor)
    settings_sha256 = freeze(supervisor.out, supervisor.state["identity"], scores, finalists, settings)
    supervisor.save("running", settings_sha256=settings_sha256)
    if until == "tuning":
        return "stopped"
    check_manifest()
    check_budget(supervisor, "incomplete")
    supervisor.run("evaluation", evaluation_jobs(settings), 16)
    write_results(supervisor, settings, settings_sha256)
    return "complete"


def identity_of(engine, dry_run):
    if not dry_run:
        if v9_study.git("status", "--porcelain", "--untracked-files=no"):
            raise SystemExit("the study needs a clean commit")
        if v9_study.git("diff", "--name-only", ENGINE_COMMIT, "HEAD", "--", *ENGINE_SOURCES):
            raise SystemExit(f"the engine sources differ from {ENGINE_COMMIT}")
    return {"mode": "dry-run" if dry_run else "study", "design_sha256": sha256(compact(design())), "generator_sha256": sha256(Path(__file__).read_bytes()),
            "engine_sha256": sha256(engine.read_bytes()), "git_commit": v9_study.git("rev-parse", "HEAD")}


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("engine", type=Path)
    parser.add_argument("--out", type=Path)
    parser.add_argument("--until", choices=("dry-run", "preflight", "tuning", "evaluation"))
    parser.add_argument("--worker", type=Path, help=argparse.SUPPRESS)
    parser.add_argument("--worker-lock", type=Path, help=argparse.SUPPRESS)
    args = parser.parse_args()
    engine = args.engine.resolve()
    if args.worker:
        if args.worker_lock:
            work_with_windows_lock(engine, args.worker, args.worker_lock)
        else:
            work(engine, args.worker)
        return
    if not args.out or not args.until:
        parser.error("--out and --until are required")
    check_manifest()
    out = args.out.resolve()
    identity = identity_of(engine, args.until == "dry-run")
    out.mkdir(parents=True, exist_ok=True)
    with study_lock(out / "supervisor.lock") as acquired:
        if not acquired:
            raise SystemExit(f"{out}: another supervisor runs") from None
        signal.signal(signal.SIGTERM, signal.default_int_handler)
        supervisor = Supervisor(out, engine, identity)
        (out / "manifest.json").write_text(json.dumps(design(), indent=1) + "\n", encoding="ascii")
        status = "stopped"
        try:
            status = execute(supervisor, args.until)
        except Stopped as reason:
            status = reason.status
            raise SystemExit(f"{reason}. No verdict") from None
        except KeyboardInterrupt:
            raise SystemExit("stopped. The same command goes on") from None
        finally:
            supervisor.close()
            supervisor.save("complete" if supervisor.published() else status)
    print(f"{status} after {args.until}, {supervisor.elapsed() / 60:.1f} min used")


if __name__ == "__main__":
    main()
