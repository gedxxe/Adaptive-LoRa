// SPDX-License-Identifier: GPL-3.0-only
#include "payload_queue.h"
#include "common/protocol/beacon_frame.h"

namespace adaptive_lora {
bool PayloadPort::pending() const {
    return queue_ ? queue_->depth() != 0 : pending_;
}

PayloadPort::Candidate PayloadPort::candidate() const {
    if (queue_) return queue_->candidate();
    if (!pending_ || committed_) return {};
    return {bytes_, revision_, size_, backlog_};
}

void PayloadPort::startAttempt(uint32_t token) {
    if (queue_) queue_->startAttempt(token);
    else if (pending_ && token == revision_) committed_ = true;
}

void PayloadPort::endAttempt(uint32_t token, PayloadResult result) {
    if (queue_) {
        queue_->endAttempt(token, result);
        result_ = result;
    } else if (pending_ && token == revision_) {
        if (result == PayloadResult::ACCEPTED || result == PayloadResult::NOT_ADMITTED) finish(result);
        else attemptEnded(result);
    }
}

uint8_t PayloadPort::spanHint(uint64_t frameUs) const {
    return nextSampleAt_ ? demand_schedule::hint(frameUs, nextSampleAt_, beacon_frame::v9::kFrameUs) :
        demand_schedule::kNoHint;
}

void PayloadQueue::reset() {
    settings_ = QueueSettings{};
    store_ = nullptr;
    for (uint8_t i = 0; i < kPayloadQueueDepth; ++i) {
        records_[i] = StoredRecord{};
        queuedAt_[i] = 0;
        attempts_[i] = 0;
        sentInSpan_[i] = false;
        settled_[i] = Removal::NONE;
        token_[i] = 0;
    }
    nextToken_ = spanInFlight_ = 0;
    spanMode_ = false;
    count_ = acknowledged_ = 0;
    ceiling_ = 0;
    active_ = false;
    inFlight_ = false;
    removal_ = Removal::NONE;
    retryRemovalAt_ = 0;
    handedSerial_ = 0;
    seenFailedAttempts_ = 0;
    stream_ = 0;
    numbers_ = {};
    counters_ = QueueCounters{};
}

bool PayloadQueue::begin(const QueueSettings& settings, uint8_t ceiling, uint32_t stream,
                         RecordStore* store, uint64_t now) {
    reset();
    const bool durableQueue = settings.policy == QueuePolicy::STORE_AND_FORWARD;
    const uint8_t header = settings.recordHeader ? kRecordHeaderBytes : 0;
    if ((!durableQueue && settings.policy != QueuePolicy::ORDERED && settings.policy != QueuePolicy::LATEST_VALUE) ||
        (settings.overflow != OverflowRule::REJECT_NEW && settings.overflow != OverflowRule::DROP_OLDEST) ||
        !settings.capacity || settings.capacity > kPayloadQueueDepth ||
        settings.attemptLimit > kPayloadAttemptLimit || (!settings.attemptLimit && !durableQueue) ||
        (durableQueue && (!store || settings.overflow != OverflowRule::REJECT_NEW)) ||
        (settings.retainNotAdmitted && (!durableQueue || settings.attemptLimit)) ||
        !ceiling || ceiling > multiclient::kMaxData || header >= ceiling || !stream)
        return false;
    if (durableQueue) {
        // Legacy stores report only the copied count. Read one extra slot
        // to detect a truncated prefix even at the maximum queue capacity.
        StoredRecord restored[kPayloadQueueDepth + 1]{};
        const size_t loaded = store->load(restored, size_t(settings.capacity) + 1);
        if (loaded > settings.capacity) return false;
        for (size_t i = 0; i < loaded; ++i) {
            const auto& record = restored[i];
            // A new stream must not reuse the identity of a stored record.
            const bool invalidHeader = settings.recordHeader &&
                (record.size < header || get32(record.bytes) != record.stream ||
                 get16(record.bytes + 4) != record.sequence);
            // A duplicate identity could let RecordSink ACK a different sample.
            bool duplicate = false;
            for (size_t j = 0; j < i; ++j)
                if (records_[j].stream == record.stream && records_[j].sequence == record.sequence)
                    duplicate = true;
            if (record.stream == stream || !record.stream || !record.size || record.size > ceiling || invalidHeader || duplicate) {
                reset();
                return false;
            }
            put(uint8_t(i), record, now);
            ++count_;
            ++counters_.restored;
        }
        counters_.highWater = count_;
        store_ = store;
    }
    settings_ = settings;
    ceiling_ = ceiling;
    stream_ = stream;
    active_ = true;
    return true;
}

void PayloadQueue::put(uint8_t index, const StoredRecord& record, uint64_t now) {
    records_[index] = record;
    queuedAt_[index] = now;
    attempts_[index] = 0;
    sentInSpan_[index] = false;
    settled_[index] = Removal::NONE;
    token_[index] = ++nextToken_;
}

bool PayloadQueue::queued(uint16_t sequence) const {
    for (uint8_t i = 0; i < count_; ++i)
        if (records_[i].stream == stream_ && records_[i].sequence == sequence) return true;
    return false;
}

SubmitResult PayloadQueue::submit(const uint8_t* bytes, size_t length, uint64_t now) {
    if (!active_) return SubmitResult::INACTIVE;
    if ((!bytes && length) || (!length && !settings_.recordHeader)) return SubmitResult::INVALID_BYTES;
    const uint8_t header = settings_.recordHeader ? kRecordHeaderBytes : 0;
    if (length > size_t(ceiling_ - header)) return SubmitResult::TOO_LARGE;
    while (queued(numbers_.next())) numbers_.pass();
    const uint16_t sequence = numbers_.next();
    StoredRecord record;
    record.stream = stream_;
    record.sequence = sequence;
    record.size = uint8_t(length + header);
    if (header) {
        put32(record.bytes, stream_);
        put16(record.bytes + 4, sequence);
    }
    if (length) std::memcpy(record.bytes + header, bytes, length);

    if (spanMode_ && settings_.policy == QueuePolicy::LATEST_VALUE && count_ && !sentInSpan_[count_ - 1]) {
        put(uint8_t(count_ - 1), record, now);
        numbers_.use();
        ++counters_.superseded;
        ++counters_.submitted;
        return SubmitResult::QUEUED;
    }
    if (!spanMode_ && settings_.policy == QueuePolicy::LATEST_VALUE && count_ > (inFlight_ ? 1 : 0)) {
        // One waiting value at most: the newest replaces it.
        put(uint8_t(count_ - 1), record, now);
        numbers_.use();
        ++counters_.superseded;
        ++counters_.submitted;
        return SubmitResult::QUEUED;
    }
    if (spanMode_ && settings_.policy == QueuePolicy::LATEST_VALUE && count_ >= settings_.capacity && !durable()) {
        // The value on its way can wait minutes for its ACK. The newest one matters more than its retry.
        removeAt(0);
        ++counters_.superseded;
    }
    // Settled records leave the store with the write of this one.
    const uint8_t settled = settledRecords();
    uint8_t held = count_;
    for (uint8_t i = 0; i < count_; ++i) held -= (settled >> i) & 1u;
    // LATEST_VALUE holds the in-flight sample and one waiting value at most.
    if ((settings_.policy != QueuePolicy::LATEST_VALUE || spanMode_) && held >= settings_.capacity) {
        if (settings_.overflow == OverflowRule::REJECT_NEW || durable()) {
            ++counters_.rejectedFull;
            return SubmitResult::QUEUE_FULL;
        }
        // Drop the oldest sample the link does not own.
        uint8_t victim = inFlight_ ? 1 : 0;
        // If each one is on its way, the oldest gives up its retry.
        if (spanMode_) {
            while (victim < count_ && sentInSpan_[victim]) ++victim;
            if (victim == count_) victim = 0;
        }
        if (victim >= count_) {
            ++counters_.rejectedFull;
            return SubmitResult::QUEUE_FULL;
        }
        removeAt(victim);
        ++counters_.evicted;
    }
    if (durable()) {
        if (!store_->update(settled, &record)) {
            ++counters_.storeFailed;
            return SubmitResult::STORE_FAILED;
        }
        forget(settled);
    }
    put(count_, record, now);
    numbers_.use();
    ++count_;
    ++counters_.submitted;
    if (count_ > counters_.highWater) counters_.highWater = count_;
    return SubmitResult::QUEUED;
}

void PayloadQueue::pump(PayloadPort& port, uint64_t now, bool allowStoreWrite) {
    if (!active_) return;
    settlePort(port);
    removeSettled(now, allowStoreWrite);
    if (!inFlight_ && !port.pending() && canHandOff()) {
        const auto& head = records_[acknowledged_];
        if (port.submit(head.bytes, head.size) == SubmitResult::QUEUED) {
            inFlight_ = true;
            handedSerial_ = port.finishedSerial();
            seenFailedAttempts_ = port.failedAttempts();
            if (attempts_[acknowledged_] < UINT8_MAX) ++attempts_[acknowledged_];
        }
    }
    port.setBacklog(inFlight_ && count_ > acknowledged_ + 1);
}

void PayloadQueue::settlePort(PayloadPort& port) {
    if (!inFlight_) return;
    if (port.pending()) {
        if (port.finishedSerial() != handedSerial_) return;
        if (!port.committed() && port.failedAttempts() != seenFailedAttempts_) {
            seenFailedAttempts_ = port.failedAttempts();
            removal_ = settle(port.result());
            if (removal_ != Removal::NONE) port.finish(port.result());
            else if (attempts_[acknowledged_] < UINT8_MAX) ++attempts_[acknowledged_];
        }
        if (port.pending()) {
            if (settings_.policy == QueuePolicy::LATEST_VALUE && count_ > 1 &&
                port.replace(records_[count_ - 1].bytes, records_[count_ - 1].size)) {
                while (count_ > 1) {
                    removeAt(0);
                    ++counters_.superseded;
                }
                attempts_[0] = 1;
            }
            return;
        }
    }

    inFlight_ = false;
    // If another producer replaced our outcome, offer the same identity again.
    if (removal_ == Removal::NONE)
        removal_ = settle(port.finishedSerial() == handedSerial_ + 1 ? port.result() : PayloadResult::UNKNOWN);
    if (durable() && settings_.recordHeader && removal_ == Removal::DELIVERED) {
        ++acknowledged_;
        removal_ = Removal::NONE;
    }
}

bool PayloadQueue::canHandOff() const {
    if (removal_ != Removal::NONE || count_ == acknowledged_) return false;
    if (!acknowledged_) return true;

    // A reset can restore any ACKed entry still in flash. Keep those identities
    // in the same Gateway deduplication window until their pops commit.
    const auto& oldest = records_[0];
    const auto& next = records_[acknowledged_];
    const uint16_t gap = uint16_t(next.sequence - oldest.sequence);
    return next.stream == oldest.stream && gap != 0 && gap < kRecordWindow;
}

void PayloadQueue::removeSettled(uint64_t now, bool allowStoreWrite) {
    if (!acknowledged_ && removal_ == Removal::NONE) return;
    if (durable()) {
        if (!allowStoreWrite || now < retryRemovalAt_) return;
        if (!store_->popFront()) {
            ++counters_.storeErrors;
            retryRemovalAt_ = now + multiclient::kAdaptivePeriodUs;
            return;
        }
    }
    if (acknowledged_) {
        --acknowledged_;
        ++counters_.delivered;
    } else {
        switch (removal_) {
            case Removal::DELIVERED: ++counters_.delivered; break;
            case Removal::NOT_ADMITTED: ++counters_.notAdmitted; break;
            case Removal::SUPERSEDED: ++counters_.superseded; break;
            case Removal::EXPIRED: ++counters_.expired; break;
            case Removal::NONE: break;
        }
        removal_ = Removal::NONE;
    }
    retryRemovalAt_ = 0;
    removeAt(0);
}

PayloadQueue::Removal PayloadQueue::settle(PayloadResult result) {
    if (result == PayloadResult::ACCEPTED) return Removal::DELIVERED;
    if (result == PayloadResult::NOT_ADMITTED && !settings_.retainNotAdmitted) return Removal::NOT_ADMITTED;
    ++counters_.retried;
    if (settings_.policy == QueuePolicy::LATEST_VALUE && count_ > 1) return Removal::SUPERSEDED;
    if (settings_.attemptLimit && attempts_[acknowledged_] >= settings_.attemptLimit) return Removal::EXPIRED;
    return Removal::NONE;
}

void PayloadQueue::removeAt(uint8_t index) {
    if (index >= count_) return;
    if (sentInSpan_[index]) --spanInFlight_;
    for (uint8_t i = index; i + 1 < count_; ++i) {
        records_[i] = records_[i + 1];
        queuedAt_[i] = queuedAt_[i + 1];
        attempts_[i] = attempts_[i + 1];
        sentInSpan_[i] = sentInSpan_[i + 1];
        settled_[i] = settled_[i + 1];
        token_[i] = token_[i + 1];
    }
    --count_;
}

// The newest record, then the oldest that does not wait for its ACK.
PayloadPort::Candidate PayloadQueue::candidate() const {
    uint8_t index = count_;
    unsigned ready = 0;
    for (uint8_t i = 0; i < count_; ++i) {
        if (sentInSpan_[i] || settled_[i] != Removal::NONE) continue;
        if (index == count_ || i + 1 == count_) index = i;
        ++ready;
    }
    if (!ready) return {};
    const auto& record = records_[index];
    return {record.bytes, token_[index], record.size, ready > 1};
}

void PayloadQueue::startAttempt(uint32_t token) {
    for (uint8_t i = 0; i < count_; ++i) {
        if (token_[i] != token || sentInSpan_[i] || settled_[i] != Removal::NONE) continue;
        sentInSpan_[i] = true;
        ++spanInFlight_;
        if (attempts_[i] < UINT8_MAX) ++attempts_[i];
        return;
    }
}

void PayloadQueue::endAttempt(uint32_t token, PayloadResult result) {
    for (uint8_t i = 0; i < count_; ++i) {
        if (token_[i] != token || settled_[i] != Removal::NONE) continue;
        if (sentInSpan_[i]) {
            sentInSpan_[i] = false;
            --spanInFlight_;
        }
        Removal terminal = Removal::NONE;
        if (result == PayloadResult::ACCEPTED) terminal = Removal::DELIVERED;
        else if (result == PayloadResult::NOT_ADMITTED) {
            if (!settings_.retainNotAdmitted) terminal = Removal::NOT_ADMITTED;
        } else {
            ++counters_.retried;
            if (settings_.policy == QueuePolicy::LATEST_VALUE && i + 1 < count_) terminal = Removal::SUPERSEDED;
            else if (settings_.attemptLimit && attempts_[i] >= settings_.attemptLimit) terminal = Removal::EXPIRED;
        }
        if (terminal != Removal::NONE) {
            if (durable()) settled_[i] = terminal;
            else {
                countRemoval(terminal);
                removeAt(i);
            }
        }
        return;
    }
}

void PayloadQueue::countRemoval(Removal reason) {
    switch (reason) {
        case Removal::DELIVERED: ++counters_.delivered; break;
        case Removal::NOT_ADMITTED: ++counters_.notAdmitted; break;
        case Removal::SUPERSEDED: ++counters_.superseded; break;
        case Removal::EXPIRED: ++counters_.expired; break;
        case Removal::NONE: break;
    }
}

void PayloadQueue::serviceSpan(PayloadPort& port, uint64_t now, bool allowStoreWrite) {
    if (!active_) return;
    if (!spanMode_) {
        spanMode_ = true;
        port.queue_ = this;
    }
    const uint8_t settled = settledRecords();
    if (!settled || !allowStoreWrite || now < retryRemovalAt_) return;
    if (!store_->update(settled, nullptr)) {
        ++counters_.storeErrors;
        retryRemovalAt_ = now + beacon_frame::v9::kFrameUs;
        return;
    }
    forget(settled);
    retryRemovalAt_ = 0;
}

uint8_t PayloadQueue::settledRecords() const {
    uint8_t mask = 0;
    for (uint8_t i = 0; i < count_; ++i) if (settled_[i] != Removal::NONE) mask |= uint8_t(1u << i);
    return mask;
}

void PayloadQueue::forget(uint8_t settled) {
    for (uint8_t i = kPayloadQueueDepth; i-- > 0;) {
        if (!((settled >> i) & 1u)) continue;
        countRemoval(settled_[i]);
        removeAt(i);
    }
}

uint64_t PayloadQueue::oldestAgeUs(uint64_t now) const {
    if (!count_) return 0;
    return now > queuedAt_[0] ? now - queuedAt_[0] : 0;
}
}  // namespace adaptive_lora
