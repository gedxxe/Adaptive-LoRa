#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Held-out wire v8 MODEL study.

Run with python -m tools.v8_study ENGINE --out DIRECTORY --jobs 4.
Pair all arms by seed (9500 through 9539, 40 independent pairs per cell).
The test mode uses only seeds 61 through 65. Simulate 72 h, or 168 h with
a duty limit, and discard the first 20 %. The 17 development cells are
on, half, weak, duty and duty-on at 16, 64 and 128 Clients plus 64-poisson
and 64-log. Add 64-on-fifo, 64-half-fifo, 128-on-fifo and 128-half-fifo
(8 records retained across reset). Extend 64-half with 64-restart (Gateway
restarts at hours 24, 36 and 48), 64-burst (Gilbert enter 0.1, exit 0.3,
depth 4 dB) and 64-walk (random walk of 0.5 dB per sqrt(h)). Extend 64-weak
with 64-threshold-low and 64-threshold-high (-4 and +4 dB in OUTER_LOOP).

Compare v7 ROTATION and FRESHNESS with LEGACY SF, ALOHA and unacknowledged
free-running FIXED_TDMA with FIXED_LINK, v8 ROTATION with OUTER_LOOP and
FIXED_LINK (the latter with ACKs), and v8 ADAPTIVE with OUTER_LOOP. Retain
the Beacon-gated fixed calendar in the six 1 % cells. Run ADAPTIVE also
without hints, without pacing, without the correction of the SNR thresholds
by losses (OUTER_LOOP with v8_outer_loop=0), and with FIXED_LINK as a
reference with the initial true link known.

ALOHA and the free-running FIXED_TDMA have their best setting of a sweep in
each cell, in the table TUNED. For ALOHA it is the SF of the network, 7 to 10,
and the bound of the random delay, 0, 2, 5, 10, 20, 30 or 60 s. For FIXED_TDMA
each Client has the lowest SF with 3 dB of margin on its initial link, plus 0,
1 or 2 steps up to SF10. The smallest geometric mean of age/period over the
test seeds 61 to 65 selects the setting. The Beacon-gated calendar uses the
steps of the free-running one. "python -m tools.v8_study ENGINE --out DIRECTORY
--select" repeats the sweep and prints the table. All its values are in
logs/test/iteration-089-wire-v8-v5-selection.csv. ADAPTIVE keeps one setting
for all cells. Two untuned references are in no hypothesis. aloha-sf10 uses the
largest SF that any Client needs, SF10 if one of them starts there, and 20 s.
fixed-tdma-base adds no step. Both are the baselines of version four.

The primary outcome is mean powered age/period with a reset at power-on.
Also report unreset age/period, powered age in seconds, powered share above
two periods, delivered share, Gateway and mean Client transmit s/h, mean
return delay and longest poll wait. ALOHA has no polls. Return delay is
unavailable when no power returns occur, and the engine charges a missed
return to the next power-off or end of the run.

Use the paired log of reference/candidate age, except H6 uses error/no-error.
Report geometric ratios and two-sided 95 % paired t intervals. Test the
stated direction with one-sided paired t tests at 0.05 and Holm adjustment
within each family. A family needs every planned comparison to pass.
H1. ADAPTIVE beats both v7 ROTATION and v7 FRESHNESS in each of the 26 cells.
    Holm covers all 52 comparisons. Report the smaller geometric age ratio
    of the two references in each cell. Count cells where both unadjusted
    95 % lower confidence bounds reach 3.
H2. ADAPTIVE beats free-running FIXED_TDMA in all cells with at least 64 Clients.
H3. ADAPTIVE beats ALOHA in all cells.
H4. At 16 Clients, ADAPTIVE costs less than 2 % extra vs FIXED_TDMA.
H5. Hint, pacing and the outer loop each reduce age vs their single ablation.
    Average the log ratios over eligible cells within each seed, then test
    across seeds. Hints use all 26 cells. Pacing uses 16-duty, 16-duty-on,
    64-duty, 64-duty-on, 128-duty and 128-duty-on. Threshold correction
    uses 64-threshold-low and 64-threshold-high. Holm covers these three
    pooled comparisons. Report descriptive ratios pooled over all 26 cells
    for each ablation as well.
