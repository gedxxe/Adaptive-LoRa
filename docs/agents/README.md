# Agent guide

Read [AGENTS.md](../../AGENTS.md) first, then follow the order below.

## Reading order

1. [AGENTS.md](../../AGENTS.md), then this page: rules, system, terms.
2. [STATE.md](STATE.md): release, record numbers, work in flight, open work.
3. [REPO_MAP.md](REPO_MAP.md): files and tests of the part you will touch.
4. [ROLES.md](ROLES.md): what you own as supervisor, worker or single agent.
5. The row for your task below.
6. The source and tests you will change.

| Task | Read | Also check |
|---|---|---|
| Firmware or protocol | [FIRMWARE](FIRMWARE.md), [protocol](../en/SCHEDULED_LINK.md) | The ADR and ERR numbers named in the code |
| Retry or ACK bitmap | [FIRMWARE](FIRMWARE.md), [slot times](../en/SCHEDULED_LINK.md#schedule-timing), `retryMask()` and `Plan` in `src/common/protocol/multiclient_protocol.*`, `gatewayData()`, `processClientFeedback()` and `acceptFeedback()` in `src/app/multiclient_link.cpp` | `test_secure_link`, `test_rotation`. The host models call `retryMask()` too. |
| Build option | [Rules](FIRMWARE.md#add-or-change-a-build-option), [options](../en/CONFIGURATION.md#build-options) in both languages | The macro default, its caller, `FirmwareRuntime::status()` |
| Rule of the group selection | [Research report](../research/README.md), `src/common/protocol/freshness_scheduler.*`, `MulticlientLink::nextGroup()` | `test_scheduler`, `test_rotation`, `tools/freshness_model.*`, [Algorithm 1](../research/figures/adaptive-algorithm.tex) |
| SF policy | [Adaptation](../en/SCHEDULED_LINK.md#adaptation-and-recovery), `src/app/adr_policy.*` | `test_adr_policy`, `tools/adr_sim.py` |
| Security, provisioning | [Wire v7](../en/SCHEDULED_LINK.md#secure-wire-v7), [threat model](../en/THREAT_MODEL.md), `src/app/secure_link.*` | [Provisioning](../en/BENCH_RUNBOOK.md#provision-a-new-network), `tools/secure_provision.py`, `tools/install_secure_nvs.py` |
| Integration | [Payload interface](../en/SCHEDULED_LINK.md#integration), [operations](../en/OPERATIONS.md) | `src/app/esp32_firmware.h`, `test_runtime`, `test_delivery` |
| Bench or field | [Bench items](STATE.md#on-boards), [bench runbook](../en/BENCH_RUNBOOK.md). For timing, comparison and instruments also the [procedures](../en/EXPERIMENT_PROCEDURES.md) | [What each board check must show](../en/ERROR_LOG.md#fixed-on-the-host-not-yet-checked-on-a-board), [run record](../../logs/test/RUN_RECORD_TEMPLATE.md) |
| Paper, experiments | [Report](../research/README.md), [reproduction](../research/EXPERIMENTS.md), [claims](../research/CLAIMS.md) | [Writing rules](VERIFY.md#writing-and-claims) |
| Any fault | The row of its part, then [records](VERIFY.md#records) and the [entry form](../en/ERROR_LOG.md#entry-form) | A failing test before the fix, the next number in [STATE](STATE.md) |
| Documents | [Writing rules](VERIFY.md#writing-and-claims) | The Chinese page, `tools/check_consistency.py` |
| Release | [CI](../en/CI.md#release), [readiness](../en/ASSURANCE.md#readiness) | `VERSION`, `include/project_config.h`, both READMEs |

## Which source is right

When two texts disagree, the higher row is right. Correct the other one.

1. Behavior, constants and limits: `src/`, `include/`, `platformio.ini`,
   `partitions.csv`.
2. Recorded results: `logs/`.
3. Current pages, with [STATE](STATE.md) for the open work.
4. Records: [decisions](../en/DECISIONS.md), [error log](../en/ERROR_LOG.md),
   [build memory](../en/BUILD_MEMORY.md). Search them for one number. Do not
   read them from start to end.

A page at a fixed commit or tag describes that commit only.

## The system

One Gateway polls up to 128 registered Clients over one LoRa channel. All
boards run the same image. A credential record selects the role.

One frame:

1. The Gateway sends a signed Beacon at SF9 with the Clients of this frame,
   their payload ceilings and their Request SF.
2. Each listed Client with a pending sample sends a Request in its slot, at
   SF9 or SF10.
3. The Gateway sends one signed Grant with a DATA slot and a DATA SF (SF7 to
   SF10) for each Client that asked.
4. Each granted Client sends encrypted DATA. The Gateway answers with a
   signed ACK bitmap and a retry mask. Three retry rounds follow with at most
   four slots each, so a sample has at most four attempts.
5. The Gateway adjusts the next DATA SF of each Client. A changed SF is a
   trial until a later Request confirms a delivery made with it.

[Frame figure](../research/figures/adaptive-frame.svg)

### The two modes

Only the Gateway chooses the group of a frame. Radio, packets, calendar,
security, SF adaptation, airtime limits and Client behavior are the same.

| | Rotation Mode | Freshness Mode |
|---|---|---|
| Token | `ROTATION` | `FRESHNESS` |
| Build | `heltec_wifi_lora_32_V3_secure`, the default | `heltec_freshness` |
| Rule | The next Clients in registry order | Overdue Clients first, then the largest index, an estimated decrease of squared information age |
| Status | Baseline | Experimental until the comparison on air (B13) |

If all registered Clients fit in one frame, every sent Beacon names all of
them in both modes. The option for Gateway duty pricing can choose fewer.

### Scope

Do not add Wi-Fi or another backhaul, Modbus/RS485, databases, dashboards,
LoRaWAN, SX1302 concentrators, OTA updates, reception of several SFs at
once, battery features or unrelated libraries. An application connects
through the [payload interface](../en/SCHEDULED_LINK.md#integration).

## Glossary

| Term | Meaning |
|---|---|
| Frame | A 15 s calendar period. `superframe` in some code names. |
| Sent frame | A frame whose Beacon was completed in time |
| Frame grid | The start times first Beacon + n × 15 s of one Gateway session. `lattice` in code. |
| Registry, position | The Client IDs that a Gateway serves, at most 128; the index of a Client in that list |
| Group | The Clients that one Beacon names, at most eight. `Roster` in code. |
| Poll | One sent Beacon that names a given Client. The SF policy counts polls, not seconds. |
| Poll gap | Sent frames between two polls of a Client |
| Delivery gap | Time between two accepted DATA of a Client |
| Sweep | One pass of Rotation Mode over the whole registry |
| Session, floor | One Gateway start to the next, with an increasing saved number; the highest number that a Client has confirmed |
| Receipt | The last acknowledged frame that a Client reports in its Request |
| Slot guard | 160 ms in each slot for software and radio timing |
| Accepted | The Gateway application took the sample. An ACK means this. |
| Stored | The application wrote the sample to durable storage |
| Schedule revision | Header field for the calendar rules. Boards with another value refuse each other. |
| Long-run test | A seeded host test over many frames, `soak` in code |

## Evidence

Every result has one class. Never present one class as another.

| Class | Source |
|---|---|
| `ANALYTICAL` | A formula, computed with the production airtime functions |
| `MODEL` | A simulation with a modeled channel |
| `HOST_SM` | The production state machines on a PC over a fake radio |
| `BENCH` | A measurement on boards at the bench, with a saved log |
| `FIELD` | A measurement at a site, with a saved log |

The experiment tools also accept `HIL`, boards in an automated test bench. No
result has the class `HIL`, `BENCH` or `FIELD`.
