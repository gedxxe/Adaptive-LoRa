# SPDX-License-Identifier: GPL-3.0-only
"""Print the tables of the research report from the retained runs.

    python -m tools.experiments.report_tables

It reads run rows and statistics in logs/test and runs no model. Differences are Freshness
Mode minus Rotation Mode, paired by seed, with two-sided 95 % Student t intervals. Counts
"lower" and "higher" are configured scenarios whose interval excludes zero. "Holm" adjusts the Wilcoxon
signed-rank tests over the scenarios of one table. The groups by regime were chosen after
the runs. A second count merges scenarios whose per-seed values of both modes agree within EQUAL.
"""
import csv
import gzip
import json
from pathlib import Path
import statistics

from .config import load_config
from .contrasts import contrasts, fnv1a64
from .stats import holm_bonferroni, mean_interval, wilcoxon_signed_rank

ROOT = Path(__file__).resolve().parents[2]
LOGS = ROOT / "logs/test"
GRID = LOGS / "iteration-088-grid-grant-runs.csv.gz"  # Repeat of the 058, 087 and 088 grids with the Grant rule of the firmware (ERR-169).
LONG = LOGS / "iteration-088-grid-grant-steady-runs.csv.gz"
MODES = ("LEGACY", "FRESHNESS"), ("LEGACY", "ROTATION")
EQUAL = 1e-9  # In normalized age or ratio.
REGIMES = (
    ("no duty rule, unequal periods", lambda k: k[1] == "US_FCC_15_249" and k[2] != "HOMOGENEOUS"),
    ("no duty rule, equal periods", lambda k: k[1] == "US_FCC_15_249" and k[2] == "HOMOGENEOUS"),
    ("1 % duty, 16 Clients", lambda k: k[1] == "ID_920_923" and k[0] == 16),
    ("1 % duty, 64 and 128 Clients", lambda k: k[1] == "ID_920_923" and k[0] > 16),
)


def read(path):
    opener = gzip.open if path.suffix == ".gz" else open
    with opener(path, "rt", encoding="utf-8", newline="") as stream:
        return list(csv.DictReader(stream))


def sign(mean, half):
    return "lower" if mean + half < 0 else "higher" if mean - half > 0 else "open"


def count(signs):
    return f"lower {signs.count('lower')}, higher {signs.count('higher')}, interval includes 0 in {signs.count('open')}"


def grid(path=GRID, handoff="FRESH"):
    """Scenarios with fixed SFs: {scenario: {(policy, seed): row}}, 48 with the FRESH handoff."""
    runs = {}
    for r in read(path):
        if r["handoff"] == handoff:
            runs.setdefault((int(r["clients"]), r["profile"], r["traffic"], r["sf_mix"]), {})[r["policy"], int(r["seed"])] = r
    return runs


def column(run, policy, metric, seeds):
    return [float(run[policy, s][metric]) for s in seeds]


def merged(rows, a, b, metric):
    """Number of scenarios after scenarios with equal values in every seed count once."""
    values = {}
    for r in rows:
        if (r["sf_policy"], r["access"]) in (a, b) and r["feasible"] != "0" and r[metric]:
            values.setdefault(r["scenario_hash"], {})[r["access"], r["seed"]] = float(r[metric])
    kept = []
    for v in values.values():
        if not any(k.keys() == v.keys() and all(abs(k[x] - v[x]) <= EQUAL for x in v) for k in kept):
            kept.append(v)
    return len(kept)


def paired(run, a, b, metric, seeds):
    return [x - y for x, y in zip(column(run, a, metric, seeds), column(run, b, metric, seeds))]


