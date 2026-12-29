// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#pragma once
#include "payload_queue.h"

namespace adaptive_lora {
// Gateway-side idempotency for payloads that carry the PayloadQueue record
// header. The key is the authenticated Client ID (the link only delivers
// DATA that opened under that Client's key) plus the record stream and
// sequence. Each registry position has kWindows windows of kRecordWindow
// numbers, the last used one first. The Client sends its newest record first.
// After an outage that number is far ahead of the records that waited, and
// after a reset it has another stream. Such records keep their own window, so
// the filter knows them until kWindows other runs of numbers have come.
//
// The table lives in RAM. After a Gateway reset a retransmitted record is
// new to it; a durable application store must then use the record ID that
// RecordSink passes on (docs/en/SCHEDULED_LINK.md#delivery-semantics).
class RecordFilter {
public:
    enum class Verdict : uint8_t { NEW, DUPLICATE, STALE };
    Verdict check(uint16_t position, uint32_t stream, uint16_t sequence) const;
    // Records an identity that the application finished handling.
    void accept(uint16_t position, uint32_t stream, uint16_t sequence);
    void clear();

private:
    struct Window {
        uint32_t stream = 0;   // 0 never names a stream.
        uint16_t highest = 0;
        uint64_t seen = 0;     // Bit i: highest - i was handled.
    };
    static constexpr uint8_t kWindows = 4;
    Window windows_[multiclient::kPopulationLimit][kWindows]{};
};
static_assert(kRecordWindow == 64, "RecordFilter keeps one 64-bit window per stream");

struct RecordSinkCounters {
    uint32_t delivered = 0;   // Handed to the application, which accepted or persisted it.
    uint32_t persisted = 0;
    uint32_t duplicates = 0;  // ACKed again without a second delivery.
    uint32_t refused = 0;     // The application refused it.
    uint32_t discarded = 0;   // The application retired it without taking it.
    uint32_t malformed = 0;   // Shorter than the header, stream 0 or outside the registry.
    uint32_t stale = 0;       // Invalid Client position or stream.
};

// A PayloadPort sink that removes the record header, drops duplicates and
// hands each new record to the application sink once. Use it on the Gateway
// of a network whose Clients enable QueueSettings::recordHeader.
class RecordSink {
public:
    RecordSink(uint16_t gatewayId, PayloadPort::Sink application, void* context)
        : gatewayId_(gatewayId), application_(application), context_(context) {}
    static SinkResult deliver(void* self, const PayloadDelivery& packet);
    const RecordSinkCounters& counters() const { return counters_; }
    RecordFilter& filter() { return filter_; }

private:
    SinkResult handle(const PayloadDelivery& packet);
    uint16_t gatewayId_;
    PayloadPort::Sink application_;
    void* context_;
    RecordFilter filter_;
    RecordSinkCounters counters_;
};
}  // namespace adaptive_lora
