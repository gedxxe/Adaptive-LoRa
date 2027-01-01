// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
// FirmwareRuntime for the wire-v8 image: provisioning, status, the serial
// console, reboot, the loop watchdog and display gating. Production classes
// run over fake NVS and a fake SX1262 seam.
#include <unity.h>
#include <Arduino.h>
#include <Wire.h>
#include <driver/gpio.h>
#include <esp_system.h>
#include <algorithm>
#include <cstring>
#include <string>
#include "app/firmware_runtime.h"
#include "../support/fake_radio_hardware.h"
#include "../support/fault_storage.h"
#include "../support/link_pair.h"
#include "../support/panel_reader.h"
#include "../support/soak_network.h"

using namespace adaptive_lora;
using namespace adaptive_lora::multiclient;
using namespace adaptive_lora::test;

namespace adaptive_lora {
struct FirmwareRuntimeTestAccess {
    static SinkResult deliver(FirmwareRuntime& runtime, const PayloadDelivery& delivery) {
        return PayloadPortTestAccess::deliver(runtime.payload_, delivery);
    }
    static PayloadPort& port(FirmwareRuntime& runtime) { return runtime.payload_; }
    static uint32_t logDrops(const FirmwareRuntime& runtime) { return runtime.log_.dropped(); }
    static MulticlientTelemetry telemetry(const FirmwareRuntime& runtime) { return runtime.link_->telemetry(); }
};
struct MulticlientLinkTestAccess {
    static void exhaustFrameNumbers(MulticlientLink& link) { link.nextFrame_ = UINT32_MAX; }
};
}  // namespace adaptive_lora

namespace {
// Clients submit their own samples unless a test selects the synthetic workload.
DeviceConfig role(DeviceRole value, uint16_t node, Workload workload = Workload::APPLICATION) {
    DeviceConfig c;
    c.role = value;
    c.nodeId = node;
    c.workload = workload;
    return withTestSite(c);
}

// Role record in alora_v7cfg and credentials in alora_sec, as the
// provisioning tool writes them. Only the role record may be written.
struct Nvs final : ConfigStorage {
    bool hasRole = false;
    uint8_t roleBlob[kConfigBlobSize]{};
    size_t roleLength = 0;
    std::unique_ptr<soak::Credentials> credentials;
    bool session = false, credentialSession = false, sessionState = false;
    unsigned roleWrites = 0;
    void provision(const DeviceConfig& c, uint16_t registered = 8, const uint8_t* profileDigest = nullptr) {
        TEST_ASSERT_TRUE(encodeConfig(c, roleBlob, sizeof(roleBlob)));
        roleLength = sizeof(roleBlob);
        hasRole = true;
        credentials.reset(new soak::Credentials(c, registered, profileDigest));
    }
    // Stores record bytes as given, for older schemas and damaged records.
    void store(const uint8_t* bytes, size_t length, const DeviceConfig& identity, uint16_t registered = 8) {
        TEST_ASSERT_TRUE(length <= sizeof(roleBlob));
        std::memcpy(roleBlob, bytes, length);
        roleLength = length;
        hasRole = true;
        credentials.reset(new soak::Credentials(identity, registered));
    }
    bool begin(const char* name, bool) override {
        TEST_ASSERT_FALSE_MESSAGE(session, "nested NVS session");
        credentialSession = !std::strcmp(name, "alora_sec") || !std::strcmp(name, "alora_ses");
        sessionState = !std::strcmp(name, "alora_ses");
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
        return hasRole ? roleLength : 0;
    }
    size_t getBytes(const char* key, void* output, size_t capacity) override {
        if (credentialSession) return credentials->getBytes(key, output, capacity);
        if (!hasRole || capacity < roleLength) return 0;
        std::memcpy(output, roleBlob, roleLength);
        return roleLength;
    }
    size_t putBytes(const char* key, const void* bytes, size_t length) override {
        if (sessionState) return credentials->putBytes(key, bytes, length);  // alora_ses (ADR-071).
        TEST_ASSERT_FALSE_MESSAGE(credentialSession, "runtime must never write credentials");
        if (length != sizeof(roleBlob)) return 0;
        std::memcpy(roleBlob, bytes, length);
        roleLength = length;
        hasRole = true;
        ++roleWrites;
        return length;
    }
    void end() override {
        if (credentialSession && credentials) credentials->end();
        session = credentialSession = sessionState = false;
    }
};

struct Device {
    Nvs nvs;
    FakeRadioHardware radio;
    OledStatusDisplay panel;
    FirmwareRuntime runtime;
    explicit Device(bool display = false, FlashRecordStore* delivery = nullptr)
        : runtime(nvs, radio, nullptr, nullptr, display ? &panel : nullptr, soak::soakEntropy, nullptr, delivery) {}
    void loops(unsigned count) { for (unsigned i = 0; i < count; ++i) runtime.loop(); }
    void type(const char* text) { TEST_ASSERT_TRUE(Serial.inject(text, std::strlen(text))); }
    bool logged(const char* token) const { return Serial.output.find(token) != std::string::npos; }
    bool loggedResult(const char* event, const char* result) const {
        const auto prefix = std::string("event=") + event + ",";
        const auto suffix = std::string(",result=") + result + "\n";
        auto p = Serial.output.find(prefix);
        while (p != std::string::npos) {
            const auto r = Serial.output.find(suffix, p);
            if (r != std::string::npos && r < Serial.output.find('\n', p)) return true;
            p = Serial.output.find(prefix, p + prefix.size());
        }
        return false;
    }
};

// The scorer of A4 computes the same times: test_a4_waits_as_long_as_the_firmware in tools/test_bench_acceptance.py (ERR-297).
static_assert(kLinkLostBeacons == 3 && kLinkLostPeriods * beacon_frame::v10::kFrameUs == 60000000, "Shortest threshold of LINK_LOST");
static_assert(MulticlientLink::lastBeaconUs(60000000, 3) == 1434384 && MulticlientLink::lastBeaconUs(405000000, 3) == 1468884 &&
              MulticlientLink::lastBeaconUs(720000000, 3) == 1500384, "Time for the last Beacon");

// Without a flash queue the Client keeps the newest sample. A replaced one counts as superseded, not as evicted (ERR-235).
void the_default_ram_queue_keeps_the_latest_value() {
    host_clock::set(0);
    Device device;
    device.nvs.provision(role(DeviceRole::CLIENT, 2));
    device.runtime.setup();
    for (uint8_t sample = 1; sample <= 3; ++sample)
        TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(device.runtime.submitPayload(&sample, 1)));
    device.type("health\n");
    device.loops(80);
    TEST_ASSERT_TRUE(device.logged("event=QUEUE,active=1,depth=1,"));
    TEST_ASSERT_TRUE(device.logged("superseded=2,evicted=0,"));
    const auto next = PayloadPortTestAccess::candidate(FirmwareRuntimeTestAccess::port(device.runtime));
    TEST_ASSERT_TRUE(bool(next));
    TEST_ASSERT_EQUAL_UINT8(3, next.bytes[kRecordHeaderBytes]);
}

void client_submission_uses_attached_durable_queue() {
    host_clock::set(0);
    Device device;
    device.nvs.provision(role(DeviceRole::CLIENT, 2));
    MemoryRecordStore store;
    PayloadQueue queue;
    QueueSettings settings;
    settings.policy = QueuePolicy::STORE_AND_FORWARD;
    settings.attemptLimit = 0;
    settings.recordHeader = true;
    settings.capacity = 2;
    TEST_ASSERT_TRUE(queue.begin(settings, kDefaultPayloadCeiling, 19, &store));
    device.runtime.attachQueue(&queue);
    device.runtime.setup();

    const uint8_t first = 1, second = 2;
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(device.runtime.submitPayload(&first, 1)));
    TEST_ASSERT_EQUAL_UINT(1, store.records.size());
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(device.runtime.submitPayload(&second, 1)));
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUE_FULL), int(device.runtime.submitPayload(&second, 1)));
    device.loops(2);
    TEST_ASSERT_EQUAL_UINT(0, store.pops);
    TEST_ASSERT_EQUAL_UINT(2, store.records.size());
    TEST_ASSERT_EQUAL_UINT8(first, store.records[0].bytes[kRecordHeaderBytes]);
    TEST_ASSERT_EQUAL_UINT8(second, store.records[1].bytes[kRecordHeaderBytes]);
}

// Both delivery modes, and both sources of samples: an application that tries
// again keeps its number, and the periodic sampler gives each refused one up.
void record_numbers_count_samples_not_submit_calls() {
    for (const bool durable : {true, false}) for (const auto workload : {Workload::APPLICATION, Workload::SYNTHETIC}) {
        host_clock::set(0);
        MemoryDeliveryFlash flash;
        FlashRecordStore delivery(flash);
        Device device(false, durable ? &delivery : nullptr);
        auto config = role(DeviceRole::CLIENT, 2, workload);
        device.nvs.provision(config);
        device.runtime.setup();
        auto& port = FirmwareRuntimeTestAccess::port(device.runtime);
        const unsigned held = durable ? kPayloadQueueDepth : 1;  // Without the flash queue only the newest sample stays.
        const uint8_t sample = 1;
        uint64_t now = 0;
        const auto step = [&](unsigned count) {
            for (unsigned i = 0; i < count; ++i) {
                if (workload == Workload::APPLICATION) device.runtime.submitPayload(&sample, 1);
                host_clock::set(now += uint64_t(config.helloIntervalMs) * 1000);
                device.runtime.loop();
            }
        };
        step(held + 20);
        if (workload == Workload::APPLICATION) device.runtime.skipSample();
        // Release the waiting samples, then read the number of the next one.
        std::set<uint16_t> numbers;
        while (const auto record = PayloadPortTestAccess::candidate(port)) {
            TEST_ASSERT_TRUE(numbers.insert(get16(record.bytes + 4)).second);
            PayloadPortTestAccess::start(port, record.token);
            PayloadPortTestAccess::end(port, record.token, PayloadResult::ACCEPTED);
            if (durable) device.runtime.loop();
        }
        for (unsigned i = 0; i < held; ++i) TEST_ASSERT_EQUAL_UINT(1, numbers.count(uint16_t(i + (durable ? 0 : 20))));
        step(1);
        TEST_ASSERT_TRUE(port.pending());
        const auto record = PayloadPortTestAccess::candidate(port);
        TEST_ASSERT_TRUE(bool(record));
        const auto next = get16(record.bytes + 4);
        if (workload == Workload::APPLICATION) TEST_ASSERT_EQUAL_UINT16(held + (durable ? 1 : 21), next);
        else TEST_ASSERT_TRUE(next >= held + 19);
    }
}

