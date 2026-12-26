# SPDX-License-Identifier: GPL-3.0-only
"""Compare the numbers of the report and of the claim table with the retained runs."""
import json
from pathlib import Path
import re
import statistics
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from tools import baseline_study, second_study  # noqa: E402
from tools.experiments import report_tables as tables  # noqa: E402
from tools.experiments.config import load_config  # noqa: E402
from tools.experiments.contrasts import contrasts, fnv1a64  # noqa: E402
from tools.experiments.stats import holm_bonferroni, mean_interval, wilcoxon_signed_rank  # noqa: E402

QUOTED = """\
mean_norm_age, seeds 1-20: lower 46, higher 2, interval includes 0 in 0
mean_norm_age, seeds 11-20: lower 46, higher 2, interval includes 0 in 0
mean_norm_age, Holm p < 0.05: lower 46, higher 2
mean_over_2T, seeds 1-20: lower 40, higher 2, interval includes 0 in 6
max_norm_age, seeds 1-20: lower 44, higher 1, interval includes 0 in 3
max_gap_s, seeds 1-20: lower 0, higher 48, interval includes 0 in 0
client_tx_s_per_h, seeds 1-20: lower 3, higher 41, interval includes 0 in 4
gateway_tx_s_per_h, seeds 1-20: lower 13, higher 27, interval includes 0 in 8
no duty rule, unequal periods: gain over Rotation Mode -1.9 to 28.4 %, median 17.6 %
1 % duty, 16 Clients: gain over Rotation Mode 12.4 to 22.1 %, median 17.1 %
1 % duty, 64 and 128 Clients: gain over Rotation Mode 16.5 to 28.4 %, median 22.1 %
1 % duty, 64 and 128 Clients: FRESHNESS - FR_UNIFORM lower 0, higher 10, interval includes 0 in 6
Freshness Mode: runs above their bound 0 of 960, largest wait / bound 0.615
Rotation Mode: runs with a wait above the largest sweep W 222, above N 0 of 960
MAX_AGE, 1 % duty, 64 and 128 Clients: lower 8, higher 2, interval includes 0 in 6; mean lower in 11 of 16; Holm lower 7, higher 0; change -3.0 to +2.0 %, median -1.4 %
MAX_AGE - FRESHNESS, max_gap_s, 1 % duty, 64 and 128 Clients: lower 12, higher 3, interval includes 0 in 1
MAX_AGE - FRESHNESS, max_norm_age, 1 % duty, 64 and 128 Clients: lower 15, higher 0, interval includes 0 in 1
336 h, 128 TWO_CLASS MIXED: Freshness Mode minus Rotation Mode -24.36 [-27.63, -21.09], -27.2 %
aoi_norm_mean: 17 scenarios, 14 after merging equal ones, lower 16, higher 1, interval includes 0 in 0; change -35.5 to 8.4 %, median -20.4 %
gw_tx_s_per_h: 17 scenarios, 13 after merging equal ones, lower 2, higher 13, interval includes 0 in 2; change -0.7 to 28.1 %, median 5.4 %
aoi_norm_mean: 12 scenarios, 12 after merging equal ones, lower 12, higher 0, interval includes 0 in 0; change -53.2 to -7.9 %, median -20.0 %
+23.1 [17.9, 28.3] profile=model_100000
population_phase=population=128 / phase=restart,aoi_norm_mean: 85.25, 82.11, -3.14, [-7.09, 0.81], [-6.50, 0.02], 1.000
"""
ONE, FRESH, ROT = "WF_SILENT_LOSS", "FRESHNESS", "ROTATION"
AGE = "live_aoi_norm_mean"
fmean = statistics.fmean


def numbers(text):
    """Signs, separators and trailing words vary between pages, the digits do not."""
    text = text.replace("\N{MINUS SIGN}", "-").replace("+", "")
    return re.findall(r"-?\d+(?:,\d{3})*(?:\.\d+)?", text)


def table_rows(page):
    """The numbers of each table row without its first cell."""
    return [numbers(line.split("|", 2)[2]) for line in page.splitlines() if line.startswith("| ")]


