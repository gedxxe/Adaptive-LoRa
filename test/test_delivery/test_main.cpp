// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
// Delivery semantics, the bounded Client queue, record framing and the
// Gateway's duplicate filter. Production classes run over the host clock,
// the PayloadPort seam and the LinkPair channel model.
#include <Arduino.h>
#include <algorithm>
#include <iterator>
#include <unity.h>
#include <cstring>
#include <chrono>
#include <cstdio>
#include <deque>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <random>
#include <set>
#include <string>
#include <vector>
#include "app/health_report.h"
#include "app/record_filter.h"
#include "../support/fault_storage.h"
#include "../support/link_pair.h"

using namespace adaptive_lora;
using namespace adaptive_lora::multiclient;
using namespace adaptive_lora::test;

namespace {
auto candidate(PayloadPort& port) {
    const auto record = PayloadPortTestAccess::candidate(port);
    TEST_ASSERT_TRUE(bool(record));
    return record;
}

uint32_t start(PayloadPort& port) {
    const auto token = candidate(port).token;
    PayloadPortTestAccess::start(port, token);
    return token;
}

void attempt(PayloadPort& port, PayloadResult result) {
    const auto token = start(port);
    PayloadPortTestAccess::end(port, token, result);
}

uint8_t portFirst(PayloadPort& port, uint8_t offset = 0) { return candidate(port).bytes[offset]; }

QueueSettings settings(QueuePolicy policy, uint8_t capacity = 3, OverflowRule overflow = OverflowRule::REJECT_NEW,
                       uint8_t attempts = 8, bool header = false) {
    QueueSettings s;
    s.policy = policy;
    s.capacity = capacity;
    s.overflow = overflow;
    s.attemptLimit = attempts;
    s.recordHeader = header;
    return s;
}

SubmitResult submitByte(PayloadQueue& q, uint8_t value, uint8_t length = 4) {
    uint8_t bytes[16];
    std::memset(bytes, value, sizeof(bytes));
    return q.submit(bytes, length);
}

// Every sample leaves through exactly one counter.
void assertAccounting(const PayloadQueue& q) {
    const auto& c = q.counters();
    TEST_ASSERT_EQUAL_UINT32(c.submitted + c.restored,
        c.delivered + c.superseded + c.evicted + c.expired + c.notAdmitted + q.depth());
}

// The Gateway application for link tests.
struct App {
    SinkResult answer = SinkResult::ACCEPTED;
    uint64_t sinkDelayUs = 0;
    std::vector<std::vector<uint8_t>> payloads;
    std::vector<PayloadDelivery> meta;
    static SinkResult sink(void* context, const PayloadDelivery& d) {
        auto& app = *static_cast<App*>(context);
        app.payloads.emplace_back(d.bytes, d.bytes + d.size);
        app.meta.push_back(d);
        host_clock::advance(app.sinkDelayUs);
        return app.answer;
    }
    static bool legacy(void* context, const PayloadDelivery& d) {
        auto& app = *static_cast<App*>(context);
        app.payloads.emplace_back(d.bytes, d.bytes + d.size);
        return true;
    }
};

void submitSample(PairNode& node, uint8_t value) {
    const uint8_t sample[8]{value, 1, 2, 3, 4, 5, 6, 7};
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(node.port->submit(sample, sizeof(sample))));
}

// ---------------------------------------------------------------- stages

void ack_means_application_acceptance_not_durability() {
    App app;
    LinkPair net(1, App::sink, &app);
    submitSample(net.client(), 0x11);
    net.runFrames(4);
    TEST_ASSERT_EQUAL_INT(int(PayloadResult::ACCEPTED), int(net.client().port->result()));
    TEST_ASSERT_EQUAL_UINT(1, app.payloads.size());
    const auto t = net.gateway().link->telemetry();
    TEST_ASSERT_EQUAL_UINT32(1, t.accepted);
    TEST_ASSERT_EQUAL_UINT32(0, t.persisted);
    TEST_ASSERT_TRUE(t.rxPackets >= t.authenticated && t.authenticated == 1);
    char line[kLogLineBytes];
    TEST_ASSERT_TRUE(formatDelivery(line, sizeof(line), t, true));
    TEST_ASSERT_NOT_NULL(std::strstr(line, "ack_meaning=gateway_application"));
    TEST_ASSERT_NOT_NULL(std::strstr(line, "app_accepted=1,app_persisted=0"));
}

// Each transmission carries the end of its launch window. The radio refuses a start after it.
void no_packet_may_start_60_ms_after_its_time() {
    LinkPair net(1, nullptr, nullptr);
    net.tickUs = 1000;
    unsigned sent[2]{};
    submitSample(net.client(), 1);
    for (size_t seen = 0; net.now < 300000000;) {
        const auto at = net.now;
        net.tick();
        if (net.history.size() == seen) continue;
        seen = net.history.size();
        const bool data = net.history.back().bytes[3] == uint8_t(MessageType::DATA);
        const auto end = (data ? net.client() : net.gateway()).radio.lastTxDeadline;
        TEST_ASSERT_TRUE(end > at && end <= at + 60000);
        ++sent[data];
    }
    TEST_ASSERT_TRUE(sent[0] && sent[1]);
}

// No Beacon can tell any more what became of a DATA when the time reference is lost. The sample may go out again.
void a_lost_time_reference_frees_the_sample_on_its_way() {
    App app;
    LinkPair net(1, App::sink, &app);
    net.tickUs = 4000;
    net.runFrames(6);
    submitSample(net.client(), 1);
    while (!net.clientDataTx && net.now < 300000000) net.tick();
    TEST_ASSERT_EQUAL_UINT(1, net.clientDataTx);
    net.drop = [](MessageType type, size_t, size_t, uint64_t) { return type == MessageType::BEACON; };
    auto& port = *net.client().port;
    const auto waits = [&] { return bool(PayloadPortTestAccess::candidate(port)); };
    TEST_ASSERT_FALSE(waits());
    while (!waits() && net.now < 15000000000) net.tick();
    TEST_ASSERT_TRUE(waits());
    TEST_ASSERT_EQUAL_INT(int(PayloadResult::UNKNOWN), int(port.result()));
    TEST_ASSERT_EQUAL_UINT8(1, portFirst(port));
    // The attempt is over. The Beacons after the loss report only on the DATA after it.
    net.drop = nullptr;
    std::string log;
    net.serialCapture = [&](size_t node, const std::string& bytes) { if (node) log += bytes; };
    net.clientDataTx = 0;
    for (const auto end = net.now + 600000000; port.result() != PayloadResult::ACCEPTED && net.now < end;) net.tick();
    TEST_ASSERT_EQUAL_INT(int(PayloadResult::ACCEPTED), int(port.result()));
    unsigned reports = 0;
    for (size_t at = 0; (at = log.find("event=V11_ACK,", at)) != std::string::npos; ++at) ++reports;
    TEST_ASSERT_EQUAL_UINT(net.clientDataTx, reports);
}

void durable_stage_is_reported_only_by_the_sink() {
    App app;
    app.answer = SinkResult::PERSISTED;
    LinkPair net(1, App::sink, &app);
    submitSample(net.client(), 0x12);
    net.runFrames(4);
    TEST_ASSERT_EQUAL_INT(int(PayloadResult::ACCEPTED), int(net.client().port->result()));
    TEST_ASSERT_EQUAL_UINT32(1, net.gateway().link->telemetry().persisted);
    TEST_ASSERT_EQUAL_UINT32(1, net.gateway().link->telemetry().accepted);
}

void refusing_sink_never_produces_an_ack() {
    App app;
    app.answer = SinkResult::REFUSED;
    LinkPair net(1, App::sink, &app);
    submitSample(net.client(), 0x13);
    net.runUntil(46000000);
    TEST_ASSERT_EQUAL_UINT(1, app.payloads.size());  // Offered once per wire identity.
    TEST_ASSERT_EQUAL_INT(int(PayloadResult::MISSING), int(net.client().port->result()));
    TEST_ASSERT_EQUAL_UINT32(1, net.gateway().link->telemetry().refused);
    TEST_ASSERT_EQUAL_UINT32(0, net.gateway().link->telemetry().accepted);
}

void unknown_sink_results_never_acknowledge_data() {
    for (const auto result : {SinkResult(5), SinkResult(UINT8_MAX)}) {
        App app;
        app.answer = result;
        LinkPair net(1, App::sink, &app);
        submitSample(net.client(), 0x17);
        net.runUntil(46000000);
        TEST_ASSERT_EQUAL_UINT(1, app.payloads.size());
        TEST_ASSERT_EQUAL_INT(int(PayloadResult::MISSING), int(net.client().port->result()));
        TEST_ASSERT_EQUAL_UINT32(0, net.gateway().link->telemetry().accepted);
        TEST_ASSERT_EQUAL_UINT32(1, net.gateway().link->telemetry().refused);
    }
}

void duplicate_sink_result_acknowledges_data() {
    App app;
    app.answer = SinkResult::DUPLICATE;
    LinkPair net(1, App::sink, &app);
    submitSample(net.client(), 0x18);
    net.runFrames(4);
    TEST_ASSERT_EQUAL_INT(int(PayloadResult::ACCEPTED), int(net.client().port->result()));
    TEST_ASSERT_EQUAL_UINT32(1, net.gateway().link->telemetry().recordDuplicates);
    TEST_ASSERT_EQUAL_UINT32(0, net.gateway().link->telemetry().persisted);
}

void boolean_receiver_keeps_its_meaning() {
    App app;
    LinkPair net(1, nullptr, &app, 0, App::legacy);
    submitSample(net.client(), 0x14);
    net.runFrames(4);
    TEST_ASSERT_EQUAL_INT(int(PayloadResult::ACCEPTED), int(net.client().port->result()));
    TEST_ASSERT_EQUAL_UINT(1, app.payloads.size());
    PayloadPort refusing;  // No receiver at all refuses.
    const uint8_t byte = 1;
    TEST_ASSERT_EQUAL_INT(int(SinkResult::REFUSED),
        int(PayloadPortTestAccess::deliver(refusing, {2, 1, 1, 1, 1, &byte, 1})));
}

void sink_duration_is_measured() {
    App app;
    app.sinkDelayUs = 7000;
    LinkPair net(1, App::sink, &app);
    submitSample(net.client(), 0x15);
    net.runFrames(4);
    TEST_ASSERT_TRUE(net.gateway().link->telemetry().worstSinkUs >= 7000);
}

void replayed_packet_counts_as_radio_but_not_authenticated() {
    App app;
    LinkPair net(1, App::sink, &app);
    submitSample(net.client(), 0x16);
    net.runFrames(4);
    const auto before = net.gateway().link->telemetry();
    CapturedPacket data;
    for (const auto& p : net.history)
        if (MessageType(p.bytes[3]) == MessageType::DATA) data = p;
    TEST_ASSERT_TRUE(data.length);
    bool injected = false;
    for (unsigned i = 0; i < 4000 && !injected; ++i) {
        net.tick();
        injected = net.inject(0, data);
    }
    TEST_ASSERT_TRUE(injected);
    net.tick();
    const auto after = net.gateway().link->telemetry();
    TEST_ASSERT_EQUAL_UINT32(before.rxPackets + 1, after.rxPackets);
    TEST_ASSERT_EQUAL_UINT32(before.authenticated, after.authenticated);
    TEST_ASSERT_EQUAL_UINT(1, app.payloads.size());
}

// ---------------------------------------------------------------- queue

void ordered_queue_sends_newest_then_oldest_and_refuses_when_full() {
    PayloadQueue q;
    PayloadPort port;
    TEST_ASSERT_TRUE(q.begin(settings(QueuePolicy::ORDERED, 3), 32, 7));
    for (uint8_t i = 1; i <= 3; ++i) TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(submitByte(q, i)));
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUE_FULL), int(submitByte(q, 4)));
    TEST_ASSERT_EQUAL_UINT32(1, q.counters().rejectedFull);
    q.serviceSpan(port, 0, false);
    uint32_t tokens[3]{};
    for (const uint8_t i : {3, 1, 2}) {
        TEST_ASSERT_TRUE(port.pending());
        TEST_ASSERT_EQUAL_UINT8(i, portFirst(port));
        tokens[i - 1] = start(port);
    }
    for (const auto token : tokens) PayloadPortTestAccess::end(port, token, PayloadResult::ACCEPTED);
    TEST_ASSERT_EQUAL_UINT8(0, q.depth());
    TEST_ASSERT_EQUAL_UINT32(3, q.counters().delivered);
    TEST_ASSERT_EQUAL_UINT8(3, q.counters().highWater);
    assertAccounting(q);
}

void drop_oldest_evicts_a_sample_the_link_does_not_own() {
    PayloadQueue q;
    PayloadPort port;
    TEST_ASSERT_TRUE(q.begin(settings(QueuePolicy::ORDERED, 3, OverflowRule::DROP_OLDEST), 32, 7));
    submitByte(q, 1);
    q.serviceSpan(port, 0, false);
    const auto first = start(port);  // Sample 1 is on air.
    submitByte(q, 2);
    submitByte(q, 3);
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(submitByte(q, 4)));
    TEST_ASSERT_EQUAL_UINT32(1, q.counters().evicted);
    for (const uint8_t value : {4, 3}) {
        TEST_ASSERT_EQUAL_UINT8(value, portFirst(port));
        attempt(port, PayloadResult::ACCEPTED);
    }
    TEST_ASSERT_TRUE(q.inFlight());
    PayloadPortTestAccess::end(port, first, PayloadResult::ACCEPTED);
    TEST_ASSERT_EQUAL_UINT32(3, q.counters().delivered);
    assertAccounting(q);
}

void latest_value_replaces_the_waiting_sample() {
    PayloadQueue q;
    PayloadPort port;
    TEST_ASSERT_TRUE(q.begin(settings(QueuePolicy::LATEST_VALUE, 2), 32, 7));
    q.serviceSpan(port, 0, false);
    submitByte(q, 1);
    const auto first = start(port);
    submitByte(q, 2);
    submitByte(q, 3);
    TEST_ASSERT_EQUAL_UINT8(2, q.depth());
    TEST_ASSERT_EQUAL_UINT32(1, q.counters().superseded);
    PayloadPortTestAccess::end(port, first, PayloadResult::MISSING);
    TEST_ASSERT_EQUAL_UINT8(3, portFirst(port));
    TEST_ASSERT_EQUAL_UINT32(2, q.counters().superseded);
    const auto newest = candidate(port).token;
    attempt(port, PayloadResult::UNKNOWN);
    TEST_ASSERT_EQUAL_UINT8(3, portFirst(port));
    TEST_ASSERT_EQUAL_UINT32(newest, candidate(port).token);
    TEST_ASSERT_EQUAL_UINT32(2, q.counters().retried);
    assertAccounting(q);
}

// A selected value can be replaced before TX. A full one-record queue also
// replaces an in-flight value, whose late ACK must never settle the new one.
void latest_value_refreshes_the_uncommitted_sample() {
    PayloadQueue q;
    PayloadPort port;
    TEST_ASSERT_TRUE(q.begin(settings(QueuePolicy::LATEST_VALUE, 1), 32, 7));
    q.serviceSpan(port, 0, false);
    submitByte(q, 1);
    const auto first = candidate(port).token;
    submitByte(q, 2);
    TEST_ASSERT_EQUAL_UINT8(2, portFirst(port));
    TEST_ASSERT_EQUAL_UINT8(1, q.depth());
    TEST_ASSERT_EQUAL_UINT8(0, q.headAttempts());
    TEST_ASSERT_EQUAL_UINT32(1, q.counters().superseded);
    const auto second = start(port);
    TEST_ASSERT_NOT_EQUAL(first, second);
    TEST_ASSERT_EQUAL_UINT8(1, q.headAttempts());
    submitByte(q, 3);
    TEST_ASSERT_FALSE(q.inFlight());
    TEST_ASSERT_EQUAL_UINT8(1, q.depth());
    TEST_ASSERT_EQUAL_UINT8(3, portFirst(port));
    const auto third = start(port);
    PayloadPortTestAccess::end(port, second, PayloadResult::ACCEPTED);
    TEST_ASSERT_TRUE(q.inFlight());
    TEST_ASSERT_EQUAL_UINT32(0, q.counters().delivered);
    TEST_ASSERT_EQUAL_UINT32(2, q.counters().superseded);
    PayloadPortTestAccess::end(port, third, PayloadResult::ACCEPTED);
    TEST_ASSERT_EQUAL_UINT32(1, q.counters().delivered);
    assertAccounting(q);
}

// The attached queue is the only producer for this port. A rejected direct
// submission cannot change or supersede the in-flight queue record.
void attached_queue_refuses_a_second_producer() {
    PayloadQueue q;
    PayloadPort port;
    TEST_ASSERT_TRUE(q.begin(settings(QueuePolicy::LATEST_VALUE, 1), 32, 7));
    q.serviceSpan(port, 0, false);
    submitByte(q, 1);
    const auto first = start(port);
    const uint8_t probe = 5;
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::BUSY), int(port.submit(&probe, 1)));
    TEST_ASSERT_TRUE(q.inFlight());
    TEST_ASSERT_FALSE(bool(PayloadPortTestAccess::candidate(port)));
    TEST_ASSERT_EQUAL_UINT32(0, q.counters().superseded);
    PayloadPortTestAccess::end(port, first, PayloadResult::ACCEPTED);
    TEST_ASSERT_EQUAL_UINT32(1, q.counters().delivered);
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::BUSY), int(port.submit(&probe, 1)));
    assertAccounting(q);
}

// A turn that ends without DATA, here a DATA deadline missed after
// a loop stall, leaves the sample replaceable: the next slot carries the
// newest value, not the one held since before the stall (ERR-109).
void latest_value_refreshes_after_a_turn_without_data() {
    App app;
    LinkPair net(1, App::sink, &app);
    PayloadQueue queue;
    TEST_ASSERT_TRUE(queue.begin(settings(QueuePolicy::LATEST_VALUE, 1), kDefaultPayloadCeiling, 9));
    net.client().queue = &queue;
    const uint8_t first[8]{0x21};
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(queue.submit(first, sizeof(first), net.now)));
    net.runFrames(4);
    TEST_ASSERT_EQUAL_UINT(1, app.payloads.size());
    const uint8_t held[8]{0x22};
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(queue.submit(held, sizeof(held), net.now)));
    net.tick();
    TEST_ASSERT_TRUE(net.client().port->pending());
    // The Client stalls for 1 s right after the next Beacon reaches it.
    bool stalled = false;
    net.drop = [&](MessageType type, size_t, size_t to, uint64_t end) {
        if (!stalled && to == 1 && type == MessageType::BEACON) {
            stalled = true;
            net.client().pausedUntil = end + 1000000;
        }
        return false;
    };
    while (!stalled) net.tick();
    net.runUntil(net.client().pausedUntil + 200000);
    TEST_ASSERT_EQUAL_INT(int(ClientScheduleIssue::NO_DATA_TX), int(net.client().link->telemetry().clientIssue));
    TEST_ASSERT_EQUAL_UINT(1, app.payloads.size());
    TEST_ASSERT_FALSE(queue.inFlight());
    const uint8_t newest[8]{0x23};
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(queue.submit(newest, sizeof(newest), net.now)));
    net.runFrames(4);
    TEST_ASSERT_EQUAL_UINT(2, app.payloads.size());
    TEST_ASSERT_EQUAL_UINT8(0x23, app.payloads[1][0]);
    assertAccounting(queue);
}

void record_number_counts_given_up_and_replaced_samples() {
    for (const auto policy : {QueuePolicy::ORDERED, QueuePolicy::LATEST_VALUE}) {
        PayloadQueue queue;
        PayloadPort port;
        QueueSettings options;
        options.policy = policy;
        options.capacity = 1;
        TEST_ASSERT_TRUE(queue.begin(options, 32, 17));
        TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(submitByte(queue, 1)));
        const auto second = policy == QueuePolicy::ORDERED ? SubmitResult::QUEUE_FULL : SubmitResult::QUEUED;
        TEST_ASSERT_EQUAL_INT(int(second), int(submitByte(queue, 2)));
        if (second != SubmitResult::QUEUED) queue.skipSample();
        uint8_t tooLarge[32]{};
        TEST_ASSERT_EQUAL_INT(int(SubmitResult::TOO_LARGE), int(queue.submit(tooLarge, sizeof(tooLarge))));
        queue.skipSample();
        queue.serviceSpan(port, 0, true);
        TEST_ASSERT_EQUAL_UINT16(policy == QueuePolicy::ORDERED ? 0 : 1,
                                 get16(candidate(port).bytes + 4));
        attempt(port, PayloadResult::ACCEPTED);
        queue.serviceSpan(port, 0, true);
        TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(submitByte(queue, 4)));
        queue.serviceSpan(port, 0, true);
        TEST_ASSERT_EQUAL_UINT32(17, get32(candidate(port).bytes));
        TEST_ASSERT_EQUAL_UINT16(3, get16(candidate(port).bytes + 4));
        assertAccounting(queue);
    }
}

