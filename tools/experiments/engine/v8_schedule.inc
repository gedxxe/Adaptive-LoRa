// SPDX-License-Identifier: GPL-3.0-only
namespace bf = adaptive_lora::beacon_frame;
namespace ds = adaptive_lora::demand_schedule;

class V8Scheduled {
public:
    V8Scheduled(Environment& env, Access access)
        : e_(env), access_(access), fixed_(access == Access::FIXED_TDMA),
          freeRunning_(fixed_ && !env.s.v8FixedGated) {
        for (auto& threshold : linkParams_.required) threshold += e_.s.v8ThresholdError;
        if (!e_.s.v8OuterLoop) linkParams_.lossDb = linkParams_.spareLossDb = linkParams_.answerDb = 0;
    }

    static bool feasible(const Scenario& s, const SfPolicy& sf, Access access, uint64_t seed) {
        const bool fixed = access == Access::FIXED_TDMA;
        if (!fitsRules(s.gatewayRules, fixed ? bf::beaconAir(0, 0, 0) : bf::beaconAir(1, 1, 1), s.txReserveUs))
            return false;
        for (uint16_t p = 0; p < s.clients; ++p) {
            const auto dataSf = sf.adaptive ? phy::maxDataSf : configureClient(s, sf, seed, p).sf;
            if (!fitsRules(s.clientRules, bf::dataAir(s.ceiling, dataSf), s.txReserveUs)) return false;
        }
        return true;
    }

    size_t run(bool feasible) {
        reset(0);
        for (uint32_t lattice = 0; lattice * kFrameSeconds < e_.measure.end; ++lattice) {
            const double tick = lattice * kFrameSeconds;
            FrameStats fs;
            while (e_.nextGatewayRestart() <= tick + phase_) {
                const auto restart = e_.nextGatewayRestart();
                e_.resetGateway();
                reset(restart);
            }
            e_.advanceLinks(tick);
            const double t = tick + phase_;
            if (feasible && lattice >= firstTick_ && t < e_.measure.end)
                frame(lattice, lattice - firstTick_ + 1, t, fs);
            fs.write(e_.trace, lattice, t, true);
        }
        for (auto& node : e_.nodes) node.advance(e_.s, e_.measure, e_.measure.end);
        return fixed_ ? 0 : e_.s.clients * sizeof(ds::Client);
    }

private:
    struct Attempt {
        uint64_t tag = 0, serial = 0;
        uint32_t frame = 0;
        uint8_t slot = 0;
        bool valid = false;
    };
    struct Client {
        Attempt attempt;
        uint32_t resetBoot = 0, boot = 0, sentFrame = 0;
        size_t floor = 0;
        double hold = 0;
        uint8_t probes = 0;
        bool anchored = false, confirmed = false, lastSyncHeard = false;
    };
    enum class RecordResult { NEW, DUPLICATE, STALE };
    struct RecordWindow {
        uint32_t stream = 0, seen = 0;
        uint16_t highest = 0;

        RecordResult accept(uint16_t number) {
            const auto ahead = uint16_t(number - highest);
            if (ahead && ahead < 0x8000) {
                seen = 1 | (ahead < kRecordWindow ? seen << ahead : 0);
                highest = number;
                return RecordResult::NEW;
            }
            const auto behind = uint16_t(highest - number);
            if (behind >= kRecordWindow) return RecordResult::STALE;
            const auto bit = uint32_t{1} << behind;
            if (seen & bit) return RecordResult::DUPLICATE;
            seen |= bit;
            return RecordResult::NEW;
        }
    };
    struct Peer {
        AdrState adr;
        ds::Link link;
        RecordWindow current, previous;
        uint32_t rateStream = 0, boot = 0, lastEcho = 0, opportunity = 0;

        RecordResult accept(uint32_t stream, uint16_t number) {
            if (stream == current.stream) return current.accept(number);
            if (stream == previous.stream) return previous.accept(number);
            previous = current;
            current = {stream, 1, number};
            return RecordResult::NEW;
        }
    };
    struct Feedback {
        uint32_t frame = 0, bits = 0, needsEcho = 0;
        uint8_t count = 0;
        std::array<uint8_t, bf::kMaxSlots> positions{};
        std::array<uint64_t, bf::kMaxSlots> tags{};
    };
    struct Group {
        std::array<bf::Entry, bf::kMaxSlots> slots{};
        uint32_t slotsUs = 0;
        uint8_t count = 0;
    };

