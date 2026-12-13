# Secure deployment

[Home](../../README.md) · [Threat model](THREAT_MODEL.md) · [Security policy](../../SECURITY.md) · [Field test](BENCH_RUNBOOK.md) · [简体中文](../zh-CN/SECURE_DEPLOYMENT.md)

A checklist for an operator who installs a network of release
`0.3.0-alpha.1`, schedule revision 4. Each step names what to record.
The [threat model](THREAT_MODEL.md) explains why each step exists and
what stays unprotected. The project claims no conformity with IEC 62443
or any other standard.

## Before provisioning

1. Build every board's firmware from one commit with
   `pio run -e heltec_wifi_lora_32_V3_secure`. Record the commit, the
   `PLATFORM:` line (`Espressif 32 (55.3.311)`) and the SHA-256 of
   `firmware.bin`. Record the build options and host OS. The ELF digest
   embedded in `firmware.bin` can differ between Linux and Windows builds
   of the same commit (ERR-116). [Toolchain setup](../agents/VERIFY.md#prerequisites)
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
   revocations. Add IDs to the profile's `revoke` list. The `--revoke ID`
   flag is for the command-line settings route without `--profile`.
   To lift a revocation on purpose, remove the ID from the profile list
   and pass `--reinstate ID` with `--previous`.
3. Record the `generation` value of `generation.json`. Its first eight
   hex digits are the tag that every board reports. The manifest's
   `network_profile` gives the frequency, TX power, payload ceiling and
   regional profile ID bound into each credential record.
4. Never copy key material, images or manifests into the repository,
   a ticket or a chat.

## Install

1. Connect one board at a time and upload the selected build. Use the
   observed port and close any serial monitor. [Bench setup](BENCH_RUNBOOK.md#flash-the-firmware)
2. `python tools/install_secure_nvs.py --port COMx --image NEW_DIR/client-N.bin`
   checks the chip, the partition table, `app0`, the chip's protection
   state, the image digest and network profile in `generation.json`, the
   generation on the board and the Gateway's revocations. Use
   `gateway-N.bin` for the Gateway. Add `--build-dir` when the matching `firmware.bin` and
   `partitions.bin` are outside `.pio/build/heltec_wifi_lora_32_V3_secure`.
   Use the same arguments for both runs. Include `--replace` during
   checks and installation when deliberately replacing the installed
   generation. After the checks pass, rerun with `--apply`. Even the
   check-only run opens a real port. On a host without a board use
   `python tools/install_secure_nvs.py --help` and
   `python -m unittest discover -s tools -p test_secure_provision.py -v`.
3. Document deliberate use of `--allow-unrelated`, `--allow-reinstate`,
   `--allow-identity-change` or `--legacy-image` in the run record.
   The installer blocks a lower Gateway counter for the same identity.
   It also blocks a lower Client floor for the same generation or the
   same Gateway signing key. Preserve ambiguous bytes after an interrupted
   write and resolve them offline before retrying.
4. Install every Client before the Gateway's first session where
   possible: a Client that has never confirmed a session answers replayed
   Beacons of any session, with backoff (RR3).

### Select the installer Python

The installer imports esptool from the active PlatformIO core's
`packages/tool-esptoolpy` directory. In a standalone project venv, its
Python dependencies can be absent. Use the pioarduino Python prepared
by the ESP32 build for the installer and the bundled `esptool.py`. In
PowerShell, confirm it answers before connecting a board:

```powershell
$pioCore = if ($env:PLATFORMIO_CORE_DIR) { $env:PLATFORMIO_CORE_DIR } else { Join-Path $env:USERPROFILE '.platformio' }
$espPython = Join-Path $pioCore 'penv/Scripts/python.exe'
$espTool = Join-Path $pioCore 'packages/tool-esptoolpy/esptool.py'
& $espPython $espTool --help
& $espPython tools/install_secure_nvs.py --help
```

Substitute `& $espPython` for `python` in the installer commands. On
Linux the pioarduino interpreter is under `penv/bin/python` in the active
core. Keep using the project Python for the generator and Python suites.

## Check every board

Run `status` and save the output.

| Field | Expect |
|---|---|
| `SECURE_PROFILE` `schedule_version` | `4` on every board |
| `SECURE_PROFILE` `generation` | The first eight hex digits of the manifest's `generation` |
| `SECURE_PROFILE` `profile_binding` | `bound` for a newly provisioned generation. An older credential reports `legacy` and logs `legacy_unbound_profile` at boot. |
| `SECURE_PROFILE` `session` | Gateway: increases by one when it starts a new session with its saved counter |
| `SECURE_PROFILE` `session_floor` | Client: the Gateway's session after a matching Grant; kept across a Client reset after a successful save |
| `RF_PROFILE` | `tx_allowed=1` and the site's profile |
| Logs | `V3_DROP` reports reasons and frame metadata when present. Keep key and payload bytes out of the run record. |

## Operate

- Keep boards in enclosures without access to the USB port. With flash
  encryption off, anyone with the port can read every key (RR1).
- Watch `V3_DROP` with `stale_beacon` or `beacon_off_lattice`, the
  Client display `SESS HOLD`, and `auth_drops` in the `DELIVERY` and
  `SECURITY_TIMING` lines. A rise calls for checking the generation,
  network IDs and recent session changes on both ends.
- Treat a lost or stolen board as compromised: generate a new
  generation that revokes it and install it on every remaining board.

## Re-provision the network profile

1. Take the network out of service. If only one board reports
   `security_profile_mismatch`, check its manifest and the network's
   generation. Reinstall that board's correct image from the active
   generation with `--replace` if the network profile is unchanged. Check
   its status and delivery before returning it to service.
2. To change frequency, TX power, payload ceiling or regional profile ID,
   update `PROFILE.json` and generate images with
   `python tools/secure_provision.py --bin --out NEW_DIR --profile PROFILE.json --previous OLD_DIR`.
   Use the current generation as `OLD_DIR` to retain revocations. Follow
   the [session recovery procedure](#recover-a-gateway-session) if the
   new Gateway must start above a recorded session floor. Use either
   manifest format as a parent when upgrading legacy credentials. If the
   old generation predates manifests, enter its known revocations in
   `PROFILE.json` and generate without `--previous`. Record why this
   replacement needs `--allow-unrelated`.
3. Upload firmware that supports `AL08` on every board. Install each
   board's image from `NEW_DIR` with `--replace`. Check `status` for the
   expected generation, `profile_binding=bound` and the expected RF
   settings. Verify one delivered and acknowledged sample before returning
   the network to service.

## Recover a Gateway session

For a firmware-only reinstall, keep `alora_nvs` intact. It holds the
Gateway counter at `alora_ses/gateway` and each Client's floor at
`alora_ses/floor`. A Gateway whose counter is lost starts its sessions
at 1. Any Client with a higher floor refuses its Beacons (ADR-071).

When the Gateway's NVS must be replaced, rotate the entire network from
the current generation with `--previous OLD_DIR`. Every generator run
creates new keys. To carry a session-number lower bound into the new
generation, read `session_floor` on all active Clients, take the maximum
`N`, and add `--gateway-session-floor N` to that generation command.
Check that the Gateway's new `session` is above `N`. Install that
generation on every active board. [Replace or revoke credentials](BENCH_RUNBOOK.md#replace-or-revoke-credentials)

## Migrate or roll back firmware

1. Take the network out of service. Record the current and target
   commits, their firmware hashes, wire and schedule versions, NVS
   layouts and the stored role schema. Save the current provisioning
   profile and generation privately. Attach an RF load or use an
   isolated conducted setup before powering any board with an unknown
   or older image.
2. Upgrade with the current build on every board. For old wire-v7
   credentials in the default `nvs`, use the migration route only if
   you intend to carry forward those credentials and the default
   partition is intact. Schema 1 and 2 records stage their settings and
   report `rf_profile_missing`. Save validated schema 3 on each migrated
   board, or install a new generation for the whole network. Choose a
   new generation if an old record or credential is missing. Verify
   schedule revision 4, the profile, and one delivered and acknowledged
   sample before returning the network to service.
   [Migration and schema upgrade](BENCH_RUNBOOK.md#migrate-a-board-provisioned-before-030)
3. Before a firmware-only rollback, drain and verify the Client FIFO
   with compatible peers. Retain the partition table and both NVS regions.
   Follow the [delivery mode rollback](CONFIGURATION.md#delivery-mode).
   Verify that the target accepts the
   installed role schema and credentials and uses the same NVS layout
   and session-order records. Build and upload from the target checkout
   to every board. Keep `alora_nvs` intact. Use the target firmware's
   status and delivery checks before returning the network to service.
   A target that accepts only `AL07` refuses an installed `AL08` record.
   Use the isolated-bench procedure below for an incompatible rollback.
4. A target that reads only schema 1 or 2 cannot use a schema 3 role.
   A target that looks in default `nvs` may pick up stale pre-migration
   credentials on its first boot. Keep an incompatible rollback on an
   isolated bench. After saving the settings needed to recover, use
   the [whole-flash erase and read-back procedure](#decommission-a-board)
   for each board that will be rebuilt, then build, upload and generate
   fresh bench credentials using that checkout's setup guide and
   installer. The current `--from-default-nvs` is a one-way copy into
   an unused `alora_nvs`. A byte-identical copy needs no write. Use a
   generated image and the lineage checks to replace an installed
   generation. Use the target installer for its own layout. Keep
   releases without regional airtime enforcement on the isolated bench.
5. To return that bench set to this release, rebuild the current image,
   provision all boards with a fresh schema 3 generation carrying the
   saved revocations and check every board again. Keep old flash
   snapshots out of the recovery procedure. A raw restore can revive
   revoked keys and roll back a session counter or floor.

### Remove an existing core dump on upgrade

The current firmware suppresses new SDK core dumps. An upgrade leaves
bytes written by an older image in flash. After uploading the protected
image to a board that ran older firmware, verify its current partition
table, then erase the entire 64 KiB `coredump` region at `0x7F0000`
before returning it to service. Use the verified port and the esptool
interpreter above. Check both exit codes and confirm every byte read
back is `0xFF` using a private working directory.

```powershell
& $espPython $espTool --chip esp32s3 --port COMx erase-region 0x7F0000 0x10000
& $espPython $espTool --chip esp32s3 --port COMx read-flash 0x7F0000 0x10000 coredump.bin
python -c "from pathlib import Path; raise SystemExit(Path('coredump.bin').read_bytes() != bytes([255]) * 0x10000)"
```

Keep the check result and delete the read-back file. An older rollback
image can write new dumps. Apply this step again after re-upgrading.

## Decommission a board

1. Remove the board's Client ID from service with a new generation that
   revokes it (above), unless the whole network retires.
2. Erase the whole flash: `pio run -e heltec_wifi_lora_32_V3_secure -t erase --upload-port COMx`.
   This removes the firmware, `alora_nvs`, the default `nvs` and the
   `alora_fifo` records and the `coredump` partition, which can hold stack contents (RR2).
3. Read back the four data regions of the current 8 MB layout into a
   private directory outside the checkout. Use the esptool interpreter
   above and replace `COMx` with the verified port. Check every exit code.

   ```powershell
   & $espPython $espTool --chip esp32s3 --port COMx read-flash 0x670000 0x5000 alora_nvs.bin
   & $espPython $espTool --chip esp32s3 --port COMx read-flash 0x9000 0x5000 nvs.bin
   & $espPython $espTool --chip esp32s3 --port COMx read-flash 0x680000 0x40000 alora_fifo.bin
   & $espPython $espTool --chip esp32s3 --port COMx read-flash 0x7F0000 0x10000 coredump.bin
   python -c "from pathlib import Path; files = {'alora_nvs.bin': 0x5000, 'nvs.bin': 0x5000, 'alora_fifo.bin': 0x40000, 'coredump.bin': 0x10000}; raise SystemExit(any(Path(name).read_bytes() != bytes([255]) * size for name, size in files.items()))"
   ```

   The last command passes only when all four files have the expected
   size and every byte is `0xFF`. Keep the check result and delete the
   read-back files. Use the target's partition map for any additional
   data regions of a different layout.
4. Delete the board's images from the offline host once no generation in
   service uses them.

## Hardware security features

Secure Boot, flash encryption, NVS encryption, JTAG disable and secure
download mode are supported by the ESP32-S3 and off in this build
([platform table](THREAT_MODEL.md#esp32-s3-platform-security)). Each one
burns eFuses and cannot be undone. The owner decided that none of them is
enabled during research, on any board (ADR-074). Keep boards in
enclosures without USB access instead, and erase the whole flash when a
board leaves service.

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
