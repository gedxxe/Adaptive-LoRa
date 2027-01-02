# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
from collections import Counter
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

from bench_acceptance import (LINK_LOST_BEACONS, TX_COLUMNS, age_check, airtime_checks, beacon_airtime_matches, check, config_check, evaluate, gateway_frames,
                              instruments, known_repeats, last_beacon_us, main, peak_airtime, physical_airtime_evidence, reliability_checks,
                              privacy, probe_checks, revisit_check, slot_checks, span_airtime_checks, span_delivery_checks,
                              span_launch_windows, span_schedule_check, span_spacing, static_results, tx_events)
from capture_join import fields, main as join_main
import model_span_frame as span
from regional_profiles import NO_DUTY_LIMIT, PROFILES

FIXTURES = Path(__file__).parent / "fixtures" / "bench"


class AcceptanceTests(unittest.TestCase):
    def test_static_plan_hash_slots_hold_and_both_airtime_accounts(self):
        configuration = ("event=SCHEDULE_CONFIG,scheduler=static_tdma,registered_count=1,period_us=7500000,"
                         "plan_hash=0123456789ab,cycle_frames=2,sync_stride=2,hold_us=15000000,"
                         "guard_us=180000,repeats=1,payload_ceiling_bytes=32,queue_records=1")
        sync = ("event=V11_BEACON_TX,result=sent,session=8,frame_id=1,airtime_us=615424,ceiling=32,"
                "entries=0,slots=0,ack_back=0,ack_slots=0,open_acks=0,echoes=0,rescue_every=0,rescue_choices=0")
        tx = ("event=V11_DATA_TX,result=started,source_id=2,node_id=2,boot_id=3,frame_id=2,sequence=0,"
              "uptime_us=7600000,toa_us=60000,sf=7,schedule_version=8,bw_khz=125,code=0")
        logs = {"gateway": [fields(row) for row in (
                    configuration, sync,
                    "event=APP_PAYLOAD,source_id=2,boot_id=3,frame_id=2,bytes=32",
                    "event=V11_DATA_RX,result=accepted,session=8,frame_id=2,slot=0,source_id=2,client_boot=3,sf=7,fresh=1",
                    "event=AIRTIME,window_limit_us=36000000,window_used_us=615424")],
                "client": [fields(row) for row in (
                    configuration, "event=V11_BEACON_RX,result=accepted,boot_id=8,frame_id=1,uptime_us=300000", tx,
                    "event=AIRTIME,window_limit_us=18000000,window_used_us=60000")]}
        with tempfile.TemporaryDirectory() as directory:
            plan = Path(directory, "plan.h")
            plan.write_text("""inline constexpr char kHash[] = "0123456789ab";
inline constexpr uint8_t kCeiling = 32;
inline constexpr uint32_t kSyncStride = 2;
inline constexpr uint32_t kGuardUs = 180000;
inline constexpr uint64_t kHoldUs = 15000000ULL;
inline constexpr uint8_t kAttemptLimit = 2;
inline constexpr uint8_t kQueueRecords = 1;
inline constexpr uint64_t kWindowUs = 3600000000ULL;
inline constexpr uint64_t kGatewayLimitUs = 36000000ULL;
inline constexpr uint64_t kClientLimitUs = 18000000ULL;
inline constexpr Client kClients[] = {
    {2, 60000, 7},
};
inline constexpr Slot kSlots[] = {
    {0, 13000},
};
inline constexpr uint16_t kFrameStarts[] = {
    0, 0, 1,
};
""", encoding="ascii")
            meta = {"rf_profile": "ID_920_923", "evidence": "HOST"}

            def score():
                return {row.name: row.status for row in static_results(logs, [], [2], meta, None, None, plan)}

            results = score()
            for key in ("application_delivery", "plan_hash", "plan_slots", "sync_hold", "one_data_per_frame",
                        "accounted_airtime", "sync_only"):
                self.assertEqual(results[key], "PASS", key)
            self.assertEqual(results["serial_schedule"], "not applicable")
            self.assertEqual(results["acknowledgment"], "not applicable")
            logs["client"][0]["plan_hash"] = "fedcba987654"
            logs["client"][2]["uptime_us"] = "15500000"
            logs["client"][2]["sf"] = "8"
            logs["client"].append(dict(fields(tx), uptime_us="15800000"))
            logs["client"][3]["window_used_us"] = "18000001"
            results = score()
            for key in ("plan_hash", "plan_slots", "sync_hold", "one_data_per_frame", "accounted_airtime"):
                self.assertEqual(results[key], "FAIL", key)

    def test_wire9_span_timing_checks_repeats_open_counts_and_spacing(self):
        body = span.SpanBeacon(32, (((0, 9, 1),), ()))
        air = span.beacon_us(1, 2, repeats=1)
        lines = [f"event=V9_BEACON_TX,result=sent,session=1,frame_id=4,entries=1,slots=2,frames=2,"
                 f"ceiling=32,ack_back=0,ack_slots=0,open_acks=0,echoes=0,airtime_us={air}"]
        for offset, (_, _, count) in enumerate(span.span_calendar(body)):
            lines += [f"event=V9_SLOT,result=unanswered,session=1,beacon_frame=4,frame_id={4 + offset},"
                      f"slot={offset},source_id=2,sf=9,spare=0",
                      f"event=V9_OPEN,session=1,beacon_frame=4,frame_id={4 + offset},slots={count},authenticated=0"]
        self.assertGreater(span_spacing(air, (3_600_000_000, 36_000_000)), 2)
        lines += [lines[0].replace("frame_id=4", "frame_id=6")]

        def score(raw, rules=(None, None)):
            logs = {"gateway": [fields(line) for line in raw], "client": []}
            return span_schedule_check(logs, tx_events(logs, wire=9), [2], rules)

        self.assertEqual("PASS", score(lines).status)
        self.assertIn("Beacon spacing", score(lines, ((3_600_000_000, 36_000_000), None)).detail)
        wrong_air = [lines[0].replace(f"airtime_us={air}", "airtime_us=1"), *lines[1:]]
        self.assertIn("Beacon dimensions or airtime", score(wrong_air).detail)
        wrong_open = [*lines[:2], lines[2].replace("slots=", "slots=1"), *lines[3:]]
        self.assertIn("open slot timing or identity", score(wrong_open).detail)

        logs = {"gateway": [fields(line) for line in lines], "client": []}
        transmissions = tx_events(logs, wire=9)
        windows = {}
        span_schedule_check(logs, transmissions, [2], (None, None), windows)
        first = 10_000_000
        starts = [(row, first + i * 2 * span.FRAME_US) for i, row in enumerate(transmissions["gateway"])]
        data = {"event": "V9_DATA_TX", "session": "1", "frame_id": "5", "sequence": "1"}
        edge = first + span.FRAME_US + span.frame.VERIFY_US + span.CLOCK_GUARD_US // 2
        self.assertEqual("PASS", span_launch_windows([*starts, (data, edge)], windows).status)
        self.assertEqual("FAIL", span_launch_windows([*starts, (data, edge - 40_000)], windows).status)

    def test_span_schedule_scores_list_airtime_and_the_rescue_frame(self):
        for wire, frame, every in ((10, 7, 7), (11, 9, 3), (11, 8, 1)):
            with self.subTest(wire=wire, every=every):
                self.check_list_and_rescue(wire, frame, every)

    def check_list_and_rescue(self, wire, frame, every):
        event = f"V{wire}_"
        rescue_rule = f",rescue_every={every}" if wire == 11 else ""
        anchor = str(frame)
        later = frame + 70 - (frame + 70) % every
        size = span.list_beacon_bytes(1, 2, cycle=2, clients=2, wire=wire)
        air = span.airtime_us(size, span.Phy(sf=span.BEACON_SF))
        ceiling = 32
        first = air + span.frame.VERIFY_US
        reserved = span.RESERVED * span.reserved_us(ceiling)
        open_us = span.slot_us(ceiling, span.OPEN_SF)
        first_open = 1 + (span.OPEN_END_US - first - span.slot_us(ceiling, 9, offset=0) - reserved) // open_us
        next_open = 2 + (span.OPEN_END_US - span.frame.VERIFY_US - reserved) // open_us
        logs = {"gateway": [fields(line) for line in (
            f"event={event}BEACON_TX,result=sent,session=1,frame_id={frame}{rescue_rule},entries=0,slots=1,frames=2,"
            f"ceiling={ceiling},ack_back=0,ack_slots=0,open_acks=0,echoes=0,airtime_us={air}",
            f"event={event}SLOT,result=unanswered,session=1,beacon_frame={frame},frame_id={frame},slot=0,source_id=2,sf=9,spare=0",
            f"event={event}OPEN,session=1,beacon_frame={frame},frame_id={frame},slots={first_open},authenticated=0",
            f"event={event}OPEN,session=1,beacon_frame={frame},frame_id={frame + 1},slots={next_open - (every == 1)},authenticated=0",
        )], "client": []}
        rescue = dict(event=event + "DATA_TX", result="started", source_id="2", node_id="2", session="1",
                      frame_id=anchor, sequence="246", schedule_version=str(wire - 3), bw_khz="125", code="0",
                      sf="10", toa_us=str(span.data_us(ceiling, 10)))
        logs["client"].append(rescue)
        windows = {}
        tx = tx_events(logs, wire=wire)
        self.assertEqual("PASS", span_schedule_check(logs, tx, [2, 3], (None, None), windows,
                                                     wire=wire, adaptive=True).status)
        self.assertEqual((anchor, first, span.frame.LAUNCH_US + 1500), windows["1", anchor, "0"])
        self.assertNotIn(("1", anchor, "247"), windows)
        logs["gateway"].append(fields(f"event={event}DATA_RX,result=accepted,session=1,beacon_frame={frame},"
                                      f"frame_id={later},slot=246,source_id=2,client_boot=5,sf=10"))
        self.assertEqual("PASS", span_schedule_check(logs, tx, [2, 3], (None, None), windows,
                                                     wire=wire, adaptive=True).status)
        self.assertEqual((anchor, (later - frame) * span.FRAME_US + span.OPEN_END_US - reserved,
                          span.frame.LAUNCH_US + reserved - span.frame.slot_us(ceiling, 10)),
                         windows["1", str(later), "246"])
        rescue["sequence"] = "247"
        tx = tx_events(logs, wire=wire)
        score = span_schedule_check(logs, tx, [2, 3], (None, None), wire=wire, adaptive=True)
        self.assertIn("DATA airtime or slot SF", score.detail)

    def test_turn_list_can_name_more_members_than_it_serves_in_one_span(self):
        for wire in (10, 11):
            with self.subTest(wire=wire):
                size = span.list_beacon_bytes(64, 2, clients=64, wire=wire)
                air = span.airtime_us(size, span.Phy(sf=span.BEACON_SF))
                self.assertTrue(beacon_airtime_matches(wire, 64, air, 0, 8, 2, 0, 0, 0, 0))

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

    def test_mixed_wire_capture_reports_the_reason_without_a_joined_csv(self):
        self.fixtures()
        for name, wire in (("gateway", 11), ("client", 10)):
            path = self.run / f"{name}.log"
            raw = f"event=V{wire}_BEACON_TX,result=sent\n".encode("ascii")
            path.write_bytes(raw)
            self.manifest["streams"][name].update(bytes=len(raw), sha256=hashlib.sha256(raw).hexdigest())
        (self.run / "capture.json").write_text(json.dumps(self.manifest), encoding="utf-8")
        missing = self.run / "missing.csv"
        error = io.StringIO()
        with contextlib.redirect_stderr(error), self.assertRaises(SystemExit) as rejected:
            join_main([str(self.run), "--out", str(missing)])
        self.assertEqual(1, rejected.exception.code)
        self.assertIn("capture contains more than one wire version", error.getvalue())
        output = io.StringIO()
        with contextlib.redirect_stdout(output):
            self.assertEqual(2, main([str(self.run), str(missing)]))
        self.assertIn("capture contains more than one wire version", output.getvalue())

    def test_production_fixtures_of_both_modes_and_of_a_reset_pass(self):
        for scenario in ("host-rotation", "host-adaptive", "host-reset", "host-repeat"):
            with self.subTest(scenario=scenario):
                results = self.fixtures(scenario)(refresh_hashes=False)
                self.assertNotIn("FAIL", results.values())
                self.assertEqual("PASS", results["tx_slots"])
                self.assertEqual("PASS", results["group_revisit"])
                self.assertEqual("NOT MEASURED", results["current_supply"])
                if scenario == "host-reset":
                    self.assertEqual("PASS", results["client_reset_recovery"])
                    self.assertEqual("PASS", results["gateway_reset_recovery"])

    def test_running_checkpoint_scores_only_the_same_prefix_as_the_join(self):
        self.fixtures("host-adaptive")
        started = 1_000_000_000
        self.manifest.update(state="RUNNING", started_monotonic_ns=started, requested_seconds=3600,
                             checkpoint_monotonic_ns=started + 60_000_000_000)
        # A complete line after the checkpoint would introduce a second wire version.
        for log in self.run.glob("*.log"):
            with log.open("ab") as output:
                output.write(b"event=V8_DATA_TX,result=sent\npartial")
        self.score_incomplete(60)

    def journal_v11_reset(self, *, first_post_boot_ack_frame=None, extra_boot=False,
                          buffered_old_data=False, drop_feedback_beacons=False):
        self.fixtures("host-v11-reset")
        if first_post_boot_ack_frame is not None:
            def drop(log):
                before, seen, after = log.partition("event=BOOT,")
                return before + seen + "".join(line for line in after.splitlines(keepends=True)
                                               if "event=V11_ACK," not in line
                                               or int(fields(line)["frame_id"]) >= first_post_boot_ack_frame)

            self.modify("client.log", drop)
        if drop_feedback_beacons:
            def drop_feedback(log):
                before, seen, after = log.partition("event=BOOT,")
                return before + seen + "".join(line for line in after.splitlines(keepends=True)
                                               if "event=V11_BEACON_RX," not in line
                                               or int(fields(line)["frame_id"]) <= 32)

            self.modify("client.log", drop_feedback)
        if extra_boot:
            self.modify("client.log", lambda log: re.sub(r"^.*event=BOOT,.*\n", r"\g<0>\g<0>", log, flags=re.M))
        self.modify("gateway.log", lambda log: re.sub(r"^.*event=BOOT,", r"serial fragment,capture=cut\n\g<0>",
                                                     log, flags=re.M))
        second = 1_000_000_000
        start, pulse = 700 * second, 1300 * second
        self.manifest.update(started_monotonic_ns=start, requested_seconds=3000,
                             reset_pulses=[dict(role=name, scheduled_seconds=600,
                                                started_monotonic_ns=pulse - 100_000_000,
                                                ended_monotonic_ns=pulse)
                                           for name in ("gateway", "client")])
        for name, info in self.manifest["streams"].items():
            filename = f"{name}.chunks.jsonl"
            data = (self.run / info["raw_file"]).read_bytes()
            info.update(chunk_file=filename, bytes=len(data), sha256=hashlib.sha256(data).hexdigest())
            stamp, offset, boot, buffered = start, 0, 0, 0
            with (self.run / filename).open("w", encoding="utf-8") as journal:
                for raw in data.splitlines(keepends=True):
                    previous = stamp
                    row = fields(raw.decode())
                    if row.get("event") == "BOOT":
                        boot = pulse + 100_000_000
                    if "uptime_us" in row:
                        stamp = max(stamp, boot + 1000 * int(row["uptime_us"]))
                    if (buffered_old_data and name == "client" and not boot
                            and row.get("event") == "V11_DATA_TX" and row["frame_id"] == "156"):
                        buffered = len(raw)
                        continue
                    if buffered:
                        length = buffered + len(raw)
                        journal.write(json.dumps(dict(offset=offset, length=length, monotonic_ns=stamp)) + "\n")
                        offset += length
                        buffered = 0
                        continue
                    middle = len(raw) // 2
                    for length, at in ((middle, previous), (len(raw) - middle, stamp)):
                        journal.write(json.dumps(dict(offset=offset, length=length, monotonic_ns=at)) + "\n")
                        offset += length

    def v11_reset_score(self, *, incomplete=False):
        (self.run / "capture.json").write_text(json.dumps(self.manifest), encoding="utf-8")
        self.joined.unlink(missing_ok=True)
        options = ["--allow-incomplete"] if incomplete else []
        self.assertEqual(0, join_main([str(self.run), "--out", str(self.joined), *options]))
        _, results = evaluate(self.run, self.joined, allow_incomplete=incomplete)
        return {result.name: result for result in results}

    def test_v11_scheduled_both_reset_uses_shared_receipt_times(self):
        self.journal_v11_reset()
        results = self.v11_reset_score()
        for role in ("gateway", "client"):
            with self.subTest(role=role):
                result = results[f"{role}_reset_recovery"]
                self.assertEqual("PASS", result.status, result.detail)
                self.assertIn("BOOT 0.1 s", result.detail)
                self.assertIn("first confirmed", result.detail)
                self.assertIn("receipt variation", result.detail)
        self.assertIn("Beacon TX", results["gateway_reset_recovery"].detail)
        self.assertIn("Beacon RX", results["gateway_reset_recovery"].detail)
        self.assertIn("DATA TX", results["client_reset_recovery"].detail)
        self.assertIn("profile hold 311 s", results["client_reset_recovery"].detail)

    def test_v11_checkpoint_keeps_reset_recovery_evidence(self):
        self.journal_v11_reset()
        self.manifest.update(state="RUNNING", checkpoint_monotonic_ns=3600 * 1_000_000_000)
        results = self.v11_reset_score(incomplete=True)
        for role in ("gateway", "client"):
            result = results[f"{role}_reset_recovery"]
            self.assertEqual("PASS", result.status, result.detail)

    def test_v11_checkpoint_before_feedback_is_unmeasured(self):
        self.journal_v11_reset()
        cutoff = 1301 * 1_000_000_000
        self.manifest.update(state="RUNNING", checkpoint_monotonic_ns=cutoff)
        for info in self.manifest["streams"].values():
            journal = (self.run / info["chunk_file"]).read_text(encoding="utf-8")
            info["bytes"] = sum(chunk["length"] for chunk in map(json.loads, journal.splitlines())
                                if chunk["monotonic_ns"] <= cutoff)
        results = self.v11_reset_score(incomplete=True)
        for role in ("gateway", "client"):
            result = results[f"{role}_reset_recovery"]
            self.assertEqual("NOT MEASURED", result.status, result.detail)
            self.assertIn("BOOT 0.1 s", result.detail)

    def test_v11_reception_without_matched_ack_exhausts_slot_limit(self):
        self.journal_v11_reset(first_post_boot_ack_frame=10_000)
        results = self.v11_reset_score()
        for role in ("gateway", "client"):
            result = results[f"{role}_reset_recovery"]
            self.assertEqual("FAIL", result.status, result.detail)
            self.assertIn("no confirmation in the first 8", result.detail)

    def test_v11_client_data_milestone_uses_rows_after_boot(self):
        self.journal_v11_reset(buffered_old_data=True)
        result = self.v11_reset_score()["client_reset_recovery"]
        self.assertEqual("PASS", result.status, result.detail)
        self.assertIn("DATA TX 369 s", result.detail)

    def test_v11_missing_feedback_beacons_after_eighth_slot_fail_complete_capture(self):
        self.journal_v11_reset(first_post_boot_ack_frame=10_000, drop_feedback_beacons=True)
        result = self.v11_reset_score()["gateway_reset_recovery"]
        self.assertEqual("FAIL", result.status, result.detail)
        self.assertIn("no confirmation in the first 8", result.detail)

    def test_v11_eighth_opportunity_passes(self):
        self.journal_v11_reset(first_post_boot_ack_frame=60)
        result = self.v11_reset_score()["gateway_reset_recovery"]
        self.assertEqual("PASS", result.status, result.detail)
        self.assertIn("opportunity 8/8", result.detail)

    def test_v11_ninth_opportunity_fails(self):
        self.journal_v11_reset(first_post_boot_ack_frame=63)
        result = self.v11_reset_score()["gateway_reset_recovery"]
        self.assertEqual("FAIL", result.status, result.detail)
        self.assertIn("opportunity 9/8", result.detail)

    def test_v11_extra_boot_fails_even_when_delivery_recovers(self):
        self.journal_v11_reset(extra_boot=True)
        result = self.v11_reset_score()["client_reset_recovery"]
        self.assertEqual("FAIL", result.status)
        self.assertIn("2 BOOT lines after pulse", result.detail)

    def test_killed_legacy_capture_recovers_complete_lines_and_ignores_a_torn_journal_row(self):
        self.fixtures("host-adaptive")
        started = 1_000_000_000
        self.manifest.update(state="RUNNING", started_monotonic_ns=started, requested_seconds=3600)
        for name, info in self.manifest["streams"].items():
            raw = self.run / info["raw_file"]
            journal = self.run / f"{name}.chunks.jsonl"
            info.update(bytes=0, sha256=None, chunk_file=journal.name)
            journal.write_text(json.dumps(dict(offset=0, length=raw.stat().st_size,
                                               monotonic_ns=started + 90_000_000_000)) + "\n{\"offset\":")
            with raw.open("ab") as output:
                output.write(b"event=V8_DATA_TX,result=sen")
        self.score_incomplete(90)

    def test_interrupted_capture_scores_finalized_prefix(self):
        self.fixtures("host-adaptive")
        started = 1_000_000_000
        self.manifest.update(state="INTERRUPTED", started_monotonic_ns=started, requested_seconds=3600,
                             measurement_stop_monotonic_ns=started + 24_000_000_000)
        self.score_incomplete(24)

    def score_incomplete(self, seconds):
        (self.run / "capture.json").write_text(json.dumps(self.manifest), encoding="utf-8")
        with contextlib.redirect_stderr(io.StringIO()):
            self.assertEqual(0, join_main([str(self.run), "--allow-incomplete", "--out", str(self.joined)]))
        with contextlib.redirect_stdout(io.StringIO()) as out:
            self.assertEqual(2, main([str(self.run), str(self.joined)]))
            self.assertIn("Invalid or incomplete evidence", out.getvalue())
        with contextlib.redirect_stdout(io.StringIO()) as out:
            self.assertEqual(1, main([str(self.run), str(self.joined), "--allow-incomplete"]))
        self.assertRegex(out.getvalue(), r"(?m)^PASS\s+capture_join\s+")
        self.assertTrue(out.getvalue().endswith(f"INCOMPLETE capture: scored {seconds} s of 3600 s\n"))

    def test_the_first_span_after_a_gateway_reset_only_listens(self):
        # From its second session on, an Adaptive Gateway listens for the old frame grid and logs no slot of its first span.
        evaluate_run = self.fixtures("host-v11-reset")
        score = evaluate_run(use_timing=False, refresh_hashes=False)
        self.assertNotIn("FAIL", score.values())
        self.assertEqual("PASS", score["serial_schedule"])
        path = self.run / "gateway.log"
        lines = path.read_text(encoding="utf-8").splitlines(keepends=True)
        begun = next(i for i, line in enumerate(lines) if "V11_SESSION,result=started" in line)
        first, second, third = [i for i, line in enumerate(lines)
                                if i > begun and "V11_BEACON_TX,result=sent" in line][:3]
        self.assertEqual(first + 1, second)  # The span that listens.
        beacon = fields(lines[first])
        closed = ("event=V11_OPEN,session={0},beacon_frame={1},frame_id={1},slots=8,authenticated=0,accepted=0,"
                  "acknowledgeable=0\n").format(beacon["session"], beacon["frame_id"])
        # A first span with a part of its lines, and a later span without its last line, stay errors.
        last = max(i for i in range(second, third) if "V11_OPEN" in lines[i])
        for damaged in (lines[:second] + [closed] + lines[second:], lines[:last] + lines[last + 1:]):
            path.write_text("".join(damaged), encoding="utf-8", newline="")
            self.assertEqual("FAIL", evaluate_run(use_timing=False)["serial_schedule"])

    def test_a_capture_opened_after_the_session_line_still_finds_the_listening_span(self):
        # The port opened between the V11_SESSION line and the first Beacon: a link status with frame 0 shows it (ERR-315).
        evaluate_run = self.fixtures("host-v11-reset")
        path = self.run / "gateway.log"
        lines = path.read_text(encoding="utf-8").splitlines(keepends=True)
        begun = next(i for i, line in enumerate(lines) if "V11_SESSION,result=started" in line)
        status = max(i for i in range(begun) if "V11_LINK_STATUS" in lines[i])
        self.assertIn(",frame=0,", lines[status])
        port_late = lines[:status] + lines[status + 1:begun] + lines[begun + 1:]  # Neither line in the capture.
        session_line_only = lines[:begun] + lines[begun + 1:]
        for log, expected in ((port_late, "FAIL"), (session_line_only, "PASS")):
            path.write_text("".join(log), encoding="utf-8", newline="")
            self.assertEqual(expected, evaluate_run(use_timing=False)["serial_schedule"])

    def test_a_missing_beacon_line_in_the_middle_fails_the_schedule(self):
        evaluate_run = self.fixtures("host-v11-reset")
        path = self.run / "gateway.log"
        lines = path.read_text(encoding="utf-8").splitlines(keepends=True)
        sent = [i for i, line in enumerate(lines) if "V11_BEACON_TX,result=sent" in line]
        for place in (sent[1], sent[len(sent) // 2], sent[-2]):
            path.write_text("".join(lines[:place] + lines[place + 1:]), encoding="utf-8", newline="")
            self.assertEqual("FAIL", evaluate_run(use_timing=False)["serial_schedule"], place)

    def test_a_repeat_counts_only_after_an_earlier_delivery(self):
        evaluate_run = self.fixtures("host-repeat")
        original = (self.run / "gateway.log").read_text(encoding="utf-8")
        self.assertEqual(2, original.count(",result=record_duplicate\n"))
        self.assertEqual("PASS", evaluate_run()["application_delivery"])
        app = re.compile(r"^event=APP_PAYLOAD,.*\n", re.M)
        deliveries = {re.search(r"frame_id=(\d+)", line)[1]: line for line in app.findall(original)}
        cases = {}
        # The application never got the record of frame 3, which frame 5 repeats, nor that of frame 7, repeated in 9.
        cases["lost Beacon"] = original.replace(deliveries["3"], "")
        cases["reset"] = original.replace(deliveries["7"], "")
        # The application got the repeat too.
        boot = re.search(r"event=V8_DATA_RX,.*boot_id=(\d+),frame_id=5,.*record_duplicate", original)[1]
        again = re.sub(r"boot_id=\d+,frame_id=\d+", f"boot_id={boot},frame_id=5", deliveries["3"])
        row = next(line for line in original.splitlines(True) if "event=V8_DATA_RX," in line and "frame_id=5," in line)
        cases["second delivery"] = original.replace(row, again + row)
        client = (self.run / "client.log").read_text(encoding="utf-8")
        for name, log in cases.items():
            (self.run / "gateway.log").write_text(log, encoding="utf-8")
            self.assertEqual("FAIL", evaluate_run()["application_delivery"], name)
        (self.run / "gateway.log").write_text(original, encoding="utf-8")
        # A record that was acknowledged comes again without a reset.
        self.assertIn("result=unknown", client)
        (self.run / "client.log").write_text(client.replace("result=unknown", "result=accepted"), encoding="utf-8")
        self.assertEqual("FAIL", evaluate_run()["application_delivery"], "acknowledged before")
        # The Client heard the Beacon, and it held no ACK for DATA that the Gateway accepted. The
        # scorer excuses this once for each boot, so frame 6 loses its ACK too.
        broken = client.replace("result=unknown", "result=missing")
        ack = next(line for line in client.splitlines(True) if "event=V8_ACK," in line and "frame_id=6," in line)
        (self.run / "client.log").write_text(broken.replace(ack, ack.replace("accepted", "missing")), encoding="utf-8")
        self.assertEqual("FAIL", evaluate_run()["application_delivery"], "Beacon without the ACK")

    def test_a_repeat_at_the_start_of_a_capture_is_left_out(self):
        # The capture can begin between a delivery and its repeat.
        rows = {frame: [{"outcome": "received", "source_id": "2", "client_boot": "7"}] for frame in ("9", "10", "11")}
        frames = {("1", frame): row for frame, row in rows.items()}
        keys = [("1", frame, "2", "7") for frame in rows]
        apps, acks = Counter(keys[1:]), Counter(keys)
        self.assertEqual((set(), {keys[0]}, set()), known_repeats(frames, {keys[0]}, apps, acks, set()))
        self.assertEqual((set(), set(), set()), known_repeats(frames, {keys[0]}, apps, acks, {"1"}))
        self.assertEqual((set(), {keys[0]}, set()), known_repeats(frames, {keys[0], keys[2]}, apps, acks, set()))

    def test_missing_ack_fails_delivery_and_returns_nonzero(self):
        evaluate_run = self.fixtures()
        self.modify("client.log", lambda s: re.sub(r"^.*event=V8_ACK,.*result=accepted\n", "", s,
                                                   count=2, flags=re.M))
        self.assertEqual("FAIL", evaluate_run()["application_delivery"])
        output = io.StringIO()
        with contextlib.redirect_stdout(output):
            self.assertEqual(1, main([str(self.run), str(self.joined), "--timing", str(self.timing)]))
        self.assertIn("FAIL          application_delivery", output.getvalue())

    def test_out_of_slot_fails_on_exclusive_deadline(self):
        evaluate_run = self.fixtures()
        with self.timing.open(newline="") as file:
            timing = list(csv.DictReader(file))
        row = next(row for row in timing if row["event"] == "V8_DATA_TX")
        row["slot_us"] = str(int(row["edge_us"]) - 60_000)
        with self.timing.open("w", newline="") as file:
            writer = csv.DictWriter(file, fieldnames=TX_COLUMNS)
            writer.writeheader()
            writer.writerows(timing)
        results = evaluate_run()
        self.assertEqual("FAIL", results["tx_slots"])
        self.assertEqual("PASS", results["serial_schedule"])

    def test_data_in_the_first_frame_starts_at_half_of_its_own_guard(self):
        """The page once put slot_us at 24 ms in every frame, and an early board failed (ERR-258)."""
        for wire in (10, 11):
            with self.subTest(wire=wire):
                self.check_first_frame_guard(wire)

    def check_first_frame_guard(self, wire):
        event = f"V{wire}_DATA_TX"
        packet = dict(event=event, frame_id="4", sequence="0", sf="7", toa_us="100000")
        slot, path = 340_000, Path(self.temp.name) / "timing.csv"
        for offset, page_us, expected in ((0, 750, "PASS"), (31, 24_000, "PASS"), (0, 24_000, "FAIL")):
            half = span.CLOCK_GUARD_US // span.MAX_FRAMES * (offset + 1) // 2
            edge = slot + half + 5000  # The Client starts at half of the guard. 5 ms is a normal launch.
            path.write_text(",".join(TX_COLUMNS) + f"\nclient,1,{event},4,0,{slot + page_us},{edge},{edge + 100_000}\n",
                            encoding="ascii")
            self.assertEqual(expected, probe_checks({"gateway": [], "client": [packet]}, path)[0].status, (offset, page_us))

    def test_airtime_above_profile_limit_fails(self):
        evaluate_run = self.fixtures()
        self.manifest["operator_metadata"]["rf_profile"] = "ID_920_923"
        for filename in self.run.glob("*.log"):
            self.modify(filename.name, lambda s: s.replace("US_FCC_15_249", "ID_920_923")
                        .replace("duty_ppm=1000000,duty_window_s=0", "duty_ppm=10000,duty_window_s=3600"))
        self.modify("gateway.log", lambda s: re.sub(r"toa_us=\d+", "toa_us=36000001", s, count=1))
        self.assertEqual("FAIL", evaluate_run()["accounted_airtime"])

    def test_span_gateway_without_airtime_status_cannot_pass_accounting(self):
        logs = {"gateway": [], "client": []}
        tx = {"gateway": [dict(toa_us="100000")], "client": [dict(toa_us="100000", uptime_us="0", boot_id="1")]}
        profile = "ID_920_923"
        self.assertEqual("NOT MEASURED", span_airtime_checks(logs, tx, {}, profile)[0].status)
        logs["gateway"].append(dict(event="AIRTIME", window_limit_us="36000000", window_used_us="100000"))
        self.assertEqual("PASS", span_airtime_checks(logs, tx, {}, profile)[0].status)
        logs["gateway"][0]["window_used_us"] = "36000001"
        self.assertEqual("FAIL", span_airtime_checks(logs, tx, {}, profile)[0].status)
        logs["gateway"].clear()
        tx["client"][0]["toa_us"] = "36000001"
        self.assertEqual("FAIL", span_airtime_checks(logs, tx, {}, profile)[0].status)
        self.assertEqual("PASS", span_airtime_checks(logs, tx, {}, "US_FCC_15_249")[0].status)

    def test_physical_airtime_requires_matching_acquisition_markers(self):
        path = Path(self.temp.name) / "timebase.csv"
        intervals = {"gateway": [(100, 110)], "client": [(200, 210)]}
        result = check("measured_airtime", True, "synthetic duty result")
        self.assertEqual("BLOCKED", physical_airtime_evidence(result, intervals, None).status)
        for rows, expected in (
                ("gateway,0,300\nclient,0,300\n", "PASS"),
                ("gateway,0,300\nclient,1,300\n", "FAIL"),
                ("gateway,0,300\n", "FAIL"),
                ("gateway,0,209\nclient,0,209\n", "FAIL")):
            with self.subTest(rows=rows):
                path.write_text("stream,start_marker_us,end_marker_us\n" + rows, encoding="ascii")
                self.assertEqual(expected, physical_airtime_evidence(result, intervals, path).status)

    def test_digital_edges_are_not_rf_airtime_evidence(self):
        packets = [dict(event="V8_DATA_TX", boot_id="1", frame_id=str(i), sequence=str(i),
                        sf="7", toa_us="5000", uptime_us=str(start))
                   for i, start in enumerate((20_000, 1_040_000), 1)]
        tx = {"gateway": [], "client": packets}
        logs = {"gateway": [], "client": []}
        profile = dict(PROFILES["ID_920_923"], duty_window_s=1,
                       duty_ppm={"gateway": NO_DUTY_LIMIT, "client": 10_000})
        path = Path(self.temp.name) / "timing.csv"
        fields = (*TX_COLUMNS, "rf_start_us", "rf_end_us")
        rows = [
            dict(stream="client", tx_index=i, event=packet["event"], frame_id=packet["frame_id"],
                 sequence=packet["sequence"], slot_us=packet["uptime_us"], edge_us=packet["uptime_us"],
                 end_us=int(packet["uptime_us"]) + 5000, rf_start_us=int(packet["uptime_us"]) + 1000,
                 rf_end_us=int(packet["uptime_us"]) + 11_001)
            for i, packet in enumerate(packets, 1)
        ]
        def export(columns):
            with path.open("w", newline="") as file:
                writer = csv.DictWriter(file, fieldnames=columns, extrasaction="ignore")
                writer.writeheader()
                writer.writerows(rows)

        export(TX_COLUMNS)
        _, digital, probes = slot_checks(logs, tx, {1: []}, path)
        self.assertEqual("PASS", digital.status)
        self.assertEqual("NOT MEASURED", airtime_checks(logs, tx, probes, profile)[1].status)
        self.assertFalse(any(probes.values()))
        export(fields)
        _, digital, probes = slot_checks(logs, tx, {1: []}, path)
        self.assertEqual("PASS", digital.status)
        self.assertEqual("FAIL", airtime_checks(logs, tx, probes, profile)[1].status)
        rows[1]["rf_end_us"] = int(rows[1]["rf_start_us"]) + 10_000
        rows[0]["rf_end_us"] = int(rows[0]["rf_start_us"]) + 10_000
        export(fields)
        _, _, probes = slot_checks(logs, tx, {1: []}, path)
        self.assertEqual("PASS", airtime_checks(logs, tx, probes, profile)[1].status)
        rows[1]["rf_start_us"] = int(rows[1]["end_us"]) + 1
        export(fields)
        with self.assertRaisesRegex(ValueError, "RF envelope"):
            slot_checks(logs, tx, {1: []}, path)

    def test_missed_rotation_turn_fails_revisit(self):
        evaluate_run = self.fixtures()
        self.modify("gateway.log", lambda s: re.sub(r"^event=V8_SLOT,.*frame_id=2,.*\n", "", s, flags=re.M))
        self.assertEqual("FAIL", evaluate_run()["group_revisit"])

    def test_adaptive_bound_is_two_sweeps(self):
        def frames(absent):
            return {("1", str(turn)): [{"source_id": str(node), "sweep": "2"} for node in (2, 3)
                                       if node != 3 or turn not in absent] for turn in range(1, 12)}
        meta = {"scheduler": "adaptive"}
        self.assertEqual("PASS", revisit_check(frames(range(3, 6)), [2, 3], meta, 0).status)
        self.assertEqual("FAIL", revisit_check(frames(range(3, 7)), [2, 3], meta, 0).status)
        self.assertEqual("FAIL", revisit_check(frames(range(8, 12)), [2, 3], meta, 0).status)

    def test_a_wrong_beacon_length_fails_the_roster(self):
        evaluate_run = self.fixtures()
        self.modify("gateway.log", lambda s: re.sub(r"(event=V8_BEACON_TX,.*frame_id=3,.*toa_us=)\d+", r"\g<1>1", s, count=1))
        self.assertEqual("FAIL", evaluate_run()["group_revisit"])

    def test_span_capture_can_start_and_end_inside_a_span(self):
        """The runbook starts the capture while the boards run (ERR-257)."""
        for wire in (10, 11):
            with self.subTest(wire=wire):
                self.check_partial_span_capture(wire)

    def check_partial_span_capture(self, wire):
        def app(frame, boot=5):
            return f"event=APP_PAYLOAD,source_id=2,boot_id={boot},frame_id={frame},bytes=32"

        def received(frame, session=1, boot=5):
            return (f"event=V{wire}_DATA_RX,result=accepted,session={session},beacon_frame=1,frame_id={frame},slot=0,"
                    f"source_id=2,client_boot={boot},sf=7,fresh=1")

        def score(*lines):
            joined = [{"node_id": "2", "outcome": "received", "client_ack": "accepted"}]
            results = span_delivery_checks([fields(line) for line in lines], joined, [2], wire)
            return [result.status for result in results], results[0].detail

        beacon = f"event=V{wire}_BEACON_TX,result=sent,session=1,frame_id=9"
        steady = [app(7), received(7), app(8), received(8), beacon, app(9), received(9)]
        self.assertEqual(["PASS", "PASS"], score(*steady)[0])
        reset = [*steady, app(10), "event=BOOT", beacon.replace("session=1", "session=2"), app(9), received(9, 2)]
        for name, lines in {"starts between the two lines": steady[1:], "ends between them": [*steady, app(10)],
                            "reset between them": reset}.items():
            result, detail = score(*lines)
            self.assertEqual(["PASS", "PASS"], result, name)
            self.assertIn("1 cut off", detail)
        for name, lines, expected in (
                ("lost before the first Beacon", [*steady[:2], *steady[3:]], ["FAIL", "PASS"]),
                ("lost after a Beacon", [*steady[4:5], steady[6], app(10), received(10)], ["FAIL", "PASS"]),
                ("without DATA", [app(6), *steady], ["FAIL", "PASS"]),
                ("twice", [steady[0], *steady], ["FAIL", "FAIL"]),
                ("twice at the end", [*steady, app(9)], ["FAIL", "FAIL"])):
            self.assertEqual(expected, score(*lines)[0], name)

    def test_cut_and_damaged_lines_are_left_out_and_reported(self):
        evaluate_run = self.fixtures("host-reset")
        path = self.run / "client.log"
        original = path.read_bytes()
        line = next(line for line in original.splitlines(True) if b"event=V8_DATA_TX," in line)
        for name, extra, expected in (
                ("reset", line[:90] + b"ESP-ROM:esp32s3-20210327\r\nBuild:Mar 27 2021\r\n", "PASS"),
                ("damaged", line[:90] + b"\xff" + line[91:], "NOT MEASURED"),
                ("noise without a record", b"\xff\xfe\r\nESP-ROM:esp32s3-20210327\r\n", "PASS")):
            path.write_bytes(original + extra)
            results = evaluate_run()
            self.assertEqual(expected, results["log_lines"], name)
            self.assertNotIn("FAIL", results.values(), name)
        path.write_bytes(original + b"ID=000A|SEQ=0ESP-ROM:esp32s3-20210327\r\n")
        self.assertEqual("FAIL", evaluate_run()["log_privacy"], "a cut line can hold a payload too")

    def test_privacy_finds_the_sample_of_every_node_as_text_and_as_hex(self):
        for node in (2, 10, 26, 0xBEEF):
            sample = f"ID={node:04X}|SEQ=01AF|MSG=HELLO WORLD".encode()
            for length in (32, 27, 24, 12):
                part = sample[:length]
                for text in (part.decode(), part.hex(), part.hex(" ").upper(), part.hex(":")):
                    self.assertEqual("FAIL", privacy({"gateway": [f"dump {text}"]}).status, text)

    def test_leaked_payload_byte_fails_privacy(self):
        evaluate_run = self.fixtures()
        self.modify("gateway.log", lambda s: s.replace(",bytes=32\n", ",bytes=32,payload_hex=49\n", 1))
        self.assertEqual("FAIL", evaluate_run()["log_privacy"])

    def test_a_client_that_waits_for_airtime_passes_privacy(self):
        # A line of FirmwareRuntime in a host run. A Client writes it for each slot of its first hour.
        line = ("uptime_us=90980000,role=CLIENT,network_id=1,node_id=2,event=V8_DATA_TX,source_id=2,destination_id=1,"
                "sequence=0,boot_id=859148288,frame_id=6,config_version=0,schedule_version=5,session=1,sf=7,bw_khz=125,"
                "freq_mhz=921.500,rssi_dbm=N/A,snr_db=N/A,toa_us=143616,code=0,result=airtime_wait\n")
        evaluate_run = self.fixtures("host-reset")
        original = (self.run / "client.log").read_bytes()
        for row, expected in ((line, "PASS"), (line.replace("session=1,", "session=x,"), "FAIL"),
                              (line.replace("session=1,", ""), "FAIL"), (line.replace("airtime_wait", "seal_failed"), "FAIL")):
            (self.run / "client.log").write_bytes(original + row.encode())
            self.assertEqual(expected, evaluate_run()["log_privacy"], row)

    def test_duplicate_gateway_application_callback_fails(self):
        evaluate_run = self.fixtures()
        self.modify("gateway.log", lambda s: re.sub(r"^event=APP_PAYLOAD,.*\n", r"\g<0>\g<0>", s,
                                                    count=1, flags=re.M))
        self.assertEqual("FAIL", evaluate_run()["application_duplicates"])

    def test_callback_between_gateway_boot_and_beacon_has_no_session(self):
        def beacon(boot):
            return dict(event="V8_BEACON_TX", result="started", boot_id=boot, frame_id="5")

        app = dict(event="APP_PAYLOAD", source_id="2", boot_id="21", frame_id="5", bytes="32")
        _, _, apps, orphan = gateway_frames([beacon("11"), app, {"event": "BOOT"}, app, beacon("12"), app])
        self.assertEqual(1, orphan)
        self.assertEqual({("11", "5", "2", "21"): 1, ("12", "5", "2", "21"): 1}, apps)

    def test_physical_configuration_refuses_inconsistent_rf_and_generation(self):
        def stream(role, node):
            return [dict(event="STATUS", protocol="8", profile="secure", log_dropped="0")] * 2 + [
                dict(event="CONFIG", scope="loaded", role=role, node_id=node, gateway_id="1", network_id="1",
                     stored_schema="3", frequency_khz="921500", tx_power_dbm="14", payload_ceiling_bytes="32"),
                dict(event="SECURE_PROFILE", schedule_version="5", profile_binding="bound", generation="01020304"),
                dict(event="RF_CONFIG", frequency_khz="921500", tx_power_dbm="14", bandwidth_khz="125"),
                dict(event="RF_PROFILE", profile="ID_920_923", revision="1", duty_ppm="10000", duty_window_s="3600",
                     tx_allowed="1", antenna_gain_ddbi="0", feeder_loss_ddb="0", band_filter="0", eirp_ddbm="150"),
            ]

        meta = dict(evidence="PHYSICAL", rf_profile="ID_920_923", scheduler="rotation")
        profile = PROFILES[meta["rf_profile"]]
        gateway = stream("GATEWAY", "1") + [dict(event="SCHEDULE_CONFIG", scheduler="rotation",
                                                    registered_count="1", period_us="15000000")]
        self.assertEqual("PASS", config_check({"gateway": gateway, "client": stream("CLIENT", "2")},
                                              meta, [2], profile).status)
        client = stream("CLIENT", "2")
        client.append(dict(client[-1], tx_allowed="0", reason="radio_fault"))
        self.assertEqual("FAIL", config_check({"gateway": gateway, "client": client}, meta, [2], profile).status)
        client = stream("CLIENT", "2")
        for row in client:
            if "tx_power_dbm" in row:
                row["tx_power_dbm"] = "13"
            if "eirp_ddbm" in row:
                row["eirp_ddbm"] = "140"
        self.assertEqual("FAIL", config_check({"gateway": gateway, "client": client}, meta, [2], profile).status)
        for index, key, value in ((3, "generation", "aabbccdd"), (4, "frequency_khz", "915000"),
                                  (5, "tx_allowed", "0"), (5, "eirp_ddbm", "100"), (5, "band_filter", "unknown")):
            with self.subTest(key=key):
                client = stream("CLIENT", "2")
                client[index][key] = value
                self.assertEqual("FAIL", config_check({"gateway": gateway, "client": client},
                                                      meta, [2], profile).status)

    def test_instrument_power_must_match_logged_settings(self):
        path = Path(self.temp.name) / "instruments.csv"
        path.write_text("stream,supply_v_min,supply_capacity_ma,idle_ma,tx_ma,requested_dbm,conducted_dbm_max,"
                        "antenna_gain_dbi,feeder_loss_db,retune_us_max,turnaround_us_max,rearm_us_max,"
                        "relative_drift_ppm\ngateway,4.9,500,50,100,14,14.5,0,0,10000,20000,3000,0\n",
                        encoding="ascii")
        logs = {"gateway": [dict(event="CONFIG", scope="loaded", tx_power_dbm="14"),
                            dict(event="RF_PROFILE", antenna_gain_ddbi="0", feeder_loss_ddb="0")]}
        profile = PROFILES["ID_920_923"]
        names = ["gateway"]
        self.assertEqual("PASS", instruments(path, names, profile, logs)[1].status)
        logs["gateway"][1]["feeder_loss_ddb"] = "10"
        self.assertEqual("FAIL", instruments(path, names, profile, logs)[1].status)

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

    def test_a2_allows_three_radio_detections_after_the_planned_waits(self):
        path = Path(self.temp.name) / "reliability.csv"
        rows = ("case,metric,value\nA2,initial_init_failures,1\nA2,initial_restart_failures,3\n"
                "A2,degraded_states,1\nA2,degraded_probes,2\nA2,min_probe_gap_ms,300000\nA2,watchdog_resets,0\n")
        for last, expected in ((7999, "FAIL"), (38_000, "PASS"), (68_300, "PASS"), (75_001, "FAIL")):
            path.write_text(f"{rows}A2,last_initial_restart_ms,{last}\n", encoding="utf-8")
            results = {result.name: result.status for result in reliability_checks(path)}
            self.assertEqual(expected, results["operations_A2"], last)

    def test_a4_limit_follows_the_beacon_spacing(self):
        path = Path(self.temp.name) / "reliability.csv"
        for spacing, outage, lost, expected in (
                (15_000, 180_000, 134_000, "PASS"), (15_000, 180_000, 136_000, "FAIL"),
                (75_000, 600_000, 225_000, "PASS"), (75_000, 600_000, 241_000, "FAIL"),
                (75_000, 180_000, 134_000, "FAIL"), (135_000, 600_000, 405_000, "PASS"),
                (150_000, 600_000, 405_000, "FAIL"),  # A Client never uses more than 135 s.
                (None, 600_000, 134_000, "FAIL")):
            path.write_text(f"case,metric,value\nA4,outage_ms,{outage}\nA4,latest_client_link_lost_ms,{lost}\n"
                            "A4,clients_without_link_lost,0\nA4,starts_after_link_lost,0\n"
                            "A4,clients_without_recovery,0\n"
                            + (f"A4,beacon_spacing_ms,{spacing}\n" if spacing else ""), encoding="utf-8")
            results = {result.name: result.status for result in reliability_checks(path)}
            self.assertEqual(expected, results["operations_A4"], (spacing, outage, lost))

    def test_a4_waits_as_long_as_the_firmware(self):
        # The static assertions in test/test_runtime give the same values for MulticlientLink::lastBeaconUs (ERR-297).
        self.assertEqual(3, LINK_LOST_BEACONS)
        for limit, expected in ((60_000_000, 1_434_384), (405_000_000, 1_468_884), (720_000_000, 1_500_384)):
            self.assertEqual(expected, last_beacon_us(limit, LINK_LOST_BEACONS))

    def test_a4_span_limit_uses_profile_pace_and_last_span(self):
        path = Path(self.temp.name) / "reliability.csv"
        for profile, spacing, frames, outage, lost, invalid, expected in (
                ("US_FCC_15_249", 15_000, 2, 70_000, 60_000, 0, "PASS"),
                ("ID_920_923", 75_000, 10, 234_000, 225_000, 0, "PASS"),
                ("ID_920_923", 300_000, 16, 414_000, 405_000, 0, "PASS"),
                ("ID_920_923", 0, 16, 414_000, 405_000, 0, "PASS"),
                ("ID_920_923", 75_000, 32, 729_001, 720_000, 0, "PASS"),
                ("ID_920_923", 75_000, 32, 600_000, 405_000, 0, "FAIL"),
                ("ID_920_923", 75_000, 32, 729_001, 719_999, 0, "FAIL"),
                # The state changes 1,500.384 ms after 720 s, and the next health line can come 7.5 s later (ERR-297).
                ("ID_920_923", 75_000, 32, 729_001, 729_000, 0, "PASS"),
                ("ID_920_923", 75_000, 32, 729_001, 729_001, 0, "FAIL"),
                ("ID_920_923", 75_000, 32, 729_000, 729_000, 0, "FAIL"),  # The outage ends before the last moment.
                # The same edge after the shortest threshold, 60 s and 1,434.384 ms.
                ("US_FCC_15_249", 15_000, 2, 70_000, 68_934, 0, "PASS"),
                ("US_FCC_15_249", 15_000, 2, 70_000, 68_935, 0, "FAIL"),
                ("ID_920_923", 75_000, 32, 729_001, 720_000, 1, "FAIL")):
            with self.subTest(profile=profile, spacing=spacing, frames=frames, lost=lost, invalid=invalid):
                path.write_text(f"case,metric,value\nA4,outage_ms,{outage}\nA4,latest_client_link_lost_ms,{lost}\n"
                                f"A4,beacon_spacing_ms,{spacing}\nA4,last_span_frames,{frames}\n"
                                "A4,clients_without_link_lost,0\nA4,clients_without_recovery,0\n"
                                f"A4,invalid_reserved_attempts,{invalid}\n", encoding="utf-8")
                results = {result.name: result.status for result in reliability_checks(path, wire=11, profile=profile)}
                self.assertEqual(expected, results["operations_A4"])

    def test_b13_age_includes_warmup_and_rejects_duplicate_samples(self):
        path = Path(self.temp.name) / "deliveries.csv"
        rows = "node_id,period_s,sample_id,rx_s,generated_s\n2,30,1,900,900\n2,30,2,2250,2250\n"
        path.write_text(rows, encoding="utf-8")
        result = age_check(path, [2], {"case": "mixed"})
        self.assertEqual("PASS", result.status)
        self.assertIn("normalized age 22.500", result.detail)
        path.write_text(rows.replace("30,2,", "30,1,"), encoding="utf-8")
        self.assertEqual("FAIL", age_check(path, [2], {"case": "mixed"}).status)

    def test_cli_rejects_decimal_overflow_without_echoing_csv_values(self):
        evaluate_run = self.fixtures()
        self.manifest["operator_metadata"]["case"] = "mixed"
        evaluate_run()
        huge = "9.12e9999999"
        summary = Path(self.temp.name) / "summary.csv"
        client_summaries = "".join(f"{name},4.9,500,50,100,14,14.5,0,0,10000,20000,3000,0\n"
                                   for name in self.manifest["streams"] if name != "gateway")
        for option, contents in (
                ("--instruments", "stream,supply_v_min,supply_capacity_ma,idle_ma,tx_ma,requested_dbm,conducted_dbm_max,"
                 "antenna_gain_dbi,feeder_loss_db,retune_us_max,turnaround_us_max,rearm_us_max,relative_drift_ppm\n"
                 f"gateway,4.9,500,50,100,14,{huge},0,0,10000,20000,3000,0\n" + client_summaries),
                ("--deliveries", "node_id,period_s,sample_id,rx_s,generated_s\n"
                 f"2,30,1,900,-{huge}\n2,30,2,2250,2250\n")):
            with self.subTest(option=option):
                summary.write_text(contents, encoding="ascii")
                stdout, stderr = io.StringIO(), io.StringIO()
                with contextlib.redirect_stdout(stdout), contextlib.redirect_stderr(stderr):
                    self.assertEqual(2, main([str(self.run), str(self.joined), option, str(summary)]))
                self.assertIn("Invalid or incomplete evidence (Overflow)", stdout.getvalue())
                self.assertNotIn(huge, stdout.getvalue())
                self.assertEqual("", stderr.getvalue())
