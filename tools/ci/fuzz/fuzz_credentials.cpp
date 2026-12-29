// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#include "fuzz_check.h"
#include "secure_fixture.h"

using namespace adaptive_lora;
using namespace adaptive_lora::fuzz;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* bytes, size_t length) {
    for (const auto role : {DeviceRole::GATEWAY, DeviceRole::CLIENT}) {
        const auto config = device(role);
        Storage storage(bytes, length);
        SecureLink link;
        const char* error = link.load(storage, config, fixtureEntropy);
        FUZZ_CHECK(storage.writes == 0);
        if (error) {
            FUZZ_CHECK(link.population() == 0 && link.generationTag() == 0 && !link.profileBound());
            continue;
        }
        const auto count = link.population();
        FUZZ_CHECK(count > 0 && count <= kPopulationLimit);
        const bool bound = !std::memcmp(bytes, "AL08", 4);
        FUZZ_CHECK(link.profileBound() == bound);
        const CredentialFixture shape(config, count, bound);
        FUZZ_CHECK(length == shape.length && bytes[11] == count);
        FUZZ_CHECK(!std::memcmp(bytes, shape.bytes.data(), 12));
        if (bound) {
            const size_t offset = length - kNetworkProfileDigestBytes;
            FUZZ_CHECK(!std::memcmp(bytes + offset, shape.bytes.data() + offset, kNetworkProfileDigestBytes));
        }
        FUZZ_CHECK(registeredClient(2, config.gatewayId, count));
    }
    return 0;
}
