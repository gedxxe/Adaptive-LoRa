# Firmware and protocol rules

Rules for changes under `src/`, `include/`, `test/`, `platformio.ini`
and `partitions.csv`. [AGENTS.md](../../AGENTS.md) keeps the short form.
The [protocol reference](../en/SCHEDULED_LINK.md) has the wire layouts,
airtime equations and SF policy.

## Build profiles

The source tree builds one firmware image with `VERSION`, role record schema 3,
Arduino/C++17 and `jgromes/RadioLib@7.8.1` (ADR-056).

| PlatformIO environment | Wire | Use | Schedule |
|---|---:|---|---|
| `heltec_wifi_lora_32_V3_secure` (default) | 7 | Gateway and Client. Up to eight of 128 registered IDs per frame, signed control, authenticated Requests and encrypted DATA, schedule revision 4 | Fixed 15 s superframe on a Beacon lattice, SF9 control, Requests at SF9 or SF10, DATA SF7–SF10 |
| `heltec_freshness` | 7 | Same firmware with the experimental FRESHNESS group selector | Same schedule revision 4 |
| `native` | — | Host tests of the production modules | — |

Compile-time options select the ADR rule, a fixed-SF7 Gateway, three
experimental SF policy changes, application-only Clients and the loop
watchdog. Every option is reported in serial status and documented in
[BUILD_OPTIONS](../en/BUILD_OPTIONS.md). A new option needs a row there,
a status token and a test that runs with the option enabled. The checker
compares the macros in the source with that page.

Keep results from different option sets apart. The plaintext comparison
images (wire v1, v2, v3, v5 and v6) live only in the tag
`v0.2.0-alpha.7`. Historical records keep their original hardware and
results.

## Board and PHY

The bench pair is the Heltec WiFi LoRa 32 V3.4 (ESP32-S3, SX1262, CP2102
UART0) with stock monopoles, procured as the 902–928 MHz variant. The
owner confirms the V3.2 wiring and pin map and reports SMT and crystal
improvements. Use the V3.2 schematic and the Arduino V3 variant as
references. Verify each board's physical SKU, antenna and peripheral
behavior at the bench. Do not assume PSRAM.

- Radio pins live in the [board profile](../../include/board_profile.h): GPIO 8,
  9, 10, 11, 12, 13 and 14 for NSS, SCK, MOSI, MISO, RESET, BUSY and
  DIO1. DIO2 drives the RF switch and DIO3 supplies the 1.8 V TCXO.
  Pass the oscillator and DC-DC selection explicitly.
- Display pins come from the Arduino variant. A `static_assert` in
  `oled_status_display.cpp` checks SDA 17, SCL 18, reset 21 and Vext 36.
  Verify Vext polarity and the SSD1306 at 0x3C on the delivered boards.
- The modulation lives in [radio_config.h](../../include/radio_config.h):
  BW125, CR4/5, preamble 8, explicit header, CRC, sync word 0x12.
  Control uses SF9 and DATA uses SF7–SF10. SF11 and SF12 exist only as
  host-model scenarios. The role record provisions the frequency and TX
  power, 915.0 MHz (provisional) and 22 dBm by default. The board
  profile bounds them and sets the 140 mA PA OCP, the TCXO, the DC-DC
  regulator and 1 MHz SPI. [Configuration](../en/CONFIGURATION.md)
- The airtime functions assume this PHY. A `static_assert` in
  `multiclient_protocol.h` stops the build if bandwidth, coding rate,
  preamble or SF limits change without updating them.
- A PHY switch needs a versioned agreement, a recovery path and a
  measured retune budget.
- RadioLib builds with `RADIOLIB_STATIC_ONLY=1`, so its SPI buffers are
  static (ERR-009). The SX1262 adapter asserts the flag.

## Roles and configuration

- One firmware image. A valid credential record in `alora_nvs` selects
  the Gateway or Client path. Missing, corrupt or inconsistent records
  enter provisioning with the radio off. Never infer a role from
  identical hardware.
- The role record and the credential record live in the `alora_v7cfg`
  and `alora_sec` namespaces of the dedicated `alora_nvs` partition
  (ADR-053, ADR-057). The Arduino core initializes and may format only
  the default `nvs` partition, so a fault there cannot erase them.
  Changing the partition label, offset or size needs an ADR, a migration
  path in `tools/install_secure_nvs.py` and an operator note.
- Session order lives in the `alora_ses` namespace of `alora_nvs`
  (ADR-071). The Gateway saves its next session number before its first
  Beacon and starts no session when it cannot; a Client saves its highest
  confirmed session once per newer session. Never write it per frame.
- Runtime never installs, repairs or generates persistent credentials.
  `config save` works only while the radio is off and must match the
  credential record. Configuration edits are staged, validated, saved
  with readback and activated only after a controlled reboot.
