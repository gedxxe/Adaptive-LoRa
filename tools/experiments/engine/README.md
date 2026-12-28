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
| `clock_drift_ppm`, `timing_jitter_us` | 0 to 500, and 0 to 100000 (standard deviation of the launch time) | `0`, `0` |
| `gateway_restarts`, `client_restarts` | `none` or `at:<h>,<h>`, `none` or `rate:<per Client per day>` | `none` |
| `absent_clients` | `none`, `<count>:<start h>` or `<count>:<start h>:<return h>`. The seed draws the Clients. They stay registered, but no packet passes. A returned Client boots again and needs `client_restarts` `none`. | `none` |
| `machine_power` | `none` or `<groups>:<share>:<mean h on>:<mean h off>:<boot spread s>`. Clients of a group lose power together, each length is 0.5 to 1.5 times its mean, and a returned Client boots again. Writes `power.csv`. | `none` |
| `tx_watchdog_reserve` | `1` keeps the 2 s of the TX watchdog free at every frame and packet admission, as the firmware does | `0` |
| `aloha_delay_max_s` | Upper bound on uniform wait before each ALOHA attempt, from sample generation for the first one, in seconds. `period` uses each Client's configured period and `0` sends on generation. | `period` |
| `aloha_sends`, `aloha_gap_s` | Sends of each sample, 1 to 16, and the seconds from one send to the next, 1 to 86400. Each send has its own random wait. A newer sample replaces the ones that are left. `ALOHA` only. | `1`, `60` |
| `aloha_slotted` | `1` adds the paced sync Beacon of `FIXED_TDMA`. A Client that has heard one within an hour starts its packets on a common grid of slots, the others send without slots. No ACK. `ALOHA` only. | `0` |
| `aloha_sf`, `capture_db` | 7 to 10, and the capture margin | Largest SF any Client needs, `6` |
| `fixed_repeats` | 0 to 15. A Client repeats its sample in up to this many of its next own slots, without an ACK. A newer sample replaces it. At an airtime limit the Client repeats only if the limit then also allows its next periodic sample. `FIXED_TDMA` only. | `0` |
| `fixed_weight` | 0 to 1. A Client gets slots in proportion to its report period to the power of minus this value, 0.5 for the square root. 0 gives all Clients the same number. `FIXED_TDMA` only. | `0` |
| `fixed_phase` | `1` gives the calendar each sampling time before the run. Each slot goes to the sample that waits longest in periods, then to repeats. `FIXED_TDMA` with periodic traffic only, without `v8_fixed_gated`. | `0` |
| `fixed_link_step` | 0 to 3. SF steps added to the lowest SF that has 3 dB of margin on the initial link, up to SF10. `FIXED_LINK` only. | `0` |
| `energy_tx_ma`, `energy_rx_ma`, `energy_v`, `energy_source` | Currents, voltage and their citation. There are no default values. | Empty |
| `frame_format` | `v9` (span table), `v8` (Beacon and DATA) or `handshake` (earlier-format model baseline) | `handshake` |
| `v8_fixed_gated` | `1` limits fixed TDMA to frames with a received sync Beacon. Either fixed arm can send in the first accepted sync frame. By default the calendar runs every 15 s. Unlimited Clients can use a valid time reference after a missed sync. Airtime-limited Clients pause until the next accepted sync after any missed scheduled sync. Requires wire v8 and `FIXED_TDMA`. | `0` |
| `v9_frames_min`, `v9_frames_max` | Set the wire-v9 table span bounds between 1 and 32 frames. Idle frames after the table can extend the Beacon interval. | `2`, `32` |
| `v9_repeat` | `0` gives each table entry only one slot, without repeats in later frames of the span. | `1` |
| `v9_order` | `index` uses the age index. `request` orders known due samples by due time and other Clients by revisit wait. Both prioritize forced service. | `index` |
| `v9_open` | `0` disables open access while retaining the two reserved slots in the layout. | `1` |
| `paced_duty` | `1` uses integer token-bucket duty accounting. | `0` |
| `v8_next_hint`, `v8_pacing` | `0` or `1`. Enable the next-sample hint and Beacon pacing under a Gateway duty limit, respectively. Wire v8 only. | `1`, `1` |
| `v8_outer_loop` | `0` removes the OUTER_LOOP threshold correction based on unanswered due polls followed by DATA from the same boot. Wire v8 only. | `1` |
| `v8_threshold_error` | Signed dB added to the Gateway's assumed DATA SNR thresholds for OUTER_LOOP. The model's packet decoding and fixed SF assignments use their original thresholds. Wire v8 only. | `0` |
| `queue_depth`, `keep_sample` | Queue depth 0 to 64 and retain samples across Client resets (`0` or `1`). Depth 0 keeps only the latest sample. A positive depth uses a FIFO and rejects new samples when full. | `0`, `0` |
| `newest_first` | `1` sends the newest record of the queue first and then the older ones. Repeats come after all records that were never sent, and a record that waits only for a repeat makes room when the queue is full. With `0`, `ALOHA` has no queue. `ALOHA`, `FIXED_TDMA` and wire v9, needs `queue_depth`. | `0` |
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

