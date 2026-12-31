# The calendar tuned again in the basic networks, and a second model with a detailed calendar

31 December 2026. Evidence class `MODEL`. On air: NOT MEASURED. Development runs on used networks and seeds, no verdict rule. A second agent computed the ratios again from the rows, without an engine run.

**Answer.** The gain over the tuned calendar stays, a little smaller. In the 11 basic networks of the claim (64 Clients from 1 %, 128 from 0.7 %) the calendar tuned again leaves v11 with data 2 to 8 % younger, against 3 to 9 % before. In the second model with its detailed calendar, the adaptive schedule has younger data at 128 Clients at 1 %, 2 % and without a limit, 0.930, 0.917 and 0.898. At 0.7 % no gain is shown, 0.992 [0.968, 1.017].

## The calendar tuned again

Plan 7 tuned this calendar with a fixed guard of 200 us for each second of hold and without the airtime limit in its table. Plan 9 gave the calendar two more choices and a wider launch window. Here the calendar of plan 7 gets them too.

**Order.** The gain of 3 to 9 % was known before this test, and a reviewer of the paper asked for it as an objection. A first pass gave these same numbers, but its files were not kept. This is the second pass, with the same rule and seeds, so it is no blind test.

- Engine of `c5998a88` without a patch. Networks and evaluation seeds 9900 to 9939 are those of plan 7, 40 paired seeds. The queue holds the newest sample only.
- Tuned on seeds 1 to 8, on the mean log age: repeats, SF steps, both weights, hold, distance of the syncs (all on the ladders of plan 7), guard (32 or 200 us/s) and airtime limit in the table (no or yes). `fixed_launch=1` always. Seeds 1 to 60 were also used to tune plan 7.
- The search moves one value by one step until none helps. It starts from the setting of plan 7 and from the same with a hold of 960 s, both with 32 us/s. It is not the full search of plan 9. In all, 5,672 tuning runs.
- 32 us/s covers a clock error of 16 ppm in both directions. The basic networks have no clock error, so the last pair of arms has 16 ppm on both sides.

Ratios below 1 say that the first design has the younger data. Geometric mean, 95 % Student t interval over the seeds, not adjusted. A setting is: repeats, SF steps, newest first, weight of the period, weight of the slot length, hold in s, distance of the syncs in s, guard, airtime.

| Network | v11 / published | v11 / tuned again | the same, 16 ppm in both | tuned again / published | Ages, v11 / published / again | New setting |
|---|---|---|---|---|---|---|
| 64-1 | 0.972 [0.970, 0.974] | 0.980 [0.978, 0.981] | 0.980 [0.978, 0.981] | 0.992 [0.992, 0.993] | 0.539 / 0.555 / 0.550 | 4, 0, 0, 0.5, 0.5, 240, 0, 32, 0 |
| 64-2 | 0.971 [0.968, 0.973] | 0.976 [0.973, 0.978] | 0.976 [0.973, 0.978] | 0.995 [0.994, 0.996] | 0.528 / 0.544 / 0.541 | 4, 0, 0, 0.5, 0.5, 240, 0, 32, 0 |
| 64-5 | 0.969 [0.967, 0.971] | 0.974 [0.972, 0.976] | 0.974 [0.972, 0.976] | 0.995 [0.994, 0.995] | 0.526 / 0.543 / 0.540 | 4, 0, 0, 0.5, 0.5, 240, 60, 32, 1 |
| 64-10 | 0.967 [0.965, 0.969] | 0.972 [0.970, 0.974] | 0.972 [0.970, 0.974] | 0.995 [0.994, 0.995] | 0.525 / 0.543 / 0.540 | 4, 0, 0, 0.5, 0.5, 240, 60, 32, 0 |
| 64-none | 0.966 [0.964, 0.968] | 0.971 [0.969, 0.973] | 0.971 [0.969, 0.973] | 0.995 [0.994, 0.995] | 0.524 / 0.543 / 0.540 | 4, 0, 0, 0.5, 0.5, 240, 60, 32, 0 |
| 128-07 | 0.930 [0.928, 0.932] | 0.944 [0.942, 0.946] | 0.944 [0.942, 0.946] | 0.985 [0.984, 0.986] | 0.573 / 0.616 / 0.606 | 4, 0, 0, 0.5, 0.5, 480, 0, 32, 0 |
| 128-1 | 0.915 [0.912, 0.918] | 0.924 [0.920, 0.927] | 0.924 [0.921, 0.927] | 0.990 [0.988, 0.993] | 0.543 / 0.594 / 0.588 | 4, 0, 0, 0.75, 0.5, 240, 0, 32, 1 |
| 128-2 | 0.909 [0.905, 0.912] | 0.918 [0.915, 0.921] | 0.918 [0.915, 0.921] | 0.989 [0.988, 0.991] | 0.532 / 0.586 / 0.580 | 4, 0, 0, 0.5, 0.5, 240, 0, 32, 1 |
| 128-5 | 0.909 [0.906, 0.912] | 0.917 [0.914, 0.920] | 0.917 [0.914, 0.920] | 0.991 [0.990, 0.992] | 0.530 / 0.583 / 0.578 | 4, 0, 0, 0.5, 0.5, 240, 60, 32, 0 |
| 128-10 | 0.912 [0.909, 0.914] | 0.920 [0.917, 0.922] | 0.920 [0.917, 0.922] | 0.991 [0.990, 0.992] | 0.532 / 0.583 / 0.578 | 4, 0, 0, 0.5, 0.5, 240, 60, 32, 0 |
| 128-none | 0.912 [0.909, 0.914] | 0.920 [0.917, 0.922] | 0.920 [0.917, 0.922] | 0.991 [0.990, 0.992] | 0.532 / 0.583 / 0.578 | 4, 0, 0, 0.5, 0.5, 240, 60, 32, 0 |
| 64 Clients, 5 | 0.969 [0.967, 0.971] | 0.975 [0.973, 0.976] | 0.975 [0.973, 0.976] | 0.994 [0.994, 0.995] | | |
| 128 Clients, 6 | 0.914 [0.912, 0.917] | 0.924 [0.921, 0.926] | 0.924 [0.921, 0.926] | 0.990 [0.989, 0.991] | | |
| all 11 | 0.939 [0.937, 0.941] | 0.947 [0.945, 0.949] | 0.947 [0.945, 0.949] | 0.992 [0.991, 0.992] | | |

