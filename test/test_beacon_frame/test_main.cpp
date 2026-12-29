// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#include <unity.h>
#include "common/protocol/beacon_frame.h"
#include "common/protocol/demand_schedule.h"
#include "common/protocol/span_schedule.h"
#include "common/radio/airtime_accountant.h"

namespace bf = adaptive_lora::beacon_frame;
namespace ds = adaptive_lora::demand_schedule;
using namespace adaptive_lora;

namespace {
void round_trip_keeps_current_slots_and_previous_ack_separate() {
    bf::Beacon frame;
    frame.periodUs *= 3;
    frame.n = 4;
    frame.m = 32;
    frame.ackBack = 17;
    frame.bitmap = bf::slotBit(0) | bf::slotBit(16) | bf::slotBit(31);
    frame.e = 2;
    frame.echoes[0] = {31, {1, 2, 3, 4, 5, 6, 7, 8}};
    frame.echoes[1] = {0, {8, 7, 6, 5, 4, 3, 2, 1}};
    for (uint8_t i = 0; i < frame.n; ++i)
        frame.entries[i] = {uint8_t(127 - i), uint8_t(7 + i), uint8_t(i ? 64 : 1)};
    uint8_t bytes[kRadioPacketLimit]{}, again[kRadioPacketLimit]{};
    const auto size = bf::encode(frame, bytes, sizeof(bytes));
    TEST_ASSERT_EQUAL_UINT(bf::bodyBytes(4, 32, 2), size);
    bf::Beacon decoded;
    TEST_ASSERT_TRUE(bf::decode(bytes, size, decoded));
    TEST_ASSERT_EQUAL_UINT(size, bf::encode(decoded, again, sizeof(again)));
    TEST_ASSERT_EQUAL_UINT8_ARRAY(bytes, again, size);
    TEST_ASSERT_EQUAL_UINT32(frame.bitmap, decoded.bitmap);
    TEST_ASSERT_EQUAL_UINT8(31, decoded.echoes[0].slot);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(frame.echoes[0].tag, decoded.echoes[0].tag, 8);
    TEST_ASSERT_EQUAL_UINT8(64, decoded.entries[3].ceiling);
    TEST_ASSERT_EQUAL_UINT8(10, decoded.entries[3].sf);
    TEST_ASSERT_EQUAL_UINT8(124, decoded.entries[3].position);
}

void validates_envelope_counts_and_malformed_ack() {
    bf::Beacon frame;
    frame.n = frame.m = 32;
    frame.ackBack = 1;
    frame.e = 6;
    frame.bitmap = 63;
    for (uint8_t i = 0; i < frame.n; ++i) frame.entries[i].position = i;
    for (uint8_t i = 0; i < frame.e; ++i) frame.echoes[i].slot = i;
    uint8_t bytes[kRadioPacketLimit]{};
    const auto size = bf::encode(frame, bytes, sizeof(bytes));
    TEST_ASSERT_EQUAL_UINT(237, size + bf::kBeaconOverhead);
    TEST_ASSERT_EQUAL_UINT(0, bf::encode(frame, bytes, size - 1));
    bf::Beacon decoded;
    TEST_ASSERT_TRUE(bf::decode(bytes, size, decoded));
    TEST_ASSERT_FALSE(bf::decode(bytes, size - 1, decoded));
    TEST_ASSERT_FALSE(bf::decode(bytes, size + 1, decoded));
    bytes[4] = 33;
    TEST_ASSERT_FALSE(bf::decode(bytes, size, decoded));
    bytes[4] = 32;
    bytes[5] = 0;
    TEST_ASSERT_FALSE(bf::decode(bytes, size, decoded));
    bytes[5] = 1;
    bytes[6] = 33;
    TEST_ASSERT_FALSE(bf::decode(bytes, size, decoded));
    frame.e = 7;
    TEST_ASSERT_FALSE(bf::valid(frame));
    frame.e = 6;
    frame.bitmap = 31;
    TEST_ASSERT_FALSE(bf::valid(frame));
    frame.bitmap = 63;
    frame.echoes[5].slot = 4;
    TEST_ASSERT_FALSE(bf::valid(frame));
    frame.echoes[5].slot = 5;
    frame.entries[31].position = 30;
    TEST_ASSERT_FALSE(bf::valid(frame));
    frame = bf::Beacon{};
    frame.ackBack = 1;
    frame.m = 1;
    frame.bitmap = 2;
    TEST_ASSERT_FALSE(bf::valid(frame));
    frame = bf::Beacon{};
    TEST_ASSERT_EQUAL_UINT(115 - bf::kBeaconOverhead, bf::encode(frame, bytes, sizeof(bytes)));
}

void rejects_a_period_off_the_frame_grid() {
    uint8_t bytes[bf::kFixedBodyBytes]{};
    put32(bytes, bf::kAdaptivePeriodUs + 1);
    bf::Beacon frame;
    TEST_ASSERT_FALSE(bf::decode(bytes, sizeof(bytes), frame));
}

void calendar_equals_reserved_parts_for_all_data_sfs() {
    for (uint8_t sf = 7; sf <= 10; ++sf) {
        for (uint8_t ceiling = 1; ceiling <= 64; ++ceiling) {
            const auto air = bf::beaconAir(3, 9, 2);
            const auto data = multiclient::airAtSf(49 + ceiling, sf);
            const auto slot = bf::slotUs({0, sf, ceiling});
            TEST_ASSERT_EQUAL_UINT32(data + multiclient::kLaunchUs + secure::cryptoTxBudgetUs +
                bf::kSinkBudgetUs + multiclient::kRetuneLeadUs, slot);
            TEST_ASSERT_EQUAL_UINT32(multiclient::kBeaconLaunchUs + air + secure::verificationBudgetUs +
                multiclient::kRadioGuardUs / 2 + 3 * slot +
                bf::kTailUs + multiclient::kBeaconSealLeadUs,
                bf::calendarUs(air, 3 * slot));
        }
    }
}

void counters_wrap_without_losing_due_or_record_delta() {
    const uint32_t start = UINT32_MAX - 1;
    ds::Client client;
    ds::poll(client, start, UINT16_MAX, true, true, 2);
    TEST_ASSERT_FALSE(client.due(UINT32_MAX));
    TEST_ASSERT_TRUE(client.due(0));
    TEST_ASSERT_TRUE(bf::later(0, UINT32_MAX));
    TEST_ASSERT_FALSE(bf::later(UINT32_MAX, 0));
    TEST_ASSERT_EQUAL_UINT32(UINT32_MAX, uint32_t(0) - uint8_t(1));
    ds::sample(client, start, UINT16_MAX, false);
    ds::sample(client, 0, 1, true);
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.75f * ds::kPriorRate + 0.25f, client.rate);
    TEST_ASSERT_EQUAL_UINT16(2, ds::priority(client, 1, 1, 2, true).waited);
    TEST_ASSERT_EQUAL_UINT8(1, ds::hint(0, 1));
    TEST_ASSERT_EQUAL_UINT8(2, ds::hint(0, bf::kAdaptivePeriodUs + 1));
    TEST_ASSERT_EQUAL_UINT8(255, ds::hint(0, uint64_t(bf::kAdaptivePeriodUs) * 300));
}

