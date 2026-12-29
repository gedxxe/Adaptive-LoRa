# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Compare the two rescue rules with the iteration 095 development scenarios."""

import argparse
import csv
import gzip
import hashlib
import io
import itertools
import json
import math
import os
import random
import statistics
import subprocess
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from tools import wire_v11_agreement_study as agreement
from tools.experiments.stats import mean_interval

ROOT = agreement.ROOT
LOGS = ROOT / "logs/test"
RECORD = LOGS / "iteration-095-wire-v11-comparison.md"
ARCHIVE = LOGS / "iteration-095-wire-v11-comparison-rows.csv.gz"
JUDGEMENT = LOGS / "iteration-095-wire-v11-comparison-err-280-judgement-rows.csv.gz"
NEWEST_SOURCE = LOGS / "iteration-095-wire-v11-launch-rows.csv.gz"
ARMS = {"v10": 1, "v11": 3}
JOINT_SEEDS = range(734109400, 734109404)
SHARE_SEEDS = range(882001, 882013)
THIRD_SEEDS = range(881001, 881009)
PLAN7_SEEDS = range(31, 35)
SHARES = (0, 10, 25, 50, 75, 100)
SHARE_CELLS = {
    f"{n}/{share}%/depth {depth}": (n, share, depth)
    for depth, n, share in itertools.product((0, 8), (64, 128), SHARES)
}
THIRD_BASE = {
    "hours": 24, "warmup_fraction": 1 / 6, "payload": "fixed:32",
    "payload_ceiling": 32, "period_mix": "two_class:60:900:0.2",
    "rf": "sf_mix:0.55:0.25:0.15:0.05", "traffic": "periodic",
    "paced_duty": 1, "tx_watchdog_reserve": 1, "queue_depth": 0,
    "frame_format": "v10", "profile": "MODEL_DUTY", "model_duty_ppm": 10000,
}
THIRD_CELLS = {
    f"{n}-{variant}-dead": THIRD_BASE | extra | {
        "clients": n, "absent_clients": f"{math.ceil(n * .1)}:3", "live_metrics": 1,
    }
    for n in (16, 64, 128)
    for variant, extra in (
        ("stable", {}), ("loss", {"control_loss": .1}),
        ("weak", {"rf": "sf_mix:0.15:0.15:0.25:0.45"}),
    )
}
THIRD_CELLS.update({
    f"{n}-hourly-loss{loss:g}": THIRD_BASE | {
        "clients": n, "period_mix": "two_class:60:3600:0.3",
        "control_loss": loss, "hours": 4, "warmup_fraction": .12,
    }
    for n, loss in itertools.product((16, 64), (0, .1))
})
PARTS = {
    "queue": (agreement.joint.CELLS, JOINT_SEEDS),
    "newest": (agreement.joint.CELLS, JOINT_SEEDS),
    "share": (SHARE_CELLS, SHARE_SEEDS),
    "third": (THIRD_CELLS, THIRD_SEEDS),
}
METRICS = dict(zip(agreement.METRICS, ("all Clients", "worst 10%", "worst 25%", "worst 50%", "best 50%")))
IDENTITY = ("set", "cell", "arm", "seed")
FIELDS = (*IDENTITY, "limit_ppm", "count_refused", *METRICS, "generated", "delivered", "delivery_age_sum_s", "ranked_age_periods")
ACCESS = agreement.PLAN7.ARMS["v10"][:2]
AUDIT_RANDOM_SEED = 885001


def keys(part):
    cells, seeds = PARTS[part]
    return ((part, cell, arm, seed) for cell, seed, arm in itertools.product(cells, seeds, ARMS))


def read_rows(path):
    opener = gzip.open if path.suffix == ".gz" else open
    with opener(path, "rt", newline="") as stream:
        return list(csv.DictReader(stream))


