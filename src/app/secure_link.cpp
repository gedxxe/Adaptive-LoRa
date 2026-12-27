// SPDX-License-Identifier: GPL-3.0-only
#include "secure_link.h"
#include <cstring>
#include <mbedtls/platform_util.h>
#include <mbedtls/sha256.h>

namespace adaptive_lora {
using namespace secure;
using namespace multiclient;
namespace bf = beacon_frame;
namespace v9 = beacon_frame::v9;
namespace {
constexpr char credentialNamespace[] = "alora_sec";
constexpr char credentialRecord[] = "v7";
constexpr uint8_t legacyFormat[] = {'A', 'L', '0', '7'};
constexpr uint8_t boundFormat[] = {'A', 'L', '0', '8'};
constexpr uint8_t dataLabel[] = "Adaptive-LoRa/v8/data";
constexpr uint8_t spanDataLabel[] = "Adaptive-LoRa/v9/data";
constexpr uint8_t kDataConfirmed = 1;
constexpr uint8_t kDataBacklog = 2;
static_assert(sizeof(dataLabel) == sizeof(spanDataLabel));
constexpr uint8_t zero[epochBytes]{};
// Session order (ADR-071): the Gateway's last session number and a
// Client's highest confirmed one, in the dedicated alora_nvs partition.
constexpr char sessionNamespace[] = "alora_ses";
constexpr char gatewaySessionKey[] = "gateway";
constexpr char clientFloorKey[] = "floor";
constexpr char clientBootKey[] = "boot_v8";
constexpr unsigned anchorBits = 12;
constexpr uint32_t anchorMask = (uint32_t{1} << anchorBits) - 1;
constexpr uint32_t maxReset = UINT32_MAX >> anchorBits;
constexpr size_t dataPrefix = kHeaderSize + sizeof(uint32_t) + 1;
static_assert(dataPrefix + tagBytes == bf::kDataOverhead);

bool feedbackValid(BeaconIdentity identity, const bf::Beacon& body) {
    return identity.session && identity.frame > body.ackBack && body.periodUs == kAdaptivePeriodUs &&
        bf::validCalendar(body);
}

bool spanValid(BeaconIdentity identity, const v9::Beacon& body, uint16_t population) {
    if (!identity.session || identity.frame <= body.ackBack || !v9::validSpan(identity.frame, body.frames) ||
        !v9::validCalendar(body)) return false;
    for (unsigned i = 0; i < body.n; ++i)
        if (body.entries[i].position >= population) return false;
    for (unsigned i = 0; i < body.o; ++i)
        if (body.open[i].position >= population) return false;
    return true;
}

}

bool networkProfileDigest(const DeviceConfig& config, uint8_t (&digest)[kNetworkProfileDigestBytes]) {
    uint8_t profile[7];
    put32(profile, config.rf.frequencyKhz);
    profile[4] = uint8_t(config.rf.txPowerDbm);
    profile[5] = config.payloadCeiling;
    profile[6] = uint8_t(config.site.profile);
    return mbedtls_sha256(profile, sizeof(profile), digest, 0) == 0;
}

const char* SecureLink::load(ConfigStorage& storage, const DeviceConfig& device, Entropy entropy) {
    population_ = 0;
    generationTag_ = 0;
    boot_ = sealedFrame_ = 0;
    std::memset(epoch_, 0, sizeof(epoch_));
    profileBound_ = false;
    config_ = device;
    if (validateConfig(device) || !storage.begin(credentialNamespace, true)) return "security_missing";
    const size_t length = storage.getBytesLength(credentialRecord);
    const bool read = length >= recordPrefix && length <= sizeof(record_) &&
        storage.getBytes(credentialRecord, record_, length) == length;
    storage.end();
    const bool bound = read && !std::memcmp(record_, boundFormat, sizeof(boundFormat));
    if (!read || (!bound && std::memcmp(record_, legacyFormat, sizeof(legacyFormat))) ||
        record_[4] != uint8_t(device.role) || get16(record_ + 5) != device.networkId ||
        get16(record_ + 7) != device.gatewayId || get16(record_ + 9) != device.nodeId ||
        equal(record_ + 12, zero, epochBytes)) return "security_invalid_record";
    const uint16_t count = record_[11];
    if (!count || count > kPopulationLimit || (!isGateway() && !registeredClient(device.nodeId, device.gatewayId, count)))
        return "security_invalid_registry";
    const size_t expected = recordPrefix + (isGateway() ? privateKeyBytes + count * keyBytes : publicKeyBytes + keyBytes);
    if (length != expected + (bound ? kNetworkProfileDigestBytes : 0)) return "security_invalid_length";
    if (bound) {
        uint8_t profileDigest[kNetworkProfileDigestBytes];
        if (!networkProfileDigest(device, profileDigest)) return "security_unavailable";
        if (!equal(profileDigest, record_ + expected, sizeof(profileDigest))) return "security_profile_mismatch";
    }
    const uint8_t* keys = record_ + recordPrefix + (isGateway() ? privateKeyBytes : publicKeyBytes);
    const uint16_t slots = isGateway() ? count : 1;
    bool present = false;
    for (uint16_t i = 0; i < slots; ++i) {
        if (equal(keys + i * keyBytes, zero, keyBytes)) continue; // Revoked Gateway entry.
        present = true;
        for (uint16_t j = 0; j < i; ++j)
            if (equal(keys + i * keyBytes, keys + j * keyBytes, keyBytes)) return "security_duplicate_key";
    }
    if (!present || !crypto_.begin(isGateway(), record_ + recordPrefix, entropy)) return "security_unavailable";
    if (isGateway()) mbedtls_platform_zeroize(record_ + recordPrefix, privateKeyBytes);
    population_ = count;
    profileBound_ = bound;
    storage_ = &storage;
    uint8_t digest[32];
    generationTag_ = mbedtls_sha256(record_ + 12, epochBytes, digest, 0) ? 0 :
        (uint32_t(digest[0]) << 24) | (uint32_t(digest[1]) << 16) | (uint32_t(digest[2]) << 8) | digest[3];
    floor_ = 0;
    floorPersisted_ = true;
    uint32_t floor = 0;
    // An unreadable floor leaves 0, so a damaged entry costs replay
    // protection across resets but never the link.
    if (!isGateway() && readSession(clientFloorKey, floor) == 1) floor_ = floor;
    return nullptr;
}

// 1: read, 0: absent, -1: present but unreadable.
int SecureLink::readSession(const char* key, uint32_t& value) {
    value = 0;
    if (!storage_) return -1;
    if (!storage_->begin(sessionNamespace, true)) return 0;
    uint8_t bytes[4]{};
    const size_t length = storage_->getBytesLength(key);
    const int result = !length ? 0 :
        length == sizeof(bytes) && storage_->getBytes(key, bytes, sizeof(bytes)) == sizeof(bytes) ? 1 : -1;
    storage_->end();
    if (result == 1) value = get32(bytes);
    return result;
}

bool SecureLink::writeSession(const char* key, uint32_t value) {
    if (!storage_ || !storage_->begin(sessionNamespace, false)) return false;
    uint8_t bytes[4];
    put32(bytes, value);
    const bool written = storage_->putBytes(key, bytes, sizeof(bytes)) == sizeof(bytes);
    storage_->end();
    uint32_t check = 0;
    return written && readSession(key, check) == 1 && check == value;
}

const uint8_t* SecureLink::peerKey(uint16_t id) const {
    if (!registeredClient(id, config_.gatewayId, population_)) return nullptr;
    if (!isGateway() && id != config_.nodeId) return nullptr;
    const auto* key = isGateway() ?
        record_ + recordPrefix + privateKeyBytes + registryPosition(id, config_.gatewayId) * keyBytes :
        record_ + recordPrefix + publicKeyBytes;
    return equal(key, zero, keyBytes) ? nullptr : key;
}

uint32_t SecureLink::allocateClientBoot() {
    // Open read/write so an unavailable namespace cannot look like a missing
    // counter. Preferences commits putBytes before returning success.
    if (!storage_->begin(sessionNamespace, false)) return 0;
    const auto length = storage_->getBytesLength(clientBootKey);
    uint8_t bytes[8];
    uint32_t next = 0;
    if (!length && !storage_->contains(clientBootKey)) {
        // Start in the lower half: at least 500,000 resets remain (ERR-171).
        if (crypto_.random(bytes, 4)) next = 1 + get32(bytes) % (maxReset / 2);
    } else if (length == sizeof(bytes) && storage_->getBytes(clientBootKey, bytes, sizeof(bytes)) == sizeof(bytes)) {
        const auto stored = get32(bytes);
        if (stored && stored < maxReset && get32(bytes + 4) == ~stored) next = stored + 1;
    }
    if (next) {
        put32(bytes, next);
        put32(bytes + 4, ~next);
        uint8_t check[sizeof(bytes)];
        if (storage_->putBytes(clientBootKey, bytes, sizeof(bytes)) != sizeof(bytes) ||
            storage_->getBytes(clientBootKey, check, sizeof(check)) != sizeof(check) ||
            !equal(bytes, check, sizeof(bytes))) next = 0;
    }
    storage_->end();
    return next << anchorBits;
}

uint32_t SecureLink::allocateGatewaySession() {
    uint8_t fresh[epochBytes];
    if (!crypto_.random(fresh, sizeof(fresh)) || equal(fresh, zero, sizeof(fresh))) return 0;
    if (!storage_->begin(sessionNamespace, false)) return 0;
    const auto length = storage_->getBytesLength(gatewaySessionKey);
    uint8_t bytes[sizeof(uint32_t)];
    const bool read = (!length && !storage_->contains(gatewaySessionKey)) || (length == sizeof(bytes) &&
        storage_->getBytes(gatewaySessionKey, bytes, sizeof(bytes)) == sizeof(bytes));
    uint32_t stored = 0;
    if (read && length) stored = get32(bytes);
    const auto next = read && stored >= boot_ && stored != UINT32_MAX ? stored + 1 : 0;
    put32(bytes, next);
    uint8_t check[sizeof(bytes)];
    const bool written = next && storage_->putBytes(gatewaySessionKey, bytes, sizeof(bytes)) == sizeof(bytes) &&
        storage_->getBytes(gatewaySessionKey, check, sizeof(check)) == sizeof(check) &&
        equal(bytes, check, sizeof(bytes));
    storage_->end();
    if (!written) return 0;
    std::memcpy(epoch_, fresh, epochBytes);
    return next;
}

uint32_t SecureLink::newBoot(uint32_t previous) {
    if (!population_ || previous != boot_) return 0;
    uint32_t next;
    if (isGateway()) next = allocateGatewaySession();
    else if (previous && (previous & anchorMask) != anchorMask) next = previous + 1;
    else next = allocateClientBoot();
    if (!next || next <= previous) return 0;
    boot_ = next;
    sealedFrame_ = 0;
    return next;
}

bool SecureLink::sameEpoch(const uint8_t* epoch) const { return equal(epoch_, epoch, epochBytes); }

void SecureLink::acceptEpoch(const uint8_t* epoch) {
    if (!sameEpoch(epoch)) {
        std::memcpy(epoch_, epoch, epochBytes);
        sealedFrame_ = 0;
    }
}

void SecureLink::confirmSession(uint32_t session) {
    if (session > floor_) {
        floor_ = session;
        floorPersisted_ = writeSession(clientFloorKey, session);
    }
}

bool SecureLink::randomBelow(uint8_t bound, uint8_t& result) {
    if (!bound) return false;
    const auto threshold = uint32_t(0u - uint32_t(bound)) % bound;
    for (unsigned i = 0; i < 2; ++i) {
        uint8_t bytes[4];
        if (!crypto_.random(bytes, sizeof(bytes))) return false;
        const auto value = get32(bytes);
        if (value < threshold) continue;
        result = uint8_t(value % bound);
        return true;
    }
    return false;
}

bool SecureLink::signature(bool sign, const uint8_t* bytes, size_t length, uint8_t* tag) {
    uint8_t transcript[epochBytes + maxPacket - signatureBytes];
    if (length > sizeof(transcript) - epochBytes) return false;
    std::memcpy(transcript, record_ + 12, epochBytes);
    std::memcpy(transcript + epochBytes, bytes, length);
    return sign ? crypto_.sign(transcript, length + epochBytes, tag) :
        crypto_.verify(transcript, length + epochBytes, tag);
}

bool SecureLink::header(const uint8_t* b, size_t length, MessageType type, bool span) const {
    return population_ && b && length >= kHeaderSize && length <= maxPacket &&
        get16(b) == 0x4D4C && b[2] == (span ? v9::kWireVersion : bf::kWireVersion) && b[3] == uint8_t(type) &&
        !b[4] && b[5] == kHeaderSize && get16(b + 6) == config_.networkId &&
        get32(b + 12) && get32(b + 16) && !get16(b + 22) && get16(b + 24) == (span ? v9::kScheduleVersion : bf::kScheduleVersion);
}

void SecureLink::writeHeader(MessageType type, BeaconIdentity identity, uint8_t size, uint8_t* bytes, bool span) const {
    std::memset(bytes, 0, kHeaderSize);
    put16(bytes, 0x4D4C);
    bytes[2] = span ? v9::kWireVersion : bf::kWireVersion;
    bytes[3] = uint8_t(type);
    bytes[5] = kHeaderSize;
    put16(bytes + 6, config_.networkId);
    put16(bytes + 8, config_.nodeId);
    put16(bytes + 10, isGateway() ? kGroup : config_.gatewayId);
    put32(bytes + 12, identity.session);
    put32(bytes + 16, identity.frame);
    put16(bytes + 24, span ? v9::kScheduleVersion : bf::kScheduleVersion);
    bytes[26] = size;
}

bool SecureLink::inspectBeacon(const uint8_t* b, size_t length, BeaconIdentity& identity, bf::Beacon& body) const {
    if (isGateway() || !header(b, length, MessageType::BEACON) ||
        length != size_t(bf::kBeaconOverhead + b[26]) || b[27] || get16(b + 20) ||
        get16(b + 8) != config_.gatewayId || get16(b + 10) != kGroup ||
        !bf::decode(b + kHeaderSize, b[26], body)) return false;
    identity = {get32(b + 12), get32(b + 16)};
    return feedbackValid(identity, body);
}

bool SecureLink::inspectSpan(const uint8_t* b, size_t length, BeaconIdentity& identity, v9::Beacon& body) const {
    if (isGateway() || !header(b, length, MessageType::BEACON, true) ||
        length != size_t(bf::kBeaconOverhead + b[26]) || b[27] || get16(b + 20) ||
        get16(b + 8) != config_.gatewayId || get16(b + 10) != kGroup ||
        !v9::decode(b + kHeaderSize, b[26], body)) return false;
    identity = {get32(b + 12), get32(b + 16)};
    return spanValid(identity, body, population_);
}

bool SecureLink::verifySpan(const uint8_t* bytes, size_t length, uint8_t* epoch) {
    return verifyBeacon(bytes, length, epoch, true);
}

bool SecureLink::verifyBeacon(const uint8_t* bytes, size_t length, uint8_t* epoch) {
    return verifyBeacon(bytes, length, epoch, false);
}

bool SecureLink::verifyBeacon(const uint8_t* bytes, size_t length, uint8_t* epoch, bool span) {
    // The caller inspects the header, calendar and lattice first.
    if (!epoch || !header(bytes, length, MessageType::BEACON, span) ||
        length != size_t(bf::kBeaconOverhead + bytes[26]) ||
        bytes[26] < (span ? v9::bodyBytes(0, v9::kMinFrames, 0, 0, 0) : bf::kFixedBodyBytes)) return false;
    const auto* candidate = bytes + kHeaderSize + bytes[26];
    uint8_t tag[signatureBytes];
    std::memcpy(tag, candidate + epochBytes, sizeof(tag));
    if (equal(candidate, zero, epochBytes) || !signature(false, bytes, length - sizeof(tag), tag)) return false;
    std::memcpy(epoch, candidate, epochBytes);
    return true;
}

bool SecureLink::sealBeacon(BeaconIdentity identity, const bf::Beacon& body, uint8_t* bytes, size_t& length) {
    length = 0;
    if (!bytes || !isGateway() || identity.session != boot_ || identity.frame <= sealedFrame_ ||
        !feedbackValid(identity, body)) return false;
    const auto size = bf::encode(body, bytes + kHeaderSize, maxPacket - bf::kBeaconOverhead);
    return signBeacon(identity, size, bytes, length, false);
}

bool SecureLink::sealSpan(BeaconIdentity identity, const v9::Beacon& body, uint8_t* bytes, size_t& length) {
    length = 0;
    if (!bytes || !isGateway() || identity.session != boot_ || identity.frame <= sealedFrame_ ||
        !spanValid(identity, body, population_)) return false;
    const auto size = v9::encode(body, bytes + kHeaderSize, maxPacket - bf::kBeaconOverhead);
    return signBeacon(identity, size, bytes, length, true);
}

bool SecureLink::signBeacon(BeaconIdentity identity, size_t size, uint8_t* bytes, size_t& length, bool span) {
    if (!size) return false;
    sealedFrame_ = identity.frame;
    writeHeader(MessageType::BEACON, identity, uint8_t(size), bytes, span);
    auto* epoch = bytes + kHeaderSize + size;
    std::memcpy(epoch, epoch_, epochBytes);
    const auto signedBytes = kHeaderSize + size + epochBytes;
    if (!signature(true, bytes, signedBytes, bytes + signedBytes)) return false;
    length = signedBytes + signatureBytes;
    return true;
}

bool SecureLink::protectData(bool encrypt, uint16_t client, const uint8_t* h, const uint8_t* input,
                             uint8_t* output, size_t length, uint8_t* tag) {
    const auto* master = peerKey(client);
    if (!master || equal(epoch_, zero, epochBytes)) return false;
    uint8_t key[keyBytes]{};
    uint8_t salt[2 * epochBytes + sizeof(uint32_t)];
    std::memcpy(salt, record_ + 12, epochBytes);
    std::memcpy(salt + epochBytes, epoch_, epochBytes);
    std::memcpy(salt + 2 * epochBytes, h + kHeaderSize, sizeof(uint32_t));
    uint8_t nonce[nonceBytes]{};
    std::memcpy(nonce, h + kHeaderSize, sizeof(uint32_t));
    std::memcpy(nonce + sizeof(uint32_t), h + 16, sizeof(uint32_t));
    const auto* label = h[2] == v9::kWireVersion ? spanDataLabel : dataLabel;
    const bool ok = hkdf(master, keyBytes, salt, sizeof(salt), label, sizeof(dataLabel) - 1, key, sizeof(key)) &&
        ccm(encrypt, key, nonce, h, dataPrefix, input, output, length, tag);
    mbedtls_platform_zeroize(key, sizeof(key));
    return ok;
}

bool SecureLink::inspectData(const uint8_t* b, size_t length, DataIdentity& data) const {
    return inspectData(b, length, data, false);
}

bool SecureLink::inspectSpanData(const uint8_t* bytes, size_t length, DataIdentity& data) const {
    return inspectData(bytes, length, data, true);
}

bool SecureLink::inspectData(const uint8_t* b, size_t length, DataIdentity& data, bool span) const {
    if (!isGateway() || !header(b, length, MessageType::DATA, span) || length != size_t(bf::kDataOverhead + b[26]) ||
        get32(b + 12) != boot_ || get16(b + 10) != config_.nodeId || !peerKey(get16(b + 8)) ||
        (span ? !v9::validSlot(b[20]) : b[20] >= bf::kMaxSlots) ||
        !validDataSf(b[21]) || (span && v9::openSlot(b[20]) && b[21] != kControlSf) ||
        b[26] > 64 || b[27] > (span ? kDataConfirmed | kDataBacklog : kDataConfirmed) ||
        !get32(b + kHeaderSize)) return false;
    data = {{get32(b + 12), get32(b + 16)}, get32(b + kHeaderSize), get16(b + 8),
            b[20], b[21], b[26], b[kHeaderSize + 4], bool(b[27] & kDataConfirmed), bool(b[27] & kDataBacklog)};
    return true;
}

bool SecureLink::openData(const uint8_t* bytes, size_t length, const DataIdentity& expected, uint8_t* payload) {
    return openData(bytes, length, expected, payload, false);
}

bool SecureLink::openSpanData(const uint8_t* bytes, size_t length, const DataIdentity& expected, uint8_t* payload) {
    return openData(bytes, length, expected, payload, true);
}

bool SecureLink::openData(const uint8_t* bytes, size_t length, const DataIdentity& expected, uint8_t* payload, bool span) {
    DataIdentity actual;
    if (!payload || !inspectData(bytes, length, actual, span) ||
        actual.beacon.session != expected.beacon.session || actual.beacon.frame != expected.beacon.frame ||
        actual.source != expected.source || actual.slot != expected.slot || actual.sf != expected.sf ||
        actual.boot != expected.boot || actual.size != expected.size || actual.next != expected.next ||
        actual.confirmed != expected.confirmed || actual.backlog != expected.backlog) return false;
    uint8_t tag[tagBytes];
    std::memcpy(tag, bytes + dataPrefix + actual.size, sizeof(tag));
    return protectData(false, actual.source, bytes, bytes + dataPrefix, payload, actual.size, tag);
}

bool SecureLink::sealData(const DataIdentity& data, const uint8_t* payload, uint8_t* bytes, size_t& length) {
    return sealData(data, payload, bytes, length, false);
}

bool SecureLink::sealSpanData(const DataIdentity& data, const uint8_t* payload, uint8_t* bytes, size_t& length) {
    return sealData(data, payload, bytes, length, true);
}

bool SecureLink::sealData(const DataIdentity& data, const uint8_t* payload, uint8_t* bytes, size_t& length, bool span) {
    length = 0;
    if (!bytes || !payload || isGateway() || !boot_ || data.boot != boot_ || !data.beacon.session ||
        data.beacon.frame <= sealedFrame_ || data.source != config_.nodeId ||
        (span ? !v9::validSlot(data.slot) : data.slot >= bf::kMaxSlots) ||
        !validDataSf(data.sf) || (span && v9::openSlot(data.slot) && data.sf != kControlSf) ||
        data.size > 64 || (!span && data.backlog)) return false;
    // Even a failed seal consumes this nonce. The calendar never retries it.
    sealedFrame_ = data.beacon.frame;
    writeHeader(MessageType::DATA, data.beacon, data.size, bytes, span);
    bytes[20] = data.slot;
    bytes[21] = data.sf;
    bytes[27] = (data.confirmed ? kDataConfirmed : 0) | (data.backlog ? kDataBacklog : 0);
    put32(bytes + kHeaderSize, data.boot);
    bytes[kHeaderSize + 4] = data.next;
    if (!protectData(true, data.source, bytes, payload, bytes + dataPrefix, data.size,
                     bytes + dataPrefix + data.size)) return false;
    length = bf::kDataOverhead + data.size;
    return true;
}

bool DataAttempt::acknowledged(BeaconIdentity beacon, const bf::Beacon& feedback, uint32_t boot,
                                uint32_t pendingRecord, const uint8_t* verifiedEpoch) const {
    if (!verifiedEpoch || !equal(epoch, verifiedEpoch, sizeof(epoch)) ||
        !slots || !boot || boot != data.boot || record != pendingRecord || beacon.session != data.beacon.session ||
        !bf::valid(feedback) || !feedback.ackBack || beacon.frame <= feedback.ackBack ||
        beacon.frame - feedback.ackBack != data.beacon.frame ||
        slots != feedback.m || data.slot >= slots || !(feedback.bitmap & bf::slotBit(data.slot))) return false;
    if (data.confirmed) return true;
    for (uint8_t i = 0; i < feedback.e; ++i)
        if (feedback.echoes[i].slot == data.slot)
            return equal(feedback.echoes[i].tag, tag, sizeof(tag));
    return false;
}
int SpanAttempt::ackIndex(BeaconIdentity next, const v9::Beacon& feedback, uint8_t position) const {
    if (next.session != data.beacon.session || !feedback.ackBack || next.frame <= feedback.ackBack ||
        feedback.m > v9::kMaxSlots || feedback.o > v9::kMaxOpen) return -1;
    const auto ackFrame = next.frame - feedback.ackBack;
    if (data.beacon.frame < ackFrame || data.beacon.frame >= next.frame ||
        (spanFrame && spanFrame != ackFrame)) return -1;
    if (!v9::openSlot(data.slot))
        return spanFrame && slots == feedback.m && data.slot < slots ? data.slot : -1;
    const auto offset = data.beacon.frame - ackFrame;
    for (unsigned i = 0; i < feedback.o; ++i)
        if (feedback.open[i].position == position && feedback.open[i].frame == offset)
            return int(v9::kMaxSlots + i);
    return -1;
}

bool SpanAttempt::acknowledged(BeaconIdentity next, const v9::Beacon& feedback, uint8_t position) const {
    const auto index = ackIndex(next, feedback, position);
    if (index < 0 || (index < v9::kMaxSlots && !(feedback.bitmap & v9::slotBit(unsigned(index))))) return false;
    if (data.confirmed) return true;
    if (feedback.e > bf::kMaxEchoes) return false;
    for (unsigned i = 0; i < feedback.e; ++i)
        if (feedback.echoes[i].slot == index) return equal(feedback.echoes[i].tag, tag, sizeof(tag));
    return false;
}

bool SpanAttempts::append(const SpanAttempt& attempt) {
    if (count >= sizeof(entries) / sizeof(entries[0])) return false;
    for (unsigned i = 0; i < count; ++i)
        if (entries[i].record == attempt.record || entries[i].data.beacon.frame == attempt.data.beacon.frame) return false;
    entries[count++] = attempt;
    return true;
}

}
