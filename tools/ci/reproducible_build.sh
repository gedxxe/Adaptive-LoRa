#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
# Build ENV twice from a clean build directory and require identical
# firmware, bootloader and partition images (docs/agents/VERIFY.md,
# reproducible images). Logs and digests go to LOGS.
# Usage: reproducible_build.sh ENV LOGS
set -eu
ENV=${1:?usage: reproducible_build.sh ENV LOGS}
LOGS=${2:?usage: reproducible_build.sh ENV LOGS}
mkdir -p "$LOGS"
for pass in 1 2; do
    rm -rf ".pio/build/$ENV"
    if ! pio run -e "$ENV" > "$LOGS/build-$pass.log" 2>&1; then
        cat "$LOGS/build-$pass.log"
        exit 1
    fi
    (cd ".pio/build/$ENV" && sha256sum firmware.bin bootloader.bin partitions.bin) > "$LOGS/sha256-$pass.txt"
done
grep "SOURCE_DATE_EPOCH" "$LOGS/build-1.log"
cat "$LOGS/sha256-1.txt"
if ! diff "$LOGS/sha256-1.txt" "$LOGS/sha256-2.txt"; then
    echo "reproducible build: the two clean builds differ" >&2
    exit 1
fi
echo "reproducible build: both clean builds match"
