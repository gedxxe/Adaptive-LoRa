// SPDX-License-Identifier: GPL-3.0-only
#include <Arduino.h>
#include <unity.h>
#include <algorithm>
#include <array>
#include <cctype>
#include <cstring>
#include <memory>
#include <string>
#include <vector>
#include <cmath>
#include <mbedtls/sha256.h>
#include "app/firmware_runtime.h"
#include "common/radio/sx1262_hardware.h"
#include "../support/fake_radio_hardware.h"
#include "../support/fake_radio_transport.h"
#include "../support/link_pair.h"

using namespace adaptive_lora;
using namespace adaptive_lora::multiclient;
using namespace adaptive_lora::secure;
using namespace adaptive_lora::test;

namespace {
constexpr uint8_t publicPoint[publicKeyBytes]{
    0x04, 0x6b, 0x17, 0xd1, 0xf2, 0xe1, 0x2c, 0x42, 0x47, 0xf8, 0xbc, 0xe6, 0xe5,
    0x63, 0xa4, 0x40, 0xf2, 0x77, 0x03, 0x7d, 0x81, 0x2d, 0xeb, 0x33, 0xa0, 0xf4,
    0xa1, 0x39, 0x45, 0xd8, 0x98, 0xc2, 0x96, 0x4f, 0xe3, 0x42, 0xe2, 0xfe, 0x1a,
    0x7f, 0x9b, 0x8e, 0xe7, 0xeb, 0x4a, 0x7c, 0x0f, 0x9e, 0x16, 0x2b, 0xce, 0x33,
    0x57, 0x6b, 0x31, 0x5e, 0xce, 0xcb, 0xb6, 0x40, 0x68, 0x37, 0xbf, 0x51, 0xf5};
uint8_t entropyFixture = 0;
int entropy(void*, unsigned char* out, size_t length) {
    // Deterministic, unique test boots. Production has the ESP32 startup source.
    const uint8_t base = ++entropyFixture;
    for (size_t i = 0; i < length; ++i) out[i] = uint8_t(i + base);
    return 0;
}
int unavailableEntropy(void*, unsigned char*, size_t) { return -1; }

// Clients submit their own samples unless a test selects the synthetic workload.
DeviceConfig config(uint16_t id, Workload workload = Workload::APPLICATION) {
    DeviceConfig c;
    c.role = id == 1 ? DeviceRole::GATEWAY : DeviceRole::CLIENT;
    c.nodeId = id;
    c.workload = workload;
    return adaptive_lora::test::withTestSite(c);
}

struct Storage final : ConfigStorage {
    uint8_t normal[kConfigBlobSize]{};
    uint8_t record[28 + privateKeyBytes + keyBytes * kPopulationLimit]{};
    size_t length = 0;
    bool credential = false;
    bool shortRead = false;
    bool missing = false;
    bool legacyRoleOnly = false;
    explicit Storage(DeviceConfig c, uint16_t count = 1) {
        encodeConfig(c, normal, sizeof(normal));
        std::memcpy(record, "AL07", 4);
        record[4] = uint8_t(c.role);
        put16(record + 5, c.networkId);
        put16(record + 7, c.gatewayId);
        put16(record + 9, c.nodeId);
        record[11] = uint8_t(count);
        record[12] = 0x88;
        if (c.role == DeviceRole::GATEWAY) {
            length = 28 + privateKeyBytes + keyBytes * count;
            record[28 + privateKeyBytes - 1] = 1; // Public test scalar for the curve generator.
            for (uint16_t i = 0; i < count; ++i)
                std::memset(record + 28 + privateKeyBytes + i * keyBytes, i + 1, keyBytes);
        } else {
            length = 28 + publicKeyBytes + keyBytes;
            std::memcpy(record + 28, publicPoint, publicKeyBytes);
            std::memset(record + 28 + publicKeyBytes, c.nodeId - 1, keyBytes);
        }
    }
    // alora_ses holds session order (ADR-071); the only namespace written.
    soak::Credentials::Map sessionValues;
    bool sessionOpen = false;
    bool failSessionWrites = false;
    bool begin(const char* name, bool) override {
        sessionOpen = !std::strcmp(name, "alora_ses");
        if (sessionOpen) return true;
        credential = !std::strcmp(name, "alora_sec");
        return credential ? !missing : (!legacyRoleOnly && !std::strcmp(name, "alora_v7cfg"));
    }
    size_t getBytesLength(const char* key) override {
        if (sessionOpen) {
            const auto it = sessionValues.find(key);
            return it == sessionValues.end() ? 0 : it->second.size();
        }
        return credential ? length : sizeof(normal);
    }
    size_t getBytes(const char* key, void* output, size_t capacity) override {
        if (sessionOpen) {
            const auto it = sessionValues.find(key);
            if (it == sessionValues.end() || capacity < it->second.size()) return 0;
            std::memcpy(output, it->second.data(), it->second.size());
            return it->second.size();
        }
        const size_t size = getBytesLength(nullptr);
        if (capacity < size) return 0;
        std::memcpy(output, credential ? record : normal, size);
        return shortRead && credential ? size - 1 : size;
    }
    size_t putBytes(const char* key, const void* bytes, size_t size) override {
        if (!sessionOpen) {
            TEST_FAIL_MESSAGE("secure startup must never repair or allocate credentials by writing NVS");
            return 0;
        }
        if (failSessionWrites) return 0;
        const auto* first = static_cast<const uint8_t*>(bytes);
        sessionValues[key].assign(first, first + size);
        return size;
    }
    void end() override { sessionOpen = false; credential = false; }
};

// ADR-071, ERR-105: a Gateway numbers its sessions in alora_ses before the
// first Beacon. A reset continues the count. A failed or unreadable save,
// or an exhausted counter, gives no session, so the radio stays silent. A
// provisioned floor starts the count above it.
void gateway_session_numbers_persist_and_fail_closed() {
    Storage storage(config(1), 1);
    SecureLink first;
    TEST_ASSERT_NULL(first.load(storage, config(1), entropy));
    TEST_ASSERT_EQUAL_UINT32(1, first.newBoot(0));
    TEST_ASSERT_EQUAL_UINT32(2, first.newBoot(1));  // Frame-counter renewal.
    SecureLink restarted;
    TEST_ASSERT_NULL(restarted.load(storage, config(1), entropy));
    TEST_ASSERT_EQUAL_UINT32(3, restarted.newBoot(0));
    storage.failSessionWrites = true;
    TEST_ASSERT_EQUAL_UINT32(0, restarted.newBoot(3));
    storage.failSessionWrites = false;
    storage.sessionValues["gateway"] = {1, 2, 3};  // Damaged entry.
    TEST_ASSERT_EQUAL_UINT32(0, restarted.newBoot(3));
    storage.sessionValues["gateway"] = {0xFF, 0xFF, 0xFF, 0xFF};
    TEST_ASSERT_EQUAL_UINT32(0, restarted.newBoot(3));
    storage.sessionValues["gateway"] = {9, 0, 0, 0};  // secure_provision.py --gateway-session-floor 9
    TEST_ASSERT_EQUAL_UINT32(10, restarted.newBoot(3));
    // The generation tag is the SHA-256 prefix that generation.json records.
    uint8_t digest[32];
    TEST_ASSERT_EQUAL_INT(0, mbedtls_sha256(storage.record + 12, epochBytes, digest, 0));
    TEST_ASSERT_EQUAL_HEX32((uint32_t(digest[0]) << 24) | (uint32_t(digest[1]) << 16) | (uint32_t(digest[2]) << 8) |
                            digest[3], restarted.generationTag());
    TEST_ASSERT_NOT_EQUAL(0, restarted.generationTag());
}

// A Client saves its highest confirmed Gateway session and loads it after a
// reset. A lower session never lowers it; a failed save keeps it in RAM and
// reports the failure.
void client_session_floor_survives_a_reset() {
    Storage storage(config(2), 1);
    SecureLink client;
    TEST_ASSERT_NULL(client.load(storage, config(2), entropy));
    TEST_ASSERT_EQUAL_UINT32(0, client.sessionFloor());
    client.confirmSession(5);
    TEST_ASSERT_EQUAL_UINT32(5, client.sessionFloor());
    TEST_ASSERT_TRUE(client.floorPersisted());
    SecureLink restarted;
    TEST_ASSERT_NULL(restarted.load(storage, config(2), entropy));
    TEST_ASSERT_EQUAL_UINT32(5, restarted.sessionFloor());
    restarted.confirmSession(4);
    TEST_ASSERT_EQUAL_UINT32(5, restarted.sessionFloor());
    storage.failSessionWrites = true;
    restarted.confirmSession(6);
    TEST_ASSERT_EQUAL_UINT32(6, restarted.sessionFloor());
    TEST_ASSERT_FALSE(restarted.floorPersisted());
}

// RFC 6979 A.2.5: deterministic ECDSA over P-256 with SHA-256. The signature
// does not depend on the blinding random source. The vectors were checked
// against an independent Python implementation and pyca/cryptography 51.0.0.
void rfc6979_p256_sha256_known_answer() {
    const uint8_t privateKey[32]{0xC9,0xAF,0xA9,0xD8,0x45,0xBA,0x75,0x16,0x6B,0x5C,0x21,0x57,0x67,0xB1,0xD6,0x93,
        0x4E,0x50,0xC3,0xDB,0x36,0xE8,0x9B,0x12,0x7B,0x8A,0x62,0x2B,0x12,0x0F,0x67,0x21};
    const uint8_t publicKey[65]{0x04,
        0x60,0xFE,0xD4,0xBA,0x25,0x5A,0x9D,0x31,0xC9,0x61,0xEB,0x74,0xC6,0x35,0x6D,0x68,
        0xC0,0x49,0xB8,0x92,0x3B,0x61,0xFA,0x6C,0xE6,0x69,0x62,0x2E,0x60,0xF2,0x9F,0xB6,
        0x79,0x03,0xFE,0x10,0x08,0xB8,0xBC,0x99,0xA4,0x1A,0xE9,0xE9,0x56,0x28,0xBC,0x64,
        0xF2,0xF1,0xB2,0x0C,0x2D,0x7E,0x9F,0x51,0x77,0xA3,0xC2,0x94,0xD4,0x46,0x22,0x99};
    const uint8_t sample[64]{0xEF,0xD4,0x8B,0x2A,0xAC,0xB6,0xA8,0xFD,0x11,0x40,0xDD,0x9C,0xD4,0x5E,0x81,0xD6,
        0x9D,0x2C,0x87,0x7B,0x56,0xAA,0xF9,0x91,0xC3,0x4D,0x0E,0xA8,0x4E,0xAF,0x37,0x16,
        0xF7,0xCB,0x1C,0x94,0x2D,0x65,0x7C,0x41,0xD4,0x36,0xC7,0xA1,0xB6,0xE2,0x9F,0x65,
        0xF3,0xE9,0x00,0xDB,0xB9,0xAF,0xF4,0x06,0x4D,0xC4,0xAB,0x2F,0x84,0x3A,0xCD,0xA8};
    const uint8_t test[64]{0xF1,0xAB,0xB0,0x23,0x51,0x83,0x51,0xCD,0x71,0xD8,0x81,0x56,0x7B,0x1E,0xA6,0x63,
        0xED,0x3E,0xFC,0xF6,0xC5,0x13,0x2B,0x35,0x4F,0x28,0xD3,0xB0,0xB7,0xD3,0x83,0x67,
        0x01,0x9F,0x41,0x13,0x74,0x2A,0x2B,0x14,0xBD,0x25,0x92,0x6B,0x49,0xC6,0x49,0x15,
        0x5F,0x26,0x7E,0x60,0xD3,0x81,0x4B,0x4C,0x0C,0xC8,0x42,0x50,0xE4,0x6F,0x00,0x83};
    Crypto signer, verifier;
    TEST_ASSERT_TRUE(signer.begin(true, privateKey, entropy));
    TEST_ASSERT_TRUE(verifier.begin(false, publicKey, entropy));
    uint8_t signature[64]{};
    TEST_ASSERT_TRUE(signer.sign(reinterpret_cast<const uint8_t*>("sample"), 6, signature));
    TEST_ASSERT_EQUAL_UINT8_ARRAY(sample, signature, sizeof(sample));
    TEST_ASSERT_TRUE(verifier.verify(reinterpret_cast<const uint8_t*>("sample"), 6, signature));
    TEST_ASSERT_TRUE(signer.sign(reinterpret_cast<const uint8_t*>("test"), 4, signature));
    TEST_ASSERT_EQUAL_UINT8_ARRAY(test, signature, sizeof(test));
    TEST_ASSERT_TRUE(verifier.verify(reinterpret_cast<const uint8_t*>("test"), 4, signature));
    signature[63] ^= 1;
    TEST_ASSERT_FALSE(verifier.verify(reinterpret_cast<const uint8_t*>("test"), 4, signature));
}

// RFC 4231 test case 2, HMAC-SHA-256 truncated to the 16 B Request tag.
void rfc4231_hmac_sha256_known_answer() {
    const uint8_t expected[16]{0x5b,0xdc,0xc1,0x46,0xbf,0x60,0x75,0x4e,0x6a,0x04,0x24,0x26,0x08,0x95,0x75,0xc7};
    uint8_t tag[16]{};
    TEST_ASSERT_TRUE(mac(reinterpret_cast<const uint8_t*>("Jefe"), 4,
                         reinterpret_cast<const uint8_t*>("what do ya want for nothing?"), 28, tag));
    TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, tag, sizeof(expected));
}

