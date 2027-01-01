# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Recompute the tables of the plan 9 record from its saved evaluation rows. It runs no engine."""

import argparse
import hashlib
import json
import os
import sys
from pathlib import Path

if __package__ in (None, ""):
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from tools import v11_unseen_study as study
from tools.queue_judgement import check_record
from tools.wire_v11_comparison import read_rows

LOGS = Path(__file__).resolve().parents[1] / "logs/test"
RECORD = LOGS / "iteration-095-plan-9.md"
ROWS = LOGS / "iteration-095-plan-9-rows.csv.gz"
SETTINGS = LOGS / "iteration-095-plan-9-settings.json"
TUNING = LOGS / "iteration-095-plan-9-tuning.csv.gz"
SETS = {"joint": "20 joint cells", "joint_below_1pct": "10 cells below 1 %", "joint_at_least_1pct": "10 cells from 1 %"}
QUEUES = {0: "Newest only", 8: "Eight records"}
ARMS = {"v11": "v11", "v10": "v10", "dense": "calendar"}
LABELS = {
    "age": "Age", "worst10": "Oldest 10 %", "worst50": "Oldest half", "best50": "Youngest half",
    "delivery_share": "Share delivered", "delivery_age_s": "Age at delivery", "over_two_periods": "Time above two periods",
}


def check_files(record, files=(ROWS, SETTINGS, TUNING)):
    """The tables are rounded, so they cannot show each changed value. The record names the content of its files."""
    for path in files:
        digest = hashlib.sha256(path.read_bytes()).hexdigest()
        if f"| [{path.name}]({path.name}) | `{digest}` |" not in record:
            raise ValueError(f"{path.name} is not the file that the record names (SHA-256 {digest})")


def records(rows):
    """The rows with the keys of the study. An undefined age at delivery is saved as None."""
    found = {}
    for row in rows:
        key = row["cell"], int(row["depth"]), row["arm"], int(row["seed"])
        if key in found:
            raise ValueError(f"Duplicate run: {key}")
        found[key] = {"values": {name: None if row[name] == "None" else float(row[name]) for name in study.METRICS}}
    return found


def table(head, lines):
    return "\n".join(f"| {' | '.join(line)} |" for line in (head, ["---"] * len(head), *lines))


def effect(entry):
    if entry["estimate"] is None:
        return "undefined"
    digits = 3 if entry["effect"] == "ratio" else 1
    primary = (entry.get("subset"), entry["depth"], entry["baseline"], entry.get("metric")) == study.PRIMARY
    return "{:.{d}f} [{:.{d}f}, {:.{d}f}]{}".format(entry["estimate"], *entry["interval"], " (headline, not adjusted)" if primary else "", d=digits)


def means(entries, metric):
    digits = 1 if metric in ("delivery_share", "over_two_periods", "delivery_age_s") else 2
    values = [entries[arm]["arm_means"]["v11" if arm == "v11" else arm] for arm in ("v11", "v10", "dense")]
    return " / ".join("undefined" if value is None else f"{value:.{digits}f}" for value in values)


