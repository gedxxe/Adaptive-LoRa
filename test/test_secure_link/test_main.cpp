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
#include "../support/soak_network.h"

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
    uint8_t epoch[epochBytes];
    std::memset(epoch, 7, sizeof(epoch));
    client.acceptBeacon(epoch, 1);
    TEST_ASSERT_TRUE(client.confirmGrant(1, 5));
    TEST_ASSERT_EQUAL_UINT32(5, client.sessionFloor());
    TEST_ASSERT_TRUE(client.floorPersisted());
    SecureLink restarted;
    TEST_ASSERT_NULL(restarted.load(storage, config(2), entropy));
    TEST_ASSERT_EQUAL_UINT32(5, restarted.sessionFloor());
    std::memset(epoch, 8, sizeof(epoch));
    restarted.acceptBeacon(epoch, 1);
    TEST_ASSERT_TRUE(restarted.confirmGrant(1, 4));
    TEST_ASSERT_EQUAL_UINT32(5, restarted.sessionFloor());
    storage.failSessionWrites = true;
    std::memset(epoch, 9, sizeof(epoch));
    restarted.acceptBeacon(epoch, 1);
    TEST_ASSERT_TRUE(restarted.confirmGrant(1, 6));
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

struct Peer {
    const DeviceConfig device;
    Storage storage;
    SecureLink security;
    FakeRadioTransport radio;
    SerialLogger log;
    PayloadPort payload;
    MulticlientLink link;
    Peer(uint16_t id, PayloadPort::Receiver receiver = nullptr, void* context = nullptr, uint16_t count = 1)
        : device(config(id)), storage(device, count), payload(receiver, context),
          link(device, radio, log, payload, count, 32, security) {
        TEST_ASSERT_NULL(security.load(storage, device, entropy));
        log.begin(device);
    }
};

// The Request SF that a captured Beacon gives its first roster position.
uint8_t get8Roster(const CapturedPacket& beacon) {
    return (beacon.bytes[kHeaderSize + 7] & kRequestSfFlag) ? phy::maxDataSf : kControlSf;
}

struct Network {
    unsigned deliveries = 0;
    uint8_t sampleBytes = 4;
    bool losePrimary = false;
    bool failPrimaryLaunch = false;
    bool stallAcrossFirstFeedback = false;
    bool clientPaused = false;
    bool clientOutOfRange = false;     // No packet passes between the first Client and the Gateway.
    uint8_t clientMinSf = kBaseSf;     // Client DATA below this SF never reaches the Gateway.
    uint8_t requestMinSf = kBaseSf;    // Client Requests below this SF never reach the Gateway (ERR-102).
    float requestSnr = kAdrMissingSnr; // SNR the Gateway measures on the Client's Request.
    float dataSnr = kAdrMissingSnr;    // SNR the Gateway measures on the Client's DATA.
    unsigned skipGrants = 0;           // Frames in which the Gateway sleeps through its Grant slot.
    unsigned dropGrants = 0;           // Grants the first Client misses.
    unsigned stallPrimaryRx = 0;       // Frames in which the Gateway stalls from its Grant to the end of the first Client's primary DATA.
    bool gatewayStalled = false;
    uint64_t gatewayResumeAt = 0;
    bool keepOutput = false;           // Collect the serial output of every peer in output.
    std::string output;
    std::vector<uint8_t> clientDataSf;  // SF of each DATA attempt by the first Client.
    std::vector<uint8_t> clientRequestSf;  // SF of each Request by the first Client.
    MessageType tamper = MessageType::NONE;
    MessageType dropForFirstClient = MessageType::NONE;
    MessageType dropFromFirstClient = MessageType::NONE;
    Peer gateway;
    Peer client;
    std::array<std::unique_ptr<Peer>, kMaxClients - 1> otherClients;
    std::array<uint64_t, kMaxClients - 1> peerFreeAt{};
    std::array<unsigned, kMaxClients> deliveriesByClient{};
    std::array<uint32_t, kMaxClients> lastDeliveryFrame{};
    // A Gateway session listens for one period and a guard before the first
    // lattice point, and signs each Beacon kBeaconSealLeadUs ahead of its
    // lattice point (ADR-069). The constructor and frame() stop just before
    // that frame start work, so a test sees the finished frame and can set
    // conditions before the next one begins.
    static constexpr uint64_t kFirstFrameWork = kAdaptivePeriodUs + kSlotGuardUs - kBeaconSealLeadUs;
    Network(uint16_t count = 1, uint16_t id = 2) : gateway(1, accept, this, count), client(id, nullptr, nullptr, count) {
        for (; now < kFirstFrameWork; now += 2000) tick();
    }
    CapturedPacket beacon, grant, request, data, ack;
    unsigned dataAttempts = 0;
    uint64_t now = 0;
    uint64_t txEnd = 0;
    uint64_t clientFreeAt = 0;
    bool grantSent = false;
    uint32_t signingDelay = 0;
    uint32_t verificationDelay = 0;
    uint32_t beaconCompletionDelay = 0;
    Peer* sender = nullptr;
    static bool accept(void* context, const PayloadDelivery& data) {
        auto& net = *static_cast<Network*>(context);
        TEST_ASSERT_EQUAL_UINT8(net.sampleBytes, data.size);
        TEST_ASSERT_EQUAL_UINT8(0x42, data.bytes[0]);
        if (data.source >= 2 && data.source < 2 + kMaxClients) {
            const auto index = data.source - 2;
            TEST_ASSERT_NOT_EQUAL(net.lastDeliveryFrame[index], data.frame);
            net.lastDeliveryFrame[index] = data.frame;
            ++net.deliveriesByClient[index];
        }
        ++net.deliveries;
        return true;
    }
    void submit() {
        submit(client);
    }
    void submit(Peer& peer) {
        const uint8_t sample[32]{0x42, 0x61, 0x74, 0x61};
        TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(peer.payload.submit(sample, sampleBytes)));
    }
    void tick() {
        host_clock::set(now);
        std::array<Peer*, kMaxClients + 1> peers{&gateway, &client};
        for (size_t i = 0; i < otherClients.size(); ++i)
            peers[i + 2] = otherClients[i].get();
        RadioEvent events[kMaxClients + 1];
        if (sender && now >= txEnd) {
            auto packet = sender->radio.lastTx;
            const auto type = MessageType(packet.bytes[3]);
            const auto source = std::find(peers.begin(), peers.end(), sender) - peers.begin();
            events[source] = sender->radio.completeTx();
            const bool firstBitmap = type == MessageType::ACK_BITMAP && get16(packet.bytes + 20) == 0;
            const bool drop = (source == 1 && type == MessageType::DATA && losePrimary && dataAttempts == 1) ||
                (firstBitmap && stallAcrossFirstFeedback);
            if (type == MessageType::ACK_BITMAP && stallAcrossFirstFeedback)
                clientPaused = firstBitmap;
            if (type == tamper) ++packet.bytes[packet.length - 1];
            for (size_t i = 0; i < peers.size(); ++i) {
                auto* receiver = peers[i];
                if (drop || !receiver || (source == 0) == (i == 0) ||
                    (i == 1 && type == dropForFirstClient) || (clientOutOfRange && (i == 1 || source == 1))) continue;
                if (i == 0 && source == 1 && type == dropFromFirstClient) continue;
                if (i == 0 && source == 1 && type == MessageType::DATA && sender->radio.sf < clientMinSf) continue;
                if (i == 0 && source == 1 && type == MessageType::PAYLOAD_REQUEST && sender->radio.sf < requestMinSf)
                    continue;
                if (i == 1 && type == MessageType::SLOT_GRANT && dropGrants) { --dropGrants; continue; }
                if (receiver->radio.receiving() && receiver->radio.sf == sender->radio.sf) {
                    events[i] = receiver->radio.deliver(packet);
                    const float snr = i || source != 1 ? kAdrMissingSnr :
                        type == MessageType::PAYLOAD_REQUEST ? requestSnr : type == MessageType::DATA ? dataSnr : kAdrMissingSnr;
                    if (events[i].type == RadioEventType::RX_DONE && std::isfinite(snr)) {
                        events[i].metrics = true;
                        events[i].snr = snr;
                    }
                }
            }
            if (type == MessageType::SLOT_GRANT && failPrimaryLaunch)
                client.radio.failNextTx = true;
            if (gatewayStalled && source == 1 && type == MessageType::DATA) {
                gatewayStalled = false;
                gatewayResumeAt = now;
            }
            grantSent = source == 0 && type == MessageType::SLOT_GRANT;
            for (auto& event : events) { event.hasCompletionTime = true; event.completionUs = txEnd; }
            sender = nullptr;
        }
        // Gateway time advances while sealing. The Client has its own clock.
        if (events[0].type != RadioEventType::RX_DONE) host_clock::delayAfterNextRead(signingDelay);
        if (now >= gatewayResumeAt) gateway.link.update(now, events[0]);
        else TEST_ASSERT_EQUAL_INT(int(RadioEventType::NONE), int(events[0].type));
        if (grantSent && stallPrimaryRx) {
            // The Gateway loop stalls after its Grant, before it retunes for
            // the primary DATA slot. The frame end bounds a stall without DATA.
            --stallPrimaryRx;
            gatewayStalled = true;
            gatewayResumeAt = (now / kAdaptivePeriodUs + 1) * kAdaptivePeriodUs;
        }
        grantSent = false;
        if (skipGrants && events[0].type == RadioEventType::RX_DONE &&
            MessageType(events[0].bytes[3]) == MessageType::PAYLOAD_REQUEST) {
            // The Gateway accepted the Request. Sleep past the Grant launch window.
            --skipGrants;
            gatewayResumeAt = now + 2 * kSlotGuardUs + kControlLaunchUs + kRetuneLeadUs;
        }
        for (size_t i = 1; i < peers.size(); ++i) {
            if (!peers[i]) continue;
            auto& freeAt = i == 1 ? clientFreeAt : peerFreeAt[i - 2];
            if ((i == 1 && clientPaused) || now < freeAt) {
                TEST_ASSERT_EQUAL_INT(int(RadioEventType::NONE), int(events[i].type));
                continue;
            }
            host_clock::set(now);
            host_clock::delayAfterNextRead(events[i].type == RadioEventType::RX_DONE ? verificationDelay : 0);
            peers[i]->link.update(now, events[i]);
            freeAt = host_clock::value();
        }
        host_clock::delayAfterNextRead(0);
        for (auto* peer : peers) {
            if (!peer) continue;
            while (!peer->log.empty()) peer->log.drain();
            if (!peer->radio.transmitting() || peer == sender) continue;
            TEST_ASSERT_NULL(sender);
            sender = peer;
            const auto& packet = peer->radio.lastTx;
            txEnd = peer->radio.lastTxStartedAt + airAtSf(packet.length, peer->radio.sf);
            switch (MessageType(packet.bytes[3])) {
                case MessageType::BEACON:
                    beacon = packet;
                    txEnd += beaconCompletionDelay;
                    break;
                case MessageType::SLOT_GRANT: grant = packet; break;
                case MessageType::PAYLOAD_REQUEST:
                    request = packet;
                    if (peer == &client) clientRequestSf.push_back(peer->radio.sf);
                    break;
                case MessageType::ACK_BITMAP: if (!ack.length) ack = packet; break;
                case MessageType::DATA:
                    if (peer != &client) break;
                    clientDataSf.push_back(peer->radio.sf);
                    if (data.length && get32(data.bytes + 16) == get32(packet.bytes + 16)) {
                        TEST_ASSERT_EQUAL_UINT(data.length, packet.length);
                        TEST_ASSERT_EQUAL_UINT8_ARRAY(data.bytes, packet.bytes, data.length);
                    }
                    data = packet;
                    ++dataAttempts;
                    break;
                default: TEST_FAIL_MESSAGE("unexpected secure packet");
            }
        }
        if (keepOutput) output += Serial.output;
        Serial.output.clear();
    }
    void frame() {
        const auto end = now < kFirstFrameWork ? kFirstFrameWork :
            kFirstFrameWork + ((now - kFirstFrameWork) / kAdaptivePeriodUs + 1) * kAdaptivePeriodUs;
        for (; now < end; now += 2000) tick();
    }
    void missBeacon(bool missSeal) {
        const auto lattice = kFirstFrameWork + ((now - kFirstFrameWork) / kAdaptivePeriodUs) *
            kAdaptivePeriodUs + kBeaconSealLeadUs;
        if (missSeal) gatewayResumeAt = lattice + kBeaconLaunchUs;
        else {
            for (; now < lattice; now += 2000) tick();
            gatewayResumeAt = lattice + kBeaconLaunchUs;
        }
        frame();
    }
    void frames(unsigned count) {
        for (unsigned i = 0; i < count; ++i) {
            if (!client.payload.pending()) submit();
            frame();
        }
    }
    bool sentAt(uint8_t sf) const {
        return std::find(clientDataSf.begin(), clientDataSf.end(), sf) != clientDataSf.end();
    }
    // Runs at most limit frames and stops in the tick where the first Client
    // starts DATA at sf, before that frame's feedback.
    bool untilClientSends(uint8_t sf, unsigned limit) {
        const auto end = (now / kAdaptivePeriodUs + limit) * kAdaptivePeriodUs;
        for (bool boundary = true; now < end; now += 2000, boundary = now % kAdaptivePeriodUs == 0) {
            if (boundary && !client.payload.pending()) submit();
            const auto sent = clientDataSf.size();
            tick();
            if (clientDataSf.size() > sent && clientDataSf.back() == sf) {
                now += 2000;
                return true;
            }
        }
        return false;
    }
    unsigned outputCount(const char* text) const {
        unsigned count = 0;
        for (auto at = output.find(text); at != std::string::npos; at = output.find(text, at + 1)) ++count;
        return count;
    }
};

