# SPDX-License-Identifier: GPL-3.0-only
"""Tables of the results of plan 7 from the archived run, MODEL.

    python -m tools.v10_tables

Every ratio is the age with wire v10 divided by the age with the other design, below 1 in favor of v10: the geometric
mean over 40 paired seeds, each seed the mean logarithm over the cells. An interval covers 95 % over the seeds.
"""
import collections
import csv
import functools
import gzip
import math
from pathlib import Path
import statistics

from tools import v10_study as study
from tools.v8_study import ratio_interval
from tools.v9_tables import CLIENTS, LIMITS, label, markdown, plane

LOGS = Path(__file__).resolve().parents[1] / "logs/test"
RUNS = LOGS / "iteration-093-wire-v10-runs.csv.gz"
NAMES = {"v10": "Adaptive, v10", "dense": "Dense calendar", "calendar": "Calendar of study 6", "v9": "Adaptive, v9", "aloha": "ALOHA",
         "slotted": "Slotted ALOHA", "sense": "Ideal carrier sense", "sense-half": "Carrier sense, half of the pairs",
         "known-times": "Calendar with known sampling times"}
PARTS = {"margin": "SF margin", "dead_span": "Dead spans", "list": "Compact list", "irregular": "Rules for random samples",
         "rescue": "Rescue slot"}
CHANGES = {"all900": "All Clients at 900 s", "all300": "All Clients at 300 s", "half60": "Half of the Clients at 60 s",
           "all60": "All Clients at 60 s", "length": "Payload lengths", "log": "Spread periods", "outage": "Power on and off",
           "queue8": "Queue of 8", "poisson": "Random samples", "weak": "Weak links", "drift": "Drifting links",
           "loss": "Lost Beacons, blockage", "dloss": "Lost DATA", "bloss": "Lost Beacons", "bdloss": "Lost Beacons and DATA",
           "cap5": "Interference, capture", "jam5": "Interference, no capture", "thr15": "Thresholds 1.5 dB higher",
           "thr3": "Thresholds 3 dB higher", "fade5": "Fading of 5 dB"}


@functools.cache
def runs():
    data = collections.defaultdict(dict)
    with gzip.open(RUNS, "rt", encoding="ascii", newline="") as file:
        for row in csv.DictReader(file):
            data[row["cell"], row["arm"]][int(row["seed"])] = {k: float(v) for k, v in row.items() if k not in ("cell", "arm", "seed")}
    return dict(data)


def logs(cells, arm):
    data = runs()
    return [statistics.fmean(math.log(data[c, "v10"][s]["age"] / data[c, arm][s]["age"]) for c in cells) for s in sorted(data[cells[0], arm])]


def pooled(cells, arm):
    return ratio_interval(logs(cells, arm))


def interval(cells, arm):
    return "{:.3f} [{:.3f}, {:.3f}]".format(*pooled(cells, arm))


def groups():
    """The plane by the number of Clients, then the cells of each change."""
    parts = {f"Plane, {n} Clients": plane((n,)) for n in CLIENTS}
    return parts | {name: [cell for cell in study.CELLS if cell.endswith(f"-{change}")] for change, name in CHANGES.items()}


def plane_table():
    """Bold: the interval lies above 1, so the calendar is younger."""
    rows = []
    for n in CLIENTS:
        cells = [f"{n}-{limit}" for limit in LIMITS]
        rows.append([str(n), *(f"**{interval([c], 'dense')}**" if pooled([c], "dense")[1] > 1 else interval([c], "dense") for c in cells)])
    return markdown(["Clients", *LIMITS.values()], rows)


def map_table():
    rows = [[f"{NAMES[arm]}, {n}", *(f"{pooled([f'{n}-{limit}'], arm)[0]:.3f}" for limit in LIMITS)]
            for arm in NAMES if arm != "v10" for n in CLIENTS]
    return markdown(["Against, Clients", *LIMITS.values()], rows)


def group_table():
    rows = []
    for name, cells in groups().items():
        each = sorted((pooled([cell], "dense")[0], cell) for cell in cells)
        rows.append([name, str(len(cells)), interval(cells, "dense"), f"{each[0][0]:.3f} ({label(each[0][1])})", f"{each[-1][0]:.3f} ({label(each[-1][1])})",
                     interval(cells, "v9"), interval(cells, "aloha"), f"{pooled(cells, 'sense')[0]:.3f}"])
    return markdown(["Cells", "Number", "Dense calendar", "Lowest", "Highest", "Wire v9", "ALOHA", "Ideal carrier sense"], rows)