// The DRBG seed passes a stuck and bias check first. A source that repeats
// a byte nine times or fills half a block with one value keeps the radio off.
int stuckEntropy(void*, unsigned char* out, size_t length) { std::memset(out, 0x5A, length); return 0; }
int biasedEntropy(void*, unsigned char* out, size_t length) {
    for (size_t i = 0; i < length; ++i) out[i] = i % 2 ? 0x00 : uint8_t(i);
    return 0;
}
void stuck_or_biased_entropy_keeps_the_radio_off() {
    uint8_t block[48];
    for (size_t i = 0; i < sizeof(block); ++i) block[i] = uint8_t(i * 29 + 7);
    TEST_ASSERT_TRUE(entropyHealthy(block, sizeof(block)));
    TEST_ASSERT_FALSE(entropyHealthy(block, 15));
    std::memset(block + 10, 0xAB, kEntropyRepeatLimit);
    TEST_ASSERT_TRUE(entropyHealthy(block, sizeof(block)));
    block[10 + kEntropyRepeatLimit] = 0xAB;
    TEST_ASSERT_FALSE(entropyHealthy(block, sizeof(block)));
    // 0x12 never occurs at an even index of this pattern below 48.
    for (size_t i = 0; i < sizeof(block); ++i) block[i] = i % 2 ? 0x12 : uint8_t(i * 29 + 7);
    TEST_ASSERT_TRUE(entropyHealthy(block, sizeof(block)));   // Exactly half.
    block[0] = 0x12;
    TEST_ASSERT_FALSE(entropyHealthy(block, sizeof(block)));  // More than half.
    for (auto source : {stuckEntropy, biasedEntropy}) {
        for (uint16_t id : {1, 2}) {
            Storage storage(config(id));
            SecureLink security;
            TEST_ASSERT_EQUAL_STRING("security_unavailable", security.load(storage, config(id), source));
        }
    }
}

