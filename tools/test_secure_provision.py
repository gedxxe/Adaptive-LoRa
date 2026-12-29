# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
import contextlib
import csv
import hashlib
from hashlib import md5
import io
import json
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

from cryptography.hazmat.primitives.asymmetric import ec
from cryptography.hazmat.primitives.serialization import Encoding, PublicFormat
from esp_idf_nvs_partition_gen import nvs_partition_gen

from install_secure_nvs import (BOARDS_FILE, ENTRY, MD5_ENTRY_PREFIX, PROFILE_BINDING_FIRMWARE, TABLE_ADDRESS, TABLE_SIZE,
                                check_lineage, classify,
                                credential_record, install, nvs_is_empty, partition_ranges, verified_manifest)
from secure_provision import (MANIFEST, MAX_FREQUENCY_KHZ, MIN_FREQUENCY_KHZ, NVS_SIZE, board_entries, config_blob,
                              credential_blob, generation_id, load_manifest, load_profile, main,
                              network_profile_digest, provision, render_nvs, tenths)
import regional_profiles

PROFILES = Path(__file__).with_name("profiles")
# Schema 3 golden vectors shared with test/test_role_config/test_main.cpp.
GOLDEN_CLIENT = bytes.fromhex("4d46444303000200090005000400300060ea00009c0f0e000e01010014000500" "5a726878")
GOLDEN_GATEWAY = bytes.fromhex("4d464443030001010100010001004001b80b000038f60d00f702010000000000" "fa880df8")
# The test installation of test/support/rf_test_site.h: every board power and
# channel passes. A test fixture, not a site recommendation.
SITE = {"frequency_khz": 915000, "tx_power_dbm": 22}
RF = {**SITE, "rf_profile": "US_FCC_15_249", "antenna_gain_ddbi": -100, "feeder_loss_ddb": 300}
RECORD = "<IHBBHHHBBIIbBBBhHI"


def blobs(path):
    with path.open(encoding="utf-8", newline="") as file:
        return {r["key"]: bytes.fromhex(r["value"]) for r in csv.DictReader(file) if r["type"] == "data"}


