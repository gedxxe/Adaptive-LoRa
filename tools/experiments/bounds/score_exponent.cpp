// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
// Span that the planner chooses if the score of a table is S / G^p, for several exponents p. The planner has p = 2.
// span_exponent.h is a copy of span_schedule.h with a free exponent gExp. README.md has the command that makes it.
// Usage: score_exponent [CASE]. Without CASE all six run.
#include <cstdio>
#include <cstdlib>
#include <random>
#include <cmath>
#include "span_exponent.h"
using namespace adaptive_lora;
namespace ss = span_schedule; namespace ds = demand_schedule; namespace bf = beacon_frame;
constexpr unsigned N = 128;
uint32_t spacing(double ppm, uint32_t air, uint32_t longest) {
    return uint32_t(ds::Pacer::spacingFrames(air, 3600360000, uint64_t(ppm * 3600), longest + 2000000, bf::v10::kFrameUs));
}
int main(int argc, char** argv) {
    const int only = argc > 1 ? std::atoi(argv[1]) : -1;
    bool differ = false;
    const double limits[] = {5000, 7000, 10000, 14000, 20000, 30000, 50000, 100000};
    const float exps[] = {1, 1.25f, 1.5f, 1.75f, 2, 2.25f, 2.5f, 3};
    const char* names[] = {
        "all samples wait, SF7, one slot in each entry, no list", "all samples wait, SF7, full planner",
        "one Client in five every 8 frames, others every 120, SF7", "every Client every 8 frames, SF7",
        "one Client in five every 8 frames, others every 120, random SF", "every Client every 8 frames, random SF"};
    for (int mode = 0; mode < 6; ++mode) {
        if (only >= 0 && mode != only) continue;
        printf("case %d: %s\n%8s", mode, names[mode], "limit");
        for (float e : exps) printf("  p=%-10.2f", e);
        printf("\n");
        for (double ppm : limits) {
            printf("%7.1f%%", ppm / 1e4);
            double first = 0;
            for (float e : exps) {
                gExp = e;
                std::mt19937 rnd(1);
                double sumF = 0; unsigned reps = mode < 2 ? 1 : 200; int lastF = 0, lastS = 0;
                for (unsigned k = 0; k < reps; ++k) {
                    ds::Client c[N]{}; uint32_t sent[N]{}; uint8_t sfs[N];
                    for (unsigned p = 0; p < N; ++p) {
                        const float period = mode < 2 ? 200 : (mode == 3 || mode == 5) ? 8 : rnd() % 5 == 0 ? 8 : 120;
                        c[p].rate = 1 / period; c[p].flags = ds::Client::kKnownDue | ds::Client::kSample | ds::Client::kAnswer | ds::Client::kPeriod;
                        c[p].nextDue = mode < 2 ? 1000 : 1000 + rnd() % unsigned(period);
                        c[p].lastPoll = c[p].lastAnswer = 960; c[p].lastSample = 950; c[p].lastTurn = 49;
                        sfs[p] = mode < 4 ? 7 : uint8_t(7 + rnd() % 4);
                    }
                    ss::Table t; uint8_t m = 0;
                    for (int i = 0; i < 4; ++i) {  // Feedback of an equal span before.
                        ss::Rules r; if (mode == 0) r.group = 0, r.repeat = false;
                        ss::Builder(c, sent, N, 32, true, [&](uint8_t p) { return sfs[p]; },
                            [&](uint8_t s) { return spacing(ppm, bf::dataAir(32, s), bf::dataAir(32, 10)); }, [](uint8_t) { return false; },
                            [&](uint32_t air) { return std::max<uint32_t>(2, spacing(ppm, air, multiclient::airAtSf(kRadioPacketLimit, multiclient::kControlSf))); }, r)
                            .build(t, 1000, 50, {m, 0, 0, 3});
                        m = t.slots;
                    }
                    sumF += t.frames; lastF = t.frames; lastS = t.slots;
                }
                if (e == exps[0]) first = sumF;
                differ |= sumF != first;
                if (reps == 1) printf("  F=%-2d S=%-6d", lastF, lastS); else printf("  F~%-9.2f", sumF / reps);
            }
            printf("\n");
        }
    }
    // In each case some exponent changes some span. If none does, the copy of the header still has the fixed square.
    if (!differ) fprintf(stderr, "The exponent has no effect. Check span_exponent.h.\n");
    return !differ;
}
