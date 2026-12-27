// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "payload_queue.h"

namespace adaptive_lora {
// Gateway-side idempotency for payloads that carry the PayloadQueue record
// header. The key is the authenticated Client ID (the link only delivers
// DATA that opened under that Client's key) plus the record stream and
// sequence. Each registry position keeps the current and the previous
// stream, each with a window of kRecordWindow sequence numbers. The Client
// sends one queue head at a time. A gap outside the window starts a new one.
// After a gap of 65,505 to 65,536 unseen sequence numbers, a new record can
// wrap into a seen position and be mistaken for a duplicate.
//
// The table lives in RAM. After a Gateway reset a retransmitted record is
// new to it; a durable application store must then use the record ID that
// RecordSink passes on (docs/en/SCHEDULED_LINK.md#delivery-semantics).
class RecordFilter {
public:
    enum class Verdict : uint8_t { NEW, DUPLICATE, STALE };
    Verdict check(uint16_t position, uint32_t stream, uint16_t sequence) const;
    // Records an accepted record. Call only after the application accepted it.
    void accept(uint16_t position, uint32_t stream, uint16_t sequence);
    void clear();

private:
    struct Window {
        uint32_t stream = 0;   // 0 never names a stream.
        uint16_t highest = 0;
        uint32_t seen = 0;     // Bit i: highest - i was accepted.
    };
    static Verdict judge(const Window& window, uint16_t sequence);
    Window current_[multiclient::kPopulationLimit]{};
    Window previous_[multiclient::kPopulationLimit]{};
};
static_assert(kRecordWindow == 32, "RecordFilter keeps one 32-bit window per stream");

struct RecordSinkCounters {
    uint32_t delivered = 0;   // Handed to the application, which accepted or persisted it.
    uint32_t persisted = 0;
    uint32_t duplicates = 0;  // ACKed again without a second delivery.
    uint32_t refused = 0;     // The application refused it.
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
