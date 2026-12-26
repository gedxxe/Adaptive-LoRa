# Architecture Decision Record

Append decisions. Do not silently change a decision in another document;
record the reason and update all affected documents.

## ADR-001 — One firmware image with NVS role selection

- Status: ACCEPTED
- Date: 2026-11-12
- Context: Gateway and client use identical ESP32-C3 Super Mini and
  Ra-01SCH hardware.
- Decision: Maintain one codebase and one firmware image. Load `GATEWAY`
  or `CLIENT` from validated NVS configuration at boot. If missing or
  invalid, enter provisioning mode with normal radio TX disabled.
- Consequence: Both applications are compiled into one image, but only
  one is activated at runtime. No hardware role detection is attempted.

## ADR-002 — LLCC68 driver, not SX1262

- Status: ACCEPTED
- Date: 2026-11-12
- Context: The installed Ai-Thinker Ra-01SCH module is based on LLCC68.
- Decision: Use RadioLib `LLCC68` and pin RadioLib 7.8.1 for the first
  implementation.
- Consequence: Do not copy SX1262-specific initialization or unsupported
  PHY combinations. Verify LLCC68 constraints.

## ADR-003 — Fixed-PHY HELLO/ACK before MAC scheduling

- Status: ACCEPTED
- Date: 2026-11-12
- Context: Only one gateway and one client are physically available.
- Decision: M0–M2 establish hardware, radio bring-up, and a fixed-PHY
  HELLO/ACK link before implementing TDMA/ADR.
- Consequence: The first RF result is a two-device link test only.

## ADR-004 — Gateway-scheduled TDMA

- Status: ACCEPTED AS DESIGN DIRECTION
- Date: 2026-11-12
- Context: A single LLCC68 cannot receive multiple spreading factors
  simultaneously and must serve clients sequentially.
- Decision: Use a gateway beacon and scheduled client slots. Gateway
  switches its receiver to the expected client’s PHY before each slot.
- Consequence: Slot timing must include airtime, radio switching,
  processing, and measured clock guard. Do not claim multi-node
  collision avoidance before M3/M4 validation.

## ADR-005 — ACK bitmap and deterministic selective retry

- Status: ACCEPTED AS DESIGN DIRECTION
- Date: 2026-11-12
- Context: The network needs explicit delivery status without a separate
  ACK packet per client.
- Decision: Use a schedule-versioned bitmap ACK and deterministic retry
  slots. Preserve packet identity across retries and deduplicate at the
  gateway.
- Consequence: 70 clients require 9 bitmap bytes. Host tests must cover
  1, 10, and 70 clients before field use.

## ADR-006 — Conservative gateway-controlled ADR

- Status: ACCEPTED AS DESIGN DIRECTION
- Date: 2026-11-12
- Context: Per-node RF conditions may vary across a factory.
- Decision: Gateway controls PHY changes using rolling link evidence,
  hysteresis, and versioned propose/accept/commit. Initial adaptation is
  SF7–SF9 at BW125 only.
- Consequence: Do not change PHY mid-superframe. Do not change bandwidth
  or TX power in the first ADR release. Thresholds remain experimental
  until measured.

## ADR-007 — Keep cloud and meter integration out of M0–M2

- Status: ACCEPTED
- Date: 2026-11-12
- Context: Radio link and protocol correctness need independent
  validation.
- Decision: Do not add Wi-Fi, Modbus, PostgreSQL, Vercel, or dashboard
  code in the first firmware delivery.
- Consequence: Add gateway backhaul and meter acquisition as a separate
  integration phase after the radio MAC is stable.

## ADR-008 — Non-monolithic application structure

- Status: ACCEPTED
- Date: 2026-11-12
- Context: Large role-specific `main.cpp` files are difficult to review
  and maintain.
- Decision: Keep `main.cpp` thin; separate runtime, provisioning, radio,
  protocol, gateway app, and client app responsibilities.
- Consequence: Reject changes that move packet parsing, RadioLib calls,
  retries, or ADR decisions into `main.cpp`.

## ADR-009 — Bounded M2 persistence, console, replay window and diagnostics

- Status: ACCEPTED for implementation candidate; date 2026-11-12.
- Decision: NVS schema 1 stores one explicit 24-byte little-endian blob (magic, schema, role, IDs, HELLO interval, reserved bytes, FNV-1a integrity value). The hash detects storage corruption; it is not a wire checksum or authentication. Load and save validate the complete config; save reads back. Failed load keeps UNSET; only reboot activates staged configuration.
- Console uses a 128-byte line buffer, six-token bound and 64-byte loop budget. Add `config set hello-interval-ms <1000..3600000>`; default 5000 ms between completion and next attempt. A role edit preserves IDs; provision all IDs explicitly as in README. Network 65535 is allowed; broadcast reservation applies to node addresses.
- M2 HELLO permits 0–68 opaque bytes (client emits empty payload). ACK is exactly nine bytes, accepted status 0 only. M2 rejects broadcast, future reserved message types and nonzero frame/config/schedule versions; v1 header unchanged.
- Deduplication retains eight session keys with a 64-sequence window each. Older sequences in a retained session are rejected as stale. Oldest session eviction and gateway reboot lose replay history; M2 is neither authenticated nor persistent replay protection. No DATA implementation is added.
- Fixed data PHY SF7 only, private sync word 0x12, XTAL (DIO3 voltage 0), LDO mode; exact module oscillator/regulator/RF-switch behavior remains a bench check. RadioLib default internal DIO2 RF-switch handling is retained; TXEN/RXEN are not MCU-controlled.
- Native USB CDC enabled for the provisional C3 target; verify actual board USB path before flashing. Pins remain provisional.
- Logging uses a bounded 16-line queue and nonblocking drain. Overflow is counted in `status`; loss of required evidence requires repeating the run. RadioLib does not expose the matched chip ID string or status for every metric getter; report driver selection honestly, not silicon identification.

## ADR-010 — Test production M2 apps through a minimal transport reference

- Status: ACCEPTED; date 2026-11-12; scope software-only M0–M2 verification.
- Context: concrete RadioDriver headers pulled Arduino/RadioLib into both apps/logger and prevented current native tests from exercising production transitions. Read-only audit and concrete seam proposal preceded edits (SOFTWARE_AUDIT.md).
- Decision: introduce only six already-used operations in RadioTransport, with bounded hardware-independent RadioEvent. RadioDriver implements this one interface and remains the sole hardware/LLCC68/SPI owner; Runtime retains concrete begin/poll/stop. Apps use a reference, no heap ownership or framework.
- Tests compile the actual app/codec/tracker/config/logger .cpp files. Native-only compatibility headers provide virtual ESP timer and captured Serial byte writes; fake transport injects completed packets/events and errors, not RF/IRQ/SPI behavior. Runtime/NVS are audited, not executed by these app tests.
- No M2 retry policy is added. Test retransmission means replaying byte-identical captured packets; a new application transaction still uses a new sequence. Volatile deduplication boundaries and gateway-reboot history loss remain documented behavior.
- Correction to ADR-009 wording: a bounded logger queue/capacity check does not establish nonblocking behavior of SDK USB calls. Synchronous NVS/BUSY/USB and RadioLib scratch allocation remain explicitly unverified dependencies, not simulated successes.
- Inventory update: two modules/one MCU/no fabricated antenna, no assembled pair. Physical gates remain open; later MAC milestones are not started.

## ADR-011 — Standalone Adaptive-LoRa identity and publication boundaries

- Status: ACCEPTED; date 2026-11-12; firmware 0.2.0-alpha.1 and protocol 1 unchanged.
- Project identity: Adaptive-LoRa. Research title: Reliability-aware TDMA Scheduling and Link Adaptation for Single-Radio LoRa Industrial Energy Monitoring Networks. Industrial energy monitoring is a general motivation, not a protocol dependency or deployment affiliation.
- Explicitly authorized identity/path redaction applies to historical publication copies while preserving chronology, timestamps, versions, results, errors and resolutions. Private originals remain outside publication; historical hashes are fingerprints of original artifacts. Publish a digest/redaction manifest and mark provenance rather than fabricate revalidation.
- Rename internal C++ namespace/native-test identifiers mechanically. Preserve the legacy NVS namespace bytes as a neutral numeric compatibility constant, and preserve storage schema/key/blob, wire fields, pins, PHY and state logic. No storage migration or protocol/version change.
- Retain current RadioTransport/LLCC68 ownership and document platform/application gaps. No generic application payload/event or complete platform-service API is claimed, and no SX1262 implementation exists. Meter/backhaul/database/UI dependencies must stay outside core protocol logic.
- Initialize main only at the project root, retain any fetched remote commits, review sanitized staged files and publish only to the explicitly authorized repository. The remote is currently empty, so no unrelated-history merge is required. No force push, visibility change or automatic tag.
- SDKs/binaries/local configuration/private originals are excluded; technical development records remain tracked. Project license selection is deferred, dependency license references retained, and unlicensed full-text research papers are not included.

## ADR-012 — Verify production RadioDriver through one hardware reference

- Status ACCEPTED; date 2026-11-12; iteration 009, firmware 0.2.0-alpha.1 / protocol 1 unchanged. Pre-edit audit/proposal: RADIO_DRIVER_AUDIT.md.
- Split only the existing radio module: RadioDriver retains all state, bounds, deadline and event/error policy; Llcc68Hardware owns Module/LLCC68/SPI/GPIO/ISR. A non-owning RadioHardware reference exposes only existing hardware calls; Runtime owns exactly one adapter before one driver. No heap/factory/tasks or second adapter.
- Application-facing RadioTransport remains unchanged. Native tests compile actual RadioDriver.cpp and inject return codes, IRQ latch/level/raw flags, payload bytes and explicit uint32 timestamps through a bounded fake, without duplicating driver state logic.
- Numeric status/raw-IRQ values are checked against pinned RadioLib with production compile-time assertions. Fixed initialization/receive arguments and one-flag ISR are moved unchanged. No general PHY/lifecycle configuration service or physical-driver emulator is claimed.
- Preserve existing priorities and lifecycle semantics, including HEADER_VALID qualification, timeout precedence, retained initialized flag after a repeated begin failure, and metrics from a successful read even if final cleanup fails. This task changes testability, not recovery policy.
- Host tests do not run the real adapter, SPI/BUSY/ISR interleavings or RadioLib internals; synchronous waits/allocations, physical NVS/RF and other hardware gates remain open.

## ADR-013 — Verify production configuration policy through five storage operations

