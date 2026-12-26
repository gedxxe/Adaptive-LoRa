// SPDX-License-Identifier: GPL-3.0-only
// Frame-level experiment for the Gateway group selection policies (ADR-075,
// docs/research/README.md). Production code: Rotation::select,
// selectFreshness, packInOrder, PositionHistory, the frame reservation, the
// airtime equations, retry masks, the SF10 Request boost and the airtime
// accountant under the access rules of a regional profile. Model: the
// sources, the channel and its decode draws, and ideal software timing.
// MODEL-ONLY output, never RF evidence. Every policy of one run sees the
// same arrivals and, for each lattice frame and Client, the same draws.
#include "common/protocol/freshness_scheduler.h"
#include "common/radio/airtime_accountant.h"
#include "project_config.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

namespace {
using namespace adaptive_lora;
using namespace adaptive_lora::multiclient;

// ------------------------------------------------------------ random numbers

uint64_t mix(uint64_t x) {
    x += 0x9E3779B97F4A7C15ull;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    return x ^ (x >> 31);
}
struct Stream {
    uint64_t state;
    Stream(uint64_t a, uint64_t b = 0, uint64_t c = 0) : state(mix(mix(mix(a) ^ b) ^ c)) {}
    uint64_t next() { return mix(state += 0x9E3779B97F4A7C15ull); }
    double unit() { return double(next() >> 11) * (1.0 / 9007199254740992.0); }
    double normal() {
        const double u = std::max(unit(), 1e-12), v = unit();
        return std::sqrt(-2.0 * std::log(u)) * std::cos(6.283185307179586 * v);
    }
};

// ------------------------------------------------------------ scenario

enum class Policy : uint8_t {
    ROTATION, FRESHNESS, FR_COST, FR_NO_LEARN, FR_UNIFORM, FR_NO_REVISIT, FR_NO_GUARD, FR_NO_DELIVERY, MAX_AGE
};
struct PolicyInfo { Policy id; const char* name; };
constexpr PolicyInfo kPolicies[] = {
    {Policy::ROTATION, "ROTATION"},       {Policy::FRESHNESS, "FRESHNESS"},
    {Policy::FR_COST, "FR_COST"},         {Policy::FR_NO_LEARN, "FR_NO_LEARN"},
    {Policy::FR_UNIFORM, "FR_UNIFORM"},   {Policy::FR_NO_REVISIT, "FR_NO_REVISIT"},
    {Policy::FR_NO_GUARD, "FR_NO_GUARD"}, {Policy::FR_NO_DELIVERY, "FR_NO_DELIVERY"},
    {Policy::MAX_AGE, "MAX_AGE"},
};

enum class Traffic : uint8_t { HOMOGENEOUS, TWO_CLASS, LOG_UNIFORM, POISSON };
const char* const kTrafficNames[] = {"HOMOGENEOUS", "TWO_CLASS", "LOG_UNIFORM", "POISSON"};
enum class SfMix : uint8_t { SF7, MIXED };
const char* const kSfNames[] = {"SF7", "MIXED"};
enum class Handoff : uint8_t { FRESH, ONE_BEHIND };
const char* const kHandoffNames[] = {"FRESH", "ONE_BEHIND"};

struct Scenario {
    uint16_t clients = 16;
    regulatory::ProfileId profile = regulatory::ProfileId::US_FCC_15_249;
    Traffic traffic = Traffic::TWO_CLASS;
    SfMix sfMix = SfMix::MIXED;
    Handoff handoff = Handoff::FRESH;
    uint32_t seed = 1;
    double hours = 24;
    // Airtime that the firmware keeps free at each frame and packet admission, for its TX
    // watchdog (ERR-165). 0 gives the nominal airtime of the runs before iteration 088.
    uint32_t headroomUs = kTxTimeoutUs;
};

constexpr float kDecodeThreshold[]{-7.5f, -10.0f, -12.5f, -15.0f};  // SF7..SF10, dB; model values.
static_assert(sizeof(kDecodeThreshold) / sizeof(float) == phy::maxDataSf - phy::dataSf + 1, "One threshold per SF");
constexpr uint16_t kGateway = 1;
constexpr uint8_t kBudget = kDefaultPayloadCeiling;
constexpr unsigned kAgeBins = 8;  // Equal parts of the measured time.

struct Config {
    double periodS = 300;
    bool poisson = false;
    double phaseS = 0;
    uint8_t sf = kBaseSf;
    float snr = 0;
    uint8_t bytes = 32;
};

// Per-Client configuration, drawn from the seed only, so every policy of a
// run sees the same network.
std::vector<Config> network(const Scenario& s) {
    std::vector<Config> nodes(s.clients);
    Stream rng(s.seed, 0xC0FFEE, s.clients);
    const uint16_t fast = std::max<uint16_t>(1, uint16_t(s.clients / 5));
    for (uint16_t i = 0; i < s.clients; ++i) {
        auto& n = nodes[i];
        switch (s.traffic) {
            case Traffic::HOMOGENEOUS: n.periodS = 300; break;
            case Traffic::TWO_CLASS: n.periodS = i < fast ? 60 : 900; break;
            case Traffic::LOG_UNIFORM:
            case Traffic::POISSON: n.periodS = std::exp(std::log(60.0) + rng.unit() * std::log(3600.0 / 60.0)); break;
        }
        n.poisson = s.traffic == Traffic::POISSON;
        n.phaseS = rng.unit() * n.periodS;
        if (s.sfMix == SfMix::SF7) n.sf = kBaseSf;
        else {
            const double u = rng.unit();
            n.sf = uint8_t(kBaseSf + (u < 0.4 ? 0 : u < 0.7 ? 1 : u < 0.9 ? 2 : 3));
        }
        n.snr = kDecodeThreshold[n.sf - kBaseSf] + float(2.0 + 4.0 * rng.unit());
        n.bytes = uint8_t(8 + rng.next() % (kBudget - 7));
    }
    return nodes;
}

bool heard(double draw, float snr, uint8_t sf, bool burst) {
    const double overlap = burst ? 0.65 : 0.03;
    const double curve = 1.0 / (1.0 + std::exp((kDecodeThreshold[sf - kBaseSf] - snr) / 0.75));
    return draw < (1.0 - overlap) * curve;
}

// ------------------------------------------------------------ one run

struct Node {
    Config c;
    Stream arrivals{0};
    double nextArrival = 0;
    // Client buffer. FRESH: the newest sample, given to the port until a
    // turn commits it (ERR-109). ONE_BEHIND: the sample in the port and the
    // newest waiting one, as before ERR-109.
    bool has = false;
    double gen = 0;
    bool waiting = false;
    double waitGen = 0;
    AirtimeAccountant air;
    // Gateway state.
    PositionHistory history;
    uint8_t silent = 0;
    uint8_t hold = 0;
    uint32_t opportunity = 0;
    double freshest = 0;  // Generation time of the freshest delivered sample.
    uint32_t lastTurn = 0;
    double lastPollS = 0;
    // Metrics after the warm-up.
    double since = 0, area = 0, over = 0;
    uint64_t generated = 0, newDeliveries = 0, polls = 0, productive = 0;
    uint32_t maxGapTurns = 0;
    double maxGapS = 0;
    double clientTxS = 0;
    // Over the whole run: every gap, with the first wait and the gap that is open at the end.
    uint32_t maxGapAllTurns = 0, firstPollTurns = 0;
    double firstPollS = 0;
    bool deliveredByWarmup = false;
    double binArea[kAgeBins]{};
};

// Charges a packet at its slot. The accountant refuses a packet that starts while another is on air.
// The headroom is part of the admission and returns when the packet ends, as in RadioDriver.
void charge(AirtimeAccountant& air, uint64_t atUs, uint32_t packetUs, uint32_t headroomUs) {
    if (!air.admit(atUs, packetUs + headroomUs)) { std::fprintf(stderr, "reserved packet refused\n"); std::exit(3); }
    if (headroomUs) air.settle(atUs + packetUs, packetUs);
}

struct Result {
    double offeredPerH = 0, framesPerH = 0, deferredPerH = 0, meanGroup = 0, pollsPerH = 0, productiveShare = 0;
    double newPerH = 0, deliveryRatio = 0, meanAge = 0, p95Age = 0, maxAge = 0, meanOver = 0, maxOver = 0;
    double jain = 0, maxGapS = 0, gatewayTxSPerH = 0, clientTxSPerH = 0, selectUs = 0, selectMaxUs = 0;
    uint32_t maxGapTurns = 0, boundTurns = 0, sweep = 0;
    double gatewayUsedMaxS = 0, firstPollMaxS = 0, openGapMaxS = 0;
    uint32_t maxSweep = 0, maxBoundTurns = 0, maxGapAllTurns = 0, firstPollMaxTurns = 0, openGapMaxTurns = 0;
    unsigned lateFirstDelivery = 0;  // Clients without a delivery at the end of the warm-up.
    double ageBins[kAgeBins]{};
};

void advance(Node& n, double to, double from, double end) {
    const double a = std::max(n.since, from);
    if (to > a) {
        const double ageA = a - n.freshest, ageB = to - n.freshest;
        n.area += (ageA + ageB) / 2 * (to - a);
        const double limit = n.freshest + 2 * n.c.periodS;
        const double over = to - std::max(a, limit);
        if (over > 0) n.over += over;
        const double width = (end - from) / kAgeBins;
        for (unsigned i = unsigned((a - from) / width); i < kAgeBins; ++i) {
            const double low = std::max(a, from + i * width), high = std::min(to, from + (i + 1) * width);
            if (high > low) n.binArea[i] += ((low - n.freshest) + (high - n.freshest)) / 2 * (high - low);
            if (high >= to) break;
        }
    }
    n.since = std::max(n.since, to);
}

FreshnessParams paramsOf(Policy p) {
    FreshnessParams params;
    if (p == Policy::FR_COST) params.airtimeNormalized = true;
    if (p == Policy::FR_NO_LEARN) params.learnDemand = false;
    if (p == Policy::FR_UNIFORM) params.rateWeights = false;
    if (p == Policy::FR_NO_REVISIT) params.revisitFactor = 255;
    if (p == Policy::FR_NO_GUARD) params.saturationGuard = false;
    if (p == Policy::FR_NO_DELIVERY) params.deliveryWeights = false;
    return params;
}

Result run(const Scenario& s, Policy policy) {
    const auto* profile = regulatory::find(s.profile);
    const auto gatewayRules = regulatory::accessRules(*profile, true);
    const auto clientRules = regulatory::accessRules(*profile, false);
    const auto configs = network(s);
    const uint16_t n = s.clients;
    std::vector<Node> nodes(n);
    // The accountants charge the whole budget at boot; start one window and
    // two buckets later, when a fresh node may first transmit.
    const double windowS = gatewayRules.duty.active() ? double(gatewayRules.duty.windowUs) / 1e6 : 0;
    const double t0 = windowS ? windowS * (1.0 + 2.0 / AirtimeAccountant::kBucketsPerWindow) : 0;
    AirtimeAccountant gateway;
    gateway.configure(gatewayRules, 0);
    for (uint16_t i = 0; i < n; ++i) {
        auto& node = nodes[i];
        node.c = configs[i];
        node.arrivals = Stream(s.seed, 0xA77, i);
        node.nextArrival = t0 + node.c.phaseS;
        node.air.configure(clientRules, 0);
        node.freshest = t0;
        node.since = t0;
    }
    const double periodS = kAdaptivePeriodUs / 1e6;
    const uint32_t frames = uint32_t(s.hours * 3600 / periodS);
    const double from = t0 + 0.2 * frames * periodS;  // Warm-up: the first fifth is not counted.
    const double end = t0 + frames * periodS;
    // Shared interference: a two-state chain over lattice frames.
    std::vector<uint8_t> burst(frames + 2);
    {
        Stream b(s.seed, 0xB0057);
        bool on = false;
        for (auto& x : burst) { on = b.unit() < (on ? 0.82 : 0.035); x = on; }
    }
    Rotation rotation{n};
    const auto params = paramsOf(policy);
    uint32_t turns = 0, sent = 0, deferred = 0, places = 0;
    uint64_t gatewayTxUs = 0;
    double selectUs = 0, selectMaxUs = 0;
    uint32_t selections = 0;
    uint8_t profiles[kPopulationLimit], requestSfs[kPopulationLimit], resolved[kPopulationLimit], order[kPopulationLimit];
    for (uint16_t i = 0; i < n; ++i) profiles[i] = nodes[i].c.sf;
    for (uint16_t i = 0; i < n; ++i) requestSfs[i] = kControlSf;
    const uint32_t sweep = rotationSweepFrames(kGateway, kBudget, profiles, requestSfs, n);
    // The sweep with the Request SFs of each sent frame, computed again when they change.
    uint8_t sweepSfs[kPopulationLimit];
    std::copy(requestSfs, requestSfs + n, sweepSfs);
    uint32_t sweepNow = sweep, maxSweep = 0;
    double gatewayUsedMax = 0;

    for (uint32_t frame = 1; frame <= frames; ++frame) {
        const double t = t0 + (frame - 1) * periodS;
        const uint64_t nowUs = uint64_t(t * 1e6);
        // Arrivals up to the Beacon of this lattice point.
        for (auto& node : nodes) {
            while (node.nextArrival <= t) {
                const double g = node.nextArrival;
                if (g >= from) ++node.generated;
                if (s.handoff == Handoff::FRESH || !node.has) { node.has = true; node.gen = g; }
                else { node.waiting = true; node.waitGen = g; }
                node.nextArrival += node.c.poisson ? -std::log(std::max(node.arrivals.unit(), 1e-12)) * node.c.periodS
                                                   : node.c.periodS;
            }
        }
        // The Gateway's group for this lattice point, then the airtime admission.
        for (uint16_t i = 0; i < n; ++i)
            requestSfs[i] = boostRequest(nodes[i].silent) || nodes[i].hold ? phy::maxDataSf : kControlSf;
        Rotation probe = rotation;
        Roster roster;
        const auto clock0 = std::chrono::steady_clock::now();
        if (policy == Policy::ROTATION) roster = probe.select(kGateway, kBudget, profiles, requestSfs);
        else if (policy == Policy::MAX_AGE) {
            if (!resolveRequestSfs(profiles, requestSfs, n, resolved)) return {};
            for (uint16_t i = 0; i < n; ++i) order[i] = uint8_t(i);
            // The Gateway's own view: frames since the last accepted DATA.
            const auto age = [&](uint8_t p) {
                const auto last = nodes[p].history.lastDeliveryFrame;
                return last ? frame - last : frame + 1;
            };
            std::sort(order, order + n, [&](uint8_t a, uint8_t b) {
                if (age(a) != age(b)) return age(a) > age(b);
                return a < b;
            });
            roster = packInOrder(kGateway, kBudget, profiles, resolved, order, n);
        } else {
            PositionHistory h[kPopulationLimit];
            for (uint16_t i = 0; i < n; ++i) h[i] = nodes[i].history;
            roster = selectFreshness(kGateway, kBudget, profiles, requestSfs, h, n, frame, turns + 1, params);
        }
        const double took = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - clock0).count();
        selectUs += took;
        selectMaxUs = std::max(selectMaxUs, took);
        ++selections;
        if (!roster.count) { std::fprintf(stderr, "no group\n"); std::exit(3); }
        if (!gateway.reserveFrame(nowUs, gatewayFrameTxUs(roster.count), kAdaptivePeriodUs, s.headroomUs)) {
            ++deferred;
            continue;
        }
        rotation = probe;
        ++turns;
        ++sent;
        places += roster.count;
        if (!std::equal(requestSfs, requestSfs + n, sweepSfs)) {
            std::copy(requestSfs, requestSfs + n, sweepSfs);
            sweepNow = rotationSweepFrames(kGateway, kBudget, profiles, requestSfs, n);
        }
        maxSweep = std::max(maxSweep, sweepNow);
        uint8_t pos[kMaxClients];
        for (uint8_t k = 0; k < roster.count; ++k) {
            const uint16_t p = registryPosition(roster.nodes[k].id, kGateway);
            pos[k] = uint8_t(p);
            auto& node = nodes[p];
            ++node.opportunity;
            if (node.hold) --node.hold;
            node.history.turn(frame, turns);
            if (t >= from) {
                ++node.polls;
                if (node.lastTurn) {
                    node.maxGapTurns = std::max(node.maxGapTurns, turns - node.lastTurn);
                    node.maxGapS = std::max(node.maxGapS, t - node.lastPollS);
                }
            }
            if (!node.lastTurn) { node.firstPollTurns = turns; node.firstPollS = t - t0; }
            node.maxGapAllTurns = std::max(node.maxGapAllTurns, turns - node.lastTurn);
            node.lastTurn = turns;
            node.lastPollS = t;
        }
        // Beacon and Requests.
        const auto beaconUs = beaconAir(roster.count);
        charge(gateway, nowUs + kSignedDelayUs, beaconUs, s.headroomUs);
        const uint64_t beaconEndUs = nowUs + kSignedDelayUs + beaconUs;
        gatewayTxUs += beaconUs;
        const bool b = burst[frame];
        struct Draws { double snr, beacon, request, grant, data[kAttempts], feedback[kAttempts]; } d[kMaxClients];
        uint8_t requested = 0, granted = 0;
        double sentGen[kMaxClients]{};
        for (uint8_t k = 0; k < roster.count; ++k) {
            Stream draw(s.seed, frame, 0x1000 + pos[k]);
            auto& x = d[k];
            x.snr = draw.normal();
            x.beacon = draw.unit(); x.request = draw.unit(); x.grant = draw.unit();
            for (uint8_t r = 0; r < kAttempts; ++r) { x.data[r] = draw.unit(); x.feedback[r] = draw.unit(); }
            auto& node = nodes[pos[k]];
            const float snr = node.c.snr + float(x.snr);
            if (!node.has || !heard(x.beacon, snr, kControlSf, b)) continue;
            if (!node.air.reserveFrame(nowUs, clientFrameTxUs(node.c.bytes), kAdaptivePeriodUs, s.headroomUs)) continue;
            const uint8_t rsf = roster.nodes[k].requestSf;
            charge(node.air, beaconEndUs + roster.requestStart(k), requestAir(rsf), s.headroomUs);
            if (t >= from) node.clientTxS += requestAir(rsf) / 1e6;
            sentGen[k] = node.gen;  // Committed for this turn.
            if (!heard(x.request, snr, rsf, b)) continue;
            requested |= slotBit(k);
            node.history.request();
            if (t >= from) ++node.productive;
            if (rsf > requestSfFor(node.c.sf)) node.hold = kRequestBoostHold;
        }
        uint8_t delivered = 0, sentData = 0, knowsAccepted = 0;
        if (requested) {
            const auto grantUs = grantAir(roster.count);
            const uint64_t grantAtUs = beaconEndUs + roster.grantStart() + kSignedDelayUs;
            charge(gateway, grantAtUs, grantUs, s.headroomUs);
            gatewayTxUs += grantUs;
            Plan plan;
            plan.count = roster.count;
            for (uint8_t k = 0; k < roster.count; ++k) {
                const auto& node = nodes[pos[k]];
                plan.slots[k] = {uint32_t(requested & slotBit(k) ? 1 : 0), node.c.bytes, node.c.sf};
                if ((requested & slotBit(k)) && heard(d[k].grant, node.c.snr + float(d[k].snr), kControlSf, b))
                    granted |= slotBit(k);
            }
            const uint64_t dataAtUs = grantAtUs + grantUs;
            uint8_t mask = plan.activeMask(), clientMask = granted;
            for (uint8_t round = 0; round < kAttempts; ++round) {
                for (uint8_t k = 0; k < roster.count; ++k) {
                    const auto bit = slotBit(k);
                    if (!(mask & bit) || !(clientMask & bit)) continue;
                    if (!(granted & bit)) { std::fprintf(stderr, "DATA without a Grant\n"); std::exit(3); }
                    auto& node = nodes[pos[k]];
                    const auto air = dataAir(node.c.bytes, node.c.sf);
                    charge(node.air, dataAtUs + plan.dataStart(round, k, mask), air, s.headroomUs);
                    if (t >= from) node.clientTxS += air / 1e6;
                    sentData |= bit;
                    if (delivered & bit) continue;
                    if (!heard(d[k].data[round], node.c.snr + float(d[k].snr), node.c.sf, b)) continue;
                    delivered |= bit;
                    const double at = (dataAtUs + plan.dataStart(round, k, mask) + air) / 1e6;
                    node.history.delivery(frame);
                    if (sentGen[k] > node.freshest) {
                        advance(node, at, from, end);
                        node.freshest = sentGen[k];
                        node.deliveredByWarmup |= at <= from;
                        if (at >= from) ++node.newDeliveries;
                    }
                }
                const auto feedbackUs = feedbackAir(roster.count);
                charge(gateway, dataAtUs + plan.feedbackStart(round), feedbackUs, s.headroomUs);
                gatewayTxUs += feedbackUs;
                const uint8_t eligible = requested & ~delivered;
                const uint8_t next = round + 1 < kAttempts
                    ? retryMask(eligible, roster.count, nodes[pos[0]].opportunity, round) : 0;
                clientMask = 0;
                for (uint8_t k = 0; k < roster.count; ++k) {
                    const auto bit = slotBit(k);
                    if (!heard(d[k].feedback[round], nodes[pos[k]].c.snr + float(d[k].snr), kControlSf, b)) continue;
                    if ((sentData & bit) && (delivered & bit)) knowsAccepted |= bit;
                    if (next & granted & bit) clientMask |= bit;  // Without the Grant a Client knows no DATA slot.
                }
                mask = next;
            }
        }
        if (gateway.limited()) gatewayUsedMax = std::max(gatewayUsedMax, gateway.usedUs(0, nowUs + kAdaptivePeriodUs) / 1e6);
        // Client outcomes, as PayloadQueue settles them.
        for (uint8_t k = 0; k < roster.count; ++k) {
            const auto bit = slotBit(k);
            auto& node = nodes[pos[k]];
            node.silent = requested & bit ? 0 : uint8_t(std::min(255, node.silent + 1));
            if (!(sentData & bit)) continue;  // No DATA: the sample stays (and FRESH may replace it).
            if (s.handoff == Handoff::FRESH) {
                if ((knowsAccepted & bit) && node.gen == sentGen[k]) node.has = false;
            } else if ((knowsAccepted & bit) || node.waiting) {
                node.has = node.waiting;
                node.gen = node.waitGen;
                node.waiting = false;
            }
        }
    }
    for (auto& node : nodes) {
        advance(node, end, from, end);
        node.maxGapAllTurns = std::max(node.maxGapAllTurns, turns - node.lastTurn);
    }

