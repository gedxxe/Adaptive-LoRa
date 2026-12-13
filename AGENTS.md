# AGENTS.md — Adaptive-LoRa engineering contract

This contract applies to every person and AI agent that changes this
repository. [CLAUDE.md](CLAUDE.md) imports it, so Codex, Claude and any
other agent work from the same rules. The [agent guide](docs/agents/README.md)
holds the detail: the reading order, project context, current state,
repository map, role cards, templates, firmware rules, verification,
writing, orchestration and open work.

## Project

Adaptive-LoRa is an independent custom LoRa P2P research project, not
LoRaWAN. Research title: Adaptive TDMA Group Selection from Poll Outcomes
in Airtime-Constrained Single-Radio LoRa.
Energy monitoring is the application domain, not a protocol dependency.
The repository supports publication. Keep customer identities, private
systems and machine-specific paths out of it.

| Item | Current state |
|---|---|
| Release | Firmware `0.3.0-alpha.1`, role record schema 3 with a regional RF profile (schema 1 and 2 still read, never transmit), Arduino/C++17, `jgromes/RadioLib@7.8.1` |
| Boards | Two Heltec WiFi LoRa 32 V3.4 (ESP32-S3, SX1262), 902–928 MHz variant, stock monopoles. V3.2 schematic and Arduino V3 variant as references. Do not assume PSRAM. |
| Default build | `heltec_wifi_lora_32_V3_secure`, the only firmware image: wire v7, up to 128 registered Clients per Gateway served at most eight per 15 s frame in turn, SF9 control, DATA SF7–SF10, signed control and encrypted DATA |
| Build options | Compile-time options include the experimental FRESHNESS selector, ADR rules, fixed SF7, three SF experiments, application-only Clients and the loop watchdog. [Build options](docs/en/BUILD_OPTIONS.md). The wire v1, v2, v3, v5 and v6 comparison images remain in the tag `v0.2.0-alpha.7` (ADR-056). |
| Evidence | Software verified on the host, including all 128 registry positions in the soak. M0–M2 physical acceptance is IN PROGRESS. Radio timing and range are NOT MEASURED. [Results](docs/en/PROGRESS.md) · [Open work](docs/agents/BACKLOG.md) · [Current state](docs/agents/STATE.md) |

## Before editing

1. Inspect the workspace, `git status` and fetched remote refs. Preserve
   user work.
