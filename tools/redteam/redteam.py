# SPDX-License-Identifier: GPL-3.0-only
"""Red team of the PRESENCE and SILENCE rules (iteration 089, MODEL): find the factory in which it fails.

    python tools/redteam/redteam.py ENGINE OUT.csv --seeds 9240-9244 [--only CELL|TEXT ...]
    python tools/redteam/redteam.py --report OUT.csv [--seeds 9245-9259] [--reference SILENCE] [--metric ...]

Seeds 9240 to 9244 find a case, 9245 to 9259 confirm it. A difference is the
paired change of the reference against another arm in percent (geometric mean over
seeds) with its 95 % t interval. No correction for the number of
cells: about one of 20 intervals that touch zero is wrong.
An arm name can carry engine options: SILENCE@F_UP=1.2,F_DOWN=1.2
"""
import argparse
import csv
import math
import os
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import subprocess
import tempfile

BASE = "hours=72 period_mix=two_class:60:900:0.2 blockage=temporary:0.25:900:25 power_detail=1"
WEEK = BASE.replace("hours=72", "hours=168")
DUTY = "profile=ID_920_923 tx_watchdog_reserve=1"
ON = "machine_power=1:0:10:14:0"
OLD = {16: "machine_power=3:0.5:10:14:60", 32: "machine_power=5:0.5:10:14:60", 64: "machine_power=8:0.5:10:14:60",
       128: "machine_power=12:0.5:10:14:60"}
ARMS = ("ROTATION", "FRESHNESS", "LRP_SKIP", "PRESENCE", "SILENCE", "SILENCE_ALONE")
# Student t, 0.975, for 5, 15 and 20 pairs.
T = {3: 4.303, 4: 3.182, 5: 2.776, 15: 2.145, 20: 2.093}


