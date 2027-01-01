// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
// The SSD1306 status display: power and bus sequence, bounded writes and
// the status pages.
#include <unity.h>
#include <Arduino.h>
#include <Wire.h>
#include "../support/panel_reader.h"
#include <driver/gpio.h>
#include <cstring>
#include "common/diagnostics/oled_status_display.h"
#include "common/protocol/multiclient_protocol.h"

using namespace adaptive_lora;

namespace {
DeviceConfig config(DeviceRole role) {
    DeviceConfig value;
    value.role = role;
    value.nodeId = role == DeviceRole::CLIENT ? 2 : 1;
    return value;
}

void provisioning_screen_and_maximum_counters() {
    DisplaySnapshot snapshot;
    snapshot.configError = "nvs_missing_or_unreadable";
    snapshot.radioState = "OFF";
    snapshot.logDropped = UINT32_MAX;
    auto screen = formatOledStatus(snapshot, 0);
    TEST_ASSERT_EQUAL_STRING("ADAPTIVE-LORA", screen.rows[0]);
    TEST_ASSERT_EQUAL_STRING("PROVISIONING", screen.rows[1]);
    TEST_ASSERT_EQUAL_STRING("CONFIG INVALID", screen.rows[2]);
    TEST_ASSERT_EQUAL_STRING("RADIO OFF", screen.rows[3]);
    TEST_ASSERT_EQUAL_STRING("LOG DROP 4294967295", screen.rows[5]);
}

void link_data_and_ack_pages() {
    DisplaySnapshot snapshot;
    snapshot.config = config(DeviceRole::CLIENT);
    snapshot.link.frame = 34;
    snapshot.link.periodUs = 7500000;
    auto screen = formatOledStatus(snapshot, 0);
    TEST_ASSERT_EQUAL_STRING("1/3 TX -- CR4/5", screen.rows[0]);
    TEST_ASSERT_EQUAL_STRING("CL 2 LINK", screen.rows[1]);
    TEST_ASSERT_EQUAL_STRING("BCN WAIT", screen.rows[2]);
    TEST_ASSERT_EQUAL_STRING("RSSI N/A", screen.rows[3]);
    TEST_ASSERT_EQUAL_STRING("AGE N/A", screen.rows[5]);
    TEST_ASSERT_EQUAL_STRING("FRAME 34", screen.rows[6]);
    TEST_ASSERT_EQUAL_STRING("FRAME MS 7500", screen.rows[7]);

    auto& link = snapshot.link;
    link.lastDataSf = 10;
    link.peer = {true, true, 1, 11000000, -81.5f, 5.0f};
    link.peerPeriodUs = multiclient::kAdaptivePeriodUs;
    screen = formatOledStatus(snapshot, 12000000);
    TEST_ASSERT_EQUAL_STRING("1/3 TX SF10 CR4/5", screen.rows[0]);
    TEST_ASSERT_EQUAL_STRING("BCN SYNC", screen.rows[2]);
    TEST_ASSERT_EQUAL_STRING("RSSI -81.5 DBM", screen.rows[3]);
    TEST_ASSERT_EQUAL_STRING("SNR 5.0 DB", screen.rows[4]);
    TEST_ASSERT_EQUAL_STRING("AGE 1 S", screen.rows[5]);

    link.data = 12; link.accepted = 9; link.authDrops = 3; link.radioErrors = 1;
    link.result = PayloadResult::MISSING;
    link.confirmedDataSf = 8;
    screen = formatOledStatus(snapshot, 0, 1);
    TEST_ASSERT_EQUAL_STRING("2/3 TX SF10 CR4/5", screen.rows[0]);
    TEST_ASSERT_EQUAL_STRING("CL 2 DATA", screen.rows[1]);
    TEST_ASSERT_EQUAL_STRING("DATA TX 12", screen.rows[2]);
    TEST_ASSERT_EQUAL_STRING("AUTH DROP 3", screen.rows[3]);
    TEST_ASSERT_EQUAL_STRING("DATA ACK 9", screen.rows[4]);
    TEST_ASSERT_EQUAL_STRING("ACK MISSING", screen.rows[5]);
    TEST_ASSERT_EQUAL_STRING("ACKED DATA SF8", screen.rows[6]);
    TEST_ASSERT_EQUAL_STRING("RADIO ERR 1", screen.rows[7]);

    snapshot.config = config(DeviceRole::GATEWAY);
    link.refused = 2; link.duplicates = 4;
    link.ack = {34, 3, 12, 2};
    snapshot.radioReady = true;
    snapshot.radioState = "RX";
    screen = formatOledStatus(snapshot, 0, 1);
    TEST_ASSERT_EQUAL_STRING("2/3 RX SF10 CR4/5", screen.rows[0]);
    TEST_ASSERT_EQUAL_STRING("DATA RX 12", screen.rows[2]);
    TEST_ASSERT_EQUAL_STRING("APP OK 9", screen.rows[4]);
    TEST_ASSERT_EQUAL_STRING("REFUSED 2", screen.rows[5]);
    TEST_ASSERT_EQUAL_STRING("EXTRA DATA 4", screen.rows[6]);
    screen = formatOledStatus(snapshot, 0, 2);
    TEST_ASSERT_EQUAL_STRING("GW 1 ACK", screen.rows[1]);
    TEST_ASSERT_EQUAL_STRING("ACK FRAME 34", screen.rows[2]);
    TEST_ASSERT_EQUAL_STRING("TABLE SLOTS 12", screen.rows[3]);
    TEST_ASSERT_EQUAL_STRING("TABLE ACKS 3", screen.rows[4]);
    TEST_ASSERT_EQUAL_STRING("ECHOES 2", screen.rows[5]);
    TEST_ASSERT_EQUAL_STRING("RADIO OK RX", screen.rows[6]);
    screen = formatOledStatus(snapshot, 12000000);
    TEST_ASSERT_EQUAL_STRING("LAST DATA P 1", screen.rows[2]);
}

void field_faults_have_distinct_labels() {
    DisplaySnapshot snapshot;
    const struct { const char* error; const char* label; } cases[] = {
        {"security_missing", "CREDENTIAL MISSING"},
        {"security_invalid_record", "CREDENTIAL INVALID"},
        {"security_profile_mismatch", "PROFILE MISMATCH"},
        {"rf_profile_not_verified", "RF PROFILE UNVERIFIED"},
    };
    for (const auto& item : cases) {
        snapshot.configError = item.error;
        TEST_ASSERT_EQUAL_STRING(item.label, formatOledStatus(snapshot, 0).rows[2]);
    }
}

void radio_fault_screen_is_explicit() {
    DisplaySnapshot snapshot;
    snapshot.config = config(DeviceRole::GATEWAY);
    snapshot.radioState = "FAULT";
    TEST_ASSERT_EQUAL_STRING("RADIO FAULT", formatOledStatus(snapshot, 0).rows[2]);
}

void airtime_wait_takes_priority_while_held() {
    DisplaySnapshot snapshot;
    snapshot.config = config(DeviceRole::GATEWAY);
    snapshot.link.airtimeWaiting = true;
    TEST_ASSERT_EQUAL_STRING("GW 1 AIR WAIT", formatOledStatus(snapshot, 0).rows[1]);
    snapshot.link.airtimeWaiting = false;
    TEST_ASSERT_EQUAL_STRING("GW 1 LINK", formatOledStatus(snapshot, 0).rows[1]);
    snapshot.config = config(DeviceRole::CLIENT);
    snapshot.searchingForBeacon = true;
    snapshot.link.airtimeWaiting = true;
    TEST_ASSERT_EQUAL_STRING("CL 2 AIR WAIT", formatOledStatus(snapshot, 0).rows[1]);
    TEST_ASSERT_EQUAL_STRING("BCN WAIT", formatOledStatus(snapshot, 0).rows[2]);
}

void client_issue_labels_and_search() {
    DisplaySnapshot snapshot;
    snapshot.config = config(DeviceRole::CLIENT);
    snapshot.link.frame = 3;
    const struct { ClientScheduleIssue issue; const char* row; } cases[] = {
        {ClientScheduleIssue::NO_DATA_TX, "CL 2 NO TX"},
        {ClientScheduleIssue::GROUP_WAIT, "CL 2 GROUP WAIT"},
        {ClientScheduleIssue::NONE, "CL 2 LINK"},
    };
    for (const auto& c : cases) {
        snapshot.link.clientIssue = c.issue;
        TEST_ASSERT_EQUAL_STRING(c.row, formatOledStatus(snapshot, 0).rows[1]);
    }
    snapshot.searchingForBeacon = true;
    const auto screen = formatOledStatus(snapshot, 0);
    TEST_ASSERT_EQUAL_STRING("CL 2 SEARCH", screen.rows[1]);
    TEST_ASSERT_EQUAL_STRING("BCN WAIT", screen.rows[2]);
}

void gateway_reports_data_age_across_a_quiet_client_interval() {
    DisplaySnapshot snapshot;
    snapshot.config = config(DeviceRole::GATEWAY);
    snapshot.link.peer = {true, true, 2, 1000000, -81.5f, 5.0f};
    snapshot.link.peerPeriodUs = 75000000;
    const auto screen = formatOledStatus(snapshot, 312000000);
    TEST_ASSERT_EQUAL_STRING("LAST DATA P 2", screen.rows[2]);
    TEST_ASSERT_EQUAL_STRING("AGE 311 S", screen.rows[5]);
    snapshot.link.peer = {};
    TEST_ASSERT_EQUAL_STRING("WAIT FOR DATA", formatOledStatus(snapshot, 0).rows[2]);
}

void client_beacon_state_is_independent_of_data_airtime() {
    DisplaySnapshot snapshot;
    snapshot.config = config(DeviceRole::CLIENT);
    snapshot.link.peer = {true, true, 1, 1000000, -81.5f, 5.0f};
    snapshot.link.frame = 3;
    snapshot.link.peerPeriodUs = 15000000;
    snapshot.link.airtimeWaiting = true;
    snapshot.searchingForBeacon = false;
    const auto beforeSearch = formatOledStatus(snapshot, 31000000);
    TEST_ASSERT_EQUAL_STRING("BCN SYNC", beforeSearch.rows[2]);
    TEST_ASSERT_EQUAL_STRING("CL 2 AIR WAIT", beforeSearch.rows[1]);
    snapshot.searchingForBeacon = true;
    const auto searching = formatOledStatus(snapshot, 33000000);
    TEST_ASSERT_EQUAL_STRING("CL 2 AIR WAIT", searching.rows[1]);
    TEST_ASSERT_EQUAL_STRING("BCN SEARCH", searching.rows[2]);
    snapshot.link.peer = {};
    TEST_ASSERT_EQUAL_STRING("BCN WAIT", formatOledStatus(snapshot, 0).rows[2]);
}

void latest_client_blocker_takes_priority_over_search_and_old_airtime() {
    DisplaySnapshot snapshot;
    snapshot.config = config(DeviceRole::CLIENT);
    snapshot.searchingForBeacon = true;
    snapshot.link.airtimeWaiting = true;
    snapshot.link.clientIssue = ClientScheduleIssue::SESSION_HOLD;
    TEST_ASSERT_EQUAL_STRING("CL 2 SESS HOLD", formatOledStatus(snapshot, 0).rows[1]);
    snapshot.link.clientIssue = ClientScheduleIssue::NO_DATA_TX;
    TEST_ASSERT_EQUAL_STRING("CL 2 NO TX", formatOledStatus(snapshot, 0).rows[1]);
    snapshot.link.clientIssue = ClientScheduleIssue::GROUP_WAIT;
    TEST_ASSERT_EQUAL_STRING("CL 2 GROUP WAIT", formatOledStatus(snapshot, 0).rows[1]);
}

void gateway_ignores_client_only_status() {
    DisplaySnapshot snapshot;
    snapshot.config = config(DeviceRole::GATEWAY);
    snapshot.searchingForBeacon = true;
    snapshot.link.clientIssue = ClientScheduleIssue::SESSION_HOLD;
    TEST_ASSERT_EQUAL_STRING("GW 1 LINK", formatOledStatus(snapshot, 0).rows[1]);
}

void role_id_and_longest_status_fit_on_one_row() {
    DisplaySnapshot snapshot;
    snapshot.config = config(DeviceRole::GATEWAY);
    snapshot.config.nodeId = 65534;
    snapshot.link.airtimeWaiting = true;
    TEST_ASSERT_TRUE_MESSAGE(std::strstr(formatOledStatus(snapshot, 0).rows[1], "AIR WAIT"),
                             "Full Gateway AIR WAIT label must fit");
    snapshot.config.role = DeviceRole::CLIENT;
    snapshot.link.airtimeWaiting = false;
    for (const auto issue : {ClientScheduleIssue::GROUP_WAIT, ClientScheduleIssue::SESSION_HOLD}) {
        snapshot.link.clientIssue = issue;
        const char* label = issue == ClientScheduleIssue::GROUP_WAIT ? "GROUP WAIT" : "SESS HOLD";
        TEST_ASSERT_TRUE_MESSAGE(std::strstr(formatOledStatus(snapshot, 0).rows[1], label),
                                 "Full Client blocker must fit");
    }
}

void data_page_reports_counted_events() {
    DisplaySnapshot snapshot;
    snapshot.config = config(DeviceRole::GATEWAY);
    snapshot.link.authDrops = UINT32_MAX;
    snapshot.link.duplicates = 17;
    const auto gateway = formatOledStatus(snapshot, 0, 1);
    TEST_ASSERT_EQUAL_STRING("AUTH DROP 4294967295", gateway.rows[3]);
    TEST_ASSERT_EQUAL_STRING("EXTRA DATA 17", gateway.rows[6]);
}

void client_ack_is_not_a_claim_of_sink_acceptance() {
    DisplaySnapshot snapshot;
    snapshot.config = config(DeviceRole::CLIENT);
    snapshot.link.accepted = 17;
    snapshot.link.result = PayloadResult::ACCEPTED;
    const auto screen = formatOledStatus(snapshot, 0, 1);
    TEST_ASSERT_EQUAL_STRING("DATA ACK 17", screen.rows[4]);
    TEST_ASSERT_EQUAL_STRING("ACK CONFIRMED", screen.rows[5]);
}

void frame_duration_and_table_ack_counts_are_explicit() {
    DisplaySnapshot snapshot;
    snapshot.config = config(DeviceRole::CLIENT);
    snapshot.link.periodUs = 7500000;
    TEST_ASSERT_EQUAL_STRING("FRAME MS 7500", formatOledStatus(snapshot, 0).rows[7]);
    snapshot.link.ack = {34, 3, 12, 2};
    const auto screen = formatOledStatus(snapshot, 0, 2);
    TEST_ASSERT_EQUAL_STRING("TABLE SLOTS 12", screen.rows[3]);
    TEST_ASSERT_EQUAL_STRING("TABLE ACKS 3", screen.rows[4]);
}

void age_handles_boot_and_the_32_bit_microsecond_boundary() {
    DisplaySnapshot snapshot;
    snapshot.config = config(DeviceRole::CLIENT);
    TEST_ASSERT_EQUAL_STRING("AGE N/A", formatOledStatus(snapshot, 0).rows[5]);
    snapshot.link.peer = {true, false, 1, UINT32_MAX - 1000000, 0, 0};
    const auto screen = formatOledStatus(snapshot, uint64_t(UINT32_MAX) + 1000001);
    TEST_ASSERT_EQUAL_STRING("RSSI N/A", screen.rows[3]);
    TEST_ASSERT_EQUAL_STRING("SNR N/A", screen.rows[4]);
    TEST_ASSERT_EQUAL_STRING("AGE 2 S", screen.rows[5]);
    TEST_ASSERT_EQUAL_STRING("AGE N/A", formatOledStatus(snapshot, 0).rows[5]);
}

void provisioning_has_one_screen() {
    DisplaySnapshot snapshot;
    snapshot.configError = "security_missing";
    TEST_ASSERT_EQUAL_STRING("ADAPTIVE-LORA", formatOledStatus(snapshot, 0).rows[0]);
    TEST_ASSERT_EQUAL_STRING("ADAPTIVE-LORA", formatOledStatus(snapshot, 5000000).rows[0]);
}

void service(OledStatusDisplay& display, uint64_t now) {
    host_clock::set(now);
    display.service(now);
}

void initialize(OledStatusDisplay& display) {
    display.start(0);
    service(display, 99999);
    TEST_ASSERT_EQUAL_INT(5, hostOledGpio().calls);
    service(display, 100000);
    service(display, 109999);
    TEST_ASSERT_EQUAL_INT(-1, Wire.sda);
    service(display, 110000);
    service(display, 110001);
    service(display, 110002);
}

void test_oled_power_reset_then_bus_and_bounded_changed_pages() {
    OledStatusDisplay display;
    Wire.elapsedUs = 120;
    initialize(display);
    TEST_ASSERT_EQUAL_INT(36, hostOledGpio().pins[0]);
    TEST_ASSERT_EQUAL_INT(1, hostOledGpio().values[0]);
    TEST_ASSERT_EQUAL_INT(21, hostOledGpio().pins[2]);
    TEST_ASSERT_EQUAL_INT(0, hostOledGpio().values[2]);
    TEST_ASSERT_EQUAL_INT(0, hostOledGpio().values[4]);
    TEST_ASSERT_EQUAL_INT(1, hostOledGpio().values[5]);
    TEST_ASSERT_EQUAL_INT(17, Wire.sda);
    TEST_ASSERT_EQUAL_INT(18, Wire.scl);
    TEST_ASSERT_EQUAL_UINT32(400000, Wire.frequency);
    TEST_ASSERT_EQUAL_UINT16(3, Wire.timeout);
    TEST_ASSERT_EQUAL_HEX8(0x3C, Wire.address);
    TEST_ASSERT_EQUAL_HEX8(0xAE, Wire.bytes[1]);
    DisplaySnapshot snapshot;
    snapshot.configError = "invalid";
    TEST_ASSERT_TRUE(display.needsSnapshot(110200));
    display.render(snapshot, 110200);
    TEST_ASSERT_FALSE(display.ready());
    for (unsigned i = 0; i < 49; ++i) {
        const auto before = Wire.writes;
        service(display, 111000 + i * 130);
        TEST_ASSERT_EQUAL_UINT(before + 1, Wire.writes);
        TEST_ASSERT_FALSE(display.needsSnapshot(200000));
    }
    TEST_ASSERT_TRUE(display.ready());
    TEST_ASSERT_EQUAL_UINT(31, Wire.largest);
    TEST_ASSERT_EQUAL_HEX8(0xAF, Wire.bytes[1]);
    TEST_ASSERT_EQUAL_UINT32(120, display.worstIoUs());
    TEST_ASSERT_EQUAL_UINT32(49 * 120, display.worstRefreshUs());
    TEST_ASSERT_TRUE(display.needsSnapshot(1110200));
    display.render(snapshot, 1110200);
    service(display, 1110200);
    TEST_ASSERT_EQUAL_UINT(50, Wire.writes);
}

// A window that is too short for a page must not skip that page or announce it early.
void pages_follow_in_order_after_skipped_refresh_windows() {
    for (const auto role : {DeviceRole::CLIENT, DeviceRole::GATEWAY}) {
        Wire = HostWire{};
        hostOledGpio() = HostOledGpio{};
        host_clock::set(0);
        OledStatusDisplay display;
        initialize(display);
        adaptive_lora::test::PanelReader screen;
        DisplaySnapshot snapshot;
        snapshot.config = config(role);
        snapshot.link.frame = 1;
        const auto paint = [&](uint64_t now, unsigned steps = 60) {
            if (display.needsSnapshot(now)) display.render(snapshot, now);
            for (unsigned step = 0; step < steps; ++step) { service(display, now + step * 1000); screen.read(); }
            return screen.page();
        };
        TEST_ASSERT_EQUAL_UINT(1, paint(120000));
        TEST_ASSERT_TRUE(display.ready());
        TEST_ASSERT_EQUAL_UINT(1, paint(11000000, 2));  // Time for two pages has passed, but only two steps fit.
        TEST_ASSERT_EQUAL_UINT(2, paint(12000000));
        TEST_ASSERT_EQUAL_UINT(2, paint(17000000));     // Less than 5 s after the last page was complete.
        TEST_ASSERT_EQUAL_UINT(3, paint(18000000));
        TEST_ASSERT_EQUAL_UINT(1, paint(29000000));
    }
}

void exceptional_screens_restart_the_page_cycle_at_link() {
    for (const bool holding : {false, true}) {
        Wire = HostWire{};
        hostOledGpio() = HostOledGpio{};
        OledStatusDisplay display;
        initialize(display);
        adaptive_lora::test::PanelReader screen;
        DisplaySnapshot snapshot;
        snapshot.config = config(DeviceRole::GATEWAY);
        const auto paint = [&](uint64_t now) {
            if (display.needsSnapshot(now)) display.render(snapshot, now);
            for (unsigned step = 0; step < 60; ++step) {
                service(display, now + step * 1000);
                screen.read();
            }
            return screen.page();
        };
        TEST_ASSERT_EQUAL_UINT(1, paint(120000));
        TEST_ASSERT_EQUAL_UINT(2, paint(6000000));
        snapshot.restartHold = holding;
        snapshot.radioState = holding ? "OFF" : "FAULT";
        TEST_ASSERT_EQUAL_UINT(0, paint(12000000));
        snapshot.restartHold = false;
        snapshot.radioState = "RX";
        TEST_ASSERT_EQUAL_UINT(1, paint(14000000));
        TEST_ASSERT_EQUAL_UINT(2, paint(20000000));
    }
}

void test_display_mid_frame_error_stops_future_bus_work() {
    OledStatusDisplay display;
    initialize(display);
    display.render({}, 110200);
    Wire.failure = 5;
    service(display, 111000);
    TEST_ASSERT_EQUAL_STRING("i2c_transfer", display.error());
    Wire.failure = 0;
    service(display, 2000000);
    TEST_ASSERT_EQUAL_UINT(2, Wire.writes);
}
}  // namespace

