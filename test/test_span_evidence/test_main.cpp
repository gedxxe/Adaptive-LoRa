// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
// What the Gateway learns from the slots of a span: random samples, one miss for each Beacon, dead spans, and the SF.
#include <Arduino.h>
#include <unity.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <new>
#include <vector>
#include <map>
#include <set>
#include <string>
#include "app/health_report.h"
#include "../support/fault_storage.h"
#include "../support/link_pair.h"
#include "common/protocol/span_schedule.h"
#include "common/radio/airtime_accountant.h"

// Counts every allocation of this program (ERR-238).
static unsigned long allocations = 0;
void* operator new(std::size_t size, const std::nothrow_t&) noexcept { ++allocations; return std::malloc(size ? size : 1); }
void* operator new(std::size_t size) {
    if (void* p = operator new(size, std::nothrow)) return p;
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete(void* p, const std::nothrow_t&) noexcept { std::free(p); }

using namespace adaptive_lora;
using namespace adaptive_lora::test;
namespace bf = adaptive_lora::beacon_frame;
namespace ds = demand_schedule;
namespace v10 = adaptive_lora::beacon_frame::v10;
namespace ss = span_schedule;

namespace adaptive_lora {
struct MulticlientLinkTestAccess {
    static void holdOpen(MulticlientLink& link, uint64_t until) { link.backoff_[true] = {until, 4}; link.openTries_ = 3; }
    static unsigned openTries(const MulticlientLink& link) { return link.openTries_; }
    static void missedOnce(MulticlientLink& link) { link.openTries_ = 1; }
    static uint64_t selection(const MulticlientLink& link) { return link.nextBeacon_ - bf::kTailUs - bf::kPrepareUs; }
    static ds::Client& demandOf(MulticlientLink& link, uint16_t p) { return link.demand_[p]; }
    static ss::Cursor turns(const MulticlientLink& link) { return link.turns_; }
    static uint16_t turn(const MulticlientLink& link) { return link.turn_; }
    static ss::Cursor nextTurns(const MulticlientLink& link) { return link.nextTurns_; }
    static bool rotationNext(const MulticlientLink& link) { return link.rotationTables_ > 0; }
    static bool prepared(const MulticlientLink& link) { return link.prepared_; }
    static void startAt(MulticlientLink& link, uint32_t frame) { link.nextFrame_ = frame; }
    static void pause(MulticlientLink& link, uint32_t frames) {
        const auto more = frames - uint32_t(link.nextFrame_ - link.identity_.frame);
        link.nextFrame_ += more;
        link.nextBeacon_ += more * uint64_t(beacon_frame::v10::kFrameUs);
    }
    static const ds::Client& demand(const MulticlientLink& link, uint16_t p) { return link.demand_[p]; }
    static void nearby(MulticlientLink& link) { for (auto& p : link.peers_) p.link = {10, 0, 7, true}; }
    static const ds::Link& peer(const MulticlientLink& link, uint16_t p) { return link.peers_[p].link; }
    static bool dead(const MulticlientLink& link) { return link.deadSpan_.dead(); }
    static bool plansRescue(MulticlientLink& link, uint32_t frame, uint64_t now) {
        link.planClientFrame(frame, now);
        return link.clientOpenAt_ != 0;
    }
    static uint32_t rescuedAt(const MulticlientLink& link, uint16_t p) { return link.rescued_[p]; }
    static uint32_t sentAt(const MulticlientLink& link, uint16_t p) { return link.sent_[p]; }
    static uint32_t frame(const MulticlientLink& link) { return link.dataFrame_; }
    static uint32_t session(const MulticlientLink& link) { return link.boot_; }
    static const SpanAttempts& attempts(const MulticlientLink& link) { return link.attempts_; }
    static uint32_t driftFrames(const MulticlientLink& link) { return link.driftFrames_; }
    static void confirm(MulticlientLink& link) { link.confirmed_ = true; }
    static uint32_t measuredFrames(const MulticlientLink& link) { return link.driftFrames_; }
    static bool anchored(const MulticlientLink& link) { return link.anchored_; }
    static uint64_t plannedSlot(const MulticlientLink& link) { return link.slotStart_; }
    static void refuteAnchor(MulticlientLink& link) { link.refusedBeacon_ = true; }
    // The Gateway has prepared a Beacon with this rule and cannot send it. Tells whether it then listens in each frame.
    static bool listensOftenAfterUnsent(MulticlientLink& link, v10::RescueRule rule, uint64_t now) {
        link.beacon_.rescue = rule;
        ++link.identity_.frame;  // update() names a Beacon before it sends it.
        link.waitForBeacon(now);
        // Packets in the pause count from the last Beacon that went out. Else the next one acknowledges another frame.
        TEST_ASSERT_EQUAL_UINT32(link.feedback_.frame, link.identity_.frame);
        return link.hasRescue(1);
    }
};
}

namespace {
regulatory::Installation limitedSite() {  // 1 % for each device.
    auto site = attenuatedSite();
    site.profile = regulatory::ProfileId::ID_920_923;
    site.revision = regulatory::find(site.profile)->revision;
    return site;
}

ds::Client announcing(uint32_t frame, uint8_t next) {
    ds::Client c;
    ss::slotAnswered(c, frame, 1, next, true);
    return c;
}

void empty_slots_of_random_samples_do_not_raise_the_sf() {
    ds::Link link;
    link.heard = true;
    link.sf = 7;
    ds::Client c = announcing(100, ds::kNoHint);
    TEST_ASSERT_TRUE(c.irregular());
    c.rate = 0.25f;  // One sample in 4 frames. An empty slot in each of them for 11 frames is no loss.
    for (uint32_t f = 1; f <= 11; ++f) {
        ss::slotEmpty(c, 100 + f, uint16_t(2 + f), 100 + f);
        TEST_ASSERT_EQUAL_UINT8(0, c.duePolls);
        TEST_ASSERT_EQUAL_UINT8(7, ds::linkSf(link, c));
    }
    TEST_ASSERT_FALSE(c.silent());
    for (uint32_t f = 12; f <= 16; ++f) ss::slotEmpty(c, 100 + f, uint16_t(2 + f), 100 + f);
    TEST_ASSERT_EQUAL_UINT8(1, c.duePolls);
    TEST_ASSERT_TRUE(c.silent());  // Four expected samples.
}

void only_accepted_data_tells_whether_a_client_is_irregular() {
    ds::Client c = announcing(100, 5);
    TEST_ASSERT_FALSE(c.irregular());
    ss::slotAnswered(c, 101, 2, ds::kNoHint, false);  // Refused DATA of an unconfirmed boot.
    TEST_ASSERT_FALSE(c.irregular());
    ss::slotAnswered(c, 102, 3, ds::kNoHint, true);
    TEST_ASSERT_TRUE(c.irregular());
    ss::slotAnswered(c, 103, 4, 5, true);
    TEST_ASSERT_FALSE(c.irregular());
}

// Samples after 1 and 15 frames in turn: one in 8 frames. The mean of 1 / interval would be one in 1.9.
void rate_of_random_samples_follows_the_mean_interval() {
    ds::Client c;
    uint32_t frame = 100;
    for (uint16_t record = 1; record < 200; ++record) {
        frame += record % 2 ? 1 : 15;
        ss::slotAnswered(c, frame, record, ds::kNoHint, true);
        ss::recordTaken(c, frame, record, record > 1);
    }
    TEST_ASSERT_FLOAT_WITHIN(1.5f, 8, 1 / c.rate);
}

// One accepted record of a Client that announces its next sample.
void takeRecord(ds::Client& c, uint32_t frame, uint16_t record, uint8_t next) {
    ss::slotAnswered(c, frame, record, next, true);
    ss::recordTaken(c, frame, record, true);
}

// The newest record is lost, and its announcement comes with an older one. The next newest record then seems to have come after
// one period with all the numbers of the gap. One such interval may not multiply the rate.
void err_299_an_older_record_does_not_multiply_the_rate() {
    constexpr uint8_t kPeriod = 40;
    for (const unsigned missed : {8u, 20u, 100u, 1000u}) {
        ds::Client c;
        uint32_t frame = 100;
        uint16_t record = 1;
        for (; record < 20; ++record, frame += kPeriod) takeRecord(c, frame, record, kPeriod);
        TEST_ASSERT_FLOAT_WITHIN(0.01f, 1, c.rate * kPeriod);
        frame += missed * kPeriod;
        takeRecord(c, frame, record, kPeriod);
        TEST_ASSERT_GREATER_THAN_FLOAT(0.7f, c.rate * kPeriod);
        frame += kPeriod;
        takeRecord(c, frame, uint16_t(record + missed + 1), kPeriod);
        TEST_ASSERT_FLOAT_WITHIN(0.15f, 1, c.rate * kPeriod);
    }
}

// The price: a true rise is learned in 9 records and not in 6 (within a factor of 1.1, period halved).
void a_true_rise_of_the_rate_is_learned() {
    ds::Client c;
    uint32_t frame = 100;
    uint16_t record = 1;
    for (; record < 20; ++record, frame += 40) takeRecord(c, frame, record, 40);
    takeRecord(c, frame, record, 20);  // From here on a sample each 20 frames.
    unsigned records = 0;
    while (c.rate * 20 < 1 / 1.1f) {
        frame += 20;
        takeRecord(c, frame, ++record, 20);
        TEST_ASSERT_LESS_THAN_UINT(13, ++records);
    }
    std::printf("records until the halved period is learned: %u\n", records);
}

// A draining Client with a rest of 258 frames has no second slot in a span. Cut to 8 bits the rest was 2 frames.
void err_307_a_long_rest_is_not_cut() {
    constexpr uint16_t kCount = 5;
    ds::Client clients[kCount];
    for (auto& c : clients) {
        ss::slotAnswered(c, 1, 1, 40, true);
        c.rate = 1.0f / 300;
        c.nextDue = 300;
    }
    const uint32_t sent[kCount]{0, 0, 0, 0, 299};  // No slot for the last one, so tables with repeats are tried too.
    ss::Rules rules;
    rules.minFrames = rules.maxFrames = 8;
    rules.group = 0;
    ss::Table table;
    ss::Builder(clients, sent, kCount, 32, true, [](uint8_t) { return uint8_t(10); }, [](uint8_t) { return 258u; },
                [](uint8_t) { return true; }, [](uint32_t) { return 2u; }, rules).build(table, 300, 2, {});
    TEST_ASSERT_EQUAL_UINT8(4, table.n);
    for (uint8_t i = 0; i < table.n; ++i) TEST_ASSERT_EQUAL_UINT8(0, table.entries[i].every);
}

void announced_misses_count_once_for_each_beacon() {
    ds::Client c = announcing(100, 1);
    const auto delivery = c.delivery;
    ss::slotEmpty(c, 104, 2, 104);
    const auto once = c;
    TEST_ASSERT_EQUAL_UINT8(1, c.duePolls);
    TEST_ASSERT_LESS_THAN_UINT8(delivery, c.delivery);
    ss::slotEmpty(c, 106, 2, 104);
    ss::slotEmpty(c, 108, 2, 104);
    TEST_ASSERT_EQUAL_UINT8(1, c.duePolls);
    TEST_ASSERT_EQUAL_UINT8(1, c.unanswered);
    TEST_ASSERT_EQUAL_UINT8(once.delivery, c.delivery);
    TEST_ASSERT_EQUAL_UINT32(108, c.lastPoll);
    ss::slotEmpty(c, 112, 3, 112);  // The next Beacon.
    TEST_ASSERT_EQUAL_UINT8(2, c.duePolls);
    // A Client that answered under this Beacon heard it, so each later miss is a loss of its own.
    ss::slotAnswered(c, 120, 4, 1, true);
    ss::slotEmpty(c, 121, 4, 120);
    ss::slotEmpty(c, 122, 4, 120);
    TEST_ASSERT_EQUAL_UINT8(2, c.duePolls);
}

// A Client with a later table slot sends in an open slot only if it did not hear the Beacon. So it misses all its table slots
// of the span, and they count at most once.
void err_295_misses_after_data_in_an_open_slot_count_at_most_once() {
    ds::Client clients[2];
    const uint32_t sent[2]{};
    for (auto& c : clients) ss::slotAnswered(c, 190, 9, 1, true);
    ss::DeadSpan dead;
    dead.begin(clients, sent, 2, 200);
    // Client 0 sends in a reserved slot before its first table slot, Client 1 after it.
    ss::slotEmpty(clients[1], 201, 10, 200, dead.openAnswered(1));
    TEST_ASSERT_EQUAL_UINT8(1, clients[1].duePolls);
    for (uint16_t p = 0; p < 2; ++p) {
        ss::slotAnswered(clients[p], 202, 10, 1, true);
        dead.openAnswer(p);
        const auto after = clients[p];
        for (uint32_t f = 203; f < 211; ++f) ss::slotEmpty(clients[p], f, 10, 200, dead.openAnswered(p));
        TEST_ASSERT_EQUAL_UINT8(0, clients[p].duePolls);
        TEST_ASSERT_EQUAL_UINT8(0, clients[p].unanswered);
        TEST_ASSERT_EQUAL_UINT8(after.delivery, clients[p].delivery);
        TEST_ASSERT_FALSE(clients[p].silent());
    }
    dead.begin(clients, sent, 2, 212);  // The next Beacon counts again.
    TEST_ASSERT_FALSE(dead.openAnswered(0));
    ss::slotEmpty(clients[0], 212, 11, 212, dead.openAnswered(0));
    TEST_ASSERT_EQUAL_UINT8(1, clients[0].duePolls);
}

struct Span {
    ds::Client clients[4];
    uint32_t sent[4]{};
    ss::DeadSpan dead;
    uint32_t frame = 200;
    uint16_t turn = 10;

    explicit Span(uint8_t next = 1) {
        for (auto& c : clients) ss::slotAnswered(c, 190, 9, next, true);
    }
    void begin() { dead.begin(clients, sent, 4, frame); }
    void miss(uint16_t p, uint32_t f) {
        dead.empty(clients[p], f);
        ss::slotEmpty(clients[p], f, turn, frame);
        sent[p] = f;
    }
    void next() { frame += 8; ++turn; }
};

void a_span_that_nobody_answers_is_taken_back() {
    Span s;
    ds::Client before[4];
    std::copy_n(s.clients, 4, before);
    s.begin();
    s.miss(0, 200);
    s.miss(1, 200);
    TEST_ASSERT_FALSE(s.dead.endFrame(s.clients, s.sent));
    s.miss(2, 201);
    // Received in an open slot of this span: this Client keeps its news.
    ss::slotAnswered(s.clients[3], 201, s.turn, 9, true);
    TEST_ASSERT_TRUE(s.dead.endFrame(s.clients, s.sent));
    for (unsigned p = 0; p < 3; ++p) {
        TEST_ASSERT_EQUAL_MEMORY(&before[p], &s.clients[p], sizeof(ds::Client));
        TEST_ASSERT_EQUAL_UINT32(0, s.sent[p]);
    }
    TEST_ASSERT_EQUAL_UINT32(201, s.clients[3].lastAnswer);
    s.miss(0, 202);  // The table goes on. Its later misses are taken back as well.
    TEST_ASSERT_TRUE(s.dead.endFrame(s.clients, s.sent));
    TEST_ASSERT_EQUAL_MEMORY(&before[0], &s.clients[0], sizeof(ds::Client));
    s.dead.answer();  // One late answer: the Beacon was heard.
    s.miss(1, 203);
    TEST_ASSERT_FALSE(s.dead.endFrame(s.clients, s.sent));
    TEST_ASSERT_EQUAL_UINT8(1, s.clients[1].unanswered);
}

// DATA in a rescue slot of a dead span, before the misses, after them, or twice (ERR-294). Only the table writes the misses, and only the
// DATA writes the record, its times and the last send time. So each of them goes back or stays by itself.
void a_dead_span_keeps_what_rescue_data_told() {
    struct Case { uint32_t rescues[2]; bool again; };
    for (const auto& c : {Case{{200, 0}, false}, Case{{203, 0}, false}, Case{{200, 203}, false}, Case{{203, 0}, true}}) {
        Span s;
        for (auto& client : s.clients) ss::recordTaken(client, 190, 500, true);
        s.sent[3] = 190;
        ds::Client expected = s.clients[3];
        uint32_t last = 0;
        uint16_t record = c.again ? 0 : 500;  // A restarted Client counts from 1.
        s.begin();
        for (uint32_t frame = 200; frame < 205; ++frame) {
            if (frame < 203) s.miss(uint16_t(frame - 200), frame);
            s.miss(3, frame);  // The table had a slot for this Client in each frame.
            if (std::find(c.rescues, c.rescues + 2, frame) != c.rescues + 2) {
                const bool same = !c.again;
                ++record;
                for (auto* client : {&s.clients[3], &expected}) {
                    ss::rescueTaken(*client, frame, 40);
                    ss::recordTaken(*client, frame, record, same);
                }
                s.dead.rescued(3, frame);
                s.sent[3] = last = frame;
            }
            s.dead.endFrame(s.clients, s.sent);
        }
        TEST_ASSERT_TRUE(s.dead.dead());
        const auto& client = s.clients[3];
        TEST_ASSERT_EQUAL_MEMORY(&expected, &client, sizeof(client));
        TEST_ASSERT_EQUAL_UINT32(last + 40, client.nextDue);
        TEST_ASSERT_EQUAL_UINT16(record, client.record);
        TEST_ASSERT_EQUAL_UINT32(last, s.sent[3]);
        TEST_ASSERT_EQUAL_UINT8(0, client.unanswered);
        TEST_ASSERT_TRUE(ds::olderRecord(client, 206, uint16_t(record - 1)));
        TEST_ASSERT_FALSE(ds::olderRecord(client, 206, uint16_t(record + 1)));
    }
}

void the_third_dead_span_in_a_row_counts() {
    Span s;
    for (unsigned run = 0; run < 3; ++run) {
        s.begin();
        for (uint16_t p = 0; p < 4; ++p) s.miss(p, s.frame);
        TEST_ASSERT_EQUAL(run < 2, s.dead.endFrame(s.clients, s.sent));
        TEST_ASSERT_EQUAL_UINT8(run < 2 ? 0 : 1, s.clients[0].unanswered);
        s.next();
    }
}

// DATA later in the span ends the dead span, but its first slots stay taken back. So it counts as one of the two.
void a_dead_span_with_a_later_answer_counts_in_the_row() {
    Span s;
    for (unsigned run = 0; run < 3; ++run) {
        s.begin();
        for (uint16_t p = 0; p < 3; ++p) s.miss(p, s.frame);
        TEST_ASSERT_EQUAL(run < 2, s.dead.endFrame(s.clients, s.sent));
        s.dead.answer();
        ss::slotAnswered(s.clients[3], s.frame + 1, s.turn, 1, true);
        TEST_ASSERT_FALSE(s.dead.endFrame(s.clients, s.sent));
        TEST_ASSERT_EQUAL_UINT8(run < 2 ? 0 : 1, s.clients[0].unanswered);
        s.next();
    }
}

void missing_random_samples_are_no_dead_span() {
    Span s(ds::kNoHint);
    for (auto& c : s.clients) c.rate = 4;  // Expected for sure, but nobody announced it.
    s.begin();
    for (uint16_t p = 0; p < 4; ++p) s.miss(p, 200);
    TEST_ASSERT_FALSE(s.dead.endFrame(s.clients, s.sent));
    TEST_ASSERT_EQUAL_UINT8(1, s.clients[0].unanswered);
}

// Six Clients with a sample each 15 s. One Beacon reaches nobody. The Gateway keeps what it knew about each of them.
void a_beacon_that_nobody_hears_changes_no_client() {
    constexpr uint16_t kClients = 6;
    LinkPair pair(kClients, [](void*, const PayloadDelivery&) { return SinkResult::ACCEPTED; }, nullptr, 0, nullptr,
                  ScheduleMode::ADAPTIVE);
    pair.tickUs = 4000;
    pair.snrDb = 5;
    bool lose = false;
    pair.drop = [&](MessageType type, size_t, size_t, uint64_t) { return lose && type == MessageType::BEACON; };
    uint64_t next[kClients];
    for (uint16_t i = 0; i < kClients; ++i) next[i] = 20000000ull + 500000ull * i;
    const auto step = [&] {
        for (uint16_t i = 0; i < kClients; ++i) {
            if (pair.now < next[i]) continue;
            uint8_t bytes[8]{};
            put32(bytes, i + 1u);
            put16(bytes + 4, uint16_t(pair.now / 1000000));
            pair.client(i).port->submit(bytes, sizeof(bytes));
            next[i] += 15000000;
            pair.client(i).port->setNextSampleAt(next[i]);
        }
        pair.tick();
    };
    while (pair.now < 300000000) step();
    const auto& link = *pair.gateway().link;
    const auto beacons = [&] {
        return std::count_if(pair.history.begin(), pair.history.end(),
                             [](const CapturedPacket& p) { return p.bytes[3] == uint8_t(MessageType::BEACON); });
    };
    // Lose exactly one Beacon.
    const auto count = beacons();
    lose = true;
    while (beacons() == count) step();
    ds::Client before[kClients];
    ds::Link links[kClients];
    while (pair.gateway().radio.transmitting()) step();
    step();
    for (uint16_t p = 0; p < kClients; ++p) {
        before[p] = MulticlientLinkTestAccess::demand(link, p);
        links[p] = MulticlientLinkTestAccess::peer(link, p);
        TEST_ASSERT_TRUE(before[p].knownDue());
        TEST_ASSERT_EQUAL_UINT8(0, before[p].unanswered);
    }
    bool dead = false;
    unsigned kept = 0;
    while (beacons() == count + 1) {
        step();
        dead = dead || MulticlientLinkTestAccess::dead(link);
        if (!MulticlientLinkTestAccess::dead(link)) continue;
        kept = 0;
        for (uint16_t p = 0; p < kClients; ++p) {
            const auto& now = MulticlientLinkTestAccess::demand(link, p);
            kept += now.unanswered == 0 && now.delivery >= before[p].delivery && now.duePolls == 0;
            TEST_ASSERT_LESS_OR_EQUAL_UINT8(links[p].sf, MulticlientLinkTestAccess::peer(link, p).sf);
        }
    }
    TEST_ASSERT_TRUE(dead);
    TEST_ASSERT_EQUAL_UINT(kClients, kept);
}

// Frames for a packet of this airtime at a share of the time, beside the longest packet and the 2 s of the watchdog.
uint32_t gapAt(double share, uint32_t longest, uint32_t air) {
    const double rate = (share * 3600e6 - longest - 2e6) / 3600e6;
    return uint32_t(std::ceil(air / (rate * v10::kFrameUs)));
}
uint32_t beaconGap(uint32_t air) { return std::max<uint32_t>(v10::kMinFrames, gapAt(0.005, airAtSf(kRadioPacketLimit, kControlSf), air)); }
uint32_t dataRest(uint8_t sf) { return gapAt(0.005, bf::dataAir(32, 10), bf::dataAir(32, sf)); }

// Table A of the proof of the wait: 0.5 %, SF10, 128 Clients of which 4 have a period of 60 frames and the others one of 8.
// Without the rule for overdue Clients the turns left some of them out in 300 of 300 Beacons.
void no_client_of_a_full_turn_list_waits_longer_than_the_bound() {
    constexpr unsigned kCount = 128, kBeacons = 300, kBound = 21;
    static ds::Client clients[kCount];
    static uint32_t sent[kCount];
    static ss::Table table;
    for (auto& client : clients) client = {}, client.lastPoll = client.lastAnswer = client.lastSample = 999;
    std::fill(std::begin(sent), std::end(sent), 0u);
    ss::Cursor turns{};
    unsigned slots = 0, longest = 0, lists = 0;
    uint32_t frame = 1000;
    for (uint16_t turn = 1; turn <= kBeacons; ++turn) {
        for (unsigned p = 0; p < kCount; ++p) {
            const unsigned period = p < 4 ? 60 : 8;
            auto& client = clients[p];
            client.flags = ds::Client::kKnownDue | ds::Client::kSample | ds::Client::kAnswer;
            client.delivery = 255;
            client.rate = 1.0f / float(period);
            client.nextDue = frame + 1 + (period - 1 + p * 7 % period - frame % period) % period;
        }
        ss::Rules rules;
        rules.turnStart = turns.start;
        rules.turnRound = turns.round;
        const ss::Feedback back{uint8_t(slots), 0, 0, v10::RescueRule::kBits};
        ss::Builder(clients, sent, kCount, 32, true, [](uint8_t) { return uint8_t(10); }, dataRest,
                    [](uint8_t) { return false; }, beaconGap, rules).build(table, frame, turn, back);
        TEST_ASSERT_NOT_EQUAL(0, table.frames);
        v10::Beacon beacon;
        beacon.ceiling = 32;
        for (uint8_t sf = 7; sf <= 10; ++sf) beacon.rest.frames[sf - 7] = dataRest(sf);
        beacon.m = back.slots;
        beacon.ackBack = slots ? 32 : 0;
        ss::toBeacon(table, 32, beacon);
        TEST_ASSERT_TRUE(v10::validCalendar(beacon));  // The wire can carry each table.
        TEST_ASSERT_EQUAL_UINT(table.slots, v10::slotCount(beacon));
        if (table.turns) turns = {table.nextStart, table.nextRound}, ++lists;
        slots = table.slots;
        ss::forEachSlot(table, [&](const ss::Slot& slot, uint8_t offset) {
            sent[slot.position] = frame + offset;
            ss::slotAnswered(clients[slot.position], frame + offset, turn, 1, true);
        });
        for (const auto& client : clients) longest = std::max<unsigned>(longest, uint16_t(turn - client.lastTurn));
        frame += std::max<uint32_t>(table.frames, beaconGap(ss::beaconAir(table.bits(), table.frames, back)));
    }
    std::printf("WAIT_CASE_A,beacons=%u,lists_with_turns=%u,longest=%u\n", kBeacons, lists, longest);
    TEST_ASSERT_GREATER_THAN_UINT(100, lists);
    TEST_ASSERT_LESS_OR_EQUAL_UINT(kBound, longest);
}

// A Gateway limit of 881 ppm: gaps above 65,535 frames still decide between two tables. 63 Clients waited too long, and one
// with a period of 20 frames could have a repeat, which makes the Beacon larger and the gap longer.
void a_very_long_gap_still_counts_in_full() {
    constexpr uint8_t kCount = 64;
    static ds::Client clients[kCount];
    static uint32_t sent[kCount];
    static ss::Table table;
    std::fill(std::begin(clients), std::end(clients), ds::Client{});
    std::fill(std::begin(sent), std::end(sent), 0u);
    auto& last = clients[kCount - 1];
    last.flags = ds::Client::kKnownDue | ds::Client::kSample;
    last.rate = 1.0f / 20;
    last.nextDue = 100000;
    last.lastTurn = 29;
    const auto gap = [](uint32_t air) {
        return ds::Pacer::spacingFrames(air, 3600360000ull, 881 * 3600ull, airAtSf(kRadioPacketLimit, kControlSf) + 2000000, v10::kFrameUs);
    };
    ss::Builder(clients, sent, kCount, 32, true, [](uint8_t) { return uint8_t(7); }, [](uint8_t) { return 1u; },
                [](uint8_t) { return false; }, gap).build(table, 100000, 30, {});
    TEST_ASSERT_EQUAL_UINT8(64, table.slots);
    TEST_ASSERT_EQUAL_UINT8(0, table.repeats);
    TEST_ASSERT_EQUAL_UINT32(149947, gap(ss::beaconAir(table.bits(), table.frames, {})));
}

// 120 slow random Clients ask for eight open slots in each frame. The eight faster ones still get their steady slots.
void open_slots_leave_room_for_steady_ones() {
    static ds::Client clients[128];
    static uint32_t sent[128];
    static ss::Table table;
    std::fill(std::begin(sent), std::end(sent), 0u);
    for (const uint8_t ceiling : {uint8_t(32), uint8_t(64)}) {
        for (uint8_t sf = 7; sf <= 10; ++sf) {
            for (unsigned p = 0; p < 128; ++p) {
                clients[p] = {};
                clients[p].flags = ds::Client::kAnswer | ds::Client::kSample | ds::Client::kIrregular;
                clients[p].rate = p < 120 ? 1.0f / 33 : 1.0f / 8;
                clients[p].lastTurn = 9;
                clients[p].lastPoll = clients[p].lastAnswer = clients[p].lastSample = 999;
            }
            ss::Builder(clients, sent, 128, ceiling, true, [&](uint8_t) { return sf; }, [](uint8_t) { return 1u; },
                        [](uint8_t) { return false; }, [](uint32_t) { return 1u; }).build(table, 1000, 10, {});
            unsigned steady = 0;
            for (unsigned i = 0; i < table.n; ++i) steady += table.entries[i].position >= 120;
            std::printf("OPEN_ROOM,ceiling=%u,sf=%u,frames=%u,slots=%u,steady=%u\n", ceiling, sf, table.frames, table.slots, steady);
            TEST_ASSERT_GREATER_THAN_UINT(0, steady);
            v10::Beacon beacon;
            beacon.ceiling = ceiling;
            ss::toBeacon(table, ceiling, beacon);
            TEST_ASSERT_TRUE(v10::validCalendar(beacon));
        }
    }
}

// More than 62 Clients waited too long. The entries keep their 64 places and the list gives way.
void overdue_clients_keep_64_entries_and_refuse_the_list() {
    static ds::Client clients[128];
    static uint32_t sent[128];
    static ss::Table table;
    for (unsigned p = 0; p < 128; ++p) {
        clients[p] = {};
        clients[p].flags = ds::Client::kKnownDue | ds::Client::kPeriod;
        clients[p].rate = 1.0f / 8;
        clients[p].nextDue = 100;
        clients[p].lastPoll = 95;
        clients[p].lastTurn = p < 80 ? 1 : 39;  // Turn 40: 80 Clients waited 39 Beacons.
    }
    ss::Rules rules;
    rules.minFrames = 32;  // Room for all places. A shorter span has fewer.
    ss::Builder builder(clients, sent, 128, 32, true, [](uint8_t) { return uint8_t(7); }, [](uint8_t) { return 1; },
                        [](uint8_t) { return false; }, [](uint32_t) { return 1; }, rules);
    builder.build(table, 100, 40, {});
    TEST_ASSERT_EQUAL_UINT8(64, table.n);
    TEST_ASSERT_EQUAL_UINT8(0, table.members);
    TEST_ASSERT_FALSE(table.turns);
    for (unsigned i = 0; i < 64; ++i) TEST_ASSERT_LESS_THAN_UINT8(80, table.entries[i].position);
    v10::Beacon beacon;
    beacon.ceiling = 32;
    ss::toBeacon(table, 32, beacon);
    TEST_ASSERT_EQUAL_UINT8(v10::List::NONE, beacon.list.form);
    TEST_ASSERT_TRUE(v10::validCalendar(beacon));
}

// Members take turns only beside every Client that waited too long. At SF10 two frames have room for fewer of them than
// this, so the span with turns is longer.
void turns_leave_out_no_client_that_waited_too_long() {
    constexpr unsigned kCount = 16;
    static ds::Client clients[kCount];
    static uint32_t sent[kCount];
    static ss::Table table;
    for (unsigned overdue = 8; overdue < kCount; ++overdue) {
        for (unsigned p = 0; p < kCount; ++p) {
            clients[p] = {};
            clients[p].flags = ds::Client::kSample | ds::Client::kAnswer;
            clients[p].delivery = 255;
            clients[p].rate = 1.0f / 8;
            clients[p].lastPoll = clients[p].lastAnswer = clients[p].lastSample = 995;
            clients[p].lastTurn = p < overdue ? 1 : 39;  // Turn 40: the first ones waited 39 Beacons.
        }
        ss::Builder(clients, sent, kCount, 32, true, [](uint8_t) { return uint8_t(10); }, [](uint8_t) { return 1u; },
                    [](uint8_t) { return false; }, [](uint32_t) { return 1u; }).build(table, 1000, 40, {});
        TEST_ASSERT_TRUE(table.turns);
        std::set<unsigned> served;
        for (unsigned i = 0; i < table.n; ++i) served.insert(table.entries[i].position);
        for (unsigned p = 0; p < overdue; ++p) TEST_ASSERT_EQUAL_UINT(1, served.count(p));
    }
}

// The board selects the slots without heap memory (ERR-238): a table of 64 entries over 32 frames, and one with a list.
void the_selection_takes_no_heap_memory() {
    static ds::Client clients[128];
    static uint32_t sent[128];
    static ss::Table table;
    for (const bool listed : {false, true}) {
        const uint16_t count = listed ? 128 : 64;
        for (unsigned p = 0; p < count; ++p) {
            clients[p] = {};
            clients[p].flags = ds::Client::kKnownDue | ds::Client::kPeriod;
            clients[p].rate = listed ? 1.0f / 8 : 1.0f / 64;
            clients[p].nextDue = 100 + (p * 37) % 32;
            clients[p].lastPoll = 95;
            clients[p].lastTurn = 39;
        }
        ss::Rules rules;
        rules.minFrames = 32;
        ss::Builder builder(clients, sent, count, 32, true, [](uint8_t) { return uint8_t(7); }, [](uint8_t) { return 1; },
                            [](uint8_t) { return false; }, [](uint32_t) { return 1; }, rules);
        const auto before = allocations;
        builder.build(table, 100, 40, {});
        const auto taken = allocations - before;
        TEST_ASSERT_EQUAL_UINT(0, taken);
        if (listed) TEST_ASSERT_GREATER_THAN_UINT8(0, table.members);
        else TEST_ASSERT_EQUAL_UINT8(64, table.n);
        for (unsigned i = 1; i < table.n; ++i) TEST_ASSERT_LESS_OR_EQUAL_UINT8(table.entries[i].offset, table.entries[i - 1].offset);
    }
    const auto before = allocations;
    ::operator delete(::operator new(1));
    TEST_ASSERT_EQUAL_UINT(1, allocations - before);  // The counter works.
}

// The last frames before the 32-bit number ends, with lists. No span goes past the end, and the next session serves all Clients.
void lists_end_with_the_frame_numbers_and_go_on_in_a_new_session() {
    constexpr size_t kClients = 40;
    static std::map<uint16_t, std::set<uint32_t>> sessions;
    sessions.clear();
    struct Accept { static SinkResult sink(void*, const PayloadDelivery& d) { sessions[d.source].insert(d.gatewayBoot); return SinkResult::ACCEPTED; } };
    LinkPair pair(kClients, Accept::sink, nullptr, 0, nullptr, ScheduleMode::ADAPTIVE, limitedSite());
    pair.tickUs = 4000;
    static PayloadQueue queues[kClients];
    QueueSettings newest;
    newest.policy = QueuePolicy::LATEST_VALUE;
    uint64_t next[kClients];
    for (size_t i = 0; i < kClients; ++i) {
        TEST_ASSERT_TRUE(queues[i].begin(newest, 32, uint32_t(7 + i)));
        pair.client(i).queue = &queues[i];
        next[i] = 1500000 * i;
    }
    pair.tick();
    MulticlientLinkTestAccess::startAt(*pair.gateway().link, UINT32_MAX - 160);
    const uint8_t sample[7]{1};
    while (pair.now < 2400000000) {
        for (size_t i = 0; i < kClients; ++i) if (pair.now >= next[i]) {
            queues[i].submit(sample, sizeof(sample));
            next[i] += 60000000;
            pair.client(i).port->setNextSampleAt(next[i]);
        }
        pair.tick();
    }
    unsigned lists[2]{}, beacons[2]{};
    uint32_t session = 0, end = 0;
    for (const auto& packet : pair.history) {
        if (packet.bytes[3] != uint8_t(MessageType::BEACON)) continue;
        v10::Beacon body;
        TEST_ASSERT_TRUE(v10::decode(packet.bytes + kHeaderSize, packet.bytes[26], body));
        const auto frame = get32(packet.bytes + 16);
        TEST_ASSERT_TRUE(v10::validSpan(frame, body.frames));
        if (!session) session = get32(packet.bytes + 12);
        const bool second = get32(packet.bytes + 12) != session;
        if (second && !beacons[1]) TEST_ASSERT_EQUAL_UINT32(1, frame);
        if (!second) end = frame + body.frames - 1;
        ++beacons[second];
        lists[second] += body.list.form != v10::List::NONE;
    }
    std::printf("FRAME_END,beacons=%u+%u,lists=%u+%u,last_frame_before_the_end=%lu\n", beacons[0], beacons[1], lists[0], lists[1],
                static_cast<unsigned long>(UINT32_MAX - end));
    TEST_ASSERT_GREATER_THAN_UINT(0, lists[0]);
    TEST_ASSERT_GREATER_THAN_UINT(0, lists[1]);
    TEST_ASSERT_EQUAL_UINT(kClients, sessions.size());
    for (const auto& client : sessions) TEST_ASSERT_EQUAL_UINT(2, client.second.size());
}

// A processor that needs too long for a table with a list loses this Beacon. The next ones come in time, without a list.
void a_slow_selection_goes_on_without_lists() {
    LinkPair pair(1, nullptr, nullptr, 128, nullptr, ScheduleMode::ADAPTIVE, limitedSite());  // Without a limit entries are enough.
    pair.tickUs = 4000;
    pair.tick();
    auto& gateway = pair.gateway();
    const auto beacons = [&] { return std::count_if(pair.history.begin(), pair.history.end(), [](const CapturedPacket& p) {
        return p.bytes[3] == uint8_t(MessageType::BEACON); }); };
    const auto listed = [&](unsigned count) {  // Lists in the next Beacons. Every Client always has a sample.
        unsigned lists = 0;
        for (const auto end = beacons() + count; beacons() < end;) {
            const auto before = pair.history.size();
            const auto frame = gateway.link->telemetry().frame;
            for (uint16_t p = 0; p < 128; ++p) {
                auto& d = MulticlientLinkTestAccess::demandOf(*gateway.link, p);
                d.flags = ds::Client::kKnownDue | ds::Client::kSample | ds::Client::kAnswer;
                d.rate = 1.0f / 8;
                d.nextDue = frame + 1 + p % 8;
                d.unanswered = 0;
                d.missed = 0;
            }
            pair.tick();
            if (pair.history.size() == before || pair.history.back().bytes[3] != uint8_t(MessageType::BEACON)) continue;
            v10::Beacon body;
            TEST_ASSERT_TRUE(v10::decode(pair.history.back().bytes + kHeaderSize, pair.history.back().bytes[26], body));
            lists += body.list.form != v10::List::NONE;
        }
        return lists;
    };
    TEST_ASSERT_GREATER_THAN_UINT(0, listed(8));
    while (MulticlientLinkTestAccess::prepared(*gateway.link) || pair.now + pair.tickUs < MulticlientLinkTestAccess::selection(*gateway.link)) pair.tick();
    const auto late = gateway.link->telemetry().cryptoLate;
    pair.now = MulticlientLinkTestAccess::selection(*gateway.link);
    host_clock::set(pair.now);
    host_clock::delayAfterNextRead(700000);  // The first read of this loop is the start of the selection.
    gateway.link->update(pair.now, {});
    TEST_ASSERT_GREATER_OR_EQUAL_UINT32(700000, gateway.link->telemetry().worstSelectionUs);
    TEST_ASSERT_EQUAL_UINT32(late + 1, gateway.link->telemetry().cryptoLate);
    TEST_ASSERT_EQUAL_UINT(0, listed(32));
    TEST_ASSERT_EQUAL_UINT32(late + 1, gateway.link->telemetry().cryptoLate);
    TEST_ASSERT_GREATER_THAN_UINT(0, listed(8));
}

// The restart history and the delivery store write only where 500 ms are free. A full Gateway has such a place in each span.
void a_full_gateway_has_room_for_a_flash_write_in_each_span() {
    for (const auto mode : {ScheduleMode::ADAPTIVE, ScheduleMode::ROTATION}) for (const bool limited : {false, true}) {
        LinkPair pair(1, nullptr, nullptr, 128, nullptr, mode, limited ? limitedSite() : attenuatedSite());
        pair.tickUs = 4000;
        pair.tick();
        auto& gateway = *pair.gateway().link;
        FaultStorage history;
        RestartGuard guard(&history);
        unsigned least = UINT32_MAX;
        guard.boot(6, 0);  // A watchdog reset: the clear of the count is pending.
        unsigned beacons = 0, room = 0, slots = 0;
        while (beacons < 40 || pair.now < kRestartStableUs + 60000000) {
            const auto before = pair.history.size();
            const auto frame = gateway.telemetry().frame;
            for (uint16_t p = 0; p < 128; ++p) {
                auto& d = MulticlientLinkTestAccess::demandOf(gateway, p);
                d.flags = ds::Client::kKnownDue | ds::Client::kSample | ds::Client::kAnswer;
                d.rate = 1.0f / 2;
                d.nextDue = frame + 1 + p % 2;
                d.unanswered = 0;
                d.missed = 0;
            }
            MulticlientLinkTestAccess::nearby(gateway);  // SF7 for all gives the densest table.
            pair.tick();
            const bool free = gateway.safeToRefreshDisplay(pair.now, kHistoryWriteBudgetUs);
            room += free;
            guard.service(pair.now, true, free);
            if (pair.history.size() == before || pair.history.back().bytes[3] != uint8_t(MessageType::BEACON)) continue;
            if (beacons++) TEST_ASSERT_GREATER_THAN_UINT(0, room);
            least = std::min(least, beacons > 1 ? room : least);
            slots = std::max<unsigned>(slots, gateway.telemetry().ack.slots);
            room = 0;
        }
        TEST_ASSERT_EQUAL_UINT(2, history.writes);
        TEST_ASSERT_EQUAL_UINT(0, guard.history().consecutive);
        TEST_ASSERT_GREATER_OR_EQUAL_UINT(limited && mode == ScheduleMode::ADAPTIVE ? 200 : 25, slots);
        TEST_ASSERT_GREATER_OR_EQUAL_UINT(100, least);  // Loops of 4 ms in which the write may begin.
    }
}

// If the entries alone also take too long, the tables of Rotation Mode follow. The Gateway never stays silent.
// Always in Adaptive Mode: the image of Rotation Mode has only the tables without a search, which are not slowed here.
void a_selection_that_is_always_slow_falls_back_to_rotation() {
    for (const uint32_t slowUs : {0u, 450000u, 1300000u}) {
        LinkPair pair(1, nullptr, nullptr, 128, nullptr, ScheduleMode::ADAPTIVE);
        pair.tickUs = 4000;
        std::string log;
        pair.serialCapture = [&](size_t node, const std::string& bytes) { if (!node) log += bytes; };
        auto& gateway = *pair.gateway().link;
        uint64_t due = 0;
        unsigned beacons = 0, slow = 0, rotated = 0;
        while (beacons < 80) {
            const auto before = pair.history.size();
            if (beacons && !MulticlientLinkTestAccess::prepared(gateway) && pair.now >= MulticlientLinkTestAccess::selection(gateway)) {
                const bool rotation = MulticlientLinkTestAccess::rotationNext(gateway);
                rotated += rotation;
                if (slowUs && !rotation) {
                    ++slow;
                    host_clock::delayAfterNextRead(slowUs);
                }
            }
            pair.tick();
            TEST_ASSERT_TRUE_MESSAGE(!due || pair.now < due + 3 * v10::kFrameUs, "No Beacon within three frames");
            if (pair.history.size() == before || pair.history.back().bytes[3] != uint8_t(MessageType::BEACON)) continue;
            v10::Beacon body;
            TEST_ASSERT_TRUE(v10::decode(pair.history.back().bytes + kHeaderSize, pair.history.back().bytes[26], body));
            due = pair.now + uint64_t(body.frames) * v10::kFrameUs;
            ++beacons;
        }
        const auto telemetry = gateway.telemetry();
        TEST_ASSERT_EQUAL_UINT32(slow, telemetry.beaconsUnprepared);
        unsigned lines = 0;
        for (size_t at = 0; (at = log.find("result=prepare_late", at)) != std::string::npos; ++at) ++lines;
        TEST_ASSERT_EQUAL(slowUs > 0, rotated > 0);
        TEST_ASSERT_EQUAL(slowUs > 0, lines > 0);
        TEST_ASSERT_TRUE(!slowUs || lines < slow);  // Two late ones in a row give one line.
        HealthInputs health;
        health.link = telemetry;
        char line[kLogLineBytes];
        TEST_ASSERT_TRUE(formatHealth(line, sizeof(line), health));
        TEST_ASSERT_NOT_NULL(std::strstr(line, (",beacons_unprepared=" + std::to_string(slow)).c_str()));
        TEST_ASSERT_EQUAL_UINT32(telemetry.session, pair.client().link->telemetry().session);
    }
}

// The Clients never saw the turns of a Beacon that did not go out, so the next list begins at the same place.
void only_a_sent_beacon_moves_the_turns() {
    LinkPair pair(1, nullptr, nullptr, 128, nullptr, ScheduleMode::ADAPTIVE, limitedSite());
    pair.tickUs = 4000;
    pair.tick();
    auto& gateway = pair.gateway();
    const auto& link = *gateway.link;
    const auto step = [&] {
        for (uint16_t p = 0; p < 128; ++p) {  // Every Client answers and announces nothing, so the Gateway lets them take turns.
            auto& d = MulticlientLinkTestAccess::demandOf(*gateway.link, p);
            d.flags = ds::Client::kSample | ds::Client::kAnswer;
            d.rate = 1.0f / 8;
            d.lastTurn = MulticlientLinkTestAccess::turn(link);
            d.unanswered = 0;
            d.missed = 0;
        }
        pair.tick();
    };
    const auto same = [](ss::Cursor a, ss::Cursor b) { return a.start == b.start && a.round == b.round; };
    unsigned unsent = 0, sent = 0;
    for (unsigned i = 0; i < 60 && (unsent < 3 || sent < 3); ++i) {
        while (MulticlientLinkTestAccess::prepared(link)) step();
        const auto before = MulticlientLinkTestAccess::turns(link);
        const bool refuse = i % 2;
        gateway.radio.admitFrames = !refuse;
        const auto packets = pair.history.size();
        while (!MulticlientLinkTestAccess::prepared(link)) step();
        const auto next = MulticlientLinkTestAccess::nextTurns(link);
        while (MulticlientLinkTestAccess::prepared(link) || gateway.radio.transmitting()) step();
        step();  // The turns move with the end of the transmission.
        TEST_ASSERT_EQUAL(refuse, pair.history.size() == packets);
        TEST_ASSERT_TRUE(same(MulticlientLinkTestAccess::turns(link), refuse ? before : next));
        if (!same(before, next)) ++(refuse ? unsent : sent);
    }
    TEST_ASSERT_GREATER_OR_EQUAL_UINT(3, unsent);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT(3, sent);
}

// What makes key and nonce of a DATA packet different within one generation: Client, session, frame and boot. The slot, the SF
// and the length are not among them, so two DATA of one Client in one frame are a repeat also in two slots.
std::vector<uint8_t> dataNonce(const CapturedPacket& packet) {
    std::vector<uint8_t> nonce(packet.bytes + 8, packet.bytes + 10);
    nonce.insert(nonce.end(), packet.bytes + 12, packet.bytes + 20);
    nonce.insert(nonce.end(), packet.bytes + kHeaderSize, packet.bytes + kHeaderSize + 4);
    return nonce;
}

// The Gateway restarts inside a span of 8 frames, which is longer than its wait without a transmit-time limit. The Clients
// keep the table that they have until it ends, whatever the new session announces, and then all of them follow the new one.
void restartInsideALongSpan(bool turns) {
    constexpr uint16_t kClients = 6;
    constexpr uint8_t kSpan = 8;
    static std::map<uint16_t, std::set<uint32_t>> sessions;
    sessions.clear();
    struct Accept { static SinkResult sink(void*, const PayloadDelivery& d) { sessions[d.source].insert(d.gatewayBoot); return SinkResult::ACCEPTED; } };
    LinkPair pair(kClients, Accept::sink, nullptr, 0, nullptr, ScheduleMode::ADAPTIVE);
    uint64_t next[kClients];
    for (uint16_t i = 0; i < kClients; ++i) next[i] = 20000000ull + 500000ull * i;
    const auto runTo = [&](uint64_t end) {
        while (pair.now < end) {
            for (uint16_t i = 0; i < kClients; ++i) {
                if (pair.now < next[i]) continue;
                const uint8_t sample[8]{uint8_t(i)};
                pair.client(i).port->submit(sample, sizeof(sample));
                next[i] += 15000000;
                pair.client(i).port->setNextSampleAt(next[i]);
            }
            pair.tick();
        }
    };
    runTo(150000000);
    while (MulticlientLinkTestAccess::prepared(*pair.gateway().link)) runTo(pair.now + 1);
    // The last Beacon of the old session is one of the test, at the next place of the lattice.
    size_t last = pair.history.size() - 1;
    while (pair.history[last].bytes[3] != uint8_t(MessageType::BEACON)) --last;
    v10::Beacon body;
    const auto& bytes = pair.history[last].bytes;
    TEST_ASSERT_TRUE(v10::decode(bytes + kHeaderSize, bytes[26], body));
    const auto session = get32(bytes + 12), frame = get32(bytes + 16) + body.frames;
    const auto start = pair.historyStarts[last] + uint64_t(body.frames) * v10::kFrameUs;
    v10::Beacon table;
    table.ceiling = 32;
    table.frames = kSpan;
    if (turns) {
        table.list.form = v10::List::TURNS;
        table.list.bytes = 1;
        for (uint8_t p = 0; p < kClients; ++p) table.list.set(table.list.in, p), table.list.sf[p] = 7;
    } else for (uint8_t p = 0; p < kClients; ++p) table.entries[table.n++] = {p, 7, 32}, ++table.count[2 + p];
    TEST_ASSERT_TRUE(v10::validCalendar(table));
    CapturedPacket packet;
    TEST_ASSERT_TRUE(pair.gateway().security->sealSpan({session, frame}, table, packet.bytes, packet.length));
    runTo(start - 100000);
    pair.power(0, false);
    runTo(start + v10::beaconAir(table));
    for (uint16_t i = 0; i < kClients; ++i) TEST_ASSERT_TRUE(pair.inject(i + 1, packet));
    pair.tick();
    for (uint16_t i = 0; i < kClients; ++i) TEST_ASSERT_EQUAL_UINT32(frame, pair.client(i).link->telemetry().frame);
    pair.allowOverlaps = true;
    const auto first = pair.history.size();
    pair.power(0, true);
    const auto end = start + uint64_t(kSpan) * v10::kFrameUs;
    runTo(end + 120000000);
    unsigned early = 0, old = 0, data = 0;
    std::set<std::vector<uint8_t>> headers;
    for (size_t i = first; i < pair.history.size(); ++i) {
        const auto& sent = pair.history[i];
        if (sent.bytes[3] == uint8_t(MessageType::BEACON)) {
            early += pair.historyStarts[i] < end;
            continue;
        }
        ++data;
        if (pair.historyStarts[i] < end) {
            ++old;
            TEST_ASSERT_EQUAL_UINT32(frame + (pair.historyStarts[i] - start) / v10::kFrameUs, get32(sent.bytes + 16));
        }
        headers.insert(dataNonce(sent));
    }
    size_t back = 0;
    for (const auto& client : sessions) back += client.second.size() == 2;
    std::printf("RESTART_IN_SPAN,turns=%d,beacons_in_the_old_span=%u,data_in_the_old_span=%u,overlaps=%u,clients_back=%zu\n", turns, early, old, pair.tableOverlaps, back);
    TEST_ASSERT_GREATER_THAN_UINT(0, early);
    TEST_ASSERT_GREATER_THAN_UINT(0, old);
    TEST_ASSERT_EQUAL_UINT(data, headers.size());  // No nonce twice.
    TEST_ASSERT_EQUAL_UINT(kClients, back);
}
void a_restart_inside_a_long_span_with_entries() { restartInsideALongSpan(false); }
void a_restart_inside_a_long_span_with_turns() { restartInsideALongSpan(true); }

// Unconfirmed Clients with the same history leave their backoff in the same frame. The random wait of 0 to 7 frames begins
// there and spreads them. When it began inside the backoff, all of them met again (cold start of 128 Clients, first hour).
void the_random_wait_begins_after_the_backoff() {
    constexpr uint32_t kHoldFrames = 12;
    std::set<uint32_t> frames;
    for (unsigned trial = 0; trial < 16; ++trial) {
        LinkPair pair(1, nullptr, nullptr, 1, nullptr, ScheduleMode::ADAPTIVE);
        auto& client = pair.client();
        const auto at = [&](uint64_t now, const RadioEvent& event = {}) { host_clock::set(now); client.link->update(now, event); };
        at(0);
        const auto session = pair.gateway().security->newBoot(0);
        uint64_t start = 20000000;
        for (const uint32_t frame : {1u, 3u}) {
            v10::Beacon beacon;
            beacon.ceiling = 32;
            beacon.frames = frame == 1 ? 2 : 32;
            CapturedPacket packet;
            TEST_ASSERT_TRUE(pair.gateway().security->sealSpan({session, frame}, beacon, packet.bytes, packet.length));
            if (frame == 3) start += 2 * uint64_t(v10::kFrameUs);
            auto event = client.radio.deliver(packet);
            event.hasCompletionTime = true;
            event.completionUs = start + v10::beaconAir(beacon);
            at(event.completionUs, event);
        }
        const auto end = start + kHoldFrames * uint64_t(v10::kFrameUs);
        MulticlientLinkTestAccess::holdOpen(*client.link, end);
        const uint8_t sample[7]{1};
        TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(client.port->submit(sample, sizeof(sample))));
        auto now = start + 2000000;
        while (!client.radio.transmitting() && now < end + 20 * uint64_t(v10::kFrameUs)) at(now += 4000);
        TEST_ASSERT_TRUE(client.radio.transmitting());
        const auto frame = get32(client.radio.lastTx.bytes + 16);
        TEST_ASSERT_TRUE(frame >= 3 + kHoldFrames && frame <= 3 + kHoldFrames + 8);
        frames.insert(frame);
    }
    TEST_ASSERT_GREATER_THAN_UINT(2, frames.size());
}

// One Client alone on the channel: the Gateway hears each DATA, in the first open slot of a frame as in the others.
void the_gateway_hears_each_open_slot() {
    struct Accept { static SinkResult sink(void* n, const PayloadDelivery&) { ++*static_cast<unsigned*>(n); return SinkResult::ACCEPTED; } };
    unsigned stored = 0;
    LinkPair pair(1, Accept::sink, &stored, 128, nullptr, ScheduleMode::ADAPTIVE);
    pair.tickUs = 4000;
    PayloadQueue queue;
    QueueSettings newest;
    newest.policy = QueuePolicy::LATEST_VALUE;
    TEST_ASSERT_TRUE(queue.begin(newest, 32, 7));
    pair.client().queue = &queue;
    pair.client().port->setNextSampleAt(1700000000);  // The samples come unannounced, so few of them find a table slot.
    const uint8_t sample[7]{1};
    for (uint64_t next = 0; pair.now < 1500000000; pair.tick()) if (pair.now >= next) queue.submit(sample, sizeof(sample)), next += 31000000;
    pair.runUntil(pair.now + 60000000);
    unsigned first = 0, others = 0, reserved = 0;
    for (const auto& packet : pair.history) if (packet.bytes[3] == uint8_t(MessageType::DATA)) reserved += packet.bytes[20] == v10::kReservedOpenBase + 1;
    for (const auto& packet : pair.history) if (packet.bytes[3] == uint8_t(MessageType::DATA) && v10::openSlot(packet.bytes[20]))
        ++(packet.bytes[20] == v10::kOpenBase ? first : others);
    std::printf("OPEN_HEARD,first=%u,others=%u,last=%u,data=%u,stored=%u\n", first, others, reserved, pair.clientDataTx, stored);
    TEST_ASSERT_TRUE(first > 3 && others > 3);
    TEST_ASSERT_GREATER_THAN_UINT(0, reserved);  // The last open slot is in use too.
    TEST_ASSERT_EQUAL_UINT(pair.clientDataTx, stored);
}

// The random wait grows only with spans whose open DATA got no answer, and at most to 8 frames.
void only_unanswered_open_data_raise_the_random_wait() {
    LinkPair pair(1, nullptr, nullptr, 0, nullptr, ScheduleMode::ADAPTIVE);
    pair.tickUs = 4000;
    pair.drop = [](MessageType type, size_t, size_t, uint64_t) { return type == MessageType::DATA; };
    PayloadQueue queue;
    QueueSettings newest;
    newest.policy = QueuePolicy::LATEST_VALUE;
    TEST_ASSERT_TRUE(queue.begin(newest, 32, 7));
    pair.client().queue = &queue;
    auto& link = *pair.client().link;
    const uint8_t sample[7]{1};
    unsigned tries = 0, open = 0, table = 0, onlyTable = 0, raised = 0;
    uint32_t frame = 0;
    uint64_t next = 0;
    for (size_t seen = 0; pair.now < 3600000000; pair.tick()) {
        if (pair.now >= next) queue.submit(sample, sizeof(sample)), next += 10000000;
        for (; seen < pair.history.size(); ++seen) if (pair.history[seen].bytes[3] == uint8_t(MessageType::DATA))
            ++(v10::openSlot(pair.history[seen].bytes[20]) ? open : table);
        const auto now = MulticlientLinkTestAccess::openTries(link);
        if (link.telemetry().session && MulticlientLinkTestAccess::attempts(link).count == 0 && link.telemetry().frame != frame && (open || table)) {
            TEST_ASSERT_EQUAL_UINT(std::min(3u, tries + (open ? 1 : 0)), now);
            onlyTable += !open;
            raised += open && tries >= 3;
            tries = now;
            frame = link.telemetry().frame;
            open = table = 0;
        }
    }
    std::printf("OPEN_WAIT,only_table=%u,raised_at_the_limit=%u\n", onlyTable, raised);
    TEST_ASSERT_GREATER_THAN_UINT(0, onlyTable);
    TEST_ASSERT_GREATER_THAN_UINT(0, raised);
}

// Every third frame gives its two reserved slots to the rescue slot. If its table is full, no open slot is left. A random wait
// of 0 or 1 frame that began there ended in the next frame in both cases, so Clients met again.
void the_random_wait_begins_in_a_frame_with_an_open_slot() {
    constexpr uint32_t kFull = 9;
    std::set<uint32_t> frames;
    for (unsigned trial = 0; trial < 16; ++trial) {
        LinkPair pair(1, nullptr, nullptr, 32, nullptr, ScheduleMode::ADAPTIVE);
        auto& client = pair.client();
        const auto at = [&](uint64_t now, const RadioEvent& event = {}) { host_clock::set(now); client.link->update(now, event); };
        at(0);
        const auto session = pair.gateway().security->newBoot(0);
        uint64_t start = 20000000;
        for (const uint32_t frame : {1u, kFull}) {
            v10::Beacon beacon;
            beacon.ceiling = 32;
            beacon.frames = 2;
            if (frame == kFull) {
                beacon.frames = 32;
                for (uint8_t p = 31; v10::validCalendar(beacon); --p) {  // Not the Client at position 0.
                    TEST_ASSERT_GREATER_THAN_UINT(0, p);
                    beacon.entries[beacon.n++] = {p, phy::maxDataSf, 32};
                    ++beacon.count[0];
                }
                --beacon.n;
                --beacon.count[0];
                TEST_ASSERT_TRUE(v10::rescueFrame(frame, beacon.rescue));
                TEST_ASSERT_EQUAL_UINT(v10::kReservedOpen, v10::frameSlots(beacon, 0).open);
                start += (kFull - 1) * uint64_t(v10::kFrameUs);
            }
            CapturedPacket packet;
            TEST_ASSERT_TRUE(pair.gateway().security->sealSpan({session, frame}, beacon, packet.bytes, packet.length));
            auto event = client.radio.deliver(packet);
            event.hasCompletionTime = true;
            event.completionUs = start + v10::beaconAir(beacon);
            at(event.completionUs, event);
        }
        MulticlientLinkTestAccess::missedOnce(*client.link);
        const uint8_t sample[7]{1};
        TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(client.port->submit(sample, sizeof(sample))));
        auto now = start + 2000000;
        while (!client.radio.transmitting() && now < start + 6 * uint64_t(v10::kFrameUs)) at(now += 4000);
        TEST_ASSERT_TRUE(client.radio.transmitting());
        frames.insert(get32(client.radio.lastTx.bytes + 16));
    }
    TEST_ASSERT_TRUE((frames == std::set<uint32_t>{kFull + 1, kFull + 2}));
}

