// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
// The rotation selector and registry mapping: every registered position is
// served once per sweep, groups fit the frame, and the cursor never skips.
#include <unity.h>
#include <array>
#include <cstdio>
#include "common/protocol/freshness_scheduler.h"
#include "common/protocol/multiclient_protocol.h"
#include "common/radio/airtime_accountant.h"

using namespace adaptive_lora;
using namespace adaptive_lora::multiclient;

namespace {
void rotation_covers_each_population_once_at_each_sf() {
    const uint16_t populations[] = {1, 4, 8, 16, 32, 64, 70, 84, 128};
    for (const auto count : populations) {
        for (uint8_t sf = kBaseSf; sf <= phy::maxDataSf; ++sf) {
            std::array<uint8_t, kPopulationLimit> profiles;
            profiles.fill(sf);
            Rotation rotation{count};
            unsigned visits = 0;
            unsigned frames = 0;
            do {
                const auto group = rotation.select(17, 32, profiles.data());
                TEST_ASSERT_TRUE(group.valid(17));
                Plan ceiling;
                ceiling.count = group.count;
                for (uint8_t i = 0; i < group.count; ++i) {
                    TEST_ASSERT_EQUAL_UINT16(registeredId(visits, 17), group.nodes[i].id);
                    TEST_ASSERT_EQUAL_UINT16(visits, registryPosition(group.nodes[i].id, 17));
                    TEST_ASSERT_EQUAL_UINT8(32, group.nodes[i].budget);
                    ceiling.slots[i] = {1, group.nodes[i].budget, sf};
                    ++visits;
                }
                TEST_ASSERT_TRUE(ceiling.matches(group));
                ++frames;
            } while (rotation.next);
            TEST_ASSERT_EQUAL_UINT(count, visits);
            std::printf("CAPACITY,n=%u,sf=%u,frames=%u,period_s=%lu\n", unsigned(count), unsigned(sf), frames,
                        static_cast<unsigned long>(frames) * kAdaptivePeriodUs / 1000000u);
        }
    }
}

// Every payload ceiling that a role record may hold stays schedulable: at
// each DATA SF the full registry is served once per sweep, and each group's
// reservation at that ceiling fits the frame.
void every_payload_ceiling_serves_the_full_registry_at_each_sf() {
    for (unsigned ceiling = 1; ceiling <= kMaxData; ++ceiling) {
        const auto limit = scheduleFeasibility({}, {}, kPopulationLimit, uint8_t(ceiling)).group;
        for (uint8_t sf = kBaseSf; sf <= phy::maxDataSf; ++sf) {
            std::array<uint8_t, kPopulationLimit> profiles;
            profiles.fill(sf);
            Rotation rotation{kPopulationLimit};
            unsigned visits = 0;
            do {
                const auto group = rotation.select(1, uint8_t(ceiling), profiles.data());
                TEST_ASSERT_GREATER_THAN_UINT(0, group.count);
                TEST_ASSERT_LESS_OR_EQUAL_UINT(limit, group.count);
                if (sf == phy::maxDataSf) TEST_ASSERT_EQUAL_UINT8(1, group.count);
                TEST_ASSERT_TRUE(group.valid(1));
                Plan reserved;
                reserved.count = group.count;
                for (uint8_t i = 0; i < group.count; ++i) {
                    TEST_ASSERT_EQUAL_UINT8(ceiling, group.nodes[i].budget);
                    reserved.slots[i] = {1, group.nodes[i].budget, sf};
                    ++visits;
                }
                TEST_ASSERT_TRUE(reserved.matches(group));
            } while (rotation.next);
            TEST_ASSERT_EQUAL_UINT(kPopulationLimit, visits);
        }
    }
}

void expensive_group_leaves_next_client_at_cursor() {
    std::array<uint8_t, kPopulationLimit> profiles;
    profiles.fill(phy::maxDataSf);
    Rotation rotation{32};
    const auto group = rotation.select(1, kMaxData, profiles.data());
    TEST_ASSERT_TRUE(group.count > 0 && group.count < kMaxClients);
    TEST_ASSERT_EQUAL_UINT(group.count, rotation.next);
    profiles[rotation.next] = kBaseSf;
    TEST_ASSERT_EQUAL_UINT16(group.count + 2, rotation.select(1, kMaxData, profiles.data()).nodes[0].id);
}

void registry_ids_skip_the_gateway_and_round_trip() {
    for (const uint16_t gateway : {uint16_t(1), uint16_t(5), uint16_t(130), uint16_t(65534)}) {
        uint16_t previous = 0;
        for (uint16_t position = 0; position < kPopulationLimit; ++position) {
            const auto id = registeredId(position, gateway);
            TEST_ASSERT_NOT_EQUAL(gateway, id);
            TEST_ASSERT_NOT_EQUAL(0, id);
            TEST_ASSERT_TRUE(id > previous);
            TEST_ASSERT_EQUAL_UINT16(position, registryPosition(id, gateway));
            TEST_ASSERT_TRUE(registeredClient(id, gateway, kPopulationLimit));
            previous = id;
        }
        TEST_ASSERT_FALSE(registeredClient(gateway, gateway, kPopulationLimit));
        TEST_ASSERT_FALSE(registeredClient(0, gateway, kPopulationLimit));
        TEST_ASSERT_FALSE(registeredClient(uint16_t(registeredId(kPopulationLimit - 1, gateway) + 1), gateway,
                                           kPopulationLimit));
    }
}

void full_registry_sweep_at_32_bytes() {
    // Each SF7 group holds three Clients, so 128 Clients take 43 frames (645 s).
    std::array<uint8_t, kPopulationLimit> profiles;
    profiles.fill(kBaseSf);
    Rotation rotation{kPopulationLimit};
    unsigned frames = 0, served = 0;
    do {
        const auto group = rotation.select(1, kDefaultPayloadCeiling, profiles.data());
        TEST_ASSERT_EQUAL_UINT(served + 2, group.nodes[0].id);
        served += group.count;
        ++frames;
    } while (rotation.next);
    TEST_ASSERT_EQUAL_UINT(kPopulationLimit, served);
    TEST_ASSERT_EQUAL_UINT(43, frames);
}

void invalid_inputs_form_no_group_and_keep_the_cursor() {
    std::array<uint8_t, kPopulationLimit> profiles;
    profiles.fill(kBaseSf);
    Rotation rotation{8};
    TEST_ASSERT_EQUAL_UINT(0, rotation.select(1, kMaxData + 1, profiles.data()).count);
    TEST_ASSERT_EQUAL_UINT(0, rotation.select(0, kDefaultPayloadCeiling, profiles.data()).count);
    TEST_ASSERT_EQUAL_UINT(0, rotation.select(1, kDefaultPayloadCeiling, nullptr).count);
    profiles[0] = phy::maxDataSf + 1;
    TEST_ASSERT_EQUAL_UINT(0, rotation.select(1, kDefaultPayloadCeiling, profiles.data()).count);
    TEST_ASSERT_EQUAL_UINT(0, rotation.next);
    Rotation empty{0};
    TEST_ASSERT_EQUAL_UINT(0, empty.select(1, kDefaultPayloadCeiling, profiles.data()).count);
}

regulatory::AccessRules duty(uint64_t windowS, uint64_t limitUs) {
    regulatory::AccessRules rules;
    rules.duty = {windowS * 1000000u, limitUs};
    return rules;
}

void feasibility_reserves_only_a_reachable_roster() {
    const auto ceiling = kDefaultPayloadCeiling;
    const auto exact = gatewayFrameTxUs(3) + kTxTimeoutUs;
    const auto f = scheduleFeasibility(duty(3600, exact), {}, kPopulationLimit, ceiling);
    TEST_ASSERT_NULL(f.reason);
    TEST_ASSERT_EQUAL_UINT8(3, f.group);
    TEST_ASSERT_EQUAL_UINT32(gatewayFrameTxUs(3), f.gatewayFrameTxUs);
    TEST_ASSERT_EQUAL_STRING("schedule_gateway_frame_exceeds_access_rule",
                             scheduleFeasibility(duty(3600, exact - 1), {}, kPopulationLimit, ceiling).reason);
    TEST_ASSERT_EQUAL_UINT8(2, scheduleFeasibility({}, {}, 2, ceiling).group);
    TEST_ASSERT_EQUAL_UINT8(4, scheduleFeasibility({}, {}, kPopulationLimit, 1).group);
}
// Start-time feasibility against the access rules of both roles.
void schedule_feasibility_rejects_frames_the_rules_cannot_hold() {
    // Without rules every valid network is feasible and unbounded.
    auto f = scheduleFeasibility({}, {}, 128, 64);
    TEST_ASSERT_NULL(f.reason);
    TEST_ASSERT_EQUAL_UINT8(3, f.group);
    TEST_ASSERT_EQUAL_UINT32(gatewayFrameTxUs(3), f.gatewayFrameTxUs);
    TEST_ASSERT_EQUAL_UINT32(clientFrameTxUs(64), f.clientFrameTxUs);
    TEST_ASSERT_EQUAL_UINT32(0, f.gatewayFramesPerWindow);
    // A registry smaller than a group needs a smaller Grant and bitmaps.
    TEST_ASSERT_EQUAL_UINT32(gatewayFrameTxUs(1), scheduleFeasibility({}, {}, 1, 32).gatewayFrameTxUs);
    // Indonesia: 1 % of 3600 s for both roles.
    const auto id = duty(3600, 36000000);
    f = scheduleFeasibility(id, id, 128, 32);
    TEST_ASSERT_NULL(f.reason);
    TEST_ASSERT_EQUAL_UINT32((36000000 - kTxTimeoutUs) / gatewayFrameTxUs(3), f.gatewayFramesPerWindow);
    TEST_ASSERT_EQUAL_UINT64(420000000, f.minFrameSpacingUs);
    const auto single = scheduleFeasibility(id, id, 1, 16);
    TEST_ASSERT_EQUAL_UINT32(9, single.gatewayFramesPerWindow);
    TEST_ASSERT_EQUAL_UINT64(420000000, single.minFrameSpacingUs);
    TEST_ASSERT_EQUAL_UINT64(420000000, single.clientMinFrameSpacingUs);
    std::printf("FEASIBILITY,profile=ID_920_923,registry=128,payload=32,gateway_frame_tx_us=%u,client_frame_tx_us=%u,"
                "frames_per_hour=%u,min_frame_spacing_s=%.3f\n", unsigned(f.gatewayFrameTxUs),
                unsigned(f.clientFrameTxUs), unsigned(f.gatewayFramesPerWindow), f.minFrameSpacingUs / 1e6);
    // Boundaries: one frame plus reusable headroom fits exactly.
    TEST_ASSERT_NULL(scheduleFeasibility(id, duty(60, clientFrameTxUs(32) + kTxTimeoutUs), 128, 32).reason);
    TEST_ASSERT_EQUAL_STRING("schedule_client_frame_exceeds_access_rule",
                             scheduleFeasibility(id, duty(60, clientFrameTxUs(32) + kTxTimeoutUs - 1), 128, 32).reason);
    // A dwell rule applies the same way.
    regulatory::AccessRules dwell;
    dwell.dwell = {20000000, 400000};
    TEST_ASSERT_EQUAL_STRING("schedule_gateway_frame_exceeds_access_rule",
                             scheduleFeasibility(dwell, {}, 1, 1).reason);
    // A short spacing never undercuts the superframe.
    f = scheduleFeasibility(duty(3600, 3600000000ull - 1), {}, 1, 1);
    TEST_ASSERT_EQUAL_UINT64(kAdaptivePeriodUs, f.minFrameSpacingUs);
    TEST_ASSERT_EQUAL_STRING("schedule_invalid_network", scheduleFeasibility({}, {}, 0, 32).reason);
    TEST_ASSERT_EQUAL_STRING("schedule_invalid_network", scheduleFeasibility({}, {}, 129, 32).reason);
    TEST_ASSERT_EQUAL_STRING("schedule_invalid_network", scheduleFeasibility({}, {}, 8, 0).reason);
    TEST_ASSERT_EQUAL_STRING("schedule_invalid_network", scheduleFeasibility({}, {}, 8, kMaxData + 1).reason);
}
// Property: over every group size and payload, the frame bounds cover the
// transmissions the calendar can schedule.
void frame_transmit_bounds_cover_the_calendar() {
    for (uint8_t n = 1; n <= kMaxClients; ++n) {
        TEST_ASSERT_EQUAL_UINT32(beaconAir(n) + grantAir(n) + kAttempts * feedbackAir(n), gatewayFrameTxUs(n));
        if (n > 1) TEST_ASSERT_TRUE(gatewayFrameTxUs(n) > gatewayFrameTxUs(n - 1));
    }
    for (uint8_t bytes = 1; bytes <= kMaxData; ++bytes)
        for (uint8_t sf = kBaseSf; sf <= phy::maxDataSf; ++sf)
            TEST_ASSERT_TRUE(requestAir() + kAttempts * dataAir(bytes, sf) <= clientFrameTxUs(bytes));
}

// Fixed SF and nominal completions. Replay Gateway airtime and roster
// coverage only. Every listed Client is assumed to have a successful exchange.
void eight_hour_duty_replay_at_full_registry() {
    const auto rules = regulatory::accessRules(*regulatory::find(regulatory::ProfileId::ID_920_923), true);
    constexpr uint64_t deadline = 8 * 3600 * 1000000ull;
    TEST_ASSERT_EQUAL_UINT64(0, deadline % rules.duty.windowUs);
    const auto budget = (deadline / rules.duty.windowUs) * rules.duty.limitUs;
    const auto ceiling = kDefaultPayloadCeiling;
    const auto airtimeForSingletonSweep = uint64_t(kPopulationLimit) * gatewayFrameTxUs(1);
    TEST_ASSERT_TRUE(airtimeForSingletonSweep > budget);

    for (bool freshness : {false, true}) {
        for (uint8_t sf : {kBaseSf, phy::maxDataSf}) {
            std::array<uint8_t, kPopulationLimit> profiles;
            profiles.fill(sf);
            PositionHistory history[kPopulationLimit]{};
            AirtimeAccountant counter;
            counter.configure(rules, 0);
            Rotation rotation{kPopulationLimit};
            uint32_t turns = 0, covered = 0;
            uint64_t end = 0;
            const auto tx = [&](uint64_t launch, uint32_t air) {
                TEST_ASSERT_TRUE(counter.admit(launch, kTxTimeoutUs));
                counter.settle(launch + air, air);
            };

            for (uint32_t frame = 1; frame * uint64_t(kAdaptivePeriodUs) < deadline; ++frame) {
                const uint64_t slot = frame * uint64_t(kAdaptivePeriodUs);
                auto probe = rotation;
                const auto roster = freshness
                    ? selectFreshness(1, ceiling, profiles.data(), nullptr, history, kPopulationLimit, frame, turns + 1)
                    : probe.select(1, ceiling, profiles.data());
                const auto count = roster.count;
                TEST_ASSERT_GREATER_THAN(0, count);
                if (sf == phy::maxDataSf) TEST_ASSERT_EQUAL_UINT8(1, count);
                if (!counter.reserveFrame(slot - kBeaconSealLeadUs, gatewayFrameTxUs(count),
                                          kAdaptivePeriodUs, kTxTimeoutUs)) continue;

                const auto before = counter.totals().txUs;
                Plan plan;
                plan.count = count;
                for (uint8_t i = 0; i < count; ++i) plan.slots[i] = {1, ceiling, sf};
                TEST_ASSERT_TRUE(plan.matches(roster));
                tx(slot, beaconAir(count));
                const auto grant = slot + beaconAir(count) + roster.grantStart();
                tx(grant, grantAir(count));
                for (uint8_t round = 0; round < kAttempts; ++round) {
                    const auto bitmap = grant + grantAir(count) + plan.feedbackStart(round);
                    tx(bitmap, feedbackAir(count));
                    end = bitmap + feedbackAir(count);
                }
                TEST_ASSERT_EQUAL_UINT64(gatewayFrameTxUs(count), counter.totals().txUs - before);
                if (end > deadline) break;
                rotation = probe;
                ++turns;
                for (uint8_t i = 0; i < count; ++i) {
                    auto& position = history[registryPosition(roster.nodes[i].id, 1)];
                    if (!position.lastTurn) ++covered;
                    position.turn(frame, turns);
                    position.request();
                    position.delivery(frame);
                }
                if (covered == kPopulationLimit) break;
            }
            std::printf("DUTY_8H,policy=%s,sf=%u,covered=%u,complete_frames=%u,last_frame_end_s=%.3f\n",
                        freshness ? "FRESHNESS" : "ROTATION", unsigned(sf), unsigned(covered),
                        unsigned(turns), end / 1e6);
            if (sf == kBaseSf) TEST_ASSERT_EQUAL_UINT(kPopulationLimit, covered);
            else {
                TEST_ASSERT_EQUAL_UINT(63, covered);
                TEST_ASSERT_LESS_OR_EQUAL_UINT(budget / gatewayFrameTxUs(1), covered);
            }
        }
    }
}
}  // namespace

