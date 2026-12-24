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


# The look of the other figures of this repository: Times text, white background, thin
# black axes. svg.fonttype keeps the text as text, so the file does not depend on a font.
STYLE = {
    "svg.hashsalt": "adaptive-lora-experiments", "svg.fonttype": "none",
    "font.family": "serif", "font.serif": ["Times New Roman", "Liberation Serif", "Nimbus Roman", "STIXGeneral"],
    "mathtext.fontset": "stix", "font.size": 11, "axes.titlesize": 11, "axes.labelsize": 11,
    "legend.fontsize": 10, "xtick.labelsize": 10, "ytick.labelsize": 10,
    "axes.linewidth": 0.7, "xtick.major.width": 0.7, "ytick.major.width": 0.7,
    "xtick.direction": "in", "ytick.direction": "in", "axes.grid": False, "legend.frameon": False,
}
# One colour for a family of policies and one marker for each member, so the figure also
# works in black and white. A policy keeps its mark in every figure.
_FAMILIES = (
    ("#1f64b5", ("FRESHNESS", "FR_COST", "FR_NO_LEARN", "FR_UNIFORM", "FR_NO_REVISIT", "FR_NO_GUARD")),
    ("#b9501c", ("MAX_AGE", "EDF_DEADLINE", "MAX_NORM_AGE")),
    ("#12784f", ("ALOHA",)),
    ("#1f64b5", ("FIXED_SF7", "FIXED_SF8", "FIXED_SF9", "FIXED_SF10")),
    ("#b9501c", ("MARGIN_EWMA", "MARGIN_KALMAN")),
    ("#12784f", ("FIXED_LINK", "LEGACY")),
)
_MARKS = {name: {"color": color, "marker": "osD^vP"[index], "markerfacecolor": "white" if index % 2 else color}
          for color, names in _FAMILIES for index, name in enumerate(names)}
_DASHES = dict(zip("osD^vP", ("-", (0, (5, 2)), (0, (1, 1.5)), (0, (5, 2, 1, 2)), (0, (8, 2)), (0, (3, 1, 1, 1)))))
METRICS = {"aoi_norm_mean": "mean normalized age"}


def _label(policy, group):
    """The part of the policy that differs inside the panel."""
    return policy[1] if policy[0] == group else policy[0] if policy[1] == group else "/".join(policy)


def _mark(policy, group):
    return {**_MARKS.get(_label(policy, group), {"color": "#111111", "marker": "o", "markerfacecolor": "white"}),
            "markersize": 5, "markeredgewidth": 1}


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
    figure, axes = plt.subplots(rows, columns, squeeze=False, layout="constrained",
                                figsize=(5.2 * columns if columns > 1 else 7, 3.3 * rows + 0.9))
    for axis in list(axes.flat)[len(groups):]:
        axis.set_visible(False)
    return figure, zip(axes.flat, groups)


def _legend(figure):
    """One legend above the panels: a policy has the same mark in each of them."""
    entries = {}
    for axis in figure.axes:
        for handle, label in zip(*axis.get_legend_handles_labels()):
            entries.setdefault(label, handle)
    figure.legend(entries.values(), entries, loc="outside upper center", ncols=min(len(entries), 5))


