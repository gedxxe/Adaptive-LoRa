# Wire v11 against the wire v10 rule on the final engine

<!-- comparison-start -->
| Condition | v11/v10 [95% interval] | Better / within 1% / worse | Seeds |
|---|---:|---:|---|
| Depth 8, all limits, all Clients | 0.939 [0.908, 0.973] | 28 / 3 / 9 | 734109400–734109403 |
| Depth 8, all limits, worst 10% | 0.940 [0.910, 0.974] | 29 / 2 / 9 | 734109400–734109403 |
| Depth 8, all limits, worst 25% | 0.935 [0.902, 0.973] | 29 / 1 / 10 | 734109400–734109403 |
| Depth 8, all limits, worst 50% | 0.936 [0.904, 0.974] | 28 / 3 / 9 | 734109400–734109403 |
| Depth 8, all limits, best 50% | 1.033 [1.007, 1.068] | 5 / 15 / 20 | 734109400–734109403 |
| Depth 8, all limits, share delivered | 0.948 [0.913, 0.976] | 2 / 12 / 26 | 734109400–734109403 |
| Depth 8, all limits, age at delivery | 1.106 [1.036, 1.194] | 8 / 4 / 28 | 734109400–734109403 |
| Depth 8, Gateway below 1%, all Clients | 0.935 [0.902, 0.972] | 17 / 2 / 3 | 734109400–734109403 |
| Depth 8, Gateway below 1%, worst 10% | 0.922 [0.890, 0.954] | 18 / 2 / 2 | 734109400–734109403 |
| Depth 8, Gateway below 1%, worst 25% | 0.925 [0.890, 0.966] | 18 / 1 / 3 | 734109400–734109403 |
| Depth 8, Gateway below 1%, worst 50% | 0.931 [0.896, 0.970] | 17 / 2 / 3 | 734109400–734109403 |
| Depth 8, Gateway below 1%, best 50% | 1.019 [0.995, 1.052] | 5 / 6 / 11 | 734109400–734109403 |
| Depth 8, Gateway below 1%, share delivered | 0.947 [0.898, 0.981] | 2 / 4 / 16 | 734109400–734109403 |
| Depth 8, Gateway below 1%, age at delivery | 1.125 [1.025, 1.276] | 4 / 4 / 14 | 734109400–734109403 |
| Depth 8, Gateway at least 1%, all Clients | 0.943 [0.885, 1.000] | 11 / 1 / 6 | 734109400–734109403 |
| Depth 8, Gateway at least 1%, worst 10% | 0.963 [0.908, 1.020] | 11 / 0 / 7 | 734109400–734109403 |
| Depth 8, Gateway at least 1%, worst 25% | 0.948 [0.887, 1.010] | 11 / 0 / 7 | 734109400–734109403 |
| Depth 8, Gateway at least 1%, worst 50% | 0.944 [0.882, 1.005] | 11 / 1 / 6 | 734109400–734109403 |
| Depth 8, Gateway at least 1%, best 50% | 1.050 [1.008, 1.120] | 0 / 9 / 9 | 734109400–734109403 |
| Depth 8, Gateway at least 1%, share delivered | 0.950 [0.898, 0.986] | 0 / 8 / 10 | 734109400–734109403 |
| Depth 8, Gateway at least 1%, age at delivery | 1.082 [1.006, 1.165] | 4 / 0 / 14 | 734109400–734109403 |
| Newest only, all limits, all Clients | 0.666 [0.615, 0.728] | 38 / 2 / 0 | 734109400–734109403 |
| Newest only, all limits, worst 10% | 0.583 [0.542, 0.635] | 38 / 0 / 2 | 734109400–734109403 |
| Newest only, all limits, worst 25% | 0.606 [0.561, 0.662] | 38 / 0 / 2 | 734109400–734109403 |
| Newest only, all limits, worst 50% | 0.637 [0.589, 0.695] | 38 / 0 / 2 | 734109400–734109403 |
| Newest only, all limits, best 50% | 1.001 [0.963, 1.037] | 12 / 13 / 15 | 734109400–734109403 |
| Newest only, Gateway below 1%, all Clients | 0.655 [0.588, 0.732] | 22 / 0 / 0 | 734109400–734109403 |
| Newest only, Gateway below 1%, worst 10% | 0.564 [0.518, 0.616] | 22 / 0 / 0 | 734109400–734109403 |
| Newest only, Gateway below 1%, worst 25% | 0.591 [0.535, 0.652] | 22 / 0 / 0 | 734109400–734109403 |
| Newest only, Gateway below 1%, worst 50% | 0.625 [0.564, 0.693] | 22 / 0 / 0 | 734109400–734109403 |
| Newest only, Gateway below 1%, best 50% | 0.973 [0.915, 1.028] | 12 / 5 / 5 | 734109400–734109403 |
| Newest only, Gateway at least 1%, all Clients | 0.679 [0.597, 0.777] | 16 / 2 / 0 | 734109400–734109403 |
| Newest only, Gateway at least 1%, worst 10% | 0.606 [0.545, 0.705] | 16 / 0 / 2 | 734109400–734109403 |
| Newest only, Gateway at least 1%, worst 25% | 0.624 [0.554, 0.723] | 16 / 0 / 2 | 734109400–734109403 |
| Newest only, Gateway at least 1%, worst 50% | 0.652 [0.575, 0.749] | 16 / 0 / 2 | 734109400–734109403 |
| Newest only, Gateway at least 1%, best 50% | 1.037 [1.010, 1.071] | 0 / 8 / 10 | 734109400–734109403 |
| Weak share 64/0%/depth 0 | 0.742 [0.624, 0.882] | 11 / 0 / 1 | 882001–882012 |
| Weak share 64/10%/depth 0 | 0.755 [0.654, 0.871] | 12 / 0 / 0 | 882001–882012 |
| Weak share 64/25%/depth 0 | 0.782 [0.700, 0.874] | 12 / 0 / 0 | 882001–882012 |
| Weak share 64/50%/depth 0 | 0.742 [0.649, 0.847] | 11 / 0 / 1 | 882001–882012 |
| Weak share 64/75%/depth 0 | 0.688 [0.632, 0.748] | 12 / 0 / 0 | 882001–882012 |
| Weak share 64/100%/depth 0 | 0.680 [0.625, 0.739] | 12 / 0 / 0 | 882001–882012 |
| Weak share 128/0%/depth 0 | 0.690 [0.622, 0.764] | 12 / 0 / 0 | 882001–882012 |
| Weak share 128/10%/depth 0 | 0.761 [0.708, 0.819] | 12 / 0 / 0 | 882001–882012 |
| Weak share 128/25%/depth 0 | 0.792 [0.735, 0.854] | 12 / 0 / 0 | 882001–882012 |
| Weak share 128/50%/depth 0 | 0.740 [0.687, 0.799] | 12 / 0 / 0 | 882001–882012 |
| Weak share 128/75%/depth 0 | 0.695 [0.665, 0.727] | 12 / 0 / 0 | 882001–882012 |
| Weak share 128/100%/depth 0 | 0.672 [0.639, 0.707] | 12 / 0 / 0 | 882001–882012 |
| Weak share 64/0%/depth 8 | 0.939 [0.875, 1.009] | 8 / 1 / 3 | 882001–882012 |
| Weak share 64/10%/depth 8 | 1.023 [0.975, 1.073] | 5 / 1 / 6 | 882001–882012 |
| Weak share 64/25%/depth 8 | 0.965 [0.937, 0.994] | 8 / 3 / 1 | 882001–882012 |
| Weak share 64/50%/depth 8 | 0.951 [0.915, 0.987] | 9 / 2 / 1 | 882001–882012 |
| Weak share 64/75%/depth 8 | 0.938 [0.900, 0.978] | 9 / 1 / 2 | 882001–882012 |
| Weak share 64/100%/depth 8 | 0.907 [0.880, 0.935] | 12 / 0 / 0 | 882001–882012 |
| Weak share 128/0%/depth 8 | 1.006 [0.930, 1.088] | 5 / 2 / 5 | 882001–882012 |
| Weak share 128/10%/depth 8 | 0.958 [0.923, 0.994] | 9 / 0 / 3 | 882001–882012 |
| Weak share 128/25%/depth 8 | 0.945 [0.922, 0.968] | 11 / 0 / 1 | 882001–882012 |
| Weak share 128/50%/depth 8 | 0.909 [0.880, 0.940] | 12 / 0 / 0 | 882001–882012 |
| Weak share 128/75%/depth 8 | 0.949 [0.925, 0.974] | 10 / 0 / 2 | 882001–882012 |
| Weak share 128/100%/depth 8 | 0.921 [0.892, 0.950] | 12 / 0 / 0 | 882001–882012 |
| 16-stable-dead | 1.003 [0.998, 1.008] | 0 / 7 / 1 | 881001–881008 |
| 16-loss-dead | 1.008 [1.003, 1.013] | 0 / 6 / 2 | 881001–881008 |
| 16-weak-dead | 1.025 [1.011, 1.038] | 0 / 3 / 5 | 881001–881008 |
| 64-stable-dead | 1.005 [1.001, 1.009] | 0 / 7 / 1 | 881001–881008 |
| 64-loss-dead | 1.011 [1.009, 1.012] | 0 / 3 / 5 | 881001–881008 |
| 64-weak-dead | 1.021 [1.012, 1.029] | 0 / 2 / 6 | 881001–881008 |
| 128-stable-dead | 1.004 [1.002, 1.006] | 0 / 8 / 0 | 881001–881008 |
| 128-loss-dead | 1.012 [1.008, 1.017] | 0 / 3 / 5 | 881001–881008 |
| 128-weak-dead | 1.018 [1.016, 1.019] | 0 / 0 / 8 | 881001–881008 |
| 16-hourly-loss0 | 0.996 [0.984, 1.007] | 1 / 7 / 0 | 881001–881008 |
| 16-hourly-loss0.1 | 0.999 [0.992, 1.006] | 1 / 6 / 1 | 881001–881008 |
| 64-hourly-loss0 | 1.000 [0.976, 1.024] | 2 / 5 / 1 | 881001–881008 |
| 64-hourly-loss0.1 | 1.004 [0.977, 1.033] | 2 / 2 / 4 | 881001–881008 |