// ADR-070: an SF10 position sends its Request at SF10. The Beacon carries
// that in bit 7 of the byte limit; the calendar uses each position's
// Request airtime, and Rotation::select reserves it.
void request_sf_follows_the_data_sf_and_round_trips_in_the_beacon() {
    TEST_ASSERT_EQUAL_UINT8(kControlSf, requestSfFor(kBaseSf));
    TEST_ASSERT_EQUAL_UINT8(kControlSf, requestSfFor(kControlSf));
    TEST_ASSERT_EQUAL_UINT8(phy::maxDataSf, requestSfFor(phy::maxDataSf));
    uint8_t profiles[4] = {7, 10, 9, 10};
    Rotation rotation{4};
    const auto roster = rotation.select(1, 32, profiles);
    TEST_ASSERT_TRUE(roster.count >= 1);
    for (uint8_t i = 0; i < roster.count; ++i)
        TEST_ASSERT_EQUAL_UINT8(requestSfFor(profiles[i]), roster.nodes[i].requestSf);
    Frame beacon;
    beacon.sourceId = 1;
    writeRoster(beacon, roster);
    for (uint8_t i = 0; i < roster.count; ++i)
        TEST_ASSERT_EQUAL_UINT8(roster.nodes[i].requestSf > kControlSf ? 0x80u : 0u, beacon.payload[7 + 3 * i] & 0x80u);
    Roster decoded;
    TEST_ASSERT_TRUE(readRoster(beacon, decoded));
    uint32_t start = kAfterControlUs;
    for (uint8_t i = 0; i < roster.count; ++i) {
        TEST_ASSERT_EQUAL_UINT8(roster.nodes[i].budget, decoded.nodes[i].budget);
        TEST_ASSERT_EQUAL_UINT8(roster.nodes[i].requestSf, decoded.nodes[i].requestSf);
        TEST_ASSERT_EQUAL_UINT32(start, decoded.requestStart(i));
        start += requestAir(decoded.nodes[i].requestSf) + kSlotGuardUs;
    }
    TEST_ASSERT_EQUAL_UINT32(start + kSlotGuardUs, decoded.grantStart());
    // A uniform SF9 roster keeps the revision 2 calendar.
    Roster plain{kAdaptivePeriodUs, 3, {{2, 32}, {3, 32}, {4, 32}}};
    TEST_ASSERT_EQUAL_UINT32(grantStart(3), plain.grantStart());
    TEST_ASSERT_EQUAL_UINT32(requestAir(10) - requestAir(9), grantStart(1, 10) - grantStart(1));
}

