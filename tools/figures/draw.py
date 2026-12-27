# SPDX-License-Identifier: GPL-3.0-only
"""Draw the SVG figures of README.md, SCHEDULED_LINK.md and CONFIGURATION.md.

    python -m tools.figures.draw           writes the SVG files
    python -m tools.figures.draw --check   stops when a file differs from its drawing

Times come from tools/model_multiclient.py and tools/lora_airtime.py. The memory sizes
come from the linker output of the default build, named at MEMORY below.
"""
import csv
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import lora_airtime  # noqa: E402
import model_multiclient as model  # noqa: E402

from .ieee import GROUPS, INK, ROOT, RULE, SOFT, Figure  # noqa: E402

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
FRAME_GROUP = (7, 7, 8)


def architecture():
    f = Figure("adaptive-architecture", 1200, 430, "Gateway and Clients share one LoRa channel",
               "Structure of the network. One Gateway with one half-duplex radio polls up to 128 registered Clients, at most "
               "eight in one 15 s frame. Every packet is authenticated. DATA is encrypted.")
    f.zone(20, 14, 440, 402, "Gateway: ESP32-S3, one SX1262")
    left = (("Selector", "Rotation or Freshness Mode"), ("DATA SF rule", "SF7 to SF10 for each Client"),
            ("Airtime accountant", "duty cycle and dwell time"), ("Record sink", "accepts and answers each record"))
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
        f.box(960, y, 196, 88, ["Store and forward", "8 records in flash"], "green", bold=True)
        f.arrow([(960, y + 44), (912, y + 44)])
    f.text(848, 288, "· · ·", 20, SOFT, anchor="middle")
    f.arrow([(436, 176), (760, 176)], "Beacon, Grant, ACK bitmap", at=(598, 150))
    f.text(598, 168, "signed with ECDSA P-256, SF9", 14, SOFT, anchor="middle")
    f.arrow([(760, 226), (436, 226)], "Request", at=(598, 202))
    f.text(598, 219, "HMAC-SHA-256, SF9 or SF10", 14, SOFT, anchor="middle")
    f.arrow([(760, 276), (436, 276)], "DATA", at=(598, 251))
    f.text(598, 268, "AES-128-CCM, SF7 to SF10", 14, SOFT, anchor="middle")
    f.text(598, 318, "One packet is on air at a time.", 16, anchor="middle")
    f.save()


def rotation():
    groups = model.rotation_groups(8, [7] * 8)
    sizes = [len(g) if hasattr(g, "__len__") else g for g in groups]
    assert sizes == [3, 3, 2], sizes
    f = Figure("rotation", 1200, 372, "Two ways to choose the group of a frame",
               "Choice of the group for eight Clients at SF7 with 32 B payload, where three Clients fit one frame. (a) Rotation Mode takes the "
               "next Clients of the registry. (b) Freshness Mode takes the largest sort keys *κ*_{i}. The row is an example and not a run: "
               "Clients 2 and 5 report often. A Client that waited *R* = max(2, 2*W*) sent frames goes first.")
    x0, wide = 190, 196
    rows = (("(a) Rotation Mode", "control", ((1, 2, 3), (4, 5, 6), (7, 8), (1, 2, 3), (4, 5, 6))),
            ("(b) Freshness Mode", "data", ((1, 2, 5), (2, 3, 5), (4, 5, 6), (2, 7, 8), (1, 2, 5))))
    for n in range(5):
        f.text(x0 + n * wide + 90, 34, "Frame *k*" + (f" + {n}" if n else ""), 17, anchor="middle")
    for r, (name, group, frames) in enumerate(rows):
        y = 52 + r * 132
        f.text(20, y + 52, name, 18, bold=True)
        for n, members in enumerate(frames):
            x = x0 + n * wide
            f.rect(x, y, 180, 92, "none", RULE, 1.0, "3 3")
            for m, client in enumerate(members):
                f.box(x + 9 + m * 55, y + 14, 50, 64, [f"{client}"], group, 20)
    f.line([(x0, 316), (x0 + 5 * wide - 16, 316)], INK, 1.2, arrow=True)
    f.text(x0, 344, "Time, 15 s for each frame", 17)
    f.text(x0 + 5 * wide - 16, 344, "Sweep *W* = 3 frames = 45 s in (a)", 17, anchor="end")
    f.save()


