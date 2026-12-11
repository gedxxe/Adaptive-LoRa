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
        const uint32_t session = gateway.newBoot(0);
        FUZZ_CHECK(session != 0);

        Frame beacon = base(MessageType::BEACON, 1, kGroup, session);
        writeRoster(beacon, roster);
        seal(beacon, gateway, packets[0], "beacon");

        Frame opened;
        uint8_t auxiliary[secure::challengeBytes]{};
        FUZZ_CHECK(client.open(packets[0].bytes, packets[0].length, roster, 0, opened, auxiliary));
        client.acceptBeacon(auxiliary, opened.frameId);

        Frame request = base(MessageType::PAYLOAD_REQUEST, 2, 1, 0x9876);
        request.sequence = uint16_t(request.frameId);
        request.payloadLength = kRequestSize;
        put32(request.payload, session);
        request.payload[4] = 32;
        seal(request, client, packets[1], "request");
        FUZZ_CHECK(gateway.open(packets[1].bytes, packets[1].length, roster, 0, opened, auxiliary));
        gateway.acceptRequest(0, auxiliary);

        Frame grant = base(MessageType::SLOT_GRANT, 1, kGroup, session);
        Plan plan;
        plan.count = roster.count;
        plan.slots[0] = {request.bootId, 32, 9};
        writePlan(grant, plan);
        seal(grant, gateway, packets[2], "grant");
        FUZZ_CHECK(client.open(packets[2].bytes, packets[2].length, roster, 0, opened, auxiliary));

        Frame data = base(MessageType::DATA, 2, 1, request.bootId);
        data.sequence = uint16_t(data.frameId);
        data.payloadLength = kPayloadPrefix + 32;
        put32(data.payload, session);
        seal(data, client, packets[3], "data");
        FUZZ_CHECK(gateway.open(packets[3].bytes, packets[3].length, roster, 0, opened, auxiliary));

        Frame feedback = base(MessageType::ACK_BITMAP, 1, kGroup, session);
        feedback.sequence = 1;
        feedback.payloadLength = feedbackBytes(roster.count);
        feedback.payload[0] = roster.count;
        feedback.payload[1] = 1;
        put32(feedback.payload + 3, request.bootId);
        seal(feedback, gateway, packets[4], "feedback");
        FUZZ_CHECK(client.open(packets[4].bytes, packets[4].length, roster, 0, opened, auxiliary));
    }

    const Roster roster{kAdaptivePeriodUs, 2, {{2, 32}, {3, 32}}};
    SecureLink gateway, client;
    Packet packets[5];

private:
    static Frame base(MessageType type, uint16_t source, uint16_t destination, uint32_t boot) {
        Frame frame;
        frame.type = type;
        frame.networkId = 1;
        frame.sourceId = source;
        frame.destinationId = destination;
        frame.bootId = boot;
        frame.frameId = 7;
        frame.scheduleVersion = kScheduleVersion;
        return frame;
    }
    void seal(const Frame& frame, SecureLink& sender, Packet& packet, const char* name) {
        FUZZ_CHECK(sender.seal(frame, roster, 0, packet.bytes, packet.length));
        packet.name = name;
    }

    const DeviceConfig gatewayConfig_ = device(DeviceRole::GATEWAY);
    const DeviceConfig clientConfig_ = device(DeviceRole::CLIENT);
    const CredentialFixture gatewayRecord_{gatewayConfig_, 2};
    const CredentialFixture clientRecord_{clientConfig_, 2};
    Storage gatewayStore_{gatewayRecord_};
    Storage clientStore_{clientRecord_};
};
}
