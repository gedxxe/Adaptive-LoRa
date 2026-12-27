# SPDX-License-Identifier: GPL-3.0-only
"""Build, run and resume one preregistered Adaptive-LoRa model experiment."""

import argparse
from collections import Counter
from concurrent.futures import ThreadPoolExecutor, as_completed
import csv
from dataclasses import asdict, dataclass
from datetime import datetime, timezone
import getpass
from hashlib import sha256
import io
import json
import math
import os
from pathlib import Path
import re
import socket
import statistics
import subprocess
import sys
import tempfile
from uuid import uuid4

from .config import (BASELINE_CLASSES, CLIENT_COLUMNS, CLIENT_METRICS, DUTY_METRICS, LIVE_METRICS, REQUEST_BOOST_METRICS,
                     RUN_COLUMNS, SILENCE_METRICS, RUN_METRICS, SEED_STREAMS, load_config)
from .stats import (atomic_text, mean_interval, paired_summary, publish_path, write_json,
                    write_statistics, write_tables)

ROOT = Path(__file__).resolve().parents[2]
FRAMEWORK_VERSION = "1"
METADATA = ("evidence", "purpose", "experiment", "scenario_id", "sweeps", "plot_group",
            "sf_policy", "access", "family", "metric", "direction", "primary")
AGGREGATE_FIELDS = (*METADATA, "seed_count", "available_count", "mean", "t_low", "t_high",
                    "client_count", "client_ecdf")
COMPARISON_FIELDS = (*METADATA, "reference_sf_policy", "reference_access", "comparison",
                     "seeds", "paired_seeds", "n")


@dataclass(frozen=True)
class Run:
    metrics: dict
    client_values: dict
    engine_scenario_hash: str
    engine_version: str


def _utc():
    return datetime.now(timezone.utc).isoformat(timespec="seconds")


def run_id(engine_hash, scenario_text, policy, seed):
    key = json.dumps([engine_hash, scenario_text, policy.sf_policy, policy.access, seed],
                     separators=(",", ":"))
    return sha256(key.encode()).hexdigest()


def _source_hash(root, sources):
    files = set()
    for source in sources:
        path = root / source
        if Path(source).is_absolute() or not path.resolve().is_relative_to(root):
            raise ValueError("engine.sources must stay within the repository")
        if path.is_file():
            files.add(path)
        elif path.is_dir():
            files.update(file for file in path.rglob("*")
                         if file.is_file() and file.suffix.lower() in {".c", ".cc", ".cpp", ".h", ".hpp", ".inc"})
        else:
            raise ValueError(f"engine source is missing: {source}")
    if not files:
        raise ValueError("no engine sources found")
    digest = sha256()
    for path in sorted(files):
        if not path.resolve().is_relative_to(root):
            raise ValueError("engine.sources resolved outside the repository")
        digest.update(path.relative_to(root).as_posix().encode())
        digest.update(b"\0")
        digest.update(sha256(path.read_bytes()).digest())
    return digest.hexdigest()


def _git_state(root):
    commit = subprocess.run(["git", "rev-parse", "HEAD"], cwd=root, capture_output=True, text=True)
    status = subprocess.run(["git", "status", "--porcelain", "--untracked-files=no"],
                            cwd=root, capture_output=True)
    untracked = subprocess.run(["git", "ls-files", "--others", "--exclude-standard", "-z"],
                               cwd=root, capture_output=True)
    return (commit.stdout.strip() if commit.returncode == 0 else None,
            bool(status.stdout) if status.returncode == 0 else None,
            untracked.stdout.count(b"\0") if untracked.returncode == 0 else None)


def _run_command(command, root, description):
    result = subprocess.run(command, cwd=root, capture_output=True, text=True, encoding="utf-8", errors="replace")
    if result.returncode:
        detail = result.stderr.strip() or result.stdout.strip()
        raise RuntimeError(f"{description} exited {result.returncode}: {detail}")
    return result.stdout


def _engine_commands(config, config_path, directory, root):
    substitutions = {"{out}": str(directory), "{exe}": ".exe" if os.name == "nt" else "",
                     "{python}": sys.executable, "{config_dir}": str(config_path.parent),
                     "{cxx}": os.environ.get("CXX", "g++")}

    def expand(token):
        for placeholder, value in substitutions.items():
            token = token.replace(placeholder, value)
        return token

    path = root / expand(config.engine.path)
    substitutions["{engine}"] = str(path)
    build = [expand(token) for token in config.engine.build_command]
    compiler = [expand(token) for token in config.engine.compiler_version_command]
    command = [sys.executable, str(path)] if path.suffix == ".py" else [str(path)]
    return path, command, build, compiler


