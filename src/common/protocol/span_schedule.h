// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#pragma once

#include "demand_schedule.h"
#include <iterator>

// Wire v11: one Beacon gives the slots of a span, the frames until the next Beacon. A frame is 7.5 s and a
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
constexpr uint8_t kGroupSlots = 216; // Table slots of one span with a group, a compact list of Clients.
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
constexpr uint32_t spanSlotUs(const bf::Entry& entry, uint8_t frame, bool tight) {
    return spanSlotUs(entry) - (tight ? kClockGuardUs / kMaxFrames * (kMaxFrames - 1u - frame) : 0);
}
constexpr uint32_t openSlotUs(uint8_t ceiling) { return spanSlotUs({0, multiclient::kControlSf, ceiling}); }
// A Client that missed the Beacon counts from an older one, which it heard up to 480 s ago. Each of the two started up
// to one launch window after its grid time. The reserved slots have that room in both directions.
constexpr uint64_t kStaleUs = 2 * kAnchorUs;
// The rule of the rescue slot for the Beacon of this frame (ADR-122). Only Clients that can use the slot count (ADR-123): a
// Client without an answer for 4 h has no time reference any more, and one whose next sample nobody knows is not silent.
// rescued: frame of the last DATA of each Client in a rescue slot, or 0. It is no answer (ADR-125), but the Client can still send.
inline bf::v10::RescueRule rescueRule(bf::v10::RescueRule last, const ds::Client* clients, const uint32_t* rescued, uint16_t count,
                                      uint32_t frame) {
    constexpr uint32_t kReach = uint32_t(bf::v10::kRescueLongUs / bf::v10::kFrameUs);
    unsigned known = 0, silent = 0;
    for (uint16_t p = 0; p < count; ++p) {
        const auto& client = clients[p];
        if (!(client.answered() && frame - client.lastAnswer <= kReach) && !(rescued[p] && frame - rescued[p] <= kReach)) continue;
        ++known;
        silent += client.silent() && (client.knownDue() || client.irregular());
    }
    return bf::v10::RescueRule::next(last, known, silent);
}
constexpr uint32_t reservedSlotUs(uint8_t ceiling) {
    return openSlotUs(ceiling) + kClockGuardUs + 2 * bf::kBeaconLaunchUs;
}

struct Feedback {
    uint8_t slots = 0, open = 0, echoes = 0;  // Slots of the last table, open receptions, tag echoes.
    uint8_t extra = 0;  // Further bits in front of the entries. None in wire v10.
};

