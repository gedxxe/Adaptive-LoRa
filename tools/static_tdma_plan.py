# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2027 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Generate the flash plan shared by both roles of a static TDMA network."""

import argparse
from bisect import bisect_right
from collections import Counter
from dataclasses import dataclass
from fractions import Fraction
import hashlib
import json
import math
from pathlib import Path

try:
    from .lora_airtime import BANDWIDTHS_KHZ, time_on_air_us
    from .regional_profiles import PROFILES
except ImportError:
    from lora_airtime import BANDWIDTHS_KHZ, time_on_air_us
    from regional_profiles import PROFILES


FRAME_US = 7_500_000
LAUNCH_US = 60_000
SLOT_WORK_US = 140_000
VERIFY_US = 340_000
PREPARE_TAIL_US = 680_000
TX_RESERVE_US = 2_000_000
REFERENCE_FRAMES = 11_520
MAX_CYCLE_FRAMES = 1024
MIN_CAPACITY_RATIO = 0.98
MAX_SHARE_ERROR = 0.001


def air_us(size, sf):
    return int(time_on_air_us(sf, BANDWIDTHS_KHZ["125"], 5, 8, 1, 1, "auto", size))


SYNC_AIR_US = air_us(115, 9)


def data_air_us(ceiling, sf):
    return air_us(49 + ceiling, sf)


def integer(value, name, low, high):
    if type(value) is not int or not low <= value <= high:
        raise ValueError(f"{name} must be an integer in {low}..{high}")
    return value


def number(value, name, low, high):
    if type(value) not in (int, float) or not low <= value <= high:
        raise ValueError(f"{name} must be a number in {low}..{high}")
    return value


def initial_sf(snr_db, extra_steps):
    thresholds = (-7.5, -10, -12.5, -15)
    sf = next((sf for sf, threshold in enumerate(thresholds, 7) if snr_db - threshold >= 3), 10)
    return min(10, sf + extra_steps)


@dataclass(frozen=True)
class Client:
    node_id: int
    period_ms: int
    sf: int


@dataclass(frozen=True)
class Inputs:
    gateway_id: int
    profile: int
    ceiling: int
    window_us: int
    gateway_limit_us: int
    client_limit_us: int
    sync_ms: int
    period_weight: float
    slot_weight: float
    guard_us: int
    hold_ms: int
    repeats: int
    queue_records: int
    airtime_spacing: bool
    tail_us: int
    clients: tuple