def _compiler_info(command, root):
    output = _run_command(command, root, "compiler version command")
    version = next((line.strip() for line in output.splitlines() if line.strip()), "")
    if not version:
        raise ValueError("compiler version command returned no version")
    for literal in (str(Path.home()), str(root), getpass.getuser(), socket.gethostname()):
        if literal:
            version = re.sub(re.escape(literal), "<redacted>", version, flags=re.IGNORECASE)
    version = re.sub(r'(?<!\S)(?:[A-Za-z]:[\\/]|\\\\|/)\S+', "<path>", version)
    # The compiler is identified by its version line; how its path was
    # spelled (absolute, PATH lookup, with or without .exe) does not matter.
    name = Path(command[0]).name
    if name.lower().endswith(".exe"):
        name = name[:-4]
    return name, version


def _policy_classes(command, root, policies):
    output = _run_command([*command, "--list"], root, "engine --list")
    classes = {}
    for line in output.splitlines():
        name, separator, kind = line.strip().partition(",")
        name, kind = name.strip(), kind.strip()
        if (not separator or not name.startswith(("sf:", "access:")) or name in classes
                or kind not in BASELINE_CLASSES):
            raise ValueError(f"invalid engine --list entry {line!r}")
        classes[name] = kind
    return [asdict(policy) | {"sf_class": classes[f"sf:{policy.sf_policy}"],
                              "access_class": classes[f"access:{policy.access}"]}
            for policy in policies]


def _read_csv(path, columns, count):
    contents = path.read_bytes()
    reader = csv.DictReader(io.StringIO(contents.decode("utf-8"), newline=""), strict=True)
    if reader.fieldnames != list(columns):
        raise ValueError(f"unexpected {path.name} columns")
    rows = list(reader)
    if len(rows) != count or any(None in row or None in row.values() for row in rows):
        raise ValueError(f"incomplete {path.name}; expected {count} complete data rows")
    return rows, sha256(contents).hexdigest()


def _numeric(value):
    if value == "":
        return None
    number = float(value)
    if not math.isfinite(number):
        raise ValueError("engine returned a non-finite metric")
    return number


def _read_run(directory, identifier, scenario, policy, seed, evidence, *, cached):
    if cached:
        marker = json.loads((directory / "identity.json").read_text(encoding="utf-8"))
    runs, run_hash = _read_csv(directory / "run.csv", RUN_COLUMNS, 1)
    clients, client_hash = _read_csv(directory / "clients.csv", CLIENT_COLUMNS, scenario.clients)
    record = runs[0]
    tags = str(seed), policy.sf_policy, policy.access
    for row in [record, *clients]:
        if tuple(row[key] for key in ("seed", "sf_policy", "access")) != tags:
            raise ValueError("run or Client identity differs from the request")
    client_ids = {row["client"] for row in clients}
    if (record["evidence"] != evidence or int(record["clients"]) != scenario.clients
            or not math.isclose(float(record["hours"]), scenario.hours, rel_tol=1e-6)
            or len(client_ids) != scenario.clients or "" in client_ids
            or not record["engine_version"] or not record["scenario_hash"]):
        raise ValueError("engine output does not match the scenario or evidence label")
    identity = {"run_id": identifier, "run_csv_sha256": run_hash, "clients_csv_sha256": client_hash}
    if scenario.trace:
        trace = (directory / "frames.csv").read_bytes()
        if not trace:
            raise ValueError("frames.csv is empty for a traced run")
        identity["frames_csv_sha256"] = sha256(trace).hexdigest()
    if scenario.request_boost_metrics:
        boost, boost_hash = _read_csv(directory / "request_boost.csv", ("evidence", *REQUEST_BOOST_METRICS), 1)
        if boost[0]["evidence"] != evidence:
            raise ValueError("Request boost evidence label differs from the run")
        record.update(boost[0])
        identity["request_boost_csv_sha256"] = boost_hash
    if scenario.duty_metrics:
        duty, duty_hash = _read_csv(directory / "duty.csv", ("evidence", *DUTY_METRICS), 1)
        if duty[0]["evidence"] != evidence:
            raise ValueError("Duty evidence label differs from the run")
        record.update(duty[0])
        identity["duty_csv_sha256"] = duty_hash
    if scenario.live_metrics:
        live, live_hash = _read_csv(directory / "live.csv", ("evidence", *LIVE_METRICS), 1)
        if live[0]["evidence"] != evidence:
            raise ValueError("Live Client evidence label differs from the run")
        record.update(live[0])
        identity["live_csv_sha256"] = live_hash
    if scenario.silence_metrics:
        silence, silence_hash = _read_csv(directory / "silence.csv", ("evidence", *SILENCE_METRICS), 1)
        if silence[0]["evidence"] != evidence:
            raise ValueError("Silence evidence label differs from the run")
        record.update(silence[0])
        identity["silence_csv_sha256"] = silence_hash
    if cached and marker != identity:
        raise ValueError("cached run identity or content hash differs")
    values = {key: tuple(number for row in clients if (number := _numeric(row[key])) is not None)
              for key in CLIENT_METRICS}
    data = Run({key: _numeric(record.get(key, "")) for key in RUN_METRICS},
               values, record["scenario_hash"], record["engine_version"])
    return data, identity


