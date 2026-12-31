# Iteration 097: what the move of the rescue grid costs (ERR-292)

30 December 2026. `HOST_SM`: the complete firmware on each simulated board. On-air behavior is NOT MEASURED. No code came out of this comparison.

**Question.** A restarted Gateway moves its grid when it hears an old rescue packet, also in the span of its first Beacon ([ADR-124](../../docs/en/DECISIONS.md#adr-124---place-the-new-session-on-the-old-rescue-grid)). A Client that heard only the first Beacon stays on the grid before that move. Is a narrower move better, if all Clients count and not only the blind ones?

**Rules.** P: the present rule. N: no move. H: a move only before the first Beacon. E: after the first Beacon a move only if the old packet would lie on a Beacon.

**Result.** P stays. A repair had to meet two limits that were fixed before the runs: for blind Clients the upper end of the added wait at most 10 s, for the others a wait wholly below 0. H and E miss both, E the first one by 0.5 s. N is worse. Without a move all Clients wait 25.5 s [0.7, 57.2] longer for their next record. The part of the move after the first Beacon hardly changes the total.

**Size of ERR-292.** In the 747 restarts with poor downlinks no packet left its slot. With 0 of 747 the upper bound is about 0.4 % of the restarts (95 %, if they count as independent). In 38 forced cases the stranded Client sent about six packets outside its slot, and its next record came about 590 s later than without a move.

## Runs

- A network runs for 3,600 s. Then the Gateway restarts up to six times, each time from the same state for all rules, and 2,400 s are watched (1,500 s in the forced cases). All rules share the draws of the Beacon loss.
- Clients: 2, 9, 32 and 128 with a sample each 60, 60, 120 and 300 s. Queue of eight in flash, clocks within 20 ppm, no loss of DATA. Two packets that overlap are both lost.
- Cells: `L0` to `L90`, each Client loses that share of the Beacons in percent. `W`, a quarter of the Clients loses 95 %. `O`, outages of 1,200 s in the mean. Poor downlinks are `L90`, `W` and `O`.
- Forced cells `F11`, `F21`, `F41`: 1, 2 or 4 blind Clients and one that hears the first Beacon and then nothing for 1,200 s. They give the cost of one event and did not decide.
- Blind: no Beacon in the 480 s before the restart. Stranded: heard the first Beacon and none in the next 480 s.
- Two changes of the plan came after trial rows and before the rows that decide: the main runs have no transmit limit, because at 1 % the first Beacon comes about 297 s after the restart and the wait finds the grid itself, and the forced cells were added. The limits did not change.

Rows: [restarts](iteration-097-grid-move-restarts.csv.gz) and [Clients](iteration-097-grid-move-clients.csv.gz), seeds 895701 to 895716. A rule without a row had no move to change in that restart, so it is the same run as P.

## Limits of this evidence

128 Clients have three seeds and 27 restarts. A move after the first Beacon came in 55 of 747 restarts, so means over all Clients can hardly separate P, H and E. The intervals are bootstraps over the seeds. Two of them differ in the first digits from the author's own summary, because the seeds are drawn in another order. The comparison was checked by its author, and its tables were computed again from the rows. The changed bench itself is not in the repository.

## Reproduction

```sh
python -m tools.grid_move_record --check
```

<!-- queue-judgement-start -->
### Restarts

| Restarts | Number | Seeds | Clients | Moved after the first Beacon, P / E | Stranded after such a move | Packets outside the slot, P |
|---|---:|---:|---:|---|---:|---:|
| Poor downlinks, no limit | 747 | 16 | 11232 | 55 / 19 | 4 | 0 |
| 0, 30 and 60 % loss, no limit | 57 | 2 | 1158 | 0 / 0 | 0 | 0 |
| Poor downlinks, limit of 1 % | 72 | 4 | 1200 | 2 / 0 | 0 | 0 |
| Forced, no limit | 208 | 16 | 2240 | 38 / 12 | 38 | 240 |

### Poor downlinks without a limit, the four rules

| | P | N - P | H - P | E - P |
|---|---:|---|---|---|
| Next record, all Clients, s | 504.4 | +25.5 [0.7, 57.2] | +1.2 [-1.0, 3.5] | +0.5 [-1.6, 2.7] |
| Blind at the restart, s | 1077.6 | +40.4 [4.1, 85.7] | +3.3 [-1.8, 10.9] | +2.9 [-1.9, 10.5] |
| Not blind, s | 427.7 | +22.6 [-0.1, 51.8] | +0.8 [-1.3, 3.1] | +0.1 [-1.9, 2.4] |
| Worst tenth, blind, s | 2283.2 | +15.8 [-0.7, 39.7] | +11.7 [-0.4, 35.6] | +11.7 [-0.4, 35.6] |
| Worst tenth, not blind, s | 1678.5 | +26.9 [7.5, 49.0] | +9.3 [-0.8, 21.1] | +8.9 [-1.1, 21.0] |
| Beacons met by old packets, %, then points | 0.49 | +1.93 [0.53, 3.71] | +0.13 [0.03, 0.29] | +0.00 [-0.00, 0.00] |

### Poor downlinks at a limit of 1 %

| | P | N - P | H - P | E - P |
|---|---:|---|---|---|
| Next record, all Clients, s | 1025.9 | +42.8 [4.8, 108.3] | -1.2 [-2.9, 0.0] | -1.2 [-2.9, 0.0] |
| Blind at the restart, s | 1449.4 | +62.9 [13.6, 112.1] | +0.0 [0.0, 0.0] | +0.0 [0.0, 0.0] |
| Not blind, s | 799.8 | +36.4 [-4.0, 110.4] | -1.7 [-3.9, 0.0] | -1.7 [-3.9, 0.0] |
| Worst tenth, blind, s | 2400.0 | +0.0 [0.0, 0.0] | +0.0 [0.0, 0.0] | +0.0 [0.0, 0.0] |
| Worst tenth, not blind, s | 2300.0 | +30.8 [-10.9, 94.0] | +0.0 [0.0, 0.0] | +0.0 [0.0, 0.0] |
| Beacons met by old packets, %, then points | 0.16 | +5.64 [0.00, 15.22] | -0.00 [-0.00, 0.00] | -0.00 [-0.00, 0.00] |

### Forced restarts whose grid moved after the first Beacon

| Rule | Next record of the stranded Client, s | Packets outside, each | Beacons met by them | DATA met by them |
|---|---:|---:|---:|---:|
| P | 1123 | 6.3 | 23 of 3755 | 33 |
| N | 536 | 0.0 | 0 of 3762 | 0 |
<!-- queue-judgement-end -->

## Correction, 2026-12-31

The text above is unchanged. "N is worse" and "Without a move all Clients wait 25.5 s [0.7, 57.2] longer" rest on a percentile bootstrap over 16 seeds, and the statement depends on this method. With a t interval over the same 16 paired differences the added wait is 25.5 s [-8.7, 59.7], and for the blind Clients 40.4 s [-8.5, 89.4], so it is not shown that N is worse ([ERR-304](../../docs/en/ERROR_LOG.md)). The decision to keep P does not need it: a repair had to meet the two limits, and no rule met them.