def _save(plt, figure, output, filename, caption):
    figure.supxlabel(caption, fontsize=11)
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
        for number, (axis, group) in enumerate(panels):
            levels = {}
            comparisons = defaultdict(dict)
            for membership, row in by_group[group]:
                index = membership["order"]
                levels[index] = membership["level"]
                comparisons[_policy(row), (row["reference_sf_policy"], row["reference_access"])][index] = row
            positions = sorted(levels)
            references = {reference for _, reference in comparisons}
            step = 0.72 / max(len(comparisons), 4)
            for place, ((policy, reference), by_level) in enumerate(comparisons.items()):
                # The levels are categories, so no line joins them. Each policy has its own
                # place beside the tick, so the intervals do not cover each other.
                known = [i for i in positions if by_level.get(i, {}).get("mean_difference")]
                shift = (place - (len(comparisons) - 1) / 2) * step
                label = _label(policy, group) + (" vs " + "/".join(reference) if len(references) > 1 else "")
                axis.errorbar([positions.index(i) + shift for i in known],
                              [float(by_level[i]["mean_difference"]) for i in known],
                              yerr=[float(by_level[i]["t_half_width"] or "nan") for i in known],
                              linestyle="none", capsize=2, elinewidth=0.9, label=label, **_mark(policy, group))
            axis.axhline(0, color="0.55", linewidth=0.7, linestyle=(0, (4, 3)), zorder=0)
            # A crossed level reads "clients=16 / profile=US_FCC_15_249".
            parts = [[part.partition("=") for part in levels[i].split(" / ")] for i in positions]
            crossed = all(equals for part in parts for _, equals, _ in part)
            axis.set_xticks(range(len(positions)), ["\n".join(value for *_, value in part) for part in parts]
                            if crossed else [levels[i] for i in positions])
            axis.set_xlabel(" and ".join(name for name, *_ in parts[0]) if crossed else factor)
            axis.set_xlim(-0.5, len(positions) - 0.5)
            axis.set_ylabel("Difference in " + METRICS.get(metric, metric))
            against = _label(references.pop(), group) if len(references) == 1 else "in the legend"
            axis.set_title((f"({chr(97 + number)}) " if len(by_group) > 1 else "")
                           + (f"{group}, " if group else "") + f"reference {against}")
        _legend(figure)
        side = "below" if row["direction"] == "lower" else "above"
        _save(plt, figure, output, f"sweep-{factor}.svg",
              f"{evidence}. Mean difference paired by seed, with 95 % t interval.\n"
              f"A point {side} zero means that the policy is better than its reference.")


def _plot_ecdfs(plt, rows, output, evidence):
    distributions = defaultdict(lambda: defaultdict(list))
    for row in rows:
        if row["metric"] in CLIENT_METRICS and row["client_ecdf"]:
            key = row["scenario_id"], row["metric"]
            distributions[key][row["plot_group"]].append(row)
    for (scenario, metric), by_group in distributions.items():
        figure, panels = _panels(plt, by_group)
        for number, (axis, group) in enumerate(panels):
            for row in by_group[group]:
                support = json.loads(row["client_ecdf"])
                x, y = [support[0][0]], [0.0]
                seen = 0
                for value, count in support:
                    seen += count
                    x.append(value)
                    y.append(seen / int(row["client_count"]))
                mark = _mark(_policy(row), group)
                axis.step(x, y, where="post", label=_label(_policy(row), group), color=mark["color"],
                          linewidth=1.1, linestyle=_DASHES[mark["marker"]])
            axis.set_xlabel(metric)
            axis.set_ylabel("Cumulative share")
            axis.set_ylim(0, 1.02)
            if group:
                axis.set_title(f"({chr(97 + number)}) {group}" if len(by_group) > 1 else group)
        _legend(figure)
        _save(plt, figure, output, f"ecdf-{scenario}-{metric}.svg",
              f"{evidence}. Distribution over all Client and seed pairs, scenario {scenario[:12]}.")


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


def _plot_regret(plt, regret, output, evidence, metric):
    figure, axis = plt.subplots(figsize=(7, 0.24 * len(regret) + 1.1), layout="constrained")
    axis.set_axis_off()
    axis.set_xlim(0, 1)
    axis.set_ylim(len(regret) + 0.3, -1.3)
    columns = ((0.02, "left"), (0.33, "left"), (0.62, "right"), (0.8, "right"), (0.98, "right"))
    for line, cells in enumerate((("SF policy", "Access rule", "Scenarios", "Median (%)", "Maximum (%)"), *regret), -1):
        for (x, side), cell in zip(columns, cells):
            axis.text(x, line + 0.5, cell, ha=side, va="center", weight="bold" if line < 0 else "normal")
    for line, weight in ((-1.1, 1.1), (0, 0.7), (len(regret) + 0.1, 1.1)):
        axis.plot((0, 1), (line, line), color="#111111", linewidth=weight)
    _save(plt, figure, output, "regret.svg",
          f"{evidence}. Distance of the {METRICS.get(metric, metric)} from the best policy of each scenario.")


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
    with plt.rc_context(STYLE):
        _plot_sweeps(plt, statistics_rows, output, evidence, metric)
        _plot_ecdfs(plt, aggregates, output, evidence)
        _plot_regret(plt, regret_rows(primary), output, evidence, metric)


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
