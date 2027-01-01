# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Compile and exercise the MODEL engine through its public CLI."""

import csv
import itertools
import math
from pathlib import Path
import random
import re
import statistics
import subprocess
import tempfile
import unittest

from tools._host_compiler import host_binary, require_host_cxx


ROOT = Path(__file__).resolve().parents[1]
CONTRACT = ROOT / "tools/experiments/engine/README.md"
SOURCES = (
    "tools/experiments/engine/lora_experiment.cpp",
    "src/app/adr_policy.cpp",
    "src/common/protocol/freshness_scheduler.cpp",
    "src/common/protocol/multiclient_protocol.cpp",
    "src/common/protocol/frame_codec.cpp",
    "src/common/radio/airtime_accountant.cpp",
)
TIMING = {"select_us_mean", "select_us_max", "wall_s"}
RUN_RATIOS = (
    "app_delivery_ratio", "pdr", "first_attempt_success", "retx_airtime_share",
    "deadline_miss_ratio", "time_over_deadline",
)


def contract_columns(doc):
    columns = doc.split("### Output columns\n", 1)[1].split("in file order", 1)[1].split("\n### ", 1)[0]
    run, clients = columns.split("`clients.csv` columns:", 1)
    return tuple(re.findall(r"`([a-z][a-z_0-9]*)`", text) for text in (run, clients))


def contract_policies(doc):
    text = doc.split("\nSF policies:", 1)[1].split("## Model assumptions", 1)[0]
    sf, access = text.split("\nAccess policies:", 1)
    return tuple(re.findall(r"`([A-Z][A-Z_0-9]+)`", group) for group in (sf, access))


def build_engine(directory):
    binary = host_binary(directory, "lora_experiment")
    build = [require_host_cxx(), "-std=c++17", "-O2", "-Wall", "-Wextra", "-Werror", "-Iinclude", "-Isrc", *SOURCES,
             "-o", str(binary)]
    result = subprocess.run(build, cwd=ROOT, text=True, capture_output=True, timeout=120)
    if result.returncode:
        raise RuntimeError(f"Host compiler exited {result.returncode}\n{result.stdout}{result.stderr}")
    return binary


