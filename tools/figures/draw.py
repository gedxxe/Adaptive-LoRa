# SPDX-License-Identifier: GPL-3.0-only
"""Draw the SVG figures of README.md, SCHEDULED_LINK.md and CONFIGURATION.md.

    python -m tools.figures.draw           writes the SVG files
    python -m tools.figures.draw --check   stops when a file differs from its drawing

Times come from tools/model_multiclient.py and tools/lora_airtime.py. The memory sizes
come from the linker output of the default build, named at MEMORY below.
"""
import csv
import gzip
import math
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import lora_airtime  # noqa: E402
import model_beacon_frame as beacon  # noqa: E402
import model_multiclient as model  # noqa: E402

from .ieee import GROUPS, INK, ROOT, PAPER, RULE, SOFT, Figure, width  # noqa: E402

# Default image heltec_wifi_lora_32_V3_secure at commit a59b59b, firmware 0.3.0-alpha.1.
# Sections: xtensa-esp32s3-elf-size -A firmware.elf. Members of the runtime object:
# xtensa-esp32s3-elf-gdb -batch -ex "ptype /o '(anonymous namespace)::runtime'" firmware.elf.
# Flash use: logs/build/iteration-088-build.log. Static RAM is 58,624 B in both builds.
MEMORY = {
    "sram": 512 * 1024, "icache": 16 * 1024, "dcache": 32 * 1024,
    "iram": 64000, "iram_sram0": 16384, "data": 14776, "bss": 43848,
    "runtime": 37248,
    "members": (("Radio link: roster, histories, ADR", 15824), ("Serial log queue, 16 lines", 10296),
                ("Gateway record filter", 3112), ("Security records", 2716), ("Airtime accountant, radio driver", 2376),
                ("Client queue and flash store", 752 + 604), ("Radio and display drivers", 552 + 400)),
}
RESULTS = "logs/test/iteration-089-wire-v8-runs.csv.gz"
FRAME_GROUP = (7, 7, 8)                                  # Wire v7.
V8_GROUP = (7,) * 11 + (8,) * 9 + (9,) * 5 + (10,) * 3  # Wire v8, the SF shares of the study.


def architecture():
    f = Figure("adaptive-architecture", 1200, 430, "One Gateway radio serves up to 128 Clients on one LoRa channel",
               "Structure of the network. One Gateway with one half-duplex radio schedules up to 128 registered Clients, at most "
               "32 in one 15 s frame. The network has two packet types. Every packet is authenticated, and DATA is encrypted.")
    f.zone(20, 14, 440, 402, "Gateway: ESP32-S3, one SX1262")
    left = (("Slot schedule", "Adaptive or Rotation Mode"), ("Data rate rule", "SF7 to SF10 for each Client"),
            ("Airtime account", "spaces the Beacons"), ("Record sink", "accepts and stores records"))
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
    f.arrow([(436, 160), (760, 160)], "Beacon: slots, SF, ACK bits", at=(598, 130))
    f.text(598, 150, "signed with ECDSA P-256, SF9", 14, SOFT, anchor="middle")
    f.arrow([(760, 240), (436, 240)], "DATA: record, time of the next one", at=(598, 210))
    f.text(598, 230, "AES-128-CCM, SF7 to SF10", 14, SOFT, anchor="middle")
    f.text(598, 300, "One packet is on air at a time.", 16, anchor="middle")
    f.save()


