# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Compare the airtime engine with RadioLib 7.8.1's SX126x calculation.

The tool copies the LoRa branch of SX126x::calculateTimeOnAir verbatim from
the RadioLib source that PlatformIO installs for the firmware build, compiles
it next to include/lora_airtime.h with the host C++ compiler, and compares
both over every SF, bandwidth, coding rate, CRC and header setting and every
payload length from 0 to 255 B. RadioLib keeps the bandwidth as the float the
caller passes (125.0, 41.7, ...) and truncates the symbol time to whole
microseconds, so it differs from the exact symbol time for the bandwidths
that are not 500 kHz divided by a power of two. The tool reports the largest
difference per bandwidth.

    python tools/radiolib_airtime_crosscheck.py [--source PATH] [--compiler g++]
"""
import argparse
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
DEFAULT_SOURCE = (ROOT / ".pio/libdeps/heltec_wifi_lora_32_V3_secure/RadioLib/src/modules/SX126x/SX126x.cpp")
# Bandwidths as a RadioLib caller passes them, in lora::Bandwidth order.
RADIOLIB_BANDWIDTHS = ("7.8f", "10.4f", "15.6f", "20.8f", "31.25f", "41.7f", "62.5f", "125.0f", "250.0f", "500.0f")
EXACT = ("31.25f", "62.5f", "125.0f", "250.0f", "500.0f")

HARNESS = r"""
#include <cstdint>
#include <cstdio>
#include <cstddef>
#include "lora_airtime.h"
typedef unsigned long RadioLibTime_t;
struct LoraRate { uint8_t spreadingFactor; float bandwidth; uint8_t codingRate; };
struct LoraPacket { uint16_t preambleLength; bool implicitHeader; bool crcEnabled; bool ldrOptimize; };
struct DataRate_t { LoraRate lora; };
struct PacketConfig_t { LoraPacket lora; };
static RadioLibTime_t radiolibLora(DataRate_t dr, PacketConfig_t pc, size_t len) {
%BODY%
}
int main() {
    const float bandwidths[] = {%BANDWIDTHS%};
    unsigned long long compared = 0;
    for (int b = 0; b < 10; ++b) {
        unsigned long long worst = 0, differing = 0;
        for (uint8_t sf = 5; sf <= 12; ++sf)
            for (uint8_t cr = 5; cr <= 8; ++cr)
                for (int crc = 0; crc <= 1; ++crc)
                    for (int implicitHeader = 0; implicitHeader <= 1; ++implicitHeader)
                        for (size_t len = 0; len <= 255; ++len) {
                            // RadioLib's automatic LDRO rule: symbol length >= 16.0 ms.
                            const float symbolMs = float(uint32_t(1) << sf) / bandwidths[b];
                            const bool ldro = symbolMs >= 16.0f;
                            DataRate_t dr{{sf, bandwidths[b], cr}};
                            PacketConfig_t pc{{8, implicitHeader == 1, crc == 1, ldro}};
                            const unsigned long long lib = radiolibLora(dr, pc, len);
                            const adaptive_lora::lora::PhyParams p{sf, adaptive_lora::lora::kBandwidths[b], cr, 8,
                                crc == 1, implicitHeader == 0, adaptive_lora::lora::Ldro::AUTO};
                            const unsigned long long engine = adaptive_lora::lora::timeOnAirUs(p, len);
                            const unsigned long long diff = lib > engine ? lib - engine : engine - lib;
                            if (diff) ++differing;
                            if (diff > worst) worst = diff;
                            ++compared;
                        }
        std::printf("bandwidth_khz=%g,cases=32768,differing=%llu,max_abs_diff_us=%llu\n",
                    double(bandwidths[b]), differing, worst);
    }
    std::printf("compared=%llu\n", compared);
    return 0;
}
"""


def lora_branch(source_text):
    """The statements of the RADIOLIB_MODEM_LORA case, copied verbatim."""
    function = source_text.find("RadioLibTime_t SX126x::calculateTimeOnAir(")
    start = source_text.find("case RADIOLIB_MODEM_LORA: {", function)
    end = source_text.find("case RADIOLIB_MODEM_FSK:", start)
    if function < 0 or start < 0 or end < 0:
        raise ValueError("calculateTimeOnAir or its LoRa case was not found")
    body = source_text[start + len("case RADIOLIB_MODEM_LORA: {"):end].rstrip()
    if not body.endswith("}"):
        raise ValueError("unexpected end of the LoRa case")
    return body[:-1]


def run(source, compiler):
    body = lora_branch(Path(source).read_text(encoding="utf-8"))
    program = HARNESS.replace("%BODY%", body).replace("%BANDWIDTHS%", ", ".join(RADIOLIB_BANDWIDTHS))
    with tempfile.TemporaryDirectory() as folder:
        cpp = Path(folder) / "crosscheck.cpp"
        exe = Path(folder) / "crosscheck.exe"
        cpp.write_text(program, encoding="utf-8")
        subprocess.run([compiler, "-std=c++17", "-O2", "-I", str(ROOT / "include"), str(cpp), "-o", str(exe)],
                       check=True)
        output = subprocess.run([str(exe)], check=True, capture_output=True, text=True).stdout
    rows = {}
    for line in output.splitlines():
        match = re.match(r"bandwidth_khz=([0-9.]+),cases=\d+,differing=(\d+),max_abs_diff_us=(\d+)", line)
        if match:
            rows[match.group(1)] = (int(match.group(2)), int(match.group(3)))
    return output, rows


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--source", type=Path, default=DEFAULT_SOURCE)
    parser.add_argument("--compiler", default=shutil.which("g++") or "g++")
    args = parser.parse_args(argv)
    if not args.source.is_file():
        parser.exit(2, "RadioLib source not found; build the firmware once so PlatformIO installs RadioLib 7.8.1\n")
    output, rows = run(args.source, args.compiler)
    sys.stdout.write(output)
    exact = [rows[bw.rstrip("f").rstrip("0").rstrip(".")] for bw in EXACT]
    if any(differing for differing, _ in exact):
        print("result=mismatch_on_exact_bandwidths")
        return 1
    print("result=equal_on_bw31.25_62.5_125_250_500")
    return 0


if __name__ == "__main__":
    sys.exit(main())
