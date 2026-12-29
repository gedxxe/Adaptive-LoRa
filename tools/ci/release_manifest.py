# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Assemble the release directory: images, manifest, SBOM, checksums, notes.

Input is the build report of tools/ci/firmware_report.py for the default
build of a clean, tagged commit. Output in ``--dist``:

- the firmware, bootloader, partition table and ELF of that build;
- ``release-manifest.json``: version, wire and schedule versions, role
  record schema, NVS layout, commit, source epoch, toolchain packages and
  the SHA-256 of every file;
- ``sbom.cdx.json``: a CycloneDX 1.5 SBOM of the linked components;
- ``partitions.csv``, ``THIRD_PARTY.md``, ``LICENSE``, ``NOTICE`` and ``DEPLOY.md``;
- ``SHA256SUMS`` over every other file.

The manifest states what the build is. It is not hardware evidence.
"""
import argparse
import hashlib
import json
import re
import shutil
import sys
import uuid
from datetime import datetime, timezone
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import inventory  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
IMAGES = ("firmware.bin", "bootloader.bin", "partitions.bin", "firmware.elf")
COPIES = ("partitions.csv", "THIRD_PARTY.md", "LICENSE", "NOTICE")
DEPLOY = """# Deploying {name}

Release `{version}`, commit `{commit}`. Wire v{wire}, schedule version
{schedule}, role record schema {schema}.

1. Check the files: `sha256sum -c SHA256SUMS`.
2. Check the build provenance with the GitHub CLI:
   `gh attestation verify firmware.bin --repo {repository}`.
3. Follow `docs/en/BENCH_RUNBOOK.md` at this commit to upload the
   firmware, generate a credential generation and install it. The
   radio stays off without a valid role record and credential record.
4. Follow the same page for the bench checks. Before power,
   connect a suitable 50-ohm antenna or load.

