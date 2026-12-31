# The loss against the calendar persists with four faults repaired and one repaired in part

31 December 2026. Evidence class `MODEL`, development seeds, no verdict rule. On air: NOT MEASURED. Checked by its author only. The rule of wire v11 is frozen, so nothing of this is in the firmware.

**Answer.** The joint loss persisted with four repairs and one partial repair (ERR-299): the data are then 1.013 [0.998, 1.028] times as old as with stock v11 in the 20 joint cells, and still 1.826 times as old as with the calendar. The eight further suspects are weaknesses of the design, not code that breaks its rule, and none of the 20 simple changes gave a clear gain. So these runs found no cheap repair, and they do not show that the loss is a price every design must pay: the calendar reaches the lower age with other means (known links and periods, slots that need no recent Beacon, blind repeats).

`MODEL`, development, seeds 904001 to 904012, eight records. Geometric mean, 95 % t interval over seeds, not adjusted for the number of comparisons. On air: NOT MEASURED. Checked by its author only.
Known number: stock / calendar 1.802 [1.703, 1.907] (1.82 in [the study of iteration 095](iteration-095-weak-client-cause.md)). Switches off: 122 of 122 rows equal to stock.

## Repairs, 12 seeds (share: points of delivered records against stock)

| Repair | Joint, / stock | Worst cell | Share | Joint, / calendar | Stable, / stock | Worst | Class |
|---|---|---|---|---|---|---|---|
| none (stock) | 1 | | | 1.802 [1.703, 1.907] | 1 | | |
| ERR-293 | 1.002 [0.987, 1.017] | N18 1.076 | -0.21 | 1.805 [1.717, 1.897] | 1.005 [1.003, 1.007] | 1.037 | price near full load |
| ERR-295 | 1.005 [0.991, 1.020] | N18 1.051 | -0.01 | 1.812 [1.722, 1.906] | 1.000 [0.999, 1.001] | 1.004 | fault |
| ERR-299, partial | 1.000 [0.988, 1.011] | N18 1.074 | +0.03 | 1.801 [1.700, 1.909] | 1.000 [0.999, 1.002] | 1.010 | fault |
| ERR-300 | 1.003 [0.989, 1.019] | N18 1.080 | +0.09 | 1.808 [1.707, 1.916] | 1.001 [1.000, 1.002] | 1.006 | fault |
| ERR-307 | 1.000, rows equal | | 0 | 1.802 | 1.000, rows equal | | fault, never reached here |
| four repairs and one partial repair | 1.013 [0.998, 1.028] | N01 1.076 | -0.32 | 1.826 [1.731, 1.926] | 1.007 [1.005, 1.009] | 1.045 | |

Stable cells, stock / calendar: 1.061 [1.035, 1.087], with the four repairs and the partial one 1.068 [1.042, 1.096]. That calendar has its plan 7 setting, which was tuned for the newest sample only, not for eight records.
For each fault except ERR-293, a test sequence shows the fault without its switch and passes with it (`fault_switches_test.cpp`, run by `test_experiment_engine.py`). Example ERR-299: rate x period 5.82 after 20 missed samples, 1.00 with the switch.

**Correction, 31 December 2026.** The switch `fix_err299` is not a full repair. It passes the one sequence of its test, but with 80 % of the DATA lost, a queue of eight records and a period of 6.7 frames it learns a worse rate than stock: the mean of rate x period is 2.12 against 1.71, and 1 is right (`MODEL`, found by the author of the switch after these runs, the rows are not in this folder). So the row of ERR-299 and the row of all switches together stand for this form of the switch only. A complete repair is a part of iteration 102 and has no result here.

**ERR-293.** The new form chooses the table without the drain and then shortens steps only where frames have room. It spares the neighbours but keeps only a part of the drain (age against no drain, 8 seeds, 24 h, 10 % losses, 1 %):

| Clients, periods | Neighbours, stock drain | Neighbours, repair | Draining Clients, stock drain | Draining Clients, repair |
|---|---|---|---|---|
| 96, 60/300 s | 1.061 [1.039, 1.083] | 0.983 [0.970, 0.996] | 0.970 [0.939, 1.002] | 0.982 [0.968, 0.997] |
| 64, 30/300 s | 1.055 [1.039, 1.071] | 1.004 [0.998, 1.010] | 0.924 [0.905, 0.943] | 1.000 [0.985, 1.014] |
| 64, 45/300 s | 1.006 [1.001, 1.012] | 1.007 [0.997, 1.018] | 0.911 [0.884, 0.940] | 0.977 [0.964, 0.989] |

## Suspects, 4 seeds, joint cells (counts: seed 904001, 20 h)

