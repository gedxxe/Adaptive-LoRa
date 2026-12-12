// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// Randomized multi-Client soak over the production MulticlientLink state
// machines. The shared channel, losses and loop stalls are a model. The
// checks are protocol invariants, not RF evidence.
#include <unity.h>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <memory>
#include <utility>
#include <vector>
#include "app/multiclient_link.h"
#include "fake_radio_transport.h"
#include "rf_test_site.h"

namespace adaptive_lora::test::soak {
using namespace adaptive_lora::multiclient;

// Deterministic xorshift generator, independent of library distributions.
struct Rng {
    uint64_t state;
    explicit Rng(uint64_t seed) : state(seed * 0x9E3779B97F4A7C15ull + 0xD1B54A32D192ED03ull) {}
    uint32_t next() {
        state ^= state << 13;
        state ^= state >> 7;
        state ^= state << 17;
        return uint32_t(state >> 32);
    }
    uint32_t below(uint32_t n) { return n ? next() % n : 0; }
    bool perMille(uint32_t p) { return below(1000) < p; }
};

struct Settings {
    uint32_t seed = 1;
    uint16_t clients = kMaxClients;
    uint16_t registered = 24;
    AdrRule rule = AdrRule::LEGACY;
    unsigned frames = 60;
    uint32_t tickUs = 2000;
    uint32_t controlLossPerMille = 40;
    uint32_t dataLossPerMille = 60;
    uint32_t stallPerMille = 3;      // Per node and tick.
    uint32_t maxStallUs = 100000;
    uint32_t refusePerMille = 10;    // Gateway application refusals.
    uint32_t clientRebootPerMille = 5;
    uint32_t gatewayRebootPerMille = 3;
    uint32_t mobilityPerMille = 60;  // New DATA SF floor for a Client.
    bool stationaryFloors = false;   // Draw each Client's DATA SF floor once at start.
    uint32_t outagePerMille = 10;    // Two to six frames without any reception.
    // Iteration 055 faults. Zero leaves the random sequence of older seeds unchanged.
    uint32_t brownoutPerMille = 0;   // Per frame: every node resets at one instant.
    uint32_t jamPerMille = 0;        // Per frame: two to nine frames in which no packet arrives.
    unsigned starvationLimitFrames = 0;  // Zero disables the liveness bound.
    bool trace = false;
    uint16_t traceNode = 0;  // With trace, print only the lines for this node ID.
};

// Test credentials in the production record layout: one generation, the
// curve generator as Gateway key, and a distinct 16-byte key per Client.
constexpr uint8_t kSoakPublicPoint[secure::publicKeyBytes]{
    0x04, 0x6b, 0x17, 0xd1, 0xf2, 0xe1, 0x2c, 0x42, 0x47, 0xf8, 0xbc, 0xe6, 0xe5,
    0x63, 0xa4, 0x40, 0xf2, 0x77, 0x03, 0x7d, 0x81, 0x2d, 0xeb, 0x33, 0xa0, 0xf4,
    0xa1, 0x39, 0x45, 0xd8, 0x98, 0xc2, 0x96, 0x4f, 0xe3, 0x42, 0xe2, 0xfe, 0x1a,
    0x7f, 0x9b, 0x8e, 0xe7, 0xeb, 0x4a, 0x7c, 0x0f, 0x9e, 0x16, 0x2b, 0xce, 0x33,
    0x57, 0x6b, 0x31, 0x5e, 0xce, 0xcb, 0xb6, 0x40, 0x68, 0x37, 0xbf, 0x51, 0xf5};

struct Credentials final : ConfigStorage {
    uint8_t record[28 + secure::privateKeyBytes + secure::keyBytes * kPopulationLimit + kNetworkProfileDigestBytes]{};
    size_t length = 0;
    Credentials(const DeviceConfig& c, uint16_t count, const uint8_t* profileDigest = nullptr) {
        std::memcpy(record, profileDigest ? "AL08" : "AL07", 4);
        record[4] = uint8_t(c.role);
        put16(record + 5, c.networkId);
        put16(record + 7, c.gatewayId);
        put16(record + 9, c.nodeId);
        record[11] = uint8_t(count);
        record[12] = 0x5A;  // Nonzero credential generation.
        if (c.role == DeviceRole::GATEWAY) {
            length = 28 + secure::privateKeyBytes + secure::keyBytes * count;
            record[28 + secure::privateKeyBytes - 1] = 1;
            for (uint16_t i = 0; i < count; ++i)
                for (size_t b = 0; b < secure::keyBytes; ++b)
                    record[28 + secure::privateKeyBytes + i * secure::keyBytes + b] = uint8_t(i + 1 + 31 * b);
        } else {
            length = 28 + secure::publicKeyBytes + secure::keyBytes;
            std::memcpy(record + 28, kSoakPublicPoint, secure::publicKeyBytes);
            const uint16_t position = registryPosition(c.nodeId, c.gatewayId);
            for (size_t b = 0; b < secure::keyBytes; ++b)
                record[28 + secure::publicKeyBytes + b] = uint8_t(position + 1 + 31 * b);
        }
        if (profileDigest) {
            std::memcpy(record + length, profileDigest, kNetworkProfileDigestBytes);
            length += kNetworkProfileDigestBytes;
        }
    }
    // The alora_ses namespace (ADR-071): the Gateway session number and a
    // Client's session floor. It survives a node reset, as flash does.
    using Map = std::map<std::string, std::vector<uint8_t>>;
    Map session;
    bool sessionOpen = false;
    bool failSessionWrites = false;
    bool begin(const char* name, bool) override {
        sessionOpen = !std::strcmp(name, "alora_ses");
        return sessionOpen || !std::strcmp(name, "alora_sec");
    }
    size_t getBytesLength(const char* key) override {
        if (!sessionOpen) return length;
        const auto it = session.find(key);
        return it == session.end() ? 0 : it->second.size();
    }
    size_t getBytes(const char* key, void* output, size_t capacity) override {
        if (sessionOpen) {
            const auto it = session.find(key);
            if (it == session.end() || capacity < it->second.size()) return 0;
            std::memcpy(output, it->second.data(), it->second.size());
            return it->second.size();
        }
        if (capacity < length) return 0;
        std::memcpy(output, record, length);
        return length;
    }
    size_t putBytes(const char* key, const void* bytes, size_t size) override {
        if (!sessionOpen || failSessionWrites) return 0;  // Credentials are never written.
        const auto* first = static_cast<const uint8_t*>(bytes);
        session[key].assign(first, first + size);
        return size;
    }
    void end() override { sessionOpen = false; }
};

// Deterministic and unique for every boot in a run, unlike an 8-bit counter.
inline int soakEntropy(void*, unsigned char* out, size_t length) {
    static uint32_t calls = 0;
    ++calls;
    for (size_t i = 0; i < length; ++i) out[i] = uint8_t((calls >> (8 * (i % 4))) ^ (i * 29 + 7));
    return 0;
}

struct Node {
    uint16_t id = 0;
    FakeRadioTransport radio;
    SerialLogger log;
    std::unique_ptr<Credentials> credentials;
    std::unique_ptr<SecureLink> security;
    std::unique_ptr<PayloadPort> payload;
    std::unique_ptr<MulticlientLink> link;
    RadioEvent pending;
    bool hasPending = false;
    uint64_t stalledUntil = 0;
    uint64_t rebootAt = 0;  // Resets happen at any point in a frame.
    uint32_t counter = 0;
    bool outstanding = false;
    uint8_t minSf = kBaseSf;  // phy::maxDataSf + 1 makes DATA unreachable.
    uint64_t outageUntil = 0;
    unsigned accepted = 0, missing = 0, unknown = 0, reboots = 0;
    unsigned healthyFramesSinceAccept = 0, worstHealthyGap = 0;
};

struct FrameRecord {
    Roster roster;
    uint64_t beaconStart = 0, beaconEnd = 0;
    bool beacon = false, grant = false;
    Plan plan;
    uint64_t grantEnd = 0;
    bool bitmap[kAttempts]{};
    uint8_t retries[kAttempts]{};
};

class Network {
public:
    explicit Network(const Settings& settings) : s_(settings), rng_(settings.seed) {
        TEST_ASSERT_TRUE(s_.clients >= 1);
        TEST_ASSERT_TRUE(s_.clients <= s_.registered && s_.registered <= kPopulationLimit);
        nodes_.emplace_back(new Node);
        nodes_[0]->id = 1;
        for (uint16_t i = 0; i < s_.clients; ++i) {
            nodes_.emplace_back(new Node);
            nodes_.back()->id = uint16_t(i + 2);
        }
        for (size_t i = 0; i < nodes_.size(); ++i) start(i);
        if (s_.stationaryFloors)
            for (size_t i = 1; i < nodes_.size(); ++i) nodes_[i]->minSf = surveySf();
    }

