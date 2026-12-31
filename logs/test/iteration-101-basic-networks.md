# Wire v11 in the basic networks, and calendars with another guard or wrong periods

31 December 2026. Evidence class `MODEL`. On air: NOT MEASURED. The networks and seeds were all used before, so these runs repeat known conditions and are no unseen test. Checked by their author only.

**Answer.** In the 21 networks of the plane of plan 7, wire v11 has the same ratio to the tuned calendar as wire v10 had, 0.976 [0.974, 0.978]. The gain of 3 to 9 % at 64 Clients from 1 % on and 128 Clients from 0.7 % on holds. With drifting links v11 has younger data than the calendar, 0.844 [0.821, 0.867], where v10 was not distinguishable. In the 20 joint networks of plan 9 a calendar with the guard of the schedule still wins, by less.

## Setup

- Engine of `c5998a88`. It repeats the baseline digest of plan 7 and the archived row of the dense calendar (seed 9921) in all 123 cells, so the archived rows of the baselines were used.
- Plane and variations: the 123 cells of plan 7, seeds 9900 to 9939, arm `v10` with `rescue=3` and `drain=1`. Queue rule as there: newest sample only, and eight records without a held sample in two cells.
- Joint networks: the 20 cells of plan 9, eight records, seeds 902001 to 902012. `common32` and `common200` are the common setting of iteration 095 with 32 and 200 us of guard for each second of hold. `common32` was selected on seeds 902001 to 902006, so the last six seeds stand separately. `tuned200` is the setting with 200 us that had the lowest score on the 20 tuning seeds of plan 9 in each cell.
- `wrong20` and `wrong50`: the table of the tuned calendar has the other of the two periods for each Client with probability 0.2 or 0.5. The Client knows its own period. `wrong0` gave the rows of the stock engine in 240 of 240 runs. [Patch](iteration-101-wrong-periods.patch)
- v11, the tuned and the common calendar repeat all 360 rows of iteration 095 on seeds 902007 to 902012.
- Student t intervals over seeds on the mean log ratio, not adjusted unless the text says so. The plan was written before the first run.

## Plane and variations


| Cells | Number | v11 / calendar | v10 / calendar | v11 / v10 | v11 / ALOHA |
|---|---:|---|---|---|---|
| all 21 basic | 21 | 0.976 [0.974, 0.978] | 0.976 [0.974, 0.977] | 1.000 [1.000, 1.001] | 0.789 [0.777, 0.800] |
| 16 Clients | 7 | 1.022 [1.018, 1.026] | 1.021 [1.017, 1.025] | 1.000 [1.000, 1.001] | 0.972 [0.961, 0.983] |
| 64 Clients | 7 | 0.974 [0.972, 0.975] | 0.973 [0.972, 0.975] | 1.000 [1.000, 1.000] | 0.802 [0.785, 0.819] |
| 128 Clients | 7 | 0.934 [0.933, 0.936] | 0.934 [0.932, 0.935] | 1.001 [1.000, 1.001] | 0.629 [0.616, 0.642] |
| 128 from 0.7 % | 6 | 0.914 [0.912, 0.917] | 0.914 [0.911, 0.917] | 1.000 [1.000, 1.001] | 0.615 [0.601, 0.628] |
| 128 at 0.5 % | 1 | 1.065 [1.055, 1.075] | 1.063 [1.053, 1.072] | 1.002 [1.001, 1.004] | 0.723 [0.698, 0.748] |
| all 60 s, 128 | 4 | 1.547 [1.535, 1.558] | 1.532 [1.521, 1.542] | 1.010 [1.008, 1.011] | 0.400 [0.389, 0.412] |
| all 60 s, 64 | 4 | 0.942 [0.938, 0.947] | 0.941 [0.936, 0.945] | 1.002 [1.001, 1.002] | 0.354 [0.338, 0.370] |
| half 60 s | 8 | 0.939 [0.937, 0.941] | 0.938 [0.935, 0.940] | 1.002 [1.001, 1.002] | 0.474 [0.462, 0.487] |
| all 900 s | 8 | 0.966 [0.965, 0.966] | 0.966 [0.965, 0.966] | 1.000 [1.000, 1.000] | 0.935 [0.933, 0.937] |
| random samples | 8 | 1.015 [1.013, 1.017] | 1.011 [1.009, 1.013] | 1.003 [1.003, 1.004] | 0.899 [0.894, 0.904] |
| thresholds 3 dB | 4 | 1.018 [0.997, 1.040] | 1.085 [1.045, 1.126] | 0.939 [0.922, 0.956] | 0.573 [0.560, 0.587] |
| drift | 8 | 0.844 [0.821, 0.867] | 1.020 [0.976, 1.067] | 0.827 [0.787, 0.869] | 0.740 [0.701, 0.781] |
| weak links | 8 | 1.012 [1.003, 1.020] | 1.005 [0.998, 1.013] | 1.006 [1.005, 1.008] | 0.773 [0.764, 0.782] |
| lost Beacons, blockage | 8 | 0.998 [0.996, 1.001] | 1.001 [0.999, 1.004] | 0.997 [0.996, 0.998] | 0.828 [0.820, 0.835] |
| all 123 | 123 | 0.979 [0.977, 0.981] | 0.991 [0.987, 0.996] | 0.987 [0.984, 0.991] | 0.709 [0.700, 0.717] |

