# Wire v11 against pure ALOHA with equal collision rules

31 December 2026. Evidence class `MODEL`. Development runs on used networks, no verdict rule. On air: NOT MEASURED. Checked by their author only.

**Answer.** The [result of iteration 101](iteration-101-basic-networks.md#pure-aloha-in-the-joint-networks) stays with equal collision rules: in the 20 joint networks of plan 9, v11 has 1.89 to 1.96 times the age of pure ALOHA tuned for each network. Against ALOHA with one common setting the ratio is 1.765 [1.702, 1.830]. No fault was found in the ALOHA model that explains the result.

## Setup

Eight records as in plan 9, except in the last row of the table. Seeds 902001 to 902012, paired. Ratio of the ages, geometric mean over the networks, 95 % Student t interval over the seeds, not adjusted for the number of comparisons. The engine is that of `c5998a88` with [one patch](iteration-102-aloha/engine.patch), each change behind a switch that is off by default. The patch also holds the switches of the [ladder](iteration-101-ladder.md). New are `x_capture`, the lead in dB with which a packet survives in an open, reserved or rescue slot of the schedule, and `x_audit`, the most airtime of one Client in an hour of ALOHA.

ALOHA without capture has a lead of 100,000 dB, so every overlap is lost. It was tuned again under that rule. The common setting has the lowest mean over the 20 networks on seeds 902101 to 902108.

## Result

| v11 / ALOHA | ALOHA with 6 dB capture | ALOHA without capture, tuned again |
|---|---|---|
| v11 as it is | 1.972 [1.901, 2.046] | 1.886 [1.816, 1.959] |
| v11 with 6 dB capture in shared slots | 1.962 [1.893, 2.033] | 1.877 [1.812, 1.945] |
| v11 as it is, one common ALOHA setting | 1.765 [1.702, 1.830] | 1.695 [1.623, 1.769] |
| v11 with the newest sample only | 1.569 [1.489, 1.652] | 1.500 [1.428, 1.577] |

- By network, the ratio in the first field of the table goes from 0.994 (N16) to 5.74 (N20).
- Without capture the age of ALOHA is 1.045 [1.031, 1.060] times as high. For v11 no effect of capture is shown, 0.995 [0.985, 1.005].
- The common setting is 10, 30, 2, 5, 1 with capture and 10, 30, 2, 20, 1 without (SF, greatest delay in s, sends, gap in s, newest first). With capture its age is 1.117 [1.103, 1.132] times that of the tuned settings.

| Arm | Delivered | Client airtime |
|---|---:|---:|
| v11 | 45.7 % | 8.9 s/h |
| v11, newest sample only | 50.3 % | 7.2 s/h |
| ALOHA, tuned | 34.4 % | 16.8 s/h |
| ALOHA, common setting | 32.0 % | 19.3 s/h |

## Rules that are not equal

| Point | Difference | Favors |
|---|---|---|
| Queue | 13 of the 20 tuned settings have no queue, a new sample replaces the old one. v11 keeps eight records until an ACK | ALOHA in age, v11 in delivery |
| Capture | A stronger ALOHA packet also wins in the middle of a weaker one, and is compared with each other packet alone | ALOHA |
| Gateway | No dead time after a reception in ALOHA, v11 has one | ALOHA |
| Tuning | One setting for each network against one rule for all | ALOHA |
| Repeats | Two sends of ALOHA in the same 15 s share the draws of fading and decoding | v11 |
| SF | One SF for all Clients in ALOHA, one for each Client in v11 | v11 |

The airtime limit is the same. The busiest hour of an ALOHA Client used at most 91 % of it, in 20 runs and in 2 runs with 24 resets a day. ALOHA has no ACK, so a Client does not learn of a loss.

## What goes with the result

- Share of Clients with weak links (0, 25, 50, 75, 100 %): v11 / ALOHA is 1.13, 1.91, 1.84, 2.04 and 3.67. The rank correlation is 0.75, with the number of Clients 0.12 and with the airtime limit 0.07.
- On the seeds of the ladder, 904001 to 904012, v11 / ALOHA is 1.945 [1.860, 2.035], with every Beacon heard 1.368 [1.330, 1.407], and with the queue of the calendar as well 0.906 [0.880, 0.933]. No device has that knowledge.
- In the 123 networks of plan 7 v11 has the lower mean age in 121.

## Checks

- v11 repeats the archived ages of iteration 101 in 20 of 20 networks (seed 902003), ALOHA in 20 of 20 (seed 902001). The new tuning with capture found the 20 settings of iteration 101.
- The archived `run.py`, with an engine built anew from the patch, gave 18 of 18 archived rows without a difference (N01 and N15, seed 902001, nine arms). The archived tuning rows give both settings files again without an engine run.

## Files and how to repeat

The headline table, from the root of the repository, with Python only:

```sh
python logs/test/iteration-102-aloha/ratios.py
```

`ratios.py all` prints the other ratios, shares and correlations. It also reads the rows of the ladder and of iterations 093 and 101. The [folder](iteration-102-aloha/) has 2,400 runs in `rows.csv.gz`, the tuning runs, the chosen settings, the scripts and the patch. The output of the airtime audit was not kept.

New rows need the patch in a checkout of its own, and the engine built as in the [engine guide](../../tools/experiments/engine/README.md):

```sh
git worktree add ../aloha c5998a88
git -C ../aloha apply "$PWD/logs/test/iteration-102-aloha/engine.patch"
mkdir ../aloha-rows
cp logs/test/iteration-102-aloha/settings-*.json ../aloha-rows/
python logs/test/iteration-102-aloha/run.py ENGINE ../aloha-rows run
```

## Not shown

- The link with weak Clients is a correlation over 20 used networks. Which combination of disturbances is enough was not separated.
- Capture in the middle of a packet and the missing dead time of the Gateway were not removed alone. The runs without capture bound the first.
- The common setting was chosen on the same 20 networks with other seeds, so it is no test on new networks. The intervals cover the seeds, not the choice of networks.
