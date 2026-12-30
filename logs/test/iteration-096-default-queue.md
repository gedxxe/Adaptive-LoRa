# Iteration 096 default queue judgement

30 December 2026. `MODEL` and `HOST_SM`. On-air behavior is NOT MEASURED. Plan 9 has not run.

The two judged runs each have 7,680 rows, from 40 joint cells, 24 paired seeds (896001 to 896024) and eight arms. Candidate 1 gives the held sample priority in every slot. Candidate 2 gives the store turns as in [ADR-126](../../docs/en/DECISIONS.md#adr-126---give-stored-records-turns). The store has eight places. Delivered share counts distinct deliveries over all generated samples, including refusals. Age is powered age in report periods. The best half and worst tenth are selected by age within each arm.

- [Candidate 1 rows](iteration-096-default-queue-candidate1.csv.gz), engine `9f4b0f6eb66d0a3682dce4792441dbc0b9c9b213`.
- [Candidate 2 rows](iteration-096-default-queue-candidate2.csv.gz), engine `c4a76ef516d714ae044a541d41687eecb1e042b8`.

The gzip archives omit the input file name and timestamp. Arm suffix `:1` enables the candidate's hold policy. Suffix `:0` uses the original queue. Suffix `:0:0` keeps the newest sample only. The fixed calendar may release sent records when it fills. The scheduled arms retain accepted records until ACK. All six arms other than `v11:1` and `v10:1` give identical rows between runs.

## Limits

The thresholds and adoption order are in [STATE](../../docs/agents/STATE.md#scope-of-iteration-096). Limits 1 to 4 use the judged rows. For limits 1 to 3, the rule is given to both wire versions. Limits 5 to 7 and 9 to 10 use separate observations. Limit 8 can be read from the judged comparison against original v11 and was also checked on development seeds.

| Limit | Candidate 1 | Candidate 2 |
|---|---|---|
| 1. Share, mean ≥ 1.00 and lower end ≥ 0.98 | Met, 1.010 [0.997, 1.026] | Met, 1.010 [0.996, 1.026] |
| 2. Age, mean ≤ 0.936 and no cell interval entirely above 1.03 | Met, 0.640 and zero such cells | Met, 0.640 and zero such cells |
| 3. Best-half age, upper end ≤ 1.02 | Met, upper ends 0.989 with the rule in both arms and 0.863 against original v10 | Met with the rule in both arms, upper end 1.011. Missed against original v10, upper end 1.162 |
| 4. Newest-only age, mean ≤ 0.68 | Met, 0.658 | Met, 0.658 |
| 5. Stable Plan 7 age versus v10, each within 1 % | Met in the newest-only cells, where the option has no effect | Met in the newest-only cells, 0.998 to 1.004. With eight records, 0.990 to 1.008 on seeds 890401 to 890408. On seeds 890501 to 890508, 16-05 is 0.987, outside the band on the younger side |
| 6. Stored deliveries in the all-Beacons case, ratio ≥ 0.45 | Missed in the follow-up, 0 of 1,095 | Met, 917 of 1,095 (0.84) |
| 7. Stored wait across 40 cells, ratio ≤ 1.50 | Missed in the follow-up, 1.696 | Met, 1.426 in the independent run |
| 8. Age with hold versus original v11, ratio ≤ 0.45 | Met, 0.333 judged | Met, 0.415 judged and 0.407 in development |
| 9. Four Clients, 1 % limit and 20 % lost Beacons, geometric mean ≤ 1.03 and worst ≤ 1.10 | Added after refusal. No result | Missed, 1.237 and 1.448 at 30 s |
| 10. Stable Plan 7 with eight records versus original v11, mean ≤ 1.01 and worst ≤ 1.05 | Added after refusal. No result | Missed, 1.064 and 1.252 in 128-05 |

The instruction for the second candidate applied the queue rule in all arms before the candidate existed. STATE retained its original reference to v10 as in ERR-282. The rule is adopted under that instruction. Under the literal STATE baseline a reader counts limit 3 as missed. Against original v10 the final best-half ratio is 1.053 [0.959, 1.162] overall, 1.126 [1.010, 1.301] at 1 % and above, and 1.757 [1.717, 1.798] in P11-L0.

The all-Beacons `HOST_SM` case used eight Clients at 10 s, a 1 % limit, seed 890001 and one hour. Both original v11 and candidate 1 heard all 344 Client Beacon receptions. Total distinct deliveries went from 1,095 to 1,101. Deliveries from the store fell from 1,095 to zero. Candidate 1 met its original five limits and was refused after this check (ERR-289).

For stored wait, average across the 40 cells after pooling deliveries over development seeds within each cell. On development seeds 890011 to 890012, candidate 1 gave 9.752 versus 5.749 report periods when pooling deliveries within each cell. Giving each run equal weight instead gives 14.070 versus 5.713. The independent run of candidate 2 used seeds 890601 to 890608 and gave 7.774 versus 5.451 report periods. This metric concerns delivered records and excludes the wait of records still queued at the end.

Limits 9 and 10 used eight paired development seeds (890501 to 890508). For limit 9 most of the increase is at periods of 20 to 60 s. For limit 10 the largest increases are at Gateway limits below 1 %. In 128-05, 128 Clients share a Gateway limit of 0.5 %. The original rule kept age down in a full queue by leaving old records in the store. The turn rule makes room for those records to go out.

## Reproduction

From the repository root, recompute and check the two tables against this record. The command reuses the saved rows.

```sh
python -m tools.queue_judgement logs/test/iteration-096-default-queue-candidate1.csv.gz \
  --second-candidate logs/test/iteration-096-default-queue-candidate2.csv.gz \
  --compare v11:1 v10:1 --compare v11:1 v10:0 --compare v11:1 v11:0 \
  --compare v10:1 v10:0 --compare v11:0 v10:0 --compare calendar:1 calendar:0 \
  --compare v11:1 calendar:1 --compare v11:0 calendar:0 --compare v11:0:0 v10:0:0 \
  --check logs/test/iteration-096-default-queue.md
```

Ratios use paired logs averaged across seeds, cells within a profile and profiles. Profile bootstrap intervals use 4,000 draws with seed 1. Cell intervals use a paired 24-seed t interval.

## Caveat of 30 December 2026: the attempt list of the engine

Both candidates were judged with an engine that kept every attempt without feedback. The firmware keeps 64 and gives up the oldest one. A long time without a Beacon, with new held samples, fills this list. The engine has the firmware limit since `f7ccf56`, and `test_span_queue_matches_firmware` compares both queues. The judged runs are not repeated, and the tables below are unchanged.

The effect was measured on development seeds 892001 to 892008 in the same 40 cells (`MODEL`, eight records, the turn rule in both arms). 100 of 320 v11 rows change and none of 320 v10 rows. No overall ratio moves by 0.0005 or more, and no cell crosses 1.03.

| v11 / v10 | Before | After | Cells that move by more than 0.01 | Largest decrease | Largest increase |
|---|---|---|---:|---|---|
| Mean age | 0.6567 [0.6143, 0.7088] | 0.6567 [0.6139, 0.7089] | 6 | P19-L1 0.682 to 0.652 | P16-L1 0.687 to 0.723 |
| Best half age | 0.9574 [0.9083, 1.0036] | 0.9578 [0.9089, 1.0039] | 1 | P16-L0 1.048 to 1.041 | P13-L1 0.885 to 0.900 |
| Share delivered | 1.0110 [0.9977, 1.0269] | 1.0111 [0.9979, 1.0270] | 0 | P13-L1 1.019 to 1.017 | P11-L0 1.018 to 1.020 |

A second check on seeds 890611 and 890612 covers the other arms. `v10:0`, `v10:1`, `v11:0`, `calendar:0`, `calendar:1` and the three arms with only the newest sample give identical age and share in 80 of 80 runs each. `v11:1` changes in 26 of 80.

<!-- queue-judgement-start -->
### Candidate 1

| Arm / reference | Metric | All cells | Below 1 % | At least 1 % | Extreme cell (paired 95 % interval) | Cells with age interval above 1.03 |
|---|---|---:|---:|---:|---|---:|
| `v11:1` / `v10:1` | Mean age | 0.640 [0.598, 0.693] | 0.619 [0.577, 0.667] | 0.666 [0.588, 0.760] | P18-L0 1.007 [1.005, 1.009] | 0 |
| `v11:1` / `v10:1` | Best half age | 0.969 [0.944, 0.989] | 0.953 [0.915, 0.983] | 0.989 [0.971, 1.005] | P16-L0 1.033 [1.028, 1.038] | N/A |
| `v11:1` / `v10:1` | Worst tenth age | 0.584 [0.549, 0.630] | 0.545 [0.516, 0.576] | 0.636 [0.580, 0.721] | P18-L0 1.014 [1.007, 1.021] | N/A |
| `v11:1` / `v10:1` | Share delivered | 1.010 [0.997, 1.026] | 1.010 [0.987, 1.036] | 1.010 [1.002, 1.021] | P14-L1 0.955 [0.938, 0.972] | N/A |
| `v11:1` / `v10:0` | Mean age | 0.318 [0.289, 0.359] | 0.302 [0.283, 0.324] | 0.339 [0.280, 0.429] | P18-L0 0.858 [0.791, 0.930] | 0 |
| `v11:1` / `v10:0` | Best half age | 0.759 [0.660, 0.863] | 0.667 [0.547, 0.801] | 0.890 [0.773, 0.999] | P16-L0 1.017 [1.003, 1.031] | N/A |
| `v11:1` / `v10:0` | Worst tenth age | 0.258 [0.209, 0.313] | 0.246 [0.193, 0.310] | 0.275 [0.195, 0.379] | P18-L0 0.583 [0.473, 0.719] | N/A |
| `v11:1` / `v10:0` | Share delivered | 1.174 [1.114, 1.240] | 1.232 [1.161, 1.311] | 1.107 [1.037, 1.207] | P18-L0 1.010 [1.006, 1.013] | N/A |
| `v11:1` / `v11:0` | Mean age | 0.333 [0.298, 0.376] | 0.319 [0.296, 0.346] | 0.350 [0.283, 0.446] | P18-L0 0.846 [0.771, 0.928] | 0 |
| `v11:1` / `v11:0` | Best half age | 0.758 [0.660, 0.861] | 0.668 [0.547, 0.805] | 0.884 [0.768, 0.987] | P02-L0 1.002 [0.999, 1.004] | N/A |
| `v11:1` / `v11:0` | Worst tenth age | 0.269 [0.213, 0.330] | 0.259 [0.201, 0.332] | 0.280 [0.191, 0.398] | P18-L0 0.573 [0.461, 0.711] | N/A |
| `v11:1` / `v11:0` | Share delivered | 1.186 [1.125, 1.252] | 1.245 [1.174, 1.322] | 1.118 [1.047, 1.216] | P18-L0 1.010 [1.007, 1.013] | N/A |
| `v10:1` / `v10:0` | Mean age | 0.497 [0.444, 0.553] | 0.488 [0.435, 0.546] | 0.509 [0.418, 0.617] | P18-L0 0.852 [0.785, 0.924] | 0 |
| `v10:1` / `v10:0` | Best half age | 0.784 [0.693, 0.876] | 0.700 [0.588, 0.825] | 0.900 [0.794, 0.991] | P02-L0 1.000 [0.999, 1.001] | N/A |
| `v10:1` / `v10:0` | Worst tenth age | 0.442 [0.360, 0.526] | 0.451 [0.357, 0.555] | 0.432 [0.312, 0.580] | P08-L1 0.763 [0.735, 0.792] | N/A |
| `v10:1` / `v10:0` | Share delivered | 1.163 [1.108, 1.221] | 1.220 [1.159, 1.286] | 1.096 [1.035, 1.185] | P18-L0 1.010 [1.007, 1.014] | N/A |
| `v11:0` / `v10:0` | Mean age | 0.955 [0.927, 0.986] | 0.946 [0.926, 0.967] | 0.967 [0.910, 1.027] | P09-L1 1.204 [1.097, 1.321] | 1 |
| `v11:0` / `v10:0` | Best half age | 1.002 [0.990, 1.013] | 0.998 [0.979, 1.016] | 1.007 [1.000, 1.016] | P01-L0 1.090 [1.038, 1.145] | N/A |
| `v11:0` / `v10:0` | Worst tenth age | 0.962 [0.937, 0.993] | 0.947 [0.930, 0.965] | 0.980 [0.929, 1.039] | P09-L1 1.235 [1.109, 1.375] | N/A |
| `v11:0` / `v10:0` | Share delivered | 0.990 [0.979, 1.001] | 0.989 [0.970, 1.008] | 0.991 [0.984, 0.997] | P06-L1 0.919 [0.909, 0.929] | N/A |
| `calendar:1` / `calendar:0` | Mean age | 0.919 [0.884, 0.951] | 0.876 [0.833, 0.916] | 0.973 [0.951, 0.991] | P19-L1 0.997 [0.995, 0.999] | 0 |
| `calendar:1` / `calendar:0` | Best half age | 0.893 [0.828, 0.957] | 0.886 [0.802, 0.967] | 0.901 [0.791, 1.000] | P02-L0 1.000 [1.000, 1.000] | N/A |
| `calendar:1` / `calendar:0` | Worst tenth age | 0.931 [0.901, 0.960] | 0.894 [0.856, 0.934] | 0.979 [0.961, 0.990] | P19-L1 0.998 [0.995, 1.001] | N/A |
| `calendar:1` / `calendar:0` | Share delivered | 1.001 [1.000, 1.001] | 1.001 [1.001, 1.002] | 1.000 [1.000, 1.001] | P18-L1 1.000 [1.000, 1.000] | N/A |
| `v11:1` / `calendar:1` | Mean age | 1.120 [1.023, 1.227] | 1.288 [1.171, 1.424] | 0.945 [0.879, 1.008] | P01-L1 1.883 [1.748, 2.028] | 18 |
| `v11:1` / `calendar:1` | Best half age | 0.957 [0.825, 1.106] | 1.193 [1.019, 1.408] | 0.730 [0.637, 0.826] | P05-L0 1.876 [1.787, 1.970] | N/A |
| `v11:1` / `calendar:1` | Worst tenth age | 1.143 [1.043, 1.245] | 1.272 [1.160, 1.392] | 1.002 [0.903, 1.128] | P05-L1 1.836 [1.566, 2.154] | N/A |
| `v11:1` / `calendar:1` | Share delivered | 1.125 [0.987, 1.286] | 1.092 [0.906, 1.325] | 1.167 [0.984, 1.418] | P05-L0 0.585 [0.575, 0.594] | N/A |
| `v11:0` / `calendar:0` | Mean age | 3.090 [2.699, 3.537] | 3.533 [3.098, 4.047] | 2.624 [2.113, 3.245] | P09-L1 6.959 [5.692, 8.507] | 40 |
| `v11:0` / `calendar:0` | Best half age | 1.127 [0.906, 1.408] | 1.582 [1.237, 2.049] | 0.744 [0.656, 0.833] | P05-L0 3.900 [3.696, 4.115] | N/A |
| `v11:0` / `calendar:0` | Worst tenth age | 3.961 [3.190, 5.091] | 4.386 [3.437, 5.793] | 3.497 [2.477, 5.375] | P09-L1 23.757 [19.747, 28.581] | N/A |
| `v11:0` / `calendar:0` | Share delivered | 0.949 [0.837, 1.066] | 0.878 [0.730, 1.054] | 1.045 [0.936, 1.180] | P05-L0 0.409 [0.397, 0.422] | N/A |
| `v11:0:0` / `v10:0:0` | Mean age | 0.658 [0.615, 0.711] | 0.635 [0.580, 0.700] | 0.686 [0.621, 0.772] | P18-L0 1.009 [1.006, 1.011] | 0 |
| `v11:0:0` / `v10:0:0` | Best half age | 0.985 [0.955, 1.009] | 0.962 [0.916, 1.000] | 1.015 [1.004, 1.029] | P14-L1 1.063 [1.036, 1.090] | N/A |
| `v11:0:0` / `v10:0:0` | Worst tenth age | 0.594 [0.557, 0.642] | 0.560 [0.523, 0.599] | 0.639 [0.586, 0.725] | P18-L0 1.025 [1.014, 1.036] | N/A |
| `v11:0:0` / `v10:0:0` | Share delivered | 1.000 [0.983, 1.020] | 1.006 [0.976, 1.039] | 0.992 [0.987, 0.997] | P20-L0 0.950 [0.944, 0.956] | N/A |

### Candidate 2

| Arm / reference | Metric | All cells | Below 1 % | At least 1 % | Extreme cell (paired 95 % interval) | Cells with age interval above 1.03 |
|---|---|---:|---:|---:|---|---:|
| `v11:1` / `v10:1` | Mean age | 0.640 [0.590, 0.701] | 0.621 [0.559, 0.695] | 0.665 [0.584, 0.762] | P12-L0 1.010 [0.953, 1.071] | 0 |
| `v11:1` / `v10:1` | Best half age | 0.966 [0.917, 1.011] | 0.938 [0.857, 1.016] | 1.001 [0.986, 1.012] | P12-L1 1.218 [1.166, 1.271] | N/A |
| `v11:1` / `v10:1` | Worst tenth age | 0.583 [0.542, 0.634] | 0.542 [0.502, 0.590] | 0.637 [0.576, 0.725] | P18-L0 1.022 [0.999, 1.046] | N/A |
| `v11:1` / `v10:1` | Share delivered | 1.010 [0.996, 1.026] | 1.017 [0.992, 1.043] | 1.001 [0.994, 1.009] | P06-L0 0.954 [0.942, 0.966] | N/A |
| `v11:1` / `v10:0` | Mean age | 0.397 [0.359, 0.444] | 0.415 [0.385, 0.448] | 0.376 [0.318, 0.471] | P18-L0 0.939 [0.881, 1.001] | 0 |
| `v11:1` / `v10:0` | Best half age | 1.053 [0.959, 1.162] | 0.996 [0.879, 1.129] | 1.126 [1.010, 1.301] | P11-L0 1.757 [1.717, 1.798] | N/A |
| `v11:1` / `v10:0` | Worst tenth age | 0.310 [0.266, 0.360] | 0.305 [0.269, 0.347] | 0.316 [0.237, 0.419] | P18-L0 0.838 [0.719, 0.977] | N/A |
| `v11:1` / `v10:0` | Share delivered | 1.053 [1.031, 1.078] | 1.079 [1.044, 1.114] | 1.022 [1.010, 1.036] | P12-L0 0.990 [0.977, 1.003] | N/A |
| `v11:1` / `v11:0` | Mean age | 0.415 [0.373, 0.465] | 0.438 [0.409, 0.469] | 0.389 [0.322, 0.488] | P18-L0 0.926 [0.861, 0.996] | 0 |
| `v11:1` / `v11:0` | Best half age | 1.051 [0.960, 1.161] | 0.998 [0.884, 1.132] | 1.119 [1.007, 1.295] | P11-L0 1.726 [1.695, 1.757] | N/A |
| `v11:1` / `v11:0` | Worst tenth age | 0.322 [0.272, 0.377] | 0.322 [0.280, 0.370] | 0.322 [0.233, 0.439] | P18-L0 0.822 [0.706, 0.958] | N/A |
| `v11:1` / `v11:0` | Share delivered | 1.063 [1.044, 1.085] | 1.090 [1.063, 1.119] | 1.031 [1.019, 1.046] | P18-L0 1.003 [1.002, 1.004] | N/A |
| `v10:1` / `v10:0` | Mean age | 0.620 [0.559, 0.678] | 0.668 [0.627, 0.710] | 0.565 [0.473, 0.673] | P18-L0 0.930 [0.871, 0.993] | 0 |
| `v10:1` / `v10:0` | Best half age | 1.090 [1.024, 1.175] | 1.062 [0.996, 1.133] | 1.125 [1.011, 1.297] | P11-L0 1.700 [1.655, 1.747] | N/A |
| `v10:1` / `v10:0` | Worst tenth age | 0.531 [0.454, 0.607] | 0.562 [0.485, 0.645] | 0.495 [0.381, 0.633] | P18-L0 0.820 [0.700, 0.960] | N/A |
| `v10:1` / `v10:0` | Share delivered | 1.042 [1.028, 1.059] | 1.061 [1.040, 1.084] | 1.021 [1.011, 1.034] | P12-L0 0.990 [0.974, 1.006] | N/A |
| `v11:0` / `v10:0` | Mean age | 0.955 [0.927, 0.986] | 0.946 [0.926, 0.967] | 0.967 [0.910, 1.027] | P09-L1 1.204 [1.097, 1.321] | 1 |
| `v11:0` / `v10:0` | Best half age | 1.002 [0.990, 1.013] | 0.998 [0.979, 1.016] | 1.007 [1.000, 1.016] | P01-L0 1.090 [1.038, 1.145] | N/A |
| `v11:0` / `v10:0` | Worst tenth age | 0.962 [0.937, 0.993] | 0.947 [0.930, 0.965] | 0.980 [0.929, 1.039] | P09-L1 1.235 [1.109, 1.375] | N/A |
| `v11:0` / `v10:0` | Share delivered | 0.990 [0.979, 1.001] | 0.989 [0.970, 1.008] | 0.991 [0.984, 0.997] | P06-L1 0.919 [0.909, 0.929] | N/A |
| `calendar:1` / `calendar:0` | Mean age | 0.919 [0.884, 0.951] | 0.876 [0.833, 0.916] | 0.973 [0.951, 0.991] | P19-L1 0.997 [0.995, 0.999] | 0 |
| `calendar:1` / `calendar:0` | Best half age | 0.893 [0.828, 0.957] | 0.886 [0.802, 0.967] | 0.901 [0.791, 1.000] | P02-L0 1.000 [1.000, 1.000] | N/A |
| `calendar:1` / `calendar:0` | Worst tenth age | 0.931 [0.901, 0.960] | 0.894 [0.856, 0.934] | 0.979 [0.961, 0.990] | P19-L1 0.998 [0.995, 1.001] | N/A |
| `calendar:1` / `calendar:0` | Share delivered | 1.001 [1.000, 1.001] | 1.001 [1.001, 1.002] | 1.000 [1.000, 1.001] | P18-L1 1.000 [1.000, 1.000] | N/A |
| `v11:1` / `calendar:1` | Mean age | 1.397 [1.210, 1.632] | 1.768 [1.498, 2.111] | 1.048 [0.984, 1.121] | P15-L0 3.079 [2.793, 3.394] | 29 |
| `v11:1` / `calendar:1` | Best half age | 1.326 [1.069, 1.680] | 1.782 [1.325, 2.401] | 0.924 [0.817, 1.073] | P05-L0 3.855 [3.660, 4.061] | N/A |
| `v11:1` / `calendar:1` | Worst tenth age | 1.370 [1.195, 1.595] | 1.580 [1.343, 1.896] | 1.151 [0.980, 1.422] | P12-L0 3.429 [2.878, 4.085] | N/A |
| `v11:1` / `calendar:1` | Share delivered | 1.009 [0.893, 1.130] | 0.956 [0.799, 1.147] | 1.077 [0.958, 1.229] | P05-L0 0.476 [0.466, 0.486] | N/A |
| `v11:0` / `calendar:0` | Mean age | 3.090 [2.699, 3.537] | 3.533 [3.098, 4.047] | 2.624 [2.113, 3.245] | P09-L1 6.959 [5.692, 8.507] | 40 |
| `v11:0` / `calendar:0` | Best half age | 1.127 [0.906, 1.408] | 1.582 [1.237, 2.049] | 0.744 [0.656, 0.833] | P05-L0 3.900 [3.696, 4.115] | N/A |
| `v11:0` / `calendar:0` | Worst tenth age | 3.961 [3.190, 5.091] | 4.386 [3.437, 5.793] | 3.497 [2.477, 5.375] | P09-L1 23.757 [19.747, 28.581] | N/A |
| `v11:0` / `calendar:0` | Share delivered | 0.949 [0.837, 1.066] | 0.878 [0.730, 1.054] | 1.045 [0.936, 1.180] | P05-L0 0.409 [0.397, 0.422] | N/A |
| `v11:0:0` / `v10:0:0` | Mean age | 0.658 [0.615, 0.711] | 0.635 [0.580, 0.700] | 0.686 [0.621, 0.772] | P18-L0 1.009 [1.006, 1.011] | 0 |
| `v11:0:0` / `v10:0:0` | Best half age | 0.985 [0.955, 1.009] | 0.962 [0.916, 1.000] | 1.015 [1.004, 1.029] | P14-L1 1.063 [1.036, 1.090] | N/A |
| `v11:0:0` / `v10:0:0` | Worst tenth age | 0.594 [0.557, 0.642] | 0.560 [0.523, 0.599] | 0.639 [0.586, 0.725] | P18-L0 1.025 [1.014, 1.036] | N/A |
| `v11:0:0` / `v10:0:0` | Share delivered | 1.000 [0.983, 1.020] | 1.006 [0.976, 1.039] | 0.992 [0.987, 0.997] | P20-L0 0.950 [0.944, 0.956] | N/A |
<!-- queue-judgement-end -->
