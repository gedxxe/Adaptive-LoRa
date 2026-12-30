// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#include "environment.h"
#include "report.h"
#include "common/protocol/freshness_scheduler.h"
#include "common/protocol/demand_schedule.h"
#include "common/radio/airtime_accountant.h"

#include <array>
#include <bitset>
#include <chrono>
#include <queue>
#include <unordered_set>
#include <utility>

namespace experiment {
using Clock = std::chrono::steady_clock;
constexpr uint16_t kGatewayStream = kPopulationLimit;

struct Anchor {
    size_t session = 0;
    uint32_t lattice = 0;
    double start = 0, acceptedAt = 0;
};

// Burst of the transmit account: the longest packet of the role and the watchdog reserve. 0 keeps the rolling window.
uint32_t clientBurst(const Scenario& s) {
    return s.pacedDuty ? beacon_frame::dataAir(s.ceiling, phy::maxDataSf) + s.txReserveUs : 0;
}
uint32_t gatewayBurst(const Scenario& s) { return s.pacedDuty ? airAtSf(kRadioPacketLimit, kControlSf) + s.txReserveUs : 0; }
// Frames from one packet to the next at the rate that the account sustains.
struct Pace {
    uint64_t windowUs, limitUs;
    uint32_t reserveUs;
};
Pace paceOf(const AirtimeAccountant& account, const Scenario& s) {
    if (account.paceUs(0) == account.limitUs(0)) return {account.windowUs(0), account.limitUs(0), s.txReserveUs};
    return {account.paceWindowUs(0), account.paceUs(0), 0};
}
uint64_t paceFrames(const Pace& pace, uint32_t air, uint32_t periodUs = kAdaptivePeriodUs) {
    return demand_schedule::Pacer::spacingFrames(air, pace.windowUs, pace.limitUs, pace.reserveUs, periodUs);
}

struct Node {
    ClientConfig config;
    Source source;
    Link link;
    Stream resets;
    double resetMean, nextReset, lastReset = -1;
    AirtimeAccountant air;
    ClientStats stats;
    Sample pending;
    std::vector<Sample> behind;  // Behind the head of the FIFO.
    Sample held;                 // hold_newest: the sample that the full queue refused last, in RAM.
    uint8_t oldestTurns = 0;     // hold_newest: DATA that the line has before the newest sample.
    uint64_t lastHeld = 0;       // extra_turn: the held sample that was sent last,
    bool extraTaken = false;     // and whether this block of turns of the line has had its extra turn.
    uint64_t lines = 0;
    unsigned skipped = 0;        // Refused samples since the last queued one.
    uint64_t numbers = 0;
    Anchor anchor;
    uint32_t boot = 1, receipt = 0;
    uint64_t acceptedSerial = 0;
    std::unordered_set<uint64_t> delivered;  // Used with newest_first.
    bool absent = false;

    Node(const Scenario& s, const SfPolicy& policy, uint64_t seed, uint16_t position)
        : config(configureClient(s, policy, seed, position)), source(s, seed, position, config.period),
          link(s, seed, position, config.startSnr), resets(seed, CLIENT_RESET, position),
          resetMean(s.restartsPerDay > 0 ? 86400 / s.restartsPerDay : kNever),
          nextReset(resetMean < kNever ? nextTime(0, resets.exponential(resetMean)) : kNever) {
        air.configure(s.clientRules, 0, clientBurst(s));
        stats.finalSf = config.sf;
        stats.period = config.period;
    }

    void reset(const Scenario& s, double t) {
        air.configure(s.clientRules, micros(t), clientBurst(s));
        if (!s.keepSample) pending = Sample{}, behind.clear();
        held = Sample{};
        numbers = skipped = 0;
        oldestTurns = 0;
        lines = 0;  // The restart reads the store in its own order.
        pending.line = 0;
        for (auto& x : behind) x.line = ++lines;
        lastReset = stats.pendingRestart = t;
        nextReset = nextTime(t, resets.exponential(resetMean));
        for (const auto& o : link.off()) if (o.second > t) { nextReset = o.second; break; }
        anchor = Anchor{};
        receipt = 0;
        ++boot;
    }

    Sample generate(const Measure& measure) {
        const auto sample = source.take();
        stats.offer(measure, sample.generatedAt, sample.bytes);
        return sample;
    }

    void advance(const Scenario& s, const Measure& measure, double through) {
        while (std::min(source.next(), nextReset) <= through && std::min(source.next(), nextReset) < measure.end) {
            if (nextReset <= source.next()) reset(s, nextReset);
            else {
                auto sample = generate(measure);
                sample.stream = boot;
                // Without power the source goes on, but it may not replace the kept sample.
                if (s.keepSample && link.absent(sample.generatedAt)) continue;
                store(s, sample);
            }
        }
    }

    void store(const Scenario& s, Sample sample) {
        if (!s.queueDepth) {
            pending = sample;
            return;
        }
        sample.number = ++numbers;
        // A record that waits only for a repeat makes room for a new one.
        if (pending.serial && behind.size() + 1 >= s.queueDepth) {
            if (pending.sends) sent();
            else {
                const auto it = std::find_if(behind.begin(), behind.end(), [](const Sample& x) { return x.sends != 0; });
                if (it != behind.end()) behind.erase(it);
            }
        }
        if (!pending.serial || behind.size() + 1 < s.queueDepth) {
            sample.line = ++lines;
            if (pending.serial) behind.push_back(sample);
            else pending = sample;
            held = Sample{};  // It is older.
            skipped = 0;
        } else if ((!s.countRefused && !s.holdNewest) || skipped >= RecordNumbers::kMaxSkipped) --numbers;  // As RecordNumbers::skip().
        else {
            ++skipped;
            if (s.holdNewest) held = sample;
        }
    }

    // Next record of an arm without ACK: first the ones never sent, then those with a repeat left.
    Sample next(bool newestFirst) const {
        Sample best = pending;
        for (const auto& x : behind)
            if (!x.sends == !best.sends ? newestFirst : !x.sends) best = x;
        if (held.serial && (!held.sends || best.sends)) best = held;
        return best;
    }

    // Counts a send. The record leaves the queue after the last one.
    void countSend(uint64_t serial, unsigned limit) {
        auto* record = held.serial == serial ? &held : &pending;
        for (auto& x : behind) if (x.serial == serial) record = &x;
        if (record->serial == serial && ++record->sends >= limit) finish(serial);
    }

    // A record without an ACK goes behind the others: the Gateway may have it already.
    void requeue(uint64_t serial) {
        if (pending.serial == serial) pending.line = ++lines;
        for (auto& x : behind) if (x.serial == serial) x.line = ++lines;
    }

    // A record leaves the queue wherever it stands.
    void finish(uint64_t serial) {
        if (held.serial == serial) held = Sample{};
        if (pending.serial == serial) return sent();
        for (auto it = behind.begin(); it != behind.end(); ++it) if (it->serial == serial) { behind.erase(it); return; }
    }

    // True for the first acceptance of a record. Only newest first can deliver a record after a newer one.
    bool distinct(const Scenario& s, uint64_t serial) {
        if (s.newestFirst) return delivered.insert(serial).second;
        if (serial <= acceptedSerial) return false;
        acceptedSerial = serial;
        return true;
    }

    void sent() {
        pending = Sample{};
        if (behind.empty()) return;
        pending = behind.front();
        behind.erase(behind.begin());
    }

    double radioStop(double start) const {
        if (link.absent(start) || link.booting(start)) return start;
        return std::min(link.nextPowerLoss(start), nextReset);
    }

