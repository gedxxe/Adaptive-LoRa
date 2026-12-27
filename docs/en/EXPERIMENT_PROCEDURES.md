# Physical measurement procedures

[Setup](BENCH_RUNBOOK.md) · [Wire and calendar](SCHEDULED_LINK.md) ·
[RF profiles](RF_PROFILES.md)

## Rules for every measurement

Board timing, delivery and range are NOT MEASURED. Use BENCH for work on
boards in a controlled setup and FIELD for a deployment trial. Use
ANALYTICAL for the expected time from the calendar and MODEL for
channel simulations. Record each run's commit, image hash, build
environment, RF profile, antenna or cable and attenuation, supply, workload
and instruments. Fix the acceptance checks before taking data.

Use an approved RF setup. Keep the antennas or loads attached. Schedule
acquisition around the profile's [reset hold and pacing](RF_PROFILES.md#airtime-accounting).
Keep raw captures private. Use shared instrument timestamps for sub-slot
timing. Serial timestamps describe logged events and may lag actual RF edges.

<a name="p1-compare-the-group-selection-rules"></a>

## P1. Compare Adaptive Mode and Rotation Mode

### Two-board conformance test

Use one Gateway and one Client, with eight registered positions and only
one installed Client. Use the same credential generation, RF settings,
payload ceiling, report times and initial queue for both modes. Use the
default build for Adaptive Mode and `heltec_rotation` for Rotation Mode.
Run the pair procedure first with a clean link.

1. Capture both serial ports and RF edges. Start with empty queues.
   Confirm a usable signed Beacon and that an assigned empty Client
   slot has no DATA. Queue a sample before a Beacon. Queue another in a
   separate run after a Beacon but before sealing its own slot. In each
   case record the assignment and the chosen record at slot time. Run the
   second case in RAM and flash delivery modes. Log a busy submission
   separately from a queued record that missed its slot.
2. Match DATA TX and RX by session, frame and slot. Check that the
   next sent Beacon acknowledges that frame, including the correct
   `ackBack` when grid points were skipped. The first accepted DATA of an
   unconfirmed boot needs an echo. Verify Client acceptance and that
   the next confirmed DATA no longer needs one. Repeat with a refusal
   at the sink. The record stays pending. Then permit the record and verify
   the ACK. In a controlled setup repeat with one missed ACK Beacon and
   check that the application handles the repeated record.
