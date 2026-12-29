# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""The compiled wire-v7 selector follows Section 5 of docs/research/README.md at commit 07bd457.

Python repeats the reservation, the rotation sweep and Algorithm 1 from the
equations, with exact integer times. Both sides see the same random SFs, poll
results and frames that are not sent.
"""
import math
import os
from pathlib import Path
import random
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
SOURCES = ("src/common/protocol/freshness_scheduler.cpp", "src/common/protocol/multiclient_protocol.cpp",
           "src/common/protocol/frame_codec.cpp")
# Input: "N payload frames", then "sent DATA-SFs Request-SFs outcomes" for each frame, one digit per
# Client: SF minus 7, and 0 = no Request, 1 = Request only, 2 = accepted DATA.
# Output: sweep, reservation in us, registry positions of the group.
HARNESS = r"""
#include "common/protocol/freshness_scheduler.h"
#include <iostream>
#include <string>
#include <vector>
using namespace adaptive_lora::multiclient;
int main() {
    unsigned n, bytes, frames;
    while (std::cin >> n >> bytes >> frames) {
        std::vector<PositionHistory> history(n);
        std::vector<uint8_t> sf(n), request(n);
        uint32_t turn = 0;
        for (uint32_t frame = 1; frame <= frames; ++frame) {
            unsigned sent;
            std::string s, r, outcome;
            std::cin >> sent >> s >> r >> outcome;
            for (unsigned i = 0; i < n; ++i) { sf[i] = s[i] - '0' + 7; request[i] = r[i] - '0' + 7; }
            const auto group = selectFreshness(1, bytes, sf.data(), request.data(), history.data(), n, frame, turn + 1);
            Plan plan;
            plan.count = group.count;
            for (unsigned k = 0; k < group.count; ++k)
                plan.slots[k] = {1, uint8_t(bytes), sf[registryPosition(group.nodes[k].id, 1)]};
            std::cout << rotationSweepFrames(1, bytes, sf.data(), request.data(), n) << ' ' << reservationUs(plan, group);
            turn += sent;
            for (unsigned k = 0; k < group.count; ++k) {
                const auto i = registryPosition(group.nodes[k].id, 1);
                std::cout << ' ' << i;
                if (!sent) continue;
                history[i].turn(frame, turn);
                if (outcome[i] > '0') history[i].request();
                if (outcome[i] > '1') history[i].delivery(frame);
            }
            std::cout << '\n';
        }
    }
}
"""


def airtime(size, sf):
    """Microseconds at 125 kHz, coding rate 4/5, 8 preamble symbols, explicit header and CRC."""
    symbols = max(0, -(-(8 * size - 4 * sf + 44) // (4 * sf)))
    return (2 ** sf * 8 * (4 * (8 + 8 + 5 * symbols) + 17)) // 4


def reservation(members, size):
    """T_res without the 0.3 s at the end, for (DATA SF, Request SF) of each member."""
    n = len(members)
    slots = sorted((airtime(size + 48, sf) + 160000 for sf, _ in members), reverse=True)
    requests = 340000 + sum(airtime(69, sf) + 160000 for _, sf in members) + 160000
    feedback = 4 * airtime(95 + 4 * n, 9) + 340000 + 3 * (160000 + 580000) + 160000 + 580000
    return (airtime(113 + 3 * n, 9) + requests + airtime(93 + 18 * n, 9) + feedback + 2 * 240000
            + sum(slots) + 3 * sum(slots[:4]))


class Port:
    """Freshness Mode with its default settings."""

    def __init__(self, n, size, packet_age=True):
        self.size, self.packet_age, self.sent, self.cache = size, packet_age, 0, {}
        self.clients = [{"n": 0, "m": 0, "g": 0, "r": 0, "d": 0, "poll": None, "data": None, "turn": 0} for _ in range(n)]

    def fits(self, members):
        key = tuple(sorted(members))
        if key not in self.cache:
            self.cache[key] = len(key) <= 8 and reservation(key, self.size) + 300000 <= 15000000
        return self.cache[key]

    def sweep(self, sfs):
        frames, group = 1, []
        for member in sfs:
            if not self.fits(group + [member]):
                frames, group = frames + 1, []
            group.append(member)
        return frames

    def select(self, k, sfs):
        sweep = self.sweep(sfs)
        keys = []
        for i, c in enumerate(self.clients):
            phi = (c["m"] + 0.5) / (c["n"] + 1)
            gap = min((c["g"] + 1) / (c["n"] + 1), sweep)
            rate = min(2, max(1e-4, -math.log(1 - phi) / gap))
            x = k if c["poll"] is None else k - c["poll"]
            h = k + 1 if c["data"] is None else k - c["data"]
            q = 1 - math.exp(-rate * x)
            z = min(h, 1 / rate - x * math.exp(-rate * x) / q) if self.packet_age else 0
            index = rate * q * (c["d"] + 1) / (c["r"] + 2) * (h * h - z * z)
            wait = self.sent + 1 - c["turn"]
            overdue = wait >= max(2, 2 * sweep)
            keys.append((overdue, 0 if overdue else index, wait, -i))
        group = []
        for i in sorted(range(len(keys)), key=keys.__getitem__, reverse=True):
            if self.fits([sfs[j] for j in group] + [sfs[i]]):
                group.append(i)
        return sweep, sorted(group), keys

    def commit(self, k, group, outcome):
        """Count one sent frame. Returns the longest wait that it ends."""
        self.sent += 1
        longest = 0
        for i in group:
            c = self.clients[i]
            longest = max(longest, self.sent - c["turn"])
            for count in "nmg":
                c[count] *= 15 / 16
            c["n"] += 1
            c["g"] += k - (c["poll"] or 0)
            c["poll"], c["turn"] = k, self.sent
            if outcome[i] > 0:
                c["m"] += 1
                c["r"], c["d"] = c["r"] * 15 / 16 + 1, c["d"] * 15 / 16
            if outcome[i] > 1:
                c["d"] += 1
                c["data"] = k
        return longest


def histories():
    """Random networks: (N, payload, frames), each frame (sent, SFs, outcomes)."""
    rng = random.Random(88)
    for n, frames in ((1, 40), (2, 80), (3, 80), (4, 120), (5, 160), (9, 200), (17, 250), (40, 300), (128, 500)):
        for size in (32, rng.randint(1, 64)):
            skipped = rng.choice((0, 0.3, 0.7))
            request = [rng.choice((0, 0.1, 0.5, 0.9)) for _ in range(n)]
            data = [rng.uniform(0.2, 1) for _ in range(n)]
            sfs = [rng.randint(7, 10) for _ in range(n)]
            boost = [9] * n
            rows = []
            for _ in range(frames):
                if rng.random() < 0.05:
                    sfs[rng.randrange(n)] = rng.randint(7, 10)
                if rng.random() < 0.1:
                    boost[rng.randrange(n)] = rng.choice((9, 10))
                outcome = [(rng.random() < p) * (1 + (rng.random() < d)) for p, d in zip(request, data)]
                rows.append((rng.random() >= skipped, [(s, max(s, b)) for s, b in zip(sfs, boost)], outcome))
            yield n, size, rows


@unittest.skipUnless(shutil.which(os.environ.get("CXX", "g++")), "C++ compiler required")
class SelectorPortTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.runs = list(histories())
        text = []
        for n, size, rows in cls.runs:
            text.append(f"{n} {size} {len(rows)}")
            for sent, sfs, outcome in rows:
                digits = ("".join(str(v) for v in column)
                          for column in ([s - 7 for s, _ in sfs], [r - 7 for _, r in sfs], outcome))
                text.append(" ".join((str(int(sent)), *digits)))
        with tempfile.TemporaryDirectory(prefix="selector-port-") as work:
            source = Path(work) / "harness.cpp"
            program = Path(work) / ("harness.exe" if os.name == "nt" else "harness")
            source.write_text(HARNESS, encoding="utf-8")
            subprocess.run([os.environ.get("CXX", "g++"), "-std=c++17", "-O2", "-Iinclude", "-Isrc", str(source),
                            *SOURCES, "-o", str(program)], cwd=ROOT, check=True)
            done = subprocess.run([str(program)], input="\n".join(text) + "\n", check=True, capture_output=True,
                                  text=True, timeout=60)
        cls.compiled = [[int(v) for v in line.split()] for line in done.stdout.splitlines()]

    def replay(self, **port_options):
        """Groups, groups that differ, and the largest wait of each run with its bound."""
        lines = iter(self.compiled)
        groups, different, waits = 0, [], []
        for n, size, rows in self.runs:
            port = Port(n, size, **port_options)
            longest, largest_sweep = 0, 0
            for k, (sent, sfs, outcome) in enumerate(rows, 1):
                sweep, reserved, *group = next(lines)
                expected_sweep, expected, keys = port.select(k, sfs)
                self.assertEqual(expected_sweep, sweep)
                self.assertEqual(reservation([sfs[i] for i in group], size), reserved)
                groups += 1
                # The firmware uses 32-bit floats: only Clients with equal indices may change places.
                changed = [keys[i] for i in set(expected) ^ set(group)]
                values = [key[1] for key in changed]
                if changed and (any(key[0] for key in changed) or max(values) - min(values) > 1e-4 * max(values)):
                    different.append((n, k, expected, group))
                if sent:
                    largest_sweep = max(largest_sweep, sweep)
                    longest = max(longest, port.commit(k, group, outcome))
            longest = max([longest] + [port.sent - c["turn"] for c in port.clients])
            waits.append((longest, max(2, 2 * largest_sweep) + n - 1))
        self.assertIsNone(next(lines, None))
        return groups, different, waits

    def test_groups_and_reservations_agree(self):
        groups, different, waits = self.replay()
        self.assertEqual(sum(len(rows) for _, _, rows in self.runs), groups)
        self.assertEqual([], different[:3])
        for longest, bound in waits:
            self.assertLessEqual(longest, bound)

    def test_a_changed_term_is_found(self):
        _, different, _ = self.replay(packet_age=False)
        self.assertGreater(len(different), 100)

    def test_group_sizes_of_the_report(self):
        for sf, clients in ((7, 3), (8, 2), (9, 2), (10, 1)):
            port = Port(1, 32)
            member = (sf, max(9, sf))
            self.assertTrue(port.fits([member] * clients))
            self.assertFalse(port.fits([member] * (clients + 1)))


if __name__ == "__main__":
    unittest.main()
