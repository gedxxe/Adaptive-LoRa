// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#include <unity.h>
#include <random>
#include "common/protocol/beacon_frame.h"
#include "common/protocol/span_schedule.h"

namespace bf = adaptive_lora::beacon_frame;
namespace v10 = bf::v10;
using adaptive_lora::kRadioPacketLimit;

namespace {
constexpr uint8_t kExample[] = {
    0x07, 0x17, 0xc8, 0x00, 0xc4, 0xb4, 0x01, 0x3f, 0xfc, 0x15, 0x68, 0x00, 0x02, 0x81,
    0x03, 0x00, 0x00, 0x00, 0x01, 0x00, 0x02, 0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06,
    0x07, 0xd9, 0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f,
};
// A list in the form FIRST beside one entry, and in the form TURNS. Packed by a separate Python program from the table of the layout.
constexpr uint8_t kFirst[] = {
    0x84, 0x67, 0xc2, 0x40, 0xc2, 0x68, 0xa3, 0x0a, 0x02, 0x41, 0x21, 0x00, 0x83, 0x54,
    0xa3, 0xc2, 0x00, 0x00, 0x00, 0x00, 0xd8, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
    0x08,
};
constexpr uint8_t kTurns[] = {0x84, 0x53, 0xc0, 0x00, 0x00, 0x00, 0x04, 0x82, 0x10, 0x88, 0x12, 0x11, 0x35, 0x0e};

void decodes_and_encodes_python_vector() {
    v10::Beacon beacon;
    TEST_ASSERT_TRUE(v10::decode(kExample, sizeof(kExample), beacon));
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
    TEST_ASSERT_EQUAL_UINT8(217, beacon.echoes[1].slot);
    TEST_ASSERT_EQUAL_UINT8(15, beacon.echoes[1].tag[7]);
    TEST_ASSERT_EQUAL_UINT(5, v10::slotCount(beacon));
    TEST_ASSERT_TRUE(beacon.rescue.often);
    TEST_ASSERT_EQUAL_UINT8(4, beacon.rescue.choices());
    // Frame, first slot, slots, first slot time, first open slot time, open slots.
    const uint32_t expected[][6] = {{0, 0, 2, 1098784, 2523616, 6}, {1, 2, 1, 340000, 1203488, 8}, {2, 3, 0, 340000, 543424, 9},
                                    {8, 3, 1, 340000, 1203488, 8}, {16, 4, 1, 340000, 1203488, 8}, {17, 5, 0, 340000, 543424, 9}};
    for (const auto& row : expected) {
        const auto frame = v10::frameSlots(beacon, uint8_t(row[0]));
        TEST_ASSERT_EQUAL_UINT32(row[1], frame.first);
        TEST_ASSERT_EQUAL_UINT32(row[2], frame.count);
        TEST_ASSERT_EQUAL_UINT32(row[3], frame.firstUs);
        TEST_ASSERT_EQUAL_UINT32(row[4], frame.firstOpenUs);
        TEST_ASSERT_EQUAL_UINT32(row[5], frame.open);
        TEST_ASSERT_EQUAL_UINT8(246, v10::openSlotId(frame.open - 2, frame.open));
        TEST_ASSERT_EQUAL_UINT32(v10::reservedStartUs(246, beacon.ceiling), v10::openStartUs(frame, frame.open - 2, beacon.ceiling));
        TEST_ASSERT_EQUAL_UINT32(v10::reservedStartUs(247, beacon.ceiling), v10::openStartUs(frame, frame.open - 1, beacon.ceiling));
    }
    TEST_ASSERT_EQUAL_UINT8(0, v10::frameSlots(beacon, 16).slots[0].entry);  // The repeat belongs to the first entry.
    uint8_t out[kRadioPacketLimit]{};
    TEST_ASSERT_EQUAL_UINT(sizeof(kExample), v10::encode(beacon, out, sizeof(out)));
    TEST_ASSERT_EQUAL_UINT8_ARRAY(kExample, out, sizeof(kExample));
}

struct WantedSlot { uint8_t frame, position, sf; };
struct WantedFrame { uint32_t firstUs, firstOpenUs; uint8_t open; };
template <size_t S, size_t F>
void checkSlots(const v10::Beacon& beacon, const WantedSlot (&slots)[S], const WantedFrame (&frames)[F]) {
    TEST_ASSERT_EQUAL_UINT(S, v10::slotCount(beacon));
    TEST_ASSERT_EQUAL_UINT8(F, beacon.frames);
    unsigned at = 0;
    for (unsigned f = 0; f < F; ++f) {
        const auto frame = v10::frameSlots(beacon, uint8_t(f));
        TEST_ASSERT_EQUAL_UINT8(at, frame.first);
        TEST_ASSERT_EQUAL_UINT32(frames[f].firstUs, frame.firstUs);
        TEST_ASSERT_EQUAL_UINT32(frames[f].firstOpenUs, frame.firstOpenUs);
        TEST_ASSERT_EQUAL_UINT8(frames[f].open, frame.open);
        for (unsigned i = 0; i < frame.count; ++i, ++at) {
            TEST_ASSERT_LESS_THAN_UINT(S, at);
            TEST_ASSERT_EQUAL_UINT8(slots[at].frame, f);
            TEST_ASSERT_EQUAL_UINT8(slots[at].position, frame.slots[i].position);
            TEST_ASSERT_EQUAL_UINT8(slots[at].sf, frame.slots[i].sf);
        }
    }
    TEST_ASSERT_EQUAL_UINT(S, at);
}

void both_list_forms_match_their_vectors() {
    v10::Beacon beacon;
    uint8_t out[kRadioPacketLimit]{};
    TEST_ASSERT_TRUE(v10::decode(kFirst, sizeof(kFirst), beacon));
    TEST_ASSERT_EQUAL_UINT8(v10::List::FIRST, beacon.list.form);
    TEST_ASSERT_EQUAL_UINT8(5, beacon.list.cycle);
    TEST_ASSERT_EQUAL_UINT8(v10::kOpenBase, beacon.echoes[0].slot);
    checkSlots(beacon, {{0, 1, 7}, {1, 20, 8}, {2, 6, 10}, {3, 20, 8}, {4, 15, 9}, {5, 20, 8}, {5, 1, 7}},
               {{1057824, 1863552, 7}, {340000, 1203488, 8}, {340000, 1863552, 7}, {340000, 1203488, 8},
                {340000, 1203488, 8}, {340000, 1203488, 8}, {340000, 543424, 9}});
    TEST_ASSERT_EQUAL(5, v10::lastSlotFrame(beacon, 1));
    TEST_ASSERT_EQUAL(4, v10::lastSlotFrame(beacon, 15));
    TEST_ASSERT_EQUAL(-1, v10::lastSlotFrame(beacon, 2));
    TEST_ASSERT_EQUAL_UINT(sizeof(kFirst), v10::encode(beacon, out, sizeof(out)));
    TEST_ASSERT_EQUAL_UINT8_ARRAY(kFirst, out, sizeof(kFirst));

    TEST_ASSERT_TRUE(v10::decode(kTurns, sizeof(kTurns), beacon));
    TEST_ASSERT_EQUAL_UINT8(v10::List::TURNS, beacon.list.form);
    TEST_ASSERT_EQUAL_UINT8(3, beacon.list.least);
    TEST_ASSERT_EQUAL_UINT8(2, beacon.list.rounds);
    // Client 12 takes part in every second round. No Client has two turns within three frames.
    checkSlots(beacon, {{0, 9, 7}, {0, 2, 8}, {0, 12, 10}, {1, 0, 9}, {3, 9, 7}, {3, 2, 8}, {3, 12, 10}},
               {{996384, 3015136, 6}, {340000, 1280704, 9}, {340000, 702560, 10}, {340000, 1858848, 8},
                {340000, 702560, 10}, {340000, 702560, 10}});
    TEST_ASSERT_EQUAL_UINT(sizeof(kTurns), v10::encode(beacon, out, sizeof(out)));
    TEST_ASSERT_EQUAL_UINT8_ARRAY(kTurns, out, sizeof(kTurns));
    // A shared transmit-time limit makes the turns of its SF rarer.
    v10::Rest rest;
    rest.frames[3] = 5;
    TEST_ASSERT_TRUE(v10::decode(kTurns, sizeof(kTurns), beacon, rest));
    TEST_ASSERT_EQUAL(5, v10::lastSlotFrame(beacon, 12));
    TEST_ASSERT_EQUAL(3, v10::lastSlotFrame(beacon, 9));
}

// Writes a value over some bits of a body.
void setBits(uint8_t* bytes, unsigned at, unsigned width, unsigned value) {
    for (unsigned i = 0; i < width; ++i, ++at) {
        const uint8_t bit = uint8_t(0x80u >> (at % 8));
        bytes[at / 8] = uint8_t((bytes[at / 8] & ~bit) | ((value >> (width - 1 - i)) & 1 ? bit : 0));
    }
}

void refuses_each_bad_field_of_a_list() {
    v10::Beacon beacon;
    beacon.ceiling = 17;
    for (size_t i = 0; i < sizeof(kFirst); ++i) TEST_ASSERT_FALSE(v10::decode(kFirst, i, beacon));
    for (size_t i = 0; i < sizeof(kTurns); ++i) TEST_ASSERT_FALSE(v10::decode(kTurns, i, beacon));
    struct Change { unsigned at, width, value; const char* what; };
    const auto refused = [&](const uint8_t* source, size_t size, const Change& change) {
        uint8_t bytes[64]{};
        std::copy(source, source + size, bytes);
        setBits(bytes, change.at, change.width, change.value);
        TEST_ASSERT_FALSE_MESSAGE(v10::decode(bytes, size, beacon), change.what);
        TEST_ASSERT_EQUAL_UINT8_MESSAGE(17, beacon.ceiling, change.what);
    };
    // FIRST: header 46, entry 15, marks 8, so the list begins at bit 69, its bitmap at 81 and its members at 97.
    for (const auto& change : {Change{69, 2, 0, "form 0"}, {69, 2, 3, "form 3"},
                               {71, 5, 0, "cycle 1"}, {76, 5, 0, "no bitmap"}, {76, 5, 17, "bitmap of 17 bytes"}, {76, 5, 3, "longer bitmap"},
                               {81, 16, 0, "no member"}, {81, 16, 0x4000, "one member, wrong size"}, {99, 3, 5, "first frame is the cycle"},
                               {104, 3, 7, "first frame behind the cycle"}, {0, 7, 64, "64 entries, no list"}})
        refused(kFirst, sizeof(kFirst), change);
    // TURNS: header 46, entry 9, marks 7, so the list begins at bit 62, its bitmap at 74, its rounds at 90.
    for (const auto& change : {Change{62, 2, 0, "form 0"}, {62, 2, 3, "form 3"}, {69, 5, 0, "no bitmap"}, {69, 5, 17, "bitmap of 17 bytes"},
                               {74, 16, 0, "no member"}, {74, 16, 0x8048, "a member has an entry"}, {90, 2, 0, "one round, wrong size"},
                               {92, 7, 16, "start behind the bitmap"}, {111, 1, 1, "padding"}})
        refused(kTurns, sizeof(kTurns), change);

    TEST_ASSERT_TRUE(v10::decode(kFirst, sizeof(kFirst), beacon));
    const auto good = beacon;
    uint8_t out[kRadioPacketLimit];
    const auto bad = [&](const char* what) {
        TEST_ASSERT_FALSE_MESSAGE(v10::valid(beacon), what);
        TEST_ASSERT_EQUAL_UINT_MESSAGE(0, v10::encode(beacon, out, sizeof(out)), what);
        beacon = good;
    };
    beacon.list.sf[1] = 11, bad("SF11");
    beacon.list.set(beacon.list.slow, 1), bad("slow member without turns");
    beacon.list.cycle = 32, beacon.list.first[6] = 7, bad("first slot behind the span");
    beacon.list.set(beacon.list.in, 16), beacon.list.sf[16] = 7, bad("member behind the bitmap");
    beacon.entries[0].position = 6, beacon.list.first[6] = 1, bad("two slots of a Client in a frame");
    beacon.entries[0].position = 6, beacon.list.first[6] = 2;  // Different frames: an entry can add a slot.
    TEST_ASSERT_TRUE(v10::valid(beacon));
}

// A span with a list has up to 216 table slots, without one 128. More never leaves the encoder or passes the decoder.
void a_list_has_at_most_216_slots_and_62_entries_beside_it() {
    v10::Beacon beacon;
    beacon.frames = 32;
    beacon.ceiling = 1;
    auto& list = beacon.list;
    list.form = v10::List::FIRST;
    list.bytes = 16;
    list.cycle = 2;
    for (uint8_t p = 0; p < 13; ++p) list.set(list.in, p), list.sf[p] = 7, list.first[p] = p % 2;
    TEST_ASSERT_EQUAL_UINT(208, v10::slotCount(beacon));
    uint8_t out[kRadioPacketLimit];
    v10::Beacon decoded;
    auto size = v10::encode(beacon, out, sizeof(out));
    TEST_ASSERT_NOT_EQUAL(0, size);
    TEST_ASSERT_TRUE(v10::decode(out, size, decoded));
    const auto entries = [&](unsigned n) {
        beacon.n = uint8_t(n);
        for (unsigned i = 0; i < 32; ++i) beacon.count[i] = 0;
        for (unsigned i = 0; i < n; ++i) {
            beacon.entries[i] = {uint8_t(20 + i), 7, 1};
            ++beacon.count[i / 8];
        }
    };
    entries(8);
    TEST_ASSERT_EQUAL_UINT(216, v10::slotCount(beacon));
    TEST_ASSERT_TRUE(v10::valid(beacon));
    entries(9);
    TEST_ASSERT_FALSE(v10::valid(beacon));
    TEST_ASSERT_EQUAL_UINT(0, v10::encode(beacon, out, sizeof(out)));
    list.in[0] = list.in[1] = 0;
    list.set(list.in, 0);
    entries(62);
    TEST_ASSERT_TRUE(v10::valid(beacon));
    entries(63);
    TEST_ASSERT_FALSE(v10::valid(beacon));
    list = {};
    entries(64);
    TEST_ASSERT_TRUE(v10::valid(beacon));
}

// Each field is right, but the slots of one frame leave no room for the reserved ones.
void a_table_without_room_for_the_reserved_slots_is_never_encoded() {
    for (const unsigned frame : {0, 1}) {
        v10::Beacon beacon;
        beacon.ceiling = 32;
        beacon.frames = 2;
        uint8_t out[kRadioPacketLimit];
        unsigned most = 0;
        for (uint8_t p = 0; p < 20; ++p) {
            beacon.entries[beacon.n++] = {p, 10, 32};
            ++beacon.count[frame];
            TEST_ASSERT_TRUE(v10::valid(beacon));
            const bool room = v10::validCalendar(beacon);
            TEST_ASSERT_EQUAL(room, v10::encode(beacon, out, sizeof(out)) != 0);
            if (room) most = beacon.n;
        }
        TEST_ASSERT_GREATER_THAN_UINT(0, most);
        TEST_ASSERT_LESS_THAN_UINT(20, most);
    }
}

void random_lists_round_trip_and_match_the_size_of_the_builder() {
    std::mt19937 random(9311);
    unsigned kept[3]{};
    for (unsigned trial = 0; trial < 6000; ++trial) {
        v10::Beacon data;
        data.frames = uint8_t(2 + random() % 31);
        data.ceiling = uint8_t(1 + random() % 64);
        auto& list = data.list;
        list.form = uint8_t(1 + random() % 2);
        list.bytes = uint8_t(1 + random() % 16);
        const bool turns = list.form == v10::List::TURNS;
        if (turns) {
            list.least = uint8_t(1 + random() % 32);
            list.rounds = uint8_t(1u << random() % 4);
            list.start = uint8_t(random() % (8 * list.bytes));
            list.round = uint8_t(random() % 8);
        } else list.cycle = uint8_t(2 + random() % 31);
        const unsigned share = 1 + random() % 8;
        for (uint8_t p = 0; p < 8 * list.bytes; ++p) {
            if (random() % 8 >= share) continue;
            list.set(list.in, p);
            list.sf[p] = uint8_t(7 + random() % 4);
            if (!turns) list.first[p] = uint8_t(random() % std::min(list.cycle, data.frames));
            else if (list.rounds > 1 && random() % 2) list.set(list.slow, p);
        }
        for (unsigned f = 0; f < data.frames && f < 4; ++f)
            for (unsigned wanted = random() % 3; wanted; --wanted) {
                const auto p = uint8_t(random() % 128);
                bool used = turns && list.member(p);
                for (unsigned i = 0; i < data.n; ++i) used = used || data.entries[i].position == p;
                if (used) continue;
                data.entries[data.n] = {p, uint8_t(7 + random() % 4), data.ceiling};
                data.every[data.n++] = random() % 2 || f + 1 == data.frames ? 0 : uint8_t(1 + random() % (data.frames - f - 1));
                ++data.count[f];
            }
        data.ackBack = 32;
        data.m = uint8_t(random() % 217);
        for (unsigned i = 0; i < data.m; ++i) if (random() % 2) data.bitmap.set(i);
        uint8_t bytes[kRadioPacketLimit]{}, after[kRadioPacketLimit]{};
        const auto size = v10::encode(data, bytes, sizeof(bytes));
        if (!size) continue;  // Too long for a packet or for a frame.
        ++kept[list.form];
        namespace ss = adaptive_lora::span_schedule;
        TEST_ASSERT_EQUAL_UINT(size + bf::kBeaconOverhead,
            ss::beaconBytes(ss::tableBits(data.n, v10::repeats(data)) + list.bits(), data.frames, {data.m, 0, 0, v10::RescueRule::kBits}));
        v10::Beacon decoded;
        TEST_ASSERT_TRUE(v10::decode(bytes, size, decoded));
        TEST_ASSERT_EQUAL_UINT(size, v10::encode(decoded, after, sizeof(after)));
        TEST_ASSERT_EQUAL_UINT8_ARRAY(bytes, after, size);
        // Field by field, because the padding of the structure has any value.
        const auto& got = decoded.list;
        const uint8_t want[]{list.form, list.bytes, list.cycle, list.rounds, list.least, list.start, list.round};
        const uint8_t have[]{got.form, got.bytes, got.cycle, got.rounds, got.least, got.start, got.round};
        TEST_ASSERT_EQUAL_UINT8_ARRAY(want, have, sizeof(want));
        TEST_ASSERT_EQUAL_MEMORY(list.in, got.in, sizeof(list.in));
        TEST_ASSERT_EQUAL_MEMORY(list.slow, got.slow, sizeof(list.slow));
        TEST_ASSERT_EQUAL_MEMORY(list.sf, got.sf, sizeof(list.sf));
        TEST_ASSERT_EQUAL_MEMORY(list.first, got.first, sizeof(list.first));
        TEST_ASSERT_EQUAL_UINT(v10::slotCount(data), v10::slotCount(decoded));
        TEST_ASSERT_FALSE(v10::decode(bytes, size - 1, decoded));
    }
    TEST_ASSERT_GREATER_THAN_UINT(300, kept[1]);
    TEST_ASSERT_GREATER_THAN_UINT(300, kept[2]);
}

void the_rescue_rule_travels_and_follows_the_silent_clients() {
    v10::Beacon beacon;
    beacon.ceiling = 32;
    for (unsigned value = 0; value < 8; ++value) {
        beacon.rescue.often = value & 4;
        beacon.rescue.shift = uint8_t(value & 3);
        uint8_t bytes[kRadioPacketLimit]{};
        const auto size = v10::encode(beacon, bytes, sizeof(bytes));
        TEST_ASSERT_GREATER_THAN_UINT(0, size);
        v10::Beacon got;
        TEST_ASSERT_TRUE(v10::decode(bytes, size, got));
        TEST_ASSERT_EQUAL(beacon.rescue.often, got.rescue.often);
        TEST_ASSERT_EQUAL_UINT8(2u << (value & 3), got.rescue.choices());
    }
    using Rule = v10::RescueRule;
    TEST_ASSERT_FALSE(Rule::next({true, 3}, 0, 0).often);
    TEST_ASSERT_FALSE(Rule::next({}, 100, 9).often);
    TEST_ASSERT_TRUE(Rule::next({}, 100, 10).often);
    TEST_ASSERT_TRUE(Rule::next({true, 0}, 100, 5).often);
    TEST_ASSERT_FALSE(Rule::next({true, 0}, 100, 4).often);
    const unsigned choices[][2] = {{0, 2}, {4, 2}, {5, 4}, {8, 4}, {9, 8}, {16, 8}, {17, 16}, {128, 16}};
    for (const auto& row : choices) TEST_ASSERT_EQUAL_UINT8(row[1], Rule::next({}, 128, row[0]).choices());
    TEST_ASSERT_TRUE(v10::rescueFrame(3, {}) && !v10::rescueFrame(4, {}) && v10::rescueFrame(4, {true, 0}));
    // The packet stays in the room: launch error over the base, 7 ppm since then, and at most 4 h.
    TEST_ASSERT_EQUAL_UINT64(v10::kRescueUntilUs, v10::rescueUntilUs(0));
    TEST_ASSERT_EQUAL_UINT64(v10::kRescueLongUs, v10::rescueUntilUs(100 * v10::kDriftBaseUs));
    for (uint64_t base = v10::kDriftLeastUs; base < 3 * v10::kDriftBaseUs; base += 7500000) {
        const auto until = double(v10::rescueUntilUs(base));
        TEST_ASSERT_TRUE(until * (60000.0 / double(base) + 7e-6) <= 240000.0 + 1);
    }
}

void slot_numbers_of_data() {
    TEST_ASSERT_TRUE(v10::validDataSlot(215, 10));
    TEST_ASSERT_FALSE(v10::validDataSlot(215, 11));
    TEST_ASSERT_TRUE(v10::validDataSlot(216, 9));
    TEST_ASSERT_FALSE(v10::validDataSlot(216, 10));
    TEST_ASSERT_TRUE(v10::validDataSlot(247, 9));
    TEST_ASSERT_FALSE(v10::validDataSlot(248, 9));
    TEST_ASSERT_TRUE(v10::validDataSlot(246, 10));
    TEST_ASSERT_FALSE(v10::validDataSlot(247, 10));
}

void rejects_bad_fields_and_preserves_output() {
    v10::Beacon beacon;
    beacon.ceiling = 17;
    for (size_t i = 0; i < sizeof(kExample); ++i)
        TEST_ASSERT_FALSE(v10::decode(kExample, i, beacon));
    TEST_ASSERT_EQUAL_UINT8(17, beacon.ceiling);
    uint8_t bytes[sizeof(kExample)];
    // Entries, frames, ACK distance, ACK slots, open receptions, repeat flag, repeat distance, frame list, padding, echo.
    for (const auto& invalid : {std::pair<size_t, uint8_t>{0, 0x87}, {0, 0x06}, {1, 0x07}, {2, 0xc0}, {3, 0x20}, {4, 0xc5},
                               {4, 0x44}, {5, 0x94}, {7, 0xbf}, {10, 0x60}, {14, 0x02}, {19, 0x20}, {20, 0x03}}) {
        std::copy(kExample, kExample + sizeof(kExample), bytes);
        bytes[invalid.first] = invalid.second;
        TEST_ASSERT_FALSE_MESSAGE(v10::decode(bytes, sizeof(bytes), beacon), "malformed byte");
    }
    TEST_ASSERT_TRUE(v10::decode(kExample, sizeof(kExample), beacon));
    beacon.entries[1].position = 0;
    TEST_ASSERT_FALSE(v10::valid(beacon));
    beacon.entries[1].position = 127;
    beacon.entries[1].sf = 11;
    TEST_ASSERT_FALSE(v10::valid(beacon));
    beacon.entries[1].sf = 10;
    beacon.open[1].frame = 0;
    TEST_ASSERT_FALSE(v10::valid(beacon));
    beacon.open[1].frame = 31;
    TEST_ASSERT_TRUE(v10::valid(beacon));
    beacon.bitmap.set(127);
    TEST_ASSERT_FALSE(v10::valid(beacon));
    beacon.bitmap = {};
    beacon.e = 0;
    beacon.every[0] = 17;
    TEST_ASSERT_TRUE(v10::valid(beacon));
    beacon.every[0] = 18;  // The repeat is behind the span.
    TEST_ASSERT_FALSE(v10::valid(beacon));
    beacon.every[0] = 1;
    beacon.entries[2].position = 0;  // The repeat meets another slot of the same Client.
    TEST_ASSERT_FALSE(v10::valid(beacon));
    const uint8_t empty[] = {0, 0x10, 0, 0, 0, 0};
    TEST_ASSERT_TRUE(v10::decode(empty, sizeof(empty), beacon));
    TEST_ASSERT_TRUE(v10::validSpan(UINT32_MAX - 1, 2));
    TEST_ASSERT_FALSE(v10::validSpan(UINT32_MAX, 2));
}

// The longest frame of a role and the 2 s of a transmission that does not end must fit into each limit (R33).
void network_whose_frames_break_a_limit_is_refused() {
    namespace rg = adaptive_lora::regulatory;
    namespace phy = adaptive_lora::phy;
    using adaptive_lora::kTxTimeoutUs;
    constexpr uint8_t ceiling = 32;
    const uint64_t beacon = v10::beaconAir(1, 0, v10::kMinFrames, 1, 0, 1) + kTxTimeoutUs;
    const uint64_t data = bf::dataAir(ceiling, phy::maxDataSf) + kTxTimeoutUs;
    const auto check = [&](const rg::AccessRules& gateway, const rg::AccessRules& client) {
        return v10::admissionError(gateway, client, ceiling, phy::maxDataSf);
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
        TEST_ASSERT_EQUAL_STRING("schedule_invalid_network", v10::admissionError({}, {}, bad, phy::maxDataSf));
    // Of the present profiles only the hopping one is refused here, and the check of the record refuses it first.
    // So no valid record reaches this refusal in setup().
    for (const auto& profile : rg::kProfiles)
        for (unsigned bytes = 1; bytes <= 64; ++bytes)
            TEST_ASSERT_EQUAL(profile.minChannels > 1, v10::admissionError(rg::accessRules(profile, true),
                rg::accessRules(profile, false), uint8_t(bytes), phy::maxDataSf) != nullptr);
}

void random_valid_tables_round_trip() {
    std::mt19937 random(9041);
    for (unsigned trial = 0; trial < 1000; ++trial) {
        v10::Beacon data;
        data.frames = uint8_t(2 + random() % 31);
        data.ceiling = uint8_t(1 + random() % 64);
        data.ackBack = 32;
        data.m = uint8_t(random() % 217);
        for (unsigned i = 0; i < data.m; ++i) if (random() % 2) data.bitmap.set(i);
        data.o = uint8_t(random() % 32);
        for (unsigned i = 0; i < data.o; ++i)
            data.open[i] = {uint8_t(i), uint8_t(i / 2)};
        for (unsigned f = 0; f < data.frames; ++f) {
            const unsigned wanted = random() % 10;
            const auto first = uint8_t(random() % 128);
            for (unsigned i = 0; i < wanted && data.n < v10::kMaxEntries; ++i) {
                data.entries[data.n++] = {uint8_t((first + i) % 128), uint8_t(7 + random() % 4), data.ceiling};
                data.every[data.n - 1] = random() % 3 || f + 1 == data.frames ? 0 : uint8_t(1 + random() % (data.frames - f - 1));
                ++data.count[f];
                if (v10::validCalendar(data)) continue;
                data.every[--data.n] = 0;
                --data.count[f];
                break;
            }
        }
        if (data.o) {
            data.e = 1;
            data.echoes[0].slot = uint8_t(v10::kOpenBase + random() % data.o);
            for (auto& byte : data.echoes[0].tag) byte = uint8_t(random());
            if (!v10::validCalendar(data)) data.e = 0;
        }
        uint8_t bytes[kRadioPacketLimit]{}, after[kRadioPacketLimit]{};
        const auto size = v10::encode(data, bytes, sizeof(bytes));
        TEST_ASSERT_NOT_EQUAL(0, size);
        v10::Beacon decoded;
        TEST_ASSERT_TRUE(v10::decode(bytes, size, decoded));
        TEST_ASSERT_EQUAL_UINT(size, v10::encode(decoded, after, sizeof(after)));
        TEST_ASSERT_EQUAL_UINT8_ARRAY(bytes, after, size);
        TEST_ASSERT_EQUAL_MEMORY(&data.bitmap, &decoded.bitmap, sizeof(data.bitmap));
        TEST_ASSERT_EQUAL_UINT(v10::slotCount(data), v10::slotCount(decoded));
        TEST_ASSERT_FALSE(v10::decode(bytes, size - 1, decoded));
    }
}

// Random states with mixed report periods at a limit of 1 %, and much feedback in the Beacon (ERR-265).
void every_built_table_fits_the_beacon() {
    using namespace adaptive_lora;
    using namespace adaptive_lora::beacon_frame;
    namespace ss = span_schedule;
    namespace ds = demand_schedule;
    static ds::Client clients[kPopulationLimit];
    static uint32_t sent[kPopulationLimit];
    static ss::Table table;
    std::mt19937 random(3);
    const auto below = [&](unsigned n) { return unsigned(random() % n); };
    const uint8_t periods[] = {2, 3, 4, 6, 8, 12, 16, 24};
    const auto spacing = [](uint32_t air, uint32_t longest) {
        return uint32_t(ds::Pacer::spacingFrames(air, 3600360000u, 36000000, longest + kTxTimeoutUs, v10::kFrameUs));
    };
    const auto rest = [&](uint8_t sf) { return spacing(bf::dataAir(32, sf), bf::dataAir(32, phy::maxDataSf)); };
    const auto gap = [&](uint32_t air) { return spacing(air, airAtSf(kRadioPacketLimit, kControlSf)); };
    unsigned listed = 0, full = 0;
    for (unsigned round = 0; round < 3000; ++round) {
        const uint32_t frame = 1000 + below(5000);
        uint8_t mix[3], sfs[kPopulationLimit];
        for (auto& period : mix) period = periods[below(8)];
        const auto raised = 10 * below(4), off = below(20);
        for (unsigned p = 0; p < kPopulationLimit; ++p) {
            auto& c = clients[p];
            c = ds::Client{};
            const auto period = mix[below(3)];
            c.rate = 1.0f / period;
            c.flags = ds::Client::kKnownDue | ds::Client::kSample | ds::Client::kAnswer | ds::Client::kPeriod;
            c.lastPoll = c.lastAnswer = c.lastSample = c.lastDue = sent[p] = frame - 1 - below(24);
            c.nextDue = frame + 1 + below(period);
            c.lastTurn = uint16_t(4999 - below(3));
            if (below(100) < off) {
                c.unanswered = c.duePolls = 4;
                c.missed = 4;
            }
            sfs[p] = uint8_t(below(100) < raised ? 8 + below(3) : 7);
        }
        v10::Beacon body;
        body.ceiling = 32;
        body.ackBack = 32;
        body.m = uint8_t(below(v10::kMaxSlots + 1));
        body.o = uint8_t(below(v10::kMaxOpen + 1));
        for (unsigned i = 0; i < body.o; ++i) body.open[i] = {uint8_t(i), uint8_t(i)};
        for (uint8_t sf = kBaseSf; sf <= phy::maxDataSf; ++sf) body.rest.frames[sf - kBaseSf] = rest(sf);
        ss::Builder builder(clients, sent, kPopulationLimit, 32, true, [&](uint8_t p) { return sfs[p]; }, rest,
                            [](uint8_t) { return false; }, gap);
        builder.build(table, frame, 5000, {body.m, body.o, 0, v10::RescueRule::kBits});
        ss::toBeacon(table, 32, body);
        uint8_t bytes[kRadioPacketLimit - kBeaconOverhead]{};
        TEST_ASSERT_NOT_EQUAL_MESSAGE(0, v10::encode(body, bytes, sizeof(bytes)), "The Beacon cannot carry the table");
        listed += body.list.form != v10::List::NONE;
        full += body.list.form == v10::List::NONE && table.slots == v10::kPlainSlots;
    }
    TEST_ASSERT_GREATER_THAN_UINT(0, listed);
    TEST_ASSERT_GREATER_THAN_UINT(0, full);
}
}  // namespace

int main() {
    UNITY_BEGIN();
    RUN_TEST(decodes_and_encodes_python_vector);
    RUN_TEST(both_list_forms_match_their_vectors);
    RUN_TEST(refuses_each_bad_field_of_a_list);
    RUN_TEST(a_list_has_at_most_216_slots_and_62_entries_beside_it);
    RUN_TEST(a_table_without_room_for_the_reserved_slots_is_never_encoded);
    RUN_TEST(random_lists_round_trip_and_match_the_size_of_the_builder);
    RUN_TEST(the_rescue_rule_travels_and_follows_the_silent_clients);
    RUN_TEST(slot_numbers_of_data);
    RUN_TEST(rejects_bad_fields_and_preserves_output);
    RUN_TEST(network_whose_frames_break_a_limit_is_refused);
    RUN_TEST(random_valid_tables_round_trip);
    RUN_TEST(every_built_table_fits_the_beacon);
    return UNITY_END();
}