### Where v11 is older

- Depth 8, all Clients above 1.01 (`P02-L1` 1.014, `P09-L1` 1.083, `P10-L0` 1.034, `P10-L1` 1.054, `P12-L0` 1.125, `P12-L1` 1.059, `P17-L0` 1.074, `P17-L1` 1.030, `P18-L0` 1.037).
- Depth 8, worst 10% above 1.01 (`P02-L1` 1.022, `P09-L0` 1.013, `P09-L1` 1.110, `P10-L0` 1.042, `P10-L1` 1.064, `P12-L0` 1.091, `P17-L0` 1.126, `P17-L1` 1.082, `P18-L0` 1.122).
- Depth 8, worst 25% above 1.01 (`P02-L1` 1.012, `P09-L0` 1.012, `P09-L1` 1.103, `P10-L0` 1.038, `P10-L1` 1.062, `P12-L0` 1.155, `P12-L1` 1.063, `P17-L0` 1.106, `P17-L1` 1.056, `P18-L0` 1.083).
- Depth 8, worst 50% above 1.01 (`P02-L1` 1.014, `P09-L1` 1.094, `P10-L0` 1.037, `P10-L1` 1.059, `P12-L0` 1.142, `P12-L1` 1.065, `P17-L0` 1.090, `P17-L1` 1.043, `P18-L0` 1.058).
- Depth 8, best 50% above 1.01 (`P01-L0` 1.019, `P01-L1` 1.100, `P04-L1` 1.031, `P05-L1` 1.027, `P06-L0` 1.038, `P06-L1` 1.013, `P08-L0` 1.281, `P08-L1` 1.351, `P11-L0` 1.066, `P11-L1` 1.111, `P12-L0` 1.022, `P12-L1` 1.012, `P13-L0` 1.026, `P13-L1` 1.020, `P14-L0` 1.124, `P14-L1` 1.198, `P15-L1` 1.065, `P16-L0` 1.044, `P16-L1` 1.039, `P19-L1` 1.014).
- Depth 8, age at delivery above 1.01 (`P01-L0` 1.739, `P01-L1` 2.043, `P02-L0` 1.020, `P03-L1` 1.115, `P04-L0` 1.106, `P04-L1` 1.016, `P06-L0` 1.184, `P06-L1` 1.102, `P08-L0` 1.329, `P08-L1` 1.209, `P09-L0` 1.071, `P09-L1` 1.044, `P10-L1` 1.031, `P12-L0` 1.027, `P13-L0` 1.319, `P13-L1` 1.251, `P14-L0` 1.257, `P14-L1` 1.547, `P15-L1` 1.033, `P16-L0` 1.105, `P16-L1` 1.065, `P17-L1` 1.043, `P18-L0` 1.058, `P18-L1` 1.109, `P19-L0` 1.072, `P19-L1` 1.185, `P20-L0` 1.074, `P20-L1` 1.159).
- Newest only, all Clients above 1.01 (none).
- Newest only, worst 10% above 1.01 (`P18-L0` 1.028, `P18-L1` 1.021).
- Newest only, worst 25% above 1.01 (`P18-L0` 1.019, `P18-L1` 1.015).
- Newest only, worst 50% above 1.01 (`P18-L0` 1.014, `P18-L1` 1.012).
- Newest only, best 50% above 1.01 (`P08-L0` 1.141, `P08-L1` 1.156, `P10-L1` 1.012, `P11-L0` 1.030, `P11-L1` 1.042, `P12-L1` 1.010, `P13-L0` 1.069, `P13-L1` 1.078, `P14-L0` 1.195, `P14-L1` 1.181, `P15-L0` 1.056, `P15-L1` 1.049, `P16-L0` 1.057, `P16-L1` 1.065, `P19-L1` 1.011).
- Weak share above 1.01 (64/10%/depth 8 1.023).
- Dead boards and hourly reporters above 1.01 (16-weak-dead 1.025, 64-loss-dead 1.011, 64-weak-dead 1.021, 128-loss-dead 1.012, 128-weak-dead 1.018).

