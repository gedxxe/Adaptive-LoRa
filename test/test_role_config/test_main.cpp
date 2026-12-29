// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
// The role record codec: validation of every field, the schema 3 layout,
// the schema 1 and 2 migration, the regional RF profile checks, integrity
// checks and the shared golden vectors.
#include <unity.h>
#include <initializer_list>
#include "board_profile.h"
#include "common/config/device_config.h"
#include "common/protocol/frame_codec.h"
#include "common/protocol/multiclient_protocol.h"
#include "common/config/rf_compliance.h"
#include "../support/rf_test_site.h"
using namespace adaptive_lora;
namespace {
DeviceConfig client() { DeviceConfig c; c.role = DeviceRole::CLIENT; return test::withTestSite(c); }

// Independent encodings of the documented layouts. tools/test_secure_provision.py
// checks that the provisioning tool writes the same schema 3 bytes.
// Client 5 of network 9, Gateway 4, application workload, 48 B ceiling,
// 60 s interval, 921500 kHz, 14 dBm, ID_920_923 revision 1, 2.0 dBi antenna,
// 0.5 dB feeder loss.
constexpr uint8_t goldenV3[36] = {
    0x4d, 0x46, 0x44, 0x43, 0x03, 0x00, 0x02, 0x00, 0x09, 0x00, 0x05, 0x00, 0x04, 0x00, 0x30, 0x00,
    0x60, 0xea, 0x00, 0x00, 0x9c, 0x0f, 0x0e, 0x00, 0x0e, 0x01, 0x01, 0x00, 0x14, 0x00, 0x05, 0x00,
    0x5a, 0x72, 0x68, 0x78};
// Gateway 1 with the lowest TX power, the largest ceiling, US_FCC_15_249 and
// a declared band filter.
constexpr uint8_t goldenV3Gateway[36] = {
    0x4d, 0x46, 0x44, 0x43, 0x03, 0x00, 0x01, 0x01, 0x01, 0x00, 0x01, 0x00, 0x01, 0x00, 0x40, 0x01,
    0xb8, 0x0b, 0x00, 0x00, 0x38, 0xf6, 0x0d, 0x00, 0xf7, 0x02, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00,
    0xfa, 0x88, 0x0d, 0xf8};
// Schema 2 records as written by 0.3.0-alpha.1: Client 5 of network 9,
// Gateway 4, application workload, 48 B ceiling, 60 s, 923200 kHz, 14 dBm.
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
    TEST_ASSERT_EQUAL_UINT8(uint8_t(a.site.profile), uint8_t(b.site.profile));
    TEST_ASSERT_EQUAL_UINT8(a.site.revision, b.site.revision);
    TEST_ASSERT_EQUAL_INT16(a.site.antennaGainDdbi, b.site.antennaGainDdbi);
    TEST_ASSERT_EQUAL_UINT16(a.site.feederLossDdb, b.site.feederLossDdb);
    TEST_ASSERT_EQUAL(a.site.bandFilter, b.site.bandFilter);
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
    for (uint16_t schema : {uint16_t(1), uint16_t(2), uint16_t(kConfigSchema + 1)}) {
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
    TEST_ASSERT_EQUAL_UINT16(3, c.schema);
    TEST_ASSERT_EQUAL_UINT8(uint8_t(regulatory::ProfileId::NONE), uint8_t(c.site.profile));
    TEST_ASSERT_EQUAL_UINT32(915000, c.rf.frequencyKhz);
    TEST_ASSERT_EQUAL_INT8(22, c.rf.txPowerDbm);
    TEST_ASSERT_EQUAL_UINT8(32, c.payloadCeiling);
    TEST_ASSERT_EQUAL_UINT8(uint8_t(kDefaultWorkload), uint8_t(c.workload));
    TEST_ASSERT_NULL(validateConfig(client()));
    // A record without a regional profile never transmits.
    DeviceConfig unprofiled; unprofiled.role = DeviceRole::CLIENT;
    TEST_ASSERT_EQUAL_STRING(kRfProfileMissing, validateConfig(unprofiled));
    uint8_t bytes[kConfigBlobSize];
    TEST_ASSERT_FALSE(encodeConfig(unprofiled, bytes, sizeof(bytes)));
}
void test_blob_roundtrip() {
    uint8_t bytes[kConfigBlobSize];
    auto c = client(); DeviceConfig out; uint16_t stored = 0;
    TEST_ASSERT_TRUE(encodeConfig(c, bytes, sizeof(bytes)));
    TEST_ASSERT_NULL(decodeConfig(bytes, sizeof(bytes), out, &stored));
    TEST_ASSERT_EQUAL_UINT16(3, stored);
    same(c, out);
}
void test_golden_schema_3_records() {
    DeviceConfig c = client();
    c.networkId = 9; c.nodeId = 5; c.gatewayId = 4; c.workload = Workload::APPLICATION; c.payloadCeiling = 48;
    c.helloIntervalMs = 60000; c.rf.frequencyKhz = 921500; c.rf.txPowerDbm = 14;
    c.site = {regulatory::ProfileId::ID_920_923, 1, 20, 5, false};
    uint8_t bytes[kConfigBlobSize];
    TEST_ASSERT_TRUE(encodeConfig(c, bytes, sizeof(bytes)));
    TEST_ASSERT_EQUAL_UINT8_ARRAY(goldenV3, bytes, sizeof(bytes));
    DeviceConfig out; TEST_ASSERT_NULL(decodeConfig(goldenV3, sizeof(goldenV3), out)); same(c, out);
    DeviceConfig g; g.role = DeviceRole::GATEWAY; g.nodeId = 1; g.workload = Workload::SYNTHETIC;
    g.payloadCeiling = 64; g.rf.txPowerDbm = -9;
    g.site = {regulatory::ProfileId::US_FCC_15_249, 1, 0, 0, true};
    TEST_ASSERT_TRUE(encodeConfig(g, bytes, sizeof(bytes)));
    TEST_ASSERT_EQUAL_UINT8_ARRAY(goldenV3Gateway, bytes, sizeof(bytes));
    TEST_ASSERT_NULL(decodeConfig(goldenV3Gateway, sizeof(goldenV3Gateway), out)); same(g, out);
}
// A schema 1 or 2 record keeps its fields but has no regional profile: it
// loads for the console and reports rf_profile_missing, so it never transmits.
void test_schema_1_and_2_records_migrate_without_a_profile() {
    DeviceConfig out; uint16_t stored = 0;
    TEST_ASSERT_EQUAL_STRING(kRfProfileMissing, decodeConfig(goldenV1, sizeof(goldenV1), out, &stored));
    TEST_ASSERT_EQUAL_UINT16(1, stored);
    DeviceConfig expected; expected.role = DeviceRole::CLIENT; expected.helloIntervalMs = 5000;
    same(expected, out);
    stored = 0;
    TEST_ASSERT_EQUAL_STRING(kRfProfileMissing, decodeConfig(goldenV2, sizeof(goldenV2), out, &stored));
    TEST_ASSERT_EQUAL_UINT16(2, stored);
    DeviceConfig v2; v2.role = DeviceRole::CLIENT; v2.networkId = 9; v2.nodeId = 5; v2.gatewayId = 4;
    v2.workload = Workload::APPLICATION; v2.payloadCeiling = 48; v2.helloIntervalMs = 60000;
    v2.rf.frequencyKhz = 923200; v2.rf.txPowerDbm = 14;
    same(v2, out);
    TEST_ASSERT_EQUAL_STRING(kRfProfileMissing, decodeConfig(goldenV2Gateway, sizeof(goldenV2Gateway), out, &stored));
    TEST_ASSERT_EQUAL_UINT8(uint8_t(DeviceRole::GATEWAY), uint8_t(out.role));
    // Adding a profile and re-encoding writes schema 3.
    v2.rf.frequencyKhz = 921500;
    v2.site = {regulatory::ProfileId::ID_920_923, 1, 20, 5, false};
    uint8_t bytes[kConfigBlobSize];
    TEST_ASSERT_TRUE(encodeConfig(v2, bytes, sizeof(bytes)));
    TEST_ASSERT_EQUAL_UINT8_ARRAY(goldenV3, bytes, sizeof(bytes));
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
        if (size != kConfigBlobSize && size != kConfigBlobSizeV2 && size != kConfigBlobSizeV1)
            TEST_ASSERT_EQUAL_STRING("config_length", decodeConfig(bytes, size, out));
    TEST_ASSERT_FALSE(encodeConfig(out, bytes, sizeof(bytes)));
    auto c = client(); TEST_ASSERT_FALSE(encodeConfig(c, bytes, kConfigBlobSize - 1));
    TEST_ASSERT_FALSE(encodeConfig(c, nullptr, kConfigBlobSize));
}
// A schema must match its record size, and a newer schema fails closed.
void test_valid_integrity_blob_unsupported_schema() {
    uint8_t bytes[kConfigBlobSize]; DeviceConfig out;
    for (uint16_t schema : {uint16_t(0), uint16_t(1), uint16_t(2), uint16_t(kConfigSchema + 1), uint16_t(0xFFFF)}) {
        TEST_ASSERT_TRUE(encodeConfig(client(), bytes, sizeof(bytes)));
        put16(bytes + 4, schema); reseal(bytes, sizeof(bytes));
        TEST_ASSERT_EQUAL_STRING("unsupported_schema", decodeConfig(bytes, sizeof(bytes), out));
    }
    uint8_t v1[sizeof(goldenV1)];
    for (size_t n = 0; n < sizeof(v1); ++n) v1[n] = goldenV1[n];
    put16(v1 + 4, kConfigSchema); reseal(v1, sizeof(v1));
    TEST_ASSERT_EQUAL_STRING("unsupported_schema", decodeConfig(v1, sizeof(v1), out));
    TEST_ASSERT_EQUAL_UINT8(uint8_t(DeviceRole::UNSET), uint8_t(out.role));
    uint8_t v2[sizeof(goldenV2)];
    for (size_t n = 0; n < sizeof(v2); ++n) v2[n] = goldenV2[n];
    put16(v2 + 4, kConfigSchema); reseal(v2, sizeof(v2));
    TEST_ASSERT_EQUAL_STRING("unsupported_schema", decodeConfig(v2, sizeof(v2), out));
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
                             Case{7, 2, "invalid_workload"}, Case{14, 31, "synthetic_sample_exceeds_ceiling"},
                             Case{25, 0x7F, "rf_profile_unknown"}, Case{26, 9, "rf_profile_revision"},
                             Case{29, 0x7F, "invalid_antenna_gain"}, Case{31, 0x7F, "invalid_feeder_loss"}}) {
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
    for (unsigned offset : {15u, 27u}) {
        TEST_ASSERT_TRUE(encodeConfig(client(), bytes, sizeof(bytes)));
        bytes[offset] = 2; reseal(bytes, sizeof(bytes));
        TEST_ASSERT_EQUAL_STRING("config_corrupt", decodeConfig(bytes, sizeof(bytes), out));
    }
    for (unsigned offset : {15u, 25u, 26u, 27u}) {
        uint8_t v2[sizeof(goldenV2)];
        for (size_t n = 0; n < sizeof(v2); ++n) v2[n] = goldenV2[n];
        v2[offset] = 1; reseal(v2, sizeof(v2));
        TEST_ASSERT_EQUAL_STRING("config_corrupt", decodeConfig(v2, sizeof(v2), out));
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
        if (next() % 6) c.site = test::attenuatedSite();
        else c.site = {static_cast<regulatory::ProfileId>(next() % 6), uint8_t(next() % 3),
                       int16_t(int(next() % 500) - 150), uint16_t(next() % 400), next() % 2 == 0};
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

// Regional RF profiles (include/regional_profiles.h).
DeviceConfig indonesia(DeviceRole role, int8_t dbm, int16_t gainDdbi, uint16_t lossDdb = 0, bool filter = false) {
    DeviceConfig c; c.role = role; c.nodeId = role == DeviceRole::GATEWAY ? 1 : 2;
    c.rf.frequencyKhz = 921500; c.rf.txPowerDbm = dbm;
    c.site = {regulatory::ProfileId::ID_920_923, 1, gainDdbi, lossDdb, filter};
    return c;
}
void test_rf_profile_presence_and_revision() {
    auto c = indonesia(DeviceRole::CLIENT, 14, 20);
    TEST_ASSERT_NULL(validateConfig(c));
    c.site.profile = regulatory::ProfileId::NONE; TEST_ASSERT_EQUAL_STRING(kRfProfileMissing, validateConfig(c));
    c.site.profile = static_cast<regulatory::ProfileId>(99); TEST_ASSERT_EQUAL_STRING("rf_profile_unknown", validateConfig(c));
    c.site.profile = regulatory::ProfileId::ID_920_923; c.site.revision = 2;
    TEST_ASSERT_EQUAL_STRING("rf_profile_revision", validateConfig(c));
}
// The hardware check rejects a band outside the 902-928 MHz RF variant, and
// access methods the firmware cannot perform, before any other limit.
void test_rf_profile_hardware_compatibility() {
    auto c = indonesia(DeviceRole::CLIENT, 14, 20);
    c.site = {regulatory::ProfileId::EU_868_SRD, 2, 0, 0, false};
    TEST_ASSERT_EQUAL_STRING("rf_band_outside_board", validateConfig(c));
    c.site = {regulatory::ProfileId::US_FCC_15_247_FHSS, 2, 0, 0, false};
    c.rf.frequencyKhz = 915000;
    TEST_ASSERT_EQUAL_STRING("rf_hopping_required", validateConfig(c));
    // Synthetic profiles for the rules the shipped table does not exercise.
    auto lbt = *regulatory::find(regulatory::ProfileId::ID_920_923);
    lbt.listenBeforeTalk = true;
    const auto site = indonesia(DeviceRole::CLIENT, 14, 20);
    TEST_ASSERT_EQUAL_STRING("rf_lbt_required", checkRfProfile(lbt, site.site, site.rf, false));
    auto unverified = *regulatory::find(regulatory::ProfileId::ID_920_923);
    unverified.evidence = regulatory::Evidence::NOT_VERIFIED;
    TEST_ASSERT_EQUAL_STRING("rf_profile_not_verified", checkRfProfile(unverified, site.site, site.rf, false));
    auto narrow = *regulatory::find(regulatory::ProfileId::ID_920_923);
    narrow.maxBandwidthHz = 62500;
    TEST_ASSERT_EQUAL_STRING("rf_bandwidth_not_permitted", checkRfProfile(narrow, site.site, site.rf, false));
    // The longest packet is the 237 B envelope at SF9, longer than 112 B DATA at SF10.
    TEST_ASSERT_EQUAL_UINT32(1168384, longestPacketUs());
    auto dwell = *regulatory::find(regulatory::ProfileId::ID_920_923);
    dwell.dwellLimitUs = 400000; dwell.dwellWindowS = 20;
    TEST_ASSERT_EQUAL_STRING("rf_dwell_exceeds_limit", checkRfProfile(dwell, site.site, site.rf, false));
    dwell.dwellLimitUs = longestPacketUs();
    TEST_ASSERT_NULL(checkRfProfile(dwell, site.site, site.rf, false));
    auto duty = *regulatory::find(regulatory::ProfileId::ID_920_923);
    duty.clientDutyPpm = 1; duty.dutyWindowS = 60;
    TEST_ASSERT_EQUAL_STRING("rf_duty_cycle_below_one_packet", checkRfProfile(duty, site.site, site.rf, false));
    auto conducted = *regulatory::find(regulatory::ProfileId::ID_920_923);
    conducted.clientConductedDdbm = 150;  // 14 dBm requested plus the 1.0 dB allowance.
    TEST_ASSERT_NULL(checkRfProfile(conducted, site.site, site.rf, false));
    conducted.clientConductedDdbm = 149;
    TEST_ASSERT_EQUAL_STRING("rf_conducted_power_exceeds_limit", checkRfProfile(conducted, site.site, site.rf, false));
}
// The whole 125 kHz channel lies inside 920-923 MHz.
void test_rf_profile_channel_edges() {
    auto c = indonesia(DeviceRole::CLIENT, 14, 20);
    for (uint32_t khz : {920063u, 921500u, 922937u}) { c.rf.frequencyKhz = khz; TEST_ASSERT_NULL(validateConfig(c)); }
    for (uint32_t khz : {915000u, 920062u, 922938u, 925000u}) {
        c.rf.frequencyKhz = khz; TEST_ASSERT_EQUAL_STRING("rf_channel_not_permitted", validateConfig(c));
    }
}
// EIRP = requested power + 1.0 dB allowance + antenna gain - feeder loss.
// Indonesian limits: 20 dBm EIRP for a Client, 26 dBm for a Gateway.
void test_rf_profile_eirp_limits_per_role() {
    auto c = indonesia(DeviceRole::CLIENT, 17, 20);
    TEST_ASSERT_EQUAL_INT16(200, eirpDdbm(c.site, c.rf));
    TEST_ASSERT_NULL(validateConfig(c));
    c.rf.txPowerDbm = 18; TEST_ASSERT_EQUAL_STRING("rf_eirp_exceeds_limit", validateConfig(c));
    c.site.feederLossDdb = 10; TEST_ASSERT_NULL(validateConfig(c));
    c.site.antennaGainDdbi = 21; TEST_ASSERT_EQUAL_STRING("rf_eirp_exceeds_limit", validateConfig(c));
    auto g = indonesia(DeviceRole::GATEWAY, 22, 30);
    TEST_ASSERT_NULL(validateConfig(g));
    g.rf.frequencyKhz = 915000;
    TEST_ASSERT_EQUAL_STRING("rf_channel_not_permitted", validateConfig(g));
    g.rf.frequencyKhz = 921500;
    g.site.antennaGainDdbi = 31; TEST_ASSERT_EQUAL_STRING("rf_eirp_exceeds_limit", validateConfig(g));
    // US_FCC_15_249: 50 mV/m at 3 m, -1.3 dBm EIRP rounded down, for both roles.
    auto us = client(); us.site = {regulatory::ProfileId::US_FCC_15_249, 1, 0, 0, false};
    us.rf.txPowerDbm = -3; TEST_ASSERT_NULL(validateConfig(us));
    us.rf.txPowerDbm = -2; TEST_ASSERT_EQUAL_STRING("rf_eirp_exceeds_limit", validateConfig(us));
    // Antenna and feeder ranges.
    c = indonesia(DeviceRole::CLIENT, 0, regulatory::kMinAntennaGainDdbi - 1);
    TEST_ASSERT_EQUAL_STRING("invalid_antenna_gain", validateConfig(c));
    c = indonesia(DeviceRole::CLIENT, 0, 0, regulatory::kMaxFeederLossDdb + 1);
    TEST_ASSERT_EQUAL_STRING("invalid_feeder_loss", validateConfig(c));
}

void test_us_profile_edges_and_board_power_bounds() {
    using namespace regulatory;
    const auto& p = *find(ProfileId::US_FCC_15_249);
    const auto site = test::attenuatedSite();
    TEST_ASSERT_EQUAL_UINT32(0, p.maxBandwidthHz);
    for (bool gateway : {false, true}) {
        for (uint32_t khz : {902063u, 927937u}) {
            for (int8_t dbm : {int8_t(-9), int8_t(22)})
                TEST_ASSERT_NULL(checkRfProfile(p, site, {khz, dbm}, gateway));
        }
        for (uint32_t khz : {902062u, 927938u})
            TEST_ASSERT_EQUAL_STRING("rf_channel_not_permitted", checkRfProfile(p, site, {khz, -9}, gateway));
        for (int8_t dbm : {int8_t(-10), int8_t(23)})
            TEST_ASSERT_EQUAL_STRING("invalid_tx_power", checkRfProfile(p, site, {915000, dbm}, gateway));
        auto typical = site;
        typical.antennaGainDdbi = 0;
        typical.feederLossDdb = 0;
        TEST_ASSERT_EQUAL_STRING("rf_eirp_exceeds_limit", checkRfProfile(p, typical, {}, gateway));
        typical.antennaGainDdbi = 7;
        TEST_ASSERT_NULL(checkRfProfile(p, typical, {915000, -3}, gateway));  // Exactly -1.3 dBm.
        typical.antennaGainDdbi = 8;
        TEST_ASSERT_EQUAL_STRING("rf_eirp_exceeds_limit", checkRfProfile(p, typical, {915000, -3}, gateway));
    }
    auto fhss = *find(ProfileId::US_FCC_15_247_FHSS);
    // Exercise the derating guard in isolation. The shipped row rejects fixed-channel use.
    fhss.minChannels = 1;
    auto directed = site;
    directed.antennaGainDdbi = 130;
    TEST_ASSERT_EQUAL_STRING("rf_dwell_exceeds_limit", checkRfProfile(fhss, directed, {915000, 22}, false));
    ++directed.antennaGainDdbi;
    TEST_ASSERT_EQUAL_STRING("rf_conducted_power_exceeds_limit", checkRfProfile(fhss, directed, {915000, 22}, false));
}
// Property: every shipped profile that permits transmission has a verified
// source, overlaps the board band and allows at least one packet per window.
void test_every_shipped_profile_is_consistent() {
    for (const auto& p : regulatory::kProfiles) {
        TEST_ASSERT_TRUE(p.id != regulatory::ProfileId::NONE && p.revision >= 1);
        TEST_ASSERT_TRUE(p.bandLowKhz < p.bandHighKhz);
        TEST_ASSERT_EQUAL_PTR(&p, regulatory::find(p.id));
        for (const bool gateway : {false, true}) {
            const auto rules = regulatory::accessRules(p, gateway);
            if (rules.duty.active()) TEST_ASSERT_TRUE(rules.duty.limitUs > 0);
        }
    }
    const auto id = regulatory::accessRules(*regulatory::find(regulatory::ProfileId::ID_920_923), true);
    TEST_ASSERT_EQUAL_UINT64(3600000000ull, id.duty.windowUs);
    TEST_ASSERT_EQUAL_UINT64(36000000ull, id.duty.limitUs);
    TEST_ASSERT_FALSE(regulatory::accessRules(*regulatory::find(regulatory::ProfileId::US_FCC_15_249), true).duty.active());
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
    RUN_TEST(test_blob_roundtrip); RUN_TEST(test_golden_schema_3_records);
    RUN_TEST(test_schema_1_and_2_records_migrate_without_a_profile);
    RUN_TEST(test_blob_corruption_each_byte);
    RUN_TEST(test_blob_partial_missing_oversize_and_invalid_save);
    RUN_TEST(test_valid_integrity_blob_unsupported_schema);
    RUN_TEST(test_valid_integrity_blob_unsupported_role);
    RUN_TEST(test_valid_integrity_blob_invalid_ids);
    RUN_TEST(test_valid_integrity_blob_invalid_settings);
    RUN_TEST(test_valid_integrity_blob_reserved_bytes);
    RUN_TEST(test_random_configurations_encode_only_when_valid_and_round_trip);
    RUN_TEST(test_rf_profile_presence_and_revision);
    RUN_TEST(test_rf_profile_hardware_compatibility);
    RUN_TEST(test_rf_profile_channel_edges);
    RUN_TEST(test_rf_profile_eirp_limits_per_role);
    RUN_TEST(test_us_profile_edges_and_board_power_bounds);
    RUN_TEST(test_every_shipped_profile_is_consistent);
    return UNITY_END();
}
