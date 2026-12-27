# SPDX-License-Identifier: GPL-3.0-only
"""Sizes, slot times and capacity of a wire-v8 frame (ANALYTICAL).

The same terms as src/common/protocol/beacon_frame.h. test_beacon_frame and
tools/test_model_beacon_frame.py hold both to the same numbers.

    python tools/model_beacon_frame.py --payload 32 --sfs 7 7 8 9 10
"""
import argparse
import math
from dataclasses import dataclass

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



# The original size functions above also serve the wire-v8 log tools.
V9_FRAME_US = 7_500_000
V9_CLOCK_GUARD_US = 48_000
V9_MAX_FRAMES = 16
V9_MAX_SLOTS = 64
V9_MAX_OPEN = 31
V9_OPEN_END_US = V9_FRAME_US - LAUNCH_US - TAIL_US - PREPARE_US


@dataclass(frozen=True)
class SpanBeacon:
    ceiling: int
    table: tuple         # Frames of (registry position, SF) pairs.
    ack_back: int = 0
    ack_bits: tuple = () # In previous table order.
    open_acks: tuple = ()  # (Frame offset, registry position), in reception order.
    echoes: tuple = ()   # (ACK index, eight tag bytes).


def span_beacon_bytes(n, frames, m=0, o=0, e=0):
    if not (0 <= n <= V9_MAX_SLOTS and 2 <= frames <= V9_MAX_FRAMES and
            0 <= m <= V9_MAX_SLOTS and 0 <= o <= V9_MAX_OPEN and 0 <= e <= min(MAX_ECHOES, m + o)):
        raise ValueError("span counts")
    open_bits = 8 * o + V9_MAX_FRAMES if o else 0
    size = 108 + (40 + 10 * n + frames + m + open_bits + 7) // 8 + 9 * e
    if size > PACKET_LIMIT:
        raise ValueError("Beacon exceeds the packet limit")
    return size


def span_calendar(beacon):
    """Per-frame (first slot, first open slot, number of open slots), in microseconds."""
    size = span_beacon_bytes(sum(map(len, beacon.table)), len(beacon.table), len(beacon.ack_bits),
                            len(beacon.open_acks), len(beacon.echoes))
    air = airtime_us(size, Phy(sf=BEACON_SF))
    open_us = slot_us(beacon.ceiling, BEACON_SF) + V9_CLOCK_GUARD_US
    reserved_us = 2 * (open_us + 2 * LAUNCH_US)
    result = []
    for f, frame in enumerate(beacon.table):
        first = VERIFY_US + (0 if f else air)
        end = first + sum(slot_us(beacon.ceiling, sf) + V9_CLOCK_GUARD_US for _, sf in frame)
        regular = min(30, (V9_OPEN_END_US - end - reserved_us) // open_us)
        if regular < 0:
            result.append((first, V9_OPEN_END_US, 0))
        else:
            result.append((first, V9_OPEN_END_US - reserved_us - regular * open_us, regular + 2))
    return tuple(result)


def _span_header(beacon):
    n, frames = sum(map(len, beacon.table)), len(beacon.table)
    m, o, e = len(beacon.ack_bits), len(beacon.open_acks), len(beacon.echoes)
    span_beacon_bytes(n, frames, m, o, e)
    if not 1 <= beacon.ceiling <= 64 or not (0 <= beacon.ack_back <= 255 and beacon.ack_back != 1):
        raise ValueError("span header")
    if (m or o) and not beacon.ack_back:
        raise ValueError("feedback without a previous frame")
    if any(bit not in (0, 1) for bit in beacon.ack_bits):
        raise ValueError("ACK bit")
    for frame in beacon.table:
        if len(frame) > 32 or len(frame) != len({p for p, _ in frame}):
            raise ValueError("frame slot counts")
        if any(not (0 <= p < 128 and 7 <= sf <= 10) for p, sf in frame):
            raise ValueError("table slot")
    frames_open = [f for f, _ in beacon.open_acks]
    if frames_open != sorted(frames_open) or len(set(beacon.open_acks)) != o:
        raise ValueError("open reception order")
    if any(not (0 <= f < min(beacon.ack_back, V9_MAX_FRAMES) and 0 <= p < 128) for f, p in beacon.open_acks):
        raise ValueError("open reception")
    accepted = {i for i, bit in enumerate(beacon.ack_bits) if bit} | set(range(64, 64 + o))
    seen = set()
    for index, tag in beacon.echoes:
        if index not in accepted or index in seen or len(tag) != 8:
            raise ValueError("ACK echo")
        seen.add(index)
    if any(count < 2 for _, _, count in span_calendar(beacon)):
        raise ValueError("frame has fewer than two open slots")
    return n, frames - 1, beacon.ceiling - 1, beacon.ack_back, m, o, e


def encode_span(beacon):
    header = _span_header(beacon)
    bits = [format(value, f"0{width}b") for value, width in zip(header, (7, 4, 6, 8, 7, 5, 3))]
    bits.extend(f"{p:07b}{sf - 7:02b}" for frame in beacon.table for p, sf in frame)
    bits.extend("1" * len(frame) + "0" for frame in beacon.table)
    bits.extend(str(int(bit)) for bit in beacon.ack_bits)
    bits.extend(f"{p:07b}" for _, p in beacon.open_acks)
    if beacon.open_acks:
        for f in range(V9_MAX_FRAMES):
            bits.append("1" * sum(offset == f for offset, _ in beacon.open_acks) + "0")
    packed = "".join(bits)
    packed += "0" * (-len(packed) % 8)
    return int(packed, 2).to_bytes(len(packed) // 8, "big") + b"".join(
        bytes([index]) + tag for index, tag in beacon.echoes)


def decode_span(data):
    if not 5 <= len(data) <= PACKET_LIMIT - 108:
        raise ValueError("span body length")
    bits = "".join(f"{byte:08b}" for byte in data)
    at = 0
    limit = len(bits)

    def read(width):
        nonlocal at
        if at + width > limit:
            raise ValueError("truncated span field")
        field = bits[at:at + width]
        at += width
        return int(field, 2)

    def unary(maximum):
        count = 0
        while read(1):
            count += 1
            if count > maximum:
                raise ValueError("span slot count")
        return count

    n, frames, ceiling, back, m, o, e = (read(width) for width in (7, 4, 6, 8, 7, 5, 3))
    frames += 1
    ceiling += 1
    if len(data) != span_beacon_bytes(n, frames, m, o, e) - 108:
        raise ValueError("span body length")
    limit -= 72 * e
    entries = [(read(7), 7 + read(2)) for _ in range(n)]
    table = []
    used = 0
    for _ in range(frames):
        count = unary(min(32, n - used))
        table.append(tuple(entries[used:used + count]))
        used += count
    if used != n:
        raise ValueError("unused table slots")
    ack = tuple(read(1) for _ in range(m))
    positions = [read(7) for _ in range(o)]
    open_acks = []
    if o:
        for f in range(V9_MAX_FRAMES):
            count = unary(o - len(open_acks))
            for _ in range(count):
                open_acks.append((f, positions[len(open_acks)]))
    if len(open_acks) != o or limit - at > 7 or "1" in bits[at:limit]:
        raise ValueError("invalid span padding or open counts")
    echoes = tuple((data[i], data[i + 1:i + 9]) for i in range(limit // 8, len(data), 9))
    beacon = SpanBeacon(ceiling, tuple(table), back, ack, tuple(open_acks), echoes)
    _span_header(beacon)
    return beacon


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
