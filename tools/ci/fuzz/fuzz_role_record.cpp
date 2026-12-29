// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
// Coverage-guided target for the role record decoder: the bytes read from
// the alora_v7cfg namespace at boot. Oracles: an accepted record validates,
// re-encodes to the same 36 bytes when it is a schema 3 record, and decodes
// again to the same encoding; a refused record other than one that lacks
// only its RF profile leaves the output and the stored schema untouched.
#include <cstddef>
#include <cstdint>
#include <cstring>
#include "common/config/device_config.h"
#include "fuzz_check.h"

using namespace adaptive_lora;

namespace {
bool sameEncoding(const DeviceConfig& a, const DeviceConfig& b) {
    uint8_t x[kConfigBlobSize]{}, y[kConfigBlobSize]{};
    const bool ex = encodeConfig(a, x, sizeof(x));
    const bool ey = encodeConfig(b, y, sizeof(y));
    return ex == ey && !std::memcmp(x, y, sizeof(x));
}
}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    const DeviceConfig before;
    DeviceConfig decoded;
    uint16_t schema = 0xBEEF;
    const char* error = decodeConfig(data, size, decoded, &schema);
    if (error) {
        if (!rfProfileMissing(error)) {
            FUZZ_CHECK(schema == 0xBEEF);
            FUZZ_CHECK(sameEncoding(decoded, before));
        }
        return 0;
    }
    FUZZ_CHECK(validateConfig(decoded) == nullptr);
    FUZZ_CHECK(schema == kConfigSchema);
    uint8_t again[kConfigBlobSize];
    FUZZ_CHECK(encodeConfig(decoded, again, sizeof(again)));
    if (size == kConfigBlobSize) FUZZ_CHECK(!std::memcmp(again, data, size));
    DeviceConfig second;
    FUZZ_CHECK(decodeConfig(again, sizeof(again), second) == nullptr);
    FUZZ_CHECK(sameEncoding(decoded, second));
    return 0;
}
