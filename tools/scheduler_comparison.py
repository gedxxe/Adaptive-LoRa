# SPDX-License-Identifier: GPL-3.0-only
"""Compare Rotation Mode with Freshness Mode: closed forms against one model grid.

    python tools/scheduler_comparison.py            writes the plot data and prints the report
    python tools/scheduler_comparison.py --check    stops when the plot data differs

The runs are those of tools/freshness_model.py with the corrected airtime accounting
(MODEL, iteration 087, ERR-164): every packet is charged to the duty budget at its slot
time. They feed every number of the figures. The closed forms are ANALYTICAL. They read the Client periods and link margins of each run, which this
script draws again from the seed, and the poll rate that the run reached. No parameter is
fitted. docs/research/README.md states the formulas.
"""
import argparse
import csv
import gzip
from functools import lru_cache
import math
from pathlib import Path
import statistics
import sys

ROOT = Path(__file__).resolve().parents[1]
RAW = ROOT / "logs/test/iteration-087-slot-times-raw.csv.gz"
VERSION = "iteration 087 (ERR-164)"
DATA = ROOT / "docs/research/figures/scheduler-comparison-data.tex"
SEEDS = range(1, 21)
T95 = 2.093  # Two-sided 95 % Student t quantile, 19 degrees of freedom.

# Channel of tools/freshness_model.cpp: decode thresholds of SF7 to SF10 in dB, logistic
# width, share of packets lost to overlap without and with an interference burst, and the
# two transition probabilities of the burst chain.
THRESHOLD = (-7.5, -10.0, -12.5, -15.0)
WIDTH = 0.75
OVERLAP = (0.03, 0.65)
BURST_STAY, BURST_START = 0.82, 0.035
BURST = BURST_START / (BURST_START + 1 - BURST_STAY)
SHADOW = [(x / 10, math.exp(-(x / 10) ** 2 / 2)) for x in range(-35, 36)]
SHADOW_SUM = sum(w for _, w in SHADOW)
# Assumed time from the start of a frame to the end of an accepted DATA packet. First attempts of the
# model end after 4.6 to 5.7 s, retries later.
FRAME_DELAY_S = 5.0

MASK = (1 << 64) - 1


def mix(x):
    x = (x + 0x9E3779B97F4A7C15) & MASK
    x = ((x ^ (x >> 30)) * 0xBF58476D1CE4E5B9) & MASK
    x = ((x ^ (x >> 27)) * 0x94D049BB133111EB) & MASK
    return x ^ (x >> 31)


class Stream:
    """Random stream of the C++ model."""

    def __init__(self, a, b=0, c=0):
        self.state = mix(mix(mix(a) ^ b) ^ c)

    def next(self):
        self.state = (self.state + 0x9E3779B97F4A7C15) & MASK
        return mix(self.state)

    def unit(self):
        return (self.next() >> 11) / 9007199254740992.0


