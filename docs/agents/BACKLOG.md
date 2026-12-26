# Open work

The queue of work that remains, grouped by who can do it. Results go to
[PROGRESS](../en/PROGRESS.md), not here. Update this page at the end of
each iteration: mark items done with the iteration number, and add new
ones at the end of their group.

Last reviewed in iteration 080, 2026-12-13.
[Technical debt and failure modes](../en/ASSURANCE.md)

## Milestones

The milestone names come from the
[pinned roadmap](https://github.com/gedxxe/Adaptive-LoRa/blob/4ab3655dc8ca3b7f9ddc382d8ebeeeadceb6d2c7/docs/en/MILESTONE_TASKS.md).
"Host" means builds, native tests or models. "Physical" means a
measurement on the boards with a saved log.

| Milestone | Host | Physical | Needed to close |
|---|---|---|---|
| M0 Hardware and toolchain | Toolchain recorded | IN PROGRESS. The owner confirms the V3.2 wiring and V3.4 boards. Per-board SKU, antenna and supply current are not recorded. | B7 |
| M1 SX1262 bring-up and provisioning | Passed. Since `0.3.0` the credentials live in the `alora_nvs` partition. | IN PROGRESS. Both v7 roles loaded their provisioned credentials on `0.2.0`. The `alora_nvs` installation, migration, power-loss and NVS fault behavior are NOT MEASURED. | B1, B6, B9 |
| M2 Fixed-PHY HELLO/ACK | Passed on the v1 image, which remains in the tag `v0.2.0-alpha.7` | IN PROGRESS. No saved two-board v1 capture in the current records. | A short v1 pair run from the tag, or an owner decision to close M2 with B1 |
| M3 Beacon and bounded TDMA | Implemented | IRQ latency, TX launch, RX re-arm and drift NOT MEASURED | B3 |
| M4 ACK bitmap and retries | Implemented, fault injection passes | NOT MEASURED | B4 |
| M5 SF adaptation | Three rules and three SF options implemented and modeled | The operator reported SF adaptation through SF10 in an earlier two-board trial. Raw capture unavailable. | B4 matched runs |
| M6 Sync recovery and rejoin | Beacon expiry, search and session IDs implemented. No separate rejoin messages. | NOT MEASURED | B4 restart cases |
| M7 Moxon evaluation | — | NOT STARTED. Fabrication, matching and gain unmeasured. | A measured antenna comparison |
| M8 Multi-node model | Models up to 128 Clients. The native soak runs the full 128-Client registry through the production state machines. | Physical 4- and 8-Client runs pending | H2 after B4 |

## Bench work

- **Iteration 070 follow-up to B8/B10.** Probe worst-case airtime with
  the budget just below, at and above a packet charge. Separate the
  on-air interval from staging and IRQ delay. Exercise standby failure,
  uncertain SET_TX, TX timeout, bucket rollover and reset holds. Keep
  site TX blocked pending this check and the authorization record (ERR-139).
  Use common-clock RF-envelope edges in addition to the digital timing edges
  for the measured-duty criterion (ERR-141, ADR-092).
  Iteration 073 covers the packet reservation and fault bookkeeping in
  HOST_SM. B8 authorization and B10 RF envelope remain open.

The owner runs these. An agent prepares the commands, the expected
serial tokens and the run record, and analyzes the logs afterwards.

- **B1. Pair on the current image.** Flash `0.3.0-alpha.1` on both
  boards, provision or migrate them, and check `auto_sample=1` and
  `loop_watchdog=1`, and that `RF_CONFIG` shows the frequency and TX
  power of the records. Match three consecutive Gateway `APP_PAYLOAD` lines
  with Client `result=accepted` without typing `probe`. Restart the
  Gateway and check the next delivery, which follows the Gateway's quiet
  superframe. Record the time from reset to the first `STATUS` line.
  Closes the physical parts of ERR-085 and ERR-091.
  [First field trial](../en/FIELD_TRIAL.md) · [Delivery details](../en/BENCH_RUNBOOK.md#confirm-delivery)
- **B2. Security timing and memory.** Two iteration-038 captures on the
  Gateway measured P-256 signing at 121.595 ms and 121.653 ms, under the
  200 ms allowance (ERR-075). Client verification, stack and heap are
  NOT MEASURED. Record `SECURITY_TIMING` and `SECURITY_MEMORY` on both
  roles and compare Client verification with the 300 ms allowance.
- **B3. Radio timing.** Probe DIO1, NSS, BUSY and SCL. At least 30
  transitions per SF pair in both directions, the 20 ms retune lead,
  the 80 ms receive half-window and drift over complete 15 s frames.
  Check the physical NSS launch path after the ERR-146 software fix.
  In iteration 069 the adapter regression verifies DIO1 excludes
  HEADER_VALID. Check DIO1 against RX_DONE on the board (ERR-131).
  [Procedure](../en/BENCH_RUNBOOK.md#save-the-results)
- **B4. Multi-Client runs.** One, four and eight Clients over at least
  two sweeps with `tools/capture_bench.py` and `tools/capture_join.py`.
  Client, Gateway and simultaneous restarts. SF9 control loss tested
  separately from SF10 DATA loss. Record Gateway TX airtime. Then the
  walk test and a matched fixed-SF7 Gateway on the same route.
  [Procedure](../en/BENCH_RUNBOOK.md#run-the-field-test)
- **B5.** Merged into B4 in iteration 049, when wire v5 left the tree.
- **B6. Fault fixture.** Missing credentials and stuck BUSY (ERR-021) on
  a board with an RF load. Check that a stopped loop resets the board
  through the watchdog. Erase the default `nvs` partition with esptool
  and check that the board still loads its role and credentials
  (ERR-023). Boot a provisioned board with the SX1262 held in reset or
  its BUSY line held high: expect `RADIO_INIT` with `result=failed`, a
  `STATUS` line with `mode=RADIO_FAULT` and a console that answers, with
  no watchdog reset (ERR-098).
  Confirm the short boot refusal labels and `RADIO FAULT` on the OLED
  (ERR-132).
- **B7. Board records.** For each board: SKU label, RF variant, antenna,
  supply voltage and current at idle and during TX.
- **B8. Site RF profile.** The owner decides the permitted band, EIRP
  and airtime limits for the test site. 915.0 MHz is provisional.
- **B8 note, iteration 054.** The firmware now enforces the profile the
  record names. The owner still chooses the profile, antenna, feeder
  loss and band filter for the site, and confirms legality. Since
  iteration 087 the firmware records the filter declaration and accepts
  either value (ADR-109).
- **B9. Migrate the existing pair.** Upload `0.3.0-alpha.1`, check
  `PROVISIONING`, run `tools/install_secure_nvs.py --from-default-nvs`
  without and then with `--apply`, and check `status`.
  [Procedure](../en/BENCH_RUNBOOK.md#migrate-a-board-provisioned-before-030)

- **B10. RF validation under the chosen profile.** Run the bench
  validation procedure of the setup guide: conducted power through
  attenuators, EIRP from the declared antenna gain and feeder loss,
  occupied bandwidth, frequency error, time on air, duty cycle over the
  profile's window, retune, turnaround, RX re-arm and drift. The Beacon
  freshness bound assumes 100 ppm relative drift (ADR-069). Replace the
  1.0 dB power allowance and the provisional guards with the measured
  values (TD12). Check `AIR WAIT` and `airtime_wait` through the boot
  hold and the next admission. Exercise ambiguous TX start and verify
  the conservative charge survives a radio restart (ERR-133, ERR-134).
  [Procedure](../en/BENCH_RUNBOOK.md#validate-the-radio-on-the-bench)
- **B11. Reliability acceptance.** Run the acceptance criteria of the
  operations page on the fault fixture: three watchdog resets and the
  restart hold, a radio held in reset, Gateway outage and return,
  brownouts and an unreachable Client. On the actual store, reduce
  capacity below the backlog, check that startup refuses service, then
  restore capacity and verify delivery in order (iteration 080). [Criteria](../en/OPERATIONS.md#acceptance-criteria)
- **B12. Security acceptance.** Run the six board checks of the secure
  deployment checklist: status fields, session numbers across resets, a
  recorded and replayed Beacon, the Client's worst verification time over
  24 h, the installer refusals and a decommissioned board's read-back.
  [Checks](../en/SECURE_DEPLOYMENT.md#acceptance-on-the-boards)
- **B13. Group selection rules on air.** With the same Clients, payloads
  and reporting mix (for example two Clients every 30 s and the rest
  every 300 s through `LATEST_VALUE` queues), run the factory image and an
  `ADAPTIVE_LORA_SCHEDULER=1` Gateway image for the same duration. Record
  each delivered sample's generation time, `scheduler=` in
  `SCHEDULE_CONFIG`, the airtime lines and the Gateway's loop timing, and
  compare the normalized age and the time above twice the period with
  the host results (ADR-075). The freshness rule stays off until then.

## Host work

- Iteration 084 documents the stock integration path and ACK contract in
  English and Chinese. The unknown sink-result regression runs over the
  real ACK path. B11 still needs the target application's sink, measured
  callback latency and board power-cut evidence.
  [Handover](INTEGRATION_PROMPT.md)

- Iteration 083 adds the dedicated Client flash FIFO and authenticated
  record delivery mode. B11 needs power-cut checks during real erase,
  body and commit writes, plus a durable Gateway application sink.

- Iteration 082 routes firmware submissions through an attached queue and
  tests FIFO recovery after a lost ACK and both roles restarting. Stock
  store-and-forward still needs a storage choice, a paired mode switch
  and B11 acceptance over real application storage.

- Iteration 081 verifies both store adapter contracts and the ACK to
  FIFO removal path on host. B11 needs the same cases on the real store.

- Iteration 079 verified missed Beacons and latest-value replacement
  under both selectors. B11 still needs a real durable FIFO and sink.

- Iteration 078 exposes FRESHNESS in the IDE and checks its inherited
  pins and flags. Use the preset for the B13 comparison after preflight.

- Iteration 076 rejects ambiguous preflash writes and corrects nominal
  duty-capacity reporting. At 1 % duty, neither selector met the
  starvation guardrail across the validation grid. Keep the default
  selector and address the control-plane budget before a capacity claim.

- Iteration 072 closed the deployment input, API fallback and bench
  evidence regressions (ERR-142 through ERR-144). Keep B8 and B10 open.

Agents can do these without hardware.

- **H1. Itemize the v7 frame budget.** Done in iteration 046:
  `secure_budget()` in `tools/model_multiclient.py`, the table in both
  protocol pages, native equality with `reservationUs()` and the checker.
  [Script and output](../../logs/test/iteration-044-v7-budget.log)
- **H2. Options for more Clients per v7 frame.** Model before changing
  the wire: guards derived from B2 and B3, fewer feedback rounds (only
  if recovery after a missed bitmap is preserved), per-Client tags
  instead of signatures for small groups, and a longer superframe. Use
  `tools/secure_rotation_model.py` with a fixed seed and report sweep
  time and per-Client gaps at 128 Clients for each option.
- **H3. Capture join.** Done in iteration 049: `tools/capture_join.py`
  writes one CSV row per Client per Gateway frame, with Client columns
  `unknown` when the Client log is missing or a frame ID repeats across
  Gateway boots. `tools/test_capture_join.py` covers it.
- **H4. Run record for multi-Client runs.** Done in iteration 049: the
  run record has fields for the registry size, schedule revision,
  credential generation reference, build options, partition layout and
  per-Client ports.
- **H5. Contention baseline.** Model a contention-based access scheme on
  the same single radio and payload, as listed in the
  [research map](../research/ALGORITHM_TRACEABILITY.md#close-the-research-gaps).
- **H6. License headers.** Done in iteration 047.
- **H7. Reproducible release images.** Done in iteration 047 (ADR-054).
  [Recipe](VERIFY.md#reproducible-images)
- **H8. Rotation with an oversized position.** Done in iteration 047: a
  build-time assertion rules it out for every valid payload ceiling and
  DATA SF (ADR-054).
- **H9. Reservation reclaim (ERR-092).** Prototyped in iteration 049 as
  the build option `ADAPTIVE_LORA_EARLY_DOWNSHIFT` (ADR-058). In the
  seeded rotation model it shortened the EWMA and Kalman 95th-percentile
  gaps and left the delivery-window rule unchanged. Compare it with the
  default in matched field runs (B4) before changing the default.
- **H10. SF convergence under rotation (ERR-095).** Done on the host in
  iteration 051 (ADR-060): budget hold, one-miss climb and SF10 hold for
  a fresh session. Every Client of the stationary sweep delivers within
  321 frames. Measure the first-delivery time after a Gateway start in
  B4. Calibrate the Request-to-DATA SNR offset before evaluating the
  request-margin start again. A further option is to keep the confirmed
  SF per Client across a Gateway restart.
  [Sweep](../../logs/test/iteration-051-soak-128.log)
- **H11. ADR integration scenarios on wire v7.** Done in iteration 052.
  Iteration 050 added a returning Client, a strong Client that loses its
  first Grant, the one-miss climb, Grant failures during a trial and the
  SF10 and request-start paths. Iteration 052 added a Gateway stall
  across one primary RX slot, a lower-SF trial that expires without a
  receipt and an outage during a downshift trial. Each fails when its
  rule is removed. [Mutation runs](../../logs/test/iteration-052-mutations.log)
- **H12. Flash rollback protection.** Propose how a pilot keeps a
  restored backup from bringing back revoked credentials: Secure Boot,
  flash encryption and an anti-rollback counter, each with its board
  acceptance step. Deferred by the owner during research (ADR-074).
  [F12](../en/ASSURANCE.md#failure-modes)
- **H13. Bind the network profile to the credential generation.**
  Host implementation in iteration 067 (ADR-086). AL08 binds the frequency,
  TX power, payload ceiling and profile ID. Exercise the migration and
  bound-record checks on B9. Legacy AL07 can still carry inconsistent values.
- **H14. Beacon freshness (ERR-103).** Done on the host in iteration
  056 (ADR-069): a Beacon lattice and a freshness bound of 80 ms plus
  100 ppm of the gap, checked before the signature. The drift assumption
  needs B10.
- **H15. Control coverage (ERR-102).** Done on the host in iteration 056
  (ADR-070): Requests at SF10 for SF10 Clients and SF10 Request slots for
  silent positions. The downlink stays at SF9; SF10 control was rejected
  for its airtime cost.
- **H16. Ordered Gateway session identity (ERR-105).** Done on the host
  in iteration 057 (ADR-071): session numbers in `alora_ses`, a saved
  Client floor and `--gateway-session-floor` for a Gateway reinstall.
- **H17. Fuzzing under sanitizers.** Done in iteration 060 (ADR-077): CI
  runs every native suite under ASan and UBSan on each pull request, the
  128-Client soak nightly, and libFuzzer targets for the codec, role
  record and console. Envelope and credential loader targets remain (RR7).
- **H26. SF10 trial for idle Clients (ERR-121).** Done on the host in
  iteration 065 (ADR-081); the full HOST_SM rerun with the fix runs in
  the nightly job. The original item: confirm from the SF of
  each first delivery that boosted Requests of Clients that only lacked a
  sample start SF10 trials, then gate the trial on evidence that a lower
  SF failed, keep the ERR-117 long soak passing, and rerun HOST_SM.
- **H25. Experiment rerun after ADR-078, ADR-079 and ERR-120.** Done in
  iteration 064: [results](../research/EXPERIMENT_RESULTS.md#iteration-064-rerun);
  it found ERR-121 (H26). The original item: the
  iteration 059 numbers predate all three. Rerun the five plans with the
  current engine and the HOST_SM experiments with the current firmware
  (the 120 ms timing rows had ERR-120 in the rotation baseline), archive
  them with `tools/experiments/replay.py`, and update the results and
  claims pages with the changed numbers.
- **H24. SF10 first delivery under a full registry (ERR-117).** Done in
  iteration 061 (ADR-078): a fresh session heard only in a boosted SF10
  slot starts an SF10 trial; the long soak passes. The original item: the
  nightly long soak fails since iteration 056: an SF10-floor Client needs
  two silent turns, three one-step climbs and a delivery, about six turns
  of roughly 50 frames each with 128 Clients, and lost Requests or
  unobserved receive windows push it past 400 frames. Options for the
  owner: start a fresh session's DATA trial at SF10 when its Request is
  heard only in a boosted SF10 slot; find why 2.8 % of DATA receive
  windows go unobserved, 20 of 29 of them at SF7; or both. Needs an ADR.
  [Error log](../en/ERROR_LOG.md#err-117--sf10-clients-can-miss-the-400-frame-first-delivery-bound)
- **H23. CI follow-ups.** Iteration 066 added the secure envelope and
  credential loader fuzz targets and pinned Unity 2.6.1 and the native
  platform 1.2.1. Owner settings: required status checks or a
  ruleset for `main`, and the dependency graph for dependency review
  ([CI](../en/CI.md#required-checks)). Iteration 067 checks the exact main
  commit's CI and Nightly evidence before release packaging. The next
  scheduled execution needs observation. Hardware-in-the-loop remains
  pending a dedicated board. Iteration 085 adds the weekly Python lock
  refresh and version-exact OSV exceptions. Enable GitHub Actions PR
  creation, verify the first refresh PR and review the Pillow exception
  by 2027-01-21 UTC. [Review procedure](../en/CI.md#weekly-python-lock-refresh)
- **H18. Hardware security trial.** Deferred by the owner during research
  (ADR-074): no eFuse writes on any board. If a field pilot is planned: a
  bootloader built with Secure Boot v2 and flash encryption, encrypted NVS
  images from the provisioning tool, and a core dump policy (ERR-108).
  Part of H12.
- **H19. Control-plane airtime under a duty cycle.** Iteration 068 tested
  a signed contention window, a fixed checkpoint calendar and an adaptive
  calendar with authenticated intent (MODEL); none met every gate.
  Next: reduce the SF10 intent reservation and challenge sweep while
  keeping confirmation and delivery semantics.
  [Duty-limited mode](../research/DUTY_LIMITED_MODE.md) Earlier: four signed bitmaps
  are 62–65 % of the Gateway's worst-case frame airtime, which limits a
  1 % profile to about ten frames per hour. Model ending the feedback
  once every granted Client is acknowledged, and what a Client must
  assume when a bitmap does not come; it changes the Client calendar and
  needs a versioned agreement and an ADR. Iteration 059: an adapted
  contention baseline had a far lower normalized age than every
  scheduled rule under 1 % (2.34 against 53.07 with 128 Clients), because
  each Client spends its own budget.
  Early termination and compact feedback failed their promotion criteria.
  Preserve both negative results before changing a wire or calendar.
  [Candidate evidence](../research/FRESHNESS_SCHEDULING.md#signed-feedback-candidates) ·
  [Results](../research/EXPERIMENT_RESULTS.md#scheduling-model)
- **H21. Duty-aware freshness index.** Tested in iteration 064 (ADR-080):
  the squared-age airtime ratio beat the freshness rule at 10 % and 1 %
  duty but not the rotation at 10 %; the linear variant was worse. Both
  stay opt-in (`ADAPTIVE_LORA_GATEWAY_DUTY_PRICING`). Open: a rule that
  also skips unproductive frames under a binding budget, with HOST_SM
  evidence. [Duty pricing](../research/FRESHNESS_SCHEDULING.md#gateway-duty-pricing-iteration-064)
  The original item: under a 10 % model duty budget
  the freshness rule had a higher mean normalized age than the rotation
  (1.625 against 1.475), because its productive frames cost a Grant and
  four bitmaps while the rotation's empty frames cost only a Beacon. Price
  the Gateway airtime of a productive frame in the index when a duty
  rule binds, and evaluate it with the preregistered plans of ADR-076.
  [Results](../research/EXPERIMENT_RESULTS.md#scheduling-model)
- **H22. Provisioned reporting periods.** With known periods,
  `MAX_NORM_AGE` matched or beat the learned freshness rule for periodic
  traffic. Evaluate a rule that uses a provisioned period when the role
  record carries one and learns it otherwise; it needs a schema change
  and an ADR.
- **H20. Idle positions and the SF10 Request boost.** ADR-070 gives a
  position that brought no Request in two turns an SF10 Request slot,
  also when its Client simply had no sample. Measure in the model how much
  calendar this costs under each group selection rule, and whether a
  boost that the Client can decline keeps the joining guarantee of
  ERR-102. The bounded exemption failed the HOST_SM first-delivery gate.
  Retain the existing boost (ADR-083).

## Scaling to 128 Clients

- Iteration 077: at 1 % duty the 128-Client all-SF10 workload requires
  438.567 s of Gateway TX per complete sweep. An eight-hour interval
  allows 288 s. H19 remains open. Any revised target must bound
  control loss and outages as well as airtime.
  [Capacity bound](../research/DUTY_LIMITED_MODE.md#iteration-077-eight-hour-capacity-bound)

The short answer for anyone asking whether one Gateway can serve 128
Clients at the same time:

- The firmware registers up to 128 Clients per Gateway and serves them in
  turns. One radio on one channel receives one packet at a time. Up to
  eight Clients share a 15 s frame. Grant, bitmap and retry masks are one
  byte wide.
- With 32 B payloads, a frame fits three Clients at SF7, two at SF8 or
  SF9 and one at SF10. One sweep of 128 takes 645 s at SF7, 960 s at SF8
  or SF9 and 1,920 s at SF10.
  [Capacity tables](../en/SCHEDULED_LINK.md#rotating-schedule)
- With the three ADR rules, the seeded model puts the 128-Client median
  delivery gap at 870–1,050 s and the 95th percentile at 2,520–2,925 s.
  [Model results](../en/PROGRESS.md#secure-rotation-experiment)
- Evidence: the native tests run the production selector over 1–128 IDs.
  The soak drives one Gateway and all 128 registered Clients through the
  production state machines over a modeled channel. With an ideal channel
  every Client delivers once per 43-frame sweep (645 s) at SF7. With
  loss, stalls, resets and changing links no packet leaves its slot and
  no ACK contradicts the Gateway. After a Gateway start every stationary
  Client delivers within 321 frames (H10). The
  records hold operator reports of multi-Client runs but no saved
  multi-Client capture.
- A paper can claim a 128-Client registry with measured results for 1, 4
  and 8 Clients and modeled results for 128, once B4 calibrates the model
  (H2). Without calibration, the 128-Client numbers are model output only.