All 11 networks chose the small guard, and all intervals stay below 1.

## The second model

The [independent model](../../tools/independent_model/README.md) has 10 paired seeds. Each limit and arm of the plan below is here. "Detailed" is the last calendar of iteration 092. "Without the protection" leaves out the rule that protects the next sample from a repeat.

| Clients | Limit | Adaptive / detailed, both 0.75 dB | without the protection | Adaptive 1.0 dB / detailed 0.75 dB | Adaptive / simple, both 1.0 dB | Ages |
|---:|---:|---|---|---|---|---|
| 128 | 0.7 % | 0.992 [0.968, 1.017] | 0.981 [0.960, 1.004] | 1.040 [1.011, 1.070] | 0.993 [0.968, 1.019] | 0.618 / 0.622 |
| 128 | 1 % | 0.930 [0.925, 0.935] | 0.920 [0.916, 0.923] | 0.958 [0.945, 0.972] | 0.941 [0.936, 0.946] | 0.561 / 0.604 |
| 128 | 2 % | 0.917 [0.913, 0.921] | 0.914 [0.911, 0.918] | 0.926 [0.922, 0.929] | 0.926 [0.920, 0.932] | 0.545 / 0.595 |
| 128 | none | 0.898 [0.892, 0.903] | 0.898 [0.892, 0.903] | 0.902 [0.897, 0.907] | 0.911 [0.906, 0.917] | 0.533 / 0.594 |
| 64 | 1 % | 0.990 [0.984, 0.997] | 0.970 [0.964, 0.976] | 1.003 [0.996, 1.009] | 0.966 [0.960, 0.973] | 0.551 / 0.557 |
| 64 | 2 % | 0.976 [0.971, 0.982] | 0.969 [0.963, 0.974] | 0.982 [0.976, 0.988] | 0.965 [0.958, 0.973] | 0.533 / 0.546 |
| 64 | none | 0.960 [0.954, 0.966] | 0.960 [0.954, 0.966] | 0.964 [0.957, 0.971] | 0.968 [0.964, 0.972] | 0.524 / 0.546 |
| 128 | 0.5 % | 1.117 [1.071, 1.166] | 1.093 [1.048, 1.139] | 1.160 [1.111, 1.211] | 1.113 [1.069, 1.159] | 0.730 / 0.652 |

