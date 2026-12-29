# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
from pathlib import Path
import subprocess
import sys
import unittest

from model_multiclient import (FRAME_US, Phy, airtime_us, client_frame_tx_us, gateway_frame_tx_us,
                               regulatory_capacity, regulatory_report, rotation_sweep_s, secure_budget, secure_report)


class SecureBudgetTests(unittest.TestCase):
    def test_capacity_cli_matches_module_and_script(self):
        root = Path(__file__).resolve().parents[1]
        for sf, expected in ((7, 0), (10, 1)):
            with self.subTest(sf=sf):
                args = ["--profile", "ID_920_923", "--registered", "128", "--sf", str(sf),
                        "--payload-bytes", "32", "--max-service-s", "28800"]
                def run(*entry):
                    return subprocess.run([sys.executable, "-E", *entry, *args], cwd=root,
                                          capture_output=True, text=True)
                direct = run("tools/model_multiclient.py")
                module = run("-m", "tools.model_multiclient")
                self.assertEqual(expected, direct.returncode, direct.stderr)
                self.assertEqual(expected, module.returncode, module.stderr)
                self.assertEqual(direct.stdout, module.stdout)
                self.assertEqual(direct.stderr, module.stderr)

    def test_airtime_matches_the_firmware_formula(self):
        # 64-byte SF7 and SF10 packets, as airAtSf() computes them.
        self.assertEqual(118_016, airtime_us(64, Phy(sf=7)))
        self.assertEqual(698_368, airtime_us(64, Phy(sf=10)))
        self.assertTrue(Phy(sf=12).ldro)
        with self.assertRaises(ValueError):
            airtime_us(256, Phy())

    def test_secure_budget_matches_the_published_terms(self):
        three = secure_budget([7, 7, 7])
        # The native secure test asserts the same reservation from reservationUs().
        self.assertEqual(13_648_288, three["reserved_us"])
        self.assertEqual(3_713_024, three["gateway_control_tx_us"])
        self.assertEqual(430_848, three["primary_data_tx_us"])
        self.assertEqual(6_980_000, three["guards_processing_tail_us"])
        self.assertEqual(three["reserved_us"], sum(three[key] for key in (
            "gateway_control_tx_us", "request_tx_us", "primary_data_tx_us", "retry_data_tx_us",
            "guards_processing_tail_us")))
        self.assertEqual(15_597_216, secure_budget([7] * 4)["reserved_us"])
        self.assertEqual(12_994_464, secure_budget([10])["reserved_us"])  # SF10 Request (ADR-070)
        self.assertEqual([3, 2, 2, 1], [row["clients"] for row in secure_report()["budget"]])
        with self.assertRaises(ValueError):
            secure_budget([7] * 9)

    def test_rotation_sweeps_match_the_protocol_tables(self):
        self.assertEqual([645, 960, 960, 1920, 975], secure_report()["sweep_s"][128])
        self.assertEqual(645, rotation_sweep_s(128, [7] * 128))
        with self.assertRaises(ValueError):
            rotation_sweep_s(1, [12])