void secure_exchange_and_retry_reuse_ciphertext() {
    Network net;
    net.losePrimary = true;
    net.submit();
    net.frame();
    TEST_ASSERT_EQUAL_UINT(1, net.deliveries);
    TEST_ASSERT_EQUAL_UINT(2, net.dataAttempts);
    TEST_ASSERT_EQUAL_INT(int(PayloadResult::ACCEPTED), int(net.client.payload.result()));
    TEST_ASSERT_EQUAL_UINT(kHeaderSize + kPayloadPrefix + 4 + tagBytes, net.data.length);
    TEST_ASSERT_NOT_EQUAL(0, std::memcmp(net.data.bytes + kHeaderSize + kPayloadPrefix, "\x42\x61\x74\x61", 4));
}

// A Gateway whose airtime budget cannot hold a whole frame sends no Beacon,
// and starts again once the budget returns. It reserves the worst case of a
// Beacon, a Grant and four bitmaps for its largest group.
void gateway_without_airtime_defers_the_beacon() {
    Network net;
    net.gateway.radio.admitFrames = false;
    net.submit();
    net.frame();
    TEST_ASSERT_EQUAL_UINT(0, net.gateway.radio.successfulTxStarts);
    TEST_ASSERT_EQUAL_UINT(0, net.client.radio.successfulTxStarts);
    TEST_ASSERT_TRUE(net.gateway.radio.frameReservations > 0);
    TEST_ASSERT_EQUAL_UINT64(gatewayFrameTxUs(1), net.gateway.radio.lastReservedTxUs);
    TEST_ASSERT_TRUE(net.gateway.link.telemetry().airtimeDeferrals > 0);
    TEST_ASSERT_TRUE(net.client.payload.pending());
    net.gateway.radio.admitFrames = true;
    for (unsigned i = 0; i < 4 && !net.deliveries; ++i) net.frame();
    TEST_ASSERT_EQUAL_UINT(1, net.deliveries);
}

void asymmetric_loss_keeps_other_client_and_never_invents_an_ack() {
    for (const auto type : {MessageType::BEACON, MessageType::SLOT_GRANT, MessageType::ACK_BITMAP,
                            MessageType::PAYLOAD_REQUEST, MessageType::DATA}) {
        Network net(2);
        net.otherClients[0] = std::make_unique<Peer>(3, nullptr, nullptr, 2);
        if (type == MessageType::PAYLOAD_REQUEST || type == MessageType::DATA)
            net.dropFromFirstClient = type;
        else net.dropForFirstClient = type;
        net.submit();
        net.submit(*net.otherClients[0]);
        net.frame();
        TEST_ASSERT_EQUAL_UINT(1, net.deliveriesByClient[1]);
        TEST_ASSERT_EQUAL_INT(int(PayloadResult::ACCEPTED), int(net.otherClients[0]->payload.result()));
        TEST_ASSERT_EQUAL_UINT(type == MessageType::ACK_BITMAP ? 1 : 0, net.deliveriesByClient[0]);
        TEST_ASSERT_NOT_EQUAL(int(PayloadResult::ACCEPTED), int(net.client.payload.result()));
        net.dropForFirstClient = net.dropFromFirstClient = MessageType::NONE;
        if (!net.client.payload.pending()) net.submit();
        net.frame();
        TEST_ASSERT_EQUAL_UINT(type == MessageType::ACK_BITMAP ? 2 : 1, net.deliveriesByClient[0]);
        TEST_ASSERT_EQUAL_INT(int(PayloadResult::ACCEPTED), int(net.client.payload.result()));
    }
}

// A Client whose budget cannot hold a Request and four DATA attempts at the
// highest DATA SF withholds its Request and keeps the sample queued.
void client_without_airtime_withholds_its_request() {
    Network net;
    net.client.radio.admitFrames = false;
    net.submit();
    for (unsigned i = 0; i < 4; ++i) net.frame();  // The first Beacon follows the 15.16 s start wait.
    TEST_ASSERT_TRUE(net.gateway.radio.successfulTxStarts > 0);
    TEST_ASSERT_EQUAL_UINT(0, net.client.radio.successfulTxStarts);
    TEST_ASSERT_EQUAL_UINT(0, net.deliveries);
    TEST_ASSERT_TRUE(net.client.payload.pending());
    TEST_ASSERT_EQUAL_UINT64(clientFrameTxUs(4), net.client.radio.lastReservedTxUs);
    TEST_ASSERT_EQUAL_INT(int(ClientScheduleIssue::AIRTIME_WAIT), int(net.client.link.telemetry().clientIssue));
    net.client.radio.admitFrames = true;
    for (unsigned i = 0; i < 4 && !net.deliveries; ++i) net.frame();
    TEST_ASSERT_EQUAL_UINT(1, net.deliveries);
    TEST_ASSERT_EQUAL_INT(int(PayloadResult::ACCEPTED), int(net.client.payload.result()));
}

