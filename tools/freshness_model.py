# SPDX-License-Identifier: GPL-3.0-only
"""Run the group selection policies on the frame-level freshness model.

The model (tools/freshness_model.cpp) links the production selectors, the
frame reservation, the airtime equations, the retry masks and the airtime
accountant. Sources, the channel and software timing are modeled, so every
row is MODEL-ONLY and never RF evidence. docs/research/SCHEDULER_COMPARISON.md
describes the model, the scenario grid and the results.
"""
import argparse
import concurrent.futures
import csv
import io
import itertools
import math
import os
from pathlib import Path
import statistics
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
SOURCES = ["tools/freshness_model.cpp", "src/common/protocol/freshness_scheduler.cpp",
           "src/common/protocol/multiclient_protocol.cpp", "src/common/protocol/frame_codec.cpp",
           "src/common/radio/airtime_accountant.cpp"]
POLICIES = ["ROTATION", "FRESHNESS", "FR_COST", "FR_NO_LEARN", "FR_UNIFORM", "FR_NO_REVISIT", "FR_NO_GUARD",
            "MAX_AGE"]
PROFILES = {"US_FCC_15_249": 24.0, "ID_920_923": 168.0}  # Simulated hours per run.
TRAFFIC = ["HOMOGENEOUS", "TWO_CLASS", "LOG_UNIFORM", "POISSON"]
SF_MIX = ["SF7", "MIXED"]
CLIENTS = [16, 64, 128]
# Two-sided 95 % Student t quantiles by degrees of freedom.
T95 = {1: 12.706, 2: 4.303, 3: 3.182, 4: 2.776, 5: 2.571, 6: 2.447, 7: 2.365, 8: 2.306, 9: 2.262,
       10: 2.228, 11: 2.201, 12: 2.179, 13: 2.160, 14: 2.145, 15: 2.131, 19: 2.093, 29: 2.045}
METRICS = ["mean_norm_age", "p95_norm_age", "max_norm_age", "mean_over_2T", "max_over_2T", "jain",
           "delivery_ratio", "polls_per_h", "productive_share", "frames_per_h", "mean_group",
           "gateway_tx_s_per_h", "client_tx_s_per_h", "max_gap_turns", "bound_turns", "select_us",
           "select_max_us"]
LOWER_IS_BETTER = {"mean_norm_age": True, "p95_norm_age": True, "max_norm_age": True,
                   "mean_over_2T": True, "max_over_2T": True, "jain": False, "delivery_ratio": False}


def build(directory):
    program = Path(directory) / ("freshness_model.exe" if os.name == "nt" else "freshness_model")
    subprocess.run([os.environ.get("CXX", "g++"), "-std=c++17", "-O2", "-Wall", "-Wextra", "-Werror",
                    "-Iinclude", "-Isrc", *SOURCES, "-o", str(program)], cwd=ROOT, check=True)
    return program


def scenarios(grid):
    if grid == "smoke":
        return [(16, "US_FCC_15_249", "TWO_CLASS", "MIXED", "FRESH")]
    rows = [(n, p, t, s, "FRESH") for n, p, t, s in itertools.product(CLIENTS, PROFILES, TRAFFIC, SF_MIX)]
    # The handoff ablation (ERR-109) on the heterogeneous mixes.
    rows += [(64, p, t, "MIXED", "ONE_BEHIND") for p in PROFILES for t in ("TWO_CLASS", "LOG_UNIFORM", "POISSON")]
    return rows


def header(program):
    return subprocess.run([str(program), "--header"], check=True, capture_output=True, text=True).stdout


def run_one(program, seed, scenario, hours, policies, nominal=False):
    n, profile, traffic, sf, handoff = scenario
    args = [str(program), *(["--nominal-airtime"] if nominal else []), str(seed), f"{hours:g}", str(n), profile, traffic, sf, handoff, *policies]
    done = subprocess.run(args, check=True, capture_output=True, text=True)
    return done.stdout


def t95(n):
    if n < 2:
        return float("nan")
    return T95.get(n - 1, 1.96)


