// SPDX-License-Identifier: GPL-3.0-only
#include "beacon_frame.h"
#include "span_schedule.h"

namespace adaptive_lora::beacon_frame {
static_assert(beaconBytes(0, 0, 0) == 115);
static_assert(beaconBytes(32, 32, 6) == 237);
static_assert(!fits(32, 32, 7));
static_assert(calendarUs(beaconAir(1, 1, 1), slotUs({0, phy::maxDataSf, 64})) <= kAdaptivePeriodUs);
static_assert(kDataSlotGuardUs <= kSlotGuardUs);
}  // namespace adaptive_lora::beacon_frame

namespace adaptive_lora::beacon_frame::v9 {
namespace {
static_assert(kFrameUs == span_schedule::kFrameUs && kMaxFrames == span_schedule::kMaxFrames);
static_assert(kMinFrames == span_schedule::kMinFrames && kMaxSlots == span_schedule::kSlots);
static_assert(kMaxEntries == span_schedule::kEntries);
static_assert(kMaxFrameSlots == span_schedule::kFrameSlots && kMaxOpen == span_schedule::kOpenAcks && kMaxEchoes == span_schedule::kEchoes);
static_assert(kClockGuardUs == span_schedule::kClockGuardUs && kReservedOpen == span_schedule::kReserved);
static_assert(reservedSlotUs(64) == span_schedule::reservedSlotUs(64));
static_assert(beaconBytes(10, 4, 32, 128, 31, 0) == span_schedule::beaconBytes(span_schedule::tableBits(10, 4), 32, {128, 31, 0}));
static_assert(fits(1, 1, kMaxFrames, kMaxSlots, kMaxOpen, 1), "Any feedback leaves room for a slot");

class BitWriter {
public:
    explicit BitWriter(uint8_t* bytes) : bytes_(bytes) {}
    void put(unsigned value, unsigned width) {
        while (width) {
            --width;
            if ((value >> width) & 1u) bytes_[at_ / 8] |= uint8_t(0x80u >> (at_ % 8));
            ++at_;
        }
    }
    size_t byteEnd() const { return (at_ + 7) / 8; }

private:
    uint8_t* bytes_;
    size_t at_ = 0;
};

class BitReader {
public:
    BitReader(const uint8_t* bytes, size_t size) : bytes_(bytes), bits_(8 * size) {}
    unsigned get(unsigned width) {
        if (width > bits_ - at_) {
            short_ = true;
            return 0;
        }
        unsigned value = 0;
        while (width--) {
            value = 2 * value + ((bytes_[at_ / 8] >> (7 - at_ % 8)) & 1u);
            ++at_;
        }
        return value;
    }
    unsigned unary(unsigned limit) {
        unsigned count = 0;
        while (get(1)) {
            if (count == limit) {
                short_ = true;
                break;
            }
            ++count;
        }
        return count;
    }
    bool padding() {
        const auto value = get(unsigned((8 - at_ % 8) % 8));
        return !short_ && value == 0 && at_ == bits_;
    }

private:
    const uint8_t* bytes_;
    size_t bits_, at_ = 0;
    bool short_ = false;
};

bool markPosition(uint64_t* seen, uint8_t position) {
    const auto bit = uint64_t{1} << (position % 64);
    auto& word = seen[position / 64];
    if (word & bit) return false;
    word |= bit;
    return true;
}

// Calls use(frame, entry) for each slot in its order. frame counts from 0.
template <class Use>
void forEachSlot(const Beacon& beacon, unsigned frames, Use use) {
    unsigned end = 0;
    uint8_t offset[kMaxEntries];
    for (unsigned f = 0; f < frames; ++f) {
        for (const auto first = end; end < first + beacon.count[f]; ++end) offset[end] = uint8_t(f);
        for (unsigned i = 0; i < end; ++i)
            if (span_schedule::hasSlot(offset[i], beacon.every[i], uint8_t(f))) use(f, i);
    }
}
}  // namespace

bool valid(const Beacon& beacon) {
    if (!v9::fits(beacon.n, v9::repeats(beacon), beacon.frames, beacon.m, beacon.o, beacon.e) ||
        beacon.ceiling < 1 || beacon.ceiling > 64 || beacon.ackBack == 1 ||
        (!beacon.ackBack && (beacon.m || beacon.o)) || !beacon.bitmap.below(beacon.m)) return false;
    unsigned end = 0;
    for (unsigned f = 0; f < beacon.frames; ++f) {
        if (end + beacon.count[f] > beacon.n) return false;
        for (const auto first = end; end < first + beacon.count[f]; ++end) {
            const auto& entry = beacon.entries[end];
            if (!validEntry(entry) || entry.ceiling != beacon.ceiling || f + beacon.every[end] >= beacon.frames) return false;
        }
    }
    if (end != beacon.n) return false;
    // A Client has at most one slot in a frame.
    unsigned slots = 0, inFrame = 0, last = 0;
    bool once = true;
    uint64_t used[2]{};
    forEachSlot(beacon, beacon.frames, [&](unsigned f, unsigned i) {
        if (f != last) used[0] = used[1] = inFrame = 0;
        last = f;
        ++slots;
        once = markPosition(used, beacon.entries[i].position) && ++inFrame <= kMaxFrameSlots && once;
    });
    if (!once || slots > kMaxSlots) return false;
    uint64_t seen[2]{};
    for (unsigned j = 0; j < beacon.o; ++j) {
        const auto& ack = beacon.open[j];
        if (ack.position >= kPopulationLimit || ack.frame >= kMaxFrames || ack.frame >= beacon.ackBack) return false;
        if (j && ack.frame < beacon.open[j - 1].frame) return false;
        if (j && ack.frame != beacon.open[j - 1].frame) seen[0] = seen[1] = 0;
        if (!markPosition(seen, ack.position)) return false;
    }
    uint8_t echoed[kMaxEchoes]{};
    for (unsigned j = 0; j < beacon.e; ++j) {
        const unsigned index = beacon.echoes[j].slot;
        if (index < kMaxSlots) {
            if (!beacon.bitmap.has(index)) return false;
        } else if (index - kMaxSlots >= beacon.o) return false;
        if (std::find(echoed, echoed + j, uint8_t(index)) != echoed + j) return false;
        echoed[j] = uint8_t(index);
    }
    return true;
}

unsigned slotCount(const Beacon& beacon) {
    unsigned slots = 0;
    forEachSlot(beacon, beacon.frames, [&](unsigned, unsigned) { ++slots; });
    return slots;
}

FrameSlots frameSlots(const Beacon& beacon, uint8_t offset) {
    FrameSlots result;
    result.firstUs = kVerifyGapUs + (offset ? 0 : v9::beaconAir(beacon));
    auto end = result.firstUs;
    forEachSlot(beacon, offset + 1u, [&](unsigned f, unsigned i) {
        if (f < offset) ++result.first;
        else {
            end += spanSlotUs(beacon.entries[i]);
            result.entries[result.count++] = uint8_t(i);
        }
    });
    const auto length = openSlotUs(beacon.ceiling);
    const auto reserved = kReservedOpen * reservedSlotUs(beacon.ceiling);
    result.firstOpenUs = kOpenEndUs;
    if (end + reserved <= kOpenEndUs) {
        const auto regular = std::min<uint32_t>(kMaxFrameSlots - kReservedOpen, (kOpenEndUs - end - reserved) / length);
        result.open = uint8_t(regular + kReservedOpen);
        result.firstOpenUs -= reserved + regular * length;
    }
    return result;
}

bool validCalendar(const Beacon& beacon) {
    if (!v9::valid(beacon)) return false;
    // The table part of each frame must leave room for the reserved slots.
    uint32_t used[kMaxFrames]{v9::beaconAir(beacon)};
    forEachSlot(beacon, beacon.frames, [&](unsigned f, unsigned i) { used[f] += spanSlotUs(beacon.entries[i]); });
    const auto most = *std::max_element(used, used + beacon.frames);
    return kVerifyGapUs + most + kReservedOpen * reservedSlotUs(beacon.ceiling) <= kOpenEndUs;
}

size_t encode(const Beacon& beacon, uint8_t* out, size_t capacity) {
    if (!out || !v9::validCalendar(beacon)) return 0;
    const bool repeated = v9::repeats(beacon);
    const auto size = v9::bodyBytes(beacon.n, v9::repeats(beacon), beacon.frames, beacon.m, beacon.o, beacon.e);
    if (capacity < size) return 0;
    std::fill(out, out + size, 0);
    BitWriter bits(out);
    bits.put(beacon.n, 7);
    bits.put(beacon.frames - 1, 5);
    bits.put(beacon.ceiling - 1, 6);
    bits.put(beacon.ackBack, 8);
    bits.put(beacon.m, 8);
    bits.put(beacon.o, 5);
    bits.put(beacon.e, 3);
    bits.put(repeated, 1);
    for (unsigned i = 0; i < beacon.n; ++i) {
        bits.put(beacon.entries[i].position, 7);
        bits.put(beacon.entries[i].sf - kBaseSf, 2);
        if (repeated) bits.put(beacon.every[i] > 0, 1);
        if (beacon.every[i]) bits.put(beacon.every[i] - 1u, 5);
    }
    for (unsigned f = 0; f < beacon.frames; ++f) {
        for (unsigned i = 0; i < beacon.count[f]; ++i) bits.put(1, 1);
        bits.put(0, 1);
    }
    for (unsigned i = 0; i < beacon.m; ++i) bits.put(beacon.bitmap.has(i), 1);
    for (unsigned i = 0; i < beacon.o; ++i) bits.put(beacon.open[i].position, 7);
    if (beacon.o) {
        unsigned i = 0;
        for (unsigned f = 0; f < kMaxFrames; ++f) {
            while (i < beacon.o && beacon.open[i].frame == f) {
                bits.put(1, 1);
                ++i;
            }
            bits.put(0, 1);
        }
    }
    auto at = bits.byteEnd();
    for (unsigned i = 0; i < beacon.e; ++i) {
        out[at++] = beacon.echoes[i].slot;
        for (const auto byte : beacon.echoes[i].tag) out[at++] = byte;
    }
    return at;
}

bool decode(const uint8_t* in, size_t size, Beacon& beacon) {
    constexpr unsigned kHeaderBits = 43;
    if (!in || 8 * size < kHeaderBits || size > kRadioPacketLimit - kBeaconOverhead) return false;
    Beacon body;
    BitReader header(in, size);
    body.n = uint8_t(header.get(7));
    body.frames = uint8_t(header.get(5) + 1);
    body.ceiling = uint8_t(header.get(6) + 1);
    body.ackBack = uint8_t(header.get(8));
    body.m = uint8_t(header.get(8));
    body.o = uint8_t(header.get(5));
    body.e = uint8_t(header.get(3));
    const bool repeated = header.get(1);
    const auto echoes = unsigned(body.e) * (1 + kTagEchoBytes);
    if (!v9::fits(body.n, 0, body.frames, body.m, body.o, body.e) || size <= echoes) return false;
    const auto end = size - echoes;
    BitReader bits(in, end);
    bits.get(kHeaderBits);
    for (unsigned i = 0; i < body.n; ++i) {
        const auto position = uint8_t(bits.get(7));
        const auto sf = uint8_t(kBaseSf + bits.get(2));
        body.entries[i] = {position, sf, body.ceiling};
        if (repeated && bits.get(1)) body.every[i] = uint8_t(bits.get(5) + 1);
    }
    if (repeated != (v9::repeats(body) > 0) ||
        size != v9::bodyBytes(body.n, v9::repeats(body), body.frames, body.m, body.o, body.e)) return false;
    unsigned remaining = body.n;
    for (unsigned f = 0; f < body.frames; ++f) {
        body.count[f] = uint8_t(bits.unary(std::min<unsigned>(remaining, kMaxFrameSlots)));
        remaining -= body.count[f];
    }
    if (remaining) return false;
    for (unsigned i = 0; i < body.m; ++i)
        if (bits.get(1)) body.bitmap.set(i);
    for (unsigned i = 0; i < body.o; ++i) body.open[i].position = uint8_t(bits.get(7));
    if (body.o) {
        unsigned i = 0;
        for (unsigned f = 0; f < kMaxFrames; ++f) {
            const auto count = bits.unary(body.o - i);
            for (unsigned j = 0; j < count; ++j) body.open[i++].frame = uint8_t(f);
        }
        if (i != body.o) return false;
    }
    if (!bits.padding()) return false;
    auto at = end;
    for (unsigned i = 0; i < body.e; ++i) {
        body.echoes[i].slot = in[at++];
        for (auto& byte : body.echoes[i].tag) byte = in[at++];
    }
    if (!v9::validCalendar(body)) return false;
    beacon = body;
    return true;
}
}  // namespace adaptive_lora::beacon_frame::v9