// The Gateway sends no Beacon for 70 frames. A Client that hears nothing cannot know that, so the Gateway listens in each
// rescue slot. The list of open receptions reaches 31 frames back: it takes later records, but does not confirm them.
void the_gateway_hears_the_rescue_slot_in_a_pause() {
    struct Accept { static SinkResult sink(void* n, const PayloadDelivery&) { ++*static_cast<unsigned*>(n); return SinkResult::ACCEPTED; } };
    unsigned stored = 0;
    LinkPair pair(1, Accept::sink, &stored, 1, nullptr, ScheduleMode::ADAPTIVE);
    pair.tickUs = 4000;
    PayloadQueue queue;
    QueueSettings newest;
    newest.policy = QueuePolicy::LATEST_VALUE;
    TEST_ASSERT_TRUE(queue.begin(newest, 32, 7));
    pair.client().queue = &queue;
    const uint8_t sample[7]{1};
    uint64_t next = 0;
    const auto drive = [&](uint64_t end) {
        for (; pair.now < end; pair.tick()) {
            if (pair.now < next) continue;
            queue.submit(sample, sizeof(sample));
            next += 20000000;
        }
    };
    drive(120000000);
    TEST_ASSERT_GREATER_THAN_UINT(0, stored);
    pair.drop = [](MessageType type, size_t, size_t, uint64_t) { return type == MessageType::BEACON; };
    drive(520000000);
    const auto last = [&](MessageType type) {
        auto i = pair.history.size();
        while (pair.history[i - 1].bytes[3] != uint8_t(type)) --i;
        return i - 1;
    };
    // Just after the start of a Beacon.
    const auto old = last(MessageType::BEACON);
    while (last(MessageType::BEACON) == old) drive(pair.now + 1);
    const auto paused = last(MessageType::BEACON);
    const auto first = get32(pair.history[paused].bytes + 16);
    MulticlientLinkTestAccess::pause(*pair.gateway().link, 70);
    const auto before = stored;
    drive(pair.historyStarts[paused] + 70 * uint64_t(v10::kFrameUs));
    unsigned rescues = 0, near = 0;
    for (auto i = paused + 1; i < pair.history.size(); ++i) {
        const auto& packet = pair.history[i];
        TEST_ASSERT_EQUAL_UINT8(uint8_t(MessageType::DATA), packet.bytes[3]);
        TEST_ASSERT_EQUAL_UINT8(v10::kRescueSlot, packet.bytes[20]);
        ++rescues;
        near += get32(packet.bytes + 16) - first < v10::kMaxFrames;
    }
    std::printf("RESCUE_PAUSE,packets=%u,in_reach_of_the_ack=%u\n", rescues, near);
    TEST_ASSERT_GREATER_THAN_UINT(near, rescues);
    TEST_ASSERT_GREATER_THAN_UINT(0, near);
    TEST_ASSERT_EQUAL_UINT(rescues, stored - before);
    while (last(MessageType::BEACON) == paused) drive(pair.now + 1);
    v10::Beacon body;
    const auto& packet = pair.history[last(MessageType::BEACON)];
    TEST_ASSERT_TRUE(v10::decode(packet.bytes + kHeaderSize, packet.bytes[26], body));
    TEST_ASSERT_EQUAL_UINT8(near, body.o);
}

