# SPDX-License-Identifier: GPL-3.0-only
"""Check and install one wire-v7 NVS image on a fresh Heltec test board."""
import argparse
from hashlib import md5
import os
from pathlib import Path
import re
import struct
import sys
from zlib import crc32

from secure_provision import NVS_SIZE


ROOT = Path(__file__).resolve().parents[1]
ENV = "heltec_wifi_lora_32_V3_secure"
FLASH_SIZE = 8 * 1024 * 1024
SECTOR_SIZE = 4096
TABLE_ADDRESS = 0x8000  # ESP32-S3 Arduino layout used by this PlatformIO environment.
TABLE_SIZE = 0xC00
ENTRY = struct.Struct("<HBBII16sI")
MD5_ENTRY_PREFIX = b"\xeb\xeb" + b"\xff" * 14


def partition_ranges(table):
    if len(table) != TABLE_SIZE:
        raise ValueError("expected the Arduino 8 MB partition table binary")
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
    nvs = entries.get(b"nvs")
    app = entries.get(b"app0")
    if not nvs or nvs[:2] != (1, 2) or nvs[3:] != (NVS_SIZE, 0):
        raise ValueError("expected one plain, writable 20 KiB nvs partition")
    if not app or app[:2] != (0, 0x10) or app[4] != 0:
        raise ValueError("expected the Arduino app0 partition")
    return nvs[2], app[2], app[3]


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


def install(esptool, port, table, firmware, image, apply):
    nvs_at, app_at, app_size = partition_ranges(table)
    if (len(firmware) > app_size or not firmware.startswith(b"\xe9") or
            b"alora_v7cfg\0" not in firmware or b"SECURE_PROFILE," not in firmware):
        raise ValueError("build the secure firmware in the selected build directory")
    if (len(image) != NVS_SIZE or b"alora_v7cfg\0" not in image or b"alora_sec\0" not in image
            or image[-SECTOR_SIZE:] != b"\xff" * SECTOR_SIZE):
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
            raise ValueError("partition table differs from the local secure build")
        if chip.flash_md5sum(app_at, len(firmware)).lower() != md5(firmware, usedforsecurity=False).hexdigest():
            raise ValueError("app0 differs from the local secure build. Upload that build first")
        current = esptool.read_flash(chip, nvs_at, NVS_SIZE, no_progress=True)
        if current == image:
            return "The selected NVS image is already installed. No flash write was needed."
        if current is None or not nvs_is_empty(current):
            raise ValueError("NVS contains data or could not be read safely. Preserve it and use the manual procedure")
        if not apply:
            return "Checks passed. Re-run with --apply to install into empty NVS."
        esptool.write_flash(chip, [(nvs_at, image)])
        if esptool.read_flash(chip, nvs_at, NVS_SIZE, no_progress=True) != image:
            raise RuntimeError("NVS readback differs. Keep the board in the loader and investigate")
        return "NVS installed and read back. Reset the board, then check its role and node ID with status."


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", required=True, help="explicit port from pio device list")
    parser.add_argument("--image", type=Path, required=True, help="private gateway-N.bin or client-N.bin")
    parser.add_argument("--build-dir", type=Path, default=ROOT / ".pio" / "build" / ENV,
                        help="directory containing the secure build's firmware.bin and partitions.bin")
    parser.add_argument("--apply", action="store_true", help="write verified empty NVS after the checks")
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
        path = args.image.resolve()
        if (ROOT in path.parents or not re.fullmatch(r"(?:gateway|client)-[1-9][0-9]{0,4}\.bin", path.name)
                or path.stat().st_size != NVS_SIZE):
            raise ValueError("select a generated per-board NVS image from the private directory outside this checkout")
        print(f"Selected {path.name} on {args.port}. Only connect the intended board.")
        print(install(esptool, args.port, (args.build_dir / "partitions.bin").read_bytes(),
                      (args.build_dir / "firmware.bin").read_bytes(), path.read_bytes(), args.apply))
    except (OSError, RuntimeError, ValueError, KeyError) as error:
        parser.exit(1, f"Installation stopped: {error}\n")


if __name__ == "__main__":
    main()
