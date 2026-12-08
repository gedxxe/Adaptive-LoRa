// SPDX-License-Identifier: GPL-3.0-only
#include <Arduino.h>
#include <unity.h>
#include <algorithm>
#include <cmath>
#include <vector>
#include "research_roster.h"
#include "app/firmware_runtime.h"
#include "app/multiclient_link.h"
#include "common/diagnostics/oled_status_display.h"
#include "common/radio/radio_driver.h"
#include "common/radio/sx1262_hardware.h"
#include "../support/fake_config_storage.h"
#include "../support/fake_radio_hardware.h"
#include "../support/fake_radio_transport.h"
#include "../support/soak_network.h"

using namespace adaptive_lora;
using namespace adaptive_lora::multiclient;
using namespace adaptive_lora::test;

namespace {
uint32_t identity = 0;
uint32_t boot(uint32_t) { return ++identity; }

DeviceConfig config(uint16_t id) {
    DeviceConfig device;
    device.role = id == 1 ? DeviceRole::GATEWAY : DeviceRole::CLIENT;
    device.nodeId = id;
    return device;
}

Roster roster(uint8_t count, uint8_t ceiling = kMaxData) {
    Roster result{kAdaptivePeriodUs, count, {}};
    for (uint8_t i = 0; i < count; ++i) result.nodes[i] = {uint16_t(i + 2), ceiling};
    return result;
}

struct Peer {
    FakeRadioTransport radio;
    SerialLogger log;
    PayloadPort payload;
    MulticlientLink link;

    Peer(uint16_t id, Roster schedule = {}, PayloadPort::Receiver callback = nullptr, void* context = nullptr,
         bool adaptDataSf = true, AdrRule rule = AdrRule::LEGACY)
        : payload(callback, context), link(config(id), radio, log, payload, boot, schedule, adaptDataSf, rule) {
        log.begin(config(id));
    }
};

struct Tx {
    MessageType type;
    uint8_t sender;
    uint8_t sf;
    uint32_t frame;
    uint16_t round;
};

struct Network {
    unsigned delivered[kMaxClients]{};
    uint8_t minDataSf[kMaxClients]{};
    float snr[kMaxClients]{};
    float rssi[kMaxClients]{};
    float requestSnr[kMaxClients]{};
    bool hasRequestSnr = false;
    uint8_t count;
    Peer gateway;
    Peer clients[kMaxClients]{{2}, {3}, {4}, {5}, {6}, {7}, {8}, {9}};
    std::vector<Tx> tx;
    uint64_t now = 0;
    uint64_t txEnd = 0;
    int sender = -1;
    uint16_t listening = 0;
    uint8_t txSf = 0;
    Frame frame;
    bool dropGrant = false;
    bool dropFirstAck = false;
    bool dropAllAck = false;
    bool dropControl = false;
    bool dropFirstData = false;
    bool failDataLaunch = false;
    bool loseFinalTxDone = false;
    bool failPrimaryRx = false;
    uint32_t lastPrimaryFaultFrame = 0;
    bool stallFirstRx = false;
    unsigned skipGrants = 0;  // Frames in which the Gateway sleeps through its Grant slot after a Request.
    uint64_t resumeGateway = 0;
    bool outage = false;

    explicit Network(uint8_t n, uint8_t rosterCount = 0, uint8_t ceiling = kMaxData, bool adaptDataSf = true,
                     AdrRule rule = AdrRule::LEGACY)
        : count(n), gateway(1, roster(rosterCount ? rosterCount : n, ceiling), accept, this, adaptDataSf, rule) {
        std::fill_n(rssi, kMaxClients, -95.0f);
        // A Gateway session listens for one period before its first Beacon.
        const uint64_t first = gateway.link.telemetry().periodUs + kSlotGuardUs;
        for (; now < first; now += 1000) tick();
    }
    static bool accept(void* context, const PayloadDelivery& data) {
        auto& n = *static_cast<Network*>(context);
        ++n.delivered[data.source - 2];
        TEST_ASSERT_EQUAL_UINT16(uint16_t(data.frame), data.sequence);
        TEST_ASSERT_TRUE(data.size == 8 || data.size == 16 || data.size == 32 || data.size == 64);
        return true;
    }
    Peer& peer(uint8_t i) { return i ? clients[i - 1] : gateway; }

    void tick() {
        RadioEvent events[kMaxClients + 1];
        if (sender >= 0 && now >= txEnd) {
            auto& radio = peer(sender).radio;
            events[sender] = radio.completeTx();
            events[sender].hasCompletionTime = true;
            events[sender].completionUs = txEnd;
            if (loseFinalTxDone && sender == 0 && frame.type == MessageType::ACK_BITMAP &&
                frame.sequence == kAttempts - 1)
                events[sender] = radio.error(RadioEventType::ERROR, -910);
            for (uint8_t i = 0; i <= count; ++i) {
                if (!(listening & (1u << i)) || !peer(i).radio.receiving() || peer(i).radio.sf != txSf) continue;
                if (frame.destinationId != kGroup && frame.destinationId != i + 1) continue;
                if (outage && (i == 1 || sender == 1)) continue;
                if (failPrimaryRx && i == 0 && sender == 1 && frame.type == MessageType::DATA &&
                    lastPrimaryFaultFrame != frame.frameId) {
                    lastPrimaryFaultFrame = frame.frameId;
                    events[i] = gateway.radio.error(RadioEventType::ERROR, -910);
                    events[i].hasCompletionTime = true;
                    events[i].completionUs = txEnd;
                    continue;
                }
                if (sender > 0 && frame.type == MessageType::DATA && txSf < minDataSf[sender - 1])
                    continue;
                if (i == 1 && ((dropControl && frame.type != MessageType::DATA) ||
                    (dropGrant && frame.type == MessageType::SLOT_GRANT) ||
                    (frame.type == MessageType::ACK_BITMAP &&
                     (dropAllAck || (dropFirstAck && frame.sequence == 0))))) continue;
                events[i] = peer(i).radio.deliver(radio.lastTx);
                events[i].hasCompletionTime = true;
                events[i].completionUs = txEnd;
                if (i == 0 && frame.type == MessageType::DATA) {
                    events[i].metrics = true;
                    events[i].rssi = rssi[sender - 1];
                    events[i].snr = snr[sender - 1];
                }
                if (i == 0 && frame.type == MessageType::PAYLOAD_REQUEST) {
                    const auto floor = minDataSf[sender - 1];
                    constexpr float fixtureSnr[] = {-2, -9, -11, -13};
                    events[i].metrics = true;
                    events[i].snr = hasRequestSnr ? requestSnr[sender - 1] :
                        fixtureSnr[floor > kBaseSf ? floor - kBaseSf : 0];
                }
            }
            sender = -1;
        }
        host_clock::set(now);
        if (failDataLaunch && events[1].type == RadioEventType::RX_DONE &&
            (frame.type == MessageType::SLOT_GRANT ||
             (frame.type == MessageType::ACK_BITMAP && frame.sequence + 1 < kAttempts)))
            clients[0].radio.failNextTx = true;
        for (uint8_t i = 0; i <= count; ++i) {
            if (i == 0 && now < resumeGateway) continue;
            peer(i).link.update(now, events[i]);
        }
        if (stallFirstRx && events[0].type == RadioEventType::TX_DONE &&
            frame.type == MessageType::SLOT_GRANT) {
            // Grant completion was serviced. Sleep across the first RX retune and DATA.
            resumeGateway = txEnd + kSlotGuardUs + dataAir(8, kBaseSf);
        }
        if (skipGrants && events[0].type == RadioEventType::RX_DONE &&
            frame.type == MessageType::PAYLOAD_REQUEST) {
            // The Gateway validated the Request. Sleep past the Grant launch window.
            --skipGrants;
            resumeGateway = now + 2 * kSlotGuardUs + kControlLaunchUs + kRetuneLeadUs;
        }
        for (uint8_t i = 0; i <= count; ++i) {
            auto& p = peer(i);
            TEST_ASSERT_EQUAL_UINT(0, p.radio.contractViolations);
            if (p.radio.transmitting() && int(i) != sender) {
                TEST_ASSERT_EQUAL_INT_MESSAGE(-1, sender, "Two transmissions overlap on the single-radio calendar");
                sender = i;
                txSf = p.radio.sf;
                const auto& bytes = p.radio.lastTx;
                const auto dest = get16(bytes.bytes + 10);
                TEST_ASSERT_EQUAL_INT(int(CodecResult::OK), int(decode(bytes.bytes, bytes.length, 1, dest, frame)));
                txEnd = now + airAtSf(bytes.length, txSf);
                listening = 0;
                for (uint8_t j = 0; j <= count; ++j)
                    if (peer(j).radio.receiving() && peer(j).radio.sf == txSf) listening |= 1u << j;
                if (frame.type != MessageType::DATA) TEST_ASSERT_EQUAL_UINT8(kControlSf, txSf);
                tx.push_back({frame.type, i, txSf, frame.frameId, frame.sequence});
                if (dropFirstData && i == 1 && frame.type == MessageType::DATA) {
                    listening &= ~1u;
                    dropFirstData = false;
                }
            }
            // Native endpoints share one writable fake Serial. Keep complete lines together.
            while (!p.log.empty()) p.log.drain();
        }
    }
    void rounds(unsigned n, uint8_t size = 8) {
        const uint8_t payload[kMaxData]{};
        for (unsigned frameIndex = 0; frameIndex < n; ++frameIndex) {
            for (uint8_t i = 0; i < count; ++i)
                if (!clients[i].payload.pending())
                    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(clients[i].payload.submit(payload, size)));
            const auto stop = now + kAdaptivePeriodUs;
            for (; now < stop; now += 1000) tick();
        }
    }
    bool sent(uint8_t client, uint8_t sf) const {
        for (const auto& packet : tx)
            if (packet.type == MessageType::DATA && packet.sender == client && packet.sf == sf) return true;
        return false;
    }
};