class RegulatoryCapacityTests(unittest.TestCase):
    def test_uniform_cadence_excludes_wire_rosters_that_cannot_fit_the_calendar(self):
        row = regulatory_capacity("ID_920_923", 128, [10] * 128, 32)
        self.assertEqual(3_713_024, row["worst_gateway_frame_tx_us"])
        self.assertEqual(420, row["gateway_frame_interval_s"])
        self.assertEqual(53_760, row["service_interval_s"])
        self.assertEqual(3_876_864, regulatory_capacity("ID_920_923", 128, [7] * 128, 1)[
            "worst_gateway_frame_tx_us"])

    def test_eight_hour_target_distinguishes_sf7_from_sf10_at_full_registry(self):
        deadline = 8 * 3600
        for size in (1, 16, 32, 64):
            with self.subTest(size=size):
                sf7 = regulatory_capacity("ID_920_923", 128, [7] * 128, size, deadline)
                cold_start = sf7["service_interval_s"] + sf7["boot_wait_s"] + FRAME_US / 1e6
                self.assertLessEqual(cold_start, deadline)
                sf10 = regulatory_capacity("ID_920_923", 128, [10] * 128, size)
                self.assertEqual(128, sf10["frames_per_sweep"])
                self.assertEqual(438_566_912, sf10["gateway_tx_per_sweep_us"])
                self.assertGreater(sf10["nominal_service_interval_s"], deadline)
                with self.assertRaisesRegex(ValueError, "service interval"):
                    regulatory_capacity("ID_920_923", 128, [10] * 128, size, deadline)

    def test_one_sf10_client_cannot_promise_360_seconds_at_one_percent(self):
        for target in (360, 419.999999):
            with self.assertRaisesRegex(ValueError, "service interval"):
                regulatory_capacity("ID_920_923", 1, [10], 16, max_service_s=target)
        for target in (420, 420.000001):
            report = regulatory_capacity("ID_920_923", 1, [10], 16, max_service_s=target)
            self.assertEqual(360, report["nominal_service_interval_s"])
            self.assertEqual(420, report["service_interval_s"])
    def test_deployment_cli_rejects_invalid_inputs_before_building_a_registry(self):
        script = Path(__file__).with_name("model_multiclient.py")
        for args in (("--registered", "0"), ("--registered", "129"),
                     ("--registered", "100000000000000000000"), ("--max-service-s", "nan")):
            with self.subTest(args=args):
                result = subprocess.run([sys.executable, script, "--profile", "ID_920_923", *args],
                                        capture_output=True, text=True, timeout=5)
                self.assertEqual(1, result.returncode)
                self.assertIn("Deployment rejected:", result.stderr)
                self.assertEqual("", result.stdout)

    def test_deployment_api_rejects_invalid_boundaries(self):
        for registered, profiles, size, interval in (
                (-1, [], 32, None), (0, [], 32, None), (129, [7] * 129, 32, None),
                (True, [7], 32, None), (1, [7, 8], 32, None), (2, [7], 32, None),
                (1, [6], 32, None), (1, [11], 32, None), (1, [True], 32, None),
                *((1, [7], n, None) for n in (-1, 0, 65, True)),
                *((1, [7], 32, n) for n in (float("nan"), float("inf"), -1, 0, True, 1))):
            with self.subTest(registered=registered, size=size, interval=interval, profiles=len(profiles)):
                with self.assertRaises(ValueError):
                    regulatory_capacity("ID_920_923", registered, profiles, size, interval)

    def test_deployment_limits_and_analytical_phy_still_work(self):
        for registered in (1, 8, 128):
            for size in (1, 32, 64):
                result = regulatory_capacity("ID_920_923", registered, [7] * registered, size)
                self.assertEqual(size, result["payload_bytes"])
        self.assertGreater(secure_budget([11], 0)["reserved_us"], 0)

    def test_frame_bounds_match_the_firmware(self):
        # test_rotation prints the same values from gatewayFrameTxUs and clientFrameTxUs.
        self.assertEqual(4_593_664, gateway_frame_tx_us(8))
        self.assertEqual(4_188_160, client_frame_tx_us(32))  # SF10 Request (ADR-070)
        self.assertEqual(3_426_304, gateway_frame_tx_us(1))

    def test_unlimited_profile_keeps_the_calendar(self):
        row = regulatory_capacity("US_FCC_15_249", 128, [7] * 128)
        self.assertEqual(645, row["service_interval_s"])
        self.assertFalse(row["duty_limited"])
        self.assertEqual(0, row["boot_wait_s"])

    def test_one_percent_duty_cycle_sets_the_service_interval(self):
        row = regulatory_capacity("ID_920_923", 128, [7] * 128)
        self.assertTrue(row["duty_limited"])
        self.assertEqual(43, row["frames_per_sweep"])
        # Gateway transmit time per sweep divided by 1 %.
        self.assertAlmostEqual(row["gateway_tx_per_sweep_us"] * 100 / 1e6, row["nominal_service_interval_s"])
        self.assertAlmostEqual(3656.25, row["boot_wait_s"])
        # Uniform cadence includes the final charge and bucket.
        self.assertEqual(465, regulatory_capacity("ID_920_923", 1, [7])["service_interval_s"])

    def test_infeasible_deployments_are_rejected(self):
        with self.assertRaisesRegex(ValueError, "service interval"):
            regulatory_capacity("ID_920_923", 128, [7] * 128, max_service_s=3600)
        with self.assertRaisesRegex(ValueError, "rf_band_outside_board"):
            regulatory_capacity("EU_868_SRD", 8, [7] * 8)
        with self.assertRaisesRegex(ValueError, "rf_hopping_required"):
            regulatory_capacity("US_FCC_15_247_FHSS", 8, [7] * 8)
        with self.assertRaisesRegex(ValueError, "unknown"):
            regulatory_capacity("XX", 8, [7] * 8)

    def test_report_covers_both_profiles_and_the_options(self):
        report = regulatory_report()
        self.assertEqual({"US_FCC_15_249", "ID_920_923"}, {row["profile"] for row in report["rows"]})
        options = {row["option"]: row for row in report["options"]}
        current = options["current: 4 signed bitmaps, 64 B signatures"]["service_interval_s"]
        self.assertLess(options["2 retry rounds: 3 bitmaps"]["service_interval_s"], current)
        grouped = options["grouping: 4 x 16 B samples per 64 B payload"]
        self.assertAlmostEqual(current / 4, grouped["service_interval_per_16B_sample_s"])


if __name__ == "__main__":
    unittest.main()
