// SPDX-License-Identifier: GPL-3.0-only
#include <unity.h>
#include "../support/rf_test_site.h"
#include "../support/secure_credentials.h"

using namespace adaptive_lora;
using namespace adaptive_lora::test::soak;
namespace bf = beacon_frame;

namespace {
DeviceConfig config(bool gateway) {
    DeviceConfig c;
    c.nodeId = gateway ? 1 : 2;
    c.role = gateway ? DeviceRole::GATEWAY : DeviceRole::CLIENT;
    return adaptive_lora::test::withTestSite(c);
}

void power_loss_after_counter_write_before_tx() {
    Credentials store(config(false), 1);
    uint32_t firstBoot;
    {
        SecureLink first;
        TEST_ASSERT_NULL(first.load(store, config(false), soakEntropy));
        firstBoot = first.newBoot(0);
        TEST_ASSERT_NOT_EQUAL(0, firstBoot);
        TEST_ASSERT_EQUAL_UINT32(firstBoot >> 12, get32(store.session.at("boot_v8").data()));
    }
    SecureLink restarted;
    TEST_ASSERT_NULL(restarted.load(store, config(false), soakEntropy));
    store.failSessionWrites = true;
    TEST_ASSERT_EQUAL_UINT32(0, restarted.newBoot(0));
    store.failSessionWrites = false;
    TEST_ASSERT_EQUAL_UINT32(firstBoot + 4096, restarted.newBoot(0));
}

void new_counter_leaves_room_for_half_a_million_resets() {
    uint32_t largest = 0;
    for (unsigned i = 0; i < 64; ++i) {
        Credentials store(config(false), 1);
        SecureLink link;
        TEST_ASSERT_NULL(link.load(store, config(false), soakEntropy));
        const auto counter = link.newBoot(0) >> 12;
        TEST_ASSERT_GREATER_THAN_UINT32(0, counter);
        TEST_ASSERT_LESS_OR_EQUAL_UINT32(0xFFFFF / 2, counter);
        largest = std::max(largest, counter);
    }
    TEST_ASSERT_GREATER_THAN_UINT32(0xFFFFF / 8, largest);  // The start is still random.
}

void incarnation_rollover_and_exhaustion() {
    Credentials store(config(false), 1);
    auto& saved = store.session["boot_v8"];
    saved.resize(8);
    put32(saved.data(), 0xFFFFE);
    put32(saved.data() + 4, ~uint32_t{0xFFFFE});
    SecureLink link;
    TEST_ASSERT_NULL(link.load(store, config(false), soakEntropy));
    uint32_t boot = link.newBoot(0);
    TEST_ASSERT_EQUAL_HEX32(0xFFFFF000, boot);
    for (unsigned i = 1; i <= 4095; ++i) {
        boot = link.newBoot(boot);
        TEST_ASSERT_EQUAL_HEX32(0xFFFFF000 + i, boot);
    }
    TEST_ASSERT_EQUAL_UINT32(0, link.newBoot(boot));
    SecureLink restarted;
    TEST_ASSERT_NULL(restarted.load(store, config(false), soakEntropy));
    TEST_ASSERT_EQUAL_UINT32(0, restarted.newBoot(0));
    saved[4] ^= 1;
    TEST_ASSERT_EQUAL_UINT32(0, restarted.newBoot(0));
}

void ack_binds_target_frame_count_slot_boot_record_and_confirmation_at_tx() {
    const uint32_t boot = 0xDD001;
    DataAttempt attempt{{{3, 100}, boot, 2, 1, 9, 7, 0, false}, 17, 2, {9}, {1}};
    const uint8_t epoch[secure::epochBytes]{1};
    const uint8_t oldEpoch[secure::epochBytes]{2};
    bf::Beacon feedback;
    feedback.m = 2;
    feedback.ackBack = 1;
    feedback.bitmap = bf::slotBit(1);
    TEST_ASSERT_FALSE(attempt.acknowledged({3, 103}, feedback, boot, 17, epoch));
    TEST_ASSERT_FALSE(attempt.acknowledged({3, 101}, feedback, boot, 17, epoch));
    feedback.e = 1;
    feedback.echoes[0] = {1, {8}};
    TEST_ASSERT_FALSE(attempt.acknowledged({3, 101}, feedback, boot, 17, epoch));
    feedback.echoes[0].tag[0] = 9;
    feedback.n = 1;  // The new roster has a different size.
    TEST_ASSERT_TRUE(attempt.acknowledged({3, 101}, feedback, boot, 17, epoch));
    TEST_ASSERT_FALSE(attempt.acknowledged({3, 101}, feedback, boot, 17, oldEpoch));
    TEST_ASSERT_FALSE(attempt.acknowledged({4, 101}, feedback, boot, 17, epoch));
    TEST_ASSERT_FALSE(attempt.acknowledged({3, 101}, feedback, boot + 1, 17, epoch));
    TEST_ASSERT_FALSE(attempt.acknowledged({3, 101}, feedback, boot, 18, epoch));
    feedback.m = 3;
    TEST_ASSERT_FALSE(attempt.acknowledged({3, 101}, feedback, boot, 17, epoch));
    feedback.m = 2;
    feedback.e = 0;
    attempt.data.confirmed = true;
    TEST_ASSERT_TRUE(attempt.acknowledged({3, 101}, feedback, boot, 17, epoch));
    TEST_ASSERT_FALSE(attempt.acknowledged({3, 1}, feedback, boot, 17, epoch));
    TEST_ASSERT_FALSE(attempt.acknowledged({3, 101}, feedback, boot, 17 + 1, epoch));
}

void wire_round_trip_and_authenticated_data_fields() {
    Credentials gatewayStore(config(true), 1);
    Credentials clientStore(config(false), 1);
    SecureLink gateway, client;
    TEST_ASSERT_NULL(gateway.load(gatewayStore, config(true), soakEntropy));
    TEST_ASSERT_NULL(client.load(clientStore, config(false), soakEntropy));
    const auto session = gateway.newBoot(0);
    const auto boot = client.newBoot(0);
    bf::Beacon roster;
    roster.n = 1;
    roster.entries[0] = {0, 9, 32};
    uint8_t bytes[kRadioPacketLimit];
    size_t length;
    TEST_ASSERT_TRUE(gateway.sealBeacon({session, 1}, roster, bytes, length));
    TEST_ASSERT_EQUAL(8, bytes[2]);
    TEST_ASSERT_EQUAL(5, get16(bytes + 24));
    TEST_ASSERT_EQUAL(bf::beaconBytes(1, 0, 0), length);
    BeaconIdentity identity;
    bf::Beacon decoded;
    uint8_t epoch[secure::epochBytes];
    TEST_ASSERT_TRUE(client.inspectBeacon(bytes, length, identity, decoded));
    TEST_ASSERT_TRUE(client.verifyBeacon(bytes, length, epoch));
    bytes[length - 1] ^= 1;
    TEST_ASSERT_FALSE(client.verifyBeacon(bytes, length, epoch));
    bytes[2] = 7;
    TEST_ASSERT_FALSE(client.inspectBeacon(bytes, length, identity, decoded));
    client.acceptEpoch(epoch);

    const uint8_t sample[]{1, 2, 3, 4, 5, 6, 7};
    DataIdentity data{{session, 1}, boot, 2, 0, 9, sizeof(sample), 2, false};
    TEST_ASSERT_TRUE(client.sealData(data, sample, bytes, length));
    TEST_ASSERT_EQUAL(bf::kDataOverhead + sizeof(sample), length);
    DataIdentity actual;
    uint8_t decodedSample[sizeof(sample)];
    TEST_ASSERT_TRUE(gateway.inspectData(bytes, length, actual));
    TEST_ASSERT_TRUE(gateway.openData(bytes, length, actual, decodedSample));
    TEST_ASSERT_EQUAL_UINT8_ARRAY(sample, decodedSample, sizeof(sample));
    for (size_t offset : {20, 21, 27, 28, 32}) {
        bytes[offset] ^= 1;
        TEST_ASSERT_TRUE(gateway.inspectData(bytes, length, actual));
        TEST_ASSERT_FALSE(gateway.openData(bytes, length, actual, decodedSample));
        bytes[offset] ^= 1;
    }
    TEST_ASSERT_FALSE(client.sealData(data, sample, bytes, length));
    data.beacon.frame = UINT32_MAX;
    TEST_ASSERT_TRUE(client.sealData(data, sample, bytes, length));
    data.beacon.frame = 1;
    TEST_ASSERT_FALSE(client.sealData(data, sample, bytes, length));
    TEST_ASSERT_EQUAL_UINT32(session + 1, gateway.newBoot(session));
    TEST_ASSERT_TRUE(gateway.sealBeacon({session + 1, 1}, roster, bytes, length));
    TEST_ASSERT_TRUE(client.verifyBeacon(bytes, length, epoch));
    client.acceptEpoch(epoch);
    data.beacon.session = session + 1;
    TEST_ASSERT_TRUE(client.sealData(data, sample, bytes, length));
}

void revoked_or_wrong_key_cannot_open_data() {
    for (bool revoked : {false, true}) {
        Credentials gatewayStore(config(true), 2);
        Credentials clientStore(config(false), 2);
        if (revoked) std::memset(gatewayStore.record + 28 + secure::privateKeyBytes, 0, secure::keyBytes);
        else clientStore.record[28 + secure::publicKeyBytes] ^= 1;
        SecureLink gateway, client;
        TEST_ASSERT_NULL(gateway.load(gatewayStore, config(true), soakEntropy));
        TEST_ASSERT_NULL(client.load(clientStore, config(false), soakEntropy));
        const auto session = gateway.newBoot(0);
        const auto boot = client.newBoot(0);
        bf::Beacon roster;
        roster.n = 1;
        roster.entries[0] = {0, 9, 32};
        uint8_t bytes[kRadioPacketLimit], epoch[secure::epochBytes];
        size_t length;
        TEST_ASSERT_TRUE(gateway.sealBeacon({session, 1}, roster, bytes, length));
        TEST_ASSERT_TRUE(client.verifyBeacon(bytes, length, epoch));
        client.acceptEpoch(epoch);
        const DataIdentity data{{session, 1}, boot, 2, 0, 9, 1, 0, false};
        uint8_t sample[]{1};
        TEST_ASSERT_TRUE(client.sealData(data, sample, bytes, length));
        TEST_ASSERT_FALSE(gateway.openData(bytes, length, data, sample));
    }
}

}

void setUp() {}
void tearDown() {}

int main() {
    UNITY_BEGIN();
    RUN_TEST(power_loss_after_counter_write_before_tx);
    RUN_TEST(new_counter_leaves_room_for_half_a_million_resets);
    RUN_TEST(incarnation_rollover_and_exhaustion);
    RUN_TEST(ack_binds_target_frame_count_slot_boot_record_and_confirmation_at_tx);
    RUN_TEST(wire_round_trip_and_authenticated_data_fields);
    RUN_TEST(revoked_or_wrong_key_cannot_open_data);
    return UNITY_END();
}
