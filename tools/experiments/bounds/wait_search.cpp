// SPDX-License-Identifier: GPL-3.0-only
// Search for the longest wait for a table slot (Proposition 3 of the report): 128 Clients with hostile announcements run
// through the slot tables of the firmware. Usage: wait_search PPM SFMODE BEACONS SEED. PPM 0 means no limit,
// SFMODE 0 SF10 for all, 1 random, 2 SF10 for the Clients that wait and SF7 for the others.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>
#include "common/protocol/span_schedule.h"
using namespace adaptive_lora;
namespace ss = span_schedule; namespace ds = demand_schedule; namespace bf = beacon_frame;
int main(int, char** a) {
    const double ppm = atof(a[1]); const int mode = atoi(a[2]), beacons = atoi(a[3]); std::mt19937 g(atoi(a[4]));
    auto u = [&] { return std::uniform_real_distribution<double>(0, 1)(g); };
    constexpr unsigned N = 128; constexpr uint8_t ceiling = 32;
    const auto rate = [&](double burst) { return (ppm * 3600 - burst) / 3600e6; };
    const double gw = ppm ? rate(1167360 + 2e6) : 1, cl = ppm ? rate(bf::dataAir(ceiling, 10) + 2e6) : 1;
    ds::Client c[N]{}; uint32_t sent[N]{}, last[N]{}, lastB[N]{}; uint8_t sf[N]; bool back[N];
    uint32_t frame = 1; unsigned worst = 0, worstF = 0, left = 0, least = 999, longest = 0; uint8_t m = 0;
    for (int b = 1; b <= beacons; ++b) {
        for (unsigned p = 0; p < N; ++p) {
            auto& d = c[p]; const unsigned starved = b < 97 ? N - 1 : 1 + (b / 97) * 37 % (N - 1);
            const bool idle = (p * 7 + b / 97) % N < starved;
            d.flags = uint8_t(ds::Client::kSample | ds::Client::kAnswer | ds::Client::kKnownDue);
            d.nextDue = idle ? frame + 100000 : frame + uint32_t(u() * 3); d.rate = idle ? 1e-4f : float(1 / (1 + 7 * u()));
            d.delivery = uint8_t(idle ? 1 : 255); d.missed = 3; d.unanswered = uint8_t(idle && p % 2 ? 3 : 0);
            sf[p] = uint8_t(mode == 0 ? 10 : mode == 2 ? (idle ? 10 : 7) : 7 + int(u() * 4)); back[p] = u() < .3;
        }
        const ss::Feedback fb{m, uint8_t(b % 3 == 0 ? 0 : b % 3 == 1 ? 16 : 31), 1};
        ss::Table t;
        ss::Builder(c, sent, N, ceiling, true, [&](uint8_t p) { return sf[p]; },
                    [&](uint8_t s) { return uint32_t(std::ceil(bf::dataAir(ceiling, s) / (cl * 7.5e6))); }, [&](uint8_t p) { return back[p]; },
                    [&](uint32_t air) { return std::max<uint32_t>(2, uint32_t(std::ceil(air / (gw * 7.5e6)))); }).build(t, frame, uint16_t(b), fb);
        if (!t.frames) { puts("no span"); return 1; }
        unsigned group = 0, served = 0;
        for (auto& d : c) group += uint16_t(b - d.lastTurn) > 16;
        unsigned slots = 0;
        ss::forEachSlot(t, [&](const ss::Slot& x, uint8_t f) {
            auto& d = c[x.position]; served += uint16_t(b - d.lastTurn) > 16; ++slots;
            worst = std::max<unsigned>(worst, b - lastB[x.position]); worstF = std::max(worstF, frame + f - last[x.position]);
            lastB[x.position] = b; last[x.position] = frame + f; sent[x.position] = frame + f;
            ds::poll(d, frame + f, uint16_t(b), u() < .7, true, uint8_t(1 + u() * 254));
        });
        if (group > served) ++left, least = std::min(least, served);
        m = uint8_t(slots);
        const auto gap = std::max<uint32_t>(t.frames, uint32_t(std::ceil(ss::beaconAir(t.bits(), t.frames, fb) / (gw * 7.5e6))));
        longest = std::max<unsigned>(longest, gap); frame += gap;
    }
    for (unsigned p = 0; p < N; ++p) worst = std::max<unsigned>(worst, beacons - lastB[p]);
    printf("ppm=%s sf=%d: longest wait %u Beacons, %u frames (%.0f min); longest gap %u; left group 1 waiting %u times, fewest served then %d\n",
           a[1], mode, worst, worstF, worstF * .125, longest, left, left ? int(least) : -1);
}
