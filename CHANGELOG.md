# Changelog

This file records externally relevant firmware and documentation
changes. The build memory holds the evidence.

## Unreleased

- State the research questions and the contribution, and describe the two
  selectors as Freshness Mode and Rotation Mode in both READMEs. Show
  Algorithm 2 directly with a table of its symbols (ADR-110).

- Reduce the research pages from ten to six, the agent guide from nineteen
  to nine and the logs from 1,462 to about 75 files. Older text stays in
  Git at `0f961f8`. No firmware change (ADR-110).

- Accept an `ID_920_923` Gateway record with `band_filter=0` when all
  other RF checks pass. The boot log reports the declaration. The filter
  stays a requirement of the decree in the site procedures (ADR-109).

- Compare ROTATION with FRESHNESS on one page with closed forms, three
  LaTeX figures, pros and cons.
  [Comparison](docs/research/SCHEDULER_COMPARISON.md)

- Charge every packet of a frame at its slot in the freshness model
  (ERR-164). A rerun keeps the archived conclusions. No firmware change.

- Give every symbol one meaning in the documents and the three algorithm
  listings, correct the explanation of the FRESHNESS index and write all
  formulas in the form that GitHub draws (ADR-108, ERR-163).

- Draw every project figure from code in one IEEE style. Add an airtime
  figure and a memory figure with RAM and flash. No firmware change.

- Refresh the Python locks weekly through a review PR. The OSV gate
  accepts reviewed, version-exact exceptions within a 30-day window
  and fails when an exception is stale (ADR-107).

- Refuse unknown Gateway application sink results instead of acknowledging
  them as accepted DATA (ERR-161).

- Update the research title and align the TeX listings with the scheduler,
  the DATA path and the record delivery contract in both languages.
  Expand the integration handover for external applications (ADR-106).

- Enable Client store-and-forward and Gateway record filtering by default.
  Use `delivery on` and `delivery off` for a persistent mode change
  after draining. Store the Client FIFO in the new `alora_fifo` partition.

- Route Client submissions through the attached `PayloadQueue` when present.

- Detect oversized durable backlogs with either copied-count or
  total-count storage adapters (ADR-103).

- Refuse partial FIFO recovery after a capacity reduction (ADR-102).
  ADR-103 supersedes its adapter count requirement.
- Make the capacity model available as `python -m tools.model_multiclient`.
  The research title now names the two delivery metrics studied.

- Refuse unknown queue modes and duplicate restored record identities
  before handing samples to the transport (ADR-101).

- Select `heltec_freshness` in VS Code for the experimental FRESHNESS
  scheduler. The default firmware uses ROTATION (ADR-100).

- Size the Gateway feasibility check from the largest roster its
  configured calendar can actually carry (ADR-099).

- Refuse installer session rollback, ambiguous destination data and
  unapproved identity changes. Report rolling frame cadence separately
  from nominal load and leave reusable watchdog headroom (ADR-097,
  ADR-098).

- Keep the durable queue head in RAM until the storage removal commits.
  Failed removals hold subsequent delivery and retry at most once per
  frame period (ADR-096).

- Check the scheduled TX deadline after RF-switch preparation and
  prevent RadioLib's pre-transfer BUSY wait from dispatching a late
  SET_TX (ADR-095).

- Reserve watchdog headroom before any TX command and retain the full
  reservation on uncertain completion. Duty-limited nodes can defer
  more frames at the end of their budget (ADR-094).

- Bound deployment model inputs and require explicit RF values in the
  provisioning API. Share manifest validation and strengthen common-clock
  duty evidence (ADR-093).

Changes after the 0.3.0-alpha.1 notes were written. The firmware still
reports `0.3.0-alpha.1`, and no board runs a tagged image of it yet. Wire
v7 and the PHY modulation are unchanged. The role record moved to schema 3
and a reset history namespace, `alora_rst`, joined the default `nvs`
partition. The `alora_nvs` layout is unchanged. New provisioning writes
AL08 and still supports the AL07 read path.

