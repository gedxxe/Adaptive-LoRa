// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#pragma once
#include "common/config/device_config.h"

namespace adaptive_lora::test {
// A role record needs a regional profile before it may transmit. Tests of
// other rules use this installation: US_FCC_15_249 behind the largest feeder
// loss and the lowest antenna gain the record accepts, so EIRP is the
// requested power minus 39 dB and every board power and channel passes.
// It is a test fixture, not a site recommendation.
inline regulatory::Installation attenuatedSite() {
    regulatory::Installation site;
    site.profile = regulatory::ProfileId::US_FCC_15_249;
    site.revision = regulatory::find(site.profile)->revision;
    site.antennaGainDdbi = regulatory::kMinAntennaGainDdbi;
    site.feederLossDdb = regulatory::kMaxFeederLossDdb;
    return site;
}
inline DeviceConfig withTestSite(DeviceConfig config) {
    config.site = attenuatedSite();
    return config;
}
}  // namespace adaptive_lora::test
