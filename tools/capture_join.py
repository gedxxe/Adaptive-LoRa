# SPDX-License-Identifier: GPL-3.0-only
"""Join one capture directory into one CSV row per Client per Gateway frame.

Reads gateway.log and client*.log written by capture_bench.py. Gateway rows
come from V3_LINK_SAMPLE and APP_PAYLOAD. Client columns come from ADR_APPLY,
V3_DATA_TX and V3_PAYLOAD_RESULT in the Client's own log. A Client value is
"unknown" when that Client's log is missing or when its frame cannot be
matched to exactly one Gateway session.
"""
import argparse
from collections import defaultdict
import csv
from pathlib import Path
import sys

COLUMNS = ("run_id", "gateway_boot", "frame_id", "node_id", "client_boot", "grant_seen", "payload_bytes",
           "data_sf", "first_tx", "first_received", "app_accepted", "client_ack", "attempts", "rssi_dbm",
           "snr_db", "rx_us", "timing", "segment")
ACK = {"accepted": "yes", "retry_exhausted_missing": "no", "retry_exhausted_unknown": "unknown"}


def fields(line):
    """Parse key=value pairs. Later keys do not overwrite earlier ones."""
    result = {}
    for item in line.strip().split(","):
        if "=" in item:
            key, value = item.split("=", 1)
            result.setdefault(key, value)
    return result


def gateway_rows(lines):
    rows, delivered, segments = [], set(), {}
    for line in lines:
        if "event=V3_LINK_SAMPLE," in line:
            f = fields(line.split("event=V3_LINK_SAMPLE,", 1)[1])
            boot = f["gateway_boot"]
            segments.setdefault(boot, len(segments) + 1)
            rows.append(f)
        elif "event=APP_PAYLOAD," in line:
            f = fields(line.split("event=APP_PAYLOAD,", 1)[1])
            delivered.add((f["source_id"], f["boot_id"], f["frame_id"]))
    return rows, delivered, segments


def client_events(lines):
    """Per (node, client boot, frame): DATA starts and the final result. Grants per (node, frame)."""
    starts, results, grants = defaultdict(int), {}, defaultdict(int)
    for line in lines:
        if "event=ADR_APPLY," in line:
            f = fields(line.split("event=ADR_APPLY,", 1)[1])
            grants[(f["node_id"], f["frame_id"])] += 1
            continue
        if "event=V3_DATA_TX," not in line and "event=V3_PAYLOAD_RESULT," not in line:
            continue
        f = fields(line)
        key = (f.get("node_id"), f.get("boot_id"), f.get("frame_id"))
        if "event=V3_DATA_TX," in line and f.get("result") == "started":
            starts[key] += 1
        elif "event=V3_PAYLOAD_RESULT," in line:
            results[key] = ACK.get(f.get("result"), "unknown")
    return starts, results, grants


def join(run_id, gateway_lines, client_logs):
    rows, delivered, segments = gateway_rows(gateway_lines)
    starts, results, grants, nodes = defaultdict(int), {}, defaultdict(int), set()
    for lines in client_logs:
        s, r, g = client_events(lines)
        for key, value in s.items():
            starts[key] += value
            nodes.add(key[0])
        results.update(r)
        for key, value in g.items():
            grants[key] += value
            nodes.add(key[0])
    # A Client frame ID can repeat after a Gateway restart. Use Client values only for unique matches.
    sessions = defaultdict(set)
    for row in rows:
        sessions[(row["source_id"], row["client_boot"], row["frame_id"])].add(row["gateway_boot"])
    output = []
    for row in rows:
        node, boot, frame = row["source_id"], row["client_boot"], row["frame_id"]
        known = node in nodes and boot != "0" and len(sessions[(node, boot, frame)]) == 1
        attempts = starts.get((node, boot, frame), 0)
        output.append({
            "run_id": run_id, "gateway_boot": row["gateway_boot"], "frame_id": frame, "node_id": node,
            "client_boot": boot if boot != "0" else "unknown",
            "grant_seen": ("yes" if grants.get((node, frame)) else "no") if known else "unknown",
            "payload_bytes": row["payload_bytes"], "data_sf": row["sf"],
            "first_tx": ("yes" if attempts else "no") if known else "unknown",
            "first_received": "yes" if row["outcome"] == "first" else "no",
            "app_accepted": "yes" if (node, boot, frame) in delivered or row["app"] == "accepted" else "no",
            "client_ack": results.get((node, boot, frame), "unknown") if known else "unknown",
            "attempts": str(attempts) if known else "unknown",
            "rssi_dbm": row["rssi_dbm"], "snr_db": row["snr_db"], "rx_us": row["rx_us"],
            "timing": row["timing"], "segment": str(segments[row["gateway_boot"]]),
        })
    return output


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("capture", type=Path, help="directory written by capture_bench.py")
    parser.add_argument("--out", type=Path, required=True, help="new CSV file")
    args = parser.parse_args(argv)
    gateway = args.capture / "gateway.log"
    if not gateway.is_file():
        parser.exit(1, "The capture directory has no gateway.log.\n")
    clients = sorted(args.capture.glob("client*.log"))
    read = lambda path: path.read_text(encoding="utf-8", errors="replace").splitlines()
    rows = join(args.capture.name, read(gateway), [read(path) for path in clients])
    try:
        with args.out.open("x", encoding="utf-8", newline="") as file:
            writer = csv.DictWriter(file, fieldnames=COLUMNS)
            writer.writeheader()
            writer.writerows(rows)
    except OSError as error:
        parser.exit(1, f"Cannot write {args.out}: {error}\n")
    print(f"Joined {len(rows)} Client frames from {len(clients)} Client logs.", file=sys.stderr)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
