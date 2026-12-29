// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#include "application_record_output.h"
#include <cinttypes>
#include <cstdio>

namespace adaptive_lora {
SinkResult ApplicationRecordOutput::deliver(void* self, const PayloadDelivery& packet) {
    const auto& output = *static_cast<ApplicationRecordOutput*>(self);
    constexpr auto maxBody = multiclient::kMaxData - kRecordHeaderBytes;
    static_assert(maxBody == 58, "ALORA1 fixes the maximum body at 58 bytes");
    if (!output.enqueue_ || !packet.record || !packet.recordStream || !packet.source ||
        packet.source > kMaxNodeId || packet.size > maxBody ||
        (packet.size && !packet.bytes)) return SinkResult::REFUSED;

    constexpr size_t maxHeader = sizeof("ALORA1,65534,4294967295,65535,4294967295,4294967295,58,") - 1;
    char frame[maxHeader + 2 * maxBody + 1];
    const int header = std::snprintf(frame, sizeof(frame),
        "ALORA1,%u,%" PRIu32 ",%u,%" PRIu32 ",%" PRIu32 ",%u,",
        unsigned(packet.source), packet.recordStream, unsigned(packet.recordSequence),
        packet.gatewayBoot, packet.clientBoot, unsigned(packet.size));
    if (header < 0 || size_t(header) + 2 * packet.size + 1 > sizeof(frame)) return SinkResult::REFUSED;
    constexpr char hex[] = "0123456789abcdef";
    size_t end = size_t(header);
    for (uint8_t i = 0; i < packet.size; ++i) {
        frame[end++] = hex[packet.bytes[i] >> 4];
        frame[end++] = hex[packet.bytes[i] & 15];
    }
    frame[end++] = '\n';
    return output.enqueue_(output.context_, frame, end) ? SinkResult::ACCEPTED : SinkResult::REFUSED;
}
}  // namespace adaptive_lora