def write_rows(path, rows):
    if path.suffix == ".gz":
        with path.open("wb") as raw, gzip.GzipFile(fileobj=raw, mode="wb", filename="", mtime=0) as gzip_file:
            with io.TextIOWrapper(gzip_file, encoding="ascii", newline="") as stream:
                write_csv(stream, rows)
    else:
        with path.open("w", encoding="ascii", newline="") as stream:
            write_csv(stream, rows)


def write_csv(stream, rows):
    writer = csv.DictWriter(stream, FIELDS)
    writer.writeheader()
    writer.writerows(rows)


def engine_csv(path):
    with path.open(encoding="ascii", newline="") as stream:
        return list(csv.DictReader(line for line in stream if not line.startswith("#")))


def run_reports(engine, options, policies, seed, reports):
    access, sf = policies
    with tempfile.TemporaryDirectory(prefix="wire-v11-comparison-") as temp:
        base = Path(temp)
        scenario = base / "scenario"
        scenario.write_text("".join(f"{name}={value}\n" for name, value in options.items()), encoding="ascii")
        result = subprocess.run([engine, "--scenario", scenario, "--sf-policy", sf, "--access", access,
                                 "--seed", str(seed), "--out", base],
                                capture_output=True, text=True, check=True, timeout=1200)
        return [engine_csv(base / f"{name}.csv") for name in reports], result.stdout


def age_groups(ranked):
    n = len(ranked)
    groups = (ranked, ranked[-math.ceil(n / 10):], ranked[-math.ceil(n / 4):],
              ranked[-math.ceil(n / 2):], ranked[:math.ceil(n / 2)])
    return {metric: statistics.fmean(group) for metric, group in zip(METRICS, groups, strict=True)}


def share_options(cell, arm):
    n, share, depth = SHARE_CELLS[cell]
    return {
        "frame_format": "v10", "clients": n, "hours": 24, "profile": "MODEL_DUTY",
        "model_duty_ppm": 10000, "tx_watchdog_reserve": 1, "paced_duty": 1,
        "period_mix": "two_class:60:900:0.2", "rf": f"sf_mix:{(100-share)/100:g}:0:0:{share/100:g}",
        "threshold_shift_db": 3, "link_dynamics": "random_walk:1.2",
        "machine_power": "1:0:4:4:0", "power_detail": 1, "queue_depth": depth,
        "newest_first": int(bool(depth)), "count_refused": int(bool(depth)), "rescue": ARMS[arm],
    }


def ranked_power(rows):
    return sorted(float(row["powered_age_s"]) / float(row["period_s"]) for row in rows)


def measured_queue(engine, observer, cell, arm, seed):
    options, policies = agreement.schedule("queue", cell, arm)
    options["rescue"] = ARMS[arm]
    ranked, delivery = measure_delivery(engine, observer, options, policies, seed)
    return age_groups(ranked) | delivery


def measure_delivery(engine, observer, options, policies, seed):
    reports = ("run", "power_clients")
    ((run,), power), _ = run_reports(engine, options, policies, seed, reports)
    ((observed,), observed_power), output = run_reports(observer, options, policies, seed, reports)
    ignored = {"wall_s", "select_us_mean", "select_us_max"}
    fields = run.keys() - ignored
    if power != observed_power or any(run[key] != observed[key] for key in fields):
        raise ValueError(f"Delivery observer changed results for seed {seed}, scenario {run['scenario_hash']}")
    if run["evidence"] != "MODEL":
        raise ValueError(f"Missing MODEL evidence for seed {seed}")
    delivered = int(run["delivered_distinct"])
    ages = [float(line) for line in output.splitlines()]
    if len(ages) != delivered or any(not math.isfinite(age) or age < 0 for age in ages):
        raise ValueError(f"Invalid delivery trace for seed {seed}")
    return ranked_power(power), {
        "limit_ppm": options["model_duty_ppm"], "count_refused": options.get("count_refused", 0),
        "generated": int(run["generated"]),
        "delivered": delivered, "delivery_age_sum_s": math.fsum(ages),
    }


