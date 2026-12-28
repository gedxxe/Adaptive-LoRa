cd <SCRATCH>; ./build.sh <SCRATCH>/vb1.cpp <SCRATCH>/vb1
( for a in "1 1 14400 3 0.1 0.1 1 1 0 0 over1" "4 4 14400 3 0.1 0.1 1 1 0 0 over4" "32 4 14400 3 0.1 0.1 2 1 0 0 over32" "4 4 14400 60 0.1 0.1 3 1 0 0 normal4" "4 4 14400 60 0.1 0.1 4 1 700 0 clientresets" "4 4 14400 60 0.1 0.1 5 1 1500 1 bothresets" "4 4 14400 3 0.1 0.1 6 0 0 0 nolimit"; do echo $a; done ) | xargs -P 2 -L 1 ./vb1
