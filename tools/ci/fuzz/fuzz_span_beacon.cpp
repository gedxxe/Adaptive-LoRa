// SPDX-License-Identifier: GPL-3.0-only
#include <cstring>
#include "common/protocol/beacon_frame.h"
#include "fuzz_check.h"

using namespace adaptive_lora;
namespace v9 = beacon_frame::v9;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* bytes, size_t length) {
    v9::Beacon beacon;
    if (!v9::decode(bytes, length, beacon)) return 0;
    uint8_t encoded[kRadioPacketLimit];
    const auto size = v9::encode(beacon, encoded, sizeof(encoded));
    FUZZ_CHECK(size && size == length && std::memcmp(bytes, encoded, size) == 0);
    unsigned total = 0;
    for (uint8_t f = 0; f < beacon.frames; ++f) {
        const auto frame = v9::frameSlots(beacon, f);
        FUZZ_CHECK(frame.first == total && frame.count <= v9::kMaxFrameSlots);
        FUZZ_CHECK(frame.open >= v9::kReservedOpen && frame.open <= v9::kMaxFrameSlots);
        FUZZ_CHECK(frame.firstUs <= frame.firstOpenUs);
        total += frame.count;
    }
    FUZZ_CHECK(total == v9::slotCount(beacon) && total <= v9::kMaxSlots);
    return 0;
}