def network(seed, clients, traffic, sf_mix):
    """(period in s, DATA SF, mean SNR in dB) of each Client, as network() of the C++ model draws them."""
    rng = Stream(seed, 0xC0FFEE, clients)
    fast = max(1, clients // 5)
    nodes = []
    for i in range(clients):
        if traffic == "HOMOGENEOUS":
            period = 300.0
        elif traffic == "TWO_CLASS":
            period = 60.0 if i < fast else 900.0
        else:
            period = math.exp(math.log(60) + rng.unit() * math.log(60))
        rng.unit()  # Phase.
        sf = 7
        if sf_mix == "MIXED":
            u = rng.unit()
            sf = 7 if u < 0.4 else 8 if u < 0.7 else 9 if u < 0.9 else 10
        snr = THRESHOLD[sf - 7] + 2 + 4 * rng.unit()
        rng.next()  # Payload length.
        nodes.append((period, sf, snr))
    return nodes


@lru_cache(None)
def poll_success(sf, snr):
    """(Request received, DATA accepted) for one poll of a Client that holds a sample."""
    request = data = 0.0
    for burst, share in ((0, 1 - BURST), (1, BURST)):
        for shadow, w in SHADOW:
            def heard(s):
                return (1 - OVERLAP[burst]) / (1 + math.exp((THRESHOLD[s - 7] - snr - shadow) / WIDTH))
            control, first = heard(9), heard(sf)
            asked = control * heard(max(9, sf))
            w *= share / SHADOW_SUM
            request += w * asked
            data += w * asked * control * (1 - (1 - first) * (1 - control * first) ** 3)
    return request, data


def rotation_age(nodes, polls_per_s, sample_age):
    """Mean normalized age when each Client is polled at equal intervals."""
    interval = len(nodes) / polls_per_s
    return statistics.fmean(sample_age + (FRAME_DELAY_S + interval * (1 / poll_success(sf, snr)[1] - 0.5)) / period
                            for period, sf, snr in nodes)


def reference_age(nodes, polls_per_s, sample_age):
    """The same with known periods, evenly spaced deliveries and the best split of the polls."""
    root = sum(math.sqrt(1 / (poll_success(sf, snr)[1] * period)) for period, sf, snr in nodes)
    delay = FRAME_DELAY_S * sum(1 / period for period, _, _ in nodes) / len(nodes)
    return sample_age + delay + root * root / (2 * len(nodes) * polls_per_s)


def learned_load(load, request):
    """Arrivals per poll interval that the estimator reports, in the mean, for a true load."""
    return -math.log(1 - request * (1 - math.exp(-load)))


def scenarios(raw=RAW):
    """One row for each of the 48 scenarios with the corrected queue."""
    runs = {}
    opener = gzip.open if raw.suffix == ".gz" else open
    with opener(raw, "rt", encoding="utf-8", newline="") as file:
        for r in csv.DictReader(file):
            if r["handoff"] == "FRESH":
                key = (int(r["clients"]), r["profile"], r["traffic"], r["sf_mix"])
                runs.setdefault(key, {})[int(r["seed"]), r["policy"]] = r
    out = []
    for key, run in sorted(runs.items(), key=lambda item: (item[0][1] == "ID_920_923", item[0])):
        clients, profile, traffic, sf_mix = key
        sample_age = 1.0 if traffic == "POISSON" else 0.5
        col = lambda policy, name: [float(run[s, policy][name]) for s in SEEDS]
        mean = lambda policy: statistics.fmean(col(policy, "mean_norm_age"))
        closed, best, even, split, load, request = [], [], [], [], [], []
        for s in SEEDS:
            nodes = network(s, clients, traffic, sf_mix)
            offered = 3600 * sum(1 / period for period, _, _ in nodes)
            assert abs(offered - float(run[s, "ROTATION"]["offered_per_h"])) < 0.006, (key, s)
            rotation_polls = float(run[s, "ROTATION"]["polls_per_h"]) / 3600
            closed.append(rotation_age(nodes, rotation_polls, sample_age))
            best.append(reference_age(nodes, float(run[s, "FRESHNESS"]["polls_per_h"]) / 3600, sample_age))
            even.append(statistics.fmean(1 / (2 - poll_success(sf, snr)[1]) for _, sf, snr in nodes))
            split.append(sum(period ** -0.5 for period, _, _ in nodes) ** 2 /
                         (len(nodes) * sum(1 / period for period, _, _ in nodes)))
            request.append(statistics.fmean(poll_success(sf, snr)[0] for _, sf, snr in nodes))
            load.append(offered / 3600 / rotation_polls)
        rotation, freshness, uniform = mean("ROTATION"), mean("FRESHNESS"), mean("FR_UNIFORM")
        paired = [f - r for f, r in zip(col("FRESHNESS", "mean_norm_age"), col("ROTATION", "mean_norm_age"))]
        weight = [100 * (u - f) / rotation
                  for u, f in zip(col("FR_UNIFORM", "mean_norm_age"), col("FRESHNESS", "mean_norm_age"))]
        half = lambda values: T95 * statistics.stdev(values) / math.sqrt(len(values))
        out.append({
            "clients": clients, "duty": int(profile == "ID_920_923"), "traffic": traffic, "sf": sf_mix,
            "load": statistics.fmean(load), "rotation": rotation, "closed": statistics.fmean(closed),
            "freshness": freshness, "reference": statistics.fmean(best), "ratio": freshness / rotation,
            "ratio_ci": half(paired) / rotation, "even": statistics.fmean(even), "split": statistics.fmean(split),
            "request": statistics.fmean(request), "productive": statistics.fmean(col("ROTATION", "productive_share")),
            "weight": statistics.fmean(weight), "weight_ci": half(weight), "uniform": uniform,
            "worst_ratio": statistics.fmean(col("FRESHNESS", "max_norm_age")) / statistics.fmean(col("ROTATION", "max_norm_age")),
            "polls": statistics.fmean(col("FRESHNESS", "polls_per_h")) / statistics.fmean(col("ROTATION", "polls_per_h")),
            "gap_rotation": max(col("ROTATION", "max_gap_turns")), "gap_freshness": max(col("FRESHNESS", "max_gap_turns")),
            "frames": (min(col("FRESHNESS", "frames_per_h")), max(col("FRESHNESS", "frames_per_h"))),
            "gap_h": {p: max(col(p, "max_gap_s")) / 3600 for p in ("ROTATION", "FRESHNESS")},
            "sweep": max(col("ROTATION", "sweep_frames")), "bound": max(col("FRESHNESS", "bound_turns")),
        })
    return out


def table(name, columns, rows):
    lines = [" ".join(columns)] + [" ".join(f"{v:.4f}" if isinstance(v, float) else str(v) for v in row) for row in rows]
    return f"\\pgfplotstableread{{\n" + "\n".join(lines) + f"\n}}\\{name}\n"


def plot_data(rows):
    text = ("% Written by tools/scheduler_comparison.py. Do not edit.\n"
            f"% Model version: {VERSION}, {RAW.relative_to(ROOT).as_posix()}\n")
    for duty, suffix in ((0, "Free"), (1, "Duty")):
        part = [r for r in rows if r["duty"] == duty]
        text += table("Closed" + suffix, ("rotation", "closed"), [(r["rotation"], r["closed"]) for r in part])
        text += table("Ratio" + suffix, ("load", "ratio", "ci"), [(r["load"], r["ratio"], r["ratio_ci"]) for r in part])
        text += table("Weight" + suffix, ("load", "gain", "ci"), [(r["load"], r["weight"], r["weight_ci"]) for r in part])
    gaps = []
    for clients in (16, 64, 128):
        part = [r for r in rows if r["clients"] == clients and r["sf"] == "SF7"]
        gaps.append((clients, max(r["gap_rotation"] for r in part), max(r["gap_freshness"] for r in part),
                     max(r["bound"] for r in part), max(r["sweep"] for r in part)))
    text += table("Gaps", ("clients", "rotation", "freshness", "bound", "sweep"), [tuple(int(v) for v in g) for g in gaps])
    request = statistics.fmean(r["request"] for r in rows if r["sf"] == "SF7")
    curve = [(10 ** (e / 20), learned_load(10 ** (e / 20), request)) for e in range(-20, 41)]
    return text + table("Learned", ("load", "learned"), curve) + f"\\newcommand{{\\LearnedLimit}}{{{-math.log(1 - request):.4f}}}\n"


def report(rows):
    out = ["Closed forms are ANALYTICAL. Ages are MODEL results, 20 seeds for each scenario.",
           f"{'scenario':38s} {'load':>6s} {'ROT':>7s} {'closed':>7s} {'err %':>6s} {'FRESH':>7s} {'ref':>7s} "
           f"{'gain %':>6s} {'even %':>6s} {'weight':>6s} {'polls':>6s} {'worst':>6s}"]
    for r in rows:
        name = f"{r['clients']} {'1 % duty' if r['duty'] else 'no duty'} {r['traffic']} {r['sf']}"
        out.append(f"{name:38s} {r['load']:6.2f} {r['rotation']:7.3f} {r['closed']:7.3f} "
                   f"{100 * (r['closed'] / r['rotation'] - 1):+6.1f} {r['freshness']:7.3f} {r['reference']:7.3f} "
                   f"{100 * (1 - r['ratio']):6.1f} {100 * (1 - r['even']):6.1f} {r['weight']:+6.1f} {r['polls']:6.3f} {r['worst_ratio']:6.3f}")
    for duty in (0, 1):
        errors = [100 * (r["closed"] / r["rotation"] - 1) for r in rows if r["duty"] == duty]
        out.append(f"closed form, {'1 % duty' if duty else 'no duty rule'}: median |error| {statistics.median(map(abs, errors)):.1f} %, "
                   f"range {min(errors):+.1f} to {max(errors):+.1f} %")
    errors = [abs(100 * (r["closed"] / r["rotation"] - 1)) for r in rows]
    out.append(f"closed form, all: median |error| {statistics.median(errors):.1f} %")
    out.append(f"lower mean age with FRESHNESS: {sum(r['ratio'] < 1 for r in rows)} of {len(rows)}, "
               f"interval below 1: {sum(r['ratio'] + r['ratio_ci'] < 1 for r in rows)}, above 1: {sum(r['ratio'] - r['ratio_ci'] > 1 for r in rows)}")
    out.append(f"older worst Client with FRESHNESS: {sum(r['worst_ratio'] > 1 for r in rows)} of {len(rows)}")
    for label, chosen in (("no duty rule, unequal periods", [r for r in rows if not r["duty"] and r["traffic"] != "HOMOGENEOUS"]),
                          ("no duty rule, equal periods", [r for r in rows if not r["duty"] and r["traffic"] == "HOMOGENEOUS"]),
                          ("1 % duty, 16 Clients", [r for r in rows if r["duty"] and r["clients"] == 16]),
                          ("1 % duty, 64 and 128 Clients", [r for r in rows if r["duty"] and r["clients"] > 16])):
        gain, weight = [100 * (1 - r["ratio"]) for r in chosen], [r["weight"] for r in chosen]
        out.append(f"{label}: {len(chosen)} scenarios, load {min(r['load'] for r in chosen):.1f} to {max(r['load'] for r in chosen):.1f}, "
                   f"gain {min(gain):.1f} to {max(gain):.1f} %, demand weight {min(weight):+.1f} to {max(weight):+.1f} points")
        factor = lambda name: f"{abs(100 * (1 - max(r[name] for r in chosen))):.1f} to {abs(100 * (1 - min(r[name] for r in chosen))):.1f} %"
        versus = [100 * (1 - r["reference"] / r["rotation"]) for r in chosen]
        below = [100 * (1 - r["reference"] / r["freshness"]) for r in chosen]
        out.append(f"{label}: even spacing {factor('even')}, demand split {factor('split')}, reference {min(versus):.1f} to "
                   f"{max(versus):.1f} % below ROTATION and {min(below):+.1f} to {max(below):+.1f} % below FRESHNESS")
    known = [100 * (1 - r["reference"] / r["freshness"]) for r in rows
             if r["duty"] and r["clients"] > 16 and r["traffic"] != "HOMOGENEOUS"]
    out.append(f"1 % duty, 64 and 128 Clients, unequal periods: reference with known periods {min(known):.1f} to {max(known):.1f} % below FRESHNESS")
    sweeps = [r for r in rows if r["duty"] and r["clients"] == 128 and r["sf"] == "SF7"]
    low, high = min(r["frames"][0] for r in sweeps), max(r["frames"][1] for r in sweeps)
    gap = {p: max(r["gap_h"][p] for r in sweeps) for p in ("ROTATION", "FRESHNESS")}
    out.append(f"1 % duty, 128 Clients, SF7: {low:.1f} to {high:.1f} sent frames per hour, longest gap "
               f"{gap['ROTATION']:.1f} h with ROTATION and {gap['FRESHNESS']:.1f} h with FRESHNESS")
    for clients in (16, 64, 128):
        part = [r for r in rows if r["clients"] == clients and r["sf"] == "SF7"]
        out.append(f"{clients} Clients, SF7: longest gap {max(r['gap_rotation'] for r in part):.0f} sent frames with ROTATION and "
                   f"{max(r['gap_freshness'] for r in part):.0f} with FRESHNESS, bound {max(r['bound'] for r in part):.0f}")
    heavy = [r for r in rows if r["duty"] and r["clients"] > 16]
    out.append(f"1 % duty, 64 and 128 Clients: interval of the demand weight below 0 in "
               f"{sum(r['weight'] + r['weight_ci'] < 0 for r in heavy)} of {len(heavy)}, above 0 in "
               f"{sum(r['weight'] - r['weight_ci'] > 0 for r in heavy)}")
    for sf in ("SF7", "MIXED"):
        part = [r for r in rows if r["sf"] == sf]
        full = [r for r in part if r["duty"] and r["clients"] > 16]
        out.append(f"{sf}: even spacing alone {min(100 * (1 - r['even']) for r in part):.1f} to {max(100 * (1 - r['even']) for r in part):.1f} %, "
                   f"Request success {statistics.fmean(r['request'] for r in part):.3f}, productive share at 1 % duty with 64 and 128 Clients "
                   f"{min(r['productive'] for r in full):.3f} to {max(r['productive'] for r in full):.3f}, "
                   f"polls {min(r['polls'] for r in part):.3f} to {max(r['polls'] for r in part):.3f} times ROTATION")
    return "\n".join(out) + "\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--check", action="store_true", help="stop when the plot data is out of date")
    parser.add_argument("--raw", type=Path, help="report on another raw grid and leave the plot data as it is")
    args = parser.parse_args()
    if args.raw:
        sys.stdout.write(report(scenarios(args.raw)))
        return
    rows = scenarios()
    text = plot_data(rows)
    if args.check:
        if not DATA.exists() or DATA.read_text(encoding="utf-8") != text:
            sys.exit(f"{DATA.relative_to(ROOT).as_posix()} is out of date: run python tools/scheduler_comparison.py")
        return
    DATA.write_text(text, encoding="utf-8", newline="\n")
    sys.stdout.write(report(rows))


if __name__ == "__main__":
    main()
