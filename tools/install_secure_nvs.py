# SPDX-License-Identifier: GPL-3.0-only
"""Check and install one wire-v7 NVS image into the alora_nvs partition of a Heltec board.

The firmware keeps its role record and credentials in the dedicated alora_nvs
partition, which the Arduino core never formats at startup (ERR-023). Upload
the firmware first, so the board has the partition table this tool expects.
"""
import argparse
from hashlib import md5, sha256
import json
import os
from pathlib import Path
import re
import struct
import sys
from zlib import crc32

from secure_provision import MANIFEST, NVS_SIZE, PARTITION_LABEL, generation_id


ROOT = Path(__file__).resolve().parents[1]
ENV = "heltec_wifi_lora_32_V3_secure"
FLASH_SIZE = 8 * 1024 * 1024
SECTOR_SIZE = 4096
TABLE_ADDRESS = 0x8000  # ESP32-S3 Arduino layout used by this PlatformIO environment.
TABLE_SIZE = 0xC00
ENTRY = struct.Struct("<HBBII16sI")
MD5_ENTRY_PREFIX = b"\xeb\xeb" + b"\xff" * 14
NAMESPACES = (b"alora_v7cfg\0", b"alora_sec\0")


def partition_ranges(table):
    """Return the offsets of alora_nvs, the default nvs and app0, and the app0 size."""
    if len(table) != TABLE_SIZE:
        raise ValueError("expected the 8 MB partition table binary")
    entries = {}
    ranges = []
    for start in range(0, len(table), ENTRY.size):
        magic, kind, subtype, address, size, raw_label, flags = ENTRY.unpack_from(table, start)
        if magic != 0x50AA:
            digest = md5(table[:start], usedforsecurity=False).digest()
            if (table[start:start + ENTRY.size] != MD5_ENTRY_PREFIX + digest or
                    any(value != 0xff for value in table[start + ENTRY.size:])):
                raise ValueError("partition table checksum or padding is invalid")
            break
        label = raw_label.split(b"\0", 1)[0]
        if (not label or label in entries or address % SECTOR_SIZE or size % SECTOR_SIZE or not size
                or address < TABLE_ADDRESS + SECTOR_SIZE or address + size > FLASH_SIZE):
            raise ValueError("invalid partition range or label")
        entries[label] = (kind, subtype, address, size, flags)
        ranges.append((address, address + size))
    else:
        raise ValueError("the partition table lacks a checksum entry")
    ranges.sort()
    if any(left[1] > right[0] for left, right in zip(ranges, ranges[1:])):
        raise ValueError("partition ranges overlap")
    target = entries.get(PARTITION_LABEL.encode())
    default = entries.get(b"nvs")
    app = entries.get(b"app0")
    for name, entry in ((PARTITION_LABEL, target), ("nvs", default)):
        if not entry or entry[:2] != (1, 2) or entry[3:] != (NVS_SIZE, 0):
            raise ValueError(f"expected one plain, writable 20 KiB {name} partition")
    if not app or app[:2] != (0, 0x10) or app[4] != 0:
        raise ValueError("expected the Arduino app0 partition")
    return target[2], default[2], app[2], app[3]


def nvs_pages(data):
    """Count pages with a valid NVS header. Erased pages are not counted."""
    count = 0
    for start in range(0, len(data), SECTOR_SIZE):
        page = data[start:start + SECTOR_SIZE]
        if page[:4] != b"\xff" * 4 and int.from_bytes(page[28:32], "little") == crc32(page[4:28], 0xffffffff):
            count += 1
    return count


def nvs_is_empty(data):
    # Every byte after the 32-byte page header includes the entry bitmap
    # or stored entries. Do not discard populated, deleted or corrupt entries.
    if len(data) != NVS_SIZE:
        return False
    for start in range(0, len(data), SECTOR_SIZE):
        page = data[start:start + SECTOR_SIZE]
        if page == b"\xff" * SECTOR_SIZE:
            continue
        if (page[:4] != b"\xfe\xff\xff\xff" or page[8] not in (0xFE, 0xFF)
                or page[9:28] != b"\xff" * 19 or page[32:] != b"\xff" * (SECTOR_SIZE - 32)
                or int.from_bytes(page[28:32], "little") != crc32(page[4:28], 0xffffffff)):
            return False
    return True


