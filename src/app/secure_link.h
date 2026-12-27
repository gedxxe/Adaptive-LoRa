// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "config_storage.h"
#include "common/config/device_config.h"
#include "common/protocol/beacon_frame.h"
#include "common/protocol/secure_crypto.h"

namespace adaptive_lora {
constexpr size_t kNetworkProfileDigestBytes = 32;
bool networkProfileDigest(const DeviceConfig& config, uint8_t (&digest)[kNetworkProfileDigestBytes]);

struct BeaconIdentity {
    uint32_t session = 0;
    uint32_t frame = 0;
};

struct DataIdentity {
    BeaconIdentity beacon;  // Session and actual DATA frame.
    uint32_t boot = 0;
    uint16_t source = 0;
    uint8_t slot = 0;
    uint8_t sf = 0;
    uint8_t size = 0;
    uint8_t next = 0;
    bool confirmed = false;
    bool backlog = false;
};

// Spans hold one authenticated transmission per Client per frame. A port
// token identifies the immutable record while the attempt is outstanding.
struct SpanAttempt {
    DataIdentity data;
    uint32_t record = 0;
    uint32_t spanFrame = 0;  // Zero for a stale-anchor open attempt.
    uint8_t slots = 0;
    uint8_t tag[beacon_frame::kTagEchoBytes]{};

    int ackIndex(BeaconIdentity next, const beacon_frame::v9::Beacon& feedback, uint8_t position) const;
    bool acknowledged(BeaconIdentity next, const beacon_frame::v9::Beacon& feedback, uint8_t position) const;
};

struct SpanAttempts {
    bool append(const SpanAttempt& attempt);
    void clear() { count = 0; }
    // One DATA for each frame, up to 480 s after the last Beacon that the Client heard.
    SpanAttempt entries[2 * beacon_frame::v9::kMaxFrames]{};
    uint8_t count = 0;
};

class SecureLink {
public:
    const char* load(ConfigStorage& storage, const DeviceConfig& device, secure::Entropy entropy);
    uint16_t population() const { return population_; }
    // Gateway: next persisted session. Client: persisted reset counter plus
    // a RAM anchor counter. Zero means no ID was issued.
    uint32_t newBoot(uint32_t previous);
    uint32_t clientBoot() const { return isGateway() ? 0 : boot_; }
    uint32_t sessionFloor() const { return floor_; }
    uint32_t generationTag() const { return generationTag_; }
    bool profileBound() const { return profileBound_; }
    bool floorPersisted() const { return floorPersisted_; }
    bool sameEpoch(const uint8_t* epoch) const;
    bool randomBelow(uint8_t bound, uint8_t& result);
    const uint8_t* epoch() const { return epoch_; }
    void acceptEpoch(const uint8_t* epoch);
    void confirmSession(uint32_t session);

    bool inspectSpan(const uint8_t* bytes, size_t length, BeaconIdentity& identity,
                     beacon_frame::v9::Beacon& body) const;
    bool verifySpan(const uint8_t* bytes, size_t length, uint8_t* epoch);
    bool sealSpan(BeaconIdentity identity, const beacon_frame::v9::Beacon& body, uint8_t* bytes, size_t& length);
    bool inspectSpanData(const uint8_t* bytes, size_t length, DataIdentity& data) const;
    bool openSpanData(const uint8_t* bytes, size_t length, const DataIdentity& expected, uint8_t* payload);
    bool sealSpanData(const DataIdentity& data, const uint8_t* payload, uint8_t* bytes, size_t& length);

private:
    const uint8_t* peerKey(uint16_t id) const;
    bool protectData(bool encrypt, uint16_t client, const uint8_t* header, const uint8_t* input,
                     uint8_t* output, size_t length, uint8_t* tag);
    bool signature(bool sign, const uint8_t* bytes, size_t length, uint8_t* tag);
    bool isGateway() const { return config_.role == DeviceRole::GATEWAY; }
    int readSession(const char* key, uint32_t& value);
    bool writeSession(const char* key, uint32_t value);
    uint32_t allocateClientBoot();
    uint32_t allocateGatewaySession();
    bool header(const uint8_t* bytes, size_t length, MessageType type) const;
    void writeHeader(MessageType type, BeaconIdentity identity, uint8_t size, uint8_t* bytes) const;

    static constexpr size_t recordPrefix = 12 + secure::epochBytes;
    DeviceConfig config_;
    ConfigStorage* storage_ = nullptr;
    uint32_t floor_ = 0;
    uint32_t boot_ = 0;
    uint32_t sealedFrame_ = 0;
    uint32_t generationTag_ = 0;
    bool floorPersisted_ = true;
    bool profileBound_ = false;
    uint16_t population_ = 0;
    secure::Crypto crypto_;
    uint8_t record_[recordPrefix + secure::privateKeyBytes + multiclient::kPopulationLimit * secure::keyBytes +
                    kNetworkProfileDigestBytes]{};
    uint8_t epoch_[secure::epochBytes]{};
};
}