    Result r;
    const double hours = (end - from) / 3600.0;
    const double span = end - from;
    std::vector<double> ages(n);
    double sumAge = 0, sumSq = 0;
    uint64_t generated = 0, fresh = 0, polls = 0, productive = 0;
    for (uint16_t i = 0; i < n; ++i) {
        const auto& node = nodes[i];
        ages[i] = node.area / span / node.c.periodS;
        sumAge += ages[i];
        sumSq += ages[i] * ages[i];
        const double over = node.over / span;
        r.meanOver += over / n;
        r.maxOver = std::max(r.maxOver, over);
        r.offeredPerH += 3600.0 / node.c.periodS;
        generated += node.generated;
        fresh += node.newDeliveries;
        polls += node.polls;
        productive += node.productive;
        r.maxGapTurns = std::max(r.maxGapTurns, node.maxGapTurns);
        r.maxGapS = std::max(r.maxGapS, node.maxGapS);
        r.clientTxSPerH += node.clientTxS / hours / n;
        r.maxGapAllTurns = std::max(r.maxGapAllTurns, node.maxGapAllTurns);
        r.firstPollMaxTurns = std::max(r.firstPollMaxTurns, node.lastTurn ? node.firstPollTurns : turns);
        r.firstPollMaxS = std::max(r.firstPollMaxS, node.lastTurn ? node.firstPollS : end - t0);
        r.openGapMaxTurns = std::max(r.openGapMaxTurns, turns - node.lastTurn);
        r.openGapMaxS = std::max(r.openGapMaxS, end - (node.lastTurn ? node.lastPollS : t0));
        r.lateFirstDelivery += !node.deliveredByWarmup;
        for (unsigned b = 0; b < kAgeBins; ++b) r.ageBins[b] += node.binArea[b] / (span / kAgeBins) / node.c.periodS / n;
    }
    std::vector<double> sorted = ages;
    std::sort(sorted.begin(), sorted.end());
    r.meanAge = sumAge / n;
    r.p95Age = sorted[std::min<size_t>(n - 1, size_t(std::ceil(0.95 * n)) - 1)];
    r.maxAge = sorted.back();
    r.jain = sumSq > 0 ? sumAge * sumAge / (n * sumSq) : 1;
    const double allHours = frames * periodS / 3600.0;
    r.framesPerH = sent / allHours;
    r.deferredPerH = deferred / allHours;
    r.meanGroup = sent ? double(places) / sent : 0;
    r.pollsPerH = polls / hours;
    r.productiveShare = polls ? double(productive) / polls : 0;
    r.newPerH = fresh / hours;
    r.deliveryRatio = generated ? double(fresh) / generated : 0;
    r.gatewayTxSPerH = gatewayTxUs / 1e6 / allHours;
    r.selectUs = selections ? selectUs / selections : 0;
    r.selectMaxUs = selectMaxUs;
    r.sweep = sweep;
    r.boundTurns = policy == Policy::ROTATION || policy == Policy::MAX_AGE
        ? 0 : uint32_t(std::max<uint32_t>(2, params.revisitFactor * sweep)) + n - 1;
    r.maxSweep = maxSweep;
    r.maxBoundTurns = r.boundTurns ? uint32_t(std::max<uint32_t>(2, params.revisitFactor * maxSweep)) + n - 1 : 0;
    r.gatewayUsedMaxS = gatewayUsedMax;
    return r;
}