void refused_retries_use_no_record_number() {
    MemoryRecordStore store;
    PayloadQueue queue;
    PayloadPort port;
    TEST_ASSERT_TRUE(queue.begin(settings(QueuePolicy::STORE_AND_FORWARD, 2, OverflowRule::REJECT_NEW, 0, true),
                                 32, 17, &store));
    submitByte(queue, 1);
    store.failNextAppend = true;
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::STORE_FAILED), int(submitByte(queue, 2)));
    submitByte(queue, 2);
    // More refusals than there are numbers.
    for (uint32_t i = 0; i < 70000; ++i)
        TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUE_FULL), int(submitByte(queue, 3)));
    queue.serviceSpan(port, 0, true);
    const auto newest = start(port);
    attempt(port, PayloadResult::ACCEPTED);  // ACK the oldest while the newest waits.
    PayloadPortTestAccess::end(port, newest, PayloadResult::UNKNOWN);
    queue.serviceSpan(port, 0, true);
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(submitByte(queue, 3)));
    TEST_ASSERT_EQUAL_UINT16(1, store.records[0].sequence);
    TEST_ASSERT_EQUAL_UINT16(2, store.records[1].sequence);
}

void queued_record_number_is_never_used_twice() {
    MemoryRecordStore store;
    PayloadQueue queue;
    const auto config = settings(QueuePolicy::STORE_AND_FORWARD, 5, OverflowRule::REJECT_NEW, 0, true);
    TEST_ASSERT_TRUE(queue.begin(config, 32, 17, &store));
    submitByte(queue, 1);
    submitByte(queue, 2);
    // Two gaps at the limit and a shorter one lead back to number 0, which waits.
    for (unsigned i = 0; i < 40000; ++i) queue.skipSample();
    submitByte(queue, 3);
    TEST_ASSERT_EQUAL_UINT16(2 + RecordNumbers::kMaxSkipped, store.records[2].sequence);
    for (unsigned i = 0; i < 40000; ++i) queue.skipSample();
    submitByte(queue, 4);
    const auto last = store.records[3].sequence;
    for (unsigned i = last + 1u; i < 65536; ++i) queue.skipSample();
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(submitByte(queue, 5)));
    TEST_ASSERT_EQUAL_UINT16(2, store.records[4].sequence);
    PayloadQueue rebooted;
    TEST_ASSERT_TRUE(rebooted.begin(config, 32, 18, &store));
    TEST_ASSERT_EQUAL_UINT8(5, rebooted.depth());
}

// A full queue refuses the newest sample. The place in RAM lets it use the next slot, and the store does not change.
void a_held_sample_takes_turns_with_the_queue_and_is_never_stored() {
    MemoryRecordStore store;
    PayloadQueue queue;
    PayloadPort port;
    TEST_ASSERT_TRUE(queue.begin(settings(QueuePolicy::STORE_AND_FORWARD, 2, OverflowRule::REJECT_NEW, 0, true),
                                 32, 17, &store));
    queue.serviceSpan(port, 0, true);
    submitByte(queue, 0);
    submitByte(queue, 1);
    const auto hold = [&](uint8_t value) {
        TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUE_FULL), int(submitByte(queue, value)));
        return queue.holdSample(&value, 1);
    };
    TEST_ASSERT_TRUE(hold(2));
    TEST_ASSERT_TRUE(hold(3));  // Replaces sample 2.
    TEST_ASSERT_EQUAL_UINT8(3, portFirst(port, kRecordHeaderBytes));
    TEST_ASSERT_TRUE(candidate(port).backlog);  // The held sample announces the waiting records.
    TEST_ASSERT_EQUAL_UINT16(3, get16(candidate(port).bytes + 4));  // The gap still shows both samples.
    const auto first = start(port);
    TEST_ASSERT_EQUAL_UINT8(0, portFirst(port, kRecordHeaderBytes));  // Then kTurnsAfterHeld DATA of the line.
    TEST_ASSERT_TRUE(hold(4));  // A newer one also replaces a sample that waits for its ACK.
    TEST_ASSERT_EQUAL_UINT8(0, portFirst(port, kRecordHeaderBytes));  // It does not take the turn of the record.
    TEST_ASSERT_TRUE(candidate(port).backlog);  // Another stored record is still waiting.
    PayloadPortTestAccess::end(port, first, PayloadResult::ACCEPTED);  // The late ACK counts and removes nothing else.
    TEST_ASSERT_EQUAL_UINT32(1, queue.counters().heldDelivered);
    unsigned line = 0;
    const auto turns = [&] {  // A record without an ACK goes behind the other one.
        for (unsigned i = 0; i < PayloadQueue::kTurnsAfterHeld; ++i) {
            TEST_ASSERT_EQUAL_UINT8(line++ % 2, portFirst(port, kRecordHeaderBytes));
            attempt(port, PayloadResult::MISSING);
        }
    };
    turns();
    TEST_ASSERT_EQUAL_UINT8(4, portFirst(port, kRecordHeaderBytes));
    attempt(port, PayloadResult::MISSING);
    turns();
    TEST_ASSERT_EQUAL_UINT8(4, portFirst(port, kRecordHeaderBytes));  // The held one stays until its ACK.
    attempt(port, PayloadResult::ACCEPTED);
    TEST_ASSERT_EQUAL_UINT8(0, portFirst(port, kRecordHeaderBytes));
    TEST_ASSERT_EQUAL_UINT(2, store.records.size());
    TEST_ASSERT_EQUAL_UINT32(3, queue.counters().held);
    TEST_ASSERT_EQUAL_UINT32(2, queue.counters().heldDelivered);

    // A queued sample is newer, so it ends the held one.
    TEST_ASSERT_TRUE(hold(5));
    attempt(port, PayloadResult::ACCEPTED);  // Record 0.
    for (unsigned i = 1; i < PayloadQueue::kTurnsAfterHeld; ++i) attempt(port, PayloadResult::MISSING);  // Record 1.
    const auto held = start(port);
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(submitByte(queue, 6)));
    PayloadPortTestAccess::end(port, held, PayloadResult::MISSING);
    // Record 6 at the head of the line is also the newest one and uses both turns, so it never goes twice in a row (ERR-300).
    for (unsigned i = 0; i < PayloadQueue::kTurnsAfterHeld + 4; ++i) {
        TEST_ASSERT_EQUAL_UINT8(i % 2 ? 6 : 1, portFirst(port, kRecordHeaderBytes));
        attempt(port, PayloadResult::MISSING);
    }
    TEST_ASSERT_TRUE(hold(7));
    assertAccounting(queue);

    // A reset loses it and keeps every accepted record.
    PayloadQueue rebooted;
    TEST_ASSERT_TRUE(rebooted.begin(settings(QueuePolicy::STORE_AND_FORWARD, 2, OverflowRule::REJECT_NEW, 0, true),
                                    32, 18, &store));
    TEST_ASSERT_EQUAL_UINT16(1, store.records[0].sequence);
    TEST_ASSERT_EQUAL_UINT16(6, store.records[1].sequence);
    TEST_ASSERT_EQUAL_UINT8(2, rebooted.depth());
}

// Overload without end: one or two samples before each DATA. The line has at least every second DATA, so each of 8 records goes out
// within 16, and again within 16 after a lost ACK. A reset loses the order of the line, but not the share.
void each_stored_record_goes_out_within_sixteen_data() {
    constexpr unsigned bound = 2 * kPayloadQueueDepth;
    unsigned most[2]{};  // First DATA, and again after a lost ACK.
    // With one sample for each DATA the place of a delivered record goes to the next sample, and nothing is held.
    for (const unsigned samples : {1u, 2u}) for (const unsigned perSpan : {1u, 3u})
        for (const unsigned lost : {0u, 3u}) for (const bool resets : {false, true}) {
        MemoryRecordStore store;
        PayloadQueue queue;
        PayloadPort port;
        const auto config = settings(QueuePolicy::STORE_AND_FORWARD, kPayloadQueueDepth, OverflowRule::REJECT_NEW, 0, true);
        uint32_t stream = 17;
        TEST_ASSERT_TRUE(queue.begin(config, 32, stream, &store));
        queue.serviceSpan(port, 0, true);
        std::set<uint32_t> again;  // Records that lost an ACK.
        std::map<uint32_t, unsigned> since;  // Stream and number of each stored record: DATA before it joined the line.
        const auto id = [](uint32_t s, uint16_t n) { return s << 16 | n; };
        unsigned data = 0, left = 0, held = 0;
        const auto sample = [&] {
            const uint8_t value = 1;
            if (queue.submit(&value, 1) == SubmitResult::QUEUED) since[id(stream, store.records.back().sequence)] = data;
            else TEST_ASSERT_TRUE(queue.holdSample(&value, 1));
        };
        for (unsigned i = 0; i < kPayloadQueueDepth; ++i) sample();
        for (unsigned span = 0; span < 600; ++span) {
            std::vector<std::pair<uint32_t, uint32_t>> sent;  // Token and record.
            for (unsigned i = 0; i < perSpan; ++i) {
                for (unsigned k = 0; k < samples; ++k) sample();
                const auto next = candidate(port);
                sent.push_back({next.token, id(get32(next.bytes), get16(next.bytes + 4))});
                start(port);
                ++data;
                const auto record = since.find(sent.back().second);
                if (record == since.end()) ++held;
                else if (!resets) {
                    auto& longest = most[again.count(record->first)];
                    longest = std::max(longest, data - record->second);
                    TEST_ASSERT_TRUE(longest <= bound);
                }
            }
            for (const auto& [token, record] : sent) {
                const bool ok = (span * 7 + token) % 10 >= lost;
                PayloadPortTestAccess::end(port, token, ok ? PayloadResult::ACCEPTED : PayloadResult::MISSING);
                if (!since.count(record)) continue;
                if (ok) since.erase(record), ++left;
                else since[record] = data, again.insert(record);
            }
            if (resets && span % 2) {
                queue.serviceSpan(port, 0, true);
                queue = PayloadQueue();
                port = PayloadPort();
                TEST_ASSERT_TRUE(queue.begin(config, 32, ++stream, &store));
            }
            queue.serviceSpan(port, 0, true);
            // A record that never goes out would not fail above.
            if (!lost || !resets) for (const auto& [record, from] : since) TEST_ASSERT_TRUE(data - from <= bound);
        }
        TEST_ASSERT_TRUE(left >= (lost ? 0.3 : 0.5) * data);
        if (samples == 2) TEST_ASSERT_TRUE(held >= 0.1 * data);
    }
    // The most that these runs reach. With one turn they reach the bound itself.
    for (const auto longest : most) TEST_ASSERT_EQUAL_UINT(bound - (PayloadQueue::kTurnsAfterHeld > 1), longest);
}

// The ACK of a DATA in a rescue slot is rare, so a record would stay stored and go out again.
void a_rescue_slot_prefers_the_newest_sample_and_uses_no_turn() {
    MemoryRecordStore store;
    PayloadQueue queue;
    PayloadPort port;
    TEST_ASSERT_TRUE(queue.begin(settings(QueuePolicy::STORE_AND_FORWARD, 3, OverflowRule::REJECT_NEW, 0, true), 32, 17, &store));
    queue.serviceSpan(port, 0, true);
    for (const uint8_t value : {0, 1, 2}) submitByte(queue, value);
    const auto rescue = [&] {
        const auto next = PayloadPortTestAccess::candidate(port, true);
        PayloadPortTestAccess::start(port, next.token, true);
        return next.bytes[kRecordHeaderBytes];
    };
    start(port);  // The newest record. The line has the next turn.
    const uint8_t value = 3;
    TEST_ASSERT_TRUE(queue.holdSample(&value, 1));
    TEST_ASSERT_EQUAL_UINT8(0, portFirst(port, kRecordHeaderBytes));
    TEST_ASSERT_EQUAL_UINT8(3, rescue());
    TEST_ASSERT_EQUAL_UINT8(0, rescue());  // The held sample is on its way.
    const uint8_t newer = 4;
    TEST_ASSERT_TRUE(queue.holdSample(&newer, 1));
    TEST_ASSERT_EQUAL_UINT8(1, portFirst(port, kRecordHeaderBytes));  // The line still has its turn.
}

// Refusal preserves the regular turn and skips the oversized record at the same ceiling in either slot type.
void a_refused_size_in_a_rescue_slot_uses_no_turn() {
    MemoryRecordStore store;
    PayloadQueue queue;
    PayloadPort port;
    auto config = settings(QueuePolicy::STORE_AND_FORWARD, 3, OverflowRule::REJECT_NEW, 0, true);
    config.retainNotAdmitted = true;
    TEST_ASSERT_TRUE(queue.begin(config, 32, 17, &store));
    queue.serviceSpan(port, 0, true);
    for (const uint8_t value : {0, 1}) submitByte(queue, value);
    submitByte(queue, 2, 16);
    const auto rescue = [&] { return PayloadPortTestAccess::candidate(port, true, 12); };
    const uint8_t value = 3;
    TEST_ASSERT_TRUE(queue.holdSample(&value, 1));
    const auto held = start(port);  // The line has the next four DATA.
    TEST_ASSERT_EQUAL_UINT8(2, rescue().bytes[kRecordHeaderBytes]);
    PayloadPortTestAccess::end(port, rescue().token, PayloadResult::NOT_ADMITTED, 12);
    PayloadPortTestAccess::end(port, held, PayloadResult::MISSING);
    TEST_ASSERT_EQUAL_UINT8(0, portFirst(port, kRecordHeaderBytes));
    const uint8_t newer = 4;
    TEST_ASSERT_TRUE(queue.holdSample(&newer, 1));
    PayloadPortTestAccess::start(port, rescue().token, true);  // The held sample.
    TEST_ASSERT_EQUAL_UINT8(0, rescue().bytes[kRecordHeaderBytes]);
    PayloadPortTestAccess::start(port, rescue().token, true);
    TEST_ASSERT_EQUAL_UINT8(1, rescue().bytes[kRecordHeaderBytes]);
    TEST_ASSERT_EQUAL_UINT8(2, PayloadPortTestAccess::candidate(port, true, 32).bytes[kRecordHeaderBytes]);
    TEST_ASSERT_EQUAL_UINT8(1, portFirst(port, kRecordHeaderBytes));
}

// The same rules in the link. A Client without a Beacon has only rescue slots. The held sample goes first there also when the line
// has its turns, its DATA takes no turn, and after a refused size the next rescue slot is for the line.
void the_link_keeps_rescue_slots_out_of_the_turns() {
    App app;
    LinkPair net(1, App::sink, &app, 0, nullptr, ScheduleMode::ADAPTIVE);
    net.tickUs = 4000;
    net.runUntil(120000000);
    net.drop = [](MessageType type, size_t, size_t, uint64_t) { return type == MessageType::BEACON; };
    net.runUntil(700000000);
    MemoryRecordStore store;
    PayloadQueue queue;
    auto config = settings(QueuePolicy::STORE_AND_FORWARD, 3, OverflowRule::REJECT_NEW, 0, true);
    config.retainNotAdmitted = true;
    TEST_ASSERT_TRUE(queue.begin(config, 64, 17, &store));
    auto& client = net.client();
    client.queue = &queue;
    net.tick();
    const auto hold = [&](uint8_t value) { TEST_ASSERT_TRUE(queue.holdSample(&value, 1)); };
    const auto next = [&] {  // The value of the next DATA that arrives.
        const auto count = app.payloads.size();
        for (const auto end = net.now + 900000000; app.payloads.size() == count && net.now < end;) net.tick();
        TEST_ASSERT_EQUAL_UINT(count + 1, app.payloads.size());
        TEST_ASSERT_EQUAL_UINT8(beacon_frame::v10::kRescueSlot, net.history.back().bytes[20]);
        return app.payloads.back()[kRecordHeaderBytes];
    };
    submitByte(queue, 1);
    submitByte(queue, 2);
    hold(3);
    TEST_ASSERT_EQUAL_UINT8(3, next());
    hold(4);
    TEST_ASSERT_EQUAL_UINT8(4, portFirst(*client.port, kRecordHeaderBytes));
    start(*client.port);  // As in a table slot: the line has the next four DATA.
    hold(5);
    TEST_ASSERT_EQUAL_UINT8(1, portFirst(*client.port, kRecordHeaderBytes));
    TEST_ASSERT_EQUAL_UINT8(5, next());
    const uint8_t large[40]{6};
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(queue.submit(large, sizeof(large))));
    TEST_ASSERT_EQUAL_UINT8(1, next());
}

// A Client without a Beacon keeps 64 open attempts. With the next DATA it gives up the oldest one, and that record goes out again.
void the_oldest_of_64_open_attempts_is_given_up() {
    App app;
    LinkPair net(1, App::sink, &app, 0, nullptr, ScheduleMode::ADAPTIVE);
    net.tickUs = 4000;
    net.runUntil(8000000000);  // Two hours measure the clock well, so the rescue slot stays for 4 h.
    net.drop = [](MessageType type, size_t, size_t, uint64_t) { return type == MessageType::BEACON; };
    net.runUntil(8600000000);
    MemoryRecordStore store;
    PayloadQueue queue;
    TEST_ASSERT_TRUE(queue.begin(settings(QueuePolicy::STORE_AND_FORWARD, 1, OverflowRule::REJECT_NEW, 0, true), 32, 17, &store));
    net.client().queue = &queue;
    submitByte(queue, 1);
    const auto next = [&] {
        const auto count = net.clientDataTx;
        for (const auto end = net.now + 1800000000; net.clientDataTx == count && net.now < end;) net.tick();
        TEST_ASSERT_EQUAL_UINT(count + 1, net.clientDataTx);
    };
    next();
    const auto waits = [&] { return bool(PayloadPortTestAccess::candidate(*net.client().port)); };
    for (unsigned sent = 1; sent <= 64; ++sent) {
        TEST_ASSERT_FALSE(waits());
        const uint8_t value = 2;
        TEST_ASSERT_TRUE(queue.holdSample(&value, 1));
        next();
    }
    TEST_ASSERT_EQUAL_UINT8(1, portFirst(*net.client().port, kRecordHeaderBytes));
}

// An oversized durable record stays in the store. While it cannot fit, the held sample can go out again.
void a_refused_size_does_not_block_the_held_sample() {
    MemoryRecordStore store;
    PayloadQueue queue;
    PayloadPort port;
    auto config = settings(QueuePolicy::STORE_AND_FORWARD, 1, OverflowRule::REJECT_NEW, 0, true);
    config.retainNotAdmitted = true;
    TEST_ASSERT_TRUE(queue.begin(config, 32, 17, &store));
    submitByte(queue, 1);
    queue.serviceSpan(port, 0, true);
    const uint8_t value = 2;
    TEST_ASSERT_TRUE(queue.holdSample(&value, 1));
    attempt(port, PayloadResult::MISSING);
    TEST_ASSERT_EQUAL_UINT8(1, portFirst(port, kRecordHeaderBytes));
    PayloadPortTestAccess::end(port, candidate(port).token, PayloadResult::NOT_ADMITTED, kRecordHeaderBytes + 1);
    TEST_ASSERT_EQUAL_UINT8(2, PayloadPortTestAccess::candidate(port, false, kRecordHeaderBytes + 1).bytes[kRecordHeaderBytes]);
    TEST_ASSERT_EQUAL_UINT8(1, portFirst(port, kRecordHeaderBytes));  // The original turn survives a larger ceiling.
    TEST_ASSERT_EQUAL_UINT8(1, queue.depth());
}

