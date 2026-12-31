// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
// Learned rate x period of one Client with a queue of eight, turns of the newest and the oldest record, and losses.
// g++ -std=c++17 -O2 -Iinclude -Isrc logs/test/iteration-102-repairs/rate.cpp
#include "common/protocol/span_schedule.h"
#include <algorithm>
#include <cstdio>
#include <random>
#include <vector>

using namespace adaptive_lora;
namespace ds = demand_schedule;
namespace ss = span_schedule;

int main() {
    for (const double period : {4.0, 6.67, 14.7, 40.0, 104.0, 180.0}) for (const double loss : {0.1, 0.5, 0.8}) {
        std::mt19937 random(7);
        std::uniform_real_distribution<double> chance;
        double sum = 0, most = 0;
        long count = 0, high = 0, low = 0;
        for (int run = 0; run < 200; ++run) {
            ds::Client client;
            std::vector<uint16_t> queue;
            uint16_t number = 0;
            double next = chance(random) * period;
            bool first = true, turn = false;
            for (uint32_t frame = 1; frame < 6000; ++frame) {
                for (; next < frame; next += period) {
                    ++number;
                    if (queue.size() < 8) queue.push_back(number);
                }
                if (queue.empty() || chance(random) >= (loss > 0.5 ? 0.1 : 0.5)) continue;
                const size_t index = turn ? 0 : queue.size() - 1;
                turn = !turn;
                if (chance(random) < loss) continue;
                const uint16_t record = queue[index];
                queue.erase(queue.begin() + long(index));
                const auto hint = ds::hint(uint64_t(frame) * 7500000, uint64_t(next * 7500000), 7500000);
                ss::slotAnswered(client, frame, uint16_t(frame), hint, true);
                if (client.delivered() && ds::olderRecord(client, frame, record)) continue;
                ss::recordTaken(client, frame, record, !first);
                first = false;
                if (frame <= 600) continue;
                const double value = client.rate * period;
                sum += value;
                most = std::max(most, value);
                high += value > 1.5;
                low += value < 0.67;
                ++count;
            }
        }
        std::printf("T %.1f loss %.1f mean %.2f max %.1f above1.5 %.1f%% below.67 %.1f%%\n", period, loss, sum / double(count), most,
                    100.0 * double(high) / double(count), 100.0 * double(low) / double(count));
    }
}
