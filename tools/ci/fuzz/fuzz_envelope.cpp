// SPDX-License-Identifier: GPL-3.0-only
#include "envelope_fixture.h"

using namespace adaptive_lora;
using namespace adaptive_lora::fuzz;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* bytes, size_t length) {
    // open() does not advance replay state. Each input sees the same exchange.
    static EnvelopeFixture fixture;
    Frame frame;
    uint8_t auxiliary[secure::challengeBytes]{};
    for (auto* receiver : {&fixture.gateway, &fixture.client}) {
        if (!receiver->open(bytes, length, fixture.roster, 0, frame, auxiliary)) continue;

        uint8_t canonical[kMaxFrameSize];
        size_t inner = 0;
        FUZZ_CHECK(encode(frame, canonical, sizeof(canonical), inner) == CodecResult::OK);
        FUZZ_CHECK(inner < length);
        const size_t clear = frame.type == MessageType::DATA ? kHeaderSize : inner;
        FUZZ_CHECK(!std::memcmp(canonical, bytes, clear));

        // Corrupt the authenticator on the accepted packet and try it again.
        uint8_t changed[secure::maxPacket];
        FUZZ_CHECK(length <= sizeof(changed));
        std::memcpy(changed, bytes, length);
        if (receiver == &fixture.client)
            std::memset(changed + length - secure::signatureBytes, 0, secure::privateKeyBytes);
        else
            changed[length - 1] ^= 1;
        FUZZ_CHECK(!receiver->open(changed, length, fixture.roster, 0, frame, auxiliary));
    }
    return 0;
}
