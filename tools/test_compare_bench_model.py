# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE

import math
import unittest
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from unittest.mock import patch

from tools import compare_bench_model as compare


class CompareBenchModelTest(unittest.TestCase):
    def test_independent_age_ratio_interval(self):
        host = [3, 5, 7]
        engine = [4, 4, 4, 4]
        ratio, lower, upper = compare.ratio_interval(host, engine, 1)
        # Only the host varies. Its log-mean standard error is 2 / (5 sqrt(3)).
        width = 4.3026527297 * 2 / (5 * math.sqrt(3))  # t_{2, 0.975}
        self.assertEqual(ratio, 1.25)
        self.assertAlmostEqual(lower, ratio * math.exp(-width))
        self.assertAlmostEqual(upper, ratio * math.exp(width))
        adjusted, adjusted_lower, adjusted_upper = compare.ratio_interval(host, engine, 10)
        self.assertEqual(adjusted, ratio)
        self.assertLess(adjusted_lower, lower)
        self.assertGreater(adjusted_upper, upper)
        self.assertEqual(compare.ratio_interval(host, [3, 4, 5], 1),
                         compare.ratio_interval(host, [5, 4, 3], 1))

    def test_window_and_disjoint_seed_ranges(self):
        with patch.object(compare, "bench", return_value=(2, 0.75)) as bench, \
             patch.object(compare, "model", return_value=(1.9, 0.8)) as model, \
             ThreadPoolExecutor(1) as pool:
            host, engine = compare.compare("bench", "engine", "128-60", 0, 3600, 2, 3, 100001, pool)
        self.assertEqual(host, ((2, 2), (0.75, 0.75)))
        self.assertEqual(engine, ((1.9, 1.9, 1.9), (0.8, 0.8, 0.8)))
        self.assertEqual([c.args[2:] for c in bench.call_args_list], [(1, 0, 3600), (2, 0, 3600)])
        self.assertEqual([c.args[2:] for c in model.call_args_list],
                         [(100001, 0, 3600), (100002, 0, 3600), (100003, 0, 3600)])

    def test_model_runs_the_rules_of_the_firmware(self):
        for name, durable in (("8-60s", "1"), ("8-60s-latest", "0")):
            options = {}

            def run(command, **_):
                scenario = Path(command[command.index("--scenario") + 1])
                options.update(line.split("=", 1) for line in scenario.read_text(encoding="ascii").splitlines())
                raise InterruptedError

            with self.subTest(name), patch.object(compare.subprocess, "run", run):
                with self.assertRaises(InterruptedError):
                    compare.model("engine", compare.SCENARIOS[name], 1, 0, 3600)
                self.assertEqual(options["rescue"], "3")  # Wire v11. The default of the engine is wire v10.
                self.assertEqual(options["hold_newest"], durable)
                self.assertEqual(options["count_refused"], durable)

    def test_delivery_matches_the_bench_weighting(self):
        rows = [{"delivered_distinct": "1", "generated": "2"},
                {"delivered_distinct": "0", "generated": "1"}]
        self.assertEqual(compare.mean_client_delivery(rows), 0.25)