Simultaneous count, younger / older / not distinguishable: [76, 35, 12]
Changed against v10: 16-07-poisson 1.006 [1.000, 1.013] -> 1.009 [1.003, 1.015]; 64-05-drift 1.054 [0.897, 1.238] -> 0.803 [0.724, 0.890]; 64-1-drift 1.032 [0.911, 1.170] -> 0.836 [0.761, 0.919]; 64-1-loss 0.996 [0.991, 1.001] -> 0.992 [0.988, 0.995]; 64-2-poisson 1.002 [0.999, 1.004] -> 1.004 [1.001, 1.006]; 64-2-drift 1.022 [0.911, 1.146] -> 0.839 [0.785, 0.897]; 128-07-drift 1.040 [0.919, 1.178] -> 0.795 [0.731, 0.863]; 128-07-loss 1.015 [1.005, 1.025] -> 1.007 [0.999, 1.015]; 128-2-poisson 1.004 [1.000, 1.009] -> 1.008 [1.004, 1.013]; 128-2-drift 0.914 [0.831, 1.005] -> 0.744 [0.688, 0.805]; 128-none-drift 0.935 [0.849, 1.029] -> 0.815 [0.765, 0.868]; 64-1-thr3 1.123 [1.047, 1.206] -> 1.031 [0.999, 1.064]; 128-1-thr3 1.165 [1.037, 1.307] -> 0.992 [0.952, 1.034]
Points of the claim: 0.972, 0.971, 0.969, 0.967, 0.966, 0.930, 0.915, 0.909, 0.909, 0.912, 0.912 | largest upper end 0.974
Calendar has less time above two periods in 91 of 123
Ages in the basic networks, v11 0.522 to 0.692, calendar 0.513 to 0.649
128-1 age and share, v11 0.5434 0.9686 calendar 0.5940 0.9637
Client airtime against the calendar, basic: 0.23 to 0.60
v11 / sense 1.043 [1.039, 1.048]
v11 / known-times 1.048 [1.044, 1.052]