2. Follow the [reading order](docs/agents/README.md#reading-order) one
   page at a time before you plan or edit: this contract, the agent guide,
   [context](docs/agents/CONTEXT.md), [state](docs/agents/STATE.md),
   [repository map](docs/agents/REPO_MAP.md), your role card, the pages
   for your task, the latest record entries and the source. Do not start
   from a single source file or document.
3. The [build memory](docs/en/BUILD_MEMORY.md), [error log](docs/en/ERROR_LOG.md)
   and [decisions](docs/en/DECISIONS.md) are long append-only records.
   Read their latest entries, then search them for the modules, ERR and
   ADR numbers that touch your change.
4. English is canonical. Align the Chinese companion when a decision or
   operator procedure changes.

Earlier hardware audits, comparison formats and test plans are in the
[pinned documentation snapshot](docs/en/PROGRESS.md#past-work). The
[archived start prompt](docs/agents/archive/CODEX_START_PROMPT.md) is
history, not instructions.

## Roles

A role belongs to the session, not to the tool. Codex and Claude can each
work [solo](docs/agents/roles/SOLO.md), as the
[supervisor](docs/agents/roles/SUPERVISOR.md) who plans, audits,
integrates and writes the shared records, or as a
[worker](docs/agents/roles/WORKER.md) on one lane. Swap roles or agents
through the [handover procedure](docs/agents/ORCHESTRATION.md#swapping-roles-and-agents)
and keep [STATE](docs/agents/STATE.md) current, so the next agent starts
from the same facts.

## Bench and RF safety

- Before power, identify the board, RF variant and antenna connector,
  and connect a suitable 50-ohm antenna or load, also when the factory
  image is unknown. A saved role can start transmitting at boot.
- Use a stable regulated 5 V supply with at least 500 mA input
  capability. Measure the actual supply margin and current, and check
  battery polarity. Do not parallel regulators or back-power through
  GPIO.
- Radiated testing requires an authorized RF setup. 915.0 MHz is a
  provisional bench setting. Moxon fabrication, matching and gain are
  unmeasured.
- Start RF testing with one Gateway and one Client, then expand through
  eight Clients.

## Radio and protocol

- One radio time-shares control and DATA. It cannot receive several SFs
  at once.
- Keep the modulation in `include/radio_config.h`: BW125, CR4/5,
  preamble 8, explicit header, CRC, sync word 0x12. DATA uses SF7–SF10
  and control uses SF9; a Request uses SF10 when its roster position
  announces it (ADR-070). Beacons start on the session lattice (ADR-069).
  SF11 and SF12 stay host-model scenarios.
- The channel frequency and TX power are provisioned per network in the
  role record. The board profile `include/board_profile.h` bounds them
  (902–928 MHz variant, −9 to 22 dBm) and holds the pins, 140 mA SX1262
  PA OCP and 1 MHz SPI. The defaults are 915.0 MHz, provisional, and
  22 dBm. [Configuration](docs/en/CONFIGURATION.md)
- Every role record names a regional RF profile. Without a valid profile
  the radio stays off. Every transmission passes the airtime accountant.
  A regulatory limit needs its official source; an unverified one never
  permits transmission. [RF profiles](docs/en/RF_PROFILES.md)
- Keep fixed buffers, explicit little-endian serialization, the 28-byte
  header and the 96-byte inner frame limit. The security envelope can
  reach 237 B around the unchanged inner codec.
- Preserve the error classifications and the NVS keys and the blob
  layout of each schema. The role record is schema 3 and the firmware
  still reads schema 1 and 2 without writing them. A new schema needs an ADR, a
  migration test and the reference in the configuration page. The role
  and credential records live in the `alora_v7cfg` and
  `alora_sec` namespaces of the dedicated `alora_nvs` partition
  (ADR-053, ADR-057), and the session order in `alora_ses` (ADR-071).
  Changing a namespace or the partition needs an
  ADR, a migration path in the installer and an operator note.
- Use one release and one set of build options on every board in a run.
  Keep results from different option sets separate.
- A PHY or wire change needs a versioned agreement, a recovery path, a
  measured retune budget and an ADR.
- The firmware never falls back to a plaintext role and never logs
  credential or payload bytes. Keep routine firmware uploads separate
  from credential writes.
- Keep [Algorithm 1](README.md#algorithm-1-gateway-scheduling),
  [Algorithm 2](README.md#algorithm-2-client-delivery) and the
  [SF recovery listing](docs/en/SCHEDULED_LINK.md#adaptation-and-recovery)
  aligned with scheduling, authentication and ADR policy.

## Firmware code

- Use one firmware image. A valid credential record selects the Gateway
  or Client path. Missing, corrupt or incompatible configuration enters
  provisioning with application TX disabled. Never infer a role from
  identical hardware.
- Keep `src/main.cpp` a thin setup and loop delegate of about 15–40
  lines. Module ownership, timing and SF policy rules are in the
  [firmware rules](docs/agents/FIRMWARE.md).
- Keep application hot paths allocation-free. Avoid Arduino `String`,
  blocking delays, unbounded parsing, and SPI, logging or allocation in
  an ISR. Check return codes and lengths.
- Test the production modules through the existing seams. Never copy a
  state machine into a fake.
- Do not patch third-party libraries. Keep one radio adapter until
  another has a concrete reviewed need. Avoid factories,
  dependency-injection frameworks, speculative abstractions and
  unrelated refactoring.

Do not add Wi-Fi or backhaul, Modbus/RS485, databases or dashboards,
LoRaWAN/SX1302, OTA, multi-SF concurrent reception, battery features or
unrelated libraries.

## Evidence and records

- A compile, a native test, an analytical model, a simulation and a
  physical measurement are different evidence. Never call a simulation
  RF proof. Write unknown physical quantities as NOT MEASURED, NOT
  AVAILABLE or TBD. Never invent commands, outputs, versions or results.
- Before reporting a coding iteration complete, run the
  [verification matrix](docs/agents/VERIFY.md#verification-matrix) and
  check every exit code.
- Every coding or build iteration, including a failed one, appends to
  BUILD_MEMORY, refreshes PROGRESS, records errors and blocking warnings
  in ERROR_LOG, appends an ADR when a decision changes, updates
  CHANGELOG for release or behavior changes, and updates
  [STATE](docs/agents/STATE.md) and the backlog. Align the Chinese
  decisions and procedures. Save useful complete command output under
  `logs/`.
  [Records checklist](docs/agents/VERIFY.md#records)
- Preserve earlier iteration, error and ADR records and completed logs
  byte for byte. Append a correction note instead of rewriting evidence.
  Do not update old logs or historical results to match the current
  state. Redacting identities or paths in published records needs
  explicit authorization and retained private originals, and must
  preserve chronology and outcomes.
- Write like the existing documents: short declarative sentences, exact
  values with units, no promotional language.
  [Writing and claims](docs/agents/WRITING.md)

## Git and publication

- `main` is canonical. Start a scoped branch from fetched `origin/main`.
  Use the branch the task or workspace names, otherwise `codex/<topic>`
  or `claude/<topic>` for the agent doing the work.
- The owner requests publication by default for completed changes:
  commit and push the scoped branch, then merge its PR after review and
  the required checks pass. Follow any task-specific request to keep
  work local or leave the PR open. Leave a PR that changes this file or
  `docs/agents/` open for the owner's review unless the owner asks for it
  to be merged.
- Use a normal merge commit. Never force-push, rebase, squash or delete
  historical branches.
- When several agents share a task, follow
  [orchestration](docs/agents/ORCHESTRATION.md): one supervisor owns the
  shared records and numbering, and audits every worker branch before
  it merges.
- Publish sanitized project files only. Exclude caches, binaries,
  credentials, local configuration, private backups and unlicensed
  research PDFs. Preserve third-party license references.
  Project-authored code uses [GPL-3.0-only](LICENSE). Review the
  [third-party terms](THIRD_PARTY.md) before distributing firmware.
- PR #6 merged the V3.4 bench baseline at
  `541e2e8b985f7cd67ca4d1f1af323c46aed4333e`. PR #11 consolidated the
  manuals at `5ec1e7e6bf9839320cdd0ea6474b2b29d6d4980d`.
- The final report lists changed files and their roles, actual build and
  test evidence, behavior and compatibility, unresolved risks, physical
  checks performed, milestone state, next task and publication state.
  [Report checklist](docs/agents/VERIFY.md#final-report)
