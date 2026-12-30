# Experiment engine

Evidence class `MODEL`. The engine simulates one Gateway with one
half-duplex radio and its registered Clients, frame by frame. It links the
calendar, airtime equations, airtime accountant, selectors and SF rules
for the selected frame format. Channel, traffic, timing and power are inputs of
the model. A test compares the names on this page with the program.
[Reproduction guide](../../../docs/research/EXPERIMENTS.md)

## Command line

```sh
mkdir -p .pio/engine
g++ -std=c++17 -O2 -Iinclude -Isrc -o .pio/engine/lora_experiment \
    tools/experiments/engine/lora_experiment.cpp src/app/adr_policy.cpp \
    src/common/protocol/freshness_scheduler.cpp src/common/protocol/multiclient_protocol.cpp \
    src/common/protocol/frame_codec.cpp src/common/radio/airtime_accountant.cpp
printf 'frame_format=v8\nclients=16\nperiod_mix=two_class:60:900:0.2\n' > .pio/engine/scenario.txt
.pio/engine/lora_experiment --scenario .pio/engine/scenario.txt --sf-policy OUTER_LOOP \
    --access ADAPTIVE --seed 1 --out .pio/engine
```

The run writes `run.csv` (one row), `clients.csv` (one row for each
Client) and, with `trace=1`, `frames.csv`. `--list` prints the policies and
their class, `--header` the two CSV headers. Exit 2 means an invalid
option, key or value. Equal inputs on one build give equal files, except
the three host times.

## Scenario keys

One `key=value` on each line. `#` starts a comment. Times are modeled time.