def interval(values, digits=3):
    mean, half = mean_interval(values)
    return f"{mean:.{digits}f} [{mean - half:.{digits}f}, {mean + half:.{digits}f}]"


def votes(differences):
    signs = [tables.sign(*mean_interval(d)) for d in differences]
    return [signs.count(name) for name in ("lower", "higher", "open")]


def grid_rows():
    runs, seeds = tables.grid(), range(1, 21)
    age = lambda k, policy: tables.column(runs[k], policy, "mean_norm_age", seeds)
    against = lambda rule: {(rule, k): tables.paired(run, FRESH, rule, "mean_norm_age", seeds) for k, run in runs.items()}
    adjust = lambda tests: dict(zip(tests, holm_bonferroni([wilcoxon_signed_rank(d)[0] for d in tests.values()])))
    kept = lambda tests, p: [sum(p[x] < 0.05 and s * fmean(tests[x]) > 0 for x in tests) for s in (-1, 1)]
    rotation, weight = against(ROT), against("FR_UNIFORM")
    rules = {}
    for rule in ("MAX_AGE", "FR_NO_LEARN", "FR_COST", "FR_UNIFORM", "FR_NO_REVISIT", "FR_NO_GUARD"):
        rules |= against(rule)
    weight_p, rules_p = adjust(weight), adjust(rules)
    for _, member in tables.REGIMES:
        part = [k for k in runs if member(k)]
        old, new = [fmean(age(k, ROT)) for k in part], [fmean(age(k, FRESH)) for k in part]
        gain = [100 * (1 - n / o) for n, o in zip(new, old)]
        yield (f"{len(part)} {votes(rotation[ROT, k] for k in part)[:2]} {min(old):.3f} {max(old):.3f} {min(new):.3f} "
               f"{max(new):.3f} {min(gain):.1f} {max(gain):.1f} {statistics.median(gain):.1f}")
        mine = {x: d for x, d in weight.items() if member(x[1])}
        points = [-100 * fmean(d) / o for d, o in zip(mine.values(), old)]
        yield f"{votes(mine.values())} {kept(mine, weight_p)} {min(points):.1f} {max(points):.1f}"
        cells = [str(len(part))]
        for rule in ("MAX_AGE", "FR_NO_LEARN", "FR_COST"):
            mine = {x: d for x, d in rules.items() if x[0] == rule and member(x[1])}
            cells.append(f"{votes(mine.values())} {kept(mine, rules_p)}")
        yield " ".join(cells)
    for clients, profile, traffic, sf in ((16, "US_FCC_15_249", "POISSON", "SF7"), (16, "US_FCC_15_249", "POISSON", "MIXED"),
                                          (64, "US_FCC_15_249", "TWO_CLASS", "MIXED"), (128, "US_FCC_15_249", "TWO_CLASS", "SF7"),
                                          (128, "ID_920_923", "TWO_CLASS", "SF7"), (128, "ID_920_923", "TWO_CLASS", "MIXED")):
        k = clients, profile, traffic, sf
        yield f"{fmean(age(k, ROT)):.3f} {fmean(age(k, FRESH)):.3f} {interval(rotation[ROT, k])}"
    for clients in (16, 64, 128):
        for sf in ("SF7", "MIXED"):
            part = [run for k, run in runs.items() if (k[0], k[3]) == (clients, sf)]
            duty = [run for k, run in runs.items() if (k[0], k[1], k[3]) == (clients, "ID_920_923", sf)]
            top = lambda chosen, policy, *names: max(max(tables.column(run, policy, n, seeds)) for run in chosen for n in names)
            waits = [top(duty, p, "max_gap_s", "first_poll_max_s", "open_gap_max_s") / 3600 for p in (ROT, FRESH)]
            yield (f"{top(part, ROT, 'max_gap_all_turns'):.0f} {top(part, FRESH, 'max_gap_all_turns'):.0f} "
                   f"{top(part, FRESH, 'max_bound_turns'):.0f} {waits[0]:.1f} {waits[1]:.1f}")


