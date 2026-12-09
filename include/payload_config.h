// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "common/protocol/multiclient_protocol.h"

namespace adaptive_lora::multiclient {
// Bytes reserved for each registry position and the size of the synthetic
// test sample. The wire format carries up to kMaxData.
constexpr uint8_t kBenchPayloadBytes = 32;
static_assert(kBenchPayloadBytes <= kMaxData, "The payload ceiling must fit a DATA frame");
}