H6. Either sign of 4 dB threshold error costs less than 5 % extra on 64-weak.

H1-H3 are refuted by a cell with evidence of age in the opposite direction.
For H4, a cell exceeding 2 % extra refutes it. For H5, an ablation with lower
pooled age refutes it. For H6, either sign costing over 5 % refutes it.
An interval entirely on the contradictory side of the margin flags such
evidence. A family is also not supported if any adjusted test fails.

This is the fifth version of the study. The results of versions one to four
(seeds 9100–9139, 9200–9239, 9300–9339 and 9400–9439) were known when it was
designed. A review of version four found that only the delay of ALOHA had been
tuned and not its SF, and that the SF of the fixed calendar was not the best one.
Exploratory runs of that review with seeds 101–108 and 201–240 were known too.
On seeds 201–240 ALOHA at SF9 and 20 s was younger than ADAPTIVE in four of the
six 1 % cells, at 0.84 to 0.98 times the age. One SF step more moved the ratio
of the fixed calendar in 64-walk from 1.98 to 0.99. H2, H3 and H4 now test
against the tuned baselines and are therefore stricter. Hypotheses, margins,
tests, scenarios and all other arms carry forward from version four. The
selection uses five seeds, so in cells with a large spread, above all 64-walk,
another setting can be better on other seeds. FIXED_TDMA still sends each
sample once.

Version four followed a review of version three, which found that ALOHA could
transmit while a Client had no power, its random wait spanned a full reporting period,
and Fixed TDMA skipped the first slot after establishing a valid time
reference. Since version four the engine suppresses ALOHA transmissions during
outages or boot and caps packets at power loss, including in the v7
baseline. The two fixed calendars can use the first accepted sync.
The v8 firmware arms still need two consistent Beacons to send.

In version four the ALOHA delay bound was selected on test seeds 61–65 in 16-on, 64-on,
128-on, 64-half and 128-duty-on, minimizing the geometric mean of
age/period over the 25 runs. The original bounds were 0, 0.5, 2, 5 and
15 s and each Client's full period. The extended sweep added 20, 30,
45 and 60 s, all within the configured periods of 60 and 900 s.
The selected bound was 20 s, with a geometric mean of 1.3507, 0.57 %
below 15 s (1.3584). A full-period delay gave 1.7826.
Version four also introduced the revised OUTER_LOOP rule from the second
review. For DATA that follows unanswered due polls in the same boot,
the correction counts at most two polls even if the run is longer. The
bias bounds remain -4 and +8 dB.

Version three corrected the earlier fixed calendar, which had required
a Beacon before every DATA frame. The corrected calendar runs every 15 s
with a valid time reference in all scenarios.
An airtime-limited Client pauses after missing a scheduled sync until it
receives another. This rule uses only the existing sync Beacon and the
Client's own limit. In a development trace, continuing after missed syncs
used the airtime budget sooner and produced longer delivery gaps. Without
a limit, a Client can keep using a valid reference after a missed sync.
Two-hour runs on seeds 61–65 before version three already found the
free-running calendar younger than ADAPTIVE in all six 1 % cells.
Version three updated FIFO numbering to count refusals and rejected
undersized v8 records. H1 began comparing both earlier schedulers.
H2 and H4 used the corrected fixed calendar, and H5 added descriptive
results across all cells. The margins and H3, H4 and H6 tests carried forward.

A review before the third run found that a Client could remain at a low SF
after a persistent SNR drop. We compared correction floors of −1, −2, −3
and −4 dB on the drop case and on test seeds 61–65 in 64-threshold-high,
64-weak, 64-walk and 128-duty. We chose −4 dB, the most negative candidate
that removed the persistent high-loss case and increased geometric mean
age by less than 1 % in each of the four cells. The +8 dB ceiling stays.
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
import csv
import gzip
import hashlib
import math
from pathlib import Path
import statistics
import subprocess
import sys
import tempfile


