// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
// Included by lora_experiment.cpp inside namespace experiment.
namespace {
constexpr unsigned kJoinSlots = 4;
constexpr unsigned kRecordBytes = 6;
constexpr unsigned kLeaseHeaderBytes = kHeaderSize + 5 + secure::epochBytes + secure::signatureBytes;
constexpr unsigned kLeaseBitmapBytes = (kPopulationLimit + 7) / 8;
// Mode and calendar descriptor, challenge shard and presence, and one
// DATA acceptance bit per position. The bitmap for a repeat is also set.
constexpr unsigned kCheckpointBytes = kLeaseHeaderBytes + 5 + kLeaseBitmapBytes + kJoinSlots * secure::echoBytes;
constexpr unsigned kAdrCheckpointBytes = kCheckpointBytes + (kPopulationLimit * 2 + 7) / 8;
constexpr auto kOpeningAir = airAtSf(kLeaseHeaderBytes + 5, kControlSf);
constexpr auto kCheckpointAir = airAtSf(kCheckpointBytes, kControlSf);
constexpr auto kAdrCheckpointAir = airAtSf(kAdrCheckpointBytes, kControlSf);
static_assert(kAdrCheckpointBytes <= kRadioPacketLimit, "The checkpoints fit one radio packet");

using Slots = std::array<double, kPopulationLimit>;
struct Receipt {
    uint32_t challengeBoot = 0;  // Exact challenge echo is abstracted into a live Request in this epoch.
    uint32_t dataBoot = 0;
    uint32_t epoch = 0;
    uint64_t serial = 0;
};
struct LeasePeer {
    uint32_t confirmedBoot = 0;
    size_t confirmedSession = 0;
    uint32_t lastSentBoot = 0;
    uint64_t lastSent = 0;
    unsigned joinBackoff = 0;
    double joinAfter = 0;
};
struct LeaseSignal {
    Packet packet;
    Sample sample;
    uint16_t position = 0;
    uint32_t boot = 0;
    double snr = 0;
    bool decoded = false;
    bool captured = true;
};
struct Intent {
    Sample sample;
    float snr = kAdrMissingSnr;
};

class DutyLease {
public:
    DutyLease(Environment& env, Access access)
        : e_(env), window_(access == Access::DUTY_WINDOW),
          adaptive_(access == Access::DUTY_ADR_CALENDAR),
          windowSf_(networkSf()), epochUs_(epochLength()),
          reservedUs_(window_ ? kOpeningAir + kCheckpointAir : checkpointAir()) {}

    bool feasible() const {
        for (unsigned rule = 0; rule < 2; ++rule) {
            if (e_.gateway.windowUs(rule) && e_.gateway.limitUs(rule) < reservedUs_) return false;
            const auto& air = e_.nodes.front().air;
            if (air.windowUs(rule) && air.limitUs(rule) <
                std::max(requestAir(phy::maxDataSf), dataAir(e_.s.ceiling + kRecordBytes, phy::maxDataSf))) return false;
        }
        return true;
    }

    size_t run() {
        const uint32_t stride = epochUs_ / kAdaptivePeriodUs;
        for (uint32_t lattice = 0; lattice * kFrameSeconds < e_.measure.end; lattice += stride) {
            const double t = lattice * kFrameSeconds;
            while (e_.nextGatewayRestart() <= t) {
                e_.resetGateway();
                previous_ = {};
                adr_ = {};
                turn_ = 0;
                joinCursor_ = 0;
            }
            FrameStats fs;
            epoch(lattice, t, fs);
            fs.write(e_.trace, lattice, t, true);
        }
        for (auto& node : e_.nodes) node.advance(e_.s, e_.measure, e_.measure.end);
        return sizeof(peers_) + sizeof(previous_) + sizeof(joinCursor_) +
            (adaptive_ ? sizeof(adr_) + sizeof(turn_) : 0);
    }

private:
    uint8_t networkSf() const {
        if (e_.s.alohaSf) return e_.s.alohaSf;
        uint8_t sf = kBaseSf;
        for (const auto& node : e_.nodes) sf = std::max(sf, node.config.sf);
        return sf;
    }