void adr_classifies_only_eligible_reports() {
    TEST_ASSERT_EQUAL_INT(int(AdrOutcome::ABSENT), int(classifyAdr(false, true, false, false)));
    TEST_ASSERT_EQUAL_INT(int(AdrOutcome::OK_FIRST), int(classifyAdr(true, true, true, false)));
    TEST_ASSERT_EQUAL_INT(int(AdrOutcome::RESCUED_SAME_SF), int(classifyAdr(true, true, true, true)));
    TEST_ASSERT_EQUAL_INT(int(AdrOutcome::LOST_ALL), int(classifyAdr(true, true, false, false)));
    TEST_ASSERT_EQUAL_INT(int(AdrOutcome::EXCLUDED), int(classifyAdr(true, false, false, false)));
}

void adr_ewma_holds_missing_samples_and_prefers_request_snr() {
    const auto rule = AdrRule::MARGIN_EWMA;
    AdrEstimate estimate;
    estimate.update(rule, kAdrMissingSnr, kAdrParams);
    TEST_ASSERT_FALSE(estimate.ready);
    estimate.update(rule, 2, kAdrParams);
    estimate.update(rule, 6, kAdrParams);
    estimate.update(rule, kAdrMissingSnr, kAdrParams);
    TEST_ASSERT_EQUAL_FLOAT(3, estimate.level);
    TEST_ASSERT_EQUAL_FLOAT(3.75f, estimate.variance);
    TEST_ASSERT_EQUAL_FLOAT(0, estimate.slope);
    AdrParams params = kAdrParams;
    params.dataOffsetDb[0] = 4;
    AdrState state;
    reviewAdr(state, rule, 7, 1, {AdrOutcome::OK_FIRST, -5, 9}, params);
    TEST_ASSERT_EQUAL_FLOAT(-5, state.estimate.level);
    reviewAdr(state, rule, 7, 2, {AdrOutcome::OK_FIRST, kAdrMissingSnr, -1}, params);
    TEST_ASSERT_EQUAL_FLOAT(-5, state.estimate.level);
    TEST_ASSERT_EQUAL_FLOAT(6.5f - std::sqrt(0.75f), state.estimate.margin(rule, 7, params));
}

void adr_kalman_converges_and_predicts_missing_samples() {
    const auto rule = AdrRule::MARGIN_KALMAN;
    AdrEstimate estimate;
    estimate.update(rule, kAdrMissingSnr, kAdrParams);
    TEST_ASSERT_FALSE(estimate.ready);
    for (unsigned i = 0; i < 40; ++i) estimate.update(rule, -12 + 0.25f * i, kAdrParams);
    TEST_ASSERT_FLOAT_WITHIN(0.05f, -2.25f, estimate.level);
    TEST_ASSERT_FLOAT_WITHIN(0.02f, 0.25f, estimate.slope);
    const float oldSigma = estimate.sigma(rule, kAdrParams);
    estimate.update(rule, kAdrMissingSnr, kAdrParams);
    TEST_ASSERT_FLOAT_WITHIN(0.05f, -2.0f, estimate.level);
    TEST_ASSERT_TRUE(estimate.sigma(rule, kAdrParams) > oldSigma);
}

void adr_margin_gates_weak_and_unconfirmed_loss() {
    for (auto rule : {AdrRule::MARGIN_EWMA, AdrRule::MARGIN_KALMAN}) {
        AdrState healthy;
        for (unsigned i = 0; i < 10; ++i) {
            for (auto outcome : {AdrOutcome::RESCUED_SAME_SF, AdrOutcome::LOST_ALL, AdrOutcome::OK_FIRST}) {
                TEST_ASSERT_EQUAL_INT(int(AdrDecision::HOLD), int(reviewAdr(healthy, rule, 7, i + 1, {outcome, -2}).decision));
            }
        }
        TEST_ASSERT_EQUAL_UINT8(7, healthy.desired);

        AdrState blocked;
        for (unsigned i = 1; i <= 20; ++i) reviewAdr(blocked, rule, 7, i, {AdrOutcome::OK_FIRST, -2});
        TEST_ASSERT_EQUAL_INT(int(AdrDecision::HOLD), int(reviewAdr(blocked, rule, 7, 21, {AdrOutcome::LOST_ALL, -16}).decision));
        const auto fade = reviewAdr(blocked, rule, 7, 22, {AdrOutcome::LOST_ALL, -16});
        TEST_ASSERT_EQUAL_INT(int(AdrDecision::UP), int(fade.decision));
        TEST_ASSERT_TRUE(fade.decisionScore >= kAdrParams.upScore);
        TEST_ASSERT_EQUAL_UINT8(8, blocked.desired);

        AdrState unknown;
        for (unsigned i = 1; i < kAdrParams.legacyMisses; ++i) {
            const float snr = i % 2 ? -2.0f : kAdrMissingSnr;
            const auto result = reviewAdr(unknown, rule, 7, i, {AdrOutcome::LOST_ALL, snr});
            TEST_ASSERT_EQUAL_INT(int(AdrDecision::HOLD), int(result.decision));
            TEST_ASSERT_EQUAL_STRING("loss_unconfirmed", result.action);
        }
        TEST_ASSERT_EQUAL_UINT8(7, unknown.desired);
        TEST_ASSERT_EQUAL_FLOAT(0, unknown.score);
    }
}

void adr_ignores_absence_and_keeps_estimate_across_an_sf_change() {
    for (auto rule : {AdrRule::MARGIN_EWMA, AdrRule::MARGIN_KALMAN}) {
        AdrState state;
        reviewAdr(state, rule, 7, 1, {AdrOutcome::LOST_ALL, -12});
        const auto before = state.estimate;
        for (auto outcome : {AdrOutcome::ABSENT, AdrOutcome::EXCLUDED})
            reviewAdr(state, rule, 7, 2, {outcome, -30});
        TEST_ASSERT_EQUAL_FLOAT(before.level, state.estimate.level);
        TEST_ASSERT_EQUAL_FLOAT(before.variance, state.estimate.variance);
        TEST_ASSERT_EQUAL_FLOAT(kAdrParams.lostWeight, state.score);
        state.desired = 8;
        reviewAdr(state, rule, 8, 3, {AdrOutcome::OK_FIRST});
        TEST_ASSERT_TRUE(state.estimate.ready);
        TEST_ASSERT_EQUAL_FLOAT(before.level, state.estimate.level);
        TEST_ASSERT_EQUAL_FLOAT(0, state.score);
    }
}

void adr_hysteresis_waits_for_good_margin_and_keeps_probe_rollback() {
    for (auto rule : {AdrRule::MARGIN_EWMA, AdrRule::MARGIN_KALMAN}) {
        AdrState state;
        state.desired = state.reservedSf = state.acknowledgedSf = 8;
        for (unsigned i = 0; i < 20; ++i)
            TEST_ASSERT_NOT_EQUAL(int(AdrDecision::DOWN), int(reviewAdr(state, rule, 8, i + 1,
                {AdrOutcome::OK_FIRST, i % 2 ? -5.3f : -5.7f}).decision));
        TEST_ASSERT_EQUAL_UINT8(8, state.desired);
        for (unsigned i = 0; i < 20 && state.desired == 8; ++i)
            reviewAdr(state, rule, 8, 21 + i, {AdrOutcome::OK_FIRST, 0});
        TEST_ASSERT_EQUAL_UINT8(7, state.desired);
        TEST_ASSERT_EQUAL_UINT8(8, state.reservedSf);
        TEST_ASSERT_EQUAL_INT(int(AdrDecision::ROLLBACK),
                              int(reviewAdr(state, rule, 7, state.probeStartedFrame + 1,
                                            {AdrOutcome::RESCUED_SAME_SF, 0}).decision));
        TEST_ASSERT_EQUAL_UINT8(8, state.desired);
        TEST_ASSERT_EQUAL_UINT8(kAdrParams.rollbackHold, state.hold);
    }
}

void adr_probe_expires_independently_of_success_and_observation_counts() {
    AdrParams params = kAdrParams;
    params.probeReceiptLimit = 8;
    TEST_ASSERT_TRUE(validAdrParams(params));
    AdrState trial;
    trial.probeStartedFrame = 10;
    trial.desired = 7;
    trial.reservedSf = trial.probeReturn = trial.acknowledgedSf = 8;
    auto unobserved = trial;
    for (uint32_t frame = 11; frame < 18; ++frame)
        TEST_ASSERT_EQUAL_INT(int(AdrDecision::HOLD), int(reviewAdr(trial, AdrRule::MARGIN_EWMA, 7, frame,
            {AdrOutcome::OK_FIRST, 0}, params).decision));
    TEST_ASSERT_EQUAL_UINT8(6, trial.consecutiveFirst);
    TEST_ASSERT_EQUAL_STRING("probe_no_receipt", reviewAdr(trial, AdrRule::MARGIN_EWMA, 7, 18,
        {AdrOutcome::OK_FIRST, 0}, params).action);
    TEST_ASSERT_EQUAL_UINT8(8, trial.desired);
    TEST_ASSERT_FALSE(expireAdrProbe(unobserved, 18, params));
    TEST_ASSERT_TRUE(expireAdrProbe(unobserved, 19, params));
    TEST_ASSERT_EQUAL_UINT8(8, unobserved.desired);
    TEST_ASSERT_EQUAL_UINT8(0, unobserved.probeReturn);
    TEST_ASSERT_EQUAL_UINT8(params.rollbackHold, unobserved.hold);
}

void adr_rejects_invalid_or_unreachable_tuning_values() {
    auto params = kAdrParams;
    params.upScore = params.lostWeight / (1 - params.decay);
    TEST_ASSERT_FALSE(validAdrParams(params));
    params = kAdrParams;
    params.probeReceiptLimit = params.confirmations - 1;
    TEST_ASSERT_FALSE(validAdrParams(params));
    params = kAdrParams;
    params.measurementVariance = 0;
    TEST_ASSERT_FALSE(validAdrParams(params));
    params = kAdrParams;
    params.dataOffsetDb[0] = kAdrMissingSnr;
    TEST_ASSERT_FALSE(validAdrParams(params));
}