// Runs an Adaptive Gateway whose Clients send samples at fixed times. Counts the Beacons with the rescue slot in each frame.
struct RuleRun {
    LinkPair pair;
    uint32_t period[16]{};
    uint64_t next[16]{};
    uint16_t clients;
    uint32_t frame = 0, beacons = 0, often = 0;
    std::function<void(const v10::Beacon&)> onBeacon;

    RuleRun(uint16_t count, float snrDb)
        : pair(count, [](void*, const PayloadDelivery&) { return SinkResult::ACCEPTED; }, nullptr, 0, nullptr, ScheduleMode::ADAPTIVE), clients(count) {
        pair.tickUs = 4000;
        pair.snrDb = snrDb;
        for (uint16_t i = 0; i < count; ++i) period[i] = 60000000, next[i] = 20000000ull + 500000ull * i;
    }
    void run(uint64_t seconds) {
        beacons = often = 0;
        for (const auto end = pair.now + seconds * 1000000; pair.now < end;) {
            for (uint16_t i = 0; i < clients; ++i) {
                if (pair.now < next[i]) continue;
                uint8_t bytes[4]{};
                put32(bytes, uint32_t(next[i] / 1000000));
                next[i] += period[i];
                if (pair.client(i).queue) pair.client(i).queue->submit(bytes, sizeof(bytes));
                else pair.client(i).port->submit(bytes, sizeof(bytes));
                pair.client(i).port->setNextSampleAt(next[i]);
            }
            pair.runFrames(1);
            const auto& packet = pair.gateway().radio.lastTx;
            v10::Beacon body;
            if (packet.length <= kHeaderSize || get32(packet.bytes + 16) == frame || !v10::decode(packet.bytes + kHeaderSize, packet.bytes[26], body)) continue;
            frame = get32(packet.bytes + 16);
            ++beacons;
            often += body.rescue.often;
            if (onBeacon) onBeacon(body);
        }
    }
};

