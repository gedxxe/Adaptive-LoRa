// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#include "envelope_fixture.h"

using namespace adaptive_lora;
using namespace adaptive_lora::fuzz;
namespace v10 = beacon_frame::v10;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* bytes, size_t length) {
    static EnvelopeFixture fixture;
    DataIdentity data;
    if (!fixture.gateway.inspectSpanData(bytes, length, data)) return 0;
    uint8_t payload[64];
    FUZZ_CHECK(length == size_t(beacon_frame::kDataOverhead + data.size));
    FUZZ_CHECK(data.size <= sizeof(payload) && v10::validDataSlot(data.beacon.frame, data.slot, data.sf));
    if (fixture.gateway.openSpanData(bytes, length, data, payload)) {
        auto mismatched = data;
        mismatched.backlog = !mismatched.backlog;
        FUZZ_CHECK(!fixture.gateway.openSpanData(bytes, length, mismatched, payload));
    }
    return 0;
}
