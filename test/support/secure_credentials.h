// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#pragma once
#include <cstring>
#include <map>
#include <string>
#include <vector>
#include "app/secure_link.h"

namespace adaptive_lora::test::soak {
using namespace adaptive_lora::multiclient;
// Test credentials in the production record layout: one generation, the
// curve generator as Gateway key, and a distinct 16-byte key per Client.
constexpr uint8_t kSoakPublicPoint[secure::publicKeyBytes]{
    0x04, 0x6b, 0x17, 0xd1, 0xf2, 0xe1, 0x2c, 0x42, 0x47, 0xf8, 0xbc, 0xe6, 0xe5,
    0x63, 0xa4, 0x40, 0xf2, 0x77, 0x03, 0x7d, 0x81, 0x2d, 0xeb, 0x33, 0xa0, 0xf4,
    0xa1, 0x39, 0x45, 0xd8, 0x98, 0xc2, 0x96, 0x4f, 0xe3, 0x42, 0xe2, 0xfe, 0x1a,
    0x7f, 0x9b, 0x8e, 0xe7, 0xeb, 0x4a, 0x7c, 0x0f, 0x9e, 0x16, 0x2b, 0xce, 0x33,
    0x57, 0x6b, 0x31, 0x5e, 0xce, 0xcb, 0xb6, 0x40, 0x68, 0x37, 0xbf, 0x51, 0xf5};

struct Credentials final : ConfigStorage {
    uint8_t record[28 + secure::privateKeyBytes + secure::keyBytes * kPopulationLimit + kNetworkProfileDigestBytes]{};
    size_t length = 0;
    Credentials(const DeviceConfig& c, uint16_t count, const uint8_t* profileDigest = nullptr) {
        std::memcpy(record, profileDigest ? "AL08" : "AL07", 4);
        record[4] = uint8_t(c.role);
        put16(record + 5, c.networkId);
        put16(record + 7, c.gatewayId);
        put16(record + 9, c.nodeId);
        record[11] = uint8_t(count);
        record[12] = 0x5A;  // Nonzero credential generation.
        if (c.role == DeviceRole::GATEWAY) {
            length = 28 + secure::privateKeyBytes + secure::keyBytes * count;
            record[28 + secure::privateKeyBytes - 1] = 1;
            for (uint16_t i = 0; i < count; ++i)
                for (size_t b = 0; b < secure::keyBytes; ++b)
                    record[28 + secure::privateKeyBytes + i * secure::keyBytes + b] = uint8_t(i + 1 + 31 * b);
        } else {
            length = 28 + secure::publicKeyBytes + secure::keyBytes;
            std::memcpy(record + 28, kSoakPublicPoint, secure::publicKeyBytes);
            const uint16_t position = registryPosition(c.nodeId, c.gatewayId);
            for (size_t b = 0; b < secure::keyBytes; ++b)
                record[28 + secure::publicKeyBytes + b] = uint8_t(position + 1 + 31 * b);
        }
        if (profileDigest) {
            std::memcpy(record + length, profileDigest, kNetworkProfileDigestBytes);
            length += kNetworkProfileDigestBytes;
        }
    }
    // The alora_ses namespace (ADR-071): the Gateway session number and a
    // Client's session floor. It survives a node reset, as flash does.
    using Map = std::map<std::string, std::vector<uint8_t>>;
    Map session;
    bool sessionOpen = false;
    bool failSessionWrites = false;
    bool begin(const char* name, bool) override {
        sessionOpen = !std::strcmp(name, "alora_ses");
        return sessionOpen || !std::strcmp(name, "alora_sec");
    }
    size_t getBytesLength(const char* key) override {
        if (!sessionOpen) return length;
        const auto it = session.find(key);
        return it == session.end() ? 0 : it->second.size();
    }
    size_t getBytes(const char* key, void* output, size_t capacity) override {
        if (sessionOpen) {
            const auto it = session.find(key);
            if (it == session.end() || capacity < it->second.size()) return 0;
            std::memcpy(output, it->second.data(), it->second.size());
            return it->second.size();
        }
        if (capacity < length) return 0;
        std::memcpy(output, record, length);
        return length;
    }
    size_t putBytes(const char* key, const void* bytes, size_t size) override {
        if (!sessionOpen || failSessionWrites) return 0;  // Credentials are never written.
        const auto* first = static_cast<const uint8_t*>(bytes);
        session[key].assign(first, first + size);
        return size;
    }
    void end() override { sessionOpen = false; }
};

// Deterministic and unique for every boot in a run, unlike an 8-bit counter.
// A suite whose results depend on the draws sets this to 0 before each test. Else a test depends on those before it.
inline uint32_t soakEntropyCalls = 0;
inline int soakEntropy(void*, unsigned char* out, size_t length) {
    const auto calls = ++soakEntropyCalls;
    for (size_t i = 0; i < length; ++i) out[i] = uint8_t((calls >> (8 * (i % 4))) ^ (i * 29 + 7));
    return 0;
}

}  // namespace adaptive_lora::test::soak
