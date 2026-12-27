# SPDX-License-Identifier: GPL-3.0-only
"""Keep the constants and formulas of the report tied to the code of the schedule."""
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[1]
PAGE = ROOT / "docs/research/README.md"
FIGURE = ROOT / "docs/research/figures/adaptive-algorithm.tex"
SCHEDULE = ROOT / "src/common/protocol/demand_schedule.h"


def compact(text):
    return re.sub(r"\s+", "", text.replace("\N{MINUS SIGN}", "-"))


class ResearchSyncTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.page = compact(PAGE.read_text(encoding="utf-8"))
        cls.figure = compact(FIGURE.read_text(encoding="utf-8"))
        cls.code = compact(SCHEDULE.read_text(encoding="utf-8"))

    def value(self, name):
        return re.search(rf"\b{name}=([\d.]+)f?[,;]", self.code.replace("float", "float ").replace("uint8_t", "uint8_t "))[1]

    def test_index(self):
        self.assertIn(compact(r"I_i=\sqrt{\hat\lambda_i}\,q_i\,d_i\,(A_i^2-z_i^2)"), self.page)
        self.assertIn(compact(r"I_i\gets\sqrt{\hat\lambda_i}\;q_i\,d_i\,(A_i^2-z_i^2)"), self.figure)
        self.assertIn(compact("std::sqrt(rate) * chance * (client.delivery / 255.0f) * (age * age - z * z)"), self.code)
        self.assertIn(compact("-std::expm1(-rate * float(gap))"), self.code)

    def test_silence_rule(self):
        self.assertIn("unanswered>=2&&missed>=2.0f", self.code)
        self.assertIn("uint64_t(gap)*100>=uint64_t(silence)*15", self.code)
        self.assertIn("reaches15%ofitssilence", self.page)

    def test_sf_rule(self):
        for name, symbol, unit in (("lossDb", r"\delta^{+}", "dB"), ("spareLossDb", r"\delta^{+}", "dB"),
                                   ("answerDb", r"\delta^{-}", "dB"), ("lowerDb", "h", "dB"), ("gain", r"\alpha", "")):
            number = self.value(name)
            with self.subTest(name=name):
                self.assertIn(f"{symbol}={number}`$" + unit, self.page)
        self.assertIn("b_{\\max}=8`$dB", self.page)
        self.assertEqual("8.0", self.value("maxBias"))
        self.assertIn("required[phy::maxDataSf-phy::dataSf+1]={-7.5f,-10.0f,-12.5f,-15.0f}", self.code)
        self.assertIn("(-7.5,-10,-12.5and-15dBforSF7toSF10)", self.page)
        self.assertIn(r"\delta^{+}=0.45$dB", self.figure)
        self.assertIn("else$0.1$dB", self.figure)
        self.assertIn("sameBoot?float(std::min(losses,2u))", self.code)
        self.assertIn(r"\min(M_i,2)", self.figure)
        self.assertIn("client.duePolls/2", self.code)
        self.assertIn(r"\lfloorM_i/2\rfloor", self.figure)
        self.assertEqual("3", self.value("probeEvery"))
        self.assertIn("everythirdattempt", self.figure)

    def test_order_of_the_groups(self):
        self.assertIn("if(waited>sweep)return{waited,3,0};", self.code)
        self.assertIn(r"\Call{Overdue}if$w_i>W$", self.figure)
        self.assertIn("waitedmorethan$`W`$sentframes", self.page)


if __name__ == "__main__":
    unittest.main()
