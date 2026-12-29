# Wire v11 against the wire v10 rule on the final engine

These are MODEL results on development seeds already seen during the study. On air, timing and range are NOT MEASURED.

- **Newest sample only.** The newest accepted reading is younger than v10 overall, at 0.665 [0.609, 0.730]. It is younger in 38 of 40 cells. P18-L0 and P18-L1 both round to 1.010 and sit just above the 1% band before rounding. Delivered records are older when they arrive, at 1.052 [1.007, 1.099].
- **Default queue, eight records.** Overall age is lower at 0.936 [0.907, 0.966]. Of 40 cells, 30 are younger, two are equal within 1%, and eight are older. The best half is near equal at 1.003. The delivered share is lower at 0.985 [0.972, 1.000], and age at delivery is near equal at 1.004.
- **Where the default queue is older.** P17-L1 1.148, P02-L1 1.117, P15-L0 1.069, P12-L0 1.055, P10-L0 1.033, P03-L1 1.025, P03-L0 1.023, and P02-L0 1.016. The maximum with 10% dead boards is 1.027. The depth-8 sweep with 128 Clients and 0% weak share gives 1.051 [1.004, 1.099].
- **Against the tuned calendar with newest sample only.** Age is higher overall at 1.132 [1.028, 1.249] and below the 1% Gateway limit at 1.322 [1.199, 1.461]. At or above 1%, v11 is younger in 14 of 18 cells, with an overall ratio of 0.937 [0.868, 1.009]. That interval includes 1.