def _execute_run(root, command, directory, scenario_file, scenario, policy, seed, engine_hash, evidence):
    identifier = run_id(engine_hash, scenario.text, policy, seed)
    destination = directory / identifier
    if destination.exists():
        try:
            return _read_run(destination, identifier, scenario, policy, seed, evidence, cached=True)[0]
        except (OSError, ValueError, csv.Error):
            # Preserve the prior directory for diagnosis after a replacement succeeds.
            pass

    with tempfile.TemporaryDirectory(prefix=".staging-", dir=directory) as staging:
        output = Path(staging) / "result"
        output.mkdir()
        request = [*command, "--scenario", str(scenario_file), "--sf-policy", policy.sf_policy,
                   "--access", policy.access, "--seed", str(seed), "--out", str(output)]
        context = f"scenario {scenario.id[:12]}, {policy.sf_policy}/{policy.access}, seed {seed}"
        _run_command(request, root, f"engine run {context}")
        try:
            data, identity = _read_run(output, identifier, scenario, policy, seed, evidence, cached=False)
        except (OSError, ValueError, csv.Error) as error:
            raise ValueError(f"invalid output for {context}: {error}") from error
        write_json(output / "identity.json", identity)
        if destination.exists():
            quarantine = directory.parent / "incomplete_runs"
            quarantine.mkdir(exist_ok=True)
            publish_path(destination.rename, quarantine / f"{identifier[:12]}-{uuid4().hex}")
        publish_path(output.rename, destination)
    return data


def _precision_reached(results, config, seeds):
    metric = config.primary_metric
    reference = [results[config.reference_policy][seed].metrics[metric] for seed in seeds]
    if any(value is None for value in reference):
        return False
    threshold = config.precision.relative_half_width * abs(statistics.fmean(reference))
    for policy in config.policies:
        if policy == config.reference_policy:
            continue
        candidate = [results[policy][seed].metrics[metric] for seed in seeds]
        if any(value is None for value in candidate):
            return False
        differences = [left - right for left, right in zip(candidate, reference)]
        if mean_interval(differences)[1] > threshold:
            return False
    return True


def _run_batch(pool, submit, results, policies, seeds):
    futures = {pool.submit(submit, policy, seed): (policy, seed) for policy in policies for seed in seeds}
    try:
        for future in as_completed(futures):
            policy, seed = futures[future]
            results[policy][seed] = future.result()
    except BaseException:
        for future in futures:
            future.cancel()
        raise


def _metadata(config, scenario, policy, family, metric, direction):
    return {
        "evidence": config.evidence, "purpose": config.purpose, "experiment": config.name,
        "scenario_id": scenario.id, "sweeps": scenario.sweeps,
        "plot_group": getattr(policy, config.match_reference_by) if config.match_reference_by else "",
        **asdict(policy), "family": family, "metric": metric, "direction": direction,
        "primary": int(metric == config.primary_metric),
    }


def _aggregate(config, scenario, results, seeds):
    metrics = [(family, metric.name, metric.direction)
               for family, entries in config.metric_families.items() for metric in entries]
    declared = {metric for _, metric, _ in metrics}
    metrics.extend(("client_distribution", metric, direction)
                   for metric, direction in zip(CLIENT_METRICS, ("lower", "higher"))
                   if metric not in declared)
    for policy in config.policies:
        runs = [results[policy][seed] for seed in seeds]
        for family, metric, direction in metrics:
            values = [run.metrics[metric] for run in runs if run.metrics[metric] is not None]
            mean, width = mean_interval(values)
            distribution = Counter(value for run in runs for value in run.client_values.get(metric, ()))
            yield _metadata(config, scenario, policy, family, metric, direction) | {
                "seed_count": len(seeds), "available_count": len(values), "mean": mean,
                "t_low": None if width is None else mean - width,
                "t_high": None if width is None else mean + width,
                "client_count": sum(distribution.values()),
                "client_ecdf": [list(pair) for pair in sorted(distribution.items())] if distribution else None,
            }


