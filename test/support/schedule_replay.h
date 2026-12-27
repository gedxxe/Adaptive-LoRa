// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// Fills every frame with the rule of tools/experiments/engine/v8_schedule.inc
// from the results of the slots before it. A test compares the roster with the
// one that the Gateway sent, over the fake radio or from a serial log.
#include <algorithm>
#include <cmath>
#include <unity.h>
#include "common/protocol/demand_schedule.h"

namespace adaptive_lora::test {
struct SlotResult {
    bool heard = true;   // The receiver was open on time.
    bool valid = false;  // DATA opened under the Client's key.
    bool confirmed = false, fresh = false;
    uint32_t boot = 0, stream = 0;
    uint16_t record = 0;
    uint8_t next = 0;
    float snr = 0;
};

class ScheduleReplay {
public:
    ScheduleReplay(uint16_t population, uint8_t ceiling) : population_(population), ceiling_(ceiling) {
        uint16_t worst = 0;
        const auto largest = beacon_frame::slotUs({0, phy::maxDataSf, ceiling});
        while (fits(worst + 1, beacon_frame::kMaxSlots, 1, largest * (worst + 1))) ++worst;
        TEST_ASSERT_GREATER_THAN_UINT(0, worst);
        sweep = uint16_t((population + worst - 1) / worst);
    }

    SlotResult results[beacon_frame::kMaxSlots]{};
    uint16_t turn = 0, longest = 0, sweep = 0;
    bool spare = true;
    unsigned answers = 0, silent = 0, full = 0, raised = 0;

    // Compares the roster of the next sent Beacon. `sent` needs n and the entries.
    void check(uint32_t frame, const beacon_frame::Beacon& sent) {
        if (frame_) close();
        const auto previous = frame_ && frame - frame_ <= UINT8_MAX ? body_.n : uint8_t(0);
        frame_ = frame;
        ++turn;
        uint8_t order[multiclient::kPopulationLimit];
        demand_schedule::order(demand_, population_, frame, turn, sweep, true, order);
        beacon_frame::Beacon expected;
        uint32_t slots = 0;
        spare = true;
        for (uint16_t i = 0; i < population_; ++i) {
            const auto p = order[i];
            const beacon_frame::Entry entry{p, demand_schedule::linkSf(links_[p], demand_[p]), ceiling_};
            if (fits(expected.n + 1, previous, echo_ && previous, slots + beacon_frame::slotUs(entry))) {
                expected.entries[expected.n++] = entry;
                slots += beacon_frame::slotUs(entry);
            } else if (demand_schedule::priority(demand_[p], frame, turn, sweep, true).tier) spare = false;
        }
        full += !spare;
        TEST_ASSERT_EQUAL_UINT8(expected.n, sent.n);
        for (uint8_t i = 0; i < sent.n; ++i) {
            const auto& entry = sent.entries[i];
            TEST_ASSERT_EQUAL_UINT8(expected.entries[i].position, entry.position);
            TEST_ASSERT_EQUAL_UINT8(expected.entries[i].sf, entry.sf);
            raised += entry.sf == phy::maxDataSf;
            longest = std::max<uint16_t>(longest, uint16_t(turn - lastTurn_[entry.position]));
            lastTurn_[entry.position] = turn;
        }
        for (uint16_t p = 0; p < population_; ++p)
            longest = std::max<uint16_t>(longest, uint16_t(turn - lastTurn_[p]));
        body_ = sent;
    }

private:
    static bool fits(unsigned n, unsigned m, unsigned e, uint32_t slots) {
        return n <= beacon_frame::kMaxSlots &&
            beacon_frame::calendarUs(beacon_frame::beaconAir(n, m, e), slots) <= multiclient::kAdaptivePeriodUs;
    }
    void close() {
        echo_ = false;
        for (uint8_t i = 0; i < body_.n; ++i) {
            const auto p = body_.entries[i].position;
            const auto& r = results[i];
            if (!r.heard) {
                demand_[p].lastTurn = turn;
                continue;
            }
            if (r.valid) {
                if (std::isfinite(r.snr)) demand_schedule::linkAnswer(links_[p], r.snr, body_.entries[i].sf, demand_[p].duePolls,
                                            boots_[p] == r.boot, spare);
                boots_[p] = r.boot;
                echo_ = echo_ || !r.confirmed;
                ++answers;
            } else ++silent;
            demand_schedule::poll(demand_[p], frame_, turn, r.valid, true, r.next);
            if (r.fresh) {
                demand_schedule::sample(demand_[p], frame_, r.record, streams_[p] == r.stream);
                streams_[p] = r.stream;
            }
        }
        for (auto& r : results) r = {};
    }

    const uint16_t population_;
    const uint8_t ceiling_;
    demand_schedule::Client demand_[multiclient::kPopulationLimit]{};
    demand_schedule::Link links_[multiclient::kPopulationLimit]{};
    uint32_t boots_[multiclient::kPopulationLimit]{}, streams_[multiclient::kPopulationLimit]{};
    uint16_t lastTurn_[multiclient::kPopulationLimit]{};
    beacon_frame::Beacon body_;
    uint32_t frame_ = 0;
    bool echo_ = false;
};
}  // namespace adaptive_lora::test
