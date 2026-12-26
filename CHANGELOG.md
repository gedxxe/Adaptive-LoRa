# Changelog

This file records externally relevant firmware and documentation
changes. It is not a substitute for the append-only build memory.

## Unreleased

- Accept an `ID_920_923` Gateway record with `band_filter=0` when all
  other RF checks pass. The boot log reports the declaration. The filter
  stays a requirement of the decree in the site procedures (ADR-109).

- Compare ROTATION with FRESHNESS on one page with closed forms, three
  LaTeX figures, pros and cons.
  [Comparison](docs/research/SCHEDULER_COMPARISON.md)

- Charge every packet of a frame at its own start time in the freshness
  model (ERR-164). Archived results are unchanged. No firmware change.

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
- [Freshness scheduling](docs/research/FRESHNESS_SCHEDULING.md) and the
  frame-level model `tools/freshness_model.py`.
- A preregistered experiment framework (ADR-076): the MODEL engine
  `tools/experiments/engine/`, the runner, statistics, figures and
  claim-to-evidence matrix, HOST_SM scenarios in `test/test_experiments`,
  and bench procedures marked NOT MEASURED.
  [Results](docs/research/EXPERIMENT_RESULTS.md)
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
- [Release readiness](docs/en/RELEASE_READINESS.md): seven gates with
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

## 0.2.0-alpha.7 — 2026-12-09

Gateway SF policy bookkeeping and logging fixes. Wire versions, PHY,
credentials and NVS are unchanged, so alpha.6 and alpha.7 boards
interoperate. Update the Gateway to get the fixes.

- A valid Request now keeps the Client's SF state active even when the
  Gateway fails to send that frame's Grant. Before, four such frames
  discarded an unconfirmed higher-SF trial and restarted the search
  (ERR-093).
- Adaptive `V3_LINK_SAMPLE` lines keep their last fields at the widest
  values. A line that cannot fit the 640-byte logger slot is counted in
  `log_dropped` instead of being cut (ERR-094).
- The native soak runs all 128 registry positions through the production
  Gateway and Client state machines in wire v6 and v7.
- The agent guide adds a reading order, project context, a state ledger
  checked by the consistency checker, a repository map, role cards for
  solo, supervisor and worker agents, templates and tool notes, and a
  pull request template. The checker also resolves link anchors in the
  current pages.
- Remaining firmware literals have names: ID limits, the console input
  budget, the reboot settle time, the v1 first HELLO delay and the display
  reset timing. Values are unchanged.

## 0.2.0-alpha.6 — 2026-12-08

Configuration storage and build changes. Wire versions, PHY and
credentials are unchanged.

- The plaintext role record uses the NVS namespace `alora_cfg`. A board
  configured by an earlier plaintext image starts in provisioning with
  application transmission disabled. Set its role again. Secure credentials
  are not affected.
- Firmware builds pin `SOURCE_DATE_EPOCH` to the commit time, so clean
  builds of one commit with one toolchain are identical.
- Rotating and secure builds check that one Client at the largest payload
  and SF10 fits a frame, so one registry position cannot stop the
  rotation.
- Source, test and tool files carry SPDX license lines, and the checker
  enforces them.

## 0.2.0-alpha.5 — 2026-12-08

Gateway startup changes. Wire versions, PHY, credentials and NVS are
unchanged.

- A Gateway that starts or restarts stays silent for one superframe before
  its first Beacon: 15.08 s in wire v5 and v6, 15.16 s in v7. A reset in
  the middle of a frame no longer transmits over the previous calendar, and
  Clients accept the first new Beacon. The display works during the wait.
- Native tests add a randomized multi-Client soak for wire v5, v6 and v7, a
  deterministic restart test, and checks that the firmware reservation
  equals the published equations.
- The protocol pages list the v7 frame budget by term. The consistency
  checker compares the v5, v6 and v7 capacity tables with the model.
- AGENTS.md is now a short contract. Detailed agent rules, verification
  steps, writing guidance, multi-agent orchestration and open work live in
  `docs/agents/`. CLAUDE.md imports the same contract.
- The archived start prompt moved to `docs/agents/archive/`.
- The protocol pages describe the payload API results in plain text,
  including `INVALID_BYTES`, `NOT_ADMITTED` and the 32 B submit limit with
  rotation. The AI integration prompt moved to `docs/agents/`.
- The results pages state that a 128-Client v7 sweep exceeds 10 minutes in
  every homogeneous SF case.