| Key | Values | Default |
|---|---|---|
| `clients` | 1 to 128 | `16` |
| `profile` | `US_FCC_15_249`, `ID_920_923`, `MODEL_DUTY` | `US_FCC_15_249` |
| `model_duty_ppm` | 1 to 1000000 over 3600 s for each role, only with `MODEL_DUTY`. A model budget, not a regulation. | `10000` |
| `hours`, `warmup_fraction` | 1 to 720 h, and 0 to 0.5 of it | `24`, `0.2` |
| `traffic` | `periodic`, `poisson`, `bursty` | `periodic` |
| `period_mix` | `fixed:<s>`, `two_class:<fast s>:<slow s>:<fast share>`, `log_uniform:<min s>:<max s>` | `fixed:300` |
| `burst_rate_factor`, `burst_on_s`, `burst_off_s` | Rate factor of the on state, mean holding times | Required for `bursty` |
| `deadline_factor` | Multiple of the period | `2.0` |
| `deadline_mix` | `classes:<f1>:<f2>:<share of f1>`, replaces the factor | Empty |
| `payload`, `payload_ceiling` | `fixed:<B>` or `uniform:<min>:<max>`, ceiling 1 to 64 B | `fixed:32`, `32` |
| `rf` | `homogeneous:<margin dB>` above the SF7 threshold, or `sf_mix:<p7>:<p8>:<p9>:<p10>` | `sf_mix:0.4:0.3:0.2:0.1` |
| `link_dynamics` | `static`, `random_walk:<dB per sqrt(h)>` | `static` |
| `loss` | `independent`, `gilbert:<good to bad>:<bad to good>:<extra dB>` for each frame | `independent` |
| `blockage` | `none`, `temporary:<per h>:<mean s>:<dB>`, `prolonged:<start h>:<hours>:<share>:<dB>` | `none` |
| `control_loss` | 0 to 0.9, extra control loss, applied to the Beacon in v8 | `0` |
| `data_loss` | 0 to 0.9, extra loss of DATA packets at any SNR. In the handshake format only the first DATA round has it. | `0` |
| `fading_db`, `decode_width_db`, `threshold_shift_db` | Standard deviation of the shadowing (0 to 20 dB), width of the decoding curve (0.01 to 20 dB), and a shift of all thresholds of the receivers (-20 to 20 dB) that no SF rule knows | `1`, `0.75`, `0` |
| `length_loss` | `1` raises the decoding probability to the power of the packet length divided by 81 B, the length of a scheduled DATA packet with 32 B | `0` |
| `interference_share`, `interference_burst_s` | Bursts of this length (0.001 to 3600 s) with random starts occupy this share of the time (0 to 0.9). Any overlap destroys the packet. Wire v8, v9, v10 and `ALOHA` only. Carrier sense does not notice them. | `0`, `0.5` |
| `interference_where` | Who hears the bursts: `0` all radios the same ones, `1` only the Gateway, `2` only the Clients, `3` each radio its own | `0` |
| `interference_capture_db` | 0 to 60. A packet survives a burst if it is this many dB stronger at its receiver. The burst comes from a random place in a disc around the receiver. `0`: no packet survives. | `0` |
| `interference_floor_db`, `interference_exponent` | Level of a burst from the edge of the disc over the noise (-60 to 60 dB), and the path loss exponent (1 to 10). Assumptions, not measurements. | `-20`, `3.5` |
| `even_phases` | `1` spreads the first samples of the Clients evenly over the period. Periodic traffic only. | `0` |
| `clock_drift_ppm`, `timing_jitter_us` | 0 to 500, and 0 to 100000 (standard deviation of the launch time) | `0`, `0` |
| `gateway_restarts`, `client_restarts` | `none` or `at:<h>,<h>`, `none` or `rate:<per Client per day>` | `none` |
| `absent_clients` | `none`, `<count>:<start h>` or `<count>:<start h>:<return h>`. The seed draws the Clients. They stay registered, but no packet passes. A returned Client boots again and needs `client_restarts` `none`. | `none` |
| `machine_power` | `none` or `<groups>:<share>:<mean h on>:<mean h off>:<boot spread s>`. Clients of a group lose power together, each length is 0.5 to 1.5 times its mean, and a returned Client boots again. Writes `power.csv`. | `none` |
| `tx_watchdog_reserve` | `1` keeps the 2 s of the TX watchdog free at every frame and packet admission, as the firmware does | `0` |
| `aloha_delay_max_s` | Upper bound on uniform wait before each ALOHA attempt, from sample generation for the first one, in seconds. `period` uses each Client's configured period and `0` sends on generation. | `period` |
| `aloha_sends`, `aloha_gap_s` | Sends of each sample, 1 to 16, and the seconds from one send to the next, 1 to 86400. Each send has its own random wait. A newer sample replaces the ones that are left. `ALOHA` only. | `1`, `60` |
| `aloha_slotted` | `1` adds the paced sync Beacon of `FIXED_TDMA`. A Client that has heard one within an hour starts its packets on a common grid of slots, the others send without slots. No ACK. `ALOHA` only. | `0` |
| `aloha_sense` | 0 to 1. Carrier sense: a Client that hears a packet of another Client tries again after a random 0.05 to 2.05 s. The value is the probability that a pair of Clients hears each other, drawn once for each pair. Sensing is ideal: it takes no time and misses nothing. `ALOHA` only, without `aloha_slotted`. | `0` |
| `aloha_sf`, `capture_db` | 7 to 10, and the capture margin | Largest SF any Client needs, `6` |
| `fixed_repeats` | 0 to 15. A Client repeats its sample in up to this many of its next own slots, without an ACK. A newer sample replaces it. At an airtime limit the Client repeats only if the limit then also allows its next periodic sample. `FIXED_TDMA` only. | `0` |
| `fixed_weight` | 0 to 1. A Client gets slots in proportion to its report period to the power of minus this value, 0.5 for the square root. 0 gives all Clients the same number. `FIXED_TDMA` only. | `0` |
| `fixed_phase` | `1` gives the calendar each sampling time before the run. Each slot goes to the sample that waits longest in periods, then to repeats. `2` also plans each slot at a time at which the Client has the airtime for it. With `1` the plan counts frames only, and a Client can lose a slot because its airtime is used up. `FIXED_TDMA` with periodic traffic only, without `v8_fixed_gated`. | `0` |
| `fixed_plan_ppm` | With `fixed_phase=2`, the largest share of the time that the plan gives to one Client, also if its limit is looser. 0 uses the limit. | `0` |
| `fixed_dense` | `1` uses frames of 7.5 s without empty time: room for the sync only in frames with a sync, and more than one slot of a Client in a frame. `FIXED_TDMA` only, without `fixed_phase` and `v8_fixed_gated`. | `0` |
| `fixed_sync_s` | 0 to 3600 s, the smallest distance of two syncs. An airtime limit can make it longer. `fixed_dense` only. | `0` |
| `fixed_slot_weight` | 0 to 1. The number of slots is also in proportion to the slot length to the power of minus this value. `fixed_dense` only. | `0` |
| `fixed_many_slots`, `fixed_tail_us` | `0` gives a Client at most one slot in a frame. Empty time at the end of a frame without a following sync, 0 to 1000000. `fixed_dense` only. | `1`, `0` |
| `fixed_launch` | `1` lets a packet start and end later by half of `fixed_guard_us`, beside the launch window of 60 ms and the receive window of 80 ms, and takes the sample at the launch, as `rescue=1` and `rescue=3` do. It also ends the hold at the time of the slot, not of the sync part of its frame. The model has late clocks only, so a Client that runs early, for example after the first sync part of a frame, is not modeled. `0` keeps these windows for each guard and takes the sample 40 ms before the launch, as in all studies before plan 9. `fixed_dense` only. | `0` |
| `fixed_airtime` | `1` keeps two slots of a Client as far apart as its airtime limit asks at its SF, and other Clients get that time by the same rule. If every Client waits, the next slot starts when the first one may send again. It rules out slots without airtime, not a repeat that a Client holds back for its next sample. `0` gives slots without a look at the limit, as in all studies before plan 9. `fixed_dense` with `paced_duty=1` only. | `0` |
| `fixed_guard_us`, `fixed_hold_s` | Empty time added to each slot, 0 to 2000000, and how long a Client sends by its clock after the last received sync, 1 to 7200 s. The firmware stops after 3600 s. A Client that differs from the Gateway by at most 100 ppm, in both directions, needs a guard of 200 us for each second of hold. The engine does not check this. `FIXED_TDMA` only. | `0`, `3600` |
| `fixed_link_step` | 0 to 3. SF steps added to the lowest SF that has 3 dB of margin on the initial link, up to SF10. `FIXED_LINK` only. | `0` |
| `energy_tx_ma`, `energy_rx_ma`, `energy_v`, `energy_source` | Currents, voltage and their citation. There are no default values. | Empty |
| `frame_format` | `v10` (span table with all five parts on), `v9` (historical span configuration), `v8` (Beacon and DATA) or `handshake` (earlier-format model baseline) | `handshake` |
| `v8_fixed_gated` | `1` limits fixed TDMA to frames with a received sync Beacon. Either fixed arm can send in the first accepted sync frame. By default the calendar runs every 15 s. Unlimited Clients can use a valid time reference after a missed sync. Airtime-limited Clients pause until the next accepted sync after any missed scheduled sync. Requires wire v8 and `FIXED_TDMA`. | `0` |
| `v9_frames_min`, `v9_frames_max` | Set the v9 or v10 table span bounds between 1 and 32 frames. Idle frames after the table can extend the Beacon interval. | `2`, `32` |
| `v9_repeat` | `0` gives each table entry only one slot, without repeats in later frames of the span. | `1` |
| `v9_order` | `index` uses the age index. `request` orders known due samples by due time and other Clients by revisit wait. Both prioritize forced service. | `index` |
| `v9_open` | `0` disables open access while retaining the two reserved slots in the layout. | `1` |
| `margin` | `1` weighs each answer and each loss in the SF correction by the SNR margin (`ds::linkAnswer()` with a width of 1 dB). For both span formats, as are the next four switches. | `0` in v9, `1` in v10 |
| `dead_span` | `1` acts when three announced samples and no other Client in the table are answered. The polls of that span are taken back, except for Clients received in an open slot. After two such spans in a row the polls count again. The unanswered polls of one Client under one Beacon count as one. | `0` in v9, `1` in v10 |
| `list` | `1` allows the compact list of Clients with a common period or with turns, if the ordinary table leaves known demand out or most Clients announce nothing. The guard of a slot covers the time since the Beacon. Without an announcement an empty poll counts as a loss after 3 expected samples, and the rate follows the mean interval. | `0` in v9, `1` in v10 |
| `irregular` | `1` marks Clients that announce no next sample. The fast ones get steady slots, at least 0.15 expected samples apart and in at most 60 % of the time and 90 % of the slots. The others use open slots, 2.5 for each expected sample. | `0` in v9, `1` in v10 |
| `rescue` | `1` replaces the two reserved slots of every 7th frame by one SF10 slot. A Client uses it if it missed the Beacon and its last one is 480 to 2,400 s old. In the other frames it uses the reserved slots only up to 480 s. `2` gives every 3rd frame, up to 4 h after the last Beacon, and a Client sends there with a chance of 1 in 8 (ADR-121). `3` lets the Beacon tell with three more bits whether the slot comes in each frame, and the chance (ADR-122). | `0` in v9, `1` in v10 |
| `drain` | `1` gives a Client with older records and a period below two rests its slots one rest apart, as the firmware does (ERR-291), unless the table serves less than 80 % of the samples. `0` is the rule of iteration 096, where such a queue can stay full. For both span formats. | `0` |
| `paced_duty` | `1` uses integer token-bucket duty accounting. | `0` |
| `v8_next_hint` | `0` or `1`. `1` uses the announced time of the next sample. Wire v8, v9 and v10. | `1` |
| `v8_pacing` | `0` or `1`. `1` spaces the Beacons under a Gateway duty limit. Wire v8 only. | `1` |
| `v8_outer_loop` | `0` removes the OUTER_LOOP threshold correction based on unanswered due polls followed by DATA from the same boot. Wire v8, v9 and v10. | `1` |
| `v8_threshold_error` | Signed dB added to the Gateway's assumed DATA SNR thresholds for OUTER_LOOP. The model's packet decoding and fixed SF assignments use their original thresholds. Wire v8, v9 and v10. | `0` |
| `queue_depth`, `keep_sample` | Queue depth 0 to 64 and retain samples across Client resets (`0` or `1`). Depth 0 keeps only the latest sample. A positive depth uses a FIFO and rejects new samples when full. | `0`, `0` |
| `newest_first` | `1` sends the newest record of the queue first and then the older ones. Repeats come after all records that were never sent, and a record that waits only for a repeat makes room when the queue is full. With `0`, `ALOHA` has no queue. `ALOHA`, `FIXED_TDMA` and both span formats, needs `queue_depth`. | `0` |
| `hold_newest` | `1` keeps the newest sample that a full queue refused in one more place in RAM, as `PayloadQueue::holdSample()` does. The next sample replaces it, and a reset of the Client loses it. In the span formats the newest sample and the line of the records then take turns, as in `PayloadQueue::candidate()`. `FIXED_TDMA` and `ALOHA` keep the older rule and send it before every queued record, so there the records have no bound. Without this option the span formats send the newest record and then the oldest, the rule of the firmware before it. Needs `newest_first`. | `0` |
| `held_turns` | DATA of the line after a held sample, 1 to 64. `0` is the number of the firmware, 4. `1` is candidate Q' of iteration 099: the newest sample and the line take turns one by one. The firmware takes the same number from the build flag `ADAPTIVE_LORA_HELD_TURNS`. No effect without `hold_newest`. | `0` |
| `power_detail` | `1` adds age and poll wait columns to the grouped Client outage results | `0` |
| `trace` | `0`, `1` | `0` |

