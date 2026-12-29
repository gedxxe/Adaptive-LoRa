// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#include "demand_schedule.h"

namespace adaptive_lora::demand_schedule {
static_assert(later(0, UINT32_MAX));
static_assert(!later(UINT32_MAX, 0));
static_assert(!later(uint32_t{1} << 31, 0));
}  // namespace adaptive_lora::demand_schedule
