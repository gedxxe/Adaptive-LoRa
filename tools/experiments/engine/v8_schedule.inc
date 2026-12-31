// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
namespace bf = adaptive_lora::beacon_frame;
namespace ds = adaptive_lora::demand_schedule;
namespace ss = adaptive_lora::span_schedule;

class V8Scheduled {
public:
    V8Scheduled(Environment& env, Access access)
        : e_(env), access_(access), fixed_(access == Access::FIXED_TDMA),
          freeRunning_(fixed_ && !env.s.v8FixedGated) {
        if (e_.s.wireV9) linkParams_ = ss::kLink;
        if (!e_.s.partMargin) linkParams_.width = 0;
        for (auto& threshold : linkParams_.required) threshold += e_.s.v8ThresholdError;
        if (!e_.s.v8OuterLoop) linkParams_.lossDb = linkParams_.spareLossDb = linkParams_.answerDb = linkParams_.step = 0;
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
        for (uint32_t lattice = 0; lattice * frameS_ < e_.measure.end; ++lattice) {
            const double tick = lattice * frameS_;
            FrameStats fs;
            while (e_.nextGatewayRestart() <= tick + phase_) {
                const auto restart = e_.nextGatewayRestart();
                e_.resetGateway();
                reset(restart);
            }
            if (lattice % fadeFrames_ == 0) e_.advanceLinks(tick);
            const double t = tick + phase_;
            if (feasible && lattice >= firstTick_ && t < e_.measure.end)
                frame(lattice, lattice - firstTick_ + 1, t, fs);
            fs.write(e_.trace, lattice, t, true);
        }
        for (auto& node : e_.nodes) node.advance(e_.s, e_.measure, e_.measure.end);
        return fixed_ ? 0 : e_.s.clients * sizeof(ds::Client);
    }

private:
    friend struct QueueAgreement;
    friend struct CalendarLaunch;
    friend struct CalendarTable;
    static constexpr unsigned kOpenLists = ss::kOpenAcks + 1;  // The last one stands for DATA without an ACK.
    static constexpr unsigned kTableSlots = ss::kGroupSlots;  // Open slots follow in the feedback.
    using Bits = std::bitset<kTableSlots + kOpenLists>;
    static Bits bit(unsigned slot) { return Bits{}.set(slot); }
    struct Attempt {
        uint64_t tag = 0, serial = 0;
        uint32_t frame = 0;
        uint8_t slot = 0;
        bool valid = false, confirmed = false;  // confirmed: the boot was confirmed when the packet went out.
    };
    struct OpenLaunch {
        Sample sample;
        double at;
    };
    using RescueRule = bf::v10::RescueRule;  // The rule of the firmware.
    struct Client {
        Attempt attempt;
        std::vector<Attempt> span;
        uint32_t openFrame = 0, sentFrame = 0;
        uint64_t openSerial = 0;
        uint8_t openTries = 0, heardFrames = 0;
        uint8_t refusedCeiling = 0;
        RescueRule rescue;  // From the last Beacon that it heard.
        double driftOld = 0, driftNew = 0, driftBase = 0;  // Beacons to measure the clock on, and the time between them (rescue=3).
        uint32_t driftSession = 0;
        uint32_t resetBoot = 0, boot = 0;
        size_t floor = 0;
        struct Backoff { double until = 0; uint8_t probes = 0; } hold[2];  // For table slots and for open slots.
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
        std::array<uint8_t, kTableSlots + kOpenLists> positions{};
        std::array<uint64_t, kTableSlots + kOpenLists> tags{};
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
        // A table of the old session may still be in use.
        const auto gap = spacing(airAtSf(kRadioPacketLimit, kControlSf));
        const auto oldSpan = e_.s.wireV9 ? (e_.s.firmwareLaunch ? std::max<uint64_t>(ss::kMinFrames, gap)
            : std::min<uint64_t>(ss::kMaxFrames, gap)) * periodUs_ : 0;
        const auto first = micros(at) + std::max<uint64_t>(bf::kRestartHoldUs, oldSpan);
        firstTick_ = uint32_t(first / periodUs_);
        phase_ = seconds(first % periodUs_);
        turn_ = 0;
        cursor_ = 0;
        walkStart_ = walkRound_ = 0;
        feedback_ = {};
        pacer_ = {};
        peers_ = {};
        demand_ = {};
        rescueRule_ = {};
        freshness_ = {};
        fixedGroups_.clear();
        span_ = {};
        sent_ = {};
        rescuedAt_ = {};
        deadSpan_.reset();
        if (fixed_ && feasible(e_.s, e_.sf, access_, e_.seed)) {
            ds::Pacer cadence;
            const auto pace = paceOf(e_.gateway, e_.s);
            cadence.sent(0, bf::beaconAir(0, 0, 0), pace.windowUs, pace.limitUs, pace.reserveUs, periodUs_);
            fixedStride_ = 1;
            while (!cadence.ready(fixedStride_)) ++fixedStride_;
            if (e_.s.fixedDense) {
                fixedStride_ = std::max(fixedStride_, uint32_t(std::ceil(e_.s.fixedSyncS / frameS_)));
                denseCalendar();
            } else if (e_.s.fixedPhase) phaseCalendar();
            else if (e_.s.fixedWeight) weightedCalendar();
            else for (uint16_t p = 0; p < e_.s.clients;) {
                Group group;
                for (; p < e_.s.clients; ++p) {
                    const bf::Entry entry{uint8_t(p), e_.nodes[p].config.sf, e_.s.ceiling};
                    if (!append(group, entry, 0, 0, true, periodUs_)) break;
                }
                fixedGroups_.push_back(group);
            }
        }
    }

