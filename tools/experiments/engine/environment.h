// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#pragma once

#include "scenario.h"

namespace experiment {
// SplitMix streams and Box-Muller transform from tools/freshness_model.cpp of commit c558ae8.
uint64_t mix(uint64_t x) {
    x += 0x9E3779B97F4A7C15ull;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    return x ^ (x >> 31);
}

enum Purpose : uint64_t {
    PERIOD = 1, DEADLINE, RF, PHASE, ARRIVAL, BURST, BYTES, ALOHA_DELAY,
    WALK, SHADOW, GILBERT, BLOCK_START, BLOCK_TIME, BLOCK_MEMBER, CLIENT_RESET,
    BEACON_RX = 32, REQUEST_RX, GRANT_RX, DATA_RX = 36, BITMAP_RX = 40,
    EXTRA_BEACON_LOSS = 48, EXTRA_GRANT_LOSS, EXTRA_BITMAP_LOSS = 52,
    BEACON_JITTER = 64, REQUEST_JITTER, GRANT_JITTER, DATA_JITTER = 68, BITMAP_JITTER = 72,
    LEASE_DELAY = 80, ABSENT_MEMBER, MACHINE_MEMBER, MACHINE_POWER, MACHINE_BOOT,
    GHOST_MEMBER, RATE_MEMBER, RATE_PHASE, SEQUENCE_JUMP, BOOT_DELAY,
    OPEN_FRAME = 96, OPEN_SLOT, RESCUE_CHANCE,
};

struct Stream {
    uint64_t state;
    Stream(uint64_t seed, uint64_t purpose, uint16_t client)
        : state(mix(mix(mix(seed) ^ purpose) ^ client)) {}
    uint64_t next() { return mix(state += 0x9E3779B97F4A7C15ull); }
    double unit() { return double(next() >> 11) * (1.0 / 9007199254740992.0); }
    double normal() {
        const double u = std::max(unit(), 1e-12), v = unit();
        return std::sqrt(-2 * std::log(u)) * std::cos(6.283185307179586 * v);
    }
    double exponential(double mean) { return -std::log(std::max(unit(), 1e-12)) * mean; }
};

Stream frameStream(uint64_t seed, uint64_t purpose, uint16_t client, uint32_t frame) {
    Stream rng(seed, purpose, client);
    rng.state = mix(rng.state ^ frame);
    return rng;
}

double nextTime(double t, double interval) {
    return t + std::max(kMinSeconds, interval);
}

// Provisional model values from tools/secure_rotation_model.cpp of commit c558ae8.
constexpr double kDecodeThreshold[]{-7.5, -10.0, -12.5, -15.0};
constexpr double kDecodeWidth = 0.75;
constexpr double kFixedMargin = 3;
constexpr double kAbsentSnr = -1000;  // The decode probability underflows to zero.
static_assert(sizeof(kDecodeThreshold) / sizeof(double) == phy::maxDataSf - kBaseSf + 1, "One threshold per SF");

struct ClientConfig {
    double period, deadline, startSnr;
    uint8_t sf;
};

ClientConfig configureClient(const Scenario& s, const SfPolicy& policy, uint64_t seed, uint16_t client) {
    const double mixDraw = Stream(seed, PERIOD, client).unit();
    double period = s.periodA;
    if (s.periodMix == PeriodMix::TWO_CLASS) period = mixDraw < s.fastShare ? s.periodA : s.periodB;
    if (s.periodMix == PeriodMix::LOG_UNIFORM)
        period = std::max(s.periodA, std::min(s.periodB, std::exp(std::log(s.periodA) +
            mixDraw * (std::log(s.periodB) - std::log(s.periodA)))));
    const double factor = s.deadlineMix
        ? (Stream(seed, DEADLINE, client).unit() < s.deadlineShare ? s.deadlineF1 : s.deadlineF2) : s.deadlineFactor;
    double snr = kDecodeThreshold[0] + s.margin;
    if (s.rf == Rf::SF_MIX) {
        double draw = Stream(seed, RF, client).unit();
        unsigned band = 0;
        while (band < 3 && draw >= s.sfWeights[band]) draw -= s.sfWeights[band++];
        snr = kDecodeThreshold[band] + kFixedMargin;
    }
    uint8_t sf = policy.fixedSf;
    if (!sf) {
        sf = kBaseSf;
        while (!policy.adaptive && sf < phy::maxDataSf && snr - kDecodeThreshold[sf - kBaseSf] < kFixedMargin) ++sf;
        sf = uint8_t(std::min<unsigned>(phy::maxDataSf, sf + s.fixedLinkStep));
    }
    return {period, period * factor, snr, sf};
}

struct Sample {
    uint64_t serial = 0, number = 0;  // The number is what the record header carries.
    double generatedAt = 0;
    uint8_t bytes = 0;
    uint32_t stream = 0;  // Boot in which it was taken.
    uint8_t sends = 0;    // Sends so far of an arm without acknowledgment.
    uint64_t line = 0;    // hold_newest: order in the line of the queued records.
};

class Source {
public:
    Source(const Scenario& s, uint64_t seed, uint16_t client, double period)
        : scenario_(s), period_(period), horizon_(s.hours * kSecondsPerHour),
          arrivals_(seed, ARRIVAL, client), transitions_(seed, BURST, client),
          payloads_(seed, BYTES, client), delay_(seed, ALOHA_DELAY, client), jumps_(seed, SEQUENCE_JUMP, client) {
        if (s.traffic == Traffic::PERIODIC)
            next_ = period * (s.evenPhases ? std::fmod(client * 0.6180339887498949, 1.0) : Stream(seed, PHASE, client).unit());
        else {
            if (s.traffic == Traffic::BURSTY) change_ = nextTime(0, transitions_.exponential(s.burstOffS));
            next_ = following(0);
        }
    }