    void run() {
        const uint64_t end = uint64_t(s_.frames) * kAdaptivePeriodUs;
        uint64_t nextFrameMark = kAdaptivePeriodUs;
        for (; now_ < end; now_ += s_.tickUs) {
            tick();
            if (now_ >= nextFrameMark) {
                frameBoundary();
                nextFrameMark += kAdaptivePeriodUs;
            }
        }
    }

    const Node& client(uint16_t i) const { return *nodes_[i + 1]; }
    unsigned transmissions() const { return transmissions_; }
    unsigned dataTransmissions() const { return dataTx_; }
    unsigned deliveries() const { return unsigned(accepted_.size()); }
    unsigned refusals() const { return refusals_; }
    unsigned gatewayReboots() const { return nodes_[0]->reboots; }
    unsigned brownouts() const { return brownouts_; }
    // Gateway application deliveries from one Client, counted once per sample.
    unsigned deliveriesFrom(uint16_t id) const {
        unsigned count = 0;
        for (const auto& entry : accepted_) count += entry.first.first == id;
        return count;
    }
    // Simulated frame of the first Gateway application delivery from one Client.
    bool firstDelivery(uint16_t id, uint32_t& frame) const {
        const auto it = firstDelivery_.find(id);
        if (it == firstDelivery_.end()) return false;
        frame = it->second;
        return true;
    }
    // Registered Clients whose samples never reached the Gateway application.
    unsigned clientsWithoutDelivery() const {
        unsigned count = 0;
        for (size_t i = 1; i < nodes_.size(); ++i) count += !deliveriesFrom(nodes_[i]->id);
        return count;
    }
    void scheduleReboot(size_t node, uint64_t at) { nodes_[node]->rebootAt = at; }
    // Beacon start times in order, with the Gateway session that sent them.
    const std::vector<std::pair<uint32_t, uint64_t>>& beacons() const { return beacons_; }
    unsigned requests(uint32_t gatewayBoot, uint32_t frame) const {
        const auto it = requests_.find(std::make_pair(gatewayBoot, frame));
        return it == requests_.end() ? 0 : it->second;
    }