| Cell | v11 / calendar |
|---|---|
| 16-05 | 1.022 [1.017, 1.027] |
| 16-07 | 1.025 [1.020, 1.030] |
| 16-1 | 1.023 [1.019, 1.026] |
| 16-2 | 1.023 [1.018, 1.028] |
| 16-5 | 1.021 [1.016, 1.026] |
| 16-10 | 1.019 [1.016, 1.023] |
| 16-none | 1.018 [1.015, 1.022] |
| 64-05 | 0.990 [0.987, 0.993] |
| 64-07 | 0.981 [0.979, 0.983] |
| 64-1 | 0.972 [0.970, 0.974] |
| 64-2 | 0.971 [0.968, 0.973] |
| 64-5 | 0.969 [0.967, 0.971] |
| 64-10 | 0.967 [0.965, 0.969] |
| 64-none | 0.966 [0.964, 0.968] |
| 128-05 | 1.065 [1.055, 1.075] |
| 128-07 | 0.930 [0.928, 0.932] |
| 128-1 | 0.915 [0.912, 0.918] |
| 128-2 | 0.909 [0.905, 0.912] |
| 128-5 | 0.909 [0.906, 0.912] |
| 128-10 | 0.912 [0.909, 0.914] |
| 128-none | 0.912 [0.909, 0.914] |
| 64-05-all900 | 0.982 [0.981, 0.983] |
| 64-05-half60 | 1.056 [1.040, 1.072] |
| 64-05-all60 | 1.243 [1.231, 1.255] |
| 64-1-all900 | 0.982 [0.981, 0.982] |
| 64-1-half60 | 0.945 [0.941, 0.948] |
| 64-1-all60 | 0.902 [0.897, 0.907] |
| 64-2-all900 | 0.981 [0.980, 0.981] |
| 64-2-half60 | 0.931 [0.927, 0.936] |
| 64-2-all60 | 0.853 [0.848, 0.858] |
| 64-none-all900 | 0.980 [0.979, 0.980] |
| 64-none-half60 | 0.917 [0.913, 0.921] |
| 64-none-all60 | 0.825 [0.822, 0.828] |
| 128-05-all900 | 0.951 [0.950, 0.952] |
| 128-05-half60 | 1.172 [1.163, 1.181] |
| 128-05-all60 | 1.635 [1.620, 1.650] |
| 128-1-all900 | 0.952 [0.951, 0.953] |
| 128-1-half60 | 0.868 [0.864, 0.872] |
| 128-1-all60 | 1.428 [1.396, 1.460] |
| 128-2-all900 | 0.951 [0.950, 0.952] |
| 128-2-half60 | 0.833 [0.829, 0.837] |
| 128-2-all60 | 1.550 [1.528, 1.571] |
| 128-none-all900 | 0.951 [0.950, 0.951] |
| 128-none-half60 | 0.838 [0.834, 0.842] |
| 128-none-all60 | 1.582 [1.570, 1.593] |
| 64-05-length | 0.989 [0.987, 0.992] |
| 64-1-length | 0.974 [0.972, 0.976] |
| 64-2-length | 0.972 [0.969, 0.974] |
| 64-none-length | 0.965 [0.963, 0.967] |
| 128-05-length | 1.072 [1.062, 1.082] |
| 128-1-length | 0.917 [0.914, 0.920] |
| 128-2-length | 0.911 [0.908, 0.914] |
| 128-none-length | 0.913 [0.910, 0.915] |
| 16-07-poisson | 1.009 [1.006, 1.012] |
| 16-07-weak | 1.071 [1.058, 1.085] |
| 16-07-drift | 0.903 [0.848, 0.963] |
| 16-07-loss | 1.042 [1.031, 1.053] |
| 16-2-poisson | 1.012 [1.010, 1.014] |
| 16-2-weak | 1.064 [1.048, 1.079] |
| 16-2-drift | 1.045 [0.989, 1.105] |
| 16-2-loss | 1.023 [1.018, 1.028] |
| 64-05-poisson | 1.016 [1.013, 1.019] |
| 64-05-weak | 1.060 [1.052, 1.069] |
| 64-05-drift | 0.803 [0.761, 0.847] |
| 64-05-loss | 1.035 [1.030, 1.040] |
| 64-1-log | 0.959 [0.957, 0.962] |
| 64-1-poisson | 1.007 [1.005, 1.008] |
| 64-1-weak | 1.003 [0.996, 1.009] |
| 64-1-outage | 0.991 [0.987, 0.996] |
| 64-1-drift | 0.836 [0.796, 0.879] |
| 64-1-loss | 0.992 [0.990, 0.993] |
| 64-1-queue8 | 1.001 [0.993, 1.009] |
| 64-2-poisson | 1.004 [1.002, 1.005] |
| 64-2-weak | 0.993 [0.986, 1.000] |
| 64-2-drift | 0.839 [0.810, 0.869] |
| 64-2-loss | 0.987 [0.985, 0.989] |
| 128-07-poisson | 1.039 [1.035, 1.043] |
| 128-07-weak | 1.045 [1.033, 1.057] |
| 128-07-drift | 0.795 [0.761, 0.830] |
| 128-07-loss | 1.007 [1.003, 1.011] |
| 128-2-log | 0.884 [0.881, 0.886] |
| 128-2-poisson | 1.008 [1.006, 1.011] |
| 128-2-weak | 0.951 [0.938, 0.963] |
| 128-2-outage | 0.920 [0.916, 0.924] |
| 128-2-drift | 0.744 [0.714, 0.776] |
| 128-2-loss | 0.953 [0.951, 0.955] |
| 128-2-queue8 | 0.921 [0.916, 0.926] |
| 128-none-poisson | 1.022 [1.018, 1.026] |
| 128-none-weak | 0.920 [0.907, 0.933] |
| 128-none-drift | 0.815 [0.788, 0.842] |
| 128-none-loss | 0.954 [0.953, 0.956] |
| 64-1-dloss | 0.988 [0.986, 0.990] |
| 64-1-bloss | 0.985 [0.983, 0.987] |
| 64-1-bdloss | 1.004 [1.002, 1.007] |
| 64-1-cap5 | 0.991 [0.989, 0.993] |
| 64-1-thr15 | 1.012 [1.005, 1.019] |
| 64-1-thr3 | 1.031 [1.014, 1.048] |
| 64-1-fade5 | 1.026 [1.021, 1.030] |
| 128-1-dloss | 0.930 [0.928, 0.932] |
| 128-1-bloss | 0.940 [0.937, 0.942] |
| 128-1-bdloss | 0.958 [0.955, 0.961] |
| 128-1-cap5 | 0.944 [0.943, 0.946] |
| 128-1-thr15 | 0.945 [0.938, 0.952] |
| 128-1-thr3 | 0.992 [0.971, 1.014] |
| 128-1-fade5 | 0.976 [0.973, 0.980] |
| 64-2-dloss | 0.978 [0.975, 0.980] |
| 64-2-bloss | 0.979 [0.977, 0.982] |
| 64-2-bdloss | 0.990 [0.987, 0.992] |
| 64-2-cap5 | 0.980 [0.977, 0.982] |
| 64-2-thr15 | 0.994 [0.987, 1.001] |
| 64-2-thr3 | 1.031 [1.015, 1.048] |
| 64-2-fade5 | 0.993 [0.990, 0.995] |
| 128-none-dloss | 0.901 [0.899, 0.904] |
| 128-none-bloss | 0.922 [0.920, 0.925] |
| 128-none-bdloss | 0.913 [0.910, 0.916] |
| 128-none-cap5 | 0.916 [0.914, 0.918] |
| 128-none-thr15 | 0.899 [0.895, 0.903] |
| 128-none-thr3 | 1.020 [0.977, 1.066] |
| 128-none-fade5 | 0.881 [0.879, 0.882] |
| 64-1-jam5 | 1.041 [1.035, 1.048] |
| 128-1-jam5 | 1.031 [1.025, 1.037] |
| 64-1-all300 | 0.951 [0.950, 0.952] |
| 128-1-all300 | 0.877 [0.875, 0.878] |

