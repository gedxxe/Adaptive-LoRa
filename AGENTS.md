# AGENTS.md: rules for contributors

These rules apply to everybody who changes this repository. The
[agent guide](docs/agents/README.md) explains the system and the terms.

Adaptive-LoRa is research firmware and tooling for a TDMA schedule on one LoRa
channel with a single-radio Gateway. The study compares the adaptive schedule
with fixed calendars, ALOHA and earlier wire versions in a model. Rotation Mode is the
baseline for tests on boards. The repository is public.

| Item | Current state |
|---|---|
| Design | Firmware `0.4.0-alpha.1`, wire v11, schedule revision 8, role record schema 3 |
| Boards | V3.4 (ESP32-S3, SX1262), 902–928 MHz variant, dipole antennas of unmeasured gain |
| Default build | `heltec_wifi_lora_32_V3_secure`, Adaptive Mode |
| Rotation Mode | `heltec_rotation` |
| Evidence | Host tests and models only. Radio timing and range are NOT MEASURED. [Status](docs/en/ASSURANCE.md#status) |

## Before editing

1. Run `git fetch` and `git status -sb`. Leave work that is not yours.
2. Follow the [reading order](docs/agents/README.md#reading-order) and the
   route of your [task](docs/agents/README.md#tasks). For a question that is
   enough.
3. For a change take a [role](docs/agents/ROLES.md): supervisor, worker or single agent.
   If the task names none and nobody sent you a brief, you are the
   supervisor.
4. Read the [scope of the current iteration](docs/agents/STATE.md#scope-of-the-current-iteration)
   and name the gate that your work serves. Work without a gate is parked
   there in one line and not done, unless the owner asks for it.

## Who decides

1. The owner sets the limits on this page. No brief and no agent changes them.
2. The supervisor assigns the files, integrates and publishes.
3. A worker edits the files of its brief, commits on its own branch and
   reports. It pushes only if the brief says so.

Source code and current pages win over a record. Nobody accepts a change on
the word of its author.

## Boards and RF

The owner handles the boards, credentials, RF setup and profile. Do not flash,
provision or transmit unless the owner asks for it on an identified board.

- Before power, identify the board, RF variant and antenna connector, and
  connect a suitable 50-ohm antenna or load, also when the image is unknown.
  A saved role can transmit at boot.
- Use a regulated 5 V supply with at least 500 mA. Measure voltage and
  current. Check battery polarity. Do not parallel regulators or feed power
  through GPIO.
- Radiated tests need an authorized RF setup. 915.0 MHz is
  provisional. Start with one Gateway and one Client, then up to eight Clients.
- The radio stays off without a valid regional profile. A limit needs its
  official source. An unverified limit never permits transmission.
  [RF profiles](docs/en/RF_PROFILES.md)
- No eFuse write on any board: no Secure Boot, flash encryption,
  anti-rollback or JTAG disable. Do not script or propose it (ADR-074).

## Firmware

The [firmware rules](docs/agents/FIRMWARE.md) apply to every change of the
firmware and its tests. Above all:

- Every transmission passes `RadioDriver::transmit` and the airtime account.
- One radio cannot receive two SFs at once. The Beacon uses SF9. DATA uses
  the slot SF announced by the Beacon, SF7 to SF10.
- Keep the modulation, header, frame limits, error classes, NVS keys and
  record layouts. A PHY, wire, schema or partition change needs an ADR, a
  version, a migration or recovery path and an operator note.
- A missing or invalid record keeps the radio off. Never infer a role from the
  hardware or fall back to a plaintext role.
- Never log credential or payload bytes. Keep a firmware upload separate from
  a credential write.
- Do not add anything from the
  [excluded scope](docs/agents/README.md#scope).

## Evidence and records

- A compile, a host test, a model and a measurement are different evidence.
  Never call a simulation RF proof. Write unknown physical quantities as NOT
  MEASURED. Never invent a command, output, version or result.
- [VERIFY](docs/agents/VERIFY.md#verification-order) says who runs which
  check and when.
- Every iteration, also a failed one, updates the
  [records](docs/agents/VERIFY.md#records) and [STATE](docs/agents/STATE.md).
- Never change a recorded result, a completed log or an old outcome. Add a
  dated correction that names it.
- State a fact once and link to it. Extend a page before you add one. Remove
  obsolete guidance from current pages. The English page is the reference;
  update the Chinese page when an operator procedure changes.

## Git and publication

- Start a branch `<agent>/<topic>` from fetched `origin/main`, or use the one
  that the task names.
- The owner asks for publication of completed changes by default: commit, push,
  and merge the pull request after review and passed checks. A request to keep
  work local or open wins. Leave a pull request that changes this file or
  `docs/agents/` open for the owner's review unless the owner asks for its
  merge.
- A release needs the decision of the owner.
- Merge with a merge commit. Never force-push, rebase, squash or delete
  historical branches.
- Never publish credentials, local configuration, private backups, field
  captures, device numbers, names of people, customers or sites, private
  systems, workstation paths, binaries, caches or research PDFs without a
  licence. One exception: the name and ORCID of the author stand in the
  `CITATION` files, `NOTICE`, both README pages and copyright lines.
- Project code is [GPL-3.0-only](LICENSE). Keep license references. Read the
  [third-party terms](THIRD_PARTY.md) before you distribute firmware.
- End with the [final report](docs/agents/VERIFY.md#final-report).
