// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "multiclient_protocol.h"

namespace adaptive_lora::beacon_frame {
using namespace multiclient;

constexpr uint8_t kMaxSlots = 32;
constexpr uint8_t kMaxSpan = 3;
constexpr uint8_t kTagEchoBytes = 8;
constexpr uint8_t kDataOverhead = 49;
constexpr uint8_t kFixedBodyBytes = 7;  // Period in us, n, ackBack, m.
constexpr uint8_t kBeaconOverhead = kHeaderSize + secure::epochBytes + secure::signatureBytes;
constexpr uint32_t kPrepareUs = kBeaconSealLeadUs;
constexpr uint32_t kVerifyGapUs = kAfterControlUs + kRetuneLeadUs;
constexpr uint32_t kSinkBudgetUs = 20000;  // Model budget, NOT MEASURED.
constexpr uint32_t kRxWorkUs = secure::cryptoTxBudgetUs + kSinkBudgetUs;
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
    Echo echoes[kMaxSlots]{};
};

constexpr size_t bodyBytes(unsigned n, unsigned m, unsigned e) {
    return kFixedBodyBytes + 2 * n + (m + 7) / 8 + (1 + kTagEchoBytes) * e;
}
constexpr size_t beaconBytes(unsigned n, unsigned m, unsigned e) {
    return kBeaconOverhead + bodyBytes(n, m, e);
}
constexpr bool fits(unsigned n, unsigned m, unsigned e) {
    return n <= kMaxSlots && m <= kMaxSlots && e <= m && beaconBytes(n, m, e) <= kRadioPacketLimit;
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
    return beacon_frame::dataAir(entry.ceiling, entry.sf) + kLaunchUs + kRxWorkUs + kRetuneLeadUs;
}
constexpr uint32_t calendarUs(uint32_t air, uint32_t slotsUs) {
    // Reserve Beacon launch spread, Client verification, and the next Beacon's preparation.
    return kBeaconLaunchUs + air + kVerifyGapUs + slotsUs + kAdaptiveTailUs + kPrepareUs;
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
