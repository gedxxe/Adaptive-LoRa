// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#include "oled_status_display.h"
#include "radio_config.h"

#include <Arduino.h>
#include <Wire.h>
#include <driver/gpio.h>
#include <esp_timer.h>
#include <cinttypes>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace adaptive_lora {
namespace {
constexpr uint8_t address = 0x3C;
constexpr uint32_t busHz = 400000;
constexpr uint16_t timeoutMs = 3;
constexpr uint8_t pixelColumns = 128;
constexpr uint8_t glyphColumns = 6;
constexpr uint8_t pixelsPerChunk = 24;
constexpr uint64_t refreshUs = 1000000;
constexpr uint64_t pageUs = 5000000;
constexpr uint64_t faultRetryUs = 2000000;
constexpr uint64_t vextSettleUs = 100000;  // Panel supply rise after Vext turns on.
constexpr uint64_t resetPulseUs = 10000;   // SSD1306 reset low and recovery time.
constexpr auto vextPin = static_cast<gpio_num_t>(Vext);
constexpr auto resetPin = static_cast<gpio_num_t>(RST_OLED);
static_assert(SDA_OLED == 17 && SCL_OLED == 18 && RST_OLED == 21 && Vext == 36,
              "OLED build uses the Heltec V3 reference variant");
static_assert(kOledColumns == pixelColumns / glyphColumns, "OLED rows contain only full glyphs");

bool hasStatusPages(const DisplaySnapshot& snapshot) {
    return !snapshot.configError && !snapshot.restartHold && std::strcmp(snapshot.radioState, "FAULT") != 0;
}

const char* statusSuffix(const DisplaySnapshot& snapshot, bool gateway, const char* page) {
    const auto& link = snapshot.link;
    if (!gateway) {
        // A new scheduling decision can follow a refused airtime check without a TX in between.
        switch (link.clientIssue) {
            case ClientScheduleIssue::NO_DATA_TX: return "NO TX";
            case ClientScheduleIssue::GROUP_WAIT: return "GROUP WAIT";
            case ClientScheduleIssue::AIRTIME_WAIT: return "AIR WAIT";
            case ClientScheduleIssue::SESSION_HOLD: return "SESS HOLD";
            case ClientScheduleIssue::NONE: break;
        }
    }
    if (link.airtimeWaiting) return "AIR WAIT";
    if (!gateway && snapshot.searchingForBeacon) return "SEARCH";
    return page;
}

const char* configErrorLabel(const char* error) {
    if (!std::strcmp(error, "security_missing")) return "CREDENTIAL MISSING";
    if (!std::strcmp(error, "security_profile_mismatch")) return "PROFILE MISMATCH";
    if (!std::strncmp(error, "security_", 9)) return "CREDENTIAL INVALID";
    if (!std::strcmp(error, "rf_profile_missing")) return "RF PROFILE MISSING";
    if (!std::strcmp(error, "rf_profile_not_verified")) return "RF PROFILE UNVERIFIED";
    if (!std::strncmp(error, "rf_", 3)) return "RF PROFILE REFUSED";
    return "CONFIG INVALID";
}

void metric(char (&row)[kOledColumns + 1], const char* name, float value, bool valid, const char* unit) {
    if (valid && std::isfinite(value) && std::fabs(value) <= 999.9f)
        std::snprintf(row, sizeof(row), "%s %.1f %s", name, static_cast<double>(value), unit);
    else
        std::snprintf(row, sizeof(row), "%s N/A", name);
}

void age(char (&row)[kOledColumns + 1], const LastReception& sample, uint64_t now) {
    if (sample.seen && now >= sample.atUs)
        std::snprintf(row, sizeof(row), "AGE %" PRIu64 " S", (now - sample.atUs) / 1000000);
    else
        std::snprintf(row, sizeof(row), "AGE N/A");
}

// Column bitmaps for the status screen's uppercase alphabet and digits.
constexpr uint8_t letters[26][5] = {
    {0x7E,0x11,0x11,0x11,0x7E}, {0x7F,0x49,0x49,0x49,0x36}, {0x3E,0x41,0x41,0x41,0x22},
    {0x7F,0x41,0x41,0x22,0x1C}, {0x7F,0x49,0x49,0x49,0x41}, {0x7F,0x09,0x09,0x09,0x01},
    {0x3E,0x41,0x49,0x49,0x7A}, {0x7F,0x08,0x08,0x08,0x7F}, {0x41,0x41,0x7F,0x41,0x41},
    {0x20,0x40,0x41,0x3F,0x01}, {0x7F,0x08,0x14,0x22,0x41}, {0x7F,0x40,0x40,0x40,0x40},
    {0x7F,0x02,0x0C,0x02,0x7F}, {0x7F,0x04,0x08,0x10,0x7F}, {0x3E,0x41,0x41,0x41,0x3E},
    {0x7F,0x09,0x09,0x09,0x06}, {0x3E,0x41,0x51,0x21,0x5E}, {0x7F,0x09,0x19,0x29,0x46},
    {0x26,0x49,0x49,0x49,0x32}, {0x01,0x01,0x7F,0x01,0x01}, {0x3F,0x40,0x40,0x40,0x3F},
    {0x1F,0x20,0x40,0x20,0x1F}, {0x7F,0x20,0x18,0x20,0x7F}, {0x63,0x14,0x08,0x14,0x63},
    {0x07,0x08,0x70,0x08,0x07}, {0x61,0x51,0x49,0x45,0x43},
};
constexpr uint8_t digits[10][5] = {
    {0x3E,0x51,0x49,0x45,0x3E}, {0x00,0x42,0x7F,0x40,0x00}, {0x62,0x51,0x49,0x49,0x46},
    {0x22,0x41,0x49,0x49,0x36}, {0x18,0x14,0x12,0x7F,0x10}, {0x2F,0x49,0x49,0x49,0x31},
    {0x3E,0x49,0x49,0x49,0x32}, {0x01,0x71,0x09,0x05,0x03}, {0x36,0x49,0x49,0x49,0x36},
    {0x26,0x49,0x49,0x49,0x3E},
};
uint8_t pixel(char c, uint8_t column) {
    if (column == glyphColumns - 1) return 0;
    if (c >= 'A' && c <= 'Z') return letters[c - 'A'][column];
    if (c >= '0' && c <= '9') return digits[c - '0'][column];
    if (c == '-') return 0x08;
    if (c == '.') return column == 2 ? 0x60 : 0;
    if (c == '/') return uint8_t(0x40 >> column);
    return 0;
}

bool output(gpio_num_t pin, uint32_t level) {
    // Preload the output latch while the pad is still an input.
    return gpio_set_level(pin, level) == 0 && gpio_set_direction(pin, GPIO_MODE_OUTPUT) == 0;
}
}  // namespace

