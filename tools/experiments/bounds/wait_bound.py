# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Bound the wait of an eligible Client with the full Builder search of wire v11.

    python -m tools.experiments.bounds.wait_bound

The enumeration covers all feedback sizes while the overdue group is nonempty, also after a span with a list. It holds
for the Builder that refuses a table of turns that leaves out an overdue Client, and for spans that are not taken back.
See Proposition 3 in docs/research/README.md for the proof and assumptions.
"""
from dataclasses import dataclass
from functools import cache
from struct import Struct

from tools import model_span_frame as span
from tools.model_multiclient import Phy, airtime_us

PAYLOAD, CLIENTS, GRACE = 32, 128, 16
SPANS = (*range(2, 17), *range(18, 33, 2))
LIMITS_PPM = (5000, 7000, 10000, 20000, 0)
WINDOW_US = 3_600_000_000
HEADER_BITS = span.header_bits(11)
# Fixed header fields, table ACKs, optional open slots and at most one echo.
FEEDBACK_BITS = sorted({
    HEADER_BITS + m + (8 * o + span.MAX_FRAMES if o else 0) + 72 * echoes
    for m in range(span.GROUP_SLOTS + 1)
    for o in range(span.MAX_OPEN_ACKS + 1)
    for echoes in (0, 1)
    if echoes <= m + o
})
MAX_TABLE_BITS = 16 * span.MAX_ENTRIES
FLOAT = Struct("=f")
AIRTIME = tuple(airtime_us(size, Phy(sf=span.BEACON_SF)) for size in range(span.PACKET_LIMIT + 1))
BURST_US = AIRTIME[-1] + span.RESERVE_US


@cache
def pacing_frames(air_us, ppm):
    """Pacer::spacingFrames with the firmware's fast-clock allowance."""
    if not ppm:
        return 1
    window = WINDOW_US + (WINDOW_US + 9999) // 10000
    limit_us = ppm * WINDOW_US // 1_000_000
    return 1 + (air_us * window - 1) // ((limit_us - BURST_US) * span.FRAME_US)


@cache
def affordable_bytes(frames, ppm):
    return max((size for size, air in enumerate(AIRTIME) if pacing_frames(air, ppm) <= frames), default=0)


@cache
def time_capacity(frames, sf, beacon_air):
    return sum(span.slots_in_frame(PAYLOAD, sf, 0 if f else beacon_air, f) for f in range(frames))


@cache
def score(slots, gap):
    # The squared gaps in this enumeration are exact binary32 integers.
    return FLOAT.unpack(FLOAT.pack(slots / (gap * gap)))[0]


@dataclass(frozen=True)
class Capacity:
    entries: int
    minimum: int
    maximum: int
    greatest_gap: int
    full_gap: int


def capacity(frames, ppm, feedback, pause):
    """Builder::start capacity, plus SF10 and SF7 bounds for distinct Clients."""
    limit = span.PACKET_LIMIT if pause else affordable_bytes(frames, ppm)
    header = feedback + frames
    bits = min(MAX_TABLE_BITS, 8 * (limit - span.BEACON_FIXED) - header)
    # The downward 8-bit search in Builder::start never probes below 16.
    if bits < 16:
        return None
    largest = AIRTIME[span.BEACON_FIXED + (header + bits + 7) // 8]
    entries = min(span.MAX_ENTRIES, bits // 10)
    full = AIRTIME[span.BEACON_FIXED + (header + 10 * entries + 7) // 8]
    return Capacity(
        entries,
        min(entries, time_capacity(frames, 10, largest)),
        min(entries, time_capacity(frames, 7, largest)),
        max(frames, pacing_frames(largest, ppm)),
        max(frames, pacing_frames(full, ppm)),
    )


def guaranteed_service(options, waiting):
    """Lower bound on the number served in order when this many wait."""
    best_required_score = 0.0
    for option in options:
        best_required_score = max(best_required_score, score(min(waiting, option.minimum), option.greatest_gap))
        # No earlier table can be complete. This candidate may end the first pass.
        if waiting <= option.maximum:
            break

    served = waiting
    for option in options:
        if option.minimum == option.entries and score(option.entries, option.full_gap) < best_required_score:
            # If it omitted a Client, it is full of single slots of the group. With fewer than 64 entries less than 10 bits
            # are left, and a Beacon with a list has at most 62 entries. So there is no repeat and no list that could
            # raise the score, and the table loses to a required candidate.
            continue
        served = min(served, option.minimum)
    return served


def rank_service(ppm):
    """For each position, the guaranteed number of earliest Clients served."""
    service = list(range(CLIENTS + 1))
    for feedback in FEEDBACK_BITS:
        options = [capacity(frames, ppm, feedback, False) for frames in SPANS]
        options.append(capacity(span.MAX_FRAMES, ppm, feedback, True))
        options = tuple(option for option in options if option is not None)
        for waiting in range(1, CLIENTS + 1):
            service[waiting] = min(service[waiting], guaranteed_service(options, waiting))
    # The total group can be larger than this Client's position.
    for rank in range(CLIENTS - 1, 0, -1):
        service[rank] = min(service[rank], service[rank + 1])
    return service


def wait_bound(ppm):
    """Grace Beacons plus the worst number of Beacons in the overdue group."""
    service = rank_service(ppm)
    # worst[rank] bounds every position up to rank, including after extra progress.
    worst = [0]
    for rank in range(1, CLIENTS + 1):
        worst.append(max(worst[-1], 1 + worst[rank - service[rank]]))
    return GRACE + worst[-1]


if __name__ == "__main__":
    for ppm in LIMITS_PPM:
        label = f"{ppm / 10000:g}%" if ppm else "no limit"
        print(f"{label}: {wait_bound(ppm)} sent Beacons")
