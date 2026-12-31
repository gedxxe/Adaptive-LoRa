// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#pragma once

#include "beacon_frame.h"
#include <algorithm>
#include <cmath>

namespace adaptive_lora::demand_schedule {
using namespace beacon_frame;

constexpr float kPriorRate = 0.05f;  // Reports per frame before the first one: one in 5 min (v8), 2.5 min (v10).
// An empty slot of a Client that cannot announce is no loss: it had no sample with the probability e^-n, where n is the
// number of expected samples. Only n = 3 counts as one unanswered due poll,
// and n = 4 as silence.
constexpr float kQuietLoss = 3, kQuietSilent = 4;
constexpr uint8_t kNoHint = 0;
constexpr uint8_t kFarHint = 255;

struct Client {
    uint32_t lastPoll = 0, lastAnswer = 0, lastSample = 0, nextDue = 0, lastDue = 0;
    float rate = kPriorRate, missed = 0;
    uint16_t record = 0, lastTurn = 0;
    uint8_t delivery = 230, unanswered = 0, duePolls = 0, flags = 0;

    static constexpr uint8_t kKnownDue = 1, kSample = 2, kAnswer = 4, kPeriod = 8, kIrregular = 16;
    bool answered() const { return flags & kAnswer; }
    bool delivered() const { return flags & kSample; }
    bool knownDue() const { return flags & kKnownDue; }
    bool due(uint32_t frame) const { return knownDue() && !later(nextDue, frame); }
    // The last DATA announced no next sample. Such a Client is quiet for two mean periods in 13 % of the cases.
    bool irregular() const { return flags & kIrregular; }
    bool silent() const { return unanswered >= 2 && missed >= (irregular() ? kQuietSilent : 2.0f); }
};
static_assert(sizeof(Client) == 36, "Selector state per Client");

// Frames until the next sample is ready before the Beacon, counted from the start of this
// frame's Beacon. Counting from the slot would make a sample that is just late look lost.
inline uint8_t hint(uint64_t beaconUs, uint64_t nextUs, uint32_t periodUs = kAdaptivePeriodUs) {
    if (nextUs <= beaconUs) return 1;
    const auto gap = nextUs - beaconUs;
    return uint8_t(std::min<uint64_t>(kFarHint, 1 + (gap - 1) / periodUs));
}

// certain: an empty poll of a Client that announces nothing counts as a loss after so many expected samples.
inline void poll(Client& client, uint32_t frame, uint16_t turn, bool answered, bool useHint, uint8_t next,
                 float certain = 1) {
    const auto gap = frame - client.lastPoll;
    const float expected = client.rate * float(gap);
    const bool due = useHint && client.knownDue() ? client.due(frame) : client.missed + expected >= (client.irregular() ? kQuietLoss : certain);
    if (answered) {
        client.flags = uint8_t((client.flags & ~Client::kKnownDue) | Client::kAnswer);
        if (useHint && next && next != kFarHint) {
            client.nextDue = frame + next;
            client.flags |= Client::kKnownDue;
        }
        client.lastAnswer = frame;
        client.missed = 0;
        client.unanswered = client.duePolls = 0;
    } else {
        // Stay above the silence thresholds and preserve the phase modulo 2 and 3.
        client.unanswered = client.unanswered == UINT8_MAX ? UINT8_MAX - 5 : client.unanswered + 1;
        if (due) {
            client.missed += useHint && client.knownDue() ? std::max(expected, client.missed < 1 ? 1.0f : 0.0f)
                                                        : expected;
            if (client.irregular()) client.duePolls = uint8_t(std::min(client.missed / kQuietLoss, 255.0f));
            else if (client.duePolls != UINT8_MAX) ++client.duePolls;
        } else if (!useHint || !client.knownDue()) {
            client.missed += expected;
        }
    }
    if (answered || due) client.delivery = uint8_t((7 * unsigned(client.delivery) + (answered ? 259 : 0)) / 8);
    client.lastPoll = frame;
    client.lastTurn = turn;
}

// Record numbers have 16 bits. A number just below the last one is an old record of the queue, but after a long gap it is
// a new one: at the shortest sample interval fewer frames cannot hold half of the numbers.
constexpr uint32_t kNumberFrames = uint32_t(0x8000 * uint64_t(kMinHelloIntervalMs) * 1000 / v10::kFrameUs);
inline bool olderRecord(const Client& client, uint32_t frame, uint16_t record) {
    return uint16_t(record - client.record) >= 0x8000 && frame - client.lastSample < kNumberFrames;
}

// announced: the Client told the frame of its next sample. These times do not carry the delay of the slot, so
// their distance gives the period.
inline void sample(Client& client, uint32_t generated, uint16_t record, bool sameStream, bool announced = false,
                   bool interval = false) {
    if (client.delivered() && !later(generated, client.lastSample) && generated != client.lastSample) return;
    const uint16_t count = uint16_t(record - client.record);
    const bool next = client.delivered() && sameStream && count && count < 0x8000;
    announced = announced && client.knownDue();
    const uint32_t elapsed = announced && client.lastDue ? client.nextDue - client.lastDue : generated - client.lastSample;
    if (next && elapsed && elapsed < 0x80000000u) {
        const float seen = std::clamp(float(count) / elapsed, 1.0f / 65536, 16.0f);
        const bool first = announced && client.lastDue && !(client.flags & Client::kPeriod);
        if (client.irregular()) {
            // The mean of 1 / interval is far above the rate of random samples. The mean interval is not.
            const float n = std::min<float>(count, 4), cycle = 1 / client.rate;
            client.rate = std::clamp(1 / std::max(cycle + 0.125f * n * (float(elapsed) / count - cycle), 1e-2f), 1.0f / 65536, 16.0f);
        } else if (first) {
            client.rate = seen;
        } else if (interval && (!announced || seen > client.rate)) {
            // The mean of the interval. An old record next to a new one gives a very short interval, and the mean of the
            // rate would keep that peak (ERR-299).
            client.rate = 1 / (0.75f / client.rate + 0.25f / seen);
        } else {
            client.rate = 0.75f * client.rate + 0.25f * seen;
        }
        if (first) client.flags |= Client::kPeriod;
    }
    client.lastDue = announced ? client.nextDue : 0;
    client.lastSample = generated;
    client.record = record;
    client.flags |= Client::kSample;
}

// Data rate of one Client. The SNR of its DATA gives the SF, and an outer loop
// corrects the thresholds by unanswered due polls that DATA of the same boot follows.
// One SF up costs about 1.8 times the airtime. In a full frame the steps settle at one
// loss in three polls. In a frame with spare time airtime is free, and they settle at one in ten.
struct Link {
    float snr = 0, bias = 0;
    uint8_t sf = kControlSf;  // A Client that hears the Beacon probably also reaches the Gateway at its SF.
    bool heard = false;
};
struct LinkParams {
    float required[phy::maxDataSf - phy::dataSf + 1] = {-7.5f, -10.0f, -12.5f, -15.0f};
    float gain = 0.25f, lossDb = 0.1f, spareLossDb = 0.45f, answerDb = 0.05f, maxBias = 8.0f, lowerDb = 1.5f;
    float minBias = -4.0f;
    uint8_t probeEvery = 3;
    // Weighed steps, used if width > 0: slope of the decoding curve in dB, gain in dB, share of polls that
    // fail for other reasons than the SF, and margin over the corrected threshold in a table with spare time.
    float width = 0, step = 0.5f, floor = 0.2f, need = 2;
};
constexpr LinkParams kLink{};

// Probability that the SF decodes at the corrected margin.
inline float linkDecodes(const Link& link, uint8_t sf, const LinkParams& p) {
    return 1 / (1 + std::exp((p.required[sf - phy::dataSf] + link.bias - link.snr) / p.width));
}

inline void linkAnswer(Link& link, float snr, uint8_t sf, unsigned losses, bool sameBoot, bool spare, const LinkParams& p = kLink) {
    link.snr = link.heard ? link.snr + p.gain * (snr - link.snr) : snr;
    link.heard = true;
    // linkSf() raises the SF after two losses. A longer run counts as two: an outage moves the
    // thresholds little, and a Client whose link weakened for good still leaves a too low SF.
    const auto counted = sameBoot ? float(std::min(losses, 2u)) : 0.0f;
    if (p.width > 0) {
        // One gradient step of the likelihood of each poll. An answer or a loss that the margin
        // explains moves little, so a loss at a good margin is not taken for a weak link.
        for (unsigned i = 0; i < unsigned(counted); ++i) {
            const float decodes = linkDecodes(link, link.sf, p), answers = (1 - p.floor) * decodes;
            link.bias += p.step * answers * (1 - decodes) / (1 - answers);
        }
        link.bias = std::clamp(link.bias - p.step * (1 - linkDecodes(link, sf, p)), p.minBias, p.maxBias);
    } else {
        link.bias = std::clamp(link.bias + (spare ? p.spareLossDb : p.lossDb) * counted - p.answerDb, p.minBias, p.maxBias);
    }
    const float need = p.width > 0 && spare ? p.need : 0;  // In a full frame a longer slot takes the place of others.
    uint8_t best = phy::dataSf;
    while (best < phy::maxDataSf && link.snr - link.bias - need - (best < sf ? p.lowerDb : 0) < p.required[best - phy::dataSf]) ++best;
    link.sf = best;
}
// SF of the next slot. Silence raises it only while a sample was due. A Client that
// counts as silent may be off, so most probes keep the short slot of its last SF.
inline uint8_t linkSf(const Link& link, const Client& client, const LinkParams& p = kLink) {
    if (client.silent() || !link.heard) return client.unanswered % p.probeEvery == p.probeEvery - 1 ? phy::maxDataSf : link.sf;
    return uint8_t(std::min<unsigned>(phy::maxDataSf, link.sf + client.duePolls / 2));
}

struct Priority {
    uint16_t waited = 0;
    uint8_t tier = 0;
    float index = 0;
};

inline Priority priority(const Client& client, uint32_t frame, uint16_t turn, uint16_t sweep, bool useHint) {
    const auto waited = uint16_t(turn - client.lastTurn);
    const auto gap = frame - client.lastPoll;
    const auto silence = frame - client.lastAnswer;
    // Start serving oldest Clients one sweep ahead of the deadline.
    if (waited > sweep) return {waited, 3, 0};
    if (client.silent()) return {waited, uint8_t(uint64_t(gap) * 100 >= uint64_t(silence) * 15 ? 2 : 0), 0};
    const float age = float(client.delivered() ? frame - client.lastSample : frame + 1);
    const float rate = client.rate;
    const float chance = useHint && client.knownDue() ? float(client.due(frame))
        : -std::expm1(-rate * float(gap));
    const float window = std::min(float(gap), age);
    const float x = rate * window;
    const float z = useHint && client.knownDue() && client.due(frame)
        ? std::min(age, float(frame - client.nextDue))
        : x > 0.001f ? std::min(age, 1 / rate - window / std::expm1(x)) : window / 2;
    const float index = std::sqrt(rate) * chance * (client.delivery / 255.0f) * (age * age - z * z);
    return {waited, uint8_t(index > 0), index};
}

inline bool before(const Priority& x, const Priority& y, uint8_t a, uint8_t b) {
    if (x.tier != y.tier) return x.tier > y.tier;
    if (x.index != y.index) return x.index > y.index;
    if (x.waited != y.waited) return x.waited > y.waited;
    return a < b;
}

inline void order(const Client* clients, uint16_t count, uint32_t frame, uint16_t turn, uint16_t sweep,
                  bool useHint, uint8_t* positions) {
    if (!count) return;
    Priority scores[kPopulationLimit];
    for (uint16_t i = 0; i < count; ++i) {
        positions[i] = uint8_t(i);
        scores[i] = priority(clients[i], frame, turn, sweep, useHint);
    }
    std::sort(positions, positions + count, [&](uint8_t a, uint8_t b) {
        return before(scores[a], scores[b], a, b);
    });
}

class Pacer {
public:
    bool ready(uint64_t frame) const { return frame >= next_; }
    // Frames of pace that a Beacon in this frame would take in advance.
    uint32_t debt(uint64_t frame) const { return next_ > frame ? uint32_t(next_ - frame) : 0; }
    static constexpr uint64_t spacingFrames(uint32_t air, uint64_t window, uint64_t limit, uint32_t reserve,
                                            uint32_t periodUs = kAdaptivePeriodUs) {
        if (!air || !window || limit <= reserve) return 1;
        const auto cost = uint64_t(air) * window;
        const auto budget = (limit - reserve) * periodUs;
        return 1 + (cost - 1) / budget;
    }
    void sent(uint64_t frame, uint32_t air, uint64_t window, uint64_t limit, uint32_t reserve,
              uint32_t periodUs = kAdaptivePeriodUs) {
        if (!air || !window || limit <= reserve) return;
        // Round to the lattice after each transmission. One Beacon can be
        // ready after an idle interval. The rolling accountant also admits it.
        next_ = std::max(frame, next_) + spacingFrames(air, window, limit, reserve, periodUs);
    }

private:
    uint64_t next_ = 0;
};
}  // namespace adaptive_lora::demand_schedule