ROOT = Path(__file__).resolve().parents[1]
if not __package__:
    sys.path.insert(0, str(ROOT))

from tools.experiments.stats import _regularized_beta, holm_bonferroni, mean_interval  # noqa: E402

SEEDS = range(9500, 9540)
TEST_SEEDS = range(61, 66)
HOURS = "hours=72\nwarmup_fraction=0.2\nperiod_mix=two_class:60:900:0.2\npower_detail=1\n"
BLOCKAGE = "blockage=temporary:0.25:900:25\n"
ON = "machine_power=1:0:10:14:0\n"
DUTY = "profile=ID_920_923\ntx_watchdog_reserve=1\n"
GROUPS = {16: 3, 64: 8, 128: 12}
CELLS = {}
for n, groups in GROUPS.items():
    base = HOURS + f"clients={n}\n"
    outages = BLOCKAGE + f"machine_power={groups}:0.5:10:14:60\n"
    CELLS.update({
        f"{n}-on": base + ON,
        f"{n}-half": base + outages,
        f"{n}-weak": base + outages + "rf=sf_mix:0.5:0:0:0.5\n",
        f"{n}-duty": base.replace("hours=72", "hours=168") + outages + DUTY,
        f"{n}-duty-on": base.replace("hours=72", "hours=168") + ON + DUTY,
    })
CELLS["64-poisson"] = CELLS["64-half"] + "traffic=poisson\n"
CELLS["64-log"] = CELLS["64-half"].replace("two_class:60:900:0.2", "log_uniform:60:3600")

for n in (64, 128):
    for power in ("on", "half"):
        name = f"{n}-{power}"
        # Firmware increments record numbers even when its durable FIFO refuses a sample.
        CELLS[f"{name}-fifo"] = CELLS[name] + "queue_depth=8\nkeep_sample=1\ncount_refused=1\n"
CELLS["64-restart"] = CELLS["64-half"] + "gateway_restarts=at:24,36,48\n"
CELLS["64-burst"] = CELLS["64-half"] + "loss=gilbert:0.1:0.3:4\n"
CELLS["64-walk"] = CELLS["64-half"] + "link_dynamics=random_walk:0.5\n"
THRESHOLD_ERRORS = {"64-threshold-low": -4, "64-threshold-high": 4}
for name in THRESHOLD_ERRORS:
    CELLS[name] = CELLS["64-weak"]

