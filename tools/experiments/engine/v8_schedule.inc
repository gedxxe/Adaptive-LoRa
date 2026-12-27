// SPDX-License-Identifier: GPL-3.0-only
namespace bf = adaptive_lora::beacon_frame;
namespace ds = adaptive_lora::demand_schedule;
namespace ss = adaptive_lora::span_schedule;

class V8Scheduled {
public:
    V8Scheduled(Environment& env, Access access)
        : e_(env), access_(access), fixed_(access == Access::FIXED_TDMA),
          freeRunning_(fixed_ && !env.s.v8FixedGated) {
        for (auto& threshold : linkParams_.required) threshold += e_.s.v8ThresholdError;
        linkParams_.probeEvery = uint8_t(knob("X_PROBE", 3));
        linkParams_.lossDb = float(atof(std::getenv("X_LOSS") ? std::getenv("X_LOSS") : "0.1"));
        linkParams_.lowerDb = float(atof(std::getenv("X_LOWER") ? std::getenv("X_LOWER") : "1.5"));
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
        if (std::getenv("X_STAT")) fprintf(stderr, "tx %llu dup %llu again %llu open %llu stale %llu\n", tx_, dup_, again_, openTx_, stale_);
        return fixed_ ? 0 : e_.s.clients * sizeof(ds::Client);
    }

private:
    static constexpr unsigned kSpanSlots = 64, kSpanFrames = 15, kOpenAcks = 16;
    static int knob(const char* n, int d) { const auto v = std::getenv(n); return v ? atoi(v) : d; }
    const unsigned reserved_ = unsigned(knob("X_RES", 4)), longest_ = unsigned(knob("X_MAXF", 8));
    const int extraMode_ = knob("X_EXTRA", 1), refresh_ = knob("X_DROP", 0);
    using Bits = std::bitset<kSpanSlots + kOpenAcks>;
    static Bits bit(unsigned slot) { return Bits{}.set(slot); }
    struct Attempt {
        uint64_t tag = 0, serial = 0;
        uint32_t frame = 0;
        uint8_t slot = 0;
        bool valid = false;
    };
    struct Client {
        Attempt attempt;
        std::vector<Attempt> span;
        uint32_t openFrame = 0, openSpan = 0, sentFrame = 0;
        uint64_t openSerial = 0;
        uint8_t openTries = 0;
        uint32_t resetBoot = 0, boot = 0;
        size_t floor = 0;
        double hold = 0;
        uint8_t probes = 0;
        bool anchored = false, confirmed = false, lastSyncHeard = false;
    };
    enum class RecordResult { NEW, DUPLICATE, STALE };
    struct RecordWindow {
        static constexpr unsigned kRecordWindow = 64;
        uint32_t stream = 0;
        uint64_t seen = 0;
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
            const auto bit = uint64_t{1} << behind;
            if (seen & bit) return RecordResult::DUPLICATE;
            seen |= bit;
            return RecordResult::NEW;
        }
    };
    struct Peer {
        AdrState adr;
        ds::Link link;
        RecordWindow current, previous;
        bool backlog = false;  // One bit of the hint byte: more records wait.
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
        uint32_t frame = 0;
        Bits bits, needsEcho;
        uint8_t count = 0, open = 0;  // Slots of the table, and DATA received in the open part.
        std::array<uint8_t, kSpanSlots + kOpenAcks> positions{};
        std::array<uint64_t, kSpanSlots + kOpenAcks> tags{};
    };
    struct SpanSlot {
        bf::Entry entry{};
        uint8_t offset = 0;
        bool extra = false;
    };
    // One Beacon with the slots of all frames until the next Beacon that its airtime allows.
    struct Span {
        std::vector<SpanSlot> slots;
        std::array<bool, kPopulationLimit> hears{};
        uint32_t frame = 0, air = 0;
        uint8_t frames = 0, echoes = 0;
        bool complete = false;  // Every announced sample and every due turn has a slot.
        double start = 0;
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
        span_ = {};
        sent_ = {};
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
        const uint8_t echo = previous && feedback_.needsEcho.any() ? 1 : 0;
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
        if (e_.sf.outerLoop) return ds::linkSf(peers_[p].link, demand_[p], linkParams_);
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
        beacon.bitmap = uint32_t(feedback_.bits.to_ulong());
        uint8_t order[bf::kMaxSlots];
        unsigned count = 0;
        for (uint8_t i = 0; i < previous; ++i)
            if (feedback_.needsEcho[i]) order[count++] = i;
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

    // Newest first, and the older records of the queue behind it. A record of this span that waits for
    // its ACK comes again only if there is no other.
    Sample choose(const Node& node, const Client& client) const {
        if (!e_.s.newestFirst) return node.pending;
        const auto open = [&](const Sample& x) {
            return std::none_of(client.span.begin(), client.span.end(), [&](const Attempt& a) { return a.serial == x.serial; });
        };
        // Never a window or more ahead of the oldest record that waits, or the Gateway could not know that one later.
        static const int gap = knob("X_GAP", 100000);
        const auto fresh = [&](const Sample& x) {
            return open(x) && (x.stream != node.pending.stream || x.number - node.pending.number < unsigned(gap));
        };
        if (!node.behind.empty() && fresh(node.behind.back())) return node.behind.back();
        if (node.pending.serial && open(node.pending)) return node.pending;
        for (const auto& x : node.behind) if (fresh(x)) return x;
        ++again_;
        static const int blind = knob("X_BLIND", 0);
        return !blind ? Sample{} : node.pending;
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
        const auto sample = fixed_ ? node.next(e_.s.newestFirst) : choose(node, client);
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
        if (e_.s.v8Span) client.span.push_back(client.attempt);
        // Without the new options this also drops a sample that arrived during the seal budget. Study 5 ran so.
        if (fixed_ && !e_.s.fixedRepeats && !e_.s.newestFirst) node.sent();
        else if (fixed_) node.countSend(sample.serial, e_.s.fixedRepeats + 1u);  // The fixed reference uses unacknowledged one-shot reports.
        else if (!client.confirmed) {
            const auto shift = std::min(client.probes, kCandidateBackoffShift);
            client.hold = at + ((1u << shift) - 0.5) * kFrameSeconds;
            if (client.probes != UINT8_MAX) ++client.probes;
        }
        ++fs.dataTx; ++tx_; openTx_ += slot >= kSpanSlots;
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
        if (!packet.complete || collision_ || packet.end >= e_.nextGatewayRestart() ||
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
            const bool waiting = !node.behind.empty() || (node.pending.serial && node.pending.serial != sample.serial);
            const bool queued = waiting && !e_.s.newestFirst;
            peer.backlog = waiting && e_.s.newestFirst;
            next = queued ? 1 : e_.s.traffic != Traffic::PERIODIC ? ds::kNoHint
                : !std::isfinite(node.source.next()) ? ds::kFarHint
                : ds::hint(micros(node.anchor.start) + uint64_t(frame - node.anchor.lattice) * kAdaptivePeriodUs,
                           micros(node.source.next()));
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
        auto result = hasRecord ? peer.accept(sample.stream, record) : RecordResult::NEW;
        stale_ += result == RecordResult::STALE;
        if (e_.s.newestFirst && result == RecordResult::STALE) result = RecordResult::NEW;  // As RecordFilter::judge().
        if (result == RecordResult::STALE) return;
        feedback_.bits |= bit(slot);
        // DATA carries the confirmation bit set after the Client sees its echo.
        if (!client.confirmed) feedback_.needsEcho |= bit(slot);
        feedback_.tags[slot] = client.attempt.tag;
        if (result == RecordResult::DUPLICATE) {
            ++dup_;
            if (measured) ++stats.duty.duplicates;
            return;
        }
        // The Gateway knows when it received a record, not when the application made it.
        const bool sameStream = hasRecord && peer.rateStream == sample.stream;
        if (!e_.s.newestFirst || !sameStream || uint16_t(record - demand_[p].record) < 0x8000)
            ds::sample(demand_[p], frame, record, sameStream);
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

    // Layout of the review: 40 bits of counts, six for the slots of a frame, nine for a slot (Client and SF),
    // one for the ACK of a slot and seven for the ACK of an open reception (Client).
    static size_t spanBytes(unsigned n, unsigned frames, unsigned m, unsigned open, unsigned echoes) {
        return bf::kBeaconOverhead + (40 + 6 * frames + 9 * n + m + 7 * open + 7) / 8 + (1 + bf::kTagEchoBytes) * echoes;
    }
    uint64_t clientSpacing(uint32_t air) const {
        const auto& duty = e_.s.clientRules.duty;
        return duty.active() ? ds::Pacer::spacingFrames(air, duty.windowUs, duty.limitUs - (e_.s.pacedDuty ? bf_dataAir(e_.s.ceiling) : 0), e_.s.txReserveUs) : 1;
    }
    bool gated() const { return e_.s.gatewayRules.duty.active(); }
    uint64_t spacing(uint32_t air) const {
        return ds::Pacer::spacingFrames(air, e_.gateway.windowUs(0), e_.gateway.limitUs(0), e_.s.txReserveUs);
    }

    bool buildSpan(Span& out, uint32_t frame, uint8_t previous, uint8_t echoes, unsigned frames, uint16_t sweep) {
        const auto count = e_.s.clients;
        out = {};
        out.frame = frame;
        out.frames = uint8_t(frames);
        // Largest table whose Beacon can be repeated after this many frames.
        unsigned most = kSpanSlots;
        const auto fits = [&](unsigned n) {
            const auto size = spanBytes(n, frames, previous, feedback_.open, echoes);
            return size <= kRadioPacketLimit && spacing(airAtSf(size, kControlSf)) <= frames &&
                fitsRules(e_.s.gatewayRules, airAtSf(size, kControlSf), e_.s.txReserveUs);
        };
        while (most && !fits(most)) --most;
        if (!most) return false;
        out.echoes = echoes;
        std::array<uint32_t, kSpanFrames> used{};
        std::array<uint8_t, kSpanFrames> number{};
        const auto beacon = airAtSf(spanBytes(most, frames, previous, feedback_.open, echoes), kControlSf);
        std::vector<std::array<bool, kPopulationLimit>> has(frames);
        std::array<uint32_t, kPopulationLimit> sent = sent_;
        const auto rest = [&](uint8_t p) { return clientSpacing(bf::dataAir(e_.s.ceiling, dataSf(p))); };
        const auto put = [&](unsigned f, uint8_t p) {
            if (sent[p] && frame + f - sent[p] < rest(p)) return false;
            const bf::Entry entry{p, dataSf(p), e_.s.ceiling};
            const auto next = used[f] + bf::slotUs(entry);
            if (has[f][p] || out.slots.size() >= most || number[f] >= bf::kMaxSlots ||
                bf::calendarUs(f ? 0 : beacon, next + (gated() ? reserved_ * bf::slotUs({0, kControlSf, e_.s.ceiling}) : 0)) > kAdaptivePeriodUs) return false;
            used[f] = next;
            ++number[f];
            has[f][p] = true;
            sent[p] = frame + f;
            out.slots.push_back({entry, uint8_t(f)});
            return true;
        };
        auto ahead = demand_;  // The Gateway assumes that each slot of this table succeeds.
        std::array<uint16_t, kPopulationLimit> given{};
        bool left = false;
        const auto served = [&](uint8_t p, uint32_t at) {
            auto& c = ahead[p];
            const bool known = c.knownDue();
            const auto due = known && c.due(at) ? c.nextDue : at;
            const auto cycle = unsigned(std::clamp(std::lround(1 / std::max(c.rate, 1e-4f)), 1L, 100000L));
            ds::poll(c, at, turn_, true, false, 0);
            c.lastSample = at;
            c.flags |= ds::Client::kSample;
            if (known) {
                c.nextDue = due + cycle;
                c.flags |= ds::Client::kKnownDue;
            }
            ++given[p];
        };
        uint8_t order[kPopulationLimit];
        // First the Clients with an announced sample and those that must have a slot, then the others by index.
        for (const bool announced : {true, false}) {
            for (unsigned f = 0; f < frames; ++f) {
                const auto at = frame + f;
                if (announced) left = false;
                ds::order(ahead.data(), count, at, turn_, sweep, e_.s.v8Hint, order);
                for (uint16_t i = 0; i < count; ++i) {
                    const auto p = order[i];
                    const auto priority = ds::priority(ahead[p], at, turn_, sweep, e_.s.v8Hint);
                    if (!priority.tier) break;
                    const bool wanted = priority.tier >= 2 ? !given[p] : ahead[p].due(at);
                    if (announced ? !wanted : given[p] || ahead[p].knownDue()) continue;
                    if (put(f, p)) served(p, at);
                    else if (announced) left = true;
                }
            }
        }
        out.complete = !left;
        // Older records take the table places that are still free.
        if (extraMode_) for (unsigned f = 0; f < frames; ++f) for (uint16_t i = 0; i < count; ++i) {
            const auto p = uint8_t((i + frame) % count);
            if (peers_[p].backlog && !demand_[p].silent() && put(f, p)) out.slots.back().extra = true;
        }
        // A span of one frame fills its free time like wire v8 does, with the Clients next in order.
        if (frames == 1) {
            ds::order(demand_.data(), count, frame, turn_, sweep, e_.s.v8Hint, order);
            for (uint16_t i = 0; i < count; ++i) put(0, order[i]);
        }
        std::stable_sort(out.slots.begin(), out.slots.end(), [](const SpanSlot& a, const SpanSlot& b) { return a.offset < b.offset; });
        out.air = airAtSf(spanBytes(unsigned(out.slots.size()), frames, previous, feedback_.open, echoes), kControlSf);
        return true;
    }

    void spanBeacon(uint32_t lattice, uint32_t frame, double t, FrameStats& fs) {
        const auto count = e_.s.clients;
        const auto prior = frame - feedback_.frame <= UINT8_MAX ? feedback_.count : uint8_t(0);
        const auto waiting = prior || feedback_.open ? std::min(6, int(feedback_.needsEcho.count())) : 0;
        Group worst;
        while (append(worst, {0, phy::maxDataSf, e_.s.ceiling}, bf::kMaxSlots, 1, false, kAdaptivePeriodUs)) {}
        const uint16_t sweep = uint16_t((count + std::max(1, int(worst.count)) - 1) / std::max(1, int(worst.count)));
        ++turn_;
        Span next;
        static const int fast = knob("X_FAST", 1);
        if (fast) {
            const auto sf = [&](uint8_t p) { return dataSf(p); };
            const auto rest = [&](uint8_t dataSf) { return clientSpacing(bf::dataAir(e_.s.ceiling, dataSf)); };
            const auto backlog = [&](uint8_t p) { return peers_[p].backlog; };
            const auto fits = [&](uint32_t air, unsigned frames) {
                return spacing(air) <= frames && fitsRules(e_.s.gatewayRules, air, e_.s.txReserveUs);
            };
            ss::Table table;
            ss::Builder(demand_.data(), sent_.data(), count, e_.s.ceiling, e_.s.v8Hint, sf, rest, backlog, fits)
                .build(table, frame, uint16_t(turn_), sweep, {prior, feedback_.open, uint8_t(waiting)});
            next.frame = frame;
            next.frames = table.frames;
            next.echoes = uint8_t(waiting);
            next.complete = table.complete;
            for (unsigned i = 0; i < table.n; ++i) {
                const auto& x = table.slots[i];
                next.slots.push_back({{x.position, x.sf, e_.s.ceiling}, x.offset, x.spare});
            }
            next.air = ss::beaconAir(table.n, table.frames, prior, feedback_.open, unsigned(waiting));
        }
        static const int cmp = knob("X_CMP", 0);
        const Span quick = next;
        if (!fast || cmp) next = Span{};
        if (!fast || cmp) for (unsigned frames = 1; frames <= kSpanFrames && !next.complete && (frames <= longest_ || !next.frames); ++frames) {
            Span trial;
            if (!buildSpan(trial, frame, prior, uint8_t(waiting), frames, sweep)) continue;
            if (trial.complete || !next.frames || trial.slots.size() * next.frames > next.slots.size() * trial.frames)
                next = std::move(trial);
        }
        if (cmp) {
            static int shown = 0;
            const auto key = [](const Span& x) { std::vector<std::pair<int,int>> v; for (auto& y : x.slots) v.push_back({y.entry.position, y.offset}); std::sort(v.begin(), v.end()); return v; };
            const auto a = key(quick), b = key(next);
            if (a != b && lattice > 5000 && shown < cmp) {
                ++shown;
                fprintf(stderr, "frame %u F %d/%d n %zu/%zu complete %d/%d\n only fast:", frame, quick.frames, next.frames, a.size(), b.size(), quick.complete, next.complete);
                for (auto& x : a) if (std::find(b.begin(), b.end(), x) == b.end()) { const auto& c = demand_[x.first]; fprintf(stderr, " %d@%d(due%+d rate%.3f known%d silent%d sent%d sf%d given%d/%d)", x.first, x.second, int(c.nextDue - frame), c.rate, c.knownDue(), c.silent(), int(sent_[x.first] - frame), dataSf(x.first), int(std::count_if(a.begin(), a.end(), [&](auto& y) { return y.first == x.first; })), int(std::count_if(b.begin(), b.end(), [&](auto& y) { return y.first == x.first; }))); }
                fprintf(stderr, "\n only slow:");
                for (auto& x : b) if (std::find(a.begin(), a.end(), x) == a.end()) { const auto& c = demand_[x.first]; fprintf(stderr, " %d@%d(due%+d rate%.3f known%d silent%d sent%d sf%d given%d)", x.first, x.second, int(c.nextDue - frame), c.rate, c.knownDue(), c.silent(), int(sent_[x.first] - frame), dataSf(x.first), int(std::count_if(b.begin(), b.end(), [&](auto& y) { return y.first == x.first; }))); }
                fprintf(stderr, "\n");
            }
        }
        if (!next.frames) throw std::runtime_error("no span fits");
        spare_ = next.complete;
        const auto packet = sendBeacon(lattice, t, next.air, fs);
        if (!packet.complete) {
            --turn_;
            span_.frames = 0;
            return;
        }
        next.start = packet.start;
        std::array<uint8_t, kSpanSlots + kOpenAcks> echo{};
        unsigned echoes = 0;
        for (uint8_t i = 0; i < kSpanSlots + kOpenAcks; ++i) if (feedback_.needsEcho[i]) echo[echoes++] = i;
        std::stable_sort(echo.begin(), echo.begin() + echoes, [&](uint8_t a, uint8_t b) {
            return peers_[feedback_.positions[a]].lastEcho < peers_[feedback_.positions[b]].lastEcho;
        });
        echoes = std::min<unsigned>(echoes, unsigned(waiting));
        for (unsigned i = 0; i < echoes; ++i) peers_[feedback_.positions[echo[i]]].lastEcho = frame;
        for (uint16_t p = 0; p < count; ++p) {
            auto& client = clients_[p];
            next.hears[p] = hearBeacon(p, lattice, frame, packet, bf::Beacon{});
            if (!next.hears[p]) continue;
            auto& node = e_.nodes[p];
            for (const auto& attempt : client.span) {
                if (feedback_.tags[attempt.slot] != attempt.tag || !feedback_.bits[attempt.slot]) continue;
                for (unsigned i = 0; i < echoes && !client.confirmed; ++i) {
                    if (echo[i] != attempt.slot) continue;
                    client.confirmed = true;
                    client.floor = node.anchor.session;
                    client.hold = 0;
                    client.probes = 0;
                }
                if (client.confirmed && attempt.serial) node.finish(attempt.serial);
            }
            client.span.clear();
        }
        feedback_ = {};
        feedback_.frame = frame;
        feedback_.count = uint8_t(next.slots.size());
        span_ = std::move(next);
    }

    void spanFrame(uint32_t lattice, uint32_t frame, double t, FrameStats& fs) {
        if (span_.frames && frame - span_.frame >= span_.frames) span_.frames = 0;  // The table has ended.
        const bool beacon = !span_.frames && pacer_.ready(lattice);
        if (beacon) spanBeacon(lattice, frame, t, fs);
        else fs.deferred = true;
        const auto f = frame - span_.frame;
        if (!span_.frames || f >= span_.frames) return;
        const double begin = span_.start + f * kFrameSeconds + (f ? 0 : seconds(span_.air));
        double start = begin + seconds(bf::kVerifyGapUs), radioFree = begin + seconds(kRetuneLeadUs);
        for (unsigned i = 0; i < span_.slots.size(); ++i) {
            const auto& slot = span_.slots[i];
            if (slot.offset != f) continue;
            const auto p = slot.entry.position;
            feedback_.positions[i] = p;
            ++fs.roster;
            ++peers_[p].opportunity;
            data(lattice, frame, slot.entry, uint8_t(i), start, 0, span_.hears[p], radioFree, fs);
            if (!slot.extra && (!demand_[p].answered() || demand_[p].lastAnswer != frame))
                ds::poll(demand_[p], frame, turn_, false, e_.s.v8Hint, 0);
            auto& node = e_.nodes[p];
            if (e_.measure.contains(t)) {
                ++e_.stats.polled;
                e_.stats.polledAbsent += node.link.absent(t);
                if (e_.s.machineGroups && !node.link.absent(t)) {
                    double on = 0;
                    for (const auto& off : node.link.off()) if (off.second <= t) on = off.second;
                    node.stats.longestWait = std::max(node.stats.longestWait, t - std::max(node.stats.lastPoll, on));
                }
            }
            if (e_.s.powerDetail && e_.s.machineGroups) node.stats.waited(node.stats.lastPoll, t, e_.measure.from);
            if (demand_[p].lastAnswer == frame || demand_[p].duePolls) sent_[p] = frame;
            node.stats.lastPoll = t;
            start += seconds(bf::slotUs(slot.entry));
        }
        openPart(lattice, frame, f, start, span_.start + (f + 1) * kFrameSeconds - seconds(bf::kTailUs + bf::kPrepareUs + kBeaconLaunchUs),
                 radioFree, bf::kMaxSlots, fs);
    }

    // The rest of a frame has slots at the SF of the Beacon that a Client with a sample and without a slot
    // of its own may use. Two Clients in one slot are both lost.
    void openPart(uint32_t lattice, uint32_t frame, uint32_t f, double start, double stop, double& radioFree,
                  unsigned limit, FrameStats& fs) {
        const bf::Entry shape{0, kControlSf, e_.s.ceiling};
        const double length = seconds(bf::slotUs(shape));
        const auto slots = std::min<unsigned>(limit, start < stop ? unsigned((stop - start) / length) : 0);
        if (!slots) return;
        start = stop - slots * length;
        std::vector<std::vector<uint8_t>> choice(slots);
        for (uint16_t p = 0; p < e_.s.clients; ++p) {
            auto& client = clients_[p];
            auto& node = e_.nodes[p];
            const bool missed = !span_.hears[p];
            if (missed && (!reserved_ || !gated() || slots < reserved_ || !client.anchored || !client.confirmed ||
                           node.anchor.session != e_.gatewayRestarts + 1 ||
                           micros(start - node.anchor.acceptedAt) >= kBeaconAnchorLifetimeUs / 4)) continue;
            node.advance(e_.s, e_.measure, start - seconds(secure::cryptoTxBudgetUs));
            if (client.resetBoot != node.boot || !node.pending.serial || node.link.absent(start) || node.link.booting(start)) continue;
            if (client.openSpan == span_.frame) continue;  // One try for each Beacon, the next one confirms it.
            const auto last = client.attempt;
            if (last.valid && last.serial == node.pending.serial && last.frame >= span_.frame) continue;
            if (client.sentFrame && frame - client.sentFrame < clientSpacing(bf::dataAir(e_.s.ceiling, kControlSf))) continue;
            if (!missed && std::any_of(span_.slots.begin(), span_.slots.end(), [&](const SpanSlot& x) {
                    return x.entry.position == p && x.offset >= f; })) continue;
            if (client.openSerial != node.pending.serial) {
                client.openSerial = node.pending.serial;
                client.openFrame = frame + uint32_t(frameStream(e_.seed, OPEN_FRAME, p, lattice).unit() * (1u << std::min<unsigned>(client.openTries, 3)));
            }
            if (bf::later(client.openFrame, frame)) continue;
            const auto room = missed ? reserved_ : slots;
            choice[slots - room + std::min<unsigned>(room - 1, unsigned(frameStream(e_.seed, OPEN_SLOT, p, lattice).unit() * room))].push_back(uint8_t(p));
        }
        for (unsigned i = 0; i < slots; ++i, start += length) {
            collision_ = choice[i].size() > 1;
            for (const auto p : choice[i]) {
                if (feedback_.open == kOpenAcks) break;
                auto& client = clients_[p];
                const auto index = kSpanSlots + feedback_.open;
                auto entry = shape;
                entry.position = p;
                client.openSpan = span_.frame;
                client.openSerial = 0;
                if (client.openTries < 3) ++client.openTries;
                feedback_.positions[index] = p;
                data(lattice, frame, entry, uint8_t(index), start, 0, true, radioFree, fs);
                if (feedback_.bits[index]) {
                    ++feedback_.open;
                    sent_[p] = frame;
                    client.openTries = 0;
                    e_.nodes[p].stats.lastPoll = start;
                }
            }
        }
        collision_ = false;
    }

    void frame(uint32_t lattice, uint32_t frame, double t, FrameStats& fs) {
        if (e_.s.v8Span) return spanFrame(lattice, frame, t, fs);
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
    std::array<uint32_t, kPopulationLimit> sent_{};  // Frame of the last slot in which a Client probably sent.
    ds::Pacer pacer_;
    Span span_;
    mutable uint64_t again_ = 0, dup_ = 0, tx_ = 0, openTx_ = 0, stale_ = 0;
    bool collision_ = false;
    ds::LinkParams linkParams_ = ds::kLink;
    uint64_t tag_ = 0;
    uint32_t firstTick_ = 0, fixedStride_ = 1;
    uint16_t cursor_ = 0;
    bool spare_ = true;  // Every Client with something to send got a slot in this frame.
    uint32_t turn_ = 0;
    double phase_ = 0;
};
