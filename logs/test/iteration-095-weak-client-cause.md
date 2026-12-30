# Development runs after plan 9: weak Clients and a calendar with one setting

30 December 2026. Evidence class `MODEL`, development runs only. On air: NOT MEASURED.

**Answer.** The SF9 Beacon and rescue-slot collisions contribute to the older data of weak Clients with wire v11. The runs counted open-slot collisions as another possible contributor. Their share is unknown. Neither of the two changes below brings N15, N05 or N18 near the calendar. The tuning for each network explains little of the calendar's lead: a [calendar with one setting for all 20 networks](#one-calendar-setting-for-all-networks) did nearly as well.

**Correction, 2026-12-31.** The summary in the [Plan 9 record](iteration-095-plan-9.md) groups open and rescue collisions together. The intervention here isolates rescue collisions only.

**What this is not.** The cells are used cells of [plan 9](iteration-095-plan-9.md), chosen after its result, and the seeds 902001 to 902012 are development seeds, used in all parts of this page. So this explains a known loss and confirms nothing. The changes are switches of the model and no candidates for the firmware. The verdict of plan 9 does not depend on them. The runs were checked by their author. The writer of this page made the numbers again from the rows.

## Setup

24 h with 4 h of warm-up, eight records, wire v11 of `90630206`, and the calendar with the setting that plan 9 chose for the cell. N15, N05 and N11-W100 have only weak Clients, N18 has 50 %. "Weak" means that the link starts in the SF10 band.

| Arm in the rows | Change against stock v11 |
|---|---|
| `sf10_reception` | The Beacon is received as at SF10 but takes the airtime of SF9. Not possible in reality, it shows the effect of reception alone |
| `sf10` | The Beacon goes at SF10 with its true airtime, and the planner knows it |
| `rescue_no_collision` | If several Clients send in one rescue slot, one of them is received. All pay their airtime |

## Results

Geometric mean over 12 paired seeds with 95 % intervals (Student t), not adjusted for the number of comparisons. Below 1 the data are younger than in the reference.

| Cell | Arm | Age against stock v11 | Age against the calendar | Share delivered |
|---|---|---|---|---|
| N15 | stock v11 | 1 | 7.452 [6.963, 7.976] | 0.211 [0.196, 0.226] |
| N15 | `sf10_reception` | 0.514 [0.474, 0.558] | 3.833 [3.519, 4.175] | 0.456 [0.413, 0.499] |
| N15 | `sf10` | 0.540 [0.500, 0.584] | 4.026 [3.665, 4.422] | 0.447 [0.415, 0.478] |
| N15 | `rescue_no_collision` | 0.914 [0.889, 0.939] | 6.811 [6.384, 7.266] | 0.220 [0.204, 0.236] |
| N05 | stock v11 | 1 | 5.390 [4.592, 6.327] | 0.122 [0.115, 0.130] |
| N05 | `sf10_reception` | 0.810 [0.784, 0.837] | 4.365 [3.651, 5.219] | 0.280 [0.267, 0.294] |
| N05 | `sf10` | 0.678 [0.661, 0.694] | 3.652 [3.102, 4.299] | 0.280 [0.265, 0.294] |
| N05 | `rescue_no_collision` | 0.686 [0.660, 0.712] | 3.697 [3.107, 4.398] | 0.160 [0.153, 0.167] |
| N18 | stock v11 | 1 | 2.346 [1.943, 2.832] | 0.669 [0.641, 0.696] |
| N18 | `sf10_reception` | 0.879 [0.787, 0.981] | 2.061 [1.593, 2.668] | 0.738 [0.716, 0.760] |
| N18 | `sf10` | 0.883 [0.811, 0.961] | 2.070 [1.661, 2.581] | 0.646 [0.626, 0.666] |
| N18 | `rescue_no_collision` | 1.016 [0.949, 1.089] | 2.384 [2.023, 2.810] | 0.677 [0.649, 0.705] |
| N11-W100 | stock v11 | 1 | 1.094 [0.985, 1.214] | 0.476 [0.417, 0.535] |
| N11-W100 | `sf10_reception` | 0.864 [0.810, 0.921] | 0.945 [0.861, 1.038] | 0.532 [0.470, 0.594] |
| N11-W100 | `sf10` | 0.867 [0.823, 0.913] | 0.949 [0.875, 1.028] | 0.494 [0.437, 0.550] |
| N11-W100 | `rescue_no_collision` | 0.984 [0.937, 1.033] | 1.076 [0.992, 1.167] | 0.481 [0.422, 0.540] |

Counts of stock v11 in the 20 h that count, mean per Client:

