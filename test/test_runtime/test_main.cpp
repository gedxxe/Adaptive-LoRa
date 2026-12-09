// SPDX-License-Identifier: GPL-3.0-only
// FirmwareRuntime for the wire-v7 image: provisioning, status, the serial
// console, reboot, the loop watchdog and display gating. Production classes
// run over fake NVS and a fake SX1262 seam.
#include <unity.h>
#include <Arduino.h>
#include <Wire.h>
#include <driver/gpio.h>
#include <esp_system.h>
#include <cstring>
#include <string>
#include "app/firmware_runtime.h"
#include "payload_config.h"
#include "../support/fake_radio_hardware.h"
#include "../support/soak_network.h"

using namespace adaptive_lora;
using namespace adaptive_lora::multiclient;
using namespace adaptive_lora::test;

namespace {
DeviceConfig role(DeviceRole value, uint16_t node) {
    DeviceConfig c;
    c.role = value;
    c.nodeId = node;
    return c;
}

// Role record in alora_v7cfg and credentials in alora_sec, as the
// provisioning tool writes them. Only the role record may be written.
struct Nvs final : ConfigStorage {
    bool hasRole = false;
    uint8_t roleBlob[kConfigBlobSize]{};
    std::unique_ptr<soak::Credentials> credentials;
    bool session = false, credentialSession = false;
    unsigned roleWrites = 0;
    void provision(const DeviceConfig& c, uint16_t registered = 8) {
        TEST_ASSERT_TRUE(encodeConfig(c, roleBlob, sizeof(roleBlob)));
        hasRole = true;
        credentials.reset(new soak::Credentials(c, registered));
    }
    bool begin(const char* name, bool) override {
        TEST_ASSERT_FALSE_MESSAGE(session, "nested NVS session");
        credentialSession = !std::strcmp(name, "alora_sec");
        if (credentialSession) {
            if (!credentials) return false;
            session = true;
            return credentials->begin(name, true);
        }
        if (std::strcmp(name, "alora_v7cfg")) return false;
        session = true;
        return true;
    }
    size_t getBytesLength(const char* key) override {
        if (credentialSession) return credentials->getBytesLength(key);
        return hasRole ? sizeof(roleBlob) : 0;
    }
    size_t getBytes(const char* key, void* output, size_t capacity) override {
        if (credentialSession) return credentials->getBytes(key, output, capacity);
        if (!hasRole || capacity < sizeof(roleBlob)) return 0;
        std::memcpy(output, roleBlob, sizeof(roleBlob));
        return sizeof(roleBlob);
    }
    size_t putBytes(const char*, const void* bytes, size_t length) override {
        TEST_ASSERT_FALSE_MESSAGE(credentialSession, "runtime must never write credentials");
        if (length != sizeof(roleBlob)) return 0;
        std::memcpy(roleBlob, bytes, length);
        hasRole = true;
        ++roleWrites;
        return length;
    }
    void end() override { session = credentialSession = false; }
};

struct Device {
    Nvs nvs;
    FakeRadioHardware radio;
    OledStatusDisplay panel;
    FirmwareRuntime runtime;
    explicit Device(bool display = false)
        : runtime(nvs, radio, false, nullptr, nullptr, display ? &panel : nullptr, soak::soakEntropy) {}
    void loops(unsigned count) { for (unsigned i = 0; i < count; ++i) runtime.loop(); }
    void type(const char* text) { TEST_ASSERT_TRUE(Serial.inject(text, std::strlen(text))); }
    bool logged(const char* token) const { return Serial.output.find(token) != std::string::npos; }
};

void provisioning_without_a_role_keeps_the_radio_off_and_starts_the_display() {
    Device device(true);
    device.runtime.setup();
    for (uint64_t ms = 1; ms < 200; ++ms) {
        host_clock::set(ms * 1000);
        device.runtime.loop();
    }
    TEST_ASSERT_TRUE(device.panel.ready());
    TEST_ASSERT_EQUAL_UINT(0, device.radio.traceLength);
    TEST_ASSERT_TRUE(device.logged("mode=PROVISIONING"));
    TEST_ASSERT_TRUE(device.logged("event=PROVISIONING"));
    const uint8_t sample = 1;
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::INACTIVE), int(device.runtime.submitPayload(&sample, 1)));
}

