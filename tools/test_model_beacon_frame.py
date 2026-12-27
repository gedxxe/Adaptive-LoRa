# SPDX-License-Identifier: GPL-3.0-only
"""The Python model of the wire-v8 frame against the firmware constants and known values."""
import random
import re
import unittest
from pathlib import Path

from tools import model_beacon_frame as frame

ROOT = Path(__file__).resolve().parents[1]
HEADER = ROOT / "src/common/protocol/beacon_frame.h"


class BeaconFrameModel(unittest.TestCase):
    def test_sizes_and_limits(self):
        self.assertEqual(frame.beacon_bytes(28, 28), 175)
        self.assertEqual(frame.beacon_bytes(32, 32, 6), 237)
        self.assertEqual(frame.beacon_bytes(0), 115)
        self.assertRaises(ValueError, frame.beacon_bytes, 32, 32, 7)
        self.assertRaises(ValueError, frame.beacon_bytes, 33)

    def test_capacity(self):
        self.assertEqual([frame.capacity(32, sf) for sf in range(7, 11)], [32, 32, 21, 13])
        mixed = [7] * 11 + [8] * 9 + [9] * 5 + [10] * 3
        self.assertLessEqual(frame.calendar_us(32, mixed), frame.FRAME_US)
        self.assertGreater(frame.calendar_us(32, [10] * 14), frame.FRAME_US)

    def test_paced_beacons_stay_below_the_limit(self):
        count = frame.beacons_per_hour(0.01, 32)
        self.assertLessEqual(count * frame.beacon_us(32, 32) + 2_000_000, 36_000_000)

    def test_firmware_uses_the_same_layout(self):
        source = HEADER.read_text(encoding="utf-8")
        value = lambda name: int(re.search(rf"\b{name} = (\d+);", source)[1])
        self.assertEqual(value("kMaxSlots"), frame.MAX_SLOTS)
        self.assertEqual(value("kDataOverhead"), frame.DATA_FIXED)
        self.assertEqual(value("kFixedBodyBytes"), 7)
        self.assertEqual(value("kSinkBudgetUs"), 20_000)


class SpanBeaconModel(unittest.TestCase):
    def test_cpp_vector_and_calendar(self):
        vector = bytes.fromhex("064f880312007fc03a50206000200200010203040506074108090a0b0c0d0e0f")
        beacon = frame.SpanBeacon(
            32, (((0, 7), (127, 10)), ((0, 8),), ()), 16, (1, 0, 1), ((0, 1), (15, 1)),
            ((2, bytes(range(8))), (65, bytes(range(8, 16)))),
        )
        self.assertEqual(frame.encode_span(beacon), vector)
        self.assertEqual(frame.decode_span(vector), beacon)
        self.assertEqual(frame.span_calendar(beacon),
                         ((1_078_304, 2_619_616, 6), (340_000, 1_299_488, 8), (340_000, 639_424, 9)))
        for cut in range(len(vector)):
            with self.assertRaises(ValueError):
                frame.decode_span(vector[:cut])
        for index, invalid in ((0, 0x80), (1, 0x10), (2, 0), (3, 0xFF), (4, 0x17),
                               (13, 0x21), (14, 1), (23, 2), (23, 0x42)):
            with self.subTest(index=index, invalid=invalid), self.assertRaises(ValueError):
                frame.decode_span(vector[:index] + bytes([invalid]) + vector[index + 1:])

    def test_random_round_trips(self):
        rng = random.Random(9042)
        for _ in range(300):
            table = tuple(tuple((p, rng.randrange(7, 11)) for p in rng.sample(range(128), rng.randrange(4)))
                          for _ in range(rng.randrange(2, 17)))
            ack = tuple(rng.randrange(2) for _ in range(rng.randrange(65)))
            open_acks = tuple((i // 2, i) for i in range(rng.randrange(32)))
            beacon = frame.SpanBeacon(rng.randrange(1, 65), table, 16, ack, open_acks)
            self.assertEqual(frame.decode_span(frame.encode_span(beacon)), beacon)


if __name__ == "__main__":
    unittest.main()
