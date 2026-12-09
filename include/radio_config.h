// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cstdint>

namespace adaptive_lora::phy {
// Modulation shared by every node of a network. Airtime, the slot calendar
// and the wire agreement depend on these values, so they are compile-time
// invariants (docs/en/CONFIGURATION.md).
constexpr float bandwidthKhz = 125.0f;
constexpr uint8_t controlSf = 9;  // Shared Beacon, Request, Grant and bitmap.
constexpr uint8_t dataSf = 7;
constexpr uint8_t maxDataSf = 10;
constexpr uint8_t codingRateDenominator = 5;
constexpr uint16_t preambleSymbols = 8;
constexpr uint8_t privateSyncWord = 0x12;  // RadioLib expands the one-byte LoRa word.

// RF settings that a site provisions in the role record. The board profile
// bounds them. These defaults apply to a record written before schema 2.
constexpr uint32_t defaultFrequencyKhz = 915000;  // Provisional; local RF review still required.
constexpr int8_t defaultTxPowerDbm = 22;
struct RfSettings {
    uint32_t frequencyKhz = defaultFrequencyKhz;
    int8_t txPowerDbm = defaultTxPowerDbm;
};
}  // namespace adaptive_lora::phy
