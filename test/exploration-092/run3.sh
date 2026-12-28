cd <SCRATCH>/tree; M=$HOME/.local/share/dev/mbedtls-3.6.6; O=<SCRATCH>/obj
F="-I src -I include -I test/support/platform -I $M/include -I $M/library -I <WORKSPACE>/092-review/.pio/libdeps/native/Unity/src -D ADAPTIVE_LORA_NATIVE_TEST=1 -D UNITY_SUPPORT_64 -include cfg.h"
cp $O/lib.a ../fix/lib.a
for f in multiclient_link flash_record_store; do g++ -std=c++17 -O2 $F -I src/app -c ../fix/$f.cpp -o ../fix/s_src_app_$f.cpp.o; done
ar r ../fix/lib.a ../fix/*.o
g++ -std=c++17 -O2 $F -o ../fix/poc1 ../poc1.cpp ../fix/lib.a; ../fix/poc1 | grep ATTACK
g++ -std=c++17 -O2 $F -o ../fix/poc2 ../poc2.cpp ../fix/lib.a; ../fix/poc2 | grep 'serial=70'
for t in test_delivery test_wire_v9_pair test_wire_v9_security test_fault_injection; do g++ -std=c++17 -O2 $F -o ../fix/$t test/$t/test_main.cpp ../fix/lib.a && ../fix/$t | grep -E 'FAIL|Tests'; done
cd ..; ( for a in "4 4 14400 10 0.1 0 11 1 0 0 p10" "4 4 14400 15 0.1 0 12 1 0 0 p15" "4 4 14400 20 0.1 0 13 1 0 0 p20" "4 4 14400 30 0.1 0.1 14 1 0 0 p30" "8 8 14400 15 0.1 0.1 15 1 900 1 p15resets"; do echo $a; done ) | xargs -P 2 -L 1 ./vb2 | grep -v '^$'