void measured_signing_delay_allows_signed_control_and_retries() {
    for (const auto delay : {uint32_t(121595), signingBudgetUs}) {
        Network net;
        net.signingDelay = delay;
        net.verificationDelay = verificationBudgetUs;
        net.losePrimary = true;
        net.submit();
        net.frame();
        TEST_ASSERT_EQUAL_UINT(1, net.deliveries);
        TEST_ASSERT_EQUAL_UINT(2, net.dataAttempts);
        TEST_ASSERT_EQUAL_INT(int(PayloadResult::ACCEPTED), int(net.client.payload.result()));
        TEST_ASSERT_EQUAL_UINT(0, net.gateway.link.telemetry().cryptoLate);
        TEST_ASSERT_EQUAL_UINT(net.signingDelay, net.gateway.link.telemetry().worstCryptoTxUs);
        TEST_ASSERT_EQUAL_UINT(net.verificationDelay, net.client.link.telemetry().worstCryptoRxUs);
    }
}

void signed_retry_grant_recovers_from_failed_primary_launch() {
    Network net;
    net.failPrimaryLaunch = true;
    net.submit();
    net.frame();
    TEST_ASSERT_EQUAL_UINT(1, net.client.link.telemetry().radioErrors);
    TEST_ASSERT_EQUAL_UINT(1, net.client.link.telemetry().retries);
    TEST_ASSERT_EQUAL_UINT(1, net.deliveries);
    TEST_ASSERT_EQUAL_INT(int(PayloadResult::ACCEPTED), int(net.client.payload.result()));
}

void signed_second_bitmap_is_applied_on_the_first_poll_after_a_stall() {
    Network net;
    net.stallAcrossFirstFeedback = true;
    net.submit();
    const uint64_t limit = net.now + kAdaptivePeriodUs;
    for (; net.now < limit && net.client.link.telemetry().bitmap.round == 0; net.now += 2000)
        net.tick();
    TEST_ASSERT_EQUAL_UINT(1, net.deliveries);
    TEST_ASSERT_EQUAL_UINT(1, net.client.link.telemetry().bitmap.round);
    TEST_ASSERT_EQUAL_INT(int(PayloadResult::ACCEPTED), int(net.client.payload.result()));
}

void secure_continuous_reports_resume_after_beacon_blackout() {
    Network net;
    net.sampleBytes = 32;
    net.signingDelay = signingBudgetUs;
    net.verificationDelay = verificationBudgetUs;
    for (unsigned i = 0; i < 4; ++i) {
        net.submit();
        net.frame();
        TEST_ASSERT_EQUAL_INT(int(PayloadResult::ACCEPTED), int(net.client.payload.result()));
    }
    net.submit();
    net.tamper = MessageType::BEACON;
    for (unsigned i = 0; i < 3; ++i) net.frame();
    TEST_ASSERT_EQUAL_UINT(4, net.deliveries);
    TEST_ASSERT_TRUE(net.client.payload.pending());
    net.tamper = MessageType::NONE;
    net.frame();
    TEST_ASSERT_EQUAL_UINT(5, net.deliveries);
    TEST_ASSERT_EQUAL_INT(int(PayloadResult::ACCEPTED), int(net.client.payload.result()));
    for (unsigned i = 0; i < 4; ++i) {
        net.submit();
        net.frame();
        TEST_ASSERT_EQUAL_INT(int(PayloadResult::ACCEPTED), int(net.client.payload.result()));
    }
    TEST_ASSERT_EQUAL_UINT(9, net.deliveries);
}

void eight_secure_clients_continue_through_grant_and_bitmap_loss() {
    Network net(kMaxClients);
    for (size_t i = 0; i < net.otherClients.size(); ++i)
        net.otherClients[i] = std::make_unique<Peer>(uint16_t(i + 3), nullptr, nullptr, kMaxClients);
    net.sampleBytes = 32;
    net.signingDelay = signingBudgetUs;
    net.verificationDelay = verificationBudgetUs;
    std::array<unsigned, kMaxClients> confirmed{};
    std::array<unsigned, kMaxClients> beforeLoss{};
    const auto service = [&](Peer& peer) {
        if (!peer.payload.pending()) net.submit(peer);
    };
    const auto countAccepted = [&confirmed](const Peer& peer) {
        if (peer.payload.result() == PayloadResult::ACCEPTED) ++confirmed[peer.device.nodeId - 2];
    };
    for (unsigned frame = 0; frame < 48; ++frame) {
        if (frame == 12) {
            beforeLoss = confirmed;
            net.dropForFirstClient = MessageType::SLOT_GRANT;
        }
        if (frame == 18) net.dropForFirstClient = MessageType::ACK_BITMAP;
        if (frame == 24) net.dropForFirstClient = MessageType::NONE;
        service(net.client);
        for (auto& peer : net.otherClients) service(*peer);
        const auto firstClientConfirmations = confirmed[0];
        const auto firstClientDeliveries = net.deliveriesByClient[0];
        net.frame();
        countAccepted(net.client);
        for (auto& peer : net.otherClients) countAccepted(*peer);
        if (frame >= 12 && frame < 24) TEST_ASSERT_EQUAL_UINT(firstClientConfirmations, confirmed[0]);
        if (frame >= 12 && frame < 18) TEST_ASSERT_EQUAL_UINT(firstClientDeliveries, net.deliveriesByClient[0]);
        if (frame == 23) {
            for (size_t i = 1; i < confirmed.size(); ++i)
                TEST_ASSERT_GREATER_THAN_UINT(beforeLoss[i], confirmed[i]);
        }
    }
    TEST_ASSERT_GREATER_OR_EQUAL_UINT(8, confirmed[0]);
    TEST_ASSERT_GREATER_THAN_UINT(confirmed[0], net.deliveriesByClient[0]);
    for (size_t i = 1; i < confirmed.size(); ++i) {
        TEST_ASSERT_GREATER_OR_EQUAL_UINT(12, confirmed[i]);
        TEST_ASSERT_EQUAL_UINT(confirmed[i], net.deliveriesByClient[i]);
        TEST_ASSERT_EQUAL_UINT(0, net.otherClients[i - 1]->radio.contractViolations);
    }
    TEST_ASSERT_EQUAL_UINT(0, net.gateway.radio.contractViolations);
    TEST_ASSERT_EQUAL_UINT(0, net.client.radio.contractViolations);
}
void altered_beacon_request_grant_ack_and_data_are_rejected() {
    for (auto type : {MessageType::BEACON, MessageType::PAYLOAD_REQUEST, MessageType::SLOT_GRANT,
                      MessageType::DATA, MessageType::ACK_BITMAP}) {
        Network net;
        net.tamper = type;
        net.submit();
        net.frame();
        if (type == MessageType::BEACON) TEST_ASSERT_EQUAL_UINT(0, net.client.link.telemetry().frame);
        if (type == MessageType::ACK_BITMAP) TEST_ASSERT_EQUAL_UINT(1, net.deliveries);
        else TEST_ASSERT_EQUAL_UINT(0, net.deliveries);
        TEST_ASSERT_NOT_EQUAL(int(PayloadResult::ACCEPTED), int(net.client.payload.result()));
        TEST_ASSERT_GREATER_THAN_UINT(0, net.client.link.telemetry().authDrops + net.gateway.link.telemetry().authDrops);
    }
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
    Network net;
    net.keepOutput = true;
    net.losePrimary = true;
    net.submit();
    net.frame();
    net.frames(2);
    TEST_ASSERT_EQUAL_UINT(3, net.deliveries);
    TEST_ASSERT_EQUAL_UINT(3, net.outputCount("event=V3_LINK_SAMPLE"));
    TEST_ASSERT_GREATER_THAN_UINT(0, net.outputCount("event=V3_DATA_RX"));
    assertNoSecrets(net.output);
}

void default_secure_client_requests_32_bytes_without_serial_input() {
    Network net;
    net.frame();
    for (bool useProductionDefault : {true, false}) {
        Serial.reset();
        host_clock::set(0);
        // The factory default workload, or an application that has not
        // submitted a sample yet.
        const auto workload = useProductionDefault ? kDefaultWorkload : Workload::APPLICATION;
        const bool synthetic = workload == Workload::SYNTHETIC;
        Storage storage(config(2, workload));
        FakeRadioHardware radio;
        FirmwareRuntime runtime(storage, radio, nullptr, nullptr, nullptr, entropy);
        runtime.setup();
        runtime.loop();
        TEST_ASSERT_GREATER_THAN_UINT(0, radio.count(HardwareCall::START_RX));
        TEST_ASSERT_EQUAL_UINT(0, radio.count(HardwareCall::START_TX));

        const auto beaconAt = beaconAir(1);
        host_clock::set(beaconAt);
        std::memcpy(radio.rxBytes, net.beacon.bytes, net.beacon.length);
        radio.packetLength = net.beacon.length;
        radio.signal(radio_irq::rxDone);
        runtime.loop();
        radio.signal(0, false);
        host_clock::set(beaconAt + requestStart(0));
        runtime.loop();

        TEST_ASSERT_EQUAL_UINT(synthetic ? 1 : 0, radio.count(HardwareCall::START_TX));
        if (synthetic) {
            TEST_ASSERT_EQUAL_UINT8(uint8_t(MessageType::PAYLOAD_REQUEST), radio.txBytes[3]);
            TEST_ASSERT_EQUAL_UINT8(kSyntheticSampleBytes, radio.txBytes[kHeaderSize + 4]);
        }
    }
}

