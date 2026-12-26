# Current state

Current work and the next record numbers. Replace old text here. The history
is in the [build memory](../en/BUILD_MEMORY.md).

`python tools/check_consistency.py` compares this table with the source and
the records. Keep the row names.

<!-- state:start -->
| Field | Value |
|---|---|
| Firmware | `0.3.0-alpha.1` |
| Default build | `heltec_wifi_lora_32_V3_secure` |
| Wire version | `7` |
| Schedule revision | `4` |
| Last iteration | 088 |
| Last error entry | ERR-169 |
| Last decision | ADR-110 |
| Next numbers | Iteration 089, ERR-170, ADR-111 |
| Work on boards | Owner |
<!-- state:end -->

## Last iteration

Iteration 088 states the research questions, names the two modes and reduces
documents, records and logs to what is current (ADR-110). The fixed-SF grid
was repeated with the firmware transmit reserve (ERR-165). The comparison on
air remains NOT MEASURED.
[Build record](../en/BUILD_MEMORY.md#iteration-088-repository-cleanup-and-research-questions)

## In flight

| Branch | Work | State |
|---|---|---|
| `claude/088-repo-cleanup` | Cleanup of iteration 088 | Open for the owner's review |

## Next

1. Test of one pair with the profile `ID_920_923` and the supplied dipole
   antennas: first at close range (B8, B9, B1), then outdoors with 32 B and
   64 B payload (B4).
   [Route](README.md#prepare-a-test-with-two-boards)
2. Security and radio timing on the same pair (B2, B3).
3. Freshness Mode against Rotation Mode on air, when enough boards exist
   (B13).
4. CI settings of the owner and the Pillow review by 2027-01-21 UTC (H23).

## Milestones

Host tests of M1 to M6 and M8 pass. A milestone closes with a measurement on
boards and a saved log. M0 to M2 are IN PROGRESS, M7 is NOT STARTED, the
others are NOT MEASURED.

| Milestone | Closes with |
|---|---|
| M0 Hardware and toolchain | B7 |
| M1 Radio start and provisioning | B1, B6, B9 |
| M2 First exchange of a pair | B1, by decision of the owner |
| M3 Beacon and TDMA timing | B3 |
| M4 ACK bitmap and retries, M6 recovery | B4 |
| M5 SF adaptation | B4 with matched runs |
| M7 Moxon antenna | A measured antenna comparison |
| M8 Many Clients | B4 with 4 and 8 Clients, then H2 |

## Open work

Remove an item when it is done and never reuse its number. B5 is part of B4,
H20 is closed (ADR-083), TD9 was accepted: the long-run tests are slow.

### On boards

The owner runs these. An agent prepares commands, expected serial lines and
the run record, and analyzes the logs. Missing RF instruments block a
deployment (B10), not a radiated test of one pair on an authorized site (B8).

[Expected outcome for each error](../en/ERROR_LOG.md#fixed-on-the-host-not-yet-checked-on-a-board)

- **B1. Pair on the current image.** Flash and provision or migrate both
  boards. Match three Gateway `APP_PAYLOAD` lines with Client
  `result=accepted`. Restart the Gateway and check the next delivery, about
  61 min later with `ID_920_923`. Record the time from reset to the first
  `STATUS` line on both roles.
  [Steps](../en/BENCH_RUNBOOK.md#confirm-delivery)
- **B2. Security timing and memory.** Record `SECURITY_TIMING` and
  `SECURITY_MEMORY` on both roles. Client verification stays below 300 ms.
- **B3. Radio timing.** [P3](../en/EXPERIMENT_PROCEDURES.md#p3-check-slot-timing)
  with the display active: at least 30 changes for each SF pair and direction,
  20 ms retune lead, 80 ms receive half-window.
- **B4. Range and several Clients.** Walk with one Client while the Gateway
  stays fixed. Then one, four and eight Clients over at least two sweeps with
  Client, Gateway and simultaneous restarts, and a matched fixed-SF7 Gateway
  on the same route. [Steps](../en/BENCH_RUNBOOK.md#run-the-field-test)
- **B6. Fault cases**, with the antenna or a 50-ohm load on the connector:
  missing credentials, an invalid RF profile, a stopped loop, an erased
  default `nvs`, the SX1262 in reset or BUSY held high at boot. Record how
  long each radio detection takes (A2 limit, ERR-098). Erase the `coredump` region before the stopped loop. It stays erased after the reset
  (ADR-082).
- **B7. Board records.** SKU, RF variant, antenna, supply voltage, current at
  idle and during TX.
- **B8. Site authorization.** The owner chooses profile, antenna gain, feeder
  loss and band filter, and confirms that the site may transmit. Required
  before any radiated test.
- **B9. Migrate the existing pair.** `tools/install_secure_nvs.py
  --from-default-nvs` without and then with `--apply`.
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
- **B12. Security checks.** The
  [list](../en/OPERATIONS.md#security-checks) with a second radio that can
  record and send.
- **B13. Freshness Mode against Rotation Mode on air.** Same Clients, places,
  payload and reporting mix, both Gateway images alternated in time. The
  comparison needs eight live Clients, more than fit in one frame, and six
  pairs of runs. With three pairs the smallest two-sided p of the signed-rank
  test is 0.25.
  [Steps](../en/EXPERIMENT_PROCEDURES.md#p1-compare-the-group-selection-rules)
- **B14. Conformance of the selection with two boards.** Hypothesis 4a: the
  board chooses the groups that the host code chooses from the same poll
  results. After B1, and only when H30 is done.
  [Design](../en/EXPERIMENT_PROCEDURES.md#two-board-conformance-test)

### On the host

An agent takes one of these when the owner asks for it. H12, H18 and H23
belong to the owner.

- **H2. More Clients in one frame.** After B2 and B3: model shorter guards,
  fewer feedback rounds and a longer frame before any wire change.
- **H5. Contention baseline on equal terms.** Add an acknowledgment and the
  same security to the ALOHA baseline (TD10).
- **H9. Earlier release of a high SF (ERR-092).** After B4: compare
  `ADAPTIVE_LORA_EARLY_DOWNSHIFT` with the default in matched field runs.
- **H12 and H18. Flash rollback and hardware security.** Deferred by the
  owner (ADR-074). No eFuse writes.
- **H19. Control airtime under a duty limit.** Four signed bitmaps are 62 to
  65 % of the Gateway's worst-case frame airtime. An earlier end of the
  feedback, compact bitmaps and a contention window each failed a criterion.
  Two signed calendars were modeled in iteration 068 at nominal duty. The
  fixed calendar met the numerical criteria (age 0.96 against 53.07 with 128
  Clients at 1 %) and lacks SF adaptation. The adaptive one missed the age and
  the worst-Client criterion. Next: a smaller SF10 intent reservation and
  challenge sweep in the adaptive calendar.
- **H21. Freshness Mode when a duty limit binds.** Duty pricing did not meet
  its criterion (ADR-080). Next: model a rule that defers frames in which no
  accepted DATA is expected.
- **H22. Known reporting periods.** In the model with periodic traffic
  `MAX_NORM_AGE` with known periods matched or reduced the mean normalized age
  of Freshness Mode. It needs a record schema and an ADR.
- **H23. CI settings of the owner.** Required checks for `main`, the
  dependency graph, permission for Actions to open pull requests, and the
  Pillow exception by 2027-01-21 UTC (ERR-162).
  [CI](../en/CI.md#owner-settings)
- **H27. SNR offset between Request and DATA.** Measure it in B4, together
  with the SNR at 50 % loss for each SF, before the request-margin start is
  evaluated again (ADR-060, TD2).
- **H28. SF after a Gateway restart (TD6).** Measure the first delivery in B4.
  Then model whether saving the last confirmed DATA SF shortens it. Needs an
  ADR.
- **H29. The fixed calendar against the frame of the firmware.** The first
  part decides the subject of the paper, the second what the report may claim
  under a duty limit. Commit the plan before the run. Use the experiment
  engine with fixed SFs.
  - The signed fixed calendar without a duty limit, with clock drift. So far
    this comparison was not planned and its clocks had no drift. First change
    the engine: without a limit `DUTY_CALENDAR` runs the poll frame.
  - 1 % duty where the sweep is shorter than the reporting period, with
    periodic and Poisson reports, and `LRP_SKIP` and the calendar as
    references. The 1 % scenarios so far have 6.9 to 91 samples for each poll
    interval. Use the transmit reserve. The engine refuses it for the calendar
    until that is modeled.
- **H30. Replay for the conformance test.** A script that feeds the logged
  poll results to the selector of `src/` and compares every group, with a host
  test. First check that the serial log holds every input of the design.
- **H31. Tests that wire v7 lost or never had (TD18, R16, R33).** Port the
  display, failed-bitmap and late-fault tests of `v0.2.0-alpha.7` to wire v7.
  Add tests for the refusal in `setup()`, the Client display windows and the
  stop after a display step over 10 ms.

### Limits of a 128-Client claim

A paper can claim measured results only for the Clients that B4 measured, and
modeled results for 128. [Sweep times](../en/SCHEDULED_LINK.md#rotating-schedule)
