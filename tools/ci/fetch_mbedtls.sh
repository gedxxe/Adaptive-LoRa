#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
# Download the pinned Mbed TLS release that the native tests compile
# (tools/native_secure_crypto.py) and verify its SHA-256 before use.
# Usage: tools/ci/fetch_mbedtls.sh DEST ; then set
# ADAPTIVE_LORA_MBEDTLS_DIR=DEST/mbedtls-3.6.6
set -eu
VERSION=3.6.6
SHA256=8fb65fae8dcae5840f793c0a334860a411f884cc537ea290ce1c52bb64ca007a
DEST=${1:?usage: fetch_mbedtls.sh DEST}
URL="https://github.com/Mbed-TLS/mbedtls/releases/download/mbedtls-$VERSION/mbedtls-$VERSION.tar.bz2"
mkdir -p "$DEST"
curl -fsSL --retry 3 -o "$DEST/mbedtls-$VERSION.tar.bz2" "$URL"
echo "$SHA256  $DEST/mbedtls-$VERSION.tar.bz2" | sha256sum -c -
tar -xjf "$DEST/mbedtls-$VERSION.tar.bz2" -C "$DEST"
grep -q "\"$VERSION\"" "$DEST/mbedtls-$VERSION/include/mbedtls/build_info.h"
echo "$DEST/mbedtls-$VERSION"
