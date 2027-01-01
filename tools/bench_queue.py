# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Run and resume a private bench plan without opening any serial ports here."""
import argparse
from collections import Counter
from contextlib import contextmanager
from datetime import datetime, timezone
import errno
import hashlib
import json
import os
from pathlib import Path, PureWindowsPath
import re
import shutil
import subprocess
import sys
import threading
import time

SCRIPT = Path(__file__).resolve()
TOOLS = SCRIPT.parent
IS_WINDOWS = os.name == "nt"
HEARTBEAT_SECONDS = 30
MAX_CAPTURE_SECONDS = 604_800
WINDOWS_CONTROL_C_EXIT = 0xC000013A
CAPTURE_OPTIONS = ("--gateway", "--client", "--board", "--seconds", "--out", "--reset", "--metadata", "--help")
PLACEHOLDER_PORTS = {"PORT_GATEWAY", "PORT_CLIENT"}


def utc_now():
    return datetime.now(timezone.utc).isoformat()


def read_json(path):
    return json.loads(path.read_text(encoding="utf-8-sig"))


def write_json(path, value):
    temporary = path.with_suffix(".json.tmp")
    temporary.write_text(json.dumps(value, indent=2) + "\n", encoding="utf-8")
    for attempt in range(5):
        try:
            os.replace(temporary, path)
            return
        except OSError as exc:
            if getattr(exc, "winerror", None) not in (5, 32, 33) or attempt == 4:
                raise
            time.sleep(0.02)


class LockBusy(RuntimeError):
    pass


@contextmanager
def file_lock(path, *, wait=False):
    """OS lock released on process exit, including forced termination."""
    if IS_WINDOWS:
        import msvcrt
    else:
        import fcntl
    with path.open("a+b") as lock:
        while True:
            try:
                if IS_WINDOWS:
                    lock.seek(0)
                    msvcrt.locking(lock.fileno(), msvcrt.LK_NBLCK, 1)
                else:
                    fcntl.flock(lock.fileno(), fcntl.LOCK_EX | fcntl.LOCK_NB)
                break
            except OSError as exc:
                if exc.errno not in (errno.EACCES, errno.EAGAIN, errno.EDEADLK):
                    raise
                if not wait:
                    raise LockBusy(f"Another queue is active in {path.parent}") from exc
                time.sleep(0.2)
        yield  # Closing the file releases the lock.


def valid_text(value):
    return isinstance(value, str) and bool(value.strip()) and "\0" not in value


def valid_port(port):
    return valid_text(port) and not port.startswith("-") and port not in PLACEHOLDER_PORTS


def require(condition, message):
    if not condition:
        raise ValueError(message)


def validate_capture(step):
    name, seconds = step.get("name"), step.get("seconds")
    require(isinstance(name, str) and re.fullmatch(r"[a-zA-Z0-9][a-zA-Z0-9_-]{0,79}", name)
            and name.casefold() != "stop" and not PureWindowsPath(name).is_reserved(), "invalid capture name")
    require(type(seconds) is int and 1 <= seconds <= MAX_CAPTURE_SECONDS, "invalid capture duration")
    if "board" in step:
        require(valid_port(step["board"]) and "gateway" not in step and "clients" not in step,
                "set a board port or a Gateway and Clients")
        roles = ["board"]
    else:
        clients = step.get("clients")
        require(valid_port(step.get("gateway")) and isinstance(clients, list) and 1 <= len(clients) <= 8
                and all(valid_port(port) for port in clients), "set the Gateway port and 1 to 8 Client ports")
        roles = ["gateway", "client", *(f"client-{i}" for i in range(2, len(clients) + 1))]
    resets = step.get("resets", [])
    require(isinstance(resets, list) and all(valid_text(reset) for reset in resets), "resets must list ROLE@SECONDS")
    reset_roles = set()
    for reset in resets:
        role, _, second = reset.partition("@")
        require(role in roles and role not in reset_roles and re.fullmatch(r"[0-9]{1,6}", second)
                and 1 <= int(second) < seconds, "invalid or duplicate reset")
        reset_roles.add(role)
    extra = step.get("extra_args", [])
    require(isinstance(extra, list) and all(valid_text(arg) for arg in extra), "extra_args must list strings")
    for arg in extra:
        option = arg.split("=", 1)[0]
        require(option not in ("--", "-h") and not any(flag.startswith(option) for flag in CAPTURE_OPTIONS),
                "use plan fields for capture ports, duration, output, resets and metadata")
    require(not resets or "--no-status" not in extra, "reset requires active capture")
    require("metadata" not in step or valid_text(step["metadata"]), "invalid metadata path")


