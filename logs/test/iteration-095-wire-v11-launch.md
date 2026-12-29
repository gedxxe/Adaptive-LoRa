# Wire v11 age with sample selection at launch

29 December 2026. Gates G2 and G4. MODEL on development seeds. Radio timing and range are NOT MEASURED.

| Cells | Baseline | v11 younger / within 1% / older | Mean age ratio |
|---|---|---:|---:|
| 40 joint cells | v10 | 38 / 2 / 0 | 0.666 [0.615, 0.728] |
| 40 joint cells | Calendar | 15 / 2 / 23 | 1.134 [1.023, 1.256] |
| 40 joint cells | Calendar, 16 ppm guard | 8 / 1 / 31 | 1.206 [1.088, 1.342] |
| 123 Plan 7 cells | v10 | 14 / 99 / 10 | 0.986 [0.975, 0.995] |
| 123 Plan 7 cells | Calendar | 76 / 10 / 37 | 0.980 [0.961, 1.001] |
| 123 Plan 7 cells | Calendar, 16 ppm guard | 65 / 17 / 41 | 0.992 [0.973, 1.014] |

The final engine reads the queue at launch in table slots as well as open and rescue slots. The earlier [agreement correction](iteration-095-wire-v11-agreement.md) records the open and rescue changes and links to the original wire v11 runs.

## Age of Client groups

Each run ranks Clients in each arm by powered age divided by the sample period. The tail entries give mean age within the ranked group. Divide the means for each pair of runs, then take the geometric mean of paired ratios. The bootstrap draws 20 joint profiles with both length variants together, or 123 Plan 7 cells. The entries show 95% intervals. Counts apply the ±1% band to each cell's geometric mean ratio.

| Cells | Baseline | Mean | Worst 10% | Worst 25% | Worst 50% | Best 50% |
|---|---|---:|---:|---:|---:|---:|
| Joint | v10 | 0.666 [0.615, 0.728] | 0.583 [0.542, 0.635] | 0.606 [0.561, 0.662] | 0.637 [0.589, 0.695] | 1.001 [0.963, 1.037] |
| Joint | Calendar | 1.134 [1.023, 1.256] | 1.162 [1.054, 1.278] | 1.174 [1.061, 1.301] | 1.155 [1.044, 1.280] | 0.961 [0.843, 1.091] |
| Joint | Calendar, 16 ppm guard | 1.206 [1.088, 1.342] | 1.224 [1.104, 1.352] | 1.241 [1.119, 1.380] | 1.226 [1.109, 1.363] | 1.074 [0.949, 1.219] |
| Plan 7 | v10 | 0.986 [0.975, 0.995] | 0.977 [0.958, 0.994] | 0.980 [0.965, 0.994] | 0.983 [0.969, 0.995] | 1.001 [1.000, 1.001] |
| Plan 7 | Calendar | 0.980 [0.961, 1.001] | 1.048 [1.020, 1.079] | 1.017 [0.993, 1.043] | 0.995 [0.974, 1.019] | 0.956 [0.938, 0.975] |
| Plan 7 | Calendar, 16 ppm guard | 0.992 [0.973, 1.014] | 1.059 [1.030, 1.090] | 1.030 [1.006, 1.057] | 1.009 [0.987, 1.033] | 0.968 [0.950, 0.988] |

## Gateway airtime limit

| Cells | Modeled limit | v11/v10 | v11/calendar | v11/calendar with 16 ppm guard |
|---|---|---:|---:|---:|
| Joint | below 1% | 0.655 [0.588, 0.732] | 1.351 [1.234, 1.494] | 1.433 [1.303, 1.582] |
| Joint | at least 1% | 0.679 [0.597, 0.777] | 0.915 [0.852, 0.981] | 0.978 [0.892, 1.071] |
| Plan 7 | below 1% | 0.965 [0.925, 1.000] | 1.029 [0.981, 1.089] | 1.044 [1.000, 1.103] |
| Plan 7 | at least 1% | 0.992 [0.983, 0.999] | 0.967 [0.948, 0.988] | 0.979 [0.960, 1.000] |

The at-least-1% group includes Plan 7 cells without a modeled duty limit. The joint split is exploratory. The two sides of that split contain 11 and 9 profiles.

## Largest increases

| Cells | Baseline | Highest cell ratios |
|---|---|---|
| Joint | v10 | P18-L0 1.008, P18-L1 1.007, P09-L0 0.962 |
| Joint | Calendar | P01-L1 2.147, P04-L1 1.791, P05-L1 1.703 |
| Joint | Calendar, 16 ppm guard | P01-L1 2.124, P04-L1 1.907, P05-L1 1.818 |
| Plan 7 | v10 | 128-none-weak 1.025, 64-1-outage 1.024, 128-1-jam5 1.023 |
| Plan 7 | Calendar | 128-05-all60 1.647, 128-none-all60 1.576, 128-2-all60 1.516 |
| Plan 7 | Calendar, 16 ppm guard | 128-05-all60 1.703, 128-none-all60 1.616, 128-2-all60 1.556 |

In the 21 stable Plan 7 cells, v11/v10 is 1.000 [1.000, 1.001]. The cell count is 0 / 21 / 0. The three highest ratios are 16-05 1.003, 128-07 1.002, 64-05 1.002.

## Reproduction

The [script](../../tools/wire_v11_agreement_study.py) uses the recorded joint settings and frozen Plan 7 calendar settings. The 16 ppm arm multiplies the baseline calendar guard by 0.16, as in the earlier study. The [rows](iteration-095-wire-v11-launch-rows.csv.gz) contain 2,608 runs. Joint seeds are 734109400 through 734109403. Plan 7 seeds are 31 through 34.

```sh
python -m tools.wire_v11_agreement_study repeat logs/test/iteration-095-wire-v11-launch-rows.csv.gz
```

To regenerate rows, build the engine with the [engine command](../../tools/experiments/engine/README.md#command-line) and add `--engine .pio/engine/lora_experiment` to the command above with a new output path.

Build the table correction at `5f591aa`. The 652 v11 runs use this engine. The 1,956 legacy runs reuse the preceding agreement record. Add `--reuse-baselines logs/test/iteration-095-wire-v11-agreement-rows.csv.gz` to regenerate the same way. The table change is gated by `rescue=3`. All CSV outputs in 27 v10 and calendar compatibility pairs matched apart from wall time.

The separate [before/after rows](iteration-095-wire-v11-launch-fresh.csv.gz) cover 12 joint cells with 24 paired seeds from 884001. The corrected v11 engine gives 0.996 [0.982, 1.011] of the previous v11 engine at `9d49060`. The 95% t interval averages the 12 cell log ratios within each seed.

The weak-mix check gives 0.641 on the original three seeds and 0.794 on seeds 1 through 12. The expanded sample exceeds the bound of 0.750. The original test uses the original three seeds.

These runs use the engine's ideal radio and its modeled queue and clocks. The firmware can drop a planned slot on an operational radio restart. Radio recovery and conformance on boards were outside the runs.