void hint_for_an_already_due_sample_is_one() {
    TEST_ASSERT_EQUAL_UINT8(1, ds::hint(1000, 1000));
    TEST_ASSERT_EQUAL_UINT8(1, ds::hint(1000, 999));
}

void probe_cadence_survives_the_unanswered_counter_wrap() {
    ds::Client client;
    ds::Link link;
    link.heard = true;
    link.sf = 7;
    for (uint16_t frame = 1; frame <= 270; ++frame) {
        ds::poll(client, frame, frame, false, true, 0);
        if (frame < 250) continue;
        TEST_ASSERT_TRUE(client.silent());
        TEST_ASSERT_EQUAL_UINT8(frame % 2, client.unanswered % 2);
        TEST_ASSERT_EQUAL_UINT8(frame % 3 == 2 ? 10 : 7, ds::linkSf(link, client));
    }
    ds::poll(client, 271, 271, true, true, 1);
    TEST_ASSERT_EQUAL_UINT8(0, client.unanswered);
    TEST_ASSERT_FALSE(client.silent());
}

void pacing_with_packet_admission_obeys_the_rolling_limit() {
    constexpr uint64_t window = 3600ull * 1000000;
    constexpr uint32_t limit = 36000000, reserve = 2000000;
    AirtimeAccountant air;
    air.configure({{window, limit}, {}}, 0);
    ds::Pacer pacer;
    unsigned sent = 0;
    uint64_t last = 0, minGap = 0;
    for (uint64_t frame = 0; frame < 24 * 240; ++frame) {
        const auto now = frame * bf::kAdaptivePeriodUs;
        const auto tx = frame % 2 ? bf::beaconAir(32, 32, 6) : bf::beaconAir(1, 0, 0);
        if (!pacer.ready(frame) || !air.admit(now, tx + reserve)) continue;
        TEST_ASSERT_TRUE(frame - last >= minGap);
        air.settle(now + tx, tx);
        TEST_ASSERT_TRUE(air.usedUs(0, now + tx) <= limit);
        pacer.sent(frame, tx, window, limit, reserve);
        minGap = (tx * window - 1) / ((limit - reserve) * uint64_t(bf::kAdaptivePeriodUs)) + 1;
        last = frame;
        ++sent;
    }
    TEST_ASSERT_GREATER_THAN_UINT(400, sent);
}

