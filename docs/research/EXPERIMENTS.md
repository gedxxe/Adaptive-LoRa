# How to repeat the results

Start with the archived rows to verify a result, or use the recorded commit to repeat its simulation. Run commands from the repository root with the project Python. A model run that builds the engine needs a C++17 compiler, `g++` by default or the compiler named in `CXX`. Repeating a run with the same inputs gives another execution of the same `MODEL` evidence.

[Report](README.md) · [Claims](CLAIMS.md) · [Study plans](../../tools/experiments/configs/STUDY_PLANS.md) · [Engine reference](../../tools/experiments/engine/README.md) · [Paper reproduction](../../REPRODUCE.md)

<a name="current-capacity-and-figure-checks"></a>

## Current capacity, claims and figure checks

| Result | Command | Expected output |
|---|---|---|
| Wire v11 capacity with the full 48 ms table clock guard | `python tools/model_span_frame.py` | With 32 B and a full Beacon, 11, 8, 5 and 3 table slots at SF7 to SF10. The CLI uses the last-frame guard even in this first-frame calculation. `--payload` changes the payload size. |
| Table 2, capacity at each reported frame offset | `python tools/check_consistency.py` | The protocol tables in English and Chinese match the offset-specific model. The first frame has 12, 9, 5 and 3 table slots at SF7 to SF10. The second frame has 16, 12, 7 and 4. |
| Frame diagrams and archived result figures | `python -m tools.figures.draw --check` | No output, exit code 0 |
| Wait bound in Proposition 3 | `python -m tools.experiments.bounds.wait_bound` | A few seconds | H 21, 21, 21, 27 and 35 and H_r 48, 39, 33, 32 and 35 sent Beacons for the listed limits, with the header of wire v11 |
| Claim matrix | `python -m tools.experiments.claims --check` | 1 s | No output, exit code 0 |

<a name="unseen-networks-plan-9"></a>

## Unseen networks, Plan 9

The headline compares wire v11 with static TDMA tuned for each of the 20 joint networks. Check the record on the current checkout. Use the freeze commit and its exact scenario manifest to repeat the engine evaluation.

| Result | Command | Expected output |
|---|---|---|
| All tables of Plan 9 from the archived rows, without an engine | `python -m tools.plan9_record --check` | The tables of the [record](../../logs/test/iteration-095-plan-9.md), with the headline 1.8126 [1.7420, 1.8859], and exit code 0 |
| Development runs after plan 9 | [Page with rows and method](../../logs/test/iteration-095-weak-client-cause.md) | N15 with a Beacon at SF10 0.540 [0.500, 0.584], one static TDMA setting 1.028 [1.009, 1.048] |
| The manifest | `python -m tools.v11_unseen_study dry-run` at commit `2d8c079b` | `180ca75f…`, the SHA-256 of the manifest in its compact form. The record names `010f6dc0…`, the hash of the file as it was written. The content is the same |
| The whole run | `python -m tools.v11_unseen_study evaluation --out "$HOME/plan9" --workers 4` at commit `2d8c079b` | 231,936 engine calls, 4.4 h of engine time in sum on the computer of the study. The results are fixed by the seeds, and a repetition is no new evidence. |

