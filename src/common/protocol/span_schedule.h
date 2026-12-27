// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "demand_schedule.h"
#include <iterator>

// Wire v9: one Beacon gives the slots of a span, the frames until the next Beacon. A frame is 7.5 s and a
// span has 2 to 16 of them. The Gateway takes the shortest span that its own transmit-time limit allows and
// that serves the samples it knows of. The firmware and the experiment engine compile this file
// (docs/research/README.md#5-adaptive-schedule).
namespace adaptive_lora::span_schedule {
namespace ds = demand_schedule;
namespace bf = beacon_frame;

constexpr uint32_t kFrameUs = 7500000;
constexpr uint8_t kMinFrames = 2;    // At most one Beacon in 15 s.
constexpr uint8_t kMaxFrames = 16;   // Longest span, 120 s.
constexpr uint8_t kSlots = 64;       // Table entries of one Beacon.
constexpr uint8_t kFrameSlots = 32;  // Table entries of one frame.
constexpr uint8_t kReserved = 2;     // Open slots at the end of each frame that the table never takes.
constexpr uint8_t kOpenAcks = 31;    // Open receptions that one Beacon acknowledges.
constexpr uint8_t kEchoes = 6;
constexpr uint16_t kWaitBeacons = 16;  // A Client that waited longer comes before all others.

// A slot may be 120 s after its Beacon, and 240 s after the last one that a Client heard. Each slot has room for
// the assumed clock error over that time in both directions.
constexpr uint64_t kAnchorUs = 2ull * kMaxFrames * kFrameUs;
constexpr uint32_t kClockGuardUs = uint32_t(2 * kAnchorUs * multiclient::kClockDriftPpm / 1000000);
constexpr uint32_t spanSlotUs(const bf::Entry& entry) { return bf::slotUs(entry) + kClockGuardUs; }
constexpr uint32_t openSlotUs(uint8_t ceiling) { return spanSlotUs({0, multiclient::kControlSf, ceiling}); }
// A Client that missed the Beacon counts from an older one. Each of the two started up to one launch window after its
// grid time, so the reserved slots have that room in both directions.
constexpr uint32_t reservedSlotUs(uint8_t ceiling) { return openSlotUs(ceiling) + 2 * bf::kBeaconLaunchUs; }

struct Feedback {
    uint8_t slots = 0, open = 0, echoes = 0;  // Slots of the last table, open receptions, tag echoes.
};

// Bits: n 7, frames 4, ceiling 6, ackBack 8, slots of the last table 7, open receptions 5, echoes 3. The table has 9 for
// each slot (position 7, SF 2), and a list with a one for each slot and a zero for each end of a frame. The feedback has one
// for each slot of the last table, and for each open reception its position 7 and a list of the same kind.
constexpr size_t beaconBytes(unsigned n, unsigned frames, Feedback back) {
    const unsigned open = back.open ? 8 * back.open + kMaxFrames : 0;
    return bf::kBeaconOverhead + (40 + frames + 10 * n + back.slots + open + 7) / 8 + (1 + bf::kTagEchoBytes) * back.echoes;
}
constexpr uint32_t beaconAir(unsigned n, unsigned frames, Feedback back) {
    return multiclient::airAtSf(beaconBytes(n, frames, back), multiclient::kControlSf);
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
    bool spare = false;  // For waiting older records. An empty answer says nothing about the link.
};
struct Table {
    Slot slots[kSlots]{};
    uint8_t n = 0, frames = 0;
    bool complete = false;  // Each Client that is known to need a slot got one in time.
};
enum class Order : uint8_t { INDEX, REQUEST };  // REQUEST is a reference: known samples by time, then the others in turn.
struct Rules {
    uint8_t minFrames = kMinFrames, maxFrames = kMaxFrames;
    Order order = Order::INDEX;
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
        uint32_t best = 0, bestSlots = 0;
        bool pause = false;
        for (uint8_t frames = rules_.minFrames; frames <= rules_.maxFrames; ++frames) {
            if (!known(table, frames, back, false)) continue;
            // No span may serve everything. Then the one with the most slots for each frame counts.
            if (table.complete || !best || table.n * best > bestSlots * frames) best = frames, bestSlots = table.n;
            if (table.complete) break;
        }
        if (!table.complete || !best) {
            // Under a strict limit a larger table with a pause after the longest span may give more slots.
            known(table, rules_.maxFrames, back, true);
            const auto gap = std::max<uint32_t>(rules_.maxFrames, gap_(beaconAir(table.n, table.frames, back)));
            pause = !best || table.n * best > bestSlots * gap;
            if (!pause) known(table, uint8_t(best), back, false);
        }
        others(table);
        older(table);
        if (!pause) probe(table);
        std::stable_sort(table.slots, table.slots + table.n, [](const Slot& a, const Slot& b) { return a.offset < b.offset; });
    }

private:
    bool start(Table& table, uint8_t frames, Feedback back, bool pause) {
        const auto allowed = [&](unsigned n) {
            return beaconBytes(n, frames, back) <= kRadioPacketLimit && (pause || gap_(beaconAir(n, frames, back)) <= frames);
        };
        for (most_ = kSlots; most_ && !allowed(most_);) --most_;
        if (!most_) return false;
        table.n = 0;
        table.frames = frames;
        beacon_ = beaconAir(most_, frames, back);
        std::fill(std::begin(used_), std::end(used_), 0);
        std::fill(std::begin(number_), std::end(number_), 0);
        std::fill(std::begin(has_), std::end(has_), 0);
        return true;
    }