// One of nine Clients is switched off. The running Gateway opens the rescue slot in each frame. After 4 h that Client has no
// time reference any more, and the Gateway stops counting it (ERR-277).
void a_dead_client_counts_for_4_hours_in_the_rescue_rule() {
    RuleRun net(9, 5);
    net.run(1200);
    net.pair.power(9, false);
    net.run(1800);
    net.run(1800);
    TEST_ASSERT_GREATER_THAN_UINT(20, net.beacons);
    TEST_ASSERT_EQUAL_UINT(net.beacons, net.often);
    net.run(14400 - 3600 + 300);
    net.run(900);
    TEST_ASSERT_GREATER_THAN_UINT(20, net.beacons);
    TEST_ASSERT_EQUAL_UINT(0, net.often);
}

// One of nine Clients hears no Beacon and sends in the rescue slot. The Gateway takes its records, but they are no answer to a slot
// (ERR-280): the Client stays silent for the rule, and the table treats it as a Client that sends nothing.
void rescue_data_is_no_answer_to_a_table_slot() {
    unsigned slots[2]{}, rescued = 0;
    bool often = true;
    for (const bool sends : {false, true}) {
        RuleRun net(9, 5);
        PayloadQueue queue;  // As in the firmware, or the record without an answer would block the next one.
        QueueSettings newest;
        newest.policy = QueuePolicy::LATEST_VALUE;
        TEST_ASSERT_TRUE(queue.begin(newest, 32, 4));
        net.pair.client(8).queue = &queue;
        net.run(1200);
        const auto deaf = net.pair.size() - 1;
        const auto position = uint8_t(registryPosition(net.pair.node(deaf).id, net.pair.gateway().id));
        net.pair.drop = [&](MessageType type, size_t from, size_t to, uint64_t) {
            if (from == deaf) rescued += net.pair.node(deaf).radio.sf == v10::kRescueSf;
            return (type == MessageType::BEACON && to == deaf) || (from == deaf && !sends);
        };
        net.run(1800);
        net.onBeacon = [&](const v10::Beacon& body) {
            for (uint8_t f = 0; f < body.frames; ++f) {
                const auto frame = v10::frameSlots(body, f);
                for (unsigned i = 0; i < frame.count; ++i) slots[sends] += frame.slots[i].position == position;
            }
        };
        net.run(3600);
        TEST_ASSERT_GREATER_THAN_UINT(20, net.beacons);
        often = often && net.often == net.beacons;
    }
    TEST_ASSERT_GREATER_THAN_UINT(40, rescued);
    TEST_ASSERT_EQUAL_UINT(slots[false], slots[true]);
    TEST_ASSERT_TRUE(often);
}

// An image with a fixed SF measures no SNR. Its Beacons carry the rule too (ERR-279).
void the_rescue_rule_needs_no_snr() {
    RuleRun net(9, NAN);
    net.run(1200);
    TEST_ASSERT_EQUAL_UINT(0, net.often);
    net.pair.power(9, false);
    net.run(1800);
    net.run(900);
    TEST_ASSERT_GREATER_THAN_UINT(20, net.beacons);
    TEST_ASSERT_EQUAL_UINT(net.beacons, net.often);
}

// Seven of ten Clients report once in an hour, and all of them hear the Beacons. Nobody needs the rescue slot in each frame
// (ERR-278).
void clients_that_report_each_hour_are_not_silent_in_the_rescue_rule() {
    RuleRun net(10, 5);
    for (unsigned i = 3; i < 10; ++i) net.period[i] = 3600000000u, net.next[i] = 20000000ull + 40000000ull * i;
    for (const unsigned seconds : {3600, 1200}) {
        net.run(seconds);
        TEST_ASSERT_GREATER_THAN_UINT(40, net.beacons);
        TEST_ASSERT_EQUAL_UINT(0, net.often);
    }
}

// A silent Client knows the rule of the last Beacon on air. The Gateway keeps to it while a later Beacon with another rule was
// prepared but refused, for example by the airtime account (ERR-275).
void an_unsent_beacon_does_not_change_the_rescue_frames() {
    LinkPair pair(1, [](void*, const PayloadDelivery&) { return SinkResult::ACCEPTED; }, nullptr, 1, nullptr, ScheduleMode::ADAPTIVE);
    pair.snrDb = 5;
    auto& gateway = *pair.gateway().link;
    const auto often = [&] {
        v10::Beacon body;
        const auto& packet = pair.gateway().radio.lastTx;
        TEST_ASSERT_TRUE(v10::decode(packet.bytes + kHeaderSize, packet.bytes[26], body));
        return body.rescue.often;
    };
    PayloadQueue queue;
    QueueSettings newest;
    newest.policy = QueuePolicy::LATEST_VALUE;
    TEST_ASSERT_TRUE(queue.begin(newest, 32, 7));
    pair.client().queue = &queue;
    const uint8_t sample[7]{1};
    for (unsigned i = 0; i < 10; ++i) {
        queue.submit(sample, sizeof(sample));
        pair.runFrames(4);
    }
    TEST_ASSERT_TRUE(MulticlientLinkTestAccess::peer(gateway, 0).heard);
    TEST_ASSERT_FALSE(often());
    TEST_ASSERT_FALSE(MulticlientLinkTestAccess::listensOftenAfterUnsent(gateway, {true, 0}, pair.now));
    pair.power(1, false);
    for (unsigned i = 0; i < 400 && !often(); ++i) pair.runFrames(1);
    TEST_ASSERT_TRUE(often());
    TEST_ASSERT_TRUE(MulticlientLinkTestAccess::listensOftenAfterUnsent(gateway, {false, 0}, pair.now));
}

// The Gateway restarts while a Client that hears no Beacon uses the rescue slot of the old session. The Gateway hears one of
// these packets before its first Beacon and lays its grid so that no later one meets a Beacon (ERR-276, ADR-124).
void a_restarted_gateway_keeps_its_beacons_off_the_old_rescue_slots() {
    for (unsigned phase = 0; phase < 10; ++phase) {
        LinkPair pair(1, [](void*, const PayloadDelivery&) { return SinkResult::ACCEPTED; }, nullptr, 1, nullptr, ScheduleMode::ADAPTIVE);
        pair.tickUs = 4000;
        pair.allowOverlaps = true;
        PayloadQueue queue;
        QueueSettings newest;
        newest.policy = QueuePolicy::LATEST_VALUE;
        TEST_ASSERT_TRUE(queue.begin(newest, 32, 7));
        pair.client().queue = &queue;
        const uint8_t sample[7]{1};
        uint64_t next = 0;
        const auto drive = [&](uint64_t end) {
            for (; pair.now < end; pair.tick()) {
                if (pair.now < next) continue;
                queue.submit(sample, sizeof(sample));
                next += 7000000;
            }
        };
        drive(120000000);
        pair.drop = [](MessageType type, size_t, size_t, uint64_t) { return type == MessageType::BEACON; };
        const auto rescued = [&] {
            const auto& packet = pair.history.back();
            return packet.bytes[3] == uint8_t(MessageType::DATA) && packet.bytes[20] == v10::kRescueSlot;
        };
        while (!rescued()) drive(pair.now + 1);
        const auto packet = pair.history.back();
        const auto end = pair.historyStarts.back() + airAtSf(packet.length, v10::kRescueSf);
        drive(end + 1000000 + phase * 750000);
        pair.restart(0);
        const auto restarted = pair.now;
        const auto from = pair.history.size();
        // Offer the first old packet to the Gateway after 5 s, whatever the random choice of the Client.
        drive(end + (restarted + 5000000 - end + v10::kFrameUs) / v10::kFrameUs * v10::kFrameUs);
        pair.inject(0, packet);
        drive(restarted + 1800000000);
        unsigned beacons = 0, rescues = 0;
        std::vector<std::pair<uint64_t, uint64_t>> air[2];
        for (auto i = from; i < pair.history.size(); ++i) {
            const auto& sent = pair.history[i];
            const bool beacon = sent.bytes[3] == uint8_t(MessageType::BEACON);
            if (!beacon && sent.bytes[20] != v10::kRescueSlot) continue;
            ++(beacon ? beacons : rescues);
            air[beacon].push_back({pair.historyStarts[i], pair.historyStarts[i] + airAtSf(sent.length, beacon ? kControlSf : v10::kRescueSf)});
        }
        TEST_ASSERT_GREATER_THAN_UINT(5, beacons);
        TEST_ASSERT_GREATER_THAN_UINT(5, rescues);
        TEST_ASSERT_TRUE(air[1][0].first >= restarted + v10::rescueHoldUs(kDefaultPayloadCeiling) && air[1][0].first < restarted + v10::rescueHoldUs(kDefaultPayloadCeiling) + v10::kFrameUs + 100000);
        for (const auto& a : air[0]) for (const auto& b : air[1]) TEST_ASSERT_FALSE(a.first < b.second && b.first < a.second);
    }
}

// Blind Clients that send together damage each packet, and many of them may never send alone. The end of such a packet also shows
// their grid. It is the end of the packet, or of its header if that was damaged. Any later packet must miss the Beacons, also the
// longest one. Damaged packets move the first Beacon by less than one frame, however many they are (ERR-276).
void a_damaged_old_packet_shows_the_old_grid() {
    constexpr uint32_t kHeaderUs = (phy::preambleSymbols + 13) * 8192;  // SF10, 125 kHz: 4.25 symbols of sync and 8 of the header.
    for (const uint8_t ceiling : {uint8_t(32), uint8_t(64)}) for (const bool header : {false, true}) for (unsigned phase = 0; phase < 10; ++phase) {
        LinkPair pair(1, nullptr, nullptr, 1, nullptr, ScheduleMode::ADAPTIVE);
        pair.power(1, false);
        pair.tick();
        pair.restart(0);  // The very first session has a shorter wait.
        auto& gateway = pair.gateway();
        DeviceConfig config;
        config.role = DeviceRole::GATEWAY;
        config.nodeId = 1;
        config.site = attenuatedSite();
        gateway.link.reset(new MulticlientLink(config, gateway.radio, gateway.log, *gateway.port, 1, ceiling, *gateway.security, true, ScheduleMode::ADAPTIVE));
        gateway.radio = FakeRadioTransport{};
        const auto longest = bf::dataAir(ceiling, v10::kRescueSf), shortest = bf::dataAir(kRecordHeaderBytes + 1, v10::kRescueSf);
        // Old packets start at this time of each frame. The damaged one is short, the others can be longer.
        const uint64_t old = 1000000 + phase * 750000;
        for (unsigned i = 0; i < 40; ++i) {
            pair.runUntil(old + i * 1000ull + (header ? kHeaderUs : shortest));
            if (!gateway.radio.receiving() || gateway.radio.sf != v10::kRescueSf) break;
            gateway.radio.mode = FakeRadioTransport::Mode::IDLE;
            gateway.pending = {};
            gateway.pending.type = RadioEventType::CRC_ERROR;
            gateway.pending.hasCompletionTime = true;
            gateway.pending.completionUs = pair.now;
            gateway.hasPending = true;
        }
        pair.runUntil(90000000);
        TEST_ASSERT_FALSE(pair.history.empty());
        const auto first = pair.historyStarts[0];
        TEST_ASSERT_TRUE(first >= v10::rescueHoldUs(ceiling) && first < v10::rescueHoldUs(ceiling) + v10::kFrameUs + 100000);
        const auto start = (old + 100 * uint64_t(v10::kFrameUs) - first) % v10::kFrameUs;
        TEST_ASSERT_GREATER_THAN_UINT32(v10::reservedStartUs(v10::kRescueSlot, ceiling) + 200000, start);
        TEST_ASSERT_LESS_THAN_UINT32(v10::kFrameUs - 200000, start + longest);
    }
}

