# Iteration 098: the drain rule without the short step (refused)

30 December 2026. `HOST_SM` for the outage, `MODEL` for the ages. On-air behavior is NOT MEASURED. No code of this form is merged.

**Question.** The drain rule of [ADR-128](../../docs/en/DECISIONS.md#adr-128---let-a-filled-queue-empty) shortens the step of a Client in tables with repeats or a list. That takes frames from the Clients with the longer report period ([ERR-293](../../docs/en/ERROR_LOG.md#err-293---neighbours-pay-for-the-drain-in-mixed-networks)). Does the rule still empty the queue without that one line? The limits were fixed before the first run and stand in [STATE](../../docs/agents/STATE.md#scope-of-iteration-098).

**Rules.** `off`: no drain. `097`: the merged rule. `step`: the merged rule without the short step. Each check ran once on seeds that nobody had used.

**Result.** Refused. The loss of the neighbours is gone, but in a network the queues do not empty. With 16 Clients at 30 s and SF7 there are 0.914 more records per Client at the end than with the rule of 097, and the limit is 0.5. The rule of 097 stays and is frozen for plan 9. ERR-293 stays open.

| Limit | Result |
|---|---|
| Outage, one Client: 40 of 40 runs | Met, 40 of 40 |
| Outage, 16 Clients, 30 s at SF7: at most 0.5 records more than 097 | **Missed, +0.914** |
| Outage, 16 Clients, 60 s at SF9: the same | Met, +0.344 |
| Mixed networks: no cell wholly above 1.03, mean at most 1.00 | Met, worst 1.006, mean 0.997 |
| Stable cells, 4 Clients, 16 to 128 Clients: no cell wholly above 1.03, no mean above 1.05, stable mean at most 1.00 | Met, worst 1.014, stable mean 0.994 |
| Joint cells | Not run. The judge seeds 899001 to 899024 were not used |

**How sure is the miss?** The interval of +0.914 is [-0.765, 2.593], because the depth of a queue swings with the span and the limit reads it at one instant. A count without that swing points the same way: Clients that stay above one record through at least one full window of 10 min. At SF7 that is 30 of 128 without the short step, 0 with the rule of 097 and 19 with no drain at all. At SF9 it is 38, 2 and 85. Why the refused form is no better than no drain at SF7 is not known.

**Why one Client did not show it.** With one Client all 894 tables of the refused form had single entries, where the short step plays no part. With 16 Clients at SF7 most tables have repeats or a list. There the slots keep the report period, 8.3 to 9.4 slots per Client in 32 frames. The rule of 097 gives 10.6 to 11.0. So the check of one Client could not fail for this form.

**What this shows about the rule of 097.** Its cure was tested with one Client only before. In a network of 16 Clients it also works: 0 of 128 Clients stay above one record through a full window at 30 s and SF7, and 2 of 128 at 60 s and SF9.

## Runs

- [Outage](iteration-098-step-cure.csv), 128 runs of the complete firmware at a limit of 1 %. From 3,600 to 4,200 s the Clients get no Beacon, and with `data_lost_too` the Gateway gets no DATA. All 16-Client runs lose both. `least_1` to `least_6` are the fewest stored records of the worst Client in each 10 min of one hour, read every 15 s, from 30 min (SF7) or 60 min (SF9) after the outage on. `start` and `end` are the stored records per Client at both ends of that hour. `stuck` counts the Clients that stay above one record in at least one of the six windows. The other columns count tables, slots and frames summed over the Clients that waited, by the kind of table.
- [Ages](iteration-098-step-age.csv.gz), 2,752 runs of the study engine. `mixed` is the mean age of the Clients with the longer report period in the eight mixed networks of [iteration 097](iteration-097-drain.md#the-neighbours-pay-in-some-networks), 48 h. The other groups are the development cells of that page, as the mean over all Clients.

The meaning of the outage and of the end of the window was written down before the fresh seeds and after four development seeds of the network had been seen (895411 to 895414, +0.72 and +0.31). Not tested: SF8 and SF10, mixed SF or lost packets in the network with the outage, a reset of the Gateway as the outage, a firmware build of the refused form, a board. The runs were made by the author of the form. Its tables were computed again from the rows by the author of this page.

## Reproduction

```sh
python -m tools.step_record --check
```

Ages are geometric means over the seeds with 95 % intervals (Student t).

<!-- queue-judgement-start -->
### Outage, one Client

| One Client | Drain off | Without the short step |
|---|---:|---:|
| 30 s, SF7 | 12 of 20 | 20 of 20 |
| 60 s, SF9 | 0 of 20 | 20 of 20 |

### Outage, 16 Clients

| 16 Clients | Rule | Stored records per Client at the end | Without the short step against 097 | Clients above one record through a full window |
|---|---|---:|---|---:|
| 30 s, SF7 | off | 2.664 |  | 19 of 128 |
| 30 s, SF7 | 097 | 2.297 |  | 0 of 128 |
| 30 s, SF7 | step | 3.211 | +0.914 [-0.765, 2.593] | 30 of 128 |
| 60 s, SF9 | off | 2.094 |  | 85 of 128 |
| 60 s, SF9 | 097 | 0.992 |  | 2 of 128 |
| 60 s, SF9 | step | 1.336 | +0.344 [0.067, 0.620] | 38 of 128 |

### Tables while a queue waited

| Clients | Case | Rule | Tables with single entries, slots per Client in 32 frames | Tables with repeated entries, slots per Client in 32 frames | Tables with a list, slots per Client in 32 frames | Tables with turns, slots per Client in 32 frames |
|---:|---|---|---:|---:|---:|---:|
| 1 | 30 s, SF7 | off | 810, 8.0 | 0 | 0 | 0 |
| 1 | 30 s, SF7 | step | 209, 10.2 | 0 | 0 | 0 |
| 1 | 60 s, SF9 | off | 2046, 4.0 | 0 | 0 | 0 |
| 1 | 60 s, SF9 | step | 685, 4.5 | 0 | 0 | 0 |
| 16 | 30 s, SF7 | off | 219, 7.8 | 25, 9.3 | 143, 9.0 | 0 |
| 16 | 30 s, SF7 | 097 | 29, 10.7 | 4, 11.0 | 56, 10.6 | 0 |
| 16 | 30 s, SF7 | step | 66, 3.7 | 256, 8.3 | 65, 9.4 | 0 |
| 16 | 60 s, SF9 | off | 345, 3.8 | 2, 3.8 | 377, 4.3 | 8, 6.3 |
| 16 | 60 s, SF9 | 097 | 132, 4.5 | 2, 4.5 | 317, 4.5 | 1, 5.8 |
| 16 | 60 s, SF9 | step | 161, 3.2 | 8, 4.2 | 566, 4.4 | 2, 6.4 |

### Age against the drain off

| Group | Seeds | Mean | Worst cell |
|---|---|---:|---|
| 8 mixed networks, longer report period | 899101 to 899116 | 0.997 | 1.006 [0.995, 1.016] (96 at 60/300) |
| 21 stable cells | 899301 to 899332 | 0.994 | 1.000 [1.000, 1.000] (128-5) |
| 4 Clients, 5 to 60 s | 899301 to 899332 | 0.974 | 1.004 [0.992, 1.016] (20) |
| 16 to 128 Clients, 30 to 60 s | 899301 to 899332 | 0.999 | 1.014 [0.982, 1.048] (16x60) |

### Age, each cell

| Group | Cell | Age, step against off |
|---|---|---|
| mixed | 48 at 30/300 | 0.998 [0.994, 1.002] |
| mixed | 64 at 30/300 | 0.996 [0.991, 1.002] |
| mixed | 64 at 30/300, a quarter fast | 0.997 [0.994, 1.001] |
| mixed | 64 at 45/300 | 0.992 [0.985, 0.999] |
| mixed | 80 at 30/300 | 0.986 [0.959, 1.015] |
| mixed | 96 at 60/300 | 1.006 [0.995, 1.016] |
| mixed | 96 at 60/300, one SF | 1.001 [0.998, 1.004] |
| mixed | 128 at 60/300 | 0.998 [0.990, 1.007] |
| stable | 16-05 | 0.952 [0.938, 0.966] |
| stable | 16-07 | 0.987 [0.982, 0.992] |
| stable | 16-1 | 0.992 [0.983, 1.000] |
| stable | 16-10 | 1.000 [1.000, 1.000] |
| stable | 16-2 | 1.000 [1.000, 1.000] |
| stable | 16-5 | 1.000 [1.000, 1.000] |
| stable | 16-none | 1.000 [1.000, 1.000] |
| stable | 64-05 | 0.967 [0.959, 0.976] |
| stable | 64-07 | 0.989 [0.983, 0.994] |
| stable | 64-1 | 0.990 [0.987, 0.994] |
| stable | 64-10 | 1.000 [1.000, 1.000] |
| stable | 64-2 | 0.999 [0.998, 1.000] |
| stable | 64-5 | 1.000 [1.000, 1.000] |
| stable | 64-none | 1.000 [1.000, 1.000] |
| stable | 128-05 | 0.997 [0.991, 1.002] |
| stable | 128-07 | 0.993 [0.989, 0.998] |
| stable | 128-1 | 1.000 [0.997, 1.002] |
| stable | 128-10 | 1.000 [1.000, 1.000] |
| stable | 128-2 | 1.000 [0.999, 1.001] |
| stable | 128-5 | 1.000 [1.000, 1.000] |
| stable | 128-none | 1.000 [1.000, 1.000] |
| four-clients | 5 | 1.000 [1.000, 1.000] |
| four-clients | 10 | 1.000 [1.000, 1.000] |
| four-clients | 20 | 1.004 [0.992, 1.016] |
| four-clients | 30 | 0.848 [0.821, 0.876] |
| four-clients | 40 | 1.001 [0.989, 1.013] |
| four-clients | 60 | 1.002 [0.998, 1.006] |
| larger | 16x30 | 0.986 [0.973, 0.998] |
| larger | 16x45 | 0.988 [0.973, 1.004] |
| larger | 16x60 | 1.014 [0.982, 1.048] |
| larger | 32x30 | 1.000 [0.993, 1.007] |
| larger | 32x45 | 0.995 [0.987, 1.004] |
| larger | 32x60 | 1.001 [0.989, 1.013] |
| larger | 64x30 | 1.001 [0.997, 1.004] |
| larger | 64x45 | 0.995 [0.988, 1.003] |
| larger | 64x60 | 1.002 [0.993, 1.011] |
| larger | 128x30 | 1.001 [0.997, 1.004] |
| larger | 128x45 | 1.000 [1.000, 1.000] |
| larger | 128x60 | 1.000 [1.000, 1.000] |
<!-- queue-judgement-end -->
