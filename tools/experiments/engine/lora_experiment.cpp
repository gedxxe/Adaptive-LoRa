// SPDX-License-Identifier: GPL-3.0-only
#include "environment.h"
#include "report.h"
#include "silence_filter.h"
#include "demand_rule.h"
#include "common/protocol/freshness_scheduler.h"
#include "common/radio/airtime_accountant.h"

#include <array>
#include <chrono>
#include <queue>
#include <utility>

namespace experiment {
using Clock = std::chrono::steady_clock;
constexpr uint16_t kGatewayStream = kPopulationLimit;

struct Anchor {
    size_t session = 0;
    uint32_t lattice = 0;
    double start = 0, acceptedAt = 0;
};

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
    uint64_t numbers = 0;
    Anchor anchor;
    uint32_t boot = 1, receipt = 0;
    uint64_t acceptedSerial = 0;
    bool absent = false;

    Node(const Scenario& s, const SfPolicy& policy, uint64_t seed, uint16_t position)
        : config(configureClient(s, policy, seed, position)), source(s, seed, position, config.period),
          link(s, seed, position, config.startSnr), resets(seed, CLIENT_RESET, position),
          resetMean(s.restartsPerDay > 0 ? 86400 / s.restartsPerDay : kNever),
          nextReset(resetMean < kNever ? nextTime(0, resets.exponential(resetMean)) : kNever) {
        air.configure(s.clientRules, 0);
        stats.finalSf = config.sf;
        stats.period = config.period;
    }

    void reset(const Scenario& s, double t) {
        air.configure(s.clientRules, micros(t));
        if (!s.keepSample) pending = Sample{}, behind.clear();
        numbers = 0;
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
                if (!s.queueDepth) pending = sample;
                else if (sample.number = ++numbers; !pending.serial || behind.size() + 1 < s.queueDepth) {
                    if (pending.serial) behind.push_back(sample);
                    else pending = sample;
                } else if (!s.countRefused) --numbers;
            }
        }
    }

    void sent() {
        pending = Sample{};
        if (behind.empty()) return;
        pending = behind.front();
        behind.erase(behind.begin());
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
    // The firmware admits with the TX watchdog time and charges the real airtime at the end.
    if (reserveUs) air.settle(micros(at) + airUs, airUs);
    const double end = at + seconds(airUs);
    const double until = std::min(end, stop);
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
        gateway.configure(s.gatewayRules, 0);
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
        gateway.configure(s.gatewayRules, micros(at));
        stats.pendingGatewayRestart = at;
        ++gatewayRestarts;
    }

    bool control(uint16_t p, uint32_t frame, double snr, uint64_t purpose, uint64_t extra) const {
        return heard(seed, frame, p, purpose, kControlSf, snr) &&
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
        access == Access::WF_SILENT_LOSS || access == Access::WF_REPLY;
}

// FRESHNESS_SILENT_LIMIT: a Client is silent after this many unanswered polls
// in a row and this time without a Request. Three times the longest report
// period of the iteration 088 plan, which an installer knows.
constexpr uint8_t kSilentPolls = 3;
constexpr double kSilentSeconds = 3 * 900;

// PRESENCE: what the Gateway believes about the power of one Client.
struct PresenceParams {
    double meanUp = 12, meanDown = 12;  // Hours, prior of the two-state model.
    double suspect = 0.2, gone = 0.05, hint = 0.5, maxAnswer = 0.95;
    unsigned suspectRevisit = 2;        // Sweeps between forced polls of a suspect.
    bool sparseBoost = true;
    unsigned keepStreak = 2;            // Same boot ID: 0 learn all silence, 1 none, 2 up to the loss.
};
double option(const char* name, double fallback) {
    const char* text = std::getenv(name);
    return text ? std::atof(text) : fallback;
}
PresenceParams presenceParams() {
    PresenceParams p;
    p.meanUp = option("P_UP", p.meanUp);
    p.meanDown = option("P_DOWN", p.meanDown);
    p.suspect = option("P_SUS", p.suspect);
    p.gone = option("P_GONE", p.gone);
    p.hint = option("P_HINT", p.hint);
    p.maxAnswer = option("P_MAXANS", p.maxAnswer);
    p.suspectRevisit = unsigned(option("P_REV", p.suspectRevisit));
    p.sparseBoost = option("P_BOOST", p.sparseBoost) != 0;
    p.keepStreak = unsigned(option("P_KEEP", p.keepStreak));
    return p;
}
const PresenceParams kPresence = presenceParams();
constexpr double kFramesPerHour = kSecondsPerHour / kFrameSeconds;
const FilterParams kFilter = [] {
    FilterParams p;
    p.meanUp = float(option("F_UP", 12) * kFramesPerHour);
    p.meanDown = float(option("F_DOWN", 12) * kFramesPerHour);
    p.shared = float(option("F_SHARED", p.shared));
    p.forget = float(option("F_FORGET", p.forget));
    return p;
}();
const DemandParams kDemand = [] {
    DemandParams p;
    p.missedReports = float(option("D_MISSED", p.missedReports));
    p.silentPolls = unsigned(option("D_POLLS", p.silentPolls));
    p.probeShare = float(option("D_SHARE", p.probeShare));
    p.weight = float(option("D_WEIGHT", p.weight));
    p.forget = float(option("D_FORGET", p.forget));
    p.probes = unsigned(option("D_PROBES", p.probes));
    p.jump = float(option("D_JUMP", p.jump));
    p.together = option("D_GROUP", p.together) != 0;
    p.pollRate = unsigned(option("D_POLLRATE", p.pollRate));
    return p;
}();
const bool kFilterBoost = option("F_BOOST", 1) != 0;

