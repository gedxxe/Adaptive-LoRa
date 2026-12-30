# Build memory

[Decisions](DECISIONS.md) · [Error log](ERROR_LOG.md) · [Status](ASSURANCE.md#status) · [Log index](../../logs/README.md)

One entry for each iteration that changes code, documents or evidence,
also when it failed. This page holds the latest entries in full and an
index of the older ones. The full text of iterations 000 to 085 is in the
[snapshot](https://github.com/gedxxe/Adaptive-LoRa/blob/0f961f84a2a22dcfda1bbc4363ec5a00416ea22a/docs/en/BUILD_MEMORY.md), or in
`git show 0f961f8:docs/en/BUILD_MEMORY.md`. Iterations 086 to 088 are in full at
[commit `c558ae8`](https://github.com/gedxxe/Adaptive-LoRa/blob/c558ae8/docs/en/BUILD_MEMORY.md#iteration-086-formula-notation-and-figure-audit).

## Rules

- Record the exact commands, exit codes and case counts. A failed run or
  a blocked hardware attempt gets an entry too.
- Write `NOT MEASURED`, `NOT AVAILABLE` or `TBD` for what is unknown.
  Never invent an output, a version or a measurement.
- Correct a wrong entry with a note that names it. Do not rewrite a
  result.
- Add errors to the [error log](ERROR_LOG.md) and changed decisions to
  the [decisions](DECISIONS.md). [Entry form](../agents/VERIFY.md#build-memory-entry)
- When this page holds more than about five full entries, move the older
  ones to the index with their Git commit (ADR-110).

## Index

| Iteration | Subject |
|---|---|
| 000 | Documentation baseline |
| 001 | Initial M0–M2 implementation |
| 002 | Explicit native includes |
| 003 | Native pass and source review |
| 004 | Frozen-source firmware validation |
| 005 | Final driver correction and validation |
| 006 | Audit and production-app test seam |
| 007 | Production-app host scenarios pass |
| 008 | Independent Adaptive-LoRa establishment |
| 009 | Radio-driver fault-path verification |
| 010 | Configuration-store boundary verification |
| 011 | Firmware runtime lifecycle verification |
| 012 | Radio-driver time and session fixes |
| 013 | Capture tool and hardware readiness |
| 014 | Audit tooling and native fixtures |
| 015 | Agent contract and scheduling research |
| 016 | Software verification for the V3 board |
| 018 | Research-to-code traceability |
| 019 | Scheduled research implementation and audit |
| 020 | Multi-client scheduling and application delivery |
| 021 | Research and operator documentation |
| 022 | Adaptive SF walk-test firmware |
| 023 | README rendering and documentation consolidation |
| 024 | Eight-Client field-test candidate |
| 025 | DATA visibility, missed receive windows and the high-SF budget |
| 026 | SF10 DATA with SF9 control |
| 027 | Recovery after intermittent walk-test loss |
| 028 | Walk recovery integration and documentation |
| 029 | 32-byte synthetic field load |
| 030 | Loss-cause-aware Gateway ADR |
| 031 | ADR loss gate, expiry and tuning audit |
| 032 | Recover DATA SF with intermittent control |
| 033 | Per-Client receive evidence |
| 034 | Bounded SF reservations and timely confirmation |
| 035 | Group rotation and release assessment |
| 036 | Secure wire v7 and production hardening |
| 037 | Documentation sync and main integration |
| 038 | Signed control timing on ESP32-S3 |
| 039 | Secure Client retry and serial link probe |
| 040 | Feedback recovery and firmware 0.2.0-alpha.2 |
| 041 | Radio deadlines and receive recovery |
| 042 | Secure flash and provisioning audit |
| 043 | Automatic secure test traffic |
| 044 | Documentation audit and agent guide |
| 045 | Full audit |
| 046 | Multi-Client soak and Gateway restart fix |
| 047 | Neutral namespace, reproducible images and license lines |
| 048 | Agent handbook, 128-Client soak and ADR session fix |
| 049 | Single wire-v7 image, alora_nvs partition and build options |
| 050 | Session-start fix for ERR-095 and v7 ADR integration tests |
| 051 | ERR-095 without the SNR offset, and merge |
| 052 | Assurance, watchdog start and ADR coverage |
| 053 | Configuration lifecycle and module boundaries |
| 054 | Regional RF profiles and airtime management |
| 055 | Reliability, delivery semantics and integration |
| 056 | Schedule revision 3, Beacon lattice and Request SF |
| 057 | Threat model and security engineering |
| 058 | Freshness-aware group selection and two reviews |
| 059 | Experiment framework and evaluation |
| 060 | CI and release quality gates |
| 061 | SF10 first delivery under a full registry |
| 062 | Release-readiness review |
| 063 | Rotation cursor after a missed Beacon |
| 064 | Rerun, duty pricing and bench acceptance |
| 065 | Idle Clients keep their SF |
| 066 | Security, audit and partial lanes |
| 067 | Shots 1–9 reconciliation |
| 068 | Duty-limited operating mode |
| 069 | Field trial readiness |
| 070 | Firmware and evidence audit |
| 071 | Airtime evidence and publication review |
| 072 | Software hardening and bench preflight |
| 073 | Airtime admission and paired MODEL |
| 074 | Scheduled TX hotfix |
| 075 | Firmware and research reaudit |
| 076 | Preflash and scheduler audit |
| 077 | Eight-hour duty capacity |
| 078 | Freshness build preset |
| 079 | Queue recovery |
| 080 | Backlog and capacity model |
| 081 | Legacy FIFO review |
| 082 | Client queue integration |
| 083 | Internal flash delivery |
| 084 | Integration and documentation review |
| 085 | Python lock refresh and OSV gate |
| 086 | Formula, notation and figure audit |
| 087 | Scheduler comparison and filter declaration |
| 088 | Repository cleanup and research questions |

## Iteration 089 wire v8 and Adaptive Mode

2026-12-27. Branch `claude/089-wire-v8` from `main` at `07bd457`. Firmware
`0.4.0-alpha.1`, wire version 8 instead of 7, schedule revision 5 instead of 4,
default build in Adaptive Mode. PHY, role record schema 3 and credentials stay the
same. Boards of wire v7 and v8 do not understand each other.

**Changed.**

- A frame is one signed Beacon and one DATA packet for each slot. The Beacon
  acknowledges an earlier frame (ADR-111). `beacon_frame.h`, `secure_link.*`,
  `multiclient_link.*`.
- Adaptive Mode replaces Freshness Mode (ADR-112), and the SF follows the DATA SNR
  with thresholds corrected by losses (ADR-113). `demand_schedule.h` holds both, and
  the model engine compiles the same file.
- A held-out study in `tools/v8_study.py`, the report, both READMEs, the claims, the
  figures and all pages in both languages describe wire v8.
- Tools: `capture_join.py` and `bench_acceptance.py` read the events `V8_SLOT` and
  `V8_ACK`. `test_schedule_replay` repeats the slot choice of a recorded Gateway log.

**Study** (`MODEL`, 40 pairs for each comparison). The plan was fixed in `8554b9e`
before the first run, seeds 9100 to 9139. The finished firmware then differed from the
model in three points, among them 80 ms of fixed time in the frame. The model was
aligned with it, and the whole study was run again from `658f3eb` with the unused seeds
9200 to 9239. The six verdicts are the same in both runs. The report uses the second.

| Hypothesis | Verdict | Scenarios |
|---|---|---|
| H1 younger than wire v7 | Supported | 26 of 26, at least 3 times in 21 |
| H2 younger than fixed TDMA with 64 or 128 Clients | Not supported | 20 of 21 |
| H3 younger than ALOHA | Not supported | 25 of 26 |
| H4 at most 2 % older than fixed TDMA with 16 Clients | Not supported | 3 of 5, both failures at a 1 % limit |
| H5 each part of the rule makes the data younger | Supported | 3 of 3 |
| H6 SNR thresholds wrong by 4 dB cost less than 5 % | Supported | 2 of 2 |

[Report](../../logs/test/iteration-089-wire-v8-report.txt) ·
[rows](../../logs/test/iteration-089-wire-v8-runs.csv.gz) ·
[first report](../../logs/test/iteration-089-wire-v8-first-report.txt) ·
[first rows](../../logs/test/iteration-089-wire-v8-first-runs.csv.gz)

**Tried and dropped.** On wire v7: a filter for silent Clients. It passed its own
held-out check (`9b25049`), but no selection rule on wire v7 could remove the control
airtime. On the new frame: frames of 30 and 45 s and an empty answer of Clients
without a sample. The candidates are in the history of the branch.

**Evidence.**

- Both images from `ee1f6ce`, macOS arm64, PlatformIO 6.2.0: 50,912 B static RAM
  each, 458,840 B flash in Adaptive Mode and 458,836 B in Rotation Mode, exit 0. The
  static RAM is 7,712 B smaller than in iteration 088.
  [Build](../../logs/build/iteration-089-build.log)
- Native suites from `0b2b33a`, Apple Clang 21.0.0, Mbed TLS 3.6.6: 429/429 in each
  mode. The 128-Client suite `test_secure_link`, built with `-O2`: 18/18 in each mode.
  [Adaptive Mode](../../logs/test/iteration-089-native.log) ·
  [Rotation Mode](../../logs/test/iteration-089-native-rotation.log)
- Address and undefined-behavior sanitizers in Adaptive Mode, from `3e7ab0f` and
  `c69e585`: 378/378, then 30/30 for `test_wire_v8_pair` and `test_secure_link`. The
  baseline suites `test_scheduler`, `test_adr_policy` and `test_rotation` were left out.
  [Log](../../logs/test/iteration-089-sanitizers.log)
- Python suite from `c69e585`, Python 3.11.18: 343/343.
  [Log](../../logs/test/iteration-089-python.log)
- Between these commits only documents, figures and Python tests changed, no file in
  `src/`, `include/` or `test/`.
- Not run here: the images with other build options, the eight long-soak seeds, fuzzing
  and the `HOST_SM` experiment plan. CI and the nightly run cover them.
- One live Client in a registry of 64 (`HOST_SM`): a slot in every sent frame in
  Adaptive Mode and in 27 % of them in Rotation Mode, at a limit of 1 %.
  [Log](../../logs/test/iteration-089-one-live-client.log)

**Faults found on the way.** ERR-170: under a duty limit the Gateway spent its hourly
airtime in the first minutes. ERR-171: a new Client could start with few boot numbers
left. A review of the first design found boot numbers that could repeat and an
acknowledgment that could be read against another slot table (ADR-111). The release
manifest still named wire version 7, and its workflow tested SF options that the
firmware no longer has. Both are corrected.

**Authors and reviews.** Claude (Claude Opus 5.6) designed the frame, the rule and the
study. Two Codex sessions (GPT-6.2 Sol) ported the firmware and part of the pages.
Another Codex session reviewed the security of the design. The Codex account then ran
out of credits. Claude finished the work, read the firmware changes and found that the
port of the operator pages had dropped installation steps and the acceptance table.
These pages were restored from `07bd457` and adapted. The last part, from `658f3eb`,
was checked by its author only. No person reviewed the changes.

Board, radio and energy measurements are NOT MEASURED. The next board task is the
close-range test of one pair (B1), then the comparison with two boards (B14).

### 2026-12-27. Third wire-v8 model run

Clean commit `b3594a3`, seeds 9300–9339, four jobs, 11,680 MODEL runs,
exit 0. The first two runs remain historical. In the third plan, fixed TDMA
can send between sync Beacons and H1 requires both wire-v7 comparisons.

H1 passed 52/52, with both lower bounds at least 3 in 20/26 scenarios.
H2 through H6 passed 17/21, 25/26, 3/5, 3/3 and 2/2 comparisons,
respectively. At 1 % with 128 always-powered Clients, free-running fixed
TDMA delivered 77.9 % of samples and Adaptive delivered 41.9 %. Mean ages
were 436 and 472 s. The Beacon-gated control gave 609 s.

[Report](../../logs/test/iteration-089-wire-v8-v3-report.txt) ·
[Rows](../../logs/test/iteration-089-wire-v8-v3-runs.csv.gz). Board timing
and delivery are NOT MEASURED.

### 2026-12-27. Review rounds

Two waves of reviews of `a935136` and `2c6f6ce` found the faults ERR-172 to ERR-196 and,
in the bench tools, the display and the console, ERR-202 to ERR-206. The
[error log](ERROR_LOG.md) names the fix and the test of each one.

The evidence list above is correct: no file in `src/`, `include/` or `test/` changed
between `ee1f6ce`, `0b2b33a` and `c69e585`. 22 of these files changed later, between
`c69e585` and `2c6f6ce`, and more changed after the second wave. The sizes and test counts
above are true for the commits that they name and not for the later source.

Correction, 2026-12-27. The operator entries initially numbered 205 through 209
were renumbered ERR-202 to ERR-206 during integration. The recorded
test results stay attached to their original commits.

### 2026-12-27. Second review wave and fourth wire-v8 model run

The second wave reviewed `2c6f6ce`. Its faults in the firmware, the bench tools and the
pages are ERR-197 to ERR-206. In the study it found that ALOHA could send without power
and waited up to a full reporting period, and that fixed TDMA skipped its first slot
after a sync (ERR-207, ERR-208). In the report it found a closer work that was not cited, a standard method
called new, and archived comparisons that spoke against the design and were not shown.
These points are corrected.

The study ran again from clean commit `2c4a563`, seeds 9400–9439, four jobs, 11,680
MODEL runs. It uses the corrected baselines and the SF rule that counts a long run of
losses as two.

| Hypothesis | Verdict by the plan | Comparisons |
|---|---|---|
| H1 younger than both wire-v7 modes | Supported | 52 of 52, both lower bounds at least 3 in 20 scenarios |
| H2 younger than fixed TDMA with 64 or 128 Clients | Refuted | 17 of 21, all four failures at 1 % |
| H3 younger than ALOHA | Refuted | 25 of 26, 0.86 [0.75, 0.98] with drifting links |
| H4 at most 2 % older than fixed TDMA with 16 Clients | Refuted | 3 of 5, both failures at 1 % |
| H5 each part makes the data younger | Supported | 3 of 3 in the specified subsets |
| H6 thresholds wrong by 4 dB cost less than 5 % | Supported | 2 of 2 |

H3 was inconclusive in the third run. At 1 % with 128 always-powered Clients fixed TDMA
delivered 78.8 % of the samples and Adaptive 44.0 %. Mean ages were 440 and 470 s. The
Beacon-gated control gave 611 s.

[Report](../../logs/test/iteration-089-wire-v8-v4-report.txt) ·
[Rows](../../logs/test/iteration-089-wire-v8-v4-runs.csv.gz). Board timing and delivery
are NOT MEASURED.

### 2026-12-27. Final checks

All runs exited with 0. From `2c4a563` to `ea6251b` only a comment in `src/`, Python tools
and tests, pages and the study archive changed.

- Native suites of `2c4a563`: 483/483 in each mode, with the 128-Client suite.
  [Adaptive Mode](../../logs/test/iteration-089-final-native.log) ·
  [Rotation Mode](../../logs/test/iteration-089-final-native-rotation.log)
- Address and undefined-behavior sanitizers of `f148d99`, Adaptive Mode: 465/465, then
  18/18 for `test_secure_link`. [Log](../../logs/test/iteration-089-final-sanitizers.log)
- GCC 14.2 with `-Werror`, syntax only, of `f148d99`: 61 files in both modes.
  [Log](../../logs/test/iteration-089-final-gcc.log)
- Python suite of `ea6251b`: 366/366. On `f148d99` it had failed with 8 errors, because
  `tools/v8_tables.py` still read the third study.
  [Log](../../logs/test/iteration-089-final-python.log)
- Both images of `ea6251b`: 51,960 B static RAM and 460,692 B flash each.
  [Build](../../logs/build/iteration-089-final-build.log)

GCC 13.3, Linux, fuzzing and the nightly jobs were not run. CI and the nightly run cover them.

### 2026-12-27. Fifth wire-v8 model run

A review of the fourth run found two baselines without their best setting (ERR-215). The
fifth plan selects the SF and the delay of ALOHA and the SF step of fixed TDMA for each
scenario on seeds 61–65. Clean commit `3bcaf78`, seeds 9500–9539, four jobs, 13,760 MODEL
runs.

| Hypothesis | Verdict by the plan | Comparisons |
|---|---|---|
| H1 younger than both wire-v7 modes | Supported | 52 of 52, both lower bounds at least 3 in 20 scenarios |
| H2 younger than fixed TDMA with 64 or 128 Clients | Refuted | 16 of 21, four failures at 1 %, drifting links inconclusive |
| H3 younger than ALOHA | Refuted | 21 of 26, younger ALOHA in four of six scenarios at 1 %, drifting links inconclusive |
| H4 at most 2 % older than fixed TDMA with 16 Clients | Refuted | 3 of 5, both failures at 1 % |
| H5 each part makes the data younger | Supported | 3 of 3 in the specified subsets |
| H6 thresholds wrong by 4 dB cost less than 5 % | Supported | 2 of 2 |

At 1 % with 128 always-powered Clients fixed TDMA delivered 78.9 % of the samples, ALOHA
61.8 % and Adaptive 43.6 %. A check with 40 other seeds after the run gave both baselines
younger data with drifting links, so the report claims no advantage there.

[Report](../../logs/test/iteration-089-wire-v8-v5-report.txt) ·
[Rows](../../logs/test/iteration-089-wire-v8-v5-runs.csv.gz) ·
[Selection](../../logs/test/iteration-089-wire-v8-v5-selection.csv) ·
[Drift check](../../logs/test/iteration-089-wire-v8-v5-drift.csv). Board timing and delivery
are NOT MEASURED.

### 2026-12-27. Third review and final checks

Five Claude reviewers and one Codex reviewer read the changes after `2c6f6ce`. They found
false `LINK_LOST` states while a store refuses data (ERR-209), a receiver that was logged as
not heard (ERR-210), four faults in the scorer and in the bench steps (ERR-211 to ERR-214)
and two baselines without their best setting (ERR-215). The report now also gives the age
without the reset at power-on and the time to return after a power loss, which go against
Adaptive Mode in some scenarios.

All runs below exited with 0. No file in `src/`, `include/` or `test/` changed after `3bcaf78`.

- Native suites of `3bcaf78`: 486/486 in each mode, with the 128-Client suite.
  [Adaptive Mode](../../logs/test/iteration-089-check3-native.log) ·
  [Rotation Mode](../../logs/test/iteration-089-check3-native-rotation.log)
- Address and undefined-behavior sanitizers of `29e44f1`, Adaptive Mode: 468/468, then
  18/18 for `test_secure_link`. [Log](../../logs/test/iteration-089-check3-sanitizers.log)
- Python suite of `66c787d`: 375/375. [Log](../../logs/test/iteration-089-check3-python.log)
- Both images of `66c787d`: 51,960 B static RAM and 460,780 B flash each.
  [Build](../../logs/build/iteration-089-check3-build.log)
- CI on Linux with fuzzing and sanitizers, and the nightly jobs, passed on `3bcaf78`:
  runs 52108411880 and 52108423527.

No board has run this firmware.

## Iteration 090 wire v9 and one Beacon for a span of frames

2026-12-28. Branch `claude/090-span-table` from `main` at `cc3be32`. Firmware `0.4.0-alpha.1`, wire version 9 instead of 8,
schedule revision 6 instead of 5. Role record schema 3 and credentials stay the same. Boards of wire v7, v8 and v9 do not
understand each other.

**Changed.**

- One Beacon gives the slots of 2 to 32 frames of 7.5 s (ADR-114), and a table entry can repeat every k-th frame (ADR-118).
  `span_schedule.h`, `beacon_frame.h`, `multiclient_link.*`.
- The airtime account survives a reset without one hour of silence (ADR-115).
- A Client sends the newest record first and then the oldest. The Gateway accepts records out of order (ADR-116).
- The complete firmware runs on virtual boards with their own clocks, and its ages are compared with the model (ADR-117).
  `test_virtual_bench`, `compare_bench_model.py`.
- `v9_study.py` holds the plan, `v9_tables.py` the tables, and `experiments/bounds` the bounds of the report.
- The report, both READMEs, the claims, the figures and all pages describe wire v9.

**Study** (`MODEL`). Three confirming runs with 77 cells, 13 arms and 40 seeds each, 40,040 model runs. The first had a weak ALOHA baseline
(ERR-229), the second a fault in the choice of the span (ERR-232). Both are archived, and all their comparisons had passed, 77 and 85.
The third, commit `e33ceca`, seeds 9800 to 9839, is in the report. All its 85 comparisons passed:

| Hypothesis | Comparisons |
|---|---|
| H1 younger than the calendar with 64 and 128 Clients at 1 % or more and with 128 at 0.7 %, older at 0.5 % | 13 of 13 |
| H2 the same with spread periods, power on and off, and lost Beacons in the chosen cells | 9 of 9 |
| H3 younger than a calendar with equal slots, also with 64 Clients at 0.7 % | 12 of 12 |
| H4 older than the calendar with random samples | 8 of 8 |
| H5 younger than both forms of ALOHA with 64 and 128 Clients | 28 of 28 |
| H6 each part helps where it was predicted, and the order of the slots changes less than 1 % | 7 of 7 |
| H7 older than the calendar with drifting links | 8 of 8 |

Correction, 2026-12-28. The last part of H6 is a test of the mean over the 21 cells of the stable periodic plane, 1.000 [1.000, 1.001]. Single cells differ by more: 1.017 [1.010, 1.024] with 128 Clients at 0.5 %, and outside the plane 0.930 with random samples and 1.070 with drifting links, both with 128 Clients at 2 %.

With periodic samples and stable links the data are 2 to 10 % younger than those of the
calendar with 64 or 128 Clients at 1 % or more. That calendar does not know the sampling times. A check after the run gave it these times,
and then the adaptive data are 1 to 6 % older in the same cells (ERR-237).
The 2026-12-28 code audit found that the follow-up calendar reserved repeats that the Client could not send.
With the corrected calendar the adaptive data are 3 to 8 % older in those cells (ERR-240).
[Hypotheses](../../logs/test/iteration-090-wire-v9-hypotheses.csv) ·
[plans and runs](../../tools/experiments/configs/STUDY_PLANS.md#iteration-090-wire-v9-when-feedback-pays)

**Tried and dropped.** ADR-114, ADR-117 and ADR-118 list the variants with their effect on development seeds.

**Evidence.** Host, macOS arm64, commit `d5ff890`. After it only documents and Python tools changed.

- Native suites, 517/517 in each mode, with the 128-Client suite.
  [Adaptive Mode](../../logs/test/iteration-090-native.log) · [Rotation Mode](../../logs/test/iteration-090-native-rotation.log)
- Address and undefined-behavior sanitizers, Adaptive Mode: 517/517. [Log](../../logs/test/iteration-090-sanitizers.log)
- Both images: 61,288 B static RAM, 152 B below the limit of CI, and 473,224 B flash each.
  [Build](../../logs/build/iteration-090-build.log)
- Python tools: 404/404. [Log](../../logs/test/iteration-090-python.log)
- Firmware against model, 11 scenarios with 8 to 128 Clients: ages equal within 0.6 % in eight, 2 to 3 % apart in three with lost
  Beacons. [Ages](../../logs/test/iteration-090-bench-model.csv)

No board has run this firmware. Radio timing, range and delivery are NOT MEASURED.

**Faults found on the way.** ERR-216 to ERR-240 in the [error log](ERROR_LOG.md).

**Authors and reviews.** Claude (Claude Opus 5.6) designed the format, the rule and the study and wrote the firmware changes. Codex
(GPT-6.2 Sol) wrote the log tools, the operator and agent pages and parts of the tests. Reviews by several Claude and Codex sessions found most
of the faults. On 28 December ten Claude agents audited one part each: algorithm, firmware, numbers, operator pages, other pages, proofs,
references (two), statistics and novelty. Two more reviewers and a third one, who also wrote this record, then checked the repairs. No person reviewed the changes.
Three Codex sessions then audited code, report and pages. They found ERR-238 to ERR-240, proved the sharper bound on the wait and added tests for
two rules that no test had covered.

## Iteration 091 tools and logs of wire v7 removed

2026-12-28. Branch `claude/091-remove-v7` from `main` at `c558ae8`. Firmware, wire version, PHY, schedule revision and NVS schema:
unchanged. No file in `src/` or `include/` changed, and one native test was added.

**Changed.** The owner agreed to delete what only wire v7 used.

- Tools: the SF, rotation and fixed-SF models, the runner of the JSON plans with its reports and plots, the two studies of iteration 088, and
  their tests.
- Logs of iterations 051 to 088, with the builds and test runs of the wire-v7 firmware. Eight logs of that time stay, because they are about parts that
  are still in use: the airtime comparison with RadioLib (054), the installer tests (076) and the tests of the band filter declaration (087, ADR-109).
- The 22 claims about wire v7 and the commands that repeated them.
- `ci.yml` no longer validates the JSON plans, and `nightly.yml` no longer runs the calibration plan.
- matplotlib, which only the deleted plots used. Pillow left the lock with it, so the exception for its advisory is removed (ERR-162).

All of this is in Git at commit `c558ae8`, and the pages that name an old log link to that commit. The [study plans](../../tools/experiments/configs/STUDY_PLANS.md)
stay. The older selection rules in `src/` stay too, because the engine and its tests use them as baselines.
The tests of the engine with reference rules and absent Clients (`test_baseline_arms.py`) stay without the two checks of the deleted plans.
`one_registered_client_is_selected_in_every_frame` in `test_scheduler` replaces a check of the deleted selector tool.

**Evidence.** Host, macOS arm64, Python 3.11.18, commit `87c4ce4`.

- Python tools: 329/329, none skipped. Before it were 404, and the other 75 belonged to the deleted tools.
  [Log](../../logs/test/iteration-091-python.log)
- `test_scheduler`: 10/10. The new test fails when the rule leaves out a silent Client.
  [Log](../../logs/test/iteration-091-scheduler.log)
- The advisory query of both locks: 28 packages, 0 advisories, 0 exceptions.

No firmware was built here, because no source of it changed, and the other native suites were left to CI. No board was used.

**Authors and reviews.** Claude (Claude Opus 5.6) made the change. A Codex session (GPT-6.2 Sol) reviewed it. It found that seven of the deleted logs
were not about wire v7 and that one check had no replacement. Both are repaired. No person reviewed the change.

## Iteration 092 audit, second simulator and diagnosis of the weak cells

2026-12-28. Branch `claude/092-reaudit` on top of iteration 091 (`a32f0ac`). Wire version 9, schedule revision 6, PHY and NVS schema: unchanged.
The schedule rule and the results of the third confirming run are unchanged.

**Changed.**

- Firmware: a Client checks the signature of a late Beacon before it doubts its time reference (ERR-241).
- The pages give the limits of the repeat filter (ERR-242), the missing forward secrecy and the erased boot counter. A cut sector erase is open (ERR-243).
- Report: related work with 12 more references [68] to [79], three contributions with their limits, steps that were missing in the proofs of
  Propositions 2 and 3, the text of the rule in line with its code, and a row on packet length in Section 12.
- Corrected numbers: the excess of the first ALOHA settings, and the claim on the slot order, which holds for the mean over the plane only.
- Operator pages in both languages, and the first screen of the README.

**New evidence, all `MODEL`, exploration after the confirming run.**

- [Second simulator](../../tools/independent_model/README.md). Its first version was written before its author read the engine. With its own tuned calendar the
  adaptive-to-calendar ratio is 0.911 to 0.968 in six stable periodic cells at 1 % or more and 1.113 with 128 Clients at 0.5 %. With a more detailed calendar 64 Clients at 1 % give
  1.003 [0.996, 1.009].
- [Drifting links and random samples](../../logs/test/iteration-092-drift-and-random-samples.md), 4,500 runs. The Clients that miss the SF9 Beacon at least half of the time carry the whole
  excess. Four variants were tried and not adopted (ADR-119).
- [Fairness review](../../logs/test/iteration-092-fairness-review.md). At 1 % the calendar is younger when all Clients report every 60 s, with another transmitter 5 % of the time and with 1.5 dB less link margin.
  Against a better calendar that also pays for clock error the gain stays, 0.98 with 64 Clients and 0.93 with 128 at 1 %. The report and the README say this now.
- [Slots with a lifetime](../../logs/test/iteration-092-slot-lifetime.md). Better with 128 Clients at 0.5 %, worse in most other tight cells, not adopted (ADR-119).

**Evidence.** Host, macOS arm64, Python 3.11.18.

- Native suites in Adaptive Mode: 520/520, commit `d588768`. [Log](../../logs/test/iteration-092-native.log)
- `beacon_without_a_valid_signature_does_not_cost_the_session_at_a_restart` failed before the repair of ERR-241 and passes after it.
- Image `heltec_wifi_lora_32_V3_secure`: builds, 61,288 B of RAM and 473,276 B of flash.
- Python tools: 334/334, none skipped, commit `7a38f97`. [Log](../../logs/test/iteration-092-python.log)

The native suites in Rotation Mode, the sanitizers and the fuzzers were left to CI.

No board was used. Nothing on air was measured.

**Authors and reviews.** Claude (Claude Opus 5.6) led the work. Eight Claude sessions checked the schedule, security, proofs, numbers, novelty, model and pages, and one of them tried a new variant. Two Codex sessions
(GPT-6.2 Sol) wrote the second simulator and the diagnosis. A third one, an adversarial check of the firmware, stopped before it had a result, and a Claude session did its reliability part.
The author of each part and the leading session read the changes. A Codex session that wrote no part of it reviewed the diff and reported 12 findings, all about the text. All are repaired. No person reviewed the change.

## Iteration 093 wire v10, five parts against the weak cells

2026-12-29. Branch `claude/093-link-margin` on top of iteration 092, merged for the study at `2e9c168`. Target: wire version 10 instead of 9, schedule revision 7 instead of 6. PHY unchanged. Done on the host.

**Changed.**

- Rule of the study model: compact list, weighed losses in the SF rule, dead spans, steady slots for random samples, rescue slot at SF10 (ADR-120). Each part was written and judged by one author in its own branch, then merged.
- Plan 7 with 123 cells and a calendar without empty time as primary baseline, tuned for each cell ([plan](../../tools/v10_study.py)).
- Report, protocol page, operator pages and figures for wire v10.
- Firmware: wire v10 with list, rescue slot, weighed losses, undo of dead spans and steady slots in Adaptive Mode. Rotation Mode uses the new wire without them. If a selection takes longer than 400 ms, the next 32 tables have no list.
- Seven statements from iteration 092 corrected, in the report, both READMEs, the protocol pages, ADR-119 and ERR-242. Three logs keep their text, and the [new log](../../logs/test/iteration-093-development.md#corrections-to-earlier-logs) names the corrections.

**Evidence, `MODEL`, confirming run.** Commit `2f65e7a`, seeds 9900 to 9939, 45,040 runs of 24 h, 33 of 33 tests supported. The rule was developed on seeds 1 to 20, in the same cells.
Younger, older and open cells of 123: dense calendar 73, 40, 10; wire v9 117, 2, 4; ALOHA 115, 2, 6. Drifting links are open against the calendar, 1.020 [0.976, 1.067]. 29 cells have no test against it. The calendar has fewer very old data nearly everywhere.
[Tests](../../logs/test/iteration-093-wire-v10-hypotheses.csv) · [ages](../../logs/test/iteration-093-wire-v10-map.csv) · [metadata](../../logs/test/iteration-093-wire-v10-metadata.json) · [report](../research/README.md#9-results)

**Evidence, `MODEL`, exploration.** Seeds 1 to 20, after the repairs: mean ratio to the rule of wire v9 0.988 in the plane, 0.907 with one change, 0.876 with other load, length or disturbances, highest of 123 cells 1.009. Against the dense calendar 0.975, 1.008 and 0.996, with the calendar younger in 40 cells.
[Tables of all cells](../../logs/test/iteration-093-development.md#exploration-of-plan-7).

**Found by the audit and the proof, repaired before the confirming run.** Turns could pass a waiting Client without end, the list was never sent with a pause, the model dropped old tables after an early Beacon, a rescue packet started by the clock of the Gateway, late rescue
packets had no acknowledgment code, the count of dead spans could be cleared by one late DATA, and the new calendar baseline chose records before they were sampled. The early Beacon was removed. ERR-244 and ERR-245 are older faults of the firmware and of the calendar. [Decisions](DECISIONS.md#adr-120--wire-v10-a-compact-list-a-rescue-slot-and-weighed-losses).
The bound on the wait is 31 sent Beacons at 1 % and 73 without a limit (`ANALYTICAL`).

**Checks.** At `2e9c168` the author of the merge reports 68/68 cases in six native suites and 52/52 in three Python suites, on macOS arm64. At `672f2f1` the author of the firmware reports 31 of 31 native suites in each mode and one build of the default image: 70,616 B of RAM and 491,456 B of flash. RAM is 9,176 B above the old RAM limit of CI, which is raised to 71,680 B: the copy of the Client states for the undo takes about 5 KB, the table 2 KB, the rest is mostly the larger Beacon, held twice. A second reader fuzzed the Beacon decoder for 190 s with ASan and UBSan without a report. No log of these runs is saved. After the last repairs, at `f840f63`, all 31 suites pass with 567 cases in each mode, the long soak passes for seeds 41 to 48, and the image has 491,500 B of flash and the same RAM ([build](../../logs/build/iteration-093-build.log), [Adaptive](../../logs/test/iteration-093-native.log), [Rotation](../../logs/test/iteration-093-native-rotation.log), [soak](../../logs/test/iteration-093-long-soak.log)). No board was used. Nothing on air was measured.

**Authors.** AI sessions wrote the parts, the merge, the plan and the pages. The merge was checked by its author only. A second session audited the rule, and a third one the firmware at `d705b9a`. It found no fault that blocks the merge and four guards without a test, which `672f2f1` adds. A later audit found three faults in cases outside plan 7 or without a known effect on it, and wrong or loose statements in the pages. The pages are corrected. No person reviewed the change.

## Iteration 094 agreement of firmware and model

2026-12-29. Branch `gedxxe/094-g1` from `main` at `5a90093d82fa503b6fd40c5ffa04d99eee84db47`. Firmware `0.4.0-alpha.1`, wire v10, PHY and NVS schema unchanged. This first part covers the comparison of firmware and engine.

**Ages with independent draws**, on the code of `5a90093`, before the repairs. Virtual boards (`HOST_SM`) against the engine (`MODEL`). Welch intervals of the ratio of the means, simultaneous 95 % for the six rows.

| Case | Window (h) | Runs FW/engine | FW age | Engine age | FW/engine [95 % CI] | Delivery FW/engine |
|---|---:|---:|---:|---:|---:|---:|
| `128-60` | 0–1 | 60/60 | 4.4893 | 4.4264 | 1.0142 [0.9966, 1.0322] | 0.3050/0.3041 |
| `128-60` | 1–3 | 16/16 | 1.0681 | 1.0626 | 1.0052 [0.9985, 1.0119] | 0.8932/0.8948 |
| `64-60` | 0–1 | 20/512 | 1.7146 | 1.6858 | 1.0171 [0.9797, 1.0559] | 0.7872/0.7843 |
| `96-60` | 0–1 | 20/512 | 3.0383 | 3.0065 | 1.0106 [0.9804, 1.0416] | 0.5302/0.5314 |
| `128-90` | 0–1 | 20/512 | 2.7422 | 2.7428 | 0.9998 [0.9838, 1.0160] | 0.3972/0.4002 |
| `128-60none` | 0–1 | 8/128 | 0.9922 | 0.9869 | 1.0054 [0.9955, 1.0153] | 0.8674/0.8663 |

All six intervals include 1. The first row leaves both equality and 3 % open.

**Event agreement.** With common draws and each named difference matched, both programs send the same packets in `128-60` ([log](../../logs/test/iteration-094-event-agreement.md)). Found and repaired: ERR-248 and ERR-249 in the firmware, ERR-250 in the engine. Plan 7 was not repeated.

**Checks**, macOS arm64, at `f706814`. `pio test -e native` with `-O2`: `test_span_evidence` 22 cases, `test_wire_v9_pair` 32, `test_wire_v9_span` 15, `test_beacon_frame_v9` 10, `test_schedule_replay` 2, `test_virtual_bench` 8, all pass. Rotation Mode: `test_span_evidence` and `test_wire_v9_pair`, 54 cases pass. No log of these runs is saved. The other native suites and the firmware image were not run. No board was used. Nothing on air was measured.

### Joint scenarios, audit and repairs of iteration 094

2026-12-29. Branch `claude/094-model-gap` from `5a90093d82fa503b6fd40c5ffa04d99eee84db47`. Firmware `0.4.0-alpha.1`, wire v10 and schedule revision 7 unchanged. No board was used. Nothing on air was measured.

**Plan 8 (`MODEL`).** 40 scenarios that the rule had not seen, each with link drift, raised thresholds, interference and extra Beacon loss together. The data of the schedule are older than those of the tuned calendar: ratio 1.664 [1.469, 1.884], and 1.637 [1.380, 1.941] in the prespecified comparison. 2 wins, 34 losses, 4 open. The gain of plan 7 holds for its own scenarios and does not extend to joint disturbances ([results](../research/README.md#joint-disturbances-plan-8)). The rule was not changed after the study.

**Audit.** Six readers went through the timing, the scheduler, the storage and restarts, the constants, the life of a network and the bench tools. They found no path that uses a nonce twice. The findings and their repairs:

| Entry | Fault |
|---|---|
| ERR-251 | The built-in sampler lost samples at some phases of the frame |
| ERR-252, ERR-253 | One worn or damaged flash sector stopped the queue or the radio |
| ERR-254 | A damaged session number of the Gateway |
| ERR-255 | The airtime reserve of the image with fixed SF7 was too small |
| ERR-256 | Two boards with one Client image lose data without a sign |
| ERR-257, ERR-258 | The bench scorer failed a healthy capture, and pages did not follow wire v10 |
| ERR-259, ERR-260 | A slow table search could stop all Beacons, and a flash write had too little time |
| ERR-261, ERR-262 | A quiet Gateway restarted its radio in a loop, and a silent Client only once |
| ERR-263, ERR-264 | Records that are refused for good filled the queue, and a replaced Client board could be refused |
| ERR-265, ERR-266 | A table that no Beacon can carry, and new samples taken for old ones after a long gap |
| ERR-267 to ERR-269 | A radio that no longer transmits was not restarted, failed retunes filled the log, and a radio start could wait without end |
| ERR-270 | The radio restart of a Client cut the Beacon that would have ended its outage |
| ERR-271, ERR-272 | One wrong or failed read of the flash hid the newest records or closed the queue |

ERR-267 to ERR-272 come from a second pass that ran the complete firmware with injected faults (`HOST_SM`). In 150 runs with clock errors of 100 ppm, lost Beacons, resets, outages, stalls and wraps, 120,328 DATA were compared with a receive window that was calculated apart from the firmware. None was outside it, and none overlapped another packet except in open slots and in slots of an old session after a Gateway restart. 38 more runs with the repairs of the others gave the same for 61,931 DATA.

The status of each is in the [error log](ERROR_LOG.md). The engine after ERR-265 and ERR-266 gives the same files as the engine of plan 8 (`393e2d7`) on seed 1, in the 123 cells of plan 7 and the 40 of plan 8, without the columns of computing time.

**Checks.** At `4d06e56`, on macOS arm64: 31 native suites in each mode, 599/599 in Adaptive Mode ([log](../../logs/test/iteration-094-native.log)) and 599/599 in Rotation Mode ([log](../../logs/test/iteration-094-native-rotation.log)), 407/407 Python tests ([log](../../logs/test/iteration-094-python.log)), and one build of the default image: 70,816 B of static RAM and 494,344 B of flash ([log](../../logs/build/iteration-094-build.log)). The fault runs of the second pass have no saved log, their numbers come from the reports of the readers. NOT MEASURED: every repair on a board, the time of a flash erase during reception, a real power cut, a radio that fails in the ways that the tests inject.

**What remains.** At a limit of 0.35 % single Clients can stay silent for hours after a fault, and a damaged NVS entry header can still start the Gateway at session 1 (ERR-254). Both need a decision on the design ([open work](../agents/STATE.md#on-the-host), [limits](OPERATIONS.md#limits-that-remain)).

## Iteration 095 wire v11, a rescue slot that follows the silent Clients

2026-12-30. Branch `claude/095-wire-v11` from `main` at `6f0175e`. Firmware `0.4.0-alpha.1`, wire v11 and schedule revision 8. No board was used. Nothing on air was measured.

**Cause.** With joint disturbances the schedule is older than the calendar because each slot depends on a Beacon that a weak link misses for hours ([record](../../logs/test/iteration-095-root-cause.md)).

**Change.** Three bits in the Beacon tell how often the rescue slot comes and with which chance a Client uses it (ADR-122, ADR-123). A Client that has measured its clock on two Beacons uses it for up to 4 h (ADR-121). A restarted Gateway puts its grid on the old rescue slot (ADR-124). DATA in a rescue slot is no answer to a table slot (ADR-125).

**Result (`MODEL`, development seeds).** Data age against wire v10 in 40 joint scenarios: 0.665 [0.609, 0.730] with the newest sample only, 0.936 [0.907, 0.966] with the default queue of eight records. In the stable cells of plan 7 both are equal. Where wire v11 is older stands in the first lines of the [record](../../logs/test/iteration-095-wire-v11-comparison.md). No study has confirmed it yet.

**Found on the way.** A review of the first version found seven faults of the firmware (ERR-274 to ERR-280) and two of the study (ERR-281, ERR-282). The study faults had hidden that wire v11 took table slots from Clients that hear the Beacon: with a full queue it delivered 0.962 of the records of wire v10, and 0.989 after ERR-280 (24 unseen seeds). Other agents than the authors read each repair.

**Checks.** At `6a92bba`, on macOS arm64: 31 native suites, 632/632 in Adaptive Mode ([log](../../logs/test/iteration-095-native.log)) and 632/632 in Rotation Mode ([log](../../logs/test/iteration-095-native-rotation.log)), 425/425 Python tests ([log](../../logs/test/iteration-095-python.log)), and one build of the default image: 71,384 B of static RAM and 496,484 B of flash ([log](../../logs/build/iteration-095-build.log)). The complete firmware also ran 30 simulated runs of 13 h or more with random faults at 1 %, with 2, 9 and 32 Clients: no record was lost from flash, no Client stayed away, no rescue packet left its slot, and ASan and UBSan reported nothing ([log](../../logs/test/iteration-095-fault-runs.log)). The slowest Client had a new record 7,276 s after the faults ended (7,187 s with wire v10).

**What remains.** With one or two Clients without a Beacon a restarted Gateway mostly hears no old packet, and they can hit its Beacons for up to 4 h. Cases of a wrong clock that no later Beacon shows stand in ERR-274. The behavior of two radios, the 7 ppm and the SF10 reception in the wide room are NOT MEASURED.

## Iteration 096 wire v11 balance and recovery

2026-12-30 WITA. Branch `claude/096-balance` from `main` at `0de4b7b9ec6b82f76f5d7c92ef86ecc230b292a0`. Firmware `0.4.0-alpha.1`, wire v11, schedule revision 8 and role schema 3.

**Repairs.** The Gateway listens for the old rescue grid in the first span and keeps the 24.022 s hold (ADR-124, ERR-276). Silent-radio retries are 600 s and the Gateway silence threshold is 4,200 s (ADR-127, ERR-287). ERR-283 to ERR-286 cover transmitter state, the displayed frame, the saved floor and the duplicate window. ERR-288 fixes the full-registry test.

**Memory.** The default image at `20493a0` uses 69,328 B static RAM and 497,556 B flash, against 71,384 B and 496,484 B at iteration 095. The margin is 2,352 B under the 71,680 B cap. The changes to storage layout in RAM gave equal engine reports and 115,240 equal trace rows across 40 joint cells at one seed.

**Model.** The 30-seed follow-up did not confirm the eight originally older cells against v10. The eight-record baseline is 3.090 [2.699, 3.537] times as old as the calendar with 24 judgement seeds and 40 joint cells. The two queue policies differ in when they may release a record. At depth zero below a 1 % Gateway limit, the tested planner variants leave the calendar ahead. [Model results](../research/README.md#iteration-096-model-results)

**Default queue.** ADR-126 gives the store turns after a held or newest queued sample. ERR-289 records the store starvation of the refused first candidate. Against original v10, final judged age is 0.397 [0.359, 0.444] and delivered share is 1.053 [1.031, 1.078]. Limits 9 and 10 are missed. Limit 3 depends on the v10 baseline. [Queue rows and verdicts](../../logs/test/iteration-096-default-queue.md#limits)

**Checks.** At `20493a0`, on macOS arm64: 31 native suites, 659/659 in Adaptive Mode ([log](../../logs/test/iteration-096-native.log)) and 659/659 in Rotation Mode ([log](../../logs/test/iteration-096-native-rotation.log)), each in four parts of 23, 57, 55 and 524. Python 446/446 in three parts of 50, 77 and 319 ([log](../../logs/test/iteration-096-python.log)). One build of the default image ([log](../../logs/build/iteration-096-build.log)). The complete firmware ran 30 simulated runs of 13 h or more with random faults at 1 %, with 2, 9 and 32 Clients, at `2255544`, which has the same `src` and `include`: no record was lost from flash and no Client stayed away. The slowest Client had a new record 4,170 s after the faults ended (7,276 s in iteration 095). ASan and UBSan reported nothing in the fault-injection, span-evidence and virtual-bench suites, one nine-Client run, and in both modes of the delivery, runtime, recovery and radio-driver suites. In three of the 30 runs, all with seed 22, five rescue packets left their slot by up to 254 ms, against none in iteration 095 (ERR-292, OPEN). Six records in two runs and three in each of the four runs with seed 22 were given twice in one Gateway session, against none in iteration 095. ADR-126 describes this cost. [Fault runs](../../logs/test/iteration-096-fault-runs.log)

**Open.** Plan 9 has not run. Board recovery, timing, range and all other on-air results are NOT MEASURED. See [current work](../agents/STATE.md#open-work).

## Iteration 097 a filled queue empties again

2026-12-30. Branch `claude/097-drain` from `main` at `189a7ea`. Firmware `0.4.0-alpha.1`, wire v11, schedule revision 8 and role schema 3, all unchanged.

**Change.** The planner of the Gateway gives a Client whose backlog bit is set its slots one rest apart if its period is below two rests, except in a crowded table (ADR-128). This repairs ERR-291.

**Result.** After an outage the queue fell to one record or none in each 10 min of an hour in 80 of 80 runs of the complete firmware, against 25 of 80 before (`HOST_SM`). All six limits of the repair are met. The age in the 40 joint cells is 0.994 [0.985, 1.001] times that of iteration 096, which holds 1 (`MODEL`). Two candidates were refused as improvements of the age before that. The first check of the cure and of the development cells used seeds that earlier trials had used, so both ran again on fresh ones. A second reader accepts the code and found a loss that the limits did not count: in some mixed networks the Clients with the longer report period get older data, 1.156 [1.088, 1.227] times in the worst cell (`MODEL`, ERR-293, OPEN). A changed guard was judged once and missed one limit, so the judged form is merged as it is. [Record and rows](../../logs/test/iteration-097-drain.md) · [Limits and seeds](../agents/HISTORY.md#scope-of-iteration-097)

**Grid move after a restart.** A comparison over all Clients found no rule that beats the present one. ERR-292 is now an accepted limit, without a change of the code (ADR-124). [Record](../../logs/test/iteration-097-grid-move.md)

**Plan 9.** The tool gives the v11 and the v10 arm the planner of the frozen firmware. Without this it would have measured the planner of iteration 096. The plan has a dated note. Nothing of it has run.

**Pages.** A record can go out twice between two Beacons if a Client has more than 64 open attempts. The pages said "once". They now also tell the payload of 32 B from the reading of 26 B in it.

**Memory.** The default image at `10d29692` uses 69,328 B static RAM and 497,304 B flash, against 69,328 B and 497,556 B at iteration 096. The margin is 2,352 B under the 71,680 B cap.

**Checks.** At `10d29692`, on macOS arm64: 31 native suites, 666/666 in Adaptive Mode ([log](../../logs/test/iteration-097-native.log)) and 666/666 in Rotation Mode ([log](../../logs/test/iteration-097-native-rotation.log)), each in four parts of 24, 58, 56 and 528. Python 453/453 in three parts of 52, 78 and 323 ([log](../../logs/test/iteration-097-python.log)). One build of the default image ([log](../../logs/build/iteration-097-build.log)). The commit after it changes documents, logs, the memory figure and the name of the build log in its script. The complete firmware ran 30 simulated runs of 13 h or more with random faults at 1 %, with 2, 9 and 32 Clients, at `c6830524`, a trial merge with the same `src` and `include`: no record was lost from flash, no Client stayed away and no packet left its slot. The slowest Client had a new record 4,170 s after the faults ended, as in iteration 096. Five and four records were given twice in one Gateway session in the two runs with 32 Clients, against five and none before, and one in each of five runs with nine Clients. In 14 further pairs with 32 Clients it was 45 against 46. ASan and UBSan reported nothing in 18 fault-injection, 58 span-evidence and 24 virtual-bench tests and one nine-Client run. [Fault runs](../../logs/test/iteration-097-fault-runs.log)

**Open.** ERR-293, plan 9, and the time of the second search on a board. Everything on air is NOT MEASURED.

## Iteration 098 the planner is frozen

2026-12-30. Branch `claude/098-freeze` from `main` at `db58dbd6`. Firmware `0.4.0-alpha.1`, wire v11, schedule revision 8 and role schema 3, all unchanged.

**Question.** Does the drain rule of ADR-128 without its shorter step still empty the queue, and does it take the loss from the neighbours (ERR-293)? One form, limits fixed before the first run.

**Result.** Refused. The loss is gone (worst 1.006 [0.995, 1.016], `MODEL`), but in a network of 16 Clients the queues do not empty: 0.914 more records per Client than with the rule of 097 at 30 s and SF7, limit 0.5 (`HOST_SM`). The rule of 097 is frozen for plan 9. The same runs show for the first time that its cure also works in a network. [Record and rows](../../logs/test/iteration-098-step.md) · [Limits](../agents/HISTORY.md#scope-of-iteration-098)

**Rescue DATA in a dead span (ERR-294).** An outside review found that a dead span erased what rescue DATA of the same span had told: the record, its time, the next sample and the last send time. The Gateway then gave the Client up to 7 table slots for a sample that had already come. Now only the misses of the table go back. In the 40 joint cells the mean age is 1.0003 [0.9929, 1.0077] times that before (`MODEL`, 12 development seeds), so no change of the age is shown. The judged comparisons of iterations 095 to 097 ran with the fault.

**Test support.** The replay of a Gateway log took rescue DATA for an answer to a table slot, which the firmware does not since ADR-125. A log with rescue DATA gave other tables. `recorded_rescue_data_is_no_answer_to_a_slot` fails with the old replay.

**Generated changes.** A script drew 150 changes of `multiclient_link.cpp`, function by function, and the tests had to notice them. 21 are equal in behavior. Of the other 129 the older tests noticed 85, and after all new tests 106. The other 23: 9 change only a log or a count, 11 touch nothing that a page promises, and 3 (changes 126, 1 and 107) have no test because they change nothing today. For 126, an echo that makes a Beacon invalid or too long, that rests on reading and a probe with 0 of 972 echoes, and for 1 and 107 on the present radio profiles. A new profile needs a new look at them. No fault of the present code was found. The draw is even over functions and not over lines, the list ran in Adaptive Mode only, and not every survivor got the long cases. So the counts say how well the tests see such changes, not that the code is right.

The test of ERR-294 depended on the random numbers of the tests before it: 8 of 31 other seeds failed. In all eight the test was too strict and no fault of the firmware was found: in three no rescue DATA came in a dead span in time, and in five the Client was silent already and the early slots were its probes. The changed test passes with 200 of 200 seeds, and with 0 of 200 without the repair.

**Plan 9 held.** On 30 December 2026 plan 9 was stopped before its freeze. Only its timing preflight had run. No seed of the plan had run a tuning or an evaluation, so no result existed. An outside critic had found two faults: the calendar was weaker than its plan, and the tool could lose or mix rows. The plan has a dated amendment for each change.

*The calendar* (`MODEL`, engine only, the firmware is not touched):

| What was wrong | What changed |
|---|---|
| Window: a slot pays for a guard over its whole hold, up to 7,200 s, but the engine refused each launch that was 60 ms late and stopped receiving 80 ms after the slot. A clock error of 16 ppm reaches 60 ms after 3,750 s. | `fixed_launch=1`: a packet may start and end later by half of the guard, beside these times. The other half is for a next Client that is early. |
| Expiry: a frame without a sync lost its first slots 0.6 s too early. | The hold ends at the time of the slot. |
| Moment of the sample: 40 ms before the launch, in v10 and v11 at the launch. | At the launch. The age changes by at most 0.04 %. |
| Airtime limit: the table gave slots to Clients whose limit let them send nothing, up to 48 % of the slots in one network. The planner of v10 and v11 knows the limit. | The tuning also chooses `fixed_airtime`: 1 keeps the slots of a Client as far apart as its limit asks. There are six searches in place of three and 231,936 engine calls in place of 120,016. The old searches stay whole. |

Both options are 0 unless a scenario asks for them, so older studies keep their results. Development seeds, 30 December 2026:

| Case | Age, new against old calendar |
|---|---|
| Hold of 7,200 s, sync each 120 s, guard 32 us per s, not tuned, mean of six cells, full window | 0.871, cells 0.811 to 0.941 |
| Hold of 3,600 s or 240 s, not tuned | 1.000 |
| Tuned winner at 4,000 ppm with the airtime choice, against the winner without it, on the 20 tuning seeds | 0.956 without a queue, 0.954 with eight records |
| The same two winners on 24 other seeds | 0.942 [0.917, 0.968] and 0.952 [0.922, 0.984] |
| Tuned winner at 30,000 ppm | 1.000 |

The first two rows were measured before the repair of the expiry. All rows were measured before the last repair of the table: if every Client of a frame waits for airtime, the next slot now starts when the first one may send. At 4,000 ppm, on eight development seeds, this changes the age by 0.984 to 1.002 times at five fixed settings and by 0.995 to 0.998 times for the two winners. The tuning was not repeated after it. Not examined: the other 26 cells, and v11 against the new winners. A second reader found the wrong expiry and the unused rest of a frame, and accepted the last form.

*The tool* could lose rows after a failure, mix rows of two binaries, and accept a results file without its rows. It now saves each outcome, compares the commit, both binaries and each input file at the start, at each resume and before the results, refuses rows without an identity or with impossible values, and makes the results again from the rows. It does not catch a binary that is swapped and put back within one run.

**Memory.** The default image at `b8f1ab84` uses 66,768 B static RAM and 497,392 B flash, against 69,328 B and 497,304 B at iteration 097. The margin is 4,912 B under the 71,680 B cap.

**Checks.** Fault runs at `c899a078`: 30 simulated runs of 13 h or more at 1 %, with 2, 9 and 32 Clients. No record was lost from flash, no Client stayed away and no rescue packet left its slot. ASan and UBSan reported nothing in one nine-Client run, 18 fault-injection, 60 span-evidence and 24 virtual-bench tests ([log](../../logs/test/iteration-098-fault-runs.log)). The image and the native tests ran at `b8f1ab84` and the Python tests at `6218f6c1`, on macOS arm64. `git diff` shows no difference in `src`, `include`, `test` and `platformio.ini` between the two. 31 native suites, 678/678 in Adaptive Mode ([log](../../logs/test/iteration-098-native.log)) and 678/678 in Rotation Mode ([log](../../logs/test/iteration-098-native-rotation.log)), each in four parts of 24, 65, 57 and 532. Python 473/473 in three parts of 53, 95 and 325 ([log](../../logs/test/iteration-098-python.log)). One build of the default image ([log](../../logs/build/iteration-098-build.log)). The third Python part first ran in a checkout without the RadioLib source, where one test was skipped. It ran again in full where the source is present, and that run is in the log. The commits after `6218f6c1` change documents, logs, the memory figure and the name of the build log in its script.

**Open.** ERR-293, ERR-295 (misses after DATA in a reserved slot, small), plan 9, and the time of the second search on a board. Everything on air is NOT MEASURED.

### Plan 9 of iteration 095 has run

Added on 30 December 2026. Freeze commit `2d8c079b`, engine `90630206`. The one run gave 227,856 rows and no failure in 4.4 h of engine time in sum.

**Result: worse** (`MODEL`). In 20 unseen networks with joint disturbances the data of wire v11 with the default queue are 1.8126 [1.7420, 1.8859] times as old as those of the tuned calendar, and [1.4119, 2.3269] over the scenarios. From 1 % on the ratio is 1.703 [1.545, 1.876]. Against wire v10 with the same planner and queue rule it is 0.519 [0.486, 0.554]. [Record, rows and hashes](../../logs/test/iteration-095-plan-9.md)

**Correction.** Iterations 095 and 096 reported no difference from the calendar at a Gateway limit of 1 % and above (0.937 [0.868, 1.009] and 1.048 [0.984, 1.121]). Those numbers stand for their development cells. They do not hold in unseen networks, and plan 9 replaces them as the statement on the calendar.

**Checks.** The tables come from the saved rows with `python -m tools.plan9_record --check`. All 868 comparisons made from these rows equal the results file of the run. A second script, written by another agent, gave the same numbers from the database. Python 477/477 at `8fa80391` in three parts of 53, 95 and 329 on macOS arm64 ([log](../../logs/test/iteration-095-plan-9-python.log)). The commit after it changes documents and this log only. No native test and no firmware build ran, because no engine, firmware or plan changed.

**Open.** Why weak Clients lose so much. Plan 9 shows the size of the loss and does not isolate a cause.

## Iteration 099 the last change of the rule is refused

2026-12-31. Branches `gedxxe/099-report` and `gedxxe/099-repairs` from `main` at `0ab870b934a8f4373965d3368c25c51d1a48d1da`. Firmware `0.4.0-alpha.1`, wire v11, schedule revision 8 and role schema 3.

**Question.** Can one more change of the rule lower the loss of weak Clients that Plan 9 found?

**Result.** No. Queue turns 1:1 together with a Beacon SF for each network gave 0.752 [0.736, 0.769] of the age of stock v11 in the 20 joint cells (`MODEL`). After a Gateway restart the first new record came 1.313 [1.266, 1.362] times as late (`HOST_SM`, limit 1.15), so the candidate was refused before the judgement. The rule is frozen. Repaired without a change of the rule: ERR-298, ERR-301, ERR-302. [Record](../../logs/test/iteration-099-candidate.md)

**Checks of the repairs.** At `82b5852a` on macOS arm64 `test_delivery` 92/92, `test_span_evidence` 68/68, `test_virtual_bench` 25/25 and the wire span suite 16/16 in both modes, and the secure Heltec image built. No board test. The nightly job then found a fault in its own restart experiment (ERR-303), repaired with a short test in the ordinary suite.

**Report.** The report uses the wire v11 Beacon header in Propositions 2 and 3 (ERR-296). It describes the current planner, queue, launch and link rules in Algorithms 1 to 4. The model interventions isolate contributions from the SF9 Beacon and rescue-slot collisions. The open-slot collision count gives no estimate of its contribution. The A4 scorer includes the time for the last Beacon in the outage limit and the upper bound for observing `LINK_LOST` (ERR-297). The operator pages give the timing in English and Chinese.

The worker ran the checks on macOS arm64. Python 3.11.18 passed 484/484 after restoring three archived Plan 7 rows omitted from Table 8. Apple Clang 21.0.0 passed `test_runtime` 42/42, `test_span_evidence` 66/66 and `test_delivery` 85/85 in both Adaptive and Rotation Mode. Zero tests skipped. [Python log](../../logs/test/iteration-099-report-python.log) · [Native log](../../logs/test/iteration-099-report-native.log)

Consistency, inventory, claims, figures and four record checks passed. The worker rendered and inspected four algorithm PNGs and the eight updated SVGs. A separate reviewer checked the earlier report and figures and found the issues corrected here. The final corrections were checked by their author only.

The firmware image and remaining native suites were not run. Board recovery, timing, range and other on-air behavior are NOT MEASURED. G5 stays open for review and board evidence.
