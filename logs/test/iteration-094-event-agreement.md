# Iteration 094: event agreement of firmware and engine

2026-12-29, macOS arm64, Apple clang 21.0.0, `-O2`. Evidence `HOST_SM` for the firmware on virtual boards, `MODEL` for the engine. No board.

**Case `128-60`.** 128 Clients, one 32 B sample each 60 s, 1 % limit, no loss, no clock error, only the newest sample, Adaptive Mode, cold start.

**Method.** Scratch copies of `test_virtual_bench` and of the engine write each Beacon and each DATA. `G1_SHARED=1` gives both the same sampling phases and the same draws for the wait and the choice of an open slot. `G1_FIX` is a sum of bits, and each bit gives the engine one property of the firmware or of its test channel. A Beacon counts as equal if its frame, airtime, span, entries, list form and feedback are equal, a DATA packet if frame, Client, kind and number of a table slot, SF, confirmation and fate are equal. The number of an open slot is not compared.

| Bit | Property | Age with the bit / without |
|---:|---|---|
| 1 | Airtime of a Beacon checked 0.62 s before its launch (ERR-249) | 1.0069 +-0.0030 |
| 2 | Random wait drawn in a rescue frame without an open slot (ERR-248) | 1.0043 +-0.0034 |
| 4 | Sample for an open slot fixed 20 ms earlier | 1.0011 +-0.0021 |
| 8 | Sample fixed at the launch and not 40 ms before | 1.0004 +-0.0016 |
| 16 | Each packet before the confirmation needs its own echo (ERR-250) | 0.9979 +-0.0030 |
| 32 | Test channel: the charge runs until the loop sees the end of TX, up to 8 ms more | 1.0069 +-0.0030 |
| 64 | Test channel: start in the middle of the clock room, on a grid of 4 ms | not sized alone |
| 127 | All | 1.0096 +-0.0042 |

The ages are of the first hour, `MODEL`, 400 paired seeds (3001 to 3400), pointwise 95 % intervals. Bits 1 and 32 do not add up, because either one delays the same Beacon. From 1 h to 3 h bits 1, 2, 4, 8, 16 and 32 together give 0.9996 +-0.0029 (60 seeds).

**Result before the repairs**, code of `5a90093`, all bits:

| Seed | Time | Events, firmware / engine | Packets with another label | Age, firmware / engine |
|---:|---:|---:|---:|---:|
| 1 | 1 h | 5,153 / 5,153 | 1 | 4.3602 / 4.3610 |
| 2 | 1 h | 5,148 / 5,148 | 2 | 4.2056 / 4.2065 |
| 3 | 1 h | 5,137 / 5,137 | 1 | 4.3955 / 4.3964 |
| 4 | 1 h | 5,165 / 5,165 | 0 | 4.3172 / 4.3180 |
| 1 | 3 h | 19,433 / 19,433 | 1 | 2.1737 / 2.1746 |
| 2 | 3 h | 19,434 / 19,434 | 2 | 2.1188 / 2.1197 |

The packets with another label went out in a pause without a table, where the Gateway does not take them. The engine calls them collided. `cmp.py` leaves out the last 60 s of a run.

**Result after the repairs**, code of `f706814`, 1 h. ERR-248 and ERR-249 are repaired in the firmware and ERR-250 in the engine, so bits 1, 2 and 16 are gone.

| Seed | Bits | Events, firmware / engine | Result |
|---:|---|---:|---|
| 1 | 32 + 64 | 5,066 / 5,066 | The same except three packets of one Client, and the label of one packet in a pause |
| 2 | 32 + 64 | 5,147 / 5,177 | The same up to 1,231 s. Then a sample falls between the two cut-off times (bits 4 and 8), and the runs part |
| 1 | 32 + 64 + 4 + 8 | 5,066 / 5,066 | The same except the label of one packet |
| 2 | 32 + 64 + 4 + 8 | 5,147 / 5,147 | The same except the label of two packets |

**Limits.** One case. Loss, clock error, restarts, the durable queue and a DATA packet in the rescue slot were not compared. The agreement needs the common draws. It does not show that the rule is right, because both sides compile the same table code. Checked by its author only.

