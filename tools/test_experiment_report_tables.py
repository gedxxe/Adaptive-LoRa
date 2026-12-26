# SPDX-License-Identifier: GPL-3.0-only
"""Pin the values that the research report quotes from the retained runs."""
import unittest

from tools.experiments.report_tables import report

QUOTED = """\
mean_norm_age, seeds 1-20: lower 46, higher 2, interval includes 0 in 0
mean_norm_age, seeds 11-20: lower 46, higher 2, interval includes 0 in 0
mean_norm_age, Holm p < 0.05: lower 46, higher 2
max_gap_s, seeds 1-20: lower 0, higher 48, interval includes 0 in 0
no duty rule, unequal periods: gain over Rotation Mode -1.9 to 28.4 %, median 17.6 %
1 % duty, 16 Clients: gain over Rotation Mode 12.4 to 22.1 %, median 17.1 %
1 % duty, 64 and 128 Clients: gain over Rotation Mode 16.5 to 28.4 %, median 22.1 %
1 % duty, 64 and 128 Clients: FRESHNESS - FR_UNIFORM lower 0, higher 10, interval includes 0 in 6
128 Clients, MIXED: 78, 154, 281 sent frames; at 1 % duty 8.1 h, 15.2 h
Freshness Mode: runs above their bound 0 of 960, largest wait / bound 0.615
MAX_AGE, 1 % duty, 64 and 128 Clients: lower 8, higher 2, interval includes 0 in 6; mean lower in 11 of 16; Holm lower 7, higher 0; change -3.0 to +2.0 %, median -1.4 %
FR_NO_LEARN, 1 % duty, 64 and 128 Clients: lower 7, higher 1, interval includes 0 in 8; mean lower in 11 of 16; Holm lower 0, higher 0; change -1.9 to +1.5 %, median -0.6 %
336 h, 128 TWO_CLASS MIXED: Freshness Mode minus Rotation Mode -24.36 [-27.63, -21.09], -27.2 %
aoi_norm_mean: 17 scenarios, 14 after merging equal ones, lower 16, higher 1, interval includes 0 in 0; change -35.5 to 8.4 %, median -20.4 %
+23.1 [17.9, 28.3] profile=model_100000
mixed_reporting,aoi_norm_mean: 0.783, 0.645, -0.137 [-0.166, -0.108]
population_phase=population=128 / phase=restart,aoi_norm_mean: 85.25, 82.11, -3.14, [-7.09, 0.81], [-6.50, 0.02], 1.000
"""


class ReportTablesTest(unittest.TestCase):
    def test_quoted_lines_come_from_the_logs(self):
        lines = report().splitlines()
        for line in QUOTED.splitlines():
            self.assertIn(line, lines)


if __name__ == "__main__":
    unittest.main()
