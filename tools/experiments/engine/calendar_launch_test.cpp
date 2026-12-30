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

void choices() {
    using C = CalendarLaunch;
    for (const double before : {0.001, 0.02, 0.039, 0.041}) {
        check(takes(C::DENSE_OLD, before) == (before > 0.04), "old choice", before);
        for (const auto arm : {C::DENSE, C::V10, C::V11}) check(takes(arm, before), "sample missed", before);
    }
    for (const auto arm : {C::DENSE_OLD, C::DENSE, C::V10, C::V11}) check(!takes(arm, -0.001), "sample of the future", arm);
}
}  // namespace experiment

int main() {
    experiment::windows();
    experiment::choices();
    return experiment::failures != 0;
}