    void report(const char* label) const {
        unsigned accepted = 0, missing = 0, unknown = 0, worst = 0;
        for (size_t i = 1; i < nodes_.size(); ++i) {
            accepted += nodes_[i]->accepted;
            missing += nodes_[i]->missing;
            unknown += nodes_[i]->unknown;
            if (nodes_[i]->worstHealthyGap > worst) worst = nodes_[i]->worstHealthyGap;
        }
        std::printf("SOAK,%s,seed=%lu,frames=%u,clients=%u,tx=%u,data_tx=%u,gateway_accepted=%u,"
                    "client_accepted=%u,missing=%u,unknown=%u,refused=%u,gateway_reboots=%u,"
                    "worst_healthy_gap_frames=%u\n",
                    label, static_cast<unsigned long>(s_.seed), s_.frames, unsigned(s_.clients), transmissions_,
                    dataTx_, deliveries(), accepted, missing, unknown, refusals_, nodes_[0]->reboots, worst);
    }

private:
    static DeviceConfig config(uint16_t id) {
        DeviceConfig device;
        device.role = id == 1 ? DeviceRole::GATEWAY : DeviceRole::CLIENT;
        device.nodeId = id;
        return withTestSite(device);
    }

    void start(size_t index) {
        Node& n = *nodes_[index];
        const bool gateway = index == 0;
        n.link.reset();
        n.payload.reset(new PayloadPort(gateway ? receive : nullptr, gateway ? this : nullptr));
        n.log.begin(config(n.id));
        if (!n.credentials) n.credentials.reset(new Credentials(config(n.id), s_.registered));
        n.security.reset(new SecureLink);
        TEST_ASSERT_NULL_MESSAGE(n.security->load(*n.credentials, config(n.id), soakEntropy),
                                 "Soak credentials did not load");
        n.link.reset(new MulticlientLink(config(n.id), n.radio, n.log, *n.payload, s_.registered,
                                         kDefaultPayloadCeiling, *n.security, true, s_.rule));
        n.radio.mode = FakeRadioTransport::Mode::IDLE;
        n.radio.sf = kBaseSf;  // RadioLib begin() configures the base DATA SF.
        n.hasPending = false;
        n.stalledUntil = 0;
        n.outstanding = false;
    }

