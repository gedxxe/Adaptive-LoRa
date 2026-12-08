// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cstddef>
#include <cstdint>
#if defined(ADAPTIVE_LORA_SECURE)
#include "common/protocol/secure_wire.h"
#endif

namespace adaptive_lora {
constexpr char kFirmwareVersion[] = "0.2.0-alpha.7";
constexpr char kBuildId[] = "adaptive-lora";
constexpr uint8_t kProtocolVersion = 1;
constexpr uint16_t kConfigSchema = 1;
constexpr uint32_t kSerialBaud = 115200;
constexpr uint32_t kDefaultHelloIntervalMs = 3000;
constexpr uint32_t kMinHelloIntervalMs = 1000;
constexpr uint32_t kMaxHelloIntervalMs = 3600000;
constexpr uint32_t kFirstHelloDelayUs = 1000000;  // v1 Client wait before its first HELLO.
constexpr uint16_t kMaxNetworkId = 65535;
constexpr uint16_t kMaxNodeId = 65534;  // 65535 is the group address.
constexpr uint32_t kAckTimeoutUs = 1000000;
constexpr uint32_t kTxTimeoutUs = 2000000;
constexpr uint32_t kRadioRecoveryUs = 1000000;
constexpr unsigned kBootIdAttempts = 8;
constexpr uint32_t kSessionRecoveryUs = 1000000;
constexpr uint32_t kRebootSettleUs = 100000;  // Serial drain after radio standby, before restart.
constexpr unsigned kConsoleBytesPerLoop = 64;  // Serial input bytes parsed per loop pass.
constexpr size_t kMaxFrameSize = 96;
#if defined(ADAPTIVE_LORA_SECURE)
constexpr size_t kRadioPacketLimit = secure::maxPacket;
#if defined(ADAPTIVE_LORA_SECURE_APP_ONLY)
constexpr bool kSecureAutoSample = false;
#else
constexpr bool kSecureAutoSample = true;
#endif
#else
constexpr size_t kRadioPacketLimit = kMaxFrameSize;
#endif
constexpr size_t kHeaderSize = 28;
constexpr size_t kMaxPayloadSize = kMaxFrameSize - kHeaderSize;

// All deadlines used here are less than half the uint32_t microsecond range.
inline bool deadlineReached(uint32_t now, uint32_t deadline) {
    return static_cast<int32_t>(now - deadline) >= 0;
}
}  // namespace adaptive_lora
