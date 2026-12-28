# How to repeat the results

This page gives the command behind each table and figure of the [report](README.md). No command uses a radio. Run them from the repository root with the project Python. The models also need a C++17 compiler: they call `g++`, or the compiler named in `CXX`.

[Claims](CLAIMS.md) · [Study plans](../../tools/experiments/configs/STUDY_PLANS.md) · [Engine reference](../../tools/experiments/engine/README.md)

## Wire v9

| Result | Command | Time | Expected output |
|---|---|---|---|
| Table 2, capacity and airtime | `python tools/model_span_frame.py` | 1 s | The numbers of the report. `--payload` gives other frames. |
| Tables 5 to 8 and the table of the lower bound | `python -m tools.v9_tables` | 5 s | The tables, row for row |
| Tighter wait estimates | `python -m tools.experiments.bounds.wait_bound` | Some minutes | Candidate-capacity estimates of `C` and `X`. The firmware bound with `C=1` is in Proposition 3. |
| Numerical estimate of the age relaxation | [Bounds](../../tools/experiments/bounds/README.md) | 5 min | `iteration-090-wire-v9-bound.csv` |
| Figure 5 and all SVG figures | `python -m tools.figures.draw --check` | 5 s | No output, exit code 0 |
| Claim matrix | `python -m tools.experiments.claims --check` | 1 s | No output, exit code 0 |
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
[tuning](../../logs/test/iteration-090-wire-v9-tuning.csv.gz) every setting that was tried. The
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

## Wire v8, the format before

