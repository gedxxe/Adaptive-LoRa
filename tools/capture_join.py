# SPDX-License-Identifier: GPL-3.0-only
"""Join one capture directory into one CSV row per Client per Gateway frame.

Reads gateway.log and client*.log written by capture_bench.py. Gateway rows
come from the session-tagged V3_LINK_SAMPLE. Client columns come from ADR_APPLY,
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
SAMPLE_FIELDS = {"gateway_boot", "frame_id", "source_id", "client_boot", "payload_bytes", "sf", "outcome",
                 "app", "rssi_dbm", "snr_db", "rx_us", "timing"}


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
    rows, seen, segments = [], set(), {}
    for line in lines:
        if "event=V3_LINK_SAMPLE," in line:
            f = fields(line.split("event=V3_LINK_SAMPLE,", 1)[1])
            if not SAMPLE_FIELDS <= f.keys() or any(not f[key] for key in SAMPLE_FIELDS):
                raise ValueError("incomplete V3_LINK_SAMPLE")
            boot = f["gateway_boot"]
            identity = (boot, f["frame_id"], f["source_id"])
            if identity in seen:
                raise ValueError("duplicate V3_LINK_SAMPLE identity")
            seen.add(identity)
            segments.setdefault(boot, len(segments) + 1)
            rows.append(f)
    return rows, segments


def client_events(lines):
    """Resolve untagged Grants against Client boot segments when possible."""
    starts, results, grants = defaultdict(int), {}, defaultdict(set)
    boots = defaultdict(set)
    segment = 0
    for line in lines:
        if "event=BOOT," in line:
            segment += 1
        elif "event=ADR_APPLY," in line:
            f = fields(line.split("event=ADR_APPLY,", 1)[1])
            grants[(f.get("node_id"), f.get("frame_id"))].add(segment)
            continue
        if "event=V3_DATA_TX," not in line and "event=V3_PAYLOAD_RESULT," not in line:
            continue
        f = fields(line)
        key = (f.get("node_id"), f.get("boot_id"), f.get("frame_id"))
        if key[1] not in (None, "0"):
            boots[(segment, key[0])].add(key[1])
        if "event=V3_DATA_TX," in line and f.get("result") == "started":
            starts[key] += 1
        elif "event=V3_PAYLOAD_RESULT," in line:
            results[key] = ACK.get(f.get("result"), "unknown")
    resolved = defaultdict(set)
    for key, segments in grants.items():
        for observed in segments:
            candidates = boots[(observed, key[0])]
            if len(candidates) == 1:
                resolved[key].update(candidates)
            else:
                resolved[key].add(None)
    return starts, results, resolved


def join(run_id, gateway_lines, client_logs):
    rows, segments = gateway_rows(gateway_lines)
    starts, results, grants, client_boots = defaultdict(int), {}, defaultdict(set), set()
    for lines in client_logs:
        s, r, g = client_events(lines)
        for key, value in s.items():
            starts[key] += value
            client_boots.add(key[:2])
        results.update(r)
        client_boots.update(key[:2] for key in r)
        for key, value in g.items():
            grants[key].update(value)
            client_boots.update((key[0], boot) for boot in value if boot is not None)
    # A Client frame ID can repeat after a Gateway restart. Use Client values only for unique matches.
    sessions = defaultdict(set)
    grant_sessions = defaultdict(set)
    for row in rows:
        sessions[(row["source_id"], row["client_boot"], row["frame_id"])].add(row["gateway_boot"])
        grant_sessions[(row["source_id"], row["frame_id"])].add(row["gateway_boot"])
    output = []
    for row in rows:
        node, boot, frame = row["source_id"], row["client_boot"], row["frame_id"]
        known = (node, boot) in client_boots and boot != "0" and len(sessions[(node, boot, frame)]) == 1
        grant_known = known and len(grant_sessions[(node, frame)]) == 1
        grant_boots = grants.get((node, frame), set())
        grant = "unknown"
        if grant_known:
            if boot in grant_boots:
                grant = "yes"
            elif not grant_boots:
                grant = "no"
        attempts = starts.get((node, boot, frame), 0)
        output.append({
            "run_id": run_id, "gateway_boot": row["gateway_boot"], "frame_id": frame, "node_id": node,
            "client_boot": boot if boot != "0" else "unknown",
            "grant_seen": grant,
            "payload_bytes": row["payload_bytes"], "data_sf": row["sf"],
            "first_tx": ("yes" if attempts else "no") if known else "unknown",
            "first_received": "yes" if row["outcome"] == "first" else "no",
            "app_accepted": "yes" if row["app"] == "accepted" else "no",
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
    try:
        rows = join(args.capture.name, read(gateway), [read(path) for path in clients])
    except (OSError, ValueError) as error:
        parser.exit(1, f"Cannot join capture: {error}\n")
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
