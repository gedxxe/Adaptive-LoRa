cd <SCRATCH>; for x in poc1 poc2 vb2 t; do ./build.sh <SCRATCH>/$x.cpp <SCRATCH>/$x; done
./poc1 | grep ATTACK; ./poc2 | grep -v '^$'; ./t
( for a in "4 4 14400 3 0.1 0.1 1 1 0 0 over4" "32 4 14400 3 0.1 0.1 2 1 0 0 over32" ; do echo $a; done ) | xargs -P 2 -L 1 ./vb2 | grep -v '^$'