def frame():
    """The nominal slots and the reservation of one frame, from the terms of the equations and to scale."""
    ms = lambda us: us / 1e6
    n = len(FRAME_GROUP)
    air = lambda size, sf: ms(model.airtime_us(size, model.Phy(sf=sf)))
    guard, sign, req, after, before = 0.16, 0.24, 0.34, 0.58, 0.16
    beacon, grant, ack, request = air(113 + 3 * n, 9), air(93 + 18 * n, 9), air(95 + 4 * n, 9), air(69, 9)
    data = [air(48 + 32, sf) for sf in FRAME_GROUP]
    events, marks, t = [], [], 0.0

    def put(lane, group, name, length, hatch=False):
        nonlocal t
        events.append((lane, group, name, t, length, hatch))
        t += length

    put(0, "control", "Beacon", beacon)
    t += req
    marks.append(("Requests", t))
    for i in range(n):
        put(1, "green", f"{i + 1}", request)
        t += guard
    marks.append(("", t))
    t += guard
    put(0, "control", "Grant", grant)
    t += req
    for a in range(4):
        marks.append((("DATA", "Retry 1", "Retry 2", "Retry 3")[a], t))
        for i, length in enumerate(data):
            put(1, "data", f"{i + 1}", length, a > 0)
            t += guard
        marks.append(("", t))
        t += before
        put(0, "control", "ACK", ack)
        t += after
    # Requests and DATA follow the actual end of the Beacon and the Grant (kAfterControlUs). The
    # reservation also holds the latest completion of these two packets (kSignedDelayUs).
    t += 2 * sign + model.TAIL_US / 1e6
    budget = model.secure_budget(list(FRAME_GROUP))
    assert abs(t - ms(budget["reserved_us"])) < 0.0015, (t, budget["reserved_us"])

    packets = ms(budget["reserved_us"] - budget["guards_processing_tail_us"])
    f = Figure("adaptive-frame", 1200, 438, "Calendar of one 15 s frame, to scale",
               f"Calendar of one frame for three Clients at SF7, SF7 and SF8 with 32 B payload, to scale. (a) Nominal times on the single radio. "
               f"Hatched slots are used only for DATA that did not arrive. (b) Share of each term in the reservation of {t:.3f} s. "
               f"The packets take {packets:.3f} s with all retries. Guards, signing, verification and the tail take {t - packets:.3f} s.")
    x0, scale = 142, 1030 / 15
    X = lambda v: x0 + v * scale
    f.text(20, 30, "(a)", 18, bold=True)
    for y, name in ((112, "Gateway TX"), (190, "Client TX")):
        f.text(20, y - 14, name, 17)
        f.line([(x0, y), (X(15), y)], RULE, 0.8)
    for lane, group, name, start, length, hatch in events:
        y = (68, 146)[lane]
        fill, edge = GROUPS[group]
        f.rect(X(start), y, length * scale, 44, "#ffffff" if hatch else fill, edge, 1.1, hatch="used1" if hatch else None)
        if lane == 0:
            f.text(X(start + length / 2), y - 8, name, 16, anchor="middle")
        elif group == "green":
            f.text(X(start + length / 2), y + 28, name, 16, anchor="middle")
    for (name, a), (_, b) in zip(marks[::2], marks[1::2]):
        f.line([(X(a), 198), (X(a), 206), (X(b - guard), 206), (X(b - guard), 198)], SOFT, 0.9)
        f.text(X((a + b - guard) / 2), 224, name, 16, anchor="middle")
    f.line([(X(0), 246), (X(15), 246)], INK, 1.0)
    for v in range(0, 16, 1):
        f.line([(X(v), 246), (X(v), 252 if v % 5 else 256)], INK, 1.0)
        if not v % 5:
            f.text(X(v), 274, f"{v}", 16, anchor="middle")
    f.text(X(12.5), 274, "Time (s)", 16, anchor="middle")
    f.text(20, 318, "(b)", 18, bold=True)
    parts = (("Signed control", "control", budget["gateway_control_tx_us"], None), ("Requests", "green", budget["request_tx_us"], None),
             ("DATA", "data", budget["primary_data_tx_us"], None), ("Retries", "data", budget["retry_data_tx_us"], "used1"),
             ("Guards, signing, verification, tail", "grey", budget["guards_processing_tail_us"], None),
             ("Free", "free", 15_000_000 - budget["reserved_us"], None))
    at = 0.0
    for name, group, us, hatch in parts:
        fill, edge = GROUPS[group]
        length = us / 1e6
        f.rect(X(at), 330, length * scale, 40, "#ffffff" if hatch else fill, edge, 1.1, hatch=hatch)
        f.text(X(at + length / 2), 320, name, 16, anchor="middle")
        f.text(X(at + length / 2), 392, f"{length:.3f} s", 16, anchor="middle")
        at += length
    f.text(20, 356, "Reservation", 17)
    f.save()


def airtime():
    f = Figure("airtime", 700, 430, "Time on air against packet length",
               "Time on air of the scheduled PHY: 125 kHz, CR 4/5, 8 preamble symbols, explicit header, CRC. Marks are the packets of a frame "
               "with three Clients and 32 B payload. The Grant has 147 B and is not shown.")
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
    for size, sf, name in ((69, 9, "Request"), (80, 7, "DATA"), (107, 9, "ACK"), (122, 9, "Beacon")):
        f.parts.append(f'<circle cx="{X(size):.1f}" cy="{Y(seconds(size, sf)):.1f}" r="4.5" fill="#ffffff" stroke="{INK}" stroke-width="1.3"/>')
        f.text(X(size) + 2, Y(seconds(size, sf)) + 22, name, 15, anchor="middle", halo=True)
    f.line([(x0, y0 - h - 8), (x0, y0), (x0 + w, y0)], INK, 1.1)
    f.text(x0 + w / 2, y0 + 46, "Packet length *L* (B)", 17, anchor="middle")
    f.text(22, y0 - h / 2, "Time on air *T*_{air} (s)", 17, anchor="middle", rotate=-90)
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
    for draw in (architecture, rotation, frame, airtime, memory):
        draw()


if __name__ == "__main__":
    main()
