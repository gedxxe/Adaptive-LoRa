# SPDX-License-Identifier: GPL-3.0-only
"""Every number the iteration 059 results page quotes, from finished sweep directories.

Usage:
    python -m tools.experiments.summarize ROOT

ROOT holds one runner output directory per plan (eval_scheduling,
eval_sf_policy, eval_robustness, validation). The output is plain text, one
section per question, MODEL rows only. It reads the runner's stats and the
raw runs; it changes nothing.
"""
import argparse
from collections import Counter, defaultdict
import csv
import json
from pathlib import Path
import sys

from tools.experiments.contrasts import contrasts, load_runs, scenario_sweeps

PLANS = ("eval_scheduling", "eval_sf_policy", "eval_robustness", "validation")


def label(sweeps):
    if not sweeps:
        return "base"
    return ";".join(f"{key}={value['level']}" if isinstance(value, dict) else f"{key}={value}"
                    for key, value in sorted(sweeps.items()))


def verdict(row):
    """better, worse or tie for the candidate, from the Holm p and the direction."""
    holm = row["holm_p"]
    if holm in ("", None) or float(holm) >= 0.05:
        return "tie"
    lower_is_better = row["direction"] == "lower"
    lower = float(row["mean_difference"]) < 0
    return "better" if lower == lower_is_better else "worse"


def preregistered(directory, out):
    manifest = json.loads(Path(directory, "manifest.json").read_text(encoding="utf-8"))
    stops = Counter((entry["stop"], len(entry["seeds"])) for entry in manifest["scenarios"])
    out.write(f"runs={manifest['run_count']} scenarios={len(manifest['scenarios'])} "
              f"stops={dict(sorted(stops.items()))} primary={manifest['primary_metric']} "
              f"reference={manifest['reference_policy']['sf_policy']}/{manifest['reference_policy']['access']}\n")
    with Path(directory, "stats.csv").open(encoding="utf-8", newline="") as stream:
        rows = [row for row in csv.DictReader(stream) if row["primary"] == "1"]
    table = defaultdict(Counter)
    for row in rows:
        table[(row["sf_policy"], row["access"], row["comparison"])][verdict(row)] += 1
    for key in sorted(table):
        counts = table[key]
        out.write(f"  {key[0]}/{key[1]} vs {key[2]}: better={counts['better']} worse={counts['worse']} "
                  f"tie={counts['tie']}\n")


def contrast_block(directory, runs, labels, a, b, metric, out):
    rows = contrasts(runs, a, b, metric)
    lower = [r for r in rows if r["t_high"] < 0]
    higher = [r for r in rows if r["t_low"] > 0]
    out.write(f"  {a[0]}/{a[1]} - {b[0]}/{b[1]} on {metric}: scenarios={len(rows)} "
              f"lower={len(lower)} higher={len(higher)}\n")
    for r in sorted(rows, key=lambda r: label(labels.get(r["scenario_hash"], {}))):
        out.write(f"    {label(labels.get(r['scenario_hash'], {}))}: n={r['n']} a={r['mean_a']:.4g} "
                  f"b={r['mean_b']:.4g} d={r['difference']:.4g} [{r['t_low']:.4g}, {r['t_high']:.4g}]\n")


def refused(runs, labels, out):
    names = sorted({label(labels.get(r["scenario_hash"], {})) for r in runs if r.get("feasible") == "0"})
    out.write(f"  refused at start (feasible=0, scheduled policies): {names or 'none'}\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("root")
    args = parser.parse_args()
    out = sys.stdout
    for plan in PLANS:
        directory = Path(args.root, plan)
        if not directory.is_dir():
            out.write(f"== {plan}: missing\n")
            continue
        out.write(f"== {plan} (MODEL)\n")
        preregistered(directory, out)
        runs = load_runs(directory)
        labels = scenario_sweeps(directory)
        refused(runs, labels, out)
        policies = sorted({(r["sf_policy"], r["access"]) for r in runs})
        sf_policies = sorted({p[0] for p in policies})
        out.write(" FRESHNESS against ROTATION within each SF policy:\n")
        for sf in sf_policies:
            if (sf, "FRESHNESS") in policies and (sf, "ROTATION") in policies:
                contrast_block(directory, runs, labels, (sf, "FRESHNESS"), (sf, "ROTATION"), "aoi_norm_mean", out)
        if plan == "eval_scheduling":
            out.write(" FRESHNESS against the other baselines (LEGACY, ALOHA with FIXED_LINK):\n")
            for b in (("LEGACY", "MAX_NORM_AGE"), ("LEGACY", "EDF_DEADLINE"), ("LEGACY", "MAX_AGE")):
                contrast_block(directory, runs, labels, ("LEGACY", "FRESHNESS"), b, "aoi_norm_mean", out)
            contrast_block(directory, runs, labels, ("FIXED_LINK", "FRESHNESS"), ("FIXED_LINK", "ALOHA"),
                           "aoi_norm_mean", out)
            for metric in ("app_delivery_ratio", "deadline_miss_ratio", "frames_sent_per_h", "jain_norm_aoi",
                           "starved_clients", "client_tx_s_per_h_max"):
                contrast_block(directory, runs, labels, ("LEGACY", "FRESHNESS"), ("LEGACY", "ROTATION"), metric, out)
            contrast_block(directory, runs, labels, ("FIXED_LINK", "FRESHNESS"), ("FIXED_LINK", "ALOHA"),
                           "app_delivery_ratio", out)


if __name__ == "__main__":
    main()
