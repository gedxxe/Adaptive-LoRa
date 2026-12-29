// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#pragma once
#include <array>
#include <cstring>
#include "app/secure_link.h"
#include "../../../test/support/rf_test_site.h"

namespace adaptive_lora::fuzz {
using namespace multiclient;

inline DeviceConfig device(DeviceRole role) {
    DeviceConfig config;
    config.role = role;
    config.nodeId = role == DeviceRole::GATEWAY ? 1 : 2;
    config.site = test::attenuatedSite();
    return config;
}

inline int fixtureEntropy(void*, unsigned char* out, size_t length) {
    for (size_t i = 0; i < length; ++i) out[i] = uint8_t(29 * i + 7);
    return 0;
}

// Synthetic AL07 and AL08 test records. Scalar 1 and its public curve generator
// are public test values. The generation and peer keys are fixtures too.
struct CredentialFixture {
    static constexpr size_t prefix = 28;
    std::array<uint8_t, prefix + secure::privateKeyBytes + kPopulationLimit * secure::keyBytes +
        kNetworkProfileDigestBytes> bytes{};
    size_t length;

    CredentialFixture(const DeviceConfig& config, uint16_t count, bool bound = false) {
        std::memcpy(bytes.data(), bound ? "AL08" : "AL07", 4);
        bytes[4] = uint8_t(config.role);
        put16(bytes.data() + 5, config.networkId);
        put16(bytes.data() + 7, config.gatewayId);
        put16(bytes.data() + 9, config.nodeId);
        bytes[11] = uint8_t(count);
        bytes[12] = 0x5A;
        size_t keyOffset;
        uint16_t slots;
        if (config.role == DeviceRole::GATEWAY) {
            keyOffset = prefix + secure::privateKeyBytes;
            bytes[keyOffset - 1] = 1;
            slots = count;
        } else {
            constexpr uint8_t generator[secure::publicKeyBytes]{
                0x04, 0x6b, 0x17, 0xd1, 0xf2, 0xe1, 0x2c, 0x42, 0x47, 0xf8, 0xbc, 0xe6, 0xe5,
                0x63, 0xa4, 0x40, 0xf2, 0x77, 0x03, 0x7d, 0x81, 0x2d, 0xeb, 0x33, 0xa0, 0xf4,
                0xa1, 0x39, 0x45, 0xd8, 0x98, 0xc2, 0x96, 0x4f, 0xe3, 0x42, 0xe2, 0xfe, 0x1a,
                0x7f, 0x9b, 0x8e, 0xe7, 0xeb, 0x4a, 0x7c, 0x0f, 0x9e, 0x16, 0x2b, 0xce, 0x33,
                0x57, 0x6b, 0x31, 0x5e, 0xce, 0xcb, 0xb6, 0x40, 0x68, 0x37, 0xbf, 0x51, 0xf5};
            std::memcpy(bytes.data() + prefix, generator, sizeof(generator));
            keyOffset = prefix + sizeof(generator);
            slots = 1;
        }
        for (uint16_t slot = 0; slot < slots; ++slot)
            for (size_t i = 0; i < secure::keyBytes; ++i)
                bytes[keyOffset + slot * secure::keyBytes + i] = uint8_t(slot + 1 + 31 * i);
        length = keyOffset + slots * secure::keyBytes;
        if (bound) {
            uint8_t digest[kNetworkProfileDigestBytes]{};
            if (networkProfileDigest(config, digest)) std::memcpy(bytes.data() + length, digest, sizeof(digest));
            length += sizeof(digest);
        }
    }
};

class Storage final : public ConfigStorage {
public:
    Storage(const uint8_t* record, size_t length) : record_(record), length_(length) {}
    explicit Storage(const CredentialFixture& fixture) : Storage(fixture.bytes.data(), fixture.length) {}

    bool begin(const char* name, bool readOnly) override {
        session_ = !std::strcmp(name, "alora_ses");
        writable_ = session_ && !readOnly;
        return session_ || (readOnly && !std::strcmp(name, "alora_sec"));
    }
    size_t getBytesLength(const char* key) override {
        if (session_) {
            if (!std::strcmp(key, "gateway")) return counterLength_;
            return !std::strcmp(key, "boot_v8") ? bootLength_ : 0;
        }
        return !std::strcmp(key, "v7") ? length_ : 0;
    }
    size_t getBytes(const char* key, void* out, size_t capacity) override {
        const size_t size = getBytesLength(key);
        if (!size || size > capacity) return 0;
        std::memcpy(out, session_ ? (!std::strcmp(key, "boot_v8") ? boot_ : counter_) : record_, size);
        return size;
    }
    size_t putBytes(const char* key, const void* in, size_t size) override {
        ++writes;
        if (!writable_) return 0;
        if (!std::strcmp(key, "boot_v8") && size == sizeof(boot_)) {
            std::memcpy(boot_, in, size);
            bootLength_ = size;
            return size;
        }
        if (std::strcmp(key, "gateway") || size != sizeof(counter_)) return 0;
        std::memcpy(counter_, in, size);
        counterLength_ = size;
        return size;
    }
    void end() override { session_ = writable_ = false; }

    unsigned writes = 0;

private:
    const uint8_t* record_;
    size_t length_;
    bool session_ = false;
    bool writable_ = false;
    uint8_t counter_[4]{};
    uint8_t boot_[8]{};
    size_t bootLength_ = 0;
    size_t counterLength_ = 0;
};
}
