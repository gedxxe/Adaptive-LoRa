# Wire v11 age after the engine agreement correction

29 December 2026. Gates G2 and G4. MODEL on development seeds. Radio timing and range are NOT MEASURED.

| Cells | Baseline | v11 younger / within 1% / older | Mean age ratio |
|---|---|---:|---:|
| 40 joint cells | v10 | 38 / 2 / 0 | 0.662 [0.609, 0.728] |
| 40 joint cells | Calendar | 15 / 1 / 24 | 1.126 [1.013, 1.252] |
| 40 joint cells | Calendar, 16 ppm guard | 9 / 2 / 29 | 1.199 [1.079, 1.332] |
| 123 Plan 7 cells | v10 | 14 / 99 / 10 | 0.986 [0.975, 0.995] |
| 123 Plan 7 cells | Calendar | 75 / 12 / 36 | 0.980 [0.961, 1.001] |
| 123 Plan 7 cells | Calendar, 16 ppm guard | 65 / 17 / 41 | 0.992 [0.974, 1.014] |

This record updates the comparison in [the original wire v11 record](iteration-095-wire-v11.md), which records the earlier model. The v11 open-slot correction changes protocol timing in the engine. The earlier results remain tied to their original engine. The default-queue seed comparison is a separate run from the original study queue configuration.

The old archive has an unquoted comma in the arm field of 160 rows for the 16 ppm calendar. Read `calendar, 16 ppm` as one field when loading those rows. All 480 joint v10 and calendar rows match this rerun within 0.0000005 periods, the rounding precision of the old archive.

## Age of Client groups

Each run ranks Clients in each arm by powered age divided by the sample period. The tail entries give mean age within the ranked group. Divide the means for each pair of runs, then take the geometric mean of paired ratios. The bootstrap draws 20 joint profiles with both length variants together, or 123 Plan 7 cells. The entries show 95% intervals. Counts apply the ±1% band to each cell's geometric mean ratio.

| Cells | Baseline | Mean | Worst 10% | Worst 25% | Worst 50% | Best 50% |
|---|---|---:|---:|---:|---:|---:|
| Joint | v10 | 0.662 [0.609, 0.728] | 0.583 [0.537, 0.639] | 0.603 [0.555, 0.664] | 0.633 [0.584, 0.696] | 1.001 [0.962, 1.038] |
| Joint | Calendar | 1.126 [1.013, 1.252] | 1.163 [1.048, 1.286] | 1.169 [1.050, 1.298] | 1.149 [1.033, 1.274] | 0.961 [0.843, 1.091] |
| Joint | Calendar, 16 ppm guard | 1.199 [1.079, 1.332] | 1.225 [1.099, 1.361] | 1.236 [1.108, 1.377] | 1.219 [1.096, 1.354] | 1.074 [0.950, 1.218] |
| Plan 7 | v10 | 0.986 [0.975, 0.995] | 0.977 [0.959, 0.994] | 0.980 [0.965, 0.994] | 0.983 [0.969, 0.994] | 1.001 [1.000, 1.001] |
| Plan 7 | Calendar | 0.980 [0.961, 1.001] | 1.048 [1.020, 1.079] | 1.017 [0.992, 1.043] | 0.995 [0.974, 1.019] | 0.956 [0.938, 0.976] |
| Plan 7 | Calendar, 16 ppm guard | 0.992 [0.974, 1.014] | 1.059 [1.031, 1.089] | 1.030 [1.006, 1.057] | 1.009 [0.987, 1.033] | 0.968 [0.950, 0.988] |

## Gateway airtime limit

| Cells | Modeled limit | v11/v10 | v11/calendar | v11/calendar with 16 ppm guard |
|---|---|---:|---:|---:|
| Joint | below 1% | 0.658 [0.586, 0.743] | 1.356 [1.246, 1.491] | 1.439 [1.313, 1.583] |
| Joint | at least 1% | 0.666 [0.585, 0.766] | 0.898 [0.838, 0.955] | 0.959 [0.881, 1.038] |
| Plan 7 | below 1% | 0.965 [0.925, 0.999] | 1.029 [0.981, 1.089] | 1.044 [0.999, 1.103] |
| Plan 7 | at least 1% | 0.992 [0.983, 0.999] | 0.967 [0.948, 0.987] | 0.979 [0.960, 1.000] |

The at-least-1% group includes Plan 7 cells without a modeled duty limit. The joint split is exploratory. The two sides of that split contain 11 and 9 profiles.

## Largest increases

| Cells | Baseline | Highest cell ratios |
|---|---|---|
| Joint | v10 | P18-L1 1.009, P18-L0 1.009, P15-L0 0.971 |
| Joint | Calendar | P01-L1 2.140, P04-L1 1.719, P15-L1 1.677 |
| Joint | Calendar, 16 ppm guard | P01-L1 2.118, P15-L1 1.880, P04-L1 1.831 |
| Plan 7 | v10 | 128-none-weak 1.028, 64-1-outage 1.024, 128-2-weak 1.019 |
| Plan 7 | Calendar | 128-05-all60 1.647, 128-none-all60 1.575, 128-2-all60 1.516 |
| Plan 7 | Calendar, 16 ppm guard | 128-05-all60 1.703, 128-none-all60 1.614, 128-2-all60 1.555 |

In the 21 stable Plan 7 cells, v11/v10 is 1.000 [1.000, 1.000]. The cell count is 0 / 21 / 0. The three highest ratios are 16-05 1.003, 128-none 1.001, 64-05 1.001.

## Reproduction

The [script](../../tools/wire_v11_agreement_study.py) uses the recorded joint settings and frozen Plan 7 calendar settings. The 16 ppm arm multiplies the baseline calendar guard by 0.16, as in the earlier study. The [rows](iteration-095-wire-v11-agreement-rows.csv.gz) contain 2,608 runs. Joint seeds are 734109400 through 734109403. Plan 7 seeds are 31 through 34.

```sh
python -m tools.wire_v11_agreement_study repeat logs/test/iteration-095-wire-v11-agreement-rows.csv.gz
```

To regenerate rows, build the engine with the [engine command](../../tools/experiments/engine/README.md#command-line) and add `--engine .pio/engine/lora_experiment` to the command above with a new output path.

The separate [before/after rows](iteration-095-wire-v11-agreement-fresh.csv.gz) cover 12 joint cells with 24 paired seeds from 884001. For mean age the corrected v11 engine gives 0.989 [0.974, 1.003] of the previous v11 engine at `9d49060`. The 95% t interval averages the 12 cell log ratios within each seed. Use the script's `agreement` mode to read these rows. To generate them, give both binaries with `--engine` and `--before`.

These runs use the engine's ideal radio and its modeled queue and clocks. The firmware can drop a planned slot on an operational radio restart. Radio recovery and conformance on boards were outside the runs.
