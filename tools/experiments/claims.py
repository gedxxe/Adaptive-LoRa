# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Validate claim evidence and generate the research claim matrix."""

import argparse
import json
import os
from pathlib import Path, PurePosixPath, PureWindowsPath
import re
from urllib.parse import quote

from .stats import atomic_text

ROOT = Path(__file__).resolve().parents[2]
CLAIMS = ROOT / "tools/experiments/claims.json"
DOCUMENT = ROOT / "docs/research/CLAIMS.md"
EVIDENCE_CLASSES = {"ANALYTICAL", "MODEL", "HOST_SM", "HIL", "BENCH", "FIELD"}
STATUSES = {"SUPPORTED", "PARTIAL", "REFUTED", "NOT MEASURED", "PENDING"}
PHYSICAL = {"HIL", "BENCH", "FIELD"}
FIELDS = ("id", "text", "scope", "evidence", "physical", "artifacts", "status")


def _cell(value):
    return value.replace("\\", "\\\\").replace("|", "\\|")


def _artifact(item, root, destination, claim_id):
    if not isinstance(item, dict) or item.keys() != {"path", "evidence"}:
        raise ValueError(f"{claim_id}: each artifact needs a path and evidence label")
    if not isinstance(item["evidence"], str) or item["evidence"] not in EVIDENCE_CLASSES:
        raise ValueError(f"{claim_id}: invalid artifact evidence label")
    path = item["path"]
    if (not isinstance(path, str) or not path or "\\" in path or any(c in path for c in "\r\n\0")
            or PurePosixPath(path).is_absolute() or PureWindowsPath(path).drive or ".." in PurePosixPath(path).parts):
        raise ValueError(f"{claim_id}: artifact path must be repository-relative")
    artifact = (root / path).resolve()
    if not artifact.is_relative_to(root) or not artifact.is_file():
        raise ValueError(f"{claim_id}: missing artifact {path}")
    link = quote(Path(os.path.relpath(artifact, destination.parent)).as_posix())
    return f"[{_cell(path)}]({link})"


def render(source, destination, *, root=ROOT):
    root = Path(root).resolve()
    destination = Path(destination).resolve()
    plan = json.loads(Path(source).read_text(encoding="utf-8"))
    if not isinstance(plan, dict) or plan.keys() != {"claims"} or not isinstance(plan["claims"], list):
        raise ValueError("claims.json must contain a claims list")
    lines = [
        "# Claim-to-evidence matrix",
        "",
        "This matrix is generated from the claim definitions. A pending claim names its"
        " planned scope. On-air performance requires physical measurements.",
        "",
        "Rows V11-unseen come from the confirming study of wire v11 (Plan 9). The other rows V11 and the rows I096"
        " and I097 describe development results. Rows V10, V9 and V8 cover earlier wire versions. The claims of wire v7 are in Git at commit `c558ae8`.",
        "",
        "| ID | Claim | Scope | Evidence | Status | Artifacts |",
        "|---|---|---|---|---|---|",
    ]
    seen = set()
    for item in plan["claims"]:
        if not isinstance(item, dict) or item.keys() != set(FIELDS):
            raise ValueError(f"each claim needs exactly {', '.join(FIELDS)}")
        key, statement, scope, evidence, physical, artifacts, status = (item[field] for field in FIELDS)
        for name, value in (("ID", key), ("text", statement), ("scope", scope),
                            ("evidence", evidence), ("status", status)):
            if not isinstance(value, str) or not value.strip() or any(c in value for c in "\r\n"):
                raise ValueError(f"claim {name} must be nonempty text on one line")
        if not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9_-]*", key) or key in seen:
            raise ValueError(f"invalid or duplicate claim ID {key!r}")
        seen.add(key)
        if evidence not in EVIDENCE_CLASSES or status not in STATUSES:
            raise ValueError(f"{key}: invalid evidence label or status")
        if type(physical) is not bool or not isinstance(artifacts, list):
            raise ValueError(f"{key}: physical must be Boolean and artifacts must be a list")
        links = [_artifact(artifact, root, destination, key) for artifact in artifacts]
        cited = {artifact["evidence"] for artifact in artifacts}
        if status == "SUPPORTED":
            if physical and (evidence not in PHYSICAL or not cited & PHYSICAL):
                raise ValueError(f"{key}: a SUPPORTED physical claim needs HIL, BENCH or FIELD evidence")
            if evidence not in cited:
                raise ValueError(f"{key}: a SUPPORTED claim needs an artifact of its declared evidence class")
        cells = [key, statement, scope, evidence, status]
        lines.append("| " + " | ".join([*map(_cell, cells), " · ".join(links) or "—"]) + " |")
    return "\n".join(lines) + "\n"


def generate(source=CLAIMS, output=DOCUMENT, *, root=ROOT):
    document = render(source, output, root=root)
    with atomic_text(output) as stream:
        stream.write(document)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--claims", type=Path, default=CLAIMS)
    parser.add_argument("--out", type=Path, default=DOCUMENT)
    parser.add_argument("--check", action="store_true", help="verify that the generated page is current")
    args = parser.parse_args()
    try:
        if args.check:
            expected = render(args.claims, args.out)
            if args.out.read_text(encoding="utf-8") != expected:
                raise ValueError("claim matrix differs from the claim definitions")
        else:
            generate(args.claims, args.out)
    except (OSError, ValueError) as error:
        parser.exit(1, f"error: {error}\n")


if __name__ == "__main__":
    main()
