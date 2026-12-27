// SPDX-License-Identifier: GPL-3.0-only
#include "record_filter.h"

namespace adaptive_lora {
RecordFilter::Verdict RecordFilter::judge(const Window& window, const Window& passed, uint16_t sequence) {
    const uint16_t behind = uint16_t(window.highest - sequence);
    if (behind >= kRecordWindow) {
        const uint16_t before = uint16_t(passed.highest - sequence);
        return passed.stream == window.stream && before < kRecordWindow && ((passed.seen >> before) & 1u) ?
            Verdict::DUPLICATE : Verdict::NEW;
    }
    return (window.seen >> behind) & 1u ? Verdict::DUPLICATE : Verdict::NEW;
}

RecordFilter::Verdict RecordFilter::check(uint16_t position, uint32_t stream, uint16_t sequence) const {
    if (position >= multiclient::kPopulationLimit || !stream) return Verdict::STALE;
    if (current_[position].stream == stream) return judge(current_[position], passed_[position], sequence);
    if (previous_[position].stream == stream) return judge(previous_[position], passed_[position], sequence);
    return Verdict::NEW;  // A stream the Gateway has not accepted from, or one older than two.
}

void RecordFilter::accept(uint16_t position, uint32_t stream, uint16_t sequence) {
    if (position >= multiclient::kPopulationLimit || !stream) return;
    Window* window = current_[position].stream == stream ? &current_[position] :
        previous_[position].stream == stream ? &previous_[position] : nullptr;
    if (!window) {
        // A new stream: the Client restarted. Keep the old one for its retries.
        previous_[position] = current_[position];
        current_[position] = Window{stream, sequence, 1u};
        return;
    }
    auto& passed = passed_[position];
    if (uint16_t(window->highest - sequence) >= kRecordWindow && uint16_t(sequence - window->highest) >= 0x8000) {
        // Backfill past the window, such as the records that waited through an outage.
        if (passed.stream != stream) passed = Window{stream, sequence, 1u};
        window = &passed;
    }
    const uint16_t behind = uint16_t(window->highest - sequence);
    if (behind < kRecordWindow) {
        window->seen |= uint64_t{1} << behind;
        return;
    }
    const uint16_t ahead = uint16_t(sequence - window->highest);
    if (ahead >= 0x8000) return;
    if (ahead >= kRecordWindow && window != &passed) passed = *window;
    window->seen = ahead < kRecordWindow ? (window->seen << ahead) | 1u : 1u;
    window->highest = sequence;
}

void RecordFilter::clear() {
    for (auto& w : current_) w = Window{};
    for (auto& w : previous_) w = Window{};
    for (auto& w : passed_) w = Window{};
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
        case SinkResult::REFUSED:
            break;
    }
    ++counters_.refused;
    return SinkResult::REFUSED;
}
}  // namespace adaptive_lora