void status_reports_release_wire_profile_watchdog_and_policy() {
    Device device;
    device.nvs.provision(role(DeviceRole::GATEWAY, 1), 16);
    device.runtime.setup();
    device.loops(200);
    TEST_ASSERT_EQUAL_UINT(1, loopWatchdogEnables());
    const std::string status = std::string("fw=") + kFirmwareVersion + ",protocol=7,";
    TEST_ASSERT_TRUE(device.logged(status.c_str()));
    TEST_ASSERT_TRUE(device.logged("profile=secure,loop_watchdog=1"));
    TEST_ASSERT_TRUE(device.logged("event=SCHEDULE_CONFIG,period_us=15000000,registered_count=16,max_group=8,"
                                   "payload_ceiling_bytes=32,adr_rule="));
    TEST_ASSERT_TRUE(device.logged("adr_options="));
    TEST_ASSERT_EQUAL_UINT(1, device.radio.count(HardwareCall::BEGIN));
}

// ERR-098. A radio that does not answer keeps RadioLib in its detection
// retries for longer than the 5 s task watchdog. The watchdog must start
// after setup, so the board reports the failed start and keeps its console
// instead of resetting in a loop. The provisioning path starts it as well.
void loop_watchdog_starts_after_setup_even_when_the_radio_fails() {
    Device device;
    device.nvs.provision(role(DeviceRole::CLIENT, 2));
    device.radio.beginCode = -2;  // RADIOLIB_ERR_CHIP_NOT_FOUND
    device.radio.onBegin = [](void*) {
        TEST_ASSERT_EQUAL_UINT_MESSAGE(0, loopWatchdogEnables(), "The loop watchdog runs during the radio start");
    };
    device.runtime.setup();
    TEST_ASSERT_EQUAL_UINT(1, device.radio.count(HardwareCall::BEGIN));
    TEST_ASSERT_EQUAL_UINT(kLoopWatchdog ? 1 : 0, loopWatchdogEnables());
    device.loops(20);  // The loop drains the queued setup lines.
    TEST_ASSERT_TRUE(device.logged("event=RADIO_INIT"));
    TEST_ASSERT_TRUE(device.logged("result=failed"));
    Serial.output.clear();
    device.type("status\n");
    device.loops(20);
    TEST_ASSERT_TRUE(device.logged("event=STATUS"));

    Device provisioning;
    loopWatchdogEnables() = 0;
    provisioning.runtime.setup();
    TEST_ASSERT_EQUAL_UINT(0, provisioning.radio.count(HardwareCall::BEGIN));
    TEST_ASSERT_EQUAL_UINT(kLoopWatchdog ? 1 : 0, loopWatchdogEnables());
}

void config_save_in_provisioning_verifies_and_waits_for_reboot() {
    Device device;
    device.runtime.setup();
    device.type("config set role client\nconfig set node-id 5\nconfig save\n");
    device.loops(400);
    TEST_ASSERT_TRUE(device.logged("result=verified_reboot_required"));
    TEST_ASSERT_EQUAL_UINT(1, device.nvs.roleWrites);
    DeviceConfig saved;
    TEST_ASSERT_NULL(decodeConfig(device.nvs.roleBlob, sizeof(device.nvs.roleBlob), saved));
    TEST_ASSERT_EQUAL_UINT16(5, saved.nodeId);
    TEST_ASSERT_EQUAL_INT(int(DeviceRole::CLIENT), int(saved.role));
    TEST_ASSERT_EQUAL_UINT(0, device.radio.count(HardwareCall::BEGIN));
}

void running_node_refuses_config_save_and_registry_overflow() {
    Device running;
    running.nvs.provision(role(DeviceRole::CLIENT, 2));
    running.runtime.setup();
    running.type("config set node-id 3\nconfig save\n");
    running.loops(400);
    TEST_ASSERT_TRUE(running.logged("result=secure_config_install_offline"));
    TEST_ASSERT_EQUAL_UINT(0, running.nvs.roleWrites);

    Serial.reset();
    Device provisioning;
    provisioning.runtime.setup();
    // Gateway 1 leaves Client IDs 2-129 in the 128-position registry.
    provisioning.type("config set role client\nconfig set node-id 130\nconfig save\n");
    provisioning.loops(400);
    TEST_ASSERT_TRUE(provisioning.logged("result=client_outside_registry"));
    TEST_ASSERT_EQUAL_UINT(0, provisioning.nvs.roleWrites);
}

void serial_input_is_bounded_per_loop_and_spans_loops() {
    Device device;
    device.runtime.setup();
    Serial.output.clear();
    std::string line(kConsoleBytesPerLoop + 6, ' ');
    line += "status\n";
    device.type(line.c_str());
    const auto before = Serial.readCalls;
    device.runtime.loop();
    TEST_ASSERT_EQUAL_UINT(before + kConsoleBytesPerLoop, Serial.readCalls);
    TEST_ASSERT_FALSE(device.logged("event=STATUS"));
    device.loops(400);
    TEST_ASSERT_TRUE(device.logged("event=STATUS"));
}

