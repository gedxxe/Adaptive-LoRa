# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Checks for the analytical wait enumeration and its early-stop case."""
from fractions import Fraction
from math import ceil
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import unittest
from unittest.mock import patch

from tools.experiments.bounds import wait_bound


class WaitBoundTest(unittest.TestCase):
    def test_complete_candidate_can_stop_search(self):
        # The second candidate can fit the group at SF7, after which the
        # higher-scoring third candidate might never be evaluated.
        first = wait_bound.Capacity(1, 1, 1, 2, 2)
        possible_stop = wait_bound.Capacity(6, 2, 6, 3, 3)
        later = wait_bound.Capacity(9, 8, 9, 4, 4)
        self.assertEqual(1, wait_bound.guaranteed_service((first, possible_stop, later), 6))

    def test_all_candidates_required_when_group_cannot_fit(self):
        first = wait_bound.Capacity(1, 1, 1, 2, 2)
        later = wait_bound.Capacity(9, 8, 9, 3, 3)
        self.assertEqual(8, wait_bound.guaranteed_service((first, later), 10))

    def test_a_table_full_of_the_group_has_no_room_for_a_list(self):
        # The proof rules such a table out by its score. A list would raise that score.
        model = wait_bound.span
        for frames in wait_bound.SPANS:
            for feedback in (46, 46 + 216, 46 + 216 + 8 * 31 + 32 + 72):
                for ppm in wait_bound.LIMITS_PPM:
                    option = wait_bound.capacity(frames, ppm, feedback, False)
                    if option is None or option.entries == model.MAX_ENTRIES:
                        continue
                    air = wait_bound.AIRTIME
                    size = model.BEACON_FIXED + (feedback + frames + 10 * (option.entries + 1) + 7) // 8
                    self.assertTrue(size > model.PACKET_LIMIT or wait_bound.pacing_frames(air[size], ppm) > frames)
        self.assertGreater(model.list_bits(1, clients=1), 10)
        self.assertRaises(ValueError, model.list_beacon_bytes, 1, 16, n=63)

    def test_feedback_covers_a_span_with_a_list(self):
        self.assertIn(46 + 216 + 8 * 31 + 32 + 72, wait_bound.FEEDBACK_BITS)

    def test_budget_reserves_the_maximum_encoded_beacon(self):
        self.assertEqual(wait_bound.Capacity(64, 7, 28, 2, 2, 2), wait_bound.capacity(2, 0, 46, False))
        self.assertIsNone(wait_bound.capacity(18, 5000, 469, False))
        self.assertEqual(wait_bound.Capacity(53, 53, 53, 38, 38), wait_bound.capacity(32, 5000, 469, True))

    def test_a_ruled_out_table_gives_no_least_number(self):
        # The full first table loses to the second one, which is the only one that can leave a Client out.
        first = wait_bound.Capacity(1, 1, 1, 9, 9)
        second = wait_bound.Capacity(9, 8, 9, 3, 3)
        self.assertEqual(8, wait_bound.guaranteed_service((first, second), 10))
        # Eight free Clients fill what the second one guarantees. An entry of a blocked Client can still take one place.
        self.assertEqual(8, wait_bound.guaranteed_service((first, second), 8))

    def test_blocked_clients_can_only_lengthen_the_wait(self):
        with patch.object(wait_bound, "rank_service", return_value=[wait_bound.CLIENTS] + [1] * 2 + [2] * 126):
            # Three or more free Clients give two entries in each Beacon, one or two give one. By hand, position 2k needs
            # k + 1 Beacons if nobody is blocked and k + 2 with two blocked. With 127 blocked each Beacon may serve one.
            self.assertEqual(16 + 65, wait_bound.wait_bound(0))
            self.assertEqual(16 + 66, wait_bound.wait_bound(0, 2))
            self.assertEqual(16 + 128, wait_bound.wait_bound(0, 127))

    def test_client_spacing_is_that_of_the_firmware(self):
        # The Client account has its own burst: SF10 DATA of 81 B and the reserve of 2 s.
        self.assertEqual([28, 19, 13, 6, 1], [wait_bound.client_spacing(ppm) for ppm in wait_bound.LIMITS_PPM])

    def test_shortest_span_of_the_search(self):
        # Proposition 2, for every integer length and for the lengths that the Builder tries.
        model, lengths = wait_bound.span, wait_bound.SPANS
        beta, gamma = Fraction(11 * 2048, 3600), Fraction(2048, 3600)

        def air(n, frames):
            return Fraction(model.beacon_us(n, frames, n), 1000)

        self.assertEqual(list(lengths), sorted({wait_bound.searched_length(f) for f in range(2, 33)}))
        longer = missing = 0
        for ppm in wait_bound.LIMITS_PPM[:-1]:
            budget = Fraction((ppm * 3600 - wait_bound.BURST_US) * 7500, 3_600_000_000)
            for hundredths in range(1, 801):
                rate = Fraction(hundredths, 100)
                spans = []
                for frames in range(2, 33):
                    n = ceil(rate * frames)
                    if n <= 64 and model.beacon_bytes(n, frames, n) <= model.PACKET_LIMIT and air(n, frames) <= budget * frames:
                        spans.append(frames)
                if not spans:
                    continue
                rest = budget - gamma - beta * rate
                self.assertGreater(rest, 0)
                least = max(2, ceil(Fraction(6051, 10) / rest))
                most = max(2, ceil((Fraction(6274, 10) + beta) / rest))
                self.assertTrue(least <= spans[0] <= most)
                tried = [frames for frames in spans if frames in lengths]
                if not tried:
                    missing += 1
                    continue
                self.assertTrue(wait_bound.searched_length(least) <= tried[0] <= wait_bound.searched_length(most))
                longer += tried[0] > spans[0]
                if (ppm, hundredths) == (7000, 101):
                    self.assertEqual((17, 18), (spans[0], tried[0]))
        self.assertGreater(longer, 0)
        self.assertGreater(missing, 0)

    def test_a_short_complete_table_lowers_the_floor(self):
        # Six Clients: the first table scores 5/4. The second one serves them all and replaces it with 6/9, so the
        # last one, which reaches 4/4, can win and leave two Clients out.
        first = wait_bound.Capacity(5, 5, 5, 2, 2, 2)
        short = wait_bound.Capacity(9, 6, 9, 3, 3, 3)
        later = wait_bound.Capacity(4, 4, 4, 2, 2, 2)
        options = (first, short, later)
        self.assertEqual(wait_bound.score(5, 2), wait_bound.prefix_score(options, 6))
        self.assertEqual(wait_bound.score(6, 3), wait_bound.required_score(options, 6))
        self.assertEqual(4, wait_bound.guaranteed_service(options, 6))
        with patch.object(wait_bound, "SHORT_SPAN", 0):
            self.assertEqual(5, wait_bound.guaranteed_service(options, 6))
        header = (Path(__file__).resolve().parents[1] / "src/common/protocol/span_schedule.h").read_text(encoding="utf-8")
        self.assertIn(f"kShortSpan = {wait_bound.SHORT_SPAN};", header)

    @staticmethod
    def build_search(folder):
        root = Path(__file__).resolve().parents[1]
        protocol = [f"src/common/protocol/{name}.cpp" for name in ("freshness_scheduler", "multiclient_protocol", "frame_codec")]
        binary = Path(folder) / "wait_search"
        subprocess.run([os.environ.get("CXX", "g++"), "-std=c++17", "-O2", "-Wall", "-Wextra", "-Iinclude", "-Isrc", "-o", str(binary),
                        "tools/experiments/bounds/wait_search.cpp", *protocol], cwd=root, check=True, capture_output=True)
        return binary

    @unittest.skipUnless(shutil.which(os.environ.get("CXX", "g++")), "C++ compiler required")
    def test_firmware_tables_and_spans_taken_back_in_part(self):
        # ERR-310: DeadSpan of the firmware leaves spans that end with an answer although early slots are taken back.
        with tempfile.TemporaryDirectory() as folder:
            binary = self.build_search(folder)
            self.check_floor(binary)
            for ppm, bound in ((10000, 31), (0, 73)):
                with self.subTest(limit_ppm=ppm):
                    text = subprocess.run([str(binary), str(ppm), "2", "600", "1", "2"], check=True, capture_output=True, text=True).stdout
                    part, full, run = map(int, re.search(r"(\d+) spans taken back in part, (\d+) in full, at most (\d+) in a row", text).groups())
                    self.assertGreater(part, 0)
                    self.assertEqual((0, 2), (full, run))
                    self.assertLessEqual(int(re.search(r"longest wait (\d+)", text)[1]), bound)

    def check_floor(self, binary):
        # The chosen table never scores less than the floor of the proof. The score of the first pass alone is no floor.
        below = {}
        for ppm in wait_bound.LIMITS_PPM:
            options = [wait_bound.capacity(frames, ppm, wait_bound.HEADER_BITS, False) for frames in wait_bound.SPANS]
            options = [o for o in (*options, wait_bound.capacity(32, ppm, wait_bound.HEADER_BITS, True)) if o is not None]
            for sf in (7, 10):
                text = subprocess.run([str(binary), "floor", str(ppm), str(sf)], check=True, capture_output=True, text=True).stdout
                rows = [tuple(map(int, line.split())) for line in text.splitlines()]
                self.assertEqual(wait_bound.CLIENTS, len(rows))
                for waiting, frames, slots, gap, complete in rows:
                    reached = wait_bound.score(slots, gap)
                    self.assertGreaterEqual(reached, wait_bound.required_score(options, waiting), (ppm, sf, waiting))
                    if reached < wait_bound.prefix_score(options, waiting):
                        self.assertTrue(complete and frames <= wait_bound.SHORT_SPAN)
                        below[ppm, sf, waiting] = (frames, slots, gap)
        self.assertEqual((6, 16, 6), below[20000, 7, 16])

    def test_report_limits(self):
        root = Path(__file__).resolve().parents[1]
        report = (root / "docs/research/README.md").read_text(encoding="utf-8")
        for ppm, free, rescue in zip(wait_bound.LIMITS_PPM, (21, 21, 21, 27, 35), (48, 39, 33, 32, 35), strict=True):
            with self.subTest(limit_ppm=ppm):
                label = f"{ppm / 10000:g} %" if ppm else "No limit"
                self.assertEqual(free, wait_bound.wait_bound(ppm))
                self.assertEqual(rescue, wait_bound.rescue_wait_bound(ppm))
                row = (label, wait_bound.client_spacing(ppm), free, rescue, wait_bound.undone_bound(free), wait_bound.undone_bound(rescue))
                self.assertTrue(f"| {' | '.join(map(str, row))} |" in report, "the report has another bound")


if __name__ == "__main__":
    unittest.main()