void a_settled_newest_record_does_not_hide_an_older_ready_record() {
    MemoryRecordStore store;
    PayloadQueue queue;
    PayloadPort port;
    TEST_ASSERT_TRUE(queue.begin(settings(QueuePolicy::STORE_AND_FORWARD, 2, OverflowRule::REJECT_NEW, 0, true),
                                 32, 17, &store));
    queue.serviceSpan(port, 0, true);
    submitByte(queue, 1);
    submitByte(queue, 2);
    const auto newest = PayloadPortTestAccess::candidate(port, true);
    TEST_ASSERT_TRUE(bool(newest));
    TEST_ASSERT_EQUAL_UINT8(2, newest.bytes[kRecordHeaderBytes]);
    PayloadPortTestAccess::start(port, newest.token, true);
    PayloadPortTestAccess::end(port, newest.token, PayloadResult::ACCEPTED);
    queue.serviceSpan(port, 0, false);
    TEST_ASSERT_EQUAL_UINT(2, store.records.size());
    for (const bool rescue : {false, true}) {
        const auto older = PayloadPortTestAccess::candidate(port, rescue);
        TEST_ASSERT_TRUE(bool(older));
        TEST_ASSERT_EQUAL_UINT8(1, older.bytes[kRecordHeaderBytes]);
    }
}

void err_300_the_newest_queued_record_at_the_head_uses_its_turn() {
    MemoryRecordStore store;
    PayloadQueue queue;
    PayloadPort port;
    TEST_ASSERT_TRUE(queue.begin(settings(QueuePolicy::STORE_AND_FORWARD, 2, OverflowRule::REJECT_NEW, 0, true),
                                 32, 17, &store));
    queue.serviceSpan(port, 0, true);
    submitByte(queue, 1);
    submitByte(queue, 2);
    // The third DATA carries record 2 as the head of the line. It is also the newest one, so record 1 goes next.
    for (const uint8_t expected : {2, 1, 2, 1, 2, 1}) {
        TEST_ASSERT_EQUAL_UINT8(expected, portFirst(port, kRecordHeaderBytes));
        attempt(port, PayloadResult::MISSING);
    }
}

// A held sample that waits for its ACK cannot go, so it does not take the turn of the newest record either.
void err_300_a_held_sample_on_its_way_leaves_the_turn_rule_alone() {
    MemoryRecordStore store;
    PayloadQueue queue;
    PayloadPort port;
    TEST_ASSERT_TRUE(queue.begin(settings(QueuePolicy::STORE_AND_FORWARD, 6, OverflowRule::REJECT_NEW, 0, true),
                                 32, 17, &store));
    queue.serviceSpan(port, 0, true);
    for (uint8_t i = 1; i <= 6; ++i) submitByte(queue, i);
    const auto span = [&](std::initializer_list<uint8_t> expected) {
        std::vector<uint32_t> tokens;
        for (const auto byte : expected) {
            TEST_ASSERT_EQUAL_UINT8(byte, portFirst(port, kRecordHeaderBytes));
            tokens.push_back(candidate(port).token);
            PayloadPortTestAccess::start(port, tokens.back());
        }
        return tokens;
    };
    for (const auto token : span({6, 1})) PayloadPortTestAccess::end(port, token, PayloadResult::MISSING);
    const uint8_t held = 7;
    TEST_ASSERT_TRUE(queue.holdSample(&held, 1));
    // The span is long enough for kTurnsAfterHeld records and for record 6 at the head, while record 1 is ready.
    if (PayloadQueue::kTurnsAfterHeld != 4) return;
    const auto tokens = span({7, 2, 3, 4, 5, 6});
    for (const auto token : tokens)
        PayloadPortTestAccess::end(port, token, token == tokens.front() ? PayloadResult::ACCEPTED : PayloadResult::MISSING);
    TEST_ASSERT_EQUAL_UINT8(1, portFirst(port, kRecordHeaderBytes));
}

void err_301_a_size_refusal_keeps_the_line_turn() {
    MemoryRecordStore store;
    PayloadQueue queue;
    PayloadPort port;
    auto config = settings(QueuePolicy::STORE_AND_FORWARD, 2, OverflowRule::REJECT_NEW, 0, true);
    config.retainNotAdmitted = true;
    TEST_ASSERT_TRUE(queue.begin(config, 32, 17, &store));
    queue.serviceSpan(port, 0, true);
    submitByte(queue, 1, 16);  // Gateway accepts at most header plus four bytes.
    submitByte(queue, 2, 4);
    const uint8_t held = 3;
    TEST_ASSERT_TRUE(queue.holdSample(&held, 1));
    TEST_ASSERT_EQUAL_UINT8(held, portFirst(port, kRecordHeaderBytes));
    attempt(port, PayloadResult::MISSING);
    const auto refused = candidate(port);
    TEST_ASSERT_GREATER_THAN_UINT(kRecordHeaderBytes + 4, refused.size);
    constexpr uint8_t ceiling = kRecordHeaderBytes + 4;
    PayloadPortTestAccess::end(port, refused.token, PayloadResult::NOT_ADMITTED, ceiling);
    // It keeps its place: with room for it, it is still the first of the line.
    TEST_ASSERT_EQUAL_UINT8(1, PayloadPortTestAccess::candidate(port, false, 32).bytes[kRecordHeaderBytes]);
    const auto next = PayloadPortTestAccess::candidate(port, false, ceiling);
    TEST_ASSERT_TRUE(bool(next));
    TEST_ASSERT_EQUAL_UINT8(2, next.bytes[kRecordHeaderBytes]);
    PayloadPortTestAccess::start(port, next.token, false, ceiling);
    PayloadPortTestAccess::end(port, next.token, PayloadResult::MISSING);
    if (PayloadQueue::kTurnsAfterHeld == 1)
        TEST_ASSERT_EQUAL_UINT8(held, PayloadPortTestAccess::candidate(port, false, ceiling).bytes[kRecordHeaderBytes]);
    TEST_ASSERT_EQUAL_UINT(2, store.records.size());
}

// The turn of the newest record belongs to that record alone. If it is too large for the limit or on its way, the first of the
// line goes, not the second newest. Three records are needed: with two, both rules choose the same one.
void a_newest_record_that_cannot_go_gives_its_turn_to_the_line() {
    constexpr uint8_t ceiling = kRecordHeaderBytes + 4;
    for (const bool rescue : {false, true}) for (const bool large : {false, true}) {
        MemoryRecordStore store;
        PayloadQueue queue;
        PayloadPort port;
        auto config = settings(QueuePolicy::STORE_AND_FORWARD, 3, OverflowRule::REJECT_NEW, 0, true);
        config.retainNotAdmitted = true;
        TEST_ASSERT_TRUE(queue.begin(config, 32, 17, &store));
        queue.serviceSpan(port, 0, true);
        submitByte(queue, 1, 1);
        submitByte(queue, 2, 1);
        submitByte(queue, 3, large ? 16 : 1);
        const auto newest = PayloadPortTestAccess::candidate(port, rescue, ceiling);
        TEST_ASSERT_EQUAL_UINT8(3, newest.bytes[kRecordHeaderBytes]);
        if (large) PayloadPortTestAccess::end(port, newest.token, PayloadResult::NOT_ADMITTED, ceiling);
        else PayloadPortTestAccess::start(port, newest.token, rescue, ceiling);
        const auto next = PayloadPortTestAccess::candidate(port, rescue, ceiling);
        TEST_ASSERT_TRUE(next && next.backlog);
        TEST_ASSERT_EQUAL_UINT8(1, next.bytes[kRecordHeaderBytes]);
        TEST_ASSERT_EQUAL_UINT(3, store.records.size());
        if (large) TEST_ASSERT_EQUAL_UINT8(3, PayloadPortTestAccess::candidate(port, rescue, 32).bytes[kRecordHeaderBytes]);
    }
}

void adr_130_a_power_cut_restores_the_turn_and_store_order() {
    const auto withHeld = [](unsigned line) {
        return line + (line + PayloadQueue::kTurnsAfterHeld - 1) / PayloadQueue::kTurnsAfterHeld;
    };
    for (const unsigned beforeCut : {1u, withHeld(7)}) {
        MemoryRecordStore store;
        PayloadQueue queue;
        PayloadPort port;
        const auto config = settings(QueuePolicy::STORE_AND_FORWARD, 8, OverflowRule::REJECT_NEW, 0, true);
        TEST_ASSERT_TRUE(queue.begin(config, 32, 17, &store));
        queue.serviceSpan(port, 0, true);
        for (uint8_t record = 1; record <= 8; ++record) submitByte(queue, record);
        const uint8_t held = 9;
        TEST_ASSERT_TRUE(queue.holdSample(&held, 1));
        for (unsigned data = 0; data < beforeCut; ++data) {
            TEST_ASSERT_NOT_EQUAL(8, portFirst(port, kRecordHeaderBytes));
            if (beforeCut == 1) start(port);  // Power is cut after TX starts and before feedback.
            else attempt(port, PayloadResult::MISSING);
        }
        queue = PayloadQueue{};
        port = PayloadPort{};
        TEST_ASSERT_TRUE(queue.begin(config, 32, 18, &store));
        queue.serviceSpan(port, 0, true);
        TEST_ASSERT_TRUE(queue.holdSample(&held, 1));
        const unsigned expected = beforeCut + withHeld(8);
        for (unsigned data = beforeCut + 1; data < expected; ++data) {
            const auto value = portFirst(port, kRecordHeaderBytes);
            TEST_ASSERT_NOT_EQUAL(8, value);
            attempt(port, value == held ? PayloadResult::MISSING : PayloadResult::ACCEPTED);
            queue.serviceSpan(port, 0, true);
        }
        TEST_ASSERT_EQUAL_UINT8(8, portFirst(port, kRecordHeaderBytes));
    }
}

// Seed the private counter through an explicit instantiation so the test
// exercises the real queue without making billions of submissions.
struct QueueTokenCounter {
    using Member = uint32_t PayloadQueue::*;
    friend Member tokenCounter(QueueTokenCounter);
};
template <QueueTokenCounter::Member Counter>
struct SeedQueueTokenCounter {
    friend QueueTokenCounter::Member tokenCounter(QueueTokenCounter) { return Counter; }
};
template struct SeedQueueTokenCounter<&PayloadQueue::nextToken_>;

void err_302_the_queued_token_stops_before_the_held_namespace() {
    PayloadQueue queue;
    PayloadPort port;
    TEST_ASSERT_TRUE(queue.begin(settings(QueuePolicy::ORDERED, 1), 32, 17));
    queue.serviceSpan(port, 0, true);
    queue.*tokenCounter(QueueTokenCounter{}) = 0x7ffffffe;
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(submitByte(queue, 1)));
    TEST_ASSERT_EQUAL_HEX32(0x7fffffff, candidate(port).token);
    attempt(port, PayloadResult::ACCEPTED);
    TEST_ASSERT_FALSE(queue.inFlight());
    TEST_ASSERT_EQUAL_UINT8(0, queue.depth());
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::TOKEN_EXHAUSTED), int(submitByte(queue, 2)));
    TEST_ASSERT_EQUAL_UINT8(0, queue.depth());
}

void err_302_the_line_keeps_rotating_without_wrapping_tokens() {
    PayloadQueue queue;
    PayloadPort port;
    TEST_ASSERT_TRUE(queue.begin(settings(QueuePolicy::ORDERED, 3), 32, 17));
    queue.serviceSpan(port, 0, true);
    queue.*tokenCounter(QueueTokenCounter{}) = 0x7ffffffc;
    for (const uint8_t value : {1, 2, 3})
        TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(submitByte(queue, value)));
    for (const uint8_t expected : {3, 1, 3, 2}) {
        TEST_ASSERT_EQUAL_UINT8(expected, portFirst(port));
        attempt(port, PayloadResult::MISSING);
    }
    for (unsigned i = 0; i < 3; ++i) attempt(port, PayloadResult::ACCEPTED);
    TEST_ASSERT_EQUAL_UINT8(0, queue.depth());

    // Also seed the old UINT32 wrap boundary. Neither insertion can issue an aliased or zero token.
    queue.*tokenCounter(QueueTokenCounter{}) = 0xfffffffe;
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::TOKEN_EXHAUSTED), int(submitByte(queue, 4)));
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::TOKEN_EXHAUSTED), int(submitByte(queue, 5)));
    TEST_ASSERT_FALSE(port.pending());
}

void err_302_the_direct_payload_token_never_wraps() {
    PayloadPort port;
    PayloadPortTestAccess::seedRevision(port, 0x7ffffffe);
    const uint8_t value = 1;
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(port.submit(&value, 1)));
    TEST_ASSERT_EQUAL_HEX32(0xffffffff, candidate(port).token);
    attempt(port, PayloadResult::ACCEPTED);
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::TOKEN_EXHAUSTED), int(port.submit(&value, 1)));
    TEST_ASSERT_FALSE(port.pending());
}

void a_held_sample_is_pending_after_the_queue_is_empty() {
    MemoryRecordStore store;
    PayloadQueue queue;
    PayloadPort port;
    TEST_ASSERT_TRUE(queue.begin(settings(QueuePolicy::STORE_AND_FORWARD, 1, OverflowRule::REJECT_NEW, 0, true), 32, 17, &store));
    submitByte(queue, 1);
    queue.serviceSpan(port, 0, true);
    const auto stored = start(port);
    const uint8_t value = 2;
    TEST_ASSERT_TRUE(queue.holdSample(&value, 1));
    PayloadPortTestAccess::end(port, stored, PayloadResult::ACCEPTED);
    queue.serviceSpan(port, 0, true);
    TEST_ASSERT_EQUAL_UINT8(0, queue.depth());
    TEST_ASSERT_TRUE(port.pending());
    attempt(port, PayloadResult::ACCEPTED);
    TEST_ASSERT_FALSE(port.pending());
}

// Without the flash queue a new sample replaces the unsent one in its place. It is newer than a held one too.
void a_replacing_sample_ends_a_held_one() {
    PayloadQueue queue;
    PayloadPort port;
    TEST_ASSERT_TRUE(queue.begin(settings(QueuePolicy::LATEST_VALUE, 1, OverflowRule::REJECT_NEW, 8, true), 32, 17));
    queue.serviceSpan(port, 0, true);
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(submitByte(queue, 1)));
    const uint8_t value = 2;
    TEST_ASSERT_TRUE(queue.holdSample(&value, 1));
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(submitByte(queue, 3)));
    TEST_ASSERT_EQUAL_UINT16(2, get16(candidate(port).bytes + 4));
    TEST_ASSERT_EQUAL_UINT8(3, portFirst(port, kRecordHeaderBytes));
    attempt(port, PayloadResult::ACCEPTED);
    TEST_ASSERT_FALSE(port.pending());
}

void an_attached_queue_rejects_reinitialization_without_losing_work() {
    MemoryRecordStore store;
    PayloadQueue queue;
    PayloadPort port;
    const auto config = settings(QueuePolicy::STORE_AND_FORWARD, 1, OverflowRule::REJECT_NEW, 0, true);
    TEST_ASSERT_TRUE(queue.begin(config, 32, 17, &store));
    queue.serviceSpan(port, 0, true);
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(submitByte(queue, 1)));
    const auto stored = start(port);
    const uint8_t value = 2;
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUE_FULL), int(submitByte(queue, value)));
    TEST_ASSERT_TRUE(queue.holdSample(&value, 1));

    TEST_ASSERT_FALSE(queue.begin(config, 32, 18, &store));
    TEST_ASSERT_TRUE(queue.inFlight());
    PayloadPortTestAccess::end(port, stored, PayloadResult::ACCEPTED);
    queue.serviceSpan(port, 0, true);
    TEST_ASSERT_TRUE(store.records.empty());
    TEST_ASSERT_EQUAL_UINT8(value, portFirst(port, kRecordHeaderBytes));
    TEST_ASSERT_EQUAL_UINT32(17, get32(candidate(port).bytes));
    attempt(port, PayloadResult::ACCEPTED);
    TEST_ASSERT_FALSE(port.pending());
}

void a_held_sample_never_shares_a_record_number() {
    MemoryRecordStore store;
    PayloadQueue queue;
    PayloadPort port;
    TEST_ASSERT_TRUE(queue.begin(settings(QueuePolicy::STORE_AND_FORWARD, 1, OverflowRule::REJECT_NEW, 0, true),
                                 32, 17, &store));
    queue.serviceSpan(port, 0, true);
    submitByte(queue, 1);
    uint8_t value = 2, tooLarge[32]{};
    TEST_ASSERT_FALSE(queue.holdSample(tooLarge, sizeof(tooLarge)));  // Counted, as by skipSample().
    TEST_ASSERT_FALSE(queue.holdSample(nullptr, 1));
    for (unsigned i = 2; i < RecordNumbers::kMaxSkipped; ++i) TEST_ASSERT_TRUE(queue.holdSample(&value, 1));
    TEST_ASSERT_EQUAL_UINT16(RecordNumbers::kMaxSkipped, get16(candidate(port).bytes + 4));
    TEST_ASSERT_FALSE(queue.holdSample(&value, 1));  // Its number would be that of the next queued record.
    attempt(port, PayloadResult::ACCEPTED);
    attempt(port, PayloadResult::ACCEPTED);
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(submitByte(queue, 3)));
    TEST_ASSERT_EQUAL_UINT16(RecordNumbers::kMaxSkipped + 1, store.records.back().sequence);
    TEST_ASSERT_TRUE(queue.holdSample(&value, 1));
    PayloadQueue closed;
    TEST_ASSERT_FALSE(closed.holdSample(&value, 1));
}

void attempts_are_bounded_and_expiry_is_counted() {
    PayloadQueue q;
    PayloadPort port;
    TEST_ASSERT_TRUE(q.begin(settings(QueuePolicy::ORDERED, 3, OverflowRule::REJECT_NEW, 2), 32, 7));
    submitByte(q, 1);
    q.serviceSpan(port, 0, true);
    TEST_ASSERT_EQUAL_UINT8(0, q.headAttempts());
    attempt(port, PayloadResult::MISSING);
    TEST_ASSERT_EQUAL_UINT8(1, q.headAttempts());
    const auto retry = start(port);
    TEST_ASSERT_EQUAL_UINT8(2, q.headAttempts());
    PayloadPortTestAccess::end(port, retry, PayloadResult::UNKNOWN);
    TEST_ASSERT_EQUAL_UINT8(0, q.depth());
    TEST_ASSERT_FALSE(port.pending());
    TEST_ASSERT_EQUAL_UINT32(1, q.counters().expired);
    TEST_ASSERT_EQUAL_UINT32(2, q.counters().retried);
    assertAccounting(q);
}

void not_admitted_sample_is_dropped_and_counted() {
    PayloadQueue q;
    PayloadPort port;
    TEST_ASSERT_TRUE(q.begin(settings(QueuePolicy::ORDERED), 32, 7));
    submitByte(q, 1);
    q.serviceSpan(port, 0, false);
    const auto first = start(port);
    submitByte(q, 2);
    PayloadPortTestAccess::end(port, first, PayloadResult::NOT_ADMITTED);
    TEST_ASSERT_EQUAL_UINT8(2, portFirst(port));
    TEST_ASSERT_EQUAL_UINT32(1, q.counters().notAdmitted);
    assertAccounting(q);
}

// A sample of the built-in sampler can enter behind a younger one. The age is still that of the oldest (ERR-251).
void the_age_is_that_of_the_oldest_sample() {
    PayloadQueue q;
    TEST_ASSERT_TRUE(q.begin(settings(QueuePolicy::ORDERED), 32, 7));
    const uint8_t sample = 1;
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(q.submit(&sample, 1, 1000000)));
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(q.submit(&sample, 1, 0)));
    TEST_ASSERT_EQUAL_UINT64(8000000, q.oldestAgeUs(8000000));
}

void submitted_bytes_are_copied_at_once() {
    PayloadQueue q;
    PayloadPort port;
    TEST_ASSERT_TRUE(q.begin(settings(QueuePolicy::ORDERED), 32, 7));
    uint8_t buffer[4] = {9, 9, 9, 9};
    q.submit(buffer, sizeof(buffer));
    std::memset(buffer, 0, sizeof(buffer));
    q.serviceSpan(port, 0, true);
    TEST_ASSERT_EQUAL_UINT8(9, portFirst(port, 3));
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::INVALID_BYTES), int(q.submit(nullptr, 3)));
    uint8_t large[40]{};
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::TOO_LARGE), int(q.submit(large, 33)));
    PayloadQueue idle;
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::INACTIVE), int(idle.submit(buffer, 1)));
}