// A sample that cannot be stored yet waits with its sampling time. The next one never takes its place without a sign (ERR-251).
void a_refused_sample_waits_and_a_lost_one_is_reported() {
    host_clock::set(0);
    MemoryDeliveryFlash flash;
    FlashRecordStore delivery(flash);
    Device device(false, &delivery);
    auto config = role(DeviceRole::CLIENT, 2, Workload::SYNTHETIC);
    config.helloIntervalMs = 60000;
    device.nvs.provision(config);
    device.runtime.setup();
    const uint64_t interval = uint64_t(config.helloIntervalMs) * 1000;
    flash.available = false;  // Each write fails.
    device.runtime.loop();
    TEST_ASSERT_EQUAL_UINT(0, delivery.depth());
    TEST_ASSERT_FALSE(device.logged("event=SAMPLE_LOST"));
    host_clock::set(interval);
    device.loops(80);
    TEST_ASSERT_TRUE(device.logged("event=SAMPLE_LOST,sampled_ms=0,lost=1"));
    TEST_ASSERT_TRUE(device.logged("event=DELIVERY_SECTOR,result=skipped,sector=1,skipped=2"));
    TEST_ASSERT_EQUAL_UINT(0, delivery.depth());
    flash.available = true;
    host_clock::set(interval + 1000000);  // The store is tried again after one frame.
    device.loops(80);
    TEST_ASSERT_EQUAL_UINT(0, delivery.depth());
    host_clock::set(interval + 8000000);
    device.loops(80);
    StoredRecord record{};
    TEST_ASSERT_EQUAL_UINT(1, delivery.load(&record, 1));
    TEST_ASSERT_EQUAL_UINT16(1, record.sequence);  // The lost sample leaves a gap.
    TEST_ASSERT_EQUAL_MEMORY("ID=0002|SEQ=0002", record.bytes + kRecordHeaderBytes, 16);
    TEST_ASSERT_FALSE(device.logged("lost=2"));
    device.type("health\n");
    device.loops(80);
    TEST_ASSERT_TRUE(device.logged("oldest_age_ms=8000"));  // From the sampling, not from the storing.
}

// The built-in sampler gives a sample that the full queue refused to the place in RAM.
void the_sampler_holds_a_sample_that_the_full_queue_refused() {
    host_clock::set(0);
    MemoryDeliveryFlash flash;
    FlashRecordStore delivery(flash);
    Device device(false, &delivery);
    auto config = role(DeviceRole::CLIENT, 2, Workload::SYNTHETIC);
    config.helloIntervalMs = 60000;
    device.nvs.provision(config);
    device.runtime.setup();
    for (unsigned sample = 0; sample < kPayloadQueueDepth + 2u; ++sample) {
        host_clock::set(sample * 60000000ull);
        device.loops(80);
    }
    TEST_ASSERT_EQUAL_UINT(kPayloadQueueDepth, delivery.depth());
    const auto erases = flash.erases;
    device.type("health\n");
    device.loops(80);
    TEST_ASSERT_TRUE(device.logged("rejected_full=2,"));
    TEST_ASSERT_TRUE(device.logged("held=2,held_delivered=0"));
    uint8_t byte = 1;
    TEST_ASSERT_TRUE(device.runtime.holdSample(&byte, 1));
    device.type("delivery off\n");
    device.loops(80);
    TEST_ASSERT_FALSE(device.runtime.holdSample(&byte, 1));  // The queue empties before the restart.
    TEST_ASSERT_EQUAL_UINT(erases, flash.erases);
}

// A flash that is dead for good. After as many failures in a row as the store has sectors to step over, each new sample is tried
// once and then held, so the newest data still go out. None of them is accepted. The queue goes on when the flash does.
void a_dead_flash_does_not_silence_the_sampler() {
    host_clock::set(0);
    MemoryDeliveryFlash flash;
    FlashRecordStore delivery(flash);
    Device device(false, &delivery);
    auto config = role(DeviceRole::CLIENT, 2, Workload::SYNTHETIC);
    config.helloIntervalMs = 60000;
    device.nvs.provision(config);
    device.runtime.setup();
    flash.dead = ~uint64_t{0};
    constexpr unsigned held = 5;
    for (unsigned step = 0; step < (held + 1) * 60; ++step) {
        host_clock::set(step * 1000000ull);
        device.loops(20);
        if (step < 60) TEST_ASSERT_LESS_OR_EQUAL_UINT(1 + step / 7, delivery.skippedSectors());
        // Sample 1 was tried again once in a frame, each later one is tried only once.
        else TEST_ASSERT_EQUAL_UINT(kMaxSkippedSectors + step / 60, delivery.skippedSectors());
        if (step < 60 || step % 60 < 2) continue;
        const auto next = PayloadPortTestAccess::candidate(FirmwareRuntimeTestAccess::port(device.runtime));
        TEST_ASSERT_TRUE(bool(next));
        TEST_ASSERT_EQUAL_UINT16(step / 60, get16(next.bytes + 4));  // Always the newest sample.
    }
    TEST_ASSERT_EQUAL_UINT(0, delivery.depth());
    device.type("health\n");
    device.loops(80);
    TEST_ASSERT_TRUE(device.logged("event=SAMPLE_LOST,sampled_ms=0,lost=1"));
    TEST_ASSERT_FALSE(device.logged("lost=2"));
    TEST_ASSERT_TRUE(device.logged("submitted=0,rejected_full=0,store_failed=13,"));
    TEST_ASSERT_TRUE(device.logged("held=5,held_delivered=0"));

    flash.dead = 0;
    host_clock::set((held + 1) * 60000000ull);
    device.loops(80);
    StoredRecord record{};
    TEST_ASSERT_EQUAL_UINT(1, delivery.load(&record, 1));
    TEST_ASSERT_EQUAL_UINT16(held + 1, record.sequence);
    const auto next = PayloadPortTestAccess::candidate(FirmwareRuntimeTestAccess::port(device.runtime));
    TEST_ASSERT_EQUAL_UINT16(held + 1, get16(next.bytes + 4));  // It ended the held one.
    // One failure later is again no reason to give up the store.
    flash.dead = ~uint64_t{0};
    host_clock::set((held + 2) * 60000000ull);
    device.loops(80);
    flash.dead = 0;
    host_clock::set((held + 2) * 60000000ull + 8000000);
    device.loops(80);
    TEST_ASSERT_EQUAL_UINT(2, delivery.depth());

    // A restart keeps the numbers of the stored records and takes another stream for the new ones.
    FlashRecordStore again(flash);
    host_clock::set(0);
    Device rebooted(false, &again);
    rebooted.nvs.provision(config);
    rebooted.nvs.credentials->session = device.nvs.credentials->session;
    rebooted.runtime.setup();
    rebooted.loops(80);
    StoredRecord records[3]{};
    TEST_ASSERT_EQUAL_UINT(3, again.load(records, 3));
    TEST_ASSERT_EQUAL_UINT16(held + 1, records[0].sequence);
    TEST_ASSERT_EQUAL_UINT16(held + 2, records[1].sequence);
    TEST_ASSERT_EQUAL_UINT16(0, records[2].sequence);
    TEST_ASSERT_TRUE(records[1].stream == record.stream && records[2].stream != record.stream);
}

// Only accepted records hold up the change of the mode. A held sample in RAM may be lost.
void a_held_sample_does_not_hold_up_the_end_of_delivery() {
    host_clock::set(0);
    MemoryDeliveryFlash flash;
    FlashRecordStore delivery(flash);
    Device device(false, &delivery);
    device.nvs.provision(role(DeviceRole::CLIENT, 2, Workload::APPLICATION));
    device.runtime.setup();
    device.loops(80);
    const uint8_t byte = 1;
    TEST_ASSERT_TRUE(device.runtime.holdSample(&byte, 1));
    device.type("delivery off\n");
    device.loops(80);
    TEST_ASSERT_TRUE(device.loggedResult("DELIVERY_CHANGE", "saved"));
}

// A Gateway keeps no records in the queue store, so a damaged one never stops it. A Client stops (ERR-253).
void a_damaged_queue_store_stops_only_a_client() {
    for (const auto kind : {DeviceRole::GATEWAY, DeviceRole::CLIENT}) {
        Serial.reset();
        host_clock::set(0);
        MemoryDeliveryFlash flash;
        FlashRecordStore delivery(flash);
        StoredRecord record;
        record.stream = 1;
        TEST_ASSERT_TRUE(delivery.begin(1, 2, 1, 1));
        TEST_ASSERT_TRUE(delivery.append(record));
        flash.bytes[30] ^= 1;
        Device device(false, &delivery);
        device.nvs.provision(role(kind, kind == DeviceRole::CLIENT ? 2 : 1));
        device.runtime.setup();
        device.loops(80);
        const bool client = kind == DeviceRole::CLIENT;
        TEST_ASSERT_TRUE(device.loggedResult("DELIVERY_MODE", "blocked"));
        TEST_ASSERT_EQUAL(client, device.logged("delivery_store_unavailable"));
        TEST_ASSERT_EQUAL(client, device.logged("mode=PROVISIONING"));
    }
}

void factory_delivery_on_drains_before_disabling() {
    host_clock::set(0);
    MemoryDeliveryFlash flash;
    FlashRecordStore delivery(flash);
    Device device(false, &delivery);
    device.nvs.provision(role(DeviceRole::CLIENT, 2));
    device.runtime.setup();
    device.loops(80);  // Drain the startup log without advancing the host clock.
    TEST_ASSERT_TRUE(device.loggedResult("DELIVERY_MODE", "on"));
    const uint8_t sample = 11;
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(device.runtime.submitPayload(&sample, 1)));
    device.type("delivery off\n");
    device.loops(24);
    TEST_ASSERT_TRUE(device.loggedResult("DELIVERY_CHANGE", "draining"));
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::BUSY), int(device.runtime.submitPayload(&sample, 1)));
    TEST_ASSERT_EQUAL_UINT(1, delivery.depth());
    TEST_ASSERT_TRUE(delivery.enabled());
    TEST_ASSERT_EQUAL_UINT(1, flash.erases);
}

void console_probe_fits_the_configured_application_ceiling() {
    MemoryDeliveryFlash flash;
    FlashRecordStore delivery(flash);
    Device device(false, &delivery);
    auto config = role(DeviceRole::CLIENT, 2);
    config.payloadCeiling = 16;
    device.nvs.provision(config);
    device.runtime.setup();
    device.loops(80);
    TEST_ASSERT_TRUE(device.loggedResult("CONFIG_VALID", "loaded"));
    device.type("probe\n");
    device.loops(24);
    TEST_ASSERT_TRUE(device.loggedResult("SECURE_PROBE", "queued"));
    TEST_ASSERT_EQUAL_UINT(1, delivery.depth());
    StoredRecord record{};
    TEST_ASSERT_EQUAL_UINT(1, delivery.load(&record, 1));
    TEST_ASSERT_EQUAL_UINT8(config.payloadCeiling, record.size);
}

void empty_queue_mode_switch_survives_restart() {
    host_clock::set(0);
    MemoryDeliveryFlash flash;
    FlashRecordStore delivery(flash);
    {
        Device device(false, &delivery);
        device.nvs.provision(role(DeviceRole::GATEWAY, 1));
        device.runtime.setup();
        device.type("delivery off\n");
        device.loops(80);
        TEST_ASSERT_FALSE(delivery.enabled());
        TEST_ASSERT_TRUE(device.loggedResult("DELIVERY_CHANGE", "saved"));
    }
    Serial.output.clear();
    FlashRecordStore rebooted(flash);
    Device device(false, &rebooted);
    device.nvs.provision(role(DeviceRole::GATEWAY, 1));
    device.runtime.setup();
    device.loops(80);
    TEST_ASSERT_TRUE(device.loggedResult("DELIVERY_MODE", "off"));
}

