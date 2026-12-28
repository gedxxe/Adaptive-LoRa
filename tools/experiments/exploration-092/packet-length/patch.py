import re
p='<SCRATCH>/tree/src/common/protocol/span_schedule.h'
s=open(p).read()
def r(a,b,n=1):
    global s
    assert s.count(a)==n,(a,s.count(a)); s=s.replace(a,b)
r('#include <iterator>','#include <iterator>\n#include <cstdlib>\ninline double c1knob(const char* n){const char* v=std::getenv(n);return v?std::atof(v):0;}\n'
  'inline const bool kC1Pace=c1knob("C1_PACE"),kC1Pause=c1knob("C1_PAUSE"),kC1Per=c1knob("C1_PER"),kC1Turn=c1knob("C1_TURN"),kC1Short=c1knob("C1_SHORT");')
r('if (!place(table, f, order_[i])) late = true;','if (!place(table, f, order_[i]) && !(kC1Pace && resting(order_[i], f))) late = true;')
r('    bool announced(uint16_t p) const {','''    bool resting(uint8_t p, uint8_t f) const {
        const auto rest = spacing_[dataSf_[p] - phy::dataSf];
        return (sent_[p] && frame_ + f - sent_[p] < rest) || (has_[p] & near(f, rest));
    }
    bool announced(uint16_t p) const {''')
r('        others(table);\n        older(table);','        if (!(kC1Pause && best.pause)) { others(table); older(table); }')
r('if (repeat_ && announced(p)) {','if (repeat_ && announced(p) && (!kC1Per || (clients_[p].flags & ds::Client::kPeriod))) {')
r('const auto p = uint8_t((i + frame_) % count_);','const auto p = uint8_t((i + (kC1Turn ? turn_ * 37u + f * 11u : frame_)) % count_);')
r('(table.complete && frames <= kShortSpan)','(table.complete && frames <= kShortSpan && !kC1Short)')
open(p,'w').write(s)
p='<SCRATCH>/tree/tools/experiments/engine/v8_schedule.inc'
s=open(p).read()
r('ds::linkAnswer(peer.link, float(snr), entry.sf','ds::linkAnswer(peer.link, float(e_.s.wireV9 && c1Snr_ ? std::round(4 * (snr + c1Snr_ * frameStream(e_.seed, 200, p, lattice).normal())) / 4 : snr), entry.sf')
r('    Environment& e_;\n    const Access access_;','    const double c1Snr_ = c1knob("C1_SNR"), c1Len_ = c1knob("C1_LEN");\n    double c1Bytes_ = 115;\n    Environment& e_;\n    const Access access_;')
r('!e_.control(p, lattice, node.link.channelSnr(e_.seed, p, lattice / fadeFrames_), BEACON_RX, EXTRA_BEACON_LOSS)) return false;',
 '!e_.control(p, lattice, node.link.channelSnr(e_.seed, p, lattice / fadeFrames_), BEACON_RX, EXTRA_BEACON_LOSS, c1Len_ ? packet.duration() / 0.615 : 1)) return false;')
open(p,'w').write(s)
p='<SCRATCH>/tree/tools/experiments/engine/environment.h'
s=open(p).read()
r('uint8_t sf, double snr) {','uint8_t sf, double snr, double blocks = 1) {')
r('client, frame).unit() < probability;','client, frame).unit() < (blocks == 1 ? probability : std::pow(probability, blocks));')
open(p,'w').write(s)
p='<SCRATCH>/tree/tools/experiments/engine/lora_experiment.cpp'
s=open(p).read()
r('uint64_t purpose, uint64_t extra) const {\n        return heard(seed, frame, p, purpose, kControlSf, snr) &&','uint64_t purpose, uint64_t extra, double blocks = 1) const {\n        return heard(seed, frame, p, purpose, kControlSf, snr, blocks) &&')
open(p,'w').write(s)