    double next() const { return next_; }

    Sample take() {
        const double now = next_;
        const auto choices = unsigned(scenario_.payloadMax - scenario_.payloadMin) + 1;
        const auto bytes = uint8_t(scenario_.payloadMin + unsigned(payloads_.unit() * choices));
        next_ = following(now);
        if (scenario_.jumpsPerDay && jumps_.unit() < scenario_.jumpsPerDay * period_ / 86400) serial_ += scenario_.jumpSize;
        ++serial_;
        return {serial_, serial_, now, bytes};
    }

    // From each of these times on, the period is multiplied by the factor, then again not, and so on.
    void changeRate(std::vector<double> at, double factor, double phase) {
        changes_ = std::move(at), factor_ = factor, phase_ = phase;
        next_ = redrawn(0, next_);
    }

    double alohaDelay() {
        const double limit = scenario_.alohaDelayMaxS == kNever ? period_ : scenario_.alohaDelayMaxS;
        return delay_.unit() * limit;
    }

private:
    double periodAt(double now) const {
        return (std::upper_bound(changes_.begin(), changes_.end(), now) - changes_.begin()) % 2 ? period_ * factor_ : period_;
    }

    double redrawn(double now, double next) {
        for (;;) {
            const auto change = std::upper_bound(changes_.begin(), changes_.end(), now);
            if (change == changes_.end() || *change >= next) return next;
            now = *change;
            next = nextTime(now, scenario_.traffic == Traffic::PERIODIC ? phase_ * periodAt(now)
                                                                        : arrivals_.exponential(periodAt(now)));
        }
    }

    double following(double now) {
        if (!changes_.empty())
            return redrawn(now, nextTime(now, scenario_.traffic == Traffic::PERIODIC ? periodAt(now)
                                                                                     : arrivals_.exponential(periodAt(now))));
        if (scenario_.traffic == Traffic::PERIODIC) return nextTime(now, period_);
        if (scenario_.traffic == Traffic::POISSON) return nextTime(now, arrivals_.exponential(period_));
        for (;;) {
            const double candidate = nextTime(now, arrivals_.exponential(on_ ? period_ / scenario_.burstRateFactor : period_));
            if (std::min(candidate, change_) >= horizon_) return kNever;
            if (candidate < change_ || change_ == kNever) return candidate;
            now = change_;
            on_ = !on_;
            change_ = nextTime(now, transitions_.exponential(on_ ? scenario_.burstOnS : scenario_.burstOffS));
        }
    }