- Status ACCEPTED; date 2026-11-12, iteration 010. Pre-edit findings/proposal: CONFIG_STORE_AUDIT.md. Baseline is the verified Iteration 009 remote HEAD, not the subsequently merged main.
- ConfigStorage exposes begin, getBytesLength, getBytes, putBytes and end, held by non-owning reference in NvsConfigStore. One PreferencesConfigStorage owns one Preferences instance and forwards existing namespace/key arguments/results without policy. Runtime constructs the adapter before the store; usage stays serialized and non-reentrant, with each successful begin explicitly ended before readback reopens.
- Keep validation, encoding/decoding, error strings/order and readback comparison inside actual NvsConfigStore; native compiles that production implementation and actual DeviceConfig. The bounded fake contains only byte storage, response plans and operation traces; no schema/codec/store model. No heap ownership/factory/filesystem/general storage framework.
- Original numeric namespace initializer remains identical in NvsConfigStore and its historical label is not decoded. Key device, schema 1, 24-byte LE/FNV format and pure config validator remain unchanged. Firmware 0.2.0-alpha.1, protocol 1, RadioLib 7.8.1, radio/apps/PHY/console/boot dispatcher are protected.
- Failed save does not promise rollback or prove commit durability; readback failure propagates the original load error, not a generic verify error. Valid but different readback remains nvs_verify_failed. Store output remains unchanged after failed load; loaded runtime config is still activated only by the existing reboot workflow.
- Native verifies store policy against simulated responses, not Preferences/NVS internals, physical flash commit/power loss, reboot/corruption recovery, wear or retention. Defensive encode-false branches are retained but not falsely claimed injected. Dependency timing/allocation and hardware gates remain open.

## ADR-014 - Execute the single production coordinator with native SDK adapters

- ACCEPTED 2026-11-12, iteration011; pre-edit RUNTIME_AUDIT.md records the audit/proposal. Firmware0.2.0-alpha.1/protocol1 unchanged.
- FirmwareRuntime receives existing ConfigStorage/RadioHardware references and still owns the actual store, driver, console, logger and optional role apps. No new lifecycle/platform interface, factory, tasks or duplicate coordinator. Esp32Firmware composition solely owns concrete Preferences/LLCC68 adapters before runtime; references outlive it. Main constructs that composition and delegates only (15 lines).
- Actual runtime.cpp policy and freshBootId stay unchanged; only use C++ cinttypes for the legacy native host. Existing native Arduino/esp_timer pattern is extended with bounded serial input/micros/reset/reason/raw-random shims. Same production apps/store/driver/codec/log statements run. Native compatibility headers are not hardware emulators or general production MCU ports.
- Firmware selects standard optional; installed GCC6.3 host selects experimental optional through a project namespace alias when standard header is absent. Both use existing inline emplace/bool/dereference operations, no namespace std changes or heap ownership. Native UNITY_SUPPORT_64 is required consistently in Unity and tests after reproduced ERR-017; no assertions truncated/removed.
- Existing lifecycle policies are characterized, not changed: app update before serial parsing, no hardware poll/stop calls before radio init, staged save until new boot, stop failure still permits reset, reset after100ms captured-clock deadline without log-empty gate, existing nonzero/previous-ID rejection loop. RNG failure liveness and inter-boot collisions are not solved by this seam.
- Low-level fake replies plus the actual production coordinator verify software ordering; simulated object recreation/reset/raw random/serial capacity do not prove physical reset/NVS/USB/entropy/SPI/IRQ/RF. No later MAC or application integration is added.

## ADR-015 — Bounded session renewal and fresh runtime boundary timestamps

ACCEPTED2026-11-12, Iteration012; pre-edit findings and finite RED evidence in DEPENDENCY_BUDGET_AUDIT.md, ERR-019/020. Production generator makes at most8 raw calls and returns0 on unavailable valid value; keep uint32(previous) API with documented failure sentinel, not a second platform interface. SequenceCounter.renew rejects0/previous and preserves old boot/exhausted count on failure. Both apps log SESSION_ERROR/boot_id_unavailable, inhibit normal TX and retry once per1s attempt-start deadline; success logs identity_recovered. Reboot-pending disables recovery. No predictable fallback, per-packet NVS, boot-counter/schema change or entropy-source enablement. The bound assumes raw SDK calls return; it is not a measured WCET or uniqueness/authentication guarantee.

Actual delayed-operation tests reproduced expired-ACK acceptance, early ACK-window anchoring, shortened reset wait and delayed reset checks. Refresh app time after poll, arm100ms after completed stop and evaluate current time after drain. Retain app-before-serial, failed-stop-still-reset, no-log-empty gate, driver/app single-call observation-time/recovery semantics and non-preemptible dependencies. All266 previous cases unchanged/passing;24 new pass; ESP32 passes. New state costs16 staticRAM bytes, flash+466; no new explicit allocation/task/framework. main unchanged15 lines.

Wire/NVS/versions/PHY and one image remain compatible. Installed IDF5.5.5 source constrains entropy claims;32-bit identifiers can collide across boots. Persistent session counter merits a separately versioned power-loss/wear design later. STATIC_ONLY remains0 because it changes stack/capacity without eliminating HAL/SDK allocation. Upstream BUSY-ramp and SDK locks/flash/USB timing remain open, and hard timing/physical acceptance is not established.

## ADR-016 - Backed-up physical gates and capture evidence contract

ACCEPTED2026-11-13, Iteration013. Firmware/native sources and all53 inputs remain byte-identical to012; no architecture/protocol/PHY/watchdog/library change. Physical acceptance is separate from procedure/software readiness; missing hardware, actual wiring/authorization and ERR-021/controlled fixtures remain explicit holds. A configured radio-less MCU still attempts LLCC68 initialization. Use Gateway staging for MCU-only persistence checks with radios physically absent, private same-board ROM backups and verified restore; no unbacked erase/config overwrite, encrypted/secure/incompatible layouts need a separate plan. SDK startup formatting risk ERR-023 is documented, not silently patched.

Capture schema2 retains existing pair/status-only use and adds a single-board mode, pre-open modem-line intent (not reset immunity), timestamp/offset journals, hashes/fragments, operator metadata bound, initial/final state and interrupted/error disposition.13 fake-port cases address demonstrated incomplete-success/evidence gaps (ERR-022), not extra firmware coverage. Default final status/tail is best effort; missing counters/ambiguous logs block evidence. Raw upstream loss is not eliminated by file hashes. Public records exclude private backups/device identifiers until reviewed.

CSV analysis uses a closed HELLO-identity cohort with distinct attempts/completions/receives/ACK starts/completions/accepted counts. Start failures remain in A; PDR uses R intersect completed T; zero denominators/unknown associations stay N/A. Host observation timestamps and firmware transaction_us are not physical RF timing. Normal >=200 completed HELLO run, interventions and injection fixtures remain separate. Earlier physical records not fabricated or overwritten.

## ADR-017 - Canonical main baseline after Iteration 013 integration

ACCEPTED 2026-11-13, explicit user synchronization request. Integrate verified source e431e3f8ffd6e2d95dc126bb68e8231723a13c4d and its Iteration 011/012 history into main through PR #3 with a normal merge commit only. Initial main5bc607cd1a86e5d86ff0fc95ba7a3cd31159b861 contains two unique merge records but no tree difference from the common Iteration 010 ancestor; the conflict-free candidate tree equals the verified source. Preserve both parent histories, every historical branch and all prior records. Add only integration documentation and executed validation logs; no production/test/tool input changes.

Use main as the canonical baseline after successful merge, with future work branched from current main. Rerun ESP32 build,290 native tests and13 fake-serial capture checks before integration; compare final merge tree and inputs to the tested candidate. Firmware0.2.0-alpha.1, protocol1, NVS schema1/namespace/key/24-byte blob, RadioLib7.8.1, fixed PHY and provisional pins remain unchanged relative to013. Existing011/012 fixes are retained, not reimplemented. No physical validation, later MAC feature, squash/rebase/force push or branch deletion is authorized by this decision.

## ADR-018 - Single Heltec V3.2 HF production target

Accepted2026-11-17 (client date), Iteration014. After the original audit-only prompt, the user explicitly authorized implementation while preserving engineering history, and directly requested publication/normal merge. Use Heltec WiFi LoRa 32 V3.2 HF as the sole active hardware target. Replace the active adapter and environment rather than maintaining two production targets; keep past records and Git branches intact.

The official V3 board definition is supported by installed platform55.03.311; no platform upgrade is needed. Use S3FN8/SX1262, GPIO8-14 radio mapping, DIO3 TCXO1.8 V and DC-DC, with source evidence in HARDWARE_MIGRATION_AUDIT.md. Common RadioLib7.8.1 begin already enables DIO2 RF switching. Retain driver's explicit-header/CRC reassertions and all policy/error tests. Select CP2102/UART0 using CDC_ON_BOOT=0; inherited board USB_MODE does not enable CDC. Leave OLED/Vext/battery features absent. V3.2 GPIO36 is low-active and GPIO37 battery measurement high-enabled, reserved for separately reviewed peripheral work.

Keep firmware0.2.0-alpha.1, protocol1, NVS namespace/key/schema1/blob, all app/codec/session/driver state policy and main.cpp unchanged. The selected-driver label changes to SX1262. Maintain915 MHz/10 dBm and the original fixed research PHY; the Moxon is a design baseline, with no fabricated match/gain/RF result. No scheduler/ADR or application integration. ERR-021 remains inherited and open; no third-party patch/watchdog modification. Source migration/build completion does not complete physical M0-M2.

Native compiles the actual new adapter through bounded test-only SPI/RadioLib call recorders, preserving all290 original cases and adding12. The sole old assertion change is the driver label. Initial duplicate fixture declaration failure is preserved (ERR-025); corrected full302 and capture13 pass. These tests verify arguments/forwarding and actual driver interactions, not chip behavior or physical IRQ/TCXO/regulator/RF. Platform/app integration gaps remain. Current operator docs require RF termination even for a single integrated-radio board and same-board private ROM backups; cross-MCU image restore is not a migration procedure.


## ADR-019 — Current contract and host-only scheduling research

Accepted 2026-11-18, Iteration 015. Use a concise AGENTS contract with stable
links to PROGRESS, ownership, acceptance and historical records. Mark the old
CODEX_START_PROMPT as archived and separate current progress from historical
snapshots. A small checker derives board/environment and version facts from
production/config files, checks selected current links/status, and excludes
archives; no permanent test-count or commit-SHA invariant is introduced.

Add Python-standard-library airtime/reservation tooling and a single bilingual
TDMA_FEASIBILITY design note. Unknown timing inputs remain explicit, ACK costs
include complete frames/metadata, retries reserve full rounds and all outputs
are analytical hypotheses. Do not activate reserved messages, scheduler,
bitmap/retry/ADR, change versions or alter production policy. Characterize the
eight-session cache rather than enlarging it; admission/schedule-associated
state is a future M4 decision. ERR-021 stays open without a proven dependency
mitigation. Preserve all historical records. Publish the named branch/PR for
review; this iteration does not authorize automatic merge into canonical main.


