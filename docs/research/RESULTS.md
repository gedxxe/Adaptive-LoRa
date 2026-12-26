# Results

[Research question](README.md) · [Mode comparison](SCHEDULER_COMPARISON.md) · [Experiments](EXPERIMENTS.md) · [Claims](CLAIMS.md) · [Bench procedures](../en/EXPERIMENT_PROCEDURES.md)

All values on this page come from host programs. `MODEL` is the
frame-level simulation with a modeled channel. `HOST_SM` runs the
production Gateway and Client state machines over a fake radio. No value
is a radio measurement. Range, timing, energy and delivery on air are NOT
MEASURED.

The main metric is the mean normalized age: the age of the newest reading
at the Gateway divided by the reporting period of that Client. A value of
1 means one period old. Lower is better. Intervals are paired 95 %
Student t intervals over seeds unless named otherwise.

This page holds the current numbers. Earlier reruns and their full tables
are in the [previous results page](https://github.com/gedxxe/Adaptive-LoRa/blob/0f961f8/docs/research/EXPERIMENT_RESULTS.md).

## Freshness Mode against Rotation Mode

### Fixed SFs, 48 scenarios (MODEL)

Freshness Mode had the lower mean normalized age in 46 of 48 scenarios
with 16, 64 and 128 Clients. The gains, the two exceptions and their causes
are on the [comparison page](SCHEDULER_COMPARISON.md#results-of-the-model).
[Rows](../../logs/test/iteration-058-freshness-final-raw.csv) ·
[Analysis](../../logs/test/iteration-058-freshness-final-analysis.txt)

| Other result of this grid | Value |
|---|---|
| Distance from the best of eight rules, any scenario | At most 4.7 % for Freshness Mode and 39.9 % for Rotation Mode |
| Without demand learning, no duty rule, unequal periods | Older than Rotation Mode in 14 of 18 scenarios |
| Max-Age rule (age only), 1 % duty, 64 and 128 Clients | Lower mean age than Freshness Mode in 15 of 16, by up to 3.0 % |
| Max-Age rule, no duty rule | Up to 5.2 times the age of Rotation Mode, because it polls Clients without data |
| Index divided by the slot cost | No gain. Refuted on two seed sets |
| Fix of the queue handoff (ERR-109) | 46 to 65 % lower age in both modes, the largest single effect |
| Frames sent per hour at 1 % duty | 10.4 to 14.3 of 240 |

### Adaptive SF and other rules (MODEL)

Iteration 066 ran five preregistered plans, 43,940 runs, on the firmware
SF rules. Iteration 067 repeated them on the integrated source with the
same conclusions.
[Summary](../../logs/test/iteration-066-results-summary.txt) ·
[Tables and run rows](../../logs/test/iteration-066-experiments/)

| Comparison, mean normalized age | Freshness Mode lower | Freshness Mode higher |
|---|---:|---:|
| Rotation Mode, 17 scheduling scenarios, each of three SF rules | 16 | 1 |
| Rotation Mode, 11 radio scenarios, each of eight SF rules | 10 or 11 | 0 |
| Rotation Mode, 12 scenarios with drift, jitter and restarts | 12 | 0 |
| Rotation Mode, 6 held-out validation scenarios | 6 | 0 |
| `MAX_AGE`, age only | 15 | 0 |
| `EDF_DEADLINE`, known deadlines | 12 | 4 |
| `MAX_NORM_AGE`, known reporting periods | 7 | 9 |
| `ALOHA`, no acknowledgment, fixed SF per link | 12 | 4 |

- **The scenario against Freshness Mode** is a 10 % duty budget: 1.602
  against 1.478, difference 0.124 [0.067, 0.182]. A frame with Requests
  costs a Grant and four signed bitmaps. Freshness Mode has more of them
  and sends 143.7 frames per hour against 168.4. It still delivers a larger
  share of the readings.
- **Delivery and deadlines.** With the default SF rule the delivery ratio
  was higher and the deadline miss ratio lower in 16 of 17 scenarios.
- **Client airtime.** The busiest Client transmits more in all 17
  scenarios, because fast Clients are polled more often.
- **Known periods.** With periodic reports a rule that knows the periods
  is as good or better: 0.727 against 0.741 in the base case. Freshness
  Mode is better with Poisson and bursty reports.
- **ALOHA** has the lowest age in all four feasible scenarios with a duty
  limit. With 128 Clients at 1 % the ages are 2.34 and 53.07.

### Production state machines (HOST_SM)

Ten Clients, two reporting every 30 s and eight every 300 s, ten paired
seeds, 160 frames. Each cell gives Rotation Mode, then Freshness Mode. All
12 intervals of both metrics favor Freshness Mode. Iteration 067 repeated
the suite in CI with the same signs.
[Runs](../../logs/test/iteration-066-host-runs.csv) ·
[Intervals](../../logs/test/iteration-066-host-summary.csv)

| Scenario | Normalized age | Delivery ratio |
|---|---:|---:|
| Mixed reporting | 0.783, 0.645 | 0.634, 0.990 |
| Control loss 10 % | 0.934, 0.740 | 0.563, 0.845 |
| Control loss 30 % | 1.669, 1.177 | 0.380, 0.464 |
| DATA loss 10 % | 0.781, 0.646 | 0.634, 0.990 |
| DATA loss 30 % | 0.840, 0.760 | 0.592, 0.809 |
| Gateway restart | 0.783, 0.675 | 0.634, 0.982 |
| Client restarts | 0.788, 0.647 | 0.630, 0.984 |
| Launch delay 8, 24 and 40 ms | 0.783, 0.645 | 0.634, 0.990 |
| Launch delay 120 ms | 0.939, 0.762 | 0.545, 0.813 |
| Two Clients blocked for 10 frames | 0.828, 0.691 | 0.616, 0.937 |

The restart recovery times show no clear difference. Three duplicate
deliveries occurred at 30 % control loss, two in Rotation Mode and one in
Freshness Mode. `RecordSink` suppresses such repeats.

## Duty-limited operation

### Iteration 073 paired 1 % duty comparison

128 Clients, ten paired seeds, one Gateway restart. Freshness Mode is
given first. The [plan](../../tools/experiments/configs/STUDY_PLANS.md#iteration-073-paired-1--duty-model-comparison)
was committed before the run.
[Statistics](../../logs/test/iteration-073-model-stats.csv) ·
[Runs](../../logs/test/iteration-073-model-runs.csv.gz)

| Added control loss | Normalized age | 95 % bootstrap interval of the difference | Deliveries | Jain fairness | Longest gap, mean over runs |
|---:|---:|---:|---:|---:|---:|
| 0 % | 65.16, 70.18 | −7.16 to −2.72 | 391.5, 384.0 | 0.707, 0.685 | 53,459, 55,978 s |
| 10 % | 80.18, 86.63 | −8.81 to −4.30 | 321.4, 311.7 | 0.664, 0.644 | 56,771, 57,456 s |

The age test passed and the service test failed. Every Client had a gap
of at least ten of its own periods in both modes. Signed feedback took 62 %
of the Gateway airtime.

### Iteration 076 population and restart validation

240 runs with 1 to 128 Clients. At 128 Clients the age was 70.96 against
77.31 without a restart and 82.11 against 85.25 with one. At 32 Clients
with a restart Freshness Mode had the lower mean age and a longer mean
worst gap, 32,294 against 31,006 s. The service test failed.
[Plan](../../tools/experiments/configs/STUDY_PLANS.md#iteration-076-paired-population-validation) ·
[Summary](../../logs/test/iteration-076-model-summary.csv) ·
[Intervals](../../logs/test/iteration-076-model-stats.csv)

### Iteration 077 eight-hour capacity bound

`ID_920_923` allows a Gateway 288 s of transmission in eight hours. With
SF10 for DATA and Request one Client fits in a frame and a complete
exchange costs 3.426304 s of Gateway airtime. At most 84 exchanges fit.
Serving all 128 Clients once takes 438.566912 s. No selection rule can
remove this limit. The production selectors covered 63 of 128 positions in
eight hours from a cold start in both modes, and all 128 in 5.1 h when every
Client uses SF7.
[Replay](../../logs/test/iteration-077-focused.log)

```sh
python tools/model_multiclient.py --profile ID_920_923 --registered 128 --sf 10 --payload-bytes 32 --max-service-s 28800
```

### Tested and not adopted

| Idea | Result (`MODEL`) | State |
|---|---|---|
| Price the Gateway airtime in the index ([ADR-080](../en/DECISIONS.md)) | At 10 % duty 1.483 against 1.599 for Freshness Mode, and no clear gain over Rotation Mode. A linear variant was worse. | Build option, off |
| Skip the SF10 Request slot for idle Clients (H20) | Less reserved airtime in the model. Two Clients had no first delivery by frame 400 in the host test. | Rejected |
| End the feedback early, or compact bitmaps (H19) | Lower age under a duty limit. Missed the delivery and age tests under control loss. | Rejected |
| Fixed slot for each Client with one signed checkpoint | 0.96 against 2.34 for ALOHA with 128 Clients at 1 %. It has a fixed SF and one DATA attempt. | Model only |
| The same with adaptive SF | 3.42 without added loss. Missed the age test under control loss. | Model only |

[Full tables of the slot variants](https://github.com/gedxxe/Adaptive-LoRa/blob/0f961f8/docs/research/DUTY_LIMITED_MODE.md) ·
[Pricing, idle slots and feedback](https://github.com/gedxxe/Adaptive-LoRa/blob/0f961f8/docs/research/FRESHNESS_SCHEDULING.md#gateway-duty-pricing-iteration-064)

## Capacity options

Rotation Mode, 128 Clients, 32 B, SF7 to SF10 in equal parts (`MODEL`).
The guard values are placeholders until B2 and B3 measure the real ones.

| Option | Sweep | 95th percentile of the confirmation gap |
|---|---:|---:|
| Current calendar | 1,200 s | 3,600 s |
| Shorter guards | 825 s | 2,475 s |
| Three feedback bitmaps, one retry round | 510 s | 1,530 s |
| Tags for each Client instead of signatures | 960 s | 2,880 s |
| 30 s frame | 510 s | 1,530 s |
| Shorter guards and three bitmaps | 375 s | 1,125 s |

The 30 s frame is the first candidate for the bench. It keeps the
signatures and all retries. Three bitmaps lengthen the longest gap
observed. Tags weaken the protection of the Gateway control packets. Each
option needs a new schedule version. None is implemented.
[Full study](https://github.com/gedxxe/Adaptive-LoRa/blob/0f961f8/docs/research/CAPACITY_OPTIONS.md)

## SF rules

The default rule `LEGACY` beats fixed SF7 on mixed links, and fixed SF10
in 9 of 11 radio scenarios in Rotation Mode and 8 of 11 in Freshness Mode
(Holm-adjusted tests). A fixed SF chosen for each link (`FIXED_LINK`) has
a lower age than `LEGACY` in 8 of 11 scenarios in Freshness Mode, because
the model gives it the true link margin at the start.

## Selection time

Mean host time of one Freshness Mode selection: 12.5, 44.2 and 82.6 µs
for 16, 64 and 128 Clients. The 99th percentile is 22.0, 61.1 and
120.2 µs. Rotation Mode takes about 1 µs. The time on the ESP32-S3 is NOT
MEASURED. [Benchmark](../../logs/test/iteration-058-selection-bench.log)

## Threats to validity

- The channel is a model with logistic decode curves, Gaussian shadowing
  and one interference process. It is not fitted to measured links.
- Software timing is ideal in `MODEL`. `HOST_SM` uses the production timing
  windows on the host clock.
- The model has one network and no other LoRa traffic.
- The scenarios with a 10 % and a 0.1 % budget are model settings and not
  regulations. The firmware refuses the 0.1 % network, and it is excluded.
- In iteration 066 19 of 47 scenarios reached the 5 % precision target.
  The others stopped at 60 seeds, and their interval is reported.
- ALOHA is an adapted baseline and does not reproduce LoRaWAN.
- The duty results leave out the transmit headroom that the firmware
  reserves.
