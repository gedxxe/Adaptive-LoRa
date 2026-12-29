# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Check a firmware build against the resource budget and describe its outputs.

Reads the ``pio run`` output and the build directory of one firmware build,
checks RAM, flash and image size against ``tools/ci/size_budget.json`` and
the app slot in ``partitions.csv``, and writes a JSON report with the
resolved packages and the SHA-256 of each output file (docs/en/CI.md).
Exit 1 when a budget is exceeded or an output is missing.

    python tools/ci/firmware_report.py --log build.log \\
        --build-dir .pio/build/heltec_wifi_lora_32_V3_secure --out report.json
"""
import argparse
import csv
import hashlib
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
OUTPUTS = ("firmware.bin", "firmware.elf", "bootloader.bin", "partitions.bin")
USAGE = re.compile(r"^(RAM|Flash):\s.*\(used (\d+) bytes from (\d+) bytes\)", re.M)
PACKAGE = re.compile(r"^ - ([A-Za-z0-9_.-]+) @ (\S+)", re.M)
LIBRARY = re.compile(r"^\|-- ([A-Za-z0-9_.-]+) @ (\S+)", re.M)
EPOCH = re.compile(r"^Reproducible build: SOURCE_DATE_EPOCH=(\d+)$", re.M)


def sha256(path):
    """Return the hex SHA-256 of a file."""
    digest = hashlib.sha256()
    with open(path, "rb") as handle:
        for block in iter(lambda: handle.read(1 << 16), b""):
            digest.update(block)
    return digest.hexdigest()


def parse_log(text):
    """Return usage, packages, libraries and the source epoch from ``pio run`` output."""
    usage = {kind.lower(): {"used": int(used), "total": int(total)} for kind, used, total in USAGE.findall(text)}
    epoch = EPOCH.search(text)
    return {
        "usage": usage,
        "packages": dict(PACKAGE.findall(text)),
        "libraries": dict(LIBRARY.findall(text)),
        "source_date_epoch": int(epoch.group(1)) if epoch else None,
    }


def app_slot_bytes(partitions):
    """Return the size of the first app partition in a partition CSV."""
    rows = (line for line in partitions.read_text(encoding="utf-8").splitlines()
            if line.strip() and not line.lstrip().startswith("#"))
    for row in csv.reader(rows):
        fields = [field.strip() for field in row]
        if len(fields) >= 5 and fields[1] == "app":
            return int(fields[4], 0)
    raise ValueError(f"{partitions}: no app partition")


def check_budget(usage, image_bytes, budget, slot):
    """Return the list of budget violations, empty when every limit holds."""
    problems = []
    for kind in ("ram", "flash"):
        if kind not in usage:
            problems.append(f"{kind}: no usage line in the build output")
            continue
        used, limit = usage[kind]["used"], budget[kind]["max_bytes"]
        if used > limit:
            problems.append(f"{kind}: {used} B used, budget {limit} B")
    if image_bytes is not None and image_bytes > slot:
        problems.append(f"firmware.bin: {image_bytes} B, app slot {slot} B")
    return problems


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--log", type=Path, required=True, help="saved pio run output")
    parser.add_argument("--build-dir", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True, help="JSON report to write")
    parser.add_argument("--budget", type=Path, default=ROOT / "tools/ci/size_budget.json")
    parser.add_argument("--partitions", type=Path, default=ROOT / "partitions.csv")
    parser.add_argument("--variant", default="default", help="name of the build option set")
    args = parser.parse_args(argv)

    parsed = parse_log(args.log.read_text(encoding="utf-8-sig", errors="replace"))
    budget = json.loads(args.budget.read_text(encoding="utf-8"))
    slot = app_slot_bytes(args.partitions)
    files, problems = {}, []
    for name in OUTPUTS:
        path = args.build_dir / name
        if not path.is_file():
            problems.append(f"{name}: missing from {args.build_dir}")
            continue
        files[name] = {"bytes": path.stat().st_size, "sha256": sha256(path)}
    image = files.get("firmware.bin", {}).get("bytes")
    problems += check_budget(parsed["usage"], image, budget, slot)

    report = {"variant": args.variant, "build_dir": args.build_dir.as_posix(), "app_slot_bytes": slot,
              "budget": budget, "files": files, "violations": problems, **parsed}
    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text(json.dumps(report, indent=2, sort_keys=True) + "\n", encoding="utf-8", newline="\n")
    for kind in ("ram", "flash"):
        if kind in parsed["usage"]:
            used, base = parsed["usage"][kind]["used"], budget[kind]["baseline_bytes"]
            print(f"{kind}: {used} B ({used - base:+d} B against the baseline {base} B, "
                  f"budget {budget[kind]['max_bytes']} B)")
    for name, info in files.items():
        print(f"{info['sha256']}  {name}  {info['bytes']} B")
    for problem in problems:
        print(f"BUDGET: {problem}", file=sys.stderr)
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
