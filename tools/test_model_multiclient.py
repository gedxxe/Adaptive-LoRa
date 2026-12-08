# SPDX-License-Identifier: GPL-3.0-only
import unittest

from model_multiclient import (adaptive_budget, adaptive_report, budget, extended_sf_rows, mixed_sf_budget, report,
                               rotation_sweep_s, secure_budget, secure_report)


class MulticlientBudgetTests(unittest.TestCase):
    def test_bench_roster_matches_firmware_reservation(self):
        case = budget(8, 64, 50_000)
        self.assertEqual(6_515_504, case["estimated_occupancy_us"])
        self.assertTrue(case["production_admits_roster"])
        self.assertFalse(case["one_second_target_met"])

    def test_extrapolation_does_not_admit_large_rosters(self):
        ten = budget(10, 64, 50_000)
        self.assertTrue(ten["fits_ten_seconds_and_wire"])
        self.assertFalse(ten["production_admits_roster"])
        twenty = budget(20, 64, 50_000)
        self.assertEqual(998_448, twenty["ten_second_overrun_lower_bound_us"])
        seventy = budget(70, 64, 50_000)
        self.assertIsNone(seventy["estimated_occupancy_us"])
        self.assertEqual(379, seventy["packet_bytes"]["grant"])

    def test_guard_and_payload_sweep(self):
        cases = report()["cases"]
        self.assertEqual(63, len(cases))
        self.assertTrue(all(case["max_implemented_admitted_within_10s"] == 8 for case in cases))
        self.assertLess(budget(8, 32, 25_000)["estimated_occupancy_us"], budget(8, 64, 75_000)["estimated_occupancy_us"])

    def test_adaptive_matrix_and_bench_headroom(self):
        cases = adaptive_report()["cases"]
        self.assertEqual([4, 4, 4, 4, 6, 6, 6, 3, 8, 8, 5, 2],
                         [case["most_sf9_that_fit"]["sf9_clients"] for case in cases])
        bench = adaptive_budget(8, 32, 5)
        self.assertEqual(14_905_952, bench["reserved_us"])
        self.assertEqual(94_048, bench["headroom_us"])
        self.assertEqual(2_361_344, bench["gateway_tx_us"])
        self.assertEqual(15_634_272, adaptive_budget(8, 64, 3)["reserved_us"])

    def test_adaptive_no_extrapolation_past_wire_limit(self):
        for values in ((70, 16, 0), (8, 65, 0), (4, 16, 5)):
            with self.subTest(values=values), self.assertRaises(ValueError):
                adaptive_budget(*values)

    def test_extended_sf_includes_ldro_and_shared_retries(self):
        rows = extended_sf_rows()
        self.assertEqual([118_016, 215_552, 390_144, 698_368, 1_560_576, 2_793_472],
                         [row["data_air_us"] for row in rows])
        self.assertEqual([8, 8, 5, 2, 0, 0], [row["max_at_sf_with_others_at_sf7"] for row in rows])
        self.assertEqual(-5_981_600, rows[-1]["headroom_one_us"])
        self.assertEqual(77_408, mixed_sf_budget([7] * 6 + [10] * 2, 32)["headroom_us"])
        self.assertEqual(-2_244_000, mixed_sf_budget([7] * 5 + [10] * 3, 32)["headroom_us"])
        self.assertEqual(mixed_sf_budget([7] * 7 + [12], 32), mixed_sf_budget([12] + [7] * 7, 32))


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
        self.assertEqual(12_665_760, secure_budget([10])["reserved_us"])
        self.assertEqual([3, 2, 2, 1], [row["clients"] for row in secure_report()["budget"]])

    def test_rotation_sweeps_match_the_protocol_tables(self):
        self.assertEqual([645, 960, 960, 1920, 975], secure_report()["sweep_s"][128])
        self.assertEqual([240, 240, 285, 645], [rotation_sweep_s(128, [sf] * 128) for sf in range(7, 11)])
        with self.assertRaises(ValueError):
            rotation_sweep_s(1, [12], secure=True)

if __name__ == "__main__":
    unittest.main()
