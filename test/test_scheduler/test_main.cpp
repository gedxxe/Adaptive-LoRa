// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
// Group selection policies (ADR-075): the freshness selector's invariants,
// its revisit bound, its equivalence to round-robin under homogeneous
// demand, Client acceptance of revision 4 groups, and an end-to-end run of
// both rules over the production Gateway and Client state machines with a
// mixed reporting workload. The channel is a model, never RF evidence.
#include <Arduino.h>
#include <unity.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <vector>
#include "app/payload_queue.h"
#include "common/protocol/freshness_scheduler.h"
#include "../support/link_pair.h"

using namespace adaptive_lora;
using namespace adaptive_lora::multiclient;
using namespace adaptive_lora::test;

namespace {
struct Rng {
    uint64_t state;
    explicit Rng(uint64_t seed) : state(seed ? seed : 1) {}
    uint32_t next() {
        state ^= state << 13;
        state ^= state >> 7;
        state ^= state << 17;
        return uint32_t(state >> 16);
    }
    uint32_t below(uint32_t n) { return n ? next() % n : 0; }
    float unit() { return float(next() % 1000000u) / 1000000.0f; }
};

void checkGroup(const Roster& roster, uint16_t gateway, uint16_t registry, uint8_t budget, const uint8_t* profiles,
                const uint8_t* boosts) {
    TEST_ASSERT_TRUE(roster.count >= 1 && roster.count <= kMaxClients);
    TEST_ASSERT_TRUE(roster.valid(gateway));
    Plan plan;
    plan.count = roster.count;
    for (uint8_t i = 0; i < roster.count; ++i) {
        const uint16_t id = roster.nodes[i].id;
        TEST_ASSERT_TRUE(registeredClient(id, gateway, registry));
        if (i) TEST_ASSERT_TRUE(id > roster.nodes[i - 1].id);
        const uint16_t p = registryPosition(id, gateway);
        TEST_ASSERT_EQUAL_UINT8(budget, roster.nodes[i].budget);
        TEST_ASSERT_EQUAL_UINT8(std::max(boosts[p], requestSfFor(profiles[p])), roster.nodes[i].requestSf);
        plan.slots[i] = {1, budget, profiles[p]};
    }
    TEST_ASSERT_TRUE_MESSAGE(reservationUs(plan, roster) + kAdaptiveTailUs <= kAdaptivePeriodUs,
                             "A selected group does not fit its frame");
}

// Every group passes the exact frame reservation, names registered IDs in
// increasing order, keeps each position's Request SF, and is a pure function
// of its inputs, for random registries, SFs, boosts, histories and options.
void freshness_groups_always_fit_and_are_canonical() {
    Rng rng(0x5C4ED);
    uint8_t profiles[kPopulationLimit], boosts[kPopulationLimit];
    PositionHistory history[kPopulationLimit];
    for (unsigned c = 0; c < 4000; ++c) {
        const uint16_t registry = uint16_t(1 + rng.below(kPopulationLimit));
        const uint16_t gateway = uint16_t(1 + rng.below(5));
        const uint8_t budget = uint8_t(1 + rng.below(kMaxData));
        const uint32_t frame = 1 + rng.below(100000), turn = 1 + rng.below(20000);
        for (uint16_t p = 0; p < registry; ++p) {
            profiles[p] = uint8_t(kBaseSf + rng.below(4));
            boosts[p] = rng.below(5) ? kControlSf : phy::maxDataSf;
            auto& h = history[p];
            h = {};
            if (rng.below(4)) {
                h.lastTurn = rng.below(turn);
                h.lastPollFrame = h.lastTurn ? rng.below(frame + 1) : 0;
                h.lastDeliveryFrame = rng.below(3) ? rng.below(frame + 1) : 0;
                h.polls = rng.unit() * 16;
                h.productive = h.polls * rng.unit();
                h.gapFrames = h.polls * rng.unit() * 200;
                h.requests = h.productive;
                h.delivered = h.requests * rng.unit();
            }
        }
        FreshnessParams params;
        params.revisitFactor = uint8_t(1 + rng.below(4));
        params.rateWeights = rng.below(2);
        params.airtimeNormalized = rng.below(2);
        params.learnDemand = rng.below(2);
        const auto roster = selectFreshness(gateway, budget, profiles, boosts, history, registry, frame, turn, params);
        checkGroup(roster, gateway, registry, budget, profiles, boosts);
        const auto again = selectFreshness(gateway, budget, profiles, boosts, history, registry, frame, turn, params);
        TEST_ASSERT_EQUAL_UINT8(roster.count, again.count);
        for (uint8_t i = 0; i < roster.count; ++i) TEST_ASSERT_EQUAL_UINT16(roster.nodes[i].id, again.nodes[i].id);
    }
    // Invalid inputs give no group, as Rotation::select does.
    PositionHistory one[1];
    uint8_t bad[1] = {12}, ok[1] = {kBaseSf};
    TEST_ASSERT_EQUAL_UINT8(0, selectFreshness(1, 32, bad, nullptr, one, 1, 1, 1).count);
    TEST_ASSERT_EQUAL_UINT8(0, selectFreshness(1, 32, ok, nullptr, nullptr, 1, 1, 1).count);
    TEST_ASSERT_EQUAL_UINT8(0, selectFreshness(1, 32, ok, nullptr, one, 0, 1, 1).count);
    TEST_ASSERT_EQUAL_UINT8(0, selectFreshness(kGroup, 32, ok, nullptr, one, 1, 1, 1).count);
    // packInOrder takes only a permutation of the positions.
    uint8_t sfs[3] = {kBaseSf, kBaseSf, kBaseSf}, rsfs[3] = {kControlSf, kControlSf, kControlSf};
    const uint8_t twice[2] = {0, 0}, beyond[2] = {0, 2}, swapped[2] = {1, 0};
    TEST_ASSERT_EQUAL_UINT8(0, packInOrder(1, 32, sfs, rsfs, twice, 2).count);
    TEST_ASSERT_EQUAL_UINT8(0, packInOrder(1, 32, sfs, rsfs, beyond, 2).count);
    const auto both = packInOrder(1, 32, sfs, rsfs, swapped, 2);
    TEST_ASSERT_EQUAL_UINT8(2, both.count);
    TEST_ASSERT_EQUAL_UINT16(2, both.nodes[0].id);
    TEST_ASSERT_EQUAL_UINT16(3, both.nodes[1].id);
}

// A poll history moves the estimates the way the model says: productive
// polls raise the rate, a longer gap raises the pending probability,
// deliveries raise the delivery estimate, and the revisit bound forces a turn.
void estimates_follow_poll_outcomes() {
    PositionHistory busy, idle;
    for (uint32_t k = 1; k <= 20; ++k) {
        busy.turn(4 * k, k);
        busy.request();
        busy.delivery(4 * k);
        idle.turn(4 * k, k);
    }
    FreshnessParams plain;
    plain.saturationGuard = false;
    const auto b = freshnessEstimate(busy, kBaseSf, kControlSf, 32, 84, 21, 100, 50, plain);
    const auto i = freshnessEstimate(idle, kBaseSf, kControlSf, 32, 84, 21, 100, 50);
    TEST_ASSERT_TRUE(b.ratePerFrame > 10 * i.ratePerFrame);
    TEST_ASSERT_TRUE(b.pending > i.pending);
    TEST_ASSERT_TRUE(b.delivery > 0.9f && i.delivery == 0.5f);
    TEST_ASSERT_TRUE(b.index > i.index);
    const auto later = freshnessEstimate(idle, kBaseSf, kControlSf, 32, 200, 21, 100, 50);
    TEST_ASSERT_TRUE(later.pending > i.pending);
    TEST_ASSERT_FALSE(i.forced);
    TEST_ASSERT_TRUE(freshnessEstimate(idle, kBaseSf, kControlSf, 32, 84, 120, 100, 50).forced);
    // An SF10 slot costs more calendar time than an SF7 slot.
    TEST_ASSERT_TRUE(freshnessEstimate(busy, phy::maxDataSf, phy::maxDataSf, 32, 84, 21, 100, 50, plain).costUs >
                     b.costUs);
    // A history that never saw a poll is optimistic, so a new position is polled early.
    const auto fresh = freshnessEstimate(PositionHistory{}, kBaseSf, kControlSf, 32, 84, 21, 100, 50);
    TEST_ASSERT_TRUE(fresh.ratePerFrame > 10 * i.ratePerFrame);
    TEST_ASSERT_TRUE(fresh.pending > 0.99f);
}

// The saturation guard: two always-productive positions polled every 40 and
// every 80 frames get the same rate when the sweep is 20 frames, so being
// polled less does not lower a position's weight. Without the guard the
// rarely polled position gets half the rate. Below the sweep the guard
// changes nothing.
void saturation_guard_breaks_the_poll_rate_feedback() {
    PositionHistory often, rarely, near;
    for (uint32_t k = 1; k <= 30; ++k) {
        often.turn(40 * k, k);
        often.request();
        rarely.turn(80 * k, k);
        rarely.request();
        near.turn(10 * k, k);
        near.request();
    }
    FreshnessParams plain;
    plain.saturationGuard = false;
    const auto a = freshnessEstimate(often, kBaseSf, kControlSf, 32, 2400, 31, 1000, 20);
    const auto b = freshnessEstimate(rarely, kBaseSf, kControlSf, 32, 2400, 31, 1000, 20);
    TEST_ASSERT_TRUE(a.saturated && b.saturated);
    TEST_ASSERT_FLOAT_WITHIN(1e-4f, a.ratePerFrame, b.ratePerFrame);
    const auto a0 = freshnessEstimate(often, kBaseSf, kControlSf, 32, 2400, 31, 1000, 20, plain);
    const auto b0 = freshnessEstimate(rarely, kBaseSf, kControlSf, 32, 2400, 31, 1000, 20, plain);
    TEST_ASSERT_FALSE(a0.saturated || b0.saturated);
    TEST_ASSERT_FLOAT_WITHIN(0.02f * a0.ratePerFrame, a0.ratePerFrame / 2, b0.ratePerFrame);
    const auto c = freshnessEstimate(near, kBaseSf, kControlSf, 32, 300, 31, 1000, 20);
    const auto c0 = freshnessEstimate(near, kBaseSf, kControlSf, 32, 300, 31, 1000, 20, plain);
    TEST_ASSERT_FALSE(c.saturated);
    TEST_ASSERT_EQUAL_FLOAT(c0.ratePerFrame, c.ratePerFrame);
}

// Drives selectFreshness turn by turn with a given outcome per position.
struct TurnModel {
    uint16_t registry;
    uint8_t profiles[kPopulationLimit]{};
    uint8_t boosts[kPopulationLimit]{};
    PositionHistory history[kPopulationLimit];
    uint32_t lastTurn[kPopulationLimit]{};
    uint32_t maxGap[kPopulationLimit]{};
    uint32_t steadyGap[kPopulationLimit]{};  // Largest gap that ended after turn `steadyFrom`.
    uint32_t steadyFrom = 0;
    uint32_t regularGap = 0;     // Expected gap; 0 = not tracked.
    uint32_t lastIrregular = 0;  // Last turn that ended a gap other than regularGap.
    explicit TurnModel(uint16_t n) : registry(n) {
        std::fill_n(profiles, n, kBaseSf);
        std::fill_n(boosts, n, kControlSf);
    }
    template <typename Productive>
    void run(uint32_t turns, Productive productive, const FreshnessParams& params = kFreshnessParams,
             GatewayDutyBudget duty = {}) {
        for (uint32_t turn = 1; turn <= turns; ++turn) {
            const auto roster = selectFreshness(1, 32, profiles, boosts, history, registry, turn, turn, params, duty);
            checkGroup(roster, 1, registry, 32, profiles, boosts);
            TEST_ASSERT_TRUE(gatewayFrameTxUs(roster.count) <= duty.availableUs);
            for (uint8_t i = 0; i < roster.count; ++i) {
                const uint16_t p = registryPosition(roster.nodes[i].id, 1);
                if (lastTurn[p]) maxGap[p] = std::max(maxGap[p], turn - lastTurn[p]);
                if (lastTurn[p] && turn > steadyFrom) steadyGap[p] = std::max(steadyGap[p], turn - lastTurn[p]);
                if (lastTurn[p] && regularGap && turn - lastTurn[p] != regularGap) lastIrregular = turn;
                lastTurn[p] = turn;
                history[p].turn(turn, turn);
                if (productive(p, turn)) {
                    history[p].request();
                    history[p].delivery(turn);
                }
            }
        }
    }
};

// Half the registry always has fresh data and the other half never does,
// with mixed SFs. The idle half still gets a turn within the revisit bound
// R = revisitFactor * sweep plus the N - 1 frames that serving every older
// forced position one per frame can take.
void revisit_bound_holds_against_a_hostile_demand_mix() {
    TurnModel model(40);
    for (uint16_t p = 0; p < 40; ++p) model.profiles[p] = uint8_t(kBaseSf + p % 4);
    const uint32_t sweep = rotationSweepFrames(1, 32, model.profiles, model.boosts, 40);
    TEST_ASSERT_TRUE(sweep > 0);
    model.run(3000, [](uint16_t p, uint32_t) { return p % 2 == 0; });
    const uint32_t bound = kFreshnessParams.revisitFactor * sweep + 40 - 1;
    uint32_t worst = 0;
    for (uint16_t p = 0; p < 40; ++p) {
        TEST_ASSERT_TRUE_MESSAGE(model.lastTurn[p] > 0, "A position was never polled");
        worst = std::max(worst, model.maxGap[p]);
    }
    std::printf("REVISIT,registry=40,sweep=%lu,bound=%lu,worst_gap=%lu\n", static_cast<unsigned long>(sweep),
                static_cast<unsigned long>(bound), static_cast<unsigned long>(worst));
    TEST_ASSERT_TRUE(worst <= bound);
}

void duty_pricing_keeps_the_revisit_bound_with_one_affordable_slot() {
    constexpr uint16_t clients = 40;
    constexpr uint32_t turns = 3000;
    for (const auto mode : {GatewayDutyPricing::SQUARED_AGE, GatewayDutyPricing::LINEAR_AGE}) {
        TurnModel model(clients);
        for (uint16_t p = 0; p < clients; ++p) model.profiles[p] = uint8_t(kBaseSf + p % 4);
        FreshnessParams params;
        params.gatewayDutyPricing = mode;
        const auto sweep = rotationSweepFrames(1, 32, model.profiles, model.boosts, clients);
        TEST_ASSERT_TRUE(sweep > 0);
        const auto bound = params.revisitFactor * sweep + clients - 1;
        const GatewayDutyBudget duty{gatewayFrameTxUs(1), true};
        model.run(turns, [](uint16_t p, uint32_t) { return p % 2 == 0; }, params, duty);
        for (uint16_t p = 0; p < clients; ++p) {
            TEST_ASSERT_TRUE(model.lastTurn[p] > 0);
            TEST_ASSERT_TRUE(model.maxGap[p] <= bound);
            TEST_ASSERT_TRUE(turns - model.lastTurn[p] <= bound);
        }
    }
}

void duty_pricing_is_deterministic_and_inert_with_headroom() {
    TurnModel model(16);
    constexpr uint32_t frame = 100, turn = 7;
    for (uint16_t p = 0; p < model.registry; ++p) {
        auto& history = model.history[p];
        history.turn(frame - 1, turn - 1);
        history.request();
        history.delivery(p ? frame : 1);
    }
    FreshnessParams params;
    const auto choose = [&](GatewayDutyBudget duty) {
        return selectFreshness(1, 32, model.profiles, model.boosts, model.history, model.registry, frame, turn,
                               params, duty);
    };
    const auto ordinary = choose({});
    TEST_ASSERT_GREATER_THAN_UINT8(1, ordinary.count);
    constexpr uint64_t window = 3600000000ull, bucket = window / 64, limit = window / 10;
    const GatewayDutyBudget headroom = gatewayDutyBudget(limit, limit, 0, window, bucket);
    TEST_ASSERT_FALSE(headroom.binding);
    const auto left = gatewayFrameTxUs(kMaxClients);
    const auto binding = gatewayDutyBudget(left, limit, limit - left, window, bucket);
    TEST_ASSERT_TRUE(binding.binding);
    for (const auto mode : {GatewayDutyPricing::SQUARED_AGE, GatewayDutyPricing::LINEAR_AGE}) {
        params.gatewayDutyPricing = mode;
        for (const GatewayDutyBudget duty : {GatewayDutyBudget{}, headroom}) {
            const auto same = choose(duty);
            TEST_ASSERT_EQUAL_UINT8(ordinary.count, same.count);
            for (uint8_t i = 0; i < same.count; ++i) {
                TEST_ASSERT_EQUAL_UINT16(ordinary.nodes[i].id, same.nodes[i].id);
                TEST_ASSERT_EQUAL_UINT8(ordinary.nodes[i].budget, same.nodes[i].budget);
                TEST_ASSERT_EQUAL_UINT8(ordinary.nodes[i].requestSf, same.nodes[i].requestSf);
            }
        }
        for (unsigned i = 0; i < 8; ++i) {
            const auto priced = choose(binding);
            TEST_ASSERT_EQUAL_UINT8(1, priced.count);
            TEST_ASSERT_EQUAL_UINT16(registeredId(0, 1), priced.nodes[0].id);
        }
    }
}

// With identical positions that always have data, the policy settles into
// round-robin: once the history converged every position waits exactly one
// rotation sweep. Before that, the first gaps depend on when a position was
// first polled; they stay within the revisit bound and the run prints the
// last turn that ended an irregular gap.
void homogeneous_demand_is_served_in_round_robin_order() {
    TurnModel model(24);
    const uint32_t sweep = rotationSweepFrames(1, 32, model.profiles, model.boosts, 24);
    model.steadyFrom = 200;
    model.regularGap = sweep;
    model.run(400, [](uint16_t, uint32_t) { return true; });
    uint32_t worst = 0;
    for (uint16_t p = 0; p < 24; ++p) worst = std::max(worst, model.maxGap[p]);
    std::printf("HOMOGENEOUS,registry=24,sweep=%lu,worst_gap=%lu,last_irregular_turn=%lu\n",
                static_cast<unsigned long>(sweep), static_cast<unsigned long>(worst),
                static_cast<unsigned long>(model.lastIrregular));
    TEST_ASSERT_TRUE(worst <= kFreshnessParams.revisitFactor * sweep + 24 - 1);
    for (uint16_t p = 0; p < 24; ++p) TEST_ASSERT_EQUAL_UINT32(sweep, model.steadyGap[p]);
}

// The only registered Client gets a slot in every frame, also when 40 % of its
// polls stay unanswered and silence raises its Request SF.
void one_registered_client_is_selected_in_every_frame() {
    constexpr uint32_t turns = 600;
    for (uint32_t seed = 1; seed <= 20; ++seed) {
        Rng rng(seed);
        TurnModel model(1);
        Rotation rotation{1};
        uint8_t silent = 0;
        uint32_t boosted = 0;
        model.run(turns, [&](uint16_t, uint32_t) {
            const auto group = rotation.select(1, 32, model.profiles, model.boosts);
            checkGroup(group, 1, 1, 32, model.profiles, model.boosts);
            const bool answered = rng.unit() >= 0.4f;
            silent = answered ? 0 : uint8_t(silent + 1);
            model.boosts[0] = boostRequest(silent) ? phy::maxDataSf : kControlSf;
            boosted += boostRequest(silent);
            return answered;
        });
        TEST_ASSERT_TRUE(boosted > 0);
        TEST_ASSERT_EQUAL_UINT32(turns, model.lastTurn[0]);
        TEST_ASSERT_EQUAL_UINT32(1, model.maxGap[0]);
    }
}

// A Client accepts a revision 4 group of any registered IDs in increasing
// order and refuses a group in another order or with an unregistered ID.
bool clientAcceptsGroup(std::initializer_list<uint16_t> ids) {
    DeviceConfig gc, cc;
    gc.role = DeviceRole::GATEWAY;
    gc.nodeId = 1;
    gc.site = attenuatedSite();
    cc.role = DeviceRole::CLIENT;
    cc.nodeId = 2;
    cc.site = attenuatedSite();
    soak::Credentials gs(gc, 8), cs(cc, 4);  // The Gateway knows more Clients than this one does.
    SecureLink gateway, clientSecurity;
    TEST_ASSERT_NULL(gateway.load(gs, gc, soak::soakEntropy));
    TEST_ASSERT_NULL(clientSecurity.load(cs, cc, soak::soakEntropy));
    FakeRadioTransport radio;
    SerialLogger log;
    log.begin(cc);
    PayloadPort port;
    MulticlientLink client(cc, radio, log, port, 4, kDefaultPayloadCeiling, clientSecurity);
    host_clock::set(0);
    client.update(0, {});
    beacon_frame::v10::Beacon roster;
    for (const auto id : ids) roster.entries[roster.n++] = {uint8_t(registryPosition(id, 1)), 9, 32};
    roster.count[0] = roster.n;
    roster.ceiling = 32;
    CapturedPacket packet;
    TEST_ASSERT_TRUE(gateway.sealSpan({gateway.newBoot(0), 1}, roster, packet.bytes, packet.length));
    const uint64_t at = 20000000;
    host_clock::set(at);
    auto event = radio.deliver(packet);
    event.hasCompletionTime = true;
    event.completionUs = at;
    client.update(at, event);
    while (!log.empty()) log.drain();
    return client.telemetry().frame == 1;
}

void clients_accept_any_order_of_registered_positions() {
    TEST_ASSERT_TRUE(clientAcceptsGroup({2, 4}));
    TEST_ASSERT_TRUE(clientAcceptsGroup({3, 5}));  // A group without this Client is valid too.
    TEST_ASSERT_TRUE(clientAcceptsGroup({4, 2}));
    TEST_ASSERT_FALSE(clientAcceptsGroup({2, 9}));
}

// ------------------------------------------------------------ end to end

// Samples carry their source ID and generation time. The Gateway's callback
// keeps the age of the freshest delivered sample per Client and integrates
// it, and the time it spends above twice the Client's reporting period.
struct AgeBook {
    struct Source {
        uint64_t periodUs = 0;
        uint64_t nextUs = 0;
        uint64_t freshestGenUs = 0;
        uint64_t sinceUs = 0;
        double area = 0;
        double overUs = 0;
        unsigned delivered = 0;
    };
    std::vector<Source> sources;
    const LinkPair* net = nullptr;
    uint64_t fromUs = 0;
    void advance(Source& s, uint64_t to) {
        const uint64_t a = std::max(s.sinceUs, fromUs);
        if (to > a) {
            const double ageA = double(a - s.freshestGenUs), ageB = double(to - s.freshestGenUs);
            s.area += (ageA + ageB) / 2 * double(to - a);
            const double limit = double(s.freshestGenUs) + 2.0 * double(s.periodUs);
            const double over = double(to) - std::max(double(a), limit);
            if (over > 0) s.overUs += over;
        }
        s.sinceUs = std::max(s.sinceUs, to);
    }
    static SinkResult sink(void* context, const PayloadDelivery& d) {
        auto& book = *static_cast<AgeBook*>(context);
        const uint16_t id = get16(d.bytes + kRecordHeaderBytes);
        const uint64_t gen = uint64_t(get32(d.bytes + kRecordHeaderBytes + 2)) * 1000u;
        auto& s = book.sources[id - 2];
        book.advance(s, book.net->now);
        if (gen > s.freshestGenUs) s.freshestGenUs = gen;
        ++s.delivered;
        return SinkResult::ACCEPTED;
    }
};

struct Outcome { double normalizedAge = 0, fastAge = 0, slowAge = 0, fastOver = 0, slowOver = 0; };

// Two fast Clients report every 30 s and the others every 300 s, with random
// phases. Each Client keeps only its newest sample (LATEST_VALUE).
Outcome runMixedReporting(ScheduleMode rule, uint32_t seed, uint16_t clients, unsigned frames) {
    AgeBook book;
    book.sources.resize(clients);
    LinkPair net(clients, AgeBook::sink, &book, 0, nullptr, rule);
    net.tickUs = 4000;  // Well inside the 60 ms launch and 80 ms receive windows.
    book.net = &net;
    std::vector<PayloadQueue> queues(clients);
    Rng rng(seed);
    for (uint16_t i = 0; i < clients; ++i) {
        QueueSettings s;
        s.policy = QueuePolicy::LATEST_VALUE;
        s.capacity = 1;
        TEST_ASSERT_TRUE(queues[i].begin(s, kDefaultPayloadCeiling, 100 + i));
        net.client(i).queue = &queues[i];
        auto& src = book.sources[i];
        src.periodUs = (i < 2 ? 30 : 300) * 1000000ull;
        src.nextUs = 20000000ull + rng.below(uint32_t(src.periodUs / 1000)) * 1000ull;
    }
    const uint64_t end = uint64_t(frames) * kAdaptivePeriodUs;
    book.fromUs = end / 4;  // Warm-up: the first quarter is not counted.
    while (net.now < end) {
        for (uint16_t i = 0; i < clients; ++i) {
            auto& src = book.sources[i];
            if (net.now < src.nextUs) continue;
            uint8_t sample[8]{};
            put16(sample, uint16_t(i + 2));
            put32(sample + 2, uint32_t(net.now / 1000));
            queues[i].submit(sample, sizeof(sample), net.now);
            src.nextUs += src.periodUs;
            net.client(i).port->setNextSampleAt(src.nextUs);
        }
        net.tick();
    }
    Outcome out;
    const double span = double(end - book.fromUs);
    unsigned fast = 0, slow = 0;
    for (uint16_t i = 0; i < clients; ++i) {
        auto& s = book.sources[i];
        book.advance(s, end);
        TEST_ASSERT_TRUE_MESSAGE(s.delivered > 0, "A Client never delivered");
        const double age = s.area / span / double(s.periodUs);
        const double over = s.overUs / span;
        out.normalizedAge += age / clients;
        if (i < 2) { out.fastAge += age; out.fastOver += over; ++fast; }
        else { out.slowAge += age; out.slowOver += over; ++slow; }
    }
    out.fastAge /= fast; out.fastOver /= fast; out.slowAge /= slow; out.slowOver /= slow;
    std::printf("E2E,rule=%s,seed=%lu,clients=%u,frames=%u,normalized_age=%.3f,fast_age=%.3f,slow_age=%.3f,"
                "fast_over_2T=%.3f,slow_over_2T=%.3f\n", scheduleModeName(rule), static_cast<unsigned long>(seed),
                unsigned(clients), frames, out.normalizedAge, out.fastAge, out.slowAge, out.fastOver, out.slowOver);
    return out;
}

// Check the age comparison for this deterministic mixed-rate scenario.
// The scenarios use the production state machines and a fake radio.
void adaptive_mode_serves_mixed_reporting_end_to_end() {
    for (uint32_t seed : {11u, 12u}) {
        const auto rr = runMixedReporting(ScheduleMode::ROTATION, seed, 36, 120);
        const auto fr = runMixedReporting(ScheduleMode::ADAPTIVE, seed, 36, 120);
        TEST_ASSERT_TRUE_MESSAGE(fr.fastOver <= rr.fastOver, "Fast Client age exceeded the bound more often");
        TEST_ASSERT_TRUE_MESSAGE(fr.normalizedAge <= rr.normalizedAge, "Mean normalized age rose");
    }
}
}  // namespace

void setUp() { Serial.reset(); host_clock::set(0); }
void tearDown() {}

int main() {
    UNITY_BEGIN();
    RUN_TEST(freshness_groups_always_fit_and_are_canonical);
    RUN_TEST(estimates_follow_poll_outcomes);
    RUN_TEST(saturation_guard_breaks_the_poll_rate_feedback);
    RUN_TEST(revisit_bound_holds_against_a_hostile_demand_mix);
    RUN_TEST(duty_pricing_keeps_the_revisit_bound_with_one_affordable_slot);
    RUN_TEST(duty_pricing_is_deterministic_and_inert_with_headroom);
    RUN_TEST(homogeneous_demand_is_served_in_round_robin_order);
    RUN_TEST(one_registered_client_is_selected_in_every_frame);
    RUN_TEST(clients_accept_any_order_of_registered_positions);
    RUN_TEST(adaptive_mode_serves_mixed_reporting_end_to_end);
    return UNITY_END();
}
