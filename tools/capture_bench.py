# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Stream one board or a Gateway with up to eight Clients to a new directory.

Sends status at the start, and health and status at the end, unless --no-status
is used. The health lines hold the delivery counters. If a port closes during the
run, for example because the board lost its power, the other boards are recorded
further and the port is opened again when it is back. capture.json lists each gap.
Opening a port can reset some boards despite preconfigured DTR/RTS; finish backup/RF gates first.
Run with the Python environment of the bench runbook, which includes pyserial.
"""
import argparse
import copy
import hashlib
import json
import os
import signal
import sys
import threading
import time
from contextlib import ExitStack
from datetime import datetime, timezone
from pathlib import Path

import serial

try:
    from .capture_join import CUT_LINE
except ImportError:  # Direct script entry point.
    from capture_join import CUT_LINE

FINAL_STATUS_SECONDS = 1.0
JOIN_SECONDS = 5.0
CHECKPOINT_SECONDS = 60
INTERRUPT_POLL_SECONDS = 0.2
INTERRUPTED_EXIT = 130
REOPEN_SECONDS = 0.5
MAX_CLIENT_PORTS = 8
MAX_CAPTURE_SECONDS = 604_800
RESET_HOLD_SECONDS = 0.1
NS_PER_SECOND = 1_000_000_000


def utc_now():
    return datetime.now(timezone.utc).isoformat()


def install_interrupt_handlers(stack, interrupt):
    # A Python signal handler can run while the main thread holds a lock.
    # It only marks the interruption; the normal capture path does the I/O.
    for signum in (signal.SIGINT, signal.SIGTERM, getattr(signal, "SIGBREAK", None)):
        if signum is not None:
            previous = signal.signal(signum, interrupt)
            stack.callback(signal.signal, signum, previous)
    if os.name != "nt":
        return

    # Python has no signal number for CTRL_CLOSE_EVENT. Windows runs this
    # callback on another thread and can terminate us when it returns.
    import ctypes
    from ctypes import wintypes

    finalized = threading.Event()
    handler_type = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.DWORD)
    register = ctypes.WinDLL("kernel32", use_last_error=True).SetConsoleCtrlHandler
    register.argtypes = (handler_type, wintypes.BOOL)
    register.restype = wintypes.BOOL

    @handler_type
    def console_handler(event):
        if event != 2:  # CTRL_CLOSE_EVENT
            return False
        interrupt()
        finalized.wait(4.0)  # Leave margin within the usual 5 s OS timeout.
        return True

    if not register(console_handler, True):
        print(f"Cannot install console-close handler: {ctypes.WinError(ctypes.get_last_error())}", file=sys.stderr)
        return
    stack.callback(register, console_handler, False)
    stack.callback(finalized.set)


def port_key(port):
    # Windows COM names can also be written with the Win32 device prefix.
    name = port.removeprefix("\\\\.\\")
    return name.casefold() if name.upper().startswith("COM") else str(Path(name).resolve())


def pulse_reset_group(links, scheduled_seconds, records):
    def release(link, pulse):
        link.rts = False
        pulse["ended_monotonic_ns"] = time.monotonic_ns()

    # Release every attempted RTS assertion even if another port fails or the run is interrupted.
    with ExitStack() as resets:
        for role, link in links.items():
            link.dtr = False
            pulse = {"role": role, "scheduled_seconds": scheduled_seconds, "method": "rts_en_pulse",
                     "started_monotonic_ns": None, "ended_monotonic_ns": None}
            resets.callback(release, link, pulse)
            link.rts = True
            pulse["started_monotonic_ns"] = time.monotonic_ns()
            records.append(pulse)
        # time.sleep can return early on Windows timers; hold until the monotonic clock agrees.
        release_at = time.monotonic_ns() + int(RESET_HOLD_SECONDS * NS_PER_SECOND)
        while (remaining := release_at - time.monotonic_ns()) > 0:
            time.sleep(remaining / NS_PER_SECOND)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--gateway", help="Gateway COM/device port (requires --client)")
    parser.add_argument("--client", action="append", help="Client port, repeatable (requires --gateway)")
    parser.add_argument("--board", help="Single MCU port; mutually exclusive with group capture")
    parser.add_argument("--seconds", type=int, default=1200,
                        help=f"Capture duration in seconds (1 to {MAX_CAPTURE_SECONDS})")
    parser.add_argument("--out", type=Path, required=True, help="New run directory")
    parser.add_argument("--metadata", type=Path, help="Operator JSON object, at most 64 KiB")
    parser.add_argument("--no-status", action="store_true", help="Passive capture; send no commands")
    parser.add_argument("--reset", action="append", default=[], metavar="ROLE@SECONDS",
                        help="Pulse reset on a capture role at the given second, repeatable")
    args = parser.parse_args(argv)
    if not 1 <= args.seconds <= MAX_CAPTURE_SECONDS:
        parser.error(f"Use a duration between 1 and {MAX_CAPTURE_SECONDS} seconds")
    if args.board and not (args.gateway or args.client):
        ports = {"board": args.board}
    elif not args.board and args.gateway and args.client:
        if len(args.client) > MAX_CLIENT_PORTS:
            parser.error(f"Use at most {MAX_CLIENT_PORTS} client ports")
        ports = {"gateway": args.gateway}
        for index, port in enumerate(args.client, 1):
            ports["client" if index == 1 else f"client-{index}"] = port
        if len({port_key(port) for port in ports.values()}) != len(ports):
            parser.error("Use distinct ports")
    else:
        parser.error("Select --board or --gateway with at least one --client")
    if args.reset and args.no_status:
        parser.error("--reset cannot be used with --no-status")
    reset_schedule = {}
    reset_roles = set()
    for option in args.reset:
        role, separator, seconds = option.partition("@")
        if not separator:
            parser.error("Use --reset ROLE@SECONDS")
        if role not in ports:
            parser.error(f"Unknown reset role: {role}")
        if role in reset_roles:
            parser.error(f"Duplicate reset role: {role}")
        try:
            scheduled = int(seconds)
        except ValueError:
            parser.error("Reset seconds must be an integer")
        if not 1 <= scheduled < args.seconds:
            parser.error(f"Reset seconds must be between 1 and {args.seconds - 1}")
        reset_roles.add(role)
        reset_schedule.setdefault(scheduled, []).append(role)

    operator = {}
    if args.metadata:
        try:
            with args.metadata.open("rb") as source:
                raw = source.read(65537)
            if len(raw) > 65536:
                raise ValueError("Metadata exceeds 64 KiB")
            operator = json.loads(raw)
            if not isinstance(operator, dict):
                raise ValueError("Metadata must be a JSON object")
        except (OSError, ValueError) as exc:
            parser.error(str(exc))
    try:
        args.out.mkdir(parents=True, exist_ok=False)
    except OSError as exc:
        print(f"Cannot create new capture directory: {exc}", file=sys.stderr)
        return 1

    stop = threading.Event()
    interrupted = False

    def interrupt(*_):
        nonlocal interrupted
        interrupted = True

    reason = {"value": "RUNNING"}
    reset_lock = threading.Lock()
    state_lock = threading.Lock()
    reset_links = {}
    streams = {role: {"port": port, "bytes": 0, "chunks": 0, "newlines": 0,
                      "trailing_bytes": 0, "sha256": None, "error": None,
                      "opened_utc": None, "closed_utc": None,
                      "status_requests": [], "gaps": [], "raw_file": role + ".log",
                      "chunk_file": role + ".chunks.jsonl"} for role, port in ports.items()}
    record = {"capture_schema": 2, "state": "RUNNING", "started_utc": utc_now(),
              "started_monotonic_ns": time.monotonic_ns(), "requested_seconds": args.seconds,
              "run_id": args.out.name, "streams": streams, "operator_metadata": operator,
              "serial": {"baud": 115200, "read_timeout_s": 0.2, "write_timeout_s": 1,
                         "dtr_before_open": False, "rts_before_open": False,
                         "open_reset_possible": True, "read_only_commands": not args.no_status},
              "python": sys.version.split()[0], "pyserial": serial.VERSION,
              "capture_script_sha256": hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
              "hardware_measurements": "NOT MEASURED by this capture utility",
              "acceptance": "NOT EVALUATED: analyze logs/window and complete RUN_RECORD.md"}
    if reset_schedule:
        record["reset_pulses"] = []

    def save_record(checkpoint=False):
        with state_lock:
            snapshot = copy.deepcopy(record)
            if checkpoint:
                snapshot.update(checkpoint_utc=utc_now(), checkpoint_monotonic_ns=time.monotonic_ns())
        temporary = args.out / "capture.json.tmp"
        temporary.write_text(json.dumps(snapshot, indent=2) + "\n", encoding="utf-8")
        for attempt in range(5):
            try:
                os.replace(temporary, args.out / "capture.json")
                break
            except OSError as exc:
                if getattr(exc, "winerror", None) not in (5, 32, 33) or attempt == 4:
                    raise
                time.sleep(0.02)  # A reader may momentarily hold the old Windows file open.

    try:
        save_record()  # A hard-killed run retains RUNNING, never a completed claim.
    except OSError as exc:
        print(f"Cannot write initial capture metadata: {exc}", file=sys.stderr)
        return 1

    def capture(role, port):
        state = streams[role]
        link = None
        digest = hashlib.sha256()
        last_newline_end = 0

        def open_port():
            nonlocal link
            link = serial.Serial(port=None, baudrate=115200, timeout=0.2, write_timeout=1)
            link.dtr = False
            link.rts = False
            link.port = port
            link.open()
            if role in reset_roles:
                with reset_lock:
                    reset_links[role] = link

        def detach_reset_link():
            if role in reset_roles:
                with reset_lock:
                    reset_links.pop(role, None)

        try:
            open_port()
            with state_lock:
                state["opened_utc"] = utc_now()
            with (args.out / state["raw_file"]).open("xb") as output, \
                    (args.out / state["chunk_file"]).open("x", encoding="utf-8") as journal:
                def request(command):
                    line = command.encode() + b"\n"
                    written = link.write(line)
                    with state_lock:
                        state["status_requests"].append({"utc": utc_now(), "command": command, "written": written})
                    if written != len(line):
                        raise OSError(f"Short {command} command write")

                def store(chunk):
                    nonlocal last_newline_end
                    observed = {"utc": utc_now(), "monotonic_ns": time.monotonic_ns(),
                                "offset": state["bytes"], "length": len(chunk)}
                    if output.write(chunk) != len(chunk):
                        raise OSError("Short raw-file write")
                    output.flush()
                    journal.write(json.dumps(observed) + "\n")
                    journal.flush()
                    digest.update(chunk)
                    at = chunk.rfind(b"\n")
                    if at >= 0:
                        last_newline_end = state["bytes"] + at + 1
                    with state_lock:
                        state["bytes"] += len(chunk)
                        state["chunks"] += 1
                        state["newlines"] += chunk.count(b"\n")
                        state["trailing_bytes"] = state["bytes"] - last_newline_end

                def read_chunk():
                    chunk = link.read(4096)
                    if chunk:
                        store(chunk)

                def wait_for_port(reason):
                    """Record the gap and open the port again. False if the capture ended first."""
                    detach_reset_link()
                    gap = {"closed_utc": utc_now(), "closed_monotonic_ns": time.monotonic_ns(), "reopened_utc": None,
                           "reopened_monotonic_ns": None, "reason": str(reason)}
                    with state_lock:
                        state["gaps"].append(gap)
                    print(f"{role}: port closed, waiting for it", file=sys.stderr)
                    if state["trailing_bytes"]:
                        store(CUT_LINE.encode() + b"\n")
                    while not stop.is_set() and not interrupted:
                        try:
                            link.close()
                        except OSError:
                            pass  # The device is gone.
                        try:
                            open_port()
                        except OSError:  # SerialException is one too.
                            time.sleep(REOPEN_SECONDS)
                            continue
                        with state_lock:
                            gap.update(reopened_utc=utc_now(), reopened_monotonic_ns=time.monotonic_ns())
                        print(f"{role}: port open again", file=sys.stderr)
                        return True
                    return False

                present = True
                if not args.no_status:
                    request("status")
                while present and not stop.is_set() and not interrupted:
                    try:
                        read_chunk()
                    except serial.SerialException as exc:
                        present = wait_for_port(exc)
                if present and reason["value"] == "COMPLETE" and not args.no_status:
                    # One at a time: firmware before ERR-311 had a 16-line log queue that both answers together overflowed.
                    # status comes last, so its log_dropped covers the health lines too.
                    for command in ("health", "status"):
                        if interrupted:
                            break
                        request(command)
                        until = time.monotonic() + FINAL_STATUS_SECONDS
                        while not interrupted and time.monotonic() < until:
                            read_chunk()
        except Exception as exc:
            with state_lock:
                state["error"] = f"{type(exc).__name__}: {exc}"
            stop.set()
        finally:
            with state_lock:
                state["sha256"] = digest.hexdigest()
            if link is not None:
                detach_reset_link()
                try:
                    link.close()
                except Exception as exc:
                    with state_lock:
                        state["error"] = f"Close {type(exc).__name__}: {exc}"
                    stop.set()
            with state_lock:
                state["closed_utc"] = utc_now()

    workers = {role: threading.Thread(target=capture, args=(role, port), daemon=True)
               for role, port in ports.items()}

    checkpoint_interval = int(CHECKPOINT_SECONDS * NS_PER_SECOND)
    next_checkpoint = record["started_monotonic_ns"] + checkpoint_interval

    def wait_until(second):
        nonlocal next_checkpoint
        deadline = record["started_monotonic_ns"] + second * NS_PER_SECOND
        while not interrupted and not stop.is_set():
            now = time.monotonic_ns()
            if now >= deadline:
                return False
            if now >= next_checkpoint:
                try:
                    save_record(checkpoint=True)
                except OSError as exc:
                    print(f"Cannot write capture checkpoint: {exc}", file=sys.stderr)
                next_checkpoint = now + checkpoint_interval
            delay = (min(deadline, next_checkpoint) - now) / NS_PER_SECOND
            stop.wait(min(delay, INTERRUPT_POLL_SECONDS))
        return True

    reset_error = None
    started_workers = []
    handlers = ExitStack()
    try:
        install_interrupt_handlers(handlers, interrupt)
        for worker in workers.values():
            if interrupted:
                break
            worker.start()
            started_workers.append(worker)
        if reset_schedule:
            for second, roles in sorted(reset_schedule.items()):
                if wait_until(second):
                    break
                # Keep the handles open through the pulse. Readers do not need this lock.
                with reset_lock:
                    if stop.is_set() or interrupted:
                        break
                    missing = [role for role in roles if role not in reset_links]
                    if missing:
                        raise OSError(f"Port unavailable at {second} s for {', '.join(missing)}")
                    pulse_reset_group({role: reset_links[role] for role in roles}, second, record["reset_pulses"])
        stopped = wait_until(args.seconds)
        reason["value"] = "ERROR" if stopped else "COMPLETE"
    except KeyboardInterrupt:
        interrupt()
    except OSError as exc:
        reset_error = f"Scheduled reset: {exc}"
        reason["value"] = "ERROR"
    finally:
        record["measurement_stop_utc"] = utc_now()
        record["measurement_stop_monotonic_ns"] = time.monotonic_ns()
        stop.set()
        join_deadline = time.monotonic() + JOIN_SECONDS
        for worker in started_workers:
            worker.join(max(0, join_deadline - time.monotonic()))
        alive = [role for role, worker in workers.items() if worker.is_alive()]
        errors = [f"{role}: {state['error']}" for role, state in streams.items() if state["error"]]
        if reset_error:
            errors.append(reset_error)
        errors += [f"{role}: worker did not close within shutdown budget" for role in alive]
        state = "INTERRUPTED" if interrupted else "ERROR" if errors else reason["value"]
        record.update(state=state, errors=errors,
                      unjoined_workers=alive, ended_utc=utc_now(), ended_monotonic_ns=time.monotonic_ns())
        record["quality_flags"] = [f"{role}: {flag}" for role, state in streams.items()
                                   for flag, present in (("empty_stream", not state["bytes"]),
                                                         ("partial_final_line", state["trailing_bytes"] > 0),
                                                         ("port_closed_during_capture", bool(state["gaps"]))) if present]
        if alive:
            record["quality_flags"].append("Unjoined writers: hashes/lengths are not finalized")
        try:
            save_record()
            # A signal may arrive during the final atomic write.
            if interrupted and record["state"] != "INTERRUPTED":
                record["state"] = "INTERRUPTED"
                save_record()
        except OSError as exc:
            print(f"Cannot finalize capture metadata: {exc}", file=sys.stderr)
            return 1
        finally:
            handlers.close()
    for error in record["errors"]:
        print(error, file=sys.stderr)
    for role, state in streams.items():
        if state["gaps"]:
            print(f"{role}: the port closed {len(state['gaps'])} time(s). This capture cannot be scored.", file=sys.stderr)
    print(f"Capture {record['state']}: {args.out}")
    if record["state"] == "ERROR":
        return 1
    return INTERRUPTED_EXIT if record["state"] == "INTERRUPTED" else 0


if __name__ == "__main__":
    raise SystemExit(main())
