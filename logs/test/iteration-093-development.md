# Wave 093, development of the schedule for wire v10

Exploration before the confirming run. Unless a line says otherwise the evidence class is `MODEL`. Nothing here was measured on air.

## Corrections to earlier logs

Dated 2026-12-29. The logs themselves stay as they were written. Each point was checked against the archived source or output that it names.

| Log | It says | Correction |
|---|---|---|
| [Fairness review](iteration-092-fairness-review.md), packet length | Reception probability to the power of length / 81 B | Two scales. Scheduled DATA uses bytes / 81. The adaptive Beacon uses its airtime over that of 32 B DATA at SF9. A control packet without a given length, the sync of the calendar, uses a fixed exponent of 1.4. Source: `tools/experiments/exploration-092/fairness/patch.py` at `9e9f41b`. The ratio 0.938 is against the calendar of the study, tuned again (`a3.out`, same commit). |
| [Repeat filter and flash store](iteration-092-record-filter-and-store.md), column "Offered twice" | Records offered twice | The program counts every offer after the first, so the column is "Repeat offers". With 4 Clients and 3 s the six outputs hold 14 repeat offers and 10,671 distinct records, with 15 s the four outputs hold 0 and 7,256. Source: `test/exploration-092/vb2.cpp` at `0c74b3b`. |
| The same, cut erase | "serial 70, 2,000 trials" | The fixture labeled 70 makes 70 alternating appends and removals and appends once more to the empty store. It ran 2,000 trials for each probability. The archive has the program but not its raw output, so the percentages could not be checked again. Source: `poc2.cpp`, same commit. |

## How to read the tables

All tables are `MODEL`, 24 h runs, paired seeds. A ratio is the geometric mean age with the new part divided by the age with the rule of wire v9, unless the line names a calendar. Below 1 the data are younger. Brackets hold the 95 % interval.
A star marks an interval that includes 1. Cell names are Clients, limit in percent (`05` is 0.5, `07` is 0.7) and change. Constants were chosen on seeds 1 to 10. Seeds 11 to 20 judged them, and the last section says where they were used more than once.
The word *calendar* means a calendar tuned for the cell on development seeds, before the tuning of plan 7. That tuning later found better settings, on seeds 1 to 60: the calendar used here is 24 % older than the best one in `64-1-drift` and 3 % in `128-1-all60`, and at most 0.3 % in the 7 other cells named in the report of the plan. The other drift, load and threshold cells were not checked. So the ratios to the calendar below favor the schedule there.

## Compact list

One seed, limit 1 %, all Clients at 60 s, the rule of wire v9. Numbers per frame.

| Cell | Slots announced | Table DATA received | Open DATA received | Open DATA lost in collisions, of those sent | Samples made |
|---|---:|---:|---:|---:|---:|
| `64-1-all60` | 5.2 | 4.8 | 1.5 | 1.7 of 3.3 | 8 |
| `128-1-all60` | 5.1 | 4.6 | 1.6 | 8.3 of 9.9 | 16 |

A frame has room for about 11 slots, so about half of it had no table slot. The Beacon was at its packet limit with 37 entries of 16 bits.

| Cell, list and shorter guard alone | Ratio | Cell | Ratio |
|---|---|---|---|
| `128-1-all60` | 0.495 [0.487, 0.503] | `64-1-all60` | 0.630 [0.625, 0.636] |
| `128-1-half60` | 0.651 [0.636, 0.667] | `128-none-half60` | 0.852 [0.788, 0.921] |
| `64-2-all60` | 0.880 [0.874, 0.886] | `128-none-all60` | 0.907 [0.904, 0.911] |
| `128-07-poisson` | 0.865 [0.838, 0.893] | `128-2-poisson` | 0.866 [0.854, 0.879] |
| Plane, 21 cells | 0.989 to 1.003, mean 0.9985 | `64-1-drift` | 1.092* [0.953, 1.252] |

Against the calendar: `64-1-all60` 0.941, `128-1-half60` 0.915, `64-2-all60` 0.859. The calendar stays younger in `128-1-all60` (1.33), `128-none-all60` (1.60) and `128-05` (1.15), with random samples (1.02 to 1.08) and with 16 Clients (1.02 to 1.04).
With periods of 67 s, which do not fit the frame grid, the ratio to the earlier rule is 0.617 with 64 Clients and 0.661 with 128, half of them at 67 s (seeds 11 to 16).

