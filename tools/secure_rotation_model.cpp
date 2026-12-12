// SPDX-License-Identifier: GPL-3.0-only
// Analytical channel experiment. The selector, airtime, retry masks and ADR
// rules are production code. Reception draws are a model, not radio timings.
#include "app/adr_policy.h"
#include "common/protocol/multiclient_protocol.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using namespace adaptive_lora;
using namespace adaptive_lora::multiclient;
struct Profile { const char* name; bool adaptive; AdrRule rule; };
constexpr Profile policies[]{
    {"FIXED_SF7", false, AdrRule::LEGACY}, {"DELIVERY_WINDOW", true, AdrRule::LEGACY},
    {"EWMA", true, AdrRule::MARGIN_EWMA}, {"KALMAN", true, AdrRule::MARGIN_KALMAN},
};
constexpr float decodeThreshold[]{-7.5f, -10.0f, -12.5f, -15.0f};
static_assert(sizeof(decodeThreshold) / sizeof(float) == phy::maxDataSf - phy::dataSf + 1);

struct Node {
    AdrState adr;
    uint32_t opportunity = 0;
    uint32_t receipt = 0;
    uint32_t delivered = 0;
    uint32_t served = 0;
};
struct Channel {
    float snr = 0;
    float requestSnr = 0;
    float beacon = 0, request = 0, grant = 0;
    float data[kAttempts]{}, feedback[kAttempts]{};
};
struct Report {
    unsigned offers = 0, requests = 0, first = 0, delivered = 0, attempts = 0;
    unsigned noDelivery = 0;
    uint64_t gatewayUs = 0, dataUs = 0, worstTail = 0;
    uint64_t maximumServiceGap = 0;
    std::vector<uint64_t> deliveryGaps;
};

bool heard(float draw, float snr, uint8_t sf, bool burst) {
    const float overlap = burst ? 0.65f : 0.03f;
    const float curve = 1.0f / (1.0f + std::exp((decodeThreshold[sf - kBaseSf] - snr) / 0.75f));
    return draw < (1.0f - overlap) * curve;
}

void sampleChannel(std::mt19937& rng, std::uniform_real_distribution<float>& draw,
                   std::normal_distribution<float>& noise, uint32_t frame,
                   uint16_t population, std::array<Channel, kPopulationLimit>& channel, bool& burst) {
    burst = draw(rng) < (burst ? 0.82f : 0.035f);
    for (uint16_t i = 0; i < population; ++i) {
        auto& link = channel[i];
        const bool blocked = i % 4 == 0 && (frame + 17 * i) % 180 < 60;
        link.snr = -2.0f - 1.4f * (i % 7) - (blocked ? 7.0f : 0.0f);
        link.requestSnr = link.snr + noise(rng);
        link.beacon = draw(rng);
        link.request = draw(rng);
        link.grant = draw(rng);
        for (uint8_t round = 0; round < kAttempts; ++round) {
            link.data[round] = draw(rng);
            link.feedback[round] = draw(rng);
        }
    }
}

