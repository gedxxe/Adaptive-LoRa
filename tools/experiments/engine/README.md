# LoRa experiment engine

Evidence class `MODEL`. The engine simulates one single-radio Gateway and
its registered Clients. It links the production calendar, packet airtime,
airtime accountant, retry masks, selection and ADR rules. The modeled
channel, traffic, timing and power inputs are described below. On-air
delivery, timing and energy are NOT MEASURED.
[Experiment contract](../../../docs/research/experiments/CONTRACT.md)

## Build and run

From the repository root, build with MinGW g++ 6.3.0 or a compatible
compiler. The caller creates the output directory.

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -Iinclude -Isrc \
    tools/experiments/engine/lora_experiment.cpp src/app/adr_policy.cpp \
    src/common/protocol/freshness_scheduler.cpp src/common/protocol/multiclient_protocol.cpp \
    src/common/protocol/frame_codec.cpp src/common/radio/airtime_accountant.cpp -o lora_experiment
mkdir output
./lora_experiment --scenario scenario.txt --sf-policy FIXED_LINK --access ROTATION --seed 1 --out output
./lora_experiment --list
./lora_experiment --header
```

`--header` prints the `run.csv` header followed by the `clients.csv`
header. `--list` prints each policy and its class. A run accepts an unsigned
64-bit decimal seed. It writes `run.csv`, `clients.csv` and, for `trace=1`,
`frames.csv` in the output directory. Success returns 0. An invalid option,
scenario key or value returns 2 with one diagnostic on stderr. Output or
internal errors return 1. The scenario hash is the 16-digit hexadecimal
FNV-1a-64 hash of the input bytes, including comments and line endings.
The framework separately assigns the run identity from source, scenario,
policies and seed. [Contract](../../../docs/research/experiments/CONTRACT.md#determinism-resumability-manifests)

## Scenario file

Enter one `key=value` per line. Surrounding spaces are permitted and `#`
starts a comment. Numeric fields must be finite decimal values. Clients,
payload lengths, the duty parts per million, `aloha_sf` and `trace` are
integers. Seconds used for positive source intervals have a 1 µs numerical
floor. Seconds and hours in the table describe modeled time.

| Key | Values and interpretation | Default |
|---|---|---|
| `clients` | 1–128 registered Clients | `16` |
| `profile` | `US_FCC_15_249`, `ID_920_923` or `MODEL_DUTY` | `US_FCC_15_249` |
| `model_duty_ppm` | 1–1000000 for both roles over 3600 s, accepted with `MODEL_DUTY` only. Model-only budget, not a regulation. | `10000` |
| `hours` | 1–720 h, inclusive | `24` |
| `warmup_fraction` | 0–0.5 of the horizon | `0.2` |
| `traffic` | `periodic`, `poisson` or `bursty` | `periodic` |
| `period_mix` | `fixed:<s>`, `two_class:<fast_s>:<slow_s>:<fast_share>` or `log_uniform:<min_s>:<max_s>`. Positive periods in ascending order and shares in [0, 1]. | `fixed:300` |
| `burst_rate_factor` | At least 1. Multiplier of the off-state rate `1 / period_s`. | Explicit for `bursty` |
| `burst_on_s`, `burst_off_s` | Positive mean holding times of the two MMPP states, in s. | Explicit for `bursty` |
| `deadline_factor` | Positive multiple of a Client's period. | `2.0` |
| `deadline_mix` | `classes:<f1>:<f2>:<share1>`. Positive factors and a share in [0, 1]. Replaces the common deadline factor. | Empty |
| `payload` | `fixed:<B>` or `uniform:<min>:<max>`. Integer lengths in [1, `payload_ceiling`]. | `fixed:32` |
| `payload_ceiling` | 1–64 B. Supply a compatible `payload` when lowering the ceiling below the default payload length. | `32` |
| `rf` | `homogeneous:<margin_db>` relative to the SF7 threshold, or `sf_mix:<p7>:<p8>:<p9>:<p10>`. Probabilities in [0, 1] sum to one within 1e-9. | `sf_mix:0.4:0.3:0.2:0.1` |
| `link_dynamics` | `static` or `random_walk:<sigma_db_per_sqrt_h>`, with nonnegative sigma. | `static` |
| `loss` | `independent` or `gilbert:<p_good_to_bad>:<p_bad_to_good>:<bad_extra_db>`. Probabilities in [0, 1] per lattice frame with nonnegative extra attenuation. | `independent` |
| `blockage` | `none`, `temporary:<rate_per_h>:<mean_s>:<depth_db>` or `prolonged:<start_h>:<duration_h>:<share_clients>:<depth_db>`. Nonnegative rate, start and depth, positive durations and a share in [0, 1]. | `none` |
| `control_loss` | Extra independent decode loss, 0–0.9, for Beacon, Grant and ACK bitmaps. | `0` |
| `clock_drift_ppm` | 0–500 ppm relative Client drift. | `0` |
| `timing_jitter_us` | 0–100000 µs Gaussian TX launch sigma. | `0` |
| `gateway_restarts` | `none` or `at:<h1>,<h2>,...` with nonnegative times in h from start. Coincident times coalesce. | `none` |
| `client_restarts` | `none` or `rate:<per_client_per_day>` with a nonnegative rate. | `none` |
| `aloha_sf` | 7–10. Explicit common ALOHA DATA SF. | Network maximum of the fixed SF choices |
| `capture_db` | Nonnegative capture margin in dB. | `6` |
| `energy_tx_ma`, `energy_rx_ma` | Nonnegative modeled Client TX and RX currents, in mA. | Empty |
| `energy_v` | Positive modeled Client supply voltage, in V. | Empty |
| `energy_source` | Nonempty citation for the supplied voltage and currents. Kept in the input and covered by the scenario hash. | Empty |
| `trace` | `0` or `1`. | `0` |