def adaptive_rows():
    archive = tables.LOGS / "iteration-066-experiments"
    for plan in ("eval_scheduling", "eval_sf_policy", "eval_robustness", "validation"):
        runs = tables.read(archive / f"{plan}-runs.csv.gz")
        table = contrasts(runs, *tables.MODES, "aoi_norm_mean")
        change = [100 * r["difference"] / r["mean_b"] for r in table]
        count = [tables.sign(r["difference"], r["t_high"] - r["difference"]) for r in table]
        count = [count.count(name) for name in ("lower", "higher", "open")]
        stats = [r for r in tables.read(archive / f"{plan}-stats.csv.gz")
                 if (r["metric"], r["sf_policy"], r["access"], r["reference_sf_policy"], r["reference_access"])
                 == ("aoi_norm_mean", *tables.MODES[0], *tables.MODES[1])]
        kept = [sum(float(r["holm_p"]) < 0.05 and s * float(r["mean_difference"]) > 0 for r in stats) for s in (-1, 1)]
        distinct = tables.merged(runs, *tables.MODES, "aoi_norm_mean")
        lower = distinct - count[1] - count[2]
        yield f"{len(table)} {count} {distinct} {lower} {count[1:]} {min(change):.1f} {max(change):.1f} {kept}"
        if plan == "eval_scheduling":
            for mean, digits in ((0.933, 3), (3.205, 3), (59.14, 2), (1.478, 3)):
                row = min(table, key=lambda r: abs(r["mean_b"] - mean))
                yield (f"{row['mean_b']:.{digits}f} {row['mean_a']:.{digits}f} {row['difference']:.{digits}f} "
                       f"{row['t_low']:.{digits}f} {row['t_high']:.{digits}f} {row['n']}")


def host_and_duty_rows():
    runs = {}
    for r in tables.read(tables.LOGS / "iteration-066-host-runs.csv"):
        runs.setdefault(r["scenario"], {}).setdefault(r["rule"], []).append(r)
    for scenario, by in runs.items():
        if scenario in ("timing_8ms", "timing_24ms", "timing_40ms"):  # One row with the fault-free scenario.
            continue
        old, new = ([float(r["aoi_norm_mean"]) for r in by[p]] for p in (ROT, FRESH))
        ratio = [fmean(float(r["app_delivery_ratio"]) for r in by[p]) for p in (ROT, FRESH)]
        yield (f"{fmean(old):.3f} {fmean(new):.3f} {interval([a - b for a, b in zip(new, old)])} "
               f"{ratio[0]:.3f} {ratio[1]:.3f}")
    for iteration in ("073", "076"):
        for r in tables.read(tables.LOGS / f"iteration-{iteration}-model-stats.csv"):
            levels = [v["level"] for v in json.loads(r["sweeps"]).values()]
            if r["metric"] == "aoi_norm_mean" and (iteration == "073" or "population=128" in str(levels)):
                names = "reference_mean", "candidate_mean", "mean_difference", "bootstrap_low", "bootstrap_high"
                yield " ".join(f"{float(r[name]):.2f}" for name in names) + f" {float(r['holm_p']):.3f}"


def duty_plan():
    """Iteration 068, first plan: {scenario: {rule: {seed: row}}} where the duty limit defers frames."""
    runs = {}
    for r in tables.read(tables.LOGS / "iteration-068-duty-initial/runs.csv.gz"):
        runs.setdefault(r["scenario_hash"], {}).setdefault(r["access"], {})[r["seed"]] = r
    return {k: by for k, by in runs.items() if any(float(r["frames_deferred_per_h"] or 0) for r in by[FRESH].values())}


def calendar_rows():
    for by in duty_plan().values():
        yield [fmean(float(r["aoi_norm_mean"]) for r in by[rule].values()) for rule in (ROT, FRESH, "ALOHA", "DUTY_CALENDAR")]


