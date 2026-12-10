// SPDX-License-Identifier: GPL-3.0-only
// Deterministic fault injection over the production link, security, queue
// and duplicate filter: Gateway outage and return, unreachable Clients,
// radio stalls, prolonged interference, late events, replayed packets,
// Gateway resets, repeated brownouts, and a long randomized stress run with
// a fixed seed. The channel is a model (LinkPair, soak harness), never RF
// evidence. Each scenario checks the invariants in docs/en/OPERATIONS.md.
#include <Arduino.h>
#include <unity.h>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <tuple>
#include <vector>
#include "app/health_report.h"
#include "app/record_filter.h"
#include "../support/fault_storage.h"
#include "../support/link_pair.h"

using namespace adaptive_lora;
using namespace adaptive_lora::multiclient;
using namespace adaptive_lora::test;

namespace {
QueueSettings durableSettings() {
    QueueSettings s;
    s.policy = QueuePolicy::STORE_AND_FORWARD;
    s.capacity = kPayloadQueueDepth;
    s.attemptLimit = 0;
    s.recordHeader = true;
    return s;
}

// An idempotent durable application store on the Gateway: it keys records
// by authenticated Client ID, stream and sequence, as the integration notes
// require, so it stays correct when a Gateway reset empties RecordFilter.
struct DurableApp {
    using Key = std::tuple<uint16_t, uint32_t, uint16_t>;
    std::set<Key> stored;
    std::map<uint16_t, unsigned> perClient;
    unsigned offers = 0, duplicateOffers = 0, forged = 0;
    static SinkResult sink(void* context, const PayloadDelivery& d) {
        auto& app = *static_cast<DurableApp*>(context);
        ++app.offers;
        TEST_ASSERT_TRUE_MESSAGE(d.record, "RecordSink must pass the record ID");
        // Content check: the Client wrote its own ID into every sample.
        if (d.size != 8 || get16(d.bytes) != d.source) { ++app.forged; return SinkResult::REFUSED; }
        const Key key{d.source, d.recordStream, d.recordSequence};
        if (!app.stored.insert(key).second) { ++app.duplicateOffers; return SinkResult::DUPLICATE; }
        ++app.perClient[d.source];
        return SinkResult::PERSISTED;
    }
};

// A RecordStore that checks the no-false-ACK invariant: a durable queue
// pops its head only after an ACK, so the head must already be stored.
struct CheckedStore final : RecordStore {
    MemoryRecordStore inner;
    const DurableApp* app = nullptr;
    uint16_t client = 0;
    bool append(const StoredRecord& r) override { return inner.append(r); }
    bool popFront() override {
        TEST_ASSERT_FALSE(inner.records.empty());
        const auto& head = inner.records.front();
        TEST_ASSERT_TRUE_MESSAGE(app->stored.count(DurableApp::Key{client, head.stream, head.sequence}),
                                 "False ACK: a record left the Client store before the Gateway stored it");
        return inner.popFront();
    }
    size_t load(StoredRecord* out, size_t capacity) override { return inner.load(out, capacity); }
};

struct Fleet {
    DurableApp app;
    RecordSink records{1, DurableApp::sink, &app};
    LinkPair net;
    std::vector<CheckedStore> stores;
    std::vector<PayloadQueue> queues;
    std::vector<uint32_t> counters;
    uint32_t nextStream = 1000;
    unsigned submitted = 0, refusedFull = 0;
    size_t sessionStart = 0;  // First packet of the current Gateway session in net.history.