    bool acceptBeacon(const Scenario& s, size_t session, uint32_t lattice, double start, double end) {
        if (lastReset > start) return false;
        if (anchor.session == session && micros(end - anchor.acceptedAt) < kBeaconAnchorLifetimeUs) {
            const auto gap = uint64_t(lattice - anchor.lattice) * kAdaptivePeriodUs;
            const double expected = anchor.start + seconds(gap) * (1 + s.clockDrift / kUsPerSecond);
            if (std::abs(start - expected) * kUsPerSecond > beaconToleranceUs(gap)) return false;
        }
        if (anchor.session != session) receipt = 0;
        anchor = {session, lattice, start, end};
        return true;
    }
};

struct Packet {
    double start = 0, end = 0;
    bool complete = false;
    double duration() const { return end - start; }
    bool sent() const { return end > start; }
};

Packet transmit(AirtimeAccountant& air, const Measure& measure, double at, uint32_t airUs, double stop, double& tx,
                uint32_t reserveUs = 0) {
    if (at >= stop || !air.admit(micros(at), airUs + reserveUs)) return {};
    const double end = at + seconds(airUs);
    const double until = std::min(end, stop);
    // Keep the full admission check, then charge only the time actually sent.
    if (until < end) air.settle(micros(until), uint32_t(micros(until) - micros(at)));
    else if (reserveUs) air.settle(micros(at) + airUs, airUs);
    tx += measure.overlap(at, until);
    return {at, until, end < stop};
}

class Environment {
public:
    Environment(const Scenario& scenario, const SfPolicy& sfPolicy, uint64_t runSeed, CsvFile& traceFile)
        : s(scenario), sf(sfPolicy), seed(runSeed), trace(traceFile),
          measure{s.hours * kSecondsPerHour * s.warmup, s.hours * kSecondsPerHour} {
        nodes.reserve(s.clients);
        for (uint16_t i = 0; i < s.clients; ++i) nodes.emplace_back(s, sf, seed, i);
        if (s.liveMetrics) for (auto& node : nodes) node.stats.keepAges = true;
        if (s.absentUntilS < kNever)
            for (auto& node : nodes) node.stats.absence = {s.absentFromS, s.absentUntilS};
        if (s.absentClients) {
            std::vector<std::pair<double, uint16_t>> draw;
            for (uint16_t i = 0; i < s.clients; ++i) draw.emplace_back(Stream(seed, ABSENT_MEMBER, i).unit(), i);
            std::sort(draw.begin(), draw.end());
            for (uint16_t k = 0; k < s.absentClients; ++k) {
                nodes[draw[k].second].absent = true;
                nodes[draw[k].second].link.remove(s.absentFromS, s.absentUntilS);
                // A returning Client was switched off, so it boots again.
                if (s.absentUntilS < kNever) nodes[draw[k].second].nextReset = s.absentUntilS;
            }
        }
        if (s.machineGroups) powerMachines();
        gateway.configure(s.gatewayRules, 0, gatewayBurst(s));
    }

    // Machines switch off for hours. All Clients of one machine lose power at the
    // same moment and boot again within the boot spread after it returns.
    void powerMachines() {
        std::vector<std::pair<double, uint16_t>> draw;
        for (uint16_t i = 0; i < s.clients; ++i) draw.emplace_back(Stream(seed, MACHINE_MEMBER, i).unit(), i);
        std::sort(draw.begin(), draw.end());
        const auto members = size_t(std::lround(s.machineShare * s.clients));
        std::vector<std::vector<std::pair<double, double>>> off(s.machineGroups);
        for (uint16_t g = 0; g < s.machineGroups; ++g) {
            Stream rng(seed, MACHINE_POWER, g);
            const auto length = [&](double mean) { return mean * (0.5 + rng.unit()); };
            // Start at a random point of the cycle.
            double t = -rng.unit() * (s.machineUpS + s.machineDownS);
            if (s.powerPattern != PowerPattern::RANDOM) {
                off[g] = patternOff(rng);
                continue;
            }
            while (t < measure.end) {
                const double from = t + length(s.machineUpS), until = from + length(s.machineDownS);
                if (until > 0) off[g].emplace_back(std::max(0.0, from), until);
                t = until;
            }
        }
        for (size_t k = 0; k < members; ++k) {
            const auto p = draw[k].second;
            auto own = off[k % s.machineGroups];
            Stream boot(seed, MACHINE_BOOT, p);
            for (auto& o : own) o.second += boot.unit() * s.bootSpreadS;
            if (s.powerPattern != PowerPattern::RANDOM) separate(own);
            nodes[p].nextReset = own.empty() ? kNever : own.front().second;
            const double delay = s.bootDelayMinS + Stream(seed, BOOT_DELAY, p).unit() * (s.bootDelayMaxS - s.bootDelayMinS);
            nodes[p].link.power(std::move(own), delay);
        }
        if (s.ghosts) {
            std::vector<std::pair<double, uint16_t>> order;
            for (uint16_t i = 0; i < s.clients; ++i) order.emplace_back(Stream(seed, GHOST_MEMBER, i).unit(), i);
            std::sort(order.begin(), order.end());
            for (uint16_t k = 0; k < s.ghosts; ++k) {
                auto& node = nodes[order[k].second];
                node.link.power({{0, kNever}});
                node.nextReset = kNever;
            }
        }
        for (uint16_t i = 0; i < s.clients; ++i) {
            if (!s.rateShare || Stream(seed, RATE_MEMBER, i).unit() >= s.rateShare) continue;
            auto at = s.rateChangesS;
            if (s.rateChangeAtReturn)
                for (const auto& o : nodes[i].link.off()) if (o.second < kNever) at.push_back(o.second);
            nodes[i].source.changeRate(std::move(at), s.rateFactor, Stream(seed, RATE_PHASE, i).unit());
        }
        for (auto& node : nodes) {
            node.stats.off = &node.link.off();
            node.stats.back.assign(node.link.off().size(), -1);
        }
    }

    // Losses of power of one machine, in order of time.
    std::vector<std::pair<double, double>> patternOff(Stream& rng) const {
        std::vector<std::pair<double, double>> off;
        const auto add = [&](double from, double until) {
            if (until > 0 && from < measure.end) off.emplace_back(std::max(0.0, from), until);
        };
        constexpr double day = 86400;
        if (s.powerPattern == PowerPattern::FIXED) {
            const double cycle = s.machineUpS + s.machineDownS;
            for (double t = -rng.unit() * cycle; t < measure.end; t += cycle) add(t + s.machineUpS, t + cycle);
        } else if (s.powerPattern == PowerPattern::FLAP) {
            for (double t = 0;;) {
                const double from = t + rng.exponential(day / s.flapsPerDay);
                if (from >= measure.end) break;
                t = from + s.flapMinS + rng.unit() * (s.flapMaxS - s.flapMinS);
                add(from, t);
            }
        } else if (s.powerPattern == PowerPattern::COINCIDE) {
            // Off at a common time, back after 0.1 to 1.9 mean times, at the latest in this cycle.
            const double cycle = s.machineUpS + s.machineDownS;
            for (double t = 0; t < measure.end; t += cycle) {
                const double from = t + s.machineUpS / 2 + rng.unit() * s.machineSpreadS;
                add(from, std::min(from + s.machineDownS * (0.1 + 1.8 * rng.unit()), t + cycle));
            }
        } else {
            double from = 0;
            for (unsigned d = 0; d * day < measure.end; ++d) {
                if ((d + s.startDay) % 7 >= 5) continue;
                add(from, d * day + s.shiftOnS + rng.unit() * s.machineSpreadS);
                from = d * day + s.shiftOffS + rng.unit() * s.machineSpreadS;
            }
            if (from < measure.end) add(from, kNever);
        }
        return off;
    }

    // The boot spread can pass the next loss. Then the two losses are one.
    static void separate(std::vector<std::pair<double, double>>& off) {
        std::vector<std::pair<double, double>> joined;
        for (const auto& o : off) {
            if (!joined.empty() && o.first <= joined.back().second) joined.back().second = std::max(joined.back().second, o.second);
            else joined.push_back(o);
        }
        off = std::move(joined);
    }

    void advanceLinks(double t) {
        for (auto& node : nodes) node.link.advance(s, t);
    }

    double nextGatewayRestart() const {
        return gatewayRestarts < s.gatewayRestarts.size() ? s.gatewayRestarts[gatewayRestarts] : kNever;
    }

    void resetGateway() {
        const auto at = nextGatewayRestart();
        gateway.configure(s.gatewayRules, micros(at), gatewayBurst(s));
        stats.pendingGatewayRestart = at;
        ++gatewayRestarts;
    }