    static bool fitsRules(const regulatory::AccessRules& rules, uint32_t air, uint32_t reserve) {
        return (!rules.duty.active() || regulatory::frameAdmissionFits(rules.duty.limitUs, air, reserve)) &&
            (!rules.dwell.active() || regulatory::frameAdmissionFits(rules.dwell.limitUs, air, reserve));
    }

    void reset(double at) {
        const auto first = micros(at) + bf::kRestartHoldUs;
        firstTick_ = uint32_t(first / kAdaptivePeriodUs);
        phase_ = seconds(first % kAdaptivePeriodUs);
        turn_ = 0;
        cursor_ = 0;
        feedback_ = {};
        pacer_ = {};
        peers_ = {};
        demand_ = {};
        freshness_ = {};
        fixedGroups_.clear();
        if (fixed_ && feasible(e_.s, e_.sf, access_, e_.seed)) {
            for (uint16_t p = 0; p < e_.s.clients;) {
                Group group;
                for (; p < e_.s.clients; ++p) {
                    const bf::Entry entry{uint8_t(p), e_.nodes[p].config.sf, e_.s.ceiling};
                    if (!append(group, entry, 0, 0, true, kAdaptivePeriodUs)) break;
                }
                fixedGroups_.push_back(group);
            }
            ds::Pacer cadence;
            cadence.sent(0, bf::beaconAir(0, 0, 0), e_.gateway.windowUs(0), e_.gateway.limitUs(0), e_.s.txReserveUs);
            fixedStride_ = 1;
            while (!cadence.ready(fixedStride_)) ++fixedStride_;
        }
    }

    bool append(Group& group, bf::Entry entry, uint8_t previous, uint8_t echoes, bool fixed, uint32_t period) const {
        if (group.count == bf::kMaxSlots) return false;
        const auto nextUs = group.slotsUs + bf::slotUs(entry);
        const auto n = fixed ? 0 : group.count + 1;
        const auto air = bf::beaconAir(n, previous, echoes);
        if (bf::calendarUs(air, nextUs) > period || !fitsRules(e_.s.gatewayRules, air, e_.s.txReserveUs)) return false;
        group.slots[group.count++] = entry;
        group.slotsUs = nextUs;
        return true;
    }

    Group select(uint32_t frame, uint8_t previous, uint32_t period) {
        const auto count = e_.s.clients;
        uint8_t order[kPopulationLimit];
        // A sweep is sized at SF10, with the largest ACK bitmap and one echo. The fallback
        // ordering remains feasible even if every remaining Client needs SF10.
        Group worst;
        const bf::Entry largest{0, phy::maxDataSf, e_.s.ceiling};
        while (append(worst, largest, bf::kMaxSlots, 1, false, period)) {}
        const uint16_t sweep = uint16_t((count + std::max(1, int(worst.count)) - 1) / std::max(1, int(worst.count)));
        if (access_ == Access::ADAPTIVE) {
            ds::order(demand_.data(), count, frame, turn_, sweep, e_.s.v8Hint, order);
        } else {
            for (uint16_t p = 0; p < count; ++p) order[p] = uint8_t((p + cursor_) % count);
            if (access_ == Access::FRESHNESS) {
                FreshnessEstimate scores[kPopulationLimit];
                for (uint16_t p = 0; p < count; ++p)
                    scores[p] = freshnessEstimate(freshness_[p], dataSf(p), kControlSf, e_.s.ceiling,
                                                  frame, turn_, 2 * sweep, sweep, FreshnessParams{});
                std::sort(order, order + count, [&](uint8_t a, uint8_t b) {
                    const auto& x = scores[a];
                    const auto& y = scores[b];
                    if (x.forced != y.forced) return x.forced;
                    if (!x.forced && x.index != y.index) return x.index > y.index;
                    const auto wa = uint16_t(turn_ - demand_[a].lastTurn);
                    const auto wb = uint16_t(turn_ - demand_[b].lastTurn);
                    return wa != wb ? wa > wb : a < b;
                });
            }
        }
        // Keep room for one tag, or a full frame could never confirm a new boot.
        const uint8_t echo = previous && feedback_.needsEcho ? 1 : 0;
        const auto hasPriority = [&](uint8_t p) {
            return ds::priority(demand_[p], frame, turn_, sweep, e_.s.v8Hint).tier != 0;
        };
        Group group;
        spare_ = true;
        for (uint16_t i = 0; i < count; ++i) {
            const auto p = order[i];
            if (append(group, {p, dataSf(p), e_.s.ceiling}, previous, echo, false, period)) continue;
            if (access_ == Access::ROTATION) {
                spare_ = std::none_of(order + i, order + count, hasPriority);
                break;
            }
            if (spare_ && hasPriority(p)) spare_ = false;
        }
        return group;
    }

