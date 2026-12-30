# The Beacon tells how often and how likely to use the rescue slot

**The final numbers are in the [record of wire v11](iteration-095-wire-v11.md).** These runs give the Client a perfect clock.

Gate G2 of iteration 095, round 2, 29 December 2026. Evidence class MODEL, development seeds, no confirmation. Written and checked by one agent. The rule is [ADR-122](../../docs/en/DECISIONS.md#adr-122--the-beacon-tells-the-rule-of-the-rescue-slot).
[Rows](iteration-095-told-rescue-rows.csv.gz) (2,276 runs). `v10` is the rule of the firmware, `late` has `rescue=2` (ADR-121) and `told` has `rescue=3`. The search used seeds 734109104 to 734109107 and 1 to 3 with a scratch engine.
The rule was frozen before the runs below, on seeds 734109400 to 734109403 and 31 to 34. Without `rescue=3` the new engine gave the same files as the one of `51d7c40` in 28 of 28 pairs, apart from the time of the run.

## The 40 joint scenarios of plan 8

Geometric mean ratio of the age, 95 % bootstrap interval over the 20 profiles.

| Ratio | All | Length off | Length on | Headline (P11 to P20) |
|---|---:|---:|---:|---:|
| v10 / calendar | 1.702 [1.476, 1.962] | 1.543 | 1.878 | 1.553 [1.323, 1.809] |
| told / v10 | 0.646 [0.590, 0.715] | 0.673 | 0.619 | 0.690 [0.605, 0.791] |
| told / late | 0.897 [0.867, 0.931] | 0.900 | 0.893 | 0.922 [0.873, 0.974] |
| told / calendar | 1.099 [1.001, 1.216] | 1.039 | 1.164 | 1.071 [0.955, 1.213] |
| told / calendar with the same better clock | 1.170 [1.062, 1.299] | 1.111 | 1.232 | 1.161 [1.022, 1.340] |

The calendar with the better clock has the guard for 16 ppm, and its other settings are not tuned again. The schedule is older than the calendar in 22 of 40 scenarios (35 before).

The transmit limit of the Gateway separates the two groups. This split was made after a look at the results of the search, so plan 9 must state it before its first run.

| Limit of the Gateway | Profiles | v10 / calendar | told / calendar | The same better clock |
|---|---:|---:|---:|---:|
| 1.3 % and more | 9 | 1.347 [1.164, 1.573] | 0.926 [0.867, 0.987] | 0.989 [0.912, 1.077] |
| Under 1 % | 11 | 2.061 [1.775, 2.413] | 1.265 [1.118, 1.425] | 1.342 [1.178, 1.524] |

## What it costs the others: the 123 cells of plan 7

| Cells | told / v10 |
|---|---:|
| All 123 | 0.984 [0.971, 0.995] |
| The 21 cells of the plane (the stable mix) | 1.001 [1.000, 1.001], at most 1.002 (`128-07`) |
| Best | 0.701 `128-07-drift`, 0.713 `64-05-drift`, 0.808 `128-1-thr3` |
| Worst | 1.027 `128-none-weak`, 1.021 `64-1-outage`, 1.018 `128-1-all60` |

8 cells are more than 1 % older and 14 more than 1 % younger. No cell of the stable mix is among the older ones.

## What was tried and refused

Mean of the 40 scenarios against the calendar on seeds 104 and 105, where `late` gives 1.165. The last column is the worst of 14 stable and weak cells against v10.

| Variant | Ratio | Worst cell |
|---|---:|---:|
| Fewer polls of silent Clients: 0, 1, 3 for each table | 1.179, 1.185, 1.198 | 1.020 |
| Beacon with at most 15, 30, 60 bytes of content | 1.236, 1.215, 1.184 | 1.556, 1.365, 1.138 |
| Two leases of places in the reserved room for each Beacon | 1.133 to 1.288 | not run |
| Leases in time taken from the table | 1.72 to 10 | 50 |
| Places by ID in the table time, kept free by the Gateway while the owner may need them | 1.091 to 1.170 | 1.084 to 1.831 |
| Rescue slot in each frame for all networks, chance 1/8 | 1.078 | 1.100 |
| Rescue slot in each frame when 5, 10, 15, 25 % are silent, chance 1/8 | 1.134, 1.131, 1.135, 1.136 | 1.013 |
| The same at 10 %, chance for a load of 1, 1.5 with a second slot, 2, 3 | 1.133, 1.092, 1.086, 1.101 | 1.013 |
| A second rescue slot in each frame or every 2nd frame, load 3 | 1.098, 1.066 | 1.013 |

A calendar with one common setting reaches 1.037 there, but is 1.08 to 1.77 times as old as v10 in the 14 stable and weak cells, also at 0.7 %. A perfect choice between schedule and calendar for each scenario, judged on other seeds, gives 0.996. So a second mode was not built.

Idealized, a Client that knows its table slots for 4 h without the Beacon gives 0.953. No tested way to tell it these slots came near this value.

## Limits

- The clock error is zero in these runs and no run has a Gateway restart. The better clock after a correction by Beacons is NOT MEASURED.
- The three bits are counted in the length of the Beacon. A Client with an old value that sends in a frame without a rescue slot loses its packet and spoils the two reserved slots of that frame. The runs contain that.
- The share of 10 % and the load of 2 are on a flat part of the search, but they were chosen on these scenarios. Only plan 9 can confirm them.