// With few blind Clients the rescue slot comes only in every 3rd frame. Wherever the Gateway restarts in these 22.5 s, it hears
// one whole packet before its first Beacon (ERR-276).
void a_restarted_gateway_listens_for_a_whole_rescue_period() {
    LinkPair source(1, nullptr, nullptr, 1, nullptr, ScheduleMode::ADAPTIVE);
    source.runFrames(8);
    const auto session = MulticlientLinkTestAccess::session(*source.gateway().link);
    constexpr uint64_t kPeriod = v10::kRescueEvery * uint64_t(v10::kFrameUs);
    for (uint64_t phase = 0; phase < kPeriod; phase += 500000) {
        LinkPair pair(1, nullptr, nullptr, 1, nullptr, ScheduleMode::ADAPTIVE);
        pair.tick();
        pair.restart(0);  // A later session than that of the Client.
        CapturedPacket packet;
        const uint8_t sample[7]{1};
        TEST_ASSERT_TRUE(source.client().security->sealSpanData({{session, uint32_t(900 + phase / 500000)}, source.client().security->clientBoot(), 2,
            v10::kRescueSlot, v10::kRescueSf, sizeof(sample), ds::kNoHint, false, false}, sample, packet.bytes, packet.length));
        const auto air = airAtSf(packet.length, v10::kRescueSf);
        // It is heard if the Gateway listens at SF10 from its start to its end.
        const uint64_t start = phase + 50000;
        pair.runUntil(start);
        const auto listens = [&] { return pair.gateway().radio.receiving() && pair.gateway().radio.sf == v10::kRescueSf; };
        while (pair.now < start + air) {
            TEST_ASSERT_TRUE(listens());
            pair.tick();
        }
        TEST_ASSERT_TRUE(pair.inject(0, packet));
        pair.runUntil(start + 60000000);
        TEST_ASSERT_FALSE(pair.history.empty());
        const auto at = (start + 100 * uint64_t(v10::kFrameUs) - pair.historyStarts[0]) % v10::kFrameUs;
        TEST_ASSERT_GREATER_THAN_UINT32(v10::reservedStartUs(v10::kRescueSlot, kDefaultPayloadCeiling) + v10::rescueGuardUs(kDefaultPayloadCeiling) - 100000, at);
        TEST_ASSERT_LESS_THAN_UINT32(v10::kOpenEndUs, at + air);
    }
}

// The loop stops for 9 s at the end of the wait, and the radio receives an old packet meanwhile. It can end almost one frame after
// the time of the first Beacon. The Gateway still finds the right grid (ERR-276).
void a_stalled_gateway_still_finds_the_old_grid() {
    LinkPair source(1, nullptr, nullptr, 1, nullptr, ScheduleMode::ADAPTIVE);
    source.runFrames(8);
    const auto session = MulticlientLinkTestAccess::session(*source.gateway().link);
    for (const bool damaged : {false, true}) for (unsigned phase = 0; phase < 16; ++phase) {
        LinkPair pair(1, nullptr, nullptr, 1, nullptr, ScheduleMode::ADAPTIVE);
        pair.power(1, false);
        pair.tick();
        pair.restart(0);
        CapturedPacket packet;
        const uint8_t sample[7]{1};
        TEST_ASSERT_TRUE(source.client().security->sealSpanData({{session, 1000u + 100u * damaged + phase}, source.client().security->clientBoot(), 2,
            v10::kRescueSlot, v10::kRescueSf, sizeof(sample), ds::kNoHint, false, false}, sample, packet.bytes, packet.length));
        const uint64_t stops = v10::rescueHoldUs(kDefaultPayloadCeiling) - bf::kTailUs - bf::kPrepareUs - 100000;
        const auto end = stops + 1000000 + phase * 500000;
        auto& gateway = pair.gateway();
        pair.runUntil(stops);
        gateway.pausedUntil = stops + 9000000;
        pair.runUntil(end);
        TEST_ASSERT_TRUE(gateway.radio.sf == v10::kRescueSf && pair.inject(0, packet));
        if (damaged) gateway.pending.type = RadioEventType::CRC_ERROR;
        pair.runUntil(end + 60000000);
        TEST_ASSERT_FALSE(pair.history.empty());
        const auto start = (end - airAtSf(packet.length, v10::kRescueSf) + 100 * uint64_t(v10::kFrameUs) - pair.historyStarts[0]) % v10::kFrameUs;
        TEST_ASSERT_GREATER_THAN_UINT32(v10::reservedStartUs(v10::kRescueSlot, kDefaultPayloadCeiling) + 200000, start);
        TEST_ASSERT_LESS_THAN_UINT32(v10::kOpenEndUs, start + airAtSf(packet.length, v10::kRescueSf));
    }
}

// No Client sends in the span of the first Beacon of a session, so the Gateway goes on listening for the old grid in it. A packet that
// it hears there moves the second Beacon. A Client that heard the first one follows it and delivers one Beacon later (ERR-276).
void the_span_of_the_first_beacon_still_finds_the_old_grid() {
    LinkPair source(1, nullptr, nullptr, 1, nullptr, ScheduleMode::ADAPTIVE);
    source.runFrames(8);
    const auto session = MulticlientLinkTestAccess::session(*source.gateway().link);
    const auto air = airAtSf(bf::kDataOverhead + 7, v10::kRescueSf);
    const auto room = v10::reservedStartUs(v10::kRescueSlot, kDefaultPayloadCeiling), guard = v10::rescueGuardUs(kDefaultPayloadCeiling);
    unsigned clear = 0;
    for (unsigned phase = 0; phase <= 25; ++phase) {  // 24: no old packet comes. 25: one a little nearer to the next Beacon than half the guard.
        unsigned delivered = 0;
        LinkPair pair(1, [](void* context, const PayloadDelivery&) { ++*static_cast<unsigned*>(context); return SinkResult::ACCEPTED; },
                      &delivered, 1, nullptr, ScheduleMode::ADAPTIVE);
        PayloadQueue queue;
        QueueSettings newest;
        newest.policy = QueuePolicy::LATEST_VALUE;
        TEST_ASSERT_TRUE(queue.begin(newest, 32, 7));
        pair.client().queue = &queue;
        const uint8_t sample[7]{1};
        uint64_t next = 0;
        const auto drive = [&](uint64_t end) {
            for (; pair.now < end; pair.tick()) if (pair.now >= next) {
                queue.submit(sample, sizeof(sample));
                next += 7000000;
            }
        };
        std::vector<uint64_t> beacons;
        const auto nextBeacon = [&] {
            for (auto i = pair.history.size();;) {
                drive(pair.now + 1);
                for (; i < pair.history.size(); ++i) if (pair.history[i].bytes[3] == uint8_t(MessageType::BEACON)) {
                    beacons.push_back(pair.historyStarts[i]);
                    return;
                }
            }
        };
        drive(100000000);
        TEST_ASSERT_GREATER_THAN_UINT(0, delivered);
        pair.restart(0);
        nextBeacon();
        const auto& radio = pair.gateway().radio;
        CapturedPacket packet;
        TEST_ASSERT_TRUE(source.client().security->sealSpanData({{session, 900 + phase}, source.client().security->clientBoot(), 2,
            v10::kRescueSlot, v10::kRescueSf, sizeof(sample), ds::kNoHint, false, false}, sample, packet.bytes, packet.length));
        const auto old = beacons[0] + (phase == 25 ? room + guard * 7 / 12 : 700000 + phase * 550000);
        delivered = 0;
        if (phase != 24) {
            drive(old);
            for (; pair.now < old + air; drive(pair.now + 1)) TEST_ASSERT_TRUE(radio.receiving() && radio.sf == v10::kRescueSf);
            TEST_ASSERT_TRUE(pair.inject(0, packet));
        }
        while (beacons.size() < 4) nextBeacon();
        TEST_ASSERT_EQUAL_UINT(0, pair.gateway().link->telemetry().authDrops);
        // A packet that already lies clear of the next Beacon moves nothing.
        const auto place = (old - beacons[0]) % v10::kFrameUs;
        const bool isClear = phase == 25 || (phase < 24 && place > room + guard / 2 + 50000 && place < room + guard + bf::kTailUs - 50000);
        clear += isClear;
        if (phase == 24 || isClear) TEST_ASSERT_UINT64_WITHIN(100000, beacons[0] + v10::kMinFrames * uint64_t(v10::kFrameUs), beacons[1]);
        if (phase != 24) {
            const auto start = (old + 100 * uint64_t(v10::kFrameUs) - beacons[1]) % v10::kFrameUs;
            TEST_ASSERT_GREATER_THAN_UINT32(room + guard / 2 - 100000, start);
            TEST_ASSERT_LESS_THAN_UINT32(v10::kFrameUs - 200000, start + air);
            TEST_ASSERT_TRUE(beacons[1] < beacons[0] + (v10::kMinFrames + 1) * uint64_t(v10::kFrameUs) + 100000);
        }
        const bool moved = (beacons[1] - beacons[0] + 100000) % v10::kFrameUs > 200000;
        TEST_ASSERT_TRUE(delivered >= (moved ? 1u : 2u));
    }
    TEST_ASSERT_GREATER_OR_EQUAL_UINT(2, clear);
}

// The table of the first Beacon counts as a turn although nobody can answer it. The second table goes on with the next Clients.
void the_silent_first_span_keeps_the_order_of_the_turns() {
    LinkPair pair(1, nullptr, nullptr, 64, nullptr, ScheduleMode::ADAPTIVE);
    pair.power(1, false);
    pair.tick();
    pair.restart(0);
    while (pair.history.size() < 2) pair.tick();
    uint64_t listed[2]{};
    for (unsigned b = 0; b < 2; ++b) {
        v10::Beacon body;
        TEST_ASSERT_TRUE(v10::decode(pair.history[b].bytes + kHeaderSize, pair.history[b].bytes[26], body));
        for (unsigned i = 0; i < body.n; ++i) listed[b] |= uint64_t{1} << body.entries[i].position;
        TEST_ASSERT_GREATER_THAN_UINT(4, body.n);
    }
    TEST_ASSERT_EQUAL_UINT64(0, listed[0] & listed[1]);
}

// Two Clients announce a sample that is far away. The one whose DATA says that older records wait gets a slot in each frame,
// wherever it stands in the registry. The other one gets only the entry of a Client that waited more than 16 Beacons.
void only_the_client_with_older_records_gets_the_free_slots() {
    for (const unsigned waiting : {0u, 1u}) {
        LinkPair pair(2, [](void*, const PayloadDelivery&) { return SinkResult::ACCEPTED; }, nullptr, 0, nullptr, ScheduleMode::ADAPTIVE);
        pair.tickUs = 4000;
        pair.snrDb = 5;
        PayloadQueue queues[2];
        const uint8_t sample[7]{1};
        for (unsigned i = 0; i < 2; ++i) {
            QueueSettings line;
            line.capacity = i == waiting ? kPayloadQueueDepth : 1;
            TEST_ASSERT_TRUE(queues[i].begin(line, 32, 7 + i));
            pair.client(i).queue = &queues[i];
            pair.client(i).port->setNextSampleAt(1700000000);
            queues[i].submit(sample, sizeof(sample));
        }
        const auto drive = [&](uint64_t end) {
            for (; pair.now < end; pair.tick()) while (queues[waiting].depth() < kPayloadQueueDepth) queues[waiting].submit(sample, sizeof(sample));
        };
        drive(300000000);
        TEST_ASSERT_EQUAL_UINT(0, queues[!waiting].depth());
        const auto from = pair.history.size();
        drive(900000000);
        unsigned slots[2]{}, frames = 0, beacons = 0;
        for (auto i = from; i < pair.history.size(); ++i) {
            const auto& packet = pair.history[i];
            if (packet.bytes[3] != uint8_t(MessageType::BEACON)) continue;
            v10::Beacon body;
            TEST_ASSERT_TRUE(v10::decode(packet.bytes + kHeaderSize, packet.bytes[26], body));
            ++beacons;
            frames += body.frames;
            for (uint8_t f = 0; f < body.frames; ++f) {
                const auto frame = v10::frameSlots(body, f);
                for (unsigned k = 0; k < frame.count; ++k) ++slots[frame.slots[k].position];
            }
        }
        std::printf("OLDER,waiting=%u,frames=%u,slots=%u/%u\n", waiting, frames, slots[0], slots[1]);
        TEST_ASSERT_GREATER_THAN_UINT(20, frames);
        TEST_ASSERT_EQUAL_UINT(frames, slots[waiting]);
        TEST_ASSERT_LESS_OR_EQUAL_UINT(beacons / 16, slots[!waiting]);
    }
}

// Least distance in frames of two table slots in the Beacons of the history from this packet on.
uint32_t leastTableGap(const LinkPair& pair, size_t from, uint8_t sf) {
    uint32_t last = 0, least = UINT32_MAX;
    for (auto i = from; i < pair.history.size(); ++i) {
        const auto& packet = pair.history[i];
        if (packet.bytes[3] != uint8_t(MessageType::BEACON)) continue;
        v10::Beacon body;
        TEST_ASSERT_TRUE(v10::decode(packet.bytes + kHeaderSize, packet.bytes[26], body));
        for (uint8_t f = 0; f < body.frames; ++f) {
            const auto slots = v10::frameSlots(body, f);
            if (!slots.count) continue;
            TEST_ASSERT_EQUAL_UINT8(sf, slots.slots[0].sf);
            const auto frame = get32(packet.bytes + 16) + f;
            if (last) least = std::min(least, frame - last);
            last = frame;
        }
    }
    return least;
}
// Frames between two DATA of a Client with 32 B at the limit of ID_920_923, computed from the limit and the longest DATA.
uint32_t limitedRest(uint8_t sf) {
    const auto rule = regulatory::accessRules(*regulatory::find(regulatory::ProfileId::ID_920_923), false).duty;
    const auto burst = bf::dataAir(32, 10) + kTxTimeoutUs;
    return uint32_t(1 + (uint64_t(bf::dataAir(32, sf)) * AirtimeAccountant::refillWindow(rule, burst) - 1) / ((rule.limitUs - burst) * v10::kFrameUs));
}
// A due sample whose DATA was lost also used the limit of the Client. Its next table slot comes one rest later.
void a_lost_data_counts_for_the_limit_of_the_client() {
    LinkPair pair(1, [](void*, const PayloadDelivery&) { return SinkResult::ACCEPTED; }, nullptr, 0, nullptr, ScheduleMode::ADAPTIVE, limitedSite());
    pair.tickUs = 4000;
    pair.snrDb = -13;
    PayloadQueue queue;
    QueueSettings newest;
    newest.policy = QueuePolicy::LATEST_VALUE;
    TEST_ASSERT_TRUE(queue.begin(newest, 32, 7));
    pair.client().queue = &queue;
    const uint8_t sample[7]{1};
    uint64_t next = 20000000;
    const auto drive = [&](uint64_t end) {
        for (; pair.now < end; pair.tick()) if (pair.now >= next) {
            queue.submit(sample, sizeof(sample));
            next += 240000000;
            pair.client().port->setNextSampleAt(next);
        }
    };
    drive(2000000000);
    unsigned count = 0;
    pair.drop = [&](MessageType type, size_t, size_t, uint64_t) { return type == MessageType::DATA && ++count % 2; };
    const auto from = pair.history.size();
    drive(8000000000);
    const auto least = leastTableGap(pair, from, 10);
    std::printf("OLDER_LIMIT,case=lost,least_gap=%u,rest=%u,data=%u\n", least, limitedRest(10), count);
    TEST_ASSERT_GREATER_THAN_UINT(20, count);
    TEST_ASSERT_EQUAL_UINT(limitedRest(10), least);  // Not earlier, and also not later than the limit asks.
}
// The table slots for older records leave a Client with a 1 % limit at least 100 times the airtime of its longest DATA from one to the
// next. So the Gateway plans none that the Client could not use.
void slots_for_older_records_respect_the_limit_of_the_client() {
    for (const uint8_t sf : {uint8_t(7), uint8_t(10)}) {
        LinkPair pair(1, [](void*, const PayloadDelivery&) { return SinkResult::ACCEPTED; }, nullptr, 0, nullptr, ScheduleMode::ADAPTIVE, limitedSite());
        pair.tickUs = 4000;
        pair.snrDb = sf == 7 ? 10 : -13;
        PayloadQueue queue;
        QueueSettings line;
        line.capacity = kPayloadQueueDepth;
        TEST_ASSERT_TRUE(queue.begin(line, 32, 7));
        pair.client().queue = &queue;
        pair.client().port->setNextSampleAt(2500000000);
        const uint8_t sample[7]{1};
        const auto drive = [&](uint64_t end) {
            for (; pair.now < end; pair.tick()) while (queue.depth() < kPayloadQueueDepth) queue.submit(sample, sizeof(sample));
        };
        drive(1000000000);
        const auto from = pair.history.size();
        drive(2400000000);
        const auto least = leastTableGap(pair, from, sf);
        const auto rest = limitedRest(sf);
        std::printf("OLDER_LIMIT,sf=%u,least_gap=%u,rest=%u\n", sf, least, rest);
        TEST_ASSERT_TRUE(least != UINT32_MAX && least * uint64_t(v10::kFrameUs) >= 100 * uint64_t(bf::dataAir(32, sf)));
        TEST_ASSERT_GREATER_OR_EQUAL_UINT(rest, least);
    }
}

// An airtime deferral leaves another gap in which the Adaptive Gateway can listen
// for the old grid. Rotation Mode does not listen for old rescue packets.
void a_deferred_first_beacon_leaves_time_to_listen_for_the_old_grid() {
    for (const auto mode : {ScheduleMode::ADAPTIVE, ScheduleMode::ROTATION}) {
        LinkPair pair(1, nullptr, nullptr, 1, nullptr, mode, limitedSite());
        pair.power(1, false);
        auto& radio = pair.gateway().radio;
        radio.admitFrames = false;
        const auto timeout = uint64_t{900000000};
        while (!pair.gateway().link->telemetry().airtimeDeferrals && pair.now < timeout) pair.tick();
        TEST_ASSERT_GREATER_THAN_UINT(0, pair.gateway().link->telemetry().airtimeDeferrals);
        TEST_ASSERT_TRUE(pair.history.empty());
        const auto before = radio.frameReservations;
        while (radio.frameReservations == before && pair.now < timeout) pair.tick();
        TEST_ASSERT_GREATER_THAN_UINT(before, radio.frameReservations);
        pair.runUntil(pair.now + 1000000);
        TEST_ASSERT_EQUAL(mode == ScheduleMode::ADAPTIVE, radio.receiving() && radio.sf == v10::kRescueSf);

        radio.admitFrames = true;
        while (pair.history.empty() && pair.now < timeout) pair.tick();
        TEST_ASSERT_FALSE(pair.history.empty());
        TEST_ASSERT_EQUAL_UINT8(kControlSf, radio.sf);
        TEST_ASSERT_EQUAL_UINT8(uint8_t(MessageType::BEACON), pair.history.front().bytes[3]);
    }
}