3. Run [P3](#p3-check-slot-timing) and [P4](#p4-measure-relative-clock-drift)
   for signature verification, TX launch, spacing and drift. Run
   [P6](#p6-isolate-control-and-data-loss-with-attenuation) to observe an SF
   change. Correlate the scheduled and actual SF with the Gateway's DATA
   SNR and due-miss history, including a slot with an empty queue.
4. Turn the physical Client off across several due samples. Record which
   slots it gets while absent, including advertised SF. Turn it on again.
   Check that it resumes only in an assigned slot, uses a new boot number
   and obtains an echo before it reports acceptance. Repeat [P5](#p5-measure-restart-recovery)
   with the Gateway restart.
5. Repeat in the other mode, with the same workload and off/on times
   relative to the observed Beacon grid. Counterbalance run order.
   Decode every roster and compare its order, the slots used by the one
   active Client, wait in sent frames, wait in seconds, delivery delay,
   acceptance and charged airtime. Rotation follows registry order from
   its cursor. Adaptive Mode uses its priority order. All eight positions
   can fit a frame under the nominal calendar, so compare order and
   timing even when both modes allocate the same slots. This case does
   not establish a capacity or age advantage.

Stop and record any TX outside a slot, wrong ACK, unexplained missed
deadline or profile violation. Repeat after diagnosing the failure.

## P2. Measure energy per delivered sample

Log current and voltage on each board and integrate their product
over the run. Include idle time, pacing and retransmissions. State which
outputs or peripherals are enabled. Divide by the count of unique records
accepted by the sink. Report the matched run duration and workload.

## P3. Check slot timing

Observe real RF start/end, radio completion and radio setting changes on
a shared time base. Use a bench trace build if the stock image lacks an
edge. Record added instrumentation and its overhead. Check the stock
image's RF edges separately.

| Check | Record | Design check |
|---|---|---|
| Beacon verification | Client RX_DONE, verification entry/exit, slot ready | Verify work and retune finish in time for the first slot. Compare signature time with the 300 ms verification budget and the complete path with the 340 ms gap. |
| DATA launch | Beacon end, assigned slot start, RF start, DATA SF | DATA starts in the announced slot within the 60 ms launch window. Use the actual slot position and advertised ceiling to compute the start. |
| DATA end to next slot | RF end, receive work, next retune / RX ready, next planned slot start | There is time for CCM, sink and retune before the next slot. Observe Gateway readiness even when the next position has no physical Client. With a long packet at latest launch, the design leaves 40 + 20 + 20 ms. |
| Last DATA to next Beacon | End of the last reserved slot, feedback snapshot, sign and RF start | The calendar and next Beacon stay within the planned grid and tail budgets. |

Test with the physical Client in the first, a middle and the last slot
across runs. Record any position you cannot obtain. Repeat with the
maximum intended payload and SF and with the application sink enabled.
Log maxima, margin to deadline, sample count and late events. The
`SECURITY_TIMING` maxima are a cross-check of software work.

## P4. Measure relative clock drift

Capture the Gateway's Beacon edges and Client slot edges against one
calibrated instrument clock. Capture each board's locally timestamped
events for those same edges. Fit local time against instrument time
for each board. Report the difference of slopes in ppm, residual error,
temperature and run length. Include a run with paced Beacons and a run
with deliberately missed Beacons. Compare drift across the largest
observed grid gap with the remaining launch and receive margins.
Check that a Client missing synchronization does not transmit from a
stale assignment.

## P5. Measure restart recovery

With a pending record, restart the Gateway once after DATA and before
its next Beacon. Mark reset, new `V8_SESSION`, first transmitted Beacon,
first accepted DATA and first confirmed ACK. Check that the Gateway
does not transmit before the [restart hold](SCHEDULED_LINK.md#frame-grid)
and the airtime account permit it. Report the protocol hold, the airtime
hold and the total service gap separately. Verify the Client waits for
the new session and that the sink does not add a duplicate stored copy.
Repeat with a Client reboot and compare the persisted boot number
change and first post-restart echo.

## P6. Isolate control and DATA loss with attenuation

Use a shielded or conducted setup and log calibrated attenuation.
Start on a clean path, then adjust attenuation to cross a DATA SF
threshold while keeping the Beacon receivable. Record per-slot SNR,
scheduled SF, due status, misses and first successful DATA after an
SF change. Restore the path and observe the return to a lower SF.
If symmetric attenuation also loses the Beacon, label the case as
control loss. Record the independent Beacon and DATA counts.
Use the [SF rule](SCHEDULED_LINK.md#adaptation-and-recovery) when scoring,
including its hysteresis and treatment of due misses.

## P7. Check the airtime limit and faults

Under an authorized limited profile capture a full regulatory window after
startup and around an ordinary reset. Sum measured RF duration in every
sliding window for each transmitter. Check the restart charge, Beacon
spacing and deferrals against `AIRTIME`. Compare the charged time and
RF airtime separately. Keep the RF setup safe when testing a missing
profile, refused configuration or radio startup failure.

## RF validation

Use calibrated attenuation and a rated load. Measure conducted power and
frequency error with a spectrum analyzer. Record occupied bandwidth with
the applicable measurement definition, cable loss and calibration. Estimate
EIRP from conducted power, antenna gain and feeder loss and state the
uncertainty. Measure packet airtime with an RF detector and the duty with
the P7 trace. Compare against the selected profile's [sources](RF_PROFILES.md#sources).
An authorized radiated compliance measurement uses its prescribed method.

## Industrial trial

After bench acceptance, start with one Gateway and one Client, then
increase to eight Clients as the setup permits. Use the same roles, RF
configuration, aggregate sample stream and trial duration in paired runs.
Alternate the order of Adaptive Mode and Rotation Mode. Record periods of
interference and outages and retain failed runs. Report per-Client
delivery, delay, normalized age, availability, duplicate acceptance,
airtime, energy and changes of SF. Give the run count and spread as well as
the aggregate. Keep the physical layout and payload data private.

## Files for the scorer

Keep a manifest, both event streams, sampled roster and ACK metadata,
RF edges and sink outcome records. Include the clock basis and run
boundaries. Join by session, frame, slot and a private record ID.
Log each case's expected result, observed result and evidence class.
Check `V8_BEACON_TX`, `V8_BEACON_RX`, `V8_DATA_TX`, `V8_DATA_RX`,
`V8_SESSION`, `AIRTIME`, `DELIVERY` and `QUEUE`. If the scorer does
not parse these events, evaluate the same checks from aligned captures.

### Record the fault tests

For each injected event record its time, affected role and expected
hold, refusal or recovery. Keep the preceding and following Beacons,
DATA, ACK and sink entries. Mark an unobserved event or unavailable
instrument explicitly. Report NOT MEASURED for every case not run.