`request_boost_metrics`, `duty_metrics`, `live_metrics` and
`silence_metrics` (`0` or `1`) each add an extra CSV file. The studies
pass scenario files directly to the engine.

## Policies

`production` calls the code of the firmware. `adapted` changes a published
rule for this test bed. `inspired` takes only an idea.

SF policies:

| Policy | Class | DATA SF |
|---|---|---|
| `FIXED_SF7`, `FIXED_SF8`, `FIXED_SF9`, `FIXED_SF10` | adapted | The named SF for every Client |
| `FIXED_LINK` | adapted | Lowest SF with 3 dB of modeled margin at the start, then fixed. It knows the true link. |
| `LEGACY`, `MARGIN_EWMA`, `MARGIN_KALMAN` | production | Earlier-format baseline SF policies, starting at SF7 |
| `OUTER_LOOP` | production | Wire v8. DATA SNR with an EWMA and bias updates based on answers and due losses. |

Access policies:

| Policy | Class | Order of the Clients |
|---|---|---|
| `ROTATION` | production | Registry order, Rotation Mode |
| `FRESHNESS` | production | Earlier-format baseline selector |
| `ROTATION_IDLE_EXEMPT`, `FRESHNESS_IDLE_EXEMPT` | adapted | Earlier-format baselines with idle exemption |
| `FR_GW_DUTY_RATIO` | production | Earlier selector with squared age and a price on Gateway airtime |
| `FR_GW_DUTY_LINEAR` | production | Earlier selector with linear age and a price on Gateway airtime |
| `FR_COST` | production | Index divided by the slot cost |
| `FR_NO_LEARN` | production | Pending probability fixed at 1. Weight and sample age still use the learned rate. |
| `FR_UNIFORM` | production | Weight fixed at 1. Pending probability and sample age still use the learned rate. |
| `FR_NO_REVISIT` | production | Revisit limit of 255 sweeps instead of 2 |
| `FR_NO_GUARD` | production | No saturation guard |
| `MAX_AGE` | adapted | Longest time since the last accepted DATA |
| `EDF_DEADLINE` | adapted | Smallest provisioned deadline minus that time |
| `MAX_NORM_AGE` | adapted | That time divided by the provisioned period |
| `ALOHA` | adapted | No schedule. `aloha_sends` attempts for each sample, one by default, with uniform random delay bounded by `aloha_delay_max_s`, on one SF, without scheduled control or acknowledgment. Fixed SF only. |
| `DUTY_WINDOW` | inspired | Fixed SF with a duty-limited window |
| `DUTY_CALENDAR` | inspired | Fixed SF with a duty-limited calendar |
| `DUTY_ADR_CALENDAR` | inspired | Adaptive SF with a duty-limited calendar |
| `LRP_SKIP` | inspired | Most sent frames since the last poll. A Client that does not fit is skipped. |
| `MW_PERIOD` | adapted | Max-Weight index of Kadota and Modiano with the provisioned period. It is told which Clients are absent. |
| `QUEUE_GREEDY` | inspired | Largest expected decrease of the normalized age. It reads the true queues, which no Gateway can do. |
| `FRESHNESS_SILENT_LIMIT` | inspired | Earlier-format baseline with a silent-Client cutoff of 3 unanswered polls and 2,700 s |
| `WF_SILENT_LOSS` | adapted | WiFresh index with one success estimate. Silence counts as a loss. |
| `FIXED_TDMA` | inspired | Wire v8 free-running calendar with paced sync Beacons and unacknowledged DATA, sent once or with `fixed_repeats`. Requires a fixed SF policy. |
| `ADAPTIVE` | production | Wire v8 demand-based ordering using next-sample hints, estimated age gain and a poll revisit bound |

