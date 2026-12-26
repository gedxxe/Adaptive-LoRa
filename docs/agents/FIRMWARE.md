# Firmware and protocol rules

Rules for changes under `src/`, `include/`, `test/`, `platformio.ini` and
`partitions.csv`. [AGENTS.md](../../AGENTS.md) has the limits that apply to
every task. The [protocol page](../en/SCHEDULED_LINK.md) has the wire
layouts and airtime equations.

## Builds

One source tree builds one image for the Gateway and every Client, with
Arduino, C++17 and `jgromes/RadioLib@7.8.1`.

| Environment | Use |
|---|---|
| `heltec_wifi_lora_32_V3_secure` | Default image, Rotation Mode |
| `heltec_freshness` | The same settings plus `ADAPTIVE_LORA_SCHEDULER=1`, Freshness Mode |
| `native` | Host tests of the production modules |

Other variants are compile-time options of the default image. A new option
needs a row on the [configuration page](../en/CONFIGURATION.md) in both
languages, a status token and a test with the option enabled. Use
one release on every board of a run and keep results of different option sets
apart. The plaintext images (wire v1, v2, v3, v5,
v6) exist only in the tag `v0.2.0-alpha.7` (ADR-056).

## Board and PHY

- The boards are Heltec V3.4, 902–928 MHz variant. Use the V3.2 schematic
  and the Arduino V3 variant as references. Verify SKU, antenna, Vext
  polarity and the display at 0x3C on each board. Do not assume PSRAM.
- Board facts are defined in [board_profile.h](../../include/board_profile.h): the
  SX1262 on GPIO 8 to 14 (NSS, SCK, MOSI, MISO, RESET, BUSY, DIO1), DIO2 as
  RF switch, 1.8 V TCXO on DIO3, 140 mA OCP, 1 MHz SPI. Pass the oscillator
  and regulator selection explicitly.
- The modulation is defined in [radio_config.h](../../include/radio_config.h):
  BW125, CR4/5, preamble 8, explicit header, CRC, sync word 0x12. SF11 and
  SF12 exist only in host models. A `static_assert` stops the build when
  bandwidth, coding rate, preamble or SF limits change without the airtime
  functions.
- RadioLib builds with `RADIOLIB_STATIC_ONLY=1` (ERR-009).

## Roles and records

- A missing, corrupt or inconsistent record enters provisioning with the
  radio off. Runtime never installs, repairs or generates credentials.
  `config save` works only with the radio off and must match the credential
  record. A saved change acts after a reboot.
- Network IDs are 1 to 65535, node and Gateway IDs 1 to 65534. The Gateway's
  node ID equals the Gateway ID. A Client ID lies in the registry.
- `validateConfig` is the only rule set for the record, the console and,
  through the checker, the provisioning tool. The firmware writes role
  record schema 3 and never rewrites a record at boot. Schema 1 and 2 load
  without permission to transmit. A new field needs a new schema, a
  migration test and an ADR.
- `alora_nvs` holds the role (`alora_v7cfg`), the credentials (`alora_sec`)
  and the session order (`alora_ses`). A change of a namespace or of the
  partition needs an ADR, a migration path in
  `tools/install_secure_nvs.py` and an operator note.
- The Gateway saves its next session number before its first Beacon and
  starts no session if it cannot. A Client saves its session floor once per
  newer session. Never write either per frame, and never write per-packet
  telemetry to NVS.
- Keep each setting where it belongs: modulation, timing, frame sizes and
  SF policy at compile time, board facts in the board profile, site settings
  in the role record. Airtime, memory bounds and the wire agreement never
  change at run time.

## Module ownership

