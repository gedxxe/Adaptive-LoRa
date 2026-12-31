# Iteration 099: the last change of the rule was refused

2026-12-31. Wire v11, schedule revision 8. Plan 9 had shown data 1.813 [1.742, 1.886] times as old as with the tuned calendar in 20 unseen joint cells. This record holds the attempts to lower that loss. All were refused, and the rule of wire v11 is frozen.

Evidence: `MODEL` for the ages, `HOST_SM` for the return test. On air: NOT MEASURED. All cells are used data of plans 8 and 9, and all seeds are development seeds from 903001 on. The limits stood in writing before the first run of the candidate. The judgement seeds 898001 to 898024 were not used.

## The candidate

Two parts together, against stock wire v11 in pairs:

- **Queue 1:1** (ADR-130). After a held sample the stored records get one turn, not four.
- **Beacon SF for each network** (ADR-129). SF9 or SF10, set at installation from the SNR of the first 24 h: SF10 if `p9 + 0.006 rest < 0.995`. `p9` is the mean chance that a heard Client decodes SF9, and `rest` the frames between two Beacons that the airtime limit of the Gateway asks for.

| Cells | Age, candidate / stock | Worst cell | Delivered share, points |
|---|---|---|---|
| 20 joint, plan 9 | 0.752 [0.736, 0.769] | 0.998 | +2.68 |
| 40 joint, plan 8 | 0.820 [0.800, 0.841] | 0.982 | +1.85 |
| 21 stable, eight records | 0.948 [0.932, 0.963] | 1.005 | +0.11 |
| 21 stable, newest only | 1.000 [0.999, 1.001] | 1.006 | +0.03 |
| 10 with 0 or 25 % weak Clients | 0.881 [0.847, 0.917] | 0.998 | +0.29 |
| 13 with 1 to 16 Clients | 0.815 [0.806, 0.824] | 1.003 | +0.73 |

Seeds 903002 to 903012. Seed 903001 made the choice of the SF. The interval covers the seeds, not the choice of the networks. Against the tuned calendar the candidate still had data 1.369 [1.313, 1.428] times as old in the 20 joint cells, stock 1.821 [1.741, 1.904]. In the 20 cells the queue part alone gave 0.917 [0.902, 0.931], over its limit of 0.90, and the Beacon part alone 0.843 [0.826, 0.862].

## Why it was refused

The last limit was a test of the complete firmware on the host: 24 Clients that hear 30 % of the Beacons, a Gateway limit of 1 %, 48 pairs (seeds 903001 to 903048). After a fault every Client has to return, and the upper end of the mean time to the first new record may be at most 1.15 times that of stock.

| Fault | Stock | Candidate | Ratio | Limit 1.15 |
|---|---|---|---|---|
| 10 min without a Beacon | 374 s | 335 s | 0.894 [0.816, 0.980] | met |
| Restart of the Gateway | 1,065 s | 1,399 s | 1.313 [1.266, 1.362] | **missed** |

Every Client returned in all runs. After a restart the candidate was slower in 47 of 48 pairs. [Rows](iteration-099-return.csv)

The test holds the share of heard Beacons at 30 % for both SFs, so it gives SF10 no credit for its better reception. The limit was fixed with this test and was not changed after the result. The two parts did not run alone in this test, so the share of each in the delay is unknown.

## Other attempts

| Attempt | Result, 20 joint cells of plan 9 | Refused because |
|---|---|---|
| Turns by ID, longer waits and free reserved slots against collisions | 1.016 [0.972, 1.062] of stock, 3 seeds | no gain |
| A second rescue slot in each frame while many Clients are silent | 0.938 [0.861, 1.022] of stock, 3 seeds | delivered share -1.36 points [-2.03, -0.68], allowed -0.5 |
| Beacon SF that the Gateway changes by itself | 0.867 [0.846, 0.889] of stock, 12 seeds | missed four other limits |
| The planner beside a fixed grid for all Clients | 0.877 [0.854, 0.901] of stock, 1.486 [1.408, 1.568] of the calendar with one setting, 6 seeds | older than the calendar here, and 1.079 [1.031, 1.129] of stock in stable cells |
| The calendar with ACKs | 0.691 [0.645, 0.741] of stock, 1.171 [1.128, 1.215] of the calendar with one setting, 6 seeds | the same, 1.081 [1.013, 1.153] of stock in stable cells |

One winner in each used open and rescue slot would give 0.867 [0.766, 0.982] of stock. That is a bound, because somebody would have to know all contenders.

## What stays

- The rule of wire v11: Beacon at SF9, four turns for the stored records after a held sample.
- Three repairs that change no rule: ERR-298, ERR-301 and ERR-302. The engine gave the same deterministic columns as `main` in 125 cells at each of two seeds, 902001 and 903002.
- `ADAPTIVE_LORA_HELD_TURNS` and the engine option `held_turns` repeat the queue part. The code of the other attempts is not in this repository.

## Correction, 2026-12-31

The text above is unchanged. It leaves out two things.

- **What is archived.** Rows exist for the return test only ([rows](iteration-099-return.csv)). The ages of the candidate (0.752, 0.820, 0.948 and the others of that table), its comparison with the calendar and the table "Other attempts" have no rows in this repository and cannot be computed again from it.
- **Mean time to the first ACK.** The page reports the time to the first new record. The rows also hold the time to the first ACK, and there the candidate was slower after both faults, over the same 48 pairs: 1.335 [1.232, 1.447] times that of stock after 10 min without a Beacon, and 1.543 [1.464, 1.625] after a restart of the Gateway. The limit of 1.15 was set for the first new record only.

## Second correction, 2026-12-31

- **Rows.** The first correction says that the ages of the candidate cannot be computed again. This held until the mean age of each run was archived the same day in [iteration-099-candidate-model.csv](iteration-099-candidate-model.csv). The six rows of the first table, the comparison with the tuned calendar (1.369 and 1.821) and the two parts alone (0.917 and 0.843) come out of these rows as given above. The table "Other attempts" still has no rows. The [log index](../README.md) says which engine made them and which runs the engine of this repository can repeat.
- **Seeds of 0.917.** The page names seeds 903002 to 903012. The ratio of the queue part alone, 0.917 [0.902, 0.931], also includes seed 903001, so it has 12 seeds. With the 11 named seeds it is 0.913 [0.899, 0.928]. Both miss the limit of 0.90, and the decision stays.
