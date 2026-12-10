# SPDX-License-Identifier: GPL-3.0-only
"""Render sweep contrasts, per-Client ECDFs and primary-metric regret as SVG."""

import argparse
from collections import defaultdict
import csv
import json
import math
from pathlib import Path
import statistics

from .config import CLIENT_METRICS, EVIDENCE_CLASSES


def _read(path):
    # A per-Client distribution can contain thousands of distinct values.
    csv.field_size_limit(max(csv.field_size_limit(), 4_000_000))
    with path.open(encoding="utf-8", newline="") as source:
        return list(csv.DictReader(source))


def _policy(row):
    return row["sf_policy"], row["access"]


def _panels(plt, groups):
    columns = min(len(groups), 2)
    rows = math.ceil(len(groups) / columns)
    figure, axes = plt.subplots(rows, columns, squeeze=False, figsize=(7.5 * columns, 4.5 * rows),
                                layout="constrained")
    for axis in list(axes.flat)[len(groups):]:
        axis.set_visible(False)
    return figure, zip(axes.flat, groups)


def _save(plt, figure, output, filename, title):
    figure.suptitle(title)
    figure.savefig(output / filename, format="svg", metadata={"Date": None})
    plt.close(figure)


def _plot_sweeps(plt, rows, output, evidence, metric):
    factors = defaultdict(lambda: defaultdict(list))
    for row in rows:
        if row["metric"] != metric or row["comparison"] == "additional":
            continue
        group = row["plot_group"]
        if (group == row["sf_policy"] and group != row["reference_sf_policy"]
                or group == row["access"] and group != row["reference_access"]):
            continue
        for factor, level in json.loads(row["sweeps"]).items():
            factors[factor][group].append((level, row))
    for factor, by_group in factors.items():
        figure, panels = _panels(plt, by_group)
        for axis, group in panels:
            levels = {}
            comparisons = defaultdict(dict)
            for membership, row in by_group[group]:
                index = membership["order"]
                levels[index] = membership["level"]
                label = "/".join(_policy(row)) + " vs " + row["reference_sf_policy"] + "/" + row["reference_access"]
                comparisons[label][index] = row
            positions = sorted(levels)
            for label, by_level in comparisons.items():
                means = [float(by_level.get(index, {}).get("mean_difference") or "nan") for index in positions]
                line, = axis.plot(positions, means, marker="o", label=label)
                interval = [i for i in positions if by_level.get(i, {}).get("t_half_width")]
                axis.errorbar(interval, [float(by_level[i]["mean_difference"]) for i in interval],
                              yerr=[float(by_level[i]["t_half_width"]) for i in interval],
                              fmt="none", color=line.get_color(), capsize=2)
            axis.axhline(0, color="0.65", linewidth=0.8)
            axis.set_xticks(positions, [levels[i] for i in positions], rotation=20, ha="right")
            axis.set_ylabel("Candidate − reference")
            if group:
                axis.set_title(f"{evidence} · {group}")
            axis.legend(fontsize="x-small", loc="best")
        title = f"{evidence} · {factor} · paired {metric} with 95% t intervals"
        _save(plt, figure, output, f"sweep-{factor}.svg", title)


def _plot_ecdfs(plt, rows, output, evidence):
    distributions = defaultdict(lambda: defaultdict(list))
    for row in rows:
        if row["metric"] in CLIENT_METRICS and row["client_ecdf"]:
            key = row["scenario_id"], row["metric"]
            distributions[key][row["plot_group"]].append(row)
    for (scenario, metric), by_group in distributions.items():
        figure, panels = _panels(plt, by_group)
        for axis, group in panels:
            for row in by_group[group]:
                support = json.loads(row["client_ecdf"])
                x, y = [support[0][0]], [0.0]
                seen = 0
                for value, count in support:
                    seen += count
                    x.append(value)
                    y.append(seen / int(row["client_count"]))
                axis.step(x, y, where="post", label="/".join(_policy(row)))
            axis.set_xlabel(metric)
            axis.set_ylabel("Cumulative share of Client-seed observations")
            axis.set_ylim(0, 1.02)
            if group:
                axis.set_title(f"{evidence} · {group}")
            axis.legend(fontsize="x-small", loc="best")
        _save(plt, figure, output, f"ecdf-{scenario}-{metric}.svg",
              f"{evidence} · {metric} · scenario {scenario[:12]}")


def regret_rows(primary):
    by_scenario = defaultdict(dict)
    regret = {_policy(row): [] for row in primary}
    for row in primary:
        if row["mean"] and row["available_count"] == row["seed_count"]:
            by_scenario[row["scenario_id"]][_policy(row)] = float(row["mean"])
    direction = primary[0]["direction"]
    for values in by_scenario.values():
        if values.keys() != regret.keys():
            continue
        best = (min if direction == "lower" else max)(values.values())
        for policy, value in values.items():
            if best or value == best:
                regret[policy].append(100 * abs(value - best) / abs(best) if best else 0.0)
    return [(sf, access, len(values),
             f"{statistics.median(values):.2f}" if values else "N/A",
             f"{max(values):.2f}" if values else "N/A")
            for (sf, access), values in regret.items()]


def plot(directory, output, plt):
    aggregates = _read(directory / "aggregate.csv")
    statistics_rows = _read(directory / "stats.csv")
    if not aggregates:
        raise ValueError("aggregate.csv has no data")
    evidence = aggregates[0]["evidence"]
    context = (evidence, aggregates[0]["purpose"], aggregates[0]["experiment"])
    if evidence not in EVIDENCE_CLASSES or any(
        (row["evidence"], row["purpose"], row["experiment"]) != context
        for rows in (aggregates, statistics_rows) for row in rows
    ):
        raise ValueError("aggregate.csv and stats.csv must describe one experiment and evidence class")
    primary = [row for row in aggregates if row["primary"] == "1"]
    if not primary or len({(row["metric"], row["direction"]) for row in primary}) != 1:
        raise ValueError("aggregate.csv must name one primary metric and direction")
    metric = primary[0]["metric"]
    output.mkdir(parents=True, exist_ok=True)
    plt.rcParams["svg.hashsalt"] = "adaptive-lora-experiments"
    _plot_sweeps(plt, statistics_rows, output, evidence, metric)
    _plot_ecdfs(plt, aggregates, output, evidence)

    regret = regret_rows(primary)
    figure, axis = plt.subplots(figsize=(9, max(2.8, 0.26 * len(regret) + 1.3)), layout="constrained")
    axis.set_axis_off()
    table = axis.table(cellText=regret, colLabels=("SF policy", "Access", "Scenarios", "Median (%)", "Max (%)"),
                       cellLoc="left", colLoc="left", loc="center", bbox=(0, 0, 1, 1))
    table.auto_set_font_size(False)
    table.set_fontsize(9)
    _save(plt, figure, output, "regret.svg", f"{evidence} · {metric} regret against the best policy per scenario")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path, help="directory containing aggregate.csv and stats.csv")
    parser.add_argument("--out", type=Path, required=True)
    args = parser.parse_args()
    try:
        import matplotlib
        matplotlib.use("Agg")
        from matplotlib import pyplot as plt
    except ImportError:
        print("matplotlib is unavailable. Run the plotter with the system Python that has matplotlib.")
        return
    try:
        plot(args.directory, args.out, plt)
    except (OSError, ValueError, KeyError) as error:
        parser.exit(1, f"error: {error}\n")


if __name__ == "__main__":
    main()