// The rule of ADR-122 at its borders: on from 10 % silent, off below 5 %, and the largest chance of 1/2 to 1/16 that lets at most
// two silent Clients send on average.
void the_rescue_rule_changes_at_its_documented_borders() {
    TEST_ASSERT_TRUE(v10::RescueRule::next({false, 0}, 20, 2).often);
    TEST_ASSERT_FALSE(v10::RescueRule::next({false, 0}, 21, 2).often);
    TEST_ASSERT_TRUE(v10::RescueRule::next({true, 0}, 20, 1).often);
    TEST_ASSERT_FALSE(v10::RescueRule::next({true, 0}, 21, 1).often);
    TEST_ASSERT_FALSE(v10::RescueRule::next({true, 0}, 20, 0).often);
    const std::pair<unsigned, unsigned> chances[] = {{4, 2}, {5, 4}, {8, 4}, {9, 8}, {16, 8}, {17, 16}, {33, 16}};
    for (const auto& c : chances) TEST_ASSERT_EQUAL_UINT8(c.second, v10::RescueRule::next({}, 64, c.first).choices());
}

// A Client counts in the rule until 4 h after its last answer, which are 1,920 frames (ADR-123).
void the_rescue_rule_counts_a_client_for_1920_frames() {
    ds::Client clients[1];
    clients[0].flags = ds::Client::kAnswer | ds::Client::kKnownDue;
    clients[0].unanswered = 2;
    clients[0].missed = 2;
    clients[0].lastAnswer = 100;
    uint32_t rescued[1]{};
    TEST_ASSERT_TRUE(ss::rescueRule({}, clients, rescued, 1, 100 + 1920).often);
    TEST_ASSERT_FALSE(ss::rescueRule({}, clients, rescued, 1, 100 + 1921).often);
    // DATA in a rescue slot is no answer, but its Client can still use the slot (ERR-280).
    rescued[0] = 200;
    TEST_ASSERT_TRUE(ss::rescueRule({}, clients, rescued, 1, 200 + 1920).often);
    TEST_ASSERT_FALSE(ss::rescueRule({}, clients, rescued, 1, 200 + 1921).often);
}

// The times of "Measured clock" in SCHEDULED_LINK.md: 3,257 s with 900 s between the Beacons, 4 h from 6,207 s on.
void a_measured_clock_gives_the_documented_times() {
    TEST_ASSERT_EQUAL_UINT64(2400000000, v10::rescueUntilUs(899999999));
    TEST_ASSERT_EQUAL_UINT64(3257000000, v10::rescueUntilUs(900000000));
    TEST_ASSERT_TRUE(v10::rescueUntilUs(6206000000) < 14400000000);
    TEST_ASSERT_EQUAL_UINT64(14400000000, v10::rescueUntilUs(6207000000));
}

// The measured clock belongs to one session and to its last hours: one Beacon of a new session ends it, and in a long session the
// older reference gives way to a newer one.
void the_measured_clock_stays_inside_one_session_and_4_hours() {
    LinkPair pair(1, nullptr, nullptr, 32, nullptr, ScheduleMode::ADAPTIVE);
    auto& client = pair.client();
    const auto at = [&](uint64_t now, const RadioEvent& event) { host_clock::set(now); client.link->update(now, event); };
    at(0, {});
    const auto beacon = [&](uint32_t session, uint32_t frame, uint64_t grid) {
        v10::Beacon body;
        body.ceiling = 32;
        body.frames = 32;
        CapturedPacket packet;
        TEST_ASSERT_TRUE(pair.gateway().security->sealSpan({session, frame}, body, packet.bytes, packet.length));
        auto event = client.radio.deliver(packet);
        event.hasCompletionTime = true;
        event.completionUs = grid + v10::beaconAir(body);
        at(event.completionUs, event);
    };
    const auto first = pair.gateway().security->newBoot(0);
    uint32_t frame = 1;
    for (; frame <= 1 + 32 * 90; frame += 32) beacon(first, frame, 20000000 + uint64_t(frame) * v10::kFrameUs);
    const auto span = MulticlientLinkTestAccess::driftFrames(*client.link) * uint64_t(v10::kFrameUs);
    TEST_ASSERT_TRUE(span >= v10::kDriftBaseUs && span <= 2 * v10::kDriftBaseUs);
    const auto second = pair.gateway().security->newBoot(first);
    beacon(second, 1, 20000000 + uint64_t(frame + 40) * v10::kFrameUs);
    TEST_ASSERT_EQUAL_UINT32(0, MulticlientLinkTestAccess::driftFrames(*client.link));
}

// Before its first Beacon a Gateway moves its grid only for a rescue packet of an older session: the rescue slot at SF10. A table
// DATA at SF10, or one at SF9, says nothing about the rescue grid (ADR-124).
void only_an_old_rescue_packet_can_move_the_new_grid() {
    LinkPair pair(1, nullptr, nullptr, 32, nullptr, ScheduleMode::ADAPTIVE);
    auto& gateway = *pair.gateway().security;
    auto& client = *pair.client().security;
    const auto old = gateway.newBoot(0);
    v10::Beacon body;
    body.ceiling = 32;
    CapturedPacket packet;
    uint8_t epoch[secure::epochBytes];
    TEST_ASSERT_TRUE(gateway.sealSpan({old, 1}, body, packet.bytes, packet.length));
    TEST_ASSERT_TRUE(client.verifySpan(packet.bytes, packet.length, epoch));
    client.acceptEpoch(epoch);
    const auto boot = client.newBoot(0);
    const uint8_t sample[2]{1, 2};
    const auto seal = [&](uint32_t session, uint8_t slot, uint8_t sf, uint32_t at) {
        const DataIdentity data{{session, at}, boot, 2, slot, sf, sizeof(sample), 0, false, false};
        TEST_ASSERT_TRUE(client.sealSpanData(data, sample, packet.bytes, packet.length));
    };
    const auto current = gateway.newBoot(old);
    DataIdentity seen;
    seal(old, v10::kRescueSlot, v10::kRescueSf, 3);
    TEST_ASSERT_TRUE(gateway.inspectOldRescue(packet.bytes, packet.length, seen));
    seal(old, 0, v10::kRescueSf, 4);
    TEST_ASSERT_FALSE(gateway.inspectOldRescue(packet.bytes, packet.length, seen));
    seal(old, v10::kRescueSlot, kControlSf, 5);
    TEST_ASSERT_FALSE(gateway.inspectOldRescue(packet.bytes, packet.length, seen));
    seal(current, v10::kRescueSlot, v10::kRescueSf, 6);
    TEST_ASSERT_FALSE(gateway.inspectOldRescue(packet.bytes, packet.length, seen));
}

// After the wait for the old grid the radio is back at the control SF before the tail of the frame ahead of the first Beacon.
void the_wait_for_the_old_grid_leaves_the_tail_before_the_first_beacon() {
    uint64_t first[2]{};
    for (const bool damaged : {false, true}) {
        LinkPair pair(1, nullptr, nullptr, 1, nullptr, ScheduleMode::ADAPTIVE);
        pair.tickUs = 1000;
        pair.power(1, false);
        pair.runFrames(20);
        pair.restart(0);
        const auto from = pair.history.size();
        auto& gateway = pair.gateway();
        auto& radio = gateway.radio;
        while (!(radio.receiving() && radio.sf == v10::kRescueSf)) pair.tick();
        while (radio.sf == v10::kRescueSf) pair.tick();
        const auto back = pair.now;
        if (damaged) {  // Back at SF9 a damaged packet is none of the old rescue slots, so it moves nothing.
            gateway.pending = {};
            gateway.pending.type = RadioEventType::CRC_ERROR;
            gateway.pending.hasCompletionTime = true;
            gateway.pending.completionUs = pair.now;
            gateway.hasPending = true;
        }
        while (pair.history.size() == from) pair.tick();
        first[damaged] = pair.historyStarts[from];
        TEST_ASSERT_GREATER_OR_EQUAL_UINT64(beacon_frame::kTailUs + beacon_frame::kPrepareUs + kRetuneLeadUs - pair.tickUs, first[damaged] - back);
    }
    TEST_ASSERT_EQUAL_UINT64(first[0], first[1]);
}

void rescue_starts_after_480_seconds() {
    LinkPair pair(1, nullptr, nullptr, 32, nullptr, ScheduleMode::ADAPTIVE);
    auto& client = pair.client();
    host_clock::set(0);
    client.link->update(0, {});
    v10::Beacon beacon;
    beacon.ceiling = 32;
    beacon.rescue.often = true;
    const auto session = pair.gateway().security->newBoot(0);
    CapturedPacket packet;
    TEST_ASSERT_TRUE(pair.gateway().security->sealSpan({session, 1}, beacon, packet.bytes, packet.length));
    auto event = client.radio.deliver(packet);
    event.hasCompletionTime = true;
    event.completionUs = 20000000 + v10::beaconAir(beacon);
    host_clock::set(event.completionUs);
    client.link->update(event.completionUs, event);
    TEST_ASSERT_FALSE(MulticlientLinkTestAccess::plansRescue(*client.link, 64, event.completionUs + 470000000));
    TEST_ASSERT_TRUE(MulticlientLinkTestAccess::plansRescue(*client.link, 65, event.completionUs + 480000000));
}

void a_radio_restart_honors_the_table_window_and_sf_once() {
    using namespace adaptive_lora::multiclient;
    enum class RestartAt { BEFORE, INSIDE, EXPIRED, NEXT_FRAME, AFTER_TX, REFUTED };
    for (const auto where : {RestartAt::BEFORE, RestartAt::INSIDE, RestartAt::EXPIRED, RestartAt::NEXT_FRAME,
                             RestartAt::AFTER_TX, RestartAt::REFUTED}) {
        LinkPair pair(1, nullptr, nullptr, 32, nullptr, ScheduleMode::ADAPTIVE);
        auto& client = pair.client();
        const auto at = [&](uint64_t now, const RadioEvent& event = {}) {
            host_clock::set(now);
            client.link->update(now, event);
        };
        at(0);
        PayloadQueue queue;
        QueueSettings settings;
        TEST_ASSERT_TRUE(queue.begin(settings, 32, 7));
        queue.serviceSpan(*client.port, 0, true);
        const uint8_t sample[7]{1};
        TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(queue.submit(sample, sizeof(sample))));
        TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(queue.submit(sample, sizeof(sample))));

        constexpr uint64_t first = 20000000, second = first + 2 * v10::kFrameUs;
        constexpr uint8_t tableSf = 10;
        const auto session = pair.gateway().security->newBoot(0);
        v10::Beacon beacon;
        beacon.ceiling = 32;
        const auto receive = [&](uint32_t frame, uint64_t start) {
            CapturedPacket packet;
            TEST_ASSERT_TRUE(pair.gateway().security->sealSpan({session, frame}, beacon, packet.bytes, packet.length));
            at(start);
            auto event = client.radio.deliver(packet);
            TEST_ASSERT_EQUAL_INT(int(RadioEventType::RX_DONE), int(event.type));
            event.hasCompletionTime = true;
            event.completionUs = start + v10::beaconAir(beacon);
            at(event.completionUs, event);
        };
        receive(1, first);
        beacon.n = beacon.count[0] = 1;
        beacon.entries[0] = {0, tableSf, 32};
        receive(3, second);
        const auto slot = MulticlientLinkTestAccess::plannedSlot(*client.link);
        TEST_ASSERT_GREATER_THAN_UINT64(second, slot);
        TEST_ASSERT_EQUAL_UINT32(3, MulticlientLinkTestAccess::frame(*client.link));
        at(slot - kRetuneLeadUs);
        if (where == RestartAt::AFTER_TX) {
            at(slot);
            TEST_ASSERT_EQUAL_UINT(1, client.radio.successfulTxStarts);
            TEST_ASSERT_EQUAL_UINT8(tableSf, client.radio.sf);
        }
        if (where == RestartAt::REFUTED) MulticlientLinkTestAccess::refuteAnchor(*client.link);
        client.radio.mode = FakeRadioTransport::Mode::IDLE;
        client.radio.sf = kBaseSf;
        client.link->radioRestarted();
        const auto resume = where == RestartAt::EXPIRED ? slot + kLaunchUs + 1 :
            where == RestartAt::NEXT_FRAME ? second + v10::kFrameUs :
            where == RestartAt::INSIDE || where == RestartAt::AFTER_TX ? slot + 1 : slot - kRetuneLeadUs;
        at(resume);
        if (resume < slot) at(slot);
        const bool starts = where == RestartAt::BEFORE || where == RestartAt::INSIDE || where == RestartAt::AFTER_TX;
        TEST_ASSERT_EQUAL_UINT(starts, client.radio.successfulTxStarts);
        if (starts) {
            TEST_ASSERT_EQUAL_UINT32(3, get32(client.radio.lastTx.bytes + 16));
            TEST_ASSERT_EQUAL_UINT8(tableSf, client.link->telemetry().lastDataSf);
            TEST_ASSERT_LESS_OR_EQUAL_UINT64(slot + kLaunchUs, client.radio.lastTxStartedAt);
        }
        if (where == RestartAt::BEFORE || where == RestartAt::INSIDE) TEST_ASSERT_EQUAL_UINT8(tableSf, client.radio.sf);
    }
}
// A Client that hears few Beacons restarts its radio often. Here it does so in each frame, before the rescue slot. The clock ran on, so
// the plan of the frame stays valid and the packet still goes out. With a chance of 1/2 for each slot 20 frames are enough.
void a_radio_restart_keeps_the_plan_of_the_frame() {
    for (const bool restart : {false, true}) {
        LinkPair pair(1, nullptr, nullptr, 32, nullptr, ScheduleMode::ADAPTIVE);
        auto& client = pair.client();
        const auto at = [&](uint64_t now, const RadioEvent& event = {}) { host_clock::set(now); client.link->update(now, event); };
        at(0);
        PayloadQueue queue;
        QueueSettings newest;
        newest.policy = QueuePolicy::LATEST_VALUE;
        TEST_ASSERT_TRUE(queue.begin(newest, 32, 7));
        v10::Beacon beacon;
        beacon.ceiling = 32;
        beacon.rescue.often = true;
        const auto session = pair.gateway().security->newBoot(0);
        CapturedPacket packet;
        TEST_ASSERT_TRUE(pair.gateway().security->sealSpan({session, 1}, beacon, packet.bytes, packet.length));
        auto event = client.radio.deliver(packet);
        event.hasCompletionTime = true;
        event.completionUs = 20000000 + v10::beaconAir(beacon);
        at(event.completionUs, event);
        const uint8_t sample[7]{1};
        queue.submit(sample, sizeof(sample));
        bool sent = false;
        for (uint32_t gap = 64; gap < 84 && !sent; ++gap) {  // Frame 65 is the first one with a rescue slot for this Client.
            const uint64_t frame = 20000000 + gap * v10::kFrameUs;
            bool restarted = !restart;
            for (auto now = frame; now < frame + v10::kFrameUs && !sent; now += 4000) {
                queue.serviceSpan(*client.port, now, true);
                at(now);
                sent = client.radio.transmitting();
                if (!restarted && now >= frame + 100000) client.link->radioRestarted(), restarted = true;
            }
        }
        TEST_ASSERT_TRUE_MESSAGE(sent, restart ? "with restarts" : "without a restart");
    }
}

// The clocks differ by 60 or 100 ppm and each Beacon starts up to one launch window late. After the last Beacon the crystal
// changes by the 7 ppm of the budget, in the direction that adds to the error of the measurement.
// A Client that heard Beacons for some time measures this. It then sends in the rescue slot for up to 4 h, and each packet
// stays inside the room that the Gateway counts. Without that time it stops after 2400 s.
void a_measured_clock_keeps_the_rescue_slot_for_hours() {
    struct Case { uint32_t beacons; int ppm, change; uint32_t late; uint64_t least, most; uint8_t shift = 0; };
    constexpr uint64_t kEnd = 14400000000, kSome = 3000000000, kMost = 13800000000;
    TEST_ASSERT_EQUAL_UINT64(kEnd, v10::rescueUntilUs(7200000000));
    for (const auto& run :
         {Case{2, 60, 0, 1, 0, v10::kRescueUntilUs}, Case{8, 60, 0, 1, kSome, 9000000000}, Case{8, 100, -7, 1, kSome, 9000000000},
          Case{8, -100, 7, 0, kSome, 9000000000}, Case{40, 100, -7, 1, kMost, kEnd}, Case{40, -100, 7, 0, kMost, kEnd},
          Case{40, 100, -7, 1, kSome, kEnd, 3}}) {
        LinkPair pair(1, nullptr, nullptr, 32, nullptr, ScheduleMode::ADAPTIVE);
        auto& client = pair.client();
        const auto at = [&](uint64_t now, const RadioEvent& event = {}) { host_clock::set(now); client.link->update(now, event); };
        at(0);
        const auto session = pair.gateway().security->newBoot(0);
        constexpr uint32_t kGap = 32;
        const uint64_t measured = (run.beacons - 1) * kGap;
        const int ppm = run.ppm, change = run.change;
        const auto grid = [&](uint64_t frames) {
            const auto rest = frames > measured ? int64_t(frames - measured) : 0;
            return uint64_t(20000000 + int64_t(frames * v10::kFrameUs) + (int64_t(frames) * ppm + rest * change) * int64_t(v10::kFrameUs) / 1000000);
        };
        PayloadQueue queue;
        QueueSettings newest;
        newest.policy = QueuePolicy::LATEST_VALUE;
        TEST_ASSERT_TRUE(queue.begin(newest, 32, 7));
        const uint8_t sample[7]{1};
        uint64_t heard = 0;
        for (uint32_t i = 0; i < run.beacons; ++i) {
            v10::Beacon beacon;
            beacon.ceiling = 32;
            beacon.frames = kGap;
            beacon.rescue.shift = run.shift;
            const uint32_t frame = 1 + i * kGap;
            CapturedPacket packet;
            TEST_ASSERT_TRUE(pair.gateway().security->sealSpan({session, frame}, beacon, packet.bytes, packet.length));
            auto event = client.radio.deliver(packet);
            event.hasCompletionTime = true;
            // The first and the last start at opposite ends of the window.
            event.completionUs = heard = grid(frame - 1) + (i % 2 == run.late ? kLaunchUs - 1000 : 0) + v10::beaconAir(beacon);
            at(event.completionUs, event);
        }
        unsigned sent = 0;
        uint64_t last = 0, next = heard;
        for (auto now = heard; now < heard + kEnd + 600000000; now += 4000) {
            if (now >= next) queue.submit(sample, sizeof(sample)), next += 60000000;
            queue.serviceSpan(*client.port, now, true);
            at(now);
            if (!client.radio.transmitting()) continue;
            const auto& packet = client.radio.lastTx;
            const auto frame = get32(packet.bytes + 16);
            if (packet.bytes[20] == v10::kRescueSlot && client.radio.sf == v10::kRescueSf) {
                const auto opens = grid(frame - 1) + v10::reservedStartUs(v10::kRescueSlot, 32);
                TEST_ASSERT_TRUE(now >= opens && now < opens + v10::rescueGuardUs(32) + kLaunchUs);
                const auto& attempts = MulticlientLinkTestAccess::attempts(*client.link);
                TEST_ASSERT_GREATER_THAN_UINT(0, attempts.count);
                TEST_ASSERT_EQUAL_UINT(frame, attempts.entries[attempts.count - 1].frame);
                last = now - heard;
                ++sent;
            }
            now += airAtSf(packet.length, client.radio.sf);
            auto done = client.radio.completeTx();
            done.hasCompletionTime = true;
            done.completionUs = now;
            at(now, done);
        }
        std::printf("RESCUE_CLOCK,beacons=%u,ppm=%d,change=%d,packets=%u,last_s=%u\n", unsigned(run.beacons), ppm, change, sent, unsigned(last / 1000000));
        TEST_ASSERT_GREATER_THAN_UINT(5, sent);
        TEST_ASSERT_TRUE(last > run.least && last <= run.most);
        // This fixed run offers hundreds of slots at 1/16. Using the default 1/2 sends about 90 times.
        if (run.shift == 3) TEST_ASSERT_LESS_THAN_UINT(65, sent);
    }
}

