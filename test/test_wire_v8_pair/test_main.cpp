// SPDX-License-Identifier: GPL-3.0-only
#include <Arduino.h>
#include <unity.h>
#include "../support/link_pair.h"
#include "app/record_filter.h"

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
    TEST_ASSERT_GREATER_THAN_UINT(1, radio.lastTx.bytes[kHeaderSize + 4]);
}

// Runs until the next Beacon is on air and returns its start.
uint64_t runToBeacon(LinkPair& pair) {
    const auto sent = pair.history.size();
    while (pair.history.size() == sent || pair.history.back().bytes[3] != uint8_t(MessageType::BEACON)) pair.tick();
    return pair.gateway().radio.lastTxStartedAt;
}

void hint_counts_from_the_beacon_start() {
    Sink sink;
    LinkPair pair(1, Sink::deliver, &sink);
    runToBeacon(pair);  // The first Beacon only gives the time reference.
    submit(pair.client());
    const auto beacon = runToBeacon(pair);
    // Two frames from the Beacon, one frame from the slot.
    const auto next = beacon + bf::kAdaptivePeriodUs + 400000;
    pair.client().port->setNextSampleAt(next);
    pair.runUntil(beacon + 3000000);
    TEST_ASSERT_EQUAL_UINT(1, pair.clientDataTx);
    const auto& radio = pair.client().radio;
    TEST_ASSERT_EQUAL_UINT8(1, demand_schedule::hint(radio.lastTxStartedAt, next));
    TEST_ASSERT_EQUAL_UINT8(2, demand_schedule::hint(beacon, next));
    TEST_ASSERT_EQUAL_UINT8(2, radio.lastTx.bytes[kHeaderSize + 4]);
}

void record_made_after_the_beacon_uses_its_slot() {
    Sink sink;
    LinkPair pair(1, Sink::deliver, &sink);
    runToBeacon(pair);
    auto beacon = runToBeacon(pair);
    pair.runUntil(beacon + 3000000);
    TEST_ASSERT_EQUAL_UINT(0, pair.clientDataTx);  // Nothing to send, so the slot stays silent.
    beacon = runToBeacon(pair);
    while (pair.gateway().radio.transmitting()) pair.tick();
    pair.runUntil(pair.now + 200000);
    submit(pair.client());
    pair.runUntil(beacon + 3000000);
    TEST_ASSERT_EQUAL_UINT(1, pair.clientDataTx);
    TEST_ASSERT_EQUAL_UINT(1, sink.calls);
}

void empty_payload_is_refused_and_a_backlog_asks_for_the_next_frame() {
    Sink sink;
    LinkPair pair(1, Sink::deliver, &sink);
    TEST_ASSERT_EQUAL(int(SubmitResult::INVALID_BYTES), int(pair.client().port->submit(nullptr, 0)));
    TEST_ASSERT_FALSE(pair.client().port->pending());
    PayloadQueue queue;
    TEST_ASSERT_TRUE(queue.begin(QueueSettings{}, kDefaultPayloadCeiling, 7));
    pair.client().queue = &queue;
    pair.client().port->setNextSampleAt(3600000000u);
    const uint8_t value = 1;
    for (unsigned i = 0; i < 2; ++i) queue.submit(&value, 1);
    while (pair.clientDataTx < 1) pair.tick();
    TEST_ASSERT_EQUAL_UINT8(1, pair.client().radio.lastTx.bytes[kHeaderSize + 4]);
    while (queue.depth()) pair.tick();
    TEST_ASSERT_GREATER_THAN_UINT(100, pair.client().radio.lastTx.bytes[kHeaderSize + 4]);
}

void queue_storage_may_be_written_until_shortly_before_the_slot() {
    Sink sink;
    LinkPair pair(3, Sink::deliver, &sink);
    runToBeacon(pair);
    for (unsigned i = 0; i < 3; ++i) submit(pair.client(i));
    runToBeacon(pair);
    while (pair.gateway().radio.transmitting()) pair.tick();
    pair.tick();
    const auto& packet = pair.gateway().radio.lastTx;
    bf::Beacon roster;
    TEST_ASSERT_TRUE(bf::decode(packet.bytes + kHeaderSize, packet.bytes[26], roster));
    TEST_ASSERT_EQUAL_UINT8(3, roster.n);
    TEST_ASSERT_FALSE(pair.client(roster.entries[0].position).link->idleForDelivery(pair.now));
    auto& last = *pair.client(roster.entries[2].position).link;
    TEST_ASSERT_TRUE(last.idleForDelivery(pair.now));
    TEST_ASSERT_FALSE(last.idleForDelivery(pair.now + bf::kVerifyGapUs + 2 * bf::slotUs(roster.entries[0])));
}

