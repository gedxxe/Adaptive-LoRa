// SPDX-License-Identifier: GPL-3.0-only
#include "device_config.h"
#include "board_profile.h"
#include "common/protocol/frame_codec.h"
#include "common/protocol/multiclient_protocol.h"

namespace adaptive_lora {
namespace {
constexpr uint32_t kConfigMagic = 0x4344464Du;
uint32_t checksum(const uint8_t* bytes, size_t count) {
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < count; ++i) hash = (hash ^ bytes[i]) * 16777619u;
    return hash;
}
}
const char* roleName(DeviceRole role) {
    switch (role) {
        case DeviceRole::GATEWAY: return "GATEWAY";
        case DeviceRole::CLIENT: return "CLIENT";
        default: return "UNSET";
    }
}
const char* workloadName(Workload workload) {
    switch (workload) {
        case Workload::APPLICATION: return "application";
        case Workload::SYNTHETIC: return "synthetic";
    }
    return "invalid";
}
const char* validateConfig(const DeviceConfig& c) {
    if (c.schema != kConfigSchema) return "unsupported_schema";
    if (c.role != DeviceRole::GATEWAY && c.role != DeviceRole::CLIENT) return "invalid_role";
    if (c.networkId == 0) return "invalid_network_id";
    if (c.nodeId == 0 || c.nodeId > kMaxNodeId) return "invalid_node_id";
    if (c.gatewayId == 0 || c.gatewayId > kMaxNodeId) return "invalid_gateway_id";
    if (c.role == DeviceRole::GATEWAY && c.nodeId != c.gatewayId) return "gateway_id_mismatch";
    if (c.role == DeviceRole::CLIENT && c.nodeId == c.gatewayId) return "client_id_conflict";
    if (c.helloIntervalMs < kMinHelloIntervalMs || c.helloIntervalMs > kMaxHelloIntervalMs)
        return "invalid_hello_interval";
    if (!board::validFrequency(c.rf.frequencyKhz)) return "invalid_frequency";
    if (!board::validTxPower(c.rf.txPowerDbm)) return "invalid_tx_power";
    if (!c.payloadCeiling || c.payloadCeiling > multiclient::kMaxData) return "invalid_payload_ceiling";
    if (c.workload != Workload::APPLICATION && c.workload != Workload::SYNTHETIC) return "invalid_workload";
    if (c.role == DeviceRole::CLIENT && c.workload == Workload::SYNTHETIC && c.payloadCeiling < kSyntheticSampleBytes)
        return "synthetic_sample_exceeds_ceiling";
    return nullptr;
}
// Schema 2, 32 bytes, little endian: magic, schema, role, workload, network,
// node and Gateway IDs, payload ceiling, a reserved byte, report interval,
// frequency in kHz, TX power in dBm, three reserved bytes, FNV-1a checksum.
bool encodeConfig(const DeviceConfig& c, uint8_t* b, size_t cap) {
    if (!b || cap < kConfigBlobSize || validateConfig(c)) return false;
    put32(b, kConfigMagic);
    put16(b + 4, c.schema);
    b[6] = static_cast<uint8_t>(c.role);
    b[7] = static_cast<uint8_t>(c.workload);
    put16(b + 8, c.networkId);
    put16(b + 10, c.nodeId);
    put16(b + 12, c.gatewayId);
    b[14] = c.payloadCeiling;
    b[15] = 0;
    put32(b + 16, c.helloIntervalMs);
    put32(b + 20, c.rf.frequencyKhz);
    b[24] = static_cast<uint8_t>(c.rf.txPowerDbm);
    b[25] = b[26] = b[27] = 0;
    put32(b + 28, checksum(b, 28));
    return true;
}
const char* decodeConfig(const uint8_t* b, size_t len, DeviceConfig& out, uint16_t* storedSchema) {
    if (!b || (len != kConfigBlobSize && len != kConfigBlobSizeV1)) return "config_length";
    const size_t body = len - 4;
    if (get32(b) != kConfigMagic || checksum(b, body) != get32(b + body)) return "config_corrupt";
    const uint16_t schema = get16(b + 4);
    DeviceConfig c;  // A schema 1 record keeps the defaults for the newer fields.
    c.role = static_cast<DeviceRole>(b[6]);
    c.networkId = get16(b + 8);
    c.nodeId = get16(b + 10);
    c.gatewayId = get16(b + 12);
    c.helloIntervalMs = get32(b + 16);
    if (len == kConfigBlobSizeV1) {
        if (b[7] != 0 || get16(b + 14) != 0) return "config_corrupt";
        if (schema != 1) return "unsupported_schema";
    } else {
        if (b[15] != 0 || b[25] != 0 || b[26] != 0 || b[27] != 0) return "config_corrupt";
        if (schema != kConfigSchema) return "unsupported_schema";
        c.workload = static_cast<Workload>(b[7]);
        c.payloadCeiling = b[14];
        c.rf.frequencyKhz = get32(b + 20);
        c.rf.txPowerDbm = static_cast<int8_t>(b[24]);
    }
    if (const char* error = validateConfig(c)) return error;
    if (storedSchema) *storedSchema = schema;
    out = c;  // Failed loads leave the caller's safe state untouched.
    return nullptr;
}
}  // namespace adaptive_lora