| Cell | Beacons sent | Heard | Table slots | With a heard Beacon | Sends in the table | Sends in open slots | Of them collided | Sends in rescue slots | Of them collided |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| N15 | 1,992 | 599 | 431 | 142 | 134 | 234 | 218 | 43 | 15 |
| N05 | 717 | 132 | 338 | 85 | 75 | 90 | 21 | 149 | 94 |
| N18 | 1,050 | 585 | 637 | 401 | 388 | 215 | 103 | 58 | 18 |
| N11-W100 | 817 | 346 | 498 | 300 | 288 | 63 | 7 | 81 | 23 |

In N15 a Client hears 30 % of the Beacons and gets two thirds of its table slots without knowing it. It sends more often in the open slots, in spans whose Beacon it heard but that have no later slot for it, and 93 % of these packets collide. In N05 the rescue slot takes that part, and 63 % collide there.

**The price of a Beacon at SF10.** In ten cells with 0 to 25 % weak Clients the age is 1.032 [0.975, 1.094] times that of stock v11, with single cells from 0.556 (N17) to 1.985 (N02). So it is no cure for all networks.

## One calendar setting for all networks

The 26 different settings that plan 9 chose with eight records ran in all 20 joint cells on seeds 902001 to 902006. The one with the lowest mean log age was taken for all cells: 8 repeats, 2 SF steps, weights 0.5 and 0.5, hold 7,200 s, a sync every 30 s, 32 µs of guard for each second of hold, and a table that knows the airtime limit. Then it ran on seeds 902007 to 902012, beside the setting tuned for each cell and stock v11. Geometric means, six paired seeds, Student t:

| Cells | Common setting against the tuned one | Common setting against v11 | v11 against the common setting |
|---|---|---|---|
| All 20 | 1.028 [1.009, 1.048] | 0.554 [0.491, 0.626] | 1.805 [1.598, 2.038] |
| Ten below 1 % | 1.045 [1.031, 1.058] | 0.516 [0.460, 0.579] | 1.937 [1.726, 2.173] |
| Ten from 1 % on | 1.012 [0.982, 1.043] | 0.595 [0.521, 0.679] | 1.682 [1.472, 1.921] |

So the tuning for each network is not the main reason for the lead of the calendar. In single cells it matters: the common setting is 1.226 times as old as the tuned one in N01 and 1.251 times in N11, and v11 has younger data than the common setting in these two.
Every Client still has a slot that needs no recent Beacon, blind repeats, a known initial link and period, and no promise to keep a sent record. Which of these gives the lead was not separated.
The common setting was selected on the same 20 networks on which it was judged, only with other seeds. How it does in further networks is not known. Only eight records were run.

## A calendar with a wrong link estimate

The calendar chooses its SF from the first link level, which it knows exactly in the study. Here each Client got one random error in that level, normal with a standard deviation of 2 dB. Only the choice of the SF saw it, not the channel. The settings stayed the same. Same 20 cells and seeds 902007 to 902012, eight records:

| Cells | Common setting, wrong against right | Tuned setting, wrong against right | Common setting, wrong, against v11 |
|---|---|---|---|
| All 20 | 1.003 [0.980, 1.026] | 1.040 [1.020, 1.061] | 0.556 [0.500, 0.618] |
| Ten below 1 % | 1.018 [0.998, 1.038] | 1.055 [1.032, 1.078] | 0.525 [0.473, 0.583] |
| Ten from 1 % on | 0.988 [0.959, 1.019] | 1.026 [1.004, 1.048] | 0.588 [0.525, 0.658] |

So an error of this size does not explain the lead of the calendar. It costs the tuned calendar 4 % in the mean and up to 1.411 [1.150, 1.731] in N05. The common setting takes two more SF steps, and no change of its mean is shown. In single cells it is worse too, 1.126 in N02 and 1.105 in N01. Larger errors, an error in the same direction for all Clients and a calendar without any link estimate were not run.

## What is not shown

- The collisions in the open slots are counted and were not removed, so their share of the loss is unknown. Only the rescue slot had such a run.
- The effects overlap and must not be added.
- The age also depends on the calendar's long hold and its blind repeats, which these runs do not separate.

## Files

Wrong link estimate: [rows](iteration-095-calendar-wrong-links.csv), 240 runs. The engine of plan 9 has one change in `environment.h`: a calendar compares `snr + 2.0 * Stream(seed, 991001, client).normal()` with the thresholds instead of `snr`. The runs without the error are those of the common setting.

Common setting: [rows](iteration-095-common-calendar.csv), 360 runs, and the [selection](iteration-095-common-calendar-selection.csv.gz), 3,120 runs, both with the unchanged engine of plan 9.

Weak Clients: [rows](iteration-095-weak-client-cause.csv), 480 runs with age, share delivered and the counts. [Patch](iteration-095-weak-client-cause.patch) for `90630206`: `X99_MODE` is `a` for `sf10_reception`, `b` for `sf10`, `d` for `rescue_no_collision` and `0` for stock. It also has switches whose results are not used here. Without a switch it gave the metrics of the unchanged engine on seed 902001 in each cell that was compared.
