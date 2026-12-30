// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#pragma once
#include <limits>
// A small deterministic channel for one Gateway and a few Clients over the
// production MulticlientLink, SecureLink and PayloadQueue. Every fault is a
// scripted hook, so a test names the exact packet it drops, duplicates or
// delays. The channel is a model, not RF evidence.
#include <unity.h>
#include <functional>
#include <memory>
#include <vector>
#include "app/multiclient_link.h"
#include "app/payload_queue.h"
#include "fake_radio_transport.h"
#include "soak_network.h"
#include "rf_test_site.h"

namespace adaptive_lora {
// Lets host tests exercise slot-time selection, attempts and reception without a link.
struct PayloadPortTestAccess {
    static SinkResult deliver(PayloadPort& port, const PayloadDelivery& packet) { return port.deliver(packet); }
    static void seedRevision(PayloadPort& port, uint32_t revision) { port.revision_ = revision; }
    static auto candidate(PayloadPort& port, bool rescue = false, uint8_t ceiling = multiclient::kMaxData) {
        return port.candidate(rescue, ceiling);
    }
    static void start(PayloadPort& port, uint32_t token, bool rescue = false, uint8_t ceiling = multiclient::kMaxData) {
        port.startAttempt(token, rescue, ceiling);
    }
    static void end(PayloadPort& port, uint32_t token, PayloadResult result, uint8_t refusedCeiling = 0) {
        port.endAttempt(token, result, refusedCeiling);
    }
};
}  // namespace adaptive_lora

namespace adaptive_lora::test {
using namespace adaptive_lora::multiclient;

struct PairNode {
    uint16_t id = 0;
    FakeRadioTransport radio;
    SerialLogger log;
    std::unique_ptr<soak::Credentials> credentials;
    std::unique_ptr<SecureLink> security;
    std::unique_ptr<PayloadPort> port;
    std::unique_ptr<MulticlientLink> link;
    PayloadQueue* queue = nullptr;
    RadioEvent pending;
    bool hasPending = false;
    bool powered = true;
    uint64_t pausedUntil = 0;  // Loop stall: the node does not run.
    unsigned boots = 0;
};

class LinkPair {
public:
    // Return true to drop this packet on the way from one node to another.
    std::function<bool(MessageType type, size_t from, size_t to, uint64_t now)> drop;
    // Return extra microseconds by which a receiver sees this event late.
    std::function<uint64_t(MessageType type, size_t to)> delay;
    // Optional fixture recorder. Receives bytes from the production logger.
    std::function<void(size_t node, const std::string& bytes)> serialCapture;
    // Receiver SNR in dB that every delivered packet reports as radio
    // metrics, as the SX1262 does; NaN leaves the metrics out (ERR-121).
    float snrDb = std::numeric_limits<float>::quiet_NaN();
    uint64_t now = 0;
    uint32_t tickUs = 2000;
    unsigned transmissions = 0;
    unsigned clientDataTx = 0;
    unsigned openCollisions = 0;
    // A test of a restarted Gateway sets this: packets of the old table may meet its Beacons. Both are lost then.
    bool allowOverlaps = false;
    unsigned tableOverlaps = 0;
    std::vector<uint64_t> historyStarts;
    std::vector<CapturedPacket> history;  // Every packet that went on air.

    LinkPair(uint16_t clients, PayloadPort::Sink sink, void* context, uint16_t registered = 0,
             PayloadPort::Receiver receiver = nullptr, ScheduleMode scheduler = kScheduleMode,
             regulatory::Installation site = attenuatedSite())
        : sink_(sink), receiver_(receiver), context_(context),
          registered_(registered ? registered : clients), scheduler_(scheduler), site_(site) {
        for (uint16_t i = 0; i <= clients; ++i) {
            nodes_.emplace_back(new PairNode);
            nodes_.back()->id = uint16_t(i + 1);
            start(i);
        }
    }
    PairNode& node(size_t i) { return *nodes_[i]; }
    PairNode& gateway() { return *nodes_[0]; }
    PairNode& client(size_t i = 0) { return *nodes_[i + 1]; }
    size_t size() const { return nodes_.size(); }
    bool ackBeacon() {
        const auto& packet = gateway().radio.lastTx;
        beacon_frame::v10::Beacon body;
        return packet.bytes[3] == uint8_t(MessageType::BEACON) &&
            beacon_frame::v10::decode(packet.bytes + kHeaderSize, packet.bytes[26], body) && (body.bitmap.count() || body.o);
    }

    // A reset: RAM state, the pending sample and the radio state are lost.
    void restart(size_t i) {
        start(i);
        ++nodes_[i]->boots;
    }
    void power(size_t i, bool on) {
        nodes_[i]->powered = on;
        if (on) restart(i);
        else nodes_[i]->radio.mode = FakeRadioTransport::Mode::IDLE;
    }
    // Delivers a copy of an earlier packet to node i now, if it is listening.
    bool inject(size_t i, const CapturedPacket& packet) {
        PairNode& n = *nodes_[i];
        if (!n.powered || !n.radio.receiving() || n.hasPending) return false;
        n.pending = n.radio.deliver(packet);
        n.pending.hasCompletionTime = true;
        n.pending.completionUs = now;
        n.hasPending = true;
        return true;
    }