void gateway_default_mode_deduplicates_record_metadata() {
    MemoryDeliveryFlash flash;
    FlashRecordStore delivery(flash);
    Device device(false, &delivery);
    device.nvs.provision(role(DeviceRole::GATEWAY, 1));
    device.runtime.setup();
    uint8_t record[kRecordHeaderBytes + 1] = {};
    put32(record, 17);
    PayloadDelivery packet{2, 1, 1, 1, 1, record, sizeof(record)};
    TEST_ASSERT_EQUAL_INT(int(SinkResult::ACCEPTED), int(FirmwareRuntimeTestAccess::deliver(device.runtime, packet)));
    TEST_ASSERT_EQUAL_INT(int(SinkResult::DUPLICATE), int(FirmwareRuntimeTestAccess::deliver(device.runtime, packet)));
    TEST_ASSERT_EQUAL_UINT(0, delivery.depth());
}

void flash_queue_accepts_records_while_the_radio_is_down() {
    MemoryDeliveryFlash flash;
    FlashRecordStore delivery(flash);
    Device device(false, &delivery);
    device.nvs.provision(role(DeviceRole::CLIENT, 2));
    device.radio.beginCode = -1;
    device.runtime.setup();
    const uint8_t sample = 9;
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(device.runtime.submitPayload(&sample, 1)));
    TEST_ASSERT_EQUAL_UINT(1, delivery.depth());
    TEST_ASSERT_EQUAL_UINT(0, device.radio.count(HardwareCall::START_TX));
}

void duplicate_sink_record_is_acknowledged_without_a_second_application_event() {
    unsigned writes = 0;
    RecordSink sink(1, [](void* count, const PayloadDelivery&) {
        ++*static_cast<unsigned*>(count);
        return SinkResult::PERSISTED;
    }, &writes);
    Device device;
    device.nvs.provision(role(DeviceRole::GATEWAY, 1));
    device.runtime.attachRecordSink(sink);
    device.runtime.setup();
    device.loops(50);
    const uint8_t body[] = {1, 0, 0, 0, 0, 0, 0x5a};
    const PayloadDelivery record{2, 3, 4, 5, 6, body, sizeof(body)};
    TEST_ASSERT_TRUE(FirmwareRuntimeTestAccess::deliver(device.runtime, record) == SinkResult::PERSISTED);
    device.loops(50);
    TEST_ASSERT_TRUE(device.logged("event=APP_PAYLOAD"));

    Serial.output.clear();
    const auto duplicate = FirmwareRuntimeTestAccess::deliver(device.runtime, record);
    TEST_ASSERT_TRUE(duplicate == SinkResult::DUPLICATE && sinkAcknowledges(duplicate));
    device.loops(50);
    TEST_ASSERT_EQUAL_UINT(1, writes);
    TEST_ASSERT_FALSE(device.logged("event=APP_PAYLOAD"));
}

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
    const std::string status = std::string("fw=") + kFirmwareVersion + ",protocol=11,";
    TEST_ASSERT_TRUE(device.logged(status.c_str()));
    TEST_ASSERT_TRUE(device.logged("profile=secure,loop_watchdog=1"));
    TEST_ASSERT_TRUE(device.logged("event=SCHEDULE_CONFIG,period_us=7500000,registered_count=16,max_group=64,"
                                   "payload_ceiling_bytes=32,sf_policy="));
    TEST_ASSERT_EQUAL_UINT(1, device.radio.count(HardwareCall::BEGIN));
}

void client_boot_status_reports_the_sf_policy() {
    Device device;
    device.nvs.provision(role(DeviceRole::CLIENT, 2));
    device.runtime.setup();
    device.loops(200);
    TEST_ASSERT_TRUE(device.logged("mode=CLIENT,radio=ready"));
    TEST_ASSERT_TRUE(device.logged("event=RF_PROFILE,profile=US_FCC_15_249"));
    TEST_ASSERT_TRUE(device.logged(",control_sf=9,data_sf=7-10,"));
    TEST_ASSERT_TRUE(device.logged(",sf_policy=gateway_slot"));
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
    device.loops(100);  // Drain the complete setup report before requesting status again.
    TEST_ASSERT_TRUE(device.logged("event=RADIO_INIT"));
    TEST_ASSERT_TRUE(device.logged("result=failed"));
    Serial.output.clear();
    device.type("status\n");
    device.loops(100);
    TEST_ASSERT_TRUE(device.logged("event=STATUS,mode=RADIO_FAULT,"));

    Device provisioning;
    loopWatchdogEnables() = 0;
    provisioning.runtime.setup();
    TEST_ASSERT_EQUAL_UINT(0, provisioning.radio.count(HardwareCall::BEGIN));
    TEST_ASSERT_EQUAL_UINT(kLoopWatchdog ? 1 : 0, loopWatchdogEnables());
}

// Runs the Gateway until its first Beacon starts on the radio.
void runToFirstBeacon(Device& device) {
    for (uint64_t t = 0; t < 3 * uint64_t(beacon_frame::v10::kFrameUs) && !device.radio.count(HardwareCall::START_TX); t += 2000) {
        host_clock::set(t);
        device.runtime.loop();
    }
    TEST_ASSERT_EQUAL_UINT(1, device.radio.count(HardwareCall::START_TX));
    TEST_ASSERT_EQUAL_UINT8(uint8_t(MessageType::BEACON), device.radio.txBytes[3]);
}

void legacy_frequency_mismatch_starts_the_radio_and_leaves_the_client_silent() {
    Device gateway;
    gateway.nvs.provision(role(DeviceRole::GATEWAY, 1));
    gateway.runtime.setup();
    runToFirstBeacon(gateway);

    Serial.reset();
    Device client;
    auto different = role(DeviceRole::CLIENT, 2);
    different.rf.frequencyKhz += 125;
    client.nvs.provision(different);
    client.runtime.setup();
    // The hardware seam has no RF propagation. An off-channel receiver
    // does not get the Gateway's Beacon or a receive interrupt.
    TEST_ASSERT_NOT_EQUAL(gateway.radio.rf.frequencyKhz, client.radio.rf.frequencyKhz);
    const auto start = static_cast<uint64_t>(esp_timer_get_time());
    for (uint64_t elapsed = 0; elapsed < 3 * uint64_t(beacon_frame::v10::kFrameUs); elapsed += 100000) {
        host_clock::set(start + elapsed);
        client.runtime.loop();
    }
    TEST_ASSERT_EQUAL_UINT(1, client.radio.count(HardwareCall::BEGIN));
    TEST_ASSERT_GREATER_THAN_UINT(0, client.radio.count(HardwareCall::START_RX));
    TEST_ASSERT_EQUAL_UINT(0, client.radio.count(HardwareCall::START_TX));
    TEST_ASSERT_TRUE(client.logged("event=CONFIG_VALID"));
    TEST_ASSERT_TRUE(client.logged("profile_binding=legacy,warning=legacy_unbound_profile"));
    TEST_ASSERT_FALSE(client.logged("event=CONFIG_INVALID"));
    TEST_ASSERT_FALSE(client.logged("event=V11_DROP"));
}

void bound_credentials_run_only_with_the_generation_profile() {
    // SHA-256 of 921500 kHz, +14 dBm, 32 B, regional profile ID 2.
    const uint8_t digest[kNetworkProfileDigestBytes]{
        0x72, 0x08, 0x12, 0xea, 0x24, 0x7d, 0xb0, 0xff, 0xeb, 0x36, 0xfe, 0x58, 0x7b, 0xd0, 0x20, 0xe4,
        0x35, 0x5e, 0x46, 0x72, 0x33, 0x97, 0x68, 0xdb, 0x9d, 0x58, 0xbe, 0xe9, 0xa6, 0x81, 0x00, 0x89};
    Device gateway;
    auto expected = role(DeviceRole::GATEWAY, 1);
    expected.rf.frequencyKhz = 921500;
    expected.rf.txPowerDbm = 14;
    gateway.nvs.provision(expected, kPopulationLimit, digest);
    gateway.runtime.setup();
    runToFirstBeacon(gateway);
    TEST_ASSERT_TRUE(gateway.logged("profile_binding=bound"));
    TEST_ASSERT_FALSE(gateway.logged("warning=legacy_unbound_profile"));

    expected.role = DeviceRole::CLIENT;
    expected.nodeId = 2;
    DeviceConfig variants[] = {expected, expected, expected, expected, expected};
    variants[1].rf.frequencyKhz += 125;
    --variants[2].rf.txPowerDbm;
    ++variants[3].payloadCeiling;
    variants[4].site.profile = regulatory::ProfileId::ID_920_923;
    for (size_t i = 0; i < sizeof(variants) / sizeof(variants[0]); ++i) {
        Serial.reset();
        Device client;
        client.nvs.provision(variants[i], kPopulationLimit, digest);
        client.runtime.setup();
        client.loops(100);  // Drain the boot/status log at the native serial write limit.
        if (i == 0) {
            TEST_ASSERT_EQUAL_UINT(1, client.radio.count(HardwareCall::BEGIN));
            TEST_ASSERT_TRUE(client.logged("profile_binding=bound"));
        } else {
            TEST_ASSERT_EQUAL_UINT(0, client.radio.traceLength);
            TEST_ASSERT_TRUE(client.logged("event=CONFIG_INVALID"));
            TEST_ASSERT_TRUE(client.logged("result=security_profile_mismatch"));
            TEST_ASSERT_TRUE(client.logged("mode=PROVISIONING,radio=disabled"));
            TEST_ASSERT_FALSE(client.logged("warning=legacy_unbound_profile"));
        }
        TEST_ASSERT_EQUAL_UINT(0, client.nvs.roleWrites);
    }
}

// The provisioned RF settings reach the radio, the Gateway reserves and
// announces the provisioned payload ceiling, and status reports the
// effective values with their source.
void provisioned_settings_reach_the_radio_schedule_and_report() {
    Device device;
    auto c = role(DeviceRole::GATEWAY, 1);
    c.rf.frequencyKhz = 923200;
    c.rf.txPowerDbm = 14;
    c.payloadCeiling = 48;
    device.nvs.provision(c, 16);
    device.runtime.setup();
    TEST_ASSERT_EQUAL_UINT32(923200, device.radio.rf.frequencyKhz);
    TEST_ASSERT_EQUAL_INT8(14, device.radio.rf.txPowerDbm);
    runToFirstBeacon(device);
    beacon_frame::v10::Beacon roster;
    TEST_ASSERT_TRUE(beacon_frame::v10::decode(device.radio.txBytes + kHeaderSize, device.radio.txBytes[26], roster));
    TEST_ASSERT_EQUAL_UINT8(48, roster.entries[0].ceiling);
    TEST_ASSERT_TRUE(device.logged("event=RF_CONFIG,board=heltec_wifi_lora_32_v3,frequency_khz=923200,tx_power_dbm=14,"
                                   "bandwidth_khz=125,coding_rate=4/5,preamble_symbols=8,sync_word=0x12,control_sf=9,"
                                   "data_sf=7-10,ocp_ma=140,band_khz=902000-928000"));
    TEST_ASSERT_TRUE(device.logged("payload_ceiling_bytes=48,sf_policy="));
    TEST_ASSERT_TRUE(device.logged("frequency_khz=923200,tx_power_dbm=14,payload_ceiling_bytes=48,"
                                   "workload=application,stored_schema=3"));
    TEST_ASSERT_TRUE(device.logged("event=RF_PROFILE,profile=US_FCC_15_249,revision=1,table_version=1,"
                                   "evidence=verified,antenna_gain_ddbi=-100,feeder_loss_ddb=300,band_filter=0,"
                                   "eirp_ddbm=-250,eirp_limit_ddbm=-13,duty_ppm=1000000,duty_window_s=0,"
                                   "tx_allowed=1,reason=ok"));
    TEST_ASSERT_TRUE(device.logged("event=AIRTIME,limited=0,"));
    TEST_ASSERT_TRUE(device.logged("available_us=unlimited"));
}

