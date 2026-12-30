// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
// Restart and fault recovery: the persisted reset history and its backoff,
// crash-consistent writes under injected storage faults, bounded radio
// restarts, the runtime hooks and the timer wrap points.
#include <Arduino.h>
#include <unity.h>
#include <esp_system.h>
#include <cstring>
#include <memory>
#include <string>
#include "app/firmware_runtime.h"
#include "../support/fake_radio_hardware.h"
#include "../support/fault_storage.h"
#include "../support/link_pair.h"

namespace adaptive_lora {
struct FirmwareRuntimeTestAccess {
    static const MulticlientLink& link(const FirmwareRuntime& runtime) { return *runtime.link_; }
};
}  // namespace adaptive_lora

using namespace adaptive_lora;
using namespace adaptive_lora::multiclient;
using namespace adaptive_lora::test;

namespace {
constexpr int kPowerOn = 1, kSoftware = 3, kPanic = 4, kTaskWdt = 6, kBrownout = 9;

// ---------------------------------------------------------------- history

void reset_reasons_are_classified() {
    TEST_ASSERT_EQUAL_INT(int(ResetClass::POWER_ON), int(classifyReset(kPowerOn)));
    TEST_ASSERT_EQUAL_INT(int(ResetClass::POWER_ON), int(classifyReset(2)));
    TEST_ASSERT_EQUAL_INT(int(ResetClass::SOFTWARE), int(classifyReset(kSoftware)));
    TEST_ASSERT_EQUAL_INT(int(ResetClass::PANIC), int(classifyReset(kPanic)));
    for (int wdt : {5, 6, 7}) TEST_ASSERT_EQUAL_INT(int(ResetClass::WATCHDOG), int(classifyReset(wdt)));
    TEST_ASSERT_EQUAL_INT(int(ResetClass::BROWNOUT), int(classifyReset(kBrownout)));
    TEST_ASSERT_EQUAL_INT(int(ResetClass::BROWNOUT), int(classifyReset(14)));
    TEST_ASSERT_EQUAL_INT(int(ResetClass::OTHER), int(classifyReset(0)));
    TEST_ASSERT_EQUAL_INT(int(ResetClass::OTHER), int(classifyReset(99)));
    TEST_ASSERT_TRUE(abnormalReset(ResetClass::BROWNOUT));
    TEST_ASSERT_FALSE(abnormalReset(ResetClass::POWER_ON));
    TEST_ASSERT_FALSE(abnormalReset(ResetClass::SOFTWARE));
}

void hold_doubles_from_the_third_abnormal_reset_and_is_capped() {
    TEST_ASSERT_EQUAL_UINT64(0, restartHoldUs(0));
    TEST_ASSERT_EQUAL_UINT64(0, restartHoldUs(2));
    TEST_ASSERT_EQUAL_UINT64(30000000, restartHoldUs(3));
    TEST_ASSERT_EQUAL_UINT64(60000000, restartHoldUs(4));
    TEST_ASSERT_EQUAL_UINT64(480000000, restartHoldUs(7));
    TEST_ASSERT_EQUAL_UINT64(kRestartHoldMaxUs, restartHoldUs(8));
    TEST_ASSERT_EQUAL_UINT64(kRestartHoldMaxUs, restartHoldUs(UINT16_MAX));
}

unsigned bootWith(FaultStorage& storage, int reason, uint64_t now = 0, RestartGuard* out = nullptr) {
    RestartGuard guard(&storage);
    guard.boot(reason, now);
    if (out) *out = guard;
    return guard.history().consecutive;
}

void repeated_abnormal_resets_build_a_persisted_backoff() {
    FaultStorage storage;
    TEST_ASSERT_EQUAL_UINT(1, bootWith(storage, kTaskWdt));
    TEST_ASSERT_EQUAL_UINT(2, bootWith(storage, kBrownout));
    RestartGuard third(&storage);
    third.boot(kPanic, 1000);
    TEST_ASSERT_EQUAL_UINT(3, third.history().consecutive);
    TEST_ASSERT_TRUE(third.holding(1000 + 29999999));
    TEST_ASSERT_FALSE(third.holding(1000 + 30000000));
    TEST_ASSERT_EQUAL_UINT32(1, third.history().watchdogs);
    TEST_ASSERT_EQUAL_UINT32(1, third.history().brownouts);
    TEST_ASSERT_EQUAL_UINT32(1, third.history().panics);
    TEST_ASSERT_EQUAL_UINT32(3, third.history().writes);
    // A power-on or software reset neither holds nor writes; the count stays.
    const unsigned writes = storage.writes;
    RestartGuard clean(&storage);
    clean.boot(kPowerOn, 0);
    TEST_ASSERT_FALSE(clean.holding(0));
    TEST_ASSERT_EQUAL_UINT(3, clean.history().consecutive);
    clean.boot(kSoftware, 0);
    TEST_ASSERT_EQUAL_UINT(writes, storage.writes);
}

void stable_run_clears_the_count_once_inside_a_write_window() {
    FaultStorage storage;
    for (int i = 0; i < 4; ++i) bootWith(storage, kTaskWdt);
    RestartGuard guard(&storage);
    guard.boot(kPowerOn, 0);
    TEST_ASSERT_EQUAL_UINT(4, guard.history().consecutive);
    const unsigned writes = storage.writes;
    guard.service(0, true, true);
    guard.service(kRestartStableUs - 1, true, true);
    TEST_ASSERT_EQUAL_UINT(4, guard.history().consecutive);
    guard.service(kRestartStableUs, true, false);  // No safe window yet.
    TEST_ASSERT_EQUAL_UINT(writes, storage.writes);
    guard.service(kRestartStableUs + 1, true, true);
    TEST_ASSERT_EQUAL_UINT(0, guard.history().consecutive);
    TEST_ASSERT_EQUAL_UINT(writes + 1, storage.writes);
    guard.service(2 * kRestartStableUs, true, true);
    TEST_ASSERT_EQUAL_UINT(writes + 1, storage.writes);  // One clear per boot.
    TEST_ASSERT_EQUAL_UINT(0, bootWith(storage, kPowerOn));
    // A radio that stops restarts the stable clock.
    for (int i = 0; i < 2; ++i) bootWith(storage, kTaskWdt);
    RestartGuard flapping(&storage);
    flapping.boot(kPowerOn, 0);
    flapping.service(0, true, true);
    flapping.service(kRestartStableUs / 2, false, true);
    flapping.service(kRestartStableUs / 2 + 1, true, true);
    flapping.service(kRestartStableUs + 2, true, true);
    TEST_ASSERT_EQUAL_UINT(2, flapping.history().consecutive);
}

void interrupted_or_corrupt_writes_keep_the_previous_history() {
    const WriteFault faults[] = {WriteFault::TORN, WriteFault::CORRUPT, WriteFault::LOST, WriteFault::FAIL_OPEN};
    for (const auto fault : faults) {
        FaultStorage storage;
        bootWith(storage, kTaskWdt);
        bootWith(storage, kTaskWdt);  // Both copies now exist: h0 (1) and h1 (2).
        storage.nextFault = fault;
        RestartGuard failed(&storage);
        failed.boot(kTaskWdt, 0);
        TEST_ASSERT_NOT_NULL(failed.error());
        TEST_ASSERT_EQUAL_UINT(3, failed.history().consecutive);  // This boot still backs off.
        TEST_ASSERT_TRUE(failed.holding(0));
        RestartGuard next(&storage);
        next.boot(kPowerOn, 0);
        TEST_ASSERT_EQUAL_UINT_MESSAGE(2, next.history().consecutive, "The previous copy was lost");
        RestartGuard after(&storage);
        after.boot(kTaskWdt, 0);
        TEST_ASSERT_EQUAL_UINT(3, after.history().consecutive);
        TEST_ASSERT_NULL(after.error());  // The damaged slot was rewritten.
    }
}

void unreadable_or_corrupt_history_never_blocks_the_start() {
    FaultStorage storage;
    storage.unreadable = true;
    RestartGuard guard(&storage);
    guard.boot(kTaskWdt, 0);
    TEST_ASSERT_FALSE(guard.holding(0));
    TEST_ASSERT_NOT_NULL(guard.error());
    FaultStorage garbage;
    garbage.entries["alora_rst/h0"] = std::vector<uint8_t>(kRestartRecordBytes, 0xFF);
    garbage.entries["alora_rst/h1"] = std::vector<uint8_t>(3, 0x00);
    RestartGuard fresh(&garbage);
    fresh.boot(kPowerOn, 0);
    TEST_ASSERT_EQUAL_UINT(0, fresh.history().consecutive);
    TEST_ASSERT_EQUAL_STRING("history_copy_invalid", fresh.error());
    RestartGuard none(nullptr);
    none.boot(kTaskWdt, 0);
    TEST_ASSERT_EQUAL_UINT(1, none.history().consecutive);
}

void newest_copy_wins_across_the_sequence_wrap() {
    FaultStorage storage;
    RestartHistory older, newer;
    older.sequence = UINT32_MAX;
    older.consecutive = 7;
    newer.sequence = 0;  // Written after UINT32_MAX.
    newer.consecutive = 1;
    uint8_t a[kRestartRecordBytes], b[kRestartRecordBytes];
    TEST_ASSERT_TRUE(encodeRestartRecord(older, a, sizeof(a)));
    TEST_ASSERT_TRUE(encodeRestartRecord(newer, b, sizeof(b)));
    storage.entries["alora_rst/h0"].assign(a, a + sizeof(a));
    storage.entries["alora_rst/h1"].assign(b, b + sizeof(b));
    RestartGuard guard(&storage);
    guard.boot(kPowerOn, 0);
    TEST_ASSERT_EQUAL_UINT(1, guard.history().consecutive);
    RestartHistory decoded;
    b[36] ^= 1;
    TEST_ASSERT_FALSE(decodeRestartRecord(b, sizeof(b), decoded));
}

// Model-based: random resets and write faults against a model of what the
// flash must hold. A failed write never loses more than its own update.
void restart_history_matches_its_model_under_random_faults() {
    for (uint32_t seed = 1; seed <= 20; ++seed) {
        soak::Rng rng(seed);
        FaultStorage storage;
        uint16_t persisted = 0;
        for (unsigned step = 0; step < 300; ++step) {
            const int reasons[] = {kPowerOn, kSoftware, kPanic, kTaskWdt, kBrownout, 0};
            const int reason = reasons[rng.below(6)];
            const WriteFault faults[] = {WriteFault::NONE, WriteFault::NONE, WriteFault::NONE, WriteFault::TORN,
                                         WriteFault::CORRUPT, WriteFault::LOST, WriteFault::FAIL_OPEN};
            const WriteFault fault = faults[rng.below(7)];
            storage.nextFault = fault;
            RestartGuard guard(&storage);
            guard.boot(reason, 0);
            const bool abnormal = abnormalReset(classifyReset(reason));
            const uint16_t expected = abnormal ? uint16_t(persisted + 1) : persisted;
            TEST_ASSERT_EQUAL_UINT16(expected, guard.history().consecutive);
            TEST_ASSERT_EQUAL_UINT64(abnormal ? restartHoldUs(expected) : 0, guard.holdUs());
            if (abnormal && fault == WriteFault::NONE) persisted = expected;
            if (!abnormal) storage.nextFault = WriteFault::NONE;
            if (rng.perMille(150)) {
                storage.nextFault = faults[rng.below(7)];
                const bool ok = storage.nextFault == WriteFault::NONE;
                guard.service(0, true, true);
                guard.service(kRestartStableUs, true, true);
                if (ok && expected) persisted = 0;
                storage.nextFault = WriteFault::NONE;
            }
        }
    }
}

// ---------------------------------------------------------------- radio policy

void radio_restarts_are_bounded_then_degraded() {
    RadioSupervisor s;
    uint64_t t = 0;
    TEST_ASSERT_FALSE(s.review(t, false, false));
    TEST_ASSERT_FALSE(s.review(t + kRadioFaultUs - 1, false, false));
    t += kRadioFaultUs;
    TEST_ASSERT_TRUE(s.review(t, false, false));
    s.restarted(t, false);
    TEST_ASSERT_EQUAL_INT(int(RadioHealth::RECOVERING), int(s.health()));
    TEST_ASSERT_FALSE(s.review(t + 999999, false, false));
    t += 1000000;
    TEST_ASSERT_TRUE(s.review(t, false, false));
    s.restarted(t, false);
    TEST_ASSERT_FALSE(s.review(t + 3999999, false, false));
    t += 4000000;
    TEST_ASSERT_TRUE(s.review(t, false, false));
    s.restarted(t, false);
    TEST_ASSERT_EQUAL_INT(int(RadioHealth::DEGRADED), int(s.health()));
    TEST_ASSERT_FALSE(s.review(t + kRadioProbeUs - 1, false, false));
    t += kRadioProbeUs;
    TEST_ASSERT_TRUE(s.review(t, false, false));  // One slow probe.
    s.restarted(t, true);
    TEST_ASSERT_EQUAL_INT(int(RadioHealth::DEGRADED), int(s.health()));
    TEST_ASSERT_FALSE(s.review(t + 1, true, false));
    TEST_ASSERT_FALSE(s.review(t + 1 + kRadioStableUs, true, false));
    TEST_ASSERT_EQUAL_INT(int(RadioHealth::OK), int(s.health()));
    TEST_ASSERT_EQUAL_UINT8(0, s.attempts());
    TEST_ASSERT_EQUAL_UINT32(4, s.restarts());
    TEST_ASSERT_EQUAL_UINT32(3, s.failedRestarts());
}

// ERR-283. A radio that looks healthy between two failed transmissions keeps its attempts until one completes.
void an_unproven_transmitter_keeps_its_attempts() {
    RadioSupervisor s;
    uint64_t t = 0;
    for (unsigned attempt = 1; attempt <= kRadioRestartLimit; ++attempt) {
        TEST_ASSERT_FALSE(s.review(t, false, false, attempt > 1));
        t += kRadioFaultUs + 4000000;
        TEST_ASSERT_TRUE(s.review(t, false, false, attempt > 1));
        s.restarted(t, true);
        TEST_ASSERT_EQUAL_UINT8(attempt, s.attempts());
        for (unsigned i = 0; i < 4; ++i) TEST_ASSERT_FALSE(s.review(t += kRadioStableUs, true, false, true));
        TEST_ASSERT_TRUE(s.health() != RadioHealth::OK);
    }
    TEST_ASSERT_EQUAL_INT(int(RadioHealth::DEGRADED), int(s.health()));
    TEST_ASSERT_FALSE(s.review(t + 1, true, false, false));
    TEST_ASSERT_EQUAL_INT(int(RadioHealth::OK), int(s.health()));
    TEST_ASSERT_EQUAL_UINT8(0, s.attempts());
}

// A recovery ends with one healthy minute in a row. Healthy times with a fault between them do not add up.
void a_fault_begins_the_healthy_minute_again() {
    RadioSupervisor s;
    uint64_t t = 0;
    TEST_ASSERT_FALSE(s.review(t, false, false));
    TEST_ASSERT_TRUE(s.review(t += kRadioFaultUs, false, false));
    s.restarted(t, true);
    TEST_ASSERT_FALSE(s.review(t += 1000000, true, false));
    TEST_ASSERT_FALSE(s.review(t += kRadioStableUs - 1, true, false));
    TEST_ASSERT_FALSE(s.review(t += 1000000, false, false));  // Shorter than a fault that needs a restart.
    TEST_ASSERT_FALSE(s.review(t += 1000000, true, false));
    TEST_ASSERT_FALSE(s.review(t += kRadioStableUs - 1, true, false));
    TEST_ASSERT_EQUAL_INT(int(RadioHealth::RECOVERING), int(s.health()));
    TEST_ASSERT_EQUAL_UINT8(1, s.attempts());
    TEST_ASSERT_FALSE(s.review(t += 1, true, false));
    TEST_ASSERT_EQUAL_INT(int(RadioHealth::OK), int(s.health()));
}

void radio_attempts_per_day_stay_bounded() {
    RadioSupervisor s;
    unsigned restarts = 0;
    for (uint64_t t = 0; t < 24ull * 3600 * 1000000; t += 100000) {
        if (s.review(t, false, false)) { s.restarted(t, false); ++restarts; }
    }
    // Three quick attempts, then one probe per 300 s.
    TEST_ASSERT_TRUE(restarts <= 3 + 24 * 3600 / 300 + 1);
}

void silent_link_earns_a_restart_per_episode_and_hour() {
    RadioSupervisor s;
    TEST_ASSERT_TRUE(s.review(0, true, true));
    s.restarted(0, true);
    for (uint64_t t = 1000000; t < kSilentRepeatUs; t += 1000000) TEST_ASSERT_FALSE(s.review(t, true, true));
    TEST_ASSERT_EQUAL_INT(int(RadioHealth::OK), int(s.health()));
    TEST_ASSERT_EQUAL_UINT32(1, s.stallRestarts());
    TEST_ASSERT_FALSE(s.review(kSilentRepeatUs - 1000000, true, false));  // The peer came back.
    TEST_ASSERT_TRUE(s.review(kSilentRepeatUs - 500000, true, true));    // A new episode.
}

// A receiver can stop after the first restart, while the other side is still silent (ERR-261, ERR-262).
void the_restart_repeats_in_a_long_silence() {
    TEST_ASSERT_EQUAL_UINT64(600000000, kSilentRepeatUs);  // ERR-262
    RadioSupervisor s;
    unsigned restarts = 0;
    for (uint64_t t = 0; t <= 5 * kSilentRepeatUs; t += 1000000)
        if (s.review(t, true, true)) { s.restarted(t, true); ++restarts; }
    TEST_ASSERT_EQUAL_UINT(6, restarts);
    TEST_ASSERT_EQUAL_UINT32(6, s.stallRestarts());
    TEST_ASSERT_EQUAL_INT(int(RadioHealth::OK), int(s.health()));
}

// ---------------------------------------------------------------- runtime

struct ProvisionedNvs final : ConfigStorage {
    uint8_t role[kConfigBlobSize]{};
    std::unique_ptr<soak::Credentials> credentials;
    bool credentialSession = false;
    unsigned roleWrites = 0;
    explicit ProvisionedNvs(const DeviceConfig& c) {
        TEST_ASSERT_TRUE(encodeConfig(c, role, sizeof(role)));
        credentials.reset(new soak::Credentials(c, 8));
    }
    bool begin(const char* name, bool readOnly) override {
        credentialSession = !std::strcmp(name, "alora_sec") || !std::strcmp(name, "alora_ses");
        if (credentialSession) return credentials->begin(name, readOnly);
        return !std::strcmp(name, "alora_v7cfg");
    }
    size_t getBytesLength(const char* key) override {
        return credentialSession ? credentials->getBytesLength(key) : sizeof(role);
    }
    size_t getBytes(const char* key, void* out, size_t capacity) override {
        if (credentialSession) return credentials->getBytes(key, out, capacity);
        if (capacity < sizeof(role)) return 0;
        std::memcpy(out, role, sizeof(role));
        return sizeof(role);
    }
    size_t putBytes(const char* key, const void* bytes, size_t length) override {
        if (credentialSession) return credentials->putBytes(key, bytes, length);  // Only alora_ses accepts.
        ++roleWrites;
        return 0;
    }
    void end() override { if (credentialSession) credentials->end(); credentialSession = false; }
};

DeviceConfig client() {
    DeviceConfig c;
    c.role = DeviceRole::CLIENT;
    c.nodeId = 2;
    c.workload = Workload::APPLICATION;
    c.site = attenuatedSite();  // A record needs a regional RF profile (iteration 054).
    return c;
}

struct Board {
    ProvisionedNvs nvs{client()};
    FakeRadioHardware radio;
    FirmwareRuntime runtime;
    explicit Board(FaultStorage* history) : runtime(nvs, radio, nullptr, nullptr, nullptr, soak::soakEntropy, history) {}
    bool logged(const char* token) const { return Serial.output.find(token) != std::string::npos; }
    void runTo(uint64_t end, uint64_t step = 2000) {
        for (uint64_t t = host_clock::value(); t < end; t += step) {
            host_clock::set(t);
            runtime.loop();
        }
    }
    void type(const char* text) { TEST_ASSERT_TRUE(Serial.inject(text, std::strlen(text))); }
};

void third_watchdog_reset_holds_the_radio_and_keeps_the_console() {
    FaultStorage history;
    hostReset().reason = kTaskWdt;
    for (int i = 0; i < 2; ++i) {
        Board board(&history);
        board.runtime.setup();
        TEST_ASSERT_EQUAL_UINT(1, board.radio.count(HardwareCall::BEGIN));
    }
    Serial.reset();
    loopWatchdogEnables() = loopWatchdogDisables() = 0;
    host_clock::set(0);
    Board board(&history);
    board.runtime.setup();
    TEST_ASSERT_EQUAL_UINT(0, board.radio.count(HardwareCall::BEGIN));
    TEST_ASSERT_EQUAL_INT(int(NodeState::RESTART_HOLD), int(board.runtime.nodeState()));
    board.runTo(200000);
    TEST_ASSERT_TRUE(board.logged("event=RESTART_HOLD"));
    TEST_ASSERT_TRUE(board.logged("mode=RESTART_HOLD"));
    TEST_ASSERT_TRUE(board.logged("event=HEALTH,state=RESTART_HOLD,reset=watchdog,abnormal_streak=3"));
    TEST_ASSERT_TRUE(board.logged("hold_ms=30000"));
    Serial.output.clear();
    board.type("config save\n");
    board.runTo(400000);
    TEST_ASSERT_TRUE(board.logged("secure_config_install_offline"));
    TEST_ASSERT_EQUAL_UINT(0, board.nvs.roleWrites);
    board.runTo(kRestartHoldBaseUs - 2000, 100000);
    TEST_ASSERT_EQUAL_UINT(0, board.radio.count(HardwareCall::BEGIN));
    board.runTo(kRestartHoldBaseUs + 200000);
    TEST_ASSERT_EQUAL_UINT(1, board.radio.count(HardwareCall::BEGIN));
    TEST_ASSERT_EQUAL_UINT(kLoopWatchdog ? 1 : 0, loopWatchdogDisables());  // No 5 s trip during detection.
    TEST_ASSERT_EQUAL_UINT(kLoopWatchdog ? 2 : 0, loopWatchdogEnables());
    TEST_ASSERT_EQUAL_INT(int(NodeState::OK), int(board.runtime.nodeState()));
    TEST_ASSERT_TRUE(board.logged("radio_starting"));
    hostReset().reason = 7;
}

void power_on_boot_neither_holds_nor_writes() {
    FaultStorage history;
    hostReset().reason = kPowerOn;
    Board board(&history);
    board.runtime.setup();
    TEST_ASSERT_EQUAL_UINT(1, board.radio.count(HardwareCall::BEGIN));
    TEST_ASSERT_EQUAL_UINT(0, history.writes);
    hostReset().reason = 7;
}

// The write that clears the count can erase a flash sector, which takes up to 400 ms.
void history_write_waits_for_500_ms_without_a_radio_deadline() {
    namespace v10 = beacon_frame::v10;
    FaultStorage history;
    hostReset().reason = kTaskWdt;
    host_clock::set(0);
    Board board(&history);
    board.runtime.setup();
    TEST_ASSERT_EQUAL_UINT(1, history.writes);
    auto config = client();
    config.role = DeviceRole::GATEWAY;
    config.nodeId = 1;
    soak::Credentials credentials(config, 8);
    SecureLink gateway;
    TEST_ASSERT_NULL(gateway.load(credentials, config, soak::soakEntropy));
    const auto session = gateway.newBoot(0);
    v10::Beacon beacon;
    beacon.ceiling = 32;
    beacon.frames = v10::kMaxFrames;
    beacon.n = beacon.count[0] = 1;
    beacon.entries[0] = {1, 7, 32};  // Another Client.
    uint64_t at = 10000000;
    for (uint32_t frame = 1; at < kRestartStableUs; frame += v10::kMaxFrames, at += v10::kMaxFrames * uint64_t(v10::kFrameUs)) {
        board.runTo(at + v10::beaconAir(beacon), 10000);
        TEST_ASSERT_TRUE(gateway.sealSpan({session, frame}, beacon, board.radio.rxBytes, board.radio.packetLength));
        host_clock::set(at + v10::beaconAir(beacon));
        board.radio.signal(radio_irq::rxDone);
        board.radio.irqTimeValid = true;
        board.radio.irqTimeUs = host_clock::value();
        board.runtime.loop();
        board.radio.signal(0, false);
    }
    const auto& link = FirmwareRuntimeTestAccess::link(board.runtime);
    TEST_ASSERT_EQUAL_UINT32(session, link.telemetry().session);
    board.runTo(kRestartStableUs - 10000000, 10000);
    TEST_ASSERT_EQUAL_UINT(1, history.writes);
    // The loop comes back only when less than 500 ms are left, for two frames.
    unsigned tight = 0;
    uint64_t t = host_clock::value();
    for (const auto end = t + 25000000; t < end; t += 10000) {
        host_clock::set(t);
        if (link.safeToRefreshDisplay(t, 500000)) continue;
        tight += t > kRestartStableUs + 1000000 && link.safeToRefreshDisplay(t, 200000);
        board.runtime.loop();
    }
    TEST_ASSERT_GREATER_THAN_UINT(0, tight);
    TEST_ASSERT_EQUAL_UINT(1, history.writes);
    board.runTo(t + v10::kFrameUs, 10000);
    TEST_ASSERT_EQUAL_UINT(2, history.writes);
    hostReset().reason = 7;
}

void failed_radio_start_is_retried_a_bounded_number_of_times() {
    Board board(nullptr);
    board.radio.beginCode = -2;
    board.runtime.setup();
    TEST_ASSERT_EQUAL_UINT(1, board.radio.count(HardwareCall::BEGIN));
    board.runTo(30000000, 10000);
    TEST_ASSERT_EQUAL_UINT(4, board.radio.count(HardwareCall::BEGIN));  // Boot plus three restarts.
    TEST_ASSERT_EQUAL_INT(int(NodeState::RADIO_DEGRADED), int(board.runtime.nodeState()));
    Serial.output.clear();
    board.type("health\n");
    board.runTo(30500000, 10000);
    TEST_ASSERT_TRUE(board.logged("event=HEALTH,state=RADIO_DEGRADED"));
    TEST_ASSERT_TRUE(board.logged("radio=degraded,radio_restarts=3,radio_restart_failures=3"));
    board.runTo(300000000, 100000);
    TEST_ASSERT_EQUAL_UINT(4, board.radio.count(HardwareCall::BEGIN));
    board.radio.beginCode = 0;  // The radio answers at the next probe.
    board.runTo(320000000, 10000);
    TEST_ASSERT_EQUAL_UINT(5, board.radio.count(HardwareCall::BEGIN));
    TEST_ASSERT_TRUE(board.radio.count(HardwareCall::START_RX) > 0);
    board.runTo(390000000, 100000);
    TEST_ASSERT_EQUAL_INT(int(RadioHealth::OK), int(board.runtime.radioSupervisor().health()));
}

void radio_fault_while_running_restarts_the_radio() {
    Board board(nullptr);
    board.runtime.setup();
    board.runTo(1000000);
    TEST_ASSERT_TRUE(board.radio.count(HardwareCall::START_RX) > 0);
    board.radio.startRxCode = -705;  // The radio stops accepting RX after one CRC event.
    board.radio.signal(radio_irq::crcError, false, true);
    uint64_t t = host_clock::value();
    for (; t < 10000000 && board.radio.count(HardwareCall::BEGIN) < 2; t += 2000) {
        host_clock::set(t);
        board.runtime.loop();
    }
    TEST_ASSERT_EQUAL_UINT(2, board.radio.count(HardwareCall::BEGIN));
    TEST_ASSERT_TRUE(t >= 1000000 + kRadioFaultUs);  // Not before the fault lasted 3 s.
    board.radio.startRxCode = 0;
    board.runTo(t + 5000000);
    TEST_ASSERT_EQUAL_UINT(2, board.radio.count(HardwareCall::BEGIN));
    TEST_ASSERT_EQUAL_UINT32(1, board.runtime.radioSupervisor().restarts());
    TEST_ASSERT_EQUAL_INT(int(RadioHealth::RECOVERING), int(board.runtime.radioSupervisor().health()));
    board.runTo(80000000, 10000);
    TEST_ASSERT_EQUAL_INT(int(RadioHealth::OK), int(board.runtime.radioSupervisor().health()));
}

void health_line_fits_with_every_field_at_its_widest() {
    FaultStorage storage;
    RestartHistory h;
    h.sequence = 1;
    h.consecutive = UINT16_MAX;
    h.abnormal = h.watchdogs = h.panics = h.brownouts = h.writes = UINT32_MAX;
    h.lastReset = uint8_t(ResetClass::BROWNOUT);
    uint8_t bytes[kRestartRecordBytes];
    encodeRestartRecord(h, bytes, sizeof(bytes));
    storage.entries["alora_rst/h0"].assign(bytes, bytes + sizeof(bytes));
    storage.nextFault = WriteFault::LOST;
    RestartGuard guard(&storage);
    guard.boot(kBrownout, 0);
    HealthInputs in;
    in.holding = true;
    in.holdRemainingUs = kRestartHoldMaxUs;
    in.restart = &guard;
    in.radio = RadioHealth::RECOVERING;
    in.link.unreachableClients = kPopulationLimit;
    in.link.firstUnreachable = 65534;
    in.link.beaconMissedPeriods = in.link.beaconsUnprepared = UINT32_MAX;
    char line[2 * kLogLineBytes];
    TEST_ASSERT_TRUE(formatHealth(line, sizeof(line), in));
    // Supervisor counters are absent here; leave room for three ten-digit values.
    TEST_ASSERT_TRUE_MESSAGE(std::strlen(line) + 3 * 9 + 1 < kLogLineBytes, line);
    TEST_ASSERT_NOT_NULL(std::strstr(line, "history=history_write_failed"));
    MulticlientTelemetry t;
    t.rxPackets = t.authenticated = t.authDrops = t.lowerBoots = t.accepted = t.persisted = t.refused = UINT32_MAX;
    t.duplicates = t.recordDuplicates = t.worstSinkUs = UINT32_MAX;
    TEST_ASSERT_TRUE(formatDelivery(line, sizeof(line), t, true));
    TEST_ASSERT_TRUE(std::strlen(line) + 1 < kLogLineBytes);
    PayloadQueue q;
    TEST_ASSERT_TRUE(formatQueue(line, sizeof(line), q, UINT64_MAX));
    TEST_ASSERT_TRUE(std::strlen(line) + 1 + 9 * 14 < kLogLineBytes);
    char tiny[16];
    TEST_ASSERT_FALSE(formatHealth(tiny, sizeof(tiny), in));
}

// ---------------------------------------------------------------- wrap points

void deadline_comparison_is_wrap_safe() {
    TEST_ASSERT_TRUE(deadlineReached(5, UINT32_MAX - 10));
    TEST_ASSERT_FALSE(deadlineReached(UINT32_MAX - 10, 5));
    TEST_ASSERT_TRUE(deadlineReached(0, 0));
    TEST_ASSERT_FALSE(deadlineReached(UINT32_MAX, 0));
}

void reboot_settles_across_the_micros_wrap() {
    Board board(nullptr);
    host_clock::set(uint64_t(UINT32_MAX) - 50000);
    board.runtime.setup();
    board.type("reboot\n");
    const uint64_t start = host_clock::value();
    board.runTo(start + 40000, 1000);
    TEST_ASSERT_EQUAL_UINT(0, hostReset().calls);
    for (uint64_t t = start + 40000; t < start + 400000 && !hostReset().calls; t += 1000) {
        host_clock::set(t);
        board.runtime.loop();
    }
    TEST_ASSERT_EQUAL_UINT(1, hostReset().calls);  // The host stand-in does not stop the loop.
    TEST_ASSERT_TRUE(host_clock::value() > int64_t(UINT32_MAX));  // The deadline lay past the wrap.
}

struct Collect {
    unsigned count = 0;
    static SinkResult sink(void* c, const PayloadDelivery&) { ++static_cast<Collect*>(c)->count; return SinkResult::ACCEPTED; }
};

// The link keeps 64-bit time but hands 32-bit values to the radio. A
// delivery must work across the 32-bit and a far 64-bit boundary.
void link_delivers_across_clock_wrap_points() {
    for (const uint64_t start : {uint64_t(UINT32_MAX) - 20000000ull, (uint64_t(1) << 40) - 7000000ull}) {
        Collect app;
        host_clock::set(start);
        LinkPair net(1, Collect::sink, &app);
        net.now = start;
        for (int i = 0; i < 3; ++i) {
            const uint8_t sample[4] = {1, 2, 3, uint8_t(i)};
            TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(net.client().port->submit(sample, 4)));
            net.runUntil(net.now + 4 * uint64_t(kAdaptivePeriodUs));
            TEST_ASSERT_EQUAL_INT(int(PayloadResult::ACCEPTED), int(net.client().port->result()));
        }
        TEST_ASSERT_EQUAL_UINT(3, app.count);
    }
}
}  // namespace