    static bool receive(void* context, const PayloadDelivery& d) {
        auto& net = *static_cast<Network*>(context);
        TEST_ASSERT_EQUAL_UINT8_MESSAGE(kSyntheticSampleBytes, d.size, "Gateway delivered a wrong-length payload");
        TEST_ASSERT_EQUAL_HEX8_MESSAGE(0xA5, d.bytes[0], "Gateway delivered corrupted payload bytes");
        const uint16_t source = get16(d.bytes + 1);
        const uint32_t counter = get32(d.bytes + 3);
        TEST_ASSERT_EQUAL_UINT16_MESSAGE(d.source, source, "Payload delivered under another Client ID");
        for (uint8_t i = 7; i < d.size; ++i)
            TEST_ASSERT_EQUAL_HEX8_MESSAGE(uint8_t(counter * 7 + i), d.bytes[i], "Payload bytes changed in transit");
        const auto key = std::make_pair(source, counter);
        TEST_ASSERT_TRUE_MESSAGE(!net.accepted_.count(key), "The application received one sample twice");
        if (net.rng_.perMille(net.s_.refusePerMille)) { ++net.refusals_; return false; }
        net.accepted_.insert(std::make_pair(key, d.frame));
        net.firstDelivery_.emplace(source, uint32_t(net.now_ / kAdaptivePeriodUs));
        return true;
    }

    void submit(Node& n) {
        uint8_t bytes[kSyntheticSampleBytes];
        ++n.counter;
        bytes[0] = 0xA5;
        put16(bytes + 1, n.id);
        put32(bytes + 3, n.counter);
        for (uint8_t i = 7; i < sizeof(bytes); ++i) bytes[i] = uint8_t(n.counter * 7 + i);
        TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(n.payload->submit(bytes, sizeof(bytes))));
        n.outstanding = true;
    }

    void checkResult(Node& n) {
        if (!n.outstanding || n.payload->pending()) return;
        n.outstanding = false;
        const auto key = std::make_pair(n.id, n.counter);
        char text[160];
        switch (n.payload->result()) {
            case PayloadResult::ACCEPTED:
                std::snprintf(text, sizeof(text), "False ACK: Client %u sample %lu was never accepted by the Gateway",
                              unsigned(n.id), static_cast<unsigned long>(n.counter));
                TEST_ASSERT_TRUE_MESSAGE(accepted_.count(key) != 0, text);
                ++n.accepted;
                n.healthyFramesSinceAccept = 0;
                break;
            case PayloadResult::MISSING:
                std::snprintf(text, sizeof(text), "Client %u sample %lu reported missing after Gateway acceptance",
                              unsigned(n.id), static_cast<unsigned long>(n.counter));
                TEST_ASSERT_TRUE_MESSAGE(accepted_.count(key) == 0, text);
                ++n.missing;
                break;
            case PayloadResult::UNKNOWN: ++n.unknown; break;
            default:
                std::snprintf(text, sizeof(text), "Client %u finished a sample with result %d",
                              unsigned(n.id), int(n.payload->result()));
                TEST_FAIL_MESSAGE(text);
        }
    }