// A board provisioned before schema 3 has no regional RF profile. It keeps
// the radio off, reports its stored schema and the reason, and its fields
// stay staged for the console. Boot never rewrites the record.
void schema_1_and_2_records_keep_the_radio_off_until_reprovisioned() {
    // Gateway 1 of network 1 with a 3 s interval, as the pre-0.3.0 tool wrote it.
    uint8_t v1[kConfigBlobSizeV1]{};
    const uint8_t body[] = {0x4d, 0x46, 0x44, 0x43, 0x01, 0x00, 0x01, 0x00, 0x01, 0x00, 0x01, 0x00,
                            0x01, 0x00, 0x00, 0x00, 0xb8, 0x0b, 0x00, 0x00};
    std::memcpy(v1, body, sizeof(body));
    uint32_t hash = 2166136261u;
    for (uint8_t byte : body) hash = (hash ^ byte) * 16777619u;
    put32(v1 + 20, hash);
    // Gateway 1 as 0.3.0-alpha.1 wrote it: schema 2, 921500 kHz, 14 dBm.
    uint8_t v2[kConfigBlobSizeV2] = {
        0x4d, 0x46, 0x44, 0x43, 0x02, 0x00, 0x01, 0x00, 0x01, 0x00, 0x01, 0x00, 0x01, 0x00, 0x20, 0x00,
        0xb8, 0x0b, 0x00, 0x00, 0x9c, 0x0f, 0x0e, 0x00, 0x0e, 0x00, 0x00, 0x00};
    hash = 2166136261u;
    for (size_t i = 0; i < 28; ++i) hash = (hash ^ v2[i]) * 16777619u;
    put32(v2 + 28, hash);
    struct Record { const uint8_t* bytes; size_t length; const char* schema; };
    for (const auto& record : {Record{v1, sizeof(v1), "stored_schema=1"}, Record{v2, sizeof(v2), "stored_schema=2"}}) {
        Serial.reset();
        Device device;
        device.nvs.store(record.bytes, record.length, role(DeviceRole::GATEWAY, 1), 16);
        device.runtime.setup();
        for (uint64_t t = 0; t < 3 * uint64_t(beacon_frame::v10::kFrameUs); t += 50000) {
            host_clock::set(t);
            device.runtime.loop();
        }
        TEST_ASSERT_EQUAL_UINT(0, device.radio.traceLength);  // Never even started.
        TEST_ASSERT_TRUE(device.logged("event=CONFIG_INVALID"));
        TEST_ASSERT_TRUE(device.logged("event=CONFIG,scope=needs_rf_profile,role=GATEWAY,network_id=1,node_id=1,"
                                       "gateway_id=1,schema=3,validity=rf_profile_missing,hello_interval_ms=3000"));
        TEST_ASSERT_TRUE_MESSAGE(device.logged(record.schema), record.schema);
        TEST_ASSERT_TRUE(device.logged("event=RF_PROFILE,profile=none,"));
        TEST_ASSERT_TRUE(device.logged("tx_allowed=0,reason=rf_profile_missing"));
        TEST_ASSERT_TRUE(device.logged("mode=PROVISIONING"));
        TEST_ASSERT_EQUAL_UINT(0, device.nvs.roleWrites);
    }
}

// ERR-167: RF_PROFILE names the reason why the record was refused, like CONFIG.
void a_refused_record_gives_its_own_reason_in_the_rf_profile_line() {
    Device device;  // The namespace opens and holds no role record.
    device.runtime.setup();
    device.loops(64);
    TEST_ASSERT_TRUE(device.logged("validity=nvs_missing_or_length"));
    TEST_ASSERT_TRUE(device.logged("tx_allowed=0,reason=nvs_missing_or_length"));
    TEST_ASSERT_EQUAL_UINT(0, device.radio.traceLength);
}

// A Gateway's duty bucket starts empty. Its first Beacon needs enough
// credit for the nominal packet and its watchdog reserve.
void duty_cycle_profile_defers_the_first_beacon_after_a_reset() {
    Device device(true);
    auto c = role(DeviceRole::GATEWAY, 1);
    c.rf.frequencyKhz = 921500;
    c.rf.txPowerDbm = 14;
    c.site = {regulatory::ProfileId::ID_920_923, 1, 20, 0, true};
    device.nvs.provision(c, 8);
    device.runtime.setup();
    const auto rule = regulatory::accessRules(*regulatory::find(c.site.profile), true).duty;
    const auto burst = airAtSf(kRadioPacketLimit, kControlSf) + kTxTimeoutUs;
    const auto window = AirtimeAccountant::refillWindow(rule, burst);
    uint64_t t = 0;
    for (; t < 400000000 && !device.radio.count(HardwareCall::START_TX); t += 10000) {
        host_clock::set(t);
        device.runtime.loop();
    }
    TEST_ASSERT_EQUAL_UINT(1, device.radio.count(HardwareCall::START_TX));
    TEST_ASSERT_EQUAL_UINT8(uint8_t(MessageType::BEACON), device.radio.txBytes[3]);
    const auto first = t - 10000;
    const auto firstFrame = get32(device.radio.txBytes + 16);
    const auto air = beacon_frame::airAtSf(device.radio.txLength, beacon_frame::kControlSf);
    const auto firstCredit = (uint64_t(air + kTxTimeoutUs) * window - 1) / (rule.limitUs - burst) + 1;
    TEST_ASSERT_GREATER_OR_EQUAL_UINT64(firstCredit, first);
    TEST_ASSERT_LESS_THAN_UINT64(rule.windowUs, first);
    const auto completed = first + air;
    host_clock::set(completed);
    device.radio.signal(radio_irq::txDone);
    device.radio.irqTimeValid = true;
    device.radio.irqTimeUs = completed;
    device.runtime.loop();
    device.radio.signal(0, false);
    device.loops(50);
    TEST_ASSERT_TRUE(device.logged("event=V11_BEACON_TX,result=sent"));

    beacon_frame::v10::Beacon firstBody;
    TEST_ASSERT_TRUE(beacon_frame::v10::decode(device.radio.txBytes + kHeaderSize, device.radio.txBytes[26], firstBody));
    const auto refillFrames = 1 + (uint64_t(air) * window - 1) / ((rule.limitUs - burst) * beacon_frame::v10::kFrameUs);
    const auto minimumFrames = std::max<uint64_t>(firstBody.frames, refillFrames);
    for (t = completed + 10000; t < first + (minimumFrames + 6) * beacon_frame::v10::kFrameUs; t += 10000) {
        host_clock::set(t);
        device.runtime.loop();
        if (device.radio.count(HardwareCall::START_TX) > 1) break;
    }
    TEST_ASSERT_EQUAL_UINT(2, device.radio.count(HardwareCall::START_TX));
    TEST_ASSERT_GREATER_OR_EQUAL_UINT32(firstFrame + minimumFrames, get32(device.radio.txBytes + 16));
    TEST_ASSERT_TRUE(t - first >= minimumFrames * beacon_frame::v10::kFrameUs - 10000);

}

// A chip that refuses each retune is tried again after 5 ms. One line for the row leaves the log to the other events (ERR-268).
void a_row_of_failed_retunes_gives_one_log_line() {
    host_clock::set(0);
    Device device;
    device.nvs.provision(role(DeviceRole::GATEWAY, 1));
    device.runtime.setup();
    Serial.capacity = 4096;
    const auto lines = [] {
        unsigned count = 0;
        for (size_t at = 0; (at = Serial.output.find("retune_error", at)) != std::string::npos; ++at) ++count;
        return count;
    };
    device.radio.retuneCode = -707;
    for (unsigned i = 0; i < 400; ++i) { host_clock::advance(5000); device.radio.resetTrace(); device.runtime.loop(); }
    TEST_ASSERT_EQUAL_UINT(1, lines());
}
void radio_supervisor_waits_for_the_observed_beacon_pace() {
    auto config = role(DeviceRole::CLIENT, 2);
    config.rf.frequencyKhz = 921500;
    config.rf.txPowerDbm = 14;
    config.site = {regulatory::ProfileId::ID_920_923, 1, 20, 0, true};
    Device client;
    client.nvs.provision(config);
    client.runtime.setup();
    client.runtime.loop();

    config.role = DeviceRole::GATEWAY;
    config.nodeId = 1;
    soak::Credentials credentials(config, 8);
    SecureLink gateway;
    TEST_ASSERT_NULL(gateway.load(credentials, config, soak::soakEntropy));
    const auto session = gateway.newBoot(0);
    TEST_ASSERT_NOT_EQUAL(0, session);
    constexpr uint64_t gap = 5 * uint64_t(beacon_frame::v10::kFrameUs);
    uint64_t lastAt = 0;
    for (uint32_t frame : {1u, 6u}) {
        TEST_ASSERT_TRUE(gateway.sealSpan({session, frame}, beacon_frame::v10::Beacon{}, client.radio.rxBytes, client.radio.packetLength));
        lastAt = uint64_t(frame) * beacon_frame::v10::kFrameUs + airAtSf(client.radio.packetLength, kControlSf);
        host_clock::set(lastAt);
        client.radio.signal(radio_irq::rxDone);
        client.runtime.loop();
        client.radio.signal(0, false);
    }
    client.loops(70);
    TEST_ASSERT_TRUE(client.loggedResult("V11_BEACON_RX", "accepted"));
    TEST_ASSERT_EQUAL_UINT(1, client.radio.count(HardwareCall::BEGIN));

    host_clock::set(lastAt + 9 * uint64_t(beacon_frame::v10::kFrameUs));
    client.runtime.loop();
    TEST_ASSERT_EQUAL_UINT(1, client.radio.count(HardwareCall::BEGIN));
    TEST_ASSERT_EQUAL_INT(int(NodeState::OK), int(client.runtime.nodeState()));

    host_clock::set(lastAt + 2 * gap + 1);
    client.runtime.loop();
    TEST_ASSERT_EQUAL_UINT(1, client.radio.count(HardwareCall::BEGIN));
    TEST_ASSERT_EQUAL_INT(int(NodeState::OK), int(client.runtime.nodeState()));

    // The third Beacon can come up to one launch window late.
    host_clock::set(lastAt + 3 * gap + kBeaconLaunchUs);
    client.runtime.loop();
    TEST_ASSERT_EQUAL_UINT(1, client.radio.count(HardwareCall::BEGIN));

    host_clock::set(lastAt + 3 * gap + MulticlientLink::lastBeaconUs(3 * gap, 3) + 1);
    client.runtime.loop();
    TEST_ASSERT_EQUAL_UINT(2, client.radio.count(HardwareCall::BEGIN));
}