def grid_tables(out):
    runs, seeds = grid(), range(1, 21)
    out.append(f"== RQ1 and RQ2, fixed SF, {len(runs)} scenarios, 20 seeds, 2 s TX watchdog headroom (MODEL, iteration 088)")
    out.append("clients,profile,traffic,sf_mix,rotation,freshness,difference,low,high,gain_percent,d_z,holm_p")
    differences = {k: paired(run, "FRESHNESS", "ROTATION", "mean_norm_age", seeds) for k, run in runs.items()}
    holm = dict(zip(differences, holm_bonferroni([wilcoxon_signed_rank(d)[0] for d in differences.values()])))
    gain = {}
    for k in sorted(runs, key=lambda k: (k[1] == "ID_920_923", k)):
        rotation = statistics.fmean(column(runs[k], "ROTATION", "mean_norm_age", seeds))
        mean, half = mean_interval(differences[k])
        gain[k] = -100 * mean / rotation
        out.append(f"{k[0]},{k[1]},{k[2]},{k[3]},{rotation:.3f},{rotation + mean:.3f},{mean:.3f},{mean - half:.3f},"
                   f"{mean + half:.3f},{gain[k]:.1f},{mean / statistics.stdev(differences[k]):.2f},{holm[k]:.2g}")
    for label, chosen in (("seeds 1-20", seeds), ("seeds 11-20", range(11, 21))):
        for metric in ("mean_norm_age", "mean_over_2T", "max_norm_age", "max_gap_s", "client_tx_s_per_h", "gateway_tx_s_per_h"):
            out.append(f"{metric}, {label}: " + count([sign(*mean_interval(paired(run, "FRESHNESS", "ROTATION", metric, chosen)))
                                                      for run in runs.values()]))
    adjusted = [differences[k] for k in runs if holm[k] < 0.05]
    out.append(f"mean_norm_age, Holm p < 0.05: lower {sum(statistics.fmean(d) < 0 for d in adjusted)}, "
               f"higher {sum(statistics.fmean(d) > 0 for d in adjusted)}")
    out.append("== RQ3, demand weight: Freshness Mode minus FR_UNIFORM, and FR_UNIFORM minus Rotation Mode")
    weight = {k: paired(run, "FRESHNESS", "FR_UNIFORM", "mean_norm_age", seeds) for k, run in runs.items()}
    weight_p = dict(zip(weight, holm_bonferroni([wilcoxon_signed_rank(d)[0] for d in weight.values()])))
    for label, member in REGIMES:
        part = [run for k, run in runs.items() if member(k)]
        kept = [statistics.fmean(weight[k]) for k in runs if member(k) and weight_p[k] < 0.05]
        points = [-100 * statistics.fmean(weight[k]) / statistics.fmean(column(runs[k], "ROTATION", "mean_norm_age", seeds))
                  for k in runs if member(k)]
        out.append(f"{label}: weight, Holm over 48 scenarios: lowers the age in {sum(x < 0 for x in kept)}, raises it in {sum(x > 0 for x in kept)}; "
                   f"effect {min(points):+.1f} to {max(points):+.1f} points of the Rotation Mode age")
        gains = [gain[k] for k in runs if member(k)]
        for a, b in (("FRESHNESS", "FR_UNIFORM"), ("FR_UNIFORM", "ROTATION")):
            out.append(f"{label}: {a} - {b} " + count([sign(*mean_interval(paired(run, a, b, "mean_norm_age", seeds))) for run in part]))
        for policy in ("ROTATION", "FRESHNESS"):
            ages = [statistics.fmean(column(run, policy, "mean_norm_age", seeds)) for run in part]
            over = [column(run, policy, "mean_over_2T", seeds) for run in part]
            out.append(f"{label}: {policy} age {min(ages):.3f} to {max(ages):.3f}; time above twice the period, least scenario mean "
                       f"{100 * min(map(statistics.fmean, over)):.1f} %, least run {100 * min(map(min, over)):.1f} %")
        out.append(f"{label}: gain over Rotation Mode {min(gains):.1f} to {max(gains):.1f} %, median {statistics.median(gains):.1f} %")
    out.append("== RQ2, longest wait for a poll in any run, first and open wait included (Rotation Mode, Freshness Mode, largest bound R + N - 1)")
    waits = ("max_gap_s", "first_poll_max_s", "open_gap_max_s")
    for clients in (16, 64, 128):
        for sf in ("SF7", "MIXED"):
            part = [run for k, run in runs.items() if (k[0], k[3]) == (clients, sf)]
            duty = [run for k, run in runs.items() if (k[0], k[1], k[3]) == (clients, "ID_920_923", sf)]
            top = lambda chosen, policy, *metrics: max(max(column(run, policy, m, seeds)) for run in chosen for m in metrics)
            out.append(f"{clients} Clients, {sf}: {top(part, 'ROTATION', 'max_gap_all_turns'):.0f}, {top(part, 'FRESHNESS', 'max_gap_all_turns'):.0f}, "
                       f"{top(part, 'FRESHNESS', 'max_bound_turns'):.0f} sent frames; at 1 % duty "
                       f"{top(duty, 'ROTATION', *waits) / 3600:.1f} h, {top(duty, 'FRESHNESS', *waits) / 3600:.1f} h")
    fresh = [run["FRESHNESS", s] for run in runs.values() for s in seeds]
    ratio = max(int(r["max_gap_all_turns"]) / int(r["max_bound_turns"]) for r in fresh)
    out.append(f"Freshness Mode: runs above their bound {sum(int(r['max_gap_all_turns']) > int(r['max_bound_turns']) for r in fresh)} of {len(fresh)}, largest wait / bound {ratio:.3f}")
    turn = [(int(run["ROTATION", s]["max_gap_all_turns"]), int(run["ROTATION", s]["max_sweep_frames"]), k[0]) for k, run in runs.items() for s in seeds]
    out.append(f"Rotation Mode: runs with a wait above the largest sweep W {sum(g > w for g, w, _ in turn)}, above N {sum(g > n for g, _, n in turn)} of {len(turn)}")
    for policy in ("ROTATION", "FRESHNESS"):
        for label, member in REGIMES:
            late = [float(run[policy, s]["late_first_delivery"]) for k, run in runs.items() if member(k) for s in seeds]
            out.append(f"{policy}, {label}: Clients without a delivery in the warm-up, any run {max(late):.0f}")