- Count a position's turn after Beacon completion. Preserve rolling RF
  history through missed launches and settle timeout charges (ADR-083,
  ADR-084).
- Bind new credential generations to the RF profile and validate role
  identity before installation. Limit default-NVS migration to an
  unused destination (ADR-086).
- Add an opt-in record sink and offline ALORA1 importer. Validate restored
  queue records and track 16-bit sequence wrap in captured streams
  (ADR-085).
- Check main CI and Nightly for the exact tag commit before packaging a
  prerelease (ADR-087).
- Keep SX1262 HEADER_VALID readable without raising DIO1 before packet
  completion (ERR-131). Show boot faults, duty waits and the active SF policy.
- Keep a full hardware timeout charge after an uncertain TX start
  (ADR-088). Add the bilingual first [field trial checklist](docs/en/FIELD_TRIAL.md).
- Refund the provisional airtime charge when standby fails before TX
  setup. Require explicit site RF inputs in the provisioning CLI and
  reject duplicate profile and manifest keys. Require consistent session,
  credential and RF evidence in the capture tools (ADR-089 to ADR-091).
- Require RF-envelope edges for measured-duty scoring (ADR-092).

- The loop watchdog starts at the end of setup, so a board whose radio
  does not answer logs `RADIO_INIT` with `result=failed` and keeps its
  console instead of resetting on every boot (ERR-098, ADR-061).
- New host tests: a Gateway stall across a receive slot, a lower-SF trial
  without a receipt, an outage during a downshift trial, logs free of
  credential and payload bytes, and the `alora_nvs` label of the
  `Preferences` adapter (ADR-062).
- [Assurance](docs/en/ASSURANCE.md): requirement traceability, readiness,
  failure modes and technical debt.
- The role record is schema 2 (32 B) and carries the channel frequency,
  TX power, payload ceiling and Client workload (ADR-063). Schema 1
  records still load with the former values as defaults. A record
  outside the board or protocol limits keeps the radio off. `CONFIG` and
  the new `RF_CONFIG` line report the effective settings and the stored
  schema. The console sets `frequency-khz`, `tx-power-dbm`,
  `payload-bytes` and `workload`. An image without this change keeps a
  schema 2 board in provisioning.
- `include/board_profile.h` replaces `include/board_pins.h` and holds
  every board fact. `include/payload_config.h` is removed (ERR-100,
  ADR-064). `tools/test_architecture.py` checks the module layers.
- `tools/secure_provision.py --profile` writes the records of a network
  from a deployment profile. Templates are in `tools/profiles/`.
  [Configuration](docs/en/CONFIGURATION.md)
- Every role record names a regional RF profile (schema 3). Without a
  valid profile the radio stays off and the board reports why. The table
  holds `ID_920_923` and `US_FCC_15_249`, verified against the official
  documents, and `US_FCC_15_247_FHSS` and `EU_868_SRD`, which this board
  cannot use. Boards provisioned before this change must be reprovisioned
  before they transmit (ADR-065, ERR-101).
- Every transmission passes one airtime accountant; under a duty-cycle
  profile a board waits one window after any reset. The Gateway refuses
  a network that its profile cannot carry. An exact LoRa airtime engine
  replaces the closed form without changing the calendar (ADR-066).
- Delivery stages, a bounded application queue with latest-value, ordered
  and store-and-forward policies, record-level duplicate suppression, a
  restart guard against reboot loops and bounded radio restarts, and
  `HEALTH`, `DELIVERY`, `QUEUE` and `AIRTIME` status lines (ADR-067,
  ADR-068, ERR-104). A replayed Beacon that a Client missed can still
  shift its calendar (ERR-103, open).
- [RF profiles](docs/en/RF_PROFILES.md), [Operations](docs/en/OPERATIONS.md)
  and a bench validation procedure in the setup guide.
