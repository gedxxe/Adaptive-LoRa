// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#include <unity.h>
#include <cstring>
#include <initializer_list>
#include <limits>
#include "app/nvs_config_store.h"
#include "app/preferences_config_storage.h"
#include "common/protocol/frame_codec.h"
#include "../support/fake_config_storage.h"
#include "../support/rf_test_site.h"

using namespace adaptive_lora;
using namespace adaptive_lora::test;
namespace {
constexpr uint8_t goldenClient[24] = {
    0x4d, 0x46, 0x44, 0x43, 0x01, 0x00, 0x02, 0x00,
    0x01, 0x00, 0x02, 0x00, 0x01, 0x00, 0x00, 0x00,
    0x88, 0x13, 0x00, 0x00, 0xe7, 0x73, 0xe5, 0x84
};
// The same Client as a schema 2 record with the application workload.
constexpr uint8_t goldenClientV2[32] = {
    0x4d, 0x46, 0x44, 0x43, 0x02, 0x00, 0x02, 0x00, 0x01, 0x00, 0x02, 0x00, 0x01, 0x00, 0x20, 0x00,
    0x88, 0x13, 0x00, 0x00, 0x38, 0xf6, 0x0d, 0x00, 0x16, 0x00, 0x00, 0x00, 0x59, 0x74, 0x8b, 0x77};
// The same Client as the schema 3 record that saving client() writes, with
// the test installation of rf_test_site.h.
constexpr uint8_t goldenClientV3[36] = {
    0x4d, 0x46, 0x44, 0x43, 0x03, 0x00, 0x02, 0x00, 0x01, 0x00, 0x02, 0x00, 0x01, 0x00, 0x20, 0x00,
    0x88, 0x13, 0x00, 0x00, 0x38, 0xf6, 0x0d, 0x00, 0x16, 0x02, 0x01, 0x00, 0x9c, 0xff, 0x2c, 0x01,
    0x95, 0xf2, 0x3f, 0x2c};
// The role record lives in the wire-v7 namespace of alora_nvs (ADR-053, ADR-057).
constexpr char expectedNamespace[] = "alora_v7cfg";
// The stored fixture is the original schema 1 record. Its field errors still
// come first; a valid schema 1 record loads without a regional profile and
// reports rf_profile_missing. Saves write schema 3.
DeviceConfig client() {
    DeviceConfig c; c.role = DeviceRole::CLIENT; c.helloIntervalMs = 5000; c.workload = Workload::APPLICATION;
    return withTestSite(c);
}
DeviceConfig gateway() { auto c = client(); c.role = DeviceRole::GATEWAY; c.nodeId = c.gatewayId; return c; }
DeviceConfig sentinel() { auto c = gateway(); c.networkId = 91; c.nodeId = c.gatewayId = 73; c.helloIntervalMs = 9000; return c; }
void sameConfig(const DeviceConfig& a, const DeviceConfig& b) {
    TEST_ASSERT_EQUAL_UINT16(a.schema, b.schema);
    TEST_ASSERT_EQUAL_UINT8(uint8_t(a.role), uint8_t(b.role));
    TEST_ASSERT_EQUAL_UINT16(a.networkId, b.networkId);
    TEST_ASSERT_EQUAL_UINT16(a.nodeId, b.nodeId);
    TEST_ASSERT_EQUAL_UINT16(a.gatewayId, b.gatewayId);
    TEST_ASSERT_EQUAL_UINT32(a.helloIntervalMs, b.helloIntervalMs);
}
// Fixture construction only: semantic-invalid stored blobs need a valid hash.
void reseal(uint8_t* bytes, size_t length = kConfigBlobSizeV1) {
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i + 4 < length; ++i) hash = (hash ^ bytes[i]) * 16777619u;
    put32(bytes + length - 4, hash);
}
unsigned count(const FakeConfigStorage& b, StorageCall wanted) {
    unsigned n = 0;
    for (size_t i = 0; i < b.traceLength; ++i) if (b.trace[i].call == wanted) ++n;
    return n;
}
void cleanup(const FakeConfigStorage& b) {
    TEST_ASSERT_FALSE(b.violation);
    TEST_ASSERT_FALSE(b.active);
    TEST_ASSERT_EQUAL_UINT(b.successfulBegins, b.ends);
    for (size_t i = 0; i < b.traceLength; ++i) {
        const auto& t = b.trace[i];
        if (t.call == StorageCall::BEGIN_READ || t.call == StorageCall::BEGIN_WRITE)
            TEST_ASSERT_EQUAL_MEMORY(expectedNamespace, t.identifier, sizeof(expectedNamespace));
        else if (t.call != StorageCall::END) TEST_ASSERT_EQUAL_STRING("device", t.identifier);
        if (t.call == StorageCall::READ)
            TEST_ASSERT_TRUE(t.length == kConfigBlobSizeV1 || t.length == kConfigBlobSizeV2 ||
                             t.length == kConfigBlobSize);
        if (t.call == StorageCall::WRITE) TEST_ASSERT_EQUAL_UINT(kConfigBlobSize, t.length);
    }
}
void order(const FakeConfigStorage& b, std::initializer_list<StorageCall> expected) {
    TEST_ASSERT_EQUAL_UINT(expected.size(), b.traceLength);
    size_t i = 0;
    for (auto call : expected) TEST_ASSERT_EQUAL_INT(int(call), int(b.trace[i++].call));
    cleanup(b);
}
struct Fixture {
    FakeConfigStorage b;
    NvsConfigStore store{b};
    Fixture() { std::memcpy(b.bytes, goldenClient, sizeof(goldenClient)); b.length = sizeof(goldenClient); }
    void loadError(const char* expected) {
        const auto before = sentinel(); auto out = before;
        TEST_ASSERT_EQUAL_STRING(expected, store.load(out)); sameConfig(before, out); cleanup(b);
    }
    void saveError(const char* expected, const DeviceConfig& c = client()) {
        const auto before = c;
        TEST_ASSERT_EQUAL_STRING(expected, store.save(c)); sameConfig(before, c); cleanup(b);
    }
    // The readback session returns these bytes instead of the stored ones:
    // by default the schema 3 record that saving client() writes.
    StorageSession& readback() {
        auto& plan = b.sessions[1]; plan.replaceReadBytes = true;
        std::memcpy(plan.readBytes, goldenClientV3, sizeof(goldenClientV3));
        return plan;
    }
};

