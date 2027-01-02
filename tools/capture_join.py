# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Join one capture directory into CSV rows for DATA.

Wire v9, v10 and v11 produce one row per logged Client TX start. Open slot IDs
are 128 through 159 in v9 and 216 through 247 since v10. An unknown outcome lacks Gateway evidence for that attempt.
Wire v8 produces one row per Gateway table slot for historical captures.
"""
import argparse
from collections import Counter, defaultdict
import csv
import hashlib
import json
from pathlib import Path
import re
import sys

try:
    from .model_span_frame import (FRAME_US, GROUP_SLOTS, MAX_FRAMES, MAX_FRAME_SLOTS, MAX_SLOTS, MIN_FRAMES,
                                   RESCUE_EVERY, RESCUE_SF)
except ImportError:
    from model_span_frame import (FRAME_US, GROUP_SLOTS, MAX_FRAMES, MAX_FRAME_SLOTS, MAX_SLOTS, MIN_FRAMES,
                                   RESCUE_EVERY, RESCUE_SF)

COLUMNS = ("run_id", "session", "frame_id", "slot", "slots", "node_id", "client_boot", "data_sf", "outcome",
           "app_result", "client_tx", "client_ack", "fresh", "next_sample", "spare", "rssi_dbm", "snr_db", "segment")
SLOT_FIELDS = {"session", "frame_id", "slot", "slots", "source_id", "client_boot", "sf", "outcome", "next", "spare",
               "sweep", "snr", "confirmed", "fresh", "stream", "record"}
SPAN_OPEN_BASE = {9: MAX_SLOTS, 10: GROUP_SLOTS, 11: GROUP_SLOTS}
CUT_LINE = ",capture=cut"  # capture_bench.py ends a line with it when the port closed in the middle.
COUNTED_BEACONS, WARMUP_BEACONS = 120, 20  # Two-board conformance test: Beacons of a run, and those before the count.
ROM_TEXT = "ESP-ROM:"  # Start of the ROM banner. After a reset it continues the line that the reset cut.
OUTCOMES = {"received", "silent", "not_heard"}
BENCH_PREFIX = re.compile(r"^LOG \d+ \d+ ")


def fields(line):
    """Parse key=value pairs and reject conflicting field identities."""
    result = {}
    for item in BENCH_PREFIX.sub("", line.strip()).split(","):
        if "=" in item:
            key, value = item.split("=", 1)
            if key in result:
                raise ValueError("duplicate log field")
            result[key] = value
    return result


def gateway_rows(lines):
    """V8_SLOT rows, each with the V8_DATA_RX that its slot accepted."""
    rows, seen, segments, received = [], set(), {}, None
    for line in lines:
        if "event=BOOT," in line:
            received = None
        elif "event=V8_DATA_RX," in line:
            received = fields(line)
        elif "event=V8_SLOT," in line:
            f = fields(line)
            if not SLOT_FIELDS <= f.keys() or f["outcome"] not in OUTCOMES:
                raise ValueError("incomplete V8_SLOT")
            identity = (f["session"], f["frame_id"], f["slot"])
            if identity in seen:
                raise ValueError("duplicate V8_SLOT")
            seen.add(identity)
            segments.setdefault(f["session"], len(segments) + 1)
            f["rx"] = {}
            if f["outcome"] == "received":
                if (received is None or received["frame_id"] != f["frame_id"] or received["sequence"] != f["slot"]
                        or received["source_id"] != f["source_id"] or received.get("boot_id") != f["client_boot"]):
                    raise ValueError("V8_SLOT without its V8_DATA_RX")
                f["rx"] = received
            received = None
            rows.append(f)
    return rows, segments


def client_events(lines):
    """Sent slots, ACK results and heard Beacons, all keyed by Gateway session."""
    sent, acks, heard, session = set(), {}, set(), None
    for line in lines:
        if "event=BOOT," in line:
            session = None
        elif "event=V8_BEACON_RX," in line:
            f = fields(line)
            session = f["boot_id"]
            heard.add((session, f["frame_id"], f["node_id"]))
        elif "event=V8_DATA_TX," in line or "event=V8_ACK," in line:
            f = fields(line)
            key = (session, f["frame_id"], f["sequence"], f["node_id"], f["boot_id"])
            if "event=V8_ACK," in line:
                acks[key] = f["result"]
            elif f["result"] == "started":
                sent.add(key)
    return sent, acks, heard


def join_v8(run_id, gateway_lines, client_logs):
    rows, segments = gateway_rows(gateway_lines)
    sent, acks, nodes = defaultdict(set), {}, set()
    for lines in client_logs:
        s, a, h = client_events(lines)
        for session, frame, slot, node, boot in s:
            sent[(session, frame, slot, node)].add(boot)
        acks.update(a)
        nodes.update(node for *_, node in h)
    output = []
    for row in rows:
        node, key = row["source_id"], (row["session"], row["frame_id"], row["slot"], row["source_id"])
        boots = sent.get(key, set())
        boot = row["client_boot"] if row["outcome"] == "received" else next(iter(boots)) if len(boots) == 1 else "unknown"
        client_sent = boot in boots
        client_unknown = node not in nodes or (boot == "unknown" and len(boots) > 1)
        output.append({
            "run_id": run_id, "session": row["session"], "frame_id": row["frame_id"], "slot": row["slot"],
            "slots": row["slots"], "node_id": node, "client_boot": boot, "data_sf": row["sf"],
            "outcome": row["outcome"], "app_result": row["rx"].get("result", "none"),
            "client_tx": "unknown" if client_unknown else "yes" if client_sent else "no",
            "client_ack": acks.get((*key, boot), "none" if client_sent else "unknown" if client_unknown else "no_data"),
            "fresh": row["fresh"], "next_sample": row["next"], "spare": row["spare"],
            "rssi_dbm": row["rx"].get("rssi_dbm", "N/A"), "snr_db": "N/A" if row["snr"] == "nan" else row["snr"],
            "segment": str(segments[row["session"]]),
        })
    return output


def span_gateway_events(events, wire, *, static_tdma=False):
    """Index authenticated receptions, unanswered table slots and closed open parts."""
    rx, slots, opens, beacons, segments = {}, {}, {}, {}, {}
    for row in events:
        event = row.get("event")
        if event == f"V{wire}_BEACON_TX" and row.get("result") == "sent":
            if wire >= 11 and not static_tdma:
                rescue_interval(row)
            values = beacons
            key = (row["session"], row["frame_id"])
        elif event == f"V{wire}_DATA_RX":
            values = rx
            key = tuple(row[k] for k in ("session", "frame_id", "slot", "source_id", "client_boot"))
        elif event == f"V{wire}_SLOT":
            values = slots
            key = tuple(row[k] for k in ("session", "frame_id", "slot", "source_id"))
            if row["result"] not in {"unanswered", "not_heard"}:
                raise ValueError(f"invalid {event} result")
        elif event == f"V{wire}_OPEN":
            values = opens
            key = (row["session"], row["frame_id"])
        else:
            continue
        if key in values:
            raise ValueError(f"duplicate {event}")
        values[key] = row
        segments.setdefault(key[0], str(len(segments) + 1))
    return rx, slots, opens, beacons, segments


def span_client_events(lines, wire):
    events = ("BOOT", f"V{wire}_BEACON_RX", f"V{wire}_DATA_TX", f"V{wire}_ACK")
    return span_client_event_rows((fields(line) for line in lines
                                   if any(f"event={event}," in line for event in events)), wire)


def span_client_event_rows(rows, wire):
    """DATA uses the last heard Gateway session and its own DATA frame number."""
    sent, acks, session = {}, {}, None
    for row in rows:
        event = row.get("event")
        if event == "BOOT":
            session = None
        elif event == f"V{wire}_BEACON_RX" and row["result"] in {"accepted", "anchor_only"}:
            session = row["boot_id"]
        elif event == f"V{wire}_ACK" or (event == f"V{wire}_DATA_TX" and row["result"] == "started"):
            key = (row.get("session", session), *(row[k] for k in ("frame_id", "sequence", "source_id", "boot_id")))
            values = sent if event == f"V{wire}_DATA_TX" else acks
            if key in values:
                raise ValueError(f"duplicate {event}")
            values[key] = row
    return sent, acks


class InvalidRescueInterval(ValueError):
    pass


def rescue_interval(beacon):
    try:
        every = int(beacon.get("rescue_every", RESCUE_EVERY))
    except ValueError:
        raise InvalidRescueInterval("invalid Beacon rescue interval") from None
    if every <= 0:
        raise InvalidRescueInterval("invalid Beacon rescue interval")
    return every


def rescue_frame(wire, beacon, frame):
    """Whether an Adaptive Gateway has the rescue slot in this frame, by its last Beacon."""
    return wire == 10 and frame % 7 == 0 or wire >= 11 and frame % rescue_interval(beacon) == 0


def span_open_slot_logged(wire, slot, count, rescue=False):
    base = SPAN_OPEN_BASE[wire]
    reserved = 1 if rescue else 2
    first_reserved = base + MAX_FRAME_SLOTS - 2
    return reserved <= count <= MAX_FRAME_SLOTS - (2 - reserved) and (
        base <= slot < base + count - reserved or first_reserved <= slot < first_reserved + reserved
    )


def join_span(run_id, gateway_lines, client_logs, wire):
    gateway_events = [fields(line) for line in gateway_lines
                      if f"event=V{wire}_" in line or "event=SCHEDULE_CONFIG," in line]
    static_tdma = wire == 11 and any(row.get("scheduler") == "static_tdma" for row in gateway_events
                                     if row.get("event") == "SCHEDULE_CONFIG")
    rx, slots, opens, beacons, segments = span_gateway_events(gateway_events, wire, static_tdma=static_tdma)
    adaptive = any(row.get("scheduler") == "adaptive" for row in gateway_events
                   if row.get("event") == "SCHEDULE_CONFIG")
    open_base = SPAN_OPEN_BASE[wire]
    open_rx = Counter()
    for session, frame, slot, _, _ in rx:
        if int(slot) >= open_base:
            open_rx[session, frame] += 1
    # Frame IDs can repeat after a Gateway restart. Without a Gateway BOOT in the capture there is one
    # session, so a DATA_TX logged before the Client heard a Beacon can only belong to it.
    sessions = {session for session, *_ in rx} | {session for session, _ in beacons}
    only_session = (next(iter(sessions)) if not static_tdma and len(sessions) == 1
                    and not any("event=BOOT," in line for line in gateway_lines) else None)
    output, seen = [], set()
    for lines in client_logs:
        sent, acks = span_client_events(lines, wire)
        for original, tx in sent.items():
            session, frame, slot, node, boot = original
            if session is None:
                session = only_session
            key = (session, frame, slot, node, boot)
            if key in seen:
                raise ValueError(f"duplicate V{wire}_DATA_TX across Client logs")
            seen.add(key)
            reception, table = rx.get(key, {}), slots.get(key[:-1], {})
            is_open = int(slot) >= open_base
            opened = opens.get((session, frame), {}) if is_open else {}
            beacon = beacons.get((session, (reception or table).get("beacon_frame")), {})
            rescue = not static_tdma and is_open and rescue_frame(wire, beacon or beacons.get((session, opened.get("beacon_frame")), {}), int(frame)) and (
                adaptive or int(tx["sf"]) == RESCUE_SF)
            open_lost = (opened and span_open_slot_logged(wire, int(slot), int(opened["slots"]), rescue)
                         and opened.get("authenticated") == str(open_rx[session, frame]))
            outcome = "received" if reception else table.get("result", "lost_open" if open_lost else "unknown")
            output.append({
                "run_id": run_id, "session": session or "unknown", "frame_id": frame, "slot": slot,
                "slots": "unknown" if static_tdma else (opened if is_open else beacon).get("slots", "unknown"), "node_id": node,
                "client_boot": boot, "data_sf": tx["sf"], "outcome": outcome,
                "app_result": reception.get("result", "none"), "client_tx": "yes",
                "client_ack": ("not applicable" if static_tdma else
                               acks.get(original, {}).get("result", "unknown") if session is not None else "unknown"),
                "fresh": reception.get("fresh", "unknown"), "next_sample": reception.get("next", "unknown"),
                "spare": "0" if is_open else table.get("spare", "unknown"),
                "rssi_dbm": reception.get("rssi_dbm", "N/A").replace("nan", "N/A"),
                "snr_db": reception.get("snr_db", "N/A").replace("nan", "N/A"),
                "segment": segments.get(session, "unknown"),
            })
    return output


def listening_spans(events, wire, adaptive):
    """Spans of an Adaptive Gateway that listened for the old frame grid and wrote no slot line (ADR-124).

    Only the first Beacon of a session above 1 can have one, because no Client sends before its second Beacon. The
    capture shows the start of the session by its V11_SESSION line, or, if the port opened after that line, by a link
    status with frame 0 before the first Beacon (ERR-315).
    """
    if wire < 11 or not adaptive:
        return set()
    begun, first, used, unsent = set(), {}, set(), False
    for row in events:
        event = row.get("event")
        if event == f"V{wire}_SESSION" and row.get("result") == "started":
            begun.add(row["session"])
        elif event == f"V{wire}_LINK_STATUS":
            unsent = row.get("frame") == "0"
        elif event == f"V{wire}_BEACON_TX" and row.get("result") == "sent":
            if unsent and row["session"] not in first:
                begun.add(row["session"])
            unsent = False
            first.setdefault(row["session"], row["frame_id"])
        elif event in (f"V{wire}_SLOT", f"V{wire}_DATA_RX", f"V{wire}_OPEN"):
            used.add((row["session"], row["beacon_frame"]))
    return {(session, frame) for session, frame in first.items()
            if session in begun and int(session) > 1 and (session, frame) not in used}


def slot_count(gateway_lines, node):
    """Table slots of one Client in Beacons 21 to 120 of the first Gateway session of a log.

    Returns the slots for each of these 100 Beacons. The spans of all 120 must be complete: an open summary for each
    frame and one result for each table slot that the Beacon announced. A lost line is no slot of another Client. A Beacon
    that is lost with its whole span shows only as a gap in the frame numbers.
    """
    wire = capture_wire(gateway_lines, [])
    if wire < 10:
        raise ValueError("the slot count needs a capture of wire v10 or v11")
    events = [fields(line) for line in gateway_lines
              if f"event=V{wire}_" in line or "event=SCHEDULE_CONFIG," in line or "event=STATUS," in line or "event=AIRTIME," in line]
    if any(row.get("scheduler") == "static_tdma" for row in events):
        raise ValueError("Beacon table slot counts are not applicable to static TDMA")
    adaptive = any(row.get("scheduler") == "adaptive" for row in events)
    sent = [(i, row) for i, row in enumerate(events) if row.get("event") == f"V{wire}_BEACON_TX" and row.get("result") == "sent"]
    session = sent[0][1]["session"] if sent else None
    sent = [(i, row) for i, row in sent if row["session"] == session]
    if len(sent) < COUNTED_BEACONS:
        raise ValueError(f"need {COUNTED_BEACONS} Beacons of the first Gateway session, the log has {len(sent)}")
    end = sent[COUNTED_BEACONS - 1][0]
    sent = [row for _, row in sent[:COUNTED_BEACONS]]
    dropped = [(i, int(row["log_dropped"])) for i, row in enumerate(events) if row["event"] == "STATUS"]
    if any(count for _, count in dropped):
        raise ValueError(f"the board dropped {max(count for _, count in dropped)} log lines")
    if not any(i > end for i, _ in dropped):
        raise ValueError("no STATUS line with log_dropped follows the counted Beacons")
    closed, results, slots = defaultdict(set), defaultdict(list), Counter()
    for row in events:
        if row.get("session") != session:
            continue
        if row["event"] == f"V{wire}_OPEN":
            closed[row["beacon_frame"]].add(int(row["frame_id"]))
        elif row["event"] in (f"V{wire}_DATA_RX", f"V{wire}_SLOT") and int(row["slot"]) < SPAN_OPEN_BASE[wire]:
            results[row["beacon_frame"]].append((int(row["slot"]), int(row["frame_id"])))
            slots[row["beacon_frame"]] += row["source_id"] == str(node)
    known, first, last = {row["frame_id"] for row in sent}, int(sent[0]["frame_id"]), int(sent[-1]["frame_id"])
    for frame in (*closed, *results):
        if first <= int(frame) <= last and frame not in known:
            raise ValueError(f"the line of the Beacon at frame {frame} is missing")
    for row in sent:
        if not (MIN_FRAMES <= int(row["frames"]) <= MAX_FRAMES and 0 <= int(row["slots"]) <= SPAN_OPEN_BASE[wire]):
            raise ValueError(f"the Beacon at frame {row['frame_id']} is outside the limits of wire v{wire}")
    # A Beacon starts at the end of the span before it, or when the 1 % limit of a duty-cycle profile permits it.
    limited = any(row["event"] == "AIRTIME" and row.get("limited") == "1" for row in events)
    distances = [int(after["frame_id"]) - int(row["frame_id"]) for row, after in zip(sent, sent[1:])]
    for row, distance in zip(sent, distances):
        pace = max(int(row["frames"]), -(-int(row["airtime_us"]) * 100 // FRAME_US) if limited else 0)
        if distance - pace >= min(distances):
            raise ValueError(f"after the Beacon at frame {row['frame_id']} there is room for one more, so its lines can be lost")
    listening = listening_spans(events, wire, adaptive)
    for row in sent:
        if (session, row["frame_id"]) in listening:
            continue
        frames = range(int(row["frame_id"]), int(row["frame_id"]) + int(row["frames"]))
        found = results[row["frame_id"]]
        if closed[row["frame_id"]] != set(frames):
            raise ValueError(f"the span at frame {frames[0]} is incomplete")
        # The slot numbers run over the whole span.
        if sorted(slot for slot, _ in found) != list(range(int(row["slots"]))) or any(frame not in frames for _, frame in found):
            raise ValueError(f"the span at frame {frames[0]} is incomplete: its results do not match its {row['slots']} table slots")
    return [slots[row["frame_id"]] for row in sent[WARMUP_BEACONS:]]


class MixedWireVersions(ValueError):
    def __init__(self):
        super().__init__("capture contains more than one wire version")


def capture_wire(gateway_lines, client_logs):
    versions = {int(match[1]) for lines in (gateway_lines, *client_logs) for line in lines
                if (match := re.search(r"(?:^|[ ,])event=V(8|9|10|11)_", line))}
    if len(versions) > 1:
        raise MixedWireVersions()
    return next(iter(versions), 8)


def join(run_id, gateway_lines, client_logs):
    wire = capture_wire(gateway_lines, client_logs)
    if wire == 8:
        return join_v8(run_id, gateway_lines, client_logs)
    return join_span(run_id, gateway_lines, client_logs, wire)


def log_lines(raw):
    """Usable lines of a log, the lines that a reset, a closed port or the end cut, and those with damaged bytes.

    A cut or damaged line is no evidence. The caller reports how many there are.
    """
    lines, cut, damaged = [], [], []
    for line in raw.decode("utf-8", errors="replace").splitlines(keepends=True):
        text = line.rstrip("\r\n")
        before = text.partition(ROM_TEXT)[0] if ROM_TEXT in text else ""
        if not line.endswith("\n") or text.endswith(CUT_LINE) or before.strip("\ufffd\0 "):
            cut.append(text)
        elif "\ufffd" in text and "=" in text:
            damaged.append(text)
        else:
            lines.append(text)
    return lines, cut, damaged


INCOMPLETE_STATES = {"RUNNING", "INTERRUPTED"}


def journal_prefix(directory, info, name, bytes_needed):
    """Chunk ends and receipt times up to the byte limit, tolerating a torn tail."""
    filename = f"{name}.chunks.jsonl"
    if info.get("chunk_file") != filename or not bytes_needed:
        return
    offset = 0
    previous_stamp = 0
    try:
        with (directory / filename).open("rb") as journal:
            for line in journal:
                if not line.endswith(b"\n"):
                    return
                try:
                    row = json.loads(line)
                    stamp, length = row["monotonic_ns"], row["length"]
                    if (type(stamp) is not int or stamp < previous_stamp or type(length) is not int
                            or length <= 0 or row["offset"] != offset):
                        return
                except (ValueError, TypeError, KeyError):
                    return
                offset += length
                previous_stamp = stamp
                yield offset, stamp
                if offset >= bytes_needed:
                    return
    except FileNotFoundError:
        return


def incomplete_logs(directory, record, names):
    """Read a fixed captured prefix and return its measured and requested durations."""
    if (record["capture_schema"] != 2 or record["state"] not in INCOMPLETE_STATES
            or record["run_id"] != directory.name or set(record["streams"]) != set(names)):
        raise ValueError("invalid incomplete capture metadata")
    start, requested = record["started_monotonic_ns"], record["requested_seconds"]
    if type(start) is not int or start < 0 or type(requested) is not int or requested <= 0:
        raise ValueError("invalid capture start or duration")
    interrupted = record["state"] == "INTERRUPTED"
    bound = record.get("measurement_stop_monotonic_ns" if interrupted else "checkpoint_monotonic_ns")
    if interrupted and bound is None:
        bound = record.get("ended_monotonic_ns")
    if bound is not None and (type(bound) is not int or bound < start):
        raise ValueError("invalid capture end or checkpoint")

    streams, latest_stamp = {}, start
    for name in names:
        info = record["streams"][name]
        if info["raw_file"] != f"{name}.log":
            raise ValueError("invalid raw stream name")
        length = info["bytes"] if interrupted or bound is not None else None
        if length is not None and (type(length) is not int or length < 0):
            raise ValueError("invalid stream byte count")
        try:
            with (directory / info["raw_file"]).open("rb") as raw_file:
                raw = raw_file.read() if length is None else raw_file.read(length)
        except FileNotFoundError:
            if length or info["bytes"]:
                raise
            raw = b""  # The capture may have stopped before opening this stream.
        if length is not None and len(raw) != length:
            raise ValueError("raw stream shorter than the checkpoint")
        if interrupted and (digest := info.get("sha256")) and hashlib.sha256(raw).hexdigest() != digest:
            raise ValueError("raw stream hash does not match the interrupted capture")
        raw = raw[:raw.rfind(b"\n") + 1]
        streams[name] = raw
        if bound is None:
            # The initial RUNNING record (including legacy captures) has no useful byte count.
            # Report elapsed receipt time only when a journal row covers a complete line.
            last_line = 0
            for end, stamp in journal_prefix(directory, info, name, len(raw)):
                newline = raw.rfind(b"\n", last_line, end)
                if newline >= 0:
                    last_line = newline + 1
                    latest_stamp = max(stamp, latest_stamp)
    end = latest_stamp if bound is None else bound
    seconds = min(requested, (end - start) // 1_000_000_000)
    return streams, seconds, requested


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("capture", type=Path, help="directory written by capture_bench.py")
    action = parser.add_mutually_exclusive_group(required=True)
    action.add_argument("--out", type=Path, help="new CSV file")
    action.add_argument("--slots", type=int, metavar="CLIENT", help="print the mean number of table slots of this Client")
    parser.add_argument("--allow-incomplete", action="store_true", help="join the recoverable prefix of a stopped capture")
    args = parser.parse_args(argv)
    gateway = args.capture / "gateway.log"
    streams = None
    if args.allow_incomplete:
        try:
            record = json.loads((args.capture / "capture.json").read_text(encoding="utf-8-sig"))
            if record["state"] in INCOMPLETE_STATES:
                names = sorted(record["streams"], key=lambda name: (name != "gateway", len(name), name))
                if not names or names[0] != "gateway" or any(
                        not re.fullmatch(r"client(?:-[2-8])?", name) for name in names[1:]):
                    raise ValueError("invalid Gateway or Client stream")
                streams, _, _ = incomplete_logs(args.capture, record, names)
        except (OSError, ValueError, KeyError, TypeError):
            parser.exit(1, "Cannot read incomplete capture metadata or logs.\n")
    if streams is None and not gateway.is_file():
        parser.exit(1, "The capture directory has no gateway.log.\n")
    if args.slots is not None:
        try:
            lines, _, damaged = log_lines(gateway.read_bytes() if streams is None else streams["gateway"])
            if damaged:
                raise ValueError(f"the log has {len(damaged)} damaged lines")
            counts = slot_count(lines, args.slots)
        except (OSError, ValueError, KeyError) as error:
            parser.exit(1, f"Cannot count slots: {error}\n")
        print(f"Client {args.slots}: {sum(counts) / len(counts):.3f} table slots per Beacon, "
              f"{sum(count > 0 for count in counts) / len(counts):.1%} of {len(counts)} Beacons with a slot")
        return 0
    try:
        if streams is None:
            clients = sorted(args.capture.glob("client*.log"), key=lambda path: (len(path.stem), path.stem))
            logs = [log_lines(path.read_bytes()) for path in (gateway, *clients)]
        else:
            logs = [log_lines(raw) for raw in streams.values()]
        rows = join(args.capture.name, logs[0][0], [lines for lines, _, _ in logs[1:]])
    except InvalidRescueInterval as error:
        parser.error(str(error))
    except (OSError, ValueError, KeyError) as error:
        parser.exit(1, f"Cannot join capture: {error}\n")
    try:
        with args.out.open("x", encoding="utf-8", newline="") as file:
            writer = csv.DictWriter(file, fieldnames=COLUMNS)
            writer.writeheader()
            writer.writerows(rows)
    except OSError as error:
        parser.exit(1, f"Cannot write {args.out}: {error}\n")
    print(f"Joined {len(rows)} slots from {len(logs) - 1} Client logs.", file=sys.stderr)
    cut, damaged = (sum(len(log[kind]) for log in logs) for kind in (1, 2))
    if cut or damaged:
        print(f"Left out {cut} cut and {damaged} damaged lines.", file=sys.stderr)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