def summarize(rows):
    """Mean and 95 % interval per scenario and policy, and the paired difference to ROTATION."""
    key = lambda r: (r["clients"], r["profile"], r["traffic"], r["sf_mix"], r["handoff"])
    groups = {}
    for r in rows:
        groups.setdefault(key(r), {}).setdefault(r["policy"], {})[r["seed"]] = r
    out = []
    for scenario, by_policy in groups.items():
        base = by_policy.get("ROTATION", {})
        for policy, by_seed in by_policy.items():
            line = dict(zip(("clients", "profile", "traffic", "sf_mix", "handoff"), scenario))
            line["policy"] = policy
            line["seeds"] = len(by_seed)
            for m in METRICS:
                values = [float(r[m]) for r in by_seed.values()]
                mean = statistics.fmean(values)
                half = t95(len(values)) * statistics.stdev(values) / math.sqrt(len(values)) if len(values) > 1 else 0
                line[m] = f"{mean:.4f}"
                line[m + "_ci"] = f"{half:.4f}"
            seeds = sorted(set(by_seed) & set(base))
            for m, lower in LOWER_IS_BETTER.items():
                diffs = [float(by_seed[s][m]) - float(base[s][m]) for s in seeds]
                if not diffs:
                    continue
                mean = statistics.fmean(diffs)
                half = t95(len(diffs)) * statistics.stdev(diffs) / math.sqrt(len(diffs)) if len(diffs) > 1 else 0
                wins = sum(1 for d in diffs if (d < 0 if lower else d > 0))
                line[f"d_{m}"] = f"{mean:+.4f}"
                line[f"d_{m}_ci"] = f"{half:.4f}"
                line[f"wins_{m}"] = f"{wins}/{len(diffs)}"
            # Offered load against the poll rate the rotation achieved.
            offered = statistics.fmean(float(r["offered_per_h"]) for r in by_seed.values())
            polls = statistics.fmean(float(r["polls_per_h"]) for r in base.values()) if base else float("nan")
            line["offered_per_h"] = f"{offered:.1f}"
            line["load_per_rotation_poll"] = f"{offered / polls:.3f}" if polls else "nan"
            out.append(line)
    return out