- Schedule revision 3. Beacons start on a session lattice and a Client
  refuses a Beacon of its session that starts off it, so a replayed Beacon
  moves its calendar by at most 80 ms plus 100 ppm of the gap (ERR-103,
  ADR-069). An airtime-deferred frame waits for the next lattice point.
  Requests to an unconfirmed session back off from 1 to 16 periods
  (ERR-105, open). An SF10 Client sends its Request at SF10, and a silent
  position gets an SF10 Request slot, so a Client that only SF10 reaches
  can join (ERR-102, ADR-070). Under `ID_920_923` one registered Client is
  served every 450 s instead of 400 s at 32 B. Revision 2 and 3 boards do
  not interoperate. New log lines `beacon_off_lattice`, `session_hold` and
  `REQUEST_SF`; the Client display shows `SESS HOLD`.
- Gateway sessions are numbered and saved in a new `alora_ses` namespace
  of `alora_nvs`; a Client saves its highest confirmed session and refuses
  Beacons of older sessions across resets (ERR-105, ADR-071).
  `SECURE_PROFILE` reports `generation`, `session` and `session_floor`.
  Installing with `--replace` clears `alora_ses`; reinstall a Gateway of a
  live generation with `--gateway-session-floor`.
- `secure_provision.py` writes `generation.json`; `--previous` chains
  generations and keeps revocations. The installer refuses changed images,
  generations that do not descend from the board's and revoked positions
  registered again (ADR-072).
- A stuck or biased startup entropy source keeps the radio off. New
  known-answer tests (RFC 6979, RFC 4231) and the `test_fuzz` suite. The
  platform is pinned to the pioarduino 55.03.311 release URL (ERR-107,
  ADR-073).
- [Security policy](SECURITY.md), [threat model](docs/en/THREAT_MODEL.md)
  and [secure deployment checklist](docs/en/SECURE_DEPLOYMENT.md).
  Core dumps can hold stack contents in plaintext flash; decommissioning
  erases the whole flash (ERR-108).
- Schedule revision 4. A Beacon may name any registered Clients in
  increasing ID order, and the Gateway chooses groups through one
  interface with two rules: the rotation (default) and a freshness rule,
  `ADAPTIVE_LORA_SCHEDULER=1`, that ranks positions by an expected age
  reduction learned from poll outcomes, packs them under the exact frame
  reservation and keeps a revisit bound of `2 × sweep + N − 1` sent
  frames (ADR-075,
  ERR-110). `SCHEDULE_CONFIG` reports `scheduler=`. Revision 3 and 4
  boards do not interoperate. The freshness rule is a host result; it
  stays off until a bench comparison.
- A `LATEST_VALUE` queue now sends the newest value it holds when its
  Request goes out; before, the link kept the first sample it was
  handed, up to one poll gap old (ERR-109).
- [Mode comparison](docs/research/SCHEDULER_COMPARISON.md) and the
  frame-level model `tools/freshness_model.py`.
- A preregistered experiment framework (ADR-076): the MODEL engine
  `tools/experiments/engine/`, the runner, statistics, figures and
  claim-to-evidence matrix, HOST_SM scenarios in `test/test_experiments`,
  and bench procedures marked NOT MEASURED.
  [Results](docs/research/RESULTS.md)
- [Continuous integration and release gates](docs/en/CI.md) (ADR-077):
  GitHub Actions on every pull request, a nightly run and a tag release
  with a manifest, SBOM, checksums and provenance. Project firmware
  sources build with warnings as errors. New host suites: golden wire
  bytes and every codec refusal class (`test_frame_codec`), and a bounded
  exhaustive exploration of the payload queue and port
  (`test_model_check`). The secure deployment guides now state schedule
  version 4 (ERR-112). `Plan::retrySpan` stops when no position is left
  (ERR-113); firmware behavior is otherwise unchanged.
- A Client whose Request reaches the Gateway only in the boosted SF10
  Request slot, and whose session has not delivered, gets an SF10 DATA
  trial at once instead of climbing one SF per missed turn (ADR-078,
  ERR-117). In the 128-Client long soak every Client now delivers within
  400 frames. Gateway behavior changes; Clients are unchanged.
