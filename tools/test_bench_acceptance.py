# SPDX-License-Identifier: GPL-3.0-only
import contextlib
import csv
import hashlib
import io
import json
from pathlib import Path
import re
import shutil
import tempfile
import unittest

from bench_acceptance import (TX_COLUMNS, age_check, evaluate, main, peak_airtime, reliability_checks,
                              revisit_check)
from capture_join import main as join_main

FIXTURES = Path(__file__).parent / "fixtures" / "bench"


class AcceptanceTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)

    def fixtures(self, name="host-rotation"):
        run = Path(self.temp.name) / name
        shutil.copytree(FIXTURES / name, run)
        record = json.loads((run / "capture.json").read_text(encoding="utf-8"))
        self.run, self.manifest, self.joined = run, record, run / "frames.csv"
        self.timing = run / "timing.csv"
        return self.evaluate

    def evaluate(self, use_timing=True, refresh_hashes=True):
        if refresh_hashes:
            for file in self.run.glob("*.log"):
                raw = file.read_bytes()
                self.manifest["streams"][file.stem] = {"raw_file": file.name, "error": None, "bytes": len(raw),
                                                       "sha256": hashlib.sha256(raw).hexdigest()}
        (self.run / "capture.json").write_text(json.dumps(self.manifest), encoding="utf-8")
        self.joined.unlink(missing_ok=True)
        with contextlib.redirect_stderr(io.StringIO()):
            self.assertEqual(0, join_main([str(self.run), "--out", str(self.joined)]))
        evidence, results = evaluate(self.run, self.joined, self.timing if use_timing else None)
        self.assertEqual("HOST", evidence)
        return {result.name: result.status for result in results}

    def modify(self, filename, transform):
        path = self.run / filename
        initial = path.read_text(encoding="utf-8")
        modified = transform(initial)
        self.assertNotEqual(initial, modified)
        path.write_bytes(modified.encode("utf-8"))

    def test_rotation_and_freshness_and_reset_production_fixtures(self):
        for scenario in ("host-rotation", "host-freshness", "host-reset"):
            with self.subTest(scenario=scenario):
                results = self.fixtures(scenario)(refresh_hashes=False)
                self.assertNotIn("FAIL", results.values())
                self.assertEqual("PASS", results["tx_slots"])
                self.assertEqual("PASS", results["group_revisit"])
                self.assertEqual("NOT MEASURED", results["current_supply"])
                if scenario == "host-reset":
                    self.assertEqual("PASS", results["client_reset_recovery"])
                    self.assertEqual("PASS", results["gateway_reset_recovery"])

    def test_missing_ack_fails_delivery_and_returns_nonzero(self):
        evaluate_run = self.fixtures()
        self.modify("client.log", lambda s: re.sub(r"^.*event=V3_PAYLOAD_RESULT,.*result=accepted\n", "", s,
                                                   count=1, flags=re.M))
        self.assertEqual("FAIL", evaluate_run()["application_delivery"])
        output = io.StringIO()
        with contextlib.redirect_stdout(output):
            self.assertEqual(1, main([str(self.run), str(self.joined), "--timing", str(self.timing)]))
        self.assertIn("FAIL          application_delivery", output.getvalue())

    def test_out_of_slot_fails_on_exclusive_deadline(self):
        evaluate_run = self.fixtures()
        with self.timing.open(newline="") as file:
            timing = list(csv.DictReader(file))
        row = next(row for row in timing if row["event"] == "V3_DATA_TX")
        row["slot_us"] = str(int(row["edge_us"]) - 60_000)
        with self.timing.open("w", newline="") as file:
            writer = csv.DictWriter(file, fieldnames=TX_COLUMNS)
            writer.writeheader()
            writer.writerows(timing)
        results = evaluate_run()
        self.assertEqual("FAIL", results["tx_slots"])
        self.assertEqual("PASS", results["serial_schedule"])

    def test_airtime_above_profile_limit_fails(self):
        evaluate_run = self.fixtures()
        self.manifest["operator_metadata"]["rf_profile"] = "ID_920_923"
        for filename in self.run.glob("*.log"):
            self.modify(filename.name, lambda s: s.replace("US_FCC_15_249", "ID_920_923")
                        .replace("duty_ppm=1000000,duty_window_s=0", "duty_ppm=10000,duty_window_s=3600"))
        self.modify("gateway.log", lambda s: re.sub(r"toa_us=\d+", "toa_us=36000001", s, count=1))
        self.assertEqual("FAIL", evaluate_run()["accounted_airtime"])

    def test_missed_rotation_turn_fails_revisit(self):
        evaluate_run = self.fixtures()
        self.modify("gateway.log", lambda s: re.sub(r"^event=V3_LINK_SAMPLE,.*frame_id=2,.*\n", "", s, flags=re.M))
        self.assertEqual("FAIL", evaluate_run()["group_revisit"])

    def test_freshness_tail_missing_revisit(self):
        rows = {(1, turn): [{"source_id": str(node)} for node in (2, 3) if node != 3 or turn < 3]
                for turn in range(1, 8)}
        self.assertEqual("FAIL", revisit_check(rows, [2, 3], {"scheduler": "FRESHNESS"}, 0).status)

    def test_leaked_payload_byte_fails_privacy(self):
        evaluate_run = self.fixtures()
        self.modify("gateway.log", lambda s: s.replace(",bytes=32\n", ",bytes=32,payload_hex=49\n", 1))
        self.assertEqual("FAIL", evaluate_run()["log_privacy"])

    def test_duplicate_gateway_application_callback_fails(self):
        evaluate_run = self.fixtures()
        self.modify("gateway.log", lambda s: re.sub(r"^event=APP_PAYLOAD,.*\n", r"\g<0>\g<0>", s,
                                                    count=1, flags=re.M))
        self.assertEqual("FAIL", evaluate_run()["application_duplicates"])

    def test_timing_absent_and_hash_changed(self):
        evaluate_run = self.fixtures()
        self.assertEqual("NOT MEASURED", evaluate_run(use_timing=False)["tx_slots"])
        self.modify("gateway.log", lambda s: s + "not in the manifest\n")
        with self.assertRaisesRegex(ValueError, "raw bytes do not match"):
            evaluate_run(refresh_hashes=False)

    def test_sliding_window_includes_partial_transmissions(self):
        self.assertEqual(8, peak_airtime([(0, 5), (8, 12)], 11))
        self.assertEqual(5, peak_airtime([(0, 13)], 5))

    def test_operations_sink_timing_at_exclusive_boundary(self):
        path = Path(self.temp.name) / "reliability.csv"
        for bound, expected in ((9999, "PASS"), (10000, "FAIL")):
            path.write_text(f"case,metric,value\nA6,worst_sink_us,{bound}\n", encoding="utf-8")
            results = {result.name: result.status for result in reliability_checks(path)}
            self.assertEqual(expected, results["operations_A6"])
            self.assertEqual("NOT MEASURED", results["operations_A1"])

    def test_b13_age_includes_warmup_and_rejects_duplicate_samples(self):
        path = Path(self.temp.name) / "deliveries.csv"
        rows = "node_id,period_s,sample_id,rx_s,generated_s\n2,30,1,900,900\n2,30,2,2250,2250\n"
        path.write_text(rows, encoding="utf-8")
        result = age_check(path, [2], {"case": "mixed"})
        self.assertEqual("PASS", result.status)
        self.assertIn("normalized age 22.500", result.detail)
        path.write_text(rows.replace("30,2,", "30,1,"), encoding="utf-8")
        self.assertEqual("FAIL", age_check(path, [2], {"case": "mixed"}).status)
