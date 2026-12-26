# SPDX-License-Identifier: GPL-3.0-only
"""Predict which Clients the production selectors poll in the two-board study.

    python tools/bench_selector.py > logs/test/iteration-088-bench-selector.log

Eight Clients are registered and one exists. The program feeds the selectors
of src/ with that outcome, frame by frame, at DATA SF7 and 32 B. A poll of
the live Client fails with a fixed probability, 100 seeds per row. It also
prints the Clients per frame for each payload and SF. The poll outcomes are
assumed, so the shares are MODEL. The capacity and airtime are ANALYTICAL.
"""
import os
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
SOURCES = ("tools/bench_selector.cpp", "src/common/protocol/freshness_scheduler.cpp",
           "src/common/protocol/multiclient_protocol.cpp", "src/common/protocol/frame_codec.cpp")


def predict():
    with tempfile.TemporaryDirectory(prefix="bench-selector-") as work:
        program = Path(work) / ("bench_selector.exe" if os.name == "nt" else "bench_selector")
        subprocess.run([os.environ.get("CXX", "g++"), "-std=c++17", "-O2", "-Wall", "-Wextra", "-Werror", "-Iinclude",
                        "-Isrc", *SOURCES, "-o", str(program)], cwd=ROOT, check=True)
        return subprocess.run([str(program)], check=True, capture_output=True, text=True, timeout=60).stdout


if __name__ == "__main__":
    print(predict(), end="")
