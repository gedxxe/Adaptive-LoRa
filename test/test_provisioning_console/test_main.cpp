// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#include <unity.h>
#include <initializer_list>
#include <cstdio>
#include "app/provisioning_console.h"
#include "board_profile.h"
using namespace adaptive_lora;
namespace {
ConsoleAction send(ProvisioningConsole& console, const char* command) {
    for (const char* p = command; *p; ++p) TEST_ASSERT_EQUAL(int(ConsoleAction::NONE), int(console.feed(*p)));
    return console.feed('\n');
}
void test_command_contract() {
    ProvisioningConsole c;
    TEST_ASSERT_EQUAL(int(ConsoleAction::HELP), int(send(c, "help")));
    TEST_ASSERT_EQUAL(int(ConsoleAction::STATUS), int(send(c, "status")));
    TEST_ASSERT_EQUAL(int(ConsoleAction::SHOW), int(send(c, "config show")));
    TEST_ASSERT_EQUAL(int(ConsoleAction::SAVE), int(send(c, "config save")));
    TEST_ASSERT_EQUAL(int(ConsoleAction::REBOOT), int(send(c, "reboot")));
}
void test_gateway_and_client_workflow() {
    ProvisioningConsole c;
    TEST_ASSERT_EQUAL(int(ConsoleAction::UPDATED), int(send(c, "config set role gateway")));
    TEST_ASSERT_EQUAL(int(ConsoleAction::UPDATED), int(send(c, "config set network-id 1")));
    TEST_ASSERT_EQUAL(int(ConsoleAction::UPDATED), int(send(c, "config set node-id 1")));
    TEST_ASSERT_EQUAL(int(ConsoleAction::UPDATED), int(send(c, "config set gateway-id 1")));
    // Without a regional profile the record cannot be saved.
    TEST_ASSERT_EQUAL_STRING(kRfProfileMissing, validateConfig(c.staging()));
    TEST_ASSERT_EQUAL(int(ConsoleAction::UPDATED), int(send(c, "config set rf-profile US_FCC_15_249")));
    TEST_ASSERT_EQUAL_STRING("rf_eirp_exceeds_limit", validateConfig(c.staging()));
    TEST_ASSERT_EQUAL(int(ConsoleAction::UPDATED), int(send(c, "config set tx-power-dbm -3")));
    TEST_ASSERT_NULL(validateConfig(c.staging()));
    TEST_ASSERT_EQUAL(int(ConsoleAction::UPDATED), int(send(c, "config set role client")));
    TEST_ASSERT_NOT_NULL(validateConfig(c.staging()));
    TEST_ASSERT_EQUAL(int(ConsoleAction::UPDATED), int(send(c, "config set node-id 2")));
    TEST_ASSERT_NULL(validateConfig(c.staging()));
}
// The provisioned RF, payload and workload fields accept their documented
// ranges and leave staging unchanged on any rejected value.
void test_rf_payload_and_workload_fields() {
    ProvisioningConsole c;
    const auto set = [&c](const char* key, const char* value) {
        char command[96]; std::snprintf(command, sizeof(command), "config set %s %s", key, value);
        return int(send(c, command));
    };
    const int updated = int(ConsoleAction::UPDATED), error = int(ConsoleAction::ERROR);
    TEST_ASSERT_EQUAL(updated, set("frequency-khz", "923200")); TEST_ASSERT_EQUAL_UINT32(923200, c.staging().rf.frequencyKhz);
    TEST_ASSERT_EQUAL(updated, set("frequency-khz", "902063")); TEST_ASSERT_EQUAL(updated, set("frequency-khz", "927937"));
    for (const char* v : {"902062", "927938", "868100", "0", "-915000", "9150001"}) {
        TEST_ASSERT_EQUAL(error, set("frequency-khz", v)); TEST_ASSERT_EQUAL_UINT32(927937, c.staging().rf.frequencyKhz);
    }
    TEST_ASSERT_EQUAL(updated, set("tx-power-dbm", "-9")); TEST_ASSERT_EQUAL_INT8(-9, c.staging().rf.txPowerDbm);
    TEST_ASSERT_EQUAL(updated, set("tx-power-dbm", "0")); TEST_ASSERT_EQUAL_INT8(0, c.staging().rf.txPowerDbm);
    TEST_ASSERT_EQUAL(updated, set("tx-power-dbm", "22")); TEST_ASSERT_EQUAL_INT8(22, c.staging().rf.txPowerDbm);
    for (const char* v : {"-10", "23", "-", "1x", "--1", "99999"}) {
        TEST_ASSERT_EQUAL(error, set("tx-power-dbm", v)); TEST_ASSERT_EQUAL_INT8(22, c.staging().rf.txPowerDbm);
    }
    TEST_ASSERT_EQUAL(updated, set("payload-bytes", "1")); TEST_ASSERT_EQUAL(updated, set("payload-bytes", "64"));
    for (const char* v : {"0", "65", "255"}) {
        TEST_ASSERT_EQUAL(error, set("payload-bytes", v)); TEST_ASSERT_EQUAL_UINT8(64, c.staging().payloadCeiling);
    }
    TEST_ASSERT_EQUAL(updated, set("workload", "application"));
    TEST_ASSERT_EQUAL_UINT8(uint8_t(Workload::APPLICATION), uint8_t(c.staging().workload));
    TEST_ASSERT_EQUAL(updated, set("workload", "synthetic"));
    TEST_ASSERT_EQUAL(error, set("workload", "bench")); TEST_ASSERT_EQUAL_STRING("invalid_workload", c.error());
    TEST_ASSERT_EQUAL_UINT8(uint8_t(Workload::SYNTHETIC), uint8_t(c.staging().workload));
    // Cross-field rule: a synthetic Client needs room for its sample.
    TEST_ASSERT_EQUAL(updated, set("role", "client"));
    TEST_ASSERT_EQUAL(updated, set("payload-bytes", "16"));
    TEST_ASSERT_EQUAL_STRING("synthetic_sample_exceeds_ceiling", validateConfig(c.staging()));
}
void test_invalid_numeric_input_preserves_staging() {
    for (const char* value : {"0", "65535", "65536", "-1", "+1", "1x", "1.0", "42949672960", "999999999999999999"}) {
        ProvisioningConsole c; char command[96];
        std::snprintf(command, sizeof(command), "config set node-id %s", value);
        TEST_ASSERT_EQUAL(int(ConsoleAction::ERROR), int(send(c, command)));
        TEST_ASSERT_EQUAL_UINT16(2, c.staging().nodeId);
    }
}
void test_full_network_range_and_interval() {
    ProvisioningConsole c;
    TEST_ASSERT_EQUAL(int(ConsoleAction::UPDATED), int(send(c, "config set network-id 65535")));
    TEST_ASSERT_EQUAL_UINT16(65535, c.staging().networkId);
    TEST_ASSERT_EQUAL(int(ConsoleAction::UPDATED), int(send(c, "config set hello-interval-ms 3600000")));
    TEST_ASSERT_EQUAL(int(ConsoleAction::ERROR), int(send(c, "config set hello-interval-ms 999")));
    TEST_ASSERT_EQUAL_UINT32(3600000, c.staging().helloIntervalMs);
}
void test_unknown_extra_and_partial_commands() {
    ProvisioningConsole c;
    for (const char* command : {"status extra", "config set role", "config set role other", "config set foo 1",
                               "config set role gateway extra", "a b c d e f g", "config save now"})
        TEST_ASSERT_EQUAL(int(ConsoleAction::ERROR), int(send(c, command)));
}
void test_overflow_discards_entire_line_then_recovers() {
    ProvisioningConsole c;
    for (unsigned i = 0; i < 200; ++i) TEST_ASSERT_EQUAL(int(ConsoleAction::NONE), int(c.feed('x')));
    TEST_ASSERT_EQUAL(int(ConsoleAction::ERROR), int(c.feed('\n')));
    TEST_ASSERT_EQUAL_STRING("line_too_long", c.error());
    TEST_ASSERT_EQUAL(int(ConsoleAction::STATUS), int(send(c, "status")));
}
void test_crlf_empty_and_spacing() {
    ProvisioningConsole c;
    TEST_ASSERT_EQUAL(int(ConsoleAction::NONE), int(c.feed('\n')));
    for (const char* p = "status"; *p; ++p) c.feed(*p);
    TEST_ASSERT_EQUAL(int(ConsoleAction::STATUS), int(c.feed('\r')));
    TEST_ASSERT_EQUAL(int(ConsoleAction::NONE), int(c.feed('\n')));
    TEST_ASSERT_EQUAL(int(ConsoleAction::SHOW), int(send(c, "  config   show  ")));
}
void test_staging_does_not_change_loaded_config() {
    DeviceConfig loaded; loaded.role = DeviceRole::CLIENT;
    ProvisioningConsole c; c.begin(loaded);
    send(c, "config set node-id 3"); send(c, "config set role gateway");
    TEST_ASSERT_EQUAL_UINT16(2, loaded.nodeId);
    TEST_ASSERT_EQUAL_UINT8(uint8_t(DeviceRole::CLIENT), uint8_t(loaded.role));
    TEST_ASSERT_EQUAL_UINT16(3, c.staging().nodeId);
}
void test_invalid_config_cannot_encode_for_save() {
    ProvisioningConsole c; send(c, "config set role gateway");
    send(c, "config set rf-profile US_FCC_15_249"); send(c, "config set tx-power-dbm -3");
    uint8_t blob[kConfigBlobSize];
    TEST_ASSERT_FALSE(encodeConfig(c.staging(), blob, sizeof(blob)));
    send(c, "config set node-id 1");
    TEST_ASSERT_TRUE(encodeConfig(c.staging(), blob, sizeof(blob)));
}
// The regional profile, antenna gain, feeder loss and band filter keys.
void test_regional_profile_fields() {
    ProvisioningConsole c;
    const auto set = [&c](const char* key, const char* value) {
        char command[96]; std::snprintf(command, sizeof(command), "config set %s %s", key, value);
        return int(send(c, command));
    };
    const int updated = int(ConsoleAction::UPDATED), error = int(ConsoleAction::ERROR);
    for (const auto& profile : regulatory::kProfiles) {
        TEST_ASSERT_EQUAL(updated, set("rf-profile", profile.name));
        TEST_ASSERT_EQUAL_UINT8(uint8_t(profile.id), uint8_t(c.staging().site.profile));
        TEST_ASSERT_EQUAL_UINT8(profile.revision, c.staging().site.revision);
    }
    TEST_ASSERT_EQUAL(updated, set("rf-profile", "ID_920_923"));
    for (const char* v : {"id_920_923", "none", "EU868", "ID_920_923x"}) {
        TEST_ASSERT_EQUAL(error, set("rf-profile", v)); TEST_ASSERT_EQUAL_STRING("invalid_rf_profile", c.error());
        TEST_ASSERT_EQUAL_UINT8(uint8_t(regulatory::ProfileId::ID_920_923), uint8_t(c.staging().site.profile));
    }
    TEST_ASSERT_EQUAL(updated, set("antenna-gain-dbi", "2.5")); TEST_ASSERT_EQUAL_INT16(25, c.staging().site.antennaGainDdbi);
    TEST_ASSERT_EQUAL(updated, set("antenna-gain-dbi", "-10.0")); TEST_ASSERT_EQUAL_INT16(-100, c.staging().site.antennaGainDdbi);
    TEST_ASSERT_EQUAL(updated, set("antenna-gain-dbi", "30")); TEST_ASSERT_EQUAL_INT16(300, c.staging().site.antennaGainDdbi);
    TEST_ASSERT_EQUAL(updated, set("antenna-gain-dbi", "-0.5")); TEST_ASSERT_EQUAL_INT16(-5, c.staging().site.antennaGainDdbi);
    for (const char* v : {"30.1", "-10.1", "2.55", "2.", ".5", "x", "1e1", "--1"}) {
        TEST_ASSERT_EQUAL(error, set("antenna-gain-dbi", v)); TEST_ASSERT_EQUAL_INT16(-5, c.staging().site.antennaGainDdbi);
    }
    TEST_ASSERT_EQUAL(updated, set("feeder-loss-db", "0.5")); TEST_ASSERT_EQUAL_UINT16(5, c.staging().site.feederLossDdb);
    TEST_ASSERT_EQUAL(updated, set("feeder-loss-db", "30.0")); TEST_ASSERT_EQUAL_UINT16(300, c.staging().site.feederLossDdb);
    for (const char* v : {"-0.1", "30.1", "abc"}) {
        TEST_ASSERT_EQUAL(error, set("feeder-loss-db", v)); TEST_ASSERT_EQUAL_UINT16(300, c.staging().site.feederLossDdb);
    }
    TEST_ASSERT_EQUAL(updated, set("band-filter", "fitted")); TEST_ASSERT_TRUE(c.staging().site.bandFilter);
    TEST_ASSERT_EQUAL(updated, set("band-filter", "none")); TEST_ASSERT_FALSE(c.staging().site.bandFilter);
    TEST_ASSERT_EQUAL(error, set("band-filter", "yes")); TEST_ASSERT_EQUAL_STRING("invalid_band_filter", c.error());
}
void test_binary_input_rejected() {
    ProvisioningConsole c;
    c.feed('s'); c.feed('\0');
    TEST_ASSERT_EQUAL(int(ConsoleAction::ERROR), int(c.feed('\n')));
}
}
void setUp() {}
void tearDown() {}
int main() {
    UNITY_BEGIN();
    RUN_TEST(test_command_contract); RUN_TEST(test_gateway_and_client_workflow);
    RUN_TEST(test_invalid_numeric_input_preserves_staging); RUN_TEST(test_full_network_range_and_interval);
    RUN_TEST(test_unknown_extra_and_partial_commands); RUN_TEST(test_overflow_discards_entire_line_then_recovers);
    RUN_TEST(test_crlf_empty_and_spacing); RUN_TEST(test_staging_does_not_change_loaded_config);
    RUN_TEST(test_invalid_config_cannot_encode_for_save); RUN_TEST(test_binary_input_rejected);
    RUN_TEST(test_rf_payload_and_workload_fields);
    RUN_TEST(test_regional_profile_fields);
    return UNITY_END();
}
