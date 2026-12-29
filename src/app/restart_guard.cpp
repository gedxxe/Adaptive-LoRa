// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#include "restart_guard.h"
#include <cstring>
#include "common/protocol/frame_codec.h"

namespace adaptive_lora {
namespace {
constexpr uint8_t kMagic[] = {'A', 'L', 'R', 'H'};
constexpr uint8_t kVersion = 1;
constexpr const char* kKeys[] = {"h0", "h1"};

uint32_t crc32(const uint8_t* bytes, size_t length) {
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < length; ++i) {
        crc ^= bytes[i];
        for (unsigned bit = 0; bit < 8; ++bit) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

template <typename T> void saturatingIncrement(T& value) {
    if (value != T(~T(0))) ++value;
}
}  // namespace

ResetClass classifyReset(int reason) {
    // ESP-IDF 5 esp_reset_reason_t: 0 unknown, 1 power-on, 2 external pin,
    // 3 software, 4 panic, 5 interrupt WDT, 6 task WDT, 7 other WDT,
    // 8 deep sleep, 9 brownout, 10 SDIO, 11 USB, 12 JTAG, 13 eFuse,
    // 14 power glitch, 15 CPU lockup.
    switch (reason) {
        case 1: case 2: return ResetClass::POWER_ON;
        case 3: case 8: case 11: case 12: return ResetClass::SOFTWARE;
        case 4: case 15: return ResetClass::PANIC;
        case 5: case 6: case 7: return ResetClass::WATCHDOG;
        case 9: case 14: return ResetClass::BROWNOUT;
        default: return ResetClass::OTHER;
    }
}

const char* resetClassName(ResetClass reset) {
    switch (reset) {
        case ResetClass::POWER_ON: return "power_on";
        case ResetClass::SOFTWARE: return "software";
        case ResetClass::WATCHDOG: return "watchdog";
        case ResetClass::PANIC: return "panic";
        case ResetClass::BROWNOUT: return "brownout";
        case ResetClass::OTHER: return "other";
    }
    return "other";
}

uint64_t restartHoldUs(uint16_t consecutive) {
    if (consecutive <= kRestartFreeResets) return 0;
    uint64_t hold = kRestartHoldBaseUs;
    for (uint16_t i = kRestartFreeResets + 1; i < consecutive && hold < kRestartHoldMaxUs; ++i) hold *= 2;
    return hold < kRestartHoldMaxUs ? hold : kRestartHoldMaxUs;
}

bool encodeRestartRecord(const RestartHistory& h, uint8_t* b, size_t length) {
    if (!b || length != kRestartRecordBytes) return false;
    std::memset(b, 0, length);
    std::memcpy(b, kMagic, sizeof(kMagic));
    b[4] = kVersion;
    b[5] = h.lastReset;
    put16(b + 6, h.consecutive);
    put32(b + 8, h.sequence);
    put32(b + 12, h.abnormal);
    put32(b + 16, h.watchdogs);
    put32(b + 20, h.panics);
    put32(b + 24, h.brownouts);
    put32(b + 28, h.writes);
    // Bytes 32-35 are reserved and zero.
    put32(b + 36, crc32(b, 36));
    return true;
}

bool decodeRestartRecord(const uint8_t* b, size_t length, RestartHistory& h) {
    if (!b || length != kRestartRecordBytes || std::memcmp(b, kMagic, sizeof(kMagic)) || b[4] != kVersion ||
        get32(b + 32) || get32(b + 36) != crc32(b, 36) || b[5] > uint8_t(ResetClass::OTHER))
        return false;
    RestartHistory decoded;
    decoded.lastReset = b[5];
    decoded.consecutive = get16(b + 6);
    decoded.sequence = get32(b + 8);
    decoded.abnormal = get32(b + 12);
    decoded.watchdogs = get32(b + 16);
    decoded.panics = get32(b + 20);
    decoded.brownouts = get32(b + 24);
    decoded.writes = get32(b + 28);
    h = decoded;
    return true;
}

void RestartGuard::load() {
    if (!storage_ || !storage_->begin(kRestartNamespace, true)) return;  // No history yet.
    RestartHistory copies[2];
    bool valid[2]{};
    bool damaged = false;
    for (uint8_t i = 0; i < 2; ++i) {
        uint8_t bytes[kRestartRecordBytes]{};
        const size_t length = storage_->getBytesLength(kKeys[i]);
        if (!length) continue;
        valid[i] = length == sizeof(bytes) && storage_->getBytes(kKeys[i], bytes, sizeof(bytes)) == sizeof(bytes) &&
            decodeRestartRecord(bytes, sizeof(bytes), copies[i]);
        damaged = damaged || !valid[i];
    }
    storage_->end();
    // A cut write or a damaged copy: the other copy, if valid, is used.
    if (damaged) error_ = "history_copy_invalid";
    if (!valid[0] && !valid[1]) return;
    uint8_t newest = valid[0] ? 0 : 1;
    if (valid[0] && valid[1] && static_cast<int32_t>(copies[1].sequence - copies[0].sequence) > 0) newest = 1;
    history_ = copies[newest];
    slot_ = newest;
}

bool RestartGuard::store() {
    if (!storage_) return false;
    const uint8_t next = uint8_t(slot_ ^ 1u);
    RestartHistory candidate = history_;
    ++candidate.sequence;  // Wraps; load() compares in serial order.
    saturatingIncrement(candidate.writes);
    uint8_t bytes[kRestartRecordBytes];
    uint8_t readback[kRestartRecordBytes]{};
    encodeRestartRecord(candidate, bytes, sizeof(bytes));
    if (!storage_->begin(kRestartNamespace, false)) { error_ = "history_open_failed"; return false; }
    const size_t written = storage_->putBytes(kKeys[next], bytes, sizeof(bytes));
    storage_->end();
    bool verified = false;
    if (written == sizeof(bytes) && storage_->begin(kRestartNamespace, true)) {
        verified = storage_->getBytes(kKeys[next], readback, sizeof(readback)) == sizeof(readback) &&
            !std::memcmp(bytes, readback, sizeof(bytes));
        storage_->end();
    }
    if (!verified) {
        // The other copy still holds the previous history.
        error_ = "history_write_failed";
        return false;
    }
    history_ = candidate;
    slot_ = next;
    error_ = nullptr;
    return true;
}

void RestartGuard::boot(int espResetReason, uint64_t now) {
    reset_ = classifyReset(espResetReason);
    load();
    history_.lastReset = uint8_t(reset_);
    holdUs_ = 0;
    holdUntil_ = 0;
    if (!abnormalReset(reset_)) return;  // Power-on and software resets write nothing.
    saturatingIncrement(history_.consecutive);
    saturatingIncrement(history_.abnormal);
    if (reset_ == ResetClass::WATCHDOG) saturatingIncrement(history_.watchdogs);
    if (reset_ == ResetClass::PANIC) saturatingIncrement(history_.panics);
    if (reset_ == ResetClass::BROWNOUT) saturatingIncrement(history_.brownouts);
    holdUs_ = restartHoldUs(history_.consecutive);
    holdUntil_ = now + holdUs_;
    store();
}

void RestartGuard::service(uint64_t now, bool radioRunning, bool writeWindow) {
    if (!radioRunning) { running_ = false; return; }
    if (!running_) { running_ = true; runningSince_ = now; }
    if (stableWritten_ || !history_.consecutive || now - runningSince_ < kRestartStableUs || !writeWindow) return;
    stableWritten_ = true;  // One attempt per boot bounds the wear.
    history_.consecutive = 0;
    store();
}
}  // namespace adaptive_lora
