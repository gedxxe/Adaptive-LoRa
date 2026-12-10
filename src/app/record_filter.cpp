// SPDX-License-Identifier: GPL-3.0-only
#include "record_filter.h"

namespace adaptive_lora {
RecordFilter::Verdict RecordFilter::judge(const Window& window, uint16_t sequence) {
    // Serial-number order: a difference in [1, 32767] is newer.
    const auto ahead = static_cast<int16_t>(uint16_t(sequence - window.highest));
    if (ahead > 0) return Verdict::NEW;
    const unsigned behind = unsigned(-int(ahead));
    if (behind >= kRecordWindow) return Verdict::STALE;
    return (window.seen >> behind) & 1u ? Verdict::DUPLICATE : Verdict::NEW;
}

RecordFilter::Verdict RecordFilter::check(uint16_t position, uint32_t stream, uint16_t sequence) const {
    if (position >= multiclient::kPopulationLimit || !stream) return Verdict::STALE;
    if (current_[position].stream == stream) return judge(current_[position], sequence);
    if (previous_[position].stream == stream) return judge(previous_[position], sequence);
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
    const auto ahead = static_cast<int16_t>(uint16_t(sequence - window->highest));
    if (ahead > 0) {
        window->seen = unsigned(ahead) >= kRecordWindow ? 0 : window->seen << unsigned(ahead);
        window->seen |= 1u;
        window->highest = sequence;
    } else if (unsigned(-int(ahead)) < kRecordWindow) {
        window->seen |= 1u << unsigned(-int(ahead));
    }
}

void RecordFilter::clear() {
    for (auto& w : current_) w = Window{};
    for (auto& w : previous_) w = Window{};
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
