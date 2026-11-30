# AGENTS.md — Adaptive-LoRa engineering contract

## Project and current baseline

Adaptive-LoRa is an independent custom LoRa P2P research project, not LoRaWAN.
Research title: Reliability-aware TDMA Scheduling and Link Adaptation for
Single-Radio LoRa Industrial Energy Monitoring Networks. Energy monitoring is
an application domain, not a protocol dependency. Keep customer identities,
private systems and machine-specific paths out of publication content.

The bench pair is **Heltec WiFi LoRa 32 V3.4**, ESP32-S3/SX1262, with two
stock monopoles and a user-confirmed 902–928 MHz procurement variant. The
owner confirms V3.2 wiring and pin mapping and reports SMT and crystal
improvements. Use the V3.2 schematic and Arduino V3 variant as references.
Verify each board's physical SKU, antenna and peripheral behavior at the
bench. Do not assume PSRAM.
PlatformIO defaults to `heltec_wifi_lora_32_V3_adaptive` for the eight-Client
field test. `heltec_wifi_lora_32_V3_multiclient` is the earlier fixed-SF comparison.
Both use Arduino/C++17, `jgromes/RadioLib@7.8.1`, Firmware `0.2.0-alpha.4`
and NVS schema `1`. See the [wire version table](docs/en/PROGRESS.md#papers-and-comparison-runs).
VERSION records the firmware version. PROTOCOL_VERSION records the v1
HELLO/ACK wire version. The scheduled wire versions are defined in the
protocol headers and selected by platformio.ini. Resolved package versions
and test results belong in [PROGRESS.md](docs/en/PROGRESS.md).

The fixed-PHY M0–M2 HELLO/ACK firmware exists and has host/build evidence.
**M0–M2 physical acceptance is IN PROGRESS.** Confirm the physical SKU,
electrical behavior, flash/NVS, supply and timing at the bench. Iteration 020
adds the v3 research profile with up to eight clients, variable-length
application payloads, aggregate feedback and shared retry slots. The v2
single-client image remains available. The adaptive image uses wire version
5 with frame-scoped DATA SF7–SF10 grants and fixed SF9 control.
The opt-in `heltec_wifi_lora_32_V3_rotating` profile uses wire version 6
and schedules up to eight of 128 registered IDs per frame. Keep its
results distinct from the unauthenticated wire-v5 field baseline. A
deployment candidate uses the opt-in `heltec_wifi_lora_32_V3_secure`
wire-v7 image with authenticated control and encrypted DATA. Update both
roles to the same authenticated schedule revision. Keep its
credential provisioning, field results and readiness separate from the
plaintext comparison profiles.
Historical records retain their original hardware and results.

## Read before editing

Inspect the workspace, Git status and fetched remote refs before changing files.
Preserve user work. Read README.md and these canonical English documents:

- [Setup and field test](docs/en/BENCH_RUNBOOK.md) and
  [Protocol and equations](docs/en/SCHEDULED_LINK.md).
- [PROGRESS.md](docs/en/PROGRESS.md), [BUILD_MEMORY.md](docs/en/BUILD_MEMORY.md),
  [ERROR_LOG.md](docs/en/ERROR_LOG.md), [DECISIONS.md](docs/en/DECISIONS.md).

Read source and tests for the affected boundary. Use the
[pinned documentation snapshot](docs/en/PROGRESS.md#past-work) for
earlier hardware audits, comparison formats and test plans.
English is canonical; align the Chinese companion when a decision or operator
procedure changes. CODEX_START_PROMPT.md is an archived contract, not current
instructions. Do not update old logs or historical results to match this target.

## Hardware and operating constraints

Pins and PHY belong in include/board_pins.h and include/radio_config.h.
The V3 reference uses GPIO 8/9/10/11/12/13/14 for NSS/SCK/MOSI/MISO/RESET/BUSY/DIO1.
DIO2 controls the RF switch; DIO3 supplies the 1.8 V TCXO. Pass oscillator and
DC-DC selection explicitly. Verify GPIO17/18/21/36, Vext
polarity and SSD1306/0x3C before using it on the delivered boards. See the
[board reference](docs/en/SCHEDULED_LINK.md#board-reference) for pin details.

Retain 915.0 MHz provisional, BW125, v3 DATA SF7, adaptive control SF9, CR4/5,
preamble 8, explicit header, CRC, sync 0x12, 22 dBm requested TX power,
140 mA SX1262 PA OCP and 1 MHz SPI. The adaptive DATA range is SF7–SF10/BW125.
The matched comparison freezes Gateway DATA grants at SF7 on the same wire format.
SF11–SF12 remain scenarios in the host capacity tool.
Keep [Algorithm 1 (Gateway scheduling)](README.md#algorithm-1-gateway-scheduling),
[Algorithm 2 (Client delivery)](README.md#algorithm-2-client-delivery) and
the [SF recovery listing](docs/en/SCHEDULED_LINK.md#adaptation-and-recovery)
aligned with scheduling, authentication and ADR policy.
Treat a higher-SF reservation as temporary until a validated Request
confirms a delivery from the trial. Release the extra reservation on
rollback. Keep RSSI in the capture diagnostics without a fixed SF trigger.
Keep model decode thresholds independent of policy tuning, and calibrate
Request-to-DATA SNR offsets and loss weights from matched captures.
One radio time-shares control and data; it cannot receive multiple SFs at once.

Before power, identify the board, RF variant and antenna connector and connect a suitable
50-ohm antenna or load, including when the factory image is unknown. Use a
stable regulated 5 V supply with at least 500 mA input capability; measure
actual supply margin/current and check battery polarity. Do not parallel
regulators or back-power through GPIO. Moxon fabrication, matching and gain
are unmeasured. Radiated testing requires an authorized RF setup.

## Board roles and compatibility

Use one firmware image. A valid NVS role selects the gateway or client path;
missing/corrupt/incompatible config enters provisioning with application TX
disabled. Never infer role from identical hardware. Config edits are staged,
validated, saved with readback, then activated only after controlled reboot.
Gateway node ID equals gateway ID; client node ID differs. Network is
1–65535; node/gateway IDs are 1–65534. Defaults are network 1, gateway 1,
client 2. Keep the bounded serial commands and status semantics in the
[setup guide](docs/en/BENCH_RUNBOOK.md#flash-and-set-roles). Do not write
per-packet telemetry to NVS.

| Module | Responsibility |
|---|---|
| src/main.cpp | Thin Arduino setup/loop delegate; approximately 15–40 lines, no protocol/radio/state policy |
| Esp32Firmware | Own concrete storage/radio adapters before and beyond the coordinator lifetime |
| FirmwareRuntime | Load configuration, initialize radio, select role and dispatch bounded loop work |
| GatewayApp / ClientApp | Actual role state machines through RadioTransport |
| ScheduledLink | Opt-in v2 role state machines and one-client schedule through RadioTransport |
| MulticlientLink / PayloadPort | Exact-length grants, per-Client DATA SF, shared retries and bounded payload delivery |
| SecureLink / secure_crypto | Wire-v7 envelopes, session freshness, retransmission cache and Mbed TLS calls |
| RadioDriver | Sole radio state/deadline/error policy through RadioHardware |
| Sx1262Hardware | Owns SX1262, SPI and GPIO, and latches radio IRQ timestamps |
| NvsConfigStore | Load/save/verify policy through non-owning ConfigStorage |
| PreferencesConfigStorage | Sole Preferences/NVS adapter |
| DeviceConfig / FrameCodec / SequenceTracker | Pure validation, explicit serialization and bounded session history |
| OledStatusDisplay | SSD1306 diagnostics after radio service |
| ProvisioningConsole / SerialLogger | Bounded command parsing and queued diagnostics |

Test actual production modules through existing low-level seams; never copy
state machines into fakes. Keep protocol logic free of MCU/radio dependencies
where already pure and free of meter, fieldbus, backhaul, database and UI
coupling. The v3 payload API provides one volatile transmit buffer and a
synchronous receive callback. Complete clock, random and logging portability
and a general event API remain open.

Keep fixed buffers, explicit little-endian serialization, 28-byte header,
96-byte frame limit and nine-byte ACK payload. Preserve protocol v1 HELLO/ACK,
error classifications and NVS namespace/key/schema/blob compatibility.
The v7 inner codec retains the 96 B limit. Its security envelope can
reach 237 B. The secure role and credentials use separate NVS namespaces.
Never fall back to a plaintext role or log credential or payload bytes
from the secure profile. See the [v7 wire contract](docs/en/SCHEDULED_LINK.md#secure-wire-v7).
Keep routine v7 firmware uploads separate from first-time credential writes.
The standard v7 Client queues synthetic reports automatically, subject to
validated provisioning and the existing schedule. Application integrations
can build with `ADAPTIVE_LORA_SECURE_APP_ONLY=1`. Keep Beacon sync and the
age of the last exchange distinct on the display.
The host installer checks the chip, actual partition table and app0 before
writing only empty NVS. Keep the manual backup and migration path for NVS
that already holds data. See the [secure setup](docs/en/BENCH_RUNBOOK.md#test-the-secure-candidate).
ACK must match the outstanding client source/boot/sequence and deadline.
When an IRQ time is available, use HELLO completion to open the ACK window
and ACK completion to check it. A failed RX start retries at the existing
backoff until recovery or controlled shutdown.
The default reporting interval is 3 s and M2 ACK timeout is 1 s. Persisted
intervals remain active until changed. The v3 superframe targets 1 s and
admission derives a feasible period up to 10 s independently. The display
gateway adds 250 ms to its derived period when the radio reservation leaves
room under that cap. Scheduled retries reuse identity and payload in
assigned slots. The eight-session,
64-sequence volatile cache is bounded M2 behavior, not a 70-client or reboot
replay guarantee. Do not enlarge/change it without milestone justification.

Use monotonic, wrap-safe deadlines within the half-range of their timer type.
V3 display work uses the runtime's quiet-tail check. Protect peer retry
slots and the expected beacon window even after the local transaction ends.
Keep RX armed and poll between display chunks while searching for a beacon. See
[field test](docs/en/BENCH_RUNBOOK.md#check-the-pair-and-walk-the-route).
Keep application hot paths allocation-free and avoid Arduino String,
blocking delays, unbounded parsing and ISR SPI/logging/allocation. Check
return codes and lengths. For v7, carry the slot deadline through radio
preparation and check it before issuing SET_TX. Dependency calls may still
block. See ERR-021 for RadioLib BUSY handling and ERR-023 for pre-runtime
NVS formatting. A driver deadline
or unspecified watchdog does not prove bounded recovery. Do not patch
third-party libraries or add abstractions speculatively.

## Scope and next work

Use the [setup guide](docs/en/BENCH_RUNBOOK.md#flash-and-set-roles) for the adaptive field test.
The adaptive Client generates a 32 B ASCII sample, and the Gateway reserves
32 B per roster position. The wire format can carry up to 64 B of application data.
Keep electrical checks and backups in the [bench procedure](docs/en/BENCH_RUNBOOK.md).
Start RF testing with one Gateway and one Client, then expand through eight
Clients. Measure radio turnaround, IRQ latency and drift before closing
M3/M4. PHY switching requires a versioned agreement, recovery path and
measured retune budget.

Do not add Wi-Fi/backhaul, Modbus/RS485, databases/dashboards, LoRaWAN/SX1302,
OTA, multi-SF concurrent reception, battery features or unrelated
libraries. Keep one radio adapter until another has a concrete reviewed need.
Avoid factories, dependency-injection frameworks and unrelated refactoring.

## Verification and engineering records

Before reporting a coding iteration complete, run and check exit codes:

```sh
pio run -e heltec_wifi_lora_32_V3
pio run -e heltec_wifi_lora_32_V3_research
pio run -e heltec_wifi_lora_32_V3_multiclient
pio run -e heltec_wifi_lora_32_V3_adaptive
pio run -e heltec_wifi_lora_32_V3_rotating
pio run -e heltec_wifi_lora_32_V3_secure
pio test -e native
pio test -e native_multiclient
pio test -e native_adaptive
pio test -e native_rotating -v
pio test -e native_secure -v
python -m unittest discover -s tools -p test_capture_bench.py -v
python -m unittest discover -s tools -p test_tdma_feasibility.py -v
python -m unittest discover -s tools -p test_adr_shadow.py -v
python -m unittest discover -s tools -p test_model_multiclient.py -v
python -m unittest discover -s tools -p test_check_consistency.py -v
python -m unittest discover -s tools -p test_adr_sim.py -v
python -m unittest discover -s tools -p test_secure_provision.py -v
python tools/check_consistency.py
```

Use installed PlatformIO Python for host tools.
For `native_secure`, use the installed Mbed TLS 3.6.6 sources or set
`ADAPTIVE_LORA_MBEDTLS_DIR`. Provisioning tests also require Python
`cryptography` and `esp-idf-nvs-partition-gen==0.2.0`.
Inspect the complete diff
and thin main, then review every staged diff and `git diff --cached --check`.
Report exact commands, cases/counts, skipped cases, versions and limitations.
A compile, native test, analytical model and physical measurement are distinct
forms of evidence. Never invent commands/results or call simulation RF proof.
Unknown physical quantities are NOT MEASURED / NOT AVAILABLE / TBD.

Every coding/build iteration, including failure, must append BUILD_MEMORY,
refresh PROGRESS, record errors/blocking warnings in ERROR_LOG, append an ADR
when a decision changes, and update CHANGELOG for release/behavior changes.
Align Chinese decisions/procedures. Save useful complete command output under
logs/build or logs/test with exact references and disclosed path sanitization.
Record date, objective, branch/base, versions, file responsibilities, commands,
results, toolchain, role inputs, setup/metrics or explicit unknowns, findings
and next action. Preserve earlier iteration/error/ADR records and completed
logs byte-for-byte; append correction notes instead of rewriting evidence.
Publication identity/path redaction needs explicit authorization and retained
private originals; it must preserve chronology and outcomes.

## Git and publication

`main` is canonical. Start a scoped branch from fetched `origin/main`.
Use `codex/` unless the task names a branch. For completed Adaptive-LoRa
changes, the owner requests publication by default. Commit and push the
scoped branch, then merge its PR after review and the required checks pass.
Follow any task-specific request to keep work local or leave the PR open.
Use a normal merge commit, and preserve historical branches and records.
Never force-push, rebase, squash or delete historical branches.
PR #6 merged the V3.4 bench baseline at `541e2e8b985f7cd67ca4d1f1af323c46aed4333e`.
PR #11 consolidated the manuals at `5ec1e7e6bf9839320cdd0ea6474b2b29d6d4980d`.

Publish sanitized project files only. Exclude caches, binaries, credentials,
local configuration, private backups and unlicensed research PDFs. Preserve
third-party license references. Project-authored code uses [GPL-3.0-only](LICENSE).
Review the [third-party terms](THIRD_PARTY.md) before distributing firmware.
Final report lists changed files and their roles,
actual build/test evidence, behavior/compatibility, unresolved risks, physical
checks performed, milestone state, next task and publication state.
