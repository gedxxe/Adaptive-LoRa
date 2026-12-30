// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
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
    bool update(uint8_t drop, const StoredRecord* add) override {
        for (size_t i = 0; i < inner.records.size(); ++i) {
            const auto& r = inner.records[i];
            if ((drop >> i) & 1u)
                TEST_ASSERT_TRUE_MESSAGE(app->stored.count(DurableApp::Key{client, r.stream, r.sequence}),
                                         "False ACK: a record left the Client store before the Gateway stored it");
        }
        return inner.update(drop, add);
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
        : net(clients, RecordSink::deliver, &records, registered, nullptr, kScheduleMode),
          stores(clients), queues(clients), counters(clients) {
        for (uint16_t i = 0; i < clients; ++i) {
            stores[i].app = &app;
            stores[i].client = uint16_t(i + 2);
            bootQueue(i);
        }
    }
    void bootQueue(size_t i) {
        queues[i] = PayloadQueue{};  // A reset starts with a new queue. begin() refuses one that is in use.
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
    fleet.net.runFrames(4);
    TEST_ASSERT_EQUAL_UINT(1, fleet.app.stored.size());
    TEST_ASSERT_EQUAL_UINT(0, fleet.queued());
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
    in.clientBeaconsMissing = fleet.net.client().link->beaconsMissing(
        fleet.net.now, kLinkLostBeacons, uint64_t(kLinkLostPeriods) * kAdaptivePeriodUs);
    TEST_ASSERT_EQUAL_INT(int(NodeState::LINK_LOST), int(nodeState(in)));
    fleet.net.power(0, true);  // The Gateway returns with a new session.
    fleet.records.filter().clear();
    fleet.net.runFrames(kPayloadQueueDepth + 6);
    fleet.assertAllStored();
    TEST_ASSERT_TRUE(fleet.net.client().link->telemetry().beaconMissedPeriods < kLinkLostPeriods);
}

void unreachable_client_is_reported_while_peers_deliver() {
    Fleet fleet(2);
    fleet.net.client(1).port->setNextSampleAt(1);  // Periodic source, due after its first DATA.
    fleet.submit(1);
    fleet.net.runFrames(4);
    TEST_ASSERT_EQUAL_UINT(1, fleet.app.perClient[3]);
    fleet.net.power(2, false);
    // Rotation Mode has no announced samples. It learns from the report rate that the silence is not normal.
    constexpr unsigned kPeriods = kScheduleMode == ScheduleMode::ADAPTIVE ? 12 : 48;
    for (unsigned frame = 0; frame < kPeriods; ++frame) {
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
        return cut && from == 0 && type == MessageType::BEACON && fleet.net.ackBeacon();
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

void lost_ack_and_two_restarts_deliver_newest_first_and_drain_the_store() {
    Fleet fleet(1);
    bool cut = true;
    bool dropped = false;
    fleet.net.drop = [&](MessageType type, size_t from, size_t, uint64_t) {
        if (!cut || from != 0 || type != MessageType::BEACON || !fleet.net.ackBeacon()) return false;
        dropped = true;
        return true;
    };
    fleet.submit(0);
    fleet.submit(0);
    const auto first = fleet.stores[0].inner.records[0];
    const auto second = fleet.stores[0].inner.records[1];
    for (unsigned i = 0; i < 10 && !dropped; ++i) fleet.net.runFrames(1);
    TEST_ASSERT_TRUE(dropped);
    const DurableApp::Key firstKey{2, first.stream, first.sequence};
    const DurableApp::Key secondKey{2, second.stream, second.sequence};
    TEST_ASSERT_EQUAL_UINT(1, fleet.app.stored.count(secondKey));  // The newest record goes first.
    TEST_ASSERT_EQUAL_UINT(0, fleet.stores[0].inner.pops);
    const auto offered = fleet.app.duplicateOffers;

    fleet.restartGateway();
    fleet.restartClient(0);
    TEST_ASSERT_EQUAL_UINT(2, fleet.queues[0].depth());
    cut = false;
    const auto deadline = fleet.net.now + 12 * uint64_t(kAdaptivePeriodUs);
    while (fleet.net.now < deadline && fleet.queues[0].depth()) fleet.net.tick();
    TEST_ASSERT_EQUAL_UINT(0, fleet.stores[0].inner.records.size());
    TEST_ASSERT_GREATER_THAN_UINT(offered, fleet.app.duplicateOffers);
    TEST_ASSERT_EQUAL_UINT(1, fleet.app.stored.count(firstKey));
    TEST_ASSERT_EQUAL_UINT(1, fleet.app.stored.count(secondKey));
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
    // Samples, resets, brownouts and jams draw from their own stream, so a
    // protocol change that alters the packet count cannot change the fault
    // schedule or skip the faults the last assertions require (ERR-119).
    soak::Rng schedule(20261211);
    uint64_t jamUntil = 0;
    unsigned gatewayResets = 0, clientResets = 0, brownouts = 0, injected = 0;
    fleet.net.drop = [&](MessageType, size_t, size_t, uint64_t at) { return at < jamUntil || rng.perMille(120); };
    fleet.net.delay = [&](MessageType, size_t) -> uint64_t { return rng.perMille(20) ? rng.below(150000) : 0; };
    for (unsigned frame = 0; frame < kFrames; ++frame) {
        const unsigned dataBefore = fleet.net.clientDataTx;
        for (size_t i = 0; i < kClients; ++i)
            if (frame + kDrainFrames < kFrames && schedule.perMille(700)) fleet.submit(i);
        const uint64_t end = (fleet.net.now / kAdaptivePeriodUs + 1) * kAdaptivePeriodUs;
        while (fleet.net.now < end) {
            fleet.net.tick();
            // Replays of any earlier packet, Beacons included, from any session:
            // the Beacon lattice (ADR-069, ERR-103) and the session floor
            // (ADR-071, ERR-105) refuse stale Beacons. The newest packet may
            // still be on air; a replay cannot precede it.
            if (rng.perMille(1) && fleet.net.history.size() > 1) {
                const auto& packet = fleet.net.history[rng.below(unsigned(fleet.net.history.size() - 1))];
                injected += fleet.net.inject(rng.below(kClients + 1), packet);
            }
            if (rng.perMille(1)) fleet.net.node(rng.below(kClients + 1)).pausedUntil = fleet.net.now + rng.below(200000);
        }
        // Each Client can launch at most once per Beacon;
        // a 15 s window can hold parts of two Gateway frames after a reset.
        TEST_ASSERT_TRUE_MESSAGE(fleet.net.clientDataTx - dataBefore <= 2 * (kClients),
                                 "DATA exceeds the scheduled slots");
        for (const auto& q : fleet.queues) TEST_ASSERT_TRUE(q.depth() <= kPayloadQueueDepth);
        if (frame + kDrainFrames < kFrames) {
            if (schedule.perMille(15)) { fleet.restartGateway(); ++gatewayResets; }
            if (schedule.perMille(30)) { fleet.restartClient(schedule.below(kClients)); ++clientResets; }
            if (schedule.perMille(8)) {
                fleet.restartGateway();
                for (size_t i = 0; i < kClients; ++i) fleet.restartClient(i);
                ++brownouts;
            }
            if (schedule.perMille(10)) jamUntil = fleet.net.now + uint64_t(2 + schedule.below(8)) * kAdaptivePeriodUs;
        } else {
            fleet.net.drop = nullptr;  // The faults end; the fleet drains.
            fleet.net.delay = nullptr;
        }
    }
    std::printf("STRESS,seed=20261210,schedule_seed=20261211,frames=%u,clients=%u,submitted=%u,queue_full=%u,stored=%u,offers=%u,"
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
    TEST_ASSERT_TRUE(fleet.app.duplicateOffers <= (gatewayResets + brownouts) * kClients * kPayloadQueueDepth);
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

struct AcceptAll {
    static SinkResult sink(void*, const PayloadDelivery&) { return SinkResult::ACCEPTED; }
};

// The first DATA the Client sends after time from, and when it starts.
uint64_t nextClientData(LinkPair& net, uint64_t until) {
    while (net.now < until) {
        net.tick();
        auto& radio = net.client().radio;
        if (radio.transmitting() && MessageType(radio.lastTx.bytes[3]) == MessageType::DATA)
            return radio.lastTxStartedAt;
    }
    return 0;
}

// ERR-103, fixed by the Beacon lattice (ADR-069). A Client that missed
// Beacon N receives a copy replayed later. A copy that starts outside the
// tolerance around N's lattice point is refused, so the Client sends no
// DATA on the attacker's timing; it requests in its slot after the next
// real Beacon. A copy inside the tolerance is indistinguishable from the
// original and can shift the DATA by at most that tolerance.
void missed_beacon_replay_moves_data_at_most_by_the_tolerance() {
    const uint32_t target = 3;
    const uint64_t tolerance = beaconToleranceUs(kAdaptivePeriodUs);
    for (const uint64_t replayDelay : {uint64_t(6000000), uint64_t(1000000), tolerance + 6000, uint64_t(30000)}) {
        LinkPair net(1, AcceptAll::sink, nullptr);
        uint64_t realBeaconEnd = 0, lastDelivered = 0;
        net.drop = [&](MessageType type, size_t, size_t to, uint64_t at) {
            if (type != MessageType::BEACON || to != 1) return false;
            if (get32(net.history.back().bytes + 16) != target) { lastDelivered = at; return false; }
            realBeaconEnd = at;
            return true;  // The Client misses Beacon 3.
        };
        net.runFrames(1);
        while (!realBeaconEnd) net.tick();
        const CapturedPacket beacon = net.history.back();
        const uint8_t sample[4] = {1, 2, 3, 4};
        TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(net.client().port->submit(sample, 4)));
        net.runUntil(realBeaconEnd + replayDelay);
        bool injected = false;
        while (!injected) { net.tick(); injected = net.inject(1, beacon); }
        const uint64_t replayedEnd = net.now - net.tickUs;
        const uint64_t sent = nextClientData(net, realBeaconEnd + 2 * kAdaptivePeriodUs);
        TEST_ASSERT_NOT_EQUAL(0, sent);
        if (replayDelay > tolerance) {
            // Refused: the DATA follows the next real Beacon, in its slot.
            TEST_ASSERT_TRUE(lastDelivered > replayedEnd);
            const uint64_t slot = lastDelivered + beacon_frame::kVerifyGapUs;
            TEST_ASSERT_TRUE_MESSAGE(sent >= slot && sent < slot + kLaunchUs + net.tickUs,
                                     "The Client requested outside the Gateway's calendar");
        } else {
            // Accepted: the shift stays inside the tolerance.
            const uint64_t slot = realBeaconEnd + beacon_frame::kVerifyGapUs;
            TEST_ASSERT_TRUE(sent >= slot);
            TEST_ASSERT_TRUE_MESSAGE(sent - slot <= tolerance + kLaunchUs + net.tickUs,
                                     "A replay inside the tolerance moved the DATA further than the tolerance");
        }
    }
}

// ERR-105, fixed by ordered Gateway sessions (ADR-071). Beacons of an
// older Gateway session, replayed in lattice order while the confirmed
// session is silent and after the Client has reset, carry a session number
// below the Client's saved floor. The Client refuses them before the
// signature check and sends nothing. When the Gateway returns with a new
// session, the Client confirms it and raises its floor.
void replayed_old_session_beacons_are_refused_by_the_session_floor() {
    LinkPair net(1, AcceptAll::sink, nullptr);
    const uint8_t sample[4] = {5, 6, 7, 8};
    net.runFrames(42);
    std::vector<CapturedPacket> old;  // Session 1 Beacons, in frame order.
    for (const auto& p : net.history) if (MessageType(p.bytes[3]) == MessageType::BEACON) old.push_back(p);
    TEST_ASSERT_TRUE(old.size() >= 40);
    TEST_ASSERT_EQUAL_UINT32(1, get32(old.front().bytes + 12));
    for (int session = 0; session < 2; ++session) {
        net.restart(0);
        TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(net.client().port->submit(sample, 4)));
        net.runFrames(4);
        TEST_ASSERT_FALSE(net.client().port->pending());
    }
    uint32_t lastBeaconSession = 0;  // Sessions are numbered 1, 2, 3.
    for (const auto& p : net.history)
        if (MessageType(p.bytes[3]) == MessageType::BEACON) lastBeaconSession = get32(p.bytes + 12);
    TEST_ASSERT_EQUAL_UINT32(3, lastBeaconSession);
    TEST_ASSERT_EQUAL_UINT32(3, net.client().security->sessionFloor());
    net.power(0, false);  // The confirmed session falls silent.
    net.restart(1);       // The Client resets; its floor is in flash.
    TEST_ASSERT_EQUAL_UINT32(3, net.client().security->sessionFloor());
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(net.client().port->submit(sample, 4)));
    net.runFrames(2);
    const unsigned transmitted = net.client().radio.successfulTxStarts;
    for (size_t i = 0; i < 40; ++i) {
        // Each replay ends one period after the previous one, on session 1's lattice.
        net.runUntil((net.now / kAdaptivePeriodUs + 1) * kAdaptivePeriodUs + 5000000);
        bool injected = false;
        while (!injected) { net.tick(); injected = net.inject(1, old[i]); }
        TEST_ASSERT_EQUAL_UINT64(0, nextClientData(net, net.now + 3000000));
    }
    TEST_ASSERT_EQUAL_UINT(transmitted, net.client().radio.successfulTxStarts);
    TEST_ASSERT_EQUAL_UINT32(0, net.client().link->telemetry().frame);
    net.power(0, true);  // A new Gateway session, number 4.
    // Its first Beacon comes 24 s after the start (ERR-276), and the exchange that confirms the session ends 55 s after it.
    net.runFrames(5);
    TEST_ASSERT_FALSE_MESSAGE(net.client().port->pending(), "The Client did not confirm the returning Gateway");
    TEST_ASSERT_EQUAL_UINT32(4, net.client().security->sessionFloor());
}

// ERR-284. The Gateway restarts and the Client hears one Beacon of the new session, then none. Until the next planned frame
// the status of the Client showed the frame number of the old session together with the new session number.
void the_status_shows_no_frame_of_an_older_session() {
    LinkPair net(1, AcceptAll::sink, nullptr);
    const uint8_t sample[4] = {5, 6, 7, 8};
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(net.client().port->submit(sample, 4)));
    net.runFrames(100);
    const auto before = net.client().link->telemetry();
    TEST_ASSERT_EQUAL_UINT32(1, before.session);
    TEST_ASSERT_GREATER_THAN_UINT32(90, before.frame);
    net.restart(0);
    unsigned heard = 0;
    net.drop = [&](MessageType type, size_t, size_t, uint64_t) { return type == MessageType::BEACON && ++heard > 1; };
    unsigned shown = 0;
    for (const auto end = net.now + 12 * uint64_t(kAdaptivePeriodUs); net.now < end;) {
        net.tick();
        const auto status = net.client().link->telemetry();
        if (status.session != 2) continue;
        ++shown;
        TEST_ASSERT_LESS_OR_EQUAL_UINT32(net.gateway().link->telemetry().frame, status.frame);
        TEST_ASSERT_GREATER_THAN_UINT32(0, status.frame);
    }
    TEST_ASSERT_GREATER_THAN_UINT(0, shown);
    TEST_ASSERT_GREATER_THAN_UINT(1, heard);
}

// ERR-119, ADR-079. After a reset a Client has its session floor but no
// lattice anchor. A stale copy of an older Beacon of the live session can
// become its first, unconfirmed anchor; every live Beacon then misses that
// lattice. Found by the SF-option stress run, where the Client stayed out
// for 110 periods. An unconfirmed anchor gives way to a newer frame after a
// period and a guard without an accepted Beacon, so the Client rejoins.
void stale_beacon_after_a_reset_cannot_lock_out_the_live_session() {
    LinkPair net(1, AcceptAll::sink, nullptr);
    const uint8_t sample[4] = {9, 8, 7, 6};
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(net.client().port->submit(sample, 4)));
    net.runFrames(42);
    TEST_ASSERT_FALSE(net.client().port->pending());  // The exchange confirmed session 1.
    std::vector<CapturedPacket> old;  // Session 1 Beacons, in frame order.
    for (const auto& p : net.history) if (MessageType(p.bytes[3]) == MessageType::BEACON) old.push_back(p);
    TEST_ASSERT_TRUE(old.size() >= 10);
    TEST_ASSERT_EQUAL_UINT32(1, net.client().security->sessionFloor());
    // Restart the Client right after a live Beacon, so the stale copy is
    // its first Beacon and the next live one is about one period away.
    net.runUntil((net.now / kAdaptivePeriodUs + 1) * kAdaptivePeriodUs + 2000000);
    net.restart(1);  // The Gateway stays in session 1; the Client keeps its floor.
    bool injected = false;
    while (!injected) { net.tick(); injected = net.inject(1, old[5]); }
    net.runUntil(net.now + 1000000);
    const uint32_t staleFrame = get32(old[5].bytes + 16);
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(staleFrame, net.client().link->telemetry().frame,
                                     "The stale copy was not the reset Client's first anchor");
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(net.client().port->submit(sample, 4)));
    net.runFrames(8);
    // The Gateway may already count the next lattice point.
    TEST_ASSERT_TRUE_MESSAGE(net.client().link->telemetry().frame + 1 >= net.gateway().link->telemetry().frame,
                             "The Client did not re-anchor to the live session");
    TEST_ASSERT_FALSE_MESSAGE(net.client().port->pending(), "The Client did not deliver after the stale anchor");
}

