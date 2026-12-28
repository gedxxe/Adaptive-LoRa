// SPDX-License-Identifier: GPL-3.0-only
#include <unity.h>
#include <random>
#include "common/protocol/beacon_frame.h"

namespace bf = adaptive_lora::beacon_frame;
namespace v9 = bf::v9;
using adaptive_lora::kRadioPacketLimit;

namespace {
constexpr uint8_t kExample[] = {
    0x07, 0x17, 0xc8, 0x00, 0xc4, 0xa0, 0x09, 0xff, 0xe0, 0xab, 0x40, 0x00, 0x14, 0x08,
    0x18, 0x00, 0x00, 0x00, 0x08, 0x02, 0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
    0x81, 0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f,
};

void decodes_and_encodes_python_vector() {
    v9::Beacon beacon;
    TEST_ASSERT_TRUE(v9::decode(kExample, sizeof(kExample), beacon));
    TEST_ASSERT_EQUAL_UINT8(3, beacon.n);
    TEST_ASSERT_EQUAL_UINT8(18, beacon.frames);
    TEST_ASSERT_EQUAL_UINT8(32, beacon.ceiling);
    TEST_ASSERT_EQUAL_UINT8(32, beacon.ackBack);
    TEST_ASSERT_EQUAL_UINT8(2, beacon.bitmap.count());
    TEST_ASSERT_TRUE(beacon.bitmap.has(0) && beacon.bitmap.has(2));
    TEST_ASSERT_EQUAL_UINT8(2, beacon.count[0]);
    TEST_ASSERT_EQUAL_UINT8(8, beacon.every[0]);
    TEST_ASSERT_EQUAL_UINT8(0, beacon.every[1]);
    TEST_ASSERT_EQUAL_UINT8(127, beacon.entries[1].position);
    TEST_ASSERT_EQUAL_UINT8(10, beacon.entries[1].sf);
    TEST_ASSERT_EQUAL_UINT8(5, beacon.entries[2].position);
    TEST_ASSERT_EQUAL_UINT8(31, beacon.open[1].frame);
    TEST_ASSERT_EQUAL_UINT8(129, beacon.echoes[1].slot);
    TEST_ASSERT_EQUAL_UINT8(15, beacon.echoes[1].tag[7]);
    TEST_ASSERT_EQUAL_UINT(5, v9::slotCount(beacon));
    // Frame, first slot, slots, first slot time, first open slot time, open slots.
    const uint32_t expected[][6] = {{0, 0, 2, 1098784, 2523616, 6}, {1, 2, 1, 340000, 1203488, 8}, {2, 3, 0, 340000, 543424, 9},
                                    {8, 3, 1, 340000, 1203488, 8}, {16, 4, 1, 340000, 1203488, 8}, {17, 5, 0, 340000, 543424, 9}};
    for (const auto& row : expected) {
        const auto frame = v9::frameSlots(beacon, uint8_t(row[0]));
        TEST_ASSERT_EQUAL_UINT32(row[1], frame.first);
        TEST_ASSERT_EQUAL_UINT32(row[2], frame.count);
        TEST_ASSERT_EQUAL_UINT32(row[3], frame.firstUs);
        TEST_ASSERT_EQUAL_UINT32(row[4], frame.firstOpenUs);
        TEST_ASSERT_EQUAL_UINT32(row[5], frame.open);
        TEST_ASSERT_EQUAL_UINT8(158, v9::openSlotId(frame.open - 2, frame.open));
        TEST_ASSERT_EQUAL_UINT32(v9::reservedStartUs(158, beacon.ceiling), v9::openStartUs(frame, frame.open - 2, beacon.ceiling));
        TEST_ASSERT_EQUAL_UINT32(v9::reservedStartUs(159, beacon.ceiling), v9::openStartUs(frame, frame.open - 1, beacon.ceiling));
    }
    TEST_ASSERT_EQUAL_UINT8(0, v9::frameSlots(beacon, 16).entries[0]);  // The repeat belongs to the first entry.
    uint8_t out[kRadioPacketLimit]{};
    TEST_ASSERT_EQUAL_UINT(sizeof(kExample), v9::encode(beacon, out, sizeof(out)));
    TEST_ASSERT_EQUAL_UINT8_ARRAY(kExample, out, sizeof(kExample));
}

void rejects_bad_fields_and_preserves_output() {
    v9::Beacon beacon;
    beacon.ceiling = 17;
    for (size_t i = 0; i < sizeof(kExample); ++i)
        TEST_ASSERT_FALSE(v9::decode(kExample, i, beacon));
    TEST_ASSERT_EQUAL_UINT8(17, beacon.ceiling);
    uint8_t bytes[sizeof(kExample)];
    // Entries, frames, ACK distance, ACK slots, open receptions, repeat flag, repeat distance, frame list, padding, echo.
    for (const auto& invalid : {std::pair<size_t, uint8_t>{0, 0x87}, {0, 0x06}, {1, 0x07}, {2, 0xc0}, {3, 0x20}, {4, 0xc5},
                               {4, 0x44}, {5, 0x80}, {6, 0x0d}, {10, 0x00}, {14, 0x10}, {18, 0x09}, {19, 0x03}}) {
        std::copy(kExample, kExample + sizeof(kExample), bytes);
        bytes[invalid.first] = invalid.second;
        TEST_ASSERT_FALSE_MESSAGE(v9::decode(bytes, sizeof(bytes), beacon), "malformed byte");
    }
    TEST_ASSERT_TRUE(v9::decode(kExample, sizeof(kExample), beacon));
    beacon.entries[1].position = 0;
    TEST_ASSERT_FALSE(v9::valid(beacon));
    beacon.entries[1].position = 127;
    beacon.entries[1].sf = 11;
    TEST_ASSERT_FALSE(v9::valid(beacon));
    beacon.entries[1].sf = 10;
    beacon.open[1].frame = 0;
    TEST_ASSERT_FALSE(v9::valid(beacon));
    beacon.open[1].frame = 31;
    TEST_ASSERT_TRUE(v9::valid(beacon));
    beacon.bitmap.set(127);
    TEST_ASSERT_FALSE(v9::valid(beacon));
    beacon.bitmap = {};
    beacon.e = 0;
    beacon.every[0] = 17;
    TEST_ASSERT_TRUE(v9::valid(beacon));
    beacon.every[0] = 18;  // The repeat is behind the span.
    TEST_ASSERT_FALSE(v9::valid(beacon));
    beacon.every[0] = 1;
    beacon.entries[2].position = 0;  // The repeat meets another slot of the same Client.
    TEST_ASSERT_FALSE(v9::valid(beacon));
    const uint8_t empty[] = {0, 0x10, 0, 0, 0, 0};
    TEST_ASSERT_TRUE(v9::decode(empty, sizeof(empty), beacon));
    TEST_ASSERT_TRUE(v9::validSpan(UINT32_MAX - 1, 2));
    TEST_ASSERT_FALSE(v9::validSpan(UINT32_MAX, 2));
}

// The longest frame of a role and the 2 s of a transmission that does not end must fit into each limit (R33).
void network_whose_frames_break_a_limit_is_refused() {
    namespace rg = adaptive_lora::regulatory;
    namespace phy = adaptive_lora::phy;
    using adaptive_lora::kTxTimeoutUs;
    constexpr uint8_t ceiling = 32;
    const uint64_t beacon = v9::beaconAir(1, 0, v9::kMinFrames, 1, 0, 1) + kTxTimeoutUs;
    const uint64_t data = bf::dataAir(ceiling, phy::maxDataSf) + kTxTimeoutUs;
    const auto check = [&](const rg::AccessRules& gateway, const rg::AccessRules& client) {
        return v9::admissionError(gateway, client, ceiling, phy::maxDataSf);
    };
    TEST_ASSERT_NULL(check({}, {}));
    for (const bool dwell : {false, true}) {
        const auto rules = [&](uint64_t limit) {
            rg::AccessRules r;
            (dwell ? r.dwell : r.duty) = {3600000000ull, limit};
            return r;
        };
        TEST_ASSERT_NULL(check(rules(beacon), rules(data)));
        TEST_ASSERT_EQUAL_STRING("schedule_gateway_frame_exceeds_access_rule", check(rules(beacon - 1), rules(data)));
        TEST_ASSERT_EQUAL_STRING("schedule_client_frame_exceeds_access_rule", check(rules(beacon), rules(data - 1)));
    }
    for (const uint8_t bad : {0, 65})
        TEST_ASSERT_EQUAL_STRING("schedule_invalid_network", v9::admissionError({}, {}, bad, phy::maxDataSf));
    // Of the present profiles only the hopping one is refused here, and the check of the record refuses it first.
    // So no valid record reaches this refusal in setup().
    for (const auto& profile : rg::kProfiles)
        for (unsigned bytes = 1; bytes <= 64; ++bytes)
            TEST_ASSERT_EQUAL(profile.minChannels > 1, v9::admissionError(rg::accessRules(profile, true),
                rg::accessRules(profile, false), uint8_t(bytes), phy::maxDataSf) != nullptr);
}

void random_valid_tables_round_trip() {
    std::mt19937 random(9041);
    for (unsigned trial = 0; trial < 1000; ++trial) {
        v9::Beacon data;
        data.frames = uint8_t(2 + random() % 31);
        data.ceiling = uint8_t(1 + random() % 64);
        data.ackBack = 32;
        data.m = uint8_t(random() % 129);
        for (unsigned i = 0; i < data.m; ++i) if (random() % 2) data.bitmap.set(i);
        data.o = uint8_t(random() % 32);
        for (unsigned i = 0; i < data.o; ++i)
            data.open[i] = {uint8_t(i), uint8_t(i / 2)};
        for (unsigned f = 0; f < data.frames; ++f) {
            const unsigned wanted = random() % 10;
            const auto first = uint8_t(random() % 128);
            for (unsigned i = 0; i < wanted && data.n < v9::kMaxEntries; ++i) {
                data.entries[data.n++] = {uint8_t((first + i) % 128), uint8_t(7 + random() % 4), data.ceiling};
                data.every[data.n - 1] = random() % 3 || f + 1 == data.frames ? 0 : uint8_t(1 + random() % (data.frames - f - 1));
                ++data.count[f];
                if (v9::validCalendar(data)) continue;
                data.every[--data.n] = 0;
                --data.count[f];
                break;
            }
        }
        if (data.o) {
            data.e = 1;
            data.echoes[0].slot = uint8_t(128 + random() % data.o);
            for (auto& byte : data.echoes[0].tag) byte = uint8_t(random());
            if (!v9::validCalendar(data)) data.e = 0;
        }
        uint8_t bytes[kRadioPacketLimit]{}, after[kRadioPacketLimit]{};
        const auto size = v9::encode(data, bytes, sizeof(bytes));
        TEST_ASSERT_NOT_EQUAL(0, size);
        v9::Beacon decoded;
        TEST_ASSERT_TRUE(v9::decode(bytes, size, decoded));
        TEST_ASSERT_EQUAL_UINT(size, v9::encode(decoded, after, sizeof(after)));
        TEST_ASSERT_EQUAL_UINT8_ARRAY(bytes, after, size);
        TEST_ASSERT_EQUAL_MEMORY(&data.bitmap, &decoded.bitmap, sizeof(data.bitmap));
        TEST_ASSERT_EQUAL_UINT(v9::slotCount(data), v9::slotCount(decoded));
        TEST_ASSERT_FALSE(v9::decode(bytes, size - 1, decoded));
    }
}
}  // namespace

int main() {
    UNITY_BEGIN();
    RUN_TEST(decodes_and_encodes_python_vector);
    RUN_TEST(rejects_bad_fields_and_preserves_output);
    RUN_TEST(network_whose_frames_break_a_limit_is_refused);
    RUN_TEST(random_valid_tables_round_trip);
    return UNITY_END();
}