def load_table():
    rows = [[f"{CHANGES[change]}, {n}", *(interval([f"{n}-{limit}-{change}"], "dense") for limit in ("05", "1", "2", "none"))]
            for change in ("all900", "half60", "all60", "length") for n in (64, 128)]
    return markdown(["Change, Clients", *(LIMITS[limit] for limit in ("05", "1", "2", "none"))], rows)


def part_table():
    rows = []
    for part, name in PARTS.items():
        arm = f"no-{part}"
        own = collections.defaultdict(list)
        for cell in study.CELLS:
            if (cell, arm) in runs() and cell not in plane():
                own[cell.rsplit("-", 1)[1]].append(cell)
        rows.append([name, interval(plane(), arm), "; ".join(f"{CHANGES[change][0].lower() + CHANGES[change][1:]} {interval(cells, arm)}" for change, cells in own.items())])
    return markdown(["Without", "Plane, 21 cells", "The cells that it was made for"], rows)


def count_cells(arm):
    found = {"younger": [], "older": [], "open": []}
    for cell in study.CELLS:
        _, low, high = pooled([cell], arm)
        found["younger" if high < 1 else "older" if low > 1 else "open"].append(cell)
    return found


def count_table():
    rows = [[NAMES[arm], *(str(len(cells)) for cells in count_cells(arm).values())] for arm in ("dense", "v9", "aloha")]
    return markdown(["Against", "v10 younger", "v10 older", "Interval holds 1"], rows)


def hypothesis_table():
    rows = []
    for family, tests in study.HYPOTHESES.items():
        p = study.study6.holm_bonferroni([study.study6.contrast_p(logs(cells, arm), direction) for cells, arm, direction in tests])
        for (cells, arm, direction), adjusted in zip(tests, p, strict=True):
            name = study.POOLED[cells]
            rows.append([family, name, str(len(cells)), NAMES.get(arm, arm), direction, interval(cells, arm), f"{adjusted:.1e}",
                         "yes" if adjusted < 0.05 else "no"])
    return markdown(["Family", "Cells", "Number", "Against", "Expected v10", "Ratio", "p, Holm", "Supported"], rows)


def mean(cells, arm, field):
    return statistics.fmean(row[field] for cell in cells for row in runs()[cell, arm].values())


def service_table(cells=("16-1", "64-1", "64-none", "128-05", "128-1", "128-none", "128-1-all60")):
    rows = []
    for cell in cells:
        for arm in ("v10", "v9", "dense", "aloha"):
            value = functools.partial(mean, [cell], arm)
            extra = ", all at 60 s" if cell.endswith("all60") else ""
            rows.append([label(cell) + extra, NAMES[arm], f"{value('age'):.3f}", f"{value('typical_age'):.3f}", f"{value('p95_client_age'):.2f}",
                         f"{100 * value('delivery'):.1f} %", f"{value('gateway_tx_s_h'):.1f}", f"{value('client_tx_s_h'):.1f}"])
    return markdown(["Clients, limit", "Design", "Mean age", "Typical Client", "95th percentile", "Delivered", "Gateway TX, s/h", "Client TX, s/h"], rows)


def older_table():
    arms = ("v10", "v9", "dense", "aloha")
    rows = [[name, *(f"{100 * mean(cells, arm, 'older_than_2'):.2f} / {100 * mean(cells, arm, 'older_than_3'):.2f}" for arm in arms)]
            for name, cells in groups().items()]
    return markdown(["Cells, % of the time older than 2 / 3 periods", *(NAMES[arm] for arm in arms)], rows)


TABLES = {"plane": plane_table, "map": map_table, "groups": group_table, "load": load_table, "count": count_table, "hypotheses": hypothesis_table,
          "parts": part_table, "service": service_table, "older": older_table}


def main():
    for name, table in TABLES.items():
        print(f"## {name}\n\n{table()}\n")
    for arm in ("dense", "v9", "aloha"):
        for result, cells in count_cells(arm).items():
            if result != "younger":
                print(f"{NAMES[arm]}, {result}: {', '.join(cells)}")
    print(f"Plane, 21 cells: dense {interval(plane(), 'dense')}, v9 {interval(plane(), 'v9')}, ALOHA {interval(plane(), 'aloha')}, "
          f"sense {interval(plane(), 'sense')}, known times {interval(plane(), 'known-times')}")
    share = {cell: mean([cell], "v10", "client_tx_s_h") / mean([cell], "dense", "client_tx_s_h") for cell in study.CELLS}
    for name, cells in {"plane": plane(), "random samples": groups()["Random samples"], "all cells": study.CELLS}.items():
        print(f"Client transmit time against the dense calendar, {name}: {min(share[c] for c in cells):.2f} to {max(share[c] for c in cells):.2f}")


if __name__ == "__main__":
    main()