def load_plan(path):
    plan = read_json(path)
    require(isinstance(plan, dict) and plan.get("on_failure", "stop") in ("stop", "continue"),
            "on_failure must be stop or continue")
    steps = plan.get("steps")
    require(isinstance(steps, list) and steps, "plan must contain steps")
    captures, joins, names = set(), set(), set()
    for step in steps:
        require(isinstance(step, dict), "each step must be an object")
        kind = step.get("type")
        if kind == "upload":
            env = step.get("env")
            require(valid_text(env) and not env.startswith("-") and valid_port(step.get("port")),
                    "upload requires an env and a port")
        elif kind == "capture":
            validate_capture(step)
            name = step["name"]
            require(name.casefold() not in names, "duplicate capture name")
            captures.add(name)
            names.add(name.casefold())
        elif kind in ("join", "acceptance"):
            capture = step.get("capture")
            require(isinstance(capture, str) and capture in (captures if kind == "join" else joins),
                    f"{kind} requires a preceding {'capture' if kind == 'join' else 'join'}")
            if kind == "join":
                joins.add(capture)
        elif kind == "sleep":
            seconds = step.get("seconds")
            require(type(seconds) is int and 0 <= seconds <= MAX_CAPTURE_SECONDS, "invalid sleep duration")
        else:
            raise ValueError("unknown step type")
    return plan


def launch_detached(command, output):
    with (output / "queue.log").open("ab", buffering=0) as log:
        options = dict(stdin=subprocess.DEVNULL, stdout=log, stderr=subprocess.STDOUT, close_fds=True)
        if IS_WINDOWS:
            flags = subprocess.DETACHED_PROCESS | subprocess.CREATE_NEW_PROCESS_GROUP
            try:
                child = subprocess.Popen(command, creationflags=flags | subprocess.CREATE_BREAKAWAY_FROM_JOB, **options)
            except OSError:
                print("Warning: Windows refused breakaway. The parent job may kill the queue.", file=sys.stderr)
                child = subprocess.Popen(command, creationflags=flags, **options)
        else:
            child = subprocess.Popen(command, start_new_session=True, **options)
    print(f"Bench queue PID {child.pid}")


def write_log(log, message):
    log.write(f"{utc_now()} {message}\n".encode("utf-8"))


def free_path(base, reserved=()):
    candidate = base
    attempt = 0
    while os.path.lexists(candidate) or candidate.name.casefold() in reserved:
        attempt += 1
        candidate = base.with_name(f"{base.stem}-retry{attempt}{base.suffix}")
    return candidate


def step_command(step, entry, state, output, plan_dir, pio, capture_names):
    kind = step["type"]
    if kind == "upload":
        return [pio, "run", "-e", step["env"], "-t", "upload", "--upload-port", step["port"]]
    if kind == "sleep":
        return [str(step["seconds"])]
    if kind == "capture":
        reserved = {item["capture_dir"].casefold() for item in state["steps"] if "capture_dir" in item}
        reserved.update(name.casefold() for name in capture_names if name != step["name"])
        directory = free_path(output / step["name"], reserved)
        entry["capture_dir"] = directory.name
        ports = ["--board", step["board"]] if "board" in step else ["--gateway", step["gateway"]]
        for client in step.get("clients", []):
            ports.extend(("--client", client))
        command = [sys.executable, str(TOOLS / "capture_bench.py"), *ports,
                   "--seconds", str(step["seconds"]), "--out", str(directory)]
        for reset in step.get("resets", []):
            command.extend(("--reset", reset))
        if "metadata" in step:
            command.extend(("--metadata", str((plan_dir / step["metadata"]).resolve())))
        return [*command, *step.get("extra_args", [])]

    sources = [item for item in state["steps"] if item["state"] == "done" and item["name"] == step["capture"]]
    capture = next((item for item in reversed(sources) if item["type"] == "capture"), None)
    if capture is None:
        raise ValueError(f"No completed capture for {step['capture']}")
    directory = output / capture["capture_dir"]
    if kind == "join":
        joined = free_path(directory / "frames.csv")
        entry["joined_csv"] = str(joined.relative_to(output))
        return [sys.executable, str(TOOLS / "capture_join.py"), str(directory), "--out", str(joined)]
    join = next((item for item in reversed(sources) if item["type"] == "join"), None)
    if join is None:
        raise ValueError(f"No completed join for {step['capture']}")
    return [sys.executable, str(TOOLS / "bench_acceptance.py"), str(directory), str(output / join["joined_csv"])]