def third_row(engine, cell, arm, seed):
    options = THIRD_CELLS[cell] | {"rescue": ARMS[arm]}
    if cell.endswith("-dead"):
        ((live,),), _ = run_reports(engine, options, ACCESS, seed, ("live",))
        age = float(live["live_aoi_norm_mean"])
    else:
        (clients,), _ = run_reports(engine, options, ACCESS, seed, ("clients",))
        age = statistics.fmean(float(client["aoi_norm_mean"]) for client in clients if float(client["period_s"]) == 60)
    return {"mean": age, "limit_ppm": options["model_duty_ppm"]}


def key_of(row):
    return row["set"], row["cell"], row["arm"], int(row["seed"])


def indexed(rows):
    result = {}
    for row in rows:
        key = key_of(row)
        if key in result:
            raise ValueError(f"Duplicate row {key}")
        result[key] = row
    return result


def check_keys(rows, parts):
    expected = {key for part in parts for key in keys(part)}
    if rows.keys() != expected:
        raise ValueError(f"Missing rows {sorted(expected - rows.keys())}, unexpected rows {sorted(rows.keys() - expected)}")


def newest_rows(path):
    rows = [row | {"set": "newest"} for row in read_rows(path)
            if row["set"] == "joint" and row["arm"] in ARMS]
    by_key = indexed(rows)
    check_keys(by_key, ("newest",))
    return by_key


def audit_newest(engine, rows):
    selected = random.Random(AUDIT_RANDOM_SEED).sample(sorted(rows), 12)
    for _, cell, arm, seed in selected:
        key = "newest", cell, arm, seed
        observed = agreement.run(engine, "joint", cell, arm, seed)[4:]
        expected = tuple(float(rows[key][field]) for field in ("limit_ppm", *METRICS))
        if observed != expected:
            raise ValueError(f"Newest row changed: {key}: {observed} vs {expected}")
        print(f"{cell}/{arm}/{seed}: all five age metrics and limit match", flush=True)


def share_rows(path, engine, observer):
    series = {}
    for source in read_rows(path):
        arm = source["arm"]
        if arm not in ARMS:
            continue
        share = float(source["weak_share"]) * 100
        cell = f"{source['clients']}/{share:g}%/depth {source['depth']}"
        key = "share", cell, arm, int(source["seed"])
        ranked = series.setdefault(key, [])
        if int(source["rank"]) != len(ranked):
            raise ValueError(f"Unexpected rank in {key}")
        ranked.append(float(source["age_periods"]))
    check_keys(series, ("share",))
    for key in random.Random(AUDIT_RANDOM_SEED).sample(sorted(key for key in series if SHARE_CELLS[key[1]][2] == 0), 12):
        _, cell, arm, seed = key
        (clients,), _ = run_reports(engine, share_options(cell, arm), ACCESS, seed, ("power_clients",))
        if ranked_power(clients) != series[key]:
            raise ValueError(f"Archived weak-share ranks changed: {key}")
        print(f"{cell}/{arm}/{seed}: all ranked ages match", flush=True)
    for key, ranked in sorted(series.items()):
        if len(ranked) != SHARE_CELLS[key[1]][0] or sorted(ranked) != ranked:
            raise ValueError(f"Invalid archived ranks in {key}")
        delivery = {"limit_ppm": 10000, "count_refused": 0}
        if SHARE_CELLS[key[1]][2]:
            _, cell, arm, seed = key
            ranked, delivery = measure_delivery(engine, observer, share_options(cell, arm), ACCESS, seed)
        yield dict(zip(IDENTITY, key, strict=True)) | delivery | age_groups(ranked) | {
            "ranked_age_periods": " ".join(map(repr, ranked)),
        }


def outcome(row, metric):
    if metric == "delivery_share":
        return int(row["delivered"]) / int(row["generated"])
    if metric == "delivery_age":
        return float(row["delivery_age_sum_s"]) / int(row["delivered"])
    return float(row[metric])