- The consistency checker covers the agent pages and the CLAUDE.md import.
- The setup guides explain that a full serial log queue makes the stock
  Gateway refuse DATA without a retry, and give a tested command for a
  smaller rotation registry.
- The verification guide gives a `SOURCE_DATE_EPOCH` build that produced
  identical secure images. Ordinary builds still embed their build time.
- The results pages record that the ADR and rotation models reproduce
  their published tables.

## 0.2.0-alpha.4 — 2026-11-30

- Provisioned v7 test Clients queue synthetic reports automatically and
  follow their assigned slots. Use `ADAPTIVE_LORA_SECURE_APP_ONLY=1` for an
  application that supplies its own reports.
- The v7 Client display shows Beacon synchronization alongside the age of
  the last verified exchange.

## 0.2.0-alpha.3 — 2026-11-30

- The v7 radio adapter rechecks the slot deadline after packet staging and
  skips SET_TX if the window has expired. The next receive or retry uses
  the existing schedule.
- A delayed radio poll preserves an unambiguous TX_DONE IRQ captured
  before the TX deadline.
- Both v1 roles keep retrying transient RX-start failures with the existing
  backoff. The v1 Client anchors its ACK window to radio completion times.
- Secure setup can generate per-board NVS images directly. The host installer
  checks the board and the installed secure build before writing empty NVS.
  Routine firmware uploads can reuse the existing credential generation.

## 0.2.0-alpha.2 — 2026-11-29

### Secure rotating candidate

- Use the received timestamp and authenticated round to process the first valid ACK after a Client loop stall. Report the release version and the Adaptive-LoRa build name in serial status.

- A Client can use a matching signed retry grant after its first DATA launch fails. The secure serial console exposes the schedule revision and queues one test report with `probe`.

- Fixed Gateway Beacon, Grant and ACK timing on ESP32-S3 with a separate signed control budget. Wire v7 schedule revision 2 requires both roles to update and uses the existing credentials.
- Added wire v7 with P-256 Gateway signatures, authenticated Requests and AES-128-CCM DATA. Retries use the original ciphertext.
- Added offline per-board provisioning, a separate secure role namespace, reboot challenge confirmation and fail-closed credential checks.
- Accounted for the full security envelope and processing guard in admission. The secure radio adapter uses a timed SetTx and exposes timing and memory diagnostics.
- Kept plaintext comparison profiles and added a seeded shared-channel ADR model. The secure image requires physical timing, recovery and RF acceptance.
- Updated the English and Chinese setup guides, airtime notation, and numbered Gateway and Client listings for the secure image.

### Registered Client rotation

- Added opt-in wire v6 scheduling for up to 128 registered IDs and up to eight active Clients per 15 s frame.
- The Gateway retains per-ID ADR state across groups. A Client keeps its pending sample and shows `GROUP WAIT` until selected.
- Added production-scheduler capacity checks and an authentication airtime study. Wire v6 still carries plaintext and the default firmware remains wire v5.
- Added GPLv3 for project-authored code, updated both manuals, and corrected GitHub math rendering.

### Temporary airtime reservations for all DATA SF increases

- Release the extra airtime on failed, denied, or expired SF trials.
  The normal margin decision and the delivery recovery window use
  the same deadline and cooldown.
- Commit a trial when a valid Request echoes a matching DATA ACK from
  the trial. Later timing faults leave that confirmation intact.

### Per-Client receive evidence for SF recovery

- Keep an observed primary DATA miss available to the SF search when a
  later retry or ACK has a timing fault. A local error in the primary RX
  window disqualifies that window.
- Start a budgeted higher-SF trial using the configured rolling miss
  window, so an occasional delivery can coexist with signs of degradation.

### Bounded DATA SF recovery

- After persistent complete DATA misses, try higher SFs within the
  existing airtime budget and require an ACK receipt to keep a trial result.
- After a control gap, allow a same-session Client to retry a higher SF
  at which DATA was accepted before its ACK receipt went missing.
- Keep shared control at SF9 and preserve the 15 s adaptive schedule.

### Gateway ADR hotfix

- Qualify complete DATA loss with the current Request margin in all three
  ADR rules. This avoids increasing SF solely because DATA was absent
  after a strong Request.
- Bound downshift trials by frame ID, even when reports are absent or
  excluded. Keep the previous reservation for rollback.
