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
  the rotation is 17.7 to 26.1 %. Both logs stay. [Report](../../logs/test/iteration-087-slot-times.log) ·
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

2026-12-26 WIB. Branch `claude/088-repo-cleanup` from `main` at
`0f961f84a2a22dcfda1bbc4363ec5a00416ea22a`. Firmware version, wire version,
PHY, schedule revision, NVS schema and default build stay the same.

- Consolidated the study into the research report and synchronized both
  READMEs, the figures and the claim table. The corrected fixed-SF model
  keeps the 2 s transmit reserve at admission (ERR-165). The separate
  nominal-duty results retain their original provenance.
- The initial build and native results were recorded in `7c1349e`.
  [Build](../../logs/build/iteration-088-build.log) ·
  [Native](../../logs/test/iteration-088-native.log) ·
  [Native with SF options](../../logs/test/iteration-088-native-sf-options.log)
- The integrated candidate was built on macOS arm64 with PlatformIO 6.2.0,
  ESP32 platform 55.3.311 and RadioLib 7.8.1. Both `pio run` targets,
  `heltec_wifi_lora_32_V3_secure` and `heltec_freshness`, exited 0.
  Each used 58,624 B RAM and 472,532 B flash.
  [Build log](../../logs/build/iteration-088-verified-build.log)
- The native suites ran with Apple Clang 21.0.0 and Mbed TLS 3.6.6.
  `pio test -e native -v` passed 460/460 cases with default options and
  460/460 with Request SF start, early downshift and SF10 retry enabled.
  Both commands exited 0. The final documentation and Python changes
  left the compiled firmware and native test inputs identical to the
  verified source commit recorded in those logs.
  [Native](../../logs/test/iteration-088-verified-native.log) ·
  [Native with SF options](../../logs/test/iteration-088-verified-native-sf-options.log)
- The final Python suite ran 311 tests with Python 3.11.18, exit 0.
  Document consistency, claim and figure checks, the dependency inventory,
  and 17 experiment plan dry runs passed.
  [Python](../../logs/test/iteration-088-verified-python.log)
- Claude Opus 5.6 workers wrote and rechecked the paper and operator
  procedures. Codex integrated the corrections. GPT-6.2 Sol reviewed
  the repository and independently rechecked both language versions of
  the operator recovery procedures against the installer and scorer.
  Shell failure paths and backup validation were tested with synthetic
  inputs. PowerShell received a static review.
- Correction of 2026-12-26 on the commits above. The initial build log has
  the commit time of `b243a8d`; `7c1349e` only added the logs. The verified
  build and native logs name `37923d3`, and the build log has its commit
  time. From there to `4b41827` nothing changed in `src/`, `include/`,
  `test/`, `platformio.ini` and `partitions.csv`. The Python log is from
  `70e681c`. `702a86a` and `4b41827` changed the report, a figure and the
  records after it. [CI](https://github.com/gedxxe/Adaptive-LoRa/actions/runs/51973831492)
  passed for `4b41827`. The outputs of the claim, figure and inventory checks
  and of the 17 dry runs were not saved.
- Correction of 2026-12-26 on the reviews above. Claude workers wrote the
  pages up to `be6961e` and most of the operator procedures that Codex
  committed as `88ba575`. Codex (GPT-6.2 Sol) made the commits `cda9cd1` to
  `1d11bfb` and rewrote parts of the report. Claude workers then read the
  report without running a command, and Codex applied their findings in
  `70e681c` and `702a86a`. Nobody but Codex had read the state of `702a86a`.
  A separate GPT-6.2 Sol session found a data-loss fault in the recovery
  procedure of `88ba575`. It then checked the correction in `70e681c` with
  eight synthetic comparison cases and found no blocker. That result was
  only sent as a message, and the cases were not saved.
- Third pass. Eight Claude Opus 5.6 workers audited the Codex commits and
  their own earlier pages at `4b41827`, each for one part and on its own
  branch. It found two firmware faults that stay open because the firmware is
  unchanged in this iteration (ERR-166, ERR-167), a result against the method
  that the first pass had removed (ERR-168), and ten errors whose open board
  work was in no table. The consistency check now also compares named files
  and tests, the figures of the status table with their logs, and flash
  addresses with the partition table.
- Bench and field measurements remain NOT MEASURED. The next physical
  task is the close-range pair test and its saved run record.
