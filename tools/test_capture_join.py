# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
import contextlib
import csv
import io
from pathlib import Path
import tempfile
import unittest

from capture_join import COLUMNS, COUNTED_BEACONS, join, main, slot_count


def event(name, node, boot, frame, slot, result, sf=7, snr="N/A"):
    # Field order follows SerialLogger::event.
    return (f"uptime_us=1000,role=CLIENT,network_id=1,node_id={node},event={name},source_id={node},"
            f"destination_id=1,sequence={slot},boot_id={boot},frame_id={frame},config_version=0,"
            f"schedule_version=5,sf={sf},bw_khz=125,freq_mhz=915.000,rssi_dbm={'N/A' if snr == 'N/A' else '-61.5'},"
            f"snr_db={snr},toa_us=N/A,code=0,result={result}")


def slot(session, frame, index, node, boot, outcome="received", app="accepted", slots=1):
    # Field order follows MulticlientLink::logSlot.
    line = (f"event=V8_SLOT,session={session},frame_id={frame},slot={index},slots={slots},source_id={node},"
            f"client_boot={boot},sf=7,outcome={outcome},next=4,spare=1,sweep=1,"
            f"snr={'9.25' if outcome == 'received' else 'nan'},confirmed=1,fresh=1,stream=7,record=3")
    return [event("V8_DATA_RX", node, boot, frame, index, app, snr="9.2"), line] if outcome == "received" else [line]


def beacon(node, session, frame):
    return event("V8_BEACON_RX", node, session, frame, 0, "accepted", 9, "8.0")