const char* profileName(regulatory::ProfileId id) { return regulatory::find(id)->name; }

void header() {
    std::printf("MODEL-ONLY,clients,profile,traffic,sf_mix,handoff,seed,hours,policy,offered_per_h,frames_per_h,"
                "deferred_per_h,mean_group,polls_per_h,productive_share,new_per_h,delivery_ratio,mean_norm_age,"
                "p95_norm_age,max_norm_age,mean_over_2T,max_over_2T,jain,max_gap_turns,bound_turns,sweep_frames,"
                "max_gap_s,gateway_tx_s_per_h,client_tx_s_per_h,select_us,select_max_us,"
                "tx_headroom_s,gateway_used_max_s,max_sweep_frames,max_bound_turns,max_gap_all_turns,"
                "first_poll_max_turns,first_poll_max_s,open_gap_max_turns,open_gap_max_s,late_first_delivery");
    for (unsigned b = 1; b <= kAgeBins; ++b) std::printf(",age_bin_%u", b);
    std::printf("\n");
}

// Host time of one selectFreshness call over random registries, SFs, boosts
// and histories. The host clock can tick in milliseconds, so each input is
// selected kBenchRepeat times in one timed block and the block time is
// divided by the repeats: mean, 50th and 99th percentile and maximum over
// `calls` inputs per registry size. Host time only; the ESP32-S3 is NOT
// MEASURED.
constexpr unsigned kBenchRepeat = 100;
void bench(unsigned calls) {
    std::printf("MODEL-ONLY,bench,clients,inputs,repeats,mean_us,p50_us,p99_us,max_us\n");
    for (uint16_t n : {16, 64, 128}) {
        Stream rng(0xBE7C4, n);
        std::vector<double> took;
        took.reserve(calls);
        uint8_t profiles[kPopulationLimit], boosts[kPopulationLimit];
        PositionHistory history[kPopulationLimit];
        for (unsigned c = 0; c < calls; ++c) {
            const uint32_t frame = 1000 + uint32_t(rng.next() % 100000), turn = 100 + uint32_t(rng.next() % 20000);
            for (uint16_t i = 0; i < n; ++i) {
                profiles[i] = uint8_t(kBaseSf + rng.next() % 4);
                boosts[i] = rng.next() % 5 ? kControlSf : phy::maxDataSf;
                auto& h = history[i];
                h = PositionHistory{};
                h.lastTurn = uint32_t(rng.next() % turn);
                h.lastPollFrame = h.lastTurn ? uint32_t(rng.next() % (frame + 1)) : 0;
                h.lastDeliveryFrame = uint32_t(rng.next() % (frame + 1));
                h.polls = float(rng.unit() * 16);
                h.productive = h.polls * float(rng.unit());
                h.gapFrames = h.polls * float(rng.unit() * 200);
                h.requests = h.productive;
                h.delivered = h.requests * float(rng.unit());
            }
            unsigned members = 0;
            const auto start = std::chrono::steady_clock::now();
            for (unsigned r = 0; r < kBenchRepeat; ++r)
                members += selectFreshness(kGateway, kBudget, profiles, boosts, history, n, frame, turn).count;
            took.push_back(std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count() /
                           kBenchRepeat);
            if (!members) { std::fprintf(stderr, "no group\n"); std::exit(3); }
        }
        std::vector<double> sorted = took;
        std::sort(sorted.begin(), sorted.end());
        double sum = 0;
        for (double t : took) sum += t;
        std::printf("MODEL-ONLY,bench,%u,%u,%u,%.1f,%.1f,%.1f,%.1f\n", unsigned(n), calls, kBenchRepeat,
                    sum / calls, sorted[calls / 2], sorted[size_t(0.99 * (calls - 1))], sorted.back());
    }
}

