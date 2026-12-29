# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
import csv
from contextlib import redirect_stderr
import io
import os
from pathlib import Path
import tempfile
import unittest

from app_ingest import ingest, main, parse_frame

FIXTURE = Path(__file__).parent / "fixtures" / "app_ingest" / "host-link-pair.stream"


class ApplicationIngestTest(unittest.TestCase):
    def test_production_link_fixture(self):
        # ADAPTIVE_LORA_APP_FIXTURE can point to a fresh native test export.
        fixture = Path(os.environ.get("ADAPTIVE_LORA_APP_FIXTURE", FIXTURE))
        with tempfile.TemporaryDirectory() as directory:
            out = Path(directory) / "records"
            summary = io.StringIO()
            with fixture.open("rb") as source:
                ingest(source, out, summary)
            self.assertEqual(["client-2.csv", "client-3.csv"], sorted(path.name for path in out.iterdir()))
            client2, client3 = (self.read_rows(out / f"client-{node}.csv") for node in (2, 3))
            self.assertEqual([("100", "0", "000aff"), ("101", "0", "2c0d")], self.record_fields(client2))
            self.assertEqual([("200", "0", ""), ("200", "2", "2c0d")], self.record_fields(client3))
            self.assertNotEqual(client2[0]["gateway_boot"], client2[1]["gateway_boot"])
            self.assertNotEqual(client2[0]["client_boot"], client2[1]["client_boot"])
            gateway, client, gap, totals = summary.getvalue().splitlines()
            self.assertEqual("gateway_boot frame=2 previous={} current={}".format(
                client2[0]["gateway_boot"], client2[1]["gateway_boot"]), gateway)
            self.assertEqual("client_boot frame=2 client=2 previous={} current={}".format(
                client2[0]["client_boot"], client2[1]["client_boot"]), client)
            self.assertEqual("gap client=3 stream=200 first=1 last=1", gap)
            self.assertEqual("records=4 clients=2 duplicates=1 reset_boundaries=2 missing_sequences=1", totals)

    def test_late_arrival_fills_gap_and_preserves_first_arrival_order(self):
        source = io.BytesIO(b"ALORA1,2,1,5,3,4,0,\nALORA1,2,1,7,3,4,0,\nALORA1,2,1,6,3,4,0,\n")
        with tempfile.TemporaryDirectory() as directory:
            out = Path(directory) / "records"
            summary = io.StringIO()
            ingest(source, out, summary)
            self.assertEqual(["5", "7", "6"], [row["sequence"] for row in self.read_rows(out / "client-2.csv")])
            self.assertIn("missing_sequences=0", summary.getvalue())

    def test_reused_identity_with_different_body_refuses_import(self):
        source = io.BytesIO(b"ALORA1,2,1,0,3,4,1,00\nALORA1,2,1,0,5,6,1,ff\n")
        with tempfile.TemporaryDirectory() as directory:
            out = Path(directory) / "records"
            with self.assertRaisesRegex(ValueError, "Conflicting record identity"):
                ingest(source, out, io.StringIO())
            self.assertFalse(out.exists())

    def test_wrap_and_late_pre_wrap_sequence_preserve_gap_and_order(self):
        source = io.BytesIO(b"ALORA1,2,1,65533,3,4,0,\nALORA1,2,1,0,3,4,0,\n"
                            b"ALORA1,2,1,65535,3,4,0,\nALORA1,2,1,0,3,4,0,\n")
        with tempfile.TemporaryDirectory() as directory:
            out = Path(directory) / "records"
            summary = io.StringIO()
            ingest(source, out, summary)
            self.assertEqual(["65533", "0", "65535"],
                             [row["sequence"] for row in self.read_rows(out / "client-2.csv")])
            self.assertIn("gap client=2 stream=1 first=65534 last=65534", summary.getvalue())
            self.assertIn("duplicates=1 reset_boundaries=0 missing_sequences=1", summary.getvalue())

    def test_frame_validation(self):
        maximum = b"ALORA1,65534,4294967295,65535,4294967295,4294967295,58," + b"ef" * 58 + b"\n"
        self.assertEqual("ef" * 58, parse_frame(maximum, 1).body_hex)
        for line in (
            b"event=APP_PAYLOAD,source_id=2,boot_id=3,frame_id=4,bytes=1\n",
            b"ALORA1,2,1,0,3,4,1,aa",
            b"ALORA1,2,1,0,3,4,1,\n",
            b"ALORA1,2,0,0,3,4,1,aa\n",
            b"ALORA1,65535,1,0,3,4,0,\n",
            b"ALORA1,2,1,65536,3,4,0,\n",
            b"ALORA1,2,1,0,4294967296,4,0,\n",
            b"ALORA1,2,1,0,3,4,2,AABB\n",
            maximum + b"x",
        ):
            with self.subTest(line=line), self.assertRaises(ValueError):
                parse_frame(line, 1)

    def test_cli_keeps_existing_directory_untouched(self):
        with tempfile.TemporaryDirectory() as directory:
            source = Path(directory) / "source.stream"
            source.write_bytes(b"")
            errors = io.StringIO()
            with redirect_stderr(errors), self.assertRaises(SystemExit) as failure:
                main([str(source), "--out", directory])
            self.assertEqual(1, failure.exception.code)
            self.assertIn("already exists", errors.getvalue())
            self.assertEqual([source], list(Path(directory).iterdir()))

    @staticmethod
    def read_rows(file):
        with file.open(newline="", encoding="ascii") as stream:
            return list(csv.DictReader(stream))

    @staticmethod
    def record_fields(rows):
        return [(row["stream_id"], row["sequence"], row["body_hex"]) for row in rows]


if __name__ == "__main__":
    unittest.main()
