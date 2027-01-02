# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""File operations shared by the study runners."""

from contextlib import contextmanager
import errno
import os
import shutil
import signal
import subprocess
import time


@contextmanager
def study_lock(path):
    """Hold an exclusive lock until the descriptor closes, including on process exit."""
    with path.open("a+b" if os.name == "nt" else "w") as lock:
        if os.name == "nt":
            import msvcrt

            lock.seek(0)
            try:
                msvcrt.locking(lock.fileno(), msvcrt.LK_NBLCK, 1)
            except OSError as error:
                if error.errno not in (errno.EACCES, errno.EAGAIN):
                    raise
                yield False
                return
        else:
            import fcntl

            try:
                fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
            except BlockingIOError:
                yield False
                return
        yield True


def lock_command(path, wait_s=None, lost=75):
    """The prefix that runs a command under a lock file: lockf on macOS and FreeBSD, flock on Linux. Both exit with `lost` after
    `wait_s` without the lock, and 75 is what lockf gives. Windows has neither, see study_lock."""
    if shutil.which("lockf"):
        if lost != 75:
            raise ValueError("lockf always exits with 75")
        return ["lockf", "-k", *(() if wait_s is None else ("-t", str(wait_s))), str(path)]
    return ["flock", *(() if wait_s is None else ("-w", str(wait_s), "-E", str(lost))), str(path)]


def replace(source, target, before_attempt=None):
    """Publish atomically. Windows readers can briefly deny a rename."""
    for delay in (0.02, 0.04, 0.08, 0.16, 0):
        if before_attempt is not None:
            before_attempt()
        try:
            source.replace(target)
        except PermissionError as error:
            if not delay or getattr(error, "winerror", None) not in (5, 32, 33):
                raise
            time.sleep(delay)
        else:
            return


def stop_process_tree(process):
    if os.name == "nt":
        if process.poll() is None:
            subprocess.run(["taskkill", "/PID", str(process.pid), "/T", "/F"],
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=10)
            process.kill()  # Also handle a root that exited during taskkill.
    else:
        try:
            os.killpg(process.pid, signal.SIGKILL)
        except ProcessLookupError:
            pass
