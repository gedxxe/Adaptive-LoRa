// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
// The Gateway DATA SF policy as pure functions, without a radio or schedule.
#include <unity.h>
#include <cmath>
#include <initializer_list>
#include "app/adr_policy.h"
#include "common/protocol/multiclient_protocol.h"

using namespace adaptive_lora;
using namespace adaptive_lora::multiclient;

namespace {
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
        blocked.deliveredSf = 7;  // The link records the deliveries below.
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
        state.deliveredSf = 7;  // An established session: one loss starts no trial.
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
    TEST_ASSERT_EQUAL_UINT8(params.firstBeforeProbe, trial.consecutiveFirst);  // The count saturates.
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

void recovery_probe_respects_airtime_deadline_and_cooldown() {
    const auto rule = AdrRule::LEGACY;
    const AdrObservation missing{AdrOutcome::LOST_ALL};
    for (const uint8_t cooldown : {kAdrParams.recoveryCooldown, uint8_t(2)}) {
        AdrParams params = kAdrParams;
        params.recoveryCooldown = cooldown;
        TEST_ASSERT_TRUE(validAdrParams(params));
        AdrState state;
        state.deliveredSf = kBaseSf;  // Delivered before, so two misses start a trial.
        const uint32_t step = params.legacyMisses;
        for (uint32_t frame = 1; frame <= step; ++frame) reviewAdr(state, rule, 7, frame, missing, params);
        TEST_ASSERT_EQUAL_UINT8(8, state.desired);
        // ERR-095. The rotation sizes the next group for the desired SF, so a
        // Grant limited by this group's budget keeps the trial, without a cooldown.
        uint32_t denied = step + 1;
        for (; denied - step < params.probeReceiptLimit; ++denied) {
            const auto held = reviewAdr(state, rule, 7, denied, missing, params);
            TEST_ASSERT_EQUAL_STRING("recovery_budget", held.action);
            TEST_ASSERT_EQUAL_INT(int(AdrDecision::HOLD), int(held.decision));
            TEST_ASSERT_EQUAL_UINT8(8, state.desired);
        }
        // A trial still denied at its deadline rolls back and starts the cooldown.
        const auto expired = reviewAdr(state, rule, 7, denied, missing, params);
        TEST_ASSERT_EQUAL_STRING("recovery_budget", expired.action);
        TEST_ASSERT_EQUAL_INT(int(AdrDecision::ROLLBACK), int(expired.decision));
        TEST_ASSERT_EQUAL_UINT8(7, state.desired);
        // Evidence restarts after the rollback. The cooldown counts this Client's opportunities.
        const uint32_t start = denied + (cooldown > params.legacyMisses ? cooldown : params.legacyMisses);
        for (uint32_t frame = denied + 1; frame < start; ++frame) {
            reviewAdr(state, rule, 7, frame, missing, params);
            TEST_ASSERT_EQUAL_UINT8(7, state.desired);
        }
        TEST_ASSERT_EQUAL_STRING("recovery_probe", reviewAdr(state, rule, 7, start, missing, params).action);
        state.reservedSf = 8;
        TEST_ASSERT_FALSE(expireAdrProbe(state, start + params.probeReceiptLimit, params));
        TEST_ASSERT_TRUE(expireAdrProbe(state, start + params.probeReceiptLimit + 1, params));
        TEST_ASSERT_EQUAL_UINT8(7, state.desired);
        TEST_ASSERT_EQUAL_UINT8(7, state.reservedSf);
    }
}

void recovery_requires_a_matching_delivery_from_the_current_trial() {
    AdrState state;
    state.deliveredSf = kBaseSf;  // Delivered before, so two misses start a trial.
    const AdrObservation missing{AdrOutcome::LOST_ALL};
    const uint32_t start = kAdrParams.legacyMisses;
    for (uint32_t frame = 1; frame <= start; ++frame)
        reviewAdr(state, AdrRule::LEGACY, kBaseSf, frame, missing);
    state.deliveredSf = state.reservedSf = kBaseSf + 1;
    // Receipts carry Gateway frame IDs. Trial clocks count this Client's turns.
    state.deliveredFrame = 100 + start - 1;
    state.deliveredOpportunity = start - 1;
    TEST_ASSERT_FALSE(applyAdrReceipt(state, state.deliveredFrame));
    state.deliveredFrame = 100 + start + 1;
    state.deliveredOpportunity = start + 1;
    TEST_ASSERT_FALSE(applyAdrReceipt(state, state.deliveredFrame + 1));
    TEST_ASSERT_TRUE(applyAdrReceipt(state, state.deliveredFrame));
    TEST_ASSERT_FALSE(expireAdrProbe(state, start + kAdrParams.probeReceiptLimit + 1));
    TEST_ASSERT_EQUAL_UINT8(kBaseSf + 1, state.reservedSf);
}

// ERR-095. Until a session delivers once, one usable miss starts the climb.
// A session that delivered before still needs two misses in the window.
void fresh_session_climbs_after_one_miss() {
    const AdrObservation missing{AdrOutcome::LOST_ALL};
    for (const auto rule : {AdrRule::LEGACY, AdrRule::MARGIN_EWMA, AdrRule::MARGIN_KALMAN}) {
        for (const float snr : {kAdrMissingSnr, -6.0f}) {  // No Request SNR, or a thin margin.
            AdrState fresh;
            const auto review = reviewAdr(fresh, rule, kBaseSf, 1, {AdrOutcome::LOST_ALL, snr});
            TEST_ASSERT_EQUAL_INT(int(AdrDecision::UP), int(review.decision));
            TEST_ASSERT_EQUAL_UINT8(kBaseSf + 1, fresh.desired);
        }
        // A margin good enough to try a lower SF makes a single loss look random.
        AdrState strong;
        TEST_ASSERT_EQUAL_INT(int(AdrDecision::HOLD),
                              int(reviewAdr(strong, rule, kBaseSf, 1, {AdrOutcome::LOST_ALL, -2.0f}).decision));
        TEST_ASSERT_EQUAL_UINT8(kBaseSf, strong.desired);

        AdrState returning;
        returning.deliveredSf = kBaseSf;
        TEST_ASSERT_EQUAL_INT(int(AdrDecision::HOLD), int(reviewAdr(returning, rule, kBaseSf, 1, missing).decision));
        TEST_ASSERT_EQUAL_UINT8(kBaseSf, returning.desired);
        TEST_ASSERT_EQUAL_INT(int(AdrDecision::UP), int(reviewAdr(returning, rule, kBaseSf, 2, missing).decision));
        TEST_ASSERT_EQUAL_UINT8(kBaseSf + 1, returning.desired);
    }
}

// Climb an SF7 Client to an SF10 trial: misses at SF7, then a loss at SF8 and SF9.
AdrState climbToSf10(AdrRule rule, float requestSnr, uint32_t& frame, const AdrParams& params) {
    AdrState state;
    const AdrObservation missing{AdrOutcome::LOST_ALL, requestSnr};
    for (frame = 1; state.desired == 7 && frame < 10; ++frame) reviewAdr(state, rule, 7, frame, missing, params);
    for (uint8_t sf = 8; sf < phy::maxDataSf; ++sf)
        TEST_ASSERT_EQUAL_STRING("recovery_next", reviewAdr(state, rule, sf, frame++, missing, params).action);
    TEST_ASSERT_EQUAL_UINT8(phy::maxDataSf, state.desired);
    return state;
}

AdrParams sf10RetryParams() {
    AdrParams params = kAdrParams;
    params.maxSfTrialLosses = 2;
    return params;
}

// ERR-095. By default one lost SF10 attempt ends the trial, as Algorithm 3
// states. With ADAPTIVE_LORA_SF10_RETRY a Request margin that supports SF10
// marks the loss as unconfirmed, most likely a lost Grant, and the trial
// survives one such loss.
void sf10_trial_survives_one_loss_only_with_the_retry_option() {
    TEST_ASSERT_EQUAL_UINT8(ADAPTIVE_LORA_SF10_RETRY ? 2 : 1, kAdrParams.maxSfTrialLosses);
    const AdrParams retry = sf10RetryParams();
    TEST_ASSERT_TRUE(validAdrParams(retry));
    const AdrObservation missing{AdrOutcome::LOST_ALL, -12.0f};
    for (const auto rule : {AdrRule::LEGACY, AdrRule::MARGIN_EWMA, AdrRule::MARGIN_KALMAN}) {
        AdrParams single = kAdrParams;
        single.maxSfTrialLosses = 1;
        uint32_t frame = 0;
        auto state = climbToSf10(rule, -12.0f, frame, single);
        state.deliveredSf = kBaseSf;  // An established session.
        TEST_ASSERT_EQUAL_STRING("recovery_failed", reviewAdr(state, rule, 10, frame++, missing, single).action);
        TEST_ASSERT_EQUAL_UINT8(7, state.desired);

        state = climbToSf10(rule, -12.0f, frame, retry);
        state.deliveredSf = kBaseSf;
        TEST_ASSERT_EQUAL_STRING("recovery_retry", reviewAdr(state, rule, 10, frame++, missing, retry).action);
        TEST_ASSERT_EQUAL_UINT8(10, state.desired);
        TEST_ASSERT_EQUAL_INT(int(AdrDecision::ROLLBACK),
                              int(reviewAdr(state, rule, 10, frame++, missing, retry).decision));
        TEST_ASSERT_EQUAL_UINT8(7, state.desired);

        // A delivery after one retry still needs the receipt that confirms SF10.
        state = climbToSf10(rule, -12.0f, frame, retry);
        state.deliveredSf = kBaseSf;
        reviewAdr(state, rule, 10, frame++, missing, retry);
        state.deliveredFrame = 500;
        state.deliveredSf = 10;
        state.deliveredOpportunity = frame;
        TEST_ASSERT_EQUAL_STRING("recovery_wait_ack",
                                 reviewAdr(state, rule, 10, frame++, {AdrOutcome::OK_FIRST, -12.0f}, retry).action);
        TEST_ASSERT_TRUE(applyAdrReceipt(state, 500));
        TEST_ASSERT_EQUAL_UINT8(10, state.desired);
        TEST_ASSERT_EQUAL_UINT8(0, state.probeReturn);
    }
}

// ERR-095. A session that never delivered has no lower SF to return to. An
// SF10 loss that the Request margin does not confirm keeps the trial until
// its deadline; a confirmed loss still rolls back at once.
void fresh_session_keeps_its_sf10_trial_until_the_deadline() {
    for (const auto rule : {AdrRule::LEGACY, AdrRule::MARGIN_EWMA, AdrRule::MARGIN_KALMAN}) {
        uint32_t frame = 0;
        auto state = climbToSf10(rule, -12.0f, frame, kAdrParams);
        const AdrObservation missing{AdrOutcome::LOST_ALL, -12.0f};
        while (frame - state.probeStartedFrame < kAdrParams.probeReceiptLimit) {
            TEST_ASSERT_EQUAL_STRING("recovery_retry", reviewAdr(state, rule, 10, frame++, missing).action);
            TEST_ASSERT_EQUAL_UINT8(10, state.desired);
        }
        TEST_ASSERT_EQUAL_INT(int(AdrDecision::ROLLBACK), int(reviewAdr(state, rule, 10, frame, missing).decision));
        TEST_ASSERT_EQUAL_UINT8(7, state.desired);

        state = climbToSf10(rule, -16.0f, frame, kAdrParams);
        TEST_ASSERT_EQUAL_STRING("recovery_failed", reviewAdr(state, rule, 10, frame, {AdrOutcome::LOST_ALL, -16.0f}).action);
    }
}

// A Request margin below the SF10 threshold confirms the loss. Even with the
// retry option the trial rolls back at once.
void sf10_trial_rolls_back_when_the_request_is_too_weak_for_sf10() {
    const AdrParams retry = sf10RetryParams();
    uint32_t frame = 0;
    auto state = climbToSf10(AdrRule::LEGACY, -16.0f, frame, retry);
    const auto result = reviewAdr(state, AdrRule::LEGACY, 10, frame, {AdrOutcome::LOST_ALL, -16.0f}, retry);
    TEST_ASSERT_EQUAL_STRING("recovery_failed", result.action);
    TEST_ASSERT_EQUAL_UINT8(7, state.desired);
    TEST_ASSERT_EQUAL_UINT32(frame, state.recoveryFailedFrame);
}

void request_start_picks_the_lowest_supported_sf_only_when_enabled() {
    AdrParams enabled = kAdrParams;
    enabled.requestStart = true;
    TEST_ASSERT_TRUE(validAdrParams(enabled));
    const struct { float snr; uint8_t sf; } cases[] = {
        {-2.0f, 7}, {-7.5f, 7}, {-8.0f, 8}, {-11.0f, 9}, {-14.0f, 10}, {-30.0f, 10}};
    for (const auto& c : cases) {
        AdrState state;
        const bool started = startAdrFromRequest(state, c.snr, 1, enabled);
        TEST_ASSERT_EQUAL(c.sf > 7, started);
        TEST_ASSERT_EQUAL_UINT8(c.sf, state.desired);
        TEST_ASSERT_EQUAL_UINT8(c.sf > 7 ? 7 : 0, state.probeReturn);
        TEST_ASSERT_EQUAL_UINT8(7, state.reservedSf);  // Admission still has to fit it.
    }
    AdrState returning;
    returning.deliveredSf = kBaseSf;  // A session that delivered resumes from that SF instead.
    TEST_ASSERT_FALSE(startAdrFromRequest(returning, -14.0f, 1, enabled));
    AdrState state;
    TEST_ASSERT_FALSE(startAdrFromRequest(state, kAdrMissingSnr, 1, enabled));
    AdrParams disabled = kAdrParams;
    disabled.requestStart = false;
    TEST_ASSERT_FALSE(startAdrFromRequest(state, -14.0f, 1, disabled));
    TEST_ASSERT_EQUAL_UINT8(7, state.desired);
    state.recoveryFailedFrame = 4;
    TEST_ASSERT_FALSE(startAdrFromRequest(state, -14.0f, 5, enabled));
}

// ERR-117, ADR-078. A Request heard only in a boosted SF10 Request slot
// starts a session without a delivery at SF10, also in the middle of a climb.
void boosted_request_starts_a_fresh_session_at_sf10() {
    AdrState fresh;
    TEST_ASSERT_TRUE(startAdrFromBoostedRequest(fresh, kAdrMissingSnr, 3));
    TEST_ASSERT_EQUAL_UINT8(phy::maxDataSf, fresh.desired);
    TEST_ASSERT_EQUAL_UINT8(kBaseSf, fresh.probeReturn);
    TEST_ASSERT_EQUAL_UINT32(3, fresh.probeStartedFrame);
    TEST_ASSERT_EQUAL_UINT8(kBaseSf, fresh.reservedSf);  // Admission still has to fit it.
    TEST_ASSERT_FALSE(startAdrFromBoostedRequest(fresh, kAdrMissingSnr, 4));  // Already at SF10.

    AdrState climbing;
    climbing.desired = 8;
    climbing.probeReturn = kBaseSf;
    climbing.probeStartedFrame = 2;
    climbing.trialLosses = 1;
    TEST_ASSERT_TRUE(startAdrFromBoostedRequest(climbing, kAdrMissingSnr, 6));
    TEST_ASSERT_EQUAL_UINT8(phy::maxDataSf, climbing.desired);
    TEST_ASSERT_EQUAL_UINT8(kBaseSf, climbing.probeReturn);
    TEST_ASSERT_EQUAL_UINT32(6, climbing.probeStartedFrame);
    TEST_ASSERT_EQUAL_UINT8(0, climbing.trialLosses);

    AdrState delivered;
    delivered.deliveredSf = 9;  // A session that delivered keeps the ordinary recovery.
    TEST_ASSERT_FALSE(startAdrFromBoostedRequest(delivered, kAdrMissingSnr, 3));
    TEST_ASSERT_EQUAL_UINT8(kBaseSf, delivered.desired);

    AdrState cooling;
    cooling.recoveryFailedFrame = 4;  // A failed trial waits for the cooldown.
    TEST_ASSERT_FALSE(startAdrFromBoostedRequest(cooling, kAdrMissingSnr, 5));
    TEST_ASSERT_TRUE(startAdrFromBoostedRequest(cooling, kAdrMissingSnr, 4 + kAdrParams.recoveryCooldown));
}

// ERR-121, ADR-081. SNR is the same at every SF, so a boosted Request with
// the SF9 Request floor plus downMarginDb would also have arrived at SF9:
// the position was idle. Below that margin the SF10 trial starts.
void boosted_request_with_an_sf9_margin_keeps_the_sf() {
    const float idle = kAdrParams.requiredSnrDb[phy::controlSf - phy::dataSf] + kAdrParams.downMarginDb;
    AdrState strong;
    TEST_ASSERT_FALSE(startAdrFromBoostedRequest(strong, idle, 3));
    TEST_ASSERT_EQUAL_UINT8(kBaseSf, strong.desired);
    TEST_ASSERT_EQUAL_UINT32(0, strong.probeStartedFrame);
    AdrState weak;
    TEST_ASSERT_TRUE(startAdrFromBoostedRequest(weak, idle - 0.25f, 3));
    TEST_ASSERT_EQUAL_UINT8(phy::maxDataSf, weak.desired);
    AdrState climbing;
    climbing.desired = 8;
    climbing.probeReturn = kBaseSf;
    TEST_ASSERT_FALSE(startAdrFromBoostedRequest(climbing, 0.0f, 6));  // An idle climb keeps its own trial.
    TEST_ASSERT_EQUAL_UINT8(8, climbing.desired);
}

void early_downshift_tries_a_lower_sf_after_the_lock_count() {
    AdrParams early = kAdrParams;
    early.firstBeforeProbe = early.confirmations;
    TEST_ASSERT_TRUE(validAdrParams(early));
    for (const AdrParams* params : {&kAdrParams, static_cast<const AdrParams*>(&early)}) {
        AdrState state;
        state.desired = state.reservedSf = state.acknowledgedSf = 8;
        uint32_t frame = 1;
        AdrReview review{"observe"};
        while (review.decision != AdrDecision::DOWN && frame < 20)
            review = reviewAdr(state, AdrRule::MARGIN_EWMA, 8, frame++, {AdrOutcome::OK_FIRST, 0}, *params);
        TEST_ASSERT_EQUAL_INT(int(AdrDecision::DOWN), int(review.decision));
        TEST_ASSERT_EQUAL_UINT32(params->firstBeforeProbe, frame - 1);
    }
}

}

void setUp() {}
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
    RUN_TEST(recovery_probe_respects_airtime_deadline_and_cooldown);
    RUN_TEST(recovery_requires_a_matching_delivery_from_the_current_trial);
    RUN_TEST(fresh_session_climbs_after_one_miss);
    RUN_TEST(fresh_session_keeps_its_sf10_trial_until_the_deadline);
    RUN_TEST(sf10_trial_survives_one_loss_only_with_the_retry_option);
    RUN_TEST(sf10_trial_rolls_back_when_the_request_is_too_weak_for_sf10);
    RUN_TEST(request_start_picks_the_lowest_supported_sf_only_when_enabled);
    RUN_TEST(boosted_request_starts_a_fresh_session_at_sf10);
    RUN_TEST(boosted_request_with_an_sf9_margin_keeps_the_sf);
    RUN_TEST(early_downshift_tries_a_lower_sf_after_the_lock_count);
    return UNITY_END();
}
