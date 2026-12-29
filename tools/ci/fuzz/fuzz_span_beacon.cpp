// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#include <cstring>
#include "common/protocol/beacon_frame.h"
#include "fuzz_check.h"

using namespace adaptive_lora;
namespace v10 = beacon_frame::v10;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* bytes, size_t length) {
    v10::Beacon beacon;
    if (!v10::decode(bytes, length, beacon)) return 0;
    uint8_t encoded[kRadioPacketLimit];
    const auto size = v10::encode(beacon, encoded, sizeof(encoded));
    FUZZ_CHECK(size && size == length && std::memcmp(bytes, encoded, size) == 0);
    unsigned total = 0;
    for (uint8_t f = 0; f < beacon.frames; ++f) {
        const auto frame = v10::frameSlots(beacon, f);
        FUZZ_CHECK(frame.first == total && frame.count <= v10::kMaxFrameSlots);
        FUZZ_CHECK(frame.open >= v10::kReservedOpen && frame.open <= v10::kMaxFrameSlots);
        FUZZ_CHECK(frame.firstUs <= frame.firstOpenUs);
        total += frame.count;
    }
    FUZZ_CHECK(total == v10::slotCount(beacon) && total <= v10::kMaxSlots);
    return 0;
}