## ADR-020 — Optional onboard OLED diagnostics

Accepted 2026-11-19. Keep the original V3 firmware environment as an OLED-off
reference. The OLED candidate extends it with the same board, firmware version,
RadioLib pin, PHY and NVS layout. Use the installed Arduino Wire library and
project-local SSD1306 commands/glyphs. This avoids importing the Heltec
framework and a full pixel framebuffer. The vendor controller/address and V3
variant aliases support that implementation choice. Delivered V3.4 wiring,
RF variant and component revisions require physical evidence.

Esp32Firmware owns the display. Runtime starts Vext/reset sequencing and
later sends read-only snapshots after radio, app and serial work. One changed
page chunk is serviced per eligible loop. The display stops on I²C failure
and logs the reason once. The OLED skips TX, client ACK wait and reboot.
Wire allocates buffers and uses SDK locks. The configured timeout and chunk
limit bound requested I/O, while actual service latency needs measurement.

Telemetry uses application events, separating ACK starts and completions and
keeping a validity flag for receive metrics. These diagnostics wrap counters
modulo 2^32 and reset at reboot. Link state uses a monotonic freshness window
from the last qualifying receive. Preserve byte-level HELLO/ACK and schema 1.
Keep the bench frequency at its existing research value until an authorized
operating profile is selected. Physical evidence is required before M2 closes.

## ADR-021 — Separate v2 research image and restore the fixed PHY

2026-11-20. Keep the default and OLED profiles on protocol 1 and use an
explicit PlatformIO research profile for protocol 2. Both profiles use the
existing NVS role and schema 1. Each wire decoder accepts its own version.
Both roles use fixed SF7, one radio and its existing driver. The v2 calendar
has one peer, uses serviced beacon completion anchors and derives slots from
the advertised payload budget. An explicit missing bit and an unknown
result both allow a retry in the next slot, with the same DATA bytes. An
accepted bit must match the client boot ID and sequence. The retry budget is
one initial transmission plus three retries, as confirmed by the user.

Restore the confirmed 10,000 ms reporting default and 10,000 ms M2 ACK
timeout. Saved intervals still load as recorded. The scheduled profile uses
shorter feedback windows within that budget. Restore the 22 dBm SX1262
request and set its 140 mA high-power OCP after RadioLib `begin()` preserves
60 mA. The PA limit does not specify board input current. Keep V3.2 as the
electrical reference for the V3.4 pair. Bench evidence is needed for actual
output and the experimental guard. ADR remains planned.

## ADR-022 — Exact-length multi-client grants and shared retries

2026-11-20. Keep the v1 M2 and v2 single-client wire formats. Add v3 in its
own build environment. Only gateway-originated BEACON, SLOT_GRANT and
ACK_BITMAP may use the group destination. Request and DATA use the client
source ID and unicast gateway destination. A fixed roster limits admission
to eight clients. The gateway grants exact lengths after receiving requests
and uses the roster index for data ordering and both bitmap masks.

Use a bounded, copied TX buffer and synchronous RX callback. A positive bit
requires the callback to accept DATA and identifies the accepted client
session. Declined delivery remains unset. The gateway retains one packet
per active position for the frame. Each retry round reserves up to four
shared slots and grants them only to missing candidates. Without a current
grant, the client stays silent. Cumulative feedback can recover a lost ACK.

Use a 3,000 ms reporting default and a 1,000 ms M2 ACK timeout. Existing
NVS values remain authoritative. Preserve the 1,000 ms research target and
derive a feasible superframe from the roster budgets, up to 10,000 ms. Keep
the 50 ms provisional guard independent of those settings. v2 retains its
own 10 s feedback budget. Both scheduled images use fixed SF7. Coordinated
PHY changes need a versioned activation and fallback agreement.

## ADR-023 — Schedule OLED work after the v3 radio phases

2026-11-20. Keep dedicated v3 OLED and headless builds. Publish a read-only
v3 telemetry snapshot from validated application events. The v3 runtime
services the display only in a quiet tail, after radio and serial work,
and with no pending IRQ. Local client completion leaves peer DATA and
feedback windows protected. Clients without a usable beacon anchor listen
without display I/O. Provisioning can render with the radio inactive.

Require 10 ms for one display step plus half a radio guard before the next
beacon. Latch a display fault after a measured step over 10 ms. The gate
preserves the existing v3 calendar and packet format. The Wire timeout and
host tests do not establish a physical upper bound for a started call.

## ADR-024 — Keep one v3 firmware build target

2026-11-20. At the owner's request, retire the separate headless v3 ESP32
environment. The OLED environment inherits directly from the base Heltec
board and keeps both v3 and OLED build flags. Native headless and OLED tests
continue to exercise their respective runtime paths. Earlier build evidence
records the targets that existed when those checks ran.

## ADR-025 — Client OLED boot screen before beacon acquisition

2026-11-20. Give the v3 OLED Client up to 400 ms after successful radio
initialization to draw its first WAIT frame while the radio remains in
standby. The main loop continues to service serial commands. A ready
panel, a display error or deadline expiry releases the Client to listen.
After startup, the existing quiet-tail guard applies. This avoids starting
I²C during asynchronous beacon acquisition and does not change the
Gateway's beacon schedule.

## ADR-026 — Advance v3 OLED pages after a complete repaint

2026-11-20. Start the five-second page dwell once the panel has the complete
page. Draw the next title after its body and resume a split repaint at the
same position. Add 150 ms after the radio reservation for the automatically
derived OLED gateway period when the configured cap has room. The supplied
roster changes from 6,516 to 6,666 ms. Relative radio slots, guards, packet
layout and persisted configuration stay the same. Keep the existing IRQ,
I²C and next-beacon checks before each step.

## ADR-027 — Confirm bitmap transmission before opening gateway retry slots

2026-11-20. Keep the next receive mask clear until the radio reports
TX_DONE for the preceding feedback round. Apply the mask only in the
matching frame and retry round, by the first retry slot's start. Later
feedback can still carry cumulative acceptance. This change uses the
existing radio event and v3 wire format.

## ADR-028 — Keep v3 diagnostics available during beacon search

2026-11-20. Protect an active calendar and the next expected beacon RX
completion plus 25 ms. An expired calendar can no longer schedule Client
TX. Keep continuous RX during search and check for pending IRQs between
single OLED steps. A new valid beacon reinstates calendar protection.
The Gateway reserves possible peer activity after beacon or grant TX
errors, then gives the display the remaining tail. Leave the previous
session identity available for replay checks.

Use 250 ms of display reserve for the automatically derived OLED period
where the 10 s cap allows it. The bench period is 6,766 ms. Allow OLED
reset and redraw after a two-second fault backoff in a permitted window.
Once Wire is initialized, reset the panel without cycling the Vext rail
or reinstalling the bus. The v3 wire format still admits at most eight
clients. A 70-node design requires different capacity and control framing.

## ADR-030 — Separate radio completion time from slot launch time

2026-11-21. Latch the first DIO1 edge with the ESP timer and consume it
under a bounded cross-core critical section. The radio driver uses
poll-entry time when only the DIO1 level is available. V3 validates
receptions and anchors Beacon and Grant by completion time. Launch
checks use the current clock to keep expired slots silent. The
specified development roster is Gateway 1 and Clients 2–9.

## ADR-031 — Make multiclient the default and evaluate ADR offline

2026-11-21. The default v3 environment includes the board display. Keep
separate v1 and v2 compatibility builds. Log uplink evidence for each
granted client after the final bitmap completes. Use experiment-provided
thresholds and hysteresis for offline SF recommendations. Keep active
v3 on SF7 while control agreement, recovery and retune costs are open.

## ADR-032 — Per-frame adaptive DATA grants with a common control PHY

2026-11-22. Use an opt-in v4 wire version and SF9 control profile for
the walking experiment. Each Grant carries the DATA SF along with the
existing frame and Client boot identity. DATA and its retries use that SF.
Clients echo their last acknowledged frame in the next Request. Gateway
stability requires a receipt for a delivery at the same DATA SF, as well
as the first-slot delivery streak. The Client resynchronizes at SF9 and
uses volatile PHY state.
Keep v3 available for fixed-SF comparison and leave NVS schema 1 intact.

Reserve the full eight-Client roster's worst-case application lengths,
with four shared retry slots per round. Fund a higher SF before granting
it and keep its reservation during a lower-SF probe. Use an experimental
15 s frame, 80 ms guard, 20 ms retune lead and 300 ms quiet-tail reserve.
Measure the retune-to-RX path separately from packet delivery. Nominal
SNR thresholds and delivery streaks are trial inputs. Evaluate the
trade-off on one roaming Client while measuring stationary delivery.

## ADR-033 — Eight-Client bench load and timing evidence

Use a 16 B ceiling for the adaptive bench roster. The 8 B example fits
this traffic profile. At eight SF9 Clients the modeled frame leaves
0.916064 s after the 300 ms end reserve. The 24 B ceiling leaves 0.096864 s,
and the 64 B ceiling fits only two SF9 Clients with the rest at SF7.
Keep the 64 B codec limit, wire versions, NVS schema and PHY. The fixed-SF
image still advertises 64 B.

Preserve delivery and Rx time even when the Gateway reports a frame timing
fault. A completed bitmap must fall in its receive window and be serviced
before the next DATA round to open retries. Samples with timing faults
remain in captures and do not drive ADR. Keep cumulative feedback in all
four rounds so a Client can recover an earlier missed ACK. Measure the
overhead before experimenting with a different termination rule.

## ADR-034 — Observe DATA and separate scheduler faults from RF loss

Keep the adaptive field range at SF7–SF9. Report the last Client DATA
launch or valid Gateway DATA reception on each display page because the
radio normally returns to SF9 before the screen can refresh. When the
Gateway has no observation of RX readiness in the retune lead and receives
no valid packet in that slot, retain the delivery record and skip that
Client's ADR update. A Gateway-only comparison build freezes DATA at SF7
with the same control exchange and retry budget. Measure the matched pair
before attributing any delivery gain to ADR.

## ADR-035 — SF10 for budgeted DATA slots

Keep the SF9 control exchange and add SF10 to per-Client DATA grants.
SF10 at BW125 fits the existing airtime equation and TX deadline. The
Gateway still reserves the full roster and longest retry slots before
raising an SF. A move from SF10 to SF9 retains the SF10 reservation until
the trial locks. The provisional filtered SNR threshold for that trial is
−8.5 dB. Set the adaptive wire version to 5 so a mixed installation fails
at version validation before a legacy Client can see an incompatible
Grant. Use the adaptive image as the PlatformIO default for field work.

## ADR-036 — Recover the last verified SF after a walk outage