// A Client that has never confirmed a session has no floor. Beacons of an
// unconfirmed session elicit DATA that back off: 1, 1, 2, 4, 8 and then
// 16 periods apart, so replays cannot spend its airtime budget.
void data_to_an_unconfirmed_session_backs_off() {
    LinkPair net(1, AcceptAll::sink, nullptr);
    net.runFrames(42);
    std::vector<CapturedPacket> old;
    for (const auto& p : net.history) if (MessageType(p.bytes[3]) == MessageType::BEACON) old.push_back(p);
    TEST_ASSERT_TRUE(old.size() >= 40);
    net.power(0, false);
    net.restart(1);
    TEST_ASSERT_EQUAL_UINT32(0, net.client().security->sessionFloor());
    const uint8_t sample[4] = {5, 6, 7, 8};
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(net.client().port->submit(sample, 4)));
    net.runFrames(2);
    // Table slots and open slots back off apart, each after 1, 1, 2, 4, 8 and then 16 frames of 7.5 s.
    unsigned attempts = 0;
    for (size_t i = 0; i < 40; ++i) {
        net.runUntil((net.now / kAdaptivePeriodUs + 1) * kAdaptivePeriodUs + 5000000);
        bool injected = false;
        while (!injected) { net.tick(); injected = net.inject(1, old[i]); }
        if (nextClientData(net, net.now + 3000000)) ++attempts;
    }
    std::printf("CANDIDATE_BACKOFF,replays=40,attempts=%u\n", attempts);
    TEST_ASSERT_TRUE_MESSAGE(attempts >= 2 && attempts <= 12, "DATA to an unconfirmed session did not back off");
}