| Suspect | Expected / observed | Change: age / stock | Class |
|---|---|---|---|
| Table slots of Clients that missed the Beacon | Used / unheard: 62 % of the slots of live Clients in N15, 66 % N05, 36 % N02, 74 % N20 | none tried | weakness, the largest waste seen |
| `often` removes the reserved slots | A Client may use them until 480 s after its Beacon / `often` was on in every frame of N15, N05, N02, N20 and N12, so it may send nothing: 57 % of all Client frames in N15 | rescue from the end of the span: **1.070 [1.049, 1.091]**, N15 1.649. `often` off: **1.224 [1.200, 1.249]** | weakness, both changes are worse |
| Heard, but no slot in the table | A slot / 75 % of heard Beacons in N15, and 93 % of the open packets there collide | room for 2 or 4 open slots: 0.994 [0.971, 1.018], 0.977 [0.932, 1.023] | weakness |
| Pause without a table | Reception / N02 has 33 % pause frames, only rescue slots are heard | listen in all open slots: 0.998 [0.973, 1.024] | weakness, no effect |
| Live Clients taken as silent | Silent means off / 34 % of Client Beacons in N15 | limit of 4 or 8 missed samples, not 2: 0.999 [0.933, 1.069], 0.998 [0.961, 1.037] | weakness |
| Probes and slots for older records fill the open part | Free room / N20: 98 % of the probes unheard | without probes 0.991 [0.974, 1.007], without older 1.025 [1.010, 1.041] | no gain |
| Unspent Gateway airtime | 3 % / N15 uses 2.04 % | shorter spans (exponent 2.5, 3): 1.002 [0.972, 1.033], 1.011 [0.957, 1.068] | no gain |
| Airtime of a Client counted for a slot that it missed | Only real packets / each due slot | true send times: 1.004 [0.999, 1.008] | price of missing knowledge, about 0 |

Slots at a wrong time are rare in these four cells: "no sample" and "no airtime" together are 0.7 to 3.8 % of the slots of live Clients. This is how often they occur. What they add to the age was not measured.
Control: no Beacon is lost to a weak link or random loss (interference stays): 0.815 [0.730, 0.911] of stock, 1.442 [1.290, 1.611] of the calendar, share +17.07. It is no clean bound: N02 gets 1.654, because Clients that hear the Beacon leave the SF10 rescue path (1,648 rescue DATA fall to 110). So lost Beacons explain a part, and the rest of the loss is not traced.

## Files and how to repeat

- [`repairs.patch`](iteration-101-faults/repairs.patch) has the four repairs and the partial one, each behind a switch that is off by default, and their test. [`suspects.patch`](iteration-101-faults/suspects.patch) adds the changes for the suspects. Apply them to `c5998a88` in this order and build the engine of `tools/experiments/engine`. The arm `cal` needs a second engine without `suspects.patch`. [`run.py`](iteration-101-faults/run.py) takes the engine as an argument.
- [`an.py`](iteration-101-faults/an.py) computes the ratios from the [rows](iteration-101-faults/rows.csv.gz). The archive holds 20 joint and 21 stable cells, so name the group. From the root of the repository, with Python only:

```sh
python logs/test/iteration-101-faults/an.py v11 joint logs/test/iteration-101-faults/rows.csv.gz
python logs/test/iteration-101-faults/an.py cal joint logs/test/iteration-101-faults/rows.csv.gz
python logs/test/iteration-101-faults/an.py v11 stable logs/test/iteration-101-faults/rows.csv.gz
python logs/test/iteration-101-faults/an.py cal stable logs/test/iteration-101-faults/rows.csv.gz
```

- New rows and the runs for ERR-293, with `ENGINE` built with both patches and `REPAIRS_ENGINE` with `repairs.patch` only:

```sh
python logs/test/iteration-101-faults/run.py ROWS.csv ENGINE 1-12 joint v11 v11:fix_err295=1
python logs/test/iteration-101-faults/run.py ROWS.csv REPAIRS_ENGINE 1-12 joint cal
python logs/test/iteration-101-faults/mix.py ENGINE 8
```

- Correction of 31 December 2026: `suspects.patch` changes the calendar also with all its switches off. The archived `cal` rows come from the engine without it. On three of them (N01, N15 and 64-1, seed 904001) the unchanged `c5998a88` and the engine with `repairs.patch` only give the archived ages, and the engine with both patches gives other ones (N15: 0.980 against 1.009 in the archive). So run `cal` without `suspects.patch`. The rows of `v11` and `v11:fix_err295=1` for the same cells and seed are equal with both patches.
- [`mix.py`](iteration-101-faults/mix.py) and its [output](iteration-101-faults/err293-mixed.txt) are the runs for ERR-293, [`diag.py`](iteration-101-faults/diag.py) the counts for each kind of slot.

The scripts start two runs at once at most and take no lock. After the runs, the fixed lock paths and the local engine path were removed from them, and `an.py` got the choice of the group. The computation did not change.

## Not shown

- Single Clients were not followed through the decisions. The counts are for each kind of slot.
- The suspects ran with 4 seeds and only in the joint cells, so a gain of 2 to 3 % would not show. Pairs of changes were not searched.
- The repair of ERR-293 was seen in the model only. The switch for ERR-300 is in the engine and not in `PayloadQueue`. No firmware build and no native suite ran with the switches.
- Why N15 gets 1.65 times as old when Clients use the rescue slot at once is not explained.
