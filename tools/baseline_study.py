# SPDX-License-Identifier: GPL-3.0-only
"""Archive the runs of the iteration 088 plan and print its registered tests.

    python -m tools.experiments.runner tools/experiments/configs/iteration_088_baselines.json --out .pio/exp/088
    python -m tools.baseline_study archive .pio/exp/088
    python -m tools.baseline_study summary > logs/test/iteration-088-baselines-summary.txt

All rows are MODEL. The plan file holds the hypotheses B1 to B5 and the
result that rejects each of them.
"""
import argparse
import csv
import gzip
import io
from pathlib import Path
import shutil
import statistics

from tools.experiments.config import LIVE_METRICS, load_config
from tools.experiments.stats import holm_bonferroni, mean_interval, wilcoxon_signed_rank

ROOT = Path(__file__).resolve().parents[1]
PLAN = ROOT / "tools/experiments/configs/iteration_088_baselines.json"
RUNS = ROOT / "logs/test/iteration-088-baselines-runs.csv.gz"
MANIFEST = ROOT / "logs/test/iteration-088-baselines-manifest.json"
KEPT = ("aoi_norm_mean", "aoi_mean_s", "generated", "delivered_distinct", "frames_sent_per_h", "frames_deferred_per_h",
        "gw_tx_s_per_h", "feasible")
LIVE = tuple(name for name in LIVE_METRICS if name != "absent_position_share")
FRESH, ROT, SKIP, LIMIT = "FRESHNESS", "ROTATION", "LRP_SKIP", "FRESHNESS_SILENT_LIMIT"
ONE = "WF_SILENT_LOSS"
REFERENCES = ("MW_PERIOD", "QUEUE_GREEDY")
ALPHA = 0.05


def engine_hash(text):
    value = 14695981039346656037
    for byte in text.encode():
        value = ((value ^ byte) * 1099511628211) % (1 << 64)
    return f"{value:016x}"


def cells(config):
    return {engine_hash(s.text): s.sweeps["cell"]["level"] for s in config.scenarios}


def archive(source, target=RUNS, manifest=MANIFEST):
    config = load_config(PLAN)
    names, order = cells(config), list(cells(config).values())
    rows = []
    for path in (source / "runs").glob("*/run.csv"):
        with path.open(encoding="ascii", newline="") as stream:
            run = next(csv.DictReader(stream))
        with (path.parent / "live.csv").open(encoding="ascii", newline="") as stream:
            run |= next(csv.DictReader(stream))
        rows.append([names[run["scenario_hash"]], run["access"], run["seed"], *(run[k] for k in (*LIVE_METRICS, *KEPT))])
    expected = len(order) * len(config.policies) * config.precision.maximum
    if len(rows) != expected:
        raise ValueError(f"expected {expected} runs, got {len(rows)}")
    rows.sort(key=lambda r: (order.index(r[0]), r[1], int(r[2])))
    text = io.StringIO()
    writer = csv.writer(text, lineterminator="\n")
    writer.writerow(["cell", "access", "seed", *LIVE_METRICS, *KEPT])
    writer.writerows(rows)
    with target.open("wb") as raw, gzip.GzipFile(filename="", mode="wb", fileobj=raw, mtime=0) as stream:
        stream.write(text.getvalue().encode())
    shutil.copyfile(source / "manifest.json", manifest)


def load(path=RUNS):
    data = {}
    with gzip.open(path, "rt", encoding="utf-8", newline="") as stream:
        for row in csv.DictReader(stream):
            data.setdefault((row["cell"], row["access"]), {})[int(row["seed"])] = row
    return data


class Study:
    def __init__(self, data):
        self.config = load_config(PLAN)
        self.data = data
        self.cells = list(cells(self.config).values())
        self.seeds = range(self.config.seed_start, self.config.seed_start + self.config.precision.maximum)
        self.pairs = [(c.policy.access, c.reference.access) for c in self.config.comparisons]
        self.tests = {metric: self.compare(metric) for metric in LIVE}

    def values(self, cell, access, metric):
        return [float(self.data[cell, access][seed][metric]) for seed in self.seeds]

    def mean(self, cell, access, metric):
        return statistics.fmean(self.values(cell, access, metric))

    def compare(self, metric):
        result = {}
        for cell in self.cells:
            for left, right in self.pairs:
                gaps = [a - b for a, b in zip(self.values(cell, left, metric), self.values(cell, right, metric))]
                result[cell, left, right] = [*mean_interval(gaps), wilcoxon_signed_rank(gaps)[0]]
        for row, adjusted in zip(result.values(), holm_bonferroni([r[2] for r in result.values()])):
            row[2] = adjusted
        return result

    def sign(self, metric, cell, left, right):
        """-1 when left is lower, 1 when it is higher, 0 when the corrected test leaves it open."""
        mean, _, p = self.tests[metric][cell, left, right]
        return 0 if p >= ALPHA else -1 if mean < 0 else 1


def show(row):
    return f"{row[0]:+.3f} +-{row[1]:.3f} p={row[2]:.2g}"


