// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cstdint>

namespace adaptive_lora {
// Results and the delivery record of the application payload API. They live
// in the protocol layer, so diagnostics can report them without depending on
// the application layer that owns PayloadPort.
enum class SubmitResult { QUEUED, BUSY, TOO_LARGE, INVALID_BYTES, INACTIVE };
enum class PayloadResult { NONE, ACCEPTED, MISSING, UNKNOWN, NOT_ADMITTED };

struct PayloadDelivery {
    uint16_t source;
    uint32_t clientBoot;
    uint32_t gatewayBoot;
    uint32_t frame;
    uint16_t sequence;
    const uint8_t* bytes;
    uint8_t size;
};
}  // namespace adaptive_lora
