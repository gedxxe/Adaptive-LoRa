# Build Memory — Append Only

This file is the durable engineering memory for every coding/build
iteration. Add a new section at the end after each iteration, including
failed builds and partially completed work. Never replace an earlier
entry.

## Rules

- One iteration entry per completed coding/build attempt.
- A failed compile, failed test, or blocked hardware attempt still gets
  an entry.
- Record exact commands and exit codes.
- Do not invent measurements, logs, tool versions, or test outcomes.
- Use `NOT MEASURED`, `NOT AVAILABLE`, or `TBD` where appropriate.
- Store complete terminal output under `logs/build/` or `logs/test/` and
  reference it here when available.
- If a previous entry needs correction, append a correction note
  referencing its iteration ID.
- Update `PROGRESS.md` in the same iteration.
- Add errors to `ERROR_LOG.md`; add architectural changes to
  `DECISIONS.md`.

## Required iteration template

Copy this section for each new iteration:

``` markdown
## ITERATION-XXX — YYYY-MM-DD HH:MM WIB

### Objective
- Milestone:

- Intended outcome:

### Source baseline
- Firmware version:

- Protocol version:

- Git branch:

- Git commit before:

- Git commit after:

- Working tree state:

### Hardware and configuration
- Board revision:

- Radio module marking/revision:

- Device role:

- Network ID / node ID / gateway ID:

- Antenna and orientation:

- Distance / LOS-NLOS:

- Supply voltage:

- PHY / TX power:

### Files changed
| File | Change | Reason |
|---|---|---|

### Toolchain
- PlatformIO Core:

- Platform:

- Arduino core:

- Compiler:

- RadioLib:

- Host compiler/test framework:

### Commands and results
| Command | Exit code | Result | Full log path |
|---|---:|---|---|

### Unit tests
- Tests executed:

- Passed:

- Failed:

- Skipped:

- Failure details:

### Physical test results
- Packets attempted:

- Packets received:

- ACK success:

- PDR:

- RSSI:

- SNR:

- Retries:

- Latency:

- Resets / driver errors:

- Raw log path:

### Errors and diagnosis
- Error IDs:

- Observed behavior:

- Root cause:

- Fix attempted:

- Fix verification:

### Known gaps / unverified assumptions
-

### Next iteration
- Exact next task:

- Acceptance criteria:
```

------------------------------------------------------------------------

## ITERATION-000 — Documentation baseline

### Objective

Define the initial firmware architecture, hardware constraints, protocol
outline, milestone sequence, and documentation-memory rules.

### Source baseline

- Firmware version baseline: `0.1.0-alpha.1` (planning baseline only)
- Protocol version baseline: `1` (wire-format specification baseline
  only)
- Git branch/commit: NOT AVAILABLE
- Firmware source implementation: NOT INCLUDED IN THIS DOCUMENTATION
  PACKAGE

### Decisions established

- One firmware image for both physically identical ESP32-C3 devices.
- Role is loaded from NVS at boot; invalid/unset role enters
  provisioning mode with TX disabled.
- Radio module is Ai-Thinker Ra-01SCH / LLCC68; use RadioLib `LLCC68`.
- Initial PHY is fixed; first implementation is M0–M2 HELLO/ACK.
- `main.cpp` must remain a thin entry point.
- Every future build iteration must append a record here.

### Commands and results

- Firmware build: NOT RUN.
- Native unit tests: NOT RUN.
- Physical RF tests: NOT RUN.

### Known gaps

- Board revisions, pin mapping, power rail, antenna matching, regulatory
  channel, and toolchain versions remain unverified.
- No firmware source code is claimed to exist or compile from this
  documentation baseline.

### Next iteration

Implement M0–M2 and replace all TBD fields with measured or
tool-reported evidence.

## ITERATION-001 — 2026-11-12 WIB — initial M0–M2 implementation

- Author: Codex. Objective: implement M0–M2 software, preserve the canonical v1 wire layout.
- Firmware: `0.2.0-alpha.1` implementation candidate; protocol: `1`.
- Git branch / before commit / after commit: NOT AVAILABLE (workspace is not a Git repository). No commit created.
- Existing baseline: populated documentation, starter platformio.ini, empty source/include/test directories.
- Hardware: two units specified as ESP32-C3 Super Mini + Ra-01SCH/LLCC68; actual board/module revisions, labels, continuity and USB path NOT AVAILABLE. No physical unit accessed.
- Roles planned: GATEWAY network/node/gateway `1/1/1`; CLIENT `1/2/1`. No physical provisioning performed.
- Antenna: 915 MHz Moxon per inventory; orientation, distance, LOS/NLOS, supply voltage, packet counts, PDR, ACK success, RSSI, SNR, retries, latency, resets and radio errors: NOT MEASURED. Physical RF test: NOT RUN.
- Configured PHY: fixed SF7/BW125/CR4/5, 915.0 MHz provisional, 10 dBm, explicit header, PHY CRC, preamble 8, sync word 0x12, SPI 1 MHz. XTAL and LDO assumptions require hardware verification.

### Files changed

- `.gitignore`: exclude generated PlatformIO files.
- `platformio.ini`: native pure-module filters, source includes, warnings, native USB CDC bench assumption.
- `VERSION`, `include/project_config.h`: candidate version and centralized limits/deadlines.
- `include/board_pins.h`, `include/radio_config.h`: provisional pins and fixed PHY.
- `src/main.cpp`: 15-line Arduino delegation only.
- `src/app/firmware_runtime.h/.cpp`: immutable loaded config, role construction, serial dispatch and controlled reboot.
- `src/app/nvs_config_store.h/.cpp`: validated single-blob Preferences persistence and readback.
- `src/app/provisioning_console.h/.cpp`: bounded staged command parser.
- `src/common/config/device_config.h/.cpp`: pure config validation and 24-byte storage representation with integrity check.
- `src/common/protocol/message_types.h`: reserved type allocation only.
- `src/common/protocol/frame_codec.h/.cpp`: explicit little-endian v1 framing and ACK identity checks.
- `src/common/protocol/sequence_tracker.h/.cpp`: bounded eight-session, 64-sequence duplicate window and exhaustion guard.
- `src/common/radio/radio_driver.h/.cpp`: sole LLCC68/SPI owner, asynchronous IRQ-driven TX/RX and bounded TX timeout.
- `src/common/diagnostics/serial_logger.h/.cpp`: bounded queued key/value serial output.
- `src/gateway/gateway_app.h/.cpp`: HELLO validation and idempotent re-ACK.
- `src/client/client_app.h/.cpp`: HELLO state machine, ACK identity and timeout.
- `test/test_frame_codec/test_main.cpp`, `test/test_role_config/test_main.cpp`, `test/test_sequence_tracker/test_main.cpp`, `test/test_provisioning_console/test_main.cpp`: native acceptance cases.
- `docs/en/BUILD_MEMORY.md`, `docs/en/PROGRESS.md`, `docs/en/ERROR_LOG.md`, `docs/en/DECISIONS.md`, `CHANGELOG.md`, `docs/zh-CN/PROGRESS.md`: iteration evidence, current state and decisions.

### Commands and evidence

Commands run from workspace root. PlatformIO invoked as `& <PIO_PYTHON> -m platformio` (abbreviated PIO below); full stdout/stderr redirected to named logs.

| Command | Exit | Result | Log |
|---|---:|---|---|
| `python -m platformio --version` | 1 | Default Python lacks module; located installed virtual environment | tool discovery output |
| `PIO --version` | 0 | Core 6.1.19 | tool discovery output |
| `PIO pkg install -e esp32c3_supermini` | 1 | Sandbox denied platforms.lock | `logs/build/iteration-001-dependencies.log` |
| `PIO pkg install -e esp32c3_supermini` outside sandbox | 0 | RadioLib 7.8.1 installed | `logs/build/iteration-001-dependencies-retry.log` |
| `g++ --version` inside sandbox | process launch failed | Illegal System DLL Relocation; no compiler executed | tool discovery output |
| `g++ --version` outside sandbox | 0 | MinGW GCC 6.3.0 | tool discovery output |
| `PIO run -e esp32c3_supermini` outside sandbox | PENDING | SDK dependency setup still running at native failure; completion will be appended | `logs/build/iteration-001-esp32.log` |
| `PIO test -e native` outside sandbox | PENDING | Native compilation errors observed; final exit/count will be appended | `logs/test/iteration-001-native.log` |

- ESP32 packages reported during setup: installed espressif32 is pioarduino fork 55.03.311 (display 55.3.311), Arduino-ESP32 3.3.11, framework libs 5.5.5+sha.b774170ff46, RISC-V toolchain package 14.2.0+20260121. These are setup observations, not successful build evidence.
- Host framework: PlatformIO native/Unity; resolved version will be recorded after execution.
- Native tests: intended 44 cases in four suites; no pass count claimed. Missing `<initializer_list>` in tests and `<cstdio>` in console test prevent compilation (ERR-002).
- Errors: ERR-001 environment restrictions; ERR-002 missing test includes. Firmware compile outcome pending.
- Next action: add explicit standard-library test includes, rerun native tests; finish ESP32 build and review source/diff. M0–M2 remain IN PROGRESS; no RF acceptance claimed.

### ITERATION-001 completion note — 2026-11-12 13:23 WIB

- Native command final exit code: 1. All four suites failed to compile, zero assertions executed. PlatformIO's "4 test cases" refers to errored suites here.
- ESP32 command remains in dependency installation; no compile result claimed yet.

## ITERATION-002 — 2026-11-12 13:25 WIB — explicit native includes

- Author: Codex; milestone M0–M2; objective: fix ERR-002 and execute native tests.
- Source: firmware candidate 0.2.0-alpha.1 / protocol 1; Git branch/commits NOT AVAILABLE; no commits made.
- Files: four `test/test_*/test_main.cpp` files gained `<initializer_list>`; console test also gained `<cstdio>`. Updated this memory, PROGRESS, ERROR_LOG and Chinese progress snapshot. No production behavior changed.
- Command: `& <PIO_PYTHON> -m platformio test -e native` outside sandbox, stdout/stderr to `logs/test/iteration-002-native.log`; exit 1.
- Result: 44 named Unity cases executed, 43 passed and 1 failed (`test_payload_minimum_and_maximum`). PlatformIO summarizes 45 cases because its CTRL_BREAK_EVENT runner error adds a synthetic case after failure; this is not a 45th source test.
- Root cause: Unity's array assertion rejects count 0. Skip content comparison only for empty payload; retain length and round-trip assertions. ERR-002 fixed; ERR-003 opened.
- Toolchain: Core 6.1.19, Unity 2.6.1, MinGW GCC 6.3.0 (C++17 flag accepted). Native platform version pending package record. ESP32 setup versions unchanged from iteration 001; build still installing framework libs at native test completion.
- Hardware/config: no hardware accessed; planned gateway IDs 1/1/1 and client 1/2/1. Board/module revision, antenna orientation, distance/LOS, supply: NOT AVAILABLE / NOT MEASURED. Configured SF7/BW125/CR4/5, 915 MHz provisional, 10 dBm.
- Physical attempts, PDR, ACK success, RSSI/SNR, retries, latency and resets: NOT MEASURED. Native tests do not test physical NVS/Preferences or RF.
- Next: fix zero-length test assertion; review driver timeout/counters and module coupling; rerun native suites and finish firmware build. No milestone PASS.

### ITERATION-001 firmware command completion — 2026-11-12 WIB

- `PIO run -e esp32c3_supermini` finished with exit 1 after 619.62 s; full output `logs/build/iteration-001-esp32.log`.
- It found `GatewayApp` undeclared while source headers were being cleaned up in iteration 003. The build overlapped a multi-file edit: ClientApp's transitive GatewayApp include had been removed before Runtime's explicit include was visible to this compilation. ERR-004 records the failure; current source now explicitly includes both applications. Subsequent firmware builds must use a frozen source snapshot.
- RadioLib also warns about native USB CDC and sleep (ERR-005). This is not hidden or treated as physical serial evidence.

## ITERATION-003 — 2026-11-12 WIB — native pass and source review

- Author Codex; M0–M2; firmware candidate 0.2.0-alpha.1 / protocol 1; Git branch/commits NOT AVAILABLE. No commit created.
- Files changed: `test/test_frame_codec/test_main.cpp` guards zero-length content assertion; `src/common/protocol/sequence_tracker.h` owns shared BootIdGenerator alias; `src/gateway/gateway_app.h`, `src/client/client_app.h`, `src/app/firmware_runtime.h` remove client-to-gateway header dependency and add explicit runtime includes; `src/client/client_app.cpp` separates TX failures from ACK timeouts and reports transaction duration; `src/app/firmware_runtime.cpp` labels failed-load values as inactive defaults; `src/common/radio/radio_driver.cpp` enforces TX deadline even with stuck-high DIO1; `src/common/diagnostics/serial_logger.h/.cpp` add network/version fields and explicit N/A airtime, 512-byte bounded lines with truncation accounting. Memory/progress/error records updated.
- Command: `& <PIO_PYTHON> -m platformio test -e native` outside sandbox; exit 0; `logs/test/iteration-003-native.log`.
- Native: 44 passed / 0 failed / 0 skipped; codec 18, console 10, role/config 9, sequence/timing 7. All requested initial pure-module categories exercised; no Preferences or physical NVS test claimed.
- Toolchain: Core 6.1.19; Unity 2.6.1; native GCC 6.3.0; firmware package observations as iteration 001. Final firmware success not yet recorded.
- Hardware roles planned gateway 1/1/1, client 1/2/1; actual provisioned roles/revisions NOT AVAILABLE. PHY configured SF7/BW125/CR4/5, 915 MHz provisional, 10 dBm. Antenna orientation, LOS/distance, supply and all physical packet/ACK/PDR/RSSI/SNR/retry/latency/reset measurements: NOT MEASURED; physical tests NOT RUN.
- ERR-003 fixed and verified. ERR-004 firmware include failure occurred during overlapping edits and needs frozen-source build verification. ERR-005 USB warning requires bench serial check; firmware does not request MCU sleep.
- Next: finish operating documents and repeatable capture instructions, freeze source and build ESP32; record exact resolved versions, complete file inventory and static review. M0–M2 remain IN PROGRESS pending hardware acceptance.

## ITERATION-004 — 2026-11-12 13:43 WIB — frozen-source firmware validation

### Objective and baseline

- Author Codex; milestone M0–M2; finish ESP32 validation and operating records.
- Firmware `0.2.0-alpha.1`, protocol `1`, BUILD_ID `m0-m2-source-001`. Git branch/commit before/after NOT AVAILABLE; no commits.
- Source is the reviewed iteration-003 snapshot. No firmware source edits occurred during this build.
- Files added: `tools/capture_bench.py`; `logs/test/RUN_RECORD_TEMPLATE.md`; `docs/en/BENCH_RUNBOOK.md`, `docs/en/IMPLEMENTATION_REPORT.md`; `docs/zh-CN/BENCH_RUNBOOK.md`, `docs/zh-CN/DECISIONS.md`, `docs/zh-CN/LOGGING_GUIDE.md`.
- Existing files updated: `README.md`, `README.zh-CN.md`, `CHANGELOG.md`; English ARCHITECTURE/HARDWARE/PROTOCOL/TEST_PLAN/PROGRESS/BUILD_MEMORY/ERROR_LOG/DECISIONS/LOGGING_GUIDE and Chinese ARCHITECTURE/HARDWARE/PROTOCOL/TEST_PLAN/PROGRESS. Responsibilities: document actual behavior, provisional hardware, NVS representation, operating/capture procedure and evidence. Exact final inventory is in IMPLEMENTATION_REPORT.md.

### Commands and results

PIO means the exact invocation `& <PIO_PYTHON> -m platformio` from the workspace root; commands below redirected stdout/stderr to the named file.

| Command | Exit | Result | Log |
|---|---:|---|---|
| `PIO run -e esp32c3_supermini` outside sandbox | 0 | PASS; application/factory images generated; 45.92 s | `logs/build/iteration-004-esp32.log` |
| `PIO pkg list -e esp32c3_supermini` inside sandbox | 1 | cp1252 UnicodeEncodeError; metadata probe only | `logs/build/iteration-004-packages.log` |
| RISC-V compiler `--version` inside sandbox | launch failed | PowerShell StandardOutputEncoding startup error; no compiler exit code | `logs/build/iteration-004-compiler.log` (empty); tool transcript |
| `PIO pkg list -e esp32c3_supermini --json-output` with PYTHONUTF8=1 outside sandbox | 2 | Option unsupported by Core 6.1.19 | `logs/build/iteration-004-packages-utf8.json` (failure text, not JSON) |
| `PIO pkg list -e esp32c3_supermini` with PYTHONUTF8=1 outside sandbox | 0 | Resolved packages saved | `logs/build/iteration-004-packages-final.log` |
| `& <RISCV_GXX> --version` outside sandbox | 0 | GCC 14.2.0 / esp-14.2.0_20260121 | `logs/build/iteration-004-compiler-retry.log` |
| `g++ --version` outside sandbox | 0 | MinGW GCC 6.3.0 | `logs/test/iteration-004-host-compiler.log` |
| `& <PIO_PYTHON> tools/capture_bench.py --help` | 0 | CLI imports/help only; no serial ports opened | `logs/test/iteration-004-capture-help.log` |
| `python -m py_compile tools/capture_bench.py` | 0 | Syntax only | `logs/test/iteration-004-capture-syntax.log` |
| `& <PIO_PYTHON> -m serial.tools.list_ports -v` | 0 | Six Bluetooth ports; no identified ESP32 | `logs/test/iteration-004-serial-ports.log` |
| `git diff --check` | tool reported 1 | Not a Git repository; no diff available | tool transcript |
| Python inline static/source-manifest audit | 0 | 29 C++/header/test files, 15-line main, single LLCC68, no forbidden source constructs/conflicts/trailing whitespace | `logs/build/iteration-004-static-review.log` |

### Toolchain and tests

- Core 6.1.19; installed pioarduino/espressif32 55.03.311 (display 55.3.311); Arduino-ESP32 3.3.11 / libs 5.5.5+sha.b774170ff46; RISC-V GCC 14.2.0 package 14.2.0+20260121; RadioLib 7.8.1; native 1.2.1 / Unity 2.6.1 / MinGW GCC 6.3.0.
- Relevant native evidence unchanged: `PIO test -e native`, exit 0, iteration-003 log, 44 passed / 0 failed / 0 skipped: codec 18, parser 10, config 9, sequence/timing 7. No native test repeated for documentation/capture additions; helper checked via help and syntax.
- Firmware RAM 24,516/327,680; flash 363,314/1,310,720. Application image SHA-256 `bddc5e79a6865bd4c8cc3983adb595dfe1b21a332d6b5792d98d27d9e7d6e393`; source manifest `logs/build/iteration-004-source-manifest.sha256`.
- ERR-004 closed by frozen-source successful compile. ERR-006 metadata/startup probes resolved. RadioLib CDC warning retained, ERR-005 physical check open. The build also reports that a UTF-8 terminal is needed for its optional metrics display; standard RAM/flash size checks completed.

### Hardware, acceptance and next step

- Planned GATEWAY network/node/gateway 1/1/1; CLIENT 1/2/1. Actual saved roles, board/module revisions, pin continuity, USB routing and flash: NOT AVAILABLE. No device flashed or serial port opened for this task.
- Configured fixed SF7/BW125/CR4/5, 915 MHz provisional, 10 dBm; common control SF9 unused. XTAL/LDO/DIO2 assumptions require physical check.
- Supply, distance/LOS, antenna orientation/matching and RF authorization: NOT MEASURED / TBD. Physical packets/ACK success/PDR/RSSI/SNR/retries/latency/resets/driver behavior: NOT MEASURED; physical log path NOT AVAILABLE.
- Physical NVS persistence and invalid/corrupt/incompatible boot: NOT RUN. Host validation/representation is separate evidence.
- M0/M1/M2 IN PROGRESS; M3–M8 NOT STARTED. Next: finish M0 physical checks and permitted bench setup; then M1 provisioning/bring-up and >=200-attempt M2 run. A final driver-source review also identified that header-error filtering should use RadioLib's HEADER_VALID qualification; correct it before final delivery and rebuild.

### Timing clarification

Earlier checkpoint headings without a time recorded only the local date, not a measured wall-clock timestamp. Iteration 001's first captured native-completion checkpoint was 13:23 WIB; iteration 002 checkpoint was 13:25 WIB; iteration 003 native pass was observed before the 13:31 WIB toolchain checkpoint. Exact start/end times for those coding intervals are NOT AVAILABLE. No RF timing is inferred from these development timestamps.

## ITERATION-005 — 2026-11-12 13:46 WIB — final driver correction and validation

### Objective / baseline / files

- Author Codex; M0–M2 software candidate; firmware 0.2.0-alpha.1 / protocol 1 / BUILD_ID m0-m2-source-001. Git branch and before/after commits NOT AVAILABLE; no commit created.
- `src/common/radio/radio_driver.cpp`: qualify HEADER_ERR with absence of HEADER_VALID, matching pinned RadioLib readData; CRC_ERR remains unconditional. Ignore nonterminal IRQs. No wire-format or PHY change.
- `docs/en/BUILD_MEMORY.md`, `docs/en/ERROR_LOG.md`, `docs/en/PROGRESS.md`, `docs/en/TEST_PLAN.md`, `docs/en/IMPLEMENTATION_REPORT.md`, `docs/zh-CN/PROGRESS.md`, `docs/zh-CN/TEST_PLAN.md`, `CHANGELOG.md`: final results, review issue and evidence references. Final exact file list, including all earlier changes, is in IMPLEMENTATION_REPORT.md and `logs/build/iteration-005-file-inventory.txt`.
- Correction to iteration-004 file list: English DECISIONS.md's ADR-009 was actually appended in iteration 001, not newly changed in iteration 004. Final inventory correctly lists it as modified during the overall task.

### Commands / toolchain / unit tests

| Exact command (workspace root) | Exit | Result | Full log |
|---|---:|---|---|
| `$env:PYTHONUTF8 = '1'; & <PIO_PYTHON> -m platformio run -e esp32c3_supermini` outside sandbox | 0 | PASS, 15.09 s; only known RadioLib CDC warning | `logs/build/iteration-005-esp32.log` |
| `& <PIO_PYTHON> -m platformio test -e native` outside sandbox | 0 | 44/44 PASS, 7.01 s | `logs/test/iteration-005-native.log` |
| Python inline final source/static/hash audit | 0 | 29 files reviewed, thin 15-line main, sole LLCC68, no forbidden source constructs/conflicts/trailing whitespace; static IRQ-filter alignment | `logs/build/iteration-005-static-review.log` |

- Cases: codec 18, provisioning console 10, role/config 9, sequence/timing 7; 44 passed / 0 failed / 0 skipped. Names and individual outcomes are in the full native log. The radio hardware and Preferences are not native test doubles and are not claimed tested by these suites.
- Resolved versions unchanged and recorded from actual output: Core 6.1.19, pioarduino/espressif32 55.03.311, Arduino-ESP32 3.3.11 / libs 5.5.5+sha.b774170ff46, RISC-V GCC 14.2.0 (esp-14.2.0_20260121), RadioLib 7.8.1; native 1.2.1, Unity 2.6.1, MinGW GCC 6.3.0.
- RAM 24,516/327,680; flash 363,334/1,310,720. Final application SHA-256: `d5cc157843dd895a51f0b26a20f0a3e0ecbe461a8886d2e457f1c423f0e878b7`. Final source/test/config manifest: `logs/build/iteration-005-source-manifest.sha256`. Older hashes remain historical, not final.
- Source stayed frozen throughout final commands. ERR-007 source correction is statically aligned with pinned library and compiles; no physical error-rate verification claimed. ERR-001/002/003/004/006 closed. ERR-005 USB hardware verification remains open.

### Hardware and results

- Planned gateway role/IDs GATEWAY 1/1/1; client CLIENT 1/2/1. Actual saved roles, board/module markings/revisions, flash and USB route: NOT AVAILABLE.
- Proposed pins unchanged and provisional. PHY fixed SF7/BW125/CR4/5, frequency 915.0 MHz provisional, preamble 8, explicit header, CRC, sync 0x12, 10 dBm, 1 MHz SPI; SF9 control unused. XTAL/LDO/internal DIO2 RF-switch behavior requires physical confirmation.
- Antenna inventory says 915 MHz Moxon; actual feed/matching/orientation, distance/LOS, supply voltage/transients, permitted channel/EIRP/access/site authorization: NOT MEASURED / TBD.
- Physical packets attempted/received, PDR, ACK success, RSSI/SNR, retries, latency, resets, driver/CRC counts: NOT MEASURED. Physical NVS save/reboot/corruption fixture, radio initialization and RF tests: NOT RUN. No upload or serial-device opening occurred. Only the port list was read; it contained Bluetooth ports.
- Final status: M0/M1/M2 IN PROGRESS (software compile/host evidence available, physical gates pending); M3–M8 NOT STARTED. Software report contains a staged M3–M8 plan without implementation.
- Exact next task: inspect and document both boards/modules/pin continuity/supply/antenna/USB and permitted bench RF setup, then flash the same image, verify NVS/role/LLCC68/BUSY/DIO1/reset and capture >=200 HELLO attempts with both serial logs. M2 acceptance includes exact ACK echo, timeout/duplicate handling and measured success with explicit denominators. M3 may start only after those gates pass.

## ITERATION-006 — 2026-11-12 14:37 WIB — audit and production-app test seam

- Author: Codex; objective: software verification/protocol hardening for M0–M2, not physical testing. Firmware remains 0.2.0-alpha.1 / protocol 1; Git branch/commits NOT AVAILABLE (no repository), no commits.
- User inventory correction: 2 RA-01SCH/LLCC68 modules, 1 ESP32-C3 Super Mini, second MCU not purchased, Moxon not fabricated; no assembled radio pair. Earlier inventory/antenna assumptions are superseded. Planned simulated IDs remain gateway 1/1/1 and client 1/2/1; no actual NVS provisioning.
- Read-only audit completed before source edits; inspected all seven requested modules plus tracker/console/logger and local SDK/library sources. Findings/proposal recorded in `docs/en/SOFTWARE_AUDIT.md` and commentary before implementation. Pre-edit snapshot: `logs/build/iteration-006-baseline/`; SHA-256 inventory: `logs/build/iteration-006-baseline-manifest.json`.
- Files: new `src/common/radio/radio_transport.h` (hardware-independent events and six existing app operations); `radio_driver.h` implements the interface; app headers/constructors accept a transport reference; `serial_logger.h` uses hardware-independent events; `firmware_runtime.h` explicitly includes its concrete driver. State-machine bodies, runtime logic, driver implementation, codec and persistence were not modified in this iteration.
- `platformio.ini`: native compiles actual app/logger sources with native-only clock/serial includes. New `test/support/platform/Arduino.h`, `esp_timer.h`, `test/support/fake_radio_transport.h`, `test/test_app_integration/test_main.cpp`, `test/test_serial_logger/test_main.cpp`; role-config suite gains four valid-integrity invalid-config fixtures. Exact test count/results not claimed until execution.
- Command: `$env:PYTHONUTF8='1'; & <PIO_PYTHON> -m platformio test -e native`, outside sandbox, exit 1. All six suites failed compilation, zero test cases executed; log `logs/test/iteration-006-native.log`.
- Reproduced portability issue ERR-011: old MinGW `<inttypes.h>` hides PRI* macros in C++ unless format macros are enabled; newly compiled production ClientApp/SerialLogger expose this issue. Use C++ `<cinttypes>` rather than changing log format/policy.
- ESP32 command: `$env:PYTHONUTF8='1'; & <PIO_PYTHON> -m platformio run -e esp32c3_supermini`, outside sandbox; IN PROGRESS at this checkpoint; result will be appended to `logs/build/iteration-006-esp32.log`.
- Toolchain baseline from iteration 005: Core 6.1.19, pioarduino/espressif32 55.03.311, Arduino-ESP32 3.3.11, RISC-V GCC 14.2.0, RadioLib 7.8.1; native 1.2.1/Unity 2.6.1/MinGW GCC 6.3.0. No dependency upgrade.
- Audit residuals: synchronous NVS commits, bounded BUSY waits, SDK USB mutex/write waits, RadioLib default SPI scratch allocations, hardware IRQ assumptions, bounded volatile replay history and random-source liveness assumption. See ERR-008–010/SOFTWARE_AUDIT; no physical measurements or timings invented.
- Physical setup: board/module revisions, pin continuity, distance/LOS, supply, antenna orientation/matching and RF authorization TBD/NOT AVAILABLE. Packet counts, PDR/ACK, RSSI/SNR, retries, latency, resets and driver hardware behavior NOT MEASURED. Physical NVS/RF tests NOT RUN.
- Next: finish frozen-source ESP32 command, correct only the portable include, run all native tests to obtain real state-machine results, then review complete no-index Git diff. No scheduler/retry/ADR or external integration added. M0–M2 remain IN PROGRESS.

### ITERATION-006 completion

- Frozen-source ESP32 command completed with exit 0, PASS, 153.41 s: `logs/build/iteration-006-esp32.log`. RAM 24,516 bytes; flash 363,466 bytes. Only the known RadioLib USB CDC warning remains. Native command exit 1 is a separate compile failure; no native scenario was executed.
- Documentation alignment also updated AGENTS.md, both READMEs, English/Chinese HARDWARE/ARCHITECTURE/BENCH_RUNBOOK/LOGGING_GUIDE/PROGRESS, Chinese DECISIONS/SOFTWARE_AUDIT, English BUILD_MEMORY/ERROR_LOG/DECISIONS/SOFTWARE_AUDIT. This corrects current inventory and distinguishes bounded queues from blocking SDK calls; original iteration history is preserved.

## ITERATION-007 — 2026-11-12 14:51 WIB — production-app host scenarios pass

### Objective and source baseline

- Author Codex; milestone M0–M2 software verification/protocol hardening; firmware **0.2.0-alpha.1**, protocol **1**. No release/version bump or wire-format change. BUILD_ID remains candidate label m0-m2-source-001; exact hashes below identify this snapshot.
- Git branch / commit before / commit after NOT AVAILABLE. `git rev-parse --show-toplevel` returned 128 because this is not a Git repository; `logs/build/iteration-007-git-status.log`. No Git repository initialized and no commits created.
- Read-only audit and seam proposal preceded iteration-006 refactor. The immutable task baseline is `logs/build/iteration-006-baseline/` / `iteration-006-baseline-manifest.json`.

### Exact files and responsibilities in this iteration

- `src/client/client_app.cpp`, `src/common/diagnostics/serial_logger.cpp`: replace C `<inttypes.h>` with portable C++ `<cinttypes>`; fix reproduced ERR-011 without altering formats or state statements.
- `test/test_app_integration/test_main.cpp`: tighten clock fixtures to cross ACK/recovery wrap and use an absolute >32-bit reporting time; actual app/codec/tracker/config/logger scenarios. `test/test_serial_logger/test_main.cpp`: distinct FIFO lines verify ordering under bounded queue/short writes.
- `README.md`, `README.zh-CN.md`: current 92-case/software-only evidence.
- `docs/en/PROGRESS.md`, `docs/zh-CN/PROGRESS.md`: current evidence/stock/remaining limits.
- `docs/en/TEST_PLAN.md`, `docs/zh-CN/TEST_PLAN.md`: executed scenarios, fake scope and uncovered physical/dependency behavior.
- `docs/en/SOFTWARE_AUDIT.md`, `docs/zh-CN/SOFTWARE_AUDIT.md`: audit findings, exact test interpretation, current results/hashes and review.
- `docs/en/ERROR_LOG.md`: append ERR-011 verified fix. `docs/en/BUILD_MEMORY.md`: this append-only iteration. `CHANGELOG.md`: behavior-preserving verification entry. `docs/en/IMPLEMENTATION_REPORT.md`: label iteration-005 report historical and point to the new audit; original evidence retained.
- Final entire-task inventory is `logs/build/iteration-007-changed-files.txt` (31 modified / 8 created source-document-test files; 39 total). It includes iteration-006 seam/support changes. Evidence logs/manifests and before/after review snapshots are separate under logs.
- ADR-010 was appended in iteration 006; no additional protocol/architecture decision changed in iteration 007.

### Commands and results

All commands from workspace root unless stated. Builds/tests use reviewed outside-sandbox execution, necessary for the existing SDK cache/host compiler. No network dependency upgrade or serial port/device opening.

| Exact command | Exit | Result | Full evidence |
|---|---:|---|---|
| `$env:PYTHONUTF8='1'; & <PIO_PYTHON> -m platformio test -e native` | 0 | **92/92 PASS**, 24.35 s, zero failed/skipped | `logs/test/iteration-007-native.log` |
| `$env:PYTHONUTF8='1'; & <PIO_PYTHON> -m platformio run -e esp32c3_supermini` | 0 | PASS, 15.89 s | `logs/build/iteration-007-esp32.log` |
| `git rev-parse --show-toplevel` | 128 | No repository; ordinary Git diff unavailable | `logs/build/iteration-007-git-status.log` |
| `& <PIO_PYTHON> -m platformio --version` | 0 | Core 6.1.19 | tool output; build packages also recorded |
| Python inline source-preservation/hash/scenario audit | 0 | Preserved source policies; 92 named PASS cases extracted | `logs/build/iteration-007-static-review.log`, `logs/test/iteration-007-scenarios.md` |
| Git no-index comparison of before/after snapshots | 1 (expected differences) | Complete project change patch; no removals | `logs/build/iteration-007-complete.diff`, `iteration-007-changed-files.txt` |

The comparison is generated with `git -c core.autocrlf=false -c core.quotepath=false diff --no-index --no-ext-diff iteration-006-baseline iteration-007-review-snapshot` from logs/build. Git's check return 1 under no-index reflects differences; no added-line whitespace errors are accepted. Initial comparison emitted automatic-LF/CRLF notices from global Git settings; process-local core.autocrlf=false avoids that noise without changing source line endings or Git config. Final diff refresh/review status is in `logs/build/iteration-007-review.log`.

### Tests and toolchain

- Suites: actual production apps 38; codec 18; role/config 13; console 10; sequence/timing 7; real logger 6. **92 cases passed / 0 failed / 0 skipped**. Exact case names and individual PASS lines in the native log/scenario inventory. These are test counts, not assertion counts or coverage percentages; instrumented line/branch coverage NOT MEASURED.
- Integration includes packet/ACK loss; before/at/after-deadline ACKs; wrong/stale/duplicate identity; 44 malformed HELLO and 45 malformed ACK input variants; byte-identical replay; both TX-error paths; bounded RX recovery; no deadline extension; session object recreation/window behavior; 32-bit wrap/64-bit time; stop gates; 200 repeated transactions and a separate 65,537-transaction full sequence exhaustion for both senders.
- The retransmission fixture preserves the entire serialized packet, identity and payload. M2 still has no automatic retry; a later new client transaction consumes a new sequence. No DATA, selective scheduler or M3+ behavior added.
- Deterministic fake transport/clock/Serial are stimuli only; actual production app/codec/tracker/config/logger statements execute. Fake airtime is 1000 us, not a measured radio value. Runtime/NVS and RadioDriver poll/IRQ/SPI/BUSY are not executed by these app tests.
- Resolved versions from actual installed/build output: Core 6.1.19; pioarduino/espressif32 55.03.311 (display 55.3.311); Arduino-ESP32 3.3.11 / libs 5.5.5+sha.b774170ff46; RISC-V GCC 14.2.0 package 14.2.0+20260121; RadioLib 7.8.1. Native 1.2.1 / Unity 2.6.1 / MinGW GCC 6.3.0. Compiler warnings are errors for native; known RadioLib CDC warning remains on ESP32.
- Build RAM 24,516 / 327,680 bytes; flash 363,466 / 1,310,720 bytes. Final application SHA-256 **1eb8c7fafeb36e87035095a9c357a9f024e8164c88e43a88274831c9618a34da**; exact source/test/config hashes in `logs/build/iteration-007-source-manifest.sha256`.

### Preservation, errors and limits

- Static byte comparison: main.cpp unchanged at 15 lines; Runtime/NVS/RadioDriver/FrameCodec/DeviceConfig/SequenceTracker implementations, pins/PHY/project constants/VERSION/PROTOCOL_VERSION unchanged. App/logger statements match baseline after only expected constructor/include substitutions. Hardware owner remains one LLCC68; native adapters are scoped to native include flags.
- No packet/state defect reproduced. ERR-011 closed by passing native and firmware checks; no other production behavior fix made. ERR-008 synchronous NVS/BUSY, ERR-009 RadioLib SPI heap scratch, ERR-010 SDK serial waiting and ERR-005 physical CDC remain open limitations. The ISR lost-edge mitigation depends on latched DIO1; random-source liveness/entropy is not tested. No timing or allocation-free proof is claimed.
- Complete source/document diff and test additions were reviewed for unrelated changes; previous BUILD_MEMORY/ERROR_LOG/DECISIONS contents are preserved. Final no-index comparison is a snapshot review, not an invented Git commit comparison.

### Hardware and current milestone

- Stock per user: 2 RA-01SCH/LLCC68 modules, 1 ESP32-C3 Super Mini; second MCU NOT PURCHASED, Moxon NOT FABRICATED, pair NOT ASSEMBLED. Board/module revisions/markings/continuity/USB/flash TBD. Simulated roles GATEWAY network/node/gateway 1/1/1, CLIENT 1/2/1; no physical role provisioned.
- PHY source unchanged: 915.0 MHz provisional, SF7/BW125/CR4/5, explicit header, PHY CRC, preamble 8, sync 0x12, 10 dBm, SPI 1 MHz. No control-SF changes. Actual supply, distance/LOS, antenna orientation/matching, permitted frequency/EIRP/access requirements: NOT MEASURED / TBD.
- Physical packet counts/PDR/ACK success/RSSI/SNR/retries/latency/resets/errors: NOT MEASURED. Physical NVS/flash/reboot/IRQ/RF tests: NOT RUN. Simulated transactions are not physical evidence.
- M0/M1/M2 overall IN PROGRESS; software verification evidence PASS for the named scenarios; M3–M8 NOT STARTED. No Wi-Fi, meter, database, dashboard or later MAC work.
- Next concrete software task: targeted driver-API fault injection and configuration-store boundary verification, with explicit dependency timing/allocation budgets. Physical bring-up waits for procurement/fabrication/assembly and its documented checks; M3 remains gated on full M2 acceptance.

### ITERATION-007 review correction

- Final no-index --check initially returned 3 and flagged two CRLF notice lines added to the otherwise-LF historical IMPLEMENTATION_REPORT.md (ERR-012); full output retained in `logs/build/iteration-007-diff-check-initial.log`. Normalized those two added lines to the original LF style; no source change or repeated firmware/native run needed.
- ERROR_LOG gains ERR-012; final diff refresh verifies whitespace and append-only history. This is a documentation review correction within iteration 007, not a new unexecuted firmware iteration.

### ITERATION-007 final review outcome

The complete no-index project comparison contains 39 files (31 modified, 8 new), no removals. The original historical report body is retained byte-for-byte; ERR-012 is verified closed. Final Git --check returns 1 for expected differences with no whitespace diagnostics; added-line checks and append-only history checks pass. Source hashes still match the successful ESP32/native snapshot. Review details and full patch are `logs/build/iteration-007-review.log` and `logs/build/iteration-007-complete.diff`. No physical validation was performed.

## ITERATION-008 — 2026-11-12 15:37 WIB — independent Adaptive-LoRa establishment

### Objective, authorization and provenance

- Author: Codex; scope M0–M2 identity/publication work. Project: **Adaptive-LoRa**. Research title: Reliability-aware TDMA Scheduling and Link Adaptation for Single-Radio LoRa Industrial Energy Monitoring Networks.
- Firmware **0.2.0-alpha.1**, protocol **1**, BUILD_ID candidate label unchanged. No TDMA, bitmap, selective retry, ADR, external integration, storage migration or new adapter implemented.
- The user explicitly authorized identity/path redaction of historical publication content, Git initialization, commit and push to the specified public repository. An inventory was produced before edits: `docs/en/IDENTITY_AUDIT.md`, with Chinese companion. Unredacted originals and private review material are retained outside the publication tree; their private location/labels are not committed.
- Examined 253 publication-candidate text files, including all old snapshots/logs: 261 organization/project-label and 4 site-label occurrences (265 total) across 155 affected files; 110 workstation/path findings and six device-enumeration identifiers. No high-confidence credential candidate, internal URL, private-address configuration, full-text paper/archive/private-key/environment file was found. SDK/generated binary/cache content is ignored, not uploaded.
- Historical chronology, timestamps where recorded, versions, test counts/outcomes and error descriptions/resolutions remain. Identity/path/device labels and incidental line-ending/display whitespace were neutralized, not reclassified as new results. Historical hashes identify original artifacts; current sanitized-copy digests are in `logs/build/iteration-008-sanitization-manifest.json`. This expressly authorized redaction is an exception to literal byte-for-byte append-only storage, not deletion of earlier iterations.

### Files and architectural changes

- README.md / README.zh-CN.md: research scope, current evidence/hardware, four boundaries and gaps, repository structure, portable commands, provisioning, roadmap and reproducibility/rights policy.
- AGENTS.md, CODEX_START_PROMPT.md, PACKAGE_MANIFEST.md, platformio.ini: neutral project/development metadata; corrected intended-versus-assembled hardware language; project description; version numbers unchanged.
- Source/include/test files: mechanical `adaptive_lora` namespace and `ADAPTIVE_LORA_NATIVE_TEST` guard names. NvsConfigStore retains the original namespace bytes as a neutral numeric compatibility constant. Static comparison covers all 35 production/header/test files and preserves state statements, frames, bounds, PHY, pins, calls, payloads and stored schema/key/blob.
- English/Chinese architecture/audit/progress/decision/test/bench documents: separate implemented helper/role/transport code from missing general platform/application interfaces. LLCC68 remains the only concrete adapter; no SX1262 implementation is claimed. General industrial energy monitoring is motivation, not a required application.
- Earlier implementation/software-audit/build/test/error/review records and archived snapshots: sanitize labels/paths with provenance; preserve original results and failed attempts. Exact per-file original/public digests identify all modified historical files.
- New .gitattributes/.gitignore and THIRD_PARTY.md: portable text formatting, exclude generated SDKs/binaries/local settings/credentials while retaining logs, and record external dependency/research-redistribution limits. No project-wide license selected automatically.
- New audit/validation/source/scenario/security/staging manifests under docs and logs; publication receipt will record actual commit and push results. Complete publication file list is checked before committing.

### Commands and executed validation

The active PlatformIO environment was added only to the current process PATH; no workstation-specific command path is published.

| Exact command/check | Exit | Result | Evidence |
|---|---:|---|---|
| `pio run -e esp32c3_supermini` with PYTHONUTF8=1 | 0 | PASS, 156.00 s | `logs/build/iteration-008-esp32.log` |
| `pio test -e native` with PYTHONUTF8=1 | 0 | **92 passed / 0 failed / 0 skipped**, 75.10 s | `logs/test/iteration-008-native.log` |
| Initial static equivalence checker | 1 | Expected-model bug renamed an intentionally preserved string; ERR-013 | `logs/build/iteration-008-behavior-equivalence-initial.log` |
| Corrected source/storage-byte equivalence checker | 0 | 35 files equivalent after audited substitutions; no firmware repair | `logs/build/iteration-008-behavior-equivalence.log` |
| Current README/relative-link/fact checks | 0 | English/Chinese baseline and relative links consistent | `logs/build/iteration-008-documentation-check.json` |
| Whole publication-candidate identity/security rescan | 0 | No remaining detected identity/path/device/credential/private-address finding at checkpoint | `logs/build/iteration-008-publication-audit.json` (final scan retained) |
| `git init -b main` | 0 | Initialized only at project root | Publication preflight/receipt |
| `git branch`, `git status`, `git remote -v`, author config inspection | 0 | main, expected origin, repository-local public noreply identity; global config unchanged | Publication preflight/receipt |
| Initial `git log` | No commit available | Expected unborn local branch, not discarded history | Publication preflight/receipt |
| `git fetch origin`; `git ls-remote --heads origin` | 0 | Remote empty; no initial README/other commits to merge | Publication preflight/receipt |
| `gh auth status --hostname github.com` | 0 | Existing normal authentication available; credential details not published | Private authentication check only |

Core 6.1.19; installed pioarduino/espressif32 55.03.311 (display 55.3.311); Arduino-ESP32 3.3.11 / libs 5.5.5+sha.b774170ff46; RISC-V GCC 14.2.0 package 14.2.0+20260121; RadioLib **7.8.1**. Native 1.2.1 / Unity 2.6.1 / MinGW GCC 6.3.0. Native warnings remain errors; the previously documented RadioLib CDC warning remains on ESP32.

Native suites: production integration **38**, codec **18**, role/config **13**, console **10**, sequence/timing **7**, logger **6**. Exact PASS cases are in `logs/test/iteration-008-scenarios.md`. These are scenario counts, not instrumented line/branch percentages or physical link metrics. No new automatic retransmissions or extra tests were added merely for renaming.

Build-reported RAM **24,516 / 327,680 bytes**, flash **363,466 / 1,310,720 bytes**. Application SHA-256 **1792c85a973c847f7fa457a5d18ce019419dbb78136466ef987b778fdb5121f4**. New source/test/config fingerprint file: `logs/build/iteration-008-source-manifest.sha256`. Binary byte identity/reproducible builds are not claimed; source behavior equivalence and executed tests are the evidence.

### Git/publication checkpoint

- Before task: no local Git branch, commit or remote. GitHub repository exists and is public; API commit/tree queries returned empty-repository HTTP 409, confirmed by Git fetch/zero heads. No remote work was overwritten; an unrelated-history merge is unnecessary for an empty remote.
- Current branch: main. Origin: `https://github.com/gedxxe/Adaptive-LoRa.git`. No force push, history rewrite, visibility/account change, automatic version tag or deletion of user work.
- Staging/security/full-diff review, establishment commit and push are pending at this checkpoint. Required commit message: `chore: establish standalone Adaptive-LoRa project`. Actual commit hash, push exit and remote confirmation will be appended only after execution; they are not inferred from build success.

### Remaining limits and next action

- Source coupling still includes ESP timer/random, concrete logging and ESP32 runtime/NVS. General payload submission/delivery/events/statistics and platform services are not implemented. See architecture boundary tables; these are explicit future integration tasks.
- The legacy storage-namespace byte sequence is deliberately retained to avoid invalidating saved configuration. It is an opaque compatibility identifier, not a deployment dependency; its old literal label is not in publication text. The external checkout directory and ignored compiler/cache files may retain machine-local labels and are not tracked publication content.
- Stock: two AI-Thinker RA-01SCH/LLCC68 modules, one ESP32-C3 Super Mini; second MCU pending; planned 915 MHz Moxon not fabricated; no assembled pair. Simulated IDs remain gateway 1/1/1, client 1/2/1. Board revisions, pins, supply, antenna orientation/matching, distance/LOS and permitted RF operation TBD/NOT MEASURED.
- Actual NVS durability, physical reboot, SPI/LLCC68 communication, IRQ, RF and antenna performance **NOT VERIFIED**. Physical packet counts/PDR/ACK/RSSI/SNR/retries/latency/resets NOT MEASURED. No device was flashed or exercised.
- ERR-013 checker issue closed with reproduced cause/verified correction. Existing ERR-005/008/009/010 and random/IRQ assumptions remain documented limitations, not newly explained-away hardware results.
- Next task: complete reviewed Git publication and append confirmed receipt; then choose project licensing and a separately scoped platform/application boundary verification task. M0–M2 overall IN PROGRESS until physical acceptance; M3–M8 remain NOT STARTED.

### ITERATION-008 staged-review correction

Initial staged security checker exited 1: a missing token boundary classified public HTTPS URLs as drive paths (ERR-014). Inspection reproduced only public-link false positives; the corrected staged-blob scan and source hashes are recorded in `logs/build/iteration-008-staged-review.json`. Two attempted Chinese build/error-record reads failed because no such counterpart files exist; the actual Chinese inventory was checked. English remains the canonical chronological build/error record, with Chinese progress/decision summaries. No firmware changes or repeated compilation were needed.

### ITERATION-008 pre-commit review outcome

Complete staged file inventory/blob scan PASS: no detected identity, workstation-path, high-confidence credential, private-address or excluded-artifact findings. All 38 compiled source/test/config/version manifest entries match staged bytes; 35 source/header/test bodies were compared against preserved originals. `main.cpp` remains 15 lines. `git diff --cached --check` exited 0; stat and full patch reviewed. ERR-014 is closed; no source changed after the successful builds.

### ITERATION-008 verified publication receipt — 2026-11-12 15:51 WIB

- Establishment commit **`1d7ab54379221dff8b4eb9347833282657b6e1dc`**, exact message `chore: establish standalone Adaptive-LoRa project`; `git commit` exit 0. Audited initial tree: 269 tracked files. Final staged whitespace check exit 0.
- `git push -u origin main` exit 0; GitHub created main. `git ls-remote origin refs/heads/main` exit 0 returned the exact establishment SHA; clean local main tracked origin/main at verification.
- `git fetch origin` and zero-head check immediately before committing confirmed the remote remained empty. No merge, remote commit removal, force push, visibility change or tag creation occurred.
- Actual sanitized command output: `logs/build/iteration-008-publication.log`; structured receipt: `logs/build/iteration-008-publication-receipt.json`. This receipt is recorded in a subsequent documentation-only commit because a commit cannot include its own final hash.
- All source/test/config fingerprints still match the executed passing builds. The pre-establishment redaction manifest remains a checkpoint manifest; this later receipt changes only current records and adds publication evidence. Earlier iteration outcomes remain preserved.
- Publication complete for the establishment tree. Next: choose project licensing, then a separately scoped driver/configuration-boundary verification iteration; await hardware completion for physical gates. Physical behavior remains NOT VERIFIED.

Final receipt-tree review: all 271 staged files scanned without detected sensitive/excluded findings; all 38 compiled-manifest entries still match. The receipt commit contains only three documentation updates and two publication-evidence files; no firmware/test/config changes.

### ITERATION-008 final evidence-reader correction

The post-push log-tail inspection used Python's Windows default cp1252 and exited 1 on the UTF-8 ESP32 log (ERR-006 recurrence). Explicit UTF-8 read exited 0, showing the recorded 156.00-second SUCCESS. No build, source, test or stored log was changed. The documentation receipt commit `eb008cbc010eef75c91cd108c8d064acf49da3ba` was already pushed with exit 0 and independently matched remote main; this final record correction is documentation-only.

## ITERATION-009 — 2026-11-12 16:16 WIB — radio-driver fault-path verification

- Author: Codex; M0–M2 software verification only. Baseline local/fetched main `b040ef111b82db96ab81a3c7377efbcf46385221`, clean tree, expected origin; created dedicated `iteration-009-radio-driver-verification`. Firmware 0.2.0-alpha.1 / protocol 1 / BUILD_ID m0-m2-source-001 unchanged.
- Read-only audit and minimal seam proposal preceded source edits: `docs/en/RADIO_DRIVER_AUDIT.md`. Inspected pinned RadioLib 7.8.1 API/implementation.
- Source changes: RadioHardware non-owning reference and named status/raw-IRQ constants; Llcc68Hardware owns the original Module/LLCC68/SPI/GPIO/ISR calls; RadioDriver retains all transition/validation/priority logic. Runtime header constructs one adapter before its driver; native filter compiles actual driver.cpp. Application-facing RadioTransport and all role/protocol/storage/PHY behavior remain unchanged.
- New `test/support/fake_radio_hardware.h`: fixed packet buffers, return-code/IRQ/data injection and bounded call trace, no driver-state model. New `test/test_radio_driver/test_main.cpp`: 71 explicit cases before first run, covering requested A–G fault categories, priorities, bounds, recovery, repeated operation and wrapping deadlines. Results PENDING until executed.
- Source now frozen for build/test. Planned commands `pio run -e esp32c3_supermini`, `pio test -e native`, process-local PYTHONUTF8=1/PATH; complete sanitized logs will be retained under iteration-009 names. No passing result is inferred at this checkpoint.
- Hardware inventory unchanged: two RA-01SCH/LLCC68 modules, one ESP32-C3 Super Mini, second MCU and planned 915 MHz Moxon pending, pair unassembled. Driver tests have no roles/IDs; existing app simulation uses gateway 1/1/1 and client 1/2/1. Physical provisioning NOT RUN.
- Provisional PHY SF7/BW125/CR4/5, 915.0 MHz, explicit header, CRC, preamble 8, sync 0x12, 10 dBm, SPI 1 MHz unchanged. Board/module revision, continuity, USB/flash, supply, antenna orientation/matching, distance/LOS and RF permission TBD/NOT MEASURED. Physical packet count/PDR/ACK/RSSI/SNR/retries/latency/resets NOT MEASURED. NVS/reboot/SPI/IRQ/RF/antenna NOT VERIFIED.
- Existing ERR-005/008/009/010 remain limitations. Pinned getters expose no separate status; tests must not invent getter-error codes. ISR interleavings, actual SPI/BUSY latency and RadioLib internal allocation are not modeled.
- Final exact changed-file list, executed results, diff review and publication status will be appended. No merge into main or PR is authorized.

### ITERATION-009 ESP32 command completion

`pio run -e esp32c3_supermini` exited 0, PASS, 147.15 s (runner wall time 147.797 s); full sanitized output `logs/build/iteration-009-esp32.log`, metadata `iteration-009-esp32-result.json`. Source remained frozen. Static baseline review passed: 34 protected original files byte-identical; driver policy matches after forwarding/constant substitutions; original adapter arguments retained (`iteration-009-source-review.json`). Native execution is next; no native result claimed yet. A concurrent artifact-presence probe failed because firmware.bin was not yet produced during compilation; later successful build produced it, with no source fix.

### ITERATION-009 native completion and software results

| Executed command | Exit | Actual result | Full output |
|---|---:|---|---|
| `pio run -e esp32c3_supermini` | 0 | PASS, 147.15 s | `logs/build/iteration-009-esp32.log` |
| `pio test -e native` | 0 | **163 passed / 0 failed / 0 skipped**, 26.04 s (runner 26.562 s) | `logs/test/iteration-009-native.log` |
| `pio --version` | 0 | Core 6.1.19 | `logs/build/iteration-009-toolchain.log` |
| `pio pkg list -e esp32c3_supermini` | 0 | espressif32 55.03.311, Arduino 3.3.11, RadioLib 7.8.1 | Same toolchain log |
| `pio pkg list -e native` | 0 | native 1.2.1, Unity 2.6.1 | Same toolchain log |
| `g++ --version` | 0 | MinGW GCC 6.3.0 | Same toolchain log |
| `<RISCV_GXX> --version` | 0 | RISC-V GCC 14.2.0, esp-14.2.0_20260121 | Same toolchain log |
| Inline Python source-preservation/hash/scenario review | 0 | Policy normalization/forwarding/34 protected files; all 163 executed PASS names extracted | `logs/build/iteration-009-source-review.json`, `logs/test/iteration-009-scenarios.md` |

All build/test source inputs remained frozen. The installed PlatformIO environment was prepended only to process PATH with PYTHONUTF8=1; placeholder <RISCV_GXX> denotes the installed compiler executable, not a literal executed path. Full logs retain stdout/stderr with only machine paths replaced by disclosed placeholders; unredacted outputs retained privately outside publication. No new build/test error occurred. A premature missing-artifact inspection is recorded in ERROR_LOG; ERR-005 USB CDC warning remains unsuppressed. ERR-008/009/010 remain open limitations.

New suite: **71/71 PASS**, actual RadioDriver, grouped initialization 8 / receive 5 / transmit+airtime 10 / poll+IRQ+TX 11 / timing 8 / RX+metrics 22 / stop+repeated 7. All requested A–G fault categories are mapped in RADIO_DRIVER_AUDIT.md. Each injected code has an expected result; ordered/forbidden calls, public state, bytes and metrics are asserted. Includes all invalid short lengths 0..27, oversized 97/256/SIZE_MAX, valid 28/96, cleanup/code priorities, uint32 before/at/after/wrap, 32 repeated RX/TX pairs. No production-state duplicate in fake; -701/-702 are synthetic opaque errors, not observed hardware codes.

All **92 existing regression cases unchanged and passing**: app integration 38, codec 18, config 13, console 10, sequence/timing 7, logger 6. No assertions weakened, no failing cases hidden. Scenario counts are not instrumented line/branch percentages; no sanitizer or physical concurrency proof claimed.

Toolchain unchanged: Core 6.1.19; installed pioarduino/espressif32 55.03.311 / display 55.3.311; Arduino-ESP32 3.3.11 / libs 5.5.5+sha.b774170ff46; toolchain package 14.2.0+20260121; RadioLib 7.8.1. RAM 24,532 / 327,680; flash 363,730 / 1,310,720 bytes (+16 RAM/+264 flash versus iteration 008). Application SHA-256 `4ab5f019bfbb90af9f93218e82a59e56dfb7fe9ab5c70d352f480556fb11c0b8`; source/test/config hashes `logs/build/iteration-009-source-manifest.sha256`; results `logs/build/iteration-009-validation.json`.

No confirmed production defect required a policy change. Every driver condition/state/deadline/error priority matches the baseline after explicit hardware forwarding/constants. Fixed Module/SPI/profile/RX flags and minimal ISR are retained; compile-time assertions bind seam constants to pinned RadioLib. Firmware environment unchanged, only native filter gains driver.cpp. Thirty-four protected original source/header/test/version files are byte-identical, including application state machines, main.cpp (15 lines), runtime.cpp, NVS bytes/model, codec, RadioTransport, PHY/pins and versions. New non-owning reference/adapter has no explicit allocation; dependency scratch allocation/latency remains unverified. Binary identity/timing equivalence is not claimed.

ADR-012 records the hardware seam; AGENTS ownership and both language architecture/audit/progress/test documents/READMEs align. CHANGELOG records this verification delivery without a version bump. Historical BUILD_MEMORY/ERROR_LOG/DECISIONS entries remain intact. Final exact file inventory/review/publication result follows after inspection; publication still pending at this checkpoint.

Simulated stimuli: return codes, packet bytes, IRQ latch/level/raw flags and explicit poll timestamps. Verified software: production driver policy for those inputs, original regression behavior and ESP32 adapter/API compile compatibility. Unverified physical/dependency behavior: real Llcc68Hardware/RadioLib SPI commands, BUSY/ISR timing/races, timeout latency under blocking calls, getter transport failures without exposed status, MCU/runtime/entropy/USB/NVS durability/reboot, pins/power/antenna/RF/regulatory settings. No uploads or serial-device access. All physical metrics NOT MEASURED.

Next recommended software iteration: configuration-store/NVS boundary verification while preserving stored schema/key/blob and explicit boot-role policy; then separately budget dependency timing/memory. M0–M2 physical acceptance remains IN PROGRESS until assembled-unit tests; M3–M8 remain NOT STARTED.

### ITERATION-009 staged-log whitespace correction

Initial `git diff --cached --check` exited 2 on PlatformIO's own trailing display spaces/blank EOF (ERR-015); diagnostics retained in `logs/build/iteration-009-diff-check-initial.log`. Normalize only the three new public command logs' EOL/trailing display whitespace; raw command output is retained privately. This supplements the earlier path-redaction log policy and changes no command/result/record value or source. Final staging check will verify the correction; native/ESP32 builds need no repeat for this formatting-only change.

### ITERATION-009 final review checkpoint

- `git diff --cached --check` exit 0 after disclosed log formatting; ERR-015 CLOSED — VERIFIED. Complete source/test/config/documentation/evidence diff inspected; no unrelated changes. Full patch retained privately outside publication to avoid self-referential evidence diffs.
- Staged-blob scan of the whole publication tree detected no known private identity/path/credential/private-address/excluded-artifact finding. All 43 frozen compiled inputs match; previous English BUILD_MEMORY/ERROR_LOG/DECISIONS and Chinese DECISIONS remain byte-prefix intact. Both READMEs align on versions/hardware/163/71/38/physical limits, 29 relative links resolve.
- Exact per-file responsibilities and security/history/fact results: `logs/build/iteration-009-review.json`. Production files changed: radio_driver.h/.cpp (forwarding only), new radio_hardware.h and llcc68_hardware.h/.cpp (existing hardware ownership), firmware_runtime.h (construction order), platformio.ini (native filter). Tests: new fake_radio_hardware.h and test_radio_driver/test_main.cpp.
- Docs changed: AGENTS.md, CHANGELOG.md, both READMEs; English ARCHITECTURE/BUILD_MEMORY/DECISIONS/ERROR_LOG/PROGRESS/RADIO_DRIVER_AUDIT/SOFTWARE_AUDIT/TEST_PLAN; Chinese ARCHITECTURE/DECISIONS/PROGRESS/RADIO_DRIVER_AUDIT/SOFTWARE_AUDIT/TEST_PLAN. Logs/manifests under iteration-009 paths are listed individually in review.json.
- Firmware/software acceptance for this iteration is satisfied; no physical acceptance claim. Commit/push to the dedicated branch follows review; actual SHA and remote verification will be recorded after execution. No merge/PR is performed.

### ITERATION-009 verified implementation publication — 2026-11-12 16:31 WIB

- Commit **`4055a947bdfcd518cdff36d6ae76acf3fabeed93`**: `test: verify production radio driver fault paths`; commit exit 0. Reviewed implementation tree: 38 changed files, staged whitespace check exit 0; 163 native cases and ESP32 compile PASS as recorded above.
- `git push -u origin iteration-009-radio-driver-verification` exit 0, new branch created and tracking configured. `git ls-remote --heads origin main iteration-009-radio-driver-verification` exit 0 independently returned the exact implementation SHA for the dedicated branch and unchanged `b040ef111b82db96ab81a3c7377efbcf46385221` for main. No merge, PR, force push, history rewrite or tag. GitHub's suggested PR URL was only an automatic push message; no PR was created.
- Structured actual receipt: `logs/build/iteration-009-publication-receipt.json`. This evidence plus current progress is recorded in a separate documentation-only commit; a commit cannot include its own final SHA. Final iteration file inventory adds this receipt to `logs/build/iteration-009-review.json` (39 total changed paths versus baseline).
- Source/test/config fingerprints remain the tested snapshot; no additional firmware edit, build or test is inferred from publication. Physical NVS/SPI/LLCC68/ISR/RF/antenna remain NOT VERIFIED. Next task remains a separately scoped configuration-store boundary verification iteration.

## ITERATION-010 — 2026-11-12 17:16 WIB — configuration-store boundary verification

- Author Codex; M0–M2 software verification only. Fetch first: requested local/remote Iteration 009 HEAD matches `3176e766d3876c86253e7694a7694560be72d1bf`, clean tree. Remote main `2a7a68120552a8037d796cf61b0af11e91abd0f2` is a subsequent merge of Iteration 009. Created `iteration-010-config-store-verification` directly from origin/iteration-009-radio-driver-verification, not main; target absent at preflight. No merge/PR or dependency upgrade.
- Pre-edit audit complete before source changes: `docs/en/CONFIG_STORE_AUDIT.md`; inspected store/config/runtime/console/native tests, installed Arduino-ESP32 3.3.11 Preferences methods and ESP32-C3 NVS API headers (framework libs 5.5.5+sha.b774170ff46). Private machine paths are not publication content. Optional preliminary fake-file read found no existing fake; inventory confirmed before creating it.
- Firmware 0.2.0-alpha.1 / protocol 1 / BUILD_ID m0-m2-source-001 unchanged. Numeric namespace initializer remains byte-for-byte in NvsConfigStore; key device, schema 1, 24-byte LE/FNV blob and all validator/codec/storage-error policy preserved.
- New ConfigStorage five-operation non-owning session interface; PreferencesConfigStorage solely owns one Preferences instance and forwards calls. NvsConfigStore retains validation/encoding/decoding/error order/readback. Runtime header constructs adapter before store; runtime implementation unchanged. Native filter adds actual nvs_config_store.cpp. Clarified one atomicity comment without changing executable statements.
- New fake_config_storage.h has fixed buffers/session plans/traces only; no codec/store policy or heap. New test_config_store/test_main.cpp prepares 56 explicit cases (load/save/lifecycle/compatibility/consistency), exact golden 24-byte fixture and numeric namespace expectation. Existing 163 tests remain unchanged. Results PENDING until executed.
- Source now frozen. Required `pio run -e esp32c3_supermini` then `pio test -e native` will run with process-local installed PlatformIO PATH/PYTHONUTF8=1; complete raw output retained privately, publication copies redact paths and normalize only EOL/trailing display whitespace (ERR-015 prevention), preserving command lines/values/warnings/results.
- Physical stock unchanged: 2 RA-01SCH/LLCC68 modules, 1 ESP32-C3 Super Mini; second MCU and planned 915 MHz Moxon pending, pair not assembled. Simulated config roles gateway network/node/gateway 1/1/1 and client 1/2/1 plus boundary IDs/intervals. Actual provisioning NOT RUN; board/module revisions, USB/flash/continuity, antenna orientation/matching, supply, distance/LOS, RF permission TBD/NOT MEASURED. Fixed PHY remains 915.0 MHz provisional, SF7/BW125/CR4/5, CRC/explicit header/preamble8/sync0x12/10dBm/SPI1MHz.
- Physical packet/PDR/ACK/RSSI/SNR/retry/latency/reset values NOT MEASURED. Actual NVS/commit durability, power interruption, reboot/corruption/recovery, wear/retention, SPI/IRQ/RF/antenna remain NOT VERIFIED. No physical device or serial port accessed.
- Known limits: Preferences hides raw NVS errors behind bool/count; end has no status. Failed save does not promise rollback. Defensive encode-failure branches cannot be injected with current validated pure codec/fixed buffers; retained, not claimed covered. ERR-005/008/009/010 remain. Final results, exact file inventory, review and actual publication receipt follow after execution.

### ITERATION-010 ESP32 completion

`pio run -e esp32c3_supermini` exited 0, PASS, 146.83 s (runner wall 147.438 s). Complete sanitized output `logs/build/iteration-010-esp32.log`, metadata `iteration-010-esp32-result.json`. No source changed during build. Static review passed for identical namespace/key/error order, mechanically preserved store policy/end positions, adapter forwarding/runtime construction, unchanged firmware environment and 39 protected original files (`logs/build/iteration-010-source-review.json`). All 48 frozen source/test/config/version hashes still match. Native run follows; no native result claimed yet.

### ITERATION-010 native completion and actual results

| Executed command | Exit | Result | Full output |
|---|---:|---|---|
| `pio run -e esp32c3_supermini` | 0 | PASS, 146.83 s | `logs/build/iteration-010-esp32.log` |
| `pio test -e native` | 0 | **219 passed / 0 failed / 0 skipped**, 28.62 s (runner 29.141 s) | `logs/test/iteration-010-native.log` |
| `pio --version` | 0 | PlatformIO Core 6.1.19 | `logs/build/iteration-010-toolchain.log` |
| `pio pkg list -e esp32c3_supermini` | 0 | Existing packages unchanged | Same toolchain log |
| `pio pkg list -e native` | 0 | native 1.2.1 / Unity 2.6.1 | Same toolchain log |
| `g++ --version` | 0 | MinGW GCC 6.3.0 | Same toolchain log |
| `<RISCV_GXX> --version` | 0 | RISC-V GCC 14.2.0 / esp-14.2.0_20260121 | Same toolchain log |
| Inline Python source-preservation/scenario/warning audit | 0 | 39 protected original files; 48 frozen hashes; all 219 PASS names; prior 163 ordered names/results identical; no new warning messages | `logs/build/iteration-010-source-review.json`, `logs/build/iteration-010-validation.json`, `logs/test/iteration-010-scenarios.md` |

The installed PlatformIO environment was prepended to process PATH only; PYTHONUTF8=1. <RISCV_GXX> is the disclosed placeholder for the actual installed compiler path, not a literal command. Commands ran with reviewed normal SDK cache/tool access. Source remained frozen for both builds and subsequent documentation work; no dependency upgrade, device upload or serial-port access.

New suite **56/56 PASS**: load 26, save/readback 24, save/load consistency 6; lifecycle/compatibility assertions cross-cut these groups. Includes every short length/count 0..23, oversized 25/32/SIZE_MAX length queries, overreported counts, valid/hash-invalid/semantic-invalid/reserved cases, exact independent client golden bytes, key/numeric namespace/modes/order, end pairing, no readback after failed write, output/input immutability, error precedence, different valid readback, ambiguous post-mutation failure and nine balanced sessions across three role updates. Actual store/config/codec execute; fake contains no config/store policy. All tests passed on the first run, with no weakened assertions. Defensive config_encode_failed/readback encode-false branches remain source-preserved but uninjectable under current deterministic valid inputs/fixed buffers; no fabricated branch-coverage claim.

Existing regressions **163/163 PASS**, with identical ordered names/results and byte-identical source: radio-driver 71, app integration 38, codec 18, role/config 13, console 10, sequence/timing 7, logger 6. This includes all prior packet/ACK/session/deadline scenarios. Scenario counts are not instrumented line/branch percentages; no sanitizer or concurrency proof claimed.

Versions actually recorded: Core 6.1.19, installed pioarduino/espressif32 55.03.311 (display 55.3.311), Arduino-ESP32 3.3.11 / framework libs 5.5.5+sha.b774170ff46, toolchain 14.2.0+20260121 / RISC-V GCC 14.2.0; RadioLib 7.8.1; host native 1.2.1 / Unity 2.6.1 / MinGW GCC 6.3.0. No new warning message versus iteration 009; known RadioLib CDC warning (ERR-005) remains, native warnings remain errors.

Build RAM 24,532 / 327,680 bytes (unchanged), flash 363,854 / 1,310,720 bytes (+124 versus009). Application SHA-256 `5e60140692a00e4d6ea0672b17c24cf1a2e780555ba5e1e4e7d946b781ee87fa`. Frozen inputs `logs/build/iteration-010-source-manifest.sha256`; results `logs/build/iteration-010-validation.json`. Binary/timing identity is not claimed.

Source-equivalence review preserves actual load/save branches/checks/end ordering and codec/readback statements after only local Preferences removal/reference forwarding and one clarified durability comment. Exact numeric namespace expression remains in the same store source; device key/error strings/order unchanged; 39 protected original files byte-identical, including config/codec/console/main/runtime implementation/radio/apps and every existing test. Runtime header construction changes only; native filter adds store.cpp, firmware environment unchanged. One adapter/Preferences owner, no explicit heap allocation, bounded original 24-byte store buffers and bounded fake arrays/traces. No production defect required a behavior correction.

ADR-013 and English/Chinese architecture/audit/progress/test records align on the minimal seam and hardware limits; root instructions/READMEs/CHANGELOG reflect ownership and current 219-case evidence without changing versions. ERROR_LOG records no new build/test fault, existing warning/limits and optional missing-file inspection. Prior BUILD_MEMORY/DECISIONS/ERROR_LOG entries remain intact. Exact file inventory and full staged review/publication receipt follow after review.

Verified software: production store/config/codec policy against explicit injected responses; source compatibility and ESP32 adapter/API compile. Simulated: low-level bool/count/byte/session results and backing mutation. Unverified: actual Preferences/NVS/flash commit/durability/interruptions/reboot/corruption recovery/wear/retention; Runtime/entropy/SDK serial/real ISR/radio/RF/antenna and timing/allocation limits. Failed save does not promise rollback and host readback does not prove physical atomicity. Physical configuration/measurements and all RF metrics remain NOT MEASURED/NOT VERIFIED as recorded above. M0–M2 overall IN PROGRESS; M3–M8 NOT STARTED.

Next recommended software iteration: runtime boot/provisioning/reboot dispatch verification, preserving role selection, invalid-config TX fail-safe and staged activation. Do not start later MAC features or physical tests without assembly and their acceptance evidence.

### ITERATION-010 final review checkpoint

- Full baseline diff reviewed: production changes only storage interface/adapter/reference forwarding/runtime construction/native filter, plus bounded fake and 56-case suite. No unrelated source or existing test changed. Complete patch retained privately outside publication to avoid recursive evidence diffs.
- `git diff --cached --check` exited 0 on the first staged pass; no repeat firmware/native run needed for documentation/evidence-only updates. Full staged-tree scan found no detected private identity/path/credential/private-address/excluded-artifact findings. All 48 compiled inputs match; previous canonical histories remain exact byte prefixes.
- Both READMEs and English/Chinese audit/progress/test facts align on 219/56/163, unchanged versions/hardware/physical limits; 31 relative README links resolve. Compatibility and actual test results are not inferred from compilation.
- Exact per-file responsibilities/security/history/hash/fact review: `logs/build/iteration-010-review.json`. Source/test files: new config_storage.h and preferences_config_storage.h/.cpp; modified nvs_config_store.h/.cpp and firmware_runtime.h; native platformio.ini filter; new fake_config_storage.h and test_config_store/test_main.cpp. Docs: AGENTS/CHANGELOG/both READMEs; English ARCHITECTURE/BUILD_MEMORY/DECISIONS/ERROR_LOG/PROGRESS/CONFIG_STORE_AUDIT/SOFTWARE_AUDIT/TEST_PLAN; Chinese ARCHITECTURE/DECISIONS/PROGRESS/CONFIG_STORE_AUDIT/SOFTWARE_AUDIT/TEST_PLAN. All evidence files are enumerated in review.json.
- Software checks satisfy the documented iteration acceptance; publication pending at this checkpoint. Commit/push only iteration-010-config-store-verification; independently verify its remote HEAD and unchanged origin/iteration-009-radio-driver-verification. Actual SHA and push evidence will be appended after execution; no merge/PR/tag/release/visibility change.

### ITERATION-010 verified implementation publication — 2026-11-12 17:32 WIB

- Implementation commit **`01370ac3a6fcc04e9b2bd626a46c9c1b95eb73d4`**: `test: verify production configuration store boundaries`; commit exit 0. Reviewed implementation tree: 37 changed paths; final whitespace/security/history/source/fact checks passed, all 48 compiled inputs matched.
- `git push -u origin iteration-010-config-store-verification` exited 0, created/tracked only the requested branch. Independent `git ls-remote --heads origin main iteration-009-radio-driver-verification iteration-010-config-store-verification` exited 0, matching implementation SHA on010, unchanged `3176e766d3876c86253e7694a7694560be72d1bf` on009 and unchanged `2a7a68120552a8037d796cf61b0af11e91abd0f2` on main. The external main merge preceded this task and was not its branch base. No force/rewrite/merge/PR/tag/release/visibility change.
- Actual structured receipt: `logs/build/iteration-010-publication-receipt.json`; it is added in a documentation-only follow-up commit because a commit cannot contain its own final SHA. The receipt commit changes no firmware/test/config input; final remote HEAD is reported after its push. Final per-file inventory adds this receipt (38 total paths versus baseline).
- Native 219/219 and ESP32 PASS remain the executed frozen-source results, not inferred from publication. Physical Preferences/NVS/flash/durability/interruptions/reboot/wear/retention and RF remain NOT VERIFIED. Next task: separately scoped runtime boot/provisioning/reboot boundary verification.

## ITERATION-011 - 2026-11-12 18:45 WIB - firmware runtime lifecycle verification

- Author Codex; scope M0-M2 software only. Fetch verified local/remote010 at `3902de90058ec775587105c5c3edb4914853a9d8`, clean tree. Remote main `5bc607cd1a86e5d86ff0fc95ba7a3cd31159b861` is an external merge of010 with identical tree. Created iteration-011-runtime-verification directly from requested remote010, target previously absent; no main-based implementation/merge/PR.
- Firmware 0.2.0-alpha.1 / protocol 1 / BUILD_ID m0-m2-source-001, RadioLib 7.8.1 unchanged. Read-only audit/proposal completed before source edits: `docs/en/RUNTIME_AUDIT.md`. Current runtime/dependencies and pinned RadioLib constructor paths inspected.
- Minimal source changes: constructor references existing ConfigStorage/RadioHardware; move concrete owners into Esp32Firmware before runtime, main delegates only; runtime.cpp changes only C++ format-header include. Header aliases standard optional or legacy experimental container (installed host GCC6 lacks standard optional), no namespace std modification. Actual coordinator/store/driver/apps/console/logger policies execute unchanged. Native filter adds actual runtime.cpp.
- Native-only SDK adapters extend serial with bounded 4096-byte input/begin/read/micros observation and add esp_system/esp_random scripts. Existing radio fake gains default-null begin observer for cross-component ordering. No radio/store interface or old test-case source changed; no heap ownership/factory/task. New test_firmware_runtime/test_main.cpp prepares 47 explicit cases for A-G, including full gateway-session rotation through actual runtime and lower production components. Results PENDING until executed.
- Restricted read invocations stalled without output, then were interrupted (two exit1), root cause UNKNOWN; normal host-shell retries succeeded. ERR-016/preflight log record workaround; no source workaround for runner. Existing ERR-005/008/009/010 and RNG liveness remain limits.
- Source frozen before `pio run -e esp32c3_supermini` and `pio test -e native`; process-local PlatformIO PATH/PYTHONUTF8=1. Raw output retained privately; public complete stdout/stderr only path/EOL/trailing-display normalized. Results will be appended after actual execution.
- Hardware stock unchanged: 2 RA-01SCH/LLCC68 modules, 1 ESP32-C3 Super Mini, second MCU/planned 915MHz Moxon pending, no assembled pair. Simulated gateway IDs1/1/1 and client1/2/1 plus staged/boundary configurations; actual roles/provisioning/board revisions/continuity/USB/flash/supply/antenna/distance/LOS/RF permission TBD/NOT MEASURED. PHY unchanged: provisional915MHz SF7/BW125/CR4/5 explicit header/CRC/preamble8/sync0x12/10dBm/SPI1MHz; controlSF9 unused.
- Physical packets/PDR/ACK/RSSI/SNR/retries/latency/resets NOT MEASURED. Actual NVS/retention/reboot/USB/SPI/IRQ/RF/antenna NOT VERIFIED; no upload/serial-device use. Software reset/object recreation and scripted raw random values are not hardware reset/entropy evidence.

### ITERATION-011 ESP32 command completion

`pio run -e esp32c3_supermini` exited0, PASS, 144.12 s (runner144.735 s); full output `logs/build/iteration-011-esp32.log`, result JSON alongside. Runtime.cpp is byte-identical except cinttypes include, main only composition include/type (15 lines), existing radio/store interfaces unchanged; 42 protected originals identical (`iteration-011-source-review.json`). Source remains frozen; native tests next, result not yet claimed.

### ITERATION-011 first native attempt and assertion-framework correction

`pio test -e native` exited1, 30.44 s: all219 existing cases passed; runtime suite compilation errored, zero runtime cases executed. PlatformIO's 220 summary includes one errored-suite synthetic entry. Full original output `logs/test/iteration-011-native.log`, metadata alongside, retained without overwrite. GCC reported unused local rx even though referenced in TEST_ASSERT_EQUAL_UINT64. Inspection of installed Unity shows 32-bit host default lacks UNITY_SUPPORT_64, so that macro fails without evaluating operands (ERR-017).

Fix: native-only build flag UNITY_SUPPORT_64 consistently enables real 64-bit comparisons in both framework and tests; do not truncate counts or remove assertions. Added shared fixture assertions for closed/balanced storage sessions at each completed runtime call. No production source, ESP32 build environment or firmware input changed after successful ESP32 build. Refreshed combined native-input manifest for the corrected rerun; old manifest retained as initial. Exact rerun result follows.

### ITERATION-011 corrected native outcome and final firmware checkpoint

Corrected `pio test -e native` exited0: 266/266 PASS, zero failed/skipped, 36.68 s (runner37.234 s), runtime47 plus all219 regressions. Full retry log/result retained separately as `logs/test/iteration-011-native-retry.log` and native-retry-result.json; first failure remains. ERR-017 is verified closed for the assertion configuration. No production lifecycle defect required a policy fix.

Final review found two adapter ownership comments still naming the old direct coordinator owner. Clarified only those comments to Esp32Firmware composition; no signature or executable statement changed. Native executed inputs are unchanged (these concrete adapter headers are excluded from native). Re-run ESP32 on the final tree after the native-only flag fix/comment alignment so publication fingerprints and final firmware build agree; first ESP32 log remains retained. No native repeat is needed for excluded-header comments.

## ITERATION-011 final software acceptance — 2026-11-12 19:05 WIB

Agent: Codex. M0–M2 software-only runtime verification; branch iteration-011-runtime-verification directly based on3902de90058ec775587105c5c3edb4914853a9d8. Firmware0.2.0-alpha.1, protocol1. Final `pio run -e esp32c3_supermini` exit0 PASS143.01s (runner143.563s), `logs/build/iteration-011-esp32-final.log` and esp32-final-result.json. Corrected `pio test -e native` exit0 PASS266/266,36.68s (runner37.234s), `logs/test/iteration-011-native-retry.log` and native-retry-result.json. Initial successful firmware and failed native evidence remain intact; ERR-017 verified closed, ERR-016 host-shell workaround verified/root cause unknown.

Suite counts: app integration38, configuration store56, runtime47, codec18, console10, radio driver71, role config13, sequence7, logger6. Script compared all219 original ordered PASS names and byte-identical test cpp files; no failed/skipped cases. Runtime A–G and65,537 repeated transactions are mapped in RUNTIME_AUDIT.md; all266 individual results in logs/test/iteration-011-scenarios.md. No line/branch percentage.

Changes: runtime.h injects existing refs and optional header compatibility; runtime.cpp only cinttypes include; esp32_firmware.h owns existing adapters before coordinator; main.cpp only composition include/type (15 lines); concrete adapter headers ownership comments only; platformio.ini native-only runtime filter and UNITY_SUPPORT_64. Native Arduino input/micros, esp_system reset/reason, esp_random scripted raw values, fake-radio begin observer and test_firmware_runtime/test_main.cpp provide deterministic stimuli without a second policy model. Documentation changes: AGENTS, both READMEs, CHANGELOG, bilingual ARCHITECTURE/DECISIONS/PROGRESS/SOFTWARE_AUDIT/TEST_PLAN/RUNTIME_AUDIT, canonical BUILD_MEMORY/ERROR_LOG and iteration011 evidence. Exact file inventory/responsibilities will be recorded in logs/build/iteration-011-review.json before commit.

Final52-input SHA-256 manifest matches current source. Native-pass manifest differs only in two excluded adapter-header comments, finalESP compiled current tree. Source-review.json verifies40 byte-protected files, unchanged runtime policy, firmware environment and old suites; validation.json records commands, counts, resource and firmware-bin hash. RAM24,548/327,680 (+16 versus01024,532), flash363,842/1,310,720 (-12 versus010363,854). Stack high-water/heap peak/timing NOT MEASURED; no new explicit production allocation/factory/task. Owners and reverse destruction preserve refs; same optional inline apps/queue/local runtime buffers retained. Known RadioLib construction allocation remains ERR-009. No new warning message; only ERR-005 USB CDC (two occurrences), native none.

Resolved actual Core6.1.19; pioarduino/espressif32 installed55.03.311/display55.3.311; Arduino3.3.11, libs5.5.5+sha.b774170ff46; RISC-V GCC14.2.0 package14.2.0+20260121; RadioLib7.8.1; host native1.2.1, Unity2.6.1, MinGW6.3.0. Exact five version commands/output/exits in logs/build/iteration-011-toolchain.log. No package upgrade.

Role stimuli gateway network/node/gateway1/1/1 and client1/2/1, hello1000ms, scripted raw boot IDs. Not flashed. Actual board/module revisions NOT AVAILABLE; inventory2 LLCC68 RA-01SCH modules/1 ESP32-C3 Super Mini; second MCU pending,915MHz Moxon not fabricated/no assembled pair. Physical distance/LOS/orientation/supply/packet count/PDR/ACK rate/RSSI/SNR/retries/latency/resets NOT MEASURED. Bench PHY unchanged915MHz/BW125/SF7/CR4/5/preamble8/CRC/explicit/private0x12/10dBm/SPI1MHz, regulatory/electrical verification pending.

No coordinator-state/memory defect reproduced requiring correction; no firmware policy change. Existing stop-failure-reset, same-loop app-before-reboot and undrained diagnostics characterized. Simulated raw RNG does not prove entropy: permanently bad generator may loop, inter-boot uniqueness not persisted. Physical reset/NVS/flash/USB/SPI/BUSY/ISR/RF are NOT VERIFIED; ERR-005/008/009/010 and timing/entropy assumptions remain. M0–M2 physical gates IN PROGRESS; M3–M8 NOT STARTED. Next software iteration: dependency timing/allocation and boot-ID fault-liveness assessment. Final diff/staging/security/history checks and dedicated branch publication are pending this checkpoint; no merge/PR/tag authorized.

## ITERATION-011 pre-publication review — 2026-11-12 19:08 WIB

Complete staged diff reviewed against the specified010 baseline; exact47-file inventory/responsibilities in logs/build/iteration-011-review.json. git diff --cached --check exit0, no diagnostics. Scanned all331 staged tracked blobs: no identified organization/local-path/credential/private-address matches or unexpected binaries;33 changed-document relative links resolve. All52 final source hashes match; protected policy/interfaces/old tests/versions remain unchanged. Prior canonical memory/error/decision and Chinese decision records are exact byte prefixes; older logs byte-identical. Working documentation CRLF notices were normalized to LF without altering prior staged content or source evidence.

git fetch origin and git ls-remote --heads origin main iteration-010-config-store-verification iteration-011-runtime-verification each exit0:010 remains3902de90058ec775587105c5c3edb4914853a9d8, main remains5bc607cd1a86e5d86ff0fc95ba7a3cd31159b861, target011 absent. Local HEAD remains specified baseline on011. Commit/push authorized for dedicated branch only; implementation commit and independently observed remote receipt will be appended after execution.

## ITERATION-011 verified implementation publication — 2026-11-12 19:09 WIB

Executed git commit -m "test: verify firmware runtime lifecycle", exit0: 04280ed3d36e97924a7644c47b1e9cea09b438fd. Parent independently verified as3902de90058ec775587105c5c3edb4914853a9d8. git push -u origin iteration-011-runtime-verification exit0; git ls-remote --heads origin main iteration-010-config-store-verification iteration-011-runtime-verification exit0 independently matches that implementation SHA. Original010 remains3902de90058ec775587105c5c3edb4914853a9d8; main remains5bc607cd1a86e5d86ff0fc95ba7a3cd31159b861. No merge, PR, force push, history rewrite, release or tag.

Receipt logs/build/iteration-011-publication-receipt.json records the already verified implementation, exact commands/exits/remote refs; this subsequent documentation-only commit cannot include its own hash. Current English/Chinese progress updated; full final48-file inventory includes receipt in iteration-011-review.json. Source/test/build inputs unchanged, so existing finalESP PASS and266/266 native evidence still apply; no rebuild/retest for publication records. Final docs staging/hash/history/security and remoteHEAD verification will be performed before reporting. Physical validation remains NOT VERIFIED.

Final documentation-only staged check exited0 with no diagnostics; all332 tracked staged blobs passed the repeated security scan, all52 tested-source hashes still match, exact48-file inventory agrees with baseline diff, and prior records remain byte prefixes. No production/test/config input changed after successful verification.

## ITERATION-012 pre-edit checkpoint — 2026-11-12 22:26 WIB

Codex; M0–M2 reliability audit. Clean local/fetched0118fa0a473b6cc0905ddff53e4b9a5f22806e058e2 confirmed by fetch/ls-remote exit0, main5bc607c unchanged,012 absent. Created012 directly from specifiedSHA. Versions0.2.0-alpha.1/protocol1/RadioLib7.8.1;266 baseline tests. Pre-production findings in DEPENDENCY_BUDGET_AUDIT.md. Probe launcher failures preserved in ERR-018; corrected four probes exit0 in logs/build/iteration-012-toolchain.log. Actual baseline ELF sizeof output/exit retained in iteration-012-memory-baseline.log, no hardware loaded. Reproductions/corrections pending; physical metrics NOT MEASURED.

## ITERATION-012 reproduction checkpoint — 2026-11-12 22:31 WIB

Native-only fakes gained finite raw-source guard/cycling and clock-advance delays. Exactbaseline probe compile/probe exit0, three modes interrupted64 rejected calls; actual source baseline obtained by git show (not a duplicate algorithm). New10-case target suite exit1,9FAIL/1PASS; logs/test/iteration-012-reproduction.log and result.json retained (PIO synthetic summary11 includes suite error, actual cases10). ERR-019/020 reproduce boot liveness/stale time. One initial wrap fixture triggeredClient TX before reboot, corrected toGateway for isolation and rerun next; source still unmodified. GDB printf quoting failure retained, corrected plain-size probe actual result in memory-baseline-retry.log. No hardware evidence.

## ITERATION-012 first correction verification

Applied8-call production raw RNG bound/zero sentinel, checked SequenceCounter renewal preserving previous/exhausted state, explicit SESSION_ERROR and1s app retry/TX suppression, and three demonstrated runtime clock refresh boundaries. Corrected target suite10/10 PASS, pio test -e native -f test_runtime_reliability exit0,2.91s; full log/result iteration-012-focused. Previous RED outputs retained. Added14 more focused edge/rollover/recovery/delayed-dependency cases (24 total new); frozen source manifest saved before full native/ESP32 commands. No M3 features or storage/wire change. Full verification pending.

## ITERATION-012 frozen full verification — 2026-11-12 22:48 WIB

Commands actually executed on53-input frozen tree: pio test -e native exit0,290/290 PASS,77.575s (runner80.660s); pio run -e esp32c3_supermini exit0 PASS31.748s (runner32.399s). Commands ran concurrently in separate environments; no source edits during either. Full outputs/result JSON: logs/test/iteration-012-native.log/native-result.json and logs/build/iteration-012-esp32.log/esp32-result.json. Native old266 cpp bytes and ordered PASS names/results match011; new24 names match suite registration, zero failed/skipped. Scenarios in logs/test/iteration-012-scenarios.md. Initial two RED9FAIL/1PASS exit1 logs and focused corrected10/10 exit0 remain; PIO synthetic error counts not reclassified as cases. ERR-019/020 CLOSED for reproduced paths, ERR-018 tool setup/quoting workaround verified.

Production changes: include/project_config adds8-attempt/1s recovery limits; sequence_tracker.h/.cpp documents0 contract and validates renewal without discarding prior/exhausted identity; client/gateway h/cpp add fail-closed diagnostics/cooldown/recovery and use renewal; runtime.cpp bounds raw calls and refreshes three proven timing boundaries. Same uint32 generator signature, interfaces/store/adapter/codec/pins/PHY/versions/commands, one image and unchanged main.cpp15 lines. Test support fake_storage/fake_hardware/Arduino/esp_random/esp_timer add native-only delay and finite guard/cycling, one new24-case suite and repeatable exactbaseline reproduction script. Bilingual decisions/audit/architecture/tests/current progress/READMEs/changelog align; previous records/logs preserved. Exact final file inventory/responsibilities in iteration-012-review.json before publication.

GDB p sizeof baseline/final exit0; initial printf quote failure retained separately. RISC-V size -A and nm -S --size-sort -C exit0 retained. RAM24,548→24,564(+16); flash363,842→364,308(+466). Runtime8984→9000, composition9552→9568, Gateway344→352, Client184→192; logger8228, driver20, LLCC68 adapter552, store4, Preferences adapter12, Frame92/event120, tracker200/counter8 unchanged. Configured loop8192/main4096 stack is not measured headroom. .data7980, .bss16584, IRAMtext58428, flashtext226000/rodata71900; full image390256 differs from compiler flash accounting. Binary SHA/source proof in iteration-012-validation.json;53 current input hashes verified,39 byte-protected. Only known CDC warning message, one occurrence in incrementalESP build; native none.

Actual tools: Core6.1.19, installed platform55.03.311/display55.3.311, Arduino3.3.11, IDF5.5.5/libs5.5.5+sha.b774170ff46, RISC-V14.2.0+20260121, native1.2.1/Unity2.6.1/MinGW6.3.0; no upgrade. Version/header/source hashes and ELF commands retained in iteration-012-toolchain.log/dependency-sources.json/memory/elf logs. Official stable RNG guide resolved6.1; installed5.5.5 guide/source used for assessment. No automatic RF/ADC entropy enablement.32-bit ID does not guarantee cross-reboot uniqueness or security.

Role stimuli Gateway1/1/1, Client1/2/1, interval1000ms and explicit raw scripts; repeated65536 transactions per rollover case. Input delays READ/FINISH_TX20us, WRITE/STANDBY200000us, Serial150000us and TXstart500000us are simulated, not measurements. Hardware revisions NOT AVAILABLE;2LLCC68 RA-01SCH/1ESP32-C3 Super Mini, secondMCU/Moxon/assembly pending. Bench PHY unchanged915MHz/BW125/SF7/CR4/5/preamble8/explicit/CRC/sync0x12/10dBm/SPI1MHz. Distance/LOS/orientation/supply/PDR/RSSI/SNR/RF packet counts/latency/resets/heap peak/stack high-water NOT MEASURED. No flashing/NVS/USB/SPI/IRQ/RF physical validation.

ERR-021 unbounded upstream TX BUSY-ramp is source-identified, not physically reproduced; driver deadline cannot preempt it. ERR-005/008/009/010 SDK waits/allocation/USB remain open. Source-derived scratch198 max payload RX bytes excludes allocator/SDK; STATIC_ONLY remains0 due stack/capacity/non-global-allocation effects. Hard timing acceptance remains blocked on dependency disposition/measurement; firmware fixes and audit scope pass. M0–M2 physical IN PROGRESS, M3–M8 NOT STARTED. Next software task: review bounded upstream BUSY-launch alternatives and SDK OOM handling; no task/library changes added. Full diff/staged security/history/compatibility and publication checks next.

## ITERATION-012 pre-publication review — 2026-11-12 22:54 WIB

Complete57-file implementation diff reviewed against required011; exact file responsibilities in logs/build/iteration-012-review.json. git diff --cached --check exit0, no diagnostics. All359 staged tracked blobs scanned with prior identified organization/local-path/credential/private-address patterns: zero matches/unexpected binaries;35 relative changed-document links resolve, bilingual facts agree. All53 source hashes match tested snapshots, original266 cpp/name/results unchanged, prior canonical memory/error/decision prefixes and all older logs retained byte-identically. Full patch/private original command dumps retained outside publication; public log EOL/trailing display cleanup disclosed, no result reclassification.

RAM clarification: PlatformIO24,564 is data+bss; linker DRAM82,992 includes58,428 instructions. Neither remainder is actual peak/minimum/allocatable heap. Target ELF/config allocations only; physical heap/stack/latency NOT MEASURED. No source change after PASS runs. Final re-staging/hash/history/security checks are performed before implementation commit.

Prepublication git fetch origin and git ls-remote --heads origin main iteration-011-runtime-verification iteration-012-runtime-reliability exit0;011 remains8fa0a473b6cc0905ddff53e4b9a5f22806e058e2, main observed5bc607cd1a86e5d86ff0fc95ba7a3cd31159b861, target012 absent. Local baseline/branch/authorized remote correct. Commit/push receipt follows only after independent verification; no merge/PR/tag.

## ITERATION-012 verified implementation publication — 2026-11-12 22:55 WIB

Executed git commit -m "fix: bound boot-id generation and verify runtime budgets" exit0: bdab1cec5de6e38f84b524a8189945dec1ee7dd2, parent independently verified as8fa0a473b6cc0905ddff53e4b9a5f22806e058e2. git push -u origin iteration-012-runtime-reliability exit0; git ls-remote --heads origin main iteration-011-runtime-verification iteration-012-runtime-reliability exit0 independently matched implementation SHA.011 remains8fa0a473b6cc0905ddff53e4b9a5f22806e058e2, main remains5bc607cd1a86e5d86ff0fc95ba7a3cd31159b861. No merge/PR/force/history rewrite/tag/release.

Receipt logs/build/iteration-012-publication-receipt.json records this already verified implementation; it cannot embed its own documentation-followup SHA. Progress bilingual current snapshots and exact58-file inventory updated. No production/test/build input changed after ESP32 PASS/290native PASS; no rebuild for publication-only records. Final docs staged/security/history/source check and independent final remoteHEAD verification follow before reporting. ERR-021 timing-acceptance risk remains OPEN, physical validation NOT VERIFIED.

Final documentation-only staged check exit0 without diagnostics; all360 staged tracked blobs pass repeated sensitive-information scan, all53 tested source hashes match, exact58-file inventory matches full baseline diff, prior records remain byte prefixes. No source/test/build input changed. Final follow-up commit/push/remote equality are checked before the user report.

## ITERATION-013 pre-edit checkpoint - 2026-11-13 (client date)

Codex, M0-M2 physical-readiness preparation. Clean local/fetched0129341e7c0016c66fd9316d489ccfca00a646ae2cb;013 absent and created from requiredSHA, main5bc607c not used. Git fetch/ls-remote/switch exit0. Hardware/code/capture pre-edit findings in PHYSICAL_ACCEPTANCE_READINESS.md. Vendor legacy PDF links failed/returnedHTML; current official product-page PDF downloaded/rendered successfully with hash and diagrams inspected; no dependency/PDF distributed. Read-only pyserial enumeration exit0/no ports; no port opened, upload/erase/reset/RF performed. Installed esptool5.3 help and offline build partition decode results in iteration-013-tool-help.log. Capture defect reproduction/limited correction, procedures and required build/native rerun pending. Firmware0.2.0-alpha.1/protocol1/RadioLib7.8.1, existing290 baseline; physical metrics NOT MEASURED.

## ITERATION-013 capture reproduction checkpoint - 2026-11-13

Exact baseline utility fake-port KeyboardInterrupt probe exit0 and reproducibly reports success/errors=[] without incomplete marker; no per-chunk timestamps. ERR-022 recorded before utility edit, evidence logs/test/iteration-013-capture-reproduction.log. Limited tool change is justified by capture interruption/timing/metadata/single-board acceptance requirements. Firmware/native tests remain untouched; no actual port opened or serial command sent.

## ITERATION-013 capture correction verification - 2026-11-13

Limited tools/capture_bench.py change adds --board, bounded optional operator metadata, pre-open DTR/RTS=false (OS reset still possible), raw chunk offset/UTC/monotonic journals, byte/newline/tail/hash counters, initialRUNNING/finalstate, interrupted exit130, bounded join/error and final status read window. Existing pair CLI and status-only semantics preserved; --no-status passive option. tools/test_capture_bench.py adds13 focused fake-port acceptance cases, <PIO_PYTHON> -m unittest discover -s tools -p test_capture_bench.py -v exit0,13/13 PASS; no real ports opened. logs/test/iteration-013-capture.log/result.json and two-tool manifest retained. Native tests/firmware untouched: all53 hashes exactly match012; copied iteration-013-source-manifest identifies required build/native rerun source. No benchmark latency or hardware validation inferred.

## ITERATION-013 completed software/readiness checkpoint - 2026-11-13 06:37:33 WIB

Earlier013 checkpoint wall times were NOT RECORDED; client date2026-11-13 is preserved without invented times. Objective M0–M2 physical-readiness preparation, authorCodex, branchiteration-013-bench-readiness directly based on9341e7c0016c66fd9316d489ccfca00a646ae2cb. Firmware0.2.0-alpha.1/BUILD_IDm0-m2-source-001/protocol1/RadioLib7.8.1 unchanged. All53 firmware/native input hashes and compiled bin exactly match012 (iteration-013-validation.json). No firmware behavior, NVS namespace/key/schema/bytes, pins/PHY or native cases changed; main.cpp15 lines. Tools/capture_bench.py and13-case host test are the only executable changes.

Executed required commands: pio run -e esp32c3_supermini exit0 PASS13.053s (runner13.691s), incremental cached build; pio test -e native exit0 290/290 PASS61.980s (runner62.550s), exact ordered names/source bytes match012. Separate <PIO_PYTHON> -m unittest discover -s tools -p test_capture_bench.py -v exit0,13/13 PASS0.561s (runner0.819s); all serial operations fake. Logs/results: logs/build/iteration-013-esp32.log/result.json, logs/test/iteration-013-native.log/result.json, iteration-013-capture.log/result.json; actual filenames use -result.json suffix. Native per-case record iteration-013-scenarios.md; source/capture manifests identify tested code. Baseline fake-port interruption probe exit0 reproduces false-success, ERR-022 verified closed after correction; no failed013 build/native test.

Compiler data+bss RAM24,564/327,680, flash364,308/1,310,720 (deltas0). Binary SHA256cbf7301fc8346468817e65c47122c0dc05b52cece408597fa99f204199903201 identical to012. No warnings emitted by incremental build; knownERR-005 remains unverified. Offline esptool5.3 wrapper help deprecation is a tool notice, not new firmware warning. Current Core/package/host Python/compiler probes exit0 in iteration-013-toolchain.log; Arduino3.3.11/IDF5.5.5, installed platform55.03.311/display55.3.311, RISC-V14.2.0+20260121, native1.2.1/Unity2.6.1/MinGW6.3.0, no upgrade.

Canonical/bilingual HARDWARE, BENCH_RUNBOOK, PHYSICAL_ACCEPTANCE_READINESS, LOGGING_GUIDE, TEST_PLAN, DECISIONS(ADR-016), PROGRESS, README/CHANGELOG and current RUN_RECORD_TEMPLATE align. Full file/responsibility inventory goes in iteration-013-review.json. Existing runbook reconciled rather than replaced; no prior completed iteration/log/result overwritten. Capture records raw streams/chunk UTC+monotonic offsets/hashes/tails, schema2 states and bounded metadata, single-board mode/default two status requests/final tail, DTR/RTS intent not reset immunity. Correct API/physical denominators and association limitations specified; no CSV measurement fabricated.

Official module V1.1.0 PDF/pin/schematic/application/section6.6 inspected from new vendor link; ignored local PDF only, source hash/URL plus exact SDK/RF/watchdog/upload hashes in iteration-013-readiness-sources.json. Proposed MCU assignments unchanged and physically unverified. Exact ERR-021 path/conditions/currentWDT lack/options documented; no library patch/WDT suppression/speculative recovery. ERR-023 SDK NVS autoformat source risk newly recorded; backup/ROM/security/layout/restore gates precede first app boot and any intentional NVS write. Controlled duplicate/negative-identity/corrupt-NVS fixtures still unprovided/unrun.

Read-only <PIO_PYTHON> -m serial.tools.list_ports -v exit0/no ports found (iteration-013-port-enumeration.log); no physical board assumed, no real serial open/upload/erase/reboot/RF. Inventory2RA-01SCH/LLCC68,1ESP32-C3 Super Mini, secondMCU/Moxon/pair pending. Actual board/module revisions, continuity, distance/LOS/heights/orientation/supply, RF packet counts/PDR/ACK/RSSI/SNR/latency/reset counts, heap/stack and legal authorization NOT AVAILABLE/NOT MEASURED. Planned pair IDs Gateway1/1/1, Client1/2/1, interval5000ms and fixed915MHz/BW125/SF7/CR4/5/preamble8/CRC/explicit/sync0x12/10dBm/SPI1MHz are procedures only, not configured/tested devices or legal approval.

M0–M2 physical IN PROGRESS/NOT RUN, M3–M8 NOT STARTED. Next: identify board, verified private backup and authorized MCU-only phase, then procurement/actualM0 checks, controlled fixtures and ERR-021 recovery disposition. Full diff/staging/security/history and publication checks next; no merge/PR/tag.

## ITERATION-013 publication authorization review checkpoint - 2026-11-13

Auto-review rejected the combined publication request before process launch (ERR-024), stating attached/current authorization was not recognized; no fetch/commit/push in that request ran. Read-only current attachment Stage8 was reread and explicitly authorizes successful-validation commit and automatic push. Local HEAD/branch unchanged. Subsequent independent fetch/ls-remote are recorded in tool evidence; revised publication action will present exact authorization. All tested source/artifacts remain intact.

Staged review recap before authorized retry:40 implementation files,379 staged tracked blobs,48 relative document links, no identified sensitive matches; all53 firmware/native and2 capture fingerprints match executed evidence, binary identical to012. Earlier records intact; current blank template is the only non-iteration log-area revision. Exact result paths: logs/build/iteration-013-esp32-result.json, logs/test/iteration-013-native-result.json and logs/test/iteration-013-capture-result.json, each references its full command log. Independent fetch/ls-remote exit0:012 remains9341e7c0016c66fd9316d489ccfca00a646ae2cb, main5bc607cd1a86e5d86ff0fc95ba7a3cd31159b861, target013 absent.

## ITERATION-013 verified implementation publication - 2026-11-13

Following explicit Stage8 evidence recheck, approved git commit -m "docs: prepare M0-M2 physical acceptance" exit0: 1343e45ae642d0de7c4015ae19575e4e005f1646, parent9341e7c0016c66fd9316d489ccfca00a646ae2cb. Approved git push -u origin iteration-013-bench-readiness exit0; independent git ls-remote --heads origin main iteration-012-runtime-reliability iteration-013-bench-readiness exit0 matches implementation.012 remains9341e7c0016c66fd9316d489ccfca00a646ae2cb, main5bc607cd1a86e5d86ff0fc95ba7a3cd31159b861 unchanged. ERR-024 resolved without bypass or renewed user permission, because current attachment already explicitly authorizes publication. No merge/PR/tag/force/release.

Receipt logs/build/iteration-013-publication-receipt.json records already verified implementation; own documentation-followup SHA cannot be embedded. Current bilingual progress/error and exact41-file inventory updated in follow-up. No firmware/capture code or tests changed after validation; all53+2 hashes still apply, no rebuild for receipt-only records. Physical gates/ERR-021/023 remain unverified/open. Final docs stage/security/history/source and remoteHEAD equality will be checked before reporting.

Final documentation-only staged check exit0/no diagnostics; all380 tracked staged blobs pass repeated sensitive-information scan, all53+2 tested hashes match, exact41-file inventory matches baseline diff, prior record prefixes remain intact. No firmware/tool/test input change. Final documentation commit/push and independent remote equality are verified before the user report.

## ITERATION-013 main-integration verification - 2026-11-13T08:36:29+07:00

Codex; objective: synchronize verified Iteration013 through a normal-merge PR into canonical main, preserving all history, records and behavior. Initial clean source `e431e3f8ffd6e2d95dc126bb68e8231723a13c4d` on iteration-013-bench-readiness; fetched main `5bc607cd1a86e5d86ff0fc95ba7a3cd31159b861`. Firmware0.2.0-alpha.1/protocol1/RadioLib7.8.1. User explicitly authorizes PR creation, validation, normal merge and main synchronization; no squash/rebase/force/branch deletion. PR: https://github.com/gedxxe/Adaptive-LoRa/pull/3, initially draft.

Executed `git fetch origin` and `git ls-remote --heads origin` exit0 on approved host runner; all six remote branch heads saved in validation.json. Complete `git log --left-right --format=%H %P %s origin/main...origin/iteration-013-bench-readiness` exit0: main2/source6 unique commits; shared ancestor3902de90058ec775587105c5c3edb4914853a9d8. `git diff --stat 3902de90058ec775587105c5c3edb4914853a9d8 origin/main` exit0/empty. `git merge-tree --write-tree origin/main origin/iteration-013-bench-readiness` exit0/no conflicts, treef5f1ec73e4a80909d5eae21c7b60286ebc7f3819 equals source tree. Therefore testing the checked-out source validates the exact resulting integration file tree; main's unique merge ancestry is retained by normal merge. All113 divergence paths inventoried/reviewed, no deletions/lost main edits; `git diff --check origin/main origin/iteration-013-bench-readiness` exit0.

Required executed commands (installed pio executable resolved from PlatformIO's virtual environment, no dependency update):

| Command | Exit | Actual result | Full output |
|---|---:|---|---|
| `pio run -e esp32c3_supermini` | 0 | PASS36.094s PlatformIO /37.596s runner, incremental build | logs/build/iteration-013-main-integration-esp32.log |
| `pio test -e native` | 0 | 290/290 PASS213.743s PlatformIO /215.113s runner,10 suites | logs/test/iteration-013-main-integration-native.log |
| `<PIO_PYTHON> -m unittest discover -s tools -p test_capture_bench.py -v` | 0 | 13/13 PASS0.660s unittest /1.130s runner, fake serial only | logs/test/iteration-013-main-integration-capture.log |

Each command has a same-prefix `-result.json`. All290 ordered native names/results match published013; per-case list logs/test/iteration-013-main-integration-scenarios.md. Suite counts: app38,store56,runtime47,codec18,console10,driver71,role/config13,reliability24,sequence7,logger6. All53 firmware/native and2 capture fingerprints match013; firmware.bin SHA256cbf7301fc8346468817e65c47122c0dc05b52cece408597fa99f204199903201 exactly matches013. RAM24,564/327,680 and flash364,308/1,310,720 unchanged, main.cpp15 lines unchanged. No new warnings emitted by cached build; known physical/dependency issues not closed. All src/include/test/tools/platformio/version bytes remain unchanged in this synchronization. NVS namespace/key/schema1/24-byte integrity format, v1 wire bytes, pins and fixed915MHz/BW125/SF7/CR4/5/preamble8/explicit/CRC/sync0x12/10dBm/SPI1MHz unchanged. Previously accepted011/012 fixes are retained relative to old main.

Actual toolchain: Core6.1.19, installed espressif32 55.03.311, Arduino3.3.11/libs5.5.5+sha.b774170ff46, RISC-V14.2.0+20260121, native1.2.1/Unity2.6.1/MinGW6.3.0, Python3.11.7. Version probes/manifests in logs/build/iteration-013-main-integration-toolchain.log; `pio --version`, `<PIO_PYTHON> --version`, `g++ --version` exit0. `gh api repos/gedxxe/Adaptive-LoRa --jq '{default_branch: .default_branch, allow_merge_commit: .allow_merge_commit, delete_branch_on_merge: .delete_branch_on_merge}'` exit0: main/true/false. Connector PR metadata independently reports mergeable. Full stdout/stderr normalized only for disclosed local paths/EOL/trailing display whitespace; raw/private divergence and380 original file fingerprints retained under ignored .pio/integration-013-main, not published. Reviewed public paths/inventory in logs/build/iteration-013-main-integration-review.json, results in validation.json.

Only integration docs/logs change: AGENTS canonical-main rule; bilingual README/PROGRESS current integration snapshot; append-only English BUILD_MEMORY/ERROR_LOG and bilingual DECISIONS ADR017; CHANGELOG integration release item; new build/test/results/toolchain/input/diff review records. Previous iteration content and logs retained. Initial restricted-runner and legacy-console inspection failures/retries are recorded as ERR-001/016 andERR-006 recurrences; neither was a firmware/test failure. No architecture/protocol or operator hardware procedure changes.

Role configurations are native stimuli only: Gateway network/node/gateway1/1/1 and Client1/2/1, interval1000ms for fixture tests; bench defaults5000ms are unchanged. Stock2LLCC68 modules/1ESP32-C3 Super Mini; secondMCU and915MHz Moxon/assembly pending. Actual revisions, distance/LOS/orientation/supply/physical packet count/PDR/ACK/RSSI/SNR/retries/latency/resets/heap/stack NOT AVAILABLE/NOT MEASURED. No port opened, upload, erase, physical reboot/NVS/SPI/IRQ/RF test performed.

M0–M2 physical IN PROGRESS/NOT RUN; M3–M8 NOT STARTED. Merge is pending final staged preservation/input checks and source-only documentation commit/push, then expected-head normal GitHub merge and independent main/tree/branch verification. After successful integration main becomes canonical; all historical branch refs/commits remain. The final user report/PR state will identify the actual merge SHA; do not treat this premerge record as proof of completed publication.

### ITERATION-013 integration pre-publication review

Staged20 integration-only files reviewed; git diff --cached --check exit0. All390 tracked files passed identified organization/private-path/credential scan. All276 original log-area files remain byte-identical; English BUILD_MEMORY/ERROR_LOG/DECISIONS and Chinese DECISIONS preserve exact old byte prefixes. All55 tested inputs and013 firmware binary remain identical. Initial git add emitted expected CRLF-to-LF notices for new metadata; new record files were normalized to LF before final staging. No build/test failure or new firmware warning. Publication/normal merge/final remote-tree verification follow; no rebuild required for documentation-only changes.

## ITERATION-014 pre-edit checkpoint - 2026-11-17 (client date)

Codex; baseline main075b8faf64ca8377cc2adc396429aa6943b47a27, PR3 confirmed merged, clean worktree. Created iteration-014-heltec-sx1262-migration-audit directly from fetched origin/main. User clarified "Implement migration now; preserve engineering history" and directly requested push/merge; these supersede the attachment audit-only/no-PR clauses. Target is Heltec WiFi LoRa 32 V3.2 HF only; prior engineering evidence stays intact. Native290/290 and capture13/13 baseline exit0; original ESP32 build exit0. Full logs/results use iteration-014-baseline prefix. Initial390 file fingerprints retained privately; tracked dependency inventory records every found hardware reference/classification. Manufacturer V3/V3.1/V3.2 schematics rendered and inspected; V3.2 DIO3 TCXO1.8V, DIO2 internal switch, DC-DC network and CP2102/UART0 checked against vendor code and pinned RadioLib. Implement only adapter/pins/firmware composition/build selection/driver label and focused native adapter tests; retain core state policy, wire/NVS/version and fixed915MHz10dBm profile. ERR-021 remains inherited; physical board procurement/receipt, power, serial, RF and memory measurements NOT VERIFIED/NOT MEASURED.

### ITERATION-014 first migrated build/test checkpoint

S3 pio run -e heltec_wifi_lora_32_V3 exit0,199.37s, RAM32096/flash342560; full migrated-esp32 log/result retained. Initial native build failed on a duplicate test-only IRQ constant (ERR-025), corrected without production changes; failed output retained, full rerun next. Baseline native290/capture13 and old ESP32 pass remain historical baseline evidence. No physical test performed.

### ITERATION-014 corrected verification - 2026-11-17 (client date; wall time NOT RECORDED)

After removing the duplicate native-only constant, `pio run -e heltec_wifi_lora_32_V3` exit0 PASS12.988s (runner13.512s); `pio test -e native` exit0 302/302 PASS61.937s (runner62.477s); `<PIO_PYTHON> -m unittest discover -s tools -p test_capture_bench.py -v` exit0 13/13 PASS0.573s (runner0.814s). Full retry logs and result JSON are saved under logs/build and logs/test with iteration-014-retry prefix. First S3 build exit0 PASS199.37s (runner199.976s); initial native compile failure exit1/zero executed cases is preserved with migrated prefix, followed by ERR-025 correction. Baseline ESP32 build exit0 PASS16.419s, baseline290 native/capture13 exit0; baseline log/result prefix identifies old code rather than S3 evidence.

New native suite executes the actual Sx1262Hardware and actual RadioDriver with bounded call-recording SDK headers. All290 original case names/order pass; twelve adapter cases cover constructor pins/SPI, begin oscillator/regulator/PHY, init error/CRC/header sequencing, IRQ latch/level, RX mask, TX/read bytes and status/metrics forwarding. Only old driver-label assertion changes. Capture utility sources/cases are unchanged. These are simulation inputs, not physical SPI/IRQ/TCXO/RF results. Source manifest has59 input hashes; validation.json records25 protected original files, all byte-identical, including apps/config/codec/NVS/console/logger/driver.cpp/main/versions. main.cpp stays15 lines. Firmware0.2.0-alpha.1/protocol1/schema1/RadioLib7.8.1 and wire/identity/persistence/role policy are unchanged.

Actual S3 image RAM32096/327680, flash342560/3342336. Baseline RAM24564/flash364308. Differences include the MCU/framework/backend and cannot be attributed solely to the adapter. No PSRAM assumed;512 KB chip SRAM differs from PlatformIO320 KB accounting, and neither proves free/peak heap/stack. Binary SHA and compiled input list in iteration-014-validation.json/source-manifest.sha256. nm verification exit0 finds20 SX1262-related symbols and no linked LLCC68 symbols (iteration-014-linked-radio.log). Driver label now SX1262_driver_id_not_exposed; that is driver selection, not independently exposed chip identification.

Retained installed Core6.1.19/platform55.03.311/Arduino3.3.11/libs5.5.5+sha.b774170ff46, with S3 Xtensa14.2.0+20260121; native1.2.1/Unity2.6.1/MinGW6.3.0. pio, Xtensa g++ and host g++ version probes exit0; exact manifests/output in iteration-014-toolchain.log. Board/environment is official heltec_wifi_lora_32_V3; no platform upgrade, dependency patch or vendor library. CDC_ON_BOOT=0 selects CP2102/UART0, board-provided USB_MODE remains; RadioLib7.8.1 fixed begin args use1.8 V/DCDC. First build installs the same pinned RadioLib into the new environment. Research915 MHz/BW125/SF7/CR4/5/preamble8/explicit/CRC/sync0x12/10dBm/SPI1MHz remain. ERR-021 inherited loop and ERR-023 SDK NVS startup risk remain open; no watchdog/third-party change.

Roles/IDs are native fixtures Gateway1/1/1 and Client1/2/1, not provisioned hardware. Target V3.2 HF/S3FN8/SX1262/8MB/IPEX1.0 procurement is confirmed, but receipt quantity/revision/marking/stepping and physical assembly NOT AVAILABLE. Actual distance/LOS/orientation/supply/RF packet count/PDR/ACK/RSSI/SNR/retry/latency/reset/heap/stack/entropy NOT MEASURED. No real serial port opened, upload, erase, physical reboot/NVS/SPI/IRQ/RF test performed. M0-M2 physical IN PROGRESS, M3-M8 NOT STARTED.

Dual-language migration audit and current hardware/runbook/architecture/README/AGENTS/decision/progress docs reflect the single integrated-radio target. All older iteration logs, failures and append-only memory/error/ADR content remain. Current blank RUN_RECORD_TEMPLATE adapts to integrated SX1262; it is not a completed historical run. Complete changed-file and per-.cpp responsibilities will be in iteration-014-review.json. Next: final diff/input/history/security/link review, commit and normal-merge PR publication per direct user authorization, then actual-board procurement/backup/acceptance. No later protocol feature is started.

### ITERATION-014 historical utility and evidence clarification

The changed hardware-filename exclusion was verified with `python tools/reproduce_boot_id_liveness.py`, exit0: exact historical011 generator compiled and the finite native guard interrupted64 rejected calls for all3 scripted patterns. This is preserved historical reproduction, not a current S3 failure or physical entropy test; logs/test/iteration-014-historical-boot-probe.log/result.json. ERR-025 appends the missing-helper wrapper-status correction (exit1 with OS Errno2). Final migration software results and input hashes remain unchanged.

### ITERATION-014 pre-publication review

Reviewed all 69 changed paths, including the adapter rename, native call recorders, current bilingual documents and full failed/successful logs. Exact file and every-production-.cpp responsibilities are in logs/build/iteration-014-review.json. All59 tested input hashes match;25 protected original source/config/version files,18 original test files (except one driver-label substitution),285 original completed log-area files and4 append-only record prefixes are preserved. All 422 publication files passed identified organization/private-path/credential screening; 47 relative changed-document links resolve. Active src/include/test/tools/platformio have zero old-hardware references. Six pinned SX126x library files match baseline byte-for-byte; ELF links20 SX1262 symbols and no LLCC68 symbols. Fresh fetch/ls-remote exit0 still main075b8faf; new014 remote absent, normal merge enabled and automatic branch deletion false (publication-preflight.json). No source changes after PASS. Next: stage/check, commit/push, PR normal merge and independent final main/tree/branch/input checks.

The publication dependency inventory indexes every original finding by baseline path/line and matched term instead of duplicating long historical paragraphs; complete original context remains at075b8faf and private audit output. The final staged diff check passed before publication, with all59 tested source/tool hashes still matching.


## ITERATION-015 pre-edit checkpoint - 2026-11-18 (client date)

Codex; branch iteration-015-prehardware-stabilization created from fetched origin/main 0d0e71c368e88093b081bf9182e1f1babd189a9a; PR #4 and Heltec migration confirmed, clean initial tree. Baseline 422 tracked-file hashes and 38 production/config/version hashes retained in ignored .pio/iteration-015. Baseline firmware.bin SHA256 8119557222af720f64aff9afec9d06d00cc8f2fa08f4e442366445b1af46f1a6. Objective: synchronize current documentation, characterize bounded deduplication and add host-only airtime/schedule research. No reproduced production defect found in initial review; preserve all production behavior. ERR-021 remains a source-level open risk. Existing 302 native/13 capture/build PASS are Iteration014 evidence until fresh commands run. No physical test, port access or transmission. Publication authorized on the named branch and PR only; do not merge.


### ITERATION-015 first verification checkpoint — 2026-11-18

`pio run -e heltec_wifi_lora_32_V3` exit 0, PASS 19.58 seconds; native exit 0,
307/307 PASS (302 original plus five actual SequenceTracker cases), capture
13/13 exit 0, model 16/16 exit 0. Complete verification-prefixed logs/results
are under logs/build and logs/test. Resource ELF probe exit 0; unchanged
binary SHA and 32,096/342,560 RAM/flash. No production edits or physical tests.
The first consistency suite exited 1 (five passed, two failed) and direct
checker exited 1 due to a new Chinese roadmap link, ERR-026. Initial output
is retained; link corrected to canonical English roadmap and rerun pending.
An earlier review usage-limit rejection prevented its command from executing;
resumed approved execution succeeded. No invented result for the rejected call.


### ITERATION-015 checker correction checkpoint

Second consistency-suite run exited 1, five passed/two failed; corrected link
was accepted, but generalized version regex matched Esp32Firmware prose.
ERR-026 records the new word-boundary correction and preserves both failed
outputs. No production/model/native input changes. Final checker rerun next;
physical acceptance remains IN PROGRESS.


## ITERATION-015 final software verification — 2026-11-18 (client date)

Codex; pre-hardware stabilization and host-only TDMA research, M0–M2 physical
IN PROGRESS. Branch iteration-015-prehardware-stabilization starts at verified
main 0d0e71c368e88093b081bf9182e1f1babd189a9a (merged PR #4). Git fetch and
ls-remote before publication each exited 0; main and all six historical branch
heads remain unchanged. Implementation commit SHAs and PR state follow in the
publication report; this entry does not predict its own commit hash. Firmware
0.2.0-alpha.1, protocol 1, NVS schema 1, RadioLib 7.8.1 remain unchanged.

### Changes and responsibilities

- AGENTS.md: replace duplicated design/file-tree prose with a concise current
  engineering contract, ownership, acceptance, records and authorized PR workflow.
- CODEX_START_PROMPT.md: prepend an archival notice; retain original body bytes.
- README.md/README.zh-CN.md and bilingual PROGRESS: current Heltec target,
  commands, actual evidence, host research and open physical gates. Historical
  progress remains explicitly separated; old results are not reclassified.
- Bilingual ARCHITECTURE: correct obsolete module label, actual boot order,
  staged config meaning and synchronous-dependency limits (English diagram).
- test/test_sequence_tracker/test_main.cpp: five bounded-capacity/session/
  restart characterizations using production tracker; no policy changes.
- Bilingual DEPENDENCY_BUDGET_AUDIT and BENCH_RUNBOOK: current S3 source/resource
  review, watchdog/UART/allocation limitations and planned safe ERR-021 injection.
- Bilingual TEST_PLAN and English MILESTONE_TASKS: exact new evidence and future
  timing/session/compatibility gates, without production milestone completion.
- tools/tdma_feasibility.py and test_tdma_feasibility.py: deterministic stdlib
  airtime/reservation arithmetic and independent vectors/budget/CLI scenarios.
- tools/check_consistency.py and test_check_consistency.py: selected current
  version/environment/adapter/link/open-physical/archive checks and negative fixtures.
- Bilingual TDMA_FEASIBILITY: candidate beacon/slot/session/timer/ADR contracts,
  complete ACK/bitmap costs, unknown timing assumptions and deduplication limits.
- Bilingual DECISIONS ADR-019, ERROR_LOG, this record, CHANGELOG and logs:
  rationale, actual failures/resolutions, exact cases/results and fingerprints.
  Exact final file inventory and every .cpp responsibility are in
  logs/build/iteration-015-review.json; command results are in validation.json.

### Commands actually executed

Installed PlatformIO executable/Python are used; publication copies replace
local paths with disclosed placeholders and normalize EOL/display whitespace.
Raw launcher output stays privately in ignored .pio/iteration-015.

| Command | Exit | Actual result | Full output |
|---|---:|---|---|
| `pio run -e heltec_wifi_lora_32_V3` | 0 | PASS, incremental 19.58 s / runner 20.625 s | logs/build/iteration-015-verification-esp32.log |
| `pio test -e native` | 0 | 307/307 PASS, zero skipped, 77.470 s / runner 78.218 s | logs/test/iteration-015-verification-native.log |
| `<PIO_PYTHON> -m unittest discover -s tools -p test_capture_bench.py -v` | 0 | 13/13 PASS, fake serial | logs/test/iteration-015-verification-capture.log |
| `<PIO_PYTHON> -m unittest discover -s tools -p test_tdma_feasibility.py -v` | 0 | 16/16 PASS, host-only arithmetic | logs/test/iteration-015-verification-model.log |
| `<PIO_PYTHON> -m unittest discover -s tools -p test_check_consistency.py -v` | 0 | 7/7 PASS, final correction | logs/test/iteration-015-final-consistency-tests.log |
| `<PIO_PYTHON> tools/check_consistency.py` | 0 | PASS, selected current docs | logs/test/iteration-015-final-consistency.log |
| `<PIO_PYTHON> tools/tdma_feasibility.py --scenarios --out logs/test/iteration-015-tdma-scenarios.json` | 0 | 216 deterministic analytical rows | logs/test/iteration-015-final-scenarios.log |

Each launch has a same-prefix result JSON. First two consistency-suite attempts
each exited 1, five passed/two failed: new Chinese link then checker field-name
regex (ERR-026). Both complete outputs are preserved; assertions were not
removed. Initial package inventory UnicodeEncodeError exit 1 remains in the
toolchain log; UTF-8 S3/native retries each exited 0 (ERR-006 recurrence).
Other version/GDB probes exited 0. A review usage limit rejected an earlier
launcher before execution, so that call supplied no test/build evidence.

All 302 original native names/order remain, plus five new tracker cases;
suite counts: app integration 38, store 56, runtime 47, codec 18, console 10,
driver 71, role/config 13, runtime reliability 24, sequence 12, logger 6,
adapter 12. Individual names/results: logs/test/iteration-015-scenarios.md.
No line/branch coverage percentage is claimed. Existing loss/delay/malformed/
wrong-identity/exact-deadline/reboot/full-counter tests were retained, not copied.

38 production/config/version hashes match baseline, as does firmware.bin
SHA256 8119557222af720f64aff9afec9d06d00cc8f2fa08f4e442366445b1af46f1a6.
main.cpp remains the unchanged 15-line composition/delegate. Source/core/apps,
wire bytes, NVS namespace/key/schema/blob, provisioning, IRQ/recovery/deadline
policy, pins, TCXO/regulator and fixed PHY do not change. RAM 32,096/327,680,
flash 342,560/3,342,336 match Iteration 014. ELF type sizes and configured stack
budgets are compiler/source evidence, not free/peak heap or physical stack use.
Toolchain: Core 6.1.19, installed espressif32 55.03.311 (display 55.3.311),
Arduino 3.3.11, IDF libs 5.5.5+sha.b774170ff46, Xtensa 14.2.0+20260121,
native 1.2.1, Unity 2.6.1, host MinGW GCC 6.3.0, PlatformIO Python 3.11.7.
No upgrade or third-party patch. See iteration-015-toolchain/packages-utf8 logs.

### Findings, classifications and next gate

Source review found no new reproduced production defect. The eight-session
cache is retained: native 1/5/8 sessions remember duplicates, 9/10/70 ordered
replay thrashes after eviction, boot churn competes for capacity and gateway
recreation loses volatile history. These are M2 limits, not DATA guarantees.
M4 should review bounded admission/schedule-associated session/window state,
retired-session expiry and reboot rejoin; estimated 70-record budgets are
analytical and do not constitute implemented allocations.

The host-only 216-row grid is analytical: clients 1/5/10/20/35/70, SF7/8/9,
16/68 application bytes, retries 0/1/2, individual/bitmap ACK with full metadata.
Hypothetical ten-second frames, cached-schedule 45-byte SF9 beacon and unknown
switch/processing/guard give 103 INFEASIBLE and 113 UNDETERMINED. Maximum
96-byte frame airtimes are 164096/297472/533504 us at SF7/8/9. No radio/channel
simulation, node-capacity or physical timing claim. M3 candidate has 17-byte
base + 6-byte entries: one entry fits, seventy do not fit a current frame.

Native role stimuli use Gateway network/node/gateway 1/1/1 and Client 1/2/1;
no physical roles were provisioned. Target Heltec V3.2 HF/S3FN8/SX1262/8 MB,
receipt quantity/revision/markings NOT VERIFIED. Physical distance, LOS/NLOS,
antenna/orientation, supply/current, packet count, PDR/ACK ratio, RSSI/SNR,
retry/latency/reset counts, heap/stack peaks and entropy NOT MEASURED.
Configured research PHY remains 915 MHz/BW125/SF7/CR4/5/preamble 8/explicit/CRC/
sync 0x12/10 dBm/SPI 1 MHz; SF9 is future control only. No port, upload, erase,
physical reboot/NVS/SPI/BUSY/DIO1/TCXO/RF/antenna test was performed.

ERR-008/009/010/021/023 remain open. S3 idle CPU0 watchdog does not prove CPU1
loop progress; default loop subscription is disabled. ERR-021 injection needs
reviewed isolated BUSY fixture, terminated RF and independent stop/recovery
observations. SDK pre-runtime NVS formatting still requires same-board backups.
M0–M2 physical acceptance IN PROGRESS; M3–M8 production NOT STARTED. Next:
inspect delivered boards, backup/security/layout, execute current runbook,
resolve recovery hold and measure switch/IRQ/process/drift before M3 design
freeze. Publish the verified branch and review PR only; do not merge main.


### ITERATION-015 pre-publication review

Review added explicit AGENTS protocol-version checking to the existing negative
version fixture; no case-count or production change. Publication-prefixed
consistency tests 7/7 and direct checker each exit 0; complete logs/results
retained. All 313 original log-area files and four append-only record prefixes
are preserved; the archived task body retains its exact bytes. All 38 production
inputs and firmware binary still match the tested baseline. Complete changed-
file/source ownership inventory is iteration-015-review.json; final staged
check, commit/push and independently verified PR/remote state follow. Main and
six historical branch heads were unchanged at publication preflight. No merge.


### ITERATION-015 staged formatting correction

First documentation commit cc5fe9a succeeded after staged check exit 0.
Second scoped staging check exited 2 on a new package log's blank EOF;
ERR-015 recurrence records original retention and whitespace-only correction.
No source/tool/test change or repeat firmware build is needed. Restaged review
must pass before the second commit; physical status remains unchanged.


### ITERATION-015 scoped commits before publication

Documentation commit cc5fe9a and reliability commit ba56667 succeeded; each
final staged check exited 0. New host tooling/design and complete iteration
records form the third scoped commit. Final publication is branch + review PR
only, with main unchanged. Tested firmware/native/model/capture inputs remain
unchanged since their passing runs; additional changes are documentation and
log formatting only. Final commit/push/remote/PR identifiers are reported after
actual execution rather than predicted in this record.


## ITERATION-016 preflight and initial verification — 2026-11-19

Codex fetched origin and verified clean main at
`e34e7296135b47ecd3af479fe0593f4118bc734b`, merge of PR #5, then created
`iteration-016-v34-physical-validation`. Two V3.4-marked boards and stock
monopoles are user reported. Serial enumeration showed six Bluetooth ports,
no Heltec port. No device opened. Published V3.2 schematic and installed
Arduino V3 variant provide reference pin and peripheral evidence only.

Firmware 0.2.0-alpha.1, protocol 1, schema 1 and RadioLib 7.8.1. The initial
reference S3 build exited 0. It included Wire due to dependency discovery
(RAM 33,576, flash 373,992), so Wire is now explicitly excluded from the
OLED-off environment. Initial OLED build exited 1 with missing dependency
output paths during overlapping PlatformIO operations. Initial native exited
1 on a Unity symbol collision in the new fixture; renamed helper, corrected
native 316/316 PASS exit 0. Capture 13/13 and model 16/16 exit 0. Full initial
outputs are retained under the iteration-016-first prefixes. ERR-027/028
record the failures. Sequential firmware verification follows. No physical
NVS, display, RF, packet counts, timing or antenna measurements.


## ITERATION-016 final software evidence — 2026-11-19

Codex, branch iteration-016-v34-physical-validation, base e34e7296135b47ecd3af479fe0593f4118bc734b.
Firmware 0.2.0-alpha.1, protocol 1, NVS schema 1. Historical logs retain their
original board revision and outcomes. The current blank run template adds
OLED/airtime fields for the integrated V3.4 pair.

| Command | Exit | Result and full log |
|---|---:|---|
| `pio run -e heltec_wifi_lora_32_V3` | 0 | 178.62 s. logs/build/iteration-016-final-esp32.log |
| `pio run -e heltec_wifi_lora_32_V3_oled` | 0 | 187.16 s. logs/build/iteration-016-final-oled.log |
| `pio test -e native` | 0 | 316/316 PASS, zero skipped, 79.632 s. logs/test/iteration-016-corrected-native.log |
| `<PIO_PYTHON> -m unittest discover -s tools -p test_capture_bench.py -v` | 0 | 13/13 fake serial. logs/test/iteration-016-first-capture.log |
| `<PIO_PYTHON> -m unittest discover -s tools -p test_tdma_feasibility.py -v` | 0 | 16/16 analytical. logs/test/iteration-016-first-model.log |
| `<PIO_PYTHON> -m unittest discover -s tools -p test_check_consistency.py -v` | 0 | 7/7. logs/test/iteration-016-final-consistency-tests.log |
| `<PIO_PYTHON> tools/check_consistency.py` | 0 | PASS. logs/test/iteration-016-final-consistency.log |

All 307 prior native names/order retained. Nine additions cover Gateway ACK
counts and errors, Client accepted versus rejected ACK/timeout/TX failures,
64-bit freshness/WAIT/STALE, formatting including N/A and maximum counts,
GPIO/reset ordering, changed-page updates and transfer failure, identical HELLO
bytes and ACK acceptance across OLED off/on/failure, and provisioning with
OLED and no radio operations. These exercise the production logic with fakes.
See validation.json and corrected-native.log for exact names. Logs replace
local path prefixes and normalize display whitespace. Raw temporary build
output is private. ERR-027 and ERR-028 retain the failed runs and corrections.

The final S3 output resolves espressif32 55.3.311, Arduino 3.3.11, IDF libs
5.5.5+sha.b774170ff46, Xtensa 14.2.0+20260121 and RadioLib 7.8.1. Wire 3.3.11
is framework-supplied. No new external library. Baseline RAM/flash
32,096/342,560, OLED off 32,184/342,852 (+88/+292), OLED on 33,960/377,488
(+1,776/+34,636 relative to off). ELF probes verify Wire exclusion from off
and sizeof 384/9,088/10,040 bytes for OledStatusDisplay/FirmwareRuntime/
Esp32Firmware in the OLED build. These sizes overlap. See
logs/build/iteration-016-resource-probe.log. No physical heap, stack or I²C
latency measurements. Firmware SHA-256s are in iteration-016-validation.json.

Changes: PlatformIO selects the reference or OLED image. The display module
owns power/reset, formatting and bounded I²C. Esp32Firmware owns lifetime,
FirmwareRuntime controls when snapshots and I/O occur, and Gateway/Client
count qualifying role events without changing existing transaction accounting.
RadioDriver exposes read-only state. Test fakes inject only boundary calls.
Bilingual AGENTS/README, hardware/readiness, architecture, test, bench and
logging docs describe the new candidate. ADR-020 records the choices. The
last inventory in iteration-016-review.json lists files by path.

Focused review: main remains 15 lines. The SX1262 adapter remains the only
radio owner. No change to RadioDriver state transitions, SerialLogger queue,
NvsConfigStore/Preferences, FrameCodec, SequenceTracker or radio pin/PHY
constants. Session progression and ACK validation keep their original order.
Gateway reception/duplicates are counted only at deduplication, ACK starts
only on transmit success and completions on TX_DONE. Failed RadioDriver calls
bump a diagnostic counter. Application totals wrap as unsigned uint32_t.
The display reserves two 176-byte text pages in RAM and sends one bounded
chunk with up to 31 bytes. Formatting and rendering run on the loop task.
Wire allocates buffers on begin and uses synchronous SDK locks. Even in RX,
DIO1 can arrive while a transfer is in progress. Runtime observes maxima for
write spans and summed refresh I/O and gates TX/ACK wait/reboot. No physical
latency bound follows. ERR-008/009/010/021/023 remain open.

Native role fixtures use network/GW/client IDs 1/1/2 and interval 15,000 ms
for the new scenarios. Hardware roles unprovisioned. 915.0 MHz remains a
provisional research setting outside the Indonesian 920–923 MHz reference
LPWAN band. Analytic HELLO/ACK airtimes 66.816/82.176 ms, modeled 15 s duty
fraction 0.44544%/0.54784% for a single normal pair. No duty limiter added.
Actual RF SKU, antenna marks, connector, wiring, crystal, DC-DC, USB/flash
and supply remain unconfirmed. No port opened, upload, erase, receive metric,
NVS persistence, OLED photo, RF capture, PDR, packet count, orientation,
latency or reset measurements. M0–M2 physical IN PROGRESS. Next: confirm
hardware, RF setup and same-board backups, then obtain authorized OLED-off
and OLED-on 3 m closed-cohort captures before M3 timing work.


## ITERATION-016.1 — Hardware synchronization and bench readiness, 2026-11-19

Codex continued the clean iteration-016-v34-physical-validation branch from
28d53a69665e87f9229191f6ed652e812c2265d6. PR #6 was open, main was
e34e7296135b47ecd3af479fe0593f4118bc734b. Firmware 0.2.0-alpha.1, protocol 1,
NVS schema 1, RadioLib 7.8.1. Owner confirms two ESP32-S3/SX1262 Heltec WiFi
LoRa 32 V3.4 boards with the V3.2 wiring, stock monopoles and 902–928 MHz
procurement. Owner reports the SMT and crystal changes. V3.2 schematic is
the electrical reference. Physical SKU, antenna characteristics, board
circuit measurements, supply, flash security/layout and OLED remain pending.

| Executed command | Exit | Result |
|---|---:|---|
| `pio run -e heltec_wifi_lora_32_V3` | 0 | OLED off. RAM 32,184 / flash 342,852 B |
| `pio run -e heltec_wifi_lora_32_V3_oled` | 0 | OLED on. RAM 33,960 / flash 377,488 B |
| `pio test -e native` | 0 | 316/316 passed, zero skipped, identical cases/order |
| `<PIO_PYTHON> -m unittest discover -s tools -p test_capture_bench.py -v` | 0 | 13/13 |
| `<PIO_PYTHON> -m unittest discover -s tools -p test_tdma_feasibility.py -v` | 0 | 16/16 |
| `<PIO_PYTHON> -m unittest discover -s tools -p test_check_consistency.py -v` | 0 | 7/7 |
| `<PIO_PYTHON> tools/check_consistency.py` | 0 | PASS |
| `pio device list` | 0 | Six Bluetooth virtual ports, no CP2102 |

Complete results are indexed in logs/build/iteration-016.1-validation.json.
Firmware commands ran sequentially. Both firmware.bin SHA-256 hashes match
Iteration 016 exactly. espressif32 55.3.311, Arduino 3.3.11, IDF libs
5.5.5+sha.b774170ff46, Xtensa 14.2.0+20260121. No required check failed.
Checked installed esptool help without selecting/opening a device. No ROM
or upload example was executed. Publication logs sanitize machine paths and
Bluetooth instance identifiers. Raw output remains private.

AGENTS, bilingual README/HARDWARE/ARCHITECTURE/PROGRESS/readiness describe
owner facts, manufacturer reference and open physical measurements. The board
pin header changes comments only. The runbooks and blank run template correct
Windows enumeration, private ROM backups, OLED upload and explicit Gateway
1/1/1 and Client 1/2/1 with 15,000 ms on both. Detailed local regulatory
analysis is removed from active procedures. Prior records remain intact.
DEPENDENCY_BUDGET_AUDIT and ERROR_LOG record the I²C/radio review. The 3 ms
operation timeout excludes lock waits, and Gateway IRQ service can slip to
the next loop during a display transfer. Direct measurement is pending. No
reproduced software defect, implementation, pin, PHY or protocol change.
No new architectural decision or user-visible release behavior.

No physical provisioning, serial port open, flash, erase, reset or capture.
Distance, orientation, packet counts, power, PDR, RSSI/SNR, ACK results and
IRQ/display/NVS/RF timings are NOT MEASURED. ERR-008/009/010/021/023 remain
open. M0–M2 physical acceptance is IN PROGRESS. Identify the first board in
Windows with a suitable RF load, known data cable and manual ROM entry.
Then preserve the same-board backup, verify layout/security and repeat for
the other board before the OLED upload. PR #6 remains open for review.


## ITERATION-018 — Research-to-code traceability, 2026-11-19

Codex based codex/iteration-018-research-traceability on fetched origin/main
541e2e8b985f7cd67ca4d1f1af323c46aed4333e, merge of PR #6. The prior worktree
had no tracked changes and four untracked source PDFs. All remain intact
and ignored narrowly under paper-references/*.pdf. No paper was previously
tracked. The owner authorized commit and push of the research branch with
the documentation and permitted artwork. Firmware 0.2.0-alpha.1, protocol 1,
config schema 1, RadioLib 7.8.1.

Inspected printed pages and zero-based indices of 15 figures with pdfinfo,
pdftotext and pdftoppm from the local files. Rendered all selected pages and
visually inspected them. Cropped original LoRaHART Figs. 1–3 from 600 DPI
renders under CC BY 4.0. R1's BY-NC-ND, R2's reserved rights and R4's IEEE
notice were checked. Six SVGs use independently composed explanatory boxes
and do not include original restricted artwork or experimental data. Rendered
all six SVGs with a local headless browser and visually checked all nine final
assets. The figure register records captions, reproducible crop bounds,
licenses, file identities and design/code links. No restricted PDFs, original
paper art from R1/R2/R4, or local render sheets enter the publication tree.

Reference README summarizes the four primary works. The traceability matrix
maps their decisions to verified functions and exact tests, lists evidence by
level, and audits shared codec, session/deduplication, radio ownership, ACK,
IRQ and failure boundaries. Bilingual PROTOCOL clarifies implemented versus
planned sections, slot calculations, recovery and the distinction between
profile commits and scheduled retunes. README, AGENTS and PROGRESS refresh
navigation and the merged baseline. One existing test in test_frame_codec
now verifies all reserved IDs and representative unknown IDs on both encode
and decode. No production source files, firmware constants, architecture,
protocol version or release behavior changed. No new ADR or changelog item.

| Executed command | Exit | Exact result |
|---|---:|---|
| `pio run -e heltec_wifi_lora_32_V3` | 0 | PASS, RAM 32,184 B, flash 342,852 B. logs/build/iteration-018-verification-esp32.log |
| `pio run -e heltec_wifi_lora_32_V3_oled` | 0 | PASS, RAM 33,960 B, flash 377,488 B. logs/build/iteration-018-verification-oled.log |
| `pio test -e native` | 0 | Initial 316/316 PASS. logs/test/iteration-018-verification-native.log |
| `pio test -e native` | 0 | After codec test expansion 316/316 PASS, zero skipped, same case order. logs/test/iteration-018-final-native.log |
| `<PIO_PYTHON> -m unittest discover -s tools -p test_capture_bench.py -v` | 0 | 13/13 PASS, fake serial. logs/test/iteration-018-verification-capture.log |
| `<PIO_PYTHON> -m unittest discover -s tools -p test_tdma_feasibility.py -v` | 0 | 16/16 PASS, analytical. logs/test/iteration-018-verification-model.log |
| `<PIO_PYTHON> -m unittest discover -s tools -p test_check_consistency.py -v` | 0 | 7/7 PASS. logs/test/iteration-018-final-consistency-tests.log |
| `<PIO_PYTHON> tools/check_consistency.py` | 0 | PASS. logs/test/iteration-018-final-consistency.log |

Full logs normalize path prefixes and display whitespace. Raw outputs remain
in ignored .pio/iteration-018. Compared firmware SHA-256 values to the merged
016.1 evidence. Both match byte-for-byte. Actual platform 55.3.311, Arduino
3.3.11, IDF libs 5.5.5+sha.b774170ff46, Xtensa 14.2.0+20260121. Validation
JSON records each result, asset fingerprint, published links and test names.
Main remains a 15-line delegate. The PDF renderer printed a MiKTeX OS-support
notice but produced complete text and image outputs. No required check failed.

Roles were exercised in host tests only. No USB port, flash, reboot, NVS or
RF operation was performed. Distances, supply, RF packet count, RSSI/SNR, PDR,
latency, collision and antenna metrics are NOT MEASURED. ERR-008/009/010/021/023
remain open. M0–M2 physical IN PROGRESS, M3–M8 production NOT STARTED. Next
bench step is the existing one-board enumeration and preservation procedure.
M3 will need measured radio service/turnaround and drift plus an explicit
BEACON/DATA compatibility review before any production scheduler work.

## Iteration 019 — Scheduled research implementation and audit

Client date 2026-11-20. Started `codex/iteration-019-research-implementation`
at fetched Iteration 018 `0735bb8ef5cb7c1d677c98f2123c4a3f6cb7a1ea`; main
baseline `541e2e8b985f7cd67ca4d1f1af323c46aed4333e`. Firmware remains
`0.2.0-alpha.1` and NVS schema 1. Default and OLED builds use v1. The v2
research build uses the same role selection, one radio, and a separate codec.
The [audit](../research/ITERATION_019_AUDIT.md) and [traceability](../research/ALGORITHM_TRACEABILITY.md)
describe the findings and adaptations. All four PDF fingerprints matched the
register. PDFs were excluded from Git and the source figures were untouched.

Source responsibilities. `scheduled_protocol.cpp` validates and serializes
v2 messages. Its header defines fixed-profile airtime and the slot calendar.
`scheduled_link.cpp` runs both real roles through `RadioTransport`.
`firmware_runtime.cpp` selects the proper role path and reports the wire
profile. `sx1262_hardware.cpp` applies the restored PA configuration and
checks OCP initialization. Project constants and the OLED freshness window
follow the restored settings. `src/main.cpp` is the same 15-line delegate;
v1 HELLO/ACK codec, golden frames, M2 role source, pins and NVS storage code
are unchanged. Existing stored intervals survive. Operator examples use
network 1, gateway 1, client 2 and 10,000 ms on both roles.

Initial firmware builds passed before the OCP correction (`logs/build/iteration-019-verification-*.log`).
First and second native runs exited 1 (`logs/test/iteration-019-verification-native.log`
and `logs/test/iteration-019-final-native.log`). See ERR-029 for stale fixtures,
host log interleaving and corrective work; ERR-030 records the power audit.
The final checks below ran against the corrected source. Build and test
transcripts normalize path prefixes to `<WORKSPACE>`, `<PLATFORMIO_HOME>`
and `<USER_HOME>` and normalize display whitespace. Raw outputs stay under
the ignored `.pio/iteration-019/` directory.

| Command | Exit | Result and transcript |
|---|---:|---|
| `pio run -e heltec_wifi_lora_32_V3` | 0 | PASS, `logs/build/iteration-019-release-esp32.log` |
| `pio run -e heltec_wifi_lora_32_V3_oled` | 0 | PASS, `logs/build/iteration-019-release-oled.log` |
| `pio run -e heltec_wifi_lora_32_V3_research` | 0 | PASS, both roles in one image, `logs/build/iteration-019-release-research.log` |
| `pio test -e native` | 0 | 333/333, 0 failed/skipped. Sixteen scheduled cases and one new OCP fault case. `logs/test/iteration-019-release-native.log` |
| `<PIO_PYTHON> -m unittest discover -s tools -p test_capture_bench.py -v` | 0 | 13/13, fake serial, `logs/test/iteration-019-release-capture.log` |
| `<PIO_PYTHON> -m unittest discover -s tools -p test_tdma_feasibility.py -v` | 0 | 16/16, analytical, `logs/test/iteration-019-release-model.log` |
| `<PIO_PYTHON> -m unittest discover -s tools -p test_check_consistency.py -v` | 0 | 7/7, `logs/test/iteration-019-release-consistency-tests.log` |
| `<PIO_PYTHON> tools/check_consistency.py` | 0 | PASS, `logs/test/iteration-019-release-consistency.log` |
| `<PIO_PYTHON> tools/tdma_feasibility.py --scenarios --out logs/test/iteration-019-tdma-scenarios.json` | 0 | 216 earlier-model workload cases, `logs/test/iteration-019-verification-scenarios.log` |

Resolved PlatformIO Core 6.1.19, Espressif32 55.3.311, Arduino 3.3.11,
IDF libraries `5.5.5+sha.b774170ff46`, Xtensa `14.2.0+20260121`,
RadioLib 7.8.1. PlatformIO reports static RAM / flash of 32,184 / 342,876
bytes for M2, 33,960 / 377,532 with OLED, and 31,752 / 342,508 for research.
Against the Iteration 018 default, the research profile uses 432 fewer RAM
bytes and 344 fewer flash bytes. It replaces the M2 role path and omits
OLED. These figures describe linked images. Heap, stack and timing high
water marks remain NOT MEASURED.

For fixed SF7 and 50 ms guards, `logs/test/iteration-019-v2-airtime.json`
uses the existing Python `Phy()` and `airtime_us()` model independently.
Set `B = airtime_us(34, Phy())`, `A = airtime_us(37, Phy())`, and
`D = airtime_us(32 + grant, Phy())`. For grant lengths 0, 8 and 64,
the last feedback close is `4 * (D + A) + 32 * 50000` µs after the beacon
anchor and the full reservation is `B + 4 * (D + A) + 34 * 50000` µs.
The cases are arithmetic, with no sampled delay, loss or clocks. Native
tests simulate packet and ACK loss, repeat and duplicate handling, timing
boundaries, mismatched identities and role recreation. They do not measure
physical NVS, supply, IRQ, radio, range, PDR or guard reliability.

Next, follow the same-board backup and authorized M0–M2 link procedure.
Then measure the v2 one-client schedule, turnaround, IRQ jitter and drift
with both boards running the research image. Verify controlled loss, retries
and supply margin before increasing the client count or defining ADR.

## Iteration 020 — Multi-client scheduling and application delivery

2026-11-20. Published Iteration 019 `979d873fad629aedcdf0e8a565b4ad3681bbea61`
was fetched and absent from `origin/main` at
`541e2e8b985f7cd67ca4d1f1af323c46aed4333e`. The working branch
`codex/iteration-020-multiclient-payload-scheduling` starts at the published
019 commit. The PR base is the 019 branch. Firmware version and NVS schema
remain `0.2.0-alpha.1` and `1`. The v1 and v2 codecs retain their wire
formats, and the v2 calendar keeps an independent 10 s feedback budget.

`multiclient_protocol.cpp` validates the v3 wire format and calculates the
calendar. `multiclient_link.cpp` runs both roles over `RadioTransport` with
per-client delivery state and shared retry grants. `payload_port.h` owns
the copied pending bytes and the receive callback. `FirmwareRuntime` wires
that interface to the real role path and the bench example. The same binary
selects a role from NVS. `main.cpp` is still the same 15-line entry point.
Provisioning uses network 1, gateway 1 and unique client IDs 2–9 on the
shipped roster. Saved intervals remain authoritative. The approved 3,000 ms
report default, 1,000 ms M2 ACK timeout and 1,000 ms research target are
independent. The v3 eight-client roster derives 6,516 ms, with SF7 and a
provisional 50 ms guard. Live SF switching remains future work.

The first ESP32 build failed on the Arduino `bit` macro, the first targeted
native compile failed on a GCC 6 attribute, and a later native runtime
fixture failed to drain the UART before checking the output. ERR-031 and
ERR-032 retain the reproductions. The corrected release commands below
completed with exit 0. Logs replace workspace, PlatformIO and user path
prefixes with disclosed placeholders and normalize display whitespace.
Earlier logs and paper assets are retained. No source PDFs are tracked.

| Command | Exit | Result and transcript |
|---|---:|---|
| `pio run -e heltec_wifi_lora_32_V3` | 0 | PASS, `logs/build/iteration-020-release-esp32.log` |
| `pio run -e heltec_wifi_lora_32_V3_oled` | 0 | PASS, `logs/build/iteration-020-release-oled.log` |
| `pio run -e heltec_wifi_lora_32_V3_research` | 0 | PASS, `logs/build/iteration-020-release-research.log` |
| `pio run -e heltec_wifi_lora_32_V3_multiclient` | 0 | PASS, `logs/build/iteration-020-release-multiclient.log` |
| `pio test -e native` | 0 | 353/353 including 20 v3 codec, payload, scheduling and multi-node cases, `logs/test/iteration-020-release-native.log` |
| `pio test -e native_multiclient` | 0 | 3/3 production runtime/client/gateway cases, `logs/test/iteration-020-release-runtime.log` |
| `<PIO_PYTHON> -m unittest discover -s tools -p test_capture_bench.py -v` | 0 | 13/13, `logs/test/iteration-020-release-capture.log` |
| `<PIO_PYTHON> -m unittest discover -s tools -p test_tdma_feasibility.py -v` | 0 | 16/16, `logs/test/iteration-020-release-model.log` |
| `<PIO_PYTHON> -m unittest discover -s tools -p test_model_multiclient.py -v` | 0 | 3/3, `logs/test/iteration-020-release-capacity-tests.log` |
| `<PIO_PYTHON> -m unittest discover -s tools -p test_check_consistency.py -v` | 0 | 9/9, `logs/test/iteration-020-release-consistency-tests.log` |
| `<PIO_PYTHON> tools/check_consistency.py` | 0 | PASS, `logs/test/iteration-020-release-consistency.log` |
| `<PIO_PYTHON> tools/model_multiclient.py --out logs/test/iteration-020-capacity.json` | 0 | 63 analytical scenarios, `logs/test/iteration-020-capacity.log` |

All final tests passed with zero failures or skips. No new compiler warnings
appeared in the final firmware logs. Resolved tools were PlatformIO Core
6.1.19, Espressif32 55.3.311, Arduino 3.3.11, ESP-IDF libraries
`5.5.5+sha.b774170ff46`, Xtensa `14.2.0+20260121` and RadioLib 7.8.1.

| Image | Static RAM bytes | Flash bytes | RAM and flash change vs. Iteration 019 |
|---|---:|---:|---|
| M2 | 32,184 | 342,872 | 0 / −4 |
| M2 OLED | 33,960 | 377,524 | 0 / −8 |
| v2 research | 31,752 | 342,508 | 0 / 0 |
| v3 multi-client | 32,472 | 346,280 | +720 / +3,772 vs. v2 |

The analytical 64-byte, 50 ms cases reserve 6.515504 s for eight clients and
7.274608 s for a hypothetical ten-client format. The 20-client case needs
10.998448 s and has an oversized grant. The 70-client lower bound is
27.020528 s without the unencodable controls. Native tests use host clocks
and injected radio events. No board, USB, NVS, RF output, application stack
watermark, turnaround or oscillator drift was measured. Next, capture
two-node v3 timing and loss recovery on the authorized bench. Use those
measurements before designing gateway-controlled ADR activation and fallback.

## Iteration 020.1 — Protocol v3 OLED integration

2026-11-20. Created local branch `codex/iteration-020-1-multiclient-oled`
from fetched Iteration 020 `75a99dfb0474680f90eb9d9685e5a079595f8e26`.
Fetched main was `541e2e8b985f7cd67ca4d1f1af323c46aed4333e`.

The pre-edit audit found that the OLED constructor path and status renderer
were tied to the M2 coordinator. The display gate protected current TX and
local M2 ACK wait. The v3 role can return to WAIT while peers still have
DATA and retry windows, so that M2 gate cannot be reused. Existing Wire
ownership, timeout, single-chunk service and GPIO sequencing were retained.

`Esp32Firmware` owns the same OLED object before the combined runtime.
`MulticlientLink` publishes validated receive, DATA, retry, payload and
bitmap telemetry. It reports a quiet tail after the entire active calendar.
`FirmwareRuntime` checks that tail and the IRQ latch after serial and again
before the display service call. It latches a display fault above the 10 ms
step budget. The renderer consumes a v3 `DisplaySnapshot` and the headless
image uses the same protocol and role logic. See ADR-023 and the bilingual
OLED diagnostics and startup guides. PHY and pins, v3 codec and calendar,
reporting interval (3,000 ms), M2 timeout (1,000 ms), firmware version
`0.2.0-alpha.1`, NVS schema 1 and thin `main.cpp` are preserved.

| Final command | Exit | Result and transcript |
|---|---:|---|
| `pio run -e heltec_wifi_lora_32_V3` | 0 | PASS, `logs/build/iteration-020.1-verified-esp32.log` |
| `pio run -e heltec_wifi_lora_32_V3_oled` | 0 | PASS, `logs/build/iteration-020.1-verified-oled.log` |
| `pio run -e heltec_wifi_lora_32_V3_research` | 0 | PASS, `logs/build/iteration-020.1-verified-research.log` |
| `pio run -e heltec_wifi_lora_32_V3_multiclient` | 0 | PASS, `logs/build/iteration-020.1-verified-multiclient.log` |
| `pio run -e heltec_wifi_lora_32_V3_multiclient_oled` | 0 | PASS, `logs/build/iteration-020.1-final-multiclient-oled.log` |
| `pio test -e native` | 0 | 354/354, `logs/test/iteration-020.1-verified-native.log` |
| `pio test -e native_multiclient` | 0 | 3/3, `logs/test/iteration-020.1-verified-runtime.log` |
| `pio test -e native_multiclient_oled` | 0 | 8/8, `logs/test/iteration-020.1-final-runtime-oled.log` |
| `<PIO_PYTHON> -m unittest discover -s tools -p test_capture_bench.py -v` | 0 | 13/13, `logs/test/iteration-020.1-verified-capture.log` |
| `<PIO_PYTHON> -m unittest discover -s tools -p test_tdma_feasibility.py -v` | 0 | 16/16, `logs/test/iteration-020.1-verified-model.log` |
| `<PIO_PYTHON> -m unittest discover -s tools -p test_model_multiclient.py -v` | 0 | 3/3, `logs/test/iteration-020.1-verified-capacity-tests.log` |
| `<PIO_PYTHON> -m unittest discover -s tools -p test_check_consistency.py -v` | 0 | 9/9, `logs/test/iteration-020.1-final-consistency-tests.log` |
| `<PIO_PYTHON> tools/check_consistency.py` | 0 | PASS, `logs/test/iteration-020.1-final-consistency.log` |

All cases selected by each environment passed. The combined suite includes
the three headless runtime regressions plus five OLED-specific cases.
No compiler warnings were reported by the final firmware checks.
Earlier successful builds and host checks are preserved with the `release`,
`nativecheck` and `verified` run labels. Transcripts normalize line endings
and replace workspace, PlatformIO and user path prefixes. Raw streams
remain in the ignored `.pio/iteration-020.1/` directory.

The builds resolved PlatformIO Core 6.1.19, Espressif32 55.3.311, Arduino
3.3.11, IDF libraries `5.5.5+sha.b774170ff46`, Xtensa `14.2.0+20260121`,
and RadioLib 7.8.1. Static RAM / flash sizes were 32,592 / 347,124 B for
v3 headless and 34,376 / 383,212 B for v3 OLED, a difference of 1,784 /
36,088 B. M2, M2 OLED and v2 measured 32,184 / 342,872 B, 33,960 /
377,532 B and 31,752 / 342,508 B, respectively.

The host exercises v3 role and display behavior with virtual radio, clock
and I²C events. No board was flashed, and no physical OLED, NVS, RF or
timing evidence was collected. Compare v3 builds on the same boards and
record OLED step time, SCL, NSS, DIO1, and scheduled packet outcomes.

### Iteration 020.1 follow-up — Remove the headless firmware target

2026-11-20. Removed `heltec_wifi_lora_32_V3_multiclient` from PlatformIO and
the active English and Chinese instructions. `heltec_wifi_lora_32_V3_multiclient_oled`
now extends the base board with both v3 and OLED flags. The before/after
resolved options from `pio project config --json-output` match for every
retained environment apart from the OLED inheritance declaration. The two generated cache trees for the
retired target contained 44,217,074 and 13,029,370 bytes. Earlier build
and test records remain intact. The application source and the two v3
native test environments are unchanged.

The v3 OLED build exited 0. Its linked size remains 34,376 bytes of RAM
and 383,212 bytes of flash. Its SHA-256 changed on the full rebuild. See
the hash comparison note in ERROR_LOG.md. Host results follow.

| Command | Exit | Result and transcript |
|---|---:|---|
| `pio run -e heltec_wifi_lora_32_V3_multiclient_oled` | 0 | PASS, `logs/build/iteration-020.1-cleanup-multiclient-oled.log` |
| `pio run -e heltec_wifi_lora_32_V3_research` | 0 | PASS, `logs/build/iteration-020.1-cleanup-research.log` |
| `pio run -e heltec_wifi_lora_32_V3` | 0 | PASS, `logs/build/iteration-020.1-cleanup-esp32.log` |
| `pio run -e heltec_wifi_lora_32_V3_oled` | 0 | PASS, `logs/build/iteration-020.1-cleanup-oled.log` |
| `pio test -e native` | 0 | 354/354, `logs/test/iteration-020.1-cleanup-native.log` |
| `pio test -e native_multiclient` | 0 | 3/3, `logs/test/iteration-020.1-cleanup-runtime.log` |
| `pio test -e native_multiclient_oled` | 0 | 8/8, `logs/test/iteration-020.1-cleanup-runtime-oled.log` |
| `<PIO_PYTHON> -m unittest discover -s tools -p test_capture_bench.py -v` | 0 | 13/13, `logs/test/iteration-020.1-cleanup-capture.log` |
| `<PIO_PYTHON> -m unittest discover -s tools -p test_tdma_feasibility.py -v` | 0 | 16/16, `logs/test/iteration-020.1-cleanup-model.log` |
| `<PIO_PYTHON> -m unittest discover -s tools -p test_model_multiclient.py -v` | 0 | 3/3, `logs/test/iteration-020.1-cleanup-capacity-tests.log` |
| `<PIO_PYTHON> -m unittest discover -s tools -p test_check_consistency.py -v` | 0 | 9/9, `logs/test/iteration-020.1-cleanup-consistency-tests.log` |
| `<PIO_PYTHON> tools/check_consistency.py` | 0 | PASS, `logs/test/iteration-020.1-cleanup-consistency.log` |

No hardware was flashed or measured.

### Iteration 020.1 follow-up — Show the Client OLED at boot

2026-11-20. Branch `codex/iteration-020-1-multiclient-oled`, base
`75a99dfb0474680f90eb9d9685e5a079595f8e26`. A host regression reproduced
the dark Client display when beacon RX started before the first OLED draw.
`FirmwareRuntime` now gives the configured v3 OLED Client up to 400 ms of
radio standby at startup. The display draws the LINK page with `LAST WAIT`.
Beacon RX starts after the display is ready, after a display fault, or at
the startup deadline. After startup, the existing quiet-tail check still
controls display writes.

Three runtime cases cover startup without a beacon, timeout and I2C failure.
The early-ACK case also checks that display writes stay out of radio windows.
ADR-025 records the startup decision. ERR-033 links the original failure.
Firmware `0.2.0-alpha.1`, Protocol v3, NVS schema 1 and the RF profile are
unchanged. The v3 OLED build reports 34,384 bytes of static RAM and 383,476
bytes of flash. Toolchain: PlatformIO Core 6.1.19, Espressif32 55.3.311,
RadioLib 7.8.1, Arduino 3.3.11, ESP-IDF 5.5.5 and Xtensa GCC 14.2.0.

| Command | Exit | Result and transcript |
|---|---:|---|
| `pio test -e native_multiclient_oled` (before fix) | 1 | New regression reproduced the Client startup failure, `logs/test/iteration-020.1-client-boot-repro-runtime-oled.log` |
| `pio run -e heltec_wifi_lora_32_V3_multiclient_oled` | 0 | PASS, `logs/build/iteration-020.1-client-boot-multiclient-oled.log` |
| `pio run -e heltec_wifi_lora_32_V3_research` | 0 | PASS, `logs/build/iteration-020.1-client-boot-research.log` |
| `pio run -e heltec_wifi_lora_32_V3` | 0 | PASS, `logs/build/iteration-020.1-client-boot-esp32.log` |
| `pio run -e heltec_wifi_lora_32_V3_oled` | 0 | PASS, `logs/build/iteration-020.1-client-boot-oled.log` |
| `pio test -e native` | 0 | 354/354, `logs/test/iteration-020.1-client-boot-native.log` |
| `pio test -e native_multiclient` | 0 | 3/3, `logs/test/iteration-020.1-client-boot-runtime.log` |
| `pio test -e native_multiclient_oled` | 0 | 11/11, `logs/test/iteration-020.1-client-boot-runtime-oled.log` |
| `<PIO_PYTHON> -m unittest discover -s tools -p test_capture_bench.py -v` | 0 | 13/13, `logs/test/iteration-020.1-client-boot-capture.log` |
| `<PIO_PYTHON> -m unittest discover -s tools -p test_tdma_feasibility.py -v` | 0 | 16/16, `logs/test/iteration-020.1-client-boot-model.log` |
| `<PIO_PYTHON> -m unittest discover -s tools -p test_model_multiclient.py -v` | 0 | 3/3, `logs/test/iteration-020.1-client-boot-capacity-tests.log` |
| `<PIO_PYTHON> -m unittest discover -s tools -p test_check_consistency.py -v` | 0 | 9/9, `logs/test/iteration-020.1-client-boot-consistency-tests.log` |
| `<PIO_PYTHON> tools/check_consistency.py` | 0 | PASS, `logs/test/iteration-020.1-client-boot-consistency.log` |

Transcript paths use the existing placeholders for the local workspace,
user and PlatformIO directories. No physical measurements were taken.
On the bench, check the Client shows `LAST WAIT` on a cold boot with the
Gateway off, then confirm beacon reception and the first accepted DATA ACK.

### Iteration 020.1 follow-up — Reaudit OLED rotation and v3 retries

2026-11-20. Branch `codex/iteration-020-1-multiclient-oled`, base
`75a99dfb0474680f90eb9d9685e5a079595f8e26`. Reviewed OLED initialization,
snapshot rendering, I²C chunking and the runtime gate. On the radio path,
reviewed IRQ polling, beacon and grant anchors, session checks, payload
identity, application delivery and aggregate feedback. Reproduced OLED
page jumps and premature gateway retry acceptance (ERR-034 and ERR-035).

`OledStatusDisplay` now advances one page after a complete repaint and its
five-second dwell. It draws the title last and resumes a split repaint.
`FirmwareRuntime` adds 150 ms to the default OLED gateway's derived
superframe, giving an advertised period of 6,666 ms for eight 64-byte
budgets. `MulticlientLink` requires timely TX_DONE before opening the
corresponding gateway retry slots. ADR-026 and ADR-027 record the decisions.
`src/main.cpp` remains the Arduino setup/loop delegate. No second v3
firmware environment was added.

Firmware 0.2.0-alpha.1, protocol v3, NVS schema 1, 915.0 MHz, the requested
22 dBm TX power, 3,000 ms report default, 1,000 ms M2 ACK timeout and
relative v3 slots remain as before. PlatformIO Core 6.1.19, Espressif32
55.3.311, Arduino 3.3.11, ESP-IDF libraries 5.5.5, Xtensa GCC 14.2.0 and
RadioLib 7.8.1. The v3 OLED build reports 34,400 bytes of static RAM
and 383,936 bytes of flash. OLED page updates use fixed buffers. Runtime
heap, stack high-water mark and physical timing were not measured.

The first repro runs could not open the installed PlatformIO lock file
(exit 1 each, `logs/test/iteration-020.1-page-retry-repro-runtime-oled.log`
and `logs/test/iteration-020.1-page-retry-repro-link.log`). Approved
toolchain access reached both expected baseline assertions (exit 1 each,
`logs/test/iteration-020.1-page-retry-baseline-runtime-oled.log` and
`logs/test/iteration-020.1-page-retry-baseline-link.log`). The first
focused compile used a parameter attribute unsupported by the native
compiler (exit 1 each, `logs/test/iteration-020.1-page-retry-focused-runtime-oled.log`
and `logs/test/iteration-020.1-page-retry-focused-link.log`). The corrected
focused checks passed (exit 0, 13/13 and 23/23,
`logs/test/iteration-020.1-page-retry-focused2-runtime-oled.log` and
`logs/test/iteration-020.1-page-retry-focused2-link.log`).

| Final command | Exit | Result and transcript |
|---|---:|---|
| `pio run -e heltec_wifi_lora_32_V3_multiclient_oled` | 0 | PASS, `logs/build/iteration-020.1-page-retry-final-multiclient-oled.log` |
| `pio run -e heltec_wifi_lora_32_V3_research` | 0 | PASS, `logs/build/iteration-020.1-page-retry-final-research.log` |
| `pio run -e heltec_wifi_lora_32_V3` | 0 | PASS, `logs/build/iteration-020.1-page-retry-final-esp32.log` |
| `pio run -e heltec_wifi_lora_32_V3_oled` | 0 | PASS, `logs/build/iteration-020.1-page-retry-final-oled.log` |
| `pio test -e native` | 0 | 356/356, `logs/test/iteration-020.1-page-retry-final-native.log` |
| `pio test -e native_multiclient` | 0 | 3/3, `logs/test/iteration-020.1-page-retry-final-runtime.log` |
| `pio test -e native_multiclient_oled` | 0 | 13/13, `logs/test/iteration-020.1-page-retry-final-runtime-oled.log` |
| `<PIO_PYTHON> -m unittest discover -s tools -p test_capture_bench.py -v` | 0 | 13/13, `logs/test/iteration-020.1-page-retry-final-capture.log` |
| `<PIO_PYTHON> -m unittest discover -s tools -p test_tdma_feasibility.py -v` | 0 | 16/16, `logs/test/iteration-020.1-page-retry-final-model.log` |
| `<PIO_PYTHON> -m unittest discover -s tools -p test_model_multiclient.py -v` | 0 | 3/3, `logs/test/iteration-020.1-page-retry-final-capacity-tests.log` |
| `<PIO_PYTHON> -m unittest discover -s tools -p test_check_consistency.py -v` | 0 | 9/9, `logs/test/iteration-020.1-page-retry-final-consistency-tests.log` |
| `<PIO_PYTHON> tools/check_consistency.py` | 0 | PASS, `logs/test/iteration-020.1-page-retry-final-consistency.log` |

Tested role IDs were Gateway 1 and roster clients 2 through 9. The full
roster OLED tests used a simulated one-millisecond I²C transfer. The
runtime tests check all phases against the guard, while the network tests
exercise beacon, grant, and feedback loss, repeated delivery and reboots.
Transcript paths sanitize the local workspace, user and PlatformIO
directories. No flashing, NVS mutation or physical measurement was
performed. On the bench, boot both roles with the same v3 OLED build
and compare page order and the `OLED_STATUS`, `V3_LINK_STATUS` and
`V3_PAYLOAD_RESULT` records over several superframes. Actual airtime,
transition latency and drift remain to be measured.

### Iteration 020.1 follow-up — Keep the OLED active after loss of Gateway

2026-11-20. Branch `codex/iteration-020-1-multiclient-oled`, base
`75a99dfb0474680f90eb9d9685e5a079595f8e26`. The operator reported an OLED
freeze while the Gateway was powered off. The v3 runtime repro preserved
peer slots after the initial ACK, then observed zero title changes during
a 30-second simulated outage. It also reproduced stale display gating
after failed Gateway beacon TX and an I²C error that never recovered.
The focused tests exposed a second renderer defect in the unused suffix
of the v3 title. See ERR-036 through ERR-038 and ADR-028.

`MulticlientLink` now expires the Client's TX calendar after the expected
beacon RX completion plus 25 ms. It retains the accepted session identity
and unsent queued bytes. The Client stays in RX and accepts a new valid
beacon. The Gateway keeps possible peer windows protected on control TX
failure, then permits display work in the available tail. `FirmwareRuntime`
checks IRQs between chunks and adds 250 ms to the default automatic OLED
calendar, advertising 6,766 ms. `OledStatusDisplay` rotates offline, marks
each page SEARCH, draws only the NUL-terminated text, and attempts a
reset/redraw after a two-second backoff from a display fault. Recovery
keeps an initialized bus and Vext up. Build and test documentation was
aligned in both languages. Arduino setup/loop remains in the thin
`src/main.cpp` delegate.

Versions stay at firmware 0.2.0-alpha.1, v3 wire, NVS schema 1 and RadioLib
7.8.1. The PHY stays at 915.0 MHz with 22 dBm requested TX power. The
3,000 ms report default, M2 ACK timeout and relative v3 slots are unchanged.
PlatformIO Core 6.1.19, Espressif32 55.3.311, Arduino 3.3.11, ESP-IDF
libraries 5.5.5, Xtensa GCC 14.2.0. The OLED build uses 34,400 bytes of
static RAM and 384,464 bytes of flash. Runtime heap and physical timing
were not measured.

The baseline and full repro ran `pio test -e native_multiclient_oled`
and exited 1 with five failing assertions each
(`logs/test/iteration-020.1-outage-baseline-runtime-oled.log` and
`logs/test/iteration-020.1-outage-repro-runtime-oled.log`). The focused
tests exposed the stale page expectation and the title suffix issue,
with exit 1 in `logs/test/iteration-020.1-outage-focused-runtime-oled.log`,
`logs/test/iteration-020.1-outage-focused2-runtime-oled.log` and
`logs/test/iteration-020.1-outage-focused3-runtime-oled.log`. The separate
`pio test -e native -f test_multiclient_link` exited 0 with 23/23
(`logs/test/iteration-020.1-outage-focused-link.log`).

| Final command | Exit | Result and transcript |
|---|---:|---|
| `pio run -e heltec_wifi_lora_32_V3_multiclient_oled` | 0 | PASS, `logs/build/iteration-020.1-outage-final-multiclient-oled.log` |
| `pio run -e heltec_wifi_lora_32_V3_research` | 0 | PASS, `logs/build/iteration-020.1-outage-final-research.log` |
| `pio run -e heltec_wifi_lora_32_V3` | 0 | PASS, `logs/build/iteration-020.1-outage-final-esp32.log` |
| `pio run -e heltec_wifi_lora_32_V3_oled` | 0 | PASS, `logs/build/iteration-020.1-outage-final-oled.log` |
| `pio test -e native` | 0 | 356/356, `logs/test/iteration-020.1-outage-final-native.log` |
| `pio test -e native_multiclient` | 0 | 3/3, `logs/test/iteration-020.1-outage-final-runtime.log` |
| `pio test -e native_multiclient_oled` | 0 | 15/15, `logs/test/iteration-020.1-outage-final-runtime-oled.log` |
| `<PIO_PYTHON> -m unittest discover -s tools -p test_capture_bench.py -v` | 0 | 13/13, `logs/test/iteration-020.1-outage-final-capture.log` |
| `<PIO_PYTHON> -m unittest discover -s tools -p test_tdma_feasibility.py -v` | 0 | 16/16, `logs/test/iteration-020.1-outage-final-model.log` |
| `<PIO_PYTHON> -m unittest discover -s tools -p test_model_multiclient.py -v` | 0 | 3/3, `logs/test/iteration-020.1-outage-final-capacity-tests.log` |
| `<PIO_PYTHON> -m unittest discover -s tools -p test_check_consistency.py -v` | 0 | 9/9, `logs/test/iteration-020.1-outage-final-consistency-tests.log` |
| `<PIO_PYTHON> tools/check_consistency.py` | 0 | PASS, `logs/test/iteration-020.1-outage-final-consistency.log` |

Gateway ID 1 and Client ID 2 exercised outage and recovery. The full
roster ran with IDs 2 through 9, 64-byte budgets and simulated 3 ms I²C
transfers. Wire and radio tests used host adapters. Transcript paths
replace workspace, user and PlatformIO directories with placeholders.
No boards were flashed, powered down or measured in this iteration.
Next bench check: with both boards already exchanging valid DATA and ACK
and the Client on page 3, turn off the Gateway for 30 seconds. Check that
the Client continues rotating, shows SEARCH and reaches STALE. Restore
Gateway power and confirm that the Client resynchronizes and receives
an ACK without restarting.

### Iteration 021 — Radio timing and one-Gateway, eight-Client research baseline

2026-11-21. Continued `codex/iteration-020-1-multiclient-oled` from
`75a99dfb0474680f90eb9d9685e5a079595f8e26` with the existing local work.
Reviewed the four local papers and updated the research traceability matrix.
The operator reported about 5 m of added reach and intermittent stale
status in the separate SF9/CR 4/6 trial. Raw capture was unavailable.

`Sx1262Hardware` latches DIO1 time with a short cross-core critical
section. `RadioDriver` attaches that time or uses poll-entry time.
`MulticlientLink` uses completion time for receive validation and the
Beacon/Grant anchors, and still uses current time to authorize TX.
`FirmwareRuntime` gives the driver a 64-bit timer value.
`MulticlientLink` also emits per-client samples after final bitmap
completion. `tools/adr_shadow.py` performs offline, session-separated
evaluation with experiment-supplied thresholds and hysteresis.

The default build is `heltec_wifi_lora_32_V3_multiclient`, with an
integrated display. Removed retired target names from the active
PlatformIO and local VS Code configuration and discarded their generated
dependency caches. The two legacy comparison profiles remain. The
main entry point remains a thin delegate. Earlier repository logs and
the separate benchmark workspace retain their original evidence.

The development roster uses Gateway 1 and Clients 2–9 with a 64-byte
budget each. The default period is 6,766 ms, including 250 ms display
margin. Firmware 0.2.0-alpha.1, v3 wire, NVS schema 1, and the active
915.0 MHz / SF7 / BW125 / CR4/5 profile are unchanged. RadioLib 7.8.1,
Espressif32 55.3.311, Arduino 3.3.11, ESP-IDF libraries 5.5.5, and
Xtensa GCC 14.2.0. The v3 image uses 34,536 bytes of static RAM and
385,460 bytes of flash. No new RTOS task, dynamic PHY or packet type.

| Command | Exit | Result and transcript |
|---|---:|---|
| `pio run -e heltec_wifi_lora_32_V3_multiclient` | 0 | PASS, `logs/build/iteration-021-check-heltec_wifi_lora_32_V3_multiclient.log` |
| `pio run -e heltec_wifi_lora_32_V3` | 0 | PASS, `logs/build/iteration-021-check-heltec_wifi_lora_32_V3.log` |
| `pio run -e heltec_wifi_lora_32_V3_research` | 0 | PASS, `logs/build/iteration-021-check-heltec_wifi_lora_32_V3_research.log` |
| `pio test -e native` | 0 | 356/356, `logs/test/iteration-021-check-native.log` |
| `pio test -e native_multiclient` | 0 | 15/15, `logs/test/iteration-021-check-native_multiclient.log` |
| `pio test -e native -f test_multiclient_link` | 0 | 23/23, `logs/test/iteration-021-final-eight-multiclient-link.log` |
| `<PIO_PYTHON> -m unittest discover -s tools -p test_capture_bench.py -v` | 0 | 13/13, `logs/test/iteration-021-check-test_capture_bench.log` |
| `<PIO_PYTHON> -m unittest discover -s tools -p test_tdma_feasibility.py -v` | 0 | 16/16, `logs/test/iteration-021-check-test_tdma_feasibility.log` |
| `<PIO_PYTHON> -m unittest discover -s tools -p test_model_multiclient.py -v` | 0 | 3/3, `logs/test/iteration-021-check-test_model_multiclient.log` |
| `<PIO_PYTHON> -m unittest discover -s tools -p test_adr_shadow.py -v` | 0 | 5/5, `logs/test/iteration-021-delivery-test_adr_shadow.log` |
| `<PIO_PYTHON> -m unittest discover -s tools -p test_check_consistency.py -v` | 0 | 10/10, `logs/test/iteration-021-delivery-test_check_consistency.log` |
| `<PIO_PYTHON> tools/check_consistency.py` | 0 | PASS, `logs/test/iteration-021-delivery-consistency.log` |

The runner invokes PlatformIO as `<PIO_PYTHON> -m platformio` and
substitutes placeholders for local paths in transcripts. In the timing
cases the fake hardware reports a 30 ms delay between capture and
handling. The final focused run includes eight clients each submitting
64 bytes and checks delivery and per-client sample records. The focused
23 cases overlap the full native suite.

Physical test results for this iteration are NOT RUN. The 50 ms guard
remains experimental. RadioLib BUSY and flash/serial dependence on
synchronous SDK calls remain open. Before on-air ADR, measure launch,
re-arm, IRQ service and oscillator drift with the development roster.
Use both directions of the logged evidence when selecting the recovery
and versioned switching procedure.

### Iteration 021 publication review

Earlier workshop and dependency logs retain their original results.
The publication set includes referenced transcripts and Iteration 021
build and test records. Seven local transcript copies had absolute
interpreter or home-directory paths replaced by placeholders. Their
byte-identical originals are retained privately in the ignored workspace
cache. Intermediate transcripts outside the publication set, local
research PDFs, board binaries and benchmark files remain local.

Before publication, fetched GitHub `main` at
`541e2e8b985f7cd67ca4d1f1af323c46aed4333e` and confirmed it is an ancestor
of the candidate history. Rechecked the default firmware with
`pio run -e heltec_wifi_lora_32_V3_multiclient` (exit 0,
`logs/build/iteration-021-publication-heltec_wifi_lora_32_V3_multiclient.log`).
The publication checks reran `python -m unittest discover -s tools -p
test_adr_shadow.py -v` (5/5), `python -m unittest discover -s tools -p
test_check_consistency.py -v` (10/10) and `python tools/check_consistency.py`
(PASS). All exited 0. The transcripts share the
`logs/test/iteration-021-publication-` prefix.

## Iteration 021 follow-up — research and operator documentation, 2026-11-21

GitHub `main` was verified at `58d6b576d83b98b02a99edef1e1303d6adf822de`
via `git ls-remote origin refs/heads/main` (exit 0). The local firmware and
test sources match that tree. Firmware `0.2.0-alpha.1`, protocol v3, NVS
schema 1, the default target and the PHY settings are unchanged.

The two READMEs now carry the same protocol flow and flash/role commands.
The startup pages keep their existing URLs and point to the README. The
bench and logging references cover backup, measurement, capture and recovery.
Architecture, hardware, schedule, test and progress pages identify v3 as
the default and retain the earlier evidence. The research map links the four
references to implementation, tests and open questions. The consistency
tests now check the role examples, upload command and diagram parity.

`<PIO_PYTHON>` denotes the installed PlatformIO interpreter. All successful
commands below exited 0. Transcripts replace machine-specific paths with
placeholders. See ERR-043 for the initial lock and fixture failures.

| Command | Result | Transcript |
|---|---|---|
| `<PIO_PYTHON> -m platformio run -e heltec_wifi_lora_32_V3_multiclient` | PASS, 34,536 B RAM and 385,460 B flash | `logs/build/iteration-021-docs-recheck-heltec_wifi_lora_32_V3_multiclient.log` |
| `<PIO_PYTHON> -m platformio run -e heltec_wifi_lora_32_V3` | PASS | `logs/build/iteration-021-docs-recheck-heltec_wifi_lora_32_V3.log` |
| `<PIO_PYTHON> -m platformio run -e heltec_wifi_lora_32_V3_research` | PASS | `logs/build/iteration-021-docs-recheck-heltec_wifi_lora_32_V3_research.log` |
| `<PIO_PYTHON> -m platformio test -e native` | 356/356 | `logs/test/iteration-021-docs-recheck-native.log` |
| `<PIO_PYTHON> -m platformio test -e native_multiclient` | 15/15 | `logs/test/iteration-021-docs-recheck-native_multiclient.log` |
| `<PIO_PYTHON> -m platformio test -e native -f test_multiclient_link` | 23/23, subset of native | `logs/test/iteration-021-docs-recheck-multiclient-link.log` |
| `<PIO_PYTHON> -m unittest discover -s tools -p test_capture_bench.py -v` | 13/13 | `logs/test/iteration-021-docs-audit-test_capture_bench.log` |
| `<PIO_PYTHON> -m unittest discover -s tools -p test_tdma_feasibility.py -v` | 16/16 | `logs/test/iteration-021-docs-audit-test_tdma_feasibility.log` |
| `<PIO_PYTHON> -m unittest discover -s tools -p test_model_multiclient.py -v` | 3/3 | `logs/test/iteration-021-docs-audit-test_model_multiclient.log` |
| `<PIO_PYTHON> -m unittest discover -s tools -p test_adr_shadow.py -v` | 5/5 | `logs/test/iteration-021-docs-audit-test_adr_shadow.log` |
| `<PIO_PYTHON> -m unittest discover -s tools -p test_check_consistency.py -v` | 12/12 | `logs/test/iteration-021-docs-final-test_check_consistency.log` |
| `<PIO_PYTHON> tools/check_consistency.py` | PASS, zero errors | `logs/test/iteration-021-docs-final-consistency.log` |
| `node .pio/doc-visual/check-diagrams.mjs` | Both README diagrams parsed with Mermaid 11.12.0 | `logs/test/iteration-021-docs-review-mermaid.log` |
| `python .pio/audit_docs_privacy.py --history --new-logs` | No findings for the selected patterns in tracked files, reachable `main` blobs or new verification transcripts | `logs/test/iteration-021-docs-review-privacy.log` |

Resolved PlatformIO Core 6.1.19, Espressif32 55.3.311, Arduino-ESP32 3.3.11,
Xtensa 14.2.0+20260121 and RadioLib 7.8.1. No physical measurements or uploads
were performed. The next physical step is the pair test with Gateway 1 and
Client 2, followed by a progressively larger roster. M5 remains offline
until switching and recovery have a protocol and a measured timing budget.

## Iteration 022 — Adaptive SF walk-test firmware, 2026-11-22

Branch `codex/iteration-022-adaptive-sf` starts at fetched `origin/main`
`2aaf8f5f9e49aa02cbc7583f5e9d2cf40c361d40`. The bench image is
`heltec_wifi_lora_32_V3_adaptive`, firmware label `0.2.0-alpha.1`, wire v4,
NVS schema 1. The default image still uses v3. Role IDs are Gateway 1,
roaming Client 2 and optional stationary Clients 3–5 on network 1.

- `src/app/multiclient_link.cpp` controls radio preparation, active slot
  assignment, per-session SF trials, rollback and receipt-gated stability.
- `src/common/protocol/multiclient_protocol.cpp` serializes Grants and
  Request receipts and budgets the largest retry slots by airtime.
- `src/common/radio/radio_driver.cpp` puts SX1262 into standby before
  forwarding a retune without interrupting TX.
- `src/app/firmware_runtime.cpp` identifies the wire profile and reports
  readiness timing. `src/common/diagnostics/serial_logger.cpp` records
  applied SF and `src/common/diagnostics/oled_status_display.cpp` shows
  the latest acknowledged DATA SF.
- `test/test_adaptive_link/test_main.cpp` exercises those production
  boundaries with a simulated half-duplex link and SDK call recorder.
  `src/main.cpp` remains a setup/loop delegate.

Radio settings are 915.0 MHz provisional, BW125, CR4/5, control SF9,
DATA SF7–SF9 and 22 dBm requested TX power. The model reserves eight
64-byte ceilings. At a 15 s frame with other clients at SF7, two SF9
reservations take 14.157 s and three take 15.634 s, including the tail.
The 80 ms guard and 20 ms retune lead are experimental. No on-board
IRQ, BUSY, retune, range or application-availability measurements were made.

Commands used the installed PlatformIO Python. The log runner replaced
local path prefixes with placeholders. See ERR-044 for the first two
adaptive compile failures.

| Command | Exit | Result and transcript |
|---|---:|---|
| `python -m platformio run -e heltec_wifi_lora_32_V3_adaptive` | 0 | 34,792 B RAM, 388,468 B flash, `logs/build/iteration-022-final-heltec_wifi_lora_32_V3_adaptive.log` |
| `python -m platformio run -e heltec_wifi_lora_32_V3_multiclient` | 0 | Fixed-SF v3 build, `logs/build/iteration-022-final-heltec_wifi_lora_32_V3_multiclient.log` |
| `python -m platformio run -e heltec_wifi_lora_32_V3` | 0 | v1 build, `logs/build/iteration-022-verify-heltec_wifi_lora_32_V3.log` |
| `python -m platformio run -e heltec_wifi_lora_32_V3_research` | 0 | v2 build, `logs/build/iteration-022-verify-heltec_wifi_lora_32_V3_research.log` |
| `python -m platformio test -e native_adaptive` | 0 | 8/8, `logs/test/iteration-022-final-native_adaptive.log` |
| `python -m platformio test -e native_multiclient` | 0 | 15/15, `logs/test/iteration-022-verify-native_multiclient.log` |
| `python -m platformio test -e native` | 0 | 356/356, `logs/test/iteration-022-verify-native.log` |
| `python -m unittest discover -s tools -p test_capture_bench.py -v` | 0 | 13/13, `logs/test/iteration-022-final-test_capture_bench.log` |
| `python -m unittest discover -s tools -p test_tdma_feasibility.py -v` | 0 | 16/16, `logs/test/iteration-022-final-test_tdma_feasibility.log` |
| `python -m unittest discover -s tools -p test_model_multiclient.py -v` | 0 | 3/3, `logs/test/iteration-022-final-test_model_multiclient.log` |
| `python -m unittest discover -s tools -p test_adr_shadow.py -v` | 0 | 5/5, `logs/test/iteration-022-final-test_adr_shadow.log` |
| `python -m unittest discover -s tools -p test_check_consistency.py -v` | 0 | 12/12, `logs/test/iteration-022-final-test_check_consistency.log` |
| `python tools/check_consistency.py` | 0 | PASS, `logs/test/iteration-022-final-consistency.log` |

The v4 tests cover mixed-SF frame validation and reservation, mobility
with three stationary peers, loss of control and reacquisition, retune
error and driver behavior, protected reservations at eight clients,
ACK-receipt gating and the confirmed-SF display. The final v3 binary
omits the three v4-specific strings checked for apply, timing and display.

Resolved Core 6.1.19, Espressif32 55.3.311, Arduino-ESP32 3.3.11,
Xtensa 14.2.0+20260121 and RadioLib 7.8.1. The v4 binary SHA-256 is
`d94cec628398d1ed93234ef02023cff6dca41946cc14d07240522187b4ba0e9a`.
No firmware was uploaded. The next test is a one-minute near-pair run,
followed by a continuous walk with one roaming and three stationary
Clients when five boards are available.

### Iteration 022 documentation review

The two READMEs lead with adaptive operation, two original vector
figures, and one upload and setup flow. Both include the same LaTeX
pseudocode and two airtime equations. Hardware procedure, parsed events,
protocol fields and test methods have dedicated references. Earlier
wire formats and engineering records remain available for comparison.

The Markdown inventory checked 127 files, including 68 archived
snapshots, 19 prior reports, and five engineering records. All active
relative file links and checked Markdown anchors resolve. Two older
snapshot README files still point to a missing snapshot-local run
template. The inventory lists them. The snapshot copies retain their
original bytes.

- `logs/test/iteration-022-docs-inventory.log` lists the inspected files.
  SHA-256 comparisons matched all 79 firmware, configuration and native
  test inputs to the pre-review working tree.
- `logs/test/iteration-022-docs-render-and-model.log` records three
  MathJax renders per language, visual checks of the SVGs at desktop
  and phone widths in Chromium, and 195 matched airtime cases. The
  model returned 14.156640 s for two SF9 reservations and 15.634272 s
  for three.
- The PlatformIO Python ran `python -m unittest discover -s tools -p
  <suite>.py -v` with the capture (13), airtime (16), multiclient model
  (3), ADR (5) and documentation (14) suites. All 51 cases passed.
  `python tools/check_consistency.py` and `git diff --check` exited 0.
  Use the `logs/test/iteration-022-docs-final-*` transcripts.

The previous firmware and native results apply to unchanged firmware
inputs. No new physical tests were performed. See ERR-045 for the first
rendering failures and recovery.

### Iteration 022 publication check

The branch was compared with fetched `origin/main` at
`2aaf8f5f9e49aa02cbc7583f5e9d2cf40c361d40`. Before publication,
`python -m platformio test -e native_adaptive` passed 8/8 (exit 0),
with the result in `logs/test/iteration-022-publication-native_adaptive.log`.
The documentation checker, MathJax preview and 195 airtime comparisons
passed again. The adaptive image remains opt-in for field tests.

## Iteration 023 — README rendering and documentation consolidation, 2026-11-22

The documentation branch starts at `4ab3655dc8ca3b7f9ddc382d8ebeeeadceb6d2c7`.
The READMEs now use a code fence for the two-role algorithm and LaTeX for
the timing equations. The full derivation defines the symbol-time and
payload-symbol terms, active and reserved slots, control overhead, retry
pool and end margin. Configuration values are listed separately.

The live `docs/` tree contains 14 Markdown files, down from 50. Setup,
protocol and results are parallel pages in both languages. The other
files cover records, references and figure attribution. The original
files remain in the pinned Git snapshot. The
`logs/test/iteration-023-docs-inventory.log` records all 50 prior paths
and their Git blob IDs. The active link review passed. Two missing
links remain in frozen Iteration 006 and 007 snapshots.

- The PlatformIO interpreter ran the five tool suites with `python -m
  unittest discover -s tools -p <suite>.py -v`. Capture 13/13, airtime
  16/16, multiclient model 3/3, ADR 5/5 and documentation 15/15 passed.
  `python tools/check_consistency.py` exited 0. See
  `logs/test/iteration-023-final-*`.
- Markdown-it, MathJax and local Chromium rendered the corrected pages.
  Both READMEs produced an indented code block, and both technical pages
  produced five displayed equations. The desk and phone-width README
  previews were inspected.
- All 195 combinations of shipped DATA lengths and SF7–SF9 matched the
  existing airtime model. The two- and three-SF9 reservations reproduced
  14.156640 s and 15.634272 s. See
  `logs/test/iteration-023-render-and-model.log`.
- The firmware source, headers, PlatformIO settings, native test sources
  and version files match the previous main tree. `git diff --check`
  passed. The earlier build results still apply. Hardware was not tested.

### Iteration 023 follow-up — LaTeX algorithm figures, 2026-11-22

- Base: GitHub `main` at `5ec1e7e` after PR #11. Branch:
  `codex/iteration-023-algorithm-figure`. Both READMEs now embed the two
  PNGs under `docs/research/figures/`. The shared `adaptive-algorithm.tex`
  specifies the SF reservation, accepted and retry sets, and Client
  launch window. Both protocol pages define the symbols and give the RX
  window and SNR filter. The figure register records the export commands.
- pdfLaTeX 1.40.26 from TeX Live 2024 and Poppler 26.07.0 generated both
  panels at 288 DPI. Two pages compiled without box warnings, and both
  READMEs showed both images at 376 px and 480 px. MathJax rendered 65
  distinct expressions. `logs/test/iteration-023-figure-render.log` keeps
  the commands, output and checks. The local TeX installation prefix was
  replaced with `<TEX_ROOT>` and trailing whitespace was trimmed.
- Rechecked 91 Markdown files. No broken links or anchors in the active
  docs. Two pre-existing missing links are in frozen snapshots. See
  `logs/test/iteration-023-figure-links.log`. The folder `docs/` still has
  14 Markdown files.
- `pio run -e` for `heltec_wifi_lora_32_V3`, `heltec_wifi_lora_32_V3_research`,
  `heltec_wifi_lora_32_V3_multiclient` and `heltec_wifi_lora_32_V3_adaptive`
  each exited 0. See `logs/build/iteration-023-figure-heltec_wifi_lora_32_V3*.log`.
  Resolved Espressif32 55.3.311, Arduino ESP32 3.3.11, Xtensa toolchain
  14.2.0+20260121 and RadioLib 7.8.1 for the adaptive build.
- `pio test -e native`, `-e native_multiclient` and `-e native_adaptive`
  exited 0 with 356/356, 15/15 and 8/8 cases. See
  `logs/test/iteration-023-figure-native*.log`. The five `python -m unittest
  discover -s tools -p <file> -v` suites passed 13 capture, 16 airtime,
  3 multiclient model, 5 ADR and 16 documentation cases. The consistency
  command exited 0. See `logs/test/iteration-023-figure-final-*.log`.
  Build and test logs replace local workspace and account paths when present.
- Source, firmware version `0.2.0-alpha.1`, protocol 4 for the adaptive
  image, NVS schema 1 and PHY settings match the base. `main.cpp` still
  delegates Arduino setup and loop to `Esp32Firmware`. No board was
  flashed or tested. Walk-test and radio-timing measurements remain open.

## Iteration 024 — Eight-Client field-test candidate, 2026-11-22

- Base `origin/main` at `72db5dc74bf0e9e6374274b3a361f93e48973271`.
  Local branch `codex/iteration-024-eight-client-field-check`. Audited the
  14-page private review and checked its points against the firmware and
  primary research references. The review document stays outside Git.
- `include/research_roster.h` selects the 16 B adaptive test ceiling.
  `firmware_runtime.cpp` reports it in `SCHEDULE_CONFIG`. `multiclient_link`
  records accepted delivery independently of final ACK timing, rejects
  late retry authorization, and reports timing quality and RX time. The
  adaptive tests drive the production state machines, including all eight
  Clients at SF9 and an ACK completion fault after accepted DATA.
- The capture utility supports nine streams. The offline ADR tool ignores
  timing-invalid and application-refused samples. The capacity model and
  the bilingual checker cross-check the table, version mapping, capture
  instructions and LaTeX. The setup and results pages now distinguish bench
  observations, model results and the 70-Client research plan. Prior
  iteration records were retained. See ADR-033 and ERR-048/049.
- First adaptive native attempt exited 1 on the PlatformIO lock. The
  approved reproduction exited 1 with two targeted failures. The final
  `pio test -e native`, `-e native_multiclient`, and `-e native_adaptive`
  each exited 0 with 356/356, 15/15, and 11/11 cases respectively.
  Logs: `logs/test/iteration-024-repro-native_adaptive.log`,
  `logs/test/iteration-024-adr-repro-native_adaptive.log`, and
  `logs/test/iteration-024-final-native*.log`.
- `pio run -e heltec_wifi_lora_32_V3`, `-e heltec_wifi_lora_32_V3_research`,
  `-e heltec_wifi_lora_32_V3_multiclient`, and `-e heltec_wifi_lora_32_V3_adaptive`
  each exited 0. See `logs/build/iteration-024-final-heltec_wifi_lora_32_V3*.log`.
  Adaptive build used Espressif32 55.3.311, Arduino ESP32 3.3.11,
  Xtensa 14.2.0+20260121 and RadioLib 7.8.1. It used 34,864 B RAM and
  388,984 B program flash. Its `firmware.bin` is 400,912 B with SHA-256
  `d7c855663c69edbf3f494e290d935a5248776e60e40a7101b2ded4117116d70d`.
- `python -m unittest discover -s tools -p <file> -v` passed 15 capture,
  16 airtime, 5 capacity, 6 ADR and 17 documentation tests. The
  `python tools/check_consistency.py` command exited 0. See
  `logs/test/iteration-024-final-docs-*.log`. The adaptive capacity model
  checked 12 rows, Markdown link audit inspected 91 files, and MathJax
  rendered 72 expressions. See `logs/test/iteration-024-model-and-doc-audit.log`.
  Runner output replaces workspace and account paths when present.
- `main.cpp` still only delegates setup and loop. Version `0.2.0-alpha.1`,
  wire versions 1–4, NVS schema 1 and the provisional PHY stay the same.
  No physical flash, NVS mutation, RF test or timing measurement was
  performed. Use authorized RF conditions and the 1 → 4 → 8 Client
  sequence in the field guide. The 70-Client rotation is a research model.

## Iteration 025 — DATA visibility, missed receive windows and the high-SF budget, 2026-11-22

Continued on `codex/iteration-024-eight-client-field-check` with the local
Iteration 024 work. Fetched `origin/main` at `72db5dc74bf0e9e6374274b3a361f93e48973271`.
Reviewed the private 14-page critique against the current wire decoder,
SF policy, radio driver, display, field guidance and comparison tools.

- The Gateway tracks which assigned slots it observed ready for reception.
  A missed preparation window can no longer train SF on a local stall.
  Client TX and Gateway RX history feed the display from DATA events.
  CR comes from the configured radio profile. The matched comparison
  runs the same Client code and controls with Gateway DATA grants held at SF7.
  See ADR-034, ERR-050 and the bilingual field guide.
- `pio test -e native_adaptive` first exited 1 with both added regressions
  failing, then passed 13/13 and finally 14/14 including the matched
  comparison. `pio test -e native_multiclient` passed 15/15 and
  `pio test -e native` passed 356/356. Final exits 0, no skips.
  See `logs/test/iteration-025-repro-native_adaptive.log`,
  `logs/test/iteration-025-check-native_adaptive.log` and
  `logs/test/iteration-025-final-native*.log`.
- Ran `pio run -e` for `heltec_wifi_lora_32_V3`, `heltec_wifi_lora_32_V3_research`,
  `heltec_wifi_lora_32_V3_multiclient` and `heltec_wifi_lora_32_V3_adaptive`.
  Rebuilt the adaptive environment separately with
  `PLATFORMIO_BUILD_SRC_FLAGS=-DADAPTIVE_LORA_FIXED_SF_COMPARISON` and
  `PLATFORMIO_BUILD_DIR=.pio/comparison-build`. All five exited 0.
  Logs are `logs/build/iteration-025-final-heltec_wifi_lora_32_V3*.log`
  and `logs/build/iteration-025-comparison-heltec_wifi_lora_32_V3_adaptive.log`.
  Espressif32 55.3.311, Arduino ESP32 3.3.11, Xtensa 14.2.0+20260121,
  RadioLib 7.8.1. Adaptive program storage 389,288 B, static RAM 34,864 B.
  Adaptive firmware.bin SHA-256 `0b2a92defefdc61d1eef8ca00a24da89a5243d8c1c99b8853ad7a2de272d3d1f`;
  matched SF7 `e68635cf9f61af7022c029df0616695c260ac711dc77640d7131e1bdb7df909b`.
- With the installed PlatformIO Python, ran
  `python -m unittest discover -s tools -p NAME.py -v` for
  `test_capture_bench` (15), `test_tdma_feasibility` (16),
  `test_model_multiclient` (6), `test_adr_shadow` (6) and
  `test_check_consistency` (18). All 61 passed without skips.
  `python tools/check_consistency.py` exited 0.
  Logs in `logs/test/iteration-025-final-test_*.log` and
  `logs/test/iteration-025-final-consistency.log`. Runner output
  substitutes workspace, PlatformIO and account path placeholders.
- `python tools/model_multiclient.py --adaptive` computes the full retry
  budget with LDRO for the host-only SF10–SF12 study. With 8 × 16 B and
  remaining Clients at SF7 the counts that fit are 2, 1 and 0 respectively.
  Seven SF9 plus one SF10 exceed the frame by 152,992 µs. The firmware
  still rejects SF above 9. The 2 s TX deadline also precedes the end of
  a 48 B SF12 packet. No changes to the wire format, NVS schema or operating PHY.
- Consolidated the current package manifest into the log index and removed
  an obsolete, ignored dependency cache only after matching all 371 files
  (13,029,370 B) to the active cache by SHA-256. Prior records remain in place.
  Link and anchor scan covered 90 Markdown files. Two broken links in frozen
  review snapshots predate this work. The active documents passed.
- No board was flashed. Physical timing, display legibility, RF coverage,
  power and delivery intervals remain unmeasured in this iteration. Use the
  1, 4 and 8 Client procedure before attempting a field comparison. Keep
  application authentication, watchdog recovery and outage buffering open
  for a separate unattended pilot.

## Iteration 026 — SF10 DATA with SF9 control, 2026-11-22

Branch `codex/iteration-024-eight-client-field-check`, based on
`72db5dc74bf0e9e6374274b3a361f93e48973271`. Publication includes the
verified Iterations 024 and 025. Re-audited PHY, schedule, recovery, driver,
display, field directions and the model against the eight-Client roster.

- `radio_config.h` extends the DATA SF ceiling to 10. The shared
  multiclient protocol gates SF10 under wire version 5 and checks the
  assumptions of the airtime equation and the longest-packet TX deadline
  at compile time. Different wire versions reject each other's frames.
- `MulticlientLink` keeps a separate SF9 control profile. Higher-SF grants
  must fit the full-roster reservation. The SF10-to-SF9 trial uses a
  provisional −8.5 dB filtered SNR threshold and keeps the higher
  reservation until confirmed. OLED continues to report DATA TX/RX and
  ACK history. PlatformIO now defaults to the adaptive environment.
- The 15 s period, 80 ms guard, 300 ms reserve, CR4/5, BW125, provisional
  915 MHz and NVS schema 1 are unchanged. For an eight-Client, 16 B
  ceiling schedule, two SF10 plus six SF7 reserve 13.693792 s. A third
  SF10 exceeds 15 s by 0.605600 s. One SF10 plus seven SF9 exceeds
  15 s by 0.152992 s. A 96 B DATA packet at SF10 takes 0.985088 s.
- Native commands `pio test -e native_adaptive`, `-e native_multiclient`
  and `-e native` exited 0 (17/17, 15/15, 356/356). The final adaptive
  pass adds the SF10 display and radio adapter checks. See
  `logs/test/iteration-026-display-retune-native_adaptive.log` and
  `logs/test/iteration-026-final-native*.log`. Synthetic loss cases
  cover SF10 retry, a control outage and reacquisition on SF9, and a
  blocked third SF10 that becomes admissible after a peer downshifts.
  See ERR-051 for three earlier failing runs.
- The five existing Python discovery suites ran 61 cases without skips
  (15 capture, 16 airtime, 6 multiclient model, 6 offline ADR and 18
  documentation). `python tools/check_consistency.py` exited 0.
  Logs in `logs/test/iteration-026-final-test_*.log` and
  `logs/test/iteration-026-final-consistency.log`.
- `python tools/model_multiclient.py --adaptive` and `esptool image-info`
  exited 0 for the capacity sweep and both adaptive-family images.
  Esptool 5.3.0 identified ESP32-S3 and validated both image checksums
  and embedded hashes. Adaptive image SHA-256
  `92c731d8a4cdbc6ad97581bb618bde08672624b5805197741c363d4ae1ab3aa0`.
  The separate matched Gateway build contains the fixed-SF policy.
  A link and anchor scan inspected 90 Markdown files, with no broken
  current links and two pre-existing broken links in frozen snapshots.
  Results are in `logs/test/iteration-026-model-and-publication-audit.log`.
- `pio run -e` passed all four targets with exit 0:
  `heltec_wifi_lora_32_V3_adaptive`, `heltec_wifi_lora_32_V3_multiclient`,
  `heltec_wifi_lora_32_V3_research`, and `heltec_wifi_lora_32_V3`.
  The separate adaptive build with
  `PLATFORMIO_BUILD_SRC_FLAGS=-DADAPTIVE_LORA_FIXED_SF_COMPARISON` and
  `PLATFORMIO_BUILD_DIR=.pio/comparison-build` also exited 0.
  See `logs/build/iteration-026-final-heltec_wifi_lora_32_V3*.log` and
  `logs/build/iteration-026-comparison-heltec_wifi_lora_32_V3_adaptive.log`.
  Espressif32 55.3.311, Arduino ESP32 3.3.11, Xtensa 14.2.0+20260121,
  RadioLib 7.8.1. Adaptive image uses 389,288 B program storage and
  34,864 B static RAM.
- Moved 96 untracked runner receipts or preliminary outputs to ignored
  local storage, verified matching hashes and kept the tracked evidence
  in place. Reviewed release files and scanned the selected additions
  and logs for workstation paths, private URLs, credentials and identity
  markers. Build and test logs use the established path placeholders.
- No physical flash, provision, RF run or display test took place. Use
  the coordinated upgrade and staged field procedure in the bilingual
  runbook. This is a supervised test build. The RF profile still requires
  an authorized setup. Physical timing and production duty, security
  and device recovery remain open.

## Iteration 027 — Recovery after intermittent walk-test loss, 2026-11-22

Branch `codex/iteration-027-adr-reacquisition` from
`bbb7fb2a9f023a901826592fcb59b86613cdeeaa`. The owner observed SF changes
and stalls around 125–150 m. The cause of the physical stall was not
measured. Reproduced five distinct old-code failures using the shipped
state machines, plus one recovery case that exposed an incomplete first
patch. See ERR-053 and the `iteration-027-*repro-native_adaptive.log`
files under `logs/test/`.

- `multiclient_link.cpp` and its header retain a same-session recovery SF
  and the last usable delivery identity after freeing the old reservation.
  Admission rechecks full roster airtime on return. The review uses two
  degraded results in three eligible reports and bounds a lower trial
  without an ACK receipt. PHY, frame layout, protocol 5, NVS schema 1,
  the 15 s period, retry windows and radio guard values are unchanged.
- `display_snapshot.h` and `oled_status_display.cpp` mark local request
  failure, Grant timeout and no DATA TX. `test_adaptive_link/test_main.cpp`
  covers prolonged SF9 loss, returning SF10 with and without spare
  capacity, loss during a downshift, a receipt after idle expiry,
  alternating first-attempt loss, missing ACKs and local launch failures.
- `pio test -e native`, `-e native_multiclient` and `-e native_adaptive`
  exited 0 with 356/356, 15/15 and 24/24 cases (395/395). See
  `logs/test/iteration-027-verified-native*.log`. The five Python
  discovery suites exited 0 with 61/61 cases (15 capture, 16 airtime,
  6 multiclient model, 6 offline ADR and 18 documentation).
  `python tools/check_consistency.py` exited 0. See
  `logs/test/iteration-027-final-test_*.log` and
  `logs/test/iteration-027-final-consistency.log`.
- `pio run -e` for `heltec_wifi_lora_32_V3_adaptive`,
  `heltec_wifi_lora_32_V3_multiclient`, `heltec_wifi_lora_32_V3_research`
  and `heltec_wifi_lora_32_V3` exited 0. The same adaptive environment
  with `PLATFORMIO_BUILD_SRC_FLAGS=-DADAPTIVE_LORA_FIXED_SF_COMPARISON` and
  `PLATFORMIO_BUILD_DIR=.pio/comparison-build` also exited 0. See
  `logs/build/iteration-027-verified-heltec_wifi_lora_32_V3*.log` and
  `logs/build/iteration-027-comparison-heltec_wifi_lora_32_V3_adaptive.log`.
  Espressif32 55.3.311, Arduino ESP32 3.3.11, Xtensa 14.2.0+20260121 and
  RadioLib 7.8.1. The adaptive build uses 389,696 B program storage,
  34,864 B static RAM and produces a 401,616 B image.
- `esptool image-info` exited 0 and validated both ESP32-S3 images. The
  adaptive image SHA-256 is
  `b096045427fd9072de6ba1addc05b243fde9f8101ec2e9a0f9b22d5151644b2c`.
  See `logs/test/iteration-027-firmware-images.log`. Build/test outputs
  use the established placeholders for workspace and toolchain paths.
- The local candidate is ready for the same-route retest, starting with
  one Gateway and one Client. No new flash, configuration write, RF
  measurement or range claim was made. SF9 coverage is still required
  for Beacon, Request, Grant and ACK. No logs from the physical walk
  were available for correlation.

## Iteration 028 — Walk recovery integration and documentation, 2026-11-22

- Prepared the Iteration 027 integration on
  `codex/iteration-027-adr-reacquisition` from
  `bbb7fb2a9f023a901826592fcb59b86613cdeeaa`. Firmware matches the verified
  Iteration 027 patch. Both READMEs, protocol guides, the research map and
  the run record now describe the loss window, same-session recovery,
  reservation check, rollback and screen messages.
- `docs/research/figures/adaptive-algorithm.tex` generates three figures
  for Gateway scheduling, Client delivery and Gateway SF review.
  pdfLaTeX and Poppler rendered all three at 288 dpi without layout
  warnings. MathJax rendered 92 distinct expressions. The link and
  anchor scan found zero active breaks in 90 Markdown files, with two
  pre-existing breaks in preserved archives. See
  `logs/test/iteration-028-figures-and-links.log` and ERR-054.
- `pio run -e heltec_wifi_lora_32_V3_adaptive`,
  `-e heltec_wifi_lora_32_V3_multiclient`, `-e heltec_wifi_lora_32_V3_research`
  and `-e heltec_wifi_lora_32_V3` all exited 0. See
  `logs/build/iteration-028-merge-heltec_wifi_lora_32_V3*.log`.
  The separate matched SF7 build also exited 0 using the Iteration 027
  comparison flags. See `logs/build/iteration-028-comparison-heltec_wifi_lora_32_V3_adaptive.log`.
  The rebuilt adaptive image has the same SHA-256 as Iteration 027.
  `pio test -e native`, `-e native_multiclient`, and `-e native_adaptive`
  exited 0 with 356/356, 15/15 and 24/24 cases respectively.
  See `logs/test/iteration-028-merge-native*.log`.
- The five Python discovery suites ran 15 capture, 16 airtime,
  6 multiclient, 6 offline ADR and 19 documentation tests. All 62 cases
  passed. `python tools/check_consistency.py` exited 0.
  See `logs/test/iteration-028-merge-test_*.log` and
  `logs/test/iteration-028-merge-consistency.log`.
- The local radio and display checks remain host simulations. No board
  was flashed or taken on a new walk. Earlier records and results remain
  in their original entries.

## Iteration 029 — 32-byte synthetic field load, 2026-11-23

- Branch `codex/iteration-029-32-byte-test-load`, based on fetched main
  `43eab859432d28132b2a946dd62e08a7e98d7d45`. Firmware
  `0.2.0-alpha.1`, adaptive wire version 5 and NVS schema 1.
- `FirmwareRuntime` generates ASCII with the Client ID and a sample
  counter that advances on enqueue. Each retry sends the same frame.
  `research_roster.h` reserves 32 B per Client. The 15 s period,
  SF7–SF10 DATA, SF9 control, BW125 and CR4/5 still apply. The
  earlier fixed-SF image retains its 8-byte sample and 64 B ceiling.
- The tests exercise the production runtime and the scheduler over
  radio fakes. The capacity model now evaluates the 32 B field load by
  default in its SF sweep. The READMEs, setup guides, protocol guides,
  progress snapshots, decision records and capture template explain
  how to verify the load and interpret the capacity figures.
- The model gives 94.048 ms beyond the end reserve for five SF9 and
  three SF7 Clients, and 77.408 ms for two SF10 and six SF7 Clients.
  A 70-Client rotation is still a research target. The 32 B profile
  has no physical timing, delivery, or range measurements.
- The focused regression first hit an installed package lock, then
  a legacy MinGW language incompatibility. The compatible run exited
  0 with 25 cases. The bilingual status wording check also passed after
  correction. See ERR-055 and ERR-056.
- The adaptive image resolves PlatformIO Core 6.1.19, Espressif32 55.3.311,
  Arduino ESP32 3.3.11, ESP-IDF libraries 5.5.5+sha.b774170ff46,
  Xtensa 14.2.0+20260121 and RadioLib 7.8.1. Native MinGW GCC is 6.3.0.
  The adaptive build uses 34,864 B static RAM and 389,728 B flash.
  The 401,648 B image has SHA-256
  `3cc0d1ea7e465f58271d975d00fb770f5dda749f429cc68b31bd1f2dfabd5e4a`.
- `pio run -e heltec_wifi_lora_32_V3`,
  `pio run -e heltec_wifi_lora_32_V3_research`,
  `pio run -e heltec_wifi_lora_32_V3_multiclient`, and
  `pio run -e heltec_wifi_lora_32_V3_adaptive` each exited 0.
  The adaptive build with
  `PLATFORMIO_BUILD_SRC_FLAGS=-DADAPTIVE_LORA_FIXED_SF_COMPARISON`
  and `PLATFORMIO_BUILD_DIR=.pio/comparison-build` also exited 0.
  See `logs/build/iteration-029-heltec_wifi_lora_32_V3*.log`
  and `logs/build/iteration-029-matched-sf7.log`.
- `pio test -e native`, `pio test -e native_multiclient` and
  `pio test -e native_adaptive` each exited 0, with 356/356, 15/15 and
  26/26 cases. See `logs/test/iteration-029-native*.log`. The adaptive
  suite checks the 64 B encoded DATA frame, two sample sequence values,
  byte-for-byte retry identity, eight-way mixed-SF delivery and airtime
  protection when a third Client requests higher SF.
- Ran `python -m unittest discover -s tools -p <file> -v` with
  `test_capture_bench.py` (15), `test_tdma_feasibility.py` (16),
  `test_adr_shadow.py` (6), `test_model_multiclient.py` (6) and
  `test_check_consistency.py` (19). The first documentation run exited 1
  on two stale fixtures. The rerun and all other suites exited 0, for
  62 passing cases. `python tools/check_consistency.py` exited 0.
  See `logs/test/iteration-029-test_*.log` and
  `logs/test/iteration-029-consistency-final.log`.
- Logs use workspace and toolchain path placeholders where applicable.
  The first field check is a close-range pair with the same image on
  both boards. Verify Gateway `bench_payload_ceiling_bytes=32` and
  match `bytes=32` in `APP_PAYLOAD` to the Client's accepted result.

## Iteration 030 — Loss-cause-aware Gateway ADR, 2026-11-23

- Based on the verified 32 B revision `efe5e1f58b8ee1f27bf1eada8b6b48be1e4a5894`
  on `codex/iteration-030-loss-cause-adr`. Iterations 028 and 029
  already cover walk-recovery integration and the 32 B load. Wire v5,
  NVS schema 1, firmware `0.2.0-alpha.1`, and the airtime gate are unchanged.
- `adr_policy.cpp` owns Legacy and the two opt-in margin rules.
  `multiclient_link.cpp` supplies validated Request and DATA observations
  and logs decisions. `adr_sim.py` compiles the same policy for a
  single-Client model. See ADR-038 for the parameter and calibration choices.
- `python tools/adr_sim.py --seed 42` exited 0 with 30 modeled cases.
  The margin rules spent less time above the reference SF in the interference case
  but reacted more slowly to a 9 dB blockage. No physical test was run.
- `pio test -e native`, `-e native_multiclient` and `-e native_adaptive`
  exited 0 with 356, 15 and 33 passing cases under `-Wall -Wextra -Werror`.
  `python -m unittest discover -s tools -p test_<suite>.py -v` passed
  capture (15), airtime (16), ADR parser (7), multiclient model (6),
  documentation (19) and ADR simulator (1). `python tools/check_consistency.py`
  exited 0. A temporary native trace of the shared 26 Legacy cases
  matched all 3,975 transmitted frames, recording SF, length and the
  bytes passed to the radio. Trace SHA-256
  `52209a6773fcca9bd7345c6dcd5f70f26b54aa66c500f756ec3d4ca468bdbc0f`.
- Toolchain used PlatformIO 6.1.19, Espressif32 55.3.311, Arduino ESP32
  3.3.11, Xtensa 14.2.0+20260121, RadioLib 7.8.1 and host MinGW GCC 6.3.0.
- `pio run -e` exited 0 for `heltec_wifi_lora_32_V3`,
  `heltec_wifi_lora_32_V3_research`, `heltec_wifi_lora_32_V3_multiclient`
  and `heltec_wifi_lora_32_V3_adaptive`. The adaptive command also exited 0
  with `PLATFORMIO_BUILD_SRC_FLAGS=-DADAPTIVE_LORA_ADR_RULE=1` and `=2`
  in a separate build directory. Each adaptive image used 35,184 B static
  RAM and 392,296 B program storage.
- The runner used the installed `python -m platformio` for the `pio`
  commands. Full current outputs, with workstation paths replaced by
  placeholders, are in `logs/build/iteration-030-verification.log` and
  `logs/test/iteration-030-verification.log`. Physical follow-up is
  calibration of SNR offsets and a matched Legacy/EWMA/Kalman walk with
  serial drop counts and retune timing.

## Iteration 031 — ADR loss gate, expiry and tuning audit, 2026-11-23

- Branch `codex/iteration-031-adr-hotfix` started at canonical
  `c8a81e15e641cea92242480bde50c3cf3534aec0` and merged verified
  Iteration 030 from `3560c804d3e6ec08abb715b98661703c01744a0a`.
- `adr_policy.cpp` qualifies complete loss before updating SF evidence
  and rolls back unconfirmed lower-SF trials by frame ID. `adr_policy.h`
  checks parameter reachability and hysteresis. `multiclient_link.cpp`
  applies the deadline before each Beacon and logs expiry.
  `adr_sim_driver.cpp` shares the decision rule with an independent
  decode model. See ADR-039 and ERR-058 through ERR-060.
- `pio run -e heltec_wifi_lora_32_V3`, `-e heltec_wifi_lora_32_V3_research`,
  `-e heltec_wifi_lora_32_V3_multiclient` and `-e heltec_wifi_lora_32_V3_adaptive`
  exited 0. The adaptive command also exited 0 with
  `PLATFORMIO_BUILD_SRC_FLAGS=-DADAPTIVE_LORA_ADR_RULE=1` and `=2` using
  `PLATFORMIO_BUILD_DIR=.pio/comparison-build`.
- `pio test -e native`, `-e native_multiclient` and `-e native_adaptive`
  exited 0 with 356, 15 and 36 passing cases. The adaptive cases include
  strong Request followed by Grant loss in every rule, qualifying loss
  in the native policy, recovery, probe expiry despite capped counters,
  and parameter checks. `python -m unittest discover -s tools -p test_<suite>.py -v`
  exited 0 for `capture_bench` (15), `tdma_feasibility` (16),
  `adr_shadow` (7), `model_multiclient` (6), `check_consistency` (19)
  and `adr_sim` (2). `python tools/check_consistency.py` exited 0.
- MathJax rendered 114 distinct expressions. pdfLaTeX and Poppler
  rendered all three algorithm pages without layout warnings. Link
  inspection covered 90 Markdown files with zero broken local links
  or anchors in the active manuals. Two prior broken links remain in
  frozen snapshots for Iterations 006 and 007.
- `python tools/adr_sim.py --seed 42` exited 0 with 30 modeled cases.
  The paired blockage runs started at SF7, idealizing control and
  scheduling. At 10% independent interference and 9 dB blockage, mean
  modeled response was 71.7 s for Legacy and 106.5 s for either margin
  rule. The default remains Legacy. Update thresholds only after
  collecting paired Request and DATA SNR and delivery outcomes.
  Running the same command with `--policy-snr-shift-db -2.5` and `2.5`
  also exited 0. The lower threshold produced 25 EWMA and 22 Kalman
  trials that stayed below the reference SF throughout the blockage.
- Build tools were PlatformIO 6.1.19, Espressif32 55.3.311, Arduino
  ESP32 3.3.11, Xtensa 14.2.0+20260121 and RadioLib 7.8.1.
  The runner used PlatformIO's Python for the commands above. The logs
  preserve command output with workstation paths replaced by placeholders
  and trailing whitespace trimmed. See `logs/build/iteration-031-verification.log`
  and `logs/test/iteration-031-verification.log`.
- Firmware `0.2.0-alpha.1`, wire v5, NVS schema 1, SF9 control, SF7–SF10
  DATA, CR4/5, 32 B sample, 15 s period and full-roster admission continue.
  `main.cpp` retains its setup/loop delegation. Actual SKU, flash/NVS,
  RF turnaround and link performance are not measured in this iteration.
  Run the close-range pair with both node logs, then compare one moving
  and seven stationary Clients on the authorized RF setup.

## Iteration 032 — Recover DATA SF with intermittent control, 2026-11-24

- Branch `codex/iteration-032-bounded-sf-recovery` from fetched main
  `2cd9af0a8a36c16a69cb59177e130e5fa0f22500`. The operator reported a
  two-Client SF8 stall and apparent SF7 fallback. The host reproduced
  two plausible software paths (ERR-061). The field cause is unconfirmed.
- `adr_policy.cpp` and its header add a receipt-limited SF search and an
  idle recovery candidate. `multiclient_link.cpp` supplies same-session
  history to the policy. Grant admission, the Client state machine and
  `main.cpp` were inspected and retain their scheduling responsibilities.
  No change to wire v5, NVS schema 1, firmware `0.2.0-alpha.1`, fixed SF9
  control, SF7–SF10 DATA, CR4/5, the 32 B load or the 15 s period.
- `pio run -e heltec_wifi_lora_32_V3`, `-e heltec_wifi_lora_32_V3_research`,
  `-e heltec_wifi_lora_32_V3_multiclient` and `-e heltec_wifi_lora_32_V3_adaptive`
  each exited 0. The default adaptive build uses 35,216 B static RAM
  and 392,956 B program storage. Tools include PlatformIO Core 6.1.19,
  Espressif32 55.3.311, Arduino ESP32 3.3.11, Xtensa 14.2.0+20260121
  and RadioLib 7.8.1.
  The adaptive build also exited 0 with `PLATFORMIO_BUILD_SRC_FLAGS` set to
  `-DADAPTIVE_LORA_ADR_RULE=1` or `=2` and
  `PLATFORMIO_BUILD_DIR=.pio/comparison-build`.
- `pio test -e native`, `-e native_multiclient` and `-e native_adaptive`
  exited 0 with 356, 15 and 40 passing cases. Covered recovery with two
  Clients, a lost ACK followed by a control outage, an ambiguous Grant
  loss, the recovery deadline, cooldown and budget rejection with eight
  active Clients. The adaptive suite rerun also checked that the default
  rule attempted SF8, SF9 and SF10 within two, five and six frame intervals
  after the first faded frame in the two-Client fixture.
  `python -m unittest discover -s tools -p test_<suite>.py -v`
  passed capture (15), airtime (16), ADR parser (7), multiclient model (6),
  documentation (19) and ADR simulator (2). `python tools/check_consistency.py`
  exited 0. No skipped cases were reported.
- `python tools/adr_sim.py --seed 42` and both `--policy-snr-shift-db`
  runs at −2.5 and +2.5 dB exited 0 with 30 cases each. At −2.5 dB in
  the selected 9 dB blockage case, all 128 trials per rule attained the
  same channel reference. EWMA and Kalman averaged 282.3 s and 274.7 s.
  These are ideal-control model results. For 32 B and eight Clients,
  changing control from SF9 to SF10 adds 3,721,216 µs to scheduled time.
  The counterfactual used the existing `mixed_sf_budget` with the chosen
  control PHY; its output includes 70-Client group rotation estimates.
- README, the two manuals, ADR-040, the research-to-code map and the
  updated ADR LaTeX source and PNG describe the same policy. MathJax
  rendered 117 expressions. pdfLaTeX rendered three pages without layout
  warnings. Of 90 Markdown files inspected, the only two broken local links
  were in the frozen Iteration 006 and 007 snapshots.
- Command output is in `logs/build/iteration-032-verification.log` and
  `logs/test/iteration-032-verification.log`. The collector replaced local
  paths with placeholders and trimmed trailing whitespace.
  Physical RF, NVS persistence and retune latency were not measured in
  this iteration. Repeat the route with one moving Client and one fixed
  Client before expanding to eight and compare ACK receipts and peer delivery.

## Iteration 033 — Per-Client receive evidence, 2026-11-24

- Branch `codex/iteration-033-per-client-adr-evidence` from fetched main
  `fc2fbcd0ca03a0ee6834366b79b9c2cab0adf70d`. The operator reported SF7
  stalling in a multi-Client field run. Host fault injection reproduced
  timing exclusion and intermittent-loss paths. See ERR-063 and ERR-064.
- `multiclient_link.cpp` and its header preserve a usable primary miss
  per Client and invalidate only a primary slot affected by a local RX
  failure. Aggregate timing status remains available for capture analysis.
  `adr_policy.cpp` and its header use a bounded rolling history and share
  the existing window length and miss threshold. No new SF or timing
  parameters were added. The history excludes absent and invalid primary
  observations. Trial confirmation still requires a matching ACK receipt.
- `test/test_adaptive_link/test_main.cpp` covers a miss–success–miss trace,
  an RX fault isolated to one Client, and a final bitmap completion
  fault with two and eight Clients. The first run of the three new
  cases against the previous implementation exited 1. A follow-up run
  found a display test that needed to sample the faster SF transition.
  `pio test -e native`, `-e native_multiclient` and `-e native_adaptive`
  exited 0 with 356, 15 and 43 cases. The final adaptive rerun included
  the expanded eight-Client fixture. No native cases were skipped.
- `pio run -e heltec_wifi_lora_32_V3`, `-e heltec_wifi_lora_32_V3_research`,
  `-e heltec_wifi_lora_32_V3_multiclient` and `-e heltec_wifi_lora_32_V3_adaptive`
  exited 0. The adaptive build uses 35,216 B static RAM and 393,404 B
  program storage. Tools were PlatformIO Core 6.1.19, Espressif32
  55.3.311, Arduino ESP32 3.3.11, Xtensa 14.2.0+20260121 and RadioLib 7.8.1.
- `python -m unittest discover -s tools -p test_<suite>.py -v` covered
  capture (15), airtime (16), ADR parser (7), multiclient model (6),
  documentation (19) and ADR simulator (2). The documentation suite
  and `python tools/check_consistency.py` were rerun after ERR-065.
  `python tools/adr_sim.py --seed 42` and the two policy-threshold
  shifts of −2.5 and +2.5 dB each exited 0 with 30 analytical cases.
  These ideal-control model results are separate from native timing tests.
- Shared control SF9, DATA SF7–SF10, protocol 5, NVS schema 1, firmware
  `0.2.0-alpha.1`, CR4/5, the 32 B payload and 15 s period continue.
  `main.cpp` still delegates Arduino setup and loop to the runtime.
  Reviewed the full change, synchronized the active manuals in both
  languages and rendered the Gateway scheduling and SF decision figures
  from the symbolic LaTeX source. Earlier records remain intact.
- Command output with workstation paths replaced and trailing whitespace
  trimmed is in `logs/build/iteration-033-verification.log` and
  `logs/test/iteration-033-verification.log`. RF, NVS persistence and
  retune timing remain unmeasured for this revision. Repeat the field
  route with one moving Client and one fixed Client, matching both logs.

## Iteration 034 — Bounded SF reservations and timely confirmation, 2026-11-24

- Branch `codex/iteration-034-bounded-sf-reservations` from fetched main
  `d97b6d75f7fe667ed658eb2d081b16701b7b9ec0`. Reproduced two adaptive
  failures, including reservation starvation on the eight-Client,
  32 B roster and rollback despite a valid receipt. See ERR-066–068.
- `adr_policy.cpp` and its header give all SF increases a temporary
  reservation and validate candidate receipts from the active trial.
  `multiclient_link.cpp` and its header apply that receipt during Request
  processing. `adr_sim_driver.cpp` uses the same receipt handling in the
  ideal-control model. Existing SNR thresholds, frame counts and
  retry budgets still apply. RSSI is logged without a fixed SF trigger.
  See ADR-042 and parameter revision 5.
- `pio test -e native`, `-e native_multiclient` and `-e native_adaptive`
  exited 0 with 356, 15 and 46 passing cases, with no skipped cases.
  Tests cover two failed reservations with a recoverable third node,
  confirmation beyond the deadline despite a last-ACK timing fault,
  mismatched and pre-trial receipts, low RSSI with good delivery, and
  protected peer deliveries. The eight-Client mixed-SF baseline
  delivered four packets per SF9 Client in seven frames, with the
  SF7 peers delivering in all seven.
- `pio run -e heltec_wifi_lora_32_V3`, `-e heltec_wifi_lora_32_V3_research`,
  `-e heltec_wifi_lora_32_V3_multiclient` and `-e heltec_wifi_lora_32_V3_adaptive`
  exited 0. The adaptive image uses 35,216 B static RAM and 393,540 B
  program storage. Resolved versions were PlatformIO Core 6.1.19,
  Espressif32 55.3.311, Arduino ESP32 3.3.11, Xtensa 14.2.0+20260121,
  and RadioLib 7.8.1.
- `python -m unittest discover -s tools -p test_<suite>.py -v` passed
  capture (15), airtime (16), ADR parser (7), multiclient model (6),
  documentation (19) and ADR simulator (2). `python tools/check_consistency.py`
  exited 0. All three `python tools/adr_sim.py --seed 42` runs (nominal
  and policy threshold shifts of −2.5 and +2.5 dB) exited 0 with 30
  model cases per run. The model retains independent channel thresholds.
- Synchronized the active English and Chinese manuals, field diagnostics,
  research summary and change log. The updated ADR pseudocode was rendered
  from LaTeX and MathJax checked 118 distinct expressions. No broken active
  link was found among 90 Markdown files. Two existing links in frozen
  snapshots were left as recorded.
- Wire v5, NVS schema 1, SF9 control, SF7–SF10 DATA, CR4/5,
  application payload length, frame period, and the thin `main.cpp`
  entry retain their existing contracts. Raw build and test output,
  with workstation paths replaced and trailing whitespace trimmed, is in
  `logs/build/iteration-034-verification.log` and
  `logs/test/iteration-034-verification.log`. Real RF, persistence and
  retune timing were not measured. Confirm the flashed commit and
  policy revision before the next run and capture both roles.

## Iteration 035 — Group rotation and release assessment, 2026-11-24 to 2026-11-25

- Started `codex/release-candidate-scalable-secure` from
  `89b7de3289f657b3d1125d3060cf4f1ae0ed29d2`. The firmware remains
  `0.2.0-alpha.1`. Wire v5 stays the default and wire v6 adds an opt-in
  rotating schedule. The v1, v2 and v3 comparison profiles remain
  available. NVS schema 1, 915 MHz PHY, DATA SF7–SF10, SF9 control,
  CR4/5, 22 dBm TX request and the example sample settings are unchanged.
- `multiclient_protocol` selects the largest feasible contiguous group.
  `MulticlientLink` retains state per registered Client and advances ADR
  timers and retry priority on local service opportunities.
  `FirmwareRuntime` validates registration before radio startup and
  reports the new profile. A Client retains pending bytes outside its
  group and the display reports `GROUP WAIT` while Beacons arrive.
  `main.cpp` remains a 15-line setup/loop delegate.
- `pio run -e` for `heltec_wifi_lora_32_V3`, the `_research`,
  `_multiclient`, `_adaptive`, and `_rotating` variants returned 0.
  The rotating image used 43,928 B static RAM and 394,668 B flash.
  Runtime stack/heap were not measured. Rotating `firmware.bin` SHA-256:
  `a53a253c8543a00b5c11e35f506249bd9656f85301e854a995420d1b7846b5af`.
  PlatformIO 6.1.19 resolved Espressif32 55.3.311, Arduino ESP32 3.3.11,
  SDK libs 5.5.5+sha.b774170ff46, Xtensa 14.2.0+20260121, esptool 5.3.0,
  and RadioLib 7.8.1. See `logs/build/iteration-035-build.log`.
- `pio test -e native`, `native_multiclient`, `native_adaptive`, and
  `native_rotating -v` returned 0 for 356, 15, 46 and 8 cases respectively.
  The rotating suite checks all requested logical population sizes,
  registry wrap and budget cuts, malformed and v5 schedule rejection,
  Client 129 waiting, loss of Beacon or ACK, and per-ID ADR isolation.
  The focused rotating retest returned 0 after changing retry priority.
  See `logs/test/iteration-035-native.log` and
  `logs/test/iteration-035-native-rotate-final.log`.
- Python unittest discovery under `tools` ran `test_capture_bench.py` (15),
  `test_tdma_feasibility.py` (16), `test_adr_shadow.py` (7),
  `test_model_multiclient.py` (6), `test_check_consistency.py` (20)
  and `test_adr_sim.py` (2). The verified run returned 0 for all suites
  and for `python tools/check_consistency.py`. Local paths were replaced
  and trailing whitespace trimmed in saved outputs. See
  `logs/test/iteration-035-python-final.log`.
- `python tools/adr_sim.py --seed 42` returned 0. Added a paired fixed-SF7
  reference and first-attempt delivery and attempt counts. Results in
  `logs/test/iteration-035-model-fixed.log` use 128 trials of 480 frames for
  each single-Client policy/scenario/rate cell. They assume ideal control
  and do not evaluate correlated loss under a rotating schedule.
- Reviewed the private technical critique against the code. It raised
  rotation, authentication, replay, control airtime and measured
  baselines. The rotating plan includes all four feedback windows.
  The model budgets Gateway signatures or pairwise tags and uplink tags.
  The installed ESP32-S3 SDK includes Mbed TLS CCM and ECDSA symbols.
  There is no implemented secure wire, key workflow or authenticated
  reboot recovery in this iteration. No physical measurements or
  provisioning writes were performed.
- Rewrote the bilingual README and setup guidance, added original SVGs,
  fixed GitHub equation syntax and documented Kalman and the generic
  payload boundary. Added the full GPLv3 text for project-authored code.
  Verify contributor rights and linked SDK redistribution obligations
  before distributing firmware binaries.

## Iteration 036 — Secure wire v7 and production hardening, 2026-11-25

- Started from `41ceb9833af58ff6250f702b65c37221064f24cd` on
  `codex/release-candidate-scalable-secure`. Re-ran the unchanged baseline
  before editing: five ESP32 builds, 425 native and 66 Python cases passed.
  Retained v1, v2, v3, v5 and v6 builds, version `0.2.0-alpha.1`, and the
  default delivery-window policy. The secure build keeps fixed SF9 control,
  adaptive DATA SF7–SF10, 915 MHz and the 15 s period.
- `secure_crypto` wraps Mbed TLS. `secure_link` verifies credentials,
  authenticates controls, derives keys and caches DATA ciphertext.
  `MulticlientLink` separates tentative Beacon state from Grant-confirmed
  state. The scheduler accounts for the 237 B envelope and 160 ms guard.
  `FirmwareRuntime` fails closed on missing secure state and reports
  timing and memory. `Sx1262Hardware` stages TX and uses a timed SetTx.
  `main.cpp` remains a thin setup/loop delegate.
- `pio run -e` for `heltec_wifi_lora_32_V3` and the `_research`,
  `_multiclient`, `_adaptive`, `_rotating`, and `_secure` variants
  returned 0. The secure build uses 46,904 B static RAM and 450,448 B
  flash. The 463,152 B `firmware.bin` SHA-256 is
  `844d0dcbdcab42902da22ed1ebf6cacf1cb5ae4a98c112138d86bb7440d5e30f`.
  Resolved PlatformIO 6.1.19, Espressif32 55.3.311, Arduino 3.3.11,
  ESP-IDF libs 5.5.5+sha.b774170ff46, Xtensa 14.2.0+20260121,
  esptool 5.3.0, RadioLib 7.8.1 and Mbed TLS 3.6.6.
- `pio test -e native`, `native_multiclient`, `native_adaptive`,
  `native_rotating -v`, and `native_secure -v` returned 0 for 356,
  15, 46, 8 and 15 native cases. The secure suite runs RFC 3610 CCM
  and RFC 5869 HKDF vectors in the real library, plus authenticated
  control and DATA, every one-byte mutation and truncation of a test DATA
  packet, wrong and revoked keys, missing NVS, simultaneous reboot,
  historical Beacon and Grant handling, 128-ID rotation and launch timing.
- Python unittest discovery under `tools` returned 0 for
  `test_capture_bench.py` (15), `test_tdma_feasibility.py` (16),
  `test_adr_shadow.py` (7), `test_model_multiclient.py` (6),
  `test_check_consistency.py` (20), `test_adr_sim.py` (2), and
  `test_secure_provision.py` (3). `python tools/check_consistency.py`
  returned 0. The ESP-IDF generator 0.2.0 produced offline 20 KiB
  NVS fixture images. The fixture keys were temporary and were not
  included in results or publication.
- Recorded `python tools/secure_rotation_model.py --seed 42 --frames 5760`
  (exit 0). The 128-Client mixed-SF schedule takes 720 s for a sweep with
  fixed profiles. At the same size, the separate shared-channel model
  produced a 2,130 s delivery gap at the 95th percentile for the default
  ADR. No synthetic result is an RF capacity or regulatory measurement.
- Raw findings and resolutions are in ERR-072 and ERR-073. Sanitized
  outputs in `logs/build/iteration-036-build-final.log`,
  `logs/test/iteration-036-native-final.log`,
  `logs/test/iteration-036-python-complete.log` and
  `logs/test/iteration-036-rotation-model.log` replace workstation paths
  and trim trailing whitespace. `pio device list` returned 0 and listed
  Bluetooth serial ports only. Private enumeration identifiers remain
  local. No board was flashed; runtime heap, stack, crypto latency, RF,
  NVS fault recovery and actual BUSY behavior are NOT MEASURED.

## Iteration 037 — Documentation sync and main integration, 2026-11-25

- Reviewed draft PR #16 from branch `codex/release-candidate-scalable-secure`
  at `dd8975cc070b580209269a64fa9fa4b6cb5f9015` against main at
  `89b7de3289f657b3d1125d3060cf4f1ae0ed29d2`. The branch contained both
  rotating and secure profiles and had no changes from main to reconcile.
- Synchronized both READMEs, the English and Chinese protocol, setup and
  results pages, and the engineering contract, traceability and figure
  register. Numbered the Gateway and Client listings, added the v7
  authentication steps, and regenerated the two PNGs from their shared
  LaTeX source. Matched the airtime notation to the selected wire profile.
  Clarified that v7 requires offline provisioning and enables the sample
  generator only for the separate demo build.
- Verified 19 current Markdown files, 64 local fragments and 11 SVGs.
  `pdflatex -interaction=nonstopmode -halt-on-error -output-directory=.pio docs/research/figures/adaptive-algorithm.tex`
  and both 288 DPI Poppler exports in the figure register returned 0.
  Reviewed both rendered PNGs. See ERR-074 for corrected links and the
  optional extraction tool failure.
- Re-ran `pio run -e` for `heltec_wifi_lora_32_V3` and the
  `_research`, `_multiclient`, `_adaptive`, `_rotating`, and `_secure`
  variants. All six returned 0. Re-ran `pio test -e native`,
  `native_multiclient`, `native_adaptive`, `native_rotating -v`, and
  `native_secure -v`. All returned 0 for 356, 15, 46, 8 and 15 cases.
  The seven Python suites passed all 69 cases, and
  `python tools/check_consistency.py` returned 0.
- Exact commands and sanitized outputs are in
  `logs/build/iteration-037-build.log`,
  `logs/test/iteration-037-native.log`, and
  `logs/test/iteration-037-python.log`. The toolchain matches Iteration 036.
  The secure binary SHA-256 still matches Iteration 036, with 46,904 B
  static RAM and 450,448 B flash in the build report. No firmware source,
  PHY, version, or NVS format changed in the documentation follow-up.
  No v7 board measurements were taken. The next check is the provisioned
  two-board link, followed by four and eight Clients.

## Iteration 038 — Signed control timing on ESP32-S3, 2026-11-25

- Based on [7d1c1fb](https://github.com/gedxxe/Adaptive-LoRa/commit/7d1c1fb9681b890628df6be0fcebe8de8cc1e4e8)
  on branch `codex/v7-control-timing`. Provisioned the physical pair at
  network 1, Gateway 1 and Client 2 with one trust generation. Both roles
  loaded their own NVS records. The revision-1 Gateway canceled a Beacon
  after signing took 121.595 ms against a 60 ms deadline. See ERR-075.
- `secure_wire` defines separate signing and verification allowances.
  `multiclient_protocol` reserves them in control, retry and close timing.
  `MulticlientLink` enforces the corresponding windows and rejects
  obsolete authenticated schedule revisions. Wire remains v7 with schedule
  revision 2. NVS schema and credentials are reused on both roles.
- `pio test -e native_secure -v` reproduced the Beacon failure (exit 1)
  and passed once the scheduler changed. Real Mbed TLS runs in the
  regression, with controlled timing injected through the native clock.
  Tests cover the observed signing delay, the configured processing
  allowances, a lost primary DATA with a retry, and withholding a packet
  after the deadline. Logs include `logs/test/iteration-038-secure-repro.log`
  and `logs/test/iteration-038-secure-fixed.log`.
- `pio run -e heltec_wifi_lora_32_V3_secure -t upload --upload-port COM8`
  returned 0. The Gateway retained its NVS role and credentials. A 46-second
  capture in `logs/test/iteration-038-gateway.log` reported 121.653 ms
  maximum sealing time, zero late starts and three consecutive SF9
  Beacon launches at 15 s intervals. Client receipt, Grant and DATA/ACK
  were not measured in that capture.
- The secure application binary is 463,168 B, SHA-256
  `58ce695bde64ea4db54e61761b737bcd74a2cf9c8dd2d80f4de014ac77210b13`.
  The build reports 46,904 B static RAM and 450,476 B flash. Resolved
  versions match Iteration 036. Six ESP32 builds, 441 native cases,
  69 Python cases and the standalone consistency check passed (exit 0).
  Exact matrix commands and results
  are in `logs/build/iteration-038-build.log`,
  `logs/test/iteration-038-native.log` and `logs/test/iteration-038-python.log`.
  Logs strip workstation paths and trailing whitespace.
- `python tools/secure_rotation_model.py --seed 42 --frames 5760` returned
  0 outside the Windows sandbox after ERR-076. A modeled sweep with 32 B
  reports and repeating SF7–SF10 takes 75 s for 8 Clients, 540 s for 70 and
  975 s for 128. The 128-Client delivery-window result has a modeled p95
  gap of 2,895 s. No field delivery gap is inferred from the model.

## Iteration 039 — Secure Client retry and serial link probe, 2026-11-29

- Reviewed the reported Gateway 1 and Client 2 handshake failure from
  `630d4b130f0f9e4bd02ec3bfde93b06c7325fac8` on
  `codex/v7-handshake-recovery`. Traced serial provisioning, Beacon and
  Request handling, signed Grant and ACK validation, radio RX/TX size
  bounds, and the application queue. Windows serial enumeration found no
  USB Heltec port. No new firmware was flashed or tested over RF.
- Reproduced a signed retry grant being discarded when primary DATA
  failed to start. Fixed the ACK prefilter in `MulticlientLink` and kept
  the separate requirement for a launched DATA before acceptance.
  The host test uses actual wire v7 cryptography and injects a local
  radio start failure. The fix delivered and acknowledged one retry.
  See ERR-077. Whether this explains the reported physical failure
  remains unverified.
- `ProvisioningConsole` parses `probe` on the secure image.
  `FirmwareRuntime` queues one 32-byte test report on a provisioned
  Client and reports schedule revision, queue state and automatic
  sample mode. The native test covers queueing, backpressure, Gateway
  rejection and unprovisioned rejection. Matched the README, runbook,
  protocol reference and decisions in both languages.
- `pio test -e native_secure -v` reproduced the issue (exit 1) and then
  passed 18 cases (exit 0). See `logs/test/iteration-039-secure-repro.log`
  and `logs/test/iteration-039-secure-fixed.log`.
- Ran the six ESP32 builds. The base profile initially failed in
  PlatformIO package resolution, then passed on retry without code
  changes. Exact commands and exit codes are in
  `logs/build/iteration-039-build.log` and
  `logs/build/iteration-039-base-retry.log`. The secure build reports
  46,904 B static RAM and 450,896 B flash. The 463,600 B binary SHA-256
  is `fb48b201c7273d55b286de65f21803c0325fd91e6ebcb59c9a29cb4e3dd80030`.
  Resolved ESP32-S3 toolchain and RadioLib match Iteration 038.
- All 443 native cases, 69 Python cases and the standalone consistency
  check passed (exit 0). Exact native and Python commands are in
  `logs/test/iteration-039-native.log` and
  `logs/test/iteration-039-python.log`. Build and test logs replace local
  paths and trim trailing whitespace. The next hardware check is the
  serial probe with both previously provisioned boards powered on the
  same v7 schedule revision.

## Iteration 040 — Feedback recovery and firmware 0.2.0-alpha.2, 2026-11-29

- Continued the uncommitted Iteration 039 work on
  `codex/v7-handshake-recovery`, based on GitHub main `630d4b1`.
  Reviewed startup, wire revision and credentials, the radio packet
  limits, Request and Grant checks, DATA and ACK state, and retry deadlines.
  No Heltec USB port was available during this iteration.
- `MulticlientLink` now uses a common window check for the v7 ACK
  prefilter and application. It advances missed rounds using the
  received packet's timestamp. It only applies verified feedback and
  never derives a retry assignment from missing feedback. See ERR-079.
- The targeted test expected the second bitmap (round 1) on the first poll
  after a stall. The old code applied round 2. `pio test -e native_secure -v`
  reproduced the failure (exit 1) and passed after the refactor (exit 0).
  A separate case queues reports across repeated transactions, rejects
  three consecutive invalid Beacons, then verifies that all nine 32-byte
  reports are delivered and acknowledged across the run.
- Updated `VERSION`, the runtime build name and the English and Chinese
  README, setup and results pages for `0.2.0-alpha.2`. The release uses v7
  schedule revision 2 and the prior NVS credentials. The documentation
  checker binds setup instructions to the firmware version, schedule
  revision and probe behavior. The one-pair field procedure includes
  matching reports and verifying recovery after Gateway interruption.
- All six ESP32 builds passed (exit 0). The v7 binary is 463,712 B.
  SHA-256 `5ee1e8398df6a6e5fd1e5c64ec322f6439d9321b976906fd949fa16626017dfe`.
  Static RAM is 46,904 B and flash use is 450,964 B. Toolchain and RadioLib
  versions match Iteration 038. All 445 native cases, 70 Python cases and
  the consistency checker passed (exit 0). Exact commands are in
  `logs/build/iteration-040-build.log`, `logs/test/iteration-040-native.log`,
  `logs/test/iteration-040-python.log`, `logs/test/iteration-040-secure-repro.log`
  and `logs/test/iteration-040-secure-fixed.log`. Logs replace workstation
  paths and trim trailing whitespace.
- The reported two-board failure could not be reproduced over RF.
  Alpha.2 has not been flashed to either board. Start with both matching
  serial captures in the one-pair check before interpreting longer runs.

## Iteration 041 radio deadlines and receive recovery

2026-11-30 WIB. Software-only audit on `codex/software-link-audit` from
fetched `origin/main` at `f02c85ba5c2337d0d540af4d778f61fa8b390471`.
The build identifies itself as `0.2.0-alpha.3`. NVS schema 1, v7 schedule
revision 2, the wire codecs, PHY, reporting period, deadlines and ADR
parameters retain their prior values.

- Traced configuration and radio activation through `FirmwareRuntime`,
  `NvsConfigStore` and `SecureLink`. Traced Beacon, Request, Grant, DATA,
  bitmap and retry transitions, including failed local sends and actual
  radio completion versus poll latency. Reviewed radio ownership and
  display/serial ordering. `main.cpp` still delegates setup and loop.
- `multiclient_link.cpp` passes the existing secure slot limit to
  `RadioTransport`. `radio_driver.cpp` forwards it and distinguishes
  recorded IRQs from DIO1-level estimates. `sx1262_hardware.cpp` checks
  before and after staging and refuses to issue SET_TX outside that
  dispatch window. The v7 serial log distinguishes a late seal from
  a late radio preparation. ERR-080 and ERR-081 contain the red tests.
- `client_app.cpp` measures the existing v1 ACK window using captured
  HELLO and ACK times. It uses fresh loop time when only the GPIO level is
  available. It and `gateway_app.cpp` continue RX-start retry at the
  existing one-second backoff. Both role paths recover after more than
  three transient failures in the host tests. See ERR-082 and ERR-083.
- `test_app_integration`, `test_runtime_reliability` and `test_radio_driver`
  exercise the production v1 roles and driver, including the low 32-bit
  clock wrap, late polls, ambiguous IRQs and no-IRQ-timestamp fallback.
  `test_secure_link` runs production v7 state machines and Mbed TLS with
  fake RF and clocks. The eight registered Clients submit 32-byte
  samples across 48 simulated 15 s superframes. Injected signing and
  verification delays use the existing software budgets. One Client
  loses six frames of Grants and six frames of ACKs. Other Clients
  continue delivery and the affected Client recovers. The staging
  regression uses the production adapter with a scripted SPI/RadioLib
  boundary. Builds and timed tests do not establish RF behavior.
- Final ESP32 matrix, six commands and six exit codes of 0.
  [Build log](../../logs/build/iteration-041-build-final.log).
  Secure binary 464,000 B, SHA-256
  `b6cf2cf3feea89bbf9840f105b7c6122d329138b81f19b729b768792ff812f19`.
  Linker estimates 46,904 B static RAM and 451,248 B flash use.
  PlatformIO Core 6.1.19, Espressif32 55.3.311, Arduino ESP32 3.3.11,
  Xtensa 14.2.0+20260121, RadioLib 7.8.1, MinGW GCC 6.3.0 and Mbed TLS
  3.6.6 for native secure tests.
- Final native matrix, 452/452 with no skipped cases and exit code 0 in
  every environment. `native` 361, `native_multiclient` 15,
  `native_adaptive` 46, `native_rotating` 8 and `native_secure` 22.
  The seven Python suites ran 70/70, including 15 capture, 16 airtime,
  7 ADR shadow, 6 multiclient model, 21 documentation, 2 ADR simulator
  and 3 secure provisioning cases. The consistency checker returned 0.
  [Native log](../../logs/test/iteration-041-native-final.log) ·
  [Python log](../../logs/test/iteration-041-python-final.log).
  Failed runs are recorded in ERR-080 through ERR-083 and the fixture
  notes in the error log. Saved output replaces workstation paths and
  removes trailing whitespace.
- No Heltec access or flashing in this iteration. Actual radio airtime
  and turnaround, DIO1 capture latency, verification time, heap and stack
  low-water marks, on-device NVS and field delivery are NOT MEASURED for
  alpha.3. Initialization failure still prevents role activation.
  The v7 guard checks software dispatch and cannot preempt a stuck
  dependency call. ERR-021 and ERR-023 remain relevant. The next field
  checkpoint is a matched v7 pair with both serial logs, then a controlled
  Gateway interruption and the staged multi-Client run.

### Iteration 041 publication review

The owner requested publication to GitHub `main` through a normal PR merge.
The English and Chinese READMEs now point to the launch deadline and its
field-log result. The 21 documentation tests and `python tools/check_consistency.py`
both returned 0 on the publication review. The firmware source is the
same as in the final build and native matrix above.
[Documentation review log](../../logs/test/iteration-041-publish-docs.log).

## Iteration 042 secure flash and provisioning audit

2026-11-30 WIB. Branch `codex/secure-flash-workflow` from `main` at
`077cc4fc64e62c879472887694c09b498b5708bc`. The firmware remains
`0.2.0-alpha.3`, secure wire v7, schedule revision 2 and NVS schema 1.
`main.cpp` and the firmware source are byte-identical to the base.

- `secure_provision.py --bin` uses the Espressif generator to write one
  private image per board. CSV generation, fleet numbering and revocation
  remain available. The full-registry test compares the direct image to
  the SDK CLI output byte for byte without logging the contents.
- `install_secure_nvs.py` checks the explicit port, ESP32-S3 protections,
  8 MB flash, local and device partition tables, app0 digest and NVS.
  The `--apply` path writes empty NVS only and verifies readback. Preserve
  occupied NVS for the manual backup and recovery path. Write and refusal
  scenarios execute through the host esptool seam. See ERR-084.
- Both READMEs, runbooks and protocol guides distinguish routine firmware
  updates from first provisioning. `check_consistency.py` verifies the
  paired commands in each language, with a regression for a changed
  installer invocation. Historical records remain byte-identical.
- Six ESP32 builds returned 0. The existing secure firmware binary has
  SHA-256 `b6cf2cf3feea89bbf9840f105b7c6122d329138b81f19b729b768792ff812f19`.
  Resolved versions are PlatformIO Core 6.1.19, Espressif32 55.3.311,
  Arduino ESP32 3.3.11, Xtensa 14.2.0+20260121, RadioLib 7.8.1 and
  bundled esptool 5.3.0. The offline layout probe used PlatformIO Python
  and local `.pio/iteration-042-layout.py` to inspect the secure build's
  partition binary and upload metadata. Its exit code was 0. The upload
  ranges leave the standard NVS sectors at `0x9000..0xe000` in place.
  [Build log](../../logs/build/iteration-042-build.log) ·
  [Layout probe](../../logs/test/iteration-042-layout.log)
- Native tests passed 452/452 across five environments (361, 15, 46,
  8 and 22). Python tests passed 81/81 across seven suites (15 capture,
  16 airtime, 7 ADR shadow, 6 multiclient model, 22 documentation,
  2 ADR simulator and 13 provisioning). Each command and the consistency
  checker returned 0. No skipped cases. Captured output replaces
  workstation paths and trims trailing whitespace.
  [Native log](../../logs/test/iteration-042-native.log) ·
  [Python log](../../logs/test/iteration-042-python-publish.log)
- No boards were connected, flashed or provisioned. USB behavior, flash
  retention, power-loss recovery and v7 RF delivery are NOT MEASURED in
  this iteration. Physical acceptance remains in progress. Next, back up
  settings to retain on the actual boards, establish a matching secure
  pair, and correlate a Gateway delivery with the Client ACK.

## Iteration 043 automatic secure test traffic

2026-11-30 WIB. Branch `codex/secure-auto-samples` from `main` at
`304054c60b52f70d97524db6aa61de5df5ace09d`. Release `0.2.0-alpha.4`
retains wire v7 schedule revision 2, PHY and NVS schema 1.

- The owner supplied alpha.3 Client logs showing zero automatic samples,
  one accepted report after `probe` and Beacon sync with a stale exchange
  later. ERR-085 distinguishes this physical report from the host tests.
- `project_config.h` enables the existing periodic sample policy on secure
  test Clients unless `ADAPTIVE_LORA_SECURE_APP_ONLY` is set.
  `esp32_firmware.h` supplies the same setting to production runtime.
  `oled_status_display.cpp` shows the v7 Client's control sync and last
  exchange age together. `main.cpp` still delegates setup and loop.
- The startup regression feeds a valid Beacon to the production runtime
  and checks a 32-byte Request without a console command. It checks that
  the same runtime with automatic generation disabled stays quiet.
  The display regression covers initial wait, recent exchange, group
  wait with an old exchange, and Beacon search. The pre-change run returned
  1. Both cases passed after the change. [Red run](../../logs/test/iteration-043-red-behavior.log)
- The six standard ESP32 builds and the secure application-only build
  each returned 0. Application-only used `ADAPTIVE_LORA_SECURE_APP_ONLY=1`
  in `PLATFORMIO_BUILD_SRC_FLAGS` and `.pio/secure-app-build` separately.
  Standard secure binary size 464,096 B, SHA-256
  `2db9a79ef54caf0678e762dd537aa610357176090707b06339bd43df45af34be`.
  Static RAM 46,904 B and program flash 451,344 B. PlatformIO 6.1.19,
  Espressif32 55.3.311, Arduino ESP32 3.3.11, Xtensa 14.2.0+20260121,
  RadioLib 7.8.1. [Build matrix](../../logs/build/iteration-043-build.log) ·
  [Application-only build](../../logs/build/iteration-043-app-only-build.log)
- Native 454/454 passed across five environments (361, 15, 46, 8, 24).
  Python 82/82 passed (15 capture, 16 airtime, 7 ADR shadow,
  6 multiclient model, 23 documentation, 2 ADR simulator, 13 provisioning).
  The consistency checker also passed. All final commands returned 0 with
  zero skipped cases. Saved output replaces workstation paths and trims
  trailing whitespace. [Native](../../logs/test/iteration-043-native.log) ·
  [Python](../../logs/test/iteration-043-python.log)
- Alpha.4 was not flashed in this iteration. Automatic exchange and
  display behavior on the actual boards remain NOT MEASURED. Update both
  already provisioned boards with the standard secure firmware, verify
  `auto_sample=1` on the Client, and match three consecutive deliveries
  and ACKs without typing `probe`.

## Iteration 044 documentation audit and agent guide

2026-12-08 WIB. Branch `gedxxe/research-publication-neutrality` from
`main` at `e6181be081638f9ebb29b0a94bff488161cdcfbf`. Firmware
`0.2.0-alpha.4`, wire versions 1–7, PHY and NVS schema 1 are unchanged.
`src/`, `include/`, `test/` and `platformio.ini` are byte-identical to the
base. Claude worked this iteration as the only agent.

- Objective: the owner asked for an audit of the documents against the
  code, a separate folder for agent working rules, wording that matches
  the existing pages, and an answer on serving 128 Clients from one
  Gateway.
- The audit compared AGENTS.md, both READMEs, both PROGRESS and protocol
  pages, `logs/README.md` and the archived prompt with the source, the
  checker and the saved logs. ERR-086 lists the drift. The capacity
  tables, timing constants, PHY settings, pinned commits and test counts
  in PROGRESS matched.
- `AGENTS.md` keeps the rules that apply to every task, down from
  15,358 to about 9,000 bytes. `docs/agents/` holds the detail:
  `FIRMWARE.md` (profiles, board, roles, module ownership including
  `AdrPolicy`, wire and timing rules), `VERIFY.md` (prerequisites,
  matrix, log format, record templates), `WRITING.md` (voice, evidence
  labels, neutrality, bilingual rules), `ORCHESTRATION.md` (roles, lanes,
  shared records, task brief and handoff), `BACKLOG.md` (M0–M8 state,
  bench and host work, the 128-Client question) and
  `INTEGRATION_PROMPT.md`. `CLAUDE.md` imports AGENTS.md. ADR-051.
- `CODEX_START_PROMPT.md` moved to `docs/agents/archive/`. Only the two
  notice links changed. The original contract body is identical.
- Both protocol pages replace the AI prompt with plain integration
  notes on submit and delivery results, checked against
  `payload_port.h`, `firmware_runtime.cpp` and `multiclient_link.cpp`.
  Both PROGRESS pages state that a 128-Client v7 sweep takes at least
  645 s. `logs/README.md` names the current log format.
- `check_consistency.py` adds link and build-name checks for the agent
  pages and the `CLAUDE.md` import, and reads the archive at its new
  path. Its tests add two cases. The first matrix run exposed a fixture
  gap for linked logs (ERR-088), fixed in the test setup.
- A host script that mirrors the production airtime function split the
  v7 frame budget. Three SF7 Clients at 32 B reserve 13.648 s of 15 s.
  Primary DATA airtime is 0.431 s. Guards, processing allowances and the
  end reserve take 6.980 s and signed Gateway control 3.713 s. It
  reproduces every sweep in the v7 table. This is arithmetic, not a
  measurement. [Script and output](../../logs/test/iteration-044-v7-budget.log)
- Six ESP32 builds and the secure application-only build returned 0.
  PlatformIO Core 6.1.19, Espressif32 55.3.311, Arduino ESP32 3.3.11,
  Xtensa 14.2.0+20260121, RadioLib 7.8.1. The first build reinstalled
  the Arduino framework package and continued. The secure image is
  464,096 B with 46,904 B static RAM and 451,344 B program flash, as in
  iteration 043. Its SHA-256 is
  `8d9e5be7949f21830dfb953ea9cd32f9ba116a9ce69d18ae641b4a8133f4a533`,
  different from iteration 043 although the source is unchanged. The
  cause was not investigated.
  [Build matrix](../../logs/build/iteration-044-build.log) ·
  [Application-only build](../../logs/build/iteration-044-app-only-build.log)
- Native 454/454 passed across five environments (361, 15, 46, 8, 24).
  The `-v` capacity rows match both protocol tables. The first Python run
  returned 1 for the consistency suite (23/25). After the fixture fix,
  Python 84/84 passed (15 capture, 16 airtime, 7 ADR shadow,
  6 multiclient model, 25 documentation, 2 ADR simulator,
  13 provisioning) with zero skipped cases, and the checker passed. The
  provisioning suite needed `esp-idf-nvs-partition-gen==0.2.0` in the
  PlatformIO Python (ERR-087). Saved output replaces workstation paths
  with placeholders and trims trailing whitespace.
  [Native](../../logs/test/iteration-044-native.log) ·
  [Python, first run](../../logs/test/iteration-044-python-first.log) ·
  [Python, final](../../logs/test/iteration-044-python.log)
- No boards were connected, flashed or measured. Physical acceptance
  remains in progress. Next: bench item B1 in the
  [backlog](../agents/BACKLOG.md), then the owner's review of the agent
  guide before merge.

## Iteration 045 full audit

2026-12-08 WIB. Branch `gedxxe/research-publication-neutrality` at
`2822a5a` (iteration 044, open as PR #22) on `main` at
`e6181be081638f9ebb29b0a94bff488161cdcfbf`. Firmware `0.2.0-alpha.4`,
wire versions 1–7, PHY and NVS schema 1 are unchanged. `src/`,
`include/`, `test/`, `tools/` and `platformio.ini` are unchanged in this
iteration. Claude worked as the only agent.

- Objective: the owner asked for a full audit after iteration 044.
- Firmware: read the protocol codec, scheduler, link state machines,
  ADR policy, wire-v7 envelope and crypto, radio driver, SX1262 adapter,
  runtime, configuration, console, logger, v1 and v2 roles. No defect
  found. The reservation in `reservationUs` matches the protocol
  equations term by term, and the Kalman, EWMA and evidence rules match
  the SF policy section and Algorithm 3.
- Wire v7: deterministic ECDSA, constant-time tag comparison, a DATA key
  per handshake, retries from the cached ciphertext, revoked keys
  rejected and the Gateway signing key cleared after loading. No defect
  found for the documented threat model.
- Documents: every serial and display token quoted in the setup guide,
  protocol page, README and results exists in the firmware or tools.
  The capacity rows, SF10 study, SF10-control figures, authentication
  estimates and v7 sweep table match the model and the native output.
  A comparison of numbers and code tokens found the English and Chinese
  pages differing only in wording, such as numbers spelled out in one
  language, apart from the walk-test step fixed under ERR-089. All fragment links in current
  pages resolve after adding one missing Chinese anchor. The algorithm
  PNGs match their LaTeX source.
- Models: `adr_sim.py --seed 42`, the same with
  `--policy-snr-shift-db -2.5`, and `secure_rotation_model.py --seed 42
  --frames 5760` all returned 0 and reproduced the published values. The
  rotation output matches the iteration-038 log line for line.
  [Models](../../logs/test/iteration-045-models.log)
- A rotating build with `ADAPTIVE_LORA_REGISTERED_CLIENTS=200` in
  `PLATFORMIO_BUILD_SRC_FLAGS` failed at the registry `static_assert`
  as intended, so the override reaches the sources (ERR-089).
  [Override check](../../logs/build/iteration-045-registry-override.log)
- Two ordinary secure builds differed only in compile timestamps and the
  digests that follow from them. With `SOURCE_DATE_EPOCH` set to the
  base commit time, two builds in different directories gave SHA-256
  `a72711ccb70b66e851be8cf3437aefad83c3785c75ab430d4aef79a114ac470b`
  (ERR-090). [Builds](../../logs/build/iteration-045-reproducible-build.log)
- Documents changed: both setup guides (log-queue refusal, registry
  command, Chinese walk-test events and backup anchor), both results
  pages (model reproduction), the figure register (third algorithm
  page), `THIRD_PARTY.md`, `CHANGELOG.md`, the error log (ERR-089,
  ERR-090 and an open-items summary) and the agent pages (verification
  recipe, numbering gaps, double-blind note, backlog B2 and H6–H8).
- This iteration changed documents and logs only, so it ran the Python
  suites and the checker: 84/84 passed (15, 16, 7, 6, 25, 2, 13) with
  zero skipped cases, and the checker passed. The firmware builds and
  native results of iteration 044 still apply to the unchanged sources.
  Saved output replaces workstation paths and trims trailing whitespace.
  [Python](../../logs/test/iteration-045-python.log)
- No boards were connected, flashed or measured. Physical acceptance
  remains in progress. Next: bench item B1, then B3 timing.

## Iteration 046 multi-Client soak and Gateway restart fix

2026-12-08 WIB. Branch `gedxxe/research-publication-neutrality` at
`b247617` (iterations 044–045, open as PR #22) on `main` at
`e6181be081638f9ebb29b0a94bff488161cdcfbf`. Release `0.2.0-alpha.5`.
Wire versions 1–7, PHY, credentials and NVS schema 1 are unchanged.
Claude worked as the only agent.

- Objective: the owner asked to find and fix critical faults for many
  Clients, and to keep the formulas in the documents in step with the
  firmware for publication.
- `test/support/soak_network.h` drives the production Gateway and Client
  state machines on a modeled shared channel with seeded loss, loop
  stalls, outages, refusals, SF floor changes and resets at any time. It
  fails on overlapping transmissions, on any packet outside the slot the
  production calendar assigns from the Beacon, Grant and bitmaps sent, on
  a false ACK or MISSING result, and on a duplicate or altered delivery.
  The adaptive, rotating and secure suites run 22 seeds over 1,440 frames
  with 8 to 24 Clients.
- The soak found that a Gateway reset in the middle of a frame beaconed
  over Clients still on the previous calendar, and that Clients rejected
  that Beacon (ERR-091). `multiclient_link.cpp` now keeps a new Gateway
  session silent for one period plus one slot guard and lets the display
  work during the wait (ADR-052). A deterministic restart test covers it.
  Test fixtures that assumed a Beacon at time zero now start after the
  wait. [Failing run](../../logs/test/iteration-046-red-restart.log)
- The soak also reproduces a fairness limit: higher-SF reservations
  outlast the need and peers that need a higher SF are refused for budget
  (ERR-092, backlog H9, research plan item 5). The policy is unchanged.
  [Trace](../../logs/test/iteration-046-soak-trace.log)
- Formulas: `tools/model_multiclient.py` adds `secure_budget()` and the
  greedy rotation sweep from the published v7 sizes and terms. It
  reproduces every cell of the v6 and v7 sweep tables. Native tests assert
  that `reservationUs()` gives 14,905,952 and 15,722,336 µs for v5 and
  13,648,288, 15,597,216 and 12,665,760 µs for v7, the model's values.
  Both protocol pages gain the v7 budget by term and the restart rule. The
  checker compares the v6, v7 and budget tables in both languages.
- Algorithm 1 gains the restart step. Its PNG was rebuilt with TinyTeX
  pdfLaTeX 3.141592653-2.6-1.40.26 and the documented `pdftoppm` command.
  Both setup guides note the Beacon arriving about 15 s after a Gateway
  start, and both READMEs state the rule. `VERSION`, `project_config.h`
  and the current documents report `0.2.0-alpha.5`.
- Six ESP32 builds and the secure application-only build returned 0. The
  secure image is 464,144 B with 46,904 B static RAM and 451,392 B program
  flash, SHA-256 `9d0485cee263d49b626daeeb5e71c86bd0a1449340ca7b9409365651f11835d8`
  from an ordinary build. PlatformIO 6.1.19, Espressif32 55.3.311,
  Arduino ESP32 3.3.11, Xtensa 14.2.0+20260121, RadioLib 7.8.1.
  [Builds](../../logs/build/iteration-046-build.log) ·
  [Application-only](../../logs/build/iteration-046-app-only-build.log)
- Native 460/460 passed (361, 15, 49, 9, 26). Python 87/87 passed (15
  capture, 16 airtime, 7 ADR shadow, 8 multiclient model, 26 documentation,
  2 ADR simulator, 13 provisioning) with zero skipped cases. The checker
  passed. Saved output replaces workstation paths and trims trailing
  whitespace. [Native](../../logs/test/iteration-046-native.log) ·
  [Python](../../logs/test/iteration-046-python.log)
- No boards were connected, flashed or measured. The restart wait, its
  display behavior and all soak results are host evidence only. Next:
  bench item B1 with alpha.5 on both roles, including one Gateway restart.

## Iteration 047 neutral namespace, reproducible images and license lines

2026-12-08 WIB. Branch `gedxxe/research-publication-neutrality` on `main`
at `2e7687eeabdfe1d3204056edc1816e52fbe06b8d` (PR #22 merge, same tree as
`6382651`). Release `0.2.0-alpha.6`. Wire versions 1–7, PHY, credentials,
the NVS key, schema 1 and the blob layout are unchanged. Claude worked as
the only agent.

- Objective: the owner chose to replace the plaintext NVS namespace with a
  neutral project label and approved backlog items H6, H7 and H8.
- `nvs_config_store.cpp` keeps the plaintext role in `alora_cfg`. A
  `static_assert` holds the name within the 15-character NVS limit. The
  secure namespaces `alora_v7cfg` and `alora_sec` are unchanged. There is
  no migration: a plaintext board saved by an earlier image finds no role,
  reports `CONFIG_INVALID` and stays in provisioning with application TX
  disabled until `config set` runs again (ADR-053). The config-store test
  asserts the new name. Both setup guides carry the operator note.
- H7: every firmware environment runs `tools/reproducible_build.py`, which
  sets `SOURCE_DATE_EPOCH` to the HEAD commit time unless the shell sets
  it. Four Python tests cover the commit time, a missing checkout, the
  build environment and an explicit value. Two clean secure builds in
  separate directories and the secure build of the full matrix gave the
  same image (ADR-054, ERR-090 closed).
  [Builds](../../logs/build/iteration-047-reproducible-build.log)
- H8: `singleReservationUs()` in `multiclient_protocol.h` gives the closed
  form of one Client's reservation. The rotating and secure builds assert
  that one Client at 64 B and SF10 fits a frame with the tail, so one
  registry position cannot stop the sweep. The rotating and secure suites
  check the closed form against `reservationUs()` for 0, 1, 8, 32 and
  64 B at SF7–SF10.
- H6: every non-empty `.cpp`, `.h` and `.py` file in `src/`, `include/`,
  `test/` and `tools/` starts with `SPDX-License-Identifier: GPL-3.0-only`.
  90 tracked files gained the line, 14 had it and the two new tool files
  carry it. The checker rejects a source file without the line in its
  first two lines, and a new checker test covers it.
- `VERSION`, `project_config.h`, both READMEs, both setup guides and
  PROGRESS report `0.2.0-alpha.6`. ADR-053 and ADR-054 are in both
  languages.
- Six ESP32 builds and the secure application-only build returned 0. The
  secure image is 464,144 B with 46,904 B static RAM and 451,392 B program
  flash, SHA-256 `05c57d24f5d60c6ac18acf1819458736450a4d9fe6b0d61495bffcc18df4a0a4`
  with `SOURCE_DATE_EPOCH=1796725444`. The images were built from the
  iteration working tree before the commit, so a build of the commit gets
  a later time and a different digest. PlatformIO 6.1.19, Espressif32
  55.3.311, Arduino ESP32 3.3.11, Xtensa 14.2.0+20260121, RadioLib 7.8.1.
  [Builds](../../logs/build/iteration-047-build.log) ·
  [Application-only](../../logs/build/iteration-047-app-only-build.log)
- Native 462/462 passed (361, 15, 49, 10, 27). Python 92/92 passed (15
  capture, 16 airtime, 7 ADR shadow, 8 multiclient model, 27 documentation,
  2 ADR simulator, 13 provisioning, 4 reproducible build) with zero
  skipped cases. The checker passed. Saved output replaces workstation
  paths and trims trailing whitespace.
  [Native](../../logs/test/iteration-047-native.log) ·
  [Python](../../logs/test/iteration-047-python.log)
- No boards were connected, flashed or measured. Next: bench item B1 with
  alpha.6 on both roles. Run the role commands again on plaintext boards
  first.

## Iteration 048 agent handbook, 128-Client soak and ADR session fix

2026-12-09 WIB. Branch `claude/048-agent-handbook-and-audit` from `main`
at `aa862fab41effd8728644853a231d32cc5defae7`. Release `0.2.0-alpha.7`.
Wire versions 1–7, PHY, credentials, the NVS namespaces, key, schema 1
and blob layout are unchanged. Claude worked as the only agent, as
supervisor and worker.

- Objective: the owner asked for an audit of every Markdown file and the
  progress records, an agent handbook that any agent reads in order before
  touching the content and that lets Codex and Claude swap supervisor and
  worker roles, and a thorough code audit with critical fixes so that one
  Gateway serves up to 128 Clients in a factory deployment.
- Baseline before any change: six ESP32 builds returned 0, native 462/462
  (361, 15, 49, 10, 27), Python 92/92 and the checker passed.
- Documents: a scan of all 98 tracked Markdown files resolved every
  relative link and heading anchor except two links in the archived
  iteration 006 and 007 log READMEs, which stay unchanged as completed
  logs. `logs/test/iteration-035-python-verified.log`, cited by ERR-069,
  existed only in the local checkout and is now tracked. It holds no
  private paths. It ends with a blank line, which `git diff --cached
  --check` reports; the file is kept byte for byte. Other untracked local
  logs are not cited and stay local.
- Agent handbook (ADR-055): `docs/agents/README.md` opens with an eight-step
  reading order. New pages: `CONTEXT.md` (one superframe, profiles,
  glossary, evidence state, scope), `STATE.md` (release, last and next
  record numbers, work in flight, next steps, risks), `REPO_MAP.md`
  (directories, test environments, host tools, sources of truth),
  `roles/SOLO.md`, `roles/SUPERVISOR.md` (audit checklist, integration,
  launch prompt), `roles/WORKER.md`, `templates/` (task brief, handoff,
  audit report, session handover) and `adapters/` (Codex and Claude Code
  notes). `ORCHESTRATION.md` describes the iteration sequence and how to
  swap roles and agents. AGENTS.md and CLAUDE.md point to the reading
  order and the roles, and `.github/pull_request_template.md` carries the
  final report fields. The checker now compares the STATE table with
  `VERSION`, `platformio.ini` and the last iteration, ERR and ADR numbers,
  rejects a page missing from the guide or a changed reading order, and
  resolves link anchors in the current pages. Four checker tests were added.
- Soak harness: `test/support/soak_network.h` takes up to 128 Clients (a
  per-node receiver list replaces the 32-bit mask), reports deliveries per
  Client, can draw fixed DATA SF floors at start and can trace one node.
  New tests: the full 128-Client registry on an ideal channel in v6 (two
  16-frame sweeps) and v7 (one 43-frame sweep), a stationary mixed-SF
  registry in v6, and harsh randomized runs in v6 and v7. An opt-in sweep
  (`ADAPTIVE_LORA_LONG_SOAK`) repeats the stationary case over 32 runs.
- ERR-093: in the stationary 128-Client soak one Client that needed SF10
  never delivered. The trace showed that a Gateway which received a valid
  Request and then missed its own Grant slot aged the session, so four such
  opportunities reset the Client's SF search. `multiclient_link.cpp` now
  tracks the session when the Request is validated. A deterministic native
  test failed before the fix (DATA at SF7) and passes after it (SF9).
  [Failing run](../../logs/test/iteration-048-red-adr-session.log)
- ERR-094: the widest adaptive `V3_LINK_SAMPLE` is 528 characters and was
  cut at 510 without a drop count. `serial_logger.h` names the 640-byte
  slot, queue length and write chunk, and a line that would be cut now
  counts as dropped. [Failing run](../../logs/test/iteration-048-red-logger.log)
- ERR-095, open: under rotation a Client that needs SF10 converges one step
  per sweep, and one missed Grant during its SF10 trial restarts the climb
  as Algorithm 3 specifies. The policy is unchanged and backlog H10 lists
  options. [Sweep](../../logs/test/iteration-048-soak-128.log)
- Operator documents: both setup guides explain how to size a site
  registry and what to expect for SF10 Clients after a restart. Both
  protocol pages state that the idle timer counts from the last validated
  Request. Both READMEs name the release and the 128-Client evidence.
  `VERSION`, `project_config.h`, PROGRESS, AGENTS.md and the setup guides
  report `0.2.0-alpha.7`. `.gitignore` excludes a stray
  `src/idf_component.yml`.
- Firmware literals: `project_config.h` names the ID limits, the console
  input budget, the reboot settle time and the v1 first HELLO delay, and
  `oled_status_display.cpp` names the display reset timing. The values
  and the console help text are unchanged.
- Six ESP32 builds and the secure application-only build returned 0.
  PlatformIO Core 6.1.19, Espressif32 55.3.311, Arduino ESP32 3.3.11,
  Xtensa 14.2.0+20260121, RadioLib 7.8.1. The secure image is 464,240 B
  with 48,952 B static RAM and 451,464 B program flash. Static RAM grew by
  2,048 B, the larger logger slots. The images were built from the
  uncommitted iteration tree with `SOURCE_DATE_EPOCH=1796758901`, the base
  commit time, so their digests do not identify a commit.
  [Builds](../../logs/build/iteration-048-build.log) ·
  [Application-only](../../logs/build/iteration-048-app-only-build.log)
- Native 470/470 passed (363, 15, 50, 13, 29) with zero skipped cases.
  v6: 256 deliveries in two 16-frame sweeps of 128 Clients, each Client
  twice. v7: 128 deliveries in one 43-frame sweep, each Client once. The
  stationary v6 runs delivered from every Client below SF10, with one SF10
  Client still waiting in seed 42. Compared with the base, the secure soak
  seeds and rotating seeds 11, 13 and 14 kept identical results. Rotating
  seed 12 delivered 176 instead of 191 samples, because Clients whose Grant
  failed now keep their higher-SF state. Adaptive seed 103 delivered 97
  instead of 95, with 42 instead of 51 MISSING results and a worst healthy
  gap of 11 instead of 24 frames. All invariants held.
  [Native](../../logs/test/iteration-048-native.log) ·
  [Adaptive comparison](../../logs/test/iteration-048-soak-compare.log)
- The opt-in sweep passed and printed the ERR-095 counts.
  [Sweep](../../logs/test/iteration-048-soak-128.log)
- The first Python run returned 1 for the checker and three checker tests:
  the iteration logs were not saved yet, and one test edited an AGENTS.md
  link that the new text no longer has. The test now edits the context
  link. The second run failed two checker tests because the test fixture
  did not copy the new pull request template, which the verification page
  links. The fixture now copies it. The third run passed Python 96/96
  (15 capture, 16 airtime, 7 ADR shadow, 8 multiclient model,
  31 documentation, 2 ADR simulator, 13 provisioning, 4 reproducible
  build) with zero skipped cases, and the checker passed. Saved output replaces workstation
  paths with placeholders and trims trailing whitespace.
  [First run](../../logs/test/iteration-048-python-first.log) ·
  [Second run](../../logs/test/iteration-048-python-second.log) ·
  [Python](../../logs/test/iteration-048-python.log)
- No boards were connected, flashed or measured. The 128-Client results
  are a model of the channel driven through the production state machines,
  not RF evidence. Next: bench item B1 with alpha.7 on both roles, then
  the owner's decision on H10.

## Iteration 049 single wire-v7 image, alora_nvs partition and build options

2026-12-09 WIB. Branch `claude/049-v7-production-profile` from `main` at
`c93e1baa8d6bf94a6187d19c4597fde754c03997`, tagged `v0.2.0-alpha.7`
first. Release `0.3.0-alpha.1`. Wire v7 with schedule revision 2, the
PHY, the inner codec, the security envelope, the credential record and
NVS schema 1 are unchanged. The role and credential records move to a new
partition. Claude worked as the only agent, as supervisor and worker.

- Objective: the owner asked for the fixes of the two packages proposed
  after iteration 048, a production-ready answer to ERR-023 instead of a
  backup procedure, optional methods as documented build flags, and the
  removal of the wire v1, v2, v3, v5 and v6 builds so the repository is
  ready for factory tests.
- Profiles (ADR-056): `platformio.ini` has one firmware environment,
  `heltec_wifi_lora_32_V3_secure` (default), and one `native` test
  environment. Removed: `src/gateway/`, `src/client/`,
  `src/app/scheduled_link.*`, `scheduled_protocol.*`, `sequence_tracker.*`,
  `PROTOCOL_VERSION`, `tools/tdma_feasibility.py` and its test,
  `tools/reproduce_boot_id_liveness.py`, and the suites
  `test_app_integration`, `test_firmware_runtime`,
  `test_runtime_reliability`, `test_frame_codec`, `test_sequence_tracker`,
  `test_scheduled_link`, `test_multiclient_link`, `test_multiclient_runtime`,
  `test_oled_telemetry`, `test_adaptive_link` and `test_rotating_link`.
  `multiclient_protocol`, `multiclient_link`, `firmware_runtime`, the
  display snapshot and formatter, `secure_link` and the soak harness keep
  only the v7 path. `include/research_roster.h` became
  `include/payload_config.h`. New suites: `test_adr_policy` (14),
  `test_rotation` (5), `test_runtime` (7) and `test_display` (5).
  `test_secure_link` gained Grant-failure, SF10, request-start and
  stationary 128-Client cases. The secure soak lines of the base were
  saved before the refactor. With the default options every one of them
  is reproduced line for line, so the default behavior did not change.
- ERR-023 (ADR-057): `partitions.csv` keeps the Arduino 8 MB layout and
  puts the 20 KiB `alora_nvs` partition at 0x670000, in the unused SPIFFS
  area. `PreferencesConfigStorage` opens both namespaces there.
  `tools/install_secure_nvs.py` writes only `alora_nvs`, classifies the
  target as empty, foreign, NVS or unreadable, needs `--replace` for NVS
  data, and copies the default `nvs` with `--from-default-nvs` after
  checking both namespaces. The firmware must contain the partition label.
  `tools/test_secure_provision.py` covers these cases (17 tests).
- ERR-009: RadioLib builds with `RADIOLIB_STATIC_ONLY=1`, two 268-byte
  stack arrays per SPI transfer, asserted in `sx1262_hardware.cpp`.
  ERR-021: `FirmwareRuntime::setup` enables the loop task watchdog
  (5 s, panic) unless `ADAPTIVE_LORA_LOOP_WATCHDOG=0`, and `status`
  reports `loop_watchdog`.
- SF policy (ADR-058): `AdrParams` version 6 adds `recoveryCooldown` (6,
  as before), `maxSfTrialLosses`, `requestStart` and its margin.
  `trackAdrSession` starts a request-margin trial for a new or idle
  session when the option is on. Options: `ADAPTIVE_LORA_REQUEST_SF_START`,
  `ADAPTIVE_LORA_EARLY_DOWNSHIFT` and `ADAPTIVE_LORA_SF10_RETRY`, all off
  by default, reported as `adr_options` in `SCHEDULE_CONFIG`. A first draft
  enabled the SF10 retry and a two-opportunity cooldown by default. The
  rotation model did not support it: over seeds 41–48 the retry raised the
  mean worst gap of every rule, so both returned to the published
  Algorithm 3 values. The rotation model takes `--request-sf-start`,
  `--early-downshift` and `--sf10-retry`.
  [Model output](../../logs/test/iteration-049-models.log)
- Documents: `docs/en/BUILD_OPTIONS.md` and its Chinese companion list
  every option with values, default, effect and status token. The
  checker now fails when a macro used in `src/` or `include/` is missing
  from either page, or when a documented macro does not exist. Both setup
  guides, protocol pages, READMEs and PROGRESS pages describe the single
  image, the partition, migration and replacement. Algorithms 1 and 2
  were rebuilt without profile conditions (pdfLaTeX and Poppler as in the
  figure register). Algorithm 3 is unchanged. The agent pages, AGENTS.md
  and the run record follow. `tools/check_consistency.py` was rewritten
  for one environment, the partition table, the build options and the v7
  tables, with 32 tests.
- H3 and H4: `tools/capture_join.py` joins a capture into one CSV row per
  Client per Gateway frame (5 tests). The run record has a multi-Client
  section.
- ERR-095: the stationary 128-Client case was ported to v7. Its iteration
  048 assertion, every Client below SF10 within 200 frames, failed in v7
  because a v7 sweep of the mixed registry takes about 45–60 frames. A
  trace of an SF8 Client showed two Requests lost by the 4% channel model
  (measured Request loss 22 of 540, 4.1%), not a firmware fault. The
  default test now asserts every SF7 Client within 200 frames and prints
  the first-delivery frame per SF floor. The opt-in 600-frame sweep ran
  in four builds (defaults, request start, SF10 retry, both). Each
  completed two of its 16 runs, seed 41 with both rules, before a host
  restart stopped all four. Every Client delivered within 600 frames in
  those runs. The results are in PROGRESS and the
  [sweep log](../../logs/test/iteration-049-soak-128.log). The four
  binaries were built from the tree before the last edits, which touched
  only a comment in `test_config_store` and the checker's tests.
- ERR-096: four opt-in sweeps started from the agent's shell stopped with
  the session, then twice by a console Ctrl+C. They completed as detached
  processes. A routine cleanup of the agent's temporary folder also
  removed in-progress logs once, so the build and native runs were
  repeated with their logs in the ignored `.pio/` folder. ERR-097: three
  tests assumed the default SF policy and failed in option builds. They
  now read the active parameters.
- Build errors fixed on the way, not recorded as ERR entries because they
  never reached a commit: host-only `mbedtls_platform_zeroize` missing in
  suites without the secure link (shared `test/support/platform/mbedtls_zeroize.c`),
  `std::initializer_list` deduction in two tests, a missing
  `esp_system.h` include, and an undeclared `RADIOLIB_STATIC_ONLY` in the
  native build (the assertion is firmware-only).
- Builds: `pio run -e heltec_wifi_lora_32_V3_secure` and the
  application-only option build returned 0. The image is 463,760 B with
  49,448 B static RAM and 451,072 B program flash. Two more builds in the
  separate build directories `.pio/repro-a` and `.pio/repro-b` gave the
  same SHA-256 as the default build, and the application-only image
  differs. All were built from the uncommitted iteration tree with
  `SOURCE_DATE_EPOCH=1796764998`, the base commit time, so their digests
  do not identify a commit. PlatformIO Core 6.1.19, Espressif32 55.3.311,
  Arduino ESP32 3.3.11, Xtensa 14.2.0+20260121, RadioLib 7.8.1.
  [Builds](../../logs/build/iteration-049-build.log)
- Native: `pio test -e native -v` passed 237/237 with zero skipped cases
  (SF policy 14, NVS store 56, display 5, console 10, radio driver 73,
  role record 13, rotation 5, runtime 7, wire v7 33, logger 8, SX1262
  adapter 13). With every SF option, `pio test -e native` also passed
  237/237. The stationary 128-Client case, seed 42, 200 frames, printed
  `sf7=72/0/84,sf8=26/2/177,sf9=22/7/200,sf10=8/6/186`
  (Clients, still waiting, latest first-delivery frame).
  [Native](../../logs/test/iteration-049-native.log) ·
  [SF options](../../logs/test/iteration-049-native-options.log) ·
  [Stationary sweep](../../logs/test/iteration-049-soak-128.log)
- Python: the first full run failed three checker tests. Two needed the
  sweep log, which did not exist yet. One placed a fake macro name in the
  test's own source, where the scan for existing macros found it; the
  name is now built at run time. `test_capture_join` printed a temporary
  path to stderr and now captures it. The final run of
  `python -m unittest discover -s tools -p "test_*.py" -v` passed 85/85
  and `python tools/check_consistency.py` passed.
  [First run](../../logs/test/iteration-049-python-first.log) ·
  [Python](../../logs/test/iteration-049-python.log)
- Models: `adr_sim.py --seed 42` with and without the 2.5 dB threshold
  shift reproduced the published values. `secure_rotation_model.py --seed
  42` reproduced the published 128-Client rows.
- Logs replace workstation paths with placeholders and trim trailing
  whitespace.
- Physical: NOT MEASURED. No board was connected in this iteration.
- Next: B9 and B1 on the bench pair, then B6 for ERR-023 and ERR-021, and
  H11 on the host.

## Iteration 050 session-start fix for ERR-095 and v7 ADR integration tests

2026-12-09 WIB. Same branch, on top of iteration 049 (`3907ad0`). Release
`0.3.0-alpha.1` is unreleased and keeps its number. Wire, PHY, NVS and
the credential format are unchanged. Claude worked as the only agent.

- Objective: the owner asked for ERR-095 to be fixed robustly, without
  risking the first connection after a factory flash, and asked whether
  removing the fixed-roster ADR integration tests weakened the search for
  faults.
- Cause: a request-margin trial began during the Request phase, after the
  group's budget was fixed, so its Grant was often budget-limited, rolled
  back and waited six opportunities. A session that had never delivered
  needed two misses per SF step, each one a sweep apart. The soak's
  Request SNR sits about one SF below the DATA reach, as an uncalibrated
  offset would.
- Fix (ADR-059), `src/app/adr_policy.*`: a budget-limited trial holds its
  desired SF without rollback or cooldown until its deadline; the
  request-margin start is the default (`ADAPTIVE_LORA_REQUEST_SF_START`
  default 1); until the session delivers once, one usable miss starts the
  climb when the Request margin is below the downshift margin or absent.
  Algorithm 3 and its figure show the three rules. The status token for
  the factory image is `adr_options=request_sf_start`.
- Evidence, stationary 128-Client soak, seeds 41–44, through a host
  driver that runs the production state machines: with budget hold only,
  62 of 512 Clients were still waiting at frame 200 (seed 42 equals the
  iteration 049 default). An intermediate rule that climbed after one
  miss regardless of margin left 2 of 512 waiting at frame 200, but made
  two policy unit tests step up on a single random loss with a strong
  margin, so the rule now requires a thin margin. The final default
  delivered every Client within 232 frames, with 573–616 samples and
  836–883 DATA transmissions in 300 frames. Without the request-margin
  start 3 Clients still waited at frame 300, with 554–586 samples and
  964–1,005 DATA transmissions.
  [Host driver](../../logs/test/iteration-050-soak-128.log)
- Rotation model, seeds 41–48: `tools/secure_rotation_model.py` now
  follows the firmware default and takes `--no-request-sf-start`. Two
  earlier runs of this iteration compiled the model with the
  request-margin start off by mistake and are not used. With the new
  default the delivery window delivered 1.3% fewer samples, EWMA 3.6% and
  Kalman 4.2%, in a model whose Clients move and see blockage. Without
  the request-margin start the changes were neutral or better. The
  `adr_sim.py` blockage reaction fell from 59.2 s to 44.2 s for the
  delivery window and from 81.1 s to 64.2 s for EWMA and Kalman; the
  interference rows are unchanged.
  [Models](../../logs/test/iteration-050-models.log)
- Tests: `test_adr_policy` gained `fresh_session_climbs_after_one_miss`
  and keeps a budget-limited trial until its deadline; tests of
  established sessions set a previous delivery. `test_secure_link` gained
  `returning_client_resumes_its_confirmed_sf_after_an_outage`,
  `strong_client_keeps_sf7_after_a_lost_first_grant` and
  `fresh_client_with_a_thin_margin_climbs_after_one_miss`, with a harness
  flag for a full radio outage of one Client. The stationary case asserts
  every Client of seed 42 within 300 frames (below SF10 without the
  request-margin start). With the one-miss rule removed, the new
  integration test failed with "The fresh Client waited for a second
  miss"; that run's output was not saved.
- Answer on the removed tests (H11): the fixed-roster suites tested a
  scheduler that no longer exists. The shared policy keeps its unit
  tests, the v7 suite now covers the returning, strong and fresh Client
  cases, Grant failures, the SF10 and request-start paths and the soaks.
  Three scenarios remain to port.
- Builds: `pio run -e heltec_wifi_lora_32_V3_secure` and the
  application-only option build returned 0: 463,888 B image, 49,448 B
  static RAM, 451,204 B program flash. The reproducibility check of
  iteration 049 was not repeated. [Builds](../../logs/build/iteration-050-build.log)
- Native: `pio test -e native -v`, run as the fast suites (205/205) and
  `test_secure_link` (36/36), passed 241/241 with zero skipped cases. The
  stationary case printed `sf7=72/0/143,sf8=26/0/232,sf9=22/0/185,sf10=8/0/142`.
  With `ADAPTIVE_LORA_REQUEST_SF_START=0` and the two other SF options on,
  `pio test -e native` passed 241/241. [Native](../../logs/test/iteration-050-native.log) ·
  [SF options](../../logs/test/iteration-050-native-options.log)
- Python: `python -m unittest discover -s tools -p "test_*.py" -v`
  passed 85/85 and `python tools/check_consistency.py` passed.
  [Python](../../logs/test/iteration-050-python.log)
- Several Orca restarts stopped background runs during this iteration;
  every result above comes from a run that completed and was saved.
- Physical: NOT MEASURED.
- Next: B9, B1 and B6 on the bench, then the rest of H11.

## Iteration 051 ERR-095 without the SNR offset, and merge

2026-12-09 WIB. Same branch, on top of iteration 050 (`ed733d0`). Release
`0.3.0-alpha.1`, unreleased. Wire, PHY, NVS and the credential format
are unchanged. Claude worked as the only agent.

- Objective: the owner rejected the iteration 050 trade-off and asked
  for ERR-095 to be fixed without a long-term cost, with no hardcoded
  values, synchronized documents and a merge to `main`.
- Analysis: the request-margin start picks an SF from the
  Request-to-DATA SNR offset, which is uncalibrated. The stationary soak
  and the 24-hour rotation model disagree on that offset, and a session
  that starts above its need stays there until the slower downshift.
  Restricting the start to sessions without a delivery still cost
  2.4–3.8% in the rotation model. A trace of seed 42 without it found a
  third cause of slow convergence: a fresh SF10 Client that lost one SF10
  Grant rolled back to SF7, which had already failed for it, and waited
  six sweeps.
- Fix (ADR-060), `src/app/adr_policy.*`: the request-margin start is
  opt-in again and applies only to a session without a delivery; the
  one-miss climb count is the named parameter `freshMisses`, checked by
  `validAdrParams`; a session without a delivery keeps an SF10 trial
  through losses that the Request margin does not confirm until the
  trial deadline. Algorithm 3 and its figure show the default rules.
- Tests: `fresh_session_keeps_its_sf10_trial_until_the_deadline` is new;
  the SF10 option test marks its sessions as established; the request
  start test checks that a session with a delivery resumes instead. The
  stationary case asserts every Client of seed 42 within 400 frames. The
  opt-in sweep (`ADAPTIVE_LORA_LONG_SOAK`) now runs alone, takes one seed
  per build, and asserts every Client.
- Evidence: the opt-in sweep over seeds 41–44 with the delivery-window
  and Kalman rules delivered every Client within 321 frames (80 min).
  The rotation model over seeds 41–48 changed the deliveries by −0.6%,
  +0.0% and −0.5% against the iteration 049 policy, with a lower mean
  worst gap for the delivery window and EWMA. `adr_sim.py` reproduced the
  iteration 050 values. `tools/secure_rotation_model.py` takes
  `--request-sf-start` again. Out-of-tree drivers used for the traces are
  not part of the evidence.
  [Sweep](../../logs/test/iteration-051-soak-128.log) ·
  [Models](../../logs/test/iteration-051-models.log)
- Builds: `pio run -e heltec_wifi_lora_32_V3_secure` and the
  application-only option build returned 0: 463,888 B image, 49,448 B
  static RAM, 451,204 B program flash.
  [Builds](../../logs/build/iteration-051-build.log)
- Native: `pio test -e native -v`, run as the fast suites (206/206) and
  `test_secure_link` (36/36), passed 242/242 with zero skipped cases. The
  first `test_secure_link` run failed one case that still expected a fresh
  SF10 trial to roll back; it now asserts the ADR-060 behavior. With all
  three SF options, `pio test -e native` passed 242/242.
  [Native](../../logs/test/iteration-051-native.log) ·
  [SF options](../../logs/test/iteration-051-native-options.log)
- Python: `python -m unittest discover -s tools -p "test_*.py" -v`
  passed 85/85 and `python tools/check_consistency.py` passed.
  [Python](../../logs/test/iteration-051-python.log)
- Physical: NOT MEASURED.
- Publication: the owner asked for the merge to `main` in this iteration.
- Next: B9, B1 and B6 on the bench, then the rest of H11.

## Iteration 052 assurance, watchdog start and ADR coverage

2026-12-10 WIB. Branch `claude/052-assurance-and-adr-coverage` from
`main` at `56dfcabb6372b0ea38537318de739397fb013304`. Release
`0.3.0-alpha.1`, unreleased. Wire, PHY, NVS layout and the credential
format are unchanged. Claude worked as the only agent and read the
reading order (AGENTS.md, agent guide, CONTEXT, STATE, REPO_MAP, the solo
role card, VERIFY, the backlog and the latest records) at `56dfcab`.

- Objective: the owner asked for an implementation pass as principal
  engineer: close the highest-priority open host items, keep a
  requirement-to-test trace, a failure-mode review, a technical debt
  register and a readiness matrix with explicit evidence classes, and
  integrate after the quality gates.
- ERR-098 (ADR-061), `src/app/firmware_runtime.cpp`: the failure-mode
  review found by source inspection that the loop watchdog started before
  the radio. With an SX1262 that does not answer, RadioLib 7.8.1 makes up
  to ten detection attempts with 1000 ms waits, longer than the 5 s
  task watchdog with panic of the installed core, so such a board would
  have reset on every boot without a console. The watchdog now starts at
  the end of setup on both paths. `loop_watchdog_starts_after_setup_even_when_the_radio_fails`
  failed against the unfixed source and passes now.
  [Red](../../logs/test/iteration-052-red-watchdog.log)
- H11, `test/test_secure_link`: `gateway_stall_across_a_primary_slot_does_not_train_adr`,
  `lower_sf_trial_expires_without_a_receipt` and
  `outage_during_a_downshift_trial_returns_to_the_previous_sf` (ERR-050,
  ERR-059, ERR-053). The harness gained a DATA SNR for the first Client,
  a Gateway stall from its Grant to the end of that Client's primary
  DATA, and an output recorder. No production defect was found. All
  three passed on the first run.
- `secure_logs_carry_no_payload_or_credential_bytes` checks status,
  configuration, probe, delivery, retry and link-sample output on both
  roles against the fixture keys, the public point and the sample bytes,
  as text and as hex.
- ERR-023 (ADR-062): the native build now compiles
  `PreferencesConfigStorage` against the host stand-in
  `test/support/platform/Preferences.h`, which records each partition
  label and refuses a firmware build.
  `test_firmware_adapter_uses_only_the_dedicated_partition` checks the
  `alora_nvs` label and that a record in the default `nvs` is ignored.
- Mutation check: each new test was run against a source with its rule
  removed and failed, seven runs for the link tests and one for the
  adapter. The sources were restored from `HEAD` after each run.
  [Mutation runs](../../logs/test/iteration-052-mutations.log)
- Assurance: `docs/en/ASSURANCE.md` with 25 traced requirements, the
  readiness of 12 areas, 14 failure modes and 10 debt items. PROGRESS,
  REPO_MAP, VERIFY, the guide, CONTEXT, WRITING, FIRMWARE, the research
  map, the build options page and the changelog point to it or follow the
  watchdog change. The checker checks its links.
- ERR-099: an inline edit script broke a C++ escape, and a stopped
  background run kept running and overlapped later runs in the same
  build folder. Every run from that window was discarded and repeated
  from a clean `.pio/build`.
- Builds: `pio run -e heltec_wifi_lora_32_V3_secure` returned 0:
  463,888 B image, 49,448 B static RAM, 451,204 B program flash, the
  same as iteration 051. The application-only option build returned 0.
  [Builds](../../logs/build/iteration-052-build.log)
- Native: `pio test -e native -v` passed 248/248 with zero skipped
  cases: SF policy 16, NVS store 57, display 5, console 10, radio driver
  73, role record 13, rotation 5, runtime 8, wire v7 40, logger 8,
  SX1262 adapter 13. With all three SF options `pio test -e native`
  passed 248/248.
  [Native](../../logs/test/iteration-052-native.log) ·
  [SF options](../../logs/test/iteration-052-native-options.log)
- Python: `python -m unittest discover -s tools -p "test_*.py" -v`
  passed 85/85 and `python tools/check_consistency.py` passed.
  [Python](../../logs/test/iteration-052-python.log)
- Toolchain: PlatformIO 6.1.19, Espressif32 55.3.311, Arduino ESP32
  3.3.11, RadioLib 7.8.1. Logs replace workstation paths with
  `<WORKSPACE>` and `<USER_HOME>` and trim trailing whitespace.
- Physical: NOT MEASURED. No board was connected.
- Publication: the owner asked for integration into `main` after the
  quality gates.
- Next: B9, B1 and B6 on the bench, including a boot with the radio held
  in reset (ERR-098), then the owner decision of H12.

## Iteration 053 configuration lifecycle and module boundaries

2026-12-10 WIB. Branch `claude/053-config-architecture` from `main` at
`d0e5c6f564ec006d8dcf2a32f2b62ef2cefd786f`. Release `0.3.0-alpha.1`,
unreleased. Wire v7, the PHY modulation, the NVS keys, namespaces and
partition, and the credential format are unchanged. The role record
moves to schema 2 and schema 1 still loads. Claude worked as the only
agent.

- Objective: the owner asked for an architecture and configuration
  modernization: explicit module boundaries, one source for board, RF,
  network, traffic, scheduling, ADR and resource settings, a lifecycle
  for each setting, schema versioning and migration, cross-field
  validation, fail-closed loading, effective-configuration reporting,
  deployment profiles without recompiling, and a generic payload path
  separate from the synthetic bench workload, without changing wire v7.
- Investigation: the include graph showed diagnostics depending on the
  application layer and a config, protocol, config cycle (ERR-100). The
  frequency, TX power and payload ceiling were compile-time constants
  and the workload a build option, so a site change needed a source
  edit. The 32 B payload limit applied to every application sample.
- Step 1, module boundaries (ADR-064, commit `a787c60`):
  `tools/test_architecture.py` checks the layers, cycles, SDK headers and
  the purity of the SF policy. It failed on three edges and one cycle
  before the fix. Payload types moved to
  `src/common/protocol/payload_types.h`, the packet limit became a
  resource constant checked by `secure_wire.h`, and
  `include/payload_config.h` was removed. With the same
  `SOURCE_DATE_EPOCH` the image differs from `main` only in the 32 B ELF
  SHA-256 and the 33 B image digest. The first rebuild failed because
  `oled_status_display.cpp` used `phy::` through a removed include; it
  now includes `radio_config.h`.
  [Red](../../logs/test/iteration-053-red-architecture.log) ·
  [Image comparison](../../logs/build/iteration-053-image-compare.log)
- Step 2, configuration schema 2 (ADR-063, commit `6369025`):
  `include/board_profile.h` holds the pins, SPI clock, TCXO, regulator,
  PA overcurrent limit, the 902–928 MHz band and the −9 to 22 dBm range.
  The role record carries the frequency, TX power, payload ceiling and
  workload with documented units, ranges and defaults; `validateConfig`
  checks every field and the cross-field rules; schema 1 decodes with
  the defaults, a newer schema fails closed, and saves verify the
  readback byte for byte. The radio seam takes the RF settings and the
  adapter refuses values outside the board. The runtime applies the
  ceiling to the schedule and to `submitPayload`, the workload replaces
  the `autoSample` constructor flag, the console sets the new fields, and
  `CONFIG` and `RF_CONFIG` report the effective values and the stored
  schema.
- Step 3, deployment profiles (commit `1c95dbc`):
  `tools/secure_provision.py --profile` writes schema 2 records from a
  JSON profile with no default frequency or power. The checker ties the
  tool's limits to the headers. Golden vectors from an independent
  Python encoding match the C++ encoder and the tool. A test showed that
  a planned reserved-ID check in the tool could never trigger, so it was
  left out.
- Tests added: role record 13 to 21 cases, NVS store 57 to 59, runtime 8
  to 12, console 10 to 11, SX1262 adapter 13 to 14, rotation 5 to 6 with
  every ceiling from 1 to 64 B at each DATA SF over the full registry,
  Python 85 to 94 with the architecture, profile and checker cases.
- ERR-099 status note: a shell here-document turned a regular-expression
  escape into a backspace in the checker. It was repaired and a scan
  found no other control character.
- Builds: `pio run -e heltec_wifi_lora_32_V3_secure` returned 0:
  465,792 B image, 49,512 B static RAM, 453,116 B program flash. Against
  iteration 052 the image grew by 1,904 B, static RAM by 64 B and program
  flash by 1,912 B, for the validation and the reports. The
  application-only option build returned 0.
  [Builds](../../logs/build/iteration-053-build.log)
- Native: `pio test -e native -v` passed 265/265 with zero skipped
  cases: SF policy 16, NVS store 59, display 5, console 11, radio driver
  73, role record 21, rotation 6, runtime 12, wire v7 40, logger 8,
  SX1262 adapter 14. With all three SF options `pio test -e native`
  passed 265/265.
  [Native](../../logs/test/iteration-053-native.log) ·
  [SF options](../../logs/test/iteration-053-native-options.log)
- Python: `python -m unittest discover -s tools -p "test_*.py" -v`
  passed 94/94 and `python tools/check_consistency.py` passed.
  [Python](../../logs/test/iteration-053-python.log)
- Toolchain: PlatformIO 6.1.19, Espressif32 55.3.311, Arduino ESP32
  3.3.11, RadioLib 7.8.1. Logs replace workstation paths with
  `<WORKSPACE>` and `<USER_HOME>` and trim trailing whitespace.
- Physical: NOT MEASURED. No board was connected.
- Publication: the owner asked for integration into `main` after the
  quality gates.
- Next: B9, B1 and B6 on the bench, with `RF_CONFIG` checked on every
  board; then TD11, binding the network profile to the credential
  generation.

## Iteration 054 regional RF profiles and airtime management

2026-12-10 WIB. Worker branch `claude/054-rf-airtime` from `main` at
`feecf136757664459c64d1fd88e6ac7bfa1f1dc3`, head `eb58687`, merged into `claude/054-integration` as
`4bf8da6`. Release `0.3.0-alpha.1`, unreleased. Wire v7 and the PHY
modulation are unchanged. The role record moves to schema 3. A Claude
worker ran the lane under the supervision of this session.

- Objective: the owner's prompt 3, a regulatory-aware radio and airtime
  architecture: verified regional RF profiles, fail-closed transmission,
  an exact airtime engine, accounting of every transmission with
  conservative restart behavior, schedule feasibility, timing and
  coverage analysis and a hardware validation procedure.
- Regional profiles (ADR-065, ERR-101): `include/regional_profiles.h`
  with `ID_920_923` and `US_FCC_15_249` (verified), `US_FCC_15_247_FHSS`
  (refused: hopping) and `EU_868_SRD` (not verified, outside the board
  band); `rf_compliance.*` runs 13 ordered checks; role record schema 3
  adds the profile, revision, antenna gain, feeder loss and band filter;
  schema 1 and 2 records report `rf_profile_missing` and never transmit.
  `tools/regional_profiles.py` carries the source of every limit and the
  checker compares the two tables.
- Supervisor audit of the sources: the `ID_920_923` limits match
  PM Kominfo 2/2023 Lampiran II bagian II nomor 2 and KepMen Kominfo
  05/2024 Lampiran Bab II angka 6 Tabel 1 nomor 2, angka 7 and Bab III
  angka 3 huruf c, read from the official PDFs' page images. The FCC
  values and the derived −1.25 dBm EIRP of 15.249 are consistent with the
  cited sections. ETSI EN 300 220-1, the source of the 1 h window, was
  not reread by the supervisor.
- Airtime (ADR-066): `include/lora_airtime.h` for SF5–SF12, every SX1262
  bandwidth, CR 4/5–4/8, preamble, CRC, header mode and LDRO, equal to
  the revision 2 closed form; `tools/lora_airtime.py` and a RadioLib
  7.8.1 cross-check. `AirtimeAccountant` in `RadioDriver::transmit`,
  frame reservation before each Beacon and Request, a full-window charge
  at boot (3656.25 s under a 1 h duty cycle), `scheduleFeasibility` and
  model capacity tables. `AIRTIME` reports actual, reserved and calendar
  time. ERR-102 records the SF9 control margin gap, left open.
- Documents: `docs/en/RF_PROFILES.md` and its Chinese companion, the
  bench validation procedure with instruments, probe points, captures and
  acceptance criteria in both setup guides, and configuration, protocol,
  build options, assurance and README updates.
- Worker evidence on its branch: firmware and application-only builds
  exit 0; `pio test -e native -v` 289/289 and with every SF option
  289/289; Python 109/109 with the checker passing; red runs for each new
  rule. During the red runs a removed check exposed a division by zero in
  `scheduleFeasibility`, fixed with a guard.
  [Red runs](../../logs/test/iteration-054-rf-airtime-red.log) ·
  [Native](../../logs/test/iteration-054-rf-airtime-native.log) ·
  [Model](../../logs/test/iteration-054-rf-airtime-model.log)
- The worker stopped twice at the account's usage limit. After the second
  stop its runs were complete but four logs were uncommitted; the
  supervisor stopped the worker, trimmed and committed the logs, and
  wrote the records without a worker handoff.
- Physical: NOT MEASURED.
- Next: bench validation of conducted power, EIRP, occupied bandwidth and
  duty cycle under the chosen profile (B10); ERR-102 options.

## Iteration 055 reliability, delivery semantics and integration

2026-12-10 WIB. Worker branch `claude/055-reliability` from `main` at
`cdc5d403f37c954e071b77dbebde6f11c3c48c5c`, head `024f9e3`, merged into `claude/054-integration` as
`6897b22` after iteration 054. Release `0.3.0-alpha.1`, unreleased.
Wire v7 is unchanged. A new NVS namespace, `alora_rst`, holds the reset
history in the default `nvs` partition. A Claude worker ran the lane;
this session supervised and integrated both lanes.

- Objective: the owner's prompt 4, reliability engineering for
  long-running telemetry: explicit delivery semantics, bounded
  application buffering, restart, brownout and radio-fault recovery,
  duplicate suppression, wraparound, fault injection, invariants, resource
  analysis and operations documentation.
- Delivery and application interface (ADR-067): four delivery stages;
  `PayloadPort::Sink` with `REFUSED`, `ACCEPTED`, `PERSISTED` and
  `DUPLICATE`; the ACK means application acceptance, never storage;
  `PayloadQueue` with latest-value, ordered and store-and-forward
  policies, a `RecordStore` interface and overflow counters;
  `RecordFilter` suppresses duplicate records per Client stream.
- Recovery (ADR-068, ERR-104): `RestartGuard` with a two-copy reset
  history in `alora_rst` and a restart hold from the third abnormal reset
  (30 s doubling to 15 min); `RadioSupervisor` with bounded restarts,
  `RADIO_DEGRADED` and a 300 s probe; `HEALTH`, `DELIVERY` and `QUEUE`
  lines; unreachable Clients and `LINK_LOST` reported.
- Tests: `test_delivery`, `test_recovery` and `test_fault_injection`
  (Gateway outage, unreachable Clients, radio stalls, jamming, late
  events, replays, resets, brownouts, a model-based queue test and a
  seeded stress run). A guarded known-gap test reproduces ERR-103: a
  replayed Beacon that a Client missed shifts its calendar. Thirteen
  mutation runs each fail their suite.
  [Mutation runs](../../logs/test/iteration-055-reliability-red-mutations-final.log) ·
  [Known gap](../../logs/test/iteration-055-reliability-known-gap-beacon-replay.log)
- Resource analysis (compile evidence): the default image on the
  worker's branch used 49,848 B RAM and 459,532 B flash; the largest new
  stack frame is `FirmwareRuntime::reportHealth` at 864 B;
  `tools/stack_report.py` reads `-fstack-usage` output. On-board stack
  and heap are NOT MEASURED.
- Documents: `docs/en/OPERATIONS.md` and its Chinese companion with
  limits, health metrics, failure states, invariants, procedures, the
  single-Gateway boundary, flash wear and acceptance criteria.
- Worker evidence on its branch: builds exit 0; native 319/319 with the
  defaults and with every SF option; Python 97/97 with the checker
  passing. Two native runs were cut by an application restart and
  repeated; their logs are kept. The worker stopped twice at the usage
  limit; the supervisor committed its last page edits and logs.
- Integration: three conflicts, in `multiclient_link.cpp` (the Gateway
  reviews reachability before the airtime check, so a deferred frame never
  counts against a Client), `firmware_runtime.cpp` (status reports the
  airtime line and then the health line) and `test_runtime` (more loop
  passes for the longer status block). The link-pair and recovery
  fixtures received the test installation, because records without a
  profile no longer transmit. A radio restart keeps the airtime
  accountant. OPERATIONS now states the airtime wait after a reset under
  a duty-cycle profile, and `ERR-NEW-1` became ERR-103. All 301 fast
  native cases passed before the full matrix.
- Builds: `pio run -e heltec_wifi_lora_32_V3_secure` returned 0:
  480,000 B image, 52,272 B static RAM, 466,796 B program flash. The
  application-only build returned 0.
  [Builds](../../logs/build/iteration-055-integration-build.log)
- Native: `pio test -e native -v` passed 343/343 cases with none
  skipped: SF policy 16, airtime 6, NVS store 60, delivery 25, display
  5, fault injection 10, console 12, radio driver 79, recovery 19, role
  record 26, rotation 8, runtime 13, wire v7 42, logger 8, SX1262
  adapter 14. With every SF option `pio test -e native` passed 343/343.
  A comment in `test_fault_injection` changed from the placeholder to
  ERR-103 while the default run was past that suite; the option run
  compiled it.
  [Native](../../logs/test/iteration-055-integration-native.log) ·
  [SF options](../../logs/test/iteration-055-integration-native-options.log)
- Python: `python -m unittest discover -s tools -p "test_*.py" -v`
  passed 112/112: checker 34, provisioning and installer 24, capture 15,
  capture join 5, frame model 8, ADR shadow 7, airtime model 6, module
  layers 4, reproducible build 4, stack report 3, ADR simulator 2.
  `python tools/check_consistency.py` passed with 0 errors.
  [Python](../../logs/test/iteration-055-integration-python.log)
- Toolchain: PlatformIO 6.1.19, Espressif32 55.3.311, Arduino ESP32
  3.3.11, RadioLib 7.8.1. Logs replace workstation paths with
  `<WORKSPACE>` and `<USER_HOME>`.
- Physical: NOT MEASURED. No board was connected.
- Publication: the owner asked for one integrated, tracked result on
  `main` while away.
- Next: B10 and B11 on the bench, the ERR-103 Beacon freshness rule
  (H14), and the ERR-102 control coverage options (H15).

## Iteration 056 schedule revision 3, Beacon lattice and Request SF

2026-12-10 WIB. Branch `claude/056-schedule-security` from `main` at
`fae8c6cf4fa238fecb42db49e333c3ba2c101b01`. Release `0.3.0-alpha.1`, unreleased. Wire v7 bytes are
unchanged; schedule revision 3 replaces revision 2. Claude worked as the
only agent.

- Objective: the owner asked why ERR-102 and ERR-103 were still open and
  ordered both fixed, together with a security iteration (057).
- Beacon lattice (ADR-069, ERR-103), commit `05bd02c`: frame N of a
  Gateway session belongs to the lattice point first + (N − 1) × 15 s and
  the frame ID advances at every lattice point, also for an airtime
  deferral or an infeasible group. The Gateway signs the Beacon 220 ms
  ahead (`sealBeacon`) and starts it within 60 ms of the lattice point;
  signing that overruns the window counts as `cryptoLate` and skips the
  frame. A Client accepts a Beacon of its current or confirmed session
  only if it starts within 80 ms plus 100 ppm of the gap of the predicted
  lattice point (`beaconOnLattice`), checked before the signature. An
  anchor expires after an hour without an accepted Beacon. Requests to an
  unconfirmed session back off from 1 to 16 periods (`SESS HOLD`).
- Request SF (ADR-070, ERR-102): `requestSfFor`, a Request SF flag in bit 7
  of the Beacon's byte limit, `Roster::requestStart` and
  `Roster::grantStart`; the Gateway listens to each Request slot at its SF
  (`controlPhaseSf`). A position without a valid Request in two of its
  turns gets an SF10 Request slot, held for eight turns once a Request
  arrives there (`REQUEST_SF`). A first design started an SF10 trial in
  the SF policy instead; it changed the downshift-after-outage case and
  interacted with the session backoff, so the SF policy stays unchanged.
- Model and documents: `tools/model_multiclient.py` uses the per-position
  Request SF. Only the SF10 budget row changes, 12.666 s to 12.994 s, and
  under `ID_920_923` one registered Client is served every 450 s instead of
  400 s at 32 B. Both protocol pages gain the lattice equation; the
  checker expects nine equation blocks. Algorithms 1 and 2 were rendered
  with MiKTeX pdfTeX 4.18 and the documented `pdftoppm` commands; the
  Algorithm 3 page rendered byte-identical to the stored PNG.
- Tests: the guarded known-gap test became
  `missed_beacon_replay_moves_the_request_at_most_by_the_tolerance` (6 s,
  1 s, just beyond the bound, and 30 ms), with
  `replayed_old_session_beacons_back_off_the_client` and
  `beacon_anchor_expires_after_an_hour_without_beacons`. The stress run
  replays Beacons of the current session; the soak checks the lattice of
  every Beacon and the SF of every Request and loses a Request below a
  Client's SF floor. New Request SF tests in `test_rotation` and
  `test_secure_link`. Harness changes: the secure-link `Network` stops
  before the frame start work, and three tests follow the lattice.
- Errors: the stress run found ERR-105 (a replayed Beacon of an older
  session elicits a Request) once it replayed Beacons; the first ESP32
  build failed on `return {}` (ERR-106).
  [Lattice run](../../logs/test/iteration-056-beacon-lattice-native.log)
- Builds: `pio run -e heltec_wifi_lora_32_V3_secure` returned 0:
  482,544 B image, 52,784 B static RAM, 469,232 B program flash, against
  iteration 055 +2,544 B, +512 B and +2,436 B. The application-only build
  returned 0.
  [Builds](../../logs/build/iteration-056-build.log)
- Native: `pio test -e native -v` passed 350/350 cases with none
  skipped: SF policy 16, airtime 6, NVS store 60, delivery 25, display 5,
  fault injection 13, console 12, radio driver 79, recovery 19, role
  record 26, rotation 10, runtime 13, wire v7 44, logger 8, SX1262 adapter
  14. With every SF option `pio test -e native` passed 350/350. The
  secure-link suite took between 7 and 15 min across runs of the same
  code; the duration follows the host load and is not evidence.
  [Native](../../logs/test/iteration-056-native.log) ·
  [SF options](../../logs/test/iteration-056-native-options.log)
- Python: `python -m unittest discover -s tools -p "test_*.py" -v`
  passed 112/112 after three model tests took the SF10 Request values;
  `python tools/check_consistency.py` passed with 0 errors.
  [Python](../../logs/test/iteration-056-python.log)
- Toolchain: PlatformIO 6.1.19, Espressif32 55.3.311, Arduino ESP32
  3.3.11, Xtensa GCC 14.2.0+20260121, RadioLib 7.8.1; native tests built
  by MinGW GCC 6.3.0. Logs replace workstation paths with `<WORKSPACE>`
  and `<USER_HOME>`.
- Physical: NOT MEASURED. No board was connected. The 100 ppm drift bound,
  Beacon launch timing and SF10 Request reception are bench items (B10).
- Publication: pull request open for the owner's review, because it
  changes `AGENTS.md` and `docs/agents/`.
- Next: iteration 057, the security engineering iteration, starting with
  an ordered Gateway session identity for ERR-105 (H16).

## Iteration 057 threat model and security engineering

2026-12-10 WIB. Branch `claude/056-schedule-security` after iteration 056
(`823c2ba`). Release `0.3.0-alpha.1`, unreleased, wire v7, schedule
revision 3. A new namespace, `alora_ses`, joins `alora_nvs`. Claude worked
as the only agent.

- Objective: the owner's prompt 5, a threat-model-driven security
  iteration over the whole trust lifecycle, with remediation, tests,
  documentation and no irreversible hardware action.
- Review: the cryptographic core already used deterministic ECDSA
  (`mbedtls_ecdsa_sign_det_ext`), a CTR-DRBG seeded once per boot with no
  run-time reseed, per-exchange CCM keys, HKDF labels per purpose and
  zeroized derived keys; Client keys are independent random values. The
  findings were ERR-105 (open since 056), the unpinned platform (ERR-107)
  and core dumps to plaintext flash (ERR-108). The installed SDK's
  `soc_caps.h` and `sdkconfig` show the ESP32-S3 support for Secure Boot
  v2 (RSA-3072, 3 key digests), XTS-AES-128/256 flash encryption, HMAC
  and DS peripherals and JTAG controls, all disabled in this build. GitHub
  private vulnerability reporting is disabled on the repository.
- Session order (ADR-071, ERR-105): the Gateway numbers its sessions in
  `alora_ses/gateway` before its first Beacon and fails closed when it
  cannot save; a Client saves its highest confirmed session in
  `alora_ses/floor` and refuses older sessions before the signature check.
  The stress run now replays every earlier packet.
- Credential lifecycle (ADR-072): `generation.json` with lineage,
  revocations and image digests; `--previous`, `--reinstate` and
  `--gateway-session-floor`; installer checks for digests, lineage and
  revoked positions with explicit overrides. `SECURE_PROFILE` reports
  `generation`, `session` and `session_floor`.
- Baseline (ADR-073): an entropy check before the DRBG seed; RFC 6979 and
  RFC 4231 known-answer tests, whose vectors were checked against an
  independent Python implementation and pyca/cryptography 51.0.0; the
  `test_fuzz` suite (200,000 frames, 24,000 envelopes, 100,000 role
  records, 60,000 console lines, 6,000 credential records, seeded); the
  platform pinned to the pioarduino 55.03.311 release URL, which resolves
  to the installed package.
- Documents: `SECURITY.md` (policy, reporting, supported versions,
  dependency inventory), [threat model](THREAT_MODEL.md) (assets,
  boundaries, attackers, objectives, assumptions, lifecycle, SR1–SR15,
  platform table, residual risks) and the secure deployment checklist in
  both languages. Setup guides, configuration, protocol pages, contract,
  firmware rules, state, backlog, assurance, progress and changelog follow.
- Builds: `pio run -e heltec_wifi_lora_32_V3_secure` returned 0 with
  `PLATFORM: Espressif 32 (55.3.311)` from the pinned URL: 483,408 B
  image, 52,792 B static RAM, 470,060 B program flash, against iteration
  056 +864 B, +8 B and +828 B. The application-only build returned 0.
  [Builds](../../logs/build/iteration-057-build.log)
- Native: `pio test -e native -v` passed 361/361 cases with none
  skipped: SF policy 16, airtime 6, NVS store 60, delivery 25, display 5,
  fault injection 14, fuzz 5, console 12, radio driver 79, recovery 19,
  role record 26, rotation 10, runtime 13, wire v7 49, logger 8, SX1262
  adapter 14. With every SF option `pio test -e native` passed 361/361.
  [Native](../../logs/test/iteration-057-native.log) ·
  [SF options](../../logs/test/iteration-057-native-options.log)
- Python: `python -m unittest discover -s tools -p "test_*.py" -v`
  passed 119/119: checker 34, provisioning and installer 31, capture 15,
  capture join 5, frame model 8, ADR shadow 7, airtime model 6, module
  layers 4, reproducible build 4, stack report 3, ADR simulator 2.
  `python tools/check_consistency.py` passed with 0 errors.
  [Python](../../logs/test/iteration-057-python.log)
- Toolchain: PlatformIO 6.1.19, pioarduino platform 55.03.311, Arduino
  ESP32 3.3.11, ESP-IDF libraries 5.5.5, Mbed TLS 3.6.6, Xtensa GCC
  14.2.0+20260121, RadioLib 7.8.1; native tests built by MinGW GCC 6.3.0.
- Physical: NOT MEASURED. No board was connected and no eFuse, debug or
  credential state of any board was changed.
- Publication: the pull request with iterations 056 and 057 stays open
  for the owner's review, because it changes `AGENTS.md` and
  `docs/agents/`.
- Next: B12 security acceptance on the boards, H17 sanitizer run, and the
  owner's decisions on private vulnerability reporting and H12/H18.

## Iteration 058 freshness-aware group selection

2026-12-10 WIB. Branch `claude/058-freshness-scheduling` from `origin/main`
(`722d95e`). Release `0.3.0-alpha.1`, unreleased, wire v7, schedule
revision 4. Claude worked as the only agent.

- Objective: the owner's research prompt, a defensible scheduling
  contribution for the single-radio, authenticated Gateway, implemented,
  tested, documented and benchmarked against the current scheduler, with
  failed hypotheses kept.
- Literature: TS-LoRa, FREE, RTPL, LoRaHART, TS-VP-LoRa, ATS-LoRa, Blind
  ADR, Adelantado et al., and the age-of-information work of Kadota et al.,
  Hsu et al., Tripathi and Modiano, Jiang, Chiariotti et al.,
  Liyanaarachchi et al., Kosta et al., Whittle and Papadimitriou and
  Tsitsiklis; each title, author list, venue and DOI was checked against
  its Crossref record. An earlier recollection of the TS-LoRa author list
  was wrong and was corrected from the record. The joint
  reliability-freshness-deadline-fairness-regulation optimizer of the
  prompt was narrowed to hypothesis H1; adaptive superframe sizing was
  rejected. [Freshness scheduling](../research/FRESHNESS_SCHEDULING.md)
- Algorithm (ADR-075): `src/common/protocol/freshness_scheduler.{h,cpp}`
  with the rule enum and build option `ADAPTIVE_LORA_SCHEDULER`,
  `PositionHistory`, the estimator, the index, `resolveRequestSfs`,
  `packInOrder` and `selectFreshness`. `MulticlientLink::nextGroup`
  dispatches on the rule, updates the history at each turn, valid Request
  and accepted DATA, and clears it with a new session. Schedule revision 4
  Clients accept any increasing set of registered IDs. `SCHEDULE_CONFIG`
  reports `scheduler=`. The rotation stays the default.
- ERR-109: the first end-to-end run showed the rotation's fast Clients
  above twice their period 100 % of the time although they were polled
  every 75 s. `PayloadPort::replace` and a commit flag from the admitting
  Beacon to the end of the turn let a `LATEST_VALUE` queue put its newest
  value in the port. New test `latest_value_refreshes_the_uncommitted_sample`;
  the queue's reference model now replaces too.
- Development failures: the first `test_scheduler` run failed two
  assertions. An estimate test compared a fresh position's prior rate with
  a busy position's learned rate, which the prior does not promise; it now
  compares with the idle position and checks the pending probability. The
  round-robin test expected every gap to equal the sweep; the first gaps
  depend on when a position was first polled, so it now checks the gaps
  after turn 200 and the revisit bound for the transient, and prints the
  last irregular turn (90). A printf with a literal newline broke the
  build of the test once. The Xtensa toolchain again rejected `return {}`
  for a `Roster` in the new selector (as in ERR-106); it now returns
  `Roster{}`.
- Research loop (ERR-110): grid v1 with seven policies showed that the
  first estimator starved rarely polled positions under saturation. A
  single-seed trial that guarded only positions without idle polls changed
  little; clamping the inversion gap at the rotation sweep fixed it. A
  single-seed trial that dropped the delivery factor did not help and was
  kept only as an ablation flag (`deliveryWeights`). Grid v2 added
  `FR_NO_GUARD`, which reproduces all 54 grid v1 summaries of the first
  estimator exactly.
- Model: `tools/freshness_model.{cpp,py}` link the production selectors,
  `reservationUs()`, airtime equations, `retryMask()`, the ADR-070 boost
  and the `AirtimeAccountant`. `python tools/freshness_model.py --seeds 1-10
  --raw .pio/iter058/grid2/raw.csv --summary .pio/iter058/grid2/summary.csv`
  ran 4,320 runs in 10 min 16 s; the files were copied to `logs/test/`,
  and `--from-raw` with `--report` reproduced the summary byte for byte
  and wrote the report. Against the rotation, over 48 scenarios: lower
  mean normalized age in 46, each with a paired 95 % interval below zero;
  lower time above 2T in 42; lower worst Client in 43; largest revisit gap
  0.594 of the bound. Regret of the mean against the best of eight
  policies: freshness 5.7 % at most, rotation 39.8 %, Max-Age 408.0 %.
  Negative results: no gain under light Poisson load; a worse worst
  Client with 128 Clients, mixed SFs and log-uniform periods (27.2 against
  19.5); under `ID_920_923` about eleven frames per hour for any rule.
  [Report](../../logs/test/iteration-058-freshness-report.txt)
- End to end over the production state machines (`test_scheduler`):
  normalized age 0.655 and 0.658 against 0.843 and 0.842 for the rotation,
  fast Clients above 2T 0.000 against 0.351 and 0.356. With the
  replacement disabled for one ablation run, the rotation gave 1.243 and
  1.142 with 1.000 above 2T; the source was restored before every other
  run. [Log](../../logs/test/iteration-058-scheduler-delivery.log) ·
  [Ablation](../../logs/test/iteration-058-scheduler-one-behind-ablation.log)
- Documents: the research page with the verified literature table, model,
  problem, algorithm, revisit bound, results and failures; ADR-075 in both
  languages; ERR-109 and ERR-110; protocol, build option, setup, security,
  threat model, deployment, progress, assurance, repository map,
  references, state and backlog (B13, H19, H20); Algorithm 1 in the LaTeX
  source and its re-rendered PNG; the checker pins schedule revision 4
  and `scheduler=ROTATION` and now checks the links of the research page
  and the reference list.
- Builds: `pio run -e heltec_wifi_lora_32_V3_secure` first failed: the
  Xtensa toolchain rejected `return {}` for a `Roster` in
  `freshness_scheduler.cpp` (ERR-106 again); that output was not kept.
  After the fix it returned 0: 488,960 B image, 56,896 B static RAM,
  475,536 B program flash, against iteration 057 +5,552 B, +4,104 B and
  +5,476 B; the position history is 4,096 B of the RAM. The
  application-only build and the `ADAPTIVE_LORA_SCHEDULER=1` build, each
  in its own build directory, returned 0 with the same sizes; their
  images differ from the default image in 115 and 87 bytes.
  [Builds](../../logs/build/iteration-058-build.log)
- Native: `pio test -e native -v` passed 369/369 cases with none
  skipped: SF policy 16, airtime 6, NVS store 60, delivery 26, display 5,
  fault injection 14, fuzz 5, console 12, radio driver 79, recovery 19,
  role record 26, rotation 10, runtime 13, scheduler 7, wire v7 49,
  logger 8, SX1262 adapter 14. With every SF option `pio test -e native`
  passed 369/369.
  [Native](../../logs/test/iteration-058-native.log) ·
  [SF options](../../logs/test/iteration-058-native-options.log)
- Python: `python -m unittest discover -s tools -p "test_*.py" -v`
  passed 123/123: checker 34, provisioning and installer 31, capture 15,
  capture join 5, frame model 8, ADR shadow 7, airtime model 6, freshness
  model 4, module layers 4, reproducible build 4, stack report 3, ADR
  simulator 2. The first run failed two checker tests: the checker's test
  tree made no placeholders for `.csv` and `.txt` logs, so links to the
  model outputs looked broken; the tree now includes both suffixes.
  `python tools/check_consistency.py` passed with 0 errors.
  [Python](../../logs/test/iteration-058-python.log)
- Toolchain: PlatformIO 6.1.19, pioarduino platform 55.03.311, Arduino
  ESP32 3.3.11, Mbed TLS 3.6.6, Xtensa GCC 14.2.0+20260121, RadioLib
  7.8.1; native tests and the model built by MinGW GCC 6.3.0; pdfLaTeX
  from MiKTeX and Poppler `pdftoppm` for the algorithm figure.
- Physical: NOT MEASURED. No board was connected.
- Publication: the pull request stays open for the owner's review,
  because it changes `docs/agents/`.
- Next: B13 on the boards; H19 control-plane airtime; H20 the SF10
  boost for idle positions.

## Iteration 058 review and revision

2026-12-11 WIB. Same branch, after commit `173ec88` (PR #32). This entry
corrects the entry above; that entry stays as written.

- Review: a Codex worker in its own worktree reviewed `173ec88` read-only
  against `722d95e`, with five fixed checks, and reported to this session.
  Every finding was reproduced here before a change. Findings: (1) the
  sample was committed at the admitting Beacon, so a turn that ended
  without a Request (deadline miss, session or airtime hold, failed
  Request TX, no DATA sent) kept the old sample across every later
  Beacon, because `acceptBeacon` cleared and set the flag in one call;
  (2) `PayloadQueue::pump` could replace a sample another submitter had
  put in the port and count its own acknowledged sample as superseded;
  (3) `packInOrder` accepted a non-permutation order; (4) a Beacon that
  missed its launch still counted as a turn, so the revisit bound did not
  hold for sent frames; (5) ten published numbers were wrong or
  mis-scoped: the revisit ratio came from seed means and the model bound
  was `R + N`, the duty frame-rate range, the unguarded worst-Client
  example, Max-Age "best" under saturation, a ratio paired with a regret,
  the ablations' losses, the cost term's claimed benefit, the light-load
  poll gaps, the handoff "halves" and the selection-time maximum. Roster
  acceptance and the model's information use passed.
- Fixes: the sample is committed when its Request goes out, and the
  Client checks its size against the roster limit before the Request; the
  queue replaces only its own unfinished sample (`finishedSerial`);
  `packInOrder` returns no group for a non-permutation; a turn and the
  position history now advance when the Gateway sees its Beacon complete
  on air; the model's bound is `R + N − 1` and the report takes the
  largest single-run ratio. New tests
  `latest_value_refreshes_after_a_turn_without_a_request` and
  `latest_value_never_replaces_another_submitters_sample` fail with their
  fix reverted (checked once each); `packInOrder` cases joined
  `freshness_groups_always_fit_and_are_canonical`.
- Cost divisor (H2): the counts behind the review's finding showed that
  the index without the slot-cost divisor had a lower mean in 33 of 48
  scenarios (8 beyond the interval, 1 the other way) and a lower worst
  Client in 38 (grid v2, seeds 1–10). A validation grid on seeds 11–20
  with the same code gave 31 (6, 0) and 35, and the divisor was removed
  (`airtimeNormalized = false`); the variant stays as the `FR_COST`
  ablation. [Validation](../../logs/test/iteration-058-freshness-validation-report.txt)
- Final grid: `python tools/freshness_model.py --seeds 1-20 --raw
  .pio/iter058/final/raw.csv --summary .pio/iter058/final/summary.csv
  --report .pio/iter058/final/report.txt`, 8,640 runs in about 32 min
  beside the native suite; Orca restarted during the run and both runs
  continued. The outputs were copied to `logs/test/` as
  `iteration-058-freshness-final-*`, and `tools/freshness_analysis.py`
  wrote every quoted number to `iteration-058-freshness-final-analysis.txt`.
  Against the rotation: mean lower in 46 of 48 scenarios, all beyond the
  interval, in both seed halves; significantly higher in 2 (16 Clients,
  Poisson, no duty: +1.2 % and +2.0 %); worst Client lower in 45; time
  above 2T lower in 44; largest single-run revisit ratio 22/31, none above
  the bound in 1,080 runs. Regret of the mean at most 4.7 % (rotation
  39.9 %, Max-Age 422.1 %). The worst-Client loss with 128 Clients,
  log-uniform periods and mixed SFs is gone (18.81 → 16.95). Max-Age has
  a lower mean in 15 of the 16 deep-duty scenarios, by at most 3.0 %.
  [Report](../../logs/test/iteration-058-freshness-final-report.txt)
- Selection time: `python tools/freshness_model.py --bench 2000` on a
  quiet host, each input selected 100 times per timed block because the
  host clock ticks in milliseconds: mean 12.5, 44.2 and 82.6 µs, maximum
  25.5, 72.8 and 152.6 µs for 16, 64 and 128 positions. The first bench
  version timed single calls and reported 0 µs medians; it was replaced.
  [Bench](../../logs/test/iteration-058-selection-bench.log)
- Earlier evidence kept as written: grid v1 summary
  (`iteration-058-freshness-v1-summary.csv`), grid v2
  (`iteration-058-freshness-{raw,summary}.csv`, `-report.txt`), the
  validation grid and the first native, Python, build and end-to-end
  logs. New runs have new file names.
- Matrix: `pio test -e native -v` passed 371/371 with none skipped
  (delivery 28, scheduler 7, the other suites as above), and 371/371 with
  every SF option. End to end: freshness 0.654 and 0.671 against 0.843
  and 0.842, fast Clients above 2T 0.000 against 0.351 and 0.356; with
  the replacement disabled for one ablation run, the rotation gave 1.243
  and 1.142 (1.000 above 2T) and the freshness rule 0.711 and 0.790
  (0.115 and 0.305), and `src/app/payload_queue.cpp` was restored and
  checked. `pio run -e heltec_wifi_lora_32_V3_secure` returned 0:
  489,136 B image, 56,896 B static RAM, 475,712 B program flash. The
  application-only and `ADAPTIVE_LORA_SCHEDULER=1` builds first failed
  inside the matrix script because `cmd` did not accept the quoted path
  from `sh`; run from PowerShell they returned 0 with the same sizes, and
  their images differ from the default in 123 and 95 bytes. `python -m
  unittest discover -s tools -p "test_*.py" -v` passed 123/123 (the
  matrix run failed two checker tests only because the review logs were
  not yet copied), and `python tools/check_consistency.py` passed with 0
  errors.
  [Native](../../logs/test/iteration-058-review-native.log) ·
  [SF options](../../logs/test/iteration-058-review-native-options.log) ·
  [Ablation](../../logs/test/iteration-058-review-one-behind-ablation.log) ·
  [Builds](../../logs/build/iteration-058-review-build.log) ·
  [Python](../../logs/test/iteration-058-review-python.log)
- Documents: the research page (contribution, H2 rejected, algorithm
  without the divisor, seed protocol, final results, failure analysis
  with the review), ADR-075, ERR-109 and ERR-110 in place for this
  unmerged iteration, protocol, build options, progress, assurance,
  state, repository map and changelog.
- Agents: Claude solo, with one Codex reviewer worker (read-only, its own
  worktree). The owner allowed up to three Codex workers.

## Iteration 058 second review

2026-12-11 WIB. Same branch, after commit `0cc274b`. This entry corrects
the review entry above; both earlier entries stay as written.

- Review: the Codex worker of the first review could not be reopened
  after an Orca restart, so the follow-up ran as a retry in the same
  worktree, read-only, against `0cc274b`. It verified the commit at
  Request transmission, the queue's serial check, the `packInOrder`
  permutation check, the Beacon-completion turn and the counts behind the
  cost-divisor decision.
- Findings and fixes: (1) LOW: when a Request and Grant succeeded but no
  DATA left the Client, both last-feedback exits entered WAIT without
  clearing the commit, so a fitting newer value waited until the next
  Beacon, and a lower ceiling in that Beacon could drop the old value
  first; both exits now clear it. (2) The mixed-SF light-load loss is
  1.9 %, not 2.0 % (the entry above says +2.0 %). (3) The revisit result
  named the ratio closest to the bound as the largest gap; the page now
  gives both, 22 of 31 and 154 of 259. (4) The grid's largest selection
  times were scoped to the freshness rule; the page now gives both scopes
  and does not use them. (5) The guard cost is 1.1 % at one decimal, not
  1.2 %.
- Matrix after the fix: `pio test -e native -v` passed 371/371 with none
  skipped, and 371/371 with every SF option; the end-to-end rows are
  unchanged (freshness 0.654 and 0.671, rotation 0.843 and 0.842; with the
  replacement disabled for the ablation run 1.243 and 1.142 against 0.711
  and 0.790, and `src/app/payload_queue.cpp` was restored and checked).
  The default build returned 0: 489,152 B image, 56,896 B static RAM,
  475,728 B program flash; the application-only and
  `ADAPTIVE_LORA_SCHEDULER=1` builds, run from PowerShell, returned 0
  with the same sizes and images that differ from the default in 127 and
  98 bytes. `python -m unittest discover -s tools -p "test_*.py" -v`
  passed 123/123 and `python tools/check_consistency.py` passed with 0
  errors.
  [Native](../../logs/test/iteration-058-review2-native.log) ·
  [SF options](../../logs/test/iteration-058-review2-native-options.log) ·
  [Ablation](../../logs/test/iteration-058-review2-one-behind-ablation.log) ·
  [Builds](../../logs/build/iteration-058-review2-build.log) ·
  [Python](../../logs/test/iteration-058-review2-python.log)

## Iteration 059 experiment framework and evaluation

2026-12-11 WIB. Branch `claude/059-experiment-framework` from
`claude/058-freshness-scheduling` (`a127358`, PR #32 still open), so the
two pull requests stack. Release `0.3.0-alpha.1`, unreleased, wire v7,
schedule revision 4; no production source changed in this iteration.
Claude supervised; three Codex workers (`gpt-6.2-sol`, effort max) each
had one lane and one worktree.

- Objective: the owner's prompt for a publication-grade experimental
  framework with matched baselines, broad sweeps, paired statistics,
  ablations, separated calibration and evaluation, separated evidence
  classes, manifests, figures and a claim-to-evidence matrix, executed.
- Contract first: `docs/research/experiments/CONTRACT.md` (commit
  `f0592cd`) fixed the evidence classes, file ownership, engine command
  line, scenario keys, policies, output columns, statistical protocol and
  toolchain facts before any worker started (ADR-076).
- Worker E (engine) delivered `tools/experiments/engine/` and its tests;
  audited (owned paths only, tests rerun, real smoke through the runner)
  and merged. Worker F (framework) delivered the runner, configs,
  statistics, figures and claims; the audit found ALOHA paired with
  adaptive SF policies (the engine exits 2), a 95,040-run scheduling cap
  and a dirty flag that counted untracked files, which F fixed. Worker E
  then reviewed F read-only and found that a changed plan could reuse an
  output directory, that bursty traffic without its inputs passed the
  validator, and that resume refused an equivalent compiler path; the
  Codex usage limit stopped E mid-review, and the supervisor fixed the
  three findings and finished the review (t quantiles for df 1–200 and
  Wilcoxon exact and normal p-values agree with scipy to 4e-11). Worker H
  (host) stopped on the same limit after its full run finished; the
  supervisor wrote its logs from the completed output, parsed them,
  checked every serial token of the procedures against the source, and
  committed and merged the lane.
- First sweeps: 43,610 MODEL runs in about 25 min. The investigation of
  the duty-cycle rows found that the engine simulated a 0.1 % budget the
  firmware refuses at start (ERR-111); the engine now writes `feasible`,
  refused networks are not compared, and all plans were rerun (25 min
  18 s). A supervisor contrast tool had counted the refused scenario too
  and was fixed.
- Results (MODEL, HOST_SM): see the [results page](../research/EXPERIMENT_RESULTS.md)
  and the [summary](../../logs/test/iteration-059-results-summary.txt).
  The freshness rule is lower than the rotation in 16 of 17 feasible
  scheduling scenarios with each of three SF groups and in all SF-policy,
  robustness and validation scenarios; higher under a 10 % model duty
  budget (H21). `MAX_NORM_AGE` with provisioned periods is lower in 9 of
  17 (H22); `ALOHA` is lower in the four duty-limited scenarios (H19).
  HOST_SM: lower normalized age and higher app delivery in every scenario
  except 30 % control loss, where the age interval includes zero.
- Evidence kept: run rows, statistics, aggregates and manifests of all
  five plans, gzip-compressed with a fixed timestamp, in
  `logs/test/iteration-059-experiments/` (18 MB); 18 curated figures in
  `docs/research/figures/experiments/` (2.0 MB); the HOST_SM logs, CSV
  and summary; the worker test and dry-run logs.
- Matrix: `pio test -e native -v` passed 374/374 with none skipped
  (the new `test_experiments` smoke adds 3), and 374/374 with every SF
  option. `pio run -e heltec_wifi_lora_32_V3_secure` returned 0 with
  56,896 B static RAM and 475,728 B program flash, unchanged from
  iteration 058 because no production source changed; the option builds
  were not repeated for the same reason. `python -m unittest discover -s
  tools -p "test_*.py" -v` passed 165 of 167 with 2 skipped (matplotlib
  and scipy are not installed in the project Python); the first run
  failed two checker tests because the checker's test tree made no
  placeholders for `.gz` and `.json` evidence, now added.
  `python tools/check_consistency.py` passed with 0 errors. The full
  HOST_SM set ran once in Worker H's worktree (6/6, 50 min 47 s).
  [Native](../../logs/test/iteration-059-native.log) ·
  [SF options](../../logs/test/iteration-059-native-options.log) ·
  [Build](../../logs/build/iteration-059-build.log) ·
  [Python](../../logs/test/iteration-059-python.log) ·
  [Host](../../logs/test/iteration-059-host-full.log)
- Physical: NOT MEASURED. No board was connected.
- Publication: the pull request stays open for the owner's review,
  stacked on PR #32, because it changes `docs/agents/`.
- Next: merge PR #32 and this iteration, then the queued CI and release
  quality gate task; H21, H22, H19 and B13.

## Iteration 060 CI and release quality gates

2026-12-11 WIB. Branch `claude/060-ci-quality-gates` from
`claude/059-experiment-framework` (`1c22e25`, PR #33 still open), so the
three pull requests stack. Release `0.3.0-alpha.1`, unreleased, wire v7,
schedule revision 4, role record schema 3 and NVS layout unchanged.
Claude worked solo: the owner's queued prompt allowed Codex workers, but
the Codex usage limit had stopped them in iteration 059.

- Objective: the owner's queued request for real, independently enforced
  CI and release gates, pinned toolchains, fast pull request checks and
  heavier scheduled suites, ported historical regressions, adversarial
  tests with stronger oracles, release artifacts with an SBOM and
  provenance, and remote runs with recorded IDs (ADR-077).
- Workflows: `.github/workflows/ci.yml` (16 jobs on every pull request
  and push to `main`), `nightly.yml` (sanitized and long soaks, HOST_SM
  experiments, 15 min fuzzing per target, calibration plan, reproducible
  rebuild, OSV query) and `release.yml` (verification, reproducible
  build, manifest, CycloneDX SBOM, checksums, deployment notes; for a tag
  only, a provenance attestation and a prerelease in a separate job that
  alone may write). A pull request that changes the nightly or release
  machinery runs that workflow too. `dependabot.yml` updates the action
  pins monthly. [CI](CI.md)
- `tools/ci/`: pin and inventory checks, firmware budget report,
  release manifest and SBOM, hash-locked requirements with their
  generator, OSV query, pinned Mbed TLS download, cppcheck and
  reproducible build scripts, and three libFuzzer targets (frame codec
  with the roster and plan readers, role record, console) with a seed
  writer and a replay driver. `tools/test_ci_tools.py` has 17 cases.
- Ported and new tests: `test_frame_codec` (18 cases) ports the
  `v0.2.0-alpha.7` codec suite to wire v7 with hand-written golden bytes.
  Before it, only the `RESERVED` refusal class was asserted anywhere.
  `test_model_check` (4 cases) explores every sequence of up to seven
  queue and port operations for five queue configurations (392,157
  sequences) with contract invariants. Removing the `committed_` check in
  `PayloadPort::replace` or the serial check in `PayloadQueue::pump`
  fails it with a seven-step counterexample, and two decoder mutations
  fail `test_frame_codec`; all mutations were reverted. Source-level
  bounded model checkers (CBMC, ESBMC) were evaluated and not adopted.
- Findings: ERR-112 (secure deployment guides stated schedule version 3;
  checker rule added), ERR-113 (unguarded index in `Plan::retrySpan` and
  70 uninitialized-member findings from cppcheck 2.22.0), ERR-114
  (PlatformIO Core 6.1.19 pulls Starlette with ten advisories; CI pins
  6.2.0), ERR-115 (the first two remote runs failed the Python job and
  dependency review), ERR-116 (images embedded the build machine's paths;
  prefix maps added). Firmware sources now build with `-Wall -Wextra
  -Werror` in `build_src_flags`, which `PLATFORMIO_BUILD_SRC_FLAGS` option
  builds keep.
- Remote runs on PR #34: CI 48682069556 on `b97376a` (14 of 16 jobs,
  ERR-115), 48683388500 on `5ab819d` (15 of 16, ERR-115), 48684149892 on
  `3eb85c0` (cancelled by the next push), 48684367998 on `66892f5` (all
  16 passed, dependency review skipped by design); Release 48684368549
  on `66892f5` passed verification and packaging, publish skipped on a
  pull request; its reproducible build gave identical images twice
  (`firmware.bin` e02dfecc…, `bootloader.bin` 73bd425e…,
  `partitions.bin` ce5fbd97…). The sanitizer job ran 347 cases under ASan
  and UBSan. Nightly 48684368135 on `66892f5` passed six of seven jobs:
  the 128-Client soak under ASan and UBSan, the HOST_SM experiments,
  15 min of fuzzing per target, the calibration plan, the reproducible
  rebuild and the OSV query. The long soak failed (ERR-117, OPEN): 17 of
  2,048 Client runs with an SF10 floor never delivered within 400
  frames. A bisect over four commits places the change in iteration 056.
  The runs of the final commit are listed in the pull request.
- Local matrix (PlatformIO 6.1.19 on Windows): `pio test -e native -v`
  passed 396/396 and 396/396 with every SF option, none skipped.
  `pio run -e heltec_wifi_lora_32_V3_secure` returned 0 with 56,896 B
  static RAM and 475,740 B flash before the prefix maps and 475,564 B
  after (488,992 B image); the application-only build returned 0.
  `python -m unittest discover -s tools -p "test_*.py" -v` passed 184 of
  186 with 2 skipped (matplotlib and scipy are not in the project
  Python; CI installs them). `python tools/check_consistency.py` passed
  with 0 errors. A first local Python run failed two checker tests
  because the error entries were appended while it ran and STATE was not
  yet updated; the rerun after the STATE update passed.
  [Native](../../logs/test/iteration-060-native.log) ·
  [SF options](../../logs/test/iteration-060-native-options.log) ·
  [Build](../../logs/build/iteration-060-build.log) ·
  [Python](../../logs/test/iteration-060-python.log) ·
  [CI runs](../../logs/test/iteration-060-ci-runs.txt)
- Workstation paths and the user name were replaced with placeholders in
  the saved logs.
- Physical: NOT MEASURED. No board was connected, and no workflow touches
  hardware.
- Owner decision on ERR-117: how an SF10-floor Client should reach its
  first delivery sooner (a fresh-session SF10 trial after a boosted
  Request, the unobserved receive windows, or both), with an ADR.
- Owner decisions: required status checks or a ruleset for `main`, and
  the repository's dependency graph, are repository settings and were not
  changed (H23). PlatformIO Core 6.2.0 on the workstations (ERR-114).
- Publication: PR #34 stays open for the owner's review, stacked on #33,
  because it changes `docs/agents/`.
- Next: ERR-117 (H24) after the owner's choice; merge PR #32, #33 and
  #34 in order; the owner's settings above; H23; then H21, H22, H19 and
  B13.
- Final commit `199a60e`: CI 48702929954 passed all 16 jobs (dependency
  review skipped by design) and Release 48702930120 passed verification
  and packaging. Its image matched a workstation build of the same tree
  and epoch in every loadable section; only the ELF digest in the
  application descriptor differed (ERR-116 status note). Nightly
  48702929948 on the same commit again passed six of seven jobs and
  failed the long soak with the same 17 waiting Client runs (ERR-117).

## Iteration 061 SF10 first delivery under a full registry

2026-12-11 WIB. Branch `claude/060-ci-quality-gates` (PR #34), on top of
iteration 060, so the fix runs through the nightly and release workflows
of that pull request. Release `0.3.0-alpha.1`, unreleased, wire v7,
schedule revision 4, NVS layout unchanged. Claude worked solo.

- Objective: the owner ordered every open finding fixed before the
  release-readiness review; ERR-117 was the last one.
- Diagnosis: a bisect over four commits placed the change in iteration
  056. A diagnostic build (not committed) counted the Gateway's readiness
  checks before each DATA slot: 31 of 32 unobserved windows had no check,
  because the soak stalls a node's loop by design. The exclusions are
  correct; the long climb was the cause.
  [Diagnosis](../../logs/test/iteration-061-unobserved-diagnosis.txt)
- Change (ADR-078): `startAdrFromBoostedRequest` in `src/app/adr_policy.*`,
  called by `MulticlientLink::gatewayRequest` for a Request that only a
  boosted SF10 slot carried, and by the MODEL engine at the same point.
  Sessions with a delivery are unchanged.
- Documents: the Gateway listing now states the rule and the boost after
  two silent turns (ERR-118: since 056 it described an SF10 trial the
  firmware did not start and a boost in every second turn); the stored
  figures reproduced byte for byte before the edit, and only the Gateway
  page changed. The adaptation section of both protocol pages, and a note
  on the results page that the iteration 059 numbers predate ADR-078.
- Tests: `boosted_request_starts_a_fresh_session_at_sf10`
  (`test_adr_policy`) and `fresh_client_heard_in_a_boosted_slot_skips_the_climb`
  (`test_secure_link`): the boosted Client now delivers in its fourth
  frame with one DATA attempt.
- Long soak, every seed in its own build directory: 16 of 16 seed and
  rule runs passed, no Client waited, latest SF10 first delivery frame
  297, latest SF9 first delivery frame 310 (before: 17 Client runs never
  delivered). [Long soak](../../logs/test/iteration-061-long-soak.log)
- Matrix: `pio test -e native -v` passed 398/398. With every SF option
  397 of 398 cases passed: `long_randomized_stress_keeps_every_invariant` failed, Client 2
  missing Beacons for 110 periods with eight records left after the drain;
  the same run passed at `9b24dfd`. Iteration 062 lane S investigates it
  before the release gates. `pio run -e heltec_wifi_lora_32_V3_secure` returned 0 with
  56,896 B static RAM and 475,664 B program flash (489,088 B image); the
  application-only build returned 0 with 475,664 B flash.
  [Native](../../logs/test/iteration-061-native.log) ·
  [SF options](../../logs/test/iteration-061-native-options.log) ·
  [Build](../../logs/build/iteration-061-build.log)
- Publication: PR #32 was merged by the owner at `173ec88`, before the
  iteration 058 review fixes (`0cc274b`, `a127358`, `7b899f9`); those reach
  `main` through PR #33.
- Physical: NOT MEASURED.
- Next: iteration 062, the release-readiness review with three Codex
  workers, after PR #33 and #34 merge.

## Iteration 062 release-readiness review

2026-12-11 WIB. Branch `claude/060-ci-quality-gates` (PR #34), on top of
iteration 061. Release `0.3.0-alpha.1`, unreleased, wire v7, schedule
revision 4, NVS layout unchanged. Claude supervised three Codex workers
(`gpt-6.2-sol`, effort max) and took over every lane when the Codex
usage limit and its content notices stopped them.

- Objective: the owner's queued release-readiness review: challenge the
  implementation and the claims, verify from a clean clone, fix every
  actionable defect, and give each release gate its evidence.
- Lanes: S (source audit) traced the SF-option stress failure and was
  stopped twice by a model content notice on the Beacon acceptance topic;
  O (clean-room onboarding) and R (research) stopped at the usage limit.
  Orca restarts lost all three once and zeroed two lane branch refs
  during a fast-forward; the supervisor restored them from `ORIG_HEAD`
  and the reflog. The supervisor audited and merged lane O's operator
  procedures (17 pages in both languages, flags and NVS keys checked
  against the source) and lane R's freshness page edits; lane R's
  unfinished plan rerun and lane S's trace hooks were not merged.
- ERR-119 (ADR-079): a reset Client could anchor on a stale copy of its
  floor's session and be locked out for up to an hour, or send a Request
  on the stale calendar. An earlier live frame now replaces an
  unconfirmed anchor, and a replaced anchor or the first Beacon of the
  floor's session after a reset only anchors the Client. A first,
  wider rule broke ERR-103 tests, and a general one-frame hold broke 17
  secure-link tests and the first-sweep capacity; both were withdrawn.
  The stress test now draws its fault schedule from its own stream.
  [Red run](../../logs/test/iteration-062-red-stale-anchor.log)
- Research replay: `tools/experiments/replay.py` unpacks recorded
  evidence; the iteration 059 summary regenerates byte for byte
  (`test_experiment_replay.py`). [Replay](../../logs/test/iteration-062-replay-059.log)
- Matrix: `pio test -e native -v` passed 399/399 in CI run 48731990506 and locally (secure link 50/50, every other suite 349/349); with every SF
  option the SF-option shards passed in the same CI run, and the SF-option fault suite 15/15 locally. Long soak, every seed in its own build:
  16 of 16 seed and rule runs passed, no Client waited, latest SF10 first delivery frame 297. `pio run -e heltec_wifi_lora_32_V3_secure` returned 0 with
  56,896 B static RAM and 475,664 (iteration 061; ADR-079 changes only Client Beacon handling, rebuilt in CI) B flash; the application-only
  build returned 0. `python -m unittest discover -s tools -p "test_*.py"`
  passed 186 of 188 with 2 skipped (matplotlib and scipy are not in the project Python; CI runs them); `python tools/check_consistency.py` passed.
  An Orca restart stopped the local full native and build matrix; the
  remote CI run on `02bfb0c` (all 16 jobs, ASan and UBSan, six option
  builds) is the evidence for those, with the local suite runs above.
  [Long soak](../../logs/test/iteration-062-long-soak.log) ·
  [Python](../../logs/test/iteration-062-python.log)
- Release gates: [release readiness](RELEASE_READINESS.md). Verdict
  SOFTWARE VERIFIED, HARDWARE VALIDATION PENDING; gates 3 and 6 open,
  gate 7 not started.
- Physical: NOT MEASURED.
- Next: owner decisions on required checks and a release tag; the plan
  rerun (H25); bench items B10 and B13 when boards are available.

## Iteration 063 rotation cursor after a missed Beacon

2026-12-11 WIB. Branch `claude/063-rotation-cursor` from `main`
`135412f`. Release `0.3.0-alpha.1`, unreleased, wire v7, schedule
revision 4, NVS layout unchanged. Claude worked solo.

- Objective: the nightly HOST_SM failure on `main` ("A position missed
  its bounded revisit" in `timing_uncertainty`).
- ERR-120: a Beacon that missed its seal or launch window had already
  moved the rotation cursor, so its group lost a turn. With ADR-078 more
  Clients reached SF10 in `timing_120ms`, seed 1000, the groups shrank to
  one Client and the lost turn broke the revisit bound. The cursor now
  moves where the Gateway counts the turn, once the Beacon completed on
  air, as ADR-075 and the model engine already did. The 059 HOST_SM
  120 ms timing rows ran with the defect; the results and claims pages
  carry a correction and claim 059-host is PARTIAL until the rerun (H25).
  [Red run](../../logs/test/iteration-063-red-rotation-cursor.log)
- Matrix: `pio test -e native` passed 400/400 locally.
  HOST_SM with the fix: `mixed_reporting`, `control_loss`, `data_loss`
  and `restart_recovery` passed before the 90 min job limit stopped the
  full run inside `timing_uncertainty`; a rerun limited to the timing
  scenario by a local, uncommitted filter passed all 80 runs (8, 24, 40
  and 120 ms, seeds 1000–1009, both rules). `temporary_blockage` and the
  long soak run in the nightly job.
  [HOST_SM partial](../../logs/test/iteration-063-hostsm-partial.log) ·
  [HOST_SM timing](../../logs/test/iteration-063-hostsm-timing.log)
  `pio run -e heltec_wifi_lora_32_V3_secure` returned 0 with 56,896 B
  static RAM and 475,976 B flash. `python -m unittest discover -s tools
  -p "test_*.py"` passed 186 of 188 with 2 skipped (matplotlib and scipy
  are not in the project Python); `python tools/check_consistency.py`
  and `python -m tools.experiments.claims --check` passed.
  [Native](../../logs/test/iteration-063-native.log) ·
  [Build](../../logs/build/iteration-063-build.log)
- Physical: NOT MEASURED.
- Next: the plan and HOST_SM rerun (H25); owner decisions on required
  checks and a release tag.

## Iteration 064 rerun, duty pricing and bench acceptance

2026-12-11 WIB. Branch `claude/064-integration` from `main` `fc69a87`,
merging the lane branches `codex/064-rerun`, `codex/064-duty-index` and
`codex/064-bench-acceptance`. Release `0.3.0-alpha.1`, unreleased, wire
v7, schedule revision 4, NVS layout unchanged. Claude supervised three
Codex workers (`gpt-6.2-sol`, effort medium); all three stopped at the
Codex usage limit, and Claude finished, audited and integrated each
lane.

- Nightly 48760123068 on `fc69a87` passed every job, including the full
  HOST_SM suite and the long soak, which confirms ERR-120.
- Lane A (H25): the five preregistered 059 plans reran unchanged
  (43,630 MODEL runs) and the HOST_SM suite ran 240 runs with every
  oracle holding (2 h 33 min). The freshness rule still beat the
  rotation in 16 of 17 feasible scheduling scenarios; the provisioned-
  period ranking against `MAX_NORM_AGE` and `EDF_DEADLINE` shifted with
  the ADR-078 SF behavior. Both summaries regenerate byte for byte
  (`test_experiment_replay.py`). The HOST_SM rotation baseline regressed
  (ERR-121, open); claim 059-host stays PARTIAL. The worker's raw HOST_SM
  transcript mixed an ASCII header with UTF-16 text; the supervisor
  converted it to UTF-8 before parsing.
  [Results](../research/EXPERIMENT_RESULTS.md#iteration-064-rerun)
- Lane B (H21, ADR-080): two opt-in Gateway duty pricing policies under
  `ADAPTIVE_LORA_GATEWAY_DUTY_PRICING`, each with a plan preregistered
  before its run. The squared-age ratio lowered normalized age against
  freshness at 10 % and 1 % duty but not against the rotation at 10 %;
  the linear variant raised it. Neither was promoted. Its native run was
  cut by the usage limit; the supervisor reran it (402/402).
  [Duty pricing](../research/FRESHNESS_SCHEDULING.md#gateway-duty-pricing-iteration-064)
- Lane C (gate 6): `tools/bench_acceptance.py` scores a captured run
  per criterion as PASS, FAIL or NOT MEASURED from HOST fixtures made by
  the production logger, and fails on each injected fault; the bench
  runbook gives the procedure for B4, B11 and B13 in both languages.
  Its push failed on a DNS error before the usage limit; the supervisor
  pushed it after review.
- Matrix on the integrated tree: `pio test -e native` passed 405/405
  locally. [Native](../../logs/test/iteration-064-native.log)
  The lane runs: default, freshness and duty-pricing builds returned 0;
  the Python suite passed 200 of 202 with 2 skipped on the integrated
  tree (matplotlib and scipy are not in the project Python).
- Physical: NOT MEASURED. Gate 6 stays NOT PASSED.
- Next: H26 (ERR-121), then a HOST_SM rerun of the rotation baseline.

## Iteration 065 idle Clients keep their SF

2026-12-11 WIB. Branch `claude/065-boosted-request-snr` from `main`
`6e24ca6`. Release `0.3.0-alpha.1`, unreleased, wire v7, schedule
revision 4, NVS layout unchanged. Claude worked solo on H26 while the
Codex usage limit held.

- ERR-121 (ADR-081): a Client that only had no sample got the boosted
  SF10 Request slot, and its session started an SF10 trial. A boosted
  Request whose SNR clears the SF9 floor by the down margin (−8.5 dB with
  the provisional table) now keeps the session's SF; below it, or without
  an SNR, the ADR-078 trial is unchanged. The model engine passes the
  same SNR. `idle_client_with_a_strong_request_keeps_its_sf` failed
  before the fix (SF10, not SF7).
  [Red run](../../logs/test/iteration-065-red-idle-boost.log)
- First negative result: the fix alone left HOST_SM unchanged, because
  the fake radio delivered no radio metrics. `LinkPair::snrDb` now lets
  a harness report an SNR with every packet; the HOST_SM experiments use
  5 dB for their lossless links. With metrics, mixed reporting returned
  to the 059 numbers (rotation age 0.783, delivery 0.634, 108.0 DATA per
  run; before the fix 1.068, 0.454 and 78.9).
  [Before](../../logs/test/iteration-065-hostsm-mixed-before.log) ·
  [After](../../logs/test/iteration-065-hostsm-mixed-after.log)
- Gateway listing and figure updated (`adaptive-algorithm.tex`, Gateway
  PNG re-rendered with `pdflatex` and `pdftoppm -r 288`).
- Matrix: `pio test -e native` passed 407/407 locally before the harness
  option; the suites it touches (experiments, bench acceptance, SF
  policy) passed 24/24 after it. The full HOST_SM suite and the long soak
  run in the nightly job after the merge.
- Physical: NOT MEASURED. The −8.5 dB threshold inherits the provisional
  SNR table.
- Next: the full HOST_SM rerun with the fix and the claim 059-host
  status; bench items when boards are available.

## Iteration 066 security, audit and partial lanes

2026-12-12 WIB. Branch `claude/066-integration` from `main` `b352003`,
merging `codex/066-audit` (lane D), which stacks on `codex/066-security`
(lane C). Release `0.3.0-alpha.1`, unreleased, wire v7, schedule revision
4, NVS layout and partition table unchanged. Claude supervised up to nine
Codex workers (`gpt-6.2-sol`, effort medium). A stale login stopped one
session, the 5 h usage limit stopped all of them once, and the Codex
workspace then ran out of credits at about 05:00 WIB, an external
blocker. Only lanes C and D finished; the others stay on their branches.

- Lane C (ERR-108, ADR-082; H23): linker wrappers suppress SDK core dumps
  and a linker script fails the build if the dump storage code links;
  libFuzzer targets for the secure envelope and the credential loader
  ran 601 s each without a finding; Unity is pinned to 2.6.1. Both
  firmware builds returned 0 (54,056 B RAM, 465,104 B flash).
- Lane D (audit): ERR-122 (a failed radio reinitialization kept the
  driver initialized), ERR-123 (a timing-dependent capture test and a
  byte-order-mark build log), the native platform pinned to 1.2.1, CI
  timeouts and release gates measured against hosted runs, and a
  contribution-to-evidence table in ALGORITHM_TRACEABILITY.md.
- Lane evidence: native 407/407 with the defaults and with every SF
  option, Python 204/204 on Linux, both firmware builds, actionlint,
  `check_consistency.py` and `claims --check` returned 0.
  [Native](../../logs/test/iteration-066-audit-native-green.log) ·
  [Python](../../logs/test/iteration-066-audit-python-final.log)
- Not integrated, on their branches: lane A `codex/066-evidence` (rerun
  after ADR-081, unfinished), lane B `codex/066-turns` (aired-turn
  bookkeeping done; the H20 idle exemption failed its preregistered host
  gate), lane E `codex/066-control-airtime` (H19 model plans), lane F
  `codex/066-profile-binding` (H13), and lanes G, J and K with no push.
  Each needs a worker report and an audit before it merges.
- Physical: NOT MEASURED.
- Next: refill the Codex workspace credits, finish and integrate lanes
  A, B, E, F, G, J and K.

## Iteration 067 Shots 1–9 reconciliation

2026-12-12 WIB. One lead performed the implementation and self-review
on `gedxxe/claude-reconcile-shots-1` from fetched main
`e0449f07266d289fd6cd2cc2d995a03e9aff22f2`. Read the agent guide in
order, role card, verification and writing guides, relevant operation,
RF, research and security pages, owner decisions, latest record entries
and source at that baseline. Firmware `0.3.0-alpha.1`, wire v7, schedule
4, schema 3 and the partition map remain in use.

- PRs #32–#38 are merged. PR #7 was open at intake and its exact head
  `75a99df` is already an ancestor of main through later integration.
  Remote C and D landed in #38. The previous unpushed integration
  `42a156a` incorporated lanes A, B, F, G, J and K. Recovered that
  ancestry at `4ca8d26`. Left the prior live checkout, its local edits
  and its job logs in place.
- B fixes missed Beacon opportunities (ERR-124). The H20 exemption
  missed the first-delivery bound under seed 42 with MARGIN_KALMAN and
  stays out of firmware. J fixes refunded TX history and reviews the
  regional profile bounds. F adds AL08. K adds bounded application
  output with diagnostics separated. A supplies the historical 066
  MODEL and HOST_SM archive. G compares larger schedules in a MODEL
  and leaves the 15 s firmware calendar in use.
- E's alternative feedback did not pass promotion. Retained the
  exact model branch and archived its 3,500 run summaries, statistics
  and manifest. The experimental implementation remains on its
  source branch. The 062 source checkout retains uncommitted trace
  hooks and failure logs. Its useful production correction reached
  main as ADR-079. The 062 research and onboarding checkouts and the
  three 064 branches retain their original evidence.
  [H19](../research/FRESHNESS_SCHEDULING.md#signed-feedback-candidates)
- Remediation `f033f6163550e883bf9cf886d22837422c40b8c0` settles
  airtime for incomplete timestamps and early timeout IRQs, validates
  installed roles before writes, prevents migration replacing a
  generation, validates queue sizes and restored identities, and
  handles ALORA1 sequence wrap. The release workflow requires CI and
  Nightly for the exact main commit before packaging.
- Reference tips and their merge bases were recorded locally and in the
  [ref ledger](../../logs/test/iteration-067-refs.tsv). The intake fetch
  pruned one stale remote-tracking pointer, `origin/pr-34-merge`. PR #34
  retains its merged objects and published main history. No local
  branch or GitHub branch deletion was used at intake. Active, unique,
  uncertain and historical material was retained.
- Fresh Windows checkout of the remediation code used Python 3.11.7,
  PlatformIO Core 6.2.0, Espressif32 55.3.311, Arduino 3.3.11,
  RadioLib 7.8.1 and hash-checked Mbed TLS 3.6.6. The default ESP32
  build returned 0 (54,120 B RAM, 466,072 B flash, 479,616 B image).
  Python discovery returned 0, 222 passes and one RadioLib source
  skip during dependency installation. The RadioLib cross-check has
  its own command after building. New logs replace local paths and
  trim trailing whitespace. Recovered historical logs retain their
  original bytes, including their original trailing whitespace.
  [Build](../../logs/build/iteration-067-default.log) ·
  [App-only](../../logs/build/iteration-067-app-only.log) ·
  [Python](../../logs/test/iteration-067-python.log) ·
  [Focused tools](../../logs/test/iteration-067-focused-tools.log)
- Disk inventory counted 1,204,499,441 bytes of working-tree material,
  5,643,890,462 bytes under checkout-local `.pio` directories and
  1,025,518,787 bytes of output and artifact directories. One registered
  temporary checkout disappeared during inventory. Shared Git objects
  used about 70 MiB. GitHub separately reported 5,562,146,849 bytes of
  Actions caches and 558,221,365 bytes of unexpired artifacts. Preserve
  shared toolchains and scientific evidence. A refined inspection counted
  971,134,002 B of identified native and firmware build outputs and
  350,715,448 B of checkout dependencies across the worktrees. The
  clean Windows verification environment was 316,408,551 B. The shared
  PlatformIO packages and cache accounted for about 9.1 GB and 13.1 GB
  separately and remain in use.
- The two Windows native configurations each passed 422/422 with exit
  0 at `f033f61`. The focused airtime suite passed 6/6 after RadioLib
  7.8.1 was installed. Reproduced the accounting, migration and importer
  failures on the recovered baseline. Self-review found a second
  application log event for acknowledged duplicates. At `9eca768`,
  ERR-130 preserves the ACK and logs only the first accepted record.
  The targeted runtime suite passed 16/16 after a red run.
  [Native](../../logs/test/iteration-067-native.log) ·
  [SF options](../../logs/test/iteration-067-native-sf.log) ·
  [Red baseline](../../logs/test/iteration-067-red-integration-regressions.log) ·
  [Runtime regression](../../logs/test/iteration-067-runtime-duplicate.log)
- PR #39 at head `56a38c37e4c498208fe35a1b12e0d34617d77708` tested
  merge object `d7a437e2fd202c47f4ec44079fe27c1954127ace`. CI
  48918837775 passed 16 jobs and skipped dependency review. Release
  48918837718 passed verification and packaging. The downloaded
  package checksum check returned 0. Attestation and publish skipped
  on PR. Nightly 48918837796 passed all 11 jobs. The 400-frame long
  soak delivered at all 2,048 Client runs, latest first delivery
  frame 391. Hosted HOST_SM completed all 240 runs. The 15 min fuzz
  jobs ran for all five targets. Earlier document failures and
  superseded runs are recorded in ERR-129. The final source adds ERR-130
  and schedules the eight stationary seeds as separate jobs.
  [CI](https://github.com/gedxxe/Adaptive-LoRa/actions/runs/48918837775) ·
  [Nightly](https://github.com/gedxxe/Adaptive-LoRa/actions/runs/48918837796) ·
  [Long soak](../../logs/test/iteration-067-long-soak.log) ·
  [Release](https://github.com/gedxxe/Adaptive-LoRa/actions/runs/48918837718)
- The five 067 MODEL plans returned 0 at `b5c13d2`. They retain all
  43,940 runs, the inputs, seeds, precision stops and paired statistics.
  Replay reproduces the summary. HOST_SM runs and paired summaries are
  archived from the GitHub artifact and also replay. The source changes
  after these runs touch runtime record diagnostics, documentation,
  test replay and workflow scheduling.
  [MODEL and HOST_SM](../research/EXPERIMENT_RESULTS.md#iteration-067-integrated-model)
- Physical acceptance NOT MEASURED. Retain the bench pair requirements
  and the owner approvals for RF profile, release tag and settings.
  Next, record the first scheduled Nightly run. On the bench, measure
  matched Request and DATA SNR, clock drift and retune time.
  [Readiness](RELEASE_READINESS.md) · [Shot matrix](ASSURANCE.md#shot-reconciliation)

Post-merge record for iteration 067, 2026-12-12 WIB.

- Final source `9eca768` built on Windows in both default and application-only
  configurations with exit 0. Each used 54,120 B static RAM and 466,076 B
  program flash. `pio test -e native -v` returned 0 with 423/423 cases
  in each of the default and all-SF-option configurations. Clean Windows
  Python discovery returned 0 with 225 passes and zero skips at `b2618f2`.
  [Default](../../logs/build/iteration-067-final-default.log) ·
  [App-only](../../logs/build/iteration-067-final-app-only.log) ·
  [Native](../../logs/test/iteration-067-final-native.log) ·
  [SF options](../../logs/test/iteration-067-final-native-sf.log) ·
  [Python](../../logs/test/iteration-067-final-python.log)
- Final PR #39 head `b2618f26a28e0b18a6645a4b39eaa23acc844698` tested
  merge object `d085582ba1c30282eeece4eb02828b4c17aa4192`. CI passed
  16 jobs. Nightly passed all 18, including 240 HOST_SM runs, eight
  long-soak jobs with two ADR rules each and five 900 s fuzz jobs.
  Release passed verification and packaging. The downloaded file
  checksums matched. Dependency review and release publication
  skipped as configured. The lead completed a self-review.
  [CI](https://github.com/gedxxe/Adaptive-LoRa/actions/runs/48922143550) ·
  [Nightly](https://github.com/gedxxe/Adaptive-LoRa/actions/runs/48922143755) ·
  [Release](https://github.com/gedxxe/Adaptive-LoRa/actions/runs/48922143568)
- PR #39 merged normally at `9d0af32aae6a37a86eb8142ef27d942db2ef919c`.
  Both parents and the resulting tree matched the reviewed candidate.
  The main push CI passed 16 jobs and skipped dependency review.
  The separate exact-commit Nightly is a manual dispatch. The scheduled
  run query returned no results at inspection.
  [Main CI](https://github.com/gedxxe/Adaptive-LoRa/actions/runs/48924166857) ·
  [Main Nightly](https://github.com/gedxxe/Adaptive-LoRa/actions/runs/48924194148)
- PR #7 was closed because both commits are ancestors of main. PR #40
  closed as superseded. Its published source and unique older records
  remain at `codex/066-integration` tip `7da245286e0594e04600857486790c64b65c0c3d`.
- The cleanup preview and checked allowlist covered two inactive
  PlatformIO `.pio/build/native` directories. Each went from 8,125,856 B
  of compiler and linker outputs to 0 B. Total removed 16,251,712 B.
  Rebuild the outputs with `pio test -e native -v` on the retained
  `codex/066-capacity` and `codex/066-control-airtime` commits.
  Shared packages, corpora, worktrees, authored refs and experiment
  evidence were retained. The initial stale tracking pointer in the
  intake record remains the only ref removed.

## Iteration 068 duty-limited operating mode

2026-12-12 WIB. Branch `claude/068-duty-mode` from `main` `363a411`,
merging `codex/068-duty-mode`. Release `0.3.0-alpha.1`, unreleased, wire
v7, schedule revision 4, NVS layout unchanged. One Codex worker
(`gpt-6.2-sol`, effort medium) under Claude's supervision.

- Objective (H19): whether a hybrid mode keeps the scheduled design's
  guarantees and approaches ALOHA's age under a binding Gateway duty
  budget. The MODEL rerun reproduced the 128-Client 1 % weakness
  (normalized age 53.07 for freshness, 2.34 for ALOHA).
- First preregistered plan (2,700 runs): a signed contention window and
  a fixed checkpoint calendar. The fixed calendar reached 0.96 at 128
  Clients and 1 % with default loss and cleared the numerical gates, but
  it has no receipt-driven SF policy, so it is a MODEL benchmark only.
- Second preregistered plan (3,300 runs): an adaptive calendar with
  signed per-position SF and authenticated intent. At 128 Clients with
  added control loss it missed the two-times-ALOHA age ceiling at both
  budgets, and at 10 % also the worst-Client gate. Neither candidate
  advances to a wire-change ADR; the scheduled firmware mode stays.
  [Duty-limited mode](../research/DUTY_LIMITED_MODE.md)
- Lane checks: the Python suite, `check_consistency.py`, `claims --check`
  and the native suites returned 0; no firmware or wire change.
- Physical: NOT MEASURED.
- Next: a shorter SF10 intent reservation and challenge sweep that keeps
  confirmation and delivery semantics (H19).

## Iteration 069 field trial readiness

2026-12-12 WIB. Branch `codex/069-field-ready` from
`91e0e25d7bc58b9a8b45e5e69829e6e50466b923`. Reviewed the agent reading
order, the operation and RF guides, the latest 15 entries of each
engineering record, and the production paths and test seams at that
commit. Firmware 0.3.0-alpha.1, wire v7, revision 4, PHY and flash records
retain their formats.

- ERR-131. Pinned RadioLib accepts separate IRQ status and DIO1 masks.
  Retain HEADER_VALID for integrity classification and leave it out of
  the DIO1 mask. The adapter red test expected 0x262 and observed 0x272.
  RX_DONE and terminal error edges can now latch the completion time.
- ERR-132 and ERR-133. Native regressions detected missing credential,
  RF and radio fault labels, missing Client SF policy and missing active
  Gateway airtime indication. Both roles now show AIR WAIT, including
  a packet refusal, and their boot and status lines report SF policy.
- ERR-134, ADR-088. The driver red test observed 66,816 µs charged on
  an ambiguous TX start. Reserve 2,000,000 µs until the latest plausible
  hardware timeout, including across reinitialization.
- Windows ESP32 builds for the default and application-only configurations
  both returned 0. Both reported 54,120 B of static RAM and 466,896 B of
  program flash. The focused native cases passed 39/39 for the adapter,
  runtime and display and 87/87 for RadioDriver. The consistency and
  claims checks returned 0. PlatformIO 6.1.19, Python 3.11.7,
  GCC 6.3.0, Arduino ESP32 3.3.11 and RadioLib 7.8.1.
  [Default](../../logs/build/iteration-069-firmware-default.log) ·
  [Application only](../../logs/build/iteration-069-firmware-app-only.log) ·
  [Consistency and claims](../../logs/test/iteration-069-consistency-claims.log)
- The project Python suite returned 0 with 225 tests and zero skips.
  Optional SciPy and Matplotlib were installed in an isolated temporary
  target for the suite. The shared penv's existing Click version mismatch
  was reported by `pip check`. No shared packages were changed.
  [Python transcript](../../logs/test/iteration-069-python.log)
- `pio test -e native -v` returned 0 in both configurations, each with
  428/428 cases across 22 suites. The second run used
  `ADAPTIVE_LORA_REQUEST_SF_START=1`, `ADAPTIVE_LORA_EARLY_DOWNSHIFT=1`
  and `ADAPTIVE_LORA_SF10_RETRY=1`. Both runs passed the guard and timer
  rollover cases. In the stationary seed 42 host soak all 128 Clients
  delivered by frame 216 with default SF options and 227 with all three
  options. The transcripts mask local paths and fixture generation tags.
  [Default](../../logs/test/iteration-069-native-default.log) ·
  [SF options](../../logs/test/iteration-069-native-sf.log)
- The bilingual [field trial](FIELD_TRIAL.md) covers pair delivery,
  expansion to four and eight Clients, recovery and firmware rollback.
  Host generation and lineage checks exercised 1, 4 and 8 Clients.
  The join and scorer ran on the HOST rotation fixture. Serial upload,
  NVS readback, provisioned startup, delivery and TX/RX probes require
  hardware. [Command transcript](../../logs/test/iteration-069-field-kit.log)
- Review scope included NVS role and credential load, regional admission,
  SPI and BUSY error paths, DIO1 timestamping, watchdog recovery, slot
  budgets, 32-bit microsecond wrap, 64-bit uptime and session renewal
  before frame counter reuse, UART and OLED servicing, Client queue and
  Gateway metadata output. The reboot settle uses modular 32-bit time.
  The radio and lattice use 64-bit monotonic microseconds. No additional
  defect was reproduced in the queue, record output or counter code.
- Hardware evidence remains NOT MEASURED for this iteration. Earlier
  Gateway signing samples were 121.595 ms and 121.653 ms. Native checks
  exercise signing at 121.595 ms and the 200 ms allowance, with a 300 ms
  verification delay. The 20 ms retune lead, 80 ms receive half-window,
  10 ms OLED step budget and 100 ppm relative drift are provisional.
  Client verify time, ECC stack and heap margin, BUSY and SPI, DIO1 edge
  latency, retune, turnaround, UART and OLED steps, flash writes, drift,
  power, emissions, coverage and fault recovery need the board fixture.
  Whether the first confirmed Grant's session-floor write consumes the
  remaining DATA preparation margin needs a combined flash and radio trace.
- Next. The owner decides B8. Run the pair on the authorized fixture,
  save both boot and delivery streams, then measure B3/B10 and run
  the reset and expansion checks. M0–M2 physical acceptance remains
  IN PROGRESS.

## Iteration 070 firmware and evidence audit

2026-12-12 WIB. One agent, SOLO, on `codex/070-firmware-audit` from
`e814b9df43d484af1229d0c24063dd91e824a22f`. The fetched main and
initial clean checkout agreed. The named patch was not found in the
workspace, neighboring workspaces, Downloads, Desktop or temporary
directory. The audit used the production source. No remote changes.

- Reading order at the base commit: AGENTS, guide, context, state,
  repository map, SOLO, verification, selected firmware, configuration,
  bench and research references, recent records, changed source and tests.
  Git tracks 1,635 paths at the base, including 60 in `src`, 6 in
  `include`, 41 in `test`, 127 in `tools`, 5 under `.github` and
  1,294 historical paths in `logs`. The repository map separates active
  code, build alternatives, seams, models, fixtures and archives.
- Read the SX1262 adapter and DIO1 callback, the single SET_TX caller and
  airtime accountant, role and credential admission, NVS readback,
  runtime recovery and selected Beacon through retry transitions. Native
  tests exercise production code using fake radio, clock and storage.
  Arduino pin levels, GPIO timing, watchdog behavior, stack margin, NVS
  power-loss behavior, RF airtime and physical recovery are NOT MEASURED.
  Application acceptance can include an earlier duplicate and does not
  establish durable storage without an application sink.
- ERR-135 and ADR-089. The existing driver seam reproduces a false
  66,816 us charge on pre-TX standby failure. The same regression passes
  after refunding the new charge and confirms that the prior charge
  survives reinitialization. Existing cases cover expired launches,
  ambiguous SET_TX, bucket rollover and timeouts. ERR-139 remains open.
  [Failing regression](../../logs/test/iteration-070-red-radio.log) ·
  [Focused native](../../logs/test/iteration-070-retry-radio.log)
- ERR-136 and ADR-091. The join uses session-tagged acceptance and
  reports ambiguous Grant attribution as unknown. The scorer clears
  stale callback context and checks effective radio settings, AL08
  generation, TX identity and instrument configuration against capture
  inputs. Python regressions cover physical configuration with synthetic
  input, not physical operation.
  [Join regressions](../../logs/test/iteration-070-green-untagged-grant.log) ·
  [Physical config before](../../logs/test/iteration-070-red-physical-config.log) ·
  [Instrument before](../../logs/test/iteration-070-red-instrument-behavior.log)
- ERR-137 and ADR-090. Offline CLI input is explicit. Profile and
  manifest duplicate keys fail before generation or installer I/O.
  Wire v7, schedule 4, the fixed PHY, role schema 3, AL08 and AL07 load
  support, the NVS layout and integration APIs retain their existing
  formats. Physical scoring requires AL08. The joined CSV retains its
  columns with stricter attribution. Regenerate it from saved streams.
  [Provisioning regressions](../../logs/test/iteration-070-green-manifest.log)
- MODEL only. Six duty lease invariants and a six-case equivalence
  check after the static-analysis fix for ERR-140. The exploratory
  comparison used three paired seeds, six policies, two duty regimes,
  eight Clients, 4 h per run and 25 % warm-up. At 1 % the normalized age
  means were 26.2694 ROTATION, 26.2817 FRESHNESS and 26.1638 MAX_NORM_AGE
  with fixed SF7. The FRESHNESS difference ranged from -0.0231 to 0.0379.
  ALOHA had age 1.4172 with a common SF7, zero Gateway TX and no
  scheduled signed control, ACK or retry. Its absolute advantage is
  specific to that MODEL configuration. The short seed range gives
  exploratory uncertainty, not a confidence interval. The engine
  reports pooled gap p95/p99 and per-Client maximum gaps. No SOTA claim.
  TS-LoRa and ATS-LoRa are relevant scheduled comparators with
  LoRaWAN-specific assumptions and separate evidence.
  [Study](../../logs/test/iteration-070-model-study-retry.log) ·
  [Duty tests](../../logs/test/iteration-070-duty-final.log) ·
  [MODEL equivalence](../../logs/test/iteration-070-equivalence.log) ·
  [TS-LoRa](https://doi.org/10.1016/j.comcom.2020.01.056) ·
  [ATS-LoRa](https://doi.org/10.1109/TII.2024.3417308)
- Offline ID_920_923 check at 915000 kHz and 22 dBm refused both roles.
  BW125 occupies 914937.5–915062.5 kHz. Valid integer-kHz centre values
  under this profile are 920063–922937 kHz. The provisional +1 dB
  allowance gives 23 dBm plus actual antenna gain minus actual feeder
  loss. Site gain, feeder loss, approved filter and certification are
  NOT AVAILABLE. B8 stays open. The 26/20 dBm role limits and 1 % duty
  are from PM 2/2025. KM 05/2024 specifies Gateway filter rejection
  and the duty measurement method. The implementation uses 3,600 s.
  [Offline checks](../../logs/test/iteration-070-rf-offline-retry.log) ·
  [Official rules](RF_PROFILES.md)
- Cleanup removed the join's sessionless callback evidence path.
  Retain published baselines, all fixtures and recorded evidence.
  No tracked files were deleted. The logs mask local paths and fixture
  generation labels and trim trailing whitespace.
- Verification on the candidate source. Windows Python 3.11.7 and
  PlatformIO 6.2.0 used the project pins. The native crypto input was
  Mbed TLS 3.6.6 with the repository SHA-256. The firmware builds used
  Espressif32 55.3.311, Arduino ESP32 3.3.11, Xtensa 14.2.0+20260121 and
  RadioLib 7.8.1. The default, application-only, freshness, EWMA with SF
  options, Kalman without watchdog and fixed SF7 builds and size reports
  each exited 0. Static RAM was 54,120 B in each. Program flash ranged
  from 466,160 to 466,968 B. Build outputs predate the local commit.
  [Size reports](../../logs/build/iteration-070-firmware-budget.log) ·
  [Resolved dependencies](../../logs/test/iteration-070-build-inventory.log)
- The Windows all-SF suite passed 429 cases in 22 suites and ignored
  none. The first Windows default directory was reused while another
  build still held its executable, producing 15 build errors and 123
  successful cases. The default rerun in a fresh Ubuntu WSL directory
  passed all 429 cases in 22 suites with no ignored cases (exit 0).
  The stationary seed 42 HOST_SM soak delivered from all 128 Clients
  by frame 216 with defaults and by frame 227 with SF options.
  [Windows default](../../logs/test/iteration-070-native-default.log) ·
  [Ubuntu default](../../logs/test/iteration-070-linux-native-default.log) ·
  [All SF options](../../logs/test/iteration-070-native-sf.log)
- The final candidate Python suite passed 236 cases with zero skips (exit 0).
  An earlier Python run took its consistency snapshot during record edits
  and failed two ledger checks. The candidate run used the reconciled
  record numbers. Cppcheck, shellcheck, actionlint, pin inventory,
  regional table, regulatory model, claim check and OSV query exited 0.
  [Python](../../logs/test/iteration-070-python-complete.log) ·
  [Offline checks](../../logs/test/iteration-070-checks.log) ·
  [CI checks](../../logs/test/iteration-070-ci-local.log) ·
  [Shellcheck](../../logs/test/iteration-070-shellcheck-retry.log) ·
  [Actionlint](../../logs/test/iteration-070-actionlint-final.log) ·
  [Staged secret scan](../../logs/test/iteration-070-gitleaks-staged.log)
- Ubuntu WSL GCC 13 ran ASan, UBSan and leak detection across 376 cases
  in 21 suites (exit 0). CI excludes the long secure-link suite from this
  mode. MinGW GCC 6.3 failed during the Windows sanitizer build. Ubuntu
  Clang 18 ran all five libFuzzer targets for 20 s each with the same
  sanitizer settings (exit 0). The Windows seed replay separately passed
  30 inputs across the five targets.
  [Sanitizers](../../logs/test/iteration-070-linux-sanitize-retry.log) ·
  [Fuzz](../../logs/test/iteration-070-linux-fuzz.log) ·
  [Replay](../../logs/test/iteration-070-replay.log)
- ERR-139 host reproducer. At a remaining limit of 66,816 us, a nominal
  66,816 us packet was admitted. The test reported charges of 66,817 us
  and 73,816 us with 1 us and 7,000 us of injected extra time. Further TX
  was refused in every case. This is a charged-time result. The true
  TX overrun limit and certification still need hardware evidence.
  [Reproducer](../../logs/test/iteration-070-headroom.log)
- Next: B8 site authorization, B10 conducted pair with clean captures,
  three acknowledged deliveries, each individual reset and a paired
  reset, then four and eight Clients. Stop if any physical gate fails
  or an unexplained condition remains. Leave PILOT on hold.

## Iteration 071 airtime evidence and publication review

2026-12-12 WIB. One SOLO agent continued the existing branch at
`1e1275d111322fba55a69b78561239f5d2de28a8`. The fetched main was
`e814b9df43d484af1229d0c24063dd91e824a22f`. No competing iteration 070
branch was advertised on origin. Reviewed the changed source and logs,
wire and profile compatibility, B8/B10 and the current CI workflows.
Hardware, RF measurements and site approval are NOT AVAILABLE.

- The driver reproducer uses the existing fake radio seam and a nominal
  66,816 us packet. At that exact remaining budget, completion at nominal
  time charges 66,816 us, completion at +1 us charges 66,817 us, and
  uncertain SET_TX charges 2,000,000 us through reinit. Further launch
  is refused without hardware access. Both commits reproduce the same
  result (expected reproducer exit 1). [Driver repro](../../logs/test/iteration-071-headroom.log)
- The frame reservation and packet admission use nominal packet time.
  End-of-packet accounting includes staging, interrupt capture or poll
  delay. The programmed timeout is a nominal radio clock interval.
  Semtech distinguishes the TX_DONE edge from PA ramp-down. A nominal
  timeout alone does not qualify the RF envelope through the PA tail on
  this board, and using the software latency as a guard would mix two
  measurements. No firmware margin or reduced charge was introduced.
  ERR-139 continues to block B8/B10 closure, deployment and PILOT.
  [SX1262](https://www.semtech.com/products/wireless-rf/lora-connect/sx1262)
- ERR-141 and ADR-092. The scorer previously used SET_TX-to-TX_DONE
  intervals for measured duty. Require explicit common-clock RF
  envelope edges. Legacy timing CSV remains valid for the slot checks.
  The focused Python suite passed 16 cases. [Before](../../logs/test/iteration-071-red.log) ·
  [After](../../logs/test/iteration-071-green.log)
- Wire, schedule, PHY, credentials and NVS layout are unchanged by
  iteration 071. B8 and B10 remain pending. PR checks apply to the exact
  head, and main-branch CI and Nightly apply to the eventual merge SHA.
  [PR #44](https://github.com/gedxxe/Adaptive-LoRa/pull/44)

## Iteration 072 software hardening and bench preflight

2026-12-12 WIB. SOLO on the fetched main at
`879df5f7aa2d903dc8ca2683965d53c53d011737`. Read the agent guide,
context, state, map, SOLO card, firmware and verification rules,
operations and research references, latest records and affected code.

- Reproduced the zero-Client division, acceptance of 129 Clients and
  acceptance of a NaN deadline. The regression suite uses the production
  CLI and APIs. Both published analytical reports remain byte-identical
  against the baseline, including the hypothetical variants.
- Require explicit site parameters in Python and CLI provisioning.
  Validate both roles and read lineage with the same rules in generation
  and installer preflight. Schema 3 golden vectors and legacy reading
  tests still apply. The blank site template and offline check produce
  no keys or images.
- Removed the unused `restartGuard`, `nextAttemptAt`, `loadedCopy` and
  `by_id` accessors and the write-only `RestartGuard::loaded_`. A tracked
  reference search found their definitions only. The actual restart load,
  history side effects, radio backoff state, NVS layout and documented
  application interfaces remain. Rotation now shares the original group
  construction in the analytical model.
- Bench scoring requires shared acquisition markers for physical duty
  acceptance and rejects an envelope beginning outside its digital TX
  interval. It also checks AL08 fleet power agreement. The marker check
  verifies consistency of exported data. Original traces must establish
  instrument synchrony and calibration.
- Reviewed adverse cases after edits. Tests cover huge counts before
  allocation, non-finite deadlines, boolean numeric inputs, mismatched
  SF lists, absent RF inputs, contradictory manifests, mismatched fleet
  power and out-of-interval envelopes. ERR-139 remains open. Physical
  readiness, authorization and measured airtime remain pending.
- The follow-up research proposal keeps the negative duty-limited
  results, specifies matched reliability/security baselines and
  separates Gateway control cost from scheduler efficiency.

## Iteration 073 airtime admission and paired MODEL

One SOLO agent started from `9f1d579` and followed the reading order
in the agent guide at that base. The firmware work is ADR-094, with
ERR-139 software accounting and the stop/reinit case in ERR-145.

- HOST_SM. With only nominal credit available, the production driver
  accepted a packet before the fix. `pio test -e native -f test_radio_driver`
  returned 1 and Unity reported expected `txAirtimeRefused`, got 0.
  The same suite passed 91/91 at exit 0 after the correction.
  It covers one microsecond below, at and above admission headroom,
  a delayed completion timestamp, an uncertain start and faulted stop
  through radio reinit. [Before](../../logs/test/iteration-073-airtime-red.log) ·
  [After](../../logs/test/iteration-073-airtime-green.log)
- MODEL. Preregistered at `35baf53`, then ran
  `python -m tools.experiments.runner tools/experiments/configs/iteration_073_rotation_freshness.json --out .pio/iteration-073-model`
  (exit 0). All 40 runs used seeds 1900–1909 in two scenarios. Mean
  normalized age improved but the registered starvation and gap
  guardrails failed. [Results](../research/DUTY_LIMITED_MODE.md#iteration-073-paired-1--duty-comparison)
- Python cleanup. The only production item flagged by the reference
  audit was the ignored `origin` argument to `stack_report.parse`.
  The only two-argument caller was internal. Retain the documented stack
  CLI and research entry points. Ruff F401/F841 reported no unused imports
  or locals. No script, golden vector or earlier evidence was removed.
- No PHY, wire, profile limits, credential, NVS or board operation changed.
  B8 and B10 remain open. RF exposure and industrial pilot recovery are
  NOT MEASURED. Use the candidate PR checks for the exact reviewed commit.
- The Windows default build passed its size budget at 54,120 B static RAM
  and 466,940 B program flash. Re-execution with the changed accountant
  produced identical paired statistics in all 48 rows. The six MODEL
  duty-lease tests passed against that second build.
- The first PR CI Python job failed two fixture tests. The fixture
  created an empty research page even though the current bilingual
  progress pages now link to one of its headings. Copy the linked page
  into the fixture and test both links with a deliberately broken
  heading. The three focused checks passed locally at exit 0.
  [First CI](https://github.com/gedxxe/Adaptive-LoRa/actions/runs/48984654496)

## Iteration 074 scheduled TX hotfix

One SOLO agent worked from `dff4013`, the exact-tree merge of PR #46.
Review followed the agent guide and the timing and verification pages.
ERR-146 covers the slotted SET_TX path in the pinned RadioLib adapter.

- HOST_SM. The original adapter returned success at the expired
  deadline and retained RadioLib's GPIO wait for a slotted command.
  The regression uses production Sx1262Hardware code and a call recorder.
  It tests one microsecond before, at and after the deadline and retains
  the unscheduled wait behavior. [Before](../../logs/test/iteration-074-slot-red.log) ·
  [After](../../logs/test/iteration-074-slot-green.log)
- Documentation. Both READMEs place PHY airtime, frame fit and airtime
  admission first. The two front-page algorithm figures were regenerated
  with pdfLaTeX and Poppler at 288 dpi. The detailed SF recovery page
  regenerated byte-identically. The bilingual consistency checker and
  Python research synchronization checks passed.
- Wire, PHY, NVS, duty limits and credentials are unchanged. SPI timing
  on the board and the B8/B10 evidence are NOT MEASURED. Exact candidate
  CI and Nightly are reported in the pull request.

## Iteration 075 firmware and research reaudit

One SOLO agent started at `716ed17`. Inventory at the base: 1,723
tracked files, including 66 firmware source and header files, 41 test
files and 132 tool and fixture files. The source review followed the
runtime and bench image, the SET_TX choke point, the role and credential
gates, the session floor, Gateway application acceptance, RecordStore
settlement and the modeled schedule. It does not establish physical
coverage, certification or bounded storage latency on a board.

- HOST_SM ERR-147. The durable queue produced a pending second payload
  after a failed pop. The original focused suite exited 1. The corrected
  test holds the second payload across two failed removals, checks the
  retry boundary across 32-bit clock rollover and confirms FIFO order
  after recovery. It covers ACK, a lower payload ceiling and expiry.
  [Before](../../logs/test/iteration-075-queue-red.log) ·
  [After](../../logs/test/iteration-075-queue-green.log)
- ERR-148. Compiled the exact README math block through pdfLaTeX. A
  negative fixture corrupts both language copies and verifies that the
  checker still rejects them.
- Python. Audited references for 37 non-test Python modules through
  source, CI, manuals and archived commands. The historic duty trace
  tool produced the iteration 064 artifacts. Replaced the redundant
  local ceiling helper with the standard library on exact fractions.
  The default, regulatory and 128-Client deployment reports matched the
  base byte for byte. Preserve the independent airtime reference.
- MODEL. Reran the preregistered duty-1 % comparison. The 48 rows of
  paired statistics matched the archive exactly. The claim ledger
  records the age result and the failed joint service rule separately.
  [Model result](../research/DUTY_LIMITED_MODE.md#iteration-073-paired-1--duty-comparison)
- Default PIOArduino environment remains
  `heltec_wifi_lora_32_V3_secure`, wire v7, schedule 4, schema 3.
  No board operation was performed. B8, B10 and pilot acceptance remain
  open. Use the associated candidate CI and Nightly for exact-head checks.
- The first PR CI exposed an ambiguous wire-version check. After adding
  a second serial example, one correct token could hide a conflicting
  example. The checker now rejects any conflicting protocol token, and
  both the negative fixture and current-document check pass.
  [First CI](https://github.com/gedxxe/Adaptive-LoRa/actions/runs/48993455005)

## Iteration 076 preflash and scheduler audit

One SOLO agent worked from `6448caa` and followed the guide, firmware
rules and VERIFY matrix. The named offline script was absent. Production
installer and model regression tests reproduced the four cases at the
base. The first run included a synthetic Client tuple fixture error.
After repairing the fixture the base ran all four tests and returned 1
with eleven failing assertions and no fixture errors.
[Baseline excerpt](../../logs/test/iteration-076-red.log)

- HOST. Dry-run and apply refused Gateway session rollback, Client floor
  rollback, ambiguous NVS and unintended identity changes. The separate
  legacy role-identity regression failed before that validation. Tests
  cover idempotence, explicit identity changes, credential rotation,
  migration to unused NVS, a torn write and readback. [Focused checks](../../logs/test/iteration-076-focused.log)
- HOST_SM. With one SF10 Client and 16 B, the tenth frame at 360 s
  spacing exceeds remaining credit for both roles. A 420 s uniform
  cadence passed over multiple windows using nominal charges. It is
  a capacity planning value. Reusable 2 s headroom remains a
  reservation, not a recurring charge. Physical ERR-139 remains open.
- HOST_SM. Exercise loss separately for Beacon, Grant, bitmap ACK,
  Request and DATA with one unaffected peer. Late Beacon completion
  leaves Request-boost aging unchanged. Airtime refusal and missed
  launches preserve the Rotation cursor. The adjacent suites cover SF,
  restart, ACK loss and queue recovery.
- MODEL. The 40-run replay matched all 48 archived iteration 073
  statistic rows. The preregistered iteration 076 grid uses 240 runs
  and archives 7,000 Client rows. Neither selector met the joint
  service gate. [Results](../research/DUTY_LIMITED_MODE.md#iteration-076-population-and-restart-validation)
- Wire v7, schedule 4, profile limits and storage formats are unchanged.
  No physical verification, flash, eFuse changes or TX. B8, B10 and
  pilot acceptance stay open.

## Iteration 077 eight-hour duty capacity

2026-12-13 WIB. One SOLO agent followed the reading order, including
the rotation, firmware and verification pages, on `ba4e0d09bf32ee1455567a1e693965acddfe566c`.

- ERR-151 and ADR-099. With a 32 B ceiling the Gateway calendar fits
  at most three Clients at the fastest SF combination. The startup
  check previously assumed eight and rejected an exact-budget fixture.
  The Python model also used that unreachable frame cost. Both red
  tests exited 1. The corrected checks accept the exact credit and
  reject one microsecond less. [Red evidence](../../logs/test/iteration-077-red.log)
- HOST. Rotation and FRESHNESS replay the same rolling Gateway
  accountant with nominal packet completions and a cold boot. Both
  cover 128 SF7 positions in about 5.12 h and 63 SF10 positions by
  eight hours. [Focused test](../../logs/test/iteration-077-focused.log)
- MODEL. Eight hours grants at most 288 s of Gateway TX. An all-SF10
  sweep whose exchanges require the final bitmap costs 438.566912 s.
  The corrected cadence is 420 s and the 32 B full-SF10 planning sweep
  is 53,760 s, excluding boot hold. [Analysis](../research/DUTY_LIMITED_MODE.md#iteration-077-eight-hour-capacity-bound)
- Review. Both selectors keep the full-ceiling calendar and can only
  pack fewer positions as slot costs increase. Only startup
  feasibility and the analytical cadence change. No wire, PHY,
  role record, credentials, historical outcomes or RF limits changed.
  No physical work. H19, B8, B10 and ERR-139 remain open.
- Verification. PlatformIO 6.2.0, Python 3.11.7, GCC 13.3.0 on WSL,
  Mbed TLS 3.6.6 with the pinned SHA-256, RadioLib 7.8.1 and
  pioarduino 55.3.311. The default and app-only builds exited 0 and
  passed the resource budgets. Each build uses 54,128 B static RAM and
  467,504 B program flash (0 B RAM and +88 B flash versus iteration 076).
  [Builds](../../logs/build/iteration-077-build.log)
- Native default and all-SF-option matrices each passed 440 / 440.
  The focused 12 / 12 rerun also verified the final strengthened
  calendar assertions under ASan, UBSan and leak detection. Python
  passed 258 / 258 and included the RadioLib airtime cross-check.
  No local tests skipped. [Default](../../logs/test/iteration-077-native.log) ·
  [SF options](../../logs/test/iteration-077-native-sf.log) ·
  [Sanitizer](../../logs/test/iteration-077-sanitizer.log) ·
  [Python](../../logs/test/iteration-077-python.log)
- The regulatory tables, claim ledger, consistency and diff checks
  exited 0. Six MODEL duty-lease tests passed with a newly compiled
  engine. The first invocation missed the required engine argument.
  The 40-run iteration 073 replay matched all 48 archived statistics.
  WSL lacked Git for the replay runner, so the replay used Windows.
  Command logs omit workstation paths and trim trailing whitespace.
  [MODEL checks](../../logs/test/iteration-077-model.log)

## Iteration 078 freshness build preset

2026-12-13 WIB. SOLO on `codex/078-freshness-preset`, based on
`a11b1a5853bbfd5f692bbf86cde2e6c9cfa0bb94` from PR #50. Followed the
guide through the firmware rules, build options, records and VERIFY.

- ADR-100. Expose the existing FRESHNESS option in PIOArduino. Use
  that same preset for the CI freshness build and budget report.
  Both roles share the selected firmware. Wire v7, schedule 4, SF
  policy, regional limits, schema 3 and credential formats are unchanged.
- ERR-152. The initial Python run failed two of 259 cases on inherited
  pins. ERR-153. A parent flag could select FRESHNESS in the default
  environment. The focused suite passed 11/11 after both fixes.
- Review covered the resolved environment, optional builds, dependency
  inventory, operator instructions and the Gateway status field.
  No device operations. Physical validation and B13 remain open.
- PlatformIO 6.2.0, pioarduino 55.3.311, Arduino ESP32 3.3.11,
  RadioLib 7.8.1. The default, application-only and FRESHNESS
  builds exited 0 in separate build directories. Inventory and size
  checks passed for all three (54,128 B RAM, 467,504 B flash).
  The resolved preset added only the scheduler define. ELF inspection
  showed the status call receiving 0 for ROTATION and 1 for FRESHNESS.
  [Preset build](../../logs/build/iteration-078-freshness.log) ·
  [Red cases](../../logs/test/iteration-078-red.log) ·
  [Focused rerun](../../logs/test/iteration-078-focused.log)
- Ubuntu WSL native default and all three SF options each passed
  440/440. Windows Python passed 262/262 including RadioLib. No skips.
  All three commands exited 0. Transcripts trim trailing spaces and
  replace local paths. [Default and application builds](../../logs/build/iteration-078-build.log) ·
  [Native](../../logs/test/iteration-078-native.log) ·
  [Python](../../logs/test/iteration-078-python.log)
- `python tools/check_consistency.py` caught the missing default
  environment name and a pending transcript in both results tables.
  Restored the name and saved the log. The rerun and
  `python -m tools.experiments.claims --check` exited 0.

## Iteration 079 queue recovery

2026-12-13 WIB. SOLO on `codex/079-queue-retry` from main
`d3dca0660f42e285f31a5516c9804bbb736bce3e` after PRs #50 and #51.
Followed the guide through the firmware rules, delivery contract,
records and VERIFY. Wire v7, schedule 4, PHY and NVS unchanged.

- ERR-154, ERR-155 and ADR-101. Reject ambiguous FIFO identities
  and invalid settings in PayloadQueue. Restore compares at most
  28 pairs for eight records. No added state or loop work.
- The first WSL shell pipe failed on a carriage return before tests
  started. Used LF scripts. Three new delivery cases failed on the
  original code (exit 1), then 33/33 passed. A fourth case drops
  downlink Beacons for eight frames for one simulated Client among
  eight registered positions. Both selectors delivered the replacement
  once after loss ended. This tests an attached latest-value queue.
  Final delivery and ASan/UBSan with leak detection each passed 34/34.
  [Red](../../logs/test/iteration-079-red.log) · [Delivery](../../logs/test/iteration-079-delivery.log)
- Default, application-only and FRESHNESS builds, inventory and size
  checks exited 0. Each used 54,128 B RAM and 467,504 B flash.
  PlatformIO 6.2.0, pioarduino 55.3.311, Arduino ESP32 3.3.11,
  RadioLib 7.8.1. [Builds](../../logs/build/iteration-079-build.log)
- No hardware operations. B11 requires power-loss tests on a real
  store. B8, B10 and ERR-139 remain open.
- Default and all-SF native runs passed 443/443, then 444/444 each
  with the missed Beacon case. Python passed 262/262 with RadioLib.
  No skips. All exited 0. Logs omit local paths and trailing spaces.
  [Native](../../logs/test/iteration-079-native.log) ·
  [Python](../../logs/test/iteration-079-python.log)
- Consistency and claim checks passed. A local path scan of 145
  Markdown files found two unresolved links in the iteration 006 and
  007 baseline snapshots. Preserved the historical files.

## Iteration 080 backlog and capacity model

2026-12-13 WIB. Branch `codex/research-scope-review` from `main` at
`e03bc2ab28b248b2ea782687d6d15a70d05acb5b`. SOLO review. Firmware
0.3.0-alpha.1, wire 7, schedule 4, PHY and NVS schema 3 unchanged.

- Reviewed delivery and research claims at the owner's request. Both
  READMEs identify the metrics and separate simulated results from
  registry and frame limits. The store must report its full length.
  Refuse partial restoration in PayloadQueue (ERR-156, ADR-102).
  Resolve regional profiles in module and script mode (ERR-157).
- Before fixes, [delivery](../../logs/test/iteration-080-red.log) and
  [model](../../logs/test/iteration-080-model-red.log) each exited 1.
  After fixes, [native](../../logs/test/iteration-080-native.log) and
  [all SF options](../../logs/test/iteration-080-sf.log) each passed
  445/445. [Python](../../logs/test/iteration-080-python.log) passed
  263/263 without skips. All three exited 0.
- Initial `pio run -e heltec_wifi_lora_32_V3_secure -j 5` and
  `pio run -e heltec_freshness -j 5` exited 1 (ERR-158).
  Isolated [ROTATION](../../logs/build/iteration-080-rotation.log),
  [FRESHNESS](../../logs/build/iteration-080-freshness.log) and
  [application only](../../logs/build/iteration-080-app.log) builds
  exited 0 at 54,128 B RAM and 467,504 B flash each. Logs include the
  commands, with local paths replaced and trailing whitespace removed.
- Linux, GCC 14.2.0, Python 3.11.18, Mbed TLS 3.6.6, PlatformIO 6.2.0,
  Espressif32 55.3.311, Arduino 3.3.11, RadioLib 7.8.1.
- The [capacity check](../research/DUTY_LIMITED_MODE.md#iteration-077-eight-hour-capacity-bound)
  returned 0 for SF7 and 1 for SF10 as expected. The service intervals
  were 18,060 and 53,760 seconds respectively, excluding boot wait.
- No board connected. BENCH and FIELD remain NOT MEASURED.
  Verify the adapter contract on the physical FIFO under B11.

## Iteration 081 legacy FIFO review

2026-12-13 WIB. SOLO on `codex/research-scope-review`. Verified the
fetched base `e03bc2ab28b248b2ea782687d6d15a70d05acb5b` and followed
the agent guide through the delivery, research and verification pages.
The owner supplied iteration 080. Reverse apply failed and the clean
apply check passed. Git am created `8d7cd97d10f0e7692ea7ab1a015c77fb7ed69339`
with the expected tree `d74273ac0b86143dcd6208ee5bd0eac4e677470b`.
The next commit extends compatibility without replacing that tree in history.

- ERR-156. A copied-count adapter accepted a truncated backlog at
  maximum capacity after the patch. The new regression exited 1.
  A total-count adapter passed. ADR-103 detects overflow with one
  extra slot at startup. Runtime queue depth and record format stay
  unchanged. Both adapter fixtures cover empty, exact-fit, overflow
  and beyond-buffer backlogs. Sequence wraps in order. Unknown feedback
  retains the same head. Acceptance removes it once. The existing
  lost-ACK restart fixture also checks that removal waits for acceptance.
  Delivery and the ASan/UBSan run with leak detection each passed 37/37.
  [Delivery](../../logs/test/iteration-081-delivery.log)
- ERR-157. From the base, both module-mode scenarios raised an import
  error. The patch makes module and script stdout, stderr and status
  agree. SF7 exits 0. SF10 exits 1 at 53,760 s versus the 28,800 s
  target. No thresholds changed. Focused model tests passed 15/15.
  [Transcript](../../logs/test/iteration-081-model.log)
- No device operations. B11 FIFO and startup stack measurements require
  the application and real storage adapter. B8, B10 and ERR-139 remain open.
- The WSL native default and all-SF suites passed 447/447 each, without
  skips. The pinned Mbed TLS 3.6.6 archive hash matched the fetch script.
  The [transcript](../../logs/test/iteration-081-native.log) records both
  invocations.
- The isolated Windows ROTATION, application-only and FRESHNESS builds
  exited 0. The resource and inventory checks passed at 54,128 B RAM and
  467,504 B program flash for each. PlatformIO 6.2.0, pioarduino 55.3.311,
  Arduino 3.3.11 and RadioLib 7.8.1. The earlier companion worktree's two
  exploratory firmware builds were stopped after the patch arrived.
  [Candidate builds](../../logs/build/iteration-081-build.log)
- Windows Python 3.11.7 discovery passed 262 cases and skipped the
  RadioLib comparison while its sources were being installed. After the
  builds the airtime suite passed 6/6 without skips, including that
  comparison. Both commands exited 0. The logs omit workstation paths
  and trailing spaces. [Python](../../logs/test/iteration-081-python.log)
- Consistency, claims and staged diff and source secret checks exited 0.
  The PR records the matching GitHub Actions run.

## Iteration 082 Client queue integration

2026-12-13 WIB. SOLO on `codex/082-durable-delivery`, based on fetched
`32b0ae763b02d174f8f49a85e01dc0c4f31f1d86`. Read the agent guide,
firmware rules, delivery and verification pages and the 081 records.

- ERR-159 and ADR-104. `FirmwareRuntime::submitPayload` bypassed the
  attached queue. The focused native test exited 1 at the FIFO depth
  check. After routing to the queue, it passed 18/18. The stock path,
  wire v7, schema 3 and partition table stay compatible.
- The two-record loss case drops the first ACK and restarts both roles,
  including the volatile duplicate filter. The test application keeps
  the accepted ID. The replay removes the first head once and then
  delivers the second record. The fault suite passed 17/17. Stores and
  radios are host fixtures. Physical acceptance is NOT MEASURED.
- Both READMEs call the LoRa nodes Clients and explain the two roles'
  storage responsibilities. Stock activation and console mode control
  are pending selection of a physical storage backend. No operation
  was performed on a device.
- The default and all-SF native suites each passed 449/449.
  ASan and UBSan with leak detection passed 35/35 across the runtime
  and fault injection suites. The Mbed TLS 3.6.6 source is from the
  checksum-verified release archive.
  [Native](../../logs/test/iteration-082-native.log) ·
  [Sanitizers](../../logs/test/iteration-082-sanitized.log)
- ESP32 default and application-only builds exited 0 in separate
  directories, each with 54,128 B RAM and 468,004 B program flash.
  Linking the queue submission path adds 500 B of flash. Inventory and
  budgets passed. PlatformIO 6.2.0, pioarduino 55.3.311, Arduino 3.3.11,
  RadioLib 7.8.1. [Builds](../../logs/build/iteration-082-build.log)
- Python 3.11.7 discovery passed 263/263 with the RadioLib comparison
  and zero skips. Consistency, claims, staged diff and secret checks
  passed. Transcripts trim trailing spaces and omit local paths.
  [Python](../../logs/test/iteration-082-python.log)

## Iteration 083 internal flash delivery

2026-12-13 WIB. SOLO follow-up on `codex/082-durable-delivery` after the
owner chose internal storage. Reviewed the firmware, console, layout,
installer, verification and application delivery contract.

- ADR-105. Add `alora_fifo` in unused flash at `0x680000`, 256 KiB.
  Original firmware and NVS ranges and credential schema stay intact.
  The installer accepts the new range and never targets it for NVS writes.
- The Client's journal writes and verifies a complete snapshot before
  programming its commit marker. The Client keeps the durable FIFO
  head across unknown feedback or inadmissible length. Host fixtures
  cut body, marker and erase operations and simulate unreadable
  readback. An end-to-end host test restores the flash FIFO after
  dropping ACKs and rebooting the Client.
- Both roles default to record mode. Authenticate the mode in the
  existing wire v7 header. Mode mismatch refuses transmission of
  application records. The OFF mode retains the legacy header bytes.
  Console changes pause submissions, preserve the backlog and save
  only after radio standby. The Gateway stock receiver accepts
  diagnostic metadata. Durable acceptance across Gateway restarts
  still needs a durable application sink.
- The earlier focused run exposed test harness mistakes. Two assertions
  assumed the event and result were adjacent in a structured log.
  A Python test accidentally inherited the legacy install test's
  idempotence assertion after it was moved. Corrected these tests
  without changing the expected delivery or install behavior.
- No device used. Physical flash write timings, power cuts, wear and
  Gateway application durability remain NOT MEASURED under B11.
- ERR-160. The radio-down test returned INACTIVE before the fix.
  Buffering in managed mode now works during an initialization failure
  without a call to START_TX. The first harness build used the wrong
  fake-radio counter field. The corrected failing test and the 22-case
  passing runtime rerun are in the [runtime transcript](../../logs/test/iteration-083-runtime.log).
- Three isolated ESP32 builds passed budget and inventory checks at
  58,624 B static RAM and 472,564 B program flash each. This is
  +4,496 B RAM and +4,560 B flash versus iteration 082. The ESP32
  partition binary matches all prior offsets and sizes and adds
  only `alora_fifo`. PlatformIO 6.2.0, pioarduino 55.3.311, Arduino
  3.3.11 and RadioLib 7.8.1. [Builds](../../logs/build/iteration-083-build.log)
- Native default and all SF options each passed 458/458 with the
  checksum-verified Mbed TLS 3.6.6. Python 3.11.7 passed 265/265 with
  the RadioLib comparison. No skips. ASan, UBSan and leak detection
  passed 81/81. Consistency, claims, inventory, staged diff and secret
  scan passed. Logs trim local paths and trailing spaces.
  [Native](../../logs/test/iteration-083-native.log) ·
  [Python](../../logs/test/iteration-083-python.log) ·
  [Sanitizers](../../logs/test/iteration-083-sanitized.log)

## Iteration 084 integration and documentation review

2026-12-13 WIB. SOLO on `codex/084-integration-docs`, based on fetched
`55d1cb9b1baa9d54b60cc153d85307c2eaf02e26`. Read the agent guide and
records, then audited current Markdown, the application boundary,
the authenticated ACK path, the selector and the three TeX listings.

- ADR-106 aligns the bilingual README, protocol and operations guides,
  project memory and integration prompt. The handover uses the stock
  Client FIFO and a durable Gateway sink with a stable application ID.
  It separates local queueing, remote acceptance and verified persistence.
- ERR-161. A Gateway sink result outside the enum was ACKed by the
  production link. The red native executable exited 1. The fixed
  focused suite passed 44/44, covering refusals and the three defined
  positive results. A WSL environment attempt without the system PATH
  failed before testing. Restoring PATH reproduced the firmware fault.
  [Red and green output](../../logs/test/iteration-084-delivery.log)
- Updated the research title and rendered the scheduling, delivery and
  ADR listings from the shared TeX source. No hardware operation or change
  to the wire, schedule, RF profile, credential format or partitions.
  Physical acceptance remains NOT MEASURED.

- Default ESP32 build passed with 58,624 B static RAM and 472,584 B
  program flash. Relative to iteration 083, RAM is unchanged and flash
  increases by 20 B. Firmware budget and dependency inventory passed
  with PlatformIO 6.2.0 and RadioLib 7.8.1.
- ASan and UBSan with leak detection passed all 83 cases in delivery,
  runtime and fault injection. Native matrix and sanitizer runs use
  the verified Mbed TLS 3.6.6 release hash from the pinned fetch script.
- MiKTeX produced three pages without overfull or underfull boxes.
  Poppler rendered the figures at 250 dpi. Checked the decommission
  readback command against erased, short and non-erased synthetic
  FIFO dumps. No readback from hardware.
- Current-document consistency, claim matrix, regional profile,
  regulatory capacity and diff checks passed. The PR records the
  remaining complete matrix results for the reviewed SHA.
- Application-only ESP32 build also passed size and inventory checks
  at 58,624 B RAM and 472,584 B program flash. Its partition binary
  matches the default build. The five local libFuzzer targets replayed
  their corpora and ran for 10 s each without a finding.
- Final bench guide review also distinguishes the record-mode 26 B
  synthetic body from the logged 32 B encoded size and describes
  probe backpressure. The follow-up commit changes Markdown only.

### Symbolic pseudocode follow-up

The owner's review requested a notation-first listing with FRESHNESS as
Algorithm 1. The new figure shows the rate estimate, squared-age index,
lexicographic priority and greedy calendar constraint. The bilingual
READMEs explain each selector symbol and operator. The protocol guides
carry the legend for the smaller Client and SF listings. The runtime
airtime gate and session-timed Beacon commit stay documented separately
from selection. This follow-up changes documentation, rendered figures
and documentation tests. It uses the documentation-only verification
matrix. The firmware evidence from the preceding 084 commits still applies.

The 45 documentation and research-sync tests passed on a WSL snapshot.
The final consistency checker and diff check passed. Negative checks
rejected replacing the squared-age term with a linear term and reversing
the frame feasibility inequality. MiKTeX compiled three pages and
Poppler rendered them at 250 dpi with no missing glyph or box warnings.

## Iteration 085 Python lock refresh and OSV gate

2026-12-22 WIB. Branch `codex/085-lock-automation` from `main` at
`c95ee94bd9d8a8faf2d600e053f406cc01cbeabe`. Read the agent guide through
the worker role, the CI and verification guides, the latest records and
the CI workflow and tool sources on that base.

- Nightly run 50945382668 failed on the Pillow advisory with no fixed
  release (ERR-162). The live query of both checked-in locks first
  returned 1 for GHSA-rr9w-vmjp-9cg9. The updated gate returned 0, scanned
  38 packages and printed one exact-version exception through
  2027-01-21 UTC. [Baseline](../../logs/test/iteration-085-osv-baseline.log) ·
  [Updated gate](../../logs/test/iteration-085-osv-live.log)
- The exact-match test returned 1 before the implementation. The six
  exception tests returned 0 afterward. Coverage includes an unrelated
  finding, an advisory on another version or package, an expired entry,
  malformed entries and a stale entry. The red transcript uses a
  workspace placeholder. [Red](../../logs/test/iteration-085-osv-red.log) ·
  [Green](../../logs/test/iteration-085-osv-green.log)
- ADR-107 adds the weekly and manual lock refresh. The job regenerates
  both hash locks, reports the OSV result, updates one PR and dispatches
  CI with `GITHUB_TOKEN`. Actionlint 1.7.12 and the CI inventory returned
  0. A shell fixture with a local Git remote and stand-in OSV and GitHub
  commands returned 0 for the unchanged, stale and existing-PR paths.
  [Actionlint](../../logs/test/iteration-085-actionlint.log) ·
  [Inventory](../../logs/test/iteration-085-inventory.log) ·
  [Shell fixture](../../logs/test/iteration-085-lock-refresh-shell.log)
- Running the pin scripts in a disposable Windows copy, targeting the
  Linux x86-64 locks, returned 0 for both files. The result updated four
  transitive versions. OSV returned 0 with the Pillow exception still
  applied. [Host tools](../../logs/test/iteration-085-resolve-requirements.log) ·
  [PlatformIO](../../logs/test/iteration-085-resolve-platformio.log) ·
  [OSV](../../logs/test/iteration-085-resolve-osv.log)
- Local verification uses the project Python 3.11.7. The claim check
  returned 0. Native tests and ESP32 builds are delegated to CI for this
  host tooling change. Firmware, wire version, PHY, credential format and
  NVS schema stay unchanged. Physical checks were not performed.
  [Claims](../../logs/test/iteration-085-claims.log)
- The first Python discovery run started during the record edits and
  returned 1 with two document failures and two dependency skips. The
  consistency fixture also copied a fixed list of workflows and omitted
  the new file. Copy the workflow directory into the fixture. The current
  repository case returned 0 with that correction.
  [First run](../../logs/test/iteration-085-python-first.log) ·
  [Document reproduction](../../logs/test/iteration-085-document-tests-first.log) ·
  [Fixture rerun](../../logs/test/iteration-085-document-fixture.log)
- Install the pinned direct Python tool dependencies as Windows wheels in
  a worktree-local directory. The final discovery run returned 0 with
  271/271 tests and zero skips, including the RadioLib 7.8.1 airtime
  cross-check. The document consistency checker returned 0.
  [Dependency setup](../../logs/test/iteration-085-python-dependencies.log) ·
  [Python suite](../../logs/test/iteration-085-python.log) ·
  [Consistency](../../logs/test/iteration-085-consistency.log)
- H23 tracks the owner's GitHub Actions PR creation setting and first
  refresh PR. Delete the Pillow exception when the lock changes to a
  version without the advisory. [CI](CI.md#weekly-python-lock-refresh)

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
- The [comparison page](../research/SCHEDULER_COMPARISON.md) derives the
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
  results. [Report](../../logs/test/iteration-087-slot-times.log) ·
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
