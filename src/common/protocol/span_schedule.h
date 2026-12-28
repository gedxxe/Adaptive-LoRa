// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "demand_schedule.h"
#include <iterator>

// Wire v9: one Beacon gives the slots of a span, the frames until the next Beacon. A frame is 7.5 s and a
// span has 2 to 32 of them. An entry of the table gives one slot, or a slot in every k-th frame until the span
// ends, so a Client with a known period costs one entry for all its samples. The Gateway takes the table with the
// most slots for the square of its span, unless one of at most 8 frames serves every known sample. The firmware
// and the experiment engine compile this file (docs/research/README.md#5-adaptive-schedule).
namespace adaptive_lora::span_schedule {
namespace ds = demand_schedule;
namespace bf = beacon_frame;

constexpr uint32_t kFrameUs = 7500000;
constexpr uint8_t kMinFrames = 2;    // At most one Beacon in 15 s.
constexpr uint8_t kMaxFrames = 32;   // Longest span, 240 s.
constexpr uint8_t kEveryLength = 16; // Longer spans have an even number of frames. That halves the search.
constexpr uint8_t kShortSpan = 8;    // Up to one minute a table that serves every known sample is always taken.
constexpr uint8_t kEntries = 64;     // Table entries of one Beacon.
constexpr uint8_t kSlots = 128;      // Table slots of one span, with the repeats.
constexpr uint8_t kFrameSlots = 32;  // Table slots of one frame.
constexpr uint8_t kReserved = 2;     // Open slots at the end of each frame that the table never takes.
constexpr uint8_t kOpenAcks = 31;    // Open receptions that one Beacon acknowledges.
constexpr uint8_t kEchoes = 6;
constexpr uint16_t kWaitBeacons = 16;  // A Client that waited longer comes before all others.

// A table slot is at most 240 s after its Beacon. Each slot has room for the assumed clock error over that time in
// both directions.
constexpr uint64_t kAnchorUs = uint64_t(kMaxFrames) * kFrameUs;
constexpr uint32_t kClockGuardUs = uint32_t(2 * kAnchorUs * multiclient::kClockDriftPpm / 1000000);
constexpr uint32_t spanSlotUs(const bf::Entry& entry) { return bf::slotUs(entry) + kClockGuardUs; }
constexpr uint32_t openSlotUs(uint8_t ceiling) { return spanSlotUs({0, multiclient::kControlSf, ceiling}); }
// A Client that missed the Beacon counts from an older one, which it heard up to 480 s ago. Each of the two started up
// to one launch window after its grid time. The reserved slots have that room in both directions.
constexpr uint64_t kStaleUs = 2 * kAnchorUs;
constexpr uint32_t reservedSlotUs(uint8_t ceiling) {
    return openSlotUs(ceiling) + kClockGuardUs + 2 * bf::kBeaconLaunchUs;
}

struct Feedback {
    uint8_t slots = 0, open = 0, echoes = 0;  // Slots of the last table, open receptions, tag echoes.
    uint16_t extra = 0;                       // Bits of the lease prototype.
};

// Bits: n 7, frames 5, ceiling 6, ackBack 8, slots of the last table 8, open receptions 5, echoes 3, repeats 1. An entry
// has 9 (position 7, SF 2). A table with repeats has one more for each entry and 5 for each distance of a repeat. A list
// has a one for each entry and a zero for each end of a frame. The feedback has one for each slot of the last table, and
// for each open reception its position 7 and a list of the same kind.
constexpr unsigned tableBits(unsigned n, unsigned repeats) { return 10 * n + (repeats ? n + 5 * repeats : 0); }
constexpr size_t beaconBytes(unsigned bits, unsigned frames, Feedback back) {
    const unsigned open = back.open ? 8 * back.open + kMaxFrames : 0;
    return bf::kBeaconOverhead + (43 + frames + bits + back.slots + open + back.extra + 7) / 8 + (1 + bf::kTagEchoBytes) * back.echoes;
}
constexpr uint32_t beaconAir(unsigned bits, unsigned frames, Feedback back) {
    return multiclient::airAtSf(beaconBytes(bits, frames, back), multiclient::kControlSf);
}

// Echoes take the place of table slots. While a Client has waited too long, one Beacon carries at most one,
// so that the table has room for these Clients.
inline uint8_t echoLimit(const ds::Client* clients, uint16_t count, uint16_t turn) {
    for (uint16_t p = 0; p < count; ++p) if (uint16_t(turn - clients[p].lastTurn) > kWaitBeacons) return 1;
    return kEchoes;
}

// A span has room for the slots of a longer SF when the table holds every sample due, or when the
// Gateway limit makes the span longer than the minimum. A lost answer then costs more than airtime.
constexpr bool timeIsFree(bool complete, uint8_t frames) { return complete || frames > kMinFrames; }
// Answers lower the thresholds by at most 1 dB. In a span of minutes a loss waits for the next Beacon.
constexpr demand_schedule::LinkParams linkParams() {
    demand_schedule::LinkParams p;
    p.minBias = -1;
    return p;
}
constexpr auto kLink = linkParams();

struct Slot {
    uint8_t position = 0, sf = multiclient::kBaseSf, offset = 0;
    uint8_t every = 0;   // Frames from one slot of this entry to the next. 0: only one slot.
    bool spare = false;  // For waiting older records. An empty answer says nothing about the link.
};
struct Table {
    Slot entries[kEntries]{};
    uint8_t n = 0, repeats = 0, frames = 0, slots = 0;  // Entries, those with repeats, frames of the span, all slots.
    uint8_t freeN = 0, freeRepeats = 0;  // Model oracle only: entries that cost nothing on the wire.
    unsigned bits() const { return tableBits(n - freeN, repeats - freeRepeats); }
    uint32_t holeUs = 0;    // Time of the leased places in each frame.
    bool complete = false;  // Each Client that is known to need a slot got one in time.
};
constexpr bool hasSlot(uint8_t offset, uint8_t every, uint8_t frame) {
    return frame == offset || (every && frame > offset && (frame - offset) % every == 0);
}
// The slots in their order: frame by frame, in each frame in the order of the entries.
template <class Use>
void forEachSlot(const Table& table, Use use) {
    for (uint8_t f = 0; f < table.frames; ++f)
        for (uint8_t i = 0; i < table.n; ++i)
            if (hasSlot(table.entries[i].offset, table.entries[i].every, f)) use(table.entries[i], f);
}
enum class Order : uint8_t { INDEX, REQUEST };  // REQUEST is a reference: known samples by time, then the others in turn.
// Leases that hold in the next span (prototype of the model, no firmware sends it).
struct Standing {
    static constexpr int16_t kNone = 1000;
    // The leased places of a frame start at startUs. The longest part of the span, from the largest of usedUs, stays free of
    // other slots in all its frames. A slot that does not end before it starts after it.
    uint32_t startUs = 0, usedUs[kMaxFrames]{};
    static constexpr uint32_t clear(uint32_t at, uint32_t length, uint32_t from, uint32_t hole) {
        return hole && at + bf::kBeaconLaunchUs + length > from && at < from + hole ? from + hole : at;
    }
    uint32_t uses[multiclient::kPopulationLimit]{};  // Bit f: a leased place of this Client in frame f.
    bool active[multiclient::kPopulationLimit]{};
    int16_t need[multiclient::kPopulationLimit]{};   // One more slot is wanted from this frame on, kNone if not,
    int16_t until[multiclient::kPopulationLimit]{};  // and up to this one.
    int16_t sooner[multiclient::kPopulationLimit]{};  // The next sample is ready in this frame, before the leased place.
};
struct Rules {
    uint8_t minFrames = kMinFrames, maxFrames = kMaxFrames;
    Order order = Order::INDEX;
    bool repeat = true;
    const Standing* standing = nullptr;
    bool freeKnown = false;  // Oracle of the model: an entry for an announced sample costs no bits.
};

// Beside ds::Client the Gateway knows sent, the frame of the last DATA of each Client or 0. The functions:
// sf(p) SF of the next DATA, rest(sf) frames between two DATA of one Client by its own transmit-time limit,
// backlog(p) older records wait, gap(air) frames from a Beacon of this airtime to the next one by the limit of the Gateway.
template <class Sf, class Rest, class Backlog, class Gap>
class Builder {
public:
    Builder(const ds::Client* clients, const uint32_t* sent, uint16_t count, uint8_t ceiling, bool useHint,
            Sf sf, Rest rest, Backlog backlog, Gap gap, Rules rules = {})
        : clients_(clients), sent_(sent), count_(count), ceiling_(ceiling), useHint_(useHint), sf_(sf), rest_(rest),
          backlog_(backlog), gap_(gap), rules_(rules) {}

