# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Check and install one NVS image with role and credentials into the alora_nvs partition of a Heltec board.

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

import regional_profiles
from secure_provision import (CONFIG_MAGIC, CONFIG_SCHEMA, CREDENTIAL_MAGIC, LEGACY_CREDENTIAL_MAGIC,
                              MANIFEST, MANIFEST_FORMAT, MAX_CLIENTS, NVS_SIZE,
                              PARTITION_LABEL, PROFILE_DIGEST_BYTES, config_checksum, generation_id,
                              load_manifest, network_profile_digest)


ROOT = Path(__file__).resolve().parents[1]
ENV = "heltec_wifi_lora_32_V3_secure"
FLASH_SIZE = 8 * 1024 * 1024
SECTOR_SIZE = 4096
TABLE_ADDRESS = 0x8000  # ESP32-S3 Arduino layout used by this PlatformIO environment.
TABLE_SIZE = 0xC00
ENTRY = struct.Struct("<HBBII16sI")
MD5_ENTRY_PREFIX = b"\xeb\xeb" + b"\xff" * 14
BOARDS_FILE = "installed-boards.json"  # Private, beside the images. Never print a chip address.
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
    if b"alora_fifo" in entries and entries[b"alora_fifo"] != (1, 0x40, 0x680000, 0x40000, 0):
        raise ValueError("unexpected alora_fifo range or flags")
    return target[2], default[2], app[2], app[3]


def valid_page(page):
    return (page[:4] in (b"\xf8\xff\xff\xff", b"\xfc\xff\xff\xff", b"\xfe\xff\xff\xff")
            and page[8] in (0xFE, 0xFF)
            and int.from_bytes(page[28:32], "little") == crc32(page[4:28], 0xffffffff))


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
    """Distinguish blank, recognizable and ambiguous destinations."""
    if data is None or len(data) != NVS_SIZE:
        return "unreadable"
    if nvs_is_empty(data):
        return "empty"
    for start in range(0, len(data), SECTOR_SIZE):
        page = data[start:start + SECTOR_SIZE]
        if page != b"\xff" * SECTOR_SIZE and not valid_page(page):
            return "ambiguous"
    return "nvs"


def holds_credentials(data):
    return data is not None and len(data) == NVS_SIZE and all(name in data for name in NAMESPACES)


RECORD_HEADER = struct.Struct("<4sBHHHB")
RECORD_PREFIX_BYTES = RECORD_HEADER.size + 16
PROFILE_BINDING_FIRMWARE = b"security_profile_mismatch\0"


