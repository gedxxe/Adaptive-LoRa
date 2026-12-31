# What the choice of the span length is worth

31 December 2026. Evidence class `MODEL`. Development runs on used networks, no verdict rule. On air: NOT MEASURED. Read by a second agent, which recomputed the table and read the patch, without an engine run.

**Answer.** The adaptive length has younger data than any single fixed length of the five tested: 0.885 [0.867, 0.903] against the best one in the joint networks with eight records. A rule that estimates the length from the airtime limit, the shortest span with an affordable nominal full table, comes near parity with v11 without a look at the sampling times: 0.983 [0.962, 1.004] with eight records, 0.960 [0.947, 0.973] with the newest sample only, 1.001 [1.000, 1.001] in the basic networks. Against a fixed length chosen for each network no gain is shown, and with the newest sample only v11 is older, 1.038 [1.021, 1.056].

## Arms

The arms were written down in commit `21f5f891` before the first run, and none was changed. Their descriptions were corrected after the second reading: `demand` is no test of the length alone, `air_full` is not free of the past, and during a pause only the rescue slot is received.

All arms have the PHY, queue, feedback, open and rescue slots, spacing, SF rule and placement of slots of wire v11. In all arms but `demand` only the number of frames in a span is chosen in another way.

| Arm | Length of the span | The length uses the airtime limit | The length uses the sampling times |
|---|---|---|---|
| `v11` | the rule of the firmware: the first complete table up to 8 frames, else the best score | yes | yes |
| `f2`, `f4`, `f8`, `f16`, `f32` | 2, 4, 8, 16 or 32 frames | no, but the contents do | no |
| `air_min` | the shortest span for which the limit allows a Beacon with room for one entry | yes | no |
| `air_full` | the shortest span for which the limit allows a Beacon with a nominal full table: entries for all slots that the span can hold, at most 64 and at most one for each Client | yes | not directly |
| `demand` | the rule of `v11`, but the planner sees no airtime cost of the Gateway, also not for the size and the contents of the table | no | yes |

- "Shortest" is within 2 to 32 frames, and 32 if the limit allows none.
- In every arm the Beacon obeys the limit. If the limit does not allow the next Beacon at the end of a span, the Beacon waits until it does, as in the firmware. In that pause the Gateway receives only in the rescue slot, and DATA in the other open slots is lost. With a fixed length the planner takes either a table small enough for that rhythm or a larger one with such a pause, whichever has the higher score. This helps the fixed arms.
- The planner of v11 uses the mean rate of the airtime limit and not the present credit, in the firmware as well. So a choice by score with a fixed mean rate is `v11` itself and no arm of its own.
- `air_full` and `air_min` read no sampling time and no period, but the size of the last feedback, and `air_full` the shortest SF of DATA at present. Both depend on what happened before, also on the demand. The count of slots leaves out the time of the Beacon and of the reserved slots.
- `demand` plans each table with the full packet, so other slots can fit and the form of the table can change. The score then divides by the length without the wait. The arm shows what planning without the airtime cost does, and not the value of the length alone.
- The contents of the table use the sampling times in all arms.

Networks: the 20 joint networks of plan 9 with eight records and with the newest sample only, and the 14 basic networks of plan 7 with 64 and 128 Clients at the limits 0.5, 0.7, 1, 2, 5 and 10 % and without a limit. All arms run in all of them.

Seeds: 902001 to 902012 for the results. The best fixed length is chosen on seeds 902101 to 902108 by the lowest mean of the log age, for each of the three groups of networks: one length for all networks, and one for each network. The second knows the network and is a strong opponent.

Metric: ratio of the mean age, geometric mean over the networks, 95 % Student t interval over the paired seeds, not adjusted for the number of comparisons.

## Result

Age of v11 / age of the arm. Below 1 the length rule of v11 has the younger data.