    explicit Fleet(uint16_t clients, uint16_t registered = 0)
        : net(clients, RecordSink::deliver, &records, registered), stores(clients), queues(clients), counters(clients) {
        for (uint16_t i = 0; i < clients; ++i) {
            stores[i].app = &app;
            stores[i].client = uint16_t(i + 2);
            bootQueue(i);
        }
    }
    void bootQueue(size_t i) {
        TEST_ASSERT_TRUE(queues[i].begin(durableSettings(), kDefaultPayloadCeiling, ++nextStream, &stores[i]));
        net.client(i).queue = &queues[i];
    }
    void restartClient(size_t i) {
        net.restart(i + 1);
        bootQueue(i);
    }
    void restartGateway() {
        net.restart(0);
        records.filter().clear();  // RecordFilter lives in RAM.
        sessionStart = net.history.size();
    }
    void submit(size_t i) {
        uint8_t sample[8];
        put16(sample, uint16_t(i + 2));
        put32(sample + 2, ++counters[i]);
        sample[6] = sample[7] = 0x5A;
        const auto r = queues[i].submit(sample, sizeof(sample), net.now);
        if (r == SubmitResult::QUEUED) ++submitted;
        else {
            TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUE_FULL), int(r));  // Backpressure, never hidden loss.
            ++refusedFull;
        }
    }
    size_t queued() const {
        size_t n = 0;
        for (const auto& s : stores) n += s.inner.records.size();
        return n;
    }
    void assertAllStored() const {
        TEST_ASSERT_EQUAL_UINT_MESSAGE(0, queued(), "A Client still holds records after the drain");
        TEST_ASSERT_EQUAL_UINT_MESSAGE(submitted, app.stored.size(), "A queued record never reached the store");
        TEST_ASSERT_EQUAL_UINT(0, app.forged);
    }
};

// ---------------------------------------------------------------- scenarios

void gateway_outage_backpressures_and_recovers_in_order() {
    Fleet fleet(1);
    fleet.submit(0);
    fleet.net.runFrames(3);
    TEST_ASSERT_EQUAL_UINT(1, fleet.app.stored.size());
    fleet.net.power(0, false);
    const unsigned txBefore = fleet.net.client().radio.txCalls;
    for (unsigned frame = 0; frame < 12; ++frame) {
        fleet.submit(0);
        fleet.net.runFrames(1);
    }
    // No Beacon, no transmission: the Client never retries on its own.
    TEST_ASSERT_EQUAL_UINT(txBefore, fleet.net.client().radio.txCalls);
    TEST_ASSERT_EQUAL_UINT8(kPayloadQueueDepth, fleet.queues[0].depth());
    TEST_ASSERT_EQUAL_UINT(12 - kPayloadQueueDepth, fleet.refusedFull);
    const auto t = fleet.net.client().link->telemetry();
    TEST_ASSERT_TRUE(t.beaconMissedPeriods >= kLinkLostPeriods);
    HealthInputs in;
    in.hasLink = true;
    in.link = t;
    TEST_ASSERT_EQUAL_INT(int(NodeState::LINK_LOST), int(nodeState(in)));
    fleet.net.power(0, true);  // The Gateway returns with a new session.
    fleet.records.filter().clear();
    fleet.net.runFrames(kPayloadQueueDepth + 6);
    fleet.assertAllStored();
    TEST_ASSERT_TRUE(fleet.net.client().link->telemetry().beaconMissedPeriods < kLinkLostPeriods);
}

void unreachable_client_is_reported_while_peers_deliver() {
    Fleet fleet(2);
    fleet.net.power(2, false);  // The second Client never answers.
    for (unsigned frame = 0; frame < 12; ++frame) {
        fleet.submit(0);
        fleet.net.runFrames(1);
    }
    const auto t = fleet.net.gateway().link->telemetry();
    TEST_ASSERT_EQUAL_UINT16(1, t.unreachableClients);
    TEST_ASSERT_EQUAL_UINT16(3, t.firstUnreachable);
    TEST_ASSERT_TRUE(fleet.app.perClient[2] >= 9);
    HealthInputs in;
    in.gateway = true;
    in.registered = 2;
    in.hasLink = true;
    in.link = t;
    TEST_ASSERT_EQUAL_INT(int(NodeState::PEERS_UNREACHABLE), int(nodeState(in)));
    fleet.net.power(2, true);
    fleet.bootQueue(1);
    fleet.submit(1);
    fleet.net.runFrames(3);
    TEST_ASSERT_EQUAL_UINT16(0, fleet.net.gateway().link->telemetry().unreachableClients);
}

