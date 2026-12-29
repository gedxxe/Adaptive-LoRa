// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#include <unity.h>
#include <random>
#include <vector>
#include "common/radio/airtime_accountant.h"

using adaptive_lora::AirtimeAccountant;

namespace {
constexpr uint64_t kWindow = 3600000000;
constexpr uint32_t kLimit = 36000000;
constexpr uint32_t kBurst = 3200000;
constexpr uint32_t kWatchdog = 2000000;

void boot_refill_and_refunds_are_exact() {
    constexpr uint64_t boot = 100;
    constexpr uint32_t air = 1000000;
    AirtimeAccountant account;
    account.configure({{kWindow, kLimit}, {}}, boot, kBurst);
    TEST_ASSERT_EQUAL_UINT64(0, account.availableUs(boot));
    TEST_ASSERT_EQUAL_UINT64(kLimit, account.limitUs(0));
    TEST_ASSERT_EQUAL_UINT64(kLimit - kBurst, account.paceUs(0));
    const auto window = account.paceWindowUs(0);
    TEST_ASSERT_EQUAL_UINT64(kWindow + 360000, window);
    const auto charge = air + kWatchdog;
    const auto eligible = boot + (charge * window - 1) / account.paceUs(0) + 1;
    TEST_ASSERT_FALSE(account.admit(eligible - 1, charge));
    TEST_ASSERT_TRUE(account.admit(eligible, charge));
    account.refund();
    TEST_ASSERT_EQUAL_UINT64(charge, account.availableUs(eligible));
    TEST_ASSERT_TRUE(account.admit(eligible, charge));
    account.settle(eligible + air, air);
    TEST_ASSERT_EQUAL_UINT64(kWatchdog, account.availableUs(eligible));
    TEST_ASSERT_EQUAL_UINT64(air, account.totals().txUs);
    TEST_ASSERT_EQUAL_UINT64(kBurst, account.availableUs(UINT64_MAX));
}

void dwell_and_small_limits_keep_the_rolling_hold() {
    constexpr uint64_t dwellWindow = 20000000;
    constexpr uint32_t dwell = 2800000;
    AirtimeAccountant account;
    account.configure({{kWindow, kLimit}, {dwellWindow, dwell}}, 0, kBurst);
    const auto full = kBurst * account.paceWindowUs(0) / account.paceUs(0) + 1;
    TEST_ASSERT_EQUAL_UINT64(dwell, account.availableUs(full));
    TEST_ASSERT_EQUAL_UINT64(dwell, account.paceUs(1));
    TEST_ASSERT_FALSE(account.admit(full, dwell + 1));
    TEST_ASSERT_TRUE(account.admit(full, dwell));
    account.settle(full + dwell, dwell);
    TEST_ASSERT_EQUAL_UINT64(0, account.availableUs(full + dwell));
    account.configure({{kWindow, kBurst}, {}}, full, kBurst);
    TEST_ASSERT_EQUAL_UINT64(kBurst, account.paceUs(0));
    TEST_ASSERT_FALSE(account.admit(full + kWindow, 1));
    TEST_ASSERT_TRUE(account.admit(full + adaptive_lora::regulatory::airtimeRetentionUs(kWindow), 1));
}

struct Interval { uint64_t start, end, before; };

uint64_t accumulated(const std::vector<Interval>& packets, uint64_t at) {
    const auto next = std::upper_bound(packets.begin(), packets.end(), at,
        [](uint64_t time, const Interval& item) { return time < item.start; });
    if (next == packets.begin()) return 0;
    const auto& previous = *(next - 1);
    return previous.before + std::min(at, previous.end) - previous.start;
}

void exact_window_check_with_resets_and_aborts() {
    std::mt19937 rng(9043);
    // Model a worst-case fast local clock using a local window that is
    // 100 ppm longer than the rule's real-time window.
    constexpr uint64_t observedWindow = kWindow + kWindow / 10000;
    for (unsigned trial = 0; trial < 20; ++trial) {
        AirtimeAccountant account;
        account.configure({{kWindow, kLimit}, {}}, 0, kBurst);
        std::vector<Interval> packets;
        uint64_t now = 0, airtime = 0, lastReset = 0;
        for (unsigned i = 0; i < 16000; ++i) {
            now += 1 + rng() % 20000000;
            if (trial && now - lastReset >= 120000000 + rng() % 1200000000) {
                lastReset = now;
                account.configure({{kWindow, kLimit}, {}}, now, kBurst);
            }
            const uint32_t nominal = 40000 + rng() % 1160001;
            if (!account.admit(now, nominal + kWatchdog)) continue;
            const auto outcome = rng() % 20;
            if (outcome == 0) {
                account.refund();
                continue;
            }
            // Keep the whole charge after an abort. A good packet returns
            // the unused watchdog reserve.
            const auto length = outcome == 1 ? nominal + kWatchdog : nominal;
            packets.push_back({now, now + length, airtime});
            airtime += length;
            now += length;
            account.settle(now, length);
        }
        TEST_ASSERT_GREATER_THAN_UINT(10, packets.size());
        for (const auto& packet : packets) {
            // The overlap of a sliding window with all packets is
            // piecewise linear. Its extrema lie at packet edges or an
            // edge shifted back by one window.
            for (const auto edge : {packet.start, packet.end}) {
                for (const auto start : {edge, edge > observedWindow ? edge - observedWindow : 0}) {
                    const auto used = accumulated(packets, start + observedWindow) - accumulated(packets, start);
                    TEST_ASSERT_LESS_OR_EQUAL_UINT64(kLimit, used);
                }
            }
        }
    }
}
}  // namespace

int main() {
    UNITY_BEGIN();
    RUN_TEST(boot_refill_and_refunds_are_exact);
    RUN_TEST(dwell_and_small_limits_keep_the_rolling_hold);
    RUN_TEST(exact_window_check_with_resets_and_aborts);
    return UNITY_END();
}
