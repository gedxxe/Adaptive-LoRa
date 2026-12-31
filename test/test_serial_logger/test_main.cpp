// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#include <unity.h>
#include <Arduino.h>
#include <esp_timer.h>
#include <string>
#include <cstring>
#include "common/diagnostics/serial_logger.h"
using namespace adaptive_lora;
namespace {
void finish(SerialLogger& log) {
    for (unsigned n = 0; !log.empty() && n < 512; ++n) log.drain();
    TEST_ASSERT_TRUE(log.empty());
}
void test_queue_bound_and_fifo() {
    SerialLogger log;
    const std::string line(kLogLineBytes - 2, 'x');
    std::string expected;
    while (expected.size() + line.size() + 1 <= kLogQueueBytes) {
        log.text(line.c_str());
        expected += line + "\n";
    }
    TEST_ASSERT_EQUAL_UINT32(0, log.dropped());
    Serial.capacity = kLogWriteChunk;
    log.drain();
    TEST_ASSERT_EQUAL_UINT(1, Serial.calls);
    TEST_ASSERT_EQUAL_UINT(kLogWriteChunk, Serial.output.size());
    // Fill the ring exactly. This final line crosses its end.
    const std::string wrapped(kLogQueueBytes - expected.size() + Serial.output.size() - 1, 'y');
    log.text(wrapped.c_str());
    expected += wrapped + "\n";
    TEST_ASSERT_EQUAL_UINT32(0, log.dropped());
    log.text("overflow");
    TEST_ASSERT_EQUAL_UINT32(1, log.dropped());
    finish(log);
    TEST_ASSERT_EQUAL_STRING(expected.c_str(), Serial.output.c_str());
    log.text("after");
    finish(log);
    TEST_ASSERT_EQUAL_STRING((expected + "after\n").c_str(), Serial.output.c_str());
}
void test_backpressure_retains_queued_line_without_write() {
    SerialLogger log;
    log.text("blocked");
    log.text("still blocked");
    Serial.capacity = 0;
    for (unsigned n = 0; n < 100; ++n) log.drain();
    TEST_ASSERT_EQUAL_UINT(0, Serial.calls); TEST_ASSERT_FALSE(log.empty());
    Serial.capacity = 64;
    log.drain();
    TEST_ASSERT_EQUAL_UINT(1, Serial.calls);
    TEST_ASSERT_TRUE(log.empty());
    TEST_ASSERT_EQUAL_STRING("blocked\nstill blocked\n", Serial.output.c_str());
}
void test_gateway_burst_can_queue_more_than_sixteen_lines() {
    SerialLogger log;
    Serial.capacity = 0;
    std::string expected;
    for (unsigned i = 0; i < 22; ++i) {
        const auto line = "event=TEST_BURST,sequence=" + std::to_string(i) + "," + std::string(200, 'x');
        log.text(line.c_str());
        expected += line + "\n";
    }
    TEST_ASSERT_EQUAL_UINT32(0, log.dropped());
    Serial.capacity = 64;
    finish(log);
    TEST_ASSERT_EQUAL_STRING(expected.c_str(), Serial.output.c_str());
}
void test_short_writes_preserve_bytes_and_128_byte_budget() {
    SerialLogger log; char line[301]; std::memset(line, 'x', 300); line[300] = '\0';
    log.text(line); Serial.capacity = 1024; Serial.writeLimit = 3;
    finish(log);
    TEST_ASSERT_EQUAL_STRING((std::string(line) + "\n").c_str(), Serial.output.c_str());
    TEST_ASSERT_TRUE(Serial.largestWrite <= 128);
    TEST_ASSERT_TRUE(Serial.calls > 1);
}
void test_zero_byte_write_does_not_discard_line() {
    SerialLogger log; log.text("retry drain"); Serial.writeLimit = 0;
    log.drain(); TEST_ASSERT_FALSE(log.empty()); TEST_ASSERT_TRUE(Serial.output.empty());
    Serial.writeLimit = 128; finish(log);
    TEST_ASSERT_EQUAL_STRING("retry drain\n", Serial.output.c_str());
}
void test_oversized_text_counted_without_partial_line() {
    SerialLogger log; char huge[kLogLineBytes + 64]; std::memset(huge, 'x', sizeof(huge) - 1); huge[sizeof(huge) - 1] = '\0';
    log.text(huge); TEST_ASSERT_TRUE(log.empty()); TEST_ASSERT_EQUAL_UINT32(1, log.dropped());
    log.text("valid"); finish(log); TEST_ASSERT_EQUAL_STRING("valid\n", Serial.output.c_str());
}
// ERR-094. The widest adaptive link sample is 528 characters. It must be
// queued whole, so the capture tools see its last field.
void test_widest_link_sample_is_queued_whole() {
    SerialLogger log;
    std::string line = "event=V3_LINK_SAMPLE,";
    line.append(528 - line.size() - 16, 'x');
    line += "params_version=5";
    TEST_ASSERT_EQUAL_UINT(528, line.size());
    log.text(line.c_str()); finish(log);
    TEST_ASSERT_EQUAL_UINT32(0, log.dropped());
    TEST_ASSERT_EQUAL_STRING((line + "\n").c_str(), Serial.output.c_str());
}
// A formatter cut by snprintf fills its buffer. Count it as dropped.
void test_line_that_fills_the_slot_is_dropped_not_cut() {
    SerialLogger log;
    const std::string cut(kLogLineBytes - 1, 'x');
    log.text(cut.c_str());
    TEST_ASSERT_TRUE(log.empty()); TEST_ASSERT_EQUAL_UINT32(1, log.dropped());
    const std::string longest(kLogLineBytes - 2, 'y');
    log.text(longest.c_str()); finish(log);
    TEST_ASSERT_EQUAL_UINT32(1, log.dropped());
    TEST_ASSERT_EQUAL_STRING((longest + "\n").c_str(), Serial.output.c_str());
}
void test_unavailable_metrics_are_na_and_real_formatter_is_used() {
    DeviceConfig c; c.role = DeviceRole::CLIENT; c.nodeId = 2;
    SerialLogger log; log.begin(c); host_clock::set(123456789);
    log.event("FRAME_REJECT", "test"); finish(log);
    TEST_ASSERT_TRUE(Serial.output.find("uptime_us=123456789,role=CLIENT,network_id=1,node_id=2,event=FRAME_REJECT,") == 0);
    TEST_ASSERT_TRUE(Serial.output.find("rssi_dbm=N/A,snr_db=N/A,toa_us=N/A") != std::string::npos);
    TEST_ASSERT_EQUAL_UINT32(0, log.dropped());
}
}
void setUp() { Serial.reset(); host_clock::set(0); }
void tearDown() {}
int main() {
    UNITY_BEGIN();
    RUN_TEST(test_queue_bound_and_fifo);
    RUN_TEST(test_backpressure_retains_queued_line_without_write);
    RUN_TEST(test_gateway_burst_can_queue_more_than_sixteen_lines);
    RUN_TEST(test_short_writes_preserve_bytes_and_128_byte_budget);
    RUN_TEST(test_zero_byte_write_does_not_discard_line);
    RUN_TEST(test_oversized_text_counted_without_partial_line);
    RUN_TEST(test_widest_link_sample_is_queued_whole);
    RUN_TEST(test_line_that_fills_the_slot_is_dropped_not_cut);
    RUN_TEST(test_unavailable_metrics_are_na_and_real_formatter_is_used);
    return UNITY_END();
}