### Absolute delivery outcomes for depth 8

| Arm | Delivered / generated | Share delivered | Mean age at delivery |
|---|---:|---:|---:|
| v10 | 3,730,481 / 8,158,752 | 45.72% | 303.45 s |
| v11 | 3,527,296 / 8,158,752 | 43.23% | 334.06 s |
<!-- comparison-end -->

## Model and counts

29 December 2026. Iteration 095, gates G2 and G4. Both arms use the study
engine of `b036bf6`. The v11 arm sets `rescue=3` and the wire v10 rule
sets `rescue=1`. All runs give MODEL evidence on development seeds. Radio
timing and range are NOT MEASURED.

The joint rows repeat the 40 scenarios of the
[ADR-123 comparison](iteration-095-who-counts.md). Its earlier engine gives
0.937 [0.906, 0.972] with depth 8. Depth 8 sends newest first. The
newest-only runs use depth 0. The Gateway split contains 22 cells below
10,000 ppm and 18 cells at or above it.

The age of a Client is the time-mean age of its newest accepted sample
while powered, divided by that Client's reporting period. Each run ranks
Clients within its own arm. The tails take the arithmetic mean over the
indicated fraction, rounded up to a whole Client. The joint conditions use
the geometric mean of the paired ratios across seeds and cells. The 95%
interval resamples 20 profiles with 4,000 bootstrap draws, keeping their
two length variants together. The Gateway subsets resample their own
profiles. Counts classify each cell's geometric mean across all four
seeds.

