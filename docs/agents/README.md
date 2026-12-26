# Agent guide

Working instructions for every agent and engineer who changes this
repository. The rules that prevent damage are in
[AGENTS.md](../../AGENTS.md). This folder holds the detail.

## Reading order

Read these before you plan or edit. Do not start from a source file.

| Step | Read | You then know |
|---:|---|---|
| 1 | [AGENTS.md](../../AGENTS.md), then this page | The rules, the system, the two modes, the terms |
| 2 | [STATE.md](STATE.md) | Release, record numbers, work in flight, open work |
| 3 | [REPO_MAP.md](REPO_MAP.md) | Which files and tests own the part you will touch |
| 4 | [ROLES.md](ROLES.md) | What you own as supervisor, worker or single agent |
| 5 | The row for your task below | The rules of that part |
| 6 | The source and tests you will change | The behavior before the change |

| Task | Read | Also check |
|---|---|---|
| Firmware or protocol | [FIRMWARE.md](FIRMWARE.md), [protocol](../en/SCHEDULED_LINK.md) | The ADR and ERR numbers named in the code |
| Group selection | [Research report](../research/README.md), `src/common/protocol/freshness_scheduler.*`, `test/test_scheduler/`, `test/test_rotation/` | `tools/freshness_model.*`, Algorithm 1 in both READMEs, its [LaTeX source](../research/figures/adaptive-algorithm.tex) |
| SF policy | [Adaptation and recovery](../en/SCHEDULED_LINK.md#adaptation-and-recovery), `src/app/adr_policy.*`, `test/test_adr_policy/` | [Build options](../en/CONFIGURATION.md), `tools/adr_sim.py` |
| Security and provisioning | [Wire v7](../en/SCHEDULED_LINK.md#secure-wire-v7), [threat model](../en/THREAT_MODEL.md), `src/app/secure_link.*` | [Provisioning](../en/BENCH_RUNBOOK.md#provision-a-new-network), `tools/secure_provision.py`, `tools/install_secure_nvs.py` |
| Integration into an application | [Payload interface](../en/SCHEDULED_LINK.md#integration), [operations](../en/OPERATIONS.md) | `src/app/esp32_firmware.h`, `test/test_runtime/`, `test/test_delivery/` |
| Bench or field work | [Bench runbook](../en/BENCH_RUNBOOK.md), [experiment procedures](../en/EXPERIMENT_PROCEDURES.md) | [Run record](../../logs/test/RUN_RECORD_TEMPLATE.md), `tools/capture_bench.py`, `tools/bench_acceptance.py` |
| Paper text or experiments | [Research report](../research/README.md), [reproduction](../research/EXPERIMENTS.md), [claims](../research/CLAIMS.md) | [Writing rules](VERIFY.md#writing-and-claims), [references](../references/README.md) |
| Documents | [Writing rules](VERIFY.md#writing-and-claims), the page and its Chinese companion | `tools/check_consistency.py` |
| Release | [VERIFY.md](VERIFY.md), [CI](../en/CI.md), [readiness](../en/ASSURANCE.md#readiness) | `VERSION`, `include/project_config.h`, both READMEs, [STATE](STATE.md) |

## Which source is right

When two texts disagree, the higher row is right. Correct the other one.

1. Behavior, constants and limits: `src/`, `include/`, `platformio.ini`,
   `partitions.csv`.
2. Recorded results: the files in `logs/`.
3. Current pages: [protocol](../en/SCHEDULED_LINK.md),
   [research report](../research/README.md),
   [assurance](../en/ASSURANCE.md), [STATE](STATE.md).
4. Records: [decisions](../en/DECISIONS.md),
   [error log](../en/ERROR_LOG.md), [build memory](../en/BUILD_MEMORY.md).
   They explain why a rule exists. Search them for one ADR or ERR number.
   Do not read them from start to end.

Text at an old commit, in a tag or behind a permanent link describes that
commit, not the current state.

## The system

One Gateway polls up to 128 registered Clients over one LoRa channel. All
boards are Heltec WiFi LoRa 32 V3.4 (ESP32-S3, SX1262) and run the same
firmware image. A valid credential record selects the Gateway or Client
role. The protocol is a custom point-to-point protocol, not LoRaWAN. It
carries opaque payloads; energy monitoring is the application domain.

The research asks which Clients one half-duplex Gateway should poll
together under an airtime budget when it does not know which of them hold
new data. [Research questions](../research/README.md)

### One frame

1. The Gateway sends a signed Beacon at SF9. It lists the Clients of this
   frame, their payload ceilings and their Request SF.
2. Each listed Client with a pending sample sends a Request in its own
   slot, at SF9 or SF10.
3. The Gateway sends one signed Grant with an exact DATA slot and a DATA SF
   (SF7 to SF10) for each Client that asked.
4. Each granted Client sends encrypted DATA. The Gateway answers with a
   signed ACK bitmap and a retry mask. Three retry rounds follow, each with
   at most four slots, so a sample has at most four attempts in a frame.
5. The Gateway reviews the result of each Client and adjusts its next DATA
   SF. A changed SF is a trial until a later Request confirms a delivery
   made with it.

The frame lasts 15 s. The radio does one thing at a time.
[Frame figure](../research/figures/adaptive-frame.svg)

### The two modes

Only the Gateway chooses the group of a frame. Everything else is the same
in both modes: radio, packets, calendar, security, SF adaptation, airtime
limits and Client behavior.

| | Rotation Mode | Freshness Mode |
|---|---|---|
| Name in code and serial output | `ROTATION` | `FRESHNESS` |
| Build | `heltec_wifi_lora_32_V3_secure`, the default | `heltec_freshness` |
| Rule | The next Clients in registry order | Overdue Clients first, then the Clients with the largest index, an estimated decrease of squared information age |
| Status | Default and baseline | Experimental, off by default until the comparison on air (B13) |

Clients that all fit in one frame are polled every frame in both modes.

### Scope

Do not add Wi-Fi or another backhaul, Modbus/RS485, databases, dashboards,
LoRaWAN, SX1302 concentrators, OTA updates, reception of several SFs at
once, battery features or unrelated libraries. An application connects
through the [payload interface](../en/SCHEDULED_LINK.md#integration).

## Glossary

Gateway, Client, Beacon, Request, Grant, DATA and ACK bitmap are
capitalized protocol terms on every page.

| Term | Meaning |
|---|---|
| Frame | The 15 s TDMA period that starts with a Beacon. `superframe` in some code names. |
| Frame grid | The start times first Beacon + n × 15 s of one Gateway session. `lattice` in code and test names. |
| Sent frame | A frame whose Beacon was sent in time |
| Registry | All Client IDs that a Gateway serves, at most 128, from the credential record |
| Position | The index of a Client in the registry |
| Group | The Clients that one Beacon names, at most eight. `Roster` is this list in the Beacon and in code. |
| Poll | One sent Beacon that names a given Client. The SF policy counts polls, not seconds. |
| Poll gap, delivery gap | Sent frames between two polls of a Client; time between two accepted DATA of a Client |
| Sweep | One pass of Rotation Mode over the whole registry |
| Session | The time from one Gateway start to the next. Its number increases and is saved before the first Beacon. |
| Session floor | The highest session number that a Client has confirmed. It refuses Beacons with a lower one. |
| Boot ID | A random 32-bit number that a Client chooses at start |
| Control SF, DATA SF | SF9 for Beacon, Grant and bitmaps; SF7 to SF10 for DATA |
| Trial | A temporary DATA SF that waits for a confirmed delivery |
| Receipt | The last acknowledged frame that a Client reports in its Request |
| Slot guard | 160 ms in each slot for software and radio timing |
| Accepted, stored | The receive callback took the sample; the sample is in durable storage |
| Airtime account | The rolling sum of transmit time that each transmission must fit. `AirtimeAccountant` in code. |
| Wire version | Byte 2 of the 28-byte header, now 7 |
| Schedule revision | Header field for the calendar rules, now 4. Boards with another value refuse each other. |
| Long-run test | A seeded host test over hundreds of frames, `soak` in code and test names |
| `alora_nvs` | The NVS partition of the role and credential records. The Arduino core never formats it. |

## Evidence

Every result has one type of evidence, called its class. Never present one class
as another.

| Class | Source |
|---|---|
| `ANALYTICAL` | A formula, computed with the production airtime functions |
| `MODEL` | A simulation with a modeled channel |
| `HOST_SM` | The production state machines on a PC over a fake radio |
| `BENCH` | A measurement on boards at the bench, with a saved log |
| `FIELD` | A measurement at a site, with a saved log |

There is no `BENCH` or `FIELD` result for the current firmware. Physical
quantities are NOT MEASURED. [Status](../en/ASSURANCE.md#status)

`python tools/check_consistency.py` fails if a page of this folder is not
linked here or if [STATE](STATE.md) disagrees with the source or the
records.
