# SPDX-License-Identifier: GPL-3.0-only
"""Join one capture directory into one CSV row for each DATA slot.

Reads gateway.log and client*.log written by capture_bench.py. The Gateway
columns come from V8_SLOT, which exists for every slot, and from V8_DATA_RX.
The Client columns come from V8_DATA_TX and V8_ACK in the Client's own log.
A Client value is "unknown" when no log of that Client covers the slot.
"""
import argparse
from collections import defaultdict
import csv
from pathlib import Path
import sys

COLUMNS = ("run_id", "session", "frame_id", "slot", "slots", "node_id", "client_boot", "data_sf", "outcome",
           "app_result", "client_tx", "client_ack", "fresh", "next_sample", "spare", "rssi_dbm", "snr_db", "segment")
SLOT_FIELDS = {"session", "frame_id", "slot", "slots", "source_id", "client_boot", "sf", "outcome", "next", "spare",
               "sweep", "snr", "confirmed", "fresh", "stream", "record"}
CUT_LINE = ",capture=cut"  # capture_bench.py ends a line with it when the port closed in the middle.
OUTCOMES = {"received", "silent", "not_heard"}


def fields(line):
    """Parse key=value pairs and reject conflicting field identities."""
    result = {}
    for item in line.strip().split(","):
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
        if "event=V8_DATA_RX," in line:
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
                        or received["source_id"] != f["source_id"]):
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


def join(run_id, gateway_lines, client_logs):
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
        output.append({
            "run_id": run_id, "session": row["session"], "frame_id": row["frame_id"], "slot": row["slot"],
            "slots": row["slots"], "node_id": node, "client_boot": boot, "data_sf": row["sf"],
            "outcome": row["outcome"], "app_result": row["rx"].get("result", "none"),
            "client_tx": "unknown" if node not in nodes else "yes" if boots else "no",
            "client_ack": acks.get((*key, boot), "none" if boots else "unknown" if node not in nodes else "no_data"),
            "fresh": row["fresh"], "next_sample": row["next"], "spare": row["spare"],
            "rssi_dbm": row["rx"].get("rssi_dbm", "N/A"), "snr_db": "N/A" if row["snr"] == "nan" else row["snr"],
            "segment": str(segments[row["session"]]),
        })
    return output


def complete_lines(path):
    """Lines of a log. The capture can end, and a port can close, in the middle of a line."""
    lines = path.read_text(encoding="utf-8", errors="replace").splitlines(keepends=True)
    return [line.rstrip("\r\n") for line in lines if line.endswith("\n") and not line.rstrip("\r\n").endswith(CUT_LINE)]


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("capture", type=Path, help="directory written by capture_bench.py")
    parser.add_argument("--out", type=Path, required=True, help="new CSV file")
    args = parser.parse_args(argv)
    gateway = args.capture / "gateway.log"
    if not gateway.is_file():
        parser.exit(1, "The capture directory has no gateway.log.\n")
    clients = sorted(args.capture.glob("client*.log"))
    try:
        rows = join(args.capture.name, complete_lines(gateway), [complete_lines(path) for path in clients])
    except (OSError, ValueError, KeyError) as error:
        parser.exit(1, f"Cannot join capture: {error}\n")
    try:
        with args.out.open("x", encoding="utf-8", newline="") as file:
            writer = csv.DictWriter(file, fieldnames=COLUMNS)
            writer.writeheader()
            writer.writerows(rows)
    except OSError as error:
        parser.exit(1, f"Cannot write {args.out}: {error}\n")
    print(f"Joined {len(rows)} slots from {len(clients)} Client logs.", file=sys.stderr)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