void setUp() {
    Wire = HostWire{};
    hostOledGpio() = HostOledGpio{};
    host_clock::set(0);
}
void tearDown() {}
int main() {
    UNITY_BEGIN();
    RUN_TEST(provisioning_screen_and_maximum_counters);
    RUN_TEST(link_data_and_ack_pages);
    RUN_TEST(field_faults_have_distinct_labels);
    RUN_TEST(radio_fault_screen_is_explicit);
    RUN_TEST(airtime_wait_takes_priority_while_held);
    RUN_TEST(client_issue_labels_and_search);
    RUN_TEST(gateway_reports_data_age_across_a_quiet_client_interval);
    RUN_TEST(client_beacon_state_is_independent_of_data_airtime);
    RUN_TEST(latest_client_blocker_takes_priority_over_search_and_old_airtime);
    RUN_TEST(gateway_ignores_client_only_status);
    RUN_TEST(role_id_and_longest_status_fit_on_one_row);
    RUN_TEST(data_page_reports_counted_events);
    RUN_TEST(client_ack_is_not_a_claim_of_sink_acceptance);
    RUN_TEST(frame_duration_and_table_ack_counts_are_explicit);
    RUN_TEST(age_handles_boot_and_the_32_bit_microsecond_boundary);
    RUN_TEST(provisioning_has_one_screen);
    RUN_TEST(test_oled_power_reset_then_bus_and_bounded_changed_pages);
    RUN_TEST(pages_follow_in_order_after_skipped_refresh_windows);
    RUN_TEST(exceptional_screens_restart_the_page_cycle_at_link);
    RUN_TEST(test_display_mid_frame_error_stops_future_bus_work);
    return UNITY_END();
}