## Joint networks

Seeds 902001 to 902012:

| Arm | Mean age | Share delivered | v11 / arm | arm / tuned calendar |
|---|---:|---:|---|---|
| v11 | 24.1 | 45.7 | 1 | 1.851 [1.744, 1.965] |
| tuned | 15.6 | 59.2 | 1.851 [1.744, 1.965] | 1 |
| common32 | 15.8 | 64.3 | 1.793 [1.680, 1.915] | 1.032 [1.020, 1.044] |
| common200 | 16.7 | 48.6 | 1.567 [1.494, 1.643] | 1.181 [1.160, 1.203] |
| tuned200 | 17.2 | 54.5 | 1.634 [1.544, 1.730] | 1.133 [1.123, 1.143] |
| wrong0 | 15.6 | 59.2 | 1.851 [1.744, 1.965] | 1.000 [1.000, 1.000] |
| wrong20 | 15.8 | 57.0 | 1.819 [1.715, 1.928] | 1.018 [1.014, 1.021] |
| wrong50 | 16.0 | 52.7 | 1.753 [1.653, 1.859] | 1.056 [1.046, 1.066] |
| aloha | 11.5 | 34.4 | 1.972 [1.901, 2.046] | 0.939 [0.874, 1.009] |

Seeds 902007 to 902012:

