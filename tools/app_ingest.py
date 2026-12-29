# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Import a separate Gateway application capture into one CSV per Client."""
import argparse
from collections import defaultdict
import csv
from dataclasses import dataclass
import itertools
from pathlib import Path
import re
import sys
import tempfile

MAX_BODY = 58
SEQUENCE_SPACE = 1 << 16
MAX_FRAME = len(b"ALORA1,65534,4294967295,65535,4294967295,4294967295,58,\n") + 2 * MAX_BODY
FRAME = re.compile(rb"ALORA1,([0-9]{1,5}),([0-9]{1,10}),([0-9]{1,5}),"
                   rb"([0-9]{1,10}),([0-9]{1,10}),([0-9]{1,2}),([0-9a-f]*)\n")
COLUMNS = ("client_id", "stream_id", "sequence", "gateway_boot", "client_boot", "body_hex")


@dataclass(frozen=True)
class Record:
    client: int
    stream: int
    sequence: int
    gateway_boot: int
    client_boot: int
    body_hex: str


def parse_frame(line, number):
    match = FRAME.fullmatch(line)
    if not match or len(line) > MAX_FRAME:
        raise ValueError(f"Application frame {number} has invalid framing.")
    client, stream, sequence, gateway_boot, client_boot, size = map(int, match.groups()[:6])
    body = match[7]
    if (not 1 <= client <= 65534 or not 1 <= stream <= 0xffffffff or sequence > 65535
            or gateway_boot > 0xffffffff or client_boot > 0xffffffff
            or size > MAX_BODY or len(body) != 2 * size):
        raise ValueError(f"Application frame {number} has invalid fields.")
    return Record(client, stream, sequence, gateway_boot, client_boot, body.decode("ascii"))


def ingest(source, destination, report):
    """Validate one capture, write arrival-ordered rows, report observed boundaries and gaps."""
    if destination.exists() or destination.is_symlink():
        raise FileExistsError("The output directory already exists.")
    per_client = defaultdict(dict)
    sequences = defaultdict(list)
    highest = {}
    client_boots = {}
    gateway_boot = None
    boundaries = []
    duplicates = 0
    for number in itertools.count(1):
        line = source.readline(MAX_FRAME + 1)
        if not line:
            break
        record = parse_frame(line, number)
        if gateway_boot is not None and gateway_boot != record.gateway_boot:
            boundaries.append(f"gateway_boot frame={number} previous={gateway_boot} current={record.gateway_boot}")
        gateway_boot = record.gateway_boot
        previous = client_boots.get(record.client)
        if previous is not None and previous != record.client_boot:
            boundaries.append(f"client_boot frame={number} client={record.client} "
                              f"previous={previous} current={record.client_boot}")
        client_boots[record.client] = record.client_boot

        records = per_client[record.client]
        stream = record.client, record.stream
        reference = highest.get(stream, record.sequence)
        # Match the firmware's 16-bit serial-number ordering across a wrap.
        half = SEQUENCE_SPACE // 2
        position = reference + (record.sequence - reference + half) % SEQUENCE_SPACE - half
        highest[stream] = max(reference, position)
        key = record.stream, position
        existing = records.get(key)
        if existing is not None:
            if existing.body_hex != record.body_hex:
                raise ValueError(f"Conflicting record identity at application frame {number}.")
            duplicates += 1
            continue
        records[key] = record
        sequences[stream].append(position)

    with tempfile.TemporaryDirectory(dir=destination.parent) as staging:
        pending = Path(staging) / "records"
        pending.mkdir()
        for client, records in sorted(per_client.items()):
            with (pending / f"client-{client}.csv").open("x", encoding="ascii", newline="") as file:
                writer = csv.writer(file)
                writer.writerow(COLUMNS)
                for record in records.values():
                    writer.writerow((record.client, record.stream, record.sequence, record.gateway_boot,
                                     record.client_boot, record.body_hex))
        pending.rename(destination)

    for boundary in boundaries:
        print(boundary, file=report)
    missing = 0
    for (client, stream), observed in sorted(sequences.items()):
        ordered = sorted(observed)
        for before, after in zip(ordered, ordered[1:]):
            if after > before + 1:
                missing += after - before - 1
                first = (before + 1) % SEQUENCE_SPACE
                last = (after - 1) % SEQUENCE_SPACE
                print(f"gap client={client} stream={stream} first={first} last={last}", file=report)
    print(f"records={sum(map(len, per_client.values()))} clients={len(per_client)} duplicates={duplicates} "
          f"reset_boundaries={len(boundaries)} missing_sequences={missing}", file=report)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("capture", help="Application capture file, or - for standard input through EOF")
    parser.add_argument("--out", required=True, type=Path, help="New output directory")
    args = parser.parse_args(argv)
    try:
        if args.capture == "-":
            ingest(sys.stdin.buffer, args.out, sys.stdout)
        else:
            with Path(args.capture).open("rb") as capture:
                ingest(capture, args.out, sys.stdout)
    except (ValueError, OSError) as exc:
        parser.exit(1, f"{exc}\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