| Arm | Joint, eight records | Joint, newest only | Basic, 64 and 128 Clients |
|---|---|---|---|
| `f2` | 0.607 [0.575, 0.642] | 0.737 [0.705, 0.771] | 0.645 [0.628, 0.663] |
| `f4` | 0.745 [0.720, 0.772] | 0.860 [0.835, 0.886] | 0.708 [0.684, 0.733] |
| `f8` | 0.847 [0.829, 0.865] | 0.908 [0.889, 0.927] | 0.859 [0.847, 0.872] |
| `f16` | 0.885 [0.867, 0.903] | 0.903 [0.885, 0.922] | 0.935 [0.930, 0.941] |
| `f32` | 0.822 [0.808, 0.837] | 0.776 [0.754, 0.799] | 0.987 [0.986, 0.989] |
| best one length for all networks | 0.885 [0.867, 0.903], `f16` | 0.908 [0.889, 0.927], `f8` | 0.987 [0.986, 0.989], `f32` |
| best length for each network, strong opponent | 0.993 [0.975, 1.012] | 1.038 [1.021, 1.056] | 1.002 [1.001, 1.002] |
| `air_min` | 0.936 [0.920, 0.953] | 0.961 [0.949, 0.974] | 0.942 [0.934, 0.950] |
| `air_full` | 0.983 [0.962, 1.004] | 0.960 [0.947, 0.973] | 1.001 [1.000, 1.001] |
| `demand` | 0.646 [0.619, 0.675] | 0.768 [0.740, 0.798] | 0.673 [0.656, 0.691] |

- v11 is younger than `air_full` in 12, 14 and 6 of the 20, 20 and 14 networks. The ratio goes from 0.73 (N17, newest only) to 1.11 (N05, newest only).
- Worst networks for v11 against a fixed length: N15, 1.156 against `f8` with eight records and 1.470 against `f16` with the newest only.
- Delivered in the joint networks with eight records: v11 45.7 %, `air_full` 46.0 %, `f16` 41.6 %. Airtime of the Gateway: 36.8, 35.5 and 26.6 s/h.
- In the basic networks the best fixed length follows the limit: 32 frames at 0.5 and 0.7 %, 16 at 1 %, 8 at 2 %, 4 above, for 64 and for 128 Clients.

## Checks

- With the switches off, v11 gave the ages of the engine before this change in 480 of 480 runs of the joint networks.
- An engine built anew from the patch gave 486 of 486 archived rows without a difference (seed 902007, all arms and networks).

## Files and how to repeat

The tables, from the root of the repository, with Python only. `all` adds each network:

```sh
python logs/test/iteration-102-span/ratios.py
python logs/test/iteration-102-span/ratios.py all
```

The [folder](iteration-102-span/) has 5,832 runs in `rows.csv.gz`, 2,160 in `tuning.csv.gz`, the scripts and [one patch](iteration-102-span/engine.patch) of the engine against `c5998a88`. The switch of this test is `x_span`. The fixed lengths use the options `v9_frames_min` and `v9_frames_max`, which the engine already had. New rows, with the engine built as in the [engine guide](../../tools/experiments/engine/README.md):

```sh
git worktree add ../span c5998a88
git -C ../span apply "$PWD/logs/test/iteration-102-span/engine.patch"
python logs/test/iteration-102-span/run.py ENGINE ROWS.csv 902001-902012 all
python logs/test/iteration-102-span/run.py ENGINE TUNING.csv 902101-902108 fixed
```

## Not shown

- The use of the sampling times for the contents of the table was not removed. Another [test](iteration-102-announced.md) does that.
- Only five fixed lengths were tried. Another length, or one length for each airtime limit, can be a stronger opponent.
- The arms do not split the gain over the fixed lengths into a part of the airtime limit and a part of the sampling times.
- `demand` fills each Beacon and then pauses. A rule that knows the demand and shortens its Beacon could do better.
- In every arm the choice between a small table and a larger one with a pause, and between single entries, repeats and a list, stays with the score.
- The longer SF is allowed in every span of more than two frames, and the wait bound counts Beacons, so both change with the length.
- The networks were used before. The overload and disturbance variations of plan 7 and the 16 Client networks were not run. The intervals cover the seeds, not the choice of networks.
