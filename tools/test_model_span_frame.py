# SPDX-License-Identifier: GPL-3.0-only
"""The Python model of the wire-v9 span against the firmware constants and known values."""
import re
import unittest
from pathlib import Path

from tools import model_span_frame as span

HEADER = Path(__file__).resolve().parents[1] / "src/common/protocol/span_schedule.h"


class SpanFrameModel(unittest.TestCase):
    def test_sizes(self):
        self.assertEqual(span.beacon_bytes(0, 2), 114)
        self.assertEqual(span.beacon_bytes(64, 16, 64), 203)
        self.assertEqual(span.beacon_bytes(64, 16, 64, 31), 236)
        self.assertEqual(span.beacon_bytes(12, 16, 12, 31, 6), 219)
        self.assertRaises(ValueError, span.beacon_bytes, 64, 16, 64, 31, 1)
        self.assertRaises(ValueError, span.beacon_bytes, 65, 16)
        self.assertRaises(ValueError, span.beacon_bytes, 8, 1)

    def test_table_slots_of_the_report(self):
        full = span.beacon_us(64, 16, 64, 31)
        self.assertEqual([span.slots_in_frame(32, sf, full) for sf in range(7, 11)], [11, 8, 5, 3])
        self.assertEqual([span.slots_in_frame(32, sf) for sf in range(7, 11)], [14, 11, 7, 4])

    def test_largest_tables_at_one_percent(self):
        self.assertEqual(span.largest_table(15, 0.01), 64)
        self.assertEqual([span.largest_table(16, 0.01, o, e) for o, e in ((16, 1), (31, 1), (31, 6))], [56, 45, 12])
        self.assertEqual(span.largest_table(2, 0.01), 0)

    def test_paced_beacons_stay_below_the_limit(self):
        for frames in range(8, 17):
            n = span.largest_table(frames, 0.01)
            if n:
                count = 3_600_000_000 // (frames * span.FRAME_US) + 1
                self.assertLessEqual(count * span.beacon_us(n, frames, n), 36_000_000)

    def test_firmware_uses_the_same_values(self):
        source = HEADER.read_text(encoding="utf-8")
        value = lambda name: int(re.search(rf"\b{name} = (\d+);", source)[1])
        self.assertEqual([value(name) for name in ("kFrameUs", "kMinFrames", "kMaxFrames", "kSlots", "kFrameSlots", "kReserved", "kOpenAcks", "kEchoes")],
                         [span.FRAME_US, span.MIN_FRAMES, span.MAX_FRAMES, span.MAX_SLOTS, span.MAX_FRAME_SLOTS, span.RESERVED, span.MAX_OPEN_ACKS, span.MAX_ECHOES])
        self.assertIn("(40 + frames + 10 * n + back.slots + open + 7) / 8", source)
        self.assertEqual(span.CLOCK_GUARD_US, 48_000)


if __name__ == "__main__":
    unittest.main()