void ranks_no_client_all_silent_all_due_and_one_client() {
    ds::order(nullptr, 0, 9, 8, 6, true, nullptr);
    ds::Client clients[3];
    uint8_t order[3]{};
    ds::order(clients, 1, 9, 8, 6, true, order);
    TEST_ASSERT_EQUAL_UINT8(0, order[0]);
    for (auto& client : clients) {
        client.unanswered = 3;
        client.missed = 2;
        client.lastTurn = 4;
    }
    clients[1].lastPoll = 120;
    clients[0].lastPoll = 195;
    clients[2].lastPoll = 195;
    ds::order(clients, 3, 200, 8, 6, true, order);
    TEST_ASSERT_EQUAL_UINT8(1, order[0]);
    for (uint8_t i = 0; i < 3; ++i) {
        ds::poll(clients[i], 200, 8, true, true, 2);
        ds::sample(clients[i], 190 - i, i, false);
    }
    ds::order(clients, 3, 202, 9, 6, true, order);
    TEST_ASSERT_EQUAL_UINT8(2, order[0]);
    clients[0].lastTurn = 1;
    ds::order(clients, 3, 202, 9, 6, true, order);
    TEST_ASSERT_EQUAL_UINT8(0, order[0]);
}

void ranks_tied_silent_probes_by_oldest_turn() {
    ds::Client clients[2];
    for (auto& client : clients) {
        client.unanswered = 2;
        client.missed = 2;
    }
    clients[0].lastTurn = 8;
    clients[1].lastTurn = 7;
    uint8_t order[2]{};
    ds::order(clients, 2, 10, 10, 4, true, order);
    TEST_ASSERT_EQUAL_UINT8(1, order[0]);
}

void far_hint_uses_the_learned_rate() {
    ds::Client client;
    ds::poll(client, 1, 1, true, true, 254);
    TEST_ASSERT_TRUE(client.knownDue());
    ds::poll(client, 2, 2, true, true, ds::kFarHint);
    TEST_ASSERT_FALSE(client.knownDue());
    client.rate = 1.0f / 480;
    ds::poll(client, 257, 3, false, true, 0);
    TEST_ASSERT_EQUAL_UINT8(0, client.duePolls);
}

void link_recovers_after_a_sustained_snr_drop() {
    ds::Link link;
    for (unsigned i = 0; i < 200; ++i)
        ds::linkAnswer(link, -5.0f, 7, 0, true, false);
    TEST_ASSERT_EQUAL_FLOAT(-4.0f, link.bias);
    TEST_ASSERT_EQUAL_UINT8(7, link.sf);

    // SF7 and SF8 miss after the drop. SF9 supplies an SNR measurement.
    for (unsigned i = 0; i < 20; ++i)
        ds::linkAnswer(link, -12.0f, 9, 4, true, false);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT8(8, link.sf);
}

// Polls a due Client whose receiver needs `error` dB more than the rule assumes.
// Every `drop`-th poll is lost at any SF.
unsigned lossesOfPolls(ds::Link& link, ds::Client& client, uint32_t& frame, float snr, float error, unsigned polls,
                       const ds::LinkParams& rule = ds::kLink, unsigned drop = 0, bool spare = false) {
    unsigned losses = 0;
    while (polls--) {
        const auto sf = ds::linkSf(link, client, rule);
        ++frame;
        const bool answered = snr >= rule.required[sf - phy::dataSf] + error && (!drop || frame % drop);
        if (answered) ds::linkAnswer(link, snr, sf, client.duePolls, client.answered(), spare, rule);
        else ++losses;
        ds::poll(client, frame, uint16_t(frame), answered, true, answered ? 1 : 0);
    }
    return losses;
}

