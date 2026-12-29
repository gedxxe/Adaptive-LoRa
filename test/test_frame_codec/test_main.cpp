// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
// Inner frame codec regressions, ported in iteration 060 from the
// test_frame_codec suite that the tag v0.2.0-alpha.7 kept: a golden wire
// layout, every truncation, and the refusal class of each header and payload
// fault. AGENTS.md requires the error classifications to stay; these cases
// pin them. The golden bytes are written by hand, not by the encoder, so a
// wire or schedule version change must update them on purpose.
#include <Arduino.h>
#include <unity.h>
#include <cstring>
#include <initializer_list>
#include "common/protocol/multiclient_protocol.h"

using namespace adaptive_lora;
using namespace adaptive_lora::multiclient;

namespace {
constexpr uint16_t kNetwork = 0x1234;
uint8_t bytes[160];
size_t length;
Frame decoded;

Frame data(uint8_t extra = 4) {
    Frame f;
    f.type = MessageType::DATA;
    f.networkId = kNetwork;
    f.sourceId = 2;
    f.destinationId = 1;
    f.bootId = 0x78563412;
    f.frameId = 0x0A0B0C0D;
    f.sequence = 0x0C0D;
    f.scheduleVersion = kScheduleVersion;
    f.payloadLength = uint8_t(kPayloadPrefix + extra);
    put32(f.payload, 0x11223344);
    for (uint8_t i = 0; i < extra; ++i) f.payload[kPayloadPrefix + i] = uint8_t(0xA0 + i);
    return f;
}

void encodeOk(const Frame& f) {
    TEST_ASSERT_EQUAL_INT(int(CodecResult::OK), int(encode(f, bytes, sizeof(bytes), length)));
}
void validBytes() { encodeOk(data()); }
void expect(CodecResult result, size_t size, uint16_t local = 1, uint16_t network = kNetwork) {
    TEST_ASSERT_EQUAL_STRING(codecResultName(result), codecResultName(decode(bytes, size, network, local, decoded)));
}
void expect(CodecResult result) { expect(result, length); }
void expectEncode(CodecResult result, const Frame& f) {
    TEST_ASSERT_EQUAL_STRING(codecResultName(result), codecResultName(encode(f, bytes, sizeof(bytes), length)));
    if (result != CodecResult::OK) TEST_ASSERT_EQUAL_UINT(0, length);
}

void test_golden_data_layout() {
    // Wire v7, DATA 0x11, header 28, schedule version 4, little-endian fields.
    const uint8_t golden[] = {0x4C, 0x4D, 0x07, 0x11, 0x00, 0x1C, 0x34, 0x12, 0x02, 0x00, 0x01, 0x00,
                              0x12, 0x34, 0x56, 0x78, 0x0D, 0x0C, 0x0B, 0x0A, 0x0D, 0x0C, 0x00, 0x00,
                              0x04, 0x00, 0x08, 0x00, 0x44, 0x33, 0x22, 0x11, 0xA0, 0xA1, 0xA2, 0xA3};
    validBytes();
    TEST_ASSERT_EQUAL_UINT(sizeof(golden), length);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(golden, bytes, sizeof(golden));
    expect(CodecResult::OK);
    TEST_ASSERT_EQUAL_UINT32(0x78563412, decoded.bootId);
    TEST_ASSERT_EQUAL_UINT32(0x0A0B0C0D, decoded.frameId);
    TEST_ASSERT_EQUAL_UINT16(0x0C0D, decoded.sequence);
    TEST_ASSERT_EQUAL_UINT8(8, decoded.payloadLength);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(golden + kHeaderSize, decoded.payload, 8);
}

void test_payload_minimum_and_maximum() {
    for (uint8_t extra : {uint8_t(0), uint8_t(1), uint8_t(kMaxData)}) {
        encodeOk(data(extra));
        TEST_ASSERT_EQUAL_UINT(kHeaderSize + kPayloadPrefix + extra, length);
        expect(CodecResult::OK);
        TEST_ASSERT_EQUAL_UINT8(kPayloadPrefix + extra, decoded.payloadLength);
    }
    TEST_ASSERT_EQUAL_UINT(kMaxFrameSize, length);
}

void test_encoder_capacity_and_null() {
    const Frame f = data();
    const size_t need = kHeaderSize + f.payloadLength;
    TEST_ASSERT_EQUAL_INT(int(CodecResult::BUFFER), int(encode(f, bytes, need - 1, length)));
    TEST_ASSERT_EQUAL_UINT(0, length);
    TEST_ASSERT_EQUAL_INT(int(CodecResult::BUFFER), int(encode(f, nullptr, sizeof(bytes), length)));
    TEST_ASSERT_EQUAL_UINT(0, length);
    TEST_ASSERT_EQUAL_INT(int(CodecResult::OK), int(encode(f, bytes, need, length)));
    TEST_ASSERT_EQUAL_INT(int(CodecResult::BUFFER), int(decode(nullptr, need, kNetwork, 1, decoded)));
}

void test_all_header_truncations() {
    validBytes();
    for (size_t size = 0; size < kHeaderSize; ++size) expect(CodecResult::LENGTH, size);
}

void test_payload_truncation_and_excess() {
    encodeOk(data(kMaxData));
    for (size_t size = kHeaderSize; size < length; ++size) expect(CodecResult::LENGTH, size);
    expect(CodecResult::LENGTH, length + 1);
    validBytes();
    expect(CodecResult::LENGTH, length - 1);
    expect(CodecResult::LENGTH, length + 1);
}

void test_oversize_payload_rejected() {
    Frame f = data();
    f.payloadLength = kMaxPayloadSize + 1;
    expectEncode(CodecResult::LENGTH, f);
    validBytes();
    bytes[26] = 255;
    expect(CodecResult::LENGTH);  // The header claims 255 payload bytes.
}

void test_magic() {
    for (size_t at : {size_t(0), size_t(1)}) {
        validBytes();
        bytes[at] ^= 1;
        expect(CodecResult::MAGIC);
    }
}

void test_version() {
    for (uint8_t version : {uint8_t(1), uint8_t(6), uint8_t(8), uint8_t(0xFF)}) {
        validBytes();
        bytes[2] = version;
        expect(CodecResult::VERSION);
    }
}

void test_type_and_unknown_types() {
    constexpr uint8_t rejected[] = {0x00, 0x01, 0x03, 0x0F, 0x15, 0x20, 0x7F, 0xFF};
    for (uint8_t type : rejected) {
        validBytes();
        bytes[3] = type;
        expect(CodecResult::TYPE);
        Frame f = data();
        f.type = static_cast<MessageType>(type);
        expectEncode(CodecResult::TYPE, f);
    }
}

void test_header_length() {
    for (uint8_t header : {uint8_t(27), uint8_t(29), uint8_t(0)}) {
        validBytes();
        bytes[5] = header;
        expect(CodecResult::HEADER);
    }
}

void test_reserved_fields_and_schedule_version() {
    validBytes(); bytes[4] = 1; expect(CodecResult::RESERVED);
    validBytes(); bytes[27] = 1; expect(CodecResult::RESERVED);
    validBytes(); bytes[22] = 1; expect(CodecResult::RESERVED);
    Frame record = data();
    record.configVersion = kRecordDeliveryVersion;
    TEST_ASSERT_EQUAL_INT(int(CodecResult::OK), int(encode(record, bytes, sizeof(bytes), length)));
    Frame decoded;
    TEST_ASSERT_EQUAL_INT(int(CodecResult::OK), int(decode(bytes, length, kNetwork, 1, decoded)));
    TEST_ASSERT_EQUAL_UINT16(kRecordDeliveryVersion, decoded.configVersion);
    // A frame of an earlier or later schedule revision is refused (ADR-070, ADR-075).
    for (uint16_t schedule : {uint16_t(kScheduleVersion - 1), uint16_t(kScheduleVersion + 1), uint16_t(0)}) {
        validBytes();
        put16(bytes + 24, schedule);
        expect(CodecResult::RESERVED);
        Frame f = data();
        f.scheduleVersion = schedule;
        expectEncode(CodecResult::RESERVED, f);
    }
}

void test_network_filter() {
    validBytes();
    expect(CodecResult::NETWORK, length, 1, kNetwork + 1);
    put16(bytes + 6, 0);
    expect(CodecResult::NETWORK);
    expect(CodecResult::NETWORK, length, 1, 0);
    Frame f = data();
    f.networkId = 0;
    expectEncode(CodecResult::NETWORK, f);
}

void test_destination_and_source_ranges() {
    validBytes(); put16(bytes + 10, kGroup); expect(CodecResult::DESTINATION);
    validBytes(); put16(bytes + 10, 0); expect(CodecResult::DESTINATION);
    validBytes(); expect(CodecResult::DESTINATION, length, 3);
    validBytes(); put16(bytes + 8, kGroup); expect(CodecResult::SOURCE);
    validBytes(); put16(bytes + 8, 0); expect(CodecResult::SOURCE);
    validBytes(); put16(bytes + 8, 1); expect(CodecResult::DESTINATION);  // Source equals destination.
    // Group types address the group only.
    Frame beacon = data();
    beacon.type = MessageType::BEACON;
    beacon.sourceId = 1;
    beacon.destinationId = 2;
    beacon.sequence = 0;
    writeRoster(beacon, Roster{kAdaptivePeriodUs, 1, {{2, 32}}});
    expectEncode(CodecResult::DESTINATION, beacon);
    beacon.destinationId = kGroup;
    encodeOk(beacon);
    expect(CodecResult::OK, length, 2);
    put16(bytes + 10, 2);
    expect(CodecResult::DESTINATION, length, 2);
}

void test_session_fields() {
    validBytes(); put32(bytes + 12, 0); expect(CodecResult::SESSION);
    Frame f = data();
    f.frameId = 0;
    f.sequence = 0;
    expectEncode(CodecResult::SESSION, f);
}

void test_data_and_request_payload_rules() {
    Frame f = data();
    f.sequence ^= 1;  // The sequence repeats the low half of the frame number.
    expectEncode(CodecResult::PAYLOAD, f);
    f = data();
    put32(f.payload, 0);  // The Gateway session prefix is never zero.
    expectEncode(CodecResult::PAYLOAD, f);
    f = data();
    f.payloadLength = kPayloadPrefix - 1;
    expectEncode(CodecResult::PAYLOAD, f);

    Frame request = data();
    request.type = MessageType::PAYLOAD_REQUEST;
    request.payloadLength = kRequestSize;
    put32(request.payload, 0x11223344);
    request.payload[4] = 32;
    put32(request.payload + 5, request.frameId - 1);
    encodeOk(request);
    Frame bad = request;
    bad.payloadLength = kRequestSize + 1;
    expectEncode(CodecResult::PAYLOAD, bad);
    bad = request;
    bad.payload[4] = kMaxData + 1;
    expectEncode(CodecResult::PAYLOAD, bad);
    bad = request;
    put32(bad.payload + 5, request.frameId);  // The confirmed frame precedes this one.
    expectEncode(CodecResult::PAYLOAD, bad);
}

Frame feedback(uint8_t count, uint8_t acked, uint8_t retry, uint16_t attempt) {
    Frame f = data();
    f.type = MessageType::ACK_BITMAP;
    f.sourceId = 1;
    f.destinationId = kGroup;
    f.sequence = attempt;
    f.payloadLength = feedbackBytes(count);
    f.payload[0] = count;
    f.payload[1] = acked;
    f.payload[2] = retry;
    for (uint8_t i = 0; i < count; ++i) put32(f.payload + 3 + 4 * i, (acked & slotBit(i)) ? 0x100u + i : 0u);
    return f;
}

void test_feedback_bitmap_rules() {
    encodeOk(feedback(3, 0b001, 0b010, 0));
    encodeOk(feedback(8, 0xFF, 0, kAttempts - 1));
    expectEncode(CodecResult::PAYLOAD, feedback(3, 0b001, 0b010, kAttempts));        // Attempt out of range.
    expectEncode(CodecResult::PAYLOAD, feedback(3, 0b001, 0b010, kAttempts - 1));    // No retry after the last.
    expectEncode(CodecResult::PAYLOAD, feedback(3, 0b011, 0b010, 0));                // Acked and retried.
    expectEncode(CodecResult::PAYLOAD, feedback(3, 0b1001, 0, 0));                   // Bit beyond the count.
    expectEncode(CodecResult::PAYLOAD, feedback(0, 0, 0, 0));
    expectEncode(CodecResult::PAYLOAD, feedback(kMaxClients + 1, 0, 0, 0));
    Frame f = feedback(3, 0b001, 0, 0);
    put32(f.payload + 3, 0);  // An acknowledged position echoes its boot.
    expectEncode(CodecResult::PAYLOAD, f);
    f = feedback(3, 0b001, 0, 0);
    put32(f.payload + 7, 5);  // An unacknowledged position echoes nothing.
    expectEncode(CodecResult::PAYLOAD, f);
}

void test_control_frames_carry_no_sequence() {
    Frame beacon = data();
    beacon.type = MessageType::BEACON;
    beacon.sourceId = 1;
    beacon.destinationId = kGroup;
    beacon.sequence = 0;
    writeRoster(beacon, Roster{kAdaptivePeriodUs, 1, {{2, 32}}});
    encodeOk(beacon);
    beacon.sequence = 1;
    expectEncode(CodecResult::PAYLOAD, beacon);
    Frame grant = beacon;
    grant.type = MessageType::SLOT_GRANT;
    grant.sequence = 0;
    Plan plan;
    plan.count = 1;
    plan.slots[0] = {0x55, 32, 9};
    writePlan(grant, plan);
    encodeOk(grant);
    grant.sequence = 1;
    expectEncode(CodecResult::PAYLOAD, grant);
}

void test_failed_decode_does_not_mutate_output() {
    validBytes();
    decoded = Frame{};
    decoded.bootId = 42;
    decoded.payloadLength = 3;
    for (size_t at : {size_t(2), size_t(3), size_t(4), size_t(5), size_t(24)}) {
        validBytes();
        bytes[at] ^= 0x40;
        TEST_ASSERT_NOT_EQUAL(int(CodecResult::OK), int(decode(bytes, length, kNetwork, 1, decoded)));
        TEST_ASSERT_EQUAL_UINT32(42, decoded.bootId);
        TEST_ASSERT_EQUAL_UINT8(3, decoded.payloadLength);
    }
}
}  // namespace

void setUp() {}
void tearDown() {}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_golden_data_layout);
    RUN_TEST(test_payload_minimum_and_maximum);
    RUN_TEST(test_encoder_capacity_and_null);
    RUN_TEST(test_all_header_truncations);
    RUN_TEST(test_payload_truncation_and_excess);
    RUN_TEST(test_oversize_payload_rejected);
    RUN_TEST(test_magic);
    RUN_TEST(test_version);
    RUN_TEST(test_type_and_unknown_types);
    RUN_TEST(test_header_length);
    RUN_TEST(test_reserved_fields_and_schedule_version);
    RUN_TEST(test_network_filter);
    RUN_TEST(test_destination_and_source_ranges);
    RUN_TEST(test_session_fields);
    RUN_TEST(test_data_and_request_payload_rules);
    RUN_TEST(test_feedback_bitmap_rules);
    RUN_TEST(test_control_frames_carry_no_sequence);
    RUN_TEST(test_failed_decode_does_not_mutate_output);
    return UNITY_END();
}
