# Physical experiment procedures

Evidence class `BENCH`. All results are NOT MEASURED.

## Prepare the bench

1. Identify each board revision, RF variant and antenna connector. Fit
   a suitable 50 Ω antenna or terminated conducted path before applying
   power. Start with one Gateway and one Client. Expand after the pair
   delivers and acknowledges DATA.
2. Use a stable regulated 5 V supply with the input capability in the
   setup guide. Check supply margin under TX load and verify polarity.
   Use one power path per board. Keep USB power and external supplies
   from driving the same rail. Keep probe and UART signals from
   back-powering a board. [Before powering](BENCH_RUNBOOK.md#before-powering-a-board)
3. Use an authorized RF setup. For conducted tests, measure end-to-end
   path loss at the provisioned frequency and fit the required filter.
   Use a shielded enclosure or rated attenuators and terminations. A
   nearby Client still needs its role record to permit TX. Verify actual
   antenna gain, feeder loss, power, EIRP and airtime for the selected
   profile. [RF profiles](RF_PROFILES.md) · [Bench validation](BENCH_RUNBOOK.md#validate-the-radio-on-the-bench)
4. Install one credential generation for the test network. Use the same
   release, wire revision and options on all test boards within a run.
   Record build hashes and the profile and role of each board. Perform
   no eFuse, Secure Boot or flash-encryption operation. [Setup guide](BENCH_RUNBOOK.md#provision-a-new-network)
5. Save a run record outside Git. Record instrument models, calibration,
   sample rates, probe points, fixture version, temperature, state of
   the display, planned fault times and timebase alignment. Keep private
   raw logs and instrument captures with the record. [Run record](../../logs/test/RUN_RECORD_TEMPLATE.md)

## Capture and join the serial streams

Run with the project Python and close any serial monitors. Replace the
example ports and the new run directory. List Client ports in node-ID
order. Extend the duration for the required observation count and any
profile-imposed airtime wait. Port opening can reset a board. Establish
the baseline after the ports are open and keep intentional resets in a
separate capture.

```powershell
$run = 'PRIVATE_RUN_DIRECTORY'
$ports = @('--gateway', 'COM_GATEWAY', '--client', 'COM_ID2')
python tools/capture_bench.py @ports --seconds 3720 --out $run
python tools/capture_join.py $run --out (Join-Path $run 'frames.csv')
$frames = Import-Csv (Join-Path $run 'frames.csv')
```

Keep `capture.json`, per-port `.log` files and `.chunks.jsonl` journals.
Confirm `COMPLETE` in the capture manifest and check its quality flags.
Capture the following firmware lines at startup and shutdown. The tool
sends `status` at both boundaries by default. Use `health` with a
separate monitor session for extra counters when needed.

| Serial match | Fields to retain |
|---|---|
| `event=STATUS` and `event=CONFIG` | `fw`, `build_id`, `protocol`, `log_dropped`, `role`, `node_id`, `hello_interval_ms`, `workload`, `stored_schema` |
| `event=RF_PROFILE` and `event=RF_CONFIG` | `profile`, `revision`, `tx_allowed`, `frequency_khz`, `tx_power_dbm`, `control_sf`, `data_sf` |
| `event=SECURE_PROFILE` and `event=SCHEDULE_CONFIG` | `schedule_version`, `session`, `session_floor`, `scheduler`, `adr_rule`, `adr_options`, `registered_count`, `period_us`, `payload_ceiling_bytes` |
| `event=AIRTIME` | `tx_us`, `refused`, `reserved_tx_us`, `frames_deferred`, `window_used_us`, `window_limit_us` |
| `event=HEALTH` and `event=DELIVERY` | `reset`, `hold_ms`, `radio`, `authenticated`, `app_accepted`, `app_refused`, `frame_duplicates` |
| `event=V3_LINK_SAMPLE` | `gateway_boot`, `client_boot`, `frame_id`, `source_id`, `outcome`, `app`, `timing`, `rx_us` |
| `event=APP_PAYLOAD` | `source_id`, `boot_id` (Client), `frame_id`, `bytes` |
| `event=ADR_APPLY` | `node_id`, `frame_id`, `sf` |
| `event=V3_DATA_TX`, `event=V3_PAYLOAD_RESULT` | `node_id`, `frame_id`, `boot_id` (Client), `sf`, `result`. A launch reports `started`. A confirmed payload reports `accepted`. |

Use the receiver's local timestamps and instrument edges for timing.
Chunk timestamps align the serial files coarsely. Exclude partial frames
at each capture boundary. Mark missing streams, new log drops and
ambiguous reboot joins before counting packets. Trace repeated frame IDs
from the raw streams within the matching Gateway boot segment.
[Capture details](BENCH_RUNBOOK.md#save-the-results)

## P1. Compare the group selection rules

1. Use two, four and eight boards total, with one serial port per board
   and a shared logic-analyzer or fixture trigger. Keep the Gateway, registry,
   Client IDs, placement, RF path, ADR and payload ceiling fixed within a
   pair of runs. Give node IDs 2 and 3 a 30 s period when present. Give
   other Clients a 300 s period. At two boards use node 2 at 30 s.
2. Build and flash all boards for each rule. Use separate build
   directories and the same source commit. Confirm `scheduler=ROTATION`
   and `scheduler=FRESHNESS` in the corresponding `SCHEDULE_CONFIG`
   lines. Run each rule's assignments and build in its own shell. Use
   the upload command in the setup guide from that shell.
   [Build options](BUILD_OPTIONS.md#build-an-option-image)

   Run the Rotation Mode build in its shell.

   ```powershell
   $env:PLATFORMIO_BUILD_DIR = '.pio/bench-rotation'
   $env:PLATFORMIO_BUILD_SRC_FLAGS = '-DADAPTIVE_LORA_SCHEDULER=0'
   pio run -e heltec_wifi_lora_32_V3_secure
   ```

   Run the freshness build in its shell.

   ```powershell
   $env:PLATFORMIO_BUILD_DIR = '.pio/bench-freshness'
   $env:PLATFORMIO_BUILD_SRC_FLAGS = '-DADAPTIVE_LORA_SCHEDULER=1'
   pio run -e heltec_wifi_lora_32_V3_secure
   ```

3. For the age comparison, use an application fixture with an
   `application` role record on each Client and attach a `LATEST_VALUE`
   `PayloadQueue`. Use capacity 1 and the default attempt limit, with
   the record header off. Submit an 8 B synthetic sample with a per-Client
   sample ID and generation timestamp. Start the same generation phases from a
   common marker in each matched run. Log sample IDs and generation
   times on the fixture. Use the `FirmwareRuntime` receive callback to
   record the same IDs, node, boot, frame and Gateway time. Keep the
   callback bounded with RAM records and export after the run. Match
   the records to `V3_LINK_SAMPLE` with `app=accepted`. The stock
   receiver provides `APP_PAYLOAD`. Align all fixture clocks to the
   common reference using the P4 clock fit with its intercept. A stock
   comparison can report per-Client delivery gaps, ACKs and airtime.
   Record age as NOT MEASURED until the application fixture supplies
   both generation and acceptance timestamps.
   [Payload integration](SCHEDULED_LINK.md#integration) · [B13](../agents/BACKLOG.md#bench-work)
4. Record Gateway loop time and selection time with a bounded RAM trace
   of `esp_timer_get_time()` at entry and return of
   `FirmwareRuntime::loop` and `MulticlientLink::nextGroup` in an
   instrumented fixture. Export after the run. Include both selections
   of a sent frame and keep separate stock builds for the delivery
   comparison if instrumentation changes the timing. `SECURITY_TIMING`
   and `ADR_TIMING` give crypto and PHY maxima. They provide context for
   the trace. Capture at least 100 selection calls per rule.
5. Run three matched pairs per board count. Alternate the starting
   rule between repetitions. Start the workload clock after all boards
   become eligible to transmit. Use a 900 s warm-up, then 2,700 s of the
   same steady workload per capture. Qualify each run with at least
   80 complete sent frames in the observation window and six generated
   samples per slow Client. Extend both runs of a pair equally if the
   airtime profile requires it. Report failures and ties as observed.
6. Join the firmware logs and review matched application and ACK results.
   Export `deliveries.csv` with `node_id,period_s,sample_id,rx_s,generated_s`
   on the common clock. Include warm-up rows to establish the initial
   age. Calculate per-Client age and time above twice its period over
   the specified window using the commands below. Compute per-Client
   delivery gaps from `rx_s`. Report paired per-run differences and
   per-Client spread. Record the `AIRTIME` charge delta with the times
   of its status snapshots. For steady-window airtime, sum the measured
   TX durations inside the same window using the P3 traces.

   ```powershell
   $start = 900.0
   $stop = 3600.0
   $rows = Import-Csv (Join-Path $run 'deliveries.csv')
   foreach ($group in ($rows | Group-Object node_id)) {
       $period = [double]$group.Group[0].period_s
       $freshest = $null
       $at = $start
       $area = $over = 0.0
       $events = @($group.Group | Sort-Object { [double]$_.rx_s })
       $events += [pscustomobject]@{rx_s = $stop; generated_s = $null}
       foreach ($event in $events) {
           $rx = [double]$event.rx_s
           $gen = $event.generated_s
           if ($rx -gt $stop) { continue }
           if ($rx -gt $at) {
               if ($null -eq $freshest) { throw "Missing warm-up delivery for $($group.Name)" }
               $span = $rx - $at
               $area += ($at - $freshest + $span / 2) * $span
               $over += [Math]::Max(0, $rx - [Math]::Max($at, $freshest + 2 * $period))
               $at = $rx
           }
           if ($null -ne $gen -and ($null -eq $freshest -or [double]$gen -gt $freshest)) {
               $freshest = [double]$gen
           }
       }
       [pscustomobject]@{node_id = $group.Name; aoi_norm_mean = $area / (($stop - $start) * $period)
                        time_over_2T = $over / ($stop - $start)}
   }
   ```

Accept a comparison when every Client delivers, each confirmed ACK
matches an application acceptance, and airtime and P3 timing checks
pass. Check repeated `sample_id` values per Client and report duplicate
sink observations. Keep logging faults, missing fixture data and
unmatched runs in the record. Apply the same criteria to both rules.

## P2. Measure energy per delivered sample

1. Use a two-channel power analyzer, or a calibrated current probe or
   high-side shunt and differential voltage probe. Measure board input
   voltage and supply current together. Insert the shunt in the 5 V
   feed or clamp the probe around the feed conductor alone. Measure at
   the board side of the shunt. Use a USB power breakout or isolate the
   monitor's VBUS so the instrument sees the only power path.
2. Capture the Gateway and one Client on the common clock, with scope
   triggers on the radio DIO1 and NSS lines. Zero the current probe,
   record shunt tolerance if used, verify the probes capture the TX
   transitions without clipping, and record the voltage drop in the
   measuring path. Include the board supply trace across idle, RX,
   crypto and TX phases. Keep the display state fixed.
3. Capture three runs at a fixed workload and build, each with at least
   30 distinct accepted samples from the instrumented Client and 30
   across the Gateway. Integrate through all complete frames in the
   chosen interval, including idle time and trials. Count distinct
   `sample_id` values per source using the P1 fixture and reconcile those
   rows to `V3_LINK_SAMPLE` with `app=accepted`. Capture `AIRTIME`,
   `V3_DATA_TX`, `V3_BITMAP_TX`
   and `V3_PAYLOAD_RESULT`. Report the Gateway denominator across all
   Clients and the Client denominator for that Client alone.
4. Export one `power.csv` per role with `time_s,voltage_v,current_a` and
   trim both ends to the same complete-frame boundaries as the sample
   count. Set `$samples` to the distinct count for that role. Integrate
   with the trapezoid rule, using volts and amperes.

   ```powershell
   $trace = @(Import-Csv (Join-Path $run 'power.csv'))
   if ($samples -lt 30 -or $trace.Count -lt 2) { throw 'Incomplete energy cohort' }
   $joules = 0.0
   for ($i = 1; $i -lt $trace.Count; $i++) {
       $a = $trace[$i - 1]
       $b = $trace[$i]
       $dt = [double]$b.time_s - [double]$a.time_s
       if ($dt -le 0) { throw 'Power timestamps must increase' }
       $joules += $dt * ([double]$a.voltage_v * [double]$a.current_a +
                         [double]$b.voltage_v * [double]$b.current_a) / 2
   }
   [pscustomobject]@{joules = $joules; joules_per_delivered_sample = $joules / $samples}
   ```

Accept only calibrated, continuous traces with a matched nonzero
delivery cohort and a stable board supply. Report energy, instrument
uncertainty, interval duration and the denominator for each role.

## P3. Check timing against the production windows

1. Use a shared logic analyzer at 25 MS/s or faster, with 3.3 V
   thresholds and a ground at each radio shield. Probe SX1262 NSS
   (GPIO 8), SCK (9), MOSI (10), BUSY (13) and DIO1 (14) on both boards.
   Use a directional coupler and zero-span analyzer or envelope detector
   to check five RF bursts against the SPI and DIO1 edges.
   [Board profile](../../include/board_profile.h)
2. Decode SET_TX and its NSS deassertion as the launch marker. Label
   TX_DONE and RX_DONE from DIO1 and the decoded radio command context.
   Collect 30 launches, completions and re-arms per packet type and SF
   tested. Include the SF9 and SF10 Request cases and DATA SF7–SF10.
   Use P6's conducted attenuation to exercise higher SF and retries.
   List unattained SFs and missing events explicitly.
3. Capture `V3_BEACON_TX`, `V3_REQUEST_TX`, `V3_GRANT_TX`,
   `V3_DATA_TX` and `V3_BITMAP_TX` with `uptime_us`, `frame_id`,
   `sequence`, `sf`, `toa_us` and `result` where present. Retain
   `V3_CONTROL` with `result=completion_missing_or_late`, `V3_LINK_SAMPLE`
   with `timing=invalid`, and TX results `launch_late`,
   `security_launch_late`, `radio_launch_late` and `deadline_miss`.
   Save `SECURITY_TIMING` and `ADR_TIMING`.
4. Reconstruct the slot start using the production calendar for the
   captured roster, Grant and retry mask. Read the clear scheduler
   fields from TX buffer transfers in the SPI trace. Use the Beacon
   completion on each board as its anchor for `Roster::requestStart`
   and `Roster::grantStart`. Use that board's Grant completion as its
   anchor for `Plan::dataStart` and `Plan::feedbackStart`, including
   retries. Retain the bitmap's retry mask for the next round. Record the
   first scheduled `nextBeacon_` of the session in an instrumented RAM
   trace as in P1. Map this lattice origin to the instrument clock
   using P4. A trace with
   only Beacon launch edges gives the relative lattice spread. Record
   absolute Beacon launch error as NOT MEASURED if the origin is
   missing. [Calendar](../../src/common/protocol/multiclient_protocol.cpp)
5. Export `timing.csv` with `direction,kind,slot_us,edge_us,air_us` on
   the same timebase. Use `TX` or `RX` and packet types `Beacon`,
   `Request`, `Grant`, `DATA` and `Bitmap`. Match the RX prediction to
   the slot at the receiving node. Measure retune from modulation
   change to RX ready and turnaround from DIO1 to RX ready or SET_TX.
   Apply the RX window to scheduled Request, Grant, DATA and bitmap
   receptions. P4 checks Beacon reception against the Client lattice.

   ```powershell
   Import-Csv (Join-Path $run 'timing.csv') | ForEach-Object {
       $offset = [double]$_.edge_us - [double]$_.slot_us
       $signed = $_.kind -in @('Grant', 'Bitmap')
       if ($_.direction -eq 'TX') {
           $late = if ($signed) { 220000 } else { 60000 }
           $pass = $offset -ge 0 -and $offset -lt $late
       } elseif ($_.direction -eq 'RX' -and $_.kind -ne 'Beacon') {
           $offset -= [double]$_.air_us
           $late = if ($signed) { 240000 } else { 80000 }
           $pass = $offset -ge -80000 -and $offset -lt $late
       } else { throw 'Use P4 for Beacon RX' }
       [pscustomobject]@{direction = $_.direction; kind = $_.kind; offset_us = $offset; pass = $pass}
   }
   ```

Accept only SET_TX edges inside the corresponding launch windows.
Check retune against the 20 ms lead, RX re-arm against the 80 ms
receive half-window and worst retune plus worst turnaround against
the 80 ms radio guard. Check BUSY against the bench runbook. List
missed slots separately from captured edges, and report p50, p99 and
maximum by type and SF. These are configured timing limits.
[Window constants](../../src/common/protocol/multiclient_protocol.h) · [Bench acceptance](BENCH_RUNBOOK.md#validate-the-radio-on-the-bench)

## P4. Measure relative clock drift

1. Use the P3 wiring and a calibrated common timebase. Record
   temperature and keep both boards running for at least 2 h. Use one
   Client with a fresh sample each frame. Keep the capture continuous
   or use timestamped instrument segments without resetting the timebase.
2. Match at least 240 Gateway `V3_BEACON_TX` lines and at least 240
   Client `V3_REQUEST_TX` lines with `result=started` to their respective
   SET_TX edges. Use the session, frame and the packet identity in the
   SPI trace. Fit each MCU's `uptime_us` against the shared instrument
   time at that board's own launch. Record per-board residuals. This
   controls for the difference between packet propagation and MCU
   clock rate. Retain `V3_DROP` with `result=beacon_off_lattice`.
3. Export `clocks.csv` with `role,reference_us,uptime_us` and no boot
   boundaries within either series. Calculate slope on each board and
   the ratio in ppm. Convert a board timestamp to reference time as
   `(uptime_us - intercept_us) / slope` within the calibrated segment.
   Repeat the calculation for the first and second halves to report
   drift stability.

   ```powershell
   function Get-TimerFit($edges) {
       $ref = ($edges.reference_us | Measure-Object -Average).Average
       $local = ($edges.uptime_us | Measure-Object -Average).Average
       $numerator = $denominator = 0.0
       foreach ($edge in $edges) {
           $dx = [double]$edge.reference_us - $ref
           $numerator += $dx * ([double]$edge.uptime_us - $local)
           $denominator += $dx * $dx
       }
       if ($denominator -le 0) { throw 'Insufficient clock baseline' }
       $slope = $numerator / $denominator
       [pscustomobject]@{slope = $slope; intercept_us = $local - $slope * $ref}
   }
   $edges = Import-Csv (Join-Path $run 'clocks.csv') | Group-Object role -AsHashTable -AsString
   $clientFit = Get-TimerFit $edges['client']
   $gatewayFit = Get-TimerFit $edges['gateway']
   [pscustomobject]@{relative_ppm = 1000000 * ($clientFit.slope / $gatewayFit.slope - 1)
                    client = $clientFit; gateway = $gatewayFit}
   ```

Accept the ADR-069 assumption for the observed conditions if the
absolute relative drift plus uncertainty is at most 100 ppm. Check that
each same-session Beacon lands within 80 ms plus 100 ppm of the elapsed
lattice gap, including gaps with skipped lattice points. Estimate the
Client's Beacon start from RX_DONE minus that packet's airtime. Predict
it from the previous accepted Beacon's start and the frame ID difference.
Apply the runbook's separate drift gate if using the capture for B10.
[ADR-069](DECISIONS.md#adr-069--beacon-lattice-and-beacon-freshness-schedule-revision-3) · [B10](../agents/BACKLOG.md#bench-work)

## P5. Measure restart recovery

1. Set up a healthy pair on the same conducted path as P3. Use a
   scope or logic analyzer on the RESET/EN or switched supply signal,
   and radio NSS and DIO1 of both boards. Use a reset switch or a
   rated supply interrupter. With a supply cut, isolate alternate
   power paths first.
2. Establish five complete delivered frames. Capture ten trials of a
   Gateway-only restart and ten of a Client-only restart. Stagger the
   reset phase across Request, DATA, feedback and idle intervals.
   Keep the peer powered and preserve the credential generation.
   Wait for five healthy frames again before the next trial. Record
   the reset release or restored-supply edge and the application
   acceptance of the first new sample after the reset. Use fresh
   sample IDs from the P1 fixture to identify a retry or repeat.
3. Capture `BOOT`, `RADIO_INIT`, `V3_SESSION`, `SECURE_PROFILE`,
   `HEALTH`, `AIRTIME`, `V3_BEACON_TX`, `APP_PAYLOAD`
   and `V3_PAYLOAD_RESULT` with `result=accepted`. Match the reset
   marker and the Gateway RX_DONE for the first new acceptance to the
   correct session and node. Use `V3_LINK_SAMPLE` with `app=accepted`
   as the firmware reference when using the P1 fixture. Match the
   Client ACK to that acceptance. Review the raw files for repeated
   frame IDs across Gateway boots.
4. Export `recovery.csv` with `case,trial,node_id,reset_release_s,accepted_s`
   on the common clock. Leave `accepted_s` blank for an unresolved
   trial and record its observation limit.

   ```powershell
   Import-Csv (Join-Path $run 'recovery.csv') | Group-Object case | ForEach-Object {
       $observed = @($_.Group | Where-Object { $_.accepted_s } | ForEach-Object {
           [double]$_.accepted_s - [double]$_.reset_release_s
       })
       $summary = $observed | Measure-Object -Average -Maximum
       [pscustomobject]@{case = $_.Name; observed = $observed.Count; trials = $_.Count
                        mean_s = $summary.Average; max_s = $summary.Maximum}
   }
   ```

Accept a trial when the Gateway sends the first Beacon of its new
session on the eligible lattice point. The first lattice point is one
frame plus the slot guard after session start. Under an airtime hold,
the Gateway advances to later lattice points. For either restart, check that the Client
follows the valid session and confirms new delivery within eight
eligible roster opportunities after TX becomes available. Start the
latency at reset release, including startup and holds. Check that
`session_floor` never moves back, a stale session earns no
acceptance, and the commanded resets account for all boot boundaries.
Set a time limit before each trial. Allow at least 16 lattice periods
on the unrestricted pair, plus the configured airtime wait and at
least eight opportunities at the profile's spacing when limited.
Record the timeouts in the denominator.
[Restart behavior](OPERATIONS.md#recovery-procedures)

## P6. Isolate control and DATA loss with attenuation

1. Use a shielded conducted pair, a calibrated step attenuator and a
   time-triggered RF switch or programmable attenuator rated for the
   transmitter output. Fit fixed pads and matched terminations so every
   switch position presents a 50 Ω load. Measure insertion loss across
   the full path. Use the P3 SPI and DIO1 probes plus an RF detector
   to align each attenuation step to actual on-air time.
2. Establish a low-loss reference with one Gateway and one Client.
   Offer a sample for every frame and verify the sample source and
   packet starts. At each attenuation setting, alternate matched
   reference and intervention runs. Apply attenuation to the target
   interval alone. Test Beacon, Grant, ACK bitmap and DATA in
   separate runs. Trigger before the expected preamble and restore
   the reference setting before the next packet starts. Qualify using
   the RF trace and record TX that never reached the radio separately.
3. Gather at least 100 eligible packet opportunities per type and
   setting. For Beacons, use a sent Beacon with a known pending Client
   sample and log the outcome as Request started or absent. Confirm
   Grants with `ADR_APPLY` or `V3_GRANT_RX` with
   `result=no_matching_grant`. For bitmaps, compare `V3_BITMAP_TX`
   to `V3_BITMAP_RX` and `V3_PAYLOAD_RESULT`. An expired bitmap
   receive window logs `result=unknown`. A valid bitmap without the
   Client's ACK logs `result=missing`. Use the final payload outcome
   for cumulative ACK delivery. For primary DATA, match `V3_DATA_TX` with
   `result=started` to `first_received` in the joined capture.
   Confirm application acceptance with `APP_PAYLOAD`. Count retries
   separately from primary attempts. Keep unobserved local receive
   windows and timing faults separate from the eligible RF cohort.
4. Export `loss.csv` with `condition,stage,eligible,matched`. Use
   `yes` and `no` for `eligible`. Use `yes`, `no` or `unknown` for
   `matched`. Record attenuation settings, `rssi_dbm`, `snr_db`,
   `snr_req`, `sf` and the direction for each cohort.

   ```powershell
   Import-Csv (Join-Path $run 'loss.csv') | Group-Object condition,stage | ForEach-Object {
       $eligible = @($_.Group | Where-Object eligible -eq 'yes')
       $misses = @($eligible | Where-Object matched -eq 'no').Count
       $known = @($eligible | Where-Object { $_.matched -in @('yes', 'no') }).Count
       [pscustomobject]@{cohort = $_.Name; eligible = $eligible.Count; known = $known
                        misses = $misses; miss_rate = if ($known) { $misses / $known }}
   }
   ```

Accept a comparison if the instrument trace confines attenuation to
the named packet interval, each cohort has at least 100 classifiable
opportunities, and the reference and intervention use the same profile,
load, build and timing criteria. Report unclassified observations,
separate control-stage outcomes and primary DATA outcomes. An absent Request can have several
causes. The Beacon comparison measures the effect of attenuation on
the Request opportunity.

## Results

| Evidence | Procedure | Quantities | Result |
|---|---|---|---|
| BENCH | P1, selection rules | Per-Client delivery, normalized age, time above 2T, airtime, loop and selection duration | NOT MEASURED |
| BENCH | P2, energy | Client and Gateway energy per distinct application acceptance | NOT MEASURED |
| BENCH | P3, timing | Launch and completion error, retune, turnaround, re-arm and BUSY | NOT MEASURED |
| BENCH | P4, drift | Relative MCU drift and same-session Beacon lattice error | NOT MEASURED |
| BENCH | P5, restart | Reset-to-delivery mean, maximum, censored trials and ACK | NOT MEASURED |
| BENCH | P6, attenuation | Control-stage misses, primary DATA misses, retries and application acceptance | NOT MEASURED |
