// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "fuzz_check.h"
#include "secure_fixture.h"

namespace adaptive_lora::fuzz {
struct Packet {
    uint8_t bytes[secure::maxPacket]{};
    size_t length = 0;
    const char* name = nullptr;
};

class EnvelopeFixture {
public:
    EnvelopeFixture() {
        FUZZ_CHECK(!gateway.load(gatewayStore_, gatewayConfig_, fixtureEntropy));
        FUZZ_CHECK(!client.load(clientStore_, clientConfig_, fixtureEntropy));
        const auto session = gateway.newBoot(0);
        const auto boot = client.newBoot(0);
        FUZZ_CHECK(session && boot);
        beacon_frame::Beacon roster;
        roster.n = 2;
        roster.entries[0] = {0, 9, 32};
        roster.entries[1] = {1, 9, 32};
        auto& beacon = packets[0];
        beacon.name = "beacon";
        FUZZ_CHECK(gateway.sealBeacon({session, 7}, roster, beacon.bytes, beacon.length));
        uint8_t epoch[secure::epochBytes];
        FUZZ_CHECK(client.verifyBeacon(beacon.bytes, beacon.length, epoch));
        client.acceptEpoch(epoch);

        auto& data = packets[1];
        data.name = "data";
        uint8_t sample[32]{};
        const DataIdentity identity{{session, 7}, boot, 2, 0, 9, sizeof(sample), 3, false};
        FUZZ_CHECK(client.sealData(identity, sample, data.bytes, data.length));
        uint8_t payload[64];
        FUZZ_CHECK(gateway.openData(data.bytes, data.length, identity, payload));

        auto& feedback = packets[2];
        feedback.name = "feedback";
        roster.m = roster.n;
        roster.e = roster.ackBack = 1;
        roster.bitmap = 1;
        std::memcpy(roster.echoes[0].tag, data.bytes + data.length - secure::tagBytes, beacon_frame::kTagEchoBytes);
        FUZZ_CHECK(gateway.sealBeacon({session, 8}, roster, feedback.bytes, feedback.length));
        FUZZ_CHECK(client.verifyBeacon(feedback.bytes, feedback.length, epoch));
    }

    SecureLink gateway, client;
    Packet packets[3];

private:
    const DeviceConfig gatewayConfig_ = device(DeviceRole::GATEWAY);
    const DeviceConfig clientConfig_ = device(DeviceRole::CLIENT);
    const CredentialFixture gatewayRecord_{gatewayConfig_, 2};
    const CredentialFixture clientRecord_{clientConfig_, 2};
    Storage gatewayStore_{gatewayRecord_};
    Storage clientStore_{clientRecord_};
};
}