## SF rule

| Group | Ratio | Group | Ratio |
|---|---|---|---|
| Plane, 21 cells | 0.960 to 0.999, mean 0.992 | DATA lost, 1 % | 0.933 (64), 0.929 (128) |
| DATA and Beacons lost, 1 % | 0.858, 0.860 | Interference, 1 % | 0.840, 0.857 |
| Fading of 5 dB, 1 % | 0.952, 0.956 | Thresholds 1.5 dB higher, 64 Clients | 1.010* (1 %), 1.013 (2 %) |
| `64-2-fade5` | 1.010 | Drift, 8 cells | 0.928* to 1.060*, not resolved |

With the earlier rule and spare time the steps balance at 10 % loss, so 10 % random loss alone moves the bias to its limit. Transmit time of a Client falls from 6.1 to 4.4 s/h in `64-1-dloss` and from 8.4 to 5.9 s/h in `64-1-jam5`.

## Dead spans

Interference 5 % of the time in bursts of 0.5 s, without capture. In one seed 139 of 903 Beacons (15 %) were heard by no Client. Age over the age without interference, 1 %, seeds 1 to 10:

| Rule | 64, all radios | 64, only Clients | 64, only Gateway | 64, 6 dB capture | 128, all radios | 128, 6 dB capture |
|---|---:|---:|---:|---:|---:|---:|
| Wire v9 | 1.32 | 1.17 | 1.08 | 1.05 | 1.45 | 1.09 |
| Without the SF correction | 1.10 | 1.06 | 1.03 | 1.02 | 1.23 | 1.04 |

