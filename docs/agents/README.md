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
| Question about the results | [Results](../research/README.md#9-results), [threats to validity](../research/README.md#12-threats-to-validity) | Give the evidence class, scenarios and exceptions of its [claim](../research/CLAIMS.md). On air every answer is NOT MEASURED. |
| Firmware or protocol | [FIRMWARE](FIRMWARE.md), [protocol](../en/SCHEDULED_LINK.md) | The ADR and ERR numbers named in the code |
| DATA or ACK | [FIRMWARE](FIRMWARE.md), [slot times](../en/SCHEDULED_LINK.md#schedule-timing) | `beacon_frame.h`, `MulticlientLink::receiveData()`, `acceptFeedback()` and `DataAttempt::acknowledged()`. Check `test_wire_v8_pair` and `test_wire_v8_security`. |
| Frame timing constant | [Slot times](../en/SCHEDULED_LINK.md#schedule-timing), [their origin](../en/RF_PROFILES.md#timing-budget), [rules](FIRMWARE.md#timing) | [Route](#change-a-frame-timing-constant) |
| Serial log line | [Code rules](FIRMWARE.md#code) | `git grep NAME` with the event name finds the formatter in `src/`, the pages and the readers: `tools/capture_join.py`, `bench_acceptance.py`, `adr_shadow.py`, with their tests and `tools/fixtures/`. Widest case: `test_recovery`, `test_serial_logger`. |
| Payload size, report interval or another setting | [Route](#change-a-setting-or-its-default) | |
| Build option | [Rules](FIRMWARE.md#add-or-change-a-build-option), [options](../en/CONFIGURATION.md#build-options) in both languages | The macro default, its caller, `FirmwareRuntime::status()` |
| Slot selection in firmware | [Scheduler](../en/SCHEDULED_LINK.md#slot-selection) | `demand_schedule.h`, `MulticlientLink::selectRoster()`, `test_beacon_frame` and `test_wire_v8_pair`. |
| Slot selection in the model only | [Route](#add-a-selection-rule-to-the-model) | |
| SF policy | [Adaptation](../en/SCHEDULED_LINK.md#adaptation-and-recovery) | `src/common/protocol/demand_schedule.h`, `test_beacon_frame` |
| Security, provisioning | [Wire v9](../en/SCHEDULED_LINK.md#secure-wire-v9), [threat model](../en/THREAT_MODEL.md), [provisioning](../en/BENCH_RUNBOOK.md#provision-a-new-network) | `src/app/secure_link.*`, `tools/secure_provision.py`, `tools/install_secure_nvs.py` |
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
4. `python -m tools.figures.draw`. An assertion stops it until the frame in
   the figure source fits the new calendar.
5. The [verification matrix](VERIFY.md#verification-matrix).

### Change a frame timing constant

Every board of a network must agree, so this needs an ADR and a new
`kScheduleVersion`.

1. The constant in `src/common/protocol/beacon_frame.h` or its PHY and crypto inputs. Most others derive from it.
   The slot guard is `kDataSlotGuardUs`: change one of its parts. `kSlotGuardUs` is
   the guard of wire v7. It still sets the hold after a restart and, by half, the
   80 ms receive window of `receiveWindow()`, not the slot length. An input in
   `multiclient_protocol.h` or `secure_wire.h` also changes the wire-v7 baseline of the model.
2. Checker pins, `tools/model_beacon_frame.py` with its test and the scorer launch
   limits. Then correct what the checker names until it passes.
3. By hand, because the checker does not read each part of a sum: the timing text of
   `SCHEDULED_LINK.md`, `CONFIGURATION.md` and `RF_PROFILES.md` in both languages, equation 2 and the
   example frame of the [report](../research/README.md),
   [P3 limits](../en/EXPERIMENT_PROCEDURES.md#p3-check-slot-timing), B3 in
   [STATE](STATE.md) and TD12 in [ASSURANCE](../en/ASSURANCE.md#known-gaps).
4. Steps 4 and 5 above. Recorded model runs keep the old calendar.

### Add a selection rule to the model

The wire-v8 study is `tools/v8_study.py`. The JSON plans in `tools/experiments/configs/`
and their runner know only the rules of wire v7. Keep the rule local to the model.

1. `tools/experiments/engine/scenario.h`: a value in `Access` and a row in
   `kAccessPolicies` with its class.
2. `lora_experiment.cpp`: allow the rule for `frame_format=v8`. Its order of the Clients
   goes to `v8_schedule.inc`.
3. A row in the [engine reference](../../tools/experiments/engine/README.md#policies)
   and a test in `tools/test_experiment_engine.py`.
4. `tools/v8_study.py`: a row in `ARMS` with access rule, SF policy and `V8`. The
   scenarios are in `CELLS`. For a held-out run write hypothesis, margin and rejection
   criterion into its docstring, set unused numbers in `SEEDS`, and commit both before the
   first run. Update `tools/test_v8_study.py`.
5. Build the engine as in its [reference](../../tools/experiments/engine/README.md#command-line).
   Run the test seeds, then without `--test-seeds` the study, and compare the arms in `report.txt`:

   ```sh
   python -m tools.v8_study .pio/engine/lora_experiment --out .pio/exp/v8-test --jobs 2 --test-seeds
   python -m unittest discover -s tools -p "test_experiment_engine.py"
   python -m unittest discover -s tools -p "test_v8_study.py"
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
   python -m tools.experiments.claims --check
   python tools/check_consistency.py
   ```

### Prepare a test with two boards

First the pair test (B1): does a sample arrive? Then the conformance test (B14):
does the board choose the slots that the host code chooses, and how many of them go
to the one live Client in each mode?

1. The owner confirms RF setup and profile (B8) and handles the boards.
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

When two texts disagree, the higher row is right. Correct the other one. A
wrong log stays and gets a [dated correction](VERIFY.md#records).

1. Behavior, constants and limits: `src/`, `include/`, `platformio.ini`,
   `partitions.csv`.
2. Recorded results: `logs/`.
3. Current pages, with [STATE](STATE.md) for the open work.
4. Records: [decisions](../en/DECISIONS.md), [error log](../en/ERROR_LOG.md),
   [build memory](../en/BUILD_MEMORY.md). Search them for one number.

## The system

One Gateway polls up to 128 registered Clients over one LoRa channel. All
boards run the same image. A credential record selects the role.

The Gateway sends a signed Beacon at SF9 with up to 32 DATA slots
and the ACK for the last sent frame. Each Client with a record sends
encrypted DATA at the SF listed for its slot. The Gateway paces Beacons
under the airtime rules. The Client accepts an ACK only for the matching
attempt and requires an echo while its boot is unconfirmed.

### The two modes

Adaptive Mode is the default in `heltec_wifi_lora_32_V3_secure`.
Rotation Mode (`heltec_rotation`) fills slots in registry order. See
[selection and SF](../en/SCHEDULED_LINK.md#slot-selection).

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
| Roster | Unique registry positions assigned slots in one Beacon, at most 32. |
| Poll | One sent Beacon that names a given Client. The SF policy counts polls, not seconds. |
| Poll gap, delivery gap | Sent frames between two polls of a Client; time between two of its accepted DATA |
| Sweep | One pass of Rotation Mode over the whole registry |
| Session, floor | One Gateway start to the next, with an increasing saved number; the highest number that a Client has confirmed |
| Tag echo | Previous DATA slot and part of its tag in the Beacon, needed for an ACK of an unconfirmed boot. |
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