void rfc3610_ccm_known_answer() {
    const uint8_t key[]{0xc0,0xc1,0xc2,0xc3,0xc4,0xc5,0xc6,0xc7,0xc8,0xc9,0xca,0xcb,0xcc,0xcd,0xce,0xcf};
    const uint8_t nonce[]{0,0,0,3,2,1,0,0xa0,0xa1,0xa2,0xa3,0xa4,0xa5};
    uint8_t input[31];
    for (uint8_t i = 0; i < sizeof(input); ++i) input[i] = i;
    const uint8_t expected[]{0x58,0x8c,0x97,0x9a,0x61,0xc6,0x63,0xd2,0xf0,0x66,0xd0,0xc2,0xc0,0xf9,0x89,0x80,
        0x6d,0x5f,0x6b,0x61,0xda,0xc3,0x84,0x17,0xe8,0xd1,0x2c,0xfd,0xf9,0x26,0xe0};
    constexpr size_t aad = 8, body = sizeof(input) - aad;
    uint8_t result[sizeof(expected)]{}, opened[body]{};
    TEST_ASSERT_TRUE(ccm(true, key, nonce, input, aad, input + aad, result, body, result + body, 8));
    TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, result, sizeof(result));
    TEST_ASSERT_TRUE(ccm(false, key, nonce, input, aad, result, opened, body, result + body, 8));
    TEST_ASSERT_EQUAL_UINT8_ARRAY(input + aad, opened, body);
    ++result[body];
    TEST_ASSERT_FALSE(ccm(false, key, nonce, input, aad, result, opened, body, result + body, 8));
}

