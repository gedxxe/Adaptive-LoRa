# SPDX-License-Identifier: GPL-3.0-only
"""Keep the documented default freshness rule tied to the production selector."""
from fractions import Fraction
from pathlib import Path
import re
import unittest
from urllib.parse import unquote, urlsplit

ROOT = Path(__file__).resolve().parents[1]
PAGE = ROOT / "docs/research/SCHEDULER_COMPARISON.md"
FIGURE = ROOT / "docs/research/figures/adaptive-algorithm.tex"
HEADER = ROOT / "src/common/protocol/freshness_scheduler.h"
IMPLEMENTATION = HEADER.with_suffix(".cpp")
NUMBER = r"[+-]?(?:\d+(?:\.\d*)?|\.\d+)(?:[eE][+-]?\d+)?[fF]?"


def compact(text):
    return re.sub(r"\s+", "", text)


def fraction(literal):
    return Fraction(literal.rstrip("fF"))


class ResearchSyncTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.page = PAGE.read_text(encoding="utf-8")
        cls.figure = FIGURE.read_text(encoding="utf-8")
        cls.header = HEADER.read_text(encoding="utf-8")
        cls.cpp = IMPLEMENTATION.read_text(encoding="utf-8")
        cls.algorithm = cls.page.split("## Algorithm\n", 1)[1].split("## Implementation\n", 1)[0]

    def groups(self, pattern, text):
        match = re.search(pattern, text)
        self.assertIsNotNone(match, pattern)
        return match.groups()

    def initializer(self, name, source):
        return self.groups(rf"\b{re.escape(name)}\s*=\s*([^;]+);", source)[0]

    def test_history_decay_prior_gap_and_revisit_factor(self):
        decay, prior, factor = self.groups(
            r"\bdecay\s+(\d+/\d+),\s+prior gap\s+(\d+)\s+frame,\s+revisit\s+factor\s+(\d+)", self.page)
        numerator, denominator = self.groups(
            rf"^({NUMBER})\s*/\s*({NUMBER})$", self.initializer("kHistoryDecay", self.header))
        self.assertEqual(Fraction(decay), fraction(numerator) / fraction(denominator), "kHistoryDecay")
        self.assertEqual(Fraction(prior), fraction(self.initializer("priorGapFrames", self.header)), "priorGapFrames")
        self.assertEqual(Fraction(factor), fraction(self.initializer("revisitFactor", self.header)), "revisitFactor")
        self.assertEqual((prior,), self.groups(r"g_0\s*=\s*(\d+)`\$\s+frame", self.algorithm))
        self.assertEqual((factor,), self.groups(r"R\s*=\s*\\max\(2,\s*(\d+)W\)", self.algorithm))
        self.assertIn("constfloatkeep=1.0f-kHistoryDecay;", compact(self.cpp))
        self.assertIn("(h.gapFrames+params.priorGapFrames)/(h.polls+1.0f)", compact(self.cpp))

    def test_productive_prior_and_rate_clamp(self):
        productive = self.groups(rf"\(m_i\s*\+\s*({NUMBER})\)/\(n_i\s*\+\s*({NUMBER})\)", self.algorithm)
        applied = self.groups(rf"\(h\.productive\s*\+\s*({NUMBER})\)\s*/\s*\(h\.polls\s*\+\s*({NUMBER})\)",
                              self.initializer("share", self.cpp))
        self.assertEqual(tuple(map(fraction, productive)), tuple(map(fraction, applied)), "productive-poll prior")
        exponent, high = self.groups(rf"\[10\^\{{(-?\d+)\}},\s*({NUMBER})\]`\$\s+per frame", self.algorithm)
        self.assertEqual(Fraction(10) ** int(exponent), fraction(self.initializer("kMinRatePerFrame", self.cpp)))
        self.assertEqual(fraction(high), fraction(self.initializer("kMaxRatePerFrame", self.cpp)))
        self.assertIn("std::min(kMaxRatePerFrame,std::max(kMinRatePerFrame,",
                      compact(self.initializer("e.ratePerFrame", self.cpp)))

    def test_pending_delivery_and_sample_age(self):
        algorithm = compact(self.algorithm)
        for formula in (r"$`q_i=1-e^{-\hat{\lambda}_i x_i}`$", r"$`p_i=(d_i+1)/(r_i+2)`$",
                        r"$`z_i=1/\hat{\lambda}_i-x_i e^{-\hat{\lambda}_i x_i}/(1-e^{-\hat{\lambda}_i x_i})`$,atmost$`h_i`$"):
            with self.subTest(formula=formula):
                self.assertIn(compact(formula), algorithm)
        self.assertEqual("params.learnDemand?1.0f-std::exp(-e.ratePerFrame*gapNow):1.0f",
                         compact(self.initializer("e.pending", self.cpp)))
        self.assertEqual("(h.delivered+1.0f)/(h.requests+2.0f)", compact(self.initializer("e.delivery", self.cpp)))
        self.assertEqual("std::min(e.ageFrames,freshestAge(e.ratePerFrame,gapNow))",
                         compact(self.initializer("e.packetAgeFrames", self.cpp)))

    def test_default_index_and_its_switches(self):
        algorithm = compact(self.algorithm)
        self.assertIn(compact(r"$`I_i=\hat{\lambda}_i\,q_i\,p_i\,(h_i^2-z_i^2)`$"), algorithm)
        self.assertIn(compact(r"$`\tilde{g}_i=\min(\bar{g}_i,W)`$"), algorithm)
        self.assertIn("dividestheindexonlyinthe`FR_COST`ablation", algorithm)
        for flag, default in (("airtimeNormalized", "false"), ("saturationGuard", "true"), ("deliveryWeights", "true"),
                              ("rateWeights", "true"), ("learnDemand", "true")):
            with self.subTest(flag=flag):
                self.assertEqual(default, self.initializer(flag, self.header))
        self.assertRegex(self.header, r"\bconstexpr FreshnessParams kFreshnessParams\s*\{\s*\}\s*;")
        self.assertEqual("weight*e.pending*(params.deliveryWeights?e.delivery:1.0f)*gain",
                         compact(self.initializer("e.index", self.cpp)))
        self.assertIn("if(params.airtimeNormalized)e.index/=e.costUs*1.0e-6f;", compact(self.cpp))
        self.assertEqual("params.rateWeights?e.ratePerFrame:1.0f", compact(self.initializer("weight", self.cpp)))
        self.assertEqual("std::max(0.0f,e.ageFrames*e.ageFrames-e.packetAgeFrames*e.packetAgeFrames)",
                         compact(self.initializer("gain", self.cpp)))
        self.assertIn("params.saturationGuard&&", compact(self.initializer("e.saturated", self.cpp)))
        self.assertEqual("e.saturated?float(sweepFrames):ownGap", compact(self.initializer("meanGap", self.cpp)))

    def test_revisit_bound_and_gateway_listing(self):
        self.assertIn("$`R+N-1`$sentframes", compact(self.algorithm))
        self.assertIn(r"$`R+N-1`$ sent frames, $`R=\max(2,2W)`$", self.page)
        self.assertEqual("std::max<uint32_t>(2,uint32_t(params.revisitFactor)*sweep)",
                         compact(self.initializer("revisit", self.cpp)))
        self.assertEqual("waited>=revisitTurns", compact(self.initializer("e.forced", self.cpp)))
        self.assertIn("if(forced[a]!=forced[b])returnforced[a];", compact(self.cpp))
        self.assertIn("if(waited[a]!=waited[b])returnwaited[a]>waited[b];", compact(self.cpp))
        self.assertIn("returnpackInOrder(gateway,budget,profiles,requestSf,order,registry);", compact(self.cpp))

        gateway = compact(self.figure.split(r"\begin{algorithm}{1}", 1)[1].split(r"\end{algorithm}", 1)[0])
        factor = self.initializer("revisitFactor", self.header)
        self.assertIn(r"R\gets\max(2," + factor + "W)", gateway)
        self.assertIn(r"\hat\lambda_i\gets\clip_{[10^{-4},2]}\bigl(-\ln(1-\phi_i)/\tilde g_i\bigr)".replace(" ", ""), gateway)
        self.assertIn(r"\phi_i\gets(m_i+0.5)/(n_i+1)", gateway)
        self.assertIn(r"\min\bigl((g_i+g_0)/(n_i+1),\,W\bigr)", gateway)
        self.assertIn(r"q_i\gets1-e^{-\hat\lambda_ix_i},\quadp_i\gets(d_i+1)/(r_i+2)", gateway)
        self.assertIn(r"z_i\gets\min\bigl(h_i,\,1/\hat\lambda_i-x_ie^{-\hat\lambda_ix_i}/(1-e^{-\hat\lambda_ix_i})\bigr)",
                      gateway)
        self.assertIn(r"I_i\gets\hat\lambda_i\,q_i\,p_i\max(0,h_i^2-z_i^2)", gateway)
        self.assertIn(r"\kappa_i\gets(f_i,\,(1-f_i)I_i,\,w_i,\,-i)", gateway)
        self.assertIn(r"T_{\mathrm{res}}(\mathcalS_k\cup\{i\})\leT_{\mathrm{frame}}", gateway)
        self.assertRegex(self.header, r"enum class SchedulerRule[^{}]*\{\s*ROTATION\s*=\s*0,\s*FRESHNESS\s*=\s*1\s*\}")

    def test_markdown_links_resolve_to_files(self):
        targets = re.findall(r"\[[^\]\n]+\]\(([^\s)]+)(?:\s+\"[^\"]*\")?\)", self.page)
        self.assertTrue(targets, "expected links in the research page")
        for target in targets:
            with self.subTest(target=target):
                link = urlsplit(target)
                if link.scheme in ("https", "http"):
                    self.assertTrue(link.netloc and link.path, "expected an external citation URL")
                    continue
                self.assertFalse(link.scheme or link.netloc, "expected a repository file or URL")
                path = (PAGE.parent / unquote(link.path)).resolve() if link.path else PAGE
                self.assertTrue(path.is_file(), "link target is missing")


if __name__ == "__main__":
    unittest.main()
