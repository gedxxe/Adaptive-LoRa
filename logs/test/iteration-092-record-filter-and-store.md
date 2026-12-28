# Repeat filter and flash store, two host tests

Iteration 092, `HOST_SM`, firmware sources of `a32f0ac`. Commit `0c74b3b4a59d69e611f3ce557634a8aa15b27ec6` holds the programs and their output in `test/exploration-092/`.
Made by one reviewer, checked by its author only.

## Repeats without a Gateway reset (ERR-242)

| Gap between accepted numbers | 1 | 8 | 10 | 16 | 32 | 64 or more |
|---|---:|---:|---:|---:|---:|---:|
| Newer accepted records until it is forgotten | 256 | 32 | 28 | 16 | 8 | 4 |

Complete runtime on the virtual bench, 4 h each, no resets, 10 % of Beacons and DATA lost:

| Clients | Interval | Seeds | Records at the application | Offered twice |
|---:|---:|---:|---:|---:|
| 4 | 3 s | 1 to 6 | 10,671 | 14, at least 1 with each seed |
| 8 | 3 s | 1 to 4 | 14,143 | 17, none with seed 2 |
| 4, no airtime limit | 3 s | 6 | 5,544 | 49 |
| 4 | 15 s | 1 to 4 | 7,256 | 0 |

With only Beacons lost: 1 in 4 runs (4 Clients, 3 s). In the ten repeats that I traced (4 live Clients, seed 1 with 4 registered and seed 2 with 32), 5 to 13 newer records had been accepted. Programs: `poc2.cpp`, `vb1.cpp`, `vb2.cpp`.

## A cut erase of the oldest sector (ERR-243)

Host model, each programmed bit flipped to 1 with probability p, serial 70, 2,000 trials: refused in 3.0 % (p = 0.001), 18.9 % (0.01), 34.1 % (0.03), 3.0 % (0.2), 0 % (0.5). How the real flash looks in a cut erase is NOT MEASURED, and the cut must fall into the erase. The existing test cuts the erase only as a prefix of bytes set to 0xFF.