Use `frame_format=v9`, ADAPTIVE and OUTER_LOOP for the current Adaptive rule.
The engine accepts only the adaptive access rule in v9. The firmware's v9 Rotation Mode is exercised on the host.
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

## X2 exploration switches

These v9 scenario keys default to `0`. Run the documented engine build, then
`python -m tools.experiments.engine.x2_explore .pio/engine/span .pio/x2 ARM GROUP`.
Groups are `drift`, `poisson` and `plane`. The driver accepts seeds 1 to 20
and uses the study's frozen calendar settings for the `calendar` arm.

| Key | Effect at `1` |
| --- | --- |
| `v9_diagnostics` | Writes `v9_diagnostics.csv` with zero-based Client indices. The perfect immediate-delivery source floor and gap terms use uninterrupted wall time, as in the X2 cases. |
| `v9_beacon_oracle` | Overrides the physical Beacon decode and extra control loss. Power, session and timing checks still apply. |
| `v9_data_oracle` | Uses the SF10 DATA decode curve with the same random draw and the scheduled SF's airtime. |
| `v9_rescue_beacon` | When a previously heard peer has SNR below −10.5 dB and at least two unanswered due polls, try an SF10 Beacon 200 ms after the regular launch. At least four Beacon turns separate rescues. The Gateway account uses the SF10 burst ceiling. The model assumes the Clients can switch to the second listening window. |
| `v9_fast_open` | Adds one Beacon bit. Once at least two peers and at least one eighth of the registry, rounded down, have advertised no hint, use up to 75% of the ordinary open area for SF7. A Client that heard the Beacon at or above −5 dB can use this pool. At least one ordinary SF9 slot and both reserved SF9 slots remain. At `2`, carries three bits and distributes ordinary slots in proportion to the learned rates of peers with and without a strong reported link. |
| `v9_defer_irregular` | Skips an optional tier-1 poll after a no-hint DATA when fewer than 0.7 samples are expected since the last poll. |

The oracles test mechanisms at fixed nominal airtime. The candidate switches
model changes for exploration. They do not implement a new Beacon codec or
radio receive state machine.

## Model assumptions

- **Decoding.** Probability `1 / (1 + exp((threshold − SNR) / 0.75))` with
  thresholds −7.5, −10, −12.5 and −15 dB for SF7 to SF10. The curve is not
  fitted to measurements. Shadowing is Gaussian with 1 dB, one draw for each
  Client and frame. Links are symmetric.
- **Interference.** Only the `loss`, `control_loss` and `blockage` inputs.
  There is no second network.
- **ALOHA.** Two overlapping packets are both lost unless one is stronger by
  the capture margin.
- **Random numbers.** Each purpose has its own stream, keyed by seed,
  Client and frame. All policies of a seed see the same samples and the
  same decode draws.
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
- **Not modeled.** Cryptographic time, radio retune, flash storage and
  security backoff. Signed and encrypted packets count with their full size.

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
