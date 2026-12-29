// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
// Writes the seed corpus of each fuzz target with the production encoders,
// and synthetic test records. Usage: seeds DIR. The target directories
// under DIR must already exist.
#include <cstdio>
#include <cstring>
#include <string>
#include "common/config/device_config.h"
#include "common/protocol/multiclient_protocol.h"
#include "../../../test/support/rf_test_site.h"
#include "envelope_fixture.h"

using namespace adaptive_lora;
using namespace adaptive_lora::multiclient;

namespace {
bool save(const std::string& path, const void* bytes, size_t length) {
    FILE* file = std::fopen(path.c_str(), "wb");
    if (!file) return false;
    const bool ok = std::fwrite(bytes, 1, length, file) == length;
    return std::fclose(file) == 0 && ok;
}

Frame base(MessageType type, uint16_t source, uint16_t destination) {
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

bool frame(const std::string& path, const Frame& f) {
    uint8_t bytes[kMaxFrameSize];
    size_t length = 0;
    return encode(f, bytes, sizeof(bytes), length) == CodecResult::OK && save(path, bytes, length);
}
}  // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "usage: seeds DIR\n");
        return 2;
    }
    const std::string dir = argv[1];
    bool ok = true;

    Frame beacon = base(MessageType::BEACON, 1, kGroup);
    writeRoster(beacon, Roster{kAdaptivePeriodUs, 3, {{2, 32}, {3, 16, phy::maxDataSf}, {4, 16}}});
    ok &= frame(dir + "/frame_codec/beacon", beacon);

    Frame grant = base(MessageType::SLOT_GRANT, 1, kGroup);
    Plan plan;
    plan.count = 2;
    plan.slots[0] = {0x55, 32, 9};
    writePlan(grant, plan);
    ok &= frame(dir + "/frame_codec/grant", grant);

    Frame request = base(MessageType::PAYLOAD_REQUEST, 2, 1);
    request.sequence = uint16_t(request.frameId);
    request.payloadLength = kRequestSize;
    put32(request.payload, 0x1234);
    request.payload[4] = 32;
    ok &= frame(dir + "/frame_codec/request", request);

    Frame data = base(MessageType::DATA, 2, 1);
    data.sequence = uint16_t(data.frameId);
    data.payloadLength = kPayloadPrefix + 32;
    put32(data.payload, 0x1234);
    ok &= frame(dir + "/frame_codec/data", data);

    Frame feedback = base(MessageType::ACK_BITMAP, 1, kGroup);
    feedback.sequence = 1;
    feedback.payloadLength = feedbackBytes(2);
    feedback.payload[0] = 2;
    feedback.payload[1] = 1;
    put32(feedback.payload + 3, 0x55);
    ok &= frame(dir + "/frame_codec/feedback", feedback);

    DeviceConfig client;
    client.role = DeviceRole::CLIENT;
    client.nodeId = 2;
    client.site = test::attenuatedSite();
    DeviceConfig gateway = client;
    gateway.role = DeviceRole::GATEWAY;
    gateway.nodeId = 1;
    uint8_t record[kConfigBlobSize];
    ok &= encodeConfig(client, record, sizeof(record)) && save(dir + "/role_record/client", record, sizeof(record));
    ok &= encodeConfig(gateway, record, sizeof(record)) && save(dir + "/role_record/gateway", record, sizeof(record));

    static const char* const lines[] = {
        "config set role gateway\n", "config set node-id 7\nconfig show\n",
        "config set frequency-khz 921500\n", "config set tx-power-dbm -9\n",
        "config set rf-profile ID_920_923\n", "config set antenna-gain-dbi 3.0\n",
        "config set feeder-loss-db 1.5\n", "config set band-filter fitted\n",
        "config set payload-bytes 64\n", "config set hello-interval-ms 3000\n",
        "config set workload application\n", "status\nhelp\nprobe\nhealth\n",
    };
    for (size_t i = 0; i < sizeof(lines) / sizeof(lines[0]); ++i)
        ok &= save(dir + "/console/line" + std::to_string(i), lines[i], std::strlen(lines[i]));

    fuzz::EnvelopeFixture envelope;
    for (const auto& packet : envelope.packets)
        ok &= save(dir + "/envelope/" + packet.name, packet.bytes, packet.length);
    for (unsigned i : {1u, 3u}) {
        const auto& packet = envelope.packets[i];
        ok &= save(dir + "/span_data/" + packet.name, packet.bytes, packet.length);
    }
    namespace v10 = beacon_frame::v10;
    v10::Beacon span;
    uint8_t body[kRadioPacketLimit];
    auto size = v10::encode(span, body, sizeof(body));
    ok &= size && save(dir + "/span_beacon/empty", body, size);
    span.frames = 32;
    span.ceiling = 64;
    span.n = span.count[0] = 4;
    for (uint8_t i = 0; i < span.n; ++i) {
        span.entries[i] = {i, uint8_t(7 + i), span.ceiling};
        span.every[i] = 1;
    }
    span.ackBack = 32;
    span.m = v10::kMaxSlots;
    span.bitmap.set(v10::kMaxSlots - 1);
    span.o = 1;
    span.open[0] = {127, 31};
    span.e = 2;
    span.echoes[0].slot = v10::kMaxSlots - 1;
    span.echoes[1].slot = v10::kMaxSlots;
    size = v10::encode(span, body, sizeof(body));
    ok &= size && save(dir + "/span_beacon/repeats-and-feedback", body, size);

    const fuzz::CredentialFixture clientKeys(client, 2);
    const fuzz::CredentialFixture gatewayKeys(gateway, 2);
    const fuzz::CredentialFixture fullRegistry(gateway, kPopulationLimit);
    ok &= save(dir + "/credentials/client", clientKeys.bytes.data(), clientKeys.length);
    ok &= save(dir + "/credentials/gateway", gatewayKeys.bytes.data(), gatewayKeys.length);
    ok &= save(dir + "/credentials/full-registry", fullRegistry.bytes.data(), fullRegistry.length);
    const fuzz::CredentialFixture boundClient(client, 2, true);
    const fuzz::CredentialFixture boundGateway(gateway, kPopulationLimit, true);
    auto shiftedClient = client;
    shiftedClient.rf.frequencyKhz += 125;
    const fuzz::CredentialFixture mismatched(shiftedClient, 2, true);
    ok &= save(dir + "/credentials/bound-client", boundClient.bytes.data(), boundClient.length);
    ok &= save(dir + "/credentials/bound-full-registry", boundGateway.bytes.data(), boundGateway.length);
    ok &= save(dir + "/credentials/bound-profile-mismatch", mismatched.bytes.data(), mismatched.length);

    if (!ok) {
        std::fprintf(stderr, "seeds: could not write the corpus\n");
        return 1;
    }
    return 0;
}