// Bits: n 7, frames 5, ceiling 6, ackBack 8, slots of the last table 8, open receptions 5, echoes 3, repeats 1. An entry
// has 9 (position 7, SF 2). A table with repeats has one more for each entry and 5 for each distance of a repeat. A list
// has a one for each entry and a zero for each end of a frame. The feedback has one for each slot of the last table, and
// for each open reception its position 7 and a list of the same kind.
constexpr unsigned tableBits(unsigned n, unsigned repeats) { return 10 * n + (repeats ? n + 5 * repeats : 0); }
constexpr size_t beaconBytes(unsigned bits, unsigned frames, Feedback back) {
    const unsigned open = back.open ? 8 * back.open + kMaxFrames : 0;
    return bf::kBeaconOverhead + (43 + back.extra + frames + bits + back.slots + open + 7) / 8 + (1 + bf::kTagEchoBytes) * back.echoes;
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

// Fill the empty table of a Rotation Beacon in registry order.
template <typename Rate>
void packRotation(bf::v10::Beacon& beacon, uint16_t population, uint16_t cursor, uint8_t echoReserve, Rate rate) {
    namespace v10 = bf::v10;
    uint8_t maxSlots = v10::kMaxEntries;
    while (maxSlots && !v10::fits(maxSlots, 0, beacon.frames, beacon.m, beacon.o, echoReserve)) --maxSlots;
    const auto maxAir = v10::beaconAir(maxSlots, 0, beacon.frames, beacon.m, beacon.o, echoReserve);
    const auto reserve = bf::kVerifyGapUs + v10::kReservedOpen * v10::reservedSlotUs(beacon.ceiling);
    const auto budget = v10::kOpenEndUs - reserve;
    uint32_t used = maxAir;
    uint8_t offset = 0;
    while (beacon.n < population && beacon.n < maxSlots && offset < beacon.frames) {
        const auto p = uint8_t((cursor + beacon.n) % population);
        const bf::Entry entry{p, rate(p), beacon.ceiling};
        const auto duration = v10::spanSlotUs(entry);
        if (beacon.count[offset] == v10::kMaxFrameSlots || used + duration > budget) {
            ++offset;
            used = 0;
            continue;
        }
        beacon.entries[beacon.n++] = entry;
        ++beacon.count[offset];
        used += duration;
    }
}
// Answers lower the thresholds by at most 1 dB. In a span of minutes a loss waits for the next Beacon.
constexpr demand_schedule::LinkParams linkParams() {
    demand_schedule::LinkParams p;
    p.minBias = -1;
    p.width = 1;  // Weighed steps: a loss that the margin does not explain is not taken for a weak link.
    return p;
}
constexpr auto kLink = linkParams();

// What the Gateway learns from a table slot, an answer and a record. The firmware and the experiment engine call these.
// An empty slot of a Client that announced nothing counts as a loss only after so many expected samples.
constexpr float kCertain = ds::kQuietLoss;
inline bool sampleDue(const ds::Client& client, uint32_t frame) {
    return client.knownDue() ? client.due(frame) : client.missed + client.rate * float(frame - client.lastPoll) >= kCertain;
}
// told: DATA that the Gateway took says when the next sample comes. A Client that cannot say it is irregular.
inline void slotAnswered(ds::Client& client, uint32_t frame, uint16_t turn, uint8_t next, bool told) {
    ds::poll(client, frame, turn, true, true, next, kCertain);
    if (told) client.flags = uint8_t((client.flags & ~ds::Client::kIrregular) | (next == ds::kNoHint ? ds::Client::kIrregular : 0));
}
// DATA in a rescue slot comes from a Client without a Beacon. It tells when the next sample comes, but it is no answer to a slot:
// taken as one, it ends the silence, and the table gives its room to a Client that cannot hear it (ERR-280).
inline void rescueTaken(ds::Client& client, uint32_t frame, uint8_t next) {
    client.flags = uint8_t(client.flags & ~(ds::Client::kKnownDue | ds::Client::kIrregular));
    if (next == ds::kNoHint) client.flags |= ds::Client::kIrregular;
    else if (next != ds::kFarHint) {
        client.nextDue = frame + next;
        client.flags |= ds::Client::kKnownDue;
    }
}
// begin: frame of the Beacon. A Client that did not hear it misses all its slots, so for announced samples they count once.
// openAnswer: its DATA of this span came in an open slot. Only a Client that missed the Beacon sends there while it has a later
// table slot, so that DATA does not make the next empty slot a new loss (ERR-295).
inline void slotEmpty(ds::Client& client, uint32_t frame, uint16_t turn, uint32_t begin, bool openAnswer = false) {
    const bool answeredSince = !openAnswer && client.answered() && client.lastAnswer - begin <= frame - begin;
    if (client.knownDue() && client.lastTurn == turn && !answeredSince) client.lastPoll = frame;
    else ds::poll(client, frame, turn, false, true, 0, kCertain);
}
inline void recordTaken(ds::Client& client, uint32_t frame, uint16_t record, bool sameStream) {
    ds::sample(client, frame, record, sameStream, true, true);
}

// A Beacon that no Client heard leaves a span without an answer. Its empty slots say nothing about a Client or its link,
// so the Gateway takes them back. After two such spans in a row the Clients are off, and the slots count again.
// Only what an empty slot writes goes back. DATA in a rescue slot writes the other fields, and they stay (ERR-294).
class DeadSpan {
public:
    static constexpr uint8_t kEmpty = 3, kRuns = 2;  // Announced samples without an answer, dead spans in a row.
    void begin(const ds::Client* clients, const uint32_t* sent, uint16_t count, uint32_t frame) {
        for (uint16_t p = 0; p < count; ++p) {
            const auto& c = clients[p];
            polls_[p] = {c.lastPoll, c.missed, c.lastTurn, c.delivery, c.unanswered, c.duePolls, false};
        }
        std::copy_n(sent, count, sent_);
        count_ = count;
        frame_ = frame;
        run_ = undone_ ? uint8_t(run_ + 1) : 0;
        empty_ = 0;
        dead_ = undone_ = answered_ = false;
    }
    void answer() { answered_ = true; }  // Only of a table slot: a Client without the Beacon uses an open one.
    // DATA in a rescue slot is no answer, but the last send time stays.
    void rescued(uint16_t p, uint32_t frame) { sent_[p] = frame; }
    // The answer of this Client to the present span came in an open slot, not in the rescue slot (ERR-295).
    void openAnswer(uint16_t p) { polls_[p].open = true; }
    bool openAnswered(uint16_t p) const { return polls_[p].open; }
    // Before slotEmpty().
    void empty(const ds::Client& client, uint32_t frame) {
        if (client.due(frame) && !client.silent() && empty_ < kEmpty) ++empty_;
    }
    // After each frame of the table. Returns whether the span is dead so far.
    bool endFrame(ds::Client* clients, uint32_t* sent) {
        dead_ = !answered_ && (dead_ || (run_ < kRuns && empty_ >= kEmpty));
        undone_ = undone_ || dead_;
        if (dead_) for (uint16_t p = 0; p < count_; ++p) {
            // Not for a Client that answered in an open slot of this span.
            if (clients[p].answered() && !ds::later(frame_, clients[p].lastAnswer)) continue;
            auto& c = clients[p];
            const auto& old = polls_[p];
            c.lastPoll = old.lastPoll;
            c.missed = old.missed;
            c.lastTurn = old.lastTurn;
            c.delivery = old.delivery;
            c.unanswered = old.unanswered;
            c.duePolls = old.duePolls;
            sent[p] = sent_[p];
        }
        return dead_;
    }
    bool dead() const { return dead_; }
    void reset() { dead_ = undone_ = answered_ = false; run_ = empty_ = 0; count_ = 0; }

private:
    // The fields of ds::Client that poll() changes without an answer.
    struct Polls {
        uint32_t lastPoll;
        float missed;
        uint16_t lastTurn;
        uint8_t delivery, unanswered, duePolls;
        bool open;  // openAnswer(). No RAM: the struct has 3 spare bytes.
    } polls_[multiclient::kPopulationLimit]{};
    uint32_t sent_[multiclient::kPopulationLimit]{};
    uint32_t frame_ = 0;
    uint16_t count_ = 0;
    uint8_t run_ = 0, empty_ = 0;
    bool dead_ = false, answered_ = false;
    bool undone_ = false;  // A later answer ends the first, but the slots before it stay taken back.
};

struct Slot {
    uint8_t position, offset;
    uint8_t every;       // Frames from one slot of this entry to the next. 0: only one slot.
    uint8_t sf : 4;
    uint8_t group : 1;   // In the compact list. Its slots come after the other ones of a frame.
    uint8_t spare : 1;   // For waiting older records. An empty answer says nothing about the link.
    constexpr Slot(uint8_t place = 0, uint8_t dataSf = multiclient::kBaseSf, uint8_t frame = 0, uint8_t repeat = 0,
                   bool listed = false, bool older = false)
        : position(place), offset(frame), every(repeat), sf(dataSf & 15), group(listed), spare(older) {}
};
static_assert(sizeof(Slot) == 4, "A table has 192 of them in RAM");
struct Table {
    Slot entries[kEntries + multiclient::kPopulationLimit]{};
    uint8_t n = 0, repeats = 0, frames = 0, slots = 0;  // Entries, those with repeats, frames of the span, all slots.
    // The compact list: a bit for each place of the registry, then the SF and the first frame of each member. Without
    // first frames the members take turns through the room that the entries leave (turns).
    uint8_t members = 0, cycle = 0;
    bool turns = false;
    uint16_t listBits = 0;
    using List = bf::v10::List;
    struct Turn { uint16_t position : 7, sf : 4, offset : 5; } walk[kGroupSlots]{};
    static_assert(sizeof(Turn) == 2 && multiclient::kPopulationLimit <= 128 && kMaxFrames <= 32);
    uint8_t walked = 0, nextStart = 0, nextRound = 0;
    List list;  // As the Beacon carries it, in the form of turns. The other form is in the entries of the group.
    void reset() { n = repeats = frames = slots = members = cycle = walked = 0; turns = complete = false; listBits = 0; }
    unsigned bits() const { return tableBits(n - (turns ? 0 : members), repeats) + listBits; }
    bool complete = false;  // Each Client that is known to need a slot got one in time.
};
constexpr bool hasSlot(uint8_t offset, uint8_t every, uint8_t frame) {
    return frame == offset || (every && frame > offset && (frame - offset) % every == 0);
}
// The slots in their order: frame by frame, in each frame in the order of the entries.
template <class Use>
void forEachSlot(const Table& table, Use use) {
    for (uint8_t f = 0; f < table.frames; ++f) {
        for (const bool group : {false, true})
            for (uint8_t i = 0; i < table.n; ++i)
                if (table.entries[i].group == group && hasSlot(table.entries[i].offset, table.entries[i].every, f)) use(table.entries[i], f);
        for (uint8_t i = 0; i < table.walked; ++i) {
            const auto& slot = table.walk[i];
            if (slot.offset == f) use(Slot{uint8_t(slot.position), uint8_t(slot.sf), f}, f);
        }
    }
}
// The turns of the members. Gateway and Client compute them from the same input: the entries and the list of the Beacon, its
// airtime, and the frames between two DATA of one Client at each SF, which follow from the common limit.
constexpr uint8_t kAhead = 16;  // Members that may pass one without room in this frame.
struct Cursor { uint8_t start, round; };
struct Load { uint32_t us; uint8_t slots; };  // What the entries take in a frame.
// load(f) is called once for each frame, before use(p, f) for the turns in it. slots: table slots of the entries in the span.
template <class LoadOf, class Use>
Cursor takeTurns(const bf::v10::List& list, uint8_t frames, unsigned slots, uint32_t beaconUs, uint8_t ceiling, const uint32_t* rest,
                 uint8_t ahead, bool tight, LoadOf load, Use use) {
    const uint8_t size = uint8_t(list.bytes * 8);
    uint8_t last[multiclient::kPopulationLimit]{};
    uint8_t at = list.start < size ? list.start : 0, round = list.round;
    unsigned all = slots;
    uint32_t length[phy::maxDataSf - phy::dataSf + 1], shortest = UINT32_MAX;  // Of a slot without its room for the clocks.
    for (uint8_t sf = phy::dataSf; sf <= phy::maxDataSf; ++sf) length[sf - phy::dataSf] = bf::slotUs({0, sf, ceiling});
    for (unsigned p = 0; p < size; ++p) if (list.member(uint8_t(p))) shortest = std::min(shortest, length[list.sf[p] - phy::dataSf]);
    for (uint8_t f = 0; f < frames; ++f) {
        const Load entries = load(f);
        const uint32_t guard = tight ? bf::v10::tableGuardUs(f) : kClockGuardUs, fixed = bf::calendarUs(f ? 0 : beaconUs, 0);
        uint32_t used = kReserved * reservedSlotUs(ceiling) + entries.us;
        uint8_t number = entries.slots;
        // A member without room keeps its turn for the next frame, and up to ahead later ones may use the rest.
        unsigned passed = 0;
        Cursor held{};
        for (unsigned k = 0; k < unsigned(size) * list.rounds; ++k) {
            const auto p = at;
            const bool turn = list.member(p) && !(list.has(list.slow, p) && (round + p) % list.rounds);
            if (turn && (!last[p] || f + 1u - last[p] >= std::max<uint32_t>(list.least, rest[list.sf[p] - phy::dataSf]))) {
                const auto slot = length[list.sf[p] - phy::dataSf] + guard;
                // The slots of a list spread over the span if the feedback has no room for more.
                if (number == kFrameSlots || all >= unsigned(kGroupSlots) * (f + 1u) / frames) break;
                if (fixed + used + slot > kFrameUs) {
                    if (!passed) held = {at, round};
                    // The turn that waits decides where the next frame begins, so nothing changes if no other member fits.
                    if (++passed > ahead || fixed + used + shortest + guard > kFrameUs) break;
                } else {
                    used += slot;
                    ++number;
                    ++all;
                    last[p] = uint8_t(f + 1);
                    use(p, f);
                }
            }
            if (++at == size) at = 0, round = uint8_t((round + 1) % 8);
        }
        if (passed) at = held.start, round = held.round;
    }
    return {at, round};
}
template <class Use>
Cursor takeTurns(const Table& table, uint32_t beaconUs, uint8_t ceiling, const uint32_t* rest, uint8_t ahead, bool tight, Use use) {
    unsigned slots = 0;
    for (uint8_t i = 0; i < table.n; ++i)
        for (uint8_t f = 0; f < table.frames; ++f) slots += hasSlot(table.entries[i].offset, table.entries[i].every, f);
    return takeTurns(table.list, table.frames, slots, beaconUs, ceiling, rest, ahead, tight, [&](uint8_t f) {
        Load load{};
        for (uint8_t i = 0; i < table.n; ++i)
            if (hasSlot(table.entries[i].offset, table.entries[i].every, f)) {
                load.us += spanSlotUs({0, table.entries[i].sf, ceiling}, f, tight);
                ++load.slots;
            }
        return load;
    }, use);
}
// The table and the list as the Beacon carries them.
inline void toBeacon(const Table& table, uint8_t ceiling, bf::v10::Beacon& beacon) {
    beacon.frames = table.frames;
    beacon.n = 0;
    beacon.list = {};
    if (table.turns) beacon.list = table.list;
    for (uint8_t i = 0; i < table.n; ++i) {
        const auto& slot = table.entries[i];
        if (slot.group) {
            beacon.list.form = bf::v10::List::FIRST;
            beacon.list.cycle = table.cycle;
            beacon.list.set(beacon.list.in, slot.position);
            beacon.list.sf[slot.position] = slot.sf;
            beacon.list.first[slot.position] = slot.offset;
        } else {
            beacon.entries[beacon.n] = {slot.position, slot.sf, ceiling};
            beacon.every[beacon.n++] = slot.every;
            ++beacon.count[slot.offset];
        }
    }
    beacon.list.bytes = table.list.bytes;
}
enum class Order : uint8_t { INDEX, REQUEST };  // REQUEST is a reference: known samples by time, then the others in turn.
struct Rules {
    uint8_t minFrames = kMinFrames, maxFrames = kMaxFrames;
    Order order = Order::INDEX;
    bool repeat = true;
    // The compact list. 1: members with a common period, 2: members that take turns, 3: both.
    uint8_t group = 3;
    uint8_t turnMax = 32, turnMin = 4;      // Longest period of a member that takes turns, least frames between its turns.
    uint8_t ahead = kAhead;
    uint8_t quiet = 6;                      // A Client without announcements takes turns until it missed so many samples.
    float load = 0.8f;                       // Members take turns if the best other table serves a smaller share of the samples.
    float margin = 1.2f;                    // Turns are blind, so their value must be so many times larger.
    bool tight = true;                      // Room for the clock error since the Beacon, not over the longest span.
    uint8_t turnStart = 0, turnRound = 0;   // Where the last span ended.
    float steady = 0.15f; // Expected samples of an irregular Client between two of its steady slots. 0: no steady slots.
    float steadyMax = 32; // Longest mean period in frames that gets steady slots.
    float defer = 0;      // No poll of another irregular Client before this many samples are expected.
    float open = 2.5f;    // Open slots kept free in a frame for each sample expected there from irregular Clients.
    float time = 0.6f;    // And at most this share of the time of a frame beside the open slots. 0: no limit.
    float fill = 0.9f;    // Steady slots take at most this share of the slots of a span. 0: no limit.
    bool drain = true;    // A Client with older records and a period below two rests gets its slots one rest apart (ERR-291),
                          // unless the table is crowded.
};

// Beside ds::Client the Gateway knows sent, the frame of the last DATA of each Client or 0. The functions:
// sf(p) SF of the next DATA, rest(sf) frames between two DATA of one Client by its own transmit-time limit,
// backlog(p) older records wait, gap(air) frames from a Beacon of this airtime to the next one by the limit of the Gateway.
template <class Sf, class Rest, class Backlog, class Gap>
class Builder {
public:
    Builder(const ds::Client* clients, const uint32_t* sent, uint16_t count, uint8_t ceiling, bool useHint,
            Sf sf, Rest rest, Backlog backlog, Gap gap, const Rules& rules = {})
        : clients_(clients), sent_(sent), count_(count), ceiling_(ceiling), useHint_(useHint), sf_(sf), rest_(rest),
          backlog_(backlog), gap_(gap), rules_(rules) {}

    void build(Table& table, uint32_t frame, uint16_t turn, Feedback back) {
        drain_ = rules_.drain;
        // In a crowded table more slots for the older records of some Clients would leave others without one.
        if (!select(table, frame, turn, back) && drain_) {
            drain_ = false;
            select(table, frame, turn, back);
        }
    }

private:
    // False, without a table, if a Client drains although the best table leaves out much of the known demand.
    bool select(Table& table, uint32_t frame, uint16_t turn, Feedback back) {
        table.reset();
        frame_ = frame;
        turn_ = turn;
        for (uint16_t p = 0; p < count_; ++p) dataSf_[p] = sf_(uint8_t(p));
        for (uint8_t sf = phy::dataSf; sf <= phy::maxDataSf; ++sf) {
            spacing_[sf - phy::dataSf] = std::max<uint32_t>(1, rest_(sf));
            length_[sf - phy::dataSf] = bf::slotUs({0, sf, ceiling_});
        }
        reserve_ = kReserved * reservedSlotUs(ceiling_);
        shortest_ = UINT32_MAX;
        for (uint16_t p = 0; p < count_; ++p) shortest_ = std::min(shortest_, length_[dataSf_[p] - phy::dataSf]);
        prepare();
        // With n slots in the F frames to the next Beacon a Client waits in proportion to F / n for a slot, and a loss
        // costs in proportion to F. So the table with the largest n / F^2 is taken. A table that serves every known sample
        // ends the search, because a longer one adds only slots for later samples. Within kShortSpan it also wins: a
        // shorter table that leaves samples out has more Beacons and less time for DATA, and its queue would grow.
        float load = 0;
        steadyRate_ = steadyUs_ = 0;
        uint32_t longest = 0;
        for (uint16_t p = 0; p < count_; ++p) if (steady(p)) {
            longest = std::max(longest, length_[dataSf_[p] - phy::dataSf] + kClockGuardUs);
            steadyRate_ += clients_[p].rate;
            steadyUs_ += clients_[p].rate * float(length_[dataSf_[p] - phy::dataSf] + kClockGuardUs);
        }
        for (uint16_t p = 0; p < count_; ++p)
            if (clients_[p].irregular() && !clients_[p].silent() && !steady(p)) load += clients_[p].rate;
        // A frame without a Beacon keeps room for the longest steady slot. Otherwise the open slots could refuse all of them.
        const uint32_t taken = bf::calendarUs(0, reserve_ + longest);
        const uint32_t most = taken < kFrameUs ? (kFrameUs - taken) / openSlotUs(ceiling_) : 0;
        open_ = std::min(uint32_t(std::min(8.0f, std::ceil(rules_.open * load))), longest ? most : 8) * openSlotUs(ceiling_);
        struct Choice {
            uint8_t frames = 0;
            bool repeat = false, pause = false;
            float value = 0;
            uint8_t slots = 0;
            bool complete = false;
        } best;
        uint8_t bestCycle = 0;
        bool bestTurns = false;
        cycle_ = 0;
        turns_ = false;
        bool ready = false;  // The table is the best one.
        const auto attempt = [&](uint8_t frames, bool repeat, bool pause) {
            // A table that cannot win needs no work, unless it could be complete and so end the search.
            if (best.frames && mostSlots(frames) / (float(frames) * float(frames)) <= best.value &&
                ((frames > kShortSpan && (repeat || !rules_.repeat)) || turns_ || crowdedBy(frames))) return;
            repeat_ = repeat;
            ready = false;
            if (!this->known(table, frames, back, pause)) return;
            const auto gap = float(std::max<uint32_t>(frames, gapOf(beaconBytes(table.bits(), frames, back))));
            const float value = (turns_ ? gain_ : float(table.slots)) / (gap * gap);
            if (!best.frames || value > best.value || (table.complete && frames <= kShortSpan)) best = {frames, repeat, pause, value, table.slots, table.complete}, bestCycle = cycle_, bestTurns = turns_, ready = true;
        };
        for (const bool repeat : {false, true}) {
            if (repeat && (table.complete || !rules_.repeat)) break;
            for (uint8_t frames = rules_.minFrames; frames <= rules_.maxFrames && !table.complete;
                 frames = uint8_t(frames + (frames < kEveryLength || frames + 1 == rules_.maxFrames ? 1 : 2)))
                attempt(frames, repeat, false);
            // Under a strict limit a larger table with a pause after the longest span can be better.
            if (!table.complete) attempt(rules_.maxFrames, repeat, true);
        }
        // Without announcements a table can be complete without serving demand, so still consider a compact list.
        float need = 0;
        unsigned known = 0, all = 0;
        if (rules_.group) for (uint16_t p = 0; p < count_; ++p) {
            if (clients_[p].silent() && (clients_[p].knownDue() || clients_[p].missed >= rules_.quiet)) continue;
            if (servesIrregular(p)) continue;
            all += clients_[p].delivered();
            if (announced(p)) ++known, need += 1 / std::max(cycle(p), float(spacing_[dataSf_[p] - phy::dataSf]));
        }
        const bool random = random_ = 2 * known < all;
        // Members can take turns, and nobody drains, if the best table serves too small a share of the samples.
        const auto crowded = [&] { return !best.complete && float(best.slots) < rules_.load * need * float(best.frames); };
        // Keep the ordinary table when it already serves all known demand.
        if (rules_.group && (random || !best.complete)) {
            const auto search = [&](bool same) {
                table.complete = false;
                for (uint8_t frames = rules_.minFrames; frames <= rules_.maxFrames && !table.complete;
                     frames = uint8_t(frames + (frames < kEveryLength || frames + 1 == rules_.maxFrames ? 1 : 2))) {
                    if (same) cycle_ = frames;
                    attempt(frames, true, false);
                }
                if (turns_ && !bestTurns) attempt(rules_.maxFrames, true, true);
            };
            if (rules_.group & 1) {
                if ((cycle_ = common())) search(false);
                search(true);
                cycle_ = 0;
            }
            if (rules_.group & 2) {
                if (crowded() || random) {
                    const auto old = best;
                    const auto oldCycle = bestCycle;
                    if (random) best = {};
                    best.value *= rules_.margin;
                    turns_ = true;
                    ready = false;
                    search(false);
                    if (!bestTurns) best = old, bestCycle = oldCycle, ready = false;
                }
            }
        }
        repeat_ = best.repeat;
        cycle_ = bestCycle;
        turns_ = bestTurns;
        if (drain_ && rules_.group && crowded())
            for (uint16_t p = 0; p < count_; ++p) if (drains(p)) return false;
        if (!ready) this->known(table, best.frames, back, best.pause);
        if (!turns_) {
            others(table);
            older(table);
            if (!best.pause) probe(table);
        }
        // By frame, equal ones in their order. std::stable_sort would take memory from the heap on the board.
        for (uint8_t i = 1; i < table.n; ++i)
            for (uint8_t k = i; k && earlier(table.entries[k], table.entries[k - 1]); --k) std::swap(table.entries[k], table.entries[k - 1]);
        return true;
    }

    // The bitmap has no order, so members of one frame come in the order of the registry.
    static bool earlier(const Slot& a, const Slot& b) {
        if (a.offset != b.offset) return a.offset < b.offset;
        return a.group != b.group ? b.group : a.group && a.position < b.position;
    }
    bool start(Table& table, uint8_t frames, Feedback back, bool pause) {
        // The Gateway limit and the packet limit leave most_ bits for the entries.
        constexpr int kFull = tableBits(kEntries, kEntries), kLeast = tableBits(1, 0);
        const int fixed = 43 + back.extra + frames + back.slots + (back.open ? 8 * back.open + kMaxFrames : 0);
        const int bytes = int(pause ? kRadioPacketLimit : longest(frames)) - int(bf::kBeaconOverhead) - int(1 + bf::kTagEchoBytes) * back.echoes;
        const int bits = std::min(kFull, 8 * bytes - fixed);
        if (kFull - (kFull - bits + 7) / 8 * 8 < kLeast) return false;
        most_ = uint16_t(bits);
        table.reset();
        table.list.bytes = uint8_t((count_ + 7) / 8);
        in_[0] = in_[1] = 0;
        table.frames = frames;
        beacon_ = beaconAir(most_, frames, back);
        share_ = std::max(rules_.steady, rules_.fill > 0 ? steadyRate_ * frames / (rules_.fill * kSlots) : 0.0f);
        if (rules_.time > 0 && steadyUs_ > 0) share_ = std::max(share_, steadyUs_ / (rules_.time * float(kFrameUs - open_ - reserve_ - beacon_ / frames)));
        std::fill(std::begin(used_), std::end(used_), 0);
        std::fill(std::begin(number_), std::end(number_), 0);
        std::fill(std::begin(has_), std::end(has_), 0);
        return true;
    }

    // What each table needs of a Client. It does not change during the search.
    void prepare() {
        std::fill(std::begin(gaps_), std::end(gaps_), 0);
        std::fill(std::begin(announced_), std::end(announced_), 0);
        std::fill(std::begin(steady_), std::end(steady_), 0);
        for (uint16_t p = 0; p < count_; ++p) {
            const auto& c = clients_[p];
            if (useHint_ && c.knownDue() && !c.silent()) announced_[p / 64] |= uint64_t{1} << (p % 64);
            if (servesIrregular(p) && !c.knownDue() && !c.silent() && cycle(p) <= rules_.steadyMax) steady_[p / 64] |= uint64_t{1} << (p % 64);
            step_[p] = uint8_t(std::min<uint32_t>(kNeverStep, std::max<uint32_t>(uint32_t(std::ceil(cycle(p) - 0.1f)), spacing_[dataSf_[p] - phy::dataSf])));
            if (drains(p)) step_[p] = uint8_t(std::min(kNeverStep, spacing_[dataSf_[p] - phy::dataSf]));  // A rest can be longer than 255 frames.
            const auto tier = priority(p, 0).tier;
            first_[p] = tier == 3 ? kOverdue : tier == 2 ? 0 : announced(p)
                ? int16_t(std::clamp<int32_t>(int32_t(c.nextDue - frame_), -kNever, kNever)) : kNever;
        }
    }
    // Frames to the next Beacon by the limit of the Gateway after one of this size.
    uint32_t gapOf(size_t bytes) {
        auto& gap = gaps_[bytes - bf::kBeaconOverhead];
        if (!gap) gap = std::max<uint32_t>(1, gap_(multiclient::airAtSf(bytes, multiclient::kControlSf)));
        return gap;
    }
    // The largest Beacon that the limit allows once in so many frames, or a size without any content.
    size_t longest(uint8_t frames) {
        size_t low = bf::kBeaconOverhead, high = kRadioPacketLimit;
        while (low < high) {
            const auto middle = (low + high + 1) / 2;
            if (gapOf(middle) <= frames) low = middle;
            else high = middle - 1;
        }
        return low;
    }

    // No table of this length has more slots.
    float mostSlots(uint8_t frames) const {
        const auto each = std::min<uint32_t>(kFrameSlots, kFrameUs / (shortest_ + guardUs(0)));
        return float(std::min<uint32_t>(cycle_ || turns_ ? kGroupSlots : kSlots, frames * each));
    }
    // More Clients need a slot in the span than a table without a list has entries, so it cannot be complete.
    bool crowdedBy(uint8_t frames) const {
        if (cycle_) return false;
        unsigned n = 0;
        for (uint16_t p = 0; p < count_; ++p) n += first_[p] == kOverdue || (first_[p] < frames && !steady(p));
        return n > kEntries;
    }

    static unsigned listed(const Table& table) { return table.n - (table.turns ? 0u : table.members); }  // Entries outside the list.
    bool fits(const Table& table, bool repeats) const {
        // The length of the table and the sign of a list share 7 bits.
        return listed(table) < (table.members ? bf::v10::kListEntries : kEntries) && tableBits(listed(table) + 1u, table.repeats + repeats) + table.listBits <= most_;
    }
    bool full(const Table& table) const { return !fits(table, false); }

    // The list: form 2, frames of the cycle 5, bytes of the bitmap 5, and the bitmap. The length n of the table has free
    // codes that announce a list, so other Beacons do not grow.
    unsigned listHead() const { return 12 + 8 * ((count_ + 7u) / 8); }
    static constexpr unsigned width(unsigned cycle) { return Table::List::width(cycle); }
    bool member(uint8_t p) const { return in_[p / 64] >> (p % 64) & 1; }
    uint8_t step(uint8_t p) const { return step_[p]; }
    // The most common period of the announced samples that repeats in a span.
    uint8_t common() const {
        uint8_t number[kMaxFrames]{}, best = 0;
        for (uint16_t p = 0; p < count_; ++p) if (announced(p) && step(uint8_t(p)) < kMaxFrames) ++number[step(uint8_t(p))];
        for (uint8_t c = 2; c < kMaxFrames; ++c) if (number[c] > 2 && number[c] > number[best]) best = c;
        return best;
    }

    uint32_t guardUs(uint8_t f) const { return rules_.tight ? bf::v10::tableGuardUs(f) : kClockGuardUs; }
    uint32_t slotUs(uint8_t p, uint8_t f) const { return length_[dataSf_[p] - phy::dataSf] + guardUs(f); }
    // A slot of this length fits beside the slots of the frame and the reserved ones.
    bool room(uint8_t f, uint32_t us) const { return bf::calendarUs(f ? 0 : beacon_, used_[f] + us + reserve_) <= kFrameUs; }
    // Neither an entry nor a member finds a place in this table any more.
    bool closed(const Table& table) const {
        return table.slots >= cap_ || (full(table) && (!cycle_ || !fitsMember(table)));
    }
    bool fitsMember(const Table& table) const {
        return listed(table) <= bf::v10::kListEntries &&
            tableBits(listed(table), table.repeats) + table.listBits + (table.members ? 0 : listHead()) + 2 + width(cycle_) <= most_;
    }
    // Clients that could have a slot here. Each kind of entry begins with one in this frame.
    bool possible(uint8_t f, uint8_t p) const {
        const auto rest = steady(p) ? 1u : spacing_[dataSf_[p] - phy::dataSf];
        if (!steady(p) && sent_[p] && frame_ + f - sent_[p] < rest) return false;
        return !(has_[p] & near(f, rest)) && room(f, slotUs(p, f) + (clients_[p].irregular() ? open_ : 0));
    }

    // The frames less than rest frames away from this one.
    static uint32_t near(uint8_t frame, uint32_t rest) {
        if (rest > kMaxFrames) return UINT32_MAX;
        const uint64_t bits = (uint64_t{1} << (2 * rest - 1)) - 1;
        return uint32_t(frame + 1u >= rest ? bits << (frame + 1u - rest) : bits >> (rest - frame - 1u));
    }

    // One entry: a slot in the frame offset, and with every > 0 in each every-th frame after it.
    bool put(Table& table, uint8_t offset, uint8_t p, uint8_t every = 0, bool spare = false, bool group = false) {
        const auto bits = uint16_t(group ? (table.members ? 0 : listHead()) + 2 + width(cycle_) : 0);
        // Overdue Clients come first. If they need more entries than a list leaves, there is no list.
        if (group ? !fitsMember(table) : !fits(table, every > 0)) return false;
        const auto rest = steady(p) ? 1u : spacing_[dataSf_[p] - phy::dataSf];
        if (!steady(p) && sent_[p] && frame_ + offset - sent_[p] < rest) return false;
        const uint8_t step = every ? every : kMaxFrames;
        const uint32_t open = !forced_ && clients_[p].irregular() ? open_ : 0;
        uint8_t slots = 0;
        for (uint8_t g = offset; g < table.frames; g = uint8_t(g + step), ++slots) {
            if (number_[g] == kFrameSlots || table.slots + slots == cap_) return false;
            if (has_[p] & near(g, rest)) return false;
            if (!room(g, slotUs(p, g) + open)) return false;
        }
        for (uint8_t g = offset; g < table.frames; g = uint8_t(g + step)) {
            used_[g] += slotUs(p, g);
            ++number_[g];
            has_[p] |= uint32_t{1} << g;
        }
        table.entries[table.n++] = {p, dataSf_[p], offset, every, group, spare};
        table.slots = uint8_t(table.slots + slots);
        if (group) {
            ++table.members;
            table.cycle = cycle_;
            table.listBits = uint16_t(table.listBits + bits);
            in_[p / 64] |= uint64_t{1} << (p % 64);
        } else {
            table.repeats = uint8_t(table.repeats + (every > 0));
        }
        return true;
    }
    // In a table with repeats a Client whose period is known gets a slot after each of its samples.
    bool place(Table& table, uint8_t offset, uint8_t p) {
        if (steady(p) && offset + turnOf(p) < table.frames) {
            return put(table, offset, p, turnOf(p));
        }
        if (cycle_ && announced(p) && !member(p) && offset < cycle_) {
            const bool once = offset + std::min(step(p), cycle_) >= table.frames;
            if ((once || step(p) == cycle_) && put(table, offset, p, once ? 0 : cycle_, false, true)) return true;
        }
        if (repeat_ && announced(p)) {
            const uint32_t every = step_[p];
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
        cap_ = cycle_ || turns_ ? kGroupSlots : kSlots;
        if (!fill(table, frames, back, pause)) return false;
        if (turns_ || table.members) return true;
        // The Beacon carries more than kSlots only with a list, and no Client entered it.
        cap_ = kSlots;
        return table.slots <= kSlots || fill(table, frames, back, pause);
    }
    bool fill(Table& table, uint8_t frames, Feedback back, bool pause) {
        if (!start(table, frames, back, pause)) return false;
        bool left = false;
        uint16_t n = 0;
        if (turns_ && !gather(table)) return false;
        for (uint16_t p = 0; p < count_; ++p) {
            due_[p] = first_[p];
            if (due_[p] == kOverdue) {
                due_[p] = kNever;
                score_[p] = {uint16_t(turn_ - clients_[p].lastTurn), 3, 0};
                order_[n++] = uint8_t(p);
            } else if (turns_ && member(uint8_t(p))) due_[p] = kNever;
            else if (steady(p)) {
                const auto turn = turnOf(p);
                due_[p] = int16_t(std::clamp<int32_t>(int32_t(clients_[p].lastPoll + turn - frame_), 0, turn - 1));
            }
        }
        sort(n);
        forced_ = true;
        for (uint16_t i = 0; i < n; ++i) if (!placeFirst(table, order_[i])) left = true;
        forced_ = false;
        if (turns_ && left) return false;  // Turns only beside all Clients that waited too long.
        for (uint16_t i = 0; i < table.n; ++i) served(table.entries[i], frames);
        bool late = false;  // A Client whose sample is due has no slot at the end of the span.
        for (uint8_t f = 0; f < frames; ++f) {
            const bool end = closed(table);
            const auto until = end ? uint8_t(frames - 1) : f;
            const bool any = !end && number_[f] < kFrameSlots;
            n = 0;
            late = false;
            for (uint16_t p = 0; p < count_; ++p) {
                if (due_[p] > until) continue;
                if (any && possible(f, uint8_t(p))) order_[n++] = uint8_t(p);
                else late = true;
            }
            if (end) break;
            if (n > 1) {
                for (uint16_t i = 0; i < n; ++i) {
                    const auto p = order_[i];
                    if (has_[p]) score_[p] = {uint16_t(turn_ - clients_[p].lastTurn), 1, std::sqrt(clients_[p].rate) * (clients_[p].delivery / 255.0f)};
                    else score_[p] = priority(p, f);
                    if (rules_.order == Order::REQUEST && score_[p].tier == 1) score_[p].index = float(2 * kNever - due_[p]);
                }
                sort(n);
            }
            const auto before = table.n;
            for (uint16_t i = 0; i < n; ++i) if (!place(table, f, order_[i])) late = true;
            for (auto i = before; i < table.n; ++i) served(table.entries[i], frames);
        }
        table.complete = !left && !late;
        if (turns_) {
            // The Client knows the airtime of the Beacon that it heard. Nothing enters the table after this.
            walk(table, multiclient::airAtSf(beaconBytes(table.bits(), frames, back), multiclient::kControlSf));
        }
        return true;
    }

    // Members that take turns: Clients without an announcement and those with a short period. Those with a much lower
    // rate take part in every second, 4th or 8th round (one more bit for each member).
    bool gather(Table& table) {
        float most = 0, slow = 0;
        unsigned n = 0, slower = 0;
        for (uint16_t p = 0; p < count_; ++p) {
            const auto& c = clients_[p];
            if (servesIrregular(p) || uint16_t(turn_ - c.lastTurn) > kWaitBeacons) continue;
            if ((c.silent() && (c.knownDue() || c.missed >= rules_.quiet)) || (announced(p) && step(uint8_t(p)) > rules_.turnMax)) continue;
            in_[p / 64] |= uint64_t{1} << (p % 64);
            most = std::max(most, c.rate);
            ++n;
        }
        if (!n) return false;
        slow_[0] = slow_[1] = 0;
        for (uint16_t p = 0; p < count_; ++p)
            if (member(uint8_t(p)) && clients_[p].rate * 3 < most) slow_[p / 64] |= uint64_t{1} << (p % 64), slow += clients_[p].rate, ++slower;
        rounds_ = 1;
        if (slower) while (rounds_ < 8 && float(rounds_ * rounds_) * 2 * slow / float(slower) < most) rounds_ = uint8_t(2 * rounds_);
        table.turns = true;
        table.members = uint8_t(n);
        table.listBits = uint16_t(listHead() + 2 + 7 + 3 + n * (rounds_ > 1 ? 3 : 2));
        return tableBits(0, 0) + table.listBits <= most_;
    }
    void walk(Table& table, uint32_t beaconUs) {
        gain_ = table.slots;
        uint8_t last[multiclient::kPopulationLimit]{};  // Frame of the last turn plus one.
        for (uint8_t i = 0; i < 2; ++i) table.list.in[i] = in_[i], table.list.slow[i] = slow_[i];
        for (uint16_t p = 0; p < count_; ++p) table.list.sf[p] = dataSf_[p];
        table.list.form = Table::List::TURNS;
        table.list.rounds = rounds_;
        table.list.least = uint8_t(std::max(1, random_ ? rules_.turnMin / 2 : rules_.turnMin));
        table.list.start = rules_.turnStart;
        table.list.round = rules_.turnRound;
        const auto loads = [&](uint8_t f) { return Load{used_[f], number_[f]}; };
        const auto next = takeTurns(table.list, table.frames, table.slots, beaconUs, ceiling_, spacing_, rules_.ahead, rules_.tight, loads, [&](uint8_t p, uint8_t f) {
            const auto& c = clients_[p];
            const float gap = last[p] ? float(f + 1 - last[p]) : std::min(float(kNever), float(frame_ + f - c.lastPoll));
            gain_ += announced(p) ? std::min(1.0f, c.rate * gap) : -std::expm1(-c.rate * gap);
            last[p] = uint8_t(f + 1);
            ++table.slots;
            table.walk[table.walked++] = {p, dataSf_[p], f};
        });
        table.nextStart = next.start;
        table.nextRound = next.round;
        table.complete = false;
    }
    // Keep irregular Clients with the steady-entry rule when both builders are enabled.
    // Slow Clients in that rule use open access and stay out of the turn list as well.
    bool servesIrregular(uint16_t p) const { return rules_.steady > 0 && clients_[p].irregular(); }
    bool steady(uint16_t p) const { return steady_[p / 64] >> (p % 64) & 1; }
    uint8_t turnOf(uint16_t p) const { return uint8_t(std::clamp(std::lround(share_ * cycle(p)), 1l, 31l)); }
    bool announced(uint16_t p) const { return announced_[p / 64] >> (p % 64) & 1; }

    // older() needs a full rest before and after a slot. With slots right after the samples, less than two rests apart, there is
    // no such frame, and if the period is a whole number of frames that never changes: the queue would stay full.
    bool drains(uint16_t p) const {
        return drain_ && backlog_(uint8_t(p)) && std::ceil(cycle(p) - 0.1f) < float(2 * spacing_[dataSf_[p] - phy::dataSf]);
    }

    float cycle(uint16_t p) const { return std::clamp(1 / std::max(clients_[p].rate, 1e-4f), 1.0f, float(kNever)); }

    // A Client sends its newest sample, so after a slot only a later sample needs one more. An overdue sample keeps its phase.
    void served(const Slot& slot, uint8_t frames) {
        const auto p = slot.position;
        if (!announced(p)) {
            due_[p] = kNever;
            return;
        }
        const long cycle = std::lround(this->cycle(p));
        const long last = slot.every ? slot.offset + (frames - 1 - slot.offset) / slot.every * slot.every : slot.offset;
        const long due = std::clamp<int32_t>(int32_t(clients_[p].nextDue - frame_), -kNever, kNever);
        due_[p] = int16_t(std::min<long>(kNever, due > last ? due : due + cycle * (1 + (last - due) / cycle)));
        if (drains(p)) due_[p] = int16_t(std::min<long>(due_[p], last + long(spacing_[dataSf_[p] - phy::dataSf])));
    }

    // The Clients without a known sample, each once, in the first frame with room.
    void others(Table& table) {
        uint16_t n = 0;
        for (uint16_t p = 0; p < count_; ++p) {
            if (has_[p] || (useHint_ && clients_[p].knownDue())) continue;
            score_[p] = priority(p, 0);
            if (rules_.defer > 0 && score_[p].tier == 1 && clients_[p].irregular() &&
                clients_[p].rate * float(frame_ - clients_[p].lastPoll) < rules_.defer) continue;
            if (rules_.order == Order::REQUEST && score_[p].tier == 1) score_[p].index = 1;
            if (score_[p].tier) order_[n++] = uint8_t(p);
        }
        sort(n);
        for (uint16_t i = 0; i < n; ++i) if (full(table) || !placeFirst(table, order_[i])) table.complete = false;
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

    static constexpr int16_t kNever = 1000, kOverdue = 2000;
    static constexpr uint32_t kNeverStep = 250;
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
    float share_ = 0, steadyRate_ = 0, steadyUs_ = 0;  // Expected samples between two steady slots. In a frame, samples and slot time of all Clients with them.
    uint32_t open_ = 0;  // Time kept free for open slots.
    bool forced_ = false;
    uint16_t most_ = 0;  // Bits for the entries.
    bool drain_ = false;  // Rules::drain, but not in a crowded table.
    bool repeat_ = false, turns_ = false, random_ = false;
    uint8_t cycle_ = 0, rounds_ = 1;
    uint8_t cap_ = kSlots;  // Most table slots of the span.
    float gain_ = 0;
    uint64_t in_[2]{}, slow_[2]{};
    uint8_t number_[kMaxFrames]{};
    uint8_t dataSf_[multiclient::kPopulationLimit]{};
    uint32_t reserve_ = 0, shortest_ = 0;  // Time of the reserved slots in each frame. Shortest slot without its room for the clocks.
    uint64_t announced_[2]{}, steady_[2]{};
    int16_t first_[multiclient::kPopulationLimit]{};  // due_ before the first slot, or kOverdue for a Client that waited too long.
    uint8_t step_[multiclient::kPopulationLimit]{};   // Frames between two slots of a Client in a table with repeats.
    uint32_t gaps_[kRadioPacketLimit - bf::kBeaconOverhead + 1]{};  // By the content of a Beacon in bytes. 0: not computed.
    uint32_t spacing_[phy::maxDataSf - phy::dataSf + 1]{}, length_[phy::maxDataSf - phy::dataSf + 1]{};
    uint32_t has_[multiclient::kPopulationLimit]{};  // Bit f: a slot in frame f of the span.
    int16_t due_[multiclient::kPopulationLimit]{};   // Frame offset of the next known sample. Negative: it waits already.
    uint8_t order_[multiclient::kPopulationLimit]{};
    ds::Priority score_[multiclient::kPopulationLimit]{};
};
static_assert(kMaxFrames <= 32, "One bit for each frame of a span");
static_assert(beaconBytes(tableBits(1, 1), kMaxFrames, {kSlots, kOpenAcks, 1}) <= kRadioPacketLimit, "Any feedback leaves room for a slot");
}  // namespace adaptive_lora::span_schedule
