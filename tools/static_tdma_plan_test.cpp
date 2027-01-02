// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2027 I Gede Bagus Jayendra. Attribution terms: see NOTICE
// Read plan settings on stdin and emit the existing model's unwrapped slots.
#define main experimentCommand
#include "experiments/engine/lora_experiment.cpp"
#undef main
#include <iostream>

namespace experiment {
// The engine already grants this fixture access to its static TDMA slots.
struct CalendarTable {
    static void print(Environment& env) {
        V8Scheduled engine(env, Access::FIXED_TDMA);
        engine.reset(0);
        std::cout << engine.fixedStride_ << '\n';
        for (size_t f = 0; f < std::min<size_t>(120, engine.places_.size()); ++f)
            for (const auto& slot : engine.places_[f])
                std::cout << f << ' ' << slot.p << ' ' << std::llround(slot.at * 1e6) << '\n';
    }
};
}

int main() {
    using namespace experiment;
    Scenario s;
    uint64_t window, gateway, client;
    std::cin >> s.clients >> s.fixedSyncS >> s.fixedWeight >> s.fixedSlotWeight >> s.fixedGuardUs >>
        s.fixedAirtime >> s.fixedTailUs >> window >> gateway >> client;
    unsigned ceiling;
    std::cin >> ceiling;
    s.ceiling = uint8_t(ceiling);
    s.hours = 0.25;
    s.warmup = 0;
    s.v8 = s.fixedDense = s.fixedLaunch = s.pacedDuty = true;
    s.fixedManySlots = false;
    s.txReserveUs = adaptive_lora::kTxTimeoutUs;
    s.gatewayRules.duty = {window, gateway};
    s.clientRules.duty = {window, client};
    CsvFile disabled{"", "", "", false};
    Environment env(s, kSfPolicies[0], 1, disabled);
    for (auto& node : env.nodes) {
        unsigned sf;
        std::cin >> node.config.period >> sf;
        node.config.sf = uint8_t(sf);
    }
    if (!std::cin) return 2;
    CalendarTable::print(env);
}