void another_record_cannot_hide_an_outcome() {
    PayloadQueue q;
    PayloadPort port;
    TEST_ASSERT_TRUE(q.begin(settings(QueuePolicy::ORDERED), 32, 7));
    q.serviceSpan(port, 0, false);
    submitByte(q, 1);
    const auto first = start(port);
    submitByte(q, 2);
    const auto second = start(port);
    PayloadPortTestAccess::end(port, first, PayloadResult::ACCEPTED);
    PayloadPortTestAccess::end(port, second, PayloadResult::MISSING);
    TEST_ASSERT_EQUAL_UINT32(1, q.counters().delivered);
    TEST_ASSERT_EQUAL_UINT32(1, q.counters().retried);
    TEST_ASSERT_EQUAL_UINT32(second, candidate(port).token);
    TEST_ASSERT_EQUAL_UINT8(2, portFirst(port));
    assertAccounting(q);
}

void record_header_carries_stream_and_wrapping_sequence() {
    PayloadQueue q;
    PayloadPort port;
    TEST_ASSERT_TRUE(q.begin(settings(QueuePolicy::ORDERED, 3, OverflowRule::REJECT_NEW, 8, true), 32, 0xA1B2C3D4));
    for (uint32_t i = 0; i < 65537; ++i) {
        submitByte(q, uint8_t(i));
        q.serviceSpan(port, 0, true);
        const auto* b = candidate(port).bytes;
        TEST_ASSERT_EQUAL_UINT32(0xA1B2C3D4, get32(b));
        TEST_ASSERT_EQUAL_UINT16(uint16_t(i), get16(b + 4));
        TEST_ASSERT_EQUAL_UINT8(uint8_t(i), b[kRecordHeaderBytes]);
        TEST_ASSERT_EQUAL_UINT8(4 + kRecordHeaderBytes, candidate(port).size);
        attempt(port, PayloadResult::ACCEPTED);
    }
    q.serviceSpan(port, 0, true);
    TEST_ASSERT_EQUAL_UINT32(65537, q.counters().delivered);
    uint8_t large[32]{};
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::TOO_LARGE), int(q.submit(large, 32 - kRecordHeaderBytes + 1)));
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::TOO_LARGE),
                          int(q.submit(large, std::numeric_limits<size_t>::max())));
}

void store_and_forward_survives_power_loss() {
    MemoryRecordStore store;
    {
        PayloadQueue q;
        PayloadPort port;
        TEST_ASSERT_TRUE(q.begin(settings(QueuePolicy::STORE_AND_FORWARD, 4, OverflowRule::REJECT_NEW, 0, true), 32, 100, &store));
        for (uint8_t i = 1; i <= 3; ++i) submitByte(q, i);
        q.serviceSpan(port, 0, false);
        TEST_ASSERT_EQUAL_UINT8(3, portFirst(port, kRecordHeaderBytes));
        start(port);  // The newest record is on air when power fails.
        TEST_ASSERT_EQUAL_UINT(3, store.records.size());
    }
    PayloadPort freshPort;
    PayloadQueue q;
    TEST_ASSERT_FALSE(q.begin(settings(QueuePolicy::STORE_AND_FORWARD, 4, OverflowRule::REJECT_NEW, 0, true), 32, 100, &store));
    TEST_ASSERT_TRUE(q.begin(settings(QueuePolicy::STORE_AND_FORWARD, 4, OverflowRule::REJECT_NEW, 0, true), 32, 200, &store, 5));
    TEST_ASSERT_EQUAL_UINT32(3, q.counters().restored);
    submitByte(q, 4);
    for (const uint8_t i : {4, 1, 3, 2}) {  // The newest record and the oldest one by turns.
        q.serviceSpan(freshPort, 0, true);
        const auto* b = candidate(freshPort).bytes;
        TEST_ASSERT_EQUAL_UINT32(i < 4 ? 100 : 200, get32(b));  // Restored records keep their identity.
        TEST_ASSERT_EQUAL_UINT8(i, b[kRecordHeaderBytes]);
        attempt(freshPort, PayloadResult::ACCEPTED);
    }
    q.serviceSpan(freshPort, 0, true);
    TEST_ASSERT_TRUE(store.records.empty());
    assertAccounting(q);
}

void store_failures_are_reported_never_hidden() {
    MemoryRecordStore store;
    PayloadPort port;
    PayloadQueue q;
    TEST_ASSERT_TRUE(q.begin(settings(QueuePolicy::STORE_AND_FORWARD, 4, OverflowRule::REJECT_NEW, 0), 32, 100, &store));
    store.failNextAppend = true;
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::STORE_FAILED), int(submitByte(q, 1)));
    TEST_ASSERT_EQUAL_UINT8(0, q.depth());
    TEST_ASSERT_EQUAL_UINT32(1, q.counters().storeFailed);
    submitByte(q, 2);
    q.serviceSpan(port, 0, true);
    store.failNextPop = true;
    attempt(port, PayloadResult::ACCEPTED);
    q.serviceSpan(port, 0, true);
    TEST_ASSERT_EQUAL_UINT32(1, q.counters().storeErrors);
    TEST_ASSERT_EQUAL_UINT(1, store.records.size());  // Resent after a reset; RecordSink drops it.
    store.limit = 1;
    store.failNextAppend = true;
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::STORE_FAILED), int(submitByte(q, 3)));
    TEST_ASSERT_EQUAL_UINT8(2, store.records.front().bytes[0]);
    TEST_ASSERT_EQUAL_UINT32(0, q.counters().delivered);
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(submitByte(q, 3)));
    TEST_ASSERT_EQUAL_UINT(1, store.records.size());
    TEST_ASSERT_EQUAL_UINT8(3, store.records.front().bytes[0]);
    TEST_ASSERT_EQUAL_UINT32(1, q.counters().delivered);
    assertAccounting(q);
}

void durable_removal_retries_at_the_frame_boundary() {
    constexpr auto frame = beacon_frame::v10::kFrameUs;
    constexpr uint64_t now = UINT32_MAX - frame / 2;
    for (const auto outcome : {PayloadResult::ACCEPTED, PayloadResult::NOT_ADMITTED, PayloadResult::MISSING}) {
        MemoryRecordStore store;
        PayloadPort port;
        PayloadQueue q;
        TEST_ASSERT_TRUE(q.begin(settings(QueuePolicy::STORE_AND_FORWARD, 2, OverflowRule::REJECT_NEW, 1),
                                 32, 100, &store));
        q.serviceSpan(port, now, false);
        submitByte(q, 1);
        const auto first = start(port);
        submitByte(q, 2);
        PayloadPortTestAccess::end(port, first, outcome);
        store.failNextPop = true;
        q.serviceSpan(port, now, true);
        TEST_ASSERT_EQUAL_UINT8(2, q.depth());
        TEST_ASSERT_EQUAL_UINT(2, store.records.size());
        TEST_ASSERT_EQUAL_UINT32(1, q.counters().storeErrors);
        TEST_ASSERT_EQUAL_UINT32(0, q.counters().delivered + q.counters().notAdmitted + q.counters().expired);
        store.failNextAppend = true;
        TEST_ASSERT_EQUAL_INT(int(SubmitResult::STORE_FAILED), int(submitByte(q, 3)));
        TEST_ASSERT_EQUAL_UINT8(1, store.records.front().bytes[0]);
        const auto second = candidate(port).token;
        TEST_ASSERT_NOT_EQUAL(first, second);
        q.serviceSpan(port, now + frame - 1, true);
        TEST_ASSERT_EQUAL_UINT(0, store.pops);
        store.failNextPop = true;
        q.serviceSpan(port, now + frame, true);
        TEST_ASSERT_EQUAL_UINT32(2, q.counters().storeErrors);
        const auto recoveredAt = now + 2 * frame;
        q.serviceSpan(port, recoveredAt - 1, true);
        TEST_ASSERT_EQUAL_UINT(0, store.pops);
        q.serviceSpan(port, recoveredAt, true);
        TEST_ASSERT_EQUAL_UINT32(second, candidate(port).token);
        TEST_ASSERT_EQUAL_UINT8(2, portFirst(port));
        TEST_ASSERT_EQUAL_UINT(1, store.pops);
        TEST_ASSERT_EQUAL_UINT8(2, store.records.front().bytes[0]);
        TEST_ASSERT_EQUAL_UINT32(1, q.counters().delivered + q.counters().notAdmitted + q.counters().expired);
        attempt(port, PayloadResult::ACCEPTED);
        q.serviceSpan(port, recoveredAt + 1, true);
        TEST_ASSERT_TRUE(store.records.empty());
        TEST_ASSERT_FALSE(port.pending());
        assertAccounting(q);
    }
}

void durable_ack_hands_off_inside_read_only_window() {
    constexpr auto frame = beacon_frame::v10::kFrameUs;
    MemoryRecordStore store;
    store.limit = 3;
    const auto config = settings(QueuePolicy::STORE_AND_FORWARD, 3, OverflowRule::REJECT_NEW, 0, true);
    PayloadQueue q;
    PayloadPort port;
    TEST_ASSERT_TRUE(q.begin(config, 32, 100, &store));
    q.serviceSpan(port, 0, false);
    submitByte(q, 1);
    const auto first = start(port);
    submitByte(q, 2);
    const auto second = start(port);
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(submitByte(q, 3)));
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUE_FULL), int(submitByte(q, 4)));
    PayloadPortTestAccess::end(port, first, PayloadResult::ACCEPTED);
    q.serviceSpan(port, 2, false);
    TEST_ASSERT_EQUAL_UINT8(3, portFirst(port, kRecordHeaderBytes));
    TEST_ASSERT_EQUAL_UINT(0, store.pops);

    store.failNextPop = true;
    q.serviceSpan(port, 3, true);
    TEST_ASSERT_EQUAL_UINT32(1, q.counters().storeErrors);
    PayloadPortTestAccess::end(port, second, PayloadResult::ACCEPTED);
    q.serviceSpan(port, 4, false);
    TEST_ASSERT_EQUAL_UINT8(3, portFirst(port, kRecordHeaderBytes));
    TEST_ASSERT_EQUAL_UINT(3, store.records.size());

    // A reset before the commit restores both acknowledged identities.
    PayloadQueue restored;
    PayloadPort afterReset;
    TEST_ASSERT_TRUE(restored.begin(config, 32, 200, &store));
    restored.serviceSpan(afterReset, 5, false);
    for (const uint8_t index : {2, 0, 1}) {
        const auto record = candidate(afterReset);
        TEST_ASSERT_EQUAL_UINT32(100, get32(record.bytes));
        TEST_ASSERT_EQUAL_UINT16(index, get16(record.bytes + 4));
        start(afterReset);
    }

    q.serviceSpan(port, 3 + frame - 1, true);
    TEST_ASSERT_EQUAL_UINT(0, store.pops);
    q.serviceSpan(port, 3 + frame, true);
    TEST_ASSERT_EQUAL_UINT(1, store.pops);  // Both removes share one store update.
    TEST_ASSERT_EQUAL_UINT32(2, q.counters().delivered);
    TEST_ASSERT_EQUAL_UINT8(3, store.records.front().bytes[kRecordHeaderBytes]);
    TEST_ASSERT_EQUAL_UINT8(3, portFirst(port, kRecordHeaderBytes));
    attempt(port, PayloadResult::ACCEPTED);
    q.serviceSpan(port, 4 + frame, true);
    TEST_ASSERT_TRUE(store.records.empty());
    assertAccounting(q);
}

// The store forgets an acknowledged record only when a flash write is allowed. Until then it takes no slot from the others.
void an_acknowledged_record_is_not_sent_again_before_its_removal() {
    MemoryRecordStore store;
    PayloadQueue queue;
    PayloadPort port;
    TEST_ASSERT_TRUE(queue.begin(settings(QueuePolicy::STORE_AND_FORWARD, 3, OverflowRule::REJECT_NEW, 0, true), 32, 17, &store));
    queue.serviceSpan(port, 0, false);
    for (const uint8_t value : {1, 2, 3}) submitByte(queue, value);
    const auto newest = start(port);
    TEST_ASSERT_EQUAL_UINT8(1, portFirst(port, kRecordHeaderBytes));
    attempt(port, PayloadResult::ACCEPTED);
    TEST_ASSERT_EQUAL_UINT8(2, portFirst(port, kRecordHeaderBytes));
    TEST_ASSERT_FALSE(candidate(port).backlog);
    attempt(port, PayloadResult::ACCEPTED);
    PayloadPortTestAccess::end(port, newest, PayloadResult::ACCEPTED);
    queue.serviceSpan(port, 1, false);
    TEST_ASSERT_EQUAL_UINT(3, store.records.size());
    TEST_ASSERT_FALSE(bool(PayloadPortTestAccess::candidate(port)));
    TEST_ASSERT_FALSE(bool(PayloadPortTestAccess::candidate(port, true)));
}

void durable_handoff_preserves_gateway_backfill_identity() {
    MemoryRecordStore store;
    PayloadQueue q;
    PayloadPort port;
    RecordFilter filter;
    const auto config = settings(QueuePolicy::STORE_AND_FORWARD, 2, OverflowRule::REJECT_NEW, 0, true);
    TEST_ASSERT_TRUE(q.begin(config, 32, 100, &store));
    q.serviceSpan(port, 1, false);
    submitByte(q, 1);
    const auto first = start(port);
    for (unsigned i = 1; i < kRecordWindow; ++i) q.skipSample();
    submitByte(q, 2);
    filter.accept(0, 100, 0);
    PayloadPortTestAccess::end(port, first, PayloadResult::ACCEPTED);
    q.serviceSpan(port, 2, false);
    TEST_ASSERT_EQUAL_UINT8(2, portFirst(port, kRecordHeaderBytes));
    TEST_ASSERT_EQUAL_UINT16(kRecordWindow, get16(candidate(port).bytes + 4));
    filter.accept(0, 100, kRecordWindow);
    TEST_ASSERT_EQUAL_UINT(0, store.pops);

    PayloadQueue restored;
    PayloadPort afterReset;
    TEST_ASSERT_TRUE(restored.begin(config, 32, 200, &store));
    restored.serviceSpan(afterReset, 3, false);
    start(afterReset);  // The newest restored record is offered first.
    const auto old = candidate(afterReset);
    TEST_ASSERT_EQUAL_UINT32(100, get32(old.bytes));
    TEST_ASSERT_EQUAL_UINT16(0, get16(old.bytes + 4));
    TEST_ASSERT_EQUAL_INT(int(RecordFilter::Verdict::DUPLICATE), int(filter.check(0, 100, 0)));
}

void durable_append_replaces_only_the_record_acknowledged() {
    MemoryRecordStore store;
    store.limit = 3;
    PayloadQueue queue;
    PayloadPort port;
    const auto config = settings(QueuePolicy::STORE_AND_FORWARD, 3, OverflowRule::REJECT_NEW, 0, true);
    TEST_ASSERT_TRUE(queue.begin(config, 32, 17, &store));
    queue.serviceSpan(port, 0, false);
    for (const uint8_t value : {1, 2, 3})
        TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(submitByte(queue, value)));
    TEST_ASSERT_EQUAL_UINT8(3, portFirst(port, kRecordHeaderBytes));
    const auto newest = start(port);
    TEST_ASSERT_EQUAL_UINT8(1, portFirst(port, kRecordHeaderBytes));
    start(port);
    PayloadPortTestAccess::end(port, newest, PayloadResult::ACCEPTED);

    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(submitByte(queue, 4)));
    TEST_ASSERT_EQUAL_UINT(3, store.records.size());
    TEST_ASSERT_EQUAL_UINT16(0, store.records[0].sequence);
    TEST_ASSERT_EQUAL_UINT16(1, store.records[1].sequence);
    TEST_ASSERT_EQUAL_UINT16(3, store.records[2].sequence);
}

void shrinking_capacity_must_not_hide_durable_records() {
    MemoryRecordStore store;
    PayloadQueue q;
    auto config = settings(QueuePolicy::STORE_AND_FORWARD, 2, OverflowRule::REJECT_NEW, 0, true);
    TEST_ASSERT_TRUE(q.begin(config, 32, 100, &store));
    for (uint8_t i = 1; i <= 2; ++i)
        TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(submitByte(q, i)));

    config.capacity = 1;
    TEST_ASSERT_FALSE(q.begin(config, 32, 200, &store));
    TEST_ASSERT_FALSE(q.active());
    TEST_ASSERT_EQUAL_UINT(0, q.depth());
    TEST_ASSERT_EQUAL_UINT(2, store.records.size());
    TEST_ASSERT_EQUAL_UINT(0, store.pops);

    config.capacity = 2;
    TEST_ASSERT_TRUE(q.begin(config, 32, 200, &store));
    PayloadPort port;
    for (const uint8_t i : {2, 1}) {
        q.serviceSpan(port, 0, true);
        TEST_ASSERT_EQUAL_UINT8(i, candidate(port).bytes[kRecordHeaderBytes]);
        attempt(port, PayloadResult::ACCEPTED);
    }
    q.serviceSpan(port, 0, true);
    TEST_ASSERT_TRUE(store.records.empty());
    assertAccounting(q);
}

void unframed_queue_and_port_refuse_empty_records() {
    PayloadQueue queue;
    PayloadPort port;
    TEST_ASSERT_TRUE(queue.begin(settings(QueuePolicy::ORDERED), 32, 1));
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::INVALID_BYTES), int(queue.submit(nullptr, 0)));
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(submitByte(queue, 42)));
    queue.serviceSpan(port, 0, true);
    TEST_ASSERT_TRUE(port.pending());
    PayloadPort direct;
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::INVALID_BYTES), int(direct.submit(nullptr, 0)));
    const uint8_t header[kRecordHeaderBytes]{1};
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(direct.submit(header, sizeof(header))));
    const auto token = start(direct);
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::BUSY), int(direct.submit(header, sizeof(header))));
    PayloadPortTestAccess::end(direct, token, PayloadResult::ACCEPTED);
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(direct.submit(header, sizeof(header))));
    TEST_ASSERT_EQUAL_UINT8(42, portFirst(port));
}

void empty_unframed_record_cannot_be_restored() {
    MemoryRecordStore store;
    StoredRecord record{};
    record.stream = 7;
    TEST_ASSERT_TRUE(store.append(record));
    PayloadQueue queue;
    TEST_ASSERT_FALSE(queue.begin(settings(QueuePolicy::STORE_AND_FORWARD), 32, 8, &store));
    TEST_ASSERT_FALSE(queue.active());
    TEST_ASSERT_EQUAL_UINT(1, store.records.size());
}

void corrupted_restored_record_stays_in_storage() {
    MemoryRecordStore store;
    const auto config = settings(QueuePolicy::STORE_AND_FORWARD, 4, OverflowRule::REJECT_NEW, 0, true);
    PayloadQueue initial;
    TEST_ASSERT_TRUE(initial.begin(config, 32, 100, &store));
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(submitByte(initial, 1)));
    store.records.front().bytes[4] ^= 1;

    PayloadQueue recovered;
    TEST_ASSERT_FALSE(recovered.begin(config, 32, 200, &store));
    TEST_ASSERT_FALSE(recovered.active());
    TEST_ASSERT_EQUAL_UINT(1, store.records.size());
}

void restored_record_identities_must_be_unique() {
    MemoryRecordStore store;
    const auto config = settings(QueuePolicy::STORE_AND_FORWARD, 4, OverflowRule::REJECT_NEW, 0, true);
    PayloadQueue q;
    TEST_ASSERT_TRUE(q.begin(config, 32, 100, &store));
    for (uint8_t i = 1; i <= 3; ++i)
        TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(submitByte(q, i)));
    TEST_ASSERT_TRUE(q.begin(config, 32, 200, &store));
    auto& tail = store.records.back();
    tail.sequence = store.records.front().sequence;
    put16(tail.bytes + 4, tail.sequence);
    TEST_ASSERT_FALSE(q.begin(config, 32, 200, &store));
    TEST_ASSERT_FALSE(q.active());
    TEST_ASSERT_EQUAL_UINT(0, q.depth());
    TEST_ASSERT_EQUAL_UINT(3, store.records.size());
    tail.stream = 101;
    put32(tail.bytes, tail.stream);
    TEST_ASSERT_TRUE(q.begin(config, 32, 200, &store));
    TEST_ASSERT_EQUAL_UINT(3, q.depth());
}