// One Client on the 7.5 s grid of a Gateway. The test chooses each Beacon that it hears and how late that one starts.
struct ClockRun {
    static constexpr uint32_t kGap = 32;
    LinkPair pair{1, nullptr, nullptr, 32, nullptr, ScheduleMode::ADAPTIVE};
    PairNode& client = pair.client();
    uint32_t session = pair.gateway().security->newBoot(0);
    uint8_t span = kGap;
    uint32_t turn = 0;  // From this frame on the clocks differ by ppm + change.
    int ppm = 0, change = 0;
    bool often = true;
    unsigned sent = 0, outside = 0;
    uint64_t last = 0;

    ClockRun() { at(0); }
    void at(uint64_t now, const RadioEvent& event = {}) {
        host_clock::set(now);
        client.link->update(now, event);
        Serial.output.clear();
    }
    uint64_t grid(uint32_t frame) const {
        const int64_t after = frame > turn ? frame - turn : 0;
        return uint64_t(20000000 + int64_t(frame * uint64_t(v10::kFrameUs)) + (int64_t(frame) * ppm + after * change) * int64_t(v10::kFrameUs) / 1000000);
    }
    unsigned refused() const { return client.link->telemetry().staleBeacons; }
    uint32_t measured() const { return MulticlientLinkTestAccess::measuredFrames(*client.link); }
    void beacon(uint32_t frame, uint32_t late = 0) {
        v10::Beacon body;
        body.ceiling = 32;
        body.frames = span;
        body.rescue.often = often;
        CapturedPacket packet;
        TEST_ASSERT_TRUE(pair.gateway().security->sealSpan({session, frame}, body, packet.bytes, packet.length));
        const auto end = grid(frame) + late + v10::beaconAir(body);
        at(end - 1000);  // The loop also runs without an event, so the time reference can expire before this Beacon.
        auto event = client.radio.deliver(packet);
        event.hasCompletionTime = true;
        event.completionUs = end;
        at(end, event);
    }
    // Beacons of 7,200 s. The Client then knows its clock well enough for 4 h.
    uint32_t measure(bool confirmed) {
        for (uint32_t i = 0; i <= 30; ++i) beacon(1 + kGap * i);
        TEST_ASSERT_EQUAL_UINT(960, measured());
        if (confirmed) MulticlientLinkTestAccess::confirm(*client.link);
        return 1 + kGap * 30;
    }
    // No Beacon after this frame. Counts the rescue packets, and those that start outside the room that the Gateway listens to.
    void silence(uint32_t frame) {
        const auto heard = grid(frame);
        PayloadQueue queue;
        QueueSettings newest;
        newest.policy = QueuePolicy::LATEST_VALUE;
        TEST_ASSERT_TRUE(queue.begin(newest, 32, 7));
        const uint8_t sample[7]{1};
        auto next = heard + 1000000;
        for (auto now = next; now < heard + v10::kRescueLongUs + 600000000; now += 4000) {
            if (now >= next) queue.submit(sample, sizeof(sample)), next += 20000000;
            queue.serviceSpan(*client.port, now, true);
            at(now);
            if (!client.radio.transmitting()) continue;
            const auto& packet = client.radio.lastTx;
            if (packet.bytes[20] == v10::kRescueSlot && client.radio.sf == v10::kRescueSf) {
                const auto opens = grid(get32(packet.bytes + 16)) + v10::reservedStartUs(v10::kRescueSlot, 32);
                outside += !(now >= opens && now < opens + v10::rescueGuardUs(32) + kLaunchUs);
                last = now - heard;
                ++sent;
            }
            now += airAtSf(packet.length, client.radio.sf);
            auto done = client.radio.completeTx();
            done.hasCompletionTime = true;
            done.completionUs = now;
            at(now, done);
        }
    }
    void expect(const char* name, bool measuredClock) const {
        std::printf("RESCUE_CLOCK_CHECK,case=%s,packets=%u,outside=%u,last_s=%u\n", name, sent, outside, unsigned(last / 1000000));
        TEST_ASSERT_GREATER_THAN_UINT(8, sent);
        TEST_ASSERT_EQUAL_UINT(0, outside);
        TEST_ASSERT_EQUAL(measuredClock, last > 13800000000);
        TEST_ASSERT_TRUE(measuredClock || last < v10::kRescueUntilUs + 10000000);
    }
};

// A Client measures its clock for 2 h and then misses the Beacons for 6,960 s. One of them comes 700 ms late, inside the
// tolerance, as a relay can do. The next ones prove its time wrong, so the time reference goes, and the clock measurement that
// used the late Beacon must go with it (ERR-274). Else each packet of the next hours starts at a wrong time.
void a_refuted_time_reference_takes_its_clock_measurement_with_it() {
    for (const bool confirmed : {false, true}) {
        ClockRun run;
        const auto late = run.measure(confirmed) + 928;
        run.beacon(late, 700000);
        TEST_ASSERT_EQUAL_UINT(0, run.refused());
        run.beacon(late + 32);
        TEST_ASSERT_EQUAL_UINT(confirmed ? 1 : 0, run.refused());
        run.client.link->radioRestarted();  // After Beacons that did not fit, the reference goes here.
        for (uint32_t i = 2; i <= 3; ++i) run.beacon(late + 32 * i);
        TEST_ASSERT_EQUAL_UINT(confirmed ? 1 : 0, run.refused());
        run.silence(late + 96);
        run.expect("refuted", false);
    }
}

// The same late Beacon, and then none until the time reference expires. No Beacon was ever refused, but the first one after
// that does not start where the late one and the measurement put it (ERR-274).
void a_beacon_after_the_expiry_ends_a_wrong_clock_measurement() {
    for (const bool confirmed : {false, true}) {
        ClockRun run;
        const auto late = run.measure(confirmed) + 928;
        run.beacon(late, 700000);
        for (uint32_t i = 0; i <= 2; ++i) run.beacon(late + 2000 + 32 * i);
        TEST_ASSERT_EQUAL_UINT(0, run.refused());
        run.silence(late + 2064);
        run.expect("expired", false);
    }
}

// The Client refuses the true Beacons after a late one until the tolerance has grown over its delay. The radio does not
// restart in between. The Beacon that it then accepts must not leave it with a wrong clock (ERR-274). In the first run the
// late Beacon ends the measurement, in the second it begins the next one on a new time reference.
void a_beacon_in_the_grown_tolerance_leaves_no_wrong_clock_measurement() {
    for (const bool ends : {true, false}) {
        ClockRun run;
        for (uint32_t i = 0; i <= (ends ? 30 : 4); ++i) run.beacon(1 + 32 * i);
        const auto late = ends ? 961 + 928 : 129 + 2000;
        const auto delay = ends ? 500000 : 300000;
        const auto accepted = late + (ends ? 632 : 480);
        run.beacon(late, delay);
        if (!ends) run.beacon(late + 32, delay);
        MulticlientLinkTestAccess::confirm(*run.client.link);
        for (uint32_t i = 2; i <= 4; ++i) run.beacon(late + 32 * i);
        TEST_ASSERT_EQUAL_UINT(3, run.refused());
        for (uint32_t i = 0; i <= 2; ++i) run.beacon(accepted + 32 * i);
        TEST_ASSERT_EQUAL_UINT(3, run.refused());
        run.silence(accepted + 64);
        std::printf("RESCUE_CLOCK_CHECK,case=grown_%d,packets=%u,outside=%u,last_s=%u\n", ends, run.sent, run.outside, unsigned(run.last / 1000000));
        TEST_ASSERT_GREATER_THAN_UINT(8, run.sent);
        TEST_ASSERT_EQUAL_UINT(0, run.outside);
    }
}

// The honest measurement ends at two late Beacons after the expiry. The Client then refuses the true ones, or hears none, until
// the tolerance has grown over their 380 ms. The next measurement must not begin at a late one (ERR-274). It would be wrong by
// 380 ms in 3,600 s, and no later Beacon would end it.
void a_late_beacon_does_not_begin_the_next_clock_measurement() {
    for (const bool heard : {false, true}) {
        ClockRun run;
        const auto late = run.measure(false) + 2000;
        run.beacon(late, 380000);
        TEST_ASSERT_EQUAL_UINT(0, run.measured());
        run.beacon(late + 32, 380000);
        MulticlientLinkTestAccess::confirm(*run.client.link);
        for (uint32_t i = 2; heard && i <= 4; ++i) run.beacon(late + 32 * i);
        TEST_ASSERT_EQUAL_UINT(heard ? 3 : 0, run.refused());
        for (uint32_t i = 0; i <= 2; ++i) run.beacon(late + 480 + 32 * i);
        TEST_ASSERT_EQUAL_UINT(heard ? 3 : 0, run.refused());
        TEST_ASSERT_EQUAL_UINT(0, run.measured());
        run.silence(late + 544);
        run.expect(heard ? "start_refused" : "start_hidden", false);
        for (uint32_t i = 0; i <= 31; ++i) run.beacon(late + 3000 + 32 * i);
        TEST_ASSERT_GREATER_OR_EQUAL_UINT(960, run.measured());  // The doubt ends with the next measurement.
    }
    // A late Beacon in the usual distance does not become the end of a new measurement either.
    ClockRun run;
    const auto heard = run.measure(true);
    run.beacon(heard + 32, 100000);
    TEST_ASSERT_EQUAL_UINT(0, run.refused());
    TEST_ASSERT_EQUAL_UINT(0, run.measured());
}

// Hours without a Beacon end the time reference, but say nothing against the measurement. The Client keeps its 4 h.
// In the frames after its span a Client may use the two reserved slots at SF9. It begins in the middle of their guard on the clock
// of the Gateway, from the first such frame on.
void a_reserved_slot_after_the_span_follows_the_measured_clock() {
    unsigned first = 0, slots[2]{};
    for (unsigned round = 0; round < 24; ++round) {
        ClockRun run;
        run.ppm = round % 2 ? 100 : -100;
        run.often = false;
        const auto heard = run.measure(true) + ClockRun::kGap + 2;  // So the first frame after its span has no rescue slot.
        run.beacon(heard);
        PayloadQueue queue;
        QueueSettings newest;
        newest.policy = QueuePolicy::LATEST_VALUE;
        TEST_ASSERT_TRUE(queue.begin(newest, 32, 7));
        const uint8_t sample[7]{1};
        const auto after = heard + ClockRun::kGap;  // The first frame after the span.
        run.at(run.grid(after - 1) + v10::kOpenEndUs);
        queue.submit(sample, sizeof(sample));
        for (auto now = run.grid(after - 1) + v10::kOpenEndUs; now < run.grid(after + 3); now += 1000) {
            queue.serviceSpan(*run.client.port, now, true);
            run.at(now);
            if (!run.client.radio.transmitting()) continue;
            const auto& packet = run.client.radio.lastTx;
            const auto slot = packet.bytes[20];
            const auto frame = get32(packet.bytes + 16);
            TEST_ASSERT_TRUE(slot >= v10::kReservedOpenBase && frame >= after);
            const auto planned = run.grid(frame) + v10::reservedStartUs(slot, 32) + v10::kReservedGuardUs / 2;
            TEST_ASSERT_UINT64_WITHIN(8000, planned, now);
            first += frame == after;
            ++slots[slot - v10::kReservedOpenBase];
            break;
        }
    }
    std::printf("RESERVED_START,first_frame=%u,slot246=%u,slot247=%u\n", first, slots[0], slots[1]);
    TEST_ASSERT_TRUE(first > 3 && slots[0] > 3 && slots[1] > 3);
}
void a_plain_expiry_keeps_the_clock_measurement() {
    for (const bool confirmed : {false, true}) for (const int ppm : {-100, 100}) {
        ClockRun run;
        run.ppm = ppm;
        const auto heard = run.measure(confirmed);
        run.at(run.grid(heard + 2100));
        TEST_ASSERT_FALSE(MulticlientLinkTestAccess::anchored(*run.client.link));
        run.beacon(heard + 2101);
        TEST_ASSERT_EQUAL_UINT(960, run.measured());
        run.beacon(heard + 2103);
        run.silence(heard + 2103);
        run.expect("honest", true);
    }
}

// Honest Beacons start 0 to 60 ms late, and the clocks change by up to 7 ppm after the measurement. None of them may end it,
// whatever the gap. The two Beacons of the measurement and the next one take each combination of the extreme launch times.
void honest_beacons_never_end_the_clock_measurement() {
    unsigned runs = 0, expired = 0;
    for (const auto& [ppm, change] : {std::pair{-100, 0}, {-100, 7}, {-93, -7}, {0, -7}, {0, 7}, {93, 7}, {100, -7}, {100, 0}}) {
        for (const uint32_t base : {120u, 300u, 828u, 960u}) for (const uint32_t gap : {2u, 32u, 400u, 1900u, 20000u})
            for (const unsigned launches : {0b000u, 0b001u, 0b010u, 0b011u, 0b100u, 0b101u, 0b110u, 0b111u}) {
                ClockRun run;
                run.ppm = ppm;
                run.change = change;
                run.turn = 1 + base;
                run.span = v10::kMinFrames;
                const auto late = [&](unsigned bit) { return launches >> bit & 1 ? kBeaconLaunchUs - 1 : 0; };
                run.beacon(1, late(0));
                for (uint32_t i = 120; i < base; i += 120) run.beacon(1 + i);
                run.beacon(1 + base, late(1));
                TEST_ASSERT_EQUAL_UINT(base, run.measured());
                run.beacon(1 + base + gap, late(2));
                TEST_ASSERT_GREATER_OR_EQUAL_UINT(base, run.measured());
                run.beacon(1 + base + gap + 32, late(0));
                TEST_ASSERT_GREATER_OR_EQUAL_UINT(base, run.measured());
                TEST_ASSERT_EQUAL_UINT(0, run.refused());
                ++runs;
                expired += gap > 1930;
            }
    }
    std::printf("RESCUE_CLOCK_HONEST,runs=%u,expired=%u\n", runs, expired);
}

// Somebody sends one old signed Beacon to a restarted Client while the Gateway is off. The rescue slot takes this one Beacon
// as time reference. The Client then sends a bounded number of packets, never repeats a nonce, stops after 2400 s and joins
// the Gateway at its next Beacon.
void one_old_beacon_costs_a_bounded_number_of_rescue_packets() {
    struct Accept { static SinkResult sink(void* n, const PayloadDelivery&) { ++*static_cast<unsigned*>(n); return SinkResult::ACCEPTED; } };
    unsigned stored = 0;
    LinkPair pair(1, Accept::sink, &stored, 1, nullptr, ScheduleMode::ADAPTIVE);
    pair.tickUs = 4000;
    pair.runFrames(6);
    CapturedPacket old{};
    for (const auto& packet : pair.history) if (packet.bytes[3] == uint8_t(MessageType::BEACON)) old = packet;
    pair.power(0, false);
    pair.restart(1);
    pair.runFrames(1);
    TEST_ASSERT_TRUE(pair.inject(1, old));
    const uint8_t sample[7]{1};
    const auto heard = pair.now;
    const auto before = pair.history.size();
    // A new record each 20 s replaces the last one, so a record that was sent once does not end the attempts.
    PayloadQueue queue;
    QueueSettings newest;
    newest.policy = QueuePolicy::LATEST_VALUE;
    TEST_ASSERT_TRUE(queue.begin(newest, 32, 7));
    pair.client().queue = &queue;
    uint64_t next = pair.now;
    const auto drive = [&](uint64_t end) {
        for (; pair.now < end; pair.tick()) {
            if (pair.now < next) continue;
            queue.submit(sample, sizeof(sample));
            next += 20000000;
        }
    };
    drive(heard + 2800000000);
    unsigned rescues = 0;
    std::set<std::vector<uint8_t>> nonces;
    for (auto i = before; i < pair.history.size(); ++i) {
        const auto& packet = pair.history[i];
        TEST_ASSERT_EQUAL_UINT8(uint8_t(MessageType::DATA), packet.bytes[3]);
        TEST_ASSERT_TRUE(nonces.insert(dataNonce(packet)).second);
        if (packet.bytes[20] != v10::kRescueSlot) continue;
        ++rescues;
        TEST_ASSERT_TRUE(v10::rescueFrame(get32(packet.bytes + 16), {}));
        const auto since = pair.historyStarts[i] - heard;
        TEST_ASSERT_TRUE(since > 470000000 && since < 2410000000);
    }
    std::printf("RESCUE_REPLAY,packets=%u,all=%zu\n", rescues, nonces.size());
    TEST_ASSERT_GREATER_THAN_UINT(8, rescues);
    TEST_ASSERT_LESS_OR_EQUAL_UINT(16, rescues);
    // A session of the Gateway is newer than the old Beacon.
    stored = 0;
    pair.power(0, true);
    drive(pair.now + 600000000);
    TEST_ASSERT_GREATER_THAN_UINT(0, stored);
}

// A Beacon that comes 100 ms late ends the measurement. A true Beacon 540 s later begins the base again.
void a_gap_of_540_seconds_begins_the_base_again() {
    ClockRun run;
    const auto late = run.measure(true) + 32;
    run.beacon(late, 100000);
    TEST_ASSERT_EQUAL_UINT(0, run.measured());
    for (const uint32_t frame : {72u, 104u, 136u}) run.beacon(late + frame);
    TEST_ASSERT_EQUAL_UINT(0, run.refused());
    TEST_ASSERT_EQUAL_UINT(0, run.measured());
}

// The constant of "Measured clock" in SCHEDULED_LINK.md.
void the_longest_base_is_7200_seconds() { TEST_ASSERT_EQUAL_UINT64(7200000000, uint64_t(v10::kDriftBaseUs)); }

