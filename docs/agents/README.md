# Agent guide

Read [AGENTS.md](../../AGENTS.md) first.

## Reading order

1. [The system](#the-system) on this page.
2. The row of your task below. Its route names the files and the checks.
3. Before you change something: the table and your item in [STATE](STATE.md),
   and your part in [ROLES](ROLES.md).
4. The source and tests that you change.

Look up a term in the [glossary](#glossary), a file, its test or the copies of a
fact in [REPO_MAP](REPO_MAP.md), commands, records and writing rules in
[VERIFY](VERIFY.md). Of a long page read only the linked section.

## Tasks

| Task | Read | Change and check |
|---|---|---|
| Question about the results | [Which mode to use](../research/README.md#which-mode-to-use), [results against the method](../research/README.md#results-against-the-method) | Give the evidence class, scenarios and exceptions of its [claim](../research/CLAIMS.md). On air every answer is NOT MEASURED. |
| Firmware or protocol | [FIRMWARE](FIRMWARE.md), [protocol](../en/SCHEDULED_LINK.md) | The ADR and ERR numbers named in the code |
| Retry or ACK bitmap | [FIRMWARE](FIRMWARE.md), [slot times](../en/SCHEDULED_LINK.md#schedule-timing) | `retryMask()` and `Plan` in `src/common/protocol/multiclient_protocol.*`, `gatewayData()`, `processClientFeedback()` and `acceptFeedback()` in `src/app/multiclient_link.cpp`. `test_secure_link`, `test_rotation`. The host models call `retryMask()` too. |
| Frame timing constant | [Slot times](../en/SCHEDULED_LINK.md#schedule-timing), [their origin](../en/RF_PROFILES.md#timing-budget), [rules](FIRMWARE.md#timing) | [Route](#change-a-frame-timing-constant) |
| Serial log line | [Code rules](FIRMWARE.md#code) | `git grep NAME` with the event name finds the formatter in `src/`, the pages and the readers: `tools/capture_join.py`, `bench_acceptance.py`, `adr_shadow.py`, with their tests and `tools/fixtures/`. Widest case: `test_recovery`, `test_serial_logger`. |
| Payload size, report interval or another setting | [Route](#change-a-setting-or-its-default) | |
| Build option | [Rules](FIRMWARE.md#add-or-change-a-build-option), [options](../en/CONFIGURATION.md#build-options) in both languages | The macro default, its caller, `FirmwareRuntime::status()` |
| Group selection in the firmware | [Section 5 of the report](../research/README.md#5-group-selection) | `src/common/protocol/freshness_scheduler.*`, `MulticlientLink::nextGroup()`. `test_scheduler`, `test_rotation`, `tools/freshness_model.*`, [Algorithm 1](../research/figures/adaptive-algorithm.tex) |
| Group selection in the model only | [Route](#add-a-selection-rule-to-the-model) | |
| SF policy | [Adaptation](../en/SCHEDULED_LINK.md#adaptation-and-recovery) | `src/app/adr_policy.*`. `test_adr_policy`, `tools/adr_sim.py` |
| Security, provisioning | [Wire v7](../en/SCHEDULED_LINK.md#secure-wire-v7), [threat model](../en/THREAT_MODEL.md), [provisioning](../en/BENCH_RUNBOOK.md#provision-a-new-network) | `src/app/secure_link.*`, `tools/secure_provision.py`, `tools/install_secure_nvs.py` |
| Integration | [Payload interface](../en/SCHEDULED_LINK.md#integration), [operations](../en/OPERATIONS.md#connect-an-application) | `src/app/esp32_firmware.h`, `test_runtime`, `test_delivery` |
| Test with two boards | [Route](#prepare-a-test-with-two-boards) | |
| Another bench or field test | Its [item](STATE.md#on-boards), [runbook](../en/BENCH_RUNBOOK.md), [procedures](../en/EXPERIMENT_PROCEDURES.md) | [What each board check must show](../en/ERROR_LOG.md#fixed-on-the-host-not-yet-checked-on-a-board) |
| Repeat a result | [Retained runs](../research/EXPERIMENTS.md#from-the-retained-runs) with command and expected output | Change no file. Write to `.pio/`. |
| Correct a number in the report | [Route](#correct-a-number-in-the-report) | |
| Paper, experiments | [Report](../research/README.md), [reproduction](../research/EXPERIMENTS.md) | [Writing rules](VERIFY.md#writing-and-claims) |
| New fault | The row of its part, then the [entry form](../en/ERROR_LOG.md#entry-form) | A failing test before the fix, the next number in [STATE](STATE.md) |
| Close an error | The [rules](../en/ERROR_LOG.md#rules). `git grep ERR-NNN docs` finds its rows and entry. | The check that proves the fix, with its log |
| Documents | [Writing rules](VERIFY.md#writing-and-claims) | The Chinese page, `tools/check_consistency.py` |
| Release | [Route](#make-a-release) | |

### Change a setting or its default

For one network change no code: set the field in its
[deployment profile](../en/CONFIGURATION.md#deployment-profiles) and give every
board a new credential generation.

A new default needs an ADR, because records and results use the old one. For
the payload:

1. `kDefaultPayloadCeiling` in `include/project_config.h`, at least
   `kSyntheticSampleBytes` and at most 64 B.
2. The value in `APPROVED_SETTINGS` of `tools/check_consistency.py` and in its
   test. Then correct what the checker names until it passes.
3. By hand the prose that says "32 B": both READMEs, protocol page, RF
   profiles, runbook, report. Recorded model runs stay results for 32 B.
4. `python -m tools.figures.draw`. An assertion stops it until `frame()` in
   `tools/figures/draw.py` fits: it draws three SF7 Clients at 32 B.
5. The [verification matrix](VERIFY.md#verification-matrix).

### Change a frame timing constant

Every board of a network must agree, so this needs an ADR and a new
`kScheduleVersion`.

1. The constant in `src/common/protocol/multiclient_protocol.h` or
   `secure_wire.h`. Most others derive from it.
2. The pinned value and what the checker names, as in step 2 above: slot
   tables, capacity model and tables, launch limits of the scorer.
3. By hand: the timing budget in RF profiles, the constants in
   [Configuration](../en/CONFIGURATION.md#compile-time-parameters), the
   [P3 limits](../en/EXPERIMENT_PROCEDURES.md#p3-check-slot-timing) and
   `tools/test_selector_port.py`.
4. Steps 4 and 5 above. Recorded model runs keep the old calendar.

### Add a selection rule to the model

Use the engine in `tools/experiments/engine/`, not `tools/freshness_model.cpp`,
which holds only the grid with fixed SFs. No firmware file changes.

1. `scenario.h`: a value in `Access` and a row in `kAccessPolicies` with its
   class.
2. `lora_experiment.cpp`: the score in `choose()`, and the rule in `ranked()`.
   Without the second it runs as Freshness Mode, without a message.
3. The name in `ACCESS_POLICIES` of `tools/experiments/config.py`, a row in
   the [engine reference](../../tools/experiments/engine/README.md#policies)
   and its class in `tools/test_experiment_engine.py`.
4. Copy the nearest plan in `tools/experiments/configs/`, with `ROTATION`,
   `FRESHNESS` and the new rule. Write hypothesis and rejection criterion into
   the [study plans](../../tools/experiments/configs/STUDY_PLANS.md) and commit
   both before the first run. Use new seeds.
5. Run, first with `--dry-run`, and compare:

   ```sh
   python -m tools.experiments.runner tools/experiments/configs/PLAN.json --out .pio/exp/PLAN --jobs 2
   python -m tools.experiments.contrasts .pio/exp/PLAN --a LEGACY/NEW_RULE --b LEGACY/ROTATION
   python -m unittest discover -s tools -p "test_experiment_*.py"
   ```

### Correct a number in the report

1. [Repeat it](../research/EXPERIMENTS.md#from-the-retained-runs) from the
   recorded rows. That result is right, not the page. If a log itself is wrong,
   add a new one and a dated correction.
2. `git grep -nF "VALUE" -- "*.md" "*.json" "*.tex" tools` finds the copies.
   Search rounded forms too.
3. Edit `tools/experiments/claims.json`, never CLAIMS.md, then run
   `python -m tools.experiments.claims`.
4. Check:

   ```sh
   python -m unittest discover -s tools -p "test_experiment_report_tables.py"
   python tools/scheduler_comparison.py --check
   python -m tools.experiments.claims --check
   python tools/check_consistency.py
   ```

### Prepare a test with two boards

First the pair test (B1): does a sample arrive? Then the conformance test (B14):
does the board choose the groups that the host code predicts? Neither shows
that data are younger.

1. The owner confirms site and profile (B8) and handles the boards.
2. Pair test: [runbook](../en/BENCH_RUNBOOK.md) from "Before powering a board"
   to "Confirm delivery". An agent can prepare the build and check the profile.
3. Conformance test: [design](../en/EXPERIMENT_PROCEDURES.md#two-board-conformance-test).
4. Copy the [run record](../../logs/test/RUN_RECORD_TEMPLATE.md) and write the
   expected serial lines and the pass criterion before the run.

### Make a release

The owner decides on a release.

1. Set the version in `VERSION` and `kFirmwareVersion` in
   `include/project_config.h`. The checker names every page with the old one.
2. Date the Unreleased part of the [changelog](../../CHANGELOG.md), compare
   [readiness](../en/ASSURANCE.md#readiness), run the
   [verification matrix](VERIFY.md#verification-matrix) and merge.
3. Wait for CI and nightly on that commit of `main`, then follow
   [CI](../en/CI.md#release) for the tag.

## Which source is right

When two texts disagree, the higher row is right. Correct the other one.

1. Behavior, constants and limits: `src/`, `include/`, `platformio.ini`,
   `partitions.csv`.
2. Recorded results: `logs/`.
3. Current pages, with [STATE](STATE.md) for the open work.
4. Records: [decisions](../en/DECISIONS.md), [error log](../en/ERROR_LOG.md),
   [build memory](../en/BUILD_MEMORY.md). Search them for one number.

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

If all registered Clients fit in one frame, both modes poll all of them. Only
the option for Gateway duty pricing can choose fewer.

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
| Frame grid | The start times first Beacon + n × 15 s of one Gateway session. `lattice` in code and logs. |
| Registry, position | The Client IDs that a Gateway serves, at most 128; the index of a Client in that list |
| Group | The Clients that one Beacon names, at most eight and at 32 B at most three. `Roster` in code, roster on the protocol page. |
| Poll | One sent Beacon that names a given Client. The SF policy counts polls, not seconds. |
| Poll gap, delivery gap | Sent frames between two polls of a Client; time between two of its accepted DATA |
| Sweep | One pass of Rotation Mode over the whole registry |
| Session, floor | One Gateway start to the next, with an increasing saved number; the highest number that a Client has confirmed |
| Receipt | The last acknowledged frame that a Client reports in its Request |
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

No result has the class `BENCH`, `FIELD` or `HIL`, an automated bench.
