# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Acceptance-requirement tests for host capture only; never opens real ports."""
import contextlib
import hashlib
import io
import json
import os
import shutil
import signal
import tempfile
import threading
import time
import types
import unittest
from pathlib import Path
from unittest.mock import patch

import bench_acceptance
import capture_bench as capture
import capture_join

FIXTURE_WATCHDOG_SECONDS = 60
# The formats of src/app/health_report.cpp.
DELIVERY_LINE = ("event=DELIVERY,role=SIDE,ack_meaning=gateway_application,rx_packets=6,authenticated=6,auth_drops=0,"
                 "app_accepted=4,app_persisted=0,app_refused=0,frame_duplicates=0,record_duplicates=0,worst_sink_us=9,"
                 "ack_frame=5,ack_slots=4,ack_echoes=0\n")
QUEUE_LINE = ("event=QUEUE,active=1,depth=8,high_water=8,in_flight=0,head_attempts=0,submitted=12,rejected_full=9,"
              "store_failed=0,superseded=0,evicted=0,delivered=4,retried=0,expired=0,not_admitted=0,restored=0,"
              "store_errors=0,oldest_age_ms=24000\n")


class SerialException(OSError):
    """As in pyserial."""


class Port:
    def __setattr__(self, name, value):
        if name in ("dtr", "rts") and self.port is not None:
            self.owner.modem_changes.append((self.port, name, value, time.monotonic_ns()))
            if name == "rts" and value and self.port == self.owner.fail_reset:
                raise SerialException("Simulated RTS assertion failure")
        super().__setattr__(name, value)

    def __init__(self, owner, **kwargs):
        self.owner = owner
        self.kwargs = kwargs
        self.port = None
        self.dtr = self.rts = True
        self.writes = []
        self.closed = threading.Event()
        self.data = owner.data_after if owner.unplugged and owner.data_after else owner.data
        self.offset = 0
        self.reads = 0

    def open(self):
        self.owner.opened.append(self)
        if self.owner.unplugged and self.port == self.owner.unplug and self.owner.absent_opens:
            self.owner.absent_opens -= 1
            raise SerialException("Simulated absent port")
        if self.port.startswith("MISSING"):
            raise OSError("Simulated missing port")
        self.owner.lines.append((self.dtr, self.rts))

    def write(self, data):
        self.writes.append(data)
        return len(data) - 1 if self.owner.short_write else len(data)

    def read(self, size):
        if self.owner.observe_reads:
            self.owner.read_times.append((self.port, time.monotonic_ns()))
        self.owner.read_sizes.append(size)
        self.owner.entered.set()
        if self.owner.block:
            self.owner.release.wait()
        if self.owner.disconnect and self.reads:
            raise OSError("Simulated disconnect")
        if self.port == self.owner.unplug and self.reads and not self.owner.unplugged:
            self.owner.unplugged = True
            raise SerialException("Simulated unplugged board")
        self.reads += 1
        result = self.data[self.offset:self.offset + size]
        self.offset += len(result)
        if not result:
            # Starting the next read means the previous chunk was written.
            with self.owner.progress:
                self.owner.drained.add(self.port)
                self.owner.progress.notify_all()
            time.sleep(0.001)
        return result

    def close(self):
        self.closed.set()


class Backend:
    def __init__(self):
        self.data = b"event=STATUS,log_dropped=0\n"
        self.opened, self.lines, self.read_sizes = [], [], []
        self.modem_changes, self.read_times = [], []
        self.observe_reads = False
        self.fail_reset = None
        self.short_write = self.disconnect = self.block = False
        self.entered, self.release = threading.Event(), threading.Event()
        self.progress = threading.Condition()
        self.drained = set()
        self.expected_ports = 0
        self.unplug, self.unplugged, self.absent_opens, self.data_after = None, False, 0, b""

    def Serial(self, **kwargs):
        return Port(self, **kwargs)


class CaptureTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(prefix="adaptive-lora-capture-test-")
        self.addCleanup(self.temp.cleanup)
        self.directory = Path(self.temp.name)
        self.out = self.directory / "run"
        self.backend = Backend()
        self.interrupt = False
        self.elapsed_ns = 0
        backend = self.backend

        test = self

        class StopEvent(threading.Event):
            def set(self):
                with backend.progress:
                    super().set()
                    backend.progress.notify_all()

            def wait(self, seconds):
                if backend.observe_reads:
                    return super().wait(seconds)
                if backend.block or test.interrupt:
                    if not backend.entered.wait(FIXTURE_WATCHDOG_SECONDS):
                        raise AssertionError("Fake reader did not start")
                if test.interrupt:
                    raise KeyboardInterrupt
                if not backend.block:
                    with backend.progress:
                        if not backend.progress.wait_for(
                                lambda: self.is_set() or len(backend.drained) == backend.expected_ports,
                                FIXTURE_WATCHDOG_SECONDS):
                            raise AssertionError("Fake readers did not drain")
                test.elapsed_ns += round(seconds * capture.NS_PER_SECOND) + 1
                return self.is_set()

        self.patches = [patch.object(capture, "serial", types.SimpleNamespace(
                            Serial=backend.Serial, SerialException=SerialException, VERSION="fake")),
                        patch.object(capture, "threading", types.SimpleNamespace(
                            Event=StopEvent, Thread=threading.Thread, Lock=threading.Lock)),
                        patch.object(capture, "time", types.SimpleNamespace(
                            monotonic_ns=lambda: time.monotonic_ns() + self.elapsed_ns,
                            monotonic=time.monotonic, sleep=time.sleep)),
                        patch.object(capture, "FINAL_STATUS_SECONDS", 0.01),
                        patch.object(capture, "REOPEN_SECONDS", 0.001),
                        patch.object(capture, "JOIN_SECONDS", FIXTURE_WATCHDOG_SECONDS)]
        for p in self.patches:
            p.start()
            self.addCleanup(p.stop)

    def tearDown(self):
        self.backend.release.set()
        for port in self.backend.opened:
            self.assertTrue(port.closed.wait(FIXTURE_WATCHDOG_SECONDS), "Fake port did not close")

    def run_capture(self, args=None, seconds=1, stderr=None):
        args = args if args is not None else ["--board", "FAKE_BOARD"]
        self.backend.expected_ports = sum(arg in ("--board", "--gateway", "--client") for arg in args)
        with contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(stderr or io.StringIO()):
            return capture.main(args + ["--seconds", str(seconds), "--out", str(self.out)])

    def record(self):
        return json.loads((self.out / "capture.json").read_text())

    def test_running_checkpoint_has_flushed_counters_and_reset_pulse(self):
        self.backend.observe_reads = True
        self.backend.data = b"event=STATUS\npartial"
        checkpoints = []
        replace = os.replace

        def observe(source, target):
            replace(source, target)
            if Path(target) == self.out / "capture.json":
                checkpoints.append(self.record())

        with patch("os.replace", side_effect=observe), \
                patch.object(capture, "CHECKPOINT_SECONDS", 0.2, create=True):
            self.assertEqual(0, self.run_capture(["--board", "FAKE_BOARD", "--reset", "board@1"], seconds=2))
        checkpoint = next((row for row in checkpoints if row["state"] == "RUNNING"
                           and row.get("reset_pulses")), None)
        self.assertIsNotNone(checkpoint)
        self.assertGreater(checkpoint["checkpoint_monotonic_ns"], checkpoint["started_monotonic_ns"])
        self.assertIn("+00:00", checkpoint["checkpoint_utc"])
        info = checkpoint["streams"]["board"]
        self.assertEqual((len(self.backend.data), 1, 1, 7),
                         tuple(info[field] for field in ("bytes", "chunks", "newlines", "trailing_bytes")))
        self.assertIsNotNone(checkpoint["reset_pulses"][0]["ended_monotonic_ns"])

    def test_signal_finalizes_and_closes_ports(self):
        self.backend.observe_reads = True
        for signum in (signal.SIGINT, signal.SIGTERM, *([signal.SIGBREAK] if hasattr(signal, "SIGBREAK") else [])):
            with self.subTest(signum=signum):
                self.out = self.directory / str(signum)
                previous = signal.getsignal(signum)
                original_read = Port.read

                def read(port, size):
                    chunk = original_read(port, size)
                    if port.reads == 2 and signal.getsignal(signum) != previous:
                        signal.raise_signal(signum)
                    return chunk

                with patch.object(Port, "read", read):
                    self.assertEqual(130, self.run_capture(seconds=1))
                record = self.record()
                self.assertEqual("INTERRUPTED", record["state"])
                self.assertGreater(record["ended_monotonic_ns"], record["started_monotonic_ns"])
                self.assertEqual(len(self.backend.data), record["streams"]["board"]["bytes"])
                self.assertTrue(self.backend.opened[-1].closed.is_set())
                self.assertEqual([b"status\n"], self.backend.opened[-1].writes)
                self.assertEqual(previous, signal.getsignal(signum))

    def test_duration_over_seven_days_is_rejected_before_open(self):
        for seconds in (604801, int(threading.TIMEOUT_MAX) + 1):
            with self.subTest(seconds=seconds):
                self.out = self.directory / str(seconds)
                stderr = io.StringIO()
                with self.assertRaises(SystemExit) as result:
                    self.run_capture(seconds=seconds, stderr=stderr)
                self.assertEqual(2, result.exception.code)
                self.assertIn("604800", stderr.getvalue())
                self.assertFalse(self.out.exists())
                self.assertEqual([], self.backend.opened)

    def test_duration_of_seven_days_is_accepted(self):
        with patch.object(capture, "CHECKPOINT_SECONDS", 604801), \
                patch.object(capture, "INTERRUPT_POLL_SECONDS", 604800):
            self.assertEqual(0, self.run_capture(seconds=604800))
        self.assertEqual(604800, self.record()["requested_seconds"])

    def test_pair_raw_timestamps_hashes_and_preopen_modem_lines(self):
        self.backend.data = b"event=STATUS,protocol=10,log_dropped=0\nevent=V11_DATA_TX,schedule_version=7,sequence=246\n"
        self.assertEqual(0, self.run_capture(["--gateway", "FAKE_GW", "--client", "FAKE_CLIENT"]))
        record = self.record()
        self.assertEqual("COMPLETE", record["state"])
        self.assertEqual({"gateway", "client"}, set(record["streams"]))
        self.assertNotIn("reset_pulses", record)
        self.assertEqual([], self.backend.modem_changes)
        self.assertEqual([(False, False), (False, False)], self.backend.lines)
        for port in self.backend.opened:
            self.assertEqual([b"status\n", b"health\n", b"status\n"], port.writes)
            self.assertIsNone(port.kwargs["port"])
        for role, state in record["streams"].items():
            raw = (self.out / (role + ".log")).read_bytes()
            self.assertEqual(self.backend.data, raw)
            self.assertEqual(hashlib.sha256(raw).hexdigest(), state["sha256"])
            rows = [json.loads(l) for l in (self.out / (role + ".chunks.jsonl")).read_text().splitlines()]
            self.assertEqual(0, rows[0]["offset"])
            self.assertEqual(len(raw), sum(r["length"] for r in rows))
            self.assertIn("+00:00", rows[0]["utc"])
            self.assertGreaterEqual(rows[0]["monotonic_ns"], record["started_monotonic_ns"])
            self.assertEqual(0, state["trailing_bytes"])

    def test_reset_pair_shares_pulse_window_and_keeps_reading(self):
        self.backend.observe_reads = True
        args = ["--gateway", "FAKE_GW", "--client", "FAKE_CLIENT",
                "--reset", "gateway@1", "--reset", "client@1"]
        self.assertEqual(0, self.run_capture(args, seconds=2))
        record = self.record()
        pulses = record["reset_pulses"]
        self.assertEqual(["gateway", "client"], [pulse["role"] for pulse in pulses])
        for pulse, port in zip(pulses, ("FAKE_GW", "FAKE_CLIENT")):
            changes = [(line, value, ns) for name, line, value, ns in self.backend.modem_changes if name == port]
            self.assertEqual([("dtr", False), ("rts", True), ("rts", False)],
                             [(line, value) for line, value, _ in changes])
            asserted, released = changes[1][2], changes[2][2]
            self.assertLessEqual(record["started_monotonic_ns"] + 1_000_000_000, asserted)
            self.assertGreaterEqual(released - asserted, 100_000_000)
            self.assertLess(released, record["measurement_stop_monotonic_ns"])
            self.assertEqual(1, pulse["scheduled_seconds"])
            self.assertEqual("rts_en_pulse", pulse["method"])
            self.assertLessEqual(asserted, pulse["started_monotonic_ns"])
            self.assertLessEqual(pulse["started_monotonic_ns"] + 100_000_000, released)
            self.assertLessEqual(released, pulse["ended_monotonic_ns"])
            self.assertTrue(any(name == port and asserted < ns < released for name, ns in self.backend.read_times))
            self.assertEqual(self.backend.data, (self.out / f"{pulse['role']}.log").read_bytes())
        last_start = max(pulse["started_monotonic_ns"] for pulse in pulses)
        first_end = min(pulse["ended_monotonic_ns"] for pulse in pulses)
        self.assertGreaterEqual(first_end - last_start, 100_000_000)

    def test_reset_releases_first_port_if_second_assertion_fails(self):
        self.backend.observe_reads = True
        self.backend.fail_reset = "FAKE_CLIENT"
        args = ["--gateway", "FAKE_GW", "--client", "FAKE_CLIENT",
                "--reset", "gateway@1", "--reset", "client@1"]
        self.assertEqual(1, self.run_capture(args, seconds=2))
        self.assertTrue(all(not port.rts for port in self.backend.opened))
        record = self.record()
        self.assertEqual("ERROR", record["state"])
        self.assertIn("Simulated RTS assertion failure", " ".join(record["errors"]))

    def test_reset_argument_errors_happen_before_open(self):
        for options, message in (
            (["--reset", "gateway"], "ROLE@SECONDS"),
            (["--reset", "gateway@1.5"], "integer"),
            (["--reset", "board@1"], "Unknown reset role"),
            (["--reset", "client@0"], "between 1 and 2"),
            (["--reset", "client@3"], "between 1 and 2"),
            (["--reset", "client@1", "--reset", "client@2"], "Duplicate reset role"),
            (["--reset", "client@1", "--no-status"], "cannot be used with --no-status"),
        ):
            with self.subTest(options=options):
                stderr = io.StringIO()
                with self.assertRaises(SystemExit) as result:
                    self.run_capture(["--gateway", "FAKE_GW", "--client", "FAKE_CLIENT"] + options,
                                     seconds=3, stderr=stderr)
                self.assertEqual(2, result.exception.code)
                self.assertIn(message, stderr.getvalue())
                self.assertFalse(self.out.exists())
                self.assertEqual([], self.backend.opened)

    def test_final_health_lines_do_not_disturb_the_scorer(self):
        fixture = Path(__file__).parent / "fixtures" / "bench" / "host-adaptive"
        run = self.directory / fixture.name
        shutil.copytree(fixture, run)
        record = json.loads((run / "capture.json").read_text(encoding="utf-8"))
        started = record.setdefault("started_monotonic_ns", 0) + 600_000_000_000
        record["reset_pulses"] = [{"role": "gateway", "scheduled_seconds": 600, "method": "rts_en_pulse",
                                   "started_monotonic_ns": started, "ended_monotonic_ns": started + 100_000_000}]
        for role, state in record["streams"].items():
            side = "gateway" if role == "gateway" else "client"
            raw = (run / state["raw_file"]).read_bytes() + DELIVERY_LINE.replace("SIDE", side).encode()
            raw += b"" if side == "gateway" else QUEUE_LINE.encode()
            (run / state["raw_file"]).write_bytes(raw)
            state.update(bytes=len(raw), sha256=hashlib.sha256(raw).hexdigest())
        (run / "capture.json").write_text(json.dumps(record), encoding="utf-8")
        joined = self.directory / "frames.csv"
        with contextlib.redirect_stderr(io.StringIO()):
            self.assertEqual(0, capture_join.main([str(run), "--out", str(joined)]))
        _, results = bench_acceptance.evaluate(run, joined, run / "timing.csv")
        status = {result.name: result.status for result in results}
        self.assertNotIn("FAIL", status.values())
        for name in ("capture_join", "log_privacy", "application_delivery", "serial_schedule"):
            self.assertEqual("PASS", status[name])

    def test_single_board_passive_sends_no_bytes(self):
        self.assertEqual(0, self.run_capture(["--board", "FAKE_BOARD", "--no-status"]))
        self.assertEqual({"board"}, set(self.record()["streams"]))
        self.assertEqual([], self.backend.opened[0].writes)

    def test_gateway_and_eight_clients_keep_independent_streams(self):
        args = ["--gateway", "COM10", "--no-status"]
        for index in range(8):
            args += ["--client", f"COM{index + 11}"]
        self.assertEqual(0, self.run_capture(args))
        streams = self.record()["streams"]
        self.assertEqual("COM11", streams["client"]["port"])
        self.assertEqual("COM18", streams["client-8"]["port"])
        self.assertEqual(9, len(streams))
        for state in streams.values():
            self.assertEqual(self.backend.data, (self.out / state["raw_file"]).read_bytes())
        self.assertTrue(all(not port.writes for port in self.backend.opened))

    def test_group_rejects_duplicate_clients_and_more_than_eight(self):
        base = ["--gateway", "COM10"]
        with self.assertRaises(SystemExit) as duplicate:
            self.run_capture(base + ["--client", "COM11", "--client", "com11"])
        self.assertEqual(2, duplicate.exception.code)
        with self.assertRaises(SystemExit) as overflow:
            self.run_capture(base + [item for n in range(9) for item in ("--client", f"COM{n + 11}")])
        self.assertEqual(2, overflow.exception.code)
        self.assertEqual([], self.backend.opened)

    def test_interrupt_is_incomplete_exit130(self):
        self.interrupt = True
        self.assertEqual(130, self.run_capture())
        self.assertEqual("INTERRUPTED", self.record()["state"])
        self.assertEqual([b"status\n"], self.backend.opened[0].writes)

    def test_missing_port_stops_pair_with_error(self):
        self.assertEqual(1, self.run_capture(["--gateway", "FAKE_GW", "--client", "MISSING_CLIENT"]))
        self.assertEqual("ERROR", self.record()["state"])
        self.assertIn("Simulated missing port", " ".join(self.record()["errors"]))

    def test_disconnect_preserves_partial_bytes_and_error(self):
        self.backend.disconnect = True
        self.assertEqual(1, self.run_capture())
        self.assertEqual("ERROR", self.record()["state"])
        self.assertEqual(self.backend.data, (self.out / "board.log").read_bytes())
        self.assertIn("Simulated disconnect", " ".join(self.record()["errors"]))

    def test_a_board_without_power_does_not_end_the_capture_of_the_others(self):
        self.backend.data = b"event=A\nevent=V8_SLOT,sess"
        self.backend.data_after = b"event=BOOT\n"
        self.backend.unplug, self.backend.absent_opens = "FAKE_CLIENT", 3
        self.assertEqual(0, self.run_capture(["--gateway", "FAKE_GW", "--client", "FAKE_CLIENT"]))
        record = self.record()
        self.assertEqual("COMPLETE", record["state"])
        self.assertEqual(self.backend.data, (self.out / "gateway.log").read_bytes())
        raw = (self.out / "client.log").read_bytes()
        self.assertEqual(b"event=A\nevent=V8_SLOT,sess,capture=cut\nevent=BOOT\n", raw)
        self.assertEqual(["event=A", "event=BOOT"], capture_join.log_lines((self.out / "client.log").read_bytes())[0])
        client = record["streams"]["client"]
        self.assertEqual(hashlib.sha256(raw).hexdigest(), client["sha256"])
        [gap] = client["gaps"]
        self.assertIn("Simulated unplugged board", gap["reason"])
        self.assertGreaterEqual(gap["reopened_monotonic_ns"], gap["closed_monotonic_ns"])
        self.assertEqual([], record["streams"]["gateway"]["gaps"])
        self.assertIn("client: port_closed_during_capture", record["quality_flags"])  # The scorer refuses it.
        self.assertEqual([b"status\n", b"health\n", b"status\n"],
                         [data for port in self.backend.opened if port.port == "FAKE_CLIENT" for data in port.writes])

    def test_long_partial_line_is_streamed_with_4096_byte_reads(self):
        self.backend.data = b"first\n" + bytes([255]) + b"x" * 12000
        self.assertEqual(0, self.run_capture(["--board", "FAKE_BOARD", "--no-status"]))
        state = self.record()["streams"]["board"]
        self.assertEqual(self.backend.data, (self.out / "board.log").read_bytes())
        self.assertEqual(12001, state["trailing_bytes"])
        self.assertEqual(1, state["newlines"])
        self.assertEqual({4096}, set(self.backend.read_sizes))
        self.assertIn("board: partial_final_line", self.record()["quality_flags"])
        rows = [json.loads(l) for l in (self.out / "board.chunks.jsonl").read_text().splitlines()]
        offset = 0
        for row in rows:
            self.assertEqual(offset, row["offset"])
            offset += row["length"]
        self.assertEqual(len(self.backend.data), offset)

    def test_distinct_port_check_understands_win32_alias(self):
        with self.assertRaises(SystemExit) as result:
            self.run_capture(["--gateway", "COM4", "--client", "\\\\.\\com4"])
        self.assertEqual(2, result.exception.code)
        self.assertEqual([], self.backend.opened)

    def test_existing_directory_is_not_overwritten(self):
        self.out.mkdir()
        marker = self.out / "marker"
        marker.write_text("preserve")
        self.assertEqual(1, self.run_capture())
        self.assertEqual("preserve", marker.read_text())
        self.assertEqual([], self.backend.opened)

    def test_operator_metadata_is_bounded_and_validated(self):
        meta = self.directory / "metadata.json"
        meta.write_text("[]")
        with self.assertRaises(SystemExit):
            self.run_capture(["--board", "FAKE_BOARD", "--metadata", str(meta)])
        meta.write_bytes(b" " * 65537)
        with self.assertRaises(SystemExit):
            self.run_capture(["--board", "FAKE_BOARD", "--metadata", str(meta)])
        self.assertEqual([], self.backend.opened)
        meta.write_text('{"fixture":"synthetic"}')
        self.assertEqual(0, self.run_capture(["--board", "FAKE_BOARD", "--metadata", str(meta)]))
        self.assertEqual({"fixture": "synthetic"}, self.record()["operator_metadata"])

    def test_short_status_write_is_error(self):
        self.backend.short_write = True
        self.assertEqual(1, self.run_capture())
        self.assertIn("Short status command write", " ".join(self.record()["errors"]))

    def test_initial_metadata_failure_never_opens_ports(self):
        with patch.object(Path, "write_text", side_effect=OSError("Simulated disk error")):
            self.assertEqual(1, self.run_capture())
        self.assertEqual([], self.backend.opened)

    def test_unjoined_reader_is_incomplete_not_success(self):
        self.backend.block = True
        with patch.object(capture, "JOIN_SECONDS", 0):
            self.assertEqual(1, self.run_capture(["--board", "FAKE_BOARD", "--no-status"]))
        self.assertEqual("ERROR", self.record()["state"])
        self.assertEqual(["board"], self.record()["unjoined_workers"])
        self.assertIn("Unjoined writers: hashes/lengths are not finalized", self.record()["quality_flags"])
        self.backend.release.set()

    def test_final_metadata_failure_leaves_running_marker(self):
        original = os.replace
        calls = 0

        def replace(path, target):
            nonlocal calls
            calls += 1
            if calls == 2:
                raise OSError("Simulated final metadata failure")
            return original(path, target)
        with patch.object(os, "replace", replace):
            self.assertEqual(1, self.run_capture())
        self.assertEqual("RUNNING", self.record()["state"])


if __name__ == "__main__":
    unittest.main()
