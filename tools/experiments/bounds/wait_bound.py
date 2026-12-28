# SPDX-License-Identifier: GPL-3.0-only
"""Bound on the wait for a table slot (Proposition 3), ANALYTICAL.

    python -m tools.experiments.bounds.wait_bound

For each transmit-time limit C is the smallest number of Clients of the first group that one Beacon can serve while more
of them wait, over every number of acknowledged slots and open receptions and a Beacon with one echo.
X = 16 + ceil(128 / C). Without an echo only 1 % differs: C is 5, but 6 again if seven or more wait, so X stays.
"""
import functools
import math

from tools import model_span_frame as span
from tools.model_multiclient import Phy, airtime_us

PAYLOAD, CLIENTS, GRACE = 32, 128, 16
SPANS = (*range(2, 17), *range(18, 33, 2))
ECHOES = 1  # While a Client of the first group waits, the Gateway puts at most one echo in a Beacon.


@functools.cache
def air(size):
    return airtime_us(size, Phy(sf=9))


def reach(frames, limit, m, o, pause, echoes=ECHOES):
    """Largest table without repeats, its slots at SF10 and the frames to the next Beacon, or nothing."""
    entries = 0
    for n in range(1, 65):
        try:
            size = span.beacon_bytes(n, frames, m, o, echoes)
        except ValueError:
            break
        need = span.spacing(air(size), limit) if limit else 2
        if need <= frames or pause:
            entries, gap = n, max(frames, need)
    if not entries:
        return None
    first = span.slots_in_frame(PAYLOAD, 10, air(span.beacon_bytes(entries, frames, m, o, echoes)))
    return entries, first + (frames - 1) * span.slots_in_frame(PAYLOAD, 10, 0), gap


def smallest(limit, echoes=ECHOES, waiting=1):
    """C if at least this many Clients of the first group wait."""
    worst = CLIENTS
    for m in range(0, 129):
        for o in range(0, 32):
            if m + o < echoes:
                continue
            options = [x for x in (*(reach(f, limit, m, o, False, echoes) for f in SPANS), reach(32, limit, m, o, True, echoes)) if x]
            for entries, time, gap in options:
                served = min(entries, time)
                # A table that ends with its entries holds only first-group Clients. It wins only with the largest slots / gap^2.
                if entries <= time and served / gap**2 < max(min(max(served + 1, waiting), e, t) / g**2 for e, t, g in options):
                    continue
                worst = min(worst, served)
    return worst


if __name__ == "__main__":
    for limit in (0.005, 0.007, 0.01, 0.02, None):
        c = smallest(limit)
        print(f"{'no limit' if limit is None else f'{limit:.1%}'}: C = {c}, X = {GRACE + math.ceil(CLIENTS / c)} Beacons")
    print(f"1.0%, no echo: C = {smallest(0.01, 0)}, C = {smallest(0.01, 0, 7)} if seven or more wait")
