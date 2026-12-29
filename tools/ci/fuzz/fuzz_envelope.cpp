// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#include "envelope_fixture.h"

using namespace adaptive_lora;
using namespace adaptive_lora::fuzz;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* bytes, size_t length) {
    static EnvelopeFixture fixture;
    BeaconIdentity beacon;
    beacon_frame::v10::Beacon body;
    DataIdentity data;
    uint8_t epoch[secure::epochBytes], payload[64];
    const bool signedBeacon = fixture.client.inspectSpan(bytes, length, beacon, body) &&
        fixture.client.verifySpan(bytes, length, epoch);
    const bool protectedData = fixture.gateway.inspectSpanData(bytes, length, data) &&
        fixture.gateway.openSpanData(bytes, length, data, payload);
    if (signedBeacon || protectedData) {
        uint8_t changed[secure::maxPacket];
        FUZZ_CHECK(length <= sizeof(changed));
        std::memcpy(changed, bytes, length);
        changed[length - 1] ^= 1;
        if (signedBeacon) {
            uint8_t canonical[secure::maxPacket];
            const auto size = beacon_frame::v10::encode(body, canonical, sizeof(canonical));
            FUZZ_CHECK(size == bytes[26] && !std::memcmp(canonical, bytes + kHeaderSize, size));
            FUZZ_CHECK(!fixture.client.verifySpan(changed, length, epoch));
        } else FUZZ_CHECK(!fixture.gateway.openSpanData(changed, length, data, payload));
    }
    return 0;
}