def slots():
    """Four frames of a small example: who gets a slot, from the rules of demand_schedule.h."""
    f = Figure("adaptive-slots", 1200, 424, "Who gets a slot in the two modes",
               "Example with eight Clients and four slots in a frame, not a run. A dot marks a frame before which a new sample became ready. "
               "Filled slots carry DATA, white slots stay empty. Clients 1 and 5 report in every second frame, the others seldom. Client 7 "
               "has no power. (a) Rotation Mode follows the registry. (b) Adaptive Mode gives the first slots to "
               "announced samples and the free slots to the Clients that have waited longest.")
    x0, wide = 176, 200
    ready = {0: (1, 5), 1: (3,), 2: (1, 5, 8), 3: (2,), 4: (1, 5)}
    f.text(20, 58, "New sample", 17)
    for n in range(5):
        f.text(x0 + n * wide + 90, 26, "Frame *k*" + (f" + {n}" if n else ""), 17, anchor="middle")
        for m, client in enumerate(ready[n]):
            cx = x0 + n * wide + 40 + m * 48
            f.parts.append(f'<circle cx="{cx}" cy="52" r="5" fill="{INK}"/>')
            f.text(cx + 9, 58, str(client), 17)

    def row(y, name, frames):
        f.text(20, y + 50, name, 17, bold=True)
        waiting = set()
        for n, members in enumerate(frames):
            waiting |= set(ready[n])
            x = x0 + n * wide
            f.rect(x, y, 184, 84, "none", RULE, 1.0, "3 3")
            for m, client in enumerate(members):
                used = client in waiting
                f.box(x + 8 + m * 43, y + 12, 39, 60, [str(client)], "data" if used else "free", 19)
                waiting.discard(client)
        return waiting

    row(84, "(a) Rotation", ((1, 2, 3, 4), (5, 6, 7, 8), (1, 2, 3, 4), (5, 6, 7, 8), (1, 2, 3, 4)))
    left = row(190, "(b) Adaptive", ((1, 5, 2, 4), (3, 6, 7, 8), (1, 5, 8, 4), (2, 3, 6, 7), (1, 5, 4, 8)))
    assert not left
    f.line([(x0, 306), (x0 + 5 * wide - 16, 306)], INK, 1.2, arrow=True)
    f.text(x0, 332, "Time, 15 s for each frame", 17)
    for n, (group, name) in enumerate((("data", "slot with DATA"), ("free", "empty slot"))):
        fill, edge = GROUPS[group]
        f.rect(x0 + n * 200, 352, 26, 26, fill, edge, 1.1)
        f.text(x0 + 34 + n * 200, 371, name, 17)
    f.save()