    bool lost(size_t sender, size_t receiver, MessageType type, uint8_t sf) {
        const Node& from = *nodes_[sender];
        const Node& to = *nodes_[receiver];
        if (now_ < jamUntil_) return true;
        if (sender && now_ < from.outageUntil) return true;
        if (receiver && now_ < to.outageUntil) return true;
        if (sender && receiver) return rng_.perMille(s_.controlLossPerMille);  // Peer overhears a Client.
        if (!sender) return rng_.perMille(s_.controlLossPerMille);
        if (type == MessageType::DATA) return sf < from.minSf || rng_.perMille(s_.dataLossPerMille);
        // A Request below the Client's floor is lost like its DATA (ERR-102).
        if (type == MessageType::PAYLOAD_REQUEST && sf < from.minSf) return true;
        return rng_.perMille(s_.controlLossPerMille);
    }

    float snr(const Node& from) {
        static const float threshold[] = {-7.5f, -10.0f, -12.5f, -15.0f, -17.5f};
        const unsigned index = from.minSf > kBaseSf ? unsigned(from.minSf - kBaseSf) : 0;
        return threshold[index < 5 ? index : 4] + 3.0f + float(int(rng_.below(17)) - 8) * 0.25f;
    }

    void finishAir() {
        if (!air_ || now_ < airEnd_) return;
        air_ = false;
        Node& tx = *nodes_[airSender_];
        RadioEvent done = tx.radio.completeTx();
        done.hasCompletionTime = true;
        done.completionUs = airEnd_;
        queue(tx, done);
        if (airFrame_.type == MessageType::BEACON) record(airBoot_, airFrame_.frameId).beaconEnd = airEnd_;
        if (airFrame_.type == MessageType::SLOT_GRANT) record(airBoot_, airFrame_.frameId).grantEnd = airEnd_;
        for (size_t i = 0; i < nodes_.size(); ++i) {
            if (i == size_t(airSender_) || !airListening_[i]) continue;
            Node& rx = *nodes_[i];
            if (!rx.radio.receiving() || rx.radio.sf != airSf_) continue;
            if (lost(size_t(airSender_), i, airFrame_.type, airSf_)) continue;
            RadioEvent event = rx.radio.deliver(tx.radio.lastTx);
            event.hasCompletionTime = true;
            event.completionUs = airEnd_;
            if (i == 0 && airSender_ > 0) {
                event.metrics = true;
                event.rssi = -100.0f;
                event.snr = snr(tx);
            }
            queue(rx, event);
        }
    }

    void queue(Node& n, const RadioEvent& event) {
        // One event per endpoint: the radio is idle until the node services it.
        TEST_ASSERT_FALSE_MESSAGE(n.hasPending, "A second radio event arrived before the first was serviced");
        n.pending = event;
        n.hasPending = true;
    }

    FrameRecord& record(uint32_t gatewayBoot, uint32_t frame) { return frames_[std::make_pair(gatewayBoot, frame)]; }

    void fail(const char* what, const Frame& f, size_t sender) {
        char text[200];
        std::snprintf(text, sizeof(text), "%s: seed %lu, t=%lu ms, node %u, type 0x%02X, frame %lu, sequence %u",
                      what, static_cast<unsigned long>(s_.seed), static_cast<unsigned long>(now_ / 1000),
                      unsigned(nodes_[sender]->id), unsigned(f.type), static_cast<unsigned long>(f.frameId),
                      unsigned(f.sequence));
        TEST_FAIL_MESSAGE(text);
    }

    uint32_t gatewayBootOf(size_t sender, const Frame& f) const {
        if (!sender) return f.bootId;
        if (f.type == MessageType::DATA) return lastBeaconBoot_;  // Encrypted session prefix.
        return get32(f.payload);
    }

    bool within(uint64_t start, uint32_t window) const { return now_ >= start && now_ < start + window + s_.tickUs; }