OledText formatOledStatus(const DisplaySnapshot& s, uint64_t nowUs, uint8_t page) {
    OledText screen;
    auto& r = screen.rows;
    if (s.configError) {
        std::snprintf(r[0], sizeof(r[0]), "ADAPTIVE-LORA");
        std::snprintf(r[1], sizeof(r[1]), "PROVISIONING");
        std::snprintf(r[2], sizeof(r[2]), "%s", configErrorLabel(s.configError));
        std::snprintf(r[3], sizeof(r[3]), "RADIO %s", s.radioState);
        std::snprintf(r[4], sizeof(r[4]), "USE SERIAL STATUS");
        std::snprintf(r[5], sizeof(r[5]), "LOG DROP %" PRIu32, s.logDropped);
        return screen;
    }
    const bool gateway = s.config.role == DeviceRole::GATEWAY;
    if (!hasStatusPages(s)) {
        std::snprintf(r[0], sizeof(r[0]), "ADAPTIVE-LORA");
        std::snprintf(r[1], sizeof(r[1]), "%s %u", gateway ? "GATEWAY" : "CLIENT", unsigned(s.config.nodeId));
        std::snprintf(r[2], sizeof(r[2]), "%s", s.restartHold ? "RESTART HOLD" : "RADIO FAULT");
        std::snprintf(r[4], sizeof(r[4]), "USE SERIAL STATUS");
        return screen;
    }
    const auto& link = s.link;
    const auto& peer = link.peer;
    page %= 3;
    const char* title = page == 0 ? "LINK" : page == 1 ? "DATA" : "ACK";
    const char* direction = gateway ? "RX" : "TX";
    if (link.lastDataSf)
        std::snprintf(r[0], sizeof(r[0]), "%u/3 %s SF%u CR4/%u", page + 1u, direction,
                      unsigned(link.lastDataSf), unsigned(phy::codingRateDenominator));
    else
        std::snprintf(r[0], sizeof(r[0]), "%u/3 %s -- CR4/%u", page + 1u, direction,
                      unsigned(phy::codingRateDenominator));
    std::snprintf(r[1], sizeof(r[1]), "%s %u %s", gateway ? "GW" : "CL",
                  unsigned(s.config.nodeId), statusSuffix(s, gateway, title));
    if (page == 0) {
        if (!gateway) {
            std::snprintf(r[2], sizeof(r[2]), "%s",
                          !peer.seen ? "BCN WAIT" : s.searchingForBeacon ? "BCN SEARCH" : "BCN SYNC");
        } else if (peer.seen)
            std::snprintf(r[2], sizeof(r[2]), "LAST DATA P %u", unsigned(peer.peer));
        else
            std::snprintf(r[2], sizeof(r[2]), "WAIT FOR DATA");
        metric(r[3], "RSSI", peer.rssi, peer.metrics, "DBM");
        metric(r[4], "SNR", peer.snr, peer.metrics, "DB");
        age(r[5], peer, nowUs);
        if (link.frame) std::snprintf(r[6], sizeof(r[6]), "FRAME %" PRIu32, link.frame);
        else std::snprintf(r[6], sizeof(r[6]), "FRAME N/A");
        if (link.periodUs) std::snprintf(r[7], sizeof(r[7]), "FRAME MS %" PRIu32, link.periodUs / 1000);
        else std::snprintf(r[7], sizeof(r[7]), "FRAME MS N/A");
    } else if (page == 1) {
        std::snprintf(r[2], sizeof(r[2]), "%s %" PRIu32, gateway ? "DATA RX" : "DATA TX", link.data);
        std::snprintf(r[3], sizeof(r[3]), "AUTH DROP %" PRIu32, link.authDrops);
        std::snprintf(r[4], sizeof(r[4]), "%s %" PRIu32, gateway ? "APP OK" : "DATA ACK", link.accepted);
        if (gateway) {
            std::snprintf(r[5], sizeof(r[5]), "REFUSED %" PRIu32, link.refused);
            std::snprintf(r[6], sizeof(r[6]), "EXTRA DATA %" PRIu32, link.duplicates);
        } else {
            const char* result = "ACK RESULT N/A";
            switch (link.result) {
                case PayloadResult::NONE: break;
                case PayloadResult::ACCEPTED: result = "ACK CONFIRMED"; break;
                case PayloadResult::MISSING: result = "ACK MISSING"; break;
                case PayloadResult::UNKNOWN: result = "ACK UNKNOWN"; break;
                case PayloadResult::NOT_ADMITTED: result = "APP NOT ADMITTED"; break;
            }
            std::snprintf(r[5], sizeof(r[5]), "%s", result);
            if (link.confirmedDataSf)
                std::snprintf(r[6], sizeof(r[6]), "ACKED DATA SF%u", unsigned(link.confirmedDataSf));
            else std::snprintf(r[6], sizeof(r[6]), "ACKED DATA SF N/A");
        }
        std::snprintf(r[7], sizeof(r[7]), "RADIO ERR %" PRIu32, link.radioErrors);
    } else {
        if (link.ack.frame) {
            std::snprintf(r[2], sizeof(r[2]), "ACK FRAME %" PRIu32, link.ack.frame);
            std::snprintf(r[3], sizeof(r[3]), "TABLE SLOTS %u", unsigned(link.ack.slots));
            std::snprintf(r[4], sizeof(r[4]), "TABLE ACKS %u", unsigned(link.ack.accepted));
            std::snprintf(r[5], sizeof(r[5]), "ECHOES %u", unsigned(link.ack.echoes));
        } else std::snprintf(r[2], sizeof(r[2]), "ACK N/A");
        std::snprintf(r[6], sizeof(r[6]), "RADIO %s %s", s.radioReady ? "OK" : "ERR", s.radioState);
        std::snprintf(r[7], sizeof(r[7]), "LOG DROP %" PRIu32, s.logDropped);
    }
    return screen;
}

