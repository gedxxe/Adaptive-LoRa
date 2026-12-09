# SPDX-License-Identifier: GPL-3.0-only
import unittest

from model_multiclient import Phy, airtime_us, rotation_sweep_s, secure_budget, secure_report


class SecureBudgetTests(unittest.TestCase):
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
        self.assertEqual(12_665_760, secure_budget([10])["reserved_us"])
        self.assertEqual([3, 2, 2, 1], [row["clients"] for row in secure_report()["budget"]])
        with self.assertRaises(ValueError):
            secure_budget([7] * 9)

    def test_rotation_sweeps_match_the_protocol_tables(self):
        self.assertEqual([645, 960, 960, 1920, 975], secure_report()["sweep_s"][128])
        self.assertEqual(645, rotation_sweep_s(128, [7] * 128))
        with self.assertRaises(ValueError):
            rotation_sweep_s(1, [12])


if __name__ == "__main__":
    unittest.main()