void recovery_search_rolls_back_when_healthy_requests_lose_their_grants() {
    for (auto rule : {AdrRule::LEGACY, AdrRule::MARGIN_EWMA, AdrRule::MARGIN_KALMAN}) {
        Serial.output.clear();
        Network n(2, 8, kBenchPayloadBytes, true, rule);
        n.dropGrant = true;
        n.rounds(kAdrParams.legacyMisses - 1, kBenchPayloadBytes);
        TEST_ASSERT_FALSE(n.sent(1, 7));
        TEST_ASSERT_NOT_EQUAL(std::string::npos, Serial.output.find("adr=loss_unconfirmed"));
        TEST_ASSERT_EQUAL(std::string::npos, Serial.output.find("next_sf=8"));
        n.rounds(7 - (kAdrParams.legacyMisses - 1), kBenchPayloadBytes);
        TEST_ASSERT_NOT_EQUAL(std::string::npos, Serial.output.find("adr=recovery_probe"));
        TEST_ASSERT_NOT_EQUAL(std::string::npos, Serial.output.find("adr=recovery_failed"));
        TEST_ASSERT_FALSE(n.sent(1, 10));
        n.dropGrant = false;
        n.rounds(1, kBenchPayloadBytes);
        TEST_ASSERT_TRUE(n.sent(1, 7));
        TEST_ASSERT_EQUAL_UINT(1, n.delivered[0]);
        TEST_ASSERT_EQUAL_UINT(8, n.delivered[1]);
    }
}

void recovery_probe_respects_airtime_deadline_and_cooldown() {
    const auto rule = AdrRule::LEGACY;
    const AdrObservation missing{AdrOutcome::LOST_ALL};
    AdrState state;
    const uint32_t denied = kAdrParams.legacyMisses + 1;
    for (uint32_t frame = 1; frame < denied; ++frame) reviewAdr(state, rule, 7, frame, missing);
    TEST_ASSERT_EQUAL_UINT8(8, state.desired);
    TEST_ASSERT_EQUAL_STRING("recovery_budget", reviewAdr(state, rule, 7, denied, missing).action);
    TEST_ASSERT_EQUAL_UINT8(7, state.desired);
    for (uint32_t frame = denied + 1; frame < denied + kAdrParams.probeReceiptLimit; ++frame) {
        reviewAdr(state, rule, 7, frame, missing);
        TEST_ASSERT_EQUAL_UINT8(7, state.desired);
    }
    const uint32_t start = denied + kAdrParams.probeReceiptLimit;
    TEST_ASSERT_EQUAL_STRING("recovery_probe", reviewAdr(state, rule, 7, start, missing).action);
    state.reservedSf = 8;
    TEST_ASSERT_FALSE(expireAdrProbe(state, start + kAdrParams.probeReceiptLimit));
    TEST_ASSERT_TRUE(expireAdrProbe(state, start + kAdrParams.probeReceiptLimit + 1));
    TEST_ASSERT_EQUAL_UINT8(7, state.desired);
    TEST_ASSERT_EQUAL_UINT8(7, state.reservedSf);
}

void recovery_requires_a_matching_delivery_from_the_current_trial() {
    AdrState state;
    const AdrObservation missing{AdrOutcome::LOST_ALL};
    const uint32_t start = kAdrParams.legacyMisses;
    for (uint32_t frame = 1; frame <= start; ++frame)
        reviewAdr(state, AdrRule::LEGACY, kBaseSf, frame, missing);
    state.deliveredSf = state.reservedSf = kBaseSf + 1;
    state.deliveredFrame = start - 1;
    TEST_ASSERT_FALSE(applyAdrReceipt(state, state.deliveredFrame));
    state.deliveredFrame = start + 1;
    TEST_ASSERT_FALSE(applyAdrReceipt(state, state.deliveredFrame + 1));
    TEST_ASSERT_TRUE(applyAdrReceipt(state, state.deliveredFrame));
    TEST_ASSERT_FALSE(expireAdrProbe(state, start + kAdrParams.probeReceiptLimit + 1));
    TEST_ASSERT_EQUAL_UINT8(kBaseSf + 1, state.reservedSf);
}

void two_clients_recover_when_request_margin_overestimates_data_reach() {
    for (auto rule : {AdrRule::LEGACY, AdrRule::MARGIN_EWMA, AdrRule::MARGIN_KALMAN}) {
        Serial.output.clear();
        Network n(2, 8, kBenchPayloadBytes, true, rule);
        n.rounds(3, kBenchPayloadBytes);
        n.hasRequestSnr = true;
        n.requestSnr[0] = -9;  // Weak for SF7, misleadingly adequate at SF8 and SF9.
        n.requestSnr[1] = -2;
        n.minDataSf[0] = 10;
        n.snr[0] = -13;  // A downshift would still fail at this location.
        n.rounds(11, kBenchPayloadBytes);
        TEST_ASSERT_TRUE(n.sent(1, 8));
        TEST_ASSERT_TRUE(n.sent(1, 9));
        TEST_ASSERT_EQUAL_UINT8(10, n.clients[0].link.telemetry().confirmedDataSf);
        TEST_ASSERT_EQUAL_UINT(14, n.delivered[1]);
        TEST_ASSERT_FALSE(n.sent(2, 8));
        if (rule == AdrRule::LEGACY) {
            const uint32_t deadlines[] = {6, 9, 10};
            for (uint8_t sf = 8; sf <= 10; ++sf) {
                const auto tx = std::find_if(n.tx.begin(), n.tx.end(), [sf](const Tx& packet) {
                    return packet.type == MessageType::DATA && packet.sender == 1 && packet.sf == sf;
                });
                TEST_ASSERT_TRUE(tx != n.tx.end());
                TEST_ASSERT_TRUE(tx->frame <= deadlines[sf - 8]);
            }
        }
    }
}

void recovery_search_cannot_displace_eight_client_reservations() {
    Network n(8, 8, kBenchPayloadBytes);
    n.minDataSf[0] = n.minDataSf[1] = 10;
    n.snr[0] = n.snr[1] = -13;
    n.rounds(10, kBenchPayloadBytes);
    TEST_ASSERT_EQUAL_UINT8(10, n.clients[0].link.telemetry().confirmedDataSf);
    TEST_ASSERT_EQUAL_UINT8(10, n.clients[1].link.telemetry().confirmedDataSf);
    const unsigned delivered0 = n.delivered[0], delivered1 = n.delivered[1];
    Serial.output.clear();
    n.hasRequestSnr = true;
    for (auto& snr : n.requestSnr) snr = -2;
    n.minDataSf[2] = 8;
    n.rounds(4, kBenchPayloadBytes);
    TEST_ASSERT_NOT_EQUAL(std::string::npos, Serial.output.find("adr=recovery_budget"));
    TEST_ASSERT_FALSE(n.sent(3, 8));
    TEST_ASSERT_EQUAL_UINT(delivered0 + 4, n.delivered[0]);
    TEST_ASSERT_EQUAL_UINT(delivered1 + 4, n.delivered[1]);
    for (uint8_t i = 3; i < 8; ++i) TEST_ASSERT_EQUAL_UINT(14, n.delivered[i]);
}

void failed_upshifts_release_airtime_for_a_recoverable_client() {
    Network n(kMaxClients, kMaxClients, kBenchPayloadBytes);
    n.hasRequestSnr = true;
    n.requestSnr[0] = n.requestSnr[1] = -18;
    n.minDataSf[0] = n.minDataSf[1] = phy::maxDataSf + 1;
    n.rounds(8, kBenchPayloadBytes);
    TEST_ASSERT_TRUE(n.sent(1, phy::maxDataSf));
    TEST_ASSERT_TRUE(n.sent(2, phy::maxDataSf));

    n.requestSnr[2] = -16;
    n.snr[2] = -13;
    n.minDataSf[2] = phy::maxDataSf;
    n.rounds(12, kBenchPayloadBytes);
    TEST_ASSERT_EQUAL_UINT8(phy::maxDataSf, n.clients[2].link.telemetry().confirmedDataSf);
    TEST_ASSERT_EQUAL_UINT(0, n.delivered[0]);
    TEST_ASSERT_EQUAL_UINT(0, n.delivered[1]);
    for (uint8_t i = 3; i < kMaxClients; ++i) {
        TEST_ASSERT_EQUAL_UINT(20, n.delivered[i]);
        TEST_ASSERT_FALSE(n.sent(i + 1, kBaseSf + 1));
    }
}

void low_rssi_with_good_delivery_does_not_force_a_higher_sf() {
    Network n(2, kMaxClients, kBenchPayloadBytes);
    n.hasRequestSnr = true;
    n.requestSnr[0] = -16;
    n.requestSnr[1] = 8;
    n.snr[0] = -13;
    n.snr[1] = 8;
    n.rssi[0] = -65;
    n.rssi[1] = -117;
    n.minDataSf[0] = phy::maxDataSf;
    n.rounds(12, kBenchPayloadBytes);
    TEST_ASSERT_EQUAL_UINT8(phy::maxDataSf, n.clients[0].link.telemetry().confirmedDataSf);
    TEST_ASSERT_EQUAL_UINT8(kBaseSf, n.clients[1].link.telemetry().confirmedDataSf);
    TEST_ASSERT_EQUAL_UINT(12, n.delivered[1]);
    TEST_ASSERT_FALSE(n.sent(2, kBaseSf + 1));
    TEST_ASSERT_NOT_EQUAL(std::string::npos, Serial.output.find("rssi_dbm=-117,snr_db=8"));
}