void unknown_queue_policy_is_refused() {
    PayloadQueue q;
    TEST_ASSERT_FALSE(q.begin(settings(static_cast<QueuePolicy>(255)), 32, 1));
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::INACTIVE), int(submitByte(q, 1)));
}

void unknown_overflow_cannot_select_eviction() {
    PayloadQueue q;
    TEST_ASSERT_FALSE(q.begin(settings(QueuePolicy::ORDERED, 1, static_cast<OverflowRule>(2)), 32, 1));
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::INACTIVE), int(submitByte(q, 1)));
}

struct RestoreStore final : RecordStore {
    MemoryRecordStore fifo;
    bool reportsTotal;

    explicit RestoreStore(bool total) : reportsTotal(total) {}
    bool update(uint8_t drop, const StoredRecord* add) override { return fifo.update(drop, add); }
    size_t load(StoredRecord* out, size_t capacity) override {
        const size_t total = fifo.load(out, capacity);
        return reportsTotal ? total : std::min(total, capacity);
    }
};

void checkRestoredBacklog(bool reportsTotal) {
    constexpr uint8_t small = kPayloadQueueDepth - 1;
    for (const uint8_t capacity : {small, kPayloadQueueDepth}) {
        for (const size_t backlog : {size_t{0}, size_t(capacity), size_t(capacity) + 1,
                                     size_t(kPayloadQueueDepth) + 2}) {
            RestoreStore store(reportsTotal);
            for (size_t i = 0; i < backlog; ++i) {
                StoredRecord rec;
                rec.stream = 19;
                rec.sequence = uint16_t(UINT16_MAX - 1 + i);
                rec.size = kRecordHeaderBytes + 1;
                put32(rec.bytes, rec.stream);
                put16(rec.bytes + 4, rec.sequence);
                rec.bytes[kRecordHeaderBytes] = uint8_t(i);
                store.fifo.records.push_back(rec);
            }
            PayloadQueue q;
            const auto config = settings(QueuePolicy::STORE_AND_FORWARD, capacity, OverflowRule::REJECT_NEW, 0, true);
            const bool restored = q.begin(config, 32, 20, &store);
            TEST_ASSERT_EQUAL_UINT(0, store.fifo.pops);
            TEST_ASSERT_EQUAL_UINT(backlog, store.fifo.records.size());
            TEST_ASSERT_EQUAL(backlog <= capacity, restored);
            PayloadPort port;
            if (!restored) {
                q.serviceSpan(port, 0, true);
                TEST_ASSERT_FALSE(port.pending());
                TEST_ASSERT_EQUAL_UINT(0, q.depth());
                TEST_ASSERT_EQUAL_UINT(0, store.fifo.pops);
                continue;
            }
            TEST_ASSERT_EQUAL_UINT(backlog, q.depth());
            std::set<uint8_t> delivered;
            for (size_t i = 0; i < backlog; ++i) {
                q.serviceSpan(port, 0, true);
                TEST_ASSERT_TRUE(port.pending());
                TEST_ASSERT_EQUAL_UINT(i, store.fifo.pops);
                const auto verifyNext = [&] {
                    const auto* bytes = candidate(port).bytes;
                    const auto original = bytes[kRecordHeaderBytes];
                    const auto& records = store.fifo.records;
                    const auto stored = std::find_if(records.begin(), records.end(), [&](const StoredRecord& x) {
                        return x.bytes[kRecordHeaderBytes] == original; });
                    TEST_ASSERT_TRUE(stored != records.end());
                    TEST_ASSERT_EQUAL_UINT32(19, get32(bytes));
                    TEST_ASSERT_EQUAL_UINT16(uint16_t(UINT16_MAX - 1 + original), get16(bytes + 4));
                    TEST_ASSERT_EQUAL_UINT8(stored->size, candidate(port).size);
                    TEST_ASSERT_EQUAL_MEMORY(stored->bytes, bytes, stored->size);
                    return original;
                };
                const auto first = verifyNext();
                if (!i) TEST_ASSERT_EQUAL_UINT(backlog - 1, first);  // The newest one, then by turns.
                attempt(port, PayloadResult::UNKNOWN);
                q.serviceSpan(port, 0, true);
                TEST_ASSERT_EQUAL_UINT(i, store.fifo.pops);
                TEST_ASSERT_TRUE(delivered.insert(verifyNext()).second);
                attempt(port, PayloadResult::ACCEPTED);
                q.serviceSpan(port, 0, true);
                TEST_ASSERT_EQUAL_UINT(i + 1, store.fifo.pops);
                TEST_ASSERT_EQUAL_UINT(backlog - i - 1, store.fifo.records.size());
            }
            TEST_ASSERT_FALSE(port.pending());
            TEST_ASSERT_EQUAL_UINT(backlog, q.counters().delivered);
            assertAccounting(q);
        }
    }
}

void restore_checks_backlog_from_legacy_prefix() { checkRestoredBacklog(false); }
void restore_checks_backlog_from_reported_total() { checkRestoredBacklog(true); }

void invalid_queue_settings_are_refused() {
    PayloadQueue q;
    MemoryRecordStore store;
    TEST_ASSERT_FALSE(q.begin(settings(QueuePolicy::ORDERED, 0), 32, 1));
    TEST_ASSERT_FALSE(q.begin(settings(QueuePolicy::ORDERED, kPayloadQueueDepth + 1), 32, 1));
    TEST_ASSERT_FALSE(q.begin(settings(QueuePolicy::ORDERED, 3, OverflowRule::REJECT_NEW, 0), 32, 1));
    TEST_ASSERT_FALSE(q.begin(settings(QueuePolicy::ORDERED, 3, OverflowRule::REJECT_NEW, kPayloadAttemptLimit + 1), 32, 1));
    TEST_ASSERT_FALSE(q.begin(settings(QueuePolicy::STORE_AND_FORWARD, 3, OverflowRule::REJECT_NEW, 0), 32, 1));
    TEST_ASSERT_FALSE(q.begin(settings(QueuePolicy::STORE_AND_FORWARD, 3, OverflowRule::DROP_OLDEST, 0), 32, 1, &store));
    TEST_ASSERT_FALSE(q.begin(settings(QueuePolicy::ORDERED), 32, 0));
    TEST_ASSERT_FALSE(q.begin(settings(QueuePolicy::ORDERED), kMaxData + 1, 1));
    TEST_ASSERT_FALSE(q.begin(settings(QueuePolicy::ORDERED, 3, OverflowRule::REJECT_NEW, 8, true), kRecordHeaderBytes, 1));
    TEST_ASSERT_FALSE(q.active());
    uint8_t byte = 1;
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::INACTIVE), int(q.submit(&byte, 1)));
}

// Model-based test: random operations on the production queue and on a
// reference model written from the documented policy, compared after each step.
struct ModelQueue {
    struct Item {
        uint16_t id;
        uint8_t attempts = 0;
        uint32_t token = 0;  // Nonzero for a transmission awaiting its outcome.
        uint32_t line = 0;   // Order in the line. A record without an ACK joins it again at the end.
    };
    QueueSettings s;
    std::deque<Item> items;
    std::deque<Item> held;  // At most one.
    std::vector<uint32_t> replaced;  // Tokens of held samples that a newer one replaced while they waited for the ACK.
    unsigned oldestTurns = 0;
    uint32_t lines = 0;
    uint32_t heldDelivered = 0;
    uint32_t delivered = 0, expired = 0, superseded = 0, evicted = 0, rejected = 0, notAdmitted = 0, retried = 0;

    Item* first() {
        Item* best = nullptr;
        for (auto& item : items) if (!item.token && (!best || item.line < best->line)) best = &item;
        return best;
    }
    // The newest sample, held or queued, then the line: kTurnsAfterHeld DATA after a held sample, one after a queued one.
    // A rescue slot is for the newest one and uses no turn.
    Item* next(bool rescue = false) {
        if (oldestTurns && !rescue && first()) return first();
        if (!held.empty() && !held.back().token) return &held.back();
        if (!items.empty() && !items.back().token) return &items.back();
        return first();
    }
    void sent(Item& item, uint32_t token, bool rescue) {
        if (rescue) {}
        else if (&item == first()) {
            oldestTurns -= oldestTurns != 0;
            // The newest sample has had its turn, also as the head of the line. Another ready record goes next.
            const auto ready = std::count_if(items.begin(), items.end(), [](const Item& x) { return !x.token; });
            if ((held.empty() || held.back().token) && &item == &items.back() && ready > 1) oldestTurns = std::max(oldestTurns, 1u);
        }
        else if (!held.empty() && &item == &held.back()) oldestTurns = PayloadQueue::kTurnsAfterHeld;
        else oldestTurns = std::max(oldestTurns, 1u);
        item.token = token;
        ++item.attempts;
    }
    void hold(uint16_t id) {
        dropHeld();
        held.push_back(Item{id});
    }
    void dropHeld() {
        if (!held.empty() && held.back().token) replaced.push_back(held.back().token);
        held.clear();
    }

    SubmitResult submit(uint16_t id) {
        if (s.policy == QueuePolicy::LATEST_VALUE &&
            ((!items.empty() && !items.back().token) || items.size() == s.capacity)) {
            if (!items.back().token) items.pop_back();
            else items.pop_front();
            ++superseded;
        } else if (items.size() == s.capacity) {
            if (s.overflow == OverflowRule::REJECT_NEW) {
                ++rejected;
                return SubmitResult::QUEUE_FULL;
            }
            const auto victim = std::find_if(items.begin(), items.end(), [](const Item& item) { return !item.token; });
            items.erase(victim == items.end() ? items.begin() : victim);
            ++evicted;
        }
        items.push_back(Item{id});
        items.back().line = ++lines;
        dropHeld();
        return SubmitResult::QUEUED;
    }
    void outcome(uint32_t token, PayloadResult result) {
        const auto old = std::find(replaced.begin(), replaced.end(), token);
        const bool isHeld = !held.empty() && held.back().token == token;
        if (old != replaced.end() || isHeld) {
            if (result == PayloadResult::ACCEPTED) ++heldDelivered;
            if (!isHeld) replaced.erase(old);
            else if (result == PayloadResult::ACCEPTED || result == PayloadResult::NOT_ADMITTED) held.clear();
            else held.back().token = 0;
            return;
        }
        const auto item = std::find_if(items.begin(), items.end(), [&](const Item& item) { return item.token == token; });
        item->token = 0;
        if (result == PayloadResult::ACCEPTED) {
            ++delivered;
        } else if (result == PayloadResult::NOT_ADMITTED) {
            ++notAdmitted;
        } else {
            ++retried;
            if (s.policy == QueuePolicy::LATEST_VALUE && std::next(item) != items.end()) ++superseded;
            else if (s.attemptLimit && item->attempts >= s.attemptLimit) ++expired;
            else {
                item->line = ++lines;
                return;
            }
        }
        items.erase(item);
    }
};

void queue_matches_its_reference_model() {
    const QueuePolicy policies[] = {QueuePolicy::LATEST_VALUE, QueuePolicy::ORDERED, QueuePolicy::STORE_AND_FORWARD};
    for (uint32_t seed = 1; seed <= 12; ++seed) {
        soak::Rng rng(seed);
        ModelQueue model;
        model.s = settings(policies[seed % 3], uint8_t(1 + rng.below(kPayloadQueueDepth)),
                           rng.below(2) ? OverflowRule::DROP_OLDEST : OverflowRule::REJECT_NEW,
                           uint8_t(1 + rng.below(4)), seed % 2);
        if (model.s.policy == QueuePolicy::STORE_AND_FORWARD) {
            model.s.overflow = OverflowRule::REJECT_NEW;
            if (seed % 4 == 0) model.s.attemptLimit = 0;
        }
        MemoryRecordStore store;
        store.limit = model.s.capacity;
        PayloadQueue q;
        PayloadPort port;
        TEST_ASSERT_TRUE(q.begin(model.s, 32, seed, &store));
        q.serviceSpan(port, 0, false);
        uint16_t id = 1;
        const auto offset = model.s.recordHeader ? kRecordHeaderBytes : 0;
        for (unsigned step = 0; step < 5000; ++step) {
            const auto op = rng.below(10);
            if (op < 4) {
                uint8_t bytes[2];
                put16(bytes, id);
                const auto expected = model.submit(id++);
                TEST_ASSERT_EQUAL_INT(int(expected), int(q.submit(bytes, sizeof(bytes), step)));
                if (expected == SubmitResult::QUEUE_FULL && rng.below(2)) {
                    TEST_ASSERT_TRUE(q.holdSample(bytes, sizeof(bytes)));
                    model.hold(uint16_t(id - 1));
                }
            } else if (op < 7) {
                const bool rescue = rng.below(4) == 0;
                if (auto* next = model.next(rescue)) {
                    const auto record = PayloadPortTestAccess::candidate(port, rescue);
                    TEST_ASSERT_EQUAL_UINT16(next->id, get16(record.bytes + offset));
                    PayloadPortTestAccess::start(port, record.token, rescue);
                    model.sent(*next, record.token, rescue);
                }
            } else {
                std::vector<uint32_t> tokens = model.replaced;
                for (const auto* list : {&model.held, &model.items})
                    for (const auto& item : *list) if (item.token) tokens.push_back(item.token);
                if (!tokens.empty()) {
                    const PayloadResult results[] = {PayloadResult::ACCEPTED, PayloadResult::MISSING,
                                                     PayloadResult::UNKNOWN, PayloadResult::NOT_ADMITTED};
                    const auto result = results[rng.below(rng.perMille(30) ? 4 : 3)];
                    const auto token = tokens[rng.below(uint32_t(tokens.size()))];
                    PayloadPortTestAccess::end(port, token, result);
                    model.outcome(token, result);
                }
                q.serviceSpan(port, step, true);
            }
            TEST_ASSERT_EQUAL_UINT8(model.items.size(), q.depth());
            const auto outstanding = std::any_of(model.items.begin(), model.items.end(),
                                                 [](const ModelQueue::Item& item) { return item.token != 0; });
            TEST_ASSERT_EQUAL(outstanding, q.inFlight());
            const auto* next = model.next();
            const auto record = PayloadPortTestAccess::candidate(port);
            TEST_ASSERT_EQUAL(next != nullptr, bool(record));
            TEST_ASSERT_EQUAL(!model.items.empty() || !model.held.empty(), port.pending());
            if (record) TEST_ASSERT_EQUAL_UINT16(next->id, get16(record.bytes + offset));
            const auto& c = q.counters();
            TEST_ASSERT_EQUAL_UINT32(model.delivered, c.delivered);
            TEST_ASSERT_EQUAL_UINT32(model.heldDelivered, c.heldDelivered);
            TEST_ASSERT_EQUAL_UINT32(model.expired, c.expired);
            TEST_ASSERT_EQUAL_UINT32(model.superseded, c.superseded);
            TEST_ASSERT_EQUAL_UINT32(model.evicted, c.evicted);
            TEST_ASSERT_EQUAL_UINT32(model.rejected, c.rejectedFull);
            TEST_ASSERT_EQUAL_UINT32(model.notAdmitted, c.notAdmitted);
            TEST_ASSERT_EQUAL_UINT32(model.retried, c.retried);
            TEST_ASSERT_TRUE(q.depth() <= kPayloadQueueDepth);
            if (model.s.policy == QueuePolicy::STORE_AND_FORWARD)
                TEST_ASSERT_EQUAL_UINT(q.depth(), store.records.size());
            assertAccounting(q);
        }
    }
}

// ---------------------------------------------------------------- filter

void record_filter_detects_duplicates_across_the_sequence_wrap() {
    RecordFilter f;
    const uint16_t start = 65530;
    for (uint32_t i = 0; i < 12; ++i) {
        const uint16_t seq = uint16_t(start + i);
        TEST_ASSERT_EQUAL_INT(int(RecordFilter::Verdict::NEW), int(f.check(3, 77, seq)));
        f.accept(3, 77, seq);
        TEST_ASSERT_EQUAL_INT(int(RecordFilter::Verdict::DUPLICATE), int(f.check(3, 77, seq)));
    }
    // 65535 and 0 sit on both sides of the wrap; both stay known.
    TEST_ASSERT_EQUAL_INT(int(RecordFilter::Verdict::DUPLICATE), int(f.check(3, 77, 65535)));
    TEST_ASSERT_EQUAL_INT(int(RecordFilter::Verdict::DUPLICATE), int(f.check(3, 77, 0)));
    TEST_ASSERT_EQUAL_INT(int(RecordFilter::Verdict::NEW), int(f.check(3, 77, 6)));
    TEST_ASSERT_EQUAL_INT(int(RecordFilter::Verdict::NEW), int(f.check(3, 77, uint16_t(5 - kRecordWindow))));
    TEST_ASSERT_EQUAL_INT(int(RecordFilter::Verdict::NEW), int(f.check(4, 77, 0)));  // Other Client.
}

void queue_head_recovers_after_half_a_sequence_range_is_skipped() {
    for (const auto policy : {QueuePolicy::STORE_AND_FORWARD, QueuePolicy::LATEST_VALUE, QueuePolicy::ORDERED}) {
        const bool durable = policy == QueuePolicy::STORE_AND_FORWARD;
        const auto overflow = policy == QueuePolicy::ORDERED ? OverflowRule::DROP_OLDEST : OverflowRule::REJECT_NEW;
        PayloadQueue queue;
        MemoryRecordStore store;
        PayloadPort port;
        RecordFilter filter;
        constexpr uint32_t stream = 9;
        TEST_ASSERT_TRUE(queue.begin(settings(policy, 1, overflow, 8, true), 32, stream, durable ? &store : nullptr));
        TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(submitByte(queue, 1)));
        queue.serviceSpan(port, 0, true);
        TEST_ASSERT_EQUAL_UINT16(0, get16(candidate(port).bytes + 4));
        filter.accept(0, stream, 0);
        if (!durable) {
            attempt(port, PayloadResult::ACCEPTED);
            queue.serviceSpan(port, 0, true);
        }
        for (uint32_t sequence = 1; sequence < 32768; ++sequence) {
            if (durable) queue.skipSample();
            else TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(submitByte(queue, 2)));
        }
        if (durable) {
            attempt(port, PayloadResult::ACCEPTED);
            queue.serviceSpan(port, 0, true);
        }
        TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(submitByte(queue, 3)));
        queue.serviceSpan(port, 0, true);
        const auto head = get16(candidate(port).bytes + 4);
        TEST_ASSERT_EQUAL_UINT16(durable ? RecordNumbers::kMaxSkipped + 1 : 32768, head);
        TEST_ASSERT_EQUAL_INT(int(RecordFilter::Verdict::NEW), int(filter.check(0, stream, head)));
        filter.accept(0, stream, head);
        TEST_ASSERT_EQUAL_INT(int(RecordFilter::Verdict::DUPLICATE), int(filter.check(0, stream, head)));
    }
}

void record_filter_forgets_a_record_sooner_when_numbers_have_gaps() {
    // Refused samples leave gaps. SCHEDULED_LINK.md gives these limits.
    const unsigned cases[][2] = {{1, 256}, {8, 32}, {32, 8}, {64, 4}, {200, 4}};
    for (const auto& c : cases) {
        RecordFilter filter;
        filter.accept(0, 1, 0);
        unsigned newer = 0;
        while (filter.check(0, 1, 0) == RecordFilter::Verdict::DUPLICATE && newer < 1000) {
            ++newer;
            filter.accept(0, 1, uint16_t(newer * c[0]));
        }
        TEST_ASSERT_EQUAL_UINT(c[1], newer);
    }
}

void record_filter_accepts_backfill_without_moving_the_window() {
    RecordFilter filter;
    filter.accept(0, 1, 100);
    filter.accept(0, 2, 999);
    filter.accept(0, 1, 37);
    TEST_ASSERT_EQUAL_INT(int(RecordFilter::Verdict::DUPLICATE), int(filter.check(0, 1, 37)));
    filter.accept(0, 1, 36);
    TEST_ASSERT_EQUAL_INT(int(RecordFilter::Verdict::DUPLICATE), int(filter.check(0, 1, 36)));
    TEST_ASSERT_EQUAL_INT(int(RecordFilter::Verdict::NEW), int(filter.check(0, 1, 35)));
    TEST_ASSERT_EQUAL_INT(int(RecordFilter::Verdict::DUPLICATE), int(filter.check(0, 1, 100)));
    filter.accept(0, 1, 32768);
    TEST_ASSERT_EQUAL_INT(int(RecordFilter::Verdict::DUPLICATE), int(filter.check(0, 1, 32768)));
    TEST_ASSERT_EQUAL_INT(int(RecordFilter::Verdict::DUPLICATE), int(filter.check(0, 2, 999)));
}

