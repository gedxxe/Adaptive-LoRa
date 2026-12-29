# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Sizes, slot times and capacity of a wire-v8 frame (ANALYTICAL).

The same terms as src/common/protocol/beacon_frame.h. test_beacon_frame and
tools/test_model_beacon_frame.py hold both to the same numbers.

    python tools/model_beacon_frame.py --payload 32 --sfs 7 7 8 9 10
"""
import argparse
import math

try:
    from .model_multiclient import Phy, airtime_us
except ImportError:
    from model_multiclient import Phy, airtime_us

FRAME_US = 15_000_000
MAX_SLOTS = 32
MAX_ECHOES = 6
PACKET_LIMIT = 237
BEACON_FIXED = 28 + 7 + 16 + 64  # Header, fixed body, session identifier, signature.
DATA_FIXED = 28 + 4 + 1 + 16     # Header, boot ID, next-sample hint, tag.
BEACON_SF = 9
LAUNCH_US = 60_000       # Launch window: retune 20 ms, seal 40 ms.
VERIFY_US = 340_000      # Signature check 300 ms, margin 40 ms. The launch window covers the retune.
RX_WORK_US = 60_000      # Decrypt 40 ms, hand-over to the application 20 ms.
RETUNE_US = 20_000
SLOT_GUARD_US = LAUNCH_US + RX_WORK_US + RETUNE_US
TAIL_US = 400_000        # Last DATA, hand-over and selection.
PREPARE_US = 220_000     # Sign the next Beacon.


def beacon_bytes(n, m=0, e=0):
    """n slots in this frame, m slots acknowledged, e tag echoes."""
    if not (0 <= n <= MAX_SLOTS and 0 <= m <= MAX_SLOTS and 0 <= e <= min(m, MAX_ECHOES)):
        raise ValueError("slot counts")
    size = BEACON_FIXED + 2 * n + math.ceil(m / 8) + 9 * e
    if size > PACKET_LIMIT:
        raise ValueError("Beacon exceeds the packet limit")
    return size


def beacon_us(n, m=0, e=0):
    return airtime_us(beacon_bytes(n, m, e), Phy(sf=BEACON_SF))


def data_us(payload, sf):
    return airtime_us(DATA_FIXED + payload, Phy(sf=sf))


def slot_us(payload, sf):
    return data_us(payload, sf) + SLOT_GUARD_US


def calendar_us(payload, sfs, m=None, e=0):
    """Reserved time of one frame. Without m: the last frame had as many slots."""
    n = len(sfs)
    return LAUNCH_US + beacon_us(n, n if m is None else m, e) + VERIFY_US + sum(slot_us(payload, sf) for sf in sfs) + TAIL_US + PREPARE_US


def capacity(payload, sf):
    """Clients of one SF that fit a frame."""
    n = 0
    while n < MAX_SLOTS and calendar_us(payload, [sf] * (n + 1)) <= FRAME_US:
        n += 1
    return n


def beacons_per_hour(limit, n, reserve_us=2_000_000, window_us=3_600_000_000):
    """Paced Beacons in one window under a transmit-time limit, on the 15 s lattice."""
    air = beacon_us(n, n)
    spacing = math.ceil(air * window_us / ((limit * window_us - reserve_us) * FRAME_US))
    return window_us / (spacing * FRAME_US)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--payload", type=int, default=32)
    parser.add_argument("--sfs", type=int, nargs="+", default=[7] * 11 + [8] * 9 + [9] * 5 + [10] * 3)
    args = parser.parse_args()
    n = len(args.sfs)
    print(f"ANALYTICAL. {n} slots, {args.payload} B: Beacon {beacon_bytes(n, n)} B, {beacon_us(n, n) / 1e3:.1f} ms; "
          f"calendar {calendar_us(args.payload, args.sfs) / 1e6:.3f} s of {FRAME_US / 1e6:.0f} s")
    print("SF, DATA ms, slot ms, Clients in one frame, DATA share of the frame")
    for sf in range(7, 11):
        most = capacity(args.payload, sf)
        air = data_us(args.payload, sf)
        print(f"{sf}, {air / 1e3:.1f}, {slot_us(args.payload, sf) / 1e3:.1f}, {most}, {most * air / FRAME_US:.2f}")
    print(f"Beacons in an hour at 1 % with 32 slots: {beacons_per_hour(0.01, 32):.1f}")


if __name__ == "__main__":
    main()