// A Client whose clock error exceeded the assumed drift would refuse every
// Beacon of its session. Without an accepted Beacon for an hour the anchor
// expires, so the lockout is bounded. Here the Client sees each Beacon 1 s
// late: refused after 10 min of silence, accepted after an hour.
void beacon_anchor_expires_after_an_hour_without_beacons() {
    for (const unsigned silentFrames : {40u, 241u}) {
        LinkPair net(1, AcceptAll::sink, nullptr);
        net.runFrames(2);
        const auto before = net.client().link->telemetry();
        const uint64_t silentUntil = net.now + uint64_t(silentFrames) * kAdaptivePeriodUs;
        bool late = false;
        net.drop = [&](MessageType type, size_t, size_t to, uint64_t at) {
            return type == MessageType::BEACON && to == 1 && at < silentUntil;
        };
        net.delay = [&](MessageType type, size_t to) -> uint64_t {
            late = late || (type == MessageType::BEACON && to == 1);
            return type == MessageType::BEACON && to == 1 ? 1000000 : 0;
        };
        net.runUntil(silentUntil + 2 * kAdaptivePeriodUs);
        TEST_ASSERT_TRUE(late);
        const auto after = net.client().link->telemetry();
        if (silentFrames * uint64_t(kAdaptivePeriodUs) < kBeaconAnchorLifetimeUs) {
            // The check before the signature refuses each late Beacon.
            TEST_ASSERT_EQUAL_UINT32(before.authenticated, after.authenticated);
        } else {
            TEST_ASSERT_TRUE(after.frame > before.frame + silentFrames);
        }
    }
}