void radio_stall_is_bounded_and_recovers() {
    Fleet fleet(1);
    fleet.net.runFrames(2);
    auto& radio = fleet.net.client().radio;
    radio.ready = false;  // The radio stops answering.
    radio.mode = FakeRadioTransport::Mode::FAULT;
    const unsigned calls = radio.rxCalls;
    fleet.submit(0);
    fleet.net.runFrames(3);
    // The link retries RX once per kRadioRecoveryUs, not on every loop pass.
    TEST_ASSERT_TRUE(radio.rxCalls - calls <= 3 * kAdaptivePeriodUs / kRadioRecoveryUs + 3);
    TEST_ASSERT_TRUE(fleet.net.client().link->telemetry().radioErrors > 0);
    radio.ready = true;
    fleet.net.runFrames(4);
    fleet.assertAllStored();
}

void prolonged_interference_sends_nothing_unscheduled() {
    Fleet fleet(2);
    bool jam = false;
    fleet.net.drop = [&](MessageType, size_t, size_t, uint64_t) { return jam; };
    fleet.net.runFrames(2);
    jam = true;
    const unsigned dataBefore = fleet.net.clientDataTx;
    for (unsigned frame = 0; frame < 20; ++frame) {
        fleet.submit(frame % 2);
        fleet.net.runFrames(1);
    }
    // Without a Beacon a Client has no slot, so it sends no DATA at all.
    TEST_ASSERT_EQUAL_UINT(dataBefore, fleet.net.clientDataTx);
    TEST_ASSERT_EQUAL_UINT(0, fleet.app.stored.size());
    jam = false;
    fleet.net.runFrames(2 * kPayloadQueueDepth + 6);
    fleet.assertAllStored();
}

void late_events_never_produce_a_false_ack() {
    Fleet fleet(1);
    bool late = true;
    fleet.net.delay = [&](MessageType type, size_t to) -> uint64_t {
        return late && to == 0 && type == MessageType::DATA ? 200000 : 0;
    };
    fleet.submit(0);
    fleet.net.runFrames(4);
    // DATA seen 200 ms late lies outside its slot: no store, no ACK.
    TEST_ASSERT_EQUAL_UINT(0, fleet.app.stored.size());
    TEST_ASSERT_EQUAL_UINT32(0, fleet.queues[0].counters().delivered);
    TEST_ASSERT_TRUE(fleet.queues[0].counters().retried > 0);
    late = false;
    fleet.net.runFrames(3);
    fleet.assertAllStored();
}

void replayed_packets_are_never_delivered() {
    Fleet fleet(2);
    for (unsigned frame = 0; frame < 6; ++frame) {
        fleet.submit(frame % 2);
        fleet.net.runFrames(1);
    }
    fleet.net.runFrames(4);  // Let the last legitimate record finish first.
    const auto old = fleet.net.history;
    const unsigned offers = fleet.app.offers;
    soak::Rng rng(55);
    unsigned injected = 0;
    for (unsigned i = 0; i < 300000; ++i) {
        fleet.net.tick();
        if (rng.perMille(20)) injected += fleet.net.inject(rng.below(3), old[rng.below(unsigned(old.size()))]);
    }
    TEST_ASSERT_TRUE(injected > 100);
    TEST_ASSERT_EQUAL_UINT(offers, fleet.app.offers);  // No replay reached the application.
    TEST_ASSERT_TRUE(fleet.net.gateway().link->telemetry().rxPackets > fleet.net.gateway().link->telemetry().authenticated);
}