<!-- comparison-start -->
| Condition | v11/baseline [95% interval] | Better / within 1% / worse | Seeds |
|---|---:|---:|---|
| Depth 8, all limits, all Clients | 0.936 [0.907, 0.966] | 30 / 2 / 8 | 734109400–734109403 |
| Depth 8, all limits, worst 10% | 0.939 [0.914, 0.967] | 27 / 6 / 7 | 734109400–734109403 |
| Depth 8, all limits, worst 25% | 0.935 [0.906, 0.965] | 30 / 2 / 8 | 734109400–734109403 |
| Depth 8, all limits, worst 50% | 0.934 [0.904, 0.965] | 29 / 3 / 8 | 734109400–734109403 |
| Depth 8, all limits, best 50% | 1.003 [0.983, 1.019] | 10 / 13 / 17 | 734109400–734109403 |
| Depth 8, all limits, share delivered | 0.985 [0.972, 1.000] | 5 / 20 / 15 | 734109400–734109403 |
| Depth 8, all limits, age at delivery | 1.004 [0.965, 1.041] | 16 / 2 / 22 | 734109400–734109403 |
| Depth 8, Gateway below 1%, all Clients | 0.943 [0.915, 0.979] | 16 / 0 / 6 | 734109400–734109403 |
| Depth 8, Gateway below 1%, worst 10% | 0.947 [0.922, 0.979] | 13 / 4 / 5 | 734109400–734109403 |
| Depth 8, Gateway below 1%, worst 25% | 0.942 [0.916, 0.975] | 16 / 0 / 6 | 734109400–734109403 |
| Depth 8, Gateway below 1%, worst 50% | 0.940 [0.912, 0.976] | 16 / 0 / 6 | 734109400–734109403 |
| Depth 8, Gateway below 1%, best 50% | 0.999 [0.964, 1.028] | 9 / 2 / 11 | 734109400–734109403 |
| Depth 8, Gateway below 1%, share delivered | 0.982 [0.957, 1.007] | 5 / 7 / 10 | 734109400–734109403 |
| Depth 8, Gateway below 1%, age at delivery | 1.000 [0.943, 1.056] | 11 / 1 / 10 | 734109400–734109403 |
| Depth 8, Gateway at least 1%, all Clients | 0.928 [0.877, 0.976] | 14 / 2 / 2 | 734109400–734109403 |
| Depth 8, Gateway at least 1%, worst 10% | 0.930 [0.885, 0.976] | 14 / 2 / 2 | 734109400–734109403 |
| Depth 8, Gateway at least 1%, worst 25% | 0.927 [0.875, 0.976] | 14 / 2 / 2 | 734109400–734109403 |
| Depth 8, Gateway at least 1%, worst 50% | 0.926 [0.874, 0.977] | 13 / 3 / 2 | 734109400–734109403 |
| Depth 8, Gateway at least 1%, best 50% | 1.008 [0.998, 1.020] | 1 / 11 / 6 | 734109400–734109403 |
| Depth 8, Gateway at least 1%, share delivered | 0.990 [0.983, 0.996] | 0 / 13 / 5 | 734109400–734109403 |
| Depth 8, Gateway at least 1%, age at delivery | 1.008 [0.958, 1.057] | 5 / 1 / 12 | 734109400–734109403 |
| Newest only, all limits, all Clients | 0.665 [0.609, 0.730] | 38 / 0 / 2 | 734109400–734109403 |
| Newest only, all limits, worst 10% | 0.586 [0.537, 0.644] | 38 / 0 / 2 | 734109400–734109403 |
| Newest only, all limits, worst 25% | 0.608 [0.556, 0.668] | 38 / 0 / 2 | 734109400–734109403 |
| Newest only, all limits, worst 50% | 0.638 [0.585, 0.700] | 38 / 0 / 2 | 734109400–734109403 |
| Newest only, all limits, best 50% | 0.982 [0.948, 1.009] | 12 / 15 / 13 | 734109400–734109403 |
| Newest only, all limits, share delivered | 0.998 [0.980, 1.018] | 9 / 11 / 20 | 734109400–734109403 |
| Newest only, all limits, age at delivery | 1.052 [1.007, 1.099] | 5 / 6 / 29 | 734109400–734109403 |
| Newest only, Gateway below 1%, all Clients | 0.647 [0.576, 0.731] | 22 / 0 / 0 | 734109400–734109403 |
| Newest only, Gateway below 1%, worst 10% | 0.562 [0.503, 0.626] | 22 / 0 / 0 | 734109400–734109403 |
| Newest only, Gateway below 1%, worst 25% | 0.587 [0.524, 0.657] | 22 / 0 / 0 | 734109400–734109403 |
| Newest only, Gateway below 1%, worst 50% | 0.619 [0.553, 0.696] | 22 / 0 / 0 | 734109400–734109403 |
| Newest only, Gateway below 1%, best 50% | 0.958 [0.905, 1.003] | 11 / 5 / 6 | 734109400–734109403 |
| Newest only, Gateway below 1%, share delivered | 1.002 [0.970, 1.037] | 8 / 1 / 13 | 734109400–734109403 |
| Newest only, Gateway below 1%, age at delivery | 1.003 [0.960, 1.041] | 5 / 6 / 11 | 734109400–734109403 |
| Newest only, Gateway at least 1%, all Clients | 0.687 [0.603, 0.787] | 16 / 0 / 2 | 734109400–734109403 |
| Newest only, Gateway at least 1%, worst 10% | 0.618 [0.547, 0.720] | 16 / 0 / 2 | 734109400–734109403 |
| Newest only, Gateway at least 1%, worst 25% | 0.635 [0.561, 0.736] | 16 / 0 / 2 | 734109400–734109403 |
| Newest only, Gateway at least 1%, worst 50% | 0.661 [0.582, 0.762] | 16 / 0 / 2 | 734109400–734109403 |
| Newest only, Gateway at least 1%, best 50% | 1.012 [1.001, 1.026] | 1 / 10 / 7 | 734109400–734109403 |
| Newest only, Gateway at least 1%, share delivered | 0.993 [0.987, 0.998] | 1 / 10 / 7 | 734109400–734109403 |
| Newest only, Gateway at least 1%, age at delivery | 1.114 [1.054, 1.197] | 0 / 0 / 18 | 734109400–734109403 |
| Weak share 64/0%/depth 0 | 0.695 [0.594, 0.813] | 12 / 0 / 0 | 882001–882012 |
| Weak share 64/10%/depth 0 | 0.770 [0.681, 0.871] | 10 / 1 / 1 | 882001–882012 |
| Weak share 64/25%/depth 0 | 0.739 [0.679, 0.805] | 12 / 0 / 0 | 882001–882012 |
| Weak share 64/50%/depth 0 | 0.704 [0.618, 0.803] | 12 / 0 / 0 | 882001–882012 |
| Weak share 64/75%/depth 0 | 0.722 [0.665, 0.783] | 12 / 0 / 0 | 882001–882012 |
| Weak share 64/100%/depth 0 | 0.671 [0.626, 0.719] | 12 / 0 / 0 | 882001–882012 |
| Weak share 128/0%/depth 0 | 0.690 [0.615, 0.773] | 12 / 0 / 0 | 882001–882012 |
| Weak share 128/10%/depth 0 | 0.792 [0.718, 0.874] | 12 / 0 / 0 | 882001–882012 |
| Weak share 128/25%/depth 0 | 0.769 [0.719, 0.822] | 12 / 0 / 0 | 882001–882012 |
| Weak share 128/50%/depth 0 | 0.704 [0.641, 0.773] | 12 / 0 / 0 | 882001–882012 |
| Weak share 128/75%/depth 0 | 0.670 [0.629, 0.714] | 12 / 0 / 0 | 882001–882012 |
| Weak share 128/100%/depth 0 | 0.679 [0.647, 0.712] | 12 / 0 / 0 | 882001–882012 |
| Weak share 64/0%/depth 8 | 1.005 [0.931, 1.086] | 4 / 4 / 4 | 882001–882012 |
| Weak share 64/10%/depth 8 | 0.961 [0.936, 0.988] | 9 / 2 / 1 | 882001–882012 |
| Weak share 64/25%/depth 8 | 0.983 [0.962, 1.005] | 8 / 0 / 4 | 882001–882012 |
| Weak share 64/50%/depth 8 | 0.951 [0.923, 0.980] | 9 / 3 / 0 | 882001–882012 |
| Weak share 64/75%/depth 8 | 0.974 [0.937, 1.013] | 8 / 1 / 3 | 882001–882012 |
| Weak share 64/100%/depth 8 | 0.936 [0.895, 0.979] | 10 / 1 / 1 | 882001–882012 |
| Weak share 128/0%/depth 8 | 1.051 [1.004, 1.099] | 3 / 1 / 8 | 882001–882012 |
| Weak share 128/10%/depth 8 | 0.999 [0.952, 1.049] | 6 / 1 / 5 | 882001–882012 |
| Weak share 128/25%/depth 8 | 0.991 [0.974, 1.007] | 7 / 1 / 4 | 882001–882012 |
| Weak share 128/50%/depth 8 | 0.982 [0.948, 1.017] | 9 / 1 / 2 | 882001–882012 |
| Weak share 128/75%/depth 8 | 0.957 [0.922, 0.993] | 7 / 1 / 4 | 882001–882012 |
| Weak share 128/100%/depth 8 | 0.931 [0.906, 0.957] | 11 / 0 / 1 | 882001–882012 |
| 16-stable-dead | 1.005 [0.999, 1.010] | 0 / 6 / 2 | 881001–881008 |
| 16-loss-dead | 1.013 [1.007, 1.018] | 0 / 1 / 7 | 881001–881008 |
| 16-weak-dead | 1.027 [1.013, 1.042] | 0 / 1 / 7 | 881001–881008 |
| 64-stable-dead | 1.004 [1.001, 1.008] | 0 / 7 / 1 | 881001–881008 |
| 64-loss-dead | 1.013 [1.010, 1.017] | 0 / 3 / 5 | 881001–881008 |
| 64-weak-dead | 1.019 [1.014, 1.025] | 0 / 0 / 8 | 881001–881008 |
| 128-stable-dead | 1.004 [1.002, 1.006] | 0 / 8 / 0 | 881001–881008 |
| 128-loss-dead | 1.014 [1.010, 1.018] | 0 / 1 / 7 | 881001–881008 |
| 128-weak-dead | 1.019 [1.014, 1.025] | 0 / 0 / 8 | 881001–881008 |
| 16-hourly-loss0 | 0.995 [0.986, 1.004] | 2 / 6 / 0 | 881001–881008 |
| 16-hourly-loss0.1 | 1.002 [0.981, 1.024] | 3 / 2 / 3 | 881001–881008 |
| 64-hourly-loss0 | 1.007 [0.987, 1.027] | 2 / 2 / 4 | 881001–881008 |
| 64-hourly-loss0.1 | 1.005 [0.994, 1.017] | 1 / 4 / 3 | 881001–881008 |
| Newest only vs. calendar, all limits, all Clients | 1.132 [1.028, 1.249] | 16 / 1 / 23 | 734109400–734109403 |
| Newest only vs. calendar, all limits, worst 10% | 1.176 [1.069, 1.290] | 13 / 0 / 27 | 734109400–734109403 |
| Newest only vs. calendar, all limits, worst 25% | 1.181 [1.068, 1.302] | 13 / 0 / 27 | 734109400–734109403 |
| Newest only vs. calendar, all limits, worst 50% | 1.158 [1.052, 1.278] | 13 / 2 / 25 | 734109400–734109403 |
| Newest only vs. calendar, all limits, best 50% | 0.938 [0.821, 1.064] | 26 / 0 / 14 | 734109400–734109403 |
| Newest only vs. calendar, all limits, share delivered | 1.092 [0.956, 1.247] | 18 / 3 / 19 | 734109400–734109403 |
| Newest only vs. calendar, all limits, age at delivery | 0.602 [0.486, 0.746] | 31 / 0 / 9 | 734109400–734109403 |
| Newest only vs. calendar, Gateway below 1%, all Clients | 1.322 [1.199, 1.461] | 2 / 0 / 20 | 734109400–734109403 |
| Newest only vs. calendar, Gateway below 1%, worst 10% | 1.335 [1.206, 1.468] | 3 / 0 / 19 | 734109400–734109403 |
| Newest only vs. calendar, Gateway below 1%, worst 25% | 1.361 [1.216, 1.512] | 3 / 0 / 19 | 734109400–734109403 |
| Newest only vs. calendar, Gateway below 1%, worst 50% | 1.345 [1.210, 1.491] | 2 / 1 / 19 | 734109400–734109403 |
| Newest only vs. calendar, Gateway below 1%, best 50% | 1.148 [1.011, 1.310] | 8 / 0 / 14 | 734109400–734109403 |
| Newest only vs. calendar, Gateway below 1%, share delivered | 1.048 [0.870, 1.279] | 11 / 0 / 11 | 734109400–734109403 |
| Newest only vs. calendar, Gateway below 1%, age at delivery | 0.844 [0.669, 1.052] | 13 / 0 / 9 | 734109400–734109403 |
| Newest only vs. calendar, Gateway at least 1%, all Clients | 0.937 [0.868, 1.009] | 14 / 1 / 3 | 734109400–734109403 |
| Newest only vs. calendar, Gateway at least 1%, worst 10% | 1.007 [0.914, 1.122] | 10 / 0 / 8 | 734109400–734109403 |
| Newest only vs. calendar, Gateway at least 1%, worst 25% | 0.992 [0.913, 1.087] | 10 / 0 / 8 | 734109400–734109403 |
| Newest only vs. calendar, Gateway at least 1%, worst 50% | 0.965 [0.890, 1.043] | 11 / 1 / 6 | 734109400–734109403 |
| Newest only vs. calendar, Gateway at least 1%, best 50% | 0.732 [0.647, 0.819] | 18 / 0 / 0 | 734109400–734109403 |
| Newest only vs. calendar, Gateway at least 1%, share delivered | 1.148 [0.972, 1.386] | 7 / 3 / 8 | 734109400–734109403 |
| Newest only vs. calendar, Gateway at least 1%, age at delivery | 0.399 [0.343, 0.476] | 18 / 0 / 0 | 734109400–734109403 |
| Plan 7, all limits, all Clients | 0.985 [0.972, 0.996] | 13 / 100 / 10 | 31–34 |
| Plan 7, all limits, worst 10% | 0.978 [0.956, 0.996] | 18 / 74 / 31 | 31–34 |
| Plan 7, all limits, worst 25% | 0.980 [0.962, 0.995] | 14 / 85 / 24 | 31–34 |
| Plan 7, all limits, worst 50% | 0.982 [0.966, 0.995] | 13 / 92 / 18 | 31–34 |
| Plan 7, all limits, best 50% | 1.001 [1.000, 1.001] | 0 / 122 / 1 | 31–34 |
| Plan 7, stable plane, all Clients | 1.000 [1.000, 1.001] | 0 / 21 / 0 | 31–34 |
| Plan 7, stable plane, worst 10% | 1.000 [0.998, 1.002] | 1 / 20 / 0 | 31–34 |
| Plan 7, stable plane, worst 25% | 1.000 [0.998, 1.001] | 1 / 20 / 0 | 31–34 |
| Plan 7, stable plane, worst 50% | 1.000 [0.999, 1.001] | 0 / 21 / 0 | 31–34 |
| Plan 7, stable plane, best 50% | 1.000 [1.000, 1.001] | 0 / 21 / 0 | 31–34 |
| Plan 7, Gateway below 1%, all Clients | 0.957 [0.911, 1.000] | 5 / 21 / 0 | 31–34 |
| Plan 7, Gateway below 1%, worst 10% | 0.934 [0.866, 0.998] | 8 / 15 / 3 | 31–34 |
| Plan 7, Gateway below 1%, worst 25% | 0.943 [0.882, 0.999] | 6 / 17 / 3 | 31–34 |
| Plan 7, Gateway below 1%, worst 50% | 0.949 [0.894, 0.999] | 5 / 19 / 2 | 31–34 |
| Plan 7, Gateway below 1%, best 50% | 1.001 [1.000, 1.003] | 0 / 25 / 1 | 31–34 |
| Plan 7, Gateway at least 1% or unlimited, all Clients | 0.992 [0.983, 1.000] | 8 / 79 / 10 | 31–34 |
| Plan 7, Gateway at least 1% or unlimited, worst 10% | 0.990 [0.972, 1.005] | 10 / 59 / 28 | 31–34 |
| Plan 7, Gateway at least 1% or unlimited, worst 25% | 0.990 [0.976, 1.002] | 8 / 68 / 21 | 31–34 |
| Plan 7, Gateway at least 1% or unlimited, worst 50% | 0.991 [0.979, 1.001] | 8 / 73 / 16 | 31–34 |
| Plan 7, Gateway at least 1% or unlimited, best 50% | 1.001 [1.000, 1.001] | 0 / 97 / 0 | 31–34 |