    // fixed_dense: a calendar without empty time. Frames of 7.5 s, time for the sync only in frames with a sync, a Client may have
    // more than one slot in a frame, slots in proportion to period^-w * slot^-v. fixed_airtime: two slots of a Client are at least
    // as far apart as its airtime limit asks at its SF, also when the second one is on time after a late first one. A Client that
    // waits keeps its turn, and the next turns take the time. If all wait, the next slot starts when the first one may send again.
    struct Place { uint16_t p; double at; };
    std::vector<std::vector<Place>> places_;
    void denseCalendar() {
        const auto frames = unsigned(e_.measure.end / frameS_) + 1;
        std::vector<std::pair<double, uint16_t>> turns;
        std::vector<double> step(e_.s.clients), length(e_.s.clients), apart(e_.s.clients), ready(e_.s.clients);
        for (uint16_t p = 0; p < e_.s.clients; ++p) {
            length[p] = seconds(bf::slotUs({uint8_t(p), e_.nodes[p].config.sf, e_.s.ceiling})) + seconds(e_.s.fixedGuardUs);
            step[p] = std::pow(e_.nodes[p].config.period, e_.s.fixedWeight) * std::pow(length[p], e_.s.fixedSlotWeight);
            turns.push_back({step[p] * (p + 1) / e_.s.clients, p});
            const auto pace = paceOf(e_.nodes[p].air, e_.s);
            if (e_.s.fixedAirtime && pace.windowUs && pace.limitUs > pace.reserveUs)
                apart[p] = seconds(kLaunchUs + lateUs_) + seconds(bf::dataAir(e_.s.ceiling, e_.nodes[p].config.sf)) *
                    double(pace.windowUs) / double(pace.limitUs - pace.reserveUs);
        }
        std::sort(turns.begin(), turns.end());
        places_.assign(frames, {});
        for (unsigned f = 0; f < frames; ++f) {
            const bool sync = f % fixedStride_ == 0, before = (f + 1) % fixedStride_ == 0;
            double at = sync ? seconds(bf::beaconAir(0, 0, 0) + bf::kVerifyGapUs) : 0;
            const double stop = frameS_ - (before ? seconds(bf::kTailUs + bf::kPrepareUs + kBeaconLaunchUs) : seconds(e_.s.fixedTailUs));
            std::vector<bool> used(e_.s.clients);
            for (bool placed = true; placed;) {
                placed = false;
                double wake = kNever;
                for (auto turn = turns.begin(); turn != turns.end(); ++turn) {
                    const auto p = turn->second;
                    if (at + length[p] > stop || (!e_.s.fixedManySlots && used[p])) continue;
                    if (const double from = ready[p] - f * frameS_; e_.s.fixedAirtime && from > at) {
                        if (from + length[p] <= stop) wake = std::min(wake, from);
                        continue;
                    }
                    ready[p] = f * frameS_ + at + apart[p];
                    places_[f].push_back({p, at});
                    at += length[p];
                    used[p] = placed = true;
                    // Keep the order by turn and position.
                    const std::pair<double, uint16_t> next{turn->first + step[p], p};
                    const auto to = std::upper_bound(turn + 1, turns.end(), next);
                    std::rotate(turn, turn + 1, to);
                    *std::prev(to) = next;
                    break;
                }
                if (!placed && wake < kNever) at = wake, placed = true;
            }
        }
    }
    double denseFree_ = 0;
    void denseFrame(uint32_t lattice, uint32_t frame, double t, FrameStats& fs) {
        const bool sync = (frame - 1) % fixedStride_ == 0;
        const auto air = bf::beaconAir(0, 0, 0);
        const auto packet = sync ? sendBeacon(lattice, t, air, fs) : Packet{};
        std::array<bool, kPopulationLimit> hears{};
        if (packet.complete) {
            for (uint16_t p = 0; p < e_.s.clients; ++p) hears[p] = hearBeacon(p, lattice, frame, packet, bf::Beacon{});
            denseFree_ = packet.end + seconds(kRetuneLeadUs);
        }
        feedback_ = {};
        feedback_.frame = frame;
        for (const auto& place : places_[(frame - 1) % places_.size()]) {
            auto& node = e_.nodes[place.p];
            const double start = t + place.at;
            const bool useAnchor = !hears[place.p] && fixedAnchor(uint8_t(place.p), frame, t, e_.s.fixedLaunch ? start : t + seconds(air)) &&
                start - node.anchor.acceptedAt < e_.s.fixedHoldS;
            const double offset = useAnchor ? node.anchor.start + (frame - node.anchor.lattice) * frameS_ - t : 0;
            data(lattice, frame, {uint8_t(place.p), node.config.sf, e_.s.ceiling}, 0, start, offset, hears[place.p] || useAnchor, denseFree_, fs);
            node.stats.lastPoll = t;
        }
    }

    // Slots in proportion to period^-w, spread evenly: each Client takes a place in the first frame with room after
    // its next turn. With w = 1/2 this is the share that minimizes the sum of the normalized ages without a slot limit.
    void weightedCalendar() {
        const auto frames = unsigned(e_.measure.end / frameS_) + 1;
        std::vector<std::pair<double, uint16_t>> turns;
        std::vector<double> step(e_.s.clients);
        for (uint16_t p = 0; p < e_.s.clients; ++p) {
            step[p] = std::pow(e_.nodes[p].config.period, e_.s.fixedWeight);
            turns.push_back({step[p] * (p + 1) / e_.s.clients, p});
        }
        for (unsigned f = 0; f < frames; ++f) {
            Group group;
            std::sort(turns.begin(), turns.end());
            for (auto& turn : turns)
                if (append(group, {uint8_t(turn.second), e_.nodes[turn.second].config.sf, e_.s.ceiling}, 0, 0, true, periodUs_))
                    turn.first += step[turn.second];
            fixedGroups_.push_back(group);
        }
    }

    // A reference that no installation has: the calendar knows each sampling time before the run. A slot goes to the sample
    // with the largest wait in periods, new samples before repeats.
    void phaseCalendar() {
        struct Turn { double first = 0; long sample = -1; unsigned repeats = 0, frame = 0; double at = -kNever; };
        std::vector<Turn> turns(e_.s.clients);
        for (uint16_t p = 0; p < e_.s.clients; ++p) turns[p].first = e_.nodes[p].source.next();
        const auto frames = unsigned(e_.measure.end / frameS_) + 1;
        const double lead = seconds(bf::beaconAir(0, 0, 0) + bf::kVerifyGapUs) - seconds(secure::cryptoTxBudgetUs) - 0.001;
        for (unsigned f = 0; f < frames; ++f) {
            Group group;
            std::vector<bool> used(e_.s.clients);
            for (;;) {
                const double ready = (f + firstTick_) * frameS_ + phase_ + lead + seconds(group.slotsUs);
                int best = -1;
                double most = 0;
                Group next = group;
                for (uint16_t p = 0; p < e_.s.clients; ++p) {
                    const auto& turn = turns[p];
                    const double period = e_.nodes[p].config.period, waited = (ready - turn.first) / period;
                    if (used[p] || waited < 0) continue;
                    const bool fresh = long(waited) > turn.sample;
                    if (!fresh && !turn.repeats) continue;
                    // fixed_phase=2: the slots of a Client are as far apart in time as its airtime limit asks, and a repeat
                    // keeps that distance to the next sample. Counted in frames alone, a slot can find no airtime left.
                    const auto pace = paceOf(e_.nodes[p].air, e_.s);
                    const double own = pace.windowUs && pace.limitUs > pace.reserveUs ? double(pace.windowUs) / double(pace.limitUs - pace.reserveUs) : 0;
                    const double apart = e_.s.fixedPhase == 2 ? seconds(bf::dataAir(e_.s.ceiling, e_.nodes[p].config.sf)) *
                        std::max(own, e_.s.fixedPlanPpm ? 1e6 / e_.s.fixedPlanPpm : 0) : 0;
                    if (apart && (ready - turn.at < apart || (!fresh && ready + apart > turn.first + double(turn.sample + 1) * period))) continue;
                    if (!fresh) {  // The Client sends a repeat only with airtime that its next sample does not need.
                        const auto air = bf::dataAir(e_.s.ceiling, e_.nodes[p].config.sf);
                        const auto rest = paceFrames(pace, air, periodUs_);
                        if (f - turn.frame < rest || (rest > 1 && ready + double(rest - 1) * frameS_ > turn.first + double(turn.sample + 1) * period)) continue;
                    }
                    const double value = fresh ? 1e6 + waited - std::floor(waited) + 60 / period : 1e3 * turn.repeats + 60 / period;
                    Group with = group;
                    if (value > most && append(with, {uint8_t(p), e_.nodes[p].config.sf, e_.s.ceiling}, 0, 0, true, periodUs_)) most = value, best = p, next = with;
                }
                if (best < 0) break;
                group = next;
                used[best] = true;
                auto& turn = turns[best];
                turn.frame = f;
                turn.at = ready;
                const long sample = long((ready - turn.first) / e_.nodes[best].config.period);
                if (sample > turn.sample) turn.sample = sample, turn.repeats = e_.s.fixedRepeats;
                else --turn.repeats;
            }
            fixedGroups_.push_back(group);
        }
    }