    void build(Table& table, uint32_t frame, uint16_t turn, Feedback back) {
        table = Table();
        frame_ = frame;
        turn_ = turn;
        for (uint16_t p = 0; p < count_; ++p) dataSf_[p] = sf_(uint8_t(p));
        for (uint8_t sf = phy::dataSf; sf <= phy::maxDataSf; ++sf) {
            spacing_[sf - phy::dataSf] = std::max<uint32_t>(1, rest_(sf));
            length_[sf - phy::dataSf] = spanSlotUs({0, sf, ceiling_});
        }
        // With n slots in the F frames to the next Beacon a Client waits in proportion to F / n for a slot, and a loss
        // costs in proportion to F. So the table with the largest n / F^2 is taken. A table that serves every known sample
        // ends the search, because a longer one adds only slots for later samples. Within kShortSpan it also wins: a
        // shorter table that leaves samples out has more Beacons and less time for DATA, and its queue would grow.
        struct Choice {
            uint8_t frames = 0;
            bool repeat = false, pause = false;
            float value = 0;
        } best;
        const auto attempt = [&](uint8_t frames, bool repeat, bool pause) {
            repeat_ = repeat;
            if (!known(table, frames, back, pause)) return;
            const auto gap = float(std::max<uint32_t>(frames, gap_(beaconAir(table.bits(), frames, back))));
            const float value = table.slots / (gap * gap);
            if (!best.frames || value > best.value || (table.complete && frames <= kShortSpan)) best = {frames, repeat, pause, value};
        };
        for (const bool repeat : {false, true}) {
            if (repeat && (table.complete || !rules_.repeat)) break;
            for (uint8_t frames = rules_.minFrames; frames <= rules_.maxFrames && !table.complete;
                 frames = uint8_t(frames + (frames < kEveryLength || frames + 1 == rules_.maxFrames ? 1 : 2)))
                attempt(frames, repeat, false);
            // Under a strict limit a larger table with a pause after the longest span can be better.
            if (!table.complete) attempt(rules_.maxFrames, repeat, true);
        }
        repeat_ = best.repeat;
        known(table, best.frames, back, best.pause);
        others(table);
        sooner(table);
        older(table);
        if (!best.pause) probe(table);
        // By frame, equal ones in their order. std::stable_sort would take memory from the heap on the board.
        for (uint8_t i = 1; i < table.n; ++i)
            for (uint8_t k = i; k && table.entries[k].offset < table.entries[k - 1].offset; --k) std::swap(table.entries[k], table.entries[k - 1]);
    }

private:
    bool start(Table& table, uint8_t frames, Feedback back, bool pause) {
        // The Gateway limit and the packet limit leave most_ bits for the entries.
        const auto allowed = [&](unsigned bits) {
            return beaconBytes(bits, frames, back) <= kRadioPacketLimit && (pause || gap_(beaconAir(bits, frames, back)) <= frames);
        };
        for (most_ = tableBits(kEntries, kEntries); most_ >= tableBits(1, 0) && !allowed(most_);) most_ -= 8;
        if (most_ < tableBits(1, 0)) return false;
        while (most_ < tableBits(kEntries, kEntries) && allowed(most_ + 1u)) ++most_;
        table.n = table.repeats = table.slots = table.freeN = table.freeRepeats = 0;
        table.frames = frames;
        beacon_ = beaconAir(most_, frames, back);
        std::fill(std::begin(used_), std::end(used_), 0);
        std::fill(std::begin(number_), std::end(number_), 0);
        std::fill(std::begin(has_), std::end(has_), 0);
        if (rules_.standing) {
            table.holeUs = *std::max_element(rules_.standing->usedUs, rules_.standing->usedUs + frames);
            std::copy(std::begin(rules_.standing->uses), std::end(rules_.standing->uses), std::begin(has_));
        }
        return true;
    }