    uint8_t dataSf(uint16_t p) const {
        if (adaptive_) return adr_[p].desired;
        return window_ ? windowSf_ : e_.nodes[p].config.sf;
    }

    uint32_t checkpointAir() const { return adaptive_ ? kAdrCheckpointAir : kCheckpointAir; }

    uint32_t dataSlot(uint16_t p) const {
        const auto sf = adaptive_ ? phy::maxDataSf : dataSf(p);
        return dataAir(e_.s.ceiling + kRecordBytes, sf) + kSlotGuardUs;
    }

    uint32_t epochLength() const {
        const bool tight = e_.gateway.limitUs(0) * 100 <= e_.gateway.windowUs(0);
        const auto nominal = (window_ ? (tight ? 180u : 60u) : (tight ? 120u : 45u)) * kUsPerSecond;
        uint64_t need = (window_ ? kOpeningAir + kCheckpointAir : checkpointAir()) +
            2 * kControlLaunchUs + kAfterControlUs + kSlotGuardUs + kAfterFeedbackUs +
            kJoinSlots * requestSlotUs(phy::maxDataSf);
        for (uint16_t p = 0; p < (window_ ? 1 : e_.s.clients); ++p) {
            need += dataSlot(p);
            if (adaptive_) need += requestSlotUs(phy::maxDataSf);
        }
        return uint32_t(std::max<uint64_t>(nominal, (need + kAdaptivePeriodUs - 1) /
                                                     kAdaptivePeriodUs * kAdaptivePeriodUs));
    }

    void advanceTo(uint32_t lattice) {
        while (nextLinkFrame_ <= lattice) e_.advanceLinks(nextLinkFrame_++ * kFrameSeconds);
    }

    uint32_t latticeAt(double at) const { return uint32_t(at / kFrameSeconds); }

    bool receiveControl(uint16_t p, const Packet& packet, uint64_t purpose, uint64_t extra) {
        if (!packet.complete) return false;
        const auto lattice = latticeAt(packet.start);
        advanceTo(lattice);
        auto& node = e_.nodes[p];
        node.advance(e_.s, e_.measure, packet.end);
        return node.lastReset <= packet.start &&
            e_.control(p, lattice, node.link.snr(e_.seed, p, lattice), purpose, extra);
    }

    void applyReceipt(uint16_t p, const Receipt& receipt) {
        auto& node = e_.nodes[p];
        auto& peer = peers_[p];
        if (receipt.challengeBoot && receipt.challengeBoot == node.boot) {
            peer.confirmedSession = e_.gatewayRestarts + 1;
            peer.confirmedBoot = node.boot;
            peer.joinBackoff = 0;
            peer.joinAfter = 0;
        }
        if (receipt.dataBoot == node.boot && receipt.serial) {
            node.receipt = receipt.epoch;
            if (receipt.serial == node.pending.serial) node.pending = {};
        }
    }

    bool confirmed(uint16_t p) const {
        return peers_[p].confirmedBoot == e_.nodes[p].boot &&
            peers_[p].confirmedSession == e_.gatewayRestarts + 1;
    }