    bool put(Table& table, uint8_t offset, uint8_t p, bool spare = false) {
        if (table.n == most_ || number_[offset] == kFrameSlots) return false;
        const bf::Entry entry{p, sf_(p), ceiling_};
        const uint32_t rest = std::max<uint32_t>(1, rest_(entry.sf));
        if (sent_[p] && frame_ + offset - sent_[p] < rest) return false;
        for (uint8_t f = 0; f < table.frames; ++f)
            if (has_[p] >> f & 1 && uint32_t(std::abs(int(offset) - int(f))) < rest) return false;
        const auto next = used_[offset] + spanSlotUs(entry);
        if (bf::calendarUs(offset ? 0 : beacon_, next + kReserved * reservedSlotUs(ceiling_)) > kFrameUs) return false;
        used_[offset] = next;
        ++number_[offset];
        has_[p] |= uint16_t(1u << offset);
        table.slots[table.n++] = {p, entry.sf, offset, spare};
        return true;
    }
    bool putFirst(Table& table, uint8_t p) {
        for (uint8_t f = 0; f < table.frames; ++f) if (put(table, f, p)) return true;
        return false;
    }

    // First, over all frames, the Clients that waited too long, the longest wait first. This order bounds the wait.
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
            if (score_[p].tier == 3) order_[n++] = uint8_t(p);
        }
        sort(n);
        for (uint16_t i = 0; i < n; ++i) if (!putFirst(table, order_[i])) left = true;
        for (uint16_t i = 0; i < table.n; ++i) served(table.slots[i]);
        bool late = false;
        for (uint8_t f = 0; f < frames; ++f) {
            n = 0;
            for (uint16_t p = 0; p < count_; ++p) {
                if (due_[p] > f) continue;
                score_[p] = priority(p, f);
                if (has_[p]) score_[p] = {score_[p].waited, 1, std::sqrt(clients_[p].rate) * (clients_[p].delivery / 255.0f)};
                if (rules_.order == Order::REQUEST && score_[p].tier == 1) score_[p].index = float(2 * kNever - due_[p]);
                order_[n++] = uint8_t(p);
            }
            sort(n);
            const auto before = table.n;
            late = false;
            for (uint16_t i = 0; i < n; ++i) if (!put(table, f, order_[i])) late = true;
            for (auto i = before; i < table.n; ++i) served(table.slots[i]);
        }
        table.complete = !left && !late;
        return true;
    }
    bool announced(uint16_t p) const { return useHint_ && clients_[p].knownDue() && !clients_[p].silent(); }

    // A Client sends its newest sample, so after a slot only a later sample needs one more. An overdue sample keeps its phase.
    void served(const Slot& slot) {
        const auto& c = clients_[slot.position];
        if (!announced(slot.position)) {
            due_[slot.position] = kNever;
            return;
        }
        const auto cycle = std::clamp(std::lround(1 / std::max(c.rate, 1e-4f)), 1L, long(kNever));
        const long due = std::clamp<int32_t>(int32_t(c.nextDue - frame_), -kNever, kNever);
        due_[slot.position] = int16_t(std::min<long>(kNever, due > slot.offset ? due : due + cycle * (1 + (slot.offset - due) / cycle)));
    }

    // The Clients without a known sample, each once, in the first frame with room.
    void others(Table& table) {
        uint16_t n = 0;
        for (uint16_t p = 0; p < count_; ++p) {
            if (has_[p] || (useHint_ && clients_[p].knownDue())) continue;
            score_[p] = priority(p, 0);
            if (rules_.order == Order::REQUEST && score_[p].tier == 1) score_[p].index = 1;
            if (score_[p].tier) order_[n++] = uint8_t(p);
        }
        sort(n);
        for (uint16_t i = 0; i < n; ++i) if (table.n == most_ || !putFirst(table, order_[i])) table.complete = false;
    }

    void older(Table& table) {
        for (uint8_t f = 0; f < table.frames; ++f)
            for (uint16_t i = 0; i < count_ && table.n < most_; ++i) {
                const auto p = uint8_t((i + frame_) % count_);
                if (backlog_(p) && !clients_[p].silent()) put(table, f, p, true);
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
        for (uint16_t i = 0; i < n && table.n < most_; ++i) putFirst(table, order_[i]);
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
    uint8_t most_ = 0, number_[kMaxFrames]{};
    uint16_t has_[multiclient::kPopulationLimit]{};  // Bit f: a slot in frame f of the span.
    int16_t due_[multiclient::kPopulationLimit]{};   // Frame offset of the next known sample. Negative: it waits already.
    uint8_t order_[multiclient::kPopulationLimit]{};
    ds::Priority score_[multiclient::kPopulationLimit]{};
};
static_assert(kMaxFrames <= 16, "One bit for each frame of a span");
static_assert(beaconBytes(kSlots, kMaxFrames, {kSlots, kOpenAcks, 0}) <= kRadioPacketLimit, "A full Beacon fits one packet");
}  // namespace adaptive_lora::span_schedule