void rfc5869_hkdf_known_answer() {
    uint8_t key[22], salt[13], info[10], out[42];
    std::memset(key, 0x0b, sizeof(key));
    for (uint8_t i = 0; i < sizeof(salt); ++i) salt[i] = i;
    for (uint8_t i = 0; i < sizeof(info); ++i) info[i] = uint8_t(0xf0 + i);
    const uint8_t expected[]{0x3c,0xb2,0x5f,0x25,0xfa,0xac,0xd5,0x7a,0x90,0x43,0x4f,0x64,0xd0,0x36,0x2f,0x2a,
        0x2d,0x2d,0x0a,0x90,0xcf,0x1a,0x5a,0x4c,0x5d,0xb0,0x2d,0x56,0xec,0xc4,0xc5,0xbf,
        0x34,0x00,0x72,0x08,0xd5,0xb8,0x87,0x18,0x58,0x65};
    TEST_ASSERT_TRUE(hkdf(key, sizeof(key), salt, sizeof(salt), info, sizeof(info), out, sizeof(out)));
    TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, out, sizeof(out));
}

void failed_read_and_invalid_provisioning_keep_radio_off() {
    for (auto fault : {0, 1, 2, 3, 4}) {
        Storage storage(config(1));
        storage.missing = fault == 0;
        storage.shortRead = fault == 1;
        if (fault == 2) storage.record[6] ^= 1;
        storage.legacyRoleOnly = fault == 4;
        FakeRadioHardware radio;
        FirmwareRuntime runtime(storage, radio, nullptr, nullptr, nullptr,
                                fault == 3 ? unavailableEntropy : entropy);
        runtime.setup();
        runtime.loop();
        const uint8_t sample = 1;
        TEST_ASSERT_EQUAL_INT(int(SubmitResult::INACTIVE), int(runtime.submitPayload(&sample, 1)));
        TEST_ASSERT_EQUAL_UINT(0, radio.count(HardwareCall::BEGIN));
    }
    Storage provisioned(config(2));
    FakeRadioHardware radio;
    FirmwareRuntime runtime(provisioned, radio, nullptr, nullptr, nullptr, entropy);
    runtime.setup();
    const uint8_t sample = 1;
    TEST_ASSERT_EQUAL_UINT(1, radio.count(HardwareCall::BEGIN));
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(runtime.submitPayload(&sample, 1)));
}

void serial_probe_requires_a_provisioned_client_and_preserves_pending_payload() {
    for (uint16_t id : {1, 2, 3}) {
        Serial.reset();
        host_clock::set(0);
        Storage storage(config(id == 1 ? 1 : 2));
        storage.missing = id == 3;
        FakeRadioHardware radio;
        FirmwareRuntime runtime(storage, radio, nullptr, nullptr, nullptr, entropy);
        runtime.setup();
        for (unsigned i = 0; i < 100; ++i) runtime.loop();
        constexpr char commands[] = "probe\nprobe\nstatus\n";
        TEST_ASSERT_TRUE(Serial.inject(commands, sizeof(commands) - 1));
        for (unsigned i = 0; i < 100; ++i) runtime.loop();
        const auto& output = Serial.output;
        if (id == 2) {
            TEST_ASSERT_TRUE(output.find("result=queued") != std::string::npos);
            TEST_ASSERT_TRUE(output.find("result=busy") != std::string::npos);
            TEST_ASSERT_TRUE(output.find("payload_pending=1,auto_sample=0") != std::string::npos);
            const uint8_t sample = 1;
            TEST_ASSERT_EQUAL_INT(int(SubmitResult::BUSY), int(runtime.submitPayload(&sample, 1)));
        } else {
            TEST_ASSERT_TRUE(output.find("result=inactive") != std::string::npos);
            TEST_ASSERT_TRUE(output.find("payload_pending=0,auto_sample=0") != std::string::npos);
        }
    }
}