// Single-Gateway boundary: RecordFilter is RAM. A Gateway reset between its
// store and the Client's ACK makes the retry new to the filter. The record
// ID lets the durable store answer DUPLICATE, so the sample is stored once.
void gateway_reset_before_the_ack_is_absorbed_by_the_record_id() {
    Fleet fleet(1);
    bool cut = false;
    fleet.net.drop = [&](MessageType type, size_t from, size_t, uint64_t) {
        return cut && from == 0 && type == MessageType::ACK_BITMAP;
    };
    fleet.submit(0);
    cut = true;
    for (unsigned i = 0; i < 10 && fleet.app.stored.empty(); ++i) fleet.net.runFrames(1);
    TEST_ASSERT_EQUAL_UINT(1, fleet.app.stored.size());
    fleet.restartGateway();
    cut = false;
    fleet.net.runFrames(5);
    TEST_ASSERT_EQUAL_UINT(1, fleet.app.duplicateOffers);
    fleet.assertAllStored();
}

void repeated_brownouts_lose_nothing_durable() {
    Fleet fleet(3);
    soak::Rng rng(91);
    for (unsigned cycle = 0; cycle < 6; ++cycle) {
        for (unsigned frame = 0; frame < 3; ++frame) {
            for (size_t i = 0; i < 3; ++i) fleet.submit(i);
            fleet.net.runUntil(fleet.net.now + rng.below(kAdaptivePeriodUs));
            fleet.net.runFrames(1);
        }
        // Every board resets at the same instant, anywhere in the frame.
        fleet.restartGateway();
        for (size_t i = 0; i < 3; ++i) fleet.restartClient(i);
    }
    fleet.net.runFrames(40);
    fleet.assertAllStored();
}

// ---------------------------------------------------------------- stress

