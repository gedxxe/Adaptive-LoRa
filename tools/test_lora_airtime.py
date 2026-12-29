# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""The independent airtime reference and its ties to the C++ engine and RadioLib."""
from fractions import Fraction
from pathlib import Path
import re
import shutil
import unittest

import lora_airtime as ref
import radiolib_airtime_crosscheck as crosscheck

ROOT = Path(__file__).resolve().parents[1]
BW125 = ref.BANDWIDTHS_KHZ["125"]


class AirtimeReferenceTests(unittest.TestCase):
    def test_known_values(self):
        # SF12, BW125, CR4/5, 10 B, explicit header, CRC, LDRO on.
        self.assertEqual(991232, ref.time_on_air_us(12, BW125, 5, 8, 1, 1, "auto", 10))
        # Longest wire-v7 DATA packet, 112 B at SF10: 1.108 s.
        self.assertEqual(1107968, ref.time_on_air_us(10, BW125, 5, 8, 1, 1, "auto", 112))
        # SF5 uses 6.25 sync symbols: (8 + 6.25 + 8) symbols of 0.256 ms, and an
        # empty implicit-header packet without CRC has no payload groups.
        self.assertEqual(Fraction(5696), ref.time_on_air_us(5, BW125, 5, 8, 0, 0, "auto", 0))

    def test_engine_test_names_the_python_digest(self):
        value, count = ref.digest()
        test = (ROOT / "test/test_airtime/test_main.cpp").read_text(encoding="utf-8")
        self.assertIn(f"kPythonGridDigest = 0x{value:016X}ull;", test)
        self.assertIn(f"kPythonGridPoints = {count};", test)

    def test_every_sx1262_airtime_is_whole_microseconds_and_ldro_thresholds_agree(self):
        for sf in ref.GRID_SF:
            for bw in ref.BANDWIDTHS_KHZ.values():
                symbol_us = ref.symbol_ms(sf, bw) * 1000
                self.assertEqual(1, symbol_us.denominator)
                self.assertFalse(16000 <= symbol_us < 16384)

    def test_invalid_parameters_raise(self):
        for args in ((4, 5, 8, 0), (13, 5, 8, 0), (9, 4, 8, 0), (9, 9, 8, 0), (9, 5, 0, 0), (9, 5, 8, 256)):
            sf, cr, preamble, length = args
            with self.assertRaises(ValueError):
                ref.time_on_air_us(sf, BW125, cr, preamble, 1, 1, "auto", length)


class RadioLibCrosscheckTests(unittest.TestCase):
    FIXTURE = """
RadioLibTime_t SX126x::calculateTimeOnAir(ModemType_t modem, DataRate_t dr, PacketConfig_t pc, size_t len) {
  switch (modem) {
    case RADIOLIB_MODEM_LORA: {
      return(1);
    }
    case RADIOLIB_MODEM_FSK: {
      return(2);
    }
  }
}
"""

    def test_lora_branch_is_copied_verbatim(self):
        self.assertEqual("\n      return(1);\n    ", crosscheck.lora_branch(self.FIXTURE))
        with self.assertRaises(ValueError):
            crosscheck.lora_branch("int unrelated();")

    @unittest.skipUnless(crosscheck.DEFAULT_SOURCE.is_file() and shutil.which("g++"),
                         "RadioLib 7.8.1 source or a host compiler is not installed")
    def test_engine_equals_radiolib_on_exact_bandwidths(self):
        _, rows = crosscheck.run(crosscheck.DEFAULT_SOURCE, shutil.which("g++"))
        self.assertEqual(10, len(rows))
        for bw in ("31.25", "62.5", "125", "250", "500"):
            self.assertEqual((0, 0), rows[bw], bw)
        # RadioLib rounds 7.8125 kHz to the caller's 7.8 and truncates the symbol time.
        self.assertGreater(rows["7.8"][1], 0)
        source = crosscheck.DEFAULT_SOURCE.read_text(encoding="utf-8")
        self.assertTrue(re.search(r"symbolLength_us = \(\(uint32_t\)\(1000 \* 10\) << dr\.lora\.spreadingFactor\)",
                                  source))


if __name__ == "__main__":
    unittest.main()