def paired(rows, part, cell, seed, metric, baseline="v10"):
    source = "calendar" if baseline == "calendar" else part
    v10 = outcome(rows[source, cell, baseline, seed], metric)
    v11 = outcome(rows[part, cell, "v11", seed], metric)
    return math.log(v11 / v10)


def classify(logs, higher_better=False):
    lower = sum(value < math.log(.99) for value in logs)
    higher = sum(value > math.log(1.01) for value in logs)
    within = len(logs) - lower - higher
    return (higher, within, lower) if higher_better else (lower, within, higher)


def ratio_text(ratio):
    return "%.3f [%.3f, %.3f]" % ratio


def table_row(label, ratio, counts, seeds):
    first, last = (str(seeds[index]) for index in (0, -1))
    return f"| {label} | {ratio_text(ratio)} | {' / '.join(map(str, counts))} | {first}–{last} |"


def joint_table(rows, part, baseline="v10", delivery=False):
    cells, seeds = PARTS[part]
    by_limit = {cell: int(rows[part, cell, "v10", seeds[0]]["limit_ppm"]) for cell in cells}
    subsets = {
        "all limits": list(cells), "Gateway below 1%": [cell for cell in cells if by_limit[cell] < 10000],
        "Gateway at least 1%": [cell for cell in cells if by_limit[cell] >= 10000],
    }
    label = "Depth 8" if part == "queue" else "Newest only"
    metrics = METRICS.copy()
    if baseline == "calendar":
        label += " vs. calendar"
    if part == "queue" or delivery:
        metrics.update(delivery_share="share delivered", delivery_age="age at delivery")
    lines, worse = [], {}
    for subset, selected in subsets.items():
        profiles = sorted({cell.split("-")[0] for cell in selected})
        for metric, name in metrics.items():
            cell_logs = {cell: statistics.fmean(paired(rows, part, cell, seed, metric, baseline) for seed in seeds)
                         for cell in selected}
            clusters = [statistics.fmean(value for cell, value in cell_logs.items() if cell.split("-")[0] == profile)
                        for profile in profiles]
            higher_better = metric == "delivery_share"
            lines.append(table_row(f"{label}, {subset}, {name}", agreement.cluster_interval(clusters),
                                   classify(list(cell_logs.values()), higher_better=higher_better), seeds))
            if subset == "all limits" and not higher_better:
                worse[name] = [(cell, math.exp(value)) for cell, value in sorted(cell_logs.items())
                               if value > math.log(1.01)]
    return lines, worse


def seed_table(rows, part):
    cells, seeds = PARTS[part]
    for cell in cells:
        logs = [paired(rows, part, cell, seed, "mean") for seed in seeds]
        center, margin = mean_interval(logs)
        ratio = tuple(math.exp(value) for value in (center, center - margin, center + margin))
        yield table_row(f"Weak share {cell}" if part == "share" else cell, ratio, classify(logs), seeds)


def plan7_table(rows):
    cells = agreement.PLAN7.CELLS
    limits = {cell: int(rows["plan7", cell, "v10", PLAN7_SEEDS[0]]["limit_ppm"] or 0) for cell in cells}
    subsets = {
        "all limits": cells,
        "stable plane": [cell for cell in cells if cell in agreement.PLAN7.study6.PLANE],
        "Gateway below 1%": [cell for cell, limit in limits.items() if 0 < limit < 10000],
        "Gateway at least 1% or unlimited": [cell for cell, limit in limits.items() if limit == 0 or limit >= 10000],
    }
    by_cell = {metric: {cell: statistics.fmean(paired(rows, "plan7", cell, seed, metric) for seed in PLAN7_SEEDS)
                        for cell in cells} for metric in METRICS}
    for label, selected in subsets.items():
        for metric, name in METRICS.items():
            logs = [by_cell[metric][cell] for cell in selected]
            yield table_row(f"Plan 7, {label}, {name}", agreement.cluster_interval(logs), classify(logs), PLAN7_SEEDS)