def _refused(runs):
    """True when the firmware would refuse the network of any of these runs (feasible=0)."""
    return any(run.metrics.get("feasible") == 0 for run in runs)


def _comparisons(config, scenario, results, seeds):
    for comparison in config.comparisons:
        candidate = results[comparison.policy]
        reference = results[comparison.reference]
        # A network the firmware refuses at start is not compared (engine README, feasible).
        if _refused(candidate[seed] for seed in seeds) or _refused(reference[seed] for seed in seeds):
            continue
        for family, metrics in config.metric_families.items():
            for metric in metrics:
                pairs = [(seed, candidate[seed].metrics[metric.name], reference[seed].metrics[metric.name])
                         for seed in seeds]
                complete = [(seed, left, right) for seed, left, right in pairs
                            if left is not None and right is not None]
                context = _metadata(config, scenario, comparison.policy, family, metric.name, metric.direction)
                context.update(reference_sf_policy=comparison.reference.sf_policy,
                               reference_access=comparison.reference.access, comparison=comparison.scope,
                               seeds=seeds, paired_seeds=[seed for seed, _, _ in complete], n=len(complete))
                yield context | paired_summary([left for _, left, _ in complete], [right for _, _, right in complete],
                                               metric.direction, config.bootstrap_resamples, config.bootstrap_seed)


def print_plan(config):
    count = len(config.scenarios) * len(config.policies)
    initial, final = config.precision.start, config.precision.maximum
    print(f"{config.evidence} {config.purpose} {config.name}")
    print(f"  scenarios={len(config.scenarios)} x policies={len(config.policies)} x initial_seeds={initial}"
          f" = {count * initial} runs, maximum={count * final} runs")
    print(f"  seeds={config.seed_start}..{config.seed_start + final - 1}"
          f" primary={config.primary_metric} reference={config.reference_policy.sf_policy}/"
          f"{config.reference_policy.access}")
    print("  policies: " + ", ".join(f"{p.sf_policy}/{p.access}" for p in config.policies))
    for index, scenario in enumerate(config.scenarios, 1):
        inputs = " ".join(scenario.text.splitlines())
        memberships = ", ".join(f"{factor}/{level['level']}" for factor, level in scenario.sweeps.items())
        print(f"  scenario {index:2d} {scenario.id[:12]} {inputs}"
              f"{f' [{memberships}]' if memberships else ''}")


