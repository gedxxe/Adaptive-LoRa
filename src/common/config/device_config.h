// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cstddef>
#include <cstdint>
#include "project_config.h"
#include "radio_config.h"

namespace adaptive_lora {
enum class DeviceRole : uint8_t { UNSET = 0, GATEWAY = 1, CLIENT = 2 };
// Where a Client's samples come from: the application through
// submitPayload, or a fixed-size synthetic bench sample on the report
// interval. A Gateway ignores the field.
enum class Workload : uint8_t { APPLICATION = 0, SYNTHETIC = 1 };
constexpr Workload kDefaultWorkload = kSecureAutoSample ? Workload::SYNTHETIC : Workload::APPLICATION;

// The provisioned role record (docs/en/CONFIGURATION.md). Every field is
// read once at boot and validated before the radio starts.
struct DeviceConfig {
    uint16_t schema = kConfigSchema;
    DeviceRole role = DeviceRole::UNSET;
    uint16_t networkId = 1;
    uint16_t nodeId = 2;
    uint16_t gatewayId = 1;
    uint32_t helloIntervalMs = kDefaultHelloIntervalMs;  // Synthetic report interval, ms.
    phy::RfSettings rf{};                                // Channel centre, kHz, and TX power, dBm.
    uint8_t payloadCeiling = kDefaultPayloadCeiling;     // DATA bytes per registry position.
    Workload workload = kDefaultWorkload;
};
const char* roleName(DeviceRole role);
const char* workloadName(Workload workload);
const char* validateConfig(const DeviceConfig& config);  // nullptr means valid.
// Schema 2 record, and the schema 1 record that the decoder still reads.
constexpr size_t kConfigBlobSize = 32;
constexpr size_t kConfigBlobSizeV1 = 24;
bool encodeConfig(const DeviceConfig& config, uint8_t* bytes, size_t capacity);
// A schema 1 record decodes with the defaults for the fields it lacks.
// storedSchema, when given, receives the schema of the stored bytes.
const char* decodeConfig(const uint8_t* bytes, size_t length, DeviceConfig& config,
                         uint16_t* storedSchema = nullptr);
}  // namespace adaptive_lora