    void challenge(uint16_t p, double slot, uint32_t boot, Receipt& receipt, FrameStats& fs) {
        auto& node = e_.nodes[p];
        auto& peer = peers_[p];
        if (slot >= e_.measure.end || slot >= e_.nextGatewayRestart()) return;
        node.advance(e_.s, e_.measure, slot);
        if (node.boot != boot || confirmed(p) || slot < peer.joinAfter) return;
        const auto lattice = latticeAt(slot);
        advanceTo(lattice);
        const auto air = requestAir(phy::maxDataSf);
        const auto at = e_.launch(lattice, p, REQUEST_JITTER, slot, kLaunchUs, slot - node.anchor.acceptedAt, fs);
        if (at >= e_.measure.end || at >= e_.nextGatewayRestart()) return;
        node.advance(e_.s, e_.measure, at);
        if (node.boot != boot) return;
        const auto packet = transmit(node.air, e_.measure, at, air, std::min(node.nextReset, e_.measure.end),
                                     node.stats.txSeconds);
        e_.stats.duty.request += e_.measure.overlap(packet.start, packet.end);
        if (!packet.sent()) return;
        peer.joinAfter = at + (1u << peer.joinBackoff) * kFrameSeconds;
        peer.joinBackoff = std::min(4u, peer.joinBackoff + 1);
        if (packet.complete && packet.end < e_.nextGatewayRestart() &&
            receiveWindow(micros(packet.end), micros(slot), air) &&
            heard(e_.s, e_.seed, lattice, p, REQUEST_RX, phy::maxDataSf, node.link.snr(e_.seed, p, lattice))) {
            receipt.challengeBoot = boot;
            if (adaptive_) {
                auto& adr = adr_[p];
                adr = AdrState{};
                const auto snr = float(node.link.snr(e_.seed, p, lattice));
                startAdrFromRequest(adr, snr, turn_);
                startAdrFromBoostedRequest(adr, snr, turn_);
                adr.boot = boot;
            }
            ++fs.requests;
        }
    }

    Intent intent(uint16_t p, double slot, uint32_t boot, FrameStats& fs) {
        auto& node = e_.nodes[p];
        const auto lattice = latticeAt(slot);
        advanceTo(lattice);
        constexpr auto air = requestAir(phy::maxDataSf);
        const auto at = e_.launch(lattice, p, REQUEST_JITTER, slot, kLaunchUs, slot - node.anchor.acceptedAt, fs);
        if (at >= e_.measure.end || at >= e_.nextGatewayRestart()) return {};
        node.advance(e_.s, e_.measure, at);
        if (node.boot != boot || !node.pending.serial) return {};
        const auto packet = transmit(node.air, e_.measure, at, air, std::min(node.nextReset, e_.measure.end),
                                     node.stats.txSeconds);
        e_.stats.duty.request += e_.measure.overlap(packet.start, packet.end);
        if (!packet.sent()) return {};
        Intent result{node.pending};
        const auto snr = node.link.snr(e_.seed, p, lattice);
        if (!packet.complete || packet.end >= e_.nextGatewayRestart() ||
            !receiveWindow(micros(packet.end), micros(slot), air) ||
            !heard(e_.s, e_.seed, lattice, p, REQUEST_RX, phy::maxDataSf, snr)) return result;
        auto& adr = adr_[p];
        applyAdrReceipt(adr, node.receipt);
        if (adr.lastRequest && turn_ - adr.lastRequest >= kAdrParams.idleFrames)
            resumeAdrAfterIdle(adr, turn_);
        adr.lastRequest = turn_;
        result.snr = float(snr);
        ++fs.requests;
        return result;
    }

