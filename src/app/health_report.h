// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#pragma once
#include <cstddef>
#include <cstdint>
#include "payload_queue.h"
#include "radio_supervisor.h"
#include "restart_guard.h"
#include "common/diagnostics/display_snapshot.h"

namespace adaptive_lora {
// Node state for operators, most severe first (docs/en/OPERATIONS.md#failure-states).
enum class NodeState : uint8_t {
    PROVISIONING, RESTART_HOLD, RADIO_DEGRADED, RADIO_RECOVERING, LINK_LOST, PEERS_UNREACHABLE, OK
};
const char* nodeStateName(NodeState state);

// Minimum number of grid periods without a verified Beacon before LINK_LOST.
constexpr uint32_t kLinkLostPeriods = 8;
constexpr unsigned kLinkLostBeacons = 3;

struct HealthInputs {
    bool provisioning = false;
    bool holding = false;
    bool gateway = false;
    uint16_t registered = 0;
    uint64_t holdRemainingUs = 0;
    RadioHealth radio = RadioHealth::OK;
    const RestartGuard* restart = nullptr;
    const RadioSupervisor* supervisor = nullptr;
    MulticlientTelemetry link{};
    bool hasLink = false;
    bool clientBeaconsMissing = false;
    bool gatewayUnheard = false;
};
NodeState nodeState(const HealthInputs& inputs);
// LINK_LOST: a Client without Beacons, or a Gateway that marks every Client unreachable.
bool linkSilent(const HealthInputs& inputs);
// A link that a radio restart might revive. Clients that report rarely look unreachable to a Gateway that works, so there
// it also needs MulticlientLink::unheard().
bool receiverSuspect(const HealthInputs& inputs);

// One status line each. Each returns false, writing nothing usable, if the
// line would not fit: SerialLogger drops a line that it cannot queue whole.
bool formatHealth(char* line, size_t size, const HealthInputs& inputs);
bool formatDelivery(char* line, size_t size, const MulticlientTelemetry& link, bool gateway);
bool formatQueue(char* line, size_t size, const PayloadQueue& queue, uint64_t now);
}  // namespace adaptive_lora