- **Correction to iteration 092.** Its ratio of 1.003 [0.996, 1.009] at 64 Clients and 1 % compared an adaptive schedule with a decoding curve of 1.0 dB and a calendar with 0.75 dB. With 0.75 dB on both sides it is 0.990 [0.984, 0.997]. The narrower curve makes the adaptive data 0 to 5 % younger. The old rows stay as they are.
- **0.7 % at 128 Clients.** The study engine shows a gain (0.944 with the calendar tuned again), the second model shows none. With the simple calendar it shows none either, 0.993 [0.968, 1.019].
- **0.5 % at 128 Clients.** The calendar wins in both models.

### The calendar was rebuilt

The script of the detailed calendar was not kept in iteration 092. `second_model.py` rebuilds it from the text of the model page and the engine guide. Against the 40 archived rows:

| Step | Rows | Mean difference | Largest difference |
|---|---:|---:|---:|
| Token bucket (`bucket_0.75`) | 40 | -0.004 % | 0.178 % |
| Protection of the next sample (`protect_0.75`) | 30 with a limit | +0.014 % | 0.294 % |

Five forms of the protection were compared with the archived calendar rows, before any new adaptive run. The one that the engine guide describes was the closest in the mean and was taken. It is no exact copy. The gap to 1 at 64 Clients and 1 % is about 1 %, larger than the largest difference of a row.

## Plan of the second model, written before its first run

This part was committed before any run of the second model at 128 Clients with a detailed calendar. The commit is `04fc2498`.

- Question: does the gain of the adaptive schedule at 128 Clients and limits of 0.7 %, 1 %, 2 % and none stay with the detailed calendar of the second model?
- Seeds 50100 to 50109, the ten of iteration 092, paired. 24 h with 4 h of warm-up.
- Arms: `adaptive_0.75`, `adaptive_1.0`, `protect_0.75` (the detailed calendar), `bucket_0.75` (the same without the rule that protects the next sample) and `simple_1.0` (the first calendar, tuned as in iteration 092). The number is the width of the decoding curve in dB.
- Main ratio: `adaptive_0.75` / `protect_0.75`. Both sides have the same decoding curve. The archived rows of iteration 092 compare an adaptive arm with 1.0 dB and a calendar with 0.75 dB, so this ratio is reported too, as `adaptive_1.0` / `protect_0.75`.
- The three limits at 64 Clients and 0.5 % at 128 Clients run as well, because the archived result there has the unequal curves.
- Settings of the detailed calendar: the published ones of wire v9, weight 0.5 at 128 Clients and 1 at 64, two repeats, no extra SF step.
- Every arm and limit is reported, whatever the result.

## Checks

- `ratios.py`: 440 of 440 rows of v11 equal those of iteration 101, and 440 of 440 rows of the published calendar equal those of iteration 093.
- `run.py ... check`: 55 of 55 rows, one seed for each network and arm, repeat without a difference.
- Second model: all 70 rows of `adaptive_1.0` and all 70 of `simple_1.0` in the seven cells of iteration 092 equal its tuned file. 153 rows were run twice in two processes and are equal. `second_model.py check` repeats 4 of 4.

## Files and how to repeat

The tables, from the root of the repository, with Python only:

```sh
python logs/test/iteration-102-calendar-retuned/ratios.py
python logs/test/iteration-102-calendar-retuned/second_model.py ratios
```

The [folder](iteration-102-calendar-retuned/) has 2,200 evaluation rows, the tuning runs, the settings, 400 rows of the second model and the scripts. New rows need an engine of `c5998a88`, built as in the [engine guide](../../tools/experiments/engine/README.md):

```sh
git worktree add ../basic c5998a88
mkdir ../calendar-rows
python logs/test/iteration-102-calendar-retuned/run.py ENGINE ../calendar-rows tune
python logs/test/iteration-102-calendar-retuned/run.py ENGINE ../calendar-rows run
python logs/test/iteration-102-calendar-retuned/run.py ENGINE ../calendar-rows check
python logs/test/iteration-102-calendar-retuned/second_model.py calibrate
python logs/test/iteration-102-calendar-retuned/second_model.py run ../calendar-rows/second-model-rows.csv
```

## Not shown

- The adaptive schedule of the second model follows the rules of wire v9. It has no compact list and no rescue slot.
- The detailed calendar was not tuned in the second model. It has the published settings of wire v9, frames of 15 s, no guard and no lost sync.
- The other 112 networks of plan 7 were not tuned again. Among them are those that the calendar already wins.
- A wider search, such as that of plan 9, could find a better calendar.
