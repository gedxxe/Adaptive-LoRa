# SPDX-License-Identifier: GPL-3.0-only
"""Draw the project illustrations of docs/references/README.md.

They explain an idea of a paper beside the design of this project. They copy no figure
and no result of a paper. FIGURE_SOURCE_REGISTER.md names the source of each one.
"""
import math

import lora_airtime

from .ieee import GROUPS, INK, ROOT, RULE, SOFT, Figure

FOLDER = ROOT / "docs/references/figures"


def slots(f, x, y, height, guard, packets, group, end):
    """Row of slots, each a packet between two guards. Stops before end. Returns the last x."""
    for packet, label in packets:
        if x + packet + 2 * guard > end:
            break
        f.rect(x, y, guard, height, GROUPS["sand"][0], GROUPS["sand"][1], 0.9, hatch="h45")
        f.box(x + guard, y, packet, height, label, group, 15)
        f.rect(x + guard + packet, y, guard, height, GROUPS["sand"][0], GROUPS["sand"][1], 0.9, hatch="h45")
        x += packet + 2 * guard
    return x


def tsvp_superframe():
    f = Figure("tsvp-superframe-redrawn", 1200, 400, "Slots for payload ranges and slots for exact lengths",
               "Slot length and payload, drawn for this project after R1, Figs. 1 and 2. (a) TS-VP-LoRa has one superframe for each "
               "payload range and SF, and they run in parallel; three of four ranges are shown. (b) Adaptive-LoRa has one radio, so the slots follow each other, and "
               "each has the length of its own packet. Packet widths follow the airtime at SF7 and 125 kHz; guards are not to scale.",
               FOLDER / "tsvp")
    air = {n: lora_airtime.time_on_air_us(7, 125, 5, 8, True, True, "auto", n) / 1000 for n in (16, 32, 48, 64, 96, 128, 192)}
    scale, x0, end = 0.8, 250, 1170
    f.text(20, 34, "(a) TS-VP-LoRa, a Gateway with several receive paths", 18, bold=True)
    for row, size in enumerate((64, 128, 192)):
        y = 50 + row * 52
        f.text(20, y + 26, f"Range {row + 1} of 4, up to {size} B", 16)
        f.box(x0, y, 62, 40, "Beacon", "control", 15)
        last = slots(f, x0 + 70, y, 40, 9, [(air[size] * scale, f"{size} B")] * 12, "data", end)
        f.rect(last, y, end - last, 40, "none", RULE, 0.9, "3 3")
        if end - last > 70:
            f.text((last + end) / 2, y + 26, "gap", 15, SOFT, anchor="middle")
    f.text(20, 236, "(b) Adaptive-LoRa, one radio for all", 18, bold=True)
    f.text(20, 278, "Granted slots in series", 16)
    f.box(x0, 252, 62, 40, "Beacon", "control", 15)
    last = slots(f, x0 + 70, 252, 40, 9, [(air[n] * scale, f"{n} B") for n in (32, 96, 16, 48)], "data", end)
    f.box(last + 8, 252, 50, 40, "ACK", "green", 15)
    f.line([(x0, 316), (end, 316)], INK, 1.2, arrow=True)
    f.text(x0, 340, "Time", 16)
    x = 560
    for group, label, hatch in (("data", "packet", None), ("sand", "guard", "h45")):
        f.rect(x, 352, 26, 18, *GROUPS[group], 0.9, hatch=hatch)
        f.text(x + 34, 366, label, 16)
        x += 120
    f.save()


def tsvp_beacon():
    f = Figure("tsvp-beacon-redrawn", 1200, 306, "Fields of two beacons",
               "Beacon contents, drawn for this project after R1, Fig. 3. (a) The 6 B beacon of TS-VP-LoRa. A node finds its slot "
               "from the assigned index and the slot length of its payload range. (b) The beacon of Adaptive-LoRa for *n* Clients of "
               "the group. The signed Grant of the same frame then gives each Client its slot. Widths are not to scale.",
               FOLDER / "tsvp")
    rows = ((34, "(a) TS-VP-LoRa, 48 bit",
             (("Packet type", "3 bit", 130, "control"), ("Network ID", "3 bit", 130, "control"), ("Superframe ID", "32 bit", 300, "control"),
              ("Payload ranges", "3 bit", 170, "data"), ("Channels", "3 bit", 130, "grey"), ("Payload length", "4 bit", 170, "data"))),
            (174, "(b) Adaptive-LoRa, 113 + 3*n* bytes",
             (("Frame header", "28 B", 190, "control"), ("Boot epoch", "16 B", 170, "control"), ("Group fields", "5 B", 150, "control"),
              ("Group members", "3 B for each of *n*", 240, "data"), ("P-256 signature", "64 B", 280, "green"))))
    for y, title, fields in rows:
        f.text(20, y, title, 18, bold=True)
        x = 60
        for name, size, wide, group in fields:
            f.box(x, y + 16, wide, 74, [name, size], group, 17, bold=True)
            x += wide
    f.save()