| Parts, cells `64-1`, `128-1`, `64-2`, `128-none` with interference | Ratio |
|---|---|
| One miss for each Client and Beacon | 0.998, 0.996, 1.002, 0.992 |
| and misses taken back (adopted) | 0.921, 0.879, 0.958, 0.912 |
| and an early Beacon (removed later, see [Repairs](#repairs)) | 0.889, 0.877, 0.938, 0.882 |
| and listening before the Beacon (not adopted) | 0.869, 0.850, 0.928, 0.873 |

With all four parts the plane stays within 0.998 to 1.002. The rule found 399 of 408 dead spans in `64-1-jam5` and 392 of 400 in `128-1-jam5` (seeds 1 to 5), with 18 and 4 false alarms.

## Random samples

| Cell | To the earlier rule | To the calendar |
|---|---|---|
| `16-07` | 0.957 [0.946, 0.967] | 1.007* [0.999, 1.016] |
| `16-2` | 0.991 [0.988, 0.994] | 1.018 [1.013, 1.022] |
| `64-05` | 0.893 [0.873, 0.914] | 1.031 [1.020, 1.043] |
| `64-1` | 0.921 [0.907, 0.936] | 1.016 [1.011, 1.020] |
| `64-2` | 0.936 [0.925, 0.947] | 1.011 [1.007, 1.016] |
| `128-07` | 0.845 [0.825, 0.866] | 1.048 [1.035, 1.062] |
| `128-2` | 0.852 [0.842, 0.863] | 1.016 [1.008, 1.024] |
| `128-none` | 0.892 [0.889, 0.895] | 1.018 [1.006, 1.030] |

The calendar stays younger. The other 113 cells do not change. Mean of the eight cells on seeds 1 to 10: all parts 0.913, only the repair of evidence and rate 0.993, without steady slots 0.984, without the reserve of open slots 0.923.

## Rescue slot

| Cells | Ratio | Highest cell |
|---|---:|---:|
| Drift, 8 | 0.698 | 0.771 |
| Thresholds 3 dB higher, 4 | 0.584 | 0.813 |
| Plane, 21 | 0.998 | 1.001 |
| Weak links, 8 | 0.996 | 1.013 |
| Random samples | 1.005 | 1.011 |
| Interference without capture | 1.015 | 1.027 |

Against the calendar the eight drift cells have a mean ratio of 0.949 (0.807 to 1.094), and seven of the eight intervals include 1. This calendar was too old in at least one of them, so the ratio says nothing about a win. If Clients with an unconfirmed boot stay out of the slot, six cells give 0.903 instead of 0.715 (seeds 1 to 10).
The geometric mean over the Clients falls by 3 to 7 % in the three cells that were checked, so the gain is in few Clients.

## Merge of the parts

Seeds 1 to 10, all 121 cells, ratio to the rule of wire v9, highest cell in parentheses.

| Arm | Plane (21) | Variants (56) | Extra (44) | All (121) |
|---|---|---|---|---|
| (a) SF rule and dead spans | 0.9909 (0.999) | 0.9897 (1.089) | 0.9622 (1.058) | 0.9798 (1.089 `64-05-drift`) |
| (b) (a) and list | 0.9897 (0.999) | 0.9741 (1.026) | 0.9162 (1.018) | 0.9553 (1.026 `16-07-drift`) |
| (c) (a) and random samples | 0.9909 (0.999) | 0.9766 (1.089) | 0.9622 (1.058) | 0.9738 (1.089 `64-05-drift`) |
| (d) (b) and random samples | 0.9897 (0.999) | 0.9706 (1.026) | 0.9162 (1.018) | 0.9537 (1.026 `16-07-drift`) |
| (e) (d) and rescue slot, **chosen** | 0.9879 (0.999) | 0.9388 (1.001) | 0.8769 (1.010) | 0.9239 (1.010 `64-2-fade5`) |

- Counting one miss for each Beacon costs age in `64-05-drift`: without it arm (a) goes from 1.089 to 0.992.
- The rescue slot takes the reserved room of one frame in seven. Its largest cost over (d) is 1.013 [1.009, 1.017] in `128-1-all60`.
- The first list could replace an ordinary table that already served all known samples. After the repair `16-07-drift` in (b) went from 1.111 to 1.026.

## Judged result of the merged rule

Arm (e), seeds 11 to 20. Mean of the plane 0.988 (0.922 to 0.999), of the variants 0.921 (0.587 to 0.999), of the extra cells 0.872 (0.313 to 1.009). Two of 121 cells are above 1.005.

| Plane, Clients | 0.5 % | 0.7 % | 1 % | 2 % | 5 % | 10 % | No limit |
|---|---|---|---|---|---|---|---|
| 16 | 0.985 [0.974, 0.996] | 0.994 [0.990, 0.998] | 0.995 [0.991, 0.998] | 0.996 [0.994, 0.999] | 0.998 [0.997, 0.999] | 0.999 [0.998, 0.999] | 0.998 [0.997, 0.999] |
| 64 | 0.973 [0.964, 0.981] | 0.983 [0.976, 0.989] | 0.988 [0.983, 0.992] | 0.994 [0.992, 0.996] | 0.997 [0.996, 0.998] | 0.997 [0.996, 0.998] | 0.996 [0.995, 0.997] |
| 128 | 0.922 [0.900, 0.944] | 0.975 [0.968, 0.982] | 0.980 [0.973, 0.987] | 0.992 [0.991, 0.994] | 0.995 [0.993, 0.997] | 0.995 [0.995, 0.996] | 0.995 [0.994, 0.996] |

| Change | `16-07` | `16-2` | `64-05` | `64-1` | `64-2` | `128-07` | `128-2` | `128-none` |
|---|---|---|---|---|---|---|---|---|
| Spread periods | 0.987 [0.984, 0.991] | 0.997 [0.995, 0.999] | 0.949 [0.936, 0.961] | 0.989 [0.986, 0.993] | 0.994 [0.992, 0.996] | 0.945 [0.927, 0.964] | 0.994 [0.993, 0.995] | 0.992 [0.991, 0.993] |
| Random samples | 0.951 [0.940, 0.963] | 0.983 [0.979, 0.987] | 0.878 [0.856, 0.900] | 0.912 [0.896, 0.929] | 0.929 [0.916, 0.942] | 0.833 [0.811, 0.856] | 0.845 [0.834, 0.856] | 0.892 [0.888, 0.896] |
| Weak links | 0.994 [0.988, 1.001] | 0.999 [0.993, 1.005] | 0.944 [0.932, 0.955] | 0.993 [0.987, 0.998] | 0.998 [0.995, 1.002] | 0.970 [0.963, 0.978] | 0.991 [0.983, 0.998] | 0.970 [0.946, 0.995] |
| Power on and off | 0.991 [0.985, 0.997] | 0.996 [0.994, 0.999] | 0.976 [0.964, 0.988] | 0.989 [0.985, 0.993] | 0.994 [0.992, 0.997] | 0.972 [0.963, 0.981] | 0.992 [0.990, 0.994] | 0.998 [0.997, 0.999] |
| Drifting links | 0.587 [0.438, 0.786] | 0.753 [0.605, 0.938] | 0.687 [0.586, 0.807] | 0.703 [0.599, 0.826] | 0.744 [0.645, 0.858] | 0.642 [0.561, 0.734] | 0.733 [0.650, 0.827] | 0.678 [0.595, 0.773] |
| Beacons lost, blockage | 0.936 [0.912, 0.960] | 0.999 [0.995, 1.003] | 0.906 [0.891, 0.921] | 0.973 [0.962, 0.984] | 0.997 [0.991, 1.002] | 0.934 [0.920, 0.948] | 0.994 [0.990, 0.999] | 0.995 [0.992, 0.998] |
| Queue of eight | 0.995 [0.980, 1.010] | 0.996 [0.994, 0.997] | 0.975 [0.966, 0.984] | 0.987 [0.981, 0.992] | 0.995 [0.993, 0.998] | 0.961 [0.949, 0.974] | 0.992 [0.991, 0.994] | 0.995 [0.994, 0.996] |

| Change | `64-1` | `128-1` | `64-2` | `128-none` |
|---|---|---|---|---|
| 10 % of DATA lost | 0.933 [0.910, 0.958] | 0.921 [0.902, 0.941] | 0.983 [0.977, 0.990] | 0.986 [0.977, 0.996] |
| 10 % of Beacons lost | 0.972 [0.957, 0.987] | 0.948 [0.928, 0.969] | 1.001 [0.999, 1.002] | 0.996 [0.992, 1.000] |
| Both lost | 0.856 [0.824, 0.889] | 0.849 [0.821, 0.878] | 0.964 [0.955, 0.974] | 0.933 [0.903, 0.965] |
| Interference, no capture | 0.816 [0.776, 0.859] | 0.799 [0.767, 0.833] | 0.914 [0.895, 0.934] | 0.872 [0.842, 0.902] |
| Thresholds 1.5 dB higher | 0.980 [0.962, 0.998] | 0.942 [0.913, 0.972] | 1.009 [1.005, 1.014] | 0.997 [0.992, 1.003] |
| Thresholds 3 dB higher | 0.578 [0.424, 0.788] | 0.313 [0.230, 0.424] | 0.811 [0.726, 0.907] | 0.724 [0.627, 0.835] |
| Fading of 5 dB | 0.956 [0.941, 0.970] | 0.937 [0.907, 0.968] | 1.009 [1.006, 1.012] | 0.942 [0.912, 0.973] |
| Half of the Clients at 60 s | 0.963 [0.954, 0.972] | 0.613 [0.591, 0.637] | 0.985 [0.982, 0.989] | 0.846 [0.781, 0.916] |
| All at 60 s | 0.591 [0.581, 0.600] | 0.504 [0.488, 0.521] | 0.856 [0.848, 0.864] | 0.890 [0.887, 0.893] |
| All at 300 s | 0.993 [0.991, 0.994] | 0.989 [0.987, 0.990] | 0.997 [0.996, 0.997] | 0.996 [0.996, 0.996] |
| All at 900 s | 0.997 [0.997, 0.998] | 0.997 [0.997, 0.998] | 0.999 [0.998, 0.999] | 0.999 [0.999, 0.999] |

## Limits of this exploration

- Seeds 11 to 20 were used twice for the SF rule, the dead spans, the random samples and the rescue slot, and three times for the list. The last judged table is therefore not independent evidence.
- The two groups with many Clients at 60 s led the design of the list.
- The runs have no clock error. The decode curve of the SF rule (1 dB) is close to that of the model (0.75 dB).
- No build, no board and no held-out seed was used. RF, the search time on the board and the retune to SF10 are NOT MEASURED.

## Audit of the frozen rule

A second reader checked commit `2e9c168` on development seeds. All tables above are from before the [repairs](#repairs).

| Part | Finding | Consequence |
|---|---|---|
| Dead spans | In a 4 h run of `128-none` with 30 % of the control packets lost, the Gateway sent six pairs of Beacons in consecutive frames. The model drops the old table for Clients that missed the second one, which suppressed 18 valid slots. An acknowledgment distance of 1 frame has no code. | The early Beacon has to wait for the end of the announced span, or the model has to keep the old tables |
| Dense calendar | It chose a record up to 0.39 s before the record was sampled. Five cases in 4 h of `64-1-jam5`. | A fault of the baseline, in its favor. Repair before the confirming run |
| Rescue slot | The model places the packet by the clock of the Gateway. With an error of 100 ppm in the test, one of three accepted packets was 87 ms off, more than the receive half-window of 80 ms | Launch by the clock of the Client, and open a wider window |
| Rescue slot | Under a long pause an acknowledgment can lie 32 to 54 frames after the Beacon that it refers to. The open list has 32 places. | Accept the packet and leave out its acknowledgment, or add a format |
| Turns | The smallest distance between two slots of a Client depends on what only the Gateway knows | Send it in the cycle field, which turns do not use |
| Draws | Reception draws are paired by frame number, so arms with frames of 15 s use other draws | State it, or index by time |

The proof work found one more: turns could pass a Client that had waited more than 16 Beacons. The repair gives these Clients entries first and refuses a table with turns that leaves one of them out.

## Repairs

Decided on 2026-12-29, before the confirming run. The constants of the rule stay.

| Repair | Result, `MODEL`, development seeds |
|---|---|
| A Client that waited more than 16 Beacons is no member and gets an entry | Seeds 1 to 6: mean 1.000 in the plane, with random samples and with spread periods, highest 1.001. `128-1-half60` 1.004* [0.995, 1.013] |
| The list with turns is also tried with 32 frames and a pause | Seeds 1 to 4: `128-05-all60` 0.536, `128-05-half60` 0.663, others 0.996 to 1.001 |
| Early Beacon removed | The limit was set before the numbers: at least 2 % younger with interference. With a model that keeps the old tables it gave 1.2 % without capture and 0 % with 6 dB capture. The misses are still taken back |
| The limit of two spans in a row counts the spans that were taken back | In `64-1-jam5`, seed 1, three in a row were taken back before, two after |
| Rescue packet by the clock of the Client, worst case 100 ppm, reception in the whole room, no acknowledgment after 31 frames | Not judged alone |
| The dense calendar selects a record only when it sends | About 0.06 % |
| At most 62 entries beside a list, least distance of turns in the period field | Not judged alone |

## Where the repaired rule still loses

Ratios to the dense calendar of plan 7 with its own tuning, before the repairs unless marked, seeds 1 to 6 (1 to 4 for the first two). The causes come from one traced run for each cell.

| Cells | Ratio | Cause |
|---|---|---|
| `128-05-all60`, `128-05-half60` | 3.02 and 1.75, repaired 1.62 and 1.16 | One Beacon in about 30 frames acknowledges at most 216 table slots |
| `64-05-all60`, `128-05` | 1.24, 1.08 | The same for the first. The second was not traced |
| `64-05-weak`, `16-07-weak`, `16-2-weak` | 1.06, 1.05, 1.05 | A loss is seen only at the next Beacon. The calendar repeats blindly |
| `64-05-loss`, `16-07-loss` | 1.07, 1.04 | The same. The calendar spends 9.5 against 4.1 s/h in the first |
| `64-05-drift`, `64-2-drift`, `16-2-drift`, `64-1-drift` | 1.15 [0.86, 1.53], 1.07, 1.07, 1.06, all intervals include 1 | One or two Clients that reach the Gateway only at SF10 |
| 16 Clients in the plane | 1.015 to 1.021 | A frame has free time, so repeats cost nothing |