    // Every transmission must start inside the slot that the production calendar
    // assigns from the Beacon, Grant and bitmaps that the Gateway actually sent.
    void checkSchedule(size_t sender, const Frame& f, uint8_t sf) {
        const bool gateway = sender == 0;
        if (f.type == MessageType::BEACON) {
            if (!gateway) fail("Client sent a Beacon", f, sender);
            FrameRecord& r = record(f.bootId, f.frameId);
            if (!readRoster(f, r.roster)) fail("Beacon roster does not decode", f, sender);
            r.beacon = true;
            r.beaconStart = now_;
            // A session's Beacons start on its lattice (ADR-069): frame N
            // (N - M) periods after frame M, within the Beacon launch window.
            if (lastBeaconBoot_ == f.bootId) {
                if (f.frameId <= lastBeaconFrame_) fail("Beacon frame ID did not advance", f, sender);
                const uint64_t expected = lastBeaconStart_ + uint64_t(f.frameId - lastBeaconFrame_) * r.roster.periodUs;
                const uint64_t deviation = now_ > expected ? now_ - expected : expected - now_;
                if (deviation >= kBeaconLaunchUs + s_.tickUs) fail("Beacon off the session lattice", f, sender);
            }
            lastBeaconBoot_ = f.bootId;
            lastBeaconStart_ = now_;
            lastBeaconFrame_ = f.frameId;
            beacons_.push_back(std::make_pair(f.bootId, now_));
            return;
        }
        const uint32_t gatewayBoot = gatewayBootOf(sender, f);
        auto it = frames_.find(std::make_pair(gatewayBoot, f.frameId));
        if (it == frames_.end() || !it->second.beacon || !it->second.beaconEnd)
            fail("Transmission without a completed Beacon for its frame", f, sender);
        FrameRecord& r = it->second;
        const int index = gateway ? -1 : r.roster.indexOf(nodes_[sender]->id);
        switch (f.type) {
            case MessageType::PAYLOAD_REQUEST:
                if (gateway || index < 0) fail("Request from a node outside the roster", f, sender);
                if (!within(r.beaconEnd + r.roster.requestStart(uint8_t(index)), kLaunchUs))
                    fail("Request outside its slot", f, sender);
                if (sf != r.roster.nodes[index].requestSf) fail("Request off its roster Request SF", f, sender);
                ++requests_[std::make_pair(gatewayBoot, f.frameId)];
                break;
            case MessageType::SLOT_GRANT:
                if (!gateway || !readPlan(f, r.plan)) fail("Invalid Grant", f, sender);
                if (!within(r.beaconEnd + r.roster.grantStart(), kControlLaunchUs))
                    fail("Grant outside its slot", f, sender);
                if (!r.plan.matches(r.roster)) fail("Grant exceeds the frame budget", f, sender);
                r.grant = true;
                break;
            case MessageType::ACK_BITMAP:
                if (!gateway || !r.grant || !r.grantEnd || f.sequence >= kAttempts)
                    fail("Bitmap without a completed Grant", f, sender);
                if (!within(r.grantEnd + r.plan.feedbackStart(uint8_t(f.sequence)), kControlLaunchUs))
                    fail("Bitmap outside its slot", f, sender);
                r.bitmap[f.sequence] = true;
                r.retries[f.sequence] = f.payload[2];
                break;
            case MessageType::DATA: {
                ++dataTx_;
                if (gateway || index < 0 || !r.grant || !r.grantEnd) fail("DATA without a completed Grant", f, sender);
                const auto& slot = r.plan.slots[index];
                if (!slot.boot || slot.boot != f.bootId) fail("DATA from a session the Grant did not admit", f, sender);
                if (sf != slot.sf) fail("DATA at an SF other than the granted SF", f, sender);
                if (f.payloadLength != kPayloadPrefix + slot.bytes) fail("DATA length differs from the Grant", f, sender);
                bool inSlot = false;
                for (uint8_t round = 0; round < kAttempts && !inSlot; ++round) {
                    uint8_t mask = r.plan.activeMask();
                    if (round) {
                        if (!r.bitmap[round - 1]) continue;
                        mask = r.retries[round - 1];
                    }
                    if (!(mask & slotBit(uint8_t(index)))) continue;
                    inSlot = within(r.grantEnd + r.plan.dataStart(round, uint8_t(index), mask), kLaunchUs);
                }
                if (!inSlot) fail("DATA outside every slot granted to the Client", f, sender);
                break;
            }
            default: fail("Unexpected frame type on air", f, sender);
        }
    }

