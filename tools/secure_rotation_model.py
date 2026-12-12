# SPDX-License-Identifier: GPL-3.0-only
"""Run the rotating v7 scheduler on a seeded shared-channel model."""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--seed", type=int, default=42)
    parser.add_argument("--frames", type=int, default=5760)
    parser.add_argument("--capacity", action="store_true",
                        help="run the fixed-SF capacity grid (frames are 15 s channel samples)")
    parser.add_argument("--request-sf-start", action="store_true", help="build option ADAPTIVE_LORA_REQUEST_SF_START")
    parser.add_argument("--early-downshift", action="store_true", help="build option ADAPTIVE_LORA_EARLY_DOWNSHIFT")
    parser.add_argument("--sf10-retry", action="store_true", help="build option ADAPTIVE_LORA_SF10_RETRY")
    args = parser.parse_args()
    if args.capacity and (args.request_sf_start or args.early_downshift or args.sf10_retry):
        parser.error("--capacity uses fixed DATA SFs and does not accept ADR options")
    options = [f"-DADAPTIVE_LORA_REQUEST_SF_START={int(args.request_sf_start)}",
               f"-DADAPTIVE_LORA_EARLY_DOWNSHIFT={int(args.early_downshift)}",
               f"-DADAPTIVE_LORA_SF10_RETRY={int(args.sf10_retry)}"]
    root = Path(__file__).resolve().parents[1]
    sources = ["tools/secure_rotation_model.cpp", "src/app/adr_policy.cpp",
               "src/common/protocol/multiclient_protocol.cpp", "src/common/protocol/frame_codec.cpp"]
    with tempfile.TemporaryDirectory(prefix="adaptive-lora-model-") as directory:
        program = Path(directory) / ("rotation.exe" if os.name == "nt" else "rotation")
        subprocess.run([
            os.environ.get("CXX", "g++"), "-std=c++17", "-O2", "-Wall", "-Wextra", "-Werror",
            "-Iinclude", "-Isrc", *options, *sources, "-o", str(program),
        ], cwd=root, check=True)
        scenario = ["capacity"] if args.capacity else []
        subprocess.run([str(program), str(args.seed), str(args.frames), *scenario], check=True)


if __name__ == "__main__":
    main()
