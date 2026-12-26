# SPDX-License-Identifier: GPL-3.0-only
"""Archive the second plan of iteration 088 and print its registered tests.

    for part in weight return reserve; do
        python -m tools.experiments.runner tools/experiments/configs/iteration_088_$part.json --out .pio/exp/$part
        python -m tools.second_study archive $part .pio/exp/$part
    done
    python -m tools.second_study summary > logs/test/iteration-088-second-summary.txt

All rows are MODEL. The plan files hold the hypotheses C1, C2 and D1 to D5
and the results that reject them.
"""
import argparse
import csv
import gzip
import io
from pathlib import Path
import shutil
import statistics

from tools import baseline_study
from tools.baseline_study import FRESH, LIMIT, LIVE, ONE, ROT, cells, show
from tools.experiments.config import LIVE_METRICS, SILENCE_METRICS, load_config
from tools.experiments.stats import holm_bonferroni, mean_interval, wilcoxon_signed_rank

ROOT = Path(__file__).resolve().parents[1]
LOGS = ROOT / "logs/test"
UNIFORM = "FR_UNIFORM"
AGE = "live_aoi_norm_mean"
DURING, AFTER, DELAY = "others_age_during_norm", "others_age_after_norm", "return_delay_mean_s"
KEPT = ("aoi_mean_s", "frames_sent_per_h", "frames_deferred_per_h", "feasible")
COLUMNS = ("cell", "access", "seed", *LIVE_METRICS, *SILENCE_METRICS, *KEPT)


def plan(part):
    return load_config(ROOT / f"tools/experiments/configs/iteration_088_{part}.json")


def archive(part, source):
    config = plan(part)
    names = cells(config)
    order = list(names.values())
    rows = []
    for path in (source / "runs").glob("*/run.csv"):
        row = {}
        for name in ("run", "live", "silence"):
            with (path.parent / f"{name}.csv").open(encoding="ascii", newline="") as stream:
                row |= next(csv.DictReader(stream))
        row["cell"] = names[row["scenario_hash"]]
        rows.append([row[name] for name in COLUMNS])
    expected = len(order) * len(config.policies) * config.precision.maximum
    if len(rows) != expected:
        raise ValueError(f"expected {expected} runs, got {len(rows)}")
    rows.sort(key=lambda r: (order.index(r[0]), r[1], int(r[2])))
    text = io.StringIO()
    writer = csv.writer(text, lineterminator="\n")
    writer.writerow(COLUMNS)
    writer.writerows(rows)
    with (LOGS / f"iteration-088-{part}-runs.csv.gz").open("wb") as raw:
        with gzip.GzipFile(filename="", mode="wb", fileobj=raw, mtime=0) as stream:
            stream.write(text.getvalue().encode())
    shutil.copyfile(source / "manifest.json", LOGS / f"iteration-088-{part}-manifest.json")


class Part:
    def __init__(self, name):
        self.config = plan(name)
        self.data = baseline_study.load(LOGS / f"iteration-088-{name}-runs.csv.gz")
        self.cells = list(cells(self.config).values())
        self.arms = [p.access for p in self.config.policies]
        first = self.config.seed_start
        self.seeds = range(first, first + self.config.precision.maximum)

    def values(self, cell, arm, metric):
        return [float(self.data[cell, arm][seed][metric]) for seed in self.seeds]

    def mean(self, cell, arm, metric):
        return statistics.fmean(self.values(cell, arm, metric))

    def difference(self, cell, left, right, metric):
        gaps = [a - b for a, b in zip(self.values(cell, left, metric), self.values(cell, right, metric))]
        return [*mean_interval(gaps), wilcoxon_signed_rank(gaps)[0]]

    def tests(self, metrics):
        pairs = [(c.policy.access, c.reference.access) for c in self.config.comparisons]
        return {(m, c, a, b): self.difference(c, a, b, m) for m in metrics for c in self.cells for a, b in pairs}


def adjust(*families):
    rows = [row for tests in families for row in tests.values()]
    for row, corrected in zip(rows, holm_bonferroni([r[2] for r in rows])):
        row[2] = corrected
    return len(rows)


def lower(row):
    return row[2] < baseline_study.ALPHA and row[0] < 0


def higher(row):
    return row[2] < baseline_study.ALPHA and row[0] > 0


def verdict(holds):
    return "holds" if holds else "REJECTED"


def table(part, metric, out, digits=4):
    print(f"\n{metric}, mean over seeds", file=out)
    print("cell".ljust(20) + "".join(a.rjust(24) for a in part.arms), file=out)
    for cell in part.cells:
        print(cell.ljust(20) + "".join(f"{part.mean(cell, a, metric):24.{digits}g}" for a in part.arms), file=out)


def line(cell, row, text, out):
    print(f"  {cell:20s} {show(row)} {text}", file=out)


