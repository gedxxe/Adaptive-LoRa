// SPDX-License-Identifier: GPL-3.0-only
#include <Arduino.h>
#include <unity.h>
#include "../support/link_pair.h"
#include "../support/schedule_replay.h"
#include "common/radio/radio_hardware.h"
#include "app/health_report.h"
#include "app/record_filter.h"

using namespace adaptive_lora;
using namespace adaptive_lora::test;
namespace bf = beacon_frame;

namespace adaptive_lora {
struct MulticlientLinkTestAccess {
    static void putFrameAtWrap(MulticlientLink& link) { link.nextFrame_ = UINT32_MAX; }
    static demand_schedule::Client* demand(MulticlientLink& link) { return link.demand_; }
    static uint64_t firstSlotClose(const MulticlientLink& link) {
        const auto& entry = link.beacon_.entries[0];
        return link.slotStart_ + bf::dataAir(entry.ceiling, entry.sf) + kLaunchUs;
    }
    static uint64_t firstSlotStart(const MulticlientLink& link) { return link.slotStart_; }
    static uint64_t reference(const MulticlientLink& link) { return link.anchorStart_; }
    static void confirmAnchor(MulticlientLink& link) { link.confirmed_ = true; }
    static const demand_schedule::Link& dataLink(const MulticlientLink& link, uint16_t position) { return link.peers_[position].link; }
    static bool spare(const MulticlientLink& link) { return link.spare_; }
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
class BeaconClock {
public:
    explicit BeaconClock(regulatory::Installation site = attenuatedSite())
        : pair(1, nullptr, nullptr, 1, nullptr, ScheduleMode::ADAPTIVE, site) {
        host_clock::set(0);
        pair.client().link->update(0, {});
        session = pair.gateway().security->newBoot(0);
        TEST_ASSERT_NOT_EQUAL(0, session);
    }

    void deliver(uint32_t frame, uint64_t start) {
        CapturedPacket packet;
        TEST_ASSERT_TRUE(pair.gateway().security->sealBeacon({session, frame}, beacon_frame::Beacon{}, packet.bytes, packet.length));
        last = packet;
        receive(packet, start);
    }

    void receive(const CapturedPacket& packet, uint64_t start) {
        auto& client = pair.client();
        TEST_ASSERT_TRUE(client.radio.receiving());
        host_clock::set(start + airAtSf(packet.length, kControlSf));
        client.link->update(start + airAtSf(packet.length, kControlSf), client.radio.deliver(packet));
    }

