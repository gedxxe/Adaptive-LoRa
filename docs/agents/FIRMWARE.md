# Firmware and protocol rules

These rules add to [AGENTS.md](../../AGENTS.md). Wire layouts and airtime
equations are on the [protocol page](../en/SCHEDULED_LINK.md).

## Builds

Each environment builds one image for the Gateway and every Client:
`heltec_wifi_lora_32_V3_secure`, the default, and `heltec_freshness`, which
adds only `ADAPTIVE_LORA_SCHEDULER=1`. `native` builds the host tests. Use one
release on every board of a run and keep results of different option sets
apart. Images before wire v7 exist only in the tag `v0.2.0-alpha.7`.

### Add or change a build option

An option changes a setting of the default image. A third mode, a new
environment or a new default needs an ADR.

1. Define the macro, its default and a `static_assert` of its range, as
   `freshness_scheduler.h` does. The default changes nothing.
2. Pass the value from the caller to the pure function. For the selectors the
   caller is `MulticlientLink::nextGroup()`.
3. Report the enabled option in serial status.
   `FirmwareRuntime::status()` prints the scheduler and the SF options. The
   option for Gateway duty pricing is not printed.
4. Document it in [Build options](../en/CONFIGURATION.md#build-options) in both
   languages, and add its default to `OPTION_DEFAULTS` in
   `tools/check_consistency.py`.
5. Test the default, each value, and that the built macro reaches the
   production code. A test that passes the parameter directly does not show
   that: run the suite with the macro in
   [`PLATFORMIO_BUILD_FLAGS`](../en/CONFIGURATION.md#host-options). Build the
   enabled image in its own folder.

To change what an existing option does, start at step 2: search the macro in
`src/` and `include/`. The numbers of the SF options are in `AdrParams`
(`src/app/adr_policy.h`), and `tools/secure_rotation_model.py` models them.

The supervisor approves a change of shared flags or CI. The firmware matrix is
in `.github/workflows/ci.yml`.

## Board and PHY

- The boards are Heltec V3.4, 902–928 MHz variant. Use the V3.2 schematic
  and the Arduino V3 variant as references. Verify SKU, antenna, Vext
  polarity and the display at 0x3C on each board. Do not assume PSRAM.
- Pins, RF switch, TCXO voltage and current limit are in
  [board_profile.h](../../include/board_profile.h). Pass the oscillator and
  regulator selection explicitly.
- The modulation is in [radio_config.h](../../include/radio_config.h): BW125,
  CR4/5, preamble 8, explicit header, CRC, sync word 0x12. SF11 and SF12
  exist only in host models. A `static_assert` ties these values to the
  airtime functions.
- RadioLib 7.8.1 builds with `RADIOLIB_STATIC_ONLY=1` (ERR-009).

## Roles and records

- A missing, corrupt or inconsistent record enters provisioning with the
  radio off. Runtime never installs, repairs or generates credentials.
  `config save` works only before the radio starts and does not read the
  credentials. The next boot compares the two: another role, network or ID
  keeps the radio off. Frequency, power, payload ceiling and RF profile are
  compared only with `AL08` credentials (TD11).
- Network IDs are 1 to 65535, node and Gateway IDs 1 to 65534. The Gateway's
  node ID equals the Gateway ID. A Client ID lies in the registry.
- The firmware checks a record with `validateConfig`. The provisioning tool
  repeats the limits; the consistency checker compares them.
- The firmware writes role record schema 3 and never rewrites a record at
  boot. Schema 1 and 2 load without permission to transmit. A new field needs
  a new schema, a migration test and an ADR.
- `alora_nvs` holds the role (`alora_v7cfg`), the credentials (`alora_sec`)
  and the session order (`alora_ses`). A migration path belongs in
  `tools/install_secure_nvs.py`.
- The Gateway saves its next session number before its first Beacon and
  starts no session if it cannot. A Client saves its session floor once per
  newer session. Never write NVS per frame or per packet.

## Modules

`main.cpp` stays a thin delegate. `RadioDriver` alone owns radio state,
deadlines and errors. [File table](REPO_MAP.md#firmware)

- Includes point down the layers config, protocol, settings, radio,
  diagnostics, app, entry. SDK headers stay in the adapters and
  `Esp32Firmware` (ADR-064). `tools/test_architecture.py` checks this.
- Add no path to SET_TX beside `RadioDriver::transmit`.
- The restart hold and the radio restarts stay separate from the SF policy.
- Keep protocol code free of MCU, backhaul, database and UI code. Test the
  production classes through the existing test interfaces. Never copy a state
  machine into a fake.

## Wire

- Fixed buffers, explicit little-endian fields, 28-byte header, 96-byte
  inner frame, envelope up to 237 B, at most 64 B of application data.
- Grant, bitmap and retry masks are one byte. More than eight Clients in a
  frame is a wire change. The registry limit is 128 (`kPopulationLimit`).
- A PHY change also needs a measured retune budget. If the encoded bytes
  change, update the fixed vectors of `test_frame_codec` with the version.

## Timing

- Use wrap-safe deadlines within half the range of their timer type.
- A Beacon starts on the frame grid. The frame number advances at every grid
  point, also when the airtime limit defers the frame (ADR-069). Sign the
  Beacon before the point. A Client checks the grid before the signature.
- A new Gateway session stays silent for one period plus one slot guard
  (ADR-052).
- Calendar code uses `Roster::requestStart` and `Roster::grantStart`, because
  the Request SF differs between positions (ADR-070).
- A retry sends the same sealed bytes and packet identity in its slot.
- Carry the slot deadline through radio preparation and check it again
  before SET_TX. A skipped slot leaves the driver idle.
- Display work runs only in the quiet tail or between polls while a Client
  searches for a Beacon.
- The loop watchdog resets a board after 5 s without a loop pass. It starts
  at the end of setup, because RadioLib's detection of a silent radio takes
  longer (ERR-098). Keep every setup step bounded.
- `multiclient_protocol.h` asserts that one Client at 64 B and SF10 fits a
  frame. If it fails, find what made the reservation longer. A change of the
  calendar or a limit needs an ADR.

## SF policy

- A change of the DATA SF is a trial until a later Request confirms a
  delivery made with it. Release the extra airtime on rollback.
- A valid Request keeps the Client active, also when the Grant then fails
  (ERR-093). A slot that the Gateway did not listen to is no evidence of loss
  (ERR-050). RSSI does not trigger a change.
- The SNR thresholds and the Request-to-DATA offset are not calibrated. The
  default policy stays until field data support a change (ADR-058). Keep
  model decode thresholds independent of policy tuning.

Keep Algorithm 1 (selection) and 2 (Client delivery) in both READMEs,
[Algorithm 3](../en/SCHEDULED_LINK.md#adaptation-and-recovery) (SF rule) on
both protocol pages and their
[LaTeX source](../research/figures/adaptive-algorithm.tex) equal to the code.

## Code

- No allocation, `String`, blocking delay or unbounded parsing in a hot
  path. No SPI, logging or allocation in an ISR. Check return codes and
  lengths.
- Size a log line with `kLogLineBytes` and test its widest case. A line that
  does not fit is dropped whole (ERR-094).
- Do not patch third-party libraries or refactor without need.
- `tools/check_consistency.py` pins selected constants. Change it with its
  test, the pages and an ADR.
- Every source, test and tool file starts with
  `SPDX-License-Identifier: GPL-3.0-only`. Put no build path, time or random
  seed in the image (ADR-054).
