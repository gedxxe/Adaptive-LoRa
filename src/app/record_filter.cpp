// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#include "record_filter.h"

namespace adaptive_lora {
uint8_t RecordFilter::Windows::holding(uint32_t name, uint16_t sequence) const {
    uint8_t i = 0;
    for (; i < kWindows; ++i) {
        const uint16_t behind = uint16_t(highest[i] - sequence);
        if (stream[i] == name && behind < kRecordWindow && ((seen[i] >> behind) & 1u)) break;
    }
    return i;
}

RecordFilter::Verdict RecordFilter::check(uint16_t position, uint32_t stream, uint16_t sequence) const {
    if (position >= multiclient::kPopulationLimit || !stream) return Verdict::STALE;
    return windows_[position].holding(stream, sequence) < kWindows ? Verdict::DUPLICATE : Verdict::NEW;
}

void RecordFilter::accept(uint16_t position, uint32_t stream, uint16_t sequence) {
    if (position >= multiclient::kPopulationLimit || !stream) return;
    auto& w = windows_[position];
    // The window that has the number, else one that covers it, else one that it extends, else the one used longest ago.
    uint8_t found = w.holding(stream, sequence);
    for (uint8_t i = 0; i < kWindows && found == kWindows; ++i)
        if (w.stream[i] == stream && uint16_t(w.highest[i] - sequence) < kRecordWindow) found = i;
    for (uint8_t i = 0; i < kWindows && found == kWindows; ++i) {
        // Never shift out an accepted record. It can still wait in the queue of the Client.
        const uint16_t ahead = uint16_t(sequence - w.highest[i]);
        if (w.stream[i] == stream && ahead && ahead < kRecordWindow && !(w.seen[i] >> (kRecordWindow - ahead))) found = i;
    }
    uint16_t highest = sequence;
    uint64_t seen = 0;
    if (found == kWindows) found = kWindows - 1;
    else {
        highest = w.highest[found];
        seen = w.seen[found];
        const uint16_t ahead = uint16_t(sequence - highest);
        if (ahead < kRecordWindow) {
            seen <<= ahead;
            highest = sequence;
        }
    }
    seen |= uint64_t{1} << uint16_t(highest - sequence);
    for (uint8_t i = found; i; --i) {
        w.stream[i] = w.stream[i - 1];
        w.highest[i] = w.highest[i - 1];
        w.seen[i] = w.seen[i - 1];
    }
    w.stream[0] = stream;
    w.highest[0] = highest;
    w.seen[0] = seen;
}

void RecordFilter::clear() {
    for (auto& w : windows_) w = Windows{};
}

SinkResult RecordSink::deliver(void* self, const PayloadDelivery& packet) {
    return static_cast<RecordSink*>(self)->handle(packet);
}

SinkResult RecordSink::handle(const PayloadDelivery& packet) {
    if (!multiclient::registeredClient(packet.source, gatewayId_, multiclient::kPopulationLimit) ||
        !packet.bytes || packet.size < kRecordHeaderBytes) {
        ++counters_.malformed;
        return SinkResult::REFUSED;
    }
    const uint32_t stream = get32(packet.bytes);
    const uint16_t sequence = get16(packet.bytes + 4);
    if (!stream) {
        ++counters_.malformed;
        return SinkResult::REFUSED;
    }
    const uint16_t position = multiclient::registryPosition(packet.source, gatewayId_);
    switch (filter_.check(position, stream, sequence)) {
        case RecordFilter::Verdict::DUPLICATE:
            // The record still waits in the queue of the Client and can come again, so its window counts as used.
            filter_.accept(position, stream, sequence);
            ++counters_.duplicates;
            return SinkResult::DUPLICATE;
        case RecordFilter::Verdict::STALE:
            ++counters_.stale;
            return SinkResult::REFUSED;
        case RecordFilter::Verdict::NEW:
            break;
    }
    PayloadDelivery body = packet;
    body.bytes = packet.bytes + kRecordHeaderBytes;
    body.size = uint8_t(packet.size - kRecordHeaderBytes);
    body.record = true;
    body.recordStream = stream;
    body.recordSequence = sequence;
    const SinkResult result = application_ ? application_(context_, body) : SinkResult::REFUSED;
    switch (result) {
        case SinkResult::ACCEPTED:
        case SinkResult::PERSISTED:
            filter_.accept(position, stream, sequence);
            ++counters_.delivered;
            if (result == SinkResult::PERSISTED) ++counters_.persisted;
            return result;
        case SinkResult::DUPLICATE:
            // The application's own durable index knew the record.
            filter_.accept(position, stream, sequence);
            ++counters_.duplicates;
            return result;
        case SinkResult::DISCARDED:
            filter_.accept(position, stream, sequence);
            ++counters_.discarded;
            return result;
        case SinkResult::REFUSED:
            break;
    }
    ++counters_.refused;
    return SinkResult::REFUSED;
}
}  // namespace adaptive_lora
