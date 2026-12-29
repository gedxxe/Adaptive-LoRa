// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
// Seeded, structure-aware fuzzing of every parser that takes bytes from the
// radio, the serial console or flash: the inner frame codec, the roster and
// plan readers, the wire v7 envelope, the role record decoder, the console
// and the credential loader. Each run is deterministic. It shows that the
// parsers keep their invariants and refuse altered input. MinGW GCC has no
// sanitizers; CI runs this suite under ASan and UBSan (docs/en/CI.md).
#include <Arduino.h>
#include <unity.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include "app/provisioning_console.h"
#include "app/secure_link.h"
#include "board_profile.h"
#include "../support/soak_network.h"

using namespace adaptive_lora;
using namespace adaptive_lora::multiclient;
using namespace adaptive_lora::test;

namespace {
struct Rng {
    uint64_t state;
    explicit Rng(uint64_t seed) : state(seed ? seed : 1) {}
    uint32_t next() {
        state ^= state << 13;
        state ^= state >> 7;
        state ^= state << 17;
        return uint32_t(state >> 16);
    }
    uint32_t below(uint32_t n) { return n ? next() % n : 0; }
    uint8_t byte() { return uint8_t(next()); }
};

Frame baseFrame(MessageType type, uint16_t source, uint16_t destination) {
    Frame f;
    f.type = type;
    f.networkId = 1;
    f.sourceId = source;
    f.destinationId = destination;
    f.bootId = 0x1234;
    f.frameId = 7;
    f.scheduleVersion = kScheduleVersion;
    return f;
}

// One valid inner frame of each type.
size_t validFrame(unsigned kind, uint8_t* bytes) {
    Frame f;
    switch (kind % 5) {
        case 0: {
            f = baseFrame(MessageType::BEACON, 1, kGroup);
            Roster roster{kAdaptivePeriodUs, 3, {{2, 32}, {3, 16, phy::maxDataSf}, {4, 16}}};
            writeRoster(f, roster);
            break;
        }
        case 1: {
            f = baseFrame(MessageType::SLOT_GRANT, 1, kGroup);
            Plan plan;
            plan.count = 2;
            plan.slots[0] = {0x55, 32, 9};
            writePlan(f, plan);
            break;
        }
        case 2:
            f = baseFrame(MessageType::PAYLOAD_REQUEST, 2, 1);
            f.sequence = uint16_t(f.frameId);
            f.payloadLength = kRequestSize;
            put32(f.payload, 0x1234);
            f.payload[4] = 32;
            break;
        case 3:
            f = baseFrame(MessageType::DATA, 2, 1);
            f.sequence = uint16_t(f.frameId);
            f.payloadLength = kPayloadPrefix + 32;
            put32(f.payload, 0x1234);
            break;
        default:
            f = baseFrame(MessageType::ACK_BITMAP, 1, kGroup);
            f.sequence = 1;
            f.payloadLength = feedbackBytes(2);
            f.payload[0] = 2;
            f.payload[1] = 1;
            put32(f.payload + 3, 0x55);
            break;
    }
    size_t length = 0;
    TEST_ASSERT_EQUAL_INT(int(CodecResult::OK), int(encode(f, bytes, kMaxFrameSize, length)));
    return length;
}

void mutate(Rng& rng, uint8_t* bytes, size_t& length, size_t capacity) {
    switch (rng.below(5)) {
        case 0: bytes[rng.below(uint32_t(length))] ^= uint8_t(1u << rng.below(8)); break;
        case 1: bytes[rng.below(uint32_t(length))] = rng.byte(); break;
        case 2: length = rng.below(uint32_t(length) + 1); break;
        case 3:
            if (length < capacity) bytes[length++] = rng.byte();
            break;
        default:  // Length and count fields are the usual targets.
            bytes[26] = rng.byte();
            if (length > kHeaderSize + 4) bytes[kHeaderSize + rng.below(5)] = rng.byte();
            break;
    }
}

// The codec either refuses a frame or returns one that re-encodes to the
// same bytes and stays inside the frame limits.
void frame_codec_refuses_or_round_trips_every_input() {
    Rng rng(0xC0DEC);
    unsigned accepted = 0;
    uint8_t bytes[kMaxFrameSize + 16];
    for (unsigned i = 0; i < 200000; ++i) {
        size_t length;
        if (i % 2) {
            length = rng.below(sizeof(bytes) + 1);
            for (size_t b = 0; b < length; ++b) bytes[b] = rng.byte();
        } else {
            length = validFrame(rng.below(5), bytes);
            for (unsigned m = rng.below(4) + 1; m; --m) if (length) mutate(rng, bytes, length, sizeof(bytes));
        }
        Frame f;
        const auto result = decode(bytes, length, 1, 1, f);
        if (result != CodecResult::OK) continue;
        ++accepted;
        TEST_ASSERT_TRUE(f.payloadLength <= kMaxPayloadSize);
        uint8_t again[kMaxFrameSize];
        size_t againLength = 0;
        TEST_ASSERT_EQUAL_INT(int(CodecResult::OK), int(encode(f, again, sizeof(again), againLength)));
        TEST_ASSERT_EQUAL_UINT(length, againLength);
        TEST_ASSERT_EQUAL_UINT8_ARRAY(bytes, again, length);
        if (f.type == MessageType::BEACON) {
            Roster roster;
            TEST_ASSERT_TRUE(readRoster(f, roster));
            TEST_ASSERT_TRUE(roster.valid(f.sourceId));
            TEST_ASSERT_TRUE(roster.grantStart() < kCalendarLimitUs);
        }
    }
    std::printf("FUZZ_CODEC,inputs=200000,accepted=%u\n", accepted);
    TEST_ASSERT_TRUE(accepted > 1000);
}

// Sealed packets of each direction: every altered copy fails to open, and
// random bytes never open.
void secure_envelope_opens_only_unaltered_packets() {
    DeviceConfig gc, cc;
    gc.role = DeviceRole::GATEWAY;
    gc.nodeId = 1;
    gc.site = attenuatedSite();
    cc.role = DeviceRole::CLIENT;
    cc.nodeId = 2;
    cc.site = attenuatedSite();
    soak::Credentials gs(gc, 2), cs(cc, 2);
    SecureLink gateway, client;
    TEST_ASSERT_NULL(gateway.load(gs, gc, soak::soakEntropy));
    TEST_ASSERT_NULL(client.load(cs, cc, soak::soakEntropy));
    const uint32_t session = gateway.newBoot(0);
    TEST_ASSERT_NOT_EQUAL(0, session);
    beacon_frame::v10::Beacon roster;
    roster.n = roster.count[0] = 2;
    roster.ceiling = 32;
    roster.entries[0] = {0, 9, 32};
    roster.entries[1] = {1, 9, 32};
    uint8_t sealedBeacon[kRadioPacketLimit], sealedData[kRadioPacketLimit];
    size_t beaconLength = 0, dataLength = 0;
    TEST_ASSERT_TRUE(gateway.sealSpan({session, 1}, roster, sealedBeacon, beaconLength));
    uint8_t epoch[secure::epochBytes];
    TEST_ASSERT_TRUE(client.verifySpan(sealedBeacon, beaconLength, epoch));
    client.acceptEpoch(epoch);
    uint8_t sample[32]{}, decoded[64];
    DataIdentity identity{{session, 1}, client.newBoot(0), 2, 0, 9, sizeof(sample), 0, false};
    TEST_ASSERT_TRUE(client.sealSpanData(identity, sample, sealedData, dataLength));
    TEST_ASSERT_TRUE(gateway.openSpanData(sealedData, dataLength, identity, decoded));
    for (size_t i = 0; i < dataLength; ++i) {
        TEST_ASSERT_FALSE(gateway.openSpanData(sealedData, i, identity, decoded));
        sealedData[i] ^= 1;
        TEST_ASSERT_FALSE(gateway.openSpanData(sealedData, dataLength, identity, decoded));
        sealedData[i] ^= 1;
    }

    Rng rng(0x5EA1);
    uint8_t bytes[kRadioPacketLimit + 8];
    unsigned refused = 0;
    // Signature checks are slow on the host, so the Client side runs fewer cases.
    for (unsigned i = 0; i < 24000; ++i) {
        const bool toGateway = i % 8;
        const uint8_t* source = toGateway ? sealedData : sealedBeacon;
        size_t length = toGateway ? dataLength : beaconLength;
        if (i % 16 == 15) {
            length = rng.below(sizeof(bytes) + 1);
            for (size_t b = 0; b < length; ++b) bytes[b] = rng.byte();
        } else {
            std::memcpy(bytes, source, length);
            for (unsigned m = rng.below(3) + 1; m; --m) if (length) mutate(rng, bytes, length, sizeof(bytes));
        }
        const bool same = length == (toGateway ? dataLength : beaconLength) && !std::memcmp(bytes, source, length);
        DataIdentity data;
        BeaconIdentity beacon;
        beacon_frame::v10::Beacon body;
        const bool ok = toGateway
            ? gateway.inspectSpanData(bytes, length, data) && gateway.openSpanData(bytes, length, identity, decoded)
            : client.inspectSpan(bytes, length, beacon, body) && client.verifySpan(bytes, length, epoch);
        TEST_ASSERT_EQUAL_MESSAGE(same, ok, "An altered or random envelope opened");
        if (!ok) ++refused;
    }
    std::printf("FUZZ_ENVELOPE,inputs=24000,refused=%u\n", refused);
}

// The role record decoder accepts only records that validate and encode to
// the same bytes.
void role_record_decoder_accepts_only_valid_records() {
    DeviceConfig valid;
    valid.role = DeviceRole::CLIENT;
    valid.nodeId = 2;
    valid.site = attenuatedSite();
    uint8_t good[kConfigBlobSize];
    TEST_ASSERT_TRUE(encodeConfig(valid, good, sizeof(good)));
    Rng rng(0x0C0F16);
    unsigned accepted = 0;
    uint8_t bytes[kConfigBlobSize + 8];
    for (unsigned i = 0; i < 100000; ++i) {
        size_t length = kConfigBlobSize;
        if (i % 3 == 0) {
            length = rng.below(sizeof(bytes) + 1);
            for (size_t b = 0; b < length; ++b) bytes[b] = rng.byte();
        } else {
            std::memcpy(bytes, good, sizeof(good));
            for (unsigned m = rng.below(2) + 1; m; --m) bytes[rng.below(kConfigBlobSize)] ^= uint8_t(1u << rng.below(8));
        }
        DeviceConfig decoded;
        uint16_t schema = 0;
        const char* error = decodeConfig(bytes, length, decoded, &schema);
        if (error) continue;
        ++accepted;
        TEST_ASSERT_NULL(validateConfig(decoded));
        uint8_t again[kConfigBlobSize];
        TEST_ASSERT_TRUE(encodeConfig(decoded, again, sizeof(again)));
        if (length == kConfigBlobSize) TEST_ASSERT_EQUAL_UINT8_ARRAY(bytes, again, kConfigBlobSize);
    }
    std::printf("FUZZ_ROLE_RECORD,inputs=100000,accepted=%u\n", accepted);
}

// The console keeps its line bound and never stages a value outside the
// field's range, whatever bytes arrive. Lines come from the command
// grammar, then random corruption, so both valid and broken commands occur.
void console_stays_bounded_under_random_bytes() {
    static const char* const keys[] = {"role", "network-id", "node-id", "gateway-id", "frequency-khz",
        "tx-power-dbm", "payload-bytes", "workload", "rf-profile", "band-filter", "antenna-gain-dbi",
        "feeder-loss-db", "hello-interval-ms", "unknown"};
    static const char* const values[] = {"gateway", "client", "application", "synthetic", "ID_920_923",
        "US_FCC_15_249", "fitted", "none", "-9", "-10", "22", "23", "0", "1", "64", "65", "921500", "902000",
        "65535", "65536", "99999999999", "1.5", "-0.1", "3000", "30.0", ""};
    static const char* const commands[] = {"status", "help", "probe", "health", "reboot", "config show",
        "config save", "config"};
    Rng rng(0xC0FFEE);
    ProvisioningConsole console;
    DeviceConfig start;
    start.role = DeviceRole::CLIENT;
    start.nodeId = 2;
    start.site = attenuatedSite();
    console.begin(start);
    unsigned updated = 0, errors = 0, lines = 0;
    char line[200];
    for (unsigned i = 0; i < 60000; ++i) {
        int n;
        const uint32_t shape = rng.below(10);
        if (shape < 6) {
            n = std::snprintf(line, sizeof(line), "config set %s %s", keys[rng.below(sizeof(keys) / sizeof(keys[0]))],
                              values[rng.below(sizeof(values) / sizeof(values[0]))]);
        } else if (shape < 8) {
            n = std::snprintf(line, sizeof(line), "%s", commands[rng.below(sizeof(commands) / sizeof(commands[0]))]);
        } else {
            n = int(rng.below(sizeof(line) - 1));
            for (int b = 0; b < n; ++b) line[b] = char(rng.below(256));
        }
        n = n < 0 ? 0 : std::min(n, int(sizeof(line) - 1));
        for (unsigned m = rng.below(3); m && n; --m) line[rng.below(uint32_t(n))] = char(rng.below(256));
        for (int b = 0; b < n; ++b) {
            const auto action = console.feed(line[b]);
            if (action == ConsoleAction::ERROR) ++errors;
        }
        const auto action = console.feed('\n');
        ++lines;
        if (action == ConsoleAction::UPDATED) ++updated;
        if (action == ConsoleAction::ERROR) ++errors;
        TEST_ASSERT_NOT_NULL(console.error());
        const auto& c = console.staging();
        TEST_ASSERT_TRUE(c.payloadCeiling >= 1 && c.payloadCeiling <= kMaxData);
        TEST_ASSERT_TRUE(board::validFrequency(c.rf.frequencyKhz));
        TEST_ASSERT_TRUE(c.rf.txPowerDbm >= board::minTxPowerDbm && c.rf.txPowerDbm <= board::maxTxPowerDbm);
        TEST_ASSERT_TRUE(c.networkId >= 1 && c.nodeId >= 1 && c.gatewayId >= 1);
    }
    std::printf("FUZZ_CONSOLE,lines=%u,updated=%u,errors=%u\n", lines, updated, errors);
    TEST_ASSERT_TRUE(updated > 1000 && errors > 1000);
}

// Credential records with altered headers, lengths and keys either load
// with a consistent registry or are refused with a reason.
struct RawCredentials final : ConfigStorage {
    uint8_t record[28 + secure::privateKeyBytes + secure::keyBytes * kPopulationLimit + 8]{};
    size_t length = 0;
    bool begin(const char* name, bool) override { return !std::strcmp(name, "alora_sec") || !std::strcmp(name, "alora_ses"); }
    size_t getBytesLength(const char*) override { return length; }
    size_t getBytes(const char*, void* out, size_t capacity) override {
        if (capacity < length) return 0;
        std::memcpy(out, record, length);
        return length;
    }
    size_t putBytes(const char*, const void*, size_t) override { return 0; }
    void end() override {}
};

void credential_loader_refuses_altered_records() {
    Rng rng(0xA107);
    unsigned loaded = 0;
    for (unsigned i = 0; i < 6000; ++i) {
        DeviceConfig c;
        c.role = i % 2 ? DeviceRole::GATEWAY : DeviceRole::CLIENT;
        c.nodeId = c.role == DeviceRole::GATEWAY ? 1 : 2;
        c.site = attenuatedSite();
        soak::Credentials genuine(c, 4);
        RawCredentials raw;
        raw.length = genuine.length;
        std::memcpy(raw.record, genuine.record, genuine.length);
        for (unsigned m = rng.below(3) + 1; m; --m) {
            switch (rng.below(4)) {
                case 0: raw.record[rng.below(28)] = rng.byte(); break;       // Header and generation.
                case 1: raw.length = rng.below(uint32_t(sizeof(raw.record)) + 1); break;
                case 2: raw.record[11] = rng.byte(); break;                    // Registry size.
                default: raw.record[28 + rng.below(uint32_t(raw.length > 28 ? raw.length - 28 : 1))] = rng.byte();
            }
        }
        SecureLink security;
        const char* error = security.load(raw, c, soak::soakEntropy);
        if (error) {
            TEST_ASSERT_EQUAL_UINT16(0, security.population());
            continue;
        }
        ++loaded;
        TEST_ASSERT_TRUE(security.population() >= 1 && security.population() <= kPopulationLimit);
        TEST_ASSERT_TRUE(registeredClient(2, 1, security.population()));
    }
    std::printf("FUZZ_CREDENTIALS,inputs=6000,loaded=%u\n", loaded);
}
}  // namespace

void setUp() { Serial.reset(); }
void tearDown() {}

int main() {
    UNITY_BEGIN();
    RUN_TEST(frame_codec_refuses_or_round_trips_every_input);
    RUN_TEST(secure_envelope_opens_only_unaltered_packets);
    RUN_TEST(role_record_decoder_accepts_only_valid_records);
    RUN_TEST(console_stays_bounded_under_random_bytes);
    RUN_TEST(credential_loader_refuses_altered_records);
    return UNITY_END();
}
