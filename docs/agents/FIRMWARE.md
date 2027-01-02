# Firmware and protocol rules

Apply these rules with [AGENTS.md](../../AGENTS.md) when changing firmware or its tests. Use the [protocol specification](../en/SCHEDULED_LINK.md) for packet layouts and airtime equations.

## Builds

Build one image for both roles. Use `heltec_wifi_lora_32_V3_secure`
for Adaptive Mode and `heltec_rotation` for Rotation Mode. Rotation sets
`ADAPTIVE_LORA_ROTATION=1`. Use `native` for host tests.

### Add or change a build option

Validate the macro and pass its value from the caller into production code. Make the default explicit and report the mode through `FirmwareRuntime::status()`. Update [configuration](../en/CONFIGURATION.md#build-options) and the consistency checks. Verify the default and each new value through the caller in separate build folders. A new default, environment or mode needs an ADR.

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

- Keep the radio off and enter provisioning if a record is missing, corrupt or inconsistent. Runtime leaves credential installation, repair and generation to the provisioning tools.
- `config save` works before radio start and leaves credentials unread. On the next boot, mismatches in role, network or ID keep the radio off. The firmware also compares frequency, power, payload ceiling and RF profile for `AL08` credentials (TD11).
- Network IDs are 1 to 65535, node and Gateway IDs 1 to 65534. The Gateway's
  node ID equals the Gateway ID. A Client ID lies in the registry.
- `validateConfig` checks the role record. The provisioning tool applies the same limits and the consistency checker compares them.
- Write role record schema 3 and leave the record untouched at boot. Schemas 1 and 2 load with transmission disabled. A new field requires a new schema, a migration test and an ADR.
- `alora_nvs` holds the role (`alora_v7cfg`), the credentials (`alora_sec`)
  and the session order and Client boot counter (`alora_ses`). A migration path belongs in
  `tools/install_secure_nvs.py`.
- The Gateway can start a session only after saving the new session number, before its first Beacon. A Client saves its floor once per newer session, retrying a failed save in quiet time at most every 600 s. Reserve the high boot counter before the first Client TX and keep the anchor-loss count in RAM. Never write NVS per frame or packet.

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
  packet limit. Check Beacon size, positions that are unique in each frame, ACK entries and schedule
  before signing. DATA payload ceiling is at most 64 B.
- An ACK retires a record after sink acceptance, a known duplicate or permanent refusal. Match all attempts since the last heard Beacon before applying the new table. Require each unconfirmed attempt to have a tag echo. A Beacon can carry at most six.
- Seal at most one DATA per frame. `SpanAttempts` tracks up to 64 outcomes awaiting feedback, including attempts in reserved open slots. A tracked record can go out once between heard Beacons. The 65th attempt evicts the oldest, whose record can then go out again.
- The namespace `beacon_frame::v10` in `beacon_frame.*` contains the current wire v11 format and schedule. The rest of the file is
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

Select the DATA rate with `demand_schedule::Link` and `linkSf()`. Classify losses from authenticated DATA SNR, scheduled due misses and the boot number. The firmware passes `span_schedule::kLink`, which bounds the bias to −1 through +8 dB. Exclude RSSI and check that missed receive windows and empty queues do not count as proven losses. Keep model decoding thresholds independent of policy tuning. [SF rule](../en/SCHEDULED_LINK.md#adaptation-and-recovery)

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
