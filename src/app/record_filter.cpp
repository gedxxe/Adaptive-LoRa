// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#include "record_filter.h"

namespace adaptive_lora {
RecordFilter::Verdict RecordFilter::check(uint16_t position, uint32_t stream, uint16_t sequence) const {
    if (position >= multiclient::kPopulationLimit || !stream) return Verdict::STALE;
    for (const auto& window : windows_[position]) {
        const uint16_t behind = uint16_t(window.highest - sequence);
        if (window.stream == stream && behind < kRecordWindow && ((window.seen >> behind) & 1u)) return Verdict::DUPLICATE;
    }
    return Verdict::NEW;
}

void RecordFilter::accept(uint16_t position, uint32_t stream, uint16_t sequence) {
    if (position >= multiclient::kPopulationLimit || !stream) return;
    auto& windows = windows_[position];
    // The window that already covers the number, else one that it extends, else the one used longest ago.
    uint8_t found = kWindows;
    for (uint8_t i = 0; i < kWindows && found == kWindows; ++i)
        if (windows[i].stream == stream && uint16_t(windows[i].highest - sequence) < kRecordWindow) found = i;
    for (uint8_t i = 0; i < kWindows && found == kWindows; ++i) {
        // Never shift out an accepted record. It can still wait in the queue of the Client.
        const uint16_t ahead = uint16_t(sequence - windows[i].highest);
        if (windows[i].stream == stream && ahead && ahead < kRecordWindow && !(windows[i].seen >> (kRecordWindow - ahead))) found = i;
    }
    Window window{stream, sequence, 0};
    if (found == kWindows) found = kWindows - 1;
    else {
        window = windows[found];
        const uint16_t ahead = uint16_t(sequence - window.highest);
        if (ahead < kRecordWindow) {
            window.seen <<= ahead;
            window.highest = sequence;
        }
    }
    window.seen |= uint64_t{1} << uint16_t(window.highest - sequence);
    for (uint8_t i = found; i; --i) windows[i] = windows[i - 1];
    windows[0] = window;
}

void RecordFilter::clear() {
    for (auto& windows : windows_) for (auto& window : windows) window = Window{};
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
