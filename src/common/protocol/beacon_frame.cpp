// SPDX-License-Identifier: GPL-3.0-only
#include "beacon_frame.h"

namespace adaptive_lora::beacon_frame {
static_assert(beaconBytes(0, 0, 0) == 115);
static_assert(beaconBytes(32, 32, 6) == 237);
static_assert(!fits(32, 32, 7));
static_assert(calendarUs(beaconAir(1, 1, 1), slotUs({0, phy::maxDataSf, 64})) <= kAdaptivePeriodUs);
static_assert(kLaunchUs + kRxWorkUs + kRetuneLeadUs <= kSlotGuardUs);
}  // namespace adaptive_lora::beacon_frame
