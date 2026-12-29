# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
import tempfile
import unittest
from pathlib import Path

import stack_report


class StackReportTests(unittest.TestCase):
    SAMPLE = (
        "src/app/payload_queue.cpp:41:14:adaptive_lora::PayloadQueue::submit(const uint8_t*, size_t, uint64_t)\t176\tstatic\n"
        "src/app/firmware_runtime.cpp:9:6:void adaptive_lora::FirmwareRuntime::status()\t1024\tstatic\n"
        "src/app/x.cpp:1:1:f()\t48\tdynamic,bounded\n"
        "not a frame line\n"
    )

    def test_parse_reads_source_function_size_and_kind(self):
        frames = stack_report.parse(self.SAMPLE)
        self.assertEqual(3, len(frames))
        self.assertEqual(("src/app/payload_queue.cpp",
                          "adaptive_lora::PayloadQueue::submit(const uint8_t*, size_t, uint64_t)", 176, "static"),
                         frames[0])
        self.assertEqual("dynamic,bounded", frames[2][3])

    def test_report_orders_by_size_and_lists_frames_that_are_not_static(self):
        text = stack_report.report(stack_report.parse(self.SAMPLE), top=2)
        lines = text.splitlines()
        self.assertEqual("frames=3 largest=1024", lines[0])
        self.assertIn("firmware_runtime.cpp", lines[1])
        self.assertIn("payload_queue.cpp", lines[2])
        self.assertIn("not_static=1", text)
        self.assertTrue(text.rstrip().endswith("x.cpp: f()"))

    def test_project_frames_skip_library_and_framework_files(self):
        with tempfile.TemporaryDirectory() as folder:
            build = Path(folder)
            own = build / "src" / "app"
            own.mkdir(parents=True)
            (own / "a.su").write_text(self.SAMPLE, encoding="utf-8")
            library = build / "lib" / "RadioLib"
            library.mkdir(parents=True)
            (library / "b.su").write_text("lib.cpp:1:1:g()\t9999\tstatic\n", encoding="utf-8")
            frames = stack_report.project_frames(build)
            self.assertEqual(3, len(frames))
            self.assertNotIn(9999, [f[2] for f in frames])
            self.assertEqual(1, stack_report.main([str(Path(folder) / "missing")]))


if __name__ == "__main__":
    unittest.main()
