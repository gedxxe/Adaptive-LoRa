# Firmware and protocol rules

Rules for changes under `src/`, `include/`, `test/` and `platformio.ini`.
[AGENTS.md](../../AGENTS.md) keeps the short form. The
[protocol reference](../en/SCHEDULED_LINK.md) has the wire layouts,
airtime equations and SF policy.

## Build profiles

All images share `VERSION`, NVS schema 1, Arduino/C++17 and
`jgromes/RadioLib@7.8.1`. `PROTOCOL_VERSION` records the v1 HELLO/ACK
wire version only. The protocol headers define wire versions 2–7 and
`platformio.ini` selects them.

| PlatformIO environment | Wire | Use | Schedule |
|---|---:|---|---|
| `heltec_wifi_lora_32_V3` | 1 | HELLO/ACK comparison | 3 s default report interval, 1 s ACK timeout |
| `heltec_wifi_lora_32_V3_research` | 2 | Single-Client TDMA comparison, Client ID 2, SF7 | Period equals the configured report interval |
| `heltec_wifi_lora_32_V3_multiclient` | 3 | Earlier fixed-SF7 comparison, up to eight Clients | Targets 1 s. Admission derives a feasible period up to 10 s. The display Gateway adds 250 ms when that still fits. |
| `heltec_wifi_lora_32_V3_adaptive` (default) | 5 | Field test, fixed roster IDs 2–9, 32 B synthetic sample | Fixed 15 s superframe, SF9 control, DATA SF7–SF10 |
| `heltec_wifi_lora_32_V3_rotating` | 6 | Opt-in rotation, up to eight of 128 registered IDs per frame, plaintext | Fixed 15 s |
| `heltec_wifi_lora_32_V3_secure` | 7 | Opt-in authenticated control and encrypted DATA, schedule revision 2 | Fixed 15 s, signed-control timing budget |

The adaptive image can be rebuilt as the matched SF7 Gateway with
`ADAPTIVE_LORA_FIXED_SF_COMPARISON`, and the Gateway ADR rule can be
switched with `ADAPTIVE_LORA_ADR_RULE`. The secure image has an
application-only variant, `ADAPTIVE_LORA_SECURE_APP_ONLY=1`, that waits
for submitted payloads. The exact commands are in the
[setup guide](../en/BENCH_RUNBOOK.md).

Keep results from different profiles apart. Wire v6 and v7 results are
not the wire-v5 field baseline. Keep v7 credential provisioning, field
results and readiness separate from the plaintext comparison profiles.
Historical records keep their original hardware and results.

## Board and PHY

The bench pair is the Heltec WiFi LoRa 32 V3.4 (ESP32-S3, SX1262, CP2102
UART0) with stock monopoles, procured as the 902–928 MHz variant. The
owner confirms the V3.2 wiring and pin map and reports SMT and crystal
improvements. Use the V3.2 schematic and the Arduino V3 variant as
references. Verify each board's physical SKU, antenna and peripheral
behavior at the bench. Do not assume PSRAM.

- Radio pins live in [board_pins.h](../../include/board_pins.h): GPIO 8,
  9, 10, 11, 12, 13 and 14 for NSS, SCK, MOSI, MISO, RESET, BUSY and
  DIO1. DIO2 drives the RF switch and DIO3 supplies the 1.8 V TCXO.
  Pass the oscillator and DC-DC selection explicitly.
- Display pins come from the Arduino variant. A `static_assert` in
  `oled_status_display.cpp` checks SDA 17, SCL 18, reset 21 and Vext 36.
  Verify Vext polarity and the SSD1306 at 0x3C on the delivered boards.
- PHY settings live in [radio_config.h](../../include/radio_config.h):
  915.0 MHz (provisional), BW125, CR4/5, preamble 8, explicit header,
  CRC, sync word 0x12, 22 dBm requested TX power, 140 mA PA OCP and
  1 MHz SPI. Control uses SF9 in the adaptive profiles. DATA uses SF7 in
  the fixed comparisons and SF7–SF10 in the adaptive profiles. SF11 and
  SF12 exist only as host-model scenarios.
- The airtime functions assume this PHY. A `static_assert` in
  `multiclient_protocol.h` stops the build if bandwidth, coding rate,
  preamble or SF limits change without updating them.
- A PHY switch needs a versioned agreement, a recovery path and a
  measured retune budget.

## Roles and configuration

- One firmware image. A valid NVS role selects the Gateway or Client
  path. Missing, corrupt or incompatible configuration enters
  provisioning with application TX disabled. Never infer a role from
  identical hardware.
- Configuration edits are staged, validated, saved with readback and
  activated only after a controlled reboot.
- The Gateway node ID equals the Gateway ID. A Client node ID differs.
  Network IDs are 1–65535 and node and Gateway IDs are 1–65534.
  Defaults are network 1, Gateway 1 and Client 2.
