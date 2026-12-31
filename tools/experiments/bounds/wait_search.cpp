// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
// Search for the longest wait for a table slot (Proposition 3 of the report): 128 Clients with hostile announcements run
// through the slot tables of the firmware. Usage: wait_search PPM SFMODE BEACONS SEED [BACK [RESCUE]]. PPM 0 means no limit,
// SFMODE 0 SF10 for all, 1 random, 2 SF10 for the Clients that wait and SF7 for the others.
// BACK 1: two of three spans are taken back, as after a Beacon that nobody heard.
// BACK 2 or 3: DeadSpan of the firmware decides (ERR-310). Nobody answers before one table slot, the last one of the span (2)
// or a random one or none (3). So a span can end with an answer although the slots of its early frames were taken back.
// RESCUE: DATA in rescue slots from Clients that wait too long, one in a frame at most. 1 from those that wait longest,
// 2 from random ones, 3 as 1 but only in every second frame. Such a Client keeps its place and is blocked by its own limit.
// wait_search floor PPM SF: table for each number of overdue Clients at one SF, with an empty feedback (ERR-310).
// wait_search cases: three steady networks in which tables of turns must not starve a Client.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include "common/protocol/span_schedule.h"
using namespace adaptive_lora;
namespace ss = span_schedule; namespace ds = demand_schedule; namespace bf = beacon_frame;
using C = ds::Client;
constexpr unsigned N = 128;
constexpr uint8_t kCeiling = 32;

struct Network {
    const double ppm;
    const int rescue = 0;
    std::mt19937 choice{7};
    unsigned rescues = 0;
    C c[N]{};
    uint32_t sent[N]{}, last[N]{}, frame = 1000;
    unsigned lastB[N]{}, worst = 0, worstF = 0, longest = 0, turnTables = 0, lists = 0, left = 0, least = 999;
    uint8_t slots = 0, start = 0, round = 0;
    ss::DeadSpan dead{};
    unsigned partial = 0, full = 0, undoneRun = 0, undoneMost = 0;

    // Frames between two packets of this airtime, as in the firmware with its room for a fast clock.
    uint32_t spacing(uint32_t air, uint32_t longest) const {
        return ppm ? uint32_t(ds::Pacer::spacingFrames(air, 3600360000, uint64_t(ppm * 3600), longest + 2000000, bf::v10::kFrameUs)) : 1;
    }
    // Runs the span through the rules for empty slots, as MulticlientLink::gatewaySlot() does. A slot ends the wait only
    // if it is not taken back. answer: index of the only table slot with an answer.
    template <class Next>
    void listen(const ss::Table& t, unsigned b, unsigned answer, Next next) {
        const uint32_t begin = frame;
        const auto turn = uint16_t(b);
        uint32_t kept[N]{};
        unsigned index = 0;
        bool undone = false;
        dead.begin(c, sent, N, begin);
        for (uint8_t f = 0; f < t.frames; ++f) {
            ss::forEachSlot(t, [&](const ss::Slot& x, uint8_t offset) {
                if (offset != f) return;
                auto& d = c[x.position];
                if (index++ == answer) {
                    sent[x.position] = begin + f;
                    ss::slotAnswered(d, begin + f, turn, next(x.position), true);
                    dead.answer();
                } else if (!x.spare) {
                    if (ss::sampleDue(d, begin + f)) sent[x.position] = begin + f;
                    dead.empty(d, begin + f);
                    ss::slotEmpty(d, begin + f, turn, begin);
                }
                kept[x.position] = begin + f;
            });
            if (dead.endFrame(c, sent)) undone = true, std::fill_n(kept, N, 0);
        }
        partial += undone && !dead.dead(), full += dead.dead();
        undoneRun = undone ? undoneRun + 1 : 0, undoneMost = std::max(undoneMost, undoneRun);
        for (unsigned p = 0; p < N; ++p) if (kept[p]) {
            worst = std::max(worst, b - lastB[p]), worstF = std::max(worstF, kept[p] - last[p]);
            lastB[p] = b, last[p] = kept[p];
        }
    }
    // Builds the table of Beacon b and counts it. taken: nobody answers, and the Gateway forgets the polls.
    template <class Sf, class Backlog, class Next>
    bool step(unsigned b, uint8_t open, bool echo, bool taken, Sf sf, Backlog backlog, Next next, int answers = 0) {
        ss::Rules r;
        // Every field, so that the result does not depend on the defaults.
        r.minFrames = ss::kMinFrames, r.maxFrames = ss::kMaxFrames, r.order = ss::Order::INDEX, r.repeat = true;
        r.group = 3, r.turnMax = 32, r.turnMin = 4, r.ahead = 16, r.quiet = 6, r.load = .8f, r.margin = 1.2f, r.tight = true;
        r.steady = .15f, r.steadyMax = 32, r.defer = 0, r.open = 2.5f, r.time = .6f, r.fill = .9f, r.drain = true;
        r.turnStart = start, r.turnRound = round;
        const ss::Feedback fb{slots, open, uint8_t(echo && (slots || open)), bf::v10::RescueRule::kBits};
        const auto gap = [&](uint32_t air) { return std::max<uint32_t>(2, spacing(air, multiclient::airAtSf(kRadioPacketLimit, multiclient::kControlSf))); };
        ss::Table t;
        ss::Builder(c, sent, N, kCeiling, true, sf,
                    [&](uint8_t s) { return spacing(bf::dataAir(kCeiling, s), bf::dataAir(kCeiling, 10)); }, backlog, gap, r)
            .build(t, frame, uint16_t(b), fb);
        if (!t.frames) return false;
        if (t.turns) ++turnTables, start = t.nextStart, round = t.nextRound;
        lists += t.members > 0;
        unsigned count = 0, group = 0, served = 0;
        bool got[N]{};
        for (auto& d : c) group += uint16_t(b - d.lastTurn) > ss::kWaitBeacons;
        ss::forEachSlot(t, [&](const ss::Slot& x, uint8_t f) {
            const auto p = x.position;
            ++count;
            if (!got[p]) served += uint16_t(b - c[p].lastTurn) > ss::kWaitBeacons;
            got[p] = true;
            // A span that is taken back leaves no trace in the state of the Gateway.
            if (taken || answers) return;
            worst = std::max(worst, b - lastB[p]), worstF = std::max(worstF, frame + f - last[p]);
            lastB[p] = b, last[p] = sent[p] = frame + f;
            ds::poll(c[p], frame + f, uint16_t(b), true, true, next(p));
            c[p].lastSample = frame + f;
        });
        if (answers) listen(t, b, answers == 2 ? count - 1 : unsigned(choice() % (count + 1)), next);
        if (group > served) ++left, least = std::min(least, served);
        slots = uint8_t(count);
        const auto pace = std::max<uint32_t>(t.frames, gap(ss::beaconAir(t.bits(), t.frames, fb)));
        longest = std::max(longest, unsigned(pace));
        if (rescue) receiveRescue(b, pace);
        frame += pace;
        return true;
    }
    // As in MulticlientLink::receiveData(): sent changes, lastTurn does not.
    void receiveRescue(unsigned b, uint32_t pace) {
        unsigned order[N], n = 0;
        for (unsigned p = 0; p < N; ++p) if (uint16_t(b + 1 - c[p].lastTurn) > ss::kWaitBeacons) order[n++] = p;
        std::sort(order, order + n, [&](unsigned x, unsigned y) { return c[x].lastTurn != c[y].lastTurn ? c[x].lastTurn < c[y].lastTurn : x < y; });
        if (rescue == 2) std::shuffle(order, order + n, choice);
        for (unsigned k = 0; k < n && k < pace; k += rescue == 3 ? 2 : 1) {
            const auto p = order[k];
            worst = std::max(worst, b - lastB[p]);
            lastB[p] = b, last[p] = sent[p] = frame + pace - 1 - k;
            ++rescues;
        }
    }
    unsigned end(unsigned beacons) {
        for (const auto b : lastB) worst = std::max(worst, beacons - b);
        return worst;
    }
};