void OledStatusDisplay::start(uint64_t nowUs) {
    error_ = nullptr;
    lit_ = false;
    rotating_ = false;
    row_ = kOledRows;
    if (busReady_) {
        // Reset only the display. Leave the shared Vext rail and Wire alone.
        if (gpio_set_level(resetPin, 0) != 0) { fail("gpio_reset"); return; }
        deadlineUs_ = nowUs + resetPulseUs;
        stage_ = Stage::POWER_SETTLE;
        return;
    }
    if (!output(vextPin, 1) || !output(resetPin, 0) || gpio_set_level(vextPin, 0) != 0) {
        fail("gpio_setup");
        return;
    }
    deadlineUs_ = nowUs + vextSettleUs;
    stage_ = Stage::POWER_SETTLE;
}

void OledStatusDisplay::fail(const char* reason) {
    error_ = reason;
    stage_ = Stage::FAILED;
    lit_ = false;
    deadlineUs_ = static_cast<uint64_t>(esp_timer_get_time()) + faultRetryUs;
}

bool OledStatusDisplay::needsSnapshot(uint64_t nowUs) const {
    if (stage_ != Stage::DRAW || row_ != kOledRows) return false;
    if (rotating_ && nowUs >= nextPageAt_) return true;
    return nowUs >= deadlineUs_;
}