void run(uint16_t population, uint32_t seed, uint32_t frames, Profile profile) {
    std::array<Node, kPopulationLimit> nodes;
    std::array<Channel, kPopulationLimit> channel;
    std::array<uint8_t, kPopulationLimit> sf;
    std::mt19937 rng(seed);
    std::uniform_real_distribution<float> draw(0, 1);
    std::normal_distribution<float> noise(0, 1);
    Report result;
    Rotation rotation{population};
    bool burst = false;
    constexpr uint8_t bytes = 32;
    constexpr uint64_t frameSeconds = kAdaptivePeriodUs / 1000000;

    for (uint32_t frame = 1; frame <= frames; ++frame) {
        sampleChannel(rng, draw, noise, frame, population, channel, burst);
        for (uint16_t i = 0; i < population; ++i) {
            const auto& state = nodes[i].adr;
            sf[i] = profile.adaptive ? std::max(state.desired, state.reservedSf) : kBaseSf;
        }
        const auto roster = rotation.select(1, bytes, sf.data());
        result.gatewayUs += beaconAir(roster.count);
        uint8_t requested = 0, granted = 0, delivered = 0, first = 0, eligible = 0;
        uint8_t selectedSf[kMaxClients]{};
        for (uint8_t slot = 0; slot < roster.count; ++slot) {
            const auto i = registryPosition(roster.nodes[slot].id, 1);
            auto& peer = nodes[i];
            const auto& link = channel[i];
            ++result.offers;
            ++peer.opportunity;
            if (peer.served)
                result.maximumServiceGap = std::max(result.maximumServiceGap, (frame - peer.served) * frameSeconds);
            peer.served = frame;
            if (profile.adaptive) expireAdrProbe(peer.adr, peer.opportunity);
            if (!heard(link.beacon, link.snr, kControlSf, burst) || !heard(link.request, link.snr, kControlSf, burst))
                continue;
            ++result.requests;
            requested |= slotBit(slot);
            if (profile.adaptive) {
                applyAdrReceipt(peer.adr, peer.receipt);
                // As MulticlientLink::trackAdrSession does for a validated Request.
                if (!peer.adr.lastRequest || peer.opportunity - peer.adr.lastRequest >= kAdrParams.idleFrames) {
                    resumeAdrAfterIdle(peer.adr, peer.opportunity);
                    startAdrFromRequest(peer.adr, link.requestSnr, peer.opportunity);
                }
                peer.adr.lastRequest = peer.opportunity;
                peer.adr.reservedSf = std::max(peer.adr.reservedSf, std::min(sf[i], peer.adr.desired));
            }
            selectedSf[slot] = std::min(sf[i], peer.adr.desired);
            if (heard(link.grant, link.snr, kControlSf, burst)) granted |= slotBit(slot);
        }
        if (requested) result.gatewayUs += grantAir(roster.count) + kAttempts * feedbackAir(roster.count);
        eligible = granted;
        for (uint8_t round = 0; requested && round < kAttempts; ++round) {
            for (uint8_t slot = 0; slot < roster.count; ++slot) {
                const auto bit = slotBit(slot);
                if (!(eligible & bit)) continue;
                const auto i = registryPosition(roster.nodes[slot].id, 1);
                ++result.attempts;
                result.dataUs += dataAir(bytes, selectedSf[slot]);
                if (heard(channel[i].data[round], channel[i].snr, selectedSf[slot], burst)) {
                    delivered |= bit;
                    if (!round) first |= bit;
                }
            }
            eligible = retryMask(requested & ~delivered, roster.count,
                                 nodes[registryPosition(roster.nodes[0].id, 1)].opportunity, round) & granted;
            for (uint8_t slot = 0; slot < roster.count; ++slot) {
                const auto i = registryPosition(roster.nodes[slot].id, 1);
                if (!heard(channel[i].feedback[round], channel[i].snr, kControlSf, burst)) eligible &= ~slotBit(slot);
                else if (delivered & slotBit(slot)) nodes[i].receipt = frame;
            }
        }
        for (uint8_t slot = 0; slot < roster.count; ++slot) {
            const auto bit = slotBit(slot);
            if (!(requested & bit)) continue;
            const auto i = registryPosition(roster.nodes[slot].id, 1);
            auto& peer = nodes[i];
            const bool accepted = delivered & bit;
            if (profile.adaptive)
                reviewAdr(peer.adr, profile.rule, selectedSf[slot], peer.opportunity,
                          {classifyAdr(true, true, accepted, (first & bit) == 0), channel[i].requestSnr});
            if (!accepted) continue;
            if (peer.delivered) result.deliveryGaps.push_back((frame - peer.delivered) * frameSeconds);
            peer.delivered = frame;
            peer.adr.deliveredFrame = frame;
            peer.adr.deliveredOpportunity = peer.opportunity;
            peer.adr.deliveredSf = selectedSf[slot];
            ++result.delivered;
            result.first += bool(first & bit);
        }
    }
    for (uint16_t i = 0; i < population; ++i) {
        result.noDelivery += !nodes[i].delivered;
        result.worstTail = std::max(result.worstTail, (frames - nodes[i].delivered) * frameSeconds);
    }
    std::sort(result.deliveryGaps.begin(), result.deliveryGaps.end());
    auto percentile = [&](size_t pct) {
        const auto n = result.deliveryGaps.size();
        return n ? result.deliveryGaps[(n * pct + 99) / 100 - 1] : 0;
    };
    std::cout << population << ',' << profile.name << ',' << result.offers << ',' << result.requests << ','
              << result.first << ',' << result.delivered << ',' << result.attempts << ',' << result.noDelivery << ','
              << result.maximumServiceGap << ',' << percentile(50) << ',' << percentile(95) << ','
              << percentile(100) << ',' << result.worstTail << ',' << result.gatewayUs << ',' << result.dataUs << '\n';
}