// Fixture secrets as text and as hex. Storage gives Client 2 and the first
// Gateway entry the pair key 01..01, and the Client the public test point.
constexpr const char* kFixtureSecrets[] = {
    "01010101010101010101010101010101", "046b17d1f2e12c4247f8bce6e563a440", "Bata", "42617461", "42 61 74 61",
    "Adaptive-LoRa secure link probe!", "4164617074697665"};

std::string lowerCase(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    return text;
}

void assertNoSecrets(const std::string& output) {
    const auto lower = lowerCase(output);
    for (const char* secret : kFixtureSecrets)
        TEST_ASSERT_TRUE_MESSAGE(lower.find(lowerCase(secret)) == std::string::npos, secret);
}

// AGENTS.md: the firmware never logs credential or payload bytes. Status,
// configuration, probes, delivery, retries and link samples on both roles
// stay free of the fixture key, the public point and the sample bytes.
void secure_logs_carry_no_payload_or_credential_bytes() {
    for (uint16_t id : {1, 2}) {
        Serial.reset();
        host_clock::set(0);
        Storage storage(config(id));
        FakeRadioHardware radio;
        FirmwareRuntime runtime(storage, radio, nullptr, nullptr, nullptr, entropy);
        runtime.setup();
        constexpr char commands[] = "status\nconfig show\nprobe\nstatus\nhelp\n";
        TEST_ASSERT_TRUE(Serial.inject(commands, sizeof(commands) - 1));
        for (unsigned i = 0; i < 100; ++i) runtime.loop();
        TEST_ASSERT_TRUE(Serial.output.find("event=STATUS") != std::string::npos);
        assertNoSecrets(Serial.output);
    }
    LinkPair pair(1, nullptr, nullptr);
    std::string output;
    pair.serialCapture = [&](size_t, const std::string& line) { output += line; };
    const uint8_t sample[] = {'B','a','t','a'};
    TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(pair.client().port->submit(sample, sizeof(sample))));
    pair.runFrames(4);
    TEST_ASSERT_TRUE(output.find("event=V8_DATA_RX") != std::string::npos);
    assertNoSecrets(output);
}

void radio_stages_secure_packet_and_propagates_bounded_launch_failure() {
    auto& calls = host_adapter::state();
    calls = {};
    Sx1262Hardware chip;
    uint8_t bytes[maxPacket]{};
    calls.codes[host_adapter::TX] = -123;
    TEST_ASSERT_EQUAL_INT(-123, chip.startTransmit(bytes, sizeof(bytes)));
    TEST_ASSERT_EQUAL_UINT(0, calls.calls[host_adapter::SET_TX]);
    calls.codes[host_adapter::TX] = 0;
    calls.busyHigh = true;
    TEST_ASSERT_EQUAL_INT(RADIOLIB_ERR_SPI_CMD_TIMEOUT, chip.startTransmit(bytes, sizeof(bytes)));
    TEST_ASSERT_EQUAL_UINT(0, calls.calls[host_adapter::SET_TX]);
    calls.busyHigh = false;
    calls.codes[host_adapter::SET_TX] = -456;
    TEST_ASSERT_EQUAL_INT(-456, chip.startTransmit(bytes, sizeof(bytes)));
    TEST_ASSERT_EQUAL_UINT(1, calls.calls[host_adapter::SET_TX]);
    TEST_ASSERT_EQUAL_UINT(maxPacket, calls.txLength);
    TEST_ASSERT_EQUAL_UINT(RADIOLIB_SX126X_CMD_SET_TX, calls.spiCommand);
    TEST_ASSERT_EQUAL_UINT(kTxTimeoutUs * uint64_t(64) / 1000, calls.hardwareTxTicks);
}

void secure_beacon_preparation_overrun_does_not_issue_set_tx() {
    for (const auto slowCall : {host_adapter::STANDBY, host_adapter::TX}) {
        auto& calls = host_adapter::state();
        calls = {};
        Sx1262Hardware chip;
        RadioDriver driver(chip);
        TEST_ASSERT_EQUAL_INT(0, driver.begin({}));
        const auto device = config(1);
        Storage storage(device, 1);
        SecureLink security;
        TEST_ASSERT_NULL(security.load(storage, device, entropy));
        PayloadPort payload;
        SerialLogger log;
        MulticlientLink gateway(device, driver, log, payload, 1, 32, security);

        host_clock::set(0);
        gateway.update(0, {});
        const uint64_t firstBeacon = kAdaptivePeriodUs + kSlotGuardUs;  // Quiet period after a new session.
        // The Gateway signs the Beacon ahead of its lattice point (ADR-069),
        // then prepares the radio at the lattice point.
        host_clock::set(firstBeacon - beacon_frame::kPrepareUs - kRetuneLeadUs);
        gateway.update(host_clock::value(), {});
        TEST_ASSERT_EQUAL_UINT(0, calls.calls[host_adapter::TX]);
        calls.delayUs[slowCall] = kBeaconLaunchUs;
        host_clock::set(firstBeacon);
        gateway.update(firstBeacon, {});
        TEST_ASSERT_EQUAL_UINT(slowCall == host_adapter::TX ? 1 : 0, calls.calls[host_adapter::TX]);
        TEST_ASSERT_EQUAL_UINT(0, calls.calls[host_adapter::SET_TX]);
        TEST_ASSERT_TRUE(driver.receiving());

        calls.delayUs[slowCall] = 0;
        host_clock::set(firstBeacon + kAdaptivePeriodUs - beacon_frame::kPrepareUs - kRetuneLeadUs);
        gateway.update(host_clock::value(), {});
        host_clock::set(firstBeacon + kAdaptivePeriodUs);
        gateway.update(host_clock::value(), {});
        TEST_ASSERT_EQUAL_UINT(1, calls.calls[host_adapter::SET_TX]);
        TEST_ASSERT_TRUE(driver.transmitting());
    }
}