    // External interference: bursts of s.jamBurstS, Poisson starts, busy for s.jamShare of the time. s.jamWhere: 0 all radios
    // hear the same bursts, 1 only the Gateway, 2 only the Clients, 3 each radio has its own bursts. Without s.jamCaptureDb a
    // burst destroys each packet that it touches. With it the packet survives if it is that many dB stronger at its
    // receiver. The burst then comes from a place drawn in a disc around the receiver, with s.jamFloorDb over the noise
    // from its edge and the path loss exponent s.jamExponent.
    static constexpr uint16_t kAtGateway = kPopulationLimit;
    mutable std::array<std::vector<std::pair<double, double>>, kPopulationLimit + 1> jam;
    bool jammed(double a, double b, uint16_t receiver, double snr) const {
        if (!s.jamShare || (s.jamWhere == 1 && receiver != kAtGateway) || (s.jamWhere == 2 && receiver == kAtGateway)) return false;
        const auto source = s.jamWhere == 3 ? receiver : uint16_t(0);
        auto& bursts = jam[source];
        if (bursts.empty()) {
            Stream rng(seed, 200, source);
            const double gap = s.jamBurstS * (1 - s.jamShare) / s.jamShare;
            for (double t = rng.exponential(gap); t < measure.end; t += s.jamBurstS + rng.exponential(gap)) bursts.push_back({t, t + s.jamBurstS});
        }
        auto it = std::upper_bound(bursts.begin(), bursts.end(), std::make_pair(a, kNever));
        if (it != bursts.begin() && std::prev(it)->second > a) --it;
        for (; it != bursts.end() && it->first < b; ++it) {
            if (!s.jamCaptureDb) return true;
            const double place = 1 - frameStream(seed, 202, receiver, uint32_t(it - bursts.begin())).unit();
            if (snr - (s.jamFloorDb - 5 * s.jamExponent * std::log10(place)) < s.jamCaptureDb) return true;
        }
        return false;
    }
    bool control(uint16_t p, uint32_t frame, double snr, uint64_t purpose, uint64_t extra, double length = 1.4) const {
        return heard(s, seed, frame, p, purpose, kControlSf, snr, length) &&
            (!s.controlLoss || frameStream(seed, extra, p, frame).unit() >= s.controlLoss);
    }

    double launch(uint32_t frame, uint16_t p, uint64_t purpose, double slot, uint32_t window,
                  double driftElapsed, FrameStats& fs) const {
        double offset = driftElapsed * s.clockDrift;
        if (s.jitter) offset += s.jitter * frameStream(seed, purpose, p, frame).normal();
        if (offset >= 0 && launchWindow(uint64_t(offset), 0, window)) return slot + offset / kUsPerSecond;
        ++fs.launchMisses;
        return kNever;
    }

    Packet gatewayPacket(double at, uint32_t air, bool countReservation) {
        const auto packet = transmit(gateway, measure, at, air, std::min(measure.end, nextGatewayRestart()), stats.gatewayTx,
                                     s.txReserveUs);
        if (countReservation) stats.usedFromReservations += packet.duration();
        return packet;
    }

    const Scenario& s;
    const SfPolicy& sf;
    const uint64_t seed;
    CsvFile& trace;
    const Measure measure;
    std::vector<Node> nodes;
    RunStats stats;
    AirtimeAccountant gateway;
    size_t gatewayRestarts = 0;
};

FreshnessParams freshnessParams(Access access) {
    FreshnessParams p;
    if (access == Access::FR_COST) p.airtimeNormalized = true;
    if (access == Access::FR_NO_LEARN) p.learnDemand = false;
    if (access == Access::FR_UNIFORM) p.rateWeights = false;
    if (access == Access::FR_NO_REVISIT) p.revisitFactor = 255;
    if (access == Access::FR_NO_GUARD) p.saturationGuard = false;
    if (access == Access::FR_GW_DUTY_RATIO) p.gatewayDutyPricing = GatewayDutyPricing::SQUARED_AGE;
    if (access == Access::FR_GW_DUTY_LINEAR) p.gatewayDutyPricing = GatewayDutyPricing::LINEAR_AGE;
    return p;
}

bool ranked(Access access) {
    return access == Access::MAX_AGE || access == Access::EDF_DEADLINE || access == Access::MAX_NORM_AGE ||
        access == Access::LRP_SKIP || access == Access::MW_PERIOD || access == Access::QUEUE_GREEDY ||
        access == Access::WF_SILENT_LOSS;
}

// FRESHNESS_SILENT_LIMIT: a Client is silent after this many unanswered polls
// in a row and this time without a Request. Three times the longest report
// period of the iteration 088 plan, which an installer knows.
constexpr uint8_t kSilentPolls = 3;
constexpr double kSilentSeconds = 3 * 900;

struct SelectionInput {
    Rotation rotation;
    uint32_t frame = 0, turn = 0;
    double time = 0, sessionStart = 0;
    std::array<uint8_t, kPopulationLimit> profiles{}, requests{};
    std::array<PositionHistory, kPopulationLimit> history{};
    std::array<double, kPopulationLimit> lastAccepted{}, lastRequest{};
    std::array<float, kPopulationLimit> answered{};  // Polls with accepted DATA, forgotten like PositionHistory::polls.
    std::array<uint8_t, kPopulationLimit> unanswered{};
    GatewayDutyBudget duty{};
};

bool silentClient(const SelectionInput& in, uint16_t p) {
    const double heardAt = in.lastRequest[p] >= 0 ? in.lastRequest[p] : in.sessionStart;
    return in.unanswered[p] >= kSilentPolls && in.time - heardAt >= kSilentSeconds;
}

struct Selected { Roster roster; Rotation next; };

class Selector {
public:
    Selector(const Environment& env, Access access)
        : env_(env), access_(access), params_(freshnessParams(access)), clockTickUs_(clockTick()) {
        if (clockTickUs_ >= 1) batch_.reserve(kBatch);
    }

    Selected select(const SelectionInput& in, Moments& times) {
        if (clockTickUs_ < 1) {
            const auto before = Clock::now();
            const auto group = choose(in);
            times.add(elapsed(before));
            return group;
        }
        const auto group = choose(in);
        batch_.push_back(in);
        if (batch_.size() == kBatch) flush(times);
        return group;
    }

    void flush(Moments& times) {
        if (batch_.empty()) return;
        // Replay the identical selector inputs in a timed block. No live
        // scheduler state changes, and no host-clock result enters the model.
        unsigned members = 0;
        size_t calls = 0;
        double took;
        const auto start = Clock::now();
        do {
            for (const auto& in : batch_) members += choose(in).roster.count;
            calls += batch_.size();
            took = elapsed(start);
        } while (calls < kBatch || took < 2 * clockTickUs_);
        const auto mean = took / calls;
        if (!members) throw std::runtime_error("selector returned no group");
        times.count += batch_.size();
        times.total += mean * batch_.size();
        times.high = std::max(times.high, mean);
        batch_.clear();
    }

private:
    static constexpr size_t kBatch = 200;

    static double elapsed(Clock::time_point start) {
        return std::chrono::duration<double, std::micro>(Clock::now() - start).count();
    }

    static double clockTick() {
        double shortest = kNever;
        for (unsigned i = 0; i < 3; ++i) {
            const auto start = Clock::now();
            double tick;
            do { tick = elapsed(start); } while (tick == 0);
            shortest = std::min(shortest, tick);
        }
        return shortest;
    }

public:
    Selected choose(const SelectionInput& in) const {
        const auto count = env_.s.clients;
        const auto budget = env_.s.ceiling;
        Rotation rotation = in.rotation;
        if (access_ == Access::ROTATION || access_ == Access::ROTATION_IDLE_EXEMPT)
            return {rotation.select(kGateway, budget, in.profiles.data(), in.requests.data()), rotation};
        if (access_ == Access::FRESHNESS_SILENT_LIMIT) return {limitSilent(in), rotation};
        if (!ranked(access_))
            return {selectFreshness(kGateway, budget, in.profiles.data(), in.requests.data(), in.history.data(),
                                    count, in.frame, in.turn, params_, in.duty), rotation};

        uint8_t order[kPopulationLimit], resolved[kPopulationLimit];
        if (!resolveRequestSfs(in.profiles.data(), in.requests.data(), count, resolved)) return {Roster{}, rotation};
        double scores[kPopulationLimit];
        for (uint16_t p = 0; p < count; ++p) {
            order[p] = uint8_t(p);
            const auto& c = env_.nodes[p].config;
            const double age = in.time - (in.lastAccepted[p] >= 0 ? in.lastAccepted[p] : in.sessionStart);
            if (access_ == Access::EDF_DEADLINE) scores[p] = age - c.deadline;
            else if (access_ == Access::MAX_NORM_AGE) scores[p] = age / c.period;
            else if (access_ == Access::LRP_SKIP) scores[p] = waitedTurns(in, p);
            else if (access_ == Access::MW_PERIOD) scores[p] = knownPeriodIndex(in, p, age);
            else if (access_ == Access::QUEUE_GREEDY) scores[p] = queueGain(in, p);
            else if (access_ == Access::WF_SILENT_LOSS)
                // Kadota et al. (WiFresh, 2021): p (age - H)^2 with p = (D + 1) / (P + 1).
                // H is set to the age at each answer and then stays constant. An empty
                // Client is silent here, so age - H is the time since the last accepted DATA.
                scores[p] = (in.answered[p] + 1.0) / (in.history[p].polls + 1.0) * age * age;
            else scores[p] = age;
        }
        std::sort(order, order + count, [&](uint8_t a, uint8_t b) {
            if (scores[a] != scores[b]) return scores[a] > scores[b];
            return a < b;
        });
        return {packInOrder(kGateway, budget, in.profiles.data(), resolved, order, count), rotation};
    }

private:
    static uint32_t waitedTurns(const SelectionInput& in, uint16_t p) {
        const auto last = in.history[p].lastTurn;
        return last ? in.turn - last : in.turn;
    }