- A Client's lattice anchor that no Grant has confirmed gives way to a
  newer live Beacon that starts earlier than the anchor predicts, and a
  reset Client sends no Request on the first Beacon of its floor's
  session until the next one lands on that lattice (ADR-079, ERR-119).
- The rotation cursor moves once a Beacon completed on air. A Beacon that
  missed its launch no longer costs its group a turn (ERR-120).
- `tools/bench_acceptance.py` scores a captured hardware run per
  criterion as PASS, FAIL or NOT MEASURED; the bench runbook gives the
  procedure for B4, B11 and B13. No board has been scored yet.
- Experimental build option `ADAPTIVE_LORA_GATEWAY_DUTY_PRICING` (default
  `0`) prices Gateway control airtime in the freshness rule when a duty
  budget binds. It did not meet its promotion criterion (ADR-080).
- The iteration 059 experiments were rerun on the current firmware and
  engine; the results and claims pages carry both runs.
- A Client that only had no sample keeps its SF when its Request arrives
  in the boosted SF10 slot with an SF9 margin, instead of starting an
  SF10 trial (ADR-081, ERR-121).
- The firmware no longer writes core dumps to flash (ADR-082, ERR-108).
  CI fuzzes the secure envelope and the credential loader.
- A failed radio reinitialization no longer leaves the driver reporting
  ready (ERR-122).
- [Release readiness](docs/en/ASSURANCE.md#readiness): seven gates with
  their evidence; corrected operator procedures with migration and
  rollback; `tools/experiments/replay.py` regenerates a results summary
  from recorded evidence.

## 0.3.0-alpha.1 — 2026-12-09

One factory image. Every board runs `heltec_wifi_lora_32_V3_secure`,
wire v7 with schedule revision 2. The wire, PHY and credential format are
unchanged from alpha.7, but the credentials move to a new partition, so
migrate each provisioned board once after the upload.

- The wire v1, v2, v3, v5 and v6 images, their role state machines,
  tests and host models are removed (ADR-056). The tag `v0.2.0-alpha.7`
  keeps them. `PROTOCOL_VERSION` and the plaintext namespace `alora_cfg`
  are retired.
- The role and credentials live in the dedicated `alora_nvs` partition
  of a project `partitions.csv`, which the Arduino core never formats
  (ERR-023, ADR-057). `tools/install_secure_nvs.py --from-default-nvs`
  copies the record of a board provisioned before 0.3.0. Installing over
  existing NVS data needs `--replace`.
- A loop that stops returning for 5 s resets the board through the task
  watchdog (ERR-021). `status` reports `loop_watchdog`.
- RadioLib builds with static SPI buffers (ERR-009).
- A new or restarted Client reaches its DATA SF sooner (ERR-095,
  ADR-060): a trial limited by one group's budget waits for the next
  group, a fresh session with a thin margin climbs after one miss, and its
  unconfirmed SF10 loss keeps the trial. In the stationary 128-Client
  soak every Client delivers within 321 frames of a Gateway start.
  `params_version` becomes 6 and `freshMisses` is a named parameter.
- Build options select the ADR rule, a fixed-SF7 Gateway,
  application-only Clients, the loop watchdog and three opt-in SF
  experiments: request-margin start, early downshift and an SF10 retry
  (ADR-058, ADR-060). The Gateway reports them as `adr_rule` and
  `adr_options` in `SCHEDULE_CONFIG`. [Build options](docs/en/BUILD_OPTIONS.md)
- `tools/capture_join.py` joins a capture into one CSV row per Client per
  Gateway frame. The run record has fields for multi-Client runs.
- Algorithms 1 and 2 show the wire-v7 checks without profile conditions.

## 0.2.0-alpha.7 and earlier

The notes of the releases before the single wire-v7 image are in the
[snapshot](https://github.com/gedxxe/Adaptive-LoRa/blob/0f961f84a2a22dcfda1bbc4363ec5a00416ea22a/CHANGELOG.md#020-alpha7--2026-12-09).

## Release rules

- Add a dated entry for every firmware release.
- Keep entries factual and tied to a firmware version or protocol
  change.
- Do not describe planned features as implemented.
