# SPDX-License-Identifier: GPL-3.0-only
"""Extract HOST_SM runs and paired 95% Student t intervals from a PlatformIO log.

The paired difference is FRESHNESS minus ROTATION. Empty metric cells are
left empty in the raw CSV and excluded from the corresponding summary.
"""
import argparse
from collections import defaultdict
import csv
import math
from pathlib import Path
import re
import statistics


METRICS = (
    "app_delivery_ratio", "aoi_norm_mean", "time_over_2T", "first_delivery_mean_s", "first_delivery_max_s",
    "restart_recovery_mean_s", "restart_recovery_max_s", "data_tx", "retries", "gateway_tx_s",
    "client_tx_s_mean", "duplicates_at_app",
)
RUN_COLUMNS = ("evidence", "scenario", "rule", "adr", "seed", *METRICS)
RULES = ("ROTATION", "FRESHNESS")
SUMMARY_GROUPS = ("rotation", "freshness", "paired")
INTERVAL_COLUMNS = tuple(f"{group}_{field}" for group in SUMMARY_GROUPS for field in ("n", "mean", "low", "high"))
SUMMARY_COLUMNS = ("evidence", "scenario", "adr", "metric", *INTERVAL_COLUMNS,
                   "freshness_lower", "equal", "freshness_higher")
ADR_RULES = ("LEGACY", "MARGIN_EWMA", "MARGIN_KALMAN")
COUNTS = {"data_tx", "retries", "duplicates_at_app"}
OPTIONAL = {"first_delivery_mean_s", "first_delivery_max_s", "restart_recovery_mean_s", "restart_recovery_max_s"}
COLOR_CODE = re.compile(r"\x1b\[[0-?]*[ -/]*[@-~]")

# t_(.975, df), df 1 to 59 (the 60-seed limit in docs/research/EXPERIMENTS.md).
T95 = (
    12.706204736, 4.302652730, 3.182446305, 2.776445105, 2.570581836, 2.446911851, 2.364624252, 2.306004135,
    2.262157163, 2.228138852, 2.200985160, 2.178812830, 2.160368656, 2.144786688, 2.131449546, 2.119905299,
    2.109815578, 2.100922040, 2.093024054, 2.085963447, 2.079613845, 2.073873068, 2.068657610, 2.063898562,
    2.059538553, 2.055529439, 2.051830516, 2.048407142, 2.045229642, 2.042272456, 2.039513446, 2.036933343,
    2.034515297, 2.032244509, 2.030107928, 2.028094001, 2.026192463, 2.024394164, 2.022690920, 2.021075390,
    2.019540970, 2.018081703, 2.016692199, 2.015367574, 2.014103389, 2.012895599, 2.011740514, 2.010634758,
    2.009575237, 2.008559112, 2.007583770, 2.006646805, 2.005745995, 2.004879288, 2.004044783, 2.003240719,
    2.002465459, 2.001717484, 2.000995378,
)


def parse_run(line):
    row = {}
    for field in line.removeprefix("HOSTEXP,").split(","):
        key, sep, value = field.partition("=")
        if not sep or key in row:
            raise ValueError(f"invalid or repeated field {field!r}")
        row[key] = value
    if row.keys() != set(RUN_COLUMNS):
        missing = ", ".join(sorted(set(RUN_COLUMNS) - row.keys()))
        unknown = ", ".join(sorted(row.keys() - set(RUN_COLUMNS)))
        raise ValueError(f"unexpected fields (missing [{missing}], unknown [{unknown}])")
    if (row["evidence"] != "HOST_SM" or row["rule"] not in RULES or row["adr"] not in ADR_RULES
            or not re.fullmatch(r"[a-zA-Z0-9_-]+", row["scenario"])):
        raise ValueError("invalid evidence, scenario, rule or ADR")
    for name in METRICS + ("seed",):
        value = row[name]
        if not value and name in OPTIONAL:
            continue
        if name in COUNTS or name == "seed":
            if not re.fullmatch(r"[0-9]+", value):
                raise ValueError(f"{name} must be a nonnegative integer")
            row[name] = str(int(value))
        elif not math.isfinite(float(value)) or float(value) < 0:
            raise ValueError(f"{name} must be finite and nonnegative")
    return row