Release an inactive Client's higher-SF airtime after four frame IDs and
keep the Client session, last delivery identity and recovery SF in RAM.
The next valid Request can echo its last ACK, and the Gateway fits the
returning SF into the current reservations. A lower trial may lower that
recovery SF only after a lock. Gateway or Client session changes clear
the candidate.

Use two misses among the last three eligible reports at the same SF.
Successful retries count as first-attempt misses. A failed lower trial,
or six first attempts without a matching receipt, restores the prior SF.
Use the Client display to distinguish missing Beacon, missing Grant and
local TX failures during a walk. DATA still requires an SF9 Grant.

## ADR-037 — Use 32-byte synthetic DATA in the adaptive field profile

The sample generator sends a 32 B ASCII record with a node ID, sample
counter and fixed message. It advances the counter on a new queue entry,
so retries keep the original application bytes and packet identity.
Reserve 32 B for every adaptive roster position. Keep the 15 s period,
the PHY and the existing wire and NVS formats. An earlier Gateway that
advertises a 16 B ceiling cannot grant the new sample.

At 32 B, five SF9 Clients or two SF10 Clients fit alongside peers at SF7.
Keep the full-roster admission check and verify the tighter margins on
real boards before extending the active schedule.

## ADR-038 — Separate loss evidence from SNR margin

Keep Legacy as the default. The Gateway can select EWMA or local-trend
Kalman at build time. Both use valid Request SNR on a common scale and
accepted DATA SNR as a fallback. Preserve the estimate across SF changes.
Reset it on a new session or idle state expiry. Keep the validated
Request, Grant, DATA, ACK, airtime admission and rollback paths.

A same-SF retry rescue contributes less evidence than complete loss.
Four consecutive complete losses can request a higher SF even with
healthy margin. Defer a common-mode filter until measurements can
distinguish burst interference from simultaneous fades. Treat the
thresholds and the simulator channel as hypotheses for field comparison.

## ADR-039 — Qualify complete DATA loss and bound trial lifetime

2026-11-23. Supersedes the strong-margin override in ADR-038. A valid
Request establishes uplink control reception but cannot confirm Grant
delivery or DATA TX. In every rule, count a complete miss toward an
increase only with a finite Request margin below the upshift threshold.
A same-SF retry rescue remains a separate observation. Legacy stays
the default, and every increase must fit the full roster.

Track a lower-SF trial by frame ID regardless of the success-counter cap
or availability of usable reports. Allow receipt through the deadline
frame. Roll back a degraded trial sooner and release an inactive Client's
reservation through the existing lease rule.

Use parameter revision 2. Check score reachability, positive hysteresis,
effective threshold order and estimator inputs. Keep the current
numerical tuning pending field calibration. Use a fixed independent
decode curve when testing model sensitivity to a policy threshold,
and start each blockage trial at the same SF with fresh state.
Wire v5, PHY and NVS schema stay compatible.

## ADR-040 — Search for a usable DATA SF within the roster budget

2026-11-24. Keep the margin rule for normal increases. After
three consecutive complete misses across eligible reports at the
assigned SF, any rule can try higher SFs. A complete miss at an
admitted candidate advances one step. Require an ACK receipt for
the candidate. On budget denial, a miss at the ceiling, or expiry, release
the extra reservation and wait six frame IDs before another search.
Use the same six-frame receipt deadline already used for downshift trials.

After same-session inactivity, try the last accepted higher DATA SF
if it lacked an ACK receipt and the cooldown has elapsed. A new session
still clears historical candidates. Never grant outside the calculated
full-roster budget. Keep control at SF9 because SF10 control would consume
the space for even one DATA SF9 slot in the eight-Client 15 s profile.
Use parameter revision 3 and keep the RF thresholds provisional.

## ADR-041 — Track primary receive evidence per Client

2026-11-24. Keep end-to-end timing status for capture analysis. Record a
primary miss separately when RX at the assigned SF was observed and no
DATA arrived. A local radio failure during that slot invalidates its
observation. A fault in another slot or in later feedback does not
invalidate it. A partial observation can guide a bounded recovery trial.
It does not qualify for the ordinary margin decision or a stability lock.

Use the existing window length and miss threshold for the recovery
history. An eligible accepted report adds a zero to that window.
This allows intermittent degradation to open a trial without a special
per-Client override. Keep grants within the full-roster reservation and
require the existing matching ACK receipt to confirm a trial. Label the
policy as parameter revision 4.

## ADR-042 — Give every DATA upshift a temporary reservation

2026-11-24. Open the same bounded SF trial after a qualified normal
upshift or the primary miss window. Advance one SF after an observed
miss at the admitted candidate. When denied, expired, or still missing
at the ceiling, return to the pre-trial SF and release the extra airtime.
Reuse the existing full-roster fit check, frame deadline, and cooldown.

Confirm a trial while validating the Request, using the last accepted
DATA frame and candidate SF in the same Client session. The receipt
must refer to a delivery from the trial. An unrelated later timing
fault cannot reverse that confirmation. Record as policy revision 5.
Use RSSI for field diagnosis and keep the existing SNR and delivery
criteria without adding a fixed RSSI trigger.

## ADR-043 — Rotate the registry through feasible groups

Status: Implemented in the opt-in wire-v6 research profile.

Keep the 8-bit bitmap and eight-entry active group. The Gateway advances a
cursor through at most 128 deterministic IDs, taking the longest prefix
that fits full payload ceilings and planned DATA SF reservations. If the
next ID cannot fit the current group, it starts the next one. The
registry cursor and wire frame advance on an attempted Beacon even if its
TX fails. Fixed profiles with a stable group size get one opportunity per
sweep under normal radio service. Missed Beacons and DATA can delay delivery.

Index Gateway ADR state by registered ID and count timeouts in each
Client's service opportunities. Keep wire receipt identities on the
Gateway frame counter. Use the first active Client's opportunity for
retry priority so a fixed sweep length cannot repeat the same initial
retry mask on every visit. Retain wire v5 as the default test baseline.