def tables(rows, settings):
    result = study.summarize(records(rows))
    entries = {(e["subset"], e["depth"], e["baseline"], e["metric"]): e for e in result["comparisons"]}
    names = [LABELS[metric] for metric in study.METRICS]
    parts = ["### Headline"]
    headline = entries[study.PRIMARY]
    scenarios = {(row["depth"], row["baseline"]): row for row in result["over_scenarios"]}
    wide = scenarios[study.PRIMARY[1:3]]
    parts.append(table(["Unit of the interval", "v11 / calendar, eight records", "Verdict"], [
        ["24 seeds, the verdict of the plan", "{:.4f} [{:.4f}, {:.4f}]".format(headline["estimate"], *headline["interval"]), result["verdict"]],
        ["20 scenarios, within the two Gateway strata", "{:.4f} [{:.4f}, {:.4f}]".format(wide["estimate"], *wide["interval"]), wide["verdict"]]]))
    parts += ["### Age ratio with each interval", table(
        ["Queue", "Against", "Over seeds, adjusted except the headline", "Over scenarios, not adjusted", "Younger", "Older", "Open"],
        [[QUEUES[count["depth"]], ARMS[count["baseline"]], effect(entries["joint", count["depth"], count["baseline"], "age"]),
          effect(scenarios[count["depth"], count["baseline"]] | {"effect": "ratio"}),
          *(f"{len(count[name])}{': ' if count[name] else ''}{', '.join(count[name])}" for name in ("v11_younger", "v11_older", "open"))]
         for count in result["joint_cells"]])]
    above = []
    for count in result["joint_cells"]:
        cells = [(cell, entries[cell, count["depth"], count["baseline"], "age"]["estimate"]) for cell in count["open"]]
        named = ", ".join(f"{cell} ({ratio:.3f})" for cell, ratio in cells if ratio > 1) or "none"
        above.append(f"{QUEUES[count['depth']].lower()} against {ARMS[count['baseline']]}: {named}")
    parts.append(f"Open cells with a ratio above 1. {'; '.join(above)}.".replace(". newest", ". Newest"))
    parts += ["### Sets of cells, all metrics", table(["Cells", "Queue", "Against", *names], [
        [label, QUEUES[depth], ARMS[baseline], *(effect(entries[subset, depth, baseline, metric]) for metric in study.METRICS)]
        for subset, label in SETS.items() for depth in study.DEPTHS for baseline in study.ARMS[1:]])]
    parts += ["### Absolute means, v11 / v10 / calendar", table(["Cells", "Queue", *names], [
        [SETS.get(subset, subset), QUEUES[depth],
         *(means({arm: entries[subset, depth, "v10" if arm == "v11" else arm, metric] for arm in study.ARMS}, metric) for metric in study.METRICS)]
        for subset in (*SETS, *study.CELLS) for depth in study.DEPTHS])]
    for depth in study.DEPTHS:
        for baseline in study.ARMS[1:]:
            parts += [f"### Each cell, {QUEUES[depth].lower()}, against {ARMS[baseline]}", table(["Cell", *names], [
                [cell, *(effect(entries[cell, depth, baseline, metric]) for metric in study.METRICS)] for cell in study.CELLS])]
    curves = []
    for cells in study.SWEEPS.values():
        for cell in cells:
            share = [entries[cell, 8, "dense", "delivery_share"]["arm_means"][arm] for arm in ("v11", "dense")]
            curves.append([cell, f"{study.CELLS[cell]['weak']} %", *(effect(entries[cell, depth, baseline, "age"]) for depth, baseline in
                                                                      ((8, "dense"), (0, "dense"), (8, "v10"))), "{:.1f} / {:.1f}".format(*share)])
    parts += ["### Share of weak Clients, the only varied input of the network, with the calendar tuned again at each point", table(
        ["Cell", "Weak", "Against calendar, eight records", "Against calendar, newest only", "Against v10, eight records", "Share delivered, v11 / calendar"], curves)]
    parts += ["### Cells and the calendar that the tuning chose", table(
        ["Cell", "Clients", "Periods, s", "Fast", "Limit", "Weak", "Shift, dB", "Walk, dB/√h", "Bursts", "Extra loss", "Capture, dB", "Length loss",
         *(f"Calendar, {QUEUES[depth].lower()}" for depth in study.DEPTHS)],
        [[cell, str(c["clients"]), f"{c['fast']}, {c['slow']}", f"{c['fast_share']} %", f"{c['ppm'] / 10000:g} %", f"{c['weak']} %", f"{c['shift']:g}",
          f"{c['walk']:g}", f"{100 * c['burst']:.0f} %", f"{100 * c['drop']:.0f} %", str(c["capture"] or "off"), "on" if c["length_loss"] else "off",
          *(", ".join(f"{value:g}" for value in settings["winners"][f"{cell}:{depth}"]) for depth in study.DEPTHS)] for cell, c in study.CELLS.items()])]
    undefined = sum(sum(entry["undefined_runs"].values()) for entry in entries.values())
    parts.append(f"Runs: {len(rows)}. Undefined values: {undefined}. Failed attempts: {settings['failed_attempts']}. "
                 f"Comparisons: 1 primary and {result['secondary_family_size']} adjusted.")
    return "\n\n".join(parts)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="stop when the record has other tables or names other files")
    args = parser.parse_args()
    try:
        result = tables(read_rows(ROWS), json.loads(SETTINGS.read_text(encoding="utf-8")))
        if args.check:
            record = RECORD.read_text(encoding="utf-8")
            check_files(record)
            check_record(record, result)
    except (OSError, ValueError, KeyError) as error:
        parser.error(str(error))
    if os.name == "nt":
        sys.stdout.reconfigure(encoding="utf-8")
    print(result)


if __name__ == "__main__":
    main()