void OledStatusDisplay::render(const DisplaySnapshot& snapshot, uint64_t nowUs) {
    rotateAfterDraw_ = hasStatusPages(snapshot);
    nextPage_ = rotateAfterDraw_ && rotating_
        ? (nowUs >= nextPageAt_ ? (visiblePage_ + 1) % 3 : visiblePage_) : 0;
    desired_ = formatOledStatus(snapshot, nowUs, nextPage_);
    deadlineUs_ = nowUs + refreshUs;
    row_ = 0;
    col_ = 0;
    refreshIoUs_ = 0;
}

bool OledStatusDisplay::write(const uint8_t* bytes, size_t size) {
    const auto started = esp_timer_get_time();
    Wire.beginTransmission(address);
    const size_t written = Wire.write(bytes, size);
    const uint8_t status = Wire.endTransmission();
    const auto elapsed = static_cast<uint32_t>(esp_timer_get_time() - started);
    if (elapsed > worstIoUs_) worstIoUs_ = elapsed;
    refreshIoUs_ += elapsed;
    if (written != size || status != 0) {
        fail(written != size ? "i2c_short_write" : "i2c_transfer");
        return false;
    }
    return true;
}

void OledStatusDisplay::finishDraw() {
    if (!lit_) {
        stage_ = Stage::LIGHT;
        return;
    }
    if (refreshIoUs_ > worstRefreshUs_) worstRefreshUs_ = refreshIoUs_;
    if (rotateAfterDraw_) {
        const auto now = static_cast<uint64_t>(esp_timer_get_time());
        if (!rotating_ || nextPage_ != visiblePage_)
            nextPageAt_ = now + pageUs;
        deadlineUs_ = now + refreshUs;
    }
    rotating_ = rotateAfterDraw_;
    visiblePage_ = nextPage_;
}

