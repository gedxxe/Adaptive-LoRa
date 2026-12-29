#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Independent stable-periodic schedule model, with times in seconds."""

import argparse
from array import array
from dataclasses import dataclass, field
import csv
import heapq
import math
import random
import sys
from functools import lru_cache

FRAME = 7.5
HOUR = 3600
THRESHOLD = {7: -7.5, 8: -10, 9: -12.5, 10: -15}
SPANS = (*range(2, 17), *range(18, 33, 2))


@lru_cache(maxsize=None)
def airtime(length, sf):
    return (20.25 + 5 * math.ceil((8 * length - 4 * sf + 44) / (4 * sf))) * 2**sf / 125000


AIR = {sf: airtime(81, sf) for sf in THRESHOLD}
SLOT = {sf: air + .188 for sf, air in AIR.items()}
OPEN = SLOT[9]
RESERVED = OPEN + .168
BUDGET = FRAME - 1.020 - 2 * RESERVED


def spacing(air, duty, burst):
    return math.ceil(air / ((duty - burst / HOUR) * FRAME) - 1e-12) if duty else 0


def beacon_bytes(frames, entries, repeats, previous, open_ack, echoes):
    extra = entries + 5 * repeats if repeats else 0
    bits = 43 + frames + 10 * entries + extra + previous + 8 * open_ack
    return 108 + math.ceil((bits + 32 * bool(open_ack)) / 8) + 9 * echoes


@dataclass(frozen=True)
class Link:
    period: int
    phase: float
    level: int

    def sample(self, t):
        return math.floor((t - self.phase) / self.period)

    def generated(self, number):
        return self.phase + number * self.period


class Channel:
    def __init__(self, seed, size, end, slope, fading):
        setup = random.Random(seed)
        self.links = [
            Link(60 if setup.random() < .2 else 900,
                 setup.random(), setup.choices((7, 8, 9, 10), (.55, .25, .15, .05))[0])
            for _ in range(size)
        ]
        self.links = [Link(x.period, x.phase * x.period, x.level) for x in self.links]
        weather = random.Random(seed ^ 0x23ADB6)
        self.noise = [
            array('f', (weather.gauss(0, fading) for _ in range(size)))
            for _ in range(int(end / 15) + 2)
        ]
        self.slope = slope

    def receive(self, client, sf, t, random_draw):
        y = THRESHOLD[self.links[client].level] + 3 + self.noise[int(t / 15)][client]
        probability = 1 / (1 + math.exp((THRESHOLD[sf] - y) / self.slope))
        return y if random_draw() < probability else None


class Age:
    """Integrate the time since the newest accepted generation."""

    def __init__(self, links, warm, end):
        self.links = links
        self.start = [warm] * len(links)
        self.latest = [0.] * len(links)
        self.area = [0.] * len(links)
        self.end = end
        self.warm = warm

    def accept(self, i, number, t):
        generated = self.links[i].generated(number)
        if t >= self.end or generated <= self.latest[i]:
            return
        if t > self.start[i]:
            self.area[i] += (t - self.start[i]) * ((t + self.start[i]) / 2 - self.latest[i])
            self.start[i] = t
        self.latest[i] = generated

    def mean(self):
        normalized = [
            (area + (self.end - start) * ((self.end + start) / 2 - latest)) / link.period
            for area, start, latest, link in zip(self.area, self.start, self.latest, self.links)
        ]
        return sum(normalized) / len(normalized) / (self.end - self.warm)


