# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Evaluate one capture_bench run and its capture_join CSV, offline."""
import argparse
from collections import Counter, defaultdict, deque
import csv
from dataclasses import dataclass
from decimal import Decimal, DecimalException
from functools import lru_cache
import hashlib
import json
from pathlib import Path
import re

try:
    from .capture_join import COLUMNS, SPAN_OPEN_BASE, MixedWireVersions, capture_wire, fields, join, listening_spans, log_lines, rescue_frame, span_gateway_events, span_open_slot_logged
    from .capture_join import INCOMPLETE_STATES, incomplete_logs, journal_prefix, span_client_event_rows
    from . import model_span_frame as span
    from .model_beacon_frame import FRAME_US as PERIOD_US, LAUNCH_US as FRAME_LAUNCH_US, RETUNE_US
    from .model_beacon_frame import MAX_ECHOES, MAX_SLOTS, PACKET_LIMIT, beacon_bytes, beacon_us
    from .regional_profiles import NO_DUTY_LIMIT, PROFILES, access_rules, check as check_rf, eirp_ddbm
except ImportError:  # Direct script entry point.
    from capture_join import COLUMNS, SPAN_OPEN_BASE, MixedWireVersions, capture_wire, fields, join, listening_spans, log_lines, rescue_frame, span_gateway_events, span_open_slot_logged
    from capture_join import INCOMPLETE_STATES, incomplete_logs, journal_prefix, span_client_event_rows
    import model_span_frame as span
    from model_beacon_frame import FRAME_US as PERIOD_US, LAUNCH_US as FRAME_LAUNCH_US, RETUNE_US
    from model_beacon_frame import MAX_ECHOES, MAX_SLOTS, PACKET_LIMIT, beacon_bytes, beacon_us
    from regional_profiles import NO_DUTY_LIMIT, PROFILES, access_rules, check as check_rf, eirp_ddbm

QUEUE_DEPTH = 8  # kPayloadQueueDepth, records that a Client keeps over a reset
LINK_LOST_BEACONS = 3  # kLinkLostBeacons
RECOVERY_TURNS = 8  # EXPERIMENT_PROCEDURES.md P5
LAUNCH_US = {f"V{wire}_{kind}_TX": FRAME_LAUNCH_US for wire in (8, 9, 10, 11) for kind in ("BEACON", "DATA")}
RECEIVE_LATE_US = 80_000  # Launch window and receive time stamp, for the end of a packet.
TIMING_FAILURES = {"security_launch_late", "radio_launch_late", "completion_missing_or_late"}
TX_COLUMNS = ("stream", "tx_index", "event", "frame_id", "sequence", "slot_us", "edge_us", "end_us")
RF_ENVELOPE_COLUMNS = ("rf_start_us", "rf_end_us")
TIMEBASE_COLUMNS = ("stream", "start_marker_us", "end_marker_us")
INSTRUMENT_COLUMNS = ("stream", "supply_v_min", "supply_capacity_ma", "idle_ma", "tx_ma",
                      "requested_dbm", "conducted_dbm_max", "antenna_gain_dbi", "feeder_loss_db",
                      "retune_us_max", "turnaround_us_max", "rearm_us_max", "relative_drift_ppm")
RELIABILITY_COLUMNS = ("case", "metric", "value")
AGE_COLUMNS = ("node_id", "period_s", "sample_id", "rx_s", "generated_s")
# The bounds are the OPERATIONS.md acceptance table, expressed in ms
# unless a field names another unit. The board/app exports give the operands.
RELIABILITY_LIMITS = {
    "A1": {"watchdog_resets": (3, 3), "first_hold_boot": (3, 3), "initial_hold_ms": (29_000, 30_000),
           "final_hold_ms": (0, 0), "max_console_ms": (0, 1000), "hold_to_init_ms": (29_000, 31_000)},
    "A2": {"initial_init_failures": (1, 1), "initial_restart_failures": (3, 3),
           # A2 is provisional until detection time is measured in STATE B6.
           # The waits total 8 s. Detection time is NOT MEASURED (ERR-098).
           "last_initial_restart_ms": (8_000, 75_000), "degraded_states": (1, None),
           "degraded_probes": (2, None), "min_probe_gap_ms": (300_000, None), "watchdog_resets": (0, 0)},
    "A3": {"gateway_cuts": (10, 10), "offered_records": (1, None), "missing_records": (0, 0),
           "unexpected_records": (0, 0), "duplicate_stores": (0, 0), "store_errors": (0, 0)},
    # a4_limits() replaces the two times by those of the spacing that the Client saw before the outage.
    # A Client never uses more than 135 s, the longest planned spacing of a profile with a limit of 1 %.
    "A4": {"beacon_spacing_ms": (15_000, 135_000), "outage_ms": (135_000, None), "latest_client_link_lost_ms": (0, 135_000),
           "clients_without_link_lost": (0, 0), "starts_after_link_lost": (0, 0),
           "clients_without_recovery": (0, 0)},
    "A5": {"registered_clients": (2, 2), "turns_to_unreachable": (1, 8),
           "wrong_unreachable_ids": (0, 0), "other_client_deliveries": (1, None)},
    "A6": {"worst_sink_us": (0, 9_999)},
    "A7": {"healthy_seconds": (86_400, None), "history_write_delta": (0, 0),
           "log_drop_delta": (0, 0), "in_run_boots": (0, 0)},
    "A8": {"induced_brownouts": (3, None), "uncounted_brownouts": (0, 0),
           "first_hold_boot": (3, 3), "recovered_boards": (1, None), "unrecovered_boards": (0, 0)},
}
SPAN_A4_LIMITS = {"beacon_spacing_ms": (0, None), "last_span_frames": (span.MIN_FRAMES, span.MAX_FRAMES),
                  "outage_ms": (0, None), "latest_client_link_lost_ms": (0, None),
                  "clients_without_link_lost": (0, 0), "invalid_reserved_attempts": (0, 0),
                  "clients_without_recovery": (0, 0)}
APP_FIELDS = {"event", "source_id", "boot_id", "frame_id", "bytes"}
EVENT_FIELDS = {"uptime_us", "role", "network_id", "node_id", "event", "source_id", "destination_id", "sequence",
                "boot_id", "frame_id", "config_version", "schedule_version", "sf", "bw_khz", "freq_mhz",
                "rssi_dbm", "snr_db", "toa_us", "code", "result"}
# A Client that waits for airtime names the Gateway session of the slot that it leaves empty.
AIRTIME_WAIT_FIELDS = EVENT_FIELDS | {"session"}
FORBIDDEN_FIELD = re.compile(
    r"(?:^|[\s,])(?:payload(?:_byte|_hex|_data|_dump)?|data|data_hex|secret|key|key_hex|"
    r"(?:\w+_)?(?:private_key|secret_key|root_key|client_key|hmac_key|psk|credentials?(?:_blob)?))\s*[:=]",
    re.I)
# The synthetic sample of FirmwareRuntime::queueSample as text and as hex. A small payload ceiling cuts its end.
SAMPLE_PARTS = ("HELLO WORLD", "|SEQ=", "MSG=HELLO")
SYNTHETIC_TEXT = re.compile("|".join(
    [re.escape(part) for part in SAMPLE_PARTS] + [r"ID=[0-9A-F]{4}\|"]
    + ["[ :-]?".join(f"{byte:02x}" for byte in part.encode("ascii")) for part in SAMPLE_PARTS]), re.I)


@dataclass(frozen=True)
class Result:
    name: str
    status: str
    detail: str


def check(name, ok, detail):
    return Result(name, "PASS" if ok else "FAIL", detail)


def missing(name, detail):
    return Result(name, "NOT MEASURED", detail)


def blocked(name, detail):
    return Result(name, "BLOCKED", detail)


def not_applicable(name, detail):
    return Result(name, "not applicable", detail)


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


def read_csv(path, columns, *alternative_columns):
    with path.open(encoding="utf-8-sig", newline="") as file:
        reader = csv.DictReader(file)
        require(tuple(reader.fieldnames or ()) in (columns, *alternative_columns), "unexpected CSV header")
        rows = list(reader)
    require(all(None not in row and None not in row.values() for row in rows), "malformed CSV row")
    return rows


def nonnegative(value):
    number = int(value)
    require(number >= 0, "negative counter or timestamp")
    return number


def requested_configuration(meta):
    nodes = meta["client_ids"]
    require(isinstance(nodes, list) and 1 <= len(nodes) <= 32
            and all(type(node) is int and 1 <= node < 65535 for node in nodes)
            and sorted(set(nodes)) == nodes, "invalid client_ids")
    require(meta["evidence"] in ("HOST", "PHYSICAL"), "invalid evidence class")
    require(meta["case"] in ("steady", "mixed", "reset-gateway", "reset-client", "reset-both"),
            "invalid case")
    require(meta["scheduler"] in ("rotation", "adaptive", "static_tdma"), "invalid scheduler")
    profile = PROFILES[meta["rf_profile"]]
    require(profile["evidence"] == "VERIFIED" and profile["min_channels"] == 1
            and profile["band_khz"][1] > 902000, "RF profile cannot transmit on the current board")
    return nodes, profile


def stream_names(nodes):
    return ["gateway", "client", *(f"client-{i}" for i in range(2, len(nodes) + 1))]


def load_capture(directory, record, names):
    require(record["capture_schema"] == 2 and record["state"] == "COMPLETE"
            and not record["errors"] and not record["quality_flags"], "capture incomplete or flagged")
    require(set(record["streams"]) == set(names), "capture streams differ from run record")
    require(record["run_id"] == directory.name, "capture directory name differs from run ID")
    streams = {}
    for name in names:
        info = record["streams"][name]
        require(info["raw_file"] == name + ".log" and not info["error"], f"{name}: invalid raw stream")
        raw = (directory / info["raw_file"]).read_bytes()
        require(raw and raw.endswith(b"\n") and len(raw) == info["bytes"]
                and hashlib.sha256(raw).hexdigest() == info["sha256"], f"{name}: raw bytes do not match capture")
        streams[name] = raw
    return streams


def parse_logs(streams):
    """Usable lines, their fields, and the cut and the damaged lines."""
    lines, cut, damaged = {}, [], []
    for name, raw in streams.items():
        lines[name], *lost = log_lines(raw)
        cut += lost[0]
        damaged += lost[1]
    return lines, {name: [fields(line) for line in stream] for name, stream in lines.items()}, cut, damaged


def line_check(cut, damaged):
    detail = f"{len(cut)} lines cut by a reset or the port, {len(damaged)} with bytes that are not UTF-8, left out"
    return missing("log_lines", detail) if damaged else check("log_lines", True, detail)


def privacy(lines, lost=()):
    violations = sum(bool(FORBIDDEN_FIELD.search(line) or SYNTHETIC_TEXT.search(line)) for line in lost)
    for stream in lines.values():
        for line in stream:
            event = fields(line)
            keys = set(event)
            if FORBIDDEN_FIELD.search(line) or SYNTHETIC_TEXT.search(line):
                violations += 1
            elif event.get("event") == "APP_PAYLOAD":
                pieces = line.split(",")
                violations += int(keys != APP_FIELDS or len(pieces) != len(APP_FIELDS)
                                  or any(not event[key].isascii() or not event[key].isdecimal()
                                         for key in APP_FIELDS - {"event"}))
            elif "uptime_us" in event:
                waits = event.get("event") in {"V8_DATA_TX", "V9_DATA_TX", "V10_DATA_TX", "V11_DATA_TX"} and event.get("result") == "airtime_wait"
                allowed = AIRTIME_WAIT_FIELDS if waits else EVENT_FIELDS
                violations += int(keys != allowed or len(line.split(",")) != len(allowed)
                                  or (waits and not (event["session"].isascii() and event["session"].isdecimal())))
    return check("log_privacy", violations == 0, f"{violations} lines violate the serial metadata rules")