- Check reachability and hysteresis of policy settings at build time,
  separate model decode and policy thresholds, and update both guides and
  the LaTeX algorithms.

### Experimental Gateway ADR rules

- Add opt-in EWMA and local-trend Kalman rules that use Request SNR and
  distinguish first-attempt success, retry rescue and complete loss.
- Keep the delivery-window rule as the default with wire version 5 and the existing
  full-roster airtime check. Add per-report diagnostics and a seeded host model.

### 32-byte adaptive test samples

- Generate neutral ASCII DATA with a node ID, sample counter and `HELLO WORLD`.
- Reserve 32 B per Client in the adaptive roster and keep the 15 s frame.
- Document the eight-Client airtime limits and the effect on a possible
  70-Client rotation.

### Adaptive recovery during a walk

- Keep the last confirmed recovery SF after releasing an idle Client's airtime reservation.
- Raise the requested SF after two degraded results in three eligible reports. Roll back a lower-SF trial if the Client never confirms its receipt.
- Show missing Grants and locally missed transmissions on the Client screen.
- Update both READMEs and the LaTeX algorithms for SF recovery, rollback and airtime checks.

### SF10 DATA grants

- The adaptive image uses wire version 5 and permits SF7–SF10 DATA grants when the full roster fits. Control stays at SF9.
- The Gateway can probe back down from SF10 after sustained delivery and sufficient SNR. SF11 and SF12 remain model inputs.
- PlatformIO defaults to the adaptive image. Upgrade all boards in the roster together.

### Field display and matched SF comparison

- Every adaptive display page shows the last DATA TX or RX SF and configured CR.
- The Gateway excludes a Client's unobserved receive slot from ADR training.
- A build-time Gateway comparison holds DATA at SF7 using the same handshake and retry rules.

### Eight-Client adaptive test profile

- Reserve 16 payload bytes per Client in the adaptive test roster. The
  protocol still encodes up to 64 B, and the fixed-SF roster keeps its ceiling.
- Require on-time ACK completion for retry authorization and preserve
  Gateway delivery samples when local frame timing fails. Exclude those
  samples from ADR review.
- Capture a Gateway and up to eight Client serial ports in a single run.
  Document the modeled SF9 capacity and the 70-Client research target.

### Adaptive SF walk-test image

- Add the opt-in v4 image with SF9 control, per-Client SF7–SF9 DATA
  grants, bounded trial and rollback, and reservations for peer traffic.
- Record applied and acknowledged DATA SF, delivery observations and
  retune-to-RX service timing for a two- or five-board walk test.
- Put the adaptive setup, original vector figures and airtime equations
  in both READMEs.

### Multiclient timing and link adaptation research

- Make `heltec_wifi_lora_32_V3_multiclient` the default development image.
- Anchor v3 slots to radio completion and preserve current-time launch deadlines.
- Record per-client uplink evidence and add a configurable offline ADR evaluator.

### Protocol v3 OLED diagnostics — 2026-11-20

- Keep Client pages turning in beacon search and show `SEARCH` on every page.
  Preserve continuous RX and resume the handshake on a valid beacon.
- Give the automatic v3 OLED calendar 250 ms of display margin, and retry
  display initialization after transient I²C faults. Correct the v3 page title
  rendering so leftover characters cannot force an unchanged row to redraw.
- Use a single v3 firmware target with OLED. Show v3 link, payload and
  aggregate ACK telemetry on three pages.
- Refresh within the protected quiet tail of an active schedule. Poll for
  radio IRQs between display steps in beacon search.
- Give a v3 client a bounded startup window to show `WAIT` before listening
  for beacons. Begin listening at the deadline or after an OLED fault.
- Rotate v3 pages in order and start the dwell time after each completed
  repaint.
- Open v3 retry slots only after the gateway confirms the corresponding
  bitmap transmission in time for the retry round.

### Multi-client scheduled research link — 2026-11-20

- Add an opt-in v3 image for up to eight scheduled clients. Gateway grants
  use actual submitted byte counts. Aggregate feedback assigns shared
  retry slots and tracks delivery independently per client.
- Add a bounded 0–64-byte application interface and one bench payload source.
  Preserve the v1 and v2 wire formats and NVS schema 1.
- Set the default reporting interval to 3,000 ms and M2 ACK timeout to
  1,000 ms. Derive v3 superframe timing independently of both values.
- Add bilingual startup instructions and document the analytical capacity
  above eight clients. Physical timing and RF acceptance remain open.