def nvs_entries(data):
    """Yield live NVS entry headers and their in-page payloads."""
    if not data or len(data) != NVS_SIZE:
        return
    for start in range(0, len(data), SECTOR_SIZE):
        page = data[start:start + SECTOR_SIZE]
        if not valid_page(page):
            continue
        slot = 0
        while slot < 126:
            offset = 64 + slot * 32
            header = page[offset:offset + 32]
            span = header[2]
            live = ((page[32 + slot // 4] >> (2 * (slot % 4))) & 3) == 2
            valid = (1 <= span <= 126 - slot and int.from_bytes(header[4:8], "little")
                     == crc32(header[:4] + header[8:], 0xffffffff))
            if live and not valid:
                raise ValueError("an NVS live entry has an invalid header")
            if live and valid:
                yield header, page[offset + 32:offset + span * 32]
            slot += span if live and valid else 1


def nvs_blob(data, namespace, key):
    """Read a named blob, including ESP-IDF version 2 blobs split across pages."""
    entries = list(nvs_entries(data))
    indexes = [header[24] for header, _ in entries if header[:3] == b"\x00\x01\x01"
               and header[8:24].split(b"\0", 1)[0] == namespace]
    if len(indexes) != 1:
        return None
    chunks, roots = {}, []
    for header, payload in entries:
        if header[0] != indexes[0] or header[8:24].split(b"\0", 1)[0] != key:
            continue
        kind = header[1]
        if kind == 0x48:
            roots.append((int.from_bytes(header[24:28], "little"), header[28], header[29]))
        elif kind in (0x41, 0x42):
            length = int.from_bytes(header[24:26], "little")
            if length > len(payload) or crc32(payload[:length], 0xffffffff) != int.from_bytes(header[28:32], "little"):
                continue
            index = header[3]
            if index in chunks:
                return None
            chunks[index] = payload[:length]
            if kind == 0x41:
                roots.append((length, 1, index))
    if len(roots) != 1:
        return None
    size, count, first = roots[0]
    try:
        blob = b"".join(chunks[index] for index in range(first, first + count))
    except KeyError:
        return None
    return blob if len(blob) == size else None


def credential_record(data):
    """The live credential record in an NVS image, or None."""
    record = nvs_blob(data, b"alora_sec", b"v7")
    if not record or len(record) < RECORD_PREFIX_BYTES:
        return None
    magic, role, network, gateway, node, count = RECORD_HEADER.unpack_from(record)
    if magic not in (LEGACY_CREDENTIAL_MAGIC, CREDENTIAL_MAGIC) or role not in (1, 2) or not 1 <= count <= MAX_CLIENTS:
        return None
    keys_end = RECORD_PREFIX_BYTES + (32 + 16 * count if role == 1 else 65 + 16)
    bound = magic == CREDENTIAL_MAGIC
    if len(record) != keys_end + (PROFILE_DIGEST_BYTES if bound else 0):
        return None
    keys = record[RECORD_PREFIX_BYTES + 32:keys_end] if role == 1 else b""
    signer = record[RECORD_PREFIX_BYTES:RECORD_PREFIX_BYTES + 65] if role == 2 else None
    return {"role": role, "network": network, "gateway": gateway, "node": node, "count": count,
            "generation": generation_id(record[12:RECORD_PREFIX_BYTES]), "keys": keys,
            "profile_digest": record[keys_end:] if bound else None, "signer": signer}


def check_role_identity(data, record):
    role = nvs_blob(data, b"alora_v7cfg", b"device")
    schemas = {24: 1, 32: 2, 36: CONFIG_SCHEMA}
    if not role or len(role) not in schemas or struct.unpack_from("<IH", role) != (CONFIG_MAGIC, schemas[len(role)]):
        raise ValueError("the role record has an invalid schema")
    if config_checksum(role[:-4]) != struct.unpack_from("<I", role, len(role) - 4)[0]:
        raise ValueError("the role record checksum is invalid")
    if (role[6], *struct.unpack_from("<HHH", role, 8)) != (
            record["role"], record["network"], record["node"], record["gateway"]):
        raise ValueError("role record identity differs from the credential")
    return role


def check_profile_binding(image, manifest, firmware):
    record = credential_record(image)
    if record is None:
        raise ValueError("the image lacks a readable credential record")
    role = check_role_identity(image, record)
    digest = record["profile_digest"]
    if digest is None:
        if manifest and manifest.get("format") == MANIFEST_FORMAT:
            raise ValueError("the image lacks the manifest's credential profile binding")
        return
    if not manifest or manifest.get("format") != MANIFEST_FORMAT:
        raise ValueError("profile-bound credentials require their generation manifest")
    try:
        expected = network_profile_digest(manifest["network_profile"])
    except (KeyError, TypeError, ValueError) as error:
        raise ValueError("invalid network profile in the generation manifest") from error
    if (digest != expected or record["generation"] != manifest.get("generation")
            or record["network"] != manifest.get("network") or record["gateway"] != manifest.get("gateway")):
        raise ValueError("credential generation or network profile differs from the manifest")
    if len(role) != 36:
        raise ValueError("profile-bound credentials require a schema 3 role record")
    if role[15] & ~1 or role[27]:
        raise ValueError("role record reserved fields are invalid")
    role_profile = {"frequency_khz": struct.unpack_from("<I", role, 20)[0],
                    "tx_power_dbm": struct.unpack_from("<b", role, 24)[0],
                    "payload_bytes": role[14], "regional_profile_id": role[25]}
    if network_profile_digest(role_profile) != expected:
        raise ValueError("role record network profile differs from the manifest")
    profile_name = next(name for name, profile in regional_profiles.PROFILES.items() if profile["id"] == role[25])
    gain, loss = struct.unpack_from("<hH", role, 28)
    rf_error = regional_profiles.check(profile_name, role[26], role_profile["frequency_khz"],
                                      role_profile["tx_power_dbm"], gain, loss, bool(role[15]), role[6] == 1)
    if rf_error:
        raise ValueError(f"role record fails the regional RF profile: {rf_error}")
    if PROFILE_BINDING_FIRMWARE not in firmware:
        raise ValueError("the selected firmware cannot load profile-bound credentials")


def session_blob(data, key):
    namespace = b"alora_ses"
    value = nvs_blob(data, namespace, key)
    if value is not None:
        return value
    entries = list(nvs_entries(data))
    indices = [header[24] for header, _ in entries if header[:3] == b"\x00\x01\x01"
               and header[8:24].split(b"\0", 1)[0] == namespace]
    if len(indices) > 1 or any(header[0] in indices and header[8:24].split(b"\0", 1)[0] == key
                               for header, _ in entries):
        raise ValueError("a session counter could not be read safely")
    return None


def session_order(data, role):
    value = session_blob(data, b"gateway" if role == 1 else b"floor")
    if value is None:
        return 0
    if len(value) != 4:
        raise ValueError("the session record could not be read safely")
    return int.from_bytes(value, "little")


def client_boot_order(data):
    value = session_blob(data, b"boot_v8")
    if value is None:
        return 0
    if len(value) != 8:
        raise ValueError("the client boot counter could not be read safely")
    upper, inverse = struct.unpack("<II", value)
    if not 0 < upper <= 0xfffff or upper ^ inverse != 0xffffffff:
        raise ValueError("the client boot counter could not be read safely")
    return upper


def check_lineage(current, image, manifest, *, allow_unrelated=False, allow_reinstate=False,
                  allow_identity_change=False):
    """Refuse an installation that would roll back a credential generation or undo a revocation."""
    board, new = credential_record(current), credential_record(image)
    if board is None and holds_credentials(current) and not allow_unrelated:
        raise ValueError("the installed credential generation could not be read. Use --allow-unrelated only "
                         "after verifying the intended replacement")
    if board is None or new is None:
        return
    same_identity = all(board[field] == new[field] for field in ("role", "network", "gateway", "node"))
    if not same_identity and not allow_identity_change:
        raise ValueError("board identity differs from the image. Use --allow-identity-change only for deliberate reassignment")
    same_generation = board["generation"] == new["generation"]
    if same_identity and (same_generation or board["role"] == 1 or board["signer"] == new["signer"]):
        if session_order(image, new["role"]) < session_order(current, board["role"]):
            raise ValueError("the image would lower the installed session order")
    if same_generation:
        if same_identity and board["role"] == 2 and client_boot_order(image) < client_boot_order(current):
            raise ValueError("the image would lower the installed client boot counter. Use a new credential generation")
        if board["profile_digest"] != new["profile_digest"]:
            raise ValueError("the network profile changed within the same credential generation")
        if same_identity and board["role"] == 1 and not allow_reinstate:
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
    try:
        manifest = load_manifest(path.parent)
    except ValueError as error:
        if isinstance(error.__cause__, FileNotFoundError):
            raise ValueError(f"cannot open {MANIFEST}. Use --legacy-image only for a pre-manifest image") from error
        raise
    images = manifest.get("images")
    if not isinstance(images, dict) or images.get(path.name) != sha256(image).hexdigest():
        raise ValueError(f"{path.name} differs from its generation manifest; do not install it")
    return manifest


def claim_board(path, image, mac, *, record, allow_second_board=False):
    """Refuse an image that another chip holds, and record the chip of this one (ERR-256).

    Two boards with one Client image send in the same slot, and one takes the ACK of the other.
    """
    try:
        boards = json.loads(path.read_text(encoding="ascii"))
    except FileNotFoundError:
        boards = {}
    except ValueError as error:
        raise ValueError(f"{path.name} is damaged. Restore it, or find out which board holds each image") from error
    if not isinstance(boards, dict) or not all(isinstance(value, str) for value in boards.values()):
        raise ValueError(f"{path.name} is damaged. Restore it, or find out which board holds each image")
    key, chip = sha256(image).hexdigest(), bytes(mac).hex()
    known = boards.get(key)
    if known not in (None, chip) and not allow_second_board:
        raise ValueError("this image was installed on another board. Two boards with one image lose data without a "
                         "sign. Use --allow-second-board only if the first board is erased or out of service")
    if record and known != chip:
        draft = path.with_name(path.name + ".new")
        draft.unlink(missing_ok=True)
        with os.fdopen(os.open(draft, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600), "w", encoding="ascii") as file:
            json.dump(boards | {key: chip}, file, indent=2)
        os.replace(draft, path)


def install(esptool, port, table, firmware, image, apply, *, replace=False, migrate=False, manifest=None,
            allow_unrelated=False, allow_reinstate=False, allow_identity_change=False,
            boards_file=None, allow_second_board=False):
    target_at, default_at, app_at, app_size = partition_ranges(table)
    if (len(firmware) > app_size or not firmware.startswith(b"\xe9") or b"alora_v7cfg\0" not in firmware
            or PARTITION_LABEL.encode() + b"\0" not in firmware or b"SECURE_PROFILE," not in firmware):
        raise ValueError("build the secure firmware in the selected build directory")
    if not migrate and (not holds_credentials(image) or image[-SECTOR_SIZE:] != b"\xff" * SECTOR_SIZE):
        raise ValueError("expected a generated 20 KiB secure NVS image")
    if not migrate:
        check_profile_binding(image, manifest, firmware)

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
            check_profile_binding(image, None, firmware)
        if classify(image) != "nvs":
            raise ValueError("the source image has ambiguous NVS data")
        incoming = credential_record(image)
        if session_order(image, incoming["role"]) == 0xffffffff:
            raise ValueError("the source image has exhausted session order")
        current = esptool.read_flash(chip, target_at, NVS_SIZE, no_progress=True)

        def claim(record):
            if boards_file is not None:
                claim_board(boards_file, image, chip.read_mac(), record=record, allow_second_board=allow_second_board)

        claim(record=current == image)
        if current == image:
            return f"The selected image is already in {PARTITION_LABEL}. No flash write was needed."
        state = classify(current)
        if state == "unreadable":
            raise ValueError(f"{PARTITION_LABEL} could not be read safely")
        installed = credential_record(current) if state == "nvs" else None
        if state == "ambiguous" or (state == "nvs" and installed is None):
            raise ValueError(f"{PARTITION_LABEL} contains ambiguous data. Preserve it for offline recovery.")
        if installed is not None:
            check_role_identity(current, installed)
        if migrate and state == "nvs":
            raise ValueError(f"migration requires an unused {PARTITION_LABEL}. Select a generated image for replacement.")
        check_lineage(current, image, manifest, allow_unrelated=allow_unrelated, allow_reinstate=allow_reinstate,
                      allow_identity_change=allow_identity_change)
        if state == "nvs" and not replace:
            raise ValueError(f"{PARTITION_LABEL} already holds NVS data. Use --replace only to rotate or "
                             "reprovision this board's credentials")
        if not apply:
            note = {"empty": "is empty", "nvs": "holds NVS data that --replace will overwrite"}[state]
            return f"Checks passed. {PARTITION_LABEL} {note}. Re-run with --apply to install."
        claim(record=True)  # Before the write, because an interrupted write can leave a usable record.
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
    parser.add_argument("--allow-identity-change", action="store_true",
                        help="deliberately assign a different network, role or node to a recognizable board")
    parser.add_argument("--allow-second-board", action="store_true",
                        help="install an image that another board got, only if that board is erased or out of service")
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
                      allow_unrelated=args.allow_unrelated, allow_reinstate=args.allow_reinstate,
                      allow_identity_change=args.allow_identity_change,
                      boards_file=path.with_name(BOARDS_FILE) if args.image else None,
                      allow_second_board=args.allow_second_board))
    except (OSError, RuntimeError, ValueError, KeyError) as error:
        parser.exit(1, f"Installation stopped: {error}\n")


if __name__ == "__main__":
    main()
