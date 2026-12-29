# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Independent LoRa time-on-air reference for the SX1261/2 parameter space.

Written from the Semtech SX1261/2 datasheet, section 6.1.4, and AN1200.13
with exact rational arithmetic. It shares no code with include/lora_airtime.h.
The grid digest ties both implementations: test/test_airtime checks the same
digest over the same grid, and tools/test_lora_airtime.py checks that the C++
test still names the digest computed here.

    python tools/lora_airtime.py --sf 9 --bw 125 --length 113
    python tools/lora_airtime.py --digest
"""
import argparse
from fractions import Fraction
import math
import struct

# SX1262 LoRa bandwidths in kHz, each 500 kHz divided by an integer.
BANDWIDTHS_KHZ = {
    "7.8": Fraction(500, 64), "10.4": Fraction(500, 48), "15.6": Fraction(500, 32), "20.8": Fraction(500, 24),
    "31.25": Fraction(500, 16), "41.7": Fraction(500, 12), "62.5": Fraction(500, 8), "125": Fraction(125),
    "250": Fraction(250), "500": Fraction(500),
}
BANDWIDTH_ORDER = tuple(BANDWIDTHS_KHZ)  # Same order as lora::Bandwidth.
LDRO_MODES = ("auto", "off", "on")       # Same order as lora::Ldro.
LDRO_THRESHOLD_MS = Fraction(16)         # RadioLib 7.8.1 SX126x::setModulationParams.

# The grid that both digests cover.
GRID_SF = range(5, 13)
GRID_CR = range(5, 9)
GRID_PREAMBLE = (1, 8, 12, 65535)
GRID_LENGTH = range(0, 256)


def symbol_ms(sf, bw_khz):
    return Fraction(2 ** sf) / bw_khz


def ldro_on(sf, bw_khz, mode):
    return mode == "on" or (mode == "auto" and symbol_ms(sf, bw_khz) >= LDRO_THRESHOLD_MS)


def time_on_air_us(sf, bw_khz, cr, preamble, crc, explicit_header, ldro, length):
    """Exact time on air in microseconds as a Fraction."""
    if not 5 <= sf <= 12 or not 5 <= cr <= 8 or preamble < 1 or not 0 <= length <= 255:
        raise ValueError("parameters outside the SX1262 range")
    de = 1 if ldro_on(sf, bw_khz, ldro) else 0
    if sf in (5, 6):
        sync = Fraction(25, 4)  # 6.25 symbols
        numerator = 8 * length + 16 * crc - 4 * sf + 20 * explicit_header
    else:
        sync = Fraction(17, 4)  # 4.25 symbols
        numerator = 8 * length + 16 * crc - 4 * sf + 8 + 20 * explicit_header
    groups = max(math.ceil(Fraction(numerator, 4 * (sf - 2 * de))), 0)
    symbols = preamble + sync + 8 + groups * cr
    return symbols * symbol_ms(sf, bw_khz) * 1000


def grid():
    for sf in GRID_SF:
        for bw_index, bw in enumerate(BANDWIDTH_ORDER):
            for cr in GRID_CR:
                for preamble in GRID_PREAMBLE:
                    for crc in (0, 1):
                        for header in (0, 1):
                            for ldro_index, ldro in enumerate(LDRO_MODES):
                                yield sf, bw_index, bw, cr, preamble, crc, header, ldro_index, ldro


def digest():
    """FNV-1a 64 over the little-endian microsecond values of the whole grid."""
    value = 0xCBF29CE484222325
    count = 0
    for sf, _, bw, cr, preamble, crc, header, _, ldro in grid():
        for length in GRID_LENGTH:
            air = time_on_air_us(sf, BANDWIDTHS_KHZ[bw], cr, preamble, crc, header, ldro, length)
            if air.denominator != 1:
                raise ValueError("an SX1262 airtime must be a whole number of microseconds")
            for byte in struct.pack("<Q", int(air)):
                value = ((value ^ byte) * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF
            count += 1
    return value, count


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--sf", type=int, default=7)
    parser.add_argument("--bw", choices=BANDWIDTH_ORDER, default="125")
    parser.add_argument("--cr", type=int, default=5, help="coding-rate denominator, 5..8")
    parser.add_argument("--preamble", type=int, default=8)
    parser.add_argument("--no-crc", action="store_true")
    parser.add_argument("--implicit", action="store_true")
    parser.add_argument("--ldro", choices=LDRO_MODES, default="auto")
    parser.add_argument("--length", type=int, default=0)
    parser.add_argument("--digest", action="store_true", help="print the grid digest instead")
    args = parser.parse_args(argv)
    if args.digest:
        value, count = digest()
        print(f"grid_points={count},digest=0x{value:016X}")
        return
    air = time_on_air_us(args.sf, BANDWIDTHS_KHZ[args.bw], args.cr, args.preamble, int(not args.no_crc),
                         int(not args.implicit), args.ldro, args.length)
    print(f"time_on_air_us={air}")


if __name__ == "__main__":
    main()