The weak-share sweep uses 64 and 128 Clients, modeled Gateway airtime of
1%, drifting links, and a threshold shift of 3 dB. Weak-share labels give
the initial SF10 class probability. The other Clients start in the SF7
class. The sweep runs for 24 h per seed. Each dead-board run removes
`ceil(0.1 × Clients)` seed-selected Clients at hour 3 and scores all
remaining Clients through the final engine's `live.csv`. The hourly runs
assign a 3,600 s period to each Client with probability 0.70 and score the
60 s reporters in the first four hours. In the condition names, `loss`
sets 10% control loss, `loss0` sets zero control loss, and `weak-dead`
uses the weak link mix 0.15/0.15/0.25/0.45 from SF7 to SF10. The last two
families use only the newest sample and a 1% Gateway airtime limit. The
weak-share, dead-board and hourly intervals are paired 95% Student t
intervals on log ratios and count individual seed pairs.

For age, ratios below 0.99 are better and ratios above 1.01 are older.
For the delivery share, ratios above 1.01 are better and ratios below
0.99 are worse. The band includes both endpoints. Classification uses
unrounded ratios. The record-level
denominator counts all generated samples in the measured period,
including samples refused by a full queue. Delivered samples are first
acceptances with generation and acceptance both inside the measured
period. Mean age at delivery is acceptance time minus generation time
over those deliveries, in seconds. The absolute delivery table pools
records. Its weights differ from the paired geometric ratios.