Security is a separate release gate. Compare signed Gateway control
with per-Client tags using the same frame budget, and reserve a new wire
version once credential lifecycle, authenticated freshness and cryptographic
timing are verified. Wire v6 uses plaintext. See the
[security and capacity study](SCHEDULED_LINK.md#rotating-schedule).

## ADR-044 — Sign secure control and confirm freshness in the Grant

Select P-256 signatures for Gateway control and unique Client secrets
for HMAC Requests and AES-CCM DATA. Separate the HKDF labels and bind the
DATA key to a fresh Gateway epoch and full Client challenge. The signed
96-bit echo confirms a pending transaction before DATA. Cache ciphertext
for retries. Retain the 96 B inner codec and budget the 237 B envelope.

Use an offline credential generation and a separate secure role
namespace. A new handshake restores packet freshness after reboot.
Reprovision every active board after backup restoration to revoke
old trust material. Hardware rollback, timing and RF remain open.

In v7, stage the TX packet through RadioLib and use timed SetTx to avoid
the separate unbounded PA-ramp wait. Keep the existing SPI transaction
and Heltec RF switch configuration.

## ADR-045 — Budget signed control separately

The observed Gateway signing latency exceeded the symmetric launch window.
Use a 220 ms signed-control launch limit and reserve 240 ms of completion
slip for Beacon and Grant. Allow 340 ms for Client processing after their
actual completion. Retry timing uses nominal ACK completion, so reserve
580 ms to cover both slip and processing. Keep the 60 ms Request/DATA
launch limit. Revise the authenticated schedule field to 2 so mixed
calendars fail closed. Both roles use the new schedule with the existing
packet layout, PHY and NVS credentials.

## ADR-046 — Test one secure report through the standard serial console

Add a bounded `probe` command for bench use on a provisioned v7 Client.
It queues one fixed 32-byte test report through the ordinary application
buffer, respects backpressure, and takes part in the authenticated
exchange. Normal operation waits for application data. Report schedule
revision, queue state and automatic sample mode via `status` so the
operator can distinguish prior firmware, Beacon search and an empty queue.

## ADR-047 — Use the radio timestamp for feedback recovery

Keep authentication and application acceptance separate. Check the
packet's feedback window before verification and advance expired
rounds by the radio timestamp before applying a verified bitmap.
Unobserved feedback never authorizes a retry. Label the firmware
`0.2.0-alpha.2` and use the secure schedule revision and wire version
in the setup guide so operators can identify the running image.

## ADR-048 — Enforce deadlines at the radio boundary and keep RX recovery live

Pass the v7 slot's absolute launch deadline through `RadioTransport` to
the SX1262 adapter. Check it around staging and skip SET_TX when it has
expired. A skipped slot leaves the driver idle so the existing state
machine can listen or await a later retry. Keep the existing PHY, v7
schedule revision 2, wire layout and NVS records.

Distinguish radio completion from loop service. After the software TX
timeout, promote a completion only when its captured IRQ falls within the
current TX window and the chip confirms TX_DONE without a timeout flag.
For v1, use HELLO and ACK completion to measure the existing one-second
ACK window when the hardware latch supplies timestamps. A DIO1-level
fallback keeps the existing v1 loop-time policy. Continue one RX-start
retry per existing backoff interval after transient failures.

## ADR-049 — Separate firmware updates from initial secure provisioning

Use the usual PlatformIO upload for a provisioned, unprotected v7 board
on the standard layout. Create NVS images in one offline run for fresh
boards. Preserve the CSV option for approved manual workflows. The host
installer compares the on-device table and app0 with the secure build,
rejects protected chips and occupied NVS, and verifies the written bytes
before prompting for a reset. It needs an explicit port and `--apply`.
This changes host tooling only. Wire v7, schedule 2 and schema 1 remain
the same. LoRa encryption does not protect credentials in NVS at rest.

## ADR-050 — Start secure test traffic without serial input

The standard secure build runs the existing bounded 32-byte sample
producer on a provisioned Client. It still uses a verified Beacon,
authenticated slot assignment and the same 15-second scheduler. Keep
the manual console command and provide `ADAPTIVE_LORA_SECURE_APP_ONLY=1`
for firmware driven by application submissions. The secure Client screen
shows control synchronization separately from the age of its last verified
exchange. Keep the two-superframe age threshold and label group wait.
There is no wire, PHY or credential change.

## ADR-051 — Keep agent working rules in docs/agents

Keep AGENTS.md as the short contract that every agent loads. Move the
detailed working rules to `docs/agents/`: firmware rules, verification
and records, writing and claims, orchestration, open work and the
integration prompt. CLAUDE.md imports AGENTS.md so Codex and Claude read
one contract. The archived M0–M2 start prompt moves to
`docs/agents/archive/` with its original body unchanged. The protocol
pages describe the payload API as plain integration notes and link to
the prompt.

When several agents share an iteration, one lead agent assigns the
iteration, ERR and ADR numbers and alone edits the shared records. A PR
that changes AGENTS.md or `docs/agents/` stays open for the owner's
review. A documentation-only change runs at least the consistency
checker and its tests. The checker now covers links and build names in
the agent pages and the CLAUDE.md import. There is no firmware, wire,
PHY or NVS change.

## ADR-052 — Stay silent for one superframe when a Gateway session starts

A new Gateway session listens for $\tau_{\mathrm{frame}}+\delta$ before its
first Beacon, at startup and after frame-counter renewal. Clients follow
the previous calendar until it ends and treat a new-session Beacon as stale
for the same interval, so this is the shortest wait that keeps a restart
free of collisions and makes the first new Beacon usable. The display may
work during the wait. Release `0.2.0-alpha.5` carries the change. Wire
versions, PHY, credentials and NVS are unchanged, so alpha.4 and alpha.5
boards interoperate, and an alpha.4 Gateway keeps its immediate Beacon.
Algorithm 1, both protocol pages and both setup guides state the rule.

## ADR-053 — Store the plaintext role under the project namespace

The plaintext role record moves to the NVS namespace `alora_cfg`,
alongside the secure records in `alora_v7cfg` and `alora_sec`. The key
`device`, schema 1 and the 24-byte blob are unchanged. The firmware does
not read the earlier namespace, so a board configured by an image before
`0.2.0-alpha.6` enters provisioning with the radio off until its role is
set again. This replaces the namespace clause of ADR-011. Completed logs
and the Git history keep the earlier bytes, since records are not
rewritten.

## ADR-054 — Reproducible images and a build-time rotation check

Firmware environments run `tools/reproducible_build.py` before the build.
It sets `SOURCE_DATE_EPOCH` to the HEAD commit time unless the variable is
already set, so two clean builds of one commit with one toolchain give the
same image. Without Git the build keeps its compile time. Rotating builds
assert that one Client at the largest payload and highest DATA SF fits a
frame, which rules out a rotation that stops on one registry position. A
closed form of the single-Client reservation serves the assertion, and
native tests compare it with `reservationUs()`. Every source, test and
tool file carries an SPDX line, and the checker enforces it.

## ADR-055 — Role-neutral agent handbook with a checked state ledger

Every agent follows one reading order before it plans or edits:
AGENTS.md, the agent guide, a project context page, a state ledger, a
repository map, its role card, the task pages, the latest records and the
source. Roles belong to the session, not to the tool. Codex or Claude can
work solo, supervise or work one lane, with the same cards, task brief,
handoff, audit report and session handover templates, and tool notes in
`docs/agents/adapters/`. The supervisor assigns numbers, audits every
worker branch before it merges and writes the shared records. Roles and
agents swap at an iteration boundary, or mid-iteration through a pushed
branch, an "In flight" row in STATE and a written handover.

`docs/agents/STATE.md` holds the release, the default build, the last
iteration, ERR and ADR numbers and the next free ones. The consistency
checker compares it with `VERSION`, `platformio.ini` and the records, and
fails when a page in `docs/agents/` is missing from the guide, when the
reading order changes shape, or when a link fragment in a current page
does not resolve. This extends ADR-051. Firmware, wire, PHY and NVS are
not part of this decision.

## ADR-056 — One firmware image: wire v7 with build options

From `0.3.0-alpha.1` the source tree builds one firmware image,
`heltec_wifi_lora_32_V3_secure`, for the Gateway and every Client. It
runs wire v7, schedule revision 2, with a registry of up to 128 Clients
and at most eight per 15 s frame. The wire v1 HELLO/ACK, v2 one-Client
TDMA, v3 fixed-SF7, v5 fixed-roster and v6 plaintext rotation images,
their role state machines, tests and host models left the tree. They
remain buildable from the tag `v0.2.0-alpha.7`, and their results stay
in the records. `PROTOCOL_VERSION` and the plaintext namespace
`alora_cfg` are retired. Variants that the research still needs are
compile-time options of the one image, each reported in serial status
and documented on the build options page: the ADR rule, a fixed-SF7
baseline, application-only Clients, the loop watchdog and the SF
experiments of ADR-058. RadioLib builds with `RADIOLIB_STATIC_ONLY=1`.
The PHY, the inner codec, the security envelope and the NVS schema are
unchanged. This retires the plaintext role namespace of ADR-053.

## ADR-057 — Dedicated `alora_nvs` partition for role and credentials

The role record (`alora_v7cfg`) and the credential record (`alora_sec`)
move from the default `nvs` partition to a dedicated 20 KiB NVS
partition, `alora_nvs` at 0x670000, in a project `partitions.csv`. The
Arduino core initializes and may format only the default partition at
startup (ERR-023), and the firmware opens `alora_nvs` without erasing
it. The two 3.2 MB application slots and the default `nvs` keep their
offsets, so a normal upload keeps credentials. The installer writes only
`alora_nvs`, overwrites data left there by the earlier layout, needs
`--replace` to overwrite existing NVS data, and with `--from-default-nvs`
copies the record of a board provisioned before `0.3.0` after checking
both namespaces. Runtime still never installs, repairs or generates
credentials. Encrypted NVS and Secure Boot remain separate decisions.

## ADR-058 — SF policy experiments are opt-in build options

The default SF policy stays as Algorithm 3 states, with the
delivery-window rule. Three changes are available as build options for
matched experiments: `ADAPTIVE_LORA_REQUEST_SF_START` starts a new or
idle session at the lowest DATA SF its first Request margin supports,
`ADAPTIVE_LORA_EARLY_DOWNSHIFT` tries a lower SF after three instead of
six first-attempt deliveries, and `ADAPTIVE_LORA_SF10_RETRY` keeps an
SF10 trial through one loss while the Request margin supports SF10. The
policy parameters gain an explicit cooldown, still six opportunities,
and a maximum-SF loss count, and `params_version` becomes 6. Over eight
seeds of the 128-Client rotation model the SF10 retry raised the mean
worst delivery gap of every rule and slightly lowered the delivery-window
95th percentile, so no option became the default. A default changes only after matched field
runs support it. The Gateway reports the active options as
`adr_options` in `SCHEDULE_CONFIG`.

## ADR-059 — Start each session close to the SF it needs

Under rotation each review of a Client is one sweep of 45–60 frames, so
the climb from SF7 after a Gateway start took up to 336 frames in the
stationary soak (ERR-095). Three rules now shorten the start of a
session. The request-margin start of ADR-058 becomes the default: a new
or idle session starts a trial at the lowest DATA SF whose Request margin
is at least zero. A trial whose Grant the current group's budget limits
keeps its desired SF without a rollback or cooldown until its deadline,
because the next group is sized for that SF. Until the session delivers
once, one usable miss starts the climb when the Request margin is below
the downshift margin or absent; a strong margin still needs two misses.
In seeds 41–44 of the stationary 128-Client soak every Client delivered
within 232 frames. In the 24-hour rotation model with moving Clients and
blockage the request-margin start cost 1.3–4.2% of the deliveries, so
`ADAPTIVE_LORA_REQUEST_SF_START=0` remains for moving deployments.
Algorithm 3 shows the three rules. The early downshift and SF10 retry
stay opt-in. This supersedes the default stated in ADR-058.

## ADR-060 — Session start without the uncalibrated SNR offset

The default policy keeps three session-start rules and drops the
request-margin start of ADR-059 from the default. A trial whose Grant the
current group's budget limits keeps its desired SF without rollback or
cooldown until its deadline. Until the session delivers once, a usable
miss with a Request margin below the downshift margin, or no margin,
starts the climb after `freshMisses` misses (one). In such a session an
SF10 loss that the Request margin does not confirm keeps the trial until
its deadline, because no lower SF has delivered. None of the three uses
the Request-to-DATA SNR offset to pick an SF. The request-margin start
does: it cost 2.4–3.8% of the deliveries in the 24-hour rotation model,
where a session that starts above its need stays there until the slower
downshift, so it returns to an opt-in option and applies only to a
session without an earlier delivery. In the stationary 128-Client soak
every Client delivered within 321 frames, and the 24-hour model changed
by −0.6% to +0.0%. This supersedes ADR-059.

## ADR-061 — The loop watchdog starts at the end of setup

The firmware adds the loop task to the task watchdog after setup, on every
path. Setup runs only bounded steps, but RadioLib's detection of a radio
that does not answer takes longer than the 5 s timeout. A watchdog that
ran during setup would reset such a board on every boot and hide the
failed start and the console (ERR-098). The watchdog still covers every
loop pass, including the TX launch wait of ERR-021. The build option, its
default, the timeout and the `loop_watchdog` status token are unchanged.
This refines the watchdog of ADR-056.

## ADR-062 — Assurance page and the `Preferences` adapter in native tests

`docs/en/ASSURANCE.md` holds the requirement traceability, the readiness
of each area, a qualitative failure-mode table and the technical debt
register. It rolls the claim labels of the writing guide up into five
evidence classes: HOST VERIFIED, SIMULATED, HARDWARE VERIFIED, FIELD
VERIFIED and NOT VERIFIED. Like the records it is English only, and the
checker checks its links. The native environment now also builds the
Arduino `Preferences` adapter, against a host stand-in that refuses a
firmware build, so the partition label of ERR-023 is tested at the
adapter instead of only by construction. The firmware sources are
unchanged by this.

## ADR-063 — Provisioned RF, payload and workload settings in role record schema 2

The channel frequency, TX power, payload ceiling and Client workload move
from compile-time constants and a build option into the role record,
schema 2 (32 B). `include/board_profile.h` holds every board fact and
bounds the RF values: 902–928 MHz with half a channel inside each edge,
and −9 to 22 dBm. The modulation, the slot calendar, the crypto
allowances, the frame and buffer sizes and the ADR parameters stay
compile-time invariants, because airtime, memory bounds and the wire
agreement depend on them. The firmware still reads schema 1 with the
documented defaults and never rewrites it at boot. A save writes schema 2
and verifies the readback byte for byte. A newer schema or any value out
of range keeps the radio off. The Gateway announces its ceiling in the
signed Beacon as before, so wire v7 is unchanged, and every ceiling up to
64 B is shown schedulable for the full registry. `ADAPTIVE_LORA_SECURE_APP_ONLY`
now only selects the default workload. The provisioning tool writes the
records from a deployment profile without a default frequency or power,
and the consistency checker ties its limits to the headers. The NVS keys,
namespaces and partition of ADR-053 and ADR-057 are unchanged. This
refines ADR-056.

## ADR-064 — Module layers checked by the include graph

The firmware modules form the layers config, protocol, settings, radio,
diagnostics, app and entry. Includes point down only, the module graph
has no cycle, SDK and board headers stay in the adapters and the
composition root, and the SF policy includes only its parameters.
`tools/test_architecture.py` checks these rules in every Python test run.
The payload result types move to the protocol layer and
`include/payload_config.h` is removed (ERR-100). Existing seams stay:
`ConfigStorage`, `RadioHardware`, `RadioTransport` and `PayloadPort`.

## ADR-065 — A regional RF profile gates every transmission

Role record schema 3 names a regional RF profile from the versioned table
in `include/regional_profiles.h`, its revision, the antenna gain, the
feeder loss and a declared band filter. The firmware checks the band and
the board's RF variant, hopping and carrier-sense duties it cannot meet,
the evidence of every limit, the channel edges and width, the Gateway
band filter, the conducted power and the EIRP of each role with a 1.0 dB
provisional allowance, and the dwell and duty limits. A record without a
profile, with an unknown or outdated revision, or with any failed check
keeps the radio off and reports the reason. A profile with an unverified
limit never permits transmission. Schema 1 and 2 records still load for
the console. No profile is a global default; Indonesian LPWAN rules
motivated the system. Every limit carries its official source in
`tools/regional_profiles.py` and the RF profiles page, and the checker
compares the two tables. The checks apply the listed limits; they do not
establish regulatory compliance. This refines ADR-063.

## ADR-066 — One airtime accountant before SET_TX, a full charge at boot and a feasibility check

`include/lora_airtime.h` computes LoRa time on air for the SX1262
parameter space and replaces the closed form without changing a calendar
value. `RadioDriver::transmit` asks one `AirtimeAccountant` before SET_TX,
so every Beacon, Request, Grant, DATA, bitmap, retry, recovery and console
probe is charged; a refused transmission does not touch the radio. The
accountant keeps sliding windows that can only overcount, refunds expired
launches and charges measured overrun and TX timeouts. A reset loses the
history and no clock survives a power cycle, so the accountant charges
the full limit at boot: under a 1 h duty cycle a board waits 3656.25 s
after any reset. The Gateway reserves a whole frame before its Beacon and
a Client a whole exchange before its Request. At start the Gateway
refuses a network whose frames exceed the profile's rules, and the
capacity model rejects infeasible deployments. Actual transmit time,
reserved transmit time and calendar time are reported separately.

## ADR-067 — Delivery stages, a bounded application queue and record-level idempotency

The firmware reports four delivery stages separately: radio reception,
authenticated acceptance, application acceptance and durable
persistence. A Gateway `PayloadPort::Sink` returns `REFUSED`, `ACCEPTED`,
`PERSISTED` or `DUPLICATE`; the ACK bit, and so a Client's `ACCEPTED`,
means application acceptance, never storage, because wire v7 carries no
durability field. The boolean receiver keeps its meaning. `PayloadQueue`
adds latest-value, ordered and store-and-forward policies with a depth of
1 to 8, explicit queue-full results and overflow counters, and a
`RecordStore` interface for persistence that the application provides.
`RecordFilter` suppresses duplicate records per Client stream on the
Gateway within a 32-sequence window. The link still holds one sample per
Client and never resends on its own. Application formats and fieldbus,
MQTT, HTTP or database code stay out of the core.

## ADR-068 — Operational recovery: restart guard and radio supervisor

Operational recovery stays apart from the experimental SF policy.
`RestartGuard` keeps a two-copy reset history in a new namespace,
`alora_rst`, in the default `nvs` partition, never in `alora_nvs`:
losing it only removes the backoff. From the third abnormal reset in a
row the radio waits 30 s, doubling to 15 min, while the console stays
usable; a power-on reset never holds; a normal boot writes nothing.
`RadioSupervisor` restarts a faulty radio a bounded number of times with
the loop watchdog paused during RadioLib detection (ERR-098), then
reports `RADIO_DEGRADED` and probes once per 300 s. A radio restart keeps
the airtime accountant, so it neither reopens nor recharges a budget.
`HEALTH`, `DELIVERY` and `QUEUE` lines report the state. The network has
one Gateway and no redundancy or high availability.

## ADR-069 — Beacon lattice and Beacon freshness (schedule revision 3)

Frame N of a Gateway session belongs to the lattice point
first + (N − 1) × 15 s, and the frame ID advances at every lattice point,
also when the airtime budget defers the frame or no group fits. The
Gateway signs the Beacon 220 ms ahead and starts it within 60 ms of its
lattice point. A Client accepts a Beacon of its current or confirmed
session only if it starts within 80 ms plus 100 ppm of the gap of the
lattice point predicted from the last accepted Beacon of that session, and
checks this before the signature, so a missed Beacon replayed later moves
its calendar by at most that bound (ERR-103). An anchor expires after an
hour without an accepted Beacon, so a clock error above the assumed 100 ppm
cannot lock a Client out for longer. Requests to a session that no Grant
has confirmed back off from 1 to 16 periods, which limits what replayed
Beacons of older sessions can spend (ERR-105). An airtime-deferred frame
now waits for the next lattice point instead of 1 s. Wire v7 bytes are
unchanged; schedule revision 3 keeps revision 2 boards out of the network.
The drift bound is NOT MEASURED.

## ADR-070 — Requests at the DATA SF and SF10 Request slots for silent positions

A Client whose DATA SF is SF10 sends its Request at SF10, so its Request
has the margin of its DATA (ERR-102). The Beacon marks such a roster
position in bit 7 of its byte limit, the Gateway listens to that Request
slot at SF10, and every calendar term uses each position's Request
airtime. A registered position without a valid Request in two of its
turns also gets an SF10 Request slot, held for eight turns once a Request
arrives there, so a Client that only SF10 reaches can join while the
unchanged SF policy climbs. The frame period is fixed, so these slots cost
calendar time that the selector reserves; a Client reserves its airtime
with an SF10 Request, so under `ID_920_923` one Client is served every
450 s instead of 400 s at 32 B. The Beacon, Grant and bitmaps stay at SF9.
SF10 control and a DATA cap at SF9 were rejected: the first raises the
Gateway's control airtime per frame by 81 % and the second removes the
SF10 fade margin.

## ADR-071 — Ordered Gateway sessions and a saved Client session floor

Each Gateway session takes the next number from `alora_ses/gateway` in
`alora_nvs`. The Gateway saves it with readback before its first Beacon
and sends it as its boot ID. A Client saves the highest Gateway session it
confirmed through a Grant in `alora_ses/floor`, and refuses any Beacon with
a lower number before the signature check, also after either side resets
(ERR-105). A failed or unreadable save, or an exhausted counter, gives the
Gateway no session and keeps its radio silent; a Client whose save fails
keeps the floor in RAM and logs `floor_write_failed`. Older boards have no
`alora_ses`, which reads as 0, so no migration step is needed. Installing
with `--replace` clears it, so a Gateway of a live generation is
reinstalled with `--gateway-session-floor`, the highest `session_floor`
its Clients report. Writes happen once per Gateway session and once per
newer session on a Client. A Client that has never confirmed a session
still answers a replayed Beacon of any session, with the backoff of
ADR-069.

## ADR-072 — Credential generation manifests and installer lineage checks

`secure_provision.py` writes `generation.json` next to the images: the
public name of the generation (the first 8 bytes of SHA-256 over its
16 B value), its sequence and ancestors, the revoked and live Client IDs,
the Gateway session floor and the SHA-256 of every image. It holds no key
material. `--previous` chains a new generation to the last one and keeps
its revocations; only `--reinstate` lifts one. The installer checks the
image against its manifest, reads the credential record already on the
board, and refuses a generation that does not descend from it and a
Gateway image that registers a revoked position again, unless the
operator passes `--allow-unrelated` or `--allow-reinstate`.
`--legacy-image` installs an image made before manifests. The firmware
reports the first 4 bytes of the generation name as `generation` in
`SECURE_PROFILE`. The checks cover the installer path; a raw flash write
can still restore an older generation while Secure Boot and flash
encryption are off.

## ADR-073 — Security baseline without irreversible hardware features

The firmware checks the startup entropy before it seeds CTR-DRBG: a block
that repeats one byte more than eight times in a row, or fills more than
half its length with one value, keeps the radio off. Known-answer tests
cover RFC 6979 P-256 ECDSA, RFC 4231 HMAC-SHA-256, RFC 3610 CCM and RFC 5869
HKDF, and a seeded fuzz suite, `test_fuzz`, covers every parser of radio,
console and flash input. The build platform is pinned to the pioarduino
release URL that the recorded builds used (ERR-107). Secure Boot, flash
encryption, NVS encryption, anti-rollback, JTAG disable and secure
download mode stay off: each burns eFuses irreversibly and needs the
owner's decision and a trial on a sacrificial board (H12).
Decommissioning erases the whole flash, including the core dump partition
(ERR-108). The threat model, the security policy and the secure
deployment checklist record what remains; the project claims no IEC 62443
conformity.

## ADR-074 — No irreversible hardware security during research

The owner decided on 2026-12-10 that no board of this project receives an
eFuse write during research and development: no Secure Boot, flash or NVS
encryption with eFuse keys, application anti-rollback, JTAG disable or
secure download mode, also not on a spare board. Each of them burns
eFuses irreversibly and can lock a board out of USB reprovisioning, at
the cost of the board. Agents do not script, run or propose these steps.
H12 and H18 stay deferred until the owner raises a field pilot. Physical
access to a board therefore still exposes its keys and core dumps (RR1,
RR2, ERR-108); enclosures without USB access and the whole-flash erase at
decommissioning remain the controls. The software baseline of ADR-073 is
unchanged.

## ADR-075 — Group selection rules and schedule revision 4

The Gateway chooses each frame's group through one interface,
`nextGroup()`, with two rules. `ROTATION`, the factory rule, visits the
registry in order. `FRESHNESS`, selected by `ADAPTIVE_LORA_SCHEDULER=1`,
ranks registry positions by the expected reduction of information age,
learned from which polls brought a valid Request and which Requests ended
in accepted DATA, with the inversion gap clamped at the rotation sweep
(ERR-110), and packs them under the exact frame reservation. Dividing the
index by each position's calendar cost was tested and rejected: on two
independent sets of ten seeds it raised the mean and the worst Client's
age in most scenarios. A position not polled for twice the sweep
joins first, so every position is polled again within `2 × sweep + N − 1`
sent frames, counting a frame once its Beacon completed on air. Both
rules pass `reservationUs()`, the Request SF of
ADR-070, the payload ceiling and the Gateway's airtime admission
unchanged. Schedule revision 4 lets a Beacon name any registered Clients
in increasing ID order; a Client refuses another order or an unregistered
ID. Revision 3 Clients refuse a non-contiguous group, so every board of a
network needs this release. The Gateway keeps 32 bytes of history per
position, 4,096 bytes for 128, and clears it with a new session. A
`LATEST_VALUE` queue now replaces the link's sample until a Request
commits it (ERR-109). The rotation stays the default and the baseline:
the freshness gains are host results with a modeled channel and are NOT
MEASURED on air.
[Freshness scheduling](../research/FRESHNESS_SCHEDULING.md)

## ADR-076 — Experiment framework and evaluation protocol

Policy comparisons are run through one preregistered framework
([contract](../research/experiments/CONTRACT.md),
[guide](../research/EXPERIMENTS.md)). Every result carries one evidence
class: `ANALYTICAL`, `MODEL`, `HOST_SM`, `HIL`, `BENCH` or `FIELD`; only
the first three have results so far. The MODEL engine
(`tools/experiments/engine/`) calls the production SF rules, selectors,
calendar, retry masks and airtime accountant, and models the channel,
the sources and the faults with common random numbers per seed. Each
plan names its reference policy, primary metric, metric families and
stopping rule before it runs, and an output directory accepts only the
plan that created it. Seeds 1–999 calibrate, 1000–1999 evaluate and
2000–2999 validate; calibration results never enter evaluation tables.
Replications grow in batches of ten until the paired 95 % half-width of
the primary metric is at most 5 % of the reference mean, or 60 seeds.
Comparisons report t and bootstrap intervals, d_z, Hodges–Lehmann,
Wilcoxon and Holm-adjusted p-values, and every regression is listed. A
network that the firmware refuses at start (`scheduleFeasibility`) is
flagged `feasible=0` and not compared. Baselines are labeled
`production` or `adapted`; `ALOHA` is an adapted contention baseline,
and `EDF_DEADLINE` and `MAX_NORM_AGE` use the provisioned deadlines and
periods, which the Gateway could know. No published number is compared.
`HOST_SM` scenarios run the production state machines in
`test/test_experiments`; bench procedures stay NOT MEASURED until boards
run them.

## ADR-077 — Continuous integration and release gates

GitHub Actions enforces the verification on every pull request and push to
`main` ([CI](CI.md)): the Python suites with no unexpected skip, the
document and record checks, the native suites with and without the SF
options, the native suites under AddressSanitizer and
UndefinedBehaviorSanitizer (`ADAPTIVE_LORA_SANITIZE=1`, an environment
switch of the native build, not a firmware option), libFuzzer targets for
the frame codec, role record and console, six firmware option builds with
`-Wall -Wextra -Werror` on project sources and a RAM, flash and image
budget, cppcheck, shellcheck, actionlint, gitleaks and an OSV query of the
locked packages. A nightly run takes the slow suites: the sanitized and
long 128-Client soaks, HOST_SM experiments, long fuzzing, a calibration
plan and a reproducible rebuild. A version tag builds reproducibly and
publishes a prerelease with the images, a release manifest, a CycloneDX
SBOM, checksums, deployment notes and a build provenance attestation.
Every action is pinned to a commit SHA, every Python package to a hash,
and every downloaded tool and the native Mbed TLS archive to a SHA-256;
CI uses PlatformIO Core 6.2.0 (ERR-114). Firmware builds map the
PlatformIO core and project directories to fixed names, so an image does
not depend on the machine that built it (ERR-116). A failing gate is
fixed, never skipped. No workflow touches hardware, so hardware acceptance stays with
the bench records. Required status checks, branch protection and the
dependency graph are repository settings: the owner enables them, not an
agent. The local verification matrix stays the record of each iteration.

## ADR-078 — SF10 trial after a Request heard only in a boosted slot

When a Request reaches the Gateway only in the SF10 Request slot of a
silent position (ADR-070) and the Client's session has not delivered, the
SF policy starts an SF10 DATA trial at once instead of climbing from SF7
one SF per missed turn; a climb under way goes to SF10 with a new
deadline (`startAdrFromBoostedRequest`). The Client's SF9 Requests did not
arrive in two turns and DATA is longer than a Request, so SF7 to SF9 DATA
would very likely fail too. With 128 Clients a turn comes about every
50 frames, and the climb made SF10-floor Clients miss the 400-frame
first-delivery bound (ERR-117). A session that has delivered keeps the
ordinary recovery, so the downshift-after-outage behavior that ADR-070
protected is unchanged, and the trial stays temporary until a receipt
confirms it. The cost is SF10 airtime for a Client whose SF9 Requests
were lost for another reason, until the usual downshift.

## ADR-079 — Unconfirmed Beacon anchors give way to earlier live frames

A Client's lattice anchor (ADR-069) that no Grant has confirmed may come
from a stale copy of an older Beacon, for example the first Beacon after a
reset, when the Client keeps its session floor (ADR-071) but not its
anchor. A Beacon never starts before its lattice point; only a delay moves
a copy later. A newer frame of the same session that starts before the
point such an anchor predicts, by more than the lattice tolerance,
therefore replaces the anchor. A Beacon that replaced an anchor, and the
first Beacon of the floor's own session after a reset, only anchor the
Client: it sends no Request in that frame and joins when the next Beacon
lands on the lattice, one period later. A confirmed anchor stays strict
(ERR-103), a delayed copy still fails the lattice, a new session above the
floor keeps the backoff of RR3, and the wire is unchanged (ERR-119).

## ADR-080 — Gateway duty pricing stays an opt-in experiment

Under a binding Gateway duty budget the freshness rule had a higher mean
normalized age than the rotation, because a productive frame costs the
Gateway a Grant and four signed bitmaps (H21). The build option
`ADAPTIVE_LORA_GATEWAY_DUTY_PRICING` adds two policies to the freshness
rule (`ADAPTIVE_LORA_SCHEDULER=1`): `1` divides the squared-age gain of
each roster prefix by its expected Gateway control airtime, `2` uses a
linear age gain. Pricing acts only when the duty limit can bind at a full
roster and the remaining headroom cannot cover that worst case. The
forced revisit, the frame reservation, the wire and the calendar are
unchanged. Two preregistered MODEL plans (iteration 064) tested
promotion. Policy `1` lowered normalized age against the freshness rule
at 10 % and 1 % duty (−0.116 and −0.288) but not against the rotation at
10 % (+0.031, interval includes zero); policy `2` raised it at 10 %.
Neither met its promotion criterion, so the default stays `0` and the
factory scheduler stays the rotation. A promotion needs a new
preregistered plan and HOST_SM evidence.

## ADR-081 — A boosted Request with an SF9 margin keeps the session's SF

ADR-070 opens an SF10 Request slot for a position without a valid Request
in two turns, also when its Client only had no sample, and ADR-078 then
starts an SF10 DATA trial for a session without a delivery. A Client that
reports rarely therefore began each session at SF10 and, delivering
rarely, needed many turns to step down; the HOST_SM rotation baseline lost
27 % of its DATA packets (ERR-121). SNR does not depend on the SF. A
boosted Request whose measured SNR is at least the SF9 floor plus the
down margin of the SF policy (−12.5 + 4 = −8.5 dB with the provisional
thresholds) would also have arrived in an SF9 slot, so its silent turns
were idle ones and the session keeps its SF. Below that margin, or
without an SNR, the ADR-078 trial starts unchanged. The rule uses only
existing parameters and the Request SNR the Gateway already measures;
the wire, calendar and NVS layout are unchanged. The threshold inherits
the provisional SNR table and is NOT MEASURED on air.

## ADR-082 — Suppress SDK core dumps with linker wrappers

The prebuilt Arduino-ESP32 SDK writes ELF core dumps with task stacks to
an unencrypted flash partition (ERR-108). The configuration cannot change
without rebuilding the SDK libraries, removing the partition changes the
flash map, and erasing at boot leaves a dump readable between a crash and
the next boot. The firmware therefore links `esp_core_dump_init` and
`esp_core_dump_write` to empty wrappers (`-Wl,--wrap`), the panic writer
in IRAM, and `src/app/no_core_dump.ld` fails the link if the SDK dump
storage code is linked. The partition table, NVS layout and wire are
unchanged, and no eFuse, Secure Boot or flash encryption is involved
(ADR-074). Crash diagnostics come from the reset reason and the serial
log. A board run that crashes on purpose is NOT VERIFIED.

## ADR-083 — Count position turns on completed Beacons

Advance the rotation cursor, per-position opportunities, Request hold
and ADR trial age when the advertised Beacon completes. This keeps
missed launches from spending a position's turn (ERR-124). Retain the
existing SF10 Request boost. The H20 exemption missed the long soak
first-delivery bound after passing its MODEL gate.

## ADR-084 — Apply reviewed profile limits and settle transmit charges

Advance FHSS and EU RF profile revisions to 2. The fixed-channel board
refuses FHSS and the 902–928 MHz board rejects the EU band. The Indonesian
and § 15.249 profiles retain revision 1. Check the rolling budget at
packet start. Reserve the pending packet outside the bucket ring and
settle it at completion. A pre-SET_TX expiry discards only that packet.
Boot retains the full-window charge. A timeout IRQ charges the hardware
deadline, and an unusable TX timestamp falls back to poll time for
accounting. [RF profiles](RF_PROFILES.md)

## ADR-085 — Attach a separate Gateway application record sink

An opt-in RecordSink supplies application records to a separate
interface. Diagnostic output carries metadata. A bounded enqueue can
acknowledge application acceptance and may refuse on backpressure. A
durable application store reports persistence only after commit. The
offline importer tracks 16-bit record order across wrap within each
captured stream.

## ADR-086 — Bind new credential generations to their network profile

AL08 and manifest format 2 bind frequency, TX power, payload ceiling
and regional profile ID. A mismatch disables the radio. AL07 remains
readable with a warning. Use a descendant generation to change bound
settings. The installer checks the matching role and manifest before
writing. Default-NVS migration only fills an unused destination or
recognizes a byte-identical prior copy. The wire, role schema, partition
layout and NVS keys stay as specified in ADR-057 and ADR-071.

## ADR-087 — Require main-commit evidence before release packaging

On a tag push require successful main push CI and successful main
Nightly for the exact tag commit. Inspect the jobs in the latest matching
runs. Dependency review is intentionally skipped on main pushes. A
manual Nightly can qualify the commit for packaging. Observed scheduled
execution has its own record. Keep the release workflow's own clean
builds, checksums and attestation and publish only a prerelease.

## ADR-088 — Hold the airtime charge after an uncertain TX start

A TX start error can occur after the SX1262 received SET_TX. If the
adapter cannot rule that out, keep a pending charge for the full 2 s
hardware timeout until 2 s after the error returned. An active access
rule refuses another TX while that charge could still be on air. Radio
reinitialization preserves the charge. A proven pre-SET_TX launch
expiry still refunds the packet. [Airtime accounting](RF_PROFILES.md#airtime-accounting)

## ADR-089 — Refund a packet after a failed pre-TX standby

RadioDriver returns the provisional charge if standby fails before
calling startTransmit. Earlier charges remain visible through recovery.
The conservative timeout for uncertain SET_TX remains in force.

## ADR-090 — Require all site RF inputs in direct provisioning

Require frequency, power, profile, antenna gain and feeder loss when
using direct CLI options. Use a complete deployment JSON as the other
entry point. Refuse duplicate keys in the profile and generation
manifest before generating or installing records.

## ADR-091 — Require session and RF evidence for offline acceptance

Take application acceptance from the session-tagged link sample. Treat a
Grant as unknown when the Gateway session or Client boot is ambiguous.
A callback outside a started Beacon segment is orphaned. For PHYSICAL
scoring compare effective RF settings, TX identities, AL08 generations
and instrument power inputs with the capture.

## ADR-092 — Score measured duty from the RF envelope

SET_TX and TX_DONE edges qualify for schedule timing checks. Physical
duty scoring requires common-clock RF envelope edges, including PA ramp
and the tail. Digital-only timing CSVs remain valid for schedule checks.
Their measured airtime result is NOT MEASURED. Keep ERR-139 open until
B10 establishes the RF bound. The driver and wire protocol are unchanged
in this iteration.

## ADR-093 — Use explicit deployment settings and cross-check physical evidence

Bound firmware deployment analysis before building the SF list. Preserve
hypothetical PHY and protocol model experiments. Require site RF inputs
in the Python API and validate site profiles without generating
credentials. Physically scored duty needs common acquisition markers
and RF envelope evidence. ERR-139 remains a deployment blocker.

## ADR-094 — Admit the maximum software TX charge before touching the radio

Use nominal packet airtime plus the existing TX watchdog as the maximum
software charge. Require that credit under every active access rule before
standby. The old successful-completion path already bounded extra charge
by the watchdog. Timeout, uncertain launch and failed completion now keep
the maximum instead of increasing the charge after admission. Reinit
keeps the debt. Proven pre-SET_TX failures refund the reservation.

Reduce the reservation after TX_DONE and successful standby to the
bounded call-to-standby interval. Preserve DIO1 timestamps for slot
decisions. Frame admission adds one watchdog interval to the nominal
frame budget. Per-packet admission can still defer later packets when
earlier charges exceed nominal time. The PHY, wire, credentials, NVS
and regulatory limits are unchanged. ERR-139 software accounting is
corrected. Physical RF duration and site authorization remain open.

## ADR-095 — Keep scheduled SET_TX dispatch outside RadioLib's BUSY wait

Keep ordinary BUSY waits during packet staging. Before a slotted SET_TX,
prepare the RF switch, check BUSY and recheck the deadline. Call RadioLib's
SPI write without its combined pre- and post-transfer GPIO wait for this
command. Retain SPI status parsing, terminal IRQ handling, the hardware
TX watchdog and the software timeout. A returned SPI error keeps the
conservative airtime reservation. Unscheduled calls retain the default
GPIO wait. ERR-146 measures the dispatch decision through the host seam.
Physical SPI and PA timing remain NOT MEASURED.

## ADR-096 — Advance the durable and RAM queue heads together

On acknowledgment, rejection by the current payload ceiling or policy
expiry, commit the durable removal before retiring the RAM copy. If
removal fails, hold the outcome and block the next offer. Retry the same
removal at most once per schedule period. Increment the final outcome
counter once when the head is retired.

The application RecordStore must leave its FIFO unchanged on false.
Integrations with uncertain writes must reconcile them before returning
to the queue. A restart before retirement can replay the same record
identity. Keep gateway acceptance separate from persistence.

## ADR-097 — Refuse ambiguous preflash replacement

Check the role record against its credential for all supported schemas.
Reject unrecognized nonempty target data and invalid live NVS entries.
Require explicit identity-change permission in addition to ordinary
replacement and lineage checks. For the same identity, the Gateway
counter cannot decrease. The Client floor cannot decrease under the
same generation or Gateway signing key. A verified descendant with a
different signing key may start a new Client session scope. Run the
same checks for dry-run and apply. Compare every byte after write.

## ADR-098 — Report a uniform rolling cadence with reusable headroom

Use one existing watchdog interval of reservation headroom in frame
feasibility and admission. Share the bucket width with the firmware
accountant and check the Python mirror constants. Round the time to
release a prior frame's last charge to the frame lattice. Keep nominal
load separate. This is a planning cadence under nominal charges; it
does not constrain the runtime calendar or imply a service SLA.
The opt-in duty-based selector considers only credit left after the
headroom. Keep the default rotation policy and wire unchanged.

## ADR-099 — Use the calendar's attainable roster for feasibility

Bound the Gateway frame cost by the shortest possible Request and DATA
slots at the configured payload ceiling and registry size. The fastest
production Rotation over at most one roster gives that ceiling for
both selectors. Keep the runtime reservation and per-packet headroom.
At 128 SF10 Clients and 1 % duty, eight hours is infeasible for the
current four-bitmap exchange. Leave H19 open and retain the historical
outcomes.

## ADR-100 — Offer FRESHNESS as an inherited build preset

Use `heltec_freshness` for the existing optional scheduler in VS Code
and CI. Inherit the secure environment and append only the scheduler
flag to the project source flags. Keep ROTATION as the default.
Both roles use the same preset in a run. Check the Gateway's
`scheduler` field when collecting physical evidence.

## ADR-101 — Reject ambiguous queue state before service

Validate both queue policy enums before accessing storage. On restore,
require unique (stream, sequence) pairs across the bounded FIFO. A
different stream may reuse a sequence. Leave an inconsistent store
untouched and require the caller to handle a failed `begin()`. No
record format or wire change.

## ADR-102 — Restore the complete durable FIFO or refuse service

2026-12-13. Accepted for iteration 080. Acknowledgments remove the
oldest durable record. A hidden suffix would put subsequent removals
out of sync with accepted samples. Read up to the existing eight-record
buffer, require the store to report its total length and reject a backlog
larger than the selected capacity. An operator can restore capacity and
drain the queue. Never discard pending records during initialization.

The research title in the project contract supersedes the earlier title.
Age of information and delivery gaps are distinct outcomes. The
[restart experiment](../research/DUTY_LIMITED_MODE.md#iteration-076-population-and-restart-validation)
shows why both belong in the summary.

## ADR-103 — Accept both durable backlog count conventions

Read one more entry than the configured queue can hold into fixed
startup scratch. Reject any count above capacity before using a record.
Adapters can return the copied prefix length or the FIFO's total length.
Both must copy the entire prefix that fits without mutating the FIFO.
This supersedes the count convention in ADR-102.

## ADR-104 — Route Client submissions through the attached queue

An application attaches an initialized queue before setup.
`submitPayload` uses that queue when present and propagates its result.
This lets a durable store confirm acceptance before the application
receives `QUEUED`. Stock images still use the single-sample port.

## ADR-105 — Keep delivery records in a dedicated flash partition

Add `alora_fifo` at `0x680000` with 256 KiB of previously unused flash.
Keep the original firmware, NVS and coredump ranges. One complete,
checksummed snapshot occupies one sector. Write the commit marker last
and keep the previous committed sector until the next state is confirmed.
Bind nonempty records to the network, node, Gateway and credential
generation. Stop on an unreadable commit. No per-sample NVS writes.

Enable managed record delivery by default. Authenticate configuration
version `0x0100` using the existing wire-v7 inner header field. Legacy
delivery retains zero, and peers with different values refuse each other.
A mode change drains pending records, persists the new setting after
radio standby and reboots. The Gateway's built-in filter is volatile.
For durable Gateway acknowledgment the application owns durable storage
and duplicate suppression across restarts.

## ADR-106 — Describe the selector by its poll evidence and hand over the managed delivery path

Use the research title Adaptive TDMA Group Selection from Poll Outcomes
in Airtime-Constrained Single-Radio LoRa. Keep FRESHNESS as the build and
evidence identifier. Show the default ranking equation, calendar checks
and delivery in the three LaTeX listings. Distinguish simulation and
host results from planned industrial evaluation.

The integration contract starts with the managed Client FIFO and requires
an explicit Gateway sink for durable ACKs. Use a stable application
measurement ID across resets and 16-bit transport sequence wrap. The
Gateway accepts only the three defined positive sink results. No wire or
storage format change. [Integration](SCHEDULED_LINK.md#integration)

## ADR-107 — Time-bounded OSV exceptions and weekly Python lock refresh

The OSV gate accepts a reviewed exception for one advisory ID, package
and exact locked version through the UTC review date. Every entry
requires a repository-specific reason and a review date within 30 days
of addition. The gate prints applied entries and fails on unexcepted
findings or expired, malformed or stale entries. ERR-162 records the
Pillow exception while an upstream fix is pending.

Regenerate both hash locks weekly and on manual dispatch from `main`.
Keep the direct Python pins in the `.in` files. Publish changed locks on
one automation branch and open or update one PR with the version changes
and OSV output. The workflow uses `GITHUB_TOKEN` to dispatch CI on the
branch. A reviewer removes a stale exception in the same PR and reviews
the current CI result before merging. [CI](CI.md#weekly-python-lock-refresh)

## ADR-108 — One notation and one drawing style for the documents

Each symbol has one meaning in the README, the protocol page, the
scheduler page and the algorithm listings. Lower-case Latin letters with
the index *i* are values of one Client, *T* is a time, *N* a count and δ
a guard. The [symbol table](SCHEDULED_LINK.md) lists them. The listings
use the same symbols as the text. Older records keep the notation they
were written with.

Write inline formulas as ``$`...`$`` and blocks as ` ```math `. Use
`\mathrm{}` for names, because GitHub refuses `\operatorname`. Use
`\lvert` and `\rvert` in tables. `tools/check_consistency.py` enforces
these rules on the current pages.

`tools/figures` draws the figures in the style of an IEEE paper: Times,
white background, thin lines, fixed colours and a caption in the file.
Sizes and times are read from the model or named with their source. A
Python test fails when a figure differs from its code.

## ADR-109 — Record the Gateway band filter declaration

On 26 December 2026 the owner decided that the `band_filter` declaration
no longer gates RF admission. Firmware, host provisioning and bench
scoring accept either value when all other checks pass. Schema 3 keeps
bit 0, `RF_PROFILE` reports it and `ID_920_923` stays at revision 1.
Channel, width, power and airtime checks keep their limits and order.
This replaces the refusal of a Gateway without the declaration.

The requirement itself is unchanged. Kepmen Kominfo 05/2024, Lampiran,
Bab II angka 7 requires a 920–923 MHz Gateway to have an integral or
separate filter with out-of-band rejection > 50 dB at 915 MHz and
925 MHz. The profile table and the site procedures state it. A site
without the filter does not meet that clause, and a paper that reports
such a site must not claim compliance with it.
[Regional profiles](RF_PROFILES.md)
