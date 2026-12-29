# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Compile the installed ESP-IDF Mbed TLS sources into the native tests."""
import os
from pathlib import Path

Import("env")  # type: ignore[name-defined]  # PlatformIO SCons hook.

core = Path(os.environ.get("PLATFORMIO_CORE_DIR", Path.home() / ".platformio"))
installed = core / "packages/framework-espidf/components/mbedtls/mbedtls"
mbed = Path(os.environ.get("ADAPTIVE_LORA_MBEDTLS_DIR", installed))
version = mbed / "include/mbedtls/build_info.h"
if not version.is_file() or '"3.6.6"' not in version.read_text(encoding="utf-8"):
    raise RuntimeError("the native tests require Mbed TLS 3.6.6 sources (set ADAPTIVE_LORA_MBEDTLS_DIR)")

support = Path(env.subst("$PROJECT_DIR")) / "test/support/platform"
env.Append(CPPPATH=[str(mbed / "include"), str(mbed / "library"), str(support)])
env.Append(CPPDEFINES=[("MBEDTLS_CONFIG_FILE", r'\"secure_mbedtls_config.h\"')])
# CI sanitizer runs (docs/en/CI.md): ADAPTIVE_LORA_SANITIZE=1 instruments the
# tests, the production modules and Mbed TLS with AddressSanitizer and
# UndefinedBehaviorSanitizer, and any report fails the run.
if os.environ.get("ADAPTIVE_LORA_SANITIZE") == "1":
    sanitize = ["-fsanitize=address,undefined", "-fno-omit-frame-pointer", "-fno-sanitize-recover=all"]
    env.Append(CCFLAGS=sanitize, LINKFLAGS=sanitize)
crypto = env.Clone()
crypto.Replace(CC=os.environ.get("CC", "gcc"))
crypto.ProcessUnFlags(["-std=c++17"])
# Optimize only the library. Signature checks for 128 simulated Clients dominate run time.
crypto.Append(CCFLAGS=["-O2"])
sources = (
    "aes", "aesni", "asn1parse", "asn1write", "bignum", "bignum_core", "bignum_mod",
    "bignum_mod_raw", "ccm", "cipher", "cipher_wrap", "constant_time", "ctr_drbg",
    "ecdsa", "ecp", "ecp_curves", "ecp_curves_new", "hkdf", "hmac_drbg",
    "md", "platform", "platform_util", "sha256",
)
crypto.BuildSources("$BUILD_DIR/mbedtls", str(mbed / "library"),
                    src_filter=["-<*>"] + [f"+<{source}.c>" for source in sources])
for source in sources:
    crypto.Depends(f"$BUILD_DIR/mbedtls/{source}.o", str(support / "secure_mbedtls_config.h"))
crypto.BuildSources("$BUILD_DIR/mbedtls_zeroize", str(support), src_filter=["-<*>", "+<mbedtls_zeroize.c>"])