def select_events(events, name, result=None):
    return [event for event in events if event.get("event") == name
            and (result is None or event.get("result") == result)]


def physical_rf_check(events, active, rf, gateway):
    settings = {(row["frequency_khz"], row["tx_power_dbm"]) for row in active}
    effective = select_events(events, "RF_CONFIG")
    if (len(settings) != 1 or not effective
            or any((row["frequency_khz"], row["tx_power_dbm"]) not in settings
                   or row["bandwidth_khz"] != "125" for row in effective)
            or not rf or any(row.get("tx_allowed") != "1" for row in rf)):
        return False
    frequency, power = map(int, next(iter(settings)))
    for row in rf:
        gain, loss = int(row["antenna_gain_ddbi"]), int(row["feeder_loss_ddb"])
        if (row["band_filter"] not in ("0", "1") or int(row["eirp_ddbm"]) != eirp_ddbm(power, gain, loss)
                or check_rf(row["profile"], int(row["revision"]), frequency, power, gain, loss,
                            row["band_filter"] == "1", gateway)):
            return False
    identities = {(row["network_id"], row["node_id"]) for row in active}
    return all((row["network_id"], row["source_id"]) in identities
               and Decimal(row["freq_mhz"]) * 1000 == frequency
               for row in events if row.get("event") in LAUNCH_US and row.get("result") == "started")


def config_check(logs, meta, nodes, profile, wire=8):
    errors = []
    configs = set()
    generations = set()
    schedule = select_events(logs["gateway"], "SCHEDULE_CONFIG")
    if not schedule or any(row.get("scheduler") != meta["scheduler"]
                           or int(row["registered_count"]) != len(nodes)
                           or int(row["period_us"]) != (span.FRAME_US if wire >= 9 else PERIOD_US) for row in schedule):
        errors.append("Gateway schedule")
    for name, events in logs.items():
        rf = select_events(events, "RF_PROFILE")
        status = select_events(events, "STATUS")
        role = "gateway" if name == "gateway" else "client"
        if not rf or any(row.get("profile") != meta["rf_profile"]
                         or int(row["revision"]) != profile["revision"]
                         or int(row["duty_ppm"]) != profile["duty_ppm"][role]
                         or int(row["duty_window_s"]) != profile["duty_window_s"] for row in rf):
            errors.append(f"{name} RF profile")
        if meta["evidence"] == "PHYSICAL":
            if len(status) < 2 or any(row["protocol"] != str(wire) or row["profile"] != "secure"
                                     or int(row["log_dropped"]) != 0 for row in status):
                errors.append(f"{name} logger/status")
            active = select_events(events, "CONFIG")
            active = [row for row in active if row.get("scope") == "loaded"]
            node = nodes[stream_names(nodes).index(name) - 1] if role == "client" else None
            if not active or any(row["stored_schema"] != "3" or row["role"].lower() != role
                                 or (row["node_id"] != row["gateway_id"] if node is None
                                     else int(row["node_id"]) != node) for row in active):
                errors.append(f"{name} identity/schema")
            if not physical_rf_check(events, active, rf, role == "gateway"):
                errors.append(f"{name} effective RF settings")
            configs.update((row["network_id"], row["gateway_id"], row["frequency_khz"],
                            row["tx_power_dbm"], row["payload_ceiling_bytes"]) for row in active)
            secure = select_events(events, "SECURE_PROFILE")
            if not secure or any(row["schedule_version"] != str(wire - 3) or row.get("profile_binding") != "bound"
                                 or not re.fullmatch(r"[0-9a-f]{8}", row.get("generation", ""))
                                 for row in secure):
                errors.append(f"{name} schedule revision or credential binding")
            generations.update(row.get("generation") for row in secure)
    if len(configs) > 1:
        errors.append("boards disagree on network, Gateway, frequency, TX power or payload ceiling")
    if len(generations) > 1:
        errors.append("boards disagree on credential generation")
    return check("configuration", not errors, ", ".join(errors) or "scheduler, stream identities and profile agree")


def gateway_frames(events):
    """Every sent Beacon with its V8_SLOT rows, and the application callbacks."""
    frames, beacons = {}, {}
    current = None
    apps = Counter()
    orphan = 0
    for row in events:
        event = row.get("event")
        if event == "BOOT":
            current = None
        elif event == "V8_BEACON_TX" and row.get("result") == "started":
            current = (row["boot_id"], row["frame_id"])
            require(current not in frames, "duplicate Beacon session/frame")
            frames[current], beacons[current] = [], row
        elif event == "V8_SLOT":
            key = (row["session"], row["frame_id"])
            if key in frames:
                frames[key].append(row)
        elif event == "APP_PAYLOAD":
            if current is not None and row.get("frame_id") == current[1] and APP_FIELDS <= row.keys():
                apps[(*current, row["source_id"], row["boot_id"])] += 1
            else:
                orphan += 1
    return frames, beacons, apps, orphan


def completed_frames(frames, beacons, events):
    """Frames with every slot logged. Holes inside a session and wrong Beacon lengths are faults."""
    by_boot = defaultdict(list)
    for key, rows in frames.items():
        by_boot[key[0]].append((key, rows))
    reset_sessions, current = set(), None
    for row in events:
        if row.get("event") == "V8_BEACON_TX" and row.get("result") == "started":
            current = row["boot_id"]
        elif row.get("event") == "BOOT" and current is not None:
            reset_sessions.add(current)
    complete, holes = {}, 0
    for boot, segment in by_boot.items():
        previous = None
        for index, (key, rows) in enumerate(segment):
            whole = bool(rows) and [int(row["slot"]) for row in rows] == list(range(int(rows[0]["slots"])))
            if whole:
                complete[key] = rows
                # The Beacon lists these slots, one ACK bit for each slot of the frame before it, and tags.
                # The first captured frame of a running session can acknowledge a frame that is not in the log.
                if previous or key[1] == "1":
                    acked = previous[1] if previous and int(key[1]) - previous[0] <= 255 else 0
                    room = (PACKET_LIMIT - beacon_bytes(len(rows), acked)) // 9
                    airtimes = {beacon_us(len(rows), acked, echoes) for echoes in range(min(acked, MAX_ECHOES, room) + 1)}
                    holes += int(int(beacons[key]["toa_us"]) not in airtimes)
                previous = (int(key[1]), len(rows))
            else:
                previous = None
                if index < len(segment) - 1 or (boot != next(reversed(by_boot)) and boot not in reset_sessions):
                    holes += 1
    return complete, holes


def tx_events(logs, wire=8):
    beacon_tx, beacon_rx, data_tx = (f"V{wire}_{kind}" for kind in ("BEACON_TX", "BEACON_RX", "DATA_TX"))
    transmissions = {}
    for name, events in logs.items():
        starts = []
        session = None
        for row in events:
            if row.get("event") == "BOOT":
                session = None
            elif wire >= 9 and row.get("event") == beacon_rx and row.get("result") in {"accepted", "anchor_only"}:
                session = row["boot_id"]
            if wire >= 9 and row.get("event") == beacon_tx and row.get("result") == "sent":
                require(name == "gateway", "Beacon sent by a Client")
                starts.append(dict(row, sequence="0", toa_us=row["airtime_us"], sf=str(span.BEACON_SF)))
            elif row.get("event") in {beacon_tx, data_tx} and row.get("result") == "started":
                starts.append(dict(row, session=row.get("session", session)) if wire >= 9 else row)
        for row in starts:
            if wire >= 9 and row["event"] == beacon_tx and row["result"] == "sent":
                continue
            is_control = row["event"] == f"V{wire}_BEACON_TX"
            require(is_control == (name == "gateway") and row["source_id"] == row["node_id"]
                    and row["schedule_version"] == str(wire - 3) and row["bw_khz"] == "125" and row["code"] == "0",
                    "inconsistent TX metadata")
            valid_sf = {"9"} if is_control else {"7", "8", "9", "10"}
            require(row["sf"] in valid_sf, "unexpected TX spreading factor")
        transmissions[name] = starts
    return transmissions


def duty_restart_hold_us(profile):
    window = profile["duty_window_s"] * 1_000_000
    return window + (window + 63) // 64