[Plan](../../tools/experiments/configs/STUDY_PLANS.md#iteration-095-plan-9) · [Results](README.md#wire-v11-in-unseen-networks-plan-9)

## Wire v11 development results

The development runs reuse networks. Use the record for the replay command, arm settings, seeds and output.

| Result | Command | Expected output |
|---|---|---|
| Check the archived summary | `python -m tools.wire_v11_comparison summary --check-record` | The summary matches the saved record. It draws no new channel runs. |
| Final joint and Plan 7 comparisons | Follow [Reproduction in the comparison record](../../logs/test/iteration-095-wire-v11-comparison.md#reproduction) | Joint v11/v10 age 0.665 [0.609, 0.730] with newest only and 0.936 [0.907, 0.966] with eight records. |
| Wire v11 on the Plan 7 grid | `uv run --no-project --with numpy==2.1.3 --with scipy==1.14.1 python -m tools.v11_basic_tables` | Seconds | 0.976 [0.974, 0.978] against static TDMA in the 21 basic cells, simultaneous count 76, 35 and 12. [Record](../../logs/test/iteration-101-basic-networks.md) |

| Matched comparisons | Record |
|---|---|
| Smaller static TDMA guard and separate stable-periodic simulator | [Retuning and matched channel](../../logs/test/iteration-102-calendar-retuned.md) |
| Tuned pure ALOHA with matched capture | [ALOHA](../../logs/test/iteration-102-aloha.md) |
| Span length and announced sampling | [Span length](../../logs/test/iteration-102-span.md) · [Announcements](../../logs/test/iteration-102-announced.md) |
| Rule repairs | [Fault contrasts](../../logs/test/iteration-101-faults.md) · [Repaired engine](../../logs/test/iteration-102-repairs.md) |

## Iteration 096 queue judgement

To verify the archived judgement tables, follow the [record check](../../logs/test/iteration-096-default-queue.md#reproduction). Use `python -m tools.queue_judgement ROWS --compare v11:0 calendar:0` for the static TDMA comparison alone, using its archived calendar arm identifier. The command accepts plain CSV or gzip CSV and supports repeated arm comparisons. With `--check RECORD` it verifies the marked Markdown table. It averages paired log ratios across seeds, cells within a profile, and profiles. Profile bootstrap intervals use 4,000 draws with seed 1. Per-cell intervals use the paired 24-seed t interval. Neither operation runs the channel model. [Results and scope](README.md#iteration-096-model-results)

## Independent stable-periodic model

The [independent model](../../tools/independent_model/README.md) uses Python 3.10 or newer and the standard library. Run from the repository root. Times are approximate for one worker.

| Command | Time | Expected output |
|---|---:|---|
| `python tools/independent_model/simulator.py > first.csv` | About 6 min | 70 paired rows on seeds 50100–50109 over seven cells |
| `python tools/independent_model/tune.py --initial first.csv > tuned.csv` | About 3 min | 70 paired rows with unchanged Adaptive ages and the selected static TDMA setting in each cell |
| `python tools/independent_model/compare.py logs/test/iteration-090-wire-v9-runs.csv.gz tuned.csv` | Under 1 s | Seven comparisons with 95% intervals, including A/C 1.1128 [1.0685, 1.1589] at 128 Clients and 0.5% |
| `python -m unittest discover -s tools -p test_independent_model.py` | Under 2 s | Four passing tests |

To use the archived independent rows, replace `tuned.csv` in the comparison command with `logs/test/iteration-092-independent-model-tuned.csv`. The [model rules](../../tools/experiments/engine/README.md#model-rules-that-the-report-leaves-out) describe the published study used in the comparison.

## Joint disturbances, Plan 8

At commit `9c277da`, the engine completed 28,336 launches in 1,002.3 s with four jobs. The 1,920 evaluation rows use paired seeds 734108300 to 734108323.

[Plan](../../tools/experiments/configs/STUDY_PLANS.md#iteration-094-plan-8) ·
[Manifest](../../logs/test/iteration-094-joint-manifest.json) ·
[Frozen static TDMA settings](../../logs/test/iteration-094-joint-settings.json) ·
[Tuning scores](../../logs/test/iteration-094-joint-tuning.csv.gz) ·
[All launch rows](../../logs/test/iteration-094-joint-rows.jsonl.gz) ·
[Evaluation rows](../../logs/test/iteration-094-joint-runs.csv.gz) ·
[Scenario intervals](../../logs/test/iteration-094-joint-scenarios.csv) ·
[Results and hashes](../../logs/test/iteration-094-joint-results.json) ·
[Completion state](../../logs/test/iteration-094-joint-state.json) ·
[Run log](../../logs/test/iteration-094-joint-run.log)

Recompute the estimates from the archived evaluation rows with the committed
analysis, without launching an engine.

```sh
python - <<'PYTHON'
import csv
import gzip
import json

from tools.v10_joint_study import analyse

with gzip.open("logs/test/iteration-094-joint-runs.csv.gz", "rt") as stream:
    rows = {}
    for row in csv.DictReader(stream):
        key = (row.pop("cell"), row.pop("arm"), int(row.pop("seed")))
        rows[key] = {name: float(value) for name, value in row.items()}
report = analyse(rows)
report.pop("scenarios")
print(json.dumps(report, indent=2))
PYTHON
```

To repeat the engine run, build the optimized binary from a clean checkout of
`9c277da` using the compilation command below, then run
`python -m tools.v10_joint_study .pio/engine/lora_experiment --out .pio/v10-joint --until evaluation`.
The runner manages the two locks and its 90-minute budget.

The [exploratory disturbance removal](../../logs/test/iteration-094-joint-ablation.md) used separate development seeds and retained the static TDMA settings from the disturbed profiles.

## Wire v10

| Result | Command | Time | Expected output |
|---|---|---|---|
| Tables of the results of wire v10, the earlier design | `python -m tools.v10_tables` | 1 s | The tables with intervals, the 33 tests and the count over 123 cells (69, 35 and 19 with simultaneous intervals) |
| Confirming run, 123 cells, 40 seeds | The commands below | 43 min, 4 jobs | 45,040 rows and the test of each hypothesis |
| Settings of the baselines | The same with `--tune` instead of `--confirm`, then `--again` | Hours, 4 jobs | [v10_settings.json](../../tools/experiments/configs/v10_settings.json) |

```sh
git checkout 2f65e7a
mkdir -p .pio/engine
g++ -std=c++17 -O2 -Iinclude -Isrc -o .pio/engine/lora_experiment \
    tools/experiments/engine/lora_experiment.cpp src/app/adr_policy.cpp \
    src/common/protocol/freshness_scheduler.cpp src/common/protocol/multiclient_protocol.cpp \
    src/common/protocol/frame_codec.cpp src/common/radio/airtime_accountant.cpp
python -m tools.v10_study .pio/engine/lora_experiment --confirm --out .pio/v10-confirm --jobs 4
```

The paired results use seeds 9900 to 9939. The [metadata](../../logs/test/iteration-093-wire-v10-metadata.json) give the commit and hashes of the engine, the settings and the
hypotheses. The archive holds the [rows](../../logs/test/iteration-093-wire-v10-runs.csv.gz), the
[map](../../logs/test/iteration-093-wire-v10-map.csv) of all ratios with intervals, the [tests](../../logs/test/iteration-093-wire-v10-hypotheses.csv), the
[count](../../logs/test/iteration-093-wire-v10-counts.csv) and the [tuning](../../logs/test/iteration-093-wire-v10-tuning.csv.gz). The two extra
columns `older_than_2` and `older_than_3` are the share of the time in which the data of a Client are older than two and three of its periods.
[Plan](../../tools/experiments/configs/STUDY_PLANS.md#iteration-093-wire-v10-against-a-denser-calendar)

Use the commit above to repeat the run. A later repair changes the engine: the cursor of the turns moves only after a complete Beacon, as in the firmware.
On development seeds 1 and 2 this changes the age in 19 of the 123 cells. On seeds 1 to 20 each of these 19 ratios of new to old age has an interval that
includes 1. The means lie between 0.996 (64 Clients, 0.5 %, drift) and 1.002 ([ERR-246](../en/ERROR_LOG.md)). The confirming run with its 45,040 rows was not repeated. Wire v11 ran in the same cells and seeds with the repaired engine ([iteration 101](../../logs/test/iteration-101-basic-networks.md)).

## Wire v9

| Result | Command | Time | Expected output |
|---|---|---|---|
| Tables of wire v9 and of the lower bound | `python -m tools.v9_tables` | 5 s | The tables, row for row |
| Numerical estimate of the age relaxation | [Bounds](../../tools/experiments/bounds/README.md) | 5 min | `iteration-090-wire-v9-bound.csv` |
| Confirming run, 77 cells, 40 seeds | The commands below | 14 min, 4 jobs | 40,040 rows and the test of each hypothesis |
| Settings of the baselines | The same with `--tune` instead of `--confirm` | About 1 h, 4 jobs | The table `FROZEN_SETTINGS` of the plan |
| Firmware against model | The commands below | Hours for the large scenarios | `iteration-090-bench-model.csv` |

```sh
mkdir -p .pio/engine
g++ -std=c++17 -O2 -Iinclude -Isrc -o .pio/engine/span \
    tools/experiments/engine/lora_experiment.cpp src/app/adr_policy.cpp \
    src/common/protocol/freshness_scheduler.cpp src/common/protocol/multiclient_protocol.cpp \
    src/common/protocol/frame_codec.cpp src/common/radio/airtime_accountant.cpp
python -m tools.v9_study .pio/engine/span --confirm --out .pio/v9-confirm --jobs 4
```

The [metadata](../../logs/test/iteration-090-wire-v9-metadata.json) name the commit, the seeds 9800 to 9839, the compiler and the
hashes of the engine, the settings and the hypotheses. The [rows](../../logs/test/iteration-090-wire-v9-runs.csv.gz) hold each run, the
[map](../../logs/test/iteration-090-wire-v9-map.csv) all ratios with intervals, and the
[tuning](../../logs/test/iteration-090-wire-v9-tuning.csv.gz) every setting that was tried. The archived
[figure](figures/adaptive-results.svg) shows the ratios of the plane. The
[exploration](../../logs/test/iteration-090-wire-v9-explore-map.csv) with seeds 1 to 20 is the map from which the hypotheses were written. The
[first confirming run](../../logs/test/iteration-090-wire-v9-first-metadata.json) used seeds 9600 to 9639 at `c68729b` and baselines that were not tuned
well enough ([ERR-229](../en/ERROR_LOG.md)). The [second](../../logs/test/iteration-090-wire-v9-second-metadata.json) used seeds 9700 to 9739 at `e486901` and a
fault in the choice of the span ([ERR-232](../en/ERROR_LOG.md)). [Plan](../../tools/experiments/configs/STUDY_PLANS.md)

In the rows `age` is the mean normalized age of equation (4), `typical_age` the geometric mean over the Clients, `p95_client_age` the 95th percentile of the mean
ages of the Clients, `delivery` the share of samples that arrived, and `client_tx_s_h` and `gateway_tx_s_h` the transmit time in seconds per hour.

The complete firmware of a Gateway and its Clients runs on virtual boards, and the comparison starts the model with the same scenario:

```sh
PLATFORMIO_BUILD_DIR=.pio/n-adaptive pio test -e native -f test_virtual_bench --without-testing
python tools/compare_bench_model.py .pio/n-adaptive/native/program .pio/engine/span --jobs 2 --seeds 4
```

`--only` runs one scenario. The build keeps only one test program, so copy it before you build another suite.

## Wire v8, two formats before

Sections and tables of these commands are those of the [report at commit `cc3be32`](https://github.com/gedxxe/Adaptive-LoRa/blob/cc3be32/docs/research/README.md).
The fifth run used the clean study commit recorded below. Use the archived report for its table numbering.

| Result | Command | Time | Expected output |
|---|---|---|---|
| Table 1, capacity and airtime | `python tools/model_beacon_frame.py` | 1 s | The numbers of the report. `--payload` and `--sfs` give other frames. |
| Tables 3 to 6 | `python -m tools.v8_tables` | 1 s | The four tables of that report |
| Planned study, 26 scenarios, 40 seeds | The commands below | 4 jobs | 13,760 MODEL rows in `iteration-089-wire-v8-v5-runs.csv.gz` and the verdicts in `iteration-089-wire-v8-v5-report.txt` |

```sh
mkdir -p .pio/engine
g++ -std=c++17 -O2 -Iinclude -Isrc -o .pio/engine/lora_experiment \
    tools/experiments/engine/lora_experiment.cpp src/app/adr_policy.cpp \
    src/common/protocol/freshness_scheduler.cpp src/common/protocol/multiclient_protocol.cpp \
    src/common/protocol/frame_codec.cpp src/common/radio/airtime_accountant.cpp
python -m tools.v8_study .pio/engine/lora_experiment --out .pio/exp/089-v5 --jobs 4
```

The [fifth archive](../../logs/test/iteration-089-wire-v8-v5-report.txt)
records clean commit `3bcaf78`, seeds 9500–9539 and four jobs.
`--select` repeats the
[selection of the baseline settings](../../logs/test/iteration-089-wire-v8-v5-selection.csv).
[The rows of the drift check](../../logs/test/iteration-089-wire-v8-v5-drift.csv) are
explained in the [study plans](../../tools/experiments/configs/STUDY_PLANS.md).
`--test-seeds` uses seeds 61–65. The previous runs remain archived:
[v1](../../logs/test/iteration-089-wire-v8-first-report.txt) used commit
`8554b9e`, seeds 9100–9139, [v2](../../logs/test/iteration-089-wire-v8-report.txt)
used commit `658f3eb`, seeds 9200–9239,
and [v3](../../logs/test/iteration-089-wire-v8-v3-report.txt) used commit `b3594a3`,
seeds 9300–9339, and [v4](../../logs/test/iteration-089-wire-v8-v4-report.txt) used
commit `2c4a563`, seeds 9400–9439. To reproduce their tables, pass the
corresponding gzip CSV to `python -m tools.v8_tables --runs PATH`.

In the archive `age/T` is the mean normalized age with a reset at power-on, `unreset/T` the same without the reset, `age_s` the age in seconds, `over_2T` the share of powered time above two periods, and `return_s` the mean time from power-on to the next delivery.

## Wire v7, three formats before

The wire v7 tools, rows and commands are archived at commit `c558ae8`,
with the [reproduction guide](https://github.com/gedxxe/Adaptive-LoRa/blob/c558ae8/docs/research/EXPERIMENTS.md#earlier-format-wire-v7) and the
[claims](https://github.com/gedxxe/Adaptive-LoRa/blob/c558ae8/docs/research/CLAIMS.md). The [report at commit `07bd457`](https://github.com/gedxxe/Adaptive-LoRa/blob/07bd457/docs/research/README.md)
gives the results. To repeat them, use a second working tree:

```sh
git worktree add ../adaptive-lora-v7 c558ae8
```

The [study plans](../../tools/experiments/configs/STUDY_PLANS.md) stay here.
