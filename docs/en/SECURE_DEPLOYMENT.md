# Secure deployment

[Home](../../README.md) · [Threat model](THREAT_MODEL.md) · [Security policy](../../SECURITY.md) · [Field test](BENCH_RUNBOOK.md) · [简体中文](../zh-CN/SECURE_DEPLOYMENT.md)

A checklist for an operator who installs a network of release
`0.3.0-alpha.1`, schedule revision 3. Each step names what to record.
The [threat model](THREAT_MODEL.md) explains why each step exists and
what stays unprotected. The project claims no conformity with IEC 62443
or any other standard.

## Before provisioning

1. Build every board's firmware from one commit with
   `pio run -e heltec_wifi_lora_32_V3_secure`. Record the commit, the
   `PLATFORM:` line (`Espressif 32 (55.3.311)`) and the SHA-256 of
   `firmware.bin`. Builds of one commit with this toolchain are identical
   (ADR-054).
2. Check the [dependency inventory](../../SECURITY.md#dependency-security-inventory)
   against the advisories of each dependency.
3. Prepare an offline host for credentials. Keep its output directories
   on encrypted storage outside the repository, readable only by the
   operator.

## Generate a credential generation

1. First network: `python tools/secure_provision.py --bin --out NEW_DIR
   --profile PROFILE.json`. Each run creates a new directory and a new
   generation; it refuses an existing directory.
2. Rotation or revocation: add `--previous OLD_DIR`. The new
   `generation.json` names the old generation as an ancestor and keeps its
   revocations. Revoke with `--revoke ID`. Lift a revocation only with
   `--reinstate ID`, on purpose.
3. Record the `generation` value of `generation.json`. Its first eight
   hex digits are the tag that every board reports.
4. Never copy key material, images or manifests into the repository,
   a ticket or a chat.

## Install

1. Upload the firmware to the board first.
2. `python tools/install_secure_nvs.py --port COMx --image NEW_DIR/client-N.bin`
   checks the chip, the partition table, `app0`, the chip's protection
   state, the image digest in `generation.json`, the generation on the
   board and the Gateway's revocations. Add `--apply` after the checks
   pass, and `--replace` when the board already holds NVS data.
3. Do not use `--allow-unrelated`, `--allow-reinstate` or
   `--legacy-image` without a written reason in the run record.
4. Install every Client before the Gateway's first session where
   possible: a Client that has never confirmed a session answers replayed
   Beacons of any session, with backoff (RR3).

## Check every board

Run `status` and save the output.

| Field | Expect |
|---|---|
| `SECURE_PROFILE` `schedule_version` | `3` on every board |
| `SECURE_PROFILE` `generation` | The first eight hex digits of the manifest's `generation` |
| `SECURE_PROFILE` `session` | Gateway: increases by one at every reset |
| `SECURE_PROFILE` `session_floor` | Client: the Gateway's session after the first exchange; kept across a Client reset |
| `RF_PROFILE` | `tx_allowed=1` and the site's profile |
| Logs | No key or payload bytes; `V3_DROP` reasons only |

## Operate

- Keep boards in enclosures without access to the USB port. With flash
  encryption off, anyone with the port can read every key (RR1).
- Watch `V3_DROP` with `stale_beacon` or `beacon_off_lattice`, the
  Client display `SESS HOLD`, and `auth_drops` in the `DELIVERY` and
  `SECURITY_TIMING` lines. A rise means
  replays or a misconfigured board.
- Treat a lost or stolen board as compromised: generate a new
  generation that revokes it and install it on every remaining board.

## Reinstall a Gateway of a live generation

A Gateway that loses `alora_ses`, for example after `--replace`, would
restart its sessions at 1, below the Clients' floors, and every Client
would refuse it (ADR-071).

1. Read `session_floor` on every Client and take the highest value N.
2. Generate the Gateway image with `--gateway-session-floor N`, or
   generate a new generation for the whole network.
3. Install it and check that the Gateway reports `session` above N.

## Decommission a board

1. Remove the board's Client ID from service with a new generation that
   revokes it (above), unless the whole network retires.
2. Erase the whole flash: `pio run -e heltec_wifi_lora_32_V3_secure -t erase --upload-port COMx`.
   This removes the firmware, `alora_nvs`, the default `nvs` and the
   `coredump` partition, which can hold stack contents (RR2).
3. Read back the three data partitions and check that every byte is
   `0xFF`:
   `python -m esptool --chip esp32s3 --port COMx read-flash 0x670000 0x5000 alora_nvs.bin`,
   then `0x9000 0x5000` and `0x7F0000 0x10000`. Delete the read-back
   files after the check.
4. Delete the board's images from the offline host once no generation in
   service uses them.

## Hardware security features

Secure Boot, flash encryption, NVS encryption, JTAG disable and secure
download mode are supported by the ESP32-S3 and off in this build
([platform table](THREAT_MODEL.md#esp32-s3-platform-security)). Each one
burns eFuses and cannot be undone. Enable none of them on a project board
without the owner's written decision. Trial them first on a sacrificial
board, with a recovery plan for USB reprovisioning, and record the result
as a new ADR.

## Acceptance on the boards

Record each check with its log. Until then the matching requirement stays
NOT VERIFIED on hardware.

1. Every board reports the expected `schedule_version`, `generation`,
   `session` and `session_floor` (table above).
2. Reset the Gateway three times: `session` increases by one each time
   and the Clients follow. Reset a Client: its `session_floor` stays.
3. With a second radio, record a Beacon and replay it 1 s and 6 s later:
   the Client logs `V3_DROP` and sends no Request at the replay time.
4. Run 24 h with eight Clients and record the largest `rx_us_max` of
   `SECURITY_TIMING` on each Client; it must stay below the 300 ms
   verification allowance.
5. Try to install an image of an older generation and an image that
   registers a revoked Client: the installer refuses both.
6. Decommission one board and keep the read-back check.
