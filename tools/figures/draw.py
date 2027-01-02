# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Draw the SVG figures of README.md, SCHEDULED_LINK.md and CONFIGURATION.md.

    python -m tools.figures.draw           writes the SVG files
    python -m tools.figures.draw --check   stops when a file differs from its drawing

Times come from tools/model_span_frame.py and tools/lora_airtime.py. The memory sizes
come from the recorded build of the default image.
"""
import csv
import json
import math
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import lora_airtime  # noqa: E402
import model_beacon_frame as beacon  # noqa: E402
import model_span_frame as span  # noqa: E402

from tools import plan9_record, v10_tables, v11_unseen_study, v9_tables  # noqa: E402

from .ieee import GROUPS, INK, ROOT, PAPER, RULE, SOFT, Figure  # noqa: E402

MEMORY_LOG = "logs/build/iteration-100-build.log"


def architecture():
    f = Figure("adaptive-architecture", 1200, 430, "One Gateway radio serves up to 128 Clients on one LoRa channel",
               "Structure of the network. One Gateway with one half-duplex radio serves up to 128 registered Clients. One Beacon gives up to 128 slots, or 216 with a list of Clients, "
               "in a span of 2 to 32 frames. The network has two packet types. Every packet is authenticated, and DATA is encrypted.")
    f.zone(20, 14, 440, 402, "Gateway: ESP32-S3, one SX1262")
    left = (("Slot schedule", "Adaptive or Rotation Mode"), ("Data rate rule", "SF7 to SF10 for each Client"),
            ("Airtime account", "times each Beacon"), ("Record output", "to the application"))
    for n, (name, what) in enumerate(left):
        f.box(44, 52 + n * 88, 236, 68, [name, what], "control" if n < 3 else "green", bold=True)
    f.box(322, 52, 114, 332, ["Secure link", "sign,", "verify,", "decrypt"], "sand", bold=True)
    for n in range(4):
        y = 86 + n * 88
        f.arrow([(280, y), (322, y)] if n < 3 else [(322, y), (280, y)])
    f.zone(760, 14, 420, 402, "Clients 1 to *N*, *N* ≤ 128")
    for n, name in enumerate(("Client 1", "Client 2", "Client *N*")):
        y = 52 + n * 122
        f.box(784, y, 128, 88, [name, "one SX1262"], "sand", bold=True)
        f.box(960, y, 196, 88, ["Record queue", "in RAM or flash"], "green", bold=True)
        f.arrow([(960, y + 44), (912, y + 44)])
    f.text(848, 288, "· · ·", 20, SOFT, anchor="middle")
    f.arrow([(436, 160), (760, 160)], "Beacon: slots of a span, SF, ACKs", at=(598, 130))
    f.text(598, 150, "signed with ECDSA P-256, SF9", 14, SOFT, anchor="middle")
    f.arrow([(760, 240), (436, 240)], "DATA: record, time of the next one", at=(598, 210))
    f.text(598, 230, "AES-128-CCM, SF7 to SF10", 14, SOFT, anchor="middle")
    f.text(598, 300, "One reception at a time.", 16, anchor="middle")
    f.save()


def slots():
    """One span of a small example: who gets a slot, from the rules of span_schedule.h."""
    f = Figure("adaptive-slots", 1200, 580, "Who gets a slot in the two modes, and with a list",
               "Example of one span with eight Clients and room for three table slots in a frame, not a run. A dot marks a frame before which a new sample became ready. Two open slots are drawn in each frame as placeholders. The reserved and rescue slots are not marked. "
               "Client 8 cannot announce its samples, Client 7 has no power, and Client 6 has an announced sample after the span. (a) Rotation Mode lists each Client once in registry order, and a listed Client uses no open slot. The later samples of 1, 2, 3 and 4 wait for the next span. "
               "(b) Adaptive Mode places a slot after each announced sample, one for Client 8 and one probe for Client 7. The two slots of Client 1 can be one entry that repeats. A sample without a later slot uses an open slot. "
               "(c) Another network, with twelve Clients and more samples than entries can serve. A list names its members once, and they take turns in registry order through the room of the frames. A turn is blind, so it can stay empty, here for Client 8.")
    x0, wide, frames = 176, 252, 4
    ready = {0: (1, 5), 1: (3,), 2: (1, 8), 3: (2, 4)}
    f.text(20, 58, "New sample", 17)
    for n in range(frames):
        f.text(x0 + n * wide + 118, 26, "Frame *k*" + (f" + {n}" if n else ""), 17, anchor="middle")
        for m, client in enumerate(ready[n]):
            cx = x0 + n * wide + 60 + m * 60
            f.parts.append(f'<circle cx="{cx}" cy="52" r="5" fill="{INK}"/>')
            f.text(cx + 9, 58, str(client), 17)

    def row(y, name, table, open_part, late):
        f.text(20, y + 50, name, 17, bold=True)
        waiting = set()
        for n in range(frames):
            waiting |= set(ready[n])
            x = x0 + n * wide
            f.rect(x, y, 236, 84, "none", RULE, 1.0, "3 3")
            for m, client in enumerate(table[n]):
                f.box(x + 8 + m * 43, y + 12, 39, 60, [str(client)], "data" if client in waiting else "free", 19)
                waiting.discard(client)
            for m in range(2):
                client = open_part.get(n) if m == 1 else None
                left = x + 146 + m * 43
                if client:
                    assert client in waiting and all(client not in later for later in table[n:])
                    f.box(left, y + 12, 39, 60, [str(client)], "green", 19)
                    waiting.discard(client)
                else:
                    f.rect(left, y + 12, 39, 60, PAPER, GROUPS["green"][1], 1.0, "4 3")
        assert waiting == late
        return sum(map(len, table))

    # Client 1 reports every two frames. Its two slots can be one entry of the table.
    counts = (row(84, "(a) Rotation", ((1, 2, 3), (4, 5, 6), (7, 8), ()), {}, {1, 2, 3, 4}),
              row(190, "(b) Adaptive", ((1, 5, 8), (3, 7), (1,), (2, 4)), {2: 8}, set()))
    assert counts == (8, 8)
    middle = lambda n, m: x0 + n * wide + 8 + m * 43 + 19.5
    f.parts.append(f'<path d="M{middle(0, 0)} 262 v18 H{middle(2, 0)} v-18" fill="none" stroke="{INK}" stroke-width="1.2" stroke-dasharray="5 3"/>')
    f.text((middle(0, 0) + middle(2, 0)) / 2, 298, "one entry if it repeats every 2 frames", 16, anchor="middle")
    f.text(20, 366, "(c) List, turns", 17, bold=True)
    for n in range(frames):
        x = x0 + n * wide
        f.rect(x, 316, 236, 84, "none", RULE, 1.0, "3 3")
        for m in range(3):
            client = 3 * n + m + 1
            f.box(x + 8 + m * 43, 328, 39, 60, [str(client)], "free" if client == 8 else "data", 19)
        for m in range(2):
            f.rect(x + 146 + m * 43, 328, 39, 60, PAPER, GROUPS["green"][1], 1.0, "4 3")
    f.line([(x0, 416), (x0 + frames * wide - 16, 416)], INK, 1.2, arrow=True)
    f.text(x0, 440, "Time, 7.5 s for each frame. Frame *k* begins with the Beacon, not drawn: 8 entries in (a), 8 or 7 in (b), one list in (c).", 17)
    for n, (group, name) in enumerate((("data", "table slot with DATA"), ("free", "table slot, empty"), ("green", "open slot with DATA"), ("", "open slot, empty"))):
        fill, edge = GROUPS[group] if group else (PAPER, GROUPS["green"][1])
        x = x0 + n * 240
        f.rect(x, 458, 26, 26, fill, edge, 1.1, "" if group else "4 3")
        f.text(x + 34, 477, name, 17)
    f.text(x0, 522, "Slots are drawn with one length. In a frame their length follows the SF.", 17, SOFT)
    f.text(x0, 546, "The next Beacon can acknowledge the DATA of the span that the application took.", 17, SOFT)
    f.save()


def frame():
    """The span without a limit and at 1 % on their time axes, from the terms of the equations and to scale."""
    second = 1e6
    clock = lambda n: span.CLOCK_GUARD_US // span.MAX_FRAMES * (n + 1) / second  # The clock error since the Beacon.
    part = lambda sf: span.data_us(32, sf) / second

    def calendar(tables, air, rescue=()):
        """(kind, SF, start, length) of each packet and open slot of a span."""
        out = []
        for n, sfs in enumerate(tables):
            start = n * span.FRAME_US / second
            t = start + beacon.VERIFY_US / second
            if n == 0:
                out.append(("control", 9, start, air))
                t += air
            for sf in sfs:
                out.append(("data", sf, t + clock(n) / 2, part(sf)))
                t += part(sf) + beacon.SLOT_GUARD_US / second + clock(n)
            end = start + span.OPEN_END_US / second
            reserved, regular = span.reserved_us(32) / second, span.slot_us(32, 9) / second
            count = 2 + int((end - 2 * reserved - t) / regular)
            assert count >= 2
            for m in range(count):
                length = reserved if m < 2 else regular
                end -= length
                if n not in rescue or m >= 2:
                    out.append(("open", 9, end, length))
                elif m == 1:
                    out.append(("rescue", 10, end, 2 * reserved))
        return out

    first = ([7] * 4 + [8] * 2, [7] * 3 + [8] * 2 + [10])
    n = sum(map(len, first))
    a = calendar(first, span.beacon_us(n, 2, n) / second)
    # At 1 %: 64 Clients with the SF shares of the study, spread over the shortest span that the limit allows.
    group = sorted([7] * 21 + [8] * 16 + [9] * 11 + [10] * 5, key=lambda sf: (sf * 7) % 5)
    frames = next(v for v in range(span.MIN_FRAMES, span.MAX_FRAMES + 1) if span.largest_table(v, 0.01, 4) >= len(group))
    many = [[] for _ in range(frames)]
    for index in range(len(group)):
        many[index % frames].append(group[(index * 11) % len(group)])
    rescue_offsets = range(span.RESCUE_EVERY - 1, frames, span.RESCUE_EVERY)  # The first frame has ID 1.
    b = calendar(many, span.beacon_us(len(group), frames, len(group), 4) / second, rescue_offsets)

    f = Figure("adaptive-frame", 1200, 520, "Span of one Beacon without an airtime limit and at 1 %, to scale",
               f"Example of the time between two Beacons, 32 B payload. Each part is to scale, but the time axis of (b) covers about seven times as much. (a) Without a limit: 2 frames, {n} table slots. Blue is the Beacon, orange is a DATA packet in a table slot without the guard time of the slot, and a "
               f"dashed box is a whole open slot at SF9. The last two slots are reserved. In (b) one SF10 rescue slot, the grey box, replaces them in frames whose number is divisible by 3. If the Beacon sets often, every frame uses that slot. (b) At a limit of 1 % for the Gateway: one Beacon with {len(group)} slots for {frames} frames. "
               "The next Beacon can acknowledge the DATA of the span.")
    x0 = 142

    def lanes(y, letter, title, events, total, tick, closing):
        scale = 1040 / total
        X = lambda v: x0 + v * scale
        f.text(20, y + 4, letter, 18, bold=True)
        f.text(52, y + 4, title, 18, bold=True)
        for dy, name in ((72, "Gateway TX"), (132, "Client TX")):
            f.text(20, y + dy - 12, name, 17)
            f.line([(x0, y + dy), (X(total), y + dy)], RULE, 0.8)
        for kind, sf, start, length in events + [("control", 9, closing, events[0][3])]:
            top = y + (32 if kind == "control" else 92)
            if start + length > total:
                length = total - start
            if kind == "rescue":
                f.rect(X(start), top, length * scale, 40, GROUPS["grey"][0], GROUPS["green"][1], 1.0)
            elif kind == "open":
                f.rect(X(start), top, length * scale, 40, PAPER, GROUPS["green"][1], 0.8, "3 2")
            else:
                fill, edge = GROUPS[kind]
                f.rect(X(start), top, length * scale, 40, fill, edge, 1.0)
        for v in range(int(closing / 7.5) + 1):
            f.line([(X(v * 7.5), y + 20), (X(v * 7.5), y + 146)], RULE, 0.8, "4 3")
        f.line([(x0, y + 146), (X(total), y + 146)], INK, 1.0)
        for v in range(0, int(total) + 1, tick):
            f.line([(X(v), y + 146), (X(v), y + 152)], INK, 1.0)
            f.text(X(v), y + 170, f"{v}", 16, anchor="middle")
        return X

    X = lanes(26, "(a)", "No limit: one Beacon every 15 s", a, 16.5, 5, 15.0)
    f.text(X(0), 52, "Beacon", 15)
    f.text(X(12.6), 196, "Time (s)", 16, anchor="middle")
    for index in range(2):
        for kind, name in (("data", "table DATA"), ("open", "open slots")):
            inside = [e for e in a if e[0] == kind and index * 7.5 <= e[2] < (index + 1) * 7.5]
            left, right = min(e[2] for e in inside), max(e[2] + e[3] for e in inside)
            f.text(X((left + right) / 2), 112, name, 15, anchor="middle")
    for e in a:
        if e[0] == "data":
            f.text(X(e[2] + e[3] / 2), 143, str(e[1]), 13, anchor="middle")
    lanes(262, "(b)", f"Limit of 1 %: one Beacon every {frames * 7.5:g} s", b, frames * 7.5 + 7.5, 15, frames * 7.5)
    f.text(20, 488, "Numbers in (a) are the SF. Vertical lines: frames of 7.5 s.", 16, SOFT)
    for at, name, rect in ((460, "Beacon", GROUPS["control"]), (560, "DATA packet", GROUPS["data"]),
                           (700, "open slot, SF9", (PAPER, GROUPS["green"][1], 0.8, "3 2")), (850, "rescue slot, SF10", (GROUPS["grey"][0], GROUPS["green"][1]))):
        f.rect(at, 474, 18, 18, *rect)
        f.text(at + 25, 488, name, 16)
    f.save()


def packets():
    """Fields of the two packets of wire v11, widths not to scale."""
    f = Figure("adaptive-packets", 1200, 330, "Fields of the two packets of wire v11",
               "The two packets of wire v11, field widths not to scale. *F* frames and *n* table entries of the span, *R* of them with repeats, *U* bits for a compact list of Clients, *m* slots and *o* open receptions of the acknowledged span, *e* echoes for Clients "
               f"after a boot, *L* payload bytes. The bits for repeats, the list and the open ACKs are there only if they are needed. When the global repeats flag is set, each entry has a repeat flag. Only flagged entries carry a distance. With 64 entries without repeats, 16 frames, 64 acknowledged slots and 16 open receptions the Beacon has {span.beacon_bytes(64, 16, 64, 16)} B. DATA with *L* = 32 has "
               f"{beacon.DATA_FIXED + 32} B.")
    rows = (("Beacon, SF9", 62, (("Header", "28 B", 70, "grey"), ("Counts, rules", "46 bits", 108, "control"),
                                 ("Table", "9*n* bits, with repeats 10*n* + 5*R*", 272, "control"), ("Frames", "*n* + *F* bits", 100, "control"), ("List", "0 or *U* bits", 84, "data"), ("ACK bits", "*m* bits", 82, "control"),
                                 ("Open ACKs", "0 or 8*o* + 32 bits", 128, "green"), ("Echoes", "9*e* B", 66, "green"), ("Epoch", "16 B", 58, "grey"), ("Signature", "64 B, ECDSA P-256", 140, "sand"))),
            ("DATA, SF7 to SF10", 202, (("Header", "28 B, with two flag bits", 230, "grey"), ("Boot number", "4 B", 130, "grey"), ("Next sample", "1 B, in frames", 170, "control"),
                                        ("Record", "*L* B, encrypted", 250, "data"), ("Tag", "16 B, AES-CCM", 180, "sand"))))
    for name, y, fields in rows:
        f.text(20, y - 16, name, 18, bold=True)
        x = 20
        for title, size, wide, group in fields:
            f.box(x, y, wide, 74, [title, size], group, 17, bold=True)
            x += wide + 6
    f.save()


def airtime():
    f = Figure("airtime", 700, 430, "Time on air against packet length",
               "Time on air of the scheduled PHY: 125 kHz, CR 4/5, 8 preamble symbols, explicit header, CRC. Marks are DATA "
               "with 32 B payload at each SF. The longest Beacon has 237 B at SF9 and takes 1.168 s.")
    x0, y0, w, h, top = 76, 372, 560, 340, 1.4
    X, Y = lambda b: x0 + b * w / 128, lambda s: y0 - s * h / top
    for v in range(0, 129, 16):
        f.line([(X(v), y0), (X(v), y0 + 5)])
        f.text(X(v), y0 + 23, str(v), 16, anchor="middle")
    for n in range(0, 8):
        f.line([(x0 - 5, Y(n * 0.2)), (x0, Y(n * 0.2))])
        f.text(x0 - 10, Y(n * 0.2) + 5, f"{n * 0.2:.1f}", 16, anchor="end")
        if n:
            f.parts.append(f'<line x1="{x0}" y1="{Y(n * 0.2):.1f}" x2="{x0 + w}" y2="{Y(n * 0.2):.1f}" stroke="#dcdcdc" stroke-width="0.7"/>')
    seconds = lambda size, sf: float(lora_airtime.time_on_air_us(sf, 125, 5, 8, True, True, "auto", size)) / 1e6
    style = {7: ("#1f64b5", ""), 8: ("#b9501c", "8 4"), 9: ("#12784f", "2 3"), 10: ("#111111", "9 3 2 3")}
    for sf, (color, dash) in style.items():
        points = [(X(b + side), Y(seconds(b, sf))) for b in range(1, 129) for side in (-1, 0)]
        d = f' stroke-dasharray="{dash}"' if dash else ""
        f.parts.append(f'<polyline points="{" ".join(f"{x:.1f},{y:.1f}" for x, y in points)}" fill="none" stroke="{color}" stroke-width="1.6"{d}/>')
        f.text(X(128) + 8, Y(seconds(128, sf)) + 6, f"SF{sf}", 17, color, bold=True)
    for size, sf, name in ((81, 7, ""), (81, 8, ""), (81, 9, ""), (81, 10, "DATA, 32 B payload")):
        f.parts.append(f'<circle cx="{X(size):.1f}" cy="{Y(seconds(size, sf)):.1f}" r="4.5" fill="#ffffff" stroke="{INK}" stroke-width="1.3"/>')
        if name:
            f.text(X(size) - 12, Y(seconds(size, sf)) - 8, name, 15, anchor="end", halo=True)
    f.line([(x0, y0 - h - 8), (x0, y0), (x0 + w, y0)], INK, 1.1)
    f.text(x0 + w / 2, y0 + 46, "Packet length *L* (B)", 17, anchor="middle")
    f.text(22, y0 - h / 2, "Time on air *T*_{air} (s)", 17, anchor="middle", rotate=-90)
    f.save()


def results():
    """Age ratio of wire v9 to four designs over the limit, from the archived run."""
    f = Figure("adaptive-results", 1200, 470, "Wire v9 against static TDMA and ALOHA",
               "Age with wire v9 divided by the age with another design, for 16, 64 and 128 Clients and seven airtime limits (MODEL, 40 seeds). "
               "Below 1 the adaptive schedule has the younger data. With a limit of 0.5 % static TDMA is younger, with 64 or 128 Clients and 1 % or more it is older. "
               "Static TDMA and ALOHA have their best setting for each limit and send without acknowledgment.")
    styles = {"calendar": ("circle", "Static TDMA", "#1f64b5", None), "even-calendar": ("circle", "Static TDMA, equal slots", "#1f64b5", "6 4"),
              "aloha": ("triangle", "ALOHA", "#12784f", None), "slotted": ("square", "Slotted ALOHA", "#b9501c", "2 4")}
    panels = [(f"{n} Clients", list(v9_tables.LIMITS.values()), lambda arm, n=n: [f"{n}-{limit}" for limit in v9_tables.LIMITS]) for n in v9_tables.CLIENTS]
    ratio_panels(f, panels, (0.5, 0.6, 0.7, 0.8, 0.9, 1.0, 1.1, 1.2), styles, "calendar", lambda cell, arm: v9_tables.pooled([cell], arm), 340, 372,
                 ((1.15, "other design younger"), (0.55, "adaptive younger")), (110, 257.8, 481.5, 627.5))
    f.save()


def ratio_panels(f, panels, ticks, styles, main, values, wide, base, notes, legend_x):
    """Panels of the age ratio over the limit. A panel is a title, the names of the limits and the cells. `main` has intervals.
    `notes` are texts at a ratio."""
    top, bottom, gap = 74, base, 34
    low, high = ticks[0], ticks[-1]
    y = lambda ratio: bottom - (bottom - top) * (ratio - low) / (high - low)

    def mark(arm, cx, cy):
        shape, _, edge, _ = styles[arm]
        fill = edge if arm == main else PAPER
        if shape == "circle":
            f.parts.append(f'<circle cx="{cx:.1f}" cy="{cy:.1f}" r="5" fill="{fill}" stroke="{edge}" stroke-width="1.6"/>')
            return
        corners = ((0, -6), (6, 5), (-6, 5)) if shape == "triangle" else ((-5, -5), (5, -5), (5, 5), (-5, 5))
        points = " ".join(f"{cx + dx:.1f},{cy + dy:.1f}" for dx, dy in corners)
        f.parts.append(f'<polygon points="{points}" fill="{fill}" stroke="{edge}" stroke-width="1.6"/>')

    for n, (title, limits, cells) in enumerate(panels):
        left = 92 + n * (wide + gap)
        x = lambda i: left + 28 + i * (wide - 56) / (len(limits) - 1)
        f.text(left + wide / 2, top - 14, f"({'abcd'[n]}) {title}", 17, bold=True, anchor="middle")
        for tick in ticks:
            f.parts.append(f'<line x1="{left}" y1="{y(tick):.1f}" x2="{left + wide}" y2="{y(tick):.1f}" stroke="{INK if tick == 1.0 else "#e2e2e2"}" '
                           f'stroke-width="{1.4 if tick == 1.0 else 0.8}"/>')
            if not n:
                f.text(left - 10, y(tick) + 5, f"{tick:.1f}", 15, anchor="end")
        f.line([(left, top), (left, bottom), (left + wide, bottom)])
        for i, name in enumerate(limits):
            f.line([(x(i), bottom), (x(i), bottom + 6)])
            f.text(x(i), bottom + 23, name.replace("No limit", "none").replace(" %", ""), 15, anchor="middle")
        for arm in reversed(styles):
            row = [values(cell, arm) for cell in cells(arm)]
            colour, dash = styles[arm][2:]
            f.line([(x(i), y(v[0])) for i, v in enumerate(row)], colour, 1.8, dash)
            for i, (mean, lower, upper) in enumerate(row):
                if arm == main:
                    f.line([(x(i), y(lower)), (x(i), y(upper))], colour, 1.4)
                mark(arm, x(i), y(mean))
    f.text(92 + (len(panels) * (wide + gap) - gap) / 2, bottom + 50, "Airtime limit, % of each hour. Tested values, not to scale", 16, anchor="middle")
    f.text(30, (top + bottom) / 2, "Age, adaptive / other design", 16, anchor="middle", rotate=-90)
    for ratio, note in notes:
        f.text(102, y(ratio) + 5, note, 14, SOFT)
    # Keep legend swatches on the published grid when label widths change.
    for (arm, (_, name, colour, dash)), at in zip(styles.items(), legend_x, strict=True):
        f.line([(at, 24), (at + 40, 24)], colour, 1.8, dash)
        mark(arm, at + 20, 24)
        f.text(at + 50, 29, name, 16)


def results_v10():
    """Age ratio of wire v10 over the limit, in the plane and by the load, from the archived run of plan 7."""
    values = lambda cell, arm: v10_tables.pooled([cell], arm)
    f = Figure("adaptive-results-v10", 1200, 470, "Wire v10 against tuned static TDMA, ALOHA and ideal carrier sense",
               "Age with wire v10 divided by the age with another design, for 16, 64 and 128 Clients and seven airtime limits (MODEL, plan 7, archived run, 40 seeds). "
               "Below 1 wire v10 has the younger data. Tuned static TDMA is younger with 16 Clients at every limit and with 128 Clients at 0.5 %, and older in the "
               "other cells. Ideal carrier sense is younger nearly everywhere. The baselines have their best setting for each limit.")
    styles = {"dense": ("circle", "Tuned static TDMA", "#1f64b5", None), "sense": ("square", "Ideal carrier sense", "#b9501c", "2 4"),
              "aloha": ("triangle", "ALOHA", "#12784f", None)}
    panels = [(f"{n} Clients", list(v10_tables.LIMITS.values()), lambda arm, n=n: [f"{n}-{limit}" for limit in v10_tables.LIMITS])
              for n in v10_tables.CLIENTS]
    ratio_panels(f, panels, (0.6, 0.7, 0.8, 0.9, 1.0, 1.1, 1.2), styles, "dense", values, 340, 372,
                 ((1.15, "other design younger"), (0.65, "adaptive younger")), (110, 298.2, 504.6))
    f.save()

    f = Figure("adaptive-results-load", 1200, 470, "Wire v10 against tuned static TDMA by the load",
               "Age with wire v10 divided by the age with tuned static TDMA, for 64 and 128 Clients, four airtime limits and four shares of Clients with a "
               "period of 60 s, the others 900 s (MODEL, plan 7, archived run, 40 seeds). Below 1 wire v10 has the younger data. With all 128 Clients at 60 s static TDMA is younger at "
               "every limit, 1.40 to 1.63.")
    limits = ("05", "1", "2", "none")
    styles = {"-all60": ("square", "All at 60 s", "#b9501c", None), "-half60": ("triangle", "Half at 60 s", "#12784f", None),
              "": ("circle", "20 % at 60 s, the plane", "#1f64b5", None), "-all900": ("circle", "None at 60 s", "#666666", "6 4")}
    panels = [(f"{n} Clients", [v10_tables.LIMITS[limit] for limit in limits], lambda load, n=n: [f"{n}-{limit}{load}" for limit in limits]) for n in (64, 128)]
    ratio_panels(f, panels, (0.8, 0.9, 1.0, 1.1, 1.2, 1.3, 1.4, 1.5, 1.6, 1.7), styles, "", lambda cell, _: values(cell, "dense"), 527, 372,
                 ((1.65, "static TDMA younger"), (0.85, "adaptive younger")), (110, 266.2, 430.4, 665.7))
    f.save()


def results_v11():
    """Age ratio of wire v11 in each joint cell of plan 9, from the archived rows."""
    result = v11_unseen_study.summarize(plan9_record.records(plan9_record.read_rows(plan9_record.ROWS)))
    entries = {(e["subset"], e["baseline"]): e for e in result["comparisons"] if e["depth"] == 8 and e["metric"] == "age"}
    cells = sorted(v11_unseen_study.JOINT, key=lambda c: (v11_unseen_study.CELLS[c]["ppm"] >= 10000, entries[c, "dense"]["estimate"]))
    below = sum(v11_unseen_study.CELLS[c]["ppm"] < 10000 for c in cells)
    f = Figure("adaptive-results-v11", 1200, 470, "Wire v11 against tuned static TDMA and wire v10 in unseen networks",
               "Age with wire v11 divided by the age with another design in the 20 networks of plan 9 with joint disturbances (MODEL, eight records, geometric mean over 24 seeds). "
               "Bars are 95 % intervals, adjusted for 867 comparisons. The scale is logarithmic. In each part the networks are in the order of the ratio to tuned static TDMA. "
               "Above 1 wire v11 has the older data.")
    left, right, top, bottom = 92, 1180, 60, 372
    y = lambda ratio: bottom - (bottom - top) * math.log(ratio / 0.1) / math.log(11 / 0.1)
    x = lambda i: left + 34 + i * (right - left - 68) / (len(cells) - 1)
    for tick in (0.1, 0.2, 0.5, 1, 2, 5, 10):
        f.parts.append(f'<line x1="{left}" y1="{y(tick):.1f}" x2="{right}" y2="{y(tick):.1f}" stroke="{INK if tick == 1 else "#e2e2e2"}" stroke-width="{1.4 if tick == 1 else 0.8}"/>')
        f.text(left - 10, y(tick) + 5, f"{tick:g}", 15, anchor="end")
    f.line([(left, top), (left, bottom), (right, bottom)])
    middle = (x(below - 1) + x(below)) / 2
    f.parts.append(f'<line x1="{middle:.1f}" y1="{top}" x2="{middle:.1f}" y2="{bottom + 28}" stroke="{RULE}" stroke-width="1" stroke-dasharray="4 3"/>')
    for i, cell in enumerate(cells):
        f.text(x(i), bottom + 23, cell, 15, anchor="middle")
        for arm, colour, shift in (("dense", "#1f64b5", -6), ("v10", "#b9501c", 6)):
            entry, at = entries[cell, arm], x(i) + shift
            low, high = entry["interval"]
            assert 0.1 <= low and high <= 11
            f.line([(at, y(low)), (at, y(high))], colour, 1.4)
            if arm == "dense":
                f.parts.append(f'<circle cx="{at:.1f}" cy="{y(entry["estimate"]):.1f}" r="5" fill="{colour}" stroke="{colour}" stroke-width="1.6"/>')
            else:
                f.parts.append(f'<rect x="{at - 4.5:.1f}" y="{y(entry["estimate"]) - 4.5:.1f}" width="9" height="9" fill="{PAPER}" stroke="{colour}" stroke-width="1.6"/>')
    for a, b, name in ((0, below - 1, "Gateway limit below 1 %"), (below, len(cells) - 1, "Gateway limit of 1 % or more")):
        f.text((x(a) + x(b)) / 2, bottom + 50, name, 16, anchor="middle")
    f.text(30, (top + bottom) / 2, "Age, wire v11 / other design", 16, anchor="middle", rotate=-90)
    f.parts.append('<circle cx="120" cy="24" r="5" fill="#1f64b5" stroke="#1f64b5" stroke-width="1.6"/>')
    f.text(134, 29, "Tuned static TDMA", 16)
    f.parts.append(f'<rect x="275.5" y="19.5" width="9" height="9" fill="{PAPER}" stroke="#b9501c" stroke-width="1.6"/>')
    f.text(294, 29, "Wire v10", 16)
    f.save()


def memory():
    log = (ROOT / MEMORY_LOG).read_text(encoding="utf-8")
    sizes = {name: int(size) for name, size in re.findall(
        r"^(RAM|Flash):.*\(used (\d+) bytes from", log, re.M
    )}
    commit = re.search(r"^Commit ([0-9a-f]{7})", log)[1]
    budget = json.loads((ROOT / "tools/ci/size_budget.json").read_text(encoding="utf-8"))
    with (ROOT / "partitions.csv").open(encoding="utf-8") as file:
        table = [[c.strip() for c in row] for row in csv.reader(line for line in file if not line.startswith("#"))]
    parts = {row[0]: (int(row[3], 16), int(row[4], 16)) for row in table}
    kib = lambda n: f"{n / 1024:.2f}".rstrip("0").rstrip(".") + " KiB"
    byte_label = lambda size: f"{size:,} B".replace(",", "\u2009")

    f = Figure("firmware-memory", 1200, 432, "Memory of the default wire v11 image",
               f"Build at {commit}. Static RAM is {sizes['RAM']:,} bytes and flash usage is {sizes['Flash']:,} bytes. "
               "The bars show each use against its CI budget. Flash partitions are not to scale. "
               "Runtime heap and stack usage are NOT MEASURED.")
    f.text(20, 29, f"(a) Size against CI budgets, default build at {commit}", 18, bold=True)
    x0, wide = 20, 1160
    for index, (label, key) in enumerate((("Static RAM", "RAM"), ("Flash", "Flash"))):
        used, limit = sizes[key], budget[key.lower()]["max_bytes"]
        y = 62 + index * 88
        f.text(x0, y, f"{label}: {byte_label(used)} used, {byte_label(limit - used)} below the CI limit", 17)
        f.rect(x0, y + 12, wide, 30, PAPER, RULE, 1.0)
        f.rect(x0, y + 12, wide * used / limit, 30, *GROUPS["control"], 1.0)
        f.text(x0 + wide, y + 61, byte_label(limit), 15, anchor="end")

    f.text(20, 241, "(b) Flash partitions", 18, bold=True)
    names = (("Bootloader", "partition table", None, "grey", 128), ("nvs", "Arduino core", "nvs", "grey", 92), ("otadata", "", "otadata", "grey", 76),
             ("app0", f"firmware, {byte_label(sizes['Flash'])} used", "app0", "sand", 236), ("app1", "second slot, unused", "app1", "free", 180),
             ("alora_nvs", "role, keys, session", "alora_nvs", "green", 164), ("alora_fifo", "8 records, 64 sectors", "alora_fifo", "green", 188),
             ("coredump", "disabled", "coredump", "grey", 96))
    x = x0
    for name, second, key, group, wide in names:
        lines = [name] + ([second] if second else [])
        f.box(x, 257, wide, 70, lines, group, 16, bold=True)
        start, size = parts[key] if key else (0, parts["nvs"][0])
        f.text(x + 2, 347, f"0x{start:06X}", 13, SOFT)
        f.text(x + wide / 2, 369, kib(size), 15, anchor="middle")
        x += wide
    f.text(20, 399, "FIFO write: a new snapshot of all pending records goes to the next 4 KiB sector and becomes valid with its last word, the commit mark.", 16)
    f.text(20, 423, "A power cut before that word leaves the older snapshot in force. The sectors are used in turn, which spreads the wear.", 16)
    f.save()


def main():
    for draw in (architecture, slots, frame, packets, airtime, results, results_v10, results_v11, memory):
        draw()


if __name__ == "__main__":
    main()
