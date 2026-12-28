// SPDX-License-Identifier: GPL-3.0-only
// What the Gateway learns from the slots of a span: random samples, one miss for each Beacon, dead spans, and the SF.
#include <Arduino.h>
#include <unity.h>
#include "../support/link_pair.h"
#include "common/protocol/span_schedule.h"

using namespace adaptive_lora;
using namespace adaptive_lora::test;
namespace ds = demand_schedule;
namespace ss = span_schedule;

namespace adaptive_lora {
struct MulticlientLinkTestAccess {
    static const ds::Client& demand(const MulticlientLink& link, uint16_t p) { return link.demand_[p]; }
    static const ds::Link& peer(const MulticlientLink& link, uint16_t p) { return link.peers_[p].link; }
    static bool dead(const MulticlientLink& link) { return link.deadSpan_.dead(); }
};
}

namespace {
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
}  // namespace

void setUp() { Serial.output.clear(); }
void tearDown() {}

int main() {
    UNITY_BEGIN();
    RUN_TEST(empty_slots_of_random_samples_do_not_raise_the_sf);
    RUN_TEST(only_accepted_data_tells_whether_a_client_is_irregular);
    RUN_TEST(rate_of_random_samples_follows_the_mean_interval);
    RUN_TEST(announced_misses_count_once_for_each_beacon);
    RUN_TEST(a_span_that_nobody_answers_is_taken_back);
    RUN_TEST(the_third_dead_span_in_a_row_counts);
    RUN_TEST(a_dead_span_with_a_later_answer_counts_in_the_row);
    RUN_TEST(missing_random_samples_are_no_dead_span);
    RUN_TEST(a_beacon_that_nobody_hears_changes_no_client);
    return UNITY_END();
}
