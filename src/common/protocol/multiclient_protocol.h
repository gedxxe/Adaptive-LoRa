// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "frame_codec.h"
#include "radio_config.h"
#include "secure_wire.h"

namespace adaptive_lora::multiclient {
constexpr uint8_t kWireVersion = secure::wireVersion;
constexpr uint16_t kScheduleVersion = 2;
constexpr uint8_t kBaseSf = phy::dataSf;
constexpr uint8_t kControlSf = phy::controlSf;  // Beacon, Request, Grant and bitmaps.
constexpr uint8_t kMaxClients = 8;              // Grant, bitmap and retry masks are one byte.
constexpr uint8_t kRetrySlots = 4;
constexpr uint8_t kAttempts = 4;
constexpr uint16_t kGroup = 0xFFFF;
constexpr uint8_t kAbsent = 0xFF;
constexpr uint8_t kPayloadPrefix = 4;
constexpr uint8_t kMaxData = kMaxPayloadSize - kPayloadPrefix;
constexpr uint8_t kRequestSize = kPayloadPrefix + 1 + 4;
constexpr uint32_t kAdaptivePeriodUs = 15000000;
constexpr uint32_t kAdaptiveTailUs = 300000;
constexpr uint32_t kCalendarLimitUs = kAdaptivePeriodUs;
constexpr uint32_t kRadioGuardUs = 80000;
constexpr uint32_t kRetuneLeadUs = kRadioGuardUs / 4;
constexpr uint32_t kSlotGuardUs = kRadioGuardUs + 2 * secure::cryptoTxBudgetUs;
constexpr uint32_t kLaunchUs = kRetuneLeadUs + secure::cryptoTxBudgetUs;
constexpr uint32_t kControlLaunchUs = kRetuneLeadUs + secure::signingBudgetUs;
constexpr uint32_t kSignedDelayUs = kControlLaunchUs + kRetuneLeadUs;
constexpr uint32_t kAfterControlUs = secure::verificationBudgetUs + kRadioGuardUs / 2;
// Request and first DATA are anchored to actual Beacon and Grant completion.
// Retry rounds are anchored to the nominal ACK completion and need both bounds.
constexpr uint32_t kAfterFeedbackUs = kAfterControlUs + kSignedDelayUs;
constexpr uint32_t kControlRxLateUs = kSignedDelayUs;

constexpr uint8_t slotBit(uint8_t index) { return uint8_t(1u << index); }
constexpr uint8_t poolLimit(uint8_t count) { return count < kRetrySlots ? count : kRetrySlots; }
constexpr uint8_t rosterBytes(uint8_t count) { return 5 + 3 * count; }
constexpr uint8_t kGrantEntryBytes = 6;
constexpr uint8_t grantBytes(uint8_t count) { return 1 + kGrantEntryBytes * count; }
constexpr uint8_t feedbackBytes(uint8_t count) { return 3 + 4 * count; }
// Airtime for the scheduled PHY. At BW125 even SF10 is below the LDRO threshold.
static_assert(phy::bandwidthKhz == 125.0f && phy::codingRateDenominator == 5 &&
              phy::preambleSymbols == 8 && kBaseSf == 7 && phy::controlSf == 9 &&
              phy::maxDataSf <= 10, "Update airtime accounting before changing these PHY settings");
constexpr uint32_t airAtSf(size_t bytes, uint8_t sf) {
    const auto bits = 8 * bytes + 44 - 4 * sf;
    const auto symbolGroups = (bits + 4 * sf - 1) / (4 * sf);
    return (81 + 20 * symbolGroups) * (2u << sf);
}
constexpr uint32_t beaconAir(uint8_t count) {
    return airAtSf(kHeaderSize + rosterBytes(count) + secure::epochBytes + secure::signatureBytes, kControlSf);
}
constexpr uint32_t requestAir() {
    return airAtSf(kHeaderSize + kRequestSize + secure::challengeBytes + secure::tagBytes, kControlSf);
}
constexpr uint32_t grantAir(uint8_t count) {
    return airAtSf(kHeaderSize + grantBytes(count) + count * secure::echoBytes + secure::signatureBytes, kControlSf);
}
constexpr uint32_t feedbackAir(uint8_t count) {
    return airAtSf(kHeaderSize + feedbackBytes(count) + secure::signatureBytes, kControlSf);
}
constexpr uint32_t dataAir(uint8_t length, uint8_t sf = kBaseSf) {
    return airAtSf(kHeaderSize + kPayloadPrefix + length + secure::tagBytes, sf);
}
static_assert(dataAir(kMaxData, phy::maxDataSf) + kSlotGuardUs < kTxTimeoutUs,
              "The radio TX deadline must cover the longest DATA packet plus guard");
constexpr bool validDataSf(uint8_t sf) { return sf >= kBaseSf && sf <= phy::maxDataSf; }
static_assert(kSyntheticSampleBytes <= kDefaultPayloadCeiling && kDefaultPayloadCeiling <= kMaxData,
              "The synthetic sample must fit the payload ceiling, and the ceiling a DATA frame");

struct Candidate { uint16_t id = 0; uint8_t budget = 0; };
struct Roster {
    uint32_t periodUs = 0;
    uint8_t count = 0;
    Candidate nodes[kMaxClients]{};
    int indexOf(uint16_t id) const;
    bool valid(uint16_t gateway) const;
};

struct Assignment { uint32_t boot = 0; uint8_t bytes = 0; uint8_t sf = kBaseSf; };
struct Plan {
    uint8_t count = 0;
    Assignment slots[kMaxClients]{};
    uint8_t activeMask() const;
    bool matches(const Roster& roster) const;
    uint32_t dataSpan() const;
    uint32_t retrySpan() const;
    uint32_t roundStart(uint8_t round) const;
    uint32_t feedbackStart(uint8_t round) const;
    uint32_t dataStart(uint8_t round, uint8_t index, uint8_t mask) const;
};

constexpr uint32_t requestStart(uint8_t index) {
    return kAfterControlUs + index * (requestAir() + kSlotGuardUs);
}
constexpr uint32_t grantStart(uint8_t count) { return requestStart(count) + kSlotGuardUs; }
uint32_t reservationUs(const Plan& plan);
// Shortest whole-millisecond period that holds the roster at its payload ceilings.
uint32_t requiredPeriodUs(const Roster& roster);
// reservationUs() for one granted Client, in closed form for build checks.
// The native tests compare the two for every DATA SF and size.
constexpr uint32_t singleReservationUs(uint8_t bytes, uint8_t sf) {
    return 2 * kSignedDelayUs + beaconAir(1) + grantStart(1) + grantAir(1) + kAfterControlUs +
        kAttempts * (dataAir(bytes, sf) + kSlotGuardUs) +
        (kAttempts - 1) * (feedbackAir(1) + kSlotGuardUs + kAfterFeedbackUs) +
        kSlotGuardUs + feedbackAir(1) + kAfterFeedbackUs;
}

constexpr uint16_t kPopulationLimit = 128;
// Rotation::select cannot form a group around a position that does not fit
// a frame alone. Rule that out for every valid payload ceiling and DATA SF.
static_assert(singleReservationUs(kMaxData, phy::maxDataSf) + kAdaptiveTailUs <= kAdaptivePeriodUs,
              "One Client at the largest payload and DATA SF must fit a rotating frame");
// Map a stable registry position to a unicast ID, leaving out the Gateway ID.
constexpr uint16_t registeredId(uint16_t position, uint16_t gateway) {
    return position + (position + 1 >= gateway ? 2 : 1);
}
constexpr uint16_t registryPosition(uint16_t id, uint16_t gateway) {
    return id - (id > gateway ? 2 : 1);
}
constexpr bool registeredClient(uint16_t id, uint16_t gateway, uint16_t count) {
    return id && id != gateway && registryPosition(id, gateway) < count;
}

struct Rotation {
    uint16_t count;
    uint16_t next = 0;

    Roster select(uint16_t gateway, uint8_t budget, const uint8_t* profiles);
};
uint8_t retryMask(uint8_t eligible, uint8_t count, uint32_t frame, uint8_t round);
bool launchWindow(uint64_t now, uint64_t start, uint32_t late = kLaunchUs);
bool receiveWindow(uint64_t now, uint64_t start, uint32_t air, uint32_t late = kSlotGuardUs / 2);
bool validBitmap(uint8_t count, const uint8_t* bits, size_t length);

void writeRoster(Frame& frame, const Roster& roster);
bool readRoster(const Frame& frame, Roster& roster);
void writePlan(Frame& frame, const Plan& plan);
bool readPlan(const Frame& frame, Plan& plan);
CodecResult encode(const Frame& frame, uint8_t* bytes, size_t capacity, size_t& length);
CodecResult decode(const uint8_t* bytes, size_t length, uint16_t network, uint16_t local, Frame& frame);
}