`main.cpp` calls `Esp32Firmware`, which owns the adapters.
`FirmwareRuntime` selects the role and runs `MulticlientLink`. That class
uses the pure functions of `multiclient_protocol`, the selectors,
`AdrPolicy` and `SecureLink`. `RadioDriver` alone owns radio state,
deadlines and errors, over `Sx1262Hardware`.
[File table](REPO_MAP.md#firmware)

- Includes point down the layers config, protocol, settings, radio,
  diagnostics, app, entry. SDK headers stay in the adapters (ADR-064).
  `tools/test_architecture.py` checks this.
- Every transmission goes through `RadioDriver::transmit` and
  `AirtimeAccountant`. Add no other path to SET_TX.
- The restart hold and the radio restarts stay separate from the SF policy.
- Keep pure protocol code free of MCU, meter, fieldbus, backhaul, database
  and UI code. Test it through the existing test
  interfaces.
- An ACK means that the application accepted the sample, not that it is
  stored (ADR-067). [Delivery stages](../en/SCHEDULED_LINK.md#delivery-semantics)

## Wire

- Fixed buffers, explicit little-endian fields, 28-byte header, 96-byte
  inner frame, envelope up to 237 B, at most 64 B of application data.
- Grant, bitmap and retry masks are one byte. More than eight Clients in a
  frame is a wire change. The registry limit is 128 (`kPopulationLimit`).
- A PHY or wire change needs a versioned agreement, a recovery path, a
  measured retune budget and an ADR.
- Wire and schedule revision change the fixed wire bytes of `test_frame_codec`.
  Update them on purpose.

## Timing

- Use wrap-safe deadlines within half the range of their timer type.
- A Beacon starts on the frame grid. The frame number advances at every grid
  point, also when the airtime limit defers the frame (ADR-069). Sign the
  Beacon before the point. A Client checks the grid before the signature.
- A new Gateway session stays silent for one period plus one slot guard
  (ADR-052).
- A Request uses the SF that the Beacon announces for its position
  (ADR-070). Calendar code uses `Roster::requestStart` and
  `Roster::grantStart`.
- A retry sends the same sealed bytes and packet identity in its slot.
- Carry the slot deadline through radio preparation and check it again
  before SET_TX. A skipped slot leaves the driver idle.
- Display work runs only in the quiet tail or between polls while a Client
  searches for a Beacon.
- The loop watchdog resets a board after 5 s without a loop pass. It starts
  at the end of setup, because RadioLib's detection of a silent radio takes
  longer (ERR-098). Keep every setup step bounded.
- `multiclient_protocol.h` asserts that one Client at 64 B and SF10 fits a
  frame. If a change breaks the assertion, change the parameters.

## SF policy

- A change of the DATA SF is a trial until a later Request confirms a
  delivery made with it. Release the extra airtime on rollback.
- A valid Request keeps the Client active, also when the Grant then fails
  (ERR-093).
- A slot that the Gateway did not listen to is no evidence of loss
  (ERR-050).
- RSSI is a diagnostic. It does not trigger a change.
- The SNR thresholds and the Request-to-DATA offset are not calibrated. The
  default policy stays until field data support a change (ADR-058).
- Keep model decode thresholds independent of policy tuning.

Keep [Algorithm 1](../../README.md#algorithm-1-gateway-scheduling),
[Algorithm 2](../../README.md#algorithm-2-client-delivery), the
[SF recovery listing](../en/SCHEDULED_LINK.md#adaptation-and-recovery) and
their [LaTeX source](../research/figures/adaptive-algorithm.tex) equal to
the code.

## Code

- No allocation, `String`, blocking delay or unbounded parsing in a hot
  path. No SPI, logging or allocation in an ISR. Check return codes and
  lengths.
- Size a log line with `kLogLineBytes` and test its widest case. A line that
  does not fit is dropped whole, because the capture tools read its last
  fields (ERR-094).
- Do not patch third-party libraries. Avoid factories, dependency-injection
  frameworks and refactoring without need.
- `tools/check_consistency.py` pins selected constants. A change on purpose
  updates the checker, its test, the pages and an ADR together.
- Every source, test and tool file starts with
  `SPDX-License-Identifier: GPL-3.0-only`.
- Put no build path, time or random seed in the image (ADR-054).
