// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <Arduino.h>
#include <unity.h>
#include "app/application_record_output.h"
#include "app/record_filter.h"
#include "../support/fault_storage.h"
#include "../support/link_pair.h"

using namespace adaptive_lora;
using namespace adaptive_lora::test;
using namespace adaptive_lora::multiclient;

namespace {
struct Capture {
    std::string records;
    unsigned frames = 0;
    bool full = false;

    static bool enqueue(void* context, const char* frame, size_t length) {
        auto& capture = *static_cast<Capture*>(context);
        if (capture.full) return false;
        capture.records.append(frame, length);
        ++capture.frames;
        return true;
    }
};

void full_output_refuses_whole_record_then_allows_the_same_identity() {
    Capture capture;
    ApplicationRecordOutput output(Capture::enqueue, &capture);
    RecordSink sink(1, ApplicationRecordOutput::deliver, &output);
    const uint8_t body[] = {1, 0, 0, 0, 0, 0, 0x0a, 0xff};
    const PayloadDelivery delivery{2, 3, 4, 5, 6, body, sizeof(body)};
    capture.full = true;
    TEST_ASSERT_TRUE(RecordSink::deliver(&sink, delivery) == SinkResult::REFUSED);
    TEST_ASSERT_TRUE(capture.records.empty());
    capture.full = false;
    TEST_ASSERT_TRUE(RecordSink::deliver(&sink, delivery) == SinkResult::ACCEPTED);
    TEST_ASSERT_TRUE(RecordSink::deliver(&sink, delivery) == SinkResult::DUPLICATE);
    TEST_ASSERT_TRUE(capture.records == "ALORA1,2,1,0,4,3,2,0aff\n");
}

void link_produces_application_stream_across_loss_and_resets() {
    Capture capture;
    ApplicationRecordOutput output(Capture::enqueue, &capture);
    RecordSink sink(1, ApplicationRecordOutput::deliver, &output);
    LinkPair link(2, RecordSink::deliver, &sink);
    std::string gatewayLog;
    link.serialCapture = [&](size_t node, const std::string& bytes) {
        if (!node) gatewayLog += bytes;
    };
    MemoryRecordStore store;
    QueueSettings durable;
    durable.policy = QueuePolicy::STORE_AND_FORWARD;
    durable.attemptLimit = 0;
    durable.recordHeader = true;
    PayloadQueue first, second;
    TEST_ASSERT_TRUE(first.begin(durable, kDefaultPayloadCeiling, 100, &store));
    QueueSettings ordered;
    ordered.policy = QueuePolicy::ORDERED;
    ordered.attemptLimit = 1;
    ordered.recordHeader = true;
    TEST_ASSERT_TRUE(second.begin(ordered, kDefaultPayloadCeiling, 200));
    link.client().queue = &first;
    link.client(1).queue = &second;

    bool dropAck = true;
    bool dropData = false;
    unsigned acksLost = 0, dataLost = 0;
    link.drop = [&](MessageType type, size_t from, size_t to, uint64_t) {
        if (dropAck && to == 1 && type == MessageType::BEACON && link.ackBeacon()) {
            ++acksLost;
            return true;
        }
        if (dropData && from == 2 && type == MessageType::DATA) {
            ++dataLost;
            return true;
        }
        return false;
    };
    const uint8_t firstSample[] = {0x00, 0x0a, 0xff};
    const uint8_t nextSample[] = {0x2c, 0x0d};
    TEST_ASSERT_TRUE(first.submit(firstSample, sizeof(firstSample)) == SubmitResult::QUEUED);
    for (unsigned frame = 0; frame < 8 && !capture.frames; ++frame) link.runFrames(1);
    link.runFrames(1);
    TEST_ASSERT_EQUAL_UINT(1, capture.frames);
    TEST_ASSERT_GREATER_THAN(0, acksLost);
    TEST_ASSERT_EQUAL_UINT(1, store.records.size());

    link.restart(0);
    sink.filter().clear();
    link.restart(1);
    first = PayloadQueue{};  // A reset starts with a new queue.
    TEST_ASSERT_TRUE(first.begin(durable, kDefaultPayloadCeiling, 101, &store));
    TEST_ASSERT_EQUAL_UINT(1, first.counters().restored);
    dropAck = false;
    TEST_ASSERT_TRUE(first.submit(nextSample, sizeof(nextSample)) == SubmitResult::QUEUED);
    link.runFrames(8);
    TEST_ASSERT_EQUAL_UINT(3, capture.frames);
    TEST_ASSERT_TRUE(store.records.empty());

    TEST_ASSERT_TRUE(second.submit(nullptr, 0) == SubmitResult::QUEUED);
    link.runFrames(4);
    TEST_ASSERT_EQUAL_UINT(4, capture.frames);
    dropData = true;
    TEST_ASSERT_TRUE(second.submit(firstSample, sizeof(firstSample)) == SubmitResult::QUEUED);
    link.runFrames(3);
    TEST_ASSERT_EQUAL_UINT(1, second.counters().expired);
    TEST_ASSERT_GREATER_THAN(0, dataLost);
    dropData = false;
    TEST_ASSERT_TRUE(second.submit(nextSample, sizeof(nextSample)) == SubmitResult::QUEUED);
    link.runFrames(4);
    TEST_ASSERT_EQUAL_UINT(5, capture.frames);
    TEST_ASSERT_NOT_NULL(std::strstr(gatewayLog.c_str(), "event=V11_DATA_RX"));
    TEST_ASSERT_NULL(std::strstr(gatewayLog.c_str(), "ALORA1,"));
    TEST_ASSERT_NULL(std::strstr(gatewayLog.c_str(), "000aff"));
    TEST_ASSERT_NULL(std::strstr(gatewayLog.c_str(), "2c0d"));
    std::printf("HOST_SM app_frames=%u ack_packets_dropped=%u data_packets_dropped=%u gateway_resets=%u "
                "client_resets=%u expired_records=%lu\n", capture.frames, acksLost, dataLost,
                link.gateway().boots, link.client().boots, static_cast<unsigned long>(second.counters().expired));

    if (const char* path = std::getenv("ADAPTIVE_LORA_APP_FIXTURE")) {
        std::ofstream file(path, std::ios::binary);
        file << capture.records;
        file.close();
        TEST_ASSERT_TRUE(file.good());
    }
}
}  // namespace

void setUp() { Serial.reset(); }
void tearDown() {}
int main() {
    UNITY_BEGIN();
    RUN_TEST(full_output_refuses_whole_record_then_allows_the_same_identity);
    RUN_TEST(link_produces_application_stream_across_loss_and_resets);
    return UNITY_END();
}
