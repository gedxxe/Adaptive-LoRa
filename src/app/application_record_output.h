// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#pragma once
#include "payload_queue.h"

namespace adaptive_lora {
// A RecordSink destination for a site application's separate byte stream.
// Do not send this stream to SerialLogger or the diagnostics console.
class ApplicationRecordOutput {
public:
    // Copy the whole frame into a bounded output buffer before returning true.
    // Return false without consuming bytes on backpressure. Drain elsewhere.
    using Enqueue = bool (*)(void*, const char*, size_t);
    ApplicationRecordOutput(Enqueue enqueue, void* context) : enqueue_(enqueue), context_(context) {}
    static SinkResult deliver(void* self, const PayloadDelivery& packet);

private:
    Enqueue enqueue_;
    void* context_;
};
}  // namespace adaptive_lora