// Follows the Gateway from what goes on air and what its sink receives, and
// fills every frame with the rule of tools/experiments/engine/v8_schedule.inc.
struct Replay {
    struct Heard { bool valid = false, confirmed = false, fresh = false; uint32_t boot = 0, stream = 0;
                   uint16_t record = 0; uint8_t sf = 0, next = 0; float snr = 0; };
    static constexpr uint16_t kPositions = 128;
    demand_schedule::Client demand[kPositions]{};
    demand_schedule::Link links[kPositions]{};
    uint32_t boots[kPositions]{}, streams[kPositions]{};
    uint16_t turn = 0, lastTurn[kPositions]{}, longest = 0, sweep = 0;
    uint32_t frame = 0;
    bool spare = true, echo = false;
    bf::Beacon body;
    Heard heard[bf::kMaxSlots]{};
    RecordFilter filter;
    unsigned answers = 0, silent = 0, full = 0, raised = 0;

    static SinkResult deliver(void* context, const PayloadDelivery& packet) {
        auto& self = *static_cast<Replay*>(context);
        auto& h = self.heard[packet.sequence];
        h.stream = get32(packet.bytes);
        h.record = get16(packet.bytes + 4);
        const auto p = registryPosition(packet.source, 1);
        const auto verdict = self.filter.check(p, h.stream, h.record);
        if (verdict == RecordFilter::Verdict::DUPLICATE) return SinkResult::DUPLICATE;
        TEST_ASSERT_EQUAL(int(RecordFilter::Verdict::NEW), int(verdict));
        self.filter.accept(p, h.stream, h.record);
        h.fresh = true;
        return SinkResult::ACCEPTED;
    }
    void close() {
        echo = false;
        for (uint8_t i = 0; i < body.n; ++i) {
            const auto p = body.entries[i].position;
            const auto& h = heard[i];
            if (h.valid) {
                demand_schedule::linkAnswer(links[p], h.snr, h.sf, demand[p].duePolls, boots[p] == h.boot, spare);
                boots[p] = h.boot;
                echo = echo || !h.confirmed;
                ++answers;
            } else ++silent;
            demand_schedule::poll(demand[p], frame, turn, h.valid, true, h.next);
            if (h.fresh) {
                demand_schedule::sample(demand[p], frame, h.record, streams[p] == h.stream);
                streams[p] = h.stream;
            }
        }
        for (auto& h : heard) h = {};
    }
    void check(const CapturedPacket& packet) {
        if (frame) close();
        const auto next = get32(packet.bytes + 16);
        const auto previous = frame && next - frame <= UINT8_MAX ? body.n : uint8_t(0);
        frame = next;
        ++turn;
        const auto fits = [&](unsigned n, unsigned m, unsigned e, uint32_t slots) {
            return n <= bf::kMaxSlots && bf::calendarUs(bf::beaconAir(n, m, e), slots) <= bf::kAdaptivePeriodUs;
        };
        uint16_t worst = 0;
        const auto largest = bf::slotUs({0, phy::maxDataSf, kDefaultPayloadCeiling});
        while (fits(worst + 1, bf::kMaxSlots, 0, largest * (worst + 1))) ++worst;
        sweep = uint16_t((kPositions + worst - 1) / worst);
        uint8_t order[kPositions];
        demand_schedule::order(demand, kPositions, frame, turn, sweep, true, order);
        bf::Beacon expected;
        uint32_t slots = 0;
        spare = true;
        for (const auto p : order) {
            const bf::Entry entry{p, demand_schedule::linkSf(links[p], demand[p]), kDefaultPayloadCeiling};
            if (fits(expected.n + 1, previous, echo && previous, slots + bf::slotUs(entry))) {
                expected.entries[expected.n++] = entry;
                slots += bf::slotUs(entry);
            } else if (demand_schedule::priority(demand[p], frame, turn, sweep, true).tier) spare = false;
        }
        full += !spare;
        TEST_ASSERT_TRUE(bf::decode(packet.bytes + kHeaderSize, packet.bytes[26], body));
        TEST_ASSERT_EQUAL_UINT8(expected.n, body.n);
        TEST_ASSERT_EQUAL_UINT8(previous, body.m);
        for (uint8_t i = 0; i < body.n; ++i) {
            const auto& entry = body.entries[i];
            TEST_ASSERT_EQUAL_UINT8(expected.entries[i].position, entry.position);
            TEST_ASSERT_EQUAL_UINT8(expected.entries[i].sf, entry.sf);
            raised += entry.sf == phy::maxDataSf;
            longest = std::max<uint16_t>(longest, uint16_t(turn - lastTurn[entry.position]));
            lastTurn[entry.position] = turn;
        }
        for (const auto last : lastTurn) longest = std::max<uint16_t>(longest, uint16_t(turn - last));
    }
};

