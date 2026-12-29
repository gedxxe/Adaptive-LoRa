# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Tests of the CI and release helpers in tools/ci (docs/en/CI.md)."""
import hashlib
import io
import json
import shutil
import sys
import tempfile
import unittest
import unittest.mock
from contextlib import redirect_stderr, redirect_stdout
from datetime import datetime, timedelta, timezone
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT / "tools/ci"), str(ROOT / "tools")]

import check_consistency  # noqa: E402
import firmware_report  # noqa: E402
import inventory  # noqa: E402
import osv_check  # noqa: E402
import pin_requirements  # noqa: E402
import release_manifest  # noqa: E402

BUILD_LOG = """Reproducible build: SOURCE_DATE_EPOCH=1796941398
PACKAGES:
 - framework-arduinoespressif32 @ 3.3.11
 - framework-arduinoespressif32-libs @ 5.5.5+sha.b774170ff46
 - toolchain-xtensa-esp-elf @ 14.2.0+20260121
Dependency Graph
|-- RadioLib @ 7.8.1
|-- SPI @ 3.3.11
RAM:   [==        ]  17.4% (used 56896 bytes from 327680 bytes)
Flash: [=         ]  14.2% (used 475728 bytes from 3342336 bytes)
"""
BUDGET = {"ram": {"baseline_bytes": 56896, "max_bytes": 61440},
          "flash": {"baseline_bytes": 475728, "max_bytes": 524288}}


class FirmwareReportTests(unittest.TestCase):
    def test_build_output_is_parsed(self):
        parsed = firmware_report.parse_log(BUILD_LOG)
        self.assertEqual({"used": 56896, "total": 327680}, parsed["usage"]["ram"])
        self.assertEqual(475728, parsed["usage"]["flash"]["used"])
        self.assertEqual("3.3.11", parsed["packages"]["framework-arduinoespressif32"])
        self.assertEqual("7.8.1", parsed["libraries"]["RadioLib"])
        self.assertEqual(1796941398, parsed["source_date_epoch"])

    def test_build_report_accepts_powershell_utf8_bom_and_paths_with_spaces(self):
        with tempfile.TemporaryDirectory(prefix="build report ") as directory:
            root = Path(directory)
            build = root / "build files"
            build.mkdir()
            for name in firmware_report.OUTPUTS:
                (build / name).write_bytes(b"test")
            log = root / "build output.log"
            log.write_bytes(BUILD_LOG.replace("\n", "\r\n").encode("utf-8-sig"))
            report = root / "build report.json"
            self.assertEqual(0, firmware_report.main(
                ["--log", str(log), "--build-dir", str(build), "--out", str(report)]))
            self.assertEqual(1796941398, json.loads(report.read_text(encoding="utf-8"))["source_date_epoch"])

    def test_app_slot_comes_from_the_partition_table(self):
        self.assertEqual(0x330000, firmware_report.app_slot_bytes(ROOT / "partitions.csv"))

    def test_budget_violations_are_reported(self):
        usage = firmware_report.parse_log(BUILD_LOG)["usage"]
        self.assertEqual([], firmware_report.check_budget(usage, 489152, BUDGET, 0x330000))
        tight = json.loads(json.dumps(BUDGET))
        tight["flash"]["max_bytes"] = 475727
        self.assertEqual(["flash: 475728 B used, budget 475727 B"],
                         firmware_report.check_budget(usage, 489152, tight, 0x330000))
        self.assertEqual([f"firmware.bin: {0x330001} B, app slot {0x330000} B"],
                         firmware_report.check_budget(usage, 0x330001, BUDGET, 0x330000))
        self.assertEqual(["ram: no usage line in the build output", "flash: no usage line in the build output"],
                         firmware_report.check_budget({}, None, BUDGET, 0x330000))

    def test_committed_budget_holds_the_recorded_baseline(self):
        budget = json.loads((ROOT / "tools/ci/size_budget.json").read_text(encoding="utf-8"))
        for kind in ("ram", "flash"):
            self.assertLessEqual(budget[kind]["baseline_bytes"], budget[kind]["max_bytes"])


class InventoryTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        for name in ("THIRD_PARTY.md", "platformio.ini", "tools/ci/fetch_mbedtls.sh", "tools/ci/requirements.in",
                     "tools/ci/requirements.txt", "tools/ci/platformio.in", "tools/ci/platformio.txt"):
            (self.root / name).parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(ROOT / name, self.root / name)
        shutil.copytree(ROOT / ".github/workflows", self.root / ".github/workflows")

    def replace(self, name, old, new):
        path = self.root / name
        text = path.read_text(encoding="utf-8")
        self.assertIn(old, text)
        path.write_text(text.replace(old, new, 1), encoding="utf-8")

    def test_repository_pins_pass(self):
        self.assertEqual([], inventory.check(ROOT))
        self.assertEqual([], inventory.check(self.root))

    def test_inherited_build_pins_and_local_overrides(self):
        self.assertEqual(([], "7.8.1"), inventory.check_platformio(self.root))
        self.replace("platformio.ini", "extends = env:heltec_wifi_lora_32_V3_secure",
                     "extends = env:heltec_wifi_lora_32_V3_secure\nlib_deps = jgromes/RadioLib@^7.8.1")
        errors, _ = inventory.check_platformio(self.root)
        self.assertTrue(any("[env:heltec_rotation]" in error and "needs an exact version" in error
                            for error in errors))
        self.replace("platformio.ini", "RadioLib@^7.8.1", "RadioLib@7.9.0")
        errors, _ = inventory.check_platformio(self.root)
        self.assertTrue(any("RadioLib pin differs" in error for error in errors))

    def test_missing_parent_is_refused_even_with_a_pinned_platform(self):
        self.replace("platformio.ini", "extends = env:heltec_wifi_lora_32_V3_secure",
                     "extends = env:missing\nplatform = platformio/native@1.2.1")
        errors, _ = inventory.check_platformio(self.root)
        self.assertTrue(any("[env:heltec_rotation]" in error and "unsupported extends" in error for error in errors))

    def test_action_by_tag_is_refused(self):
        (self.root / ".github/workflows/extra.yml").write_text(
            "jobs:\n  a:\n    steps:\n      - uses: actions/checkout@v7\n"
            "      - uses: actions/cache@0123456789abcdef0123456789abcdef01234567\n", encoding="utf-8")
        errors = inventory.check(self.root)
        self.assertTrue(any("actions/checkout@v7 must be pinned to a full commit SHA" in e for e in errors))
        self.assertTrue(any("needs its release tag in a comment" in e for e in errors))

    def test_unpinned_library_and_platform_are_refused(self):
        self.replace("platformio.ini", "jgromes/RadioLib@7.8.1", "jgromes/RadioLib@^7.8.1")
        self.replace("platformio.ini", "https://github.com/pioarduino/platform-espressif32/releases/download/"
                     "55.03.311/platform-espressif32.zip", "espressif32")
        errors = inventory.check(self.root)
        self.assertTrue(any("needs an exact version" in e for e in errors))
        self.assertTrue(any("needs an exact native pin or release archive" in e for e in errors))

    def test_native_platform_needs_an_exact_pin(self):
        self.replace("platformio.ini", "platform = platformio/native@1.2.1", "platform = native")
        self.assertTrue(any("[env:native]: platform needs an exact native pin" in e
                            for e in inventory.check(self.root)))

    def test_third_party_must_match_the_pins(self):
        self.replace("tools/ci/fetch_mbedtls.sh", "VERSION=3.6.6", "VERSION=3.6.7")
        self.assertTrue(any("Mbed TLS records 3.6.6, the build uses 3.6.7" in e for e in inventory.check(self.root)))

    def test_stale_or_unhashed_lock_is_refused(self):
        self.replace("tools/ci/requirements.in", "scipy==1.17.1", "scipy==1.17.2")
        self.replace("tools/ci/platformio.txt", " --hash=sha256:", " --hash=md5:")
        errors = inventory.check(self.root)
        self.assertTrue(any("scipy==1.17.2 is not locked" in e for e in errors))
        self.assertTrue(any("platformio.txt: not hash-pinned" in e for e in errors))

    def test_build_report_checks_the_resolved_versions(self):
        report = self.root / "report.json"
        parsed = firmware_report.parse_log(BUILD_LOG)
        report.write_text(json.dumps(parsed), encoding="utf-8")
        self.assertEqual([], inventory.check(self.root, report))
        parsed["libraries"]["RadioLib"] = "7.9.0"
        parsed["packages"]["framework-arduinoespressif32"] = "3.3.12"
        report.write_text(json.dumps(parsed), encoding="utf-8")
        errors = inventory.check(self.root, report)
        self.assertTrue(any("RadioLib resolved to 7.9.0" in e for e in errors))
        self.assertTrue(any("Arduino-ESP32 records 3.3.11, the build uses 3.3.12" in e for e in errors))

    def test_components_carry_only_recorded_licenses(self):
        items = inventory.components(ROOT, firmware_report.parse_log(BUILD_LOG))
        names = {item["name"]: item for item in items}
        self.assertEqual("MIT", names["RadioLib"]["license"])
        self.assertEqual("pkg:github/jgromes/radiolib@7.8.1", names["RadioLib"]["purl"])
        self.assertNotIn("license", names["toolchain-xtensa-esp-elf (GCC runtime libraries)"])


class ReleaseManifestTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.work = Path(self.temp.name)
        self.build = self.work / "build"
        self.build.mkdir()
        files = {}
        for name in ("firmware.bin", "firmware.elf", "bootloader.bin", "partitions.bin"):
            data = f"image {name}".encode()
            (self.build / name).write_bytes(data)
            files[name] = {"bytes": len(data), "sha256": hashlib.sha256(data).hexdigest()}
        self.report = {**firmware_report.parse_log(BUILD_LOG), "build_dir": self.build.as_posix(), "files": files,
                       "violations": []}
        self.report_path = self.work / "report.json"
        self.report_path.write_text(json.dumps(self.report), encoding="utf-8")

    def test_versions_come_from_the_source(self):
        facts = release_manifest.versions(ROOT)
        self.assertEqual((ROOT / "VERSION").read_text(encoding="utf-8").strip(), facts["firmware"])
        # The consistency check compares these two with the firmware and the current pages.
        self.assertEqual(int(check_consistency.WIRE_SETTINGS["kWireVersion"]), facts["wire_version"])
        self.assertEqual(int(check_consistency.WIRE_SETTINGS["kScheduleVersion"]), facts["schedule_version"])
        self.assertEqual(3, facts["role_record_schema"])
        self.assertEqual("alora_nvs", facts["nvs_partition"])

    def test_versions_follow_the_namespace_of_the_packet_header(self):
        """The next wire version is named without a change of the tool (ERR-247)."""
        for folder in ("src", "include"):
            shutil.copytree(ROOT / folder, self.work / folder, ignore=shutil.ignore_patterns("*.local.h"))
        header = self.work / "src/common/protocol/beacon_frame.h"
        header.write_text(header.read_text(encoding="utf-8") + """
namespace adaptive_lora::beacon_frame::v99 {
constexpr uint8_t kWireVersion = 99;
constexpr uint16_t kScheduleVersion = 96;
}  // namespace adaptive_lora::beacon_frame::v99
""", encoding="utf-8")
        sender = self.work / "src/app/secure_link.cpp"
        source = sender.read_text(encoding="utf-8")
        sender.write_text(source.replace("v10::", "v99::"), encoding="utf-8")
        facts = release_manifest.versions(self.work)
        self.assertEqual((99, 96), (facts["wire_version"], facts["schedule_version"]))
        sender.write_text(source.replace("v10::", "v98::"), encoding="utf-8")
        with self.assertRaisesRegex(ValueError, "v98"):
            release_manifest.versions(self.work)

    def test_release_directory_is_complete_and_checksummed(self):
        dist = self.work / "dist"
        manifest = release_manifest.build(ROOT, self.report_path, dist, "a" * 40, "example/adaptive-lora")
        names = sorted(path.name for path in dist.iterdir())
        self.assertEqual(sorted(["DEPLOY.md", "LICENSE", "NOTICE", "SHA256SUMS", "THIRD_PARTY.md", "bootloader.bin",
                                 "firmware.bin", "firmware.elf", "partitions.bin", "partitions.csv",
                                 "release-manifest.json", "sbom.cdx.json"]), names)
        sums = (dist / "SHA256SUMS").read_text(encoding="utf-8").splitlines()
        self.assertEqual(len(names) - 1, len(sums))
        for line in sums:
            digest, name = line.split("  ")
            self.assertEqual(hashlib.sha256((dist / name).read_bytes()).hexdigest(), digest)
        self.assertEqual("a" * 40, manifest["commit"])
        self.assertIn("NOT MEASURED", (dist / "DEPLOY.md").read_text(encoding="utf-8"))
        sbom = json.loads((dist / "sbom.cdx.json").read_text(encoding="utf-8"))
        self.assertEqual("CycloneDX", sbom["bomFormat"])
        self.assertEqual(manifest["firmware"], sbom["metadata"]["component"]["version"])
        self.assertIn("pkg:github/jgromes/radiolib@7.8.1", sbom["dependencies"][0]["dependsOn"])

    def test_altered_image_or_budget_violation_is_refused(self):
        (self.build / "firmware.bin").write_bytes(b"other bytes")
        with self.assertRaisesRegex(ValueError, "firmware.bin: differs from the build report"):
            release_manifest.build(ROOT, self.report_path, self.work / "dist", "a" * 40, "example/x")
        self.report["violations"] = ["flash: too large"]
        self.report_path.write_text(json.dumps(self.report), encoding="utf-8")
        with self.assertRaisesRegex(ValueError, "budget violations"):
            release_manifest.build(ROOT, self.report_path, self.work / "dist2", "a" * 40, "example/x")

    def test_tag_must_match_the_firmware_version(self):
        stderr = io.StringIO()
        with self.assertRaises(SystemExit), unittest.mock.patch("sys.stderr", stderr):
            release_manifest.main(["--report", str(self.report_path), "--dist", str(self.work / "d"),
                                   "--commit", "b" * 40, "--repository", "example/x", "--tag", "v9.9.9"])
        self.assertIn("does not match the firmware version", stderr.getvalue())