void reboot_stops_the_radio_then_restarts_after_the_settle_time() {
    Device device;
    device.nvs.provision(role(DeviceRole::CLIENT, 2));
    device.runtime.setup();
    device.runtime.loop();
    TEST_ASSERT_GREATER_THAN_UINT(0, device.radio.count(HardwareCall::START_RX));
    host_clock::set(1000);
    device.type("reboot\n");
    device.runtime.loop();
    const unsigned standby = device.radio.count(HardwareCall::STANDBY);
    TEST_ASSERT_GREATER_THAN_UINT(0, standby);
    TEST_ASSERT_EQUAL_UINT(0, hostReset().calls);
    host_clock::set(1000 + kRebootSettleUs - 1);
    device.runtime.loop();
    TEST_ASSERT_EQUAL_UINT(0, hostReset().calls);
    host_clock::set(1000 + kRebootSettleUs);
    device.runtime.loop();
    TEST_ASSERT_EQUAL_UINT(1, hostReset().calls);
    const uint8_t sample = 1;
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::INACTIVE), int(device.runtime.submitPayload(&sample, 1)));
}

// The display may draw only in windows that no slot of the calendar uses.
// Follow a Gateway from boot through its first Beacon and the empty Request
// windows that follow, and check that no I2C write overlaps them.
void gateway_display_stays_off_the_bus_during_beacon_and_requests() {
    Device device(true);
    device.nvs.provision(role(DeviceRole::GATEWAY, 1), 3);
    device.runtime.setup();
    uint64_t now = 0;
    uint64_t beaconAt = 0;
    for (; now < kAdaptivePeriodUs + 2 * kSlotGuardUs && !beaconAt; now += 1000) {
        host_clock::set(now);
        device.radio.resetTrace();
        device.runtime.loop();
        if (device.radio.count(HardwareCall::START_TX)) beaconAt = now;
    }
    TEST_ASSERT_NOT_EQUAL(0, beaconAt);
    TEST_ASSERT_TRUE(device.panel.ready());
    TEST_ASSERT_EQUAL_UINT8(uint8_t(MessageType::BEACON), device.radio.txBytes[3]);
    const auto writes = Wire.writes;
    const uint64_t beaconEnd = beaconAt + beaconAir(3);
    for (; now < beaconEnd; now += 1000) {
        host_clock::set(now);
        device.runtime.loop();
        TEST_ASSERT_FALSE(device.runtime.safeToRefreshDisplay(now));
    }
    device.radio.signal(radio_irq::txDone);
    device.radio.irqTimeValid = true;
    device.radio.irqTimeUs = beaconEnd;
    host_clock::set(now);
    device.runtime.loop();
    device.radio.signal(0, false);
    const uint64_t grantSlot = beaconEnd + grantStart(3);
    for (; now < grantSlot; now += 1000) {
        host_clock::set(now);
        device.runtime.loop();
        TEST_ASSERT_FALSE_MESSAGE(device.runtime.safeToRefreshDisplay(now), "display allowed in a Request window");
    }
    TEST_ASSERT_EQUAL_UINT(writes, Wire.writes);
    // No Request arrived, so the rest of the frame is free for the display.
    for (const uint64_t end = now + 2500000; now < end; now += 1000) {
        host_clock::set(now);
        device.runtime.loop();
    }
    TEST_ASSERT_GREATER_THAN_UINT(writes, Wire.writes);
}
}  // namespace

void setUp() {
    Serial.reset();
    Wire = HostWire{};
    hostOledGpio() = HostOledGpio{};
    hostReset() = HostReset{};
    loopWatchdogEnables() = 0;
    host_clock::set(0);
}
void tearDown() {}

int main() {
    UNITY_BEGIN();
    RUN_TEST(provisioning_without_a_role_keeps_the_radio_off_and_starts_the_display);
    RUN_TEST(status_reports_release_wire_profile_watchdog_and_policy);
    RUN_TEST(loop_watchdog_starts_after_setup_even_when_the_radio_fails);
    RUN_TEST(config_save_in_provisioning_verifies_and_waits_for_reboot);
    RUN_TEST(running_node_refuses_config_save_and_registry_overflow);
    RUN_TEST(serial_input_is_bounded_per_loop_and_spans_loops);
    RUN_TEST(reboot_stops_the_radio_then_restarts_after_the_settle_time);
    RUN_TEST(gateway_display_stays_off_the_bus_during_beacon_and_requests);
    return UNITY_END();
}
