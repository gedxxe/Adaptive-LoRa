cd <SCRATCH>; ./fix/poc1 | grep ATTACK; ./fix/poc2 | grep 'serial=70'; for t in test_delivery test_wire_v9_pair test_wire_v9_security test_fault_injection; do echo $t; ./fix/$t | grep -E 'FAIL|Tests'; done
i=0; while read a; do ./vb2 $a > out_$i.txt & i=$((i+1)); [ $((i%2)) = 0 ] && wait; done <<'S'
4 4 14400 10 0.1 0 11 1 0 0 p10
4 4 14400 15 0.1 0 12 1 0 0 p15
4 4 14400 20 0.1 0 13 1 0 0 p20
4 4 14400 30 0.1 0.1 14 1 0 0 p30
8 8 14400 15 0.1 0.1 15 1 0 0 p15x8
8 8 14400 3 0.1 0.1 16 1 0 0 p3x8
4 4 14400 3 0 0 17 1 0 0 p3noloss
4 4 14400 3 0.02 0 18 1 0 0 p3loss2
S
wait; for f in out_?.txt; do grep VIRTUAL $f | cut -d, -f3-12; awk -F, '/^AUDIT/{split($4,a,"=");split($5,b,"=");split($6,c,"=");split($7,d,"=");A+=a[2];B+=b[2];C+=c[2];D+=d[2];n=$2}END{print n" accepted="A" app_got="B" twice="C" lost="D}' $f; grep -c AGAIN $f; done
