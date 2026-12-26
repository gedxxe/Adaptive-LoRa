# Current state

Where the work stands, the next record numbers and the open work. Replace
old text here. The history is in the
[build memory](../en/BUILD_MEMORY.md).

`python tools/check_consistency.py` compares this table with the source and
the records. Keep the row names.

<!-- state:start -->
| Field | Value |
|---|---|
| Firmware | `0.3.0-alpha.1` |
| Default build | `heltec_wifi_lora_32_V3_secure` |
| Wire versions | 7 only. Older versions are in the tag `v0.2.0-alpha.7`. |
| Last iteration | 088 |
| Last error entry | ERR-164 |
| Last decision | ADR-110 |
| Next numbers | Iteration 089, ERR-165, ADR-111 |
| Milestones | M0–M2 physical IN PROGRESS. M3–M8 host evidence only. |
<!-- state:end -->

## Last iteration

Iteration 088 states the research questions, names the two modes and reduces
documents, records and logs to what is current (ADR-110). No firmware
change.
[Build record](../en/BUILD_MEMORY.md#iteration-088-repository-cleanup-and-research-questions)

## In flight

Started and not merged. Remove a row when its pull request closes.

| Branch | Work | State |
|---|---|---|
| `claude/088-repo-cleanup` | Cleanup of iteration 088 | Open for the owner's review |

## Next

1. Test of one pair outdoors: profile `ID_920_923`, the supplied dipole
   antennas, 32 B and 64 B payload, commands for each system, record sheet and
   analysis (B8, B9, B1, B4).
2. Security and radio timing on the same pair (B2, B3).
3. Freshness Mode against Rotation Mode on air, when enough boards exist
   (B13).
4. CI settings of the owner and the Pillow review by 2027-01-21 UTC (H23).

## Milestones

"Host" is a build, native test or model. "Physical" is a measurement on
boards with a saved log.

| Milestone | Host | Physical | Closes with |
|---|---|---|---|
| M0 Hardware and toolchain | Recorded | IN PROGRESS. Board labels and supply current are not recorded. | B7 |
| M1 Radio start and provisioning | Passed | IN PROGRESS. Both roles loaded their credentials on `0.2.0`. Installation into `alora_nvs` is NOT MEASURED. | B1, B6, B9 |
| M2 First exchange of a pair | Passed on the v1 image in the tag `v0.2.0-alpha.7` | IN PROGRESS. No saved two-board capture. | B1, by decision of the owner |
| M3 Beacon and TDMA timing | Implemented | NOT MEASURED | B3 |
| M4 ACK bitmap and retries | Implemented, fault tests pass | NOT MEASURED | B4 |
| M5 SF adaptation | Three rules and three options modeled | Operator report up to SF10, no raw capture | B4 with matched runs |
| M6 Recovery after loss and restart | Implemented | NOT MEASURED | B4 restart cases |
| M7 Moxon antenna | None | NOT STARTED | A measured antenna comparison |
| M8 Many Clients | State machines with 128 Clients | NOT MEASURED | B4 with 4 and 8 Clients, then H2 |

## Open work

Item numbers are never reused. Remove an item when it is done.

### On boards

The owner runs these. An agent prepares commands, expected serial lines and
the run record, and analyzes the logs. Steps that need an RF
instrument (conducted power, bandwidth, frequency error, RF envelope) stay
NOT MEASURED until one is used. That does not block a radiated test of one
pair on an authorized site (B8). It does block a deployment (B10).

- **B1. Pair on the current image.** Flash both boards, provision or
  migrate, check `RF_CONFIG`, `auto_sample=1` and `loop_watchdog=1`. Match
  three Gateway `APP_PAYLOAD` lines with Client `result=accepted`. Restart
  the Gateway and check the next delivery. Record the time from reset to the
  first `STATUS` line on both roles.
  [Steps](../en/BENCH_RUNBOOK.md#confirm-delivery)
- **B2. Security timing and memory.** Record `SECURITY_TIMING` and
  `SECURITY_MEMORY` on both roles. Compare Client verification with its
  300 ms allowance and check the stack margin with static SPI buffers
  (ERR-009).
- **B3. Radio timing.** Probe DIO1, NSS, BUSY and SCL: at least 30 changes
  for each SF pair and direction, the 20 ms retune lead, the 80 ms receive
  half-window, drift over full frames, DIO1 against RX_DONE (ERR-131), the
  launch path (ERR-146).
  [Steps](../en/BENCH_RUNBOOK.md#save-the-results)
- **B4. Range and several Clients.** Walk test of one pair. Then one, four
  and eight Clients over at least two sweeps with Client, Gateway and
  simultaneous restarts, SF9 control loss apart from SF10 DATA loss, and a
  matched fixed-SF7 Gateway on the same route.
  [Steps](../en/BENCH_RUNBOOK.md#run-the-field-test)
- **B6. Fault cases**, with the antenna or a 50-ohm load on the connector. No credentials:
  the radio stays off. Stopped loop: the watchdog resets the board
  (ERR-021). Erased default `nvs`: role and credentials still load
  (ERR-023). SX1262 in reset or BUSY held high at boot: `RADIO_INIT` with
  `result=failed`, `STATUS` with `mode=RADIO_FAULT`, `RADIO FAULT` on the
  OLED, a console that answers and no watchdog reset (ERR-098, ERR-132).
- **B7. Board records.** SKU, RF variant, antenna, supply voltage, current at
  idle and during TX.
- **B8. Site authorization.** The owner chooses profile, antenna gain, feeder
  loss and band filter, and confirms that the site may transmit. Required
  before any radiated test.
- **B9. Migrate the existing pair.** `tools/install_secure_nvs.py
  --from-default-nvs` without and then with `--apply`.
  [Steps](../en/BENCH_RUNBOOK.md#migrate-a-board-provisioned-before-030)
- **B10. RF validation with instruments.** Power, EIRP, bandwidth, frequency
  error, time on air, duty, retune and drift. Required before a deployment
  (ERR-139). [Steps](../en/BENCH_RUNBOOK.md#validate-the-radio-on-the-bench)
  - Airtime budget just below, at and above the charge of one packet.
  - Faults: standby failure, uncertain SET_TX, TX timeout, bucket rollover
    and reset. Check the charge after a radio restart, `airtime_wait=1` and
    `AIR WAIT` (ERR-133, ERR-134).
  - Measured duty needs RF envelope edges on the same clock as the digital
    edges (ERR-141, ADR-092). The host tests cover the charges only.
- **B11. Delivery through faults.** The
  [acceptance table](../en/OPERATIONS.md#acceptance-criteria) with the real
  application store at the Gateway, and power cuts during flash erase, body
  and commit writes. On the actual store, reduce the capacity below the
  backlog, check that startup refuses service, restore the capacity and
  check delivery in order (ERR-156).
- **B12. Security checks.** Session numbers across resets, a replayed Beacon,
  Client verification time over 24 h, installer refusals, read-back of a
  decommissioned board. [Steps](../en/BENCH_RUNBOOK.md)
- **B13. Freshness Mode against Rotation Mode on air.** Same Clients, places,
  payload and reporting mix, both Gateway images alternated in time, with
  more Clients than fit in one frame. Record the generation time of each
  sample and the selection time on the ESP32-S3.
  [Steps](../en/EXPERIMENT_PROCEDURES.md#p1-compare-the-group-selection-rules)

### On the host

- **H2. More Clients in one frame.** Model shorter guards from B2 and B3,
  fewer feedback rounds and a longer frame before any wire change.
- **H5. Contention baseline on equal terms.** The ALOHA baseline has no
  acknowledgment and no matched security (TD10).
- **H9. Earlier release of a high SF (ERR-092).** Compare
  `ADAPTIVE_LORA_EARLY_DOWNSHIFT` with the default in matched field runs.
- **H12 and H18. Flash rollback and hardware security.** Deferred by the
  owner (ADR-074). No eFuse writes.
- **H19. Control airtime under a duty limit.** Four signed bitmaps are 62 to
  65 % of the Gateway's worst-case frame airtime. An earlier end of the
  feedback, compact bitmaps, a contention window and two other calendars
  each failed a criterion. [Report](../research/README.md)
- **H21. Freshness Mode when a duty limit binds.** Duty pricing did not meet
  its criterion (ADR-080). Open: a rule that skips frames that bring nothing.
- **H22. Known reporting periods.** `MAX_NORM_AGE` with known periods was as
  good or better for periodic reports. It needs a record schema and an ADR.
- **H23. CI settings of the owner.** Required checks for `main`, the
  dependency graph, permission for Actions to open pull requests, and the
  Pillow exception by 2027-01-21 UTC (ERR-162).
  [CI](../en/CI.md#owner-settings)
- **H27. SNR offset between Request and DATA.** Measure it in B4, together
  with the SNR at 50 % loss for each SF, before the request-margin start is
  evaluated again (ADR-060, TD2).
- **H28. SF after a Gateway restart (TD6).** The Gateway loses the confirmed
  SF of each Client. Measure the first-delivery time after a restart in B4.
  Model a saved SF hint before any firmware change. It needs an ADR.

### Limits of a 128-Client claim

With 32 B payloads one sweep of 128 Clients takes 645 s at SF7, 960 s at SF8
or SF9 and 1,920 s at SF10 without a duty limit.
[Tables](../en/SCHEDULED_LINK.md#rotating-schedule) No capture with several
physical Clients exists. A paper can claim measured results only for the
Clients that B4 measured, and modeled results for 128.

Failure modes and risks are in
[ASSURANCE](../en/ASSURANCE.md#failure-modes).
