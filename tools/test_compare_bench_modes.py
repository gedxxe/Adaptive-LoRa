# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2027 I Gede Bagus Jayendra. Attribution terms: see NOTICE
import contextlib
import csv
from decimal import Decimal
import hashlib
import io
import json
from pathlib import Path
import tempfile
import unittest

from compare_bench_modes import LEDGER_COLUMNS, MODES, age_ratio_summary, main, measure_ledger


def ledger(events):
    return [dict(zip(LEDGER_COLUMNS, (str(index), event, str(node), str(when), sample)))
            for index, (event, node, when, sample) in enumerate(events, 1)]


class CompareBenchModesTests(unittest.TestCase):
    def test_age_with_warmup_loss_reset_and_repeat(self):
        rows = ledger([
            ("power_on", 2, 0, ""),
            ("generated", 2, 2, "old"),
            ("received", 2, 4, "old"),
            ("generated", 2, 10, "missed"),
            ("power_off", 2, 15, ""),
            ("power_on", 2, 17, ""),
            ("received", 2, 18, "old"),
            ("generated", 2, 20, "new"),
            ("received", 2, 21, "new"),
            ("received", 2, 23, "new"),
            ("end", "", 25, ""),
        ])
        # Ages at the edges of the three powered pieces are 8..13, 0..4 and 1..5.
        ages, generated, arrived = measure_ledger(rows, {2: Decimal(10)}, Decimal(10), Decimal(25))
        self.assertAlmostEqual(ages[2], (52.5 + 8 + 12) / 130)
        self.assertEqual((generated, arrived), ({2: 2}, {2: 1}))
        with self.assertRaisesRegex(ValueError, "missing or unordered"):
            measure_ledger(rows[:3] + rows[4:], {2: Decimal(10)}, Decimal(10), Decimal(25))
        with self.assertRaisesRegex(ValueError, "no end marker"):
            measure_ledger(rows[:-1], {2: Decimal(10)}, Decimal(10), Decimal(25))

    def test_paired_interval(self):
        self.assertEqual(age_ratio_summary([1, 4]), {"geometric_mean": 2, "ci95": None})
        result = age_ratio_summary([1, 2, 4])
        self.assertAlmostEqual(result["geometric_mean"], 2)
        self.assertAlmostEqual(result["ci95"][0], 2 ** (1 - 4.30265273 / 3 ** 0.5), places=7)
        self.assertAlmostEqual(result["ci95"][1], 2 ** (1 + 4.30265273 / 3 ** 0.5), places=7)

    def test_cli_scores_eight_clients_and_selects_airtime_by_observation(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            block = {}
            for mode in MODES:
                block[mode] = mode
                self.write_capture(root / mode, mode)
            manifest = root / "blocks.json"
            manifest.write_text(json.dumps({"blocks": [block], "warmup_s": 10, "observation_s": 10,
                                            "queue_records": 1, "periods_s": {node: 10 for node in range(2, 10)}}),
                                encoding="utf-8")
            output = io.StringIO()
            with contextlib.redirect_stdout(output):
                self.assertEqual(main([str(manifest)]), 0)
            block, summary = map(json.loads, output.getvalue().splitlines())
            for mode in MODES:
                result = block["modes"][mode]
                self.assertEqual(result["client_age"], {str(node): 0.5 for node in range(2, 10)})
                self.assertEqual(result["delivery_share"], 1)
                self.assertEqual(result["nominal_airtime_us"], {"gateway": 400000, "clients": 480000})
            self.assertEqual(summary["paired_age_ratios_to_static_tdma"]["adaptive"],
                             {"geometric_mean": 1, "ci95": None})

    def write_capture(self, directory, mode):
        directory.mkdir()
        streams = {}
        for node in range(1, 10):
            name = "gateway" if node == 1 else "client" if node == 2 else f"client-{node - 1}"
            schedule = f"event=SCHEDULE_CONFIG,scheduler={mode},queue_records=1"
            if node == 1:
                early = "event=V11_BEACON_TX,result=sent,session=5,frame_id=1,airtime_us=300000"
                observed = "event=V11_BEACON_TX,result=sent,session=5,frame_id=3,airtime_us=400000"
            else:
                tx = (f"event=V11_DATA_TX,result=started,node_id={node},source_id={node},sf=7,toa_us=60000,"
                      "schedule_version=8,bw_khz=125,code=0")
                early = tx + ",frame_id=1"
                observed = tx + ",frame_id=3"
            lines = [
                (0, "event=STATUS,log_dropped=0"), (0, schedule), (9, early), (12, observed),
                (20, "event=STATUS,log_dropped=0"),
            ]
            raw = bytearray()
            chunks = []
            for seconds, line in lines:
                data = (line + "\n").encode()
                chunks.append({"offset": len(raw), "length": len(data), "monotonic_ns": seconds * 1_000_000_000})
                raw.extend(data)
            raw_file, chunk_file = f"{name}.log", f"{name}.chunks.jsonl"
            (directory / raw_file).write_bytes(raw)
            (directory / chunk_file).write_text("".join(json.dumps(row) + "\n" for row in chunks), encoding="utf-8")
            streams[name] = {"raw_file": raw_file, "chunk_file": chunk_file, "error": None,
                             "bytes": len(raw), "sha256": hashlib.sha256(raw).hexdigest()}
        record = {"capture_schema": 2, "state": "COMPLETE", "errors": [], "quality_flags": [], "streams": streams,
                  "run_id": directory.name, "started_monotonic_ns": 0, "measurement_stop_monotonic_ns": 20_000_000_000,
                  "operator_metadata": {"client_ids": list(range(2, 10)), "evidence": "HOST", "case": "mixed",
                                        "scheduler": mode, "p1_queue_records": 1, "rf_profile": "ID_920_923"}}
        (directory / "capture.json").write_text(json.dumps(record), encoding="utf-8")
        events = [(event, node, when, identity)
                  for when, identity, event in [(0, "", "power_on"), (0, "first", "generated"), (0, "first", "received"),
                                                 (10, "second", "generated"), (10, "second", "received")]
                  for node in range(2, 10)]
        with (directory / "p1.csv").open("w", encoding="utf-8", newline="") as file:
            writer = csv.DictWriter(file, fieldnames=LEDGER_COLUMNS)
            writer.writeheader()
            writer.writerows(ledger(events + [("end", "", 20, "")]))