    uint8_t dataSf(uint8_t p) const {
        if (!e_.sf.adaptive) return e_.nodes[p].config.sf;
        if (e_.sf.outerLoop) return ds::linkSf(peers_[p].link, demand_[p]);
        return peers_[p].adr.desired;
    }

    bf::Beacon buildBeacon(const Group& group, uint32_t frame, uint8_t previous, uint32_t period) {
        bf::Beacon beacon;
        beacon.periodUs = period;
        if (fixed_) return beacon;
        beacon.n = group.count;
        for (uint8_t i = 0; i < beacon.n; ++i) beacon.entries[i] = group.slots[i];
        beacon.m = previous;
        if (!previous) return beacon;
        beacon.ackBack = uint8_t(frame - feedback_.frame);
        beacon.bitmap = feedback_.bits;
        uint8_t order[bf::kMaxSlots];
        unsigned count = 0;
        for (uint8_t i = 0; i < previous; ++i)
            if (feedback_.needsEcho & bf::slotBit(i)) order[count++] = i;
        // There is no receipt for the echo. Give priority to new boots and
        // then the ones that have waited longest for an echo to be sent.
        std::sort(order, order + count, [&](uint8_t a, uint8_t b) {
            const auto x = peers_[feedback_.positions[a]].lastEcho;
            const auto y = peers_[feedback_.positions[b]].lastEcho;
            if (!x || !y) return x != y ? x == 0 : a < b;
            return x == y ? a < b : bf::later(y, x);
        });
        for (unsigned i = 0; i < count; ++i) {
            const auto next = beacon.e + 1;
            if (!bf::fits(beacon.n, beacon.m, next)) break;
            const auto air = bf::beaconAir(beacon.n, beacon.m, next);
            if (bf::calendarUs(air, group.slotsUs) > period || !fitsRules(e_.s.gatewayRules, air, e_.s.txReserveUs)) break;
            auto& echo = beacon.echoes[beacon.e++];
            echo.slot = order[i];
            for (unsigned j = 0; j < bf::kTagEchoBytes; ++j)
                echo.tag[j] = uint8_t(feedback_.tags[echo.slot] >> (j * 8));
        }
        return beacon;
    }

    void rotateBoot(Client& client, uint32_t resetBoot) {
        client.resetBoot = resetBoot;
        ++client.boot;  // A distinct transport boot in this model.
        client.anchored = client.confirmed = false;
        client.attempt = {};
    }

