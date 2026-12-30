# Firmware and protocol rules

These rules add to [AGENTS.md](../../AGENTS.md). Wire layouts and airtime
equations are on the [protocol page](../en/SCHEDULED_LINK.md).

## Builds

Build one image for both roles. Use `heltec_wifi_lora_32_V3_secure`
for Adaptive Mode and `heltec_rotation` for Rotation Mode. Rotation sets
`ADAPTIVE_LORA_ROTATION=1`. Use `native` for host tests.

### Add or change a build option

Keep the default explicit, validate the macro and pass the option from its
caller to the production code. Report the mode through
`FirmwareRuntime::status()`. Update [configuration](../en/CONFIGURATION.md#build-options)
and the consistency checks. Verify the default and each new value through
the caller, in separate build folders. Get an ADR for a new default,
environment or mode.

## Board and PHY

- The boards are V3.4, 902–928 MHz variant. Use the V3.2 schematic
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
  and the session order and Client boot counter (`alora_ses`). A migration path belongs in
  `tools/install_secure_nvs.py`.
- The Gateway saves its next session number before its first Beacon and
  starts no session if it cannot. A Client saves its session floor once per
  newer session, and tries a failed save again at most every 600 s in quiet time. Reserve the high boot counter before the first Client TX.
  Keep the anchor-loss count in RAM. Never write NVS per frame or per packet.

## Modules

`main.cpp` stays a thin delegate. `RadioDriver` alone owns radio state,
deadlines and errors. [File table](REPO_MAP.md#firmware)

- Includes point down the layers config, protocol, settings, radio,
  diagnostics, app, entry. SDK headers stay in the adapters and
  `Esp32Firmware` (ADR-064). `tools/test_architecture.py` checks this.
- Add no path to SET_TX beside `RadioDriver::transmit`.
- The restart hold and the radio restarts stay separate from the SF policy.
- `adr_policy.*`, `freshness_scheduler.*` and most of `multiclient_protocol.*` are the
  wire-v7 baseline of the engine. Never include the first two in the firmware (ADR-111).
- Keep protocol code free of MCU, backhaul, database and UI code. Test the
  production classes through the existing test interfaces. Never copy a state
  machine into a fake.

## Wire

- Use fixed buffers, little-endian fields, the 28 B header and the 237 B
  packet limit. Check Beacon size, positions that are unique in each frame, ACK entries and calendar
  before signing. DATA payload ceiling is at most 64 B.
- An ACK retires a record after sink acceptance, a known duplicate or
  permanent refusal. Match every attempt since the last heard Beacon before
  using the new table. Require a tag echo for each
  unconfirmed attempt. A Beacon has room for at most six.
- Seal at most one DATA for each frame. The Client keeps up to 64 outcomes
  pending feedback in `SpanAttempts`, including attempts in reserved slots. Send a record at most once between two heard Beacons as long as its attempt is tracked. A 65th attempt drops the oldest one, and its record can go out again.
- The namespace `beacon_frame::v10` in `beacon_frame.*` contains the current wire v11 format and calendar. The rest of the file is
  wire v8, a reference of the engine, and shared parts such as `slotUs()`. For a wire change
  update the fixed vectors and refusal tests of `test_beacon_frame_v9`.

## Timing

- Use wrap-safe deadlines within half the timer range.
- Start Beacons on the frame grid of 7.5 s, never before the last span ends. Advance the frame number across
  all grid points. Advance the selection turn only for a sent Beacon.
- Use `v10::frameSlots()`, `spanSlotUs()` and `openStartUs()` for the slots of a frame, and
  `v10::validCalendar()` to check a table.
  Check the launch deadline again after radio setup and cryptography.
  A missed slot is skipped. A later slot uses its own frame identity.
- Take the ACK snapshot after the last slot of the span and reserve time for signature
  and retune. Keep display work in quiet time. Keep startup work bounded.
- After restart, honor the [hold and airtime rules](../en/SCHEDULED_LINK.md#frame-grid).
  A timing change needs host tests and [bench verification](../en/EXPERIMENT_PROCEDURES.md#p3-check-slot-timing).

## SF policy

Use `demand_schedule::Link` and `linkSf()` for DATA rate selection. Use
authenticated DATA SNR, scheduled due misses and the boot number to classify
losses. The firmware passes `span_schedule::kLink`, whose bias is bounded to −1 through +8 dB. Keep RSSI out of the policy. Check that a missed receive window or
empty queue is not counted as proven loss. Keep model decoding thresholds
independent of policy tuning. [SF rule](../en/SCHEDULED_LINK.md#adaptation-and-recovery)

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
