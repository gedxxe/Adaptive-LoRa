// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
// Coverage-guided target for the inner frame codec and the roster and plan
// readers: the bytes a Client or Gateway decodes after the envelope opens.
// Oracles: a refused input leaves the output frame untouched; an accepted
// frame stays inside the frame limits and re-encodes to the same bytes; an
// accepted roster or plan writes back the same payload; an accepted roster
// fits the calendar.
#include <cstddef>
#include <cstdint>
#include <cstring>
#include "common/protocol/multiclient_protocol.h"
#include "fuzz_check.h"

using namespace adaptive_lora;
using namespace adaptive_lora::multiclient;

namespace {
Frame sentinel() {
    Frame f;
    f.type = MessageType::DATA;
    f.networkId = 0xA5A5;
    f.sourceId = 0x5A5A;
    f.destinationId = 0x1234;
    f.bootId = 0xDEADBEEF;
    f.frameId = 0xCAFEF00D;
    f.sequence = 0x7777;
    f.configVersion = 0x2222;
    f.scheduleVersion = 0x3333;
    f.payloadLength = 9;
    std::memset(f.payload, 0xC3, sizeof(f.payload));
    return f;
}

bool sameFrame(const Frame& a, const Frame& b) {
    return a.type == b.type && a.networkId == b.networkId && a.sourceId == b.sourceId &&
           a.destinationId == b.destinationId && a.bootId == b.bootId && a.frameId == b.frameId &&
           a.sequence == b.sequence && a.configVersion == b.configVersion &&
           a.scheduleVersion == b.scheduleVersion && a.payloadLength == b.payloadLength &&
           !std::memcmp(a.payload, b.payload, sizeof(a.payload));
}

void checkReaders(const Frame& f) {
    Roster roster;
    if (readRoster(f, roster)) {
        FUZZ_CHECK(roster.valid(f.sourceId));
        FUZZ_CHECK(roster.grantStart() < kCalendarLimitUs);
        Frame again;
        writeRoster(again, roster);
        FUZZ_CHECK(again.payloadLength == f.payloadLength);
        FUZZ_CHECK(!std::memcmp(again.payload, f.payload, f.payloadLength));
    }
    Plan plan;
    if (readPlan(f, plan)) {
        FUZZ_CHECK(plan.activeMask() != 0);
        Frame again;
        writePlan(again, plan);
        FUZZ_CHECK(again.payloadLength == f.payloadLength);
        FUZZ_CHECK(!std::memcmp(again.payload, f.payload, f.payloadLength));
    }
}

void decodeAs(const uint8_t* data, size_t size, uint16_t network, uint16_t local) {
    Frame f = sentinel();
    const CodecResult result = decode(data, size, network, local, f);
    if (result != CodecResult::OK) {
        FUZZ_CHECK(sameFrame(f, sentinel()));
        return;
    }
    FUZZ_CHECK(f.payloadLength <= kMaxPayloadSize);
    FUZZ_CHECK(f.networkId == network);
    uint8_t again[kMaxFrameSize];
    size_t length = 0;
    FUZZ_CHECK(encode(f, again, sizeof(again), length) == CodecResult::OK);
    FUZZ_CHECK(length == size);
    FUZZ_CHECK(!std::memcmp(again, data, size));
    checkReaders(f);
}
}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    decodeAs(data, size, 1, 1);
    decodeAs(data, size, 1, 2);
    return 0;
}
