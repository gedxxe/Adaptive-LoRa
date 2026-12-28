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

From before the [repairs](#repairs). The [exploration of plan 7](#exploration-of-plan-7) has the present rule. Arm (e), seeds 11 to 20. Mean of the plane 0.988 (0.922 to 0.999), of the variants 0.921 (0.587 to 0.999), of the extra cells 0.872 (0.313 to 1.009). Two of 121 cells are above 1.005.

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

- This list is about the tables above. Seeds 11 to 20 were used twice for the SF rule, the dead spans, the random samples and the rescue slot, and three times for the list. The last judged table is therefore not independent evidence.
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

## Exploration of plan 7

`MODEL`, **exploration**, seeds 1 to 20, 24 h. Repaired rule, engine of commit `db2dce7`, settings of [`v10_settings.json`](../../tools/experiments/configs/v10_settings.json). These numbers replace the judged table above, which is from before the repairs and has another calendar.
The calendar and ALOHA were tuned on seeds 1 to 60 and the rule was chosen on seeds 1 to 20, so nothing here is a confirmation. The confirming run uses seeds 9900 to 9939.

Each number is the geometric mean age with wire v10 divided by the age with the other design, with the 95 % interval over the paired seeds. *Dense* is the calendar with frames of 7.5 s. A group is the mean of the log ratios of its cells, and the last entry is its highest cell.

| Group (cells) | v9, worst cell | dense, worst cell | ALOHA, worst cell |
|---|---|---|---|
| plane, 16 Clients (7) | 0.994 [0.992, 0.995], 0.999 16-10 | 1.020 [1.015, 1.025], 1.023 16-2 | 0.980 [0.969, 0.990], 0.996 16-5 |
| plane, 64 Clients (7) | 0.990 [0.988, 0.991], 0.997 64-10 | 0.973 [0.970, 0.976], 0.988 64-05 | 0.779 [0.750, 0.810], 0.798 64-1 |
| plane, 128 Clients (7) | 0.980 [0.977, 0.983], 0.995 128-10 | 0.934 [0.931, 0.936], 1.076 128-05 | 0.616 [0.599, 0.634], 0.694 128-05 |
| all900 (8) | 0.996 [0.996, 0.996], 0.999 64-none-all900 | 0.966 [0.965, 0.967], 0.982 64-05-all900 | 0.936 [0.933, 0.939], 0.976 64-2-all900 |
| half60 (8) | 0.818 [0.805, 0.830], 0.993 64-none-half60 | 0.944 [0.936, 0.952], 1.178 128-05-half60 | 0.460 [0.446, 0.474], 0.653 64-05-half60 |
| all60 (8) | 0.689 [0.686, 0.692], 0.969 64-none-all60 | 1.201 [1.196, 1.205], 1.633 128-05-all60 | 0.383 [0.364, 0.404], 0.594 64-05-all60 |
| length (8) | 0.970 [0.966, 0.975], 0.997 64-none-length | 0.964 [0.962, 0.967], 1.091 128-05-length | 0.701 [0.684, 0.720], 0.800 64-1-length |
| poisson (8) | 0.902 [0.896, 0.908], 0.984 16-2-poisson | 1.013 [1.010, 1.015], 1.034 128-07-poisson | 0.894 [0.886, 0.902], 0.993 16-2-poisson |
| weak (8) | 0.983 [0.980, 0.985], 1.001 16-2-weak | 1.006 [0.995, 1.016], 1.065 64-05-weak | 0.756 [0.741, 0.772], 1.044 16-07-weak |
| drift (8) | 0.739 [0.686, 0.796], 0.819 16-2-drift | 1.061 [1.001, 1.125], 1.155 64-05-drift | 1.008 [0.882, 1.151], 1.286 16-2-drift |
| loss (8) | 0.967 [0.963, 0.970], 1.000 16-2-loss | 1.005 [1.002, 1.008], 1.060 64-05-loss | 0.828 [0.815, 0.841], 0.988 16-07-loss |
| log (2) | 0.991 [0.990, 0.992], 0.993 128-2-log | 0.919 [0.916, 0.922], 0.958 64-1-log | 0.589 [0.574, 0.604], 0.753 64-1-log |
| outage (2) | 0.990 [0.989, 0.992], 0.992 128-2-outage | 0.940 [0.936, 0.944], 0.973 64-1-outage | 0.767 [0.750, 0.783], 0.855 64-1-outage |
| queue8 (2) | 0.990 [0.987, 0.992], 0.992 128-2-queue8 | 0.960 [0.951, 0.970], 1.001 64-1-queue8 | 0.714 [0.691, 0.738], 0.838 64-1-queue8 |
| dloss (4) | 0.956 [0.950, 0.962], 0.986 128-none-dloss | 0.948 [0.945, 0.951], 0.989 64-1-dloss | 0.656 [0.637, 0.674], 0.773 64-1-dloss |
| bloss (4) | 0.981 [0.977, 0.986], 1.000 64-2-bloss | 0.955 [0.952, 0.957], 0.984 64-1-bloss | 0.702 [0.684, 0.722], 0.809 64-1-bloss |
| bdloss (4) | 0.900 [0.887, 0.912], 0.965 64-2-bdloss | 0.965 [0.963, 0.967], 1.003 64-1-bdloss | 0.669 [0.651, 0.688], 0.786 64-1-bdloss |
| cap5 (4) | 0.972 [0.967, 0.978], 0.993 128-none-cap5 | 0.955 [0.953, 0.958], 0.988 64-1-cap5 | 0.688 [0.669, 0.707], 0.799 64-1-cap5 |
| thr15 (4) | 0.984 [0.977, 0.991], 1.009 64-2-thr15 | 0.966 [0.956, 0.976], 1.013 64-1-thr15 | 0.664 [0.646, 0.681], 0.790 64-1-thr15 |
| thr3 (4) | 0.583 [0.523, 0.650], 0.823 64-2-thr3 | 1.109 [1.043, 1.179], 1.239 128-1-thr3 | 0.603 [0.571, 0.637], 0.770 64-1-thr3 |
| fade5 (4) | 0.961 [0.952, 0.969], 1.009 64-2-fade5 | 0.964 [0.962, 0.967], 1.021 64-1-fade5 | 0.899 [0.893, 0.906], 0.969 64-1-fade5 |
| jam5 (2) | 0.813 [0.794, 0.832], 0.829 64-1-jam5 | 1.036 [1.030, 1.042], 1.043 64-1-jam5 | 0.730 [0.711, 0.748], 0.815 64-1-jam5 |
| all300 (2) | 0.990 [0.990, 0.991], 0.992 64-1-all300 | 0.913 [0.911, 0.915], 0.952 64-1-all300 | 0.661 [0.655, 0.666], 0.800 64-1-all300 |

Ideal carrier sense, with which every Client hears every other one, is younger than wire v10 in the plane (ratio 1.046) and in the groups all at 900 s (1.015), half at 60 s (1.130), all at 60 s (1.498) and drift (1.643). A calendar that knows each sampling time is younger too: 1.050, 1.013, 1.194 and 1.613 in the first four.

Age with all parts divided by the age without one part:

| Part | Plane | Its own cells |
|---|---|---|
| margin | 0.992 | loss 0.974, dloss 0.961, cap5 0.979, fade5 0.965 |
| dead_span | 1.000 | bloss 0.998, bdloss 0.997, cap5 0.998, jam5 0.962 |
| list | 0.998 | half60 0.833, all60 0.708 |
| irregular | 1.000 | poisson 0.975 |
| rescue | 0.998 | weak 0.994, drift 0.754, thr15 0.983, thr3 0.619 |

### All 123 cells

| Cell | v9 | dense | ALOHA |
|---|---|---|---|
| 16-05 | 0.985 [0.978, 0.992] | 1.017 [1.011, 1.024] | 0.947 [0.917, 0.977] |
| 16-07 | 0.989 [0.986, 0.993] | 1.022 [1.017, 1.027] | 0.978 [0.955, 1.000] |
| 16-1 | 0.992 [0.989, 0.995] | 1.021 [1.016, 1.026] | 0.985 [0.975, 0.996] |
| 16-2 | 0.995 [0.994, 0.997] | 1.023 [1.017, 1.030] | 0.969 [0.958, 0.979] |
| 16-5 | 0.998 [0.997, 0.998] | 1.021 [1.015, 1.028] | 0.996 [0.990, 1.001] |
| 16-10 | 0.999 [0.997, 1.000] | 1.019 [1.014, 1.024] | 0.993 [0.987, 0.999] |
| 16-none | 0.998 [0.997, 0.998] | 1.017 [1.014, 1.021] | 0.991 [0.984, 0.997] |
| 64-05 | 0.973 [0.968, 0.978] | 0.988 [0.985, 0.992] | 0.763 [0.730, 0.798] |
| 64-07 | 0.983 [0.979, 0.986] | 0.979 [0.977, 0.982] | 0.794 [0.763, 0.826] |
| 64-1 | 0.988 [0.986, 0.990] | 0.971 [0.968, 0.974] | 0.798 [0.768, 0.829] |
| 64-2 | 0.994 [0.993, 0.995] | 0.971 [0.967, 0.976] | 0.779 [0.750, 0.810] |
| 64-5 | 0.997 [0.997, 0.998] | 0.969 [0.965, 0.973] | 0.775 [0.746, 0.806] |
| 64-10 | 0.997 [0.997, 0.998] | 0.967 [0.964, 0.971] | 0.774 [0.744, 0.804] |
| 64-none | 0.997 [0.996, 0.998] | 0.967 [0.964, 0.971] | 0.773 [0.744, 0.804] |
| 128-05 | 0.932 [0.919, 0.944] | 1.076 [1.062, 1.090] | 0.694 [0.659, 0.731] |
| 128-07 | 0.973 [0.970, 0.977] | 0.928 [0.924, 0.931] | 0.632 [0.612, 0.652] |
| 128-1 | 0.981 [0.977, 0.984] | 0.913 [0.909, 0.917] | 0.612 [0.592, 0.632] |
| 128-2 | 0.992 [0.991, 0.993] | 0.906 [0.901, 0.911] | 0.597 [0.577, 0.618] |
| 128-5 | 0.995 [0.994, 0.996] | 0.906 [0.901, 0.911] | 0.594 [0.574, 0.615] |
| 128-10 | 0.995 [0.995, 0.996] | 0.909 [0.905, 0.914] | 0.596 [0.576, 0.617] |
| 128-none | 0.995 [0.995, 0.995] | 0.909 [0.905, 0.913] | 0.596 [0.576, 0.617] |
| 64-05-all900 | 0.991 [0.990, 0.992] | 0.982 [0.981, 0.983] | 0.961 [0.956, 0.966] |
| 64-05-half60 | 0.824 [0.804, 0.845] | 1.071 [1.045, 1.097] | 0.653 [0.600, 0.711] |
| 64-05-all60 | 0.578 [0.574, 0.582] | 1.249 [1.229, 1.270] | 0.594 [0.559, 0.631] |
| 64-1-all900 | 0.997 [0.997, 0.998] | 0.981 [0.981, 0.982] | 0.973 [0.968, 0.977] |
| 64-1-half60 | 0.963 [0.959, 0.968] | 0.941 [0.935, 0.947] | 0.554 [0.534, 0.574] |
| 64-1-all60 | 0.591 [0.586, 0.596] | 0.898 [0.894, 0.903] | 0.339 [0.320, 0.360] |
| 64-2-all900 | 0.999 [0.998, 0.999] | 0.981 [0.980, 0.981] | 0.976 [0.972, 0.979] |
| 64-2-half60 | 0.986 [0.983, 0.988] | 0.929 [0.921, 0.937] | 0.522 [0.505, 0.541] |
| 64-2-all60 | 0.859 [0.853, 0.865] | 0.851 [0.845, 0.856] | 0.306 [0.286, 0.327] |
| 64-none-all900 | 0.999 [0.999, 0.999] | 0.980 [0.979, 0.980] | 0.975 [0.971, 0.978] |
| 64-none-half60 | 0.993 [0.992, 0.994] | 0.917 [0.911, 0.924] | 0.512 [0.494, 0.530] |
| 64-none-all60 | 0.969 [0.965, 0.974] | 0.826 [0.821, 0.831] | 0.295 [0.275, 0.316] |
| 128-05-all900 | 0.988 [0.987, 0.989] | 0.951 [0.950, 0.952] | 0.887 [0.883, 0.890] |
| 128-05-half60 | 0.608 [0.600, 0.616] | 1.178 [1.164, 1.192] | 0.544 [0.517, 0.572] |
| 128-05-all60 | 0.524 [0.521, 0.526] | 1.633 [1.611, 1.654] | 0.481 [0.458, 0.506] |
| 128-1-all900 | 0.997 [0.997, 0.998] | 0.952 [0.951, 0.953] | 0.905 [0.901, 0.910] |
| 128-1-half60 | 0.618 [0.602, 0.633] | 0.874 [0.858, 0.891] | 0.353 [0.337, 0.368] |
| 128-1-all60 | 0.504 [0.491, 0.517] | 1.398 [1.365, 1.432] | 0.356 [0.337, 0.377] |
| 128-2-all900 | 0.998 [0.998, 0.998] | 0.951 [0.950, 0.951] | 0.908 [0.904, 0.912] |
| 128-2-half60 | 0.790 [0.760, 0.821] | 0.833 [0.827, 0.839] | 0.325 [0.307, 0.344] |
| 128-2-all60 | 0.761 [0.747, 0.775] | 1.520 [1.489, 1.552] | 0.379 [0.364, 0.396] |
| 128-none-all900 | 0.999 [0.999, 0.999] | 0.951 [0.950, 0.952] | 0.909 [0.905, 0.913] |
| 128-none-half60 | 0.866 [0.827, 0.908] | 0.857 [0.825, 0.889] | 0.333 [0.316, 0.351] |
| 128-none-all60 | 0.891 [0.889, 0.894] | 1.578 [1.562, 1.594] | 0.394 [0.377, 0.413] |
| 64-05-length | 0.948 [0.934, 0.962] | 0.991 [0.988, 0.995] | 0.769 [0.735, 0.804] |
| 64-1-length | 0.985 [0.983, 0.988] | 0.972 [0.969, 0.975] | 0.800 [0.770, 0.831] |
| 64-2-length | 0.994 [0.993, 0.995] | 0.973 [0.968, 0.977] | 0.782 [0.752, 0.813] |
| 64-none-length | 0.997 [0.996, 0.999] | 0.965 [0.962, 0.969] | 0.775 [0.746, 0.806] |
| 128-05-length | 0.886 [0.866, 0.906] | 1.091 [1.076, 1.107] | 0.712 [0.678, 0.747] |
| 128-1-length | 0.970 [0.963, 0.976] | 0.915 [0.911, 0.919] | 0.615 [0.595, 0.636] |
| 128-2-length | 0.993 [0.992, 0.994] | 0.909 [0.904, 0.914] | 0.600 [0.580, 0.621] |
| 128-none-length | 0.995 [0.995, 0.996] | 0.911 [0.907, 0.915] | 0.598 [0.578, 0.619] |
| 16-07-poisson | 0.951 [0.942, 0.959] | 1.004 [1.000, 1.009] | 0.974 [0.965, 0.982] |
| 16-07-weak | 0.992 [0.987, 0.998] | 1.056 [1.045, 1.066] | 1.044 [1.019, 1.069] |
| 16-07-drift | 0.723 [0.611, 0.855] | 1.052 [0.929, 1.191] | 1.123 [0.931, 1.356] |
| 16-07-loss | 0.934 [0.917, 0.952] | 1.039 [1.030, 1.048] | 0.988 [0.969, 1.008] |
| 16-2-poisson | 0.984 [0.981, 0.986] | 1.010 [1.008, 1.012] | 0.993 [0.989, 0.996] |
| 16-2-weak | 1.001 [0.998, 1.004] | 1.056 [1.041, 1.072] | 0.986 [0.955, 1.018] |
| 16-2-drift | 0.819 [0.727, 0.922] | 1.131 [1.038, 1.233] | 1.286 [1.079, 1.533] |
| 16-2-loss | 1.000 [0.999, 1.001] | 1.024 [1.014, 1.033] | 0.962 [0.954, 0.971] |
| 64-05-poisson | 0.878 [0.867, 0.890] | 1.018 [1.014, 1.021] | 0.917 [0.907, 0.927] |
| 64-05-weak | 0.945 [0.938, 0.952] | 1.065 [1.051, 1.080] | 0.852 [0.820, 0.886] |
| 64-05-drift | 0.712 [0.635, 0.799] | 1.155 [0.999, 1.336] | 1.179 [0.933, 1.488] |
| 64-05-loss | 0.906 [0.895, 0.916] | 1.060 [1.052, 1.068] | 0.868 [0.843, 0.894] |
| 64-1-log | 0.989 [0.987, 0.991] | 0.958 [0.955, 0.962] | 0.753 [0.739, 0.768] |
| 64-1-poisson | 0.913 [0.905, 0.922] | 1.006 [1.004, 1.008] | 0.926 [0.916, 0.936] |
| 64-1-weak | 0.994 [0.990, 0.997] | 0.996 [0.988, 1.004] | 0.801 [0.774, 0.830] |
| 64-1-outage | 0.989 [0.986, 0.991] | 0.973 [0.970, 0.976] | 0.855 [0.829, 0.882] |
| 64-1-drift | 0.753 [0.685, 0.828] | 1.040 [0.957, 1.131] | 1.088 [0.890, 1.331] |
| 64-1-loss | 0.977 [0.971, 0.984] | 0.998 [0.995, 1.002] | 0.859 [0.839, 0.879] |
| 64-1-queue8 | 0.987 [0.983, 0.991] | 1.001 [0.987, 1.014] | 0.838 [0.803, 0.875] |
| 64-2-poisson | 0.928 [0.922, 0.935] | 1.003 [1.002, 1.005] | 0.919 [0.907, 0.931] |
| 64-2-weak | 0.998 [0.996, 1.000] | 0.990 [0.981, 0.999] | 0.718 [0.690, 0.748] |
| 64-2-drift | 0.814 [0.750, 0.885] | 1.045 [0.949, 1.151] | 1.094 [0.888, 1.346] |
| 64-2-loss | 0.999 [0.998, 1.001] | 0.992 [0.988, 0.995] | 0.833 [0.813, 0.853] |
| 128-07-poisson | 0.833 [0.820, 0.847] | 1.034 [1.028, 1.040] | 0.849 [0.839, 0.860] |
| 128-07-weak | 0.967 [0.963, 0.972] | 1.037 [1.020, 1.056] | 0.696 [0.683, 0.709] |
| 128-07-drift | 0.656 [0.599, 0.719] | 1.111 [0.964, 1.280] | 1.059 [0.881, 1.273] |
| 128-07-loss | 0.933 [0.926, 0.940] | 1.022 [1.016, 1.028] | 0.774 [0.757, 0.792] |
| 128-2-log | 0.993 [0.993, 0.994] | 0.881 [0.879, 0.884] | 0.460 [0.439, 0.483] |
| 128-2-poisson | 0.847 [0.840, 0.854] | 1.007 [1.003, 1.011] | 0.796 [0.783, 0.808] |
| 128-2-weak | 0.992 [0.988, 0.996] | 0.940 [0.923, 0.957] | 0.562 [0.551, 0.573] |
| 128-2-outage | 0.992 [0.991, 0.993] | 0.908 [0.902, 0.913] | 0.687 [0.671, 0.704] |
| 128-2-drift | 0.753 [0.683, 0.831] | 1.027 [0.946, 1.115] | 0.757 [0.649, 0.883] |
| 128-2-loss | 0.995 [0.993, 0.997] | 0.956 [0.952, 0.959] | 0.697 [0.682, 0.713] |
| 128-2-queue8 | 0.992 [0.991, 0.993] | 0.922 [0.915, 0.929] | 0.609 [0.588, 0.630] |
| 128-none-poisson | 0.892 [0.890, 0.894] | 1.020 [1.013, 1.026] | 0.798 [0.787, 0.810] |
| 128-none-weak | 0.974 [0.961, 0.986] | 0.916 [0.889, 0.944] | 0.543 [0.531, 0.556] |
| 128-none-drift | 0.697 [0.634, 0.766] | 0.945 [0.887, 1.008] | 0.654 [0.555, 0.771] |
| 128-none-loss | 0.993 [0.991, 0.994] | 0.954 [0.952, 0.957] | 0.691 [0.677, 0.706] |
| 64-1-dloss | 0.932 [0.920, 0.945] | 0.989 [0.986, 0.991] | 0.773 [0.743, 0.805] |
| 64-1-bloss | 0.975 [0.968, 0.983] | 0.984 [0.981, 0.986] | 0.809 [0.779, 0.840] |
| 64-1-bdloss | 0.855 [0.837, 0.873] | 1.003 [1.001, 1.006] | 0.786 [0.756, 0.817] |
| 64-1-cap5 | 0.964 [0.955, 0.974] | 0.988 [0.984, 0.991] | 0.799 [0.769, 0.830] |
| 64-1-thr15 | 0.981 [0.968, 0.994] | 1.013 [1.002, 1.024] | 0.790 [0.761, 0.821] |
| 64-1-thr3 | 0.603 [0.502, 0.724] | 1.126 [1.058, 1.199] | 0.770 [0.696, 0.853] |
| 64-1-fade5 | 0.953 [0.945, 0.960] | 1.021 [1.015, 1.027] | 0.969 [0.959, 0.980] |
| 128-1-dloss | 0.923 [0.913, 0.933] | 0.928 [0.925, 0.931] | 0.589 [0.570, 0.608] |
| 128-1-bloss | 0.955 [0.944, 0.966] | 0.936 [0.933, 0.940] | 0.629 [0.610, 0.649] |
| 128-1-bdloss | 0.851 [0.835, 0.866] | 0.956 [0.954, 0.959] | 0.608 [0.590, 0.626] |
| 128-1-cap5 | 0.942 [0.930, 0.953] | 0.942 [0.941, 0.944] | 0.621 [0.603, 0.640] |
| 128-1-thr15 | 0.951 [0.934, 0.968] | 0.952 [0.938, 0.966] | 0.607 [0.591, 0.624] |
| 128-1-thr3 | 0.323 [0.260, 0.401] | 1.239 [1.118, 1.373] | 0.578 [0.544, 0.615] |
| 128-1-fade5 | 0.938 [0.923, 0.953] | 0.971 [0.966, 0.976] | 0.919 [0.913, 0.925] |
| 64-2-dloss | 0.983 [0.979, 0.987] | 0.980 [0.976, 0.984] | 0.739 [0.709, 0.769] |
| 64-2-bloss | 1.000 [1.000, 1.001] | 0.980 [0.976, 0.984] | 0.788 [0.759, 0.819] |
| 64-2-bdloss | 0.965 [0.959, 0.970] | 0.992 [0.988, 0.996] | 0.749 [0.719, 0.779] |
| 64-2-cap5 | 0.992 [0.990, 0.994] | 0.980 [0.976, 0.984] | 0.770 [0.741, 0.801] |
| 64-2-thr15 | 1.009 [1.005, 1.013] | 1.000 [0.988, 1.014] | 0.742 [0.712, 0.773] |
| 64-2-thr3 | 0.823 [0.761, 0.889] | 1.042 [1.004, 1.082] | 0.710 [0.655, 0.771] |
| 64-2-fade5 | 1.009 [1.007, 1.011] | 0.993 [0.989, 0.997] | 0.937 [0.925, 0.948] |
| 128-none-dloss | 0.986 [0.981, 0.991] | 0.899 [0.894, 0.903] | 0.549 [0.530, 0.568] |
| 128-none-bloss | 0.996 [0.994, 0.998] | 0.920 [0.916, 0.924] | 0.607 [0.587, 0.628] |
| 128-none-bdloss | 0.934 [0.916, 0.951] | 0.912 [0.909, 0.915] | 0.561 [0.543, 0.580] |
| 128-none-cap5 | 0.993 [0.990, 0.996] | 0.913 [0.910, 0.917] | 0.585 [0.565, 0.605] |
| 128-none-thr15 | 0.996 [0.993, 1.000] | 0.902 [0.895, 0.908] | 0.544 [0.527, 0.562] |
| 128-none-thr3 | 0.722 [0.654, 0.798] | 1.040 [0.969, 1.117] | 0.418 [0.400, 0.436] |
| 128-none-fade5 | 0.943 [0.926, 0.961] | 0.879 [0.875, 0.882] | 0.785 [0.776, 0.794] |
| 64-1-jam5 | 0.829 [0.808, 0.850] | 1.043 [1.035, 1.051] | 0.815 [0.785, 0.846] |
| 128-1-jam5 | 0.797 [0.775, 0.819] | 1.028 [1.020, 1.036] | 0.653 [0.635, 0.672] |
| 64-1-all300 | 0.992 [0.991, 0.993] | 0.952 [0.950, 0.954] | 0.800 [0.789, 0.810] |
| 128-1-all300 | 0.988 [0.988, 0.989] | 0.876 [0.874, 0.878] | 0.546 [0.540, 0.551] |

## Where the repaired rule still loses

Ratios to the dense calendar on seeds 1 to 20 from the [exploration](#exploration-of-plan-7). The causes come from one traced run for each cell, with the rule before the repairs.

| Cells | Ratio | Cause |
|---|---|---|
| `128-05-all60`, `128-05-half60` | 1.63 and 1.18 | One Beacon in about 30 frames acknowledges at most 216 table slots |
| `64-05-all60`, `128-05` | 1.25, 1.08 | The same for the first. The second was not traced |
| `64-05-weak`, `16-07-weak`, `16-2-weak` | 1.07, 1.06, 1.06 | A loss is seen only at the next Beacon. The calendar repeats blindly |
| `64-05-loss`, `16-07-loss` | 1.06, 1.04 | The same. The calendar spends 9.5 against 4.1 s/h in the first |
| `64-05-drift`, `64-2-drift`, `16-2-drift`, `64-1-drift` | 1.16 [1.00, 1.34], 1.05, 1.13, 1.04. Only the interval of `16-2-drift` excludes 1 | One or two Clients that reach the Gateway only at SF10 |
| 16 Clients in the plane | 1.017 to 1.023 | A frame has free time, so repeats cost nothing |
| `128-1-all60`, `128-2-all60`, `128-none-all60`, thresholds 3 dB higher | 1.40, 1.52, 1.58, and 1.04 to 1.24 | Not examined |

## Firmware of the rule

Host tests and host bench, no board and no radio. The author of the firmware reports for `d705b9a`:

| Check | Result |
|---|---|
| Ages of the firmware over those of the model, 2 h, one or two seeds | 0.983 to 1.014 in `64-60`, `24-120` with loss, `64-120` without a limit and `8-60`. 1.063 and 1.079 in `128-60` at 1 %, a fault at the start (ERR-244). After the first hours within 1 % |
| 128 Clients at 60 s, 1 %, clocks ±100 ppm, 4,500 s | No overlap, no nonce twice, Gateway 31.8 s in its busiest hour, delivery 0.63 after 2,700 s |
| Search time on the host, worst of 400 random tables | 5.9 ms, the rule of wire v9 3.3 ms. NOT MEASURED on the ESP32-S3 |

A second reader found no fault that blocks the merge, and one limit. Clients without a Beacon meet in the same rescue slot. Packets sent and delivered in 1,900 s, no capture:

| Clients | Sample every 20 s | 60 s | 120 s | 300 s |
|---:|---:|---:|---:|---:|
| 1 | 36 / 36 | 31 / 31 | 16 / 16 | 7 / 7 |
| 2 | 72 / 0 | 63 / 9 | 32 / 30 | 14 / 12 |
| 4 | 144 / 0 | 126 / 0 | 65 / 9 | 29 / 25 |

A random choice before each rescue packet was tried: two Clients then deliver 20 of 28 with a sample every 20 s, but one Client sends 21 instead of 36, and four Clients with a sample every 300 s deliver 13 instead of 25. Not adopted, because the rule was frozen.