    bool hearBeacon(uint16_t p, uint32_t lattice, uint32_t frame, const Packet& packet, const bf::Beacon& beacon) {
        auto& node = e_.nodes[p];
        auto& client = clients_[p];
        node.advance(e_.s, e_.measure, packet.end);
        if (client.resetBoot != node.boot) {
            rotateBoot(client, node.boot);
            client.hold = 0;
            client.probes = 0;
        }
        auto& anchor = node.anchor;
        if (client.anchored && micros(packet.end - anchor.acceptedAt) >= kBeaconAnchorLifetimeUs)
            rotateBoot(client, node.boot);
        if (node.lastReset > packet.start || node.radioStop(packet.start) <= packet.end ||
            !e_.control(p, lattice, node.link.channelSnr(e_.seed, p, lattice), BEACON_RX, EXTRA_BEACON_LOSS)) return false;
        const auto session = e_.gatewayRestarts + 1;
        if (session < client.floor) return false;
        const bool continuous = client.anchored && anchor.session == session;
        if (continuous) {
            if (!bf::later(frame, anchor.lattice)) return false;
            const auto gap = uint64_t(frame - anchor.lattice) * kAdaptivePeriodUs;
            const double expected = anchor.start + seconds(gap) * (1 + e_.s.clockDrift / kUsPerSecond);
            if (std::abs(packet.start - expected) * kUsPerSecond > beaconToleranceUs(gap)) return false;
        } else {
            client.confirmed = false;
            client.attempt = {};
        }
        anchor = {session, frame, packet.start, packet.end};
        client.anchored = true;
        // The fixed calendar needs only time. Wire v8 firmware waits for
        // a second, continuous Beacon before it uses an announced slot.
        if (!continuous) return fixed_;
        auto& attempt = client.attempt;
        if (!attempt.valid || !beacon.ackBack || frame - beacon.ackBack != attempt.frame || attempt.slot >= beacon.m ||
            !(beacon.bitmap & bf::slotBit(attempt.slot))) return true;
        for (uint8_t i = 0; i < beacon.e && !client.confirmed; ++i) {
            const auto& echo = beacon.echoes[i];
            if (echo.slot != attempt.slot) continue;
            uint64_t tag = 0;
            for (unsigned j = 0; j < bf::kTagEchoBytes; ++j) tag |= uint64_t(echo.tag[j]) << (j * 8);
            if (tag != attempt.tag) break;
            client.confirmed = true;
            client.floor = session;
            client.hold = 0;
            client.probes = 0;
        }
        if (client.confirmed) {
            if (attempt.serial && node.pending.serial == attempt.serial) node.sent();
            attempt.valid = false;
        }
        return true;
    }

    bool fixedAnchor(uint8_t p, uint32_t frame, double start, double end) {
        auto& node = e_.nodes[p];
        node.advance(e_.s, e_.measure, end);
        const auto& anchor = node.anchor;
        const auto& client = clients_[p];
        if (!client.anchored || client.resetBoot != node.boot || anchor.session != e_.gatewayRestarts + 1 ||
            frame <= anchor.lattice || micros(end - anchor.acceptedAt) >= kBeaconAnchorLifetimeUs)
            return false;
        const auto gap = uint64_t(frame - anchor.lattice) * kAdaptivePeriodUs;
        const double predicted = anchor.start + seconds(gap) * (1 + e_.s.clockDrift / kUsPerSecond);
        return std::abs(start - predicted) * kUsPerSecond <= beaconToleranceUs(gap);
    }

    // Fixed TDMA: a repeat, or with newest_first an older record, uses only airtime that the next sample
    // does not need. The Client knows its period, but not the next event of random traffic.
    bool spareAirtime(const Node& node, const Client& client, const Sample& sample, uint32_t frame, double at, uint32_t air) const {
        const bool older = e_.s.newestFirst && !node.behind.empty() && sample.serial != node.behind.back().serial;
        if ((!sample.sends && !older) || !client.sentFrame) return true;
        const auto since = frame - client.sentFrame;
        const auto& duty = e_.s.clientRules.duty;
        const auto rest = duty.active() ? ds::Pacer::spacingFrames(air, duty.windowUs, duty.limitUs, e_.s.txReserveUs) : 1;
        if (since < rest) return false;
        return rest == 1 || e_.s.traffic != Traffic::PERIODIC || at + double(rest - 1) * kFrameSeconds <= node.source.next();
    }