// After an outage the newest record comes first and is far ahead of the records that waited.
void records_of_an_outage_arrive_once() {
    RecordFilter filter;
    filter.accept(0, 1, 9);
    filter.accept(0, 1, 10);
    filter.accept(0, 1, 2000);
    TEST_ASSERT_EQUAL_INT(int(RecordFilter::Verdict::DUPLICATE), int(filter.check(0, 1, 10)));
    for (uint16_t sequence = 11; sequence < 18; ++sequence) {
        TEST_ASSERT_EQUAL_INT(int(RecordFilter::Verdict::NEW), int(filter.check(0, 1, sequence)));
        filter.accept(0, 1, sequence);
        TEST_ASSERT_EQUAL_INT(int(RecordFilter::Verdict::DUPLICATE), int(filter.check(0, 1, sequence)));
    }
    TEST_ASSERT_EQUAL_INT(int(RecordFilter::Verdict::DUPLICATE), int(filter.check(0, 1, 2000)));
    TEST_ASSERT_EQUAL_INT(int(RecordFilter::Verdict::NEW), int(filter.check(0, 2, 11)));
}

// The Client can hold accepted records whose ACK was lost while it refuses 57 to 62 samples (ERR-234).
void a_new_record_shifts_no_accepted_record_out() {
    for (uint16_t gap = 1; gap < 80; ++gap) {
        RecordFilter filter;
        for (uint16_t sequence = 1; sequence < 9; ++sequence) filter.accept(0, 1, sequence);
        filter.accept(0, 1, uint16_t(8 + gap));
        for (uint16_t sequence = 1; sequence < 9; ++sequence)
            TEST_ASSERT_EQUAL_INT(int(RecordFilter::Verdict::DUPLICATE), int(filter.check(0, 1, sequence)));
        TEST_ASSERT_EQUAL_INT(int(RecordFilter::Verdict::DUPLICATE), int(filter.check(0, 1, uint16_t(8 + gap))));
        for (uint16_t sequence = 9; sequence < 8 + gap; ++sequence)
            TEST_ASSERT_EQUAL_INT(int(RecordFilter::Verdict::NEW), int(filter.check(0, 1, sequence)));
    }
}

void span_queue_removes_every_acked_record_with_one_write() {
    PayloadQueue queue;
    MemoryRecordStore store;
    PayloadPort port;
    TEST_ASSERT_TRUE(queue.begin(settings(QueuePolicy::STORE_AND_FORWARD, 4, OverflowRule::REJECT_NEW, 0, true),
                                 32, 71, &store));
    queue.serviceSpan(port, 0, false);
    for (const auto value : {11, 22, 33})
        TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(submitByte(queue, uint8_t(value))));
    const auto newest = PayloadPortTestAccess::candidate(port);
    TEST_ASSERT_EQUAL_UINT8(33, newest.bytes[kRecordHeaderBytes]);
    TEST_ASSERT_TRUE(newest.backlog);
    PayloadPortTestAccess::start(port, newest.token);
    const auto oldest = PayloadPortTestAccess::candidate(port);
    TEST_ASSERT_EQUAL_UINT8(11, oldest.bytes[kRecordHeaderBytes]);
    PayloadPortTestAccess::start(port, oldest.token);
    const auto second = PayloadPortTestAccess::candidate(port);
    TEST_ASSERT_EQUAL_UINT8(22, second.bytes[kRecordHeaderBytes]);
    TEST_ASSERT_FALSE(second.backlog);
    PayloadPortTestAccess::start(port, second.token);
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(submitByte(queue, 44)));
    const auto later = PayloadPortTestAccess::candidate(port);
    TEST_ASSERT_EQUAL_UINT8(44, later.bytes[kRecordHeaderBytes]);
    PayloadPortTestAccess::start(port, later.token);
    TEST_ASSERT_FALSE(bool(PayloadPortTestAccess::candidate(port)));
    PayloadPortTestAccess::end(port, second.token, PayloadResult::ACCEPTED);
    PayloadPortTestAccess::end(port, newest.token, PayloadResult::ACCEPTED);
    PayloadPortTestAccess::end(port, later.token, PayloadResult::ACCEPTED);
    queue.serviceSpan(port, 1, true);
    // The oldest still waits for its ACK. The records behind it leave the store in one write.
    TEST_ASSERT_EQUAL_UINT8(1, queue.depth());
    TEST_ASSERT_EQUAL_UINT(1, store.pops);
    TEST_ASSERT_EQUAL_UINT16(0, store.records.front().sequence);
    for (const auto value : {55, 66, 77})
        TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(submitByte(queue, uint8_t(value))));
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUE_FULL), int(submitByte(queue, 88)));
    PayloadPortTestAccess::end(port, oldest.token, PayloadResult::ACCEPTED);
    queue.serviceSpan(port, 2, false);
    TEST_ASSERT_EQUAL_UINT8(4, queue.depth());
    // The next record takes the place of the settled one, again with one write.
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(submitByte(queue, 88)));
    TEST_ASSERT_EQUAL_UINT8(4, queue.depth());
    TEST_ASSERT_EQUAL_UINT(4, store.records.size());
    TEST_ASSERT_EQUAL_UINT8(88, store.records.back().bytes[kRecordHeaderBytes]);
    TEST_ASSERT_EQUAL_UINT32(4, queue.counters().delivered);
    assertAccounting(queue);
}

void record_filter_keeps_the_previous_stream_after_a_client_restart() {
    RecordFilter f;
    f.accept(0, 10, 1);
    f.accept(0, 10, 2);
    f.accept(0, 20, 0);  // The Client restarted with stream 20.
    TEST_ASSERT_EQUAL_INT(int(RecordFilter::Verdict::DUPLICATE), int(f.check(0, 10, 2)));
    TEST_ASSERT_EQUAL_INT(int(RecordFilter::Verdict::DUPLICATE), int(f.check(0, 20, 0)));
    f.accept(0, 20, 500);  // A run of refused records lies between.
    f.accept(0, 30, 0);    // A second restart. Record 2 of the first stream still waits for its ACK.
    TEST_ASSERT_EQUAL_INT(int(RecordFilter::Verdict::DUPLICATE), int(f.check(0, 10, 2)));
    TEST_ASSERT_EQUAL_INT(int(RecordFilter::Verdict::DUPLICATE), int(f.check(0, 20, 0)));
    f.accept(0, 40, 0);    // The run used longest ago goes.
    TEST_ASSERT_EQUAL_INT(int(RecordFilter::Verdict::NEW), int(f.check(0, 10, 2)));
    TEST_ASSERT_EQUAL_INT(int(RecordFilter::Verdict::DUPLICATE), int(f.check(0, 20, 0)));
    f.clear();  // A Gateway reset forgets everything; the durable sink must judge then.
    TEST_ASSERT_EQUAL_INT(int(RecordFilter::Verdict::NEW), int(f.check(0, 30, 0)));
    TEST_ASSERT_EQUAL_INT(int(RecordFilter::Verdict::STALE), int(f.check(0, 0, 0)));
    TEST_ASSERT_EQUAL_INT(int(RecordFilter::Verdict::STALE), int(f.check(kPopulationLimit, 5, 0)));
}

void a_repeat_keeps_its_record_in_the_filter() {
    App app;
    RecordSink sink(1, App::sink, &app);
    uint8_t bytes[7]{};
    const auto offer = [&](uint32_t stream) {
        put32(bytes, stream);
        put16(bytes + 4, 0);
        return RecordSink::deliver(&sink, {2, 1, 1, 1, 1, bytes, sizeof(bytes)});
    };
    TEST_ASSERT_EQUAL_INT(int(SinkResult::ACCEPTED), int(offer(10)));
    // The Client starts again and again. The ACK of its record of stream 10 gets lost each time.
    for (uint32_t stream = 20; stream <= 80; stream += 10) {
        TEST_ASSERT_EQUAL_INT(int(SinkResult::ACCEPTED), int(offer(stream)));
        TEST_ASSERT_EQUAL_INT(int(SinkResult::DUPLICATE), int(offer(10)));
    }
    TEST_ASSERT_EQUAL_UINT32(8, sink.counters().delivered);
}

// Two windows of a stream can cover one number. A repeat belongs to the one that has it.
void a_repeat_is_not_written_into_a_second_window() {
    RecordFilter f;
    f.accept(0, 1, 1);
    f.accept(0, 1, 10);
    f.accept(0, 1, 70);  // Would push number 1 out, so it takes a window of its own, which covers number 10 too.
    TEST_ASSERT_EQUAL_INT(int(RecordFilter::Verdict::DUPLICATE), int(f.check(0, 1, 10)));
    f.accept(0, 1, 10);
    for (uint32_t stream = 2; stream <= 4; ++stream) f.accept(0, stream, 0);
    TEST_ASSERT_EQUAL_INT(int(RecordFilter::Verdict::DUPLICATE), int(f.check(0, 1, 10)));
    TEST_ASSERT_EQUAL_INT(int(RecordFilter::Verdict::DUPLICATE), int(f.check(0, 1, 1)));
}

void record_sink_strips_the_header_and_delivers_once() {
    App app;
    RecordSink sink(1, App::sink, &app);
    uint8_t bytes[10];
    put32(bytes, 55);
    put16(bytes + 4, 9);
    std::memcpy(bytes + 6, "abcd", 4);
    const PayloadDelivery packet{2, 1, 1, 1, 1, bytes, sizeof(bytes)};
    TEST_ASSERT_EQUAL_INT(int(SinkResult::ACCEPTED), int(RecordSink::deliver(&sink, packet)));
    TEST_ASSERT_EQUAL_INT(int(SinkResult::DUPLICATE), int(RecordSink::deliver(&sink, packet)));
    TEST_ASSERT_EQUAL_UINT(1, app.payloads.size());
    TEST_ASSERT_EQUAL_UINT(4, app.payloads[0].size());
    TEST_ASSERT_EQUAL_MEMORY("abcd", app.payloads[0].data(), 4);
    TEST_ASSERT_TRUE(app.meta[0].record);
    TEST_ASSERT_EQUAL_UINT32(55, app.meta[0].recordStream);
    TEST_ASSERT_EQUAL_UINT16(9, app.meta[0].recordSequence);
    TEST_ASSERT_EQUAL_UINT32(1, sink.counters().duplicates);
    // A refused record is not remembered, so its retry reaches the application.
    app.answer = SinkResult::REFUSED;
    put16(bytes + 4, 10);
    TEST_ASSERT_EQUAL_INT(int(SinkResult::REFUSED), int(RecordSink::deliver(&sink, packet)));
    app.answer = SinkResult::PERSISTED;
    TEST_ASSERT_EQUAL_INT(int(SinkResult::PERSISTED), int(RecordSink::deliver(&sink, packet)));
    TEST_ASSERT_EQUAL_UINT32(1, sink.counters().persisted);
    // Short, stream 0 and unregistered sources are malformed.
    const PayloadDelivery shortPacket{2, 1, 1, 1, 1, bytes, 5};
    TEST_ASSERT_EQUAL_INT(int(SinkResult::REFUSED), int(RecordSink::deliver(&sink, shortPacket)));
    put32(bytes, 0);
    TEST_ASSERT_EQUAL_INT(int(SinkResult::REFUSED), int(RecordSink::deliver(&sink, packet)));
    const PayloadDelivery gatewaySource{1, 1, 1, 1, 1, bytes, sizeof(bytes)};
    TEST_ASSERT_EQUAL_INT(int(SinkResult::REFUSED), int(RecordSink::deliver(&sink, gatewaySource)));
    TEST_ASSERT_EQUAL_UINT32(3, sink.counters().malformed);
}

// ---------------------------------------------------------------- end to end

struct Recorded {
    App app;
    RecordSink records{1, App::sink, &app};
};

// The Client misses every ACK bitmap of its first exchange, so its first
// outcome is UNKNOWN although the Gateway application accepted the sample.
void runLostAckExchange(LinkPair& net, PayloadQueue& queue, bool& lose) {
    net.client().queue = &queue;
    uint8_t sample[8] = {0x42, 1, 2, 3, 4, 5, 6, 7};
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(queue.submit(sample, sizeof(sample))));
    lose = true;
    for (unsigned i = 0; i < 20 && !net.ackBeacon(); ++i) net.runFrames(1);
    net.runUntil(net.now + 2000000);
    lose = false;
    for (unsigned i = 0; i < 20 && !queue.counters().retried; ++i) net.runFrames(1);
    TEST_ASSERT_EQUAL_UINT32(1, queue.counters().retried);
    lose = false;
    for (unsigned i = 0; i < 6 && !queue.counters().delivered; ++i) net.runFrames(1);
    TEST_ASSERT_EQUAL_UINT32(1, queue.counters().delivered);
}

void missed_beacons_keep_the_latest_sample_for_a_later_turn() {
    for (auto rule : {ScheduleMode::ROTATION, ScheduleMode::ADAPTIVE}) {
        App app;
        constexpr unsigned population = 8;
        LinkPair net(1, App::sink, &app, population, nullptr, rule);
        PayloadQueue queue;
        TEST_ASSERT_TRUE(queue.begin(settings(QueuePolicy::LATEST_VALUE, 1), 32, 1));
        net.client().queue = &queue;
        unsigned missed = 0;
        net.drop = [&](MessageType type, size_t, size_t to, uint64_t) {
            if (type != MessageType::BEACON || to != 1) return false;
            ++missed;
            return true;
        };
        TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(submitByte(queue, 1)));
        net.runFrames(population);
        TEST_ASSERT_TRUE(missed > 0);
        TEST_ASSERT_TRUE(app.payloads.empty());
        TEST_ASSERT_EQUAL_UINT(1, queue.depth());
        TEST_ASSERT_EQUAL_UINT32(0, queue.counters().retried);
        TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(submitByte(queue, 2)));
        net.drop = nullptr;
        net.runFrames(3 * population);
        TEST_ASSERT_EQUAL_UINT(1, app.payloads.size());
        TEST_ASSERT_EQUAL_UINT8(2, app.payloads.front().front());
        TEST_ASSERT_EQUAL_UINT32(1, queue.counters().superseded);
        TEST_ASSERT_EQUAL_UINT32(1, queue.counters().delivered);
        assertAccounting(queue);
    }
}

void lost_ack_resend_reaches_the_application_once() {
    Recorded gw;
    bool lose = false;
    LinkPair net(1, RecordSink::deliver, &gw.records);
    net.drop = [&](MessageType type, size_t, size_t to, uint64_t) {
        return lose && to == 1 && type == MessageType::BEACON && net.ackBeacon();
    };
    PayloadQueue queue;
    TEST_ASSERT_TRUE(queue.begin(settings(QueuePolicy::ORDERED, 4, OverflowRule::REJECT_NEW, 8, true), 32, 0x1234));
    runLostAckExchange(net, queue, lose);
    TEST_ASSERT_EQUAL_UINT(1, gw.app.payloads.size());
    TEST_ASSERT_EQUAL_UINT32(1, gw.records.counters().duplicates);
    TEST_ASSERT_EQUAL_UINT32(1, net.gateway().link->telemetry().recordDuplicates);
}

void discarded_flash_record_leaves_the_queue_after_a_repeated_ack() {
    Recorded gw;
    gw.app.answer = SinkResult::DISCARDED;
    bool lose = false;
    LinkPair net(1, RecordSink::deliver, &gw.records);
    bool loggedDiscard = false;
    net.serialCapture = [&](size_t node, const std::string& bytes) {
        if (node == 0 && bytes.find("event=V11_DATA_RX,result=application_discarded") != std::string::npos)
            loggedDiscard = true;
    };
    net.drop = [&](MessageType type, size_t, size_t to, uint64_t) {
        return lose && to == 1 && type == MessageType::BEACON && net.ackBeacon();
    };
    MemoryDeliveryFlash flash;
    FlashRecordStore store(flash);
    TEST_ASSERT_TRUE(store.begin(1, 2, 1, 123));
    PayloadQueue queue;
    TEST_ASSERT_TRUE(queue.begin(settings(QueuePolicy::STORE_AND_FORWARD, 8, OverflowRule::REJECT_NEW, 0, true),
                                 32, 0x1234, &store));
    runLostAckExchange(net, queue, lose);
    TEST_ASSERT_EQUAL_UINT(0, store.depth());
    TEST_ASSERT_TRUE(loggedDiscard);
    TEST_ASSERT_EQUAL_UINT(1, gw.app.payloads.size());
    TEST_ASSERT_EQUAL_UINT32(1, gw.records.counters().discarded);
    TEST_ASSERT_EQUAL_UINT32(1, gw.records.counters().duplicates);
    TEST_ASSERT_EQUAL_UINT32(0, gw.records.counters().delivered);
    const auto t = net.gateway().link->telemetry();
    TEST_ASSERT_EQUAL_UINT32(1, t.discarded);
    TEST_ASSERT_EQUAL_UINT32(1, t.recordDuplicates);
    TEST_ASSERT_EQUAL_UINT32(0, t.accepted);
    TEST_ASSERT_EQUAL_UINT32(0, t.persisted);
    TEST_ASSERT_EQUAL_UINT32(0, t.refused);
    char line[kLogLineBytes];
    TEST_ASSERT_TRUE(formatDelivery(line, sizeof(line), t, true));
    TEST_ASSERT_NOT_NULL(std::strstr(line, "app_discarded=1"));

    gw.app.answer = SinkResult::ACCEPTED;
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(submitByte(queue, 0x43)));
    for (unsigned i = 0; i < 20 && queue.depth(); ++i) net.runFrames(1);
    TEST_ASSERT_EQUAL_UINT(0, store.depth());
    TEST_ASSERT_EQUAL_UINT32(1, net.gateway().link->telemetry().accepted);
}

// Without the record filter the same retry is a second application delivery.
// This is why the queue's retries need RecordSink (or an idempotent store).
void without_record_sink_a_resent_sample_is_delivered_twice() {
    App app;
    bool lose = false;
    LinkPair net(1, App::sink, &app);
    net.drop = [&](MessageType type, size_t, size_t to, uint64_t) {
        return lose && to == 1 && type == MessageType::BEACON && net.ackBeacon();
    };
    PayloadQueue queue;
    TEST_ASSERT_TRUE(queue.begin(settings(QueuePolicy::ORDERED, 4), 32, 0x1234));
    runLostAckExchange(net, queue, lose);
    TEST_ASSERT_EQUAL_UINT(2, app.payloads.size());
}

void single_sample_is_repeated_by_the_link_until_acknowledged() {
    Recorded gw;
    bool lose = true;
    LinkPair net(1, RecordSink::deliver, &gw.records, 0, nullptr, kScheduleMode);
    net.drop = [&](MessageType type, size_t, size_t to, uint64_t) {
        return lose && to == 1 && type == MessageType::BEACON && net.ackBeacon();
    };
    auto& port = *net.client().port;
    const uint8_t record[]{7, 0, 0, 0, 0, 0, 0x42};  // Stream 7, number 0.
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(port.submit(record, sizeof(record))));
    for (unsigned i = 0; i < 20 && port.result() == PayloadResult::NONE; ++i) net.runFrames(1);
    TEST_ASSERT_EQUAL_INT(int(PayloadResult::UNKNOWN), int(port.result()));
    // Not final: the sample still waits, and a second copy is refused.
    TEST_ASSERT_TRUE(port.pending());
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::BUSY), int(port.submit(record, sizeof(record))));
    lose = false;
    for (unsigned i = 0; i < 20 && port.pending(); ++i) net.runFrames(1);
    TEST_ASSERT_EQUAL_INT(int(PayloadResult::ACCEPTED), int(port.result()));
    TEST_ASSERT_TRUE(net.clientDataTx >= 2);
    TEST_ASSERT_EQUAL_UINT(1, gw.app.payloads.size());
}