    static double deliveryEstimate(const PositionHistory& h) { return (h.delivered + 1.0) / (h.requests + 2.0); }

    // Kadota and Modiano (2021), Max-Weight for single packet queues:
    // beta p (h - z) with beta = w / (p mu) and mu proportional to sqrt(w / p),
    // thus sqrt(w p) (h - z). Here w = 1 / T. The Gateway knows T but does not
    // see the queue, so the gain is multiplied by the chance that a report was
    // generated since the last poll, and z is its mean age. The paper assumes
    // that p is known. Here p is the delivery estimate of Freshness Mode for a
    // present Client and zero for an absent one.
    double knownPeriodIndex(const SelectionInput& in, uint16_t p, double age) const {
        if (env_.nodes[p].link.absent(in.time)) return 0;
        const auto& h = in.history[p];
        const double period = env_.nodes[p].config.period;
        const double since = h.lastTurn ? (in.frame - h.lastPollFrame) * kFrameSeconds
                                        : in.time - in.sessionStart + kFrameSeconds;
        const double waiting = std::min(age, std::min(since, period) / 2);
        return std::sqrt(deliveryEstimate(h) / period) * std::min(1.0, since / period) * (age - waiting);
    }

    // Decrease of the normalized age if the waiting sample arrives. It reads
    // the queue and the true sample times, which no Gateway can do.
    double queueGain(const SelectionInput& in, uint16_t p) const {
        const auto& node = env_.nodes[p];
        if (node.link.absent(in.time) || !node.pending.serial || node.pending.generatedAt <= node.stats.freshest) return -1;
        return deliveryEstimate(in.history[p]) * (node.pending.generatedAt - node.stats.freshest) / node.config.period;
    }

    // Production index, revisit bound and packing. A silent Client gets index
    // zero, so only the revisit bound or spare room gives it a poll.
    Roster limitSilent(const SelectionInput& in) const {
        const auto count = env_.s.clients;
        const auto budget = env_.s.ceiling;
        uint8_t order[kPopulationLimit], resolved[kPopulationLimit];
        if (!resolveRequestSfs(in.profiles.data(), in.requests.data(), count, resolved)) return Roster{};
        const auto sweep = rotationSweepFrames(kGateway, budget, in.profiles.data(), resolved, count);
        const auto revisit = std::max<uint32_t>(2, uint32_t(params_.revisitFactor) * sweep);
        float index[kPopulationLimit];
        bool forced[kPopulationLimit];
        for (uint16_t p = 0; p < count; ++p) {
            const auto e = freshnessEstimate(in.history[p], in.profiles[p], resolved[p], budget, in.frame, in.turn,
                                             revisit, sweep, params_);
            index[p] = silentClient(in, p) || !std::isfinite(e.index) ? 0.0f : e.index;
            forced[p] = e.forced;
            order[p] = uint8_t(p);
        }
        std::sort(order, order + count, [&](uint8_t a, uint8_t b) {
            if (forced[a] != forced[b]) return forced[a];
            if (!forced[a] && index[a] != index[b]) return index[a] > index[b];
            const auto wa = waitedTurns(in, a), wb = waitedTurns(in, b);
            if (wa != wb) return wa > wb;
            return a < b;
        });
        return packInOrder(kGateway, budget, in.profiles.data(), resolved, order, count);
    }

    const Environment& env_;
    const Access access_;
    const FreshnessParams params_;
    const double clockTickUs_;
    std::vector<SelectionInput> batch_;
};

struct Peer {
    AdrState adr;
    uint32_t opportunity = 0;
    uint8_t silent = 0, hold = 0, idleExempt = 0;
};

struct Slot {
    uint16_t position = 0;
    uint32_t boot = 0;
    double snr = 0;
    Sample sample;
    bool beacon = false, countedReservation = false;
};

class Scheduled {
public:
    Scheduled(Environment& env, Access access)
        : e_(env), selector_(env, access), access_(access),
          idleExemption_(access == Access::ROTATION_IDLE_EXEMPT || access == Access::FRESHNESS_IDLE_EXEMPT) {
        clear(0, 0);
    }

    size_t run() {
        for (uint32_t lattice = 0; lattice * kFrameSeconds < e_.measure.end; ++lattice) {
            const double t = lattice * kFrameSeconds;
            while (e_.nextGatewayRestart() <= t) {
                e_.resetGateway();
                clear(lattice, t);
            }
            e_.advanceLinks(t);
            input_.frame = lattice - origin_ + 1;
            input_.time = t;
            FrameStats fs;
            frame(lattice, t, fs);
            fs.write(e_.trace, lattice, t, true);
        }
        for (auto& node : e_.nodes) node.advance(e_.s, e_.measure, e_.measure.end);
        selector_.flush(e_.stats.selections);
        return sizeof(input_.history) + sizeof(input_.rotation) + sizeof(input_.turn) +
            (ranked(access_) ? sizeof(input_.lastAccepted) : 0);
    }

private:
    void clear(uint32_t lattice, double t) {
        input_ = SelectionInput{{e_.s.clients}};
        input_.turn = 1;
        input_.sessionStart = t;
        input_.lastAccepted.fill(-1);
        input_.lastRequest.fill(-1);
        peers_ = {};
        origin_ = lattice;
    }

    void measureIdleBoosts(uint32_t lattice, const Roster& roster) {
        auto unboosted = input_;
        for (uint16_t p = 0; p < e_.s.clients; ++p) {
            if (input_.requests[p] == phy::maxDataSf && requestSfFor(input_.profiles[p]) == kControlSf &&
                hasSf9RequestMargin(float(e_.nodes[p].link.snr(e_.seed, p, lattice))))
                unboosted.requests[p] = kControlSf;
        }
        for (uint8_t k = 0; k < roster.count; ++k) {
            const auto p = registryPosition(roster.nodes[k].id, kGateway);
            if (unboosted.requests[p] != input_.requests[p])
                e_.stats.idleBoostUs += requestAir(phy::maxDataSf) - requestAir(kControlSf);
        }
        e_.stats.positions += roster.count;
        e_.stats.positionsLostToIdleBoost += int(selector_.choose(unboosted).roster.count) - roster.count;
    }