// A long randomized run with a fixed seed. Faults: packet loss, late events,
// replays, loop stalls, Client and Gateway resets, brownouts and jamming
// windows. Invariants: no false ACK (CheckedStore), no record stored twice,
// bounded queues, bounded DATA attempts per frame, no overlapping
// transmissions, every record stored after the faults end, and every Client
// served (fairness under recovery).
void long_randomized_stress_keeps_every_invariant() {
    constexpr uint16_t kClients = 4;
    constexpr unsigned kFrames = 400;
    constexpr unsigned kDrainFrames = 80;  // No faults and no new samples: every record must arrive.
    Fleet fleet(kClients, 6);
    soak::Rng rng(20261210);
    uint64_t jamUntil = 0;
    unsigned gatewayResets = 0, clientResets = 0, brownouts = 0, injected = 0;
    fleet.net.drop = [&](MessageType, size_t, size_t, uint64_t at) { return at < jamUntil || rng.perMille(120); };
    fleet.net.delay = [&](MessageType, size_t) -> uint64_t { return rng.perMille(20) ? rng.below(150000) : 0; };
    for (unsigned frame = 0; frame < kFrames; ++frame) {
        const unsigned dataBefore = fleet.net.clientDataTx;
        for (size_t i = 0; i < kClients; ++i)
            if (frame + kDrainFrames < kFrames && rng.perMille(700)) fleet.submit(i);
        const uint64_t end = (fleet.net.now / kAdaptivePeriodUs + 1) * kAdaptivePeriodUs;
        while (fleet.net.now < end) {
            fleet.net.tick();
            // Replays of any earlier Request, Grant, DATA or bitmap, from any
            // session. Beacon replays are left out: a delayed Beacon that the
            // Client missed is accepted at the wrong time, the open gap
            // ERR-NEW-1 (missed_beacon_replay_shifts_the_client_calendar).
            // The newest packet may still be on air; a replay cannot precede it.
            if (rng.perMille(1) && fleet.net.history.size() > 1) {
                const auto& packet = fleet.net.history[rng.below(unsigned(fleet.net.history.size() - 1))];
                if (MessageType(packet.bytes[3]) != MessageType::BEACON)
                    injected += fleet.net.inject(rng.below(kClients + 1), packet);
            }
            if (rng.perMille(1)) fleet.net.node(rng.below(kClients + 1)).pausedUntil = fleet.net.now + rng.below(200000);
        }
        // One frame allows a primary per Client and kRetrySlots per retry round;
        // a 15 s window can hold parts of two Gateway frames after a reset.
        TEST_ASSERT_TRUE_MESSAGE(fleet.net.clientDataTx - dataBefore <= 2 * (kClients + (kAttempts - 1) * kRetrySlots),
                                 "DATA attempts exceed the retry rounds of one frame");
        for (const auto& q : fleet.queues) TEST_ASSERT_TRUE(q.depth() <= kPayloadQueueDepth);
        if (frame + kDrainFrames < kFrames) {
            if (rng.perMille(15)) { fleet.restartGateway(); ++gatewayResets; }
            if (rng.perMille(30)) { fleet.restartClient(rng.below(kClients)); ++clientResets; }
            if (rng.perMille(8)) {
                fleet.restartGateway();
                for (size_t i = 0; i < kClients; ++i) fleet.restartClient(i);
                ++brownouts;
            }
            if (rng.perMille(10)) jamUntil = fleet.net.now + uint64_t(2 + rng.below(8)) * kAdaptivePeriodUs;
        } else {
            fleet.net.drop = nullptr;  // The faults end; the fleet drains.
            fleet.net.delay = nullptr;
        }
    }
    std::printf("STRESS,seed=20261210,frames=%u,clients=%u,submitted=%u,queue_full=%u,stored=%u,offers=%u,"
                "duplicate_offers=%u,gateway_resets=%u,client_resets=%u,brownouts=%u,replays=%u,record_duplicates=%u\n",
                kFrames, unsigned(kClients), fleet.submitted, fleet.refusedFull, unsigned(fleet.app.stored.size()),
                fleet.app.offers, fleet.app.duplicateOffers, gatewayResets, clientResets, brownouts, injected,
                unsigned(fleet.records.counters().duplicates));
    for (size_t i = 0; i < kClients; ++i) {
        const auto t = fleet.net.client(i).link->telemetry();
        std::printf("STRESS_CLIENT,id=%u,stored=%u,queued=%u,in_flight=%u,head_attempts=%u,issue=%d,"
                    "beacon_missed=%lu,result=%d,accepted=%lu\n",
                    unsigned(i + 2), fleet.app.perClient[uint16_t(i + 2)], unsigned(fleet.stores[i].inner.records.size()),
                    unsigned(fleet.queues[i].inFlight()), unsigned(fleet.queues[i].headAttempts()),
                    int(t.clientIssue), static_cast<unsigned long>(t.beaconMissedPeriods), int(t.result),
                    static_cast<unsigned long>(t.accepted));
    }
    fleet.assertAllStored();
    TEST_ASSERT_TRUE(gatewayResets + brownouts > 0 && clientResets > 0 && injected > 0);
    // A duplicate offer reaches the store only after a Gateway reset emptied RecordFilter.
    TEST_ASSERT_TRUE(fleet.app.duplicateOffers <= (gatewayResets + brownouts) * kClients);
    unsigned least = ~0u, most = 0;
    for (uint16_t id = 2; id < 2 + kClients; ++id) {
        least = std::min(least, fleet.app.perClient[id]);
        most = std::max(most, fleet.app.perClient[id]);
    }
    TEST_ASSERT_TRUE_MESSAGE(least * 2 >= most, "One Client was served less than half as often as another");
}

