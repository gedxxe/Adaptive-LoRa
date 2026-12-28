import re,sys
R='<SCRATCH>/tree/tools/experiments/engine/'
def sub(f,pairs):
    s=open(R+f).read()
    for a,b in pairs:
        assert s.count(a)>=1,(f,a[:60],s.count(a)); assert s.count(a)==1,(f,a[:60],s.count(a))
        s=s.replace(a,b)
    open(R+f,'w').write(s)
sub('scenario.h',[
("enum class Traffic {","""// ---- audit knobs of reviewer C6 (scratch copy only)
struct X { double fade=1,width=0.75,thr=0,dataLoss=0,jamShare=0,jamBurst=0.5,syncS=0,sfExp=0,guardUs=0,anchorS=3600,tailUs=0,csma=0; int cal=0,lenPer=0,stagger=0,multi=1; } x;
enum class Traffic {"""),
('    s.liveMetrics = integer(file.take("live_metrics"','''    x.fade=real(file.take("x_fade","1"),"x_fade"); x.width=real(file.take("x_width","0.75"),"x_width"); x.thr=real(file.take("x_thr","0"),"x_thr",-20,20);
    x.dataLoss=real(file.take("x_data_loss","0"),"x_data_loss"); x.jamShare=real(file.take("x_jam","0"),"x_jam"); x.jamBurst=real(file.take("x_jam_burst","0.5"),"x_jam_burst");
    x.syncS=real(file.take("x_sync_s","0"),"x_sync_s"); x.sfExp=real(file.take("x_sf_exp","0"),"x_sf_exp"); x.guardUs=real(file.take("x_guard_us","0"),"x_guard_us");
    x.anchorS=real(file.take("x_anchor_s","3600"),"x_anchor_s"); x.tailUs=real(file.take("x_tail_us","0"),"x_tail_us"); x.csma=real(file.take("x_csma","0"),"x_csma");
    x.cal=int(integer(file.take("x_cal","0"),"x_cal",0,1)); x.lenPer=int(integer(file.take("x_len_per","0"),"x_len_per",0,1)); x.stagger=int(integer(file.take("x_stagger","0"),"x_stagger",0,1));
    x.multi=int(integer(file.take("x_multi","1"),"x_multi",0,1));
    s.liveMetrics = integer(file.take("live_metrics"'''),
])
sub('environment.h',[
("next_ = Stream(seed, PHASE, client).unit() * period;",
 "{ next_ = Stream(seed, PHASE, client).unit() * period; if (x.stagger) next_ = std::fmod(client * 0.6180339887498949, 1.0) * period; }"),
("return margin_ + frameStream(seed, SHADOW, client, frame).normal();","return margin_ + x.fade * frameStream(seed, SHADOW, client, frame).normal();"),
("bool heard(uint64_t seed, uint32_t frame, uint16_t client, uint64_t purpose, uint8_t sf, double snr) {\n    const double probability = 1 / (1 + std::exp((kDecodeThreshold[sf - kBaseSf] - snr) / kDecodeWidth));",
"""bool heard(uint64_t seed, uint32_t frame, uint16_t client, uint64_t purpose, uint8_t sf, double snr, double length = 1) {
    double probability = 1 / (1 + std::exp((kDecodeThreshold[sf - kBaseSf] + x.thr - snr) / x.width));
    if (x.lenPer) probability = std::pow(probability, length);
    if (purpose == DATA_RX) probability *= 1 - x.dataLoss;"""),
])
sub('lora_experiment.cpp',[
("    bool control(uint16_t p, uint32_t frame, double snr, uint64_t purpose, uint64_t extra) const {\n        return heard(seed, frame, p, purpose, kControlSf, snr) &&",
"""    // External interference: bursts of x.jamBurst s, Poisson starts, busy for x.jamShare of the time, heard by all radios.
    mutable std::vector<std::pair<double, double>> jam; mutable bool jamReady = false;
    bool jammed(double a, double b) const {
        if (!x.jamShare) return false;
        if (!jamReady) {
            Stream rng(seed, 200, 0);
            const double gap = x.jamBurst * (1 - x.jamShare) / x.jamShare;
            for (double t = rng.exponential(gap); t < measure.end; ) { jam.push_back({t, t + x.jamBurst}); t += x.jamBurst + rng.exponential(gap); }
            jamReady = true;
        }
        auto it = std::upper_bound(jam.begin(), jam.end(), std::make_pair(a, kNever));
        if (it != jam.begin() && std::prev(it)->second > a) return true;
        return it != jam.end() && it->first < b;
    }
    bool control(uint16_t p, uint32_t frame, double snr, uint64_t purpose, uint64_t extra, double length = 1.4) const {
        return heard(seed, frame, p, purpose, kControlSf, snr, length) &&"""),
("if (packet.complete) add({packet.end, EventKind::FINISH,","if (e_.jammed(packet.start, packet.end)) signal.captured = false;\n        if (packet.complete) add({packet.end, EventKind::FINISH,"),
("                if (signal.packet.end <= event.at) launch(event, lattice, fs);",
"""                if (x.csma) {
                    double busy = 0;
                    for (uint16_t q = 0; q < e_.s.clients; ++q) {
                        if (q == event.position || signals_[q].packet.end <= event.at) continue;
                        const auto a = std::min(q, event.position), b = std::max(q, event.position);
                        if (Stream(e_.seed, 210 + a, b).unit() < x.csma) busy = std::max(busy, signals_[q].packet.end);
                    }
                    if (busy) { auto later = event; later.at = event.at + 0.05 + csma_.unit() * 2.0; add(later); return; }
                }
                if (signal.packet.end <= event.at) launch(event, lattice, fs);"""),
("    double beaconEnd_ = 0;\n","    double beaconEnd_ = 0;\n    Stream csma_{e_.seed, 201, 0};\n"),
])
sub('v8_schedule.inc',[
("            if (e_.s.fixedPhase) phaseCalendar();","            if (x.cal) continuousCalendar();\n            else if (e_.s.fixedPhase) phaseCalendar();"),
("            cadence.sent(0, bf::beaconAir(0, 0, 0), pace.windowUs, pace.limitUs, pace.reserveUs);\n            fixedStride_ = 1;",
"            cadence.sent(0, bf::beaconAir(0, 0, 0), pace.windowUs, pace.limitUs, pace.reserveUs, periodUs_);\n            fixedStride_ = 1;"),
("            while (!cadence.ready(fixedStride_)) ++fixedStride_;\n","            while (!cadence.ready(fixedStride_)) ++fixedStride_;\n            if (x.cal) { fixedStride_ = std::max<uint32_t>(fixedStride_, uint32_t(std::ceil(x.syncS / frameS_))); layContinuous(); }\n"),
("    // Slots in proportion to period^-w, spread evenly:",
"""    // C6: a calendar without empty time. Frames of 7.5 s, time for the sync only in frames with a sync, a Client may have
    // more than one slot in a frame, slots in proportion to period^-w * slot^-v.
    struct Place { uint16_t p; double at; };
    std::vector<std::vector<Place>> places_;
    void continuousCalendar() {}
    void layContinuous() {
        const auto frames = unsigned(e_.measure.end / frameS_) + 1;
        std::vector<std::pair<double, uint16_t>> turns;
        std::vector<double> step(e_.s.clients), length(e_.s.clients);
        for (uint16_t p = 0; p < e_.s.clients; ++p) {
            length[p] = seconds(bf::slotUs({uint8_t(p), e_.nodes[p].config.sf, e_.s.ceiling})) + x.guardUs / 1e6;
            step[p] = std::pow(e_.nodes[p].config.period, e_.s.fixedWeight) * std::pow(length[p], x.sfExp);
            turns.push_back({step[p] * (p + 1) / e_.s.clients, p});
        }
        places_.assign(frames, {});
        for (unsigned f = 0; f < frames; ++f) {
            const bool sync = f % fixedStride_ == 0, before = (f + 1) % fixedStride_ == 0;
            double at = sync ? seconds(bf::beaconAir(0, 0, 0) + bf::kVerifyGapUs) : 0;
            const double stop = frameS_ - (before ? seconds(bf::kTailUs + bf::kPrepareUs + kBeaconLaunchUs) : x.tailUs / 1e6);
            std::vector<bool> used(e_.s.clients);
            for (;;) {
                std::sort(turns.begin(), turns.end());
                bool placed = false;
                for (auto& turn : turns) {
                    const auto p = turn.second;
                    if (at + length[p] > stop || (!x.multi && used[p])) continue;
                    places_[f].push_back({p, at});
                    at += length[p];
                    turn.first += step[p];
                    used[p] = placed = true;
                    break;
                }
                if (!placed) break;
            }
        }
    }
    double contFree_ = 0;
    void continuousFrame(uint32_t lattice, uint32_t frame, double t, FrameStats& fs) {
        const bool sync = (frame - 1) % fixedStride_ == 0;
        const auto air = bf::beaconAir(0, 0, 0);
        const auto packet = sync ? sendBeacon(lattice, t, air, fs) : Packet{};
        std::array<bool, kPopulationLimit> hears{};
        if (packet.complete) {
            for (uint16_t p = 0; p < e_.s.clients; ++p) hears[p] = hearBeacon(p, lattice, frame, packet, bf::Beacon{});
            contFree_ = packet.end + seconds(kRetuneLeadUs);
        }
        feedback_ = {};
        feedback_.frame = frame;
        for (const auto& place : places_[(frame - 1) % places_.size()]) {
            auto& node = e_.nodes[place.p];
            const double start = t + place.at;
            const bool useAnchor = !hears[place.p] && fixedAnchor(uint8_t(place.p), frame, t, t + seconds(air)) &&
                start - node.anchor.acceptedAt < x.anchorS;
            const double offset = useAnchor ? node.anchor.start + (frame - node.anchor.lattice) * frameS_ - t : 0;
            data(lattice, frame, {uint8_t(place.p), node.config.sf, e_.s.ceiling}, 0, start, offset, hears[place.p] || useAnchor, contFree_, fs);
            node.stats.lastPoll = t;
        }
    }

    // Slots in proportion to period^-w, spread evenly:"""),
("        if (e_.s.wireV9) return spanFrame(lattice, frame, t, fs);","        if (e_.s.wireV9) return spanFrame(lattice, frame, t, fs);\n        if (x.cal) return continuousFrame(lattice, frame, t, fs);"),
("e_.s.wireV9 ? ss::kFrameUs : kAdaptivePeriodUs,","e_.s.wireV9 || x.cal ? ss::kFrameUs : kAdaptivePeriodUs,"),
("BEACON_RX, EXTRA_BEACON_LOSS)) return false;","BEACON_RX, EXTRA_BEACON_LOSS, packet.duration() / seconds(bf::dataAir(32, kControlSf))) || e_.jammed(packet.start, packet.end)) return false;"),
("            !heard(e_.seed, lattice, p, DATA_RX, entry.sf, snr)) return;","            !heard(e_.seed, lattice, p, DATA_RX, entry.sf, snr, (49.0 + sample.bytes) / 81) || e_.jammed(packet.start, packet.end)) return;"),
])
