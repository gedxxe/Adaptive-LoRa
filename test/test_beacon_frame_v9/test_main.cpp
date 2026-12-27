// SPDX-License-Identifier: GPL-3.0-only
#include <unity.h>
#include <random>
#include "common/protocol/beacon_frame.h"

namespace bf = adaptive_lora::beacon_frame;
namespace v9 = bf::v9;
using adaptive_lora::kRadioPacketLimit;

namespace {
constexpr uint8_t kExample[] = {
    0x06, 0x4f, 0x88, 0x03, 0x12, 0x00, 0x7f, 0xc0, 0x3a, 0x50, 0x20, 0x60, 0x00, 0x20,
    0x02, 0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x41, 0x08, 0x09, 0x0a, 0x0b,
    0x0c, 0x0d, 0x0e, 0x0f,
};

void decodes_and_encodes_python_vector() {
    v9::Beacon beacon;
    TEST_ASSERT_TRUE(v9::decode(kExample, sizeof(kExample), beacon));
    TEST_ASSERT_EQUAL_UINT8(3, beacon.n);
    TEST_ASSERT_EQUAL_UINT8(3, beacon.frames);
    TEST_ASSERT_EQUAL_UINT8(32, beacon.ceiling);
    TEST_ASSERT_EQUAL_UINT8(16, beacon.ackBack);
    TEST_ASSERT_EQUAL_UINT(5, beacon.bitmap);
    TEST_ASSERT_EQUAL_UINT8(2, beacon.count[0]);
    TEST_ASSERT_EQUAL_UINT8(127, beacon.entries[1].position);
    TEST_ASSERT_EQUAL_UINT8(10, beacon.entries[1].sf);
    TEST_ASSERT_EQUAL_UINT8(0, beacon.entries[2].position);
    TEST_ASSERT_EQUAL_UINT8(15, beacon.open[1].frame);
    TEST_ASSERT_EQUAL_UINT8(65, beacon.echoes[1].slot);
    TEST_ASSERT_EQUAL_UINT8(15, beacon.echoes[1].tag[7]);
    const auto first = v9::frameSlots(beacon, 0);
    TEST_ASSERT_EQUAL_UINT32(1078304, first.firstUs);
    TEST_ASSERT_EQUAL_UINT32(2619616, first.firstOpenUs);
    TEST_ASSERT_EQUAL_UINT8(6, first.open);
    const auto second = v9::frameSlots(beacon, 1);
    TEST_ASSERT_EQUAL_UINT8(2, second.first);
    TEST_ASSERT_EQUAL_UINT32(340000, second.firstUs);
    TEST_ASSERT_EQUAL_UINT32(1299488, second.firstOpenUs);
    TEST_ASSERT_EQUAL_UINT8(8, second.open);
    TEST_ASSERT_EQUAL_UINT8(158, v9::openSlotId(first.open - 2, first.open));
    TEST_ASSERT_EQUAL_UINT8(158, v9::openSlotId(second.open - 2, second.open));
    TEST_ASSERT_EQUAL_UINT32(v9::reservedStartUs(158, beacon.ceiling),
                             v9::openStartUs(first, first.open - 2, beacon.ceiling));
    TEST_ASSERT_EQUAL_UINT32(v9::reservedStartUs(159, beacon.ceiling),
                             v9::openStartUs(second, second.open - 1, beacon.ceiling));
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
    for (const auto& invalid : {std::pair<size_t, uint8_t>{0, 0x80}, {1, 0x10}, {2, 0x00}, {3, 0xff},
                               {4, 0x17}, {13, 0x21}, {14, 0x01}, {23, 0x02}, {23, 0x42}}) {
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
    beacon.open[1].frame = 15;
    beacon.bitmap |= uint64_t{1} << 63;
    TEST_ASSERT_FALSE(v9::valid(beacon));
    const uint8_t empty[] = {0, 0x20, 0, 0, 0, 0};
    TEST_ASSERT_TRUE(v9::decode(empty, sizeof(empty), beacon));
    TEST_ASSERT_TRUE(v9::validSpan(UINT32_MAX - 1, 2));
    TEST_ASSERT_FALSE(v9::validSpan(UINT32_MAX, 2));
}

void random_valid_tables_round_trip() {
    std::mt19937 random(9041);
    for (unsigned trial = 0; trial < 1000; ++trial) {
        v9::Beacon data;
        data.frames = uint8_t(2 + random() % 15);
        data.ceiling = uint8_t(1 + random() % 64);
        data.ackBack = 16;
        data.m = uint8_t(random() % 65);
        data.bitmap = (uint64_t(random()) << 32 | random()) & v9::slotMask(data.m);
        data.o = uint8_t(random() % 32);
        for (unsigned i = 0; i < data.o; ++i)
            data.open[i] = {uint8_t(i), uint8_t(i / 2)};
        for (unsigned f = 0; f < data.frames; ++f) {
            const unsigned wanted = random() % 10;
            const auto first = uint8_t(random() % 128);
            for (unsigned i = 0; i < wanted && data.n < v9::kMaxSlots; ++i) {
                data.entries[data.n++] = {uint8_t((first + i) % 128), uint8_t(7 + random() % 4), data.ceiling};
                ++data.count[f];
                if (v9::validCalendar(data)) continue;
                --data.n;
                --data.count[f];
                break;
            }
        }
        if (data.o) {
            data.e = 1;
            data.echoes[0].slot = uint8_t(64 + random() % data.o);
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
        TEST_ASSERT_EQUAL_UINT64(data.bitmap, decoded.bitmap);
        TEST_ASSERT_FALSE(v9::decode(bytes, size - 1, decoded));
    }
}
}  // namespace

int main() {
    UNITY_BEGIN();
    RUN_TEST(decodes_and_encodes_python_vector);
    RUN_TEST(rejects_bad_fields_and_preserves_output);
    RUN_TEST(random_valid_tables_round_trip);
    return UNITY_END();
}