void firmware_follows_the_model_rule_and_the_bound_over_many_frames() {
    constexpr uint16_t kPhysical = 24;
    Replay replay;
    LinkPair pair(kPhysical, Replay::deliver, &replay, Replay::kPositions, nullptr, ScheduleMode::ADAPTIVE);
    pair.tickUs = 4000;
    soak::Rng rng(89);
    std::vector<PayloadQueue> queues(kPhysical);
    QueueSettings settings;
    settings.policy = QueuePolicy::LATEST_VALUE;
    settings.capacity = 1;
    uint64_t next[kPhysical];
    uint32_t period[kPhysical];
    for (uint16_t i = 0; i < kPhysical; ++i) {
        TEST_ASSERT_TRUE(queues[i].begin(settings, kDefaultPayloadCeiling, 500 + i));
        pair.client(i).queue = &queues[i];
        period[i] = i < 6 ? 30000000 : 150000000;
        next[i] = 20000000ull + rng.below(period[i] / 1000) * 1000ull;
    }
    pair.drop = [&](MessageType type, size_t from, size_t, uint64_t) {
        if (type == MessageType::BEACON) return bool(rng.below(100) < 5);
        const auto& packet = pair.client(from - 1).radio.lastTx;
        pair.snrDb = float(from % 4) * -4.0f + float(rng.below(400)) / 100.0f - 2.0f;
        if (rng.below(100) < 15) return true;
        auto& h = replay.heard[packet.bytes[20]];
        h.valid = true;
        h.confirmed = packet.bytes[27];
        h.boot = get32(packet.bytes + kHeaderSize);
        h.sf = packet.bytes[21];
        h.next = packet.bytes[kHeaderSize + 4];
        h.snr = pair.snrDb;
        return false;
    };
    size_t seen = 0;
    const uint64_t end = 100 * uint64_t(bf::kAdaptivePeriodUs);
    bool off = false, on = false;
    uint64_t reset = 90000000;
    unsigned resets = 0;
    while (pair.now < end) {
        if (!off && pair.now > end / 3) { off = true; for (size_t i = 0; i < 4; ++i) pair.power(i + 1, false); }
        if (pair.now >= reset) {  // A short restart during traffic, with an empty queue and a new stream.
            const auto i = resets++ % 6 + 4;
            pair.restart(i + 1);
            TEST_ASSERT_TRUE(queues[i].begin(settings, kDefaultPayloadCeiling, 1000 + resets));
            reset += 45000000;
        }
        if (!on && pair.now > 2 * end / 3) { on = true; for (size_t i = 0; i < 4; ++i) pair.power(i + 1, true); }
        for (uint16_t i = 0; i < kPhysical; ++i) {
            if (pair.now < next[i]) continue;
            const uint8_t value[4]{1, 2, 3, uint8_t(i)};
            queues[i].submit(value, sizeof(value), pair.now);
            next[i] += period[i];
            pair.client(i).port->setNextSampleAt(next[i]);
        }
        pair.tick();
        for (; seen < pair.history.size(); ++seen)
            if (pair.history[seen].bytes[3] == uint8_t(MessageType::BEACON)) replay.check(pair.history[seen]);
    }
    std::printf("REPLAY,frames=%u,answers=%u,silent=%u,full=%u,sf10=%u,longest=%u,bound=%u\n", unsigned(replay.turn),
                replay.answers, replay.silent, replay.full, replay.raised, unsigned(replay.longest), 2u * replay.sweep);
    TEST_ASSERT_GREATER_THAN_UINT(90, replay.turn);
    TEST_ASSERT_GREATER_THAN_UINT(100, replay.answers);
    TEST_ASSERT_GREATER_THAN_UINT(0, replay.full);
    TEST_ASSERT_LESS_THAN_UINT(replay.turn, replay.full);
    TEST_ASSERT_LESS_OR_EQUAL_UINT(2 * replay.sweep, replay.longest);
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
    RUN_TEST(hint_counts_from_the_beacon_start);
    RUN_TEST(record_made_after_the_beacon_uses_its_slot);
    RUN_TEST(empty_payload_is_refused_and_a_backlog_asks_for_the_next_frame);
    RUN_TEST(queue_storage_may_be_written_until_shortly_before_the_slot);
    RUN_TEST(firmware_follows_the_model_rule_and_the_bound_over_many_frames);
    return UNITY_END();
}