- Keep the bounded serial commands and status fields described in the
  [setup guide](../en/BENCH_RUNBOOK.md#flash-and-set-roles).
- Do not write per-packet telemetry to NVS. A persisted report interval
  stays active until changed.
- The secure role and its credentials use namespaces separate from the
  plaintext role. Runtime never installs, repairs or generates persistent
  credentials.

## Module ownership

| Module | Responsibility |
|---|---|
| `src/main.cpp` | Thin Arduino setup and loop delegate, about 15–40 lines. No protocol, radio or state policy. |
| `Esp32Firmware` | Owns the concrete storage and radio adapters for longer than the coordinator. |
| `FirmwareRuntime` | Loads configuration, initializes the radio, selects the role and dispatches bounded loop work. |
| `GatewayApp` / `ClientApp` | v1 HELLO/ACK role state machines through `RadioTransport`. |
| `ScheduledLink` | Opt-in v2 role state machines and the one-Client schedule. |
| `MulticlientLink` / `PayloadPort` | Exact-length Grants, per-Client DATA SF, shared retries, group rotation and bounded payload delivery. |
| `AdrPolicy` | Gateway DATA SF decisions: delivery window, EWMA and Kalman rules, trials, receipts and rollback. Pure C++, shared with the host models. |
| `multiclient_protocol` / `scheduled_protocol` | Wire codecs, airtime functions, slot calendar, admission and the rotation selector. |
| `SecureLink` / `secure_crypto` | Wire-v7 envelopes, session freshness, the retransmission cache and Mbed TLS calls. |
| `RadioDriver` | The only radio state, deadline and error policy, through `RadioHardware`. |
| `Sx1262Hardware` | Owns the SX1262, SPI and GPIO, and latches radio IRQ timestamps. |
| `NvsConfigStore` | Load, save and verify policy through the non-owning `ConfigStorage`. |
| `PreferencesConfigStorage` | The only Preferences/NVS adapter. |
| `DeviceConfig` / `FrameCodec` / `SequenceTracker` | Pure validation, explicit serialization and bounded session history. |
| `OledStatusDisplay` | SSD1306 diagnostics after radio service. |
| `ProvisioningConsole` / `SerialLogger` | Bounded command parsing and queued diagnostics. |

Test the production modules through the existing low-level seams. Never
copy a state machine into a fake. Keep protocol logic that is already
pure free of MCU and radio dependencies, and keep all of it free of
meter, fieldbus, backhaul, database and UI coupling.

The payload API has one volatile transmit buffer on each device and a
synchronous receive callback. The [integration notes](../en/SCHEDULED_LINK.md#integration)
describe its results. Clock, random and logging portability and a
general event API are still open.

## Wire invariants

- Fixed buffers, explicit little-endian serialization, a 28-byte header,
  a 96-byte frame limit and a nine-byte v1 ACK payload.
- Preserve protocol v1 HELLO/ACK, the error classifications and the NVS
  keys, schema and blob layout. Since `0.2.0-alpha.6` the plaintext role
  record lives in `alora_cfg` (ADR-053). A board saved by an earlier
  plaintext image enters provisioning until its role is set again. There
  is no migration from the earlier namespace.
- The v7 inner codec keeps the 96 B limit. Its security envelope can
  reach 237 B. See the [v7 wire contract](../en/SCHEDULED_LINK.md#secure-wire-v7).
- The adaptive Client generates a 32 B ASCII sample and the Gateway
  reserves 32 B per roster position. The wire format carries up to
  64 B of application data.
- Up to eight Clients per frame. Grant, bitmap and retry masks are one
  byte wide, so a larger group is a wire change, not a tuning change.
- The rotating registry holds at most 128 IDs (`kPopulationLimit`).
  `ADAPTIVE_LORA_REGISTERED_CLIENTS` sets the size at build time.
- The secure profile never falls back to a plaintext role and never logs
  credential or payload bytes. Update both roles to the same
  authenticated schedule revision.
- The standard v7 test Client queues synthetic reports automatically
  once its provisioning is valid, and still follows the schedule. The
  application-only build waits for submitted payloads. The Client
  display keeps Beacon sync and the age of the last verified exchange
  separate.
- Keep routine v7 firmware uploads separate from first-time credential
  writes. The host installer checks the chip, the actual partition table
  and app0 before writing only empty NVS. Keep the manual backup and
  migration path for NVS that already holds data. See the
  [secure setup](../en/BENCH_RUNBOOK.md#test-the-secure-candidate).

## Timing

- Use monotonic, wrap-safe deadlines within half the range of their
  timer type.
- v1: the default report interval is 3 s and the ACK timeout is 1 s. An
  ACK must match the outstanding Client source, boot ID, sequence and
  deadline. When an IRQ time is available, HELLO completion opens the
  ACK window and ACK completion checks it. A failed RX start retries at
  the existing backoff until recovery or controlled shutdown.
- The eight-session, 64-sequence volatile duplicate cache is bounded v1
  behavior. It is not a 70-Client or reboot replay guarantee. Do not
  resize it without a milestone reason.
- Scheduled retries reuse the packet identity and payload in assigned
  slots.
- A new Gateway session, at startup or after frame-counter renewal, stays
  silent for one period plus one slot guard before its first Beacon
  (ADR-052). Clients treat a new-session Beacon as stale for the same
  interval. Do not shorten the wait without a way to know when the
  previous calendar ends.
- v3 display work uses the runtime's quiet-tail check. Protect peer
  retry slots and the expected Beacon window even after the local
  transaction ends. Keep RX armed and poll between display chunks while
  searching for a Beacon.
- v7: carry the slot deadline through radio preparation and check it
  before issuing SET_TX. Dependency calls can still block.
- A driver deadline or an unspecified watchdog does not prove bounded
  recovery. See ERR-021 for the RadioLib BUSY wait and ERR-023 for NVS
  formatting before the runtime starts, both in the
  [error log](../en/ERROR_LOG.md).
- Measure radio turnaround, IRQ latency and drift before closing M3 or
  M4. See the [backlog](BACKLOG.md#milestones).

## SF adaptation

Keep [Algorithm 1](../../README.md#algorithm-1-gateway-scheduling),
[Algorithm 2](../../README.md#algorithm-2-client-delivery), the
[SF recovery listing](../en/SCHEDULED_LINK.md#adaptation-and-recovery)
and its [LaTeX source](../research/figures/adaptive-algorithm.tex)
aligned with scheduling, authentication and ADR policy.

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
- The delivery-window rule stays the default until field data support a
  change.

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