    void startAir() {
        for (size_t i = 0; i < nodes_.size(); ++i) {
            Node& n = *nodes_[i];
            TEST_ASSERT_EQUAL_UINT_MESSAGE(0, n.radio.contractViolations, "Radio contract violation");
            if (!n.radio.transmitting() || (air_ && airSender_ == int(i))) continue;
            Frame f;
            const auto& bytes = n.radio.lastTx;
            const auto dest = get16(bytes.bytes + 10);
            size_t inner = bytes.length;
            // The v7 envelope keeps the inner header visible. DATA bodies are ciphertext.
            if (inner > kHeaderSize) inner = kHeaderSize + bytes.bytes[26];
            if (decode(bytes.bytes, inner, 1, dest, f) != CodecResult::OK) fail("Undecodable packet on air", f, i);
            if (air_) fail("Two transmissions overlap on the shared channel", f, i);
            // Requests are checked against their roster position's Request SF.
            if (f.type != MessageType::DATA && f.type != MessageType::PAYLOAD_REQUEST && n.radio.sf != kControlSf)
                fail("Control packet off the control SF", f, i);
            checkSchedule(i, f, n.radio.sf);
            ++transmissions_;
            air_ = true;
            airSender_ = int(i);
            airSf_ = n.radio.sf;
            airFrame_ = f;
            airBoot_ = gatewayBootOf(i, f);
            airEnd_ = now_ + airAtSf(bytes.length, airSf_);
            airListening_.assign(nodes_.size(), false);
            for (size_t j = 0; j < nodes_.size(); ++j)
                airListening_[j] = j != i && nodes_[j]->radio.receiving() && nodes_[j]->radio.sf == airSf_;
        }
    }

    void tick() {
        finishAir();
        host_clock::set(now_);
        for (size_t i = 0; i < nodes_.size(); ++i) {
            Node& n = *nodes_[i];
            if (n.rebootAt && now_ >= n.rebootAt) reboot(i);
            if (now_ < n.stalledUntil) continue;
            RadioEvent event;
            if (n.hasPending) { event = n.pending; n.hasPending = false; }
            n.link->update(now_, event);
            if (i) {
                checkResult(n);
                if (!n.outstanding) submit(n);
            }
            if (rng_.perMille(s_.stallPerMille)) n.stalledUntil = now_ + rng_.below(s_.maxStallUs);
        }
        startAir();
        for (auto& n : nodes_)
            while (!n->log.empty()) n->log.drain();
        if (s_.trace) traceLog();
        Serial.output.clear();
    }

    // Print the Gateway's per-Client ADR review and the Client results.
    void traceLog() const {
        const std::string& out = Serial.output;
        size_t start = 0;
        while (start < out.size()) {
            size_t end = out.find('\n', start);
            if (end == std::string::npos) end = out.size();
            const std::string line = out.substr(start, end - start);
            start = end + 1;
            const bool sample = line.find("event=V3_LINK_SAMPLE") != std::string::npos;
            const bool result = line.find("event=V3_PAYLOAD_RESULT") != std::string::npos ||
                line.find("event=V3_GRANT_RX") != std::string::npos ||
                line.find("event=ADR_PROBE") != std::string::npos;
            if (!sample && !result) continue;
            if (s_.traceNode) {
                char key1[32], key2[32];
                std::snprintf(key1, sizeof(key1), "source_id=%u,", unsigned(s_.traceNode));
                std::snprintf(key2, sizeof(key2), "node_id=%u,", unsigned(s_.traceNode));
                if (line.find(key1) == std::string::npos && line.find(key2) == std::string::npos) continue;
            }
            std::printf("  %lu ms %s\n", static_cast<unsigned long>(now_ / 1000), line.substr(0, 600).c_str());
        }
    }

    void reboot(size_t index) {
        Node& n = *nodes_[index];
        // A reset during TX is modeled once the packet has left the radio.
        if (n.radio.transmitting() || (air_ && airSender_ == int(index))) return;
        n.rebootAt = 0;
        ++n.reboots;
        start(index);  // A pending sample is lost with RAM. The application submits a new one.
    }

