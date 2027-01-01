// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#pragma once
// Fills every frame with the rule of tools/experiments/engine/v8_schedule.inc
// from the results of the slots before it. A test compares the roster with the
// one that the Gateway sent, over the fake radio or from a serial log.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <unity.h>
#include "common/protocol/demand_schedule.h"
#include "common/protocol/span_schedule.h"
#include "common/radio/airtime_accountant.h"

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

class SpanScheduleReplay {
public:
    SpanScheduleReplay(uint16_t population, uint8_t ceiling, bool adaptiveSf,
                       regulatory::AccessRules gatewayRules, regulatory::AccessRules clientRules, unsigned wire, bool rotation)
        : population_(population), ceiling_(ceiling), adaptiveSf_(adaptiveSf), rotation_(rotation),
          gatewayRules_(gatewayRules), clientRules_(clientRules),
          extraBits_(wire >= 11 ? beacon_frame::v10::RescueRule::kBits : 0) {}

    unsigned firstFrames = 0;  // Spans with a list of first frames.

    bool tableCompared() const { return checked_ == expected_.slots; }

    void start(uint32_t frame, unsigned frames, unsigned entries, unsigned slots) {
        TEST_ASSERT_EQUAL_UINT_MESSAGE(expected_.slots, checked_, beaconContext_);
        std::snprintf(beaconContext_, sizeof(beaconContext_), "Beacon frame %lu", static_cast<unsigned long>(frame));
        namespace ss = span_schedule;
        namespace bf = beacon_frame;
        const bool feedback = turn_ && frame - frame_ <= UINT8_MAX;
        ++turn_;
        uint8_t echoes = 0;
        for (unsigned p = 0; p < population_; ++p) echoes += echo_[p];
        if (!rotation_ && turn_ > 1) dead_.endFrame(demand_, sent_);
        const auto limit = ss::echoLimit(demand_, population_, turn_);
        const ss::Feedback back = feedback ? ss::Feedback{expected_.slots, openAcks_, std::min(echoes, limit), extraBits_} : ss::Feedback{0, 0, 0, extraBits_};
        const auto sf = [&](uint8_t p) { return adaptiveSf_ ? demand_schedule::linkSf(links_[p], demand_[p]) : multiclient::kBaseSf; };
        const auto rest = [&](uint8_t sf) {
            const auto burst = bf::dataAir(ceiling_, phy::maxDataSf) + kTxTimeoutUs;
            return spacing(clientRules_, bf::dataAir(ceiling_, sf), burst);
        };
        const auto gap = [&](uint32_t air) -> uint32_t {
            const auto burst = multiclient::airAtSf(kRadioPacketLimit, multiclient::kControlSf) + kTxTimeoutUs;
            return bf::airAllowed(gatewayRules_, air) ? spacing(gatewayRules_, air, burst) : UINT32_MAX;
        };
        const auto backlog = [&](uint8_t p) { return backlog_[p]; };
        const auto left = uint8_t(std::min<uint64_t>(ss::kMaxFrames, uint64_t(UINT32_MAX) - frame + 1));
        unsigned expectedEntries;
        if (rotation_) {
            const auto maxBeaconAir = multiclient::airAtSf(kRadioPacketLimit, multiclient::kControlSf);
            expectedEntries = startRotation(left, gap(maxBeaconAir), back, sf);
        } else {
            ss::Rules rules;
            rules.maxFrames = left;
            rules.turnStart = turns_.start;
            rules.turnRound = turns_.round;
            ss::Builder builder(demand_, sent_, population_, ceiling_, true, sf, rest, backlog, gap, rules);
            builder.build(expected_, frame, turn_, back);
            if (expected_.turns) turns_ = {expected_.nextStart, expected_.nextRound};
            // The log counts entries apart from a list of first frames.
            expectedEntries = expected_.n - (expected_.turns ? 0u : expected_.members);
            if (!expected_.turns && expected_.members) ++firstFrames;
            unsigned i = 0;
            ss::forEachSlot(expected_, [&](const ss::Slot& slot, uint8_t offset) { slots_[i++] = {slot, offset}; });
            dead_.begin(demand_, sent_, population_, frame);
        }
        TEST_ASSERT_EQUAL_UINT_MESSAGE(expected_.frames, frames, beaconContext_);
        TEST_ASSERT_EQUAL_UINT_MESSAGE(expectedEntries, entries, beaconContext_);
        TEST_ASSERT_EQUAL_UINT_MESSAGE(expected_.slots, slots, beaconContext_);
        frame_ = last_ = frame;
        checked_ = openAcks_ = 0;
        std::fill(std::begin(echo_), std::end(echo_), false);
    }

