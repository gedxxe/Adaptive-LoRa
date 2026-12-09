// SPDX-License-Identifier: GPL-3.0-only
#include "payload_queue.h"

namespace adaptive_lora {
bool PayloadQueue::begin(const QueueSettings& settings, uint8_t ceiling, uint32_t stream,
                         RecordStore* store, uint64_t now) {
    *this = PayloadQueue{};
    const bool durableQueue = settings.policy == QueuePolicy::STORE_AND_FORWARD;
    const uint8_t header = settings.recordHeader ? kRecordHeaderBytes : 0;
    if (!settings.capacity || settings.capacity > kPayloadQueueDepth ||
        settings.attemptLimit > kPayloadAttemptLimit || (!settings.attemptLimit && !durableQueue) ||
        (durableQueue && (!store || settings.overflow != OverflowRule::REJECT_NEW)) ||
        !ceiling || ceiling > multiclient::kMaxData || header >= ceiling || !stream)
        return false;
    settings_ = settings;
    ceiling_ = ceiling;
    stream_ = stream;
    if (durableQueue) {
        store_ = store;
        StoredRecord restored[kPayloadQueueDepth];
        const size_t loaded = store->load(restored, settings.capacity);
        for (size_t i = 0; i < loaded && i < settings.capacity; ++i) {
            // A new stream must not reuse the identity of a stored record.
            if (restored[i].stream == stream || restored[i].size > ceiling || !restored[i].stream) {
                *this = PayloadQueue{};
                return false;
            }
            Slot& slot = slots_[count_++];
            slot.record = restored[i];
            slot.queuedAt = now;
            ++counters_.restored;
        }
        counters_.highWater = count_;
    }
    active_ = true;
    return true;
}

SubmitResult PayloadQueue::submit(const uint8_t* bytes, size_t length, uint64_t now) {
    if (!active_) return SubmitResult::INACTIVE;
    if (!bytes && length) return SubmitResult::INVALID_BYTES;
    const uint8_t header = settings_.recordHeader ? kRecordHeaderBytes : 0;
    if (length + header > ceiling_) return SubmitResult::TOO_LARGE;
    StoredRecord record;
    record.stream = stream_;
    record.sequence = nextSequence_;
    record.size = uint8_t(length + header);
    if (header) {
        put32(record.bytes, stream_);
        put16(record.bytes + 4, nextSequence_);
    }
    if (length) std::memcpy(record.bytes + header, bytes, length);

    if (settings_.policy == QueuePolicy::LATEST_VALUE && count_ > (inFlight_ ? 1 : 0)) {
        // One waiting value at most: the newest replaces it.
        Slot& waiting = at(uint8_t(count_ - 1));
        waiting = Slot{record, now, 0};
        ++counters_.superseded;
        ++counters_.submitted;
        ++nextSequence_;
        return SubmitResult::QUEUED;
    }
    // LATEST_VALUE holds the in-flight sample and one waiting value at most.
    if (settings_.policy != QueuePolicy::LATEST_VALUE && count_ >= settings_.capacity) {
        if (settings_.overflow == OverflowRule::REJECT_NEW || durable()) {
            ++counters_.rejectedFull;
            return SubmitResult::QUEUE_FULL;
        }
        // Drop the oldest sample the link does not own.
        const uint8_t victim = inFlight_ ? 1 : 0;
        if (victim >= count_) {
            ++counters_.rejectedFull;
            return SubmitResult::QUEUE_FULL;
        }
        removeAt(victim);
        ++counters_.evicted;
    }
    if (durable() && !store_->append(record)) {
        ++counters_.storeFailed;
        return SubmitResult::STORE_FAILED;
    }
    at(count_) = Slot{record, now, 0};
    ++count_;
    ++nextSequence_;  // Wraps at 65536; RecordFilter compares in serial order.
    ++counters_.submitted;
    if (count_ > counters_.highWater) counters_.highWater = count_;
    return SubmitResult::QUEUED;
}

void PayloadQueue::pump(PayloadPort& port, uint64_t) {
    if (!active_) return;
    if (inFlight_) {
        if (port.pending()) return;
        inFlight_ = false;
        // The port's serial moved by one when it finished our sample. Any
        // other value means another submitter replaced the outcome: treat it
        // as unknown, so the sample is sent again rather than lost.
        settle(port.finishedSerial() == handedSerial_ + 1 ? port.result() : PayloadResult::UNKNOWN);
    }
    if (!count_ || port.pending()) return;
    Slot& head = slots_[0];
    if (port.submit(head.record.bytes, head.record.size) != SubmitResult::QUEUED) return;
    inFlight_ = true;
    handedSerial_ = port.finishedSerial();
    ++head.attempts;
}

void PayloadQueue::settle(PayloadResult result) {
    if (!count_) return;
    Slot& head = slots_[0];
    switch (result) {
        case PayloadResult::ACCEPTED:
            ++counters_.delivered;
            popHead();
            return;
        case PayloadResult::NOT_ADMITTED:
            // The Gateway announced a smaller ceiling: no retry can succeed.
            ++counters_.notAdmitted;
            popHead();
            return;
        default:
            break;
    }
    ++counters_.retried;
    if (settings_.policy == QueuePolicy::LATEST_VALUE && count_ > 1) {
        ++counters_.superseded;
        popHead();
    } else if (settings_.attemptLimit && head.attempts >= settings_.attemptLimit) {
        ++counters_.expired;
        popHead();
    }
}

void PayloadQueue::popHead() {
    if (durable() && !store_->popFront()) ++counters_.storeErrors;  // Sent again after a reset.
    removeAt(0);
}

void PayloadQueue::removeAt(uint8_t index) {
    if (index >= count_) return;
    for (uint8_t i = index; i + 1 < count_; ++i) at(i) = at(uint8_t(i + 1));
    at(uint8_t(count_ - 1)) = Slot{};
    --count_;
}

uint64_t PayloadQueue::oldestAgeUs(uint64_t now) const {
    if (!count_) return 0;
    const auto queuedAt = slots_[0].queuedAt;
    return now > queuedAt ? now - queuedAt : 0;
}
}  // namespace adaptive_lora
