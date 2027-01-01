// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#include <Arduino.h>
#include <unity.h>
#include "../support/link_pair.h"
#include "common/protocol/span_schedule.h"

using namespace adaptive_lora;
using namespace adaptive_lora::test;
namespace v10 = beacon_frame::v10;

namespace {
struct Sink {
    unsigned records = 0;
    static SinkResult receive(void* context, const PayloadDelivery&) {
        ++static_cast<Sink*>(context)->records;
        return SinkResult::ACCEPTED;
    }
};

regulatory::Installation dutySite() {
    auto site = attenuatedSite();
    site.profile = regulatory::ProfileId::ID_920_923;
    site.revision = regulatory::find(site.profile)->revision;
    site.bandFilter = true;
    return site;
}

v10::Beacon beaconBody(const CapturedPacket& packet) {
    v10::Beacon body;
    TEST_ASSERT_EQUAL_UINT8(v10::kWireVersion, packet.bytes[2]);
    TEST_ASSERT_TRUE(v10::decode(packet.bytes + kHeaderSize, packet.bytes[26], body));
    return body;
}

size_t awaitBeacon(LinkPair& pair, unsigned count) {
    const auto until = pair.now + 180000000;
    while (pair.now < until) {
        pair.tick();
        unsigned seen = 0;
        for (size_t i = 0; i < pair.history.size(); ++i) {
            if (pair.history[i].bytes[3] != uint8_t(MessageType::BEACON)) continue;
            if (++seen == count) {
                const auto length = pair.history[i].length;
                pair.runUntil(pair.historyStarts[i] + airAtSf(length, kControlSf) + 2 * pair.tickUs);
                return i;
            }
        }
    }
    TEST_FAIL_MESSAGE("Expected Beacon was not sent");
    return 0;
}

void delivers_over_the_normal_runtime_link() {
    for (const auto mode : {ScheduleMode::ADAPTIVE, ScheduleMode::ROTATION}) {
        Sink sink;
        LinkPair pair(1, Sink::receive, &sink, 1, nullptr, mode);
        const uint8_t sample[] = {1, 2, 3, 4, 5, 6, 7};
        TEST_ASSERT_EQUAL(int(SubmitResult::QUEUED), int(pair.client().port->submit(sample, sizeof(sample))));
        const auto first = awaitBeacon(pair, 1);
        const auto second = awaitBeacon(pair, 2);
        TEST_ASSERT_EQUAL_UINT8(2, beaconBody(pair.history[first]).frames);
        TEST_ASSERT_GREATER_OR_EQUAL_UINT32(2, get32(pair.history[second].bytes + 16) - get32(pair.history[first].bytes + 16));
        awaitBeacon(pair, 3);
        TEST_ASSERT_EQUAL_UINT(1, sink.records);
        TEST_ASSERT_EQUAL(int(PayloadResult::ACCEPTED), int(pair.client().port->result()));
    }
}

CapturedPacket makeOpen(LinkPair& pair, size_t client, uint32_t session, uint32_t frame, uint8_t slot) {
    auto& node = pair.client(client);
    const auto epoch = pair.gateway().security->epoch();
    node.security->acceptEpoch(epoch);
    const uint8_t bytes[]{1, 2, 3, 4, 5, 6, 7};
    CapturedPacket packet;
    const DataIdentity data{{session, frame}, node.security->clientBoot(), node.id, slot, kControlSf,
                            sizeof(bytes), 0, true, false};
    TEST_ASSERT_TRUE(node.security->sealSpanData(data, bytes, packet.bytes, packet.length));
    return packet;
}

void full_open_feedback_delivers_the_thirty_second_reception_without_ack() {
    Sink sink;
    LinkPair pair(8, Sink::receive, &sink, 8, nullptr, ScheduleMode::ADAPTIVE, dutySite());
    const auto first = awaitBeacon(pair, 1);
    const auto packet = pair.history[first];
    const auto body = beaconBody(packet);
    const auto start = pair.historyStarts[first];
    const auto session = get32(packet.bytes + 12);
    const auto frame = get32(packet.bytes + 16);
    unsigned received = 0;
    for (uint8_t f = 0; f < body.frames && received < 32; ++f) {
        const auto slots = v10::frameSlots(body, f);
        for (uint8_t i = 0; i < std::min<uint8_t>(8, slots.open) && received < 32; ++i) {
            const auto slot = v10::openSlotId(i, slots.open);
            if (slot >= v10::kReservedOpenBase && v10::rescueFrame(frame + f, body.rescue)) continue;
            auto data = makeOpen(pair, i, session, frame + f, slot);
            const auto at = start + uint64_t(f) * v10::kFrameUs + v10::openStartUs(slots, i, body.ceiling) +
                (slot >= v10::kReservedOpenBase ? v10::kReservedGuardUs / 2 : v10::kClockGuardUs / 2) +
                airAtSf(data.length, kControlSf);
            pair.runUntil(at);
            TEST_ASSERT_TRUE(pair.inject(0, data));
            pair.tick();
            ++received;
        }
    }
    TEST_ASSERT_EQUAL_UINT(32, received);
    TEST_ASSERT_EQUAL_UINT(32, sink.records);
    const auto next = awaitBeacon(pair, 2);
    const auto feedback = beaconBody(pair.history[next]);
    TEST_ASSERT_EQUAL_UINT8(31, feedback.o);
}

// Two boards with the image of one Client: the one with the lower boot number is refused, counted and named (ERR-256).
void a_lower_boot_number_is_reported_as_a_possible_twin() {
    for (const bool damaged : {false, true}) {
        Serial.reset();
        Sink sink;
        LinkPair pair(1, Sink::receive, &sink);
        const auto first = awaitBeacon(pair, 1);
        const auto packet = pair.history[first];
        const auto body = beaconBody(packet);
        TEST_ASSERT_GREATER_OR_EQUAL_UINT(2, body.frames);
        const auto session = get32(packet.bytes + 12), frame = get32(packet.bytes + 16);
        const auto slot = [&](unsigned f) { return v10::openSlotId(0, v10::frameSlots(body, f).open); };
        auto& security = *pair.client().security;
        auto lower = makeOpen(pair, 0, session, frame + 1, slot(1));
        const auto old = security.clientBoot();
        const auto last = security.newBoot(old);
        TEST_ASSERT_GREATER_THAN_UINT32(old, last);
        const auto higher = makeOpen(pair, 0, session, frame, slot(0));
        if (damaged) lower.bytes[lower.length - 1] ^= 1;
        for (unsigned f = 0; f < 2; ++f) {
            const auto& data = f ? lower : higher;
            pair.runUntil(pair.historyStarts[first] + uint64_t(f) * v10::kFrameUs + v10::openStartUs(v10::frameSlots(body, f), 0, body.ceiling) +
                          v10::kClockGuardUs / 2 + airAtSf(data.length, kControlSf));
            TEST_ASSERT_TRUE(pair.inject(0, data));
            pair.tick();
        }
        const auto& telemetry = pair.gateway().link->telemetry();
        TEST_ASSERT_EQUAL_UINT(1, sink.records);
        TEST_ASSERT_EQUAL_UINT32(1, telemetry.authDrops);
        TEST_ASSERT_EQUAL_UINT32(damaged ? 0 : 1, telemetry.lowerBoots);
        TEST_ASSERT_EQUAL_UINT8(1, beaconBody(pair.history[awaitBeacon(pair, 2)]).o);
    }
}

void open_packet_with_a_modified_tag_gets_no_feedback() {
    Sink sink;
    LinkPair pair(1, Sink::receive, &sink);
    const auto first = awaitBeacon(pair, 1);
    const auto packet = pair.history[first];
    const auto body = beaconBody(packet);
    const auto slots = v10::frameSlots(body, 0);
    const auto slot = v10::openSlotId(0, slots.open);
    auto data = makeOpen(pair, 0, get32(packet.bytes + 12), get32(packet.bytes + 16), slot);
    data.bytes[data.length - 1] ^= 1;
    pair.runUntil(pair.historyStarts[first] + slots.firstOpenUs + v10::kClockGuardUs / 2 +
                  airAtSf(data.length, kControlSf));
    TEST_ASSERT_TRUE(pair.inject(0, data));
    pair.tick();
    TEST_ASSERT_EQUAL_UINT(1, pair.gateway().link->telemetry().authDrops);
    TEST_ASSERT_EQUAL_UINT(0, sink.records);
    TEST_ASSERT_EQUAL_UINT8(0, beaconBody(pair.history[awaitBeacon(pair, 2)]).o);
}

void colliding_open_senders_get_no_ack() {
    Sink sink;
    LinkPair pair(2, Sink::receive, &sink);
    const auto first = awaitBeacon(pair, 1);
    const auto packet = pair.history[first];
    const auto body = beaconBody(packet);
    const auto frame = get32(packet.bytes + 16);
    const auto session = get32(packet.bytes + 12);
    const auto slots = v10::frameSlots(body, 0);
    const auto slot = v10::openSlotId(0, slots.open);
    const auto at = pair.historyStarts[first] + slots.firstOpenUs + v10::kClockGuardUs / 2;
    pair.runUntil(at);
    for (unsigned i = 0; i < 2; ++i) {
        const auto data = makeOpen(pair, i, session, frame, slot);
        auto& radio = pair.client(i).radio;
        TEST_ASSERT_EQUAL_INT(0, radio.setSpreadingFactor(kControlSf));
        TEST_ASSERT_EQUAL_INT(0, radio.transmit(data.bytes, data.length, pair.now));
    }
    pair.tick();
    TEST_ASSERT_EQUAL_UINT(1, pair.openCollisions);
    const auto next = awaitBeacon(pair, 2);
    TEST_ASSERT_EQUAL_UINT(0, sink.records);
    TEST_ASSERT_EQUAL_UINT8(0, beaconBody(pair.history[next]).o);
}

void gateway_restarts_only_after_the_old_span_can_end() {
    LinkPair pair(1, nullptr, nullptr, 1, nullptr, ScheduleMode::ADAPTIVE, dutySite());
    const auto first = awaitBeacon(pair, 1);
    const auto oldStart = pair.historyStarts[first];
    const auto old = pair.history[first];
    const auto span = beaconBody(old);
    TEST_ASSERT_GREATER_THAN_UINT8(2, span.frames);
    pair.restart(0);
    const auto next = awaitBeacon(pair, 2);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT64(oldStart + uint64_t(span.frames) * v10::kFrameUs, pair.historyStarts[next]);
    TEST_ASSERT_GREATER_THAN_UINT32(get32(old.bytes + 12), get32(pair.history[next].bytes + 12));
}

class ScriptedClient {
public:
    explicit ScriptedClient(regulatory::Installation site = attenuatedSite(), uint16_t registered = 1)
        : pair(1, nullptr, nullptr, registered, nullptr, kScheduleMode, site) {
        at(0);
        session = pair.gateway().security->newBoot(0);
        TEST_ASSERT_NOT_EQUAL(0, session);
    }

