// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cstring>
#include "common/protocol/multiclient_protocol.h"
#include "common/protocol/payload_types.h"

namespace adaptive_lora {
class PayloadPort {
public:
    // Call on the runtime's cooperative loop. An application sampling task
    // must hand off immutable bytes through its own synchronized queue.
    // Called synchronously once per accepted wire identity. Copy bytes before
    // returning if the application needs them later. Return false to refuse.
    using Receiver = bool (*)(void*, const PayloadDelivery&);
    explicit PayloadPort(Receiver receiver = nullptr, void* context = nullptr)
        : receiver_(receiver), context_(context) {}

    SubmitResult submit(const uint8_t* bytes, size_t length) {
        if (length > sizeof(bytes_)) return SubmitResult::TOO_LARGE;
        if (!bytes && length) return SubmitResult::INVALID_BYTES;
        if (pending_) return SubmitResult::BUSY;
        size_ = static_cast<uint8_t>(length);
        if (size_) std::memcpy(bytes_, bytes, size_);
        pending_ = true;
        result_ = PayloadResult::NONE;
        return SubmitResult::QUEUED;
    }

    bool pending() const { return pending_; }
    PayloadResult result() const { return result_; }

private:
    friend class MulticlientLink;
    void finish(PayloadResult result) { result_ = result; pending_ = false; }
    bool deliver(const PayloadDelivery& packet) { return receiver_ && receiver_(context_, packet); }

    Receiver receiver_;
    void* context_;
    uint8_t bytes_[multiclient::kMaxData]{};
    uint8_t size_ = 0;
    bool pending_ = false;
    PayloadResult result_ = PayloadResult::NONE;
};
}
