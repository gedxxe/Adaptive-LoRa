# SPDX-License-Identifier: GPL-3.0-only
"""Print the tables of the research report from the retained runs.

    python -m tools.experiments.report_tables

It reads run rows and statistics in logs/test and runs no model. Differences are Freshness
Mode minus Rotation Mode, paired by seed, with two-sided 95 % Student t intervals. Counts
"lower" and "higher" are scenarios whose interval excludes zero. "Holm" adjusts the Wilcoxon
signed-rank tests over the scenarios of one table. The groups by regime and the counts of
distinct scenarios were chosen after the runs.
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
GRID = LOGS / "iteration-087-slot-times-raw.csv.gz"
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


def grid():
    """48 scenarios with fixed SFs: {scenario: {(policy, seed): row}}."""
    runs = {}
    for r in read(GRID):
        if r["handoff"] == "FRESH":
            runs.setdefault((int(r["clients"]), r["profile"], r["traffic"], r["sf_mix"]), {})[r["policy"], int(r["seed"])] = r
    return runs


def column(run, policy, metric, seeds):
    return [float(run[policy, s][metric]) for s in seeds]


def paired(run, a, b, metric, seeds):
    return [x - y for x, y in zip(column(run, a, metric, seeds), column(run, b, metric, seeds))]


def grid_tables(out):
    runs, seeds = grid(), range(1, 21)
    out.append(f"== RQ1 and RQ2, fixed SF, {len(runs)} scenarios, 20 seeds (MODEL, slot times)")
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
    for label, member in REGIMES:
        part = [run for k, run in runs.items() if member(k)]
        gains = [gain[k] for k in runs if member(k)]
        for a, b in (("FRESHNESS", "FR_UNIFORM"), ("FR_UNIFORM", "ROTATION")):
            out.append(f"{label}: {a} - {b} " + count([sign(*mean_interval(paired(run, a, b, "mean_norm_age", seeds))) for run in part]))
        out.append(f"{label}: gain over Rotation Mode {min(gains):.1f} to {max(gains):.1f} %, median {statistics.median(gains):.1f} %")
    out.append("== RQ2, longest time between two polls of a Client, any run (Rotation Mode, Freshness Mode, bound)")
    for clients in (16, 64, 128):
        for sf in ("SF7", "MIXED"):
            part = [run for k, run in runs.items() if (k[0], k[3]) == (clients, sf)]
            duty = [run for k, run in runs.items() if (k[0], k[1], k[3]) == (clients, "ID_920_923", sf)]
            top = lambda chosen, policy, metric: max(max(column(run, policy, metric, seeds)) for run in chosen)
            out.append(f"{clients} Clients, {sf}: {top(part, 'ROTATION', 'max_gap_turns'):.0f}, {top(part, 'FRESHNESS', 'max_gap_turns'):.0f}, "
                       f"{top(part, 'FRESHNESS', 'bound_turns'):.0f} sent frames; at 1 % duty "
                       f"{top(duty, 'ROTATION', 'max_gap_s') / 3600:.1f} h, {top(duty, 'FRESHNESS', 'max_gap_s') / 3600:.1f} h")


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
            out.append(f"{metric}: {len(table)} scenarios, {len({(round(r['mean_a'], 4), round(r['mean_b'], 4)) for r in table})} with different means, "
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
    adaptive_tables(out)
    other_tables(out)
    return "\n".join(out) + "\n"


if __name__ == "__main__":
    print(report(), end="")
