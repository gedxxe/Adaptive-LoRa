// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#pragma once
// Randomized multi-Client soak over the production MulticlientLink state
// machines. The shared channel, losses and loop stalls are a model. The
// checks are protocol invariants, not RF evidence.
#include <unity.h>
#include <cstdio>
#include <cstring>
#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <memory>
#include <utility>
#include <vector>
#include "app/multiclient_link.h"
#include "app/payload_queue.h"
#include "common/radio/radio_hardware.h"
#include "fake_radio_transport.h"
#include "rf_test_site.h"
#include "secure_credentials.h"

namespace adaptive_lora::test::soak {
using namespace adaptive_lora::multiclient;
namespace bf = beacon_frame;
namespace v10 = beacon_frame::v10;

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
    ScheduleMode mode = kScheduleMode;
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

// One Beacon and the DATA of its span.
struct SpanRecord {
    v10::Beacon roster;
    uint64_t start = 0, beaconEnd = 0;
    v10::SlotMap sent, accepted;
    std::set<uint8_t> openAccepted;   // Registry positions.
    std::set<size_t> heard;           // Nodes that received the Beacon.
};

struct Transmission {
    size_t sender;
    uint64_t end;
    uint8_t sf;
    bool open;
    Frame frame;
    std::vector<bool> listening;  // Receivers armed at the sender's SF when TX began.
    bool collided = false;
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
    void report(const char* label) const {
        unsigned accepted = 0, missing = 0, unknown = 0, worst = 0;
        for (size_t i = 1; i < nodes_.size(); ++i) {
            accepted += nodes_[i]->accepted;
            missing += nodes_[i]->missing;
            unknown += nodes_[i]->unknown;
            if (nodes_[i]->worstHealthyGap > worst) worst = nodes_[i]->worstHealthyGap;
        }
        std::printf("SOAK,%s,seed=%lu,frames=%u,clients=%u,tx=%u,data_tx=%u,gateway_accepted=%u,"
                    "client_accepted=%u,missing=%u,unknown=%u,refused=%u,open_collisions=%u,gateway_reboots=%u,"
                    "worst_healthy_gap_frames=%u\n",
                    label, static_cast<unsigned long>(s_.seed), s_.frames, unsigned(s_.clients), transmissions_,
                    dataTx_, deliveries(), accepted, missing, unknown, refusals_, openCollisions_, nodes_[0]->reboots, worst);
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
                                         kDefaultPayloadCeiling, *n.security, true, s_.mode));
        n.radio.mode = FakeRadioTransport::Mode::IDLE;
        n.radio.sf = kBaseSf;  // RadioLib begin() configures the base DATA SF.
        n.hasPending = false;
        n.stalledUntil = 0;
        n.outstanding = false;
    }

    static SinkResult receive(void* context, const PayloadDelivery& d) {
        auto& net = *static_cast<Network*>(context);
        TEST_ASSERT_EQUAL_UINT8_MESSAGE(kSyntheticSampleBytes, d.size, "Gateway delivered a wrong-length payload");
        const auto* bytes = d.bytes + kRecordHeaderBytes;
        TEST_ASSERT_EQUAL_HEX8_MESSAGE(0xA5, bytes[0], "Gateway delivered corrupted payload bytes");
        const uint16_t source = get16(bytes + 1);
        const uint32_t counter = get32(bytes + 3);
        TEST_ASSERT_EQUAL_UINT16_MESSAGE(d.source, source, "Payload delivered under another Client ID");
        for (uint8_t i = 7; i < d.size - kRecordHeaderBytes; ++i)
            TEST_ASSERT_EQUAL_HEX8_MESSAGE(uint8_t(counter * 7 + i), bytes[i], "Payload bytes changed in transit");
        const auto key = std::make_pair(source, counter);
        const bool duplicate = net.accepted_.count(key) != 0;
        if (!duplicate && net.rng_.perMille(net.s_.refusePerMille)) { ++net.refusals_; return SinkResult::REFUSED; }
        auto* span = net.spanOf(d.gatewayBoot, d.frame);
        TEST_ASSERT_NOT_NULL_MESSAGE(span, "Gateway delivered DATA of an unknown Beacon");
        if (v10::openSlot(uint8_t(d.sequence))) span->openAccepted.insert(uint8_t(registryPosition(d.source, 1)));
        else span->accepted.set(d.sequence);
        net.accepted_.insert(std::make_pair(key, d.frame));
        net.firstDelivery_.emplace(source, uint32_t(net.now_ / kAdaptivePeriodUs));
        return duplicate ? SinkResult::DUPLICATE : SinkResult::ACCEPTED;
    }

    void submit(Node& n) {
        uint8_t record[kSyntheticSampleBytes]{};
        ++n.counter;
        put32(record, 1);
        put16(record + 4, uint16_t(n.counter));
        auto* bytes = record + kRecordHeaderBytes;
        bytes[0] = 0xA5;
        put16(bytes + 1, n.id);
        put32(bytes + 3, n.counter);
        for (uint8_t i = 7; i < sizeof(record) - kRecordHeaderBytes; ++i) bytes[i] = uint8_t(n.counter * 7 + i);
        TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(n.payload->submit(record, sizeof(record))));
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
        return rng_.perMille(s_.controlLossPerMille);
    }

    float snr(const Node& from) {
        static const float threshold[] = {-7.5f, -10.0f, -12.5f, -15.0f, -17.5f};
        const unsigned index = from.minSf > kBaseSf ? unsigned(from.minSf - kBaseSf) : 0;
        return threshold[index < 5 ? index : 4] + 3.0f + float(int(rng_.below(17)) - 8) * 0.25f;
    }

    void finishAir() {
        for (size_t k = 0; k < air_.size();) {
            if (now_ < air_[k].end) { ++k; continue; }
            const Transmission done = air_[k];
            air_.erase(air_.begin() + long(k));
            finish(done);
        }
    }

    void finish(const Transmission& packet) {
        Node& tx = *nodes_[packet.sender];
        RadioEvent done = tx.radio.completeTx();
        done.hasCompletionTime = true;
        done.completionUs = packet.end;
        queue(tx, done);
        if (packet.frame.type == MessageType::BEACON)
            spans_[{packet.frame.bootId, packet.frame.frameId}].beaconEnd = packet.end;
        for (size_t i = 0; i < nodes_.size(); ++i) {
            if (i == packet.sender || !packet.listening[i]) continue;
            Node& rx = *nodes_[i];
            if (!rx.radio.receiving() || rx.radio.sf != packet.sf || rx.hasPending) continue;
            if (lost(packet.sender, i, packet.frame.type, packet.sf)) continue;
            RadioEvent event;
            if (packet.collided) event = rx.radio.error(RadioEventType::CRC_ERROR, radio_status::crcMismatch);
            else event = rx.radio.deliver(tx.radio.lastTx);
            if (packet.frame.type == MessageType::BEACON && !packet.collided)
                spans_[{packet.frame.bootId, packet.frame.frameId}].heard.insert(i);
            event.hasCompletionTime = true;
            event.completionUs = packet.end;
            if (i == 0) {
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

    // The last Beacon of this session at or before this frame, or nullptr.
    SpanRecord* beaconBefore(uint32_t gatewayBoot, uint32_t frame, uint32_t* first = nullptr) {
        auto it = spans_.upper_bound({gatewayBoot, frame});
        if (it == spans_.begin() || (--it)->first.first != gatewayBoot) return nullptr;
        if (first) *first = it->first.second;
        return &it->second;
    }
    SpanRecord* spanOf(uint32_t gatewayBoot, uint32_t frame) {
        uint32_t first = 0;
        auto* span = beaconBefore(gatewayBoot, frame, &first);
        return span && frame - first < span->roster.frames ? span : nullptr;
    }

    void fail(const char* what, const Frame& f, size_t sender) {
        char text[200];
        std::snprintf(text, sizeof(text), "%s: seed %lu, t=%lu ms, node %u, type 0x%02X, frame %lu, sequence %u",
                      what, static_cast<unsigned long>(s_.seed), static_cast<unsigned long>(now_ / 1000),
                      unsigned(nodes_[sender]->id), unsigned(f.type), static_cast<unsigned long>(f.frameId),
                      unsigned(f.sequence));
        TEST_FAIL_MESSAGE(text);
    }

    // Reconstruct the slot from the Beacon that the Gateway put on air.
    void checkSchedule(size_t sender, const Frame& f, uint8_t sf, const CapturedPacket& packet) {
        if (f.type == MessageType::BEACON) {
            if (sender) fail("Client sent a Beacon", f, sender);
            const auto* before = beaconBefore(f.bootId, f.frameId);
            auto& r = spans_[{f.bootId, f.frameId}];
            if (!v10::decode(packet.bytes + kHeaderSize, packet.bytes[26], r.roster) ||
                !v10::validSpan(f.frameId, r.roster.frames)) fail("Beacon roster or span is invalid", f, sender);
            r.start = now_;
            if (r.roster.ackBack) {
                const auto it = spans_.find({f.bootId, f.frameId - r.roster.ackBack});
                if (it == spans_.end() || &it->second != before || v10::slotCount(it->second.roster) != r.roster.m ||
                    std::memcmp(&it->second.accepted, &r.roster.bitmap, sizeof(v10::SlotMap)))
                    fail("Beacon feedback differs from the final sink decisions", f, sender);
                for (uint8_t i = 0; i < r.roster.o; ++i)
                    if (!it->second.openAccepted.count(r.roster.open[i].position))
                        fail("Beacon confirms an open slot that the sink did not store", f, sender);
            }
            if (lastBeaconBoot_ == f.bootId) {
                if (f.frameId <= lastBeaconFrame_) fail("Beacon frame ID did not advance", f, sender);
                if (before && f.frameId - lastBeaconFrame_ < before->roster.frames)
                    fail("Beacon inside the previous span", f, sender);
                const uint64_t expected = lastBeaconStart_ + uint64_t(f.frameId - lastBeaconFrame_) * v10::kFrameUs;
                const uint64_t deviation = now_ > expected ? now_ - expected : expected - now_;
                if (deviation >= kBeaconLaunchUs + s_.tickUs) fail("Beacon off the session lattice", f, sender);
            }
            lastBeaconBoot_ = f.bootId;
            lastBeaconStart_ = now_;
            lastBeaconFrame_ = f.frameId;
            beacons_.push_back({f.bootId, now_});
            return;
        }
        if (f.type != MessageType::DATA || !sender) fail("Unexpected packet type", f, sender);
        uint32_t first = 0;
        const auto slot = uint8_t(f.sequence);
        const bool open = v10::openSlot(slot);
        const auto fits = [&](uint64_t at, uint32_t guard, uint32_t late = kLaunchUs + kBeaconLaunchUs) {
            // The Client measures from its reception of the Beacon, so its start can lie one tick earlier.
            return now_ + s_.tickUs >= at + guard / 2 && now_ < at + guard / 2 + late + s_.tickUs;
        };
        const bool rescue = s_.mode == ScheduleMode::ADAPTIVE && slot == v10::kRescueSlot && sf == v10::kRescueSf;
        if (slot >= v10::kReservedOpenBase) {  // Also open to a Client that missed the last Beacon.
            const auto* base = beaconBefore(f.bootId, f.frameId, &first);
            if (!base || (!rescue && sf != kControlSf))
                fail("DATA outside the reserved open slots", f, sender);
            const auto slotAt = [&](uint32_t frame, const SpanRecord& beacon) {
                return beacon.start + uint64_t(f.frameId - frame) * v10::kFrameUs + v10::reservedStartUs(slot, kDefaultPayloadCeiling);
            };
            // The Client counts from a Beacon that it received. Each Beacon starts up to kBeaconLaunchUs after its place, so by
            // the last Beacon the packet can be early or late. It has to stay inside the slot that the Gateway counts from there.
            const auto guard = rescue ? v10::rescueGuardUs(kDefaultPayloadCeiling) : v10::kReservedGuardUs;
            bool counted = false;
            for (auto it = spans_.lower_bound({f.bootId, 0}); it != spans_.end() && it->first <= std::make_pair(f.bootId, f.frameId); ++it)
                counted = counted || (it->second.heard.count(sender) &&
                    (s_.mode != ScheduleMode::ADAPTIVE || v10::rescueFrame(f.frameId, it->second.roster.rescue) == rescue) && fits(slotAt(it->first.second, it->second), guard, kLaunchUs));
            if (!counted) fail("DATA in a reserved slot follows no received Beacon", f, sender);
            const auto begin = slotAt(first, *base);
            const auto end = begin + (rescue ? v10::kReservedOpen : 1) * v10::reservedSlotUs(kDefaultPayloadCeiling);
            if (now_ < begin || now_ + airAtSf(packet.length, sf) > end) fail("DATA leaves its reserved slot", f, sender);
            ++dataTx_;
            return;
        }
        auto* span = spanOf(f.bootId, f.frameId);
        if (!span || !span->beaconEnd) fail("DATA without a completed Beacon for its frame", f, sender);
        beaconBefore(f.bootId, f.frameId, &first);
        const auto offset = uint8_t(f.frameId - first);
        const auto slots = v10::frameSlots(span->roster, offset);
        const auto frameAt = span->start + uint64_t(offset) * v10::kFrameUs;
        if (open) {
            const auto index = uint8_t(slot - v10::kOpenBase);
            if (sf != kControlSf || index + v10::kReservedOpen >= slots.open ||
                !fits(frameAt + v10::openStartUs(slots, index, span->roster.ceiling), v10::kClockGuardUs))
                fail("DATA outside the open slots", f, sender);
            ++dataTx_;
            return;
        }
        if (slot < slots.first || slot >= slots.first + slots.count) fail("DATA slot is outside its frame", f, sender);
        const auto& entry = slots.slots[slot - slots.first];
        if (registeredId(entry.position, 1) != f.sourceId || sf != entry.sf ||
            f.payloadLength > span->roster.ceiling || packet.length != size_t(bf::kDataOverhead + f.payloadLength))
            fail("DATA identity, size or SF differs from the order", f, sender);
        auto start = frameAt + slots.firstUs;
        for (unsigned i = 0; i + slots.first < slot; ++i) start += v10::tableSlotUs({slots.slots[i].position, slots.slots[i].sf, span->roster.ceiling}, offset);
        if (!fits(start, v10::tableGuardUs(offset)) || span->sent.has(slot))
            fail("DATA outside its launch window or duplicate slot", f, sender);
        span->sent.set(slot);
        ++dataTx_;
    }

    void startAir() {
        for (size_t i = 0; i < nodes_.size(); ++i) {
            Node& n = *nodes_[i];
            TEST_ASSERT_EQUAL_UINT_MESSAGE(0, n.radio.contractViolations, "Radio contract violation");
            if (!n.radio.transmitting() || onAir(i)) continue;
            Frame f;
            const auto& bytes = n.radio.lastTx;
            const auto* header = bytes.bytes;
            f.type = MessageType(header[3]);
            f.sourceId = get16(header + 8);
            f.bootId = get32(header + 12);
            f.frameId = get32(header + 16);
            f.sequence = header[20];
            f.payloadLength = header[26];
            if (bytes.length < kHeaderSize || header[2] != v10::kWireVersion ||
                get16(header + 24) != v10::kScheduleVersion) fail("Unexpected wire header", f, i);
            const bool open = f.type == MessageType::DATA && v10::openSlot(uint8_t(f.sequence));
            Transmission next{i, now_ + airAtSf(bytes.length, n.radio.sf), n.radio.sf, open, f, {}};
            for (auto& other : air_) {
                if (!open || !other.open) fail("Two transmissions overlap outside the open slots", f, i);
                next.collided = other.collided = true;
                ++openCollisions_;
            }
            if (f.type == MessageType::BEACON && n.radio.sf != kControlSf)
                fail("Beacon off the control SF", f, i);
            checkSchedule(i, f, n.radio.sf, bytes);
            ++transmissions_;
            for (size_t j = 0; j < nodes_.size(); ++j)
                next.listening.push_back(j != i && nodes_[j]->radio.receiving() && nodes_[j]->radio.sf == next.sf);
            air_.push_back(next);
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
            if (line.find("event=V11_") == std::string::npos) continue;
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
        if (n.radio.transmitting() || onAir(index)) return;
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
    std::map<std::pair<uint32_t, uint32_t>, SpanRecord> spans_;  // By session and frame.
    std::vector<std::pair<uint32_t, uint64_t>> beacons_;
    uint64_t now_ = 0;
    std::vector<Transmission> air_;
    bool onAir(size_t node) const {
        return std::any_of(air_.begin(), air_.end(), [node](const auto& item) { return item.sender == node; });
    }
    uint32_t lastBeaconBoot_ = 0;
    uint64_t lastBeaconStart_ = 0;
    uint32_t lastBeaconFrame_ = 0;
    unsigned openCollisions_ = 0, transmissions_ = 0, dataTx_ = 0, refusals_ = 0, brownouts_ = 0;
    uint64_t jamUntil_ = 0;
};
}  // namespace adaptive_lora::test::soak