def study_rows():
    study = baseline_study.Study(baseline_study.load())
    weight, back = second_study.Part("weight"), second_study.Part("return")
    for size in ("16", "64", "128"):
        for limit, digits in (("free", 3), ("duty", 2)):
            cell = f"{size}_{limit}"
            yield " ".join(f"{study.mean(cell + '_all_live', arm, AGE):.{digits}f}" for arm in
                           (ROT, "LRP_SKIP", "MAX_AGE", ONE, FRESH, "MW_PERIOD", "QUEUE_GREEDY"))
            yield " ".join(f"{study.tests[AGE][f'{cell}_{kind}', FRESH, ROT][0]:.3f}" for kind in ("absent10", "absent25", "absent10_h2"))
            yield " ".join(f"{weight.mean(cell, arm, AGE):.{digits}f} {weight.mean(cell, arm, 'aoi_mean_s'):,.0f}"
                           for arm in (ONE, "FR_UNIFORM", FRESH))
    arms = ROT, FRESH, baseline_study.LIMIT
    for cell in back.cells:
        ages = [f"{back.mean(cell, arm, m):.2f}" for m in (second_study.DURING, second_study.AFTER) for arm in arms]
        delays = [f"{float(f'{back.mean(cell, arm, second_study.DELAY):.4g}'):,.0f}" for arm in arms]
        yield " ".join(ages + delays)


class ReportTablesTest(unittest.TestCase):
    def test_quoted_lines_come_from_the_logs(self):
        lines = tables.report().splitlines()
        for line in QUOTED.splitlines():
            with self.subTest(line=line):
                self.assertTrue(line in lines, "not printed by report_tables")

    def test_rows_of_the_report_come_from_the_runs(self):
        """Every result table of the report except those that test_scheduler_comparison.py checks."""
        page = table_rows((tables.ROOT / "docs/research/README.md").read_text(encoding="utf-8"))
        rows = [numbers(row) for part in (grid_rows, adaptive_rows, host_and_duty_rows, study_rows) for row in part()]
        self.assertEqual(12 + 6 + 6 + 8 + 9 + 4 + 18 + 8, len(rows))
        for row in rows:
            with self.subTest(row=row):
                self.assertTrue(row in page, "not in docs/research/README.md")

    def test_calendar_table_comes_from_the_runs(self):
        """The report shows the four scenarios without added control loss."""
        page = table_rows((tables.ROOT / "docs/research/README.md").read_text(encoding="utf-8"))
        rows = [numbers(" ".join(f"{age:.2f}" for age in ages)) for ages in calendar_rows()]
        self.assertEqual(8, len(rows))
        self.assertEqual(4, sum(row in page for row in rows))

    def test_a_changed_digit_is_found(self):
        page = table_rows("| 16 Clients | 1,020 s | \N{MINUS SIGN}0.5 to +2.0 % |\n")
        self.assertIn(numbers("1,020 -0.5 2.0"), page)
        for wrong in ("1,021 -0.5 2.0", "1,020 0.5 2.0", "1,020 -0.5 2.1"):
            self.assertNotIn(numbers(wrong), page)


