# Current state

Step 3 of the [reading order](README.md#reading-order). The handover
ledger: where the work stands and which numbers come next. Any agent in
any role reads it before planning and updates it at the end of an
iteration, so the next session starts from the same facts.

`python tools/check_consistency.py` compares the table with `VERSION`,
`platformio.ini` and the last entries of the build memory, error log and
both decision logs. Change the row values only. Keep the row names.

<!-- state:start -->
| Field | Value |
|---|---|
| Firmware | `0.3.0-alpha.1` |
| Default build | `heltec_wifi_lora_32_V3_secure` |
| Wire versions | 7 only. Wire v1, v2, v3, v5 and v6 remain in the tag `v0.2.0-alpha.7`. |
| Last iteration | 087 |
| Last error entry | ERR-164 |
| Last decision | ADR-109 |
| Next numbers | Iteration 088, ERR-165, ADR-110 |
| Milestones | M0–M2 physical IN PROGRESS. M3–M8 host evidence only. |
<!-- state:end -->

ADR-029, ERR-039 and ERR-040 were never assigned. Do not fill those gaps.


## Reconciliation checkpoint

- PR #39 merged normally as `9d0af32aae6a37a86eb8142ef27d942db2ef919c`.
  Its tree matches the reviewed candidate. PR #40 closed as superseded
  with its earlier records retained at `7da2452`. PR #7 closed after
  its commits were confirmed in main history.
- Main push CI 48924166857 passed 16 jobs on the implementation merge.
  Dependency review skipped. Nightly 48924194148 is the manual
  verification of the same merge. Check the event separately before
  recording scheduled execution. Main protection and dependency
  review are owner settings.
- The clean Windows matrices passed and the full MODEL rerun was archived.
  Local transcripts, scoped cleanup evidence and job ownership are in
  `artifacts/reconciliation/`. Use the recorded exit status and workflow
  result before restarting a check.
  [PR #39](https://github.com/gedxxe/Adaptive-LoRa/pull/39) ·
  [Main Nightly](https://github.com/gedxxe/Adaptive-LoRa/actions/runs/48924194148) ·
  [Readiness](../en/RELEASE_READINESS.md) · [Assurance](../en/ASSURANCE.md#shot-reconciliation)

## Last iteration

Iteration 087 makes the band filter declaration informational (ADR-109),
adds the [ROTATION and FRESHNESS comparison](../research/SCHEDULER_COMPARISON.md)
and corrects the packet times of the freshness model (ERR-164). The
firmware accepts `band_filter=0`. B8, B10 and B13 remain open.
[Build record](../en/BUILD_MEMORY.md#iteration-087-scheduler-comparison-and-filter-declaration)

Iteration 086 checks every formula against the code, gives each symbol
one meaning, corrects the explanation of the FRESHNESS index (ERR-163)
and draws all project figures from code (ADR-108). No firmware change.
Heap use at run time is NOT MEASURED.
[Build record](../en/BUILD_MEMORY.md#iteration-086-formula-notation-and-figure-audit)

Iteration 085 adds a version-exact OSV exception through 2027-01-21 UTC
and a weekly Python lock refresh. The live gate applies the exception
for ERR-162. H23 tracks the workflow setting and first refreshed PR.
[Build record](../en/BUILD_MEMORY.md#iteration-085-python-lock-refresh-and-osv-gate)

Iteration 084 aligns the research title, TeX listings and application
handover with the managed Client FIFO and Gateway sink. ERR-161 refuses
unknown sink results at the ACK boundary. B8, B10, B11 and B13 remain open.
[Build record](../en/BUILD_MEMORY.md#iteration-084-integration-and-documentation-review)

Iteration 083 adds a dedicated internal Client FIFO and default record
mode. Mode changes drain before reboot. B11 still needs physical
power-cut, flash timing and application sink verification.
[Build record](../en/BUILD_MEMORY.md#iteration-083-internal-flash-delivery)

Iteration 082 routes Client submissions into an attached queue and
verifies FIFO replay after lost ACK and both roles restarting. The stock
delivery mode awaits a storage backend and migration decision.
[Build record](../en/BUILD_MEMORY.md#iteration-082-client-queue-integration)

Iteration 081 verifies the iteration 080 patch and extends ERR-156
coverage to legacy stores that return the copied count. Both contracts
reject partial recovery. Physical FIFO acceptance under B11 remains open.
[Build record](../en/BUILD_MEMORY.md#iteration-081-legacy-fifo-review)

Iteration 080 rejects a partial durable backlog and aligns the module
and script entry points of the capacity planner. The title names age
of information and delivery gaps. B11 still needs a physical store.
[Build record](../en/BUILD_MEMORY.md#iteration-080-backlog-and-capacity-model)

Iteration 079 protects optional queue initialization and restored
record identity. A missed Beacon can delay a Client until a later
roster opportunity. The latest-value policy can supersede a sample.
[Build record](../en/BUILD_MEMORY.md#iteration-079-queue-recovery)

Iteration 078 adds the `heltec_freshness` preset for the existing
experimental scheduler. The default remains ROTATION. B13 still
requires a matched physical comparison.
[Build record](../en/BUILD_MEMORY.md#iteration-078-freshness-build-preset)

Iteration 077 aligns the Gateway planning ceiling with reachable rosters.
At 128 Clients and 1 % duty, the single-Gateway eight-hour worst-case
target fails for SF10 even before software headroom or outages. H19,
B8 and B10 remain open.
[Build record](../en/BUILD_MEMORY.md#iteration-077-eight-hour-duty-capacity)

Iteration 076 protects installer identity and session order, aligns
firmware and analytical frame feasibility, and adds paired MODEL
results for six registry sizes. B8 and B10 remain open.
[Build record](../en/BUILD_MEMORY.md#iteration-076-preflash-and-scheduler-audit)

Iteration 075 fixes durable FIFO alignment and corrects README equation
rendering. First bench use selects the default wire-v7, schedule-4 image.
The 1 % duty claim matrix records the mean-age improvement and the
failed service guardrail. [Build record](../en/BUILD_MEMORY.md#iteration-075-firmware-and-research-reaudit)

Iteration 074 closes a software path that could hand a late SET_TX to
SPI. The README pair leads with the PHY, frame and admission equations.
The first two algorithm figures summarize the schedule and delivery
paths. Physical timing remains open.
[Build record](../en/BUILD_MEMORY.md#iteration-074-scheduled-tx-hotfix)

Iteration 073 reserves the maximum software TX charge before touching
the radio. ERR-139 physical evidence remains open. The preregistered
1 % duty MODEL favors FRESHNESS on mean age but fails the starvation
guardrail. [Build record](../en/BUILD_MEMORY.md#iteration-073-airtime-admission-and-paired-model)

Iteration 072 hardened deployment validation and B8/B10 evidence.
ERR-139 remains open. [Build record](../en/BUILD_MEMORY.md#iteration-072-software-hardening-and-bench-preflight)

Iteration 071. Reproduced ERR-139 through the radio driver on the
iteration 069 base and the iteration 070 candidate. Only RF envelope
edges now qualify as measured duty in the bench scorer (ERR-141).
B8 and B10 remain pending. [Build record](../en/BUILD_MEMORY.md#iteration-071-airtime-evidence-and-publication-review)

Iteration 070, 2026-12-12. A solo audit corrected pre-SET_TX standby
refunds, explicit site inputs and capture attribution. B8 and B10 remain
pending. Verify actual on-air headroom against
ERR-139 before authorizing site TX.
[Build record](../en/BUILD_MEMORY.md#iteration-070-firmware-and-evidence-audit)

Iteration 069, 2026-12-12. The SX1262 DIO1 mask now timestamps
RX completion, uncertain TX starts retain the hardware timeout charge,
and the console and OLED identify boot and airtime holds. The field
trial starts with one Gateway and one Client, then expands to four and
eight after delivery and restart checks. M0–M2 physical acceptance
continues and the owner decides the authorized site profile (B8).
[Build record](../en/BUILD_MEMORY.md#iteration-069-field-trial-readiness) ·
[Field trial](../en/FIELD_TRIAL.md)

Iteration 068, 2026-12-12. One Codex worker under Claude's supervision
studied a duty-limited operating mode (H19) in the model only.
[Build record](../en/BUILD_MEMORY.md#iteration-068-duty-limited-operating-mode) ·
[Duty-limited mode](../research/DUTY_LIMITED_MODE.md)

- A fixed checkpoint calendar reached normalized age 0.96 against 2.34
  for ALOHA at 128 Clients and 1 % duty, but lacks receipt-driven SF
  policy; the adaptive revision missed its age gates under added control
  loss. No firmware change; H19 stays open.

Iteration 067, 2026-12-12. Recovered and audited iterations 066–067 on a
scoped branch, then corrected transmit accounting, installer migration,
record validation and release evidence. [Build record](../en/BUILD_MEMORY.md#iteration-067-shots-19-reconciliation)

Iteration 066, 2026-12-12. Claude supervised up to nine Codex workers;
the Codex workspace ran out of credits before most lanes finished.
[Build record](../en/BUILD_MEMORY.md#iteration-066-security-audit-and-partial-lanes)

- Merged: lane C (ERR-108 fixed for new dumps, ADR-082; security fuzz
  targets; Unity pin) and lane D (ERR-122, ERR-123, CI hardening).
- Open on branches: lanes A, B, E, F, G, J and K (see the build record).

Iteration 065, 2026-12-11. Claude worked solo on H26 while the Codex
usage limit held.
[Build record](../en/BUILD_MEMORY.md#iteration-065-idle-clients-keep-their-sf)

- ERR-121 fixed (ADR-081): a boosted Request whose SNR clears the SF9
  floor by the down margin keeps the session's SF. HOST_SM mixed
  reporting with radio metrics returned to the 059 numbers.
- HOST_SM links now report radio metrics (SNR 5 dB), as an SX1262 does.

Iteration 064, 2026-12-11. Claude supervised three Codex workers
(`gpt-6.2-sol`, effort medium) and finished each lane when the Codex
usage limit stopped them.
[Build record](../en/BUILD_MEMORY.md#iteration-064-rerun-duty-pricing-and-bench-acceptance)

- H25: the five 059 plans and the HOST_SM suite reran on the current
  firmware. The model conclusions mostly held; the provisioned-period
  ranking against `MAX_NORM_AGE` shifted. ERR-121 (open): idle Clients
  start an SF10 trial through the Request boost, which degraded the
  HOST_SM rotation baseline.
- ADR-080: Gateway duty pricing (H21) stays an opt-in build option; it
  did not meet its promotion criterion.
- Gate 6 tooling: `tools/bench_acceptance.py` scores a captured board run
  per criterion; gate 6 stays NOT PASSED.

Iteration 063, 2026-12-11. Claude worked solo on the nightly HOST_SM
failure.
[Build record](../en/BUILD_MEMORY.md#iteration-063-rotation-cursor-after-a-missed-beacon)

- ERR-120: a Beacon that missed its seal or launch window had already
  moved the rotation cursor, so its group lost a turn and the nightly
  revisit bound failed. The cursor now moves when the Beacon completed
  on air, as ADR-075 and the model engine count turns.

Iteration 062, 2026-12-11. Claude supervised three Codex workers for the
release-readiness review and took over each lane when the Codex limit
stopped it.
[Build record](../en/BUILD_MEMORY.md#iteration-062-release-readiness-review) ·
[Release readiness](../en/RELEASE_READINESS.md)

- ERR-119, ADR-079: an earlier live Beacon replaces a stale unconfirmed
  anchor; a reset Client waits one Beacon on its floor's session.
- Operator procedures corrected from a clean clone, with migration and
  rollback. The iteration 059 summary replays byte for byte.
- Verdict: SOFTWARE VERIFIED, HARDWARE VALIDATION PENDING.

Iteration 061, 2026-12-11. Claude worked solo on ERR-117.
[Build record](../en/BUILD_MEMORY.md#iteration-061-sf10-first-delivery-under-a-full-registry)

- ADR-078: a Request that only a boosted SF10 slot carried starts an SF10
  trial for a session that has not delivered. The opt-in long soak passes
  all 16 seed and rule runs (before: 17 Client runs never delivered).
- ERR-118: the Gateway listing described that trial since iteration 056,
  before the firmware had it; the listing and figure now match the code.

Iteration 060, 2026-12-11. Claude worked solo on the owner's queued CI
and release quality gate task.
[Build record](../en/BUILD_MEMORY.md#iteration-060-ci-and-release-quality-gates) ·
[CI](../en/CI.md)

- ADR-077: GitHub Actions gates on every pull request (Python and native
  suites, ASan and UBSan, libFuzzer, six option builds with a size budget
  and warnings as errors, cppcheck, shellcheck, actionlint, gitleaks, OSV),
  a nightly run and a tag release with a manifest, SBOM, checksums and
  provenance. Actions, packages and tools are pinned. Remote run
  48684367998 passed all 16 jobs; the release dry run 48684368549 passed.
- New suites: `test_frame_codec` (golden bytes, every refusal class,
  ported from `v0.2.0-alpha.7`) and `test_model_check` (bounded exhaustive
  exploration of the payload queue and port).
- ERR-112 to ERR-116: a stale schedule version in the secure deployment
  guides, an unguarded index and cppcheck findings, Starlette advisories
  under PlatformIO 6.1.19, the first two CI runs, and build paths in the
  images.
- ERR-117: the first nightly run found that SF10-floor Clients can miss
  the 400-frame first-delivery bound of the long soak since iteration 056
  (17 of 2,048 Client runs); fixed in iteration 061 (ADR-078).

Iteration 059, 2026-12-11. Claude supervised three Codex workers (engine,
framework, host experiments), audited their branches and took over each
lane when the Codex usage limit stopped it.
[Build record](../en/BUILD_MEMORY.md#iteration-059-experiment-framework-and-evaluation) ·
[Results](../research/EXPERIMENT_RESULTS.md)

- ADR-076: a preregistered experiment framework
  ([contract](../research/experiments/CONTRACT.md),
  [guide](../research/EXPERIMENTS.md)) with a MODEL engine over the
  production SF rules, selectors and airtime accountant, HOST_SM
  scenarios in `test/test_experiments`, separate calibration, evaluation
  and validation seeds, precision-based replication, and a
  claim-to-evidence matrix ([claims](../research/CLAIMS.md)). Bench
  procedures are NOT MEASURED ([procedures](../en/EXPERIMENT_PROCEDURES.md)).
- 43,610 MODEL runs and 240 HOST_SM runs: the freshness rule is lower
  than the rotation in 16 of 17 feasible scheduling scenarios and in all
  SF, robustness and validation scenarios, higher under a 10 % duty
  budget (H21). A normalized-age rule with provisioned periods matches or
  beats it for periodic traffic, and a contention baseline beats every
  scheduled rule under a duty cycle (H19).
- ERR-111: the engine simulated networks the firmware refuses; fixed and
  rerun. Nine framework and tool findings were fixed before the final
  sweeps.

Iteration 058, 2026-12-10. Claude worked as the only agent: a research
iteration on group selection.
[Build record](../en/BUILD_MEMORY.md#iteration-058-freshness-aware-group-selection) ·
[Freshness scheduling](../research/FRESHNESS_SCHEDULING.md)

- ADR-075: schedule revision 4 lets a Beacon name any registered Clients
  in increasing ID order. The Gateway chooses groups through one
  interface with two rules sharing every constraint: the rotation
  (default) and `ADAPTIVE_LORA_SCHEDULER=1`, a freshness rule that learns
  each position's demand from poll outcomes and keeps a revisit bound of
  `2 × sweep + N − 1` sent frames. `SCHEDULE_CONFIG` reports `scheduler=`.
- ERR-109 fixed on the host: a `LATEST_VALUE` queue now replaces the
  link's sample until a Request commits it; before, it sent a sample up
  to one poll gap old. A read-only Codex review of the first version
  found two queue defects, a revisit gap after missed Beacon launches and
  several wrong published numbers; all were corrected in this iteration. ERR-110: the first freshness estimator starved
  rarely polled positions under saturation; the inversion gap is now
  clamped at the rotation sweep.
- `tools/freshness_model.py`: 54 scenarios, 8 policies, 20 seeds. The
  rule lowered the mean normalized age against the rotation in 46 of 48
  scenarios in both seed halves, with negative results recorded for light
  Poisson load, deep duty-cycle saturation and the duty-limited regime.
  Dividing the index by the slot cost was rejected on two seed sets.

Iteration 057, 2026-12-10. Claude worked as the only agent: a
threat-model-driven security iteration.
[Build record](../en/BUILD_MEMORY.md#iteration-057-threat-model-and-security-engineering) ·
[Threat model](../en/THREAT_MODEL.md)

- ADR-071, ERR-105 fixed on the host: Gateway sessions are numbered in
  `alora_ses` and a Client saves its highest confirmed session, so
  replayed Beacons of older sessions are refused across resets.
- ADR-072: `generation.json` per credential generation; the installer
  refuses image digests that differ, generations that do not descend from
  the board's and revoked positions registered again. `SECURE_PROFILE`
  reports `generation`, `session` and `session_floor`.
- ADR-073: entropy check before the DRBG seed, RFC 6979 and RFC 4231
  known-answer tests, the `test_fuzz` suite, the platform pinned to its
  release URL (ERR-107). ERR-108 (core dumps in plaintext flash) is open
  and mitigated by the decommissioning procedure.
- `SECURITY.md`, [threat model](../en/THREAT_MODEL.md) and the
  [secure deployment checklist](../en/SECURE_DEPLOYMENT.md).

Iteration 056, 2026-12-10. Claude worked as the only agent. Schedule
revision 3 fixes ERR-103 and ERR-102 on the host.
[Build record](../en/BUILD_MEMORY.md#iteration-056-schedule-revision-3-beacon-lattice-and-request-sf)

- ADR-069, ERR-103: Beacons start on a session lattice; a Client refuses
  a Beacon of its session that starts more than 80 ms plus 100 ppm of the
  gap off the predicted lattice point, before the signature check. An
  anchor expires after an hour. Requests to an unconfirmed session back
  off from 1 to 16 periods.
- ADR-070, ERR-102: an SF10 Client sends its Request at SF10, and a
  silent position gets an SF10 Request slot, so a Client that only SF10
  reaches joins while the unchanged SF policy climbs. The downlink stays
  at SF9.
- ERR-105 (open): a replayed Beacon of an older Gateway session can still
  elicit a Request once the Client's session is silent. ERR-106: the
  ESP32 toolchain rejected `return {}` for a roster.

Iterations 054 and 055, 2026-12-10. Two Claude workers ran one lane each;
this session supervised, audited and integrated them, and wrote the
records. [Build record 054](../en/BUILD_MEMORY.md#iteration-054-regional-rf-profiles-and-airtime-management) ·
[Build record 055](../en/BUILD_MEMORY.md#iteration-055-reliability-delivery-semantics-and-integration)

- 054 (ADR-065, ADR-066, ERR-101): every role record names a regional RF
  profile (schema 3); without a valid one the radio stays off. Every
  transmission passes one airtime accountant, which charges a full
  window at boot. The Gateway refuses a network its profile cannot carry.
  The `ID_920_923` limits were checked against the official documents.
  ERR-102 (SF9 control margin) is open.
- 055 (ADR-067, ADR-068, ERR-104): delivery stages with a `Sink`, a
  bounded application queue, record-level duplicate suppression, a
  restart hold and bounded radio restarts, health lines, fault injection
  and a seeded stress run. ERR-103 (replayed Beacon shifts a Client's
  calendar) is open.

Iteration 053, 2026-12-10. Claude worked as the only agent.
[Build record](../en/BUILD_MEMORY.md#iteration-053-configuration-lifecycle-and-module-boundaries)

- Module boundaries (ADR-064, ERR-100): `tools/test_architecture.py`
  checks the layers config, protocol, settings, radio, diagnostics, app
  and entry. Three upward edges and a config, protocol, config cycle were
  removed without changing a loaded firmware byte.
- Configuration (ADR-063): the role record is schema 2 and carries the
  frequency, TX power, payload ceiling and Client workload, bounded by
  the new `include/board_profile.h`. Schema 1 still loads with the
  defaults; invalid or newer records keep the radio off; `RF_CONFIG` and
  `CONFIG` report the effective values. Wire v7 is unchanged.
- `tools/secure_provision.py --profile` writes a network's records from
  a deployment profile. The checker ties the tool's limits to the
  headers. [Configuration](../en/CONFIGURATION.md)

Iteration 052, 2026-12-10. Claude worked as the only agent.
[Build record](../en/BUILD_MEMORY.md#iteration-052-assurance-watchdog-start-and-adr-coverage)

- ERR-098 fixed on the host (ADR-061): the loop watchdog starts at the
  end of setup. Before, a radio that does not answer kept RadioLib in
  detection retries past the 5 s timeout, and the board would have reset
  on every boot without a console.
- H11 done: wire-v7 tests for a Gateway stall across a receive slot, a
  lower-SF trial without a receipt and an outage during a downshift
  trial. New tests for logs free of credential and payload bytes and for
  the `alora_nvs` label of the `Preferences` adapter (ADR-062). Each new
  test fails when its rule is removed from the source.
- [Assurance](../en/ASSURANCE.md): requirement traceability, readiness,
  failure modes and technical debt with five evidence classes.
- ERR-099: a shell escape broke one local build, and a stopped
  background run overlapped later runs. Those runs were repeated.

Iteration 051, 2026-12-09. Claude worked as the only agent, as lead and
worker. [Build record](../en/BUILD_MEMORY.md#iteration-051-err-095-without-the-snr-offset-and-merge)

- ERR-095 fixed on the host without the uncalibrated SNR offset
  (ADR-060): budget hold, one-miss climb and the SF10 hold for a fresh
  session. Every Client of the stationary sweep delivers within 321
  frames; the 24-hour model changes by −0.6% to +0.0%. The
  request-margin start is opt-in again.
- Iteration 050 added three v7 ADR integration tests (H11 in part).

Iteration 049, the same day, built the single image:

- One firmware image, wire v7, for every board (ADR-056). The wire v1,
  v2, v3, v5 and v6 images, their tests and models left the tree. The tag
  `v0.2.0-alpha.7` keeps them.
- ERR-023: the role and credentials moved to the dedicated `alora_nvs`
  partition, which the Arduino core never formats (ADR-057). The
  installer gained `--from-default-nvs` and `--replace`.
- ERR-009: RadioLib builds with static SPI buffers. ERR-021: a 5 s loop
  watchdog resets a stuck board.
- ERR-092 and ERR-095: three SF policy experiments became opt-in build
  options with a status token (ADR-058). The default policy is unchanged.
- H3 and H4: `tools/capture_join.py` and the multi-Client run record.
- ERR-096: host runs started from an agent shell were stopped with the
  session. ERR-097: three tests assumed the default SF policy.

## In flight

Work that has started but is not merged. Remove a row when its pull
request merges or closes.

Iteration 073 merged through [PR #46](https://github.com/gedxxe/Adaptive-LoRa/pull/46)
at `dff4013`. Iterations 082–083 merged through
[PR #54](https://github.com/gedxxe/Adaptive-LoRa/pull/54) at `55d1cb9`.
Physical B11 remains open. The preflash audit merged through
[PR #49](https://github.com/gedxxe/Adaptive-LoRa/pull/49) at `ba4e0d0`.

| Branch | Work | State |
|---|---|---|
| `codex/084-integration-docs` | Integration handover, research and ACK guard | Owner review per AGENTS.md. |

## Next

1. Owner decision on the regional profile, antenna and feeder loss for
   the bench (B8), then reprovision the pair with schema 3 records: a
   board with an older record no longer transmits.
2. Bench items B9 and B1: migrate the provisioned pair to `alora_nvs`,
   then check delivery and one Gateway restart on `0.3.0-alpha.1`. Check
   `RF_CONFIG`, `RF_PROFILE`, `AIRTIME` and `stored_schema` on both boards.
   [Field trial](../en/FIELD_TRIAL.md) · [Backlog](BACKLOG.md#bench-work)
3. Bench item B6: erase the default `nvs` on a provisioned board, stop
   the loop on a fixture and boot with the radio held in reset, to observe
   ERR-023, ERR-021 and ERR-098 fixed.
4. Bench items B10 and B11: the RF validation and reliability acceptance
   procedures. B3: radio timing on the probes, so M3 and M4 can close.
5. When boards are available, bench item B12: the security acceptance checks of the
   [secure deployment checklist](../en/SECURE_DEPLOYMENT.md#acceptance-on-the-boards),
   and the relative clock drift that the Beacon freshness bound assumes
   (B10).
6. Owner item, deferred: enable GitHub private vulnerability reporting
   ([SECURITY.md](../../SECURITY.md) describes the fallback until then).
   Hardware security features stay off during research (ADR-074): never
   propose eFuse work.
7. Use the bench pair to measure the Request-to-DATA SNR offset before
   selecting a calibration range. The archived iteration 067 rerun
   gives the pre-calibration MODEL and HOST_SM baselines.
8. Owner settings for CI (H23): required status checks or a ruleset for
   `main`, and the dependency graph for dependency review
   ([required checks](../en/CI.md#required-checks)). PlatformIO Core
   6.2.0 on the workstations (ERR-114). Enable **Allow GitHub Actions to
   create and approve pull requests**, review the first
   [weekly lock refresh](../en/CI.md#weekly-python-lock-refresh) PR and
   review the Pillow exception by 2027-01-21 UTC.
9. When boards are available, bench item B13: compare the rotation and
   the freshness rule with the same Clients and reporting mix, and
   measure the selection time on the ESP32-S3. The procedures are in
   [experiment procedures](../en/EXPERIMENT_PROCEDURES.md).
10. Inspect the next scheduled Nightly on `main` at 02:17 WIB.
    Check the event and each job conclusion before recording it.

## Open risks

- The session-start rules of ADR-060 are host results. Calibrate the
  Request-to-DATA SNR offset before evaluating the request-margin start.
- The `alora_nvs` installation, migration, the watchdog reset, the setup
  duration, radio timing, range, Client security timing and multi-Client
  delivery are NOT MEASURED.
- A flash rollback can restore revoked credentials. The firmware has no
  rollback counter.
- Legacy AL07 boards can still carry inconsistent network profiles
  (F15, TD11). Reprovision with AL08 to bind the shared values.
- A board with a schema 1 or 2 record stays silent until it is
  reprovisioned with a regional profile (F17).
- Under a duty-cycle profile reset silences a board for one window
  plus up to a bucket, 3,600–3,656.25 s at 1 h (F18, TD13).
- Physical access exposes plaintext credentials. The console remains
  open. Core dumps are suppressed in this build, and old dumps require
  a region erase (RR1, RR2, ERR-108).
- A Client that has never confirmed a session answers a replayed Beacon
  of any session, with backoff (RR3).
- The Beacon freshness bound assumes 100 ppm relative clock error, NOT
  MEASURED. With equal EIRP the SF9 downlink still sets the coverage.
- Schedule revision 4 boards and older boards do not interoperate;
  update every board of a network together.
- The freshness rule's gains are host results with a modeled channel,
  NOT MEASURED on air; it stays off until a bench comparison (B13).
- The regional checks apply the listed limits; they do not establish
  regulatory compliance. The site profile is the owner's decision (B8).
- CI runs on every pull request, but no required check is enforced on
  `main` yet, so a merge can still land a red run until the owner enables
  required checks (H23). CI never exercises hardware.
