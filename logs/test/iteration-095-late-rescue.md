# A longer rescue for Clients without a Beacon

Gate G2 of iteration 095, 29 December 2026. Evidence class MODEL, development seeds, no confirmation. Written and checked by one agent. The rule is [ADR-121](../../docs/en/DECISIONS.md#adr-121--a-client-without-a-beacon-may-send-for-4-h).
[Rows](iteration-095-late-rescue-rows.csv.gz) (1,624 runs). `v10` is the present rule, `late` the same with `rescue=2`. The search used seeds 734109100 to 734109105 and 1 to 13 with a scratch engine.
The numbers below come from the engine of the repository on seeds that the search did not use, 734109300 to 734109303 and 21 to 24.

## The 40 joint scenarios of plan 8

Geometric mean ratio of the age, 95 % bootstrap interval over the 20 profiles.

| Ratio | All | Length off | Length on | Headline (P11 to P20) |
|---|---:|---:|---:|---:|
| v10 / calendar | 1.574 [1.410, 1.739] | 1.434 | 1.727 | 1.438 [1.266, 1.630] |
| late / v10 | 0.726 [0.695, 0.767] | 0.753 | 0.700 | 0.767 [0.724, 0.825] |
| late / calendar | 1.143 [1.064, 1.227] | 1.081 | 1.209 | 1.103 [1.014, 1.203] |
| late / calendar with the same better clock | 1.182 [1.099, 1.272] | 1.120 | 1.247 | 1.146 [1.039, 1.272] |

The new rule needs a clock error of at most 16 ppm after 2,400 s. The last row gives the calendar the guard for 16 ppm in place of 100 ppm, with its settings not tuned again. The data are 27 % younger than before, and still older than those of the calendar in 31 of 40 scenarios (38 before).

## What it costs the others: the 123 cells of plan 7

| Cells | late / v10 |
|---|---:|
| All 123 | 0.995 [0.989, 1.000] |
| The 21 cells of the plane (the stable mix) | 1.001 [1.000, 1.001], at most 1.004 (`128-05`) |
| Best | 0.833 `128-07-drift`, 0.865 `128-1-thr3`, 0.869 `64-1-drift` |
| Worst | 1.041 `128-none-thr3`, 1.029 `128-1-all60`, 1.017 `128-2-weak` and `128-none-weak` |

10 cells are more than 1 % older and 10 more than 1 % younger. No cell of the stable mix is among the older ones, as the scope asks.

## The search

Mean of the 40 scenarios against the calendar, two seeds. Only rows of one block have the same seeds.

| Variant | Ratio | Worst of 14 stable and weak cells |
|---|---:|---:|
| Present rule | 1.562 | 1.000 |
| Each weak Client at once, every 7th frame | 1.734 | 1.086 |
| The same in each frame | 1.383 | 1.054 |
| One owner for each place by registry ID, every 2nd frame, 2 h | 1.363 | 1.082 |
| Weak Clients found by the SF of their last slot, every 2nd frame, 2 h, with a chance | 1.249 | 1.046 |
| After 480 s without a Beacon as today, every 2nd frame, 2 h, with a chance | 1.251 | 1.028 |
| End after 2,400 s, 1 h, 2 h, 3 h, 4 h, every 2nd frame with a chance | 1.429, 1.372, 1.222, 1.176, 1.099 | 1.028 |
| Only the chance, every 7th frame, 2,400 s | 1.569 | 1.130 |
| Seeds 104 and 105: every 3rd frame, 4 h, chance 1/8, 1/4, 1/2, 1 | 1.165, 1.183, 1.236, 1.258 | 1.013 |
| Seeds 104 and 105: every 2nd frame, 4 h, chance 1/4 | 1.153 | 1.028 |

A chance that knows the reporting period, and an owner by ID, gave no more than the simple chance. Every 3rd frame was taken because it costs the others less.

## What is left

Idealized on top of the new rule, seeds 104 and 105 (1.165): no collisions in the rescue slots 1.042, a Beacon as easy to receive as a sync 1.076, table slots kept for 480 s 1.137. A Client cannot learn a place of its own without a new field in the Beacon, so the first two need a new wire version.

## Limits

- The clock error is zero in these runs, and no study has a Gateway restart. A Client that is out of reach at a restart sends at wrong times for up to 4 h, today 2,400 s.
- The clock of a board after a correction by Beacons is NOT MEASURED.
