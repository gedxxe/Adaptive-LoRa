# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Sizes, slot times and capacity of a wire-v11 span (ANALYTICAL).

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
MIN_FRAMES, MAX_FRAMES = 2, 32
MAX_ENTRIES, MAX_SLOTS, MAX_FRAME_SLOTS, MAX_OPEN_ACKS, MAX_ECHOES = 64, 128, 32, 31, 6
PACKET_LIMIT = 237
BEACON_FIXED = 28 + 16 + 64                      # Header, session identifier, signature.
BEACON_SF = OPEN_SF = 9
ANCHOR_US = MAX_FRAMES * FRAME_US                # A table slot is at most this long after its Beacon.
CLOCK_GUARD_US = 2 * ANCHOR_US * 100 // 10**6    # 100 ppm in both directions.
RESERVED = 2                                     # Open slots at the end of a frame that the table never takes.
OPEN_END_US = FRAME_US - frame.LAUNCH_US - frame.TAIL_US - frame.PREPARE_US
RESERVE_US = 2_000_000                           # Watchdog reserve of the airtime account.
CLIENTS = 128                                    # Places of the registry.
GROUP_SLOTS = 216                                # Slots of a span with a list of Clients.
RESCUE_SF, RESCUE_EVERY = 10, 3                  # One SF10 slot in place of the reserved ones in every 3rd frame, or in each.
RESCUE_FROM_US, RESCUE_US = 480_000_000, 2_400_000_000  # Without a measured clock. Age of the last accepted Beacon that the rescue slot serves.
DRIFT_PPM = 100


def header_bits(wire):
    return 46 if wire >= 11 else 43              # Wire v11 tells the rule of the rescue slot in three bits.


def beacon_bytes(n, frames, m=0, o=0, e=0, repeats=0, *, wire=11):
    """n entries in the table, m slots and o open receptions acknowledged, e tag echoes, repeats: entries with more slots."""
    if not (0 <= repeats <= n <= MAX_ENTRIES and 0 <= m <= (GROUP_SLOTS if wire >= 10 else MAX_SLOTS) and MIN_FRAMES <= frames <= MAX_FRAMES and 0 <= o <= MAX_OPEN_ACKS and
            0 <= e <= min(MAX_ECHOES, m + o)):
        raise ValueError("counts")
    size = BEACON_FIXED + math.ceil((header_bits(wire) + frames + 10 * n + (n + 5 * repeats if repeats else 0) + m + (8 * o + MAX_FRAMES if o else 0)) / 8) + 9 * e
    if size > PACKET_LIMIT:
        raise ValueError("Beacon exceeds the packet limit")
    return size


def list_bits(members, cycle=0, rounds=1, clients=CLIENTS):
    """The compact list: form 2 bits, frames of the cycle 5, bytes of the bitmap 5, and the bitmap. Each member has 2 bits
    of SF. With a cycle it also has its first frame. Without one the members take turns: the list has 12 more bits for the
    rounds and the cursor, and each member has one more if some take part in every rounds-th round only."""
    if not (0 < members <= clients <= CLIENTS and (cycle == 0 or MIN_FRAMES <= cycle <= MAX_FRAMES) and rounds in (1, 2, 4, 8)):
        raise ValueError("list")
    head = 12 + 8 * math.ceil(clients / 8)
    if cycle:
        return head + members * (2 + math.ceil(math.log2(cycle)))
    return head + 12 + members * (3 if rounds > 1 else 2)


def list_beacon_bytes(members, frames, m=0, o=0, e=0, cycle=0, rounds=1, n=0, repeats=0, clients=CLIENTS, *, wire=11):
    """A Beacon with a list and n entries beside it. A list allows GROUP_SLOTS acknowledged slots."""
    if not (0 <= repeats <= n < MAX_ENTRIES - 1 and 0 <= m <= GROUP_SLOTS and MIN_FRAMES <= frames <= MAX_FRAMES and
            0 <= o <= MAX_OPEN_ACKS and 0 <= e <= min(MAX_ECHOES, m + o)):
        raise ValueError("counts")
    bits = 10 * n + (n + 5 * repeats if repeats else 0) + list_bits(members, cycle, rounds, clients)
    size = BEACON_FIXED + math.ceil((header_bits(wire) + frames + bits + m + (8 * o + MAX_FRAMES if o else 0)) / 8) + 9 * e
    if size > PACKET_LIMIT:
        raise ValueError("Beacon exceeds the packet limit")
    return size


