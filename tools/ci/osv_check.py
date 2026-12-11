# SPDX-License-Identifier: GPL-3.0-only
"""Query the OSV database for every package of the CI lock files.

Sends each locked PyPI name and version to https://api.osv.dev and exits 1
when any has a published advisory, 2 when the query fails (docs/en/CI.md).
Only public package names and versions leave the machine.

    python tools/ci/osv_check.py tools/ci/requirements.txt tools/ci/platformio.txt
"""
import argparse
import json
import re
import sys
import time
import urllib.request
from pathlib import Path

URL = "https://api.osv.dev/v1/querybatch"
LOCK_LINE = re.compile(r"^([a-z0-9][a-z0-9._-]*)==(\S+) --hash=sha256:[0-9a-f]{64}$")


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


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("locks", nargs="+", type=Path)
    args = parser.parse_args(argv)
    pairs = locked(args.locks)
    if not pairs:
        print("osv: no locked packages found", file=sys.stderr)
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
    for (name, version), ids in sorted(found.items()):
        print(f"OSV: {name}=={version}: {', '.join(sorted(ids))}", file=sys.stderr)
    print(f"osv: {len(pairs)} packages, {len(found)} with advisories")
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main())