def parse(lines):
    runs, seen = [], set()
    for number, line in enumerate(lines, 1):
        line = COLOR_CODE.sub("", line).strip()
        if not line.startswith("HOSTEXP,"):
            continue
        try:
            row = parse_run(line)
            key = tuple(row[k] for k in ("scenario", "adr", "rule", "seed"))
            if key in seen:
                raise ValueError(f"duplicate run {key}")
            seen.add(key)
            runs.append(row)
        except ValueError as error:
            raise ValueError(f"line {number}: {error}") from error
    if not runs:
        raise ValueError("no HOSTEXP lines found")
    return runs


def add_interval(row, group, values):
    n = len(values)
    row[f"{group}_n"] = n
    if not n:
        return
    mean = statistics.fmean(values)
    row[f"{group}_mean"] = f"{mean:.6f}"
    if n > 1:
        half_width = T95[n - 2] * statistics.stdev(values) / math.sqrt(n)
        row[f"{group}_low"] = f"{mean - half_width:.6f}"
        row[f"{group}_high"] = f"{mean + half_width:.6f}"


def summarize(runs):
    groups = defaultdict(lambda: {rule: {} for rule in RULES})
    for row in runs:
        groups[(row["scenario"], row["adr"])][row["rule"]][int(row["seed"])] = row
    summary = []
    for (scenario, adr), by_rule in sorted(groups.items()):
        rotation, freshness = (by_rule[rule] for rule in RULES)
        if rotation.keys() != freshness.keys():
            raise ValueError(f"{scenario}/{adr}: unmatched seed sets for {RULES[0]} and {RULES[1]}")
        if len(rotation) > len(T95) + 1:
            raise ValueError(f"{scenario}/{adr}: expected at most {len(T95) + 1} paired seeds")
        seeds = sorted(rotation)
        for metric in METRICS:
            values = [[float(row[s][metric]) if row[s][metric] else None for s in seeds]
                      for row in (rotation, freshness)]
            paired = [f - r for r, f in zip(*values) if r is not None and f is not None]
            line = {"evidence": "HOST_SM", "scenario": scenario, "adr": adr, "metric": metric}
            for rule, items in zip(RULES, values):
                add_interval(line, rule.lower(), [item for item in items if item is not None])
            add_interval(line, "paired", paired)
            line.update(freshness_lower=sum(d < 0 for d in paired), equal=sum(d == 0 for d in paired),
                        freshness_higher=sum(d > 0 for d in paired))
            summary.append(line)
    return summary


def write_csv(path, columns, rows):
    with path.open("w", encoding="utf-8", newline="") as output:
        writer = csv.DictWriter(output, fieldnames=columns, lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path, help="PlatformIO test transcript")
    parser.add_argument("--runs", type=Path, default=Path("host_runs.csv"), help="raw CSV")
    parser.add_argument("--summary", type=Path, default=Path("host_summary.csv"), help="paired and per-rule CSV")
    args = parser.parse_args(argv)
    try:
        if len({p.resolve() for p in (args.log, args.runs, args.summary)}) != 3:
            raise ValueError("the log and the two output paths must be distinct")
        with args.log.open(encoding="utf-8-sig", errors="replace") as source:
            runs = parse(source)
        summaries = summarize(runs)
        write_csv(args.runs, RUN_COLUMNS, runs)
        write_csv(args.summary, SUMMARY_COLUMNS, summaries)
    except (OSError, ValueError) as error:
        parser.exit(1, f"{error}\n")
    print(f"Wrote {len(runs)} HOST_SM runs and {len(summaries)} metric summaries.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