    void data(const Slots& starts, const std::array<uint32_t, kPopulationLimit>& heardBoot,
              const std::array<uint8_t, kPopulationLimit>& assigned,
              std::array<Receipt, kPopulationLimit>& receipts, FrameStats& fs) {
        std::vector<uint16_t> order;
        for (uint16_t p = 0; p < e_.s.clients; ++p)
            if (heardBoot[p] && confirmed(p)) order.push_back(p);
        std::sort(order.begin(), order.end(), [&](uint16_t a, uint16_t b) {
            return starts[a] == starts[b] ? a < b : starts[a] < starts[b];
        });
        std::vector<LeaseSignal> signals;
        std::array<Intent, kPopulationLimit> intents{};
        std::array<float, kPopulationLimit> decodedSnr{};
        for (const auto p : order) {
            const auto slot = starts[p];
            if (slot >= e_.nextGatewayRestart() || slot >= e_.measure.end) break;
            auto& node = e_.nodes[p];
            auto& peer = peers_[p];
            if (adaptive_) {
                intents[p] = intent(p, slot - seconds(requestSlotUs(phy::maxDataSf)), heardBoot[p], fs);
                if (!intents[p].sample.serial) continue;
            }
            const auto lattice = latticeAt(slot);
            advanceTo(lattice);
            const auto at = e_.launch(lattice, p, DATA_JITTER, slot, kLaunchUs, slot - node.anchor.acceptedAt, fs);
            if (at >= e_.nextGatewayRestart() || at >= e_.measure.end) continue;
            node.advance(e_.s, e_.measure, at);
            if (node.boot != heardBoot[p] || !node.pending.serial) continue;
            const auto sample = adaptive_ ? intents[p].sample : node.pending;
            const auto sf = assigned[p];
            const auto air = dataAir(sample.bytes + kRecordBytes, sf);
            const auto packet = transmit(node.air, e_.measure, at, air, std::min(node.nextReset, e_.measure.end),
                                         node.stats.txSeconds);
            if (!packet.sent()) continue;
            const bool retry = peer.lastSent == sample.serial && peer.lastSentBoot == node.boot;
            peer.lastSent = sample.serial;
            peer.lastSentBoot = node.boot;
            ++fs.dataTx;
            const bool measured = e_.measure.contains(at);
            (retry ? e_.stats.duty.retryData : e_.stats.duty.firstData) += e_.measure.overlap(packet.start, packet.end);
            if (measured) {
                ++e_.stats.grants;
                ++e_.stats.dataTx;
                e_.stats.dataSeconds += packet.duration();
                if (retry) {
                    ++e_.stats.retryTx;
                    e_.stats.retrySeconds += packet.duration();
                }
            }
            const auto snr = node.link.snr(e_.seed, p, lattice);
            LeaseSignal signal{packet, sample, p, node.boot, snr,
                packet.complete && packet.end < e_.nextGatewayRestart() &&
                receiveWindow(micros(packet.end), micros(slot), air) &&
                heard(e_.s, e_.seed, lattice, p, DATA_RX, sf, snr)};
            if (window_) {
                for (auto& other : signals) {
                    if (other.packet.end <= at) continue;
                    const double difference = snr - other.snr;
                    if (!(difference > 0 && difference >= e_.s.captureDb)) signal.captured = false;
                    if (!(difference < 0 && -difference >= e_.s.captureDb)) other.captured = false;
                }
            }
            signals.push_back(signal);
        }
        std::sort(signals.begin(), signals.end(), [](const LeaseSignal& a, const LeaseSignal& b) {
            return a.packet.end == b.packet.end ? a.position < b.position : a.packet.end < b.packet.end;
        });
        for (const auto& signal : signals) {
            if (!signal.decoded || !signal.captured) continue;
            auto& node = e_.nodes[signal.position];
            const bool measured = e_.measure.contains(signal.packet.start);
            ++fs.dataRx;
            if (measured) {
                ++e_.stats.dataRx;
                ++e_.stats.firstRx;
            }
            auto& receipt = receipts[signal.position];
            receipt.dataBoot = signal.boot;
            receipt.serial = signal.sample.serial;
            receipt.epoch = turn_;
            decodedSnr[signal.position] = float(signal.snr);
            // Latest-value visits submit serials in order. A boot changes
            // transport identity, while this Source serial is the record identity.
            if (signal.sample.serial <= node.acceptedSerial) {
                if (measured) ++e_.stats.duty.duplicates;
                continue;
            }
            node.acceptedSerial = signal.sample.serial;
            ++fs.distinct;
            e_.stats.deliver(e_.measure, node.stats, node.config.deadline, signal.sample.generatedAt,
                             signal.sample.bytes, signal.packet.end);
        }
        if (!adaptive_) return;
        for (const auto p : order) {
            const bool received = receipts[p].dataBoot != 0;
            const auto requestSnr = intents[p].snr;
            if (!received && !finiteAdrValue(requestSnr)) continue;
            auto& adr = adr_[p];
            if (received) {
                adr.deliveredFrame = adr.deliveredOpportunity = turn_;
                adr.deliveredSf = assigned[p];
            }
            reviewAdr(adr, e_.sf.rule, assigned[p], turn_,
                {classifyAdr(true, true, received, false), requestSnr,
                 received ? decodedSnr[p] : kAdrMissingSnr});
        }
    }

