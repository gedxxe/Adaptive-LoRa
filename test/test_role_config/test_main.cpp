// SPDX-License-Identifier: GPL-3.0-only
// The role record codec: validation of every field, the schema 2 layout,
// the schema 1 migration, integrity checks and the shared golden vectors.
#include <unity.h>
#include <initializer_list>
#include "board_profile.h"
#include "common/config/device_config.h"
#include "common/protocol/frame_codec.h"
#include "common/protocol/multiclient_protocol.h"
using namespace adaptive_lora;
namespace {
DeviceConfig client() { DeviceConfig c; c.role = DeviceRole::CLIENT; return c; }

// Independent encodings of the documented layouts. tools/test_secure_provision.py
// checks that the provisioning tool writes the same schema 2 bytes.
// Client 5 of network 9, Gateway 4, application workload, 48 B ceiling,
// 60 s interval, 923200 kHz, 14 dBm.
constexpr uint8_t goldenV2[32] = {
    0x4d, 0x46, 0x44, 0x43, 0x02, 0x00, 0x02, 0x00, 0x09, 0x00, 0x05, 0x00, 0x04, 0x00, 0x30, 0x00,
    0x60, 0xea, 0x00, 0x00, 0x40, 0x16, 0x0e, 0x00, 0x0e, 0x00, 0x00, 0x00, 0x3f, 0xa1, 0x56, 0x8d};
// Gateway 1 with the lowest TX power and the largest ceiling.
constexpr uint8_t goldenV2Gateway[32] = {
    0x4d, 0x46, 0x44, 0x43, 0x02, 0x00, 0x01, 0x01, 0x01, 0x00, 0x01, 0x00, 0x01, 0x00, 0x40, 0x00,
    0xb8, 0x0b, 0x00, 0x00, 0x38, 0xf6, 0x0d, 0x00, 0xf7, 0x00, 0x00, 0x00, 0x13, 0x68, 0xbe, 0xef};
// A schema 1 record as written before 0.3.0: Client 2, 5 s interval.
constexpr uint8_t goldenV1[24] = {
    0x4d, 0x46, 0x44, 0x43, 0x01, 0x00, 0x02, 0x00, 0x01, 0x00, 0x02, 0x00, 0x01, 0x00, 0x00, 0x00,
    0x88, 0x13, 0x00, 0x00, 0xe7, 0x73, 0xe5, 0x84};

void same(const DeviceConfig& a, const DeviceConfig& b) {
    TEST_ASSERT_EQUAL_UINT16(a.schema, b.schema);
    TEST_ASSERT_EQUAL_UINT8(uint8_t(a.role), uint8_t(b.role));
    TEST_ASSERT_EQUAL_UINT16(a.networkId, b.networkId);
    TEST_ASSERT_EQUAL_UINT16(a.nodeId, b.nodeId);
    TEST_ASSERT_EQUAL_UINT16(a.gatewayId, b.gatewayId);
    TEST_ASSERT_EQUAL_UINT32(a.helloIntervalMs, b.helloIntervalMs);
    TEST_ASSERT_EQUAL_UINT32(a.rf.frequencyKhz, b.rf.frequencyKhz);
    TEST_ASSERT_EQUAL_INT8(a.rf.txPowerDbm, b.rf.txPowerDbm);
    TEST_ASSERT_EQUAL_UINT8(a.payloadCeiling, b.payloadCeiling);
    TEST_ASSERT_EQUAL_UINT8(uint8_t(a.workload), uint8_t(b.workload));
}
void reseal(uint8_t* bytes, size_t length) {
    uint32_t hash = 2166136261u;
    for (size_t n = 0; n + 4 < length; ++n) hash = (hash ^ bytes[n]) * 16777619u;
    put32(bytes + length - 4, hash);
}

void test_unset_and_unknown_role() {
    DeviceConfig c;
    TEST_ASSERT_EQUAL_STRING("invalid_role", validateConfig(c));
    c.role = static_cast<DeviceRole>(255);
    TEST_ASSERT_EQUAL_STRING("invalid_role", validateConfig(c));
}
void test_valid_client_and_gateway() {
    auto c = client(); TEST_ASSERT_NULL(validateConfig(c));
    c.role = DeviceRole::GATEWAY; c.nodeId = 1; TEST_ASSERT_NULL(validateConfig(c));
}
void test_role_id_constraints() {
    auto c = client(); c.nodeId = 1; TEST_ASSERT_EQUAL_STRING("client_id_conflict", validateConfig(c));
    c.role = DeviceRole::GATEWAY; c.nodeId = 2; TEST_ASSERT_EQUAL_STRING("gateway_id_mismatch", validateConfig(c));
}
void test_network_full_range() {
    auto c = client(); c.networkId = 65535; TEST_ASSERT_NULL(validateConfig(c));
    c.networkId = 0; TEST_ASSERT_EQUAL_STRING("invalid_network_id", validateConfig(c));
}
void test_reserved_ids() {
    for (uint16_t id : {uint16_t(0),uint16_t(65535)}) {
        auto c = client(); c.nodeId = id; TEST_ASSERT_EQUAL_STRING("invalid_node_id", validateConfig(c));
        c = client(); c.gatewayId = id; TEST_ASSERT_EQUAL_STRING("invalid_gateway_id", validateConfig(c));
    }
}
void test_schema_and_interval() {
    for (uint16_t schema : {uint16_t(1), uint16_t(kConfigSchema + 1)}) {
        auto c = client(); c.schema = schema; TEST_ASSERT_EQUAL_STRING("unsupported_schema", validateConfig(c));
    }
    auto c = client(); c.helloIntervalMs = 999; TEST_ASSERT_NOT_NULL(validateConfig(c));
    c.helloIntervalMs = 3600001; TEST_ASSERT_NOT_NULL(validateConfig(c));
    c.helloIntervalMs = 1000; TEST_ASSERT_NULL(validateConfig(c));
    c.helloIntervalMs = 3600000; TEST_ASSERT_NULL(validateConfig(c));
}
// The channel keeps half its bandwidth inside the board's 902-928 MHz band.
void test_frequency_stays_inside_the_board_band() {
    TEST_ASSERT_EQUAL_UINT32(902063, board::minFrequencyKhz);
    TEST_ASSERT_EQUAL_UINT32(927937, board::maxFrequencyKhz);
    auto c = client();
    for (uint32_t khz : {board::minFrequencyKhz, phy::defaultFrequencyKhz, board::maxFrequencyKhz}) {
        c.rf.frequencyKhz = khz; TEST_ASSERT_NULL(validateConfig(c));
    }
    for (uint32_t khz : {uint32_t(0), uint32_t(868100), board::minFrequencyKhz - 1, board::maxFrequencyKhz + 1,
                         uint32_t(2400000)}) {
        c.rf.frequencyKhz = khz; TEST_ASSERT_EQUAL_STRING("invalid_frequency", validateConfig(c));
    }
}
void test_tx_power_stays_inside_the_pa_range() {
    auto c = client();
    for (int dbm = -9; dbm <= 22; ++dbm) {
        c.rf.txPowerDbm = int8_t(dbm); TEST_ASSERT_NULL(validateConfig(c));
    }
    for (int dbm : {-128, -10, 23, 127}) {
        c.rf.txPowerDbm = int8_t(dbm); TEST_ASSERT_EQUAL_STRING("invalid_tx_power", validateConfig(c));
    }
}
// Every ceiling up to the DATA frame limit is valid. A synthetic Client needs
// room for its fixed sample; a Gateway ignores the workload.
void test_payload_ceiling_and_workload() {
    auto c = client();
    c.workload = Workload::APPLICATION;
    for (unsigned bytes = 1; bytes <= multiclient::kMaxData; ++bytes) {
        c.payloadCeiling = uint8_t(bytes); TEST_ASSERT_NULL(validateConfig(c));
    }
    for (unsigned bytes : {0u, unsigned(multiclient::kMaxData) + 1, 255u}) {
        c.payloadCeiling = uint8_t(bytes); TEST_ASSERT_EQUAL_STRING("invalid_payload_ceiling", validateConfig(c));
    }
    c.payloadCeiling = kSyntheticSampleBytes - 1;
    c.workload = Workload::SYNTHETIC;
    TEST_ASSERT_EQUAL_STRING("synthetic_sample_exceeds_ceiling", validateConfig(c));
    c.payloadCeiling = kSyntheticSampleBytes; TEST_ASSERT_NULL(validateConfig(c));
    c.workload = static_cast<Workload>(2); TEST_ASSERT_EQUAL_STRING("invalid_workload", validateConfig(c));
    auto g = client(); g.role = DeviceRole::GATEWAY; g.nodeId = 1; g.payloadCeiling = 1;
    g.workload = Workload::SYNTHETIC; TEST_ASSERT_NULL(validateConfig(g));
}
void test_defaults_are_valid_and_documented() {
    const DeviceConfig c;
    TEST_ASSERT_EQUAL_UINT16(2, c.schema);
    TEST_ASSERT_EQUAL_UINT32(915000, c.rf.frequencyKhz);
    TEST_ASSERT_EQUAL_INT8(22, c.rf.txPowerDbm);
    TEST_ASSERT_EQUAL_UINT8(32, c.payloadCeiling);
    TEST_ASSERT_EQUAL_UINT8(uint8_t(kDefaultWorkload), uint8_t(c.workload));
    TEST_ASSERT_NULL(validateConfig(client()));
}
void test_blob_roundtrip() {
    uint8_t bytes[kConfigBlobSize];
    auto c = client(); DeviceConfig out; uint16_t stored = 0;
    TEST_ASSERT_TRUE(encodeConfig(c, bytes, sizeof(bytes)));
    TEST_ASSERT_NULL(decodeConfig(bytes, sizeof(bytes), out, &stored));
    TEST_ASSERT_EQUAL_UINT16(2, stored);
    same(c, out);
}
void test_golden_schema_2_records() {
    DeviceConfig c = client();
    c.networkId = 9; c.nodeId = 5; c.gatewayId = 4; c.workload = Workload::APPLICATION; c.payloadCeiling = 48;
    c.helloIntervalMs = 60000; c.rf.frequencyKhz = 923200; c.rf.txPowerDbm = 14;
    uint8_t bytes[kConfigBlobSize];
    TEST_ASSERT_TRUE(encodeConfig(c, bytes, sizeof(bytes)));
    TEST_ASSERT_EQUAL_UINT8_ARRAY(goldenV2, bytes, sizeof(bytes));
    DeviceConfig out; TEST_ASSERT_NULL(decodeConfig(goldenV2, sizeof(goldenV2), out)); same(c, out);
    DeviceConfig g; g.role = DeviceRole::GATEWAY; g.nodeId = 1; g.workload = Workload::SYNTHETIC;
    g.payloadCeiling = 64; g.rf.txPowerDbm = -9;
    TEST_ASSERT_TRUE(encodeConfig(g, bytes, sizeof(bytes)));
    TEST_ASSERT_EQUAL_UINT8_ARRAY(goldenV2Gateway, bytes, sizeof(bytes));
    TEST_ASSERT_NULL(decodeConfig(goldenV2Gateway, sizeof(goldenV2Gateway), out)); same(g, out);
}
// A schema 1 record decodes with today's defaults for the fields it lacks.
void test_schema_1_record_migrates_with_defaults() {
    DeviceConfig out; uint16_t stored = 0;
    TEST_ASSERT_NULL(decodeConfig(goldenV1, sizeof(goldenV1), out, &stored));
    TEST_ASSERT_EQUAL_UINT16(1, stored);
    auto expected = client(); expected.helloIntervalMs = 5000;
    same(expected, out);
}
void test_blob_corruption_each_byte() {
    uint8_t bytes[kConfigBlobSize]; auto c = client();
    for (size_t i = 0; i < sizeof(bytes); ++i) {
        TEST_ASSERT_TRUE(encodeConfig(c, bytes, sizeof(bytes)));
        bytes[i] ^= 0x80;
        DeviceConfig out; TEST_ASSERT_NOT_NULL(decodeConfig(bytes, sizeof(bytes), out));
        TEST_ASSERT_EQUAL_UINT8(uint8_t(DeviceRole::UNSET), uint8_t(out.role));
    }
    for (size_t i = 0; i < sizeof(goldenV1); ++i) {
        uint8_t v1[sizeof(goldenV1)];
        for (size_t n = 0; n < sizeof(v1); ++n) v1[n] = goldenV1[n];
        v1[i] ^= 0x80;
        DeviceConfig out; TEST_ASSERT_NOT_NULL(decodeConfig(v1, sizeof(v1), out));
        TEST_ASSERT_EQUAL_UINT8(uint8_t(DeviceRole::UNSET), uint8_t(out.role));
    }
}
void test_blob_partial_missing_oversize_and_invalid_save() {
    uint8_t bytes[48]{}; DeviceConfig out;
    TEST_ASSERT_NOT_NULL(decodeConfig(nullptr, kConfigBlobSize, out));
    for (size_t size = 0; size < sizeof(bytes); ++size)
        if (size != kConfigBlobSize && size != kConfigBlobSizeV1)
            TEST_ASSERT_EQUAL_STRING("config_length", decodeConfig(bytes, size, out));
    TEST_ASSERT_FALSE(encodeConfig(out, bytes, sizeof(bytes)));
    auto c = client(); TEST_ASSERT_FALSE(encodeConfig(c, bytes, kConfigBlobSize - 1));
    TEST_ASSERT_FALSE(encodeConfig(c, nullptr, kConfigBlobSize));
}
// A schema must match its record size, and a newer schema fails closed.
void test_valid_integrity_blob_unsupported_schema() {
    uint8_t bytes[kConfigBlobSize]; DeviceConfig out;
    for (uint16_t schema : {uint16_t(0), uint16_t(1), uint16_t(kConfigSchema + 1), uint16_t(0xFFFF)}) {
        TEST_ASSERT_TRUE(encodeConfig(client(), bytes, sizeof(bytes)));
        put16(bytes + 4, schema); reseal(bytes, sizeof(bytes));
        TEST_ASSERT_EQUAL_STRING("unsupported_schema", decodeConfig(bytes, sizeof(bytes), out));
    }
    uint8_t v1[sizeof(goldenV1)];
    for (size_t n = 0; n < sizeof(v1); ++n) v1[n] = goldenV1[n];
    put16(v1 + 4, kConfigSchema); reseal(v1, sizeof(v1));
    TEST_ASSERT_EQUAL_STRING("unsupported_schema", decodeConfig(v1, sizeof(v1), out));
    TEST_ASSERT_EQUAL_UINT8(uint8_t(DeviceRole::UNSET), uint8_t(out.role));
}
void test_valid_integrity_blob_unsupported_role() {
    uint8_t bytes[kConfigBlobSize]; DeviceConfig out;
    TEST_ASSERT_TRUE(encodeConfig(client(), bytes, sizeof(bytes)));
    bytes[6] = 0xFF; reseal(bytes, sizeof(bytes));
    TEST_ASSERT_EQUAL_STRING("invalid_role", decodeConfig(bytes, sizeof(bytes), out));
    TEST_ASSERT_EQUAL_UINT8(uint8_t(DeviceRole::UNSET), uint8_t(out.role));
}
void test_valid_integrity_blob_invalid_ids() {
    uint8_t bytes[kConfigBlobSize]; DeviceConfig out;
    TEST_ASSERT_TRUE(encodeConfig(client(), bytes, sizeof(bytes)));
    bytes[6] = uint8_t(DeviceRole::GATEWAY); reseal(bytes, sizeof(bytes));
    TEST_ASSERT_EQUAL_STRING("gateway_id_mismatch", decodeConfig(bytes, sizeof(bytes), out));
    TEST_ASSERT_TRUE(encodeConfig(client(), bytes, sizeof(bytes)));
    put16(bytes + 10, 1); reseal(bytes, sizeof(bytes));
    TEST_ASSERT_EQUAL_STRING("client_id_conflict", decodeConfig(bytes, sizeof(bytes), out));
    TEST_ASSERT_TRUE(encodeConfig(client(), bytes, sizeof(bytes)));
    put16(bytes + 8, 0); reseal(bytes, sizeof(bytes));
    TEST_ASSERT_EQUAL_STRING("invalid_network_id", decodeConfig(bytes, sizeof(bytes), out));
}
// Stored values outside the board or protocol limits fail closed.
void test_valid_integrity_blob_invalid_settings() {
    struct Case { size_t offset; uint8_t value; const char* error; };
    for (const auto& item : {Case{20, 0, "invalid_frequency"}, Case{24, 23, "invalid_tx_power"},
                             Case{14, 0, "invalid_payload_ceiling"}, Case{14, 65, "invalid_payload_ceiling"},
                             Case{7, 2, "invalid_workload"}, Case{14, 31, "synthetic_sample_exceeds_ceiling"}}) {
        uint8_t bytes[kConfigBlobSize]; DeviceConfig out;
        auto c = client(); c.workload = Workload::SYNTHETIC;
        TEST_ASSERT_TRUE(encodeConfig(c, bytes, sizeof(bytes)));
        if (item.offset == 20) put32(bytes + 20, 868100);
        else bytes[item.offset] = item.value;
        reseal(bytes, sizeof(bytes));
        TEST_ASSERT_EQUAL_STRING(item.error, decodeConfig(bytes, sizeof(bytes), out));
        TEST_ASSERT_EQUAL_UINT8(uint8_t(DeviceRole::UNSET), uint8_t(out.role));
    }
}
void test_valid_integrity_blob_reserved_bytes() {
    uint8_t bytes[kConfigBlobSize]; DeviceConfig out;
    for (unsigned offset : {15u, 25u, 26u, 27u}) {
        TEST_ASSERT_TRUE(encodeConfig(client(), bytes, sizeof(bytes)));
        bytes[offset] = 1; reseal(bytes, sizeof(bytes));
        TEST_ASSERT_EQUAL_STRING("config_corrupt", decodeConfig(bytes, sizeof(bytes), out));
    }
    for (unsigned offset : {7u, 14u, 15u}) {
        uint8_t v1[sizeof(goldenV1)];
        for (size_t n = 0; n < sizeof(v1); ++n) v1[n] = goldenV1[n];
        v1[offset] = 1; reseal(v1, sizeof(v1));
        TEST_ASSERT_EQUAL_STRING("config_corrupt", decodeConfig(v1, sizeof(v1), out));
    }
}
// Property: over seeded random records, a configuration encodes exactly
// when it validates, and every encoded record decodes to itself.
void test_random_configurations_encode_only_when_valid_and_round_trip() {
    uint32_t state = 0x2545F491u;
    const auto next = [&state] { state ^= state << 13; state ^= state >> 17; state ^= state << 5; return state; };
    unsigned valid = 0;
    for (unsigned i = 0; i < 20000; ++i) {
        DeviceConfig c;
        c.role = static_cast<DeviceRole>(next() % 4);
        c.networkId = uint16_t(next() % 4 ? next() : 0);
        c.gatewayId = uint16_t(next() % 3 ? 1 + next() % 300 : next());
        c.nodeId = c.role == DeviceRole::GATEWAY && next() % 4 ? c.gatewayId : uint16_t(next() % 3 ? 1 + next() % 300 : next());
        c.helloIntervalMs = next() % 4 ? 1000 + next() % 3599001 : next();
        c.rf.frequencyKhz = next() % 4 ? board::minFrequencyKhz + next() % (board::maxFrequencyKhz - board::minFrequencyKhz + 1)
                                       : next() % 3000000;
        c.rf.txPowerDbm = int8_t(next() % 4 ? -9 + int(next() % 32) : int(next() % 256) - 128);
        c.payloadCeiling = uint8_t(next() % 4 ? 1 + next() % multiclient::kMaxData : next() % 256);
        c.workload = static_cast<Workload>(next() % 5 ? next() % 2 : next() % 256);
        uint8_t bytes[kConfigBlobSize];
        const bool ok = validateConfig(c) == nullptr;
        TEST_ASSERT_EQUAL(ok, encodeConfig(c, bytes, sizeof(bytes)));
        if (!ok) continue;
        ++valid;
        DeviceConfig out; uint16_t stored = 0;
        TEST_ASSERT_NULL(decodeConfig(bytes, sizeof(bytes), out, &stored));
        TEST_ASSERT_EQUAL_UINT16(kConfigSchema, stored);
        same(c, out);
    }
    TEST_ASSERT_GREATER_THAN_UINT(1000, valid);
}
}
void setUp() {}
void tearDown() {}
int main() {
    UNITY_BEGIN();
    RUN_TEST(test_unset_and_unknown_role); RUN_TEST(test_valid_client_and_gateway);
    RUN_TEST(test_role_id_constraints); RUN_TEST(test_network_full_range);
    RUN_TEST(test_reserved_ids); RUN_TEST(test_schema_and_interval);
    RUN_TEST(test_frequency_stays_inside_the_board_band);
    RUN_TEST(test_tx_power_stays_inside_the_pa_range);
    RUN_TEST(test_payload_ceiling_and_workload);
    RUN_TEST(test_defaults_are_valid_and_documented);
    RUN_TEST(test_blob_roundtrip); RUN_TEST(test_golden_schema_2_records);
    RUN_TEST(test_schema_1_record_migrates_with_defaults);
    RUN_TEST(test_blob_corruption_each_byte);
    RUN_TEST(test_blob_partial_missing_oversize_and_invalid_save);
    RUN_TEST(test_valid_integrity_blob_unsupported_schema);
    RUN_TEST(test_valid_integrity_blob_unsupported_role);
    RUN_TEST(test_valid_integrity_blob_invalid_ids);
    RUN_TEST(test_valid_integrity_blob_invalid_settings);
    RUN_TEST(test_valid_integrity_blob_reserved_bytes);
    RUN_TEST(test_random_configurations_encode_only_when_valid_and_round_trip);
    return UNITY_END();
}