def beacon_us(n, frames, m=0, o=0, e=0, repeats=0):
    return airtime_us(beacon_bytes(n, frames, m, o, e, repeats), Phy(sf=BEACON_SF))


def data_us(payload, sf):
    return frame.data_us(payload, sf)


def slot_us(payload, sf, offset=None):
    """With an offset: a table slot of the rule of revision 093, whose guard covers the time since its Beacon only."""
    unused = 0 if offset is None else CLOCK_GUARD_US // MAX_FRAMES * (MAX_FRAMES - 1 - offset)
    return frame.slot_us(payload, sf) + CLOCK_GUARD_US - unused


def reserved_us(payload):
    """The room for a Client that counts from an older Beacon."""
    return slot_us(payload, OPEN_SF) + CLOCK_GUARD_US + 2 * frame.LAUNCH_US


def rescue_slack_us(payload):
    """Free time of the rescue slot, half of it on each side of the packet, beside the launch of both devices."""
    return RESERVED * reserved_us(payload) - frame.slot_us(payload, RESCUE_SF) - 2 * frame.LAUNCH_US


def rescue_life_us(payload):
    """Longest time since the last Beacon at which the clocks of both devices keep the packet inside the slot."""
    return rescue_slack_us(payload) * 10**6 // (2 * DRIFT_PPM)


def rescue_margin_us(payload, age_us=RESCUE_US):
    """Time that stays free on each side of the rescue slot in the worst case. The Client aims at half the slack after the
    room starts plus one Beacon launch window, and starts up to one launch window later. The two Beacons that the devices
    count from left up to one launch window late, and one device's clock differs from the other's by up to 100 ppm.
    The slot before this one ends with the retune of the Gateway. After the packet the Gateway hands it over and retunes."""
    drift = age_us * DRIFT_PPM // 10**6
    aim = rescue_slack_us(payload) // 2 + frame.LAUNCH_US
    before = aim - frame.LAUNCH_US - drift
    end = aim + frame.LAUNCH_US + drift + frame.LAUNCH_US + frame.data_us(payload, RESCUE_SF)
    return before, RESERVED * reserved_us(payload) - end - frame.RX_WORK_US - frame.RETUNE_US


def calendar_us(beacon, table):
    """Frame with a Beacon of this airtime, 0 for none, and slots of this length together."""
    return frame.LAUNCH_US + beacon + frame.VERIFY_US + table + frame.TAIL_US + frame.PREPARE_US


