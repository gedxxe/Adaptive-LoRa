    // Lease prototype, included in V8Scheduled. MODEL only, no firmware has it. A grant gives a Client a place in the
    // frames first + ceil(j * step / 16), j = 0 .. uses - 1. The Client uses it while it has heard a Beacon within the
    // last v9_lease_s, also if it missed the present one. A new grant replaces the old one.
    // Gateway rule: a place stays blocked until its last use has passed, or DATA proves that the Client has a newer
    // grant or a new boot. So two Clients never own one place.
    static constexpr unsigned kGrantBits = 40;  // Position 7, SF 2, first frame 8, step 12, place 7, uses 4.
    static constexpr unsigned kLeaseHeader = 10;  // Grants 4, length of the leased part 5, one flag for the leased ACK.
    static constexpr uint32_t kPlaceUs = 32000, kNoUse = UINT32_MAX;
    struct Lease {
        uint32_t first = 0, place = 0, length = 0;  // place: start in us after the grid time of the frame.
        uint16_t step = 0, uses = 0;
        uint8_t sf = 0, delay = 0;
        bool paced = false;  // The Client limit, not the period, sets the step.
        uint32_t at(unsigned j) const { return first + (j * step + 15) / 16; }
        uint32_t last() const { return at(uses - 1u); }
        // The first use in this frame or later.
        uint32_t next(uint32_t frame) const {
            if (!uses || last() < frame) return kNoUse;
            if (frame <= first) return first;
            for (unsigned j = (frame - first) * 16 / step > 1 ? (frame - first) * 16 / step - 1 : 0; j < uses; ++j)
                if (at(j) >= frame) return at(j);
            return kNoUse;
        }
        bool in(uint32_t frame) const { return next(frame) == frame; }
        bool same(const Lease& x) const {
            return first == x.first && place == x.place && step == x.step && uses == x.uses && sf == x.sf;
        }
    };
    struct LeasePeer {
        Lease now;
        std::vector<Lease> old;  // Replaced, and perhaps still in use by a Client that missed the change.
        bool proved = false, wanted = false, ready = false, again = false;
        uint32_t baseDue = 0;
        uint16_t baseRecord = 0, records = 0;
        float period = 0;
    };
    struct Holder {
        Lease lease;
        uint32_t boot = 0;
        size_t session = 0;
    };
    struct LeasePlan {
        std::array<LeasePeer, kPopulationLimit> leases;
        ss::Standing standing;
        std::vector<std::pair<uint8_t, Lease>> grants;
        bool used = false;  // The Beacon has the fields of the leases and the frames their layout.
        unsigned wish = 0, fail = 0, why[5]{};
    };

    bool leasing() const { return e_.s.v9LeaseS > 0; }
    // The Client counts from the start of a Beacon that is up to v9_lease_s old and that started up to one launch window
    // after its grid time.
    uint32_t leasedSlotUs(uint8_t sf) const {
        return bf::slotUs({0, sf, e_.s.ceiling}) + bf::kBeaconLaunchUs +
            uint32_t(2 * e_.s.v9LeaseS * kClockDriftPpm);
    }
    uint32_t leaseEndUs() const {
        return ss::kFrameUs - bf::kTailUs - bf::kPrepareUs - bf::kBeaconLaunchUs - ss::kReserved * ss::reservedSlotUs(e_.s.ceiling);
    }
    // The longest Beacon always fits before the leased places.
    static uint32_t leaseStartUs() { return bf::kBeaconLaunchUs + airAtSf(kRadioPacketLimit, kControlSf) + bf::kVerifyGapUs; }
    static uint32_t slack(uint32_t step) { return std::clamp<uint32_t>(step / 128, 2, 8); }

    bool holds(uint8_t p, double at) const {
        const auto& h = held_[p];
        const auto& client = clients_[p];
        const auto& anchor = e_.nodes[p].anchor;
        return h.lease.uses && client.anchored && h.boot == client.boot && client.resetBoot == e_.nodes[p].boot &&
            h.session == anchor.session && anchor.session == e_.gatewayRestarts + 1 && at - anchor.acceptedAt < e_.s.v9LeaseS;
    }
    // A sample waits for the leased place if that comes soon.
    bool leaseSoon(uint8_t p, uint32_t frame, double at) const {
        if (!holds(p, at)) return false;
        const auto next = held_[p].lease.next(frame);
        return next != kNoUse && next - frame <= slack(held_[p].lease.step) + 1;
    }

    void learnPeriod(uint8_t p, uint16_t record, bool sameStream, uint8_t next) {
        auto& x = leases_[p];
        if (next == ds::kNoHint || next == ds::kFarHint) return;
        const auto count = uint16_t(record - x.baseRecord);
        if (!sameStream || !x.baseDue || !count || count >= 0x8000) {
            x.baseDue = demand_[p].nextDue;
            x.baseRecord = record;
            x.records = 0;
            return;
        }
        x.records = count;
        x.period = float(demand_[p].nextDue - x.baseDue) / count;
    }

    // DATA of this Client arrived. One bit of it says whether the Client holds a lease.
    void leaseHeard(uint8_t p, uint32_t frame, uint16_t slot) {
        auto& x = leases_[p];
        x.ready = clients_[p].confirmed;
        if (slot < kLeaseBase) {
            const auto& h = held_[p];
            if (x.now.uses && !(h.lease.uses && h.boot == clients_[p].boot && h.session == e_.nodes[p].anchor.session)) {
                x.wanted = true;
                x.old.clear();  // The Client said that it holds none.
                x.now = {};
                x.proved = false;
            }
            return;
        }
        const bool current = x.now.in(frame) && current_;
        const bool same = std::any_of(x.old.begin(), x.old.end(), [&](const Lease& o) { return o.in(frame) && o.place == x.now.place && o.sf == x.now.sf; });
        if (!current) x.wanted = true;  // It missed the change.
        else if (!same) x.proved = true, x.old.clear();
    }

    // Before a Beacon: what the leases take from each frame, which Clients need a slot of the table beside
    // them, and new grants.
    void planLeases(LeasePlan& plan, uint32_t frame, ss::Feedback& back) {
        plan.leases = leases_;
        const auto count = e_.s.clients;
        const auto standing = [&] {
            return feedback_.leased || std::any_of(plan.leases.begin(), plan.leases.end(), [](const LeasePeer& x) { return x.now.uses || !x.old.empty(); });
        };
        // The ACK of leased slots: the positions of the Clients with a leased place since the last Beacon that gave no
        // DATA, or one bit for each registered Client. The Gateway listens in all places that a Client may use, so a Client
        // that sent in one and is not in the list knows that its DATA arrived.
        std::array<uint8_t, kPopulationLimit> seen{};
        for (unsigned i = 0; i < feedback_.leased; ++i) {
            auto& s = seen[feedback_.positions[kLeaseBase + i]];
            s |= feedback_.bits[kLeaseBase + i] ? 1 : 2;
        }
        for (unsigned i = 0; i < feedback_.leased; ++i)
            if (seen[feedback_.positions[kLeaseBase + i]] != 1) feedback_.bits[kLeaseBase + i] = false;
        const auto missing = unsigned(std::count_if(seen.begin(), seen.begin() + count, [](uint8_t s) { return s > 1; }));
        const unsigned ack = feedback_.leased ? std::min<unsigned>(count, 7 + 7 * missing) : 0;

        std::vector<std::pair<uint32_t, uint8_t>> wish;
        for (uint16_t p = 0; p < count; ++p) {
            auto& x = plan.leases[p];
            if (x.now.uses && x.now.last() < frame) x.now = {}, x.proved = false;
            x.old.erase(std::remove_if(x.old.begin(), x.old.end(), [&](const Lease& o) { return o.last() < frame; }), x.old.end());
            const auto& c = demand_[p];
            if (!x.ready || x.records < 2 || (c.duePolls && !x.now.uses) || !c.knownDue() || c.silent()) continue;
            const float period = std::max(x.period, 1.0f);
            x.again = false;
            bool renew = false;  // It ends soon and holds until then.
            if (x.now.uses) {
                if (peers_[p].link.sf > x.now.sf) x.wanted = true, ++plan.why[0];
                // The next sample is known and the place comes too early or too late for it.
                if (!x.now.paced && bf::later(c.nextDue, frame)) {
                    const auto use = x.now.next(c.nextDue);
                    if (use != kNoUse && use - c.nextDue > slack(x.now.step) + 1) x.wanted = true, ++plan.why[1];
                }
                if (x.now.last() - frame < 40 && x.now.last() - frame < 3 * period) renew = true, ++plan.why[2];
                if (!x.wanted && !x.proved && c.duePolls && x.now.first < frame) x.wanted = x.again = true, ++plan.why[3];
            } else x.wanted = true, ++plan.why[4];
            if (x.wanted || renew) wish.push_back({uint32_t(period * 16), uint8_t(p)});
        }
        plan.wish = unsigned(wish.size());
        std::sort(wish.begin(), wish.end());
        const auto fits = [&](unsigned grants, unsigned entries) {
            auto b = back;
            b.extra = uint16_t(kLeaseHeader + ack + kGrantBits * grants);
            const auto bits = ss::tableBits(entries, 0);
            return ss::beaconBytes(bits, ss::kMaxFrames, b) <= kRadioPacketLimit && spacing(ss::beaconAir(bits, ss::kMaxFrames, b)) <= ss::kMaxFrames;
        };
        while (back.echoes && !fits(0, 1)) --back.echoes;
        back.extra = standing() ? uint16_t(kLeaseHeader + ack) : 0;
        plan.used = standing();
        if (plan.used) setStanding(plan, frame);
        // The price rule: a lifetime beyond the span is given only if no span with one slot for each entry serves
        // every known sample, the case in which entries repeat (ADR-118).
        if (!wish.empty() && e_.s.v9LeasePrice) {
            auto rules = e_.s.v9Rules;
            rules.repeat = rules.repeat && e_.s.v9LeasePrice == 3;
            rules.standing = plan.used ? &plan.standing : nullptr;
            if (e_.s.v9LeasePrice == 2) rules.maxFrames = std::min(rules.maxFrames, ss::kShortSpan);
            ss::Table table;
            buildTable(table, frame, back, rules);
            if (table.complete) wish.clear();
        }
        if (!wish.empty()) {
            std::map<uint32_t, std::vector<std::array<uint32_t, 3>>> busy;
            const auto horizon = uint32_t(e_.s.v9LeaseTermS / frameS_);
            const auto block = [&](const Lease& l, uint8_t p) {
                // The rhythm goes on after the last use, so that a renewal can keep the place.
                for (unsigned j = 0; l.at(j) < frame + horizon; ++j) if (l.at(j) >= frame) busy[l.at(j)].push_back({l.place, l.place + l.length, p});
            };
            for (uint16_t p = 0; p < count; ++p) {
                if (plan.leases[p].now.uses) block(plan.leases[p].now, uint8_t(p));
                for (const auto& o : plan.leases[p].old)
                    for (unsigned j = 0; j < o.uses; ++j) if (o.at(j) >= frame) busy[o.at(j)].push_back({o.place, o.place + o.length, uint8_t(p)});
            }
            uint32_t rhythm = std::max(64u, wish.front().first);  // Shortest step of all, in sixteenths.
            for (uint16_t p = 0; p < count; ++p) if (plan.leases[p].now.uses) rhythm = std::min<uint32_t>(rhythm, plan.leases[p].now.step);
            for (const auto& w : wish) {
                if (plan.grants.size() >= e_.s.v9LeaseGrants || !fits(unsigned(plan.grants.size()) + 1, 4)) break;
                Lease lease;
                auto& known = plan.leases[w.second];
                if (known.again && known.now.step % 16 == 0 && known.now.next(frame) != kNoUse) {
                    // The Client probably missed the grant. The same places once more.
                    known.wanted = false;
                    lease = known.now;
                    while (lease.first < frame) lease.first += lease.step / 16, --lease.uses;
                    plan.grants.push_back({w.second, lease});
                    continue;
                }
                if (!findLease(lease, plan.leases[w.second], w.second, frame, busy, rhythm)) { ++plan.fail; continue; }
                auto& x = plan.leases[w.second];
                if (x.now.uses) x.old.push_back(x.now);
                x.now = lease;
                x.proved = x.wanted = false;
                block(lease, w.second);
                plan.grants.push_back({w.second, lease});
            }
        }
        if (plan.grants.empty()) return;
        plan.used = true;
        back.extra = uint16_t(kLeaseHeader + ack + kGrantBits * plan.grants.size());
        setStanding(plan, frame);
    }

    void setStanding(LeasePlan& plan, uint32_t frame) {
        const auto count = e_.s.clients;
        auto& st = plan.standing;
        st = {};
        std::fill(std::begin(st.roomUs), std::end(st.roomUs), leaseEndUs() - leaseStartUs());
        for (uint16_t p = 0; p < count; ++p) {
            const auto& x = plan.leases[p];
            const auto occupy = [&](const Lease& l) {
                for (auto use = l.next(frame); use != kNoUse && use < frame + ss::kMaxFrames; use = l.next(use + 1)) {
                    // The Beacon tells the length in steps of 128 ms.
                    const auto length = (l.place + l.length - leaseStartUs() + 127999) / 128000 * 128000;
                    st.usedUs[use - frame] = std::max(st.usedUs[use - frame], length);
                    if (st.active[p]) st.uses[p] |= uint32_t{1} << (use - frame);
                }
            };
            st.need[p] = st.sooner[p] = ss::Standing::kNone;
            const auto& c = demand_[p];
            st.active[p] = x.now.uses && !x.wanted && c.knownDue() && !c.silent() && x.now.next(std::max(c.nextDue, frame)) != kNoUse;
            if (x.now.uses) occupy(x.now);
            for (const auto& o : x.old) occupy(o);
            if (!st.active[p]) continue;
            demand_[p].lastTurn = uint16_t(turn_);  // A standing place is an assignment.
            if (x.now.paced) continue;
            const auto due = std::max(c.nextDue, frame);
            const auto use = x.now.next(due);
            if (use > due) st.sooner[p] = int16_t(std::min<uint32_t>(due - frame, ss::Standing::kNone));
            if (use - due > slack(x.now.step) + 1) {
                const auto rest = uint32_t(clientSpacing(bf::dataAir(e_.s.ceiling, dataSf(uint8_t(p)))));
                if (use >= due + rest) {
                    st.need[p] = int16_t(std::min<uint32_t>(due - frame, ss::Standing::kNone));
                    st.until[p] = int16_t(std::min<uint32_t>(use - rest - frame, ss::Standing::kNone));
                }
            }
        }
        // A frame without a leased place and without a Beacon is free for the table from its start.
        for (unsigned f = 1; f < ss::kMaxFrames; ++f) if (!st.usedUs[f]) st.roomUs[f] = leaseEndUs() - bf::kVerifyGapUs - bf::kBeaconLaunchUs;
    }

    bool findLease(Lease& lease, const LeasePeer& x, uint8_t p, uint32_t frame,
                   const std::map<uint32_t, std::vector<std::array<uint32_t, 3>>>& busy, uint32_t rhythm) const {
        const auto& c = demand_[p];
        lease.sf = std::max(peers_[p].link.sf, uint8_t(dataSf(p)));
        lease.length = leasedSlotUs(lease.sf);
        const auto rest = uint32_t(clientSpacing(bf::dataAir(e_.s.ceiling, lease.sf)));
        const auto step = uint32_t(std::ceil(x.period * 16 - 0.05f));
        lease.step = uint16_t(std::max(step, 16 * rest));
        lease.paced = lease.step > step;
        if (lease.step < 16 || lease.step >= 4096) return false;
        uint32_t from = std::max(frame, sent_[p] ? sent_[p] + rest : frame);
        uint32_t due = c.nextDue;
        if (lease.paced) due = std::max(due, from);
        else for (unsigned j = 1; due < from; ++j) due = c.nextDue + (j * step + 15) / 16;
        // The error of the learned period grows with each use, so the first terms are short.
        const auto term = std::min<unsigned>(unsigned(e_.s.v9LeaseTermS / frameS_ * 16 / lease.step), 4u * x.records);
        // It has to save at least twice its bits: an entry has 10 for one slot, or 16 for all slots of a span.
        const auto each = std::max(1u, unsigned(ss::kMaxFrames) * 16 / lease.step);
        const auto least = each > 1 ? (2 * kGrantBits * each + 15) / 16 : 2 * kGrantBits / 10;
        unsigned most = 1;
        while (most * 2 <= std::min(term, 1u << 14)) most *= 2;
        for (; most >= least; most /= 2) {
            lease.uses = uint16_t(most);
            if (findPlace(lease, p, frame, due, busy, rhythm)) return true;
        }
        return false;
    }

    bool findPlace(Lease& lease, uint8_t p, uint32_t frame, uint32_t due,
                   const std::map<uint32_t, std::vector<std::array<uint32_t, 3>>>& busy, uint32_t rhythm) const {
        // A frame of delay costs age, a late place too, and it takes time from the other slots. Places in the rhythm of the
        // shortest step leave whole columns free for Clients with that step.
        double best = 1e9;
        const auto step0 = lease.step;
        for (uint8_t delay = 0; delay <= std::min(8, step0 / 256); ++delay) {  // At most 1/16 of the period.
            auto trial = lease;
            trial.first = due + delay;
            trial.delay = delay;
            if (trial.first - frame > 255) break;
            std::vector<std::array<uint32_t, 2>> taken;
            std::vector<uint32_t> starts{leaseStartUs()};
            for (unsigned j = 0; j < trial.uses; ++j) {
                const auto it = busy.find(trial.at(j));
                if (it == busy.end()) continue;
                for (const auto& b : it->second) {
                    if (b[2] == p) continue;
                    taken.push_back({b[0], b[1]});
                    starts.push_back(leaseStartUs() + (b[1] - leaseStartUs() + kPlaceUs - 1) / kPlaceUs * kPlaceUs);
                }
            }
            std::sort(starts.begin(), starts.end());
            starts.erase(std::unique(starts.begin(), starts.end()), starts.end());
            for (const auto place : starts) {
                const auto end = place + trial.length;
                if (end > leaseEndUs()) break;
                if (std::any_of(taken.begin(), taken.end(), [&](const auto& b) { return b[0] < end && place < b[1]; })) continue;
                double alone = 0;
                if (trial.step >= 2 * rhythm) {
                    for (int i = -3; i <= 3; ++i) {
                        const auto it = i ? busy.find(trial.first + uint32_t(i * int(rhythm / 16))) : busy.end();
                        alone += i && (it == busy.end() || std::none_of(it->second.begin(), it->second.end(), [&](const auto& b) { return b[0] < end && place < b[1]; }));
                    }
                }
                const double cost = 16.0 * delay / step0 + 0.02 * seconds(place - leaseStartUs()) + 0.03 * alone / 6;
                if (cost < best) best = cost, lease = trial, lease.place = place;
            }
        }
        return best < 1e9;
    }

    // The leased places of one frame, in every frame, with or without a table.
    void leasedSlots(uint32_t lattice, uint32_t frame, double t, FrameStats& fs) {
        struct Use { uint32_t place, end; uint8_t p, sf; bool now; };
        std::vector<Use> uses;
        for (uint16_t p = 0; p < e_.s.clients; ++p) {
            const auto& x = leases_[p];
            if (x.now.uses && x.now.in(frame)) uses.push_back({x.now.place, x.now.place + x.now.length, uint8_t(p), x.now.sf, true});
            for (const auto& o : x.old)
                if (o.in(frame) && !(x.now.in(frame) && o.place == x.now.place && o.sf == x.now.sf)) uses.push_back({o.place, o.place + o.length, uint8_t(p), o.sf, false});
            // The invariant: what a Client uses is a place that the Gateway keeps for it.
            if (holds(uint8_t(p), t) && held_[p].lease.in(frame) &&
                std::none_of(uses.begin(), uses.end(), [&](const Use& u) { return u.p == p && u.place == held_[p].lease.place && u.sf == held_[p].lease.sf; }))
                throw std::runtime_error("a Client uses a lease that the Gateway does not hold");
        }
        std::sort(uses.begin(), uses.end(), [](const Use& a, const Use& b) { return a.place < b.place; });
        double radioFree = 0;
        for (size_t i = 0; i < uses.size(); ++i) {
            const auto& u = uses[i];
            for (size_t k = 0; k < i; ++k)
                if (uses[k].p != u.p && uses[k].end > u.place) throw std::runtime_error("two Clients own one place");
            const double start = t + seconds(u.place);
            const auto& h = held_[u.p].lease;
            const bool sends = holds(u.p, start) && h.in(frame) && h.place == u.place && h.sf == u.sf &&
                clients_[u.p].sentFrame != frame;  // At most one packet in a frame.
            const bool listed = feedback_.leased < kLeaseUses;
            const auto index = uint16_t(kLeaseBase + (listed ? feedback_.leased : kLeaseUses - 1u));
            if (listed) ++feedback_.leased;
            feedback_.positions[index] = u.p;
            ++peers_[u.p].opportunity;
            current_ = u.now;
            data(lattice, frame, {u.p, u.sf, e_.s.ceiling}, index, start, 0, sends, radioFree, fs);
            if (!listed) feedback_.bits[index] = false;
            const auto& state = demand_[u.p];
            const bool answered = state.answered() && state.lastAnswer == frame;
            const bool due = state.knownDue() && state.due(frame);
            if (!answered && u.now) ds::poll(demand_[u.p], frame, turn_, false, e_.s.v8Hint, 0);
            if (answered || (due && u.now)) sent_[u.p] = frame;
            if (e_.measure.contains(t)) {
                ++e_.stats.polled;
                e_.stats.polledAbsent += e_.nodes[u.p].link.absent(t);
            }
            e_.nodes[u.p].stats.lastPoll = t;
        }
    }
    bool current_ = false;