// A silent position's boosted SF10 Request slot costs calendar time, so the
// selector reserves it, and a boost never lowers an SF10 position.
void boosted_request_slots_are_reserved() {
    uint8_t profiles[3] = {7, 7, 7};
    uint8_t boosted[3] = {phy::maxDataSf, kControlSf, phy::maxDataSf};
    Rotation rotation{3};
    const auto roster = rotation.select(1, 32, profiles, boosted);
    TEST_ASSERT_EQUAL_UINT8(3, roster.count);
    TEST_ASSERT_EQUAL_UINT8(phy::maxDataSf, roster.nodes[0].requestSf);
    TEST_ASSERT_EQUAL_UINT8(kControlSf, roster.nodes[1].requestSf);
    TEST_ASSERT_EQUAL_UINT32(grantStart(3) + 2 * (requestAir(10) - requestAir(9)), roster.grantStart());
    Plan plan;
    plan.count = 3;
    for (uint8_t i = 0; i < 3; ++i) plan.slots[i] = {1, 32, kBaseSf};
    TEST_ASSERT_TRUE(reservationUs(plan, roster) > reservationUs(plan));
    TEST_ASSERT_TRUE(roster.valid(1));
    uint8_t invalid[3] = {12, kControlSf, kControlSf};  // Not a Request SF of this PHY.
    Rotation other{3};
    TEST_ASSERT_EQUAL_UINT8(0, other.select(1, 32, profiles, invalid).count);
    TEST_ASSERT_FALSE(boostRequest(0));
    TEST_ASSERT_FALSE(boostRequest(1));
    TEST_ASSERT_TRUE(boostRequest(kRequestBoostTurns));
    TEST_ASSERT_TRUE(boostRequest(UINT8_MAX));
}

void setUp() {}
void tearDown() {}

int main() {
    UNITY_BEGIN();
    RUN_TEST(rotation_covers_each_population_once_at_each_sf);
    RUN_TEST(every_payload_ceiling_serves_the_full_registry_at_each_sf);
    RUN_TEST(expensive_group_leaves_next_client_at_cursor);
    RUN_TEST(registry_ids_skip_the_gateway_and_round_trip);
    RUN_TEST(full_registry_sweep_at_32_bytes);
    RUN_TEST(invalid_inputs_form_no_group_and_keep_the_cursor);
    RUN_TEST(feasibility_reserves_only_a_reachable_roster);
    RUN_TEST(schedule_feasibility_rejects_frames_the_rules_cannot_hold);
    RUN_TEST(frame_transmit_bounds_cover_the_calendar);
    RUN_TEST(eight_hour_duty_replay_at_full_registry);
    RUN_TEST(request_sf_follows_the_data_sf_and_round_trips_in_the_beacon);
    RUN_TEST(boosted_request_slots_are_reserved);
    return UNITY_END();
}
