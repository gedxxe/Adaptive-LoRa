// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#include <Arduino.h>
#include <esp_timer.h>
#include <unity.h>
#include "../support/link_pair.h"
#include "../support/rf_test_site.h"
#include "../support/secure_credentials.h"
#include "app/health_report.h"

using namespace adaptive_lora;
using namespace adaptive_lora::test::soak;
namespace bf = beacon_frame;
namespace v10 = beacon_frame::v10;

namespace adaptive_lora {
struct MulticlientLinkTestAccess {
    static uint32_t beaconFrame(const MulticlientLink& link) { return link.identity_.frame; }
    static uint64_t reference(const MulticlientLink& link) { return link.anchorStart_; }
    static bool confirmed(const MulticlientLink& link) { return link.confirmed_; }
};
}

namespace {
DeviceConfig config(bool gateway) {
    DeviceConfig c;
    c.nodeId = gateway ? 1 : 2;
    c.role = gateway ? DeviceRole::GATEWAY : DeviceRole::CLIENT;
    return adaptive_lora::test::withTestSite(c);
}

// A write that reports success and stores another value. Without the read-back the number would be used, and a reset could give it
// out again.
struct WrongWrites final : ConfigStorage {
    explicit WrongWrites(bool gateway) : store(config(gateway), 1) {}
    Credentials store;
    bool wrong = false;
    bool begin(const char* name, bool readOnly) override { return store.begin(name, readOnly); }
    size_t getBytesLength(const char* key) override { return store.getBytesLength(key); }
    size_t getBytes(const char* key, void* out, size_t capacity) override { return store.getBytes(key, out, capacity); }
    size_t putBytes(const char* key, const void* bytes, size_t size) override {
        const auto written = store.putBytes(key, bytes, size);
        if (wrong && written) store.session[key][0] ^= 1;
        return written;
    }
    void end() override { store.end(); }
};

void a_counter_that_reads_back_wrong_is_never_used() {
    for (const bool gateway : {false, true}) {
        WrongWrites store(gateway);
        SecureLink link;
        TEST_ASSERT_NULL(link.load(store, config(gateway), soakEntropy));
        store.wrong = true;
        TEST_ASSERT_EQUAL_UINT32(0, link.newBoot(0));
        TEST_ASSERT_EQUAL_UINT32(0, link.clientBoot());
    }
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

void ack_binds_span_count_slot_session_and_confirmation_at_tx() {
    const uint32_t boot = 0xDD001;
    DataIdentity data{{3, 101}, boot, 2, 1, 9, 7, 0, false};
    const uint8_t tag[8]{9};
    SpanAttempts attempt;
    TEST_ASSERT_TRUE(attempt.append(data, 17, 100, 2, tag));
    v10::Beacon feedback;
    feedback.m = 2;
    feedback.ackBack = 3;
    feedback.bitmap.set(1);
    TEST_ASSERT_FALSE(attempt.acknowledged(0, {3, 104}, feedback, 0));
    TEST_ASSERT_FALSE(attempt.acknowledged(0, {3, 103}, feedback, 0));
    feedback.e = 1;
    feedback.echoes[0] = {1, {8}};
    TEST_ASSERT_FALSE(attempt.acknowledged(0, {3, 103}, feedback, 0));
    feedback.echoes[0].tag[0] = 9;
    feedback.n = 1;  // The new table has a different size.
    TEST_ASSERT_TRUE(attempt.acknowledged(0, {3, 103}, feedback, 0));
    TEST_ASSERT_FALSE(attempt.acknowledged(0, {4, 103}, feedback, 0));
    feedback.m = 3;
    TEST_ASSERT_FALSE(attempt.acknowledged(0, {3, 103}, feedback, 0));
    feedback.m = 2;
    feedback.e = 0;
    attempt.entries[0].confirmed = true;
    TEST_ASSERT_TRUE(attempt.acknowledged(0, {3, 103}, feedback, 0));
    TEST_ASSERT_FALSE(attempt.acknowledged(0, {3, 1}, feedback, 0));
}

void wire_round_trip_and_authenticated_data_fields() {
    Credentials gatewayStore(config(true), 1);
    Credentials clientStore(config(false), 1);
    SecureLink gateway, client;
    TEST_ASSERT_NULL(gateway.load(gatewayStore, config(true), soakEntropy));
    TEST_ASSERT_NULL(client.load(clientStore, config(false), soakEntropy));
    const auto session = gateway.newBoot(0);
    const auto boot = client.newBoot(0);
    v10::Beacon roster;
    roster.n = roster.count[0] = 1;
    roster.ceiling = 32;
    roster.entries[0] = {0, 9, 32};
    uint8_t bytes[kRadioPacketLimit];
    size_t length;
    TEST_ASSERT_TRUE(gateway.sealSpan({session, 1}, roster, bytes, length));
    TEST_ASSERT_EQUAL(11, bytes[2]);
    TEST_ASSERT_EQUAL(8, get16(bytes + 24));
    TEST_ASSERT_EQUAL(v10::beaconBytes(1, 0, 2, 0, 0, 0), length);
    BeaconIdentity identity;
    v10::Beacon decoded;
    uint8_t epoch[secure::epochBytes];
    TEST_ASSERT_TRUE(client.inspectSpan(bytes, length, identity, decoded));
    TEST_ASSERT_TRUE(client.verifySpan(bytes, length, epoch));
    bytes[length - 1] ^= 1;
    TEST_ASSERT_FALSE(client.verifySpan(bytes, length, epoch));
    bytes[2] = 7;
    TEST_ASSERT_FALSE(client.inspectSpan(bytes, length, identity, decoded));
    client.acceptEpoch(epoch);

    const uint8_t sample[]{1, 2, 3, 4, 5, 6, 7};
    DataIdentity data{{session, 1}, boot, 2, 0, 9, sizeof(sample), 2, false};
    TEST_ASSERT_TRUE(client.sealSpanData(data, sample, bytes, length));
    TEST_ASSERT_EQUAL(bf::kDataOverhead + sizeof(sample), length);
    DataIdentity actual;
    uint8_t decodedSample[sizeof(sample)];
    TEST_ASSERT_TRUE(gateway.inspectSpanData(bytes, length, actual));
    TEST_ASSERT_TRUE(gateway.openSpanData(bytes, length, actual, decodedSample));
    TEST_ASSERT_EQUAL_UINT8_ARRAY(sample, decodedSample, sizeof(sample));
    for (size_t offset : {20, 21, 27, 28, 32}) {
        bytes[offset] ^= 1;
        TEST_ASSERT_TRUE(gateway.inspectSpanData(bytes, length, actual));
        TEST_ASSERT_FALSE(gateway.openSpanData(bytes, length, actual, decodedSample));
        bytes[offset] ^= 1;
    }
    TEST_ASSERT_FALSE(client.sealSpanData(data, sample, bytes, length));
    ++data.slot;  // Another slot of the same frame has the same nonce (ERR-308).
    TEST_ASSERT_FALSE(client.sealSpanData(data, sample, bytes, length));
    --data.slot;
    data.beacon.frame = UINT32_MAX;
    TEST_ASSERT_TRUE(client.sealSpanData(data, sample, bytes, length));
    data.beacon.frame = 1;
    TEST_ASSERT_FALSE(client.sealSpanData(data, sample, bytes, length));
    TEST_ASSERT_EQUAL_UINT32(session + 1, gateway.newBoot(session));
    TEST_ASSERT_TRUE(gateway.sealSpan({session + 1, 1}, roster, bytes, length));
    TEST_ASSERT_TRUE(client.verifySpan(bytes, length, epoch));
    client.acceptEpoch(epoch);
    data.beacon.session = session + 1;
    TEST_ASSERT_TRUE(client.sealSpanData(data, sample, bytes, length));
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
        v10::Beacon roster;
        roster.n = roster.count[0] = 1;
    roster.ceiling = 32;
        roster.entries[0] = {0, 9, 32};
        uint8_t bytes[kRadioPacketLimit], epoch[secure::epochBytes];
        size_t length;
        TEST_ASSERT_TRUE(gateway.sealSpan({session, 1}, roster, bytes, length));
        TEST_ASSERT_TRUE(client.verifySpan(bytes, length, epoch));
        client.acceptEpoch(epoch);
        const DataIdentity data{{session, 1}, boot, 2, 0, 9, 1, 0, false};
        uint8_t sample[]{1};
        TEST_ASSERT_TRUE(client.sealSpanData(data, sample, bytes, length));
        TEST_ASSERT_FALSE(gateway.openSpanData(bytes, length, data, sample));
    }
}

SinkResult acceptSample(void*, const PayloadDelivery&) { return SinkResult::ACCEPTED; }

// RR7: a relay hides the original Beacons and delays each one by the most that
// the Client accepts. The reference moves by the drift allowance of each frame.
// The live Beacons are then early until the radio restart drops the anchor.
void relayed_beacons_shift_the_reference_slowly_and_the_client_recovers() {
    constexpr unsigned relayed = 120;
    constexpr uint64_t step = beaconToleranceUs(kAdaptivePeriodUs) - kBeaconToleranceUs;
    TEST_ASSERT_EQUAL_UINT64(1500, step);
    adaptive_lora::test::LinkPair net(1, acceptSample, nullptr);
    auto& link = *net.client().link;
    const uint8_t sample[4]{1, 2, 3, 4};
    const auto frame = [&] {
        if (!net.client().port->pending()) net.client().port->submit(sample, sizeof(sample));
        net.runFrames(1);
    };
    for (int i = 0; i < 5; ++i) frame();
    TEST_ASSERT_TRUE(MulticlientLinkTestAccess::confirmed(link));
    const auto first = MulticlientLinkTestAccess::beaconFrame(link);
    const auto stale = link.telemetry().staleBeacons;
    const auto before = MulticlientLinkTestAccess::reference(link);

    unsigned count = 0;
    net.delay = [&](MessageType type, size_t to) -> uint64_t {
        return type == MessageType::BEACON && to == 1 ? 78000 + step * count++ : 0;
    };
    for (unsigned i = 0; i < relayed; ++i) frame();
    net.delay = nullptr;
    const auto last = MulticlientLinkTestAccess::beaconFrame(link);
    TEST_ASSERT_EQUAL_UINT32(first + v10::kMinFrames * relayed, last);  // A period is one span of two frames.
    TEST_ASSERT_EQUAL_UINT32(stale, link.telemetry().staleBeacons);
    const auto shift = MulticlientLinkTestAccess::reference(link) - before - uint64_t(relayed) * kAdaptivePeriodUs;
    // The simulated loop adds at most one tick.
    TEST_ASSERT_LESS_OR_EQUAL_UINT64(relayed * step + net.tickUs, shift);
    TEST_ASSERT_GREATER_THAN_UINT64(kBeaconToleranceUs, shift);

    // The recovery rule of FirmwareRuntime.
    const uint64_t end = net.now + 2 * uint64_t(kLinkLostPeriods) * kAdaptivePeriodUs;
    unsigned restarts = 0;
    while (MulticlientLinkTestAccess::beaconFrame(link) == last && net.now < end) {
        if (!restarts && link.beaconsMissing(net.now, kLinkLostBeacons, uint64_t(kLinkLostPeriods) * kAdaptivePeriodUs)) {
            link.radioRestarted();
            ++restarts;
        }
        net.tick();
    }
    TEST_ASSERT_EQUAL_UINT(1, restarts);
    TEST_ASSERT_EQUAL_UINT32(last + v10::kMinFrames * (kLinkLostPeriods + 1), MulticlientLinkTestAccess::beaconFrame(link));
    const auto accepted = link.telemetry().accepted;
    for (int i = 0; i < 3; ++i) frame();
    TEST_ASSERT_GREATER_THAN_UINT32(accepted, link.telemetry().accepted);
}
}

void setUp() {}
void tearDown() {}

int main() {
    UNITY_BEGIN();
    RUN_TEST(a_counter_that_reads_back_wrong_is_never_used);
    RUN_TEST(power_loss_after_counter_write_before_tx);
    RUN_TEST(new_counter_leaves_room_for_half_a_million_resets);
    RUN_TEST(incarnation_rollover_and_exhaustion);
    RUN_TEST(ack_binds_span_count_slot_session_and_confirmation_at_tx);
    RUN_TEST(wire_round_trip_and_authenticated_data_fields);
    RUN_TEST(revoked_or_wrong_key_cannot_open_data);
    RUN_TEST(relayed_beacons_shift_the_reference_slowly_and_the_client_recovers);
    return UNITY_END();
}