// ERR-093. A validated Request shows that the Client is active. Grants that
// the Gateway itself fails to send must not age the session into the idle
// reset, which would discard an unconfirmed SF9 trial and restart at SF7.
void gateway_grant_failures_keep_an_active_clients_sf_trial() {
    Network net;
    net.clientMinSf = 9;
    // Weak at SF7 and SF8, enough for SF9. With ADAPTIVE_LORA_REQUEST_SF_START
    // that margin would open the session at SF9, so leave it out to keep the climb.
    net.requestSnr = kAdrParams.requestStart ? kAdrMissingSnr : -11.0f;
    for (unsigned i = 0; i < 12 && !net.sentAt(8); ++i) net.frames(1);
    TEST_ASSERT_TRUE_MESSAGE(net.sentAt(8), "The search did not reach an SF8 trial");
    TEST_ASSERT_FALSE(net.sentAt(9));
    TEST_ASSERT_EQUAL_UINT(0, net.deliveries);
    const auto before = net.clientDataSf.size();
    net.skipGrants = kAdrParams.idleFrames - 1;
    net.frames(kAdrParams.idleFrames - 1);
    TEST_ASSERT_EQUAL_UINT(0, net.skipGrants);
    TEST_ASSERT_EQUAL_UINT(before, net.clientDataSf.size());
    net.frames(1);
    TEST_ASSERT_GREATER_THAN_UINT(before, net.clientDataSf.size());
    for (size_t i = before; i < net.clientDataSf.size(); ++i)
        TEST_ASSERT_EQUAL_UINT8_MESSAGE(9, net.clientDataSf[i], "The Gateway restarted the search below SF9");
    TEST_ASSERT_EQUAL_UINT(1, net.deliveries);
    net.frames(3);
    TEST_ASSERT_EQUAL_UINT(4, net.deliveries);
    TEST_ASSERT_EQUAL_UINT8(9, net.client.link.telemetry().confirmedDataSf);
}

// ERR-095. A new Client that needs SF10 misses its first SF10 Grant, and the
// Gateway cannot tell a lost Grant from lost DATA. The Request margin still
// supports SF10 and no lower SF ever delivered, so the trial continues and
// the next frame delivers at SF10 instead of returning to SF7 (ADR-060).
void missed_sf10_grant_keeps_a_fresh_sessions_trial() {
    Network net;
    net.clientMinSf = 10;
    net.requestSnr = -12.0f;  // Weak below SF9, enough for SF10.
    for (unsigned i = 0; i < 12 && !net.sentAt(9); ++i) net.frames(1);
    TEST_ASSERT_TRUE_MESSAGE(net.sentAt(9), "The search did not reach an SF9 trial");
    TEST_ASSERT_FALSE(net.sentAt(10));
    const auto before = net.clientDataSf.size();
    net.dropGrants = 1;
    net.frames(1);
    TEST_ASSERT_EQUAL_UINT(0, net.dropGrants);
    TEST_ASSERT_EQUAL_UINT(before, net.clientDataSf.size());
    net.frames(1);
    TEST_ASSERT_GREATER_THAN_UINT(before, net.clientDataSf.size());
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(10, net.clientDataSf[before], "The trial rolled back after one missed Grant");
    TEST_ASSERT_EQUAL_UINT(1, net.deliveries);
    net.frames(2);
    TEST_ASSERT_EQUAL_UINT(3, net.deliveries);
    TEST_ASSERT_EQUAL_UINT8(10, net.client.link.telemetry().confirmedDataSf);
}

// ERR-102, fixed by ADR-070. A Client at SF10 sends its Request at SF10,
// so it keeps its slot when SF9 no longer reaches the Gateway.
void sf10_client_keeps_its_requests_when_sf9_stops_reaching_the_gateway() {
    Network net;
    net.clientMinSf = 10;
    net.requestSnr = -12.0f;  // Weak below SF9, enough for SF10.
    for (unsigned i = 0; i < 16 && net.client.link.telemetry().confirmedDataSf != 10; ++i) net.frames(1);
    TEST_ASSERT_EQUAL_UINT8(10, net.client.link.telemetry().confirmedDataSf);
    TEST_ASSERT_EQUAL_UINT8(9, net.clientRequestSf.front());
    net.requestMinSf = 10;
    const auto delivered = net.deliveries;
    const auto requests = net.clientRequestSf.size();
    net.frames(4);
    TEST_ASSERT_EQUAL_UINT(delivered + 4, net.deliveries);
    for (size_t i = requests; i < net.clientRequestSf.size(); ++i) TEST_ASSERT_EQUAL_UINT8(10, net.clientRequestSf[i]);
    TEST_ASSERT_EQUAL_UINT8(phy::maxDataSf, get8Roster(net.beacon));
}

// ERR-102. A Client whose uplink needs SF10 from its first Request cannot
// reach the Gateway at SF9. After two silent turns its position gets an
// SF10 Request slot; a Request that arrives there keeps the slot while the
// SF policy climbs to SF10, so the Client delivers.
void client_beyond_sf9_uplink_joins_through_an_sf10_request_slot() {
    Network net;
    net.clientMinSf = 10;
    net.requestMinSf = 10;
    net.requestSnr = -12.0f;
    net.keepOutput = true;
    for (unsigned i = 0; i < 12 && !net.deliveries; ++i) net.frames(1);
    TEST_ASSERT_GREATER_THAN_UINT_MESSAGE(0, net.deliveries, "A Client beyond the SF9 uplink never joined");
    TEST_ASSERT_EQUAL_UINT8(9, net.clientRequestSf.front());
    TEST_ASSERT_EQUAL_UINT8(10, net.clientRequestSf.back());
    TEST_ASSERT_EQUAL_UINT8(10, net.clientDataSf.back());
    TEST_ASSERT_TRUE(net.output.find("event=REQUEST_SF,") != std::string::npos);
    TEST_ASSERT_TRUE(net.output.find(",sf=10,hold_turns=8") != std::string::npos);
    net.frames(4);
    TEST_ASSERT_TRUE(net.deliveries >= 4);
}

// ERR-117, ADR-078. Once its Request is heard only in the boosted SF10 slot,
// a Client that never delivered sends SF10 DATA next instead of climbing
// through SF8 and SF9, one missed turn each.
void fresh_client_heard_in_a_boosted_slot_skips_the_climb() {
    Network net;
    net.clientMinSf = 10;
    net.requestMinSf = 10;
    net.requestSnr = -12.0f;
    unsigned frames = 0;
    for (; frames < 12 && !net.deliveries; ++frames) net.frames(1);
    TEST_ASSERT_GREATER_THAN_UINT_MESSAGE(0, net.deliveries, "A Client beyond the SF9 uplink never joined");
    for (const auto sf : net.clientDataSf)
        TEST_ASSERT_TRUE_MESSAGE(sf == kBaseSf || sf == phy::maxDataSf, "The session climbed through SF8 or SF9");
    TEST_ASSERT_EQUAL_UINT8(10, net.clientDataSf.back());
    std::printf("BOOSTED_JOIN,frames=%u,data_attempt_sfs=%u\n", frames, unsigned(net.clientDataSf.size()));
    TEST_ASSERT_TRUE_MESSAGE(frames <= 4, "The boosted Client took more than four frames to deliver");
}

// ERR-121. A Client that only had no sample also gets the boosted SF10
// Request slot (ADR-070). When its Request arrives there with a margin
// that an SF9 Request slot would have carried, the position was idle, not
// out of reach, and its session keeps SF7 instead of an SF10 trial.
void idle_client_with_a_strong_request_keeps_its_sf() {
    Network net;
    net.requestSnr = 0.0f;  // Far above the SF9 Request floor.
    for (unsigned i = 0; i < 4; ++i) net.frame();  // No sample: the position goes silent.
    net.submit();
    for (unsigned i = 0; i < 4 && !net.deliveries; ++i) net.frame();
    TEST_ASSERT_EQUAL_UINT(1, net.deliveries);
    TEST_ASSERT_FALSE(net.clientRequestSf.empty());
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(phy::maxDataSf, net.clientRequestSf.front(), "The idle position had no boost");
    TEST_ASSERT_FALSE(net.clientDataSf.empty());
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(kBaseSf, net.clientDataSf.front(), "An idle Client started an SF10 trial");
}

void missed_beacon_launch_does_not_spend_request_hold() {
    Network net;
    net.requestSnr = 0.0f;
    for (unsigned i = 0; i < kRequestBoostTurns; ++i) net.frame();
    net.frames(1);
    TEST_ASSERT_EQUAL_UINT(1, net.deliveries);
    TEST_ASSERT_EQUAL_UINT8(phy::maxDataSf, get8Roster(net.beacon));
    const auto before = get32(net.beacon.bytes + 16);
    for (unsigned i = 0; i < kRequestBoostHold; ++i) net.missBeacon(false);
    net.missBeacon(true);
    TEST_ASSERT_EQUAL_UINT32(before, get32(net.beacon.bytes + 16));
    net.frame();
    TEST_ASSERT_EQUAL_UINT32(before + kRequestBoostHold + 2, get32(net.beacon.bytes + 16));
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(phy::maxDataSf, get8Roster(net.beacon),
                                   "Unlaunched Beacons spent the SF10 Request hold");
}

void only_on_time_beacon_completions_age_a_silent_position() {
    Network net;
    net.beaconCompletionDelay = kControlRxLateUs;
    for (unsigned i = 0; i < kRequestBoostTurns + 1; ++i) {
        net.frame();
        TEST_ASSERT_EQUAL_UINT8(kControlSf, get8Roster(net.beacon));
    }
    net.beaconCompletionDelay = 0;
    for (unsigned i = 0; i < kRequestBoostTurns; ++i) {
        net.frame();
        TEST_ASSERT_EQUAL_UINT8(kControlSf, get8Roster(net.beacon));
    }
    net.frame();
    TEST_ASSERT_EQUAL_UINT8(phy::maxDataSf, get8Roster(net.beacon));
}

