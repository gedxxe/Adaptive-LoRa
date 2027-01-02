# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2027 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Model parity, seam spacing and example generation for static TDMA."""

from dataclasses import replace
import json
import math
from pathlib import Path
import subprocess
import tempfile
import unittest

from tools import static_tdma_plan as tdma
from tools._host_compiler import host_binary, require_host_cxx
from tools.test_experiment_engine import SOURCES

ROOT = Path(__file__).resolve().parents[1]


def example(count):
    return json.loads((ROOT / f"tools/profiles/static-tdma-{count}.json").read_text(encoding="utf-8"))


class StaticTdmaPlanTests(unittest.TestCase):
    def test_records_match_the_model_before_selecting_a_cycle(self):
        cases = [tdma.read_inputs(example(count)) for count in (1, 8)]
        cases.extend([replace(cases[1], airtime_spacing=False, sync_ms=85000, tail_us=60000),
                      replace(cases[1], client_limit_us=23_400_000, sync_ms=150000,
                              period_weight=1, slot_weight=0, guard_us=45000)])
        with tempfile.TemporaryDirectory(prefix="static-tdma-") as folder:
            binary = host_binary(folder, "static_tdma")
            command = [require_host_cxx(), "-std=c++17", "-O2", "-Iinclude", "-Isrc",
                       "tools/static_tdma_plan_test.cpp", *SOURCES[1:], "-o", str(binary)]
            build = subprocess.run(command, cwd=ROOT, capture_output=True, text=True, timeout=120)
            self.assertEqual(build.returncode, 0, build.stderr)
            for plan in cases:
                with self.subTest(clients=len(plan.clients), sync_ms=plan.sync_ms):
                    fields = (len(plan.clients), plan.sync_ms / 1000, plan.period_weight, plan.slot_weight, plan.guard_us,
                              int(plan.airtime_spacing), plan.tail_us, plan.window_us, plan.gateway_limit_us,
                              plan.client_limit_us, plan.ceiling)
                    request = " ".join(map(str, fields)) + "\n" + "\n".join(
                        f"{c.period_ms / 1000} {c.sf}" for c in plan.clients)
                    model = subprocess.run([str(binary)], input=request, check=True, capture_output=True, text=True)
                    stride, *slots = model.stdout.splitlines()
                    self.assertEqual(int(stride), tdma.sync_stride(plan))
                    expected = [tuple(map(int, slot.split())) for slot in slots]
                    actual = [(f, p, round(at * 1e6)) for f, entries in enumerate(tdma.unwrapped(plan, 120))
                              for p, at in entries]
                    self.assertEqual(actual, expected)

    def test_cycle_capacity_shares_and_seam(self):
        for count in (1, 8, 30, 60, 128):
            with self.subTest(clients=count):
                raw = example(min(count, 8))
                if count > 8:
                    raw["clients"] = [{"id": i + 2, "report_ms": 60000 if i % 5 == 0 else 900000,
                                       "sf": 7 + i % 4} for i in range(count)]
                plan = tdma.read_inputs(raw)
                frames, errors, ratio = tdma.cycle(plan)
                self.assertGreaterEqual(ratio, 0.98)
                self.assertLessEqual(max(map(abs, errors)), 0.001)
                self.assertEqual(len(frames) % tdma.sync_stride(plan), 0)
                apart = tdma.slot_spacing(plan)
                seen = {}
                for f, frame in enumerate(frames * 2):
                    self.assertEqual(len({p for p, _ in frame}), len(frame))
                    for p, at in frame:
                        start = f * 7.5 + at
                        if p in seen:
                            previous_frame, previous, previous_us = seen[p]
                            self.assertGreaterEqual(start - previous + 1e-8, apart[p])
                            if previous_frame < len(frames) <= f:
                                actual_us = f * tdma.FRAME_US + round(at * 1e6) - previous_us
                                self.assertGreaterEqual(actual_us, math.ceil(apart[p] * 1e6))
                        seen[p] = (f, start, f * tdma.FRAME_US + round(at * 1e6))
                self.assertEqual(len(seen), count)
                if count == 8:
                    self.assertEqual(tdma.header(plan, frames),
                                     (ROOT / "include/static_tdma_plan.h").read_text(encoding="ascii"))

    def test_refuses_multiple_slots_and_checks_snr_thresholds(self):
        with self.assertRaisesRegex(ValueError, "one slot per Client"):
            tdma.read_inputs(example(8) | {"many_slots": True})
        self.assertEqual([tdma.initial_sf(snr, 0) for snr in (-4.5, -4.6, -7.1, -20)], [7, 8, 9, 10])
        self.assertEqual(tdma.initial_sf(-9.5, 3), 10)

    def test_queue_depth_changes_the_header_and_plan_hash(self):
        with self.assertRaisesRegex(ValueError, "queue_records must be 1 or 8"):
            tdma.read_inputs(example(8) | {"queue_records": 2})
        plan = tdma.read_inputs(example(1))
        frames, _, _ = tdma.cycle(plan)
        one = tdma.header(plan, frames)
        eight = tdma.header(replace(plan, queue_records=8), frames)
        self.assertIn("kQueueRecords = 1;", one)
        self.assertIn("kQueueRecords = 8;", eight)
        self.assertNotEqual(one.split("kHash[] = ")[1].splitlines()[0],
                            eight.split("kHash[] = ")[1].splitlines()[0])


if __name__ == "__main__":
    unittest.main()
