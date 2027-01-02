// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2027 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#pragma once

#include "common/config/device_config.h"
#include "common/protocol/beacon_frame.h"
#include <algorithm>
#include <iterator>

namespace adaptive_lora::static_tdma {
struct Client {
    uint16_t id;
    uint32_t reportMs;
    uint8_t sf;
};
struct Slot {
    uint8_t position;
    uint32_t startUs;
};
}

#include "static_tdma_plan.h"

namespace adaptive_lora::static_tdma {
namespace bf = beacon_frame;
namespace v10 = bf::v10;
using namespace multiclient;
constexpr unsigned kCycleFrames = std::size(kFrameStarts) - 1;
constexpr uint32_t kSyncAirUs = v10::beaconAir(0, 0, v10::kMinFrames, 0, 0, 0);

struct FrameSlots {
    const Slot* first;
    const Slot* last;
    constexpr unsigned count(uint8_t position) const {
        unsigned found = 0;
        for (const auto* slot = first; slot != last; ++slot) found += slot->position == position;
        return found;
    }
};
constexpr bool syncFrame(uint32_t frame) { return (frame - 1) % kSyncStride == 0; }
constexpr FrameSlots slots(uint32_t frame) {
    const auto index = (frame - 1) % kCycleFrames;
    return {kSlots + kFrameStarts[index], kSlots + kFrameStarts[index + 1]};
}

template <size_t N>
constexpr bool validSlots(const Slot (&table)[N], const uint16_t* starts, unsigned frames) {
    if (!frames || starts[0] || starts[frames] != N) return false;
    bool present[std::size(kClients)]{};
    for (unsigned f = 0; f < frames; ++f) {
        if (starts[f + 1] > N || starts[f + 1] < starts[f] ||
            starts[f + 1] - starts[f] > v10::kMaxFrameSlots) return false;
        const FrameSlots frame{table + starts[f], table + starts[f + 1]};
        uint32_t end = syncFrame(f + 1) ? kSyncAirUs + bf::kVerifyGapUs : 0;
        const auto stop = syncFrame(f + 2) ? v10::kOpenEndUs : v10::kFrameUs;
        for (auto s = frame.first; s != frame.last; ++s) {
            if (s->position >= std::size(kClients) || frame.count(s->position) != 1 ||
                s->startUs < end || s->startUs > stop) return false;
            const auto sf = kClients[s->position].sf;
            if (!bf::validEntry({s->position, sf, kCeiling})) return false;
            present[s->position] = true;
            end = s->startUs + bf::slotUs({s->position, sf, kCeiling}) + kGuardUs;
            if (end > stop) return false;
        }
    }
    for (bool hasSlot : present) if (!hasSlot) return false;
    return true;
}

constexpr bool validPlan() {
    if (!kSyncStride || kCycleFrames % kSyncStride || kHoldUs < uint64_t(kSyncStride) * v10::kFrameUs ||
        kHoldUs > 14400000000ULL || kGuardUs > 2000000 ||
        !kAttemptLimit || kAttemptLimit > kPayloadAttemptLimit ||
        (kQueueRecords != 1 && kQueueRecords != kPayloadQueueDepth) ||
        std::size(kClients) > kPopulationLimit) return false;
    for (unsigned p = 0; p < std::size(kClients); ++p) {
        const auto& client = kClients[p];
        if (client.id != registeredId(p, kGatewayId) ||
            client.reportMs < kMinHelloIntervalMs || client.reportMs > kMaxHelloIntervalMs) return false;
    }
    return validSlots(kSlots, kFrameStarts, kCycleFrames);
}

static_assert(validPlan(), "Invalid static TDMA plan, including one DATA slot per Client per frame");

inline const char* configError(const DeviceConfig& config, uint16_t population, uint8_t ceiling) {
    if (config.site.profile != kProfile) return "static_tdma_profile";
    if (population != std::size(kClients)) return "static_tdma_registry";
    if (config.gatewayId != kGatewayId) return "static_tdma_gateway_id";
    if (ceiling != kCeiling) return "static_tdma_payload_ceiling";
    if (config.role == DeviceRole::CLIENT) {
        const auto p = registryPosition(config.nodeId, config.gatewayId);
        if (p >= population || config.nodeId != kClients[p].id) return "static_tdma_client_id";
        if (config.helloIntervalMs != kClients[p].reportMs) return "static_tdma_report_interval";
    }
    return nullptr;
}

inline regulatory::AccessRules rules(regulatory::AccessRules profile, bool gateway) {
    if (kWindowUs == profile.duty.windowUs) {
        const auto limit = gateway ? kGatewayLimitUs : kClientLimitUs;
        if (limit) profile.duty.limitUs = std::min(profile.duty.limitUs, limit);
    }
    return profile;
}
}