void gateway_margin_policy_uses_request_snr_and_logs_absent_roster_slots() {
    for (auto rule : {AdrRule::MARGIN_EWMA, AdrRule::MARGIN_KALMAN}) {
        Serial.output.clear();
        Network n(2, 8, kBenchPayloadBytes, true, rule);
        n.hasRequestSnr = true;
        n.requestSnr[0] = n.requestSnr[1] = -2;
        for (unsigned i = 0; i < 5; ++i) {
            n.dropFirstData = true;
            n.rounds(1, kBenchPayloadBytes);
        }
        TEST_ASSERT_FALSE(n.sent(1, 8));
        TEST_ASSERT_NOT_EQUAL(std::string::npos, Serial.output.find("class=RESCUED_SAME_SF,snr_req=-2"));
        TEST_ASSERT_NOT_EQUAL(std::string::npos, Serial.output.find("node_id=4,class=ABSENT,snr_req=N/A"));
        n.minDataSf[0] = 9;
        n.requestSnr[0] = -16;
        n.rounds(9, kBenchPayloadBytes);
        TEST_ASSERT_TRUE(n.sent(1, 9));
        TEST_ASSERT_FALSE(n.sent(2, 8));
        TEST_ASSERT_EQUAL_UINT(14, n.delivered[1]);
        TEST_ASSERT_NOT_EQUAL(std::string::npos, Serial.output.find("class=LOST_ALL,snr_req=-16,snr_data=N/A"));
        TEST_ASSERT_NOT_EQUAL(std::string::npos, Serial.output.find("decision=up,rule="));
        const std::string event = "event=V3_LINK_SAMPLE,";
        for (auto begin = Serial.output.find(event); begin != std::string::npos; begin = Serial.output.find(event, begin + 1)) {
            const auto end = Serial.output.find('\n', begin);
            TEST_ASSERT_TRUE(end != std::string::npos && end - begin <= 510);
            TEST_ASSERT_NOT_EQUAL(std::string::npos, Serial.output.substr(begin, end - begin).find("params_version=5"));
        }
    }
}

void mixed_profile_codec_and_budget() {
    const auto r = roster(8);
    Plan plan;
    plan.count = r.count;
    TEST_ASSERT_EQUAL_UINT32(164096, dataAir(64, 7));
    TEST_ASSERT_EQUAL_UINT32(297472, dataAir(64, 8));
    TEST_ASSERT_EQUAL_UINT32(533504, dataAir(64, 9));
    for (uint8_t i = 0; i < r.count; ++i) plan.slots[i] = {uint32_t(i + 1), 64, 7};
    TEST_ASSERT_TRUE(plan.matches(r));
    plan.slots[0] = {1, 8, 9};
    TEST_ASSERT_TRUE(plan.matches(r));
    TEST_ASSERT_EQUAL_UINT32(dataAir(8, 9) + 3 * dataAir(64, 7) + 4 * kSlotGuardUs, plan.retrySpan());
    Frame grant;
    grant.type = MessageType::SLOT_GRANT;
    grant.networkId = grant.sourceId = grant.bootId = grant.frameId = 1;
    grant.destinationId = kGroup;
    grant.scheduleVersion = kScheduleVersion;
    writePlan(grant, plan);
    uint8_t bytes[kMaxFrameSize]{};
    size_t length = 0;
    TEST_ASSERT_EQUAL_INT(int(CodecResult::OK), int(encode(grant, bytes, sizeof(bytes), length)));
    TEST_ASSERT_EQUAL_UINT8(5, bytes[2]);
    Frame decoded;
    TEST_ASSERT_EQUAL_INT(int(CodecResult::OK), int(decode(bytes, length, 1, 2, decoded)));
    Plan decodedPlan;
    TEST_ASSERT_TRUE(readPlan(decoded, decodedPlan));
    TEST_ASSERT_EQUAL_UINT8(9, decodedPlan.slots[0].sf);
    bytes[kHeaderSize + 6] = 10;
    TEST_ASSERT_EQUAL_INT(int(CodecResult::OK), int(decode(bytes, length, 1, 2, decoded)));
    bytes[kHeaderSize + 6] = 11;
    TEST_ASSERT_EQUAL_INT(int(CodecResult::PAYLOAD), int(decode(bytes, length, 1, 2, decoded)));
    bytes[2] = 4;
    TEST_ASSERT_EQUAL_INT(int(CodecResult::VERSION), int(decode(bytes, length, 1, 2, decoded)));
    for (auto& slot : plan.slots) slot = {1, 64, 9};
    TEST_ASSERT_FALSE(plan.matches(r));
}

void roaming_client_adapts_while_three_peers_deliver() {
    Network n(4, 8);
    n.rounds(3);
    TEST_ASSERT_EQUAL_UINT8(7, n.clients[0].link.telemetry().confirmedDataSf);
    n.minDataSf[0] = 9;
    n.rounds(7);
    TEST_ASSERT_TRUE(n.sent(1, 8));
    TEST_ASSERT_TRUE(n.sent(1, 9));
    TEST_ASSERT_EQUAL_UINT8(9, n.clients[0].link.telemetry().confirmedDataSf);
    TEST_ASSERT_NOT_EQUAL(std::string::npos, Serial.output.find("sf=9,outcome=first,app=accepted"));
    TEST_ASSERT_NOT_EQUAL(std::string::npos, Serial.output.find("next_sf=9,locked=1,adr=locked"));
    for (uint8_t i = 1; i < 4; ++i) {
        TEST_ASSERT_EQUAL_UINT(10, n.delivered[i]);
        TEST_ASSERT_FALSE(n.sent(i + 1, 8));
        TEST_ASSERT_FALSE(n.sent(i + 1, 9));
    }
    n.rounds(4);  // Strong SNR estimate alone does not prove a lower SF works.
    TEST_ASSERT_NOT_EQUAL(std::string::npos, Serial.output.find("adr=rollback"));
    n.minDataSf[0] = 7;
    n.rounds(20);
    TEST_ASSERT_EQUAL_UINT8(7, n.clients[0].link.telemetry().confirmedDataSf);
    for (uint8_t i = 1; i < 4; ++i) TEST_ASSERT_EQUAL_UINT(34, n.delivered[i]);
}

void missing_grant_ack_and_gateway_outage_leave_peers_safe() {
    Network n(2);
    n.rounds(1);
    n.dropGrant = true;
    n.rounds(1);
    TEST_ASSERT_EQUAL_UINT(1, n.delivered[0]);
    TEST_ASSERT_EQUAL_UINT(2, n.delivered[1]);
    n.dropGrant = false;
    n.dropFirstAck = true;
    n.rounds(1);
    TEST_ASSERT_EQUAL_UINT(2, n.delivered[0]);
    TEST_ASSERT_EQUAL_INT(int(PayloadResult::ACCEPTED), int(n.clients[0].payload.result()));
    for (const auto& packet : n.tx)
        if (packet.type == MessageType::DATA && packet.sender == 1)
            TEST_ASSERT_NOT_EQUAL(2u, packet.frame);
    n.outage = true;
    n.rounds(2);
    TEST_ASSERT_TRUE(n.clients[0].link.searchingForBeacon(n.now));
    TEST_ASSERT_EQUAL_UINT8(kControlSf, n.clients[0].radio.sf);
    n.outage = false;
    n.dropFirstAck = false;
    n.rounds(1);
    TEST_ASSERT_EQUAL_UINT(3, n.delivered[0]);
    TEST_ASSERT_EQUAL_UINT(6, n.delivered[1]);
}

void one_failed_retune_recovers_with_full_roster() {
    Network n(8);
    n.clients[0].radio.failNextRetune = true;
    n.rounds(2, 64);
    for (uint8_t i = 1; i < 8; ++i) TEST_ASSERT_EQUAL_UINT(2, n.delivered[i]);
    TEST_ASSERT_EQUAL_UINT(1, n.clients[0].link.telemetry().radioErrors);
    // The failure hits the retune for the first DATA slot. The retry 5 ms
    // later still falls inside the retune lead, so no frame is lost.
    TEST_ASSERT_EQUAL_UINT(2, n.delivered[0]);
    TEST_ASSERT_EQUAL_UINT8(7, n.clients[0].link.telemetry().confirmedDataSf);
}

void higher_sf_reservations_protect_two_existing_clients() {
    Network n(8);
    n.minDataSf[0] = n.minDataSf[1] = 9;
    n.snr[0] = n.snr[1] = -12;
    n.rounds(7, 64);
    TEST_ASSERT_EQUAL_UINT8(9, n.clients[0].link.telemetry().confirmedDataSf);
    TEST_ASSERT_EQUAL_UINT8(9, n.clients[1].link.telemetry().confirmedDataSf);
    const auto firstDelivered = n.delivered[0];
    const auto secondDelivered = n.delivered[1];
    n.minDataSf[2] = 9;
    n.rounds(6, 64);
    TEST_ASSERT_FALSE(n.sent(3, 9));
    TEST_ASSERT_EQUAL_UINT(firstDelivered + 6, n.delivered[0]);
    TEST_ASSERT_EQUAL_UINT(secondDelivered + 6, n.delivered[1]);
    TEST_ASSERT_NOT_EQUAL(std::string::npos, Serial.output.find("adr=recovery_budget"));
    for (uint8_t i = 3; i < 8; ++i) TEST_ASSERT_EQUAL_UINT(13, n.delivered[i]);
}

void stable_lock_requires_client_ack_receipt() {
    Network n(1);
    n.dropAllAck = true;
    n.rounds(4);
    TEST_ASSERT_EQUAL_UINT(4, n.delivered[0]);
    TEST_ASSERT_EQUAL_UINT8(0, n.clients[0].link.telemetry().confirmedDataSf);
    TEST_ASSERT_EQUAL(std::string::npos, Serial.output.find("locked=1"));
    n.dropAllAck = false;
    n.rounds(2);
    TEST_ASSERT_EQUAL_UINT8(7, n.clients[0].link.telemetry().confirmedDataSf);
    TEST_ASSERT_NOT_EQUAL(std::string::npos, Serial.output.find("next_sf=7,locked=1,adr=locked"));
}

void accepted_data_remains_observable_when_final_ack_completion_fails() {
    Network n(1);
    n.rounds(2);
    n.loseFinalTxDone = true;
    n.rounds(1);
    TEST_ASSERT_EQUAL_UINT(3, n.delivered[0]);
    TEST_ASSERT_EQUAL_INT(int(PayloadResult::ACCEPTED), int(n.clients[0].payload.result()));
    TEST_ASSERT_NOT_EQUAL(std::string::npos, Serial.output.find("sf=7,locked=0,adr=timing_invalid"));
    TEST_ASSERT_NOT_EQUAL(std::string::npos, Serial.output.find("timing=invalid,payload_bytes=8,rx_us="));
    TEST_ASSERT_EQUAL(std::string::npos, Serial.output.find("timing=invalid,payload_bytes=8,rx_us=N/A"));
    TEST_ASSERT_EQUAL(std::string::npos, Serial.output.find("locked=1"));

    n.loseFinalTxDone = false;
    n.rounds(1);
    TEST_ASSERT_NOT_EQUAL(std::string::npos, Serial.output.find("next_sf=7,locked=1,adr=locked"));
}