    const Scenario& scenario_;
    const double period_, horizon_;
    Stream arrivals_, transitions_, payloads_, delay_, jumps_;
    double next_ = 0, change_ = kNever;
    std::vector<double> changes_;
    double factor_ = 1, phase_ = 0;
    bool on_ = false;
    uint64_t serial_ = 0;
};

class Link {
public:
    Link(const Scenario& s, uint64_t seed, uint16_t client, double startSnr)
        : base_(startSnr), fadingDb_(s.fadingDb), walk_(seed, WALK, client), gilbert_(seed, GILBERT, client),
          blockStarts_(seed, BLOCK_START, client), blockTimes_(seed, BLOCK_TIME, client),
          walkStep_(s.walkSigma * std::sqrt(kFrameSeconds / kSecondsPerHour)),
          prolonged_(s.blockage == Blockage::PROLONGED && Stream(seed, BLOCK_MEMBER, client).unit() < s.blockShare) {
        if (s.blockage == Blockage::TEMPORARY && s.blockRate > 0)
            nextBlock_ = nextTime(0, blockStarts_.exponential(kSecondsPerHour / s.blockRate));
    }

    // The Client is off in [from, until): no packet passes in either direction.
    void remove(double from, double until) { absentFrom_ = from; absentUntil_ = until; }
    void power(std::vector<std::pair<double, double>> off, double bootDelay = 0) { off_ = std::move(off), bootDelay_ = bootDelay; }
    const std::vector<std::pair<double, double>>& off() const { return off_; }
    bool absent(double t) const {
        if (t >= absentFrom_ && t < absentUntil_) return true;
        for (const auto& o : off_) if (t >= o.first && t < o.second) return true;
        return false;
    }

    double nextPowerLoss(double t) const {
        const double removedAt = absentFrom_ > t ? absentFrom_ : kNever;
        for (const auto& o : off_) if (o.first > t) return std::min(o.first, removedAt);
        return removedAt;
    }

    bool booting(double t) const {
        if (bootDelay_) for (const auto& o : off_) if (t >= o.second && t < o.second + bootDelay_) return true;
        return false;
    }

    void advance(const Scenario& s, double t) {
        if (t > 0) {
            if (walkStep_) base_ += walkStep_ * walk_.normal();
            if (s.gilbertEnter || s.gilbertExit) bad_ = gilbert_.unit() < (bad_ ? 1 - s.gilbertExit : s.gilbertEnter);
        }
        while (nextBlock_ <= t) {
            blockUntil_ = std::max(blockUntil_, nextTime(nextBlock_, blockTimes_.exponential(s.blockMeanS)));
            nextBlock_ = nextTime(nextBlock_, blockStarts_.exponential(kSecondsPerHour / s.blockRate));
        }
        const bool blocked = t < blockUntil_ || (prolonged_ && t >= s.blockStartS && t - s.blockStartS < s.blockMeanS);
        margin_ = base_ - (bad_ ? s.gilbertDepth : 0) - (blocked ? s.blockDepth : 0);
        powered_ = !absent(t) && !booting(t);
    }

    double channelSnr(uint64_t seed, uint16_t client, uint32_t frame) const {
        return margin_ + fadingDb_ * frameStream(seed, SHADOW, client, frame).normal();
    }

    double snr(uint64_t seed, uint16_t client, uint32_t frame) const {
        return powered_ ? channelSnr(seed, client, frame)
                        : kAbsentSnr + frameStream(seed, SHADOW, client, frame).normal();
    }

private:
    double base_;
    const double fadingDb_;
    std::vector<std::pair<double, double>> off_;  // Without power in [first, second).
    double bootDelay_ = 0;
    Stream walk_, gilbert_, blockStarts_, blockTimes_;
    const double walkStep_;
    const bool prolonged_;
    bool bad_ = false, powered_ = true;
    double nextBlock_ = kNever, blockUntil_ = 0, margin_ = 0, absentFrom_ = kNever, absentUntil_ = kNever;
};

// `length` is the packet length in units of a scheduled DATA packet with 32 B, 81 B on air.
bool heard(const Scenario& s, uint64_t seed, uint32_t frame, uint16_t client, uint64_t purpose, uint8_t sf, double snr,
           double length = 1) {
    double probability = 1 / (1 + std::exp((kDecodeThreshold[sf - kBaseSf] + s.thresholdShiftDb - snr) / s.decodeWidthDb));
    if (s.lengthLoss) probability = std::pow(probability, length);
    if (purpose == DATA_RX) probability *= 1 - s.dataLoss;
    return frameStream(seed, purpose, client, frame).unit() < probability;
}
}  // namespace experiment