    void data(uint32_t lattice, uint32_t frame, const bf::Entry& entry, uint8_t slot, double start, double clockOffset, bool hears,
              double& radioFree, FrameStats& fs) {
        const auto p = entry.position;
        auto& node = e_.nodes[p];
        auto& client = clients_[p];
        if (!hears) return;
        const auto at = e_.launch(lattice, p, DATA_JITTER, start + clockOffset, kLaunchUs,
                                  start - node.anchor.acceptedAt, fs);
        if (at >= e_.measure.end || (!fixed_ && !client.confirmed && at < client.hold)) return;
        if (freeRunning_ && micros(at - node.anchor.acceptedAt) >= kBeaconAnchorLifetimeUs) return;
        // Sample selection precedes the seal budget. Arrivals during that
        // budget may replace the latest-only queue head but not this packet.
        node.advance(e_.s, e_.measure, at - seconds(secure::cryptoTxBudgetUs));
        const auto sample = fixed_ ? node.next(e_.s.newestFirst) : node.pending;
        node.advance(e_.s, e_.measure, at);
        if (client.resetBoot != node.boot || node.link.absent(at) || node.link.booting(at)) return;
        if (!sample.serial || sample.bytes > entry.ceiling) return;
        const uint32_t air = bf::dataAir(sample.bytes, entry.sf);
        if (fixed_ && !spareAirtime(node, client, sample, frame, at, air)) return;
        const bool measured = e_.measure.contains(at);
        const double stop = std::min(node.radioStop(at), e_.measure.end);
        if (!node.air.reserveFrame(micros(at), air, bf::slotUs(entry), e_.s.txReserveUs)) return;
        if (measured) e_.stats.reservedUs += air;
        const auto packet = transmit(node.air, e_.measure, at, air, stop, node.stats.txSeconds, e_.s.txReserveUs);
        if (!packet.sent()) return;
        if (measured) e_.stats.usedFromReservations += packet.duration();
        const auto last = client.attempt;
        const bool retry = sample.sends || (last.valid && last.serial == sample.serial);
        client.attempt = {++tag_, sample.serial, frame, slot, true};
        client.sentFrame = frame;
        // Without the new options this also drops a sample that arrived during the seal budget. Study 5 ran so.
        if (fixed_ && !e_.s.fixedRepeats && !e_.s.newestFirst) node.sent();
        else if (fixed_) node.countSend(sample.serial, e_.s.fixedRepeats + 1u);  // The fixed reference uses unacknowledged one-shot reports.
        else if (!client.confirmed) {
            const auto shift = std::min(client.probes, kCandidateBackoffShift);
            client.hold = at + ((1u << shift) - 0.5) * kFrameSeconds;
            if (client.probes != UINT8_MAX) ++client.probes;
        }
        ++fs.dataTx;
        auto& stats = e_.stats;
        (retry ? stats.duty.retryData : stats.duty.firstData) += e_.measure.overlap(packet.start, packet.end);
        if (measured) {
            ++stats.dataTx;
            stats.dataSeconds += packet.duration();
            if (retry) {
                ++stats.retryTx;
                stats.retrySeconds += packet.duration();
            }
        }
        if (node.stats.finalSf != entry.sf) {
            node.stats.finalSf = entry.sf;
            if (measured) ++node.stats.sfChanges;
            node.stats.lastSfChange = at;
        }
        const auto snr = node.link.channelSnr(e_.seed, p, lattice);
        if (!packet.complete || packet.end >= e_.nextGatewayRestart() ||
            micros(start) < micros(radioFree) ||
            !receiveWindow(micros(packet.end), micros(start), air) ||
            !heard(e_.seed, lattice, p, DATA_RX, entry.sf, snr)) return;
        radioFree = packet.end + seconds(bf::kRxWorkUs + kRetuneLeadUs);
        const auto accepted = packet.end + seconds(bf::kRxWorkUs);
        if (accepted >= e_.nextGatewayRestart() || accepted >= e_.measure.end) return;
        ++fs.dataRx;
        if (measured) {
            ++stats.dataRx;
            if (!retry) ++stats.firstRx;
        }
        auto& peer = peers_[p];
        const bool sameBoot = peer.boot == client.boot;
        if (peer.boot != client.boot) {
            peer.lastEcho = 0;
            peer.boot = client.boot;
        }
        uint8_t next = ds::kNoHint;
        if (e_.s.v8Hint) {
            const bool queued = !node.behind.empty() || (node.pending.serial && node.pending.serial != sample.serial);
            next = queued ? 1 : e_.s.traffic != Traffic::PERIODIC ? ds::kNoHint
                : !std::isfinite(node.source.next()) ? ds::kFarHint
                : ds::hint(micros(node.anchor.start), micros(node.source.next()));
        }
        if (e_.sf.outerLoop)
            ds::linkAnswer(peer.link, float(snr), entry.sf, demand_[p].duePolls, sameBoot, spare_, linkParams_);
        ds::poll(demand_[p], frame, turn_, true, e_.s.v8Hint, next);
        if (e_.sf.adaptive && !e_.sf.outerLoop) {
            auto& adr = peer.adr;
            if (entry.sf != adr.desired) adr.desired = adr.reservedSf = entry.sf;
            adr.deliveredFrame = frame;
            adr.deliveredOpportunity = peer.opportunity;
            adr.deliveredSf = entry.sf;
            applyAdrReceipt(adr, frame);  // Valid DATA at the assigned SF confirms the SF.
            reviewAdr(adr, e_.sf.rule, entry.sf, peer.opportunity, {AdrOutcome::OK_FIRST, kAdrMissingSnr, float(snr)});
        }
        freshness_[p].request();
        const bool hasRecord = sample.bytes >= kRecordHeaderBytes;
        const auto record = uint16_t(sample.number);
        const auto result = hasRecord ? peer.accept(sample.stream, record) : RecordResult::NEW;
        if (result == RecordResult::STALE) return;
        feedback_.bits |= bf::slotBit(slot);
        // DATA carries the confirmation bit set after the Client sees its echo.
        if (!client.confirmed) feedback_.needsEcho |= bf::slotBit(slot);
        feedback_.tags[slot] = client.attempt.tag;
        if (result == RecordResult::DUPLICATE) {
            if (measured) ++stats.duty.duplicates;
            return;
        }
        // The Gateway knows when it received a record, not when the application made it.
        ds::sample(demand_[p], frame, record, hasRecord && peer.rateStream == sample.stream);
        peer.rateStream = hasRecord ? sample.stream : 0;
        freshness_[p].delivery(frame);
        // Only measurement uses the source's identity across Gateway
        // restarts. The receiver's volatile record window has been cleared.
        if (node.distinct(e_.s, sample.serial)) {
            ++fs.distinct;
            stats.deliver(e_.measure, node.stats, node.config.deadline, sample.generatedAt, sample.bytes, accepted);
        } else if (measured) ++stats.duty.duplicates;
    }