    LinkPair pair;
    uint32_t session;
    CapturedPacket last;
};

void search_and_display_follow_an_observed_beacon_pace() {
    auto limited = attenuatedSite();
    limited.profile = regulatory::ProfileId::ID_920_923;
    limited.revision = regulatory::find(limited.profile)->revision;
    constexpr uint64_t start = kAdaptivePeriodUs;
    constexpr uint64_t air = bf::beaconAir(0, 0, 0);
    for (const auto site : {attenuatedSite(), limited}) {
        const bool limitedPace = site.profile == limited.profile;
        BeaconClock clock(site);
        auto& link = *clock.pair.client().link;
        TEST_ASSERT_TRUE(link.searchingForBeacon(0));
        clock.deliver(1, start);
        TEST_ASSERT_EQUAL(!limitedPace, link.searchingForBeacon(start + air + 31000000));
        const uint32_t steps = limitedPace ? 5 : 1;
        const uint64_t gap = uint64_t(steps) * kAdaptivePeriodUs;
        const uint64_t second = start + gap;
        clock.deliver(1 + steps, second);
        TEST_ASSERT_EQUAL_UINT32(1 + steps, link.telemetry().frame);
        TEST_ASSERT_FALSE(link.searchingForBeacon(second + air + gap + 1));
        TEST_ASSERT_FALSE(link.searchingForBeacon(second + air + 2 * gap));
        TEST_ASSERT_TRUE(link.searchingForBeacon(second + air + 2 * gap + 1));
        TEST_ASSERT_FALSE(link.safeToRefreshDisplay(second + kAdaptivePeriodUs, 1000));
        TEST_ASSERT_TRUE(link.safeToRefreshDisplay(second + kAdaptivePeriodUs + 3000000, 1000));
        TEST_ASSERT_FALSE(link.safeToRefreshDisplay(second + 2 * kAdaptivePeriodUs - 1000, 1000));
    }
}

// A lost Beacon makes the Gateway look slower than it is.
void lost_beacons_do_not_stretch_the_loss_deadline() {
    auto limited = attenuatedSite();
    limited.profile = regulatory::ProfileId::ID_920_923;
    limited.revision = regulatory::find(limited.profile)->revision;
    constexpr uint64_t start = kAdaptivePeriodUs, floor = 8 * uint64_t(kAdaptivePeriodUs);
    constexpr uint64_t air = bf::beaconAir(0, 0, 0);
    for (const auto site : {attenuatedSite(), limited}) {
        const bool limitedPace = site.profile == limited.profile;
        BeaconClock clock(site);
        auto& link = *clock.pair.client().link;
        const uint32_t pace = limitedPace ? 5 : 1;
        clock.deliver(1, start);
        clock.deliver(1 + pace, start + pace * uint64_t(kAdaptivePeriodUs));
        const uint64_t last = start + (41 + pace) * uint64_t(kAdaptivePeriodUs);
        clock.deliver(42 + pace, last);
        TEST_ASSERT_EQUAL_UINT32(42 + pace, link.telemetry().frame);
        const uint64_t longest = (limitedPace ? 9 : 1) * uint64_t(kAdaptivePeriodUs);
        const auto lost = std::max(floor, 3 * longest);
        TEST_ASSERT_FALSE(link.searchingForBeacon(last + air + 2 * longest));
        TEST_ASSERT_TRUE(link.searchingForBeacon(last + air + 2 * longest + 1));
        TEST_ASSERT_FALSE(link.beaconsMissing(last + air + lost, 3, floor));
        TEST_ASSERT_TRUE(link.beaconsMissing(last + air + lost + 1, 3, floor));
    }
}

void beacons_are_not_missing_before_the_radio_has_listened() {
    LinkPair pair(1, nullptr, nullptr);
    auto& link = *pair.client().link;
    constexpr uint64_t released = 240000000, floor = 120000000;
    TEST_ASSERT_FALSE(link.beaconsMissing(released, 3, floor));
    TEST_ASSERT_TRUE(link.searchingForBeacon(released));
    host_clock::set(released);
    link.update(released, {});
    TEST_ASSERT_FALSE(link.beaconsMissing(released + floor, 3, floor));
    TEST_ASSERT_TRUE(link.beaconsMissing(released + floor + 1, 3, floor));
}

void beacon_reference_tracks_drift_but_not_launch_jitter() {
    constexpr uint64_t start = 4 * uint64_t(kAdaptivePeriodUs);
    constexpr uint64_t drift = kAdaptivePeriodUs / (1000000 / kClockDriftPpm);
    for (const int direction : {-1, 1}) {
        BeaconClock clock;
        auto& link = *clock.pair.client().link;
        const uint64_t gap = direction < 0 ? kAdaptivePeriodUs - drift : kAdaptivePeriodUs + drift;
        clock.deliver(1, start);
        clock.deliver(2, start + gap + kBeaconLaunchUs);
        TEST_ASSERT_LESS_OR_EQUAL_UINT64(start + kAdaptivePeriodUs + drift, MulticlientLinkTestAccess::reference(link));
        clock.deliver(3, start + 2 * gap);
        clock.deliver(4, start + 3 * gap + kBeaconLaunchUs);
        TEST_ASSERT_EQUAL_UINT32(4, link.telemetry().frame);
    }

    BeaconClock late;
    auto& link = *late.pair.client().link;
    late.deliver(1, start + 2 * kBeaconToleranceUs);
    late.deliver(2, start + kAdaptivePeriodUs);
    TEST_ASSERT_EQUAL_UINT64(start + kAdaptivePeriodUs, MulticlientLinkTestAccess::reference(link));
    late.deliver(3, start + 2 * kAdaptivePeriodUs);
    TEST_ASSERT_EQUAL_UINT32(3, link.telemetry().frame);
}

void beacon_order_survives_losing_the_radio_anchor() {
    constexpr uint64_t start = kAdaptivePeriodUs;
    for (const bool restart : {false, true}) {
        BeaconClock clock;
        auto& client = clock.pair.client();
        clock.deliver(7, start);
        const auto duplicate = clock.last;
        uint64_t at = start + kBeaconAnchorLifetimeUs + 1000000;
        if (restart) {
            client.radio = FakeRadioTransport{};
            client.link->radioRestarted();
            at = start + 2 * kAdaptivePeriodUs;
        }
        host_clock::set(at);
        client.link->update(at, {});
        const auto authenticated = client.link->telemetry().authenticated;
        clock.receive(duplicate, at + 1000);
        TEST_ASSERT_EQUAL_UINT32(authenticated, client.link->telemetry().authenticated);
        clock.deliver(8, at + kAdaptivePeriodUs);
        TEST_ASSERT_EQUAL_UINT32(8, client.link->telemetry().frame);
    }
}

void nearby_session_change_requires_a_confirmed_anchor_to_wait() {
    constexpr uint64_t start = kAdaptivePeriodUs;
    for (const bool confirmed : {false, true}) {
        BeaconClock clock;
        auto& link = *clock.pair.client().link;
        clock.deliver(10, start);
        if (confirmed) MulticlientLinkTestAccess::confirmAnchor(link);
        const auto prior = clock.session;
        clock.session = clock.pair.gateway().security->newBoot(prior);
        TEST_ASSERT_GREATER_THAN_UINT32(prior, clock.session);
        clock.deliver(1, start + kAdaptivePeriodUs / 2);
        TEST_ASSERT_EQUAL_UINT32(confirmed ? prior : clock.session, link.telemetry().session);
    }
}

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

// After a Gateway start no Client is confirmed. Each refusal doubles the wait of the Client.
// These waits are neither a dead Client nor a weak link.
void refusing_store_does_not_make_unconfirmed_clients_unreachable() {
    constexpr unsigned kClients = 8, kRefusedFrames = 40;
    constexpr uint64_t kReportUs = 300000000;
    Sink sink{true};
    LinkPair pair(kClients, Sink::deliver, &sink);
    pair.snrDb = 5;
    auto& gateway = *pair.gateway().link;
    const float startBias = MulticlientLinkTestAccess::dataLink(gateway, 0).bias;
    uint64_t next[kClients]{};
    uint16_t number = 0;
    const auto frame = [&] {
        for (unsigned i = 0; i < kClients; ++i) {
            if (pair.now < next[i]) continue;
            next[i] = pair.now + kReportUs + (next[i] ? 0 : i * uint64_t(kAdaptivePeriodUs));
            auto& client = pair.client(i);
            if (!client.port->pending()) submit(client, ++number);
            client.port->setNextSampleAt(next[i]);
        }
        pair.runFrames(1);
        HealthInputs health;
        health.gateway = health.hasLink = true;
        health.registered = kClients;
        health.link = gateway.telemetry();
        TEST_ASSERT_EQUAL_UINT(0, health.link.unreachableClients);
        TEST_ASSERT_EQUAL_INT(int(NodeState::OK), int(nodeState(health)));
        for (uint16_t i = 0; i < kClients; ++i)
            TEST_ASSERT_TRUE(MulticlientLinkTestAccess::dataLink(gateway, i).bias <= startBias);
    };
    for (unsigned i = 0; i < kRefusedFrames; ++i) frame();
    TEST_ASSERT_GREATER_OR_EQUAL_UINT(3 * kClients, sink.calls);
    TEST_ASSERT_EQUAL_UINT32(0, gateway.telemetry().accepted);
    sink.refuse = false;
    // An unconfirmed Client waits at most 16 frames. A Beacon confirms at most six of them,
    // so the other two of a full round need a second wait.
    const auto framesUntil = [&](auto done) {
        unsigned frames = 0;
        for (uint16_t i = 0; i < kClients; ++i)
            while (!done(i) && frames < 60) { frame(); ++frames; }
        return frames;
    };
    const auto stored = framesUntil([&](uint16_t i) { return MulticlientLinkTestAccess::demand(gateway)[i].delivered(); });
    TEST_ASSERT_LESS_OR_EQUAL_UINT(17, stored);
    const auto confirmed = framesUntil([&](uint16_t i) { return pair.client(i).link->telemetry().accepted > 0; });
    TEST_ASSERT_LESS_OR_EQUAL_UINT(34, stored + confirmed);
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
           bf::calendarUs(bf::beaconAir(maxSlots + 1, bf::kMaxSlots, 1), slot * (maxSlots + 1)) <= bf::kAdaptivePeriodUs)
        ++maxSlots;
    uint8_t expected[128];
    demand_schedule::order(input, 128, 1, 1, (128 + maxSlots - 1) / maxSlots, true, expected);
    for (uint8_t i = 0; i < roster.n; ++i)
        TEST_ASSERT_EQUAL_UINT8(expected[i], roster.entries[i].position);
}

void rotation_checks_priority_past_the_first_omitted_client() {
    constexpr uint16_t population = 32;
    for (const bool due : {false, true}) {
        LinkPair pair(1, nullptr, nullptr, population, nullptr, ScheduleMode::ROTATION);
        pair.tick();  // Open a session before populating demand.
        auto& gateway = *pair.gateway().link;
        auto* demand = MulticlientLinkTestAccess::demand(gateway);
        for (uint16_t p = 0; p < population; ++p) {
            demand[p].flags = demand_schedule::Client::kKnownDue;
            demand[p].nextDue = 2;
        }
        if (due) demand[population - 1].nextDue = 1;
        pair.runUntil(bf::kRestartHoldUs + 1000000);

        TEST_ASSERT_EQUAL_UINT(1, pair.history.size());
        const auto& packet = pair.history.front();
        bf::Beacon beacon;
        TEST_ASSERT_TRUE(bf::decode(packet.bytes + kHeaderSize, packet.bytes[26], beacon));
        TEST_ASSERT_EQUAL_UINT8(21, beacon.n);
        for (uint8_t slot = 0; slot < beacon.n; ++slot)
            TEST_ASSERT_EQUAL_UINT8(slot, beacon.entries[slot].position);
        TEST_ASSERT_EQUAL(!due, MulticlientLinkTestAccess::spare(gateway));
    }
}

void client_counts_failed_beacons_but_ignores_peer_data() {
    LinkPair pair(2, nullptr, nullptr);
    submit(pair.client());
    while (!pair.clientDataTx && pair.now < 3 * kAdaptivePeriodUs) pair.tick();
    TEST_ASSERT_EQUAL_UINT(1, pair.clientDataTx);
    auto packet = pair.history.back();
    TEST_ASSERT_EQUAL_UINT8(uint8_t(MessageType::DATA), packet.bytes[3]);
    TEST_ASSERT_EQUAL_UINT8(kControlSf, pair.client().radio.sf);
    pair.runUntil(pair.now + airAtSf(packet.length, kControlSf));

    auto& listener = pair.client(1);
    TEST_ASSERT_EQUAL_UINT8(kControlSf, listener.radio.sf);
    const auto before = listener.link->telemetry().authDrops;
    TEST_ASSERT_TRUE(pair.inject(2, packet));  // The fake channel filters peer DATA.
    pair.tick();
    TEST_ASSERT_EQUAL_UINT32(before, listener.link->telemetry().authDrops);
    packet.bytes[3] = uint8_t(MessageType::BEACON);
    TEST_ASSERT_TRUE(pair.inject(2, packet));
    pair.tick();
    TEST_ASSERT_EQUAL_UINT32(before + 1, listener.link->telemetry().authDrops);
}

void client_airtime_refusal_preserves_sample_and_applies_sampler_hint() {
    Sink sink;
    LinkPair pair(1, Sink::deliver, &sink);
    unsigned waitEvents = 0;
    pair.serialCapture = [&](size_t node, const std::string& line) {
        if (node != 1 || line.find("event=V8_DATA_TX,") == std::string::npos ||
            line.find(",result=airtime_wait\n") == std::string::npos) return;
        const auto current = pair.client().link->telemetry();
        TEST_ASSERT_TRUE(line.find(",source_id=2,destination_id=1,sequence=0,") != std::string::npos);
        TEST_ASSERT_TRUE(line.find(",boot_id=" + std::to_string(pair.client().security->clientBoot()) + ",") != std::string::npos);
        TEST_ASSERT_TRUE(line.find(",frame_id=" + std::to_string(current.frame) + ",") != std::string::npos);
        TEST_ASSERT_TRUE(line.find(",session=" + std::to_string(current.session) + ",") != std::string::npos);
        ++waitEvents;
    };
    submit(pair.client());
    constexpr uint64_t nextSample = 75000000;
    pair.client().port->setNextSampleAt(nextSample);
    pair.client().radio.admitFrames = false;
    pair.runFrames(3);
    TEST_ASSERT_EQUAL_UINT(0, pair.clientDataTx);
    TEST_ASSERT_TRUE(pair.client().port->pending());
    TEST_ASSERT_TRUE(pair.client().link->telemetry().airtimeWaiting);
    TEST_ASSERT_GREATER_THAN_UINT(0, waitEvents);
    TEST_ASSERT_EQUAL_UINT(pair.client().link->telemetry().airtimeDeferrals, waitEvents);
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

unsigned missesAfterReceiveEvent(const RadioEvent& event, uint32_t beforeClose = 0) {
    LinkPair pair(1, nullptr, nullptr);
    const auto start = runToBeacon(pair);
    pair.runUntil(start + 1200000);
    auto& gateway = pair.gateway();
    const auto close = MulticlientLinkTestAccess::firstSlotClose(*gateway.link);
    pair.runUntil(close - 50000);
    TEST_ASSERT_TRUE(gateway.radio.receiving());
    gateway.radio.mode = FakeRadioTransport::Mode::IDLE;
    host_clock::set(close - beforeClose);
    gateway.link->update(close - beforeClose, event);
    if (beforeClose) {
        host_clock::set(close);
        gateway.link->update(close, {});
    }
    return MulticlientLinkTestAccess::demand(*gateway.link)[0].unanswered;
}

void crc_failure_counts_as_an_unanswered_poll() {
    const RadioEvent crc{RadioEventType::CRC_ERROR, radio_status::crcMismatch};
    TEST_ASSERT_EQUAL_UINT(1, missesAfterReceiveEvent(crc, 20000));
    TEST_ASSERT_EQUAL_UINT(1, missesAfterReceiveEvent(crc));
}

// A packet that ends 10 ms before the slot closes the receiver. The poll counts
// only if the loop arms the receiver again before the slot starts.
void late_rearm_after_an_early_packet_is_not_an_unanswered_poll() {
    for (const bool late : {false, true}) {
        LinkPair pair(1, nullptr, nullptr);
        const auto start = runToBeacon(pair);
        pair.runUntil(start + 700000);
        auto& gateway = pair.gateway();
        const auto slot = MulticlientLinkTestAccess::firstSlotStart(*gateway.link);
        const auto close = MulticlientLinkTestAccess::firstSlotClose(*gateway.link);
        pair.runUntil(slot - 10000);
        TEST_ASSERT_TRUE(gateway.radio.receiving());
        auto crc = gateway.radio.error(RadioEventType::CRC_ERROR, radio_status::crcMismatch);
        crc.hasCompletionTime = true;
        crc.completionUs = slot - 10000;
        const auto seen = late ? slot + 100000 : slot - 6000;
        for (const auto at : {seen, seen + 2000, close}) {
            host_clock::set(at);
            gateway.link->update(at, at == seen ? crc : RadioEvent{});
        }
        TEST_ASSERT_EQUAL_UINT(late ? 0 : 1, MulticlientLinkTestAccess::demand(*gateway.link)[0].unanswered);
    }
}

// The receiver opens again before the slot starts, but the next loop runs after the start.
// The Gateway listened, so the poll counts. A receiver that opened after the start does not.
void rearm_just_before_the_slot_counts_without_another_loop() {
    for (const bool late : {false, true}) {
        LinkPair pair(1, nullptr, nullptr);
        const auto start = runToBeacon(pair);
        pair.runUntil(start + 700000);
        auto& gateway = pair.gateway();
        const auto slot = MulticlientLinkTestAccess::firstSlotStart(*gateway.link);
        const auto close = MulticlientLinkTestAccess::firstSlotClose(*gateway.link);
        pair.runUntil(slot - 10000);
        TEST_ASSERT_TRUE(gateway.radio.receiving());
        auto crc = gateway.radio.error(RadioEventType::CRC_ERROR, radio_status::crcMismatch);
        crc.hasCompletionTime = true;
        crc.completionUs = slot - 10000;
        // Late: the loop began before the slot, but the clock has passed its start at the rearm.
        host_clock::set(late ? slot + 1 : slot - 5000);
        gateway.link->update(slot - 6000, crc);
        TEST_ASSERT_TRUE(gateway.radio.receiving());
        for (const auto at : {slot + 1000, close}) {
            host_clock::set(at);
            gateway.link->update(at, {});
        }
        TEST_ASSERT_EQUAL_UINT(late ? 0 : 1, MulticlientLinkTestAccess::demand(*gateway.link)[0].unanswered);
    }
}

void unusable_packets_count_as_unanswered_polls() {
    RadioEvent unexpected{RadioEventType::RX_DONE};
    unexpected.length = kHeaderSize;
    TEST_ASSERT_EQUAL_UINT(1, missesAfterReceiveEvent(unexpected, 20000));
    TEST_ASSERT_EQUAL_UINT(1, missesAfterReceiveEvent(unexpected));
    RadioEvent small{RadioEventType::ERROR, radio_status::packetTooLong};
    small.length = kHeaderSize - 1;
    TEST_ASSERT_EQUAL_UINT(1, missesAfterReceiveEvent(small));
    TEST_ASSERT_EQUAL_UINT(0, missesAfterReceiveEvent({RadioEventType::RX_TIMEOUT, radio_status::rxTimeout}));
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

struct Replay {
    static constexpr uint16_t kPositions = 128;
    ScheduleReplay rule{kPositions, kDefaultPayloadCeiling};
    RecordFilter filter;

    static SinkResult deliver(void* context, const PayloadDelivery& packet) {
        auto& self = *static_cast<Replay*>(context);
        auto& r = self.rule.results[packet.sequence];
        r.stream = get32(packet.bytes);
        r.record = get16(packet.bytes + 4);
        const auto p = registryPosition(packet.source, 1);
        const auto verdict = self.filter.check(p, r.stream, r.record);
        if (verdict == RecordFilter::Verdict::DUPLICATE) return SinkResult::DUPLICATE;
        TEST_ASSERT_EQUAL(int(RecordFilter::Verdict::NEW), int(verdict));
        self.filter.accept(p, r.stream, r.record);
        r.fresh = true;
        return SinkResult::ACCEPTED;
    }
    void check(const CapturedPacket& packet) {
        bf::Beacon sent;
        TEST_ASSERT_TRUE(bf::decode(packet.bytes + kHeaderSize, packet.bytes[26], sent));
        rule.check(get32(packet.bytes + 16), sent);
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
        auto& h = replay.rule.results[packet.bytes[20]];
        h.valid = true;
        h.confirmed = packet.bytes[27];
        h.boot = get32(packet.bytes + kHeaderSize);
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
    std::printf("REPLAY,frames=%u,answers=%u,silent=%u,full=%u,sf10=%u,longest=%u,bound=%u\n", unsigned(replay.rule.turn),
                replay.rule.answers, replay.rule.silent, replay.rule.full, replay.rule.raised, unsigned(replay.rule.longest), 2u * replay.rule.sweep);
    TEST_ASSERT_GREATER_THAN_UINT(90, replay.rule.turn);
    TEST_ASSERT_GREATER_THAN_UINT(100, replay.rule.answers);
    TEST_ASSERT_GREATER_THAN_UINT(0, replay.rule.full);
    TEST_ASSERT_LESS_THAN_UINT(replay.rule.turn, replay.rule.full);
    TEST_ASSERT_LESS_OR_EQUAL_UINT(2 * replay.rule.sweep, replay.rule.longest);
}

// The Gateway hears DATA at most once for each Beacon. Under a duty limit that is every 75 s
// and more, so its display must measure the age of the last DATA in Beacon spacings.
void gateway_freshness_follows_the_beacon_spacing() {
    Sink sink;
    auto site = attenuatedSite();
    site.profile = regulatory::ProfileId::ID_920_923;
    site.revision = regulatory::find(site.profile)->revision;
    LinkPair pair(1, Sink::deliver, &sink, 0, nullptr, kScheduleMode, site);
    pair.tickUs = 4000;
    uint16_t number = 0;
    unsigned stale = 0;
    const auto freshness = [&] { return pair.gateway().link->telemetry().freshness(pair.now); };
    while (sink.calls < 8 && pair.now < 60 * uint64_t(kAdaptivePeriodUs)) {
        if (!pair.client().port->pending()) submit(pair.client(), ++number);
        pair.tick();
        stale += sink.calls && freshness() == LinkFreshness::STALE;
    }
    TEST_ASSERT_EQUAL_UINT(8, sink.calls);
    TEST_ASSERT_GREATER_THAN_UINT64(30 * uint64_t(kAdaptivePeriodUs), pair.now);  // The Beacons were spaced.
    TEST_ASSERT_EQUAL_UINT(0, stale);
    pair.power(1, false);
    pair.runFrames(11);  // Two spacings of 75 s without DATA.
    TEST_ASSERT_EQUAL(int(LinkFreshness::STALE), int(freshness()));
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

// The prediction for the two-board test in docs/en/EXPERIMENT_PROCEDURES.md: one Client exists,
// the registry holds many, and the modes differ in how often the live Client gets a slot.
struct Share {
    float slots = 0, worst = 0;  // Share of sent frames, and longest wait in sent frames.
    unsigned accepted = 0, returned = 0;  // Frames from power-on to the next acceptance.
};
Share shareOfOneLiveClient(uint16_t registered, ScheduleMode mode, unsigned lossPercent, bool duty) {
    constexpr unsigned kWarmup = 20, kFrames = 120, kOff = 40;
    Sink sink;
    auto site = attenuatedSite();
    if (duty) {  // The Beacons are spaced for 1 %.
        site.profile = regulatory::ProfileId::ID_920_923;
        site.revision = regulatory::find(site.profile)->revision;
    }
    LinkPair pair(1, Sink::deliver, &sink, registered, nullptr, mode, site);
    pair.tickUs = 4000;
    pair.snrDb = 5;
    soak::Rng rng(registered + lossPercent);
    pair.drop = [&](MessageType, size_t, size_t, uint64_t) { return rng.below(100) < lossPercent; };
    uint16_t number = 0;
    unsigned turn = 0, last = 0, slots = 0, start = 0;
    size_t seen = 0;
    Share share;
    const auto run = [&](unsigned until) {
        while (turn < until) {
            if (pair.client().powered && !pair.client().port->pending()) submit(pair.client(), ++number);
            pair.client().port->setNextSampleAt(pair.now + 3000000);
            pair.tick();
            for (; seen < pair.history.size(); ++seen) {
                const auto& packet = pair.history[seen];
                if (packet.bytes[3] != uint8_t(MessageType::BEACON)) continue;
                bf::Beacon beacon;
                TEST_ASSERT_TRUE(bf::decode(packet.bytes + kHeaderSize, packet.bytes[26], beacon));
                ++turn;
                for (uint8_t i = 0; i < beacon.n; ++i) {
                    if (beacon.entries[i].position) continue;
                    if (turn > kWarmup && turn <= kFrames) {
                        ++slots;
                        share.worst = std::max(share.worst, float(turn - last));
                    }
                    last = turn;
                }
            }
        }
    };
    run(kFrames);
    share.slots = float(slots) / (kFrames - kWarmup);
    share.accepted = sink.calls;
    const auto hours = double(pair.now) / 3.6e9;
    pair.power(1, false);
    run(kFrames + kOff);
    pair.power(1, true);
    start = turn;
    const auto before = sink.calls;
    while (sink.calls == before && turn < start + 60) run(turn + 1);
    share.returned = turn - start;
    std::printf("ONE_LIVE,registered=%u,mode=%s,duty=%u,loss_percent=%u,hours=%.1f,slot_share=%.2f,longest_wait=%.0f,accepted=%u,return_frames=%u\n",
                unsigned(registered), scheduleModeName(mode), unsigned(duty), lossPercent, hours, share.slots, share.worst, share.accepted,
                share.returned);
    return share;
}
void one_live_client_among_many_gets_more_slots_in_adaptive_mode() {
    for (const bool duty : {false, true})
        for (const uint16_t registered : {uint16_t(64), uint16_t(128)})
            for (const unsigned loss : {0u, 20u}) {
                const auto adaptive = shareOfOneLiveClient(registered, ScheduleMode::ADAPTIVE, loss, duty);
                const auto rotation = shareOfOneLiveClient(registered, ScheduleMode::ROTATION, loss, duty);
                TEST_ASSERT_TRUE(adaptive.slots > 2 * rotation.slots);
                TEST_ASSERT_TRUE(adaptive.accepted > rotation.accepted);
            }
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
    RUN_TEST(rotation_checks_priority_past_the_first_omitted_client);
    RUN_TEST(client_counts_failed_beacons_but_ignores_peer_data);
    RUN_TEST(search_and_display_follow_an_observed_beacon_pace);
    RUN_TEST(crc_failure_counts_as_an_unanswered_poll);
    RUN_TEST(unusable_packets_count_as_unanswered_polls);
    RUN_TEST(lost_beacons_do_not_stretch_the_loss_deadline);
    RUN_TEST(beacons_are_not_missing_before_the_radio_has_listened);
    RUN_TEST(refusing_store_does_not_make_unconfirmed_clients_unreachable);
    RUN_TEST(rearm_just_before_the_slot_counts_without_another_loop);
    RUN_TEST(late_rearm_after_an_early_packet_is_not_an_unanswered_poll);
    RUN_TEST(beacon_reference_tracks_drift_but_not_launch_jitter);
    RUN_TEST(beacon_order_survives_losing_the_radio_anchor);
    RUN_TEST(nearby_session_change_requires_a_confirmed_anchor_to_wait);
    RUN_TEST(client_airtime_refusal_preserves_sample_and_applies_sampler_hint);
    RUN_TEST(hint_counts_from_the_beacon_start);
    RUN_TEST(record_made_after_the_beacon_uses_its_slot);
    RUN_TEST(empty_payload_is_refused_and_a_backlog_asks_for_the_next_frame);
    RUN_TEST(queue_storage_may_be_written_until_shortly_before_the_slot);
    RUN_TEST(firmware_follows_the_model_rule_and_the_bound_over_many_frames);
    RUN_TEST(gateway_freshness_follows_the_beacon_spacing);
    RUN_TEST(one_live_client_among_many_gets_more_slots_in_adaptive_mode);
    return UNITY_END();
}