// ERR-120: a Beacon that misses its lattice point spends no group's turn.
// Gateway stalls cover either the seal or only the launch of every third
// Beacon. Each Beacon on air must start where the previous one ended in the
// registry, so the rotation sweep loses no position.
void missed_beacon_launch_keeps_the_rotation_cursor() {
    constexpr uint16_t kClients = 10;
    LinkPair net(kClients, nullptr, nullptr, 0, nullptr, ScheduleMode::ROTATION);
    size_t seen = 0;
    unsigned beacons = 0, stalls = 0, skipped = 0;
    int expected = -1;
    uint32_t lastFrame = 0;
    uint64_t stallAt = 0, stallUntil = 0, holdFrom = 0, holdUntil = 0;
    while (net.now < 60 * uint64_t(kAdaptivePeriodUs)) {
        net.gateway().radio.admitFrames = !(net.now >= holdFrom && net.now < holdUntil);
        if (stallAt && net.now >= stallAt) {
            net.gateway().pausedUntil = stallUntil;
            stallAt = 0;
            ++stalls;
        }
        net.tick();
        for (; seen < net.history.size(); ++seen) {
            const auto& packet = net.history[seen];
            if (MessageType(packet.bytes[3]) != MessageType::BEACON) continue;
            beacon_frame::v10::Beacon roster;
            TEST_ASSERT_TRUE(beacon_frame::v10::decode(packet.bytes + kHeaderSize, packet.bytes[26], roster));
            TEST_ASSERT_TRUE(roster.n > 0);
            const int first = roster.entries[0].position;
            if (expected >= 0) TEST_ASSERT_EQUAL_INT_MESSAGE(expected, first, "A missed Beacon lost its group's turn");
            expected = (roster.entries[roster.n - 1].position + 1) % kClients;
            const auto frame = get32(packet.bytes + 16);
            const uint32_t span = beacon_frame::v10::kMinFrames;
            if (lastFrame && frame > lastFrame + span) skipped += frame - lastFrame - span;
            lastFrame = frame;
            // The launch tick is the lattice point within one tick.
            const uint64_t lattice = net.now - net.tickUs + kAdaptivePeriodUs;
            if (++beacons % 3 == 0) {
                const bool seal = beacons % 2 == 0;
                stallAt = lattice - (seal ? kBeaconSealLeadUs + 4 * net.tickUs : net.tickUs / 2);
                stallUntil = lattice + kBeaconLaunchUs + 2 * net.tickUs;
            } else if (beacons % 7 == 0) {
                holdFrom = lattice - beacon_frame::kTailUs - beacon_frame::kPrepareUs - 2 * net.tickUs;
                holdUntil = lattice + kBeaconLaunchUs;
            }
        }
    }
    std::printf("ROTATION_STALLS,beacons=%u,stalls=%u,skipped=%u,deferrals=%lu\n", beacons, stalls, skipped,
                static_cast<unsigned long>(net.gateway().link->telemetry().airtimeDeferrals));
    TEST_ASSERT_TRUE(stalls >= 8);
    TEST_ASSERT_TRUE(skipped >= 8);  // The stalls really cost lattice points.
    TEST_ASSERT_TRUE(beacons >= 30);
    TEST_ASSERT_TRUE(net.gateway().link->telemetry().airtimeDeferrals > 0);
}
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
    RUN_TEST(lost_ack_and_two_restarts_deliver_newest_first_and_drain_the_store);
    RUN_TEST(repeated_brownouts_lose_nothing_durable);
    RUN_TEST(long_randomized_stress_keeps_every_invariant);
    RUN_TEST(soak_with_brownouts_and_jamming_keeps_calendar_and_ack_meaning);
    RUN_TEST(missed_beacon_replay_moves_data_at_most_by_the_tolerance);
    RUN_TEST(replayed_old_session_beacons_are_refused_by_the_session_floor);
    RUN_TEST(the_status_shows_no_frame_of_an_older_session);
    RUN_TEST(stale_beacon_after_a_reset_cannot_lock_out_the_live_session);
    RUN_TEST(data_to_an_unconfirmed_session_backs_off);
    RUN_TEST(beacon_anchor_expires_after_an_hour_without_beacons);
    RUN_TEST(missed_beacon_launch_keeps_the_rotation_cursor);
    return UNITY_END();
}