def cells():
    c = {}
    for n in (16, 64, 128):
        g = OLD[n].split("=")[1].split(":")[0]
        # 1. Shifts. The run starts on a Thursday, so it holds one weekend and one Monday.
        for off in (17, 23):
            c[f"1_shift{off}_{n}"] = f"{WEEK} clients={n} power_pattern=shift:{g}:1:7:{off}:60:300:3"
        c[f"1_shift17_half_{n}"] = f"{WEEK} clients={n} power_pattern=shift:{g}:0.5:7:17:60:300:3"
        # 2. Exact times.
        c[f"2_off2d_{n}"] = f"{WEEK} hours=336 clients={n} power_pattern=fixed:{g}:0.5:24:48:60"
        c[f"2_off7d_{n}"] = f"{WEEK} hours=504 clients={n} power_pattern=fixed:{g}:0.5:48:168:60"
        c[f"2_on10min_{n}"] = f"{BASE} clients={n} power_pattern=fixed:{g}:0.5:0.1667:0.8333:10"
        c[f"2_on30min_{n}"] = f"{BASE} clients={n} power_pattern=fixed:{g}:0.5:0.5:0.5:10"
        # 3. Short losses.
        for rate in (10, 50, 200):
            c[f"3_flap{rate}_{n}"] = f"{BASE} clients={n} power_pattern=flap:{g}:0.5:{rate}:10:120"
        # 5. Weak links: margin of SF7 in dB, SF9 control has 5 dB more.
        for margin in (-4, -5, -6):
            c[f"5_weak{margin}_{n}"] = (f"hours=168 power_detail=1 clients={n} {ON} rf=homogeneous:{margin} "
                                        "period_mix=log_uniform:900:3600")
        c[f"5_weak_mixed_{n}"] = f"{WEEK} clients={n} {OLD[n]} rf=sf_mix:0.5:0:0:0.5".replace("60:900:0.2", "60:3600:0.2")
        # 6. Change of the report rate, always relative to the first period.
        c[f"6_slower_on_{n}"] = f"{BASE} clients={n} {ON} rate_change=at:24,48:10:0.5"
        c[f"6_faster_on_{n}"] = f"{BASE} clients={n} {ON} rate_change=at:24,48:0.1:0.5"
        c[f"6_slower_ret_{n}"] = f"{BASE} clients={n} {OLD[n]} rate_change=return:10:1"
        c[f"6_faster_ret_{n}"] = f"{BASE} clients={n} {OLD[n]} rate_change=return:0.1:1"
        # 7. False groups.
        c[f"7_coincide_{n}"] = f"{BASE} clients={n} power_pattern=coincide:{n // 4}:0.5:10:14:60:60"
        c[f"7_coincide_1each_{n}"] = f"{BASE} clients={n} power_pattern=coincide:{n}:0.5:10:14:60:60"
        # 8. Gateway restart at 20:00 with half of the Clients off, and once a day at another time.
        c[f"8_restart_{n}"] = f"{WEEK} clients={n} power_pattern=shift:{g}:0.5:7:17:60:300:3 gateway_restarts=at:44,116,140"
        c[f"8_restart_often_{n}"] = (f"{WEEK} clients={n} power_pattern=shift:{g}:0.5:7:17:60:300:3 gateway_restarts=at:"
                                     + ",".join(str(h) for h in range(8, 168, 12)))
    # 4. Registered Clients that never had power.
    for present in (2, 8, 40):
        for n in (16, 64, 128):
            if present < n:
                c[f"4_ghost_{present}of{n}"] = f"{BASE} clients={n} {ON} ghost_clients={n - present}"
                c[f"4_ghost_{present}of{n}_duty"] = f"{WEEK} clients={n} {ON} ghost_clients={n - present} {DUTY}"
    c["4_ghost_40of128_machines"] = f"{BASE} clients=128 {OLD[16]} ghost_clients=88"
    # 9. Duty limit.
    for n in (8, 16, 24, 32, 48, 64):
        g = max(2, n // 6)
        c[f"9_duty_{n}"] = f"{WEEK} clients={n} machine_power={g}:0.5:10:14:60 {DUTY}"
        c[f"9_duty_on_{n}"] = f"{WEEK} clients={n} {ON} blockage=none {DUTY}"
    # Others: long loss of the signal, and the old cells for reference.
    for n in (16, 64, 128):
        c[f"0_old_{n}"] = f"{BASE} clients={n} {OLD[n]}"
        c[f"0_on_{n}"] = f"{BASE} clients={n} {ON}"
        c[f"11_signal30m_{n}"] = f"{BASE} clients={n} {ON} blockage=temporary:0.5:1800:25"
        c[f"11_signal10m_{n}"] = f"{BASE} clients={n} {ON} blockage=temporary:2:600:25"
        c[f"11_signal3h_{n}"] = f"{BASE} clients={n} {ON} blockage=temporary:0.1:10800:25"
    # a. The report rate that the filter reads from sequence numbers.
    for n in (16, 64, 128):
        slow = f"hours=336 power_detail=1 blockage=temporary:0.25:900:25 clients={n}"
        c[f"a_bursty_{n}"] = (f"{BASE} clients={n} {OLD[n]} traffic=bursty burst_rate_factor=20 burst_on_s=600 burst_off_s=7200")
        c[f"a_jump_{n}"] = f"{BASE} clients={n} {OLD[n]} sequence_jump=1:1000"
        c[f"a_1to6h_{n}"] = f"{slow} {OLD[n]} period_mix=log_uniform:3600:21600"
        c[f"a_1to6h_on_{n}"] = f"{slow} {ON} period_mix=log_uniform:3600:21600"
        c[f"a_mixed_1min_4h_{n}"] = f"{slow} {OLD[n]} period_mix=two_class:60:14400:0.5"
        c[f"a_mixed_1min_4h_flap_{n}"] = (f"{slow} hours=168 power_pattern=flap:{n // 8}:0.5:10:10:120 "
                                          "period_mix=two_class:60:14400:0.5")
        # b. What the Client does over a loss of power.
        c[f"b_keep_{n}"] = f"{BASE} clients={n} {OLD[n]} keep_sample=1"
        # The firmware's durable queue: oldest first, the record number restarts at each boot.
        c[f"b_fifo_{n}"] = f"{BASE} clients={n} {OLD[n]} keep_sample=1 queue_depth=8"
        c[f"b_fifo_on_{n}"] = f"{BASE} clients={n} {ON} keep_sample=1 queue_depth=8"
        c[f"b_delay_{n}"] = f"{BASE} clients={n} {OLD[n]} boot_delay=30:120"
        c[f"b_keep_delay_{n}"] = f"{BASE} clients={n} {OLD[n]} keep_sample=1 boot_delay=30:120"
        # c. Half of the Clients lose 25 dB, or 8 dB, for hours, then the link is good again.
        c[f"c_blocked6h_{n}"] = f"{BASE} clients={n} {ON} blockage=prolonged:20:6:0.5:25"
        c[f"c_faded6h_{n}"] = f"{BASE} clients={n} {ON} rf=homogeneous:3 blockage=prolonged:20:6:0.5:8"
        c[f"c_very_weak_{n}"] = f"{WEEK} clients={n} {OLD[n]} rf=homogeneous:-6"
    return {name: dict(pair.split("=", 1) for pair in text.split()) for name, text in c.items()}


CELLS = cells()


def run(engine, name, arm, seed):
    policy, _, options = arm.partition("@")
    env = {k: v for k, v in os.environ.items() if not k.startswith("P_")}
    env.update(pair.split("=") for pair in options.split(",") if pair)
    with tempfile.TemporaryDirectory(prefix="redteam-") as work:
        path = Path(work) / "scenario.txt"
        path.write_text("".join(f"{k}={v}\n" for k, v in CELLS[name].items()))
        subprocess.run([engine, "--scenario", str(path), "--sf-policy", "LEGACY", "--access", policy, "--seed", str(seed),
                        "--out", work], check=True, env=env)
        with open(Path(work) / "power.csv", newline="") as file:
            row = next(csv.DictReader(file))
        with open(Path(work) / "run.csv", newline="") as file:
            extra = next(csv.DictReader(file))
        with open(Path(work) / "power_clients.csv", newline="") as file:
            clients = [r for r in csv.DictReader(file) if r["powered_age_s"]]
        periods = [float(r["period_s"]) for r in clients]
        middle = math.sqrt(min(periods) * max(periods))
        ages = [float(r["powered_age_s"]) for r in clients]
        for key, part in (("fast", [a for a, t in zip(ages, periods) if t < middle]),
                          ("slow", [a for a, t in zip(ages, periods) if t >= middle])):
            extra[key + "_age_s"] = sum(part) / len(part) if part else ""
        extra["ages"] = " ".join(f"{a:.5g}" for a in ages)
        return {"cell": name, "arm": arm, "seed": seed, **row,
                **{k: extra[k] for k in ("frames_sent_per_h", "frames_deferred_per_h", "gw_tx_s_per_h", "feasible", "fast_age_s", "slow_age_s", "ages")}}


def seeds(text):
    first, _, last = text.partition("-")
    return range(int(first), int(last or first) + 1)


def paired(x, y):
    """Mean change in percent (geometric mean of the ratios of the seeds) and its 95 % interval."""
    d = [math.log(a / b) for a, b in zip(x, y) if a > 0 and b > 0]
    n = len(d)
    if n < len(x) or n not in T:
        return float("nan"), float("nan"), float("nan")
    mean = sum(d) / n
    half = T[n] * (sum((v - mean) ** 2 for v in d) / (n - 1) / n) ** 0.5
    return tuple(100 * (math.exp(v) - 1) for v in (mean, mean - half, mean + half))


def report(path, chosen, only, reference, metrics, worse=False):
    rows = {}
    with open(path, newline="") as file:
        for r in csv.DictReader(file):
            if int(r["seed"]) in chosen:
                rows.setdefault(r["cell"], {}).setdefault(r["arm"], {})[int(r["seed"])] = r
    if "older" in metrics:
        print("\nolder: share of Clients in percent that are older than with the arm, and the 95th percentile of the age ratio")
        for name, arms in rows.items():
            line = f"{name:26}"
            for a in arms:
                if (only and not any(t in name for t in only)) or a == reference or reference not in arms:
                    continue
                ratio = sorted(float(x) / float(y) for seed, r in arms[reference].items()
                               for x, y in zip(r["ages"].split(), arms[a][seed]["ages"].split()))
                line += f" {a}={100 * sum(r > 1 for r in ratio) / len(ratio):.0f}% p95 {ratio[int(0.95 * len(ratio))]:.2f}"
            if "=" in line:
                print(line)
    for metric in [m for m in metrics if m != "older"]:
        print(f"\n{metric}: mean, then change of {reference} in percent with 95 % interval. * worse, + better")
        for name, arms in rows.items():
            if only and not any(t in name for t in only):
                continue
            values = {a: [float(r[metric] or "nan") for _, r in sorted(v.items())] for a, v in arms.items()}
            line = f"{name:26}"
            for a, v in values.items():
                line += f" {a.replace('PRESENCE', 'P').replace('SILENCE', 'S').replace('ROTATION', 'Rot').replace('FRESHNESS', 'Fr').replace('LRP_SKIP', 'LRP')}={sum(v) / len(v):.4g}"
                if a != reference:
                    change, low, high = paired(values[reference], v)
                    line += f"[{change:+.1f} {low:+.1f}..{high:+.1f}{'*' if low > 0 else '+' if high < 0 else ''}]"
            if "*" in line or not worse:
                print(line)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("engine", nargs="?")
    p.add_argument("out", nargs="?")
    p.add_argument("--report")
    p.add_argument("--seeds", type=seeds, default=seeds("9240-9244"))
    p.add_argument("--only", nargs="+", default=[])
    p.add_argument("--arms", nargs="+", default=ARMS)
    p.add_argument("--reference", default="SILENCE")
    p.add_argument("--metric", nargs="+", default=["powered_age_norm"])
    p.add_argument("--worse", action="store_true", help="print only the cells with a case against the reference")
    a = p.parse_args()
    if a.report:
        return report(a.report, a.seeds, a.only, a.reference, a.metric, a.worse)
    if not set(a.seeds) <= set(range(9240, 9260)):
        raise SystemExit("seeds 9240 to 9259 only")
    names = [n for n in CELLS if not a.only or n in a.only or (not any(t in CELLS for t in a.only) and any(t in n for t in a.only))]
    if not names:
        raise SystemExit("no cell matches")
    jobs = [(a.engine, n, arm, s) for n in names for arm in a.arms for s in a.seeds]
    with ThreadPoolExecutor(2) as pool, open(a.out, "w", newline="") as file:
        writer = None
        for row in pool.map(lambda job: run(*job), jobs):
            writer = writer or csv.DictWriter(file, row, lineterminator="\n")
            if row["cell"] and not file.tell():
                writer.writeheader()
            writer.writerow(row)
            file.flush()


if __name__ == "__main__":
    main()