Sections and tables of these commands are those of the [report at commit `cc3be32`](https://github.com/gedxxe/Adaptive-LoRa/blob/cc3be32/docs/research/README.md).
The study repeats only at that commit, because the engine now also holds wire v9.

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

# Earlier format, wire v7

The commands below repeat the results of the [report at commit `07bd457`](https://github.com/gedxxe/Adaptive-LoRa/blob/07bd457/docs/research/README.md). Sections, tables and figures that they name are those of that report. The times are from a laptop with 8 GB of memory and two parallel jobs, unless a line says otherwise.

## From the retained runs

These commands read `logs/test` and run no model. Each takes less than five seconds.

| Result | Command | Expected output |
|---|---|---|
| Every comparison of the two modes, with intervals | `python -m tools.experiments.report_tables` | One part for each research question and model. `test_experiment_report_tables.py` pins the quoted values. |
| Closed form against the model, fixed SFs | `python tools/scheduler_comparison.py --raw logs/test/iteration-088-grid-grant-runs.csv.gz` | The second part of `iteration-088-grid-grant-report.log`. |
| Baselines and absent Clients | `python -m tools.baseline_study summary` | `iteration-088-baselines-summary.txt`, byte for byte |
| Rate weight, return of absent Clients, transmit reserve | `python -m tools.second_study summary` | `iteration-088-second-summary.txt`, byte for byte. For hypotheses that predict no increase, `holds` means the test detected no increase. |
| All scheduling and SF rules, adaptive SFs | The two commands below | `iteration-066-results-summary.txt`, byte for byte |
| State machines on the host | `python tools/experiments/host/parse_hostexp.py logs/test/iteration-066-host-full.log --runs runs.csv --summary summary.csv` | `iteration-066-host-runs.csv` and `iteration-066-host-summary.csv`, byte for byte |

```sh
python -m tools.experiments.replay unpack logs/test/iteration-066-experiments .pio/replay066
python -m tools.experiments.summarize .pio/replay066
```

## Run the models again

| Result | Command | Time | Expected output |
|---|---|---|---|
| Fixed SFs, 48 latest-value and 6 one-sample-behind scenarios | `python tools/freshness_model.py --seeds 1-20 --jobs 2 --raw grid.csv` | 32 min | Plain CSV with 8,640 rows. Compare it with the decompressed `iteration-088-grid-grant-runs.csv.gz`, ignoring the two host-time columns. `--nominal-airtime` leaves out the 2 s transmit reserve. |
| The same, 336 h | `python tools/freshness_model.py --seeds 1-20 --jobs 2 --hours-scale 2 --policies ROTATION FRESHNESS --only 128:ID_920_923:TWO_CLASS:SF7 128:ID_920_923:TWO_CLASS:MIXED 128:ID_920_923:POISSON:MIXED --raw steady.csv` | 1 min 33 s | `iteration-088-grid-grant-steady-runs.csv.gz`, as above |
| Adaptive SFs, 1 % duty, 128 Clients | `python -m tools.experiments.runner tools/experiments/configs/iteration_073_rotation_freshness.json --out .pio/exp/073 --jobs 2` | 4 s | `stats.csv` with the means and intervals of `iteration-073-model-stats.csv` |
| Population and restart | `python -m tools.experiments.runner tools/experiments/configs/iteration_076_duty_population.json --out .pio/exp/076 --jobs 2` | 5 s | `stats.csv` with the means and intervals of `iteration-076-model-stats.csv` |
| Adaptive SFs, the four plans of iteration 066 | The commands below | 25 min in the first recorded run | The verdicts of the archive in `iteration-066-experiments`, not its exact rows: see below |
| Airtime capacity of one deployment | `python tools/model_multiclient.py --profile ID_920_923 --registered 128 --payload-bytes 32 --sf 10 --max-service-s 28800` | 1 s | `Deployment rejected`, 53,760 s needed, exit code 1 |
| Capacity options | `python tools/secure_rotation_model.py --capacity --seed 42 --frames 5760` | 4 s | One seed. The random order comes from the C++ library, so another compiler gives other values. |
| Baselines, 24 scenarios | `python -m tools.experiments.runner tools/experiments/configs/iteration_088_baselines.json --out .pio/exp/088 --jobs 2` | Not repeated here | The rows of `iteration-088-baselines-runs.csv.gz` after `python -m tools.baseline_study archive .pio/exp/088`, which writes to `logs/test` |
| Weight, return and reserve | The commands at the top of [second_study.py](../../tools/second_study.py) | Not repeated here | The three files `iteration-088-weight-runs.csv.gz`, `-return-` and `-reserve-`, which the commands write to `logs/test` |
| Groups of the two-board study | `python tools/bench_selector.py` | 3 s | `iteration-088-bench-selector.log`, byte for byte |
| Selection time | `python tools/freshness_model.py --bench 2000` | 20 s | Depends on the host. The recorded values are in `iteration-058-selection-bench.log`. |

```sh
for plan in eval_scheduling eval_sf_policy eval_robustness validation; do
  python -m tools.experiments.runner tools/experiments/configs/$plan.json --out .pio/exp/$plan --jobs 4
done
python -m tools.experiments.summarize .pio/exp
```

Add `--dry-run` to see the scenarios and the number of runs first. `calibration_smoke.json` tests the setup with 20 runs in 4 s. The same command continues an interrupted run. Use an empty output folder after a change of compiler or source. The last digits of a sum can differ between platforms, which can move a rank test with near ties.

## Run the state machines again

```sh
PLATFORMIO_BUILD_FLAGS="-O2 -DADAPTIVE_LORA_HOST_EXPERIMENTS=1" pio test -e native -f test_experiments -v
```

The recorded run took 1 h 53 min. Expect six passed test cases with 240 `HOST_SM` rows. `parse_hostexp.py` turns the saved output into the two CSV files. A value from 1000 to 1009 instead of 1 runs that seed alone.

## Plots of a sweep

`python -m tools.experiments.plots .pio/exp/eval_scheduling --out .pio/exp/plots` draws the sweeps, distributions and regret of a plan and needs matplotlib.

## Settings of the fixed-SF grid and the evaluation plans

| Setting | Fixed-SF grid | Evaluation plans |
|---|---|---|
| Reporting | Equal periods of 300 s; 60 s for 3 of 16, 12 of 64 or 25 of 128 Clients and 900 s for the others; log-uniform from 60 to 3,600 s, periodic or Poisson | 60 s with probability 0.2 and 900 s otherwise as base. Variants: equal, log-uniform, Poisson, bursty, one quarter and one tenth of the periods |
| SF | All SF7, or drawn with probabilities 0.4, 0.3, 0.2 and 0.1 for SF7 to SF10 | Firmware SF rule `LEGACY`. Others as repeats |
| Scenarios | 48, all combinations | 18 scheduling, 11 SF, 12 robustness, 6 validation |
| SNR of a link | 2 to 6 dB above the threshold of its SF | Set by the scenario, 1 dB fading for each frame |
| Interference | 3 % loss in good frames and 65 % in bad ones. Bad spells hit all Clients at once, last 5.6 frames in the mean and cover 16.3 % of the time. | None in the base case. Some scenarios add bursts, blockage or loss of control packets. |
| Launch | No random error. Beacon and Grant start 240 ms after their nominal time, the latest that the reservation allows. | Exactly at the slot, or with a random error |
| New samples | Taken over at the Beacon. The firmware does so until the Request. | See the engine reference |
| Warm-up, not counted | First fifth | First fifth, or 3 h |

The host tests run 12 scenarios of 160 frames with 5 dB SNR and leave out the
first quarter as warm-up.

To count distinct age scenarios, the report matches the seed sets and compares
the two modes' mean ages for each seed to within `$`10^{-9}`$` periods.

## Repeat with another compiler

Iteration 088 repeated the engine plans listed in the log with Apple clang 21.
All four plans of iteration 088 gave identical rows after excluding the engine
version, host time and state size. The archives of iterations 066 and 068
come from MinGW GCC 6.3 and an earlier engine source, and single runs differ from
them, sometimes much. The cause was not examined. All 1,228 comparisons of the
normalized age in iteration 066 kept their verdict, by the interval and after
the Holm adjustment. [Log](../../logs/test/iteration-088-engine-repeat.log)

## Seeds and statistics

| Runs | Seeds | Replications |
|---|---|---|
| Fixed SFs | 1–20. Seeds 1–10 also set the saturation guard and the cost divisor. | 20 |
| Fixed SFs, repeat with Rotation Mode, Freshness Mode and `MAX_AGE` | 7001–7020 | 20 |
| Evaluation plans | From 1000 | 10 to 60 in steps of 10 |
| Validation plan | From 2000 | 10 to 60 in steps of 10 |
| Iteration 068, two plans | From 1000 and from 1060 | 20 to 60 in steps of 10 |
| Iterations 073 and 076 | 1900–1909 and 2600–2609 | 10 |
| Iteration 088, baselines and their repeat with the reserve | 2700–2739 | 40 |
| Iteration 088, weight and return | 2800–2839 | 40 |
| State machines | 1000–1009 | 10 |

The two modes get the same sources, links and channel draws at each seed. The analysis uses the difference for each seed.

A plan with 10 to 60 replications stops for a scenario when the half-width of every 95 % interval is at most 5 % of the reference mean. Intervals and p-values are not corrected for this stopping rule.

The interval is a two-sided 95 % Student t interval of the paired differences. The bootstrap interval resamples seeds. The test is a two-sided Wilcoxon signed-rank test, exact up to 25 differences that are not zero. The Holm adjustment covers all metrics, scenarios and contrasts of one family in a plan. For the fixed-SF grid it covers the 48 scenarios of one comparison: Freshness Mode against Rotation Mode, or against `FR_UNIFORM`. The table of six rules against Freshness Mode uses one family of 288 tests. The baseline study has 336 tests for each metric, the weight and return plans 144 tests together, and the repeat with the reserve 36 for each metric. The effect size `$`d_z`$` is the mean difference divided by the standard deviation of the differences. A result whose interval includes zero counts as inconclusive.

<a id="artifacts"></a>
## Files of a run

| File | Content |
|---|---|
| `manifest.json` | Commit, state of the working tree, compiler, hashes, seeds and stop reason of each scenario |
| `scenarios/` | The complete text of each scenario |
| `runs/<run_id>/` | [Results of the run](../../tools/experiments/engine/README.md#output-columns), of each Client and, with a duty limit, of the airtime by frame type |
| `aggregate.csv` | Means and intervals of each rule |
| `stats.csv` | Paired differences, tests and effect sizes |
