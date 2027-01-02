# Build memory

[Decisions](DECISIONS.md) · [Error log](ERROR_LOG.md) · [Status](ASSURANCE.md#status) · [Log index](../../logs/README.md)

One entry for each iteration that changes code, documents or evidence,
also when it failed. This page holds the latest entries in full and an
index of the older ones. The full text of iterations 000 to 085 is in the
[snapshot](https://github.com/gedxxe/Adaptive-LoRa/blob/0f961f84a2a22dcfda1bbc4363ec5a00416ea22a/docs/en/BUILD_MEMORY.md), or in
`git show 0f961f8:docs/en/BUILD_MEMORY.md`. Iterations 086 to 088 are in full at
[commit `c558ae8`](https://github.com/gedxxe/Adaptive-LoRa/blob/c558ae8/docs/en/BUILD_MEMORY.md#iteration-086-formula-notation-and-figure-audit).
Iterations 089 to 094 are in full at [commit `cf534d5d`](https://github.com/gedxxe/Adaptive-LoRa/blob/cf534d5d2bf98aed992919ed200b0e6c7cd4dc68/docs/en/BUILD_MEMORY.md#iteration-089-wire-v8-and-adaptive-mode).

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
| 089 | <a name="iteration-089-wire-v8-and-adaptive-mode"></a><a name="2026-12-27-third-wire-v8-model-run"></a><a name="2026-12-27-review-rounds"></a><a name="2026-12-27-second-review-wave-and-fourth-wire-v8-model-run"></a><a name="2026-12-27-final-checks"></a><a name="2026-12-27-fifth-wire-v8-model-run"></a><a name="2026-12-27-third-review-and-final-checks"></a>[Wire v8 and Adaptive Mode](https://github.com/gedxxe/Adaptive-LoRa/blob/cf534d5d2bf98aed992919ed200b0e6c7cd4dc68/docs/en/BUILD_MEMORY.md#iteration-089-wire-v8-and-adaptive-mode) |
| 090 | <a name="iteration-090-wire-v9-and-one-beacon-for-a-span-of-frames"></a>[Wire v9 and one Beacon for a span of frames](https://github.com/gedxxe/Adaptive-LoRa/blob/cf534d5d2bf98aed992919ed200b0e6c7cd4dc68/docs/en/BUILD_MEMORY.md#iteration-090-wire-v9-and-one-beacon-for-a-span-of-frames) |
| 091 | <a name="iteration-091-tools-and-logs-of-wire-v7-removed"></a>[Tools and logs of wire v7 removed](https://github.com/gedxxe/Adaptive-LoRa/blob/cf534d5d2bf98aed992919ed200b0e6c7cd4dc68/docs/en/BUILD_MEMORY.md#iteration-091-tools-and-logs-of-wire-v7-removed) |
| 092 | <a name="iteration-092-audit-second-simulator-and-diagnosis-of-the-weak-cells"></a>[Audit, second simulator and diagnosis of the weak cells](https://github.com/gedxxe/Adaptive-LoRa/blob/cf534d5d2bf98aed992919ed200b0e6c7cd4dc68/docs/en/BUILD_MEMORY.md#iteration-092-audit-second-simulator-and-diagnosis-of-the-weak-cells) |
| 093 | <a name="iteration-093-wire-v10-five-parts-against-the-weak-cells"></a>[Wire v10, five parts against the weak cells](https://github.com/gedxxe/Adaptive-LoRa/blob/cf534d5d2bf98aed992919ed200b0e6c7cd4dc68/docs/en/BUILD_MEMORY.md#iteration-093-wire-v10-five-parts-against-the-weak-cells) |
| 094 | <a name="iteration-094-agreement-of-firmware-and-model"></a><a name="joint-scenarios-audit-and-repairs-of-iteration-094"></a>[Agreement of firmware and model](https://github.com/gedxxe/Adaptive-LoRa/blob/cf534d5d2bf98aed992919ed200b0e6c7cd4dc68/docs/en/BUILD_MEMORY.md#iteration-094-agreement-of-firmware-and-model) |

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

## Iteration 100 audit, documents and paper

2026-12-31, merged with pull request 75 (`081e9197`). Integration branch `claude/100-audit` from `main` at `cf534d5d2bf98aed992919ed200b0e6c7cd4dc68`. Firmware `0.4.0-alpha.1`, wire v11, schedule revision 8 and role schema 3, all unchanged. No rule, packet format or result of Plan 9 changed. [Scope](../agents/HISTORY.md#scope-of-iteration-100)

**Firmware.** `RF_PROFILE` gives the load error of a refused role record (ERR-167, `fda95d13`), with a test in `test_runtime`. No board ran it.

**Delivery and security.** 65 host runs of the complete firmware with 1 to 3 Clients, random losses, restarts, 1,906 cuts inside flash writes and, in 45 of them, replayed Beacons or older flash copies: 12,946 accepted records and none lost (`HOST_SM`). The program of these runs is not in the repository. No nonce repeated, except in runs in which an older flash copy was written back to a Client and a Beacon of the same session was replayed (4 of 4,468 DATA). The threat pages now name this and that the Gateway can then take new records for repeats (`456bcc6c`, `ee09abd9`). Three tests did not see a break that they should have seen: the read-back of the Client boot counter, the place of a record refused for its size, and the nonce of the span tests. Each now fails with the break (`3cfa5c63`, `d8bc7d43`). The firmware was right in all three.

**Virtual bench.** Its nonce check compared the whole header and so missed two DATA of one Client in one frame with different slots, SF or length. It now compares Client, session, frame and boot number (ERR-308, `49366237`). A new test applies random resets, outages and packet loss: 72 seeds in Adaptive Mode and 30 in Rotation Mode lost no accepted record and repeated no nonce ([log](../../logs/test/iteration-100-random-faults.md)). The nightly job now also starts when only its own tests change (`7bc9309e`).

**Deliberate breaks.** 40 lines of the firmware were broken one at a time, in the airtime account, slots, ACK, duplicate filter, queue, counters, wait bound, session, calendar and flash. The tests of `cf534d5d` with the repaired virtual bench saw 34 of them. Five more have a new test that fails with the break (`299d5717`, `6924b307`, `edf00769`), among them a list that leaves out Clients past the wait limit. The last one changes nothing alone: a Client that also uses an open slot before a later slot of its own is stopped in `planClientFrame()` and in `planOpen()`. A new test fails if both checks are missing (`bbf1e0e3`). The firmware was right in all 40 places.

**Schedule.** The formulas, the four algorithms and the planner were derived or read again and agree, apart from one value of the old header in section 6 (ERR-296, `38773feb`). The schedule replay refused correct tables with a list of first frames (ERR-306, `065102dc`). In 20 new networks with 2 to 24 Clients the age in the firmware is 1.003 [0.991, 1.015] times that of the engine (`HOST_SM` against `MODEL`, newest value only), and 14,600 replayed spans have no difference. A truncated rest in the frozen planner stays open and is out of reach of each accepted profile (ERR-307). The notes on ERR-293, ERR-295 and ERR-299 give a larger harm than before.

**Numbers.** Programs that use no code of the repository computed the tables of Plans 7, 8 and 9 and the judged rows of iterations 095 to 099 again from the raw rows. The values agree. The description of the headline did not: it is a geometric mean of paired ratios, and three development intervals hold 1 with a t interval (ERR-304, `91036c9a`, `8df5f922`). Without archived rows and not computed again: 1.237, 1.448, 1.064 and 1.252 of iteration 096. The ages of the candidate of iteration 099 got their [rows](../../logs/test/iteration-099-candidate-model.csv) and agree with them. The queue part alone has 12 seeds and not the 11 that its page names.

**Documents.** Error entries ERR-164 to ERR-272 that are closed and iterations 089 to 094 moved to their index, with the full text at `cf534d5d`. The [first tests on boards](BENCH_RUNBOOK.md#the-first-tests-in-order) have one order, and the [handoff page](../agents/README.md#continue-on-another-computer) says how to continue on another computer. The workflow [`windows.yml`](../../.github/workflows/windows.yml) runs the setup page on Windows up to the serial port.

**References.** The references and the RF sources were checked again at their source on 31 December 2026. References 90 to 93 are new, 86 to 89 are complete, and the [reading list](../references/README.md) gives the status of each. The sentence on Light was wrong (ERR-305, `a27e8571`). Reference 93 (doi 10.1016/j.adhoc.2026.104366) was read in full. The author then obtained ten more works, among them 9, 19, 25, 70, 73, 75 and 91, and none has all parts of the first contribution. Of the work with doi 10.1016/j.pmcj.2026.102250 only the preprint was read, and the published version has to be compared before a submission. Works 41 and 68 still have to be fetched by a person.

**Checks of the documents.** `check_consistency.py`, `inventory.py`, `claims --check`, `figures.draw --check` and the record checks passed on macOS arm64. The complete check of `main` after the merge is in the [state](../agents/STATE.md#present-numbers). At `c5998a88` the default image was built on macOS arm64 (66,768 B static RAM, 497,648 B flash), all 31 native suites passed with 699/699 in each mode, and 487/487 Python tests passed ([logs](../../logs/README.md)). The commit after it changes documents, logs and the log path of one figure.

**Open.** The paper. Everything on air is NOT MEASURED.

## Iteration 101 wire v11 in the basic networks, and the open faults

2026-12-31. Branches `claude/100-wait-bound`, `claude/101-stable` and `claude/101-faults` from `claude/100-audit`. Firmware, wire, PHY and NVS schema unchanged. All results are `MODEL` on networks and seeds that were used before, checked by their author only.

**Basic networks.** Wire v11 ran in the 123 networks of Plan 7, in which only v10 had run against the calendar. In the 21 networks of the plane the age is 0.976 [0.974, 0.978] times that of the tuned calendar. The value of v10, 0.976 [0.974, 0.977], rounds to the same. With drifting links it is 0.844 [0.821, 0.867], where v10 had 1.020 [0.976, 1.067]. [Record](../../logs/test/iteration-101-basic-networks.md)

**Joint networks.** In the 20 networks of Plan 9, on 12 development seeds, calendars with a guard of 200 us for each second and with wrong periods stay younger than v11 in the mean. Pure ALOHA, tuned for each network, is younger too: v11 has 1.972 [1.901, 2.046] times its age and delivers 45.7 % of the samples against 34.4 %. Same record.

**Open faults.** With ERR-293, 295, 299, 300 and 307 repaired in the model the age is 1.013 [0.998, 1.028] times that of stock v11 in the 20 joint networks, so these repairs do not take the loss away there. [Record, rows and patches](../../logs/test/iteration-101-faults.md)

**Causes.** With every Beacon heard and the queue order of the calendar with at most nine sends, both given to the model, the ratio to the calendar is 0.839 [0.811, 0.869] against 1.802 [1.703, 1.907] for stock v11. These arms have knowledge that no device has. [Record](../../logs/test/iteration-101-ladder.md)

**Analysis.** The bound on the wait now also holds with DATA in rescue slots (ERR-309, `e3c8f19a`, `769e8c5c`). The [exponent of the score](../../logs/test/iteration-100-score-exponent.md) was varied from 1 to 3.

**Not run.** No firmware build and no native suite, because no firmware changed. On air: NOT MEASURED.

## Iteration 102 documents before the move to a second computer

2026-12-31, open. Branch `claude/102-docs` from `ae038426`. Firmware, wire, PHY and NVS schema unchanged. [Scope](../agents/STATE.md#scope-of-the-current-iteration)

**Fresh clone.** Simulated on macOS arm64 with `core.autocrlf=true`: 567 files, no CRLF, no two names that differ only in case, no name that Windows reserves, longest path 73 characters, 173 MB on the disk. The consistency, inventory, claims, figure and Plan 9 checks pass in it. Every tool option, script and build environment that a current page names exists. The command blocks of the English and Chinese setup pages are equal. No PowerShell ran here. The [Windows job](https://github.com/gedxxe/Adaptive-LoRa/actions/runs/52882015152) ran them on the head of pull request 75.

**Setup page.** Its order is now computer, boards, ports, upload, site permission (B8), credentials, so a new computer is ready before the first stop. It has a way without `winget`, a test for the short folder before the clone, and the expected output of the version and port checks. The installers without `winget`, the driver and a board on Windows were not tried.

**Without a network.** With the network denied, a build of the default image after one changed file passed in 7 s. The first build in a new clone stopped at the download of RadioLib, although the toolchain was installed.

**Report.** Parameters, frame layout, timing, queue, SF rule and open slots of the [report](../research/README.md) were compared with `src/` one by one. No value differed. A second reader found five places that left out a condition: retry after a missed Beacon, silence, open feedback, the Clients that count for the rescue rule, and the queue turns. They are added.

**Open errors.** ERR-008, ERR-010, ERR-108 and ERR-139 were open without a repair to make. Each was read again in the code:

- ERR-008: the radio guards and the watchdog are configured, but not every SDK call has a limit. RadioLib waits at most 1 s for BUSY before and after a command, `RadioHal` limits the radio start (ERR-269), SET_TX of a slot checks BUSY and its deadline without a wait (ADR-095), flash writes stay in quiet windows, and the watchdog resets a loop of 5 s, outside the radio start. The times of the SDK and of the loop need B3 and B6.
- ERR-108: `src/main.cpp` replaces the two core dump functions of the SDK, and `src/app/no_core_dump.ld` stops a link without them. Left are the erase of old dumps and the crash check of B6.
- ERR-139: `RadioDriver::transmit` reserves the airtime and 2 s in the account before a radio command and never charges more than that afterwards (ADR-094). Left is the measurement of B10.

### Serial output (ERR-010)

Closed for one fault only: a computer that does not read cannot stop the loop. The entry was written for the USB driver of the ESP32-S3. The present image has `ARDUINO_USB_CDC_ON_BOOT=0`, so `Serial` is UART0 behind the CP2102, without a transmit ring buffer and without flow control. `SerialLogger::drain()` runs in the loop only and writes at most the free bytes of the hardware FIFO, and never more than 128 B. These take 11.1 ms on the wire at 115,200 baud (`ANALYTICAL`), and the UART sends them whether or not a computer reads.

This is the time on the wire and not the longest wait. `uart_tx_all` of ESP-IDF 5.5.5 also takes a mutex and the semaphore of the FIFO without a time limit, and the console of the SDK uses UART0 too. How long this takes on a board, and the time of a loop pass, stay in ERR-008 with B3.

### Repairs of the schedule

Branch `claude/102-faults` from `ae038426`, with `claude/102-wait` merged. Wire, PHY, parameters and NVS schema unchanged. [ADR-131](DECISIONS.md#adr-131---four-faults-of-the-frozen-schedule-are-repaired)

- `43c0f89d` repairs ERR-295, ERR-299 and ERR-307 in `span_schedule.h` and `demand_schedule.h`, with their users in `multiclient_link.cpp`, `schedule_replay.h` and the engine. `41a9fc3d` and `f849e8d1` repair ERR-300 in `payload_queue.cpp` and the engine. Each new test failed before its repair.
- A second agent read the code. It found that the first form of ERR-300 still counted a held sample on its way. That is `f849e8d1`.
- Regression on used networks (`MODEL`): joint 0.995 [0.984, 1.007], weak links 1.000 [0.979, 1.021], plane 1.000 [1.000, 1.000] of the age before. The share falls by 1.14 points in N07, a cost of ERR-299. [Record](../../logs/test/iteration-102-repairs.md)
- ERR-293 is an accepted limit now.
- Two older tests of the held sample failed, because ERR-295 changes the ratio that they limit. Their new limits were set after the result (`c3e6250e`). [Record](../../logs/test/iteration-102-repairs.md#two-older-tests)
- Checks on macOS arm64: both images build ([log](../../logs/build/iteration-102-build.log)), the native suites pass 704/704 in [Adaptive](../../logs/test/iteration-102-native.log) and [Rotation Mode](../../logs/test/iteration-102-native-rotation.log), the [Python tests](../../logs/test/iteration-102-python.log) 493/493. Consistency, inventory, claims and figures pass. 72 runs with random faults lost no accepted record (`HOST_SM`). No sanitizer run, no board: on air NOT MEASURED.

## Iteration 103 audit after the first board pair

Branch `claude/104-night-audit` from `574d96af`, with the worker branches `codex/104-log-drop`, `codex/104-capture-reset` and `codex/104-scorer-faults` merged. Wire, PHY, parameters, NVS keys and schema unchanged. The board results stay in the private run record; this entry names only what changed in the repository.

- ERR-311: `SerialLogger` keeps whole lines in a byte ring of 10,240 B, the same storage as 16 lines of 640 B. A host test of the startup path reproduced exactly six dropped lines before the repair. A drain can now end inside a line, so the virtual bench, which searched each drain alone, missed one `RADIO_RESTART` in Rotation Mode; it now searches whole lines.
- ERR-312 and ERR-313: the scorer reports NOT MEASURED for a limited Gateway without `AIRTIME` status and requires `tx_allowed=1` on every RF profile line. The join no longer carries a reception across a Gateway BOOT or another Client boot, and gives a DATA_TX without a session only the one Gateway session of a capture without a Gateway BOOT. Both measured captures of the pair score as before.
- ERR-315: the scorer also finds the listening first span of a session by a link status with frame 0, for a capture that opened after the `V11_SESSION` line.
- ERR-316: a Gateway never reports that it searches for a Beacon, so its display no longer shows SEARCH.
- ERR-314: the delivery store reads a committed snapshot with wrong contents twice more before it calls it damaged.
- `tools/capture_bench.py --reset ROLE@SECONDS` pulses EN through RTS with DTR low for 100 ms on the open port and records the pulse in `capture.json`. `--seconds` is limited to 604,800.
- An audit of the secure link (DATA key and nonce, epochs, session and boot counters, tag compares, Beacon signature) found no fault. Read by one reviewer only.
- Checks on Windows: the native suites `test_delivery`, `test_runtime` and `test_serial_logger` pass 148/148 with a Zig compiler in place of MinGW 6.3, the capture, join and scorer tests pass, consistency passes. CI on Linux is the reference.

## Iteration 104 bench tools and board runs

Pull requests 83 to 91 from `8bc37253`. Wire, PHY, parameters and NVS schema unchanged. The errors are [ERR-317](ERROR_LOG.md#err-317---a-killed-capture-leaves-its-recorded-serial-logs-unscorable) to ERR-339.

### Iteration 104 board runs

2027-01-01. One V3.4 Gateway and one V3.4 Client ran at close range on
one desk with their antennas. The site was authorized under B8. Both ran
Adaptive Mode with `ID_920_923` on image `695badbf`, with the same `src/`
as `37dc22af`. The startup capture had `log_dropped=0` on both roles.
`tools/bench_acceptance.py` exited 0 on each of the four scored captures.

| Run | Capture | Acceptance |
|---|---:|---|
| `reset-gateway` | 3,600 s | PASS. Gateway reset at 600 s. Gateway BOOT met the scorer limit. The first Beacon TX followed the startup airtime hold. The Client received a Beacon and sent DATA at the first of 8 eligible opportunities. The Client accepted the matching ACK. |
| `reset-client` | 3,600 s | PASS. Client reset at 600 s. |
| `reset-both` | 3,600 s | PASS. Both boards reset at 600 s. |
| `steady` | 21,600 s | PASS for every measured check. 274 Beacons, 2,873 closed frames, 960 joined slots and 0 accounted airtime violations. Both roles reported HEALTH OK and `log_dropped=0`, with 0 BOOT events and 0 radio restarts. |

The scorer uses host receipt times for reset recovery. Recovery times and
cross-board receipt jitter are recorded with the paper evidence. Absolute
serial delay is NOT MEASURED. In the steady run, Client verification passed
the B2 limit of 300 ms. Both roles logged `SECURITY_TIMING` and
`SECURITY_MEMORY`. Timing values and memory reserves are recorded with the
paper evidence. Range, several Clients and RF instrument checks are NOT
MEASURED.

Related pull requests cover the [bench queue](https://github.com/gedxxe/Adaptive-LoRa/pull/83),
[OLED diagnostics](https://github.com/gedxxe/Adaptive-LoRa/pull/84),
[reset recovery scoring](https://github.com/gedxxe/Adaptive-LoRa/pull/85),
[Windows tools](https://github.com/gedxxe/Adaptive-LoRa/pull/86)
and the [G5 review](https://github.com/gedxxe/Adaptive-LoRa/pull/87).

### Iteration 104 night runs

2027-01-02. The same pair, place and profile, with the Client on image
`b07dd535` and a registry of one Client.

| Run | Gateway image | Capture | Acceptance |
|---|---|---:|---|
| Adaptive, steady | `heltec_wifi_lora_32_V3_secure` | 9,000 s | PASS for every measured check. 114 Beacons, 0 BOOT events. |
| Rotation, Gateway reset at 600 s | `heltec_rotation` | 7,141 s of 9,000 s | INCOMPLETE, no pass. An operating system upgrade restarted the computer. Scored with `--allow-incomplete`: 58 Beacons, 906 closed frames, 0 accounted airtime violations. Delivery, duplicates and Gateway reset recovery PASS, recovery at the second of 8 eligible opportunities. `configuration` FAIL, because the Client log has one `STATUS` line and the check needs two. |

The Gateway logs were replayed with `test_schedule_replay` and the repair of
ERR-339, each from its last session start. The Rotation capture gave 53
complete slot tables and the Adaptive `reset-gateway` capture of 2027-01-01
gave 33, all equal to those of the host. The Adaptive log has two more spans:
the first only listens, and the capture ended within the last. With one registered Client a table has little choice of
Client, so this does not replace the B14 runs with a registry of 128.
The runbook asks the operator to pause Windows Update for a run over night.
This was not done.

## Iteration 105 one set of tools for macOS, Linux and Windows

Branch `claude/106-portable` from `cd8b4a14`, after the work of iteration 104 on Windows. Firmware, wire, PHY, parameters and NVS schema unchanged.

- ERR-340: one test of `tools/bench_queue.py` failed on macOS. Found by the first run of the complete Python tests there after iteration 104. 530 of 531 passed.
- `tools/experiments/study_io.py` chooses `lockf` or `flock` for the study runners. Before, `tools/v10_joint_study.py` and `tools/v11_unseen_study.py` stopped on Linux, which has no `lockf`. The command on macOS is the same as before, and the runs of plans 8 and 9 stay as they are.
- `tools/test_selector_port.py` and `tools/radiolib_airtime_crosscheck.py` find the compiler like the other tools.
- CI runs the Python tests, the document checks, the claims and the pins on macOS and Windows too ([CI](CI.md)).
- README, CHANGELOG, the report, the claims and the operation page said that no board has run the firmware. They now name the [close-range runs](#iteration-104-board-runs) and what is still NOT MEASURED.

Checks at `3a3f92f6` on macOS arm64: both images build ([log](../../logs/build/iteration-105-build.log)), and the native suites pass 729/729 in [Adaptive Mode](../../logs/test/iteration-105-native.log) and [Rotation Mode](../../logs/test/iteration-105-native-rotation.log).

## Iteration 106 readable documents

2027-01-02. Three Codex workers rewrote the pages that describe the present state, and a Claude supervisor reviewed and joined their branches. Firmware, wire, PHY, parameters and NVS schema unchanged.

- The pages open with what a reader looks for, and connected prose replaces rows of short sentences. README went from 3,898 to 1,841 words and the research report from about 38,400 to 24,800. The detail of wire v7 to v10 moved from the report to its recorded runs, which the report links.
- The abstract and the conclusion of the report now also name the younger data of tuned ALOHA in the joint networks.
- Several pages still said that no board had run the firmware, and some called ERR-293 open. They now name the [board runs](#iteration-104-board-runs) and the accepted limit.
- Dated records (this page, the error log, the decisions, the study plans and `logs/`) were not rewritten.
- The Python tests pass on macOS arm64, 533 of 534 with one skipped ([log](../../logs/test/iteration-106-python.log)).

## Iteration 107 static TDMA comparison image

2027-01-02. Three Codex workers wrote the image, the comparison tools and the wording on their own branches, and a Claude supervisor reviewed and joined them. Wire, PHY, parameters, NVS schema and the rule of wire v11 unchanged.

The eight-Client test needs the baseline of Plan 9 on the same boards. Before, static TDMA existed only in the model. [ADR-132](DECISIONS.md#adr-132---static-tdma-comparison-image) adds a third build for comparison tests, in which both roles follow one plan from flash. Static TDMA on air is NOT TESTED.

- **The cycle keeps the capacity of the model.** The model plans without end, and the image repeats a cycle of up to 1,024 frames. The first generator lost up to 41.5 % of the slots at the seam. Now 1, 8, 30, 60 and 128 Clients keep 99.5 %, 98.8 %, 98.6 %, 98.1 % and 98.7 %. The supervisor measured the same ratios with own inputs. No Client gains or loses more than 0.1 percentage points of the slots.
- **The Client queue follows the model.** Records that were never sent go first, and a full queue drops the oldest record that waits for a repeat. An earlier form refused the new record and made static TDMA weaker than in Plan 9.
- **Two differences from the model stay.** The image allows one DATA per Client in a frame, because the boot and frame number may be used only once, while the model can allow more. And the model reserves airtime for the next periodic sample, which the image does not.
- **Host runs of the complete firmware.** Eight Clients delivered under a limit of 1 % with clocks 100 ppm apart. After a simulated Gateway reset the first Sync went out at 337.5 s, all Clients delivered again by 517.1 s, and one overlap of old and new packets occurred.
- **Tools.** `bench_acceptance.py` and `capture_join.py` read captures of the new mode, and `compare_bench_modes.py` compares the data age of three modes in paired blocks. It needs a test application that stamps generation and arrival on a common clock. The repository does not have one yet, so data age on air cannot be measured so far. [P1](EXPERIMENT_PROCEDURES.md#age-of-the-data-with-eight-clients)
- **Words.** The documents and figures use one [glossary](../agents/README.md). The code and the logs keep "calendar" for the baseline.

The Adaptive and Rotation images keep their size of 512,496 B and differ from `d7152e65` only in the embedded digests and the checksum. On macOS arm64 the three [images](../../logs/build/iteration-107-build.log) build, all native suites pass in [Adaptive](../../logs/test/iteration-107-native.log) and [Rotation Mode](../../logs/test/iteration-107-native-rotation.log) (729/729 each), the [static TDMA cases](../../logs/test/iteration-107-native-static-tdma.log) pass 5/5, and the [Python tests](../../logs/test/iteration-107-python.log) 545/545. CI runs the static TDMA cases too.
