# SPDX-License-Identifier: GPL-3.0-only
import csv
from hashlib import md5
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from cryptography.hazmat.primitives.asymmetric import ec
from cryptography.hazmat.primitives.serialization import Encoding, PublicFormat
from esp_idf_nvs_partition_gen import nvs_partition_gen

from install_secure_nvs import ENTRY, MD5_ENTRY_PREFIX, TABLE_ADDRESS, TABLE_SIZE, install, nvs_is_empty, partition_ranges
from secure_provision import NVS_SIZE, board_entries, config_blob, provision, render_nvs


def blobs(path):
    with path.open(encoding="utf-8", newline="") as file:
        return {r["key"]: bytes.fromhex(r["value"]) for r in csv.DictReader(file) if r["type"] == "data"}


class SecureProvisionTests(unittest.TestCase):
    def test_matching_credentials_bound_to_role_and_revocation(self):
        with tempfile.TemporaryDirectory() as tmp:
            output = Path(tmp) / "offline"
            self.assertEqual(2, provision(output, 9, 2, 3, {3}, 3000))
            gateway = blobs(output / "gateway-2.csv")
            first = blobs(output / "client-1.csv")
            last = blobs(output / "client-4.csv")
            self.assertFalse((output / "client-3.csv").exists())
            self.assertEqual(config_blob(2, 9, 4, 2, 3000), last["device"])
            record = gateway["v7"]
            self.assertEqual(28 + 32 + 3 * 16, len(record))
            public = ec.derive_private_key(int.from_bytes(record[28:60], "big"), ec.SECP256R1()).public_key()
            self.assertEqual(public.public_bytes(Encoding.X962, PublicFormat.UncompressedPoint), first["v7"][28:93])
            self.assertEqual(record[12:28], first["v7"][12:28])
            self.assertEqual(record[60:76], first["v7"][-16:])
            self.assertEqual(bytes(16), record[76:92])
            self.assertEqual(record[92:108], last["v7"][-16:])
            with self.assertRaises(FileExistsError):
                provision(output, 9, 2, 3, set(), 3000)

    def test_invalid_inputs_fail_before_creation(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "offline"
            for count, revoked in ((129, set()), (1, {2}), (4, {6})):
                with self.assertRaises(ValueError):
                    provision(path, 1, 1, count, revoked, 3000)
                self.assertFalse(path.exists())

    def test_sdk_builds_nvs_image_with_full_registry_record(self):
        with tempfile.TemporaryDirectory() as tmp:
            output = Path(tmp) / "offline"
            provision(output, 1, 1, 128, set(range(3, 130)), 3000)
            for name in ("gateway-1", "client-2"):
                image = output / f"{name}.bin"
                subprocess.run([sys.executable, "-m", "esp_idf_nvs_partition_gen", "generate", str(output / f"{name}.csv"),
                                str(image), "0x5000"], check=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
                self.assertEqual(0x5000, image.stat().st_size)
                records = blobs(output / f"{name}.csv")
                direct = render_nvs(nvs_partition_gen, board_entries(records["device"], records["v7"]))
                self.assertTrue(direct == image.read_bytes(), "direct output differs from SDK CLI conversion")

    def test_binary_directory_contains_only_per_board_images(self):
        with tempfile.TemporaryDirectory() as tmp:
            output = Path(tmp) / "offline"
            script = Path(__file__).with_name("secure_provision.py")
            result = subprocess.run([sys.executable, str(script), "--out", str(output), "--bin",
                                     "--clients", "2", "--revoke", "3"], check=True, capture_output=True)
            self.assertIn(b"one Gateway and 1 Client NVS images", result.stdout)
            self.assertEqual({"gateway-1.bin", "client-2.bin"}, {p.name for p in output.iterdir()})
            for image in output.iterdir():
                self.assertEqual(NVS_SIZE, image.stat().st_size)
                self.assertFalse(nvs_is_empty(image.read_bytes()))
            with self.assertRaises(FileExistsError):
                provision(output, 1, 1, 1, set(), 3000, binary=True)


class InstallerFixture:
    CHIP_NAME = "ESP32-S3"

    def __init__(self, table, firmware):
        self.table = table
        self.firmware = firmware
        self.nvs = b"\xff" * NVS_SIZE
        self.flags = {"SECURE_BOOT_EN": False, "SECURE_DOWNLOAD_ENABLE": False}
        self.crypt_count = 0
        self.flash_size = "8MB"
        self.events = []
        self.store_write = True

    def detect_chip(self, *, port):
        self.events.append(("connect", port))
        return self

    def __enter__(self):
        return self

    def __exit__(self, *unused):
        self.events.append("close")

    def get_security_info(self):
        return {"parsed_flags": self.flags, "flash_crypt_cnt": self.crypt_count}

    def run_stub(self, chip):
        self.events.append("stub")
        return chip

    def attach_flash(self, chip):
        pass

    def detect_flash_size(self, chip):
        return self.flash_size

    def flash_md5sum(self, address, size):
        self.events.append(("app", address, size))
        return md5(self.firmware, usedforsecurity=False).hexdigest()

    def read_flash(self, chip, address, length, *, no_progress):
        self.events.append(("read", address, length))
        return self.table if address == TABLE_ADDRESS else self.nvs

    def write_flash(self, chip, images):
        for address, image in images:
            self.events.append(("write", address, len(image)))
            if self.store_write:
                self.nvs = image


class SecureInstallTests(unittest.TestCase):
    @staticmethod
    def with_checksum(entries):
        return (entries + MD5_ENTRY_PREFIX + md5(entries, usedforsecurity=False).digest()).ljust(TABLE_SIZE, b"\xff")

    def setUp(self):
        # Partition entry fields come from the Arduino default 8 MB table.
        nvs = ENTRY.pack(0x50AA, 1, 2, 0x9000, NVS_SIZE, b"nvs", 0)
        app0 = ENTRY.pack(0x50AA, 0, 0x10, 0x10000, 0x330000, b"app0", 0)
        self.table = self.with_checksum(nvs + app0)
        self.firmware = b"\xe9alora_v7cfg\0event=SECURE_PROFILE,"
        self.image = render_nvs(nvs_partition_gen, board_entries(b"mock role", b"mock credential"))
        self.fixture = InstallerFixture(self.table, self.firmware)

    def run_install(self, apply=False):
        return install(self.fixture, "COMx", self.table, self.firmware, self.image, apply)

    def assert_no_write(self):
        self.assertNotIn(("write", 0x9000, NVS_SIZE), self.fixture.events)

    def test_default_is_read_only_and_apply_verifies_one_nvs_write(self):
        self.assertIn("Checks passed", self.run_install())
        self.assert_no_write()
        self.fixture.events.clear()
        self.assertIn("read back", self.run_install(apply=True))
        self.assertEqual([("read", 0x9000, NVS_SIZE), ("write", 0x9000, NVS_SIZE),
                          ("read", 0x9000, NVS_SIZE), "close"], self.fixture.events[-4:])
        self.fixture.events.clear()
        self.assertIn("already installed", self.run_install(apply=True))
        self.assert_no_write()

    def test_protected_or_wrong_chip_stops_before_stub(self):
        for field, value in (("crypt_count", 1), ("CHIP_NAME", "ESP32-C3"),
                             ("flags", {"SECURE_BOOT_EN": True, "SECURE_DOWNLOAD_ENABLE": False}),
                             ("flags", {"SECURE_BOOT_EN": False, "SECURE_DOWNLOAD_ENABLE": True})):
            with self.subTest(field=field, value=value):
                self.fixture = InstallerFixture(self.table, self.firmware)
                setattr(self.fixture, field, value)
                with self.assertRaises(ValueError):
                    self.run_install(apply=True)
                self.assertNotIn("stub", self.fixture.events)
                self.assert_no_write()

    def test_different_flash_size_table_or_firmware_rejected(self):
        for field, value in (("flash_size", "4MB"), ("table", bytes(TABLE_SIZE)), ("firmware", b"other")):
            with self.subTest(field=field):
                self.fixture = InstallerFixture(self.table, self.firmware)
                setattr(self.fixture, field, value)
                with self.assertRaises(ValueError):
                    self.run_install(apply=True)
                self.assert_no_write()

    def test_occupied_or_unreadable_nvs_is_preserved(self):
        for value in (self.image[:-1] + b"\0", b"partial read", None):
            self.fixture.nvs = value
            with self.assertRaises(ValueError):
                self.run_install(apply=True)
            self.assert_no_write()

    def test_empty_initialized_page_is_distinct_from_used_or_erased_entry(self):
        page = nvs_partition_gen.Page(0, nvs_partition_gen.Page.VERSION2)
        initialized = bytes(page.page_buf).ljust(NVS_SIZE, b"\xff")
        self.assertTrue(nvs_is_empty(initialized))
        used = bytearray(initialized)
        used[32] = 0  # Slot was written and erased.
        self.assertFalse(nvs_is_empty(used))
        corrupt = bytearray(initialized)
        corrupt[28] ^= 1
        self.assertFalse(nvs_is_empty(corrupt))

    def test_readback_mismatch_fails_after_one_write(self):
        self.fixture.store_write = False
        with self.assertRaisesRegex(RuntimeError, "readback differs"):
            self.run_install(apply=True)
        self.assertEqual(1, self.fixture.events.count(("write", 0x9000, NVS_SIZE)))

    def test_overlapping_and_encrypted_layouts_fail_before_connection(self):
        for address, flags in ((0x10000, 0), (0x9000, 1)):
            nvs = ENTRY.pack(0x50AA, 1, 2, address, NVS_SIZE, b"nvs", flags)
            with self.assertRaises(ValueError):
                partition_ranges(self.with_checksum(nvs + self.table[ENTRY.size:2 * ENTRY.size]))

    def test_corrupt_local_table_and_unrecognized_nvs_image_are_rejected_before_connecting(self):
        table = bytearray(self.table)
        table[2 * ENTRY.size + 16] ^= 1
        with self.assertRaisesRegex(ValueError, "checksum"):
            install(self.fixture, "COMx", table, self.firmware, self.image, True)
        self.image = b"\xff" * NVS_SIZE
        with self.assertRaisesRegex(ValueError, "generated 20 KiB"):
            self.run_install(apply=True)
        self.assertEqual([], self.fixture.events)

    def test_local_plaintext_image_is_rejected_before_connection(self):
        self.firmware = b"\xe9plain v5"
        with self.assertRaisesRegex(ValueError, "secure firmware"):
            self.run_install(apply=True)
        self.assertEqual([], self.fixture.events)