def report(summary, rows=(), baseline="ROTATION", candidate="FRESHNESS"):
    """Text report: paired counts against the baseline and the regret of every policy.

    rows are the raw runs; the revisit gap and the selection time come from
    single runs, not from means over seeds.

    The regret of a policy in a scenario is its mean over seeds divided by the
    best policy's mean in that scenario, minus one. Only scenarios with the
    freshness-preserving handoff count.
    """
    groups = {}
    for line in summary:
        key = (line["clients"], line["profile"], line["traffic"], line["sf_mix"], line["handoff"])
        groups.setdefault(key, {})[line["policy"]] = line
    fresh = [k for k in groups if k[4] == "FRESH" and baseline in groups[k] and candidate in groups[k]]
    out = [f"MODEL-ONLY report: {candidate} against {baseline}, {len(fresh)} scenarios with the FRESH handoff"]
    for metric in ("mean_norm_age", "mean_over_2T"):
        lower = sum(float(groups[k][candidate][f"d_{metric}"]) < 0 for k in fresh)
        significant = sum(float(groups[k][candidate][f"d_{metric}"]) + float(groups[k][candidate][f"d_{metric}_ci"]) < 0
                          for k in fresh)
        higher = sum(float(groups[k][candidate][f"d_{metric}"]) - float(groups[k][candidate][f"d_{metric}_ci"]) > 0
                     for k in fresh)
        out.append(f"{metric}: lower in {lower}, lower with the 95 % interval below zero in {significant}, "
                   f"higher with the interval above zero in {higher}")
    worst = sum(float(groups[k][candidate]["max_norm_age"]) < float(groups[k][baseline]["max_norm_age"]) for k in fresh)
    out.append(f"max_norm_age: lower in {worst}")
    runs = [r for r in rows if r["policy"] == candidate and float(r["bound_turns"]) > 0]
    if runs:
        worst = max(runs, key=lambda r: float(r["max_gap_turns"]) / float(r["bound_turns"]))
        exceed = sum(float(r["max_gap_turns"]) > float(r["bound_turns"]) for r in runs)
        out.append(f"revisit: largest gap / bound in one run = {worst['max_gap_turns']}/{worst['bound_turns']} = "
                   f"{float(worst['max_gap_turns']) / float(worst['bound_turns']):.3f} ({worst['clients']} Clients, "
                   f"{worst['profile']}, {worst['traffic']}, {worst['sf_mix']}, seed {worst['seed']}); "
                   f"runs above the bound = {exceed} of {len(runs)}")
    policies = [p for p in POLICIES if all(p in groups[k] for k in fresh)]
    for metric in ("mean_norm_age", "max_norm_age"):
        out.append(f"regret of {metric} against the best policy per scenario (median, max):")
        for p in policies:
            regret = []
            for k in fresh:
                best = min(float(groups[k][q][metric]) for q in policies)
                regret.append(float(groups[k][p][metric]) / best - 1 if best > 0 else 0.0)
            out.append(f"  {p:14s} {100 * statistics.median(regret):6.1f} % {100 * max(regret):7.1f} %")
    for n in sorted({r["clients"] for r in rows}, key=int):
        cand = [r for r in rows if r["clients"] == n and r["policy"] == candidate]
        if cand:
            mean = statistics.fmean(float(r["select_us"]) for r in cand)
            longest = max(float(r.get("select_max_us") or r["select_us"]) for r in cand)
            out.append(f"host selection time, {n} Clients: {candidate} mean over runs {mean:.1f} us, "
                       f"longest single selection {longest:.1f} us")
    return "\n".join(out) + "\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--seeds", default="1-10", help="seed range a-b or a comma list")
    parser.add_argument("--grid", choices=("full", "smoke"), default="full")
    parser.add_argument("--policies", nargs="*", default=POLICIES)
    parser.add_argument("--hours-scale", type=float, default=1.0, help="multiplies the simulated hours")
    parser.add_argument("--only", nargs="+", metavar="CLIENTS:PROFILE:TRAFFIC:SF_MIX", help="run these scenarios of the grid")
    parser.add_argument("--nominal-airtime", action="store_true",
                        help="leave out the 2 s of the TX watchdog that the firmware keeps free, as before ERR-165")
    parser.add_argument("--jobs", type=int, default=max(1, (os.cpu_count() or 2) - 1))
    parser.add_argument("--raw", type=Path, help="write every run row to this CSV file")
    parser.add_argument("--summary", type=Path, help="write the per-scenario summary to this CSV file")
    parser.add_argument("--report", type=Path, help="write the paired counts and regret report to this file")
    parser.add_argument("--from-raw", type=Path, help="summarize an earlier --raw file instead of running")
    parser.add_argument("--bench", type=int, metavar="CALLS",
                        help="time selections of CALLS random inputs per registry size on this host and print the result")
    args = parser.parse_args()
    if args.bench:
        if not 100 <= args.bench <= 100000:
            parser.error("--bench needs 100 to 100,000 inputs")
        with tempfile.TemporaryDirectory(prefix="adaptive-lora-freshness-") as directory:
            program = build(directory)
            sys.stdout.write(subprocess.run([str(program), "--bench", str(args.bench)], check=True,
                                            capture_output=True, text=True).stdout)
        return
    if "-" in args.seeds:
        a, b = (int(x) for x in args.seeds.split("-"))
        seeds = list(range(a, b + 1))
    else:
        seeds = [int(x) for x in args.seeds.split(",")]
    unknown = set(args.policies) - set(POLICIES)
    if unknown or not seeds or args.hours_scale <= 0:
        parser.error(f"invalid policies {sorted(unknown)} or seeds or hours")
    chosen = [s for s in scenarios(args.grid) if not args.only or ":".join(map(str, s[:4])) in args.only]
    if not chosen or len(chosen) < len(set(args.only or ())):
        parser.error("unknown scenario in --only")
    if args.from_raw:
        text = args.from_raw.read_text(encoding="utf-8")
    else:
        with tempfile.TemporaryDirectory(prefix="adaptive-lora-freshness-") as directory:
            program = build(directory)
            names = header(program)
            jobs = [(seed, sc, PROFILES[sc[1]] * args.hours_scale) for sc in chosen for seed in seeds]
            with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as pool:
                outputs = list(pool.map(lambda j: run_one(program, j[0], j[1], j[2], args.policies, args.nominal_airtime), jobs))
        text = names + "".join(outputs)
    rows = list(csv.DictReader(io.StringIO(text)))
    if args.raw and not args.from_raw:
        args.raw.write_text(text, encoding="utf-8", newline="\n")
    summary = summarize(rows)
    fields = list(summary[0].keys()) if summary else []
    for line in summary:
        for k in line:
            if k not in fields:
                fields.append(k)
    buffer = io.StringIO()
    writer = csv.DictWriter(buffer, fieldnames=fields, lineterminator="\n")
    writer.writeheader()
    writer.writerows(summary)
    if args.summary:
        args.summary.write_text(buffer.getvalue(), encoding="utf-8", newline="\n")
    else:
        sys.stdout.write(buffer.getvalue())
    if args.report:
        args.report.write_text(report(summary, rows), encoding="utf-8", newline="\n")
    print(f"MODEL-ONLY runs={len(rows)} scenarios={len({(r['clients'], r['profile'], r['traffic'], r['sf_mix'], r['handoff']) for r in rows})}"
          f" seeds={len({r['seed'] for r in rows})}", file=sys.stderr)


if __name__ == "__main__":
    main()
