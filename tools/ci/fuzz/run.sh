#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Run every fuzz target built by build.sh for SECONDS each, after replaying
# its corpus. A crash, a sanitizer report or a failed oracle stops the run;
# libFuzzer saves the input in OUT/artifacts/<target>/ (docs/en/CI.md).
# Usage: run.sh OUT SECONDS
set -eu
OUT=${1:?usage: run.sh OUT SECONDS}
SECONDS_EACH=${2:?usage: run.sh OUT SECONDS}
TARGETS="frame_codec role_record console"
export ASAN_OPTIONS="${ASAN_OPTIONS:-detect_leaks=1:abort_on_error=1}"
export UBSAN_OPTIONS="${UBSAN_OPTIONS:-print_stacktrace=1:halt_on_error=1}"
for target in $TARGETS; do
    mkdir -p "$OUT/artifacts/$target"
    "$OUT/fuzz_$target" -runs=0 "$OUT/corpus/$target"
    "$OUT/fuzz_$target" -max_total_time="$SECONDS_EACH" -timeout=10 -rss_limit_mb=2048 -max_len=512 \
        -print_final_stats=1 -artifact_prefix="$OUT/artifacts/$target/" "$OUT/corpus/$target"
done
echo "fuzz: $TARGETS ran $SECONDS_EACH s each without a finding"
