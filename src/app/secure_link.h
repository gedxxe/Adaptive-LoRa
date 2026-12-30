// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#pragma once
#include <algorithm>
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

// One DATA for each frame, up to 480 s after the last Beacon that the Client heard, then one at most in each rescue frame.
// When the list is full, the oldest attempt leaves it. A port token
// identifies the immutable record while its attempt is outstanding. All attempts of a list have the
// same session and boot, so an entry keeps only what its acknowledgment needs.
struct SpanAttempt {
    static constexpr uint8_t kStale = UINT8_MAX;  // Sent without the current Beacon.
    uint32_t record = 0;
    uint32_t frame = 0;
    uint8_t offset = 0;  // Frame in the span, or kStale.
    uint8_t slot = 0;
    uint8_t slots = 0;
    uint8_t sf : 7;
    uint8_t confirmed : 1;
    uint8_t tag[beacon_frame::kTagEchoBytes]{};
    SpanAttempt() : sf(0), confirmed(0) {}
};

struct SpanAttempts {
    // spanFrame is the frame of the current Beacon, or zero for an attempt without it.
    bool append(const DataIdentity& data, uint32_t record, uint32_t spanFrame, uint8_t slots,
                const uint8_t (&tag)[beacon_frame::kTagEchoBytes]);
    int ackIndex(unsigned entry, BeaconIdentity next, const beacon_frame::v10::Beacon& feedback, uint8_t position) const;
    bool acknowledged(unsigned entry, BeaconIdentity next, const beacon_frame::v10::Beacon& feedback, uint8_t position) const;
    void clear() { count = 0; }
    // When the list fills, the oldest attempt is at least kCapacity frames older than the one added.
    // A Beacon can still report a dropped attempt if the Client has sent nothing for more than kCapacity frames.
    void dropOldest() { if (count) std::copy(entries + 1, entries + count, entries), --count; }
    static constexpr uint8_t kCapacity = beacon_frame::v10::kMaxClientAttempts;
    SpanAttempt entries[kCapacity]{};
    uint32_t session = 0;
    uint32_t boot = 0;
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
    // Writes the floor to flash and reads it back. confirmSession does it once for each newer session.
    bool saveFloor();

    bool inspectSpan(const uint8_t* bytes, size_t length, BeaconIdentity& identity,
                     beacon_frame::v10::Beacon& body, const beacon_frame::v10::Rest& rest = {}) const;
    bool verifySpan(const uint8_t* bytes, size_t length, uint8_t* epoch);
    bool sealSpan(BeaconIdentity identity, const beacon_frame::v10::Beacon& body, uint8_t* bytes, size_t& length);
    bool inspectSpanData(const uint8_t* bytes, size_t length, DataIdentity& data) const;
    // Header of a rescue packet of an older session. The key of that session is gone, so nothing proves the sender.
    bool inspectOldRescue(const uint8_t* bytes, size_t length, DataIdentity& data) const;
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
    bool dataHeader(const uint8_t* bytes, size_t length, DataIdentity& data) const;
    void writeHeader(MessageType type, BeaconIdentity identity, uint8_t size, uint8_t* bytes) const;

    static constexpr size_t recordPrefix = 12 + secure::epochBytes;
    DeviceConfig config_;
    ConfigStorage* storage_ = nullptr;
    uint32_t floor_ = 0;
    uint32_t boot_ = 0;
    uint32_t sealedFrame_ = 0;
    uint32_t generationTag_ = 0;
    bool floorPersisted_ = true;
    bool sessionLost_ = false;  // Gateway: NVS erased the damaged session number.
    bool profileBound_ = false;
    uint16_t population_ = 0;
    secure::Crypto crypto_;
    uint8_t record_[recordPrefix + secure::privateKeyBytes + multiclient::kPopulationLimit * secure::keyBytes +
                    kNetworkProfileDigestBytes]{};
    uint8_t epoch_[secure::epochBytes]{};
};
}
