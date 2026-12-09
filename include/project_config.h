// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cstddef>
#include <cstdint>
#include "common/protocol/secure_wire.h"

namespace adaptive_lora {
constexpr char kFirmwareVersion[] = "0.3.0-alpha.1";
constexpr char kBuildId[] = "adaptive-lora";
constexpr uint16_t kConfigSchema = 1;
constexpr uint32_t kSerialBaud = 115200;
// The Client queues one synthetic sample per interval (config key hello-interval-ms).
constexpr uint32_t kDefaultHelloIntervalMs = 3000;
constexpr uint32_t kMinHelloIntervalMs = 1000;
constexpr uint32_t kMaxHelloIntervalMs = 3600000;
constexpr uint16_t kMaxNetworkId = 65535;
constexpr uint16_t kMaxNodeId = 65534;  // 65535 is the group address.
constexpr uint32_t kTxTimeoutUs = 2000000;
constexpr uint32_t kRadioRecoveryUs = 1000000;
constexpr uint32_t kSessionRecoveryUs = 1000000;
constexpr uint32_t kRebootSettleUs = 100000;  // Serial drain after radio standby, before restart.
constexpr unsigned kConsoleBytesPerLoop = 64;  // Serial input bytes parsed per loop pass.
constexpr size_t kMaxFrameSize = 96;           // Inner frame before the security envelope.
constexpr size_t kRadioPacketLimit = secure::maxPacket;
constexpr size_t kHeaderSize = 28;
constexpr size_t kMaxPayloadSize = kMaxFrameSize - kHeaderSize;

// NVS partition for the role record and credentials. The Arduino core
// formats only the default "nvs" partition at startup (ERR-023).
constexpr char kNvsPartition[] = "alora_nvs";

// Build options. docs/en/BUILD_OPTIONS.md describes each one.
#if defined(ADAPTIVE_LORA_SECURE_APP_ONLY)
constexpr bool kSecureAutoSample = false;
#else
constexpr bool kSecureAutoSample = true;
#endif
#if !defined(ADAPTIVE_LORA_LOOP_WATCHDOG)
#define ADAPTIVE_LORA_LOOP_WATCHDOG 1
#endif
static_assert(ADAPTIVE_LORA_LOOP_WATCHDOG == 0 || ADAPTIVE_LORA_LOOP_WATCHDOG == 1,
              "ADAPTIVE_LORA_LOOP_WATCHDOG must be 0 or 1");
constexpr bool kLoopWatchdog = ADAPTIVE_LORA_LOOP_WATCHDOG == 1;

// All deadlines used here are less than half the uint32_t microsecond range.
inline bool deadlineReached(uint32_t now, uint32_t deadline) {
    return static_cast<int32_t>(now - deadline) >= 0;
}
}  // namespace adaptive_lora
