// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
// Coverage-guided target for the provisioning console: bytes from the USB
// serial port. Oracles: only an UPDATED line changes the staged record; the
// staged record always stays inside the board and protocol bounds; the
// console always names an error state.
#include <cstddef>
#include <cstdint>
#include <cstring>
#include "app/provisioning_console.h"
#include "board_profile.h"
#include "common/protocol/multiclient_protocol.h"
#include "fuzz_check.h"
#include "../../../test/support/rf_test_site.h"

using namespace adaptive_lora;

namespace {
void encoded(const DeviceConfig& c, uint8_t* bytes, bool& ok) {
    std::memset(bytes, 0, kConfigBlobSize);
    ok = encodeConfig(c, bytes, kConfigBlobSize);
}

void checkBounds(const DeviceConfig& c) {
    FUZZ_CHECK(c.payloadCeiling >= 1 && c.payloadCeiling <= multiclient::kMaxData);
    FUZZ_CHECK(board::validFrequency(c.rf.frequencyKhz));
    FUZZ_CHECK(board::validTxPower(c.rf.txPowerDbm));
    FUZZ_CHECK(c.networkId >= 1 && c.nodeId >= 1 && c.gatewayId >= 1);
}
}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    DeviceConfig start;
    start.role = DeviceRole::CLIENT;
    start.nodeId = 2;
    start.site = test::attenuatedSite();
    ProvisioningConsole console;
    console.begin(start);
    for (size_t i = 0; i < size; ++i) {
        uint8_t before[kConfigBlobSize], after[kConfigBlobSize];
        bool okBefore = false, okAfter = false;
        encoded(console.staging(), before, okBefore);
        const ConsoleAction action = console.feed(char(data[i]));
        encoded(console.staging(), after, okAfter);
        if (action != ConsoleAction::UPDATED) {
            FUZZ_CHECK(okBefore == okAfter);
            FUZZ_CHECK(!std::memcmp(before, after, sizeof(before)));
        }
        FUZZ_CHECK(console.error() != nullptr);
        checkBounds(console.staging());
    }
    return 0;
}
