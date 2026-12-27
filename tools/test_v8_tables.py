# SPDX-License-Identifier: GPL-3.0-only
"""The tables of the report and of both READMEs hold the numbers of the archived runs."""
import io
import json
from math import log
from pathlib import Path
import re
from statistics import fmean
import tempfile
import unittest

from tools import v8_study, v8_tables

ROOT = Path(__file__).resolve().parents[1]
SEEDS = range(9400, 9440)  # Of the archived run that the report uses. v8_study.SEEDS belongs to the next plan.
README_ROWS = ("16-on", "128-on", "64-half", "64-poisson", "16-duty-on", "128-duty-on")


class V8TablesTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.rows = v8_tables.load()
        assert {seed for *_, seed in cls.rows} == set(SEEDS)
        cls.lines = [line for line in v8_tables.tables(cls.rows) if line.startswith("|")]
        cls.verdicts, cls.ratios, cls.at_least_three = v8_tables.read_report()
        # Rule of the plan: evidence in the opposite direction in one comparison refutes a hypothesis.
        text = v8_tables.REPORT.read_text(encoding="utf-8")
        cls.opposite = set(re.findall(r"^(H\d),.*CI beyond margin in the opposite direction", text, re.M))

    def status(self, family):
        passed, total = self.verdicts[family]
        return "REFUTED" if family in self.opposite else "SUPPORTED" if passed == total else "PARTIAL"

    def test_every_row_of_the_report(self):
        page = (ROOT / "docs/research/README.md").read_text(encoding="utf-8").splitlines()
        self.assertEqual(3 * 2 + 26 + 21 + 3, len(self.lines))
        for line in self.lines:
            with self.subTest(line=line):
                self.assertIn(line, page)

    def test_readme_rows(self):
        cells = {v8_tables.name(cell): cell for cell in v8_tables.CELLS}
        ages = {cells[line.split("|")[1].strip()]: "|".join(line.split("|")[2:6]) for line in self.lines
                if line.split("|")[1].strip() in cells and line.count("|") == 9}
        text = (ROOT / "README.md").read_text(encoding="utf-8")
        for cell in README_ROWS:
            with self.subTest(cell=cell):
                self.assertIn(f"|{ages[cell]}|", text)

    def test_previous_archives(self):
        for tag, first_seed, label, passed, at_least_three in (
                ("-first", 9100, "Earlier format", 26, 21), ("", 9200, "Earlier format", 26, 21),
                ("-v3", 9300, "Younger wire v7", 52, 20)):
            with self.subTest(tag=tag):
                stem = v8_tables.ARCHIVE / f"iteration-089-wire-v8{tag}"
                rows = v8_tables.load(f"{stem}-runs.csv.gz")
                self.assertEqual({key[2] for key in rows}, set(range(first_seed, first_seed + 40)))
                self.assertTrue(any(f"{label} / Adaptive" in line for line in v8_tables.tables(rows)))
                verdicts, _, count = v8_tables.read_report(f"{stem}-report.txt")
                self.assertEqual(verdicts["H1"], (passed, passed))
                self.assertEqual(count, at_least_three)

    def test_verdicts_of_the_plan(self):
        page = (ROOT / "docs/research/README.md").read_text(encoding="utf-8")
        self.assertEqual(6, len(self.verdicts))
        for family, (passed, total) in self.verdicts.items():
            word = self.status(family).capitalize()
            self.assertRegex(page, rf"\| `{family}` \| {word} \| {passed} of {total}")
        self.assertIn(f"Both lower bounds reach 3 in {self.at_least_three} scenarios.", page)

    def test_claims(self):
        plan = json.loads((ROOT / "tools/experiments/claims.json").read_text(encoding="utf-8"))
        claims = {c["id"]: c for c in plan["claims"]}
        for family, (passed, total) in self.verdicts.items():
            with self.subTest(family=family):
                claim, = [c for key, c in claims.items() if key.startswith(f"V8-{family}-")]
                self.assertEqual(self.status(family), claim["status"])
                self.assertEqual([(str(passed), str(total))], re.findall(r"(\d+) of (\d+) passed", claim["scope"]))
        for claim, key, pattern in (
                ("V8-H2-fixed-TDMA", ("H2", "128-duty-on"), "{0:.2f} [{1:.2f}, {2:.2f}]"),
                ("V8-H3-ALOHA", ("H3", "64-walk"), "{0:.2f} [{1:.2f}, {2:.2f}]")):
            self.assertIn(pattern.format(*self.ratios[key]), claims[claim]["scope"])
        ratios = {}
        for (family, comparison), values in self.ratios.items():
            if family == "H1":
                cell = comparison.split("/", 1)[0]
                ratios[cell] = min(ratios.get(cell, values[0]), values[0])
        self.assertIn(f"Ratio {min(ratios.values()):.2f} to {max(ratios.values()):.1f}",
                      claims["V8-H1-earlier-format"]["scope"])
        self.assertIn(f"both lower bounds reach 3 in {self.at_least_three}",
                      claims["V8-H1-earlier-format"]["scope"])

    def test_report_and_tables_of_the_current_plan(self):
        seeds = v8_study.TEST_SEEDS
        arms = v8_study.study_arms()
        values = {"v7-rotation": 5, "v7-freshness": 4, "no-pacing": 2, "aloha-sf10": 3, "fixed-tdma-base": 1.5}
        rows = {(cell, arm, seed): dict.fromkeys(v8_study.FIELDS, values.get(arm, 1))
                for cell, arm in arms for seed in seeds}
        report = io.StringIO()
        v8_study.write_report(report, Path(__file__), rows, seeds, 1)
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "report.txt"
            path.write_text(report.getvalue(), encoding="utf-8")
            verdicts, ratios, at_least_three = v8_tables.read_report(path)
        self.assertEqual(verdicts["H1"], (52, 52))
        self.assertEqual(ratios["H1", "16-on/v7-rotation"], (5, 5, 5))
        self.assertEqual(ratios["H1", "16-on/v7-freshness"], (4, 4, 4))
        self.assertEqual(at_least_three, 26)
        lines = list(v8_tables.tables(rows))
        self.assertTrue(any("16, all on | 1.00 | 1.00 | 1.00 | 4.00 | 4.00" in line for line in lines))
        self.assertTrue(any("Fixed TDMA, Beacon-gated" in line for line in lines))
        sf, delay, step = v8_study.TUNED["16-on"]
        self.assertIn(f"| 16, all on | SF{sf}, {delay} s | 3.00 [3.00, 3.00] | 1.00 [1.00, 1.00] | {step} | "
                      "1.50 [1.50, 1.50] | 1.00 [1.00, 1.00] |", lines)
        self.assertFalse(any("Tuning" in line for line in v8_tables.tables(self.rows)))
        self.assertTrue(any("All 26 scenarios, pooled ratio" in line for line in lines))

    def ratio(self, cell, arm, reference="adaptive"):
        return v8_study.ratio_interval([
            log(self.rows[cell, arm, seed]["age/T"] / self.rows[cell, reference, seed]["age/T"]) for seed in SEEDS])

    def test_comparisons_outside_the_hypotheses(self):
        page = " ".join((ROOT / "docs/research/README.md").read_text(encoding="utf-8").split())
        learned = [self.ratio(cell, "no-hint", "v8-rotation") for cell in v8_study.CELLS]
        self.assertIn(f"in {sum(low > 1 for _, low, _ in learned)} of 26 scenarios and younger in "
                      f"{sum(high < 1 for *_, high in learned)}, by the 95 % intervals", page)
        self.assertIn("The largest ratio is {:.2f} [{:.2f}, {:.2f}]".format(*max(learned)), page)
        free = [cell for cell in v8_study.CELLS if cell not in v8_study.DUTY_CELLS]
        rotation = [self.ratio(cell, "v8-rotation-fixed", "fixed-tdma") for cell in free]
        younger = [ratio for ratio, _, high in rotation if high < 1]
        self.assertIn(f"in {len(younger)} of the {len(free)} scenarios without a limit, at "
                      f"{min(younger):.2f} to {max(younger):.2f} times the age", page)
        self.assertIn("{:.3f} [{:.3f}, {:.3f}]".format(*self.ratio("64-poisson", "v8-rotation-fixed")), page)
        fixed = [self.ratio(cell, "fixed-sf")[0] for cell in v8_study.CELLS]
        self.assertIn(f"below 1 in {sum(ratio < 1 for ratio in fixed)} of 26", page)
        for cell in ("64-walk", "64-burst"):
            self.assertIn("{:.2f} [{:.2f}, {:.2f}]".format(*self.ratio(cell, "fixed-sf")),
                          page.replace(" times as old", ""))

    def test_ranges_in_the_text(self):
        """Every range of ratios and every mean that the report states outside its tables."""
        page = " ".join((ROOT / "docs/research/README.md").read_text(encoding="utf-8").split())
        readme = " ".join((ROOT / "README.md").read_text(encoding="utf-8").split())
        chinese = (ROOT / "README.zh-CN.md").read_text(encoding="utf-8")
        cells, duty = tuple(v8_study.CELLS), v8_study.DUTY_CELLS
        queue = tuple(cell for cell in cells if cell.endswith("fifo"))
        small = tuple(cell for cell in cells if cell.startswith("16-"))
        large = tuple(cell for cell in cells if cell not in small)
        free = tuple(cell for cell in cells if cell not in duty)
        point = lambda arm, cell, reference="adaptive": self.ratio(cell, arm, reference)[0]
        v7 = lambda cell: min(point(arm, cell) for arm in v8_study.V7_ARMS)
        mean = lambda cell, arm, field: fmean(self.rows[cell, arm, seed][field] for seed in SEEDS)

        def span(values, scale=v8_tables.number, word="to"):
            values = list(values)
            return f"{scale(min(values))} {word} {scale(max(values))}"
        two = "{:.2f}".format
        percent = lambda value: f"{100 * (value - 1):.1f}"
        whole = lambda value: f"{100 * (value - 1):.0f}"
        plain = [cell for cell in free if cell not in queue and cell != "64-walk"]
        others = [cell for cell in cells if cell != "64-walk"]
        hint = [cell for cell in large if cell not in queue and cell != "64-poisson"]
        everything, limited = span(map(v7, cells)), span([point("fixed-tdma", c) for c in duty], two)
        calendar = f"{min(point('fixed-tdma', c) for c in plain):.2f} to {point('fixed-tdma', '64-walk'):.2f} times"
        queued = f"{point('fixed-tdma', '128-half-fifo'):.2f} and {point('fixed-tdma', '128-on-fifo'):.2f} times"
        aloha = span([point("aloha", c) for c in others], two)
        without_hint = f"{span([point('no-hint', c) for c in hint], percent)} % higher"
        with_queue = f"{span([point('no-hint', c) for c in queue], two)} times as"
        seconds = f"{mean('64-half', 'v7-rotation', 'age_s'):.0f} to {mean('64-half', 'adaptive', 'age_s'):.0f} s"
        delivered = [f"{100 * mean('128-duty-on', arm, 'delivered'):.1f} %" for arm in ("fixed-tdma", "adaptive")]
        for text in (everything, limited, calendar, queued, aloha, without_hint, with_queue, seconds, *delivered):
            with self.subTest(text=text):
                self.assertIn(text, page)
                if text != everything:
                    self.assertIn(text, readme)
        for values in ([v7(c) for c in small], [v7(c) for c in large]):
            self.assertIn(span(values), readme)
            self.assertIn(span(values, word="至"), chinese)
        for values in ([point("fixed-tdma", c) for c in duty], [point("aloha", c) for c in others],
                       [point("no-hint", c) for c in queue]):
            self.assertIn(span(values, two, "至"), chinese)
        for text in (
                span(v7(c) for c in small if c in free), span(v7(c) for c in large if c in plain or c == "64-walk"),
                span(map(v7, duty)), span(map(v7, queue)),
                f"{span([point('aloha', c) for c in small if c in free], two)} times as old with 16 Clients",
                f"{span([point('aloha', c) for c in large if c in plain or c in queue], two)} times with 64 or 128",
                f"{span([point('aloha', c) for c in duty], two)} times at 1 %",
                "{:.2f} [{:.2f}, {:.2f}] times the age".format(*self.ratio("64-walk", "aloha")),
                f"{100 * mean('64-walk', 'adaptive', 'delivered'):.1f} against {100 * mean('64-walk', 'aloha', 'delivered'):.1f} %",
                f"{100 * mean('64-walk', 'adaptive', 'over_2T'):.1f} against {100 * mean('64-walk', 'aloha', 'over_2T'):.1f} %",
                "In seconds it is older, {:.2f} [{:.2f}, {:.2f}] times.".format(*v8_study.ratio_interval([
                    log(self.rows["64-walk", "aloha", seed]["age_s"] / self.rows["64-walk", "adaptive", seed]["age_s"])
                    for seed in SEEDS])),
                f"at most {max(point('v8-rotation', c) for c in cells if c not in queue):.2f} times as old with the newest-record",
                "younger in {} of the 40 seeds".format(sum(self.rows["64-walk", "aloha", seed]["age/T"]
                    < self.rows["64-walk", "adaptive", seed]["age/T"] for seed in SEEDS)),
                f"{span([point('v8-rotation', f'{n}-{k}') for n in (64, 128) for k in ('on', 'half', 'weak')], whole)} % older",
                f"{span([point('v8-rotation', c) for c in duty if c in large], whole)} % older at 1 %",
                f"{span([point('v8-rotation', c) for c in queue], two)} times as old",
                f"{span([point('no-hint', c, 'v8-rotation') for c in duty if c in large], two)} times the age",
                f"{percent(point('no-outer-loop', '64-threshold-low'))} % older when assumed",
                f"{percent(point('no-outer-loop', '64-threshold-high'))} % older when they",
                f"{percent(1 / point('no-outer-loop', '128-duty'))} % on and off and "
                f"{percent(1 / point('no-outer-loop', '128-duty-on'))} % with all",
                "up to {} % outside".format(percent(1 / min(point("no-outer-loop", c) for c in cells if "threshold" not in c
                                                            and c not in ("128-duty", "128-duty-on")))),
                span([mean(c, "aloha", "client_tx_s/h") / mean(c, "adaptive", "client_tx_s/h") for c in free], "{:.1f}".format),
                f"Adaptive Mode reaches {mean('16-on', 'adaptive', 'age/T'):.3f}",
                f"mean age of {mean('128-duty-on', 'adaptive', 'age_s'):.0f} and {mean('128-duty-on', 'fixed-tdma', 'age_s'):.0f} s",
                f"delivers {100 * mean('128-duty-on', 'fixed-tdma-gated', 'delivered'):.1f} % and its age rises to "
                f"{mean('128-duty-on', 'fixed-tdma-gated', 'age_s'):.0f} s",
                "still {} and {} % younger".format(*(f"{100 * (1 - point('fixed-tdma-gated', c)):.1f}" for c in ("16-duty", "16-duty-on")))):
            with self.subTest(text=text):
                self.assertIn(text, page)

    def test_planned_secondary_outcomes(self):
        """The age without the reset at power-on and the return after a power loss."""
        page = " ".join((ROOT / "docs/research/README.md").read_text(encoding="utf-8").split())
        available = lambda cell: self.rows[cell, "adaptive", SEEDS[0]]["return_s"] not in ("", None)

        def interval(cell, arm, field):
            return v8_study.ratio_interval([log(float(self.rows[cell, arm, seed][field]) /
                                                float(self.rows[cell, "adaptive", seed][field])) for seed in SEEDS])
        for cell, arm, field in (
                ("128-duty", "aloha", "unreset/T"), ("128-duty", "v8-rotation", "unreset/T"),
                ("64-poisson", "v8-rotation", "unreset/T"), ("128-weak", "fixed-tdma", "unreset/T"),
                ("64-poisson", "fixed-tdma", "unreset/T"), ("128-duty", "v8-rotation", "return_s"),
                ("128-weak", "v8-rotation", "return_s"), ("128-duty", "fixed-tdma", "return_s")):
            with self.subTest(cell=cell, arm=arm, field=field):
                self.assertIn("{:.3f} [{:.3f}, {:.3f}]".format(*interval(cell, arm, field)), page)
        # No other comparison changes its direction.
        changed = set()
        for cell in v8_study.CELLS:
            for arm in ("aloha", "v8-rotation", "fixed-tdma"):
                (_, low, high), (_, below, above) = interval(cell, arm, "age/T"), interval(cell, arm, "unreset/T")
                if (low > 1 and above < 1) or (high < 1 and below > 1):
                    changed.add((cell, arm))
        self.assertEqual({("128-duty", "aloha"), ("128-duty", "v8-rotation"), ("64-poisson", "v8-rotation")}, changed)
        returns = [cell for cell in v8_study.CELLS if available(cell)]
        sooner = [cell for cell in returns if interval(cell, "v8-rotation", "return_s")[2] < 1]
        self.assertIn(f"sooner in {len(sooner)} of {len(returns)} scenarios with power loss", page)

    def test_gated_calendar(self):
        page = (ROOT / "docs/research/README.md").read_text(encoding="utf-8")
        for cell in v8_study.DUTY_CELLS:
            with self.subTest(cell=cell):
                ages = " | ".join(v8_tables.number(fmean(self.rows[cell, arm, seed]["age/T"] for seed in SEEDS))
                                  for arm in ("adaptive", "fixed-tdma", "fixed-tdma-gated"))
                ratios = " | ".join("{:.3f} [{:.3f}, {:.3f}]".format(*self.ratio(cell, arm))
                                    for arm in ("fixed-tdma", "fixed-tdma-gated"))
                self.assertIn(f"| {v8_tables.name(cell)} | {ages} | {ratios} |", page)
        for cell in ("16-duty", "16-duty-on"):
            self.assertIn("{:.3f} [{:.3f}, {:.3f}]".format(*self.ratio(cell, "fixed-tdma-gated", "fixed-sf")),
                          " ".join(page.split()))

    def test_longest_waits_of_the_bound_claim(self):
        plan = json.loads((ROOT / "tools/experiments/claims.json").read_text(encoding="utf-8"))
        scope, = [c["scope"] for c in plan["claims"] if c["id"] == "V8-bound"]
        waits = {duty: max(row["longest_poll_wait_s"] for (cell, arm, _), row in self.rows.items()
                           if arm == "adaptive" and ("duty" in cell) == duty) for duty in (False, True)}
        self.assertIn(f"longest wait was {waits[False]:,.0f} s without a limit", scope)
        self.assertIn(f"{waits[True]:,.0f} s at 1 %", scope)

if __name__ == "__main__":
    unittest.main()
