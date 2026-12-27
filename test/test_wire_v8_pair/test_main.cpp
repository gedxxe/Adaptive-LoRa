// SPDX-License-Identifier: GPL-3.0-only
#include <Arduino.h>
#include <unity.h>
#include "../support/link_pair.h"

using namespace adaptive_lora;
using namespace adaptive_lora::test;
namespace bf = beacon_frame;

namespace adaptive_lora {
struct MulticlientLinkTestAccess {
    static void putFrameAtWrap(MulticlientLink& link) { link.nextFrame_ = UINT32_MAX; }
    static demand_schedule::Client* demand(MulticlientLink& link) { return link.demand_; }
};
}

namespace {
struct Sink {
    bool refuse = false;
    unsigned calls = 0;
    static SinkResult deliver(void* context, const PayloadDelivery&) {
        auto& sink = *static_cast<Sink*>(context);
        ++sink.calls;
        return sink.refuse ? SinkResult::REFUSED : SinkResult::ACCEPTED;
    }
};
void submit(PairNode& client, uint16_t number = 1) {
    uint8_t record[kRecordHeaderBytes + 1]{};
    put32(record, 119);
    put16(record + 4, number);
    record[kRecordHeaderBytes] = 123;
    TEST_ASSERT_EQUAL(int(SubmitResult::QUEUED), int(client.port->submit(record, sizeof(record))));
}

void sink_refusal_never_acks_and_lost_ack_is_recovered() {
    Sink sink{true};
    LinkPair pair(1, Sink::deliver, &sink);
    submit(pair.client());
    pair.runFrames(3);
    TEST_ASSERT_EQUAL(1, sink.calls);
    TEST_ASSERT_TRUE(pair.client().port->pending());
    TEST_ASSERT_EQUAL_UINT32(0, pair.gateway().link->telemetry().accepted);
    sink.refuse = false;
    bool lost = false;
    pair.drop = [&](MessageType type, size_t, size_t, uint64_t) {
        if (type != MessageType::BEACON || lost || sink.calls < 2) return false;
        lost = true;
        return true;
    };
    pair.runFrames(12);
    TEST_ASSERT_TRUE(lost);
    TEST_ASSERT_GREATER_OR_EQUAL(3, sink.calls);
    TEST_ASSERT_FALSE(pair.client().port->pending());
    TEST_ASSERT_EQUAL(int(PayloadResult::ACCEPTED), int(pair.client().port->result()));
}

void signed_old_beacon_pair_cannot_confirm_a_restarted_client() {
    Sink sink;
    LinkPair pair(1, Sink::deliver, &sink);
    submit(pair.client());
    pair.runFrames(4);
    TEST_ASSERT_EQUAL(1, sink.calls);
    TEST_ASSERT_FALSE(pair.client().port->pending());
    CapturedPacket beacons[3];
    unsigned count = 0;
    for (const auto& packet : pair.history)
        if (packet.bytes[3] == uint8_t(MessageType::BEACON) && count < 3) beacons[count++] = packet;
    TEST_ASSERT_EQUAL(3, count);
    pair.power(0, false);
    pair.restart(1);
    submit(pair.client(), 2);
    pair.runFrames(1);
    const auto first = pair.now;
    for (const auto& packet : beacons) {
        const auto gap = (get32(packet.bytes + 16) - 1) * uint64_t(bf::kAdaptivePeriodUs);
        pair.runUntil(first + gap + bf::airAtSf(packet.length, bf::kControlSf));
        TEST_ASSERT_TRUE(pair.inject(1, packet));
        pair.tick();
    }
    TEST_ASSERT_TRUE(pair.client().port->pending());
    TEST_ASSERT_EQUAL(1, sink.calls);
    TEST_ASSERT_EQUAL(2, pair.clientDataTx);
}

void simultaneous_new_boots_wait_for_omitted_echoes() {
    Sink sink;
    LinkPair pair(10, Sink::deliver, &sink);
    for (size_t i = 0; i < 10; ++i) submit(pair.client(i));
    pair.runFrames(4);
    unsigned pending = 0;
    for (size_t i = 0; i < 10; ++i) pending += pair.client(i).port->pending();
    TEST_ASSERT_GREATER_THAN(0, pending);
    TEST_ASSERT_LESS_THAN(10, pending);
    pair.runFrames(12);
    for (size_t i = 0; i < 10; ++i) TEST_ASSERT_FALSE(pair.client(i).port->pending());
    TEST_ASSERT_GREATER_THAN(10, sink.calls);
}

void first_firmware_order_matches_shared_selection() {
    LinkPair pair(1, Sink::deliver, nullptr, 128, nullptr, ScheduleMode::ADAPTIVE);
    pair.tick();  // Allocates the Gateway's session before it starts the grid.
    auto* state = MulticlientLinkTestAccess::demand(*pair.gateway().link);
    for (uint16_t i = 0; i < 128; ++i) {
        state[i].rate = 0.02f * (i + 1);
        state[i].delivery = uint8_t(255 - i);
        state[i].lastTurn = UINT16_MAX - i % 16;
    }
    demand_schedule::Client input[128];
    std::memcpy(input, state, sizeof(input));
    pair.runFrames(2);
    TEST_ASSERT_FALSE(pair.history.empty());
    const auto& packet = pair.history.front();
    bf::Beacon roster;
    TEST_ASSERT_TRUE(bf::decode(packet.bytes + kHeaderSize, packet.bytes[26], roster));
    uint16_t maxSlots = 0;
    const auto slot = bf::slotUs({0, phy::maxDataSf, kDefaultPayloadCeiling});
    while (maxSlots < bf::kMaxSlots &&
           bf::calendarUs(bf::beaconAir(maxSlots + 1, bf::kMaxSlots, 0), slot * (maxSlots + 1)) <= bf::kAdaptivePeriodUs)
        ++maxSlots;
    uint8_t expected[128];
    demand_schedule::order(input, 128, 1, 1, (128 + maxSlots - 1) / maxSlots, true, expected);
    for (uint8_t i = 0; i < roster.n; ++i)
        TEST_ASSERT_EQUAL_UINT8(expected[i], roster.entries[i].position);
}

void client_airtime_refusal_preserves_sample_and_applies_sampler_hint() {
    Sink sink;
    LinkPair pair(1, Sink::deliver, &sink);
    submit(pair.client());
    constexpr uint64_t nextSample = 75000000;
    pair.client().port->setNextSampleAt(nextSample);
    pair.client().radio.admitFrames = false;
    pair.runFrames(3);
    TEST_ASSERT_EQUAL_UINT(0, pair.clientDataTx);
    TEST_ASSERT_TRUE(pair.client().port->pending());
    TEST_ASSERT_TRUE(pair.client().link->telemetry().airtimeWaiting);
    pair.client().radio.admitFrames = true;
    pair.runFrames(3);
    TEST_ASSERT_EQUAL_UINT(1, pair.clientDataTx);
    TEST_ASSERT_FALSE(pair.client().port->pending());
    const auto& radio = pair.client().radio;
    const auto hint = demand_schedule::hint(radio.lastTxStartedAt, nextSample);
    TEST_ASSERT_GREATER_THAN_UINT(0, hint);
    TEST_ASSERT_EQUAL_UINT8(hint, radio.lastTx.bytes[kHeaderSize + 4]);
}

void gateway_renews_epoch_before_frame_wrap() {
    LinkPair pair(1, nullptr, nullptr);
    pair.tick();
    MulticlientLinkTestAccess::putFrameAtWrap(*pair.gateway().link);
    pair.runFrames(5);
    TEST_ASSERT_GREATER_OR_EQUAL(2, pair.history.size());
    const auto& last = pair.history[0];
    const auto& first = pair.history[1];
    TEST_ASSERT_EQUAL_UINT32(UINT32_MAX, get32(last.bytes + 16));
    TEST_ASSERT_EQUAL_UINT32(1, get32(first.bytes + 16));
    TEST_ASSERT_EQUAL_UINT32(get32(last.bytes + 12) + 1, get32(first.bytes + 12));
    const auto* oldEpoch = last.bytes + kHeaderSize + last.bytes[26];
    const auto* newEpoch = first.bytes + kHeaderSize + first.bytes[26];
    TEST_ASSERT_FALSE(secure::equal(oldEpoch, newEpoch, secure::epochBytes));
}

}

void setUp() { Serial.output.clear(); }
void tearDown() {}

int main() {
    UNITY_BEGIN();
    RUN_TEST(sink_refusal_never_acks_and_lost_ack_is_recovered);
    RUN_TEST(signed_old_beacon_pair_cannot_confirm_a_restarted_client);
    RUN_TEST(simultaneous_new_boots_wait_for_omitted_echoes);
    RUN_TEST(first_firmware_order_matches_shared_selection);
    RUN_TEST(gateway_renews_epoch_before_frame_wrap);
    RUN_TEST(client_airtime_refusal_preserves_sample_and_applies_sampler_hint);
    return UNITY_END();
}
