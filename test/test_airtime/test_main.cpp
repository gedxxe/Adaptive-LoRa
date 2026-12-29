// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
// The LoRa airtime engine: the whole SX1262 grid against the independent
// Python reference (tools/lora_airtime.py), the schedule revision 2 closed
// form, known values, and property and boundary checks.
#include <unity.h>
#include <cstdio>
#include "lora_airtime.h"
#include "common/protocol/multiclient_protocol.h"

using namespace adaptive_lora;
using lora::Bandwidth;
using lora::Ldro;
using lora::PhyParams;

namespace {
// Computed by `python tools/lora_airtime.py --digest`. tools/test_lora_airtime.py
// checks that this file names the digest of the Python reference.
constexpr uint64_t kPythonGridDigest = 0xCE7D839B6343B31Cull;
constexpr uint32_t kPythonGridPoints = 3932160;
constexpr uint16_t kGridPreambles[] = {1, 8, 12, 65535};
constexpr Ldro kLdroModes[] = {Ldro::AUTO, Ldro::OFF, Ldro::ON};

// The schedule revision 2 closed form, valid for BW125, CR4/5, preamble 8,
// explicit header, CRC and no LDRO. Kept here as the reference the engine
// replaced.
uint32_t legacyAirAtSf(size_t bytes, uint8_t sf) {
    const auto bits = 8 * bytes + 44 - 4 * sf;
    const auto symbolGroups = (bits + 4 * sf - 1) / (4 * sf);
    return (81 + 20 * symbolGroups) * (2u << sf);
}

void engine_matches_the_independent_python_reference_over_the_whole_grid() {
    uint64_t digest = 0xCBF29CE484222325ull;
    uint32_t points = 0;
    for (uint8_t sf = 5; sf <= 12; ++sf)
        for (const auto bw : lora::kBandwidths)
            for (uint8_t cr = 5; cr <= 8; ++cr)
                for (const auto preamble : kGridPreambles)
                    for (int crc = 0; crc <= 1; ++crc)
                        for (int header = 0; header <= 1; ++header)
                            for (const auto ldro : kLdroModes) {
                                const PhyParams p{sf, bw, cr, preamble, crc == 1, header == 1, ldro};
                                for (size_t length = 0; length <= 255; ++length) {
                                    uint64_t air = lora::timeOnAirUs(p, length);
                                    TEST_ASSERT_TRUE(air > 0);
                                    for (int byte = 0; byte < 8; ++byte) {
                                        digest = (digest ^ (air & 0xFF)) * 0x100000001B3ull;
                                        air >>= 8;
                                    }
                                    ++points;
                                }
                            }
    std::printf("AIRTIME_GRID,points=%u,digest=0x%08X%08X\n", unsigned(points), unsigned(digest >> 32),
                unsigned(digest & 0xFFFFFFFFu));
    TEST_ASSERT_EQUAL_UINT32(kPythonGridPoints, points);
    TEST_ASSERT_TRUE(digest == kPythonGridDigest);
}

void engine_equals_the_revision_2_closed_form_for_the_scheduled_phy() {
    for (uint8_t sf = phy::dataSf; sf <= phy::maxDataSf; ++sf)
        for (size_t bytes = 0; bytes <= 255; ++bytes)
            TEST_ASSERT_EQUAL_UINT32(legacyAirAtSf(bytes, sf), multiclient::airAtSf(bytes, sf));
    // The calendar terms therefore keep their revision 2 values.
    TEST_ASSERT_EQUAL_UINT32(legacyAirAtSf(113 + 3, 9), multiclient::beaconAir(1));
    TEST_ASSERT_EQUAL_UINT32(legacyAirAtSf(69, 9), multiclient::requestAir());
}

void engine_reproduces_known_values() {
    // SF12, BW125, CR4/5, 10 B, explicit header, CRC, LDRO on: 991.232 ms.
    TEST_ASSERT_EQUAL_UINT64(991232, lora::timeOnAirUs(PhyParams{12, Bandwidth::BW125, 5, 8, true, true, Ldro::AUTO}, 10));
    // The longest wire-v7 DATA packet, 112 B at SF10: 1.108 s (protocol page).
    TEST_ASSERT_EQUAL_UINT64(1107968, lora::timeOnAirUs(phy::params(10), 112));
    // SF7 BW125 symbol 1.024 ms; SF5 BW500 symbol 64 us.
    TEST_ASSERT_EQUAL_UINT32(1024, lora::symbolUs(7, Bandwidth::BW125));
    TEST_ASSERT_EQUAL_UINT32(64, lora::symbolUs(5, Bandwidth::BW500));
    TEST_ASSERT_EQUAL_UINT32(524288, lora::symbolUs(12, Bandwidth::BW7_8));
}

void ldro_follows_the_symbol_time() {
    // AUTO switches on at 16.384 ms: SF11 and SF12 at BW125, SF10 at BW62.5.
    TEST_ASSERT_FALSE(lora::ldroActive(phy::params(10)));
    TEST_ASSERT_TRUE(lora::ldroActive(phy::params(11)));
    TEST_ASSERT_TRUE(lora::ldroActive(PhyParams{10, Bandwidth::BW62_5, 5, 8, true, true, Ldro::AUTO}));
    TEST_ASSERT_FALSE(lora::ldroActive(PhyParams{12, Bandwidth::BW500, 5, 8, true, true, Ldro::AUTO}));
    TEST_ASSERT_TRUE(lora::ldroActive(PhyParams{12, Bandwidth::BW250, 5, 8, true, true, Ldro::AUTO}));
    TEST_ASSERT_TRUE(lora::ldroActive(PhyParams{7, Bandwidth::BW500, 5, 8, true, true, Ldro::ON}));
    TEST_ASSERT_FALSE(lora::ldroActive(PhyParams{12, Bandwidth::BW125, 5, 8, true, true, Ldro::OFF}));
    // RadioLib uses >= 16.0 ms. No SX1262 symbol time lies in [16.0, 16.384) ms,
    // so both thresholds select the same setting.
    for (uint8_t sf = 5; sf <= 12; ++sf)
        for (const auto bw : lora::kBandwidths) {
            const auto us = lora::symbolUs(sf, bw);
            TEST_ASSERT_FALSE(us >= 16000 && us < lora::kLdroSymbolUs);
        }
}

void airtime_properties_hold_over_the_grid() {
    for (uint8_t sf = 5; sf <= 12; ++sf)
        for (const auto bw : lora::kBandwidths)
            for (uint8_t cr = 5; cr <= 8; ++cr)
                for (const auto ldro : kLdroModes) {
                    const PhyParams p{sf, bw, cr, 8, true, true, ldro};
                    const auto symbol = lora::symbolUs(sf, bw);
                    for (size_t length = 0; length <= 255; ++length) {
                        const auto air = lora::timeOnAirUs(p, length);
                        // Never shorter than preamble, sync and header-rate symbols.
                        TEST_ASSERT_TRUE(air * 4 >= uint64_t(4 * 8 + 17 + 32) * symbol || sf < 7);
                        if (length) {
                            const auto shorter = lora::timeOnAirUs(p, length - 1);
                            // Monotonic, and each step is zero or one coding group.
                            TEST_ASSERT_TRUE(air >= shorter);
                            TEST_ASSERT_TRUE(air == shorter || air - shorter == uint64_t(cr) * symbol);
                        }
                        auto longer = p;
                        ++longer.preamble;
                        TEST_ASSERT_EQUAL_UINT64(air + symbol, lora::timeOnAirUs(longer, length));
                        auto noCrc = p;
                        noCrc.crc = false;
                        TEST_ASSERT_TRUE(lora::timeOnAirUs(noCrc, length) <= air);
                        auto implicit = p;
                        implicit.explicitHeader = false;
                        TEST_ASSERT_TRUE(lora::timeOnAirUs(implicit, length) <= air);
                        auto off = p, on = p;
                        off.ldro = Ldro::OFF;
                        on.ldro = Ldro::ON;
                        TEST_ASSERT_TRUE(lora::timeOnAirUs(off, length) <= lora::timeOnAirUs(on, length));
                        if (ldro != Ldro::AUTO && bw != Bandwidth::BW7_8) {
                            // Halving the bandwidth doubles the time exactly at a fixed LDRO.
                            const auto narrower = static_cast<Bandwidth>(static_cast<uint8_t>(bw) - 1);
                            if (lora::bandwidthDivisor(narrower) == 2 * lora::bandwidthDivisor(bw)) {
                                auto half = p;
                                half.bw = narrower;
                                TEST_ASSERT_EQUAL_UINT64(2 * air, lora::timeOnAirUs(half, length));
                            }
                        }
                    }
                }
}

void invalid_parameters_have_no_airtime() {
    TEST_ASSERT_EQUAL_UINT64(0, lora::timeOnAirUs(phy::params(4), 10));
    TEST_ASSERT_EQUAL_UINT64(0, lora::timeOnAirUs(phy::params(13), 10));
    TEST_ASSERT_EQUAL_UINT64(0, lora::timeOnAirUs(phy::params(9), 256));
    PhyParams p = phy::params(9);
    p.crDenominator = 4;
    TEST_ASSERT_EQUAL_UINT64(0, lora::timeOnAirUs(p, 10));
    p.crDenominator = 9;
    TEST_ASSERT_EQUAL_UINT64(0, lora::timeOnAirUs(p, 10));
    p = phy::params(9);
    p.preamble = 0;
    TEST_ASSERT_EQUAL_UINT64(0, lora::timeOnAirUs(p, 10));
    p = phy::params(9);
    p.bw = static_cast<Bandwidth>(10);
    TEST_ASSERT_EQUAL_UINT64(0, lora::timeOnAirUs(p, 10));
    // Boundaries of the valid range.
    TEST_ASSERT_TRUE(lora::timeOnAirUs(phy::params(5), 0) > 0);
    TEST_ASSERT_TRUE(lora::timeOnAirUs(phy::params(12), 255) > 0);
    // Longest possible packet: SF12, BW7.8, CR4/8, 65535 preamble symbols, 255 B.
    const PhyParams longest{12, Bandwidth::BW7_8, 8, 65535, true, true, Ldro::ON};
    TEST_ASSERT_TRUE(lora::timeOnAirUs(longest, 255) > 34000000000ull);
}
}  // namespace

void setUp() {}
void tearDown() {}

int main() {
    UNITY_BEGIN();
    RUN_TEST(engine_matches_the_independent_python_reference_over_the_whole_grid);
    RUN_TEST(engine_equals_the_revision_2_closed_form_for_the_scheduled_phy);
    RUN_TEST(engine_reproduces_known_values);
    RUN_TEST(ldro_follows_the_symbol_time);
    RUN_TEST(airtime_properties_hold_over_the_grid);
    RUN_TEST(invalid_parameters_have_no_airtime);
    return UNITY_END();
}
