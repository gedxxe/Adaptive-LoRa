# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Summarize GCC -fstack-usage output (.su files) for the firmware sources.

Each .su line is "file:line:column:function<TAB>bytes<TAB>qualifier", where
the qualifier is static, dynamic or "dynamic,bounded". The report lists the
largest frames of the project's own sources and every frame that is not
static. A frame is one function's own stack; the deepest call chain is a
sum of frames and needs a call graph, which this tool does not build.

The numbers come from the compiler for the firmware target. They are a
compile-time analysis, not a measurement on the board.

Build with the flag in a separate folder, then run the report:

    PLATFORMIO_BUILD_DIR=.pio/stack-build PLATFORMIO_BUILD_FLAGS=-fstack-usage \
        pio run -e heltec_wifi_lora_32_V3_secure
    python tools/stack_report.py .pio/stack-build --top 25
"""
import argparse
import re
import sys
from pathlib import Path

LINE = re.compile(r"^(?P<where>.+):(?P<line>\d+):(?P<column>\d+):(?P<function>.+)\t(?P<bytes>\d+)\t(?P<kind>[a-z,]+)$")


def parse(text):
    """Return (source, function, bytes, kind) for every well-formed line."""
    frames = []
    for raw in text.splitlines():
        match = LINE.match(raw.strip("\r"))
        if not match:
            continue
        frames.append((match["where"].replace("\\", "/"), match["function"], int(match["bytes"]), match["kind"]))
    return frames


def project_frames(build, prefixes=("src/",)):
    """Frames of the project's own sources under a PlatformIO build folder."""
    frames = []
    for path in sorted(Path(build).rglob("*.su")):
        relative = path.relative_to(build).as_posix()
        own = any(f"/{prefix}" in f"/{relative}" for prefix in prefixes)
        if not own:
            continue
        frames.extend(parse(path.read_text(encoding="utf-8", errors="replace")))
    return frames


def report(frames, top):
    lines = []
    ordered = sorted(frames, key=lambda f: (-f[2], f[0], f[1]))
    lines.append(f"frames={len(frames)} largest={ordered[0][2] if ordered else 0}")
    for source, function, size, kind in ordered[:top]:
        lines.append(f"{size:6d} {kind:16s} {Path(source).name}: {function}")
    unbounded = [f for f in ordered if f[3] != "static"]
    lines.append(f"not_static={len(unbounded)}")
    for source, function, size, kind in unbounded:
        lines.append(f"{size:6d} {kind:16s} {Path(source).name}: {function}")
    return "\n".join(lines)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("build", help="PlatformIO build folder that holds the .su files")
    parser.add_argument("--top", type=int, default=25)
    args = parser.parse_args(argv)
    frames = project_frames(args.build)
    if not frames:
        print("no .su files for src/ found; build with -fstack-usage first", file=sys.stderr)
        return 1
    print(report(frames, args.top))
    return 0


if __name__ == "__main__":
    sys.exit(main())
