# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""The Python model of the wire-v8 frame against the firmware constants and known values."""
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


if __name__ == "__main__":
    unittest.main()