### Where v11 is older

- Depth 8, all Clients above 1.01 (`P02-L0` 1.016, `P02-L1` 1.117, `P03-L0` 1.023, `P03-L1` 1.025, `P10-L0` 1.033, `P12-L0` 1.055, `P15-L0` 1.069, `P17-L1` 1.148).
- Depth 8, worst 10% above 1.01 (`P02-L0` 1.023, `P02-L1` 1.101, `P03-L0` 1.019, `P10-L0` 1.044, `P12-L0` 1.115, `P15-L0` 1.041, `P17-L1` 1.172).
- Depth 8, worst 25% above 1.01 (`P02-L0` 1.019, `P02-L1` 1.108, `P03-L0` 1.015, `P03-L1` 1.015, `P10-L0` 1.042, `P12-L0` 1.098, `P15-L0` 1.051, `P17-L1` 1.172).
- Depth 8, worst 50% above 1.01 (`P02-L0` 1.017, `P02-L1` 1.116, `P03-L0` 1.023, `P03-L1` 1.025, `P10-L0` 1.039, `P12-L0` 1.074, `P15-L0` 1.060, `P17-L1` 1.161).
- Depth 8, best 50% above 1.01 (`P01-L0` 1.067, `P01-L1` 1.022, `P02-L1` 1.010, `P03-L0` 1.055, `P03-L1` 1.060, `P04-L0` 1.030, `P06-L0` 1.043, `P06-L1` 1.019, `P08-L0` 1.037, `P11-L0` 1.017, `P13-L0` 1.026, `P13-L1` 1.028, `P14-L0` 1.038, `P14-L1` 1.012, `P15-L0` 1.120, `P16-L0` 1.037, `P16-L1` 1.047).
- Depth 8, age at delivery above 1.01 (`P01-L0` 1.161, `P01-L1` 1.082, `P02-L0` 1.061, `P02-L1` 1.064, `P03-L0` 1.094, `P03-L1` 1.111, `P06-L0` 1.118, `P06-L1` 1.102, `P08-L0` 1.013, `P09-L0` 1.050, `P09-L1` 1.142, `P10-L0` 1.024, `P16-L0` 1.035, `P16-L1` 1.110, `P17-L0` 1.078, `P17-L1` 1.078, `P18-L0` 1.063, `P18-L1` 1.035, `P19-L0` 1.068, `P19-L1` 1.050, `P20-L0` 1.094, `P20-L1` 1.090).
- Newest only, all Clients above 1.01 (`P18-L0` 1.010, `P18-L1` 1.010).
- Newest only, worst 10% above 1.01 (`P18-L0` 1.028, `P18-L1` 1.040).
- Newest only, worst 25% above 1.01 (`P18-L0` 1.022, `P18-L1` 1.023).
- Newest only, worst 50% above 1.01 (`P18-L0` 1.017, `P18-L1` 1.017).
- Newest only, best 50% above 1.01 (`P02-L0` 1.011, `P08-L0` 1.011, `P10-L1` 1.010, `P12-L1` 1.025, `P13-L0` 1.047, `P13-L1` 1.030, `P14-L0` 1.088, `P14-L1` 1.043, `P15-L0` 1.048, `P15-L1` 1.068, `P16-L0` 1.055, `P16-L1` 1.055, `P19-L1` 1.013).
- Newest only, age at delivery above 1.01 (`P02-L0` 1.038, `P02-L1` 1.029, `P03-L1` 1.094, `P06-L1` 1.024, `P08-L0` 1.052, `P08-L1` 1.035, `P09-L0` 1.038, `P09-L1` 1.100, `P10-L0` 1.040, `P10-L1` 1.081, `P11-L0` 1.023, `P11-L1` 1.034, `P12-L1` 1.011, `P13-L0` 1.164, `P13-L1` 1.218, `P14-L0` 1.018, `P14-L1` 1.017, `P15-L0` 1.079, `P15-L1` 1.116, `P16-L0` 1.373, `P16-L1` 1.443, `P17-L0` 1.048, `P17-L1` 1.051, `P18-L0` 1.040, `P18-L1` 1.038, `P19-L0` 1.158, `P19-L1` 1.226, `P20-L0` 1.077, `P20-L1` 1.088).
- Weak share above 1.01 (128/0%/depth 8 1.051).
- Dead boards and hourly reporters above 1.01 (16-loss-dead 1.013, 16-weak-dead 1.027, 64-loss-dead 1.013, 64-weak-dead 1.019, 128-loss-dead 1.014, 128-weak-dead 1.019).