class ClaimNumbersTest(unittest.TestCase):
    """The scope of a claim holds the numbers that the runs give."""

    @classmethod
    def setUpClass(cls):
        plan = json.loads((tables.ROOT / "tools/experiments/claims.json").read_text(encoding="utf-8"))
        cls.scope = {c["id"]: c["scope"].replace("\N{MINUS SIGN}", "-") for c in plan["claims"]}

    def assertScope(self, claim, *parts):
        for part in parts:
            with self.subTest(claim=claim, part=part):
                self.assertIn(part, self.scope[claim])

    def test_fixed_sf_claims(self):
        runs, seeds = tables.grid(), range(1, 21)
        votes_of = lambda metric, b, a=FRESH, member=lambda k: True: votes(
            tables.paired(run, a, b, metric, seeds) for k, run in runs.items() if member(k))
        lower, higher, _ = votes_of("mean_norm_age", ROT)
        self.assertScope("RQ1-fixed-SF", f"Lower in {lower} scenarios")
        self.assertEqual(2, higher)
        lower, higher, _ = votes_of("client_tx_s_per_h", ROT)
        self.assertScope("RQ2-airtime", f"higher in {higher} of 48 fixed-SF scenarios and lower in {lower}")
        lower, higher, _ = votes_of("gateway_tx_s_per_h", ROT)
        self.assertScope("RQ2-airtime", f"higher in {higher} of the 48 and lower in {lower}")
        large, small = (member for _, member in reversed(tables.REGIMES[2:]))
        lower, higher, _ = votes_of("mean_norm_age", FRESH, "MAX_AGE", large)
        self.assertScope("RQ1-other-rules", f"in {lower} of 16 scenarios with 64 or 128 Clients, a higher age in {higher}")
        lower, higher, _ = votes_of("mean_norm_age", "FR_UNIFORM", member=large)
        self.assertEqual(0, lower)
        self.assertScope("RQ3-weight-under-duty", f"raises the age in {higher} of 16 scenarios")
        lower, higher, _ = votes_of("mean_norm_age", "FR_UNIFORM", member=small)
        self.assertEqual(0, higher)
        self.assertScope("RQ3-weight-under-duty", f"lowers the age in {lower} of 8 scenarios")
        lower, _, still_open = votes_of("mean_norm_age", "FR_UNIFORM", member=tables.REGIMES[0][1])
        self.assertEqual(1, still_open)
        self.assertScope("RQ3-rate-weight", f"lower in {lower} of 18")

    def test_fixed_sf_ranges(self):
        """Gain, bound, longest wait, replacement and 336 h numbers of the fixed-SF claims."""
        runs, seeds = tables.grid(), range(1, 21)
        age = lambda run, policy: fmean(tables.column(run, policy, "mean_norm_age", seeds))
        gain = sorted(100 * (1 - age(run, FRESH) / age(run, ROT)) for run in runs.values())
        self.assertScope("RQ1-fixed-SF", f"by {gain[2]:.1f} to {gain[-1]:.1f} %", f"by {-gain[1]:.1f} and {-gain[0]:.1f} %")
        fresh = [run[FRESH, s] for run in runs.values() for s in seeds]
        ratio = max(int(r["max_gap_all_turns"]) / int(r["max_bound_turns"]) for r in fresh)
        self.assertLess(ratio, 1)
        self.assertScope("RQ2-bound", f"In {len(fresh)} model runs", f"largest ratio was {ratio:.3f}")
        duty = [run for (clients, profile, _, sf), run in runs.items() if (clients, profile, sf) == (128, "ID_920_923", "MIXED")]
        wait = {p: max(max(tables.column(run, p, name, seeds)) for run in duty for name in
                       ("max_gap_s", "first_poll_max_s", "open_gap_max_s")) / 3600 for p in (ROT, FRESH)}
        self.assertScope("RQ2-longest-gap", f"is {wait[FRESH]:.1f} h against {wait[ROT]:.1f} h")
        less = [100 * (1 - age(runs[k], p) / age(old, p)) for k, old in tables.grid(handoff="ONE_BEHIND").items() for p in (ROT, FRESH)]
        self.assertEqual(12, len(less))  # Six for each mode.
        self.assertScope("RQ1-replacement", f"{min(less):.0f} to {max(less):.0f} % lower in six")
        long = tables.grid(tables.LONG)
        gain = [100 * (1 - age(run, FRESH) / age(run, ROT)) for run in long.values()]
        self.assertScope("RQ2-steady-state", f"{min(gain):.0f} to {max(gain):.0f} % below")
        parts = [tables.bins([run[p, s] for s in seeds], p) for (_, _, _, sf), run in long.items() if sf == "MIXED" for p in (ROT, FRESH)]
        rise = [100 * (sum(b[6:]) - sum(b[:2])) / 2 / fmean(b) for b in parts]
        self.assertScope("RQ2-steady-state", f"rises by {min(rise):.0f} to {max(rise):.0f} %")

    def test_restart_claim(self):
        for r in tables.read(tables.LOGS / "iteration-076-model-stats.csv"):
            if r["metric"] == "aoi_norm_mean" and "population=128" in r["sweeps"]:
                mean, low, high = (f"{float(r[name]):.2f}" for name in ("mean_difference", "bootstrap_low", "bootstrap_high"))
                self.assertScope("RQ2-restart", f"{mean}, bootstrap interval [{low}, {high}]" if "restart" in r["sweeps"]
                                 else f"{mean} [{low}, {high}]", f"{float(r['holm_p']):.3f}")

    def test_weight_claim_with_adaptive_sf(self):
        runs = tables.read(tables.LOGS / "iteration-066-experiments/eval_scheduling-runs.csv.gz")
        ages = {}
        for r in runs:
            if r["sf_policy"] == "LEGACY" and r["feasible"] != "0":
                ages.setdefault(r["scenario_hash"], {}).setdefault(r["access"], []).append(float(r["aoi_norm_mean"]))
        means = [{rule: fmean(values) for rule, values in by.items()} for by in ages.values()]
        worst = max(100 * (by[FRESH] - by["FR_UNIFORM"]) / by[ROT] for by in means)
        self.assertScope("RQ3-weight-under-duty", f"at 10 % duty by {worst:.1f} % of the Rotation Mode age")

    def test_aloha_claim(self):
        ages = {}
        for r in tables.read(tables.LOGS / "iteration-066-experiments/eval_scheduling-runs.csv.gz"):
            if r["feasible"] != "0":
                ages.setdefault((r["clients"], r["scenario_hash"]), {}).setdefault((r["sf_policy"], r["access"]), []).append(r)
        for clients in ("16", "128"):
            means = [{p: fmean(float(r["aoi_norm_mean"]) for r in runs) for p, runs in rules.items()}
                     for (n, _), rules in ages.items() if n == clients and ("LEGACY", ROT) in rules
                     and float(rules["LEGACY", ROT][0]["frames_sent_per_h"]) < 20]
            for rules in means:
                aloha = rules.pop(("FIXED_LINK", "ALOHA"))
                least = int(10 * min(rules.values())) / 10
                self.assertScope("RQ1-ALOHA", f"is {aloha:.2f} against", f"at least {least}")
            self.assertTrue(means)

    def test_signed_calendar_claim(self):
        plan = duty_plan()
        paired = [[float(by["DUTY_CALENDAR"][s]["aoi_norm_mean"]) - float(by[FRESH][s]["aoi_norm_mean"]) for s in by[FRESH]]
                  for by in plan.values()]
        self.assertEqual([8, 0, 0], votes(paired))
        self.assertScope("RQ1-signed-calendar", "in all eight scenarios")
        found = [by for by in plan.values() if f"{fmean(float(r['aoi_norm_mean']) for r in by[FRESH].values()):.2f}" == "53.07"]
        self.assertEqual(1, len(found))
        mean = lambda rule, metric: fmean(float(r[metric]) for r in found[0][rule].values())
        self.assertScope("RQ1-signed-calendar", f"{mean('DUTY_CALENDAR', 'aoi_norm_mean'):.2f} against 53.07",
                         f"{mean('DUTY_CALENDAR', 'app_delivery_ratio'):.3f} against {mean(FRESH, 'app_delivery_ratio'):.3f}")

    def test_signed_calendar_against_no_duty_limit(self):
        """Unplanned: the calendar at 10 % duty against Freshness Mode without a limit, same seeds, sources and links."""
        cells = {}
        for s in load_config(tables.ROOT / "tools/experiments/configs/iteration_068_duty.json").scenarios:
            value = dict(line.split("=", 1) for line in s.text.splitlines())
            self.assertEqual("0", value["clock_drift_ppm"])
            cells[fnv1a64(s.text.encode())] = value["clients"], value["control_loss"], value.get("model_duty_ppm")
        ages = {}
        for r in tables.read(tables.LOGS / "iteration-068-duty-initial/runs.csv.gz"):
            ages.setdefault((*cells[r["scenario_hash"]], r["access"]), {})[r["seed"]] = float(r["aoi_norm_mean"])
        signs, common = [], set()
        for clients, loss in (("16", "0"), ("16", "0.1"), ("128", "0"), ("128", "0.1")):
            calendar, free = ages[clients, loss, "100000", "DUTY_CALENDAR"], ages[clients, loss, None, FRESH]
            seeds = sorted(set(calendar) & set(free))
            common.add(len(seeds))
            signs.append([calendar[s] - free[s] for s in seeds])
            if (clients, loss) == ("128", "0"):
                self.assertScope("RQ1-signed-calendar", f"{fmean(calendar[s] for s in seeds):.3f} against "
                                                        f"{fmean(free[s] for s in seeds):.3f} with 128 Clients")
        self.assertEqual(({20, 30}, [4, 0, 0]), (common, votes(signs)))
        self.assertScope("RQ1-signed-calendar", "over the 20 or 30 common seeds", "in all four scenarios")

    def test_study_claims(self):
        study = baseline_study.Study(baseline_study.load())
        live = [cell for cell in study.cells if cell.endswith("all_live")]
        absent = [cell for cell in study.cells if not cell.endswith("all_live")]
        older = [cell for cell in absent if second_study.higher(study.tests[AGE][cell, FRESH, ROT])]
        self.assertScope("RQ2-absent-Clients", f"In {len(older)} of {len(absent)} scenarios")
        known = [100 * (study.mean(cell, FRESH, AGE) / study.mean(cell, "MW_PERIOD", AGE) - 1) for cell in live]
        self.assertScope("RQ1-other-rules", f"{min(known):.1f} to {max(known):.1f} % older")
        younger = [second_study.lower(study.tests[AGE][cell, FRESH, "MAX_AGE"]) for cell in live]
        self.assertScope("RQ1-other-rules", f"MAX_AGE in {sum(younger)} of {len(live)} scenarios")
        longer = {arm: sum(second_study.higher(study.tests["live_gap_max_s"][cell, FRESH, arm]) for cell in live) for arm in ("MAX_AGE", ONE)}
        self.assertEqual({"MAX_AGE": 6, ONE: 5}, longer)
        for arm in (FRESH, ONE, "MAX_AGE"):
            gap = float(f"{study.mean('128_duty_all_live', arm, 'live_gap_max_s'):.4g}")
            self.assertScope("RQ2-delivery-gap", f"{gap:,.0f} s with")
        weight, back = second_study.Part("weight"), second_study.Part("return")
        first = weight.tests((AGE, "aoi_mean_s"))
        second = back.tests((second_study.DURING, second_study.AFTER, second_study.DELAY))
        self.assertEqual(144, second_study.adjust(first, second))
        for metric, name in ((AGE, "Normalized age"), ("aoi_mean_s", "Age in seconds")):
            rows = [first[metric, cell, "FR_UNIFORM", ONE] for cell in weight.cells]
            lower, higher = sum(map(second_study.lower, rows)), sum(map(second_study.higher, rows))
            self.assertScope("RQ1-second-estimate", f"{name}: lower in {lower}, higher in {higher}, inconclusive in {6 - lower - higher}")
        during = [cell for cell in back.cells if second_study.higher(second[second_study.DURING, cell, FRESH, ROT])]
        self.assertEqual(["16_free", "16_free_weak"], during)
        for cell in during:
            self.assertScope("RQ2-temporary-absence", f"{back.mean(cell, FRESH, second_study.DURING):.2f} against "
                                                      f"{back.mean(cell, ROT, second_study.DURING):.2f}")
        self.assertTrue(all(second_study.lower(second[second_study.AFTER, cell, FRESH, ROT]) for cell in back.cells))

    def test_host_airtime_claim(self):
        runs = {}
        for r in tables.read(tables.LOGS / "iteration-066-host-runs.csv"):
            runs.setdefault(r["scenario"], {}).setdefault(r["rule"], []).append(r)
        for metric, name in (("client_tx_s_mean", "Clients"), ("gateway_tx_s", "Gateway")):
            more = [100 * (fmean(float(r[metric]) for r in by[FRESH]) / fmean(float(r[metric]) for r in by[ROT]) - 1) for by in runs.values()]
            self.assertScope("RQ2-airtime", f"{name} {min(more):.1f} to {max(more):.1f} %")


if __name__ == "__main__":
    unittest.main()