    bool full(const Table& table) const { return table.n == kEntries || tableBits(table.n - table.freeN + 1u, table.repeats - table.freeRepeats) > most_; }

    // The frames less than rest frames away from this one.
    static uint32_t near(uint8_t frame, uint32_t rest) {
        if (rest > kMaxFrames) return UINT32_MAX;
        const uint64_t bits = (uint64_t{1} << (2 * rest - 1)) - 1;
        return uint32_t(frame + 1u >= rest ? bits << (frame + 1u - rest) : bits >> (rest - frame - 1u));
    }

    // Start of the next slot in a frame, counted from the end of the check of the Beacon.
    uint32_t startOf(const Table& table, uint8_t g, uint32_t length) const {
        if (!table.holeUs) return used_[g];
        const auto open = (g ? 0 : beacon_) + bf::kVerifyGapUs;
        return Standing::clear(open + used_[g], length, rules_.standing->startUs, table.holeUs) - open;
    }

    // One entry: a slot in the frame offset, and with every > 0 in each every-th frame after it.
    bool put(Table& table, uint8_t offset, uint8_t p, uint8_t every = 0, bool spare = false) {
        const bool free = rules_.freeKnown && announced(p);
        if (table.n == kEntries || (!free && tableBits(table.n - table.freeN + 1u, table.repeats - table.freeRepeats + (every > 0)) > most_)) return false;
        const auto length = length_[dataSf_[p] - phy::dataSf], rest = spacing_[dataSf_[p] - phy::dataSf];
        if (sent_[p] && frame_ + offset - sent_[p] < rest) return false;
        const uint8_t step = every ? every : kMaxFrames;
        uint8_t slots = 0;
        for (uint8_t g = offset; g < table.frames; g = uint8_t(g + step), ++slots) {
            if (number_[g] == kFrameSlots || table.slots + slots == kSlots) return false;
            if (has_[p] & near(g, rest)) return false;
            if (bf::calendarUs(g ? 0 : beacon_, startOf(table, g, length) + length + kReserved * reservedSlotUs(ceiling_)) > kFrameUs) return false;
        }
        for (uint8_t g = offset; g < table.frames; g = uint8_t(g + step)) {
            used_[g] = startOf(table, g, length) + length;
            ++number_[g];
            has_[p] |= uint32_t{1} << g;
        }
        table.entries[table.n++] = {p, dataSf_[p], offset, every, spare};
        table.slots = uint8_t(table.slots + slots);
        table.repeats = uint8_t(table.repeats + (every > 0));
        table.freeN = uint8_t(table.freeN + free);
        table.freeRepeats = uint8_t(table.freeRepeats + (free && every));
        return true;
    }
    // In a table with repeats a Client whose period is known gets a slot after each of its samples.
    bool place(Table& table, uint8_t offset, uint8_t p) {
        if (repeat_ && announced(p) && !leased(p)) {
            const auto every = std::max<uint32_t>(uint32_t(std::ceil(cycle(p) - 0.1f)), spacing_[dataSf_[p] - phy::dataSf]);
            if (offset + every < table.frames && put(table, offset, p, uint8_t(every))) return true;
        }
        return put(table, offset, p);
    }
    bool placeFirst(Table& table, uint8_t p) {
        for (uint8_t f = 0; f < table.frames; ++f) if (put(table, f, p)) return true;
        return false;
    }