// Feeds signed Beacons to a Client of the 1 % profile and returns the end of the last one.
uint64_t feedBeacons(Device& client, std::initializer_list<uint32_t> frames) {
    auto config = role(DeviceRole::CLIENT, 2);
    config.rf.frequencyKhz = 921500;
    config.rf.txPowerDbm = 14;
    config.site = {regulatory::ProfileId::ID_920_923, 1, 20, 0, true};
    client.nvs.provision(config);
    client.runtime.setup();
    client.runtime.loop();
    config.role = DeviceRole::GATEWAY;
    config.nodeId = 1;
    soak::Credentials credentials(config, 8);
    SecureLink gateway;
    TEST_ASSERT_NULL(gateway.load(credentials, config, soak::soakEntropy));
    const auto session = gateway.newBoot(0);
    uint64_t at = 0;
    for (const auto frame : frames) {
        TEST_ASSERT_TRUE(gateway.sealSpan({session, frame}, beacon_frame::v10::Beacon{}, client.radio.rxBytes, client.radio.packetLength));
        const auto end = uint64_t(frame) * beacon_frame::v10::kFrameUs + airAtSf(client.radio.packetLength, kControlSf);
        for (; at < end; at += 1000000) {
            host_clock::set(at);
            client.runtime.loop();
        }
        at = end;
        host_clock::set(at);
        client.radio.signal(radio_irq::rxDone);
        client.runtime.loop();
        client.radio.signal(0, false);
        TEST_ASSERT_EQUAL_INT(int(NodeState::OK), int(client.runtime.nodeState()));
    }
    client.loops(70);
    return at;
}

// The airtime account can defer one Beacon of a healthy Gateway: 210 s at a
// pace of 75 s and 300 s at 120 s in the model.
void radio_supervisor_tolerates_single_long_gaps_and_caps_the_pace() {
    for (const bool slow : {false, true}) {
        Device client;
        if (slow) feedBeacons(client, {1, 9, 29, 49, 57});
        else feedBeacons(client, {1, 6, 20, 25, 39});
        TEST_ASSERT_EQUAL_UINT(1, client.radio.count(HardwareCall::BEGIN));
    }
    Device client;
    const auto last = feedBeacons(client, {1, 6, 16});  // One lost Beacon looks like a pace of 150 s.
    const auto rule = regulatory::accessRules(*regulatory::find(regulatory::ProfileId::ID_920_923), true).duty;
    const auto air = airAtSf(kRadioPacketLimit, kControlSf);
    const auto burst = air + kTxTimeoutUs;
    const auto refill = AirtimeAccountant::refillWindow(rule, burst);
    const auto frames = 1 + (uint64_t(air) * refill - 1) / ((rule.limitUs - burst) * beacon_frame::v10::kFrameUs);
    const auto lost = std::max<uint64_t>(uint64_t(kLinkLostPeriods) * beacon_frame::v10::kFrameUs,
                                        kLinkLostBeacons * std::min<uint64_t>(75000000, frames * beacon_frame::v10::kFrameUs));
    const auto limit = lost + MulticlientLink::lastBeaconUs(lost, kLinkLostBeacons);
    host_clock::set(last + limit);
    client.runtime.loop();
    TEST_ASSERT_EQUAL_UINT(1, client.radio.count(HardwareCall::BEGIN));
    host_clock::set(last + limit + 1);
    client.runtime.loop();
    TEST_ASSERT_EQUAL_UINT(2, client.radio.count(HardwareCall::BEGIN));
}

// Answers the Beacon on air with one record in slot 0 and runs to the next Beacon. next is the announced frame.
void answerBeacon(Device& gateway, SecureLink& client, uint32_t boot, uint16_t number, uint32_t stream = 17,
                  uint8_t next = 1) {
    const auto start = uint64_t(esp_timer_get_time());
    auto& radio = gateway.radio;
    BeaconIdentity identity;
    beacon_frame::v10::Beacon beacon;
    uint8_t epoch[secure::epochBytes];
    TEST_ASSERT_TRUE(client.inspectSpan(radio.txBytes, radio.txLength, identity, beacon));
    TEST_ASSERT_TRUE(client.verifySpan(radio.txBytes, radio.txLength, epoch));
    client.acceptEpoch(epoch);
    TEST_ASSERT_EQUAL_UINT8(1, beacon.n);
    const auto run = [&](uint64_t from, uint64_t until) {
        const auto sent = radio.count(HardwareCall::START_TX);
        for (auto t = from; t < until && radio.count(HardwareCall::START_TX) == sent; t += 2000) {
            host_clock::set(t);
            gateway.runtime.loop();
        }
    };
    const auto event = [&](uint32_t flag, uint64_t at) {
        host_clock::set(at);
        radio.signal(flag);
        radio.irqTimeValid = true;
        radio.irqTimeUs = at;
        gateway.runtime.loop();
        radio.signal(0, false);
    };
    const auto end = start + airAtSf(radio.txLength, kControlSf);
    event(radio_irq::txDone, end);
    const auto slot = end + beacon_frame::kVerifyGapUs + beacon_frame::v10::kClockGuardUs / 2;
    run(end + 2000, slot + 1000);
    uint8_t record[kRecordHeaderBytes + 1]{};
    put32(record, stream);
    put16(record + 4, number);
    const DataIdentity data{identity, boot, 2, 0, beacon.entries[0].sf, sizeof(record), next, true};
    TEST_ASSERT_TRUE(client.sealSpanData(data, record, radio.rxBytes, radio.packetLength));
    const auto received = slot + beacon_frame::dataAir(sizeof(record), data.sf);
    event(radio_irq::rxDone, received);
    run(received + 2000, start + 2 * uint64_t(beacon_frame::v10::kFrameUs) + 4000);
}

// A slow store refuses a record, commits it outside the callback and answers its repeat with DUPLICATE.
void deferred_store_counts_a_record_once_and_polls_for_it_again() {
    unsigned calls = 0;
    RecordSink sink(1, [](void* count, const PayloadDelivery&) {
        return ++*static_cast<unsigned*>(count) % 2 ? SinkResult::REFUSED : SinkResult::DUPLICATE;
    }, &calls);
    host_clock::set(0);
    Device gateway;
    gateway.nvs.provision(role(DeviceRole::GATEWAY, 1), 1);
    gateway.runtime.attachRecordSink(sink);
    gateway.runtime.setup();
    runToFirstBeacon(gateway);
    const auto config = role(DeviceRole::CLIENT, 2);
    soak::Credentials credentials(config, 1);
    SecureLink client;
    TEST_ASSERT_NULL(client.load(credentials, config, soak::soakEntropy));
    const auto boot = client.newBoot(0);
    const auto answer = [&](uint16_t number, const char* slot, uint8_t next = 1) {
        Serial.output.clear();
        gateway.radio.resetTrace();
        answerBeacon(gateway, client, boot, number, 17, next);
        TEST_ASSERT_TRUE_MESSAGE(gateway.logged(slot), Serial.output.c_str());
    };
    answer(5, "result=application_refused", 200);  // Due again in the next frame, although the next sample is far.
    answer(5, "fresh=1,stream=17,record=5");
    answer(5, "fresh=0,");  // The ACK was lost. The filter knows the record.
    answer(7, "result=application_refused", 200);
    answer(7, "fresh=1,stream=17,record=7");
    TEST_ASSERT_EQUAL_UINT(4, calls);
    gateway.type("health\n");
    gateway.loops(80);
    TEST_ASSERT_TRUE(gateway.logged("app_accepted=2,app_persisted=2,app_refused=2,"));
    TEST_ASSERT_TRUE(gateway.logged("record_duplicates=1,"));
}

// Only a refused record can be stored later. A repeat that the filter answers was counted before,
// also when it belongs to the previous stream.
void repeat_of_an_accepted_record_is_not_a_stored_record() {
    SinkResult result = SinkResult::ACCEPTED;
    RecordSink sink(1, [](void* value, const PayloadDelivery&) { return *static_cast<SinkResult*>(value); }, &result);
    host_clock::set(0);
    Device gateway;
    gateway.nvs.provision(role(DeviceRole::GATEWAY, 1), 1);
    gateway.runtime.attachRecordSink(sink);
    gateway.runtime.setup();
    runToFirstBeacon(gateway);
    const auto config = role(DeviceRole::CLIENT, 2);
    soak::Credentials credentials(config, 1);
    SecureLink client;
    TEST_ASSERT_NULL(client.load(credentials, config, soak::soakEntropy));
    const auto boot = client.newBoot(0);
    const auto answer = [&](SinkResult next, uint32_t stream, uint16_t number, const char* slot) {
        result = next;
        Serial.output.clear();
        gateway.radio.resetTrace();
        answerBeacon(gateway, client, boot, number, stream);
        TEST_ASSERT_TRUE_MESSAGE(gateway.logged(slot), Serial.output.c_str());
    };
    answer(SinkResult::ACCEPTED, 17, 0, "fresh=1,stream=17,record=0");
    answer(SinkResult::ACCEPTED, 18, 0, "fresh=1,stream=18,record=0");
    answer(SinkResult::ACCEPTED, 17, 0, "fresh=0,");
    TEST_ASSERT_EQUAL_UINT32(0, sink.counters().persisted);
    // The queue may skip more than half of the record numbers. The identity still matches.
    answer(SinkResult::REFUSED, 18, 40000, "fresh=0,");
    answer(SinkResult::DUPLICATE, 18, 40000, "fresh=1,stream=18,record=40000");
    // A refused record that a newer one replaced is no evidence for another record.
    answer(SinkResult::REFUSED, 18, 40001, "fresh=0,");
    answer(SinkResult::ACCEPTED, 18, 40002, "fresh=1,stream=18,record=40002");
    answer(SinkResult::DUPLICATE, 18, 40001, "fresh=0,");
    // An open refusal stands only for its own number.
    answer(SinkResult::REFUSED, 18, 40003, "fresh=0,");
    answer(SinkResult::DUPLICATE, 18, 40002, "fresh=0,");
    // A discarded record was never stored either.
    answer(SinkResult::REFUSED, 18, 40004, "fresh=0,");
    answer(SinkResult::DISCARDED, 18, 40004, "fresh=0,");
    answer(SinkResult::DUPLICATE, 18, 40004, "fresh=0,");
    gateway.type("health\n");
    gateway.loops(80);
    TEST_ASSERT_TRUE_MESSAGE(gateway.logged("app_accepted=4,app_persisted=1,app_refused=4,"), Serial.output.c_str());
    TEST_ASSERT_TRUE(gateway.logged("record_duplicates=4,"));
}

// A record with a value outside the board or protocol limits, or from a
// newer schema, keeps the radio off and the board in provisioning.
void invalid_or_newer_records_fail_closed() {
    struct Case { size_t offset; uint32_t value; const char* error; };
    for (const auto& item : {Case{20, 868100, "invalid_frequency"}, Case{24, 30, "invalid_tx_power"},
                             Case{14, 200, "invalid_payload_ceiling"}, Case{4, 4, "unsupported_schema"},
                             Case{25, 4, "rf_band_outside_board"}, Case{26, 7, "rf_profile_revision"}}) {
        Serial.reset();
        const auto c = role(DeviceRole::GATEWAY, 1);
        uint8_t bytes[kConfigBlobSize];
        TEST_ASSERT_TRUE(encodeConfig(c, bytes, sizeof(bytes)));
        if (item.offset == 20) put32(bytes + 20, item.value);
        else if (item.offset == 4) put16(bytes + 4, uint16_t(item.value));
        else bytes[item.offset] = uint8_t(item.value);
        if (item.offset == 25)
            bytes[26] = regulatory::find(static_cast<regulatory::ProfileId>(item.value))->revision;
        uint32_t hash = 2166136261u;
        for (size_t i = 0; i < 32; ++i) hash = (hash ^ bytes[i]) * 16777619u;
        put32(bytes + 32, hash);
        Device device;
        device.nvs.store(bytes, sizeof(bytes), c);
        device.runtime.setup();
        device.loops(50);
        TEST_ASSERT_EQUAL_UINT(0, device.radio.count(HardwareCall::BEGIN));
        TEST_ASSERT_TRUE(device.logged("mode=PROVISIONING"));
        TEST_ASSERT_TRUE_MESSAGE(device.logged(item.error), item.error);
    }
}

