# SPDX-License-Identifier: GPL-3.0-only
"""Budget one wire-v7 superframe by term and the rotation sweep for a registry.

Analytical model of the published equations in docs/en/SCHEDULED_LINK.md. The
native tests compare the same reservation with the firmware's reservationUs().
No measured timing or loss enters these numbers.
"""
import argparse
from dataclasses import dataclass
from fractions import Fraction
import json
from pathlib import Path

HEADER = 28
CAP = 96              # Inner frame limit before the security envelope.
MAX_GROUP = 8         # Grant, bitmap and retry masks are one byte.
FRAME_US = 15_000_000
TAIL_US = 300_000
TEST_PAYLOAD = 32
RETRY_ROUNDS = 3
# Wire v7, schedule revision 2: timing terms in microseconds.
SECURE = {
    "guard": 160_000,           # delta: Request and DATA slot guard
    "after_control": 340_000,   # delta_request and delta_first
    "after_feedback": 580_000,  # delta_after and delta_close
    "before_feedback": 160_000,  # delta_before and delta_last
    "signed": 240_000,          # delta_signed
}


def _ceil(value):
    return -(-value.numerator // value.denominator)


@dataclass(frozen=True)
class Phy:
    """BW125, CR4/5, preamble 8, explicit header and CRC, as in include/radio_config.h."""
    sf: int = 7
    bandwidth_hz: int = 125_000
    coding_rate_denominator: int = 5
    preamble_symbols: int = 8

    def __post_init__(self):
        if type(self.sf) is not int or not 7 <= self.sf <= 12:
            raise ValueError("SF must be an integer in 7..12")

    @property
    def symbol_us(self):
        return Fraction((1 << self.sf) * 1_000_000, self.bandwidth_hz)

    @property
    def ldro(self):
        return self.symbol_us >= 16_000


def airtime_us(packet_bytes, phy):
    """Time on air of a complete PHY payload, rounded up to a whole microsecond."""
    if type(packet_bytes) is not int or not 0 <= packet_bytes <= 255:
        raise ValueError("packet bytes must be an integer in 0..255")
    numerator = 8 * packet_bytes - 4 * phy.sf + 28 + 16
    denominator = 4 * (phy.sf - 2 * phy.ldro)
    payload = 8 + max(_ceil(Fraction(numerator, denominator)), 0) * phy.coding_rate_denominator
    return _ceil((phy.preamble_symbols + Fraction(17, 4) + payload) * phy.symbol_us)


CONTROL_PHY = Phy(sf=9)


def secure_budget(profiles, size=TEST_PAYLOAD):
    """Reserve one v7 frame for granted Clients at the listed DATA SFs."""
    count = len(profiles)
    if not 1 <= count <= MAX_GROUP or not 0 <= size <= CAP - HEADER - 4:
        raise ValueError("expected 1-8 Clients and 0-64 payload bytes")
    t = SECURE
    beacon = airtime_us(113 + 3 * count, CONTROL_PHY)
    request = airtime_us(69, CONTROL_PHY)
    grant = airtime_us(93 + 18 * count, CONTROL_PHY)
    bitmap = airtime_us(95 + 4 * count, CONTROL_PHY)
    requests = t["after_control"] + count * (request + t["guard"]) + t["guard"]
    bitmaps = ((RETRY_ROUNDS + 1) * bitmap + t["after_control"] +
               RETRY_ROUNDS * (t["before_feedback"] + t["after_feedback"]) +
               t["before_feedback"] + t["after_feedback"])
    control = beacon + requests + grant + bitmaps + 2 * t["signed"]
    air = [airtime_us(48 + size, Phy(sf=sf)) for sf in profiles]
    slots = [value + t["guard"] for value in air]
    retry = sorted(slots, reverse=True)[:min(count, 4)]
    reserved = control + sum(slots) + RETRY_ROUNDS * sum(retry) + TAIL_US
    parts = {
        "gateway_control_tx_us": beacon + grant + (RETRY_ROUNDS + 1) * bitmap,
        "request_tx_us": count * request,
        "primary_data_tx_us": sum(air),
        "retry_data_tx_us": RETRY_ROUNDS * sum(sorted(air, reverse=True)[:min(count, 4)]),
    }
    parts["guards_processing_tail_us"] = reserved - sum(parts.values())
    return {"clients": count, "payload_ceiling_bytes": size, "reserved_us": reserved,
            "headroom_us": FRAME_US - reserved, **parts}


def rotation_sweep_s(registered, profiles, size=TEST_PAYLOAD):
    """Greedy groups in registry order, as Rotation::select forms them."""
    frames, position = 0, 0
    while position < registered:
        group = []
        while (position < registered and len(group) < MAX_GROUP and
               secure_budget(group + [profiles[position]], size)["headroom_us"] >= 0):
            group.append(profiles[position])
            position += 1
        if not group:
            raise ValueError("one registry position does not fit a frame")
        frames += 1
    return frames * FRAME_US // 1_000_000


def secure_report():
    """Per-term frame budget and the sweep table quoted in the protocol pages."""
    rows = []
    for sf in range(7, 11):
        count = max(n for n in range(1, MAX_GROUP + 1) if secure_budget([sf] * n)["headroom_us"] >= 0)
        rows.append({"sf": sf, **secure_budget([sf] * count)})
    sweeps = {}
    for registered in (1, 4, 8, 16, 32, 63, 64, 70, 84, 96, 128):
        mixed = [7 + i % 4 for i in range(registered)]
        sweeps[registered] = [rotation_sweep_s(registered, [sf] * registered) for sf in range(7, 11)]
        sweeps[registered].append(rotation_sweep_s(registered, mixed))
    return {"evidence": "analytical v7 reservation; not measured", "budget": rows, "sweep_s": sweeps}


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--out", type=Path, help="write the report as JSON")
    args = parser.parse_args()
    details = secure_report()
    if args.out:
        args.out.write_text(json.dumps(details, indent=2) + "\n", encoding="utf-8", newline="\n")
    print("sf clients reserved_us gateway_control_tx_us request_tx_us primary_data_tx_us "
          "retry_data_tx_us guards_processing_tail_us")
    for row in details["budget"]:
        print(*(row[key] for key in ("sf", "clients", "reserved_us", "gateway_control_tx_us", "request_tx_us",
                                     "primary_data_tx_us", "retry_data_tx_us", "guards_processing_tail_us")))
    print("registered sweep_s_sf7 sf8 sf9 sf10 mixed")
    for registered, sweeps in details["sweep_s"].items():
        print(registered, *sweeps)


if __name__ == "__main__":
    main()
