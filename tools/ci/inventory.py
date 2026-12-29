# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Dependency inventory and pin policy of the CI and release gates.

``check`` fails when a dependency is not pinned or when THIRD_PARTY.md
disagrees with the pins (docs/en/CI.md):

- every GitHub Action is pinned to a full commit SHA with its tag in a comment;
- the PlatformIO platform is a release archive and every library has an
  exact version;
- the Mbed TLS version of the native tests, the Python packages and RadioLib
  match the versions recorded in THIRD_PARTY.md;
- every CI lock file is fully hash-pinned and matches its input file;
- with ``--build-report``, the resolved Arduino core and RadioLib of a real
  firmware build match THIRD_PARTY.md.

``components`` returns the firmware components that the release SBOM lists.
"""
import argparse
import configparser
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
ACTION = re.compile(r"^\s*-?\s*uses:\s*(\S+)(.*)$", re.M)
FULL_SHA = re.compile(r"^[0-9a-f]{40}$")
EXACT = re.compile(r"^\d+\.\d+\.\d+$")
LOCK_LINE = re.compile(r"^([a-z0-9][a-z0-9._-]*)==(\S+) --hash=sha256:[0-9a-f]{64}$")
PIN = re.compile(r"^([A-Za-z0-9][A-Za-z0-9._-]*)==(\S+)$")


def third_party(root):
    """Return {dependency: (version, license)} from the THIRD_PARTY.md table."""
    table = {}
    for line in (root / "THIRD_PARTY.md").read_text(encoding="utf-8").splitlines():
        cells = [cell.strip() for cell in line.strip().strip("|").split("|")]
        if len(cells) != 3 or cells[0] in ("Dependency", "") or set(cells[0]) <= {"-"}:
            continue
        version = cells[1].split(",")[0].split(" ")[0]
        table[cells[0]] = (version, cells[2].split(",")[0].strip())
    return table


def normalize(name):
    """Return a package name in the normalized form of PEP 503."""
    return re.sub(r"[-_.]+", "-", name).lower()


def check_actions(root):
    """Return errors for workflow steps that use an action by tag or branch."""
    errors = []
    for workflow in sorted((root / ".github/workflows").glob("*.yml")):
        for target, rest in ACTION.findall(workflow.read_text(encoding="utf-8")):
            name = workflow.relative_to(root).as_posix()
            if target.startswith("./"):
                continue
            if target.startswith("docker://"):
                if "@sha256:" not in target:
                    errors.append(f"{name}: {target} must name an image digest")
                continue
            _, _, ref = target.partition("@")
            if not FULL_SHA.match(ref):
                errors.append(f"{name}: {target} must be pinned to a full commit SHA")
            elif "#" not in rest:
                errors.append(f"{name}: {target} needs its release tag in a comment")
    return errors


def check_platformio(root):
    """Return errors for an unpinned platform or library, and the RadioLib version."""
    config = configparser.ConfigParser(inline_comment_prefixes=(";",))
    config.read(root / "platformio.ini", encoding="utf-8")
    errors, radiolib = [], None
    for section in config.sections():
        if not section.startswith("env:"):
            continue
        options = config[section]
        parent = options.get("extends", "").strip()
        inherited = {}
        if parent:
            if not re.fullmatch(r"env:[\w-]+", parent) or parent not in config or "extends" in config[parent]:
                errors.append(f"platformio.ini [{section}]: unsupported extends {parent!r}; expected one base environment")
                continue
            inherited = config[parent]
        platform = options.get("platform", inherited.get("platform", "")).strip()
        pinned_native = platform.startswith("platformio/native@") and EXACT.fullmatch(platform.split("@", 1)[1])
        if not pinned_native and not re.fullmatch(r"https://\S+/releases/download/[^/]+/\S+\.zip", platform):
            errors.append(f"platformio.ini [{section}]: platform needs an exact native pin or release archive, not {platform!r}")
        for dependency in options.get("lib_deps", inherited.get("lib_deps", "")).split():
            _, _, version = dependency.partition("@")
            if not EXACT.match(version):
                errors.append(f"platformio.ini [{section}]: {dependency} needs an exact version")
            if dependency.lower().startswith("jgromes/radiolib@"):
                if radiolib is not None and version != radiolib:
                    errors.append(f"platformio.ini [{section}]: RadioLib pin differs between environments")
                radiolib = version
    return errors, radiolib


def read_pins(path):
    """Return {normalized name: version} for the exact pins of a requirements file."""
    pins = {}
    for line in path.read_text(encoding="utf-8").splitlines():
        line = line.split("#", 1)[0].strip() if not line.lstrip().startswith("#") else ""
        match = PIN.match(line.split(" ")[0]) if line else None
        if match:
            pins[normalize(match.group(1))] = match.group(2)
    return pins


def check_locks(root):
    """Return errors for CI lock files that are not hash-pinned or are stale."""
    errors = []
    for source in sorted((root / "tools/ci").glob("*.in")):
        lock = source.with_suffix(".txt")
        name = lock.relative_to(root).as_posix()
        if not lock.is_file():
            errors.append(f"{name}: missing; run tools/ci/pin_requirements.py {source.name}")
            continue
        locked = {}
        for line in lock.read_text(encoding="utf-8").splitlines():
            if not line or line.startswith("#"):
                continue
            match = LOCK_LINE.match(line)
            if not match:
                errors.append(f"{name}: not hash-pinned: {line[:60]}")
                continue
            locked[normalize(match.group(1))] = match.group(2)
        for line in source.read_text(encoding="utf-8").splitlines():
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            match = PIN.match(line)
            if not match:
                errors.append(f"{source.relative_to(root).as_posix()}: {line} needs an exact == pin")
            elif locked.get(normalize(match.group(1))) != match.group(2):
                errors.append(f"{name}: {match.group(1)}=={match.group(2)} is not locked; regenerate the lock")
    return errors


def mbedtls_version(root):
    """Return the Mbed TLS version that tools/ci/fetch_mbedtls.sh downloads."""
    match = re.search(r"^VERSION=(\S+)$", (root / "tools/ci/fetch_mbedtls.sh").read_text(encoding="utf-8"), re.M)
    return match.group(1) if match else None


def check(root, build_report=None):
    """Return the list of inventory and pin errors."""
    root = Path(root)
    errors = check_actions(root)
    platform_errors, radiolib = check_platformio(root)
    errors += platform_errors + check_locks(root)
    recorded = third_party(root)
    pins = read_pins(root / "tools/ci/requirements.in")
    expected = {
        "RadioLib": radiolib,
        "Mbed TLS": mbedtls_version(root),
        "Python cryptography": pins.get("cryptography"),
        "ESP-IDF NVS Partition Generator": pins.get("esp-idf-nvs-partition-gen"),
    }
    if build_report is not None:
        report = json.loads(Path(build_report).read_text(encoding="utf-8"))
        expected["Arduino-ESP32"] = report.get("packages", {}).get("framework-arduinoespressif32")
        resolved = report.get("libraries", {}).get("RadioLib")
        if resolved != radiolib:
            errors.append(f"build report: RadioLib resolved to {resolved}, platformio.ini pins {radiolib}")
    for dependency, version in expected.items():
        if dependency not in recorded:
            errors.append(f"THIRD_PARTY.md: no row for {dependency}")
        elif version != recorded[dependency][0]:
            errors.append(f"THIRD_PARTY.md: {dependency} records {recorded[dependency][0]}, the build uses {version}")
    return errors


def components(root, report):
    """Return the firmware components of a build report for the SBOM.

    A license is given only where THIRD_PARTY.md records one.
    """
    recorded = third_party(Path(root))
    packages, libraries = report.get("packages", {}), report.get("libraries", {})

    def entry(name, version, purl, record=None, kind="library"):
        item = {"name": name, "version": version, "type": kind, "purl": purl}
        if record and record in recorded:
            item["license"] = recorded[record][1]
        return item

    items = []
    if "RadioLib" in libraries:
        version = libraries["RadioLib"]
        items.append(entry("RadioLib", version, f"pkg:github/jgromes/radiolib@{version}", "RadioLib"))
    core = packages.get("framework-arduinoespressif32")
    if core:
        items.append(entry("arduino-esp32", core, f"pkg:github/espressif/arduino-esp32@{core}", "Arduino-ESP32",
                           "framework"))
    libs = packages.get("framework-arduinoespressif32-libs")
    if libs:
        items.append(entry("arduino-esp32-libs (prebuilt ESP-IDF, includes Mbed TLS)", libs,
                           f"pkg:generic/framework-arduinoespressif32-libs@{libs}", None, "framework"))
    toolchain = packages.get("toolchain-xtensa-esp-elf")
    if toolchain:
        items.append(entry("toolchain-xtensa-esp-elf (GCC runtime libraries)", toolchain,
                           f"pkg:generic/toolchain-xtensa-esp-elf@{toolchain}", None, "library"))
    return items


def main(argv=None):
    parser = argparse.ArgumentParser(description="Check the dependency pins and THIRD_PARTY.md.")
    parser.add_argument("--root", type=Path, default=ROOT)
    parser.add_argument("--build-report", type=Path, help="JSON from tools/ci/firmware_report.py")
    args = parser.parse_args(argv)
    errors = check(args.root, args.build_report)
    for error in errors:
        print(f"INVENTORY: {error}", file=sys.stderr)
    print(f"inventory: {len(errors)} errors")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