void observed_primary_loss_still_recovers_after_final_ack_faults() {
    const uint8_t populations[] = {2, kMaxClients};
    for (const auto count : populations) {
        Serial.output.clear();
        Network n(count, kMaxClients, kBenchPayloadBytes);
        n.loseFinalTxDone = true;
        n.hasRequestSnr = true;
        for (auto& snr : n.requestSnr) snr = -2;
        n.minDataSf[0] = phy::maxDataSf;
        n.rounds(8, kBenchPayloadBytes);
        TEST_ASSERT_EQUAL_UINT8(phy::maxDataSf, n.clients[0].link.telemetry().confirmedDataSf);
        for (uint8_t i = 1; i < count; ++i) {
            TEST_ASSERT_EQUAL_UINT(8, n.delivered[i]);
            TEST_ASSERT_FALSE(n.sent(i + 1, kBaseSf + 1));
        }
        TEST_ASSERT_NOT_EQUAL(std::string::npos, Serial.output.find("class=PRIMARY_MISS"));
        const auto delivered = n.delivered[0];
        n.rounds(kAdrParams.probeReceiptLimit + 1, kBenchPayloadBytes);
        TEST_ASSERT_EQUAL_UINT(delivered + kAdrParams.probeReceiptLimit + 1, n.delivered[0]);
    }
}

void primary_rx_fault_does_not_train_that_client_or_hide_peer_loss() {
    Network n(2, 8, kBenchPayloadBytes);
    n.failPrimaryRx = true;
    n.minDataSf[0] = n.minDataSf[1] = kBaseSf + 1;
    n.rounds(7, kBenchPayloadBytes);
    TEST_ASSERT_EQUAL_UINT8(kBaseSf + 1, n.clients[1].link.telemetry().confirmedDataSf);
    TEST_ASSERT_FALSE(n.sent(1, kBaseSf + 1));
    TEST_ASSERT_EQUAL_UINT(0, n.delivered[0]);
}

void intermittent_complete_misses_still_trigger_a_bounded_search() {
    Network n(2, 8, kBenchPayloadBytes);
    n.hasRequestSnr = true;
    n.requestSnr[0] = n.requestSnr[1] = -2;
    n.minDataSf[0] = kBaseSf + 1;
    n.rounds(1, kBenchPayloadBytes);
    n.minDataSf[0] = kBaseSf;
    n.rounds(1, kBenchPayloadBytes);
    n.minDataSf[0] = kBaseSf + 1;
    n.rounds(2, kBenchPayloadBytes);
    TEST_ASSERT_EQUAL_UINT8(kBaseSf + 1, n.clients[0].link.telemetry().confirmedDataSf);
    TEST_ASSERT_EQUAL_UINT(4, n.delivered[1]);
    TEST_ASSERT_FALSE(n.sent(2, kBaseSf + 1));
}

void reservation_matches_the_published_model() {
    // tools/model_multiclient.py computes these values from the published terms.
    Plan plan;
    plan.count = kMaxClients;
    for (uint8_t i = 0; i < plan.count; ++i) plan.slots[i] = {1, kBenchPayloadBytes, uint8_t(i < 5 ? 9 : 7)};
    TEST_ASSERT_EQUAL_UINT32(14905952, reservationUs(plan) + kAdaptiveTailUs);
    for (auto& slot : plan.slots) slot.sf = 9;
    TEST_ASSERT_EQUAL_UINT32(15722336, reservationUs(plan) + kAdaptiveTailUs);
}

void sf9_capacity_uses_the_production_calendar() {
    constexpr uint8_t nodeCounts[] = {4, 6, 8};
    constexpr uint8_t ceilings[] = {16, 24, 32, 64};
    constexpr uint8_t expected[][4] = {{4, 4, 4, 4}, {6, 6, 6, 3}, {8, 8, 5, 2}};
    for (unsigned row = 0; row < 3; ++row) {
        for (unsigned column = 0; column < 4; ++column) {
            const auto r = roster(nodeCounts[row], ceilings[column]);
            TEST_ASSERT_TRUE(r.valid(1));
            Plan plan;
            plan.count = r.count;
            for (uint8_t i = 0; i < plan.count; ++i) plan.slots[i] = {1, r.nodes[i].budget, 7};
            TEST_ASSERT_TRUE(plan.matches(r));
            uint8_t admitted = 0;
            for (uint8_t i = 0; i < plan.count; ++i) {
                plan.slots[i].sf = 9;
                if (!plan.matches(r)) break;
                ++admitted;
            }
            TEST_ASSERT_EQUAL_UINT8(expected[row][column], admitted);
        }
    }
}

void full_bench_roster_delivers_at_mixed_sf_with_32_byte_samples() {
    TEST_ASSERT_EQUAL_UINT8(32, kBenchPayloadBytes);
    Network n(kBenchRoster.count, kBenchRoster.count, kBenchPayloadBytes);
    for (uint8_t i = 0; i < n.count; ++i) {
        n.minDataSf[i] = i < 5 ? 9 : 7;
        n.snr[i] = i < 5 ? -9 : 6;
    }
    n.rounds(7, kBenchPayloadBytes);
    for (uint8_t i = 0; i < n.count; ++i) {
        TEST_ASSERT_EQUAL_UINT(i < 5 ? 4 : 7, n.delivered[i]);
        TEST_ASSERT_EQUAL_UINT8(n.minDataSf[i], n.clients[i].link.telemetry().confirmedDataSf);
    }
}

void bench_sf10_retries_keep_room_for_six_sf7_peers() {
    Network n(kBenchRoster.count, kBenchRoster.count, kBenchPayloadBytes);
    n.minDataSf[0] = n.minDataSf[1] = 10;
    n.snr[0] = n.snr[1] = -13;
    n.rounds(12, kBenchPayloadBytes);
    TEST_ASSERT_EQUAL_UINT8(10, n.clients[0].link.telemetry().confirmedDataSf);
    TEST_ASSERT_EQUAL_UINT8(10, n.clients[1].link.telemetry().confirmedDataSf);
    n.dropFirstData = true;
    n.rounds(1, kBenchPayloadBytes);
    TEST_ASSERT_NOT_EQUAL(std::string::npos, Serial.output.find("sf=10,outcome=retry,app=accepted"));
    for (uint8_t i = 2; i < n.count; ++i) TEST_ASSERT_EQUAL_UINT(13, n.delivered[i]);

    n.minDataSf[2] = 10;
    n.rounds(8, kBenchPayloadBytes);
    TEST_ASSERT_FALSE(n.sent(3, 8));
    TEST_ASSERT_FALSE(n.sent(3, 10));
    TEST_ASSERT_NOT_EQUAL(std::string::npos, Serial.output.find("adr=recovery_budget"));
    for (uint8_t i = 3; i < n.count; ++i) TEST_ASSERT_EQUAL_UINT(21, n.delivered[i]);
}

void runtime_sends_exact_ascii_sample_and_reuses_bytes_on_retry() {
    FakeConfigStorage storage;
    FakeRadioHardware radio;
    const auto device = config(2);
    TEST_ASSERT_TRUE(encodeConfig(device, storage.bytes, sizeof(storage.bytes)));
    storage.length = kConfigBlobSize;
    FirmwareRuntime runtime(storage, radio, true);
    host_clock::set(0);
    runtime.setup();

    auto loop = [&](uint64_t now, uint32_t irq = 0) {
        host_clock::set(now);
        radio.resetTrace();
        radio.signal(irq, irq != 0);
        runtime.loop();
        radio.signal(0, false);
        TEST_ASSERT_FALSE(radio.violation);
    };
    auto receive = [&](Frame control, MessageType type, uint64_t end) {
        control.type = type;
        TEST_ASSERT_EQUAL_INT(int(CodecResult::OK),
            int(encode(control, radio.rxBytes, sizeof(radio.rxBytes), radio.packetLength)));
        loop(end, radio_irq::rxDone);
    };
    loop(0);
    Frame control;
    control.networkId = control.sourceId = control.bootId = control.frameId = 1;
    control.destinationId = kGroup;
    control.scheduleVersion = kScheduleVersion;
    for (uint32_t frameId = 1; frameId <= 2; ++frameId) {
        control.frameId = frameId;
        control.sequence = 0;
        writeRoster(control, kBenchRoster);
        const auto count = kBenchRoster.count;
        const uint64_t beaconEnd = uint64_t(frameId - 1) * kAdaptivePeriodUs + payloadAir(rosterBytes(count));
        receive(control, MessageType::BEACON, beaconEnd);
        const auto requestAt = beaconEnd + requestStart(0);
        loop(requestAt);
        Frame request;
        TEST_ASSERT_EQUAL_UINT(1, radio.count(HardwareCall::START_TX));
        TEST_ASSERT_EQUAL_INT(int(CodecResult::OK), int(decode(radio.txBytes, radio.txLength, 1, 1, request)));
        TEST_ASSERT_EQUAL_INT(int(MessageType::PAYLOAD_REQUEST), int(request.type));
        TEST_ASSERT_EQUAL_UINT8(32, request.payload[4]);
        loop(requestAt + payloadAir(kRequestSize), radio_irq::txDone);

        Plan plan{count, {{request.bootId, 32, kControlSf}}};
        writePlan(control, plan);
        const auto grantEnd = beaconEnd + grantStart(count) + payloadAir(grantBytes(count));
        receive(control, MessageType::SLOT_GRANT, grantEnd);
        const auto dataAt = grantEnd + plan.dataStart(0, 0, 1);
        loop(dataAt);
        TEST_ASSERT_EQUAL_UINT(1, radio.count(HardwareCall::START_TX));
        TEST_ASSERT_EQUAL_UINT(64, radio.txLength);
        const auto* expected = frameId == 1 ? "ID=0002|SEQ=0001|MSG=HELLO WORLD" : "ID=0002|SEQ=0002|MSG=HELLO WORLD";
        TEST_ASSERT_EQUAL_MEMORY(expected, radio.txBytes + kHeaderSize + kPayloadPrefix, 32);
        uint8_t original[64];
        std::memcpy(original, radio.txBytes, sizeof(original));
        loop(dataAt + dataAir(32, kControlSf), radio_irq::txDone);

        control.payloadLength = feedbackBytes(count);
        std::memset(control.payload, 0, control.payloadLength);
        control.payload[0] = count;
        control.payload[2] = 1;
        receive(control, MessageType::ACK_BITMAP, grantEnd + plan.feedbackStart(0) + payloadAir(feedbackBytes(count)));
        const auto retryAt = grantEnd + plan.dataStart(1, 0, 1);
        loop(retryAt);
        TEST_ASSERT_EQUAL_UINT(1, radio.count(HardwareCall::START_TX));
        TEST_ASSERT_EQUAL_UINT(sizeof(original), radio.txLength);
        TEST_ASSERT_EQUAL_MEMORY(original, radio.txBytes, sizeof(original));
        loop(retryAt + dataAir(32, kControlSf), radio_irq::txDone);
        control.sequence = 1;
        control.payload[1] = 1;
        control.payload[2] = 0;
        put32(control.payload + 3, request.bootId);
        receive(control, MessageType::ACK_BITMAP, grantEnd + plan.feedbackStart(1) + payloadAir(feedbackBytes(count)));
        TEST_ASSERT_EQUAL_INT(int(PayloadResult::ACCEPTED), int(runtime.payloadResult()));
        loop(uint64_t(frameId) * kAdaptivePeriodUs);
    }
}

