// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#include "payload_queue.h"
#include "common/protocol/beacon_frame.h"
#include <algorithm>

namespace adaptive_lora {
bool PayloadPort::pending() const {
    return pending_ || (queue_ && queue_->depth());
}

PayloadPort::Candidate PayloadPort::candidate(bool rescue, uint8_t ceiling) const {
    const bool own = ready();
    if (!queue_) return own ? Candidate{bytes_, ownToken(), size_, false} : Candidate{};
#if ALORA_HAS_STATIC_TDMA
    if (queue_->settings_.overflow == OverflowRule::DROP_OLDEST_REPEAT) {
        Candidate next;
        bool repeat = false;
        for (auto i = queue_->count_; i-- > 0;) {
            if (queue_->position_[i].sent) continue;
            if (!next || (repeat && !queue_->attempts_[i])) {
                next = {queue_->records_[i].bytes, queue_->token_[i], queue_->records_[i].size, bool(next)};
                repeat = queue_->attempts_[i] != 0;
            } else next.backlog = true;
        }
        if (own && (!heldAttempts_ || repeat)) return {bytes_, ownToken(), size_, bool(next)};
        return next;
    }
#endif
    auto next = queue_->candidate(own, rescue, ceiling);
    if (!own) return next;
    if (next && queue_->oldestTurns_ && !rescue) {
        next.backlog = true;
        return next;
    }
    return {bytes_, ownToken(), size_, bool(next)};
}

void PayloadPort::startAttempt(uint32_t token, bool rescue, uint8_t ceiling) {
    if (pending_ && token == ownToken()) {
        committed_ = true;
        if (queue_ && !rescue) queue_->oldestTurns_ = PayloadQueue::kTurnsAfterHeld;
    } else if (queue_) queue_->startAttempt(token, rescue, ceiling);
}

void PayloadPort::endAttempt(uint32_t token, PayloadResult result, uint8_t refusedCeiling) {
    const bool own = pending_ && token == ownToken();
    if (own) {
        committed_ = false;
        if (result == PayloadResult::ACCEPTED || result == PayloadResult::NOT_ADMITTED) pending_ = false;
    }
    if (own || queue_) result_ = result;
    if (!queue_) return;
    // The ACK of a held sample counts also after a newer one replaced it.
    if (!(token & kOwnToken)) queue_->endAttempt(token, result, refusedCeiling);
    else if (result == PayloadResult::ACCEPTED) ++queue_->counters_.heldDelivered;
}

uint8_t PayloadPort::spanHint(uint64_t frameUs) const {
    return nextSampleAt_ ? demand_schedule::hint(frameUs, nextSampleAt_, beacon_frame::v10::kFrameUs) :
        demand_schedule::kNoHint;
}

void PayloadQueue::reset() {
    settings_ = QueueSettings{};
    store_ = nullptr;
    port_ = nullptr;
    for (uint8_t i = 0; i < kPayloadQueueDepth; ++i) {
        records_[i] = StoredRecord{};
        queuedAt_[i] = 0;
        attempts_[i] = 0;
        position_[i] = {};
        settled_[i] = Removal::NONE;
        token_[i] = 0;
    }
    nextToken_ = spanInFlight_ = 0;
    count_ = 0;
    oldestTurns_ = 0;
    refusedCeiling_ = 0;
    ceiling_ = 0;
    active_ = false;
    retryRemovalAt_ = 0;
    stream_ = 0;
    numbers_ = {};
    counters_ = QueueCounters{};
}

bool PayloadQueue::begin(const QueueSettings& settings, uint8_t ceiling, uint32_t stream,
                         RecordStore* store, uint64_t now) {
    if (port_) return false;
    reset();
    const bool durableQueue = settings.policy == QueuePolicy::STORE_AND_FORWARD;
    const uint8_t header = settings.recordHeader ? kRecordHeaderBytes : 0;
    if ((!durableQueue && settings.policy != QueuePolicy::ORDERED && settings.policy != QueuePolicy::LATEST_VALUE) ||
        (settings.overflow != OverflowRule::REJECT_NEW && settings.overflow != OverflowRule::DROP_OLDEST
#if ALORA_HAS_STATIC_TDMA && defined(ADAPTIVE_LORA_STATIC_TDMA) && ADAPTIVE_LORA_STATIC_TDMA
            && (settings.overflow != OverflowRule::DROP_OLDEST_REPEAT || settings.policy != QueuePolicy::ORDERED ||
                settings.capacity != kPayloadQueueDepth)
#endif
        ) ||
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
    if (index < count_) moveToBack(index);
    else position_[index].rank = count_;
    records_[index] = record;
    queuedAt_[index] = now;
    attempts_[index] = 0;
    position_[index].sent = false;
    settled_[index] = Removal::NONE;
    token_[index] = ++nextToken_;
}

bool PayloadQueue::queued(uint16_t sequence) const {
    for (uint8_t i = 0; i < count_; ++i)
        if (records_[i].stream == stream_ && records_[i].sequence == sequence) return true;
    return false;
}

// Builds the record with the next free number, but does not use the number.
SubmitResult PayloadQueue::frame(const uint8_t* bytes, size_t length, StoredRecord& record) {
    if (!active_) return SubmitResult::INACTIVE;
    if ((!bytes && length) || (!length && !settings_.recordHeader)) return SubmitResult::INVALID_BYTES;
    const uint8_t header = settings_.recordHeader ? kRecordHeaderBytes : 0;
    if (length > size_t(ceiling_ - header)) return SubmitResult::TOO_LARGE;
    if (nextToken_ >= PayloadPort::kMaxTokenNumber) return SubmitResult::TOKEN_EXHAUSTED;
    while (queued(numbers_.next())) numbers_.pass();
    record.stream = stream_;
    record.sequence = numbers_.next();
    record.size = uint8_t(length + header);
    if (header) {
        put32(record.bytes, stream_);
        put16(record.bytes + 4, record.sequence);
    }
    if (length) std::memcpy(record.bytes + header, bytes, length);
    return SubmitResult::QUEUED;
}

bool PayloadQueue::holdSample(const uint8_t* bytes, size_t length) {
    StoredRecord record;
    const bool valid = port_ && frame(bytes, length, record) == SubmitResult::QUEUED;
    // At the limit of a gap the number is free for another sample, so this one may not use it.
    if (!active_ || !numbers_.skip() || !valid) return false;
    if (!port_->take(record.bytes, record.size)) return false;
    ++counters_.held;
    return true;
}

SubmitResult PayloadQueue::submit(const uint8_t* bytes, size_t length, uint64_t now) {
    StoredRecord record;
    const auto framed = frame(bytes, length, record);
    if (framed != SubmitResult::QUEUED) return framed;
    if (settings_.policy == QueuePolicy::LATEST_VALUE && count_ && !position_[count_ - 1].sent) {
        if (port_) port_->pending_ = false;  // As below.
        put(uint8_t(count_ - 1), record, now);
        numbers_.use();
        ++counters_.superseded;
        ++counters_.submitted;
        return SubmitResult::QUEUED;
    }
    if (settings_.policy == QueuePolicy::LATEST_VALUE && count_ >= settings_.capacity) {
        // The value on its way can wait minutes for its ACK. The newest one matters more than its retry.
        removeAt(0);
        ++counters_.superseded;
    }
    // Settled records leave the store with the write of this one.
    const uint8_t settled = settledRecords();
    uint8_t held = count_;
    for (uint8_t i = 0; i < count_; ++i) held -= (settled >> i) & 1u;
    if (held >= settings_.capacity) {
#if ALORA_HAS_STATIC_TDMA
        if (settings_.overflow == OverflowRule::DROP_OLDEST_REPEAT) {
            uint8_t victim = 0;
            while (victim < count_ && (!attempts_[victim] || position_[victim].sent)) ++victim;
            if (victim == count_) {
                ++counters_.rejectedFull;
                return SubmitResult::QUEUE_FULL;
            }
            removeAt(victim);
            ++counters_.evicted;
        } else {
#endif
        if (settings_.overflow == OverflowRule::REJECT_NEW || durable()) {
            ++counters_.rejectedFull;
            return SubmitResult::QUEUE_FULL;
        }
        // Drop the oldest waiting sample, or the oldest in-flight sample if all are on air.
        uint8_t victim = 0;
        while (victim < count_ && position_[victim].sent) ++victim;
        if (victim == count_) victim = 0;
        removeAt(victim);
        ++counters_.evicted;
#if ALORA_HAS_STATIC_TDMA
        }
#endif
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
    if (port_) port_->pending_ = false;  // A held sample is older than this one.
    ++count_;
    ++counters_.submitted;
    if (count_ > counters_.highWater) counters_.highWater = count_;
    return SubmitResult::QUEUED;
}

void PayloadQueue::moveToBack(uint8_t index) {
    const uint8_t previous = position_[index].rank;
    for (uint8_t i = 0; i < count_; ++i) if (position_[i].rank > previous) --position_[i].rank;
    position_[index].rank = count_ - 1;
}

void PayloadQueue::removeAt(uint8_t index) {
    if (index >= count_) return;
    if (position_[index].sent) --spanInFlight_;
    moveToBack(index);
    for (uint8_t i = index; i + 1 < count_; ++i) {
        records_[i] = records_[i + 1];
        queuedAt_[i] = queuedAt_[i + 1];
        attempts_[i] = attempts_[i + 1];
        position_[i] = position_[i + 1];
        settled_[i] = settled_[i + 1];
        token_[i] = token_[i + 1];
    }
    --count_;
}

bool PayloadQueue::fits(uint8_t index, uint8_t ceiling) const {
    return ceiling != refusedCeiling_ || records_[index].size <= ceiling;
}

// The first eligible record of the line that does not wait for its ACK.
uint8_t PayloadQueue::first(unsigned& ready, uint8_t ceiling) const {
    uint8_t index = count_;
    ready = 0;
    for (uint8_t i = 0; i < count_; ++i) {
        if (position_[i].sent || settled_[i] != Removal::NONE || !fits(i, ceiling)) continue;
        if (index == count_ || position_[i].rank < position_[index].rank) index = i;
        ++ready;
    }
    return index;
}

// The newest record or the first of the line, by turns. A held sample takes the turn of the newest record.
PayloadPort::Candidate PayloadQueue::candidate(bool held, bool rescue, uint8_t ceiling) const {
    unsigned ready;
    auto index = first(ready, ceiling);
    if (!ready) return {};
    const uint8_t newest = count_ - 1;
    if ((rescue || !oldestTurns_) && !held && !position_[newest].sent &&
        settled_[newest] == Removal::NONE && fits(newest, ceiling)) index = newest;
    const auto& record = records_[index];
    return {record.bytes, token_[index], record.size, ready > 1};
}

void PayloadQueue::startAttempt(uint32_t token, bool rescue, uint8_t ceiling) {
    for (uint8_t i = 0; i < count_; ++i) {
        if (token_[i] != token || position_[i].sent || settled_[i] != Removal::NONE) continue;
        unsigned ready;
        if (!rescue) {
            if (first(ready, ceiling) != i) oldestTurns_ = std::max<uint8_t>(oldestTurns_, 1);
            else {
                if (oldestTurns_) --oldestTurns_;
                // The first of the line is also the newest sample: it uses the turn of the newest one (ERR-300).
                if (i == count_ - 1 && ready > 1 && !(port_ && port_->ready())) oldestTurns_ = std::max<uint8_t>(oldestTurns_, 1);
            }
        }
        position_[i].sent = true;
        ++spanInFlight_;
        if (attempts_[i] < UINT8_MAX) ++attempts_[i];
        return;
    }
}

void PayloadQueue::endAttempt(uint32_t token, PayloadResult result, uint8_t refusedCeiling) {
    for (uint8_t i = 0; i < count_; ++i) {
        if (token_[i] != token || settled_[i] != Removal::NONE) continue;
        if (position_[i].sent) {
            position_[i].sent = false;
            --spanInFlight_;
        }
        Removal terminal = Removal::NONE;
        if (result == PayloadResult::ACCEPTED) terminal = Removal::DELIVERED;
        else if (result == PayloadResult::NOT_ADMITTED) {
            if (!settings_.retainNotAdmitted) terminal = Removal::NOT_ADMITTED;
            else if (refusedCeiling) {
                // It never went on air. Keep its place and the turn state.
                refusedCeiling_ = refusedCeiling;
                return;
            }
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
        } else if (count_ > 1) {
            // Its previous attempt has settled. Keep rotating the line even after token exhaustion.
            moveToBack(i);
            if (nextToken_ < PayloadPort::kMaxTokenNumber) token_[i] = ++nextToken_;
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
    port.queue_ = this;
    port_ = &port;
    const uint8_t settled = settledRecords();
    if (!settled || !allowStoreWrite || now < retryRemovalAt_) return;
    if (!store_->update(settled, nullptr)) {
        ++counters_.storeErrors;
        retryRemovalAt_ = now + beacon_frame::v10::kFrameUs;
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
    const auto oldest = *std::min_element(queuedAt_, queuedAt_ + count_);  // A late sample can be older than the first.
    return now > oldest ? now - oldest : 0;
}
}  // namespace adaptive_lora