**Repeat.** Apply a patch to its commit. Build the firmware program with `pio test -e native -f test_virtual_bench --without-testing` and the engine as in its [reference](../../tools/experiments/engine/README.md#command-line). Then, with `G1_SHARED=1` for both and `G1_FIX=127` for the first patch or 96 or 108 for the second:

```sh
python run.py fw OUT_FW PROGRAM 1 4 3600
python run.py en OUT_EN ENGINE 1 4 3600 fading_db=0
python cmp.py OUT_FW/1.txt OUT_EN/1.txt 3600 20
```

`run.py`:

```python
"""usage: run.py fw|en DIR BINARY FROM TO SECONDS [CASE key=value...] : traces"""
import os,subprocess,sys,tempfile
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
side,out,binary,a,b,sec=sys.argv[1:7]; o2=[x.split("=",1) for x in sys.argv[7:]]
Path(out).mkdir(parents=True,exist_ok=True); a,b,sec=int(a),int(b),int(sec)
def run(s):
    t=str(Path(out,f"{s}.txt").resolve()); env=os.environ|{"G1_TRACE":t}
    if side=="fw":
        r=subprocess.run([binary],env=env|{"ADAPTIVE_LORA_BENCH_SCENARIO":f"128,128,{sec},0,60,0.0,1,{s},0"},capture_output=True,text=True)
        if r.returncode or "age=" not in r.stdout: print(s,r.returncode,r.stdout[-300:])
        Path(t[:-3]+"sum").write_text(r.stdout); return
    o={"clients":128,"hours":sec/3600,"warmup_fraction":0,"payload":"fixed:32","payload_ceiling":32,"period_mix":"fixed:60","rf":"homogeneous:20","traffic":"periodic","control_loss":0.0,"profile":"ID_920_923","frame_format":"v10","paced_duty":1,"tx_watchdog_reserve":1,"queue_depth":0,"newest_first":0,"count_refused":0}|dict(o2)
    with tempfile.TemporaryDirectory() as d:
        p=Path(d,"s.txt"); p.write_text("".join(f"{k}={v}\n" for k,v in o.items()))
        subprocess.run([binary,"--scenario",str(p),"--sf-policy","OUTER_LOOP","--access","ADAPTIVE","--seed",str(s),"--out",d],check=True,capture_output=True,env=env)
        Path(t[:-3]+"sum").write_text(Path(d,"run.csv").read_text())
with ThreadPoolExecutor(2) as t: list(t.map(run,range(a,b+1)))
```

`cmp.py`:

```python
import sys
def load(p,end):
    ev=[]
    for l in open(p):
        x=l.strip().split(",")
        if float(x[1])>end-60 : continue
        if x[0]=="B": ev.append((round(float(x[1]),1),"B",*x[2:]))
        if x[0]=="D": ev.append((round(float(x[1]),1),"D",x[2],int(x[3]),*x[4:8],round(float(x[8]),1),x[9]))
    return sorted(ev,key=lambda e:(int(e[2]),e[1],str(e[3])))
def key(e):
    if e[1]=="B": return (e[2],"B")+e[3:]
    slot=int(e[5]); slot="O" if e[4]!="T" else slot
    return (e[2],"D",e[3],e[4],slot,e[6],e[7],e[-1])
a,b,end=load(sys.argv[1],float(sys.argv[3])),load(sys.argv[2],float(sys.argv[3])),0
A={key(x):x for x in a}; B={key(x):x for x in b}
d=[("fw",)+x for k,x in A.items() if k not in B]+[("en",)+x for k,x in B.items() if k not in A]
d.sort(key=lambda e:(int(e[3]),e[2],str(e[4])))
print("events",len(a),len(b),"different",len(d))
for x in d[:int(sys.argv[4])]: print(*x)
```

Patch on `5a90093`:

```diff
diff fw
--- a/src/app/g1_shared.h
+++ a/src/app/g1_shared.h
@@ -0,0 +1,15 @@
+#pragma once
+#include <cstdint>
+#include <cstdlib>
+#include <cstdio>
+// Same streams as tools/experiments/engine/environment.h.
+namespace g1 {
+inline uint64_t mix(uint64_t x) { x += 0x9E3779B97F4A7C15ull; x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull; x = (x ^ (x >> 27)) * 0x94D049BB133111EBull; return x ^ (x >> 31); }
+inline double unit(uint64_t state) { return double(mix(state + 0x9E3779B97F4A7C15ull) >> 11) * (1.0 / 9007199254740992.0); }
+inline uint64_t stream(uint64_t seed, uint64_t purpose, uint16_t client) { return mix(mix(mix(seed) ^ purpose) ^ client); }
+inline double frameUnit(uint64_t seed, uint64_t purpose, uint16_t client, uint32_t frame) { return unit(mix(stream(seed, purpose, client) ^ frame)); }
+inline const bool shared = std::getenv("G1_SHARED") != nullptr;
+inline uint64_t seed = 0;
+inline FILE* const credit = std::getenv("G1_CREDIT") ? std::fopen(std::getenv("G1_CREDIT"), "w") : nullptr;
+constexpr uint32_t kFirstLattice = 18;  // Checked against the first Beacon.
+}
diff fw
--- a/src/app/multiclient_link.cpp
+++ a/src/app/multiclient_link.cpp
@@ -1,6 +1,7 @@
 // SPDX-License-Identifier: GPL-3.0-only
 #include "multiclient_link.h"
 #include "payload_queue.h"
+#include "g1_shared.h"
 #include "common/radio/radio_hardware.h"
 #include "common/radio/airtime_accountant.h"
 #include "common/protocol/span_schedule.h"
@@ -392,6 +393,7 @@
         ++telemetry_.cryptoLate;
         return;
     }
+    if (g1::credit) std::fprintf(g1::credit, "C,%.3f,%lld,%u,%.3f\n", nextBeacon_ / 1e6, (long long)radio_.g1Available(start) - air, air, start / 1e6);
     if (!fitsGatewayAir(air) || !radio_.reserveFrame(start, air, uint64_t(v10::kFrameUs) * beacon_.frames)) {
         if (!telemetry_.airtimeWaiting) log_.event("V10_BEACON_TX", "airtime_wait");
         telemetry_.airtimeWaiting = true;
@@ -879,9 +881,12 @@
         telemetry_.clientIssue = ClientScheduleIssue::SESSION_HOLD;
         return;
     }
+    static const bool g1fwfix = std::getenv("G1_FWFIX") != nullptr;
+    if (g1fwfix && !stale && frameSlots_.open <= (hasRescue(frame) ? v10::kReservedOpen : 0)) return;
     if (!stale && (!openEligibleFrame_ || candidate.token != openToken_)) {
         uint8_t wait;
         if (!security_.randomBelow(uint8_t(1u << openTries_), wait)) return;
+        if (g1::shared) wait = uint8_t(g1::frameUnit(g1::seed, 96, uint16_t(config_.nodeId - 2), frame + g1::kFirstLattice - 1) * (1u << openTries_));
         openToken_ = candidate.token;
         openEligibleFrame_ = uint64_t(frame) + wait;
     }
@@ -890,6 +895,7 @@
     const uint8_t slots = rescue ? 1 : stale ? v10::kReservedOpen : uint8_t(frameSlots_.open - (hasRescue(frame) ? v10::kReservedOpen : 0));
     uint8_t index;
     if (!security_.randomBelow(slots, index)) return;
+    if (g1::shared) index = uint8_t(g1::frameUnit(g1::seed, 97, uint16_t(config_.nodeId - 2), frame + g1::kFirstLattice - 1) * slots);
     slot_ = stale ? uint8_t(v10::kReservedOpenBase + index) : v10::openSlotId(index, frameSlots_.open);
     const auto start = stale ? v10::reservedStartUs(slot_, beacon_.ceiling) :
         v10::openStartUs(frameSlots_, index, beacon_.ceiling);
diff fw
--- a/src/common/radio/radio_driver.h
+++ a/src/common/radio/radio_driver.h
@@ -29,6 +29,7 @@
     const char* chip() const { return "SX1262_driver_id_not_exposed"; }
     uint32_t timeOnAir(size_t length) override { return hardware_.getTimeOnAir(length); }
     int16_t setSpreadingFactor(uint8_t sf) override;
+    uint64_t g1Available(uint64_t now) const override { return airtime_.availableUs(now) - kTxTimeoutUs; }
     bool reserveFrame(uint64_t now, uint64_t txUs, uint64_t calendarUs) override {
         return airtime_.reserveFrame(now, txUs, calendarUs, txUs ? kTxTimeoutUs : 0);
     }
diff fw
--- a/src/common/radio/radio_transport.h
+++ a/src/common/radio/radio_transport.h
@@ -46,5 +46,6 @@
     // calendarUs (AirtimeAccountant::reserveFrame). A transport without
     // access rules admits every frame.
     virtual bool reserveFrame(uint64_t, uint64_t, uint64_t) { return true; }
+    virtual uint64_t g1Available(uint64_t) const { return 0; }
 };
 }  // namespace adaptive_lora
diff fw
--- a/test/test_virtual_bench/test_main.cpp
+++ a/test/test_virtual_bench/test_main.cpp
@@ -17,6 +17,7 @@
 #include <vector>
 #include "app/firmware_runtime.h"
 #include "app/record_filter.h"
+#include "app/g1_shared.h"
 #include "../support/fault_storage.h"
 #include "../support/soak_network.h"
 
@@ -26,6 +27,7 @@
 namespace v10 = adaptive_lora::beacon_frame::v10;
 
 namespace {
+FILE* const g1 = std::getenv("G1_TRACE") ? std::fopen(std::getenv("G1_TRACE"), "w") : nullptr;
 struct Settings {
     uint16_t registered = 2, live = 2;  // Clients in the registry and Clients that exist.
     uint32_t seconds = 3600, warmup = 600;
@@ -172,6 +174,10 @@
                 source.period = s_.randomPeriods[i + s_.randomPeriods.size() - s_.live - 1] * kSecond;
             }
             source.next = 20 * kSecond + 1000ull * phase.below(uint32_t(source.period / 1000));
+            if (g1::shared) {
+                g1::seed = settings.seed;
+                source.next = 20 * kSecond + 1000ull * uint32_t(double(source.period / 1000) * g1::unit(g1::stream(settings.seed, 4, uint16_t(i - 1))));
+            }
         }
     }
 
@@ -306,6 +312,7 @@
         if (!bench.seen_[client].insert(made).second) return SinkResult::DUPLICATE;  // After a Gateway reset, or when the filter forgot it.
         if (made * 1000ull >= bench.s_.warmup * kSecond) source.delivered.insert(made);
         bench.advanceAge(source, bench.now_);
+        if (g1) std::fprintf(g1, "A,%.3f,%u,%.3f\n", bench.now_ / 1e6, unsigned(client), bench.now_ / 1e6 - made / 1e3);
         source.newest = std::max<uint64_t>(source.newest, made * 1000ull);
         return SinkResult::ACCEPTED;
     }
@@ -327,6 +334,8 @@
             v10::Beacon body;
             TEST_ASSERT_TRUE(v10::decode(radio.out + kHeaderSize, radio.out[26], body));
             ++listed[body.list.form];
+            if (g1) std::fprintf(g1, "B,%.3f,%u,%u,%u,%u,%u,%u,%u,%u,%u\n", packet.start / 1e6, unsigned(get32(radio.out + 16)), unsigned(packet.end - packet.start),
+                unsigned(body.frames), unsigned(body.n), unsigned(body.list.form), unsigned(v10::slotCount(body)), unsigned(body.m), unsigned(body.o), unsigned(body.e));
         } else if (radio.out[20] == v10::kRescueSlot && radio.sf == v10::kRescueSf) ++rescues;
         open += packet.open;
         for (auto& other : air_) {
@@ -350,6 +359,14 @@
             const auto packet = air_[k];
             air_.erase(air_.begin() + long(k));
             auto& sender = boards_[packet.sender]->radio;
+            if (g1 && packet.sender) {
+                auto& gw = boards_[0]->radio;
+                const bool hears = gw.rx && !gw.flags && gw.sf == packet.sf && gw.rxSince <= boards_[0]->local(packet.start) + 1000;
+                const auto& src = sources_[uint16_t(packet.sender)];
+                std::fprintf(g1, "D,%.3f,%u,%u,%c,%u,%u,%u,%.3f,%s\n", packet.start / 1e6, unsigned(get32(sender.out + 16)), unsigned(packet.sender),
+                    packet.open ? (sender.out[20] == v10::kRescueSlot && packet.sf == v10::kRescueSf ? 'R' : 'O') : 'T', unsigned(sender.out[20]), unsigned(packet.sf),
+                    unsigned(sender.out[27] & 1), packet.start / 1e6 - (src.next - src.period) / 1e6, packet.collided ? "coll" : hears ? "ok" : "deaf");
+            }
             sender.flags = radio_irq::txDone;
             sender.irqAt = sender.txEnd;
             const bool beacon = packet.sender == 0;
@@ -542,6 +559,7 @@
     s.duty = duty;
     s.seed = seed;
     s.durable = durable;
+    if (g1::shared) s.snr = 12.5f;
     Bench bench(s);
     bench.run();
     bench.report("scenario");
diff en
--- a/tools/experiments/engine/environment.h
+++ a/tools/experiments/engine/environment.h
@@ -98,7 +98,8 @@
           arrivals_(seed, ARRIVAL, client), transitions_(seed, BURST, client),
           payloads_(seed, BYTES, client), delay_(seed, ALOHA_DELAY, client), jumps_(seed, SEQUENCE_JUMP, client) {
         if (s.traffic == Traffic::PERIODIC)
-            next_ = period * (s.evenPhases ? std::fmod(client * 0.6180339887498949, 1.0) : Stream(seed, PHASE, client).unit());
+            next_ = std::getenv("G1_SHARED") ? 20 + std::floor(period * 1000 * Stream(seed, PHASE, client).unit()) / 1000
+                : period * (s.evenPhases ? std::fmod(client * 0.6180339887498949, 1.0) : Stream(seed, PHASE, client).unit());
         else {
             if (s.traffic == Traffic::BURSTY) change_ = nextTime(0, transitions_.exponential(s.burstOffS));
             next_ = following(0);
diff en
--- a/tools/experiments/engine/lora_experiment.cpp
+++ a/tools/experiments/engine/lora_experiment.cpp
@@ -185,7 +185,10 @@
     const double until = std::min(end, stop);
     // Keep the full admission check, then charge only the time actually sent.
     if (until < end) air.settle(micros(until), uint32_t(micros(until) - micros(at)));
-    else if (reserveUs) air.settle(micros(at) + airUs, airUs);
+    else if (reserveUs) {
+        static const bool g1tick = std::getenv("G1_FIX") && (atoi(std::getenv("G1_FIX")) & 32);
+        air.settle(micros(at) + airUs, g1tick ? (airUs + 3999) / 4000 * 4000 + 4000 : airUs);
+    }
     tx += measure.overlap(at, until);
     return {at, until, end < stop};
 }
diff en
--- a/tools/experiments/engine/v8_schedule.inc
+++ a/tools/experiments/engine/v8_schedule.inc
@@ -3,6 +3,8 @@
 namespace ds = adaptive_lora::demand_schedule;
 namespace ss = adaptive_lora::span_schedule;
 
+static FILE* const g1 = std::getenv("G1_TRACE") ? std::fopen(std::getenv("G1_TRACE"), "w") : nullptr;
+static const unsigned g1fix = std::getenv("G1_FIX") ? unsigned(atoi(std::getenv("G1_FIX"))) : 0;
 class V8Scheduled {
 public:
     V8Scheduled(Environment& env, Access access)
@@ -54,7 +56,7 @@
         uint64_t tag = 0, serial = 0;
         uint32_t frame = 0;
         uint8_t slot = 0;
-        bool valid = false;
+        bool valid = false, sure = false;  // sure: sent with a confirmed boot.
     };
     struct Client {
         Attempt attempt;
@@ -131,6 +133,15 @@
         uint8_t count = 0;
     };
 
+    static double g1tick(double t) { return g1fix & 64 ? std::ceil(t * 250 - 1e-6) / 250 : t; }
+    // The Client starts in the middle of the clock room of its slot, at the next loop.
+    double g1late(double at, uint8_t slot, uint32_t frame, double start) const {
+        if (!(g1fix & 64)) return at;
+        const double left = span_.start + (frame - span_.frame + 1) * frameS_ - seconds(bf::kTailUs + bf::kPrepareUs + kBeaconLaunchUs) - start;
+        const bool reserved = slot >= kTableSlots && left < 2.1 * seconds(ss::reservedSlotUs(e_.s.ceiling));
+        return g1tick(at + seconds(slot < kTableSlots ? ss::kClockGuardUs / ss::kMaxFrames * (frame - span_.frame + 1) / 2
+            : reserved ? (ss::reservedSlotUs(e_.s.ceiling) - bf::slotUs({0, kControlSf, e_.s.ceiling})) / 2 : ss::kClockGuardUs / 2));
+    }
     static bool fitsRules(const regulatory::AccessRules& rules, uint32_t air, uint32_t reserve) {
         return (!rules.duty.active() || regulatory::frameAdmissionFits(rules.duty.limitUs, air, reserve)) &&
             (!rules.dwell.active() || regulatory::frameAdmissionFits(rules.dwell.limitUs, air, reserve));
@@ -141,7 +152,7 @@
         const auto oldSpan = e_.s.wireV9 ? std::min<uint64_t>(ss::kMaxFrames, spacing(airAtSf(kRadioPacketLimit, kControlSf))) * periodUs_ : 0;
         const auto first = micros(at) + std::max<uint64_t>(bf::kRestartHoldUs, oldSpan);
         firstTick_ = uint32_t(first / periodUs_);
-        phase_ = seconds(first % periodUs_);
+        phase_ = seconds(first % periodUs_) + (g1fix & 64 ? 0.004 : 0);
         turn_ = 0;
         cursor_ = 0;
         walkStart_ = walkRound_ = 0;
@@ -511,12 +522,12 @@
         auto& client = clients_[p];
         if (!hears) return;
         const auto at = rescuing_ ? rescueStart(lattice, frame, p)
-                                  : e_.launch(lattice, p, DATA_JITTER, start + clockOffset, kLaunchUs, start - node.anchor.acceptedAt, fs);
+                                  : g1late(e_.launch(lattice, p, DATA_JITTER, start + clockOffset, kLaunchUs, start - node.anchor.acceptedAt, fs), slot, frame, start);
         if (at >= e_.measure.end || (!fixed_ && !client.confirmed && at < client.hold[slot >= kTableSlots].until)) return;
         if (freeRunning_ && micros(at - node.anchor.acceptedAt) >= anchorLifeUs_) return;
         // Sample selection precedes the seal budget. Arrivals during that
         // budget may replace the latest-only queue head but not this packet.
-        node.advance(e_.s, e_.measure, at - seconds(secure::cryptoTxBudgetUs));
+        node.advance(e_.s, e_.measure, g1fix & 8 ? at : at - seconds(secure::cryptoTxBudgetUs));
         auto sample = fixed_ ? node.next(e_.s.newestFirst) : choose(node, client);
         // Wire v9: another record that does not wait for its ACK.
         const auto ready = [&](const Sample& s) {
@@ -539,7 +550,7 @@
         if (measured) e_.stats.usedFromReservations += packet.duration();
         const auto last = client.attempt;
         const bool retry = sample.sends || (last.valid && last.serial == sample.serial);
-        client.attempt = {++tag_, sample.serial, frame, slot, true};
+        client.attempt = {++tag_, sample.serial, frame, slot, true, client.confirmed};
         client.sentFrame = frame;
         if (e_.s.wireV9) client.span.push_back(client.attempt);
         // Without the new options this also drops a sample that arrived during the seal budget. Study 5 ran so.
@@ -552,6 +563,9 @@
             if (hold.probes != UINT8_MAX) ++hold.probes;
         }
         ++fs.dataTx;
+        g1line_[0] = 0;
+        if (g1) std::snprintf(g1line_, sizeof(g1line_), "D,%.3f,%u,%u,%c,%u,%u,%u,%.3f", packet.start, frame, unsigned(p) + 1, rescuing_ ? 'R' : slot >= kTableSlots ? 'O' : 'T', unsigned(slot), unsigned(entry.sf), unsigned(client.confirmed), packet.start - sample.generatedAt);
+        struct G1 { char* l; const char* fate; ~G1() { if (*l) std::fprintf(g1, "%s,%s\n", l, fate); } } g1d{g1line_, collision_ ? "coll" : "deaf"};
         auto& stats = e_.stats;
         (retry ? stats.duty.retryData : stats.duty.firstData) += e_.measure.overlap(packet.start, packet.end);
         if (measured) {
@@ -571,13 +585,14 @@
         if (!packet.complete || collision_ || packet.end >= e_.nextGatewayRestart() ||
             micros(start) < micros(radioFree) ||
             !(rescuing_ ? std::abs(packet.start - rescueAt_) <= rescueSlack_ / 2 + seconds(bf::kBeaconLaunchUs)
-                        : receiveWindow(micros(packet.end), micros(start), air)) ||
+                        : receiveWindow(micros(packet.end) - (g1fix & 64 ? micros(at) - micros(start) : 0), micros(start), air)) ||
             !heard(e_.s, e_.seed, lattice, p, DATA_RX, entry.sf, snr, (49.0 + sample.bytes) / 81) ||
             e_.jammed(packet.start, packet.end, Environment::kAtGateway, snr)) return;
         radioFree = packet.end + seconds(bf::kRxWorkUs + kRetuneLeadUs);
         const auto accepted = packet.end + seconds(bf::kRxWorkUs);
         if (accepted >= e_.nextGatewayRestart() || accepted >= e_.measure.end) return;
         ++fs.dataRx;
+        g1d.fate = "ok";
         if (measured) {
             ++stats.dataRx;
             if (!retry) ++stats.firstRx;
@@ -638,13 +653,15 @@
         // restarts. The receiver's volatile record window has been cleared.
         if (node.distinct(e_.s, sample.serial)) {
             ++fs.distinct;
+            if (g1) std::fprintf(g1, "A,%.3f,%u,%.3f\n", accepted, unsigned(p) + 1, accepted - sample.generatedAt);
             stats.deliver(e_.measure, node.stats, node.config.deadline, sample.generatedAt, sample.bytes, accepted);
         } else if (measured) ++stats.duty.duplicates;
     }
 
     Packet sendBeacon(uint32_t lattice, double t, uint32_t air, FrameStats& fs) {
         const bool measured = e_.measure.contains(t);
-        if (!e_.gateway.reserveFrame(micros(t), air, periodUs_, e_.s.txReserveUs)) {
+        if (g1) std::fprintf(g1, "C,%.3f,%lld,%u\n", t, (long long)e_.gateway.availableUs(micros(t) - (g1fix & 1 ? bf::kTailUs + bf::kPrepareUs : 0)) - e_.s.txReserveUs - air, air);
+        if (!e_.gateway.reserveFrame(micros(t) - (g1fix & 1 ? bf::kTailUs + bf::kPrepareUs : 0), air, periodUs_, e_.s.txReserveUs)) {
             fs.deferred = true;
             if (measured) ++e_.stats.deferred;
             return {};
@@ -684,6 +701,7 @@
         const ss::Feedback back{prior, feedback_.open, uint8_t(waiting)};
         ++turn_;
         Span next;
+        unsigned g1n = 0, g1form = 0;
         auto walkStart = walkStart_, walkRound = walkRound_;
         {
             const auto sf = [&](uint8_t p) { return dataSf(p); };
@@ -704,6 +722,7 @@
                 next.slots.push_back({{x.position, x.sf, e_.s.ceiling}, f, x.spare});
             });
             next.air = ss::beaconAir(table.bits(), table.frames, back);
+            g1n = table.n - (table.turns ? 0 : table.members); g1form = table.turns ? 2 : table.members ? 1 : 0;
             if (table.turns) walkStart = table.nextStart, walkRound = table.nextRound;
         }
         if (!next.frames) throw std::runtime_error("no span fits");
@@ -717,6 +736,7 @@
         walkStart_ = walkStart;
         walkRound_ = walkRound;
         next.start = packet.start;
+        if (g1) std::fprintf(g1, "B,%.3f,%u,%u,%u,%u,%u,%u,%u,%u,%u\n", packet.start, frame, next.air, unsigned(next.frames), g1n, g1form, unsigned(next.slots.size()), unsigned(prior), unsigned(back.open), unsigned(waiting));
         std::stable_sort(echo.begin(), echo.begin() + echoes, [&](uint8_t a, uint8_t b) {
             return peers_[feedback_.positions[a]].lastEcho < peers_[feedback_.positions[b]].lastEcho;
         });
@@ -732,6 +752,9 @@
             for (const auto& attempt : client.span) {
                 opened = opened || attempt.slot >= kTableSlots;
                 if (feedback_.tags[attempt.slot] != attempt.tag || !feedback_.bits[attempt.slot]) continue;
+                if (g1fix & 16) {
+                    if (!attempt.sure && std::find(echo.begin(), echo.begin() + echoes, attempt.slot) == echo.begin() + echoes) continue;
+                }
                 for (unsigned i = 0; i < echoes && !client.confirmed; ++i) {
                     if (echo[i] != attempt.slot) continue;
                     client.confirmed = true;
@@ -827,12 +850,12 @@
             auto& client = clients_[p];
             auto& node = e_.nodes[p];
             const bool missed = !span_.frames || !span_.hears[p];
-            if (rescue && (missed || !slots)) continue;
+            if (rescue && (missed || (!slots && !(g1fix & 2)))) continue;
             if (e_.s.partRescue && missed && stale(p, start)) continue;
             if (missed && (client.heardFrames <= ss::kMinFrames || !client.anchored || !client.confirmed ||
                            node.anchor.session != e_.gatewayRestarts + 1 ||
                            micros(start - node.anchor.acceptedAt) > ss::kStaleUs)) continue;
-            node.advance(e_.s, e_.measure, start - seconds(secure::cryptoTxBudgetUs));
+            node.advance(e_.s, e_.measure, g1tick((g1fix & 4 ? (missed ? stop - ss::kReserved * lastLength : start) - seconds(kRetuneLeadUs) : start) - seconds(secure::cryptoTxBudgetUs)));
             const auto sample = choose(node, client);
             if (client.resetBoot != node.boot || !sample.serial || node.link.absent(start) || node.link.booting(start)) continue;
             if (!client.confirmed && start < client.hold[1].until) continue;
@@ -848,6 +871,7 @@
                 client.openFrame = frame + uint32_t(frameStream(e_.seed, OPEN_FRAME, p, lattice).unit() * (1u << std::min<unsigned>(client.openTries, 3)));
             }
             if (!missed && bf::later(client.openFrame, frame)) continue;
+            if (!slots) continue;
             const auto pool = missed ? unsigned(ss::kReserved) : slots;
             choice[slots - pool + std::min<unsigned>(pool - 1, unsigned(frameStream(e_.seed, OPEN_SLOT, p, lattice).unit() * pool))].push_back(uint8_t(p));
         }
@@ -1033,6 +1057,7 @@
     bool collision_ = false;
     ds::LinkParams linkParams_ = ds::kLink;
     uint64_t tag_ = 0;
+    char g1line_[200]{};
     uint32_t firstTick_ = 0, fixedStride_ = 1;
     uint16_t cursor_ = 0;
     uint8_t walkStart_ = 0, walkRound_ = 0;
```

Patch on `f706814`:

```diff
diff m
--- a/src/app/g1_shared.h
+++ a/src/app/g1_shared.h
@@ -0,0 +1,15 @@
+#pragma once
+#include <cstdint>
+#include <cstdlib>
+#include <cstdio>
+// Same streams as tools/experiments/engine/environment.h.
+namespace g1 {
+inline uint64_t mix(uint64_t x) { x += 0x9E3779B97F4A7C15ull; x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull; x = (x ^ (x >> 27)) * 0x94D049BB133111EBull; return x ^ (x >> 31); }
+inline double unit(uint64_t state) { return double(mix(state + 0x9E3779B97F4A7C15ull) >> 11) * (1.0 / 9007199254740992.0); }
+inline uint64_t stream(uint64_t seed, uint64_t purpose, uint16_t client) { return mix(mix(mix(seed) ^ purpose) ^ client); }
+inline double frameUnit(uint64_t seed, uint64_t purpose, uint16_t client, uint32_t frame) { return unit(mix(stream(seed, purpose, client) ^ frame)); }
+inline const bool shared = std::getenv("G1_SHARED") != nullptr;
+inline uint64_t seed = 0;
+inline FILE* const credit = std::getenv("G1_CREDIT") ? std::fopen(std::getenv("G1_CREDIT"), "w") : nullptr;
+constexpr uint32_t kFirstLattice = 18;  // Checked against the first Beacon.
+}
diff m
--- a/src/app/multiclient_link.cpp
+++ a/src/app/multiclient_link.cpp
@@ -1,6 +1,7 @@
 // SPDX-License-Identifier: GPL-3.0-only
 #include "multiclient_link.h"
 #include "payload_queue.h"
+#include "g1_shared.h"
 #include "common/radio/radio_hardware.h"
 #include "common/radio/airtime_accountant.h"
 #include "common/protocol/span_schedule.h"
@@ -887,12 +888,14 @@
     if (!stale && (!openEligibleFrame_ || candidate.token != openToken_)) {
         uint8_t wait;
         if (!security_.randomBelow(uint8_t(1u << openTries_), wait)) return;
+        if (g1::shared) wait = uint8_t(g1::frameUnit(g1::seed, 96, uint16_t(config_.nodeId - 2), frame + g1::kFirstLattice - 1) * (1u << openTries_));
         openToken_ = candidate.token;
         openEligibleFrame_ = uint64_t(frame) + wait;
     }
     if (!stale && frame < openEligibleFrame_) return;
     uint8_t index;
     if (!security_.randomBelow(slots, index)) return;
+    if (g1::shared) index = uint8_t(g1::frameUnit(g1::seed, 97, uint16_t(config_.nodeId - 2), frame + g1::kFirstLattice - 1) * slots);
     slot_ = stale ? uint8_t(v10::kReservedOpenBase + index) : v10::openSlotId(index, frameSlots_.open);
     const auto start = stale ? v10::reservedStartUs(slot_, beacon_.ceiling) :
         v10::openStartUs(frameSlots_, index, beacon_.ceiling);
diff m
--- a/src/common/radio/radio_driver.h
+++ a/src/common/radio/radio_driver.h
@@ -29,6 +29,7 @@
     const char* chip() const { return "SX1262_driver_id_not_exposed"; }
     uint32_t timeOnAir(size_t length) override { return hardware_.getTimeOnAir(length); }
     int16_t setSpreadingFactor(uint8_t sf) override;
+    uint64_t g1Available(uint64_t now) const override { return airtime_.availableUs(now) - kTxTimeoutUs; }
     bool reserveFrame(uint64_t now, uint64_t txUs, uint64_t calendarUs) override {
         return airtime_.reserveFrame(now, txUs, calendarUs, txUs ? kTxTimeoutUs : 0);
     }
diff m
--- a/src/common/radio/radio_transport.h
+++ a/src/common/radio/radio_transport.h
@@ -46,5 +46,6 @@
     // calendarUs (AirtimeAccountant::reserveFrame). A transport without
     // access rules admits every frame.
     virtual bool reserveFrame(uint64_t, uint64_t, uint64_t) { return true; }
+    virtual uint64_t g1Available(uint64_t) const { return 0; }
 };
 }  // namespace adaptive_lora
diff m
--- a/test/test_virtual_bench/test_main.cpp
+++ a/test/test_virtual_bench/test_main.cpp
@@ -17,6 +17,7 @@
 #include <vector>
 #include "app/firmware_runtime.h"
 #include "app/record_filter.h"
+#include "app/g1_shared.h"
 #include "../support/fault_storage.h"
 #include "../support/soak_network.h"
 
@@ -26,6 +27,7 @@
 namespace v10 = adaptive_lora::beacon_frame::v10;
 
 namespace {
+FILE* const g1 = std::getenv("G1_TRACE") ? std::fopen(std::getenv("G1_TRACE"), "w") : nullptr;
 struct Settings {
     uint16_t registered = 2, live = 2;  // Clients in the registry and Clients that exist.
     uint32_t seconds = 3600, warmup = 600;
@@ -172,6 +174,10 @@
                 source.period = s_.randomPeriods[i + s_.randomPeriods.size() - s_.live - 1] * kSecond;
             }
             source.next = 20 * kSecond + 1000ull * phase.below(uint32_t(source.period / 1000));
+            if (g1::shared) {
+                g1::seed = settings.seed;
+                source.next = 20 * kSecond + 1000ull * uint32_t(double(source.period / 1000) * g1::unit(g1::stream(settings.seed, 4, uint16_t(i - 1))));
+            }
         }
     }
 
@@ -306,6 +312,7 @@
         if (!bench.seen_[client].insert(made).second) return SinkResult::DUPLICATE;  // After a Gateway reset, or when the filter forgot it.
         if (made * 1000ull >= bench.s_.warmup * kSecond) source.delivered.insert(made);
         bench.advanceAge(source, bench.now_);
+        if (g1) std::fprintf(g1, "A,%.3f,%u,%.3f\n", bench.now_ / 1e6, unsigned(client), bench.now_ / 1e6 - made / 1e3);
         source.newest = std::max<uint64_t>(source.newest, made * 1000ull);
         return SinkResult::ACCEPTED;
     }
@@ -327,6 +334,8 @@
             v10::Beacon body;
             TEST_ASSERT_TRUE(v10::decode(radio.out + kHeaderSize, radio.out[26], body));
             ++listed[body.list.form];
+            if (g1) std::fprintf(g1, "B,%.3f,%u,%u,%u,%u,%u,%u,%u,%u,%u\n", packet.start / 1e6, unsigned(get32(radio.out + 16)), unsigned(packet.end - packet.start),
+                unsigned(body.frames), unsigned(body.n), unsigned(body.list.form), unsigned(v10::slotCount(body)), unsigned(body.m), unsigned(body.o), unsigned(body.e));
         } else if (radio.out[20] == v10::kRescueSlot && radio.sf == v10::kRescueSf) ++rescues;
         open += packet.open;
         for (auto& other : air_) {
@@ -350,6 +359,14 @@
             const auto packet = air_[k];
             air_.erase(air_.begin() + long(k));
             auto& sender = boards_[packet.sender]->radio;
+            if (g1 && packet.sender) {
+                auto& gw = boards_[0]->radio;
+                const bool hears = gw.rx && !gw.flags && gw.sf == packet.sf && gw.rxSince <= boards_[0]->local(packet.start) + 1000;
+                const auto& src = sources_[uint16_t(packet.sender)];
+                std::fprintf(g1, "D,%.3f,%u,%u,%c,%u,%u,%u,%.3f,%s\n", packet.start / 1e6, unsigned(get32(sender.out + 16)), unsigned(packet.sender),
+                    packet.open ? (sender.out[20] == v10::kRescueSlot && packet.sf == v10::kRescueSf ? 'R' : 'O') : 'T', unsigned(sender.out[20]), unsigned(packet.sf),
+                    unsigned(sender.out[27] & 1), packet.start / 1e6 - (src.next - src.period) / 1e6, packet.collided ? "coll" : hears ? "ok" : "deaf");
+            }
             sender.flags = radio_irq::txDone;
             sender.irqAt = sender.txEnd;
             const bool beacon = packet.sender == 0;
@@ -542,6 +559,7 @@
     s.duty = duty;
     s.seed = seed;
     s.durable = durable;
+    if (g1::shared) s.snr = 12.5f;
     Bench bench(s);
     bench.run();
     bench.report("scenario");
diff m
--- a/tools/experiments/engine/environment.h
+++ a/tools/experiments/engine/environment.h
@@ -98,7 +98,8 @@
           arrivals_(seed, ARRIVAL, client), transitions_(seed, BURST, client),
           payloads_(seed, BYTES, client), delay_(seed, ALOHA_DELAY, client), jumps_(seed, SEQUENCE_JUMP, client) {
         if (s.traffic == Traffic::PERIODIC)
-            next_ = period * (s.evenPhases ? std::fmod(client * 0.6180339887498949, 1.0) : Stream(seed, PHASE, client).unit());
+            next_ = std::getenv("G1_SHARED") ? 20 + std::floor(period * 1000 * Stream(seed, PHASE, client).unit()) / 1000
+                : period * (s.evenPhases ? std::fmod(client * 0.6180339887498949, 1.0) : Stream(seed, PHASE, client).unit());
         else {
             if (s.traffic == Traffic::BURSTY) change_ = nextTime(0, transitions_.exponential(s.burstOffS));
             next_ = following(0);
diff m
--- a/tools/experiments/engine/lora_experiment.cpp
+++ a/tools/experiments/engine/lora_experiment.cpp
@@ -185,7 +185,10 @@
     const double until = std::min(end, stop);
     // Keep the full admission check, then charge only the time actually sent.
     if (until < end) air.settle(micros(until), uint32_t(micros(until) - micros(at)));
-    else if (reserveUs) air.settle(micros(at) + airUs, airUs);
+    else if (reserveUs) {
+        static const bool g1tick = std::getenv("G1_FIX") && (atoi(std::getenv("G1_FIX")) & 32);
+        air.settle(micros(at) + airUs, g1tick ? (airUs + 3999) / 4000 * 4000 + 4000 : airUs);
+    }
     tx += measure.overlap(at, until);
     return {at, until, end < stop};
 }
diff m
--- a/tools/experiments/engine/v8_schedule.inc
+++ a/tools/experiments/engine/v8_schedule.inc
@@ -3,6 +3,8 @@
 namespace ds = adaptive_lora::demand_schedule;
 namespace ss = adaptive_lora::span_schedule;
 
+static FILE* const g1 = std::getenv("G1_TRACE") ? std::fopen(std::getenv("G1_TRACE"), "w") : nullptr;
+static const unsigned g1fix = std::getenv("G1_FIX") ? unsigned(atoi(std::getenv("G1_FIX"))) : 0;
 class V8Scheduled {
 public:
     V8Scheduled(Environment& env, Access access)
@@ -131,6 +133,15 @@
         uint8_t count = 0;
     };
 
+    static double g1tick(double t) { return g1fix & 64 ? std::ceil(t * 250 - 1e-6) / 250 : t; }
+    // The Client starts in the middle of the clock room of its slot, at the next loop.
+    double g1late(double at, uint8_t slot, uint32_t frame, double start) const {
+        if (!(g1fix & 64)) return at;
+        const double left = span_.start + (frame - span_.frame + 1) * frameS_ - seconds(bf::kTailUs + bf::kPrepareUs + kBeaconLaunchUs) - start;
+        const bool reserved = slot >= kTableSlots && left < 2.1 * seconds(ss::reservedSlotUs(e_.s.ceiling));
+        return g1tick(at + seconds(slot < kTableSlots ? ss::kClockGuardUs / ss::kMaxFrames * (frame - span_.frame + 1) / 2
+            : reserved ? (ss::reservedSlotUs(e_.s.ceiling) - bf::slotUs({0, kControlSf, e_.s.ceiling})) / 2 : ss::kClockGuardUs / 2));
+    }
     static bool fitsRules(const regulatory::AccessRules& rules, uint32_t air, uint32_t reserve) {
         return (!rules.duty.active() || regulatory::frameAdmissionFits(rules.duty.limitUs, air, reserve)) &&
             (!rules.dwell.active() || regulatory::frameAdmissionFits(rules.dwell.limitUs, air, reserve));
@@ -141,7 +152,7 @@
         const auto oldSpan = e_.s.wireV9 ? std::min<uint64_t>(ss::kMaxFrames, spacing(airAtSf(kRadioPacketLimit, kControlSf))) * periodUs_ : 0;
         const auto first = micros(at) + std::max<uint64_t>(bf::kRestartHoldUs, oldSpan);
         firstTick_ = uint32_t(first / periodUs_);
-        phase_ = seconds(first % periodUs_);
+        phase_ = seconds(first % periodUs_) + (g1fix & 64 ? 0.004 : 0);
         turn_ = 0;
         cursor_ = 0;
         walkStart_ = walkRound_ = 0;
@@ -511,12 +522,12 @@
         auto& client = clients_[p];
         if (!hears) return;
         const auto at = rescuing_ ? rescueStart(lattice, frame, p)
-                                  : e_.launch(lattice, p, DATA_JITTER, start + clockOffset, kLaunchUs, start - node.anchor.acceptedAt, fs);
+                                  : g1late(e_.launch(lattice, p, DATA_JITTER, start + clockOffset, kLaunchUs, start - node.anchor.acceptedAt, fs), slot, frame, start);
         if (at >= e_.measure.end || (!fixed_ && !client.confirmed && at < client.hold[slot >= kTableSlots].until)) return;
         if (freeRunning_ && micros(at - node.anchor.acceptedAt) >= anchorLifeUs_) return;
         // Sample selection precedes the seal budget. Arrivals during that
         // budget may replace the latest-only queue head but not this packet.
-        node.advance(e_.s, e_.measure, at - seconds(secure::cryptoTxBudgetUs));
+        node.advance(e_.s, e_.measure, g1fix & 8 ? at : at - seconds(secure::cryptoTxBudgetUs));
         auto sample = fixed_ ? node.next(e_.s.newestFirst) : choose(node, client);
         // Wire v9: another record that does not wait for its ACK.
         const auto ready = [&](const Sample& s) {
@@ -552,6 +563,9 @@
             if (hold.probes != UINT8_MAX) ++hold.probes;
         }
         ++fs.dataTx;
+        g1line_[0] = 0;
+        if (g1) std::snprintf(g1line_, sizeof(g1line_), "D,%.3f,%u,%u,%c,%u,%u,%u,%.3f", packet.start, frame, unsigned(p) + 1, rescuing_ ? 'R' : slot >= kTableSlots ? 'O' : 'T', unsigned(slot), unsigned(entry.sf), unsigned(client.confirmed), packet.start - sample.generatedAt);
+        struct G1 { char* l; const char* fate; ~G1() { if (*l) std::fprintf(g1, "%s,%s\n", l, fate); } } g1d{g1line_, collision_ ? "coll" : "deaf"};
         auto& stats = e_.stats;
         (retry ? stats.duty.retryData : stats.duty.firstData) += e_.measure.overlap(packet.start, packet.end);
         if (measured) {
@@ -571,13 +585,14 @@
         if (!packet.complete || collision_ || packet.end >= e_.nextGatewayRestart() ||
             micros(start) < micros(radioFree) ||
             !(rescuing_ ? std::abs(packet.start - rescueAt_) <= rescueSlack_ / 2 + seconds(bf::kBeaconLaunchUs)
-                        : receiveWindow(micros(packet.end), micros(start), air)) ||
+                        : receiveWindow(micros(packet.end) - (g1fix & 64 ? micros(at) - micros(start) : 0), micros(start), air)) ||
             !heard(e_.s, e_.seed, lattice, p, DATA_RX, entry.sf, snr, (49.0 + sample.bytes) / 81) ||
             e_.jammed(packet.start, packet.end, Environment::kAtGateway, snr)) return;
         radioFree = packet.end + seconds(bf::kRxWorkUs + kRetuneLeadUs);
         const auto accepted = packet.end + seconds(bf::kRxWorkUs);
         if (accepted >= e_.nextGatewayRestart() || accepted >= e_.measure.end) return;
         ++fs.dataRx;
+        g1d.fate = "ok";
         if (measured) {
             ++stats.dataRx;
             if (!retry) ++stats.firstRx;
@@ -638,13 +653,15 @@
         // restarts. The receiver's volatile record window has been cleared.
         if (node.distinct(e_.s, sample.serial)) {
             ++fs.distinct;
+            if (g1) std::fprintf(g1, "A,%.3f,%u,%.3f\n", accepted, unsigned(p) + 1, accepted - sample.generatedAt);
             stats.deliver(e_.measure, node.stats, node.config.deadline, sample.generatedAt, sample.bytes, accepted);
         } else if (measured) ++stats.duty.duplicates;
     }
 
     Packet sendBeacon(uint32_t lattice, double t, uint32_t air, FrameStats& fs) {
         const bool measured = e_.measure.contains(t);
-        if (!e_.gateway.reserveFrame(micros(t), air, periodUs_, e_.s.txReserveUs)) {
+        if (g1) std::fprintf(g1, "C,%.3f,%lld,%u\n", t, (long long)e_.gateway.availableUs(micros(t) - (g1fix & 1 ? bf::kTailUs + bf::kPrepareUs : 0)) - e_.s.txReserveUs - air, air);
+        if (!e_.gateway.reserveFrame(micros(t) - (g1fix & 1 ? bf::kTailUs + bf::kPrepareUs : 0), air, periodUs_, e_.s.txReserveUs)) {
             fs.deferred = true;
             if (measured) ++e_.stats.deferred;
             return {};
@@ -684,6 +701,7 @@
         const ss::Feedback back{prior, feedback_.open, uint8_t(waiting)};
         ++turn_;
         Span next;
+        unsigned g1n = 0, g1form = 0;
         auto walkStart = walkStart_, walkRound = walkRound_;
         {
             const auto sf = [&](uint8_t p) { return dataSf(p); };
@@ -704,6 +722,7 @@
                 next.slots.push_back({{x.position, x.sf, e_.s.ceiling}, f, x.spare});
             });
             next.air = ss::beaconAir(table.bits(), table.frames, back);
+            g1n = table.n - (table.turns ? 0 : table.members); g1form = table.turns ? 2 : table.members ? 1 : 0;
             if (table.turns) walkStart = table.nextStart, walkRound = table.nextRound;
         }
         if (!next.frames) throw std::runtime_error("no span fits");
@@ -717,6 +736,7 @@
         walkStart_ = walkStart;
         walkRound_ = walkRound;
         next.start = packet.start;
+        if (g1) std::fprintf(g1, "B,%.3f,%u,%u,%u,%u,%u,%u,%u,%u,%u\n", packet.start, frame, next.air, unsigned(next.frames), g1n, g1form, unsigned(next.slots.size()), unsigned(prior), unsigned(back.open), unsigned(waiting));
         std::stable_sort(echo.begin(), echo.begin() + echoes, [&](uint8_t a, uint8_t b) {
             return peers_[feedback_.positions[a]].lastEcho < peers_[feedback_.positions[b]].lastEcho;
         });
@@ -828,12 +848,12 @@
             auto& client = clients_[p];
             auto& node = e_.nodes[p];
             const bool missed = !span_.frames || !span_.hears[p];
-            if (rescue && (missed || !slots)) continue;
+            if (rescue && (missed || (!slots && !(g1fix & 2)))) continue;
             if (e_.s.partRescue && missed && stale(p, start)) continue;
             if (missed && (client.heardFrames <= ss::kMinFrames || !client.anchored || !client.confirmed ||
                            node.anchor.session != e_.gatewayRestarts + 1 ||
                            micros(start - node.anchor.acceptedAt) > ss::kStaleUs)) continue;
-            node.advance(e_.s, e_.measure, start - seconds(secure::cryptoTxBudgetUs));
+            node.advance(e_.s, e_.measure, g1tick((g1fix & 4 ? (missed ? stop - ss::kReserved * lastLength : start) - seconds(kRetuneLeadUs) : start) - seconds(secure::cryptoTxBudgetUs)));
             const auto sample = choose(node, client);
             if (client.resetBoot != node.boot || !sample.serial || node.link.absent(start) || node.link.booting(start)) continue;
             if (!client.confirmed && start < client.hold[1].until) continue;
@@ -849,6 +869,7 @@
                 client.openFrame = frame + uint32_t(frameStream(e_.seed, OPEN_FRAME, p, lattice).unit() * (1u << std::min<unsigned>(client.openTries, 3)));
             }
             if (!missed && bf::later(client.openFrame, frame)) continue;
+            if (!slots) continue;
             const auto pool = missed ? unsigned(ss::kReserved) : slots;
             choice[slots - pool + std::min<unsigned>(pool - 1, unsigned(frameStream(e_.seed, OPEN_SLOT, p, lattice).unit() * pool))].push_back(uint8_t(p));
         }
@@ -1034,6 +1055,7 @@
     bool collision_ = false;
     ds::LinkParams linkParams_ = ds::kLink;
     uint64_t tag_ = 0;
+    char g1line_[200]{};
     uint32_t firstTick_ = 0, fixedStride_ = 1;
     uint16_t cursor_ = 0;
     uint8_t walkStart_ = 0, walkRound_ = 0;
```