### One-client scheduled research profile — 2026-11-20

- Add opt-in v2 beacon synchronization, payload-aware TDMA, bitmap feedback
  and up to three identity-preserving retries. The default and OLED builds
  still use v1 HELLO/ACK.
- Restore the 10,000 ms default reporting interval and M2 ACK timeout. Keep
  existing NVS values and schema 1. Update OLED freshness to use the ACK window.
- Request 22 dBm at fixed 915.0 MHz/SF7/BW125 and explicitly configure SX1262
  high-power protection. Conducted output, supply behavior and RF timing
  remain unmeasured.

### V3.4 bench preparation and OLED diagnostics — 2026-11-19

- Document the reported V3.4 pair and supplied monopoles, with the V3.2
  schematic and V3 Arduino variant identified as reference evidence.
- Add opt-in SSD1306 provisioning, link and counter pages with bounded
  cooperative transfers. The default build omits OLED I/O.
- Expose Gateway/Client telemetry while preserving HELLO/ACK, NVS schema 1
  and the fixed PHY. Document the authorized 3 m bench procedure and
  OLED-on/OLED-off comparison. Physical acceptance remains open.

### Pre-hardware stabilization and host-only research — 2026-11-18

- Synchronize the current agent contract and bilingual status; archive the old
  task contract and correct the active architecture label/boot order.
- Preserve all 302 native regressions and add five tracker-capacity/restart
  characterizations. Production source, NVS, PHY, protocol and versions are unchanged.
- Add tested host-only airtime/reservation tooling, 216 analytical scenarios and
  current-document consistency checks. No production TDMA/bitmap/retry/ADR is enabled.
- Keep failed checker evidence and open dependency/physical gates. No board, NVS
  or RF test is claimed; the dedicated branch is submitted for review without merge.

### Heltec V3.2 HF hardware migration - 2026-11-17

- Replace the active hardware target with ESP32-S3/SX1262 on Heltec WiFi LoRa 32 V3.2 HF: schematic pins,1.8 V TCXO, DC-DC and CP2102/UART0. Preserve one image, NVS roles, protocol1 and firmware0.2.0-alpha.1.
- Retain all290 native cases and add12 tests of the actual adapter;13 capture tests remain separate. The initial native fixture failure and correction are retained. S3 build passes.
- Publish revision/GPIO/API/resource/test/risk audit and updated bilingual bench procedures. Keep all previous iteration evidence; no physical hardware test, later MAC feature or ERR-021 recovery fix is claimed.

### Iteration 013 main integration - 2026-11-13

- Record the canonical-main workflow and fresh ESP32/290-native/13-capture validation for PR #3; preserve iteration histories and branches. No firmware, NVS, PHY, protocol or version change relative to verified Iteration 013. Physical acceptance remains unverified.

### M0-M2 physical acceptance readiness - 2026-11-13

- Prepared backed-up MCU-only and gated two-device procedures, verified vendor pin-function documentation and recorded physical wiring/USB/RF uncertainties.
- Fixed host capture interrupted-success behavior; added single-board mode, timestamp/offset/hash/fragment metadata and13 fake-port checks. Defined explicit CSV cohorts/denominators without changing firmware logs or protocol.
- Documented ERR-021 watchdog/bounded-path options and SDK startup NVS formatting risk. Firmware/bin and290 native cases unchanged; required builds/tests pass. No physical test or hardware acceptance claim.

### Runtime reliability and dependency budgets — 2026-11-12

- Fixed reproduced unbounded boot-ID rejection: eight-call bound, explicit unavailable identity, exhausted-session preservation, TX suppression and one-second observable recovery; no predictable fallback or NVS schema change.
- Fixed reproduced stale runtime timestamps after radio polling, stop and diagnostic draining. Preserved stop-failure/reset and app-before-command policies.
- Added24 reliability cases; all266 earlier tests pass unchanged (290 total), ESP32 PASS. RAM24,564 (+16), flash364,308 (+466); source/ELF timing/allocation audit records open SDK/BUSY/entropy and physical limits. Versions/wire/PHY unchanged.

### Production runtime lifecycle verification — 2026-11-12