    void frame(uint32_t lattice, double t, FrameStats& fs) {
        for (uint16_t p = 0; p < e_.s.clients; ++p) {
            const auto& peer = peers_[p];
            input_.profiles[p] = e_.sf.adaptive ? std::max(peer.adr.desired, peer.adr.reservedSf) : e_.nodes[p].config.sf;
            input_.requests[p] = (boostRequest(peer.silent) && !peer.idleExempt) || peer.hold
                ? phy::maxDataSf : kControlSf;
        }
        if ((access_ == Access::FR_GW_DUTY_RATIO || access_ == Access::FR_GW_DUTY_LINEAR) && e_.gateway.windowUs(0)) {
            const auto now = micros(t), window = e_.gateway.windowUs(0);
            constexpr auto buckets = AirtimeAccountant::kBucketsPerWindow;
            const auto available = e_.gateway.availableUs(now);
            input_.duty = gatewayDutyBudget(available > e_.s.txReserveUs ? available - e_.s.txReserveUs : 0, e_.gateway.limitUs(0),
                                            e_.gateway.usedUs(0, now), window, (window + buckets - 1) / buckets);
        }
        if (access_ == Access::QUEUE_GREEDY) for (auto& node : e_.nodes) node.advance(e_.s, e_.measure, t);
        const auto selected = selector_.select(input_, e_.stats.selections);
        const auto& roster = selected.roster;
        if (!roster.count) throw std::runtime_error("selector returned no group");
        fs.roster = roster.count;
        const auto reserved = gatewayFrameTxUs(roster.count);
        const bool measured = e_.measure.contains(t);
        if (!e_.gateway.reserveFrame(micros(t), reserved, roster.periodUs, e_.s.txReserveUs)) {
            fs.deferred = true;
            if (measured) ++e_.stats.deferred;
            return;
        }
        if (measured) e_.stats.reservedUs += reserved;
        const double at = e_.launch(lattice, kGatewayStream, BEACON_JITTER, t, kBeaconLaunchUs, 0, fs);
        const auto beacon = e_.gatewayPacket(at, beaconAir(roster.count), measured);
        e_.stats.duty.beacon += e_.measure.overlap(beacon.start, beacon.end);
        fs.beaconTx = beacon.sent();
        if (!beacon.complete) return;
        if (measured) ++e_.stats.sent;
        if (measured && access_ == Access::FRESHNESS_SILENT_LIMIT)
            for (uint16_t p = 0; p < e_.s.clients; ++p) {
                if (e_.nodes[p].link.absent(t)) continue;
                ++e_.stats.liveDecisions;
                e_.stats.liveSilent += silentClient(input_, p);
            }
        if (measured && e_.s.requestBoostMetrics) measureIdleBoosts(lattice, roster);
        input_.rotation = selected.next;

        // Every Client can hear a Beacon, including those outside this roster.
        const size_t session = e_.gatewayRestarts + 1;
        Slot slots[kMaxClients];
        for (uint8_t k = 0; k < roster.count; ++k) slots[k].position = registryPosition(roster.nodes[k].id, kGateway);
        uint8_t member = 0;
        for (uint16_t p = 0; p < e_.s.clients; ++p) {
            auto& node = e_.nodes[p];
            node.advance(e_.s, e_.measure, beacon.end);
            const double snr = node.link.channelSnr(e_.seed, p, lattice);
            const bool accepted = node.radioStop(beacon.start) > beacon.end &&
                e_.control(p, lattice, snr, BEACON_RX, EXTRA_BEACON_LOSS) &&
                node.acceptBeacon(e_.s, session, lattice, beacon.start, beacon.end);
            if (member < roster.count && p == slots[member].position) {
                auto& slot = slots[member++];
                slot.snr = snr;
                slot.beacon = accepted && node.pending.serial;
                slot.boot = node.boot;
                auto& peer = peers_[p];
                ++peer.opportunity;
                if (peer.hold) --peer.hold;
                if (peer.idleExempt) --peer.idleExempt;
                input_.history[p].turn(input_.frame, input_.turn);
                input_.answered[p] *= 1.0f - kHistoryDecay;
                if (e_.s.machineGroups && measured && !node.link.absent(t)) {
                    double on = 0;
                    for (const auto& o : node.link.off()) if (o.second <= t) on = o.second;
                    node.stats.longestWait = std::max(node.stats.longestWait, t - std::max(node.stats.lastPoll, on));
                }
                if (e_.s.powerDetail && e_.s.machineGroups) node.stats.waited(node.stats.lastPoll, t, e_.measure.from);
                node.stats.lastPoll = t;
                if (e_.sf.adaptive) expireAdrProbe(peer.adr, peer.opportunity);
            }
        }
        ++input_.turn;

        Plan plan;
        plan.count = roster.count;
        for (uint8_t k = 0; k < roster.count; ++k) {
            const double start = beacon.end + seconds(roster.requestStart(k));
            plan.slots[k] = request(lattice, start, roster.nodes[k].requestSf, slots[k], fs);
            auto& peer = peers_[slots[k].position];
            peer.silent = plan.slots[k].boot ? 0 : uint8_t(std::min(255, peer.silent + 1));
            input_.unanswered[slots[k].position] = peer.silent;
            if (measured) {
                ++e_.stats.polled;
                e_.stats.polledAbsent += e_.nodes[slots[k].position].link.absent(t);
            }
        }
        if (!plan.activeMask()) return;
        if (!plan.matches(roster)) throw std::runtime_error("grant exceeded the reserved calendar");

        const double grantStart = beacon.end + seconds(roster.grantStart());
        const double grantAt = e_.launch(lattice, kGatewayStream, GRANT_JITTER, grantStart, kControlLaunchUs, 0, fs);
        const auto grant = e_.gatewayPacket(grantAt, grantAir(plan.count), measured);
        e_.stats.duty.grant += e_.measure.overlap(grant.start, grant.end);
        if (!grant.complete) return;
        const bool countGrant = e_.measure.contains(grant.start);

        uint8_t heardGrant = 0;
        for (uint8_t k = 0; k < plan.count; ++k) {
            if (!plan.slots[k].boot) continue;
            ++fs.granted;
            if (countGrant) ++e_.stats.grants;
            const auto& slot = slots[k];
            auto& node = e_.nodes[slot.position];
            node.advance(e_.s, e_.measure, grant.end);
            if (slot.boot == node.boot && node.radioStop(grant.start) > grant.end &&
                e_.control(slot.position, lattice, slot.snr, GRANT_RX, EXTRA_GRANT_LOSS)) {
                heardGrant |= slotBit(k);
                node.stats.appliedSf(e_.measure, plan.slots[k].sf, grant.end);
            }
        }
        dataRounds(lattice, grant.end, plan, slots, heardGrant, measured, countGrant, fs);
    }

    Assignment request(uint32_t lattice, double start, uint8_t rsf, Slot& slot, FrameStats& fs) {
        const auto p = slot.position;
        Assignment result{0, 0, input_.profiles[p]};
        if (!slot.beacon) return result;
        auto& node = e_.nodes[p];
        const double at = e_.launch(lattice, p, REQUEST_JITTER, start, kLaunchUs, start - node.anchor.acceptedAt, fs);
        if (at >= e_.measure.end) return result;
        node.advance(e_.s, e_.measure, at);
        if (slot.boot != node.boot) return result;
        const double stop = std::min(node.radioStop(at), e_.measure.end);
        if (!node.pending.serial || stop <= at) return result;
        const auto txBudget = clientFrameTxUs(node.pending.bytes);
        if (!node.air.reserveFrame(micros(at), txBudget, kAdaptivePeriodUs, e_.s.txReserveUs)) return result;
        slot.countedReservation = e_.measure.contains(at);
        if (slot.countedReservation) e_.stats.reservedUs += txBudget;
        const auto packet = transmit(node.air, e_.measure, at, requestAir(rsf), stop, node.stats.txSeconds,
                                     e_.s.txReserveUs);
        e_.stats.duty.request += e_.measure.overlap(packet.start, packet.end);
        if (slot.countedReservation) e_.stats.usedFromReservations += packet.duration();
        if (packet.sent()) slot.sample = node.pending;  // ERR-109: freeze bytes and identity only when the Request goes out.
        if (!packet.complete || packet.end >= e_.nextGatewayRestart() ||
            !receiveWindow(micros(packet.end), micros(start), requestAir(rsf)) ||
            !heard(e_.s, e_.seed, lattice, p, REQUEST_RX, rsf, slot.snr)) return result;
        result.boot = node.boot;
        result.bytes = slot.sample.bytes;
        ++fs.requests;
        input_.history[p].request();
        input_.lastRequest[p] = lattice * kFrameSeconds;
        auto& peer = peers_[p];
        const bool boosted = rsf > requestSfFor(input_.profiles[p]);
        if (boosted) {
            if (idleExemption_ && hasSf9RequestMargin(float(slot.snr))) {
                peer.hold = 0;
                peer.idleExempt = kRequestBoostHold;
            } else {
                peer.hold = kRequestBoostHold;
            }
        }
        if (e_.sf.adaptive) {
            auto& adr = peer.adr;
            if (adr.boot != node.boot) adr = AdrState{};
            applyAdrReceipt(adr, adr.boot == node.boot ? node.receipt : 0);
            if (!adr.lastRequest || peer.opportunity - adr.lastRequest >= kAdrParams.idleFrames) {
                resumeAdrAfterIdle(adr, peer.opportunity);
                startAdrFromRequest(adr, float(slot.snr), peer.opportunity);
            }
            adr.boot = node.boot;
            adr.lastRequest = peer.opportunity;
            // As MulticlientLink::gatewayRequest does for a Request that only
            // a boosted SF10 slot carried (ADR-078).
            if (boosted) startAdrFromBoostedRequest(adr, float(slot.snr), peer.opportunity);
            result.sf = std::min(result.sf, adr.desired);
            adr.reservedSf = std::max(adr.reservedSf, result.sf);
        }
        return result;
    }