def summary(rows):
    by_key = indexed(rows)
    has_calendar = any(key[0] == "calendar" for key in by_key)
    has_plan7 = any(key[0] == "plan7" for key in by_key)
    if has_plan7:
        if by_key.keys() != set(sweep_keys(calendar=has_calendar)):
            raise ValueError("sweep requires every arm, cell and seed exactly once")
    else:
        check_keys(by_key, PARTS)
    lines = ["| Condition | v11/baseline [95% interval] | Better / within 1% / worse | Seeds |" if has_calendar
             else "| Condition | v11/v10 [95% interval] | Better / within 1% / worse | Seeds |",
             "|---|---:|---:|---|"]
    worse_by_joint = {}
    for part in ("queue", "newest"):
        table, worse_by_joint[part] = joint_table(by_key, part, delivery=has_plan7)
        lines.extend(table)
    lines.extend(seed_table(by_key, "share"))
    lines.extend(seed_table(by_key, "third"))
    if has_calendar:
        calendar, _ = joint_table(by_key, "newest", baseline="calendar", delivery=True)
        lines.extend(calendar)
    if has_plan7:
        lines.extend(plan7_table(by_key))
    lines.extend(("", "### Where v11 is older", ""))
    for part, metrics in worse_by_joint.items():
        label = "Depth 8" if part == "queue" else "Newest only"
        for metric, worse in metrics.items():
            values = ", ".join(f"`{cell}` {ratio:.3f}" for cell, ratio in worse)
            lines.append(f"- {label}, {metric} above 1.01 ({values or 'none'}).")
    for part, label in (("share", "Weak share"), ("third", "Dead boards and hourly reporters")):
        cells, seeds = PARTS[part]
        ratios = {cell: statistics.fmean(paired(by_key, part, cell, seed, "mean") for seed in seeds) for cell in cells}
        values = ", ".join(f"{cell} {math.exp(value):.3f}" for cell, value in ratios.items() if value > math.log(1.01))
        lines.append(f"- {label} above 1.01 ({values or 'none'}).")
    lines.extend(("", "### Absolute delivery outcomes for depth 8", "",
                  "| Arm | Delivered / generated | Share delivered | Mean age at delivery |",
                  "|---|---:|---:|---:|"))
    for arm in ARMS:
        selected = [row for row in rows if row["set"] == "queue" and row["arm"] == arm]
        delivered = sum(int(row["delivered"]) for row in selected)
        generated = sum(int(row["generated"]) for row in selected)
        age = math.fsum(float(row["delivery_age_sum_s"]) for row in selected) / delivered
        lines.append(f"| {arm} | {delivered:,} / {generated:,} | {delivered/generated:.2%} | {age:.2f} s |")
    return "\n".join(lines)


def judgement_summary(rows):
    seeds = range(886001, 886025)
    cells = agreement.joint.CELLS
    arms = ("v10", "v11", "r1")
    outcomes = {}
    for row in rows:
        key = int(row["depth"]), row["cell"], int(row["seed"]), row["arm"]
        if key in outcomes:
            raise ValueError(f"Duplicate judgement row {key}")
        outcomes[key] = row
    if outcomes.keys() != set(itertools.product((8, 0), cells, seeds, arms)):
        raise ValueError("Judgement requires every depth, cell, seed and arm exactly once")

    endpoints = ((8, "mean"), (8, "best50"), (8, "delivery_share"), (0, "mean"))
    lines = ["| Arm vs. v10 | Depth 8 all Clients | Depth 8 best half | Depth 8 delivered share | Newest-only all Clients |",
             "|---|---:|---:|---:|---:|"]
    for arm, label in (("v11", "v11 before ERR-280"), ("r1", "v11 with ERR-280")):
        intervals = []
        for depth, metric in endpoints:
            profiles = {}
            for cell in cells:
                log_ratio = statistics.fmean(
                    math.log(float(outcomes[depth, cell, seed, arm][metric]) /
                             float(outcomes[depth, cell, seed, "v10"][metric])) for seed in seeds)
                profiles.setdefault(cell.split("-")[0], []).append(log_ratio)
            intervals.append(ratio_text(agreement.cluster_interval(
                [statistics.fmean(values) for values in profiles.values()])))
        lines.append(f"| {label} | {' | '.join(intervals)} |")
    return "\n".join(lines)