### Absolute delivery outcomes for depth 8

| Arm | Delivered / generated | Share delivered | Mean age at delivery |
|---|---:|---:|---:|
| v10 | 4,138,499 / 8,158,752 | 50.72% | 303.95 s |
| v11 | 4,079,597 / 8,158,752 | 50.00% | 298.62 s |
<!-- comparison-end -->

## Independent judgement of ERR-280

A separate worker evaluated the frozen R1 repair on 40 joint cells and 24 seeds
(886001–886024) unseen at the time of selection. The [judgement rows](iteration-095-wire-v11-comparison-err-280-judgement-rows.csv.gz)
retain 5,760 runs over two depths and three arms. The depth-8 runs number refused
samples. The v10 arm uses the corrected launch timing. The profile bootstrap
keeps both length variants together. All intervals are 95%.

<!-- judgement-start -->
| Arm vs. v10 | Depth 8 all Clients | Depth 8 best half | Depth 8 delivered share | Newest-only all Clients |
|---|---:|---:|---:|---:|
| v11 before ERR-280 | 0.931 [0.899, 0.964] | 1.036 [1.007, 1.072] | 0.962 [0.939, 0.982] | 0.671 [0.630, 0.721] |
| v11 with ERR-280 | 0.947 [0.918, 0.974] | 0.999 [0.982, 1.014] | 0.989 [0.977, 1.001] | 0.660 [0.616, 0.713] |
<!-- judgement-end -->