// ERR-095. With ADAPTIVE_LORA_REQUEST_SF_START the first DATA of a session
// uses the lowest SF that the Request margin supports. By default the
// session starts at SF7 and climbs one SF per opportunity.
void first_data_sf_follows_the_request_start_option() {
    Network net;
    net.clientMinSf = 9;
    net.requestSnr = -11.0f;  // Weak at SF7 and SF8, enough for SF9.
    net.frames(1);
    TEST_ASSERT_FALSE(net.clientDataSf.empty());
    TEST_ASSERT_EQUAL_UINT8(kAdrParams.requestStart ? 9 : kBaseSf, net.clientDataSf.front());
    TEST_ASSERT_EQUAL_UINT(kAdrParams.requestStart ? 1 : 0, net.deliveries);
}

// H11. A Client that confirmed SF9 and then went silent past the idle
// limit returns at SF9 from the remembered delivery, without a Request SNR
// to help and without climbing from SF7 again.
void returning_client_resumes_its_confirmed_sf_after_an_outage() {
    Network net;
    net.clientMinSf = 9;
    net.requestSnr = -11.0f;  // Weak at SF7 and SF8, enough for SF9.
    for (unsigned i = 0; i < 10 && net.deliveries < 3; ++i) net.frames(1);
    TEST_ASSERT_EQUAL_UINT(3, net.deliveries);
    TEST_ASSERT_EQUAL_UINT8(9, net.client.link.telemetry().confirmedDataSf);
    const auto delivered = net.deliveries;
    net.requestSnr = kAdrMissingSnr;
    net.clientOutOfRange = true;
    net.frames(kAdrParams.idleFrames + 2);
    net.clientOutOfRange = false;
    const auto before = net.clientDataSf.size();
    for (unsigned i = 0; i < 6 && net.clientDataSf.size() == before; ++i) net.frames(1);
    TEST_ASSERT_GREATER_THAN_UINT_MESSAGE(before, net.clientDataSf.size(), "The Client did not return");
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(9, net.clientDataSf[before], "The returning Client restarted below SF9");
    net.frames(1);
    TEST_ASSERT_GREATER_THAN_UINT(delivered, net.deliveries);
}

// H11. A new Client with a strong Request margin that misses its first
// Grant stays at SF7: one random loss is not evidence of a weak link.
void strong_client_keeps_sf7_after_a_lost_first_grant() {
    Network net;
    net.requestSnr = -2.0f;  // 5.5 dB above the SF7 threshold.
    net.dropGrants = 1;
    for (unsigned i = 0; i < 6 && net.dropGrants; ++i) net.frames(1);
    TEST_ASSERT_EQUAL_UINT(0, net.dropGrants);
    net.frames(3);
    TEST_ASSERT_FALSE(net.clientDataSf.empty());
    for (const auto sf : net.clientDataSf) TEST_ASSERT_EQUAL_UINT8(kBaseSf, sf);
    TEST_ASSERT_GREATER_THAN_UINT(1, net.deliveries);
}

// ERR-095. A new Client whose Request margin at SF7 is thin, but whose DATA
// needs SF8, climbs after one miss and delivers at the next opportunity.
void fresh_client_with_a_thin_margin_climbs_after_one_miss() {
    Network net;
    net.clientMinSf = 8;
    net.requestSnr = -7.0f;  // 0.5 dB above the SF7 threshold: the start stays at SF7.
    for (unsigned i = 0; i < 6 && net.clientDataSf.empty(); ++i) net.frames(1);
    TEST_ASSERT_FALSE(net.clientDataSf.empty());
    for (const auto sf : net.clientDataSf) TEST_ASSERT_EQUAL_UINT8(kBaseSf, sf);  // Primary and retries.
    TEST_ASSERT_EQUAL_UINT(0, net.deliveries);
    const auto before = net.clientDataSf.size();
    net.frames(1);
    TEST_ASSERT_GREATER_THAN_UINT(before, net.clientDataSf.size());
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(8, net.clientDataSf[before], "The fresh Client waited for a second miss");
    TEST_ASSERT_EQUAL_UINT(1, net.deliveries);
}

// H11. The Gateway loop stalls after its Grant and misses the retune for the
// Client's primary DATA slot. The retry round delivers, but the Gateway never
// listened in the primary slot, so the frame is no evidence of RF loss and
// must not move the SF. Under LEGACY two rescued frames in three would climb.
void gateway_stall_across_a_primary_slot_does_not_train_adr() {
    Network net;
    net.frames(4);
    TEST_ASSERT_EQUAL_UINT(4, net.deliveries);
    const auto retries = net.gateway.link.telemetry().retries;
    const unsigned stalls = kAdrParams.legacyWindow;
    net.keepOutput = true;
    net.stallPrimaryRx = stalls;
    net.frames(stalls);
    TEST_ASSERT_EQUAL_UINT(0, net.stallPrimaryRx);
    TEST_ASSERT_EQUAL_UINT(4 + stalls, net.deliveries);
    TEST_ASSERT_EQUAL_UINT_MESSAGE(retries + stalls, net.gateway.link.telemetry().retries,
                                   "Each stalled frame should deliver in a retry round");
    const auto keptSf7 = [&net] {
        for (const auto sf : net.clientDataSf) TEST_ASSERT_EQUAL_UINT8_MESSAGE(kBaseSf, sf, "A Gateway stall moved the SF");
    };
    keptSf7();
    TEST_ASSERT_EQUAL_UINT(stalls, net.outputCount("adr=rx_window_unobserved,timing=invalid"));
    net.keepOutput = false;
    net.frames(2);
    TEST_ASSERT_EQUAL_UINT(6 + stalls, net.deliveries);
    keptSf7();
}

// Confirms SF8 for a Client that cannot reach the Gateway at SF7, then
// raises the margin until the Gateway grants an SF7 trial. Returns in the
// tick where the first SF7 DATA starts.
void startSf7TrialFromConfirmedSf8(Network& net) {
    net.clientMinSf = 8;
    net.requestSnr = -9.0f;  // 1.5 dB short of SF7, 1 dB above SF8.
    net.dataSnr = -6.0f;     // Below the LEGACY threshold for an SF7 trial.
    for (unsigned i = 0; i < 12 && net.deliveries < unsigned(kAdrParams.confirmations) + 1; ++i) net.frames(1);
    TEST_ASSERT_EQUAL_UINT8(8, net.client.link.telemetry().confirmedDataSf);
    TEST_ASSERT_FALSE(net.sentAt(9));
    net.clientMinSf = kBaseSf;
    net.requestSnr = 0.0f;
    net.dataSnr = 5.0f;
    TEST_ASSERT_TRUE_MESSAGE(net.untilClientSends(kBaseSf, kAdrParams.firstBeforeProbe + kAdrParams.confirmations + 6),
                             "The Gateway did not try SF7");
}

// H11. The Gateway accepts the SF7 DATA of a lower-SF trial, but no ACK
// bitmap reaches the Client, so its Requests never report a receipt for SF7.
// The trial ends at its receipt limit and the Client returns to SF8, the SF
// it still holds as confirmed. No frame is lost on the way.
void lower_sf_trial_expires_without_a_receipt() {
    Network net;
    startSf7TrialFromConfirmedSf8(net);
    net.dropForFirstClient = MessageType::ACK_BITMAP;
    const auto delivered = net.deliveries;
    net.frame();
    unsigned frames = 1;
    for (; frames <= kAdrParams.probeReceiptLimit + 1u && net.clientDataSf.back() != 8; ++frames) net.frames(1);
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(8, net.clientDataSf.back(), "The SF7 trial outlived its receipt limit");
    TEST_ASSERT_EQUAL_UINT(delivered + frames, net.deliveries);
    TEST_ASSERT_EQUAL_UINT8(8, net.client.link.telemetry().confirmedDataSf);
    net.dropForFirstClient = MessageType::NONE;
    const auto rolledBack = net.clientDataSf.size() - 1;
    net.frames(2);
    TEST_ASSERT_EQUAL_UINT(delivered + frames + 2, net.deliveries);
    TEST_ASSERT_EQUAL_UINT8(8, net.client.link.telemetry().confirmedDataSf);
    for (size_t i = rolledBack; i < net.clientDataSf.size(); ++i)
        TEST_ASSERT_EQUAL_UINT8_MESSAGE(8, net.clientDataSf[i], "The Gateway retried SF7 inside the rollback hold");
}

void missed_beacon_launch_does_not_age_an_sf_trial() {
    Network net;
    startSf7TrialFromConfirmedSf8(net);
    net.dropForFirstClient = MessageType::ACK_BITMAP;
    net.frame();
    net.keepOutput = true;
    const auto before = get32(net.beacon.bytes + 16);
    net.missBeacon(false);
    net.missBeacon(true);
    TEST_ASSERT_EQUAL_UINT32(before, get32(net.beacon.bytes + 16));
    // Keep Requests valid so idle recovery does not reset ADR. A missed
    // Grant gives ADR no observation, leaving only the opportunity deadline.
    net.skipGrants = kAdrParams.probeReceiptLimit - 1;
    net.frames(kAdrParams.probeReceiptLimit - 1);
    TEST_ASSERT_EQUAL_UINT(0, net.skipGrants);
    TEST_ASSERT_EQUAL_UINT32(before + kAdrParams.probeReceiptLimit + 1, get32(net.beacon.bytes + 16));
    TEST_ASSERT_EQUAL_UINT_MESSAGE(0, net.outputCount("result=expired"), "An unaired turn aged the SF trial");
    net.frames(1);
    TEST_ASSERT_EQUAL_UINT(1, net.outputCount("result=expired"));
    TEST_ASSERT_EQUAL_UINT8(8, net.clientDataSf.back());
}