- The Gateway node ID equals the Gateway ID. A Client node ID differs and
  lies inside the registry. Network IDs are 1–65535 and node and Gateway
  IDs are 1–65534. Defaults are network 1, Gateway 1 and Client 2.
- The role record is schema 3. It carries the frequency, TX power,
  payload ceiling and Client workload (ADR-063) and names a regional RF
  profile with the antenna gain and feeder loss (ADR-065).
  `validateConfig` is the single rule set for the record, the console
  and, through the checker's limits, the provisioning tool. Read schema
  1 and 2 without transmitting and never rewrite a record at boot. A new field needs a new
  schema, a migration test and the [configuration page](../en/CONFIGURATION.md).
- Every transmission goes through `RadioDriver::transmit` and the airtime
  accountant (ADR-066); add no path to SET_TX that bypasses them. An ACK
  means application acceptance, never storage (ADR-067).
- Keep each setting at its lifecycle: modulation, timing, frame sizes and
  ADR parameters at compile time; board facts in the board profile; site
  settings in the role record. Never make a setting that changes airtime,
  memory bounds or the wire agreement mutable at run time.
- Keep the bounded serial commands and status fields described in the
  [setup guide](../en/BENCH_RUNBOOK.md#confirm-delivery).
- Do not write per-packet telemetry to NVS. A persisted report interval
  stays active until changed.

## Module ownership

| Module | Responsibility |
|---|---|
| `src/main.cpp` | Thin Arduino setup and loop delegate, about 15–40 lines. No protocol, radio or state policy. |
| `Esp32Firmware` | Owns the concrete storage, radio and display adapters and the startup entropy source for longer than the coordinator. |
| `FirmwareRuntime` | Loads configuration, initializes the radio with the provisioned RF settings, enables the loop watchdog, selects the role and workload, reports the effective configuration and dispatches bounded loop work. |
| `MulticlientLink` / `PayloadPort` | Exact-length Grants, per-Client DATA SF, shared retries, group rotation and bounded payload delivery. |
| `AdrPolicy` | Gateway DATA SF decisions: delivery window, EWMA and Kalman rules, trials, receipts, rollback and the SF build options. Pure C++, shared with the host models. |
| `multiclient_protocol` | Wire codec helpers, airtime functions, slot calendar, admission and the rotation selector. |
| `SecureLink` / `secure_crypto` | Envelopes, session freshness, the retransmission cache and Mbed TLS calls. |
| `RadioDriver` | The only radio state, deadline and error policy, through `RadioHardware`. |
| `Sx1262Hardware` | Owns the SX1262, SPI and GPIO, and latches radio IRQ timestamps. |
| `NvsConfigStore` | Load, save and verify policy through the non-owning `ConfigStorage`. |
| `PreferencesConfigStorage` | The only Preferences/NVS adapter. Opens every namespace in `alora_nvs`. |
| `DeviceConfig` / `FrameCodec` | Pure validation of every role record field and the cross-field rules, schema 3 serialization and the schema 1 and 2 migration. |
| `board_profile.h` | The board facts that the radio adapter applies and validation bounds against. |
| `rf_compliance` / `regional_profiles.h` | The regional profile checks that a role record must pass before any transmission. |
| `AirtimeAccountant` | Admits every transmission before SET_TX against the profile's duty and dwell rules; charges the full limit at boot. |
| `PayloadQueue` / `RecordFilter` | Bounded application queue and record-level duplicate suppression, outside the link. |
| `RestartGuard` / `RadioSupervisor` | Operational recovery: the restart hold and bounded radio restarts, apart from the SF policy. |
| `OledStatusDisplay` | SSD1306 diagnostics after radio service. |
| `ProvisioningConsole` / `SerialLogger` | Bounded command parsing and queued diagnostics. |

Includes point down the layers config, protocol, settings, radio,
diagnostics, app and entry, and SDK headers stay in the adapters
(ADR-064). `tools/test_architecture.py` fails a change that breaks this.
[Module boundaries](../en/CONFIGURATION.md#module-boundaries)

Test the production modules through the existing low-level seams. Never
copy a state machine into a fake. Keep protocol logic that is already
pure free of MCU and radio dependencies, and keep all of it free of
meter, fieldbus, backhaul, database and UI coupling.

The payload API has one volatile transmit buffer on each device and a
synchronous receive callback. The [integration notes](../en/SCHEDULED_LINK.md#integration)
describe its results. Clock, random and logging portability and a
general event API are still open.

## Wire invariants

- Fixed buffers, explicit little-endian serialization, a 28-byte header
  and a 96-byte inner frame limit. The security envelope can reach
  237 B. See the [v7 wire contract](../en/SCHEDULED_LINK.md#secure-wire-v7).
- Preserve the error classifications and the NVS keys, schema and blob
  layout.
- The test Client generates a 32 B ASCII sample and the Gateway reserves
  32 B per roster position. The inner codec carries up to 64 B of
  application data.
- Up to eight Clients per frame. Grant, bitmap and retry masks are one
  byte wide, so a larger group is a wire change, not a tuning change.
- The registry holds at most 128 IDs (`kPopulationLimit`). The
  provisioned credential record sets its size.
- The firmware never falls back to a plaintext role and never logs
  credential or payload bytes. Update every board to the same
  authenticated schedule revision.
- The standard test Client queues synthetic reports automatically once
  its provisioning is valid, and still follows the schedule. The
  application-only build waits for submitted payloads. The Client
  display keeps Beacon sync and the age of the last verified exchange
  separate.
- Keep routine firmware uploads separate from credential writes. The host
  installer checks the chip, the actual partition table and app0, writes
  only `alora_nvs`, and needs `--replace` to overwrite existing NVS data.
  See the [setup guide](../en/BENCH_RUNBOOK.md#provision-a-new-network).

## Timing

- Use monotonic, wrap-safe deadlines within half the range of their
  timer type.
- Scheduled retries reuse the packet identity and the sealed bytes in
  assigned slots.
- A new Gateway session, at startup or after frame-counter renewal, stays
  silent for one period plus one slot guard before its first Beacon
  (ADR-052). Clients treat a new-session Beacon as stale for the same
  interval. Do not shorten the wait without a way to know when the
  previous calendar ends.
- Beacons start on the session lattice and the frame ID advances at every
  lattice point, also when a frame is deferred for airtime (ADR-069). Sign
  the Beacon before the lattice point; never move a Beacon off it. A
  Client checks a Beacon of its session against the lattice before the
  signature. The freshness bound assumes 100 ppm relative clock error until
  the bench measures it.
- A Request uses the SF its roster position announces: SF10 for an SF10
  Client and for a silent position's SF10 slot, SF9 otherwise (ADR-070).
  Calendar code uses `Roster::requestStart` and `Roster::grantStart`.
- Display work uses the runtime's quiet-tail check. Protect peer retry
  slots and the expected Beacon window even after the local transaction
  ends. Keep RX armed and poll between display chunks while searching
  for a Beacon.
- Carry the slot deadline through radio preparation and check it before
  issuing SET_TX. Dependency calls can still block. The loop watchdog
  resets a board whose loop stops returning for 5 s (ERR-021). It starts
  at the end of setup, because RadioLib's chip detection can take longer
  than 5 s when the radio does not answer (ERR-098). Keep every setup step
  bounded. Measure the worst BUSY wait before relying on a shorter bound.
- Measure radio turnaround, IRQ latency and drift before closing M3 or
  M4. See the [backlog](BACKLOG.md#milestones).

## SF adaptation

Keep [Algorithm 1](../../README.md#algorithm-1-gateway-scheduling),
[Algorithm 2](../../README.md#algorithm-2-client-delivery), the
[SF recovery listing](../en/SCHEDULED_LINK.md#adaptation-and-recovery)
and its [LaTeX source](../research/figures/adaptive-algorithm.tex)
aligned with scheduling, authentication and the default ADR policy. The
SF build options are documented on the build options page and stay out
of Algorithm 3 until field data make one a default.

- A higher-SF reservation is temporary until a validated Request
  confirms a delivery from the trial. Release the extra reservation on
  rollback.
- A validated Request marks the Client active for the idle timer, even if
  the Gateway then fails to send the Grant (ERR-093). Only a missing
  Request ages a session toward the idle reset.
- Keep RSSI in the capture diagnostics. It does not trigger an SF change
  on its own.
- Keep model decode thresholds independent of policy tuning. Calibrate
  Request-to-DATA SNR offsets and loss weights from matched captures.
- The delivery-window rule and the default policy stay the default until
  field data support a change (ADR-058).

## Code rules

- Keep application hot paths allocation-free. Avoid Arduino `String`,
  blocking delays, unbounded parsing, and SPI, logging or allocation in
  an ISR. Check return codes and lengths.
- Size a formatted log line with `kLogLineBytes` from `serial_logger.h`.
  A line that would be cut is counted as dropped, never queued in part,
  because the capture tools read the last fields (ERR-094). Keep a new
  line format within the slot and test its widest case.
- Do not patch third-party libraries. Keep one radio adapter until
  another has a concrete reviewed need. Avoid factories,
  dependency-injection frameworks, speculative abstractions and unrelated
  refactoring.
- `tools/check_consistency.py` pins selected constants. If you change one
  on purpose, update the checker, its test, the documents and an ADR in
  the same change.
- Every source, test and tool file starts with
  `SPDX-License-Identifier: GPL-3.0-only`. The checker enforces it.
- Firmware builds pin `SOURCE_DATE_EPOCH` to the commit time through
  `tools/reproducible_build.py` (ADR-054). Do not add other build-time
  values such as paths or random seeds to the image.
- `multiclient_protocol.h` asserts that one Client at the largest payload
  and highest DATA SF fits a rotating frame. If a timing or size change
  breaks that assertion, the rotation would stall on that position:
  change the parameters, not the assertion.
