// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
// The dense calendar with fixed_launch=1: its launch, its receive window and the moment of its choice.
#define main experimentCommand
#include "lora_experiment.cpp"
#undef main

namespace experiment {
using namespace adaptive_lora;

int failures = 0;
void check(bool passed, const char* what, double value) {
    if (!passed) std::printf("%s: %.6f\n", what, value), ++failures;
}

struct CalendarLaunch {
    enum Arm { DENSE_OLD, DENSE, V10, V11 };
    static constexpr double kSlot = 7500;  // Start of the slot, s.
    static Scenario scenario(Arm arm, uint32_t guardUs) {
        Scenario s;
        s.clients = 2;
        s.hours = 24;
        s.warmup = 0;
        s.periodA = 60;
        s.rf = Rf::HOMOGENEOUS;
        s.margin = 60;  // No loss by the link.
        s.fadingDb = 0;
        s.fixedHoldS = 7200;
        s.fixedSyncS = 240;
        s.clockDrift = 100;
        if (arm == DENSE_OLD || arm == DENSE) {
            s.v8 = s.fixedDense = true;
            s.fixedGuardUs = guardUs;
            s.fixedLaunch = arm == DENSE;
        } else {
            s.v8 = s.wireV9 = s.firmwareLaunch = true;
            s.toldRescue = s.lateRescue = arm == V11;
        }
        return s;
    }
    Scenario config;
    CsvFile disabled{"", "", "", false};
    Environment env;
    V8Scheduled engine;
    double radioFree = 0;
    FrameStats frame;