// 128 Clients that never change: K of them special, the others members of the list.
int cases() {
    struct Case { double ppm; bool silent; unsigned k; uint8_t sf; } all[] = {{5000, false, 4, 10}, {10000, true, 20, 7}, {0, true, 20, 10}};
    bool good = true;
    for (const auto& x : all) {
        Network net{x.ppm};
        for (auto& d : net.c) d.lastPoll = d.lastAnswer = d.lastSample = 999;
        constexpr unsigned beacons = 300;
        for (unsigned b = 1; b <= beacons; ++b) {
            for (unsigned p = 0; p < N; ++p) {
                auto& d = net.c[p];
                const bool special = p < x.k;
                const unsigned period = special ? 60 : 8;
                d.flags = C::kSample | C::kAnswer, d.delivery = 255, d.rate = 1.0f / float(period);
                if (x.silent && !special) continue;  // It announced a sample later than 254 frames.
                d.flags |= C::kKnownDue;
                d.nextDue = net.frame + 1 + (period - 1 + p * 7 % period - net.frame % period) % period;
                if (x.silent) d.missed = 3, d.unanswered = 3;
            }
            if (!net.step(b, 0, false, false, [&](uint8_t) { return x.sf; }, [](uint8_t) { return false; }, [](uint8_t) { return uint8_t(1); })) return 1;
        }
        const auto worst = net.end(beacons);
        printf("ppm=%g SF%u, %u %s: longest wait %u of %u Beacons, %u tables of turns\n", x.ppm, x.sf, x.k,
               x.silent ? "silent Clients" : "Clients with a long period", worst, beacons, net.turnTables);
        good = good && worst <= 35;
    }
    return good ? 0 : 1;
}