    void at(uint64_t now, const RadioEvent& event = {}) {
        host_clock::set(now);
        pair.client().link->update(now, event);
    }

    void hear(uint32_t frame, uint64_t start, const v10::Beacon& beacon) {
        CapturedPacket packet;
        TEST_ASSERT_TRUE(pair.gateway().security->sealSpan({session, frame}, beacon, packet.bytes, packet.length));
        auto event = pair.client().radio.deliver(packet);
        event.hasCompletionTime = true;
        event.completionUs = start + v10::beaconAir(beacon);
        at(event.completionUs, event);
    }

    void submit() {
        const uint8_t sample[]{1, 2, 3, 4, 5, 6, 7};
        TEST_ASSERT_EQUAL(int(SubmitResult::QUEUED), int(pair.client().port->submit(sample, sizeof(sample))));
    }

    void finishTx(uint64_t now) {
        auto event = pair.client().radio.completeTx();
        event.hasCompletionTime = true;
        event.completionUs = now;
        at(now, event);
    }

    LinkPair pair;
    uint32_t session = 0;
};

// The Gateway sends the Beacons. Its display showed SEARCH for ever, because it never anchors (ERR-316).
void a_gateway_never_searches_for_a_beacon() {
    ScriptedClient client;
    v10::Beacon beacon;
    beacon.frames = 32;
    client.hear(1, 20000000, beacon);
    const auto& gateway = *client.pair.gateway().link;
    for (const uint64_t now : {uint64_t(0), uint64_t(20000000), uint64_t(3600000000)}) TEST_ASSERT_FALSE(gateway.searchingForBeacon(now));
    TEST_ASSERT_FALSE(client.pair.client().link->searchingForBeacon(20000000 + v10::beaconAir(beacon)));
}

void link_loss_waits_three_announced_maximum_spans() {
    ScriptedClient client;
    v10::Beacon beacon;
    beacon.frames = 32;
    constexpr uint64_t start = 20000000;
    client.hear(1, start, beacon);
    const auto received = start + v10::beaconAir(beacon);
    const auto& link = *client.pair.client().link;
    const auto search = received + 480000000 + MulticlientLink::lastBeaconUs(480000000, 2);
    const auto missing = received + 720000000 + MulticlientLink::lastBeaconUs(720000000, 3);
    TEST_ASSERT_FALSE(link.searchingForBeacon(search));
    TEST_ASSERT_TRUE(link.searchingForBeacon(search + 1));
    TEST_ASSERT_FALSE(link.beaconsMissing(missing, 3, 60000000));
    TEST_ASSERT_TRUE(link.beaconsMissing(missing + 1, 3, 60000000));
}

v10::Beacon listOf(uint8_t form, uint8_t position, uint8_t bytes, uint8_t ceiling) {
    v10::Beacon beacon;
    beacon.ceiling = ceiling;
    beacon.frames = 4;
    beacon.list.form = form;
    beacon.list.bytes = bytes;
    beacon.list.cycle = 2;
    beacon.list.set(beacon.list.in, position);
    beacon.list.sf[position] = 7;
    TEST_ASSERT_TRUE(v10::validCalendar(beacon));
    return beacon;
}

// The bitmap has whole bytes, so it can name positions after the last Client.
void a_list_member_outside_the_registry_is_never_sealed() {
    LinkPair pair(1, nullptr, nullptr, 12, nullptr, ScheduleMode::ADAPTIVE);
    auto& security = *pair.gateway().security;
    const auto session = security.newBoot(0);
    CapturedPacket packet;
    for (const uint8_t form : {uint8_t(v10::List::FIRST), uint8_t(v10::List::TURNS)}) {
        const uint32_t frame = 10u * form;
        TEST_ASSERT_TRUE(security.sealSpan({session, frame}, listOf(form, 11, 2, 32), packet.bytes, packet.length));
        TEST_ASSERT_FALSE(security.sealSpan({session, frame + 1}, listOf(form, 12, 2, 32), packet.bytes, packet.length));
        TEST_ASSERT_FALSE(security.sealSpan({session, frame + 2}, listOf(form, 15, 2, 32), packet.bytes, packet.length));
    }
}

// A Client computes the turns with the rest of its own payload ceiling. With another one it would send in a wrong slot.
void a_client_refuses_turns_with_another_ceiling() {
    for (const uint8_t form : {uint8_t(v10::List::FIRST), uint8_t(v10::List::TURNS)}) {
        for (const uint8_t ceiling : {uint8_t(32), uint8_t(16)}) {
            ScriptedClient client;
            client.hear(1, 20000000, listOf(form, 0, 1, ceiling));
            const bool accepted = form == v10::List::FIRST || ceiling == 32;
            const auto telemetry = client.pair.client().link->telemetry();
            TEST_ASSERT_EQUAL_UINT32(accepted ? 1 : 0, telemetry.authenticated);
            TEST_ASSERT_EQUAL_UINT32(accepted ? 0 : 1, telemetry.authDrops);
        }
    }
}

void client_paces_consecutive_open_attempts() {
    ScriptedClient client(dutySite());
    auto& node = client.pair.client();
    PayloadQueue queue;
    TEST_ASSERT_TRUE(queue.begin(QueueSettings{}, 32, 7));
    queue.serviceSpan(*node.port, 0, false);

    v10::Beacon beacon;
    beacon.frames = 32;
    beacon.ceiling = 32;
    constexpr uint64_t start = 20000000;
    const auto grid = [](uint32_t frame) { return start + uint64_t(frame - 1) * v10::kFrameUs; };
    const auto tryOpen = [&](uint32_t frame) {
        const auto frameStart = grid(frame);
        const auto slots = v10::frameSlots(beacon, uint8_t(frame - 33));
        const auto open = frameStart + slots.firstOpenUs;
        client.at(frameStart);
        client.at(open - kLaunchUs);
        for (auto now = open; now < frameStart + v10::kOpenEndUs; now += 2000) {
            client.at(now);
            if (!node.radio.transmitting()) continue;
            const auto packet = node.radio.lastTx;
            TEST_ASSERT_TRUE(v10::openSlot(packet.bytes[20]));
            TEST_ASSERT_EQUAL_UINT32(frame, get32(packet.bytes + 16));
            client.finishTx(now + airAtSf(packet.length, kControlSf));
            return true;
        }
        return false;
    };
    client.hear(1, grid(1), beacon);
    client.hear(33, grid(33), beacon);
    const uint8_t first = 1, second = 2;
    TEST_ASSERT_EQUAL(int(SubmitResult::QUEUED), int(queue.submit(&first, 1)));
    // Frame 33 was planned when the Beacon arrived. Use the next whole frame.
    TEST_ASSERT_TRUE(tryOpen(34));
    TEST_ASSERT_EQUAL(int(SubmitResult::QUEUED), int(queue.submit(&second, 1)));
    // A 32 B SF9 slot under the 1% profile requires a gap of seven frames.
    for (uint32_t frame = 35; frame < 41; ++frame)
        TEST_ASSERT_FALSE(tryOpen(frame));
    TEST_ASSERT_TRUE(tryOpen(41));
}

void misses_one_long_span_and_matches_the_open_ack_after_240_seconds() {
    ScriptedClient client;
    v10::Beacon beacon;
    beacon.frames = 16;
    beacon.ceiling = 32;
    constexpr uint64_t start = 20000000;
    const auto grid = [](uint32_t frame) { return start + uint64_t(frame - 1) * v10::kFrameUs; };
    client.hear(1, grid(1), beacon);
    beacon.count[0] = beacon.n = 1;
    beacon.entries[0] = {0, kControlSf, 32};
    client.submit();
    client.hear(17, grid(17), beacon);
    const auto dataStart = grid(17) + v10::frameSlots(beacon, 0).firstUs + v10::kClockGuardUs / 2;
    client.at(dataStart - kRetuneLeadUs);
    client.at(dataStart);
    auto& node = client.pair.client();
    TEST_ASSERT_TRUE(node.radio.transmitting());
    const auto first = node.radio.lastTx;
    const auto boot = node.security->clientBoot();
    client.finishTx(dataStart + airAtSf(first.length, kControlSf));
    beacon.n = beacon.count[0] = 0;
    beacon.ackBack = 16;
    beacon.m = beacon.e = 1;
    beacon.bitmap.set(0);
    std::memcpy(beacon.echoes[0].tag, first.bytes + first.length - secure::tagBytes, beacon_frame::kTagEchoBytes);
    client.hear(33, grid(33), beacon);
    TEST_ASSERT_EQUAL_UINT32(1, node.link->telemetry().accepted);

    client.submit();
    const auto firstReserved = grid(50) + v10::reservedStartUs(v10::kReservedOpenBase, beacon.ceiling);
    client.at(grid(50));  // Frame 49 has the rescue slot and no reserved one.
    client.at(firstReserved - kLaunchUs);
    uint64_t sent = firstReserved;
    for (; sent < grid(51) && !node.radio.transmitting(); sent += 2000) client.at(sent);
    TEST_ASSERT_TRUE(node.radio.transmitting());
    const auto blind = node.radio.lastTx;
    TEST_ASSERT_GREATER_OR_EQUAL_UINT8(v10::kReservedOpenBase, blind.bytes[20]);
    TEST_ASSERT_EQUAL_UINT32(50, get32(blind.bytes + 16));
    TEST_ASSERT_EQUAL_UINT8(1, blind.bytes[27] & 1);
    client.finishTx(sent + airAtSf(blind.length, kControlSf));
    beacon.m = beacon.e = 0;
    beacon.bitmap = {};
    beacon.o = 1;
    beacon.open[0] = {0, 1};
    client.at(grid(65));
    client.hear(65, grid(65), beacon);
    TEST_ASSERT_EQUAL_UINT32(boot, node.security->clientBoot());
    TEST_ASSERT_EQUAL_UINT32(2, node.link->telemetry().accepted);
}

void each_record_has_one_attempt_after_a_missed_beacon() {
    ScriptedClient client;
    auto& node = client.pair.client();
    PayloadQueue queue;
    TEST_ASSERT_TRUE(queue.begin(QueueSettings{}, 32, 7));
    queue.serviceSpan(*node.port, 0, true);
    v10::Beacon beacon;
    beacon.frames = 16;
    beacon.ceiling = 32;
    constexpr uint64_t start = 20000000;
    const auto grid = [](uint32_t frame) { return start + uint64_t(frame - 1) * v10::kFrameUs; };
    const auto attempts = [&](uint32_t first, uint32_t end) {
        unsigned count = 0;
        for (auto now = grid(first); now < grid(end); now += 2000) {
            client.at(now);
            if (!node.radio.transmitting()) continue;
            const auto sent = node.radio.lastTx;
            const auto frame = get32(sent.bytes + 16);
            const bool rescue = kScheduleMode == ScheduleMode::ADAPTIVE && v10::rescueFrame(frame, beacon.rescue);
            TEST_ASSERT_GREATER_OR_EQUAL_UINT8(v10::kReservedOpenBase, sent.bytes[20]);
            TEST_ASSERT_EQUAL_UINT8(rescue ? v10::kRescueSf : kControlSf, node.radio.sf);
            if (rescue) {
                TEST_ASSERT_EQUAL_UINT8(v10::kRescueSlot, sent.bytes[20]);
                const auto start = grid(frame) + v10::reservedStartUs(v10::kRescueSlot, beacon.ceiling) + v10::rescueGuardUs(beacon.ceiling) / 2;
                TEST_ASSERT_TRUE(now >= start && now < start + kLaunchUs);
                TEST_ASSERT_GREATER_THAN_UINT32(97, frame);
            }
            now += airAtSf(sent.length, node.radio.sf);
            client.finishTx(now);
            ++count;
        }
        return count;
    };
    const uint8_t value = 1;
    client.hear(1, grid(1), beacon);
    client.hear(17, grid(17), beacon);
    // An open slot and its echo confirm the Client.
    queue.submit(&value, 1);
    auto now = grid(18);
    while (!node.radio.transmitting() && now < grid(33)) client.at(now += 2000);
    TEST_ASSERT_TRUE(node.radio.transmitting());
    const auto first = node.radio.lastTx;
    client.finishTx(now + airAtSf(first.length, kControlSf));
    beacon.ackBack = 16;
    beacon.o = beacon.e = 1;
    beacon.open[0] = {0, uint8_t(get32(first.bytes + 16) - 17)};
    beacon.echoes[0].slot = v10::kMaxSlots;
    std::memcpy(beacon.echoes[0].tag, first.bytes + first.length - secure::tagBytes, beacon_frame::kTagEchoBytes);
    client.hear(33, grid(33), beacon);
    TEST_ASSERT_EQUAL_UINT32(1, node.link->telemetry().accepted);

    client.at(grid(49));
    queue.submit(&value, 1);
    TEST_ASSERT_EQUAL_UINT(1, attempts(49, 56));
    queue.submit(&value, 1);
    TEST_ASSERT_EQUAL_UINT(1, attempts(56, 63));
    queue.submit(&value, 1);
    TEST_ASSERT_EQUAL_UINT(1, attempts(90, 97));  // Up to 480 s after the last Beacon.
    queue.submit(&value, 1);
    // Then the rescue slot of every third frame with a chance of 1/2, up to 2400 s: frame 352 is the last one that could be in
    // time. A record has one attempt.
    constexpr unsigned rescue = kScheduleMode == ScheduleMode::ADAPTIVE;
    TEST_ASSERT_EQUAL_UINT(0, attempts(97, 98));
    TEST_ASSERT_EQUAL_UINT(rescue, attempts(98, 200));
    queue.submit(&value, 1);
    TEST_ASSERT_EQUAL_UINT(rescue, attempts(200, 300));
    queue.submit(&value, 1);
    attempts(300, 353);
    queue.submit(&value, 1);
    TEST_ASSERT_EQUAL_UINT(0, attempts(353, 460));
}

// The room for the clocks grows by 1.5 ms in each frame of the span, and the packet starts in its middle. Another Client has the
// slot before. The own slot comes once from an entry and once from each form of the list.
void a_client_starts_in_the_middle_of_the_room_for_the_clocks() {
    for (const uint8_t form : {v10::List::NONE, v10::List::FIRST, v10::List::TURNS}) {
        ScriptedClient client(attenuatedSite(), 8);
        v10::Beacon beacon;
        beacon.ceiling = 32;
        constexpr uint64_t start = 20000000, second = start + 2 * uint64_t(v10::kFrameUs);
        client.hear(1, start, beacon);
        beacon.frames = 24;
        beacon.n = 1;
        beacon.entries[0] = {5, 7, 32};
        const unsigned offset = form == v10::List::TURNS ? 0 : 20;
        beacon.count[offset] = 1;
        if (form == v10::List::NONE) {
            beacon.n = beacon.count[offset] = 2;
            beacon.entries[1] = {0, 10, 32};
        } else {
            beacon.list.form = form;
            beacon.list.bytes = 1;
            beacon.list.cycle = 30;
            beacon.list.least = 24;
            beacon.list.set(beacon.list.in, 0);
            beacon.list.sf[0] = 10;
            beacon.list.first[0] = uint8_t(offset);
        }
        client.at(second);
        client.hear(3, second, beacon);
        client.submit();
        const auto frameAt = second + offset * uint64_t(v10::kFrameUs);
        const auto air = airAtSf(beacon_frame::kDataOverhead + 32, 7);
        const uint64_t slot = frameAt + v10::frameSlots(beacon, uint8_t(offset)).firstUs +
            air + beacon_frame::kDataSlotGuardUs + 1500 * (offset + 1) + 750 * (offset + 1);
        auto& radio = client.pair.client().radio;
        client.at(slot - 200000);
        client.at(slot - kRetuneLeadUs);
        client.at(slot - 1);
        TEST_ASSERT_FALSE(radio.transmitting());
        client.at(slot);
        TEST_ASSERT_TRUE(radio.transmitting());
        TEST_ASSERT_EQUAL_UINT8(10, radio.sf);
        TEST_ASSERT_EQUAL_UINT8(1, radio.lastTx.bytes[20]);
    }
}

void a_pause_of_38_frames_keeps_the_lattice() {
    ScriptedClient client;
    v10::Beacon beacon;
    beacon.frames = 16;
    beacon.ceiling = 32;
    constexpr uint64_t start = 20000000;
    client.hear(1, start, beacon);
    const auto boot = client.pair.client().security->clientBoot();
    beacon.count[0] = beacon.n = 1;
    beacon.entries[0] = {0, kControlSf, 32};
    client.submit();
    const auto second = start + 38 * uint64_t(v10::kFrameUs);
    client.at(second);
    client.hear(39, second, beacon);
    const auto dataStart = second + v10::frameSlots(beacon, 0).firstUs + v10::kClockGuardUs / 2;
    client.at(dataStart);
    TEST_ASSERT_TRUE(client.pair.client().radio.transmitting());
    TEST_ASSERT_EQUAL_UINT32(boot, client.pair.client().security->clientBoot());
}

void sample_generated_during_table_time_can_use_open_time() {
    ScriptedClient client;
    v10::Beacon beacon;
    beacon.ceiling = 32;
    constexpr uint64_t start = 20000000;
    client.hear(1, start, beacon);
    const auto second = start + 2 * uint64_t(v10::kFrameUs);
    client.hear(3, second, beacon);
    const auto open = second + v10::frameSlots(beacon, 0).firstOpenUs;
    client.at(open - 200000);
    client.submit();
    client.at(open - kLaunchUs);
    for (auto now = open; now < second + v10::kFrameUs && !client.pair.client().radio.transmitting(); now += 2000)
        client.at(now);
    TEST_ASSERT_TRUE(client.pair.client().radio.transmitting());
    TEST_ASSERT_TRUE(v10::openSlot(client.pair.client().radio.lastTx.bytes[20]));
}

// The open slots of a span are for Clients without a slot in the rest of it. With one in the third frame a Client waits for it.
void a_client_with_a_later_slot_leaves_the_open_slots_alone() {
    for (const bool listed : {false, true}) {
        ScriptedClient client;
        auto& radio = client.pair.client().radio;
        v10::Beacon beacon;
        beacon.ceiling = 32;
        beacon.frames = 4;
        constexpr uint64_t start = 20000000;
        client.hear(1, start, beacon);
        if (listed) {
            beacon.entries[beacon.n++] = {0, 7, 32};
            beacon.count[2] = 1;
        }
        const auto second = start + 4 * uint64_t(v10::kFrameUs);
        client.submit();
        client.hear(5, second, beacon);
        auto now = second + v10::beaconAir(beacon);
        while (now < second + 4 * uint64_t(v10::kFrameUs) && !radio.transmitting()) client.at(now += 1000);
        TEST_ASSERT_TRUE(radio.transmitting());
        TEST_ASSERT_EQUAL_UINT32(listed ? 7 : 5, get32(radio.lastTx.bytes + 16));
        TEST_ASSERT_EQUAL(!listed, v10::openSlot(radio.lastTx.bytes[20]));
    }
}

void prints_native_state_sizes() {
    std::printf("WIRE10_SIZE,link=%zu,runtime_beacon=%zu,attempts=%zu,table=%zu\n",
               sizeof(MulticlientLink), sizeof(v10::Beacon), sizeof(SpanAttempts), sizeof(span_schedule::Table));
    // Wire 11 keeps the frame of the last rescue DATA of 128 Clients, 512 B (ERR-280). The RAM limit of the image is in size_budget.json.
    TEST_ASSERT_LESS_OR_EQUAL_UINT(21500, sizeof(MulticlientLink));
    TEST_ASSERT_LESS_OR_EQUAL_UINT(1300, sizeof(SpanAttempts));
}
}  // namespace

