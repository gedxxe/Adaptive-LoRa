# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Keep the constants and formulas of the report tied to the code of the schedule."""
import csv
import gzip
import math
from pathlib import Path
import re
from statistics import fmean
import unittest

from tools.wire_v11_agreement_study import cluster_interval

ROOT = Path(__file__).resolve().parents[1]
PAGE = ROOT / "docs/research/README.md"
FIGURE = ROOT / "docs/research/figures/adaptive-algorithm.tex"
SCHEDULE = ROOT / "src/common/protocol/demand_schedule.h"
SPAN = ROOT / "src/common/protocol/span_schedule.h"


def compact(text):
    return re.sub(r"\s+", "", text.replace("\N{MINUS SIGN}", "-"))


class ResearchSyncTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.page = compact(PAGE.read_text(encoding="utf-8"))
        cls.figure = compact(FIGURE.read_text(encoding="utf-8"))
        cls.code = compact(SCHEDULE.read_text(encoding="utf-8"))
        cls.span = compact(SPAN.read_text(encoding="utf-8"))

    def value(self, name):
        return re.search(rf"\b{name}=([\d.]+)f?[,;]", self.code.replace("float", "float ").replace("uint8_t", "uint8_t "))[1]

    def test_index(self):
        self.assertIn(compact(r"I_i=\sqrt{\hat\lambda_i}\,q_i\,d_i\,(A_i^2-z_i^2)"), self.page)
        self.assertIn(compact(r"falling $I_i$ (8)"), self.figure)
        self.assertIn(compact("std::sqrt(rate) * chance * (client.delivery / 255.0f) * (age * age - z * z)"), self.code)
        self.assertIn(compact("-std::expm1(-rate * float(gap))"), self.code)

    def test_silence_rule(self):
        self.assertIn("unanswered>=2&&missed>=(irregular()?kQuietSilent:2.0f)", self.code)
        self.assertIn("kQuietLoss=3,kQuietSilent=4;", self.code)
        self.assertIn("twounansweredpollsand2expectedsampleswithoutDATA,or4ifitssamplesarerandom", self.page)
        self.assertIn("countsasalossonlyforeach3expectedsamples", self.page)
        self.assertIn("uint64_t(gap)*100>=uint64_t(silence)*15", self.code)
        self.assertIn("reaches15%ofitssilence", self.page)

    def test_sf_rule(self):
        for name, symbol, unit in (("step", r"\delta", "dB"), ("floor", r"\varphi", ""), ("need", r"\zeta", "dB"),
                                   ("lowerDb", "h", "dB"), ("gain", r"\alpha", "")):
            number = self.value(name)
            with self.subTest(name=name):
                self.assertIn(f"{symbol}={number}`$" + unit, self.page)
        self.assertIn("b_{\\max}=8`$dB", self.page)
        self.assertEqual("8.0", self.value("maxBias"))
        self.assertIn("p.minBias=-1;", self.span)
        self.assertIn("b_{\\min}=-1`$dB", self.page)
        self.assertIn("p.width=1;", self.span)
        self.assertIn(r"\omega=1`$dB", self.page)
        self.assertIn(r"\clip_{[-1,\,+8]\,\mathrm{dB}}", self.figure)
        self.assertIn("required[phy::maxDataSf-phy::dataSf+1]={-7.5f,-10.0f,-12.5f,-15.0f}", self.code)
        self.assertIn("(-7.5,-10,-12.5and-15dBforSF7toSF10)", self.page)
        self.assertIn("1/(1+std::exp((p.required[sf-phy::dataSf]+link.bias-link.snr)/p.width))", self.code)
        self.assertIn(r"1/(1+e^{(\Gamma_\sigma+b_i-\bary_i)/\omega})", self.figure)
        self.assertIn("answers=(1-p.floor)*decodes;link.bias+=p.step*answers*(1-decodes)/(1-answers);", self.code)
        self.assertIn(r"b_i+\delta\,(1-\varphi)\,u\,(1-u)\,/\,(1-(1-\varphi)\,u)", self.figure)
        self.assertIn("link.bias-p.step*(1-linkDecodes(link,sf,p))", self.code)
        self.assertIn(r"b_i-\delta\,(1-\Call{Decodes}(s))", self.figure)
        self.assertIn("constfloatneed=p.width>0&&spare?p.need:0;", self.code)
        self.assertIn(r"$\zeta=2$dB", self.figure)
        self.assertIn("sameBoot?float(std::min(losses,2u))", self.code)
        self.assertIn(r"\min(M_i,2)", self.figure)
        self.assertIn("client.duePolls/2", self.code)
        self.assertIn(r"\lfloorM_i/2\rfloor", self.figure)
        self.assertEqual("3", self.value("probeEvery"))
        self.assertIn(r"$s_i\gets10$if$U_i\bmod3=2$", self.figure)

    def test_span(self):
        for name, value in (("kFrameUs", 7500000), ("kMinFrames", 2), ("kMaxFrames", 32), ("kEveryLength", 16), ("kEntries", 64),
                            ("kSlots", 128), ("kShortSpan", 8), ("kReserved", 2), ("kOpenAcks", 31), ("kEchoes", 6), ("kWaitBeacons", 16)):
            with self.subTest(name=name):
                self.assertIn(f"{name}={value};", self.span)
        self.assertIn("F=2,3,\\dots,16,18,\\dots,32", self.page)
        self.assertIn("F=2,\\dots,16,18,\\dots,32", self.figure)
        self.assertIn("W=16", self.page)
        self.assertIn("Thefirst31packets", self.page)
        self.assertIn("atmostsixunconfirmedboots", self.figure)
        self.assertIn("kStaleUs=2*kAnchorUs;", self.span)
        self.assertIn("upto480safterthelastBeacon", self.page)
        self.assertIn("until480safterthelastBeacon", self.figure)

    def test_choice_of_the_span(self):
        self.assertIn("value=(turns_?gain_:float(table.slots))/(gap*gap);", self.span)
        self.assertIn("isthentheslotsoftheentriesplusthenewsamplesthattheturnsareexpectedtofind", self.page)
        self.assertIn("with$S$theslotsoftheentriesandtheexpectednewsamplesoftheturns", self.figure)
        self.assertIn(r"V=\frac{S}{G^{2}}", self.page)
        self.assertIn("V=S/G^2", self.figure)
        self.assertIn("if(repeat&&(table.complete||!rules_.repeat))break;", self.span)

    def test_order_of_the_groups(self):
        self.assertIn("first_[p]=tier==3?kOverdue:", self.span)
        known = self.span[self.span.index("boolknown("):]
        steps = [known.index(text) for text in ("if(due_[p]==kOverdue)", "order_[n++]=uint8_t(p);", "sort(n);", "placeFirst(table,order_[i])")]
        self.assertEqual(sorted(steps), steps)
        self.assertIn("for$i$with$w_i>W$byfalling$w_i$", self.figure.replace(r"\For", "for"))
        self.assertIn("waitedmorethan$`W`$Beacons", self.page)
        calls = [self.span.index(f"{name}(table") for name in ("others", "older", "probe")]
        self.assertEqual(sorted(calls), calls)
        rows = [self.figure.index(compact(text)) for text in ("Clients without an announcement", "Clients with older records", "silent Clients by falling")]
        self.assertEqual(sorted(rows), rows)

    def test_parts_of_the_loss_below_one_percent(self):
        with gzip.open(ROOT / "logs/test/iteration-096-below-one-percent.csv.gz", "rt", newline="") as stream:
            ages = {(r["study"], r["limit_ppm"], r["cell"], r["arm"], r["seed"]): float(r["age"]) for r in csv.DictReader(stream)}

        def ratio(study, arm, limits):
            profiles = {}
            for (name, limit, cell, found, seed), age in ages.items():
                if (name, found) == (study, arm) and limit in limits:
                    base = ages[study, limit, cell, "calendar", seed]
                    profiles.setdefault(cell.partition("-")[0], []).append(math.log(age / base))
            return "%.3f [%.3f, %.3f]" % cluster_interval([fmean(profiles[name]) for name in sorted(profiles)])

        low = {"3500", "6000", "8500"}
        for arm in ("v11", "no_gateway_limit", "all_beacons_heard", "no_signature", "table_bits_free", "slots_known_2h", "ack_bits_free"):
            with self.subTest(arm=arm):
                self.assertIn(compact(ratio("idealization", arm, low)), self.page)
        for limit in ("10000", "13000", "20000"):
            with self.subTest(limit_ppm=limit):
                self.assertIn(compact(ratio("limit", "v11", {limit})), self.page)


if __name__ == "__main__":
    unittest.main()
