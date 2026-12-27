# Physical measurement procedures

[Setup and field test](BENCH_RUNBOOK.md) · [RF profiles](RF_PROFILES.md) · [Research report](../research/README.md) · [Open work](../agents/STATE.md)

Measurements for the paper. All results are NOT MEASURED. The type of
evidence is `BENCH`, or `FIELD` for a run at a real site.

| Procedure | Equipment | Possible with two boards, antennas and USB power |
|---|---|---|
| [P1](#p1-compare-the-group-selection-rules) Adaptive Mode against Rotation Mode, age of the data | Eight Clients, a test application | No |
| [P1, two boards](#two-board-conformance-test) Slot tables of the board against the host code, and slots of a live Client among absent ones | None | Yes |
| [P2](#p2-measure-energy-per-delivered-sample) Energy per accepted sample | Needs a power analyzer, or a current and a voltage probe | No |
| [P3](#p3-check-slot-timing) Slot timing | Needs a logic analyzer | Serial check only |
| [P4](#p4-measure-relative-clock-drift) Clock drift | None for an estimate, a common clock for a calibrated value | Yes, as an estimate |
| [P5](#p5-measure-restart-recovery) Restart recovery | None for the serial method | Yes |
| [P6](#p6-isolate-control-and-data-loss-with-attenuation) Control and DATA loss | Needs a step attenuator and shielded 50 Ω connections | No. Use the [field test](BENCH_RUNBOOK.md#run-the-field-test). |
| [P7](#p7-check-the-airtime-limit-and-faults) Airtime limit and faults | Needs an RF detector, a logic analyzer and a fault fixture | No |
| [RF validation](#rf-validation) | Needs a spectrum analyzer, attenuators and more | No |
| [Industrial trial](#industrial-trial) | Up to eight Clients and a permitted site | No |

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
   and keep raw files outside Git. Leave out incomplete frames at both ends.
5. Under `ID_920_923` wait for the airtime account after every reset.
   The first Beacon comes about 61 min after the reset of the Gateway, then one
   usually every 75 to 135 s, with single gaps up to 300 s in the model. Start warm-up and workload only after all boards may transmit.
   [Pattern](BENCH_RUNBOOK.md#what-a-duty-cycle-limited-test-looks-like)
6. Report failed and unfinished trials with the successful ones.

Serial lines used below:

| Line | Use |
|---|---|
| `V8_BEACON_TX`, `V8_DATA_TX` with `result=started` | `uptime_us`, `frame_id`, `sequence` (the slot for DATA), `sf`, `toa_us` of a transmission |
| `V8_BEACON_RX`, `V8_DATA_RX` | A verified packet with `rssi_dbm` and `snr_db`. The `result` of DATA is the answer of the application. |
| `V8_SLOT` | One row for each slot on the Gateway: `outcome`, `sf`, `snr`, announced sample (`next`), `spare`, `sweep` |
| `V8_ACK` | On the Client, for its last DATA: `accepted`, `missing` or `unknown` |
| `APP_PAYLOAD` | Handover to the application on the Gateway |
| `SECURITY_TIMING`, `SECURITY_MEMORY` | Longest crypto, selection and radio setup times, free memory |
| `AIRTIME` | `tx_us`, `refused`, `frames_deferred`, `window_used_us` |

<a name="p1-compare-the-group-selection-rules"></a>

## P1. Compare Adaptive Mode and Rotation Mode

Both modes use the same packets and the same SF rule. The Gateway image selects
the mode. When all Clients fit one frame, both modes give each of them a slot in
every frame and hardly differ: in the model the data are 1 to 2 % older with
Rotation Mode and 16 Clients. The modes differ when the registry needs more than
one frame. The tests therefore use a registry of 64 of which most Clients do
not exist. This shows how a mode treats absent Clients. It does not measure a
network of 64 live ones.

### Two-board conformance test

One Gateway and one live Client (ID 2) in a registry of 64. It answers two
questions: does the board choose the slots that the host code chooses, and how
often does each mode serve the live Client?

| Item | Design |
|---|---|
| Factor | Mode of the Gateway image: `heltec_wifi_lora_32_V3_secure` or `heltec_rotation` |
| Fixed | Commit, one generation with `clients=64`, 921.5 MHz, power, 32 B, antenna height and direction, supply. The Client makes a sample every 10 s (`interval_ms` 10,000), so its queue is full before the first frame. Up to two slots stay empty in the first ten frames, also without loss. [Why](BENCH_RUNBOOK.md#save-the-results) |
| Placement | Near: 3 to 5 m in view. Far: a place where the DATA SNR is at least 10 dB lower and the Client still receives most Beacons. |
| Length | 61 min of wait, then 120 sent frames, about 3 h at 1 %. The first 20 sent frames are not counted. |
| Repeats | Four pairs of runs, two Near and two Far. Adaptive Mode goes first in pairs 1 and 4. |
| Primary result | Share of the counted frames that give the live Client a slot, one difference for each pair |
| Prediction (`HOST_SM`) | 1.00 in Adaptive Mode and 0.27 in Rotation Mode, the same with no loss and with 20 % loss of each packet. [Log](../../logs/test/iteration-089-one-live-client.log) |
| Conformance | Every slot table of an Adaptive Mode run equals the table that the host code computes from the logged results of the frames before |
| Stop | After four valid pairs. A run is invalid after an unplanned reset, lost log lines or a wrong setting, judged before the result is computed. Repeat it once and report both. |

1. Boards that ran the pair test keep credentials and samples, and refuse the images of a
   new network. Follow [Change the power](BENCH_RUNBOOK.md#change-the-power) with
   `clients` 64 as the change, or as one more change beside the power. New boards get a
   [new network](BENCH_RUNBOOK.md#provision-a-new-network) with `clients` 64. Install only
   `gateway-1.bin` and `client-2.bin`, and keep the other images private. The profile needs
   `"interval_ms": 10000`, as in the runbook.
2. Flash the Gateway with the image of the run. The Client keeps the default
   image. Check `scheduler` and `registered_count=64` in `SCHEDULE_CONFIG`.
3. Press RESET on the Client and on the Gateway, then start the capture within 50 min. The
   Gateway sends nothing for 61 min after its reset, so the log holds one session from its first
   Beacon. A log that begins in the middle of a session fails in step 5, also on a good
   board. A profile without a duty-cycle limit has no silent hour and sends after about
   15 s. There hold RESET on the Gateway, start the capture, and release it after 5 s.

   ```sh
   python tools/capture_bench.py --gateway GATEWAY_PORT --client CLIENT_PORT --seconds 15500 --out "$HOME/alora-private/pair1-adaptive"
   python tools/capture_join.py "$HOME/alora-private/pair1-adaptive" --out "$HOME/alora-private/pair1-adaptive/frames.csv"
   ```

4. Compute the share. The number of frames must be 120.

   ```sh
   python -c "import csv,sys; r=list(csv.DictReader(open(sys.argv[1]))); f=list(dict.fromkeys((i['session'],i['frame_id']) for i in r))[:120]; live={(i['session'],i['frame_id']) for i in r if i['node_id']=='2'}; k=f[20:]; print(len(f),'frames, share',sum(i in live for i in k)/len(k))" "$HOME/alora-private/pair1-adaptive/frames.csv"
   ```

5. Replay an Adaptive Mode run. It needs the [host tests](CI.md#set-up-the-tools),
   Gateway ID 1 and `log_dropped=0`. It prints the number of compared frames and
   stops at the first difference. In PowerShell set the variable first with
   `$env:ADAPTIVE_LORA_REPLAY_LOG = '...'`.

   ```sh
   ADAPTIVE_LORA_REPLAY_LOG="$HOME/alora-private/pair1-adaptive/gateway.log" pio test -e native -f test_schedule_replay -v
   ```

6. In one more Adaptive Mode run switch the Client off for 40 min and on again.
   The capture goes on [without its port](BENCH_RUNBOOK.md#save-the-results).
   Record from the Gateway log the slots that it got while it was off. For the time from its
   start to the first accepted DATA find the first `V8_ACK` with `result=accepted` after the
   gap in the Client log, and the `V8_DATA_TX` with `result=started` and the same `boot_id`
   and `frame_id`. Its `uptime_us` is this time. Do not use the BOOT line: the USB
   serial chip loses power with the board, so the line can be missing. At 1 % the time contains the Client's own wait of 61 min.

The acceptance scorer is not for these runs, because it needs a log of every
registered Client.

### Age of the data with eight Clients

Needs eight Clients that work and a test application, which this repository
does not contain. Until it exists the sample age is NOT MEASURED, and a
comparison with the default firmware can report only the time between
deliveries, ACKs and airtime.

1. Use a registry of 64 with eight live Clients. Keep Gateway, positions, power,
   and payload limit the same. Give Clients 2 and 3 a report period of 60 s and the
   others 900 s.
2. Build the test application on `FirmwareRuntime` without the managed
   delivery store, on Gateway and Clients. The default `Esp32Firmware`
   always attaches that store and refuses a second queue in record delivery
   (`delivery_queue_conflict`). The queue needs `recordHeader`, else the Client does not
   start (`record_queue_required`). Use
   `workload=application`, a `LATEST_VALUE` queue of capacity 1, the default
   attempt limit, and 14 B records: the 6 B header and an 8 B sample. Call
   `setNextSampleAt` for each sample. Log the sample ID and
   generation time on the Client side and the acceptance time in the Gateway
   callback, in RAM, both on one common clock ([P4](#p4-measure-relative-clock-drift)).
   Second 0 is the start of the workload after all boards may transmit.
   Give each Client the same phase in both runs of a pair.
3. Write the predicted difference, from the model with the same registry and power
   pattern, into the plan before the first run.
4. Run at least six pairs of runs and alternate which
   mode goes first. With three pairs a two-sided signed-rank test cannot give
   a p-value below 0.25, with six the lowest is 0.031. Use 900 s of warm-up and at
   least 2700 s of observation. Extend both runs of a pair equally until the
   observation has 80 sent frames and six generated samples per slow Client. Every
   Client needs an accepted sample in the warm-up. Under the 1 % limit 80 sent
   frames take about 2 h.
5. Export `deliveries.csv` with `node_id,period_s,sample_id,rx_s,generated_s`
   in seconds from second 0, warm-up included, and score it with `--deliveries`
   and `"case":"mixed"`. The tool calculates the mean age divided by the period
   and the share of time above twice the period for each Client. For a longer
   observation set `mixed_observation_seconds` in the run description of both
   runs. The other checks of the scorer expect a log of every registered Client and
   do not apply.

Accept the comparison when every live Client delivers, no sample ID repeats,
each ACK has an acceptance on the Gateway, and the airtime of both runs stays in
the limit. Report the difference per pair and per Client.

## P2. Measure energy per delivered sample

Needs a two-channel power analyzer, or a calibrated current probe or shunt
with a voltage probe.

1. Measure voltage and current at the 5 V input of the board, on the board
   side of the shunt. The instrument must see the only power path: use a USB
   breakout or cut VBUS of the monitor cable. Zero the probe and check that
   transmissions are not clipped.
2. Record three runs per role with the same load and image, each with at
   least 30 different accepted samples. Include idle, receive, crypto and
   transmit time, and start and end at frame boundaries.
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
   The real start and end of the signal need the RF detector. Compare the start with the serial line
   that has the same event, frame and sequence.
2. Collect 30 starts, 30 completions and 30 receiver restarts per packet
   type and SF: Beacon at SF9, DATA at SF7 to SF10. List the SFs
   that did not occur.
3. Calculate each slot start from the
   [calendar in the source](../../src/common/protocol/beacon_frame.h).
   The reference is the board's own completion of the Beacon: TX_DONE on the Gateway,
   RX_DONE on a Client. The first slot starts 340 ms later. A Beacon starts on
   the frame grid of its Gateway session. If the start of the grid is not
   recorded, the absolute Beacon error is NOT MEASURED.
4. Export `timing.csv` ([format](#files-for-the-scorer)).

| Quantity | Limit |
|---|---|
| Start of Beacon and DATA | From 0 to below 60 ms after the slot start |
| End of DATA | The receive window opens 80 ms before the actual packet is due. The slot closes 60 ms after the nominal end for its announced payload ceiling. |
| End of Beacon | From 80 ms before to below 60 ms after the nominal end |
| Check of the Beacon signature on the Client, `rx_us_max` | Below 300 ms. The calendar leaves 340 ms with the change of the SF. |
| Signing on the Gateway, `tx_us_max` | Below 220 ms with the choice of the slots, `selection_us_max` |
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

**Estimate without instruments.** Both logs carry the clock of their own
board. A Client starts its DATA at a fixed delay after the Beacon
arrives, so the Gateway's `V8_BEACON_TX` and the Client's `V8_DATA_TX`
of the same frame are a constant time apart.

1. Capture one Gateway with one registered Client for 9000 s without a
   reset. Use one Gateway session only. More
   Clients would change the Beacon length and the slot. Leave out the first two
   frames after a start, whose Beacons have another length.
2. Take `uptime_us` of both lines with `result=started` for every common
   `frame_id` and write `clocks.csv` with `gateway_us,client_us`.
3. Fit a line. The slope gives the drift:

   ```sh
   python -c "import csv,sys,statistics as s; r=list(csv.DictReader(open(sys.argv[1]))); x=[int(i['gateway_us']) for i in r]; y=[int(i['client_us']) for i in r]; f=s.linear_regression(x,y); e=[b-f.slope*a-f.intercept for a,b in zip(x,y)]; print('ppm',1e6*(f.slope-1),'residual_us',min(e),max(e))" clocks.csv
   ```

The spread of the residuals divided by the time span approximates the
uncertainty. Both lines include the software delay of the launch.

**Calibrated value.** Needs the P3 setup with a calibrated clock. Record at
least 90 Beacon and 90 DATA starts over at least 2 h, fit each board
against the instrument clock and compare the slopes. Repeat for both halves
of the run. For P1 keep slope and intercept of every board: time on the
common clock = (board time − intercept) / slope. Report the residuals.

Accept the assumption for the observed temperature if the absolute drift
plus the uncertainty is at most 100 ppm. The validation limit
for one 15 s frame is stricter: 1 ms, about 67 ppm. A Client ignores a Beacon
outside the grid without a log line. Check that every `V8_BEACON_TX` has a
`V8_BEACON_RX` at close range.

## P5. Measure restart recovery

1. Start a capture of one pair and wait for five confirmed samples. Press
   RESET and note the time. Use a new capture for each trial, ten trials
   per role, spread over the phases of a frame.
2. Take the host time of the BOOT line from the `.chunks.jsonl` journal and
   of the first `V8_DATA_RX` with a new `boot_id` or a new Gateway session and
   `result=accepted` or `record_duplicate`, with its `V8_ACK` and `result=accepted` on the Client. The difference is the recovery
   time from boot. The time from the button to BOOT needs a scope on the
   reset line.
3. Record `uptime_us` of `RADIO_INIT` and check that its `result` is not
   `failed`. The first `STATUS` line follows also after a failed or delayed
   radio start. For the time to a usable console send `status` and take the
   answer.
4. Fix a time limit before the trial: the 3656.25 s wait where a duty-cycle
   limit applies, plus eight slots at the spacing of the profile. Without a
   duty-cycle limit use at least 16 frames.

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
| Beacon | `V8_BEACON_RX` on the Client with the same session and frame | `V8_BEACON_TX` without it |
| DATA | `V8_SLOT` with `outcome=received` | `V8_DATA_TX` with `result=started` on the Client, and `outcome=silent` |
| ACK, which is part of the next Beacon | `V8_ACK` with `accepted` or `missing` | `V8_ACK` with `unknown` |

A lost Beacon costs the Client its slot and the news about its last DATA. The
Client then sends the same record again, and the Gateway answers with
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
limit is open (ERR-139, ERR-134, ERR-141).

| Case | Expect |
|---|---|
| Available airtime just below, at and just above the reservation | Refused below. Sent at and above. |
| Start error that can occur after SET_TX | The full reservation stays charged, also after a radio restart |
| Standby fails before SET_TX | No RF signal, reservation returned |
| TX timeout | Full reservation charged, no overlapping transmission |
| Charge leaves the 65th interval of 56.25 s | Next frame allowed only then. No 3600 s window above 36.000 s. |
| Reset at any point | No RF signal for the first 3656.25 s. The firmware waits this long and the scorer checks it. |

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
| 6 | Duty cycle | Start and end of the detected RF signal, including ramp-up and ramp-down, on the clock of the logic analyzer. Gateway and one Client, 64 registered Clients, ≥ 2 h without a gap. Largest sum in any 3600 s window: the scorer calculates it at every signal end. | ≤ 36.000 s per role in every window, nothing in the first 3656.25 s after a reset |
| 7 | SF change | First SetModulationParams until BUSY is low with the receiver on, SF9 to each DATA SF and back. 30 each. | Below 20 ms |
| 8 | Turnaround | TX_DONE to receiver ready, RX_DONE to next SET_TX. 30 each. | With step 7 at most 80 ms |
| 9 | Receiver restart | RX_DONE or refused TX to receiver ready. 30. | ≤ 80 ms |
| 10 | Late start | Every transmission of step 6 as in P3 | Inside the P3 limits |
| 11 | Drift | Beacon TX_DONE against Client RX_DONE, ≥ 90 Beacons over 2 h | ≤ 1 ms per 15 s |
| 12 | BUSY | Longest BUSY per command in steps 5 to 9 | Record. Above 1 ms needs an error entry. |
| 13 | Band filter | Attenuation at 915 and 925 MHz relative to 921.5 MHz | > 50 dB |

For step 6 the edges of SET_TX and TX_DONE are not sufficient: the power
amplifier can radiate after TX_DONE. The scorer accepts them for the slot
check only and reports `measured_airtime` as NOT MEASURED without the
RF edges (ADR-092).

A failed step stops radiated use of that profile. Name files
`<test>-<board>-<sf>-<power>.<ext>` and keep the instrument settings.

## Files for the scorer

Pass these CSV files to
[`bench_acceptance.py`](BENCH_RUNBOOK.md#score-a-hardware-acceptance-run)
after the two required paths. `stream` is `gateway`, `client`, `client-2`
and so on. Times are integer microseconds with one origin for all boards.
Keep the original traces: the tool cannot check calibration.

`--timing`: one row per transmission in the order of the serial log.
`tx_index` starts at 1. `event`, `frame_id` and `sequence` come from the
log. The last two columns are the edges of the detected RF signal. They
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

`--deliveries`: the file of P1.

### Record the fault tests

Procedures and limits of A1 to A8 are in
[Operations](OPERATIONS.md#acceptance-criteria). The scorer checks only the
numbers in the file, not how they were measured. Keep the original logs and
instrument records. Measure times from the physical action, use the worst
board and report failed and unfinished trials too.

| Case | Metrics | How to get them |
|---|---|---|
| A1 | `watchdog_resets`, `first_hold_boot`, `initial_hold_ms`, `final_hold_ms`, `max_console_ms`, `hold_to_init_ms` | Three BOOT lines with `reset=watchdog`. Send `health` during the third hold. Console time from request to answer. Hold time from `RESTART_HOLD` to `RADIO_INIT` on the board clock. |
| A2 | `initial_init_failures`, `initial_restart_failures`, `last_initial_restart_ms`, `degraded_states`, `degraded_probes`, `min_probe_gap_ms`, `watchdog_resets` | `RADIO_INIT` and `RADIO_RESTART` lines while the fault stays on, until at least two attempts in `RADIO_DEGRADED`. Take `last_initial_restart_ms` from `RADIO_INIT` to the third `RADIO_RESTART` on the board clock. |
| A3 | `gateway_cuts`, `offered_records`, `missing_records`, `unexpected_records`, `duplicate_stores`, `store_errors` | Compare the list of offered measurement IDs with the stored ones over all ten cuts. `store_errors` from the Client `QUEUE` line before each reset. |
| A4 | `beacon_spacing_ms`, `outage_ms`, `latest_client_link_lost_ms`, `clients_without_link_lost`, `starts_after_link_lost`, `clients_without_recovery` | Spacing that the Client saw last before the cut: the difference of `frame_id` between its last two `V8_BEACON_RX`, times 15,000. Enter at most 135,000, because a Client uses no longer spacing. Enter 135,000 also if the last line says `anchor_only`. With several Clients take the largest value. A Client that lost a Beacon has seen a longer spacing than the Gateway sent. Time of the power cut and return. The limit is three spacings, at least 120 s, plus 15 s: send `health` to each Client then and keep the outage longer. At 75 s that is 240 s, at 135 s 420 s. Count `result=started` lines before the return. |
| A5 | `registered_clients`, `turns_to_unreachable`, `wrong_unreachable_ids`, `other_client_deliveries` | Count the `V8_SLOT` lines of the removed Client and read `first_unreachable` |
| A6 | `worst_sink_us` | Gateway `DELIVERY` line under the real load |
| A7 | `healthy_seconds`, `history_write_delta`, `log_drop_delta`, `in_run_boots` | `status` at the start and at the end, and every BOOT line between them |
| A8 | `induced_brownouts`, `uncounted_brownouts`, `first_hold_boot`, `recovered_boards`, `unrecovered_boards` | Compare each supply event with `brownouts` in `HEALTH`. A board has recovered when delivery with ACK returns. |

## Industrial trial

After the bench passed, one Gateway and one Client run beside the existing data
collection, then up to eight Clients. The plan is in the
[research report](../research/README.md#10-from-the-model-to-an-industrial-trial).
Use the same roles, RF settings, sample stream and trial length in paired runs, and
alternate the order of the modes. Record interference and outages, and keep failed
runs. Report for each Client the share of delivered records, delay, normalized age,
repeats, airtime, energy and changes of the SF, with the number of runs and the
spread. Keep the layout of the site and the payloads private.
