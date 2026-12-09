# SPDX-License-Identifier: GPL-3.0-only
import contextlib
import csv
import io
from pathlib import Path
import tempfile
import unittest

from capture_join import COLUMNS, join, main


def sample(gateway_boot, frame, node, client_boot, outcome="first", app="accepted", sf=7):
    # Field order follows MulticlientLink::logLinkSamples.
    received = outcome != "missed"
    return (f"event=V3_LINK_SAMPLE,network_id=1,gateway_id=1,gateway_boot={gateway_boot},frame_id={frame},"
            f"source_id={node},client_boot={client_boot},sf={sf},outcome={outcome},app={app if received else 'n/a'},"
            f"rssi_dbm={'-61.5' if received else 'N/A'},snr_db={'9.25' if received else 'N/A'},next_sf={sf},"
            f"locked=0,adr=observe,timing=ok,payload_bytes=32,rx_us={'4500000' if received else 'N/A'},"
            "adr_rule=delivery_window")


def client_event(name, node, client_boot, frame, result, sf=7):
    # Field order follows SerialLogger::event.
    return (f"uptime_us=1000,role=CLIENT,network_id=1,node_id={node},event={name},source_id={node},"
            f"destination_id=1,sequence=3,boot_id={client_boot},frame_id={frame},config_version=1,"
            f"schedule_version=2,sf={sf},bw_khz=125,freq_mhz=915.000,rssi_dbm=N/A,snr_db=N/A,toa_us=N/A,"
            f"code=0,result={result}")


def grant(node, frame, sf=7):
    return f"event=ADR_APPLY,frame_id={frame},node_id={node},sf={sf}"


class CaptureJoinTests(unittest.TestCase):
    def test_delivered_frame_joins_gateway_and_client_records(self):
        gateway = [sample(11, 5, 2, 21), "event=APP_PAYLOAD,source_id=2,boot_id=21,frame_id=5,bytes=32"]
        client = [grant(2, 5), client_event("V3_DATA_TX", 2, 21, 5, "started"),
                  client_event("V3_PAYLOAD_RESULT", 2, 21, 5, "accepted")]
        [row] = join("run-1", gateway, [client])
        self.assertEqual(set(COLUMNS), set(row))
        self.assertEqual({"run_id": "run-1", "gateway_boot": "11", "frame_id": "5", "node_id": "2",
                          "client_boot": "21", "grant_seen": "yes", "payload_bytes": "32", "data_sf": "7",
                          "first_tx": "yes", "first_received": "yes", "app_accepted": "yes", "client_ack": "yes",
                          "attempts": "1", "rssi_dbm": "-61.5", "snr_db": "9.25", "rx_us": "4500000",
                          "timing": "ok", "segment": "1"}, row)

    def test_retry_and_exhausted_frames_count_every_start(self):
        gateway = [sample(11, 6, 2, 21, outcome="retry"), sample(11, 7, 2, 21, outcome="missed")]
        client = [grant(2, 6, 8), client_event("V3_DATA_TX", 2, 21, 6, "started", 8),
                  client_event("V3_DATA_TX", 2, 21, 6, "started", 8),
                  client_event("V3_PAYLOAD_RESULT", 2, 21, 6, "accepted", 8),
                  client_event("V3_DATA_TX", 2, 21, 7, "deadline_miss"),
                  client_event("V3_PAYLOAD_RESULT", 2, 21, 7, "retry_exhausted_unknown")]
        retry, missed = join("run-2", gateway, [client])
        self.assertEqual(("2", "no", "yes", "yes"),
                         (retry["attempts"], retry["first_received"], retry["app_accepted"], retry["client_ack"]))
        # Frame 7 had no Grant on the Client and no DATA start.
        self.assertEqual(("no", "no", "0", "unknown", "N/A"),
                         (missed["grant_seen"], missed["first_tx"], missed["attempts"], missed["client_ack"],
                          missed["rx_us"]))

    def test_missing_client_log_leaves_client_columns_unknown(self):
        [row] = join("run-3", [sample(11, 5, 3, 31)], [])
        for column in ("grant_seen", "first_tx", "client_ack", "attempts"):
            self.assertEqual("unknown", row[column], column)
        self.assertEqual("yes", row["app_accepted"])

    def test_repeated_frame_after_gateway_restart_is_not_matched(self):
        gateway = [sample(11, 5, 2, 21), sample(12, 5, 2, 21), sample(12, 6, 2, 0, outcome="missed")]
        client = [grant(2, 5), client_event("V3_DATA_TX", 2, 21, 5, "started")]
        first, second, absent = join("run-4", gateway, [client])
        self.assertEqual(("1", "2"), (first["segment"], second["segment"]))
        self.assertEqual(["unknown", "unknown"], [first["attempts"], second["attempts"]])
        self.assertEqual("unknown", absent["client_boot"])

    def test_command_line_writes_a_new_csv_only(self):
        with tempfile.TemporaryDirectory() as tmp:
            capture = Path(tmp) / "capture-1"
            capture.mkdir()
            (capture / "gateway.log").write_text(sample(11, 5, 2, 21) + "\n", encoding="utf-8")
            (capture / "client.log").write_text(grant(2, 5) + "\n", encoding="utf-8")
            (capture / "client.chunks.jsonl").write_text("{}\n", encoding="utf-8")
            out = Path(tmp) / "frames.csv"
            messages = io.StringIO()
            with contextlib.redirect_stderr(messages):
                self.assertEqual(0, main([str(capture), "--out", str(out)]))
            with out.open(encoding="utf-8", newline="") as file:
                rows = list(csv.DictReader(file))
            self.assertEqual(["capture-1"], [row["run_id"] for row in rows])
            self.assertEqual("yes", rows[0]["grant_seen"])
            with contextlib.redirect_stderr(messages), self.assertRaises(SystemExit):
                main([str(capture), "--out", str(out)])
            with contextlib.redirect_stderr(messages), self.assertRaises(SystemExit):
                main([str(Path(tmp) / "missing"), "--out", str(Path(tmp) / "other.csv")])
            self.assertIn("Joined 1 Client frames", messages.getvalue())
            self.assertIn("no gateway.log", messages.getvalue())


if __name__ == "__main__":
    unittest.main()
