# Iteration 097: a queue that filled empties again (ERR-291)

30 December 2026. `HOST_SM` for the cure, `MODEL` for the rest. On-air behavior is NOT MEASURED. Plan 9 has not run.

"Drain" is the planner rule of [ADR-128](../../docs/en/DECISIONS.md#adr-128---let-a-filled-queue-empty). "096" is the same firmware without it. The limits were fixed before the runs and stand in [STATE](../../docs/agents/STATE.md#scope-of-iteration-097) together with the story of the seeds.

**What the rows carry.** The queue empties again. In the 40 joint cells the interval of the mean age holds 1, so this record claims nothing about younger or older data there. Some subsets in the table lie wholly on one side of 1. No test of a subset was planned.

- [Judged rows](iteration-097-drain-judged.csv.gz), 6,720 runs: 40 joint cells, 24 paired seeds (897001 to 897024), seven arms, one run each. Engine of `d98f9ac`. An arm is wire, held sample, queue depth, drain. For example `v11:1:8:0` is wire v11 with the held sample, eight records and the rule of 096.
- [Cure](iteration-097-drain-cure.csv), 160 runs of the complete firmware, one Client, a limit of 1 %. The Client loses its Beacons from 3,600 to 4,200 s, and in half of the runs its DATA too (`data_lost_too`). `least_1` to `least_6` are the fewest stored records in each 10 min of one hour, read every 15 s, from 30 min (SF7) or 60 min (SF9) after the outage on. A run is cured if all six are at most 1.
- [Development cells](iteration-097-drain-development.csv.gz), 1,248 runs. `stable`: the 21 stable cells of plan 7. `four-clients`: 4 Clients, a limit of 1 %, 20 % of the Beacons lost, the cell is the period in seconds. `larger`: a limit of 1 %, 10 % of Beacons and DATA lost, the cell is Clients x period.

The files omit the names of the input files. Three columns of the development runs that no table uses are left out.

## Limits of the repair

| Limit | Result |
|---|---|
| Cure: one record or none in each 10 min | Met in 80 of 80 runs. The rule of 096 meets it in 25 of 80 |
| Joint cells, age: upper end at most 1.01, no cell wholly above 1.03 | Met, 0.994 [0.985, 1.001], no such cell |
| Joint cells, best half: upper end at most 1.02 | Met, 1.003 |
| Joint cells, share delivered: lower end at least 0.98 | Met, 1.001 |
| Joint cells, newest sample only: mean within 1 % | Met, all rows are identical |
| Development cells: none above 1.03, stable mean at most 1.00 | Met, worst 1.022, stable means 0.989 and 0.987 |

As an improvement of the age the rule was refused before: on development seeds the joint mean was 0.998 (limit 0.98) and four Clients gave 0.970 (limit 0.95).

## Time of the search

On the host, the same input for both rules, the least of 5 calls, 4 h, 3 seeds, 10 % loss of Beacons and DATA, other jobs running. The rows are not saved.

| Clients, period | Median without / with drain, us | Longest without / with drain, us |
|---|---|---|
| 128, 30 s | 299 / 513 | 680 / 1,462 |
| 128, 45 s | 302 / 563 | 602 / 1,351 |
| 128, 60 s | 271 / 536 | 583 / 1,245 |
| 64, 30 to 60 s | 85 to 117 / 87 to 125 | 221 to 263 / 307 to 406 |

The firmware has 400 ms. The time on a board is NOT MEASURED.

## Reproduction

This recomputes the tables below from the saved rows and compares them with this page.

```sh
python -m tools.drain_record --check
```

The judged table uses the method of the [queue record of iteration 096](iteration-096-default-queue.md#reproduction). In the development table a cell is the geometric mean of 8 paired seeds.

<!-- queue-judgement-start -->
### Cure

| Case | Seeds | Rule of 096 | With drain |
|---|---|---:|---:|
| 30 s, SF7 | 895101 to 895110 | 18 of 20 | 20 of 20 |
| 30 s, SF7 | 895401 to 895410 | 7 of 20 | 20 of 20 |
| 60 s, SF9 | 895101 to 895110 | 0 of 20 | 20 of 20 |
| 60 s, SF9 | 895401 to 895410 | 0 of 20 | 20 of 20 |

### Development cells, age with drain against the rule of 096

| Cells | Seeds | Mean | Worst |
|---|---|---:|---|
| 21 stable cells | 895201 to 895208 | 0.989 | 1.000 (128-5) |
| 21 stable cells | 895501 to 895508 | 0.987 | 1.004 (128-05) |
| 4 Clients, 5 to 60 s | 895201 to 895208 | 0.972 | 1.022 (40) |
| 4 Clients, 5 to 60 s | 895501 to 895508 | 0.965 | 1.019 (20) |
| 16 to 128 Clients, 30 to 60 s | 895201 to 895208 | 0.936 | 1.004 (16x45) |
| 16 to 128 Clients, 30 to 60 s | 895501 to 895508 | 0.944 | 1.011 (16x60) |

### Judged run

| Arm / reference | Metric | All cells | Below 1 % | At least 1 % | Extreme cell (paired 95 % interval) | Cells with age interval above 1.03 |
|---|---|---:|---:|---:|---|---:|
| `v11:1:8:1` / `v11:1:8:0` | Mean age | 0.994 [0.985, 1.001] | 0.986 [0.974, 0.995] | 1.003 [0.995, 1.012] | P10-L1 1.033 [0.984, 1.085] | 0 |
| `v11:1:8:1` / `v11:1:8:0` | Best half age | 1.001 [0.999, 1.003] | 1.001 [0.998, 1.003] | 1.001 [1.000, 1.003] | P14-L0 1.016 [0.989, 1.043] | N/A |
| `v11:1:8:1` / `v11:1:8:0` | Worst tenth age | 0.991 [0.982, 1.001] | 0.980 [0.967, 0.992] | 1.005 [0.995, 1.015] | P10-L1 1.059 [0.987, 1.135] | N/A |
| `v11:1:8:1` / `v11:1:8:0` | Share delivered | 1.007 [1.001, 1.015] | 1.013 [1.002, 1.026] | 0.999 [0.998, 1.000] | P14-L0 0.984 [0.964, 1.005] | N/A |
| `v11:0:0:1` / `v11:0:0:0` | Mean age | 1.000 [1.000, 1.000] | 1.000 [1.000, 1.000] | 1.000 [1.000, 1.000] | P01-L0 1.000 [1.000, 1.000] | 0 |
| `v11:0:0:1` / `v11:0:0:0` | Best half age | 1.000 [1.000, 1.000] | 1.000 [1.000, 1.000] | 1.000 [1.000, 1.000] | P01-L0 1.000 [1.000, 1.000] | N/A |
| `v11:0:0:1` / `v11:0:0:0` | Worst tenth age | 1.000 [1.000, 1.000] | 1.000 [1.000, 1.000] | 1.000 [1.000, 1.000] | P01-L0 1.000 [1.000, 1.000] | N/A |
| `v11:0:0:1` / `v11:0:0:0` | Share delivered | 1.000 [1.000, 1.000] | 1.000 [1.000, 1.000] | 1.000 [1.000, 1.000] | P01-L0 1.000 [1.000, 1.000] | N/A |
| `v11:1:8:1` / `v10:1:8:1` | Mean age | 0.638 [0.593, 0.693] | 0.611 [0.561, 0.669] | 0.672 [0.597, 0.765] | P18-L0 1.018 [1.010, 1.026] | 0 |
| `v11:1:8:1` / `v10:1:8:1` | Best half age | 0.962 [0.913, 1.006] | 0.929 [0.851, 1.003] | 1.003 [0.992, 1.014] | P12-L0 1.176 [1.108, 1.249] | N/A |
| `v11:1:8:1` / `v10:1:8:1` | Worst tenth age | 0.581 [0.539, 0.634] | 0.533 [0.497, 0.572] | 0.646 [0.580, 0.739] | P18-L0 1.035 [1.017, 1.054] | N/A |
| `v11:1:8:1` / `v10:1:8:1` | Share delivered | 1.012 [0.998, 1.027] | 1.021 [0.997, 1.045] | 1.001 [0.994, 1.008] | P20-L0 0.947 [0.933, 0.960] | N/A |
| `v11:1:8:1` / `v10:0:8:0` | Mean age | 0.394 [0.355, 0.443] | 0.409 [0.387, 0.433] | 0.377 [0.309, 0.477] | P18-L0 0.954 [0.905, 1.006] | 0 |
| `v11:1:8:1` / `v10:0:8:0` | Best half age | 1.054 [0.959, 1.164] | 0.991 [0.877, 1.123] | 1.136 [1.018, 1.309] | P11-L0 1.785 [1.751, 1.820] | N/A |
| `v11:1:8:1` / `v10:0:8:0` | Worst tenth age | 0.313 [0.261, 0.373] | 0.305 [0.260, 0.358] | 0.322 [0.233, 0.447] | P18-L0 0.898 [0.798, 1.011] | N/A |
| `v11:1:8:1` / `v10:0:8:0` | Share delivered | 1.059 [1.035, 1.085] | 1.090 [1.056, 1.125] | 1.021 [1.010, 1.035] | P17-L0 1.000 [0.998, 1.002] | N/A |
<!-- queue-judgement-end -->