    CalendarLaunch(Arm arm, uint32_t guardUs)
        : config(scenario(arm, guardUs)), env(config, kSfPolicies[0], 892001, disabled),
          engine(env, arm == DENSE_OLD || arm == DENSE ? Access::FIXED_TDMA : Access::ADAPTIVE) {
        for (auto& node : env.nodes) node.pending = Sample{1, 1, 100, 32, 1};
        for (auto& client : engine.clients_) client.anchored = client.confirmed = true, client.resetBoot = 1;
    }
    // A frame without a sync. Its first slot is this long before the end of the hold since the last sync.
    bool firstSlot(double before) {
        engine.reset(0);
        constexpr uint32_t frames = 961;
        const double t = frames * engine.frameS_, at = engine.places_[frames].front().at;
        const auto p = engine.places_[frames].front().p;
        check(at == 0, "this frame has a sync", at);
        for (auto& client : engine.clients_) client.anchored = false;
        engine.clients_[p].anchored = engine.clients_[p].confirmed = true;
        engine.clients_[p].resetBoot = 1;
        auto& node = env.nodes[p];
        // The sync started 960 frames ago, 7,200 s. The hold counts from its end.
        node.anchor = {1, frames + 1 - 960, t - 960 * engine.frameS_, t + at + before - config.fixedHoldS};
        engine.denseFree_ = 0;
        engine.denseFrame(frames, frames + 1, t, frame);
        return env.stats.dataTx > 0;
    }
    // One slot of a Client whose clock is late by errorUs. True if the Gateway has its DATA.
    bool slot(uint8_t p, double start, double errorUs) {
        auto& node = env.nodes[p];
        node.anchor = {1, 0, start - errorUs / config.clockDrift, start - errorUs / config.clockDrift};
        const auto received = env.stats.dataRx;
        engine.data(0, 1000, {p, kBaseSf, 32}, p, start, 0, true, radioFree, frame);
        return env.stats.dataRx > received;
    }
};

// A sample that arrives this long before the slot, in one arm. True if the packet carries it.
bool takes(CalendarLaunch::Arm arm, double before) {
    CalendarLaunch run(arm, 0);
    auto& node = run.env.nodes[0];
    while (node.source.next() < 7000) node.source.take();
    const double start = node.source.next() + before;
    node.pending = {};
    run.slot(0, start, 0);
    return run.env.stats.dataTx == 1;
}

void windows() {
    using C = CalendarLaunch;
    constexpr uint32_t guard = 230400;  // 32 us for each second of a hold of 7,200 s.
    // Each slot has the launch window beside its guard, so the limit is the half guard and that window.
    constexpr double most = guard / 2 + kLaunchUs;
    for (const double error : {0.0, 59000.0}) {
        check(C(C::DENSE_OLD, guard).slot(0, C::kSlot, error), "old window lost DATA", error);
        check(C(C::DENSE, guard).slot(0, C::kSlot, error), "window lost DATA", error);
    }
    for (const double error : {61000.0, guard / 2.0, most - 100}) {
        C old(C::DENSE_OLD, guard), paid(C::DENSE, guard);
        check(!old.slot(0, C::kSlot, error) && old.frame.launchMisses == 1, "old window launched", error);
        check(paid.slot(0, C::kSlot, error) && !paid.frame.launchMisses, "paid window lost DATA", error);
    }
    C late(C::DENSE, guard);
    check(!late.slot(0, C::kSlot, most + 100) && late.frame.launchMisses == 1 && !late.env.stats.dataTx, "launch after the window", most + 100);
    check(!C(C::DENSE, 0).slot(0, C::kSlot, 61000), "a calendar without a guard launched late", 61000);

    // Two neighbours: the first as late as its window allows, the second on time or early by the half guard.
    const double length = seconds(bf::slotUs({0, kBaseSf, 32}) + guard);
    C pair(C::DENSE, guard);
    check(pair.slot(0, C::kSlot, most - 100), "late neighbour lost", most);
    check(pair.radioFree <= C::kSlot + length - guard / 2 / kUsPerSecond, "overlap with an early neighbour", pair.radioFree - C::kSlot);
    check(pair.slot(1, C::kSlot + length, 0), "next slot lost", 0);
}

void expiry() {
    using C = CalendarLaunch;
    // The sync part of a frame lasts 0.6 s. The old check took its end also in a frame that has none.
    for (const double before : {0.01, 0.3, 1.0}) check(C(C::DENSE, 1440000).firstSlot(before), "first slot before the expiry lost", before);
    for (const double before : {-0.01, -0.3, -1.0}) check(!C(C::DENSE, 1440000).firstSlot(before), "slot after the expiry", before);
    check(!C(C::DENSE_OLD, 1440000).firstSlot(0.3), "the old check changed", 0.3);
}

void choices() {
    using C = CalendarLaunch;
    for (const double before : {0.001, 0.02, 0.039, 0.041}) {
        check(takes(C::DENSE_OLD, before) == (before > 0.04), "old choice", before);
        for (const auto arm : {C::DENSE, C::V10, C::V11}) check(takes(arm, before), "sample missed", before);
    }
    for (const auto arm : {C::DENSE_OLD, C::DENSE, C::V10, C::V11}) check(!takes(arm, -0.001), "sample of the future", arm);
}

// The table with the airtime limit of each Client. Half of the Clients need SF10.
struct CalendarTable {
    Scenario config;
    CsvFile disabled{"", "", "", false};
    Environment env;
    V8Scheduled engine;
    static const SfPolicy& linkPolicy() {
        return *std::find_if(std::begin(kSfPolicies), std::end(kSfPolicies), [](const SfPolicy& x) { return !std::strcmp(x.name, "FIXED_LINK"); });
    }
    static Scenario scenario(uint64_t ppm, bool airtime, double hours) {
        auto s = CalendarLaunch::scenario(CalendarLaunch::DENSE, 230400);
        s.clients = 40;
        s.ceiling = s.payloadMin = s.payloadMax = 32;
        s.hours = hours;
        s.rf = Rf::SF_MIX;
        s.sfWeights[0] = s.sfWeights[3] = 0.5, s.sfWeights[1] = s.sfWeights[2] = 0;
        s.periodMix = PeriodMix::TWO_CLASS;
        s.periodB = 900;
        s.fastShare = 0.5;
        s.fixedWeight = 0.5;
        s.fixedRepeats = 4;
        s.fixedSyncS = 120;
        s.controlLoss = 0.95;  // Late Clients that are on time again after a sync.
        s.clockDrift = 16;
        s.txReserveUs = kTxTimeoutUs;
        s.pacedDuty = true;
        s.clientRules.duty = {3600000000ull, 3600 * ppm};
        s.fixedAirtime = airtime;
        return s;
    }
    CalendarTable(uint64_t ppm, bool airtime, double hours = 24)
        : config(scenario(ppm, airtime, hours)), env(config, linkPolicy(), 892001, disabled), engine(env, Access::FIXED_TDMA) { engine.reset(0); }
    uint64_t withoutAirtime() {
        engine.run(true);
        uint64_t count = 0;
        for (const auto& node : env.nodes) count += node.air.totals().framesDeferred;
        return count;
    }
    // Slots, each after the end of the one before it.
    std::vector<std::pair<uint16_t, double>> slots() const {
        std::vector<std::pair<uint16_t, double>> found;
        double free = 0;
        for (size_t f = 0; f < engine.places_.size(); ++f)
            for (const auto& place : engine.places_[f]) {
                const double at = double(f) * engine.frameS_ + place.at;
                check(at >= free - 1e-6, "slots overlap", at);
                free = at + seconds(bf::slotUs({uint8_t(place.p), env.nodes[place.p].config.sf, config.ceiling}) + config.fixedGuardUs);
                found.push_back({place.p, at});
            }
        return found;
    }
    // Frames with time left in which a Client could still start and end a slot, at the earliest moment that its limit allows.
    unsigned idleFrames() const {
        std::vector<double> ready(config.clients, 0);
        unsigned count = 0;
        for (size_t f = 0; f < engine.places_.size(); ++f) {
            const double begin = double(f) * engine.frameS_;
            const auto stride = engine.fixedStride_;
            double free = begin + (f % stride ? 0 : seconds(bf::beaconAir(0, 0, 0) + bf::kVerifyGapUs));
            const double stop = begin + engine.frameS_ - ((f + 1) % stride ? 0 : seconds(bf::kTailUs + bf::kPrepareUs + kBeaconLaunchUs));
            bool idle = false;
            for (const auto& place : engine.places_[f]) {
                const double at = begin + place.at;
                // Between two slots the next one may only wait for the first Client that can use the time.
                for (uint16_t p = 0; p < config.clients; ++p)
                    idle |= std::max(ready[p], free) < at - 1e-6 && std::max(ready[p], free) + length(p) <= stop - 1e-6;
                const auto pace = paceOf(env.nodes[place.p].air, config);
                ready[place.p] = at + seconds(kLaunchUs + config.fixedGuardUs / 2) +
                    seconds(bf::dataAir(config.ceiling, env.nodes[place.p].config.sf)) * double(pace.windowUs) / double(pace.limitUs - pace.reserveUs);
                free = at + length(place.p);
            }
            for (uint16_t p = 0; p < config.clients; ++p) idle |= std::max(ready[p], free) + length(p) <= stop - 1e-6;
            count += idle;
        }
        return count;
    }
    double length(uint16_t p) const {
        return seconds(bf::slotUs({uint8_t(p), env.nodes[p].config.sf, config.ceiling}) + config.fixedGuardUs);
    }
    // Every slot is used, and each second launch of a Client is as late as its window allows.
    uint64_t refused() const {
        std::vector<AirtimeAccountant> air(config.clients);
        for (auto& account : air) account.configure(config.clientRules, 0, clientBurst(config));
        std::vector<bool> late(config.clients);
        uint64_t count = 0;
        for (const auto& [p, at] : slots()) {
            const auto start = at < 7200 ? 0 : micros(at) + (late[p] ? kLaunchUs + config.fixedGuardUs / 2 - 1 : 0);
            const auto length = bf::dataAir(config.ceiling, env.nodes[p].config.sf);
            if (!start) continue;  // The account fills after the start.
            late[p] = !late[p];
            if (!air[p].reserveFrame(start, length, 0, config.txReserveUs)) ++count;
            else check(air[p].admit(start, length), "not admitted", at);
        }
        return count;
    }
};

void airtime() {
    // The account starts empty, so the first slots after the start have no airtime. After 2 h there may be no other.
    check(CalendarTable(4000, false).withoutAirtime() > 2 * CalendarTable(4000, false, 2).withoutAirtime(), "every slot had airtime without the option", 0);
    const auto start = CalendarTable(4000, true, 2).withoutAirtime(), day = CalendarTable(4000, true).withoutAirtime();
    check(day == start, "slots without airtime", double(day - start));
    // At this limit the table is full, so slots stand at the least distance.
    check(CalendarTable(14000, true).refused() == 0, "a late slot took the airtime of the next one", 0);
    // A frame may not stop at a moment at which every Client waits, if one of them can send later in it.
    for (const uint64_t ppm : {4000, 8000, 14000}) {
        const auto idle = CalendarTable(ppm, true).idleFrames();
        check(!idle, "frames with time that a Client could use", idle);
        check(CalendarTable(ppm, true).refused() == 0, "a slot without airtime after a wait", double(ppm));
    }
    const auto plain = CalendarTable(4000, false).slots(), spaced = CalendarTable(4000, true).slots();
    check(plain != spaced, "the limit changed nothing", 0);
    const auto wide = CalendarTable(900000, false).slots();
    check(wide == CalendarTable(900000, true).slots(), "a wide limit changed the table", double(wide.size()));
    check(plain == wide, "the table without the option depends on the limit", 0);
}
}  // namespace experiment

int main() {
    experiment::airtime();
    experiment::windows();
    experiment::expiry();
    experiment::choices();
    return experiment::failures != 0;
}