V8 = "frame_format=v8\n"
ARMS = {
    "v7-rotation": ("ROTATION", "LEGACY", ""),
    "v7-freshness": ("FRESHNESS", "LEGACY", ""),
    "aloha": ("ALOHA", "FIXED_LINK", ""),
    "aloha-sf10": ("ALOHA", "FIXED_LINK", "aloha_delay_max_s=20\n"),
    "fixed-tdma": ("FIXED_TDMA", "FIXED_LINK", V8),
    "fixed-tdma-base": ("FIXED_TDMA", "FIXED_LINK", V8),
    "fixed-tdma-gated": ("FIXED_TDMA", "FIXED_LINK", V8 + "v8_fixed_gated=1\n"),
    "v8-rotation": ("ROTATION", "OUTER_LOOP", V8),
    "v8-rotation-fixed": ("ROTATION", "FIXED_LINK", V8),
    "adaptive": ("ADAPTIVE", "OUTER_LOOP", V8),
    "no-hint": ("ADAPTIVE", "OUTER_LOOP", V8 + "v8_next_hint=0\n"),
    "no-pacing": ("ADAPTIVE", "OUTER_LOOP", V8 + "v8_pacing=0\n"),
    "no-outer-loop": ("ADAPTIVE", "OUTER_LOOP", V8 + "v8_outer_loop=0\n"),
    "fixed-sf": ("ADAPTIVE", "FIXED_LINK", V8),
}
ALOHA_SETTINGS = tuple((sf, delay) for sf in (7, 8, 9, 10) for delay in (0, 2, 5, 10, 20, 30, 60))
TDMA_STEPS = (0, 1, 2)
# Selected by select_settings(). SF and delay bound in seconds of ALOHA, and SF steps of fixed TDMA.
TUNED = {
    "16-on": (9, 10, 1),
    "16-half": (10, 10, 1),
    "16-weak": (10, 10, 1),
    "16-duty": (9, 5, 0),
    "16-duty-on": (9, 5, 0),
    "64-on": (9, 10, 1),
    "64-half": (9, 10, 1),
    "64-weak": (10, 10, 2),
    "64-duty": (9, 10, 0),
    "64-duty-on": (9, 10, 0),
    "128-on": (9, 10, 0),
    "128-half": (9, 10, 0),
    "128-weak": (9, 10, 0),
    "128-duty": (9, 10, 0),
    "128-duty-on": (9, 10, 0),
    "64-poisson": (9, 0, 1),
    "64-log": (9, 0, 1),
    "64-on-fifo": (9, 10, 1),
    "64-half-fifo": (9, 10, 0),
    "128-on-fifo": (9, 10, 0),
    "128-half-fifo": (9, 10, 0),
    "64-restart": (9, 10, 1),
    "64-burst": (9, 10, 1),
    "64-walk": (10, 10, 2),
    "64-threshold-low": (10, 10, 2),
    "64-threshold-high": (10, 10, 2),
}
ALOHA_ARMS = ("aloha", "aloha-sf10")
V7_ARMS = ("v7-rotation", "v7-freshness")
DUTY_CELLS = tuple(cell for cell in CELLS if "duty" in cell)
ABLATION_ARMS = {"hint": "no-hint", "pacing": "no-pacing", "outer-loop": "no-outer-loop"}
H5_CELLS = {"hint": tuple(CELLS), "pacing": DUTY_CELLS, "outer-loop": tuple(THRESHOLD_ERRORS)}
FIELDS = {
    "age/T": "powered_age_norm",
    "unreset/T": "raw_age_norm",
    "age_s": "powered_age_s",
    "over_2T": "over_two_periods",
    "delivered": "app_delivery_ratio",
    "gw_tx_s/h": "gw_tx_s_per_h",
    "client_tx_s/h": "client_tx_s_per_h_mean",
    "return_s": "return_delay_mean_s",
    "longest_poll_wait_s": "longest_poll_wait_s",
}


def read_row(path):
    with path.open(encoding="ascii", newline="") as stream:
        return next(csv.DictReader(stream))


def aloha_options(setting):
    return "aloha_sf={}\naloha_delay_max_s={}\n".format(*setting)


def arm_options(cell, arm):
    """Scenario lines of an arm. The tuned baselines have their own setting in each cell."""
    options = ARMS[arm][2]
    if arm == "aloha":
        options += aloha_options(TUNED[cell][:2])
    elif arm in ("fixed-tdma", "fixed-tdma-gated"):
        options += f"fixed_link_step={TUNED[cell][2]}\n"
    return options


def simulate(engine, cell, arm, seed, options=None):
    access, sf, _ = ARMS[arm]
    if options is None:
        options = arm_options(cell, arm)
    with tempfile.TemporaryDirectory(prefix="v8-run-") as tmp:
        path = Path(tmp)
        scenario = path / "scenario.txt"
        if sf == "OUTER_LOOP" and cell in THRESHOLD_ERRORS:
            options += f"v8_threshold_error={THRESHOLD_ERRORS[cell]}\n"
        scenario.write_text(CELLS[cell] + options, encoding="ascii")
        command = [str(engine), "--scenario", str(scenario), "--sf-policy", sf,
                   "--access", access, "--seed", str(seed), "--out", tmp]
        result = subprocess.run(command, capture_output=True, text=True, timeout=120)
        if result.returncode:
            raise RuntimeError(f"{cell}/{arm}/{seed}: {result.stderr}")
        row = read_row(path / "run.csv") | read_row(path / "power.csv")
        if row["evidence"] != "MODEL" or row["feasible"] != "1":
            raise RuntimeError(f"{cell}/{arm}/{seed}: check feasibility and evidence")
        values = {name: float(row[key]) if row[key] else None for name, key in FIELDS.items()}
        if arm in ALOHA_ARMS:
            values["longest_poll_wait_s"] = None
        if values["age/T"] is None or not math.isfinite(values["age/T"]) or values["age/T"] <= 0:
            raise RuntimeError(f"{cell}/{arm}/{seed}: primary outcome must be finite and positive")
        return values