def read_inputs(raw):
    if not isinstance(raw, dict):
        raise ValueError("the plan must be a JSON object")
    keys = {"description", "profile", "gateway_id", "gateway_duty_ppm", "client_duty_ppm",
            "payload_ceiling", "sync_ms", "period_weight", "slot_weight", "guard_us", "hold_ms",
            "repeats", "queue_records", "airtime_spacing", "many_slots", "sf_steps", "tail_us", "clients"}
    unknown = raw.keys() - keys
    if unknown:
        raise ValueError(f"unknown plan settings: {', '.join(sorted(unknown))}")
    profile = PROFILES[raw["profile"]]
    if profile["evidence"] != "VERIFIED" or profile["dwell_limit_us"]:
        raise ValueError("static TDMA needs a verified profile with no separate dwell limit")
    gateway = integer(raw["gateway_id"], "gateway_id", 1, 65534)
    ceiling = integer(raw["payload_ceiling"], "payload_ceiling", 7, 64)
    if raw.get("many_slots", False) is not False:
        raise ValueError("static TDMA requires at most one slot per Client in each frame")
    queue_records = integer(raw["queue_records"], "queue_records", 1, 8)
    if queue_records not in (1, 8):
        raise ValueError("queue_records must be 1 or 8")
    spacing = raw["airtime_spacing"]
    if type(spacing) is not bool:
        raise ValueError("airtime_spacing must be true or false")
    steps = integer(raw.get("sf_steps", 0), "sf_steps", 0, 3)
    clients = []
    for entry in raw["clients"]:
        node = integer(entry["id"], "Client id", 1, 65534)
        period = integer(entry["report_ms"], "report_ms", 1000, 3600000)
        if ("sf" in entry) == ("initial_snr_db" in entry):
            raise ValueError("each Client needs either sf or initial_snr_db")
        sf = (integer(entry["sf"], "sf", 7, 10) if "sf" in entry else
              initial_sf(number(entry["initial_snr_db"], "initial_snr_db", -200, 200), steps))
        clients.append(Client(node, period, sf))
    integer(len(clients), "Client count", 1, 128)
    clients.sort(key=lambda client: client.node_id)
    expected = [p + (2 if p + 1 >= gateway else 1) for p in range(len(clients))]
    if [client.node_id for client in clients] != expected:
        raise ValueError("Client IDs must match the contiguous firmware registry, excluding the Gateway ID")

    window_us = profile["duty_window_s"] * 1_000_000
    limits = []
    for role, burst in (("gateway", air_us(237, 9)), ("client", data_air_us(ceiling, 10))):
        cap = profile["duty_ppm"][role]
        limit = integer(raw.get(f"{role}_duty_ppm", cap), f"{role}_duty_ppm", 1, cap)
        if not window_us and limit != cap:
            raise ValueError("an airtime cap requires a profile with a duty window")
        limit_us = window_us * limit // 1_000_000 if limit < 1_000_000 else 0
        if limit_us and limit_us <= burst + TX_RESERVE_US:
            raise ValueError(f"{role} airtime limit cannot admit the watchdog reserve and longest packet")
        limits.append(limit_us)
    return Inputs(gateway, profile["id"], ceiling, window_us, *limits,
                  integer(raw["sync_ms"], "sync_ms", 1, FRAME_US * MAX_CYCLE_FRAMES // 1000),
                  number(raw["period_weight"], "period_weight", 0, 4),
                  number(raw["slot_weight"], "slot_weight", 0, 4),
                  integer(raw["guard_us"], "guard_us", 0, 2_000_000),
                  integer(raw["hold_ms"], "hold_ms", 1, 14_400_000),
                  integer(raw["repeats"], "repeats", 0, 31), queue_records, spacing,
                  integer(raw.get("tail_us", 0), "tail_us", 0, 1_000_000), tuple(clients))


def pace(window, limit, longest):
    if not limit:
        return 0, 1
    if window > 60_000_000:
        return window + (window + 9999) // 10000, limit - longest - TX_RESERVE_US
    return window, limit - TX_RESERVE_US


def sync_stride(plan):
    window, limit = pace(plan.window_us, plan.gateway_limit_us, air_us(237, 9))
    return max(1, math.ceil(Fraction(plan.sync_ms * 1000, FRAME_US)),
               math.ceil(Fraction(SYNC_AIR_US * window, limit * FRAME_US)))


def slot_spacing(plan):
    window, limit = pace(plan.window_us, plan.client_limit_us, data_air_us(plan.ceiling, 10))
    return [(LAUNCH_US + plan.guard_us // 2) / 1e6 +
            (data_air_us(plan.ceiling, client.sf) / 1e6) * window / limit
            if plan.airtime_spacing and window else 0.0 for client in plan.clients]


def unwrapped(plan, frames):
    """Port the model's dense slot allocation with one slot per Client in each frame."""
    stride = sync_stride(plan)
    lengths = [(data_air_us(plan.ceiling, c.sf) + SLOT_WORK_US) / 1e6 + plan.guard_us / 1e6
               for c in plan.clients]
    steps = [math.pow(c.period_ms / 1000, plan.period_weight) * math.pow(length, plan.slot_weight)
             for c, length in zip(plan.clients, lengths)]
    turns = [(step * (p + 1) / len(steps), p) for p, step in enumerate(steps)]
    apart = slot_spacing(plan)
    ready = [0.0] * len(steps)
    for f in range(frames):
        at = (SYNC_AIR_US + VERIFY_US) / 1e6 if f % stride == 0 else 0.0
        stop = 7.5 - (PREPARE_TAIL_US if (f + 1) % stride == 0 else plan.tail_us) / 1e6
        used = set()
        slots = []
        while True:
            wake = math.inf
            for turn, p in sorted(turns):
                if p in used or at + lengths[p] > stop:
                    continue
                start = ready[p] - f * 7.5
                if plan.airtime_spacing and start > at:
                    if start + lengths[p] <= stop:
                        wake = min(wake, start)
                    continue
                ready[p] = f * 7.5 + at + apart[p]
                slots.append((p, at))
                at += lengths[p]
                used.add(p)
                turns[p] = (turn + steps[p], p)
                break
            else:
                if not math.isfinite(wake):
                    break
                at = wake
        yield slots


def cycle(plan):
    stride = sync_stride(plan)
    if plan.hold_ms * 1000 < stride * FRAME_US:
        raise ValueError("hold must cover at least one Sync interval")
    frames = list(unwrapped(plan, REFERENCE_FRAMES))
    shares = Counter(p for frame in frames for p, _ in frame)
    launches = [[] for _ in plan.clients]
    apart_us = [math.ceil(apart * 1e6) for apart in slot_spacing(plan)]
    best = None
    for f, frame in enumerate(frames[:MAX_CYCLE_FRAMES], 1):
        for p, at in frame:
            instant = (f - 1) * FRAME_US + round(at * 1e6)
            launches[p].append(instant)
        if f % stride or not all(launches):
            continue
        # Keep allocating up to the seam. Each Client has its own last
        # permitted launch, set by its first launch in the next cycle.
        cutoffs = [starts[0] + f * FRAME_US - apart for starts, apart in zip(launches, apart_us)]
        counts = [bisect_right(starts, stop) for starts, stop in zip(launches, cutoffs)]
        if not all(counts):
            continue
        total = sum(counts)
        ratio = (total * REFERENCE_FRAMES) / (f * shares.total())
        differences = [count / total - shares[p] / shares.total() for p, count in enumerate(counts)]
        error = max(map(abs, differences))
        # Once both bounds hold, prefer the shortest plan that meets them.
        # When no candidate meets the capacity target at acceptable shares,
        # find the highest capacity among candidates at acceptable shares.
        key = (error > MAX_SHARE_ERROR, ratio < MIN_CAPACITY_RATIO,
               -ratio if ratio < MIN_CAPACITY_RATIO else 0,
               error if error > MAX_SHARE_ERROR else 0, f)
        if best is None or key < best[0]:
            best = key, f, cutoffs, differences, ratio
    if best is None:
        raise ValueError(f"no cyclic plan fits within {MAX_CYCLE_FRAMES} frames with the required DATA spacing")
    _, length, cutoffs, differences, ratio = best
    table = [[(p, at) for p, at in frame if f * FRAME_US + round(at * 1e6) <= cutoffs[p]]
             for f, frame in enumerate(frames[:length])]
    return table, differences, ratio


def header(plan, frames):
    table = [[(p, round(at * 1e6)) for p, at in frame] for frame in frames]
    digest = hashlib.sha256(json.dumps([plan.__dict__, table], default=lambda x: x.__dict__,
                                       sort_keys=True).encode()).hexdigest()[:12]
    lines = [
        "// SPDX-License-Identifier: GPL-3.0-only",
        "// Copyright (C) 2027 I Gede Bagus Jayendra. Attribution terms: see NOTICE",
        "// Generated by tools/static_tdma_plan.py.",
        "#pragma once",
        "namespace adaptive_lora::static_tdma {",
        f'inline constexpr char kHash[] = "{digest}";',
        f"inline constexpr uint16_t kGatewayId = {plan.gateway_id};",
        f"inline constexpr auto kProfile = static_cast<regulatory::ProfileId>({plan.profile});",
        f"inline constexpr uint8_t kCeiling = {plan.ceiling};",
        f"inline constexpr uint32_t kSyncStride = {sync_stride(plan)};",
        f"inline constexpr uint32_t kGuardUs = {plan.guard_us};",
        f"inline constexpr uint64_t kHoldUs = {plan.hold_ms * 1000}ULL;",
        f"inline constexpr uint8_t kAttemptLimit = {1 + plan.repeats};",
        f"inline constexpr uint8_t kQueueRecords = {plan.queue_records};",
        f"inline constexpr uint64_t kWindowUs = {plan.window_us}ULL;",
        f"inline constexpr uint64_t kGatewayLimitUs = {plan.gateway_limit_us}ULL;",
        f"inline constexpr uint64_t kClientLimitUs = {plan.client_limit_us}ULL;",
        "inline constexpr Client kClients[] = {",
    ]
    lines.extend(f"    {{{c.node_id}, {c.period_ms}, {c.sf}}}," for c in plan.clients)
    lines.append("};\ninline constexpr Slot kSlots[] = {")
    for frame in table:
        if frame:
            lines.append("    " + " ".join(f"{{{p}, {at}}}," for p, at in frame))
    lines.append("};\ninline constexpr uint16_t kFrameStarts[] = {")
    starts = [0]
    for frame in table:
        starts.append(starts[-1] + len(frame))
    if starts[-1] > 65535:
        raise ValueError("plan exceeds the 16-bit flash slot index")
    lines.extend("    " + ", ".join(map(str, starts[i:i + 12])) + "," for i in range(0, len(starts), 12))
    lines.extend(("};", "}", ""))
    return "\n".join(lines)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("plan", type=Path)
    parser.add_argument("header", type=Path)
    args = parser.parse_args()
    try:
        plan = read_inputs(json.loads(args.plan.read_text(encoding="utf-8")))
        frames, differences, ratio = cycle(plan)
        args.header.write_text(header(plan, frames), encoding="ascii", newline="\n")
    except (ValueError, KeyError, TypeError, OSError) as error:
        parser.error(str(error))
    print(f"frames={len(frames)} cycle_ms={len(frames) * FRAME_US // 1000} "
          f"sync_stride={sync_stride(plan)} capacity_ratio={ratio:.6f}")
    for client, difference in zip(plan.clients, differences):
        print(f"client_id={client.node_id} slot_share_difference_pp={100 * difference:+.4f}")


if __name__ == "__main__":
    main()