class LockAndAdvisoryTests(unittest.TestCase):
    def test_lock_lines_need_a_sha256(self):
        report = {"install": [{"metadata": {"name": "Some_Package", "version": "1.0"},
                               "download_info": {"archive_info": {"hashes": {"sha256": "ab" * 32}}}}]}
        self.assertEqual([f"some-package==1.0 --hash=sha256:{'ab' * 32}"], pin_requirements.lock_lines(report))
        report["install"][0]["download_info"] = {"url": "x"}
        with self.assertRaisesRegex(ValueError, "no SHA-256"):
            pin_requirements.lock_lines(report)

    def test_osv_reports_only_packages_with_advisories(self):
        class Response(io.BytesIO):
            def __enter__(self):
                return self

            def __exit__(self, *args):
                return False

        sent = {}

        def opener(request, timeout):
            sent["body"] = json.loads(request.data.decode())
            return Response(json.dumps({"results": [{}, {"vulns": [{"id": "GHSA-test"}]}]}).encode())

        found = osv_check.query([("alpha", "1.0"), ("beta", "2.0")], opener=opener)
        self.assertEqual({("beta", "2.0"): ["GHSA-test"]}, found)
        self.assertEqual("PyPI", sent["body"]["queries"][0]["package"]["ecosystem"])
        self.assertIn(("platformio", "6.2.0"), osv_check.locked([ROOT / "tools/ci/platformio.txt"]))


