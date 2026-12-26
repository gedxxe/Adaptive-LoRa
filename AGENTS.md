# AGENTS.md: rules for contributors

These rules apply to every person and AI agent that changes this repository.
[CLAUDE.md](CLAUDE.md) imports them. The [agent guide](docs/agents/README.md)
explains the system, the terms and each part.

Adaptive-LoRa is research firmware and tooling for polling over one custom
LoRa channel. It is not LoRaWAN. The study compares Adaptive-LoRa (Freshness
Mode) with Adaptive-LoRa (Rotation Mode). The repository is public.

| Item | Current state |
|---|---|
| Release | Firmware `0.3.0-alpha.1`, wire v7, schedule revision 4, role record schema 3 |
| Boards | Heltec WiFi LoRa 32 V3.4 (ESP32-S3, SX1262), 902–928 MHz variant, dipole antennas of unmeasured gain |
| Default build | `heltec_wifi_lora_32_V3_secure`, Rotation Mode |
| Freshness Mode | `heltec_freshness`, experimental |
| Evidence | Host tests and models only. Radio timing and range are NOT MEASURED. [Status](docs/en/ASSURANCE.md#status) |

## Before editing

1. Look at `git status` and the fetched remote. Leave work that is not yours.
2. Follow the [reading order](docs/agents/README.md#reading-order) before you
   plan or edit. Do not start from one source file or page.
3. Source code and current pages win over a record. Text at an old commit or
   behind a permanent link is history.
4. Take a role: supervisor, worker or single agent. Nobody accepts a change
   on the word of its author. [Roles](docs/agents/ROLES.md)

## Boards and RF

The owner handles the boards, credentials, site and RF profile. Do not flash,
provision or transmit unless the owner asks for it on an identified board.

- Before power, identify the board, RF variant and antenna connector, and
  connect a suitable 50-ohm antenna or load, also when the image is unknown.
  A saved role can transmit at boot.
- Use a regulated 5 V supply with at least 500 mA. Measure voltage and
  current. Check battery polarity. Do not parallel regulators or feed power
  through GPIO.
- Radiated tests need an authorized RF setup. 915.0 MHz is a provisional
  bench setting. Start with one Gateway and one Client, then up to eight
  Clients.
- The radio stays off without a valid regional profile. A limit needs its
  official source. An unverified limit never permits transmission.
  [RF profiles](docs/en/RF_PROFILES.md)
- Every transmission passes `RadioDriver::transmit` and the airtime account.
- No eFuse write on any board: no Secure Boot, flash encryption,
  anti-rollback or JTAG disable. Do not script or propose it (ADR-074).

## Firmware

The [firmware rules](docs/agents/FIRMWARE.md) apply in full. These prevent the
worst damage:

- One radio cannot receive two SFs at once. Control uses SF9, DATA SF7 to
  SF10, a Request the SF that the Beacon announces.
- Keep the modulation, header, frame limits, error classes, NVS keys and
  record layouts. A PHY, wire, schema or partition change needs an ADR, a
  version, a migration or recovery path and an operator note.
- Never infer a role from the hardware. A missing or invalid record keeps the
  radio off. Never fall back to a plaintext role.
- Never log credential or payload bytes. Keep a firmware upload separate from
  a credential write.
- No allocation, `String`, blocking delay or unbounded parsing in a hot path.
  No SPI, logging or allocation in an ISR. Check return codes and lengths.
- Keep `src/main.cpp` a thin delegate. Test the firmware classes through the
  existing test interfaces. Never copy a state machine into a fake.
- Do not patch third-party libraries. Do not add anything from the
  [excluded scope](docs/agents/README.md#scope).

## Evidence and records

- A compile, a host test, a model and a measurement are different evidence.
  Never call a simulation RF proof. Write unknown physical quantities as NOT
  MEASURED. Never invent a command, output, version or result.
- Before you report a coding iteration complete, run the
  [verification matrix](docs/agents/VERIFY.md#verification-matrix) and check
  every exit code.
- Every iteration, also a failed one, updates the
  [records](docs/agents/VERIFY.md#records) and [STATE](docs/agents/STATE.md).
- Never change a recorded result, a completed log or an old outcome. Correct
  it with a note that names it.
- State a fact once and link to it. Extend a page before you add one. Remove
  what is no longer true. The English page is the reference; update the Chinese
  page when an operator procedure changes.
  [Writing rules](docs/agents/VERIFY.md#writing-and-claims)

## Git and publication

- Start a branch `<agent>/<topic>` from fetched `origin/main`, or use the one
  that the task names.
- The owner asks for publication of completed changes by default: commit, push,
  and merge the pull request after review and passed checks. A request to keep
  work local or open wins. Leave a pull request that changes this file or
  `docs/agents/` open for the owner's review unless the owner asks for its
  merge.
- Merge with a merge commit. Never force-push, rebase, squash or delete
  historical branches.
- Never publish credentials, local configuration, private backups, field
  captures, device numbers, names of people, customers or sites, private
  systems, workstation paths, binaries, caches or research PDFs without a
  licence.
- Project code is [GPL-3.0-only](LICENSE). Keep license references. Read the
  [third-party terms](THIRD_PARTY.md) before you distribute firmware.
- End with the [final report](docs/agents/VERIFY.md#final-report): changes,
  commands with results, compatibility, risks, physical checks, milestone,
  next task, publication state.