- Injected existing storage/radio references into FirmwareRuntime; ESP32 composition owns the concrete adapters. main remains 15 lines; coordinator policy unchanged.
- Added 47 production-runtime boot/provisioning/serial/radio/reboot/session/diagnostic cases. All219 regressions remain passing (266 total); ESP32 build PASS with no new warning messages.
- Documented existing stop-failure/reset and undrained-log behavior, deterministic SDK boundaries, reference lifetimes and +16 RAM/-12 flash bytes. Versions, NVS/wire/PHY and app policy unchanged. No physical NVS/reset/USB/SPI/RF or entropy validation.

### Configuration-store boundary verification — 2026-11-12

- Added five-operation ConfigStorage reference and sole-owner PreferencesConfigStorage adapter; actual NvsConfigStore policy now runs under native fault injection.
- Added 56 passing storage cases; all 163 existing cases pass unchanged (219 total); ESP32 build passes with no new warning messages.
- Preserved numeric namespace, device key, schema-1 24-byte LE/FNV format, error priorities, cleanup, readback and staged boot behavior. Versions unchanged; no hardware durability/power-loss/rollback claim or later MAC feature.

### Production radio-driver fault verification — 2026-11-12

- Separated unchanged RadioDriver policy from LLCC68/SPI/GPIO ownership through one non-owning RadioHardware reference and Llcc68Hardware adapter; application transport unchanged.
- Added 71 deterministic production-driver fault cases; all 92 existing cases remain passing (163 total); ESP32 build passed.
- Preserved state/error/header qualification/deadline/metrics semantics, firmware 0.2.0-alpha.1, protocol 1, NVS bytes and fixed PHY. Physical adapter/IRQ/SPI/RF and dependency timing/allocation remain unverified.

### Adaptive-LoRa repository establishment — 2026-11-12

- Established independent research identity and repository metadata; industrial energy monitoring remains a general application domain.
- Neutralized 265 historical organization/site references plus workstation/device labels, preserving chronological results and error resolutions with redaction provenance and digest records.
- Mechanically renamed C++/native-test identifiers; retained on-device namespace bytes numerically for saved-config compatibility. Firmware 0.2.0-alpha.1, protocol 1, wire/PHY/state logic unchanged.
- Documented implemented versus target protocol/radio/platform/application boundaries. Added no TDMA, bitmap, selective retransmission, ADR or external integration.
- Revalidated ESP32 build PASS and native 92/92 PASS (38 integration scenarios); physical NVS/reboot/SPI/IRQ/RF/antenna remains unverified.

### Software verification of 0.2.0-alpha.1 — 2026-11-12

- Added a six-method transport seam and host tests using actual production client/gateway/logger code; firmware state statements, PHY, provisioning and protocol v1 remain unchanged.
- Fixed legacy MinGW format-macro compilation by using standard C++ `<cinttypes>` in client/logger. ESP32 build passed; 92 native tests passed, including 38 integration scenarios.
- Recorded synchronous NVS/BUSY/SDK serial limits and RadioLib SPI allocation risk; no nonblocking/hardware validation claim.
- Corrected current stock to two LLCC68 modules, one MCU and no fabricated Moxon; physical testing is deferred. No automatic retry, TDMA, bitmap, ADR or external integration added.

### 0.2.0-alpha.1 implementation candidate — 2026-11-12

- Added one-image NVS role provisioning, staged serial configuration and controlled reboot.
- Added LLCC68 asynchronous fixed-PHY HELLO/ACK, explicit bounded v1 codec, ACK echo checks and bounded duplicate tracking.
- Added configurable HELLO interval and queued parseable diagnostics.
- Added native codec/config/sequence/console tests: 44 passed; ESP32 firmware build passed. Earlier failures remain recorded. Physical NVS/radio/RF acceptance is pending.
- Added bilingual bench procedures, raw dual-port capture helper and unexecuted run-record template; all pins/module/USB assumptions remain provisional.
- Aligned receive header-error qualification with pinned RadioLib to avoid false rejection when HEADER_VALID is present; final firmware/native checks pass, physical verification pending.

- Established a single firmware image with NVS-backed Gateway/Client
  role selection.
- Defined safe provisioning behavior when the saved role is missing or
  invalid.
- Defined the first fixed-PHY HELLO/ACK implementation boundary.
- Added explicit build-memory, error-log, and architecture-decision
  record requirements.
- The original documentation baseline contained no source or RF results; the candidate above adds source. No physical RF result is claimed.

## Release rules

- Add a dated entry for every firmware release.
- Keep entries factual and tied to a firmware version or protocol
  change.
- Do not describe planned features as implemented.
