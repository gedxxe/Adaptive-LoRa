# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
import unittest
from unittest.mock import patch

import regional_profiles as rf


class RegionalReportTests(unittest.TestCase):
    def test_report_has_limits_sources_and_offered_load_for_every_profile(self):
        report = rf.compliance_report()
        self.assertEqual("MODEL", report["evidence_class"])
        self.assertEqual("NOT MEASURED", report["physical"])
        expected = {
            "ID_920_923": "rf_channel_not_permitted",
            "US_FCC_15_249": "rf_eirp_exceeds_limit",
            "US_FCC_15_247_FHSS": "rf_hopping_required",
            "EU_868_SRD": "rf_band_outside_board",
        }
        self.assertEqual(set(expected), set(report["profiles"]))
        for name, profile in report["profiles"].items():
            self.assertTrue(profile["legal_basis"])
            for source in profile["sources"].values():
                self.assertTrue(source["url"].startswith("https://"))
                self.assertTrue(source["clause"])
            for role in profile["roles"].values():
                self.assertEqual(expected[name], role["bench_default_result"])
                self.assertEqual([7, 8, 9, 10], [frame["data_sf"] for frame in role["uniform_sf_frames"]])
                for frame in role["uniform_sf_frames"]:
                    self.assertEqual(240 * frame["frame_tx_us"], frame["offered_tx_us_per_hour"])

        gateway = report["profiles"]["ID_920_923"]["roles"]["gateway"]
        client = report["profiles"]["ID_920_923"]["roles"]["client"]
        # The capacity table of docs/en/SCHEDULED_LINK.md, and the packets of docs/en/RF_PROFILES.md.
        self.assertEqual([32, 32, 21, 13], [frame["slots"] for frame in gateway["uniform_sf_frames"]])
        self.assertEqual([922624, 922624, 820224, 738304],
                         [frame["frame_tx_us"] for frame in gateway["uniform_sf_frames"]])
        self.assertEqual([143616, 256512, 472064, 862208],
                         [frame["frame_tx_us"] for frame in client["uniform_sf_frames"]])
        self.assertEqual(3168384, gateway["reserved_tx_us"])
        self.assertEqual(3107968, client["reserved_tx_us"])
        self.assertEqual(36_000_000 - 240 * 922624, gateway["uniform_sf_frames"][0]["duty_margin_us_per_hour"])
        fhss = report["profiles"]["US_FCC_15_247_FHSS"]["roles"]
        self.assertEqual(-768384, fhss["gateway"]["dwell_margin_us_per_packet"])
        self.assertEqual(-707968, fhss["client"]["dwell_margin_us_per_packet"])
        self.assertIsNone(report["profiles"]["US_FCC_15_249"]["roles"]["gateway"]["uniform_sf_frames"][0]["duty_margin_us_per_hour"])

    def test_installation_boundaries_fail_closed(self):
        profile = "US_FCC_15_249"
        for gateway in (True, False):
            self.assertIsNone(rf.check(profile, 1, 902063, -9, -100, 300, False, gateway))
            self.assertIsNone(rf.check(profile, 1, 927937, 22, -100, 300, False, gateway))
            self.assertEqual("invalid_tx_power", rf.check(profile, 1, 915000, -10, -100, 300, False, gateway))
            self.assertEqual("invalid_tx_power", rf.check(profile, 1, 915000, 23, -100, 300, False, gateway))
            self.assertIsNone(rf.check(profile, 1, 915000, -3, 7, 0, False, gateway))
            self.assertEqual("rf_eirp_exceeds_limit", rf.check(profile, 1, 915000, -3, 8, 0, False, gateway))
        with patch.dict(rf.PROFILES[profile], evidence="NOT_VERIFIED"):
            self.assertEqual("rf_profile_not_verified", rf.check(profile, 1, 915000, -9, 0, 0, False, False))


if __name__ == "__main__":
    unittest.main()