void test_load_valid_client_and_preserved_fields() {
    Fixture f; std::memcpy(f.b.bytes, goldenClientV3, sizeof(goldenClientV3)); f.b.length = sizeof(goldenClientV3);
    DeviceConfig out; TEST_ASSERT_NULL(f.store.load(out)); sameConfig(client(), out); cleanup(f.b);
    TEST_ASSERT_EQUAL_UINT8(uint8_t(regulatory::ProfileId::US_FCC_15_249), uint8_t(out.site.profile));
}
// A valid schema 1 or 2 record has no regional profile. It loads its fields
// for the console but the load fails with rf_profile_missing.
void test_load_of_a_record_without_profile_keeps_the_radio_off() {
    Fixture f; DeviceConfig out;
    TEST_ASSERT_EQUAL_STRING(kRfProfileMissing, f.store.load(out));
    auto expected = client(); expected.site = {};
    sameConfig(expected, out);
    TEST_ASSERT_EQUAL_UINT8(uint8_t(regulatory::ProfileId::NONE), uint8_t(out.site.profile));
    TEST_ASSERT_EQUAL_UINT16(1, f.store.storedSchema());
    std::memcpy(f.b.bytes, goldenClientV2, sizeof(goldenClientV2)); f.b.length = sizeof(goldenClientV2);
    TEST_ASSERT_EQUAL_STRING(kRfProfileMissing, f.store.load(out));
    TEST_ASSERT_EQUAL_UINT16(2, f.store.storedSchema());
    cleanup(f.b);
}
void test_load_valid_gateway() {
    Fixture f; TEST_ASSERT_TRUE(encodeConfig(gateway(), f.b.bytes, sizeof(f.b.bytes))); f.b.length = kConfigBlobSize;
    DeviceConfig out; TEST_ASSERT_NULL(f.store.load(out)); sameConfig(gateway(), out); cleanup(f.b);
    TEST_ASSERT_EQUAL_UINT16(3, f.store.storedSchema());
}
void test_load_begin_failure_has_no_end_or_reads() {
    Fixture f; f.b.sessions[0].beginOk = false; f.loadError("nvs_missing_or_unreadable");
    order(f.b, {StorageCall::BEGIN_READ});
}
void test_load_missing_key() {
    Fixture f; f.b.exists = false; f.loadError("nvs_missing_or_length");
    order(f.b, {StorageCall::BEGIN_READ, StorageCall::LENGTH, StorageCall::END});
}
void test_load_empty_blob() {
    Fixture f; f.b.length = 0; f.loadError("nvs_missing_or_length");
    TEST_ASSERT_EQUAL_UINT(0, count(f.b, StorageCall::READ));
}
void test_load_all_undersized_blobs_close_without_read() {
    for (size_t length = 1; length < 24; ++length) {
        Fixture f; f.b.length = length; f.loadError("nvs_missing_or_length");
        order(f.b, {StorageCall::BEGIN_READ, StorageCall::LENGTH, StorageCall::END});
    }
}
void test_load_oversized_lengths_never_read_buffer() {
    for (size_t length : {size_t(25), size_t(31), size_t(33), std::numeric_limits<size_t>::max()}) {
        Fixture f; f.b.length = length; f.loadError("nvs_missing_or_length");
        TEST_ASSERT_EQUAL_UINT(0, count(f.b, StorageCall::READ));
    }
}
void test_load_all_short_read_counts_leave_output_unchanged() {
    for (size_t n = 0; n < 24; ++n) {
        Fixture f; f.b.sessions[0].overrideReadCount = true; f.b.sessions[0].readCount = n;
        f.loadError("nvs_read_failed");
        order(f.b, {StorageCall::BEGIN_READ, StorageCall::LENGTH, StorageCall::READ, StorageCall::END});
    }
}
void test_load_overreported_read_count_is_rejected() {
    Fixture f; f.b.sessions[0].overrideReadCount = true; f.b.sessions[0].readCount = 25;
    f.loadError("nvs_read_failed");
}
void test_load_invalid_magic_with_valid_hash() {
    Fixture f; f.b.bytes[0] ^= 1; reseal(f.b.bytes); f.loadError("config_corrupt");
}
void test_load_invalid_checksum() {
    Fixture f; f.b.bytes[20] ^= 1; f.loadError("config_corrupt");
}
void test_load_valid_hash_unsupported_schema() {
    Fixture f; put16(f.b.bytes + 4, 2); reseal(f.b.bytes); f.loadError("unsupported_schema");
}
void test_load_valid_hash_invalid_role() {
    for (uint8_t role : {uint8_t(0), uint8_t(255)}) {
        Fixture f; f.b.bytes[6] = role; reseal(f.b.bytes); f.loadError("invalid_role");
    }
}
void test_load_valid_hash_invalid_network() {
    Fixture f; put16(f.b.bytes + 8, 0); reseal(f.b.bytes); f.loadError("invalid_network_id");
}
void test_load_valid_hash_invalid_node() {
    for (uint16_t id : {uint16_t(0), uint16_t(65535)}) {
        Fixture f; put16(f.b.bytes + 10, id); reseal(f.b.bytes); f.loadError("invalid_node_id");
    }
}
void test_load_valid_hash_invalid_gateway() {
    for (uint16_t id : {uint16_t(0), uint16_t(65535)}) {
        Fixture f; put16(f.b.bytes + 12, id); reseal(f.b.bytes); f.loadError("invalid_gateway_id");
    }
}
void test_load_gateway_id_mismatch() {
    Fixture f; f.b.bytes[6] = uint8_t(DeviceRole::GATEWAY); reseal(f.b.bytes); f.loadError("gateway_id_mismatch");
}
void test_load_client_id_conflict() {
    Fixture f; put16(f.b.bytes + 10, 1); reseal(f.b.bytes); f.loadError("client_id_conflict");
}
void test_load_valid_hash_invalid_intervals() {
    for (uint32_t interval : {uint32_t(999), uint32_t(3600001)}) {
        Fixture f; put32(f.b.bytes + 16, interval); reseal(f.b.bytes); f.loadError("invalid_hello_interval");
    }
}
void test_load_each_reserved_byte_with_valid_hash() {
    for (size_t offset : {size_t(7), size_t(14), size_t(15)}) {
        Fixture f; f.b.bytes[offset] = 1; reseal(f.b.bytes); f.loadError("config_corrupt");
    }
}
void test_load_corruption_at_every_blob_byte() {
    for (size_t i = 0; i < 24; ++i) {
        Fixture f; f.b.bytes[i] ^= 0x80; f.loadError("config_corrupt");
    }
}
void test_load_begin_failure_precedes_length_and_decode_errors() {
    Fixture f; f.b.sessions[0].beginOk = false; f.b.length = 0; f.b.bytes[0] ^= 1;
    f.loadError("nvs_missing_or_unreadable"); order(f.b, {StorageCall::BEGIN_READ});
}
void test_load_length_failure_precedes_corruption() {
    Fixture f; f.b.length = 23; f.b.bytes[0] ^= 1; f.loadError("nvs_missing_or_length");
    TEST_ASSERT_EQUAL_UINT(0, count(f.b, StorageCall::READ));
}
void test_load_short_read_precedes_decode_failure() {
    Fixture f; f.b.sessions[0].overrideReadCount = true; f.b.sessions[0].readCount = 23; f.b.bytes[0] ^= 1;
    f.loadError("nvs_read_failed");
}
void test_load_corruption_then_schema_then_role_error_priority() {
    Fixture f; put16(f.b.bytes + 4, 2); f.b.bytes[6] = 255;
    f.loadError("config_corrupt"); reseal(f.b.bytes); f.loadError("unsupported_schema");
    put16(f.b.bytes + 4, 1); reseal(f.b.bytes); f.loadError("invalid_role");
}
// ERR-023. The firmware adapter opens every namespace in the dedicated
// partition. The Arduino core formats only the default nvs partition at
// startup, and a record left there by an older image is not read.
void test_firmware_adapter_uses_only_the_dedicated_partition() {
    Preferences::reset();
    PreferencesConfigStorage storage;
    NvsConfigStore store(storage);
    DeviceConfig out;
    TEST_ASSERT_EQUAL_STRING("nvs_missing_or_unreadable", store.load(out));
    Preferences old;
    TEST_ASSERT_TRUE(old.begin(expectedNamespace, false));
    TEST_ASSERT_EQUAL_UINT(sizeof(goldenClient), old.putBytes("device", goldenClient, sizeof(goldenClient)));
    old.end();
    TEST_ASSERT_EQUAL_STRING("nvs_missing_or_unreadable", store.load(out));
    TEST_ASSERT_NULL(store.save(gateway()));
    TEST_ASSERT_NULL(store.load(out));
    sameConfig(gateway(), out);
    TEST_ASSERT_FALSE(storage.begin("alora_sec", true));
    TEST_ASSERT_EQUAL_UINT(1, Preferences::entriesIn(kNvsPartition));
    TEST_ASSERT_EQUAL_UINT(1, Preferences::entriesIn("nvs"));
    const auto& opened = Preferences::opened();
    TEST_ASSERT_EQUAL_UINT(7, opened.size());
    TEST_ASSERT_EQUAL_STRING("nvs", opened[1].partition.c_str());
    for (size_t i = 0; i < opened.size(); ++i) {
        if (i == 1) continue;  // The older image's write above.
        TEST_ASSERT_EQUAL_STRING(kNvsPartition, opened[i].partition.c_str());
    }
    TEST_ASSERT_EQUAL_STRING("alora_sec", opened.back().name.c_str());
}
void test_load_readonly_exact_namespace_key_and_order() {
    Fixture f; std::memcpy(f.b.bytes, goldenClientV3, sizeof(goldenClientV3)); f.b.length = sizeof(goldenClientV3);
    DeviceConfig out; TEST_ASSERT_NULL(f.store.load(out));
    order(f.b, {StorageCall::BEGIN_READ, StorageCall::LENGTH, StorageCall::READ, StorageCall::END});
}
// A schema 1 record loads with defaults for the newer fields and reports its
// schema, so status can show a board that needs a regional profile.
void test_load_reports_the_stored_schema() {
    Fixture f; DeviceConfig out; TEST_ASSERT_EQUAL_STRING(kRfProfileMissing, f.store.load(out));
    TEST_ASSERT_EQUAL_UINT16(1, f.store.storedSchema());
    TEST_ASSERT_EQUAL_UINT16(kConfigSchema, out.schema);
    TEST_ASSERT_EQUAL_UINT32(phy::defaultFrequencyKhz, out.rf.frequencyKhz);
    TEST_ASSERT_EQUAL_INT8(phy::defaultTxPowerDbm, out.rf.txPowerDbm);
    TEST_ASSERT_EQUAL_UINT8(kDefaultPayloadCeiling, out.payloadCeiling);
    TEST_ASSERT_EQUAL_UINT8(uint8_t(kDefaultWorkload), uint8_t(out.workload));
    std::memcpy(f.b.bytes, goldenClientV2, sizeof(goldenClientV2)); f.b.length = sizeof(goldenClientV2);
    TEST_ASSERT_EQUAL_STRING(kRfProfileMissing, f.store.load(out)); sameConfig(client(), out);
    TEST_ASSERT_EQUAL_UINT16(2, f.store.storedSchema());
    TEST_ASSERT_EQUAL_UINT8(uint8_t(Workload::APPLICATION), uint8_t(out.workload));
    std::memcpy(f.b.bytes, goldenClientV3, sizeof(goldenClientV3)); f.b.length = sizeof(goldenClientV3);
    TEST_ASSERT_NULL(f.store.load(out)); sameConfig(client(), out);
    TEST_ASSERT_EQUAL_UINT16(3, f.store.storedSchema());
    f.b.bytes[0] ^= 1; f.loadError("config_corrupt");
    TEST_ASSERT_EQUAL_UINT16(0, f.store.storedSchema());
}
void test_save_client_exact_golden_blob_and_verification_order() {
    Fixture f; TEST_ASSERT_NULL(f.store.save(client()));
    TEST_ASSERT_EQUAL_UINT(kConfigBlobSize, f.b.lastWriteLength);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(goldenClientV3, f.b.lastWrite, kConfigBlobSize);
    TEST_ASSERT_EQUAL_UINT16(3, f.store.storedSchema());
    order(f.b, {StorageCall::BEGIN_WRITE, StorageCall::WRITE, StorageCall::END,
        StorageCall::BEGIN_READ, StorageCall::LENGTH, StorageCall::READ, StorageCall::END});
}
void test_save_gateway_roundtrip_and_exact_size() {
    Fixture f; TEST_ASSERT_NULL(f.store.save(gateway())); TEST_ASSERT_EQUAL_UINT(kConfigBlobSize, f.b.lastWriteLength);
    DeviceConfig decoded; TEST_ASSERT_NULL(decodeConfig(f.b.lastWrite, kConfigBlobSize, decoded)); sameConfig(gateway(), decoded); cleanup(f.b);
}
void test_save_all_invalid_configs_rejected_before_storage() {
    struct Invalid { DeviceConfig config; const char* error; };
    Invalid cases[19]{};
    for (auto& item : cases) item.config = client();
    cases[0].config.schema = 1; cases[0].error = "unsupported_schema";
    cases[1].config.role = DeviceRole::UNSET; cases[1].error = "invalid_role";
    cases[2].config.role = static_cast<DeviceRole>(255); cases[2].error = "invalid_role";
    cases[3].config.networkId = 0; cases[3].error = "invalid_network_id";
    cases[4].config.nodeId = 0; cases[4].error = "invalid_node_id";
    cases[5].config.nodeId = 65535; cases[5].error = "invalid_node_id";
    cases[6].config.gatewayId = 0; cases[6].error = "invalid_gateway_id";
    cases[7].config.gatewayId = 65535; cases[7].error = "invalid_gateway_id";
    cases[8].config.role = DeviceRole::GATEWAY; cases[8].error = "gateway_id_mismatch";
    cases[9].config.nodeId = 1; cases[9].error = "client_id_conflict";
    cases[10].config.helloIntervalMs = 999; cases[10].error = "invalid_hello_interval";
    cases[11].config.helloIntervalMs = 3600001; cases[11].error = "invalid_hello_interval";
    cases[12].config.rf.frequencyKhz = 868100; cases[12].error = "invalid_frequency";
    cases[13].config.rf.txPowerDbm = 23; cases[13].error = "invalid_tx_power";
    cases[14].config.payloadCeiling = 0; cases[14].error = "invalid_payload_ceiling";
    cases[15].config.payloadCeiling = 65; cases[15].error = "invalid_payload_ceiling";
    cases[16].config.workload = static_cast<Workload>(2); cases[16].error = "invalid_workload";
    cases[17].config.workload = Workload::SYNTHETIC; cases[17].config.payloadCeiling = 16;
    cases[17].error = "synthetic_sample_exceeds_ceiling";
    cases[18].config.site = {}; cases[18].error = kRfProfileMissing;
    for (const auto& item : cases) {
        Fixture f; f.saveError(item.error, item.config); order(f.b, {});
        TEST_ASSERT_EQUAL_UINT8_ARRAY(goldenClient, f.b.bytes, 24);
    }
}
void test_save_validation_error_precedes_open_error() {
    Fixture f; f.b.sessions[0].beginOk = false; auto c = client(); c.schema = 1; c.role = DeviceRole::UNSET;
    f.saveError("unsupported_schema", c); order(f.b, {});
}
void test_save_open_failure_has_no_end_or_readback() {
    Fixture f; f.b.sessions[0].beginOk = false; f.saveError("nvs_open_failed");
    order(f.b, {StorageCall::BEGIN_WRITE});
}
void test_save_zero_write_result() {
    Fixture f; f.b.overrideWriteCount = true; f.b.writeCount = 0; f.saveError("nvs_write_failed");
    order(f.b, {StorageCall::BEGIN_WRITE, StorageCall::WRITE, StorageCall::END});
}
void test_save_all_short_write_counts_close_without_readback() {
    for (size_t n = 1; n < kConfigBlobSize; ++n) {
        Fixture f; f.b.overrideWriteCount = true; f.b.writeCount = n; f.saveError("nvs_write_failed");
        order(f.b, {StorageCall::BEGIN_WRITE, StorageCall::WRITE, StorageCall::END});
    }
}
void test_save_overreported_write_count_is_rejected() {
    Fixture f; f.b.overrideWriteCount = true; f.b.writeCount = kConfigBlobSize + 1; f.saveError("nvs_write_failed");
    TEST_ASSERT_EQUAL_UINT(0, count(f.b, StorageCall::READ));
}
void test_save_write_failure_precedes_scripted_readback_failure() {
    Fixture f; f.b.overrideWriteCount = true; f.b.sessions[1].beginOk = false; f.saveError("nvs_write_failed");
    TEST_ASSERT_EQUAL_UINT(1, f.b.begins); TEST_ASSERT_EQUAL_UINT(0, count(f.b, StorageCall::LENGTH));
}
void test_save_write_failure_can_follow_backing_mutation_without_success() {
    Fixture f; auto c = client(); c.nodeId = 19;
    f.b.overrideWriteCount = true; f.b.mutateOnWriteFailure = true; f.saveError("nvs_write_failed", c);
    DeviceConfig out; TEST_ASSERT_NULL(decodeConfig(f.b.bytes, kConfigBlobSize, out)); sameConfig(c, out);
    TEST_ASSERT_EQUAL_UINT(1, f.b.begins); // Failure does not promise rollback.
}
void test_save_readback_open_failure_no_extra_end() {
    Fixture f; f.b.sessions[1].beginOk = false; f.saveError("nvs_missing_or_unreadable");
    order(f.b, {StorageCall::BEGIN_WRITE, StorageCall::WRITE, StorageCall::END, StorageCall::BEGIN_READ});
}
void test_save_readback_all_wrong_lengths() {
    for (size_t n = 0; n < kConfigBlobSize + 2; ++n) {
        if (n == kConfigBlobSizeV1 || n == kConfigBlobSizeV2 || n == kConfigBlobSize) continue;
        Fixture f; f.b.sessions[1].overrideLength = true; f.b.sessions[1].reportedLength = n;
        f.saveError("nvs_missing_or_length");
        order(f.b, {StorageCall::BEGIN_WRITE, StorageCall::WRITE, StorageCall::END,
            StorageCall::BEGIN_READ, StorageCall::LENGTH, StorageCall::END});
    }
}
void test_save_readback_all_short_read_counts() {
    for (size_t n = 0; n < kConfigBlobSize; ++n) {
        Fixture f; f.b.sessions[1].overrideReadCount = true; f.b.sessions[1].readCount = n;
        f.saveError("nvs_read_failed"); TEST_ASSERT_EQUAL_UINT(2, f.b.ends);
    }
}
void test_save_readback_overreported_count() {
    Fixture f; f.b.sessions[1].overrideReadCount = true; f.b.sessions[1].readCount = kConfigBlobSize + 1;
    f.saveError("nvs_read_failed");
}
void test_save_readback_invalid_magic_with_valid_hash() {
    Fixture f; auto& plan = f.readback(); plan.readBytes[0] ^= 1; reseal(plan.readBytes, kConfigBlobSize);
    f.saveError("config_corrupt");
}
void test_save_readback_checksum_corruption() {
    Fixture f; f.readback().readBytes[28] ^= 1; f.saveError("config_corrupt");
}
void test_save_readback_unsupported_schema_propagates() {
    Fixture f; auto& plan = f.readback(); put16(plan.readBytes + 4, 4); reseal(plan.readBytes, kConfigBlobSize);
    f.saveError("unsupported_schema");
}
// A readback of an older record is not the record just written. It decodes
// without a regional profile, so the save fails with that reason.
void test_save_readback_of_an_older_schema_fails_verification() {
    Fixture f; auto& plan = f.readback(); std::memcpy(plan.readBytes, goldenClient, sizeof(goldenClient));
    plan.overrideLength = true; plan.reportedLength = sizeof(goldenClient);
    plan.overrideReadCount = true; plan.readCount = sizeof(goldenClient);
    f.saveError(kRfProfileMissing); TEST_ASSERT_EQUAL_UINT(2, f.b.ends);
}
void test_save_readback_invalid_role_propagates() {
    Fixture f; auto& plan = f.readback(); plan.readBytes[6] = 255; reseal(plan.readBytes, kConfigBlobSize);
    f.saveError("invalid_role");
}
void test_save_readback_invalid_device_ids_propagate() {
    const size_t offsets[] = {8, 10, 12};
    const char* errors[] = {"invalid_network_id", "invalid_node_id", "invalid_gateway_id"};
    for (size_t i = 0; i < 3; ++i) {
        Fixture f; auto& plan = f.readback(); put16(plan.readBytes + offsets[i], 0); reseal(plan.readBytes, kConfigBlobSize);
        f.saveError(errors[i]);
    }
}
void test_save_readback_reserved_bytes_propagate() {
    for (size_t offset : {size_t(15), size_t(27)}) {
        Fixture f; auto& plan = f.readback(); plan.readBytes[offset] = 2; reseal(plan.readBytes, kConfigBlobSize);
        f.saveError("config_corrupt");
    }
}
void test_save_readback_invalid_interval_propagates() {
    Fixture f; auto& plan = f.readback(); put32(plan.readBytes + 16, 999); reseal(plan.readBytes, kConfigBlobSize);
    f.saveError("invalid_hello_interval");
}
void test_save_different_valid_readback_reports_verify_failed() {
    for (unsigned field = 0; field < 11; ++field) {
        Fixture f; auto different = client();
        if (field == 0) different.networkId = 91;
        if (field == 1) different.nodeId = 19;
        if (field == 2) different.gatewayId = 7;
        if (field == 3) different.helloIntervalMs = 1000;
        if (field == 4) different = gateway();
        if (field == 5) different.rf.frequencyKhz = 923200;
        if (field == 6) different.rf.txPowerDbm = 14;
        if (field == 7) different.payloadCeiling = 48;
        if (field == 8) different.workload = Workload::SYNTHETIC;
        if (field == 9) different.site.feederLossDdb = 299;
        if (field == 10) different.site.bandFilter = true;
        auto& plan = f.readback(); TEST_ASSERT_TRUE(encodeConfig(different, plan.readBytes, sizeof(plan.readBytes)));
        f.saveError("nvs_verify_failed"); TEST_ASSERT_EQUAL_UINT(2, f.b.ends);
    }
}
void test_save_does_not_modify_input_configuration() {
    Fixture f; const auto c = sentinel(); const auto before = c;
    TEST_ASSERT_NULL(f.store.save(c)); sameConfig(before, c); cleanup(f.b);
}
void test_failed_readback_reports_failure_even_if_new_bytes_are_present() {
    Fixture f; auto c = client(); c.nodeId = 19; f.b.sessions[1].beginOk = false;
    f.saveError("nvs_missing_or_unreadable", c);
    DeviceConfig out; TEST_ASSERT_NULL(f.store.load(out)); sameConfig(c, out); cleanup(f.b);
}
void test_save_client_then_load() {
    Fixture f; f.b.exists = false; TEST_ASSERT_NULL(f.store.save(client()));
    DeviceConfig out; TEST_ASSERT_NULL(f.store.load(out)); sameConfig(client(), out); cleanup(f.b);
}
void test_save_gateway_then_load() {
    Fixture f; TEST_ASSERT_NULL(f.store.save(gateway()));
    DeviceConfig out; TEST_ASSERT_NULL(f.store.load(out)); sameConfig(gateway(), out); cleanup(f.b);
}
void test_save_updated_ids_and_hello_interval() {
    Fixture f; auto c = client(); c.networkId = 65535; c.nodeId = 65534; c.gatewayId = 27; c.helloIntervalMs = 3600000;
    TEST_ASSERT_NULL(f.store.save(c)); DeviceConfig out; TEST_ASSERT_NULL(f.store.load(out)); sameConfig(c, out); cleanup(f.b);
}
void test_invalid_save_preserves_existing_blob_and_key() {
    Fixture f; const auto c = gateway(); TEST_ASSERT_NULL(f.store.save(c));
    uint8_t before[kConfigBlobSize]; std::memcpy(before, f.b.bytes, sizeof(before));
    const size_t callsBefore = f.b.traceLength; auto invalid = client(); invalid.nodeId = invalid.gatewayId;
    f.saveError("client_id_conflict", invalid);
    TEST_ASSERT_EQUAL_UINT(callsBefore, f.b.traceLength); TEST_ASSERT_EQUAL_UINT8_ARRAY(before, f.b.bytes, kConfigBlobSize);
    DeviceConfig out; TEST_ASSERT_NULL(f.store.load(out)); sameConfig(c, out); cleanup(f.b);
}
void test_failed_then_successful_sessions_do_not_leak_handles() {
    Fixture f; f.b.sessions[0].beginOk = false; f.loadError("nvs_missing_or_unreadable");
    TEST_ASSERT_NULL(f.store.save(gateway())); DeviceConfig out; TEST_ASSERT_NULL(f.store.load(out));
    sameConfig(gateway(), out); TEST_ASSERT_EQUAL_UINT(4, f.b.begins); TEST_ASSERT_EQUAL_UINT(3, f.b.ends); cleanup(f.b);
}
void test_repeated_role_updates_and_loads() {
    Fixture f;
    for (unsigned n = 0; n < 3; ++n) {
        auto c = n % 2 ? gateway() : client(); c.networkId = uint16_t(n + 1); c.helloIntervalMs = 1000 * (n + 1);
        TEST_ASSERT_NULL(f.store.save(c)); DeviceConfig out; TEST_ASSERT_NULL(f.store.load(out)); sameConfig(c, out); cleanup(f.b);
    }
    TEST_ASSERT_EQUAL_UINT(9, f.b.begins); TEST_ASSERT_EQUAL_UINT(9, f.b.ends);
}
}  // namespace
void setUp() {}
void tearDown() {}
int main() {
    UNITY_BEGIN();
    RUN_TEST(test_load_valid_client_and_preserved_fields);
    RUN_TEST(test_load_valid_gateway);
    RUN_TEST(test_load_begin_failure_has_no_end_or_reads);
    RUN_TEST(test_load_missing_key);
    RUN_TEST(test_load_empty_blob);
    RUN_TEST(test_load_all_undersized_blobs_close_without_read);
    RUN_TEST(test_load_oversized_lengths_never_read_buffer);
    RUN_TEST(test_load_all_short_read_counts_leave_output_unchanged);
    RUN_TEST(test_load_overreported_read_count_is_rejected);
    RUN_TEST(test_load_invalid_magic_with_valid_hash);
    RUN_TEST(test_load_invalid_checksum);
    RUN_TEST(test_load_valid_hash_unsupported_schema);
    RUN_TEST(test_load_valid_hash_invalid_role);
    RUN_TEST(test_load_valid_hash_invalid_network);
    RUN_TEST(test_load_valid_hash_invalid_node);
    RUN_TEST(test_load_valid_hash_invalid_gateway);
    RUN_TEST(test_load_gateway_id_mismatch);
    RUN_TEST(test_load_client_id_conflict);
    RUN_TEST(test_load_valid_hash_invalid_intervals);
    RUN_TEST(test_load_each_reserved_byte_with_valid_hash);
    RUN_TEST(test_load_corruption_at_every_blob_byte);
    RUN_TEST(test_load_begin_failure_precedes_length_and_decode_errors);
    RUN_TEST(test_load_length_failure_precedes_corruption);
    RUN_TEST(test_load_short_read_precedes_decode_failure);
    RUN_TEST(test_load_corruption_then_schema_then_role_error_priority);
    RUN_TEST(test_load_readonly_exact_namespace_key_and_order);
    RUN_TEST(test_load_reports_the_stored_schema);
    RUN_TEST(test_load_of_a_record_without_profile_keeps_the_radio_off);
    RUN_TEST(test_save_client_exact_golden_blob_and_verification_order);
    RUN_TEST(test_save_gateway_roundtrip_and_exact_size);
    RUN_TEST(test_save_all_invalid_configs_rejected_before_storage);
    RUN_TEST(test_save_validation_error_precedes_open_error);
    RUN_TEST(test_save_open_failure_has_no_end_or_readback);
    RUN_TEST(test_save_zero_write_result);
    RUN_TEST(test_save_all_short_write_counts_close_without_readback);
    RUN_TEST(test_save_overreported_write_count_is_rejected);
    RUN_TEST(test_save_write_failure_precedes_scripted_readback_failure);
    RUN_TEST(test_save_write_failure_can_follow_backing_mutation_without_success);
    RUN_TEST(test_save_readback_open_failure_no_extra_end);
    RUN_TEST(test_save_readback_all_wrong_lengths);
    RUN_TEST(test_save_readback_all_short_read_counts);
    RUN_TEST(test_save_readback_overreported_count);
    RUN_TEST(test_save_readback_invalid_magic_with_valid_hash);
    RUN_TEST(test_save_readback_checksum_corruption);
    RUN_TEST(test_save_readback_unsupported_schema_propagates);
    RUN_TEST(test_save_readback_of_an_older_schema_fails_verification);
    RUN_TEST(test_save_readback_invalid_role_propagates);
    RUN_TEST(test_save_readback_invalid_device_ids_propagate);
    RUN_TEST(test_save_readback_reserved_bytes_propagate);
    RUN_TEST(test_save_readback_invalid_interval_propagates);
    RUN_TEST(test_save_different_valid_readback_reports_verify_failed);
    RUN_TEST(test_save_does_not_modify_input_configuration);
    RUN_TEST(test_failed_readback_reports_failure_even_if_new_bytes_are_present);
    RUN_TEST(test_save_client_then_load);
    RUN_TEST(test_save_gateway_then_load);
    RUN_TEST(test_save_updated_ids_and_hello_interval);
    RUN_TEST(test_invalid_save_preserves_existing_blob_and_key);
    RUN_TEST(test_failed_then_successful_sessions_do_not_leak_handles);
    RUN_TEST(test_repeated_role_updates_and_loads);
    RUN_TEST(test_firmware_adapter_uses_only_the_dedicated_partition);
    return UNITY_END();
}