    bool data(uint32_t lattice, double start, uint8_t round, const Assignment& assignment,
              const Slot& slot, bool countGrant, FrameStats& fs) {
        const auto p = slot.position;
        auto& node = e_.nodes[p];
        node.advance(e_.s, e_.measure, start);
        if (node.boot != slot.boot) return false;
        const double at = e_.launch(lattice, p, DATA_JITTER + round, start, kLaunchUs, start - node.anchor.acceptedAt, fs);
        if (at >= e_.measure.end) return false;
        node.advance(e_.s, e_.measure, at);
        if (node.boot != slot.boot) return false;
        const auto air = dataAir(assignment.bytes, assignment.sf);
        const auto packet = transmit(node.air, e_.measure, at, air, std::min(node.radioStop(at), e_.measure.end), node.stats.txSeconds,
                                     e_.s.txReserveUs);
        if (!packet.sent()) return false;
        if (slot.countedReservation) e_.stats.usedFromReservations += packet.duration();
        ++fs.dataTx;
        const bool measured = e_.measure.contains(at);
        (round ? e_.stats.duty.retryData : e_.stats.duty.firstData) += e_.measure.overlap(packet.start, packet.end);
        if (measured) {
            ++e_.stats.dataTx;
            e_.stats.dataSeconds += packet.duration();
            if (round) {
                ++e_.stats.retryTx;
                e_.stats.retrySeconds += packet.duration();
            }
        }
        if (!packet.complete || packet.end >= e_.nextGatewayRestart() ||
            !receiveWindow(micros(packet.end), micros(start), air) ||
            !heard(e_.s, e_.seed, lattice, p, DATA_RX + round, assignment.sf, slot.snr)) return false;
        ++fs.dataRx;
        if (measured) ++e_.stats.dataRx;
        if (!round && countGrant) ++e_.stats.firstRx;
        auto& adr = peers_[p].adr;
        adr.deliveredFrame = input_.frame;
        adr.deliveredOpportunity = peers_[p].opportunity;
        adr.deliveredSf = assignment.sf;
        input_.history[p].delivery(input_.frame);
        input_.answered[p] = std::min(input_.history[p].polls, input_.answered[p] + 1.0f);
        input_.lastAccepted[p] = packet.end;
        if (slot.sample.serial > node.acceptedSerial) {
            node.acceptedSerial = slot.sample.serial;
            ++fs.distinct;
            e_.stats.deliver(e_.measure, node.stats, node.config.deadline, slot.sample.generatedAt, slot.sample.bytes, packet.end);
        } else if (measured) ++e_.stats.duty.duplicates;
        return true;
    }

    void dataRounds(uint32_t lattice, double dataAt, const Plan& plan, const Slot* slots, uint8_t heardGrant,
                    bool measured, bool countGrant, FrameStats& fs) {
        const auto requested = plan.activeMask();
        uint8_t mask = requested, heardSchedule = heardGrant, delivered = 0, first = 0;
        bool usable = true;
        for (uint8_t round = 0; round < kAttempts; ++round) {
            for (uint8_t k = 0; k < plan.count; ++k) {
                const auto bit = slotBit(k);
                if (!(mask & heardSchedule & bit)) continue;
                const auto start = dataAt + seconds(plan.dataStart(round, k, mask));
                if (data(lattice, start, round, plan.slots[k], slots[k], countGrant, fs)) {
                    delivered |= bit;
                    if (!round) first |= bit;
                }
            }
            const auto next = round + 1 < kAttempts
                ? retryMask(requested & ~delivered, plan.count, peers_[slots[0].position].opportunity, round) : 0;
            const double ackStart = dataAt + seconds(plan.feedbackStart(round));
            const double ackAt = e_.launch(lattice, kGatewayStream, BITMAP_JITTER + round, ackStart, kControlLaunchUs, 0, fs);
            const auto ack = e_.gatewayPacket(ackAt, feedbackAir(plan.count), measured);
            e_.stats.duty.feedback += e_.measure.overlap(ack.start, ack.end);
            usable = usable && ack.complete;
            heardSchedule = 0;
            if (ack.complete) {
                for (uint8_t k = 0; k < plan.count; ++k) {
                    const auto bit = slotBit(k);
                    if (!(heardGrant & bit)) continue;
                    const auto& slot = slots[k];
                    auto& node = e_.nodes[slot.position];
                    node.advance(e_.s, e_.measure, ack.end);
                    if (node.boot != slot.boot || node.radioStop(ack.start) <= ack.end ||
                        !e_.control(slot.position, lattice, slot.snr, BITMAP_RX + round, EXTRA_BITMAP_LOSS + round)) continue;
                    if (delivered & bit) {
                        node.receipt = input_.frame;
                        if (node.pending.serial == slot.sample.serial) node.sent();
                        heardGrant &= ~bit;
                    } else if (next & bit) heardSchedule |= bit;
                }
            }
            mask = next;
        }
        if (!e_.sf.adaptive) return;
        for (uint8_t k = 0; k < plan.count; ++k) {
            const auto bit = slotBit(k);
            const auto& slot = slots[k];
            auto& peer = peers_[slot.position];
            const auto outcome = classifyAdr((requested & bit) != 0, usable, (delivered & bit) != 0, (first & bit) == 0);
            reviewAdr(peer.adr, e_.sf.rule, plan.slots[k].sf, peer.opportunity, {outcome, float(slot.snr)});
        }
    }

    Environment& e_;
    Selector selector_;
    const Access access_;
    const bool idleExemption_;
    SelectionInput input_{{0}};
    std::array<Peer, kPopulationLimit> peers_{};
    uint32_t origin_ = 0;
};

#include "v8_schedule.inc"

enum class EventKind { RESET, FINISH, ARRIVAL, LAUNCH };
struct Event {
    double at = 0;
    EventKind kind = EventKind::RESET;
    uint16_t position = 0;
    uint32_t boot = 0;
    Sample sample{};
};
struct LaterEvent {
    bool operator()(const Event& a, const Event& b) const {
        if (a.at != b.at) return a.at > b.at;
        if (a.kind != b.kind) return a.kind > b.kind;
        if (a.position != b.position) return a.position > b.position;
        return a.sample.serial > b.sample.serial;
    }
};
struct Signal {
    Packet packet;
    double snr = 0;
    uint64_t serial = 0;
    size_t session = 0;
    bool captured = true, decoded = false;
};

class Aloha {
public:
    explicit Aloha(Environment& env) : e_(env) {
        for (const auto& node : e_.nodes) sf_ = std::max(sf_, node.config.sf);
        if (e_.s.alohaSf) sf_ = e_.s.alohaSf;
        for (uint16_t p = 0; p < e_.s.clients; ++p) {
            auto& node = e_.nodes[p];
            node.stats.finalSf = sf_;
            add({node.source.next(), EventKind::ARRIVAL, p});
            add({node.nextReset, EventKind::RESET, p});
        }
        syncStride_ = uint32_t(paceFrames(paceOf(e_.gateway, e_.s), bf::beaconAir(0, 0, 0)));
    }

    void run() {
        for (uint32_t lattice = 0; lattice * kFrameSeconds < e_.measure.end; ++lattice) {
            const double t = lattice * kFrameSeconds;
            const double until = std::min(e_.measure.end, t + kFrameSeconds);
            e_.advanceLinks(t);
            FrameStats fs;
            if (e_.s.alohaSlotted && lattice % syncStride_ == 0) sync(lattice, t);
            while (!events_.empty() && events_.top().at < until) {
                const auto event = events_.top();
                events_.pop();
                while (e_.nextGatewayRestart() <= event.at) e_.resetGateway();
                process(event, lattice, fs);
            }
            fs.write(e_.trace, lattice, t, false);
        }
    }

private:
    void add(const Event& event) {
        if (event.at < e_.measure.end) events_.push(event);
    }

