# The rule of wire v11 as the firmware can run it

Gate G2 and G4 of iteration 095, 29 December 2026. Evidence class MODEL, development seeds, no confirmation. Written and checked by one agent. The rule is [ADR-121](../../docs/en/DECISIONS.md#adr-121--a-client-without-a-beacon-may-send-for-4-h) with [ADR-122](../../docs/en/DECISIONS.md#adr-122--the-beacon-tells-the-rule-of-the-rescue-slot).
[Rows](iteration-095-wire-v11-rows.csv.gz) (2,276 runs). These numbers replace those of the [first runs](iteration-095-told-rescue.md) (0.646 against v10), which gave the Client a perfect clock and the rule of a Beacon that it had not heard.

What changed in the engine, to match the firmware:

- A Client sends after 2,400 s only for the time that its own measurement of the clock allows, 4 h at most ([rule](../../docs/en/SCHEDULED_LINK.md#measured-clock)).
- A Client uses the rule of the last Beacon that it heard, also of its first one. A packet at SF9 in a rescue frame spoils that slot.
- The engine takes the rule from the source file of the firmware (`RescueRule`), not from a copy.

Seeds 734109400 to 734109403 and 31 to 34, the same as for the first runs. Without `rescue=3` the engine gave the same files as the one of `51d7c40` in 28 of 28 pairs, apart from the time of the run.

## The 40 joint scenarios of plan 8

Geometric mean ratio of the age, 95 % bootstrap interval over the 20 profiles.

| Ratio | All | Length off | Length on | Headline (P11 to P20) |
|---|---:|---:|---:|---:|
| v10 / calendar | 1.702 [1.476, 1.962] | 1.543 | 1.878 | 1.553 [1.323, 1.809] |
| v11 / v10 | 0.661 [0.608, 0.728] | 0.680 | 0.643 | 0.684 [0.603, 0.778] |
| v11 / ADR-121 | 0.918 [0.888, 0.948] | 0.909 | 0.927 | 0.914 [0.867, 0.960] |
| v11 / calendar | 1.125 [1.015, 1.254] | 1.048 | 1.208 | 1.062 [0.948, 1.197] |
| v11 / calendar with a clock of 16 ppm | 1.198 [1.080, 1.341] | 1.121 | 1.279 | 1.151 [1.010, 1.326] |

The runs of ADR-121 have a perfect clock, those of v11 the measured one. The schedule is older than the calendar in 23 of 40 scenarios (35 with v10), and older than v10 in one profile, `P18`, by 1.3 %.

| Limit of the Gateway | Profiles | v11 / calendar | Calendar with 16 ppm |
|---|---:|---:|---:|
| 1.3 % and more | 9 | 0.922 [0.859, 0.988] | 0.985 [0.902, 1.077] |
| Under 1 % | 11 | 1.325 [1.182, 1.495] | 1.405 [1.241, 1.590] |

This split was made after a look at earlier results. Plan 9 has to state it before its first run.

## What it costs the others: the 123 cells of plan 7

| Cells | v11 / v10 |
|---|---:|
| All 123 | 0.984 [0.970, 0.995] |
| The 21 cells of the plane (the stable mix) | 1.000 [1.000, 1.001], at most 1.002 (`128-07`) |
| Best | 0.626 `16-07-drift`, 0.692 `128-07-drift`, 0.778 `64-05-drift` |
| Worst | 1.027 `128-none-weak`, 1.021 `64-1-outage`, 1.018 `128-1-all60` |

8 cells are more than 1 % older and 13 more than 1 % younger. No cell of the stable mix is among the older ones.

## Limits

- The clocks of the model have no error. The runs count only how long a Client may send after its measurement, not a wrong measurement. The host tests of the firmware have clocks that differ by up to 100 ppm.
- No run has a restart of the Gateway. The change of a crystal of 7 ppm in 4 h is a budget, NOT MEASURED.
- The rule was chosen on these scenarios. Only plan 9, written by an agent that did not write the rule, can confirm it.
