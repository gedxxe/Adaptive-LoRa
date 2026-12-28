cd <SCRATCH>; ( echo "8 8 43200 60 0.3 0.2 21 1 1300 1 soak1pct"; echo "8 8 21600 60 0.3 0.2 22 0 200 1 soaknolimit" ) | xargs -P 2 -L 1 ./vb2 | grep -v 'AGAIN\|^$'