def select_settings(engine, jobs):
    """Sweep every baseline setting in every cell with the test seeds."""
    settings = [("aloha", *setting, aloha_options(setting)) for setting in ALOHA_SETTINGS]
    settings += [("fixed-tdma", step, "", V8 + f"fixed_link_step={step}\n") for step in TDMA_STEPS]
    runs = {}  # Cells that differ only in the thresholds of OUTER_LOOP share their runs.
    for cell, scenario in CELLS.items():
        for setting in settings:
            for seed in TEST_SEEDS:
                runs.setdefault((scenario, setting, seed), cell)
    with ThreadPoolExecutor(jobs) as pool:
        ages = dict(zip(runs, pool.map(lambda run: simulate(
            engine, runs[run], run[1][0], run[2], run[1][3])["age/T"], runs), strict=True))
    return [{"cell": cell, "arm": setting[0], "sf_or_step": setting[1], "delay_max_s": setting[2],
             **{f"seed_{seed}": f"{ages[scenario, setting, seed]:.6g}" for seed in TEST_SEEDS}}
            for cell, scenario in CELLS.items() for setting in settings]


def selected(rows):
    """Smallest geometric mean of age/T for each cell. The first setting wins a tie."""
    best = {}
    for row in rows:
        key = row["cell"], row["arm"]
        score = statistics.fmean(math.log(float(row[f"seed_{seed}"])) for seed in TEST_SEEDS)
        if key not in best or score < best[key][0]:
            best[key] = score, row
    table = {}
    for cell in CELLS:
        aloha, fixed = best[cell, "aloha"][1], best[cell, "fixed-tdma"][1]
        table[cell] = int(aloha["sf_or_step"]), int(aloha["delay_max_s"]), int(fixed["sf_or_step"])
    return table


def study_arms():
    return [(cell, arm) for cell in CELLS for arm in ARMS
            if arm != "fixed-tdma-gated" or cell in DUTY_CELLS]


def log_ratios(rows, seeds, cell, numerator, denominator, reference_cell=None):
    return [math.log(rows[cell, numerator, seed]["age/T"] /
                     rows[reference_cell or cell, denominator, seed]["age/T"]) for seed in seeds]


def ablation_ratios(rows, seeds, pacing_cells=CELLS):
    return {part: {cell: log_ratios(rows, seeds, cell, arm, "adaptive")
                   for cell in (pacing_cells if part == "pacing" else CELLS)}
            for part, arm in ABLATION_ARMS.items()}


def pool_ratios(by_cell):
    return [statistics.fmean(pair) for pair in zip(*by_cell, strict=True)]


def paired_tests(rows, seeds):
    large = [cell for cell in CELLS if int(cell.split("-")[0]) >= 64]
    small = [cell for cell in CELLS if cell.startswith("16-")]
    ablations = ablation_ratios(rows, seeds)
    families = {
        "H1": ({f"{cell}/{arm}": log_ratios(rows, seeds, cell, arm, "adaptive")
                for cell in CELLS for arm in V7_ARMS}, 1, True),
        "H2": ({cell: log_ratios(rows, seeds, cell, "fixed-tdma", "adaptive") for cell in large}, 1, True),
        "H3": ({cell: log_ratios(rows, seeds, cell, "aloha", "adaptive") for cell in CELLS}, 1, True),
        "H4": ({cell: log_ratios(rows, seeds, cell, "fixed-tdma", "adaptive") for cell in small}, 1 / 1.02, True),
        "H5": ({part: pool_ratios(ablations[part][cell] for cell in cells)
                for part, cells in H5_CELLS.items()}, 1, True),
        "H6": ({cell: log_ratios(rows, seeds, cell, "adaptive", "adaptive", "64-weak")
                for cell in THRESHOLD_ERRORS}, 1.05, False),
    }
    return families, ablations


