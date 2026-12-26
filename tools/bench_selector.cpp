// SPDX-License-Identifier: GPL-3.0-only
// Feeds the production selectors with the outcomes that the two-board study
// would give: a registry in which one Client exists. No radio, no clock.
#include "common/protocol/freshness_scheduler.h"

#include <algorithm>
#include <cstdio>
#include <random>

using namespace adaptive_lora;
using namespace adaptive_lora::multiclient;

namespace {
constexpr uint16_t kGateway = 1;
constexpr uint32_t kFrames = 600;
constexpr unsigned kRuns = 100;
struct Window { uint32_t first, last; };
constexpr Window kWindows[]{{1, 60}, {481, 600}};

struct Shares { double window[2]{}; };

// Share of sent frames that poll the one live Client, for one run.
Shares replay(bool freshness, uint16_t registered, double loss, uint64_t seed) {
    std::mt19937_64 random(seed);
    Rotation rotation{registered};
    PositionHistory history[kPopulationLimit];
    uint8_t silent[kPopulationLimit]{}, hold[kPopulationLimit]{};
    uint8_t dataSf[kPopulationLimit], requestSf[kPopulationLimit];
    std::fill(dataSf, dataSf + kPopulationLimit, uint8_t(7));
    const uint16_t live = registeredId(0, kGateway);
    Shares shares;
    for (uint32_t frame = 1; frame <= kFrames; ++frame) {
        for (uint16_t p = 0; p < registered; ++p)
            requestSf[p] = boostRequest(silent[p]) || hold[p] ? phy::maxDataSf : kControlSf;
        const Roster group = freshness
            ? selectFreshness(kGateway, 32, dataSf, requestSf, history, registered, frame, frame)
            : rotation.select(kGateway, 32, dataSf, requestSf);
        for (uint8_t k = 0; k < group.count; ++k) {
            const auto& node = group.nodes[k];
            const auto p = registryPosition(node.id, kGateway);
            if (hold[p]) --hold[p];
            history[p].turn(frame, frame);
            const bool answered = node.id == live && double(random() >> 11) / 9007199254740992.0 >= loss;
            if (node.id == live)
                for (unsigned w = 0; w < 2; ++w)
                    if (frame >= kWindows[w].first && frame <= kWindows[w].last)
                        shares.window[w] += 1.0 / (kWindows[w].last - kWindows[w].first + 1);
            silent[p] = answered ? 0 : uint8_t(std::min(255, silent[p] + 1));
            if (!answered) continue;
            history[p].request();
            history[p].delivery(frame);
            if (node.requestSf > kControlSf) hold[p] = kRequestBoostHold;
        }
    }
    return shares;
}
}  // namespace

int main() {
    std::puts("table,payload_b,sf,clients_per_frame");
    for (const uint8_t payload : {uint8_t(32), uint8_t(64)})
        for (uint8_t sf = 7; sf <= 10; ++sf) {
            uint8_t profiles[kPopulationLimit];
            std::fill(profiles, profiles + kPopulationLimit, sf);
            Rotation rotation{kPopulationLimit};
            std::printf("capacity,%u,%u,%u\n", unsigned(payload), unsigned(sf),
                        unsigned(rotation.select(kGateway, payload, profiles).count));
        }
    std::puts("table,clients_per_frame,gateway_airtime_us");
    for (uint8_t count = 1; count <= 3; ++count)
        std::printf("airtime,%u,%u\n", unsigned(count), unsigned(gatewayFrameTxUs(count)));
    std::puts("table,rule,registered,poll_loss,first_frame,last_frame,mean_share,lowest_run,highest_run");
    for (const uint16_t registered : {uint16_t(1), uint16_t(4), uint16_t(8)})
        for (const double loss : {0.0, 0.1, 0.2, 0.4})
            for (const bool freshness : {false, true}) {
                double mean[2]{}, low[2]{1, 1}, high[2]{};
                for (unsigned seed = 1; seed <= kRuns; ++seed) {
                    const auto run = replay(freshness, registered, loss, seed);
                    for (unsigned w = 0; w < 2; ++w) {
                        mean[w] += run.window[w] / kRuns;
                        low[w] = std::min(low[w], run.window[w]);
                        high[w] = std::max(high[w], run.window[w]);
                    }
                }
                for (unsigned w = 0; w < 2; ++w)
                    std::printf("share,%s,%u,%.1f,%u,%u,%.3f,%.3f,%.3f\n", freshness ? "FRESHNESS" : "ROTATION",
                                unsigned(registered), loss, unsigned(kWindows[w].first), unsigned(kWindows[w].last),
                                mean[w], low[w], high[w]);
            }
}
