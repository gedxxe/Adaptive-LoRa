// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#pragma once

#include "multiclient_protocol.h"

namespace adaptive_lora::beacon_frame {
using namespace multiclient;

constexpr uint8_t kMaxSlots = 32;
constexpr uint8_t kMaxEchoes = 6;
constexpr uint8_t kWireVersion = 8;
constexpr uint16_t kScheduleVersion = 5;
constexpr uint8_t kMaxSpan = 3;
constexpr uint8_t kTagEchoBytes = 8;
constexpr uint8_t kDataOverhead = 49;
constexpr uint8_t kFixedBodyBytes = 7;  // Period in us, n, ackBack, m.
constexpr uint8_t kBeaconOverhead = kHeaderSize + secure::epochBytes + secure::signatureBytes;
constexpr uint32_t kPrepareUs = kBeaconSealLeadUs;
constexpr uint32_t kVerifyGapUs = kAfterControlUs;
constexpr uint32_t kTailUs = 400000;
constexpr uint32_t kSinkBudgetUs = 20000;  // Model budget, NOT MEASURED.
constexpr uint32_t kRxWorkUs = secure::cryptoTxBudgetUs + kSinkBudgetUs;
// Slot guard of wire v8, the part of a slot beside its airtime: launch window, decryption with hand-over, retune.
constexpr uint32_t kDataSlotGuardUs = kLaunchUs + kRxWorkUs + kRetuneLeadUs;
constexpr uint32_t kRestartHoldUs = kAdaptivePeriodUs + kSlotGuardUs;

struct Entry {
    uint8_t position = 0;
    uint8_t sf = kBaseSf;
    uint8_t ceiling = 1;
};
struct Echo {
    uint8_t slot = 0;
    uint8_t tag[kTagEchoBytes]{};
};
struct Beacon {
    uint32_t periodUs = kAdaptivePeriodUs;
    uint8_t n = 0, m = 0, e = 0, ackBack = 0;
    uint32_t bitmap = 0;
    Entry entries[kMaxSlots]{};
    Echo echoes[kMaxEchoes]{};
};

constexpr size_t bodyBytes(unsigned n, unsigned m, unsigned e) {
    return kFixedBodyBytes + 2 * n + (m + 7) / 8 + (1 + kTagEchoBytes) * e;
}
constexpr size_t beaconBytes(unsigned n, unsigned m, unsigned e) {
    return kBeaconOverhead + bodyBytes(n, m, e);
}
constexpr bool fits(unsigned n, unsigned m, unsigned e) {
    return n <= kMaxSlots && m <= kMaxSlots && e <= kMaxEchoes && e <= m &&
        beaconBytes(n, m, e) <= kRadioPacketLimit;
}
constexpr uint32_t slotBit(unsigned slot) { return uint32_t{1} << slot; }
constexpr uint32_t slotMask(unsigned n) { return n == kMaxSlots ? UINT32_MAX : slotBit(n) - 1; }
constexpr uint32_t beaconAir(unsigned n, unsigned m, unsigned e) {
    return airAtSf(beaconBytes(n, m, e), kControlSf);
}
constexpr uint32_t dataAir(uint8_t bytes, uint8_t sf) {
    return airAtSf(kDataOverhead + bytes, sf);
}
constexpr bool validEntry(const Entry& entry) {
    return entry.position < kPopulationLimit && entry.sf >= kBaseSf && entry.sf <= phy::maxDataSf &&
        entry.ceiling >= 1 && entry.ceiling <= 64;
}
constexpr uint32_t slotUs(const Entry& entry) {
    return beacon_frame::dataAir(entry.ceiling, entry.sf) + kDataSlotGuardUs;
}
constexpr uint32_t calendarUs(uint32_t air, uint32_t slotsUs) {
    // Reserve Beacon launch spread, Client verification, and the next Beacon's preparation.
    return kBeaconLaunchUs + air + kVerifyGapUs + slotsUs + kTailUs + kPrepareUs;
}
constexpr bool later(uint32_t frame, uint32_t before) {
    const auto gap = frame - before;
    return gap != 0 && gap < (uint32_t{1} << 31);
}
constexpr bool validPeriod(uint32_t period) {
    return period >= kAdaptivePeriodUs && period <= kMaxSpan * kAdaptivePeriodUs &&
        period % kAdaptivePeriodUs == 0;
}

inline bool valid(const Beacon& beacon) {
    if (!validPeriod(beacon.periodUs) || !fits(beacon.n, beacon.m, beacon.e) ||
        (beacon.ackBack == 0) != (beacon.m == 0) || (beacon.bitmap & ~slotMask(beacon.m))) return false;
    bool seen[kPopulationLimit]{};
    for (uint8_t i = 0; i < beacon.n; ++i) {
        const auto& entry = beacon.entries[i];
        if (!validEntry(entry) || seen[entry.position]) return false;
        seen[entry.position] = true;
    }
    uint32_t echoed = 0;
    for (uint8_t i = 0; i < beacon.e; ++i) {
        const auto slot = beacon.echoes[i].slot;
        if (slot >= beacon.m || !(beacon.bitmap & slotBit(slot)) || (echoed & slotBit(slot))) return false;
        echoed |= slotBit(slot);
    }
    return true;
}

inline uint32_t slotsUs(const Beacon& beacon) {
    uint32_t us = 0;
    for (uint8_t i = 0; i < beacon.n; ++i) us += slotUs(beacon.entries[i]);
    return us;
}

inline bool validCalendar(const Beacon& beacon) {
    return valid(beacon) && calendarUs(beaconAir(beacon.n, beacon.m, beacon.e), slotsUs(beacon)) <= beacon.periodUs;
}

constexpr bool airAllowed(const regulatory::AccessRules& rules, uint32_t air) {
    return (!rules.duty.active() || regulatory::frameAdmissionFits(rules.duty.limitUs, air, kTxTimeoutUs)) &&
        (!rules.dwell.active() || regulatory::frameAdmissionFits(rules.dwell.limitUs, air, kTxTimeoutUs));
}

constexpr const char* admissionError(const regulatory::AccessRules& gateway, const regulatory::AccessRules& client,
                                     uint8_t ceiling, uint8_t maxSf) {
    const auto beacon = beaconAir(1, 1, 1);
    if (!validEntry({0, maxSf, ceiling}) || calendarUs(beacon, slotUs({0, maxSf, ceiling})) > kAdaptivePeriodUs)
        return "schedule_invalid_network";
    if (!airAllowed(gateway, beacon)) return "schedule_gateway_frame_exceeds_access_rule";
    if (!airAllowed(client, dataAir(ceiling, maxSf))) return "schedule_client_frame_exceeds_access_rule";
    return nullptr;
}

inline size_t encode(const Beacon& beacon, uint8_t* out, size_t capacity) {
    const auto size = bodyBytes(beacon.n, beacon.m, beacon.e);
    if (!out || capacity < size || !valid(beacon)) return 0;
    put32(out, beacon.periodUs);
    out[4] = beacon.n;
    out[5] = beacon.ackBack;
    out[6] = beacon.m;
    size_t at = kFixedBodyBytes;
    for (uint8_t i = 0; i < beacon.n; ++i) {
        const auto& entry = beacon.entries[i];
        out[at++] = entry.position;
        out[at++] = uint8_t((entry.sf - kBaseSf) << 6) | (entry.ceiling - 1);
    }
    for (unsigned i = 0; i < unsigned(beacon.m + 7) / 8; ++i)
        out[at++] = uint8_t(beacon.bitmap >> (8 * i));
    for (uint8_t i = 0; i < beacon.e; ++i) {
        out[at++] = beacon.echoes[i].slot;
        for (const auto byte : beacon.echoes[i].tag) out[at++] = byte;
    }
    return at;
}

inline bool decode(const uint8_t* in, size_t size, Beacon& beacon) {
    if (!in || size < kFixedBodyBytes || size > kRadioPacketLimit - kBeaconOverhead) return false;
    Beacon body;
    body.periodUs = get32(in);
    body.n = in[4];
    body.ackBack = in[5];
    body.m = in[6];
    const auto base = bodyBytes(body.n, body.m, 0);
    if (size < base || (size - base) % (1 + kTagEchoBytes)) return false;
    body.e = uint8_t((size - base) / (1 + kTagEchoBytes));
    if (!fits(body.n, body.m, body.e)) return false;
    size_t at = kFixedBodyBytes;
    for (uint8_t i = 0; i < body.n; ++i) {
        const auto position = in[at++];
        const auto packed = in[at++];
        body.entries[i] = {position, uint8_t(kBaseSf + (packed >> 6)), uint8_t(1 + (packed & 63))};
    }
    for (unsigned i = 0; i < unsigned(body.m + 7) / 8; ++i)
        body.bitmap |= uint32_t(in[at++]) << (8 * i);
    for (uint8_t i = 0; i < body.e; ++i) {
        body.echoes[i].slot = in[at++];
        for (auto& byte : body.echoes[i].tag) byte = in[at++];
    }
    if (!valid(body)) return false;
    beacon = body;
    return true;
}
}  // namespace adaptive_lora::beacon_frame