def ratio_interval(values):
    mean, half = mean_interval(values)
    return math.exp(mean), math.exp(mean - half), math.exp(mean + half)


def directional_p(values, margin, greater):
    difference = statistics.fmean(values) - math.log(margin)
    if not greater:
        difference = -difference
    error = statistics.stdev(values) / math.sqrt(len(values))
    if error == 0:
        return 0.0 if difference > 0 else 1.0
    t = difference / error
    df = len(values) - 1
    tail = 0.5 * _regularized_beta(df / (df + t * t), df / 2, 0.5)
    return tail if t >= 0 else 1 - tail


def write_report(stream, engine, rows, seeds, jobs):
    def git(*args):
        return subprocess.check_output(["git", *args], cwd=ROOT, text=True).strip()

    mode = "TEST SEEDS" if seeds == TEST_SEEDS else "HELD-OUT SEEDS"
    print(f"MODEL | {mode} | {len(seeds)} pairs per comparison | {seeds[0]}–{seeds[-1]}", file=stream)
    print(f"Commit {git('rev-parse', 'HEAD')} ({'dirty' if git('status', '--porcelain') else 'clean'})", file=stream)
    print(f"Engine {engine.name} | SHA-256 {hashlib.sha256(engine.read_bytes()).hexdigest()} | jobs {jobs}", file=stream)
    print("Engine flags --scenario FILE --sf-policy SF --access ACCESS --seed SEED --out DIR", file=stream)
    print("arm,access,sf,scenario_overrides", file=stream)
    for arm, (access, sf, options) in ARMS.items():
        print(f"{arm},{access},{sf},{' '.join(options.splitlines())}", file=stream)
    print("cell,aloha_sf,aloha_delay_max_s,fixed_link_step (aloha, and fixed-tdma with its gated control)", file=stream)
    for cell, setting in TUNED.items():
        print(",".join(map(str, (cell, *setting))), file=stream)
    print("fixed-tdma-gated runs only in duty cells. Threshold offsets apply only to OUTER_LOOP.", file=stream)
    print("FIXED_TDMA sends one-shot DATA. v8-rotation-fixed carries ACKs. ALOHA uses a single SF.", file=stream)
    print("cell,scenario", file=stream)
    for cell, scenario in CELLS.items():
        suffix = f" v8_threshold_error={THRESHOLD_ERRORS[cell]}" if cell in THRESHOLD_ERRORS else ""
        print(f"{cell},{' '.join(scenario.splitlines())}{suffix}", file=stream)

    print("\nArithmetic means over seeds (NA if unavailable in any pair)", file=stream)
    print(",".join(("cell", "arm", *FIELDS)), file=stream)
    for cell, arm in study_arms():
        columns = [[rows[cell, arm, seed][field] for seed in seeds] for field in FIELDS]
        means = ["NA" if None in values else f"{statistics.fmean(values):.6g}" for values in columns]
        print(",".join((cell, arm, *means)), file=stream)

    families, ablations = paired_tests(rows, seeds)
    print("\nHypothesis tests | reference / ADAPTIVE for H1–H5 | error / no error for H6", file=stream)
    print("family,comparison,ratio,95%_low,95%_high,margin,one_sided_p,holm_p,verdict", file=stream)
    for name, (comparisons, margin, greater) in families.items():
        p_values = [directional_p(values, margin, greater) for values in comparisons.values()]
        passes = 0
        for (label, values), p, adjusted in zip(comparisons.items(), p_values, holm_bonferroni(p_values), strict=True):
            ratio, low, high = ratio_interval(values)
            supported = adjusted < 0.05
            passes += supported
            opposite = high < margin if greater else low > margin
            verdict = "SUPPORTED" if supported else "NOT SUPPORTED"
            if opposite:
                verdict += " (CI beyond margin in the opposite direction)"
            print(f"{name},{label},{ratio:.6g},{low:.6g},{high:.6g},{margin:.6g},{p:.6g},{adjusted:.6g},{verdict}",
                  file=stream)
        total = len(comparisons)
        verdict = "SUPPORTED" if passes == total else "NOT SUPPORTED"
        print(f"{name} {verdict} ({passes}/{total} comparisons passed Holm)", file=stream)
    print("\nH1 younger wire v7 reference by geometric mean (descriptive)", file=stream)
    print("cell,arm,ratio", file=stream)
    comparisons = families["H1"][0]
    lower_at_least_three = 0
    for cell in CELLS:
        intervals = {arm: ratio_interval(comparisons[f"{cell}/{arm}"]) for arm in V7_ARMS}
        better = min(intervals, key=lambda arm: intervals[arm][0])
        lower_at_least_three += all(low >= 3 for _, low, _ in intervals.values())
        print(f"{cell},{better},{intervals[better][0]:.6g}", file=stream)
    print(f"H1 both lower 95% bounds >= 3 in {lower_at_least_three}/{len(CELLS)} cells", file=stream)

    print("\nH5 all-cell pooled ratios (descriptive)", file=stream)
    print("ablation,cells,ratio,95%_low,95%_high", file=stream)
    for part, by_cell in ablations.items():
        interval = ",".join(f"{x:.6g}" for x in ratio_interval(pool_ratios(by_cell.values())))
        print(f"{part},{len(by_cell)},{interval}", file=stream)

    print("\nH5 per-cell intervals (descriptive)", file=stream)
    print("ablation,cell,ratio,95%_low,95%_high", file=stream)
    for ablation, by_cell in ablations.items():
        for cell, values in by_cell.items():
            interval = ",".join(f"{x:.6g}" for x in ratio_interval(values))
            print(f"{ablation},{cell},{interval}", file=stream)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("engine", type=Path)
    parser.add_argument("--out", type=Path, required=True, help="Directory for rows.csv.gz and report.txt, or selection.csv")
    parser.add_argument("--jobs", type=int, choices=range(1, 5), default=2)
    parser.add_argument("--test-seeds", action="store_true", help="Use only seeds 61 through 65")
    parser.add_argument("--select", action="store_true",
                        help="Only sweep the baseline settings on the test seeds and print the table TUNED")
    args = parser.parse_args()
    if args.select:
        rows = select_settings(args.engine.resolve(), args.jobs)
        args.out.mkdir(parents=True, exist_ok=True)
        with (args.out / "selection.csv").open("w", encoding="ascii", newline="") as stream:
            writer = csv.DictWriter(stream, rows[0], lineterminator="\n")
            writer.writeheader()
            writer.writerows(rows)
        for cell, setting in selected(rows).items():
            print(f'    "{cell}": {setting},')
        return
    seeds = TEST_SEEDS if args.test_seeds else SEEDS
    engine = args.engine.resolve()
    jobs = [(cell, arm, seed) for cell, arm in study_arms() for seed in seeds]
    with ThreadPoolExecutor(args.jobs) as pool:
        rows = dict(zip(jobs, pool.map(lambda job: simulate(engine, *job), jobs), strict=True))

    args.out.mkdir(parents=True, exist_ok=True)
    with gzip.open(args.out / "rows.csv.gz", "wt", encoding="ascii", newline="") as stream:
        writer = csv.writer(stream)
        writer.writerow(("cell", "arm", "seed", *FIELDS))
        for job, row in rows.items():
            writer.writerow((*job, *(row[field] for field in FIELDS)))
    report = args.out / "report.txt"
    with report.open("w", encoding="utf-8") as stream:
        write_report(stream, engine, rows, seeds, args.jobs)
    print(f"Wrote {len(rows)} MODEL rows and {report}")


if __name__ == "__main__":
    main()