    // First, over all frames, the Clients that waited too long, the longest wait first, one slot each. This bounds the wait.
    // Then in each frame the silent Clients whose probe is due and the announced samples.
    bool known(Table& table, uint8_t frames, Feedback back, bool pause) {
        if (!start(table, frames, back, pause)) return false;
        bool left = false;
        uint16_t n = 0;
        for (uint16_t p = 0; p < count_; ++p) {
            const auto& c = clients_[p];
            score_[p] = priority(p, 0);
            due_[p] = score_[p].tier == 2 ? 0 : score_[p].tier < 2 && announced(p)
                ? int16_t(std::clamp<int32_t>(int32_t(c.nextDue - frame_), -kNever, kNever)) : kNever;
            if (leased(p)) due_[p] = rules_.standing->need[p];
            if (score_[p].tier == 3) order_[n++] = uint8_t(p);
        }
        sort(n);
        for (uint16_t i = 0; i < n; ++i) if (!placeFirst(table, order_[i])) left = true;
        for (uint16_t i = 0; i < table.n; ++i) served(table.entries[i], frames);
        bool late = false;
        for (uint8_t f = 0; f < frames; ++f) {
            n = 0;
            for (uint16_t p = 0; p < count_; ++p) {
                if (due_[p] > f || (leased(p) && rules_.standing->until[p] < f)) continue;
                score_[p] = priority(p, f);
                if (rules_.standing ? has_[p] & ~rules_.standing->uses[p] : has_[p]) score_[p] = {score_[p].waited, 1, std::sqrt(clients_[p].rate) * (clients_[p].delivery / 255.0f)};
                if (rules_.order == Order::REQUEST && score_[p].tier == 1) score_[p].index = float(2 * kNever - due_[p]);
                order_[n++] = uint8_t(p);
            }
            sort(n);
            const auto before = table.n;
            late = false;
            for (uint16_t i = 0; i < n; ++i) if (!place(table, f, order_[i])) late = true;
            for (auto i = before; i < table.n; ++i) served(table.entries[i], frames);
        }
        table.complete = !left && !late;
        return true;
    }
    bool leased(uint16_t p) const { return rules_.standing && rules_.standing->active[p]; }
    bool announced(uint16_t p) const { return useHint_ && clients_[p].knownDue() && !clients_[p].silent(); }