// A Client takes samples from its configured workload and never beyond its
// provisioned payload ceiling.
void client_workload_and_payload_ceiling_follow_the_record() {
    {
        Device device;
        auto c = role(DeviceRole::CLIENT, 2);
        c.payloadCeiling = 16;
        device.nvs.provision(c);
        device.runtime.setup();
        device.loops(40);  // Status carries the HEALTH line (iteration 055).
        uint8_t sample[17]{};
        TEST_ASSERT_EQUAL_INT(int(SubmitResult::TOO_LARGE), int(device.runtime.submitPayload(sample, 17)));
        device.type("probe\nstatus\n");
        device.loops(40);  // Status carries the HEALTH line (iteration 055).
        TEST_ASSERT_TRUE(device.loggedResult("SECURE_PROBE", "queued"));
        TEST_ASSERT_TRUE(device.logged("payload_pending=0,auto_sample=0"));
        TEST_ASSERT_TRUE(device.logged("payload_pending=1,auto_sample=0"));
        TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(device.runtime.submitPayload(sample, 16 - kRecordHeaderBytes)));
    }
    {
        Serial.reset();
        Device device;
        device.nvs.provision(role(DeviceRole::CLIENT, 2, Workload::SYNTHETIC));
        device.runtime.setup();
        device.loops(40);  // Status carries the HEALTH line (iteration 055).
        device.type("status\n");
        device.loops(100);  // The status block with its AIRTIME and HEALTH lines spans many 128 B writes.
        TEST_ASSERT_TRUE(device.logged("payload_pending=1,auto_sample=1"));
        TEST_ASSERT_TRUE(device.logged("workload=synthetic"));
    }
}

void config_save_in_provisioning_verifies_and_waits_for_reboot() {
    Device device;
    device.runtime.setup();
    device.type("config set role client\nconfig set node-id 5\nconfig save\n");
    device.loops(400);
    TEST_ASSERT_TRUE(device.logged("result=rf_profile_missing"));
    TEST_ASSERT_EQUAL_UINT(0, device.nvs.roleWrites);
    device.type("config set rf-profile US_FCC_15_249\nconfig set tx-power-dbm -3\nconfig save\n");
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
    provisioning.type("config set role client\nconfig set node-id 130\nconfig set rf-profile US_FCC_15_249\n"
                      "config set tx-power-dbm -3\nconfig save\n");
    provisioning.loops(400);
    TEST_ASSERT_TRUE(provisioning.logged("result=client_outside_registry"));
    TEST_ASSERT_EQUAL_UINT(0, provisioning.nvs.roleWrites);
}

// ERR-311. The capture tool can request status while startup is still draining.
void status_during_gateway_startup_includes_health() {
    MemoryDeliveryFlash flash;
    FlashRecordStore delivery(flash);
    Device gateway(true, &delivery);
    gateway.nvs.provision(role(DeviceRole::GATEWAY, 1), 8);
    gateway.runtime.setup();
    Serial.capacity = kLogWriteChunk;
    const auto completeLines = [] { return std::count(Serial.output.begin(), Serial.output.end(), '\n'); };
    for (unsigned i = 0; i < 40 && completeLines() < 4; ++i) gateway.runtime.loop();
    TEST_ASSERT_GREATER_OR_EQUAL_UINT(4, completeLines());

    Serial.capacity = 0;
    gateway.type("status\n");
    gateway.runtime.loop();
    TEST_ASSERT_EQUAL_UINT32(0, FirmwareRuntimeTestAccess::logDrops(gateway.runtime));
    Serial.capacity = 64;
    gateway.loops(200);

    const auto firstHealth = Serial.output.find("event=HEALTH,");
    TEST_ASSERT_TRUE(firstHealth != std::string::npos);
    const auto requestedHealth = Serial.output.find("event=HEALTH,", firstHealth + 1);
    TEST_ASSERT_TRUE_MESSAGE(requestedHealth != std::string::npos,
                             "The requested status must include HEALTH as well as the startup status");
    TEST_ASSERT_TRUE(Serial.output.find("event=OLED_STATUS,", requestedHealth) != std::string::npos);
    gateway.type("status\n");
    gateway.loops(100);
    const auto last = Serial.output.rfind("log_dropped=");
    TEST_ASSERT_TRUE(last != std::string::npos);
    TEST_ASSERT_EQUAL_STRING_LEN("log_dropped=0,", Serial.output.c_str() + last, 14);
}

// help has more lines than the log queue. It must lose neither its own lines nor those of others.
void help_prints_every_command_and_drops_no_line() {
    MemoryDeliveryFlash flash;
    FlashRecordStore delivery(flash);
    Device device(false, &delivery);
    device.nvs.provision(role(DeviceRole::GATEWAY, 1));
    device.runtime.setup();
    device.loops(250);
    Serial.output.clear();
    device.type("status\nhelp\nhelp\nprobe\n");
    device.loops(400);
    size_t lines = 0;
    for (size_t at = 0; (at = Serial.output.find("command=", at)) != std::string::npos; ++at) ++lines;
    TEST_ASSERT_EQUAL_UINT(19, lines);  // A second help starts the list again before its first line is out.
    for (const char* line : {"command=help|status|health|config show|config save|reboot\n", "command=config set role gateway|client\n",
                             "command=config set rf-profile EU_868_SRD\n", "command=config set band-filter none|fitted\n",
                             "command=probe (", "command=delivery on|off ("})
        TEST_ASSERT_TRUE_MESSAGE(device.logged(line), line);
    TEST_ASSERT_TRUE(device.logged("event=HEALTH,"));
    TEST_ASSERT_TRUE(device.logged("event=SECURE_PROBE,"));
    device.type("status\n");
    device.loops(250);
    const auto last = Serial.output.rfind("log_dropped=");
    TEST_ASSERT_EQUAL_STRING_LEN("log_dropped=0,", Serial.output.c_str() + last, 14);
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
void gateway_display_stays_off_the_bus_during_beacon_and_data() {
    Device device(true);
    device.nvs.provision(role(DeviceRole::GATEWAY, 1), 3);
    device.runtime.setup();
    uint64_t now = 0;
    uint64_t beaconAt = 0;
    for (; now < beacon_frame::kRestartHoldUs + 2 * kSlotGuardUs && !beaconAt; now += 1000) {
        host_clock::set(now);
        device.radio.resetTrace();
        device.runtime.loop();
        if (device.radio.count(HardwareCall::START_TX)) beaconAt = now;
    }
    TEST_ASSERT_NOT_EQUAL(0, beaconAt);
    TEST_ASSERT_TRUE(device.panel.ready());
    TEST_ASSERT_EQUAL_UINT8(uint8_t(MessageType::BEACON), device.radio.txBytes[3]);
    const auto writes = Wire.writes;
    beacon_frame::v10::Beacon roster;
    TEST_ASSERT_TRUE(beacon_frame::v10::decode(device.radio.txBytes + kHeaderSize, device.radio.txBytes[26], roster));
    const uint64_t beaconEnd = beaconAt + beacon_frame::v10::beaconAir(roster);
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
    namespace v10 = beacon_frame::v10;
    const uint64_t slotEnd = beaconAt + uint64_t(roster.frames) * v10::kFrameUs - v10::kFrameUs + v10::kOpenEndUs;
    for (; now < slotEnd; now += 1000) {
        host_clock::set(now);
        device.runtime.loop();
        const auto offset = uint8_t((now - beaconAt) / v10::kFrameUs);
        const auto into = (now - beaconAt) % v10::kFrameUs;
        const auto plan = v10::frameSlots(roster, offset);
        // Between two slots the Gateway has time for its own work. It must listen in each slot.
        bool slot = false;
        uint32_t at = plan.firstUs;
        for (unsigned i = 0; i < plan.count; ++i) {
            const beacon_frame::Entry entry{plan.slots[i].position, plan.slots[i].sf, roster.ceiling};
            const auto window = beacon_frame::dataAir(entry.ceiling, entry.sf) + kLaunchUs + v10::tableGuardUs(offset);
            slot = slot || (into >= at && into < at + window);
            at += v10::tableSlotUs(entry, offset);
        }
        for (uint8_t i = 0; i < plan.open; ++i) {
            const auto open = v10::openStartUs(plan, i, roster.ceiling);
            const auto window = beacon_frame::dataAir(roster.ceiling, kControlSf) + kLaunchUs + v10::kClockGuardUs;
            slot = slot || (into >= open && into < open + window);
        }
        if (slot) TEST_ASSERT_FALSE_MESSAGE(device.runtime.safeToRefreshDisplay(now), "display allowed in a DATA window");
    }
    // No DATA arrived, so the rest of the frame is free for the display.
    for (const uint64_t end = now + 2500000; now < end; now += 1000) {
        host_clock::set(now);
        device.runtime.loop();
    }
    TEST_ASSERT_GREATER_THAN_UINT(writes, Wire.writes);
}

// One loop at the given time. The radio sees no event.
void loopAt(Device& device, uint64_t at) {
    host_clock::set(at);
    device.radio.resetTrace();
    device.runtime.loop();
}

// The display is ready before the Client listens, and it can hold the Client back for 400 ms at most (ERR-033).
void client_shows_its_first_page_before_it_listens() {
    for (const bool brokenBus : {false, true}) {
        Wire = HostWire{};
        host_clock::set(0);
        Wire.beginOk = !brokenBus;
        Device client(true);
        client.nvs.provision(role(DeviceRole::CLIENT, 2));
        client.runtime.setup();
        uint64_t now = 0;
        for (; now < 400000; now += 3000) {
            const bool done = client.panel.ready() || client.panel.error();
            loopAt(client, now);
            if (!client.radio.count(HardwareCall::START_RX)) continue;
            TEST_ASSERT_TRUE_MESSAGE(done, "The Client listened before its first page");
            break;
        }
        TEST_ASSERT_LESS_THAN_UINT64(400000, now);
        TEST_ASSERT_EQUAL(!brokenBus, client.panel.ready());
        if (brokenBus) TEST_ASSERT_EQUAL_STRING("i2c_begin", client.panel.error());
    }
    Wire = HostWire{};
    host_clock::set(0);
    Device slow(true);
    slow.nvs.provision(role(DeviceRole::CLIENT, 2));
    slow.runtime.setup();
    for (const uint64_t at : {100000u, 399999u}) {
        loopAt(slow, at);
        TEST_ASSERT_EQUAL_UINT(0, slow.radio.count(HardwareCall::START_RX));
    }
    TEST_ASSERT_FALSE(slow.panel.ready());
    loopAt(slow, 400000);
    TEST_ASSERT_EQUAL_UINT(1, slow.radio.count(HardwareCall::START_RX));
}

void client_ack_page_drops_feedback_from_an_old_gateway_session() {
    namespace v10 = beacon_frame::v10;
    Device client;
    client.nvs.provision(role(DeviceRole::CLIENT, 2));
    client.runtime.setup();
    loopAt(client, 0);

    const auto config = role(DeviceRole::GATEWAY, 1);
    soak::Credentials credentials(config, 8);
    SecureLink gateway;
    TEST_ASSERT_NULL(gateway.load(credentials, config, soak::soakEntropy));
    const auto receive = [&](BeaconIdentity id, const v10::Beacon& beacon, uint64_t start) {
        TEST_ASSERT_TRUE(gateway.sealSpan(id, beacon, client.radio.rxBytes, client.radio.packetLength));
        const auto at = start + v10::beaconAir(beacon);
        client.radio.signal(radio_irq::rxDone);
        client.radio.irqTimeValid = true;
        client.radio.irqTimeUs = at;
        loopAt(client, at);
        client.radio.signal(0, false);
        return at;
    };
    constexpr uint64_t first = 10000000, span = 2 * uint64_t(v10::kFrameUs);
    const auto session = gateway.newBoot(0);
    TEST_ASSERT_NOT_EQUAL(0, session);
    v10::Beacon beacon;
    receive({session, 1}, beacon, first);
    beacon.ackBack = 2;
    beacon.m = 1;
    beacon.bitmap.set(0);
    receive({session, 3}, beacon, first + span);
    TEST_ASSERT_EQUAL_UINT32(1, FirmwareRuntimeTestAccess::telemetry(client.runtime).ack.frame);

    const auto newSession = gateway.newBoot(session);
    TEST_ASSERT_GREATER_THAN_UINT32(session, newSession);
    const auto at = receive({newSession, 1}, v10::Beacon{}, first + 2 * span);
    DisplaySnapshot display;
    display.config = role(DeviceRole::CLIENT, 2);
    display.link = FirmwareRuntimeTestAccess::telemetry(client.runtime);
    TEST_ASSERT_EQUAL_UINT32(newSession, display.link.session);
    TEST_ASSERT_EQUAL_STRING("ACK N/A", formatOledStatus(display, at, 2).rows[2]);
    TEST_ASSERT_EQUAL_STRING("AGE 0 S", formatOledStatus(display, at).rows[5]);
}

void gateway_ack_page_starts_empty_after_session_rollover() {
    LinkPair pair(1, nullptr, nullptr);
    uint8_t record[kRecordHeaderBytes + 1]{};
    put32(record, 1);
    put16(record + 4, 1);
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(pair.client().port->submit(record, sizeof(record))));
    auto& link = *pair.gateway().link;
    pair.runFrames(12);
    const auto before = link.telemetry();
    TEST_ASSERT_NOT_EQUAL(0, before.data);
    TEST_ASSERT_NOT_EQUAL(0, before.ack.frame);

    // The other board's reset leaves Gateway totals and the last DATA timestamp intact.
    pair.restart(1);
    pair.tick();
    TEST_ASSERT_EQUAL_UINT32(before.data, link.telemetry().data);
    TEST_ASSERT_EQUAL_UINT64(before.peer.atUs, link.telemetry().peer.atUs);

    MulticlientLinkTestAccess::exhaustFrameNumbers(link);
    const auto limit = pair.now + 4 * uint64_t(beacon_frame::v10::kFrameUs);
    while (link.telemetry().session == before.session && pair.now < limit) pair.tick();
    DisplaySnapshot display;
    display.config = role(DeviceRole::GATEWAY, 1);
    display.link = link.telemetry();
    TEST_ASSERT_GREATER_THAN_UINT32(before.session, display.link.session);
    TEST_ASSERT_EQUAL_STRING("ACK N/A", formatOledStatus(display, pair.now, 2).rows[2]);
    TEST_ASSERT_EQUAL_UINT32(before.data, display.link.data);
    TEST_ASSERT_EQUAL_UINT64(before.peer.atUs, display.link.peer.atUs);
}

