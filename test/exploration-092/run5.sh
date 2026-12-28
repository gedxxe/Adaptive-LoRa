cd <SCRATCH>; one() { ./vb2 $1 $1 14400 $2 $3 $4 $5 1 0 0 s > o5_$1_$2_$3_$4_$5.txt; }; export -f one
( for seed in 1 2 3 4 5 6; do echo "4 3 0.1 0.1 $seed"; done; for seed in 1 2 3 4; do echo "4 3 0.1 0 $seed"; echo "8 3 0.1 0.1 $seed"; echo "4 15 0.1 0.1 $seed"; done; echo "4 3 0 0.1 1"; echo "4 3 0 0.1 2" ) | xargs -P 2 -L 1 bash -c 'one "$@"' _