    float cycle(uint16_t p) const { return std::clamp(1 / std::max(clients_[p].rate, 1e-4f), 1.0f, float(kNever)); }

    // A Client sends its newest sample, so after a slot only a later sample needs one more. An overdue sample keeps its phase.
    void served(const Slot& slot, uint8_t frames) {
        const auto p = slot.position;
        if (!announced(p) || leased(p)) {
            due_[p] = kNever;
            return;
        }
        const long cycle = std::lround(this->cycle(p));
        const long last = slot.every ? slot.offset + (frames - 1 - slot.offset) / slot.every * slot.every : slot.offset;
        const long due = std::clamp<int32_t>(int32_t(clients_[p].nextDue - frame_), -kNever, kNever);
        due_[p] = int16_t(std::min<long>(kNever, due > last ? due : due + cycle * (1 + (last - due) / cycle)));
    }

    // The Clients without a known sample, each once, in the first frame with room.
    void others(Table& table) {
        uint16_t n = 0;
        for (uint16_t p = 0; p < count_; ++p) {
            if (has_[p] || leased(p) || (useHint_ && clients_[p].knownDue())) continue;
            score_[p] = priority(p, 0);
            if (rules_.order == Order::REQUEST && score_[p].tier == 1) score_[p].index = 1;
            if (score_[p].tier) order_[n++] = uint8_t(p);
        }
        sort(n);
        for (uint16_t i = 0; i < n; ++i) if (full(table) || !placeFirst(table, order_[i])) table.complete = false;
    }