void client_data_page_reports_unknown_when_pending_ack_expires() {
    LinkPair pair(1, [](void*, const PayloadDelivery&) { return SinkResult::ACCEPTED; }, nullptr);
    uint8_t record[kRecordHeaderBytes + 1]{};
    put32(record, 1);
    put16(record + 4, 1);
    auto& client = pair.client();
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(client.port->submit(record, sizeof(record))));
    pair.runFrames(12);
    const auto before = client.link->telemetry();
    TEST_ASSERT_EQUAL_INT(int(PayloadResult::ACCEPTED), int(before.result));

    put16(record + 4, 2);
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(client.port->submit(record, sizeof(record))));
    const auto limit = pair.now + 12 * uint64_t(beacon_frame::v10::kFrameUs);
    while (client.link->telemetry().data == before.data && pair.now < limit) pair.tick();
    TEST_ASSERT_EQUAL_UINT32(before.data + 1, client.link->telemetry().data);
    pair.power(0, false);
    pair.now += kBeaconAnchorLifetimeUs;
    pair.tick();

    DisplaySnapshot display;
    display.config = role(DeviceRole::CLIENT, 2);
    display.link = client.link->telemetry();
    TEST_ASSERT_EQUAL_UINT32(before.session, display.link.session);
    TEST_ASSERT_EQUAL_UINT32(before.accepted, display.link.accepted);
    TEST_ASSERT_EQUAL_INT(int(PayloadResult::UNKNOWN), int(client.port->result()));
    TEST_ASSERT_EQUAL_STRING("ACK UNKNOWN", formatOledStatus(display, pair.now, 1).rows[5]);
}

// Two signed Beacons, one own slot, then a Gateway that is off. The display draws only where the Client neither
// sends nor waits for a Beacon, and it goes on through its pages during the search. The title is written only for a new page (ERR-034, ERR-036, ERR-038).
void client_display_keeps_out_of_its_radio_windows_and_goes_on_in_search() {
    namespace v10 = beacon_frame::v10;
    constexpr uint32_t kWriteUs = 3000, kStepUs = 4000;
    constexpr uint64_t kFirst = 10000000, kSpan = 2 * uint64_t(v10::kFrameUs), kLast = kFirst + kSpan;
    Device client(true);
    client.nvs.provision(role(DeviceRole::CLIENT, 2));
    client.runtime.setup();
    Wire.elapsedUs = kWriteUs;
    PanelReader screen;
    const auto config = role(DeviceRole::GATEWAY, 1);
    soak::Credentials credentials(config, 8);
    SecureLink gateway;
    TEST_ASSERT_NULL(gateway.load(credentials, config, soak::soakEntropy));
    const auto session = gateway.newBoot(0);
    v10::Beacon beacon;
    beacon.ceiling = 32;
    beacon.n = beacon.count[0] = 1;
    beacon.entries[0] = {0, 7, 32};
    const auto air = v10::beaconAir(beacon);
    const auto safe = [&](uint64_t at) { return client.runtime.safeToRefreshDisplay(at); };
    uint64_t now = 0;
    const auto run = [&](uint64_t end) {
        for (; now < end; now += kStepUs) { loopAt(client, now); screen.read(); }
        now = end;
    };
    const auto receive = [&](uint32_t frame, uint64_t start) {
        run(start + air);
        TEST_ASSERT_TRUE(gateway.sealSpan({session, frame}, beacon, client.radio.rxBytes, client.radio.packetLength));
        client.radio.signal(radio_irq::rxDone);
        TEST_ASSERT_FALSE_MESSAGE(safe(now), "A pending packet comes before the display");
        client.radio.irqTimeValid = true;
        client.radio.irqTimeUs = now;
        loopAt(client, now);
        client.radio.signal(0, false);
        screen.read();
    };
    const uint8_t sample[4]{1, 2, 3, 4};
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(client.runtime.submitPayload(sample, sizeof(sample))));
    receive(1, kFirst);
    TEST_ASSERT_TRUE(client.panel.ready());

    // The next Beacon may start early or late by the tolerance.
    const uint64_t early = kLast - beaconToleranceUs(kSpan) - kOledStepBudgetUs;
    run(early - kStepUs);
    TEST_ASSERT_TRUE(safe(early));
    TEST_ASSERT_FALSE(safe(early + 1));
    TEST_ASSERT_FALSE(safe(kLast));
    run(early + 1);
    const auto beforeBeacon = Wire.writes;
    receive(3, kLast);
    TEST_ASSERT_EQUAL_UINT(beforeBeacon, Wire.writes);

    // The own slot: from the retune before it until the end of the packet.
    const uint64_t slot = kLast + v10::frameSlots(beacon, 0).firstUs + v10::tableGuardUs(0) / 2;
    TEST_ASSERT_TRUE(safe(slot - kRetuneLeadUs - kOledStepBudgetUs));
    TEST_ASSERT_FALSE(safe(slot - kRetuneLeadUs - kOledStepBudgetUs + 1));
    run(slot - kRetuneLeadUs - kOledStepBudgetUs + 1);
    const auto beforeSlot = Wire.writes;
    unsigned sent = 0;
    for (; now < slot + 2 * kStepUs; now += 1000) { loopAt(client, now); sent += client.radio.count(HardwareCall::START_TX); }
    TEST_ASSERT_EQUAL_UINT(1, sent);
    run(slot + airAtSf(client.radio.txLength, 7));
    TEST_ASSERT_FALSE(safe(now));
    TEST_ASSERT_EQUAL_UINT(beforeSlot, Wire.writes);
    client.radio.signal(radio_irq::txDone);
    loopAt(client, now);
    client.radio.signal(0, false);
    screen.read();
    TEST_ASSERT_TRUE(safe(now));

    // The Gateway is off. The receiver stays on in each window in which a Beacon could come.
    for (const unsigned frame : {2u, 3u, 4u, 5u, 6u}) {
        const uint64_t grid = frame * uint64_t(v10::kFrameUs), at = kLast + grid;
        const auto late = beaconToleranceUs(grid) + airAtSf(kRadioPacketLimit, kControlSf);
        run(at);
        const auto writes = Wire.writes;
        TEST_ASSERT_FALSE(safe(at + late - 1));
        TEST_ASSERT_TRUE(safe(at + late));
        run(at + late);
        TEST_ASSERT_EQUAL_UINT(writes, Wire.writes);
    }
    TEST_ASSERT_TRUE(screen.search(1));
    unsigned page = screen.page(), turns = 0;
    uint64_t turnedAt = 0;
    TEST_ASSERT_NOT_EQUAL(0, page);
    const auto titles = screen.titles;
    // Silence of 60 s restarts the radio, so stop before.
    for (const uint64_t end = kLast + 59000000; now < end; now += kStepUs) {
        loopAt(client, now);
        TEST_ASSERT_EQUAL_UINT(0, client.radio.count(HardwareCall::STANDBY));
        TEST_ASSERT_EQUAL_UINT(0, client.radio.count(HardwareCall::START_TX));
        if (!screen.read() || screen.page() == page) continue;
        TEST_ASSERT_EQUAL_UINT(page % 3 + 1, screen.page());
        if (turns) TEST_ASSERT_TRUE_MESSAGE(now - turnedAt >= 5000000, "A page stayed for less than 5 s");
        page = screen.page();
        turnedAt = now;
        ++turns;
        TEST_ASSERT_TRUE(screen.search(1));
    }
    TEST_ASSERT_GREATER_OR_EQUAL_UINT(2, turns);
    TEST_ASSERT_EQUAL_UINT(titles + turns, screen.titles);
    TEST_ASSERT_NULL(client.panel.error());
}

