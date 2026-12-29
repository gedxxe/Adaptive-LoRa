#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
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
SOURCES="src/common/protocol/frame_codec.cpp src/common/protocol/multiclient_protocol.cpp src/common/protocol/beacon_frame.cpp
src/common/config/device_config.cpp src/common/config/rf_compliance.cpp src/app/provisioning_console.cpp
src/common/protocol/secure_crypto.cpp src/app/secure_link.cpp"
TARGETS="frame_codec role_record console envelope credentials span_beacon span_data"

MBEDTLS=${ADAPTIVE_LORA_MBEDTLS_DIR:-}
if [ -z "$MBEDTLS" ]; then
    sh tools/ci/fetch_mbedtls.sh "$OUT/mbedtls"
    MBEDTLS="$OUT/mbedtls/mbedtls-3.6.6"
fi
grep -q '"3.6.6"' "$MBEDTLS/include/mbedtls/build_info.h"
CRYPTO_SOURCES="aes aesni asn1parse asn1write bignum bignum_core bignum_mod bignum_mod_raw
ccm cipher cipher_wrap constant_time ctr_drbg ecdsa ecp ecp_curves ecp_curves_new
hkdf hmac_drbg md platform platform_util sha256"

if [ "$MODE" = libfuzzer ]; then
    CXX=${CXX:-clang++}
    CC=${CC:-clang}
    SANITIZE="-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer"
    OBJECT_FLAGS="$FLAGS $SANITIZE -fsanitize=fuzzer-no-link"
    LINK_FLAGS="$SANITIZE -fsanitize=fuzzer"
    DRIVER=
    C_FLAGS="$SANITIZE -fsanitize=fuzzer-no-link"
else
    CXX=${CXX:-g++}
    CC=${CC:-gcc}
    OBJECT_FLAGS=$FLAGS
    LINK_FLAGS=
    DRIVER=tools/ci/fuzz/replay_main.cpp
    C_FLAGS=
fi

mkdir -p "$OUT/obj"
OBJECTS=
for source in $SOURCES; do
    object="$OUT/obj/$(basename "$source" .cpp).o"
    # shellcheck disable=SC2086  # Flag lists split on purpose.
    $CXX $OBJECT_FLAGS -I"$MBEDTLS/include" '-DMBEDTLS_CONFIG_FILE="secure_mbedtls_config.h"' -c "$source" -o "$object"
    OBJECTS="$OBJECTS $object"
done
for source in $CRYPTO_SOURCES; do
    object="$OUT/obj/mbedtls_$source.o"
    # shellcheck disable=SC2086
    $CC -std=c99 -g -O2 $C_FLAGS -I"$MBEDTLS/include" -Itest/support/platform \
        '-DMBEDTLS_CONFIG_FILE="secure_mbedtls_config.h"' -c "$MBEDTLS/library/$source.c" -o "$object"
    OBJECTS="$OBJECTS $object"
done
# shellcheck disable=SC2086
$CC -std=c99 -g -O2 $C_FLAGS -c test/support/platform/mbedtls_zeroize.c -o "$OUT/obj/mbedtls_zeroize.o"
OBJECTS="$OBJECTS $OUT/obj/mbedtls_zeroize.o"
for target in $TARGETS; do
    # shellcheck disable=SC2086
    $CXX $OBJECT_FLAGS $LINK_FLAGS -I"$MBEDTLS/include" '-DMBEDTLS_CONFIG_FILE="secure_mbedtls_config.h"' \
        "tools/ci/fuzz/fuzz_$target.cpp" $DRIVER $OBJECTS -o "$OUT/fuzz_$target"
    mkdir -p "$OUT/corpus/$target"
done
# The seed writer links the same objects without the fuzzer runtime.
SEED_LINK=
[ "$MODE" = libfuzzer ] && SEED_LINK=$SANITIZE
# shellcheck disable=SC2086
$CXX $OBJECT_FLAGS $SEED_LINK -I"$MBEDTLS/include" '-DMBEDTLS_CONFIG_FILE="secure_mbedtls_config.h"' \
    "tools/ci/fuzz/seeds.cpp" $OBJECTS -o "$OUT/seeds"
"$OUT/seeds" "$OUT/corpus"
echo "fuzz targets in $OUT: $TARGETS"