// An honest Beacon can be off by the launch window of 60 ms and the 20 ms of the time stamp.
void the_time_stamp_error_does_not_end_the_measurement() {
    ClockRun run;
    const auto heard = run.measure(true);
    run.beacon(heard + 32, 79000);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT(960, run.measured());
}

// After a Gateway restart a Client hears one Beacon and then none. It never answers a table slot, but its rescue DATA makes it count (ERR-280).
void rescue_data_makes_a_client_count_that_never_answered() {
    RuleRun net(9, 5);
    PayloadQueue queue;
    QueueSettings newest;
    newest.policy = QueuePolicy::LATEST_VALUE;
    TEST_ASSERT_TRUE(queue.begin(newest, 32, 4));
    net.pair.client(8).queue = &queue;
    net.pair.allowOverlaps = true;
    net.run(1200);
    const auto deaf = net.pair.size() - 1;
    const auto position = uint8_t(registryPosition(net.pair.node(deaf).id, net.pair.gateway().id));
    net.pair.restart(0);
    unsigned heard = 0;
    net.pair.drop = [&](MessageType type, size_t from, size_t to, uint64_t) {
        if (type == MessageType::BEACON && to == deaf) return heard++ > 0;
        return from == deaf && net.pair.node(deaf).radio.sf != v10::kRescueSf;
    };
    net.run(2400);
    const auto& gateway = *net.pair.gateway().link;
    TEST_ASSERT_FALSE(MulticlientLinkTestAccess::demand(gateway, position).answered());
    TEST_ASSERT_GREATER_THAN_UINT(0, MulticlientLinkTestAccess::rescuedAt(gateway, position));
    net.run(300);
    TEST_ASSERT_GREATER_THAN_UINT(5, net.beacons);
    TEST_ASSERT_EQUAL_UINT(net.beacons, net.often);
}

// What rescueTaken() changes and what it leaves (ADR-125).
void rescue_data_changes_only_the_next_sample() {
    ds::Client start;
    start.flags = ds::Client::kKnownDue | ds::Client::kIrregular | ds::Client::kAnswer | ds::Client::kSample;
    start.nextDue = 50; start.unanswered = 5; start.duePolls = 3; start.missed = 4; start.lastPoll = 90; start.lastAnswer = 20; start.lastTurn = 7;
    struct Case { uint8_t next, flags; uint32_t due; };
    for (const auto& c : {Case{7, ds::Client::kKnownDue, 107}, Case{ds::kNoHint, ds::Client::kIrregular, 50}, Case{ds::kFarHint, 0, 50}}) {
        auto client = start;
        ss::rescueTaken(client, 100, c.next);
        TEST_ASSERT_EQUAL_UINT8(ds::Client::kAnswer | ds::Client::kSample | c.flags, client.flags);
        TEST_ASSERT_EQUAL_UINT32(c.due, client.nextDue);
        client.flags = start.flags;
        client.nextDue = start.nextDue;
        TEST_ASSERT_EQUAL_MEMORY(&start, &client, sizeof(client));
    }
}

// All Beacons to one Client with a sample each 10 min are lost, so its record comes in a rescue slot. The span of that record is dead,
// because its Beacon reached no other Client either and their open slots are lost. What the record told stays (ERR-294): the next tables have no slot for the sample
// that came, and one for the next sample. In the second run the Client restarts before, hears one Beacon, and counts its records from 1.
// The Gateway must not compare them with the last number of the old count, or it takes the new records for old ones.
void rescue_data_in_a_dead_span_keeps_its_news() {
    static uint16_t source, delivered;
    unsigned early[2]{}, onTime[2]{};
    bool kept[2]{}, newest[2]{};
    for (const bool restart : {false, true}) {
        constexpr uint16_t kClients = 9, kDeaf = 8;
        LinkPair pair(kClients, [](void*, const PayloadDelivery& x) {
            if (x.source == source) delivered = get16(x.bytes + 4);
            return SinkResult::ACCEPTED;
        }, nullptr, 0, nullptr, ScheduleMode::ADAPTIVE, limitedSite());
        source = pair.client(kDeaf).id;
        pair.tickUs = 4000;
        pair.snrDb = 5;
        pair.allowOverlaps = true;
        PayloadQueue first, second;  // The queue numbers the records of the deaf Client. The other Clients send without numbers.
        QueueSettings settings;
        settings.policy = QueuePolicy::LATEST_VALUE;
        TEST_ASSERT_TRUE(first.begin(settings, 32, 4) && second.begin(settings, 32, 5));
        for (unsigned i = 0; i < 500; ++i) first.skipSample();
        pair.client(kDeaf).queue = &first;
        const auto& link = *pair.gateway().link;
        const auto position = uint8_t(registryPosition(pair.client(kDeaf).id, pair.gateway().id));
        using Access = MulticlientLinkTestAccess;
        bool deaf = false, lose = false;
        pair.drop = [&](MessageType type, size_t from, size_t to, uint64_t) {
            return type == MessageType::BEACON ? lose || (deaf && to == kDeaf + 1u) : lose && from != kDeaf + 1u;
        };
        uint64_t next[kClients];
        uint32_t beacon = 0;
        uint64_t begin = 0;
        for (uint16_t i = 0; i < kClients; ++i) next[i] = i == kDeaf ? 30000000 : 20000000ull + 500000ull * i;
        v10::Beacon body;
        const auto step = [&] {
            for (uint16_t i = 0; i < kClients; ++i) {
                if (pair.now < next[i]) continue;
                const uint8_t bytes[4]{1};
                next[i] += i == kDeaf ? 600000000 : 90000000;
                if (i == kDeaf) pair.client(i).queue->submit(bytes, sizeof(bytes));
                else pair.client(i).port->submit(bytes, sizeof(bytes));
                pair.client(i).port->setNextSampleAt(next[i]);
            }
            pair.tick();
            const auto& packet = pair.gateway().radio.lastTx;
            const bool fresh = packet.length > kHeaderSize && get32(packet.bytes + 16) != beacon && v10::decode(packet.bytes + kHeaderSize, packet.bytes[26], body);
            if (fresh) beacon = get32(packet.bytes + 16), begin = pair.now;
            return fresh;
        };
        const auto run = [&](uint64_t end) { while (pair.now < end) step(); };
        run(next[kDeaf] + 600000000 + 60000000);
        TEST_ASSERT_GREATER_THAN_UINT16(500, Access::demand(link, position).record);
        if (restart) {
            pair.restart(kDeaf + 1);
            pair.client(kDeaf).queue = &second;
            while (!step()) {}
            while (pair.gateway().radio.transmitting()) step();
        }
        deaf = true;
        run(next[kDeaf] - 100000000);
        // Until rescue DATA comes in a dead span. The two Beacons around a sample of this Client are lost: a third dead span in a row counts.
        // Losing only the Beacon after the sample, or a sample of the others each 30 s instead of 90 s, leaves it to chance: of 200 seeds
        // 155 or 18 then fail, because the rescue DATA came in a span that was not dead.
        while (!Access::dead(link) || Access::rescuedAt(link, position) < beacon) {
            if (step()) lose = next[kDeaf] - pair.now < 85000000 || next[kDeaf] - pair.now > 515000000;
            TEST_ASSERT_TRUE(pair.now < 3000000000);
        }
        const auto& client = Access::demand(link, position);
        const auto rescued = Access::rescuedAt(link, position);
        kept[restart] = client.record == delivered && client.lastSample == rescued && Access::sentAt(link, position) == rescued;
        // From now on the Client hears the Beacons again.
        deaf = lose = false;
        const auto due = beacon + uint32_t((next[kDeaf] - begin) / v10::kFrameUs);  // The frame of the next sample.
        const auto record = delivered;
        for (const auto end = next[kDeaf] + 100000000; pair.now < end;) {
            if (!step()) continue;
            for (uint8_t f = 0; f < body.frames; ++f) {
                const auto frame = v10::frameSlots(body, f);
                // Probes of a silent Client may come before its sample. With the old due time in the state a slot is no probe.
                const bool probe = client.silent() && !ds::later(due, client.nextDue);
                for (unsigned i = 0; i < frame.count; ++i) if (frame.slots[i].position == position) {
                    if (!ds::later(due, beacon + f)) ++onTime[restart];
                    else if (!probe) ++early[restart];
                }
            }
        }
        TEST_ASSERT_EQUAL_UINT16(record + 1, delivered);
        newest[restart] = client.record == delivered;
        std::printf("RESCUE_DEAD_SPAN,restart=%d,rescued=%u,due=%u,kept=%d,newest=%d,early=%u,on_time=%u\n", restart, unsigned(rescued),
                    unsigned(due), kept[restart], newest[restart], early[restart], onTime[restart]);
    }
    for (const bool restart : {false, true}) {
        TEST_ASSERT_TRUE(kept[restart]);
        TEST_ASSERT_EQUAL_UINT(0, early[restart]);
        TEST_ASSERT_GREATER_THAN_UINT(0, onTime[restart]);
        TEST_ASSERT_TRUE(newest[restart]);
    }
}

// All Beacons are lost. The Gateway counts its only Client as unreachable, but its receiver works: no radio restart while rescue DATA comes.
// A refused record changes nothing, and lost polls do not raise the SF thresholds. Then the receiver stops, and unheard() tells it.
void rescue_data_and_the_receiver_watch() {
    static bool refuse; refuse = false;
    LinkPair pair(1, [](void*, const PayloadDelivery&) { return refuse ? SinkResult::REFUSED : SinkResult::ACCEPTED; }, nullptr, 0, nullptr, ScheduleMode::ADAPTIVE);
    pair.tickUs = 4000; pair.snrDb = -11;
    PayloadQueue queue;
    QueueSettings newest;
    newest.policy = QueuePolicy::LATEST_VALUE;
    TEST_ASSERT_TRUE(queue.begin(newest, 32, 4));
    pair.client().queue = &queue;
    auto& gateway = *pair.gateway().link;
    uint64_t next = 20000000; bool unheard = false;
    const auto run = [&](unsigned seconds) {
        for (const auto end = pair.now + seconds * uint64_t(1000000); pair.now < end; pair.tick()) {
            if (pair.now >= next) { uint8_t b[4]{1}; next += 60000000; queue.submit(b, 4); pair.client().port->setNextSampleAt(next); }
            unheard = unheard || gateway.unheard(pair.now);
        }
    };
    run(3000);
    bool deafGateway = false;
    pair.drop = [&](MessageType type, size_t, size_t, uint64_t) { return type == MessageType::BEACON || deafGateway; };
    run(700);
    unheard = false;
    const auto bias = MulticlientLinkTestAccess::peer(gateway, 0).bias;
    run(1200);
    TEST_ASSERT_EQUAL_UINT(1, gateway.telemetry().unreachableClients);
    TEST_ASSERT_FALSE(unheard);
    TEST_ASSERT_TRUE(MulticlientLinkTestAccess::peer(gateway, 0).bias <= bias + 0.01f);
    const auto before = MulticlientLinkTestAccess::demand(gateway, 0);
    const auto refused = gateway.telemetry().refused;
    refuse = true;
    run(300);
    TEST_ASSERT_GREATER_THAN_UINT(refused, gateway.telemetry().refused);
    TEST_ASSERT_EQUAL_UINT32(before.nextDue, MulticlientLinkTestAccess::demand(gateway, 0).nextDue);
    TEST_ASSERT_EQUAL_UINT8(before.flags, MulticlientLinkTestAccess::demand(gateway, 0).flags);
    refuse = false;
    run(150);
    const auto heard = gateway.telemetry().data;
    deafGateway = true; unheard = false;
    const auto due = MulticlientLinkTestAccess::demand(gateway, 0).nextDue;
    uint32_t noticed = 0;
    for (unsigned second = 0; second < 900; ++second) {
        run(1);
        if (unheard && !noticed) noticed = MulticlientLinkTestAccess::frame(gateway);
    }
    TEST_ASSERT_EQUAL_UINT(heard, gateway.telemetry().data);
    TEST_ASSERT_TRUE(unheard);
    // The sample is missed kStaleUs after it was due, and the Gateway looks at the end of a span.
    std::printf("UNHEARD_AFTER,frames=%u\n", noticed - due);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT32(uint32_t(ss::kStaleUs / v10::kFrameUs), noticed - due);
}

// Rotation Mode has no rescue slot (ADR-120).
void rotation_has_no_rescue_slot() {
    for (const auto mode : {ScheduleMode::ADAPTIVE, ScheduleMode::ROTATION}) {
        LinkPair pair(1, nullptr, nullptr, 32, nullptr, mode);
        auto& client = pair.client();
        const auto at = [&](uint64_t now, const RadioEvent& event = {}) { host_clock::set(now); client.link->update(now, event); };
        at(0);
        v10::Beacon beacon;
        beacon.ceiling = 32;
        const auto session = pair.gateway().security->newBoot(0);
        CapturedPacket packet;
        TEST_ASSERT_TRUE(pair.gateway().security->sealSpan({session, 1}, beacon, packet.bytes, packet.length));
        auto event = client.radio.deliver(packet);
        event.hasCompletionTime = true;
        event.completionUs = 20000000 + v10::beaconAir(beacon);
        at(event.completionUs, event);
        TEST_ASSERT_EQUAL(mode == ScheduleMode::ADAPTIVE, MulticlientLinkTestAccess::plansRescue(*client.link, 66, event.completionUs + 480000000));
    }
}
}  // namespace

void setUp() { Serial.output.clear(); }
void tearDown() {}

int main() {
    UNITY_BEGIN();
    RUN_TEST(empty_slots_of_random_samples_do_not_raise_the_sf);
    RUN_TEST(only_accepted_data_tells_whether_a_client_is_irregular);
    RUN_TEST(rate_of_random_samples_follows_the_mean_interval);
    RUN_TEST(announced_misses_count_once_for_each_beacon);
    RUN_TEST(err_299_an_older_record_does_not_multiply_the_rate);
    RUN_TEST(a_true_rise_of_the_rate_is_learned);
    RUN_TEST(err_307_a_long_rest_is_not_cut);
    RUN_TEST(err_295_misses_after_data_in_an_open_slot_count_at_most_once);
    RUN_TEST(a_span_that_nobody_answers_is_taken_back);
    RUN_TEST(a_dead_span_keeps_what_rescue_data_told);
    RUN_TEST(the_third_dead_span_in_a_row_counts);
    RUN_TEST(a_dead_span_with_a_later_answer_counts_in_the_row);
    RUN_TEST(missing_random_samples_are_no_dead_span);
    RUN_TEST(no_client_of_a_full_turn_list_waits_longer_than_the_bound);
    RUN_TEST(a_very_long_gap_still_counts_in_full);
    RUN_TEST(open_slots_leave_room_for_steady_ones);
    RUN_TEST(overdue_clients_keep_64_entries_and_refuse_the_list);
    RUN_TEST(turns_leave_out_no_client_that_waited_too_long);
    RUN_TEST(the_selection_takes_no_heap_memory);
    RUN_TEST(lists_end_with_the_frame_numbers_and_go_on_in_a_new_session);
    RUN_TEST(a_slow_selection_goes_on_without_lists);
    RUN_TEST(a_full_gateway_has_room_for_a_flash_write_in_each_span);
    RUN_TEST(a_selection_that_is_always_slow_falls_back_to_rotation);
    RUN_TEST(only_a_sent_beacon_moves_the_turns);
    RUN_TEST(a_restart_inside_a_long_span_with_entries);
    RUN_TEST(a_restart_inside_a_long_span_with_turns);
    RUN_TEST(the_random_wait_begins_after_the_backoff);
    RUN_TEST(the_random_wait_begins_in_a_frame_with_an_open_slot);
    RUN_TEST(the_gateway_hears_each_open_slot);
    RUN_TEST(only_unanswered_open_data_raise_the_random_wait);
    RUN_TEST(the_gateway_hears_the_rescue_slot_in_a_pause);
    RUN_TEST(a_dead_client_counts_for_4_hours_in_the_rescue_rule);
    RUN_TEST(rescue_data_is_no_answer_to_a_table_slot);
    RUN_TEST(the_rescue_rule_needs_no_snr);
    RUN_TEST(clients_that_report_each_hour_are_not_silent_in_the_rescue_rule);
    RUN_TEST(an_unsent_beacon_does_not_change_the_rescue_frames);
    RUN_TEST(a_restarted_gateway_keeps_its_beacons_off_the_old_rescue_slots);
    RUN_TEST(a_damaged_old_packet_shows_the_old_grid);
    RUN_TEST(a_restarted_gateway_listens_for_a_whole_rescue_period);
    RUN_TEST(a_stalled_gateway_still_finds_the_old_grid);
    RUN_TEST(the_span_of_the_first_beacon_still_finds_the_old_grid);
    RUN_TEST(the_silent_first_span_keeps_the_order_of_the_turns);
    RUN_TEST(only_the_client_with_older_records_gets_the_free_slots);
    RUN_TEST(slots_for_older_records_respect_the_limit_of_the_client);
    RUN_TEST(a_lost_data_counts_for_the_limit_of_the_client);
    RUN_TEST(a_deferred_first_beacon_leaves_time_to_listen_for_the_old_grid);
    RUN_TEST(the_rescue_rule_changes_at_its_documented_borders);
    RUN_TEST(the_rescue_rule_counts_a_client_for_1920_frames);
    RUN_TEST(a_measured_clock_gives_the_documented_times);
    RUN_TEST(the_measured_clock_stays_inside_one_session_and_4_hours);
    RUN_TEST(only_an_old_rescue_packet_can_move_the_new_grid);
    RUN_TEST(the_wait_for_the_old_grid_leaves_the_tail_before_the_first_beacon);
    RUN_TEST(rescue_starts_after_480_seconds);
    RUN_TEST(a_radio_restart_honors_the_table_window_and_sf_once);
    RUN_TEST(a_radio_restart_keeps_the_plan_of_the_frame);
    RUN_TEST(a_measured_clock_keeps_the_rescue_slot_for_hours);
    RUN_TEST(a_refuted_time_reference_takes_its_clock_measurement_with_it);
    RUN_TEST(a_beacon_after_the_expiry_ends_a_wrong_clock_measurement);
    RUN_TEST(a_beacon_in_the_grown_tolerance_leaves_no_wrong_clock_measurement);
    RUN_TEST(a_late_beacon_does_not_begin_the_next_clock_measurement);
    RUN_TEST(a_reserved_slot_after_the_span_follows_the_measured_clock);
    RUN_TEST(a_plain_expiry_keeps_the_clock_measurement);
    RUN_TEST(honest_beacons_never_end_the_clock_measurement);
    RUN_TEST(one_old_beacon_costs_a_bounded_number_of_rescue_packets);
    RUN_TEST(a_beacon_that_nobody_hears_changes_no_client);
    RUN_TEST(a_gap_of_540_seconds_begins_the_base_again);
    RUN_TEST(the_longest_base_is_7200_seconds);
    RUN_TEST(the_time_stamp_error_does_not_end_the_measurement);
    RUN_TEST(rescue_data_makes_a_client_count_that_never_answered);
    RUN_TEST(rescue_data_changes_only_the_next_sample);
    RUN_TEST(rescue_data_in_a_dead_span_keeps_its_news);
    RUN_TEST(rescue_data_and_the_receiver_watch);
    RUN_TEST(rotation_has_no_rescue_slot);
    return UNITY_END();
}
