# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Locate the native C++17 compiler used by the tools tests."""

from functools import lru_cache
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


def host_binary(folder, name):
    return Path(folder) / (name + ".exe" if os.name == "nt" else name)


@lru_cache(maxsize=None)
def supports_cpp17(compiler):
    with tempfile.TemporaryDirectory(prefix="host-cxx-") as folder:
        source = Path(folder) / "probe.cpp"
        binary = host_binary(folder, "probe")
        source.write_text("#include <algorithm>\n"
                          "#include <unordered_set>\n"
                          "static_assert(std::clamp(2, 0, 1) == 1);\n"
                          "int main() {}\n", encoding="ascii")
        try:
            build = subprocess.run([compiler, "-std=c++17", str(source), "-o", str(binary)],
                                   capture_output=True, timeout=90)
            return build.returncode == 0 and subprocess.run([str(binary)], timeout=10).returncode == 0
        except (OSError, subprocess.TimeoutExpired):
            return False


def require_host_cxx():
    name = os.environ.get("CXX") or "g++"
    compiler = shutil.which(name)
    if not compiler or (os.name == "nt" and not supports_cpp17(compiler)):
        raise unittest.SkipTest(f"{Path(name).name} cannot build and run the native C++17 probe. Set CXX to a suitable compiler.")
    return compiler
