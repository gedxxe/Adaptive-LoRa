# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""The Python model of the wire-v9 span against the firmware constants and known values."""
import random
import re
import unittest
from pathlib import Path

from tools import model_span_frame as span

HEADER = Path(__file__).resolve().parents[1] / "src/common/protocol/span_schedule.h"


class SpanFrameModel(unittest.TestCase):
    def test_sizes(self):
        self.assertEqual(span.beacon_bytes(0, 2), 114)
        self.assertEqual(span.beacon_bytes(64, 16, 64), 204)
        self.assertEqual(span.beacon_bytes(64, 32, 128), 214)
        self.assertEqual(span.beacon_bytes(54, 32, 128, 31), 237)
        self.assertEqual(span.beacon_bytes(20, 32, 60, repeats=20), 166)
        self.assertRaises(ValueError, span.beacon_bytes, 54, 32, 128, 31, 1)
        self.assertEqual(span.beacon_bytes(54, 32, 128, 31, wire=10), 236)
        self.assertEqual(span.beacon_bytes(20, 32, 60, repeats=20, wire=10), 165)
        self.assertRaises(ValueError, span.beacon_bytes, 65, 16)
        self.assertRaises(ValueError, span.beacon_bytes, 8, 1)
        self.assertRaises(ValueError, span.beacon_bytes, 8, 16, repeats=9)

    def test_table_slots_of_the_report(self):
        full = span.airtime_us(span.PACKET_LIMIT, span.Phy(sf=span.BEACON_SF))
        self.assertEqual([span.slots_in_frame(32, sf, full) for sf in range(7, 11)], [11, 8, 5, 3])
        self.assertEqual([span.slots_in_frame(32, sf) for sf in range(7, 11)], [14, 10, 7, 4])

    def test_largest_tables(self):
        self.assertEqual([span.largest_table(f, 0.01) for f in (2, 11, 12, 15)], [0, 20, 33, 64])
        self.assertEqual([span.largest_table(16, 0.01, o, e) for o, e in ((16, 1), (31, 1), (31, 6))], [54, 43, 10])
        self.assertEqual([span.largest_table(f, 0.005) for f in (20, 24, 32)], [0, 19, 57])

    def test_list_sizes(self):
        # The two forms of report A3, 128 and 64 places of the registry.
        self.assertEqual([span.list_bits(n, clients=n) for n in (64, 128)], [216, 408])
        self.assertEqual([span.list_bits(n, cycle=8, clients=n) for n in (64, 128)], [396, 780])
        self.assertEqual(span.list_bits(128, rounds=8), 536)
        self.assertEqual(span.list_beacon_bytes(108, 14, 214), 108 + (46 + 14 + 368 + 214 + 7) // 8)
        self.assertEqual(span.list_beacon_bytes(108, 14, 214, wire=10), 188)
        self.assertRaises(ValueError, span.list_bits, 0)
        self.assertRaises(ValueError, span.list_bits, 65, clients=64)
        self.assertRaises(ValueError, span.list_beacon_bytes, 64, 16, 217)
        self.assertRaises(ValueError, span.list_beacon_bytes, 128, 32, 216, 31, 1, rounds=8)

    def test_capacity_with_a_list_at_one_percent(self):
        self.assertEqual(max(span.largest_table(f, 0.01) * 2 / f for f in range(2, 33)), 128 / 15)
        best = lambda members, **kind: max((span.list_capacity(members, f, 0.01, **kind) * 2 / f, f) for f in range(2, 33))
        self.assertEqual(best(64), (216 * 2 / 14, 14))
        self.assertEqual(best(128), (216 * 2 / 15, 15))
        self.assertEqual(best(64, cycle=8), (192 * 2 / 17, 17))
        self.assertEqual(best(128, cycle=8), (188 * 2 / 18, 18))

    def test_mixed_repeats_exceed_equal_ones(self):
        # 23 entries of five slots, two of four and five of one: 128 slots in 14 frames. With the header of
        # wire v11 the Beacon at 1 % needs one frame more, 17.07 slots in 15 s.
        table = [[] for _ in range(14)]
        rows = [(0, 3)] * 11 + [(1, 3)] * 12 + [(2, 3)] * 2 + [(2, 0)] * 5
        for p, (offset, every) in enumerate(rows):
            table[offset].append((p, 7, every))
        beacon = span.SpanBeacon(32, tuple(map(tuple, table)), 14, (1,) * 128)
        self.assertEqual(span.decode_span(span.encode_span(beacon)), beacon)
        self.assertEqual(sum(map(len, span.span_slots(beacon.table))), 128)
        self.assertEqual(span.spacing(span.beacon_us(30, 14, 128, repeats=25), 0.01), 15)
        size = span.beacon_bytes(30, 14, 128, repeats=25, wire=10)
        self.assertEqual(span.spacing(span.airtime_us(size, span.Phy(sf=span.BEACON_SF)), 0.01), 14)

    def test_rescue_slot_covers_its_clock_error(self):
        self.assertEqual([span.rescue_slack_us(c) for c in (1, 32, 64)], [492_960, 533_920, 574_880])
        for ceiling in range(1, 65):
            self.assertGreaterEqual(span.rescue_slack_us(ceiling), 2 * span.RESCUE_US * span.DRIFT_PPM // 10**6)
            self.assertGreaterEqual(min(span.rescue_margin_us(ceiling)), 6_000)
        self.assertEqual(span.rescue_margin_us(32), (26_960, 26_960))

    def test_slot_guard_covers_the_time_since_the_beacon(self):
        self.assertEqual(span.slot_us(32, 7, 31), span.slot_us(32, 7))
        for f in range(32):
            guard = span.slot_us(32, 7, f) - span.frame.slot_us(32, 7)
            self.assertGreaterEqual(guard, 2 * (f + 1) * span.FRAME_US * span.DRIFT_PPM // 10**6)

    def test_paced_beacons_stay_below_the_limit(self):
        for frames in range(8, 33):
            n = span.largest_table(frames, 0.01)
            if n:
                count = 3_600_000_000 // (frames * span.FRAME_US) + 1
                self.assertLessEqual(count * span.beacon_us(n, frames, n), 36_000_000)

    def test_firmware_uses_the_same_values(self):
        source = HEADER.read_text(encoding="utf-8")
        value = lambda name: int(re.search(rf"\b{name} = (\d+);", source)[1])
        self.assertEqual([value(name) for name in ("kFrameUs", "kMinFrames", "kMaxFrames", "kEntries", "kSlots", "kFrameSlots", "kReserved", "kOpenAcks", "kEchoes", "kGroupSlots")],
                         [span.FRAME_US, span.MIN_FRAMES, span.MAX_FRAMES, span.MAX_ENTRIES, span.MAX_SLOTS, span.MAX_FRAME_SLOTS, span.RESERVED, span.MAX_OPEN_ACKS, span.MAX_ECHOES, span.GROUP_SLOTS])
        self.assertIn("(43 + back.extra + frames + bits + back.slots + open + 7) / 8", source)
        self.assertIn("return 12 + 8 * ((count_ + 7u) / 8);", source)
        self.assertIn("listHead() + 2 + 7 + 3 + n * (rounds_ > 1 ? 3 : 2)", source)
        self.assertIn("listHead()) + 2 + width(cycle_)", source)
        self.assertEqual(span.CLOCK_GUARD_US, 48_000)


class SpanBeaconModel(unittest.TestCase):
    def test_cpp_frame_guard(self):
        body = bytes.fromhex("2a100000001000040403020140c0704024140b060341c0f0804424130a0fffff80")
        beacon = span.SpanBeacon(1, ((), tuple((p, 7, 0) for p in range(21))))
        self.assertEqual(span.encode_span(beacon), body)
        self.assertEqual(span.decode_span(body), beacon)
        self.assertEqual(span.span_calendar(beacon), ((1_078_304, 1_316_960, 10), (340_000, 5_450_592, 2)))

    def test_packet_limit(self):
        table = tuple(tuple((p, 7, 0) for p in range(f * 2, min(f * 2 + 2, 54))) for f in range(32))
        beacon = span.SpanBeacon(32, table, 32, (1,) * 128, tuple((f, f) for f in range(31)))
        body = span.encode_span(beacon)
        self.assertEqual(len(body) + span.BEACON_FIXED, 237)
        self.assertEqual(span.decode_span(body), beacon)
        with self.assertRaises(ValueError):
            span.decode_span(body + bytes(255 - 237))

    def test_cpp_list_vectors(self):
        vectors = (
            ("8217c080404c421801000001020304050607", (1, 1, 1, 1),
             span.FirstList(1, 2, ((0, 7, 0),)),
             ((1_016_864, 1_863_552, 7), (340_000, 543_424, 9))),
            ("8217c0000018821a08151c", (1, 2, 3, 4),
             span.TurnsList(1, 2, 4, 2, 5, ((0, 7, 0), (2, 10, 1))),
             ((975_904, 2_523_616, 6), (340_000, 543_424, 9))),
        )
        for hex_body, rest, members, calendar in vectors:
            with self.subTest(body=hex_body):
                body = bytes.fromhex(hex_body)
                beacon = span.decode_span(body, rest=rest)
                self.assertEqual(beacon.members, members)
                self.assertEqual(span.encode_span(beacon, rest=rest), body)
                self.assertEqual(span.span_calendar(beacon, rest=rest), calendar)

    def test_cpp_vector_and_calendar(self):
        vector = bytes.fromhex("0717c800c4b4013ffc1568000281030000000100020001020304050607d908090a0b0c0d0e0f")
        beacon = span.SpanBeacon(
            32, (((0, 7, 8), (127, 10, 0)), ((5, 8, 0),)) + ((),) * 16, 32, (1, 0, 1), ((0, 1), (31, 1)),
            ((2, bytes(range(8))), (217, bytes(range(8, 16)))), often=1, shift=1,
        )
        self.assertEqual(span.encode_span(beacon), vector)
        self.assertEqual(span.decode_span(vector), beacon)
        slots = span.span_slots(beacon.table)
        self.assertEqual({f: row for f, row in enumerate(slots) if row},
                         {0: ((0, 7), (127, 10)), 1: ((5, 8),), 8: ((0, 7),), 16: ((0, 7),)})
        calendar = span.span_calendar(beacon)
        self.assertEqual([calendar[f] for f in (0, 1, 2, 8, 16)],
                         [(1_098_784, 2_523_616, 6), (340_000, 1_203_488, 8), (340_000, 543_424, 9),
                          (340_000, 1_203_488, 8), (340_000, 1_203_488, 8)])
        for cut in range(len(vector)):
            with self.assertRaises(ValueError):
                span.decode_span(vector[:cut])
        for index, invalid in ((0, 0x87), (0, 0x06), (1, 0x07), (2, 0xC0), (3, 0x20), (4, 0xC5), (4, 0x44),
                               (5, 0x94), (7, 0xBF), (10, 0x60), (14, 0x02), (19, 0x20), (20, 0x03)):
            with self.subTest(index=index, invalid=invalid), self.assertRaises(ValueError):
                span.decode_span(vector[:index] + bytes([invalid]) + vector[index + 1:])

    def test_random_round_trips(self):
        rng = random.Random(9042)
        for _ in range(300):
            table = [tuple((p, rng.randrange(7, 11), 0) for p in rng.sample(range(64), rng.randrange(3)))
                     for _ in range(rng.randrange(2, 33))]
            if rng.randrange(2):
                table[0] += ((64 + rng.randrange(64), 7, rng.randrange(1, len(table))),)
            ack = tuple(rng.randrange(2) for _ in range(rng.randrange(129)))
            open_acks = tuple((i // 2, i) for i in range(rng.randrange(24)))
            beacon = span.SpanBeacon(rng.randrange(1, 65), tuple(table), 32, ack, open_acks, (), rng.randrange(2), rng.randrange(4))
            self.assertEqual(span.decode_span(span.encode_span(beacon)), beacon)


if __name__ == "__main__":
    unittest.main()