// Capacity-grid timing inputs are hypothetical upper bounds, in microseconds.
struct GuardBudgets {
    uint32_t radio, signing, verification, symmetric;

    uint32_t slot() const { return radio + 2 * symmetric; }
    uint32_t signedSlip() const { return signing + 2 * (radio / 4); }
    uint32_t afterActualControl() const { return verification + radio / 2; }
};
constexpr GuardBudgets stock{kRadioGuardUs, secure::signingBudgetUs,
                             secure::verificationBudgetUs, secure::cryptoTxBudgetUs};
constexpr GuardBudgets tight{20000, 140000, 120000, 10000};
constexpr GuardBudgets medium{40000, 160000, 200000, 20000};
constexpr uint32_t capacityTickSeconds = kAdaptivePeriodUs / 1000000;
constexpr uint8_t capacityBytes = 32;

struct CapacityOption {
    const char* name;
    GuardBudgets guards = stock;
    uint32_t periodTicks = 1;
    uint8_t attempts = kAttempts;
    uint8_t bitmaps = kAttempts;
    bool tags = false;
};
const CapacityOption capacityOptions[]{
    {"baseline"},
    {"guards-medium", medium},
    {"guards-tight", tight},
    {"fewer-bitmaps", stock, 1, 2, 3},
    {"tags-small", stock, 1, kAttempts, kAttempts, true},
    {"period-30", stock, 2},
    {"medium-fewer", medium, 1, 2, 3},
    {"medium-30", medium, 2},
    {"fewer-30", stock, 2, 2, 3},
    {"medium-fewer-30", medium, 2, 2, 3},
};

struct FrameCost {
    uint32_t beacon, grant, bitmap, reservation, maxClientTx;
};

FrameCost frameCost(const Plan& plan, const CapacityOption& option) {
    const auto count = plan.count;
    // Pairwise 16 B tags replace one 64 B signature only when shorter.
    const auto tags = count * secure::tagBytes;
    const auto saved = option.tags && tags < secure::signatureBytes ? secure::signatureBytes - tags : 0;
    const auto beacon = airAtSf(kHeaderSize + rosterBytes(count) + secure::epochBytes
                               + secure::signatureBytes - saved, kControlSf);
    const auto grant = airAtSf(kHeaderSize + grantBytes(count) + count * secure::echoBytes
                              + secure::signatureBytes - saved, kControlSf);
    const auto bitmap = airAtSf(kHeaderSize + feedbackBytes(count) + secure::signatureBytes - saved, kControlSf);
    const auto slot = option.guards.slot();
    const auto slip = option.guards.signedSlip();
    const auto after = option.guards.afterActualControl();
    uint32_t requestSpan = 0, dataSpan = 0, maxClientTx = 0;
    std::array<uint32_t, kMaxClients> dataSlots{};
    for (uint8_t i = 0; i < count; ++i) {
        const auto& entry = plan.slots[i];
        const auto request = requestAir(requestSfFor(entry.sf));
        const auto data = dataAir(entry.bytes, entry.sf);
        requestSpan += request + slot;
        dataSlots[i] = data + slot;
        dataSpan += dataSlots[i];
        maxClientTx = std::max(maxClientTx, request + option.attempts * data);
    }
    std::sort(dataSlots.begin(), dataSlots.end(), std::greater<uint32_t>{});
    uint32_t retrySpan = 0;
    for (uint8_t i = 0; i < poolLimit(count); ++i) retrySpan += dataSlots[i];
    const auto guardBeforeBitmap = slot;
    const auto guardAfterBitmap = after + slip;
    const auto reservation = 2 * (after + slip) + beacon + requestSpan + slot + grant + dataSpan
        + (option.attempts - 1) * retrySpan
        + option.bitmaps * (guardBeforeBitmap + bitmap + guardAfterBitmap) + kAdaptiveTailUs;
    return {beacon, grant, bitmap, reservation, maxClientTx};
}