// H11. The Client confirms one SF7 frame of a lower-SF trial, then fades
// below SF7 reach and loses contact. A short outage leaves the trial open,
// so at most one frame after the return is lost before the rollback. An
// outage past the idle limit resumes at the confirmed SF8 directly.
void outage_during_a_downshift_trial_returns_to_the_previous_sf() {
    for (const unsigned outage : {unsigned(kAdrParams.idleFrames) - 2u, unsigned(kAdrParams.idleFrames) + 1u}) {
        Network net;
        startSf7TrialFromConfirmedSf8(net);
        net.frame();
        TEST_ASSERT_EQUAL_UINT8(kBaseSf, net.client.link.telemetry().confirmedDataSf);
        net.clientOutOfRange = true;
        net.clientMinSf = 8;
        net.requestSnr = -9.0f;
        net.dataSnr = -6.0f;
        net.frames(outage);
        net.clientOutOfRange = false;
        const auto delivered = net.deliveries;
        const auto before = net.clientDataSf.size();
        for (unsigned i = 0; i < 6 && net.clientDataSf.size() == before; ++i) net.frames(1);
        TEST_ASSERT_GREATER_THAN_UINT_MESSAGE(before, net.clientDataSf.size(), "The Client did not return");
        const bool longOutage = outage >= kAdrParams.idleFrames;
        if (net.deliveries == delivered) {
            TEST_ASSERT_FALSE_MESSAGE(longOutage, "The Client did not resume at its confirmed SF8");
            net.frames(1);
        }
        TEST_ASSERT_EQUAL_UINT(delivered + 1, net.deliveries);
        TEST_ASSERT_EQUAL_UINT8(8, net.clientDataSf.back());
        if (longOutage) TEST_ASSERT_EQUAL_UINT8(8, net.clientDataSf[before]);
        net.frames(2);
        TEST_ASSERT_EQUAL_UINT(delivered + 3, net.deliveries);
        TEST_ASSERT_EQUAL_UINT8(8, net.client.link.telemetry().confirmedDataSf);
    }
}

void secure_display_distinguishes_beacon_sync_and_exchange_age() {
    DisplaySnapshot snapshot;
    snapshot.config = config(2);
    snapshot.link.frame = 6;
    TEST_ASSERT_EQUAL_STRING("SYNC LAST WAIT", formatOledStatus(snapshot, 0).rows[2]);

    auto& telemetry = snapshot.link;
    telemetry.peer = {true, true, 1, 1000, -90, 5};
    telemetry.peerPeriodUs = kAdaptivePeriodUs;
    const uint64_t staleAt = telemetry.peer.atUs + 2 * uint64_t(kAdaptivePeriodUs);
    TEST_ASSERT_EQUAL_STRING("SYNC LAST ONLINE", formatOledStatus(snapshot, staleAt - 1).rows[2]);
    telemetry.clientIssue = ClientScheduleIssue::GROUP_WAIT;
    auto screen = formatOledStatus(snapshot, staleAt);
    TEST_ASSERT_EQUAL_STRING("CLIENT 2 GROUP WAIT", screen.rows[1]);
    TEST_ASSERT_EQUAL_STRING("SYNC LAST STALE", screen.rows[2]);

    snapshot.searchingForBeacon = true;
    TEST_ASSERT_EQUAL_STRING("SEARCH LAST STALE", formatOledStatus(snapshot, staleAt).rows[2]);
}

void old_grant_cannot_activate_a_restarted_client() {
    Network net;
    net.submit();
    net.frame();
    TEST_ASSERT_EQUAL_UINT(1, net.deliveries);
    Peer restarted(2);
    uint8_t bytes[4]{0x42};
    restarted.payload.submit(bytes, sizeof(bytes));
    host_clock::set(0);
    restarted.link.update(0, {});
    const auto beaconAt = beaconAir(1);
    host_clock::set(beaconAt);
    restarted.link.update(beaconAt, restarted.radio.deliver(net.beacon));
    const auto requestAt = beaconAt + requestStart(0);
    host_clock::set(requestAt);
    restarted.link.update(requestAt, {});
    TEST_ASSERT_TRUE(restarted.radio.transmitting());
    const auto reqDone = requestAt + requestAir();
    host_clock::set(reqDone);
    restarted.link.update(reqDone, restarted.radio.completeTx());
    const auto grantAt = beaconAt + grantStart(1) + grantAir(1);
    host_clock::set(grantAt);
    restarted.link.update(grantAt, restarted.radio.deliver(net.grant));
    TEST_ASSERT_EQUAL_UINT(1, restarted.link.telemetry().authDrops);
    TEST_ASSERT_FALSE(restarted.link.telemetry().peer.seen);
    TEST_ASSERT_EQUAL_UINT(1, restarted.radio.successfulTxStarts);
}

void wire_shape_and_gateway_restart_reject_old_requests() {
    Network net;
    net.submit();
    net.frame();
    const Roster group{kAdaptivePeriodUs, 1, {{2, 32}}};
    Frame decoded;
    uint8_t auxiliary[challengeBytes]{};
    TEST_ASSERT_TRUE(net.gateway.security.open(net.request.bytes, net.request.length, group, 0, decoded, auxiliary));
    TEST_ASSERT_FALSE(net.gateway.security.open(net.request.bytes, net.request.length - 1, group, 0, decoded, auxiliary));
    const uint8_t original = net.request.bytes[2];
    net.request.bytes[2] = 6;
    TEST_ASSERT_FALSE(net.gateway.security.open(net.request.bytes, net.request.length, group, 0, decoded, auxiliary));
    net.request.bytes[2] = original;
    TEST_ASSERT_EQUAL_UINT16(kScheduleVersion, get16(net.request.bytes + 24));
    put16(net.request.bytes + 24, 1);
    TEST_ASSERT_EQUAL_INT(int(CodecResult::RESERVED),
        int(decode(net.request.bytes, kHeaderSize + kRequestSize, 1, 1, decoded)));
    put16(net.request.bytes + 24, kScheduleVersion);
    net.request.bytes[12] ^= 1;
    TEST_ASSERT_FALSE(net.gateway.security.open(net.request.bytes, net.request.length, group, 0, decoded, auxiliary));
    net.request.bytes[12] ^= 1;
    Peer restarted(1);
    TEST_ASSERT_NOT_EQUAL(0, restarted.security.newBoot(0));
    TEST_ASSERT_FALSE(restarted.security.open(net.request.bytes, net.request.length, group, 0, decoded, auxiliary));
}

void data_rejects_each_altered_byte_and_all_short_lengths() {
    Network net;
    net.submit();
    net.frame();
    const Roster group{kAdaptivePeriodUs, 1, {{2, 32}}};
    Frame decoded;
    uint8_t auxiliary[challengeBytes]{};
    TEST_ASSERT_TRUE(net.gateway.security.open(net.data.bytes, net.data.length, group, 0, decoded, auxiliary));
    for (size_t size = 0; size < net.data.length; ++size)
        TEST_ASSERT_FALSE(net.gateway.security.open(net.data.bytes, size, group, 0, decoded, auxiliary));
    for (size_t i = 0; i < net.data.length; ++i) {
        net.data.bytes[i] ^= 1;
        TEST_ASSERT_FALSE(net.gateway.security.open(net.data.bytes, net.data.length, group, 0, decoded, auxiliary));
        net.data.bytes[i] ^= 1;
    }
    TEST_ASSERT_EQUAL_UINT(1, net.deliveries);
}

void restored_credentials_negotiate_fresh_keys_after_both_reboot() {
    Network before;
    before.submit();
    before.frame();
    Network after; // Same persisted provisioning, new entropy for each role.
    after.submit();
    after.frame();
    TEST_ASSERT_EQUAL_UINT(1, before.deliveries);
    TEST_ASSERT_EQUAL_UINT(1, after.deliveries);
    const Roster group{kAdaptivePeriodUs, 1, {{2, 32}}};
    Frame decoded;
    uint8_t auxiliary[challengeBytes]{};
    TEST_ASSERT_FALSE(after.gateway.security.open(before.data.bytes, before.data.length, group, 0, decoded, auxiliary));
    TEST_ASSERT_NOT_EQUAL(0, std::memcmp(before.data.bytes + kHeaderSize, after.data.bytes + kHeaderSize,
                                         before.data.length - kHeaderSize));
}