void display_reports_the_last_acknowledged_data_sf() {
    DisplaySnapshot snapshot;
    snapshot.config = config(2);
    snapshot.protocol = kWireVersion;
    snapshot.multiclient.confirmedDataSf = 8;
    const auto formatted = formatOledStatus(snapshot, 0, 1);
    TEST_ASSERT_EQUAL_STRING("ACKED DATA SF8", formatted.rows[6]);
}

void oled_tracks_actual_data_on_both_roles_even_without_ack() {
    Network n(1);
    DisplaySnapshot client, gateway;
    client.config = config(2);
    gateway.config = config(1);
    client.protocol = gateway.protocol = kWireVersion;
    TEST_ASSERT_EQUAL_STRING("1/3 TX -- CR4/5", formatOledStatus(client, 0, 0).rows[0]);
    n.dropGrant = true;
    n.rounds(1);
    client.multiclient = n.clients[0].link.telemetry();
    TEST_ASSERT_EQUAL_STRING("2/3 TX -- CR4/5", formatOledStatus(client, n.now, 1).rows[0]);
    n.dropGrant = false;
    n.dropAllAck = true;
    n.rounds(1);
    client.multiclient = n.clients[0].link.telemetry();
    gateway.multiclient = n.gateway.link.telemetry();
    TEST_ASSERT_EQUAL_STRING("2/3 TX SF7 CR4/5", formatOledStatus(client, n.now, 1).rows[0]);
    TEST_ASSERT_EQUAL_STRING("ACKED DATA SF N/A", formatOledStatus(client, n.now, 1).rows[6]);
    TEST_ASSERT_EQUAL_STRING("3/3 RX SF7 CR4/5", formatOledStatus(gateway, n.now, 2).rows[0]);
    n.dropAllAck = false;
    n.minDataSf[0] = 9;
    n.rounds(2);  // Observe the first higher-SF attempt before the search reaches SF9.
    client.multiclient = n.clients[0].link.telemetry();
    gateway.multiclient = n.gateway.link.telemetry();
    TEST_ASSERT_EQUAL_STRING("1/3 TX SF8 CR4/5", formatOledStatus(client, n.now, 0).rows[0]);
    TEST_ASSERT_EQUAL_STRING("1/3 RX SF7 CR4/5", formatOledStatus(gateway, n.now, 0).rows[0]);
}

void gateway_stall_cannot_train_rf_loss_for_the_missed_slot() {
    Network n(2);
    n.stallFirstRx = true;
    n.rounds(4);
    TEST_ASSERT_EQUAL_UINT(4, n.delivered[0]);  // Recovered in the retry pool.
    TEST_ASSERT_EQUAL_UINT(4, n.delivered[1]);
    TEST_ASSERT_NOT_EQUAL(std::string::npos, Serial.output.find("adr=rx_window_unobserved,timing=invalid"));
    TEST_ASSERT_FALSE(n.sent(1, 8));
    TEST_ASSERT_NOT_EQUAL(std::string::npos, Serial.output.find("locked=1,adr=locked,timing=ok"));
}

// ERR-093. A validated Request shows that the Client is active. Grants that
// the Gateway itself fails to send must not age the session into the idle
// reset, which would discard an unconfirmed SF9 trial and restart at SF7.
void gateway_grant_failures_keep_an_active_clients_sf_trial() {
    Network n(1);
    n.minDataSf[0] = 9;
    unsigned frames = 0;
    while (!n.sent(1, 8) && frames < 12) {
        n.rounds(1);
        ++frames;
    }
    TEST_ASSERT_TRUE_MESSAGE(n.sent(1, 8), "The search did not reach an SF8 trial");
    TEST_ASSERT_FALSE(n.sent(1, 9));
    TEST_ASSERT_EQUAL_UINT(0, n.delivered[0]);
    const auto before = n.tx.size();
    n.skipGrants = kAdrParams.idleFrames - 1;
    n.rounds(kAdrParams.idleFrames - 1);
    TEST_ASSERT_EQUAL_UINT(0, n.skipGrants);
    for (size_t i = before; i < n.tx.size(); ++i)
        TEST_ASSERT_FALSE_MESSAGE(n.tx[i].type == MessageType::SLOT_GRANT, "A Grant left during the stalls");
    TEST_ASSERT_NOT_EQUAL(std::string::npos, Serial.output.find("schedule_unavailable"));
    const auto resumed = n.tx.size();
    n.rounds(1);
    bool sf9 = false;
    for (size_t i = resumed; i < n.tx.size(); ++i) {
        if (n.tx[i].type != MessageType::DATA) continue;
        TEST_ASSERT_EQUAL_UINT8_MESSAGE(9, n.tx[i].sf, "The Gateway restarted the search below SF9");
        sf9 = true;
    }
    TEST_ASSERT_TRUE(sf9);
    TEST_ASSERT_EQUAL_UINT(1, n.delivered[0]);
    n.rounds(3);
    TEST_ASSERT_EQUAL_UINT(4, n.delivered[0]);
    TEST_ASSERT_EQUAL_UINT8(9, n.clients[0].link.telemetry().confirmedDataSf);
}

void fixed_comparison_keeps_peers_and_feedback_on_the_same_calendar() {
    Network n(8, 8, 16, false);
    n.minDataSf[0] = 8;
    n.rounds(6, 16);
    TEST_ASSERT_EQUAL_UINT(0, n.delivered[0]);
    for (uint8_t i = 1; i < n.count; ++i) TEST_ASSERT_EQUAL_UINT(6, n.delivered[i]);
    TEST_ASSERT_GREATER_THAN_UINT32(0, n.clients[0].link.telemetry().retries);
    for (const auto& packet : n.tx)
        TEST_ASSERT_EQUAL_UINT8(packet.type == MessageType::DATA ? kBaseSf : kControlSf, packet.sf);
    TEST_ASSERT_NOT_EQUAL(std::string::npos, Serial.output.find("adr=fixed_sf,timing=ok"));
}

void two_clients_use_sf10_with_sf9_control_and_retry() {
    Network n(8, 8, 16);
    n.minDataSf[0] = n.minDataSf[1] = 10;
    n.snr[0] = -8.6f;
    n.snr[1] = -13;
    n.rounds(12, 16);
    for (uint8_t sf = 7; sf <= 10; ++sf) TEST_ASSERT_TRUE(n.sent(1, sf));
    TEST_ASSERT_EQUAL_UINT8(10, n.clients[0].link.telemetry().confirmedDataSf);
    TEST_ASSERT_EQUAL_UINT8(10, n.clients[1].link.telemetry().confirmedDataSf);
    DisplaySnapshot screen;
    screen.config = config(2);
    screen.protocol = kWireVersion;
    screen.multiclient = n.clients[0].link.telemetry();
    const auto page = formatOledStatus(screen, n.now, 1);
    TEST_ASSERT_EQUAL_STRING("2/3 TX SF10 CR4/5", page.rows[0]);
    TEST_ASSERT_EQUAL_STRING("ACKED DATA SF10", page.rows[6]);
    TEST_ASSERT_NOT_EQUAL(std::string::npos, Serial.output.find("next_sf=10,locked=1,adr=locked"));
    TEST_ASSERT_EQUAL(std::string::npos, Serial.output.find("adr=probe_lower"));

    const auto retriesBefore = n.clients[0].link.telemetry().retries;
    n.dropFirstData = true;
    n.rounds(1, 16);
    TEST_ASSERT_EQUAL_UINT8(10, n.clients[0].link.telemetry().confirmedDataSf);
    TEST_ASSERT_EQUAL_UINT(retriesBefore + 1, n.clients[0].link.telemetry().retries);
    TEST_ASSERT_NOT_EQUAL(std::string::npos, Serial.output.find("sf=10,outcome=retry,app=accepted"));

    n.minDataSf[2] = 10;
    n.rounds(8, 16);
    TEST_ASSERT_TRUE(n.sent(3, 9));
    TEST_ASSERT_FALSE(n.sent(3, 10));
    TEST_ASSERT_NOT_EQUAL(std::string::npos, Serial.output.find("adr=recovery_budget"));
    for (uint8_t i = 3; i < n.count; ++i) TEST_ASSERT_EQUAL_UINT(21, n.delivered[i]);

    n.minDataSf[0] = 9;
    n.snr[0] = -7;
    n.rounds(18, 16);
    TEST_ASSERT_EQUAL_UINT8(9, n.clients[0].link.telemetry().confirmedDataSf);
    TEST_ASSERT_EQUAL_UINT8(10, n.clients[2].link.telemetry().confirmedDataSf);
    for (uint8_t i = 3; i < n.count; ++i) TEST_ASSERT_EQUAL_UINT(39, n.delivered[i]);
}

