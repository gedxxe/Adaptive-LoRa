// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#pragma once
#include <cstdint>
#include "radio_config.h"
#include "regional_profiles.h"

namespace adaptive_lora {
// The single rule set that decides whether a role record may transmit under
// its regional profile on this board (docs/en/RF_PROFILES.md). nullptr means
// every check passed. The reason names the first failed check.
const char* checkRfCompliance(const regulatory::Installation& site, const phy::RfSettings& rf, bool gateway);
// The same checks against a given profile, after the profile lookup and the
// revision check.
const char* checkRfProfile(const regulatory::Profile& profile, const regulatory::Installation& site,
                           const phy::RfSettings& rf, bool gateway);
// EIRP in 0.1 dBm: requested power plus the board's power allowance plus
// antenna gain minus feeder loss.
int16_t eirpDdbm(const regulatory::Installation& site, const phy::RfSettings& rf);
// Longest packet this firmware can send: the larger of the 237 B Beacon
// at the control SF and the 113 B DATA packet at the highest DATA SF. It is
// the Beacon, 1.168 s at SF9.
uint32_t longestPacketUs();
}  // namespace adaptive_lora