def blind_adr_frame():
    f = Figure("blind-adr-frame-redrawn", 1200, 366, "Random slots and granted slots",
               "Access after a beacon, drawn for this project after R2, Figs. 3 and 4. (a) In Blind ADR each device picks its SF and "
               "then a random slot, so two devices can meet in one slot (hatched) and collide. The paper has six parallel subframes, SF7 to SF12; three "
               "are shown. (b) In Adaptive-LoRa the Gateway grants the SF and the slot. The letters are example devices.",
               FOLDER / "blind-adr")
    x0, end = 210, 1170
    f.text(20, 34, "(a) Blind ADR", 18, bold=True)
    f.box(x0 - 74, 50, 68, 148, "Beacon", "control", 16)
    taken = {0: {1: "A", 4: "B, C", 7: "D"}, 1: {2: "E"}, 2: {0: "F"}}
    for row, (sf, count) in enumerate((("SF7", 10), ("SF8", 6), ("SF9", 3))):
        y, wide = 50 + row * 52, (end - x0) / count
        f.text(20, y + 28, sf, 17)
        for n in range(count):
            who = taken[row].get(n)
            f.box(x0 + n * wide, y, wide, 44, who or "", ("sand" if who and "," in who else "data") if who else None, 16,
                  hatch="h45" if who and "," in who else None)
    f.text(20, 238, "(b) Adaptive-LoRa", 18, bold=True)
    f.box(x0 - 74, 254, 68, 44, "Beacon", "control", 16)
    f.box(x0, 254, 116, 44, "Requests", "data", 16)
    f.box(x0 + 122, 254, 80, 44, "Grant", "control", 16)
    x = x0 + 208
    for label, wide in (("A, SF7", 130), ("E, SF8", 220), ("D, SF7", 130)):
        f.box(x, 254, wide, 44, label, "data", 16)
        x += wide + 6
    f.box(x, 254, 72, 44, "ACK", "green", 16)
    f.line([(x0 - 74, 320), (end, 320)], INK, 1.2, arrow=True)
    f.text(x0 - 74, 345, "Time", 16)
    f.save()


def compare(name, folder, title, caption, rows):
    """Two chains of steps, one above the other."""
    f = Figure(name, 1200, 306, title, caption, folder)
    for y, heading, steps in rows:
        f.text(20, y, heading, 18, bold=True)
        gap = 44
        wide = (1160 - gap * (len(steps) - 1)) / len(steps)
        for n, (group, *lines) in enumerate(steps):
            x = 20 + n * (wide + gap)
            f.box(x, y + 16, wide, 78, lines, group, 17, bold=True)
            if n:
                f.arrow([(x - gap, y + 55), (x - 3, y + 55)])
    f.save()


def blind_adr_sf():
    compare("blind-adr-sf-selection-redrawn", FOLDER / "blind-adr", "Who chooses the spreading factor",
            "Choice of the SF, drawn for this project after R2, Figs. 5 and 6. (a) In Blind ADR the device chooses alone, from a table "
            "of RSSI intervals. (b) In Adaptive-LoRa the Gateway chooses between SF7 and SF10 from the SNR and the losses of the uplink. "
            "A lower SF is a trial first. No threshold of the paper is used.",
            ((34, "(a) Blind ADR, choice in the device",
              (("control", "Beacon", "device measures RSSI"), ("data", "RSSI table", "interval gives the SF"),
               ("data", "Uplink", "random slot at this SF"))),
             (174, "(b) Adaptive-LoRa, choice in the Gateway",
              (("data", "Uplink", "Gateway measures SNR"), ("control", "Link evidence", "margin and losses"),
               ("control", "Grant", "SF for the next DATA"), ("green", "DATA received", "a trial becomes final")))))