void store_and_forward_record_is_delivered_once_across_a_client_reset() {
    Recorded gw;
    bool lose = false;
    LinkPair net(1, RecordSink::deliver, &gw.records, 0, nullptr, kScheduleMode);
    net.drop = [&](MessageType type, size_t, size_t to, uint64_t) {
        return lose && to == 1 && type == MessageType::BEACON && net.ackBeacon();
    };
    MemoryDeliveryFlash flash;
    FlashRecordStore store(flash);
    TEST_ASSERT_TRUE(store.begin(1, 2, 1, 123));
    auto qs = settings(QueuePolicy::STORE_AND_FORWARD, 4, OverflowRule::REJECT_NEW, 0, true);
    PayloadQueue queue;
    TEST_ASSERT_TRUE(queue.begin(qs, 32, 0xAAAA, &store));
    net.client().queue = &queue;
    uint8_t sample[8] = {0x42};
    queue.submit(sample, sizeof(sample));
    lose = true;
    for (unsigned i = 0; i < 20 && gw.app.payloads.empty(); ++i) net.runFrames(1);
    TEST_ASSERT_EQUAL_UINT(1, gw.app.payloads.size());
    TEST_ASSERT_EQUAL_UINT(1, store.depth());
    // The Client resets before it learns the outcome; the record is durable.
    net.restart(1);
    FlashRecordStore restored(flash);
    TEST_ASSERT_TRUE(restored.begin(1, 2, 1, 123));
    PayloadQueue rebooted;
    TEST_ASSERT_TRUE(rebooted.begin(qs, 32, 0xBBBB, &restored));
    TEST_ASSERT_EQUAL_UINT32(1, rebooted.counters().restored);
    net.client().queue = &rebooted;
    lose = false;
    for (unsigned i = 0; i < 8 && !rebooted.counters().delivered; ++i) net.runFrames(1);
    TEST_ASSERT_EQUAL_UINT32(1, rebooted.counters().delivered);
    TEST_ASSERT_EQUAL_UINT(0, restored.depth());
    FlashRecordStore afterAck(flash);
    TEST_ASSERT_TRUE(afterAck.begin(1, 2, 1, 123));
    TEST_ASSERT_EQUAL_UINT(0, afterAck.depth());
    TEST_ASSERT_EQUAL_UINT(1, gw.app.payloads.size());
    TEST_ASSERT_EQUAL_UINT32(1, gw.records.counters().duplicates);
}

void flash_commit_faults_recover_only_complete_snapshots() {
    // Test cut body, cut marker and a fully written marker whose driver
    // returned an error. Test append, the destructive pop path, and both in one write.
    for (const bool swap : {false, true}) for (const bool pop : {false, true}) {
        for (unsigned cut : {0u, 1u, 2u, 3u}) {
            MemoryDeliveryFlash flash;
            FlashRecordStore store(flash);
            TEST_ASSERT_TRUE(store.begin(1, 2, 1, 123));
            StoredRecord a, b;
            a.stream = b.stream = 99;
            b.sequence = 1;
            TEST_ASSERT_TRUE(store.append(a));
            if (pop) TEST_ASSERT_TRUE(store.append(b));
            flash.cutWrite = flash.writes + (cut == 0 ? 1 : 2);
            flash.writePrefix = cut == 0 ? 20 : cut == 3 ? 4 : cut;
            StoredRecord c;
            c.stream = 99;
            c.sequence = 2;
            const bool committed = swap ? store.update(1, &c) : pop ? store.popFront() : store.append(b);
            TEST_ASSERT_EQUAL(cut == 3, committed);
            FlashRecordStore rebooted(flash);
            TEST_ASSERT_TRUE(rebooted.begin(1, 2, 1, 123));
            StoredRecord records[2];
            if (swap) {
                TEST_ASSERT_EQUAL_UINT(pop ? 2 : 1, rebooted.load(records, 2));
                TEST_ASSERT_EQUAL_UINT16(!committed ? 0 : pop ? 1 : 2, records[0].sequence);
                if (pop) TEST_ASSERT_EQUAL_UINT16(committed ? 2 : 1, records[1].sequence);
                continue;
            }
            TEST_ASSERT_EQUAL_UINT(committed == pop ? 1 : 2, rebooted.load(records, 2));
            TEST_ASSERT_EQUAL_UINT16(pop && committed ? 1 : 0, records[0].sequence);
            if (committed != pop) TEST_ASSERT_EQUAL_UINT16(1, records[1].sequence);
        }
    }
}

// Power cut in the erase of the oldest snapshot (ERR-243). The flash can first program all bits to 0
// and then turns them to 1 in an unknown order. Stop after every byte, at every single bit and in random orders: the Client must keep
// exactly the accepted records, start again and accept the next one.
void a_cut_erase_never_blocks_or_changes_the_store() {
    constexpr unsigned sectors = kDeliverySize / kDeliverySectorSize;
    // The serial numbers of the old and the new snapshot differ by one ring. 128 carries into the next bits.
    for (const unsigned newest : {sectors + 6, 2 * sectors}) {
        MemoryDeliveryFlash full;
        {
            FlashRecordStore store(full);
            TEST_ASSERT_TRUE(store.begin(1, 2, 1, 123));
            StoredRecord record;
            record.stream = 99;
            for (unsigned i = 0; i < newest; ++i) {
                record.sequence = uint16_t(i);
                record.size = 3;
                record.bytes[0] = uint8_t(i);
                TEST_ASSERT_TRUE(store.update(store.depth() == 2 ? 1 : 0, &record));
            }
        }
        const size_t oldest = size_t(newest % sectors) * kDeliverySectorSize;
        size_t used = kDeliverySectorSize;
        while (full.bytes[oldest + used - 1] == 0xff) --used;
        std::vector<size_t> order(used * 8);
        for (size_t i = 0; i < order.size(); ++i) order[i] = i;
        std::mt19937 random(newest);
        for (size_t i = order.size(); i > 1; --i) std::swap(order[i - 1], order[random() % i]);

        MemoryDeliveryFlash flash;
        const auto check = [&](const std::function<void(uint8_t*)>& cut, unsigned model, size_t step) {
            char where[64];
            std::snprintf(where, sizeof(where), "newest %u, model %u, step %u", newest, model, unsigned(step));
            std::memcpy(flash.bytes.data(), full.bytes.data(), flash.bytes.size());
            StoredRecord next;
            next.stream = 99;
            next.sequence = uint16_t(newest);
            {
                FlashRecordStore store(flash);
                TEST_ASSERT_TRUE_MESSAGE(store.begin(1, 2, 1, 123), where);
                flash.cutErase = cut;
                TEST_ASSERT_FALSE_MESSAGE(store.update(1, &next), where);
                flash.cutErase = nullptr;
            }
            FlashRecordStore rebooted(flash);
            StoredRecord kept[kPayloadQueueDepth];
            TEST_ASSERT_TRUE_MESSAGE(rebooted.begin(1, 2, 1, 123), where);
            TEST_ASSERT_EQUAL_UINT_MESSAGE(2, rebooted.load(kept, kPayloadQueueDepth), where);
            TEST_ASSERT_EQUAL_UINT16_MESSAGE(newest - 2, kept[0].sequence, where);
            TEST_ASSERT_EQUAL_UINT16_MESSAGE(newest - 1, kept[1].sequence, where);
            TEST_ASSERT_EQUAL_HEX8_MESSAGE(uint8_t(newest - 1), kept[1].bytes[0], where);
            TEST_ASSERT_TRUE_MESSAGE(rebooted.update(1, &next), where);
            if (step % 8) return;
            FlashRecordStore later(flash);
            TEST_ASSERT_TRUE_MESSAGE(later.begin(1, 2, 1, 123), where);
            TEST_ASSERT_EQUAL_UINT_MESSAGE(2, later.load(kept, kPayloadQueueDepth), where);
            TEST_ASSERT_EQUAL_UINT16_MESSAGE(newest, kept[1].sequence, where);
        };
        for (size_t n = 0; n <= used; ++n) {
            check([n](uint8_t* sector) { std::memset(sector, 0xff, n); }, 0, n);
            check([n, used](uint8_t* sector) { std::memset(sector + used - n, 0xff, n); }, 1, n);
            check([n](uint8_t* sector) { std::memset(sector, 0, n); }, 2, n);
        }
        for (size_t n = 0; n < order.size(); ++n) {
            check([n](uint8_t* sector) { sector[n / 8] |= uint8_t(1u << (n % 8)); }, 3, n);
            if (n % 8) continue;
            check([&order, n](uint8_t* sector) {
                for (size_t i = 0; i <= n; ++i) sector[order[i] / 8] |= uint8_t(1u << (order[i] % 8));
            }, 4, n);
            check([&order, n](uint8_t* sector) {  // The same after all bits were programmed to 0.
                std::memset(sector, 0, order.size() / 8);
                for (size_t i = 0; i <= n; ++i) sector[order[i] / 8] |= uint8_t(1u << (order[i] % 8));
            }, 5, n);
        }
        // The power can also fail while the old commit word is cleared.
        for (size_t n = 0; n < 4; ++n) {
            flash.bytes = full.bytes;
            FlashRecordStore store(flash);
            TEST_ASSERT_TRUE(store.begin(1, 2, 1, 123));
            StoredRecord next;
            next.stream = 99;
            flash.cutWrite = flash.writes + 1;
            flash.writePrefix = n;
            TEST_ASSERT_FALSE(store.update(1, &next));
            flash.cutWrite = 0;
            FlashRecordStore rebooted(flash);
            TEST_ASSERT_TRUE(rebooted.begin(1, 2, 1, 123));
            TEST_ASSERT_EQUAL_UINT(2, rebooted.depth());
            TEST_ASSERT_TRUE(rebooted.update(1, &next));
        }
    }
}

// Bad sectors cost one failed call each and never a record, also with a restart after every commit and with a
// power cut beside them (ERR-252).
void a_bad_sector_is_stepped_over() {
    constexpr unsigned sectors = kDeliverySize / kDeliverySectorSize;
    const auto mask = [](unsigned first, unsigned count) {
        uint64_t bits = 0;
        for (unsigned i = 0; i < count; ++i) bits |= uint64_t(1) << ((first + i) % sectors);
        return bits;
    };
    for (const unsigned kind : {0u, 1u, 2u}) for (const unsigned first : {0u, 1u, 40u, 60u})
        for (const unsigned count : {1u, unsigned(kMaxSkippedSectors)}) for (const bool restarts : {false, true}) {
            char where[80];
            std::snprintf(where, sizeof(where), "kind %u, first %u, count %u, restarts %u", kind, first, count, restarts);
            MemoryDeliveryFlash flash;
            auto store = std::make_unique<FlashRecordStore>(flash);
            TEST_ASSERT_TRUE_MESSAGE(store->begin(1, 2, 1, 123), where);
            const auto fail = [&] { (kind == 0 ? flash.noErase : kind == 1 ? flash.dead : flash.stuck) = mask(first, count); };
            if (first < 2) fail();  // Bad from the factory, else after one turn of the ring.
            StoredRecord record;
            record.stream = 99;
            for (unsigned i = 0; i < 3 * sectors; ++i) {
                if (i == sectors) fail();
                record.sequence = uint16_t(i);
                unsigned tries = 0;
                while (!store->update(store->depth() == 2 ? 1 : 0, &record)) {
                    TEST_ASSERT_TRUE_MESSAGE(++tries <= count, where);
                    TEST_ASSERT_TRUE_MESSAGE(store->healthy(), where);
                }
                if (!restarts && i % 7) continue;
                if (i % 5 == 0) {  // Cut the power in the next erase.
                    flash.cutErase = [](uint8_t* sector) { std::memset(sector, 0xff, 9); };
                    TEST_ASSERT_FALSE_MESSAGE(store->update(1, nullptr), where);
                    flash.cutErase = nullptr;
                }
                FlashRecordStore rebooted(flash);
                StoredRecord kept[2];
                TEST_ASSERT_TRUE_MESSAGE(rebooted.begin(1, 2, 1, 123), where);
                TEST_ASSERT_EQUAL_UINT_MESSAGE(i ? 2 : 1, rebooted.load(kept, 2), where);
                TEST_ASSERT_EQUAL_UINT16_MESSAGE(i, kept[i ? 1 : 0].sequence, where);
                if (!restarts) continue;
                store = std::make_unique<FlashRecordStore>(flash);
                TEST_ASSERT_TRUE_MESSAGE(store->begin(1, 2, 1, 123), where);
            }
            if (!restarts) TEST_ASSERT_TRUE_MESSAGE(store->skippedSectors() >= count, where);
        }
}

// A fault of all sectors is no reason to give up: when it ends, the store goes on.
void a_passing_fault_of_the_flash_loses_nothing() {
    MemoryDeliveryFlash flash;
    FlashRecordStore store(flash);
    TEST_ASSERT_TRUE(store.begin(1, 2, 1, 123));
    StoredRecord record;
    record.stream = 99;
    TEST_ASSERT_TRUE(store.append(record));
    flash.dead = ~uint64_t(0);
    for (unsigned i = 0; i < 100; ++i) TEST_ASSERT_FALSE(store.append(record));
    TEST_ASSERT_EQUAL_UINT(100, store.skippedSectors());
    flash.dead = 0;
    record.sequence = 1;
    TEST_ASSERT_TRUE(store.append(record));
    FlashRecordStore rebooted(flash);
    TEST_ASSERT_TRUE(rebooted.begin(1, 2, 1, 123));
    TEST_ASSERT_EQUAL_UINT(2, rebooted.depth());
    // The change of the mode goes past bad sectors in one call, because a reboot follows.
    TEST_ASSERT_TRUE(rebooted.update(3, nullptr));
    flash.dead = uint64_t(0xff) << 3;
    TEST_ASSERT_TRUE(rebooted.setEnabled(false));
    FlashRecordStore off(flash);
    TEST_ASSERT_TRUE(off.begin(1, 2, 1, 123));
    TEST_ASSERT_FALSE(off.enabled());
}

// One damaged sector stops the store only if it holds the newest snapshot (ERR-253).
void a_damaged_old_sector_never_stops_the_store() {
    constexpr unsigned sectors = kDeliverySize / kDeliverySectorSize;
    constexpr size_t used = ((20 + kPayloadQueueDepth * (7 + multiclient::kMaxData) + 3) & ~size_t(3)) + 4;  // Up to the commit word.
    for (const unsigned newest : {5u, 100u, 2 * sectors}) for (const unsigned skipped : {0u, 1u, unsigned(kMaxSkippedSectors)}) {
        MemoryDeliveryFlash full;
        FlashRecordStore writer(full);
        TEST_ASSERT_TRUE(writer.begin(1, 2, 1, 123));
        StoredRecord record;
        record.stream = 99;
        const auto store = [&](unsigned i) {
            record.sequence = uint16_t(i);
            record.size = 3;
            return writer.update(writer.depth() == 2 ? 1 : 0, &record);
        };
        for (unsigned i = 0; i + 1 < newest; ++i) TEST_ASSERT_TRUE(store(i));
        // The sectors before the newest snapshot are dead and keep what they had.
        for (unsigned i = 0; i < skipped; ++i) full.dead |= uint64_t(1) << ((newest - 1 + i) % sectors);
        for (unsigned i = 0; i < skipped; ++i) TEST_ASSERT_FALSE(store(newest - 1));
        TEST_ASSERT_TRUE(store(newest - 1));
        full.dead = 0;
        const unsigned at = (newest - 1 + skipped) % sectors;
        MemoryDeliveryFlash flash;
        flash.bytes = full.bytes;
        const auto stride = [&](unsigned slot, size_t bit) {  // Each bit of the header where the newest one could be.
            return (slot + sectors - at) % sectors > kMaxSkippedSectors + 2 ? 151 : bit < 160 ? 1 : 509;
        };
        for (unsigned slot = 0; slot < sectors; ++slot) for (size_t bit = 0; bit < used * 8; bit += stride(slot, bit)) {
            const uint8_t* sector = full.bytes.data() + slot * kDeliverySectorSize;
            if (sector[0] != 0x41) break;  // Never used.
            char where[80];
            std::snprintf(where, sizeof(where), "newest %u, skipped %u, slot %u, bit %u", newest, skipped, slot, unsigned(bit));
            uint8_t* damaged = flash.bytes.data() + slot * kDeliverySectorSize;
            damaged[bit / 8] ^= uint8_t(1u << (bit % 8));
            FlashRecordStore reader(flash);
            const bool started = reader.begin(1, 2, 1, 123);
            std::memcpy(damaged, sector, kDeliverySectorSize);
            TEST_ASSERT_EQUAL_MESSAGE(slot != at, started, where);
            if (slot == at) continue;
            StoredRecord kept[2];
            TEST_ASSERT_EQUAL_UINT_MESSAGE(2, reader.load(kept, 2), where);
            TEST_ASSERT_EQUAL_UINT16_MESSAGE(newest - 1, kept[1].sequence, where);
        }
        // All old sectors at once, and starts at each place of the ring after it.
        for (unsigned slot = 0; slot < sectors; ++slot) if (slot != at) full.bytes[slot * kDeliverySectorSize + 7] ^= 0x40;
        for (unsigned i = 0; i < 2 * sectors; ++i) {
            FlashRecordStore reader(full);
            if (skipped) break;
            TEST_ASSERT_TRUE(reader.begin(1, 2, 1, 123));
            TEST_ASSERT_EQUAL_UINT(2, reader.depth());
            record.sequence = uint16_t(newest + i);
            TEST_ASSERT_TRUE(reader.update(1, &record));
        }
    }
}

void flash_reuse_and_mode_preserve_identity() {
    MemoryDeliveryFlash flash;
    FlashRecordStore store(flash);
    TEST_ASSERT_TRUE(store.begin(1, 2, 1, 123));
    TEST_ASSERT_TRUE(store.enabled());
    TEST_ASSERT_EQUAL_UINT(0, flash.erases);
    StoredRecord record;
    record.stream = 11;
    for (unsigned i = 0; i < kDeliverySize / kDeliverySectorSize; ++i) {
        TEST_ASSERT_TRUE(store.append(record));
        TEST_ASSERT_FALSE(store.setEnabled(false));
        TEST_ASSERT_TRUE(store.popFront());
    }
    flash.erasePrefix = 24;
    TEST_ASSERT_FALSE(store.append(record));
    FlashRecordStore afterCut(flash);
    TEST_ASSERT_TRUE(afterCut.begin(1, 2, 1, 123));
    TEST_ASSERT_EQUAL_UINT(0, afterCut.depth());
    flash.erasePrefix = kDeliverySectorSize;
    TEST_ASSERT_TRUE(afterCut.setEnabled(false));
    FlashRecordStore off(flash);
    TEST_ASSERT_TRUE(off.begin(1, 2, 1, 123));
    TEST_ASSERT_FALSE(off.enabled());
    TEST_ASSERT_FALSE(off.append(record));
    TEST_ASSERT_TRUE(off.setEnabled(true));
    TEST_ASSERT_TRUE(off.append(record));
    FlashRecordStore wrongScope(flash);
    TEST_ASSERT_FALSE(wrongScope.begin(1, 2, 1, 124));
    TEST_ASSERT_TRUE(off.popFront());
}

// The store holds as many records as the queue. It refuses one more and a change of a record that it does not have, and
// a refusal changes nothing, also after a restart.
void a_full_flash_store_survives_a_restart_and_refuses_more() {
    MemoryDeliveryFlash flash;
    FlashRecordStore store(flash);
    TEST_ASSERT_TRUE(store.begin(1, 2, 1, 123));
    const auto holds = [](FlashRecordStore& from, std::initializer_list<uint16_t> sequences) {
        StoredRecord records[kPayloadQueueDepth + 1]{};
        TEST_ASSERT_EQUAL_UINT(sequences.size(), from.load(records, kPayloadQueueDepth + 1));
        unsigned i = 0;
        for (const auto sequence : sequences) TEST_ASSERT_EQUAL_UINT16(sequence, records[i++].sequence);
    };
    StoredRecord record;
    record.stream = 99;
    record.size = multiclient::kMaxData;
    for (record.sequence = 0; record.sequence < kPayloadQueueDepth; ++record.sequence) {
        TEST_ASSERT_FALSE(store.update(uint8_t(1u << record.sequence), &record));  // No such record yet.
        TEST_ASSERT_TRUE(store.append(record));
    }
    TEST_ASSERT_FALSE(store.append(record));
    holds(store, {0, 1, 2, 3, 4, 5, 6, 7});
    FlashRecordStore full(flash);
    TEST_ASSERT_TRUE(full.begin(1, 2, 1, 123));
    holds(full, {0, 1, 2, 3, 4, 5, 6, 7});
    TEST_ASSERT_FALSE(full.append(record));
    TEST_ASSERT_TRUE(full.update(0x24, &record));  // Two acknowledged records leave in the write of a new one.
    holds(full, {0, 1, 3, 4, 6, 7, 8});
    TEST_ASSERT_FALSE(full.update(0x80, nullptr));
    FlashRecordStore later(flash);
    TEST_ASSERT_TRUE(later.begin(1, 2, 1, 123));
    holds(later, {0, 1, 3, 4, 6, 7, 8});
}

