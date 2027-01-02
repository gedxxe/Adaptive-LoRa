# Physical measurement procedures

[Setup and field test](BENCH_RUNBOOK.md) · [RF profiles](RF_PROFILES.md) · [Research report](../research/README.md) · [Open work](../agents/STATE.md)

Use this page to choose a measurement, record the required evidence and
prepare the files the scorer reads. The procedures specify tests for
`BENCH` or, at a real site, `FIELD` evidence. Record NOT MEASURED for any
quantity the run does not measure.

| Procedure | Equipment | Possible with two boards, antennas and USB power |
|---|---|---|
| [P1](#p1-compare-the-group-selection-rules) Data age in Adaptive, Rotation and static TDMA Mode | Eight Clients and a test application | No |
| [P1, two boards](#two-board-conformance-test) Slots of a live Client among absent ones, and slot tables of the board against the host code | None | Slots: yes. Slot tables: yes, with `test_schedule_replay` on the host. |
| [P2](#p2-measure-energy-per-delivered-sample) Energy per accepted sample | Needs a power analyzer, or a current and a voltage probe | No |
| [P3](#p3-check-slot-timing) Slot timing | Needs a logic analyzer | Serial check only |
| [P4](#p4-measure-relative-clock-drift) Clock drift | None for an estimate, a common clock for a calibrated value | Yes, as an estimate |
| [P5](#p5-measure-restart-recovery) Restart recovery | None for the serial method | Yes |
| [P6](#p6-isolate-control-and-data-loss-with-attenuation) Control and DATA loss | Needs a step attenuator and shielded 50 Ω connections | No. Use the [field test](BENCH_RUNBOOK.md#run-the-field-test). |
| [P7](#p7-check-the-airtime-limit-and-faults) Airtime limit and faults | Needs an RF detector, a logic analyzer and a fault fixture | No |
| [RF validation](#rf-validation) | Needs a spectrum analyzer, attenuators and more | No |
| [Paired field trial](#industrial-trial) | Up to eight Clients and a permitted site | No |

## Rules for every measurement

1. Attach the antenna or a 50 Ω load before power and follow [Before powering a board](BENCH_RUNBOOK.md#before-powering-a-board).
   For a conducted test, connect 50 Ω attenuators and a termination before
   power, measure the path loss at the test frequency and check the power
   rating of every part.
2. Use one power path per board. Measuring probes and serial adapters must
   not feed a board. Do not burn eFuses or enable Secure Boot or flash
   encryption.
3. Use one commit, one set of build options and one credential generation
   in a run. Record the image hash, profile, positions, instruments,
   calibration, sample rates and temperature in the
   [run record](../../logs/test/RUN_RECORD_TEMPLATE.md).
4. Capture all boards with [`capture_bench.py`](BENCH_RUNBOOK.md#save-the-results)
   and keep raw files outside Git. Leave out incomplete spans at both ends.
5. Under `ID_920_923` wait for the airtime account after every reset.
   Budget about 347 s to earn a full Beacon and its reserve at 1 %. A full Beacon needs at least 135 s between starts, and an announced span can last up to 240 s. Start warm-up and workload after all boards may transmit.
   [Pattern](BENCH_RUNBOOK.md#what-a-duty-cycle-limited-test-looks-like)
6. Report failed and unfinished trials with the successful ones.

Serial lines used below. The Gateway lines `V11_BEACON_TX` with `result=sent`, `V11_DATA_RX`, `V11_SLOT`,
`V11_OPEN` and `APP_PAYLOAD` carry no `uptime_us`, so their time is known only from the capture journal.

| Line | Use |
|---|---|
| `V11_BEACON_TX` with `result=sent` | `frame_id`, `entries`, `slots`, `frames` and `airtime_us` of each Beacon |
| `V11_DATA_TX` with `result=started` | `uptime_us`, `frame_id`, `sequence` (the slot), `sf` and `toa_us` of each DATA of the Client |
| `V11_BEACON_RX` | A verified Beacon on the Client with `uptime_us`, `toa_us`, `rssi_dbm` and `snr_db` |
| `V11_DATA_RX` | An authenticated DATA on the Gateway with `rssi_dbm` and `snr_db`. The `result` is the answer of the application. |
| `V11_SLOT`, `V11_OPEN` | A table slot without valid DATA, and one summary of the open slots for each frame |
| `V11_ACK` | On the Client, for each sent DATA: `accepted`, `missing` or `unknown` |
| `APP_PAYLOAD` | Handover to the application on the Gateway |
| `SECURITY_TIMING`, `SECURITY_MEMORY` | Longest crypto, selection and radio setup times, free memory |
| `AIRTIME` | `tx_us`, `refused`, `frames_deferred`, `window_used_us` |

<a name="p1-compare-the-group-selection-rules"></a>

## P1. Compare Adaptive, Rotation and static TDMA Mode

Choose the two-board test for slot assignment and replay conformance, or
the eight-Client test to compare data age. Adaptive and Rotation Mode use
the same packet format and can send up to 64 entries per Beacon. In static
TDMA Mode the Sync is a Beacon without a slot table or acknowledgments.
Both roles use the same plan in flash.

| Mode | How the Gateway assigns slots |
|---|---|
| Rotation Mode | One slot per registered Client in turn, up to 64 per Beacon, including absent Clients |
| Adaptive Mode | Rarely assigns slots to silent Clients and fills free places with older records of live Clients |
| static TDMA Mode | Looks up the Client, time and spreading factor in the flash plan. The engine and recorded logs use the term calendar for this baseline. |

### Two-board conformance test

Use one Gateway and one live Client (ID 2) in a registry of 128 to measure
how often each mode serves the live Client with most registered Clients
absent. Replay the Adaptive Mode log to check whether the board chooses the
same slots as the host code.

| Item | Design |
|---|---|
| Factor | Mode of both board images: `heltec_wifi_lora_32_V3_secure` or `heltec_rotation` |
| Fixed | Commit, one generation with `clients=128`, 921.5 MHz, power, 32 B, antenna height and direction, supply. The Client makes a sample every 10 s (`interval_ms` 10,000), so its queue is full before the first Beacon. |
| Placement | Near: 3 to 5 m in view. Far: a place where the DATA SNR is at least 10 dB lower and the Client still receives most Beacons. |
| Length | At 1 %, allow about 347 s for a full Beacon's initial airtime wait. A span may take up to 240 s. Keep 120 complete spans from one session. Exclude the first 20 from the result. |
| Repeats | Four pairs of runs in the order Near, Far, Near, Far. Adaptive Mode goes first in pairs 1 and 4, so each place has one pair with each order of the modes. |
| Primary result | Table slots of the live Client for each counted Beacon, one difference for each pair |
| Prediction (`HOST_SM`) | Record the `ONE_LIVE` results of `test_wire_v9_pair` for the same registry size and duty limit on the candidate commit. Its `slot_share` counts table entries per Beacon. A repeating entry can contribute more than one slot to the board result. |
| Second result | Share of the counted Beacons with at least one slot. |
| Conformance | Every slot table of an Adaptive Mode run equals the table that the host code computes from the logged results of the spans before |
| Stop | After four valid pairs. A run is invalid after an unplanned reset, lost log lines or a wrong setting, judged before the result is computed. Repeat it once and report both. |

1. Set `clients` to 128 and `"interval_ms": 10000`. For previously
   provisioned boards, follow [Change the power](BENCH_RUNBOOK.md#change-the-power)
   with the registry change, with or without a change of power. For new
   boards, [provision a new network](BENCH_RUNBOOK.md#provision-a-new-network).
   Install only `gateway-1.bin` and `client-2.bin`. Keep the other images private.
2. Upload the run's image to both boards, keeping credentials. For Rotation
   Mode use `pio run -e heltec_rotation -t upload --upload-port COMx`. Check
   Gateway `scheduler` and `registered_count=128` in `SCHEDULE_CONFIG`.
3. Reset the Client. Hold the Gateway in RESET, start capture, and release
   RESET after 5 s. Replay needs `V11_SESSION` with `result=started`.
   Expect the first Beacon after 5 to 6 min at 1 %. For 32 B with no limit,
   initial grid hold is 24.022 s on an Adaptive restart or 15.160 s for
   the first Adaptive session or Rotation. Old-grid detection can add less
   than one frame. [Frame grid](SCHEDULED_LINK.md#frame-grid)

   ```sh
   python tools/capture_bench.py --gateway GATEWAY_PORT --client CLIENT_PORT --seconds 18000 --out "$HOME/alora-private/pair1-adaptive"
   ```

   The 120th span ended at 9,800 s in Adaptive Mode and 14,600 s in Rotation
   Mode in one complete-firmware host run (`HOST_SM`). Use 18,000 s as
   planned. The upper bound is 29,400 s for 347 s of startup and 120 spans
   of 240 s. Check completeness next.

4. Compute the live Client's slot share and Beacon coverage from the Gateway log.

   ```sh
   python tools/capture_join.py "$HOME/alora-private/pair1-adaptive" --slots 2
   ```

   Save the printed mean table slots per Beacon and share of Beacons with
   a slot for Client 2. The tool takes 120 Beacons in the first session
   and excludes the first 20. It rejects missing Beacons, frame open
   summaries, announced slot results, damaged lines, a gap large enough
   for another Beacon or a missing final `STATUS` with `log_dropped=0`.
   From the second Adaptive session on, the first span listens for the
   old [frame grid](SCHEDULED_LINK.md#frame-grid) and counts as complete
   without slot lines.

5. Save `gateway.log` and replay each Adaptive run after capture, on any
   host with a C++ compiler, Mbed TLS sources and, on Windows, MSYS2 UCRT64.
   The log has no keys or payloads. It needs `RF_PROFILE`,
   `SCHEDULE_CONFIG`, the session start, all slot results from the first
   Beacon, Gateway ID 1 and `log_dropped=0`.
   [Host test setup](CI.md#set-up-the-tools)

   ```sh
   ADAPTIVE_LORA_REPLAY_LOG="$HOME/alora-private/pair1-adaptive/gateway.log" pio test -e native -f test_schedule_replay -v
   ```

   Windows PowerShell:

   ```powershell
   $env:ADAPTIVE_LORA_REPLAY_LOG = "$HOME/alora-private/pair1-adaptive/gateway.log"
   pio test -e native -f test_schedule_replay -v
   ```

   Expect a passing suite, `REPLAY,spans=` with the count, and
   `differences=0`. With no variable the test uses a repository sample.

6. In a separate Adaptive run, switch the Client off for 40 min, then on.
   The capture [continues without its port](BENCH_RUNBOOK.md#save-the-results).
   Count its slots while off from Gateway `V11_SLOT`. After the gap find
   the first `V11_ACK` with `result=accepted` and the matching
   `V11_DATA_TX` with `result=started` by `boot_id`, `frame_id` and
   `sequence`. Use its `uptime_us` for time from startup to DATA. USB power
   loss can hide BOOT. At 1 %, startup includes 233 to 311 s of Client
   airtime wait.

Use the join and replay outputs for these runs. The acceptance scorer needs
a log of every registered Client.

### Age of the data with eight Clients

Use one Gateway and eight Clients, all in the registry. The repository needs
an instrumented test application for this procedure, so on-air data age
and the comparison with static TDMA are NOT MEASURED.

1. Confirm the permitted frequency, EIRP and airtime using the
   [runbook](BENCH_RUNBOOK.md#confirm-the-site). Keep the same boards, IDs,
   credentials, antennas, positions and orientation, supplies, RF profile,
   TX power, workload, payload ceiling and record size in all modes. Use
   the same report periods and phase for each Client. For example, give
   Clients 2 and 3 a 60 s period and Clients 4 to 9 a 900 s period. Choose
   one volatile queue depth for the campaign, either 1 or 8, and use it on
   all arms. Use the Adaptive, Rotation and static TDMA build environments
   `heltec_wifi_lora_32_V3_secure`, `heltec_rotation` and `heltec_static_tdma`
   with this same application.
2. Run a separate pilot at the chosen positions. Set each plan entry's
   `report_ms` to its fixed report period and `initial_snr_db` to an initial
   DATA SNR estimate from the pilot, using the same estimator for every
   Client. Use the [initial SF rule and tuning design](../research/README.md#static-tdma)
   to choose the Sync distance, hold, guard, repeats, weights and airtime
   spacing from pilot or model data. Set `queue_records` to the chosen
   depth and keep the plan limits equal to the other arms' profile limits.
   [Generate and build the plan](CONFIGURATION.md#build-static-tdma-for-a-comparison),
   save its JSON input, generated header, hash and pilot record, then
   install the same static TDMA image on all boards for that arm. Freeze
   the plan before the first judged block and keep pilot captures out of
   the comparison.
3. Before the judged runs, record the hypothesis, the outcome and its
   decision limits, the planned number and order of blocks, and the validity
   and safety limits. The primary outcome is the time mean of age divided
   by the report period for each Client, then the arithmetic mean over
   Clients. Use the Adaptive to static TDMA age ratio with a two-sided
   95 % interval and write the rule for judging it in advance. The
   Rotation ratio, share of generated samples delivered and airtime of
   both roles are secondary. Schedule six blocks, each containing the
   three modes, using each of their six orders once in a shuffled block
   order fixed in advance. Run each block at comparable times and under
   comparable conditions.
4. Build the test application on `FirmwareRuntime` in `workload=application`
   without the managed delivery store on either role. Use `recordHeader`
   and 14 B records with the 6 B header and an 8 B sample. For a depth of
   one use `LATEST_VALUE`, and for eight use the comparable volatile queue
   configuration. An application queue in static TDMA needs the plan's
   depth, policy, `REJECT_NEW` overflow rule and attempt limit of one plus
   the repeats. Call `setNextSampleAt` and stamp each generation before
   queue admission, including refused samples. Stamp acceptance in the
   Gateway callback and use the same application sample ID on both roles.
5. Record each board's generation, acceptance and power markers against
   the common acquisition clock using the [P4 calibration](#p4-measure-relative-clock-drift).
   Take sample time from the Client's monotonic clock at generation and
   arrival time from the Gateway's monotonic clock at acceptance. Apply
   each boot's fit to the common clock and express time in seconds from
   `started_monotonic_ns` in the capture. Retain the calibration residuals
   and resolution. The age error includes the errors of both clock fits
   and timestamp placement in the application. USB line arrival has
   buffering and scheduling delay, so use it only to select logged TX
   events for the nominal airtime totals. The scorer estimates Sync launch
   by subtracting the nominal ToA from its completion-line receipt time.
   Note packets close to the counting boundaries and use [P3](#p3-check-slot-timing)
   for measured timing or airtime.
6. Allow the same warm-up and observation time in all runs. Choose the
   duration in advance using the pilot, for example 900 s of warm-up
   followed by 5400 s for six periods of a 900 s Client. Capture the
   warm-up and exclude it from the outcome while carrying forward the
   newest sample received by the start. Keep the workload running to the
   predetermined observation end in each mode. Follow the
   [runbook stop conditions](BENCH_RUNBOOK.md#stop-conditions). Judge
   validity before computing the outcomes. Reject a block with a wrong
   setup, missing evidence, an unplanned reset or a failed airtime limit.
   Repeat the whole invalid block at most once in its assigned order and
   save both attempts. Stop after six valid blocks or a second invalid
   attempt at the same block. A lost DATA packet is a delivery result, and
   a Client with no arrival contributes its elapsed age from power-on.
7. Use `capture_bench.py` as in [Save the results](BENCH_RUNBOOK.md#save-the-results),
   giving one `--client` per Client in ascending ID order. Start capturing
   before the first Sync or Beacon and set `--seconds` to cover warm-up,
   observation and a fixed trailing allowance for serial output. Set
   `case` to `mixed`, `scheduler` to `adaptive`, `rotation` or
   `static_tdma`, and `p1_queue_records` to the queue depth in the operator
   JSON. Join each capture with `capture_join.py` and run
   `bench_acceptance.py` as in [Score a hardware acceptance run](BENCH_RUNBOOK.md#score-a-hardware-acceptance-run).
   Pass `--static-plan` with the exact saved header for static TDMA. Check
   Gateway delivery, the plan hash on every board, planned slot and SF
   identities, one DATA per Client per session frame, the Sync hold and airtime of
   both roles. The Beacon table and ACK checks show `not applicable` in
   static TDMA. Serial timing checks use logged times and identities.
8. Export the common-clock application ledger as `p1.csv` in each
   capture directory. Number the acquisition records consecutively from
   1 before export and include an `end` record at or after observation
   ends. A missing line or arrival without a generation makes the ledger
   invalid. Use `power_on` and `power_off` at measured boundaries, including
   an initial `power_on` at zero for a Client already powered. Use blank
   sample IDs for power events and blank Client and sample IDs for `end`.
   Each `generated` row needs a Client and an ID unique for that Client
   across resets. Use `received` for each acceptance with the same ID.
   Repeated receipts count once, and the age starts again at zero with
   each Client power-on, excluding time when it is off. Keep zero-traffic
   intervals in the ledger. The comparison counts samples generated
   during observation and first received before its end, including queue
   refusals in the denominator.

```text
line,event,node_id,time_s,sample_id
```

List each judged block in a manifest with paths relative to the manifest.
Use the same time origin and seconds in every ledger. This example lists
one block with the example periods and duration.

```json
{
  "warmup_s": 900,
  "observation_s": 5400,
  "queue_records": 8,
  "periods_s": {"2": 60, "3": 60, "4": 900, "5": 900, "6": 900, "7": 900, "8": 900, "9": 900},
  "blocks": [
    {"adaptive": "block-1-adaptive", "rotation": "block-1-rotation", "static_tdma": "block-1-static"}
  ]
}
```

Run `python tools/compare_bench_modes.py blocks.json` and keep the JSON
lines with the run record. Each block line gives per-Client age, mean age,
generation and arrival counts, delivery share, nominal airtime for the
Gateway and all Clients, and age ratios to static TDMA. The last line gives
the geometric mean of each paired age ratio and its Student t interval on
the log ratios, exponentiated back to the ratio scale. A ratio above 1
means older data in the numerator mode. With fewer than three blocks the
interval is `null`.

## P2. Measure energy per delivered sample

Needs a two-channel power analyzer, or a calibrated current probe or shunt
with a voltage probe.

1. Measure voltage and current at the 5 V input of the board, on the board
   side of the shunt. The instrument must see the only power path: use a USB
   breakout or cut VBUS of the monitor cable. Zero the probe and check that
   transmissions are not clipped.
2. Record three runs per role with the same load and image, each with at
   least 30 different accepted samples. Include idle, receive, crypto and
   transmit time, and start and end at a Beacon.
3. Integrate voltage times current over time with the trapezoid rule and
   divide by the number of different accepted samples. With record delivery
   on and no reset, the Gateway writes one `APP_PAYLOAD` line for each new
   record and none for a repeated one. For the Client count
   its own samples, for the Gateway those of all Clients.

Report energy per role, uncertainty, duration and the number of samples.

## P3. Check slot timing

Needs a logic analyzer with at least 25 MS/s and 3.3 V inputs on both
boards with a common ground. Probe NSS (GPIO 8), SCK (9), MOSI (10),
BUSY (13) and DIO1 (14). [Pins](../../include/board_profile.h)

1. Take the rising NSS edge after SET_TX as the digital start of a
   transmission and DIO1 as TX_DONE or RX_DONE. These edges check the slots.
   The real start and end of the signal need the RF detector. On the Client compare the start of DATA with
   its `V11_DATA_TX` line. The Gateway line of a Beacon has no `uptime_us`: match it by order and `frame_id`.
2. Collect 30 starts, 30 completions and 30 receiver restarts per packet
   type and SF: Beacon at SF9, DATA at SF7 to SF10. List the SFs
   that did not occur.
3. Calculate each slot start from the
   [schedule in the source](../../src/common/protocol/beacon_frame.h).
   The reference is the board's own completion of the Beacon: TX_DONE on the Gateway,
   RX_DONE on a Client. The first slot starts 340 ms later. In each later frame of the span it starts
   340 ms after the start of the frame, which is a multiple of 7.5 s after the start of the Beacon. A Beacon starts on
   the frame grid of its Gateway session. If the start of the grid is not
   recorded, the absolute Beacon error is NOT MEASURED.
4. Export `timing.csv` ([format](#files-for-the-scorer)).

**Without a logic analyzer** only the values that the firmware measures itself can be checked. Capture 9000 s as in
[Save the results](BENCH_RUNBOOK.md#save-the-results), then [read the timing lines](BENCH_RUNBOOK.md#read-the-timing-lines). In the last `SECURITY_TIMING` line of each log compare `rx_us_max`, `tx_us_max`
and `selection_us_max` with the table, and `worst_phy_ready_us` of the Client with the row of the SF change. On the Gateway this value contains the wait for the Beacon and is not usable. On a Client `tx_us_max` is the encryption of DATA and
stays below 40 ms. `late_tx` must be 0. `worst_sink_us` is in the last `DELIVERY` line of the Gateway. The start, the end and the turnaround of a packet stay NOT MEASURED.

| Quantity | Limit |
|---|---|
| Start of a Beacon | From 0 to below 60 ms after its grid point |
| Start of DATA | From half the guard to below half the guard plus 60 ms after the slot start on the clock of the Client. The guard of a table slot is 1.5 ms in the first frame of the span and grows by 1.5 ms with each frame, so half of it is 0.75 to 24 ms. Half the guard is 24 ms in an open slot, 108 ms in each reserved open slot, and 326.960 ms in the rescue slot at a ceiling of 32 B. |
| End of DATA | The Gateway closes the slot at the slot start plus the airtime of the announced payload ceiling plus 60 ms and the guard: 61.5 to 108 ms in a table slot, 108 ms in an open slot, 276 ms in a reserved open slot and 713.920 ms in the rescue slot at a ceiling of 32 B. |
| End of Beacon | From 80 ms before to below 60 ms after the nominal end |
| Check of the Beacon signature on the Client, `rx_us_max` | Below 300 ms. The schedule leaves 340 ms with the change of the SF. |
| Signing on the Gateway, `tx_us_max` | Below 200 ms. The schedule leaves 220 ms with the change of the SF. |
| Choice of the slots on the Gateway, `selection_us_max` | Below 400 ms. It runs before the signature and has its own time. |
| Decryption and handover on the Gateway, `rx_us_max` and `worst_sink_us` | Below 40 ms and 20 ms |
| Flash write of a sample, while the Client waits for its slot | Below 500 ms |
| SF change until the receiver is ready | Below 20 ms |
| Longest turnaround plus longest SF change | At most 80 ms |
| Receiver restart | At most 80 ms |

Report p50, p99 and maximum per packet type and SF, and missed slots
separately. Measure once with the Client in the first slot and once behind other
registered positions. [Constants](../../src/common/protocol/beacon_frame.h)

## P4. Measure relative clock drift

The Beacon check assumes at most 100 ppm between two boards (ADR-069).

**Estimate without instruments.** The Gateway starts every Beacon on a grid of 7.5 s of its own
clock, up to 60 ms late. The Client log has `uptime_us` of each Beacon that it accepted. So the
number of the frame gives the time of the Gateway, and one log is enough.

1. Capture one Gateway with one registered Client for 9000 s without a
   reset. Use one Gateway session only.
2. Fit a line through `uptime_us` minus `toa_us` of `V11_BEACON_RX` against `frame_id` times 7,500,000.
   The slope gives the drift:

   ```sh
   python -c "import re,sys,statistics as s; r=[dict(re.findall(r'(\w+)=([^,\s]+)',l)) for l in open(sys.argv[1],errors='replace') if 'event=V11_BEACON_RX' in l]; x=[int(i['frame_id'])*7500000 for i in r]; y=[int(i['uptime_us'])-int(i['toa_us']) for i in r]; f=s.linear_regression(x,y); e=[b-f.slope*a-f.intercept for a,b in zip(x,y)]; print(len(r),'Beacons, ppm',1e6*(f.slope-1),'residual_us',min(e),max(e))" "$HOME/alora-private/run2/client.log"
   ```

The spread of the residuals divided by the time span approximates the
uncertainty. The time includes the launch delay of the Gateway and the signature check of the Client.
In the host test with equal clocks the result was below 0.1 ppm.

**Calibrated value.** Needs the P3 setup with a calibrated clock. Record at
least 90 Beacon and 90 DATA starts over at least 2 h, fit each board
against the instrument clock and compare the slopes. Repeat for both halves
of the run. For P1 keep slope and intercept of every board: time on the
common clock = (board time − intercept) / slope. Report the residuals.

Accept the assumption for the observed temperature if the absolute drift
plus the uncertainty is at most 100 ppm. The validation limit
is stricter: 1 ms in 15 s, about 67 ppm. A Client ignores a Beacon
outside the grid without a log line. Check that every `V11_BEACON_TX` with `result=sent` has a
`V11_BEACON_RX` at close range.

## P5. Measure restart recovery

1. Start a capture of one pair and wait for five confirmed samples. Press
   RESET and note the time. Use a new capture for each trial, ten trials
   per role, spread over the phases of a frame.
2. Take the host time of the BOOT line from the `.chunks.jsonl` journal and
   of the first `V11_DATA_RX` with a new `client_boot` or a new Gateway session and
   `result=accepted` or `record_duplicate`, with its `V11_ACK` and `result=accepted` on the Client. The difference is the recovery
   time from boot. The time from the button to BOOT needs a scope on the
   reset line.
3. Record `uptime_us` of `RADIO_INIT` and check that its `result` is not
   `failed`. The first `STATUS` line follows also after a failed or delayed
   radio start. For the time to a usable console send `status` and take the
   answer.
4. Fix a time limit before the trial: the wait for airtime where a duty-cycle
   limit applies, 347 s at 1 % for the longest Beacon, plus eight Beacons at the spacing of the profile. Without a
   duty-cycle limit use at least 16 Beacons.

Host times include the delay of the USB bridge. Accept a trial when delivery with ACK returns within eight slots after
transmission is allowed again, the Client's `session_floor` never falls,
and the pressed resets explain every BOOT line. Report mean, maximum and
the number of trials that reached the time limit.
[Restart behavior](OPERATIONS.md#recovery-procedures)

## P6. Isolate control and DATA loss with attenuation

Needs a shielded conducted pair, a calibrated step attenuator, a fast RF
switch that keeps 50 Ω in every position, and the P3 probes with an RF
detector.

1. Find a setting with no loss. Then alternate runs with and without added
   attenuation, one packet type per run: Beacon or DATA.
2. Switch the attenuation before the preamble of the target packet and back
   before the next packet. Confirm with the RF trace that only the target
   was affected.
3. Collect at least 100 packets per type and setting. Count them as follows:

| Packet | Received | Lost |
|---|---|---|
| Beacon | `V11_BEACON_RX` on the Client with the same session and frame | `V11_BEACON_TX` with `result=sent` without it |
| DATA | `V11_DATA_RX` with the same session, frame, slot and Client | `V11_DATA_TX` with `result=started` on the Client without it |
| ACK, which is part of the next Beacon | `V11_ACK` with `accepted` or `missing`, table slots only | `V11_ACK` with `unknown`, table slots only |

A lost Beacon costs the Client its table slots of that span and the news about its last DATA. It may still
send once in a reserved open slot. After the next Beacon the
Client sends the unconfirmed records again, and the Gateway answers with
`record_duplicate`. Report the loss of Beacons and of DATA separately, with RSSI,
SNR, SF and attenuation. Cross one DATA threshold while the Beacon stays
receivable, and record how the SF of the next slots follows: after two missed
samples it must rise by one step, and it must fall only with 1.5 dB of margin.
[SF rule](SCHEDULED_LINK.md#adaptation-and-recovery)

## P7. Check the airtime limit and faults

Needs a conducted setup, an RF detector and a logic analyzer on one clock,
and a fixture that can block BUSY or suppress DIO1. The firmware reserves
the packet airtime plus 2 s before a transmission and charges the elapsed
time afterwards. The host tests cover this. The real RF duration at the
limit is NOT MEASURED (ERR-139, ERR-134, ERR-141).

| Case | Expect |
|---|---|
| Available airtime just below, at and just above the reservation | Refused below. Sent at and above. |
| Start error that can occur after SET_TX | The full reservation stays charged, also after a radio restart |
| Standby fails before SET_TX | No RF signal, reservation returned |
| TX timeout | Full reservation charged, no overlapping transmission |
| Steady traffic at the limit | Each packet waits until its airtime plus 2 s is earned. No 3600 s window above 36.000 s, also with resets in it. |
| Reset at any point | No RF signal before the airtime of the packet plus 2 s is earned: 287 s for a Beacon with one slot, 233 s for DATA of 32 B at SF7 |

Separate the RF duration from the time for setup and interrupts. A site
needs its own permission in any case.

## RF validation

Replaces the provisional values of the
[timing budget](RF_PROFILES.md#timing-budget). Use a shielded box or
conducted connections for steps 1 to 4, never a radiating antenna. These
steps describe the prototype. They do not include spurious and harmonic
emissions or the field strength test of FCC 15.249, so they are no approval
test. Needs an accredited laboratory for that.

| Equipment | Requirement |
|---|---|
| Spectrum analyzer | 9 kHz–3 GHz, RBW from 1 kHz, RMS detector, zero span with ≤ 10 µs resolution, ±0.5 dB, 10 MHz reference input |
| Frequency reference | 10 MHz, ≤ 0.1 ppm |
| Power sensor | 800 MHz–1 GHz, −30 to +20 dBm, ±0.2 dB |
| Attenuators | 50 Ω, ≥ 2 W, 30 dB plus 10 dB, with measured path loss |
| Logic analyzer | ≥ 25 MS/s for edges, ≥ 1 MS/s for 2 h runs |
| RF detector | Same clock as the logic analyzer, continuous for the whole run |
| Network analyzer | For the band filter only |

| Step | Quantity | Method and samples | Accept |
|---:|---|---|---|
| 1 | Conducted power | Channel power over 125 kHz at −9, 0, 14, 22 dBm and the site value, SF7, SF9, SF10. 10 packets each. | ≤ requested power + 1.0 dB. Otherwise raise `txPowerAllowanceDdb` before radiating. |
| 2 | EIRP | Step 1 plus antenna gain minus feeder loss. A radiated value needs a calibrated range. | ≤ limit of the profile for the role |
| 3 | Occupied bandwidth | 99 %, RBW 1 kHz, SF7 and SF10. 10 sweeps each. | Inside the band and the channel width of the profile |
| 4 | Frequency error | Against the 10 MHz reference after 1 min and 30 min. 10 packets per board. | Channel stays inside the band. Record ppm. |
| 5 | Time on air | SET_TX to TX_DONE, 30 per packet type and SF, 5 of them also in zero span | Within one symbol plus 1 ms of `lora::timeOnAirUs` |
| 6 | Duty cycle | Start and end of the detected RF signal, including ramp-up and ramp-down, on the clock of the logic analyzer. Gateway and one Client, 64 registered Clients, ≥ 2 h without a gap. Largest sum in any 3600 s window: the scorer calculates it at every signal end. | ≤ 36.000 s per role in every window. After reset, check that each board waits to earn its packet airtime plus the 2 s reserve. At 1 %, a one-entry Beacon without feedback takes about 287 s to earn, and DATA of 32 B at SF7 about 233 s. |
| 7 | SF change | First SetModulationParams until BUSY is low with the receiver on, SF9 to each DATA SF and back. 30 each. | Below 20 ms |
| 8 | Turnaround | TX_DONE to receiver ready, RX_DONE to next SET_TX. 30 each. | With step 7 at most 80 ms |
| 9 | Receiver restart | RX_DONE or refused TX to receiver ready. 30. | ≤ 80 ms |
| 10 | Late start | Every transmission of step 6 as in P3 | Inside the P3 limits |
| 11 | Drift | Beacon TX_DONE against Client RX_DONE, ≥ 90 Beacons over at least 2 h | ≤ 1 ms per 15 s |
| 12 | BUSY | Longest BUSY per command in steps 5 to 9 | Record. Above 1 ms needs an error entry. |
| 13 | Band filter | Attenuation at 915 and 925 MHz relative to 921.5 MHz | > 50 dB |

For step 6 the edges of SET_TX and TX_DONE are not sufficient: the power
amplifier can radiate after TX_DONE. The scorer accepts them for the slot
check only and reports `measured_airtime` as NOT MEASURED without the
RF edges (ADR-092).

A failed step stops radiated use of that profile. Name files
`<test>-<board>-<sf>-<power>.<ext>` and keep the instrument settings.

## Files for the scorer

Pass the measurement CSV files after the two paths required by
[`bench_acceptance.py`](BENCH_RUNBOOK.md#score-a-hardware-acceptance-run).
Use `gateway`, `client`, `client-2` and so on for `stream`. Use integer
microseconds with one time origin across all boards. Keep the original
traces so calibration can be checked separately.

`--timing`: one row per transmission in the order of the serial log.
`tx_index` starts at 1. `event`, `frame_id` and `sequence` come from the
log, and `sequence` is 0 for a Beacon. `slot_us` is the start of the launch window: the grid point for a Beacon, the slot start plus
half the guard for DATA. That is 0.75 ms times the number of the frame in its span, counted from 1, in a table slot, 24 ms in an open slot, 108 ms in a reserved open slot and 326.960 ms in a rescue slot with a 32 B ceiling. The last two columns are the edges of the detected RF signal. They
are optional, and required for the measured duty cycle.

```text
stream,tx_index,event,frame_id,sequence,slot_us,edge_us,end_us,rf_start_us,rf_end_us
```

`--timebase`: the same start and end marker of the common recording for
every stream. Without it a measured duty cycle within the limit is reported as
BLOCKED. [Example header](../../tools/fixtures/bench/timebase.csv.example)

`--instruments`: one row per board with the worst value. The Gateway has a
drift of 0. Power, gain and loss must equal the logged settings.
[Example header](../../tools/fixtures/bench/instruments.csv.example)

```text
stream,supply_v_min,supply_capacity_ma,idle_ma,tx_ma,requested_dbm,conducted_dbm_max,antenna_gain_dbi,feeder_loss_db,retune_us_max,turnaround_us_max,rearm_us_max,relative_drift_ppm
```

`--reliability`: `case,metric,value` for the
[fault tests](#record-the-fault-tests), with integer values.

`--deliveries`: a legacy P1 acceptance-only ledger with
`node_id,period_s,sample_id,rx_s,generated_s`. The three-mode comparison
uses the generation and arrival ledger in [P1](#age-of-the-data-with-eight-clients).

### Record the fault tests

Procedures and limits of A1 to A8 are in
[Operations](OPERATIONS.md#acceptance-criteria). The scorer checks numbers in the file. Keep the original logs and
instrument records. Measure times from the physical action, use the worst
board and report failed and unfinished trials too.

For A4, use a separate serial monitor on each board with `pio device monitor --port COMx --baud 115200 --filter time --filter log2file`.
Keep both logs and send `health` to the Client at intervals shorter than 7.5 s. The regular capture tool sends
`health` only at the end. To check one attempt per record with stock serial logs, use an application-workload
Client, confirm its session and drain its queue, then queue one record with `probe` after the Gateway stops.
Keep the Client powered and wait for `SECURE_PROBE,result=queued` before counting DATA starts.

| Case | Metrics | How to get them |
|---|---|---|
| A1 | `watchdog_resets`, `first_hold_boot`, `initial_hold_ms`, `final_hold_ms`, `max_console_ms`, `hold_to_init_ms` | Three BOOT lines with `reset=watchdog`. Send `health` during the third hold. Console time from request to answer. Hold time from `RESTART_HOLD` to `RADIO_INIT` on the board clock. |
| A2 | `initial_init_failures`, `initial_restart_failures`, `last_initial_restart_ms`, `degraded_states`, `degraded_probes`, `min_probe_gap_ms`, `watchdog_resets` | `RADIO_INIT` and `RADIO_RESTART` lines while the fault stays on, until at least two attempts in `RADIO_DEGRADED`. Take `last_initial_restart_ms` from `RADIO_INIT` to the third `RADIO_RESTART` on the board clock. |
| A3 | `gateway_cuts`, `offered_records`, `missing_records`, `unexpected_records`, `duplicate_stores`, `store_errors` | Compare the list of offered measurement IDs with the stored ones over all ten cuts. `store_errors` from the Client `QUEUE` line before each reset. |
| A4 | `beacon_spacing_ms`, `last_span_frames`, `outage_ms`, `latest_client_link_lost_ms`, `clients_without_link_lost`, `invalid_reserved_attempts`, `clients_without_recovery` | Use the last two verified Beacon starts in one continuous session on the Client clock for the spacing. Enter 0 if the reference is not continuous. Match the last verified Beacon to the Gateway `V11_BEACON_TX` for `frames`. Time `LINK_LOST` from the end of the last verified Beacon. Poll `health` at least every 7.5 s. Allow the [link-loss and final Beacon interval](SCHEDULED_LINK.md#link-loss-threshold) plus one frame for `health` (ERR-297). Keep the outage for at least that long and capture through the end of the 480 s reserved-slot window. Count DATA attempts that violate A4 in `invalid_reserved_attempts`. Record whether the Client had a continuous same-session Beacon baseline of at least 900 s before the outage. A capture that stops at 480 s checks the reserved window and gives no evidence for the later rescue limit. Before restoring the Gateway, record whether the Client showed `LINK_LOST`. After restoring it, check for a delivery with an ACK. |
| A5 | `registered_clients`, `turns_to_unreachable`, `wrong_unreachable_ids`, `other_client_deliveries` | Count the `V11_SLOT` lines of the removed Client and read `first_unreachable` |
| A6 | `worst_sink_us` | Gateway `DELIVERY` line under the real load |
| A7 | `healthy_seconds`, `history_write_delta`, `log_drop_delta`, `in_run_boots` | `status` at the start and at the end, and every BOOT line between them |
| A8 | `induced_brownouts`, `uncounted_brownouts`, `first_hold_boot`, `recovered_boards`, `unrecovered_boards` | Compare each supply event with `brownouts` in `HEALTH`. A board has recovered when delivery with ACK returns. |

<a name="industrial-trial"></a>

## Paired field trial

1. After the bench checks pass, start with one Gateway and one Client
   alongside the existing data collection, then test with up to eight Clients.
2. Pair the runs with the same roles, RF settings, sample stream and trial
   length. Alternate which mode runs first.
3. Record interference and outages and keep failed runs. For each Client,
   report delivery share, delay, normalized age, repeats, airtime, energy
   and SF changes, along with the number and spread of runs.
4. Keep site layout and payloads private.

[Trial plan](../research/README.md#11-from-the-model-to-an-industrial-trial)