def classify(data):
    """empty, foreign (no NVS page, left by an earlier layout) or nvs (holds entries)."""
    if data is None or len(data) != NVS_SIZE:
        return "unreadable"
    if nvs_is_empty(data):
        return "empty"
    return "nvs" if nvs_pages(data) else "foreign"


def holds_credentials(data):
    return data is not None and len(data) == NVS_SIZE and all(name in data for name in NAMESPACES)


RECORD_HEADER = struct.Struct("<4sBHHHB")


def credential_record(data):
    """The wire-v7 credential record in an NVS image, or None.

    An installed record is one NVS blob; its 28 B header lies inside one
    32 B entry, and the keys follow it when the blob fits one page.
    """
    if not data:
        return None
    start = data.find(b"AL07")
    if start < 0 or start + 28 > len(data):
        return None
    _, role, network, gateway, node, count = RECORD_HEADER.unpack_from(data, start)
    keys = data[start + 28 + 32:start + 28 + 32 + 16 * count] if role == 1 else b""
    return {"role": role, "network": network, "gateway": gateway, "node": node, "count": count,
            "generation": generation_id(data[start + 12:start + 28]), "keys": keys}


def check_lineage(current, image, manifest, *, allow_unrelated=False, allow_reinstate=False):
    """Refuse an installation that would roll back a credential generation or undo a revocation."""
    board, new = credential_record(current), credential_record(image)
    if board is None or new is None:
        return
    if board["generation"] == new["generation"]:
        if board["role"] == new["role"] == 1 and not allow_reinstate:
            for position in range(min(board["count"], new["count"])):
                old_key = board["keys"][16 * position:16 * position + 16]
                new_key = new["keys"][16 * position:16 * position + 16]
                if len(old_key) == len(new_key) == 16 and old_key == bytes(16) and new_key != bytes(16):
                    raise ValueError(f"the image registers registry position {position} again, which this board "
                                     "has revoked. Use --allow-reinstate only on purpose")
        return
    if manifest and board["generation"] in manifest.get("ancestors", []):
        return
    if not allow_unrelated:
        raise ValueError(f"{PARTITION_LABEL} holds credential generation {board['generation']}, which is not an "
                         f"ancestor of the image's generation {new['generation']}. Installing it could restore an "
                         "older or foreign generation. Use --allow-unrelated only after comparing the manifests")


def verified_manifest(path, image):
    """The generation manifest next to an image, after checking the image's digest."""
    manifest_path = path.with_name(MANIFEST)
    try:
        manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    except (OSError, ValueError) as error:
        raise ValueError(f"cannot read {MANIFEST} next to the image ({error}). "
                         "Use --legacy-image only for an image made before generation manifests") from error
    if manifest.get("images", {}).get(path.name) != sha256(image).hexdigest():
        raise ValueError(f"{path.name} differs from its generation manifest; do not install it")
    return manifest