void flash_unreadable_commit_blocks_further_mutation() {
    MemoryDeliveryFlash flash;
    FlashRecordStore store(flash);
    TEST_ASSERT_TRUE(store.begin(1, 2, 1, 123));
    StoredRecord record;
    record.stream = 9;
    flash.readFailAfterWrite = 2;
    TEST_ASSERT_FALSE(store.append(record));
    TEST_ASSERT_FALSE(store.healthy());
    TEST_ASSERT_FALSE(store.append(record));
    TEST_ASSERT_EQUAL_UINT(1, flash.erases);
    flash.readFailAfterWrite = 0;
    FlashRecordStore rebooted(flash);
    TEST_ASSERT_TRUE(rebooted.begin(1, 2, 1, 123));
    TEST_ASSERT_EQUAL_UINT(1, rebooted.depth());
}

// One failed read after the commit word leaves open if the snapshot counts. The store must not stay closed for it (ERR-272).
void an_unreadable_commit_is_settled_when_the_flash_reads_again() {
    for (const unsigned before : {0u, 1u, 62u, 63u, 64u, 200u}) for (const bool removal : {false, true}) {
        MemoryDeliveryFlash flash;
        FlashRecordStore store(flash);
        TEST_ASSERT_TRUE(store.begin(1, 2, 1, 123));
        StoredRecord record;
        record.stream = 9;
        record.sequence = 1;
        TEST_ASSERT_TRUE(store.append(record));
        for (unsigned i = 0; i < before; ++i) TEST_ASSERT_TRUE(store.update(1, &record));
        record.sequence = 2;
        const auto change = [&] { return removal ? store.popFront() : store.append(record); };
        // A sector that was used before also gets one write that retires its old commit word.
        flash.readFailAfterWrite = flash.writes + (before >= 63 ? 3 : 2);
        TEST_ASSERT_FALSE(change());
        TEST_ASSERT_FALSE(store.healthy());
        TEST_ASSERT_FALSE(change());  // Still unreadable.
        flash.readFailAfterWrite = 0;
        TEST_ASSERT_TRUE(change());
        TEST_ASSERT_TRUE(store.healthy());
        TEST_ASSERT_EQUAL_UINT(1, store.skippedSectors());
        TEST_ASSERT_EQUAL_UINT(removal ? 0 : 2, store.depth());
        FlashRecordStore rebooted(flash);
        TEST_ASSERT_TRUE(rebooted.begin(1, 2, 1, 123));
        TEST_ASSERT_EQUAL_UINT(removal ? 0 : 2, rebooted.depth());
        record.sequence = 3;
        TEST_ASSERT_TRUE(rebooted.append(record));
    }
}

// Passes everything on and lets a test spoil the reads.
class SpoiledReads final : public DeliveryFlash {
public:
    explicit SpoiledReads(DeliveryFlash& flash) : flash_(flash) {}
    unsigned reads = 0, failFrom = 0, failures = 0;  // The first read is number 1.
    uint32_t wrongSector = UINT32_MAX, wrongBits = 0;
    size_t wrongWordFromEnd = 4;  // By default, spoil the commit word of one read.
    bool open() override { return flash_.open(); }
    bool erase(uint32_t at) override { return flash_.erase(at); }
    bool write(uint32_t at, const uint8_t* data, size_t size) override { return flash_.write(at, data, size); }
    bool read(uint32_t at, uint8_t* data, size_t size) override {
        ++reads;
        if (failFrom && reads >= failFrom && reads < failFrom + failures) return false;
        if (!flash_.read(at, data, size)) return false;
        if (at == wrongSector * kDeliverySectorSize && wrongBits) {
            auto* word = data + size - wrongWordFromEnd;
            put32(word, get32(word) ^ wrongBits);
            wrongBits = 0;
        }
        return true;
    }
private:
    DeliveryFlash& flash_;
};

// One bad read at the start must neither keep the radio off nor hide the newest snapshot (ERR-271).
void a_bad_read_at_the_start_is_tried_again() {
    for (const unsigned changes : {1u, 2u, 63u, 64u, 65u, 200u}) {
        MemoryDeliveryFlash flash;
        StoredRecord record, loaded;
        record.stream = 9;
        record.sequence = 1;
        {
            FlashRecordStore store(flash);
            TEST_ASSERT_TRUE(store.begin(1, 2, 1, 123));
            TEST_ASSERT_TRUE(store.append(record));
            for (record.sequence = 2; record.sequence <= changes; ++record.sequence) TEST_ASSERT_TRUE(store.update(1, &record));
        }
        const auto starts = [&](SpoiledReads& spoiled) {
            FlashRecordStore store(spoiled);
            return store.begin(1, 2, 1, 123) && store.load(&loaded, 1) == 1 && loaded.sequence == changes;
        };
        for (unsigned bit = 0; bit < 32; ++bit) {
            SpoiledReads spoiled(flash);
            spoiled.wrongSector = (changes - 1) % 64;
            spoiled.wrongBits = 1u << bit;
            TEST_ASSERT_TRUE(starts(spoiled));
        }
        SpoiledReads clean(flash);
        TEST_ASSERT_TRUE(starts(clean));
        TEST_ASSERT_EQUAL_UINT(65, clean.reads);
        for (unsigned at = 1; at <= clean.reads; ++at) for (const unsigned failures : {1u, 2u, 3u}) {
            SpoiledReads spoiled(flash);
            spoiled.failFrom = at;
            spoiled.failures = failures;
            TEST_ASSERT_EQUAL(failures < 3, starts(spoiled));
        }
    }
}

void a_bad_checksum_read_does_not_hide_the_newest_snapshot() {
    for (const unsigned snapshots : {1u, 2u}) {
        MemoryDeliveryFlash flash;
        FlashRecordStore store(flash);
        TEST_ASSERT_TRUE(store.begin(1, 2, 1, 123));
        StoredRecord record;
        record.stream = 9;
        record.size = 1;
        for (unsigned i = 1; i <= snapshots; ++i) {
            record.sequence = uint16_t(i);
            record.bytes[0] = uint8_t(i);
            TEST_ASSERT_TRUE(i == 1 ? store.append(record) : store.update(1, &record));
        }

        SpoiledReads spoiled(flash);
        spoiled.wrongSector = snapshots - 1;
        spoiled.wrongBits = 1;
        spoiled.wrongWordFromEnd = 8;  // The checksum immediately precedes the commit word.
        FlashRecordStore rebooted(spoiled);
        TEST_ASSERT_TRUE(rebooted.begin(1, 2, 1, 123));

        StoredRecord loaded;
        TEST_ASSERT_EQUAL_UINT(1, rebooted.load(&loaded, 1));
        TEST_ASSERT_EQUAL_UINT16(record.sequence, loaded.sequence);
        TEST_ASSERT_EQUAL_UINT8(record.bytes[0], loaded.bytes[0]);
    }
}

// A cut in the write of the commit word leaves valid contents and a mixed word. The caller heard of no success,
// so the snapshot before it stays the newest one.
void a_cut_commit_word_is_not_taken_for_a_wrong_read() {
    for (const size_t prefix : {1u, 2u, 3u}) {
        MemoryDeliveryFlash flash;
        FlashRecordStore store(flash);
        TEST_ASSERT_TRUE(store.begin(1, 2, 1, 123));
        StoredRecord record;
        record.stream = 9;
        record.sequence = 1;
        TEST_ASSERT_TRUE(store.append(record));
        record.sequence = 2;
        flash.cutWrite = flash.writes + 2;
        flash.writePrefix = prefix;
        TEST_ASSERT_FALSE(store.append(record));
        FlashRecordStore rebooted(flash);
        TEST_ASSERT_TRUE(rebooted.begin(1, 2, 1, 123));
        TEST_ASSERT_EQUAL_UINT(1, rebooted.depth());
    }
}

void durable_head_survives_peer_refusal() {
    MemoryDeliveryFlash flash;
    FlashRecordStore store(flash);
    TEST_ASSERT_TRUE(store.begin(1, 2, 1, 123));
    PayloadQueue queue;
    auto config = settings(QueuePolicy::STORE_AND_FORWARD, 2, OverflowRule::REJECT_NEW, 0, true);
    config.retainNotAdmitted = true;
    TEST_ASSERT_TRUE(queue.begin(config, 32, 19, &store));
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(submitByte(queue, 10)));
    PayloadPort port;
    queue.serviceSpan(port, 0, true);
    for (unsigned i = 0; i <= UINT8_MAX; ++i) {
        attempt(port, PayloadResult::NOT_ADMITTED);
        queue.serviceSpan(port, 0, true);
        TEST_ASSERT_EQUAL_UINT(1, store.depth());
    }
    TEST_ASSERT_EQUAL_UINT8(UINT8_MAX, queue.headAttempts());
    attempt(port, PayloadResult::ACCEPTED);
    queue.serviceSpan(port, 0, true);
    TEST_ASSERT_EQUAL_UINT(0, store.depth());
}

void record_sink_refuses_unframed_data() {
    Recorded gw;
    LinkPair net(1, RecordSink::deliver, &gw.records);
    const uint8_t sample = 11;
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(net.client().port->submit(&sample, 1)));
    net.runFrames(6);
    TEST_ASSERT_GREATER_THAN_UINT(0, net.clientDataTx);
    TEST_ASSERT_TRUE(gw.app.payloads.empty());
    TEST_ASSERT_TRUE(net.client().port->pending());
    TEST_ASSERT_GREATER_THAN_UINT(0, gw.records.counters().malformed);
}
// Host-only resource figures for docs/en/OPERATIONS.md#resource-analysis:
// object sizes on this host and host time per operation. Neither is an
// ESP32-S3 value. The bound checked here is the fixed work per call.
void resource_report_host_only() {
    std::printf("RESOURCE,host_only=1,sizeof_payload_queue=%u,sizeof_record_filter=%u,sizeof_record_sink=%u,"
                "sizeof_restart_guard=%u,sizeof_radio_supervisor=%u,sizeof_link=%u,sizeof_telemetry=%u\n",
                unsigned(sizeof(PayloadQueue)), unsigned(sizeof(RecordFilter)), unsigned(sizeof(RecordSink)),
                unsigned(sizeof(RestartGuard)), unsigned(sizeof(RadioSupervisor)), unsigned(sizeof(MulticlientLink)),
                unsigned(sizeof(MulticlientTelemetry)));
    TEST_ASSERT_TRUE(sizeof(RecordFilter) <= 4u * kPopulationLimit * 16u);
    TEST_ASSERT_TRUE(sizeof(PayloadQueue) <= 800u);
    constexpr unsigned kRounds = 200000;
    PayloadQueue q;
    PayloadPort port;
    TEST_ASSERT_TRUE(q.begin(settings(QueuePolicy::ORDERED, kPayloadQueueDepth, OverflowRule::DROP_OLDEST, 8, true),
                             kMaxData, 9));
    uint8_t sample[kMaxData - kRecordHeaderBytes]{};
    q.serviceSpan(port, 0, false);
    const auto t0 = std::chrono::steady_clock::now();
    for (unsigned i = 0; i < kRounds; ++i) {
        q.submit(sample, sizeof(sample));  // A full queue: each call evicts and shifts 7 slots.
        if (i % 9 == 0) attempt(port, PayloadResult::ACCEPTED);
    }
    const auto t1 = std::chrono::steady_clock::now();
    RecordFilter filter;
    unsigned duplicates = 0;
    for (unsigned i = 0; i < kRounds; ++i) {
        const uint16_t position = uint16_t(i % kPopulationLimit);
        duplicates += filter.check(position, 5, uint16_t(i / 128 - (i % 2))) == RecordFilter::Verdict::DUPLICATE;
        filter.accept(position, 5, uint16_t(i / 128));
    }
    const auto t2 = std::chrono::steady_clock::now();
    const auto ns = [](std::chrono::steady_clock::duration d) {
        return unsigned(std::chrono::duration_cast<std::chrono::nanoseconds>(d).count() / kRounds);
    };
    std::printf("RESOURCE,host_only=1,queue_submit_full_ns=%u,record_filter_check_accept_ns=%u,duplicates=%u\n",
                ns(t1 - t0), ns(t2 - t1), duplicates);
    TEST_ASSERT_TRUE(duplicates > 0);
}
}  // namespace

void setUp() { Serial.reset(); host_clock::set(0); }
void tearDown() {}

int main() {
    UNITY_BEGIN();
    RUN_TEST(ack_means_application_acceptance_not_durability);
    RUN_TEST(no_packet_may_start_60_ms_after_its_time);
    RUN_TEST(a_lost_time_reference_frees_the_sample_on_its_way);
    RUN_TEST(durable_stage_is_reported_only_by_the_sink);
    RUN_TEST(refusing_sink_never_produces_an_ack);
    RUN_TEST(unknown_sink_results_never_acknowledge_data);
    RUN_TEST(duplicate_sink_result_acknowledges_data);
    RUN_TEST(boolean_receiver_keeps_its_meaning);
    RUN_TEST(sink_duration_is_measured);
    RUN_TEST(replayed_packet_counts_as_radio_but_not_authenticated);
    RUN_TEST(ordered_queue_sends_newest_then_oldest_and_refuses_when_full);
    RUN_TEST(drop_oldest_evicts_a_sample_the_link_does_not_own);
    RUN_TEST(latest_value_replaces_the_waiting_sample);
    RUN_TEST(latest_value_refreshes_the_uncommitted_sample);
    RUN_TEST(attached_queue_refuses_a_second_producer);
    RUN_TEST(latest_value_refreshes_after_a_turn_without_data);
    RUN_TEST(record_number_counts_given_up_and_replaced_samples);
    RUN_TEST(refused_retries_use_no_record_number);
    RUN_TEST(a_held_sample_takes_turns_with_the_queue_and_is_never_stored);
    RUN_TEST(each_stored_record_goes_out_within_sixteen_data);
    RUN_TEST(a_rescue_slot_prefers_the_newest_sample_and_uses_no_turn);
    RUN_TEST(a_refused_size_in_a_rescue_slot_uses_no_turn);
    RUN_TEST(the_link_keeps_rescue_slots_out_of_the_turns);
    RUN_TEST(the_oldest_of_64_open_attempts_is_given_up);
    RUN_TEST(a_refused_size_does_not_block_the_held_sample);
    RUN_TEST(a_settled_newest_record_does_not_hide_an_older_ready_record);
    RUN_TEST(err_300_the_newest_queued_record_at_the_head_uses_its_turn);
    RUN_TEST(err_300_a_held_sample_on_its_way_leaves_the_turn_rule_alone);
    RUN_TEST(err_301_a_size_refusal_keeps_the_line_turn);
    RUN_TEST(a_newest_record_that_cannot_go_gives_its_turn_to_the_line);
    RUN_TEST(adr_130_a_power_cut_restores_the_turn_and_store_order);
    RUN_TEST(err_302_the_queued_token_stops_before_the_held_namespace);
    RUN_TEST(err_302_the_line_keeps_rotating_without_wrapping_tokens);
    RUN_TEST(err_302_the_direct_payload_token_never_wraps);
    RUN_TEST(a_held_sample_is_pending_after_the_queue_is_empty);
    RUN_TEST(a_replacing_sample_ends_a_held_one);
    RUN_TEST(an_attached_queue_rejects_reinitialization_without_losing_work);
    RUN_TEST(a_held_sample_never_shares_a_record_number);
    RUN_TEST(queued_record_number_is_never_used_twice);
    RUN_TEST(single_sample_is_repeated_by_the_link_until_acknowledged);
    RUN_TEST(attempts_are_bounded_and_expiry_is_counted);
    RUN_TEST(not_admitted_sample_is_dropped_and_counted);
    RUN_TEST(the_age_is_that_of_the_oldest_sample);
    RUN_TEST(submitted_bytes_are_copied_at_once);
    RUN_TEST(another_record_cannot_hide_an_outcome);
    RUN_TEST(record_header_carries_stream_and_wrapping_sequence);
    RUN_TEST(store_and_forward_survives_power_loss);
    RUN_TEST(store_failures_are_reported_never_hidden);
    RUN_TEST(durable_removal_retries_at_the_frame_boundary);
    RUN_TEST(durable_ack_hands_off_inside_read_only_window);
    RUN_TEST(an_acknowledged_record_is_not_sent_again_before_its_removal);
    RUN_TEST(durable_handoff_preserves_gateway_backfill_identity);
    RUN_TEST(durable_append_replaces_only_the_record_acknowledged);
    RUN_TEST(shrinking_capacity_must_not_hide_durable_records);
    RUN_TEST(unframed_queue_and_port_refuse_empty_records);
    RUN_TEST(empty_unframed_record_cannot_be_restored);
    RUN_TEST(corrupted_restored_record_stays_in_storage);
    RUN_TEST(restored_record_identities_must_be_unique);
    RUN_TEST(unknown_queue_policy_is_refused);
    RUN_TEST(unknown_overflow_cannot_select_eviction);
    RUN_TEST(invalid_queue_settings_are_refused);
    RUN_TEST(restore_checks_backlog_from_legacy_prefix);
    RUN_TEST(restore_checks_backlog_from_reported_total);
    RUN_TEST(queue_matches_its_reference_model);
    RUN_TEST(record_filter_detects_duplicates_across_the_sequence_wrap);
    RUN_TEST(queue_head_recovers_after_half_a_sequence_range_is_skipped);
    RUN_TEST(record_filter_forgets_a_record_sooner_when_numbers_have_gaps);
    RUN_TEST(record_filter_accepts_backfill_without_moving_the_window);
    RUN_TEST(records_of_an_outage_arrive_once);
    RUN_TEST(a_new_record_shifts_no_accepted_record_out);
    RUN_TEST(span_queue_removes_every_acked_record_with_one_write);
    RUN_TEST(record_filter_keeps_the_previous_stream_after_a_client_restart);
    RUN_TEST(a_repeat_keeps_its_record_in_the_filter);
    RUN_TEST(a_repeat_is_not_written_into_a_second_window);
    RUN_TEST(record_sink_strips_the_header_and_delivers_once);
    RUN_TEST(missed_beacons_keep_the_latest_sample_for_a_later_turn);
    RUN_TEST(lost_ack_resend_reaches_the_application_once);
    RUN_TEST(discarded_flash_record_leaves_the_queue_after_a_repeated_ack);
    RUN_TEST(without_record_sink_a_resent_sample_is_delivered_twice);
    RUN_TEST(store_and_forward_record_is_delivered_once_across_a_client_reset);
    RUN_TEST(record_sink_refuses_unframed_data);
    RUN_TEST(flash_commit_faults_recover_only_complete_snapshots);
    RUN_TEST(a_cut_erase_never_blocks_or_changes_the_store);
    RUN_TEST(a_bad_sector_is_stepped_over);
    RUN_TEST(a_passing_fault_of_the_flash_loses_nothing);
    RUN_TEST(a_damaged_old_sector_never_stops_the_store);
    RUN_TEST(flash_reuse_and_mode_preserve_identity);
    RUN_TEST(a_full_flash_store_survives_a_restart_and_refuses_more);
    RUN_TEST(flash_unreadable_commit_blocks_further_mutation);
    RUN_TEST(an_unreadable_commit_is_settled_when_the_flash_reads_again);
    RUN_TEST(a_bad_read_at_the_start_is_tried_again);
    RUN_TEST(a_bad_checksum_read_does_not_hide_the_newest_snapshot);
    RUN_TEST(a_cut_commit_word_is_not_taken_for_a_wrong_read);
    RUN_TEST(durable_head_survives_peer_refusal);
    RUN_TEST(resource_report_host_only);
    return UNITY_END();
}