def slots_in_frame(payload, sf, beacon=0, offset=None):
    """Table slots of one SF that fit a frame beside the two reserved open slots."""
    room = FRAME_US - calendar_us(beacon, RESERVED * reserved_us(payload))
    return min(MAX_FRAME_SLOTS, room // slot_us(payload, sf, offset))


def spacing(air, limit, window_us=3_600_000_000):
    """Frames from a Beacon of this airtime to the next one that the account of the Gateway allows."""
    burst = airtime_us(PACKET_LIMIT, Phy(sf=BEACON_SF)) + RESERVE_US
    return max(MIN_FRAMES, math.ceil(air * window_us / ((limit * window_us - burst) * FRAME_US)))


def largest_table(frames, limit, o=0, e=0):
    """Most entries without repeats of a Beacon that is allowed once in this number of frames and acknowledges as many slots."""
    for n in range(MAX_ENTRIES, 0, -1):
        try:
            if spacing(beacon_us(n, frames, n, o, e), limit) <= frames:
                return n
        except ValueError:
            pass
    return 0


def list_capacity(members, frames, limit, payload=32, sf=7, cycle=0, rounds=1, least=4):
    """Slots of a span whose members take turns or share a cycle, or 0 if the Beacon needs a longer span. The Beacon
    acknowledges as many slots as it gives. A member has one slot in each cycle, or a turn in every least-th frame."""
    best = 0
    for slots in range(1, GROUP_SLOTS + 1):
        try:
            air = airtime_us(list_beacon_bytes(members, frames, slots, cycle=cycle, rounds=rounds),
                             Phy(sf=BEACON_SF))
        except ValueError:
            break
        if spacing(air, limit) > frames:
            break
        fits = sum(slots_in_frame(payload, sf, 0 if f else air, f) for f in range(frames))
        fits = min(fits, members * math.ceil(frames / (cycle or least)))
        if slots > fits:
            break
        best = slots
    return best


@dataclass(frozen=True)
class FirstList:
    bitmap_bytes: int
    cycle: int
    members: tuple  # (Registry position, SF, first frame), in registry order.


@dataclass(frozen=True)
class TurnsList:
    bitmap_bytes: int
    least: int
    rounds: int
    start: int
    round: int
    members: tuple  # (Registry position, SF, slow member), in registry order.


@dataclass(frozen=True)
class SpanBeacon:
    ceiling: int
    table: tuple         # For each frame the (registry position, SF, every) of the entries that start in it.
    ack_back: int = 0
    ack_bits: tuple = () # In previous table order.
    open_acks: tuple = ()  # (Frame offset, registry position), in reception order.
    echoes: tuple = ()   # (ACK index, eight tag bytes).
    often: int = 1       # Rule of the rescue slot, wire v11: in each frame, or in every RESCUE_EVERY-th.
    shift: int = 0       # A Client uses a rescue slot with the chance 1/(2 << shift).
    members: FirstList | TurnsList | None = None


DEFAULT_REST = (1, 1, 1, 1)  # Minimum frames between turns at SF7 through SF10.
LIST_MARK = MAX_ENTRIES + 1


def span_slots(table):
    """The (position, SF) of the slots of each frame. An entry with every > 0 has one more slot in each every-th later frame."""
    return tuple(tuple((p, sf) for start, row in enumerate(table[:f + 1]) for p, sf, every in row
                       if start == f or (every and (f - start) % every == 0)) for f in range(len(table)))


def _repeats(beacon):
    return sum(every > 0 for row in beacon.table for _, _, every in row)


def _span_size(beacon):
    args = (len(beacon.table), len(beacon.ack_bits), len(beacon.open_acks), len(beacon.echoes))
    n, repeats = sum(map(len, beacon.table)), _repeats(beacon)
    members = beacon.members
    if members is None:
        return beacon_bytes(n, *args, repeats)
    return list_beacon_bytes(len(members.members), *args,
                             cycle=members.cycle if isinstance(members, FirstList) else 0,
                             rounds=members.rounds if isinstance(members, TurnsList) else 1,
                             n=n, repeats=repeats, clients=8 * members.bitmap_bytes)


def _list_bits(members):
    first = isinstance(members, FirstList)
    positions = {p for p, _, _ in members.members}
    yield f"{1 if first else 2:02b}{(members.cycle if first else members.least) - 1:05b}{members.bitmap_bytes:05b}"
    yield "".join("1" if p in positions else "0" for p in range(8 * members.bitmap_bytes))
    if not first:
        yield f"{members.rounds.bit_length() - 1:02b}{members.start:07b}{members.round:03b}"
    width = (members.cycle - 1).bit_length() if first else int(members.rounds > 1)
    for _, sf, value in members.members:
        yield f"{sf - 7:02b}"
        if width:
            yield f"{value:0{width}b}"


def _turn_slots(beacon, slots, air, rest):
    members = beacon.members
    size = 8 * members.bitmap_bytes
    pos, round_no = members.start, members.round
    by_pos = {p: (sf, slow) for p, sf, slow in members.members}
    last = {}
    total = sum(map(len, slots))
    shortest = min(sf for sf, _ in by_pos.values())
    for f, entries in enumerate(slots):
        row = list(entries)
        used = (calendar_us(0 if f else air, RESERVED * reserved_us(beacon.ceiling))
                + sum(slot_us(beacon.ceiling, sf, f) for _, sf in row))
        shortest_us = slot_us(beacon.ceiling, shortest, f)
        slot_limit = GROUP_SLOTS * (f + 1) // len(slots)
        held = None
        passed = 0
        for _ in range(size * members.rounds):
            if pos in by_pos:
                sf, slow = by_pos[pos]
                if (not slow or (round_no + pos) % members.rounds == 0) and (
                        pos not in last or f - last[pos] >= max(members.least, rest[sf - 7])):
                    if len(row) == MAX_FRAME_SLOTS or total >= slot_limit:
                        break
                    length = slot_us(beacon.ceiling, sf, f)
                    if used + length <= FRAME_US:
                        row.append((pos, sf))
                        used += length
                        total += 1
                        last[pos] = f
                    else:
                        if held is None:
                            held = pos, round_no
                        passed += 1
                        if passed > 16 or used + shortest_us > FRAME_US:
                            break
            pos += 1
            if pos == size:
                pos, round_no = 0, (round_no + 1) % 8
        if held is not None:
            pos, round_no = held
        yield tuple(row)


def _calendar_slots(beacon, air, rest):
    slots = span_slots(beacon.table)
    members = beacon.members
    if isinstance(members, FirstList):
        return tuple(row + tuple((p, sf) for p, sf, first in members.members
                                 if f >= first and (f - first) % members.cycle == 0)
                     for f, row in enumerate(slots))
    if isinstance(members, TurnsList):
        return tuple(_turn_slots(beacon, slots, air, rest))
    return slots


def span_calendar(beacon, *, rest=DEFAULT_REST):
    """Per-frame (first slot, first open slot, number of open slots), in microseconds."""
    air = airtime_us(_span_size(beacon), Phy(sf=BEACON_SF))
    return _calendar(beacon, _calendar_slots(beacon, air, rest), air)


def _calendar(beacon, slots, air):
    open_us = slot_us(beacon.ceiling, OPEN_SF)
    reserved = RESERVED * reserved_us(beacon.ceiling)
    result = []
    for f, row in enumerate(slots):
        first = frame.VERIFY_US + (0 if f else air)
        end = first + sum(slot_us(beacon.ceiling, sf, f) for _, sf in row)
        regular = min(30, (OPEN_END_US - end - reserved) // open_us)
        if regular < 0:
            result.append((first, OPEN_END_US, 0))
        else:
            result.append((first, OPEN_END_US - reserved - regular * open_us, regular + 2))
    return tuple(result)


def _check_list(beacon):
    members = beacon.members
    if members is None:
        return
    positions = [p for p, _, _ in members.members]
    if not 1 <= members.bitmap_bytes <= CLIENTS // 8 or positions != sorted(set(positions)):
        raise ValueError("list bitmap")
    if not positions or any(not (0 <= p < 8 * members.bitmap_bytes and 7 <= sf <= 10)
                            for p, sf, _ in members.members):
        raise ValueError("list members")
    if isinstance(members, FirstList):
        if any(not 0 <= first < min(members.cycle, len(beacon.table)) for _, _, first in members.members):
            raise ValueError("first frame in list")
    else:
        if not (1 <= members.least <= MAX_FRAMES and 0 <= members.start < 8 * members.bitmap_bytes
                and 0 <= members.round < 8):
            raise ValueError("turns cursor")
        if any(slow not in (0, 1) or (slow and members.rounds == 1) for _, _, slow in members.members):
            raise ValueError("slow member")
        if set(positions).intersection(p for row in beacon.table for p, _, _ in row):
            raise ValueError("turns member with a table entry")


def _span_header(beacon, rest):
    n, frames = sum(map(len, beacon.table)), len(beacon.table)
    m, o, e = len(beacon.ack_bits), len(beacon.open_acks), len(beacon.echoes)
    _check_list(beacon)
    air = airtime_us(_span_size(beacon), Phy(sf=BEACON_SF))
    if not 1 <= beacon.ceiling <= 64 or not (0 <= beacon.ack_back <= 255 and beacon.ack_back != 1):
        raise ValueError("span header")
    if (m or o) and not beacon.ack_back:
        raise ValueError("feedback without a previous frame")
    if any(bit not in (0, 1) for bit in beacon.ack_bits):
        raise ValueError("ACK bit")
    if beacon.often not in (0, 1) or beacon.shift not in range(4):
        raise ValueError("rescue rule")
    for f, row in enumerate(beacon.table):
        if any(not (0 <= p < 128 and 7 <= sf <= 10 and 0 <= every < frames - f) for p, sf, every in row):
            raise ValueError("table entry")
    slots = _calendar_slots(beacon, air, rest)
    slot_limit = GROUP_SLOTS if beacon.members else MAX_SLOTS
    if sum(map(len, slots)) > slot_limit or any(len(row) > MAX_FRAME_SLOTS or len(row) != len({p for p, _ in row}) for row in slots):
        raise ValueError("frame slot counts")
    frames_open = [f for f, _ in beacon.open_acks]
    if frames_open != sorted(frames_open) or len(set(beacon.open_acks)) != o:
        raise ValueError("open reception order")
    if any(not (0 <= f < min(beacon.ack_back, MAX_FRAMES) and 0 <= p < 128) for f, p in beacon.open_acks):
        raise ValueError("open reception")
    accepted = {i for i, bit in enumerate(beacon.ack_bits) if bit} | set(range(GROUP_SLOTS, GROUP_SLOTS + o))
    seen = set()
    for index, tag in beacon.echoes:
        if index not in accepted or index in seen or len(tag) != 8:
            raise ValueError("ACK echo")
        seen.add(index)
    if any(count < 2 for _, _, count in _calendar(beacon, slots, air)):
        raise ValueError("frame has fewer than two open slots")
    return n, frames - 1, beacon.ceiling - 1, beacon.ack_back, m, o, e, int(_repeats(beacon) > 0)


def encode_span(beacon, *, rest=DEFAULT_REST):
    header = _span_header(beacon, rest)
    bits = [format(value, f"0{width}b") for value, width in zip(header, (7, 5, 6, 8, 8, 5, 3, 1))]
    if beacon.members is not None:
        bits[0] = f"{LIST_MARK + header[0]:07b}"
    bits.append(f"{beacon.often:b}{beacon.shift:02b}")
    bits.extend(f"{p:07b}{sf - 7:02b}" + (f"1{every - 1:05b}" if every else "0" * header[-1])
                for row in beacon.table for p, sf, every in row)
    bits.extend("1" * len(frame) + "0" for frame in beacon.table)
    if beacon.members is not None:
        bits.extend(_list_bits(beacon.members))
    bits.extend(str(int(bit)) for bit in beacon.ack_bits)
    bits.extend(f"{p:07b}" for _, p in beacon.open_acks)
    if beacon.open_acks:
        for f in range(MAX_FRAMES):
            bits.append("1" * sum(offset == f for offset, _ in beacon.open_acks) + "0")
    packed = "".join(bits)
    packed += "0" * (-len(packed) % 8)
    return int(packed, 2).to_bytes(len(packed) // 8, "big") + b"".join(
        bytes([index]) + tag for index, tag in beacon.echoes)


def decode_span(data, *, rest=DEFAULT_REST):
    if not 6 <= len(data) <= PACKET_LIMIT - BEACON_FIXED:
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

    n, frames, ceiling, back, m, o, e, repeated = (read(width) for width in (7, 5, 6, 8, 8, 5, 3, 1))
    listed = n >= LIST_MARK
    if listed:
        n -= LIST_MARK
    often, shift = read(1), read(2)
    frames += 1
    ceiling += 1
    beacon_bytes(n, frames, m, o, e)
    limit -= 72 * e
    entries = [(read(7), 7 + read(2), read(5) + 1 if repeated and read(1) else 0) for _ in range(n)]
    if repeated != any(every for _, _, every in entries):
        raise ValueError("repeat flag")
    table = []
    used = 0
    for _ in range(frames):
        count = unary(min(32, n - used))
        table.append(tuple(entries[used:used + count]))
        used += count
    if used != n:
        raise ValueError("unused table slots")
    members = None
    if listed:
        form, cycle_or_least, bitmap_bytes = read(2), read(5) + 1, read(5)
        if form not in (1, 2) or not 1 <= bitmap_bytes <= CLIENTS // 8:
            raise ValueError("list header")
        positions = [p for p in range(bitmap_bytes * 8) if read(1)]
        if form == 1:
            width = (cycle_or_least - 1).bit_length()
            members = FirstList(bitmap_bytes, cycle_or_least,
                                tuple((p, 7 + read(2), read(width) if width else 0) for p in positions))
        else:
            rounds, start, round_no = 1 << read(2), read(7), read(3)
            members = TurnsList(bitmap_bytes, cycle_or_least, rounds, start, round_no,
                                tuple((p, 7 + read(2), read(1) if rounds > 1 else 0) for p in positions))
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
    beacon = SpanBeacon(ceiling, tuple(table), back, ack, tuple(open_acks), echoes, often, shift, members)
    _span_header(beacon, rest)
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
    print(f"Limit {args.limit:.2%}: open receptions, echoes, frames, entries, entries in 15 s")
    for o, e in ((0, 0), (16, 1), (31, 1), (31, 6)):
        n, frames = max(((largest_table(f, args.limit, o, e), f) for f in range(MIN_FRAMES, MAX_FRAMES + 1)), key=lambda t: t[0] / t[1])
        print(f"{o}, {e}, {frames}, {n}, {n * 2 / frames:.2f}")
    print("List of members that take turns, SF7, all slots acknowledged: members, frames, Beacon bytes, slots, slots in 15 s")
    for members in (16, 32, 64, 96, 128):
        slots, frames = max(((list_capacity(members, f, args.limit, args.payload), f) for f in range(MIN_FRAMES, MAX_FRAMES + 1)),
                            key=lambda t: t[0] / t[1])
        size = list_beacon_bytes(members, frames, slots) if slots else 0
        print(f"{members}, {frames}, {size}, {slots}, {slots * 2 / frames:.2f}")
    print(f"Rescue slot: slack {rescue_slack_us(args.payload) / 1e3:.1f} ms, covers {rescue_life_us(args.payload) / 1e6:.0f} s "
          f"at {DRIFT_PPM} ppm, {RESCUE_US / 1e6:.0f} s used")


if __name__ == "__main__":
    main()