def replacement_tables(out):
    out.append("== Replacement of an uncommitted sample (ERR-109): age with it minus age without it, 64 Clients, mixed SFs (MODEL, iteration 088)")
    runs, seeds = grid(), range(1, 21)
    for k, old in grid(handoff="ONE_BEHIND").items():
        for policy in ("ROTATION", "FRESHNESS"):
            before = column(old, policy, "mean_norm_age", seeds)
            after = column(runs[k], policy, "mean_norm_age", seeds)
            mean, half = mean_interval([a - b for a, b in zip(after, before)])
            out.append(f"{k[1]},{k[2]},{policy}: {statistics.fmean(before):.3f}, {statistics.fmean(after):.3f}, "
                       f"{mean:.3f} [{mean - half:.3f}, {mean + half:.3f}], {100 * mean / statistics.fmean(before):.1f} %")


def bins(rows, policy):
    return [statistics.fmean(float(r[f"age_bin_{i}"]) for r in rows if r["policy"] == policy) for i in range(1, 9)]


def steady_tables(out):
    """Age in eight equal parts of the measured time, 1 % duty, and the same scenarios with twice the length."""
    out.append("== Finite window, 1 % duty: mean normalized age in eight equal parts of the measured time, 20 seeds (MODEL, iteration 088)")
    out.append("Slope: last two parts minus first two parts, percent of the mean, with the interval over seeds.")
    long = grid(LONG)
    for name, runs, chosen in (("168 h", grid(), None), ("336 h", long, set(long))):
        for k, run in sorted(runs.items()):
            if k[1] != "ID_920_923" or k[0] != 128:
                continue
            for policy in ("ROTATION", "FRESHNESS"):
                rows = [run[policy, s] for s in range(1, 21)]
                mean = statistics.fmean(float(r["mean_norm_age"]) for r in rows)
                slope, half = mean_interval([50 / mean * sum(float(r[f"age_bin_{i}"]) * w for i, w in ((1, -1), (2, -1), (7, 1), (8, 1))) for r in rows])
                out.append(f"{name}, {k[0]} {k[2]} {k[3]} {policy}: mean {mean:.2f}; " + " ".join(f"{b:.1f}" for b in bins(rows, policy))
                           + f"; slope {slope:+.1f} [{slope - half:.1f}, {slope + half:.1f}] %")
        if chosen:
            for k in sorted(chosen):
                d = paired(runs[k], "FRESHNESS", "ROTATION", "mean_norm_age", range(1, 21))
                mean, half = mean_interval(d)
                out.append(f"{name}, {k[0]} {k[2]} {k[3]}: Freshness Mode minus Rotation Mode {mean:.2f} [{mean - half:.2f}, {mean + half:.2f}], "
                           f"{100 * mean / statistics.fmean(column(runs[k], 'ROTATION', 'mean_norm_age', range(1, 21))):.1f} %")


def rule_tables(out):
    """All eight rules: a repeat of the iteration 058 grid on the corrected model, not a registered study."""
    runs, seeds = grid(), range(1, 21)
    out.append("== RQ1 and RQ3, the other rules against Freshness Mode, fixed SF, 20 seeds (MODEL, iteration 088)")
    out.append("Difference: rule minus Freshness Mode. Holm covers 48 scenarios and six rules. Change in percent of the Freshness Mode age.")
    rules = ("MAX_AGE", "FR_NO_LEARN", "FR_COST", "FR_UNIFORM", "FR_NO_REVISIT", "FR_NO_GUARD")
    differences = {(rule, k): paired(run, rule, "FRESHNESS", "mean_norm_age", seeds) for rule in rules for k, run in runs.items()}
    holm = dict(zip(differences, holm_bonferroni([wilcoxon_signed_rank(d)[0] for d in differences.values()])))
    for rule in rules:
        for label, member in REGIMES:
            part = [k for k in runs if member(k)]
            change = [100 * statistics.fmean(differences[rule, k]) / statistics.fmean(column(runs[k], "FRESHNESS", "mean_norm_age", seeds))
                      for k in part]
            adjusted = [statistics.fmean(differences[rule, k]) for k in part if holm[rule, k] < 0.05]
            out.append(f"{rule}, {label}: " + count([sign(*mean_interval(differences[rule, k])) for k in part])
                       + f"; mean lower in {sum(c < 0 for c in change)} of {len(part)}; Holm lower {sum(a < 0 for a in adjusted)}, higher {sum(a > 0 for a in adjusted)}"
                       + f"; change {min(change):+.1f} to {max(change):+.1f} %, median {statistics.median(change):+.1f} %")
            out.append(f"{rule} - ROTATION, {label}: "
                       + count([sign(*mean_interval(paired(runs[k], rule, "ROTATION", "mean_norm_age", seeds))) for k in part]))
    for metric in ("max_norm_age", "max_gap_s", "client_tx_s_per_h"):
        for label, member in REGIMES:
            out.append(f"MAX_AGE - FRESHNESS, {metric}, {label}: "
                       + count([sign(*mean_interval(paired(run, "MAX_AGE", "FRESHNESS", metric, seeds))) for k, run in runs.items() if member(k)]))