// The rule of the firmware.
constexpr ds::LinkParams weighedRule() { return adaptive_lora::span_schedule::kLink; }

void random_loss_does_not_raise_the_sf_of_a_good_link() {
    // 6 dB of margin at SF7 and one poll in five lost at any SF, in a table with spare time.
    ds::Link link;
    ds::Client client;
    uint32_t frame = 0;
    unsigned raised = 0;
    for (unsigned i = 0; i < 400; ++i) {
        lossesOfPolls(link, client, frame, -1.5f, 0, 1, weighedRule(), 5, true);
        raised += link.sf != 7;
    }
    TEST_ASSERT_EQUAL_UINT(0, raised);
    TEST_ASSERT_LESS_THAN_FLOAT(1.0f, link.bias);
}

void only_spare_time_pays_for_a_margin() {
    ds::Link full, spare;
    ds::linkAnswer(full, -6.5f, 7, 0, true, false, weighedRule());
    ds::linkAnswer(spare, -6.5f, 7, 0, true, true, weighedRule());
    TEST_ASSERT_EQUAL_UINT8(7, full.sf);
    TEST_ASSERT_EQUAL_UINT8(8, spare.sf);
}

void weighed_steps_still_correct_wrong_thresholds() {
    for (const float error : {0.0f, 1.5f, 3.0f, 4.0f}) {
        for (float snr = -14.9f + error; snr < -5.0f; snr += 0.25f) {
            ds::Link link;
            ds::Client client;
            uint32_t frame = 0;
            lossesOfPolls(link, client, frame, 5.0f, error, 400, weighedRule());
            TEST_ASSERT_EQUAL_UINT8(7, link.sf);
            lossesOfPolls(link, client, frame, snr, error, 600, weighedRule());
            TEST_ASSERT_LESS_OR_EQUAL_UINT(120, lossesOfPolls(link, client, frame, snr, error, 300, weighedRule()));
        }
    }
}

void link_recovers_from_a_drop_with_wrong_thresholds() {
    for (const float error : {-4.0f, 0.0f, 1.0f, 2.0f, 4.0f}) {
        for (float snr = -14.9f + error; snr < -5.0f; snr += 0.25f) {
            ds::Link link;
            ds::Client client;
            uint32_t frame = 0;
            lossesOfPolls(link, client, frame, 5.0f, error, 400);
            TEST_ASSERT_EQUAL_UINT8(7, link.sf);
            lossesOfPolls(link, client, frame, snr, error, 600);
            // The steps of a full frame settle at one loss in three polls.
            TEST_ASSERT_LESS_OR_EQUAL_UINT(120, lossesOfPolls(link, client, frame, snr, error, 300));
        }
    }
}

}  // namespace

int main() {
    UNITY_BEGIN();
    RUN_TEST(round_trip_keeps_current_slots_and_previous_ack_separate);
    RUN_TEST(validates_envelope_counts_and_malformed_ack);
    RUN_TEST(rejects_a_period_off_the_frame_grid);
    RUN_TEST(calendar_equals_reserved_parts_for_all_data_sfs);
    RUN_TEST(counters_wrap_without_losing_due_or_record_delta);
    RUN_TEST(hint_for_an_already_due_sample_is_one);
    RUN_TEST(probe_cadence_survives_the_unanswered_counter_wrap);
    RUN_TEST(pacing_with_packet_admission_obeys_the_rolling_limit);
    RUN_TEST(ranks_no_client_all_silent_all_due_and_one_client);
    RUN_TEST(ranks_tied_silent_probes_by_oldest_turn);
    RUN_TEST(far_hint_uses_the_learned_rate);
    RUN_TEST(link_recovers_after_a_sustained_snr_drop);
    RUN_TEST(link_recovers_from_a_drop_with_wrong_thresholds);
    RUN_TEST(random_loss_does_not_raise_the_sf_of_a_good_link);
    RUN_TEST(only_spare_time_pays_for_a_margin);
    RUN_TEST(weighed_steps_still_correct_wrong_thresholds);
    return UNITY_END();
}