Use `frame_format=v8`, ADAPTIVE and the SF policy OUTER_LOOP for the wire-v8
Adaptive reference. Use ROTATION with the same format and SF policy for the wire-v8 Rotation reference.
Other access policies are model comparisons. The earlier-format baseline
still runs when `frame_format=handshake` is selected by a plan or by default.
The `production` labels are engine metadata and also mark policies taken
from earlier firmware. They do not select a firmware build.

In scheduled v8, a Client sends DATA only when it has a record.
The Beacon carries the previous ACK and echoes tags for unconfirmed DATA.
The frame grid is 15 s. The engine compiles the calendar and the selection
rule from the firmware headers, and it knows a record's age only from its
reception, as the Gateway does.
Rotation with fixed link SF serves as the fixed schedule with ACKs.

Use `frame_format=v10`, ADAPTIVE and OUTER_LOOP for the current Adaptive rule.
It turns on `margin`, `dead_span`, `list`, `irregular` and `rescue` by default.
The historical `frame_format=v9` leaves those five switches off by default.
The engine accepts only the adaptive access rule in both span formats. The firmware's Rotation Mode is exercised on the host.
[Firmware calendar](../../../docs/en/SCHEDULED_LINK.md#schedule-timing)

Wire v9 uses a 7.5 s grid. A Beacon may cover
multiple frames, followed by idle frames if the Gateway needs more airtime
credit. Two open slots at the end of a scheduled frame have additional room
for Clients using an older Beacon timestamp. The v9 age study compares the
index policy, due-time and revisit order, no open access, a fixed 16-frame
table, no next-sample announcements, and no OUTER_LOOP bias updates. It uses a separate tuning set from the confirming
run and records the tuned settings by cell. [Study 6](../../v9_study.py)

The wire-v8 held-out plan and report command are in [v8_study.py](../../v8_study.py).
[Study plans](../configs/STUDY_PLANS.md)

## Model assumptions

- **Decoding.** Probability `1 / (1 + exp((threshold − SNR) / 0.75))` with
  thresholds −7.5, −10, −12.5 and −15 dB for SF7 to SF10, the same for all
  packet lengths. `decode_width_db`, `threshold_shift_db`, `fading_db` and
  `length_loss` change these assumptions. The curve is not
  fitted to measurements. Shadowing is Gaussian with 1 dB standard deviation,
  one draw for each Client and 15 s channel step. Links are symmetric.
- **Interference.** Only the `loss`, `control_loss`, `data_loss`, `blockage`
  and `interference_share` inputs. There is no second network.
- **ALOHA.** Two overlapping packets are both lost unless one is stronger by
  the capture margin.
- **Random numbers.** Each purpose has its own stream, keyed by seed,
  Client and frame. Policies share sample draws. Matching Client, purpose and
  lattice indices share decode draws within a seed.
- **Clients.** The default queue holds the newest sample. A positive
  `queue_depth` models FIFO. The v8 Client takes a queued sample for its
  scheduled DATA slot.
- **Launch.** A packet is lost when its jitter and drift leave the
  production launch window.
- **Airtime.** Each packet is checked at its own launch time. With paced
  duty, an initially empty integer token bucket accounts for packet airtime
  and conservatively adjusts for a fast clock. The earlier account charges
  completed packets by their end time. Without
  `tx_watchdog_reserve` a limited role sends more than the firmware would.
  The archived plans before iteration 088 ran without it. The earlier accountant starts with a full budget charged,
  also after a restart.
- **Restarts.** A Gateway restart clears histories, cursor and SF state. A
  Client restart clears its sample and its timing.
- **Older records.** After an unanswered slot that was given for older records the firmware counts the wait of
  that Client from this slot, and the engine from its last poll. So the engine puts the Client earlier into the group that
  waited more than 16 Beacons. This matters only with a queue. The effect was not measured.
- **Implementation abstractions.** The model charges full signed and encrypted
  packet sizes and applies configured timing allowances. It abstracts cryptographic
  computations, physical retuning and flash persistence.

## Model rules that the report leaves out

These rules describe the stable periodic study used in
[Section 8](../../../docs/research/README.md#8-experimental-design) and
[Table 7](../../../docs/research/README.md#cost-and-service). They specify the published engine. The
[independent Python model](../../independent_model/README.md) uses separate assumptions and seeds. Both give
`MODEL` evidence. RF timing and range are NOT MEASURED.

### Samples and radio channel

Each registry position has independent draws for period, phase and link class. A 60 s period has probability
0.2. The remaining Clients report every 900 s. The first sample is at a uniform time in `[0, period)`. Each
subsequent sample is one period later. The queue holds the newest 32 B record. The run lasts 24 h and the
first 4 h are warm-up. Between deliveries the age grows at one second per second. On delivery the age
becomes the time since generation of the newest accepted sample. Divide each Client's time-mean age by its
period and average over Clients. See `configureClient`, `Source::Source` and `Source::following` in
[environment.h](environment.h), `COMMON` in [v9_study.py](../../v9_study.py), and `ClientStats::powered` and
`writePowerReport` in [report.h](report.h).

The thresholds for SF7, SF8, SF9 and SF10 are −7.5, −10, −12.5 and −15 dB. Draw a base class with
probabilities 0.55, 0.25, 0.15 and 0.05 in that order. Its mean SNR is the class threshold plus 3 dB. Add a
zero-mean normal deviate with standard deviation 1 dB for each Client and 15 s channel step. For scheduled
v9, use the lattice index divided by two, rounded down. For scheduled v8 and ALOHA, use the 15 s lattice
index. The channel step is tied to the global lattice, even when the slot grid starts at an offset. A Client
shares the same fade for Gateway-to-Client control and Client-to-Gateway DATA within that step, across arms
using the same seed.

With SNR `y` and threshold `theta`, decode when a uniform draw is below `1 / (1 + exp((theta - y) / 0.75 dB))`. The
Gateway sends control at SF9. Decode draws use seed, Client, packet purpose and the arm's **global lattice index**,
so the two 7.5 s v9 frames can share a fade and have different decode draws. Attempts of the same Client and
purpose in the same frame reuse the draw. Reproduction of the exact draws uses the SplitMix-based streams
and Box–Muller normal in `Stream` and `frameStream`. See `Link::channelSnr` and `heard` in
[environment.h](environment.h), `hearBeacon`, `data` and `fadeFrames_` in
[v8_schedule.inc](v8_schedule.inc), and `Environment::control`, `Aloha::sync` and `Aloha::launch` in
[lora_experiment.cpp](lora_experiment.cpp).

### Fixed calendar

The weighted calendar assigns slots on a 15 s grid. Each Client keeps its initial SF for the whole run. Use
the smallest SF whose threshold is at least 3 dB below its mean SNR, with SF10 as the upper bound, then add
the configured SF steps and cap again at SF10. Before the run, compute `step[p] = period[p]^w` and
`turn[p] = step[p] × (p+1)/N` for zero-based registry position `p`. In each frame, sort Clients by ascending
`(turn, p)`. Visit each once. Append a slot if it fits and increase that Client's turn by its step, leaving
other turns unchanged. The equal-slot arm packs consecutive registry positions into groups and cycles over
those groups. The table builder uses periods, link classes and registry positions. Sampling phase and queue
state enter at the Client when it uses its slot. See `configureClient` in [environment.h](environment.h) and
`reset`, `weightedCalendar` and `append` in [v8_schedule.inc](v8_schedule.inc).

- A frame holds at most 32 slots. A scheduled DATA packet is 81 B for the 32 B record. Each fixed slot is
  DATA airtime at its assigned SF plus 140 ms. That allowance consists of 60 ms launch, 40 ms seal/open
  budget, 20 ms sink time and 20 ms retune time. The packet airtime is calculated by
  [The LoRa link](../../../docs/research/README.md#the-lora-link).
- Each frame reserves the airtime of a 115 B SF9 sync, 615.424 ms. Also reserve 60 ms for sync launch, 340
  ms after sync for verification and guard, 400 ms at the tail and 220 ms to prepare control. On the stable
  grid the first DATA slot begins 955.424 ms after the frame start on both sync and non-sync frames. The
  windows stay at their assigned offsets when a slot is unused. Scheduled reception is accepted 60 ms after
  DATA ends if reception and sink processing finish before the end of the run or a Gateway restart. See
  `slotUs` and `calendarUs` in [beacon_frame.h](../../../src/common/protocol/beacon_frame.h) and `data` and
  `frame` in [v8_schedule.inc](v8_schedule.inc).
- The first calendar frame begins 15.160 s after the Gateway starts. Attempt a sync every `S(615.424 ms)`
  frames, starting at the first frame. The spacing function `S` is defined below. The DATA calendar runs
  each frame. A Client can use a slot when it hears the first sync. It can also use the time reference from
  a previous sync in the same Gateway session and Client boot while the reference is under 1 h old and
  within the timing tolerance of 80 ms plus 100 ppm of the interval since the sync. The stable study has
  zero launch jitter and zero clock drift. See `reset`, `frame`, `hearBeacon` and `fixedAnchor` in
  [v8_schedule.inc](v8_schedule.inc) and `kRestartHoldUs` and `kBeaconAnchorLifetimeUs` and
  `beaconToleranceUs` in [beacon_frame.h](../../../src/common/protocol/beacon_frame.h) and
  [multiclient_protocol.h](../../../src/common/protocol/multiclient_protocol.h).
- Pick the newest pending record at slot start minus 40 ms. A record gets at most one original send plus the
  configured number of blind repeats. It can be replaced by a newer sample. A repeat needs at least
  `S(airtime)` frames since the last send by that Client. If that spacing exceeds one frame, a periodic
  Client also requires `launch time + (spacing - 1) × 15 s <= next sample time`. This protects the next
  sample's airtime. The fixed table builder has no sampling phase input. The periodic Client uses its own
  next generation time for repeat admission. Each attempt still needs actual airtime credit. See `data` and
  `spareAirtime` in [v8_schedule.inc](v8_schedule.inc).

The winning fixed-calendar settings below are from `FROZEN_SETTINGS` and `options_for` in
[v9_study.py](../../v9_study.py). The two 2% cells are also listed for the independent comparison.
Newest-first queue ordering is off in all seven cells. The stable cells use a one-record queue.

| Clients | Limit | Power `w` | Extra SF steps | Blind repeats | Sync interval, frames |
|---:|---:|---:|---:|---:|---:|
| 64 | 1% | 1 | 0 | 2 | 5 |
| 64 | 2% | 1 | 0 | 2 | 3 |
| 64 | None | 1 | 0 | 2 | 1 |
| 128 | 0.5% | 0.5 | 0 | 2 | 10 |
| 128 | 1% | 0.5 | 0 | 2 | 5 |
| 128 | 2% | 0.5 | 0 | 2 | 3 |
| 128 | None | 0.5 | 0 | 2 | 1 |

### Adaptive search and feedback

Use the v9 frame and packet sizes in [Sections 4 and 5](../../../docs/research/README.md#4-system-model).
The first frame starts after the larger of 15.160 s and `min(32, S(full Beacon)) × 7.5 s`. Initialize all
Client history timestamps, counters, missed-sample estimate, flags and Gateway turn to zero. The
reporting-rate prior is 0.05 per frame and the delivery prior is 230/255. The initial link state has SNR and
bias zero, invalid SNR history and SF9. A hint stores the next due frame only when its value is in 1–254.
Use positive sequence deltas below 32768 between accepted records of the same stream to estimate the rate.
Divide the delta by elapsed announced due frames when both are available, else by elapsed reception frames.
Clamp a valid estimate to `[1/65536, 16]` reports per frame. The first valid two-hint estimate replaces the
prior. Other valid estimates use 0.25 gain. See `reset` and `data` in [v8_schedule.inc](v8_schedule.inc) and
`Client`, `Link`, `poll` and `sample` in
[demand_schedule.h](../../../src/common/protocol/demand_schedule.h).

For each candidate, reserve the previous table's ACK bitmap and the first 31 accepted open-slot receptions
at most. The bitmap is included when the previous feedback frame is within 255 frames. Open successes beyond
the cap can be delivered but get no ACK. Collect at most one echo candidate per unconfirmed Client, scanning
table feedback first, then open feedback. Transmit up to six echoes, or at most one if any Client has waited
more than 16 Beacons. Choose the least recently echoed first and preserve scan order on ties. Candidate
packing keeps this feedback fixed and uses the remaining bytes for the table. It rejects candidates that
cannot fit a single entry. See `spanBeacon`, `openPart` in [v8_schedule.inc](v8_schedule.inc), and
`echoLimit`, `beaconBytes` and `Builder::start` in
[span_schedule.h](../../../src/common/protocol/span_schedule.h).

1. Generate candidates in the order 2 through 16 frames, then 18 through 32 in steps of two. For a candidate
   without a pause, compute the largest Beacon table-bit budget within 237 B whose planned Beacon spacing is
   no greater than the candidate span. Start at 1024 table bits and subtract eight until a budget passes.
   Reject the candidate if the budget falls below 10 bits. Then increase by one bit at a time until an
   additional bit fails or the budget reaches 1024 bits. Use the corresponding maximum Beacon airtime for
   first-frame slot packing. Try non-repeating entries first. Stop this pass at a complete candidate. When
   the pass finds none, also try a 32-frame candidate with a pacing pause. Make a second pass allowing
   repeats if there is still no complete table. The second pass has the same stopping and pause rules. A
   paused candidate may use all bytes left by the packet size limit. See `Builder::build` and
   `Builder::start` in [span_schedule.h](../../../src/common/protocol/span_schedule.h).
2. Assign a single slot in the earliest feasible frame to each Client whose wait exceeds 16 Beacons. Then
   fill frames in order from due probes and announced samples. Initially, a due probe is eligible from
   offset zero. An announced sample is eligible from its predicted offset. An insertion must fit every
   occurrence of its entry, including the two reserved open slots, the 64-entry, 32-slots-per-frame and
   128-slots-per-span caps, and the Client's spacing from its previous assumed or observed send and from its
   other slots. When repeats are enabled, try a repeating entry first for a Client with an announcement. Its
   interval is the larger of the Client spacing and the ceiling of estimated period in frames minus 0.1
   frame. Fall back to a single slot if the repeated entry cannot fit. After placement, advance the due time
   by whole estimated periods, rounded to the nearest integer frame, to the first predicted sample after the
   last occurrence. Preserve the sample phase when serving an overdue Client. Count a candidate as complete
   if it places the initial overdue Clients and leaves no unplaced due candidate in its final frame. See
   `Builder::known`, `put`, `place`, `placeFirst` and `served` in
   [span_schedule.h](../../../src/common/protocol/span_schedule.h).
3. Sort candidates by tier, numerical index, elapsed Beacons since last poll, and then registry position.
   The first three keys descend and the last ascends. The tiers in decreasing order are overdue, due silent
   probe, positive index, and zero index. A Client is silent after at least two unanswered polls and two
   expected misses. Its probe is due when frames since last poll reach 15% of frames since last answer.
   Initial expected misses accumulate using estimated rate times elapsed frames. With a due hint, count at
   least one expected miss on the first due failure. An answer clears the miss counters. Due polls and
   answers update delivery via integer division by 8 of seven times its current numerator plus 259 on an
   answer or zero on failure. See `poll`, `priority` and `before` in
   [demand_schedule.h](../../../src/common/protocol/demand_schedule.h).
4. With age `A` in frames since last new reception, use `A = frame + 1` for a Client never heard. Let `g` be
   frames since its last poll, `r` its rate and `d` its delivery estimate. With a hint, `q` is 1 when due
   and 0 otherwise. Without a hint, use `q = 1 - exp(-r*g)`. For a due hint, `z = min(A, frame - next_due)`.
   Otherwise set `u = min(A, g)`, then use `z = min(A, 1/r - u/expm1(r*u))` when `r*u > 0.001`, or `z = u/2`
   otherwise. The index is `sqrt(r) × q × d × (A² - z²)`. A Client already placed in the candidate is
   evaluated with `sqrt(r) × d` for another due slot in that span. See `priority` in
   [demand_schedule.h](../../../src/common/protocol/demand_schedule.h) and `Builder::known` in
   [span_schedule.h](../../../src/common/protocol/span_schedule.h).
5. Take a complete candidate of at most eight frames when found. Otherwise maximize
   `known slots / max(span, S(actual candidate Beacon))²`, retaining the earlier candidate on a tie. Count
   repeated occurrences as slots. Rebuild the winner, then fill spare space with one slot per eligible
   Client without a due hint, then with older records in frame order and registry order rotated by the
   current frame number, then with single probes for unplaced silent Clients if there is no pause. Give
   those probes to the Clients with longest time since last poll first, with registry position breaking
   ties. Stably sort the final entries by starting offset and expand them frame by frame. See
   `Builder::build`, `others`, `older`, `probe` and `forEachSlot` in
   [span_schedule.h](../../../src/common/protocol/span_schedule.h).

The Gateway records an assumed send on an unanswered due table poll unless the slot was for older records.
It records an observed send on an answer or a decoded open packet. The v9 link rule smooths SNR with 0.25
gain and starts with the first observed value. A received DATA decreases bias by 0.05 dB. Before that
decrease it charges at most two due misses from the same boot, at 0.1 dB per miss, or 0.45 dB if the filled
table was complete or the span exceeded two frames. Clamp bias to [−1, 8] dB. Pick the first SF whose
threshold fits smoothed SNR minus bias, with an extra 1.5 dB margin to lower SF. Between answers, add one SF
per two due misses up to SF10. Silent and unheard Clients use the last SF (initially SF9), except every
third unanswered poll uses SF10. See `spanFrame` and `data` in [v8_schedule.inc](v8_schedule.inc),
`linkAnswer` and `linkSf` in [demand_schedule.h](../../../src/common/protocol/demand_schedule.h), and
`timeIsFree` and `linkParams` in [span_schedule.h](../../../src/common/protocol/span_schedule.h).

Open slots at SF9 are packed from the frame end, at most 32 including two reserved slots. A Client that
heard the current Beacon uses them only when it has no slot in this or a later frame of the span. With `j`
consecutive stretches between heard Beacons with an unacknowledged open attempt, draw a wait of 0 through
`2^min(j,3)-1` frames on each new record, then choose uniformly from the open slots. A Client that missed
the Beacon can use only the two reserved slots without a random frame wait. It needs confirmation, a last
heard span longer than two frames, the current session and a timing reference no more than 480 s old. A
pause or at least two contenders in one slot causes loss, but any sent packet still consumes airtime. Each
record can be sent at most once between heard Beacons. Before confirmation, table and open sends have
separate timers, waiting `(2^min(attempt_index,4) - 0.5)` frames after a send, counting the first attempt in
each slot class as index zero. A matching acknowledged echo confirms the Client. See `choose`, `data`,
`spanBeacon` and `openPart` in [v8_schedule.inc](v8_schedule.inc).

With `rescue=1` (wire v10) and `rescue=3` (wire v11), the initial hold uses the
full airtime spacing of the longest Beacon, even at a limit that makes the
spacing longer than 32 frames. An open attempt needs a sample when the Client
plans the slot. The Client selects the record again and checks airtime at
launch. Table attempts also read the queue at launch. For a reserved SF9 slot
the 480 s limit applies to the end of the chosen launch window, measured from
the start of the last heard Beacon. Loss of a time reference clears pending
attempts. A Client reset also clears the open retry count. Rules 0 and 2 never
were firmware and keep the earlier launch, where the Client selects the record
40 ms before the launch and checks airtime for an open slot at the first open
slot. Records of `rescue=1` before this correction used that launch too. The
model uses ideal radios and omits the firmware's periodic restart of a silent
radio.

### Credit and launch

For a limited transmitter use a token bucket initially empty. A limit of fraction `d` gives `L = 3600*d`
seconds of airtime per hour. Set burst capacity `B` to the role's longest modeled packet plus the 2 s
watchdog reserve. For both scheduled arms and ALOHA, the Gateway uses the 237 B SF9 maximum of 1.168384 s
and the Client uses the 81 B SF10 maximum of 0.862208 s. Refill at `r = (L - B) / 3600.36` airtime seconds
per elapsed second. The extra 0.36 s in the denominator allows 100 ppm for the clock. The engine stores
airtimes in integer microseconds and rounds available credit down. Use `S(a) = max(1, ceil(a / (r*T)))` for
airtime `a` and the arm's frame duration `T`. Without a limit the spacing is one frame and the airtime
account permits each non-overlapping send. See `clientBurst`, `gatewayBurst` and `paceOf` in
[lora_experiment.cpp](lora_experiment.cpp), `refillWindow` in
[airtime_accountant.h](../../../src/common/radio/airtime_accountant.h), and `Pacer::spacingFrames` in
[demand_schedule.h](../../../src/common/protocol/demand_schedule.h).

- A scheduled Gateway checks available credit at the frame start before trying a Beacon. Adaptive also waits
  for the span to end and for the spacing of the previous completed Beacon. A fixed calendar tries on its
  sync cadence. A scheduled Client prechecks when launching DATA, after any repeat eligibility check.
  Adaptive open traffic also checks spacing from the Client's last actual send and credit at the open-window
  start before choosing a slot. These prechecks reserve no tokens. See `sendBeacon`, `spanFrame`, `frame`,
  `data` and `openPart` in [v8_schedule.inc](v8_schedule.inc).
- ALOHA Clients check credit only for the attempted send. Plain ALOHA uses no Gateway sync. Slotted ALOHA
  tries a 115 B sync every `S(615.424 ms)` frames and applies the same credit check. See `Aloha::run`,
  `sync` and `launch` in [lora_experiment.cpp](lora_experiment.cpp).
- At every actual launch, require at least nominal airtime plus 2 s credit. Charge that amount at launch,
  then refund its excess over the airtime sent when the packet ends or is interrupted. A failed admission
  sends nothing. Scheduled launch offsets are in [0, 60 ms), and DATA end times are in [−80 ms, +80 ms)
  around the nominal end. With zero jitter and drift the stable cells use nominal launch times. See `transmit`
  and `Environment::launch` in [lora_experiment.cpp](lora_experiment.cpp),
  `AirtimeAccountant::reserveFrame`, `admit` and `settle` in
  [airtime_accountant.cpp](../../../src/common/radio/airtime_accountant.cpp), and `receiveWindow` in
  [multiclient_protocol.cpp](../../../src/common/protocol/multiclient_protocol.cpp).

## Outputs and metrics

Counts and rates start after the warm-up. An empty cell means not
applicable, never zero.

### Output columns

| `run.csv`, in file order | Meaning |
|---|---|
| `evidence`, `engine_version`, `scenario_hash`, `seed`, `sf_policy`, `access`, `clients`, `hours` | Identity of the run |
| `generated`, `offered_samples_per_h`, `offered_bytes_per_h` | Samples of the measured time |
| `delivered_distinct`, `app_delivery_ratio` | Samples accepted at least once, and their share |
| `data_tx`, `data_rx_ok`, `pdr` | DATA packets sent, accepted, and the ratio |
| `goodput_bytes_per_h` | Bytes of distinct samples |
| `first_attempt_success`, `retx_per_delivery`, `retx_airtime_share` | First-attempt acceptance, repeat attempts per delivery, their share of DATA airtime. Denominator follows the chosen format. |
| `gap_p50_s`, `gap_p95_s`, `gap_p99_s`, `gap_max_s` | Time between distinct deliveries of a Client, pooled over Clients |
| `aoi_mean_s`, `aoi_norm_mean`, `peak_aoi_mean_s`, `aoi_max_s` | Age of the newest accepted sample: time mean, the same divided by the period, mean just before a delivery, maximum |
| `deadline_miss_ratio`, `time_over_deadline` | Samples not delivered in time, share of time with an age above the deadline |
| `jain_delivery`, `jain_norm_aoi` | Jain index over Clients |
| `starved_clients` | Clients with ten periods without a delivery, window edges included |
| `first_delivery_mean_s`, `first_delivery_max_s` | From the start, boot hold included |
| `restart_recovery_mean_s`, `restart_recovery_max_s` | From a restart to the next delivery, observed recoveries only |
| `sf_changes_per_client_h`, `sf_settle_mean_s` | Applied SF changes, time of the last one |
| `gw_tx_s_per_h`, `client_tx_s_per_h_mean`, `client_tx_s_per_h_max` | Transmit time |
| `reserved_unused_s_per_h` | Reserved minus used airtime, both roles |
| `frames_sent_per_h`, `frames_deferred_per_h` | Beacons sent, frames refused by the airtime accountant |
| `energy_client_mj_per_h` | From the energy inputs. A scheduled Client counts as receiving when it does not send. |
| `select_us_mean`, `select_us_max` | Host time of one selection |
| `state_bytes`, `wall_s` | Scheduler state, host time of the run |
| `feasible` | 0 when the firmware would refuse the network at start |

`clients.csv` columns: `seed`, `sf_policy`, `access`, `client`,
`period_s`, `deadline_s`, `final_sf`, `generated`, `delivered_distinct`,
`app_delivery_ratio`, `aoi_mean_s`, `aoi_norm_mean`, `peak_aoi_mean_s`,
`deadline_miss_ratio`, `gap_max_s`, `first_delivery_s`, `sf_changes`,
`tx_s_per_h`.

### Extra files

`live.csv` leaves out the absent Clients: `live_aoi_norm_mean`,
`live_age_p95_norm` over all their time, `live_gap_max_s` with both window
edges, `live_delivery_ratio`, and `absent_position_share`, the share of
polls that absent Clients got.

`silence.csv` describes an absence that ends: `others_age_during_norm` and
`others_age_after_norm` for the Clients that stay, over the absence and an
equally long time after it, `return_delay_mean_s` and `return_delay_max_s`
to the first delivery, `clients_not_returned`, and `live_silent_share`, the
share of decisions in which `FRESHNESS_SILENT_LIMIT` takes a live Client for
an absent one.