    // Free places of the table for samples that would wait for their leased place. Nothing is left to send there, so the
    // distance to it does not count.
    void sooner(Table& table) {
        if (!rules_.standing) return;
        for (uint8_t f = 0; f < table.frames && !full(table); ++f)
            for (uint16_t p = 0; p < count_; ++p) {
                if (!leased(p) || rules_.standing->sooner[p] != f || (has_[p] & ~rules_.standing->uses[p])) continue;
                const auto keep = has_[p];
                has_[p] = 0;
                if (!put(table, f, uint8_t(p))) has_[p] = keep;
                else has_[p] |= keep;
            }
    }

    void older(Table& table) {
        for (uint8_t f = 0; f < table.frames; ++f)
            for (uint16_t i = 0; i < count_ && !full(table); ++i) {
                const auto p = uint8_t((i + frame_) % count_);
                if (backlog_(p) && !clients_[p].silent()) put(table, f, p, 0, true);
            }
    }

    // Places that are still free probe silent Clients, the longest silence of the Gateway first.
    void probe(Table& table) {
        uint16_t n = 0;
        for (uint16_t p = 0; p < count_; ++p) if (!has_[p] && clients_[p].silent()) order_[n++] = uint8_t(p);
        std::sort(order_, order_ + n, [this](uint8_t a, uint8_t b) {
            const auto x = frame_ - clients_[a].lastPoll, y = frame_ - clients_[b].lastPoll;
            return x != y ? x > y : a < b;
        });
        for (uint16_t i = 0; i < n && !full(table); ++i) placeFirst(table, order_[i]);
    }

    ds::Priority priority(uint16_t p, uint8_t offset) const {
        return ds::priority(clients_[p], frame_ + offset, turn_, kWaitBeacons, useHint_);
    }
    void sort(uint16_t n) {
        std::sort(order_, order_ + n, [this](uint8_t a, uint8_t b) { return ds::before(score_[a], score_[b], a, b); });
    }

    static constexpr int16_t kNever = 1000;
    const ds::Client* clients_;
    const uint32_t* sent_;
    const uint16_t count_;
    const uint8_t ceiling_;
    const bool useHint_;
    Sf sf_;
    Rest rest_;
    Backlog backlog_;
    Gap gap_;
    const Rules rules_;
    uint32_t frame_ = 0, beacon_ = 0, used_[kMaxFrames]{};
    uint16_t turn_ = 0;
    uint16_t most_ = 0;  // Bits for the entries.
    bool repeat_ = false;
    uint8_t number_[kMaxFrames]{};
    uint8_t dataSf_[multiclient::kPopulationLimit]{};
    uint32_t spacing_[phy::maxDataSf - phy::dataSf + 1]{}, length_[phy::maxDataSf - phy::dataSf + 1]{};
    uint32_t has_[multiclient::kPopulationLimit]{};  // Bit f: a slot in frame f of the span.
    int16_t due_[multiclient::kPopulationLimit]{};   // Frame offset of the next known sample. Negative: it waits already.
    uint8_t order_[multiclient::kPopulationLimit]{};
    ds::Priority score_[multiclient::kPopulationLimit]{};
};
static_assert(kMaxFrames <= 32, "One bit for each frame of a span");
static_assert(beaconBytes(tableBits(1, 1), kMaxFrames, {kSlots, kOpenAcks, 1}) <= kRadioPacketLimit, "Any feedback leaves room for a slot");
}  // namespace adaptive_lora::span_schedule