struct CapacityGroup {
    uint16_t first;
    uint8_t count;
    FrameCost cost;
};

using SfMap = std::array<uint8_t, kPopulationLimit>;
std::vector<CapacityGroup> capacitySweep(uint16_t population, const SfMap& sf,
                                         const CapacityOption& option) {
    std::vector<CapacityGroup> groups;
    Rotation production{population};
    const bool baseline = &option == &capacityOptions[0];
    for (uint16_t first = 0; first < population;) {
        Plan plan;
        CapacityGroup group{first, 0, {}};
        const auto period = option.periodTicks * kAdaptivePeriodUs;
        for (uint8_t slot = 0; slot < kMaxClients && first + slot < population; ++slot) {
            plan.count = slot + 1;
            plan.slots[slot] = {1, capacityBytes, sf[first + slot]};
            const auto cost = frameCost(plan, option);
            if (baseline && cost.reservation != reservationUs(plan) + kAdaptiveTailUs)
                throw std::logic_error("baseline capacity calendar differs from production");
            if (cost.reservation > period) break;
            group = {first, plan.count, cost};
        }
        if (!group.count) throw std::logic_error("capacity option cannot fit a single Client");
        if (baseline && production.select(1, capacityBytes, sf.data()).count != group.count)
            throw std::logic_error("baseline capacity packing differs from production");
        groups.push_back(group);
        first += group.count;
    }
    return groups;
}

struct FeedbackResult { uint8_t retry, confirmed; };

FeedbackResult applyFeedback(uint8_t requested, uint8_t granted, uint8_t accepted, uint8_t heardMask,
                             uint8_t count, uint32_t frame, uint8_t round, uint8_t attempts) {
    uint8_t retry = 0;
    if (round + 1 < attempts)
        retry = retryMask(requested & ~accepted, count, frame, round) & granted & heardMask;
    return {retry, uint8_t(accepted & heardMask)};
}

// Exercise every single bitmap erasure for the reduced calendar. A primary
// miss only gets a retry with permission; its next sweep offer still exists.
bool reducedFeedbackRecovers() {
    for (uint8_t erased = 0; erased < 3; ++erased) {
        for (bool primaryAccepted : {false, true}) {
            uint8_t accepted = primaryAccepted;
            uint8_t confirmed = 0;
            for (uint8_t round = 0; round < 3; ++round) {
                const auto feedback = applyFeedback(1, 1, accepted, round != erased, 1, 1, round, 2);
                confirmed |= feedback.confirmed;
                if ((round || round == erased || accepted) && feedback.retry) return false;
                accepted |= feedback.retry;  // Model successful DATA if the retry was authorized.
            }
            const bool expected = primaryAccepted || erased != 0;
            if (bool(accepted) != expected || bool(confirmed) != expected) return false;
        }
    }
    return true;
}

struct Gaps {
    uint32_t last = 0;
    std::vector<uint32_t> observed;

    void record(uint32_t tick) {
        if (last) observed.push_back((tick - last) * capacityTickSeconds);
        last = tick;
    }
};

uint32_t percentile(const std::vector<uint32_t>& sorted, size_t pct) {
    return sorted.empty() ? 0 : sorted[(sorted.size() * pct + 99) / 100 - 1];
}

