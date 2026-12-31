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

## Continue on another computer

Git carries the code, the documents, the records and the [state of the work](STATE.md). This is enough to continue, for a
person and for an agent.

1. **No clone yet:** [prepare the computer](../en/BENCH_RUNBOOK.md#prepare-the-computer), also for Windows.
   **A clone from before:** open a terminal in its folder and look first.

   ```sh
   git fetch --prune
   git status -sb
   ```

   If it lists files or says `ahead`, work from here is not on GitHub. Do not delete it. Commit it on a branch of its own
   and ask its author. Without such work, also with `behind`, go on:

   ```sh
   git switch main
   git pull --ff-only
   ```

2. [Create the environment](../en/BENCH_RUNBOOK.md#create-the-environment) in the folder of the clone, also if it had
   one before. In Windows this step also sets the short folder for the toolchain. Then do the steps after it there:
   the private folder, the ports and the driver.

3. Check. None of these needs a board or a C++ compiler. The first prints `PASS`, the next three end with `OK`, the
   build with `SUCCESS`.

   ```sh
   python tools/check_consistency.py
   python -m unittest discover -s tools -p "test_capture*.py"
   python -m unittest discover -s tools -p "test_bench_acceptance.py"
   python -m unittest discover -s tools -p "test_secure_provision.py"
   pio run -e heltec_wifi_lora_32_V3_secure
   ```

4. Read the [state](STATE.md), then follow the [first tests in order](../en/BENCH_RUNBOOK.md#the-first-tests-in-order).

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
| Question about the results | [Results](../research/README.md#9-results), [threats to validity](../research/README.md#12-threats-to-validity) | Give the evidence class, scenarios and exceptions of its [claim](../research/CLAIMS.md). On air every answer is NOT MEASURED. |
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
   the figure source fits the new calendar.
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
4. Steps 4 and 5 above. Recorded model runs keep the old calendar.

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
that the host code chooses? The replay of Gateway logs checks the Adaptive Mode table.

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

## The system

One Gateway polls up to 128 registered Clients (their IDs form its registry) over one LoRa channel. All
boards run the same image. A credential record selects the role. The packet format has a number, wire v11, and boards with another one do not understand it.

Time has frames of 7.5 s. The Gateway sends a signed Beacon at SF9 for a span of 2 to 32 frames, with a table of slots and the acknowledgments (ACKs) for DATA received since the Beacon before. There is no separate ACK packet. Each Client with a record sends
encrypted DATA at the SF listed for its slot, the newest record first, with regular turns for the stored ones (ADR-126). The free time of each frame holds open
slots at SF9 for Clients without a slot, and in Adaptive Mode, in rescue frames, one at SF10 for Clients that no longer hear the Beacon. In Adaptive Mode, up to 8 frames, the Gateway chooses the shortest span that
the airtime rules pay for and that serves the known samples. Beyond that it compares slots with the square of the gap to the next Beacon. The Client accepts an ACK only for the matching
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
| Frame | A period of 7.5 s. 15 s in wire v7 and v8. `superframe` in some code names. |
| Span | The 2 to 32 frames assigned by one Beacon, with up to 64 entries and 128 table slots, or 62 entries, a list and 216 table slots. Rotation Mode uses at most 16 frames |
| Table, table slot | The Beacon list of entries. A table slot belongs to one Client. A repeating entry gives several slots |
| Open slot, reserved slot | A slot at SF9 in the free time of a frame. Two are reserved for use after a missed Beacon. In a rescue frame one SF10 slot takes their place. [Rules](../en/SCHEDULED_LINK.md#rescue-slot) |
| Sent Beacon | A Beacon that was completed in time. A turn in the code. |
| Frame grid | The start times first Beacon + n × 7.5 s of one Gateway session. `lattice` in code and logs. |
| Registry, position | The Client IDs that a Gateway serves, at most 128; the index of a Client in that list |
| Roster | The table of one Beacon. A Client can be in it several times, once for each frame. |
| Poll | One table slot of a given Client that the Gateway listened to. The SF policy counts polls, not seconds. |
| Poll gap, delivery gap | Frames between two polls of a Client; time between two of its accepted DATA |
| Sweep | One pass of Rotation Mode over the whole registry |
| Session, floor | One Gateway start to the next, with an increasing saved number; the highest number that a Client has confirmed |
| Tag echo | Previous DATA slot and part of its tag in the Beacon, needed for an ACK of an unconfirmed boot. |
| Accepted | The Gateway application took the sample. An ACK covers this, a known duplicate and a permanent refusal, never a temporary one. It does not mean stored. |
| Stored | The application wrote the sample to durable storage |
| Wire version | The number of the packet format, now wire v11. It counts apart from the firmware version. |
| RF profile | The region and band of a board with their limits: frequency, power, airtime, antenna gain. Without a valid one the radio stays off. [Profiles](../en/RF_PROFILES.md) |
| EIRP | Radiated power with the antenna gain included and the feeder loss taken off |
| Generation | One set of role images made together, with one key set. All boards of a network need the same one. |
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