    void process(const Event& event, uint32_t lattice, FrameStats& fs) {
        auto& node = e_.nodes[event.position];
        auto& signal = signals_[event.position];
        switch (event.kind) {
            case EventKind::RESET:
                node.reset(e_.s, event.at);
                add({node.nextReset, EventKind::RESET, event.position});
                if (e_.s.newestFirst && node.pending.serial) startChain(event.position, event.at);
                return;
            case EventKind::ARRIVAL: {
                auto sample = node.generate(e_.measure);
                if (e_.s.newestFirst) {
                    if (!node.link.absent(sample.generatedAt)) {
                        node.store(e_.s, sample);
                        startChain(event.position, sample.generatedAt);
                    }
                    add({node.source.next(), EventKind::ARRIVAL, event.position});
                    return;
                }
                newest_[event.position] = sample.serial;
                for (; sample.sends < e_.s.alohaSends; ++sample.sends)
                    add({start(event.position, sample.generatedAt + sample.sends * e_.s.alohaGapS + node.source.alohaDelay()),
                         EventKind::LAUNCH, event.position, node.boot, sample});
                add({node.source.next(), EventKind::ARRIVAL, event.position});
                return;
            }
            case EventKind::LAUNCH:
                if (event.boot != node.boot) return;
                if (e_.s.newestFirst) return chain(event, lattice, fs);
                if (e_.s.alohaSends > 1 && newest_[event.position] != event.sample.serial) return;  // A newer sample replaces it.
                if (deferred(event)) return;
                if (signal.packet.end <= event.at) launch(event, lattice, fs);
                return;
            case EventKind::FINISH:
                if (signal.serial != event.sample.serial || signal.session != e_.gatewayRestarts || !signal.captured || !signal.decoded) return;
                if (e_.measure.contains(signal.packet.start)) {
                    ++e_.stats.dataRx;
                    if (!event.sample.sends) ++e_.stats.firstRx;
                }
                ++fs.dataRx;
                if ((e_.s.alohaSends > 1 || e_.s.newestFirst) && !node.distinct(e_.s, event.sample.serial)) {
                    if (e_.measure.contains(signal.packet.start)) ++e_.stats.duty.duplicates;
                    return;
                }
                ++fs.distinct;
                e_.stats.deliver(e_.measure, node.stats, node.config.deadline, event.sample.generatedAt, event.sample.bytes, event.at);
                return;
        }
    }

    // aloha_sense: a Client that hears a packet on air tries again 0.05 to 2.05 s later. Sensing takes no time and misses
    // nothing. Each pair of Clients hears each other for the whole run or never.
    bool deferred(const Event& event) {
        if (!e_.s.alohaSense) return false;
        const auto p = event.position;
        for (uint16_t q = 0; q < e_.s.clients; ++q) {
            if (q == p || signals_[q].packet.end <= event.at) continue;
            if (Stream(e_.seed, 210 + std::min(p, q), std::max(p, q)).unit() >= e_.s.alohaSense) continue;
            auto later = event;
            later.at = event.at + 0.05 + sense_.unit() * 2.0;
            add(later);
            return true;
        }
        return false;
    }

    // With newest_first one chain of launches serves the queue of a Client. A new record starts it again.
    // Each launch takes the record that is next at that time.
    void startChain(uint16_t p, double at) {
        base_[p] = at;
        continueChain(p, at, ++chain_[p]);
    }
    void continueChain(uint16_t p, double now, uint64_t id) {
        auto& node = e_.nodes[p];
        Sample token;
        token.serial = id;
        add({start(p, std::max(now, base_[p] + node.source.alohaDelay())), EventKind::LAUNCH, p, node.boot, token});
    }
    void chain(Event event, uint32_t lattice, FrameStats& fs) {
        const auto p = event.position;
        const auto id = event.sample.serial;
        auto& node = e_.nodes[p];
        if (chain_[p] != id || !node.pending.serial || deferred(event)) return;
        event.sample = node.next(true);
        if (signals_[p].packet.end <= event.at && launch(event, lattice, fs))
            node.countSend(event.sample.serial, e_.s.alohaSends);
        if (!node.pending.serial) return;
        base_[p] += e_.s.alohaGapS;
        continueChain(p, event.at, id);
    }

    // aloha_slotted: a sync Beacon as in FIXED_TDMA gives the Clients a grid of slots.
    void sync(uint32_t lattice, double t) {
        const auto packet = e_.gatewayPacket(t, bf::beaconAir(0, 0, 0), true);
        if (!packet.sent()) return;
        beaconEnd_ = packet.end;
        for (uint16_t p = 0; p < e_.s.clients; ++p) {
            auto& node = e_.nodes[p];
            if (signals_[p].packet.end > t) signals_[p].captured = false;  // The Gateway transmits.
            if (node.radioStop(t) <= packet.end || !e_.control(p, lattice, node.link.channelSnr(e_.seed, p, lattice), BEACON_RX, EXTRA_BEACON_LOSS, packet.duration() / seconds(bf::dataAir(32, kControlSf))) ||
                e_.jammed(packet.start, packet.end, p, node.link.channelSnr(e_.seed, p, lattice))) continue;
            anchorAt_[p] = packet.end;
            anchorBoot_[p] = node.boot;
            anchorSession_[p] = e_.gatewayRestarts;
        }
    }
    double start(uint16_t p, double at) const {
        const auto& node = e_.nodes[p];
        if (!e_.s.alohaSlotted || anchorBoot_[p] != node.boot || anchorSession_[p] != e_.gatewayRestarts ||
            at - anchorAt_[p] >= seconds(kBeaconAnchorLifetimeUs)) return at;
        const double slot = seconds(bf::slotUs({0, sf_, e_.s.ceiling}));
        const double first = seconds(bf::beaconAir(0, 0, 0) + bf::kVerifyGapUs);
        const double slots = std::floor((kFrameSeconds - first - seconds(bf::kTailUs + bf::kPrepareUs)) / slot);
        const double frame = std::floor(at / kFrameSeconds) * kFrameSeconds;
        const double k = std::max(0.0, std::ceil((at - frame - first) / slot));
        return k < slots ? std::max(at, frame + first + k * slot) : frame + kFrameSeconds + first;
    }

    bool launch(const Event& event, uint32_t lattice, FrameStats& fs) {
        auto& node = e_.nodes[event.position];
        const auto airUs = dataAir(event.sample.bytes, sf_);
        const auto stop = std::min(node.radioStop(event.at), e_.measure.end);
        const auto packet = transmit(node.air, e_.measure, event.at, airUs, stop, node.stats.txSeconds,
                                     e_.s.txReserveUs);
        if (!packet.sent()) return false;
        (event.sample.sends ? e_.stats.duty.retryData : e_.stats.duty.firstData) += e_.measure.overlap(packet.start, packet.end);
        ++fs.dataTx;
        if (e_.measure.contains(packet.start)) ++e_.stats.dataTx;

        const double snr = node.link.channelSnr(e_.seed, event.position, lattice);
        bool captured = event.at >= beaconEnd_;
        for (uint16_t p = 0; p < e_.s.clients; ++p) {
            auto& other = signals_[p];
            if (p == event.position || other.packet.end <= event.at) continue;
            const double difference = snr - other.snr;
            if (!(difference > 0 && difference >= e_.s.captureDb)) captured = false;
            if (!(difference < 0 && -difference >= e_.s.captureDb)) other.captured = false;
        }
        auto& signal = signals_[event.position];
        signal = {packet, snr, event.sample.serial, e_.gatewayRestarts, captured,
                  heard(e_.s, e_.seed, lattice, event.position, DATA_RX, sf_, snr, (48.0 + event.sample.bytes) / 81)};
        if (e_.jammed(packet.start, packet.end, Environment::kAtGateway, snr)) signal.captured = false;
        if (packet.complete) add({packet.end, EventKind::FINISH, event.position, node.boot, event.sample});
        return true;
    }

