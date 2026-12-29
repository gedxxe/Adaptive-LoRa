// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#pragma once
#include <cstddef>
#include <cstdint>
#include "config_storage.h"

namespace adaptive_lora {
// Reset causes as the runtime reports them. classifyReset maps the ESP-IDF
// esp_reset_reason_t values; any other value is OTHER.
enum class ResetClass : uint8_t { POWER_ON, SOFTWARE, WATCHDOG, PANIC, BROWNOUT, OTHER };
ResetClass classifyReset(int espResetReason);
const char* resetClassName(ResetClass reset);
constexpr bool abnormalReset(ResetClass reset) {
    return reset == ResetClass::WATCHDOG || reset == ResetClass::PANIC ||
        reset == ResetClass::BROWNOUT || reset == ResetClass::OTHER;
}

// The persisted reset history. It lives in the default "nvs" partition, in
// namespace alora_rst, never in alora_nvs: losing it only removes the
// backoff, and the credentials partition stays free of runtime writes.
struct RestartHistory {
    uint32_t sequence = 0;     // Newer copy wins, compared in serial order.
    uint16_t consecutive = 0;  // Abnormal resets since the last stable run.
    uint32_t boots = 0;
    uint32_t abnormal = 0;
    uint32_t watchdogs = 0;
    uint32_t panics = 0;
    uint32_t brownouts = 0;
    uint32_t writes = 0;       // Successful history writes: the flash wear this record caused.
    uint8_t lastReset = 0;     // ResetClass of the last boot.
};

constexpr char kRestartNamespace[] = "alora_rst";
constexpr size_t kRestartRecordBytes = 40;
// Two abnormal resets in a row start without delay. The third waits 30 s
// before the radio starts, and each further one doubles the wait up to
// 15 min. Ten minutes of radio operation without a reset clears the count.
constexpr uint8_t kRestartFreeResets = 2;
constexpr uint64_t kRestartHoldBaseUs = 30000000;
constexpr uint64_t kRestartHoldMaxUs = 900000000;
constexpr uint64_t kRestartStableUs = 600000000;
// The quiet window a history write needs while the radio runs. NVS write
// time on the board is NOT MEASURED (ERR-008); 500 ms covers one sector
// erase of 400 ms, the data sheet's maximum, as for the delivery store.
constexpr uint32_t kHistoryWriteBudgetUs = 500000;

// Encodes and decodes one copy with its CRC-32. Exposed for tests.
bool encodeRestartRecord(const RestartHistory& history, uint8_t* bytes, size_t length);
bool decodeRestartRecord(const uint8_t* bytes, size_t length, RestartHistory& history);
uint64_t restartHoldUs(uint16_t consecutive);

// Crash-consistent reset history and the restart backoff. Two copies, keys
// h0 and h1, are written in turn, each read back. A write cut by power loss
// or a corrupt copy leaves the other copy, so the history only ever loses
// the last update. At most one write per boot and one per stable run.
class RestartGuard {
public:
    explicit RestartGuard(ConfigStorage* storage) : storage_(storage) {}
    // At boot, before the radio starts.
    void boot(int espResetReason, uint64_t now);
    bool holding(uint64_t now) const { return now < holdUntil_; }
    uint64_t holdUntil() const { return holdUntil_; }
    uint64_t holdUs() const { return holdUs_; }
    // Clears the count once the radio has run kRestartStableUs. writeWindow
    // says the loop can spend kHistoryWriteBudgetUs now without a radio deadline.
    void service(uint64_t now, bool radioRunning, bool writeWindow);
    const RestartHistory& history() const { return history_; }
    ResetClass lastReset() const { return reset_; }
    const char* error() const { return error_; }

private:
    void load();
    bool store();

    ConfigStorage* storage_;
    RestartHistory history_{};
    ResetClass reset_ = ResetClass::POWER_ON;
    uint8_t slot_ = 1;  // Key of the newest valid copy; the next write goes to the other.
    bool stableWritten_ = false;
    uint64_t holdUntil_ = 0;
    uint64_t holdUs_ = 0;
    uint64_t runningSince_ = 0;
    bool running_ = false;
    const char* error_ = nullptr;
};
}  // namespace adaptive_lora