The repair met the limits set before the run. An added criterion during the
work required depth-8 mean age of at most 0.941 times v10. The observed
ratio was 0.947. This judgement is also MODEL evidence.

## Model and counts

30 December 2026. Iteration 095, gates G2 and G4. The final development
engine is from `b3d38f8`. The `rescue=1` arm uses the wire v10 record
selection and airtime checks at launch. The `rescue=3` arm includes ERR-280,
so a rescue reception no longer counts as an answer to a scheduled table slot.

The joint rows use the 40 scenarios of the
[ADR-123 comparison](iteration-095-who-counts.md). Depth 8 sends newest first
and sets `count_refused=1`. The firmware advances the record number when a
full queue refuses a sample, so a later record number lets the Gateway
account for generation during queue overflow. The [earlier comparison rows](iteration-095-wire-v11-comparison-count-refused-0-rows.csv.gz)
preserve the `b036bf6` results with the old v10 launch model and
`count_refused=0` at depth 8. Summarize those rows with the tool at `63ddaef`.
The Gateway split contains 22 cells below 10,000 ppm and 18 at or above it.

The age of a Client is the time-mean age of its newest accepted sample
while powered, divided by that Client's reporting period. Each run ranks
Clients within its own arm. The tails take the arithmetic mean over the
indicated fraction, rounded up to a whole Client. The joint conditions use
the geometric mean of the paired ratios across seeds and cells. The 95%
interval resamples 20 profiles with 4,000 bootstrap draws, keeping their
two length variants together. The Gateway subsets resample their own
profiles. Counts classify each cell's geometric mean across all four
seeds. For Plan 7 the bootstrap resamples cells.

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