def frame():
    """The calendars of wire v7 and v8 on one time axis, from the terms of the equations and to scale."""
    x0, scale = 142, 1040 / 16.2
    X = lambda v: x0 + v * scale
    air = lambda size, sf: model.airtime_us(size, model.Phy(sf=sf)) / 1e6
    n = len(FRAME_GROUP)
    old, t = [], 0.0

    def put(lane, group, name, length, hatch=False, gap=0.0):
        nonlocal t
        old.append((lane, group, name, t, length, hatch))
        t += length + gap

    put(0, "control", "Beacon", air(113 + 3 * n, 9), gap=0.34)
    for i in range(n):
        put(1, "green", "", air(69, 9), gap=0.16)
    t += 0.16
    put(0, "control", "Grant", air(93 + 18 * n, 9), gap=0.34)
    for a in range(4):
        for sf in FRAME_GROUP:
            put(1, "data", "", air(48 + 32, sf), a > 0, 0.16)
        t += 0.16
        put(0, "control", "ACK", air(95 + 4 * n, 9), gap=0.58)
    t += 2 * 0.24 + model.TAIL_US / 1e6
    budget = model.secure_budget(list(FRAME_GROUP))
    assert abs(t - budget["reserved_us"] / 1e6) < 0.0015, (t, budget["reserved_us"])

    sfs = sorted(V8_GROUP)
    v8, m = [], len(sfs)
    t = beacon.LAUNCH_US / 1e6
    head = beacon.beacon_us(m, m) / 1e6
    v8.append((0, "control", "Beacon *k*", t, head, False))
    t += head + beacon.VERIFY_US / 1e6
    first = {}
    for sf in sfs:
        first.setdefault(sf, t)
        length = beacon.data_us(32, sf) / 1e6
        v8.append((1, "data", "", t, length, False))
        t += length + beacon.SLOT_GUARD_US / 1e6
        last = t
    t += (beacon.TAIL_US + beacon.PREPARE_US) / 1e6
    assert abs(t - beacon.calendar_us(32, sfs) / 1e6) < 1e-6 and t <= 15
    v8.append((0, "control", "", 15 + beacon.LAUNCH_US / 1e6, head, False))

    count = {sf: sfs.count(sf) for sf in first}
    f = Figure("adaptive-frame", 1200, 520, "Calendar of one 15 s frame in wire v7 and wire v8, to scale",
               f"Calendar of one frame with 32 B payload, to scale. (a) The earlier wire v7 with three Clients at SF7, SF7 and SF8. Each frame has a Request, "
               f"a Grant and four ACK packets, and hatched slots are used only for lost DATA. (b) Wire v8 with {m} Clients. The Beacon names the slots and the "
               f"SF, and carries one ACK bit for each slot of the frame before. A lost record gets a slot in a later frame.")

    def lanes(y, letter, title, events):
        f.text(20, y + 4, letter, 18, bold=True)
        f.text(52, y + 4, title, 18, bold=True)
        for dy, name in ((78, "Gateway TX"), (142, "Client TX")):
            f.text(20, y + dy - 12, name, 17)
            f.line([(x0, y + dy), (X(16.2), y + dy)], RULE, 0.8)
        for lane, group, name, start, length, hatch in events:
            fill, edge = GROUPS[group]
            top = y + (38, 102)[lane]
            f.rect(X(start), top, length * scale, 40, "#ffffff" if hatch else fill, edge, 1.0, hatch="used1" if hatch else None)
            if name:
                f.text(X(start + length / 2), top - 7, name, 16, anchor="middle")

    lanes(26, "(a)", "Wire v7: 3 Clients in a frame", old)
    client = [e for e in old if e[0] == 1]
    for i, name in enumerate(("Requests", "DATA", "Retry 1", "Retry 2", "Retry 3")):
        part = client[i * n:(i + 1) * n]
        f.text(X((part[0][3] + part[-1][3] + part[-1][4]) / 2), 188, name, 16, anchor="middle")
    lanes(232, "(b)", f"Wire v8: {m} Clients in a frame", v8)
    f.text(X(15.4), 263, "Beacon *k* + 1", 16, anchor="middle")
    ends = list(first.values())[1:] + [last]
    for (sf, a), b in zip(first.items(), ends):
        b -= beacon.SLOT_GUARD_US / 1e6
        f.line([(X(a), 382), (X(a), 390), (X(b), 390), (X(b), 382)], SOFT, 0.9)
        f.text(X((a + b) / 2), 408, f"{count[sf]} × SF{sf}", 16, anchor="middle")
    f.arrow([(X(ends[-1]) + 4, 354), (X(15.5), 354), (X(15.5), 314)])
    f.text(X(15.5) + 6, 344, "ACK", 16)
    f.line([(X(0), 436), (X(16.2), 436)], INK, 1.0)
    for v in range(0, 17):
        f.line([(X(v), 436), (X(v), 442 if v % 5 else 446)], INK, 1.0)
        if not v % 5:
            f.text(X(v), 464, f"{v}", 16, anchor="middle")
    f.text(X(12.5), 464, "Time (s)", 16, anchor="middle")
    f.line([(X(15), 270), (X(15), 436)], RULE, 0.9, "4 3")
    f.save()


