# AGENTS.md: rules for contributors

These rules apply to everyone changing this public repository. Adaptive-LoRa studies TDMA over one LoRa channel with a single-radio Gateway. The model compares Adaptive Mode with static TDMA, ALOHA and earlier wire versions. Rotation Mode is the board-test baseline. [Agent guide](docs/agents/README.md)

| Item | Current state |
|---|---|
| Design | Firmware `0.4.0-alpha.1`, wire v11, schedule revision 8, role record schema 3 |
| Boards | V3.4 (ESP32-S3, SX1262), 902–928 MHz variant, dipole antennas of unmeasured gain |
| Default build | `heltec_wifi_lora_32_V3_secure`, Adaptive Mode |
| Rotation Mode | `heltec_rotation` |
| Evidence | Host tests, models and close-range runs with one pair. Radio timing at the antenna and range are NOT MEASURED. [Status](docs/en/ASSURANCE.md#status) |

## Before editing

1. Run `git fetch` and `git status -sb`. Preserve other people's work.
2. Follow the [reading order](docs/agents/README.md#reading-order) and [task route](docs/agents/README.md#tasks). For a question, stop here.
3. Take a [role](docs/agents/ROLES.md). If the task names no role and you have no brief, you supervise.
4. Read the [current scope](docs/agents/STATE.md#scope-of-the-current-iteration) and name the gate your work serves. Park work without a gate in one line unless the owner requests it.

## Who decides

The owner sets the limits on this page. The supervisor assigns files, integrates and publishes. A worker edits the files in its brief, commits on its own branch, reports, and pushes only if the brief says so. Source and current pages take precedence over records. Every change needs review beyond its author's report.

## Boards and RF

The owner handles boards, credentials, RF setup and profiles. Flash, provision or transmit only when the owner asks for it on an identified board.

- Before power, identify the board, RF variant and antenna connector. Attach a suitable 50-ohm antenna or load even if the image is unknown, because a saved role can transmit at boot.
- Use a regulated 5 V supply rated for at least 500 mA. Measure voltage and current, check battery polarity, and never parallel regulators or feed power through GPIO.
- Radiated tests require an authorized RF setup. 915.0 MHz is provisional. Start with one Gateway and one Client, then test up to eight Clients.
- Keep the radio off without a valid regional profile. Every limit needs an official source. Transmit only under verified limits. [RF profiles](docs/en/RF_PROFILES.md)
- Never write an eFuse or script or propose Secure Boot, flash encryption, anti-rollback or JTAG disable (ADR-074).

## Firmware

Follow the [firmware rules](docs/agents/FIRMWARE.md) for changes to firmware and its tests.

- Route every transmission through `RadioDriver::transmit` and the airtime account.
- One radio receives at one SF at a time. The Beacon uses SF9 and DATA uses its announced slot SF, SF7 to SF10.
- Preserve modulation, headers, frame limits, error classes, NVS keys and record layouts. Any PHY, wire, schema or partition change requires an ADR, a version, a migration or recovery path and an operator note.
- Keep the radio off when its record is missing or invalid. Never infer a role from hardware or fall back to a plaintext role.
- Keep firmware uploads separate from credential writes. Never log credential or payload bytes.
- Follow the [scope exclusions](docs/agents/README.md#scope).

## Evidence and records

- Distinguish builds, host tests, models and measurements. RF proof requires measurements. Keep unknown physical quantities marked NOT MEASURED and report only commands, output, versions and results you verified.
- Follow the [verification order](docs/agents/VERIFY.md#verification-order). Update the [records](docs/agents/VERIFY.md#records) and [STATE](docs/agents/STATE.md) for every iteration, including a failed one.
- Preserve recorded results, completed logs and old outcomes. Correct them by adding a dated note that names the original.
- State each fact once and link to it. Extend existing pages before adding new ones and remove obsolete guidance. Use English as the reference and update the Chinese page when an operator procedure changes.

## Git and publication

- Use the branch named in the task or start `<agent>/<topic>` from fetched `origin/main`.
- By default, commit and push completed work and merge the pull request after review and passed checks. Honor a request to keep work local or open. Leave changes to this file or `docs/agents/` open for the owner unless asked to merge.
- Use a merge commit. Never force-push, rebase, squash or delete historical branches. Only the owner decides on a release.
- Never publish credentials, local configuration, private backups, field captures, device numbers, names of people, customers or sites, private systems, workstation paths, binaries, caches or research PDFs without a licence. The author's name and ORCID belong in the `CITATION` files, `NOTICE`, both README pages and copyright lines.
- Preserve license references. Project code is [GPL-3.0-only](LICENSE). Read the [third-party terms](THIRD_PARTY.md) before distributing firmware.
- End with the [final report](docs/agents/VERIFY.md#final-report).
