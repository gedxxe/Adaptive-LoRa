// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#include "serial_logger.h"
#include <Arduino.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <cinttypes>
#include <esp_timer.h>
#include "radio_config.h"

namespace adaptive_lora {
void SerialLogger::text(const char* line) {
    size_t length = 0;
    while (length < kLogLineBytes - 1 && line[length]) ++length;
    if (length == kLogLineBytes - 1 || length + 1 > sizeof(queue_) - pending_) {
        ++dropped_;
        return;
    }
    const size_t tail = (head_ + pending_) % sizeof(queue_);
    const size_t first = std::min(length, sizeof(queue_) - tail);
    std::memcpy(queue_ + tail, line, first);
    std::memcpy(queue_, line + first, length - first);
    queue_[(tail + length) % sizeof(queue_)] = '\n';
    pending_ += length + 1;
}
void SerialLogger::event(const char* name, const char* result, const Frame* frame,
                         const RadioEvent* rx, int16_t code, uint32_t toa, uint8_t sf, uint32_t session) {
    char line[kLogLineBytes];
    char identity[192];
    if (frame) std::snprintf(identity, sizeof(identity),
        "source_id=%u,destination_id=%u,sequence=%u,boot_id=%" PRIu32 ",frame_id=%" PRIu32 ",config_version=%u,schedule_version=%u",
        frame->sourceId, frame->destinationId, frame->sequence, frame->bootId, frame->frameId, frame->configVersion, frame->scheduleVersion);
    else std::snprintf(identity, sizeof(identity), "source_id=N/A,destination_id=N/A,sequence=N/A,boot_id=N/A,frame_id=N/A,config_version=N/A,schedule_version=N/A");
    char metrics[64];
    if (rx && rx->metrics) std::snprintf(metrics, sizeof(metrics), "rssi_dbm=%.1f,snr_db=%.1f", rx->rssi, rx->snr);
    else std::snprintf(metrics, sizeof(metrics), "rssi_dbm=N/A,snr_db=N/A");
    char airtime[24];
    if (toa) std::snprintf(airtime, sizeof(airtime), "%" PRIu32, toa);
    else std::snprintf(airtime, sizeof(airtime), "N/A");
    char sessionField[24]{};
    if (session) std::snprintf(sessionField, sizeof(sessionField), ",session=%" PRIu32, session);
    const int size = std::snprintf(line, sizeof(line),
        "uptime_us=%" PRId64 ",role=%s,network_id=%u,node_id=%u,event=%s,%s%s,sf=%u,bw_khz=%.0f,freq_mhz=%.3f,%s,toa_us=%s,code=%d,result=%s",
        esp_timer_get_time(), roleName(config_.role), config_.networkId, config_.nodeId, name, identity, sessionField,
        unsigned(sf ? sf : phy::dataSf), phy::bandwidthKhz, config_.rf.frequencyKhz / 1000.0, metrics, airtime, code, result);
    if (size < 0 || static_cast<size_t>(size) >= sizeof(line)) { ++dropped_; return; }
    text(line);
}
void SerialLogger::drain() {
    if (empty()) return;
    const int available = Serial.availableForWrite();
    if (available <= 0) return;
    const size_t bytes = std::min({pending_, sizeof(queue_) - head_, static_cast<size_t>(available), kLogWriteChunk});
    const size_t written = Serial.write(reinterpret_cast<const uint8_t*>(queue_ + head_), bytes);
    head_ = (head_ + written) % sizeof(queue_);
    pending_ -= written;
}
}  // namespace adaptive_lora