def sweep_keys(calendar=False):
    for part in PARTS:
        yield from keys(part)
    yield from (("plan7", cell, arm, seed) for cell, seed, arm in
                itertools.product(agreement.PLAN7.CELLS, PLAN7_SEEDS, ARMS))
    if calendar:
        yield from (("calendar", cell, "calendar", seed)
                    for cell, seed in itertools.product(agreement.joint.CELLS, JOINT_SEEDS))


def sweep_row(engine, observer, key):
    part, cell, arm, seed = key
    identity = dict(zip(IDENTITY, key, strict=True))
    if part == "queue":
        return identity | measured_queue(engine, observer, cell, arm, seed)
    if part in ("newest", "calendar"):
        options, policies = agreement.schedule("joint", cell, arm)
        ranked, delivery = measure_delivery(engine, observer, options, policies, seed)
        return identity | age_groups(ranked) | delivery
    if part == "plan7":
        kind = part
        result = agreement.run(engine, kind, cell, arm, seed)
        options, _ = agreement.schedule(kind, cell, arm)
        return identity | {"count_refused": options.get("count_refused", 0)} | dict(
            zip(("limit_ppm", *METRICS), result[4:], strict=True))
    if part == "third":
        return identity | {"count_refused": 0} | third_row(engine, cell, arm, seed)
    options = share_options(cell, arm)
    if options["queue_depth"]:
        ranked, delivery = measure_delivery(engine, observer, options, ACCESS, seed)
    else:
        (clients,), _ = run_reports(engine, options, ACCESS, seed, ("power_clients",))
        ranked = ranked_power(clients)
        delivery = {"limit_ppm": options["model_duty_ppm"], "count_refused": 0}
    return identity | delivery | age_groups(ranked) | {"ranked_age_periods": " ".join(map(repr, ranked))}


def sweep_rows(engine, observer, output, workers, part, resume=None, calendar=False):
    matrix = list(enumerate(sweep_keys(calendar=True) if calendar else sweep_keys()))
    if part:
        index, total = part
        matrix = matrix[index - 1::total]
    if resume is not None:
        fingerprints = [hashlib.sha256(path.read_bytes()).hexdigest()
                        for path in (engine, observer, Path(__file__), Path(agreement.__file__))]
        settings = [os.environ.get(name) for name in ("A4_ABL", "A7_V10", "A7_CAL")]
        digest = hashlib.sha256(json.dumps([fingerprints, settings]).encode("ascii")).hexdigest()
        resume = resume / digest
        resume.mkdir(parents=True, exist_ok=True)

    def execute(job):
        index, key = job
        if resume is None:
            return sweep_row(engine, observer, key)
        cached = resume / f"{index}.json"
        if cached.exists():
            row = json.loads(cached.read_text())
            if key_of(row) != key:
                raise ValueError(f"resume row does not match {key}")
            return row
        row = sweep_row(engine, observer, key)
        with tempfile.NamedTemporaryFile(mode="w", encoding="ascii", dir=resume, delete=False) as stream:
            json.dump(row, stream)
        Path(stream.name).replace(cached)
        return row

    with ThreadPoolExecutor(max_workers=workers) as pool:
        write_rows(output, pool.map(execute, matrix))