int main() {
    UNITY_BEGIN();
    RUN_TEST(delivers_over_the_normal_runtime_link);
    RUN_TEST(full_open_feedback_delivers_the_thirty_second_reception_without_ack);
    RUN_TEST(a_lower_boot_number_is_reported_as_a_possible_twin);
    RUN_TEST(open_packet_with_a_modified_tag_gets_no_feedback);
    RUN_TEST(colliding_open_senders_get_no_ack);
    RUN_TEST(gateway_restarts_only_after_the_old_span_can_end);
    RUN_TEST(a_list_member_outside_the_registry_is_never_sealed);
    RUN_TEST(a_client_refuses_turns_with_another_ceiling);
    RUN_TEST(client_paces_consecutive_open_attempts);
    RUN_TEST(a_gateway_never_searches_for_a_beacon);
    RUN_TEST(link_loss_waits_three_announced_maximum_spans);
    RUN_TEST(misses_one_long_span_and_matches_the_open_ack_after_240_seconds);
    RUN_TEST(each_record_has_one_attempt_after_a_missed_beacon);
    RUN_TEST(a_client_starts_in_the_middle_of_the_room_for_the_clocks);
    RUN_TEST(a_pause_of_38_frames_keeps_the_lattice);
    RUN_TEST(sample_generated_during_table_time_can_use_open_time);
    RUN_TEST(a_client_with_a_later_slot_leaves_the_open_slots_alone);
    RUN_TEST(prints_native_state_sizes);
    return UNITY_END();
}