    void epoch(uint32_t lattice, double t, FrameStats& fs) {
        const bool measured = e_.measure.contains(t);
        fs.roster = e_.s.clients;
        const auto previous = previous_;
        previous_ = {};
        if (!e_.gateway.reserveFrame(micros(t), reservedUs_, epochUs_)) {
            fs.deferred = true;
            if (measured) ++e_.stats.deferred;
            return;
        }
        if (measured) e_.stats.reservedUs += reservedUs_;
        const auto at = e_.launch(lattice, kGatewayStream, BEACON_JITTER, t, kBeaconLaunchUs, 0, fs);
        const auto opening = e_.gatewayPacket(at, window_ ? kOpeningAir : checkpointAir(), measured);
        e_.stats.duty.beacon += e_.measure.overlap(opening.start, opening.end);
        fs.beaconTx = opening.sent();
        if (!opening.complete) return;
        if (measured) ++e_.stats.sent;
        ++turn_;
        std::array<uint8_t, kPopulationLimit> assigned{};
        std::array<uint32_t, kPopulationLimit> boot{};
        for (uint16_t p = 0; p < e_.s.clients; ++p) {
            if (adaptive_) expireAdrProbe(adr_[p], turn_);
            assigned[p] = dataSf(p);
            auto& node = e_.nodes[p];
            if (!receiveControl(p, opening, BEACON_RX, EXTRA_BEACON_LOSS) ||
                !node.acceptBeacon(e_.s, e_.gatewayRestarts + 1, lattice, opening.start, opening.end)) continue;
            boot[p] = node.boot;
            if (!window_) applyReceipt(p, previous[p]);
            node.stats.appliedSf(e_.measure, assigned[p], opening.end);
        }

        double next = opening.end + seconds(kAfterControlUs);
        std::array<Receipt, kPopulationLimit> receipts{};
        for (unsigned j = 0; j < std::min<unsigned>(kJoinSlots, e_.s.clients); ++j) {
            const auto p = uint16_t((joinCursor_ + j) % e_.s.clients);
            if (boot[p]) challenge(p, next, boot[p], receipts[p], fs);
            next += seconds(requestSlotUs(phy::maxDataSf));
        }
        joinCursor_ = (joinCursor_ + kJoinSlots) % e_.s.clients;

        const double end = t + seconds(epochUs_);
        const double close = end - seconds(kCheckpointAir + kControlLaunchUs + kAfterFeedbackUs);
        Slots starts{};
        for (uint16_t p = 0; p < e_.s.clients; ++p) {
            const auto slotAir = dataSlot(p);
            if (window_) {
                const auto pick = frameStream(e_.seed, LEASE_DELAY, p, lattice).unit();
                starts[p] = next + (close - seconds(slotAir) - next) * pick;
            } else {
                if (adaptive_) next += seconds(requestSlotUs(phy::maxDataSf));
                starts[p] = next;
                next += seconds(slotAir);
            }
        }
        data(starts, boot, assigned, receipts, fs);

        if (!window_) {
            previous_ = receipts;
            return;
        }
        const auto closeFrame = latticeAt(close);
        const auto closeAt = e_.launch(closeFrame, kGatewayStream, BITMAP_JITTER, close, kControlLaunchUs, 0, fs);
        const auto ack = e_.gatewayPacket(closeAt, kCheckpointAir, measured);
        e_.stats.duty.feedback += e_.measure.overlap(ack.start, ack.end);
        for (uint16_t p = 0; p < e_.s.clients; ++p) {
            if (boot[p] && receiveControl(p, ack, BITMAP_RX, EXTRA_BITMAP_LOSS)) applyReceipt(p, receipts[p]);
        }
    }

    Environment& e_;
    const bool window_;
    const bool adaptive_;
    const uint8_t windowSf_;
    const uint32_t epochUs_, reservedUs_;
    uint32_t nextLinkFrame_ = 0;
    uint32_t turn_ = 0;
    uint16_t joinCursor_ = 0;
    std::array<LeasePeer, kPopulationLimit> peers_{};
    std::array<Receipt, kPopulationLimit> previous_{};
    std::array<AdrState, kPopulationLimit> adr_{};
};
}  // namespace
