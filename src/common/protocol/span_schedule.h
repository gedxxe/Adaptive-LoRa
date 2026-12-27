// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "demand_schedule.h"

// One Beacon gives the slots of a span, the frames until the next Beacon. Without a transmit-time
// limit the span is one frame. Under a limit a Beacon is allowed only every few frames, and a table for
// all of them keeps the frames between the Beacons in use. The firmware and the experiment engine
// compile this file (docs/research/README.md#5-adaptive-schedule).
namespace adaptive_lora::span_schedule {
namespace ds = demand_schedule;
namespace bf = beacon_frame;

constexpr uint8_t kSlots = 64;       // Table entries of one Beacon.
constexpr uint8_t kFrameSlots = 32;  // Table entries of one frame.
constexpr uint8_t kFrames = 8;       // Longest span, 120 s.
constexpr uint8_t kReserved = 4;     // Open slots at the end of each frame of a longer span.
constexpr uint8_t kOpenAcks = 16;    // Open receptions that one Beacon acknowledges.
constexpr uint8_t kEchoes = 6;

// Bits: n 7, frames 4, ceiling 6, ackBack 8, m 7, open 5, echoes 3. Then 6 for the slots of each frame, 9 for each slot
// (position 7, SF 2), one for each acknowledged slot, 7 for each acknowledged open reception.
constexpr size_t beaconBytes(unsigned n, unsigned frames, unsigned m, unsigned open, unsigned echoes) {
    return bf::kBeaconOverhead + (40 + 6 * frames + 9 * n + m + 7 * open + 7) / 8 + (1 + bf::kTagEchoBytes) * echoes;
}
constexpr uint32_t beaconAir(unsigned n, unsigned frames, unsigned m, unsigned open, unsigned echoes) {
    return multiclient::airAtSf(beaconBytes(n, frames, m, open, echoes), multiclient::kControlSf);
}
constexpr uint32_t openSlotUs(uint8_t ceiling) { return bf::slotUs({0, multiclient::kControlSf, ceiling}); }

struct Slot {
    uint8_t position = 0, sf = multiclient::kBaseSf, offset = 0;
    bool spare = false;  // For waiting older records. An empty answer says nothing about the link.
};
struct Table {
    Slot slots[kSlots]{};
    uint8_t n = 0, frames = 0;
    bool complete = false;  // Each Client that is known to need a slot got one in time.
};
struct Feedback {
    uint8_t slots = 0, open = 0, echoes = 0;
};

// What the Gateway knows beside ds::Client. sent is the frame of the last DATA, 0 for none. rest is the
// number of frames between two DATA of one Client that its own transmit-time limit asks for.
template <class Sf, class Rest, class Backlog, class Fits>
class Builder {
public:
    Builder(const ds::Client* clients, const uint32_t* sent, uint16_t count, uint8_t ceiling, bool useHint,
            Sf sf, Rest rest, Backlog backlog, Fits fits)
        : clients_(clients), sent_(sent), count_(count), ceiling_(ceiling), useHint_(useHint), sf_(sf), rest_(rest),
          backlog_(backlog), fits_(fits) {}

    // fits(air, frames): the Gateway may send a Beacon of this airtime once in this many frames.
    // The result is the shortest span that serves the known demand, or else the longest one.
    void build(Table& table, uint32_t frame, uint16_t turn, uint16_t sweep, Feedback back) {
        for (uint8_t frames = 1; frames <= kFrames; ++frames) {
            uint8_t most = kSlots;
            while (most && !allowed(most, frames, back)) --most;
            if (!most) continue;
            start(table, frames, most, back);
            known(table, frame, turn, sweep);
            if (table.complete || frames == kFrames) break;
        }
        if (!table.frames) return;
        if (table.frames == 1) fill(table, frame, turn, sweep);
        else rank(table, frame, turn, sweep);
        older(table, frame);
        std::stable_sort(table.slots, table.slots + table.n, [](const Slot& a, const Slot& b) { return a.offset < b.offset; });
    }

private:
    bool allowed(unsigned n, unsigned frames, Feedback back) const {
        const auto size = beaconBytes(n, frames, back.slots, back.open, back.echoes);
        return size <= kRadioPacketLimit && fits_(multiclient::airAtSf(size, multiclient::kControlSf), frames);
    }

    void start(Table& table, uint8_t frames, uint8_t most, Feedback back) {
        table.n = 0;
        table.frames = frames;
        most_ = most;
        beacon_ = beaconAir(most, frames, back.slots, back.open, back.echoes);
        reserve_ = frames > 1 ? kReserved * openSlotUs(ceiling_) : 0;
        std::fill(std::begin(used_), std::end(used_), 0);
        std::fill(std::begin(number_), std::end(number_), 0);
        std::fill(std::begin(has_), std::end(has_), 0);
    }