void scheduled_set_tx_rechecks_deadline_after_rf_switch() {
    auto& calls = host_adapter::state();
    calls = {};
    Sx1262Hardware chip;
    uint8_t bytes[maxPacket]{};
    constexpr uint64_t deadline = 1000;
    for (const auto afterSwitch : {deadline - 1, deadline, deadline + 1}) {
        calls.calls[host_adapter::SET_TX] = 0;
        host_clock::set(1);
        calls.delayUs[host_adapter::RF_SWITCH] = afterSwitch - 1;
        TEST_ASSERT_EQUAL_INT(afterSwitch < deadline ? 0 : radio_status::txLaunchExpired,
                              chip.startTransmit(bytes, sizeof(bytes), deadline));
        TEST_ASSERT_EQUAL_UINT(afterSwitch < deadline ? 1 : 0, calls.calls[host_adapter::SET_TX]);
    }
    calls = {};
}

void scheduled_set_tx_does_not_request_radiolib_busy_wait() {
    auto& calls = host_adapter::state();
    calls = {};
    Sx1262Hardware chip;
    uint8_t bytes[maxPacket]{};
    host_clock::set(1);
    TEST_ASSERT_EQUAL_INT(0, chip.startTransmit(bytes, sizeof(bytes), 1000));
    TEST_ASSERT_EQUAL_UINT(1, calls.calls[host_adapter::SET_TX]);
    TEST_ASSERT_FALSE(calls.spiWaitForGpio);
    TEST_ASSERT_EQUAL_INT(0, chip.startTransmit(bytes, sizeof(bytes)));
    TEST_ASSERT_TRUE(calls.spiWaitForGpio);
}
}

void randomized_secure_soak_keeps_slots_and_ack_meaning() {
    const ScheduleMode modes[] = {ScheduleMode::ADAPTIVE, ScheduleMode::ROTATION};
    for (uint32_t seed = 21; seed <= 23; ++seed) {
        soak::Settings settings;
        settings.seed = seed;
        settings.mode = modes[seed % 2];
        settings.clients = seed == 22 ? 8 : 12;
        settings.registered = seed == 22 ? 8 : 16;
        settings.frames = 60;
        soak::Network network(settings);
        network.run();
        network.report("secure");
        TEST_ASSERT_GREATER_THAN_UINT(0, network.deliveries());
    }
    // Frequent resets exercise epoch changes, stale Beacons and DATA identities.
    for (uint32_t seed = 121; seed <= 123; ++seed) {
        soak::Settings settings;
        settings.seed = seed;
        settings.mode = modes[seed % 2];
        settings.clients = 8;
        settings.registered = 8;
        settings.frames = 60;
        settings.controlLossPerMille = 150;
        settings.dataLossPerMille = 200;
        settings.stallPerMille = 1;
        settings.maxStallUs = 300000;
        settings.clientRebootPerMille = 40;
        settings.gatewayRebootPerMille = 40;
        settings.outagePerMille = 40;
        settings.refusePerMille = 30;
        soak::Network network(settings);
        network.run();
        network.report("secure_harsh");
    }
}

void full_secure_registry_serves_and_confirms_all_128_clients() {
    soak::Settings settings;
    settings.seed = 228;
    settings.mode = ScheduleMode::ROTATION;
    settings.clients = settings.registered = kPopulationLimit;
    settings.controlLossPerMille = settings.dataLossPerMille = 0;
    settings.stallPerMille = settings.refusePerMille = 0;
    settings.clientRebootPerMille = settings.gatewayRebootPerMille = 0;
    settings.mobilityPerMille = settings.outagePerMille = 0;
    settings.frames = 72;
    settings.tickUs = 10000;
    soak::Network network(settings);
    network.run();
    network.report("secure_128_ideal");
    TEST_ASSERT_EQUAL_UINT(0, network.clientsWithoutDelivery());
    for (uint16_t i = 0; i < kPopulationLimit; ++i)
        TEST_ASSERT_GREATER_THAN_UINT(0, network.client(i).accepted);
}

// The full v8 registry with loss, stalls, refusals, resets and changing
// links. Checks the calendar, authentication and ACK invariants.
void randomized_128_client_secure_rotation_keeps_invariants() {
    soak::Settings settings;
    settings.seed = 231;
    settings.mode = ScheduleMode::ROTATION;
    settings.tickUs = 10000;
    settings.clients = kPopulationLimit;
    settings.registered = kPopulationLimit;
    settings.frames = 60;
    soak::Network network(settings);
    network.run();
    network.report("secure_128_harsh");
    TEST_ASSERT_GREATER_THAN_UINT(0, network.deliveries());
}