struct Presence {
    float present = 1;            // P(powered and reachable) after the last poll.
    uint32_t boot = 0;            // Boot ID of the last Request.
    uint32_t heard = 0;           // Frame of the last Request.
    uint32_t lost = 0;            // Frame in which the belief fell below the limit.
    uint32_t since = 0;           // Earliest frame from which a sample can wait.
    PositionHistory before;       // Statistics at the last Request.
    PositionHistory atLoss;       // Statistics when the belief fell below the limit.
};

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
    std::array<Presence, kPopulationLimit> presence{};
    std::array<ClientFilter, kPopulationLimit> filter{};
    std::array<Demand, kPopulationLimit> demand{};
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
        if (access_ == Access::FRESHNESS_SILENT_LIMIT || access_ == Access::WF_REPLY_LIMIT) return {limitSilent(in), rotation};
        if (access_ == Access::PRESENCE || access_ == Access::PRESENCE_NO_GROUP) return {presenceGroup(in), rotation};
        if (access_ == Access::SILENCE || access_ == Access::SILENCE_ALONE) return {silenceGroup(in), rotation};
        if (access_ == Access::DEMAND) return {demandGroup(in), rotation};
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
            else if (access_ == Access::WF_REPLY) {
                // The same index with the empty replies of WiFresh: H is the age at the
                // last answer of any kind, p counts answers, w is the learned report rate.
                scores[p] = replyIndex(in, p);
            } else scores[p] = age;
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

    static double replyIndex(const SelectionInput& in, uint16_t p) {
        const double since = in.time - (in.lastRequest[p] >= 0 ? in.lastRequest[p] : in.sessionStart - kFrameSeconds);
        return in.filter[p].rate() * (in.answered[p] + 1.0) / (in.history[p].polls + 1.0) * since * since;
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
            // Every present Client answers here, so the polls alone tell who is silent.
            if (access_ == Access::WF_REPLY_LIMIT) index[p] = in.unanswered[p] >= kSilentPolls ? 0.0f : float(replyIndex(in, p));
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

    // Expected gain over both explanations of silence: the Client stayed
    // (its whole age counts), or it came back since the last poll (only the
    // time since then can hold a sample).
    Roster presenceGroup(const SelectionInput& in) const {
        const auto count = env_.s.clients;
        const auto budget = env_.s.ceiling;
        uint8_t order[kPopulationLimit], resolved[kPopulationLimit];
        if (!resolveRequestSfs(in.profiles.data(), in.requests.data(), count, resolved)) return Roster{};
        const auto sweep = rotationSweepFrames(kGateway, budget, in.profiles.data(), resolved, count);
        const auto revisit = std::max<uint32_t>(2, uint32_t(params_.revisitFactor) * sweep);
        double index[kPopulationLimit];
        bool forced[kPopulationLimit];
        for (uint16_t p = 0; p < count; ++p) {
            const auto& h = in.history[p];
            const auto& pr = in.presence[p];
            const bool suspect = pr.lost != 0;
            const auto e = freshnessEstimate(suspect ? pr.before : h, in.profiles[p], resolved[p], budget, in.frame,
                                             in.turn, revisit, sweep, params_);
            const double gap = h.lastTurn ? in.frame - h.lastPollFrame : in.frame;
            const double stay = pr.present * std::exp(-gap / (kPresence.meanUp * kFramesPerHour));
            const double back = (1 - pr.present) * (1 - std::exp(-gap / (kPresence.meanDown * kFramesPerHour)));
            const double age = std::min<double>(e.ageFrames, in.frame - pr.since);
            index[p] = stay * gain(e, gap, age) + back * gain(e, gap, std::min(gap, age));
            if (!std::isfinite(index[p])) index[p] = 0;
            forced[p] = waitedTurns(in, p) >= (suspect ? revisit / 2 * kPresence.suspectRevisit : revisit);
            order[p] = uint8_t(p);
        }
        std::sort(order, order + count, [&](uint8_t a, uint8_t b) {
            if (forced[a] != forced[b]) return bool(forced[a]);
            if (!forced[a] && index[a] != index[b]) return index[a] > index[b];
            const auto wa = waitedTurns(in, a), wb = waitedTurns(in, b);
            if (wa != wb) return wa > wb;
            return a < b;
        });
        return packInOrder(kGateway, budget, in.profiles.data(), resolved, order, count);
    }

    // The index of Freshness Mode with the counted report rate, plus the probe rule.
    Roster demandGroup(const SelectionInput& in) const {
        const auto count = env_.s.clients;
        const auto budget = env_.s.ceiling;
        uint8_t order[kPopulationLimit], resolved[kPopulationLimit];
        if (!resolveRequestSfs(in.profiles.data(), in.requests.data(), count, resolved)) return Roster{};
        demandOrder(in, resolved, rotationSweepFrames(kGateway, budget, in.profiles.data(), resolved, count), order);
        return packInOrder(kGateway, budget, in.profiles.data(), resolved, order, count);
    }

public:
    // Direct frame: Beacon with roster, SFs and the ACK bits of the last frame, then DATA slots.
    static uint32_t directBeaconAir(size_t n) {
        return airAtSf(kHeaderSize + rosterBytes(uint8_t(n)) + (n + 7) / 8 + secure::epochBytes + secure::signatureBytes, kControlSf);
    }
    static bool directBeaconFits(size_t n) {
        return kHeaderSize + rosterBytes(uint8_t(n)) + (n + 7) / 8 + secure::epochBytes + secure::signatureBytes <= kRadioPacketLimit;
    }
    uint32_t directSlot(const SelectionInput& in, uint16_t p) const {
        return dataAir(env_.s.ceiling, in.profiles[p]) + kSlotGuardUs;
    }
    std::vector<uint16_t> packDirect(const SelectionInput& in, const uint8_t* order, size_t from = 0) const {
        std::vector<uint16_t> group;
        uint64_t slots = 0;
        for (size_t k = 0; k < env_.s.clients; ++k) {
            const auto p = order[(from + k) % env_.s.clients];
            const auto n = group.size() + 1;
            if (!directBeaconFits(n)) break;
            if (2 * kSignedDelayUs + directBeaconAir(n) + kAfterControlUs + slots + directSlot(in, p) + kAdaptiveTailUs > kAdaptivePeriodUs) {
                if (access_ == Access::ROTATION) break;
                continue;
            }
            slots += directSlot(in, p);
            group.push_back(p);
        }
        return group;
    }
    std::vector<uint16_t> directGroup(const SelectionInput& in, size_t& cursor) const {
        const auto count = env_.s.clients;
        uint8_t order[kPopulationLimit], resolved[kPopulationLimit];
        for (uint16_t p = 0; p < count; ++p) order[p] = uint8_t(p), resolved[p] = kControlSf;
        if (access_ == Access::ROTATION) {
            const auto group = packDirect(in, order, cursor);
            cursor = (cursor + group.size()) % count;
            return group;
        }
        uint32_t sweep = 0;
        for (size_t at = 0; at < count; ++sweep) at += packDirect(in, order, at).size();
        if (access_ == Access::DEMAND) {
            demandOrder(in, resolved, sweep, order);
            return packDirect(in, order);
        }
        if (access_ != Access::FRESHNESS) throw std::invalid_argument("frame_format=direct needs ROTATION, FRESHNESS or DEMAND");
        const auto revisit = std::max<uint32_t>(2, uint32_t(params_.revisitFactor) * sweep);
        FreshnessEstimate e[kPopulationLimit];
        for (uint16_t p = 0; p < count; ++p)
            e[p] = freshnessEstimate(in.history[p], in.profiles[p], kControlSf, env_.s.ceiling, in.frame, in.turn, revisit, sweep, params_);
        std::sort(order, order + count, [&](uint8_t a, uint8_t b) {
            if (e[a].forced != e[b].forced) return e[a].forced;
            if (!e[a].forced && e[a].index != e[b].index) return e[a].index > e[b].index;
            const auto wa = waitedTurns(in, a), wb = waitedTurns(in, b);
            return wa != wb ? wa > wb : a < b;
        });
        return packDirect(in, order);
    }

private:
    void demandOrder(const SelectionInput& in, const uint8_t* resolved, uint32_t sweep, uint8_t* order) const {
        const auto count = env_.s.clients;
        const auto budget = env_.s.ceiling;
        const auto revisit = std::max<uint32_t>(2, uint32_t(params_.revisitFactor) * sweep);
        float index[kPopulationLimit];
        uint8_t rank[kPopulationLimit];  // 2: revisit bound or due probe, 1: by index, 0: silent, only spare places.
        uint8_t probes[kPopulationLimit];
        unsigned waiting = 0;
        for (uint16_t p = 0; p < count; ++p) {
            const auto& h = in.history[p];
            const auto& d = in.demand[p];
            const auto e = freshnessEstimate(h, in.profiles[p], resolved[p], budget, in.frame, in.turn, revisit, sweep, params_);
            const float r = d.rate(e.ratePerFrame, kDemand), gap = float(h.lastTurn ? in.frame - h.lastPollFrame : in.frame);
            const float age = float(h.lastDeliveryFrame ? in.frame - h.lastDeliveryFrame : in.frame + 1);
            const float since = std::min(gap, age), fresh = std::min(age, ClientFilter::freshest(r, since));
            const bool silent = d.silent(in.frame, in.unanswered[p], r, kDemand);
            index[p] = silent ? 0 : std::pow(r, kDemand.weight) * -std::expm1(-r * since) * float(deliveryEstimate(h)) *
                                    (age * age - fresh * fresh);
            rank[p] = waitedTurns(in, p) >= revisit ? 2 : silent ? 0 : 1;
            if (!rank[p] && d.due(in.frame, h.lastPollFrame, kDemand)) probes[waiting++] = uint8_t(p);
            order[p] = uint8_t(p);
        }
        // The due probes that are most overdue in proportion to their silence get the places.
        const auto overdue = [&](uint8_t p) {
            return in.demand[p].wake > in.history[p].lastPollFrame ? 1e9f
                : float(in.frame - in.history[p].lastPollFrame) / float(in.frame - in.demand[p].heard);
        };
        std::sort(probes, probes + waiting, [&](uint8_t a, uint8_t b) {
            const float x = overdue(a), y = overdue(b);
            return x != y ? x > y : a < b;
        });
        for (unsigned k = 0; k < std::min(waiting, kDemand.probes); ++k) rank[probes[k]] = 2;
        std::sort(order, order + count, [&](uint8_t a, uint8_t b) {
            if (rank[a] != rank[b]) return rank[a] > rank[b];
            if (rank[a] == 1 && index[a] != index[b]) return index[a] > index[b];
            const auto wa = waitedTurns(in, a), wb = waitedTurns(in, b);
            if (wa != wb) return wa > wb;
            return a < b;
        });
    }

    Roster silenceGroup(const SelectionInput& in) const {
        const auto count = env_.s.clients;
        const auto budget = env_.s.ceiling;
        uint8_t order[kPopulationLimit], resolved[kPopulationLimit];
        if (!resolveRequestSfs(in.profiles.data(), in.requests.data(), count, resolved)) return Roster{};
        const auto sweep = rotationSweepFrames(kGateway, budget, in.profiles.data(), resolved, count);
        const auto revisit = std::max<uint32_t>(2, uint32_t(params_.revisitFactor) * sweep);
        float index[kPopulationLimit];
        bool forced[kPopulationLimit];
        for (uint16_t p = 0; p < count; ++p) {
            const auto last = in.history[p].lastDeliveryFrame;
            index[p] = in.filter[p].index(in.frame, float(last ? in.frame - last : in.frame + 1), kFilter);
            forced[p] = waitedTurns(in, p) >= revisit;
            order[p] = uint8_t(p);
        }
        std::sort(order, order + count, [&](uint8_t a, uint8_t b) {
            if (forced[a] != forced[b]) return bool(forced[a]);
            if (!forced[a] && index[a] != index[b]) return index[a] > index[b];
            const auto wa = waitedTurns(in, a), wb = waitedTurns(in, b);
            if (wa != wb) return wa > wb;
            return a < b;
        });
        return packInOrder(kGateway, budget, in.profiles.data(), resolved, order, count);
    }

    static double gain(const FreshnessEstimate& e, double gap, double age) {
        const double rate = e.ratePerFrame, x = rate * std::min(gap, age);
        const double fresh = x < 1e-4 ? std::min(gap, age) / 2
                                      : std::max(0.0, 1 / rate - std::min(gap, age) * std::exp(-x) / (1 - std::exp(-x)));
        const double waiting = std::min(age, fresh);
        return rate * (1 - std::exp(-x)) * e.delivery * (age * age - waiting * waiting);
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
    uint32_t emptyBoot = 0;  // Boot ID of an empty reply that the Gateway heard.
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
            if (e_.s.direct) directFrame(lattice, t, fs);
            else frame(lattice, t, fs);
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
        acks_.clear();
        cursor_ = 0;
        origin_ = lattice;
    }

    void directFrame(uint32_t lattice, double t, FrameStats& fs) {
        for (uint16_t p = 0; p < e_.s.clients; ++p) {
            if (e_.sf.adaptive) throw std::invalid_argument("frame_format=direct needs a fixed SF policy");
            input_.profiles[p] = e_.nodes[p].config.sf;
            input_.requests[p] = kControlSf;
        }
        size_t cursor = cursor_;
        const auto group = selector_.directGroup(input_, cursor);
        const auto air = Selector::directBeaconAir(std::max(group.size(), acks_.size()));
        const bool measured = e_.measure.contains(t);
        fs.roster = uint8_t(group.size());
        if (!e_.gateway.reserveFrame(micros(t), air, kAdaptivePeriodUs, e_.s.txReserveUs)) {
            fs.deferred = true;
            if (measured) ++e_.stats.deferred;
            return;
        }
        if (measured) e_.stats.reservedUs += air;
        const double at = e_.launch(lattice, kGatewayStream, BEACON_JITTER, t, kBeaconLaunchUs, 0, fs);
        const auto beacon = e_.gatewayPacket(at, air, measured);
        e_.stats.duty.beacon += e_.measure.overlap(beacon.start, beacon.end);
        fs.beaconTx = beacon.sent();
        if (!beacon.complete) return;
        if (measured) ++e_.stats.sent;
        cursor_ = cursor;
        std::vector<char> hears(e_.s.clients);
        for (uint16_t p = 0; p < e_.s.clients; ++p) {
            auto& node = e_.nodes[p];
            node.advance(e_.s, e_.measure, beacon.end);
            hears[p] = e_.control(p, lattice, node.link.snr(e_.seed, p, lattice), BEACON_RX, EXTRA_BEACON_LOSS) &&
                node.acceptBeacon(e_.s, e_.gatewayRestarts + 1, lattice, beacon.start, beacon.end);
        }
        for (const auto& ack : acks_) {
            auto& node = e_.nodes[ack.position];
            if (hears[ack.position] && node.boot == ack.boot && node.pending.serial == ack.sample.serial) node.sent();
        }
        acks_.clear();
        double start = beacon.end + seconds(kAfterControlUs);
        for (const auto p : group) {
            auto& node = e_.nodes[p];
            input_.history[p].turn(input_.frame, input_.turn);
            input_.answered[p] *= 1.0f - kHistoryDecay;
            Slot slot;
            slot.position = p;
            slot.boot = node.boot;
            slot.snr = node.link.snr(e_.seed, p, lattice);
            node.advance(e_.s, e_.measure, start);
            bool accepted = false;
            if (hears[p] && node.boot == slot.boot && node.pending.serial) {
                slot.sample = node.pending;
                const auto before = input_.history[p];
                input_.history[p].request();
                accepted = data(lattice, start, 0, {node.boot, slot.sample.bytes, node.config.sf}, slot, measured, fs);
                if (!accepted) input_.history[p] = before;
            }
            if (accepted) {
                input_.lastRequest[p] = t;
                acks_.push_back(slot);
            }
            input_.unanswered[p] = accepted ? 0 : uint8_t(std::min(255, input_.unanswered[p] + 1));
            if (access_ == Access::DEMAND) listen(p, accepted ? slot.boot : 0);
            if (e_.s.machineGroups && measured && !node.link.absent(t)) {
                double on = 0;
                for (const auto& o : node.link.off()) if (o.second <= t) on = o.second;
                node.stats.longestWait = std::max(node.stats.longestWait, t - std::max(node.stats.lastPoll, on));
            }
            node.stats.lastPoll = t;
            if (measured) {
                ++e_.stats.polled;
                e_.stats.polledAbsent += node.link.absent(t);
            }
            start += seconds(selector_.directSlot(input_, p));
        }
        ++input_.turn;
    }

    bool usesPresence() const { return access_ == Access::PRESENCE || access_ == Access::PRESENCE_NO_GROUP; }

    bool repliesCount() const { return access_ == Access::WF_REPLY || access_ == Access::WF_REPLY_LIMIT; }
    bool usesFilter() const { return access_ == Access::SILENCE || access_ == Access::SILENCE_ALONE; }
    bool doubted(uint16_t p) const { return usesFilter() ? input_.filter[p].doubt != 0 : input_.presence[p].lost != 0; }

    void observe(uint16_t p, uint32_t request, uint32_t empty) {
        const uint32_t boot = request ? request : empty;
        const auto before = input_.filter[p];
        auto& me = input_.filter[p];
        me.poll(input_.frame, boot, kFilter, e_.s.emptyReply, !request);
        if (access_ != Access::SILENCE || !boot || !before.boot || before.boot == boot || !before.doubt) return;
        for (uint16_t q = 0; q < e_.s.clients; ++q)
            if (q != p) input_.filter[q].supplyReturned(before.heard, before.doubt, input_.frame, me.up, kFilter);
    }

    void listen(uint16_t p, uint32_t boot) {
        auto& me = input_.demand[p];
        if (!boot) {
            if (!me.lost && me.silent(input_.frame, input_.unanswered[p], me.rate(), kDemand)) me.lost = input_.frame;
            return;
        }
        if (kDemand.together && me.lost && boot != me.boot)
            for (uint16_t q = 0; q < e_.s.clients; ++q) {
                auto& other = input_.demand[q];
                // Silent since a period that overlaps with the loss of this Client.
                if (q != p && other.lost && other.heard <= me.lost && me.heard <= other.lost) other.wake = input_.frame;
            }
        me.boot = boot;
        me.heard = input_.frame;
        me.lost = 0;
    }

    void believe(uint16_t p, uint32_t boot, uint32_t polled) {
        auto& pr = input_.presence[p];
        auto& h = input_.history[p];
        const uint32_t frame = input_.frame;
        const double gap = frame - polled;
        if (boot) {
            const bool rebooted = pr.boot && pr.boot != boot, wasLost = pr.lost != 0;
            if (wasLost && (rebooted || kPresence.keepStreak)) {
                // The silence came from the missing power and says nothing about the reports.
                const auto now = h;
                h = rebooted || kPresence.keepStreak == 1 ? pr.before : pr.atLoss;
                h.lastTurn = now.lastTurn;
                h.lastPollFrame = now.lastPollFrame;
                const float meanGap = h.polls > 0 ? h.gapFrames / h.polls : 1;
                h.polls = h.polls * (1 - kHistoryDecay) + 1;
                h.gapFrames = h.gapFrames * (1 - kHistoryDecay) + meanGap;
                h.productive *= 1 - kHistoryDecay;
                h.request();
            }
            if (wasLost && access_ == Access::PRESENCE) wakeGroup(p);
            pr.present = 1;
            pr.boot = boot;
            pr.heard = frame;
            pr.since = 0;
            pr.lost = 0;
            pr.before = h;
            return;
        }
        // Silence: Bayes with the chance that a powered Client had answered.
        const auto e = freshnessEstimate(pr.before, input_.profiles[p], kControlSf, e_.s.ceiling, frame, input_.turn,
                                         UINT32_MAX, 0, kFreshnessParams);
        const double window = std::min(gap, double(frame - pr.since));
        const double answer = std::min(kPresence.maxAnswer, 1 - std::exp(-e.ratePerFrame * window));
        const double stay = pr.present * std::exp(-gap / (kPresence.meanUp * kFramesPerHour));
        const double back = (1 - pr.present) * (1 - std::exp(-gap / (kPresence.meanDown * kFramesPerHour)));
        const double on = (stay + back) * (1 - answer);
        pr.present = float(on / (on + 1 - stay - back));
        if (!pr.lost && pr.present < kPresence.suspect) {
            pr.lost = frame;
            pr.atLoss = h;
        }
        if (pr.present < kPresence.gone) pr.since = frame;
    }

    // One Client of a machine is back. Those that fell silent in the same
    // period probably share its power and get a poll soon.
    void wakeGroup(uint16_t p) {
        const auto& me = input_.presence[p];
        for (uint16_t q = 0; q < e_.s.clients; ++q) {
            auto& other = input_.presence[q];
            if (q == p || !other.lost) continue;
            if (other.heard > me.lost || me.heard > other.lost) continue;
            other.present = std::max(other.present, float(kPresence.hint));
            other.since = input_.history[q].lastPollFrame;
        }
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
            // A suspect gets the longer SF10 slot only at every second probe.
            const bool sparse = ((kPresence.sparseBoost && usesPresence()) || (kFilterBoost && usesFilter())) &&
                doubted(p) && peer.silent % 2;
            input_.requests[p] = (boostRequest(peer.silent) && !peer.idleExempt && !sparse) || peer.hold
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
        if (measured && (usesPresence() || usesFilter()))
            for (uint16_t p = 0; p < e_.s.clients; ++p) {
                if (e_.nodes[p].link.absent(t)) continue;
                ++e_.stats.liveDecisions;
                e_.stats.liveSilent += doubted(p);
            }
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
        uint32_t polledBefore[kMaxClients]{};
        for (uint16_t p = 0; p < e_.s.clients; ++p) {
            auto& node = e_.nodes[p];
            node.advance(e_.s, e_.measure, beacon.end);
            const double snr = node.link.snr(e_.seed, p, lattice);
            const bool accepted = e_.control(p, lattice, snr, BEACON_RX, EXTRA_BEACON_LOSS) &&
                node.acceptBeacon(e_.s, session, lattice, beacon.start, beacon.end);
            if (member < roster.count && p == slots[member].position) {
                auto& slot = slots[member++];
                slot.snr = snr;
                slot.beacon = accepted && (node.pending.serial || e_.s.emptyReply);
                slot.boot = node.boot;
                auto& peer = peers_[p];
                ++peer.opportunity;
                if (peer.hold) --peer.hold;
                if (peer.idleExempt) --peer.idleExempt;
                polledBefore[member - 1] = input_.history[p].lastPollFrame;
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
            peer.silent = plan.slots[k].boot || slots[k].emptyBoot ? 0 : uint8_t(std::min(255, peer.silent + 1));
            input_.unanswered[slots[k].position] = peer.silent;
            if (usesFilter()) observe(slots[k].position, plan.slots[k].boot, slots[k].emptyBoot);
            if (access_ == Access::DEMAND) listen(slots[k].position, plan.slots[k].boot ? plan.slots[k].boot : slots[k].emptyBoot);
            if (usesPresence()) believe(slots[k].position, plan.slots[k].boot, polledBefore[k]);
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
            if (slot.boot == node.boot && e_.control(slot.position, lattice, slot.snr, GRANT_RX, EXTRA_GRANT_LOSS)) {
                heardGrant |= slotBit(k);
                node.stats.appliedSf(e_.measure, plan.slots[k].sf, grant.end);
            }
        }
        dataRounds(lattice, grant.end, plan, slots, heardGrant, measured, countGrant, fs);
    }

    // An empty reply has the size and the slot of a Request and starts no DATA.
    void emptyReply(uint32_t lattice, double start, double at, uint8_t rsf, Slot& slot) {
        const auto p = slot.position;
        auto& node = e_.nodes[p];
        const auto packet = transmit(node.air, e_.measure, at, requestAir(rsf), std::min(node.nextReset, e_.measure.end),
                                     node.stats.txSeconds, e_.s.txReserveUs);
        e_.stats.duty.request += e_.measure.overlap(packet.start, packet.end);
        if (!packet.complete || packet.end >= e_.nextGatewayRestart() ||
            !receiveWindow(micros(packet.end), micros(start), requestAir(rsf)) ||
            !heard(e_.seed, lattice, p, REQUEST_RX, rsf, slot.snr)) return;
        slot.emptyBoot = node.boot;
        input_.lastRequest[p] = lattice * kFrameSeconds;
        if (repliesCount()) input_.answered[p] = std::min(input_.history[p].polls, input_.answered[p] + 1.0f);
        if (rsf > requestSfFor(input_.profiles[p])) peers_[p].hold = kRequestBoostHold;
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
        if (!node.pending.serial) {
            if (e_.s.emptyReply) emptyReply(lattice, start, at, rsf, slot);
            return result;
        }
        const auto txBudget = clientFrameTxUs(node.pending.bytes);
        if (!node.air.reserveFrame(micros(at), txBudget, kAdaptivePeriodUs, e_.s.txReserveUs)) return result;
        slot.countedReservation = e_.measure.contains(at);
        if (slot.countedReservation) e_.stats.reservedUs += txBudget;
        const auto packet = transmit(node.air, e_.measure, at, requestAir(rsf), std::min(node.nextReset, e_.measure.end), node.stats.txSeconds,
                                     e_.s.txReserveUs);
        e_.stats.duty.request += e_.measure.overlap(packet.start, packet.end);
        if (slot.countedReservation) e_.stats.usedFromReservations += packet.duration();
        if (packet.sent()) slot.sample = node.pending;  // ERR-109: freeze bytes and identity only when the Request goes out.
        if (!packet.complete || packet.end >= e_.nextGatewayRestart() ||
            !receiveWindow(micros(packet.end), micros(start), requestAir(rsf)) ||
            !heard(e_.seed, lattice, p, REQUEST_RX, rsf, slot.snr)) return result;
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
        const auto packet = transmit(node.air, e_.measure, at, air, std::min(node.nextReset, e_.measure.end), node.stats.txSeconds,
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
            !heard(e_.seed, lattice, p, DATA_RX + round, assignment.sf, slot.snr)) return false;
        ++fs.dataRx;
        if (measured) ++e_.stats.dataRx;
        if (!round && countGrant) ++e_.stats.firstRx;
        auto& adr = peers_[p].adr;
        adr.deliveredFrame = input_.frame;
        adr.deliveredOpportunity = peers_[p].opportunity;
        adr.deliveredSf = assignment.sf;
        input_.history[p].delivery(input_.frame);
        if (usesFilter() || repliesCount()) input_.filter[p].delivery(input_.frame, uint16_t(slot.sample.number), kFilter);
        if (access_ == Access::DEMAND)
            input_.demand[p].delivery(input_.frame, slot.sample.stream, uint16_t(slot.sample.number), kDemand);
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
                    if (node.boot != slot.boot || !e_.control(slot.position, lattice, slot.snr, BITMAP_RX + round, EXTRA_BITMAP_LOSS + round)) continue;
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
    std::vector<Slot> acks_;  // DATA of the last direct frame, acknowledged by the next Beacon.
    size_t cursor_ = 0;
    Selector selector_;
    const Access access_;
    const bool idleExemption_;
    SelectionInput input_{{0}};
    std::array<Peer, kPopulationLimit> peers_{};
    uint32_t origin_ = 0;
};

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
    }

    void run() {
        for (uint32_t lattice = 0; lattice * kFrameSeconds < e_.measure.end; ++lattice) {
            const double t = lattice * kFrameSeconds;
            const double until = std::min(e_.measure.end, t + kFrameSeconds);
            e_.advanceLinks(t);
            FrameStats fs;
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
                return;
            case EventKind::ARRIVAL: {
                const auto sample = node.generate(e_.measure);
                add({sample.generatedAt + node.source.alohaDelay(), EventKind::LAUNCH, event.position, node.boot, sample});
                add({node.source.next(), EventKind::ARRIVAL, event.position});
                return;
            }
            case EventKind::LAUNCH:
                if (event.boot == node.boot && signal.packet.end <= event.at) launch(event, lattice, fs);
                return;
            case EventKind::FINISH:
                if (signal.serial != event.sample.serial || signal.session != e_.gatewayRestarts || !signal.captured || !signal.decoded) return;
                if (e_.measure.contains(signal.packet.start)) {
                    ++e_.stats.dataRx;
                    ++e_.stats.firstRx;
                }
                ++fs.dataRx;
                ++fs.distinct;
                e_.stats.deliver(e_.measure, node.stats, node.config.deadline, event.sample.generatedAt, event.sample.bytes, event.at);
                return;
        }
    }

    void launch(const Event& event, uint32_t lattice, FrameStats& fs) {
        auto& node = e_.nodes[event.position];
        const auto airUs = dataAir(event.sample.bytes, sf_);
        const auto packet = transmit(node.air, e_.measure, event.at, airUs, std::min(node.nextReset, e_.measure.end), node.stats.txSeconds,
                                     e_.s.txReserveUs);
        if (!packet.sent()) return;
        e_.stats.duty.firstData += e_.measure.overlap(packet.start, packet.end);
        ++fs.dataTx;
        if (e_.measure.contains(packet.start)) ++e_.stats.dataTx;

        const double snr = node.link.snr(e_.seed, event.position, lattice);
        bool captured = true;
        for (uint16_t p = 0; p < e_.s.clients; ++p) {
            auto& other = signals_[p];
            if (p == event.position || other.packet.end <= event.at) continue;
            const double difference = snr - other.snr;
            if (!(difference > 0 && difference >= e_.s.captureDb)) captured = false;
            if (!(difference < 0 && -difference >= e_.s.captureDb)) other.captured = false;
        }
        auto& signal = signals_[event.position];
        signal = {packet, snr, event.sample.serial, e_.gatewayRestarts, captured,
                  heard(e_.seed, lattice, event.position, DATA_RX, sf_, snr)};
        if (packet.complete) add({packet.end, EventKind::FINISH, event.position, node.boot, event.sample});
    }

    Environment& e_;
    uint8_t sf_ = kBaseSf;
    std::array<Signal, kPopulationLimit> signals_{};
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
        !scheduleFeasibility(scenario.gatewayRules, scenario.clientRules, scenario.clients, scenario.ceiling).reason;
    const auto start = Clock::now();
    Environment env(scenario, sf, seed, frames);
    size_t stateBytes = 0;
    if (access.id == Access::ALOHA) Aloha(env).run();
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