// The seeded soak harness with repeated brownouts and jamming windows on top
// of its losses, stalls, refusals and resets. The harness checks the slot
// calendar from the frames actually sent, that no two packets overlap, that
// every ACK matches a Gateway delivery and that no sample is delivered twice.
void soak_with_brownouts_and_jamming_keeps_calendar_and_ack_meaning() {
    for (uint32_t seed = 551; seed <= 553; ++seed) {
        soak::Settings settings;
        settings.seed = seed;
        settings.clients = 8;
        settings.registered = 12;
        settings.frames = 150;
        settings.brownoutPerMille = 40;
        settings.jamPerMille = 25;
        settings.clientRebootPerMille = 20;
        settings.gatewayRebootPerMille = 10;
        soak::Network network(settings);
        network.run();
        network.report("reliability_brownout_jam");
        std::printf("SOAK_FAULTS,seed=%lu,brownouts=%u\n", static_cast<unsigned long>(seed), network.brownouts());
        TEST_ASSERT_TRUE(network.brownouts() > 0);
        TEST_ASSERT_GREATER_THAN_UINT(0, network.deliveries());
    }
}

#if defined(ADAPTIVE_LORA_KNOWN_GAPS)
// ERR-NEW-1, open. Expected to FAIL until the Beacon acceptance rule
// changes. A Client that missed Beacon N accepts a copy of it replayed
// later in the same frame, because a newer frame ID from the same session
// is fresh to it, and anchors its Request slot to the replay time instead
// of the Gateway's calendar. Build with -DADAPTIVE_LORA_KNOWN_GAPS=1.
void missed_beacon_replay_shifts_the_client_calendar() {
    struct Count {
        static SinkResult sink(void*, const PayloadDelivery&) { return SinkResult::ACCEPTED; }
    };
    LinkPair net(1, Count::sink, nullptr);
    const uint32_t target = 3;
    uint64_t realBeaconEnd = 0;
    net.drop = [&](MessageType type, size_t, size_t to, uint64_t at) {
        if (type != MessageType::BEACON || to != 1) return false;
        const auto& p = net.history.back();
        if (get32(p.bytes + 16) != target) return false;
        realBeaconEnd = at;
        return true;  // The Client misses Beacon 3.
    };
    net.runFrames(1);
    while (!realBeaconEnd) net.tick();
    CapturedPacket beacon = net.history.back();
    const uint8_t sample[4] = {1, 2, 3, 4};
    net.client().port->submit(sample, 4);
    net.runUntil(realBeaconEnd + 6000000);  // An attacker replays it 6 s later.
    bool injected = false;
    while (!injected) { net.tick(); injected = net.inject(1, beacon); }
    const uint64_t expected = realBeaconEnd + requestStart(0);
    for (unsigned i = 0; i < 2000; ++i) {
        net.tick();
        auto& radio = net.client().radio;
        if (radio.transmitting() && MessageType(radio.lastTx.bytes[3]) == MessageType::PAYLOAD_REQUEST) {
            const bool inSlot = net.now >= expected && net.now <= expected + kLaunchUs + net.tickUs;
            TEST_ASSERT_TRUE_MESSAGE(inSlot, "The Client sent its Request outside the Gateway's calendar");
            return;
        }
    }
}
#endif
}  // namespace

void setUp() { Serial.reset(); host_clock::set(0); }
void tearDown() {}

int main() {
    UNITY_BEGIN();
    RUN_TEST(gateway_outage_backpressures_and_recovers_in_order);
    RUN_TEST(unreachable_client_is_reported_while_peers_deliver);
    RUN_TEST(radio_stall_is_bounded_and_recovers);
    RUN_TEST(prolonged_interference_sends_nothing_unscheduled);
    RUN_TEST(late_events_never_produce_a_false_ack);
    RUN_TEST(replayed_packets_are_never_delivered);
    RUN_TEST(gateway_reset_before_the_ack_is_absorbed_by_the_record_id);
    RUN_TEST(repeated_brownouts_lose_nothing_durable);
    RUN_TEST(long_randomized_stress_keeps_every_invariant);
    RUN_TEST(soak_with_brownouts_and_jamming_keeps_calendar_and_ack_meaning);
#if defined(ADAPTIVE_LORA_KNOWN_GAPS)
    RUN_TEST(missed_beacon_replay_shifts_the_client_calendar);
#endif
    return UNITY_END();
}
