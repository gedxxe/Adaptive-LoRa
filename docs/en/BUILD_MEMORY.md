# Build memory

[Decisions](DECISIONS.md) · [Error log](ERROR_LOG.md) · [Status](ASSURANCE.md#status) · [Log index](../../logs/README.md)

One entry for each iteration that changes code, documents or evidence,
also when it failed. This page holds the latest entries in full and an
index of the older ones. The full text of iterations 000 to 085 is in the
[snapshot](https://github.com/gedxxe/Adaptive-LoRa/blob/0f961f84a2a22dcfda1bbc4363ec5a00416ea22a/docs/en/BUILD_MEMORY.md), or in
`git show 0f961f8:docs/en/BUILD_MEMORY.md`.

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

## Iteration 086 formula, notation and figure audit

- Scope: documents, figures, host tools. Firmware, wire version, PHY and
  NVS schema stay unchanged. ADR-108 and ERR-163.
- Each formula of the README, the protocol page and the scheduler page was
  compared with the code that computes it: airtime, slot time, reservation,
  sweep, packet sizes, poll estimator, index, revisit bound, Kalman and EWMA
  filter, SF thresholds and rolling airtime budget. The frame table was
  computed again from the formulas and gave the same values.
- The text of F5 and F6 was read for the index. The text of R1, R2 and R4
  was read for the six illustrations.
- The default image `heltec_wifi_lora_32_V3_secure` was built at commit
  `a59b59b` for the memory figure: 58,624 B static RAM and 472,584 B flash.
  The linker sizes add up to the 524,288 B of internal SRAM. Heap use at run
  time is NOT MEASURED.
- The experiment plots were drawn again from the stored summaries of
  Iteration 059. With the old plotter the curves of all ten sweep figures had
  the same coordinates as the published ones. The new plotter reads the same
  rows. It draws no line between the levels of a factor, because they are
  categories.
- The Python suite returned 0 with 274/274 tests, on Windows with Python
  3.13, and the PlatformIO Python for the two suites that need its packages.
  [Python suite](../../logs/test/iteration-086-python.log)
- No device was used. RF timing and heap use are NOT MEASURED.

## Iteration 087 scheduler comparison and filter declaration

- Scope: RF admission of the Gateway filter declaration, host model,
  documents and figures. Wire version, PHY, record schema 3, NVS schema
  and the default scheduler stay unchanged. ADR-109 and ERR-164.
- Two agents. A Codex worker changed the filter admission on its own
  branch and Claude reviewed and merged it. Claude wrote the comparison
  and the model correction, and the Codex worker reviewed both without
  changing files. The review found a listing that could return an empty
  group, an estimate of 8 s for a delay that is near 5 s, charges that were
  not at their slots, a value cited from the wrong iteration and several
  claims stronger than their evidence. All were corrected before the push.
- The firmware and the host tools accept `band_filter=0` for
  `ID_920_923` when all other checks pass. The three focused suites
  returned 1 before the change and 0 after it. Workstation paths in the
  logs of this iteration are replaced with placeholders.
  [Native red](../../logs/test/iteration-087-filter-red-native.log) ·
  [Native green](../../logs/test/iteration-087-filter-green-native.log) ·
  [Bench red](../../logs/test/iteration-087-filter-red-bench.log) ·
  [Bench green](../../logs/test/iteration-087-filter-green-bench.log) ·
  [Provisioning red](../../logs/test/iteration-087-filter-red-provision.log) ·
  [Provisioning green](../../logs/test/iteration-087-filter-green-provision.log)
- The [comparison](../research/README.md) derives the
  mean normalized age of the rotation, a reference with known periods and
  the limit of the demand estimator. `tools/scheduler_comparison.py` draws
  each network of the archived grid again from its seed and compares the
  formulas with 48 scenarios. No parameter is fitted. The median absolute
  error is 5.3 %. [Report](../../logs/test/iteration-087-comparison.log)
- Under the 1 % limit with 64 or 128 Clients the demand weight raised the
  mean age by 0.2 to 2.9 points of the rotation age, with the interval
  above zero in 11 of 16 scenarios. The gain over the rotation stays 18.8
  to 25.6 %. Even spacing and packing are candidate causes. No experiment
  separated them.
- A rerun with slot times keeps the counts and the direction of these
  results. Correction of 2026-12-26: the rerun keeps the 46 scenarios with a
  lower and 2 with a higher mean age. The demand weight raised the age with
  the interval above zero in 10 of 16 scenarios, not 11, and the gain over
  the rotation is 17.7 to 26.1 %. Both logs stay, and both runs have the
  model fault of ERR-169. [Report](../../logs/test/iteration-087-slot-times.log) ·
  [Rows](../../logs/test/iteration-087-slot-times-raw.csv.gz)
- Instrumented runs of the corrected model, ten seeds for each of four
  duty-limited scenarios, give a likely cause for the low closed form
  under the limit. A frame fell into an interference burst in 24 to 26 % of the
  sent frames against 16 % without a duty rule, and the coefficient of
  variation of the frame gaps was 2.7 to 2.9 against 0. This output was
  read on the terminal and not archived.
- The figures come from one LaTeX source and one generated data file,
  built with pdfTeX 1.40.29 of TeX Live 2026 and rendered at 288 dpi.
- The default image `heltec_wifi_lora_32_V3_secure` built with return code
  0 on macOS arm64. The native suite returned 0 with 460/460 tests, and
  again with the three SF options on. The Python suite returned 0 with
  281/281 tests. The other firmware environments are left to CI.
  [Build](../../logs/build/iteration-087-build.log) ·
  [Native](../../logs/test/iteration-087-native.log) ·
  [Native with SF options](../../logs/test/iteration-087-native-sf-options.log) ·
  [Python](../../logs/test/iteration-087-python.log)
- No device was used. The comparison on air (B13) is NOT MEASURED.

## Iteration 088 repository cleanup and research questions

2026-12-26 to 2026-12-27. Branch `claude/088-repo-cleanup` from `main` at
`0f961f8`. Firmware version, wire version, PHY, schedule revision, NVS schema
and default build stay the same. In the source only
comments and empty placeholder files changed.

**Changed.** The study is one [research report](../research/README.md) with two
matching READMEs, a claim table and generated figures. The operator pages,
records and agent guide were cut to current text. Two new study plans compare
the modes with simpler rules and with absent Clients. The fixed-SF model keeps
the 2 s transmit reserve (ERR-165) and sends no DATA without a Grant (ERR-169).
The consistency check also compares named files and tests, the status table with
its logs, and flash addresses with the partition table.

**Evidence.**

- Both images were built from `37923d3` on macOS arm64 with PlatformIO 6.2.0:
  58,624 B RAM and 472,532 B flash each, exit 0.
  [Build](../../logs/build/iteration-088-verified-build.log)
- Native suites from `37923d3`, Apple Clang 21.0.0 and Mbed TLS 3.6.6: 460/460
  with default options and 460/460 with the three SF options.
  [Native](../../logs/test/iteration-088-verified-native.log) ·
  [With SF options](../../logs/test/iteration-088-verified-native-sf-options.log).
  Later commits did not change `src/`, `include/`, `test/`, `platformio.ini` or
  `partitions.csv`.
- Python suite from `70d3811`, the merged branch, Python 3.11.18: 342/342.
  [Python](../../logs/test/iteration-088-final-python.log). Repeated in three
  parts on `82fd39e` with the same 342 passed.
- [CI](https://github.com/gedxxe/Adaptive-LoRa/actions/runs/51973831492) passed
  for `4b41827`. The runs of later commits are in
  [pull request 60](https://github.com/gedxxe/Adaptive-LoRa/pull/60).
- The first logs, with the build of `b243a8d`, give the same sizes and counts.
  [Build](../../logs/build/iteration-088-build.log) ·
  [Native](../../logs/test/iteration-088-native.log) ·
  [With SF options](../../logs/test/iteration-088-native-sf-options.log)

**Authors and reviews.** Claude is Claude Opus 5.6, Codex is GPT-6.2 Sol. No
person reviewed the changes.

| Pass | Work | Review |
|---|---|---|
| 1 | Claude wrote the pages, plans and tools up to `be6961e`. | Codex sessions read them and reported faults. |
| 2 | Codex merged and corrected them, `cda9cd1` to `1d11bfb`. Most of the operator steps in `88ba575` came from Claude. | Claude read the report without a run of the tools. Another Codex session found that the recovery steps of `88ba575` could erase the wrong flash range and lose data. It reported that the correction in `70e681c` passed eight synthetic cases. Those cases were not saved. |
| 3 | Eight Claude workers audited the state of `4b41827` and corrected it up to `8a2f0e1`. | Each worker also checked pages of earlier Claude workers. |
| 4 | New Claude workers tested the results, the model, the pages and these records again. | Two Codex sessions that had not written these texts audited it without editing. One calculated both planned studies again from the raw rows. The main numbers matched, but the text left out failed hypotheses and longer delivery gaps with absent Clients. The other found 18 faults in the operator pages, records and agent guide. |
| 5 | Claude workers checked these findings in the source and corrected them. A Codex session finished the page tests. Two more corrected the findings of the second look. | Another Codex session, which had not edited the files, looked at the result a second time. The supervisor, Claude, read each change. |

**Faults that the reviews found or missed.**

- The first cleanup, `b243a8d`, removed the strongest result against the method.
  Passes 1 and 2 did not report it: both Claude and Codex missed it. Pass 3
  found it and restored it with its logs (ERR-168).
- Pass 3 found two firmware faults that stay open because the firmware does not
  change here (ERR-166, ERR-167). It also found ten errors listed as closed with
  open board work. Pass 4 found three more (ERR-034, ERR-036, ERR-037).
- Pass 4 found that the fixed-SF model gave retry slots to Clients without a
  Grant. Three passes and the review of iteration 087 missed it. The grid of
  this iteration was computed again. The grids of iterations 058 and 087 keep
  the fault (ERR-169).
- Pass 4 found that some display, bitmap and SF policy faults have no test in the
  tree since the change to wire v7 ([TD18](ASSURANCE.md#known-gaps)).

The PowerShell commands were read and not run. Bench and field measurements are
NOT MEASURED. The next board task is the close-range test of one pair (B1).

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

With periodic samples and stable links the data are 2 to 10 % younger than those of the
calendar with 64 or 128 Clients at 1 % or more. That calendar does not know the sampling times. A check after the run gave it these times,
and then the adaptive data are 1 to 6 % older in the same cells (ERR-237).
The 2026-12-28 code audit found that the follow-up calendar reserved repeats that the Client could not send.
With the corrected calendar the adaptive data are 3 to 8 % older in those cells (ERR-240).
[Hypotheses](../../logs/test/iteration-090-wire-v9-hypotheses.csv) ·
[plans and runs](../../tools/experiments/configs/STUDY_PLANS.md#iteration-090-wire-v9-when-feedback-pays)

**Tried and dropped.** ADR-114, ADR-117 and ADR-118 list the variants with their effect on development seeds.

**Evidence.** Host, macOS arm64. The runs of `d93c93f` came before the repairs of ERR-233 to ERR-235, so the last round counts.

- Last round, with the repairs: @FINAL@
- Native suites of `d93c93f`: 513/513 in each mode, with the 128-Client suite.
  [Adaptive Mode](https://github.com/gedxxe/Adaptive-LoRa/blob/bcfb950/logs/test/iteration-090-native.log) ·
  [Rotation Mode](https://github.com/gedxxe/Adaptive-LoRa/blob/bcfb950/logs/test/iteration-090-native-rotation.log)
- Address and undefined-behavior sanitizers of `d93c93f`, Adaptive Mode: 513/513. [Log](../../logs/test/iteration-090-sanitizers.log)
- Both images of `d93c93f`: 61,288 B static RAM, 152 B below the limit of CI, and 475,040 B flash each.
  [Build](https://github.com/gedxxe/Adaptive-LoRa/blob/bcfb950/logs/build/iteration-090-build.log)
- CI of `bcfb950` failed in one job, run 52188889911: the consistency test of the records, among others because this entry was still missing. Its other ten jobs
  passed, among them fuzzing, sanitizers and both images. The nightly run 52188893539 of the same commit passed.
- Firmware against model before the repairs, 11 scenarios with 8 to 128 Clients: ages equal within 0.5 % in eight, 2 to 3 % apart in three with lost
  Beacons. [Ages](../../logs/test/iteration-090-bench-model.csv)

No board has run this firmware. Radio timing, range and delivery are NOT MEASURED.

**Faults found on the way.** ERR-216 to ERR-240 in the [error log](ERROR_LOG.md).

**Authors and reviews.** Claude (Claude Opus 5.6) designed the format, the rule and the study and wrote the firmware changes. Codex
(GPT-6.2 Sol) wrote the log tools, the operator and agent pages and parts of the tests. Reviews by several Claude and Codex sessions found most
of the faults. On 28 December ten Claude agents audited one part each: algorithm, firmware, numbers, operator pages, other pages, proofs,
references (two), statistics and novelty. Two more reviewers and a third one, who also wrote this record, then checked the repairs. No person reviewed the changes.
On 28 December 2026, three Codex sessions audited the code, report and pages.