void OledStatusDisplay::drawChunk() {
    const auto physicalRow = [this] {
        // During a split repaint, keep the old title until the new body is drawn.
        if (rotateAfterDraw_) return uint8_t((row_ + 1) % kOledRows);
        return row_;
    };
    // Unchanged text pages need no bus transfer. The first frame writes all
    // pages while the panel is off, to clear undefined display RAM.
    while (row_ < kOledRows && col_ == 0 && lit_ &&
           std::strcmp(desired_.rows[physicalRow()], shown_.rows[physicalRow()]) == 0)
        ++row_;
    if (row_ == kOledRows) {
        finishDraw();
        return;
    }

    const auto row = physicalRow();
    // Continuation-tagged commands select page and column, then one data block.
    uint8_t chunk[7 + pixelsPerChunk]{0x80, uint8_t(0xB0 | row),
        0x80, uint8_t(col_ & 0x0F), 0x80, uint8_t(0x10 | (col_ >> 4)), 0x40};
    const unsigned remaining = pixelColumns - col_;
    const unsigned count = remaining < pixelsPerChunk ? remaining : pixelsPerChunk;
    const auto textLength = std::strlen(desired_.rows[row]);
    for (unsigned i = 0; i < count; ++i) {
        const unsigned x = col_ + i;
        if (x / glyphColumns < textLength)
            chunk[7 + i] = pixel(desired_.rows[row][x / glyphColumns], x % glyphColumns);
    }
    if (!write(chunk, 7 + count)) return;
    col_ += count;
    if (col_ == pixelColumns) {
        std::memcpy(shown_.rows[row], desired_.rows[row], sizeof(shown_.rows[row]));
        col_ = 0;
        ++row_;
        if (row_ == kOledRows) finishDraw();
    }
}

void OledStatusDisplay::service(uint64_t nowUs) {
    switch (stage_) {
        case Stage::POWER_SETTLE:
            if (nowUs < deadlineUs_) return;
            if (gpio_set_level(resetPin, 1) != 0) { fail("gpio_reset"); return; }
            deadlineUs_ = nowUs + resetPulseUs;
            stage_ = Stage::RESET_SETTLE;
            return;
        case Stage::RESET_SETTLE:
            if (nowUs < deadlineUs_) return;
            stage_ = busReady_ ? Stage::INIT : Stage::BUS_BEGIN;
            return;
        case Stage::BUS_BEGIN:
            if (!Wire.begin(SDA_OLED, SCL_OLED, busHz)) { fail("i2c_begin"); return; }
            Wire.setTimeOut(timeoutMs);
            busReady_ = true;
            stage_ = Stage::INIT;
            return;
        case Stage::INIT: {
            const uint8_t init[] = {0, 0xAE, 0xD5, 0x80, 0xA8, 0x3F, 0xD3, 0, 0x40,
                0x8D, 0x14, 0x20, 0x02, 0xA1, 0xC8, 0xDA, 0x12, 0x81, 0x7F,
                0xD9, 0xF1, 0xDB, 0x40, 0xA4, 0xA6, 0x2E};
            if (write(init, sizeof(init))) {
                stage_ = Stage::DRAW;
                deadlineUs_ = nowUs;
            }
            return;
        }
        case Stage::DRAW:
            if (row_ < kOledRows) drawChunk();
            return;
        case Stage::LIGHT: {
            const uint8_t on[] = {0, 0xAF};
            if (write(on, sizeof(on))) {
                lit_ = true;
                stage_ = Stage::DRAW;
                finishDraw();
            }
            return;
        }
        case Stage::FAILED:
            if (nowUs >= deadlineUs_) start(nowUs);
            return;
        case Stage::OFF:
            return;
    }
}
}  // namespace adaptive_lora