def weight_and_return(out):
    weight, back = Part("weight"), Part("return")
    first = weight.tests((AGE, "aoi_mean_s"))
    second = back.tests((DURING, AFTER, DELAY))
    total = adjust(first, second)
    print(f"MODEL weight and return, 1 % cells with the 2 s reserve, seeds {weight.seeds[0]} to {weight.seeds[-1]}, one Holm family of {total} tests",
          file=out)
    for metric in (AGE, "aoi_mean_s"):
        table(weight, metric, out)
        for title, left, right in (("C1", UNIFORM, ONE), ("C2" if metric == AGE else "weight, no hypothesis", FRESH, UNIFORM),
                                   ("both together, no hypothesis", FRESH, ONE)):
            print(f"\n{title}: {left} against {right}, {metric}", file=out)
            for cell in weight.cells:
                row = first[metric, cell, left, right]
                sign = "lower" if lower(row) else "higher" if higher(row) else "open"
                line(cell, row, f"{sign} {verdict(lower(row))}" if title[0] == "C" else sign, out)
        for arm in (FRESH, UNIFORM, ONE):
            print(f"\n{arm} against {ROT}, {metric}, no hypothesis", file=out)
            for cell in weight.cells:
                row = first[metric, cell, arm, ROT]
                line(cell, row, "lower" if lower(row) else "higher" if higher(row) else "open", out)
    for metric in (DURING, AFTER, DELAY, "return_delay_max_s", "clients_not_returned"):
        table(back, metric, out)
    print("\nlive_silent_share of the candidate, mean over seeds", file=out)
    for cell in back.cells:
        print(f"  {cell:20s} {back.mean(cell, LIMIT, 'live_silent_share'):.4f}", file=out)
    print("\nD1 during the absence, no duty rule, FRESHNESS higher than ROTATION", file=out)
    for cell in back.cells:
        row = second[DURING, cell, FRESH, ROT]
        line(cell, row, "(1 %, no hypothesis)" if "duty" in cell else verdict(higher(row)), out)
    print("\nD2 during the absence, FRESHNESS_SILENT_LIMIT lower than ROTATION", file=out)
    for cell in back.cells:
        row = second[DURING, cell, LIMIT, ROT]
        line(cell, row, verdict(lower(row)), out)
    print("\nD3 after the return, FRESHNESS not higher than ROTATION; then the candidate, no hypothesis", file=out)
    for cell in back.cells:
        row = second[AFTER, cell, FRESH, ROT]
        line(cell, row, f"{verdict(not higher(row))}; {show(second[AFTER, cell, LIMIT, ROT])}", out)
    print("\nD4 first delivery, FRESHNESS_SILENT_LIMIT not later than ROTATION; then FRESHNESS, no hypothesis", file=out)
    for cell in back.cells:
        row = second[DELAY, cell, LIMIT, ROT]
        line(cell, row, f"{verdict(not higher(row))}; {show(second[DELAY, cell, FRESH, ROT])}", out)
    print("\nD5 weak links, FRESHNESS_SILENT_LIMIT not higher than FRESHNESS; other cells without hypothesis", file=out)
    for metric in (DURING, AFTER):
        for cell in back.cells:
            row = second[metric, cell, LIMIT, FRESH]
            line(cell, row, f"{metric} " + (verdict(not higher(row)) if "weak" in cell else "(no hypothesis)"), out)

    print("\nFirst delivery, FRESHNESS_SILENT_LIMIT against FRESHNESS, no hypothesis", file=out)
    for cell in back.cells:
        row = second[DELAY, cell, LIMIT, FRESH]
        line(cell, row, "lower" if lower(row) else "higher" if higher(row) else "open", out)


def judge(tests, metric_mean, cell):
    """Verdicts of the first plan for one 1 % cell: B2, B4a and B4b."""
    if not cell.endswith("all_live"):
        return ["B2 " + verdict(not higher(tests[AGE, cell, FRESH, ROT])),
                "B4a " + verdict(lower(tests[AGE, cell, LIMIT, ROT]))]
    mean, width, _ = tests[AGE, cell, LIMIT, FRESH]
    return ["B4b " + verdict(abs(mean) + width <= 0.02 * metric_mean(cell, FRESH, AGE))]


def reserve(out):
    part = Part("reserve")
    study = baseline_study.Study(baseline_study.load())
    tests = part.tests(LIVE)
    for metric in LIVE:
        count = adjust({k: v for k, v in tests.items() if k[0] == metric})
    old = {(AGE, *key): row for key, row in study.tests[AGE].items()}
    print(f"\n\nMODEL reserve, first plan at 1 % repeated with the 2 s reserve, seeds {part.seeds[0]} to {part.seeds[-1]}, Holm over {count} tests per metric", file=out)
    table(part, AGE, out)
    print("\nChange of each arm by the reserve, in percent of the nominal age", file=out)
    for cell in part.cells:
        shares = []
        for arm in part.arms:
            before = study.values(cell, arm, AGE)
            mean, width = mean_interval([a - b for a, b in zip(part.values(cell, arm, AGE), before)])
            base = statistics.fmean(before) / 100
            shares.append(f"{arm} {mean / base:+.1f} +-{width / base:.1f}")
        print(f"  {cell:20s} " + ", ".join(shares), file=out)
    print("\nVerdicts of the first plan without and with the reserve", file=out)
    changed = 0
    for cell in part.cells:
        without, with_it = judge(old, study.mean, cell), judge(tests, part.mean, cell)
        changed += without != with_it
        print(f"  {cell:20s} {', '.join(without)} | {', '.join(with_it)}{'  CHANGED' if without != with_it else ''}", file=out)
    print(f"  cells with a changed verdict: {changed}", file=out)
    for left, right in ((FRESH, ROT), (LIMIT, ROT), (LIMIT, FRESH)):
        print(f"\n{left} against {right}, {AGE}: without | with the reserve", file=out)
        for cell in part.cells:
            print(f"  {cell:20s} {show(old[AGE, cell, left, right])} | {show(tests[AGE, cell, left, right])}", file=out)


def summary(out):
    weight_and_return(out)
    reserve(out)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="action", required=True)
    save = commands.add_parser("archive")
    save.add_argument("part", choices=("weight", "return", "reserve"))
    save.add_argument("source", type=Path)
    commands.add_parser("summary")
    args = parser.parse_args()
    if args.action == "archive":
        archive(args.part, args.source)
        return
    text = io.StringIO()
    summary(text)
    print(text.getvalue(), end="")


if __name__ == "__main__":
    main()