    void tick() {
        host_clock::set(now);
        for (size_t i = 0; i < air_.size();) {
            if (now < air_[i].end) { ++i; continue; }
            const auto completed = air_[i];
            air_.erase(air_.begin() + i);
            finishAir(completed);
        }
        for (size_t i = 0; i < nodes_.size(); ++i) {
            PairNode& n = *nodes_[i];
            if (!n.powered || now < n.pausedUntil) continue;
            RadioEvent event;
            // A delayed event reaches the node late; the node keeps running.
            if (n.hasPending && now >= n.pending.completionUs) { event = n.pending; n.hasPending = false; }
            host_clock::set(now);
            if (n.queue) n.queue->serviceSpan(*n.port, now, true);
            n.link->update(now, event);
            while (!n.log.empty()) n.log.drain();
            if (serialCapture && !Serial.output.empty()) {
                serialCapture(i, Serial.output);
                Serial.output.clear();
            }
        }
        startAir();
        Serial.output.clear();
        now += tickUs;
    }
    void runUntil(uint64_t end) { while (now < end) tick(); }
    void runFrames(unsigned frames) { runUntil((now / kAdaptivePeriodUs + frames) * kAdaptivePeriodUs); }

private:
    void start(size_t i) {
        PairNode& n = *nodes_[i];
        const bool gw = i == 0;
        DeviceConfig c;
        c.role = gw ? DeviceRole::GATEWAY : DeviceRole::CLIENT;
        c.nodeId = n.id;
        c.site = site_;  // A record needs a regional RF profile (iteration 054).
        if (site_.profile == regulatory::ProfileId::ID_920_923) c.rf.frequencyKhz = 921500;
        n.link.reset();
        if (gw && sink_) n.port.reset(new PayloadPort(sink_, context_));
        else n.port.reset(new PayloadPort(gw ? receiver_ : nullptr, gw ? context_ : nullptr));
        n.log.begin(c);
        // The credentials and alora_ses survive a reset, as flash does.
        if (!n.credentials) n.credentials.reset(new soak::Credentials(c, registered_));
        n.security.reset(new SecureLink);
        TEST_ASSERT_NULL(n.security->load(*n.credentials, c, soak::soakEntropy));
        n.link.reset(new MulticlientLink(c, n.radio, n.log, *n.port, registered_, kDefaultPayloadCeiling, *n.security,
                                         true, scheduler_));
        n.radio = FakeRadioTransport{};
        n.hasPending = false;
        air_.erase(std::remove_if(air_.begin(), air_.end(), [i](const auto& item) { return item.sender == i; }),
                   air_.end());
    }
    struct Transmission {
        size_t sender;
        uint64_t end;
        uint8_t sf;
        bool open;
        bool collided = false;
    };
    void startAir() {
        for (size_t i = 0; i < nodes_.size(); ++i) {
            PairNode& n = *nodes_[i];
            if (!n.powered || !n.radio.transmitting() ||
                std::any_of(air_.begin(), air_.end(), [i](const auto& item) { return item.sender == i; })) continue;
            const bool data = n.radio.lastTx.bytes[3] == uint8_t(MessageType::DATA);
            const bool open = data && beacon_frame::v10::openSlot(n.radio.lastTx.bytes[20]);
            Transmission next{i, now + airAtSf(n.radio.lastTx.length, n.radio.sf), n.radio.sf, open};
            for (auto& existing : air_) {
                const bool bothOpen = open && existing.open;
                TEST_ASSERT_TRUE_MESSAGE(bothOpen || allowOverlaps, "A scheduled transmission overlaps another packet");
                next.collided = existing.collided = true;
                ++(bothOpen ? openCollisions : tableOverlaps);
            }
            air_.push_back(next);
            ++transmissions;
            historyStarts.push_back(now);
            history.push_back(n.radio.lastTx);
            if (i && data) ++clientDataTx;
        }
    }

    void finishAir(const Transmission& completed) {
        const auto sender = completed.sender;
        PairNode& tx = *nodes_[sender];
        const CapturedPacket packet = tx.radio.lastTx;
        const auto type = MessageType(packet.bytes[3]);
        if (tx.powered && tx.radio.transmitting()) {
            tx.pending = tx.radio.completeTx();
            tx.pending.hasCompletionTime = true;
            tx.pending.completionUs = completed.end;
            tx.hasPending = true;
        }
        for (size_t i = 0; i < nodes_.size(); ++i) {
            PairNode& rx = *nodes_[i];
            if (!rx.powered || rx.hasPending || !rx.radio.receiving() || rx.radio.sf != completed.sf)
                continue;
            if ((i == 0) == (sender == 0)) continue;  // Clients do not need each other's packets.
            if (drop && drop(type, sender, i, completed.end)) continue;
            if (completed.collided) {
                rx.radio.mode = FakeRadioTransport::Mode::IDLE;
                rx.pending = {};
                rx.pending.type = RadioEventType::CRC_ERROR;
            } else rx.pending = rx.radio.deliver(packet);
            if (snrDb == snrDb) { rx.pending.metrics = true; rx.pending.snr = snrDb; }
            rx.pending.hasCompletionTime = true;
            rx.pending.completionUs = completed.end + (delay ? delay(type, i) : 0);
            rx.hasPending = true;
        }
    }

    PayloadPort::Sink sink_;
    PayloadPort::Receiver receiver_;
    void* context_;
    uint16_t registered_;
    ScheduleMode scheduler_;
    regulatory::Installation site_;
    std::vector<std::unique_ptr<PairNode>> nodes_;
    std::vector<Transmission> air_;
};
}  // namespace adaptive_lora::test
