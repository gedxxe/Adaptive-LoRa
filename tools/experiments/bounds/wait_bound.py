# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Bound the wait of an eligible Client with the full Builder search of wire v11.

    python -m tools.experiments.bounds.wait_bound

The enumeration covers all feedback sizes while the overdue group is nonempty, also after a span with a list. It holds
for the Builder that refuses a table of turns that leaves out an overdue Client, and while no slot is taken back,
also not in a part of a span (ERR-310).
H assumes that every overdue Client may send at SF10. DATA in a rescue slot breaks this: its Client keeps its place in the
order, but its own pacing blocks it for a while (ERR-309). H_r covers this case. Both hold only under all premises of the
proposition, among them completed Beacon calendars and no wrap of the 16-bit count of Beacons.
See Proposition 3 in docs/research/README.md for the proof and assumptions.
"""
from dataclasses import dataclass
from functools import cache
from struct import Struct

from tools import model_span_frame as span
from tools.model_multiclient import Phy, airtime_us

PAYLOAD, CLIENTS, GRACE = 32, 128, 16
SHORT_SPAN = 8  # kShortSpan: a complete table of at most so many frames ends the search, also with a lower score.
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
def pacing_frames(air_us, ppm, burst_us=BURST_US):
    """Pacer::spacingFrames with the firmware's fast-clock allowance."""
    if not ppm:
        return 1
    window = WINDOW_US + (WINDOW_US + 9999) // 10000
    limit_us = ppm * WINDOW_US // 1_000_000
    return 1 + (air_us * window - 1) // ((limit_us - burst_us) * span.FRAME_US)


def client_spacing(ppm):
    """Frames between two SF10 DATA of one Client whose limit is that of the Gateway."""
    air = span.data_us(PAYLOAD, 10)
    return pacing_frames(air, ppm, air + span.RESERVE_US)


@cache
def affordable_bytes(frames, ppm):
    return max((size for size, air in enumerate(AIRTIME) if pacing_frames(air, ppm) <= frames), default=0)


@cache
def time_capacity(frames, sf, beacon_air):
    return sum(span.slots_in_frame(PAYLOAD, sf, 0 if f else beacon_air, f) for f in range(frames))


def searched_length(frames):
    """The least span length of the Builder search that is not below this one (Proposition 2)."""
    return frames if frames <= 16 else frames + frames % 2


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
    frames: int = span.MAX_FRAMES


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
        frames,
    )


def prefix_score(options, waiting):
    """Score that the best table has at least after the first pass, if no short complete table replaces a better one."""
    best = 0.0
    for option in options:
        best = max(best, score(min(waiting, option.minimum), option.greatest_gap))
        # No earlier table can be complete. This candidate may end the first pass.
        if waiting <= option.maximum:
            break
    return best


def required_score(options, waiting):
    """Least score of the best table when the search ends. waiting Clients of the group may send.

    A complete table of at most SHORT_SPAN frames becomes the best one also if its score is lower (ERR-310). It serves the
    group, so it has a slot for each waiting Client. A later table with a list has to beat only this lower score.
    """
    return min([prefix_score(options, waiting)] + [score(waiting, option.greatest_gap) for option in options
                                                   if option.frames <= SHORT_SPAN and waiting <= option.maximum])


def guaranteed_service(options, waiting):
    """Least number of entries of the group in a table that leaves out one of its Clients that may send.

    waiting counts the Clients of the group that may send. A table that leaves out blocked Clients only is not meant: it
    serves each Client that may send. Entries of blocked Clients in a later frame count too.
    CLIENTS if no table can leave one out.
    """
    best_required_score = required_score(options, waiting)
    served = CLIENTS
    for option in options:
        if option.minimum == option.entries and score(option.entries, option.full_gap) < best_required_score:
            # If it omitted a Client that may send, it is full of single slots of the group. With fewer than 64 entries less than 10 bits
            # are left, and a Beacon with a list has at most 62 entries. So there is no repeat and no list that could
            # raise the score, and the table loses to a required candidate.
            continue
        served = min(served, option.minimum)
    return served


def rank_service(ppm):
    """guaranteed_service() for each number of waiting Clients, the least over all sizes of the feedback."""
    service = [CLIENTS] * (CLIENTS + 1)
    for feedback in FEEDBACK_BITS:
        options = [capacity(frames, ppm, feedback, False) for frames in SPANS]
        options.append(capacity(span.MAX_FRAMES, ppm, feedback, True))
        options = tuple(option for option in options if option is not None)
        for waiting in range(1, CLIENTS + 1):
            service[waiting] = min(service[waiting], guaranteed_service(options, waiting))
    return service


def wait_bound(ppm, blocked=0):
    """Grace Beacons plus the worst number of Beacons in the overdue group, of which at most this many may not send."""
    service = rank_service(ppm)
    # worst[rank] bounds every position up to rank, including after extra progress.
    worst = [0]
    for rank in range(1, CLIENTS + 1):
        # Clients behind this one can be in the group too. It is served, or service[waiting] Clients ahead of it are.
        worst.append(max([worst[-1], 1] + [1 + worst[rank - service[waiting]]
                                           for waiting in range(max(1, rank - blocked), CLIENTS + 1) if service[waiting] < rank]))
    return GRACE + worst[-1]


def rescue_wait_bound(ppm):
    """H_r: a frame has at most one rescue slot, and its DATA blocks the Client in the next client_spacing() - 1 frames."""
    return wait_bound(ppm, client_spacing(ppm) - 1)


def undone_bound(bound):
    """The same with at most two spans in a row of which all or some slots are taken back, as DeadSpan allows."""
    return GRACE + 3 * (bound - GRACE)


if __name__ == "__main__":
    for ppm in LIMITS_PPM:
        label = f"{ppm / 10000:g}%" if ppm else "no limit"
        free, rescue = wait_bound(ppm), rescue_wait_bound(ppm)
        print(f"{label}: H {free}, H_r {rescue} sent Beacons; with slots taken back {undone_bound(free)} and "
              f"{undone_bound(rescue)}; SF10 spacing {client_spacing(ppm)} frames")
