// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#include <Arduino.h>
#include <unity.h>
#include "../support/link_pair.h"
#include "common/protocol/span_schedule.h"
#include "common/radio/radio_hardware.h"
#include "app/health_report.h"
#include "app/record_filter.h"

using namespace adaptive_lora;
using namespace adaptive_lora::test;
namespace bf = beacon_frame;
namespace v10 = beacon_frame::v10;

namespace adaptive_lora {
struct MulticlientLinkTestAccess {
    static void putFrameAtWrap(MulticlientLink& link) { link.nextFrame_ = UINT32_MAX - 1; }
    static demand_schedule::Client* demand(MulticlientLink& link) { return link.demand_; }
    static uint16_t turn(const MulticlientLink& link) { return link.turn_; }
    static uint64_t firstSlotClose(const MulticlientLink& link) {
        const auto& entry = link.beacon_.entries[0];
        return link.slotStart_ + bf::dataAir(entry.ceiling, entry.sf) + kLaunchUs + v10::tableGuardUs(0);
    }
    static uint64_t firstSlotStart(const MulticlientLink& link) { return link.slotStart_; }
    static uint64_t reference(const MulticlientLink& link) { return link.anchorStart_; }
    static void confirmAnchor(MulticlientLink& link) { link.confirmed_ = true; }
    static bool confirmed(const MulticlientLink& link) { return link.confirmed_; }
    static const demand_schedule::Link& dataLink(const MulticlientLink& link, uint16_t position) { return link.peers_[position].link; }
    static void breakTurns(MulticlientLink& link) { link.turns_.start = 200; }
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
        TEST_ASSERT_TRUE(pair.gateway().security->sealSpan({session, frame}, beacon_frame::v10::Beacon{}, packet.bytes, packet.length));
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
    constexpr uint64_t air = v10::beaconAir(0, 0, 2, 0, 0, 0);
    for (const auto site : {attenuatedSite(), limited}) {
        const bool limitedPace = site.profile == limited.profile;
        BeaconClock clock(site);
        auto& link = *clock.pair.client().link;
        TEST_ASSERT_TRUE(link.searchingForBeacon(0));
        clock.deliver(1, start);
        // Before the first gap is known, a Client counts with the longest one that the limit asks for.
        TEST_ASSERT_EQUAL(!limitedPace, link.searchingForBeacon(start + air + 32000000));
        const uint32_t steps = limitedPace ? 5 : 1;
        const uint64_t gap = uint64_t(steps) * kAdaptivePeriodUs;
        const uint64_t second = start + gap;
        clock.deliver(1 + 2 * steps, second);  // A period is two frames.
        TEST_ASSERT_EQUAL_UINT32(1 + 2 * steps, link.telemetry().frame);
        TEST_ASSERT_FALSE(link.searchingForBeacon(second + air + gap + 1));
        const auto search = second + air + 2 * gap + MulticlientLink::lastBeaconUs(2 * gap, 2);
        TEST_ASSERT_FALSE(link.searchingForBeacon(search));
        TEST_ASSERT_TRUE(link.searchingForBeacon(search + 1));
        TEST_ASSERT_FALSE(link.safeToRefreshDisplay(second + kAdaptivePeriodUs, 1000));
        host_clock::set(second + kAdaptivePeriodUs + 2900000);
        link.update(second + kAdaptivePeriodUs + 2900000, {});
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
    constexpr uint64_t air = v10::beaconAir(0, 0, 2, 0, 0, 0);
    for (const auto site : {attenuatedSite(), limited}) {
        const bool limitedPace = site.profile == limited.profile;
        BeaconClock clock(site);
        auto& link = *clock.pair.client().link;
        const uint32_t pace = limitedPace ? 5 : 1;
        clock.deliver(1, start);
        clock.deliver(1 + 2 * pace, start + pace * uint64_t(kAdaptivePeriodUs));
        const uint64_t last = start + (41 + pace) * uint64_t(kAdaptivePeriodUs);
        clock.deliver(83 + 2 * pace, last);
        TEST_ASSERT_EQUAL_UINT32(83 + 2 * pace, link.telemetry().frame);
        const uint64_t longest = (limitedPace ? 9 : 1) * uint64_t(kAdaptivePeriodUs);
        const auto lost = std::max(floor, 3 * longest);
        // The Beacon that is due at the end of this time can still be on air.
        const auto search = last + air + 2 * longest + MulticlientLink::lastBeaconUs(2 * longest, 2);
        const auto missing = last + air + lost + MulticlientLink::lastBeaconUs(lost, 3);
        TEST_ASSERT_TRUE(missing > last + lost + kBeaconLaunchUs + airAtSf(kRadioPacketLimit, kControlSf));
        TEST_ASSERT_FALSE(link.searchingForBeacon(search));
        TEST_ASSERT_TRUE(link.searchingForBeacon(search + 1));
        TEST_ASSERT_FALSE(link.beaconsMissing(missing, 3, floor));
        TEST_ASSERT_TRUE(link.beaconsMissing(missing + 1, 3, floor));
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
    const auto missing = released + floor + MulticlientLink::lastBeaconUs(floor, 3);
    TEST_ASSERT_FALSE(link.beaconsMissing(missing, 3, floor));
    TEST_ASSERT_TRUE(link.beaconsMissing(missing + 1, 3, floor));
}

void beacon_reference_tracks_drift_but_not_launch_jitter() {
    constexpr uint64_t start = 4 * uint64_t(kAdaptivePeriodUs);
    constexpr uint64_t drift = kAdaptivePeriodUs / (1000000 / kClockDriftPpm);
    for (const int direction : {-1, 1}) {
        BeaconClock clock;
        auto& link = *clock.pair.client().link;
        const uint64_t gap = direction < 0 ? kAdaptivePeriodUs - drift : kAdaptivePeriodUs + drift;
        clock.deliver(1, start);
        clock.deliver(3, start + gap + kBeaconLaunchUs);
        TEST_ASSERT_LESS_OR_EQUAL_UINT64(start + kAdaptivePeriodUs + drift, MulticlientLinkTestAccess::reference(link));
        clock.deliver(5, start + 2 * gap);
        clock.deliver(7, start + 3 * gap + kBeaconLaunchUs);
        TEST_ASSERT_EQUAL_UINT32(7, link.telemetry().frame);
    }

    BeaconClock late;
    auto& link = *late.pair.client().link;
    late.deliver(1, start + 2 * kBeaconToleranceUs);
    late.deliver(3, start + kAdaptivePeriodUs);
    TEST_ASSERT_EQUAL_UINT64(start + kAdaptivePeriodUs, MulticlientLinkTestAccess::reference(link));
    late.deliver(5, start + 2 * kAdaptivePeriodUs);
    TEST_ASSERT_EQUAL_UINT32(5, link.telemetry().frame);
}

void beacon_order_survives_losing_the_radio_anchor() {
    constexpr uint64_t start = kAdaptivePeriodUs;
    for (const bool restart : {false, true}) {
        BeaconClock clock;
        auto& client = clock.pair.client();
        clock.deliver(7, start);
        const auto duplicate = clock.last;
        const auto boot = client.security->clientBoot();
        uint64_t at = start + kBeaconAnchorLifetimeUs + 1000000;
        const uint32_t next = restart ? 7 + 3 * v10::kMinFrames : 8;
        if (restart) {
            clock.receive(duplicate, start + kAdaptivePeriodUs);  // A replay must not cost the session at the restart.
            MulticlientLinkTestAccess::confirmAnchor(*client.link);
            client.radio = FakeRadioTransport{};
            client.link->radioRestarted();
            at = start + 2 * kAdaptivePeriodUs;
        }
        host_clock::set(at);
        client.link->update(at, {});
        // Without a time reference the frames can count from an earlier one again. A new boot number gives them new nonces.
        TEST_ASSERT_EQUAL_UINT32(restart ? boot : boot + 1, client.security->clientBoot());
        const auto authenticated = client.link->telemetry().authenticated;
        clock.receive(duplicate, at + 1000);
        TEST_ASSERT_EQUAL_UINT32(authenticated, client.link->telemetry().authenticated);
        clock.deliver(next, at + kAdaptivePeriodUs);
        TEST_ASSERT_EQUAL_UINT32(next, client.link->telemetry().frame);
        // The clock runs on during a radio restart, so the session stays confirmed.
        TEST_ASSERT_EQUAL(restart, MulticlientLinkTestAccess::confirmed(*client.link));
    }
}

void restart_after_beacons_at_a_wrong_time_drops_the_reference() {
    constexpr uint64_t start = kAdaptivePeriodUs;
    BeaconClock clock;
    auto& client = clock.pair.client();
    clock.deliver(7, start);
    MulticlientLinkTestAccess::confirmAnchor(*client.link);
    clock.deliver(9, start + kAdaptivePeriodUs / 2);  // Too early for two frames.
    TEST_ASSERT_EQUAL_UINT32(7, client.link->telemetry().frame);
    client.radio = FakeRadioTransport{};
    client.link->radioRestarted();
    TEST_ASSERT_FALSE(MulticlientLinkTestAccess::confirmed(*client.link));
}

void beacon_without_a_valid_signature_does_not_cost_the_session_at_a_restart() {
    constexpr uint64_t start = kAdaptivePeriodUs;
    for (const bool forged : {false, true}) {
        BeaconClock clock;
        auto& client = clock.pair.client();
        clock.deliver(7, start);
        MulticlientLinkTestAccess::confirmAnchor(*client.link);
        // Newer than the last Beacon and at a wrong time. Anyone can read the session and the frame number on air.
        CapturedPacket packet;
        TEST_ASSERT_TRUE(clock.pair.gateway().security->sealSpan({clock.session, 9}, v10::Beacon{}, packet.bytes, packet.length));
        if (forged) packet.bytes[packet.length - 1] ^= 1;
        clock.receive(packet, start + kAdaptivePeriodUs + 1000000);
        TEST_ASSERT_EQUAL_UINT32(7, client.link->telemetry().frame);
        client.radio = FakeRadioTransport{};
        client.link->radioRestarted();
        TEST_ASSERT_EQUAL(forged, MulticlientLinkTestAccess::confirmed(*client.link));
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
        // Depending on the random waits one Client can miss eight turns (ERR-273). Never all of them, which would restart the radio.
        TEST_ASSERT_LESS_OR_EQUAL_UINT(1, health.link.unreachableClients);
        TEST_ASSERT_FALSE(gateway.unheard(pair.now));
        if (health.link.unreachableClients) {
            const auto node = health.link.firstUnreachable;
            TEST_ASSERT_GREATER_OR_EQUAL_UINT(2, node);
            TEST_ASSERT_LESS_OR_EQUAL_UINT(kClients + 1, node);
            const auto& peer = MulticlientLinkTestAccess::demand(gateway)[node - 2];
            TEST_ASSERT_GREATER_OR_EQUAL_UINT(8, peer.unanswered);
            TEST_ASSERT_TRUE(peer.duePolls >= 8 || peer.silent());
        }
        TEST_ASSERT_EQUAL_INT(int(health.link.unreachableClients ? NodeState::PEERS_UNREACHABLE : NodeState::OK), int(nodeState(health)));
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
        const auto gap = (get32(packet.bytes + 16) - 1) * uint64_t(v10::kFrameUs);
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
    pair.runUntil(bf::kRestartHoldUs + 1000000);
    TEST_ASSERT_FALSE(pair.history.empty());
    const auto& packet = pair.history.front();
    v10::Beacon roster;
    TEST_ASSERT_TRUE(v10::decode(packet.bytes + kHeaderSize, packet.bytes[26], roster));
    uint32_t last[128]{};
    span_schedule::Table expected;
    const auto sf = [&](uint8_t p) { return demand_schedule::linkSf(MulticlientLinkTestAccess::dataLink(*pair.gateway().link, p), input[p]); };
    span_schedule::Builder builder(input, last, 128, kDefaultPayloadCeiling, true, sf,
                                   [](uint8_t) { return 1; }, [](uint8_t) { return false; }, [](uint32_t) { return 1; });
    builder.build(expected, 1, 1, {});
    TEST_ASSERT_EQUAL_UINT8(expected.n, roster.n);
    TEST_ASSERT_EQUAL_UINT8(expected.frames, roster.frames);
    for (uint8_t i = 0; i < roster.n; ++i) TEST_ASSERT_EQUAL_UINT8(expected.entries[i].position, roster.entries[i].position);
}

// A frame holds three SF10 slots after the Beacon and four in each later frame. No transmit-time limit.
void a_span_of_one_minute_serves_every_known_sample() {
    const auto frames = [](uint16_t clients) {
        demand_schedule::Client input[128];
        uint32_t last[128]{};
        for (uint16_t p = 0; p < clients; ++p) {
            input[p].flags = demand_schedule::Client::kKnownDue | demand_schedule::Client::kPeriod;
            input[p].nextDue = 100;
            input[p].rate = 1.0f / 120;
            input[p].lastPoll = 90;
        }
        const auto sf = [](uint8_t) { return uint8_t(10); };
        span_schedule::Builder builder(input, last, clients, kDefaultPayloadCeiling, true, sf,
                                       [](uint8_t) { return 1; }, [](uint8_t) { return false; }, [](uint32_t) { return 1; });
        span_schedule::Table table;
        builder.build(table, 100, 1, {});
        TEST_ASSERT_EQUAL_UINT8(std::min<unsigned>(clients, 4 * table.frames - 1), table.n);
        TEST_ASSERT_EQUAL(clients <= table.n, table.complete);
        return table.frames;
    };
    TEST_ASSERT_EQUAL_UINT8(2, frames(7));
    TEST_ASSERT_EQUAL_UINT8(6, frames(20));  // 7 slots in 2 frames have the larger n / F^2.
    TEST_ASSERT_EQUAL_UINT8(8, frames(31));
    TEST_ASSERT_EQUAL_UINT8(2, frames(32));  // Nine frames would be too long.
}

// Clients with a period of 8 frames at a Gateway limit of 1 %. A list costs less than an entry for each Client.
void a_list_serves_a_demand_that_entries_cannot() {
    const auto build = [](uint16_t clients, uint8_t group) {
        demand_schedule::Client input[128];
        uint32_t last[128]{};
        for (uint16_t p = 0; p < clients; ++p) {
            input[p].flags = demand_schedule::Client::kKnownDue | demand_schedule::Client::kPeriod;
            input[p].nextDue = 100 + p % 8;
            input[p].rate = 1.0f / 8;
            input[p].lastPoll = 95;
        }
        span_schedule::Rules rules;
        rules.group = group;
        rules.tight = group != 0;
        rules.margin = 1;  // This test is about the slots. In this state the turns are worth only 1.07 times the other list.
        const auto gap = [](uint32_t air) { return 1 + air / 75000; };
        span_schedule::Builder builder(input, last, clients, kDefaultPayloadCeiling, true, [](uint8_t p) { return uint8_t(7 + p % 3); },
                                       [](uint8_t) { return 1; }, [](uint8_t) { return false; }, gap, rules);
        span_schedule::Table table;
        builder.build(table, 100, 1, {100, 0, 0, v10::RescueRule::kBits});
        TEST_ASSERT_LESS_OR_EQUAL(kRadioPacketLimit, span_schedule::beaconBytes(table.bits(), table.frames, {100, 0, 0, v10::RescueRule::kBits}));
        uint32_t used[span_schedule::kMaxFrames]{};
        unsigned slots = 0;
        span_schedule::forEachSlot(table, [&](const span_schedule::Slot& slot, uint8_t f) {
            used[f] += span_schedule::spanSlotUs({slot.position, slot.sf, kDefaultPayloadCeiling}, f, rules.tight);
            ++slots;
        });
        TEST_ASSERT_EQUAL(table.slots, slots);
        for (uint8_t f = 0; f < table.frames; ++f) {
            const auto beacon = f ? 0 : span_schedule::beaconAir(table.bits(), table.frames, {100, 0, 0, v10::RescueRule::kBits});
            TEST_ASSERT_LESS_OR_EQUAL(span_schedule::kFrameUs, bf::calendarUs(beacon, used[f] +
                span_schedule::kReserved * span_schedule::reservedSlotUs(kDefaultPayloadCeiling)));
        }
        return table;
    };
    const auto entries = build(64, 0), listed = build(64, 3), turns = build(128, 3);
    TEST_ASSERT_EQUAL_UINT8(0, entries.members);
    TEST_ASSERT_FALSE(listed.turns);
    TEST_ASSERT_GREATER_THAN_UINT8(entries.n, listed.members);  // The value may prefer a shorter span to the last few.
    TEST_ASSERT_TRUE(listed.slots * unsigned(entries.frames) > entries.slots * unsigned(listed.frames));
    // Demand of 16 slots in a frame: the members take turns, and no two of them differ by more than one turn at the same SF.
    TEST_ASSERT_TRUE(turns.turns);
    TEST_ASSERT_EQUAL_UINT8(128, turns.members);
    unsigned number[128]{};
    for (uint8_t i = 0; i < turns.walked; ++i) ++number[turns.walk[i].position];
    for (uint8_t p = 3; p < 128; ++p) TEST_ASSERT_UINT_WITHIN(1, number[p % 3], number[p]);
    // A Client that has only the entries, the list and the airtime of the Beacon finds the same slots.
    uint32_t rest[4] = {1, 1, 1, 1};
    unsigned i = 0;
    span_schedule::takeTurns(turns, span_schedule::beaconAir(turns.bits(), turns.frames, {100, 0, 0, v10::RescueRule::kBits}), kDefaultPayloadCeiling, rest,
                             span_schedule::Rules{}.ahead, true, [&](uint8_t p, uint8_t f) {
        TEST_ASSERT_EQUAL_UINT8(turns.walk[i].position, p);
        TEST_ASSERT_EQUAL_UINT8(turns.walk[i].offset, f);
        ++i;
    });
    TEST_ASSERT_EQUAL(turns.walked, i);
}

void steady_entries_and_turns_serve_different_clients() {
    namespace ss = adaptive_lora::span_schedule;
    namespace ds = adaptive_lora::demand_schedule;
    constexpr unsigned count = 128, periodic = 120;
    ds::Client clients[count]{};
    uint32_t sent[count]{};
    for (unsigned p = 0; p < count; ++p) {
        auto& client = clients[p];
        client.flags = ds::Client::kSample | ds::Client::kAnswer;
        client.lastPoll = 90;
        client.lastAnswer = 98;
        if (p < periodic) {
            client.flags |= ds::Client::kKnownDue | ds::Client::kPeriod;
            client.nextDue = 100 + p % 8;
            client.rate = 1.0f / 8;
        } else {
            client.flags |= ds::Client::kIrregular;
            client.rate = 1.0f / 16;
        }
    }
    ss::Rules rules;
    rules.group = 2;
    rules.minFrames = rules.maxFrames = 8;
    rules.tight = true;
    rules.steady = 0.15f;
    rules.time = 0.6f;
    rules.fill = 0.9f;
    ss::Builder builder(clients, sent, count, kDefaultPayloadCeiling, true, [](uint8_t) { return uint8_t(7); },
                        [](uint8_t) { return 1; }, [](uint8_t) { return false; }, [](uint32_t) { return 1; }, rules);
    ss::Table table;
    builder.build(table, 100, 1, {});
    TEST_ASSERT_TRUE(table.turns);
    TEST_ASSERT_GREATER_THAN_UINT8(0, table.walked);
    for (uint8_t i = 0; i < table.walked; ++i)
        TEST_ASSERT_LESS_THAN_UINT8(periodic, table.walk[i].position);
    for (unsigned p = periodic; p < count; ++p)
        TEST_ASSERT_EQUAL_UINT64(0, table.list.in[p / 64] & (uint64_t{1} << (p % 64)));
    unsigned steadyEntries = 0;
    for (uint8_t i = 0; i < table.n; ++i)
        if (table.entries[i].position >= periodic && table.entries[i].every) ++steadyEntries;
    TEST_ASSERT_EQUAL_UINT(count - periodic, steadyEntries);
}

// ERR-291. A Client with older records and a period below two rests gets its slots one rest apart, in a table of entries (8 Clients)
// and in one with repeats (16 Clients). In a crowded table nobody does, and the second search leaves no trace of the first.
void only_a_table_with_room_drains_a_queue() {
    namespace ss = span_schedule;
    namespace ds = demand_schedule;
    constexpr ss::Feedback back{0, 0, 0, v10::RescueRule::kBits};
    static ds::Client clients[128];
    static uint32_t sent[128];
    const auto build = [&](ss::Table& table, uint16_t count, uint8_t sf, uint32_t rest, unsigned period, bool drain, uint8_t frames) {
        for (uint16_t p = 0; p < count; ++p) {
            clients[p] = {};
            clients[p].flags = ds::Client::kKnownDue | ds::Client::kPeriod | ds::Client::kSample | ds::Client::kAnswer;
            clients[p].rate = 1.0f / float(period);
            clients[p].nextDue = 1000 + p % period;
            clients[p].lastPoll = clients[p].lastAnswer = clients[p].lastSample = 980;
            clients[p].lastTurn = 9;
        }
        ss::Rules rules;
        rules.drain = drain;
        if (frames) rules.minFrames = rules.maxFrames = frames;
        ss::Builder builder(clients, sent, count, kDefaultPayloadCeiling, true, [=](uint8_t) { return sf; },
                            [=](uint8_t) { return rest; }, [](uint8_t p) { return p % 2 == 0; },
                            [=](uint32_t air) { return frames ? 1u : 1 + air / 75000; }, rules);
        builder.build(table, 1000, 10, back);
    };
    static ss::Table table, plain;
    for (const uint16_t count : {uint16_t(8), uint16_t(16)}) {
        build(table, count, 7, 3, 4, true, 16);
        TEST_ASSERT_EQUAL(count == 16, table.repeats > 0);
        for (uint16_t p = 0; p < count; ++p) {
            int last = -1;
            ss::forEachSlot(table, [&](const ss::Slot& slot, uint8_t f) {
                if (slot.position != p) return;
                if (last >= 0) TEST_ASSERT_EQUAL_INT(p % 2 ? 4 : 3, f - last);
                last = f;
            });
            TEST_ASSERT_GREATER_THAN_INT(11, last);
        }
    }
    struct Case { uint8_t sf; uint32_t rest; unsigned period; };
    for (const auto c : {Case{7, 3, 4}, Case{7, 3, 5}, Case{9, 7, 8}}) {
        build(table, 128, c.sf, c.rest, c.period, true, 0);
        build(plain, 128, c.sf, c.rest, c.period, false, 0);
        v10::Beacon one, other;
        one.ceiling = other.ceiling = kDefaultPayloadCeiling;
        ss::toBeacon(table, kDefaultPayloadCeiling, one);
        ss::toBeacon(plain, kDefaultPayloadCeiling, other);
        uint8_t bytes[kRadioPacketLimit]{}, expected[kRadioPacketLimit]{};
        const auto size = v10::encode(one, bytes, sizeof(bytes));
        TEST_ASSERT_GREATER_THAN(0, size);
        TEST_ASSERT_EQUAL(size, v10::encode(other, expected, sizeof(expected)));
        TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, bytes, size);
    }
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
        v10::Beacon beacon;
        TEST_ASSERT_TRUE(v10::decode(packet.bytes + kHeaderSize, packet.bytes[26], beacon));
        TEST_ASSERT_GREATER_THAN_UINT8(0, beacon.n);
        for (uint8_t slot = 0; slot < beacon.n; ++slot)
            TEST_ASSERT_EQUAL_UINT8(slot, beacon.entries[slot].position);
        TEST_ASSERT_FALSE(MulticlientLinkTestAccess::spare(gateway));
    }
}

void a_refused_table_is_built_again_without_a_list() {
    LinkPair pair(1, nullptr, nullptr, 128, nullptr, ScheduleMode::ADAPTIVE);
    pair.tick();  // Open a session before populating demand.
    auto& gateway = *pair.gateway().link;
    for (uint16_t p = 0; p < 128; ++p) {
        auto& demand = MulticlientLinkTestAccess::demand(gateway)[p];
        demand.flags = demand_schedule::Client::kSample | demand_schedule::Client::kAnswer;
        demand.rate = 1.0f / 8;
    }
    MulticlientLinkTestAccess::breakTurns(gateway);  // A start outside the registry: no Client accepts such a list.
    pair.runUntil(bf::kRestartHoldUs + 1000000);
    TEST_ASSERT_EQUAL_UINT(1, pair.history.size());
    const auto& packet = pair.history.front();
    v10::Beacon beacon;
    TEST_ASSERT_TRUE(v10::decode(packet.bytes + kHeaderSize, packet.bytes[26], beacon));
    TEST_ASSERT_EQUAL_UINT8(v10::List::NONE, beacon.list.form);
    TEST_ASSERT_GREATER_THAN_UINT8(0, beacon.n);
}

// A Client away for 27 h at a sample every 3 s comes back 33,000 numbers later. An old record of a queue comes soon
// after a newer one and changes nothing (ERR-266).
void a_long_gap_in_the_numbers_is_no_old_record() {
    for (const uint32_t away : {13200u, 100u}) {
        Sink sink;
        LinkPair pair(1, Sink::deliver, &sink, 1, nullptr, ScheduleMode::ADAPTIVE);
        auto& demand = MulticlientLinkTestAccess::demand(*pair.gateway().link)[0];
        const auto deliver = [&](uint16_t record) {
            uint8_t sample[8]{};
            put32(sample, 7);
            put16(sample + 4, record);
            const auto calls = sink.calls;
            const auto until = pair.now + 20 * kAdaptivePeriodUs;
            while (pair.client().port->pending() && pair.now < until) pair.tick();
            TEST_ASSERT_EQUAL(int(SubmitResult::QUEUED), int(pair.client().port->submit(sample, sizeof(sample))));
            while (sink.calls == calls && pair.now < until) pair.tick();
            TEST_ASSERT_EQUAL_UINT(calls + 1, sink.calls);
        };
        deliver(10);
        TEST_ASSERT_EQUAL_UINT16(10, demand.record);
        demand.lastSample -= away;
        const auto before = demand.lastSample;
        deliver(33010);
        TEST_ASSERT_EQUAL_UINT16(away == 13200 ? 33010 : 10, demand.record);
        TEST_ASSERT_EQUAL(away == 13200, demand.lastSample != before);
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
    LinkPair pair(1, Sink::deliver, &sink, 0, nullptr, ScheduleMode::ADAPTIVE);  // Only this mode announces samples.
    unsigned waitEvents = 0;
    pair.serialCapture = [&](size_t node, const std::string& line) {
        if (node != 1 || line.find("event=V11_DATA_TX,") == std::string::npos ||
            line.find(",result=airtime_wait\n") == std::string::npos) return;
        const auto current = pair.client().link->telemetry();
        TEST_ASSERT_TRUE(line.find(",source_id=2,destination_id=1,sequence=") != std::string::npos);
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

// The Gateway prepares a Beacon before its launch. The account refills in that time, so only the launch time counts.
void beacon_airtime_is_checked_for_the_launch_time() {
    for (const bool enough : {true, false}) {
        LinkPair pair(1, nullptr, nullptr);
        const auto start = runToBeacon(pair);
        const auto& packet = pair.history.back();
        v10::Beacon body;
        TEST_ASSERT_TRUE(v10::decode(packet.bytes + kHeaderSize, packet.bytes[26], body));
        const auto next = start + uint64_t(body.frames) * v10::kFrameUs;
        const auto sent = pair.gateway().radio.successfulTxStarts;
        pair.gateway().radio.admitFrom = enough ? next - 100000 : next + 100000;
        pair.runUntil(next + 1000000);
        TEST_ASSERT_EQUAL_UINT(sent + enough, pair.gateway().radio.successfulTxStarts);
    }
}

unsigned missesAfterReceiveEvent(const RadioEvent& event, uint32_t beforeClose = 0) {
    LinkPair pair(1, nullptr, nullptr);
    const auto start = runToBeacon(pair);
    pair.runUntil(start + 700000);
    auto& gateway = pair.gateway();
    const auto close = MulticlientLinkTestAccess::firstSlotClose(*gateway.link);
    pair.runUntil(close - 50000);
    TEST_ASSERT_TRUE(gateway.radio.receiving());
    gateway.radio.mode = FakeRadioTransport::Mode::IDLE;
    auto received = event;  // The loop can see it only at the end of the slot.
    received.hasCompletionTime = true;
    received.completionUs = close - 20000;
    host_clock::set(close - beforeClose);
    gateway.link->update(close - beforeClose, received);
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
    // An error of the radio itself says nothing about the slot.
    const RadioEvent broken{RadioEventType::ERROR, radio_status::unknown};
    TEST_ASSERT_EQUAL_UINT(0, missesAfterReceiveEvent(broken));
    TEST_ASSERT_EQUAL_UINT(0, missesAfterReceiveEvent(broken, 20000));
}

// The clock of the Gateway runs on during a radio restart, so it listens in the slots that are still to come.
void a_radio_restart_of_the_gateway_keeps_the_slots_of_the_span() {
    LinkPair pair(1, nullptr, nullptr);
    pair.runUntil(runToBeacon(pair) + 700000);
    auto& gateway = pair.gateway();
    pair.runUntil(MulticlientLinkTestAccess::firstSlotStart(*gateway.link) - 100000);
    const auto close = MulticlientLinkTestAccess::firstSlotClose(*gateway.link);
    gateway.radio = FakeRadioTransport{};
    gateway.link->radioRestarted();
    TEST_ASSERT_EQUAL_UINT(0, MulticlientLinkTestAccess::demand(*gateway.link)[0].unanswered);
    pair.runUntil(close + 10000);
    TEST_ASSERT_EQUAL_UINT(1, MulticlientLinkTestAccess::demand(*gateway.link)[0].unanswered);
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
        const auto before = MulticlientLinkTestAccess::demand(*gateway.link)[0].lastTurn;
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
        // The Client had its turn in both cases, so a deaf slot does not put it before those that wait.
        TEST_ASSERT_NOT_EQUAL(MulticlientLinkTestAccess::turn(*gateway.link), before);
        TEST_ASSERT_EQUAL_UINT16(MulticlientLinkTestAccess::turn(*gateway.link), MulticlientLinkTestAccess::demand(*gateway.link)[0].lastTurn);
        // The log tells the two apart, so a late loop is not taken for a loss (R18, ERR-063).
        while (!gateway.log.empty()) gateway.log.drain();
        const auto logged = [](const char* result) {
            return Serial.output.find(std::string("event=V11_SLOT,result=") + result + ",") != std::string::npos;
        };
        TEST_ASSERT_EQUAL(late, logged("not_heard"));
        TEST_ASSERT_EQUAL(!late, logged("unanswered"));
        Serial.output.clear();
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
    LinkPair pair(1, Sink::deliver, &sink, 0, nullptr, ScheduleMode::ADAPTIVE);  // Only this mode announces samples.
    runToBeacon(pair);  // The first Beacon only gives the time reference.
    submit(pair.client());
    const auto beacon = runToBeacon(pair);
    // Two frames from the Beacon, one frame from the slot.
    const auto next = beacon + v10::kFrameUs + 400000;
    pair.client().port->setNextSampleAt(next);
    pair.runUntil(beacon + 3000000);
    TEST_ASSERT_EQUAL_UINT(1, pair.clientDataTx);
    const auto& radio = pair.client().radio;
    TEST_ASSERT_EQUAL_UINT8(1, demand_schedule::hint(radio.lastTxStartedAt, next, v10::kFrameUs));
    TEST_ASSERT_EQUAL_UINT8(2, demand_schedule::hint(beacon, next, v10::kFrameUs));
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

void empty_payload_is_refused_and_a_backlog_is_announced() {
    Sink sink;
    LinkPair pair(1, Sink::deliver, &sink, 0, nullptr, ScheduleMode::ADAPTIVE);  // Only this mode announces samples.
    TEST_ASSERT_EQUAL(int(SubmitResult::INVALID_BYTES), int(pair.client().port->submit(nullptr, 0)));
    TEST_ASSERT_FALSE(pair.client().port->pending());
    PayloadQueue queue;
    TEST_ASSERT_TRUE(queue.begin(QueueSettings{}, kDefaultPayloadCeiling, 7));
    pair.client().queue = &queue;
    pair.client().port->setNextSampleAt(3600000000u);
    const uint8_t value = 1;
    for (unsigned i = 0; i < 2; ++i) queue.submit(&value, 1);
    while (pair.clientDataTx < 1) pair.tick();
    TEST_ASSERT_EQUAL_UINT8(2, pair.client().radio.lastTx.bytes[27] & 2);
    TEST_ASSERT_GREATER_THAN_UINT(100, pair.client().radio.lastTx.bytes[kHeaderSize + 4]);
    while (queue.depth()) pair.tick();
    TEST_ASSERT_EQUAL_UINT8(0, pair.client().radio.lastTx.bytes[27] & 2);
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
    v10::Beacon roster;
    TEST_ASSERT_TRUE(v10::decode(packet.bytes + kHeaderSize, packet.bytes[26], roster));
    TEST_ASSERT_EQUAL_UINT8(3, roster.n);
    TEST_ASSERT_FALSE(pair.client(roster.entries[0].position).link->idleForDelivery(pair.now));
    auto& last = *pair.client(roster.entries[2].position).link;
    TEST_ASSERT_TRUE(last.idleForDelivery(pair.now));
    TEST_ASSERT_FALSE(last.idleForDelivery(pair.now + bf::kVerifyGapUs + 2 * bf::slotUs(roster.entries[0])));
}

struct Replay {
    static constexpr uint16_t kPositions = 128;
    unsigned beacons = 0, answers = 0;
    RecordFilter filter;

    static SinkResult deliver(void* context, const PayloadDelivery& packet) {
        auto& self = *static_cast<Replay*>(context);
        const auto stream = get32(packet.bytes);
        const auto record = get16(packet.bytes + 4);
        const auto p = registryPosition(packet.source, 1);
        const auto verdict = self.filter.check(p, stream, record);
        if (verdict == RecordFilter::Verdict::DUPLICATE) return SinkResult::DUPLICATE;
        TEST_ASSERT_EQUAL(int(RecordFilter::Verdict::NEW), int(verdict));
        self.filter.accept(p, stream, record);
        ++self.answers;
        return SinkResult::ACCEPTED;
    }
    void check(const CapturedPacket& packet) {
        v10::Beacon sent;
        TEST_ASSERT_TRUE(v10::decode(packet.bytes + kHeaderSize, packet.bytes[26], sent));
        TEST_ASSERT_TRUE(v10::validSpan(get32(packet.bytes + 16), sent.frames));
        ++beacons;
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
        pair.snrDb = float(from % 4) * -4.0f + float(rng.below(400)) / 100.0f - 2.0f;
        if (rng.below(100) < 15) return true;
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
            queues[i] = PayloadQueue{};  // A reset starts with a new queue.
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
    std::printf("REPLAY,beacons=%u,answers=%u\n", replay.beacons, replay.answers);
    TEST_ASSERT_GREATER_THAN_UINT(20, replay.beacons);
    TEST_ASSERT_GREATER_THAN_UINT(100, replay.answers);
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
    while (sink.calls < 8 && pair.now < 90 * uint64_t(kAdaptivePeriodUs)) {
        if (!pair.client().port->pending()) submit(pair.client(), ++number);
        pair.tick();
        stale += sink.calls && freshness() == LinkFreshness::STALE;
    }
    TEST_ASSERT_EQUAL_UINT(8, sink.calls);
    TEST_ASSERT_GREATER_THAN_UINT64(30 * uint64_t(kAdaptivePeriodUs), pair.now);  // The Beacons were spaced.
    TEST_ASSERT_EQUAL_UINT(0, stale);
    pair.power(1, false);
    pair.runFrames(33);  // Two spacings of at most 240 s without DATA.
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
    TEST_ASSERT_EQUAL_UINT32(UINT32_MAX - 1, get32(last.bytes + 16));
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
                v10::Beacon beacon;
                TEST_ASSERT_TRUE(v10::decode(packet.bytes + kHeaderSize, packet.bytes[26], beacon));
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
                // With a limit the span holds up to 64 slots, so Rotation Mode also serves all of 64 Clients.
                TEST_ASSERT_TRUE(adaptive.slots > 1.5f * rotation.slots);
                // In Rotation Mode the open slots carry most of the records of this Client.
                // The random open slots move the count by a few records, so equal means within 5 %.
                TEST_ASSERT_TRUE(adaptive.accepted * 20 >= rotation.accepted * 19);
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
    RUN_TEST(a_span_of_one_minute_serves_every_known_sample);
    RUN_TEST(rotation_checks_priority_past_the_first_omitted_client);
    RUN_TEST(client_counts_failed_beacons_but_ignores_peer_data);
    RUN_TEST(search_and_display_follow_an_observed_beacon_pace);
    RUN_TEST(crc_failure_counts_as_an_unanswered_poll);
    RUN_TEST(a_radio_restart_of_the_gateway_keeps_the_slots_of_the_span);
    RUN_TEST(unusable_packets_count_as_unanswered_polls);
    RUN_TEST(lost_beacons_do_not_stretch_the_loss_deadline);
    RUN_TEST(beacons_are_not_missing_before_the_radio_has_listened);
    RUN_TEST(refusing_store_does_not_make_unconfirmed_clients_unreachable);
    RUN_TEST(rearm_just_before_the_slot_counts_without_another_loop);
    RUN_TEST(late_rearm_after_an_early_packet_is_not_an_unanswered_poll);
    RUN_TEST(beacon_reference_tracks_drift_but_not_launch_jitter);
    RUN_TEST(beacon_order_survives_losing_the_radio_anchor);
    RUN_TEST(beacon_without_a_valid_signature_does_not_cost_the_session_at_a_restart);
    RUN_TEST(restart_after_beacons_at_a_wrong_time_drops_the_reference);
    RUN_TEST(nearby_session_change_requires_a_confirmed_anchor_to_wait);
    RUN_TEST(client_airtime_refusal_preserves_sample_and_applies_sampler_hint);
    RUN_TEST(hint_counts_from_the_beacon_start);
    RUN_TEST(record_made_after_the_beacon_uses_its_slot);
    RUN_TEST(empty_payload_is_refused_and_a_backlog_is_announced);
    RUN_TEST(queue_storage_may_be_written_until_shortly_before_the_slot);
    RUN_TEST(firmware_follows_the_model_rule_and_the_bound_over_many_frames);
    RUN_TEST(a_list_serves_a_demand_that_entries_cannot);
    RUN_TEST(steady_entries_and_turns_serve_different_clients);
    RUN_TEST(gateway_freshness_follows_the_beacon_spacing);
    RUN_TEST(one_live_client_among_many_gets_more_slots_in_adaptive_mode);
    RUN_TEST(beacon_airtime_is_checked_for_the_launch_time);
    RUN_TEST(a_refused_table_is_built_again_without_a_list);
    RUN_TEST(only_a_table_with_room_drains_a_queue);
    RUN_TEST(a_long_gap_in_the_numbers_is_no_old_record);
    return UNITY_END();
}