def run_experiment(config_path, directory, jobs, *, dry_run=False, root=ROOT):
    config_path = Path(config_path).resolve()
    config = load_config(config_path)
    if jobs < 1:
        raise ValueError("--jobs must be at least 1")
    if dry_run:
        print_plan(config)
        return None

    root, directory = Path(root).resolve(), Path(directory).resolve()
    start = _utc()
    git_commit, git_dirty, git_untracked_count = _git_state(root)
    engine_hash = _source_hash(root, config.engine.sources)
    path, command, build, version = _engine_commands(config, config_path, directory, root)
    compiler, compiler_version = _compiler_info(version, root)
    recipe = [config.engine.path, config.engine.build_command, config.engine.compiler_version_command,
              compiler, compiler_version]
    recipe_hash = sha256(json.dumps(recipe).encode()).hexdigest()
    manifest_path = directory / "manifest.json"
    previous = {}
    if manifest_path.exists():
        previous = json.loads(manifest_path.read_text(encoding="utf-8"))
        if previous.get("experiment") != config.name or previous.get("purpose") != config.purpose:
            raise ValueError("--out already belongs to another experiment or purpose")
        if previous.get("config_hash") != config.file_hash:
            # A preregistered plan is immutable per output directory: a changed
            # primary metric, reference, factor or rule must not reuse its runs.
            raise ValueError("--out holds results of another version of this plan; a changed plan needs a new --out")
        if previous.get("engine_build_hash") != recipe_hash:
            raise ValueError("--out was built with a different engine build recipe or compiler")
    runs_dir, scenarios_dir = directory / "runs", directory / "scenarios"
    for folder in (path.parent, runs_dir, scenarios_dir):
        folder.mkdir(parents=True, exist_ok=True)
    binary_hash = sha256(path.read_bytes()).hexdigest() if path.is_file() else None
    if not (binary_hash and previous.get("engine_binary_hash") == binary_hash
            and previous.get("engine_source_hash") == engine_hash):
        _run_command(build, root, "engine build")
        if not path.is_file():
            raise ValueError("engine build did not produce the configured executable")
        binary_hash = sha256(path.read_bytes()).hexdigest()
    try:
        policies = _policy_classes(command, root, config.policies)
    except KeyError as error:
        raise ValueError(f"configured policy missing from engine --list: {error}") from error
    if _source_hash(root, config.engine.sources) != engine_hash:
        raise ValueError("engine sources changed during the build")

    manifest = {
        "framework_version": FRAMEWORK_VERSION, "git_commit": git_commit, "git_dirty": git_dirty,
        "git_untracked_count": git_untracked_count,
        "compiler": compiler, "compiler_version": compiler_version, "engine_source_hash": engine_hash,
        "engine_build_hash": recipe_hash, "engine_binary_hash": binary_hash,
        "config_hash": config.file_hash, "experiment": config.name,
        "purpose": config.purpose, "evidence": config.evidence, "policies": policies,
        "reference_policy": asdict(config.reference_policy), "primary_metric": config.primary_metric,
        "precision": asdict(config.precision), "bootstrap": {"resamples": config.bootstrap_resamples,
                                                            "seed": config.bootstrap_seed},
        "seeds_by_purpose": {purpose: [] for purpose in SEED_STREAMS},
        "start_utc": start, "end_utc": None, "run_count": 0, "status": "running", "scenarios": [],
    }
    for scenario in config.scenarios:
        filename = f"{scenario.id}.txt"
        with atomic_text(scenarios_dir / filename) as stream:
            stream.write(scenario.text)
        manifest["scenarios"].append({"id": scenario.id, "file": f"scenarios/{filename}",
                                      "sweeps": scenario.sweeps, "seeds": [], "stop": None, "run_count": 0})
    write_json(manifest_path, manifest, pretty=True)

    aggregates, comparisons = [], []
    used_seeds = set()
    with ThreadPoolExecutor(max_workers=jobs) as pool:
        for scenario, entry in zip(config.scenarios, manifest["scenarios"]):
            scenario_file = directory / entry["file"]
            results = {policy: {} for policy in config.policies}
            seeds = []
            count = config.precision.start

            def submit(policy, seed):
                return _execute_run(root, command, runs_dir, scenario_file, scenario, policy, seed,
                                    engine_hash, config.evidence)

            while True:
                batch = range(config.seed_start + len(seeds), config.seed_start + count)
                _run_batch(pool, submit, results, config.policies, batch)
                seeds.extend(batch)
                used_seeds.update(batch)
                reached = _precision_reached(results, config, seeds)
                stop = "target" if reached else "maximum" if count == config.precision.maximum else None
                added = len(batch) * len(config.policies)
                entry.update(seeds=seeds, stop=stop, run_count=entry["run_count"] + added)
                manifest["run_count"] += added
                manifest["seeds_by_purpose"][config.purpose] = sorted(used_seeds)
                write_json(manifest_path, manifest, pretty=True)
                if stop:
                    break
                count = min(count + config.precision.batch, config.precision.maximum)

            if len({run.engine_scenario_hash for rows in results.values() for run in rows.values()}) != 1:
                raise ValueError(f"engine scenario hash differs across replications of {scenario.id}")
            versions = {run.engine_version for rows in results.values() for run in rows.values()}
            if len(versions) != 1 or ("engine_version" in manifest and manifest["engine_version"] not in versions):
                raise ValueError("engine version differs across runs")
            manifest["engine_version"] = versions.pop()
            aggregates.extend(_aggregate(config, scenario, results, seeds))
            comparisons.extend(_comparisons(config, scenario, results, seeds))

    write_tables(directory, "aggregate", AGGREGATE_FIELDS, aggregates)
    write_statistics(directory, COMPARISON_FIELDS, comparisons)
    manifest.update(end_utc=_utc(), status="complete")
    write_json(manifest_path, manifest, pretty=True)
    print(f"{config.evidence} {config.name}: {manifest['run_count']} runs across {len(config.scenarios)} scenarios")
    return manifest


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("config", type=Path)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--jobs", type=int, default=min(8, os.cpu_count() or 1))
    parser.add_argument("--dry-run", action="store_true")
    args = parser.parse_args()
    try:
        run_experiment(args.config, args.out, args.jobs, dry_run=args.dry_run)
    except (ValueError, OSError, RuntimeError) as error:
        parser.exit(1, f"error: {error}\n")


if __name__ == "__main__":
    main()