class SecureProvisionTests(unittest.TestCase):
    def test_profile_preflight_generates_no_output_or_key(self):
        with (contextlib.redirect_stdout(io.StringIO()) as result,
              patch("secure_provision.ec.generate_private_key") as generate):
            main(["--check", "--profile", str(PROFILES / "bench-pair.json")])
        generate.assert_not_called()
        self.assertIn("PASS: offline deployment settings", result.getvalue())

    def test_python_provisioning_requires_every_site_parameter(self):
        site = dict(RF, frequency_khz=915000, tx_power_dbm=22)
        with tempfile.TemporaryDirectory() as tmp:
            for name in site:
                with self.subTest(name=name):
                    output = Path(tmp) / name
                    with self.assertRaises((ValueError, TypeError)):
                        provision(output, 1, 1, 1, set(), 3000, **{k: v for k, v in site.items() if k != name})
                    self.assertFalse(output.exists())

    def test_python_role_encoder_rejects_invalid_site_and_identity(self):
        site = dict(RF, frequency_khz=915000, tx_power_dbm=22)
        for role, node, changes in ((True, 1, {}), (2, 1, {}), (2, 2, {"band_filter": 1}),
                                    (2, 2, {"antenna_gain_ddbi": True}), (2, 2, {"frequency_khz": 868000})):
            with self.subTest(role=role, node=node, changes=changes):
                with self.assertRaises(ValueError):
                    config_blob(role, 1, node, 1, 3000, **{**site, **changes})

    def test_loading_a_profile_applies_role_validation(self):
        profile = json.loads((PROFILES / "bench-pair.json").read_text(encoding="utf-8"))
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "invalid.json"
            for key, value in (("frequency_khz", 1), ("profile_version", 2.0), ("clients", True)):
                with self.subTest(key=key):
                    path.write_text(json.dumps({**profile, key: value}), encoding="utf-8")
                    with self.assertRaises(ValueError):
                        load_profile(path)

    def test_matching_credentials_bound_to_role_and_revocation(self):
        with tempfile.TemporaryDirectory() as tmp:
            output = Path(tmp) / "offline"
            self.assertEqual(2, provision(output, 9, 2, 3, {3}, 3000, **RF))
            gateway = blobs(output / "gateway-2.csv")
            first = blobs(output / "client-1.csv")
            last = blobs(output / "client-4.csv")
            self.assertFalse((output / "client-3.csv").exists())
            self.assertEqual(config_blob(2, 9, 4, 2, 3000, workload="synthetic", **RF), last["device"])
            self.assertEqual(config_blob(1, 9, 2, 2, 3000, **RF), gateway["device"])
            record = gateway["v7"]
            self.assertEqual(b"AL08", record[:4])
            self.assertEqual(28 + 32 + 3 * 16 + 32, len(record))
            public = ec.derive_private_key(int.from_bytes(record[28:60], "big"), ec.SECP256R1()).public_key()
            self.assertEqual(public.public_bytes(Encoding.X962, PublicFormat.UncompressedPoint), first["v7"][28:93])
            self.assertEqual(record[12:28], first["v7"][12:28])
            self.assertEqual(record[60:76], first["v7"][93:109])
            self.assertEqual(bytes(16), record[76:92])
            self.assertEqual(record[92:108], last["v7"][93:109])
            manifest = json.loads((output / MANIFEST).read_text(encoding="utf-8"))
            self.assertEqual(2, manifest["format"])
            profile = manifest["network_profile"]
            self.assertEqual({"frequency_khz": 915000, "tx_power_dbm": 22, "payload_bytes": 32,
                              "regional_profile_id": 2}, profile)
            digest = hashlib.sha256(bytes.fromhex("38f60d00162002")).digest()
            self.assertEqual(digest, record[-32:])
            self.assertEqual(digest, first["v7"][-32:])
            self.assertEqual(digest, last["v7"][-32:])
            with self.assertRaises(FileExistsError):
                provision(output, 9, 2, 3, set(), 3000, **RF)

    def test_role_record_matches_the_firmware_golden_vectors(self):
        self.assertEqual(GOLDEN_CLIENT, config_blob(2, 9, 5, 4, 60000, frequency_khz=921500, tx_power_dbm=14,
                                                    payload_bytes=48, workload="application", rf_profile="ID_920_923",
                                                    antenna_gain_ddbi=20, feeder_loss_ddb=5))
        self.assertEqual(GOLDEN_GATEWAY, config_blob(1, 1, 1, 1, 3000, frequency_khz=915000, tx_power_dbm=-9, payload_bytes=64,
                                                     workload="synthetic", rf_profile="US_FCC_15_249",
                                                     antenna_gain_ddbi=0, feeder_loss_ddb=0, band_filter=True))
        self.assertEqual((902063, 927937), (MIN_FREQUENCY_KHZ, MAX_FREQUENCY_KHZ))

    def test_example_profiles_generate_matching_records(self):
        profiles = sorted(PROFILES.glob("*.json"))
        self.assertGreaterEqual(len(profiles), 2)
        for path in profiles:
            settings = load_profile(path)
            with tempfile.TemporaryDirectory() as tmp:
                output = Path(tmp) / "offline"
                arguments = dict(settings)
                count = provision(output, arguments.pop("network"), arguments.pop("gateway"), arguments.pop("clients"),
                                  arguments.pop("revoked"), arguments.pop("interval"), **arguments)
                self.assertEqual(settings["clients"] - len(settings["revoked"]), count)
                for board in output.glob("*.csv"):
                    record = blobs(board)["device"]
                    fields = struct.unpack(RECORD, record)
                    role, workload, network = fields[2], fields[3], fields[4]
                    self.assertEqual((3, settings["network"]), (fields[1], network), path.name)
                    profile = regional_profiles.PROFILES[settings["rf_profile"]]
                    self.assertEqual((profile["id"], profile["revision"]), (fields[12], fields[13]), path.name)
                    self.assertEqual((settings["antenna_gain_ddbi"], settings["feeder_loss_ddb"]),
                                     (fields[15], fields[16]), path.name)
                    self.assertEqual(int(settings["band_filter"]), fields[8], path.name)
                    self.assertEqual(settings["payload_bytes"], fields[7], path.name)
                    self.assertEqual(settings["interval"], fields[9], path.name)
                    self.assertEqual(settings["frequency_khz"], fields[10], path.name)
                    self.assertEqual(settings["tx_power_dbm"], fields[11], path.name)
                    self.assertEqual(0 if role == 1 else {"application": 0, "synthetic": 1}[settings["workload"]],
                                     workload, path.name)

    def test_payload_ceiling_leaves_room_behind_the_record_header(self):
        settings = dict(json.loads((PROFILES / "bench-pair.json").read_text(encoding="utf-8")), workload="application")
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "profile.json"
            for size, accepted in ((1, False), (6, False), (7, True), (64, True), (65, False)):
                path.write_text(json.dumps(dict(settings, payload_bytes=size)), encoding="utf-8")
                with self.subTest(size=size):
                    if accepted:
                        with contextlib.redirect_stdout(io.StringIO()):
                            main(["--check", "--profile", str(path)])
                    else:
                        messages = io.StringIO()
                        with contextlib.redirect_stderr(messages), self.assertRaises(SystemExit) as stop:
                            main(["--check", "--profile", str(path)])
                        self.assertEqual(1, stop.exception.code)
                        self.assertIn("payload ceiling must lie between 7 and 64 B", messages.getvalue())

    def test_profile_errors_stop_before_creation(self):
        base = json.loads((PROFILES / "bench-pair.json").read_text(encoding="utf-8"))
        cases = [{"profile_version": 3}, {"unknown": 1}, {"frequency_khz": None}, {"clients": "8"},
                 {"network": True}, {"frequency_khz": MIN_FREQUENCY_KHZ - 1}, {"frequency_khz": MAX_FREQUENCY_KHZ + 1},
                 {"frequency_khz": 868100}, {"tx_power_dbm": -10}, {"tx_power_dbm": 23}, {"payload_bytes": 0},
                 {"payload_bytes": 65}, {"payload_bytes": 16}, {"workload": "bench"}, {"revoke": 3},
                 {"revoke": [2]}, {"interval_ms": 999}, {"gateway": 65535}, {"profile_version": 1},
                 {"rf_profile": "EU_868_SRD"}, {"rf_profile": "XX"}, {"rf_profile": None}, {"antenna_gain_dbi": 2.55},
                 {"antenna_gain_dbi": "x"}, {"feeder_loss_db": -0.1}, {"tx_power_dbm": 0}, {"band_filter": "yes"},
                 {"tx_power_dbm": -4}, {"antenna_gain_dbi": None}]
        with tempfile.TemporaryDirectory() as tmp:
            for change in cases:
                profile = dict(base)
                profile.update(change)
                for name in ("frequency_khz", "rf_profile", "antenna_gain_dbi"):
                    if name in change and change[name] is None:
                        del profile[name]
                path = Path(tmp) / "profile.json"
                path.write_text(json.dumps(profile), encoding="utf-8")
                output = Path(tmp) / "offline"
                messages = io.StringIO()
                with contextlib.redirect_stderr(messages), self.assertRaises(SystemExit) as stop:
                    main(["--out", str(output), "--profile", str(path)])
                self.assertEqual(1, stop.exception.code, change)
                self.assertIn("Provisioning stopped", messages.getvalue(), change)
                self.assertFalse(output.exists(), change)

    def test_profile_replaces_the_network_options(self):
        with tempfile.TemporaryDirectory() as tmp:
            messages = io.StringIO()
            with contextlib.redirect_stderr(messages), self.assertRaises(SystemExit):
                main(["--out", str(Path(tmp) / "offline"), "--profile", str(PROFILES / "bench-pair.json"),
                      "--clients", "2"])
            self.assertIn("remove clients", messages.getvalue())
            with contextlib.redirect_stderr(messages), self.assertRaises(SystemExit):
                main(["--out", str(Path(tmp) / "offline")])
            self.assertIn("--clients or --profile is required", messages.getvalue())
            self.assertFalse((Path(tmp) / "offline").exists())

    def test_duplicate_site_key_stops_before_creation(self):
        base = (PROFILES / "bench-pair.json").read_text(encoding="utf-8")
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "profile.json"
            path.write_text(base.replace("{", '{"frequency_khz": 1,', 1), encoding="utf-8")
            output = Path(tmp) / "offline"
            with contextlib.redirect_stderr(io.StringIO()) as messages, self.assertRaises(SystemExit):
                main(["--out", str(output), "--profile", str(path)])
            self.assertIn("duplicate JSON key", messages.getvalue())
            self.assertFalse(output.exists())

    def test_cli_requires_frequency_and_power_even_when_defaults_would_pass(self):
        with tempfile.TemporaryDirectory() as tmp:
            output = Path(tmp) / "offline"
            common = ["--out", str(output), "--clients", "1", "--rf-profile", "US_FCC_15_249",
                      "--antenna-gain-dbi", "-10", "--feeder-loss-db", "30"]
            for given, missing in ((["--frequency-khz", "915000"], "--tx-power-dbm"),
                                   (["--tx-power-dbm", "22"], "--frequency-khz")):
                with self.subTest(missing=missing):
                    with contextlib.redirect_stderr(io.StringIO()) as messages, self.assertRaises(SystemExit):
                        main(common + given)
                    self.assertIn(missing, messages.getvalue())
                    self.assertFalse(output.exists())

    def test_invalid_inputs_fail_before_creation(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "offline"
            for count, revoked in ((129, set()), (1, {2}), (4, {6})):
                with self.assertRaises(ValueError):
                    provision(path, 1, 1, count, revoked, 3000, **RF)
                self.assertFalse(path.exists())

    def test_sdk_builds_nvs_image_with_full_registry_record(self):
        with tempfile.TemporaryDirectory() as tmp:
            output = Path(tmp) / "offline"
            provision(output, 1, 1, 128, set(range(3, 130)), 3000, **RF)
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
                                     "--clients", "2", "--revoke", "3", "--rf-profile", "US_FCC_15_249",
                                     "--frequency-khz", "915000", "--tx-power-dbm", "-5",
                                     "--antenna-gain-dbi", "2.0", "--feeder-loss-db", "0"],
                                    check=True, capture_output=True)
            self.assertIn(b"one Gateway and 1 Client NVS images", result.stdout)
            self.assertEqual({"gateway-1.bin", "client-2.bin", MANIFEST}, {p.name for p in output.iterdir()})
            for image in output.glob("*.bin"):
                self.assertEqual(NVS_SIZE, image.stat().st_size)
                self.assertFalse(nvs_is_empty(image.read_bytes()))
            with self.assertRaises(FileExistsError):
                provision(output, 1, 1, 1, set(), 3000, binary=True, **RF)

    def test_regional_profile_is_required_and_checked_for_both_roles(self):
        with tempfile.TemporaryDirectory() as tmp:
            output = Path(tmp) / "offline"
            with self.assertRaises(TypeError):
                provision(output, 1, 1, 1, set(), 3000)
            indonesia = {"rf_profile": "ID_920_923", "antenna_gain_ddbi": 20, "feeder_loss_ddb": 0,
                         "frequency_khz": 921500, "tx_power_dbm": 18, "band_filter": False}
            # Client EIRP: 17 dBm + 1.0 dB allowance + 2.0 dBi = 20.0 dBm is the limit.
            with self.assertRaises(ValueError) as eirp:
                provision(output, 1, 1, 1, set(), 3000, **indonesia)
            self.assertIn("Client record fails the regional RF profile ID_920_923: rf_eirp_exceeds_limit",
                          str(eirp.exception))
            self.assertFalse(output.exists())
            indonesia.update(tx_power_dbm=17)
            self.assertEqual(1, provision(output, 1, 1, 1, set(), 3000, **indonesia))
            self.assertEqual(0, blobs(output / "gateway-1.csv")["device"][15] & 1)

    def test_command_line_needs_every_site_value(self):
        with tempfile.TemporaryDirectory() as tmp:
            messages = io.StringIO()
            with contextlib.redirect_stderr(messages), self.assertRaises(SystemExit):
                main(["--out", str(Path(tmp) / "offline"), "--clients", "1", "--rf-profile", "US_FCC_15_249"])
            self.assertIn("--antenna-gain-dbi, --feeder-loss-db required", messages.getvalue())
            self.assertFalse((Path(tmp) / "offline").exists())
        self.assertEqual((25, -100, 0, 300), (tenths("2.5", "x"), tenths(-10, "x"), tenths("0", "x"), tenths(30.0, "x")))
        for bad in ("2.55", ".5", "1e1", "", None, True, "--1"):
            with self.assertRaises(ValueError):
                tenths(bad, "x")

    def test_profile_mirror_reports_the_firmware_reasons(self):
        check = regional_profiles.check
        self.assertIsNone(check("ID_920_923", 1, 921500, 17, 20, 0, False, False))
        self.assertEqual("rf_eirp_exceeds_limit", check("ID_920_923", 1, 921500, 18, 20, 0, False, False))
        self.assertEqual("rf_channel_not_permitted", check("ID_920_923", 1, 920062, 14, 20, 0, False, False))
        self.assertIsNone(check("ID_920_923", 1, 920063, 14, 20, 0, False, False))
        self.assertIsNone(check("ID_920_923", 1, 921500, 14, 20, 0, False, True))
        self.assertEqual("rf_profile_revision", check("ID_920_923", 2, 921500, 14, 20, 0, False, False))
        self.assertEqual("rf_band_outside_board", check("EU_868_SRD", 2, 868300, 0, 0, 0, False, False))
        self.assertEqual("rf_hopping_required", check("US_FCC_15_247_FHSS", 2, 915000, 0, 0, 0, False, False))
        self.assertEqual("rf_eirp_exceeds_limit", check("US_FCC_15_249", 1, 915000, -2, 0, 0, False, False))
        self.assertIsNone(check("US_FCC_15_249", 1, 915000, -3, 0, 0, False, False))
        self.assertEqual("invalid_antenna_gain", check("US_FCC_15_249", 1, 915000, -3, 301, 0, False, False))
        self.assertEqual((3600000000, 36000000), regional_profiles.access_rules("ID_920_923", True)[0])
        for profile in regional_profiles.PROFILES.values():
            self.assertTrue(profile["sources"])
            for source in profile["sources"].values():
                self.assertEqual(regional_profiles.RETRIEVED, source["retrieved"])
                if profile["evidence"] == "VERIFIED":
                    self.assertTrue(source["url"].startswith("https://"))


    # ADR-072: every generation writes a manifest without key material. A
    # generation made with --previous names its ancestors and keeps their
    # revocations unless --reinstate lifts one.
    def test_manifest_records_lineage_revocations_and_digests(self):
        with tempfile.TemporaryDirectory() as tmp:
            first, second, third = (Path(tmp) / name for name in ("g1", "g2", "g3"))
            provision(first, 9, 2, 3, {3}, 3000, **RF)
            one = json.loads((first / MANIFEST).read_text(encoding="utf-8"))
            record = blobs(first / "gateway-2.csv")["v7"]
            self.assertEqual(generation_id(record[12:28]), one["generation"])
            self.assertEqual((1, [], [3], [1, 4], 0), (one["sequence"], one["ancestors"], one["revoked"],
                                                       one["clients"], one["gateway_session_floor"]))
            for name, digest in one["images"].items():
                self.assertEqual(hashlib.sha256((first / name).read_bytes()).hexdigest(), digest)
            self.assertNotIn(record[28:60].hex(), (first / MANIFEST).read_text(encoding="utf-8"))
            # A genuine format-1 manifest has no network profile and remains a valid parent.
            one["format"] = 1
            del one["network_profile"]
            (first / MANIFEST).write_text(json.dumps(one), encoding="utf-8")
            provision(second, 9, 2, 3, set(), 3000, previous=first, **RF)
            two = json.loads((second / MANIFEST).read_text(encoding="utf-8"))
            self.assertEqual((2, [one["generation"]], [3]), (two["sequence"], two["ancestors"], two["revoked"]))
            self.assertFalse((second / "client-3.csv").exists())
            provision(third, 9, 2, 3, set(), 3000, previous=second, reinstate=[3], **RF)
            three = json.loads((third / MANIFEST).read_text(encoding="utf-8"))
            self.assertEqual(([one["generation"], two["generation"]], []), (three["ancestors"], three["revoked"]))
            self.assertTrue((third / "client-3.csv").exists())
            for options, message in (({"reinstate": [3]}, "needs --previous"),
                                     ({"previous": first, "reinstate": [4]}, "did not revoke")):
                with self.assertRaisesRegex(ValueError, message):
                    provision(Path(tmp) / "bad", 9, 2, 3, set(), 3000, **options, **RF)
            with self.assertRaisesRegex(ValueError, "another network"):
                provision(Path(tmp) / "other", 8, 2, 3, set(), 3000, previous=first, **RF)
            self.assertFalse((Path(tmp) / "bad").exists() or (Path(tmp) / "other").exists())

    # ADR-071: a Gateway reinstalled with a live generation starts its sessions
    # above the highest session_floor that a Client reports.
    def test_gateway_session_floor_is_written_only_to_the_gateway(self):
        with tempfile.TemporaryDirectory() as tmp:
            output = Path(tmp) / "offline"
            provision(output, 1, 1, 1, set(), 3000, gateway_session_floor=9, **RF)
            with (output / "gateway-1.csv").open(encoding="utf-8", newline="") as file:
                rows = list(csv.DictReader(file))
            self.assertIn({"key": "alora_ses", "type": "namespace", "encoding": "", "value": ""}, rows)
            self.assertEqual("09000000", next(r["value"] for r in rows if r["key"] == "gateway"))
            self.assertNotIn("alora_ses", (output / "client-2.csv").read_text(encoding="utf-8"))
            self.assertEqual(9, json.loads((output / MANIFEST).read_text(encoding="utf-8"))["gateway_session_floor"])
            for floor in (-1, 0xFFFFFFFF, True):
                with self.assertRaisesRegex(ValueError, "session floor"):
                    provision(Path(tmp) / f"bad{floor}", 1, 1, 1, set(), 3000, gateway_session_floor=floor, **RF)


