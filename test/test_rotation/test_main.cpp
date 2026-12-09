// SPDX-License-Identifier: GPL-3.0-only
// The rotation selector and registry mapping: every registered position is
// served once per sweep, groups fit the frame, and the cursor never skips.
#include <unity.h>
#include <array>
#include <cstdio>
#include "common/protocol/multiclient_protocol.h"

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
        for (uint8_t sf = kBaseSf; sf <= phy::maxDataSf; ++sf) {
            std::array<uint8_t, kPopulationLimit> profiles;
            profiles.fill(sf);
            Rotation rotation{kPopulationLimit};
            unsigned visits = 0;
            do {
                const auto group = rotation.select(1, uint8_t(ceiling), profiles.data());
                TEST_ASSERT_GREATER_THAN_UINT(0, group.count);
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
}  // namespace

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
    return UNITY_END();
}