void sf10_client_stops_data_when_control_is_lost() {
    Network n(2, 8, 16);
    n.minDataSf[0] = 10;
    n.snr[0] = -10;
    n.rounds(9, 16);
    TEST_ASSERT_EQUAL_UINT8(10, n.clients[0].link.telemetry().confirmedDataSf);
    const auto delivered = n.delivered[0];
    n.dropControl = true;
    n.rounds(5, 16);  // Longer than the inactive airtime reservation.
    TEST_ASSERT_EQUAL_UINT(delivered, n.delivered[0]);
    TEST_ASSERT_TRUE(n.clients[0].link.searchingForBeacon(n.now));
    TEST_ASSERT_EQUAL_UINT8(kControlSf, n.clients[0].radio.sf);
    n.dropControl = false;
    n.rounds(1, 16);
    TEST_ASSERT_EQUAL_UINT(delivered + 1, n.delivered[0]);
    TEST_ASSERT_EQUAL_UINT(15, n.delivered[1]);
}

void returning_client_does_not_displace_other_sf10_reservations() {
    Network n(8, 8, 16);
    n.minDataSf[0] = n.minDataSf[1] = 10;
    n.snr[0] = n.snr[1] = n.snr[2] = -12;
    n.rounds(10, 16);
    TEST_ASSERT_EQUAL_UINT8(10, n.clients[0].link.telemetry().confirmedDataSf);

    n.dropControl = true;
    n.minDataSf[2] = 10;
    n.rounds(9, 16);
    TEST_ASSERT_EQUAL_UINT8(10, n.clients[2].link.telemetry().confirmedDataSf);

    n.dropControl = false;
    const auto start = n.tx.size();
    const auto previouslyDelivered = n.delivered[0];
    n.rounds(1, 16);
    TEST_ASSERT_EQUAL_UINT(previouslyDelivered, n.delivered[0]);
    bool attempted = false;
    for (size_t i = start; i < n.tx.size(); ++i) {
        const auto& tx = n.tx[i];
        if (tx.type != MessageType::DATA || tx.sender != 1) continue;
        TEST_ASSERT_EQUAL_UINT8(9, tx.sf);
        attempted = true;
    }
    TEST_ASSERT_TRUE(attempted);
    TEST_ASSERT_EQUAL_UINT8(10, n.clients[1].link.telemetry().confirmedDataSf);
    TEST_ASSERT_EQUAL_UINT8(10, n.clients[2].link.telemetry().confirmedDataSf);
    for (uint8_t i = 3; i < n.count; ++i) TEST_ASSERT_EQUAL_UINT(20, n.delivered[i]);
}

void lower_sf_probe_expires_without_a_matching_ack_receipt() {
    Network n(1);
    n.minDataSf[0] = 8;
    n.snr[0] = -6;
    n.rounds(8);
    TEST_ASSERT_EQUAL_UINT8(8, n.clients[0].link.telemetry().confirmedDataSf);
    n.minDataSf[0] = 7;
    n.snr[0] = 5;
    for (unsigned i = 0; i < 12 && Serial.output.find("adr=probe_lower") == std::string::npos; ++i)
        n.rounds(1);
    TEST_ASSERT_NOT_EQUAL(std::string::npos, Serial.output.find("adr=probe_lower"));
    n.dropAllAck = true;
    n.rounds(7);
    TEST_ASSERT_NOT_EQUAL(std::string::npos, Serial.output.find("adr=probe_no_receipt"));
    TEST_ASSERT_EQUAL_UINT8(8, n.clients[0].link.telemetry().lastDataSf);
    n.dropAllAck = false;
    n.rounds(1);
    TEST_ASSERT_EQUAL_UINT8(8, n.clients[0].link.telemetry().confirmedDataSf);
}

void intermittent_first_attempt_loss_still_requests_a_higher_sf() {
    Network n(1);
    n.snr[0] = -9;
    n.rounds(4);
    n.dropFirstData = true;
    n.rounds(2);  // Retry success followed by a clean first attempt.
    TEST_ASSERT_FALSE(n.sent(1, 8));
    n.dropFirstData = true;
    n.rounds(2);
    TEST_ASSERT_TRUE(n.sent(1, 8));
    TEST_ASSERT_EQUAL_UINT(8, n.delivered[0]);
}

void outage_during_a_downshift_trial_recovers_the_previous_sf() {
    Network n(1);
    n.minDataSf[0] = 8;
    n.snr[0] = -6;
    n.rounds(8);
    TEST_ASSERT_EQUAL_UINT8(8, n.clients[0].link.telemetry().confirmedDataSf);
    n.minDataSf[0] = 7;
    n.snr[0] = 5;
    for (unsigned i = 0; i < 12 && Serial.output.find("adr=probe_lower") == std::string::npos; ++i)
        n.rounds(1);
    TEST_ASSERT_NOT_EQUAL(std::string::npos, Serial.output.find("adr=probe_lower"));
    n.rounds(1);
    TEST_ASSERT_EQUAL_UINT8(7, n.clients[0].link.telemetry().confirmedDataSf);
    n.dropControl = true;
    n.minDataSf[0] = 8;
    const auto delivered = n.delivered[0];
    n.rounds(5);
    n.dropControl = false;
    n.rounds(1);
    TEST_ASSERT_EQUAL_UINT(delivered + 1, n.delivered[0]);
    TEST_ASSERT_EQUAL_UINT8(8, n.clients[0].link.telemetry().confirmedDataSf);
}

void first_request_after_outage_can_confirm_the_last_delivery() {
    Network n(2);
    n.minDataSf[0] = 8;
    n.rounds(3);  // The first SF8 DATA is ACKed just before the control outage.
    TEST_ASSERT_EQUAL_UINT(1, n.delivered[0]);
    TEST_ASSERT_EQUAL_UINT8(8, n.clients[0].link.telemetry().confirmedDataSf);
    n.dropControl = true;
    n.rounds(5);  // The other Client stays active while the Gateway frees the reservation.
    n.dropControl = false;
    n.rounds(1);
    TEST_ASSERT_EQUAL_UINT(2, n.delivered[0]);
    TEST_ASSERT_EQUAL_UINT8(8, n.clients[0].link.telemetry().confirmedDataSf);
    TEST_ASSERT_EQUAL_UINT(9, n.delivered[1]);
}

void first_request_after_outage_can_retry_an_unacknowledged_higher_sf() {
    Network n(2, 8, kBenchPayloadBytes);
    n.minDataSf[0] = 8;
    n.snr[0] = -8;
    n.dropAllAck = true;
    n.rounds(3, kBenchPayloadBytes);
    TEST_ASSERT_EQUAL_UINT(1, n.delivered[0]);
    TEST_ASSERT_EQUAL_UINT8(0, n.clients[0].link.telemetry().confirmedDataSf);
    n.dropControl = true;
    n.rounds(5, kBenchPayloadBytes);
    n.dropControl = n.dropAllAck = false;
    n.rounds(1, kBenchPayloadBytes);
    TEST_ASSERT_EQUAL_UINT(2, n.delivered[0]);
    TEST_ASSERT_EQUAL_UINT8(8, n.clients[0].link.telemetry().confirmedDataSf);
    n.rounds(1, kBenchPayloadBytes);
    TEST_ASSERT_EQUAL_UINT(3, n.delivered[0]);
    TEST_ASSERT_NOT_EQUAL(std::string::npos, Serial.output.find("adr=recovery_confirmed"));
    TEST_ASSERT_EQUAL_UINT(10, n.delivered[1]);
}

void display_distinguishes_grant_timeout_from_beacon_loss_and_ack_loss() {
    Network n(1);
    DisplaySnapshot snapshot;
    snapshot.config = config(2);
    snapshot.protocol = kWireVersion;
    n.rounds(1);
    n.dropGrant = true;
    n.rounds(1);
    snapshot.multiclient = n.clients[0].link.telemetry();
    TEST_ASSERT_EQUAL_STRING("CLIENT 2 NO GRANT", formatOledStatus(snapshot, n.now, 1).rows[1]);
    n.dropGrant = false;
    n.dropAllAck = true;
    n.rounds(1);
    snapshot.multiclient = n.clients[0].link.telemetry();
    TEST_ASSERT_EQUAL_STRING("CLIENT 2 DATA", formatOledStatus(snapshot, n.now, 1).rows[1]);
    TEST_ASSERT_EQUAL_STRING("APP UNKNOWN", formatOledStatus(snapshot, n.now, 1).rows[5]);
    n.dropControl = true;
    n.rounds(1);
    snapshot.searchingForBeacon = n.clients[0].link.searchingForBeacon(n.now);
    TEST_ASSERT_EQUAL_STRING("CLIENT 2 SEARCH", formatOledStatus(snapshot, n.now, 1).rows[1]);
}

void display_identifies_local_failures_before_request_and_data() {
    Network n(1);
    DisplaySnapshot snapshot;
    snapshot.config = config(2);
    snapshot.protocol = kWireVersion;
    n.rounds(1);
    n.clients[0].radio.failNextTx = true;
    n.rounds(1);
    snapshot.multiclient = n.clients[0].link.telemetry();
    TEST_ASSERT_EQUAL_STRING("CLIENT 2 REQ FAIL", formatOledStatus(snapshot, n.now, 1).rows[1]);
    n.failDataLaunch = true;
    n.rounds(1);
    snapshot.multiclient = n.clients[0].link.telemetry();
    TEST_ASSERT_EQUAL_STRING("CLIENT 2 NO TX", formatOledStatus(snapshot, n.now, 1).rows[1]);
    TEST_ASSERT_EQUAL_UINT(1, n.delivered[0]);
    n.failDataLaunch = false;
    n.rounds(1);
    snapshot.multiclient = n.clients[0].link.telemetry();
    TEST_ASSERT_EQUAL_STRING("CLIENT 2 DATA", formatOledStatus(snapshot, n.now, 1).rows[1]);
    TEST_ASSERT_EQUAL_UINT(2, n.delivered[0]);
}