def adaptive_tables(out):
    for plan in ("eval_scheduling", "eval_sf_policy", "eval_robustness", "validation"):
        rows = read(LOGS / f"iteration-066-experiments/{plan}-runs.csv.gz")
        config = load_config(ROOT / f"tools/experiments/configs/{plan}.json")
        names = {fnv1a64(s.text.encode()): "; ".join(f"{k}={v['level']}" for k, v in s.sweeps.items()) for s in config.scenarios}
        out.append(f"== RQ1 and RQ2, adaptive SF (LEGACY), {plan} (MODEL, iteration 066)")
        for metric in ("aoi_norm_mean", "app_delivery_ratio", "gap_max_s", "client_tx_s_per_h_mean", "gw_tx_s_per_h"):
            table = contrasts(rows, ("LEGACY", "FRESHNESS"), ("LEGACY", "ROTATION"), metric)
            half = lambda r: (r["t_high"] - r["t_low"]) / 2
            relative = [100 * r["difference"] / r["mean_b"] for r in table]
            out.append(f"{metric}: {len(table)} scenarios, {merged(rows, *MODES, metric)} after merging equal ones, "
                       + count([sign(r["difference"], half(r)) for r in table])
                       + f"; change {min(relative):.1f} to {max(relative):.1f} %, median {statistics.median(relative):.1f} %")
        if plan == "eval_scheduling":
            rotation = {r["scenario_hash"]: r["mean_b"] for r in contrasts(rows, ("LEGACY", "FRESHNESS"), ("LEGACY", "ROTATION"), "aoi_norm_mean")}
            out.append("== RQ3, demand weight with adaptive SF: Freshness Mode minus FR_UNIFORM, percent of the Rotation Mode age")
            for r in contrasts(rows, ("LEGACY", "FRESHNESS"), ("LEGACY", "FR_UNIFORM"), "aoi_norm_mean"):
                scale = 100 / rotation[r["scenario_hash"]]
                out.append(f"{r['difference'] * scale:+.1f} [{r['t_low'] * scale:.1f}, {r['t_high'] * scale:.1f}] {names[r['scenario_hash']]}")


def other_tables(out):
    out.append("== RQ1 and RQ2, production state machines (HOST_SM, iteration 066): Rotation Mode, Freshness Mode, difference [interval]")
    for r in read(LOGS / "iteration-066-host-summary.csv"):
        if r["metric"] in ("aoi_norm_mean", "app_delivery_ratio", "client_tx_s_mean", "gateway_tx_s"):
            out.append(f"{r['scenario']},{r['metric']}: {float(r['rotation_mean']):.3f}, {float(r['freshness_mean']):.3f}, "
                       f"{float(r['paired_mean']):.3f} [{float(r['paired_low']):.3f}, {float(r['paired_high']):.3f}]")
    for iteration in ("073", "076"):
        out.append(f"== 1 % duty, iteration {iteration} (MODEL): Rotation Mode, Freshness Mode, difference, t interval, bootstrap interval, Holm p")
        for r in read(LOGS / f"iteration-{iteration}-model-stats.csv"):
            if r["metric"] in ("aoi_norm_mean", "gap_max_s", "starved_clients"):
                name = "; ".join(f"{k}={v['level']}" for k, v in json.loads(r["sweeps"]).items()
                                 if k != "population" and k != "phase")
                value = lambda key: float(r[key])
                out.append(f"{name},{r['metric']}: {value('reference_mean'):.2f}, {value('candidate_mean'):.2f}, {value('mean_difference'):.2f}, "
                           f"[{value('t_low'):.2f}, {value('t_high'):.2f}], [{value('bootstrap_low'):.2f}, {value('bootstrap_high'):.2f}], {value('holm_p'):.3f}")


def report():
    out = []
    grid_tables(out)
    rule_tables(out)
    steady_tables(out)
    replacement_tables(out)
    adaptive_tables(out)
    other_tables(out)
    return "\n".join(out) + "\n"


if __name__ == "__main__":
    print(report(), end="")