def shard(value):
    try:
        index, total = map(int, value.split("/"))
        if 1 <= index <= total:
            return index, total
    except ValueError:
        pass
    raise argparse.ArgumentTypeError("expected an index/total pair, e.g. 1/3")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    subs = parser.add_subparsers(dest="command", required=True)
    summarize = subs.add_parser("summary")
    summarize.add_argument("--rows", type=Path, default=ARCHIVE)
    summarize.add_argument("--check-record", action="store_true")
    summarize.add_argument("--judgement", type=Path)
    run = subs.add_parser("run")
    run.add_argument("part", choices=PARTS)
    run.add_argument("engine", type=Path)
    run.add_argument("output", type=Path)
    run.add_argument("--observer", type=Path)
    run.add_argument("--share-input", type=Path)
    sweep = subs.add_parser("sweep", help="rerun both arms over every development family")
    sweep.add_argument("engine", type=Path)
    sweep.add_argument("output", type=Path)
    sweep.add_argument("--observer", required=True, type=Path)
    sweep.add_argument("--workers", type=int, default=2)
    sweep.add_argument("--part", type=shard)
    sweep.add_argument("--resume-dir", type=Path)
    sweep.add_argument("--calendar", action="store_true")
    merge = subs.add_parser("merge-sweep")
    merge.add_argument("output", type=Path)
    merge.add_argument("inputs", nargs="+", type=Path)
    join = subs.add_parser("join")
    join.add_argument("output", type=Path)
    join.add_argument("inputs", nargs=4, type=Path)
    args = parser.parse_args()
    if args.command == "summary":
        result = summary(read_rows(args.rows))
        judgement = None
        if args.check_record or args.judgement:
            judgement = judgement_summary(read_rows(args.judgement or JUDGEMENT))
        if args.check_record:
            record = RECORD.read_text()
            for section, expected in (("comparison", result), ("judgement", judgement)):
                _, start, after_start = record.partition(f"<!-- {section}-start -->\n")
                recorded, end, _ = after_start.partition(f"\n<!-- {section}-end -->")
                if not start or not end or recorded != expected:
                    parser.error(f"{section} summary differs from the record")
        print(result)
        if judgement is not None:
            print("\n" + judgement)
    elif args.command == "sweep":
        if args.workers < 1:
            parser.error("--workers must be positive")
        sweep_rows(args.engine.resolve(), args.observer.resolve(), args.output, args.workers, args.part, args.resume_dir, args.calendar)
    elif args.command == "merge-sweep":
        indexed_rows = indexed(row for path in args.inputs for row in read_rows(path))
        expected = list(sweep_keys(calendar=any(key[0] == "calendar" for key in indexed_rows)))
        if indexed_rows.keys() != set(expected):
            parser.error("sweep requires every arm, cell and seed exactly once")
        write_rows(args.output, (indexed_rows[key] for key in expected))
    elif args.command == "join":
        rows = [row for path in args.inputs for row in read_rows(path)]
        check_keys(indexed(rows), PARTS)
        for row in rows:
            if row["set"] == "queue" or (row["set"] == "share" and SHARE_CELLS[row["cell"]][2]):
                if row.get("count_refused") != "1":
                    parser.error(f"depth-8 row lacks count_refused=1: {key_of(row)}")
        write_rows(args.output, rows)
    else:
        engine = args.engine.resolve()
        if args.part == "newest":
            old = newest_rows(NEWEST_SOURCE)
            audit_newest(engine, old)
            rows = old.values()
        elif args.part == "share":
            if args.share_input is None or args.observer is None:
                parser.error("share requires --share-input and --observer")
            rows = share_rows(args.share_input, engine, args.observer.resolve())
        elif args.part == "queue":
            if args.observer is None:
                parser.error("queue requires --observer")
            rows = (dict(zip(IDENTITY, key, strict=True)) |
                    measured_queue(engine, args.observer.resolve(), *key[1:]) for key in keys("queue"))
        else:
            rows = (dict(zip(IDENTITY, key, strict=True)) | third_row(engine, *key[1:]) for key in keys("third"))
        write_rows(args.output, rows)


if __name__ == "__main__":
    main()
