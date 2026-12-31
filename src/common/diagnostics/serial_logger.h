// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#pragma once
#include "common/config/device_config.h"
#include "common/protocol/frame_codec.h"
#include "common/radio/radio_transport.h"

namespace adaptive_lora {
// The line limit includes space for the newline and C string terminator.
// The queue stores the text and newline of each admitted line.
constexpr size_t kLogLineBytes = 640;
// Pack lines by their actual length to absorb bursts in the same RAM budget.
constexpr size_t kLogQueueBytes = 10240;
// Largest single Serial.write, so one call cannot hold the loop for long.
constexpr size_t kLogWriteChunk = 128;
class SerialLogger {
public:
    void begin(const DeviceConfig& config) { config_ = config; }
    void event(const char* name, const char* result, const Frame* frame = nullptr,
               const RadioEvent* rx = nullptr, int16_t code = 0, uint32_t toa = 0, uint8_t sf = 0, uint32_t session = 0);
    void text(const char* line);
    void drain();
    bool empty() const { return pending_ == 0; }
    uint32_t dropped() const { return dropped_; }
private:
    DeviceConfig config_{};
    char queue_[kLogQueueBytes]{};
    size_t head_ = 0;
    size_t pending_ = 0;
    uint32_t dropped_ = 0;
};
}  // namespace adaptive_lora