def nvs_with_record(role, generation, keys=b"", network=1, count=2, profile_digest=None, session=None,
                    node=None, signer=bytes(65), boot=None):
    """A partition image holding one credential record, as an installed board does."""
    node = role if node is None else node
    record = credential_blob(role, network, node, 1, count, generation,
                             (bytes(32) + keys) if role == 1 else signer + bytes(16), profile_digest=profile_digest)
    device = config_blob(role, network, node, 1, 3000, **RF)
    entries = board_entries(device, record, session if role == 1 else None)
    if role == 2 and (session is not None or boot is not None):
        entries += (("alora_ses", "namespace", "", ""),)
        if session is not None:
            entries += (("floor", "data", "hex2bin", struct.pack("<I", session).hex()),)
        if boot is not None:
            entries += (("boot_v8", "data", "hex2bin", struct.pack("<II", boot, boot ^ 0xffffffff).hex()),)
    return render_nvs(nvs_partition_gen, entries)


class LineageTests(unittest.TestCase):
    def test_a_revocation_survives_a_smaller_registry(self):
        with tempfile.TemporaryDirectory() as tmp:
            steps = [Path(tmp) / f"g{n}" for n in range(1, 5)]
            provision(steps[0], 1, 1, 5, {5, 6}, 3000, **RF)
            # Two earlier revocations outside a registry of two are not "all Clients revoked".
            provision(steps[1], 1, 1, 2, set(), 3000, previous=steps[0], **RF)
            provision(steps[2], 1, 1, 5, set(), 3000, previous=steps[1], **RF)
            provision(steps[3], 1, 1, 5, set(), 3000, previous=steps[2], reinstate=[5], **RF)
            manifests = [load_manifest(step) for step in steps]
            self.assertEqual([[5, 6], [5, 6], [5, 6], [6]], [m["revoked"] for m in manifests])
            self.assertEqual([[2, 3, 4], [2, 3], [2, 3, 4], [2, 3, 4, 5]], [m["clients"] for m in manifests])
            self.assertFalse((steps[2] / "client-5.csv").exists())
            keys = blobs(steps[2] / "gateway-1.csv")["v7"][60:60 + 5 * 16]
            self.assertEqual(bytes(32), keys[3 * 16:])
            image = steps[1] / "gateway-1.csv"
            self.assertEqual(manifests[1], verified_manifest(image, image.read_bytes()))
            with self.assertRaisesRegex(ValueError, "at least one registered Client"):
                provision(Path(tmp) / "none", 1, 1, 4, {2, 3, 4}, 3000, previous=steps[0], **RF)

    def test_previous_and_install_manifests_reject_invalid_lineage(self):
        with tempfile.TemporaryDirectory() as tmp:
            previous = Path(tmp) / "previous"
            provision(previous, 1, 1, 1, set(), 3000, **RF)
            manifest = previous / MANIFEST
            metadata = json.loads(manifest.read_text(encoding="utf-8"))
            image_path = previous / "gateway-1.csv"
            for replacement in ({"format": True}, {"sequence": "1"}, {"ancestors": ["wrong"]},
                                {"revoked": [True]}, {"network_profile": []}):
                with self.subTest(fields=tuple(replacement)):
                    manifest.write_text(json.dumps({**metadata, **replacement}), encoding="utf-8")
                    with self.assertRaises(ValueError):
                        verified_manifest(image_path, image_path.read_bytes())
                    with self.assertRaises(ValueError):
                        provision(Path(tmp) / "new", 1, 1, 1, set(), 3000, previous=previous, **RF)
                    self.assertFalse((Path(tmp) / "new").exists())

    def test_installer_rejects_duplicate_manifest_image_identity(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "gateway.bin"
            image = b"fixture"
            digest = hashlib.sha256(image).hexdigest()
            path.with_name(MANIFEST).write_text(
                f'{{"format":2,"images":{{"gateway.bin":"bad","gateway.bin":"{digest}"}}}}', encoding="ascii")
            with self.assertRaisesRegex(ValueError, "duplicate JSON key"):
                verified_manifest(path, image)

    """ADR-072: the installer refuses a rollback of the credential generation and an undone revocation."""

    def setUp(self):
        self.old, self.new = bytes(range(16)), bytes(range(16, 32))
        self.live = b"\x11" * 16 + b"\x22" * 16

    def test_record_is_found_in_an_installed_image(self):
        record = credential_record(nvs_with_record(1, self.old, self.live))
        self.assertEqual((1, 1, 2, generation_id(self.old), self.live),
                         (record["role"], record["network"], record["count"], record["generation"], record["keys"]))
        self.assertIsNone(credential_record(b"\xff" * NVS_SIZE))

    def test_profile_bound_gateway_record_crosses_an_nvs_page(self):
        digest = bytes(range(32))
        keys = bytes(range(16)) * 128
        record = credential_blob(1, 1, 1, 1, 128, self.old, bytes(32) + keys, profile_digest=digest)
        padding = (("padding", "namespace", "", ""), ("fill", "data", "hex2bin", bytes(2200).hex()))
        image = render_nvs(nvs_partition_gen, padding + board_entries(b"role", record))
        self.assertNotIn(record, image)  # The NVS page header and chunk entries split the record.
        parsed = credential_record(image)
        self.assertEqual((keys, digest), (parsed["keys"], parsed["profile_digest"]))

    def test_descendant_installs_and_rollback_or_foreign_generation_is_refused(self):
        board, image = nvs_with_record(2, self.old), nvs_with_record(2, self.new)
        check_lineage(board, image, {"ancestors": [generation_id(self.old)]})
        check_lineage(b"\xff" * NVS_SIZE, image, None)
        for manifest in (None, {"ancestors": []}, {"ancestors": [generation_id(self.new)]}):
            with self.assertRaisesRegex(ValueError, "not an ancestor"):
                check_lineage(board, image, manifest)
        check_lineage(board, image, None, allow_unrelated=True)

    def test_same_generation_cannot_register_a_revoked_client_again(self):
        revoked = bytes(16) + b"\x22" * 16
        board, image = nvs_with_record(1, self.old, revoked), nvs_with_record(1, self.old, self.live)
        with self.assertRaisesRegex(ValueError, "revoked"):
            check_lineage(board, image, None)
        check_lineage(board, image, None, allow_reinstate=True)
        check_lineage(image, board, None)  # Revoking more is always allowed.

    def test_same_generation_cannot_change_or_drop_its_profile_binding(self):
        board = nvs_with_record(2, self.old, profile_digest=b"\x01" * 32)
        for digest in (None, b"\x02" * 32):
            image = nvs_with_record(2, self.old, profile_digest=digest)
            with self.assertRaisesRegex(ValueError, "changed within the same credential generation"):
                check_lineage(board, image, None, allow_unrelated=True)
        check_lineage(board, board, None)

    def test_unreadable_installed_record_requires_explicit_lineage_override(self):
        board = nvs_with_record(2, self.old).replace(b"AL07", b"AL08", 1)
        image = nvs_with_record(2, self.new)
        with self.assertRaisesRegex(ValueError, "installed credential generation could not be read"):
            check_lineage(board, image, {"ancestors": [generation_id(self.old)]})
        check_lineage(board, image, None, allow_unrelated=True)

    def test_image_must_match_its_manifest_digest(self):
        with tempfile.TemporaryDirectory() as tmp:
            output = Path(tmp) / "offline"
            provision(output, 1, 1, 1, set(), 3000, binary=True, **RF)
            image_path = output / "client-2.bin"
            image = image_path.read_bytes()
            self.assertEqual(1, verified_manifest(image_path, image)["sequence"])
            with self.assertRaisesRegex(ValueError, "differs from its generation manifest"):
                verified_manifest(image_path, image[:-1] + b"\x00")
            (output / MANIFEST).unlink()
            with self.assertRaisesRegex(ValueError, "--legacy-image"):
                verified_manifest(image_path, image)

DEFAULT_NVS = 0x9000
TARGET = 0x670000  # alora_nvs in partitions.csv.


class InstallerFixture:
    CHIP_NAME = "ESP32-S3"

    def __init__(self, table, firmware):
        self.firmware = firmware
        self.flash = {TABLE_ADDRESS: table, DEFAULT_NVS: b"\xff" * NVS_SIZE, TARGET: b"\xff" * NVS_SIZE}
        self.flags = {"SECURE_BOOT_EN": False, "SECURE_DOWNLOAD_ENABLE": False}
        self.crypt_count = 0
        self.flash_size = "8MB"
        self.events = []
        self.store_write = True
        self.mac = (2, 0, 0, 0, 0, 1)

    def read_mac(self):
        return self.mac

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
        return self.flash[address]

    def write_flash(self, chip, images):
        for address, image in images:
            self.events.append(("write", address, len(image)))
            if self.store_write:
                self.flash[address] = image


class SecureInstallTests(unittest.TestCase):
    @staticmethod
    def with_checksum(entries):
        return (entries + MD5_ENTRY_PREFIX + md5(entries, usedforsecurity=False).digest()).ljust(TABLE_SIZE, b"\xff")

    @staticmethod
    def entries(target_flags=0, target_address=TARGET):
        # Fields follow partitions.csv: the default nvs, app0 and the dedicated alora_nvs.
        return [ENTRY.pack(0x50AA, 1, 2, DEFAULT_NVS, NVS_SIZE, b"nvs", 0),
                ENTRY.pack(0x50AA, 0, 0x10, 0x10000, 0x330000, b"app0", 0),
                ENTRY.pack(0x50AA, 1, 2, target_address, NVS_SIZE, b"alora_nvs", target_flags)]

    def setUp(self):
        self.table = self.with_checksum(b"".join(self.entries()))
        self.firmware = b"\xe9alora_v7cfg\0alora_nvs\0event=SECURE_PROFILE,"
        self.image = nvs_with_record(2, bytes(range(16)))
        self.fixture = InstallerFixture(self.table, self.firmware)

    def run_install(self, apply=False, **options):
        return install(self.fixture, "COMx", self.table, self.firmware, self.image, apply, **options)

    def writes(self):
        return [event for event in self.fixture.events if event[0] == "write"]

    def test_table_offsets_match_the_partition_file(self):
        self.assertEqual((TARGET, DEFAULT_NVS, 0x10000, 0x330000), partition_ranges(self.table))
        text = (Path(__file__).resolve().parents[1] / "partitions.csv").read_text(encoding="utf-8")
        rows = [line.split(",") for line in text.splitlines() if line.strip() and not line.startswith("#")]
        layout = {row[0].strip(): (int(row[3], 0), int(row[4], 0)) for row in rows}
        self.assertEqual((TARGET, NVS_SIZE), layout["alora_nvs"])
        self.assertEqual((DEFAULT_NVS, NVS_SIZE), layout["nvs"])
        self.assertEqual((0x10000, 0x330000), layout["app0"])

    def test_default_is_read_only_and_apply_verifies_one_write_to_alora_nvs(self):
        self.assertIn("Checks passed", self.run_install())
        self.assertEqual([], self.writes())
        self.fixture.events.clear()
        self.assertIn("read back", self.run_install(apply=True))
        self.assertEqual([("read", TARGET, NVS_SIZE), ("write", TARGET, NVS_SIZE),
                          ("read", TARGET, NVS_SIZE), "close"], self.fixture.events[-4:])
        self.assertEqual(b"\xff" * NVS_SIZE, self.fixture.flash[DEFAULT_NVS])
        self.fixture.events.clear()
        self.assertIn("already in alora_nvs", self.run_install(apply=True))
        self.assertEqual([], self.writes())

    def test_one_image_belongs_to_one_chip(self):
        """A second board with a Client image takes the ACKs of the first one (ERR-256)."""
        with tempfile.TemporaryDirectory() as folder:
            boards = Path(folder) / BOARDS_FILE
            options = {"boards_file": boards}
            first, second = self.fixture, InstallerFixture(self.table, self.firmware)
            second.mac = (2, 0, 0, 0, 0, 2)
            self.run_install(**options)
            self.assertFalse(boards.exists(), "a check records nothing")
            messages = [self.run_install(apply=True, **options), self.run_install(apply=True, **options)]
            self.assertEqual(1, len(self.writes()))
            if os.name == "posix":
                self.assertEqual(0o600, boards.stat().st_mode & 0o777)
            self.fixture = second
            for holds in (b"\xff" * NVS_SIZE, self.image):
                second.flash[TARGET] = holds
                for apply in (False, True):
                    with self.assertRaisesRegex(ValueError, "installed on another board") as refused:
                        self.run_install(apply=apply, **options)
                    messages.append(str(refused.exception))
            self.assertEqual([], self.writes())
            # Another image for the second board is fine, and so is an explicit replacement.
            original, self.image = self.image, nvs_with_record(2, bytes(range(1, 17)))
            second.flash[TARGET] = b"\xff" * NVS_SIZE
            messages.append(self.run_install(apply=True, **options))
            self.image, second.flash[TARGET] = original, b"\xff" * NVS_SIZE
            messages.append(self.run_install(apply=True, allow_second_board=True, **options))
            self.fixture = first
            with self.assertRaisesRegex(ValueError, "installed on another board"):
                self.run_install(apply=True, **options)
            self.assertFalse([text for text in messages if "0200000000" in text or "02:00" in text])
            boards.write_text("{", encoding="ascii")
            with self.assertRaisesRegex(ValueError, "is damaged"):
                self.run_install(apply=True, **options)

    def test_an_interrupted_write_still_binds_the_image_to_the_chip(self):
        with tempfile.TemporaryDirectory() as folder:
            boards = Path(folder) / BOARDS_FILE
            self.fixture.store_write = False
            with self.assertRaises(RuntimeError):
                self.run_install(apply=True, boards_file=boards)
            self.fixture = InstallerFixture(self.table, self.firmware)
            self.fixture.mac = (2, 0, 0, 0, 0, 2)
            with self.assertRaisesRegex(ValueError, "installed on another board"):
                self.run_install(apply=True, boards_file=boards)

    def test_new_fifo_partition_is_not_a_provisioning_target(self):
        for address in (0x680000, 0x690000):
            with self.subTest(address=address):
                entries = self.entries() + [ENTRY.pack(0x50AA, 1, 0x40, address, 0x40000, b"alora_fifo", 0)]
                table = self.with_checksum(b"".join(entries))
                fixture = InstallerFixture(table, self.firmware)
                if address == 0x680000:
                    self.assertEqual((TARGET, DEFAULT_NVS, 0x10000, 0x330000), partition_ranges(table))
                    install(fixture, "COMx", table, self.firmware, self.image, True)
                    self.assertEqual([TARGET], [e[1] for e in fixture.events if e[0] == "write"])
                else:
                    with self.assertRaisesRegex(ValueError, "alora_fifo"):
                        partition_ranges(table)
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
                self.assertEqual([], self.writes())

    def test_different_flash_size_table_or_firmware_rejected(self):
        for field, value in (("flash_size", "4MB"), ("table", bytes(TABLE_SIZE)), ("firmware", b"other")):
            with self.subTest(field=field):
                self.fixture = InstallerFixture(self.table, self.firmware)
                if field == "table":
                    self.fixture.flash[TABLE_ADDRESS] = value
                else:
                    setattr(self.fixture, field, value)
                with self.assertRaises(ValueError):
                    self.run_install(apply=True)
                self.assertEqual([], self.writes())

    def test_existing_nvs_needs_replace_and_unreadable_data_is_preserved(self):
        for value in (self.image[:-1] + b"\0", b"partial read"):
            with self.subTest(value=value[:8]):
                self.fixture.flash[TARGET] = value
                with self.assertRaises(ValueError):
                    self.run_install(apply=True)
                self.assertEqual([], self.writes())
        self.fixture.flash[TARGET] = self.image
        self.image = nvs_with_record(2, bytes(range(16)), session=1)
        self.assertIn("--replace will overwrite", self.run_install(replace=True))
        self.assertIn("read back", self.run_install(apply=True, replace=True))
        self.assertEqual(self.image, self.fixture.flash[TARGET])

    def test_unidentified_old_layout_bytes_are_preserved(self):
        self.fixture.flash[TARGET] = bytes(range(256)) * (NVS_SIZE // 256)
        self.assertEqual("ambiguous", classify(self.fixture.flash[TARGET]))
        with self.assertRaisesRegex(ValueError, "ambiguous"):
            self.run_install(apply=True, migrate=False, replace=True)
        self.assertEqual([], self.writes())

    def test_migration_copies_the_default_nvs_record_into_alora_nvs(self):
        self.fixture.flash[DEFAULT_NVS] = self.image
        self.image = None
        self.assertIn("Checks passed", self.run_install(migrate=True))
        self.assertEqual([], self.writes())
        self.assertIn("read back", self.run_install(apply=True, migrate=True))
        self.assertEqual(self.fixture.flash[DEFAULT_NVS], self.fixture.flash[TARGET])
        self.assertEqual([("write", TARGET, NVS_SIZE)], self.writes())

    def test_migration_without_credentials_in_the_default_nvs_stops(self):
        self.image = None
        for value in (b"\xff" * NVS_SIZE, render_nvs(nvs_partition_gen, [])):
            with self.subTest(empty=value[:4]):
                self.fixture.flash[DEFAULT_NVS] = value
                with self.assertRaisesRegex(ValueError, "no wire-v7 role"):
                    self.run_install(apply=True, migrate=True)
                self.assertEqual([], self.writes())

    def test_migration_refuses_to_overwrite_an_existing_generation(self):
        self.fixture.flash[DEFAULT_NVS] = self.image
        current = nvs_with_record(2, bytes(range(16, 32)))
        self.fixture.flash[TARGET] = current
        self.image = None
        with self.assertRaisesRegex(ValueError, "migration requires an unused"):
            self.run_install(apply=True, migrate=True, replace=True)
        self.assertEqual(current, self.fixture.flash[TARGET])
        self.assertEqual([], self.writes())

    def test_empty_initialized_page_is_distinct_from_used_or_erased_entry(self):
        page = nvs_partition_gen.Page(0, nvs_partition_gen.Page.VERSION2)
        initialized = bytes(page.page_buf).ljust(NVS_SIZE, b"\xff")
        self.assertTrue(nvs_is_empty(initialized))
        self.assertEqual("empty", classify(initialized))
        used = bytearray(initialized)
        used[32] = 0  # Slot was written and erased.
        self.assertFalse(nvs_is_empty(used))
        self.assertEqual("nvs", classify(bytes(used)))
        corrupt = bytearray(initialized)
        corrupt[28] ^= 1
        self.assertFalse(nvs_is_empty(corrupt))
        self.assertEqual("unreadable", classify(None))

    def test_readback_mismatch_fails_after_one_write(self):
        self.fixture.store_write = False
        with self.assertRaisesRegex(RuntimeError, "readback differs"):
            self.run_install(apply=True)
        self.assertEqual([("write", TARGET, NVS_SIZE)], self.writes())

    def test_same_generation_session_drop_refused_in_preflight_and_apply(self):
        for role in (1, 2):
            def image(session):
                return nvs_with_record(role, bytes(range(16)), bytes(32), session=session)
            for value in (None, 8, 9, 10):
                for apply in (False, True):
                    with self.subTest(role=role, value=value, apply=apply):
                        self.fixture = InstallerFixture(self.table, self.firmware)
                        self.fixture.flash[TARGET] = image(9)
                        self.image = image(value)
                        if value in (None, 8):
                            with self.assertRaisesRegex(ValueError, "session"):
                                self.run_install(apply=apply, replace=True)
                            self.assertEqual([], self.writes())
                        else:
                            self.run_install(apply=apply, replace=True)
                            self.assertEqual(int(value == 10 and apply), len(self.writes()))

    def test_same_generation_cannot_erase_or_lower_client_boot_counter(self):
        generation = bytes(range(16))
        self.fixture.flash[TARGET] = nvs_with_record(2, generation, boot=16)
        for value in (None, 15, 16, 17):
            with self.subTest(boot=value):
                self.image = nvs_with_record(2, generation, boot=value)
                if value is None or value < 16:
                    with self.assertRaisesRegex(ValueError, "client boot counter"):
                        self.run_install(replace=True)
                else:
                    self.run_install(replace=True)
                self.assertEqual([], self.writes())

    def test_identity_replacement_requires_separate_permission(self):
        for role, node in ((1, 1), (2, 3)):
            self.image = nvs_with_record(role, bytes(range(16)), bytes(32), node=node)
            self.fixture.flash[TARGET] = nvs_with_record(2, bytes(range(16)))
            for apply in (False, True):
                with self.assertRaisesRegex(ValueError, "identity"):
                    self.run_install(apply=apply, replace=True, allow_unrelated=True)
            self.assertEqual([], self.writes())
            self.assertIn("Checks passed", self.run_install(replace=True, allow_identity_change=True))

    def test_legacy_image_role_identity_must_match_credentials(self):
        generation = bytes(range(16))
        record = credential_blob(2, 1, 2, 1, 2, generation, bytes(81))
        different_role = config_blob(2, 1, 3, 1, 3000, **RF)
        self.image = render_nvs(nvs_partition_gen, board_entries(different_role, record))
        for apply in (False, True):
            with self.assertRaisesRegex(ValueError, "role record identity"):
                self.run_install(apply=apply)
        self.assertEqual([], self.writes())

    def test_changing_only_generation_does_not_reset_client_floor(self):
        original = bytes(range(16))
        self.fixture.flash[TARGET] = nvs_with_record(2, original, session=9)
        self.image = nvs_with_record(2, bytes(range(16, 32)))
        for apply in (False, True):
            with self.assertRaisesRegex(ValueError, "session order"):
                self.run_install(apply=apply, replace=True, manifest={"ancestors": [generation_id(original)]})
        self.assertEqual([], self.writes())

    def test_descendant_with_rotated_signer_can_install_and_gateway_order_is_retained(self):
        original, rotated = bytes(range(16)), bytes(range(16, 32))
        signer = ec.derive_private_key(2, ec.SECP256R1()).public_key().public_bytes(
            Encoding.X962, PublicFormat.UncompressedPoint)
        manifest = {"ancestors": [generation_id(original)]}
        self.fixture.flash[TARGET] = nvs_with_record(2, original, session=9)
        self.image = nvs_with_record(2, rotated, signer=signer)
        self.assertIn("Checks passed", self.run_install(replace=True, manifest=manifest))
        self.assertIn("read back", self.run_install(apply=True, replace=True, manifest=manifest))
        self.fixture.flash[TARGET] = nvs_with_record(1, original, bytes(32), session=9)
        self.image = nvs_with_record(1, rotated, bytes(32))
        with self.assertRaisesRegex(ValueError, "session order"):
            self.run_install(replace=True, manifest=manifest)
        self.image = nvs_with_record(1, rotated, bytes(32), session=9)
        self.assertIn("read back", self.run_install(apply=True, replace=True, manifest=manifest))

    def test_unrecognized_nonempty_destination_is_not_a_legacy_layout(self):
        self.fixture.flash[TARGET] = bytes(NVS_SIZE)
        for apply in (False, True):
            with self.assertRaisesRegex(ValueError, "ambiguous"):
                self.run_install(apply=apply, replace=True, allow_unrelated=True)
        self.assertEqual([], self.writes())

    def test_torn_write_stops_retry_and_preserves_evidence(self):
        torn = bytes(17) + self.image[17:]

        def interrupted(chip, images):
            self.assertEqual([(TARGET, self.image)], images)
            self.fixture.flash[TARGET] = torn
            raise OSError("synthetic power cut")

        with patch.object(self.fixture, "write_flash", side_effect=interrupted):
            with self.assertRaisesRegex(OSError, "synthetic power cut"):
                self.run_install(apply=True)
        for apply in (False, True):
            with self.assertRaisesRegex(ValueError, "ambiguous"):
                self.run_install(apply=apply, replace=True, allow_unrelated=True)
        self.assertEqual(torn, self.fixture.flash[TARGET])
        self.assertEqual([], self.writes())

    def test_missing_overlapping_or_encrypted_target_fails_before_connection(self):
        default, app0, _ = self.entries()
        for entries in ([default, app0], self.entries(target_address=0x10000), self.entries(target_flags=1)):
            with self.subTest(entries=len(entries)):
                with self.assertRaises(ValueError):
                    partition_ranges(self.with_checksum(b"".join(entries)))

    def test_corrupt_local_table_and_unrecognized_nvs_image_are_rejected_before_connecting(self):
        table = bytearray(self.table)
        table[2 * ENTRY.size + 16] ^= 1
        with self.assertRaisesRegex(ValueError, "checksum"):
            install(self.fixture, "COMx", table, self.firmware, self.image, True)
        self.image = b"\xff" * NVS_SIZE
        with self.assertRaisesRegex(ValueError, "generated 20 KiB"):
            self.run_install(apply=True)
        self.assertEqual([], self.fixture.events)

    def test_firmware_without_the_dedicated_partition_is_rejected_before_connection(self):
        for firmware in (b"\xe9plain v5", b"\xe9alora_v7cfg\0event=SECURE_PROFILE,"):
            with self.subTest(firmware=firmware):
                self.firmware = firmware
                with self.assertRaisesRegex(ValueError, "secure firmware"):
                    self.run_install(apply=True)
                self.assertEqual([], self.fixture.events)


    def test_install_refuses_a_generation_that_does_not_descend_from_the_board(self):
        old, new = bytes(range(16)), bytes(range(16, 32))
        self.fixture.flash[TARGET] = nvs_with_record(2, old)
        self.image = nvs_with_record(2, new)
        with self.assertRaisesRegex(ValueError, "not an ancestor"):
            self.run_install(apply=True, replace=True)
        self.assertEqual([], self.writes())
        self.assertIn("read back", self.run_install(apply=True, replace=True,
                                                    manifest={"ancestors": [generation_id(old)]}))

    def test_install_checks_profile_manifest_role_and_firmware_before_connecting(self):
        generation = bytes(range(16))
        profile = {"frequency_khz": 915000, "tx_power_dbm": -5, "payload_bytes": 32, "regional_profile_id": 2}
        manifest = {"format": 2, "generation": generation_id(generation), "network_profile": profile,
                    "network": 1, "gateway": 1}
        record = credential_blob(2, 1, 2, 1, 1, generation, bytes(81),
                                 profile_digest=network_profile_digest(profile))
        role = config_blob(2, 1, 2, 1, 3000, **dict(RF, tx_power_dbm=-5))
        self.image = render_nvs(nvs_partition_gen, board_entries(role, record))
        with self.assertRaisesRegex(ValueError, "cannot load profile-bound credentials"):
            self.run_install(manifest=manifest)
        self.firmware += PROFILE_BINDING_FIRMWARE
        self.fixture.firmware = self.firmware
        for changed, message in ((None, "require their generation manifest"),
                                 ({**manifest, "network_profile": {}}, "invalid network profile"),
                                 ({**manifest, "network": 2}, "differs from the manifest"),
                                 ({**manifest, "network_profile": {**profile, "payload_bytes": 48}},
                                  "differs from the manifest")):
            with self.assertRaisesRegex(ValueError, message):
                self.run_install(manifest=changed)
        wrong_role = config_blob(2, 1, 2, 1, 3000, payload_bytes=48, **dict(RF, tx_power_dbm=-5))
        matching_image = self.image
        self.image = render_nvs(nvs_partition_gen, board_entries(wrong_role, record))
        with self.assertRaisesRegex(ValueError, "role record network profile differs"):
            self.run_install(manifest=manifest)
        paired_with_wrong_node = config_blob(2, 1, 3, 1, 3000, **dict(RF, tx_power_dbm=-5))
        self.image = render_nvs(nvs_partition_gen, board_entries(paired_with_wrong_node, record))
        with self.assertRaisesRegex(ValueError, "role record identity differs"):
            self.run_install(manifest=manifest)
        corrupt_role = role[:-1] + bytes([role[-1] ^ 1])
        self.image = render_nvs(nvs_partition_gen, board_entries(corrupt_role, record))
        with self.assertRaisesRegex(ValueError, "role record checksum"):
            self.run_install(manifest=manifest)
        self.assertEqual([], self.fixture.events)
        self.image = matching_image
        self.assertIn("read back", self.run_install(apply=True, manifest=manifest))

if __name__ == "__main__":
    unittest.main()