void tentative_epoch_does_not_clear_confirmed_delivery() {
    Network previous;
    previous.submit();
    previous.frame();
    Network current;
    current.submit();
    current.frame();
    TEST_ASSERT_EQUAL_UINT(1, current.deliveries);
    const auto confirmed = current.client.link.telemetry();
    TEST_ASSERT_TRUE(confirmed.peer.seen);
    // The Client confirmed frame F, whose Beacon started at lattice point F.
    // A Beacon of another session is tentative once the confirmed one has
    // been silent for a period and a guard.
    const uint32_t confirmedFrame = get32(current.beacon.bytes + 16);
    const uint64_t latticeF = kAdaptivePeriodUs + kSlotGuardUs + uint64_t(confirmedFrame - 1) * kAdaptivePeriodUs;
    const auto air = beaconAir(1);
    const auto later = latticeF + air + kAdaptivePeriodUs + kSlotGuardUs + 2000;
    TEST_ASSERT_TRUE(later >= current.now);
    host_clock::set(later);
    current.client.link.update(later, current.client.radio.deliver(previous.beacon));
    const auto tentative = current.client.link.telemetry();
    TEST_ASSERT_TRUE(tentative.peer.seen);
    TEST_ASSERT_EQUAL_UINT64(confirmed.peer.atUs, tentative.peer.atUs);
    TEST_ASSERT_EQUAL_UINT8(confirmed.confirmedDataSf, tentative.confirmedDataSf);

    const Roster group{kAdaptivePeriodUs, 1, {{2, 32}}};
    Frame live;
    TEST_ASSERT_EQUAL_INT(int(CodecResult::OK),
        int(decode(current.beacon.bytes, kHeaderSize + current.beacon.bytes[26], 1, 2, live)));
    // The confirmed session returns with frame F + 2 on its lattice.
    live.frameId += 2;
    CapturedPacket packet;
    TEST_ASSERT_TRUE(current.gateway.security.seal(live, group, 0, packet.bytes, packet.length));
    const auto restoredAt = latticeF + 2 * kAdaptivePeriodUs + air;
    host_clock::set(restoredAt);
    current.client.link.update(restoredAt, current.client.radio.deliver(packet));
    TEST_ASSERT_EQUAL_UINT(live.frameId, current.client.link.telemetry().frame);
    TEST_ASSERT_EQUAL_UINT64(confirmed.peer.atUs, current.client.link.telemetry().peer.atUs);
}

void wrong_and_revoked_client_credentials_are_rejected() {
    Network net;
    net.submit();
    net.frame();
    const Roster group{kAdaptivePeriodUs, 1, {{2, 32}}};
    Storage wrong(config(2));
    wrong.record[28 + publicKeyBytes] ^= 1;
    SecureLink other;
    TEST_ASSERT_NULL(other.load(wrong, config(2), entropy));
    Frame frame;
    uint8_t auxiliary[challengeBytes]{};
    TEST_ASSERT_TRUE(other.open(net.beacon.bytes, net.beacon.length, group, 0, frame, auxiliary));
    other.acceptBeacon(auxiliary, frame.frameId);
    TEST_ASSERT_TRUE(net.gateway.security.open(net.request.bytes, net.request.length, group, 0, frame, auxiliary));
    CapturedPacket wrongRequest;
    TEST_ASSERT_TRUE(other.seal(frame, group, 0, wrongRequest.bytes, wrongRequest.length));
    TEST_ASSERT_FALSE(net.gateway.security.open(wrongRequest.bytes, wrongRequest.length, group, 0, frame, auxiliary));

    Storage revoked(config(1), 2);
    std::memset(revoked.record + 28 + privateKeyBytes, 0, keyBytes);
    SecureLink gatewayWithRevocation;
    TEST_ASSERT_NULL(gatewayWithRevocation.load(revoked, config(1), entropy));
    TEST_ASSERT_NOT_EQUAL(0, gatewayWithRevocation.newBoot(0));
    TEST_ASSERT_FALSE(gatewayWithRevocation.open(net.request.bytes, net.request.length, group, 0, frame, auxiliary));
}

void last_registered_client_waits_and_delivers_on_its_group() {
    Network net(kPopulationLimit, 129);
    const uint64_t firstBeacon = net.now;
    net.submit();
    net.frame();
    TEST_ASSERT_TRUE(net.client.payload.pending());
    TEST_ASSERT_EQUAL_UINT(0, net.client.radio.successfulTxStarts);
    uint8_t profiles[kPopulationLimit];
    std::fill_n(profiles, kPopulationLimit, kBaseSf);
    Rotation schedule{kPopulationLimit};
    uint64_t end = firstBeacon;
    do {
        TEST_ASSERT_GREATER_THAN_UINT(0, schedule.select(1, 32, profiles).count);
        end += kAdaptivePeriodUs;
    } while (schedule.next);
    for (; net.now < end; net.now += 2000) net.tick();
    TEST_ASSERT_EQUAL_UINT(1, net.deliveries);
    TEST_ASSERT_EQUAL_INT(int(PayloadResult::ACCEPTED), int(net.client.payload.result()));
}

void missed_crypto_deadline_does_not_start_radio_tx() {
    Peer gateway(1);
    host_clock::set(0);
    gateway.link.update(0, {}); // Start the session and retune to control SF.
    const uint64_t firstBeacon = kAdaptivePeriodUs + kSlotGuardUs;  // Quiet period after a new session.
    host_clock::set(firstBeacon);
    host_clock::delayAfterNextRead(kControlLaunchUs);
    gateway.link.update(firstBeacon, {});
    TEST_ASSERT_EQUAL_UINT(0, gateway.radio.successfulTxStarts);
    TEST_ASSERT_EQUAL_UINT(1, gateway.link.telemetry().cryptoLate);
}

void secure_reservation_matches_the_published_model() {
    // tools/model_multiclient.py computes these values from the published v7 terms.
    Plan plan;
    plan.count = 3;
    for (uint8_t i = 0; i < plan.count; ++i) plan.slots[i] = {1, 32, kBaseSf};
    TEST_ASSERT_EQUAL_UINT32(13648288, reservationUs(plan) + kAdaptiveTailUs);
    plan.count = 4;
    plan.slots[3] = {1, 32, kBaseSf};
    TEST_ASSERT_EQUAL_UINT32(15597216, reservationUs(plan) + kAdaptiveTailUs);
    Plan single;
    single.count = 1;
    single.slots[0] = {1, 32, phy::maxDataSf};
    // An SF10 Client sends its Request at SF10 (ADR-070).
    TEST_ASSERT_EQUAL_UINT32(12994464, reservationUs(single) + kAdaptiveTailUs);
}

void single_client_closed_form_matches_reservation() {
    // The rotating build asserts that this value fits a frame at the largest size and SF.
    const uint8_t sizes[] = {0, 1, 8, 32, kMaxData};
    for (uint8_t sf = kBaseSf; sf <= phy::maxDataSf; ++sf) {
        for (const auto bytes : sizes) {
            Plan plan;
            plan.count = 1;
            plan.slots[0] = {1, bytes, sf};
            TEST_ASSERT_EQUAL_UINT32(reservationUs(plan), singleReservationUs(bytes, sf));
        }
    }
    TEST_ASSERT_TRUE(singleReservationUs(kMaxData, phy::maxDataSf) + kAdaptiveTailUs <= kAdaptivePeriodUs);
}