// The bus fails while the Client searches. The display starts again by itself and keeps its supply on (ERR-037).
void display_starts_again_after_a_bus_error_during_the_search() {
    Device client(true);
    client.nvs.provision(role(DeviceRole::CLIENT, 2));
    client.runtime.setup();
    Wire.failure = 2;
    uint64_t now = 0;
    for (; now < 400000; now += 3000) loopAt(client, now);
    TEST_ASSERT_EQUAL_STRING("i2c_transfer", client.panel.error());
    const auto writes = Wire.writes;
    const auto gpioCalls = hostOledGpio().calls;
    for (; now < 2000000; now += 3000) loopAt(client, now);
    TEST_ASSERT_EQUAL_UINT(writes, Wire.writes);
    Wire.failure = 0;
    for (; now < 2700000; now += 3000) loopAt(client, now);
    TEST_ASSERT_NULL(client.panel.error());
    TEST_ASSERT_TRUE(client.panel.ready());
    // Only the reset line moves: low, then high. The supply pin has other users.
    TEST_ASSERT_EQUAL_INT(gpioCalls + 2, hostOledGpio().calls);
    TEST_ASSERT_EQUAL_INT(RST_OLED, hostOledGpio().pins[gpioCalls]);
    TEST_ASSERT_EQUAL_INT(RST_OLED, hostOledGpio().pins[gpioCalls + 1]);
}

// A display step over 10 ms stops the display. The console answers and the next step waits for the retry.
void display_step_over_its_budget_stops_the_display() {
    for (const uint32_t over : {0u, 1u}) {
        Serial.reset();
        Wire = HostWire{};
        host_clock::set(0);
        Device device(true);
        device.runtime.setup();
        for (const uint64_t at : {100000u, 110000u, 111000u}) loopAt(device, at);
        TEST_ASSERT_EQUAL_UINT(0, Wire.writes);
        Wire.elapsedUs = kOledStepBudgetUs + over;
        loopAt(device, 112000);
        TEST_ASSERT_EQUAL_UINT(1, Wire.writes);
        if (!over) {
            TEST_ASSERT_NULL(device.panel.error());
            continue;
        }
        TEST_ASSERT_EQUAL_STRING("service_budget_overrun", device.panel.error());
        for (unsigned i = 0; i < 400; ++i) {
            if (i == 150) device.type("status\n");  // The log queue has room again.
            loopAt(device, 160000 + i * 1000);
        }
        TEST_ASSERT_EQUAL_UINT(1, Wire.writes);
        TEST_ASSERT_TRUE(device.logged("worst_step_us=10001"));
        TEST_ASSERT_TRUE(device.logged("mode=PROVISIONING"));
    }
}

// A slow display does not cost the next Beacon. After a Beacon without a normal end the Gateway opens no receive
// slot (ERR-035) and the display goes on (ERR-037). A failed start restarts the radio after 3 s. The session and
// the calendar stay (ERR-261).
void gateway_keeps_its_beacons_and_its_display_apart() {
    namespace v10 = beacon_frame::v10;
    enum { SLOW_DISPLAY, FAILED_START, LATE_END };
    for (const int fault : {SLOW_DISPLAY, FAILED_START, LATE_END}) {
        Serial.reset();
        Wire = HostWire{};
        host_clock::set(0);
        Device gateway(true);
        gateway.nvs.provision(role(DeviceRole::GATEWAY, 1), 3);
        gateway.runtime.setup();
        if (fault == FAILED_START) gateway.radio.startTxCode = radio_status::unknown;
        uint64_t now = 0;
        unsigned receives = 0;
        const auto run = [&](uint64_t end, bool toBeacon) {
            for (; now < end; now += 2000) {
                loopAt(gateway, now);
                receives += gateway.radio.count(HardwareCall::START_RX);
                if (toBeacon && gateway.radio.count(HardwareCall::START_TX)) return now;
            }
            TEST_ASSERT_FALSE_MESSAGE(toBeacon, "No Beacon");
            return now;
        };
        const auto first = run(3 * uint64_t(v10::kFrameUs), true);
        TEST_ASSERT_TRUE(gateway.panel.ready());
        const uint32_t session = get32(gateway.radio.txBytes + 12), frame = get32(gateway.radio.txBytes + 16);
        v10::Beacon beacon;
        TEST_ASSERT_TRUE(v10::decode(gateway.radio.txBytes + kHeaderSize, gateway.radio.txBytes[26], beacon));
        const auto writes = Wire.writes;
        receives = 0;
        gateway.radio.startTxCode = 0;
        if (fault != FAILED_START) {
            run(first + v10::beaconAir(beacon) + (fault == LATE_END ? 500000 : 0), false);
            gateway.radio.signal(radio_irq::txDone);
            gateway.radio.irqTimeValid = true;
            gateway.radio.irqTimeUs = now;
            loopAt(gateway, now);
            receives += gateway.radio.count(HardwareCall::START_RX);
            gateway.radio.signal(0, false);
            if (fault == SLOW_DISPLAY) Wire.elapsedUs = kOledStepBudgetUs + 1;
        }
        run(first + kRadioFaultUs - 100000, false);
        TEST_ASSERT_EQUAL(fault == SLOW_DISPLAY, receives > 0);
        if (fault != SLOW_DISPLAY) TEST_ASSERT_GREATER_THAN_UINT(writes, Wire.writes);
        const uint64_t due = first + beacon.frames * uint64_t(v10::kFrameUs);
        TEST_ASSERT_UINT64_WITHIN(20000, due, run(due + 20000, true));
        TEST_ASSERT_EQUAL_UINT32(session, get32(gateway.radio.txBytes + 12));
        TEST_ASSERT_EQUAL_UINT32(frame + beacon.frames, get32(gateway.radio.txBytes + 16));
        TEST_ASSERT_EQUAL_UINT32(fault == FAILED_START, gateway.runtime.radioSupervisor().restarts());
        TEST_ASSERT_GREATER_THAN_UINT(writes, Wire.writes);
        TEST_ASSERT_EQUAL(fault == SLOW_DISPLAY, gateway.logged("service_budget_overrun"));
    }
}

// The record passes its own checks, but a frame of the network has no room for a sample (R33).
void network_that_cannot_carry_a_sample_keeps_the_radio_off() {
    for (const auto value : {DeviceRole::GATEWAY, DeviceRole::CLIENT}) {
        for (const uint8_t ceiling : {uint8_t(kRecordHeaderBytes - 1), uint8_t(kRecordHeaderBytes + 1)}) {
            Serial.reset();
            Device device;
            auto c = role(value, value == DeviceRole::GATEWAY ? 1 : 2);
            c.payloadCeiling = ceiling;
            TEST_ASSERT_NULL(validateConfig(c));
            device.nvs.provision(c);
            device.runtime.setup();
            device.loops(60);
            const bool refused = ceiling < kRecordHeaderBytes;
            TEST_ASSERT_EQUAL_UINT(refused ? 0 : 1, device.radio.count(HardwareCall::BEGIN));
            TEST_ASSERT_EQUAL(refused, device.logged("record_payload_ceiling"));
            TEST_ASSERT_EQUAL(refused, device.logged("mode=PROVISIONING"));
        }
    }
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
    RUN_TEST(the_default_ram_queue_keeps_the_latest_value);
    RUN_TEST(client_submission_uses_attached_durable_queue);
    RUN_TEST(record_numbers_count_samples_not_submit_calls);
    RUN_TEST(a_refused_sample_waits_and_a_lost_one_is_reported);
    RUN_TEST(the_sampler_holds_a_sample_that_the_full_queue_refused);
    RUN_TEST(a_dead_flash_does_not_silence_the_sampler);
    RUN_TEST(a_held_sample_does_not_hold_up_the_end_of_delivery);
    RUN_TEST(a_damaged_queue_store_stops_only_a_client);
    RUN_TEST(factory_delivery_on_drains_before_disabling);
    RUN_TEST(console_probe_fits_the_configured_application_ceiling);
    RUN_TEST(empty_queue_mode_switch_survives_restart);
    RUN_TEST(gateway_default_mode_deduplicates_record_metadata);
    RUN_TEST(flash_queue_accepts_records_while_the_radio_is_down);
    RUN_TEST(duplicate_sink_record_is_acknowledged_without_a_second_application_event);
    RUN_TEST(provisioning_without_a_role_keeps_the_radio_off_and_starts_the_display);
    RUN_TEST(status_reports_release_wire_profile_watchdog_and_policy);
    RUN_TEST(client_boot_status_reports_the_sf_policy);
    RUN_TEST(loop_watchdog_starts_after_setup_even_when_the_radio_fails);
    RUN_TEST(provisioned_settings_reach_the_radio_schedule_and_report);
    RUN_TEST(legacy_frequency_mismatch_starts_the_radio_and_leaves_the_client_silent);
    RUN_TEST(bound_credentials_run_only_with_the_generation_profile);
    RUN_TEST(schema_1_and_2_records_keep_the_radio_off_until_reprovisioned);
    RUN_TEST(a_refused_record_gives_its_own_reason_in_the_rf_profile_line);
    RUN_TEST(duty_cycle_profile_defers_the_first_beacon_after_a_reset);
    RUN_TEST(a_row_of_failed_retunes_gives_one_log_line);
    RUN_TEST(radio_supervisor_waits_for_the_observed_beacon_pace);
    RUN_TEST(radio_supervisor_tolerates_single_long_gaps_and_caps_the_pace);
    RUN_TEST(deferred_store_counts_a_record_once_and_polls_for_it_again);
    RUN_TEST(repeat_of_an_accepted_record_is_not_a_stored_record);
    RUN_TEST(invalid_or_newer_records_fail_closed);
    RUN_TEST(client_workload_and_payload_ceiling_follow_the_record);
    RUN_TEST(config_save_in_provisioning_verifies_and_waits_for_reboot);
    RUN_TEST(running_node_refuses_config_save_and_registry_overflow);
    RUN_TEST(status_during_gateway_startup_includes_health);
    RUN_TEST(help_prints_every_command_and_drops_no_line);
    RUN_TEST(serial_input_is_bounded_per_loop_and_spans_loops);
    RUN_TEST(reboot_stops_the_radio_then_restarts_after_the_settle_time);
    RUN_TEST(gateway_display_stays_off_the_bus_during_beacon_and_data);
    RUN_TEST(client_shows_its_first_page_before_it_listens);
    RUN_TEST(client_ack_page_drops_feedback_from_an_old_gateway_session);
    RUN_TEST(gateway_ack_page_starts_empty_after_session_rollover);
    RUN_TEST(client_data_page_reports_unknown_when_pending_ack_expires);
    RUN_TEST(client_display_keeps_out_of_its_radio_windows_and_goes_on_in_search);
    RUN_TEST(display_starts_again_after_a_bus_error_during_the_search);
    RUN_TEST(display_step_over_its_budget_stops_the_display);
    RUN_TEST(gateway_keeps_its_beacons_and_its_display_apart);
    RUN_TEST(network_that_cannot_carry_a_sample_keeps_the_radio_off);
    return UNITY_END();
}
