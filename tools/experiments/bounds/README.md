# Bounds of the report

Use `wait_bound.py` for the conditional wait in sent Beacons and `age_bound.py` for the numerical evaluation of the age relaxation. The first is an analytical enumeration and the second uses modeled traces.

| Program | Result | Class |
|---|---|---|
| `wait_bound.py` | Proposition 3 bounds H and H_r at five airtime limits, with the full Builder search and with or without a compact list. | `ANALYTICAL` |
| `wait_search.cpp` | Longest observed wait in hostile searches of the firmware slot planner. | `MODEL` |
| `score_exponent.cpp` | The planner's selected span when the score divides by powers of the gap other than the square. | `MODEL` |
| `age_bound.cpp`, `age_bound.py` | Numerical estimate of the Proposition 4 relaxation on the wire v9 traces, alongside five designs. | `MODEL` |

Run the commands from the repository root. The last command uses the built [study engine](../engine/README.md) at `.pio/engine/span`.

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

## Wait in sent Beacons

The [proof and its premises](../../../docs/research/README.md#bound-on-the-wait) cover a 32 B payload ceiling and an assignment or authenticated reception. The wait includes Beacons whose spans the Gateway took back in full or in part.

`wait_search` takes the airtime limit in ppm (0 for no limit), SF pattern (0 to 2), number of Beacons and seed. Its fifth argument of 1 takes back two of every three spans. Values 2 and 3 use the firmware's `DeadSpan` rule, which can take back only part of a span after a later answer. A sixth argument of 1 to 3 adds DATA in rescue slots. `wait_search floor PPM SF` shows the table chosen for 1 to 128 overdue Clients at one SF for comparison with the proof's score floor. `wait_search cases` covers the three steady networks in which a turn list could starve a Client through all 300 Beacons. It fails if a wait exceeds 35 Beacons. [Recorded search](../../../logs/test/iteration-100-wait-trap.md)

## Span score and age relaxation

The exponent check builds against the copy of the header written by `sed`. The firmware score keeps the square. Pass an argument from 0 to 5 for one case, or omit it to run all six in about a minute. The command fails if the exponent has no effect. [Exponent results](../../../logs/test/iteration-100-score-exponent.md)

The numerical age calculation uses periodic samples and the study's 32 B records. Its quadrature has no certified error bound. See [Proposition 4](../../../docs/research/README.md#lower-bound-on-the-age) for the analytical result and the assumptions about fading, admission and feedback. [Numerical rows](../../../logs/test/iteration-090-wire-v9-bound.csv)