    bool append(Group& group, bf::Entry entry, uint8_t previous, uint8_t echoes, bool fixed, uint32_t period) const {
        if (group.count == bf::kMaxSlots) return false;
        const auto nextUs = group.slotsUs + bf::slotUs(entry) + (fixed ? e_.s.fixedGuardUs : 0);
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
        if (client.resetBoot != resetBoot) client.refusedCeiling = 0;
        if (e_.s.firmwareLaunch) {
            if (client.resetBoot != resetBoot) client.openTries = 0;
            client.span.clear();
            client.sentFrame = client.openFrame = 0;
            client.openSerial = 0;
        }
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
            client.span.clear();  // The reset lost the attempts.
            rotateBoot(client, node.boot);
            client.driftBase = 0;
            client.hold[0] = client.hold[1] = {};
        }
        auto& anchor = node.anchor;
        if (client.anchored && micros(packet.end - anchor.acceptedAt) >= anchorLifeUs(client))
            endSpan(node, client), rotateBoot(client, node.boot);
        if (node.lastReset > packet.start || node.radioStop(packet.start) <= packet.end ||
            !e_.control(p, lattice, node.link.channelSnr(e_.seed, p, lattice / fadeFrames_), BEACON_RX, EXTRA_BEACON_LOSS, packet.duration() / seconds(bf::dataAir(32, kControlSf))) ||
            e_.jammed(packet.start, packet.end, p, node.link.channelSnr(e_.seed, p, lattice / fadeFrames_))) return false;
        const auto session = e_.gatewayRestarts + 1;
        if (session < client.floor) return false;
        const bool continuous = client.anchored && anchor.session == session;
        if (continuous) {
            if (!bf::later(frame, anchor.lattice)) return false;
            const auto gap = uint64_t(frame - anchor.lattice) * periodUs_;
            const double expected = anchor.start + seconds(gap) * (1 + e_.s.clockDrift / kUsPerSecond);
            if (std::abs(packet.start - expected) * kUsPerSecond > beaconToleranceUs(gap)) return false;
        } else {
            client.confirmed = false;
            client.attempt = {};
            if (e_.s.firmwareLaunch) endSpan(node, client);
        }
        anchor = {session, frame, packet.start, packet.end};
        client.anchored = true;
        client.rescue = rescueRule_;  // Also from the first Beacon, which gives only the time.
        if (client.driftSession != session) client.driftBase = 0;
        client.driftSession = session;
        if (!continuous) client.driftOld = client.driftNew = packet.start;
        if (packet.start - client.driftOld >= std::clamp(client.driftBase, seconds(bf::v10::kDriftLeastUs), kDriftBaseS)) client.driftBase = packet.start - client.driftOld;
        if (packet.start - client.driftNew >= kDriftBaseS) client.driftOld = std::exchange(client.driftNew, packet.start);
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
            client.hold[0] = client.hold[1] = {};
        }
        if (client.confirmed) {
            if (attempt.serial && node.pending.serial == attempt.serial) node.sent();
            attempt.valid = false;
        }
        return true;
    }

    bool fixedAnchor(uint8_t p, uint32_t frame, double start, double end) {
        const auto& node = e_.nodes[p];  // data() takes the samples up to the start of the packet, not this check.
        const auto& anchor = node.anchor;
        const auto& client = clients_[p];
        if (!client.anchored || client.resetBoot != node.boot || anchor.session != e_.gatewayRestarts + 1 ||
            frame <= anchor.lattice || micros(end - anchor.acceptedAt) >= anchorLifeUs_ || end - anchor.acceptedAt >= e_.s.fixedHoldS)
            return false;
        const auto gap = uint64_t(frame - anchor.lattice) * periodUs_;
        const double predicted = anchor.start + seconds(gap) * (1 + e_.s.clockDrift / kUsPerSecond);
        return std::abs(start - predicted) * kUsPerSecond <= beaconToleranceUs(gap);
    }

    // Newest first, and the older records of the queue behind it. A record of this span that waits for
    // its ACK comes again only if there is no other.
    // Wire v9: the newest record, then the oldest. A record is sent once between two Beacons that the Client hears.
    // With hold_newest the newest sample, held or queued, and the line of the records take turns, as in PayloadQueue::candidate().
    static bool open(const Client& client, const Sample& x) {
        return x.serial && std::none_of(client.span.begin(), client.span.end(), [&](const Attempt& a) { return a.serial == x.serial; });
    }
    static bool fits(const Client& client, const Sample& sample, uint8_t ceiling) {
        return !client.refusedCeiling || ceiling != client.refusedCeiling || sample.bytes <= ceiling;
    }
    Sample oldest(const Node& node, const Client& client, uint8_t ceiling) const {
        Sample best = open(client, node.pending) && fits(client, node.pending, ceiling) ? node.pending : Sample{};
        for (const auto& x : node.behind)
            if (open(client, x) && fits(client, x, ceiling) && (!best.serial || (e_.s.holdNewest && x.line < best.line))) best = x;
        return best;  // None if everything waits for its ACK.
    }
    static void endSpan(Node& node, Client& client) {
        for (const auto& attempt : client.span) node.requeue(attempt.serial);
        client.span.clear();
    }
    // In a rescue slot the newest sample goes first and uses no turn.
    Sample choose(const Node& node, const Client& client, bool rescue = false, uint8_t ceiling = 0) const {
        if (!e_.s.newestFirst) return !e_.s.wireV9 || open(client, node.pending) ? node.pending : Sample{};
        if (!ceiling) ceiling = e_.s.ceiling;
        const auto last = oldest(node, client, ceiling);
        if (node.oldestTurns && last.serial && !rescue) return last;
        if (open(client, node.held)) return node.held;
        if (!node.behind.empty() && open(client, node.behind.back()) &&
            fits(client, node.behind.back(), ceiling)) return node.behind.back();
        return last;
    }

    void rememberAttempt(Node& node, Client& client, const Sample& sample, bool rescue, uint8_t ceiling = 0) {
        if (e_.s.wireV9 && client.span.size() == bf::v10::kMaxClientAttempts) {
            // A full feedback list expires the oldest attempt before marking this record sent.
            node.requeue(client.span.front().serial);
            client.span.erase(client.span.begin());
        }
        if (e_.s.holdNewest && !fixed_ && !rescue) {
            if (sample.serial != oldest(node, client, ceiling ? ceiling : e_.s.ceiling).serial)
                node.oldestTurns = sample.serial != node.held.serial ? std::max<uint8_t>(node.oldestTurns, 1) :
                    e_.s.heldTurns ? e_.s.heldTurns : PayloadQueue::kTurnsAfterHeld;
            else {
                if (node.oldestTurns) --node.oldestTurns;
                // The first of the line is also the newest sample: it uses the turn of the newest one (ERR-300).
                const auto waits = [&](const Sample& x) {
                    return x.serial != sample.serial && open(client, x) && fits(client, x, ceiling ? ceiling : e_.s.ceiling);
                };
                if (!open(client, node.held) && !node.behind.empty() && node.behind.back().serial == sample.serial &&
                    (waits(node.pending) || std::any_of(node.behind.begin(), node.behind.end(), waits)))
                    node.oldestTurns = std::max<uint8_t>(node.oldestTurns, 1);
            }
        }
        if (e_.s.wireV9) client.span.push_back(client.attempt);
    }

    void refuseSize(Node& node, Client& client, const Sample& sample, uint8_t ceiling, bool held) {
        if (fixed_ || !e_.s.wireV9 || !e_.s.holdNewest) return;
        if (!held) client.refusedCeiling = ceiling;
        else if (sample.serial == node.held.serial) node.held = {};
    }

    // Fixed TDMA: a repeat, or with newest_first an older record, uses only airtime that the next sample
    // does not need. The Client knows its period, but not the next event of random traffic.
    bool spareAirtime(const Node& node, const Client& client, const Sample& sample, uint32_t frame, double at, uint32_t air) const {
        // A held sample is newer than the queue, also when the next one replaced it since the choice.
        const bool older = e_.s.newestFirst && !node.behind.empty() &&
            (node.held.serial ? sample.serial <= node.behind.back().serial : sample.serial != node.behind.back().serial);
        if ((!sample.sends && !older) || !client.sentFrame) return true;
        const auto since = frame - client.sentFrame;
        const auto rest = paceFrames(paceOf(node.air, e_.s), air, periodUs_);
        if (since < rest) return false;
        return rest == 1 || e_.s.traffic != Traffic::PERIODIC || at + double(rest - 1) * frameS_ <= node.source.next();
    }

    Sample openSample(uint16_t p, double at, uint8_t sf) {
        auto& node = e_.nodes[p];
        auto& client = clients_[p];
        if (at >= e_.measure.end || (!client.confirmed && at < client.hold[1].until)) return {};
        node.advance(e_.s, e_.measure, at);
        const auto sample = choose(node, client, sf == kRescueSf);
        if (client.resetBoot != node.boot || !sample.serial || node.link.absent(at) || node.link.booting(at)) return {};
        if (sample.bytes > e_.s.ceiling) {
            refuseSize(node, client, sample, e_.s.ceiling, sample.serial == node.held.serial);
            return {};
        }
        if (node.air.limited() && !regulatory::frameAdmissionFits(node.air.availableUs(micros(at)),
            bf::dataAir(sample.bytes, sf), e_.s.txReserveUs)) return {};
        return sample;
    }

    void data(uint32_t lattice, uint32_t frame, const bf::Entry& entry, uint8_t slot, double start, double clockOffset, bool hears,
              double& radioFree, FrameStats& fs, const OpenLaunch* open = nullptr, uint32_t openGuard = 0) {
        const auto p = entry.position;
        auto& node = e_.nodes[p];
        auto& client = clients_[p];
        if (!hears) return;
        const auto at = open ? open->at : rescuing_ ? rescueStart(lattice, frame, p)
                                  : e_.launch(lattice, p, DATA_JITTER, start + clockOffset, kLaunchUs + lateUs_, start - node.anchor.acceptedAt, fs);
        if (at >= e_.measure.end || (!fixed_ && !client.confirmed && at < client.hold[slot >= kTableSlots].until)) return;
        // With fixed_launch the hold ends at the time of the slot. The guard covers the clock error of the last one.
        if (freeRunning_ && micros((e_.s.fixedLaunch ? start : at) - node.anchor.acceptedAt) >= anchorLifeUs_) return;
        // Wire v10 and v11 read the queue in launchData(), before sealing the packet.
        // Earlier studies place sample selection before the modeled seal budget, and so does a calendar without fixed_launch.
        if (!open) node.advance(e_.s, e_.measure, at - (e_.s.firmwareLaunch || e_.s.fixedLaunch ? 0 : seconds(secure::cryptoTxBudgetUs)));
        auto sample = open ? open->sample : fixed_ ? node.next(e_.s.newestFirst) : choose(node, client, rescuing_, entry.ceiling);
        const bool held = sample.serial == node.held.serial;
        // Wire v9: another record that does not wait for its ACK.
        const auto ready = [&](const Sample& s) {
            return s.serial && s.serial != sample.serial && std::none_of(client.span.begin(), client.span.end(),
                [&](const Attempt& a) { return a.serial == s.serial; });
        };
        const auto storedReady = [&](const Sample& s) { return ready(s) && fits(client, s, entry.ceiling); };
        const bool backlog = storedReady(node.pending) || ready(node.held) ||
            std::any_of(node.behind.begin(), node.behind.end(), storedReady);
        node.advance(e_.s, e_.measure, at);
        if (client.resetBoot != node.boot || node.link.absent(at) || node.link.booting(at)) return;
        if (!sample.serial) return;
        if (sample.bytes > entry.ceiling) {
            refuseSize(node, client, sample, entry.ceiling, held);
            return;
        }
        if (sample.generatedAt > at) throw std::runtime_error("a packet carries a sample from its future");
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
        client.attempt = {++tag_, sample.serial, frame, slot, true, client.confirmed};
        client.sentFrame = frame;
        rememberAttempt(node, client, sample, rescuing_, entry.ceiling);
        // Without the new options this also drops a sample that arrived during the seal budget. Study 5 ran so.
        if (fixed_ && !e_.s.fixedRepeats && !e_.s.newestFirst) node.sent();
        else if (fixed_) node.countSend(sample.serial, e_.s.fixedRepeats + 1u);  // The fixed reference uses unacknowledged one-shot reports.
        else if (!client.confirmed) {
            auto& hold = client.hold[slot >= kTableSlots];
            const auto shift = std::min(hold.probes, kCandidateBackoffShift);
            hold.until = at + ((1u << shift) - 0.5) * frameS_;
            if (hold.probes != UINT8_MAX) ++hold.probes;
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
        const auto snr = node.link.channelSnr(e_.seed, p, lattice / fadeFrames_);
        if (!packet.complete || collision_ || packet.end >= e_.nextGatewayRestart() ||
            micros(start) < micros(radioFree) ||
            !(rescuing_ ? std::abs(packet.start - rescueAt_) <= rescueSlack_ / 2 + seconds(bf::kBeaconLaunchUs)
                        : receiveWindow(micros(packet.end), micros(start), air,
                            open ? kLaunchUs + openGuard : kSlotGuardUs / 2 + lateUs_)) ||
            !heard(e_.s, e_.seed, lattice, p, DATA_RX, entry.sf, snr, (49.0 + sample.bytes) / 81) ||
            e_.jammed(packet.start, packet.end, Environment::kAtGateway, snr)) return;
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
            peer.backlog = e_.s.wireV9 ? backlog : waiting && e_.s.newestFirst;
            next = queued ? 1 : e_.s.traffic != Traffic::PERIODIC ? ds::kNoHint
                : !std::isfinite(node.source.next()) ? ds::kFarHint
                : ds::hint(micros(node.anchor.start) + uint64_t(frame - node.anchor.lattice) * periodUs_,
                           micros(node.source.next()), periodUs_);
        }
        // With rescue=3 DATA in a rescue slot is no answer to a slot (ERR-280).
        const bool noAnswer = rescuing_ && e_.s.toldRescue;
        if (noAnswer) rescuedAt_[p] = frame;
        if (e_.sf.outerLoop)
            ds::linkAnswer(peer.link, float(snr), entry.sf, noAnswer ? 0 : demand_[p].duePolls, sameBoot, spare_, linkParams_);
        // The functions of span_schedule hold the constants of the new rule. A part that is off keeps the line of study 6.
        if (noAnswer) ss::rescueTaken(demand_[p], frame, next);
        else if (e_.s.partIrregular) ss::slotAnswered(demand_[p], frame, uint16_t(turn_), next, true);
        else ds::poll(demand_[p], frame, turn_, true, e_.s.v8Hint, next);
        if (!noAnswer && slot >= kTableSlots) deadSpan_.openAnswer(p);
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
        if (e_.s.newestFirst && result == RecordResult::STALE) result = RecordResult::NEW;  // As RecordFilter::judge().
        if (result == RecordResult::STALE) return;
        feedback_.bits |= bit(slot);
        // DATA carries the confirmation bit set after the Client sees its echo.
        if (!client.confirmed) feedback_.needsEcho |= bit(slot);
        feedback_.tags[slot] = client.attempt.tag;
        if (result == RecordResult::DUPLICATE) {
            if (measured) ++stats.duty.duplicates;
            return;
        }
        // The Gateway knows when it received a record, not when the application made it.
        const bool sameStream = hasRecord && peer.rateStream == sample.stream;
        if (!e_.s.newestFirst || !sameStream || uint16_t(record - demand_[p].record) < 0x8000) {
            if (e_.s.partList) ss::recordTaken(demand_[p], frame, record, sameStream);
            else ds::sample(demand_[p], frame, record, sameStream, e_.s.wireV9);
        }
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
        if (!e_.gateway.reserveFrame(micros(t), air, periodUs_, e_.s.txReserveUs)) {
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
            const auto pace = paceOf(e_.gateway, e_.s);
            pacer_.sent(lattice, air, pace.windowUs, pace.limitUs, pace.reserveUs, periodUs_);
        }
        return packet;
    }

    uint64_t clientSpacing(uint32_t air) const {
        return paceFrames(paceOf(e_.nodes[0].air, e_.s), air, periodUs_);
    }
    uint64_t spacing(uint32_t air) const {
        return paceFrames(paceOf(e_.gateway, e_.s), air, periodUs_);
    }

    void spanBeacon(uint32_t lattice, uint32_t frame, double t, FrameStats& fs) {
        const auto count = e_.s.clients;
        const auto prior = frame - feedback_.frame <= UINT8_MAX ? feedback_.count : uint8_t(0);
        // One echo for each Client, for the first DATA of its new boot.
        std::array<uint8_t, kTableSlots + kOpenLists> echo{};
        std::array<bool, kPopulationLimit> echoed{};
        unsigned echoes = 0;
        for (uint8_t i = 0; i < kTableSlots + kOpenLists; ++i) {
            if (!feedback_.needsEcho[i] || (i < kTableSlots ? i >= prior : !prior && !feedback_.open)) continue;
            if (!std::exchange(echoed[feedback_.positions[i]], true)) echo[echoes++] = i;
        }
        const auto waiting = std::min<unsigned>(ss::echoLimit(demand_.data(), count, uint16_t(turn_ + 1)), echoes);
        if (e_.s.toldRescue) rescueRule_ = ss::rescueRule(rescueRule_, demand_.data(), rescuedAt_.data(), count, frame);
        const ss::Feedback back{prior, feedback_.open, uint8_t(waiting), uint8_t(e_.s.toldRescue ? RescueRule::kBits : 0)};
        ++turn_;
        Span next;
        auto walkStart = walkStart_, walkRound = walkRound_;
        {
            const auto sf = [&](uint8_t p) { return dataSf(p); };
            const auto rest = [&](uint8_t dataSf) { return clientSpacing(bf::dataAir(e_.s.ceiling, dataSf)); };
            const auto backlog = [&](uint8_t p) { return peers_[p].backlog; };
            const auto gap = [&](uint32_t air) { return spacing(air); };
            ss::Table table;
            auto rules = e_.s.v9Rules;
            rules.turnStart = walkStart_;
            rules.turnRound = walkRound_;
            ss::Builder(demand_.data(), sent_.data(), count, e_.s.ceiling, e_.s.v8Hint, sf, rest, backlog, gap, rules)
                .build(table, frame, uint16_t(turn_), back);
            next.frame = frame;
            next.frames = table.frames;
            next.echoes = uint8_t(waiting);
            next.complete = table.complete;
            ss::forEachSlot(table, [&](const ss::Slot& x, uint8_t f) {
                next.slots.push_back({{x.position, x.sf, e_.s.ceiling}, f, bool(x.spare)});
            });
            next.air = ss::beaconAir(table.bits(), table.frames, back);
            if (table.turns) walkStart = table.nextStart, walkRound = table.nextRound;
        }
        if (!next.frames) throw std::runtime_error("no span fits");
        spare_ = ss::timeIsFree(next.complete, next.frames);
        const auto packet = sendBeacon(lattice, t, next.air, fs);
        if (!packet.complete) {
            --turn_;
            span_.frames = 0;
            return;
        }
        walkStart_ = walkStart;
        walkRound_ = walkRound;
        next.start = packet.start;
        std::stable_sort(echo.begin(), echo.begin() + echoes, [&](uint8_t a, uint8_t b) {
            return peers_[feedback_.positions[a]].lastEcho < peers_[feedback_.positions[b]].lastEcho;
        });
        echoes = std::min<unsigned>(echoes, unsigned(waiting));
        for (unsigned i = 0; i < echoes; ++i) peers_[feedback_.positions[echo[i]]].lastEcho = frame;
        for (uint16_t p = 0; p < count; ++p) {
            auto& client = clients_[p];
            next.hears[p] = hearBeacon(p, lattice, frame, packet, bf::Beacon{});
            if (!next.hears[p]) continue;
            client.heardFrames = next.frames;
            auto& node = e_.nodes[p];
            bool opened = false, openAccepted = false;
            for (const auto& attempt : client.span) {
                opened = opened || attempt.slot >= kTableSlots;
                if (feedback_.tags[attempt.slot] != attempt.tag || !feedback_.bits[attempt.slot]) continue;
                // As SpanAttempts::acknowledged(): an attempt from before the confirmation needs its own echo.
                if (!attempt.confirmed && std::find(echo.begin(), echo.begin() + echoes, attempt.slot) == echo.begin() + echoes) continue;
                if (!client.confirmed) {
                    client.confirmed = true;
                    client.floor = node.anchor.session;
                    client.hold[0] = client.hold[1] = {};
                }
                if (attempt.serial) node.finish(attempt.serial);
                openAccepted = openAccepted || attempt.slot >= kTableSlots;
            }
            if (openAccepted) client.openTries = 0;
            else if (opened && client.openTries < 3) ++client.openTries;
            client.openSerial = 0;
            endSpan(node, client);
        }
        feedback_ = {};
        feedback_.frame = frame;
        feedback_.count = uint8_t(next.slots.size());
        span_ = std::move(next);
        if (e_.s.partDeadSpan) deadSpan_.begin(demand_.data(), sent_.data(), count, frame);
    }

    void spanFrame(uint32_t lattice, uint32_t frame, double t, FrameStats& fs) {
        if (span_.frames && frame - span_.frame >= span_.frames) span_.frames = 0;  // The table has ended.
        const bool beacon = !span_.frames && pacer_.ready(lattice);
        if (beacon) spanBeacon(lattice, frame, t, fs);
        else fs.deferred = true;
        const auto f = frame - span_.frame;
        if (!span_.frames) {
            // No table. A Client cannot tell a pause from a Beacon that it missed, and its attempt is lost.
            double none = 0;
            if (span_.start > 0 && e_.s.v9Open && t >= span_.start)
                openPart(lattice, frame, f, t, t + frameS_ - seconds(bf::kTailUs + bf::kPrepareUs + kBeaconLaunchUs), none, bf::kMaxSlots, fs);
            return;
        }
        const double begin = span_.start + f * frameS_ + (f ? 0 : seconds(span_.air));
        double start = begin + seconds(bf::kVerifyGapUs), radioFree = begin + seconds(kRetuneLeadUs);
        for (unsigned i = 0; i < span_.slots.size(); ++i) {
            const auto& slot = span_.slots[i];
            if (slot.offset != f) continue;
            const auto p = slot.entry.position;
            feedback_.positions[i] = p;
            ++fs.roster;
            ++peers_[p].opportunity;
            data(lattice, frame, slot.entry, uint8_t(i), start, 0, span_.hears[p], radioFree, fs);
            const auto& state = demand_[p];
            const bool answered = state.answered() && state.lastAnswer == frame;
            // Without the list one expected sample is enough for a loss, as in study 6.
            const bool due = e_.s.partList ? ss::sampleDue(state, frame) : e_.s.v8Hint && state.knownDue() ? state.due(frame)
                : state.missed + state.rate * float(frame - state.lastPoll) >= (state.irregular() ? ds::kQuietLoss : 1);
            if (answered) deadSpan_.answer();
            else if (!slot.extra) {
                deadSpan_.empty(state, frame);
                if (e_.s.partDeadSpan && (e_.s.partList || state.knownDue())) ss::slotEmpty(demand_[p], frame, uint16_t(turn_), span_.frame, deadSpan_.openAnswered(p));
                else ds::poll(demand_[p], frame, turn_, false, e_.s.v8Hint, 0, e_.s.partList ? ss::kCertain : 1);
            }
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
            if (answered || (!slot.extra && due)) sent_[p] = frame;
            node.stats.lastPoll = t;
            start += seconds(ss::spanSlotUs(slot.entry, uint8_t(f), e_.s.v9Rules.tight));
        }
        if (e_.s.v9Open) openPart(lattice, frame, f, start, span_.start + (f + 1) * frameS_ - seconds(bf::kTailUs + bf::kPrepareUs + kBeaconLaunchUs),
                 radioFree, bf::kMaxSlots, fs);
        // An open reception proves nothing: a Client that missed the Beacon sends there as well.
        if (e_.s.partDeadSpan) deadSpan_.endFrame(demand_.data(), sent_.data());
    }

    // The rest of a frame has slots at the SF of the Beacon that a Client with a sample and without a slot
    // of its own may use. Two Clients in one slot are both lost.
    void openPart(uint32_t lattice, uint32_t frame, uint32_t f, double start, double stop, double& radioFree,
                  unsigned limit, FrameStats& fs) {
        const bf::Entry shape{0, kControlSf, e_.s.ceiling};
        const double length = seconds(ss::spanSlotUs(shape));
        // The last two slots are longer. The table always leaves room for them.
        const double lastLength = seconds(ss::reservedSlotUs(e_.s.ceiling));
        const double room = stop - ss::kReserved * lastLength - start;
        const auto first = room > 0 ? std::min<unsigned>(limit - ss::kReserved, unsigned(room / length)) : 0u;
        const bool rescue = e_.s.partRescue && (frame % rescueEvery() == 0 || rescueRule_.often);
        if (rescue) rescueSlot(lattice, frame, stop);
        const auto slots = rescue ? first : first + ss::kReserved;
        start = stop - ss::kReserved * lastLength - first * length;
        const double reservedAt = stop - ss::kReserved * lastLength;
        std::array<OpenLaunch, kPopulationLimit> launches{};
        std::vector<std::vector<uint8_t>> choice(slots);
        strays_.clear();
        for (uint16_t p = 0; p < e_.s.clients; ++p) {
            auto& client = clients_[p];
            auto& node = e_.nodes[p];
            const bool missed = !span_.frames || !span_.hears[p];
            // With rescue=3 a Client without this Beacon follows the rule of an older one and may expect the wrong slots.
            const bool expects = e_.s.toldRescue && missed ? rescueFor(client, frame) : rescue, stray = rescue && !expects;
            if ((expects && missed) || (rescue && !missed && !slots)) continue;
            if (!e_.s.firmwareLaunch && e_.s.partRescue && missed && stale(p, start)) continue;
            const auto openAt = e_.s.firmwareLaunch && missed ? reservedAt : start;
            if (missed && (client.heardFrames <= ss::kMinFrames || !client.anchored || !client.confirmed ||
                           node.anchor.session != e_.gatewayRestarts + 1 ||
                           (e_.s.firmwareLaunch ? micros(openAt - node.anchor.start) >= ss::kStaleUs
                                            : micros(start - node.anchor.acceptedAt) > ss::kStaleUs))) continue;
            const auto planLead = secure::cryptoTxBudgetUs + (e_.s.firmwareLaunch ? kRetuneLeadUs : 0);
            node.advance(e_.s, e_.measure, openAt - seconds(planLead));
            const auto sample = choose(node, client);
            if (client.resetBoot != node.boot || !sample.serial || node.link.absent(openAt) || node.link.booting(openAt)) continue;
            if (!client.confirmed && openAt < client.hold[1].until) continue;
            const auto last = client.attempt;
            if (last.valid && last.serial == sample.serial && last.frame >= span_.frame) continue;
            if (client.sentFrame && frame - client.sentFrame < clientSpacing(bf::dataAir(e_.s.ceiling, kControlSf))) continue;
            if (!e_.s.firmwareLaunch &&
                node.air.availableUs(micros(start)) < bf::dataAir(sample.bytes, kControlSf) + uint64_t(e_.s.txReserveUs)) continue;
            if (!missed && std::any_of(span_.slots.begin(), span_.slots.end(), [&](const SpanSlot& x) {
                    return x.entry.position == p && x.offset >= f; })) continue;
            // After a missed Beacon a record does not wait: it has the two reserved slots.
            if (!missed && client.openSerial != sample.serial) {
                client.openSerial = sample.serial;
                client.openFrame = frame + uint32_t(frameStream(e_.seed, OPEN_FRAME, p, lattice).unit() * (1u << std::min<unsigned>(client.openTries, 3)));
            }
            if (!missed && bf::later(client.openFrame, frame)) continue;
            if (stray && !e_.s.firmwareLaunch) { strays_.push_back(uint8_t(p)); continue; }
            const auto pool = missed ? unsigned(ss::kReserved) : slots;
            const auto index = std::min<unsigned>(pool - 1, unsigned(frameStream(e_.seed, OPEN_SLOT, p, lattice).unit() * pool));
            const auto slot = stray ? first + index : slots - pool + index;
            if (e_.s.firmwareLaunch) {
                // Plan from the first eligible slot, but read the record and check airtime at launch.
                const bool reserved = slot >= first;
                const double slotAt = reserved ? reservedAt + (slot - first) * lastLength : start + slot * length;
                const auto guard = reserved ? bf::v10::kReservedGuardUs : ss::kClockGuardUs;
                const auto window = slotAt + seconds(guard / 2);
                if (missed && micros(window + seconds(kLaunchUs) - node.anchor.start) > ss::kStaleUs) continue;
                const auto at = e_.launch(lattice, p, DATA_JITTER, window, kLaunchUs, slotAt - node.anchor.acceptedAt, fs);
                const auto current = openSample(p, at, kControlSf);
                if (!current.serial) continue;
                launches[p] = {current, at};
            }
            if (stray) strays_.push_back(uint8_t(p));
            else choice[slot].push_back(uint8_t(p));
        }
        for (unsigned i = 0; i < slots; start += i < first ? length : lastLength, ++i) {
            // A Client with an old rule sends in a frame without a rescue slot and spoils the two reserved slots.
            if (e_.s.toldRescue && !rescue && i == first) rescueSlot(lattice, frame, stop);
            collision_ = !span_.frames || choice[i].size() > 1 || (e_.s.toldRescue && !rescue && i >= first && !rescued_.empty());
            for (const auto p : choice[i]) {
                const bool answered = feedback_.open < ss::kOpenAcks;
                const auto index = kTableSlots + (answered ? feedback_.open : ss::kOpenAcks);
                auto entry = shape;
                entry.position = p;
                feedback_.positions[index] = p;
                data(lattice, frame, entry, uint8_t(index), start, 0, true, radioFree, fs,
                     e_.s.firmwareLaunch ? &launches[p] : nullptr, i < first ? ss::kClockGuardUs : bf::v10::kReservedGuardUs);
                if (feedback_.bits[index]) {
                    if (answered) ++feedback_.open;
                    else feedback_.bits[index] = feedback_.needsEcho[index] = false;
                    sent_[p] = frame;
                    e_.nodes[p].stats.lastPoll = start;
                }
            }
        }
        // SF9 packets into the rescue slot: the Gateway hears none, and they spoil the SF10 packet.
        for (const auto p : strays_) {
            collision_ = true;
            feedback_.positions[kTableSlots + ss::kOpenAcks] = p;
            const bool second = frameStream(e_.seed, OPEN_SLOT, p, lattice).unit() >= 0.5;
            data(lattice, frame, {p, kControlSf, e_.s.ceiling}, uint8_t(kTableSlots + ss::kOpenAcks),
                 stop - (second ? 1 : 2) * lastLength, 0, true, radioFree, fs,
                 e_.s.firmwareLaunch ? &launches[p] : nullptr, bf::v10::kReservedGuardUs);
        }
        if (rescue || (e_.s.toldRescue && !rescued_.empty())) sendRescue(lattice, frame, !rescue || !strays_.empty(), radioFree, fs);
        collision_ = false;
    }

    // One SF10 packet in the room of the two reserved slots of every 7th frame, for a Client that missed the Beacon and whose
    // last one is too old for these slots. It starts by its own clock from that Beacon, in the middle of the room. The
    // Gateway listens in the whole room, so there is place for the largest clock error in both directions.
    // rescue=2: every 3rd frame, up to 4 h after the last Beacon, and with a chance of 1 in 8 for each Client, so that several of
    // them share the slots. After 2,400 s the room holds the clock error only if the Client has measured its clock on Beacons
    // before, to this many ppm.
    static constexpr uint32_t kRescueEvery = 7, kLateEvery = 3;
    static constexpr double kRescueFromS = 480, kRescueUntilS = 2400, kLateUntilS = 14400, kLatePpm = 16, kDriftBaseS = bf::v10::kDriftBaseUs / 1e6;
    // rescue=3: each Beacon has three bits more. One says that every frame has the rescue slot. The Gateway sets it when 10 % of
    // the Clients that it knows are silent and clears it below 5 %. Two give the chance to send, 1/2 to 1/16, so that about
    // two silent Clients send in one slot. A Client uses the values of the last Beacon that it heard,
    // and goes on after 2,400 s only if it has compared its clock with two Beacons.
    RescueRule rescueRule_;
    uint32_t rescueEvery() const { return e_.s.lateRescue ? kLateEvery : kRescueEvery; }
    static constexpr uint8_t kRescueSf = phy::maxDataSf;
    std::vector<uint8_t> rescued_, strays_;
    std::array<OpenLaunch, kPopulationLimit> rescueLaunches_{};
    bool rescueFor(const Client& client, uint32_t frame) const { return frame % kLateEvery == 0 || client.rescue.often; }
    double rescueAt_ = 0, rescueSlack_ = 0;  // Start of the packet without a clock error, and the room that it leaves.
    double rescueOffset_ = 0;  // The same start, from the begin of the frame.
    bool rescuing_ = false;
    double rescueStart(uint32_t lattice, uint32_t frame, uint16_t p) const {
        const auto& anchor = e_.nodes[p].anchor;
        const double gap = (frame - anchor.lattice) * frameS_ + rescueOffset_;
        const double jitter = e_.s.jitter ? e_.s.jitter * frameStream(e_.seed, DATA_JITTER, p, lattice).normal() : 0;
        return anchor.start + gap + (gap * e_.s.clockDrift + jitter) / kUsPerSecond;
    }
    bool stale(uint16_t p, double at) const { return at - e_.nodes[p].anchor.acceptedAt > kRescueFromS; }
    void rescueSlot(uint32_t lattice, uint32_t frame, double stop) {
        const double room = seconds(ss::kReserved * ss::reservedSlotUs(e_.s.ceiling));
        rescueSlack_ = room - seconds(bf::slotUs({0, kRescueSf, e_.s.ceiling}) + 2 * bf::kBeaconLaunchUs);
        rescueAt_ = stop - room + rescueSlack_ / 2 + seconds(bf::kBeaconLaunchUs);
        rescueOffset_ = rescueAt_ - (stop + seconds(bf::kTailUs + bf::kPrepareUs + kBeaconLaunchUs) - frameS_);
        rescued_.clear();
        for (uint16_t p = 0; p < e_.s.clients; ++p) {
            auto& client = clients_[p];
            auto& node = e_.nodes[p];
            if ((span_.frames && span_.hears[p]) || !stale(p, rescueAt_)) continue;
            const double since = rescueAt_ - node.anchor.acceptedAt;
            // A Client that the Gateway has not confirmed yet waits for its open-slot backoff.
            if (!client.anchored || (!client.confirmed && rescueAt_ < client.hold[1].until) ||
                node.anchor.session != e_.gatewayRestarts + 1 || since > (e_.s.toldRescue ? seconds(bf::v10::rescueUntilUs(micros(client.driftBase))) : e_.s.lateRescue ? kLateUntilS : kRescueUntilS) ||
                frame - node.anchor.lattice < client.heardFrames ||
                (e_.s.toldRescue && !rescueFor(client, frame)) ||
                (e_.s.lateRescue && frameStream(e_.seed, RESCUE_CHANCE, p, frame).unit() * (e_.s.toldRescue ? client.rescue.choices() : 8) >= 1)) continue;
            const auto at = e_.s.firmwareLaunch ? rescueStart(lattice, frame, p) : rescueAt_;
            const auto planAt = at - seconds(secure::cryptoTxBudgetUs) -
                (e_.s.firmwareLaunch ? rescueSlack_ / 2 + seconds(bf::kBeaconLaunchUs + kRetuneLeadUs) : 0);
            node.advance(e_.s, e_.measure, planAt);
            const auto sample = choose(node, client, true);
            if (client.resetBoot != node.boot || !sample.serial || node.link.absent(rescueAt_) || node.link.booting(rescueAt_)) continue;
            if (client.sentFrame && frame - client.sentFrame < clientSpacing(bf::dataAir(e_.s.ceiling, kRescueSf))) continue;
            if (since * (since > kRescueUntilS ? kLatePpm : kClockDriftPpm) / kUsPerSecond > rescueSlack_ / 2) continue;
            if (e_.s.firmwareLaunch) {
                const auto current = openSample(p, at, kRescueSf);
                if (!current.serial) continue;
                rescueLaunches_[p] = {current, at};
            } else {
                if (node.air.availableUs(micros(rescueAt_)) < bf::dataAir(sample.bytes, kRescueSf) + uint64_t(e_.s.txReserveUs)) continue;
                if (client.openSerial == sample.serial && bf::later(client.openFrame, frame)) continue;
            }
            rescued_.push_back(uint8_t(p));
        }
    }
    void sendRescue(uint32_t lattice, uint32_t frame, bool unheard, double& radioFree, FrameStats& fs) {
        collision_ = unheard || rescued_.size() > 1;
        for (const auto p : rescued_) {
            // The list of open receptions has no place for a frame later than the longest span.
            const bool answered = feedback_.open < ss::kOpenAcks && frame - feedback_.frame < ss::kMaxFrames;
            const auto index = kTableSlots + (answered ? feedback_.open : ss::kOpenAcks);
            feedback_.positions[index] = p;
            rescuing_ = true;
            data(lattice, frame, {p, kRescueSf, e_.s.ceiling}, uint8_t(index), rescueAt_, 0, true, radioFree, fs,
                 e_.s.firmwareLaunch ? &rescueLaunches_[p] : nullptr);
            rescuing_ = false;
            if (feedback_.bits[index]) {
                if (answered) ++feedback_.open;
                else feedback_.bits[index] = feedback_.needsEcho[index] = false;
                sent_[p] = frame;
                deadSpan_.rescued(p, frame);
                e_.nodes[p].stats.lastPoll = rescueAt_;
            }
        }
    }

    void frame(uint32_t lattice, uint32_t frame, double t, FrameStats& fs) {
        if (e_.s.wireV9) return spanFrame(lattice, frame, t, fs);
        if (e_.s.fixedDense) return denseFrame(lattice, frame, t, fs);
        const bool syncDue = !fixed_ || (frame - 1) % fixedStride_ == 0;
        if (!syncDue && !freeRunning_) return;
        const bool measured = e_.measure.contains(t);
        if (!fixed_ && e_.s.v8Pace && !pacer_.ready(lattice)) {
            fs.deferred = true;
            if (measured) ++e_.stats.deferred;
            return;
        }
        const auto prior = frame - feedback_.frame <= UINT8_MAX ? feedback_.count : uint8_t(0);
        const auto period = periodUs_;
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
            const bool useAnchor = freeRunning_ && !hears[p] && fixedAnchor(p, frame, syncStart, syncEnd);
            // launch() accounts for drift since the reference, so add only its phase here.
            const double offset = useAnchor ? node.anchor.start + (frame - node.anchor.lattice) * frameS_ - syncStart : 0;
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
            start += seconds(bf::slotUs(entry)) + (fixed_ ? seconds(e_.s.fixedGuardUs) : 0);
        }
    }

    Environment& e_;
    const Access access_;
    const bool fixed_, freeRunning_;
    // The channel changes once in 15 s for each frame length.
    const uint32_t periodUs_ = e_.s.wireV9 || e_.s.fixedDense ? ss::kFrameUs : kAdaptivePeriodUs, fadeFrames_ = kAdaptivePeriodUs / periodUs_;
    const double frameS_ = seconds(periodUs_);
    uint64_t anchorLifeUs(const Client& client) const { return e_.s.toldRescue ? std::max(bf::v10::rescueUntilUs(micros(client.driftBase)), kBeaconAnchorLifetimeUs) : anchorLifeUs_; }
    // fixed_launch: a packet of the dense calendar may be late by half of the guard that its slot has, beside the launch window.
    // The other half is for a next Client that is early. The slot has room for the launch window and the work after the packet.
    static_assert(bf::kDataSlotGuardUs >= kLaunchUs + bf::kRxWorkUs + kRetuneLeadUs);
    const uint32_t lateUs_ = e_.s.fixedLaunch ? e_.s.fixedGuardUs / 2 : 0;
    const uint64_t anchorLifeUs_ = std::max<uint64_t>(kBeaconAnchorLifetimeUs, micros(e_.s.lateRescue ? kLateUntilS : e_.s.fixedHoldS));  // Longer for a calendar and with rescue=2.
    std::array<Client, kPopulationLimit> clients_{};
    std::array<Peer, kPopulationLimit> peers_{};
    std::array<ds::Client, kPopulationLimit> demand_{};
    std::array<PositionHistory, kPopulationLimit> freshness_{};
    std::vector<Group> fixedGroups_;
    Feedback feedback_;
    std::array<uint32_t, kPopulationLimit> sent_{};  // Frame of the last slot in which a Client probably sent.
    std::array<uint32_t, kPopulationLimit> rescuedAt_{};  // Frame of the last DATA in a rescue slot, or 0.
    ds::Pacer pacer_;
    Span span_;
    ss::DeadSpan deadSpan_;
    bool collision_ = false;
    ds::LinkParams linkParams_ = ds::kLink;
    uint64_t tag_ = 0;
    uint32_t firstTick_ = 0, fixedStride_ = 1;
    uint16_t cursor_ = 0;
    uint8_t walkStart_ = 0, walkRound_ = 0;
    bool spare_ = true;  // Every Client with something to send got a slot in this frame.
    uint32_t turn_ = 0;
    double phase_ = 0;
};
