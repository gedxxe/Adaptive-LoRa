# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Query the OSV database for every package of the CI lock files.

Sends each locked PyPI name and version to https://api.osv.dev. Exits 1
for unexcepted advisories or stale exceptions and 2 for invalid exceptions
or query errors (docs/en/CI.md).
Only public package names and versions leave the machine.

    python tools/ci/osv_check.py tools/ci/requirements.txt tools/ci/platformio.txt
"""
import argparse
import json
import re
import sys
import time
import urllib.request
from datetime import date, datetime, timedelta, timezone
from pathlib import Path

URL = "https://api.osv.dev/v1/querybatch"
EXCEPTIONS = Path(__file__).with_name("osv_exceptions.json")
LOCK_LINE = re.compile(r"^([a-z0-9][a-z0-9._-]*)==(\S+) --hash=sha256:[0-9a-f]{64}$")
EXCEPTION_FIELDS = {"id", "package", "version", "reason", "added", "review_by"}
MAX_REVIEW_WINDOW = timedelta(days=30)


def locked(paths):
    """Return sorted (name, version) pairs from hash-pinned lock files."""
    pairs = set()
    for path in paths:
        for line in Path(path).read_text(encoding="utf-8").splitlines():
            match = LOCK_LINE.match(line)
            if match:
                pairs.add((match.group(1), match.group(2)))
    return sorted(pairs)


def query(pairs, opener=urllib.request.urlopen):
    """Return {(name, version): [advisory ids]} for the pairs with advisories."""
    body = json.dumps({"queries": [{"package": {"name": name, "ecosystem": "PyPI"}, "version": version}
                                   for name, version in pairs]}).encode()
    request = urllib.request.Request(URL, data=body, headers={"Content-Type": "application/json"})
    with opener(request, timeout=60) as response:
        results = json.loads(response.read().decode())["results"]
    if len(results) != len(pairs):
        raise ValueError(f"OSV answered {len(results)} of {len(pairs)} queries")
    return {pair: [vuln["id"] for vuln in result.get("vulns", [])]
            for pair, result in zip(pairs, results) if result.get("vulns")}


def unique_object(pairs):
    result = dict(pairs)
    if len(result) != len(pairs):
        raise ValueError("duplicate JSON field")
    return result


def read_exceptions(path, today):
    entries = json.loads(path.read_text(encoding="utf-8"), object_pairs_hook=unique_object)
    if not isinstance(entries, list):
        raise ValueError("expected a list of exceptions")
    exceptions = {}
    for index, entry in enumerate(entries, start=1):
        if (not isinstance(entry, dict) or entry.keys() != EXCEPTION_FIELDS
                or any(not isinstance(value, str) or not value.strip() for value in entry.values())):
            raise ValueError(f"entry {index}: expected all six nonempty string fields")
        name, version, advisory = entry["package"], entry["version"], entry["id"]
        if (not re.fullmatch(r"[a-z0-9][a-z0-9._-]*", name)
                or not re.fullmatch(r"[0-9][a-zA-Z0-9.!+_-]*", version)
                or not re.fullmatch(r"[A-Z][A-Z0-9]*(?:-[a-zA-Z0-9]+)+", advisory)):
            raise ValueError(f"entry {index}: invalid package, exact version or advisory ID")
        added = date.fromisoformat(entry["added"])
        review = date.fromisoformat(entry["review_by"])
        if added.isoformat() != entry["added"] or review.isoformat() != entry["review_by"]:
            raise ValueError(f"entry {index}: use YYYY-MM-DD dates")
        if added > today or not timedelta(0) <= review - added <= MAX_REVIEW_WINDOW:
            raise ValueError(f"entry {index}: invalid review window for {advisory}")
        if review < today:
            raise ValueError(f"entry {index}: {advisory} exception expired on {review}")
        key = (name, version, advisory)
        if key in exceptions:
            raise ValueError(f"entry {index}: duplicate exception for {advisory} on {name}=={version}")
        exceptions[key] = entry
    return exceptions


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("locks", nargs="+", type=Path)
    args = parser.parse_args(argv)
    pairs = locked(args.locks)
    if not pairs:
        print("osv: no locked packages found", file=sys.stderr)
        return 2
    try:
        exceptions = read_exceptions(EXCEPTIONS, datetime.now(timezone.utc).date())
    except (OSError, ValueError) as error:
        print(f"osv: invalid exceptions: {error}", file=sys.stderr)
        return 2
    for attempt in range(3):
        try:
            found = query(pairs)
            break
        except (OSError, ValueError, KeyError) as error:
            print(f"osv: query failed: {error}", file=sys.stderr)
            if attempt == 2:
                return 2
            time.sleep(5 * (attempt + 1))
    findings = {(name, version, advisory) for (name, version), ids in found.items() for advisory in ids}
    applied = findings & exceptions.keys()
    unexcepted = findings - applied
    stale = exceptions.keys() - applied
    for name, version, advisory in sorted(applied):
        entry = exceptions[name, version, advisory]
        print(f"osv: exception applied: {name}=={version}: {advisory} "
              f"(review by {entry['review_by']} UTC): {entry['reason']}")
    for name, version, advisory in sorted(unexcepted):
        print(f"OSV: {name}=={version}: {advisory}", file=sys.stderr)
    for name, version, advisory in sorted(stale):
        print(f"osv: stale exception: {name}=={version}: {advisory}", file=sys.stderr)
    print(f"osv: {len(pairs)} packages, {len(found)} with advisories, "
          f"{len(applied)} applied exceptions, {len(unexcepted)} unexcepted advisories, "
          f"{len(stale)} stale exceptions")
    return 1 if unexcepted or stale else 0


if __name__ == "__main__":
    sys.exit(main())