namespace adaptive_lora::beacon_frame::v10 {
constexpr uint8_t kWireVersion = 11;
constexpr uint16_t kScheduleVersion = 8;
constexpr uint8_t kMaxEntries = 64;  // Table entries of one Beacon.
constexpr uint8_t kListEntries = 62; // Beside a list, because 7 bits hold both numbers.
constexpr uint8_t kPlainSlots = 128; // Table slots of one span without a list, with the repeats.
constexpr uint8_t kMaxSlots = 216;   // And with a list.
constexpr uint8_t kMaxFrameSlots = 32;
constexpr uint8_t kMaxOpen = 31;
constexpr uint8_t kOpenBase = kMaxSlots;  // A slot number is one byte: 216 table slots, 30 open slots, 2 reserved ones.
constexpr uint8_t kReservedOpenBase = kOpenBase + 30;
constexpr uint8_t kReservedOpen = 2;
constexpr uint8_t kMaxFrames = 32;
constexpr uint8_t kMaxClientAttempts = 2 * kMaxFrames;
constexpr uint8_t kMinFrames = 2;
constexpr uint32_t kFrameUs = 7500000;
constexpr uint32_t kClockGuardUs = 48000;  // Over the longest span. A table slot has the share since its Beacon.
constexpr uint32_t kOpenEndUs = kFrameUs - kTailUs - kPrepareUs - kBeaconLaunchUs;

struct OpenAck {
    uint8_t position = 0;
    uint8_t frame = 0;
};

// One bit for each table slot of a span.
struct SlotMap {
    uint64_t words[4]{};
    constexpr bool has(unsigned slot) const { return slot < kMaxSlots && ((words[slot / 64] >> (slot % 64)) & 1u); }
    void set(unsigned slot) { words[slot / 64] |= uint64_t{1} << (slot % 64); }
    uint8_t count() const {
        uint8_t bits = 0;
        for (auto word : words) for (; word; word &= word - 1) ++bits;
        return bits;
    }
    bool below(unsigned n) const {  // No bit at n or above.
        for (unsigned i = 0; i < 4; ++i)
            if (words[i] & (n >= 64 * (i + 1) ? 0 : n > 64 * i ? ~uint64_t{0} << (n % 64) : ~uint64_t{0})) return false;
        return true;
    }
};

// A compact list of Clients beside the entries: one bit for each place of the registry. In the form FIRST each member has
// a slot in frame first[p] and in each cycle-th frame after it. In the form TURNS the members take turns through the room
// that the entries leave (span_schedule::takeTurns()).
struct List {
    enum Form : uint8_t { NONE, FIRST, TURNS };
    uint8_t form = NONE, bytes = 0;  // Bytes of the bitmap on air.
    uint8_t cycle = 2;               // FIRST.
    // TURNS: a slow member takes part in every rounds-th round. At least so many frames between two turns of a member.
    // The place and the round where the turns begin.
    uint8_t rounds = 1, least = 1, start = 0, round = 0;
    uint64_t in[2]{}, slow[2]{};
    uint8_t sf[kPopulationLimit]{}, first[kPopulationLimit]{};

