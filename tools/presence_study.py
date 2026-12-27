# SPDX-License-Identifier: GPL-3.0-only
"""Held-out check of the PRESENCE selection rule (iteration 089, MODEL).

    python tools/presence_study.py ENGINE OUT.csv --part a   (or b, c)
    python tools/presence_study.py --report a.csv b.csv c.csv

Written and committed before any run with these seeds. The rule and its
parameters were chosen with seeds 1 to 4 on the cells marked "seen". They are
fixed now: suspect 0.2, gone 0.05, hint 0.5, answer cap 0.95, mean on and off
time 12 h, revisit bound 2 sweeps, SF10 slot at every second probe.

Seeds 8900 to 8919, 20 pairs. Outcome: mean normalized age while a Client has
power, from its last sample or its last power-on. Two-sided Wilcoxon
signed-rank tests over paired seeds with one Holm correction over all tests
below. Every cell is reported.

V1 PRESENCE is younger than ROTATION in every cell.
V2 With all Clients powered and no blockage, the mean age of PRESENCE is at
   most 2 % above that of FRESHNESS.
V3 PRESENCE is younger than FRESHNESS in every cell with machine power.
V4 PRESENCE is younger than FRESHNESS_SILENT_LIMIT in every such cell.
V5 The group hint shortens the mean time from power-on to the first delivery
   (PRESENCE against PRESENCE_NO_GROUP) where Clients share machines.
V6 That time is not longer with PRESENCE than with ROTATION.
"""
import argparse
import csv
import math
import os
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import subprocess
import tempfile

BASE = {"hours": "72", "period_mix": "two_class:60:900:0.2", "live_metrics": "1", "blockage": "temporary:0.25:900:25"}
DUTY = {"hours": "168", "profile": "ID_920_923", "tx_watchdog_reserve": "1"}
HEALTHY = {"blockage": "none", "machine_power": "1:0:10:14:0"}


def cell(clients, power=None, **extra):
    return {**BASE, "clients": str(clients), **({"machine_power": power} if power else {}), **extra}


# machine_power = groups : share of the Clients : mean hours on : mean hours off : boot spread in s
CELLS = {
    "a": {
        "16_all_on": cell(16, **HEALTHY), "64_all_on": cell(64, **HEALTHY), "128_all_on": cell(128, **HEALTHY),
        "16_off14h": cell(16, "3:0.5:10:14:60"), "64_off14h": cell(64, "8:0.5:10:14:60"),
        "64_off4h": cell(64, "8:0.5:8:4:60"), "64_off24h": cell(64, "8:0.5:24:24:60"),
    },
    "b": {
        "128_off14h": cell(128, "12:0.5:10:14:60"), "64_quarter": cell(64, "4:0.25:10:14:60"),
        "64_no_groups": cell(64, "32:0.5:10:14:60"), "64_most": cell(64, "8:0.8:10:14:60"),
        "64_signal_only": cell(64, "1:0:10:14:0", blockage="temporary:0.5:1800:25"),
        "64_weak": cell(64, "8:0.5:10:14:60", rf="sf_mix:0.5:0:0:0.5"),
    },
    "c": {
        "64_bursts": cell(64, "8:0.5:10:14:60", loss="gilbert:0.02:0.2:20"),
        "64_poisson": cell(64, "8:0.5:10:14:60", traffic="poisson"),
        "64_mixed_periods": cell(64, "8:0.5:10:14:60", period_mix="log_uniform:60:3600"),
        "16_duty": cell(16, "3:0.5:10:14:60", **DUTY), "64_duty": cell(64, "8:0.5:10:14:60", **DUTY),
    },
}
SEEN = {"16_all_on", "64_all_on", "128_all_on", "16_off14h", "64_off14h", "128_off14h", "64_signal_only", "64_weak",
        "16_duty", "64_duty"}
ARMS = ("ROTATION", "FRESHNESS", "LRP_SKIP", "FRESHNESS_SILENT_LIMIT", "PRESENCE_NO_GROUP", "PRESENCE", "MW_PERIOD")
SEEDS = range(8900, 8920)


def run(engine, name, scenario, arm, seed):
    with tempfile.TemporaryDirectory(prefix="presence-") as work:
        path = Path(work) / "scenario.txt"
        path.write_text("".join(f"{k}={v}\n" for k, v in scenario.items()))
        env = {k: v for k, v in os.environ.items() if not k.startswith("P_")}
        subprocess.run([engine, "--scenario", str(path), "--sf-policy", "LEGACY", "--access", arm, "--seed", str(seed),
                        "--out", work], check=True, env=env)
        with open(Path(work) / "power.csv", newline="") as file:
            return {"cell": name, "arm": arm, "seed": seed, **next(csv.DictReader(file))}


