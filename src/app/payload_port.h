// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#pragma once
#include <cstring>
#include "common/protocol/demand_schedule.h"
#include "common/protocol/multiclient_protocol.h"
#include "common/protocol/payload_types.h"

namespace adaptive_lora {
class PayloadQueue;
// The link's Client payload source and Gateway receive callback.
// A Client can read an attached queue or hold one direct sample. With a queue the place of the direct
// sample keeps the newest one that the full queue refused (PayloadQueue::holdSample).
class PayloadPort {
public:
    // Call on the runtime's cooperative loop. An application sampling task
    // must hand off immutable bytes through its own synchronized buffer.
    // PayloadQueue belongs to the firmware loop and does not synchronize callers.
    //
    // Receiver: called synchronously once per accepted wire identity. The
    // bytes are valid only during the call; copy them before returning if
    // the application needs them later. Return false to refuse. true means
    // the application accepted the payload. It does not report durability.
    using Receiver = bool (*)(void*, const PayloadDelivery&);
    // Sink: the same call with an explicit stage. Return PERSISTED only after
    // the payload is in durable storage. The call runs inside the DATA slot
    // timing. A deferred durable store must refuse until it commits the
    // record. A volatile buffer can report ACCEPTED if that meets the contract.
    using Sink = SinkResult (*)(void*, const PayloadDelivery&);
    explicit PayloadPort(Receiver receiver = nullptr, void* context = nullptr)
        : receiver_(receiver), context_(context) {}
    PayloadPort(Sink sink, void* context) : sink_(sink), context_(context) {}

    // Copies the bytes. The caller may reuse its buffer when this returns.
    // With a queue it is always BUSY, so only holdSample() uses this place then.
    SubmitResult submit(const uint8_t* bytes, size_t length) {
        if (length > sizeof(bytes_)) return SubmitResult::TOO_LARGE;
        if (!bytes || !length) return SubmitResult::INVALID_BYTES;  // The port has no empty DATA.
        // At a six-byte ceiling, the direct header-only record returns BUSY on a new submit until it settles.
        if (queue_ || pending_) return SubmitResult::BUSY;
        if (!take(bytes, static_cast<uint8_t>(length))) return SubmitResult::TOKEN_EXHAUSTED;
        result_ = PayloadResult::NONE;
        return SubmitResult::QUEUED;
    }

    bool pending() const;
    PayloadResult result() const { return result_; }
    // Monotonic microseconds when a periodic source expects its next sample.
    // Zero signals that the application cannot predict the next sample.
    void setNextSampleAt(uint64_t atUs) { nextSampleAt_ = atUs; }

private:
    struct Candidate {
        const uint8_t* bytes = nullptr;
        uint32_t token = 0;
        uint8_t size = 0;
        bool backlog = false;
        explicit operator bool() const { return bytes; }
    };
    static constexpr uint32_t kOwnToken = 0x80000000u;  // The queue counts its tokens from 1.
    static constexpr uint32_t kMaxTokenNumber = kOwnToken - 1;
    uint32_t ownToken() const { return kOwnToken | revision_; }
    bool take(const uint8_t* bytes, uint8_t size) {
        if (revision_ >= kMaxTokenNumber) return false;
        size_ = size;
        std::memcpy(bytes_, bytes, size);
        pending_ = true;
        committed_ = false;
#if ALORA_HAS_STATIC_TDMA
        heldAttempts_ = 0;
#endif
        ++revision_;
        return true;
    }
    bool ready() const { return pending_ && !committed_; }  // The own sample can go: it does not wait for its ACK.
    // In a rescue slot a held sample goes first and uses no turn: such a DATA rarely gets its ACK, so a record would
    // stay stored and go out again.
    Candidate candidate(bool rescue = false, uint8_t ceiling = multiclient::kMaxData) const;
    void startAttempt(uint32_t token, bool rescue = false, uint8_t ceiling = multiclient::kMaxData);
    void endAttempt(uint32_t token, PayloadResult result, uint8_t refusedCeiling = 0);
    uint8_t spanHint(uint64_t frameUs) const;
    friend class MulticlientLink;
    friend class PayloadQueue;
    friend struct PayloadPortTestAccess;  // Host tests only; never defined in firmware.
    SinkResult deliver(const PayloadDelivery& packet) {
        if (sink_) return sink_(context_, packet);
        return receiver_ && receiver_(context_, packet) ? SinkResult::ACCEPTED : SinkResult::REFUSED;
    }

    Receiver receiver_ = nullptr;
    Sink sink_ = nullptr;
    void* context_;
    uint8_t bytes_[multiclient::kMaxData]{};
    uint8_t size_ = 0;
    bool pending_ = false;
    bool committed_ = false;
#if ALORA_HAS_STATIC_TDMA
    uint8_t heldAttempts_ = 0;
#endif
    PayloadResult result_ = PayloadResult::NONE;
    uint32_t revision_ = 0;
    uint64_t nextSampleAt_ = 0;
    PayloadQueue* queue_ = nullptr;
};
}
