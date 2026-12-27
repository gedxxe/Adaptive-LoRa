// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// Version 3 of the selection rule. Two facts per Client beside the poll history:
//  - the report rate, from the sample count that the DATA record carries. It is
//    free of packet loss and of the poll gap, which the rate from poll outcomes is not;
//  - how long the Client has been silent, in units of its own report rate.
// A Client that has missed enough expected reports is probed at intervals that grow
// in proportion to its silence, so the return is found late by at most that share.
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace experiment {
struct DemandParams {
    float missedReports = 2;   // Expected reports without an answer before a Client counts as silent.
    unsigned silentPolls = 2;  // Unanswered polls in a row, at least.
    float probeShare = 0.15f;  // Next probe after this share of the silent time.
    float weight = 1;          // Exponent of the report rate in the index.
    float forget = 16;         // Samples kept in the rate.
    unsigned probes = 8;       // Places for due probes in one frame.
    float jump = 0;            // Ignore a step this many times above the expected one; 0 = off.
    unsigned pollRate = 0;     // Rate from poll outcomes: 0 never, 1 without a count, 2 also when it is higher,
                               // 3 when it is higher and the Client has a backlog.
    bool together = false;     // A return makes the Clients due that fell silent in the same period.
};

struct Demand {
    float samples = 0, span = 0;                      // Samples counted and the frames they took.
    uint32_t stream = 0, countFrame = 0;              // Record stream (boot of the sample) and frame of the last count.
    uint32_t boot = 0, heard = 0, lost = 0, wake = 0; // Last Request: boot ID and frame. First frame of silence.
    uint16_t count = 0;
    uint8_t backlog = 0;  // Deliveries in a row with the next number although several were due.

    float rate() const { return std::max(1e-5f, (samples + 0.5f) / (span + 2.0f)); }

    // A FIFO that falls behind hands over one count per poll. Then the count follows
    // the polls, nearly every poll brings a record, and the rate from polls is the better one.
    float rate(float fromPolls, const DemandParams& p) const {
        if (p.pollRate && samples <= 0) return fromPolls;
        if (p.pollRate == 2 || (p.pollRate == 3 && backlog >= 3)) return std::max(rate(), fromPolls);
        return rate();
    }

    void delivery(uint32_t frame, uint32_t from, uint16_t number, const DemandParams& p) {
        const uint16_t more = uint16_t(number - count);
        if (stream == from) {
            if (!more || more >= 32768) return;  // A repeated or older record tells nothing new.
            const float gap = float(frame - countFrame);
            backlog = more == 1 ? uint8_t(std::min(255, backlog + 1)) : 0;
            if (p.jump <= 0 || float(more) <= p.jump * (rate() * gap + 1)) {
                const float keep = std::exp(-float(more) / p.forget);
                samples = samples * keep + float(more);
                span = span * keep + gap;
            }
        }
        stream = from;
        count = number;
        countFrame = frame;
    }

    bool silent(uint32_t frame, unsigned unanswered, float r, const DemandParams& p) const {
        return unanswered >= p.silentPolls && r * float(frame - heard) >= p.missedReports;
    }
    bool due(uint32_t frame, uint32_t lastPoll, const DemandParams& p) const {
        return float(frame - lastPoll) >= p.probeShare * float(frame - heard) || lastPoll < wake;
    }
};
}  // namespace experiment