    // An Adaptive Gateway with an older session can use the span of its first Beacon to listen for the old frame grid.
    // Such a span has no slot lines.
    void listenedOnly() {
        TEST_ASSERT_EQUAL_UINT(1, turn_);
        for (unsigned i = 0; i < expected_.slots; ++i) demand_[slots_[i].entry.position].lastTurn = turn_;
        checked_ = expected_.slots;
    }

    void observe(uint32_t frame, unsigned slot, unsigned p, unsigned sf, bool spare, const SlotResult& r,
                 bool accepts = false, bool backlog = false) {
        namespace ss = span_schedule;
        namespace ds = demand_schedule;
        TEST_ASSERT_LESS_THAN_UINT(population_, p);
        const bool open = beacon_frame::v10::openSlot(uint8_t(slot));
        // The other packets with this slot number use the control SF. Rescue DATA answers no table slot (ADR-125).
        const bool rescue = !rotation_ && extraBits_ && slot == beacon_frame::v10::kRescueSlot && sf == beacon_frame::v10::kRescueSf;
        // A packet in the rescue slot can come after the span, before the next Beacon.
        TEST_ASSERT_TRUE(frame >= frame_ && (open || frame - frame_ < expected_.frames));
        if (!rotation_) {
            for (; last_ < std::min(frame, frame_ + expected_.frames - 1); ++last_) dead_.endFrame(demand_, sent_);
        }
        if (!open) {
            TEST_ASSERT_LESS_THAN_UINT(expected_.slots, slot);
            TEST_ASSERT_EQUAL_UINT_MESSAGE(checked_, slot, beaconContext_);
            const auto& want = slots_[checked_++];
            TEST_ASSERT_EQUAL_UINT_MESSAGE(want.offset, frame - frame_, beaconContext_);
            TEST_ASSERT_EQUAL_UINT_MESSAGE(want.entry.position, p, beaconContext_);
            TEST_ASSERT_EQUAL_UINT_MESSAGE(want.entry.sf, sf, beaconContext_);
            if (!r.valid) TEST_ASSERT_EQUAL_INT(spare, want.entry.spare);
        }
        auto& demand = demand_[p];
        if (!r.valid) {
            if (spare) return;
            if (!r.heard) demand.lastTurn = turn_;
            else if (rotation_) ds::poll(demand, frame, turn_, false, false, 0);
            else {
                if (ss::sampleDue(demand, frame)) sent_[p] = frame;
                dead_.empty(demand, frame);
                ss::slotEmpty(demand, frame, turn_, frame_, dead_.openAnswered(p));
            }
            return;
        }
        const bool sameBoot = boots_[p] == r.boot;
        boots_[p] = r.boot;
        if (adaptiveSf_ && std::isfinite(r.snr))
            ds::linkAnswer(links_[p], r.snr, sf, rescue ? uint8_t(0) : demand.duePolls, sameBoot,
                           !rotation_ && ss::timeIsFree(expected_.complete, expected_.frames), ss::kLink);
        backlog_[p] = backlog;
        sent_[p] = frame;
        const bool sameStream = r.stream && r.stream == streams_[p];
        const bool backfill = demand.delivered() && ((sameStream && ds::olderRecord(demand, frame, r.record))
                                                    || (r.stream && r.stream < streams_[p]));
        const auto next = accepts ? r.next : r.confirmed ? uint8_t(1) : ds::kNoHint;
        if (rotation_) {
            ds::poll(demand, frame, turn_, true, false, next);
        } else {
            if (!rescue) ss::slotAnswered(demand, frame, turn_, next, accepts);
            else if (accepts) ss::rescueTaken(demand, frame, next);
            if (rescue) dead_.rescued(p, frame);
            if (!open) dead_.answer();
            else if (!rescue) dead_.openAnswer(p);
        }
        if (accepts && (!open || (openAcks_ < ss::kOpenAcks && frame - frame_ < ss::kMaxFrames))) {
            if (open) ++openAcks_;
            echo_[p] = echo_[p] || !r.confirmed;
        }
        if (r.fresh && !backfill) {
            if (rotation_) ds::sample(demand, frame, r.record, sameStream);
            else ss::recordTaken(demand, frame, r.record, sameStream);
            if (r.stream) streams_[p] = r.stream;
        }
    }

private:
    template <typename Rate>
    unsigned startRotation(uint8_t framesLeft, uint32_t gap, span_schedule::Feedback back, Rate rate) {
        namespace v10 = beacon_frame::v10;
        v10::Beacon beacon;
        beacon.ceiling = ceiling_;
        beacon.frames = uint8_t(std::clamp<uint32_t>(
            gap, v10::kMinFrames, std::min(framesLeft, span_schedule::kEveryLength)));
        beacon.m = back.slots;
        beacon.o = back.open;
        span_schedule::packRotation(beacon, population_, rotationCursor_, back.echoes, rate);
        rotationCursor_ = (rotationCursor_ + beacon.n) % population_;
        unsigned slot = 0;
        for (uint8_t offset = 0; offset < beacon.frames; ++offset) {
            for (const auto end = slot + beacon.count[offset]; slot < end; ++slot) {
                const auto& entry = beacon.entries[slot];
                slots_[slot] = {{entry.position, entry.sf, offset}, offset};
            }
        }
        expected_.frames = beacon.frames;
        expected_.slots = beacon.n;
        return beacon.n;
    }