class AdvisoryExceptionTests(unittest.TestCase):
    ADVISORY = "GHSA-rr9w-vmjp-9cg9"

    def setUp(self):
        today = datetime.now(timezone.utc).date()
        self.entry = {
            "id": self.ADVISORY,
            "package": "pillow",
            "version": "13.0.0",
            "reason": "The project does not call ImageMath.",
            "added": (today - timedelta(days=1)).isoformat(),
            "review_by": today.isoformat(),
        }

    def scan(self, entries, ids=(), version="13.0.0", package="pillow"):
        with tempfile.TemporaryDirectory() as scratch:
            lock = Path(scratch) / "requirements.txt"
            lock.write_text(f"{package}=={version} --hash=sha256:{'ab' * 32}\n", encoding="utf-8")
            exceptions = Path(scratch) / "exceptions.json"
            exceptions.write_text(json.dumps(entries), encoding="utf-8")
            findings = {(package, version): list(ids)} if ids else {}
            output = io.StringIO()
            with unittest.mock.patch.object(osv_check, "EXCEPTIONS", exceptions), \
                    unittest.mock.patch.object(osv_check, "query", return_value=findings), \
                    redirect_stdout(output), redirect_stderr(output):
                status = osv_check.main([str(lock)])
        return status, output.getvalue()

    def test_prints_and_applies_exact_exception_through_review_date(self):
        status, output = self.scan([self.entry], [self.ADVISORY])
        self.assertEqual(0, status, output)
        self.assertIn(f"exception applied: pillow==13.0.0: {self.ADVISORY}", output)
        self.assertIn(self.entry["review_by"], output)
        self.assertIn(self.entry["reason"], output)

    def test_unlisted_advisory_still_fails(self):
        status, output = self.scan([self.entry], [self.ADVISORY, "GHSA-other-finding"])
        self.assertEqual(1, status, output)
        self.assertIn("OSV: pillow==13.0.0: GHSA-other-finding", output)
        self.assertIn("exception applied", output)

    def test_exception_does_not_cover_another_version_or_package(self):
        for package, version in (("pillow", "13.0.1"), ("other-package", "13.0.0")):
            with self.subTest(package=package, version=version):
                status, output = self.scan([self.entry], [self.ADVISORY], version, package)
                self.assertEqual(1, status, output)
                self.assertIn(f"OSV: {package}=={version}: {self.ADVISORY}", output)
                self.assertIn("stale exception: pillow==13.0.0", output)

    def test_unused_exception_fails_even_when_osv_reports_no_advisories(self):
        status, output = self.scan([self.entry])
        self.assertEqual(1, status, output)
        self.assertIn(f"stale exception: pillow==13.0.0: {self.ADVISORY}", output)

    def test_expired_exception_fails(self):
        status, output = self.scan([dict(self.entry, review_by=self.entry["added"])], [self.ADVISORY])
        self.assertEqual(2, status, output)
        self.assertIn("expired", output)
        self.assertNotIn("exception applied", output)

    def test_malformed_exceptions_fail_closed(self):
        today = datetime.now(timezone.utc).date()
        cases = {
            "wrong top-level type": self.entry,
            "wrong entry type": [None],
            "unknown field": [dict(self.entry, typo="extra")],
            "missing fields": [{"id": self.ADVISORY}],
            "duplicate exception": [self.entry, self.entry],
            "blank reason": [dict(self.entry, reason=" ")],
            "version range": [dict(self.entry, version="<13.0.1")],
            "bad date": [dict(self.entry, added="yesterday")],
            "review before added": [dict(self.entry, review_by=(today - timedelta(days=2)).isoformat())],
            "over 30 days": [dict(self.entry, review_by=(today + timedelta(days=30)).isoformat())],
        }
        for description, entries in cases.items():
            with self.subTest(description=description):
                status, output = self.scan(entries, [self.ADVISORY])
                self.assertEqual(2, status, output)
                self.assertNotIn("exception applied", output)


if __name__ == "__main__":
    unittest.main()
