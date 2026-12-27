# SPDX-License-Identifier: GPL-3.0-only
"""Sizes, slot times and capacity of a wire-v9 span (ANALYTICAL).

The same terms as src/common/protocol/span_schedule.h. tools/test_model_span_frame.py holds
the two to the same numbers.

    python tools/model_span_frame.py --payload 32 --limit 0.01
"""
import argparse
import math

try:
    from . import model_beacon_frame as frame
    from .model_multiclient import Phy, airtime_us
except ImportError:
    import model_beacon_frame as frame
    from model_multiclient import Phy, airtime_us

FRAME_US = 7_500_000
MIN_FRAMES, MAX_FRAMES = 2, 16
MAX_SLOTS, MAX_FRAME_SLOTS, MAX_OPEN_ACKS, MAX_ECHOES = 64, 32, 31, 6
PACKET_LIMIT = 237
BEACON_FIXED = 28 + 16 + 64                      # Header, session identifier, signature.
BEACON_SF = OPEN_SF = 9
ANCHOR_US = 2 * MAX_FRAMES * FRAME_US            # A Client counts from a Beacon of at most this age.
CLOCK_GUARD_US = 2 * ANCHOR_US * 100 // 10**6    # 100 ppm in both directions.
RESERVED = 2                                     # Open slots at the end of a frame that the table never takes.
RESERVE_US = 2_000_000                           # Watchdog reserve of the airtime account.


def beacon_bytes(n, frames, m=0, o=0, e=0):
    """n slots in the table, m slots and o open receptions acknowledged, e tag echoes."""
    if not (0 <= n <= MAX_SLOTS and 0 <= m <= MAX_SLOTS and MIN_FRAMES <= frames <= MAX_FRAMES and 0 <= o <= MAX_OPEN_ACKS and 0 <= e <= MAX_ECHOES):
        raise ValueError("counts")
    size = BEACON_FIXED + math.ceil((40 + frames + 10 * n + m + (8 * o + MAX_FRAMES if o else 0)) / 8) + 9 * e
    if size > PACKET_LIMIT:
        raise ValueError("Beacon exceeds the packet limit")
    return size


def beacon_us(n, frames, m=0, o=0, e=0):
    return airtime_us(beacon_bytes(n, frames, m, o, e), Phy(sf=BEACON_SF))


def data_us(payload, sf):
    return frame.data_us(payload, sf)


def slot_us(payload, sf):
    return frame.slot_us(payload, sf) + CLOCK_GUARD_US


def reserved_us(payload):
    return slot_us(payload, OPEN_SF) + 2 * frame.LAUNCH_US


def calendar_us(beacon, table):
    """Frame with a Beacon of this airtime, 0 for none, and slots of this length together."""
    return frame.LAUNCH_US + beacon + frame.VERIFY_US + table + frame.TAIL_US + frame.PREPARE_US


def slots_in_frame(payload, sf, beacon=0):
    """Table slots of one SF that fit a frame beside the two reserved open slots."""
    room = FRAME_US - calendar_us(beacon, RESERVED * reserved_us(payload))
    return min(MAX_FRAME_SLOTS, room // slot_us(payload, sf))


def spacing(air, limit, window_us=3_600_000_000):
    """Frames from a Beacon of this airtime to the next one that the account of the Gateway allows."""
    burst = airtime_us(PACKET_LIMIT, Phy(sf=BEACON_SF)) + RESERVE_US
    return max(MIN_FRAMES, math.ceil(air * window_us / ((limit * window_us - burst) * FRAME_US)))


def largest_table(frames, limit, o=0, e=0):
    """Most slots of a Beacon that is allowed once in this number of frames and acknowledges as many slots."""
    for n in range(MAX_SLOTS, 0, -1):
        try:
            if spacing(beacon_us(n, frames, n, o, e), limit) <= frames:
                return n
        except ValueError:
            pass
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--payload", type=int, default=32)
    parser.add_argument("--limit", type=float, default=0.01, help="share of the hour that the Gateway may transmit")
    args = parser.parse_args()
    full = airtime_us(PACKET_LIMIT, Phy(sf=BEACON_SF))
    print(f"ANALYTICAL. {args.payload} B of payload, Beacon of {PACKET_LIMIT} B: {full / 1e3:.1f} ms")
    print("SF, DATA ms, slot ms, table slots in the first frame, in each later frame")
    for sf in range(7, 11):
        print(f"{sf}, {data_us(args.payload, sf) / 1e3:.1f}, {slot_us(args.payload, sf) / 1e3:.1f}, "
              f"{slots_in_frame(args.payload, sf, full)}, {slots_in_frame(args.payload, sf)}")
    print(f"Limit {args.limit:.2%}: open receptions, echoes, frames, slots, slots in 15 s")
    for o, e in ((0, 0), (16, 1), (31, 1), (31, 6)):
        n, frames = max(((largest_table(f, args.limit, o, e), f) for f in range(MIN_FRAMES, MAX_FRAMES + 1)), key=lambda t: t[0] / t[1])
        print(f"{o}, {e}, {frames}, {n}, {n * 2 / frames:.2f}")


if __name__ == "__main__":
    main()
