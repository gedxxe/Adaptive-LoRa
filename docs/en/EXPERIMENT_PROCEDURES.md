# Physical measurement procedures

[Setup and field test](BENCH_RUNBOOK.md) · [RF profiles](RF_PROFILES.md) · [Research report](../research/README.md) · [Open work](../agents/STATE.md)

Measurements for the paper. All results are NOT MEASURED. The type of
evidence is `BENCH`, or `FIELD` for a run at a real site.

| Procedure | Equipment | Possible with two boards, antennas and USB power |
|---|---|---|
| [P1](#p1-compare-the-group-selection-rules) Rotation Mode against Freshness Mode | Eight Clients, a test application | No |
| [P1, conformance](#two-board-conformance-test) Groups of the board against the host code | A replay script that does not exist yet | Yes, once the script exists |
| [P2](#p2-measure-energy-per-delivered-sample) Energy per accepted sample | Needs a power analyzer, or a current and a voltage probe | No |
| [P3](#p3-check-slot-timing) Slot timing | Needs a logic analyzer | Serial check only |
| [P4](#p4-measure-relative-clock-drift) Clock drift | None for an estimate, a common clock for a calibrated value | Yes, as an estimate |
| [P5](#p5-measure-restart-recovery) Restart recovery | None for the serial method | Yes |
| [P6](#p6-isolate-control-and-data-loss-with-attenuation) Control and DATA loss | Needs a step attenuator and shielded 50 Ω connections | No. Use the [field test](BENCH_RUNBOOK.md#run-the-field-test). |
| [P7](#p7-check-the-airtime-limit-and-faults) Airtime limit and faults | Needs an RF detector, a logic analyzer and a fault fixture | No |
| [RF validation](#rf-validation) | Needs a spectrum analyzer, attenuators and more | No |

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
   One Client then gets about nine polls in about 61 min. Start warm-up and
   workload only after all boards may transmit.
   [Pattern](BENCH_RUNBOOK.md#what-a-duty-cycle-limited-test-looks-like)
6. Report failed and unfinished trials with the successful ones.

Serial lines used below:

| Line | Use |
|---|---|
| `V3_BEACON_TX`, `V3_REQUEST_TX`, `V3_GRANT_TX`, `V3_DATA_TX`, `V3_BITMAP_TX` with `result=started` | `uptime_us`, `frame_id`, `sequence`, `sf`, `toa_us` of a transmission |
| `V3_LINK_SAMPLE` | One row per poll on the Gateway: `outcome`, `app`, `timing`, `rx_us` |
| `APP_PAYLOAD`, `V3_PAYLOAD_RESULT` | Acceptance on the Gateway, result on the Client |
| `ADR_APPLY`, `ADR_PROBE` | DATA SF of a Grant, end of an SF trial |
| `SECURITY_TIMING`, `SECURITY_MEMORY`, `ADR_TIMING` | Longest crypto and radio setup times, free memory |
| `AIRTIME` | `tx_us`, `refused`, `frames_deferred`, `window_used_us` |

## P1. Compare the group selection rules

Needs eight Clients that work and a test application, which this repository
does not contain. Until it exists the sample age is NOT MEASURED, and a
comparison with the default firmware can report only the time between
deliveries, ACKs and airtime. With one Client both modes poll the same
Client. At SF7 and 32 B a frame holds three Clients, so the order matters
from four Clients on. Four Clients are enough to check this procedure, not to
measure the effect.

1. Keep Gateway, registry, positions, power, SF rule and payload limit the
   same. Give Clients 2 and 3 a report period of 30 s and the others 300 s.
2. Build both modes and check `scheduler=ROTATION` and
   `scheduler=FRESHNESS` in `SCHEDULE_CONFIG`. Flash every board with the
   image of the current mode. With the Freshness Mode image, give the
   installer `--build-dir .pio/build/heltec_freshness`.

   ```sh
   pio run -e heltec_wifi_lora_32_V3_secure
   pio run -e heltec_freshness
   ```

3. Build the test application on `FirmwareRuntime` without the managed
   delivery store, on Gateway and Clients. The default `Esp32Firmware`
   always attaches that store and then refuses a second queue
   (`delivery_queue_conflict`, `delivery_adapter_requires_on`). Use
   `workload=application`, a `LATEST_VALUE` queue of capacity 1, the default
   attempt limit, no record header, and 8 B samples. Log the sample ID and
   generation time on the Client side and the acceptance time in the Gateway
   callback, in RAM, both on one common clock ([P4](#p4-measure-relative-clock-drift)).
   Second 0 is the start of the workload after all boards may transmit.
   Give each Client the same phase in both runs of a pair.
4. Run at least six pairs of runs with eight Clients and alternate which
   mode goes first. With three pairs a two-sided signed-rank test cannot give
   a p-value below 0.25, with six the lowest is 0.031. Use 900 s of warm-up and at least 2700 s of observation. Extend
   both runs of a pair equally until the observation has 80 sent frames and
   six generated samples per slow Client. Every Client needs an accepted
   sample in the warm-up. Under the 1 % limit 80 sent frames take about
   9 h (calculated from nine frames per 61 min), so six pairs take more
   than 108 h.
5. Optional: record the time at entry and return of
   `MulticlientLink::nextGroup` in RAM for at least 100 calls per mode.
   The firmware calls it once per grid point, also when the airtime limit
   then holds the frame.
6. Export `deliveries.csv` with `node_id,period_s,sample_id,rx_s,generated_s`
   in seconds from second 0, warm-up included, and score it with `--deliveries` and `"case":"mixed"`. The tool calculates
   the mean age divided by the period and the share of time above twice
   the period for each Client. For a longer observation set
   `mixed_observation_seconds` in the run description of both runs.

Accept the comparison when every Client delivers, no sample ID repeats,
each ACK has an acceptance on the Gateway, and the airtime and schedule
checks pass in both runs. Report the difference per pair and per Client.

### Two-board conformance test

Two boards can test hypothesis 4a. This is a conformance test: it asks whether
the board selects as the host code does, and not whether the data are younger.
The registry holds eight Clients of which one exists. A frame holds at most
three, so the modes can choose different groups. Whether they do is a separate
check on the predicted trace.

| Item | Design |
|---|---|
| Factor | Selection mode. Only the Gateway image changes. |
| Placement | Near: at least 3 m with line of sight. Far: median Request SNR at least 10 dB lower, with at least 60 % of the polls answered. The SNR covers heard Requests only, so the share of answered polls is reported with it. Pairs 1 and 2 are Near, pairs 3 and 4 Far. |
| Control | One registered Client, 120 sent frames in each mode. Both modes must poll it in every frame. |
| Repeats | Four pairs of runs, two in each placement. A run has 600 sent frames, 150 min without a duty limit. |
| Order | Rotation Mode first in pairs 1 and 4, Freshness Mode first in pairs 2 and 3 |
| Fixed | Commit, frequency, power, 32 B payload, antenna height and direction, supply. DATA at SF7 by the build option `ADAPTIVE_LORA_FIXED_SF_COMPARISON`, because the SF rule would change it. The Client makes a sample every 3 s, so it always holds one. |
| Prediction (`MODEL`) | Share of frames that poll the live Client when 20 % of its polls fail. Frames 1 to 60: 0.67 in Freshness Mode, 0.33 in Rotation Mode. Frames 481 to 600: 0.17 and 0.33. [Log](../../logs/test/iteration-088-bench-selector.log) |
| Primary result | That share in both windows, as four paired differences |
| Log of each frame | Session and frame number, sent-frame count, whether the Beacon counted, group, desired and reserved DATA SF, Request SF, payload limit, and for each member Request, accepted DATA and duplicate |
| Check of the manipulation | The predicted groups of the two modes differ in a share of frames that is stated before the run. |
| Check of hypothesis 4a | The logged inputs are fed to the selection code on a host, and every group is compared. |
| Stop | After four valid pairs. A run is invalid after an unplanned reset, lost log lines or a wrong setting, judged before the outcome is computed. It is repeated once, and both are reported. |

The script that replays the logged inputs does not exist yet. At 1 % duty about
nine full exchanges fit in an hour, so 600 of them would take about 67 h. Frames
that poll only absent Clients end after the Request slots and use less airtime, so the
run can be shorter. Its duration needs its own prediction.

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
   type and SF: Request at SF9 and SF10, DATA at SF7 to SF10. List the SFs
   that did not occur.
3. Calculate each slot start from the
   [calendar in the source](../../src/common/protocol/multiclient_protocol.cpp).
   The reference is the board's own completion of the Beacon for Request and
   Grant, and of the Grant for DATA and ACK bitmaps: TX_DONE on the Gateway,
   RX_DONE on a Client. A Beacon starts on
   the frame grid of its Gateway session. If the start of the grid is not
   recorded, the absolute Beacon error is NOT MEASURED.
4. Export `timing.csv` ([format](#files-for-the-scorer)).

| Quantity | Limit |
|---|---|
| Start of Beacon, Request, DATA | From 0 to below 60 ms after the slot start |
| Start of Grant, ACK bitmap | From 0 to below 220 ms after the slot start |
| End of Request, DATA | From 80 ms before to below 80 ms after the nominal end |
| End of Beacon, Grant, ACK bitmap | From 80 ms before to below 240 ms after the nominal end |
| SF change until the receiver is ready | Below 20 ms |
| Longest turnaround plus longest SF change | At most 80 ms |
| Receiver restart | At most 80 ms |

Report p50, p99 and maximum per packet type and SF, and missed slots
separately. [Constants](../../src/common/protocol/multiclient_protocol.h)

## P4. Measure relative clock drift

The Beacon check assumes at most 100 ppm between two boards (ADR-069).

**Estimate without instruments.** Both logs carry the clock of their own
board. A Client starts its Request at a fixed delay after the Beacon
arrives, so the Gateway's `V3_BEACON_TX` and the Client's `V3_REQUEST_TX`
of the same frame mark nearly the same moment on both clocks.

1. Capture one Gateway with one Client for at least two bursts without a
   reset, 9000 s with `ID_920_923`. Use one Gateway session only. More
   Clients would change the Beacon length and the Request slot.
2. Take `uptime_us` of both lines with `result=started` for every common
   `frame_id` and write `clocks.csv` with `gateway_us,client_us`.
3. Fit a line. The slope gives the drift:

   ```sh
   python -c "import csv,sys,statistics as s; r=list(csv.DictReader(open(sys.argv[1]))); x=[int(i['gateway_us']) for i in r]; y=[int(i['client_us']) for i in r]; f=s.linear_regression(x,y); e=[b-f.slope*a-f.intercept for a,b in zip(x,y)]; print('ppm',1e6*(f.slope-1),'residual_us',min(e),max(e))" clocks.csv
   ```

The spread of the residuals divided by the time span approximates the
uncertainty. Both lines include the software delay of the launch.

**Calibrated value.** Needs the P3 setup with a calibrated clock. Record at
least 240 Beacon and 240 Request starts over at least 2 h, fit each board
against the instrument clock and compare the slopes. Repeat for both halves
of the run. For P1 keep slope and intercept of every board: time on the
common clock = (board time − intercept) / slope. Report the residuals.

Accept the assumption for the observed temperature if the absolute drift
plus the uncertainty is at most 100 ppm. Also check that no `V3_DROP` with
`result=beacon_off_lattice` appears for a real Beacon. The validation limit
for one 15 s frame is stricter: 1 ms, about 67 ppm.

## P5. Measure restart recovery

1. Start a capture of one pair and wait for five confirmed frames. Press
   RESET and note the time. Use a new capture for each trial, ten trials
   per role, spread over the phases of a frame.
2. Take the host time of the BOOT line from the `.chunks.jsonl` journal and
   of the first `APP_PAYLOAD` with a new `boot_id` or a new Gateway session,
   with its `result=accepted` on the Client. The difference is the recovery
   time from boot. The time from the button to BOOT needs a scope on the
   reset line.
3. Record `uptime_us` of `RADIO_INIT` and check that its `result` is not
   `failed`. The first `STATUS` line follows also after a failed or delayed
   radio start. For the time to a usable console send `status` and take the
   answer.
4. Fix a time limit before the trial: the 3656.25 s wait where a duty-cycle
   limit applies, plus eight polls at the spacing of the profile. Without a
   duty-cycle limit use at least 16 frames.

Host times include the delay of the USB bridge. Accept a trial when delivery with ACK returns within eight polls after
transmission is allowed again, the Client's `session_floor` never falls,
and the pressed resets explain every BOOT line. Report mean, maximum and
the number of trials that reached the time limit.
[Restart behavior](OPERATIONS.md#recovery-procedures)

## P6. Isolate control and DATA loss with attenuation

Needs a shielded conducted pair, a calibrated step attenuator, a fast RF
switch that keeps 50 Ω in every position, and the P3 probes with an RF
detector.

1. Find a setting with no loss. Then alternate runs with and without added
   attenuation, one packet type per run: Beacon, Grant, ACK bitmap or DATA.
2. Switch the attenuation before the preamble of the target packet and back
   before the next packet. Confirm with the RF trace that only the target
   was affected.
3. Collect at least 100 packets per type and setting. Count them as follows:

| Packet | Received | Lost |
|---|---|---|
| Beacon with a sample waiting | Request started | No Request |
| Grant | `ADR_APPLY` on the Client | `V3_GRANT_RX` with `result=no_matching_grant` |
| ACK bitmap, with its round known from the RF trace | `V3_PAYLOAD_RESULT` with `result=accepted`, or `V3_BITMAP_RX` with `result=missing` | `V3_BITMAP_RX` with `result=unknown` |
| First DATA attempt | `first_received=yes` in `frames.csv` | `first_tx=yes` without reception |

Count ACK bitmaps per retry round, and only rounds for which the RF trace or
the switch fixture shows that this bitmap was sent and which round it was.
The Client log alone does not name the round: `accepted` and `unknown` log
the DATA frame, and only `missing` logs the ACK. Each round that closes
without acceptance writes one `V3_BITMAP_RX` line. With `log_dropped=0` the
number of these lines before `accepted` must agree with the trace. `unknown`
can also have a cause on the board, for example a bitmap that the Client
refused. Mark a round without both records, and every round after
`accepted`, as unobserved and not as lost. Report the final result of the
payload separately from the bitmap losses. Count retries separately. A missing Request can have other causes, so the
Beacon row measures the effect on the Request. Report unknown cases, RSSI,
SNR, SF and attenuation with each loss rate.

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
| 5 | Time on air | SET_TX to TX_DONE, 30 per packet type, 5 of them also in zero span | Within one symbol plus 1 ms of `lora::timeOnAirUs` |
| 6 | Duty cycle | Start and end of the detected RF signal, including ramp-up and ramp-down, on the clock of the logic analyzer. Gateway and one Client, eight registered Clients, ≥ 2 h without a gap. Largest sum in any 3600 s window: the scorer calculates it at every signal end. | ≤ 36.000 s per role in every window, nothing in the first 3656.25 s after a reset |
| 7 | SF change | First SetModulationParams until BUSY is low with the receiver on, SF9 to each DATA SF and back. 30 each. | Below 20 ms |
| 8 | Turnaround | TX_DONE to receiver ready, RX_DONE to next SET_TX. 30 each. | With step 7 at most 80 ms |
| 9 | Receiver restart | RX_DONE or refused TX to receiver ready. 30. | ≤ 80 ms |
| 10 | Late start | Every transmission of step 6 as in P3 | Inside the P3 limits |
| 11 | Drift | Beacon TX_DONE against Client RX_DONE, ≥ 240 frames or 2 h | ≤ 1 ms per 15 s |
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
| A4 | `outage_ms`, `latest_client_link_lost_ms`, `clients_without_link_lost`, `starts_after_link_lost`, `clients_without_recovery` | Time of the power cut and return. Send `health` to each Client near 135 s. Count `result=started` lines before the return. |
| A5 | `registered_clients`, `turns_to_unreachable`, `wrong_unreachable_ids`, `other_client_deliveries` | Count the polls of the removed Client in `V3_LINK_SAMPLE` and read `first_unreachable` |
| A6 | `worst_sink_us` | Gateway `DELIVERY` line under the real load |
| A7 | `healthy_seconds`, `history_write_delta`, `log_drop_delta`, `in_run_boots` | `status` at the start and at the end, and every BOOT line between them |
| A8 | `induced_brownouts`, `uncounted_brownouts`, `first_hold_boot`, `recovered_boards`, `unrecovered_boards` | Compare each supply event with `brownouts` in `HEALTH`. A board has recovered when delivery with ACK returns. |