def signed_rank(d):
    """Exact two-sided p of the Wilcoxon signed-rank test, midranks for ties."""
    d = sorted((x for x in d if x), key=abs)
    ranks, i = [], 0
    while i < len(d):
        j = i
        while j < len(d) and abs(d[j]) == abs(d[i]):
            j += 1
        ranks += [i + j + 1] * (j - i)  # Twice the midrank.
        i = j
    total = sum(ranks)
    ways = [1] + [0] * total
    for r in ranks:
        for s in range(total, r - 1, -1):
            ways[s] += ways[s - r]
    plus = sum(r for r, x in zip(ranks, d) if x > 0)
    return min(1.0, 2 * sum(ways[: min(plus, total - plus) + 1]) / 2 ** len(d)) if d else 1.0


def report(paths):
    rows = {}
    for path in paths:
        with open(path, newline="") as file:
            for r in csv.DictReader(file):
                rows.setdefault((r["cell"], r["arm"]), {})[r["seed"]] = r
    names = [n for part in CELLS.values() for n in part if (n, "PRESENCE") in rows]

    def values(name, arm, metric):
        return [float(r[metric]) for _, r in sorted(rows[name, arm].items())]

    def pair(name, a, b, metric):
        x, y = values(name, a, metric), values(name, b, metric)
        return 100 * (sum(x) / sum(y) - 1), signed_rank([p - q for p, q in zip(x, y)])

    age, delay, tests = "powered_age_norm", "return_delay_mean_s", []
    for n in names:
        machine = values(n, "ROTATION", "returns") != [0.0] * len(SEEDS)
        tests.append(("V1", n, *pair(n, "PRESENCE", "ROTATION", age)))
        if n.endswith("all_on"):
            tests.append(("V2", n, *pair(n, "PRESENCE", "FRESHNESS", age)))
        if machine:
            tests.append(("V3", n, *pair(n, "PRESENCE", "FRESHNESS", age)))
            tests.append(("V4", n, *pair(n, "PRESENCE", "FRESHNESS_SILENT_LIMIT", age)))
            if n != "64_no_groups":
                tests.append(("V5", n, *pair(n, "PRESENCE", "PRESENCE_NO_GROUP", delay)))
            tests.append(("V6", n, *pair(n, "PRESENCE", "ROTATION", delay)))
    adjusted, high = {}, 0.0
    for k, i in enumerate(sorted(range(len(tests)), key=lambda i: tests[i][3])):
        high = max(high, min(1.0, (len(tests) - k) * tests[i][3]))
        adjusted[i] = high
    print(f"{'mean age':18}" + "".join(f"{a[-12:]:>13}" for a in ARMS))
    for n in names:
        print(f"{n:18}" + "".join(f"{sum(values(n, a, age)) / len(SEEDS):13.3f}" for a in ARMS))
    print(f"\n{'mean return s':18}" + "".join(f"{a[-12:]:>13}" for a in ARMS))
    for n in names:
        if values(n, "ROTATION", "returns") != [0.0] * len(SEEDS):
            print(f"{n:18}" + "".join(f"{sum(values(n, a, delay)) / len(SEEDS):13.0f}" for a in ARMS))
    print(f"\n{'':4}{'cell':18}{'change %':>9}{'p Holm':>10}  verdict")
    for i, (h, n, change, _) in sorted(enumerate(tests), key=lambda t: t[1][0]):
        p = adjusted[i]
        if h == "V2":
            held = change <= 2
        elif h == "V6":
            held = not (p < 0.05 and change > 0)
        else:
            held = p < 0.05 and change < 0
        print(f"{h:4}{n:18}{change:9.1f}{p:10.2g}  {'holds' if held else 'REJECTED'}{'' if n in SEEN else '  (new cell)'}")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("engine", nargs="?")
    parser.add_argument("out", nargs="?")
    parser.add_argument("--part", choices=CELLS)
    parser.add_argument("--jobs", type=int, default=2)
    parser.add_argument("--report", nargs="+")
    args = parser.parse_args()
    if args.report:
        return report(args.report)
    jobs = [(args.engine, n, s, a, seed) for n, s in CELLS[args.part].items() for a in ARMS for seed in SEEDS]
    with ThreadPoolExecutor(args.jobs) as pool:
        rows = list(pool.map(lambda job: run(*job), jobs))
    with open(args.out, "w", newline="") as file:
        writer = csv.DictWriter(file, rows[0], lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)


if __name__ == "__main__":
    main()