    static constexpr bool has(const uint64_t* bits, uint8_t p) { return bits[p / 64] >> (p % 64) & 1; }
    static void set(uint64_t* bits, uint8_t p) { bits[p / 64] |= uint64_t{1} << (p % 64); }
    bool member(uint8_t p) const { return has(in, p); }
    unsigned members() const {
        unsigned count = 0;
        for (auto word : in) for (; word; word &= word - 1) ++count;
        return count;
    }
    static constexpr unsigned width(unsigned cycle) { unsigned w = 0; while ((1u << w) < cycle) ++w; return w; }
    unsigned bits() const {
        if (form == NONE) return 0;
        const unsigned each = 2 + (form == FIRST ? width(cycle) : rounds > 1 ? 1 : 0);
        return 12 + 8u * bytes + (form == TURNS ? 12 : 0) + each * members();
    }
};
// How the Clients that heard no Beacon for long use the rescue slot (ADR-122): in each frame or in every 3rd, and with a
// chance of 1/2, 1/4, 1/8 or 1/16. A Client keeps the rule of the last Beacon that it accepted.
struct RescueRule {
    static constexpr unsigned kBits = 3, kOftenPercent = 10, kSeldomPercent = 5, kLoad = 2;
    bool often = false;
    uint8_t shift = 0;  // The chance is 1 / (2 << shift).
    constexpr uint8_t choices() const { return uint8_t(2u << shift); }
    // About kLoad of the silent Clients send in one slot. The limits of often differ: with 11 to 20 known
    // Clients one silent Client does not change it, with 10 or fewer it sets it. span_schedule::rescueRule() counts them.
    static constexpr RescueRule next(RescueRule last, unsigned known, unsigned silent) {
        RescueRule rule;
        rule.often = known && silent * 100 >= (last.often ? kSeldomPercent : kOftenPercent) * known;
        while (rule.shift < 3 && silent > kLoad * rule.choices()) ++rule.shift;
        return rule;
    }
};
// Frames between two DATA of one Client at SF7 to SF10 by the transmit-time limit that all Clients share. It is not on
// air. Each side takes it from its own rules, and the turns need it.
struct Rest {
    uint32_t frames[phy::maxDataSf - phy::dataSf + 1]{1, 1, 1, 1};
};

// count[f] entries have their first slot in frame f. An entry with every > 0 has one more in each every-th frame after it.
struct Beacon {
    uint8_t n = 0, frames = kMinFrames, ceiling = 1, ackBack = 0, m = 0, o = 0, e = 0;
    SlotMap bitmap;
    Entry entries[kMaxEntries]{};
    uint8_t every[kMaxEntries]{};
    uint8_t count[kMaxFrames]{};
    OpenAck open[kMaxOpen]{};
    Echo echoes[kMaxEchoes]{};
    List list;
    RescueRule rescue;
    Rest rest;
};

struct TableSlot {
    static constexpr uint8_t kMember = UINT8_MAX;
    uint8_t position = 0, sf = kBaseSf, entry = kMember;  // The entry, or kMember for a slot of the list.
};

struct FrameSlots {
    uint32_t firstUs = 0;
    uint32_t firstOpenUs = 0;
    uint8_t first = 0, count = 0, open = 0;  // The table slots first to first + count - 1 are in this frame.
    TableSlot slots[kMaxFrameSlots]{};
};

constexpr unsigned kHeaderBits = 43 + RescueRule::kBits;
// repeats: entries with every > 0. Only a table that has one spends a bit for each entry on it. list: bits of the list.
constexpr size_t bodyBytes(unsigned n, unsigned repeats, unsigned frames, unsigned m, unsigned o, unsigned e, unsigned list = 0) {
    const auto openBits = o ? 8 * o + kMaxFrames : 0;
    return (kHeaderBits + 10 * n + (repeats ? n + 5 * repeats : 0) + frames + list + m + openBits + 7) / 8 + (1 + kTagEchoBytes) * e;
}
constexpr size_t beaconBytes(unsigned n, unsigned repeats, unsigned frames, unsigned m, unsigned o, unsigned e, unsigned list = 0) {
    return kBeaconOverhead + v10::bodyBytes(n, repeats, frames, m, o, e, list);
}
constexpr bool fits(unsigned n, unsigned repeats, unsigned frames, unsigned m, unsigned o, unsigned e, unsigned list = 0) {
    return n <= (list ? kListEntries : kMaxEntries) && repeats <= n && frames >= kMinFrames && frames <= kMaxFrames && m <= kMaxSlots &&
        o <= kMaxOpen && e <= kMaxEchoes && e <= m + o && v10::beaconBytes(n, repeats, frames, m, o, e, list) <= kRadioPacketLimit;
}
constexpr uint32_t beaconAir(unsigned n, unsigned repeats, unsigned frames, unsigned m, unsigned o, unsigned e, unsigned list = 0) {
    return airAtSf(v10::beaconBytes(n, repeats, frames, m, o, e, list), kControlSf);
}
inline unsigned repeats(const Beacon& beacon) {
    unsigned count = 0;
    for (unsigned i = 0; i < beacon.n && i < kMaxEntries; ++i) count += beacon.every[i] > 0;
    return count;
}
inline uint32_t beaconAir(const Beacon& beacon) {
    return v10::beaconAir(beacon.n, v10::repeats(beacon), beacon.frames, beacon.m, beacon.o, beacon.e, beacon.list.bits());
}
constexpr uint32_t spanSlotUs(const Entry& entry) { return beacon_frame::slotUs(entry) + kClockGuardUs; }
// Room for the clock error of both directions from the Beacon to the end of frame offset of its span.
constexpr uint32_t tableGuardUs(uint8_t offset) { return kClockGuardUs / kMaxFrames * (offset + 1u); }
constexpr uint32_t tableSlotUs(const Entry& entry, uint8_t offset) { return beacon_frame::slotUs(entry) + tableGuardUs(offset); }
constexpr uint32_t openSlotUs(uint8_t ceiling) { return v10::spanSlotUs({0, kControlSf, ceiling}); }
// A Client that missed the Beacon counts from an older one, so the reserved slots have more room (span_schedule.h).
constexpr uint32_t kReservedGuardUs = 2 * kClockGuardUs + 2 * kBeaconLaunchUs;
constexpr uint32_t reservedSlotUs(uint8_t ceiling) { return openSlotUs(ceiling) - kClockGuardUs + kReservedGuardUs; }
constexpr uint8_t openSlotId(uint8_t index, uint8_t count) {
    return index < count - kReservedOpen ? kOpenBase + index : kReservedOpenBase + index - (count - kReservedOpen);
}
constexpr uint32_t openStartUs(const FrameSlots& frame, uint8_t index, uint8_t ceiling) {
    const auto regular = frame.open - kReservedOpen;
    if (index < regular) return frame.firstOpenUs + index * openSlotUs(ceiling);
    return kOpenEndUs - (frame.open - index) * reservedSlotUs(ceiling);
}
constexpr uint32_t reservedStartUs(uint8_t slot, uint8_t ceiling) {
    return kOpenEndUs - (kOpenBase + kMaxFrameSlots - slot) * reservedSlotUs(ceiling);
}
// In every 3rd frame, or in each one if the Beacon says so, one SF10 slot takes the room of the two reserved ones. A Client
// that heard no Beacon for 480 s sends there until 2400 s after its last one. With a measured clock it goes on for 4 h.
// The packet starts in the middle of the room, which covers the clock error of that time in both directions and the
// launch windows of two Beacons.
constexpr uint8_t kRescueEvery = 3;
constexpr uint8_t kRescueSf = phy::maxDataSf;
constexpr uint8_t kRescueSlot = kReservedOpenBase;
constexpr uint64_t kRescueFromUs = 480000000, kRescueUntilUs = 2400000000, kRescueLongUs = 14400000000;
// A Client compares its clock with two Beacons. Each can start up to one launch window late, so the error is this window
// divided by the time between them, plus the drift of the two clocks since then, which is NOT MEASURED. The longer that
// time, the longer the Client may send on, and its clock error stays below that of 100 ppm in 2400 s.
constexpr uint32_t kDriftChangePpm = 7;
constexpr uint64_t kDriftLeastUs = 900000000, kDriftBaseUs = 7200000000;
constexpr uint64_t kRescueErrorUs = kRescueUntilUs / 1000000 * kClockDriftPpm;
constexpr uint64_t rescueUntilUs(uint64_t baseUs) {
    if (baseUs < kDriftLeastUs) return kRescueUntilUs;
    const auto base = baseUs / 1000000;
    const auto until = kRescueErrorUs * base / (kBeaconLaunchUs + kDriftChangePpm * base) * 1000000;
    return until < kRescueUntilUs ? kRescueUntilUs : until < kRescueLongUs ? until : kRescueLongUs;
}
static_assert(rescueUntilUs(kDriftBaseUs) == kRescueLongUs && rescueUntilUs(kDriftLeastUs) > kRescueUntilUs);
static_assert(kBeaconLaunchUs * uint64_t{1000000} / kDriftLeastUs + kDriftChangePpm < kClockDriftPpm);
constexpr bool rescueFrame(uint32_t frame, RescueRule rule) { return rule.often || frame % kRescueEvery == 0; }
constexpr uint32_t rescueGuardUs(uint8_t ceiling) {
    return kReservedOpen * reservedSlotUs(ceiling) - beacon_frame::slotUs({0, kRescueSf, ceiling});
}
constexpr bool rescueCovers(uint8_t ceiling) {
    return rescueGuardUs(ceiling) >= 2 * (kRescueUntilUs * kClockDriftPpm / 1000000 + kBeaconLaunchUs);
}
static_assert(rescueCovers(1) && rescueCovers(32) && rescueCovers(64));
// The wait before the first Beacon of an Adaptive session that follows another one. Clients of the older one use every frame or every kRescueEvery-th, so
// the Gateway listens until a whole packet of that longest period fits (ERR-276).
constexpr uint32_t rescueHoldUs(uint8_t ceiling) {
    return kRescueEvery * kFrameUs + dataAir(ceiling, kRescueSf) + kTailUs + kPrepareUs + 2 * multiclient::kRetuneLeadUs;
}
constexpr bool validSpan(uint32_t frame, uint8_t frames) {
    return frame && frames >= kMinFrames && frames <= kMaxFrames && frame <= UINT32_MAX - (frames - 1u);
}
constexpr bool openSlot(uint8_t slot) { return slot >= kOpenBase && slot < kOpenBase + kMaxFrameSlots; }
constexpr bool validSlot(uint8_t slot) { return slot < kMaxSlots || openSlot(slot); }
// The slot and SF that a DATA packet can have. Which frames have the rescue slot depends on the mode and the last Beacon.
constexpr bool validDataSlot(uint8_t slot, uint8_t sf) {
    if (slot < kMaxSlots) return validDataSf(sf);
    return openSlot(slot) && (sf == kControlSf || (sf == kRescueSf && slot == kRescueSlot));
}

constexpr const char* admissionError(const regulatory::AccessRules& gateway, const regulatory::AccessRules& client,
                                     uint8_t ceiling, uint8_t maxSf) {
    const Entry entry{0, maxSf, ceiling};
    const auto air = v10::beaconAir(1, 0, kMinFrames, 1, 0, 1);
    if (!validEntry(entry) || air + kVerifyGapUs + spanSlotUs(entry) + kReservedOpen * reservedSlotUs(ceiling) > kOpenEndUs)
        return "schedule_invalid_network";
    if (!airAllowed(gateway, air)) return "schedule_gateway_frame_exceeds_access_rule";
    if (!airAllowed(client, dataAir(ceiling, maxSf))) return "schedule_client_frame_exceeds_access_rule";
    return nullptr;
}

bool valid(const Beacon& beacon);
bool validCalendar(const Beacon& beacon);
unsigned slotCount(const Beacon& beacon);  // Table slots of the span, with the repeats.
int lastSlotFrame(const Beacon& beacon, uint16_t position);  // Last frame of the span with a slot of this Client, or -1.
// Times relative to each frame. The first frame starts at the actual Beacon start.
// Call after validating the Beacon and only for offsets in its span.
FrameSlots frameSlots(const Beacon& beacon, uint8_t offset);
size_t encode(const Beacon& beacon, uint8_t* out, size_t capacity);
bool decode(const uint8_t* in, size_t size, Beacon& beacon, const Rest& rest = {});
}  // namespace adaptive_lora::beacon_frame::v10