def step_id(entry):
    return [entry["index"], entry["attempt"]]


def finish_owned_step(output, identity, command):
    """Run under a separate lock and leave a receipt if the queue dies first."""
    with file_lock(output / "queue-step.lock", wait=True):
        entry = read_json(output / "queue-state.json")["steps"][-1]
        if entry["state"] != "running" or step_id(entry) != identity:
            return 2  # The queue was restarted before this process acquired the lock.
        code = 130
        try:
            if entry["type"] == "sleep":
                time.sleep(int(command[0]))
                code = 0
            else:
                child = subprocess.Popen(command, cwd=TOOLS.parent, stdin=subprocess.DEVNULL)
                try:
                    code = child.wait()
                except KeyboardInterrupt:
                    # A foreground child also receives Ctrl+C and owns its shutdown.
                    code = child.wait()
        except KeyboardInterrupt:
            pass
        except OSError as exc:
            print(f"Cannot start step: {exc}", file=sys.stderr)
            code = 1
        write_json(output / "queue-step-result.json", dict(step=identity, exit_code=code, ended_utc=utc_now()))
    return 0  # The receipt carries the actual code, including negative POSIX signal codes.


def run_step(command, entry, output, log):
    runner = [sys.executable, str(SCRIPT), "--run-step", str(output), *map(str, step_id(entry)), *command]
    return subprocess.call(runner, stdout=log, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL)


def finish_entry(entry, code, log, *, ended=None):
    interrupted = code is None or code in (130, WINDOWS_CONTROL_C_EXIT) or code < 0
    state = "interrupted" if interrupted else "done" if code == 0 else "failed"
    entry.update(state=state, ended_utc=None if code is None else ended or utc_now(), exit_code=code)
    if code is None:
        entry["interruption_observed_utc"] = utc_now()
    code_text = "unknown" if code is None else str(code)
    write_log(log, f"{entry['index']} {entry['type']} {entry['name']} attempt {entry['attempt']}: exit {code_text} ({state})")


def step_receipt(output, entry):
    path = output / "queue-step-result.json"
    receipt = read_json(path) if path.exists() else None
    if receipt and receipt["step"] == step_id(entry):
        return receipt
    # A capture publishes its final manifest before its runner writes a receipt.
    if entry["type"] == "capture" and (directory := entry.get("capture_dir")):
        try:
            record = read_json(output / directory / "capture.json")
        except (OSError, ValueError):
            return None
        if (isinstance(record, dict) and record.get("capture_schema") == 2
                and record.get("state") == "COMPLETE" and record.get("run_id") == directory
                and record.get("errors") == [] and not record.get("unjoined_workers")
                and valid_text(record.get("ended_utc"))):
            return dict(step=step_id(entry), exit_code=0, ended_utc=record["ended_utc"])
    return None


@contextmanager
def heartbeat(output, log):
    stop = threading.Event()
    path = output / "queue-heartbeat.json"

    def beat():
        write_json(path, dict(pid=os.getpid(), utc=utc_now()))

    def tick():
        while not stop.wait(HEARTBEAT_SECONDS):
            try:
                beat()
            except OSError as exc:
                write_log(log, f"Cannot update heartbeat: {exc}")

    beat()
    thread = threading.Thread(target=tick)
    thread.start()
    try:
        yield
    finally:
        stop.set()
        thread.join()


