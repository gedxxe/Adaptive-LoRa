# Where the loss against the tuned calendar comes from

31 December 2026. Evidence class `MODEL`, and `HOST_SM` for the return test. Development runs on used cells, no verdict rule. On air: NOT MEASURED. The runs were checked by their author only. The writer of this page made the ratios again from the rows.

**Answer.** Two modeled changes together reverse the mean loss. If every Client hears every Beacon, and the queue has the order of the calendar with at most nine sends for a record, the schedule has younger data than the calendar, 0.839 [0.811, 0.869] against 1.802 [1.703, 1.907] for the stock schedule. An ACK still removes a record in this arm. So the runs do not show how much of the loss comes from keeping records until an ACK alone, and they do not exclude a part of the planner. Single cells stay older.

**What this is not.** Most arms give a Client or the Gateway knowledge that no device has. They are no candidates for the firmware and change no verdict.

## Setup

20 joint cells of plan 9, seeds 904001 to 904012, eight records. Geometric mean of the paired age ratios, 95 % Student t interval over the seeds, not adjusted for the number of comparisons. The engine is that of `c5998a88` with [one patch](iteration-101-ladder/engine.patch), each change behind a switch that is off by default. With all switches off it gave the rows of the engine without the patch in 240 of 240 runs of the schedule (`stock` against `stock0`). The archive has no such control for the calendar. The stock ratio of plan 9, with other seeds, is 1.813.

"Loss gone" is 1 - ln(arm / calendar) / ln(1.802). The effects do not add up. "Share" is the share of delivered samples against the calendar, in points.

## The schedule with one change, eight records, 12 seeds

| Schedule with | Arm | Age / calendar | Loss gone | Worst cell | Share |
|---|---|---|---:|---|---:|
| nothing changed (stock) | `stock` | 1.802 [1.703, 1.907] | | 7.43 N15 | -13.5 |
| every Beacon heard | `hear` | 1.267 [1.217, 1.319] | 60 % | 3.00 N02 | +10.2 |
| open and rescue slots shared by an oracle (1) | `nocoll2` | 1.414 [1.350, 1.482] | 41 % | 4.44 N15 | -8.5 |
| the same slots, one winner in place of a collision | `nocoll` | 1.556 [1.481, 1.636] | 25 % | 5.97 N15 | -10.4 |
| queue order of the calendar, at most nine sends (2) | `queue9` | 1.532 [1.457, 1.610] | 28 % | 4.07 N15 | -6.9 |
| slots kept for 2 h after the last Beacon | `keep` | 1.560 [1.488, 1.636] | 24 % | 3.10 N05 | -4.7 |
| the same, and confirmed by the first Beacon | `keep_c` | 1.623 [1.542, 1.709] | 18 % | 3.27 N05 | -4.6 |
| no airtime limit for the Gateway | `free` | 1.607 [1.518, 1.701] | 19 % | 9.84 N15 | -8.6 |
| periods known | `rate` | 1.791 [1.693, 1.895] | 1 % | 7.44 N15 | -13.6 |
| time of each next record known | `times` | 1.812 [1.713, 1.916] | -1 % | 8.03 N15 | -13.0 |
| SF of the calendar | `link_cal` | 1.908 [1.811, 2.009] | -10 % | 7.66 N15 | -23.2 |

(1) The oracle also knows the present rescue rule and serves the Client that was silent longest. (2) An ACK still removes a record.

| Step by step | Arm | Age / calendar | Against the step before | Worst cell |
|---|---|---|---|---|
| Every Beacon heard | `hear` | 1.267 [1.217, 1.319] | 0.703 [0.678, 0.729] | 3.00 N02 |
| and queue order of the calendar | `hear_q9` | 0.839 [0.811, 0.869] | 0.663 [0.651, 0.674] | 1.39 N02 |
| and no airtime limit for the Gateway | `hear_q9_free` | 0.665 [0.639, 0.692] | 0.792 [0.775, 0.809] | 1.54 N05 |
| and true link, true record times, confirmed by the first Beacon | `all_now` | 0.679 [0.660, 0.698] | 1.021 [1.006, 1.038] | 1.72 N05 |
| Apart from these: slots kept, confirmed, queue order of the calendar | `keep_c_q9` | 1.248 [1.204, 1.294] | | 2.42 N09 |

The last row takes 62 % of the loss away.

**Newest sample only**, each against the calendar with the same queue: stock 1.466 [1.382, 1.554], slots kept 1.155 [1.115, 1.196], kept and confirmed 1.153 [1.108, 1.200], every Beacon heard 0.762 [0.736, 0.788]. With this queue, slots that outlive a missed Beacon take 62 % of the loss away, against 24 % with eight records.