// Clients overdue by one Beacon and nothing else to place. Prints Clients, frames, slots, frames to the next Beacon, complete.
int floors(double ppm, uint8_t sf) {
    const Network net{ppm};
    const auto gap = [&](uint32_t air) { return std::max<uint32_t>(2, net.spacing(air, multiclient::airAtSf(kRadioPacketLimit, multiclient::kControlSf))); };
    const ss::Feedback fb{0, 0, 0, bf::v10::RescueRule::kBits};
    for (unsigned waiting = 1; waiting <= N; ++waiting) {
        C c[N]{};
        const uint32_t sent[N]{};
        for (auto& d : c) d.flags = C::kKnownDue | C::kAnswer | C::kSample, d.lastPoll = d.lastAnswer = d.lastSample = 999, d.nextDue = 2000;
        ss::Table t;
        ss::Builder(c, sent, uint16_t(waiting), kCeiling, true, [&](uint8_t) { return sf; },
                    [&](uint8_t s) { return net.spacing(bf::dataAir(kCeiling, s), bf::dataAir(kCeiling, 10)); }, [](uint8_t) { return false; }, gap)
            .build(t, 1000, ss::kWaitBeacons + 1, fb);
        if (!t.frames) return 1;
        printf("%u %u %u %u %d\n", waiting, t.frames, t.slots, std::max<unsigned>(t.frames, gap(ss::beaconAir(t.bits(), t.frames, fb))), t.complete);
    }
    return 0;
}

int main(int n, char** a) {
    if (n == 4 && !strcmp(a[1], "floor")) return floors(atof(a[2]), uint8_t(atoi(a[3])));
    if (n == 2 && !strcmp(a[1], "cases")) return cases();
    if (n < 5) return puts("usage: wait_search PPM SFMODE BEACONS SEED [BACK [RESCUE]] | wait_search floor PPM SF | wait_search cases"), 2;
    const int mode = atoi(a[2]);
    const unsigned beacons = unsigned(atoi(a[3]));
    const int back = n > 5 ? atoi(a[5]) : 0;
    std::mt19937 g(unsigned(atoi(a[4])));
    auto u = [&] { return std::uniform_real_distribution<double>(0, 1)(g); };
    Network net{atof(a[1]), n > 6 ? atoi(a[6]) : 0};
    uint8_t sf[N];
    bool backlog[N];
    for (unsigned b = 1; b <= beacons; ++b) {
        // Each part of 41 Beacons has another share of starved Clients and another kind of the others.
        const unsigned part = b / 41, starved = part < 3 ? N - 1 : 1 + part * 37 % (N - 1), kind = part % 5;
        for (unsigned p = 0; p < N; ++p) {
            auto& d = net.c[p];
            const bool idle = (p * 7 + part) % N < starved;
            d.flags = C::kSample | C::kAnswer;
            d.delivery = uint8_t(idle ? 1 : 255), d.missed = 0, d.unanswered = 0;
            if (idle) {
                // Late announcements, silence, slow Clients without announcements, slow random ones.
                const unsigned type = (p + part / 5) % 4;
                d.rate = 1e-4f;
                if (type < 2) d.flags |= C::kKnownDue, d.nextDue = net.frame + 100000;
                // Three missed samples that were due let the Gateway take the slots back. Before a Client waits too long,
                // it has no known need, so that the group is as large as possible.
                if (back > 1 && uint16_t(b - d.lastTurn) > ss::kWaitBeacons) d.flags |= C::kKnownDue, d.nextDue = net.frame;
                else if (type == 1) d.missed = 3, d.unanswered = 3;
                else if (type == 3) d.flags |= C::kIrregular;
            } else {
                d.rate = float(1 / (1 + 7 * u()));
                if (kind == 0 || (kind == 4 && p % 2)) d.flags |= C::kKnownDue, d.nextDue = net.frame + uint32_t(u() * 3);
                else if (kind == 1) d.flags |= C::kKnownDue, d.rate = 1 / 8.f, d.nextDue = net.frame + (p * 5) % 8;
                else if (kind == 2) d.flags |= C::kIrregular;
                else if (kind == 3) d.rate = 1 / 8.f;
                else d.flags |= C::kIrregular;
            }
            sf[p] = uint8_t(mode == 0 ? 10 : mode == 2 ? (idle ? 10 : 7) : 7 + int(u() * 4));
            backlog[p] = u() < .3;
        }
        if (!net.step(b, uint8_t(b % 3 == 0 ? 0 : b % 3 == 1 ? 16 : 31), true, back == 1 && b % 3, [&](uint8_t p) { return sf[p]; },
                      [&](uint8_t p) { return backlog[p]; }, [&](uint8_t) { return uint8_t(1 + u() * 254); }, back > 1 ? back : 0)) {
            puts("no span");
            return 1;
        }
    }
    net.end(beacons);
    if (back > 1) printf("DeadSpan: %u spans taken back in part, %u in full, at most %u in a row; ", net.partial, net.full, net.undoneMost);
    printf("ppm=%s sf=%d back=%d rescue=%d (%u DATA): longest wait %u Beacons, %u frames (%.0f min); longest gap %u; lists %u, of turns %u; "
           "left overdue Clients out %u times, fewest served then %d\n",
           a[1], mode, back, net.rescue, net.rescues, net.worst, net.worstF, net.worstF * .125, net.longest, net.lists, net.turnTables, net.left, net.left ? int(net.least) : -1);
}