void printGaps(std::vector<Gaps>& perClient, uint32_t ticks) {
    std::vector<uint32_t> pool, clientP95;
    uint32_t worstTail = 0;
    unsigned noEvent = 0, noGap = 0;
    for (auto& gaps : perClient) {
        noEvent += !gaps.last;
        noGap += gaps.observed.empty();
        worstTail = std::max(worstTail, (ticks - gaps.last) * capacityTickSeconds);
        std::sort(gaps.observed.begin(), gaps.observed.end());
        if (!gaps.observed.empty()) clientP95.push_back(percentile(gaps.observed, 95));
        pool.insert(pool.end(), gaps.observed.begin(), gaps.observed.end());
    }
    std::sort(pool.begin(), pool.end());
    std::sort(clientP95.begin(), clientP95.end());
    std::cout << ',' << percentile(pool, 50) << ',' << percentile(pool, 95) << ',' << percentile(pool, 100)
              << ',' << percentile(clientP95, 50) << ',' << percentile(clientP95, 95)
              << ',' << noEvent << ',' << noGap << ',' << worstTail;
}

void runCapacity(uint16_t population, uint32_t seed, uint32_t ticks, uint8_t fixedSf,
                 const CapacityOption& option) {
    SfMap sf{};
    if (fixedSf) sf.fill(fixedSf);
    else {
        for (uint16_t i = 0; i < population; ++i) sf[i] = kBaseSf + i % (phy::maxDataSf - kBaseSf + 1);
        std::mt19937 mixRng(seed);
        std::shuffle(sf.begin(), sf.begin() + population, mixRng);
    }
    const auto groups = capacitySweep(population, sf, option);
    std::array<Channel, kPopulationLimit> channel;
    std::mt19937 rng(seed);
    std::uniform_real_distribution<float> draw(0, 1);
    std::normal_distribution<float> noise(0, 1);
    bool burst = false;
    std::vector<Gaps> delivery(population), confirmation(population);
    uint32_t frame = 0, maxGatewayTx = 0, maxClientTx = 0, maxReservation = 0;
    uint8_t maxGroup = 0;
    uint64_t gatewayUs = 0, clientUs = 0;
    unsigned deliveries = 0, confirmations = 0;
    for (const auto& group : groups) {
        maxGroup = std::max(maxGroup, group.count);
        const auto& cost = group.cost;
        maxGatewayTx = std::max(maxGatewayTx, cost.beacon + cost.grant + option.bitmaps * cost.bitmap);
        maxClientTx = std::max(maxClientTx, cost.maxClientTx);
        maxReservation = std::max(maxReservation, cost.reservation);
    }
    for (uint32_t tick = 1; tick <= ticks; ++tick) {
        sampleChannel(rng, draw, noise, tick, population, channel, burst);
        if ((tick - 1) % option.periodTicks) continue;
        const auto& group = groups[frame++ % groups.size()];
        gatewayUs += group.cost.beacon;
        uint8_t requested = 0, granted = 0, accepted = 0, confirmed = 0;
        for (uint8_t slot = 0; slot < group.count; ++slot) {
            const auto i = group.first + slot;
            const auto& link = channel[i];
            const auto requestSf = requestSfFor(sf[i]);
            if (!heard(link.beacon, link.snr, kControlSf, burst)) continue;
            clientUs += requestAir(requestSf);
            if (!heard(link.request, link.snr, requestSf, burst)) continue;
            requested |= slotBit(slot);
            if (heard(link.grant, link.snr, kControlSf, burst)) granted |= slotBit(slot);
        }
        if (!requested) continue;
        gatewayUs += group.cost.grant + option.bitmaps * group.cost.bitmap;
        uint8_t eligible = granted;
        for (uint8_t round = 0; round < option.bitmaps; ++round) {
            uint8_t heardMask = 0;
            for (uint8_t slot = 0; slot < group.count; ++slot) {
                const auto i = group.first + slot;
                const auto& link = channel[i];
                const auto bit = slotBit(slot);
                if (eligible & bit) {
                    clientUs += dataAir(capacityBytes, sf[i]);
                    if (heard(link.data[round], link.snr, sf[i], burst)) accepted |= bit;
                }
                if (heard(link.feedback[round], link.snr, kControlSf, burst)) heardMask |= bit;
            }
            const auto feedback = applyFeedback(requested, granted, accepted, heardMask,
                                                group.count, frame, round, option.attempts);
            eligible = feedback.retry;
            confirmed |= feedback.confirmed;
        }
        for (uint8_t slot = 0; slot < group.count; ++slot) {
            if (accepted & slotBit(slot)) {
                delivery[group.first + slot].record(tick);
                ++deliveries;
            }
            if (confirmed & slotBit(slot)) {
                confirmation[group.first + slot].record(tick);
                ++confirmations;
            }
        }
    }
    const auto periodSeconds = option.periodTicks * capacityTickSeconds;
    const auto mix = fixedSf ? "SF" + std::to_string(fixedSf) : "balanced";
    std::cout << population << ',' << mix << ',' << option.name << ',' << periodSeconds << ','
              << groups.size() << ',' << groups.size() * periodSeconds << ',' << unsigned(maxGroup)
              << ',' << maxReservation << ',' << maxGatewayTx << ',' << maxClientTx
              << ',' << gatewayUs << ',' << clientUs << ',' << deliveries << ',' << confirmations;
    printGaps(delivery, ticks);
    printGaps(confirmation, ticks);
    std::cout << '\n';
}