    static uint32_t spacing(const regulatory::AccessRules& rules, uint32_t air, uint32_t burst) {
        const auto forRule = [&](regulatory::AccessRule rule) {
            if (!rule.active()) return uint64_t{1};
            const auto window = AirtimeAccountant::refillWindow(rule, burst);
            return demand_schedule::Pacer::spacingFrames(air, window ? window : rule.windowUs, rule.limitUs,
                window ? burst : kTxTimeoutUs, span_schedule::kFrameUs);
        };
        return uint32_t(std::min<uint64_t>(UINT32_MAX, std::max(forRule(rules.duty), forRule(rules.dwell))));
    }

    const uint16_t population_;
    const uint8_t ceiling_;
    const bool adaptiveSf_, rotation_;
    const regulatory::AccessRules gatewayRules_, clientRules_;
    const uint8_t extraBits_;
    demand_schedule::Client demand_[multiclient::kPopulationLimit]{};
    demand_schedule::Link links_[multiclient::kPopulationLimit]{};
    uint32_t sent_[multiclient::kPopulationLimit]{}, boots_[multiclient::kPopulationLimit]{}, streams_[multiclient::kPopulationLimit]{};
    bool backlog_[multiclient::kPopulationLimit]{}, echo_[multiclient::kPopulationLimit]{};
    span_schedule::Table expected_;
    span_schedule::Cursor turns_{};
    struct ExpandedSlot { span_schedule::Slot entry; uint8_t offset; } slots_[span_schedule::kGroupSlots]{};
    span_schedule::DeadSpan dead_;
    uint32_t frame_ = 0, last_ = 0;
    uint16_t turn_ = 0, rotationCursor_ = 0;
    unsigned checked_ = 0;
    uint8_t openAcks_ = 0;
    char beaconContext_[32]{};
};
}  // namespace adaptive_lora::test
