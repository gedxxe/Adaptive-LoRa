# Current state

One board pair has delivered readings and recovered from resets at close range. The next board checks are a Gateway restart on the current image, the displays, range (B4) and schedule conformance with a registry of 128 (B14). The owner handles the boards. [Board runs](../en/BUILD_MEMORY.md#iteration-104-board-runs) · [Next checks](#next)

Wire v11 is frozen. The confirming study found older data than tuned static TDMA under joint disturbances (`MODEL`). The code and logs call the baseline the calendar. [Plan 9 results](../research/README.md#wire-v11-in-unseen-networks-plan-9)

`python tools/check_consistency.py` compares the marked table with the source and the records. Keep its row names.

<!-- state:start -->
| Field | Value |
|---|---|
| Firmware | `0.4.0-alpha.1` |
| Default build | `heltec_wifi_lora_32_V3_secure` |
| Wire version | `11` |
| Schedule revision | `8` |
| Last iteration | 107 |
| Last error entry | ERR-340 |
| Last decision | ADR-132 |
| Next numbers | Iteration 108, ERR-341, ADR-133 |
| Work on boards | Owner |
<!-- state:end -->

## Scope of the current iteration

G5 remains open for the paper, board evidence and portable tooling. Work on the pair advances when the [runbook](../en/BENCH_RUNBOOK.md#the-first-tests-in-order) records a verdict and capture for B4 and B14. The portability check is passing Python tests in CI on macOS, Linux and Windows. [Iteration 105](../en/BUILD_MEMORY.md#iteration-105-one-set-of-tools-for-macos-linux-and-windows) · [CI](../en/CI.md)

G2 (rule) and G3 (unseen study, verdict *worse*) are closed. G4 (firmware) is done on the host. G1 (cause of the loss) is partly answered. The SF9 Beacon and rescue-slot collisions contribute. The contribution of open-slot collisions and independent replication remain open. The modeled repairs also leave the loss in place. [Gate definitions](HISTORY.md#scope-of-iteration-095) · [Weak-link runs](../../logs/test/iteration-095-weak-client-cause.md) · [Modeled repairs](../../logs/test/iteration-101-faults.md)

## What is frozen

- **Engine and rule of plan 9.** `FROZEN_ENGINE_COMMIT` in `tools/v11_unseen_study.py` names merge commit `90630206`. The planner is that of iteration 097, with the drain rule of ADR-128. Iteration 098 tried a form without the shorter step and refused it. The source now has the four repairs of ADR-131 on top, so the numbers of plan 9 stand for the engine before them.
- **Plan 9 itself**: scenarios, seeds, static TDMA settings, the limits of the verdict and now its result. Its cells and its evaluation seeds are used data and never fresh evidence again.
- **Wire v11**, schedule revision 8 and role record schema 3. The owner decided on 30 December 2026 not to open a new wire, so the loss against static TDMA stays a stated limit, below a Gateway limit of 1 % and also from 1 % on.

## Present numbers

In Plan 9, wire v11 with the default queue had an age ratio of **1.813 [1.742, 1.886]** against tuned static TDMA across 20 unseen networks with 24 seeds. At Gateway limits of 1 % and above the ratio was **1.703 [1.545, 1.876]**. Against wire v10 with the same planner and queue rule it was **0.519 [0.486, 0.554]**. Each value is a geometric mean of paired age ratios (`MODEL`). A ratio above 1 means older data with v11. [All Plan 9 comparisons](../research/README.md#wire-v11-in-unseen-networks-plan-9)

The report gives the stable-network and tuned ALOHA results, and the queue rules' effects on delivery and freshness. Plan 9 includes the drain rule, which cleared backlogs in single-Client host runs (`HOST_SM`) and can increase age for slower-reporting Clients in mixed networks (`MODEL`, ERR-293). [Development results](../research/README.md#iteration-096-model-results) · [Stable networks and ALOHA](../research/README.md#wire-v11-in-the-networks-of-plan-7) · [Accepted limit](../en/ERROR_LOG.md#err-293---neighbours-pay-for-the-drain-in-mixed-networks)

| Recorded checks for `main` at `604b267f` | Result |
|---|---|
| [CI run](https://github.com/gedxxe/Adaptive-LoRa/actions/runs/53299074853) of pull request 92, 2 January 2027 | Every job that ran passed, with the tools on Linux, macOS and Windows. The dependency review is off ([H23](#on-the-host)). |
| Native suites | 31 suites, 729/729 in Adaptive and Rotation Mode on macOS, and the static TDMA cases 5/5 (iteration 107) |
| Python tests | 545/545 (iteration 107) |
| Default image | 66,760 B static RAM, 4,920 B under the cap, and 497,848 B flash |
| [Nightly tests](https://github.com/gedxxe/Adaptive-LoRa/actions/runs/52882015266) and [setup on Windows](https://github.com/gedxxe/Adaptive-LoRa/actions/runs/52882015152) of the head of pull request 75 | Passed. No board was connected. |
| 30 simulated runs with faults at `c899a078`, not repeated since | No record lost from flash, no rescue packet outside its slot |

## Rules that stay in force

- No result of plan 9 starts another round of the rule. A change of the rule after it needs an ADR and a new study on scenarios that nobody has seen.
- Limits are written down before the first run and do not move after a result. Judge seeds are used once. A candidate that misses a limit is not adopted, and the result is recorded.
- Keep the static TDMA baseline at full strength. What helps both designs, such as another queue, is given to both.
- The repair of a fault needs a test that fails without it and a reader who did not write it.
- A mean over all Clients can hide a loss of some. Judge the neighbours separately, and check the cure of a queue in a network and not only with one Client, because one Client never meets a table with repeats.
- Eight seeds cannot resolve 3 % in a small network, where one seed scatters by about 0.1. Use more seeds and judge by the interval.
- A finding outside the scope gets one line under [Parked](#parked), and the work goes on. Only four faults interrupt it: a nonce used twice, an accepted record lost, the transmit-time limit broken, or a fault that makes the numbers of the study wrong.

### Parked

Numbers and reasons are in the [history](HISTORY.md#parked).

- P01 (128 Clients at 0.35 %) stays 1.8 to 1.9 times as old with every cause idealized. Not traced.
- Remedies for the loss against static TDMA at Gateway limits below 1 %. Places of their own, leases, a shorter Beacon and a second mode were refused with ADR-122. Persistent grants for stable Clients missed their limits in iteration 097.
- The first slot of a Client can come sooner than one rest after its last DATA of the span before. The effect was not examined.
- ERR-292 is a written limit: a comparison found no better rule for the move of the frame grid after a restart.

## In flight

Nothing to resume from an unmerged branch. Start from `main`. The records of closed work are in [BUILD_MEMORY](../en/BUILD_MEMORY.md) and [HISTORY](HISTORY.md).

## Next

1. When the owner is ready, run the remaining [pair checks](../en/BENCH_RUNBOOK.md#the-first-tests-in-order). Repeat the Adaptive Mode Gateway restart on the current image and inspect both OLEDs (ERR-319 to ERR-327). Then check range (B4) and repeat the schedule comparison with a registry of 128 (B14), which requires new credentials and the owner's approval. Close-range delivery, the processor times of B2 and B3, B7 through B9 and the reset runs already have [pair evidence](../en/BUILD_MEMORY.md#iteration-104-board-runs).
2. Write the test application that stamps generation and arrival on a common clock. [P1](../en/EXPERIMENT_PROCEDURES.md#age-of-the-data-with-eight-clients) needs it to measure data age. Then compare Adaptive, Rotation and static TDMA Mode on air when enough boards are available (B13), then proceed to the wider trial. [Board checks](#on-boards)
3. The owner handles the remaining CI settings (H23). [CI owner settings](../en/CI.md#owner-settings)

Boards on wire v7 to v10 are incompatible with the current image. A board that transmitted with older firmware must stay off for 1 h first. [Runbook](../en/BENCH_RUNBOOK.md)

## Milestones

Host tests of M1 to M6 and M8 pass. A milestone closes with a measurement on
boards and a saved log. M0 to M2 are IN PROGRESS, M7 is NOT STARTED, the
others are NOT MEASURED. The close-range runs give a first part of B1 to B3, B7 to B9 and the restarts, and the owner decides when a milestone closes.

| Milestone | Closes with |
|---|---|
| M0 Hardware and toolchain | B7 |
| M1 Radio start and provisioning | B1, B6, B9 |
| M2 First exchange of a pair | B1, by decision of the owner |
| M3 Beacon and TDMA timing | B3 |
| M4 Acknowledgment and repeated records, M6 recovery | B4 |
| M5 SF adaptation | B4 with matched runs |
| M7 Moxon antenna | A measured antenna comparison |
| M8 Many Clients | B4 with 4 and 8 Clients, then B13 |

## Closed iterations

Read the [build memory](../en/BUILD_MEMORY.md) for the record of each iteration and [HISTORY](HISTORY.md) for closed scopes.

<a name="scope-of-iteration-100"></a>
<a name="scope-of-iteration-099"></a>
<a name="scope-of-iteration-098"></a>
<a name="scope-of-iteration-097"></a>
<a name="scope-of-iteration-096"></a>
<a name="scope-of-iteration-095"></a>

[100](HISTORY.md#scope-of-iteration-100) · [099](HISTORY.md#scope-of-iteration-099) · [098](HISTORY.md#scope-of-iteration-098) · [097](HISTORY.md#scope-of-iteration-097) · [096](HISTORY.md#scope-of-iteration-096) · [095](HISTORY.md#scope-of-iteration-095) · [090 to 094](HISTORY.md#last-iteration)

## Open work

Remove an item when it is done and never reuse its number. B5 is part of B4,
H20 is closed (ADR-083), H2, H9, H19, H21, H22 and H29 ended with wire v8, H30 is done (`test_schedule_replay`, for logs of wire v8, v10 and v11), TD9 was accepted: the long-run tests are slow.

### Rule, frozen since plan 9

No fault of the rule is open. ERR-293, the price of the drain for the Clients with the longer report period, is an [accepted limit](../en/ERROR_LOG.md#err-293---neighbours-pay-for-the-drain-in-mixed-networks). Not tried: one Client in each span leaves the common list and gets the shorter step, in turn.


### On boards

The owner runs these. An agent prepares commands, expected serial lines and
the run record, and analyzes the logs. Missing RF instruments block a
deployment (B10), not a radiated test of one pair on an authorized site (B8).

[Expected outcome for each error](../en/ERROR_LOG.md#fixed-on-the-host-not-yet-checked-on-a-board)

- **B1. First delivery on the current image**, after B9. First confirmed delivery
  and delivery after the Gateway restart and airtime wait passed for
  [one pair](../en/BUILD_MEMORY.md#iteration-104-board-runs) on image `695badbf`,
  and steady delivery on `b07dd535`. Repeat the Gateway restart in Adaptive Mode on the current image. Check the OLED pages
  and record the time from reset to the first `STATUS` line on both roles.
  [Steps](../en/BENCH_RUNBOOK.md#confirm-delivery)
- **B2. Security timing and memory.** Done for
  [one pair](../en/BUILD_MEMORY.md#iteration-104-board-runs). Both roles recorded
  `SECURITY_TIMING` and `SECURITY_MEMORY`. Client verification passed the
  300 ms limit.
- **B3. Radio and slot timing.** [P3](../en/EXPERIMENT_PROCEDURES.md#p3-check-slot-timing)
  with the display active: at least 30 changes for each SF pair and direction,
  20 ms retune lead, 60 ms launch window with the
  encryption of DATA in it, clock guard of 1.5 to 48 ms for a table slot and 48 ms for an open slot, 20 ms for the application, 200 ms to sign a Beacon.
  Also check whether a flash write overlaps the reception of a Beacon, and the
  delay of the DIO1 time stamp during a flash write, because its interrupt
  handler is not in IRAM.
  Check both ends of the receive window. The Gateway takes DATA whose end is up to 80 ms before the end of a packet that starts with the slot, or less than 60 ms plus the whole slot guard after it, and drops other DATA without a line. The Client starts after half of that guard, so a late start uses the other half for clocks and radio delay. The 5 ms of the TCXO are an assumption to measure.
  Compare the signature check on the Client with 300 ms, `rx_us_max` in `SECURITY_TIMING`. In the host test 370 ms cost nothing and 420 ms made the data 4 % older (one seed).
- **B4. Range and several Clients.** The Gateway, Client and simultaneous
  restart cases passed [at close range with one Client](../en/BUILD_MEMORY.md#iteration-104-board-runs).
  Walk with one Client while the Gateway stays fixed. Test four and eight
  Clients over at least 20 sent Beacons with Client, Gateway and simultaneous
  restarts. Run a matched fixed-SF7 Gateway on the same route.
  [Steps](../en/BENCH_RUNBOOK.md#run-the-field-test)
- **B6. Fault cases**, with the antenna or a 50-ohm load on the connector:
  missing credentials, an invalid RF profile, a stopped loop, an erased
  default `nvs`, the SX1262 in reset or BUSY held high at boot. Record how
  long each radio detection takes (A2 limit, ERR-098). Erase the `coredump` region before the stopped loop. It stays erased after the reset
  (ADR-082).
- **B7. Board records.** SKU, RF variant and antenna, before the first power. With a USB meter also the supply voltage and, during B1, the current at
  idle and during TX. Without one they stay NOT MEASURED. Use the [run record](../../logs/test/RUN_RECORD_TEMPLATE.md).
- **B8. Site authorization.** The owner chooses profile, antenna gain, feeder
  loss and band filter, and confirms that the site may transmit. Required
  before credentials are installed and before any radiated test. [Steps](../en/BENCH_RUNBOOK.md#confirm-the-site)
- **B9. Firmware and roles.** New boards: [flash](../en/BENCH_RUNBOOK.md#flash-the-firmware), [provision](../en/BENCH_RUNBOOK.md#provision-a-new-network) and [check both](../en/BENCH_RUNBOOK.md#check-both-boards).
  Boards provisioned before 0.3.0: `tools/install_secure_nvs.py --from-default-nvs` without and then with `--apply`.
  [Steps](../en/BENCH_RUNBOOK.md#migrate-a-board-provisioned-before-030)
- **B10. RF validation with instruments.** Required before a deployment
  (ERR-139). Power, EIRP, bandwidth, frequency error, time on air, retune and
  clock drift. Airtime budget just below, at and above the charge of one
  packet. Charge after standby failure, uncertain SET_TX, TX timeout, bucket
  rollover, reset and radio restart. Duty from RF envelope edges on the same
  clock as the digital edges (ADR-092).
  [Steps](../en/EXPERIMENT_PROCEDURES.md#rf-validation)
- **B11. Delivery through faults.** The
  [acceptance table](../en/OPERATIONS.md#acceptance-criteria) with the real
  application store at the Gateway, and power cuts during flash erase, body
  and commit writes.
  Compare the sensitivity of a Client after weeks of reception with the one after a reset: the firmware never calls `resetAGC()` of RadioLib, and a silent Client restarts its radio when it passes the link-loss threshold and then every 600 s (ADR-127, ERR-287).
- **B12. Security checks.** The
  [list](../en/OPERATIONS.md#security-checks) with a second radio that can
  record and send.
- **B13. Adaptive Mode against Rotation and static TDMA Mode on air.** Same Clients, places,
  payload and reporting mix, both Gateway images alternated in time. The
  comparison needs at least eight live Clients and six pairs of runs. With three
  pairs the smallest two-sided p of the signed-rank test is 0.25.
  [Steps](../en/EXPERIMENT_PROCEDURES.md#p1-compare-the-group-selection-rules)
- **B14. Schedule with two boards.** How many slots a live Client gets among absent ones in each mode, and
  whether the board chooses the slots
  and SFs that the host code chooses from the same poll results. The first part needs only the Gateway log: `python tools/capture_join.py <folder> --slots 2`. The
  second one uses the replay, on a computer with a C++ compiler: `ADAPTIVE_LORA_REPLAY_LOG=<gateway.log>
  pio test -e native -f test_schedule_replay`. After B1. The replay starts at the last Gateway session start in the log and also replays Rotation Mode (ERR-338). With a registry of one Client, the Adaptive Mode capture of the close-range Gateway reset run gave 33 complete slot tables and the [Rotation Mode capture](../en/BUILD_MEMORY.md#iteration-104-night-runs) 53, all equal to those of the host (ERR-339). The registry of 128 and its four pairs of runs are open.
  [Design](../en/EXPERIMENT_PROCEDURES.md#two-board-conformance-test)
- **Selection time.** Read `selection_us_max` of a Gateway with 128 Clients before any claim about lists on a board. Above 400 ms the
  Gateway builds the next 32 tables without a list. If one of these is also too slow, it takes 32 tables of Rotation Mode (ERR-259). `beacons_unprepared` in `HEALTH` counts each missed preparation. On the host the worst of 400 random tables took 5.9 ms at `d705b9a`, and 0.32 ms in another set of 400 states after `0a1cc0c`. Since ADR-128 a crowded table with a backlog is searched twice, which takes about twice as long.

### On the host

An agent takes one of these when the owner asks for it. H12, H18 and H23
belong to the owner.

- **H5. Contention baseline on equal terms.** Add an acknowledgment and the
  same security to the ALOHA baseline (TD10).
- **H12 and H18. Flash rollback and hardware security.** Deferred by the
  owner (ADR-074). No eFuse writes.
- **H23. CI settings of the owner.** Required checks for `main`, the
  dependency graph, and permission for Actions to open pull requests.
  [CI](../en/CI.md#owner-settings)
- **H27. SNR thresholds.** Measure in B4 the SNR of DATA at 50 % loss for each SF.
  The SF rule assumes −7.5, −10, −12.5 and −15 dB and corrects them by losses
  (ADR-113). The result shows whether the correction is needed.
- **H28. SF after a Gateway restart (TD6).** Every Client starts again at SF9.
  Measure the first delivery in B4. Then model whether saving the SF shortens it.
  Needs an ADR.
- **H32. Shorter guards.** After B2 and B3: replace the time budgets of the schedule
  by measured values with a margin. With table slots that are 39 ms shorter and reserved slots as they are, the first frame of a span holds 6 SF9 slots
  and not 5, the second 8 and not 7, and the 32nd still 7 (`ANALYTICAL`, 32 B).
- **H33. Joint disturbances.** In plans 8 and 9 static TDMA has younger data. The ablation of plan 8 names the walk of the link levels
  as the largest single cause, and it is exploratory. A changed rule needs an ADR and a new study on scenarios that nobody has seen.
- **H34. Silent Clients at 0.35 %.** After a fault or a Gateway restart single Clients stay silent for hours, because a Beacon
  confirms at most 6 Clients and the rest of a Client keeps airtime for the longest SF10 DATA free, also before an SF9 packet, which is charged only its own airtime. A repair changes the schedule rule.
  [Limits](../en/OPERATIONS.md#limits-that-remain)
- **H35. Second copy of the Gateway session.** A damaged NVS entry header, or a power cut between erase and marker, lets
  the Gateway start at session 1 (ERR-254). A second copy needs an ADR.

### Limits of a 128-Client claim

A paper can claim measured results only for the Clients that B4 measured, and
modeled results for 128. [Capacity](../en/SCHEDULED_LINK.md#frame-capacity)