def install(esptool, port, table, firmware, image, apply, *, replace=False, migrate=False, manifest=None,
            allow_unrelated=False, allow_reinstate=False):
    target_at, default_at, app_at, app_size = partition_ranges(table)
    if (len(firmware) > app_size or not firmware.startswith(b"\xe9") or b"alora_v7cfg\0" not in firmware
            or PARTITION_LABEL.encode() + b"\0" not in firmware or b"SECURE_PROFILE," not in firmware):
        raise ValueError("build the secure firmware in the selected build directory")
    if not migrate and (not holds_credentials(image) or image[-SECTOR_SIZE:] != b"\xff" * SECTOR_SIZE):
        raise ValueError("expected a generated 20 KiB secure NVS image")

    with esptool.detect_chip(port=port) as rom:
        if rom.CHIP_NAME != "ESP32-S3":
            raise ValueError("the selected port is not an ESP32-S3")
        security = rom.get_security_info()
        flags = security["parsed_flags"]
        if (flags["SECURE_BOOT_EN"] or flags["SECURE_DOWNLOAD_ENABLE"] or
                bin(security["flash_crypt_cnt"]).count("1") % 2):
            raise ValueError("chip protection is enabled. Use the board's approved provisioning process")
        chip = esptool.run_stub(rom)
        esptool.attach_flash(chip)
        if esptool.detect_flash_size(chip) != "8MB":
            raise ValueError("only the verified 8 MB layout is supported")
        if esptool.read_flash(chip, TABLE_ADDRESS, TABLE_SIZE, no_progress=True) != table:
            raise ValueError("partition table differs from the local secure build. Upload that build first")
        if chip.flash_md5sum(app_at, len(firmware)).lower() != md5(firmware, usedforsecurity=False).hexdigest():
            raise ValueError("app0 differs from the local secure build. Upload that build first")
        if migrate:
            image = esptool.read_flash(chip, default_at, NVS_SIZE, no_progress=True)
            if not holds_credentials(image):
                raise ValueError("the default nvs partition holds no wire-v7 role and credentials to migrate")
        current = esptool.read_flash(chip, target_at, NVS_SIZE, no_progress=True)
        if current == image:
            return f"The selected image is already in {PARTITION_LABEL}. No flash write was needed."
        state = classify(current)
        if state == "unreadable":
            raise ValueError(f"{PARTITION_LABEL} could not be read safely")
        if not migrate:
            check_lineage(current, image, manifest, allow_unrelated=allow_unrelated, allow_reinstate=allow_reinstate)
        if state == "nvs" and not replace:
            raise ValueError(f"{PARTITION_LABEL} already holds NVS data. Use --replace only to rotate or "
                             "reprovision this board's credentials")
        if not apply:
            note = {"empty": "is empty", "foreign": "holds data from an earlier layout and will be overwritten",
                    "nvs": "holds NVS data that --replace will overwrite"}[state]
            return f"Checks passed. {PARTITION_LABEL} {note}. Re-run with --apply to install."
        esptool.write_flash(chip, [(target_at, image)])
        if esptool.read_flash(chip, target_at, NVS_SIZE, no_progress=True) != image:
            raise RuntimeError("readback differs. Keep the board in the loader and investigate")
        return (f"Installed into {PARTITION_LABEL} and read back. Reset the board, then check its role "
                "and node ID with status.")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--port", required=True, help="explicit port from pio device list")
    source = parser.add_mutually_exclusive_group(required=True)
    source.add_argument("--image", type=Path, help="private gateway-N.bin or client-N.bin")
    source.add_argument("--from-default-nvs", action="store_true",
                        help="move the role and credentials of a board provisioned before 0.3.0 into alora_nvs")
    parser.add_argument("--build-dir", type=Path, default=ROOT / ".pio" / "build" / ENV,
                        help="directory containing the secure build's firmware.bin and partitions.bin")
    parser.add_argument("--apply", action="store_true", help="write after the checks pass")
    parser.add_argument("--replace", action="store_true",
                        help="allow overwriting existing NVS data in alora_nvs (credential rotation)")
    parser.add_argument("--legacy-image", action="store_true",
                        help="install an image made before generation manifests (no digest check)")
    parser.add_argument("--allow-unrelated", action="store_true",
                        help="install a generation that does not descend from the one on the board")
    parser.add_argument("--allow-reinstate", action="store_true",
                        help="register a Client again that the board's Gateway record revoked")
    args = parser.parse_args()
    esptool_dir = Path(os.environ.get("PLATFORMIO_CORE_DIR", Path.home() / ".platformio")) / "packages/tool-esptoolpy"
    if not (esptool_dir / "esptool" / "__init__.py").is_file():
        parser.exit(1, "PlatformIO's esptool package is missing. Build the secure environment first.\n")
    sys.path.insert(0, str(esptool_dir))
    try:
        import esptool
    except ImportError:
        parser.exit(1, "Use PlatformIO's Python and install its ESP32 toolchain by building the secure environment.\n")
    try:
        image = None
        if args.image:
            path = args.image.resolve()
            if (ROOT in path.parents or not re.fullmatch(r"(?:gateway|client)-[1-9][0-9]{0,4}\.bin", path.name)
                    or path.stat().st_size != NVS_SIZE):
                raise ValueError("select a generated per-board NVS image from the private directory outside this checkout")
            image = path.read_bytes()
            manifest = None if args.legacy_image else verified_manifest(path, image)
            print(f"Selected {path.name} on {args.port}. Only connect the intended board.")
        else:
            manifest = None
            print(f"Migrating the default nvs partition on {args.port}. Only connect the intended board.")
        print(install(esptool, args.port, (args.build_dir / "partitions.bin").read_bytes(),
                      (args.build_dir / "firmware.bin").read_bytes(), image, args.apply,
                      replace=args.replace, migrate=args.from_default_nvs, manifest=manifest,
                      allow_unrelated=args.allow_unrelated, allow_reinstate=args.allow_reinstate))
    except (OSError, RuntimeError, ValueError, KeyError) as error:
        parser.exit(1, f"Installation stopped: {error}\n")


if __name__ == "__main__":
    main()
