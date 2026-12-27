// SPDX-License-Identifier: GPL-3.0-only
#include "envelope_fixture.h"

using namespace adaptive_lora;
using namespace adaptive_lora::fuzz;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* bytes, size_t length) {
    static EnvelopeFixture fixture;
    BeaconIdentity beacon;
    beacon_frame::Beacon body;
    DataIdentity data;
    uint8_t epoch[secure::epochBytes], payload[64];
    const bool signedBeacon = fixture.client.inspectBeacon(bytes, length, beacon, body) &&
        fixture.client.verifyBeacon(bytes, length, epoch);
    const bool protectedData = fixture.gateway.inspectData(bytes, length, data) &&
        fixture.gateway.openData(bytes, length, data, payload);
    if (signedBeacon || protectedData) {
        uint8_t changed[secure::maxPacket];
        FUZZ_CHECK(length <= sizeof(changed));
        std::memcpy(changed, bytes, length);
        changed[length - 1] ^= 1;
        if (signedBeacon) {
            uint8_t canonical[secure::maxPacket];
            const auto size = beacon_frame::encode(body, canonical, sizeof(canonical));
            FUZZ_CHECK(size == bytes[26] && !std::memcmp(canonical, bytes + kHeaderSize, size));
            FUZZ_CHECK(!fixture.client.verifyBeacon(changed, length, epoch));
        } else FUZZ_CHECK(!fixture.gateway.openData(changed, length, data, payload));
    }
    return 0;
}