int usage() {
    std::fprintf(stderr, "usage: freshness_model [--nominal-airtime] SEED HOURS CLIENTS PROFILE TRAFFIC SF_MIX HANDOFF [POLICY...]\n"
                         "       freshness_model --header\n"
                         "       freshness_model --bench CALLS\n");
    return 2;
}

template <typename E, size_t K>
bool parse(const char* text, const char* const (&names)[K], E& out) {
    for (size_t i = 0; i < K; ++i)
        if (!std::strcmp(text, names[i])) { out = E(i); return true; }
    return false;
}
}  // namespace

int main(int argc, char** argv) {
    if (argc == 2 && !std::strcmp(argv[1], "--header")) { header(); return 0; }
    if (argc == 3 && !std::strcmp(argv[1], "--bench")) {
        const auto calls = unsigned(std::strtoul(argv[2], nullptr, 10));
        if (calls < 100 || calls > 100000) return usage();
        bench(calls);
        return 0;
    }
    Scenario s;
    if (argc > 1 && !std::strcmp(argv[1], "--nominal-airtime")) {
        s.headroomUs = 0;
        --argc;
        ++argv;
    }
    if (argc < 8) return usage();
    s.seed = uint32_t(std::strtoul(argv[1], nullptr, 10));
    s.hours = std::strtod(argv[2], nullptr);
    s.clients = uint16_t(std::strtoul(argv[3], nullptr, 10));
    bool profileOk = false;
    for (const auto& p : regulatory::kProfiles)
        if (!std::strcmp(argv[4], p.name) && p.evidence == regulatory::Evidence::VERIFIED) {
            s.profile = p.id;
            profileOk = true;
        }
    if (!profileOk || !s.clients || s.clients > kPopulationLimit || !(s.hours > 0 && s.hours <= 24 * 60) ||
        !parse(argv[5], kTrafficNames, s.traffic) || !parse(argv[6], kSfNames, s.sfMix) ||
        !parse(argv[7], kHandoffNames, s.handoff))
        return usage();
    for (const auto& policy : kPolicies) {
        bool wanted = argc == 8;
        for (int i = 8; i < argc; ++i) wanted = wanted || !std::strcmp(argv[i], policy.name);
        if (!wanted) continue;
        const auto r = run(s, policy.id);
        std::printf("MODEL-ONLY,%u,%s,%s,%s,%s,%lu,%.1f,%s,%.2f,%.2f,%.2f,%.3f,%.2f,%.4f,%.2f,%.4f,%.4f,%.4f,%.4f,"
                    "%.4f,%.4f,%.4f,%lu,%lu,%lu,%.0f,%.3f,%.4f,%.1f,%.1f",
                    unsigned(s.clients), profileName(s.profile), kTrafficNames[unsigned(s.traffic)],
                    kSfNames[unsigned(s.sfMix)], kHandoffNames[unsigned(s.handoff)], static_cast<unsigned long>(s.seed),
                    s.hours, policy.name, r.offeredPerH, r.framesPerH, r.deferredPerH, r.meanGroup, r.pollsPerH,
                    r.productiveShare, r.newPerH, r.deliveryRatio, r.meanAge, r.p95Age, r.maxAge, r.meanOver,
                    r.maxOver, r.jain, static_cast<unsigned long>(r.maxGapTurns),
                    static_cast<unsigned long>(r.boundTurns), static_cast<unsigned long>(r.sweep), r.maxGapS,
                    r.gatewayTxSPerH, r.clientTxSPerH, r.selectUs, r.selectMaxUs);
        std::printf(",%g,%.3f,%lu,%lu,%lu,%lu,%.0f,%lu,%.0f,%u", s.headroomUs / 1e6, r.gatewayUsedMaxS,
                    static_cast<unsigned long>(r.maxSweep), static_cast<unsigned long>(r.maxBoundTurns),
                    static_cast<unsigned long>(r.maxGapAllTurns), static_cast<unsigned long>(r.firstPollMaxTurns),
                    r.firstPollMaxS, static_cast<unsigned long>(r.openGapMaxTurns), r.openGapMaxS, r.lateFirstDelivery);
        for (double age : r.ageBins) std::printf(",%.4f", age);
        std::printf("\n");
    }
    return 0;
}
