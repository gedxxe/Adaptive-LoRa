# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Budget one wire-v7 superframe by term and the rotation sweep for a registry.

Analytical model of the published equations in docs/en/SCHEDULED_LINK.md. The
native tests compare the same reservation with the firmware's reservationUs().
No measured timing or loss enters these numbers.
"""
import argparse
from collections.abc import Sequence
from dataclasses import dataclass
from fractions import Fraction
import json
import math
from pathlib import Path

HEADER = 28
CAP = 96              # Inner frame limit before the security envelope.
MAX_GROUP = 8         # Grant, bitmap and retry masks are one byte.
MAX_REGISTERED = 128
MIN_DEPLOYMENT_SF = 7
MAX_DEPLOYMENT_SF = 10
FRAME_US = 15_000_000
TX_HEADROOM_US = 2_000_000
AIRTIME_BUCKETS = 64
TAIL_US = 300_000
TEST_PAYLOAD = 32
RETRY_ROUNDS = 3
# Wire v7 timing terms in microseconds.
SECURE = {
    "guard": 160_000,           # delta: Request and DATA slot guard
    "after_control": 340_000,   # delta_request and delta_first
    "after_feedback": 580_000,  # delta_after and delta_close
    "before_feedback": 160_000,  # delta_before and delta_last
    "signed": 240_000,          # delta_signed
}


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
    payload = 8 + max(math.ceil(Fraction(numerator, denominator)), 0) * phy.coding_rate_denominator
    return math.ceil((phy.preamble_symbols + Fraction(17, 4) + payload) * phy.symbol_us)


CONTROL_PHY = Phy(sf=9)
REQUEST_BYTES = 69


def request_phy(sf):
    """A Client sends its Request at its DATA SF when that exceeds the control SF (ADR-070)."""
    return Phy(sf=max(CONTROL_PHY.sf, sf))


def secure_budget(profiles, size=TEST_PAYLOAD):
    """Reserve one v7 frame for granted Clients at the listed DATA SFs."""
    count = len(profiles)
    if not 1 <= count <= MAX_GROUP or type(size) is not int or not 0 <= size <= CAP - HEADER - 4:
        raise ValueError("expected 1-8 Clients and 0-64 payload bytes")
    t = SECURE
    beacon = airtime_us(113 + 3 * count, CONTROL_PHY)
    request = [airtime_us(REQUEST_BYTES, request_phy(sf)) for sf in profiles]
    grant = airtime_us(93 + 18 * count, CONTROL_PHY)
    bitmap = airtime_us(95 + 4 * count, CONTROL_PHY)
    requests = t["after_control"] + sum(value + t["guard"] for value in request) + t["guard"]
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
        "request_tx_us": sum(request),
        "primary_data_tx_us": sum(air),
        "retry_data_tx_us": RETRY_ROUNDS * sum(sorted(air, reverse=True)[:min(count, 4)]),
    }
    parts["guards_processing_tail_us"] = reserved - sum(parts.values())
    return {"clients": count, "payload_ceiling_bytes": size, "reserved_us": reserved,
            "headroom_us": FRAME_US - reserved, **parts}


def rotation_sweep_s(registered, profiles, size=TEST_PAYLOAD):
    """Greedy groups in registry order, as Rotation::select forms them."""
    return len(rotation_groups(registered, profiles, size)) * FRAME_US // 1_000_000


def rotation_groups(registered, profiles, size=TEST_PAYLOAD):
    """The groups Rotation::select forms in one sweep, as lists of DATA SFs."""
    if type(registered) is not int or registered < 1 or registered != len(profiles):
        raise ValueError("registered count must match the nonempty SF list")
    groups, position = [], 0
    while position < registered:
        group = []
        while (position < registered and len(group) < MAX_GROUP and
               secure_budget(group + [profiles[position]], size)["headroom_us"] >= 0):
            group.append(profiles[position])
            position += 1
        if not group:
            raise ValueError("one registry position does not fit a frame")
        groups.append(group)
    return groups


def gateway_frame_tx_us(count, bitmaps=RETRY_ROUNDS + 1, signature_bytes=64):
    """Beacon, Grant and bitmaps of one frame (multiclient::gatewayFrameTxUs)."""
    trim = 64 - signature_bytes
    return (airtime_us(113 + 3 * count - trim, CONTROL_PHY) + airtime_us(93 + 18 * count - trim, CONTROL_PHY) +
            bitmaps * airtime_us(95 + 4 * count - trim, CONTROL_PHY))


def client_frame_tx_us(size, attempts=RETRY_ROUNDS + 1, max_sf=10):
    """Request and every DATA attempt at the highest DATA SF (multiclient::clientFrameTxUs)."""
    return airtime_us(REQUEST_BYTES, request_phy(max_sf)) + attempts * airtime_us(48 + size, Phy(sf=max_sf))


def validate_registered(registered):
    if type(registered) is not int or not 1 <= registered <= MAX_REGISTERED:
        raise ValueError(f"registered Clients must be an integer in 1..{MAX_REGISTERED}")


def rolling_retention_us(window):
    return ((window + AIRTIME_BUCKETS - 1) // AIRTIME_BUCKETS) * (AIRTIME_BUCKETS + 1)


def rolling_frame_spacing_us(rules, frame_tx_us, role, profile):
    spacing = 0
    for rule in rules:
        if rule is None:
            continue
        window, limit = rule
        frames = (limit - TX_HEADROOM_US) // frame_tx_us
        if frames < 1:
            raise ValueError(f"infeasible: one {role} frame and watchdog headroom exceed the budget under {profile}")
        span = rolling_retention_us(window) + FRAME_US
        spacing_us = 1 + (span - 1) // frames
        spacing = max(spacing, (1 + (spacing_us - 1) // FRAME_US) * FRAME_US)
    return spacing


def regulatory_capacity(profile, registered, profiles, size=TEST_PAYLOAD, max_service_s=None,
                        bitmaps=RETRY_ROUNDS + 1, signature_bytes=64):
    """Sweep and service interval of a registry under a regional profile.

    Compare nominal load with a uniform cadence that leaves room for one
    watchdog reservation and the last rolling bucket. The cadence assumes
    nominal packet charges and no added faults. It gives no delivery SLA.
    """
    validate_registered(registered)
    if (not isinstance(profiles, Sequence) or len(profiles) != registered
            or any(type(sf) is not int or not MIN_DEPLOYMENT_SF <= sf <= MAX_DEPLOYMENT_SF for sf in profiles)):
        raise ValueError("deployment requires one integer DATA SF in 7..10 per registered Client")
    if type(size) is not int or not 1 <= size <= CAP - HEADER - 4:
        raise ValueError("deployment payload must be an integer in 1..64 bytes")
    if max_service_s is not None and (type(max_service_s) not in (int, float) or max_service_s <= 0
                                      or (type(max_service_s) is float and not math.isfinite(max_service_s))):
        raise ValueError("maximum service interval must be finite and positive")
    if (type(bitmaps) is not int or not 1 <= bitmaps <= RETRY_ROUNDS + 1
            or type(signature_bytes) is not int or not 1 <= signature_bytes <= 64):
        raise ValueError("analytical bitmap count or signature length is out of bounds")
    if __package__:
        from . import regional_profiles
    else:
        import regional_profiles
    if not isinstance(profile, str) or profile not in regional_profiles.PROFILES:
        raise ValueError(f"infeasible: unknown regional profile {profile}")
    entry = regional_profiles.PROFILES[profile]
    # The profile-level checks need no site values: test the band centre at the lowest power.
    centre = sum(entry["band_khz"]) // 2
    reason = regional_profiles.check(profile, entry["revision"], centre, regional_profiles.MIN_TX_POWER_DBM,
                                     0, 0, True, True)
    if reason:
        raise ValueError(f"infeasible: the firmware refuses {profile} on this board ({reason})")
    gateway_rules = regional_profiles.access_rules(profile, True)
    client_rules = regional_profiles.access_rules(profile, False)
    groups = rotation_groups(registered, profiles, size)
    frame_tx = [gateway_frame_tx_us(len(group), bitmaps, signature_bytes) for group in groups]
    # Both schedulers pack against the full wire-v7 calendar. SF7 DATA
    # and SF9 Requests leave room for the largest reachable roster.
    fastest = min(MAX_GROUP, registered)
    largest_group = rotation_groups(fastest, [MIN_DEPLOYMENT_SF] * fastest, size)[0]
    worst_gateway = gateway_frame_tx_us(len(largest_group), bitmaps, signature_bytes)
    worst_client = client_frame_tx_us(size, bitmaps)
    gateway_spacing = rolling_frame_spacing_us(gateway_rules, worst_gateway, "Gateway", profile)
    client_spacing = rolling_frame_spacing_us(client_rules, worst_client, "Client", profile)
    calendar_s = len(groups) * FRAME_US / 1e6
    gateway_tx = sum(frame_tx)
    duty = gateway_rules[0]
    nominal_s = calendar_s
    boot_wait_s = max((rolling_retention_us(rule[0]) for rule in (*gateway_rules, *client_rules)
                       if rule is not None), default=0) / 1e6
    if duty is not None:
        nominal_s = max(calendar_s, gateway_tx * duty[0] / duty[1] / 1e6)
    if client_rules[0] is not None:
        window, limit = client_rules[0]
        nominal_s = max(nominal_s, window / (limit // worst_client) / 1e6)
    sweep_s = max(calendar_s, len(groups) * gateway_spacing / 1e6, client_spacing / 1e6)
    if max_service_s is not None and sweep_s > max_service_s:
        raise ValueError(f"infeasible: {registered} Clients need a {sweep_s:.0f} s service interval under "
                         f"{profile}, above the required {max_service_s} s")
    return {"profile": profile, "registered": registered, "payload_bytes": size, "frames_per_sweep": len(groups),
            "gateway_tx_per_sweep_us": gateway_tx, "gateway_tx_per_client_us": gateway_tx / registered,
            "calendar_sweep_s": calendar_s, "nominal_service_interval_s": nominal_s,
            "service_interval_s": sweep_s, "boot_wait_s": boot_wait_s,
            "worst_gateway_frame_tx_us": worst_gateway, "worst_client_frame_tx_us": worst_client,
            "gateway_frame_interval_s": gateway_spacing / 1e6,
            "client_limited_interval_s": client_spacing / 1e6, "duty_limited": sweep_s > calendar_s}


def regulatory_report():
    """Capacity and service interval per profile, registry size, payload and SF mix."""
    rows = []
    for profile in ("US_FCC_15_249", "ID_920_923"):
        for size in (16, 32, 64):
            for registered in (1, 8, 32, 128):
                for mix_name, mix in (("SF7", [7] * registered), ("SF10", [10] * registered),
                                      ("SF7-SF10", [7 + i % 4 for i in range(registered)])):
                    rows.append({"sf_mix": mix_name, **regulatory_capacity(profile, registered, mix, size)})
    options = []
    base = dict(profile="ID_920_923", registered=128, profiles=[7] * 128, size=32)
    for name, change in (("current: 4 signed bitmaps, 64 B signatures", {}),
                         ("2 retry rounds: 3 bitmaps", {"bitmaps": 3}),
                         ("1 retry round: 2 bitmaps", {"bitmaps": 2}),
                         ("hypothetical 32 B signature", {"signature_bytes": 32})):
        result = regulatory_capacity(**base, **change)
        options.append({"option": name, **result})
    for size in (16, 32, 64):
        result = regulatory_capacity("ID_920_923", 128, [7] * 128, size)
        samples = size // 16
        options.append({"option": f"grouping: {samples} x 16 B samples per {size} B payload", **result,
                        "service_interval_per_16B_sample_s": result["service_interval_s"] / samples})
    return {"evidence": "analytical model of the access rules; airtime from the PHY equations; not measured",
            "rows": rows, "options": options}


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
    parser.add_argument("--regulatory", action="store_true", help="print the per-profile capacity tables instead")
    parser.add_argument("--profile", help="check one deployment: regional profile name")
    parser.add_argument("--registered", type=int, default=8)
    parser.add_argument("--payload-bytes", type=int, default=TEST_PAYLOAD)
    parser.add_argument("--sf", type=int, default=7, help="DATA SF of every Client")
    parser.add_argument("--max-service-s", type=float,
                        help="reject a longer recurring planning interval, excluding the boot hold")
    args = parser.parse_args()
    if args.profile:
        try:
            validate_registered(args.registered)
            result = regulatory_capacity(args.profile, args.registered, [args.sf] * args.registered,
                                         args.payload_bytes, args.max_service_s)
        except ValueError as error:
            parser.exit(1, f"Deployment rejected: {error}\n")
        print(json.dumps(result, indent=2))
        return
    if args.regulatory:
        report = regulatory_report()
        if args.out:
            args.out.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8", newline="\n")
        print("profile payload_bytes registered sf_mix frames_per_sweep gateway_tx_per_sweep_s calendar_sweep_s "
              "nominal_service_interval_s service_interval_s duty_limited")
        for row in report["rows"]:
            print(row["profile"], row["payload_bytes"], row["registered"], row["sf_mix"], row["frames_per_sweep"],
                  f"{row['gateway_tx_per_sweep_us'] / 1e6:.3f}", f"{row['calendar_sweep_s']:.0f}",
                  f"{row['nominal_service_interval_s']:.0f}", f"{row['service_interval_s']:.0f}",
                  int(row["duty_limited"]))
        print("option worst_gateway_frame_tx_s service_interval_s interval_per_16B_sample_s")
        for row in report["options"]:
            per_sample = row.get("service_interval_per_16B_sample_s", row["service_interval_s"] * 16 / 32)
            print(f"{row['option']}: {row['worst_gateway_frame_tx_us'] / 1e6:.3f} {row['service_interval_s']:.0f} "
                  f"{per_sample:.0f}")
        return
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