def ats_frame():
    compare("ats-frame-allocation-redrawn", FOLDER / "ats-lora", "Frame size from the position and from the request",
            "Frame budget, drawn for this project after R4, Section III and Fig. 6. (a) ATS-LoRa derives the SF, the channel and the slot "
            "from the coordinates of a node. (b) Adaptive-LoRa uses no position. It adds the exact slot times of the requests and admits "
            "a group only when the sum fits the frame of 15 s.",
            ((34, "(a) ATS-LoRa, from the position",
              (("data", "Coordinates", "node and Gateway"), ("data", "Corona", "distance gives the SF"),
               ("control", "Channel and slot", "part of the corona"), ("green", "Frame size", "demand and airtime"))),
             (174, "(b) Adaptive-LoRa, from the request",
              (("data", "Request", "length of the payload"), ("control", "Slot time", "packet and guards"),
               ("control", "Sum of the group", "with control and retries"), ("green", "Fixed frame", "at most 15 s"))))
            )


def ats_corona():
    f = Figure("ats-corona-redrawn", 1200, 430, "Three ways to divide one corona",
               "Division of one corona *C*_{i} into four parts, one for each channel, drawn for this project after R4, Figs. 1 to 4. "
               "*R*_{i−1} and *R*_{i} are the radii of the corona and all its nodes use one SF. Adaptive-LoRa does not use this geometry.",
               FOLDER / "ats-lora")
    inner, outer, parts = 62.0, 158.0, 4
    fills = [GROUPS[g][0] for g in ("control", "data", "green", "sand")]
    equal_step = [inner + (outer - inner) * n / parts for n in range(parts + 1)]
    equal_area = [math.sqrt(inner ** 2 + (outer ** 2 - inner ** 2) * n / parts) for n in range(parts + 1)]
    areas = [b * b - a * a for a, b in zip(equal_area, equal_area[1:])]
    assert max(areas) - min(areas) < 1e-6
    cy = 178
    for column, (title, formula, radii) in enumerate((
            ("(a) Equal width, ERBC", "*r*_{j} = *R*_{i−1} + *j* (*R*_{i} − *R*_{i−1}) / *K*", equal_step),
            ("(b) Equal area, EABC", "*r*_{j}^{2} = *R*_{i−1}^{2} + *j* (*R*_{i}^{2} − *R*_{i−1}^{2}) / *K*", equal_area),
            ("(c) Equal angle, EABS", "*θ* = 2π / *K*", None))):
        cx = 210 + column * 390
        if radii:
            for n in range(parts, 0, -1):
                f.parts.append(f'<circle cx="{cx}" cy="{cy}" r="{radii[n]:.1f}" fill="{fills[n - 1]}" stroke="{INK}" stroke-width="1"/>')
        else:
            for n in range(parts):
                a, b = 2 * math.pi * n / parts, 2 * math.pi * (n + 1) / parts
                f.parts.append(f'<path d="M{cx} {cy} L{cx + outer * math.cos(a):.1f} {cy - outer * math.sin(a):.1f} '
                               f'A{outer} {outer} 0 0 0 {cx + outer * math.cos(b):.1f} {cy - outer * math.sin(b):.1f} Z" '
                               f'fill="{fills[n]}" stroke="{INK}" stroke-width="1"/>')
        f.parts.append(f'<circle cx="{cx}" cy="{cy}" r="{inner}" fill="#ffffff" stroke="{INK}" stroke-width="1"/>')
        for radius, angle, name in ((inner, 200, "*R*_{i−1}"), (outer, 325, "*R*_{i}")):
            x, y = cx + radius * math.cos(math.radians(angle)), cy - radius * math.sin(math.radians(angle))
            f.arrow([(cx, cy), (x, y)])
            if radius == inner:
                f.text(cx - 32, cy - 2, name, 16, anchor="middle", halo=True)
            else:
                f.text(cx + 92, cy + 50, name, 16, anchor="middle", halo=True)
        f.parts.append(f'<circle cx="{cx}" cy="{cy}" r="4.5" fill="{INK}"/>')
        f.text(cx, 368, title, 18, bold=True, anchor="middle")
        f.text(cx, 400, formula, 18, anchor="middle")
    f.save()


ALL = (tsvp_superframe, tsvp_beacon, blind_adr_frame, blind_adr_sf, ats_corona, ats_frame)
