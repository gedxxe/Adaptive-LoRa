#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Build the coverage-guided fuzz targets over the production parsers and
# write their seed corpus (docs/en/CI.md).
#
#   build.sh OUT            clang++ with libFuzzer, AddressSanitizer and
#                           UndefinedBehaviorSanitizer
#   build.sh --replay OUT   $CXX (default g++) with replay_main.cpp, for a
#                           compiler without libFuzzer
#
# OUT is relative to the repository root. OUT/fuzz_<target> are the
# binaries and OUT/corpus/<target> the seeds.
set -eu
MODE=libfuzzer
if [ "${1:-}" = "--replay" ]; then
    MODE=replay
    shift
fi
OUT=${1:?usage: build.sh [--replay] OUT}
case "$OUT" in
    /* | *' '*) echo "build.sh: OUT must be a relative path without spaces" >&2; exit 2 ;;
esac
# Relative paths keep a checkout whose path has spaces working.
cd "$(dirname "$0")/../../.."
FLAGS="-std=c++17 -g -O1 -Wall -Wextra -Werror -DADAPTIVE_LORA_NATIVE_TEST=1"
FLAGS="$FLAGS -Isrc -Iinclude -Itest/support/platform"
SOURCES="src/common/protocol/frame_codec.cpp src/common/protocol/multiclient_protocol.cpp
src/common/config/device_config.cpp src/common/config/rf_compliance.cpp src/app/provisioning_console.cpp"
TARGETS="frame_codec role_record console"

if [ "$MODE" = libfuzzer ]; then
    CXX=${CXX:-clang++}
    SANITIZE="-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer"
    OBJECT_FLAGS="$FLAGS $SANITIZE -fsanitize=fuzzer-no-link"
    LINK_FLAGS="$SANITIZE -fsanitize=fuzzer"
    DRIVER=
else
    CXX=${CXX:-g++}
    OBJECT_FLAGS=$FLAGS
    LINK_FLAGS=
    DRIVER=tools/ci/fuzz/replay_main.cpp
fi

mkdir -p "$OUT/obj"
OBJECTS=
for source in $SOURCES; do
    object="$OUT/obj/$(basename "$source" .cpp).o"
    # shellcheck disable=SC2086  # Flag lists split on purpose.
    $CXX $OBJECT_FLAGS -c "$source" -o "$object"
    OBJECTS="$OBJECTS $object"
done
for target in $TARGETS; do
    # shellcheck disable=SC2086
    $CXX $OBJECT_FLAGS $LINK_FLAGS "tools/ci/fuzz/fuzz_$target.cpp" $DRIVER $OBJECTS -o "$OUT/fuzz_$target"
    mkdir -p "$OUT/corpus/$target"
done
# The seed writer links the same objects without the fuzzer runtime.
SEED_LINK=
[ "$MODE" = libfuzzer ] && SEED_LINK=$SANITIZE
# shellcheck disable=SC2086
$CXX $OBJECT_FLAGS $SEED_LINK "tools/ci/fuzz/seeds.cpp" $OBJECTS -o "$OUT/seeds"
"$OUT/seeds" "$OUT/corpus"
echo "fuzz targets in $OUT: $TARGETS"