void capacity_accounts_for_each_secure_frame_and_guard() {
    for (uint16_t count : {1, 4, 8, 16, 32, 63, 64, 70, 84, 96, 128}) {
        for (uint8_t profile = kBaseSf; profile <= phy::maxDataSf + 1; ++profile) {
            std::array<uint8_t, kPopulationLimit> profiles;
            for (uint16_t i = 0; i < profiles.size(); ++i) {
                profiles[i] = profile <= phy::maxDataSf ? profile :
                    static_cast<uint8_t>(kBaseSf + i % (phy::maxDataSf - kBaseSf + 1));
            }
            Rotation rotation{count};
            unsigned groups = 0, visits = 0;
            do {
                const auto roster = rotation.select(1, 32, profiles.data());
                TEST_ASSERT_TRUE(roster.valid(1));
                Plan ceiling;
                ceiling.count = roster.count;
                for (uint8_t i = 0; i < roster.count; ++i) {
                    TEST_ASSERT_EQUAL_UINT16(visits + 2, roster.nodes[i].id);
                    ceiling.slots[i] = {1, 32, profiles[visits++]};
                }
                TEST_ASSERT_TRUE(ceiling.matches(roster));
                TEST_ASSERT_LESS_OR_EQUAL_UINT(maxPacket, kHeaderSize + grantBytes(roster.count) +
                                               roster.count * echoBytes + signatureBytes);
                ++groups;
            } while (rotation.next);
            TEST_ASSERT_EQUAL_UINT(count, visits);
            std::printf("SECURE_CAPACITY,n=%u,", unsigned(count));
            if (profile <= phy::maxDataSf) std::printf("sf=%u,", unsigned(profile));
            else std::printf("profile=mixed,");
            std::printf("sweep_s=%lu\n", static_cast<unsigned long>(groups) * kAdaptivePeriodUs / 1000000u);
        }
    }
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
        host_clock::set(firstBeacon - kBeaconSealLeadUs);
        gateway.update(host_clock::value(), {});
        TEST_ASSERT_EQUAL_UINT(0, calls.calls[host_adapter::TX]);
        calls.delayUs[slowCall] = kControlLaunchUs;
        host_clock::set(firstBeacon);
        gateway.update(firstBeacon, {});
        TEST_ASSERT_EQUAL_UINT(slowCall == host_adapter::TX ? 1 : 0, calls.calls[host_adapter::TX]);
        TEST_ASSERT_EQUAL_UINT(0, calls.calls[host_adapter::SET_TX]);
        TEST_ASSERT_TRUE(driver.receiving());

        calls.delayUs[slowCall] = 0;
        host_clock::set(firstBeacon + kAdaptivePeriodUs - kBeaconSealLeadUs);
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
    const AdrRule rules[] = {AdrRule::LEGACY, AdrRule::MARGIN_EWMA, AdrRule::MARGIN_KALMAN};
    for (uint32_t seed = 21; seed <= 23; ++seed) {
        soak::Settings settings;
        settings.seed = seed;
        settings.rule = rules[seed % 3];
        settings.clients = seed == 22 ? 8 : 12;
        settings.registered = seed == 22 ? 8 : 16;
        settings.frames = 60;
        soak::Network network(settings);
        network.run();
        network.report("secure");
        TEST_ASSERT_GREATER_THAN_UINT(0, network.deliveries());
    }
    // Frequent resets exercise epoch changes, stale Grants and cached ciphertext.
    for (uint32_t seed = 121; seed <= 123; ++seed) {
        soak::Settings settings;
        settings.seed = seed;
        settings.rule = rules[seed % 3];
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

namespace {
// Frames in one v7 sweep of the full registry when every position needs one DATA SF.
unsigned secureSweepFrames(uint8_t sf) {
    std::array<uint8_t, kPopulationLimit> profiles;
    profiles.fill(sf);
    Rotation rotation{kPopulationLimit};
    unsigned frames = 0;
    do {
        TEST_ASSERT_TRUE(rotation.select(1, kDefaultPayloadCeiling, profiles.data()).count);
        ++frames;
    } while (rotation.next);
    return frames;
}
}

// One Gateway with 128 provisioned Clients on an ideal channel. Signed
// control, authenticated Requests and encrypted DATA serve every registry
// position exactly once in one sweep. Every Client verifies every Beacon,
// so this run is slow on the host. The rotating suite runs two sweeps.
void full_secure_registry_serves_each_of_128_clients_once_per_sweep() {
    soak::Settings settings;
    settings.seed = 228;
    settings.clients = kPopulationLimit;
    settings.registered = kPopulationLimit;
    settings.controlLossPerMille = settings.dataLossPerMille = 0;
    settings.stallPerMille = settings.refusePerMille = 0;
    settings.clientRebootPerMille = settings.gatewayRebootPerMille = 0;
    settings.mobilityPerMille = settings.outagePerMille = 0;
    const unsigned sweep = secureSweepFrames(kBaseSf);
    settings.frames = 1 + sweep;  // The quiet superframe after boot, then one sweep.
    soak::Network network(settings);
    network.run();
    network.report("secure_128_ideal");
    std::printf("SWEEP,profile=secure,clients=%u,sf=%u,frames=%u,seconds=%lu\n", unsigned(kPopulationLimit),
                unsigned(kBaseSf), sweep, static_cast<unsigned long>(sweep) * kAdaptivePeriodUs / 1000000u);
    TEST_ASSERT_EQUAL_UINT(kPopulationLimit, network.deliveries());
    for (uint16_t i = 0; i < kPopulationLimit; ++i) {
        const auto& client = network.client(i);
        TEST_ASSERT_EQUAL_UINT_MESSAGE(1, network.deliveriesFrom(client.id), "Gateway deliveries per Client");
        TEST_ASSERT_EQUAL_UINT_MESSAGE(1, client.accepted, "Client ACKs per Client");
        TEST_ASSERT_EQUAL_UINT(0, client.missing + client.unknown);
    }
}

// The full v7 registry with loss, stalls, refusals, resets and changing
// links. Checks the calendar, authentication and ACK invariants.
void randomized_128_client_secure_rotation_keeps_invariants() {
    soak::Settings settings;
    settings.seed = 231;
    settings.rule = AdrRule::LEGACY;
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
// stalls. The Request SNR in this model sits about one SF below the DATA
// reach, and a v7 sweep of the mixed registry takes about 45-60 frames, so
// each review is one sweep (ERR-095).
struct FloorResult {
    unsigned clients[4]{};
    unsigned waiting[4]{};
    uint32_t latestFirst[4]{};  // Latest first delivery among Clients that delivered.
};

FloorResult stationarySweep(uint32_t seed, AdrRule rule, unsigned frames) {
    soak::Settings settings;
    settings.seed = seed;
    settings.rule = rule;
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
    std::printf("STATIONARY,seed=%lu,rule=%s,frames=%u,options=%s", static_cast<unsigned long>(seed),
                adrRuleName(rule), frames, adrOptionsName());
    for (unsigned floor = 0; floor < 4; ++floor)
        std::printf(",sf%u=%u/%u/%lu", kBaseSf + floor, result.clients[floor], result.waiting[floor],
                    static_cast<unsigned long>(result.latestFirst[floor]));
    std::printf("\n");
    return result;
}

// ERR-095. With the budget hold and the one-miss climb of a fresh session,
// every Client delivers within kStationaryFrames of the Gateway start,
// including the Clients that need SF10.
constexpr unsigned kStationaryFrames = 400;  // 100 min at 15 s per frame.
void stationary_128_client_registry_reaches_every_client() {
    const auto result = stationarySweep(42, AdrRule::LEGACY, kStationaryFrames);
    for (unsigned floor = 0; floor < 4; ++floor) {
        TEST_ASSERT_GREATER_THAN_UINT(0, result.clients[floor]);
        TEST_ASSERT_EQUAL_UINT_MESSAGE(0, result.waiting[floor], "A Client never delivered");
    }
}

#if defined(ADAPTIVE_LORA_LONG_SOAK)
// Opt-in ERR-095 evidence: the stationary case over seeds 41-48 and two ADR
// rules, printed per SF floor as clients/waiting/latest first-delivery frame.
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
        for (const auto rule : {AdrRule::LEGACY, AdrRule::MARGIN_KALMAN}) {
            const auto result = stationarySweep(seed, rule, kStationaryFrames);
            for (unsigned floor = 0; floor < 4; ++floor) waiting += result.waiting[floor];
        }
    }
    TEST_ASSERT_EQUAL_UINT_MESSAGE(0, waiting, "A Client never delivered");
}
#endif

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
    RUN_TEST(secure_exchange_and_retry_reuse_ciphertext);
    RUN_TEST(gateway_without_airtime_defers_the_beacon);
    RUN_TEST(asymmetric_loss_keeps_other_client_and_never_invents_an_ack);
    RUN_TEST(client_without_airtime_withholds_its_request);
    RUN_TEST(measured_signing_delay_allows_signed_control_and_retries);
    RUN_TEST(signed_retry_grant_recovers_from_failed_primary_launch);
    RUN_TEST(signed_second_bitmap_is_applied_on_the_first_poll_after_a_stall);
    RUN_TEST(secure_continuous_reports_resume_after_beacon_blackout);
    RUN_TEST(eight_secure_clients_continue_through_grant_and_bitmap_loss);
    RUN_TEST(altered_beacon_request_grant_ack_and_data_are_rejected);
    RUN_TEST(failed_read_and_invalid_provisioning_keep_radio_off);
    RUN_TEST(serial_probe_requires_a_provisioned_client_and_preserves_pending_payload);
    RUN_TEST(default_secure_client_requests_32_bytes_without_serial_input);
    RUN_TEST(secure_logs_carry_no_payload_or_credential_bytes);
    RUN_TEST(secure_display_distinguishes_beacon_sync_and_exchange_age);
    RUN_TEST(gateway_grant_failures_keep_an_active_clients_sf_trial);
    RUN_TEST(missed_sf10_grant_keeps_a_fresh_sessions_trial);
    RUN_TEST(first_data_sf_follows_the_request_start_option);
    RUN_TEST(sf10_client_keeps_its_requests_when_sf9_stops_reaching_the_gateway);
    RUN_TEST(client_beyond_sf9_uplink_joins_through_an_sf10_request_slot);
    RUN_TEST(fresh_client_heard_in_a_boosted_slot_skips_the_climb);
    RUN_TEST(idle_client_with_a_strong_request_keeps_its_sf);
    RUN_TEST(missed_beacon_launch_does_not_spend_request_hold);
    RUN_TEST(only_on_time_beacon_completions_age_a_silent_position);
    RUN_TEST(returning_client_resumes_its_confirmed_sf_after_an_outage);
    RUN_TEST(strong_client_keeps_sf7_after_a_lost_first_grant);
    RUN_TEST(fresh_client_with_a_thin_margin_climbs_after_one_miss);
    RUN_TEST(gateway_stall_across_a_primary_slot_does_not_train_adr);
    RUN_TEST(lower_sf_trial_expires_without_a_receipt);
    RUN_TEST(missed_beacon_launch_does_not_age_an_sf_trial);
    RUN_TEST(outage_during_a_downshift_trial_returns_to_the_previous_sf);
    RUN_TEST(old_grant_cannot_activate_a_restarted_client);
    RUN_TEST(wire_shape_and_gateway_restart_reject_old_requests);
    RUN_TEST(data_rejects_each_altered_byte_and_all_short_lengths);
    RUN_TEST(restored_credentials_negotiate_fresh_keys_after_both_reboot);
    RUN_TEST(tentative_epoch_does_not_clear_confirmed_delivery);
    RUN_TEST(wrong_and_revoked_client_credentials_are_rejected);
    RUN_TEST(last_registered_client_waits_and_delivers_on_its_group);
    RUN_TEST(missed_crypto_deadline_does_not_start_radio_tx);
    RUN_TEST(capacity_accounts_for_each_secure_frame_and_guard);
    RUN_TEST(single_client_closed_form_matches_reservation);
    RUN_TEST(secure_reservation_matches_the_published_model);
    RUN_TEST(radio_stages_secure_packet_and_propagates_bounded_launch_failure);
    RUN_TEST(secure_beacon_preparation_overrun_does_not_issue_set_tx);
    RUN_TEST(scheduled_set_tx_rechecks_deadline_after_rf_switch);
    RUN_TEST(scheduled_set_tx_does_not_request_radiolib_busy_wait);
    RUN_TEST(randomized_secure_soak_keeps_slots_and_ack_meaning);
    RUN_TEST(full_secure_registry_serves_each_of_128_clients_once_per_sweep);
    RUN_TEST(randomized_128_client_secure_rotation_keeps_invariants);
    RUN_TEST(stationary_128_client_registry_reaches_every_client);
    return UNITY_END();
}