| Arm | Mean age | Share delivered | v11 / arm | arm / tuned calendar |
|---|---:|---:|---|---|
| v11 | 25.7 | 45.2 | 1 | 1.856 [1.652, 2.085] |
| tuned | 17.0 | 58.5 | 1.856 [1.652, 2.085] | 1 |
| common32 | 17.2 | 63.6 | 1.805 [1.598, 2.038] | 1.028 [1.009, 1.048] |
| common200 | 18.2 | 47.5 | 1.575 [1.457, 1.703] | 1.178 [1.130, 1.228] |
| tuned200 | 18.7 | 53.7 | 1.647 [1.478, 1.835] | 1.127 [1.115, 1.139] |
| wrong0 | 17.0 | 58.5 | 1.856 [1.652, 2.085] | 1.000 [1.000, 1.000] |
| wrong20 | 17.2 | 56.0 | 1.817 [1.621, 2.037] | 1.021 [1.015, 1.027] |
| wrong50 | 17.3 | 52.5 | 1.764 [1.585, 1.964] | 1.052 [1.032, 1.072] |
| aloha | 12.5 | 34.0 | 1.969 [1.830, 2.120] | 0.942 [0.799, 1.112] |

## Pure ALOHA in the joint networks

`aloha` is pure ALOHA without control packets, tuned for each network on seeds 902101 to 902108 and run on seeds 902001 to 902012. The schedule has one setting for all networks. This run was added after the results of plan 9 were known, so it is development evidence.

**The schedule loses.** v11 has 1.972 [1.901, 2.046] times the age of tuned ALOHA. It is older in 19 of 20 networks and about equal in N16 (0.994). ALOHA against the tuned calendar is 0.939 [0.874, 1.009], not distinguishable over the seeds, and differs by network from 0.341 (N20) to 1.985 (N15). ALOHA delivers 34.4 % of the samples, the schedule 45.7 % and the calendar 59.2 %.

Check of the model, three networks and two seeds: removing the threshold shift, the drift, the bursts or the airtime limit changes the age of ALOHA, removing the loss of control packets does not, as expected without control packets. ALOHA packets survive a collision with a lead of 6 dB, DATA of the schedule in a shared slot do not. How much of the result this difference explains was not tested.

**Note of 31 December 2026.** Tested in [iteration 102](iteration-102-aloha.md): with equal collision rules the ratio is 1.886 [1.816, 1.959] without capture for both and 1.962 [1.893, 2.033] with 6 dB for both. The result stays. "Equal" means the capture threshold: the two collision tests stay different.

Settings (SF, greatest delay in s, sends, gap in s, newest first): N01 (8, 5, 6, 5, 0), N02 (10, 15, 2, 1, 0), N03 (10, 15, 4, 20, 0), N04 (10, 15, 1, 1, 0), N05 (10, 15, 4, 120, 1), N06 (10, 30, 4, 60, 0), N07 (10, 30, 2, 20, 1), N08 (10, 30, 4, 20, 0), N09 (10, 30, 2, 60, 1), N10 (10, 15, 2, 60, 0), N11 (10, 30, 2, 5, 1), N12 (10, 30, 3, 20, 1), N13 (10, 30, 4, 60, 0), N14 (10, 15, 2, 60, 0), N15 (10, 30, 3, 120, 0), N16 (9, 15, 3, 120, 0), N17 (10, 30, 2, 5, 1), N18 (10, 30, 1, 1, 0), N19 (10, 15, 2, 60, 0), N20 (10, 15, 6, 20, 1).

## What is not shown

- The drift result belongs to the newest-only queue and to 1 dB per square root of an hour with no other disturbance. In the joint networks v11 loses.
- No calendar was tuned anew. A calendar tuned with 200 us only could be younger than `tuned200`, because that search had fewer long holds.
- Wrong periods were tried by exchange of the two periods only.

## Files

[Rows of the plane and variations](iteration-101-basic-rows.csv.gz), 4,920. [Rows of the joint networks](iteration-101-joint-rows.csv.gz), 2,160. Runs: `tools/v11_basic_runs.py` and `tools/v11_joint_aloha.py`. Tables: `python -m tools.v11_basic_tables` with numpy and scipy.
