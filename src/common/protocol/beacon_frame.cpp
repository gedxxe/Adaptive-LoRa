// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#include "beacon_frame.h"
#include "span_schedule.h"

namespace adaptive_lora::beacon_frame {
static_assert(beaconBytes(0, 0, 0) == 115);
static_assert(beaconBytes(32, 32, 6) == 237);
static_assert(!fits(32, 32, 7));
static_assert(calendarUs(beaconAir(1, 1, 1), slotUs({0, phy::maxDataSf, 64})) <= kAdaptivePeriodUs);
static_assert(kDataSlotGuardUs <= kSlotGuardUs);
}  // namespace adaptive_lora::beacon_frame

namespace adaptive_lora::beacon_frame::v10 {
namespace {
static_assert(kFrameUs == span_schedule::kFrameUs && kMaxFrames == span_schedule::kMaxFrames);
static_assert(kMinFrames == span_schedule::kMinFrames && kPlainSlots == span_schedule::kSlots && kMaxSlots == span_schedule::kGroupSlots);
static_assert(kMaxEntries == span_schedule::kEntries);
static_assert(kMaxFrameSlots == span_schedule::kFrameSlots && kMaxOpen == span_schedule::kOpenAcks && kMaxEchoes == span_schedule::kEchoes);
static_assert(kClockGuardUs == span_schedule::kClockGuardUs && kReservedOpen == span_schedule::kReserved);
static_assert(reservedSlotUs(64) == span_schedule::reservedSlotUs(64));
static_assert(tableSlotUs({0, 9, 32}, 5) == span_schedule::spanSlotUs({0, 9, 32}, 5, true) && tableGuardUs(kMaxFrames - 1) == kClockGuardUs);
static_assert(kRescueFromUs == span_schedule::kStaleUs);
static_assert(beaconBytes(10, 4, 32, 128, 31, 0) == span_schedule::beaconBytes(span_schedule::tableBits(10, 4), 32, {128, 31, 0}));
static_assert(fits(1, 1, kMaxFrames, kMaxSlots, kMaxOpen, 1), "Any feedback leaves room for a slot");

constexpr unsigned kListMark = kMaxEntries + 1;  // From here on the first field announces a list beside n - 65 entries.
static_assert(kListMark + kListEntries < 128);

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

// Calls use(frame, slot) for each table slot of the first frames, in their order: in each frame the entries, then the list.
template <class Use>
void forEachSlot(const Beacon& beacon, unsigned frames, Use use) {
    namespace ss = span_schedule;
    unsigned end = 0, slots = 0;
    uint8_t offset[kMaxEntries];
    const bool turns = beacon.list.form == List::TURNS;
    if (turns) for (unsigned f = 0, i = 0; f < beacon.frames; ++f)
        for (const auto next = i + beacon.count[f]; i < next; ++i) slots += 1 + (beacon.every[i] ? (beacon.frames - 1u - f) / beacon.every[i] : 0);
    const auto entries = [&](uint8_t f) {
        ss::Load load{};
        for (const auto first = end; end < first + beacon.count[f]; ++end) offset[end] = f;
        for (unsigned i = 0; i < end; ++i) {
            if (!ss::hasSlot(offset[i], beacon.every[i], f)) continue;
            const auto& entry = beacon.entries[i];
            load.us += tableSlotUs(entry, f);
            ++load.slots;
            if (f < frames) use(f, TableSlot{entry.position, entry.sf, uint8_t(i)});
        }
        return load;
    };
    if (turns) {
        ss::takeTurns(beacon.list, beacon.frames, slots, v10::beaconAir(beacon), beacon.ceiling, beacon.rest.frames, ss::kAhead, true, entries,
                      [&](uint8_t p, uint8_t f) { if (f < frames) use(f, TableSlot{p, beacon.list.sf[p]}); });
        return;
    }
    for (unsigned f = 0; f < frames; ++f) {
        entries(uint8_t(f));
        if (beacon.list.form != List::FIRST) continue;
        for (unsigned p = 0; p < 8u * beacon.list.bytes; ++p)
            if (beacon.list.member(uint8_t(p)) && f >= beacon.list.first[p] && (f - beacon.list.first[p]) % beacon.list.cycle == 0)
                use(f, TableSlot{uint8_t(p), beacon.list.sf[p]});
    }
}

bool validList(const Beacon& beacon) {
    const auto& list = beacon.list;
    if (list.form == List::NONE) return true;
    if (list.form > List::TURNS || !list.bytes || 8 * list.bytes > kPopulationLimit || !list.members()) return false;
    if (list.form == List::FIRST ? list.cycle < 2 || list.cycle > kMaxFrames :
        list.least < 1 || list.least > kMaxFrames || list.start >= 8 * list.bytes || list.round > 7 ||
        !list.rounds || list.rounds > 8 || (list.rounds & (list.rounds - 1))) return false;
    for (unsigned p = 0; p < kPopulationLimit; ++p) {
        const bool slow = list.has(list.slow, uint8_t(p));
        if (!list.member(uint8_t(p))) {
            if (slow) return false;
            continue;
        }
        if (p >= 8u * list.bytes || list.sf[p] < kBaseSf || list.sf[p] > phy::maxDataSf) return false;
        if (list.form == List::FIRST ? slow || list.first[p] >= list.cycle || list.first[p] >= beacon.frames
                                     : slow && list.rounds == 1) return false;
    }
    // Turns are only for Clients without an entry.
    if (list.form == List::TURNS)
        for (unsigned i = 0; i < beacon.n; ++i) if (list.member(beacon.entries[i].position)) return false;
    return true;
}
}  // namespace

bool valid(const Beacon& beacon) {
    if (!v10::fits(beacon.n, v10::repeats(beacon), beacon.frames, beacon.m, beacon.o, beacon.e, beacon.list.bits()) ||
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
    if (end != beacon.n || !validList(beacon)) return false;
    // A Client has at most one slot in a frame.
    unsigned slots = 0, inFrame = 0, last = 0;
    bool once = true;
    uint64_t used[2]{};
    forEachSlot(beacon, beacon.frames, [&](unsigned f, const TableSlot& slot) {
        if (f != last) used[0] = used[1] = inFrame = 0;
        last = f;
        ++slots;
        once = markPosition(used, slot.position) && ++inFrame <= kMaxFrameSlots && once;
    });
    if (!once || slots > (beacon.list.form == List::NONE ? kPlainSlots : kMaxSlots)) return false;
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
    forEachSlot(beacon, beacon.frames, [&](unsigned, const TableSlot&) { ++slots; });
    return slots;
}

int lastSlotFrame(const Beacon& beacon, uint16_t position) {
    int last = -1;
    forEachSlot(beacon, beacon.frames, [&](unsigned f, const TableSlot& slot) { if (slot.position == position) last = int(f); });
    return last;
}

FrameSlots frameSlots(const Beacon& beacon, uint8_t offset) {
    FrameSlots result;
    result.firstUs = kVerifyGapUs + (offset ? 0 : v10::beaconAir(beacon));
    auto end = result.firstUs;
    forEachSlot(beacon, offset + 1u, [&](unsigned f, const TableSlot& slot) {
        if (f < offset) ++result.first;
        else {
            end += tableSlotUs({slot.position, slot.sf, beacon.ceiling}, offset);
            result.slots[result.count++] = slot;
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
    if (!v10::valid(beacon)) return false;
    // The table part of each frame must leave room for the reserved slots.
    uint32_t used[kMaxFrames]{v10::beaconAir(beacon)};
    forEachSlot(beacon, beacon.frames, [&](unsigned f, const TableSlot& slot) { used[f] += tableSlotUs({slot.position, slot.sf, beacon.ceiling}, uint8_t(f)); });
    const auto most = *std::max_element(used, used + beacon.frames);
    return kVerifyGapUs + most + kReservedOpen * reservedSlotUs(beacon.ceiling) <= kOpenEndUs;
}

size_t encode(const Beacon& beacon, uint8_t* out, size_t capacity) {
    if (!out || !v10::validCalendar(beacon)) return 0;
    const bool repeated = v10::repeats(beacon);
    const auto size = v10::bodyBytes(beacon.n, v10::repeats(beacon), beacon.frames, beacon.m, beacon.o, beacon.e, beacon.list.bits());
    if (capacity < size) return 0;
    std::fill(out, out + size, 0);
    BitWriter bits(out);
    const auto& list = beacon.list;
    bits.put(list.form == List::NONE ? beacon.n : kListMark + beacon.n, 7);
    bits.put(beacon.frames - 1, 5);
    bits.put(beacon.ceiling - 1, 6);
    bits.put(beacon.ackBack, 8);
    bits.put(beacon.m, 8);
    bits.put(beacon.o, 5);
    bits.put(beacon.e, 3);
    bits.put(repeated, 1);
    bits.put(beacon.rescue.often, 1);
    bits.put(beacon.rescue.shift, 2);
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
    if (list.form != List::NONE) {
        const bool turns = list.form == List::TURNS;
        bits.put(list.form, 2);
        bits.put((turns ? list.least : list.cycle) - 1u, 5);
        bits.put(list.bytes, 5);
        for (unsigned p = 0; p < 8u * list.bytes; ++p) bits.put(list.member(uint8_t(p)), 1);
        if (turns) {
            bits.put(List::width(list.rounds), 2);
            bits.put(list.start, 7);
            bits.put(list.round, 3);
        }
        for (unsigned p = 0; p < 8u * list.bytes; ++p) {
            if (!list.member(uint8_t(p))) continue;
            bits.put(list.sf[p] - kBaseSf, 2);
            if (!turns) bits.put(list.first[p], List::width(list.cycle));
            else if (list.rounds > 1) bits.put(list.has(list.slow, uint8_t(p)), 1);
        }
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

bool decode(const uint8_t* in, size_t size, Beacon& beacon, const Rest& rest) {
    if (!in || 8 * size < kHeaderBits || size > kRadioPacketLimit - kBeaconOverhead) return false;
    Beacon body;
    BitReader header(in, size);
    body.rest = rest;
    body.n = uint8_t(header.get(7));
    const bool listed = body.n >= kListMark;
    if (listed) body.n = uint8_t(body.n - kListMark);
    body.frames = uint8_t(header.get(5) + 1);
    body.ceiling = uint8_t(header.get(6) + 1);
    body.ackBack = uint8_t(header.get(8));
    body.m = uint8_t(header.get(8));
    body.o = uint8_t(header.get(5));
    body.e = uint8_t(header.get(3));
    const bool repeated = header.get(1);
    body.rescue.often = header.get(1);
    body.rescue.shift = uint8_t(header.get(2));
    const auto echoes = unsigned(body.e) * (1 + kTagEchoBytes);
    if (!v10::fits(body.n, 0, body.frames, body.m, body.o, body.e, listed) || size <= echoes) return false;
    const auto end = size - echoes;
    BitReader bits(in, end);
    bits.get(kHeaderBits);
    for (unsigned i = 0; i < body.n; ++i) {
        const auto position = uint8_t(bits.get(7));
        const auto sf = uint8_t(kBaseSf + bits.get(2));
        body.entries[i] = {position, sf, body.ceiling};
        if (repeated && bits.get(1)) body.every[i] = uint8_t(bits.get(5) + 1);
    }
    if (repeated != (v10::repeats(body) > 0)) return false;
    unsigned remaining = body.n;
    for (unsigned f = 0; f < body.frames; ++f) {
        body.count[f] = uint8_t(bits.unary(std::min<unsigned>(remaining, kMaxFrameSlots)));
        remaining -= body.count[f];
    }
    if (remaining) return false;
    if (listed) {
        auto& list = body.list;
        list.form = uint8_t(bits.get(2));
        const bool turns = list.form == List::TURNS;
        if (!turns && list.form != List::FIRST) return false;
        (turns ? list.least : list.cycle) = uint8_t(bits.get(5) + 1);
        list.bytes = uint8_t(bits.get(5));
        if (!list.bytes || 8 * list.bytes > kPopulationLimit) return false;
        for (unsigned p = 0; p < 8u * list.bytes; ++p) if (bits.get(1)) list.set(list.in, uint8_t(p));
        if (turns) {
            list.rounds = uint8_t(1u << bits.get(2));
            list.start = uint8_t(bits.get(7));
            list.round = uint8_t(bits.get(3));
        }
        for (unsigned p = 0; p < 8u * list.bytes; ++p) {
            if (!list.member(uint8_t(p))) continue;
            list.sf[p] = uint8_t(kBaseSf + bits.get(2));
            if (!turns) list.first[p] = uint8_t(bits.get(List::width(list.cycle)));
            else if (list.rounds > 1 && bits.get(1)) list.set(list.slow, uint8_t(p));
        }
    }
    if (size != v10::bodyBytes(body.n, v10::repeats(body), body.frames, body.m, body.o, body.e, body.list.bits())) return false;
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
    if (!v10::validCalendar(body)) return false;
    beacon = body;
    return true;
}
}  // namespace adaptive_lora::beacon_frame::v10
