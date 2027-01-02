# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Queue tests with simulated commands and no serial ports."""
import contextlib
import io
import json
import os
from pathlib import Path
import signal
import subprocess
import sys
import tempfile
import time
import types
import unittest
from unittest.mock import patch

import bench_queue as queue


class Killed(BaseException):
    pass


class BenchQueueTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        # macOS hands out a temporary folder behind a symbolic link, and the queue resolves its paths.
        self.root = Path(self.temp.name).resolve()
        self.plan = self.root / "plan.json"
        self.out = self.root / "queue"
        self.steps = [dict(type="sleep", seconds=0),
                      dict(type="capture", name="test-run", gateway="FAKE_GATEWAY",
                           clients=["FAKE_CLIENT"], seconds=20, resets=["gateway@5"],
                           metadata="config.json", extra_args=[]),
                      dict(type="join", capture="test-run"),
                      dict(type="acceptance", capture="test-run")]
        self.write_plan()

    def write_plan(self, on_failure="stop"):
        self.plan.write_text(json.dumps(dict(on_failure=on_failure, steps=self.steps)), encoding="utf-8")

    def invoke(self):
        with contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()):
            return queue.main([str(self.plan), "--out", str(self.out)])

    def state(self):
        return json.loads((self.out / "queue-state.json").read_text(encoding="utf-8"))

    def test_resume_retries_capture_and_routes_join_and_acceptance_to_it(self):
        calls = []

        def command(args, entry, *_):
            calls.append(entry["index"])
            self.assertEqual(entry, self.state()["steps"][-1])
            if entry["type"] == "capture":
                run = Path(args[args.index("--out") + 1])
                run.mkdir()
                self.assertIn(str(self.root / "config.json"), args)
                self.assertIn("gateway@5", args)
                (run / "evidence.log").write_text(run.name, encoding="utf-8")
                if run.name == "test-run":
                    queue.write_json(run / "capture.json", dict(capture_schema=2, run_id=run.name, state="RUNNING"))
                    raise Killed
            if entry["type"] in ("join", "acceptance"):
                self.assertEqual(self.out / "test-run-retry1", Path(args[2]))
                if entry["type"] == "join":
                    Path(args[args.index("--out") + 1]).write_text("fake csv", encoding="utf-8")
                else:
                    self.assertEqual("fake csv", Path(args[3]).read_text(encoding="utf-8"))
            return 0

        with patch.object(queue, "run_step", side_effect=command):
            with self.assertRaises(Killed):
                self.invoke()
            self.assertEqual("running", self.state()["steps"][-1]["state"])
            self.assertEqual(0, self.invoke())
            self.assertEqual(0, self.invoke())
        self.assertEqual([0, 1, 1, 2, 3], calls)
        self.assertEqual("test-run", (self.out / "test-run" / "evidence.log").read_text(encoding="utf-8"))
        self.assertEqual(["done", "interrupted", "done", "done", "done"],
                         [entry["state"] for entry in self.state()["steps"]])
        self.assertTrue((self.out / "queue-done.json").is_file())
        self.assertIn("exit 0", (self.out / "queue.log").read_text(encoding="utf-8"))
        self.assertTrue((self.out / "queue-heartbeat.json").is_file())

    def test_stop_file_is_checked_between_steps_and_can_be_removed_to_resume(self):
        stop = self.out / "STOP"
        self.steps = self.steps[:1] * 2
        self.write_plan()

        def command(*_):
            stop.touch()
            return 0

        with patch.object(queue, "run_step", side_effect=command) as run:
            self.assertEqual(0, self.invoke())
            self.assertEqual(1, run.call_count)
            self.assertFalse((self.out / "queue-done.json").exists())
        stop.unlink()
        self.assertEqual("stopped", self.state()["state"])
        with patch.object(queue, "run_step", return_value=0) as run:
            self.assertEqual(0, self.invoke())
            self.assertEqual(1, run.call_count)
            self.assertEqual(1, run.call_args.args[1]["index"])

    def test_interrupted_capture_is_retried_even_with_continue_policy(self):
        self.steps = self.steps[1:2]
        self.write_plan(on_failure="continue")
        with patch.object(queue, "run_step", side_effect=[130, 0]) as run:
            self.assertEqual(130, self.invoke())
            self.assertEqual("interrupted", self.state()["steps"][-1]["state"])
            self.assertEqual(0, self.invoke())
            self.assertEqual(2, run.call_count)
        self.assertEqual(["test-run", "test-run-retry1"], [entry["capture_dir"] for entry in self.state()["steps"]])

    def test_interrupted_sleep_is_retried_even_with_continue_policy(self):
        self.steps = [dict(type="sleep", seconds=1), dict(type="sleep", seconds=2)]
        self.write_plan(on_failure="continue")
        with patch.object(queue, "run_step", side_effect=[130, 0, 0]) as run:
            self.assertEqual(130, self.invoke())
            self.assertEqual(["interrupted"], [entry["state"] for entry in self.state()["steps"]])
            self.assertEqual(0, self.invoke())
        self.assertEqual([["1"], ["1"], ["2"]], [call.args[0] for call in run.call_args_list])

    def test_resume_keeps_a_finalized_capture_without_a_runner_receipt(self):
        self.steps = self.steps[1:2]
        self.write_plan()

        def lose_runner_after_capture(_command, entry, *_):
            run = self.out / entry["capture_dir"]
            run.mkdir()
            queue.write_json(run / "capture.json", dict(capture_schema=2, run_id=run.name, state="COMPLETE",
                                                       errors=[], unjoined_workers=[], ended_utc=queue.utc_now()))
            raise Killed

        with patch.object(queue, "run_step", side_effect=lose_runner_after_capture), self.assertRaises(Killed):
            self.invoke()
        with patch.object(queue, "run_step", return_value=0) as run:
            self.assertEqual(0, self.invoke())
            run.assert_not_called()
        self.assertEqual([("test-run", "done")], [(entry["capture_dir"], entry["state"])
                                                 for entry in self.state()["steps"]])

    def test_queue_kill_leaves_a_live_command_that_resume_adopts(self):
        self.steps = [self.steps[1]]
        self.write_plan()
        release = self.root / "release"
        # The launcher replaces only the capture script. The queue, child runner,
        # process termination, locking, and receipt are the real implementations.
        launcher = self.root / "launcher.py"
        launcher.write_text(
            "from pathlib import Path\nimport sys\n"
            f"sys.path.insert(0, {str(queue.TOOLS)!r})\n"
            "import bench_queue\nbench_queue.TOOLS = Path(__file__).parent\n"
            "raise SystemExit(bench_queue.main())\n", encoding="utf-8")
        (self.root / "capture_bench.py").write_text(
            "from pathlib import Path\nimport sys, time\n"
            "out = Path(sys.argv[sys.argv.index('--out') + 1])\nout.mkdir()\n"
            "(out / 'writing').touch()\nrelease = Path(__file__).with_name('release')\n"
            "deadline = time.monotonic() + 20\n"
            "while not release.exists() and time.monotonic() < deadline: time.sleep(0.02)\n"
            "raise SystemExit(0 if release.exists() else 7)\n", encoding="utf-8")
        command = [sys.executable, str(launcher), str(self.plan), "--out", str(self.out)]
        processes = []

        def wait_until(predicate):
            deadline = time.monotonic() + 10
            while not predicate():
                self.assertLess(time.monotonic(), deadline, "timed out waiting for queue evidence")
                time.sleep(0.02)

        try:
            first = subprocess.Popen(command, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            processes.append(first)
            wait_until((self.out / "test-run" / "writing").exists)
            heartbeat = json.loads((self.out / "queue-heartbeat.json").read_text(encoding="utf-8"))
            os.kill(heartbeat["pid"], signal.SIGTERM if os.name == "nt" else signal.SIGKILL)
            self.assertNotEqual(0, first.wait(timeout=10))
            resume = subprocess.Popen(command, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            processes.append(resume)
            wait_until(lambda: b"Recovering the previous step" in (self.out / "queue.log").read_bytes())
            self.assertEqual("running", self.state()["steps"][0]["state"])
            release.touch()
            self.assertEqual(0, resume.wait(timeout=10))
            self.assertEqual(["done"], [entry["state"] for entry in self.state()["steps"]])
            self.assertFalse((self.out / "test-run-retry1").exists())
        finally:
            release.touch()
            for process in processes:
                if process.poll() is None:
                    try:
                        process.wait(timeout=5)
                    except subprocess.TimeoutExpired:
                        process.kill()
                        process.wait(timeout=5)

    def test_failed_step_writes_summary_and_plan_edits_are_refused(self):
        with patch.object(queue, "run_step", return_value=7) as run:
            self.assertEqual(1, self.invoke())
            self.assertEqual(1, run.call_count)
            failure = json.loads((self.out / "queue-failed.json").read_text(encoding="utf-8"))
            self.assertEqual(7, failure["steps"][0]["exit_code"])
            self.steps[0]["seconds"] = 1
            self.write_plan()
            self.assertEqual(2, self.invoke())
            self.assertEqual(1, run.call_count)

    def test_detach_retries_without_breakaway_and_prints_pid(self):
        self.out.mkdir()
        flags = dict(CREATE_BREAKAWAY_FROM_JOB=0x1000000, DETACHED_PROCESS=8, CREATE_NEW_PROCESS_GROUP=512)
        with patch.object(queue, "IS_WINDOWS", True), \
                patch.object(subprocess, "CREATE_BREAKAWAY_FROM_JOB", flags["CREATE_BREAKAWAY_FROM_JOB"], create=True), \
                patch.object(subprocess, "DETACHED_PROCESS", flags["DETACHED_PROCESS"], create=True), \
                patch.object(subprocess, "CREATE_NEW_PROCESS_GROUP", flags["CREATE_NEW_PROCESS_GROUP"], create=True), \
                patch.object(subprocess, "Popen", side_effect=[OSError("job limits"), types.SimpleNamespace(pid=987)]) as launch, \
                contextlib.redirect_stdout(io.StringIO()) as out, contextlib.redirect_stderr(io.StringIO()) as err:
            queue.launch_detached([sys.executable, "bench_queue.py"], self.out)
        self.assertEqual([0x1000208, 520], [call.kwargs["creationflags"] for call in launch.call_args_list])
        self.assertTrue(all(call.kwargs["close_fds"] for call in launch.call_args_list))
        self.assertIn("987", out.getvalue())
        self.assertIn("job may kill", err.getvalue())