    Packet sendBeacon(uint32_t lattice, double t, uint32_t air, FrameStats& fs) {
        const bool measured = e_.measure.contains(t);
        if (!e_.gateway.reserveFrame(micros(t), air, kAdaptivePeriodUs, e_.s.txReserveUs)) {
            fs.deferred = true;
            if (measured) ++e_.stats.deferred;
            return {};
        }
        if (measured) e_.stats.reservedUs += air;
        const auto at = e_.launch(lattice, kGatewayStream, BEACON_JITTER, t, kBeaconLaunchUs, 0, fs);
        const auto packet = e_.gatewayPacket(at, air, measured);
        e_.stats.duty.beacon += e_.measure.overlap(packet.start, packet.end);
        fs.beaconTx = packet.sent();
        if (packet.complete) {
            if (measured) ++e_.stats.sent;
            pacer_.sent(lattice, air, e_.gateway.windowUs(0), e_.gateway.limitUs(0), e_.s.txReserveUs);
        }
        return packet;
    }

    void frame(uint32_t lattice, uint32_t frame, double t, FrameStats& fs) {
        const bool syncDue = !fixed_ || (frame - 1) % fixedStride_ == 0;
        if (!syncDue && !freeRunning_) return;
        const bool measured = e_.measure.contains(t);
        if (!fixed_ && e_.s.v8Pace && !pacer_.ready(lattice)) {
            fs.deferred = true;
            if (measured) ++e_.stats.deferred;
            return;
        }
        const auto prior = frame - feedback_.frame <= UINT8_MAX ? feedback_.count : uint8_t(0);
        constexpr auto period = kAdaptivePeriodUs;
        ++turn_;
        const auto before = Clock::now();
        const auto group = fixed_ ? fixedGroups_[((frame - 1) / (freeRunning_ ? 1 : fixedStride_)) % fixedGroups_.size()]
                                  : select(frame, prior, period);
        const auto body = buildBeacon(group, frame, prior, period);
        if (measured && !fixed_)
            e_.stats.selections.add(std::chrono::duration<double, std::micro>(Clock::now() - before).count());
        const auto air = bf::beaconAir(body.n, body.m, body.e);
        fs.roster = group.count;
        const auto packet = syncDue ? sendBeacon(lattice, t, air, fs) : Packet{};
        if (!packet.complete && !freeRunning_) {
            --turn_;
            return;
        }
        if (access_ == Access::ROTATION) cursor_ = (cursor_ + group.count) % e_.s.clients;

        const double syncStart = packet.complete ? packet.start : t;
        const double syncEnd = packet.complete ? packet.end : t + seconds(air);
        uint8_t bytes[kRadioPacketLimit]{};
        const auto size = bf::encode(body, bytes, sizeof(bytes));
        bf::Beacon decoded;
        if (!bf::decode(bytes, size, decoded) || bf::calendarUs(air, group.slotsUs) > period)
            throw std::runtime_error("v8 Beacon exceeded its envelope or calendar");
        for (uint8_t i = 0; i < decoded.e; ++i) peers_[feedback_.positions[decoded.echoes[i].slot]].lastEcho = frame;
        std::array<bool, kPopulationLimit> hears{};
        if (syncDue) {
            for (uint16_t p = 0; p < e_.s.clients; ++p) {
                hears[p] = packet.complete && hearBeacon(p, lattice, frame, packet, decoded);
                if (freeRunning_)
                    clients_[p].lastSyncHeard = packet.complete && clients_[p].anchored &&
                                               e_.nodes[p].anchor.lattice == frame;
            }
        }

        feedback_ = {};
        feedback_.frame = frame;
        feedback_.count = fixed_ ? 0 : group.count;
        double start = syncEnd + seconds(bf::kVerifyGapUs);
        double radioFree = syncEnd + seconds(kRetuneLeadUs);
        for (uint8_t i = 0; i < group.count; ++i) {
            const auto& entry = fixed_ ? group.slots[i] : decoded.entries[i];
            const auto p = entry.position;
            auto& node = e_.nodes[p];
            feedback_.positions[i] = p;
            ++peers_[p].opportunity;
            freshness_[p].turn(frame, turn_);
            // With a Client airtime limit, wait for the next sync after a missed one.
            const bool useAnchor = freeRunning_ && !hears[p] &&
                (!node.air.limited() || clients_[p].lastSyncHeard) && fixedAnchor(p, frame, syncStart, syncEnd);
            // launch() accounts for drift since the reference, so add only its phase here.
            const double offset = useAnchor ? node.anchor.start + (frame - node.anchor.lattice) * kFrameSeconds - syncStart : 0;
            data(lattice, frame, entry, i, start, offset, hears[p] || useAnchor, radioFree, fs);
            if (!demand_[p].answered() || demand_[p].lastAnswer != frame)
                ds::poll(demand_[p], frame, turn_, false, e_.s.v8Hint, 0);
            if (measured) {
                ++e_.stats.polled;
                e_.stats.polledAbsent += node.link.absent(t);
                if (e_.s.machineGroups && !node.link.absent(t)) {
                    double on = 0;
                    for (const auto& off : node.link.off()) if (off.second <= t) on = off.second;
                    node.stats.longestWait = std::max(node.stats.longestWait, t - std::max(node.stats.lastPoll, on));
                }
            }
            if (e_.s.powerDetail && e_.s.machineGroups) node.stats.waited(node.stats.lastPoll, t, e_.measure.from);
            node.stats.lastPoll = t;
            start += seconds(bf::slotUs(entry));
        }
    }

    Environment& e_;
    const Access access_;
    const bool fixed_, freeRunning_;
    std::array<Client, kPopulationLimit> clients_{};
    std::array<Peer, kPopulationLimit> peers_{};
    std::array<ds::Client, kPopulationLimit> demand_{};
    std::array<PositionHistory, kPopulationLimit> freshness_{};
    std::vector<Group> fixedGroups_;
    Feedback feedback_;
    ds::Pacer pacer_;
    ds::LinkParams linkParams_ = ds::kLink;
    uint64_t tag_ = 0;
    uint32_t firstTick_ = 0, fixedStride_ = 1;
    uint16_t cursor_ = 0;
    bool spare_ = true;  // Every Client with something to send got a slot in this frame.
    uint32_t turn_ = 0;
    double phase_ = 0;
};