class ExperimentEngine(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        work = tempfile.TemporaryDirectory(prefix="exp-engine-")
        cls.addClassCleanup(work.cleanup)
        cls.work = Path(work.name)
        cls.binary = build_engine(cls.work)
        document = CONTRACT.read_text(encoding="utf-8")
        cls.headers = contract_columns(document)
        cls.sf_policies, cls.access_policies = contract_policies(document)

    def cli(self, *args):
        return subprocess.run([str(self.binary), *args], cwd=ROOT, text=True, capture_output=True, timeout=45)

    def invoke(self, scenario, sf="FIXED_LINK", access="ROTATION", seed=1):
        output = Path(tempfile.mkdtemp(dir=self.work))
        path = self.work / "scenario.txt"
        if isinstance(scenario, dict):
            scenario = "".join(f"{key}={value}\n" for key, value in scenario.items())
        path.write_text(scenario, encoding="utf-8")
        result = self.cli("--scenario", str(path), "--sf-policy", sf, "--access", access,
                          "--seed", str(seed), "--out", str(output))
        return result, output

    def run_model(self, scenario, **options):
        result, output = self.invoke(scenario, **options)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.stderr, "")
        with (output / "run.csv").open(encoding="ascii", newline="") as stream:
            rows = list(csv.DictReader(stream))
        self.assertEqual(len(rows), 1)
        with (output / "clients.csv").open(encoding="ascii", newline="") as stream:
            clients = list(csv.DictReader(stream))
        return rows[0], clients, output

    def test_span_queue_matches_firmware(self):
        for turns in (4, 1):  # The firmware, and the candidate of iteration 099.
            with self.subTest(turns=turns):
                binary = host_binary(self.work, f"queue_agreement_{turns}")
                # The harness uses assert for both actions and checks.
                command = [require_host_cxx(), "-std=c++17", "-O2", "-UNDEBUG", "-Wall", "-Wextra", "-Werror",
                           f"-DADAPTIVE_LORA_HELD_TURNS={turns}",
                           "-Iinclude", "-Isrc", "tools/experiments/engine/queue_agreement_test.cpp",
                           "src/app/payload_queue.cpp", *SOURCES[1:], "-o", str(binary)]
                build = subprocess.run(command, cwd=ROOT, capture_output=True, text=True, timeout=120)
                self.assertEqual(build.returncode, 0, build.stderr)
                run = subprocess.run([str(binary)], cwd=ROOT, capture_output=True, text=True, timeout=15)
                self.assertEqual(run.returncode, 0, run.stdout + run.stderr)

    def test_dense_calendar_launches_within_the_guard_that_it_pays(self):
        binary = host_binary(self.work, "calendar_launch")
        command = [require_host_cxx(), "-std=c++17", "-O2", "-Wall", "-Wextra", "-Werror", "-Iinclude", "-Isrc",
                   "tools/experiments/engine/calendar_launch_test.cpp", *SOURCES[1:], "-o", str(binary)]
        build = subprocess.run(command, cwd=ROOT, capture_output=True, text=True, timeout=120)
        self.assertEqual(build.returncode, 0, build.stderr)
        run = subprocess.run([str(binary)], cwd=ROOT, capture_output=True, text=True, timeout=15)
        self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
        # A whole run: 9 of 10 syncs are lost, so late Clients stand next to others that heard the last one.
        base = {"frame_format": "v8", "clients": 32, "hours": 24, "rf": "homogeneous:60", "fading_db": 0, "trace": 1, "period_mix": "fixed:60",
                "fixed_dense": 1, "fixed_repeats": 15, "fixed_sync_s": 120, "fixed_hold_s": 7200, "control_loss": 0.9, "clock_drift_ppm": 16}
        def counts(**more):
            _, _, output = self.run_model(base | more, access="FIXED_TDMA")
            with (output / "frames.csv").open(encoding="ascii", newline="") as stream:
                rows = list(csv.DictReader(stream))
            return [sum(int(row[key]) for row in rows) for key in ("launch_misses", "data_tx", "data_rx_ok")]
        self.assertGreater(counts(fixed_guard_us=230400)[0], 0)
        missed, sent, received = counts(fixed_guard_us=230400, fixed_launch=1)
        self.assertEqual((missed, sent), (0, received))

    def test_cli_and_contract_columns(self):
        header = self.cli("--header")
        self.assertEqual(header.returncode, 0, header.stderr)
        self.assertEqual(header.stdout.splitlines(), [",".join(fields) for fields in self.headers])
        listing = self.cli("--list")
        self.assertEqual(listing.returncode, 0, listing.stderr)
        sf = [f"sf:{p},{'adapted' if p.startswith('FIXED_') else 'production'}" for p in self.sf_policies]
        classes = dict.fromkeys(
            ("MAX_AGE", "EDF_DEADLINE", "MAX_NORM_AGE", "ALOHA", "MW_PERIOD", "WF_SILENT_LOSS",
             "ROTATION_IDLE_EXEMPT", "FRESHNESS_IDLE_EXEMPT"), "adapted")
        classes.update(dict.fromkeys(
            ("LRP_SKIP", "QUEUE_GREEDY", "FRESHNESS_SILENT_LIMIT", "FIXED_TDMA",
             "DUTY_WINDOW", "DUTY_CALENDAR", "DUTY_ADR_CALENDAR"), "inspired"))
        access = [f"access:{p},{classes.get(p, 'production')}" for p in self.access_policies]
        self.assertEqual(listing.stdout.splitlines(), sf + access)
        run, clients, output = self.run_model("# default scenario\n")
        self.assertEqual(list(run), self.headers[0])
        self.assertEqual(list(clients[0]), self.headers[1])
        self.assertEqual(len(clients), 16)
        self.assertEqual(run["hours"], "24")
        self.assertEqual(run["evidence"], "MODEL")
        self.assertEqual(run["energy_client_mj_per_h"], "")
        self.assertEqual({f.name for f in output.iterdir()}, {"run.csv", "clients.csv"})

    def test_invalid_scenarios_name_the_key_and_exit_two(self):
        invalid = (
            ("unknown", "unknown=1"), ("clients", "clients=1\nclients=2"),
            ("clients", "clients=0"), ("clients", "clients=129"), ("clients", "clients=2x"),
            ("hours", "hours=0.99"), ("hours", "hours=721"), ("hours", "hours=inf"),
            ("warmup_fraction", "warmup_fraction=0.51"), ("warmup_fraction", "warmup_fraction=-0.1"),
            ("payload_ceiling", "payload_ceiling=65"), ("payload", "payload=uniform:2:33"),
            ("control_loss", "control_loss=0.91"), ("control_loss", "control_loss=nan"),
            ("data_loss", "data_loss=0.91"), ("fading_db", "fading_db=-1"), ("decode_width_db", "decode_width_db=0"),
            ("threshold_shift_db", "threshold_shift_db=21"), ("length_loss", "length_loss=2"),
            ("interference_share", "interference_share=0.91"), ("interference_burst_s", "interference_burst_s=0"), ("interference_where", "interference_where=4"),
            ("interference_capture_db", "interference_capture_db=61"), ("interference_exponent", "interference_exponent=0.9"),
            ("even_phases", "even_phases=1\ntraffic=poisson"), ("fixed_sync_s", "fixed_sync_s=60"),
            ("data_loss", "data_loss=0.1\ndata_loss=0.1"), ("x_data_loss", "x_data_loss=0.1"),
            ("margin", "frame_format=v9\nmargin=2"), ("rescue", "frame_format=v9\nrescue=7"), ("drain", "frame_format=v10\ndrain=2"),
            ("list", "frame_format=v8\nlist=1"),
            ("clock_drift_ppm", "clock_drift_ppm=501"), ("timing_jitter_us", "timing_jitter_us=100001"),
            ("model_duty_ppm", "model_duty_ppm=5000"),
            ("model_duty_ppm", "profile=MODEL_DUTY\nmodel_duty_ppm=1000001"),
            ("rf", "rf=sf_mix:0.4:0.3:0.2:0.2"), ("aloha_sf", "aloha_sf=11"), ("trace", "trace=2"),
        )
        for key, lines in invalid:
            with self.subTest(scenario=lines):
                result, output = self.invoke(lines)
                self.assertEqual(result.returncode, 2, result.stderr)
                self.assertEqual(len(result.stderr.splitlines()), 1)
                self.assertTrue(result.stderr.startswith(key + ":"), result.stderr)
                self.assertEqual(list(output.iterdir()), [])
        for name in (p for p in self.sf_policies if not p.startswith("FIXED_")):
            with self.subTest(sf=name):
                result, _ = self.invoke({}, sf=name, access="ALOHA")
                self.assertEqual(result.returncode, 2)
                self.assertEqual(result.stderr, "adaptive SF needs a scheduled access policy\n")

    def test_fixed_link_step_raises_the_sf_of_every_client_up_to_sf10(self):
        base = {"clients": 32, "hours": 1, "frame_format": "v8"}
        options = {"access": "FIXED_TDMA", "seed": 61}
        sf = {step: [int(c["final_sf"]) for c in self.run_model(dict(base, fixed_link_step=step), **options)[1]]
              for step in range(4)}
        self.assertEqual(set(sf[0]), {7, 8, 9, 10})
        for step in range(1, 4):
            self.assertEqual(sf[step], [min(10, value + step) for value in sf[0]])
        for policy, access in (("OUTER_LOOP", "ADAPTIVE"), ("FIXED_SF7", "FIXED_TDMA")):
            result, _ = self.invoke(dict(base, fixed_link_step=1), sf=policy, access=access)
            self.assertEqual(result.returncode, 2)
            self.assertTrue(result.stderr.startswith("fixed_link_step:"), result.stderr)
        result, _ = self.invoke(dict(base, fixed_link_step=4), **options)
        self.assertEqual(result.returncode, 2)

    def test_v8_policy_and_threshold_options(self):
        for key in ("v8_echo_flag", "v8_empty", "v8_silence_sf", "v8_span", "empty_reply"):
            with self.subTest(key=key):
                result, _ = self.invoke({"frame_format": "v8", key: 1}, access="ADAPTIVE", sf="OUTER_LOOP")
                self.assertEqual(result.returncode, 2, result.stderr)
                self.assertTrue(result.stderr.startswith(key + ":"))
        for key, options in (
            ("ADAPTIVE", {"access": "ADAPTIVE"}),
            ("OUTER_LOOP", {"sf": "OUTER_LOOP"}),
            ("FIXED_TDMA", {"access": "FIXED_TDMA"}),
        ):
            with self.subTest(key=key):
                result, _ = self.invoke({}, **options)
                self.assertEqual(result.returncode, 2, result.stderr)
                self.assertTrue(result.stderr.startswith(key + ":"))

        scenario = {"frame_format": "v8", "clients": 4, "hours": 1, "period_mix": "fixed:60",
                    "rf": "homogeneous:0", "trace": 1}
        options = {"sf": "OUTER_LOOP", "access": "ADAPTIVE"}
        _, _, normal = self.run_model(scenario, **options)
        _, _, zero = self.run_model(dict(scenario, v8_threshold_error=0), **options)
        low, _, _ = self.run_model(dict(scenario, v8_threshold_error=-4), **options)
        high, _, _ = self.run_model(dict(scenario, v8_threshold_error=4), **options)
        self.assertEqual((normal / "frames.csv").read_bytes(), (zero / "frames.csv").read_bytes())
        self.assertGreater(float(high["client_tx_s_per_h_mean"]), float(low["client_tx_s_per_h_mean"]))

    def test_v9_can_pause_under_half_percent_limit(self):
        scenario = {"frame_format": "v9", "clients": 16, "hours": 2, "trace": 1,
                    "profile": "MODEL_DUTY", "model_duty_ppm": 5000, "paced_duty": 1,
                    "tx_watchdog_reserve": 1, "rf": "homogeneous:15"}
        for extra in ({}, {"v9_frames_min": 16, "v9_frames_max": 16}):
            with self.subTest(extra=extra):
                row, _, output = self.run_model(scenario | extra, access="ADAPTIVE", sf="OUTER_LOOP")
                self.assertEqual(row["feasible"], "1")
                self.assertGreater(int(row["delivered_distinct"]), 0)
                with (output / "frames.csv").open(newline="", encoding="ascii") as stream:
                    beacons = [int(frame["frame"]) for frame in csv.DictReader(stream) if frame["beacon_tx"] == "1"]
                self.assertGreater(len(beacons), 2)
                self.assertTrue(all(b - a > 16 for a, b in zip(beacons, beacons[1:])))

    def test_v10_defaults_match_the_frozen_study_switches(self):
        options = {"access": "ADAPTIVE", "sf": "OUTER_LOOP"}
        scenario = {"clients": 16, "hours": 1, "trace": 1, "period_mix": "fixed:60",
                    "machine_power": "1:0:4:4:0", "power_detail": 1}
        _, _, current = self.run_model(scenario | {"frame_format": "v10"}, **options)
        _, _, frozen = self.run_model(scenario | {"frame_format": "v9", "margin": 1, "dead_span": 1,
                                                "list": 1, "irregular": 1, "rescue": 1}, **options)
        for name in ("frames.csv", "clients.csv", "power.csv", "power_clients.csv"):
            self.assertEqual((frozen / name).read_bytes(), (current / name).read_bytes(), name)

    def test_v9_study_options_change_the_model(self):
        scenario = {"frame_format": "v9", "clients": 128, "hours": 3, "trace": 1,
                    "profile": "MODEL_DUTY", "model_duty_ppm": 10000, "paced_duty": 1,
                    "tx_watchdog_reserve": 1, "period_mix": "two_class:60:900:0.2",
                    "rf": "sf_mix:0.55:0.25:0.15:0.05"}
        options = {"access": "ADAPTIVE", "sf": "OUTER_LOOP"}
        base, _, base_output = self.run_model(scenario, **options)
        labels = (
            ("order", {"v9_order": "request"}),
            ("open access", {"v9_open": 0}),
            ("minimum span", {"v9_frames_min": 16}),
            ("maximum span", {"v9_frames_max": 2}),
            ("announcements", {"v8_next_hint": 0}),
            ("outer loop", {"v8_outer_loop": 0}),
        )
        for label, change in labels:
            with self.subTest(option=label):
                row, _, out = self.run_model(scenario | change, **options)
                self.assertNotEqual(row["aoi_norm_mean"], base["aoi_norm_mean"])
                self.assertNotEqual((out / "frames.csv").read_bytes(), (base_output / "frames.csv").read_bytes())

    def test_v9_pacing_changes_startup_at_half_percent(self):
        scenario = {"frame_format": "v9", "clients": 16, "hours": 2, "trace": 1,
                    "profile": "MODEL_DUTY", "model_duty_ppm": 5000,
                    "tx_watchdog_reserve": 1}
        first_beacons = []
        for paced in (0, 1):
            _, _, output = self.run_model(scenario | {"paced_duty": paced}, access="ADAPTIVE", sf="OUTER_LOOP")
            with (output / "frames.csv").open(newline="", encoding="ascii") as stream:
                first_beacons.append(next(float(frame["time_s"]) for frame in csv.DictReader(stream)
                                          if frame["beacon_tx"] == "1"))
        self.assertLess(first_beacons[1], first_beacons[0])

    def test_each_packet_before_the_confirmation_needs_its_own_echo(self):
        # The new Client sends two records in one span and gets one echo. The other record comes again, once.
        scenario = {"frame_format": "v10", "clients": 1, "hours": 1, "warmup_fraction": 0, "duty_metrics": 1,
                    "period_mix": "fixed:30", "queue_depth": 8, "newest_first": 1, "profile": "MODEL_DUTY",
                    "model_duty_ppm": 10000, "paced_duty": 1, "tx_watchdog_reserve": 1, "rf": "homogeneous:20"}
        _, _, output = self.run_model(scenario, access="ADAPTIVE", sf="OUTER_LOOP")
        with (output / "duty.csv").open(newline="", encoding="ascii") as stream:
            self.assertEqual(next(csv.DictReader(stream))["duplicates"], "1")

    def test_interference_capture_place_and_dead_spans(self):
        # Development seeds, MODEL. One limit of 1 %, 32 Clients.
        scenario = {"frame_format": "v9", "clients": 32, "hours": 12, "profile": "MODEL_DUTY", "model_duty_ppm": 10000,
                    "tx_watchdog_reserve": 1, "paced_duty": 1, "period_mix": "two_class:60:900:0.2"}

        def age(seed=1, **change):
            row, _, _ = self.run_model(scenario | change, access="ADAPTIVE", sf="OUTER_LOOP", seed=seed)
            return float(row["aoi_norm_mean"])

        clear, all_lost = age(), age(interference_share=0.05)
        self.assertGreater(all_lost, clear)
        self.assertLess(age(interference_share=0.05, interference_capture_db=6), all_lost)
        for place in (1, 2):
            self.assertGreater(age(interference_share=0.05, interference_where=place), clear)
            self.assertLess(age(interference_share=0.05, interference_where=place), all_lost)
        rule = {"dead_span": 1}
        old = statistics.fmean(age(seed, interference_share=0.05) for seed in range(1, 6))
        new = statistics.fmean(age(seed, interference_share=0.05, **rule) for seed in range(1, 6))
        self.assertLess(new, 0.97 * old)
        # Random samples: an empty slot proves nothing, so no span counts as dead.
        self.assertEqual(age(traffic="poisson", **rule), age(traffic="poisson"))

    def test_v8_payload_must_hold_a_record_header(self):
        for payload in ("fixed:5", "uniform:5:32"):
            with self.subTest(payload=payload):
                result, _ = self.invoke({"frame_format": "v8", "payload": payload},
                                        access="ADAPTIVE", sf="OUTER_LOOP")
                self.assertEqual(result.returncode, 2)
                self.assertEqual(result.stderr, "payload: wire v8 records need at least 6 bytes\n")
        self.run_model({"frame_format": "v8", "payload": "fixed:6"}, access="ADAPTIVE", sf="OUTER_LOOP")
        self.run_model({"payload": "fixed:5"})

    def test_only_fixed_tdma_uses_the_first_v8_sync_slot(self):
        scenario = {"frame_format": "v8", "clients": 1, "hours": 1, "period_mix": "fixed:1",
                    "rf": "homogeneous:20", "trace": 1, "warmup_fraction": 0}
        arms = (("FIXED_TDMA", "FIXED_SF7", 0, "1"), ("FIXED_TDMA", "FIXED_SF7", 1, "1"),
                ("ADAPTIVE", "OUTER_LOOP", 0, "0"), ("ADAPTIVE", "FIXED_LINK", 0, "0"),
                ("ROTATION", "OUTER_LOOP", 0, "0"), ("ROTATION", "FIXED_LINK", 0, "0"))
        for access, sf, gated, transmitted in arms:
            with self.subTest(access=access, sf=sf, gated=gated):
                _, _, output = self.run_model(dict(scenario, v8_fixed_gated=gated), access=access, sf=sf)
                with (output / "frames.csv").open(encoding="ascii", newline="") as stream:
                    beacons = [r for r in csv.DictReader(stream) if r["beacon_tx"] == "1"]
                self.assertEqual(beacons[0]["data_tx"], transmitted)
                self.assertEqual(beacons[1]["data_tx"], "1")

    def test_fixed_tdma_keeps_its_calendar_between_duty_paced_beacons(self):
        scenario = {"frame_format": "v8", "clients": 1, "hours": 3, "period_mix": "fixed:1",
                    "rf": "homogeneous:20", "trace": 1, "warmup_fraction": 0}
        options = {"access": "FIXED_TDMA", "sf": "FIXED_SF7"}

        def trace(**settings):
            _, clients, out = self.run_model(dict(scenario, **settings), **options)
            with (out / "frames.csv").open(encoding="ascii", newline="") as stream:
                return list(csv.DictReader(stream)), clients[0]

        unlimited, _ = trace(control_loss=0.4)
        unlimited_gated, _ = trace(control_loss=0.4, v8_fixed_gated=1)
        self.assertEqual([r["beacon_tx"] for r in unlimited], [r["beacon_tx"] for r in unlimited_gated])
        self.assertGreater(sum(int(r["data_tx"]) for r in unlimited),
                           sum(int(r["data_tx"]) for r in unlimited_gated))

        duty = {"profile": "ID_920_923", "tx_watchdog_reserve": 1}
        free, client = trace(**duty)
        gated, _ = trace(**duty, v8_fixed_gated=1)
        beacon_times = [r["time_s"] for r in free if r["beacon_tx"] == "1"]
        self.assertEqual(beacon_times, [r["time_s"] for r in gated if r["beacon_tx"] == "1"])
        self.assertTrue(beacon_times)
        between = [r for r in free if r["beacon_tx"] == "0" and int(r["data_tx"])]
        self.assertTrue(between)
        self.assertGreater(float(between[0]["time_s"]), float(beacon_times[0]))
        self.assertFalse(any(r["beacon_tx"] == "0" and int(r["data_tx"]) for r in gated))
        self.assertGreater(sum(int(r["data_tx"]) for r in free), sum(int(r["data_tx"]) for r in gated))
        sends = [float(r["time_s"]) for r in free if int(r["data_tx"])]
        self.assertTrue(all(sum(t <= at < t + 3600 for at in sends) * 0.143616 <= 36 for t in sends))
        self.assertGreater(float(client["tx_s_per_h"]), 0)

        limited_loss, _ = trace(**duty, control_loss=0.4)
        gated_loss, _ = trace(**duty, control_loss=0.4, v8_fixed_gated=1)
        pairs = list(zip(limited_loss, gated_loss, strict=True))
        missed = []
        for i, (new, old) in enumerate(pairs):
            if float(new["time_s"]) > 4000 and old["beacon_tx"] == "1" and old["data_tx"] == "0":
                missed.append(i)
        self.assertTrue(missed)
        # A Client that misses a sync keeps its calendar from an older one.
        self.assertTrue(any(row["data_tx"] == "1" for i in missed for row in limited_loss[i:i + 5]))
        sends = [float(r["time_s"]) for r in limited_loss if int(r["data_tx"])]
        self.assertTrue(all(sum(t <= at < t + 3600 for at in sends) * 0.143616 <= 36 for t in sends))

    def handshake_pairs(self):
        for sf, access in itertools.product(self.sf_policies, self.access_policies):
            if sf == "OUTER_LOOP" or access in ("ADAPTIVE", "FIXED_TDMA"):
                continue
            fixed = sf.startswith("FIXED_")
            if not fixed and access in ("ALOHA", "DUTY_WINDOW", "DUTY_CALENDAR"):
                continue
            if fixed and access == "DUTY_ADR_CALENDAR":
                continue
            yield sf, access

    def test_determinism_and_common_random_numbers_across_every_policy_pair(self):
        scenario = {"clients": 5, "hours": 1, "traffic": "bursty", "burst_rate_factor": 3,
                    "burst_on_s": 90, "burst_off_s": 120, "period_mix": "log_uniform:40:200",
                    "payload": "uniform:8:32", "link_dynamics": "random_walk:2", "loss": "gilbert:0.1:0.3:4",
                    "blockage": "temporary:5:100:6", "control_loss": 0.2, "gateway_restarts": "at:0.31,0.7",
                    "client_restarts": "rate:24", "clock_drift_ppm": 230, "timing_jitter_us": 900, "trace": 1}
        a, nodes, first = self.run_model(scenario, sf="MARGIN_KALMAN", access="FRESHNESS", seed=137)
        _, _, second = self.run_model(scenario, sf="MARGIN_KALMAN", access="FRESHNESS", seed=137)
        for name in ("clients.csv", "frames.csv"):
            self.assertEqual((first / name).read_bytes(), (second / name).read_bytes())
        keep = [i for i, field in enumerate(self.headers[0]) if field not in TIMING]
        for row, repeat in zip((first / "run.csv").read_bytes().splitlines(keepends=True),
                               (second / "run.csv").read_bytes().splitlines(keepends=True), strict=True):
            self.assertEqual([row.split(b",")[i] for i in keep], [repeat.split(b",")[i] for i in keep])

        scenario["trace"] = 0
        pairs = [(*pair, "handshake") for pair in self.handshake_pairs()]
        pairs += [(sf, access, "v8") for sf in self.sf_policies for access in ("ROTATION", "FRESHNESS", "ADAPTIVE")]
        pairs += [(sf, "FIXED_TDMA", "v8") for sf in self.sf_policies if sf.startswith("FIXED_")]
        for sf, access, frame_format in pairs:
            scenario["frame_format"] = frame_format
            with self.subTest(sf=sf, access=access):
                other, client_rows, _ = self.run_model(scenario, sf=sf, access=access, seed=137)
                for key in ("generated", "offered_samples_per_h", "offered_bytes_per_h"):
                    self.assertEqual(other[key], a[key])
                self.assertEqual([row["generated"] for row in client_rows], [row["generated"] for row in nodes])

    def test_conservation_and_bounds_on_twenty_scenarios(self):
        rng = random.Random(59)
        for case in range(20):
            n, hours, warmup = rng.randint(1, 13), rng.randint(1, 3), rng.choice([0, 0.2, 0.5])
            scenario = {"clients": n, "hours": hours, "warmup_fraction": warmup,
                        "profile": rng.choice(["US_FCC_15_249", "ID_920_923", "MODEL_DUTY"]),
                        "traffic": rng.choice(["periodic", "poisson", "bursty"]),
                        "period_mix": rng.choice(["two_class:60:900:0.2", "fixed:97", "log_uniform:45:909"]),
                        "deadline_mix": "classes:1.2:3.2:0.55", "payload": "uniform:1:64", "payload_ceiling": 64,
                        "rf": rng.choice(["homogeneous:8", "sf_mix:0.4:0.3:0.2:0.1"]),
                        "blockage": rng.choice(["none", "prolonged:0.4:0.3:0.25:8", "temporary:2:75:5"]),
                        "control_loss": rng.choice([0, 0.15, 0.6]), "gateway_restarts": "at:0.75",
                        "client_restarts": "rate:9"}
            if scenario["profile"] == "MODEL_DUTY":
                scenario["model_duty_ppm"] = rng.choice([1, 10000, 1000000])
            if scenario["traffic"] == "bursty":
                scenario.update(burst_rate_factor=4, burst_on_s=75, burst_off_s=60)
            sf, access = rng.choice(list(self.handshake_pairs()))
            with self.subTest(case=case, scenario=scenario, sf=sf, access=access):
                row, clients, _ = self.run_model(scenario, seed=case + 1000, sf=sf, access=access)
                self.assertEqual(len(clients), n)
                self.assertLessEqual(int(row["delivered_distinct"]), int(row["generated"]))
                self.assertLessEqual(int(row["data_rx_ok"]), int(row["data_tx"]))
                self.assertIn(int(row["starved_clients"]), range(n + 1))
                for field in ("generated", "delivered_distinct"):
                    self.assertEqual(sum(int(c[field]) for c in clients), int(row[field]))
                for field in ("aoi_mean_s", "aoi_norm_mean"):
                    self.assertAlmostEqual(statistics.mean(float(c[field]) for c in clients), float(row[field]), delta=1e-7)
                self.assertAlmostEqual(statistics.mean(float(c["tx_s_per_h"]) for c in clients),
                                       float(row["client_tx_s_per_h_mean"]), delta=1e-8)
                self.assertAlmostEqual(sum(int(c["sf_changes"]) for c in clients) / (n * hours * (1 - warmup)),
                                       float(row["sf_changes_per_client_h"]), delta=1e-9)
                for field in RUN_RATIOS:
                    if row[field]:
                        self.assertTrue(0 <= float(row[field]) <= 1, (field, row[field]))
                for field in ("jain_delivery", "jain_norm_aoi"):
                    self.assertTrue(0 < float(row[field]) <= 1, (field, row[field]))
                for client in clients:
                    self.assertLessEqual(int(client["delivered_distinct"]), int(client["generated"]))
                    for field in ("app_delivery_ratio", "deadline_miss_ratio"):
                        if client[field]:
                            self.assertTrue(0 <= float(client[field]) <= 1, (field, client[field]))
                for record in (row, *clients):
                    for field, value in record.items():
                        if value and field not in {"evidence", "engine_version", "scenario_hash", "sf_policy", "access"}:
                            self.assertTrue(math.isfinite(float(value)), (field, value))

    def test_feasible_flag_follows_the_firmware_start_check(self):
        # 0.1 % of an hour cannot hold one worst-case frame of eight Clients, so
        # the firmware refuses the network at start; 1 % can. ALOHA has no frames.
        refused = {"clients": 16, "hours": 1, "profile": "MODEL_DUTY", "model_duty_ppm": 1000}
        row, _, _ = self.run_model(refused, sf="FIXED_LINK", access="ROTATION")
        self.assertEqual(row["feasible"], "0")
        self.assertEqual(float(row["frames_sent_per_h"]), 0.0)
        row, _, _ = self.run_model(refused, sf="FIXED_LINK", access="ALOHA")
        self.assertEqual(row["feasible"], "1")
        row, _, _ = self.run_model({"clients": 16, "hours": 1, "profile": "ID_920_923"}, sf="FIXED_LINK",
                                   access="ROTATION")
        self.assertEqual(row["feasible"], "1")

    def test_policy_sanity_on_a_clear_single_client_link(self):
        # Seed 1 generates its twelfth sample at 3584.531 s and schedules it
        # for ALOHA at 3817.358 s. Observe both events before sample 13 at 3884.531 s.
        scenario = {"clients": 1, "hours": 1.079, "warmup_fraction": 0, "period_mix": "fixed:300", "rf": "homogeneous:20"}
        for sf, access in self.handshake_pairs():
            if sf != "FIXED_SF7":
                continue
            with self.subTest(access=access):
                row, _, _ = self.run_model(scenario, sf=sf, access=access)
                self.assertEqual(int(row["generated"]), 12)
                self.assertEqual(row["delivered_distinct"], row["generated"])
        sf7, _, _ = self.run_model(scenario, sf="FIXED_SF7")
        sf10, _, _ = self.run_model(scenario, sf="FIXED_SF10")
        self.assertAlmostEqual(float(sf7["app_delivery_ratio"]), float(sf10["app_delivery_ratio"]), delta=0.01)
        obstructed, _, _ = self.run_model(dict(scenario, control_loss=0.9), sf="FIXED_SF7")
        self.assertLess(float(obstructed["app_delivery_ratio"]), float(sf7["app_delivery_ratio"]))

    def test_aloha_does_not_count_a_launch_after_the_horizon(self):
        scenario = {"clients": 1, "hours": 1, "warmup_fraction": 0, "period_mix": "fixed:300", "rf": "homogeneous:20"}
        row, _, _ = self.run_model(scenario, sf="FIXED_SF7", access="ALOHA")
        self.assertEqual(row["generated"], "12")
        self.assertEqual(row["data_tx"], "11")
        self.assertEqual(row["delivered_distinct"], "11")

    def test_wire_v7_does_not_request_after_losing_power(self):
        scenario = {"clients": 2, "hours": 1, "warmup_fraction": 0, "period_mix": "fixed:1",
                    "rf": "homogeneous:20", "trace": 1}
        for access in ("ROTATION", "FRESHNESS"):
            with self.subTest(access=access):
                requests = []
                for absent in ("none", f"1:{16 / 3600}"):
                    _, _, output = self.run_model(dict(scenario, absent_clients=absent),
                                                   access=access, sf="FIXED_SF7")
                    with (output / "frames.csv").open(encoding="ascii", newline="") as stream:
                        frame = list(csv.DictReader(stream))[1]
                    requests.append(int(frame["requests"]))
                self.assertEqual(requests, [2, 1])

    def test_aloha_delay_can_be_zero_and_defaults_to_a_period(self):
        scenario = {"clients": 1, "hours": 1, "warmup_fraction": 0, "period_mix": "fixed:300",
                    "rf": "homogeneous:20"}
        options = {"sf": "FIXED_SF7", "access": "ALOHA"}
        default, _, _ = self.run_model(scenario, **options)
        period, _, _ = self.run_model(dict(scenario, aloha_delay_max_s="period"), **options)
        immediate, _, _ = self.run_model(dict(scenario, aloha_delay_max_s=0), **options)
        self.assertEqual(default["data_tx"], period["data_tx"])
        self.assertEqual(period["data_tx"], "11")
        self.assertEqual(immediate["data_tx"], "12")
        rejected, _ = self.invoke(dict(scenario, aloha_delay_max_s=-1), **options)
        self.assertEqual(rejected.returncode, 2)
        self.assertIn("aloha_delay_max_s", rejected.stderr)

    def test_aloha_repeats_a_sample_until_a_newer_one_replaces_it(self):
        scenario = {"clients": 1, "hours": 2, "warmup_fraction": 0, "rf": "homogeneous:20", "aloha_delay_max_s": 0,
                    "duty_metrics": 1}
        options = {"sf": "FIXED_SF7", "access": "ALOHA"}
        for period, sends, expected in ((300, 1, 1), (300, 3, 3), (100, 3, 2)):
            with self.subTest(period=period, sends=sends):
                row, _, output = self.run_model(
                    dict(scenario, period_mix=f"fixed:{period}", aloha_sends=sends, aloha_gap_s=60), **options)
                samples = int(row["generated"])
                # The end of the run can cut the repeats of the last sample.
                self.assertAlmostEqual(int(row["data_tx"]), expected * samples, delta=expected - 1)
                self.assertEqual(int(row["delivered_distinct"]), samples)
                with (output / "duty.csv").open(encoding="ascii", newline="") as stream:
                    duplicates = int(next(csv.DictReader(stream))["duplicates"])
                self.assertEqual(duplicates, int(row["data_rx_ok"]) - samples)
        loaded = dict(scenario, clients=64, hours=12, period_mix="fixed:900", rf="homogeneous:0", aloha_delay_max_s=20)
        once, repeated = (self.run_model(dict(loaded, aloha_sends=n), **options)[0] for n in (1, 3))
        self.assertLess(float(repeated["aoi_norm_mean"]), 0.9 * float(once["aoi_norm_mean"]))

    def test_slotted_aloha_follows_a_sync_beacon(self):
        scenario = {"clients": 128, "hours": 6, "period_mix": "fixed:60", "rf": "homogeneous:20", "aloha_delay_max_s": 10}
        options = {"sf": "FIXED_SF9", "access": "ALOHA"}
        plain, slotted, lost = (self.run_model(dict(scenario, **extra), **options)[0] for extra in (
            {}, {"aloha_slotted": 1}, {"aloha_slotted": 1, "control_loss": 0.9}))
        self.assertEqual(float(plain["gw_tx_s_per_h"]), 0)
        self.assertGreater(float(slotted["gw_tx_s_per_h"]), 0)
        self.assertGreater(float(slotted["pdr"]), 1.1 * float(plain["pdr"]))
        # A Client keeps the slots after one Beacon, so even a high loss of Beacons costs little.
        self.assertGreater(float(lost["pdr"]), 1.1 * float(plain["pdr"]))

    def test_fixed_tdma_repeats_in_its_own_slots_if_the_airtime_allows_it(self):
        base = {"frame_format": "v8", "clients": 1, "hours": 4, "rf": "homogeneous:20"}
        duty = {"profile": "ID_920_923", "tx_watchdog_reserve": 1}

        def sends(sf, period, **settings):
            row, _, _ = self.run_model(dict(base, period_mix=f"fixed:{period}", **settings), access="FIXED_TDMA", sf=sf)
            return int(row["data_tx"]), int(row["delivered_distinct"])

        once, delivered = sends("FIXED_SF7", 300)
        repeated, same = sends("FIXED_SF7", 300, fixed_repeats=2)
        self.assertEqual(once, delivered)
        self.assertEqual(same, delivered)
        self.assertAlmostEqual(repeated, 3 * once, delta=2)
        # A newer sample every 30 s leaves room for one repeat only.
        self.assertAlmostEqual(sends("FIXED_SF7", 30, fixed_repeats=5)[0], 2 * sends("FIXED_SF7", 30)[0], delta=2)
        # At SF10 and 1 % a packet costs the airtime of seven frames. A repeat would take that of a sample each 120 s.
        self.assertEqual(sends("FIXED_SF10", 120, **duty, fixed_repeats=3), sends("FIXED_SF10", 120, **duty))
        self.assertGreater(sends("FIXED_SF10", 600, **duty, fixed_repeats=3)[0], 3 * sends("FIXED_SF10", 600, **duty)[0])
        _, _, output = self.run_model(dict(base, period_mix="fixed:600", trace=1, fixed_repeats=3, **duty),
                                      access="FIXED_TDMA", sf="FIXED_SF10")
        with (output / "frames.csv").open(encoding="ascii", newline="") as stream:
            times = [float(r["time_s"]) for r in csv.DictReader(stream) if r["data_tx"] == "1"]
        self.assertEqual(min(b - a for a, b in itertools.pairwise(times)), 7 * 15)

    def test_newest_first_serves_the_queue_of_arms_without_ack(self):
        # One slot each 15 s and one sample each 5 s keep the queue full.
        fixed = {"frame_format": "v8", "clients": 1, "hours": 2, "period_mix": "fixed:5", "rf": "homogeneous:20",
                 "queue_depth": 8, "count_refused": 1}
        options = {"access": "FIXED_TDMA", "sf": "FIXED_SF7"}
        fifo, newest = (self.run_model(dict(fixed, newest_first=n), **options)[0] for n in (0, 1))
        self.assertLess(float(newest["aoi_mean_s"]), 0.5 * float(fifo["aoi_mean_s"]))
        self.assertEqual(newest["data_tx"], fifo["data_tx"])
        # Older records count as delivered.
        self.assertAlmostEqual(int(newest["delivered_distinct"]), int(newest["data_rx_ok"]), delta=8)

        # The airtime account starts full, so ALOHA cannot send in the first hour. The queue keeps those samples.
        aloha = {"clients": 1, "hours": 2, "warmup_fraction": 0, "period_mix": "fixed:600", "rf": "homogeneous:20",
                 "aloha_delay_max_s": 5, "queue_depth": 8, "profile": "ID_920_923", "tx_watchdog_reserve": 1}
        options = {"access": "ALOHA", "sf": "FIXED_SF7"}
        without, queued = (self.run_model(dict(aloha, newest_first=n), **options)[0] for n in (0, 1))
        self.assertEqual(without["generated"], "12")
        self.assertEqual(without["delivered_distinct"], "6")
        self.assertGreaterEqual(int(queued["delivered_distinct"]), 11)
        repeated, _, _ = self.run_model(dict(aloha, newest_first=1, aloha_sends=3), **options)
        self.assertGreater(int(repeated["data_tx"]), 2 * int(queued["data_tx"]))
        self.assertLessEqual(int(repeated["delivered_distinct"]), 12)

    # The calendar sends the held sample before every record. The adaptive schedule gives the records four of five DATA,
    # so with samples faster than slots all the time its data gets no younger. The ratio on seeds 1 to 4 is 1.03 with v10 and
    # 1.04 with v11. The limit of 1.2 was set after the repair of ERR-295 (ADR-131). With every stored record before the held
    # sample the ratio is 1.46 and 1.60, and 2.8 and 2.9 with a line that never gives up its turn.
    # The data does get younger with half of the Beacons lost, where the queue would else hide the newest sample for long.
    def test_held_sample_makes_the_data_of_a_full_queue_younger(self):
        full = {"clients": 4, "hours": 4, "period_mix": "fixed:5", "rf": "homogeneous:20", "control_loss": 0.2,
                "queue_depth": 8, "newest_first": 1, "count_refused": 1, "profile": "MODEL_DUTY", "paced_duty": 1,
                "tx_watchdog_reserve": 1}
        for access, extra in (("ADAPTIVE", {"frame_format": "v10", "rescue": 1}), ("ADAPTIVE", {"frame_format": "v10", "rescue": 3}),
                              ("FIXED_TDMA", {"frame_format": "v8"})):
            adaptive = access == "ADAPTIVE"
            options = {"access": access, "sf": "OUTER_LOOP" if adaptive else "FIXED_SF7"}

            def total(scenario, key="aoi_mean_s"):
                return sum(float(self.run_model(full | extra | scenario, seed=seed, **options)[0][key])
                           for seed in (range(1, 5) if adaptive else (1,)))

            with self.subTest(access=access, extra=extra):
                without, held = (total({"hold_newest": n}) for n in (0, 1))
                self.assertLess(held, (1.2 if adaptive else 0.8) * without)
                if adaptive:
                    outage = {"period_mix": "fixed:10", "control_loss": 0.5}
                    self.assertLess(total(outage | {"hold_newest": 1}), 0.8 * total(outage | {"hold_newest": 0}))
                else:  # Its queue makes no promise, so the newest sample has every slot.
                    self.assertLess(held, 1.1 * total({"queue_depth": 0, "newest_first": 0, "count_refused": 0}))
                self.assertGreaterEqual(total({"hold_newest": 1}, "delivered_distinct"), 0.98 * total({"hold_newest": 0}, "delivered_distinct"))
                # A queue that never fills holds nothing.
                rare = {"period_mix": "fixed:900", "control_loss": 0}
                self.assertEqual(total(rare | {"hold_newest": 0}), total(rare | {"hold_newest": 1}))

    # ERR-291: with a period of 4 frames and a rest of 3 a queue that filled stayed full. Lost DATA fill it.
    def test_drain_makes_the_data_of_a_queue_that_stayed_full_younger(self):
        base = {"frame_format": "v10", "rescue": 3, "clients": 4, "hours": 4, "rf": "homogeneous:20", "data_loss": 0.1, "queue_depth": 8,
                "newest_first": 1, "count_refused": 1, "hold_newest": 1, "profile": "ID_920_923", "paced_duty": 1, "tx_watchdog_reserve": 1}
        options = {"access": "ADAPTIVE", "sf": "OUTER_LOOP"}
        def age(period, drain, seed):
            return float(self.run_model(base | {"period_mix": f"fixed:{period}", "drain": drain}, seed=seed, **options)[0]["aoi_norm_mean"])
        seeds = range(893421, 893425)
        self.assertLess(sum(age(30, 1, seed) for seed in seeds), 0.75 * sum(age(30, 0, seed) for seed in seeds))
        # At 300 s a spare slot fits between two samples, so the rule changes nothing.
        self.assertEqual(age(300, 1, 893421), age(300, 0, 893421))

    # With 128 Clients at 30 s the table has a slot for one sample in three. Slots for older records left other Clients without one.
    def test_drain_takes_no_slots_from_others_in_a_crowded_table(self):
        base = {"frame_format": "v10", "rescue": 3, "clients": 128, "hours": 4, "rf": "homogeneous:20", "control_loss": 0.1, "data_loss": 0.1,
                "queue_depth": 8, "period_mix": "fixed:30", "newest_first": 1, "count_refused": 1, "hold_newest": 1, "profile": "ID_920_923",
                "paced_duty": 1, "tx_watchdog_reserve": 1}
        def age(drain):
            return sum(float(self.run_model(base | {"drain": drain}, seed=seed, access="ADAPTIVE", sf="OUTER_LOOP")[0]["aoi_norm_mean"])
                       for seed in range(893422, 893430))
        self.assertLess(age(1), 1.07 * age(0))

    def test_queue_of_the_engine_follows_the_numbers_and_the_line_of_the_firmware(self):
        probe = self.work / "probe.cpp"
        probe.write_text(f"#define main engineMain\n#include \"{(ROOT / SOURCES[0]).as_posix()}\"" + """
#undef main
int main(int, char** argv) {
    const auto s = experiment::parseScenario(argv[1]);
    experiment::Node node(s, experiment::kSfPolicies[0], 1, 0);
    uint64_t serial = 0;
    while (serial < 32003) node.store(s, {++serial});
    std::printf("%llu %llu ", (unsigned long long)node.held.serial, (unsigned long long)node.held.number);
    node.finish(1);
    node.store(s, {++serial});
    std::printf("%llu %llu ", (unsigned long long)node.pending.serial, (unsigned long long)node.pending.number);
    node.store(s, {++serial});
    std::printf("%llu\\n", (unsigned long long)node.held.number);
}
""", encoding="ascii")
        scenario = self.work / "probe.txt"
        scenario.write_text("frame_format=v10\nclients=1\nqueue_depth=1\nnewest_first=1\ncount_refused=1\nhold_newest=1\n", encoding="ascii")
        binary = host_binary(self.work, "probe")
        subprocess.run([require_host_cxx(), "-std=c++17", "-O0", "-Iinclude", "-Isrc", str(probe), *SOURCES[1:], "-o", str(binary)],
                       cwd=ROOT, check=True, timeout=120)
        result = subprocess.run([str(binary), str(scenario)], check=True, capture_output=True, text=True, timeout=45)
        # RecordNumbers::kMaxSkipped is 32,000: samples 32,002 and 32,003 get no number, and the next queued one gets it.
        self.assertEqual(result.stdout.split(), ["32001", "32001", "32004", "32002", "32003"])

    def test_calendar_with_known_sampling_times_waits_less(self):
        base = {"frame_format": "v8", "clients": 64, "hours": 4, "period_mix": "fixed:600", "rf": "homogeneous:20"}
        age = {phase: float(self.run_model(dict(base, fixed_phase=phase), sf="FIXED_LINK", access="FIXED_TDMA")[0]["aoi_norm_mean"])
               for phase in (0, 1)}
        self.assertLess(age[1], age[0])

    def test_calendar_with_known_sampling_times_plans_slots_with_airtime(self):
        # The same plan at a looser limit may not be older. Counted in frames it is, by 1 % at 10 %.
        base = {"frame_format": "v8", "clients": 64, "hours": 24, "period_mix": "two_class:60:900:0.2", "rf": "sf_mix:0.55:0.25:0.15:0.05",
                "profile": "MODEL_DUTY", "paced_duty": 1, "tx_watchdog_reserve": 1, "fixed_repeats": 15, "fixed_link_step": 2}
        def age(phase, ppm, **more):
            return statistics.fmean(float(self.run_model(dict(base, fixed_phase=phase, model_duty_ppm=ppm, **more), access="FIXED_TDMA", seed=seed)[0]["aoi_norm_mean"])
                                    for seed in range(1, 5))
        self.assertGreater(age(1, 100000), 1.005 * age(1, 20000))
        self.assertLess(age(2, 100000), 1.002 * age(2, 20000))
        # Without a limit the same plan as at 5 %.
        self.assertLess(age(2, 1000000, fixed_plan_ppm=50000), 1.001 * age(2, 50000))

    def test_a_calendar_can_hold_its_clock_for_two_hours(self):
        # A sync each hour, and 9 of 10 are lost: the share of the time with data follows the hold.
        base = {"frame_format": "v8", "clients": 8, "hours": 24, "rf": "homogeneous:20", "fixed_dense": 1, "fixed_sync_s": 3600, "control_loss": 0.9}
        delivered = [float(self.run_model(dict(base, fixed_hold_s=hold), access="FIXED_TDMA")[0]["app_delivery_ratio"]) for hold in (1800, 3600, 7200)]
        self.assertLess(1.5 * delivered[0], delivered[1])
        self.assertLess(1.5 * delivered[1], delivered[2])

    def test_interference_has_a_place_and_can_lose_against_a_strong_packet(self):
        for access, own in (("ADAPTIVE", {"frame_format": "v9"}), ("FIXED_TDMA", {"frame_format": "v8"}), ("ALOHA", {"aloha_delay_max_s": 5})):
            def age(**more):
                return float(self.run_model({"clients": 32, "hours": 12} | own | more, access=access,
                                            sf="OUTER_LOOP" if access == "ADAPTIVE" else "FIXED_LINK")[0]["aoi_norm_mean"])
            with self.subTest(access=access):
                clear, lost = age(), age(interference_share=0.1)
                self.assertTrue(clear < age(interference_share=0.1, interference_capture_db=6) < lost)
                self.assertTrue(clear < age(interference_share=0.1, interference_where=1) <= lost)
                clients = age(interference_share=0.1, interference_where=2)
                if access == "ALOHA":  # No packets to the Clients.
                    self.assertEqual(clients, clear)
                elif access == "ADAPTIVE":
                    self.assertGreater(clients, clear)

    def test_baseline_options_name_the_arm_that_they_need(self):
        v8 = {"frame_format": "v8"}
        for key, scenario, options in (
            ("fixed_repeats", dict(v8, fixed_repeats=1), {"access": "ROTATION"}),
            ("fixed_repeats", dict(v8, fixed_repeats=16), {"access": "FIXED_TDMA"}),
            ("fixed_phase", dict(v8, fixed_phase=1), {"access": "ROTATION"}),
            ("fixed_phase", dict(v8, fixed_phase=1, traffic="poisson"), {"access": "FIXED_TDMA"}),
            ("fixed_phase", dict(v8, fixed_phase=1, v8_fixed_gated=1), {"access": "FIXED_TDMA"}),
            ("fixed_dense", dict(v8, fixed_dense=1), {"access": "ROTATION"}),
            ("fixed_dense", dict(v8, fixed_dense=1, fixed_phase=1), {"access": "FIXED_TDMA"}),
            ("fixed_dense", dict(v8, fixed_dense=1, v8_fixed_gated=1), {"access": "FIXED_TDMA"}),
            ("fixed_slot_weight", dict(v8, fixed_dense=1, fixed_slot_weight=1.1), {"access": "FIXED_TDMA"}),
            ("fixed_launch", dict(v8, fixed_launch=1), {"access": "FIXED_TDMA"}),
            ("fixed_airtime", dict(v8, fixed_airtime=1, paced_duty=1), {"access": "FIXED_TDMA"}),
            ("fixed_airtime", dict(v8, fixed_dense=1, fixed_airtime=1), {"access": "FIXED_TDMA"}),
            ("fixed_guard_us", dict(v8, fixed_guard_us=1), {"access": "ROTATION"}),
            ("fixed_guard_us", dict(v8, fixed_guard_us=2000001), {"access": "FIXED_TDMA"}),
            ("fixed_hold_s", dict(v8, fixed_hold_s=60), {"access": "ROTATION"}),
            ("fixed_hold_s", dict(v8, fixed_hold_s=7201), {"access": "FIXED_TDMA"}),
            ("aloha_sense", dict(v8, aloha_sense=1), {"access": "FIXED_TDMA"}),
            ("aloha_sense", {"aloha_sense": 1, "aloha_slotted": 1}, {"access": "ALOHA"}),
            ("fixed_plan_ppm", dict(v8, fixed_phase=1, fixed_plan_ppm=50000), {"access": "FIXED_TDMA"}),
            ("aloha_sends", dict(v8, aloha_sends=2), {"access": "FIXED_TDMA"}),
            ("aloha_sends", {"aloha_sends": 0}, {"access": "ALOHA"}),
            ("aloha_slotted", dict(v8, aloha_slotted=1), {"access": "FIXED_TDMA"}),
            ("aloha_gap_s", {"aloha_gap_s": 0}, {"access": "ALOHA"}),
            ("newest_first", {"newest_first": 1}, {"access": "ALOHA"}),
            ("hold_newest", {"hold_newest": 1, "queue_depth": 8}, {}),
            ("newest_first", dict(v8, newest_first=1, queue_depth=8), {"access": "ROTATION"}),
        ):
            with self.subTest(scenario=scenario, options=options):
                result, _ = self.invoke(scenario, **options)
                self.assertEqual(result.returncode, 2, result.stderr)
                self.assertTrue(result.stderr.startswith(key + ":"), result.stderr)

    # Study keys: a value away from the default, the arm, and the direction in which the age must move.
    HARDER = ({"data_loss": 0.3}, {"threshold_shift_db": 3}, {"fading_db": 6}, {"decode_width_db": 3}, {"interference_share": 0.1},
              {"interference_share": 0.1, "interference_burst_s": 5}, {"length_loss": 1, "decode_width_db": 3})

    def test_channel_keys_make_every_arm_older(self):
        base = {"clients": 16, "hours": 6, "period_mix": "fixed:300", "rf": "homogeneous:5"}
        arms = {"ADAPTIVE": {"frame_format": "v9"}, "FIXED_TDMA": {"frame_format": "v8"}, "ALOHA": {"aloha_delay_max_s": 5}}
        for access, own in arms.items():
            options = {"access": access, "sf": "OUTER_LOOP" if access == "ADAPTIVE" else "FIXED_LINK"}
            age = lambda more: float(self.run_model(base | own | more, **options)[0]["aoi_norm_mean"])
            plain = age({})
            for change in self.HARDER:
                reference = age({"decode_width_db": 3}) if "length_loss" in change and access == "ADAPTIVE" else plain
                with self.subTest(access=access, change=change):
                    self.assertGreater(age(change), reference)

    def test_defaults_of_the_study_keys_and_their_old_names_change_nothing(self):
        same = lambda left, right, **options: self.assertEqual(
            *([{k: v for k, v in self.run_model(s, **options)[0].items() if k not in TIMING | {"scenario_hash"}} for s in (left, right)]))
        base = {"clients": 32, "hours": 6, "frame_format": "v8"}
        channel = {"data_loss": 0, "fading_db": 1, "decode_width_db": 0.75, "threshold_shift_db": 0, "length_loss": 0,
                   "interference_share": 0, "interference_burst_s": 0.5, "interference_where": 0,
                   "interference_capture_db": 0, "interference_floor_db": -20, "interference_exponent": 3.5, "even_phases": 0}
        same(base, base | channel | {"fixed_dense": 0, "fixed_guard_us": 0, "fixed_hold_s": 3600}, access="FIXED_TDMA")
        aloha = {"clients": 32, "hours": 6}
        same(aloha, aloha | channel | {"aloha_sense": 0}, access="ALOHA")
        same(base | {"frame_format": "v9"}, base | channel | {"frame_format": "v9"}, access="ADAPTIVE", sf="OUTER_LOOP")
        off = {"margin": 0, "dead_span": 0, "list": 0, "irregular": 0, "rescue": 0}
        same(base | {"frame_format": "v9"}, base | off | {"frame_format": "v9"}, access="ADAPTIVE", sf="OUTER_LOOP")

    def test_each_part_of_the_new_rule_helps_where_it_is_meant_to(self):
        # Development seeds, MODEL. Mean of three seeds at 1 % with 64 Clients, against the rule of study 6.
        base = {"frame_format": "v9", "clients": 64, "hours": 12, "profile": "MODEL_DUTY", "model_duty_ppm": 10000,
                "tx_watchdog_reserve": 1, "paced_duty": 1, "period_mix": "two_class:60:900:0.2", "rf": "sf_mix:0.55:0.25:0.15:0.05"}

        def means(change):
            rows = [self.run_model(base | change, access="ADAPTIVE", sf="OUTER_LOOP", seed=seed)[0] for seed in (1, 2, 3)]
            return [statistics.fmean(float(row[name]) for row in rows) for name in ("aoi_norm_mean", "client_tx_s_per_h_mean")]
        for part, change, age, airtime in (
                ("margin", {"data_loss": 0.1}, 0.98, 0.85),  # A lost packet is not taken for a weak link.
                ("dead_span", {"interference_share": 0.05}, 0.92, 0.95),
                ("list", {"period_mix": "fixed:60"}, 0.7, 0.85),
                ("irregular", {"traffic": "poisson"}, 0.96, 0.8),
                ("rescue", {"threshold_shift_db": 3}, 0.95, 1.1)):
            with self.subTest(part=part):
                old, new = means(change), means(change | {part: 1})
                self.assertLess(new[0], age * old[0])
                self.assertLess(new[1], airtime * old[1])

    def test_the_late_rescue_helps_clients_without_a_beacon_and_costs_the_others_nothing(self):
        # ADR-121. Development seeds, MODEL, three seeds. Drifting links with raised thresholds, then the stable mix.
        base = {"frame_format": "v10", "clients": 64, "hours": 12, "profile": "MODEL_DUTY", "model_duty_ppm": 10000,
                "tx_watchdog_reserve": 1, "paced_duty": 1, "period_mix": "two_class:60:900:0.2", "rf": "sf_mix:0.55:0.25:0.15:0.05"}

        def age(change):
            return statistics.fmean(float(self.run_model(base | change, access="ADAPTIVE", sf="OUTER_LOOP", seed=seed)[0]["aoi_norm_mean"]) for seed in (1, 2, 3))
        weak = {"threshold_shift_db": 2, "link_dynamics": "random_walk:1.2"}
        self.assertLess(age(weak | {"rescue": 2}), 0.9 * age(weak))
        self.assertLess(age({"rescue": 2}), 1.01 * age({}))

    def test_the_beacon_tells_the_rescue_rule_and_the_stable_mix_pays_nothing(self):
        # ADR-122. The weak mix compares the complete v11 rule (3) to the v10 rescue slot (1).
        # Rule 0 disables rescue. Rule 2 models a different clock and a fixed rescue chance.
        base = {"frame_format": "v10", "clients": 64, "hours": 12, "profile": "MODEL_DUTY", "model_duty_ppm": 10000,
                "tx_watchdog_reserve": 1, "paced_duty": 1, "period_mix": "two_class:60:900:0.2", "rf": "sf_mix:0.55:0.25:0.15:0.05"}

        def ages(change, seeds):
            return [float(self.run_model(base | change, access="ADAPTIVE", sf="OUTER_LOOP", seed=seed)[0]["aoi_norm_mean"]) for seed in seeds]

        def age(change):
            return statistics.fmean(ages(change, (1, 2, 3)))
        weak = {"threshold_shift_db": 6, "link_dynamics": "random_walk:1.2"}
        # MODEL. A guard on seeds 1 to 12, not an estimate of the size. The ratio is 0.790 on these seeds and 0.726 on 48 seeds.
        # It replaces a bound of 0.75 on seeds 1 to 3, which about 4 of 10 seed triples miss with the same rule.
        before, told = (ages(weak | {"rescue": rule}, range(1, 13)) for rule in (1, 3))
        self.assertLess(statistics.fmean(told), 0.85 * statistics.fmean(before))
        for seed, (old, new) in enumerate(zip(before, told), 1):
            self.assertLess(new, old, f"seed {seed}")
        # Rule 2 also beats v10 here, so check that rule 3 changes the result.
        self.assertNotEqual(told, ages(weak | {"rescue": 2}, range(1, 13)))
        self.assertLess(age({"rescue": 3}), 1.01 * age({}))
        with self.assertRaises(AssertionError):
            age({"rescue": 4})

    def test_a_strict_limit_still_allows_the_compact_list(self):
        # Beacons at 0.5 % come more than 32 frames apart. The list needs the same pause after its span as the other tables.
        base = {"frame_format": "v9", "clients": 128, "hours": 12, "profile": "MODEL_DUTY", "model_duty_ppm": 5000,
                "tx_watchdog_reserve": 1, "paced_duty": 1, "period_mix": "fixed:60", "rf": "sf_mix:0.55:0.25:0.15:0.05"}
        age = [float(self.run_model(base | {"list": on}, access="ADAPTIVE", sf="OUTER_LOOP")[0]["aoi_norm_mean"]) for on in (0, 1)]
        self.assertLess(age[1], 0.7 * age[0])

    def test_wire_v10_and_v11_wait_the_full_initial_beacon_gap(self):
        base = {"frame_format": "v10", "clients": 1, "hours": 1, "warmup_fraction": 0,
                "profile": "MODEL_DUTY", "model_duty_ppm": 5000, "tx_watchdog_reserve": 1,
                "paced_duty": 1, "trace": 1}
        for rescue, frame in ((1, 39), (3, 39)):
            with self.subTest(rescue=rescue):
                _, _, output = self.run_model(base | {"rescue": rescue}, sf="OUTER_LOOP", access="ADAPTIVE")
                with (output / "frames.csv").open() as stream:
                    first = next(row for row in csv.DictReader(stream) if row["airtime_deferred"] == "1")
                self.assertEqual(int(first["frame"]), frame)

    def test_wire_v11_reserved_open_launch_uses_the_clock_guard(self):
        base = {"frame_format": "v10", "clients": 16, "hours": 2, "warmup_fraction": 0,
                "profile": "MODEL_DUTY", "model_duty_ppm": 10000, "tx_watchdog_reserve": 1,
                "paced_duty": 1, "period_mix": "fixed:27", "rf": "homogeneous:20", "control_loss": 0.15,
                "fading_db": 0, "rescue": 3}
        _, clients, _ = self.run_model(base, access="ADAPTIVE", sf="OUTER_LOOP", seed=1)
        client = next(row for row in clients if row["client"] == "3")
        # The first delivery is from a reserved SF9 slot. The Client starts
        # 108 ms into its clock guard, then the Gateway takes the sample.
        self.assertAlmostEqual(float(client["first_delivery_s"]), 501.632, places=3)

    def test_wire_v10_and_v11_read_the_record_and_the_airtime_at_an_open_launch(self):
        # The launch code of both firmware versions is the same, so rules 1 and 3 must share it.
        base = {"frame_format": "v10", "warmup_fraction": 0, "profile": "MODEL_DUTY", "model_duty_ppm": 10000,
                "tx_watchdog_reserve": 1, "paced_duty": 1, "rf": "homogeneous:20", "fading_db": 0}

        def client_2(change, seed):
            return self.run_model(base | change, access="ADAPTIVE", sf="OUTER_LOOP", seed=seed)[1][0]
        for rescue, age in ((1, 1.911713), (3, 1.910541)):
            with self.subTest(rescue=rescue):
                # A sample arrives between the plan and the launch. The record of the plan gives 143 deliveries.
                row = client_2({"rescue": rescue, "clients": 1, "hours": 1, "period_mix": "fixed:20"}, 5)
                self.assertEqual(int(row["delivered_distinct"]), 142)
                self.assertAlmostEqual(float(row["aoi_norm_mean"]), age, places=5)
                # A check of the airtime at the first open slot gives 706.262 s.
                row = client_2({"rescue": rescue, "clients": 4, "hours": 3, "period_mix": "fixed:60", "control_loss": 0.15}, 4)
                self.assertAlmostEqual(float(row["first_delivery_s"]), 713.762, places=3)

    def test_wire_v10_and_v11_table_launch_reads_the_latest_sample(self):
        base = {"frame_format": "v10", "clients": 1, "hours": 1, "warmup_fraction": 0,
                "profile": "MODEL_DUTY", "model_duty_ppm": 10000, "tx_watchdog_reserve": 1,
                "paced_duty": 1, "payload": "uniform:16:32", "v9_open": 0, "rf": "homogeneous:20",
                "fading_db": 0, "period_mix": "fixed:2"}
        for rescue, age in ((1, 15.475103), (3, 15.476577)):
            with self.subTest(rescue=rescue):
                _, clients, _ = self.run_model(base | {"rescue": rescue}, access="ADAPTIVE", sf="OUTER_LOOP", seed=9)
                # This seed has a sample between the earlier selection and launch.
                # Both versions deliver 139 samples, so delivery count alone misses it.
                self.assertEqual(int(clients[0]["delivered_distinct"]), 139)
                self.assertAlmostEqual(float(clients[0]["aoi_norm_mean"]), age, places=5)

    def test_a_calendar_sends_no_sample_from_the_future(self):
        # The engine stops if a packet carries one. This run had some before the calendar took its samples only in data().
        self.run_model({"frame_format": "v8", "clients": 64, "hours": 24, "profile": "MODEL_DUTY", "model_duty_ppm": 10000,
                        "tx_watchdog_reserve": 1, "paced_duty": 1, "period_mix": "two_class:60:900:0.2",
                        "interference_share": 0.05, "fixed_dense": 1, "fixed_repeats": 4, "fixed_weight": 0.5}, access="FIXED_TDMA")

    def test_dense_calendar_pays_for_its_guard_and_gains_from_its_slots(self):
        base = {"frame_format": "v8", "clients": 64, "hours": 6, "period_mix": "two_class:60:900:0.2", "fixed_weight": 0.5,
                "rf": "homogeneous:20"}
        def row(**more):
            return self.run_model(base | more, access="FIXED_TDMA")[0]
        age = lambda **more: float(row(**more)["aoi_norm_mean"])
        dense = age(fixed_dense=1, fixed_sync_s=60)
        self.assertLess(dense, age())
        self.assertGreater(age(fixed_dense=1, fixed_sync_s=60, fixed_guard_us=200000), dense)
        self.assertGreater(age(fixed_dense=1, fixed_sync_s=60, fixed_tail_us=1000000), dense)
        self.assertGreater(age(fixed_dense=1, fixed_sync_s=60, fixed_guard_us=200000, clients=16),
                           age(fixed_dense=1, fixed_sync_s=60, clients=16))
        # A Client that hears no sync for longer than its hold stops.
        self.assertGreater(age(fixed_dense=1, fixed_sync_s=600, fixed_hold_s=60), 2 * dense)
        # One Client: a frame holds many slots of it, or one.
        self.assertGreater(age(clients=1, period_mix="fixed:60", fixed_dense=1, fixed_many_slots=0),
                           age(clients=1, period_mix="fixed:60", fixed_dense=1))

    def test_carrier_sense_helps_if_the_clients_hear_each_other(self):
        base = {"clients": 128, "hours": 6, "period_mix": "fixed:120", "aloha_delay_max_s": 5, "rf": "homogeneous:20", "aloha_sf": 9}
        for queue in ({}, {"queue_depth": 8, "newest_first": 1}):
            delivered = {share: float(self.run_model(base | queue | {"aloha_sense": share}, access="ALOHA")[0]["app_delivery_ratio"])
                         for share in (0, 0.5, 1)}
            with self.subTest(queue=queue):
                self.assertLess(delivered[0], delivered[0.5])
                self.assertLess(delivered[0.5], delivered[1])

    def test_aloha_power_loss_stops_airtime_and_interference(self):
        # Seed 25092 launches the departing Client at 3241.0875 s and its
        # neighbor at 3241.1316 s. The packets overlap without an outage.
        scenario = {"clients": 2, "hours": 1, "warmup_fraction": 0, "period_mix": "fixed:3600",
                    "rf": "homogeneous:20", "capture_db": 100}
        options = {"sf": "FIXED_SF7", "access": "ALOHA", "seed": 25092}
        both_on, _, _ = self.run_model(scenario, **options)
        off_before, _, _ = self.run_model(
            dict(scenario, absent_clients=f"1:{3241.08 / 3600}"), **options)
        off_during, _, _ = self.run_model(
            dict(scenario, absent_clients=f"1:{3241.11 / 3600}"), **options)
        self.assertEqual((both_on["data_tx"], both_on["data_rx_ok"]), ("2", "0"))
        self.assertEqual((off_before["data_tx"], off_before["data_rx_ok"]), ("1", "1"))
        self.assertEqual((off_during["data_tx"], off_during["data_rx_ok"]), ("2", "1"))
        self.assertAlmostEqual(float(off_during["client_tx_s_per_h_mean"]) -
                               float(off_before["client_tx_s_per_h_mean"]),
                               (3241.11 - 3241.0875) / 2, places=5)

    def test_aloha_cannot_launch_during_boot(self):
        # The first launch is at 89.928 s, after power returns at 79.260 s.
        scenario = {"clients": 1, "hours": 1, "warmup_fraction": 0, "period_mix": "fixed:90",
                    "rf": "homogeneous:20", "trace": 1, "power_pattern": "fixed:1:1:0.01:0.01:0"}
        for delay, transmitted in (("0:0", "1"), ("30:30", "0")):
            with self.subTest(delay=delay):
                _, _, output = self.run_model(dict(scenario, boot_delay=delay),
                                               sf="FIXED_SF7", access="ALOHA")
                with (output / "frames.csv").open(encoding="ascii", newline="") as stream:
                    frame = list(csv.DictReader(stream))[5]
                self.assertEqual(float(frame["time_s"]), 75)
                self.assertEqual(frame["data_tx"], transmitted)

    def test_aloha_overlap_and_the_common_sf(self):
        scenario = {"clients": 32, "hours": 1, "warmup_fraction": 0, "period_mix": "fixed:13",
                    "rf": "homogeneous:20", "aloha_sf": 10}
        options = {"sf": "FIXED_SF7", "access": "ALOHA"}
        capture, clients, _ = self.run_model(dict(scenario, capture_db=0), **options)
        destructive, _, _ = self.run_model(dict(scenario, capture_db=100), **options)
        control_loss, _, _ = self.run_model(dict(scenario, capture_db=0, control_loss=0.9), **options)
        self.assertEqual({row["final_sf"] for row in clients}, {"10"})
        self.assertEqual(capture["data_tx"], destructive["data_tx"])
        self.assertGreater(int(capture["data_rx_ok"]), int(destructive["data_rx_ok"]))
        self.assertEqual(capture["data_rx_ok"], control_loss["data_rx_ok"])
        self.assertEqual(capture["frames_sent_per_h"], "")
        self.assertEqual(capture["retx_airtime_share"], "")

    def test_timing_restarts_and_optional_energy(self):
        scenario = {"clients": 1, "hours": 3, "warmup_fraction": 0, "period_mix": "fixed:30", "rf": "homogeneous:20",
                    "profile": "MODEL_DUTY", "gateway_restarts": "at:1.5", "trace": 1}
        row, _, output = self.run_model(scenario)
        with (output / "frames.csv").open(encoding="ascii", newline="") as stream:
            trace = list(csv.DictReader(stream))
        self.assertEqual({frame["evidence"] for frame in trace}, {"MODEL"})
        self.assertTrue(all(frame["airtime_deferred"] == "1" for frame in trace[:240]))
        self.assertTrue(all(frame["airtime_deferred"] == "1" for frame in trace[360:600]))
        self.assertGreater(float(row["restart_recovery_mean_s"]), 3600)
        self.assertGreater(float(row["reserved_unused_s_per_h"]), 0)
        no_duty = dict(scenario, profile="US_FCC_15_249", gateway_restarts="none")
        jittered, _, trace_dir = self.run_model(dict(no_duty, clock_drift_ppm=500, timing_jitter_us=80000))
        with (trace_dir / "frames.csv").open(encoding="ascii", newline="") as stream:
            self.assertGreater(sum(int(frame["launch_misses"]) for frame in csv.DictReader(stream)), 0)
        self.assertLess(float(jittered["app_delivery_ratio"]), 1)
        partial, _, _ = self.run_model(dict(no_duty, energy_tx_ma=2))
        self.assertEqual(partial["energy_client_mj_per_h"], "")
        supplied, _, _ = self.run_model(dict(no_duty, energy_tx_ma=2, energy_rx_ma=1, energy_v=3,
                                             energy_source="synthetic test fixture"))
        self.assertAlmostEqual(float(supplied["energy_client_mj_per_h"]), 3 * (3600 + float(supplied["client_tx_s_per_h_mean"])),
                               delta=1e-6)

    def test_runtime_of_128_clients_for_24_hours(self):
        row, clients, _ = self.run_model({"clients": 128, "hours": 24}, access="FRESHNESS", sf="MARGIN_KALMAN")
        self.assertEqual(len(clients), 128)
        print(f"MODEL 128 Clients, 24 h, MARGIN_KALMAN/FRESHNESS, seed 1, wall_s={row['wall_s']}", flush=True)


if __name__ == "__main__":
    unittest.main()