def run_queue(plan, plan_path, output, pio):
    plan_hash = hashlib.sha256(json.dumps(plan, sort_keys=True).encode("utf-8")).hexdigest()
    state_path = output / "queue-state.json"
    failed_path = output / "queue-failed.json"
    stop_on_failure = plan.get("on_failure", "stop") == "stop"
    capture_names = {step["name"] for step in plan["steps"] if step["type"] == "capture"}
    with file_lock(output / "queue.lock"), (output / "queue.log").open("ab", buffering=0) as log:
        if state_path.exists():
            state = read_json(state_path)
            require(state["plan_sha256"] == plan_hash and state["plan_path"] == str(plan_path),
                    "The output folder belongs to a different plan")
        else:
            state = dict(plan_sha256=plan_hash, plan_path=str(plan_path), state="running", steps=[])

        def save_summary(status, path):
            current = {item["index"]: item["state"] for item in state["steps"]}
            state.update(state=status, ended_utc=utc_now(), summary=dict(Counter(current.values())))
            write_json(path, state)
            write_json(state_path, state)

        if state["state"] == "done":
            return int(bool(state["summary"].get("failed")))

        with heartbeat(output, log):
            steps = state["steps"]
            if steps and steps[-1]["state"] == "running":
                # The previous queue may have died while its command was still active.
                # The live runner holds this lock until its receipt is committed.
                write_log(log, "Recovering the previous step")
                with file_lock(output / "queue-step.lock", wait=True):
                    entry = steps[-1]
                    receipt = step_receipt(output, entry)
                    if receipt:
                        finish_entry(entry, receipt["exit_code"], log, ended=receipt["ended_utc"])
                    else:
                        finish_entry(entry, None, log)
                    write_json(state_path, state)
                if stop_on_failure and entry["state"] == "failed":
                    save_summary("failed", failed_path)
                    return 1

            state["state"] = "running"
            state.pop("ended_utc", None)
            state.pop("summary", None)
            failed_path.unlink(missing_ok=True)
            write_json(state_path, state)
            latest = {entry["index"]: entry for entry in steps}
            had_failure = False
            for index, step in enumerate(plan["steps"]):
                old = latest.get(index)
                if old and (old["state"] == "done" or (old["state"] == "failed" and not stop_on_failure)):
                    had_failure |= old["state"] == "failed"
                    continue
                if (output / "STOP").exists():
                    state.update(state="stopped", ended_utc=utc_now())
                    write_json(state_path, state)
                    write_log(log, "STOP present. Queue paused between steps.")
                    return int(had_failure)
                entry = dict(index=index, type=step["type"], name=step.get("name", step.get("capture", step["type"])),
                             attempt=0 if old is None else old["attempt"] + 1, state="running",
                             started_utc=utc_now(), ended_utc=None, exit_code=None)
                try:
                    command = step_command(step, entry, state, output, plan_path.parent, pio, capture_names)
                except ValueError as exc:
                    write_log(log, str(exc))
                    command = None
                steps.append(entry)
                write_json(state_path, state)
                write_log(log, f"{index} {entry['type']} {entry['name']} attempt {entry['attempt']}: start")
                code = 1
                if command is not None:
                    try:
                        code = run_step(command, entry, output, log)
                    except OSError as exc:
                        write_log(log, f"Cannot start step runner: {exc}")
                receipt = step_receipt(output, entry)
                finish_entry(entry, receipt["exit_code"] if receipt else code, log,
                             ended=receipt["ended_utc"] if receipt else None)
                write_json(state_path, state)
                if entry["state"] == "interrupted":
                    state.update(state="interrupted", ended_utc=utc_now())
                    write_json(state_path, state)
                    return 130
                if entry["state"] == "failed":
                    had_failure = True
                    if stop_on_failure:
                        save_summary("failed", failed_path)
                        return 1
            save_summary("done", output / "queue-done.json")
            return int(had_failure)


def main(argv=None):
    argv = list(sys.argv[1:] if argv is None else argv)
    if argv[:1] == ["--run-step"]:
        _, output, index, attempt, *command = argv
        return finish_owned_step(Path(output), [int(index), int(attempt)], command)
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("plan", type=Path, help="JSON plan file")
    parser.add_argument("--out", type=Path, required=True, help="private queue output directory")
    parser.add_argument("--pio", help="PlatformIO executable, defaults to PIO or pio on PATH")
    parser.add_argument("--detach", action="store_true", help="start the queue in a separate process and print its PID")
    args = parser.parse_args(argv)
    try:
        plan_path, output = args.plan.resolve(), args.out.resolve()
        plan = load_plan(plan_path)
        pio = None
        if any(step["type"] == "upload" for step in plan["steps"]):
            pio = shutil.which(args.pio or os.environ.get("PIO") or "pio")
            require(pio is not None, "PlatformIO executable not found. Set --pio or PIO.")
            pio = str(Path(pio).resolve())
        output.mkdir(parents=True, exist_ok=True)
        if args.detach:
            command = [sys.executable, str(SCRIPT), str(plan_path), "--out", str(output)]
            if pio:
                command.extend(("--pio", pio))
            launch_detached(command, output)
            return 0
        return run_queue(plan, plan_path, output, pio)
    except (OSError, ValueError, TypeError, KeyError, LockBusy) as exc:
        print(f"Bench queue: {exc}", file=sys.stderr)
        return 2
    except KeyboardInterrupt:
        print("Bench queue interrupted. Run the same plan and output folder to resume.", file=sys.stderr)
        return 130


if __name__ == "__main__":
    raise SystemExit(main())