This release carries host and build evidence only. Radio timing, range and
the M0-M2 physical acceptance are recorded in `docs/en/ASSURANCE.md`; a
value marked NOT MEASURED there is not measured.
"""


def source_value(root, path, pattern):
    """Return the first group of a regular expression in a source file."""
    match = re.search(pattern, (root / path).read_text(encoding="utf-8"), re.M)
    if not match:
        raise ValueError(f"{path}: {pattern} not found")
    return match.group(1)


def wire_value(root, use, name):
    """Return a constant of the wire format that the firmware puts into its packet header.

    beacon_frame.h also keeps an older format for the engine. The statement in
    secure_link.cpp that writes the header names the namespace in use (ERR-247).
    """
    wire = source_value(root, "src/app/secure_link.cpp", rf"^\s*{use}(\w+)::{name}\b")
    path = "src/common/protocol/beacon_frame.h"
    space = f"namespace adaptive_lora::beacon_frame::{wire}"
    body = (root / path).read_text(encoding="utf-8").partition(f"{space} {{")[2].partition(f"}}  // {space}")[0]
    match = re.search(rf"\b{name} = (\d+);", body)
    if not match:
        raise ValueError(f"{path}: {name} not found in {space}")
    return int(match.group(1))


def versions(root):
    """Return the firmware, wire, schedule and configuration facts from the source."""
    return {
        "firmware": source_value(root, "include/project_config.h", r'kFirmwareVersion\[\] = "([^"]+)"'),
        "wire_version": wire_value(root, r"bytes\[2\] = ", "kWireVersion"),
        "schedule_version": wire_value(root, r"put16\(bytes \+ 24, ", "kScheduleVersion"),
        "role_record_schema": int(source_value(root, "include/project_config.h", r"kConfigSchema = (\d+);")),
        "role_record_schemas_read": [1, 2, 3],
        "role_record_bytes": int(source_value(root, "src/common/config/device_config.h",
                                              r"kConfigBlobSize = (\d+);")),
        "nvs_partition": source_value(root, "include/project_config.h", r'kNvsPartition\[\] = "([^"]+)"'),
    }


def sha256(path):
    """Return the hex SHA-256 of a file."""
    return hashlib.sha256(path.read_bytes()).hexdigest()


def sbom(name, facts, commit, components, epoch):
    """Return a CycloneDX 1.5 document for the firmware and its components."""
    stamp = datetime.fromtimestamp(epoch, tz=timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
    items = []
    for item in components:
        entry = {"type": item["type"], "name": item["name"], "version": item["version"], "purl": item["purl"],
                 "bom-ref": item["purl"]}
        if "license" in item:  # The THIRD_PARTY.md wording, not a checked SPDX expression.
            entry["licenses"] = [{"license": {"name": item["license"]}}]
        items.append(entry)
    root_ref = f"pkg:generic/{name}@{facts['firmware']}"
    return {
        "bomFormat": "CycloneDX",
        "specVersion": "1.5",
        "serialNumber": f"urn:uuid:{uuid.uuid5(uuid.NAMESPACE_URL, f'{name}/{commit}')}",
        "version": 1,
        "metadata": {
            "timestamp": stamp,
            "tools": [{"name": "tools/ci/release_manifest.py"}],
            "component": {"type": "firmware", "name": name, "version": facts["firmware"], "bom-ref": root_ref,
                          "licenses": [{"license": {"id": "GPL-3.0-only"}}],
                          "properties": [{"name": "git.commit", "value": commit}]},
        },
        "components": items,
        "dependencies": [{"ref": root_ref, "dependsOn": [item["purl"] for item in components]}],
    }


def build(root, report_path, dist, commit, repository):
    """Write the release directory and return the manifest."""
    report = json.loads(report_path.read_text(encoding="utf-8"))
    if report.get("violations"):
        raise ValueError(f"the build report has budget violations: {report['violations']}")
    epoch = report.get("source_date_epoch")
    if epoch is None:
        raise ValueError("the build report has no SOURCE_DATE_EPOCH; build from a Git checkout")
    facts = versions(root)
    build_dir = Path(report["build_dir"])
    dist.mkdir(parents=True, exist_ok=True)
    for image in IMAGES:
        source = build_dir / image
        if sha256(source) != report["files"][image]["sha256"]:
            raise ValueError(f"{image}: differs from the build report")
        shutil.copy2(source, dist / image)
    for name in COPIES:
        shutil.copy2(root / name, dist / name)
    name = "adaptive-lora"
    (dist / "DEPLOY.md").write_text(DEPLOY.format(name=name, version=facts["firmware"], commit=commit,
                                                  wire=facts["wire_version"], schedule=facts["schedule_version"],
                                                  schema=facts["role_record_schema"], repository=repository),
                                    encoding="utf-8", newline="\n")
    components = inventory.components(root, report)
    (dist / "sbom.cdx.json").write_text(json.dumps(sbom(name, facts, commit, components, epoch), indent=2) + "\n",
                                        encoding="utf-8", newline="\n")
    files = sorted(path.name for path in dist.iterdir() if path.is_file()
                   and path.name not in ("SHA256SUMS", "release-manifest.json"))
    manifest = {
        "name": name,
        **facts,
        "commit": commit,
        "source_date_epoch": epoch,
        "build_environment": "heltec_wifi_lora_32_V3_secure",
        "build_options": "default",
        "packages": report.get("packages", {}),
        "libraries": report.get("libraries", {}),
        "usage": report.get("usage", {}),
        "files": {file: {"bytes": (dist / file).stat().st_size, "sha256": sha256(dist / file)} for file in files},
        "evidence": "Build and host evidence only. Hardware acceptance: docs/en/ASSURANCE.md.",
    }
    (dist / "release-manifest.json").write_text(json.dumps(manifest, indent=2, sort_keys=True) + "\n",
                                                encoding="utf-8", newline="\n")
    sums = sorted(path.name for path in dist.iterdir() if path.is_file() and path.name != "SHA256SUMS")
    (dist / "SHA256SUMS").write_text("".join(f"{sha256(dist / file)}  {file}\n" for file in sums),
                                     encoding="utf-8", newline="\n")
    return manifest


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--report", type=Path, required=True, help="JSON from tools/ci/firmware_report.py")
    parser.add_argument("--dist", type=Path, required=True, help="empty output directory")
    parser.add_argument("--commit", required=True, help="full commit SHA of the release")
    parser.add_argument("--repository", required=True, help="owner/name on GitHub")
    parser.add_argument("--tag", help="release tag; must be v followed by the firmware version")
    parser.add_argument("--root", type=Path, default=ROOT)
    args = parser.parse_args(argv)
    if not re.fullmatch(r"[0-9a-f]{40}", args.commit):
        parser.error("--commit must be a full 40-digit SHA")
    if args.dist.exists() and any(args.dist.iterdir()):
        parser.error(f"{args.dist} is not empty")
    firmware = versions(args.root)["firmware"]
    if (args.root / "VERSION").read_text(encoding="utf-8").strip() != firmware:
        parser.error(f"VERSION differs from kFirmwareVersion {firmware}")
    if args.tag is not None and args.tag != f"v{firmware}":
        parser.error(f"tag {args.tag} does not match the firmware version {firmware}")
    manifest = build(args.root, args.report, args.dist, args.commit, args.repository)
    print(f"release {manifest['firmware']} at {manifest['commit']}: {len(manifest['files'])} files in {args.dist}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
