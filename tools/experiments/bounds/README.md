# Bounds of the report

| Program | Result | Class |
|---|---|---|
| `wait_bound.py` | Proposition 3: wait bound at each of the five evaluated limits with the full Builder search | `ANALYTICAL` |
| `wait_search.cpp` | Longest wait for a table slot that a search with hostile announcements found, on the slot tables of the firmware | `MODEL` |
| `age_bound.cpp`, `age_bound.py` | Proposition 4: lower bound on the age for the traces of a seed, next to five designs of the study | `MODEL` |

From the root of the repository, with the engine of the [study](../engine/README.md) in `.pio/engine/span`:

```sh
python -m tools.experiments.bounds.wait_bound
S="src/common/protocol/freshness_scheduler.cpp src/common/protocol/multiclient_protocol.cpp src/common/protocol/frame_codec.cpp"
c++ -std=c++17 -O2 -Iinclude -Isrc -o .pio/engine/wait_search tools/experiments/bounds/wait_search.cpp $S
.pio/engine/wait_search 10000 0 100000 1
c++ -std=c++20 -O3 -Iinclude -Isrc -o .pio/engine/age_bound tools/experiments/bounds/age_bound.cpp \
    src/app/adr_policy.cpp $S src/common/radio/airtime_accountant.cpp
python -m tools.experiments.bounds.age_bound .pio/engine/age_bound .pio/engine/span --out .pio/bound.csv
```

The bound covers periodic samples and records of 32 B. `wait_search` takes the limit in ppm (0 for none), the SF pattern
(0 to 2), the number of Beacons and a seed.