The contract names the three MMPP parameters and leaves their defaults
unspecified. `traffic=bursty` requires their values. RF attenuation and
margin entries are bounded by the finite float range used by the ADR
interface. The parser checks deadline and energy products for finite
representation. [Contract](../../../docs/research/experiments/CONTRACT.md#scenario-keys)

## SF policies

| Policy | Class | Behavior |
|---|---|---|
| `FIXED_SF7`, `FIXED_SF8`, `FIXED_SF9`, `FIXED_SF10` | `adapted` | Each variant constrains every DATA slot to its named SF while keeping the selected access policy. A faithful reproduction of a reference fixed-PHY system would need its modulation, packet sizes, power, channel and access rules. |
| `FIXED_LINK` | `adapted` | Each Client takes the lowest DATA SF with at least 3 dB modeled margin at startup and keeps it, falling back to SF10 when no supported SF meets the target. A faithful reference implementation would need its measured or specified startup link estimate, thresholds, margin and fallback. |
| `LEGACY`, `MARGIN_EWMA`, `MARGIN_KALMAN` | `production` | Start at SF7 and call the production policy over the modeled opportunities, SNR and receipt outcomes. The model runs the default ADR build options and caps Grant SF at the reserved profile. |

The SF-policy loop follows `secure_rotation_model.cpp`. It expires trials
on roster opportunities, applies reported receipts to the matching Client
boot, and calls idle resume and Request start on a first or resumed
Request. It reviews the classified outcome after the DATA and bitmap
rounds. The production policy owns the SF transition rules.
[ADR policy](../../../src/app/adr_policy.cpp) · [Earlier SF model](../../secure_rotation_model.cpp)

## Access policies

| Policy | Class | Behavior |
|---|---|---|
| `ROTATION` | `production` | Use `Rotation::select`. Advance its cursor when the Beacon completes on air. |
| `FRESHNESS` | `production` | Call `selectFreshness` with its production defaults. |
| `FR_ACK_EARLY` | `adapted` | End feedback after a completed cumulative bitmap accounts for every Grant entry. Silence gives no retry or receipt. |
| `FR_ACK_COMPACT` | `adapted` | Charge SF9 airtime for the accepted boot IDs only. Keep all four bitmap windows and full reservations. |
| `FR_GW_DUTY_RATIO` | `production` | Price squared-age gain per expected Gateway TX time when the duty budget binds. |
| `FR_GW_DUTY_LINEAR` | `production` | Use the same duty price with linear age gain for ranking and scoring. |
| `FR_COST` | `production` | Set `airtimeNormalized = true`. |
| `FR_NO_LEARN` | `production` | Set `learnDemand = false`. |
| `FR_UNIFORM` | `production` | Set `rateWeights = false`. |
| `FR_NO_REVISIT` | `production` | Set `revisitFactor = 255`, moving the forced-revisit threshold to 255 times the rotation sweep. |
| `FR_NO_GUARD` | `production` | Set `saturationGuard = false`. |
| `MAX_AGE` | `adapted` | Rank by time since the Gateway's last accepted DATA for each position. A faithful reproduction of a reference age policy would need its age state, source observability, cost model and decision epochs. |
| `EDF_DEADLINE` | `adapted` | Rank the smallest provisioned deadline minus time since last accepted DATA first. A faithful EDF reproduction would need each released job's absolute deadline, readiness, and a matching service and preemption model. |
| `MAX_NORM_AGE` | `adapted` | Rank the longest time since last accepted DATA divided by the configured period. A faithful reproduction of a reference normalized-age policy would need its exact age variable, weights, information state and service model. |
| `ALOHA` | `adapted` | Each new sample draws one attempt uniformly over the following configured period, on a common SF, with encrypted DATA airtime and no Request, Grant or feedback. A faithful reference implementation would need its arrival and packet-start laws, PHY and receiver assumptions, capture behavior and retry rules. |

The ranked policies break ties by registry position. Until the first
accepted DATA in a Gateway session, ranking age runs from that session's
first lattice point. They pass every position in ranked order to the
production `packInOrder` after resolving Request SFs. Each freshness
ablation changes one switch as in the previous model.
[Freshness selector](../../../src/common/protocol/freshness_scheduler.cpp) · [Earlier freshness model](../../freshness_model.cpp)

Scheduled access works with all eight SF policies on the same calendar.
ALOHA accepts the four fixed SF policies and `FIXED_LINK`. With fixed
choices its default SF is the largest choice across the network.
`aloha_sf` overrides that default. The Gateway listens at the common
SF. Two overlapping packets at that SF both lose capture unless the
stronger exceeds the other and meets `capture_db`. With multiple
overlaps a packet must meet that test against each overlapping packet.
Received SNR differences stand in for differences in power on the same
noise floor. A Client skips an attempt if its own transmitter is busy,
its sample's boot has ended, or its accountant cannot admit the packet.
The ALOHA baseline makes one attempt per sample without the scheduled
latest-value queue.

## Shared model

Each random purpose has a SplitMix stream keyed by seed and registry
position. Lattice-indexed draws are addressed by the global 15 s frame
number as well, so a deferral, dropped Request, restart or skipped retry
cannot consume another policy's samples or decode draws. Period classes,
deadline classes, SF mix labels and prolonged blockage membership use
independent per-Client draws. Periodic sources start at a uniform phase.
Poisson sources draw exponential intervals of mean `period_s`. Bursty
sources start off, switch at exponential intervals and use exponential
arrivals at the current state's rate. Payload lengths are drawn for each
generated sample, including samples which are never transmitted.
[Random stream reference](../../freshness_model.cpp)

| Modeled quantity | Rule |
|---|---|
| SF7–SF10 decode | Logistic probability `1 / (1 + exp((threshold - snr) / 0.75))`. Thresholds are −7.5, −10.0, −12.5 and −15.0 dB. The width and thresholds come from `secure_rotation_model.cpp`. |
| Base link | `homogeneous` uses the supplied margin at SF7. `sf_mix` gives the drawn SF a 3 dB starting margin, matching the `FIXED_LINK` rule. The base SNR is symmetric across directions. |
| Frame shadowing | Zero-mean Gaussian with 1 dB sigma, shared by packets on a Client link in a frame as in `freshness_model.cpp`. Distinct packet types and retry rounds use independent decode draws. ALOHA launch draws use their launch frame, including when a Client has several attempts in that frame. |
| Random walk | Add a zero-mean Gaussian increment with sigma `sigma_db_per_sqrt_h × sqrt(15 / 3600)` each lattice step after startup. |
| Gilbert loss | Start good and make one transition draw on each lattice step after startup. The bad state adds the configured attenuation. Independent mode uses the decode draws and frame shadowing. |
| Temporary blockage | Start blockages from a Poisson process. Durations are exponential and overlapping blockage intervals extend the active interval. Apply the depth when the lattice point lies in that interval. |
| Prolonged blockage | Apply the depth to the drawn Client subset from `start_h` through `duration_h`, sampled on the lattice. |

The thresholds, shadowing and capture assumptions are model inputs. The
engine uses the documented PHY, wire overhead and access-rule budgets.
[Earlier channel models](../../secure_rotation_model.cpp) · [Earlier freshness model](../../freshness_model.cpp) · [RF profiles](../../../include/regional_profiles.h)

### Scheduled calendar, launches and restarts

- The Gateway reserves `gatewayFrameTxUs` at each lattice point. A Client
  reserves `clientFrameTxUs` before transmitting its Request. The actual
  airtime for each packet goes through `AirtimeAccountant::admit`. The
  calendar uses the production payload ceilings and the SF10 Request
  boost. A budget below the worst-case reservation produces deferrals.
- The Client observes the Beacon and prepares a Request if it has a
  pending sample. The queue can replace that sample through the moment
  the Request launches. The Request freezes its sample identity and
  length through the turn. A bitmap confirming acceptance clears the
  committed sample if it is still pending. Newer queued samples survive
  the confirmation, and a Request that led to no DATA leaves the latest
  sample available for the next turn. [ERR-109](../../../docs/en/ERROR_LOG.md#err-109--a-latest-value-queue-delivered-a-sample-one-period-old)
- Nominal Request and Grant slots are relative to actual Beacon
  completion. Primary DATA and the retry calendar are relative to actual
  Grant completion. An ACK bitmap governs the retry mask, and missing
  one leaves the Client without that round's retry assignment.
- A Gateway launch uses its nominal slot plus Gaussian jitter. A Client
  launch adds `clock_drift_ppm × seconds_since_accepted_Beacon` µs to its
  jitter. Positive drift means a late Client clock. A launch succeeds for
  offsets in `[0, window)`, with `kLaunchUs` for Beacons, Requests and DATA
  and `kControlLaunchUs` for Grants and bitmaps. Negative offsets model
  early misses. Request and DATA reception also use `receiveWindow`.
- A decoded Beacon is subject to the production lattice check. For an
  anchored Client, the model predicts the new start from the last Beacon
  start plus the lattice gap adjusted for relative drift. An absolute
  error above `beaconToleranceUs(gap)` rejects that Beacon. This tolerance
  starts at `kBeaconToleranceUs` and adds the production 100 ppm allowance
  for the gap. The anchor expires after `kBeaconAnchorLifetimeUs` or when
  the Gateway session changes. [Calendar and windows](../../../src/common/protocol/multiclient_protocol.h)
- A Gateway restart cuts reception and TX at the configured instant.
  At the next lattice point its scheduler history, rotation cursor and
  ADR state are fresh. Each Client's restart times form a separate Poisson
  process. A Client restart cuts its TX, clears its pending sample,
  receipt and Beacon anchor, and invalidates its in-flight assignment.
  The production accountant charges a full active budget at power-on
  and at each restart. Scheduling resumes on the original lattice.
  [Airtime accountant](../../../src/common/radio/airtime_accountant.h)

The model processes application acceptance and record identity at DATA
completion. It uses wire airtime and launch windows for authenticated
frames. Cryptographic execution, provisioning, session security backoff,
radio retune and application persistence are outside this model.

## Outputs and metrics

`run.csv` has one row and `clients.csv` has one row per registered ID.
Rates use observed hours after warm-up. Generation and app-delivery
counts use the generated cohort in `[warmup, end)`. A delivery of a
pre-warm-up sample updates the receiver and the AoI without increasing
the measured cohort's delivered count. A sample unresolved when the run
ends contributes a deadline miss for this cohort. The engine stops
launches and receptions at the horizon.

The contract definitions are reproduced below.

```text
- A sample is delivered when the Gateway accepts DATA that carries it;
  a repeat of an already delivered sample is not distinct. Clients keep
  the newest value (`LATEST_VALUE` with the ERR-109 commit rule), so a
  superseded sample is never delivered.
- `pdr` = accepted DATA frames / DATA transmissions.
  `first_attempt_success` = deliveries in round 0 / granted Requests
  (ALOHA: first transmissions received / first transmissions).
- `aoi` is the age of the freshest delivered sample at the Gateway,
  integrated after warm-up; `peak_aoi` is the age just before each
  delivery; `aoi_norm` divides by the Client's period.
- `deadline_miss_ratio` = generated samples (after warm-up) not
  delivered within their deadline / generated samples;
  `time_over_deadline` = share of time the AoI exceeds the deadline.
- `starved_clients` = Clients without a delivery in any window of
  10 × their period after warm-up.
- `reserved_unused_s_per_h` = admitted worst-case frame TX minus actual TX
  of both roles.
- `energy_client_mj_per_h` is empty unless the scenario sets
  `energy_tx_ma`, `energy_rx_ma`, `energy_v` and `energy_source` (a
  citation); the engine never holds default currents.
- `state_bytes` = static scheduler state per Gateway (for example
  `sizeof(PositionHistory) × 128`).
- Empty cell = not applicable; never 0 for "not applicable".
```

| Columns | Calculation and scope |
|---|---|
| `evidence`, `engine_version`, `scenario_hash`, `seed`, `sf_policy`, `access`, `clients`, `hours` | `MODEL`, the engine release, scenario byte hash, run seed, selected policies, registry size and full duration. |
| `client`, `period_s`, `deadline_s`, `final_sf` | Registered Client ID, provisioned period and deadline, and last SF applied through a decoded Grant. Before a Grant, use the policy's initial SF. ALOHA uses its common SF. |
| `generated`, `delivered_distinct`, `app_delivery_ratio` | Cohort count, distinct accepted samples from that cohort before the end, and their ratio. Counts in the Client rows sum to the run counts. |
| `offered_samples_per_h`, `offered_bytes_per_h`, `goodput_bytes_per_h` | Generated samples, generated application bytes and distinct received application bytes from the measured cohort, per hour. |
| `data_tx`, `data_rx_ok`, `pdr` | DATA launches in the observation window and accepted frames from those launches. A duplicate accepted DATA frame contributes to PDR. |
| `first_attempt_success` | The scheduled denominator is the number of Request assignments in Grants sent during observation, including a Grant the Client misses. The numerator is accepted primary DATA for those assignments. ALOHA uses the launch cohort for both counts. |
| `retx_per_delivery`, `retx_airtime_share` | DATA launches in scheduled rounds 1–3 per distinct cohort delivery, and their actual TX time divided by all DATA TX time from observed launches. |
| `gap_p50_s`, `gap_p95_s`, `gap_p99_s`, `gap_max_s` | Nearest-rank percentiles and maximum of complete gaps between distinct deliveries in the window. Pool gaps across Clients for the run row. |
| `aoi_mean_s`, `aoi_norm_mean`, `peak_aoi_mean_s`, `aoi_max_s` | Integrate age exactly between distinct delivery times. A zero-time reference initializes age before the first real delivery. Use equal-Client means for age and normalized age, pool per-delivery peaks, and take the largest instantaneous age. A late ALOHA sample can count as delivered while the freshest generation time stays at the newer sample. |
| `deadline_miss_ratio`, `time_over_deadline` | The count of cohort misses divided by cohort size and the equal-Client mean of each Client's share of observation above its deadline. |
| `jain_delivery`, `jain_norm_aoi` | Jain index of the per-Client application delivery ratios and per-Client mean normalized ages. Exclude Clients with no cohort from delivery fairness. An all-zero vector has index 1 as equal outcomes. |
| `starved_clients` | Count Clients with at least one full 10-period interval without a distinct delivery. Include the observable intervals between the observation boundary and first or last delivery. |
| `first_delivery_s`, `first_delivery_mean_s`, `first_delivery_max_s` | Time from simulation start to the first distinct acceptance, including warm-up and airtime boot hold. Aggregate observed first deliveries. |
| `restart_recovery_mean_s`, `restart_recovery_max_s` | From a Gateway restart to the first distinct acceptance anywhere, or from a Client restart to that Client's first distinct acceptance. A subsequent restart of the same role instance or the end censors a pending recovery. Aggregate completed recoveries. |
| `sf_changes`, `sf_changes_per_client_h`, `sf_settle_mean_s` | Count changes in SF applied at a received Grant in the observation window. Divide the run count by Client-hours. The settle time is the time from start to the last observed SF change for adaptive Clients that delivered, with 0 for an SF which stayed at its initial setting. |
| `gw_tx_s_per_h`, `client_tx_s_per_h_mean`, `client_tx_s_per_h_max`, `tx_s_per_h` | Actual occupied TX time intersected with observation, for the Gateway and individual Clients or their mean and maximum. |
| `reserved_unused_s_per_h` | Sum unused airtime from each admitted reservation made during observation, including unused Requests, DATA and bitmap slots. ALOHA makes individual packet admissions. |
| `frames_sent_per_h`, `frames_deferred_per_h` | Completed Beacon frames and frame reservations rejected by the Gateway airtime accountant, counted at their lattice points. Timing misses have a separate trace field. |
| `energy_client_mj_per_h` | `V × (TX mA × TX s/h + RX mA × RX s/h)` averaged over Clients. Model a scheduled Client in RX for the observation time outside its TX. ALOHA Clients have TX energy only. |
| `select_us_mean`, `select_us_max`, `wall_s` | Host `steady_clock` time of scheduled selections and the simulation. On a coarse clock replay identical selector inputs in blocks of at least 200 calls covering at least two ticks. Mean and maximum then refer to per-call block averages. The full simulation time includes timing replay, trace writes and warm-up. |
| `state_bytes` | Static Gateway `PositionHistory` array for 128 positions, rotation cursor state and sent-turn counter. Ranked baselines also retain the array of last acceptance times. |
| `feasible` | 1 when production `scheduleFeasibility` accepts the network (profile, registry size, payload ceiling), else 0: the firmware refuses it at start. The run is still simulated and sends no frame. Always 1 for `ALOHA`. The runner excludes comparisons that involve a refused network. |

The optional trace gives one `MODEL` row per lattice point, including
warm-up, with a one-based `frame` and the lattice `time_s`. It records
roster size, Beacon launch, decoded Requests, granted Requests, DATA
launches, accepted DATA frames, distinct samples received, launch-window
misses and Gateway airtime deferrals. The scheduled trace also records
bitmap launches and post-warm-up bitmap transmit seconds. The
`accepted_grants` and `unconfirmed_grants` fields count post-warm-up
Grant entries with accepted DATA, and the subset without a Client success
receipt by the frame end. ALOHA events in a trace row belong
to the period of their actual start or completion. Scheduled-only cells
are blank there. Across identical inputs on one build all CSV data are
deterministic apart from the three host timing columns.

## Iteration 058 regression link

`MODEL` means over seeds 1–20 for 16 Clients, 24 h, `US_FCC_15_249`,
`periodic`, `two_class:60:900:0.2`, `sf_mix:0.4:0.3:0.2:0.1`, and
`FIXED_LINK` in iteration 059.

| Access | Iteration 059 `aoi_norm_mean` | Iteration 058 `mean_norm_age` |
|---|---:|---:|
| `ROTATION` | 0.8525 | 0.9586 |
| `FRESHNESS` | 0.6847 | 0.7866 |

The two means come from different model scopes. Iteration 058 uses a
fixed fast-class size, an 8–32 B length drawn per Client, 2–6 dB of
starting margin at each drawn SF, shared burst interference, and arrivals
processed at the lattice point. This engine draws per-Client classes,
uses 32 B sample payloads by default and a 3 dB starting margin for the
SF mix, applies the specified independent channel, processes arrivals
through Request time, and timestamps reception at the production slot's
completion. The seeds are paired within each model. The comparison is
reported without a numerical equality assertion.
[Iteration 058 summary](../../../logs/test/iteration-058-freshness-final-summary.csv) · [Engine tests](../../../logs/test/iteration-059-engine-tests.log)
