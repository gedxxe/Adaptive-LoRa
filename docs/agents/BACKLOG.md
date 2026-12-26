# Open work

What remains, grouped by who can do it. Results go to
[Results](../research/RESULTS.md) and [Status](../en/PROGRESS.md), not
here. Remove an item when it is done; the build memory keeps the record.
Item numbers are never reused, so gaps are normal.

## Milestones

"Host" means builds, native tests or models. "Physical" means a
measurement on the boards with a saved log.

| Milestone | Host | Physical | Needed to close |
|---|---|---|---|
| M0 Hardware and toolchain | Recorded | IN PROGRESS. Board labels and supply current are not recorded. | B7 |
| M1 Radio start and provisioning | Passed | IN PROGRESS. Both roles loaded their credentials on `0.2.0`. The `alora_nvs` installation and migration are NOT MEASURED. | B1, B6, B9 |
| M2 First exchange of a pair | Passed on the v1 image, only in the tag `v0.2.0-alpha.7` | IN PROGRESS. No saved two-board capture. | B1, by decision of the owner |
| M3 Beacon and TDMA timing | Implemented | NOT MEASURED | B3 |
| M4 ACK bitmap and retries | Implemented, fault tests pass | NOT MEASURED | B4 |
| M5 SF adaptation | Three rules and three options modeled | Operator report up to SF10, no raw capture | B4 with matched runs |
| M6 Recovery after loss and restart | Implemented | NOT MEASURED | B4 restart cases |
| M7 Moxon antenna | None | NOT STARTED | A measured antenna comparison |
| M8 Many Clients | Production state machines with 128 Clients on the host | Runs with 4 and 8 Clients pending | B4, then H2 |

## Bench work

The owner runs these. An agent prepares the commands, the expected serial
lines and the run record, and analyzes the logs.

No attenuator, dummy load or RF instrument is available. Steps that need
one (conducted power, bandwidth, frequency error, RF envelope) stay NOT
MEASURED and do not block a radiated pair test with the supplied antennas.

- **B1. Pair on the current image.** Flash `0.3.0-alpha.1`, provision or
  migrate both boards, check `RF_CONFIG`, `auto_sample=1` and
  `loop_watchdog=1`. Match three Gateway `APP_PAYLOAD` lines with Client
  `result=accepted`. Restart the Gateway and check the next delivery.
  [Field trial](../en/FIELD_TRIAL.md)
- **B2. Security timing and memory.** Record `SECURITY_TIMING` and
  `SECURITY_MEMORY` on both roles. Compare Client verification with the
  300 ms allowance.
- **B3. Radio timing.** Probe DIO1, NSS, BUSY and SCL: at least 30 changes
  for each SF pair, the 20 ms retune lead, the receive half-window and
  drift over full frames. Check DIO1 against RX_DONE (ERR-131) and the
  launch path (ERR-146). [Procedure](../en/BENCH_RUNBOOK.md#save-the-results)
- **B4. Range and several Clients.** Walk test of one pair, then one, four
  and eight Clients over at least two sweeps with restarts, and a matched
  fixed-SF7 Gateway on the same route.
  [Procedure](../en/BENCH_RUNBOOK.md#run-the-field-test)
- **B6. Fault cases.** Missing credentials, a stopped loop, an erased
  default `nvs`, and a radio held in reset (ERR-021, ERR-023, ERR-098,
  ERR-132).
- **B7. Board records.** SKU label, RF variant, antenna, supply voltage
  and current for each board.
- **B8. Site RF profile.** The owner chooses the profile, antenna gain and
  feeder loss, and confirms the site. The firmware enforces the profile.
- **B9. Migrate the existing pair.** Run
  `tools/install_secure_nvs.py --from-default-nvs` without and then with
  `--apply`.
  [Procedure](../en/BENCH_RUNBOOK.md#migrate-a-board-provisioned-before-030)
- **B10. RF validation.** Conducted power, EIRP, bandwidth, frequency
  error, time on air, duty cycle, retune and drift with instruments. Check
  the airtime hold at the budget limit and after an uncertain start
  (ERR-133, ERR-134, ERR-139, ERR-141).
  [Procedure](../en/BENCH_RUNBOOK.md#validate-the-radio-on-the-bench)
- **B11. Delivery through faults.** Power cuts during flash writes, the
  restart hold, a Gateway outage and an application store at the Gateway.
  [Criteria](../en/OPERATIONS.md#acceptance-criteria)
- **B12. Security checks** of the
  [secure deployment list](../en/SECURE_DEPLOYMENT.md#acceptance-on-the-boards).
- **B13. Freshness Mode against Rotation Mode on air.** Same Clients,
  places, payload and reporting mix, both Gateway images alternated in
  time. It needs more Clients than fit in one frame: at 32 B four at SF7
  or two at SF10, next to the Gateway. Record the generation time of each
  sample and the selection time on the ESP32-S3. Freshness Mode stays off
  by default until then.
  [Procedure](../en/EXPERIMENT_PROCEDURES.md)

## Host work

- **H2. More Clients in one frame.** Model shorter guards from B2 and B3,
  fewer feedback rounds and a longer frame before any wire change.
- **H5. Contention baseline with equal terms.** The present ALOHA baseline
  has no acknowledgment and no matched security (TD10).
- **H9. Earlier release of a high SF (ERR-092).** Compare
  `ADAPTIVE_LORA_EARLY_DOWNSHIFT` with the default in matched field runs.
- **H12 and H18. Flash rollback and hardware security.** Deferred by the
  owner during research (ADR-074). No eFuse writes.
- **H19. Control airtime under a duty limit.** Four signed bitmaps are 62
  to 65 % of the Gateway's worst-case frame airtime. The tested
  alternatives failed at least one criterion.
  [Results](../research/RESULTS.md#capacity-options)
- **H21. Freshness Mode when a duty limit binds.** Duty pricing did not
  meet its criterion (ADR-080). Open: a rule that also skips frames that
  bring nothing.
- **H22. Known reporting periods.** `MAX_NORM_AGE` with known periods was
  as good or better for periodic reports. A provisioned period needs a new
  record schema and an ADR.
- **H23. CI settings of the owner.** Required checks for `main`, dependency
  graph, permission for Actions to open pull requests, and review of the
  Pillow exception by 2027-01-21 UTC (ERR-162).
  [CI](../en/CI.md#required-checks)
- **H27. SNR offset between Request and DATA.** Measure it with the pair
  before the request-margin start is evaluated again (ADR-060).

## Scaling to 128 Clients

- One Gateway registers up to 128 Clients and serves them in turns. One
  radio receives one packet at a time, and a 15 s frame holds at most
  eight Clients.
- With 32 B payloads a frame fits three Clients at SF7, two at SF8 or SF9
  and one at SF10. One sweep of 128 takes 645 s at SF7, 960 s at SF8 or
  SF9 and 1,920 s at SF10, without a duty limit.
  [Capacity tables](../en/SCHEDULED_LINK.md#rotating-schedule)
- At 1 % duty one sweep of 128 Clients at SF10 needs 438.567 s of Gateway
  airtime, and eight hours allow 288 s.
  [Capacity bound](../research/RESULTS.md#iteration-077-eight-hour-capacity-bound)
- The host tests run 1 to 128 Clients through the production state
  machines. No saved capture with several physical Clients exists. A paper
  can claim measured results only for the Clients that B4 measured, and
  modeled results for 128.