    Environment& e_;
    uint8_t sf_ = kBaseSf;
    std::array<Signal, kPopulationLimit> signals_{};
    std::array<uint64_t, kPopulationLimit> newest_{}, chain_{};
    std::array<double, kPopulationLimit> base_{}, anchorAt_{};
    std::array<uint32_t, kPopulationLimit> anchorBoot_{};
    std::array<size_t, kPopulationLimit> anchorSession_{};
    double beaconEnd_ = 0;
    Stream sense_{e_.seed, 201, 0};
    uint32_t syncStride_ = 1;
    std::priority_queue<Event, std::vector<Event>, LaterEvent> events_;
};

#include "duty_lease.inc"

int mainCommand(int argc, char** argv) {
    if (argc == 2 && std::string(argv[1]) == "--header") {
        std::printf("%s\n%s\n", kRunHeader, kClientHeader);
        return 0;
    }
    if (argc == 2 && std::string(argv[1]) == "--list") {
        for (const auto& p : kSfPolicies) std::printf("sf:%s,%s\n", p.name, p.implementation);
        for (const auto& p : kAccessPolicies) std::printf("access:%s,%s\n", p.name, p.implementation);
        return 0;
    }

    const char* const names[] = {"--scenario", "--sf-policy", "--access", "--seed", "--out"};
    std::map<std::string, std::string> args;
    for (int i = 1; i < argc; i += 2) {
        const std::string option = argv[i];
        if (std::find(std::begin(names), std::end(names), option) == std::end(names)) invalid(option, "unknown option");
        if (i + 1 == argc || !argv[i + 1][0]) invalid(option, "value required");
        if (!args.emplace(option, argv[i + 1]).second) invalid(option, "duplicate option");
    }
    for (auto name : names) if (!args.count(name)) invalid(name, "option required");

    const auto& sf = findPolicy(kSfPolicies, args.at("--sf-policy"), "--sf-policy");
    const auto& access = findPolicy(kAccessPolicies, args.at("--access"), "--access");
    if (sf.adaptive && access.id == Access::ALOHA) throw std::invalid_argument("adaptive SF needs a scheduled access policy");
    const auto seed = integer(args.at("--seed"), "--seed", 0, UINT64_MAX);
    const auto scenario = parseScenario(args.at("--scenario"));
    if (scenario.v8 && access.id != Access::ROTATION && access.id != Access::FRESHNESS &&
        access.id != Access::ADAPTIVE && access.id != Access::FIXED_TDMA)
        invalid("frame_format", "v8 needs ROTATION, FRESHNESS, ADAPTIVE or FIXED_TDMA");
    if (!scenario.v8 && access.id == Access::ADAPTIVE) invalid("ADAPTIVE", "requires v8");
    if (!scenario.v8 && sf.outerLoop) invalid("OUTER_LOOP", "requires v8");
    if (access.id == Access::FIXED_TDMA && (!scenario.v8 || sf.adaptive))
        invalid("FIXED_TDMA", "requires v8 and a fixed SF policy");
    if (scenario.v8FixedGated && access.id != Access::FIXED_TDMA)
        invalid("v8_fixed_gated", "requires FIXED_TDMA");
    if (scenario.wireV9 && access.id != Access::ADAPTIVE) invalid("frame_format", "a span format requires ADAPTIVE");
    if (scenario.fixedWeight && access.id != Access::FIXED_TDMA) invalid("fixed_weight", "requires FIXED_TDMA");
    if (scenario.fixedPhase && (access.id != Access::FIXED_TDMA || scenario.traffic != Traffic::PERIODIC || scenario.fixedWeight ||
                                scenario.v8FixedGated))
        invalid("fixed_phase", "requires FIXED_TDMA, periodic traffic, no fixed_weight and no v8_fixed_gated");
    if (scenario.fixedDense && (access.id != Access::FIXED_TDMA || scenario.fixedPhase || scenario.v8FixedGated))
        invalid("fixed_dense", "requires FIXED_TDMA, no fixed_phase and no v8_fixed_gated");
    if ((scenario.fixedGuardUs || scenario.fixedHoldS != seconds(kBeaconAnchorLifetimeUs)) && access.id != Access::FIXED_TDMA)
        invalid(scenario.fixedGuardUs ? "fixed_guard_us" : "fixed_hold_s", "requires FIXED_TDMA");
    if (scenario.alohaSense && (access.id != Access::ALOHA || scenario.alohaSlotted))
        invalid("aloha_sense", "requires ALOHA without aloha_slotted");
    if (scenario.fixedRepeats && access.id != Access::FIXED_TDMA) invalid("fixed_repeats", "requires FIXED_TDMA");
    if (scenario.alohaSends > 1 && access.id != Access::ALOHA) invalid("aloha_sends", "requires ALOHA");
    if (scenario.alohaSlotted && access.id != Access::ALOHA) invalid("aloha_slotted", "requires ALOHA");
    if (scenario.newestFirst && access.id != Access::ALOHA && access.id != Access::FIXED_TDMA && !scenario.wireV9)
        invalid("newest_first", "requires ALOHA, FIXED_TDMA or a span format");
    if (scenario.fixedLinkStep && (sf.adaptive || sf.fixedSf)) invalid("fixed_link_step", "requires FIXED_LINK");
    const bool fixedLease = access.id == Access::DUTY_WINDOW || access.id == Access::DUTY_CALENDAR;
    const bool hybrid = fixedLease || access.id == Access::DUTY_ADR_CALENDAR;
    if (fixedLease && sf.adaptive) throw std::invalid_argument("duty lease evaluation needs fixed SF");
    if (access.id == Access::DUTY_ADR_CALENDAR && !sf.adaptive)
        throw std::invalid_argument("ADR duty lease evaluation needs adaptive SF");
    if (hybrid && scenario.txReserveUs) invalid("tx_watchdog_reserve", "the duty lease rules do not model it");
    const auto& out = args.at("--out");
    CsvFile run(out, "run.csv", kRunHeader);
    CsvFile clients(out, "clients.csv", kClientHeader);
    CsvFile frames(out, "frames.csv", kFrameHeader, scenario.trace);
    // The firmware refuses at start a network whose worst-case frame exceeds
    // the access rules of its profile (ADR-066, scheduleFeasibility). Such a
    // run is still simulated, and it never sends a frame, but it is flagged
    // feasible=0 so that no comparison treats it as a working network. The
    // check does not apply to ALOHA, which has no Gateway frames.
    bool feasible = access.id == Access::ALOHA ||
        (scenario.v8 ? V8Scheduled::feasible(scenario, sf, access.id, seed)
                     : !scheduleFeasibility(scenario.gatewayRules, scenario.clientRules, scenario.clients, scenario.ceiling).reason);
    const auto start = Clock::now();
    Environment env(scenario, sf, seed, frames);
    size_t stateBytes = 0;
    if (access.id == Access::ALOHA) Aloha(env).run();
    else if (scenario.v8) stateBytes = V8Scheduled(env, access.id).run(feasible);
    else if (hybrid && env.gateway.windowUs(0) &&
             env.gateway.limitUs(0) * kAdaptivePeriodUs < env.gateway.windowUs(0) * gatewayFrameTxUs(kMaxClients)) {
        DutyLease lease(env, access.id);
        feasible = lease.feasible();
        stateBytes = lease.run();
    } else stateBytes = Scheduled(env, hybrid ? Access::FRESHNESS : access.id).run();
    const auto wall = std::chrono::duration<double>(Clock::now() - start).count();
    writeReports(scenario, sf, access, seed, env.measure, env.nodes, env.stats, stateBytes, wall, feasible, run,
                 clients);
    if (scenario.dutyMetrics) {
        CsvFile duty(out, "duty.csv", kDutyHeader);
        const auto hours = env.measure.hours(), clientHours = hours * scenario.clients;
        const auto& parts = env.stats.duty;
        double worst = 0;
        for (const auto& node : env.nodes)
            worst = std::max(worst, node.stats.area / env.measure.span() / node.config.period);
        Row(duty).put(kEvidence).put(worst).put(parts.duplicates)
            .put(parts.beacon / hours).put(parts.grant / hours).put(parts.feedback / hours)
            .put(parts.request / clientHours).put(parts.firstData / clientHours)
            .put(parts.retryData / clientHours).finish();
        duty.finish();
    }
    if (scenario.liveMetrics) {
        CsvFile live(out, "live.csv", kLiveHeader);
        writeLiveReport(env.measure, env.nodes, env.stats, live);
        live.finish();
    }
    if (scenario.silenceMetrics) {
        CsvFile silence(out, "silence.csv", kSilenceHeader);
        writeSilenceReport(env.measure, env.nodes, env.stats, silence);
        silence.finish();
    }
    if (scenario.machineGroups) {
        if (scenario.powerDetail)
            for (auto& node : env.nodes) node.stats.waited(node.stats.lastPoll, env.measure.end, env.measure.from);
        const auto header = std::string(kPowerHeader) + (scenario.powerDetail ? kPowerDetailHeader : "");
        CsvFile power(out, "power.csv", header.c_str());
        writePowerReport(env.measure, env.nodes, env.stats, power, scenario.powerDetail);
        power.finish();
        CsvFile list(out, "power_clients.csv", kPowerClientHeader, scenario.powerDetail);
        if (scenario.powerDetail) writePowerClients(env.measure, env.nodes, list);
        list.finish();
    }
    if (scenario.requestBoostMetrics) {
        CsvFile boost(out, "request_boost.csv", kRequestBoostHeader);
        const auto& stats = env.stats;
        Row(boost).put(kEvidence)
            .put(seconds(stats.idleBoostUs) / env.measure.hours(), access.id != Access::ALOHA)
            .ratio(double(stats.positionsLostToIdleBoost), stats.sent)
            .ratio(stats.positions, stats.sent).finish();
        boost.finish();
    }
    frames.finish();
    clients.finish();
    run.finish();
    return 0;
}
}  // namespace experiment

int main(int argc, char** argv) {
    try {
        return experiment::mainCommand(argc, argv);
    } catch (const std::invalid_argument& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return 2;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}
