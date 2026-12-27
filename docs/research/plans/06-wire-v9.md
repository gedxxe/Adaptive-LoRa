# Plan 6. When feedback pays under a Gateway airtime limit

Evidence class MODEL. Radio timing and range are NOT MEASURED.

## Question and design

Under what combinations of airtime limit, load and link conditions does a
feedback schedule give younger data at a single-radio Gateway? The result is
the cellwise ratio map, including cells where the calendar or random access wins.

The main plane has 16, 64 and 128 Clients at 0.5%, 0.7%, 1%, 2%, 5%, 10% and
without a transmit-time limit. The 0.7% point resolves the transition between
0.5% and 1% seen in development. The 21 cells use periodic traffic (20% at 60 s
and 80% at 900 s in expectation), permanent power and one pending record
replaced by each new sample. The nominal link mix over SF7–10 is
(0.55, 0.25, 0.15, 0.05).

Eight anchors get five one-factor changes each. The anchors, written as
(Client count, limit in percent), are (16, 0.7), (16, 2), (64, 0.5), (64, 1),
(64, 2), (128, 0.7), (128, 2) and (128, no limit). These span the anticipated
crossing, the load extremes and the high-load unlimited case. The 61 cells
separate the effect of each change and keep the study short. They cannot
estimate interactions between changes.

- Periodic log-uniform periods from 60 to 2,860 s, matched to the expected
  rate of 15.2 samples per Client-hour.
- Poisson arrivals with unchanged configured periods. The engine supports
  jitter on radio launch and lacks jitter on sample arrivals.
- Weaker links with mix (0.15, 0.15, 0.25, 0.45).
- Half of the Clients assigned to eight power groups with mean 2 h on and 2 h
  off and up to 60 s boot spread.
- A queue of eight. Wire v9 sends the newest record first, then older records.
  Wire v8 uses FIFO. Queues start empty and clear on Client power loss.

Each run simulates eight hours and discards the first two. All arms share the
traffic, link and power seeds, 32 B payload, airtime limit for each role,
2 s watchdog reserve and paced duty accounting. The limits are model
parameters. The unlimited cell uses the engine's no-duty profile.
Comparisons use common seeds. Each format uses its own frame and launch grid,
so decode draws at equal wall time can differ.

## Arms and tuning

| Arm | Rule |
|---|---|
| v9 | Adaptive table, open slots and feedback |
| request | Same frame with `v9_order=request`, a CFDAMA-inspired due-time and revisit-order reference |
| no-open | v9 with open access disabled, retaining the reserved layout |
| fixed-span | v9 with a 16-frame table and idle time when airtime requires it |
| v8 | Adaptive Mode and OUTER_LOOP |
| calendar | Free-running fixed TDMA with known initial modeled links and paced sync |
| aloha | Pure ALOHA without Gateway transmission |
| slotted | ALOHA with the engine's paced sync Beacon and unslotted fallback without a valid reference |

Tune calendar, pure ALOHA and slotted ALOHA independently in every cell.
Screen at 2 h with seeds 1–4 by geometric mean normalized age. For the
calendar screen repeats 0–2 and fixed SF steps 0–2, then advance the best
four. For each ALOHA arm screen SF7–10, delay bounds 0, 5 and 15 s, and one
or three sends with a 20 s gap. Advance the best two distinct SF/delay pairs.
For each pair try one to four sends and gaps of 5, 20 and 60 s when there
are multiple sends. In the queue-of-eight cells include both orders in the
search. For ALOHA, disabling newest-first uses the engine's unqueued
implementation. In one-record cells use each baseline's default behavior.

Narrow at 3 h with seeds 1–8. Compare the best two settings at 8 h on all
seeds 1–60. Break ties by the numeric setting tuple. Record the winners in
`06-wire-v9-settings.json` before confirmation.

Exploration uses seeds 1–20, which overlap the tuning set. Benchmarking
uses seeds 1 and 2 for the complete design and scales elapsed time by 20.
Confirmation uses paired seeds 9600–9639 and requires `--confirm`. Keep
held-out seeds out of every setting or hypothesis decision.

## Outcomes and hypotheses

The primary outcome is normalized age from equation (4), over the time with
power and reset at power-on. Secondary metrics are distinct delivered share,
the 95th percentile across Clients of their mean powered normalized age,
Gateway transmit seconds per hour and mean Client transmit seconds per hour.

For each cell and comparator, subtract the log of comparator age from the
log of v9 age within each seed. Report the exponential of the mean difference
and its paired two-sided 95% Student interval. One-sided tests compare the
mean difference to zero. Apply Holm correction within each family at 0.05.
A family prediction holds only if every listed comparison passes its
adjusted test. Other ratios describe the map.

- Hypothesis 6.1, calendar crossover. v9 is older in 64-05 and 128-07. v9 is younger in
  64-2 and 128-2.
- Hypothesis 6.2, random access. v9 is older than pure ALOHA in 64-05. v9 is younger than
  both pure and slotted ALOHA in 128-none.
- Hypothesis 6.3, scheduled controls. v9 is younger than v8 in 64-1, than v9 without
  open access in 128-07, and than v9 with a fixed span in 16-2.

## Reproduction

Build the engine with the [engine command](../../../tools/experiments/engine/README.md#command-line).
On a host with six logical cores use up to four jobs. Each study command
writes its own output directory.

```sh
lockf -k /tmp/al-heavy.lock python -m tools.v9_study .pio/engine/lora_experiment --tune --out .pio/v9-tune --jobs 4
lockf -k /tmp/al-heavy.lock python -m tools.v9_study .pio/engine/lora_experiment --benchmark --settings docs/research/plans/06-wire-v9-settings.json --out .pio/v9-benchmark --jobs 4
lockf -k /tmp/al-heavy.lock python -m tools.v9_study .pio/engine/lora_experiment --explore --settings docs/research/plans/06-wire-v9-settings.json --out .pio/v9-explore --jobs 4
```

After the supervisor freezes the plan, the confirming command uses the
same settings and replaces `--explore --out .pio/v9-explore` with
`--confirm --out .pio/v9-confirm`. The runner records seed rows, paired
ratios, within-family tests and run metadata. Keep the confirming run
separate from exploration and tuning.