void setUp() {
    Serial.reset();
    hostReset() = HostReset{};
    loopWatchdogEnables() = 0;
    loopWatchdogDisables() = 0;
    host_clock::set(0);
}
void tearDown() {}

int main() {
    UNITY_BEGIN();
    RUN_TEST(reset_reasons_are_classified);
    RUN_TEST(hold_doubles_from_the_third_abnormal_reset_and_is_capped);
    RUN_TEST(repeated_abnormal_resets_build_a_persisted_backoff);
    RUN_TEST(stable_run_clears_the_count_once_inside_a_write_window);
    RUN_TEST(interrupted_or_corrupt_writes_keep_the_previous_history);
    RUN_TEST(unreadable_or_corrupt_history_never_blocks_the_start);
    RUN_TEST(newest_copy_wins_across_the_sequence_wrap);
    RUN_TEST(restart_history_matches_its_model_under_random_faults);
    RUN_TEST(radio_restarts_are_bounded_then_degraded);
    RUN_TEST(an_unproven_transmitter_keeps_its_attempts);
    RUN_TEST(a_fault_begins_the_healthy_minute_again);
    RUN_TEST(radio_attempts_per_day_stay_bounded);
    RUN_TEST(silent_link_earns_a_restart_per_episode_and_hour);
    RUN_TEST(the_restart_repeats_in_a_long_silence);
    RUN_TEST(third_watchdog_reset_holds_the_radio_and_keeps_the_console);
    RUN_TEST(power_on_boot_neither_holds_nor_writes);
    RUN_TEST(history_write_waits_for_500_ms_without_a_radio_deadline);
    RUN_TEST(failed_radio_start_is_retried_a_bounded_number_of_times);
    RUN_TEST(radio_fault_while_running_restarts_the_radio);
    RUN_TEST(health_line_fits_with_every_field_at_its_widest);
    RUN_TEST(deadline_comparison_is_wrap_safe);
    RUN_TEST(reboot_settles_across_the_micros_wrap);
    RUN_TEST(link_delivers_across_clock_wrap_points);
    return UNITY_END();
}
