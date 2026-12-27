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
constexpr uint32_t kFrameUs = 7500000;
constexpr uint8_t kFrames = 16;      // Longest span, 120 s.
constexpr uint8_t kReserved = 2;     // Open slots at the end of each frame of a longer span.
constexpr uint8_t kOpenAcks = 16;    // Open receptions that one Beacon acknowledges.
constexpr uint8_t kEchoes = 6;
inline int knob1 = 0, kOpenBits = 7;

// Bits: n 7, frames 4, ceiling 6, ackBack 8, m 7, open 5, echoes 3. Then 9 for each slot (position 7, SF 2), a list of
// one bit for each slot and one for each end of a frame, one for each acknowledged slot, 7 for each acknowledged open reception.
inline size_t beaconBytes(unsigned n, unsigned frames, unsigned m, unsigned open, unsigned echoes) {
    return bf::kBeaconOverhead + (40 + frames + 10 * n + m + kOpenBits * open + (kOpenBits == 8 && open ? kFrames : 0) + 7) / 8 + (1 + bf::kTagEchoBytes) * echoes;
}
inline uint32_t beaconAir(unsigned n, unsigned frames, unsigned m, unsigned open, unsigned echoes) {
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
        uint8_t best = 0, bestSlots = 0;
        for (uint8_t frames = 1; frames <= kFrames; ++frames) {
            if (frames == 1 && knob1 & 16) continue;
            if (!known(table, frames, frame, turn, sweep, back)) continue;
            if (table.complete) break;
            if (!(knob1 & 2) || !best || table.n * best > bestSlots * frames) best = frames, bestSlots = table.n;
        }
        if (!best && !table.complete) return;
        // No span serves everything: take the one with the most slots for each frame.
        if (!table.complete && table.frames != best) known(table, best, frame, turn, sweep, back);
        if (table.frames == 1) fill(table, frame, turn, sweep);
        else {
            rank(table, frame, turn, sweep);
            older(table, frame);
        }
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
        if (table.n == most_ || number_[offset] == kFrameSlots || has_[p] >> offset & 1) return false;
        const bf::Entry entry{p, sf_(p), ceiling_};
        const uint32_t rest = rest_(entry.sf);
        if (sent_[p] && frame + offset - sent_[p] < rest) return false;
        for (uint8_t f = 0; f < kFrames; ++f)
            if (has_[p] >> f & 1 && uint32_t(std::abs(int(offset) - int(f))) < rest) return false;
        const auto next = used_[offset] + bf::slotUs(entry);
        if (bf::calendarUs(offset ? 0 : beacon_, next + reserve_) > kFrameUs) return false;
        used_[offset] = next;
        ++number_[offset];
        has_[p] |= uint16_t(1u << offset);
        table.slots[table.n++] = {p, entry.sf, offset, spare};
        return true;
    }

    // Clients that waited for the whole sweep, silent Clients whose probe is due, and announced samples. A
    // Client with announced samples has its next one a learned period later.
    bool known(Table& table, uint8_t frames, uint32_t frame, uint16_t turn, uint16_t sweep, Feedback back) {
        uint8_t most = kSlots;
        while (most && !allowed(most, frames, back)) --most;
        if (!most) return false;
        start(table, frames, most, back);
        for (uint16_t p = 0; p < count_; ++p) {
            const auto& c = clients_[p];
            wait_[p] = kNever;
            if (ds::priority(c, frame, turn, sweep, useHint_).tier >= 2) wait_[p] = 0;
            else if (!c.silent() && useHint_ && c.knownDue())
                wait_[p] = int16_t(std::clamp<int32_t>(int32_t(c.nextDue - frame), -kNever, kNever));
        }
        bool left = false, urgent = false;
        base_ = frame;
        if (knob1 & 1) {  // Clients that waited too long come first in all frames.
            uint16_t n = 0;
            for (uint16_t p = 0; p < count_; ++p) {
                score_[p] = ds::priority(clients_[p], frame, turn, sweep, useHint_);
                if (score_[p].tier == 3) order_[n++] = uint8_t(p);
            }
            sort(n);
            for (uint16_t i = 0; i < n; ++i) {
                bool given = false;
                for (uint8_t f = 0; f < table.frames && !given; ++f) if (put(table, frame, f, order_[i])) { given = true; advance(order_[i], f); }
                if (!given) urgent = true;
            }
        }
        for (uint8_t f = 0; f < table.frames; ++f) {
            uint16_t n = 0;
            for (uint16_t p = 0; p < count_; ++p) {
                if (wait_[p] > f) continue;
                order_[n] = uint8_t(p);
                score_[p] = ds::priority(clients_[p], frame + f, turn, sweep, useHint_);
                if (has_[p]) score_[p].index = std::sqrt(clients_[p].rate) * (clients_[p].delivery / 255.0f), score_[p].tier = 1;
                if (knob1 & 8 && score_[p].tier == 1) score_[p].index = 2000.0f - wait_[p];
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
                advance(p, f);
            }
        }
        table.complete = !left && !urgent;
        return true;
    }

    void advance(uint8_t p, int f) {
        const auto& c = clients_[p];
        const bool announced = useHint_ && c.knownDue() && !c.silent();
        const auto cycle = std::clamp(std::lround(1 / std::max(c.rate, 1e-4f)), 1L, long(kNever));
        // The Client sends its newest sample, so only samples after this frame need one more slot.
        const long wait = announced ? int32_t(c.nextDue - base_) : kNever;
        wait_[p] = int16_t(std::min<long>(kNever, wait > f ? wait : wait + cycle * (1 + (f - wait) / cycle)));
    }

    // The others by index, each once, in the first frame with room.
    void rank(Table& table, uint32_t frame, uint16_t turn, uint16_t sweep) {
        uint16_t n = 0;
        for (uint16_t p = 0; p < count_; ++p) {
            if (has_[p] || (useHint_ && clients_[p].knownDue())) continue;
            score_[p] = ds::priority(clients_[p], frame, turn, sweep, useHint_);
            if (knob1 & 8 && score_[p].tier == 1) score_[p].index = 1;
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
        uint16_t i = 0;
        for (; i < count_ && ds::priority(clients_[order_[i]], frame, turn, sweep, useHint_).tier; ++i)
            if (!put(table, frame, 0, order_[i])) table.complete = false;
        older(table, frame);
        for (; i < count_; ++i) put(table, frame, 0, order_[i]);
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
    uint32_t base_ = 0, beacon_ = 0, reserve_ = 0, used_[kFrames]{};
    uint8_t most_ = 0, number_[kFrames]{};
    uint16_t has_[multiclient::kPopulationLimit]{};  // Bit f: a slot in frame f of the span.
    int16_t wait_[multiclient::kPopulationLimit]{};  // Frames until the next known sample. Negative: it waits already.
    uint8_t order_[multiclient::kPopulationLimit]{};
    ds::Priority score_[multiclient::kPopulationLimit]{};
};
static_assert(kFrames <= 16, "One bit for each frame of a span");
}  // namespace adaptive_lora::span_schedule