    // Mostly short links, as in a site survey. SF10 is the rare case.
    uint8_t surveySf() {
        const uint32_t draw = rng_.below(100);
        return uint8_t(draw < 55 ? 7 : draw < 75 ? 8 : draw < 92 ? 9 : 10);
    }

    void frameBoundary() {
        if (s_.trace) {
            std::printf("TRACE,frame=%lu", static_cast<unsigned long>(now_ / kAdaptivePeriodUs));
            for (size_t i = 1; i < nodes_.size(); ++i) {
                if (s_.traceNode && nodes_[i]->id != s_.traceNode) continue;
                const auto t = nodes_[i]->link->telemetry();
                std::printf(",c%u=%u/%u/%u", unsigned(nodes_[i]->id), unsigned(nodes_[i]->minSf),
                            unsigned(t.lastDataSf), nodes_[i]->healthyFramesSinceAccept);
            }
            std::printf("\n");
        }
        if (rng_.perMille(s_.gatewayRebootPerMille)) nodes_[0]->rebootAt = now_ + rng_.below(kAdaptivePeriodUs);
        if (s_.brownoutPerMille && rng_.perMille(s_.brownoutPerMille)) {
            const uint64_t at = now_ + rng_.below(kAdaptivePeriodUs);
            for (auto& node : nodes_) node->rebootAt = at;
            ++brownouts_;
        }
        if (s_.jamPerMille && rng_.perMille(s_.jamPerMille))
            jamUntil_ = now_ + uint64_t(2 + rng_.below(8)) * kAdaptivePeriodUs;
        for (size_t i = 1; i < nodes_.size(); ++i) {
            Node& n = *nodes_[i];
            const bool healthy = now_ >= n.outageUntil && n.minSf <= phy::maxDataSf;
            if (healthy) {
                ++n.healthyFramesSinceAccept;
                if (n.healthyFramesSinceAccept > n.worstHealthyGap) n.worstHealthyGap = n.healthyFramesSinceAccept;
            } else {
                n.healthyFramesSinceAccept = 0;
            }
            if (s_.starvationLimitFrames && n.healthyFramesSinceAccept > s_.starvationLimitFrames) {
                char text[160];
                std::snprintf(text, sizeof(text), "Client %u starved for %u healthy frames (seed %lu)",
                              unsigned(n.id), n.healthyFramesSinceAccept, static_cast<unsigned long>(s_.seed));
                TEST_FAIL_MESSAGE(text);
            }
            if (rng_.perMille(s_.clientRebootPerMille)) {
                n.rebootAt = now_ + rng_.below(kAdaptivePeriodUs);
                n.healthyFramesSinceAccept = 0;
            }
            if (rng_.perMille(s_.mobilityPerMille)) {
                n.minSf = surveySf();
                n.healthyFramesSinceAccept = 0;
            }
            if (rng_.perMille(s_.outagePerMille))
                n.outageUntil = now_ + uint64_t(2 + rng_.below(5)) * kAdaptivePeriodUs;
        }
    }

    Settings s_;
    Rng rng_;
    std::vector<std::unique_ptr<Node>> nodes_;
    std::map<std::pair<uint16_t, uint32_t>, uint32_t> accepted_;
    std::map<uint16_t, uint32_t> firstDelivery_;
    std::map<std::pair<uint32_t, uint32_t>, FrameRecord> frames_;
    std::vector<std::pair<uint32_t, uint64_t>> beacons_;
    std::map<std::pair<uint32_t, uint32_t>, unsigned> requests_;
    uint64_t now_ = 0;
    bool air_ = false;
    int airSender_ = -1;
    uint8_t airSf_ = 0;
    Frame airFrame_;
    uint32_t airBoot_ = 0;
    uint64_t airEnd_ = 0;
    std::vector<bool> airListening_;  // Receivers armed at the sender's SF when TX began.
    uint32_t lastBeaconBoot_ = 0;
    uint64_t lastBeaconStart_ = 0;
    uint32_t lastBeaconFrame_ = 0;
    unsigned transmissions_ = 0, dataTx_ = 0, refusals_ = 0, brownouts_ = 0;
    uint64_t jamUntil_ = 0;
};
}  // namespace adaptive_lora::test::soak
