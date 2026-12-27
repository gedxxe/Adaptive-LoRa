# SPDX-License-Identifier: GPL-3.0-only
"""Compare the wire-v7 numbers of the claim table with the retained runs."""
import json
from pathlib import Path
import statistics
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from tools import baseline_study, second_study  # noqa: E402
from tools.experiments import report_tables as tables  # noqa: E402
from tools.experiments.config import load_config  # noqa: E402
from tools.experiments.contrasts import fnv1a64  # noqa: E402
from tools.experiments.stats import holm_bonferroni, mean_interval, wilcoxon_signed_rank  # noqa: E402

GRID_REPORT = tables.LOGS / "iteration-088-grid-grant-report.log"
NEW_SEEDS = tables.LOGS / "iteration-088-grid-new-seeds-runs.csv.gz"

QUOTED = """\
aoi_norm_mean: 17 scenarios, 14 after merging equal ones, lower 16, higher 1, interval includes 0 in 0; change -35.5 to 8.4 %, median -20.4 %
gw_tx_s_per_h: 17 scenarios, 13 after merging equal ones, lower 2, higher 13, interval includes 0 in 2; change -0.7 to 28.1 %, median 5.4 %
aoi_norm_mean: 12 scenarios, 12 after merging equal ones, lower 12, higher 0, interval includes 0 in 0; change -53.2 to -7.9 %, median -20.0 %
+23.1 [17.9, 28.3] profile=model_100000
population_phase=population=128 / phase=restart,aoi_norm_mean: 85.25, 82.11, -3.14, [-7.09, 0.81], [-6.50, 0.02], 1.000
"""
ONE, FRESH, ROT = "WF_SILENT_LOSS", "FRESHNESS", "ROTATION"
AGE = "live_aoi_norm_mean"
fmean = statistics.fmean


def interval(values, digits=3):
    mean, half = mean_interval(values)
    return f"{mean:.{digits}f} [{mean - half:.{digits}f}, {mean + half:.{digits}f}]"


def votes(differences):
    signs = [tables.sign(*mean_interval(d)) for d in differences]
    return [signs.count(name) for name in ("lower", "higher", "open")]


def duty_plan():
    """Iteration 068, first plan: {scenario: {rule: {seed: row}}} where the duty limit defers frames."""
    runs = {}
    for r in tables.read(tables.LOGS / "iteration-068-duty-initial/runs.csv.gz"):
        runs.setdefault(r["scenario_hash"], {}).setdefault(r["access"], {})[r["seed"]] = r
    return {k: by for k, by in runs.items() if any(float(r["frames_deferred_per_h"] or 0) for r in by[FRESH].values())}


class ReportTablesTest(unittest.TestCase):
    def test_fixed_sf_report_matches_the_log(self):
        log = GRID_REPORT.read_text(encoding="utf-8")
        fixed_sf = log.split("\n", 1)[1].split("\n$ ", 1)[0].rstrip() + "\n"
        out = []
        for section in (tables.grid_tables, tables.rule_tables, tables.steady_tables, tables.replacement_tables):
            section(out)
        self.assertEqual(fixed_sf, "\n".join(out) + "\n")

    def test_new_seeds_give_the_same_verdicts(self):
        """All 48 interval verdicts agree and the increase passes Holm on the new seeds."""
        verdicts, paired = [], {}
        for path, seeds in ((tables.GRID, range(1, 21)), (NEW_SEEDS, range(7001, 7021))):
            runs = tables.grid(path)
            paired = {key: tables.paired(run, FRESH, ROT, "mean_norm_age", seeds) for key, run in runs.items()}
            verdicts.append({key: tables.sign(*mean_interval(values)) for key, values in paired.items()})
        self.assertEqual(48, len(verdicts[0]))
        self.assertEqual(*verdicts)
        adjusted = holm_bonferroni([wilcoxon_signed_rank(values)[0] for values in paired.values()])
        [(older, adjusted_p)] = [(key, p) for key, p in zip(paired, adjusted)
                                 if p < 0.05 and fmean(paired[key]) > 0]
        self.assertEqual((16, "US_FCC_15_249", "POISSON", "SF7"), older)

    def test_quoted_lines_come_from_the_logs(self):
        lines = tables.report().splitlines()
        for line in QUOTED.splitlines():
            with self.subTest(line=line):
                self.assertTrue(line in lines, "not printed by report_tables")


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
        self.assertScope("RQ1-fixed-SF", f"lower in {lower} scenarios")
        self.assertEqual(1, higher)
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
        gains = {"lower": [], "higher": [], "open": []}
        for run in runs.values():
            verdict = tables.sign(*mean_interval(tables.paired(run, FRESH, ROT, "mean_norm_age", seeds)))
            gains[verdict].append(100 * (1 - age(run, FRESH) / age(run, ROT)))
        lower = gains["lower"]
        (higher,) = gains["higher"]
        self.assertScope("RQ1-fixed-SF", f"by {min(lower):.1f} to {max(lower):.1f} %",
                         f"higher in one by {-higher:.1f} %")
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
        for by in duty_plan().values():
            self.assertLess(*(fmean(float(r["aoi_norm_mean"]) for r in by[rule].values()) for rule in ("DUTY_CALENDAR", "ALOHA")))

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
        gaps = [interval([a - b for a, b in zip(study.values(cell, FRESH, AGE), study.values(cell, ROT, AGE))]) for cell in older]
        still_open = [gap for gap in gaps if "[-" in gap]
        self.assertEqual(1, len(still_open))
        self.assertScope("RQ2-absent-Clients", f"+{still_open[0].replace(' [', ' with a 95 % interval of the mean that includes zero, [')}")
        for cells, total in ((live, "all six"), (absent, "18 of 18")):
            known = [100 * (study.mean(cell, FRESH, AGE) / study.mean(cell, "MW_PERIOD", AGE) - 1) for cell in cells]
            self.assertTrue(all(second_study.higher(study.tests[AGE][cell, FRESH, "MW_PERIOD"]) for cell in cells))
            self.assertScope("RQ1-other-rules", total, f"{min(known):.1f} to {max(known):.1f} % older")
        gap = {cell: study.tests["live_gap_max_s"][cell, FRESH, ROT] for cell in absent}
        longer = [cell for cell in absent if second_study.higher(gap[cell])]
        self.assertEqual(11, sum(map(second_study.lower, gap.values())))
        self.assertTrue(all("_free_" in cell for cell in longer))
        more = [100 * (study.mean(cell, FRESH, "live_gap_max_s") / study.mean(cell, ROT, "live_gap_max_s") - 1) for cell in longer]
        self.assertScope("RQ2-delivery-gap", f"in 11 of {len(absent)} scenarios and longer in {len(longer)}",
                         f"by {min(more):.1f} to {max(more):.1f} %")
        packed = [study.tests[AGE][cell, "LRP_SKIP", ROT] for cell in study.cells]  # The report: 19 lower, 5 inconclusive.
        self.assertEqual((19, 0), (sum(map(second_study.lower, packed)), sum(map(second_study.higher, packed))))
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