def summary(study, out):
    live = [c for c in study.cells if c.endswith("all_live")]
    gone = [c for c in study.cells if c not in live]
    arms = [p.access for p in study.config.policies]
    age = "live_aoi_norm_mean"
    print(f"MODEL {study.config.name}: {len(study.cells)} cells, {len(arms)} arms, seeds {study.seeds[0]} to "
          f"{study.seeds[-1]}, Holm over {len(study.tests[age])} tests per metric", file=out)
    for metric in (*LIVE, "absent_position_share"):
        print(f"\n{metric}, mean over seeds", file=out)
        print("cell".ljust(20) + "".join(a.replace("FRESHNESS_", "").rjust(15) for a in arms), file=out)
        for cell in study.cells:
            print(cell.ljust(20) + "".join(f"{study.mean(cell, a, metric):15.4g}" for a in arms), file=out)

    test = study.tests[age]
    print("\nB1 no absent Client, FRESHNESS lower than LRP_SKIP; last value: share of the gain over ROTATION that "
          "LRP_SKIP reaches", file=out)
    for cell in live:
        rot, skip, fresh = (study.mean(cell, a, age) for a in (ROT, SKIP, FRESH))
        verdict = "holds" if study.sign(age, cell, FRESH, SKIP) < 0 else "REJECTED"
        share = f"{(rot - skip) / (rot - fresh):.0%}" if fresh < rot else "no gain"
        print(f"  {cell:18s} {show(test[cell, FRESH, SKIP])} {verdict} {share}", file=out)
    print("\nB2 absent Clients, FRESHNESS not higher than ROTATION", file=out)
    for cell in study.cells:
        sign = study.sign(age, cell, FRESH, ROT)
        note = "(no absent Client)" if cell in live else "REJECTED" if sign > 0 else "holds, lower" if sign else "holds, open"
        print(f"  {cell:18s} {show(test[cell, FRESH, ROT])} {note}", file=out)
    print("\nB3 no absent Client, FRESHNESS not higher than the references", file=out)
    for cell in live:
        for reference in REFERENCES:
            sign = study.sign(age, cell, FRESH, reference)
            ratio = study.mean(cell, FRESH, age) / study.mean(cell, reference, age) - 1
            verdict = "REJECTED" if sign > 0 else "holds, lower" if sign else "holds, open"
            print(f"  {cell:18s} {reference:12s} {show(test[cell, FRESH, reference])} {ratio:+.1%} {verdict}", file=out)
    print("\nB4a absent Clients, FRESHNESS_SILENT_LIMIT lower than ROTATION", file=out)
    for cell in gone:
        verdict = "holds" if study.sign(age, cell, LIMIT, ROT) < 0 else "REJECTED"
        print(f"  {cell:18s} {show(test[cell, LIMIT, ROT])} {verdict}; against FRESHNESS "
              f"{show(test[cell, LIMIT, FRESH])}; against LRP_SKIP {show(test[cell, LIMIT, SKIP])}", file=out)
    print("\nB4b no absent Client, FRESHNESS_SILENT_LIMIT within 2 % of FRESHNESS", file=out)
    for cell in live:
        mean, width, _ = test[cell, LIMIT, FRESH]
        bound = 0.02 * study.mean(cell, FRESH, age)
        verdict = "holds" if abs(mean) + width <= bound else "REJECTED"
        print(f"  {cell:18s} {mean:+.4f} +-{width:.4f}, bound {bound:.4f} {verdict}", file=out)
    print("\nB5 no absent Client, FRESHNESS lower than WF_SILENT_LOSS; then the mean age in seconds of both, a "
          "description", file=out)
    for cell in live:
        verdict = "holds" if study.sign(age, cell, FRESH, ONE) < 0 else "REJECTED"
        left, right = study.values(cell, FRESH, "aoi_mean_s"), study.values(cell, ONE, "aoi_mean_s")
        mean, width = mean_interval([a - b for a, b in zip(left, right)])
        print(f"  {cell:18s} {show(test[cell, FRESH, ONE])} {verdict}; {statistics.fmean(left):.1f} s and "
              f"{statistics.fmean(right):.1f} s, difference {mean:+.1f} +-{width:.1f} s", file=out)
    print("\nDescriptions: cells where the first arm is lower, higher, open after correction", file=out)
    for metric in LIVE:
        for left, right in study.pairs:
            for label, group in (("all live", live), ("absent", gone)):
                signs = [study.sign(metric, c, left, right) for c in group]
                print(f"  {metric:20s} {left:22s} - {right:13s} {label:8s} {signs.count(-1):2d} {signs.count(1):2d} "
                      f"{signs.count(0):2d}", file=out)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=("archive", "summary"))
    parser.add_argument("source", type=Path, nargs="?")
    args = parser.parse_args()
    if args.action == "archive":
        if not args.source:
            parser.error("archive needs the runner output directory")
        archive(args.source)
        return
    text = io.StringIO()
    summary(Study(load()), text)
    print(text.getvalue(), end="")


if __name__ == "__main__":
    main()
