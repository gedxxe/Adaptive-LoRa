#!/bin/bash
# usage: build.sh <main.cpp> <out>; compiles the production sources once
set -e
T=<SCRATCH>/tree; O=<SCRATCH>/obj; M=$HOME/.local/share/dev/mbedtls-3.6.6
U=<WORKSPACE>/092-review/.pio/libdeps/native/Unity/src
F="-I $T/src -I $T/include -I $T/test/support/platform -I $M/include -I $M/library -I $U -D ADAPTIVE_LORA_NATIVE_TEST=1 -D UNITY_SUPPORT_64 -include $T/cfg.h"
mkdir -p $O; cd $T
if [ ! -f $O/lib.a ]; then
  { for s in aes aesni asn1parse asn1write bignum bignum_core bignum_mod bignum_mod_raw ccm cipher cipher_wrap constant_time ctr_drbg ecdsa ecp ecp_curves ecp_curves_new hkdf hmac_drbg md platform platform_util sha256; do echo "gcc -O2 $F -c $M/library/$s.c -o $O/m_$s.o"; done
    echo "gcc -O2 $F -c test/support/platform/mbedtls_zeroize.c -o $O/m_zero.o"; echo "gcc -O2 $F -c $U/unity.c -o $O/unity.o"
    for f in $(find src/common src/app -name '*.cpp'); do echo "g++ -std=c++17 -O2 $F -c $f -o $O/s_$(echo $f | tr / _).o"; done; } > $O/cmds; split -l 1 -a 3 $O/cmds $O/job_; ls $O/job_* | xargs -P 2 -n 1 sh -e
  ar rcs $O/lib.a $O/*.o
fi
g++ -std=c++17 -O2 $F -o $2 $1 $O/lib.a