void runCapacityGrid(uint32_t seed, uint32_t ticks) {
    if (!reducedFeedbackRecovers()) throw std::logic_error("reduced bitmap recovery invariant failed");
    std::cout << "MODEL-ONLY,capacity,seed=" << seed << ",channel_ticks=" << ticks << ",tick_s="
              << capacityTickSeconds << ",reduced_single_erasure_check=pass\n";
    std::cout << "population,mix,option,period_s,sweep_frames,sweep_s,max_group,max_calendar_us,"
                 "max_gateway_frame_tx_us,max_client_frame_tx_us,gateway_tx_us,client_tx_us,"
                 "deliveries,confirmations,delivery_p50_s,delivery_p95_s,delivery_max_s,client_delivery_p95_median_s,"
                 "client_delivery_p95_p95_s,no_delivery,no_delivery_gap,delivery_max_censored_tail_s,"
                 "confirmation_p50_s,confirmation_p95_s,confirmation_max_s,client_confirmation_p95_median_s,"
                 "client_confirmation_p95_p95_s,no_confirmation,no_confirmation_gap,confirmation_max_censored_tail_s\n";
    for (auto population : {16, 64, 128}) {
        for (uint8_t sf : {7, 8, 9, 10, 0}) {
            for (const auto& option : capacityOptions) {
                if (population == 128 || &option == &capacityOptions[0])
                    runCapacity(static_cast<uint16_t>(population), seed, ticks, sf, option);
            }
        }
    }
}
}

int main(int argc, char** argv) {
    if (argc != 3 && argc != 4) return 2;
    const auto seed = uint32_t(std::strtoul(argv[1], nullptr, 10));
    const auto frames = uint32_t(std::strtoul(argv[2], nullptr, 10));
    if (!frames || frames > 57600) return 2;
    if (argc == 4) {
        if (std::string(argv[3]) != "capacity") return 2;
        runCapacityGrid(seed, frames);
        return 0;
    }
    std::cout << "MODEL-ONLY,seed=" << seed << ",frames=" << frames << '\n';
    std::cout << "population,rule,offered,requested,first,delivered,data_attempts,never_delivered,"
                 "max_service_gap_s,p50_delivery_gap_s,p95_delivery_gap_s,max_delivery_gap_s,max_censored_tail_s,"
                 "gateway_tx_us,client_data_tx_us\n";
    for (auto population : {8, 70, 84, 128})
        for (const auto& policy : policies) run(uint16_t(population), seed, frames, policy);
}
