// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#include "provisioning_console.h"
#include <cstring>
#include "board_profile.h"
#include "common/protocol/multiclient_protocol.h"

namespace adaptive_lora {
namespace {
bool number(const char* text, uint32_t maximum, uint32_t& value) {
    if (!text || !*text) return false;
    value = 0;
    for (const char* p = text; *p; ++p) {
        if (*p < '0' || *p > '9') return false;
        const uint32_t digit = static_cast<uint32_t>(*p - '0');
        if (value > (maximum - digit) / 10) return false;
        value = value * 10 + digit;
    }
    return value != 0 && value <= maximum;
}
// A small signed decimal, such as a TX power in dBm. Zero is allowed.
bool smallSigned(const char* text, int32_t& value) {
    if (!text || !*text) return false;
    const bool negative = *text == '-';
    const char* p = negative ? text + 1 : text;
    if (!*p) return false;
    int32_t magnitude = 0;
    for (; *p; ++p) {
        if (*p < '0' || *p > '9' || magnitude > 1000) return false;
        magnitude = magnitude * 10 + (*p - '0');
    }
    value = negative ? -magnitude : magnitude;
    return true;
}
// A decibel value with at most one decimal, such as 2.5, in 0.1 dB units.
bool tenths(const char* text, int32_t& value) {
    if (!text || !*text) return false;
    const bool negative = *text == '-';
    const char* p = negative ? text + 1 : text;
    int32_t whole = 0;
    int digits = 0;
    for (; *p >= '0' && *p <= '9'; ++p, ++digits) {
        if (whole > 1000) return false;
        whole = whole * 10 + (*p - '0');
    }
    int32_t fraction = 0;
    if (*p == '.') {
        ++p;
        if (*p < '0' || *p > '9' || p[1]) return false;
        fraction = *p++ - '0';
    }
    if (!digits || *p) return false;
    value = (negative ? -1 : 1) * (whole * 10 + fraction);
    return true;
}
}
ConsoleAction ProvisioningConsole::feed(char byte) {
    if (byte == '\r' || byte == '\n') {
        if (overflow_) {
            length_ = 0;
            overflow_ = false;
            error_ = "line_too_long";
            return ConsoleAction::ERROR;
        }
        if (!length_) return ConsoleAction::NONE;
        line_[length_] = '\0';
        length_ = 0;
        return execute();
    }
    if (overflow_) return ConsoleAction::NONE;
    if (static_cast<unsigned char>(byte) < 32 || static_cast<unsigned char>(byte) > 126) {
        overflow_ = true;
        return ConsoleAction::NONE;
    }
    if (length_ + 1 >= sizeof(line_)) overflow_ = true;
    else line_[length_++] = byte;
    return ConsoleAction::NONE;
}
ConsoleAction ProvisioningConsole::execute() {
    char* tokens[6]{};
    size_t count = 0;
    char* p = line_;
    while (*p) {
        while (*p == ' ') ++p;
        if (!*p) break;
        if (count == 6) { error_ = "too_many_tokens"; return ConsoleAction::ERROR; }
        tokens[count++] = p;
        while (*p && *p != ' ') ++p;
        if (*p) *p++ = '\0';
    }
    if (count == 0) return ConsoleAction::NONE;
    if (count == 1) {
        if (!std::strcmp(tokens[0], "help")) return ConsoleAction::HELP;
        if (!std::strcmp(tokens[0], "status")) return ConsoleAction::STATUS;
        if (!std::strcmp(tokens[0], "reboot")) return ConsoleAction::REBOOT;
        if (!std::strcmp(tokens[0], "probe")) return ConsoleAction::PROBE;
        if (!std::strcmp(tokens[0], "health")) return ConsoleAction::HEALTH;
    }
    if (count == 2 && !std::strcmp(tokens[0], "config")) {
        if (!std::strcmp(tokens[1], "show")) return ConsoleAction::SHOW;
        if (!std::strcmp(tokens[1], "save")) return ConsoleAction::SAVE;
    }
    if (count == 2 && !std::strcmp(tokens[0], "delivery")) {
        if (!std::strcmp(tokens[1], "on")) return ConsoleAction::DELIVERY_ON;
        if (!std::strcmp(tokens[1], "off")) return ConsoleAction::DELIVERY_OFF;
    }
    error_ = "invalid_command";
    if (count != 4 || std::strcmp(tokens[0], "config") || std::strcmp(tokens[1], "set"))
        return ConsoleAction::ERROR;
    DeviceConfig candidate = staging_;
    const char* key = tokens[2];
    const char* value = tokens[3];
    if (!std::strcmp(key, "role")) {
        if (!std::strcmp(value, "gateway")) candidate.role = DeviceRole::GATEWAY;
        else if (!std::strcmp(value, "client")) candidate.role = DeviceRole::CLIENT;
        else { error_ = "invalid_role"; return ConsoleAction::ERROR; }
    } else if (!std::strcmp(key, "workload")) {
        if (!std::strcmp(value, "application")) candidate.workload = Workload::APPLICATION;
        else if (!std::strcmp(value, "synthetic")) candidate.workload = Workload::SYNTHETIC;
        else { error_ = "invalid_workload"; return ConsoleAction::ERROR; }
    } else if (!std::strcmp(key, "rf-profile")) {
        const regulatory::Profile* found = nullptr;
        for (const auto& profile : regulatory::kProfiles)
            if (!std::strcmp(value, profile.name)) found = &profile;
        if (!found) { error_ = "invalid_rf_profile"; return ConsoleAction::ERROR; }
        candidate.site.profile = found->id;
        candidate.site.revision = found->revision;
    } else if (!std::strcmp(key, "band-filter")) {
        if (!std::strcmp(value, "fitted")) candidate.site.bandFilter = true;
        else if (!std::strcmp(value, "none")) candidate.site.bandFilter = false;
        else { error_ = "invalid_band_filter"; return ConsoleAction::ERROR; }
    } else if (!std::strcmp(key, "antenna-gain-dbi") || !std::strcmp(key, "feeder-loss-db")) {
        int32_t ddb = 0;
        if (!tenths(value, ddb)) { error_ = "invalid_number"; return ConsoleAction::ERROR; }
        const bool gain = key[0] == 'a';
        if (gain ? (ddb < regulatory::kMinAntennaGainDdbi || ddb > regulatory::kMaxAntennaGainDdbi)
                 : (ddb < 0 || ddb > regulatory::kMaxFeederLossDdb)) {
            error_ = "invalid_field_or_range";
            return ConsoleAction::ERROR;
        }
        if (gain) candidate.site.antennaGainDdbi = static_cast<int16_t>(ddb);
        else candidate.site.feederLossDdb = static_cast<uint16_t>(ddb);
    } else if (!std::strcmp(key, "tx-power-dbm")) {
        int32_t dbm = 0;
        if (!smallSigned(value, dbm)) { error_ = "invalid_number"; return ConsoleAction::ERROR; }
        if (dbm < board::minTxPowerDbm || dbm > board::maxTxPowerDbm) {
            error_ = "invalid_field_or_range";
            return ConsoleAction::ERROR;
        }
        candidate.rf.txPowerDbm = static_cast<int8_t>(dbm);
    } else {
        uint32_t n = 0;
        const bool interval = !std::strcmp(key, "hello-interval-ms");
        const bool frequency = !std::strcmp(key, "frequency-khz");
        const bool payload = !std::strcmp(key, "payload-bytes");
        const uint32_t max = interval ? kMaxHelloIntervalMs : frequency ? board::maxFrequencyKhz :
                             payload ? multiclient::kMaxData :
                             (!std::strcmp(key, "network-id") ? kMaxNetworkId : kMaxNodeId);
        if (!number(value, max, n)) { error_ = "invalid_number"; return ConsoleAction::ERROR; }
        if (!std::strcmp(key, "network-id")) candidate.networkId = static_cast<uint16_t>(n);
        else if (!std::strcmp(key, "node-id")) candidate.nodeId = static_cast<uint16_t>(n);
        else if (!std::strcmp(key, "gateway-id")) candidate.gatewayId = static_cast<uint16_t>(n);
        else if (interval && n >= kMinHelloIntervalMs) candidate.helloIntervalMs = n;
        else if (frequency && board::validFrequency(n)) candidate.rf.frequencyKhz = n;
        else if (payload) candidate.payloadCeiling = static_cast<uint8_t>(n);
        else { error_ = "invalid_field_or_range"; return ConsoleAction::ERROR; }
    }
    staging_ = candidate;
    return ConsoleAction::UPDATED;
}
}  // namespace adaptive_lora