The [development rows](iteration-095-wire-v11-comparison-rows.csv.gz)
contain 2,408 v10/v11 arm runs and 160 tuned calendar runs. They cover
both joint depths, both weak-share depths, the dead-board and hourly
cases, and 123 Plan 7 cells. The comparison command regenerates and
checks the development tables, regression list and independent judgement table.

```sh
python -m tools.wire_v11_comparison summary --check-record
```

To repeat the development runs, build the engine from `b3d38f8` using the
[engine build command](../../tools/experiments/engine/README.md#command-line).
For per-record delivery age, use a scratch observer from the same build
with one reporting statement immediately after `++node.distinct;` in
`RunStats::deliver` in `report.h`.

```cpp
std::printf("%.17g\n", at - taken);
```

Compile a scratch copy of `lora_experiment.cpp` beside the modified
`report.h`, adding `-Itools/experiments/engine` to the build command.
For each joint, calendar and depth-8 weak-share run, the tool compares every
power-client row and every run field except host timing against the stock
engine. It also matches the number of observations to the distinct-delivery
count. The following command accepts `--part 1/4` through `--part 4/4` for
parallel execution. Combine disjoint part files with `merge-sweep`.

```sh
python -m tools.wire_v11_comparison sweep "$ENGINE" comparison.csv.gz --observer "$OBSERVER" --calendar
```