## The calendar with a handicap, 12 seeds

| Calendar | Arm | Age / calendar | Worst cell | Share |
|---|---|---|---|---:|
| keeps a record until an ACK (for no airtime, with a heard sync), queue order of the schedule | `cal_ack` | 1.213 [1.186, 1.241] | 2.10 N06 | +1.8 |
| no slot after a missed sync until the next one | `cal_lose` | 2.138 [2.052, 2.227] | 7.26 N05 | -17.4 |
| SF10 for all Clients, no use of the links | `cal_sf10` | 1.046 [1.034, 1.058] | 1.61 N01 | -3.6 |
| equal turns, no use of the periods | `cal_equal` | 1.018 [1.012, 1.024] | 1.09 N15 | -3.5 |
| all four | `cal_all` | 3.821 [3.583, 4.075] | 18.2 N05 | -24.8 |

## First new record after a Gateway restart

`HOST_SM`, the firmware of the [refused candidate of iteration 099](iteration-099-candidate.md), 24 Clients, limit 1 %, seeds 904001 to 904012, restart only. The time runs from the restart to the first new record of a Client, as the mean over the Clients. The ratio is the paired geometric mean against the first row.

| Turns of the queue after a held sample, Beacon | Mean | Ratio | First Beacon | Beacons in the next 1,800 s |
|---|---:|---|---:|---:|
| 4, SF9 (rule of stock) | 1,090 s | 1 | 299 s | 18.7 |
| 1, SF9 | 927 s | 0.848 [0.788, 0.912] | 299 s | 18.6 |
| 4, SF10 | 1,486 s | 1.363 [1.295, 1.435] | 367 s | 9.7 |
| 1, SF10 (candidate) | 1,356 s | 1.246 [1.186, 1.309] | 367 s | 9.7 |
| 1, SF10 received 2.5 dB better | 748 s | 0.687 [0.648, 0.728] | 367 s | 9.2 |

The change of the queue shortens the return. The Beacon at SF10 comes 68 s later at the start and then about half as often, while this test gives SF10 no better reception. With an assumed gain of 2.5 dB the candidate is faster than the old rule. This does not overturn the refusal: its limit was fixed with that test, and the gain assumes that every loss follows the SNR curve.

## Files and how to repeat

[`rows.csv.gz`](iteration-101-ladder/rows.csv.gz) has 7,285 runs, [`arms.py`](iteration-101-ladder/arms.py) the switches of each arm. From the root of the repository, with Python only:

```sh
python logs/test/iteration-101-ladder/ratios.py logs/test/iteration-101-ladder/rows.csv.gz
python logs/test/iteration-101-ladder/ratios.py return logs/test/iteration-101-ladder
```

New rows need the patch on the sources of `c5998a88`, in a checkout of its own, and the engine built as in the [engine guide](../../tools/experiments/engine/README.md):

```sh
git worktree add ../ladder c5998a88
git -C ../ladder apply "$PWD/logs/test/iteration-101-ladder/engine.patch"
python logs/test/iteration-101-ladder/run.py ENGINE ROWS.csv joint 904001-904012 stock cal hear
```

After the runs, local paths and locks were removed from the scripts. The changed `run.py`, with an engine built anew from the patch, gave 12 of 12 archived rows without a difference (N01 and N15, seed 904001, six arms).

**Partial rows.** All arms in the tables have 12 seeds in all 20 cells. These have fewer, and no result is taken from them:

| Seeds | Arms |
|---|---|
| 904001 to 904004 | `confirm`, `n_confirm` |
| 904001 and 904002 | `link_now`, `keep_c_held1`, `held1`, `sf10`, `queue9na`, `keep_c_q9_link`, `keep_c_q9_link_rate`, `keep_c_q9_link_rate_free` |
| 904001, and 904002 in five cells only | `n_nocoll2` |
| 904001 | `n_sf10`, `n_free`, `n_link_cal` |

[`faulty-cal-ack.csv.gz`](iteration-101-ladder/faulty-cal-ack.csv.gz) holds 480 rows of `cal_ack` and `cal_all` from a first form of the switch that was wrong: an old record could block the queue. They are kept as a record of the error and used nowhere.

The five files `ret-*.txt` are the output of the return test. The name gives the turns of the queue, the SF of the Beacon and the gain in dB. The source of the candidate is not in this repository, so these runs cannot be repeated from here.

## Not shown

- "Every Beacon heard" also helps Clients that are out of range, which no real design can do.
- N05 stays 1.5 times as old as with the calendar even without a Gateway limit. Not traced.
- The stable cells were not run. The reserved open slots and the time of the Beacon in a frame were not removed, and no calendar with a longer time between syncs was run.