    bool put(Table& table, uint32_t frame, uint8_t offset, uint8_t p, bool spare = false) {
        if (table.n == most_ || number_[offset] == kFrameSlots || has_[p] >> offset) return false;
        // The slots of one Client are given in rising order, so the last one decides.
        const uint32_t gap = has_[p] ? offset - last(p) : sent_[p] ? frame + offset - sent_[p] : UINT32_MAX;
        const bf::Entry entry{p, sf_(p), ceiling_};
        if (gap < rest_(entry.sf)) return false;
        const auto next = used_[offset] + bf::slotUs(entry);
        if (bf::calendarUs(offset ? 0 : beacon_, next + reserve_) > multiclient::kAdaptivePeriodUs) return false;
        used_[offset] = next;
        ++number_[offset];
        has_[p] |= uint8_t(1u << offset);
        table.slots[table.n++] = {p, entry.sf, offset, spare};
        return true;
    }
    uint8_t last(uint8_t p) const {
        uint8_t offset = 0;
        for (uint8_t bits = has_[p] >> 1; bits; bits >>= 1) ++offset;
        return offset;
    }

    // Clients that waited for the whole sweep, silent Clients whose probe is due, and announced samples. A
    // Client with announced samples has its next one a learned period later.
    void known(Table& table, uint32_t frame, uint16_t turn, uint16_t sweep) {
        for (uint16_t p = 0; p < count_; ++p) {
            const auto& c = clients_[p];
            wait_[p] = kNever;
            if (ds::priority(c, frame, turn, sweep, useHint_).tier >= 2) wait_[p] = 0;
            else if (!c.silent() && useHint_ && c.knownDue())
                wait_[p] = int16_t(std::clamp<int32_t>(int32_t(c.nextDue - frame), -kNever, kNever));
        }
        bool left = false;
        for (uint8_t f = 0; f < table.frames; ++f) {
            uint16_t n = 0;
            for (uint16_t p = 0; p < count_; ++p) {
                if (wait_[p] > f) continue;
                order_[n] = uint8_t(p);
                score_[p] = ds::priority(clients_[p], frame + f, turn, sweep, useHint_);
                if (has_[p]) score_[p].index = std::sqrt(clients_[p].rate) * (clients_[p].delivery / 255.0f), score_[p].tier = 1;
                ++n;
            }
            sort(n);
            left = false;
            for (uint16_t i = 0; i < n; ++i) {
                const auto p = order_[i];
                if (!put(table, frame, f, p)) {
                    left = true;
                    continue;
                }
                const auto& c = clients_[p];
                const bool announced = useHint_ && c.knownDue() && !c.silent();
                const auto cycle = std::clamp(std::lround(1 / std::max(c.rate, 1e-4f)), 1L, long(kNever));
                // The Client sends its newest sample, so only samples after this frame need one more slot.
                wait_[p] = announced ? int16_t(std::min<long>(kNever, wait_[p] + cycle * (1 + (f - wait_[p]) / cycle))) : kNever;
            }
        }
        table.complete = !left;
    }

    // The others by index, each once, in the first frame with room.
    void rank(Table& table, uint32_t frame, uint16_t turn, uint16_t sweep) {
        uint16_t n = 0;
        for (uint16_t p = 0; p < count_; ++p) {
            if (has_[p] || (useHint_ && clients_[p].knownDue())) continue;
            score_[p] = ds::priority(clients_[p], frame, turn, sweep, useHint_);
            if (score_[p].tier) order_[n++] = uint8_t(p);
        }
        sort(n);
        for (uint16_t i = 0; i < n && table.n < most_; ++i)
            for (uint8_t f = 0; f < table.frames; ++f) if (put(table, frame, f, order_[i])) break;
    }

    // One frame is filled in the order of wire v8.
    void fill(Table& table, uint32_t frame, uint16_t turn, uint16_t sweep) {
        table.n = 0;
        used_[0] = number_[0] = 0;
        std::fill(std::begin(has_), std::end(has_), 0);
        ds::order(clients_, count_, frame, turn, sweep, useHint_, order_);
        table.complete = true;
        for (uint16_t i = 0; i < count_; ++i)
            if (!put(table, frame, 0, order_[i]) && table.complete &&
                ds::priority(clients_[order_[i]], frame, turn, sweep, useHint_).tier) table.complete = false;
    }

    void older(Table& table, uint32_t frame) {
        for (uint8_t f = 0; f < table.frames; ++f)
            for (uint16_t i = 0; i < count_ && table.n < most_; ++i) {
                const auto p = uint8_t((i + frame) % count_);
                if (backlog_(p) && !clients_[p].silent()) put(table, frame, f, p, true);
            }
    }

    void sort(uint16_t n) {
        std::sort(order_, order_ + n, [this](uint8_t a, uint8_t b) {
            const auto& x = score_[a];
            const auto& y = score_[b];
            if (x.tier != y.tier) return x.tier > y.tier;
            if (x.index != y.index) return x.index > y.index;
            if (x.waited != y.waited) return x.waited > y.waited;
            return a < b;
        });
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
    Fits fits_;
    uint32_t beacon_ = 0, reserve_ = 0, used_[kFrames]{};
    uint8_t most_ = 0, number_[kFrames]{};
    uint8_t has_[multiclient::kPopulationLimit]{};  // Bit f: a slot in frame f of the span.
    int16_t wait_[multiclient::kPopulationLimit]{};  // Frames until the next known sample. Negative: it waits already.
    uint8_t order_[multiclient::kPopulationLimit]{};
    ds::Priority score_[multiclient::kPopulationLimit]{};
};
static_assert(kFrames <= 8, "One bit for each frame of a span");
}  // namespace adaptive_lora::span_schedule