@dataclass
class Client:
    hint: int = -1
    hinted_record: int = -1
    period: float = 0
    poll: int = 0
    heard: int = -1
    served: int = 0
    snr: float | None = None
    bias: float = 0
    delivery: float = 1
    misses: int = 0
    probes: int = 0
    previous_sf: int = 9
    confirmed: bool = False
    heard_span: int = 0
    heard_frame: int = -1000
    ack: int = -1
    sent: int = -1
    next_tx: float = 0
    open_failures: int = 0
    open_ready: int = 0
    open_attempt: bool = False

    def sf(self, silent):
        if self.snr is None or silent:
            return 10 if self.probes % 3 == 2 else self.previous_sf
        effective = self.snr - self.bias
        for sf, threshold in THRESHOLD.items():
            if effective >= threshold + (1.5 if sf < self.previous_sf else 0):
                return min(sf + self.misses // 2, 10)
        return 10


@dataclass
class Plan:
    slots: list
    next_beacon: int
    air: float
    spare: bool
    open_ack: int
    echoes: int
    score: int


class Adaptive:
    def __init__(self, channel, duty, burst, seed, warm, end):
        self.channel = channel
        self.duty = duty
        self.burst = burst
        self.age = Age(channel.links, warm, end)
        self.end = end
        self.clients = [Client() for _ in channel.links]
        self.rng = random.Random(seed ^ 0x74AD12)
        self.last_slots = 0
        self.open_acks = []
        self.table_acks = []
        self.beacons = 0

    def choose(self, k):
        clients = self.clients
        echoes = min(6, sum(not clients[i].confirmed for i, _, _ in
                            self.open_acks + self.table_acks))
        overdue = sorted((i for i, c in enumerate(clients) if self.beacons - c.served > 16),
                         key=lambda i: clients[i].served)
        if overdue:
            echoes = min(echoes, 1)
        silent = [c.misses >= 2 and k - c.heard >= 2 * (c.period or 16) for c in clients]
        sfs = [c.sf(s) for c, s in zip(clients, silent)]
        due_probes = [i for i, c in enumerate(clients) if silent[i]
                      and k - c.poll >= .15 * (k - c.heard)]
        unknown = []
        for i, c in enumerate(clients):
            if c.hint < 0 and not silent[i]:
                rate = 1 / (c.period or 32)
                score = math.sqrt(rate) * -math.expm1(-rate * (k - c.poll))
                unknown.append((score * c.delivery * (k - max(c.heard, 0))**2, i))
        unknown = [i for _, i in sorted(unknown, key=lambda x: (-x[0], x[1]))]
        known = [i for i, c in enumerate(clients) if c.hint >= 0 and not silent[i]]
        late_probes = sorted((i for i, val in enumerate(silent) if val and i not in due_probes),
                             key=lambda i: clients[i].heard)
        earliest = min((max(c.hint, k) for i in known if (c := clients[i])), default=k + 32)

        def make(frames, repeat, pause=False):
            occupied = [0.] * frames
            rows = [[] for _ in range(frames)]
            next_due = [c.hint for c in clients]
            next_free = [c.next_tx for c in clients]
            placed = set()
            n = r = count = 0
            budget = 237
            if self.duty and not pause:
                while budget > 108 and spacing(airtime(budget, 9), self.duty, self.burst) > frames:
                    budget -= 1
            o, e = min(len(self.open_acks), 31), echoes

            def length(entries, repeats):
                return beacon_bytes(frames, entries, repeats, self.last_slots, o, e)

            # Reserve room for at least one useful entry when trimming feedback.
            while length(1, 0) > budget and (o or e):
                if o:
                    o -= 1
                else:
                    e -= 1
            if length(0, 0) > budget:
                return None
            beacon = airtime(length(0, 0), 9)

            def add(i, f, allow_repeat=False):
                nonlocal n, r, count, beacon
                sf = sfs[i]
                c = clients[i]
                step = max(1, math.ceil(c.period - .1), spacing(AIR[sf], self.duty, self.burst))
                occurrences = range(f, frames, step) if allow_repeat and c.period else (f,)
                repeating = len(occurrences) > 1
                if n == 64 or count + len(occurrences) > 128:
                    return False
                size = length(n + 1, r + repeating)
                if size > budget:
                    return False
                next_air = airtime(size, 9)
                if occupied[0] + next_air > BUDGET:
                    return False
                for j in occurrences:
                    t = (k + j) * FRAME + .340 + occupied[j] + (next_air if j == 0 else 0)
                    if (i in rows[j] or t + 1e-9 < next_free[i]
                            or occupied[j] + SLOT[sf] + (next_air if j == 0 else 0) > BUDGET):
                        return False
                for j in occurrences:
                    rows[j].append(i)
                    occupied[j] += SLOT[sf]
                    t = (k + j) * FRAME + .340 + occupied[j] + (next_air if j == 0 else 0)
                    next_free[i] = t - SLOT[sf] + spacing(AIR[sf], self.duty, self.burst) * FRAME
                placed.add(i)
                n += 1
                r += repeating
                count += len(occurrences)
                return True

            for i in overdue:
                for f in range(frames):
                    if add(i, f):
                        if 0 <= next_due[i] <= k + f:
                            next_due[i] = k + f + (math.ceil(clients[i].period) or 10000)
                        break

            pending_probes = set(due_probes) - placed
            for f in range(frames):
                now = k + f
                for i in due_probes:
                    if i in pending_probes and add(i, f):
                        pending_probes.remove(i)
                if now < earliest:
                    continue
                ready = []
                for i in known:
                    due = next_due[i]
                    if due <= now:
                        c = clients[i]
                        weight = math.sqrt(1 / (c.period or 32)) * c.delivery
                        if i not in placed:
                            weight *= (now - max(c.heard, 0))**2 - (now - due)**2
                        ready.append((-weight, i))
                for _, i in sorted(ready):
                    if add(i, f, repeat) or (repeat and add(i, f)):
                        step = math.ceil(clients[i].period) or 10000
                        uses = sum(i in row for row in rows[f:])
                        next_due[i] = max(next_due[i], now) + step * uses

            score = count
            complete = (not pending_probes and all(i in placed for i in overdue)
                        and all(next_due[i] >= k + frames for i in known))
            for i in unknown + late_probes:
                if i not in placed:
                    for f in range(frames):
                        if add(i, f):
                            break
            gap = max(frames, spacing(beacon, self.duty, self.burst))
            plan = Plan([[(i, sfs[i]) for i in row] for row in rows], gap, beacon,
                        frames > 2 or (complete and all(i in placed for i in unknown)),
                        o, e, score)
            return plan, complete

        best = None
        complete_without_repeats = False
        for repeat in (False, True):
            if repeat and complete_without_repeats:
                break
            for frames in SPANS:
                candidate = make(frames, repeat)
                if candidate is None:
                    continue
                plan, complete = candidate
                if best is None or plan.score * best.next_beacon**2 > best.score * plan.next_beacon**2:
                    best = plan
                if complete:
                    if frames <= 8:
                        return plan
                    complete_without_repeats |= not repeat
                    break
            paused = make(32, repeat, pause=True)
            if paused:
                plan, _ = paused
                if best is None or plan.score * best.next_beacon**2 > best.score * plan.next_beacon**2:
                    best = plan
        assert best is not None
        return best

    def deliver(self, i, sf, number, k, t, spare):
        y = self.channel.receive(i, sf, t, self.rng.random)
        c = self.clients[i]
        if y is None:
            return False
        link = self.channel.links[i]
        self.age.accept(i, number, t + AIR[sf])
        hint = math.floor(link.generated(number + 1) / FRAME) + 1
        if number > c.hinted_record:
            if c.hinted_record >= 0:
                estimate = (hint - c.hint) / (number - c.hinted_record)
                c.period = .75 * c.period + .25 * estimate if c.period else estimate
            c.hint = hint
            c.hinted_record = number
        c.snr = y if c.snr is None else .75 * c.snr + .25 * y
        c.bias = max(-1, min(8, c.bias + min(2, c.misses) * (.45 if spare else .10) - .05))
        c.misses = 0
        c.delivery = .875 * c.delivery + .125
        c.heard = k
        return True

    def transmit(self, i, sf, frame, t):
        c = self.clients[i]
        number = self.channel.links[i].sample(t)
        if number <= max(c.ack, c.sent) or t + 1e-9 < c.next_tx or t + AIR[sf] > self.end:
            return None
        c.sent = number
        c.next_tx = t + spacing(AIR[sf], self.duty, self.burst) * FRAME
        return number

    def run(self):
        k = 0
        clients = self.clients
        while k * FRAME < self.end:
            plan = self.choose(k)
            frames = len(plan.slots)
            self.beacons += 1
            heard = []
            beacon_heard = self.channel.receive
            for i, c in enumerate(clients):
                ok = beacon_heard(i, 9, k * FRAME, self.rng.random) is not None
                heard.append(ok)
                if ok:
                    if c.open_attempt:
                        c.open_failures += 1
                    c.open_attempt = False
                    c.open_ready = k + self.rng.randrange(1 << min(c.open_failures, 3))
                    c.heard_span = frames
                    c.heard_frame = k
                    c.sent = -1
            echoes = plan.echoes
            for i, number, _ in self.table_acks + self.open_acks[:plan.open_ack]:
                c = clients[i]
                echoed = c.confirmed or echoes > 0
                if not c.confirmed and echoes:
                    echoes -= 1
                if heard[i] and echoed:
                    c.confirmed = True
                    c.ack = max(c.ack, number)
                    c.open_failures = 0
                    c.open_ready = k
            self.table_acks, self.open_acks = [], []
            self.last_slots = sum(map(len, plan.slots))
            last_table = {i: f for f, row in enumerate(plan.slots) for i, _ in row}
            for f, row in enumerate(plan.slots):
                now = k + f
                t = now * FRAME + .340 + (plan.air if f == 0 else 0)
                if t >= self.end:
                    break
                for i, sf in row:
                    c = clients[i]
                    due = c.hint >= 0 and c.hint <= now and not (c.hint == now and c.heard == now)
                    number = self.transmit(i, sf, now, t) if heard[i] else None
                    c.served = self.beacons
                    c.poll = now
                    c.previous_sf = sf
                    if c.snr is None or c.misses >= 2:
                        c.probes += 1
                    if number is not None and self.deliver(i, sf, number, now, t, plan.spare):
                        self.table_acks.append((i, number, f))
                    elif due:
                        c.misses += 1
                        c.delivery *= .875
                    t += SLOT[sf]
                room = min(30, math.floor(((now + 1) * FRAME - .680 - t - 2 * RESERVED) / OPEN))
                room = max(0, room)
                opens = (now + 1) * FRAME - .680 - room * OPEN - 2 * RESERVED
                attempts = {}
                for i, c in enumerate(clients):
                    if heard[i]:
                        if last_table.get(i, -1) >= f or now < c.open_ready:
                            continue
                    elif not (c.confirmed and c.heard_span > 2
                              and c.heard_frame + c.heard_span <= now < c.heard_frame + 64):
                        continue
                    if self.channel.links[i].sample((now + 1) * FRAME) <= max(c.ack, c.sent):
                        continue
                    slot = self.rng.randrange(room + 2) if heard[i] else room + self.rng.randrange(2)
                    launch = opens + min(slot, room) * OPEN + max(0, slot - room) * RESERVED
                    number = self.transmit(i, 9, now, launch)
                    if number is not None:
                        c.open_attempt = True
                        attempts.setdefault(slot, []).append((i, number, launch))
                for packets in attempts.values():
                    if len(packets) == 1:
                        i, number, launch = packets[0]
                        if self.deliver(i, 9, number, now, launch, plan.spare):
                            self.open_acks.append((i, number, f))
                            clients[i].served = self.beacons
            k += plan.next_beacon
        return self.age.mean()


def calendar(channel, duty, burst, seed, warm, end, power, margin, repeats):
    """Use a fixed weighted sequence of service tickets, independent of sample phase."""
    rng = random.Random(seed ^ 0x41E242)
    links = channel.links
    age = Age(links, warm, end)
    sfs = [min(10, link.level + margin) for link in links]
    weights = [(900 / link.period)**power for link in links]
    tickets = [(rng.random() / weight, i) for i, weight in enumerate(weights)]
    heapq.heapify(tickets)
    ready = [0.] * len(links)
    latest = [-1] * len(links)
    used = [0] * len(links)
    sync = airtime(110, 9)
    cadence = max(2, spacing(sync, duty, burst))
    t = 0.
    next_sync = 0.
    while t < end:
        if t >= next_sync - 1e-9:
            t = next_sync + sync
            next_sync += cadence * FRAME
        priority, i = heapq.heappop(tickets)
        sf = sfs[i]
        if t + AIR[sf] + .140 > next_sync:
            heapq.heappush(tickets, (priority, i))
            t = next_sync
            continue
        heapq.heappush(tickets, (priority + 1 / weights[i], i))
        number = links[i].sample(t)
        if number > latest[i]:
            latest[i] = number
            used[i] = 0
        if number >= 0 and used[i] <= repeats and t >= ready[i]:
            used[i] += 1
            ready[i] = t + spacing(AIR[sf], duty, burst) * FRAME
            if channel.receive(i, sf, t, rng.random) is not None:
                age.accept(i, number, t + AIR[sf])
        t += AIR[sf] + .140
    return age.mean()


CELLS = ((64, .01), (64, .02), (64, 0), (128, .005), (128, .01), (128, .02), (128, 0))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--seeds', type=int, default=10)
    parser.add_argument('--first-seed', type=int, default=50100)
    parser.add_argument('--hours', type=float, default=24)
    parser.add_argument('--warm', type=float, default=4)
    parser.add_argument('--slope', type=float, default=1.)
    parser.add_argument('--fading', type=float, default=1.)
    parser.add_argument('--burst', type=float, default=1.168)
    parser.add_argument('--power', type=float, default=.5)
    parser.add_argument('--margin', type=int, default=1)
    parser.add_argument('--repeats', type=int, default=1)
    parser.add_argument('--size', type=int)
    parser.add_argument('--duty', type=float)
    args = parser.parse_args()
    writer = csv.writer(sys.stdout)
    writer.writerow(('clients', 'duty', 'seed', 'adaptive', 'calendar'))
    for n, duty in CELLS:
        if args.size and n != args.size or args.duty is not None and duty != args.duty:
            continue
        for seed in range(args.first_seed, args.first_seed + args.seeds):
            end, warm = args.hours * HOUR, args.warm * HOUR
            channel = Channel(seed, n, end, args.slope, args.fading)
            adaptive = Adaptive(channel, duty, args.burst, seed, warm, end).run()
            fixed = calendar(channel, duty, args.burst, seed, warm, end,
                             args.power, args.margin, args.repeats)
            writer.writerow((n, duty, seed, f'{adaptive:.9f}', f'{fixed:.9f}'))
            sys.stdout.flush()


if __name__ == '__main__':
    main()