class CaptureJoinTests(unittest.TestCase):
    def test_static_sync_has_no_table_or_ack_and_does_not_infer_a_missing_anchor(self):
        gateway = [
            "event=SCHEDULE_CONFIG,scheduler=static_tdma",
            "event=V11_BEACON_TX,result=sent,session=8,frame_id=1,slots=0,rescue_every=0",
            "event=V11_DATA_RX,result=accepted,session=8,frame_id=2,slot=0,source_id=2,client_boot=3,fresh=1",
        ]
        tx = event("V11_DATA_TX", 2, 3, 2, 0, "started")
        rx = event("V11_BEACON_RX", 1, 8, 1, 0, "accepted", sf=9)
        [row] = join("P1", gateway, [[rx, tx]])
        self.assertEqual((row["session"], row["outcome"], row["slots"], row["client_ack"]),
                         ("8", "received", "unknown", "not applicable"))
        [row] = join("P1", gateway, [[rx, "event=BOOT,reason=reset", tx]])
        self.assertEqual((row["session"], row["outcome"]), ("unknown", "unknown"))
        with self.assertRaisesRegex(ValueError, "not applicable"):
            slot_count(gateway, 2)

    def test_v9_pairs_attempts_by_session_frame_slot_node_and_boot(self):
        def tx(node, boot, frame, index):
            return event("V9_DATA_TX", node, boot, frame, index, "started", 9)

        gateway = ["LOG 0 9 event=V9_DATA_RX,result=accepted,session=11,beacon_frame=5,frame_id=6,slot=159,"
                   "source_id=2,client_boot=21,sf=9,rssi_dbm=-90.0,snr_db=6.00,fresh=1,next=3",
                   "event=V9_OPEN,session=11,beacon_frame=5,frame_id=6,slots=4,authenticated=1",
                   "event=V9_SLOT,result=unanswered,session=11,beacon_frame=5,frame_id=7,slot=0,source_id=2,sf=9,spare=0",
                   "event=V9_SLOT,result=not_heard,session=11,beacon_frame=5,frame_id=8,slot=1,source_id=2,sf=9,spare=1"]
        client = [event("V9_BEACON_RX", 2, 11, 5, 0, "anchor_only", 9), tx(2, 21, 6, 159), tx(2, 21, 7, 0),
                  tx(2, 21, 8, 1), tx(2, 21, 9, 159), event("V9_ACK", 2, 21, 6, 159, "accepted", 9),
                  event("V9_BEACON_RX", 2, 12, 5, 0, "anchor_only", 9), tx(2, 21, 6, 159)]
        contender = [event("V9_BEACON_RX", 3, 11, 5, 0, "anchor_only", 9), tx(3, 31, 6, 159)]
        rows = join("v9", gateway, [client, contender])
        self.assertEqual(["received", "unanswered", "not_heard", "unknown", "unknown", "lost_open"],
                         [row["outcome"] for row in rows])
        self.assertEqual(("-90.0", "6.00", "accepted"),
                         tuple(rows[0][key] for key in ("rssi_dbm", "snr_db", "client_ack")))
        self.assertEqual("12", rows[4]["session"])
        incomplete = join("v9", gateway[1:], [contender])
        self.assertEqual("unknown", incomplete[0]["outcome"])

    def test_span_join_distinguishes_last_table_slot_and_rescue_slot(self):
        for wire, frame, every in ((10, 7, 7), (11, 9, 3), (11, 8, 1)):
            with self.subTest(wire=wire, every=every):
                self.check_rescue_slot(wire, frame, every)

    def check_rescue_slot(self, wire, frame, every):
        prefix = f"V{wire}_"
        run = f"v{wire}"
        rescue_rule = f",rescue_every={every}" if wire == 11 else ""
        gateway = [
            "event=SCHEDULE_CONFIG,scheduler=adaptive",
            f"event={prefix}BEACON_TX,result=sent,session=11,frame_id={frame},slots=216{rescue_rule}",
            f"event={prefix}SLOT,result=unanswered,session=11,beacon_frame={frame},frame_id={frame},slot=215,source_id=2,sf=9,spare=0",
            f"event={prefix}OPEN,session=11,beacon_frame={frame},frame_id={frame},slots=2,authenticated=0",
        ]
        client = [
            event(prefix + "BEACON_RX", 2, 11, frame, 0, "anchor_only", 9),
            event(prefix + "DATA_TX", 2, 21, frame, 215, "started", 9),
            event(prefix + "DATA_TX", 2, 21, frame, 216, "started", 9),
            event(prefix + "DATA_TX", 2, 21, frame, 246, "started", 10),
            event(prefix + "DATA_TX", 2, 21, frame, 247, "started", 9),
        ]
        rows = join(run, gateway, [client])
        self.assertEqual(["unanswered", "lost_open", "lost_open", "unknown"], [row["outcome"] for row in rows])
        self.assertEqual(["216", "2", "2", "2"], [row["slots"] for row in rows])
        # Lines of the firmware that report no transmission and no reception (ERR-256, ERR-259).
        if wire == 11:
            source = (Path(__file__).resolve().parents[1] / "src/app/multiclient_link.cpp").read_text(encoding="utf-8")
            self.assertIn('"event=V11_LOWER_BOOT,hint=possible_twin,', source)
        extra = [f"event={prefix}BEACON_TX,result=prepare_late", f"event={prefix}LOWER_BOOT,hint=possible_twin,source_id=2,"
                 "client_boot=5,last_boot=9,lower_boots=1"]
        self.assertEqual(rows, join(run, gateway + extra, [client]))

    def test_accepted_slot_joins_both_logs(self):
        client = [beacon(2, 11, 5), event("V8_DATA_TX", 2, 21, 5, 0, "started"),
                  beacon(2, 11, 6), event("V8_ACK", 2, 21, 5, 0, "accepted")]
        [row] = join("run-1", slot(11, 5, 0, 2, 21), [client])
        self.assertEqual({"run_id": "run-1", "session": "11", "frame_id": "5", "slot": "0", "slots": "1", "node_id": "2",
                          "client_boot": "21", "data_sf": "7", "outcome": "received", "app_result": "accepted",
                          "client_tx": "yes", "client_ack": "accepted", "fresh": "1", "next_sample": "4", "spare": "1",
                          "rssi_dbm": "-61.5", "snr_db": "9.25", "segment": "1"}, row)
        self.assertEqual(set(COLUMNS), set(row))

    def test_a_lost_packet_differs_from_a_slot_without_a_sample(self):
        gateway = slot(11, 5, 0, 2, 21, "silent") + slot(11, 6, 0, 2, 21, "silent") + slot(11, 7, 0, 2, 21, "not_heard")
        client = [beacon(2, 11, 5), event("V8_DATA_TX", 2, 21, 5, 0, "started"), beacon(2, 11, 6),
                  event("V8_ACK", 2, 21, 5, 0, "missing"), beacon(2, 11, 7),
                  event("V8_DATA_TX", 2, 21, 7, 0, "radio_launch_late")]
        lost, empty, late = join("run-2", gateway, [client])
        self.assertEqual(("yes", "missing", "21", "N/A"),
                         tuple(lost[key] for key in ("client_tx", "client_ack", "client_boot", "snr_db")))
        self.assertEqual(("no", "no_data"), (empty["client_tx"], empty["client_ack"]))
        self.assertEqual(("no", "not_heard"), (late["client_tx"], late["outcome"]))

    def test_missing_client_log_leaves_client_columns_unknown(self):
        [row] = join("run-3", slot(11, 5, 0, 3, 31), [[beacon(2, 11, 5)]])
        self.assertEqual(("unknown", "unknown", "accepted"),
                         (row["client_tx"], row["client_ack"], row["app_result"]))

    def test_repeated_frame_number_after_a_gateway_restart_stays_apart(self):
        gateway = slot(11, 5, 0, 2, 21) + slot(12, 5, 0, 2, 22, app="application_refused")
        client = [beacon(2, 11, 5), event("V8_DATA_TX", 2, 21, 5, 0, "started"), beacon(2, 12, 5)]
        first, second = join("run-4", gateway, [client])
        self.assertEqual(("yes", "no"), (first["client_tx"], second["client_tx"]))
        self.assertEqual(("1", "2"), (first["segment"], second["segment"]))
        self.assertEqual("application_refused", second["app_result"])

    def test_v8_slot_rejects_reception_from_before_gateway_boot(self):
        previous = slot(11, 5, 0, 2, 21)
        later = slot(12, 5, 0, 2, 21)
        boot = event("BOOT", 1, 0, 0, 0, "reset")
        with self.assertRaisesRegex(ValueError, "V8_SLOT without its V8_DATA_RX"):
            join("reset", [previous[0], boot, later[1]], [])
        [row] = join("reset", [previous[0], boot, *later], [])
        self.assertEqual(("12", "received"), (row["session"], row["outcome"]))

    def test_v8_slot_rejects_reception_from_another_client_boot(self):
        gateway = [slot(11, 5, 0, 2, 21)[0], slot(11, 5, 0, 2, 22)[1]]
        with self.assertRaisesRegex(ValueError, "V8_SLOT without its V8_DATA_RX"):
            join("mismatch", gateway, [])

    def test_v8_client_tx_requires_the_received_boot(self):
        gateway = slot(11, 5, 0, 2, 22)
        client = [beacon(2, 11, 5), event("V8_DATA_TX", 2, 21, 5, 0, "started"),
                  event("V8_ACK", 2, 21, 5, 0, "accepted")]
        [row] = join("mismatch", gateway, [client])
        self.assertEqual(("22", "no", "no_data"), (row["client_boot"], row["client_tx"], row["client_ack"]))
        client.append(event("V8_DATA_TX", 2, 22, 5, 0, "started"))
        [row] = join("mismatch", gateway, [client])
        self.assertEqual(("22", "yes", "none"), (row["client_boot"], row["client_tx"], row["client_ack"]))
        [row] = join("ambiguous", slot(11, 5, 0, 2, 22, "silent"), [client])
        self.assertEqual(("unknown", "unknown", "unknown"), (row["client_boot"], row["client_tx"], row["client_ack"]))

    def test_span_tx_without_session_cannot_join_a_reused_gateway_frame(self):
        gateway = ["event=V11_BEACON_TX,result=sent,session=11,frame_id=5,slots=1",
                   event("BOOT", 1, 0, 0, 0, "reset"),
                   "event=V11_BEACON_TX,result=sent,session=12,frame_id=5,slots=1",
                   "event=V11_DATA_RX,result=accepted,session=12,beacon_frame=5,frame_id=5,slot=0,source_id=2,client_boot=21"]
        tx = event("V11_DATA_TX", 2, 21, 5, 0, "started")
        ack = event("V11_ACK", 2, 21, 5, 0, "accepted")
        [row] = join("reset", gateway, [[tx, ack]])
        self.assertEqual(("unknown", "unknown", "unknown"), (row["session"], row["outcome"], row["segment"]))
        self.assertEqual("unknown", row["client_ack"])
        for client in ([event("V11_BEACON_RX", 2, 12, 5, 0, "accepted", 9), tx], [tx + ",session=12"]):
            [row] = join("reset", gateway, [client])
            self.assertEqual(("12", "received", "2"), (row["session"], row["outcome"], row["segment"]))

    def test_span_tx_without_session_joins_the_only_gateway_session(self):
        # A capture that starts after the Client heard its Beacon, with no Gateway BOOT in it.
        gateway = ["event=V11_BEACON_TX,result=sent,session=12,frame_id=5,slots=1",
                   "event=V11_DATA_RX,result=accepted,session=12,beacon_frame=5,frame_id=5,slot=0,source_id=2,client_boot=21"]
        tx = event("V11_DATA_TX", 2, 21, 5, 0, "started")
        ack = event("V11_ACK", 2, 21, 5, 0, "accepted")
        [row] = join("steady", gateway, [[tx, ack]])
        self.assertEqual(("12", "received", "accepted"), (row["session"], row["outcome"], row["client_ack"]))

    def test_cli_rejects_invalid_rescue_interval_without_echoing_the_input(self):
        with tempfile.TemporaryDirectory() as tmp:
            capture = Path(tmp)
            for value, attempt in (("0", True), ("0", False), ("-1", False), ("malformed", False)):
                with self.subTest(value=value, attempt=attempt):
                    (capture / "gateway.log").write_text(
                        f"event=V11_BEACON_TX,result=sent,session=11,frame_id=5,slots=1,rescue_every={value}\n"
                        "event=V11_OPEN,session=11,beacon_frame=5,frame_id=5,slots=2,authenticated=0\n", encoding="ascii")
                    tx = event("V11_DATA_TX", 2, 21, 5, 216, "started", 10) + ",session=11\n"
                    (capture / "client.log").write_text(tx if attempt else "", encoding="ascii")
                    out, stderr = capture / "joined.csv", io.StringIO()
                    with contextlib.redirect_stderr(stderr), self.assertRaises(SystemExit) as raised:
                        main([tmp, "--out", str(out)])
                    self.assertEqual(2, raised.exception.code)
                    self.assertIn("invalid Beacon rescue interval", stderr.getvalue())
                    self.assertNotIn(f"rescue_every={value}", stderr.getvalue())
                    self.assertNotIn("Traceback", stderr.getvalue())
                    self.assertFalse(out.exists())

    def test_malformed_logs_are_refused(self):
        good = slot(11, 5, 0, 2, 21)
        for name, lines in (("incomplete", ["event=V8_SLOT,frame_id=5"]), ("duplicate V8_SLOT", good + good),
                            ("without its", good[1:]), ("duplicate log field", [good[0], good[1] + ",slot=3"])):
            with self.subTest(name), self.assertRaisesRegex(ValueError, name):
                join("malformed", lines, [])

    def test_command_line_writes_a_new_csv_only(self):
        with tempfile.TemporaryDirectory() as tmp:
            capture = Path(tmp) / "capture-1"
            capture.mkdir()
            (capture / "gateway.log").write_text("\n".join(slot(11, 5, 0, 2, 21)) + "\n", encoding="utf-8")
            (capture / "client.log").write_text(beacon(2, 11, 5) + "\n", encoding="utf-8")
            (capture / "client.chunks.jsonl").write_text("{}\n", encoding="utf-8")
            out = Path(tmp) / "slots.csv"
            messages = io.StringIO()
            with contextlib.redirect_stderr(messages):
                self.assertEqual(0, main([str(capture), "--out", str(out)]))
            with out.open(encoding="utf-8", newline="") as file:
                rows = list(csv.DictReader(file))
            self.assertEqual([("capture-1", "no")], [(row["run_id"], row["client_tx"]) for row in rows])
            for arguments in ([str(capture), "--out", str(out)], [tmp + "/missing", "--out", tmp + "/other.csv"]):
                with contextlib.redirect_stderr(messages), self.assertRaises(SystemExit):
                    main(arguments)
            self.assertIn("Joined 1 slots", messages.getvalue())
            self.assertIn("no gateway.log", messages.getvalue())
            # Ctrl+C or a closed port can cut a line. The lines before it still count.
            # A reset cuts it too, and the ROM banner continues the line (ERR-257).
            whole = "\n".join(slot(11, 5, 0, 2, 21)) + "\n"
            for name, cut in (("end", b"event=V8_SLOT,session=11,fr"), ("port", b"event=V8_SLOT,sess,capture=cut\n"),
                              ("reset", b"event=V8_SLOT,session=11,frESP-ROM:esp32s3-20210327\r\nBuild:Mar 27 2021\r\n"),
                              ("byte", b"event=V8_SLOT,session=11,fr\xffme_id=6\n")):
                (capture / "gateway.log").write_bytes(whole.encode() + cut)
                with contextlib.redirect_stderr(messages):
                    self.assertEqual(0, main([str(capture), "--out", f"{tmp}/{name}.csv"]))
                self.assertEqual(2, len(Path(tmp, f"{name}.csv").read_text(encoding="utf-8").splitlines()))
            self.assertIn("Left out 0 cut and 1 damaged lines", messages.getvalue())
            (capture / "gateway.log").write_text("event=V8_SLOT,frame_id=5\n", encoding="utf-8")
            with contextlib.redirect_stderr(messages), self.assertRaises(SystemExit):
                main([str(capture), "--out", tmp + "/bad.csv"])
            self.assertFalse(Path(tmp, "bad.csv").exists())

    def test_slot_count_of_the_two_board_test(self):
        def log(session, skip=(), beacons=COUNTED_BEACONS):
            lines = ["event=SCHEDULE_CONFIG,registered_count=128,scheduler=adaptive",
                     f"event=V11_SESSION,result=started,session={session}"]
            for i in range(beacons):
                frame = 22 + 2 * i
                lines.append(f"event=V11_BEACON_TX,result=sent,session={session},frame_id={frame},slots={i % 2 * 2},frames=2,airtime_us=600000")
                for offset in range(2):
                    if (i, offset) in skip:
                        continue
                    head = f"session={session},beacon_frame={frame},frame_id={frame + offset}"
                    if i % 2 and not offset:
                        lines.append(f"event=V11_SLOT,result=unanswered,{head},slot=0,source_id=2")
                        lines.append(f"event=V11_SLOT,result=unanswered,{head},slot=1,source_id=9")
                        lines.append(f"event=V11_DATA_RX,result=accepted,{head},slot=217,source_id=2")
                    lines.append(f"event=V11_OPEN,{head},slots=9")
            return lines + ["event=STATUS,mode=GATEWAY,log_dropped=0"]

        self.assertEqual([0, 1] * 50, slot_count(log(1), 2))
        self.assertEqual([0] * 100, slot_count(log(1), 3))
        # The Gateway of an older network listens in its first span and writes no line for it.
        self.assertEqual([0, 1] * 50, slot_count(log(4, skip=((0, 0), (0, 1))), 2))
        for session, skip in ((1, ((0, 0), (0, 1))), (4, ((0, 0),)), (4, ((50, 0), (50, 1))), (4, ((119, 1),))):
            with self.subTest(session=session, skip=skip), self.assertRaisesRegex(ValueError, "incomplete"):
                slot_count(log(session, skip=skip), 2)
        # A lost line is not a slot of another Client, also when every open summary is there.
        whole = log(1)
        tables = [i for i, line in enumerate(whole) if "V11_SLOT" in line]
        beacon = [i for i, line in enumerate(whole) if "V11_BEACON_TX" in line][60]
        with_line = lambda place, old, new: [line.replace(old, new) if i == place else line for i, line in enumerate(whole)]
        for name, lines, message in (
                ("one result lost", whole[:tables[0]] + whole[tables[0] + 1:], "2 table slots"),
                ("all results lost", [line for i, line in enumerate(whole) if i not in tables], "2 table slots"),
                ("one result twice", whole[:tables[0]] + whole[tables[0]:tables[0] + 1] + whole[tables[0]:], "2 table slots"),
                ("slot 0 in two frames", with_line(tables[1], "frame_id=24,slot=1", "frame_id=25,slot=0"), "2 table slots"),
                ("a frame after the span", with_line(tables[1], "frame_id=24", "frame_id=26"), "2 table slots"),
                ("Beacon lost", whole[:beacon] + whole[beacon + 1:] + log(1, beacons=121)[-6:], "is missing"),
                ("no frames", with_line(beacon, "frames=2", "frames=0"), "outside the limits"),
                ("too many slots", with_line(beacon, "slots=0", "slots=217"), "outside the limits"),
                ("Beacon lost with its span", [line for line in log(1, beacons=121) if "frame=142," not in line
                                               and "frame_id=142," not in line], "room for one more"),
                ("dropped lines", whole + ["event=STATUS,mode=GATEWAY,log_dropped=3"], "dropped 3"),
                ("no status at the end", whole[:-1], "no STATUS")):
            with self.subTest(name), self.assertRaisesRegex(ValueError, message):
                slot_count(lines, 2)
        with self.assertRaisesRegex(ValueError, "need 120 Beacons"):
            slot_count(log(1, beacons=119), 2)
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp, "gateway.log")
            path.write_bytes("\n".join(log(1) + ["event=V11_\ufffdOPEN,slots=1", ""]).encode())
            with contextlib.redirect_stderr(io.StringIO()) as message, self.assertRaises(SystemExit):
                main([tmp, "--slots", "2"])
            self.assertIn("1 damaged lines", message.getvalue())
            path.write_text("\n".join(log(1)) + "\n", encoding="utf-8")
            printed = io.StringIO()
            with contextlib.redirect_stdout(printed):
                self.assertEqual(0, main([tmp, "--slots", "2"]))
            self.assertEqual("Client 2: 0.500 table slots per Beacon, 50.0% of 100 Beacons with a slot\n", printed.getvalue())


if __name__ == "__main__":
    unittest.main()