void sf10_airtime_fits_driver_tx_deadline() {
    TEST_ASSERT_EQUAL_UINT32(575488, dataAir(16, 10));
    TEST_ASSERT_EQUAL_UINT32(985088, dataAir(kMaxData, 10));
    TEST_ASSERT_TRUE(dataAir(kMaxData, 10) + kSlotGuardUs < kTxTimeoutUs);
}

void driver_controls_adapter_retune_and_failure() {
    auto& physical = host_adapter::state();
    physical = {};
    Sx1262Hardware hardware;
    RadioDriver driver(hardware);
    TEST_ASSERT_EQUAL_INT16(0, driver.begin());
    TEST_ASSERT_EQUAL_INT16(0, driver.receive());
    TEST_ASSERT_EQUAL_INT16(0, driver.setSpreadingFactor(10));
    TEST_ASSERT_EQUAL_INT(host_adapter::STANDBY, physical.trace[physical.traceLength - 2]);
    TEST_ASSERT_EQUAL_INT(host_adapter::RETUNE, physical.trace[physical.traceLength - 1]);
    TEST_ASSERT_EQUAL_UINT8(10, physical.sf);
    TEST_ASSERT_FALSE(driver.receiving());
    TEST_ASSERT_EQUAL_INT16(0, driver.receive());
    const auto beforeInvalid = physical.calls[host_adapter::RETUNE];
    TEST_ASSERT_NOT_EQUAL(0, driver.setSpreadingFactor(11));
    TEST_ASSERT_EQUAL_UINT(beforeInvalid, physical.calls[host_adapter::RETUNE]);
    TEST_ASSERT_TRUE(driver.receiving());
    physical.codes[host_adapter::RETUNE] = -88;
    TEST_ASSERT_EQUAL_INT16(-88, driver.setSpreadingFactor(8));
    TEST_ASSERT_FALSE(driver.healthy());
    physical.codes[host_adapter::RETUNE] = 0;
    TEST_ASSERT_EQUAL_INT16(0, driver.setSpreadingFactor(9));
    const uint8_t packet[kHeaderSize]{};
    TEST_ASSERT_EQUAL_INT16(0, driver.transmit(packet, sizeof(packet), 0));
    const auto calls = physical.calls[host_adapter::RETUNE];
    TEST_ASSERT_NOT_EQUAL(0, driver.setSpreadingFactor(7));
    TEST_ASSERT_EQUAL_UINT(calls, physical.calls[host_adapter::RETUNE]);
}
}

void gateway_restart_mid_frame_stays_silent_for_one_period() {
    soak::Settings settings;
    settings.seed = 7;
    settings.frames = 8;
    settings.controlLossPerMille = settings.dataLossPerMille = settings.stallPerMille = 0;
    settings.refusePerMille = settings.clientRebootPerMille = settings.gatewayRebootPerMille = 0;
    settings.mobilityPerMille = settings.outagePerMille = 0;
    soak::Network network(settings);
    // The first Beacon follows the startup quiet period. Restart halfway
    // through the third frame, while Clients follow the old calendar.
    const uint64_t firstBeacon = kAdaptivePeriodUs + kSlotGuardUs;
    const uint64_t restart = firstBeacon + 2 * uint64_t(kAdaptivePeriodUs) + kAdaptivePeriodUs / 2;
    network.scheduleReboot(0, restart);
    network.run();  // Any overlap with the old calendar fails here.
    TEST_ASSERT_EQUAL_UINT(1, network.gatewayReboots());
    const auto& beacons = network.beacons();
    TEST_ASSERT_TRUE(beacons.size() >= 4);
    TEST_ASSERT_EQUAL_UINT64(firstBeacon, beacons.front().second);
    size_t first = 0;
    while (first < beacons.size() && beacons[first].first == beacons.front().first) ++first;
    TEST_ASSERT_TRUE(first < beacons.size());
    TEST_ASSERT_TRUE(beacons[first].second >= restart + kAdaptivePeriodUs + kSlotGuardUs);
    // Clients accept that Beacon at once: every one requests in the new session's first frame.
    TEST_ASSERT_EQUAL_UINT(kBenchRoster.count, network.requests(beacons[first].first, 1));
    for (uint8_t i = 0; i < kBenchRoster.count; ++i) TEST_ASSERT_TRUE(network.client(i).accepted >= 4);
}

void randomized_eight_client_soak_keeps_slots_and_ack_meaning() {
    const AdrRule rules[] = {AdrRule::LEGACY, AdrRule::MARGIN_EWMA, AdrRule::MARGIN_KALMAN};
    for (uint32_t seed = 1; seed <= 6; ++seed) {
        soak::Settings settings;
        settings.seed = seed;
        settings.rule = rules[seed % 3];
        soak::Network network(settings);
        network.run();
        network.report("adaptive");
        TEST_ASSERT_GREATER_THAN_UINT(0, network.deliveries());
    }
    // Harsh conditions: heavy loss, long loop stalls and frequent reboots.
    for (uint32_t seed = 101; seed <= 106; ++seed) {
        soak::Settings settings;
        settings.seed = seed;
        settings.rule = rules[seed % 3];
        settings.controlLossPerMille = 200;
        settings.dataLossPerMille = 250;
        settings.stallPerMille = 1;
        settings.maxStallUs = 300000;
        settings.clientRebootPerMille = 40;
        settings.gatewayRebootPerMille = 30;
        settings.outagePerMille = 60;
        settings.refusePerMille = 50;
        soak::Network network(settings);
        network.run();
        network.report("adaptive_harsh");
    }
}

void setUp() { Serial.output.clear(); }
void tearDown() {}

int main() {
    UNITY_BEGIN();
    RUN_TEST(adr_classifies_only_eligible_reports);
    RUN_TEST(adr_ewma_holds_missing_samples_and_prefers_request_snr);
    RUN_TEST(adr_kalman_converges_and_predicts_missing_samples);
    RUN_TEST(adr_margin_gates_weak_and_unconfirmed_loss);
    RUN_TEST(adr_ignores_absence_and_keeps_estimate_across_an_sf_change);
    RUN_TEST(adr_hysteresis_waits_for_good_margin_and_keeps_probe_rollback);
    RUN_TEST(adr_probe_expires_independently_of_success_and_observation_counts);
    RUN_TEST(adr_rejects_invalid_or_unreachable_tuning_values);
    RUN_TEST(recovery_search_rolls_back_when_healthy_requests_lose_their_grants);
    RUN_TEST(recovery_probe_respects_airtime_deadline_and_cooldown);
    RUN_TEST(recovery_requires_a_matching_delivery_from_the_current_trial);
    RUN_TEST(two_clients_recover_when_request_margin_overestimates_data_reach);
    RUN_TEST(recovery_search_cannot_displace_eight_client_reservations);
    RUN_TEST(failed_upshifts_release_airtime_for_a_recoverable_client);
    RUN_TEST(low_rssi_with_good_delivery_does_not_force_a_higher_sf);
    RUN_TEST(gateway_margin_policy_uses_request_snr_and_logs_absent_roster_slots);
    RUN_TEST(mixed_profile_codec_and_budget);
    RUN_TEST(roaming_client_adapts_while_three_peers_deliver);
    RUN_TEST(missing_grant_ack_and_gateway_outage_leave_peers_safe);
    RUN_TEST(one_failed_retune_recovers_with_full_roster);
    RUN_TEST(higher_sf_reservations_protect_two_existing_clients);
    RUN_TEST(stable_lock_requires_client_ack_receipt);
    RUN_TEST(accepted_data_remains_observable_when_final_ack_completion_fails);
    RUN_TEST(observed_primary_loss_still_recovers_after_final_ack_faults);
    RUN_TEST(primary_rx_fault_does_not_train_that_client_or_hide_peer_loss);
    RUN_TEST(intermittent_complete_misses_still_trigger_a_bounded_search);
    RUN_TEST(sf9_capacity_uses_the_production_calendar);
    RUN_TEST(reservation_matches_the_published_model);
    RUN_TEST(full_bench_roster_delivers_at_mixed_sf_with_32_byte_samples);
    RUN_TEST(bench_sf10_retries_keep_room_for_six_sf7_peers);
    RUN_TEST(runtime_sends_exact_ascii_sample_and_reuses_bytes_on_retry);
    RUN_TEST(display_reports_the_last_acknowledged_data_sf);
    RUN_TEST(oled_tracks_actual_data_on_both_roles_even_without_ack);
    RUN_TEST(gateway_stall_cannot_train_rf_loss_for_the_missed_slot);
    RUN_TEST(gateway_grant_failures_keep_an_active_clients_sf_trial);
    RUN_TEST(fixed_comparison_keeps_peers_and_feedback_on_the_same_calendar);
    RUN_TEST(two_clients_use_sf10_with_sf9_control_and_retry);
    RUN_TEST(sf10_client_stops_data_when_control_is_lost);
    RUN_TEST(returning_client_does_not_displace_other_sf10_reservations);
    RUN_TEST(lower_sf_probe_expires_without_a_matching_ack_receipt);
    RUN_TEST(intermittent_first_attempt_loss_still_requests_a_higher_sf);
    RUN_TEST(outage_during_a_downshift_trial_recovers_the_previous_sf);
    RUN_TEST(first_request_after_outage_can_confirm_the_last_delivery);
    RUN_TEST(first_request_after_outage_can_retry_an_unacknowledged_higher_sf);
    RUN_TEST(display_distinguishes_grant_timeout_from_beacon_loss_and_ack_loss);
    RUN_TEST(display_identifies_local_failures_before_request_and_data);
    RUN_TEST(sf10_airtime_fits_driver_tx_deadline);
    RUN_TEST(driver_controls_adapter_retune_and_failure);
    RUN_TEST(gateway_restart_mid_frame_stays_silent_for_one_period);
    RUN_TEST(randomized_eight_client_soak_keeps_slots_and_ack_meaning);
    return UNITY_END();
}