## Reproduction

The [script](../../tools/wire_v11_comparison.py) checks coverage of all
1,424 arm runs in the [rows](iteration-095-wire-v11-comparison-rows.csv.gz)
and reproduces the tables and regression list with one command.

```sh
python -m tools.wire_v11_comparison summary --check-record
```

The 320 depth-8 rows come from fresh runs. The 320 newest-only rows are
from the [launch rows](iteration-095-wire-v11-launch-rows.csv.gz). A
pseudorandom sample of 12 arm rows, drawn from sorted keys with seed
885001, is rerun on `b036bf6`. The 576 weak-share arm rows retain the
ranked normalized Client ages from the earlier sweep, with the same
12-row check against `b036bf6`. The import takes the v10 and v11 rows
of the sweep input whose SHA-256 is
`951246ea47bb501f2986e0486dffefbcc554a98f4df42509cbaa73e0648bc35c`.
The 208 dead-board and hourly arm rows come from fresh runs.

The stock engine reports generated and delivered counts. For per-record
age at delivery, build a scratch copy of the same engine with a single
reporting statement after `++node.distinct;` in the measured delivery
block of `RunStats::deliver` in `report.h`.

```cpp
std::printf("%.17g\\n", at - taken);
```

Copy `lora_experiment.cpp` and the instrumented `report.h` to the same
scratch directory, add `-Itools/experiments/engine` to the
[engine build command](../../tools/experiments/engine/README.md#command-line)
and compile the scratch `lora_experiment.cpp` in the engine command.
For each depth-8 run the comparison checks that every power-client row
and every run field except host timing matches the stock engine and
that the number of observations equals the stock distinct-delivery count.

```sh
python -m tools.wire_v11_comparison run queue "$ENGINE" queue.csv --observer "$OBSERVER"
python -m tools.wire_v11_comparison run newest "$ENGINE" newest.csv
python -m tools.wire_v11_comparison run share "$ENGINE" share.csv --share-input "$K2_SHARE_ROWS"
python -m tools.wire_v11_comparison run third "$ENGINE" third.csv
python -m tools.wire_v11_comparison join comparison.csv.gz queue.csv newest.csv share.csv third.csv
python -m tools.wire_v11_comparison summary --rows comparison.csv.gz
```
