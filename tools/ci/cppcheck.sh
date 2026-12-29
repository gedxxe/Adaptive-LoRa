#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
# cppcheck over the project firmware sources in the host configuration of
# the native tests (docs/en/CI.md). Any warning, performance or portability
# finding fails. A finding is fixed in the source; a false positive gets an
# inline "cppcheck-suppress" comment with the reason on the line above.
set -eu
cd "$(dirname "$0")/../.."
JOBS=$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 2)
cppcheck --version
cppcheck --std=c++17 --language=c++ --enable=warning,performance,portability \
    --inline-suppr --error-exitcode=1 --max-configs=1 -j "$JOBS" --quiet \
    --suppress=missingIncludeSystem \
    -DADAPTIVE_LORA_NATIVE_TEST=1 -Isrc -Iinclude -Itest/support/platform \
    src tools/experiments/engine tools/ci/fuzz
echo "cppcheck: no findings"