// Stationary Clients with fixed DATA SF floors drawn from a site survey
// (55% SF7, 20% SF8, 17% SF9, 8% SF10), 4% control and 6% DATA loss and loop
// stalls. Each run observes first delivery separately at all four DATA SFs.
struct FloorResult {
    unsigned clients[4]{};
    unsigned waiting[4]{};
    uint32_t latestFirst[4]{};  // Latest first delivery among Clients that delivered.
};

FloorResult stationarySweep(uint32_t seed, ScheduleMode mode, unsigned frames) {
    soak::Settings settings;
    settings.seed = seed;
    settings.mode = mode;
    settings.tickUs = 10000;
    settings.clients = kPopulationLimit;
    settings.registered = kPopulationLimit;
    settings.stationaryFloors = true;
    settings.mobilityPerMille = settings.outagePerMille = 0;
    settings.clientRebootPerMille = settings.gatewayRebootPerMille = 0;
    settings.frames = frames;
    soak::Network network(settings);
    network.run();
    network.report("secure_128_stationary");
    FloorResult result;
    for (uint16_t i = 0; i < kPopulationLimit; ++i) {
        const auto& client = network.client(i);
        const unsigned floor = client.minSf - kBaseSf;
        TEST_ASSERT_TRUE(floor < 4);
        ++result.clients[floor];
        uint32_t first = 0;
        if (!network.firstDelivery(client.id, first)) ++result.waiting[floor];
        else result.latestFirst[floor] = std::max(result.latestFirst[floor], first + 1);
    }
    std::printf("STATIONARY,seed=%lu,mode=%s,frames=%u", static_cast<unsigned long>(seed),
                scheduleModeName(mode), frames);
    for (unsigned floor = 0; floor < 4; ++floor)
        std::printf(",sf%u=%u/%u/%lu", kBaseSf + floor, result.clients[floor], result.waiting[floor],
                    static_cast<unsigned long>(result.latestFirst[floor]));
    std::printf("\n");
    return result;
}

// Each Client must deliver within kStationaryFrames, including SF10 Clients.
constexpr unsigned kStationaryFrames = 144;  // 36 min at 15 s per frame.
void stationary_128_client_registry_reaches_every_client() {
    const auto result = stationarySweep(42, ScheduleMode::ADAPTIVE, kStationaryFrames);
    for (unsigned floor = 0; floor < 4; ++floor) {
        TEST_ASSERT_GREATER_THAN_UINT(0, result.clients[floor]);
        TEST_ASSERT_EQUAL_UINT_MESSAGE(0, result.waiting[floor], "A Client never delivered");
    }
}

#if defined(ADAPTIVE_LORA_LONG_SOAK)
// Opt-in ERR-095 evidence: the stationary case over seeds 41-48 and both modes, printed per SF floor as clients/waiting/latest first-delivery frame.
// ADAPTIVE_LORA_LONG_SOAK=1 runs every seed, a value from 41 to 48 runs that
// seed alone so the sweep can be split across processes. The opt-in build
// runs only this case.
static_assert(ADAPTIVE_LORA_LONG_SOAK == 1 || (ADAPTIVE_LORA_LONG_SOAK >= 41 && ADAPTIVE_LORA_LONG_SOAK <= 48),
              "ADAPTIVE_LORA_LONG_SOAK must be 1 or a seed from 41 to 48");
void long_stationary_sweep_reaches_every_client() {
    const uint32_t first = ADAPTIVE_LORA_LONG_SOAK == 1 ? 41 : ADAPTIVE_LORA_LONG_SOAK;
    const uint32_t last = ADAPTIVE_LORA_LONG_SOAK == 1 ? 48 : ADAPTIVE_LORA_LONG_SOAK;
    unsigned waiting = 0;
    for (uint32_t seed = first; seed <= last; ++seed) {
        for (const auto mode : {ScheduleMode::ADAPTIVE, ScheduleMode::ROTATION}) {
            const auto result = stationarySweep(seed, mode, kStationaryFrames);
            for (unsigned floor = 0; floor < 4; ++floor) waiting += result.waiting[floor];
        }
    }
    TEST_ASSERT_EQUAL_UINT_MESSAGE(0, waiting, "A Client never delivered");
}
#endif