def slot_checks(logs, transmissions, frames, timing_path):
    late = sum(row.get("result") in TIMING_FAILURES
               for events in logs.values() for row in events)
    # Each Beacon's logged dispatch is after SET_TX. A relative lattice
    # spread alone cannot establish the absolute Beacon launch offset.
    anchors = defaultdict(list)
    for row in transmissions["gateway"]:
        if row["event"] == "V8_BEACON_TX":
            anchors[row["boot_id"]].append(nonnegative(row["uptime_us"]))
    lattice_errors = 0
    for times in anchors.values():
        offsets = [((stamp - times[0] + PERIOD_US // 2) % PERIOD_US) - PERIOD_US // 2 for stamp in times]
        lattice_errors += int(max(offsets) - min(offsets) >= LAUNCH_US["V8_BEACON_TX"])
    serial = check("serial_schedule", not late and not lattice_errors and bool(frames),
                   f"{late} timing faults, {lattice_errors} Beacon sessions outside relative launch envelope")
    slots, probes = probe_checks(transmissions, timing_path)
    return serial, slots, probes


def probe_checks(transmissions, timing_path, digital_starts=None):
    if timing_path is None:
        return missing("tx_slots", "absolute slot proof needs the P3 per-TX probe CSV"), {}
    digital = {name: [] for name in transmissions}
    envelopes = {name: [] for name in transmissions}
    bad = duration_errors = 0
    rows = read_csv(timing_path, TX_COLUMNS, (*TX_COLUMNS, *RF_ENVELOPE_COLUMNS))
    for row in rows:
        name = row["stream"]
        require(name in transmissions, "unknown timing stream")
        index = len(digital[name])
        require(int(row["tx_index"]) == index + 1 and index < len(transmissions[name]),
                f"{name}: timing CSV has extra, duplicate or out-of-order starts")
        tx = transmissions[name][index]
        require(all(tx[key] == row[key] for key in ("event", "frame_id", "sequence")),
                f"{name}: timing CSV does not match serial TX identity")
        slot, start, end = (nonnegative(row[key]) for key in ("slot_us", "edge_us", "end_us"))
        require(start < end and (not digital[name] or digital[name][-1][1] <= start),
                f"{name}: overlapping, zero or reversed timing interval")
        nominal = nonnegative(tx["toa_us"])
        bad += int(not slot <= start < slot + LAUNCH_US[tx["event"]]
                   or not slot + nominal - RECEIVE_LATE_US <= end < slot + nominal + RECEIVE_LATE_US)
        symbol_us = (1 << int(tx["sf"])) * 8  # BW125, SCHEDULED_LINK.md
        duration_errors += int(abs(end - start - nominal) > symbol_us + 1000)
        digital[name].append((start, end))
        if digital_starts is not None:
            digital_starts.append((tx, start))
        if "rf_start_us" in row:
            rf_start, rf_end = (nonnegative(row[key]) for key in RF_ENVELOPE_COLUMNS)
            require(start <= rf_start < end and rf_start < rf_end
                    and (not envelopes[name] or envelopes[name][-1][1] <= start),
                    f"{name}: invalid RF envelope interval")
            envelopes[name].append((rf_start, rf_end))
    missing_count = sum(len(transmissions[name]) - len(digital[name]) for name in transmissions)
    return check("tx_slots", bool(rows) and not bad and not missing_count and not duration_errors,
                 f"{bad} of {len(rows)} outside launch/completion windows, "
                 f"{duration_errors} duration errors, {missing_count} missing"), envelopes


def peak_airtime(intervals, window):
    """Max airtime intersected by any sliding interval ending at a TX end."""
    active = deque()
    total = peak = 0
    for start, end in intervals:
        active.append((start, end))
        total += end - start
        left = end - window
        while active[0][1] <= left:
            old_start, old_end = active.popleft()
            total -= old_end - old_start
        peak = max(peak, total - max(0, left - active[0][0]))
    return peak


def airtime_checks(logs, transmissions, probes, profile):
    accounted, measured, errors = [], [], 0
    coverage = bool(probes)
    for name, packets in transmissions.items():
        role = "gateway" if name == "gateway" else "client"
        ppm, window_s = profile["duty_ppm"][role], profile["duty_window_s"]
        total = sum(nonnegative(row["toa_us"]) for row in packets)
        errors += int(any(int(row["toa_us"]) == 0 for row in packets))
        accounted.append(f"{name}={total} us")
        if ppm == NO_DUTY_LIMIT and not profile["dwell_limit_us"]:
            continue
        limit = ppm * window_s
        for status in select_events(logs[name], "AIRTIME"):
            errors += int(int(status["window_limit_us"]) != limit or int(status["window_used_us"]) > limit)
        saw_boot = False
        for row in logs[name]:
            if row.get("event") == "BOOT":
                saw_boot = True
            elif saw_boot and row.get("event") in LAUNCH_US and row.get("result") == "started":
                errors += int(int(row["uptime_us"]) < duty_restart_hold_us(profile))
                saw_boot = False
        boots = defaultdict(list)
        for row in packets:
            start = nonnegative(row["uptime_us"])
            boots[row["boot_id"]].append((start, start + int(row["toa_us"])))
        nominal_peak = max((peak_airtime(events, window_s * 1_000_000) for events in boots.values()), default=0)
        errors += int(nominal_peak > limit)
        accounted[-1] += f" (peak {nominal_peak}/{limit} us)"
        if len(probes.get(name, [])) == len(packets) and packets:
            measured.append((name, peak_airtime(probes[name], window_s * 1_000_000), limit))
            coverage &= probes[name][-1][1] - probes[name][0][0] >= window_s * 1_000_000
        else:
            coverage = False
    failures = [f"{name} {peak}/{limit} us" for name, peak, limit in measured if peak > limit]
    if failures:
        physical = check("measured_airtime", False, ", ".join(failures))
    elif not profile["duty_window_s"]:
        physical = missing("measured_airtime", "selected profile has no duty or dwell cap")
    elif not coverage:
        physical = missing("measured_airtime", "continuous per-board RF envelope capture spanning a full profile window required")
    else:
        physical = check("measured_airtime", True, ", ".join(f"{n} {p}/{lim} us" for n, p, lim in measured))
    return check("accounted_airtime", not errors, f"{errors} budget violations; " + ", ".join(accounted)), physical


def span_spacing(air, rule):
    if rule is None:
        return 1
    window, limit = rule
    burst = span.airtime_us(span.PACKET_LIMIT, span.Phy(sf=span.BEACON_SF)) + span.RESERVE_US
    if window > 60_000_000 and burst < limit:
        window += (window + 9_999) // 10_000  # Drift margin in AirtimeAccountant::refillWindow.
        reserve = burst
    else:
        reserve = span.RESERVE_US
    return 1 + (air * window - 1) // ((limit - reserve) * span.FRAME_US) if limit > reserve else 1


@lru_cache(maxsize=512)
def beacon_airtime_matches(wire, population, air, entries, slots, frames, back, acked, opened, echoes):
    if (not 0 <= entries <= min(slots, span.MAX_ENTRIES) or slots > SPAN_OPEN_BASE[wire]
            or not span.MIN_FRAMES <= frames <= span.MAX_FRAMES
            or acked > SPAN_OPEN_BASE[wire] or not 0 <= back <= 255 or back == 1 or (not back and (acked or opened))):
        return False
    # The serial summary gives the number of extra slots, but not how many entries repeat.
    extra = slots - entries
    repeats = range((extra + frames - 2) // (frames - 1), min(entries, extra) + 1)
    if slots <= span.MAX_SLOTS:
        for count in repeats:
            try:
                size = span.beacon_bytes(entries, frames, acked, opened, echoes, count, wire=wire)
            except ValueError:
                continue
            if span.airtime_us(size, span.Phy(sf=span.BEACON_SF)) == air:
                return True
    # The v10 summary omits the list form, member count and repeated entries.
    # Check airtime against the list encodings consistent with the logged counts.
    if wire >= 10 and entries <= span.MAX_ENTRIES - 2:
        forms = [(cycle, 1) for cycle in (2, 3, 5, 9, 17)] + [(0, 1), (0, 2)]
        for cycle, rounds in forms:
            # Every cycle member has a first slot. Some turn members may have no slot in this span.
            for members in range(1, (min(population, extra) if cycle else population) + 1):
                minimum = max(0, (extra - members * frames + frames - 2) // (frames - 1))
                maximum = min(entries, extra - (members if cycle else 0))
                for count in range(minimum, maximum + 1):
                    try:
                        size = span.list_beacon_bytes(members, frames, acked, opened, echoes,
                                                      cycle, rounds, entries, count, population, wire=wire)
                    except ValueError:
                        continue
                    if span.airtime_us(size, span.Phy(sf=span.BEACON_SF)) == air:
                        return True
    return False


def span_schedule_check(logs, transmissions, nodes, rules, windows=None, *, wire=9, adaptive=False):
    rx, vacant, opens, beacons, _ = span_gateway_events(logs["gateway"], wire)
    open_base = SPAN_OPEN_BASE[wire]
    rescue_slot = open_base + span.MAX_FRAME_SLOTS - span.RESERVED

    def is_rescue(frame, beacon):
        return adaptive and rescue_frame(wire, beacon, frame)

    def client_open_sf(frame, slot, sf):
        # In wire v11 a Client follows the last Beacon that it heard, so its log alone does not tell the rescue frames.
        if wire >= 11 and adaptive and slot >= rescue_slot:
            return sf == span.OPEN_SF or slot == rescue_slot and sf == span.RESCUE_SF
        rescue = is_rescue(frame, {})
        return sf == (span.RESCUE_SF if rescue and slot == rescue_slot else span.OPEN_SF) and not (rescue and slot == rescue_slot + 1)

    table, open_rx, last, ceilings = defaultdict(list), defaultdict(Counter), {}, {}
    for row in (*rx.values(), *vacant.values()):
        key = (row["session"], row["beacon_frame"], int(row["frame_id"]))
        if int(row["slot"]) < open_base:
            table[key].append(row)
        else:
            open_rx[key].update([int(row["slot"])])
    errors = Counter()
    complete = 0
    next_beacon, final_frame = {}, {}
    for session, frame in beacons:
        if session in final_frame:
            next_beacon[session, final_frame[session]] = int(frame)
        final_frame[session] = frame
    listening = listening_spans(logs["gateway"], wire, adaptive)
    for key, beacon in beacons.items():
        session, frame_text = key
        frame = int(frame_text)
        air, frames, length, ceiling = (nonnegative(beacon[field]) for field in ("airtime_us", "frames", "slots", "ceiling"))
        counts = (nonnegative(beacon[field]) for field in
                  ("entries", "slots", "frames", "ack_back", "ack_slots", "open_acks", "echoes"))
        errors["Beacon dimensions or airtime"] += int(not beacon_airtime_matches(wire, len(nodes), air, *counts)
                                                       or not 1 <= ceiling <= 64)
        if not span.MIN_FRAMES <= frames <= span.MAX_FRAMES or not 1 <= ceiling <= 64:
            continue
        ceilings[session] = ceiling
        if session in last:
            start, duration, previous_air = last[session]
            errors["Beacon spacing"] += int(frame - start < max(duration, *(span_spacing(previous_air, r) for r in rules)))
        last[session] = frame, frames, air
        if key in listening:
            continue
        count, closed_frames = 0, 0
        for offset in range(frames):
            data_frame = frame + offset
            group = (session, frame_text, data_frame)
            rows = sorted(table.pop(group, ()), key=lambda row: int(row["slot"]))
            open_slots = open_rx.pop(group, {})
            closed = opens.pop((session, str(data_frame)), None)
            sfs = [int(row["sf"]) for row in rows]
            ids = [int(row["source_id"]) for row in rows]
            valid = (len(rows) <= span.MAX_FRAME_SLOTS and len(set(ids)) == len(ids) and set(ids) <= set(nodes)
                     and all(7 <= sf <= 10 for sf in sfs)
                     and [int(row["slot"]) for row in rows] == list(range(count, count + len(rows))))
            errors["table slot identity"] += int(not valid)
            count += len(rows)
            first = span.frame.VERIFY_US + (air if not offset else 0)
            cursor = offset * span.FRAME_US + first
            table_offset = offset if wire >= 10 else None
            guard = span.CLOCK_GUARD_US if table_offset is None else span.CLOCK_GUARD_US // span.MAX_FRAMES * (offset + 1)
            rescue = is_rescue(data_frame, beacon)
            if valid and windows is not None:
                for row, sf in zip(rows, sfs):
                    windows[session, str(data_frame), row["slot"]] = (frame_text, cursor, FRAME_LAUNCH_US + guard)
                    cursor += span.slot_us(ceiling, sf, table_offset)
            if closed is None:
                # Captures may stop during their last span.
                errors["missing open summary"] += int(frame_text != final_frame[session])
                continue
            closed_frames += 1
            room = span.OPEN_END_US - first - sum(span.slot_us(ceiling, sf, table_offset) for sf in sfs)
            reserved = span.RESERVED * span.reserved_us(ceiling)
            expected = span.RESERVED + min(span.MAX_FRAME_SLOTS - span.RESERVED,
                (room - reserved) // span.slot_us(ceiling, span.OPEN_SF))
            active_reserved = 1 if rescue else span.RESERVED
            expected -= span.RESERVED - active_reserved
            opened = int(closed["slots"])
            errors["open slot timing or identity"] += int(room < reserved or opened != expected
                or closed["beacon_frame"] != frame_text or sum(open_slots.values()) != int(closed["authenticated"])
                or any(n != 1 or not span_open_slot_logged(wire, slot, opened, rescue) for slot, n in open_slots.items()))
            if windows is not None and opened == expected and room >= reserved:
                regular = opened - active_reserved
                cursor = offset * span.FRAME_US + span.OPEN_END_US - reserved - regular * span.slot_us(ceiling, span.OPEN_SF)
                for index in range(opened):
                    is_reserved = index >= regular
                    slot = rescue_slot + index - regular if is_reserved else open_base + index
                    guard = 2 * (span.CLOCK_GUARD_US + FRAME_LAUNCH_US) if is_reserved else span.CLOCK_GUARD_US
                    if is_reserved and rescue:
                        guard = reserved - span.frame.slot_us(ceiling, span.RESCUE_SF)
                    windows[session, str(data_frame), str(slot)] = (frame_text, cursor, FRAME_LAUNCH_US + guard)
                    cursor += span.reserved_us(ceiling) if is_reserved else span.slot_us(ceiling, span.OPEN_SF)
            complete += 1
        errors["span slot total"] += int(count > length or (closed_frames == frames and count != length))
    # A pause rescue has a DATA_RX but no OPEN summary. The old Beacon is still
    # the anchor, and the one rescue window uses the space of both reserved slots.
    for (session, anchor, frame), slots in tuple(open_rx.items()):
        beacon = beacons.get((session, anchor))
        if not (beacon and is_rescue(frame, beacon) and slots == {rescue_slot: 1}
                and int(anchor) + int(beacon["frames"]) <= frame < next_beacon.get((session, anchor), float("inf"))):
            continue
        ceiling = int(beacon["ceiling"])
        if not 1 <= ceiling <= 64:
            continue
        del open_rx[session, anchor, frame]
        if windows is not None:
            reserved = span.RESERVED * span.reserved_us(ceiling)
            offset = (frame - int(anchor)) * span.FRAME_US + span.OPEN_END_US - reserved
            width = FRAME_LAUNCH_US + reserved - span.frame.slot_us(ceiling, span.RESCUE_SF)
            windows[session, str(frame), str(rescue_slot)] = (anchor, offset, width)
    # A capture can begin inside a span. After the first Beacon of a session each row needs its Beacon.
    begins = {}
    for session, frame in beacons:
        begins.setdefault(session, int(frame))
    errors["rows outside captured spans"] += sum(int(key[2] >= begins.get(key[0], float("inf")))
                                                for key in (*table, *open_rx))
    errors["reported timing faults"] += sum(row.get("result") in TIMING_FAILURES
                                           for stream in logs.values() for row in stream)
    ceiling = max(ceilings.values(), default=64)
    valid_data = {sf: {span.data_us(length, sf) for length in range(1, ceiling + 1)} for sf in range(7, 11)}
    errors["DATA airtime or slot SF"] += sum(
        nonnegative(row["toa_us"]) not in valid_data[int(row["sf"])]
        or (int(row["sequence"]) >= open_base and
            (int(row["sequence"]) >= open_base + span.MAX_FRAME_SLOTS
             or not client_open_sf(int(row["frame_id"]), int(row["sequence"]), int(row["sf"]))))
        or int(row["sequence"]) < 0
        for name, packets in transmissions.items() if name != "gateway" for row in packets)
    detail = ", ".join(f"{n} {kind}" for kind, n in errors.items() if n)
    return check("serial_schedule", bool(complete) and not detail,
                 f"{len(beacons)} Beacons, {complete} closed frames" + (f", {detail}" if detail else ""))


def span_launch_windows(starts, windows):
    anchors = {(tx["session"], tx["frame_id"]): edge for tx, edge in starts if tx["event"] in {"V9_BEACON_TX", "V10_BEACON_TX", "V11_BEACON_TX"}}
    grid = defaultdict(list)
    for (session, frame), edge in anchors.items():
        grid[session].append(edge - int(frame) * span.FRAME_US)
    off_grid = sum(max(edges) - min(edges) >= FRAME_LAUNCH_US for edges in grid.values())
    checked = outside = 0
    for tx, edge in starts:
        if tx["event"] not in {"V9_DATA_TX", "V10_DATA_TX", "V11_DATA_TX"}:
            continue
        planned = windows.get((tx["session"], tx["frame_id"], tx["sequence"]))
        if planned is None:
            continue
        beacon, offset, width = planned
        anchor = anchors.get((tx["session"], beacon))
        if anchor is not None:
            checked += 1
            outside += int(not anchor + offset <= edge < anchor + offset + width)
    if not checked and not off_grid:
        return missing("span_launch_windows", "common-clock Gateway Beacon and Client DATA probes are required")
    return check("span_launch_windows", not outside and not off_grid,
                 f"{outside}/{checked} DATA outside receiver windows, {off_grid} Gateway sessions outside launch grid")


def span_airtime_checks(logs, transmissions, envelopes, profile_name, *, static_tdma=False, plan_duty=None):
    errors, coverage, summary = 0, True, []
    active, measured_errors = False, 0
    missing_status = []
    for name, packets in transmissions.items():
        gateway = name == "gateway"
        intervals = envelopes.get(name, [])
        rules = access_rules(profile_name, gateway)
        if plan_duty is not None:
            planned = plan_duty[gateway]
            require(planned is None or (rules[0] is not None and planned[0] == rules[0][0]
                                       and 0 < planned[1] <= rules[0][1]), "plan duty limit differs from RF profile")
            rules = planned or rules[0], rules[1]
        for index, rule in enumerate(rules):
            if rule is None:
                continue
            active = True
            window, limit = rule
            if index == 0 or rules[0] is None:
                statuses = select_events(logs[name], "AIRTIME")
                if (gateway or static_tdma) and not statuses:
                    missing_status.append(name)
                for status in statuses:
                    reported = int(status["window_limit_us"])
                    matches_limit = 0 < reported <= limit if static_tdma and plan_duty is None else reported == limit
                    errors += int(not matches_limit or int(status["window_used_us"]) > reported)
            # Gateway completion log lines have no uptime. Beacon frame spacing is
            # checked separately; use DATA dispatch times within each Client boot.
            boots = defaultdict(list)
            for row in packets:
                air = nonnegative(row["toa_us"])
                errors += int(not 0 < air <= limit)
                if not gateway:
                    start = nonnegative(row["uptime_us"])
                    boots[row["boot_id"]].append((start, start + air))
                elif static_tdma:
                    start = nonnegative(row["frame_id"]) * span.FRAME_US
                    boots[row["session"]].append((start, start + air))
            for times in boots.values():
                if any(previous[1] > current[0] for previous, current in zip(times, times[1:])):
                    errors += 1
                else:
                    errors += int(peak_airtime(times, window) > limit)
            coverage &= bool(intervals and len(intervals) == len(packets) and intervals[-1][1] - intervals[0][0] >= window)
            if intervals:
                measured_errors += int(peak_airtime(intervals, window) > limit)
        summary.append(f"{name}={sum(nonnegative(row['toa_us']) for row in packets)} us")
    physical = (check("measured_airtime", not measured_errors, f"{measured_errors} budget violations")
                if measured_errors or (active and coverage)
                else missing("measured_airtime", "continuous per-board RF envelopes across a full profile window required"))
    accounted = (missing("accounted_airtime", ", ".join(missing_status) + " AIRTIME status required for the profile window")
                 if missing_status and not errors
                 else check("accounted_airtime", not errors, f"{errors} budget violations; " + ", ".join(summary)))
    return accounted, physical


def span_delivery_checks(events, joined, nodes, wire, *, static_tdma=False):
    """Each callback belongs to the DATA_RX line that follows it.

    A capture can start inside a span. The DATA_RX then names the session that no Beacon line has
    named yet. The start, a reset or the end can also separate one callback from its DATA_RX (ERR-257).
    """
    session, waiting, edges = None, [], 0
    apps, accepted = Counter(), Counter()

    def close(at_edge):
        nonlocal edges
        if at_edge and waiting and waiting[-1][1] == events_seen and not accepted[waiting[-1][0]]:
            waiting.pop()
            edges += 1
        apps.update(key for key, _ in waiting)
        waiting.clear()

    events_seen = 0  # Callback and DATA_RX lines so far.
    for row in events:
        event = row.get("event")
        if event == f"V{wire}_BEACON_TX" and row.get("result") == "sent":
            session = row["session"]
        elif event == "BOOT":
            close(at_edge=True)
            session = None
        elif event == "APP_PAYLOAD":
            events_seen += 1
            waiting.append(((session, row["frame_id"], row["source_id"], row["boot_id"]), events_seen))
        elif event == f"V{wire}_DATA_RX":
            events_seen += 1
            key = (row["session"], row["frame_id"], row["source_id"], row["client_boot"])
            if row["fresh"] == "1":
                if events_seen == 1 and session is None:
                    edges += 1  # The capture began after the callback.
                else:
                    accepted[key] += 1
            waiting[:] = [((key if app[0] is None and app[1:] == key[1:] else app), at) for app, at in waiting]
            close(at_edge=False)
    close(at_edge=True)
    missing_apps, unexpected = sum((accepted - apps).values()), sum((apps - accepted).values())
    confirmed = {int(row["node_id"]) for row in joined
                 if row["outcome"] == "received" and row["client_ack"] == "accepted"}
    if static_tdma:
        confirmed = {int(node) for _, _, node, _ in apps.keys() & accepted.keys()}
    basis = "at the Gateway" if static_tdma else "with an ACK"
    return [check("application_delivery", bool(accepted) and not missing_apps and not unexpected and confirmed == set(nodes),
                  f"{len(confirmed)}/{len(nodes)} Clients observed delivering {basis}, "
                  f"{missing_apps} missing and {unexpected} unexpected callbacks, {edges} cut off at a reset or an end of the log"),
            check("application_duplicates", not any(n > 1 for n in apps.values()),
                  "callback identity is session, frame, Client and boot")]


def span_results(logs, joined, nodes, meta, timing_path, timebase_path, wire):
    transmissions = tx_events(logs, wire)
    rules = access_rules(meta["rf_profile"], True)
    results = span_delivery_checks(logs["gateway"], joined, nodes, wire)
    windows, starts = {}, []
    results.append(span_schedule_check(logs, transmissions, nodes, rules, windows, wire=wire, adaptive=meta["scheduler"] == "adaptive"))
    slots, envelopes = probe_checks(transmissions, timing_path, starts)
    results.append(span_launch_windows(starts, windows))
    accounted, measured = span_airtime_checks(logs, transmissions, envelopes, meta["rf_profile"])
    if meta["evidence"] == "PHYSICAL":
        measured = physical_airtime_evidence(measured, envelopes, timebase_path)
    results.extend((slots, accounted, measured))
    return results


def read_static_plan(path):
    """Read the saved generated header without importing the planner or running C++."""
    header = path.read_text(encoding="ascii")

    def constant(name, pattern):
        match = re.search(rf"\bk{name}\[?\]? = {pattern};", header)
        require(match is not None, f"plan has no {name}")
        return match[1]

    def array(name, width):
        body = constant(name, r"\{([\d\s,{}]+)\}")
        if width == 1:
            require(re.fullmatch(r"(?:\s*\d+,)+\s*", body), f"invalid plan {name}")
            return list(map(int, re.findall(r"\d+", body)))
        entry = r"\{\s*" + r",\s*".join([r"(\d+)"] * width) + r"\s*\}"
        require(re.fullmatch(rf"(?:\s*{entry},)+\s*", body), f"invalid plan {name}")
        return [tuple(map(int, values)) for values in re.findall(entry, body)]

    clients = array("Clients", 3)
    slots = array("Slots", 2)
    starts = array("FrameStarts", 1)
    stride = int(constant("SyncStride", r"(\d+)"))
    hold = int(constant("HoldUs", r"(\d+)ULL"))
    parameters = {
        "plan_hash": constant("Hash", r'"([0-9a-f]{12})"'),
        "cycle_frames": str(len(starts) - 1),
        "sync_stride": str(stride),
        "hold_us": str(hold),
        "guard_us": constant("GuardUs", r"(\d+)"),
        "repeats": str(int(constant("AttemptLimit", r"(\d+)")) - 1),
        "payload_ceiling_bytes": constant("Ceiling", r"(\d+)"),
    }
    if re.search(r"\bkQueueRecords\b", header):
        parameters["queue_records"] = constant("QueueRecords", r"(\d+)")
    require(len(starts) > 1 and starts[0] == 0 and starts[-1] == len(slots)
            and starts == sorted(starts) and stride > 0 and (len(starts) - 1) % stride == 0
            and hold > 0, "invalid plan frame index, Sync stride or hold")
    table = []
    for low, high in zip(starts, starts[1:]):
        frame = []
        for position, start in slots[low:high]:
            require(position < len(clients) and start < span.FRAME_US, "out-of-range plan slot")
            node, _, sf = clients[position]
            frame.append((node, sf))
        require(len({node for node, _ in frame}) == len(frame), "plan repeats a Client in a frame")
        table.append(frame)
    window = int(constant("WindowUs", r"(\d+)ULL"))
    limits = {gateway: int(constant(name, r"(\d+)ULL"))
              for gateway, name in [(True, "GatewayLimitUs"), (False, "ClientLimitUs")]}
    duty = {gateway: (window, limit) if limit else None for gateway, limit in limits.items()}
    return parameters, [node for node, _, _ in clients], table, duty


def static_schedule_checks(logs, nodes, plan, plan_nodes, table):
    configs = {name: select_events(events, "SCHEDULE_CONFIG") for name, events in logs.items()}
    hashes = {row.get("plan_hash", "") for rows in configs.values() for row in rows}
    settings = dict(plan, scheduler="static_tdma", registered_count=str(len(nodes)), period_us=str(span.FRAME_US))
    settings_ok = (all(configs.values()) and len(hashes) == 1
                   and re.fullmatch(r"[0-9a-f]{12}", next(iter(hashes)))
                   and nodes == plan_nodes and all(row.get(key) == value for rows in configs.values()
                                                   for row in rows for key, value in settings.items())
                   and all(row.get("scheduler") == "static_tdma" and row.get("plan_hash") in hashes
                           for events in logs.values() for row in select_events(events, "STATUS")))
    results = [check("plan_hash", settings_ok, "all boards report the same plan and configuration")]
    if not table:
        results.append(missing("plan_slots", "saved firmware plan header required (--static-plan)"))
    else:
        syncs = select_events(logs["gateway"], "V11_BEACON_TX", "sent")
        stride = int(plan["sync_stride"])
        sync_air = span.airtime_us(span.beacon_bytes(0, span.MIN_FRAMES, 0, 0, 0, 0, wire=11), span.Phy(sf=span.BEACON_SF))
        empty = ("entries", "slots", "ack_back", "ack_slots", "open_acks", "echoes", "rescue_every", "rescue_choices")
        sync_errors = sum(int(row["frame_id"]) < 1 or (int(row["frame_id"]) - 1) % stride != 0
                          or any(row[key] != "0" for key in empty) or int(row["airtime_us"]) != sync_air
                          or row["ceiling"] != plan["payload_ceiling_bytes"] for row in syncs)
        sync_errors += sum(bool(select_events(events, "V11_ACK") or select_events(events, "V11_OPEN"))
                           for events in logs.values())
        results.append(check("sync_only", bool(syncs) and not sync_errors, f"{sync_errors} invalid Sync or feedback events"))

    def plan_slot(row, node, slot_key):
        frame, slot, sf = (nonnegative(row[key]) for key in ("frame_id", slot_key, "sf"))
        planned = table[(frame - 1) % len(table)]
        return frame > 0 and slot < len(planned) and planned[slot] == (node, sf)

    wrong_slot = duplicates = late = unknown = attempts = 0
    for node, name in zip(nodes, stream_names(nodes)[1:]):
        anchor, known_boot, seen = None, False, set()
        for row in logs[name]:
            event, result = row.get("event"), row.get("result")
            if event == "BOOT":
                anchor, known_boot = None, True
            elif event == "V11_BEACON_RX" and result == "accepted":
                anchor = row
            elif event == "V11_DATA_TX" and result in {"started", "tx_error"}:
                attempts += 1
                frame = nonnegative(row["frame_id"])
                if table:
                    wrong_slot += int(not plan_slot(row, node, "sequence") or int(row["source_id"]) != node)
                identity = (row["boot_id"], frame, row.get("session", anchor["boot_id"] if anchor else None))
                duplicates += int(identity in seen)
                seen.add(identity)
                if anchor is None:
                    late += int(known_boot)
                    unknown += int(not known_boot)
                elif table:
                    elapsed = int(row["uptime_us"]) - int(anchor["uptime_us"])
                    late += int(not 0 <= elapsed < int(plan["hold_us"]) or int(anchor["frame_id"]) > frame)
    if table:
        wrong_rx = sum(not plan_slot(row, int(row["source_id"]), "slot")
                       for row in select_events(logs["gateway"], "V11_DATA_RX"))
        results.append(check("plan_slots", bool(attempts) and not wrong_slot and not wrong_rx,
                             f"{wrong_slot} of {attempts} DATA attempts and {wrong_rx} receptions disagree with plan slot identity or SF"))
    results.append(check("one_data_per_frame", bool(attempts) and not duplicates,
                         f"{duplicates} repeat DATA attempts in the same session, Client boot and frame"))
    results.append(check("sync_hold", not late, f"{late} DATA attempts outside the Sync hold")
                   if late or (table and attempts and not unknown)
                   else missing("sync_hold", f"{unknown} attempts without an observed Sync; saved plan and Sync evidence required"))
    return results


def static_results(logs, joined, nodes, meta, timing_path, timebase_path, plan_path):
    transmissions = tx_events(logs, 11)
    plan, plan_nodes, table, duty = read_static_plan(plan_path) if plan_path else ({}, nodes, [], None)
    results = span_delivery_checks(logs["gateway"], joined, nodes, 11, static_tdma=True)
    results.extend(static_schedule_checks(logs, nodes, plan, plan_nodes, table))
    results.extend(not_applicable(name, detail) for name, detail in (
        ("acknowledgment", "static TDMA gives no acknowledgment"),
        ("serial_schedule", "the Sync carries no slot table"),
        ("gateway_reset_recovery", "the Adaptive and Rotation ACK-based recovery criterion needs an acknowledgment"),
        ("client_reset_recovery", "the Adaptive and Rotation ACK-based recovery criterion needs an acknowledgment"),
    ))
    slots, envelopes = probe_checks(transmissions, timing_path)
    accounted, measured = span_airtime_checks(logs, transmissions, envelopes, meta["rf_profile"],
                                              static_tdma=True, plan_duty=duty)
    uncertain = sum(row.get("result") in {"tx_error", "completion_missing_or_late"}
                    for events in logs.values() for row in events
                    if row.get("event") in {"V11_BEACON_TX", "V11_DATA_TX"})
    if uncertain and accounted.status != "FAIL":
        accounted = missing("accounted_airtime", f"{uncertain} TX errors or missing completions obscure airtime")
    if meta["evidence"] == "PHYSICAL":
        measured = physical_airtime_evidence(measured, envelopes, timebase_path)
    return results + [slots, accounted, measured]


def unclocked_span_recovery(logs, meta, wire):
    results = []
    for role in ("gateway", "client"):
        criterion = role + "_reset_recovery"
        if meta["case"] in ("reset-" + role, "reset-both"):
            results.append(missing(criterion, f"v{wire} reset timing needs a common clock for Beacon and board reset"))
        else:
            boots = sum(bool(select_events(events, "BOOT")) for name, events in logs.items()
                        if (name == "gateway") == (role == "gateway"))
            results.append(check(criterion, False, f"{boots} streams with unexpected BOOT events") if boots
                           else missing(criterion, "reset was not scheduled in this run"))
    return results


def physical_airtime_evidence(result, envelopes, timebase_path):
    if result.status != "PASS":
        return result
    if timebase_path is None:
        return blocked(result.name, "common-clock acquisition markers are missing")
    rows = read_csv(timebase_path, TIMEBASE_COLUMNS)
    if sorted(row["stream"] for row in rows) != sorted(envelopes):
        return check(result.name, False, "timebase evidence must identify every stream exactly once")
    markers = {(nonnegative(row["start_marker_us"]), nonnegative(row["end_marker_us"])) for row in rows}
    if len(markers) != 1:
        return check(result.name, False, "acquisition markers disagree across streams")
    start, end = next(iter(markers))
    if start >= end or any(not start <= left < right <= end
                           for intervals in envelopes.values() for left, right in intervals):
        return check(result.name, False, "RF envelope is outside the shared acquisition markers")
    return result


def ack_events(logs, names, nodes):
    """Accepted DATA of each Client: (session, frame, node, Client boot). The Beacon gives the session.

    The second result is the DATA that a Beacon did not acknowledge although the Client received it.
    """
    acks, denied = Counter(), set()
    for name, node in zip(names[1:], nodes):
        session = None
        sent = set()
        for row in logs[name]:
            event, result = row.get("event"), row.get("result")
            if event == "BOOT":
                session = None
                sent.clear()
            elif event == "V8_BEACON_RX":
                session = row["boot_id"]
            elif event in ("V8_DATA_TX", "V8_ACK"):
                require(int(row["node_id"]) == node and row["source_id"] == str(node),
                        f"{name}: inconsistent Client identity")
                key = (session, row["frame_id"], str(node), row["boot_id"])
                if event == "V8_DATA_TX" and result == "started":
                    sent.add(key)
                elif event == "V8_ACK" and result == "accepted" and key in sent:
                    acks[key] += 1
                    sent.remove(key)
                elif event == "V8_ACK" and result == "missing":
                    denied.add(key)
    return acks, denied


def known_repeats(frames, repeats, apps, acks, begun):
    """Repeats of a record that the application got before, repeats whose first DATA the capture does not
    show, and the unacknowledged DATA that a repeat followed.

    A Client sends a record again if its ACK did not arrive, and after a reset as long as its flash
    still holds the record. The log names no record for a repeat, so the order of the DATA must explain it.
    """
    known, hidden, repeated, clients = set(), set(), set(), {}
    for (session, frame), rows in frames.items():
        for row in rows:
            if row["outcome"] != "received":
                continue
            key = (session, frame, row["source_id"], row["client_boot"])
            first = key[::2] not in clients
            client = clients.setdefault(key[::2], {"boot": key[3], "delivered": 0, "stored": 0, "unacked": False, "open": None})
            if client["boot"] != key[3]:
                client.update(boot=key[3], stored=min(QUEUE_DEPTH, client["delivered"]), unacked=False)
            if key not in repeats:
                client["delivered"] += int(apps[key] > 0)
                unacked = apps[key] > 0 and not acks[key]
                client.update(stored=0, unacked=unacked, open=key if unacked else None)
            elif client["unacked"] or client["stored"]:
                known.add(key)
                client["stored"] -= int(not client["unacked"])
                repeated.add(client["open"])
                client.update(unacked=not acks[key], open=None if acks[key] else key)
            elif first and session not in begun:
                hidden.add(key)
    return known, hidden, repeated - {None}


def delivery_checks(frames, apps, orphan, logs, names, nodes, repeats=frozenset()):
    """Accepted by the application and acknowledged to the Client.

    The last frame of a session has no later Beacon with its ACK, so it does
    not count. Repeated DATA after a lost ACK or a new boot is no fault. The
    Gateway acknowledges it and does not hand it to the application again. DATA
    whose Beacon the Client did not receive passes if such a repeat followed.
    """
    last = {boot: frame for boot, frame in frames}
    seen, offered, fresh = set(), set(), set()
    for (boot, frame), rows in frames.items():
        for row in rows:
            if last[boot] != frame:
                key = (boot, frame, row["source_id"], row["client_boot"])
                seen.add(key)
                if row["outcome"] == "received":
                    offered.add(key)
                    if row["fresh"] == "1":
                        fresh.add(key)
    acks, denied = ack_events(logs, names, nodes)
    begun = {row["session"] for row in select_events(logs["gateway"], "V8_SESSION")}
    known, hidden, repeated = known_repeats(frames, repeats, apps, acks, begun)
    offered -= hidden
    undelivered = (sum(key not in known or apps[key] > 0 for key in repeats & offered)
                   + sum(not apps[key] for key in fresh))
    confirmed = {key for key in offered if acks[key] == 1
                 and (key in known and not apps[key] if key in repeats else apps[key] == 1)}
    duplicates = sum(count - 1 for count in apps.values())
    received = {(boot, frame, row["source_id"], row["client_boot"]) for (boot, frame), rows in frames.items()
                for row in rows if row["outcome"] == "received"}
    unsupported = sum(key not in received for key in apps if key[:2] in frames)
    complete_nodes = {int(key[2]) for key in confirmed}
    # A Client that has no confirmed boot yet can need a second frame for its tag echo.
    first = {}
    open_data = offered - confirmed - (repeated - denied)
    for key in sorted(open_data, key=lambda item: (int(item[0]), int(item[1]))):
        first.setdefault((key[0], key[2], key[3]), key)
    unconfirmed = open_data - {key for key in first.values() if acks[key] == 0}
    ratio = 100 * len(confirmed) / len(offered) if offered else 0
    heard = 100 * len(offered) / len(seen) if seen else 0
    delivery = check("application_delivery", bool(offered) and not unconfirmed
                     and complete_nodes == set(nodes) and not unsupported and not orphan and not undelivered,
                     f"{len(confirmed)}/{len(offered)} received slots accepted and acknowledged ({ratio:.2f}%), "
                     f"{len(offered)}/{len(seen)} slots with DATA ({heard:.2f}%); "
                     f"{len(complete_nodes)}/{len(nodes)} Clients; {unsupported + orphan} unmatched APP events; "
                     f"{len(repeats & offered)} repeats, {undelivered} records without exactly one delivery")
    duplicate = check("application_duplicates", duplicates == 0,
                      f"{duplicates} extra callbacks for the same Gateway session, frame, Client and Client boot")
    return delivery, duplicate, confirmed


def revisit_check(frames, nodes, meta, holes):
    """Registry order in Rotation Mode, and the bound in sent frames that each mode states."""
    per_boot = defaultdict(list)
    for (boot, _), rows in frames.items():
        per_boot[boot].append(rows)
    rotation = meta["scheduler"] == "rotation"
    violations = holes
    visits = Counter()
    longest = bound = 0
    for groups in per_boot.values():
        last = {}
        next_node = None
        for turn, rows in enumerate(groups, 1):
            group = [int(row["source_id"]) for row in rows]
            sweeps = {int(row["sweep"]) for row in rows}
            require(len(sweeps) == 1 and min(sweeps) > 0, "V8_SLOT rows disagree on the sweep")
            bound = sweeps.pop() * (1 if rotation else 2)
            valid = 0 < len(group) <= MAX_SLOTS and len(set(group)) == len(group) and set(group) <= set(nodes)
            violations += int(not valid)
            if rotation and valid:
                offset = nodes.index(group[0])
                violations += int(group != [nodes[(offset + i) % len(nodes)] for i in range(len(group))]
                                  or (next_node is not None and next_node != group[0]))
                next_node = nodes[(offset + len(group)) % len(nodes)]
            for node in group:
                gap = turn - last.get(node, 0)
                violations += int(gap > bound)
                if node in last:
                    longest = max(longest, gap)
                    visits[node] += 1
                last[node] = turn
        violations += sum(len(groups) - last.get(node, 0) >= bound for node in nodes)
    success = bool(frames) and not violations and all(visits[node] for node in nodes)
    return check("group_revisit", success,
                 f"max complete gap {longest}/{bound} sent frames, "
                 f"{sum(bool(visits[node]) for node in nodes)}/{len(nodes)} Clients observed twice "
                 f"in a session, {violations} roster/gap violations")


def receipt_times(directory, record, name, raw, *, incomplete=False):
    """Map each complete line to the host timestamp of its terminating byte."""
    info = record["streams"][name]
    if incomplete:
        chunks = iter(journal_prefix(directory, info, name, len(raw)))
        end = offset = stamp = 0
        times = []
        for line in raw.splitlines(keepends=True):
            offset += len(line)
            while end < offset:
                chunk = next(chunks, None)
                if chunk is None:
                    return None
                end, stamp = chunk
            if log_lines(line)[0]:
                times.append(stamp)
        return times
    require(info["chunk_file"] == f"{name}.chunks.jsonl", "unexpected journal name")
    ends, stamps = [], []
    with (directory / info["chunk_file"]).open(encoding="utf-8") as file:
        length = 0
        for line in file:
            row = json.loads(line)
            stamp = nonnegative(row["monotonic_ns"])
            require(row["offset"] == length and row["length"] > 0
                    and (not stamps or stamps[-1] <= stamp), "discontinuous serial chunk journal")
            length += row["length"]
            ends.append(length)
            stamps.append(stamp)
    require(ends and ends[-1] == len(raw), "journal does not cover raw capture")
    result = []
    offset = index = 0
    for line in raw.splitlines(keepends=True):
        offset += len(line)
        while ends[index] < offset:
            index += 1
        if log_lines(line)[0]:
            result.append(stamps[index])
    return result


def receipt_variation(events, stamps):
    """Bound the observed within-boot change in host minus firmware time."""
    low = high = None
    widest = pairs = 0
    for row in events:
        if row.get("event") == "BOOT":
            low = high = None
        if "uptime_us" not in row:
            continue
        offset = stamps[id(row)] - int(row["uptime_us"]) * 1000
        if low is None:
            low = high = offset
        else:
            low, high = min(low, offset), max(high, offset)
            widest = max(widest, high - low)
            pairs += 1
    return widest if pairs else None


def span_client_hold_ns(profile, ceiling):
    """The time for the startup airtime account to earn the largest DATA reservation."""
    hold = 0
    burst = span.data_us(ceiling, 10) + span.RESERVE_US
    for window, limit in filter(None, access_rules(profile, False)):
        if window > 60_000_000 and burst < limit:
            refill = window + (window + 9_999) // 10_000  # AirtimeAccountant::refillWindow.
            hold = max(hold, (burst * refill + limit - burst - 1) // (limit - burst))
        else:
            hold = max(hold, window + (window + 63) // 64)  # Full rolling account at boot.
    return hold * 1000


def span_reset_session(gateway, boot):
    """Choose the session started after the observed Gateway BOOT."""
    rows = gateway[gateway.index(boot) + 1:]
    started = next(iter(select_events(rows, "V11_SESSION", "started")), None)
    first = next((row for row in rows if row.get("event") == "V11_BEACON_TX" and row.get("result") == "sent"
                  and (started is None or row["session"] == started["session"])), None)
    return first, first["session"] if first is not None else (started["session"] if started else None)


def span_recovery_checks(directory, record, logs, streams, meta, names, nodes, joined, *, incomplete=False):
    fallback = unclocked_span_recovery(logs, meta, 11)
    case = meta["case"]
    if not case.startswith("reset-"):
        return fallback
    if not record.get("reset_pulses"):
        return [missing(r.name, "no scheduled reset pulse recorded") if case in ("reset-" + role, "reset-both") else r
                for role, r in zip(("gateway", "client"), fallback)]
    reset_client = meta.get("reset_client_id")
    if case in ("reset-client", "reset-both"):
        require(reset_client in nodes, "reset_client_id must name a captured Client")
    client_name = names[nodes.index(reset_client) + 1] if reset_client in nodes else None
    targets = {role: name for role, name in (("gateway", "gateway"), ("client", client_name))
               if case in ("reset-" + role, "reset-both")}
    pulses = {}
    for pulse in record["reset_pulses"]:
        name = pulse.get("role")
        start, end = pulse.get("started_monotonic_ns"), pulse.get("ended_monotonic_ns")
        if (name not in targets.values() or name in pulses or type(start) is not int
                or type(end) is not int or not 0 <= start <= end):
            return [check(r.name, False, "reset pulse records disagree with the run") if role in targets else r
                    for role, r in zip(("gateway", "client"), fallback)]
        pulses[name] = (start, end, pulse.get("scheduled_seconds"))
    if case == "reset-both" and len(pulses) == 2:
        (start_a, end_a, second_a), (start_b, end_b, second_b) = pulses.values()
        if second_a != second_b or max(start_a, start_b) > min(end_a, end_b):
            return [check(r.name, False, "Gateway and Client reset pulses did not overlap") for r in fallback]

    stamps = {}
    for name, events in logs.items():
        try:
            times = receipt_times(directory, record, name, streams[name], incomplete=incomplete)
        except (KeyError, OSError, ValueError):
            times = None
        if times is None or len(times) != len(events):
            return [missing(r.name, "serial receipt times are incomplete") if role in targets else r
                    for role, r in zip(("gateway", "client"), fallback)]
        stamps.update((id(row), time) for row, time in zip(events, times))

    def stamp(row):
        return stamps[id(row)]

    # Several lines in one serial chunk can share the BOOT receipt timestamp.
    positions = {id(row): position for events in logs.values() for position, row in enumerate(events)}
    spreads = [receipt_variation(events, stamps) for events in logs.values()]
    measured = [spread for spread in spreads if spread is not None]
    variation = max(measured, default=0)
    digits = max(0, min(1, 9 - len(str(max(0, variation - 1)))))
    uncertainty = (f"observed receipt variation <= {(variation + 999_999) // 1_000_000} ms"
                   if measured else "receipt variation NOT MEASURED")
    if len(measured) < len(logs):
        uncertainty += f" ({len(measured)}/{len(logs)} streams)"
    uncertainty += ", absolute serial delay unknown"

    boots = {name: select_events(events, "BOOT") for name, events in logs.items()}
    rx, vacant, _, beacons, sessions = span_gateway_events(logs["gateway"], 11)
    join_sessions = {session for session, *_ in rx} | {session for session, _ in beacons}
    only_session = next(iter(join_sessions)) if len(join_sessions) == 1 and not boots["gateway"] else None
    expected_sessions = 1 if case == "reset-client" else 2
    started_sessions = select_events(logs["gateway"], "V11_SESSION", "started")
    session_count = len(set(sessions) | {row["session"] for row in started_sessions})
    joined_keys = {(r["session"], r["frame_id"], r["slot"], r["node_id"], r["client_boot"]) for r in joined
                   if r["outcome"] == "received" and r["client_ack"] == "accepted"
                   and r["app_result"] in {"accepted", "persisted", "record_duplicate"}}
    receptions, sends, confirmations = {}, {}, defaultdict(list)
    client_streams = dict(zip(nodes, names[1:]))
    for node, name in client_streams.items():
        receptions[node] = [r for r in select_events(logs[name], "V11_BEACON_RX")
                            if r["result"] in {"accepted", "anchor_only"}]
        sent, acks = span_client_event_rows(logs[name], 11)
        sends[node] = list(sent.values())
        for key, tx in sent.items():
            full_key = (key[0] or only_session, *key[1:])
            if full_key in joined_keys:
                confirmations[node].append((full_key, tx, stamp(rx[full_key]), acks[key]))
        confirmations[node].sort(key=lambda item: (stamp(item[3]), stamp(item[1])))

    # A known Client opportunity is an assigned table slot. Open DATA can
    # confirm delivery before that Client has used its first eight opportunities.
    roster = defaultdict(list)
    for row in (*vacant.values(), *rx.values()):
        if int(row["slot"]) < SPAN_OPEN_BASE[11]:
            roster[row["source_id"]].append(row)
    gateway_pulse = pulses.get("gateway")
    first_beacon = new_session = None
    if gateway_pulse and len(boots["gateway"]) == 1 and stamp(boots["gateway"][0]) >= gateway_pulse[1]:
        first_beacon, new_session = span_reset_session(logs["gateway"], boots["gateway"][0])
    extra = sum(len(rows) for name, rows in boots.items() if name not in targets.values())
    baseline_end = min(start for start, _, _ in pulses.values())
    results = []
    for role, result in zip(("gateway", "client"), fallback):
        if role not in targets:
            results.append(result)
            continue
        name = targets[role]
        if name not in pulses:
            results.append(missing(result.name, "scheduled reset pulse not recorded"))
            continue
        _, end, _ = pulses[name]
        observed = [row for row in boots[name] if stamp(row) >= end]
        if extra or len(boots[name]) > 1 or len(observed) != len(boots[name]):
            results.append(check(result.name, False, f"{len(observed)} BOOT lines after pulse, "
                                 f"{len(boots[name]) - len(observed)} before pulse end on that stream, "
                                 f"{extra} on unpulsed streams. {uncertainty}"))
            continue
        if not observed:
            detail = f"no BOOT line after the reset pulse. {uncertainty}"
            results.append(missing(result.name, detail) if incomplete else check(result.name, False, detail))
            continue

        def elapsed(label, at):
            if at is None:
                return f"{label} NOT MEASURED"
            seconds = f"{(at - end) / 1e9:.{digits}f}"
            if not float(seconds):
                return f"{label} < {10 ** -digits:g} s"
            return f"{label} {seconds} s"

        boot = stamp(observed[0])
        boot_position = positions[id(observed[0])]

        def after_boot(row):
            return positions[id(row)] > boot_position

        detail = ["host receipt offsets from pulse end", elapsed("BOOT", boot)]
        if role == "gateway":
            detail.append(elapsed("Beacon TX", stamp(first_beacon) if first_beacon is not None else None))
        hold = None
        if role == "client":
            ceiling = next((int(row["payload_ceiling_bytes"]) for row in select_events(logs[name], "CONFIG")
                            if after_boot(row) and row.get("scope") == "loaded"
                            and "payload_ceiling_bytes" in row), None)
            if ceiling is None:
                ceiling = next((int(row["ceiling"]) for row in beacons.values()), None)
            if ceiling is not None:
                hold = span_client_hold_ns(meta["rf_profile"], ceiling)
                detail.append(f"profile hold {(hold + 999_999_999) // 1_000_000_000} s")
            else:
                detail.append("profile hold NOT MEASURED")
            first_data = next((row for row in sends[reset_client] if after_boot(row)), None)
            waits = [stamp(row) for row in select_events(logs[name], "V11_DATA_TX", "airtime_wait")
                     if after_boot(row) and (first_data is None or positions[id(row)] < positions[id(first_data)])]
            detail.append(elapsed("last startup airtime wait", max(waits)) if waits
                          else "no startup airtime wait logged")
        affected = nodes if role == "gateway" else [reset_client]
        recovered = failures = 0
        for node in affected:
            heard_rows = [row for row in receptions[node] if stamp(row) >= end
                          and (role == "gateway" or after_boot(row))]
            heard = next((stamp(row) for row in heard_rows
                          if gateway_pulse is None or row["boot_id"] == new_session), None)
            detail.append(elapsed(f"Client {node} Beacon RX", heard))
            if role == "client":
                detail.append(elapsed("DATA TX", stamp(first_data) if first_data is not None else None))
            before = [key for key, tx, received, ack in confirmations[node]
                      if max(stamp(tx), received, stamp(ack)) < baseline_end]
            old_sessions, old_boots = {key[0] for key in before}, {key[4] for key in before}
            after = [(key, received, stamp(ack)) for key, tx, received, ack in confirmations[node]
                     if min(stamp(tx), received, stamp(ack)) >= end and (heard is None or stamp(tx) >= heard)
                     and (gateway_pulse is None or key[0] == new_session and key[0] not in old_sessions)
                     and (role == "gateway" or after_boot(tx) and after_boot(ack) and key[4] not in old_boots)]
            detail.extend((elapsed("first confirmed DATA RX", after[0][1] if after else None),
                           elapsed("matching ACK", after[0][2] if after else None)))
            if not before:
                detail.append("confirmed sample before reset NOT MEASURED")
            ready = boot + (hold or 0) if case == "reset-client" else boot
            if not before or (case == "reset-client" and hold is None):
                continue
            eligible = {(row["session"], int(row["frame_id"]), int(row["slot"]))
                        for row in roster[str(node)]
                        if (anchor := beacons.get((row["session"], row["beacon_frame"]))) is not None
                        and stamp(anchor) >= ready and (gateway_pulse is None or row["session"] == new_session)}
            matched = [(key, anchor) for key, _, _ in after
                       if (anchor := beacons.get((key[0], rx[key]["beacon_frame"]))) is not None]
            ranks = [0 if stamp(anchor) < ready else
                     1 + sum(slot < (key[0], int(key[1]), int(key[2])) for slot in eligible)
                     for key, anchor in matched]
            if ranks and heard is not None:
                best = min(ranks)
                detail.append(f"confirmed by eligible opportunity {best}/{RECOVERY_TURNS} (runbook)" if best
                              else f"confirmed DATA used a slot announced before the {RECOVERY_TURNS}-opportunity count (runbook)")
                recovered += best <= RECOVERY_TURNS
                failures += best > RECOVERY_TURNS
            elif len(eligible) >= RECOVERY_TURNS:
                last = sorted(eligible)[RECOVERY_TURNS - 1]
                received_feedback = any(row["boot_id"] == last[0] and int(row["frame_id"]) > last[1]
                                        for row in heard_rows)
                # A missed Beacon can carry the feedback. A complete Client stream
                # that continues past its TX is also evidence that the window elapsed.
                client_events = logs[client_streams[node]]
                feedback_window_elapsed = not incomplete and client_events and any(
                    session == last[0] and int(frame) > last[1] and stamp(beacon) < stamp(client_events[-1])
                    for (session, frame), beacon in beacons.items())
                if received_feedback or feedback_window_elapsed:
                    detail.append(f"no confirmation in the first {RECOVERY_TURNS} eligible opportunities (runbook)")
                    failures += 1
        detail.append(f"{session_count}/{expected_sessions} Gateway sessions")
        detail.append(uncertainty)
        text = ", ".join(detail)
        if failures or session_count > expected_sessions:
            results.append(check(result.name, False, text))
        elif recovered == len(affected) and session_count == expected_sessions and len(pulses) == len(targets):
            results.append(check(result.name, True, text))
        else:
            results.append(missing(result.name, text))
    return results


def recovery_checks(directory, record, logs, streams, meta, names, nodes, frames, confirmed, profile, *, incomplete=False):
    results = []
    reset_client = meta.get("reset_client_id")
    if meta["case"] in ("reset-client", "reset-both"):
        require(reset_client in nodes, "reset_client_id must name a captured Client")
    gateway_sessions = {key[0] for key in frames}
    beacon_stamps = {}
    boot_events = {}
    for name, events in logs.items():
        if meta["evidence"] == "PHYSICAL" and meta["case"].startswith("reset-"):
            times = receipt_times(directory, record, name, streams[name], incomplete=incomplete)
            if times is None:
                return [missing(f"{role}_reset_recovery", "serial receipt times are incomplete")
                        for role in ("gateway", "client")]
        else:
            # HOST reset fixtures use the LinkPair shared clock.
            times = [int(row.get("uptime_us", "0")) * 1000 for row in events]
        boot_events[name] = [time for row, time in zip(events, times) if row.get("event") == "BOOT"]
        if name == "gateway":
            beacon_stamps = {(row["boot_id"], row["frame_id"]): time for row, time in zip(events, times)
                             if row.get("event") == "V8_BEACON_TX" and row.get("result") == "started"}
    for target, name in (("gateway", "gateway"),
                         ("client", names[nodes.index(reset_client) + 1] if reset_client in nodes else None)):
        criterion = target + "_reset_recovery"
        if meta["case"] not in ("reset-" + target, "reset-both"):
            unexpected = sum(len(boot_events[n]) for n in logs if (n == "gateway") == (target == "gateway"))
            # In-run boots are always unexpected on the unscheduled side.
            results.append(check(criterion, False, f"{unexpected} unexpected BOOT events") if unexpected
                           else missing(criterion, "reset was not scheduled in this run"))
            continue
        affected = nodes if target == "gateway" else [reset_client]
        unexpected = (sum(len(boot_events[n]) for n in names[1:] if n != name)
                      if target == "client" else 0)
        boots = boot_events[name]
        recovered = []
        if len(boots) == 1:
            for node in affected:
                # Captures begin after initial boot. Allow an optional full
                # profile hold before evaluating the first roster opportunities.
                ready = boots[0]
                if target == "client" and meta["case"] != "reset-both":
                    ready += duty_restart_hold_us(profile) * 1000
                before = {key for key in confirmed if int(key[2]) == node
                          and beacon_stamps[key[:2]] < boots[0]}
                available = [key for key, rows in frames.items() if beacon_stamps[key] >= ready
                             and any(int(row["source_id"]) == node for row in rows)]
                first = available[:RECOVERY_TURNS]
                hit = {key for key in confirmed if int(key[2]) == node and key[:2] in first}
                identity = (any(key[0] not in {old[0] for old in before} for key in hit) if target == "gateway"
                            else any(key[3] not in {old[3] for old in before} for key in hit))
                if before and hit and identity:
                    recovered.append(node)
        success = (len(boots) == 1 and not unexpected and len(recovered) == len(affected)
                   and len(gateway_sessions) == (2 if meta["case"] in ("reset-gateway", "reset-both") else 1))
        results.append(check(criterion, success, f"{len(boots)} expected-stream boots, {unexpected} extra Client boots, "
                             f"{len(recovered)}/{len(affected)} recovered within {RECOVERY_TURNS} eligible roster turns"))
    return results


def instruments(path, names, profile, logs=None):
    labels = ("current_supply", "conducted_power", "timing_probes")
    if path is None:
        return [missing(label, "instrument summary CSV absent") for label in labels]
    rows = read_csv(path, INSTRUMENT_COLUMNS)
    require(sorted(row["stream"] for row in rows) == sorted(names), "instrument CSV must cover each stream once")
    errors = Counter()
    for row in rows:
        d = {key: Decimal(row[key]) for key in INSTRUMENT_COLUMNS[1:]}
        require(all(value.is_finite() for value in d.values()), "nonfinite instrument value")
        role = "gateway" if row["stream"] == "gateway" else "client"
        errors["current_supply"] += int(not (d["supply_v_min"] > 0 and d["supply_capacity_ma"] >= 500
                                             and 0 < d["idle_ma"] <= d["tx_ma"] <= d["supply_capacity_ma"]))
        eirp = d["conducted_dbm_max"] + d["antenna_gain_dbi"] - d["feeder_loss_db"]
        same_setup = True
        if logs is not None:
            stream = logs[row["stream"]]
            requested = {Decimal(item["tx_power_dbm"]) for item in select_events(stream, "CONFIG")
                         if item.get("scope") == "loaded"}
            site = {(Decimal(item["antenna_gain_ddbi"]), Decimal(item["feeder_loss_ddb"]))
                    for item in select_events(stream, "RF_PROFILE")}
            same_setup = (requested == {d["requested_dbm"]}
                          and site == {(d["antenna_gain_dbi"] * 10, d["feeder_loss_db"] * 10)})
        errors["conducted_power"] += int(not same_setup or d["conducted_dbm_max"] > d["requested_dbm"] + 1
                                         or eirp * 10 > profile["eirp_ddbm"][role])
        errors["timing_probes"] += int(not (0 < d["retune_us_max"] < 20_000
                                          and 0 < d["turnaround_us_max"] <= 80_000 - d["retune_us_max"]
                                          and 0 < d["rearm_us_max"] <= 80_000
                                          and abs(d["relative_drift_ppm"]) * 15 <= 1000))
    return [check(label, errors[label] == 0, f"{errors[label]} of {len(rows)} boards outside bounds")
            for label in labels]


def a4_limits(limits, spacing_ms):
    """A Client reports LINK_LOST after three Beacons at the last spacing it saw, at least 120 s. One frame is added."""
    latest = max(120_000, 3 * spacing_ms) + PERIOD_US // 1000
    return limits | {"outage_ms": (latest, None), "latest_client_link_lost_ms": (0, latest)}


def last_beacon_us(limit_us, periods):
    """MulticlientLink::lastBeaconUs: what a Client waits after its threshold, so that a Beacon on air can still end."""
    tolerance = FRAME_LAUNCH_US + RETUNE_US + limit_us * span.DRIFT_PPM // 10**6
    return tolerance + periods * FRAME_LAUNCH_US + span.airtime_us(span.PACKET_LIMIT, span.Phy(sf=span.BEACON_SF))


def span_a4_limits(observed, profile_name):
    period_ms = span.FRAME_US // 1000
    air = span.airtime_us(span.PACKET_LIMIT, span.Phy(sf=span.BEACON_SF))
    rules = access_rules(profile_name, True)
    full_spacing = max(span.MIN_FRAMES, *(span_spacing(air, rule) for rule in rules)) * period_ms
    observed_spacing = observed["beacon_spacing_ms"] or full_spacing
    last_span_ms = observed["last_span_frames"] * period_ms
    threshold_ms = max(60_000, LINK_LOST_BEACONS * min(observed_spacing, full_spacing), LINK_LOST_BEACONS * last_span_ms)
    # The operator polls health once per frame or faster, so the first line with the state comes at most one frame after it.
    latest_ms = threshold_ms + Decimal(last_beacon_us(threshold_ms * 1000, LINK_LOST_BEACONS)) / 1000 + period_ms
    return SPAN_A4_LIMITS | {"outage_ms": (latest_ms, None),
                             "latest_client_link_lost_ms": (threshold_ms, latest_ms)}


def reliability_checks(path, *, wire=8, profile=None, static_tdma=False):
    limits_by_case = RELIABILITY_LIMITS if wire == 8 else RELIABILITY_LIMITS | {"A4": SPAN_A4_LIMITS}
    observed = defaultdict(dict)
    if path is not None:
        for row in read_csv(path, RELIABILITY_COLUMNS):
            case, metric = row["case"], row["metric"]
            require(case in limits_by_case and metric in limits_by_case[case]
                    and metric not in observed[case], "unknown or repeated Operations evidence field")
            observed[case][metric] = nonnegative(row["value"])
    for case, limits in limits_by_case.items():
        name = "operations_" + case
        if static_tdma and case in {"A3", "A4", "A5"}:
            yield not_applicable(name, "criterion assumes managed delivery or a Beacon-assigned schedule")
            continue
        if case not in observed:
            yield missing(name, "dedicated fault fixture evidence absent")
            continue
        if case == "A4" and "beacon_spacing_ms" in observed[case]:
            if wire == 8:
                limits = a4_limits(limits, observed[case]["beacon_spacing_ms"])
            elif "last_span_frames" in observed[case]:
                limits = span_a4_limits(observed[case], profile)
        failures = []
        for metric, (minimum, maximum) in limits.items():
            value = observed[case].get(metric)
            if value is None:
                failures.append(f"{metric} missing")
            elif value < minimum or (maximum is not None and value > maximum):
                upper = str(maximum) if maximum is not None else "unbounded"
                failures.append(f"{metric}={value}, expected [{minimum}, {upper}]")
        yield check(name, not failures, "; ".join(failures) or f"all {len(limits)} Operations limits met")


def age_area(start, stop, freshest, arrivals, period):
    """Integrate the age and time over two periods on one powered interval."""
    area = over = 0
    last = start
    for rx, generated in arrivals:
        area += (rx - last) * (last - freshest + (rx - last) / 2)
        over += max(0, rx - max(last, freshest + 2 * period))
        freshest, last = max(freshest, generated), rx
    area += (stop - last) * (last - freshest + (stop - last) / 2)
    over += max(0, stop - max(last, freshest + 2 * period))
    return area, over


def age_check(path, nodes, meta):
    if path is None:
        return missing("b13_sample_age", "P1 application generation and delivery ledger absent")
    require(meta["case"] == "mixed", "P1 age ledger belongs to a mixed run")
    groups = defaultdict(list)
    errors = 0
    for row in read_csv(path, AGE_COLUMNS):
        node = int(row["node_id"])
        period, rx, generated = (Decimal(row[key]) for key in ("period_s", "rx_s", "generated_s"))
        require(all(value.is_finite() for value in (period, rx, generated))
                and node in nodes and 0 < period and generated <= rx and row["sample_id"], "invalid P1 delivery")
        groups[node].append((rx, generated, period, row["sample_id"]))
    summaries = []
    observation = meta.get("mixed_observation_seconds", 2700)
    require(type(observation) is int and observation >= 2700, "invalid P1 observation duration")
    start, stop = 900, 900 + observation
    for node in nodes:
        events = sorted(groups[node])
        periods = {event[2] for event in events}
        ids = [event[3] for event in events]
        if len(periods) != 1 or len(set(ids)) != len(ids):
            errors += 1
            continue
        warmup = [generated for rx, generated, _, _ in events if rx <= start]
        if not warmup or not any(start < rx <= stop for rx, *_ in events):
            errors += 1
            continue
        period = periods.pop()
        measured = [(rx, generated) for rx, generated, _, _ in events if start < rx <= stop]
        area, over = age_area(start, stop, max(warmup), measured, period)
        normalized = area / ((stop - start) * period)
        above = over / (stop - start)
        summaries.append(f"ID {node}: normalized age {normalized:.3f}, over twice period {above:.2%}")
    return check("b13_sample_age", not errors,
                 f"{errors} incomplete or duplicate-ID Client ledgers"
                 + (", " + ", ".join(summaries) if summaries else ""))


def score_capture(directory, joined_path, timing_path=None, instrument_path=None, reliability_path=None, age_path=None,
                  timebase_path=None, *, allow_incomplete=False, static_plan=None):
    record = json.loads((directory / "capture.json").read_text(encoding="utf-8-sig"))
    meta = record["operator_metadata"]
    nodes, profile = requested_configuration(meta)
    names = stream_names(nodes)
    window = None
    if allow_incomplete and record["state"] in INCOMPLETE_STATES:
        streams, seconds, requested = incomplete_logs(directory, record, names)
        window = (seconds, requested)
    else:
        streams = load_capture(directory, record, names)
    lines, logs, cut, damaged = parse_logs(streams)
    clients = [lines[name] for name in names[1:]]
    wire = capture_wire(lines["gateway"], clients)
    joined = read_csv(joined_path, COLUMNS)
    computed_join = join(record["run_id"], lines["gateway"], clients)
    results = [check("capture_join", bool(joined) and joined == computed_join,
                     f"{len(joined)} rows compared with a fresh join of the raw streams")]
    results.append(config_check(logs, meta, nodes, profile, wire))
    results.append(line_check(cut, damaged))
    results.append(privacy(lines, cut + damaged))
    if meta["scheduler"] == "static_tdma":
        require(wire == 11, "static TDMA needs wire v11")
        results.extend(static_results(logs, computed_join, nodes, meta, timing_path, timebase_path, static_plan))
        results.extend(instruments(instrument_path, names, profile, logs if meta["evidence"] == "PHYSICAL" else None))
        results.extend(reliability_checks(reliability_path, wire=wire, profile=meta["rf_profile"], static_tdma=True))
        results.append(age_check(age_path, nodes, meta))
        return meta["evidence"], results, window
    if wire >= 9:
        results.extend(span_results(logs, computed_join, nodes, meta, timing_path, timebase_path, wire))
        if wire == 11:
            results.extend(span_recovery_checks(directory, record, logs, streams, meta, names, nodes,
                                                computed_join, incomplete=window is not None))
        else:
            results.extend(unclocked_span_recovery(logs, meta, wire))
        results.extend(instruments(instrument_path, names, profile, logs if meta["evidence"] == "PHYSICAL" else None))
        results.extend(reliability_checks(reliability_path, wire=wire, profile=meta["rf_profile"]))
        results.append(age_check(age_path, nodes, meta))
        return meta["evidence"], results, window
    frames, beacons, apps, orphan = gateway_frames(logs["gateway"])
    complete, holes = completed_frames(frames, beacons, logs["gateway"])
    repeats = {(row["session"], row["frame_id"], row["node_id"], row["client_boot"]) for row in computed_join
               if row["app_result"] == "record_duplicate" and row["fresh"] == "0"}
    delivery, duplicate, confirmed = delivery_checks(complete, apps, orphan, logs, names, nodes, repeats)
    results.extend((delivery, duplicate, revisit_check(complete, nodes, meta, holes)))
    transmissions = tx_events(logs)
    serial, slots, probes = slot_checks(logs, transmissions, complete, timing_path)
    accounted, measured = airtime_checks(logs, transmissions, probes, profile)
    if meta["evidence"] == "PHYSICAL":
        measured = physical_airtime_evidence(measured, probes, timebase_path)
    results.extend((serial, slots, accounted, measured))
    results.extend(recovery_checks(directory, record, logs, streams, meta, names, nodes, complete, confirmed, profile,
                                   incomplete=window is not None))
    results.extend(instruments(instrument_path, names, profile, logs if meta["evidence"] == "PHYSICAL" else None))
    results.extend(reliability_checks(reliability_path))
    results.append(age_check(age_path, nodes, meta))
    return meta["evidence"], results, window


def evaluate(directory, joined_path, timing_path=None, instrument_path=None, reliability_path=None, age_path=None,
             timebase_path=None, *, allow_incomplete=False, static_plan=None):
    evidence, results, _ = score_capture(directory, joined_path, timing_path, instrument_path, reliability_path,
                                         age_path, timebase_path, allow_incomplete=allow_incomplete, static_plan=static_plan)
    return evidence, results


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("capture", type=Path)
    parser.add_argument("joined_csv", type=Path)
    parser.add_argument("--timing", type=Path, help="common-clock P3 TX probe CSV with optional RF envelope columns")
    parser.add_argument("--timebase", type=Path, help="common acquisition markers for physical duty scoring")
    parser.add_argument("--instruments", type=Path, help="per-board supply, RF power and timing summary CSV")
    parser.add_argument("--reliability", type=Path, help="A1–A8 numeric fault fixture evidence CSV")
    parser.add_argument("--deliveries", type=Path, help="P1 application sample generation and delivery CSV")
    parser.add_argument("--static-plan", type=Path, help="exact generated plan header used for static TDMA")
    parser.add_argument("--allow-incomplete", action="store_true", help="score a recoverable prefix, always exit nonzero")
    args = parser.parse_args(argv)
    try:
        evidence, results, window = score_capture(args.capture, args.joined_csv, args.timing, args.instruments,
                                                   args.reliability, args.deliveries, args.timebase,
                                                   allow_incomplete=args.allow_incomplete, static_plan=args.static_plan)
    except MixedWireVersions as exc:
        print(f"FAIL          input                 {exc}")
        return 2
    except (OSError, ValueError, KeyError, IndexError, TypeError, csv.Error, DecimalException) as exc:
        # Raw captures can contain leaked material. Do not print the input line or value.
        print(f"FAIL          input                 Invalid or incomplete evidence ({type(exc).__name__})")
        return 2
    print(f"Evidence: {evidence}")
    for result in results:
        print(f"{result.status:13} {result.name:21} {result.detail}")
    if window is not None:
        print(f"INCOMPLETE capture: scored {window[0]} s of {window[1]} s")
        return 1
    return int(any(result.status in ("FAIL", "BLOCKED") for result in results))


if __name__ == "__main__":
    raise SystemExit(main())
