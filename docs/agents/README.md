# Agent guide

Use this guide to find the rules, source and checks for a change. Start with [AGENTS.md](../../AGENTS.md) and use the task table to find your route.

## The system

One Gateway with a single radio polls a registry of up to 128 Clients on one LoRa channel. A credential record selects each board's role. The boards use the same image and must agree on the packet format, currently wire v11.

The Gateway broadcasts a signed SF9 Beacon covering a span of 2 to 32 frames of 7.5 s each. The Beacon grants slots and acknowledges DATA from the previous span. Clients send encrypted DATA at the assigned SF. New readings go first, with regular turns for stored readings (ADR-126). Unscheduled Clients can use SF9 open slots, and Adaptive Mode can provide an SF10 rescue slot. A Client accepts acknowledgment of a matching attempt and requires a tag echo while its boot is unconfirmed.

### Build modes

Adaptive Mode (`heltec_wifi_lora_32_V3_secure`) chooses the shortest affordable span of up to 8 frames that serves known demand. For longer spans it weighs slots against the square of the gap to the next Beacon. Rotation Mode (`heltec_rotation`) fills slots in registry order. Static TDMA (`heltec_static_tdma`) uses a plan in flash for comparison tests. [Slot selection and SF](../en/SCHEDULED_LINK.md#slot-selection)

### Scope

Keep applications on the [payload interface](../en/SCHEDULED_LINK.md#integration). The project excludes Wi-Fi and other backhaul, Modbus/RS485, databases, dashboards, LoRaWAN, SX1302 concentrators, OTA updates, concurrent reception at several SFs, battery features and unrelated libraries.

## Reading order

1. Read [the system](#the-system) and the [route for your task](#tasks).
2. Before editing, check your item in [STATE](STATE.md), your role in [ROLES](ROLES.md), and the source and tests for the change.

Use the [glossary](#glossary) for terms, [REPO_MAP](REPO_MAP.md) for paths and duplicated values, and [VERIFY](VERIFY.md) for commands, records and writing rules.

## Continue on another computer

1. For a new clone, begin with [computer setup](../en/BENCH_RUNBOOK.md#prepare-the-computer). For an existing clone, check its branch and working tree first.

   ```sh
   git fetch --prune
   git status -sb
   ```

   If it lists changes or says `ahead`, preserve that work on its own branch and ask its author before continuing. Otherwise update `main`.

   ```sh
   git switch main
   git pull --ff-only
   ```

2. Follow the [setup steps](../en/BENCH_RUNBOOK.md#create-the-environment) through the private folder, first build and checks, even for an existing clone. On Windows, prepare the [short toolchain path](../en/BENCH_RUNBOOK.md#prepare-the-computer) first. These steps need no board or host C++ compiler.

3. Read the [state](STATE.md), then follow the [first tests in order](../en/BENCH_RUNBOOK.md#the-first-tests-in-order).

These do not travel with Git:

| What | On the new computer |
|---|---|
| Keys and images, `alora-private` | For new boards create new ones there. A board that has credentials keeps working, but to change them you need the folder of its generation. Copy it on an encrypted drive, never through Git, mail or a cloud folder. |
| Captures and filled run records, also `alora-private` | Copy those that you still want to analyze |
| `.pio` with the environment, the toolchain links and the built image | Built again. The installer compares the board with the image in this folder, so upload from the new computer before you change credentials there. |
| Branches without a push and changes without a commit | Push them from the old computer first |
| Port names | Ask `pio device list` again |

## Tasks

| Task | Read | Change and check |
|---|---|---|
| Question about the results | [Results](../research/README.md#9-results), [threats to validity](../research/README.md#12-threats-to-validity) | Give the evidence class, scenarios and exceptions of its [claim](../research/CLAIMS.md). For on-air evidence, give the scope of the [pair runs](../en/BUILD_MEMORY.md#iteration-104-board-runs) and mark unmeasured quantities NOT MEASURED. |
| Firmware or protocol | [FIRMWARE](FIRMWARE.md), [protocol](../en/SCHEDULED_LINK.md) | The ADR and ERR numbers named in the code |
| DATA or ACK | [FIRMWARE](FIRMWARE.md), [slot times](../en/SCHEDULED_LINK.md#schedule-timing) | `beacon_frame.h`, `MulticlientLink::receiveData()`, `acceptFeedback()` and `SpanAttempt::acknowledged()`. Check `test_wire_v9_pair`, `test_wire_v9_span` and `test_wire_v9_security`. |
| Frame timing constant | [Slot times](../en/SCHEDULED_LINK.md#schedule-timing), [their origin](../en/RF_PROFILES.md#timing-budget), [rules](FIRMWARE.md#timing) | [Route](#change-a-frame-timing-constant) |
| Serial log line | [Code rules](FIRMWARE.md#code) | `git grep NAME` with the event name finds the formatter in `src/`, the pages and the readers: `tools/capture_join.py`, `bench_acceptance.py`, with their tests and `tools/fixtures/`, and the one-line commands in the [procedures](../en/EXPERIMENT_PROCEDURES.md). Widest case: `test_recovery`, `test_serial_logger`. |
| Payload size, report interval or another setting | [Route](#change-a-setting-or-its-default) | |
| Build option | [Rules](FIRMWARE.md#add-or-change-a-build-option), [options](../en/CONFIGURATION.md#build-options) in both languages | The macro default, its caller, `FirmwareRuntime::status()` |
| Slot selection in firmware | [Scheduler](../en/SCHEDULED_LINK.md#slot-selection) | `span_schedule.h`, `demand_schedule.h`, `MulticlientLink::selectRoster()`, `test_wire_v9_pair` and `test_virtual_bench`. The engine uses the same files, so the model results change too. |
| Slot selection in the model only | [Route](#add-a-selection-rule-to-the-model) | |
| SF policy | [Adaptation](../en/SCHEDULED_LINK.md#adaptation-and-recovery) | `src/common/protocol/demand_schedule.h`, `kLink` in `span_schedule.h`, `test_beacon_frame` |
| Security, provisioning | [Wire v11](../en/SCHEDULED_LINK.md#secure-wire-v9), [threat model](../en/THREAT_MODEL.md), [provisioning](../en/BENCH_RUNBOOK.md#provision-a-new-network) | `src/app/secure_link.*`, `tools/secure_provision.py`, `tools/install_secure_nvs.py` |
| Integration | [Payload interface](../en/SCHEDULED_LINK.md#integration), [operations](../en/OPERATIONS.md#connect-an-application) | `src/app/esp32_firmware.h`, `test_runtime`, `test_delivery` |
| Test with two boards | [Route](#prepare-a-test-with-two-boards) | |
| Another bench or field test | Its [item](STATE.md#on-boards), [runbook](../en/BENCH_RUNBOOK.md), [procedures](../en/EXPERIMENT_PROCEDURES.md) | [What each board check must show](../en/ERROR_LOG.md#fixed-on-the-host-not-yet-checked-on-a-board) |
| Repeat a result | [Commands](../research/EXPERIMENTS.md) with command and expected output | Change no file. Write to `.pio/`. |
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
   the figure source fits the new schedule.
5. The [verification matrix](VERIFY.md#verification-matrix).

### Change a frame timing constant

Every board of a network must agree, so this needs an ADR and a new
`kScheduleVersion`.

1. The constant in the namespace `v10` of `src/common/protocol/beacon_frame.h`, its copy in `span_schedule.h`, or its PHY and
   crypto inputs. Most others derive from it, and assertions compare the two files.
   The guard of a slot is `kDataSlotGuardUs` plus the clock guard, `tableGuardUs()` in a table slot and `kClockGuardUs` in an open one: change one of their parts. `kSlotGuardUs` is
   the guard of wire v7. It still sets the shortest hold after a restart and, by half, the
   80 ms receive window of `receiveWindow()`, not the slot length. An input in
   `multiclient_protocol.h` or `secure_wire.h` also changes the baselines of the model.
2. Checker pins, `tools/model_span_frame.py` with its test and the scorer launch
   limits. Then correct what the checker names until it passes.
3. By hand, because the checker does not read each part of a sum: the timing text of
   `SCHEDULED_LINK.md`, `CONFIGURATION.md` and `RF_PROFILES.md` in both languages, equation 2 and the
   example frame of the [report](../research/README.md),
   [P3 limits](../en/EXPERIMENT_PROCEDURES.md#p3-check-slot-timing), B3 in
   [STATE](STATE.md) and TD12 in [ASSURANCE](../en/ASSURANCE.md#known-gaps).
4. Steps 4 and 5 above. Recorded model runs keep the old schedule.

### Add a selection rule to the model

The engine takes the rule from `src/common/protocol/span_schedule.h`, which the firmware uses too. A new rule needs a switch whose
default leaves the firmware unchanged, such as `Order` in `Rules`.

1. `src/common/protocol/span_schedule.h`: the switch, with the present rule as its default.
2. `tools/experiments/engine/scenario.h`: the option that sets it, such as `v9_order`.
3. A row in the [engine reference](../../tools/experiments/engine/README.md)
   and a test in `tools/test_experiment_engine.py`.
4. A new plan is a new file with its test and a section in
   [STUDY_PLANS](../../tools/experiments/configs/STUDY_PLANS.md). Do not edit `tools/v9_study.py`,
   `tools/v10_study.py`, `tools/v10_joint_study.py`, `tools/v11_unseen_study.py` or an old section, because recorded results name them.
   Import what you can use: `v10_joint_study.py` takes the arms from `v10_study.py` and the call of the
   engine from `v9_study.py`. Write the scenarios, the hypothesis, its margin and seeds that no plan
   has used, and commit them before the first run.
5. Build the engine as in its [reference](../../tools/experiments/engine/README.md#command-line).
   Explore on development seeds first. A confirming run is done once and only by decision of the supervisor. Tests:

   ```sh
   python -m unittest discover -s tools -p "test_experiment_engine.py"
   python -m unittest discover -s tools -p "test_v1*_study.py"
   ```

### Correct a number in the report

1. [Repeat it](../research/EXPERIMENTS.md) from the
   recorded rows. That result is right, not the page. If a log itself is wrong,
   add a new one and a dated correction.
2. `git grep -nF "VALUE" -- "*.md" "*.json" "*.tex" tools` finds the copies.
   Search rounded forms too.
3. Edit `tools/experiments/claims.json`, never CLAIMS.md, then run
   `python -m tools.experiments.claims`.
4. Check:

   ```sh
   python -m unittest discover -s tools -p "test_v10_tables.py"
   python -m unittest discover -s tools -p "test_v9_tables.py"
   python -m tools.experiments.claims --check
   python tools/check_consistency.py
   ```

### Prepare a test with two boards

First the pair test (B1): does a sample arrive? Then the two-board test of the schedule (B14):
how many slots go to the one live Client in each mode, and does the board choose the slots
that the host code chooses? Replay the Gateway logs to check the slot tables in both modes.

1. The owner confirms the RF setup and the [RF profile](#glossary), the limits of the region (B8), and handles the boards.
2. Pair test: [runbook](../en/BENCH_RUNBOOK.md#the-first-tests-in-order), rows B7 to B1. An agent can prepare the build and check the profile.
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
   [build memory](../en/BUILD_MEMORY.md), [closed iterations](HISTORY.md). Search them for one number.

## Glossary

| Term | Meaning |
|---|---|
| Frame | A period of 7.5 s. 15 s in wire v7 and v8. `superframe` in some code names. |
| Schedule, span | A schedule assigns slots. A span is the 2 to 32 frames covered by one Beacon, with up to 64 entries and 128 table slots, or 62 entries, a list and 216 table slots. Rotation Mode uses at most 16 frames. |
| Beacon table, table slot | The Beacon's slot assignments. Each table slot serves one Client. A repeating entry gives a Client one slot in each of several frames. The code also calls the Beacon table a roster. |
| Open slot, reserved open slot, rescue slot | An open slot at SF9 has no assigned Client. Two are reserved for use after a missed Beacon. In a rescue frame one SF10 rescue slot takes their place. [Rules](../en/SCHEDULED_LINK.md#rescue-slot) |
| Beacon, sent Beacon, sync | A Beacon is the signed control packet. A sent Beacon was completed in time and counts as a turn in the code. A sync is the Beacon that static TDMA sends for timing. |
| Static TDMA, plan | Static TDMA assigns slots before operation. The plan is the slot table in flash. The model engine and archived results use calendar identifiers for the static TDMA baseline. |
| Sample, record, queue | A sample is a reading from the application. A record carries a sample and its delivery identity. The queue holds records pending transmission or acknowledgment according to the mode. |
| Data age | Time since generation of the latest sample received. Age at delivery is measured when a sample arrives. |
| Airtime limit, airtime account | The limit constrains transmission time. The account tracks airtime to enforce the limit. |
| Frame grid | The start times first Beacon + n × 7.5 s of one Gateway session. `lattice` in code and logs. |
| Registry, position | The list of up to 128 Client IDs that a Gateway serves. Position is a Client's index in that list. |
| Poll | One table slot of a given Client that the Gateway listened to. The SF policy counts polls, not seconds. |
| Poll gap, delivery gap | Poll gap is the number of frames between two polls of a Client. Delivery gap is the time between two accepted DATA packets. |
| Sweep | One pass of Rotation Mode over the whole registry |
| Session, floor | A Gateway session runs from one start to the next and has an increasing saved number. The floor is the highest number that a Client has confirmed. |
| Tag echo | Previous DATA slot and part of its tag in the Beacon, needed for an ACK of an unconfirmed boot. |
| Accepted | The Gateway application took the sample. An ACK covers this, a known duplicate and a permanent refusal, never a temporary one. It does not mean stored. |
| Stored | The application wrote the sample to durable storage |
| Wire version | The number of the packet format, now wire v11. It counts apart from the firmware version. |
| RF profile | The region and band of a board with their limits: frequency, power, airtime, antenna gain. Without a valid one the radio stays off. [Profiles](../en/RF_PROFILES.md) |
| EIRP | Radiated power with the antenna gain included and the feeder loss taken off |
| Generation | One set of role images made together, with one key set. All boards of a network need the same one. |
| Schedule revision | Header field for the schedule rules. Boards with another value refuse each other. |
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

The [close-range pair runs](../en/BUILD_MEMORY.md#iteration-104-board-runs) provide `BENCH` evidence. `FIELD` and `HIL` (automated bench) remain open.
