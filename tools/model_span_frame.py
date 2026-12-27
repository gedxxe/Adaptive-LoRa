# SPDX-License-Identifier: GPL-3.0-only
"""Sizes, slot times and capacity of a wire-v9 span (ANALYTICAL).

The same terms as src/common/protocol/span_schedule.h. tools/test_model_span_frame.py holds
the two to the same numbers.

    python tools/model_span_frame.py --payload 32 --limit 0.01
"""
import argparse
import math
from dataclasses import dataclass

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
OPEN_END_US = FRAME_US - frame.LAUNCH_US - frame.TAIL_US - frame.PREPARE_US
RESERVE_US = 2_000_000                           # Watchdog reserve of the airtime account.


def beacon_bytes(n, frames, m=0, o=0, e=0):
    """n slots in the table, m slots and o open receptions acknowledged, e tag echoes."""
    if not (0 <= n <= MAX_SLOTS and 0 <= m <= MAX_SLOTS and MIN_FRAMES <= frames <= MAX_FRAMES and 0 <= o <= MAX_OPEN_ACKS and
            0 <= e <= min(MAX_ECHOES, m + o)):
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


@dataclass(frozen=True)
class SpanBeacon:
    ceiling: int
    table: tuple         # Frames of (registry position, SF) pairs.
    ack_back: int = 0
    ack_bits: tuple = () # In previous table order.
    open_acks: tuple = ()  # (Frame offset, registry position), in reception order.
    echoes: tuple = ()   # (ACK index, eight tag bytes).


def span_calendar(beacon):
    """Per-frame (first slot, first open slot, number of open slots), in microseconds."""
    size = beacon_bytes(sum(map(len, beacon.table)), len(beacon.table), len(beacon.ack_bits),
                            len(beacon.open_acks), len(beacon.echoes))
    air = airtime_us(size, Phy(sf=BEACON_SF))
    open_us = slot_us(beacon.ceiling, OPEN_SF)
    reserved = RESERVED * reserved_us(beacon.ceiling)
    result = []
    for f, row in enumerate(beacon.table):
        first = frame.VERIFY_US + (0 if f else air)
        end = first + sum(slot_us(beacon.ceiling, sf) for _, sf in row)
        regular = min(30, (OPEN_END_US - end - reserved) // open_us)
        if regular < 0:
            result.append((first, OPEN_END_US, 0))
        else:
            result.append((first, OPEN_END_US - reserved - regular * open_us, regular + 2))
    return tuple(result)


def _span_header(beacon):
    n, frames = sum(map(len, beacon.table)), len(beacon.table)
    m, o, e = len(beacon.ack_bits), len(beacon.open_acks), len(beacon.echoes)
    beacon_bytes(n, frames, m, o, e)
    if not 1 <= beacon.ceiling <= 64 or not (0 <= beacon.ack_back <= 255 and beacon.ack_back != 1):
        raise ValueError("span header")
    if (m or o) and not beacon.ack_back:
        raise ValueError("feedback without a previous frame")
    if any(bit not in (0, 1) for bit in beacon.ack_bits):
        raise ValueError("ACK bit")
    for frame in beacon.table:
        if len(frame) > MAX_FRAME_SLOTS or len(frame) != len({p for p, _ in frame}):
            raise ValueError("frame slot counts")
        if any(not (0 <= p < 128 and 7 <= sf <= 10) for p, sf in frame):
            raise ValueError("table slot")
    frames_open = [f for f, _ in beacon.open_acks]
    if frames_open != sorted(frames_open) or len(set(beacon.open_acks)) != o:
        raise ValueError("open reception order")
    if any(not (0 <= f < min(beacon.ack_back, MAX_FRAMES) and 0 <= p < 128) for f, p in beacon.open_acks):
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
        for f in range(MAX_FRAMES):
            bits.append("1" * sum(offset == f for offset, _ in beacon.open_acks) + "0")
    packed = "".join(bits)
    packed += "0" * (-len(packed) % 8)
    return int(packed, 2).to_bytes(len(packed) // 8, "big") + b"".join(
        bytes([index]) + tag for index, tag in beacon.echoes)


def decode_span(data):
    if not 5 <= len(data) <= PACKET_LIMIT - BEACON_FIXED:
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
    if len(data) != beacon_bytes(n, frames, m, o, e) - BEACON_FIXED:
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
        for f in range(MAX_FRAMES):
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