// Wire v7 integration cases superseded by v8. Pure v7 model tests remain.
// secure_exchange_and_retry_reuse_ciphertext: Replaced by v8 nonce/round-trip and lost-ACK tests. DATA is freshly sealed on a later frame.
// gateway_without_airtime_defers_the_beacon: Ported to runtime duty-window and pair admission checks.
// asymmetric_loss_keeps_other_client_and_never_invents_an_ack: Ported to v8 randomized soak with a per-sample ACK oracle.
// client_without_airtime_withholds_its_request: Request removed. Ported to DATA admission in the wire-v8 pair suite.
// measured_signing_delay_allows_signed_control_and_retries: Beacon is the sole signed control. Covered by the staged Beacon deadline test.
// signed_retry_grant_recovers_from_failed_primary_launch: Retry Grant removed. Later opportunities are checked by recovery tests.
// signed_second_bitmap_is_applied_on_the_first_poll_after_a_stall: Second bitmap removed. Lost Beacon feedback is checked by pair tests.
// secure_continuous_reports_resume_after_beacon_blackout: Ported to fault injection and restart soak.
// eight_secure_clients_continue_through_grant_and_bitmap_loss: Grant removed. Soak keeps control and DATA loss.
// altered_beacon_request_grant_ack_and_data_are_rejected: Ported to the v8 authenticated envelope and fuzz tests.
// default_secure_client_requests_32_bytes_without_serial_input: Request removed. Ported to the runtime synthetic sampler test.
// gateway_grant_failures_keep_an_active_clients_sf_trial: Grant and v7 ADR trial removed. Shared DATA SNR policy is checked separately.
// missed_sf10_grant_keeps_a_fresh_sessions_trial: Grant and v7 ADR trial removed.
// first_data_sf_follows_the_request_start_option: Request-SF option removed. Shared link policy chooses DATA SF.
// sf10_client_keeps_its_requests_when_sf9_stops_reaching_the_gateway: Request removed. Mixed SF soak requires SF10 delivery.
// client_beyond_sf9_uplink_joins_through_an_sf10_request_slot: Request removed. Mixed SF soak requires SF10 delivery.
// fresh_client_heard_in_a_boosted_slot_skips_the_climb: Request boost removed. Shared link policy learns from DATA.
// idle_client_with_a_strong_request_keeps_its_sf: Request removed. Empty clients stay silent.
// missed_beacon_launch_does_not_spend_request_hold: Request hold removed. Gateway timing still skips missed lattice points.
// only_on_time_beacon_completions_age_a_silent_position: Ported to the shared calendar and soak checks.
// returning_client_resumes_its_confirmed_sf_after_an_outage: Confirmed v7 ADR state removed. Outages are checked by v8 soak.
// strong_client_keeps_sf7_after_a_lost_first_grant: Grant removed. DATA SNR field controls SF.
// fresh_client_with_a_thin_margin_climbs_after_one_miss: One-miss policy removed. Shared outer loop and probing are used.
// gateway_stall_across_a_primary_slot_does_not_train_adr: In-frame primary removed. Slot readiness guards proven losses.
// lower_sf_trial_expires_without_a_receipt: Trial and later receipt removed under the shared DATA SNR policy.
// missed_beacon_launch_does_not_age_an_sf_trial: v7 ADR trial removed.
// outage_during_a_downshift_trial_returns_to_the_previous_sf: v7 ADR trial and rollback removed.
// secure_display_distinguishes_beacon_sync_and_exchange_age: Ported to display tests for Beacon sync and DATA feedback.
// old_grant_cannot_activate_a_restarted_client: Grant removed. Ported to replayed Beacon pair test.
// wire_shape_and_gateway_restart_reject_old_requests: Request removed. DATA context and epoch checked in v8 security tests.
// data_rejects_each_altered_byte_and_all_short_lengths: Ported to the v8 fuzz suite.
// restored_credentials_negotiate_fresh_keys_after_both_reboot: Ported to boot persistence and session renewal tests.
// tentative_epoch_does_not_clear_confirmed_delivery: Ported to replayed Beacon pair and last-TX tuple checks.
// wrong_and_revoked_client_credentials_are_rejected: Moved to wire-v8 security tests.
// last_registered_client_waits_and_delivers_on_its_group: Ported to the full-registry v8 soak.
// missed_crypto_deadline_does_not_start_radio_tx: Preserved by Beacon preparation and radio deadline tests.
// capacity_accounts_for_each_secure_frame_and_guard: Ported to shared Beacon calendar tests.
// single_client_closed_form_matches_reservation: Pure v7 reservation remains covered by baseline tests.
// secure_reservation_matches_the_published_model: Pure v7 reservation remains covered by baseline tests.

void setUp() { Serial.output.clear(); }
void tearDown() {}

int main() {
    UNITY_BEGIN();
#if defined(ADAPTIVE_LORA_LONG_SOAK)
    RUN_TEST(long_stationary_sweep_reaches_every_client);
    return UNITY_END();
#endif
    RUN_TEST(rfc3610_ccm_known_answer);
    RUN_TEST(rfc6979_p256_sha256_known_answer);
    RUN_TEST(rfc4231_hmac_sha256_known_answer);
    RUN_TEST(stuck_or_biased_entropy_keeps_the_radio_off);
    RUN_TEST(gateway_session_numbers_persist_and_fail_closed);
    RUN_TEST(client_session_floor_survives_a_reset);
    RUN_TEST(rfc5869_hkdf_known_answer);
    RUN_TEST(failed_read_and_invalid_provisioning_keep_radio_off);
    RUN_TEST(serial_probe_requires_a_provisioned_client_and_preserves_pending_payload);
    RUN_TEST(secure_logs_carry_no_payload_or_credential_bytes);
    RUN_TEST(radio_stages_secure_packet_and_propagates_bounded_launch_failure);
    RUN_TEST(secure_beacon_preparation_overrun_does_not_issue_set_tx);
    RUN_TEST(scheduled_set_tx_rechecks_deadline_after_rf_switch);
    RUN_TEST(scheduled_set_tx_does_not_request_radiolib_busy_wait);
    RUN_TEST(randomized_secure_soak_keeps_slots_and_ack_meaning);
    RUN_TEST(full_secure_registry_serves_and_confirms_all_128_clients);
    RUN_TEST(randomized_128_client_secure_rotation_keeps_invariants);
    RUN_TEST(stationary_128_client_registry_reaches_every_client);
    return UNITY_END();
}
