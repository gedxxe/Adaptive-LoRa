# Bounds of the report

| Program | Result | Class |
|---|---|---|
| `wait_bound.py` | Proposition 3: wait bounds H and H_r at each of the five evaluated limits with the full Builder search, for tables with and without a compact list | `ANALYTICAL` |
| `wait_search.cpp` | Longest wait for a table slot that a search with hostile announcements found, on the slot tables of the firmware | `MODEL` |
| `score_exponent.cpp` | Span that the planner chooses if the score divides by another power of the spacing than the square | `MODEL` |
| `age_bound.cpp`, `age_bound.py` | Proposition 4: lower bound on the age for the traces of a seed, next to five designs of the study | `MODEL` |

From the root of the repository, with the engine of the [study](../engine/README.md) in `.pio/engine/span`:

```sh
python -m tools.experiments.bounds.wait_bound
S="src/common/protocol/freshness_scheduler.cpp src/common/protocol/multiclient_protocol.cpp src/common/protocol/frame_codec.cpp"
c++ -std=c++17 -O2 -Iinclude -Isrc -o .pio/engine/wait_search tools/experiments/bounds/wait_search.cpp $S
.pio/engine/wait_search cases
.pio/engine/wait_search 10000 0 2400 1
.pio/engine/wait_search 10000 0 2400 1 1
.pio/engine/wait_search 10000 0 1200 1 0 1
.pio/engine/wait_search 10000 0 1200 1 2
sed -e 's|(gap \* gap)|std::pow(gap, gExp)|' -e 's|(float(frames) \* float(frames))|std::pow(float(frames), gExp)|' \
    -e 's|^namespace adaptive_lora::span_schedule {|inline float gExp = 2;\n&|' src/common/protocol/span_schedule.h > .pio/engine/span_exponent.h
c++ -std=c++17 -O2 -Iinclude -Isrc -Isrc/common/protocol -I.pio/engine -o .pio/engine/score_exponent \
    tools/experiments/bounds/score_exponent.cpp
.pio/engine/score_exponent
c++ -std=c++20 -O3 -Iinclude -Isrc -o .pio/engine/age_bound tools/experiments/bounds/age_bound.cpp \
    src/app/adr_policy.cpp $S src/common/radio/airtime_accountant.cpp
python -m tools.experiments.bounds.age_bound .pio/engine/age_bound .pio/engine/span --out .pio/bound.csv
```

The bound covers periodic samples and records of 32 B. `wait_search` takes the limit in ppm (0 for none), the SF pattern
(0 to 2), the number of Beacons and a seed. A fifth argument of 1 takes back two of three spans, as after a Beacon that
nobody heard. With 2 or 3 the `DeadSpan` of the firmware decides, and a later answer can leave a span that is taken back only in part. The reported waits and bounds count every sent Beacon, also those whose spans are taken back in full or in part. A sixth argument (1 to 3) adds DATA in rescue slots. `wait_search floor PPM SF` prints the table that the Builder chooses for 1 to 128 overdue Clients at one SF; the test compares its score with the floor of the proof. `wait_search cases` runs three steady networks in which a
turn list once kept some Clients without a slot for all 300 Beacons. It fails if a wait is longer than 35 Beacons.

`score_exponent` needs the copy of the header that `sed` writes. The firmware keeps the square. An argument from 0 to 5 runs one case, and without one all six run in about a minute. It fails if the exponent has no effect. [Result](../../../logs/test/iteration-100-score-exponent.md).