def packets():
    """Fields of the two packets of wire v8, widths not to scale."""
    n = len(V8_GROUP)
    f = Figure("adaptive-packets", 1200, 330, "Fields of the two packets of wire v8",
               f"The two packets of wire v8, field widths not to scale. *n* slots of this frame, *m* slots of the acknowledged frame, *e* echoes for Clients "
               f"after a boot, *L* payload bytes. With *n* = *m* = {n} and *e* = 0 the Beacon has {beacon.beacon_bytes(n, n)} B, and DATA with *L* = 32 has "
               f"{beacon.DATA_FIXED + 32} B.")
    rows = (("Beacon, SF9", 62, (("Header", "28 B", 110, "grey"), ("Session", "16 B", 100, "grey"), ("Period, *n*, *m*", "and ACK frame, 7 B", 170, "control"),
                                 ("Slot table", "2*n* B: Client, SF, limit", 230, "control"), ("ACK bits", "⌈*m*/8⌉ B", 110, "control"),
                                 ("Tag echoes", "9*e* B", 120, "green"), ("Signature", "64 B, ECDSA P-256", 180, "sand"))),
            ("DATA, SF7 to SF10", 202, (("Header", "28 B, with confirmation bit", 260, "grey"), ("Boot number", "4 B", 130, "grey"), ("Next sample", "1 B, in frames", 170, "control"),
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
               "with 32 B payload at each SF. The signed Beacon with 28 slots has 175 B at SF9 and takes 0.902 s.")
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
    for size, sf, name in ((81, 7, "DATA"), (81, 8, "DATA"), (81, 9, "DATA"), (81, 10, "DATA")):
        f.parts.append(f'<circle cx="{X(size):.1f}" cy="{Y(seconds(size, sf)):.1f}" r="4.5" fill="#ffffff" stroke="{INK}" stroke-width="1.3"/>')
        f.text(X(size) + 2, Y(seconds(size, sf)) + 22, name, 15, anchor="middle", halo=True)
    f.line([(x0, y0 - h - 8), (x0, y0), (x0 + w, y0)], INK, 1.1)
    f.text(x0 + w / 2, y0 + 46, "Packet length *L* (B)", 17, anchor="middle")
    f.text(22, y0 - h / 2, "Time on air *T*_{air} (s)", 17, anchor="middle", rotate=-90)
    f.save()


def results():
    """Mean age of four designs in the planned study, from the archived runs."""
    sums = {}
    with gzip.open(ROOT / RESULTS, "rt", encoding="ascii", newline="") as file:
        for row in csv.DictReader(file):
            total = sums.setdefault((row["cell"], row["arm"]), [0.0, 0])
            total[0] += float(row["age/T"])
            total[1] += 1
    mean = lambda cell, arm: sums[cell, arm][0] / sums[cell, arm][1]
    f = Figure("adaptive-results", 1200, 500, "Mean age of the data in the planned study",
               "Mean normalized age in 15 of the 26 scenarios (MODEL, 40 seeds, logarithmic scale, lower is better). The dashed line is the floor "
               "of 0.5 for periodic reports. Fixed TDMA knows the best SF of each link at the start and sends without acknowledgment.")
    left, top, bottom, low, high = 96, 56, 420, 0.4, 100.0
    y = lambda age: bottom - (bottom - top) * math.log(age / low) / math.log(high / low)
    group, step = 220, 60
    f.line([(left, y(0.5)), (1190, y(0.5))], SOFT, 1.0, "5 4")
    for tick in (0.5, 1, 2, 5, 10, 20, 50, 100):
        f.line([(left - 6, y(tick)), (left, y(tick))])
        if tick != 0.5:
            f.parts.append(f'<line x1="{left}" y1="{y(tick):.1f}" x2="1190" y2="{y(tick):.1f}" stroke="#e2e2e2" stroke-width="0.8"/>')
        f.text(left - 10, y(tick) + 5, f"{tick:g}", 16, anchor="end")
    f.text(24, (top + bottom) / 2, "Mean age (reporting periods)", 17, anchor="middle", rotate=-90)
    f.line([(left, top), (left, bottom), (1190, bottom)])

    def mark(kind, cx, cy):
        fill, edge = {"adaptive": ("#1f64b5", "#1f64b5"), "fixed-tdma": (PAPER, INK), "aloha": ("#cdeedd", "#12784f"),
                      "v7-rotation": ("#fcdfd0", "#b9501c")}[kind]
        style = f'fill="{fill}" stroke="{edge}" stroke-width="1.4"'
        if kind == "adaptive":
            f.parts.append(f'<circle cx="{cx:.1f}" cy="{cy:.1f}" r="7" {style}/>')
            return
        corners = {"fixed-tdma": ((0, -8), (8, 0), (0, 8), (-8, 0)), "aloha": ((0, -8), (8, 6), (-8, 6)),
                   "v7-rotation": ((-6.5, -6.5), (6.5, -6.5), (6.5, 6.5), (-6.5, 6.5))}[kind]
        points = " ".join(f"{cx + dx:.1f},{cy + dy:.1f}" for dx, dy in corners)
        f.parts.append(f'<polygon points="{points}" {style}/>')

    kinds = (("on", "All Clients on"), ("half", "On and off"), ("weak", "Weak links"), ("duty-on", "1 %, all on"), ("duty", "1 %, on and off"))
    for g, (kind, name) in enumerate(kinds):
        middle = left + group * (g + 0.5)
        f.text(middle, bottom + 56, name, 17, bold=True, anchor="middle")
        if g:
            f.line([(left + group * g, top), (left + group * g, bottom)], RULE, 0.8, "2 4")
        for n, clients in enumerate((16, 64, 128)):
            cx = middle + (n - 1) * step
            f.text(cx, bottom + 26, f"{clients}", 16, anchor="middle")
            for arm in ("v7-rotation", "aloha", "fixed-tdma", "adaptive"):
                mark(arm, cx + {"fixed-tdma": -9, "adaptive": 9}.get(arm, 0), y(mean(f"{clients}-{kind}", arm)))
    f.text(left - 10, bottom + 26, "Clients", 16, anchor="end")
    x = left + 20
    for arm, name in (("adaptive", "Adaptive Mode, wire v8"), ("fixed-tdma", "Fixed TDMA"), ("aloha", "ALOHA"), ("v7-rotation", "Earlier format, Rotation Mode")):
        mark(arm, x, 24)
        f.text(x + 16, 30, name, 17)
        x += 60 + width(name, 17)
    f.save()


def memory():
    m = MEMORY
    heap = m["sram"] - m["icache"] - m["dcache"] - m["iram"] - m["data"] - m["bss"]
    assert heap == 352512 and sum(size for _, size in m["members"]) < m["runtime"]
    with (ROOT / "partitions.csv").open(encoding="utf-8") as file:
        table = [[c.strip() for c in row] for row in csv.reader(line for line in file if not line.startswith("#"))]
    parts = {row[0]: (int(row[3], 16), int(row[4], 16)) for row in table}
    kib = lambda n: f"{n / 1024:.2f}".rstrip("0").rstrip(".") + " KiB"

    f = Figure("firmware-memory", 1200, 640, "Memory of the firmware image",
               "Memory of the default image, firmware 0.3.0-alpha.1. (a) Internal SRAM, 512 KiB, to scale. (b) Static data, to scale. Parts 1 to 8 are "
               "the runtime object of 37\u2009248 B, which holds every buffer of the application. (c) Flash, 8 MiB, not to scale. Sizes in (a) and (b) come from the linker. "
               "How much of the heap region is used at run time is NOT MEASURED.")
    f.text(20, 26, "(a) Internal SRAM", 18, bold=True)
    x0, w = 20, 1160
    blocks = (("Instruction", "cache", m["icache"], "grey", None), ("Code in IRAM", None, m["iram"], "sand", None),
              ("Static data", None, m["data"] + m["bss"], "control", None),
              ("Heap region", "task stacks, drivers, NVS and Mbed TLS while a signature is made or checked", heap, "free", "unk"),
              ("Data", "cache", m["dcache"], "grey", None))
    x = x0
    spans = {}
    for name, second, size, group, hatch in blocks:
        wide = size * w / m["sram"]
        fill, edge = GROUPS[group]
        f.rect(x, 40, wide, 74, fill, edge, 1.1, hatch=hatch)
        spans[name] = (x, x + wide)
        lines = [name] + ([second] if second else [])
        if name == "Instruction":
            f.text(x, 136, "I-cache, 16 KiB", 15)
        elif name == "Data":
            f.text(x + wide, 136, "D-cache, 32 KiB", 15, anchor="end")
        else:
            for n, line in enumerate(lines):
                f.text(x + wide / 2, (72 if len(lines) > 1 else 66) + n * 20 - (6 if len(lines) > 1 else 0), line, 16 if n == 0 else 15,
                       INK if n == 0 else SOFT, bold=n == 0, anchor="middle", halo=bool(hatch))
            f.text(x + wide / 2, 106, kib(size), 15, anchor="middle", halo=bool(hatch))
        x += wide
    # (b) opens the static data of (a).
    a, b = spans["Static data"]
    f.parts.append(f'<path d="M{a:.1f} 114 L20 214 M{b:.1f} 114 L1180 214" fill="none" stroke="{RULE}" stroke-width="0.9" stroke-dasharray="4 3"/>')
    f.text(600, 176, f"(b) Static data, {kib(m['data'] + m['bss'])}", 18, bold=True, anchor="middle")
    static = m["data"] + m["bss"]
    rest = static - m["runtime"]
    other = m["runtime"] - sum(size for _, size in m["members"])
    rows = [(name, size, "control") for name, size in m["members"]] + [("Configuration, console, health", other, "control"), ("SDK and libraries", rest, "grey")]
    x = x0
    for n, (name, size, group) in enumerate(rows):
        wide = size * w / static
        fill, edge = GROUPS[group]
        f.rect(x, 214, wide, 58, fill, edge, 1.1)
        f.text(x + wide / 2, 249, f"{n + 1}", 17, anchor="middle")
        x += wide
    for n, (name, size, _) in enumerate(rows):
        f.text(20 + (n % 3) * 400, 300 + (n // 3) * 24, f"{n + 1}  {name}: " + f"{size:,} B".replace(",", "\u2009"), 16)
    # (c) flash
    f.text(20, 402, "(c) Flash", 18, bold=True)
    names = (("Bootloader", "partition table", None, "grey", 128), ("nvs", "Arduino core", "nvs", "grey", 92), ("otadata", "", "otadata", "grey", 76),
             ("app0", "firmware, 472 532 B used", "app0", "sand", 236), ("app1", "second slot, unused", "app1", "free", 180),
             ("alora_nvs", "role, keys, session", "alora_nvs", "green", 164), ("alora_fifo", "8 records, 64 sectors", "alora_fifo", "green", 188),
             ("coredump", "disabled", "coredump", "grey", 96))
    x = x0
    for name, second, key, group, wide in names:
        lines = [name] + ([second] if second else [])
        f.box(x, 418, wide, 70, lines, group, 16, bold=True)
        start, size = parts[key] if key else (0, parts["nvs"][0])
        f.text(x + 2, 508, f"0x{start:06X}", 13, SOFT)
        f.text(x + wide / 2, 530, kib(size), 15, anchor="middle")
        x += wide
    f.text(20, 566, "FIFO write: a new snapshot of all pending records goes to the next 4 KiB sector and becomes valid with its last word, the commit mark.", 16)
    f.text(20, 590, "A power cut before that word leaves the older snapshot in force. The sectors are used in turn, which spreads the wear.", 16)
    f.save()


def main():
    for draw in (architecture, slots, frame, packets, airtime, results, memory):
        draw()


if __name__ == "__main__":
    main()
