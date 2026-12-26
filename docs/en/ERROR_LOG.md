# Error Log — Append Only

Track every build error, failed test, runtime fault, hardware issue, and
acceptance-blocking warning.

Do not delete closed issues. Change their status and append verification
evidence.

## Severity

- `CRITICAL`: unsafe electrical/RF condition, data corruption,
  uncontrolled transmission, or system cannot boot.
- `HIGH`: core radio link or protocol function fails.
- `MEDIUM`: degraded behavior, recovery failure, or repeatable test
  failure outside the main path.
- `LOW`: diagnostics, documentation, or non-blocking defect.

## Status

- `OPEN`
- `INVESTIGATING`
- `FIXED — UNVERIFIED`
- `CLOSED — VERIFIED`
- `WONTFIX` (must include rationale)

## Required issue template

``` markdown
## ERR-XXX — Short title

- First seen:

- Last updated:

- Iteration:

- Severity:

- Status:

- Component:

- Firmware / protocol version:

- Hardware and role:

### Expected behavior

### Observed behavior

### Reproduction steps

### Relevant logs
- Exact file path:

- Short excerpt:

### Diagnosis
- Confirmed root cause:

- Suspected causes not yet proven:

### Fix
- Files changed:

- Description:

### Verification
- Exact command/test:

- Result and exit code:

- Physical retest evidence:

- Remaining risk:

### Related issues / decisions
```

------------------------------------------------------------------------

## Initial issue state

No firmware build or physical radio test has been performed as part of
the documentation package. This is not evidence that the firmware is
error-free. Create the first issue when an actual error or
acceptance-blocking condition is observed.

## ERR-001 — Build tools require cache/process access outside sandbox

- First seen / updated: 2026-11-12 WIB; iteration 001; severity MEDIUM; status CLOSED — VERIFIED for dependency installation and host compiler probe.
- Component: development environment; firmware candidate 0.2.0-alpha.1 / protocol 1; physical hardware not involved.
- Reproduction: run installed PlatformIO `pkg install -e esp32c3_supermini` inside restricted sandbox: PermissionError for `<PLATFORMIO_HOME>\platforms.lock`. Launching installed 32-bit MinGW `g++ --version` in sandbox reports Illegal System DLL Relocation.
- Logs: `logs/build/iteration-001-dependencies.log`, `logs/build/iteration-001-dependencies-retry.log`; compiler launch result in tool transcript.
- Fix: use reviewed execution outside sandbox for normal package-cache writes and tool startup; no source workaround or SDK files manually modified.
- Verification: dependency install exit 0, RadioLib 7.8.1; host compiler probe exit 0, GCC 6.3.0. Build/test outcomes tracked separately. Physical retest N/A.

## ERR-002 — Native test source missing standard library includes

- First seen / updated: 2026-11-12 WIB; iteration 001; severity MEDIUM; status OPEN.
- Component: native test sources; firmware candidate 0.2.0-alpha.1 / protocol 1; physical hardware N/A.
- Reproduction: `<PIO_PYTHON> -m platformio test -e native` outside sandbox.
- Expected: compile and execute four test suites. Observed: brace-list iteration requires `<initializer_list>`; console test `std::snprintf` requires `<cstdio>`.
- Root cause: test files relied on transitive includes absent in GCC 6.3.0/Unity.
- Full log: `logs/test/iteration-001-native.log`.
- Fix / verification: pending explicit includes and rerun. No physical test performed.

### ERR-002 verification — iteration 002

Explicit `<initializer_list>` and `<cstdio>` fixed compilation. All four suites ran in `logs/test/iteration-002-native.log`. Status CLOSED — VERIFIED for compile errors. Command exit 1 is due to ERR-003. No physical evidence claimed.

## ERR-003 — Unity rejects zero-length array assertion

- First seen / updated: 2026-11-12 WIB; iteration 002; severity LOW; status OPEN.
- Component: `test/test_frame_codec/test_main.cpp`; firmware 0.2.0-alpha.1 / protocol 1; hardware N/A.
- Reproduction: native `test_payload_minimum_and_maximum` compares arrays with length 0.
- Observed: Unity reports "You Asked Me To Compare Nothing"; 43 other cases passed. PlatformIO also emits CTRL_BREAK_EVENT for the failed suite. Full log: `logs/test/iteration-002-native.log`.
- Root cause: misuse of Unity's nonempty array assertion, not a failed codec round-trip.
- Fix / verification: pending guard around empty content comparison; retain length and return-code checks.

### ERR-003 verification — iteration 003

Status CLOSED — VERIFIED. Guarding only empty array-content comparisons preserves boundary assertions. `PIO test -e native`, exit 0, all 44 cases passed in `logs/test/iteration-003-native.log`.

## ERR-004 — Firmware build saw incomplete header cleanup

- First seen / updated: 2026-11-12 WIB; iteration 001 firmware command / iteration 003 edit; severity MEDIUM; status FIXED — UNVERIFIED.
- Component: `src/app/firmware_runtime.h`; 0.2.0-alpha.1 / protocol 1; hardware N/A.
- Reproduction: firmware build overlapped removal of the transitive gateway header from ClientApp. Compiler reported GatewayApp undeclared in Runtime.
- Root cause: source was edited during compilation; Runtime required a direct gateway header include.
- Fix: Runtime explicitly includes gateway and client headers; shared generator alias moved into sequence module. Freeze source before the next build.
- Log: `logs/build/iteration-001-esp32.log`; exit 1. Verification: next ESP32 build pending.

## ERR-005 — RadioLib native USB CDC warning

- First seen / updated: 2026-11-12 WIB; iteration 001 firmware command; severity LOW; status OPEN (hardware verification).
- Component: RadioLib.h compile-time warning; 0.2.0-alpha.1 / protocol 1; both provisional C3 boards.
- Reproduction: build with ARDUINO_USB_CDC_ON_BOOT=1. RadioLib warns USB CDC output might stop after sleep.
- Log: `logs/build/iteration-001-esp32.log`.
- Diagnosis: M0–M2 firmware does not enter MCU sleep; warning is retained. Actual USB CDC versus USB-UART bridge must be checked for each Super Mini.
- Fix/verification: no suppression; document board-specific flags and verify sustained serial capture/no resets on both units. Compile warning alone does not block software candidate; physical serial acceptance remains unverified.

### ERR-004 verification — iteration 004

Status CLOSED — VERIFIED for the compile failure. Frozen-source `PIO run -e esp32c3_supermini` exit 0 in `logs/build/iteration-004-esp32.log`. No physical runtime behavior is claimed.

## ERR-006 — Metadata probe encoding/options and sandbox startup failures

- First seen / updated: 2026-11-12 WIB; iteration 004; severity LOW; status CLOSED — VERIFIED.
- Component: host tool probes; firmware 0.2.0-alpha.1 / protocol 1; hardware N/A.
- Reproduction: redirected `PIO pkg list -e esp32c3_supermini` under cp1252 raises UnicodeEncodeError (exit 1); attempted `--json-output` is unsupported (exit 2). RISC-V compiler startup inside sandbox failed before execution with StandardOutputEncoding error.
- Logs: `logs/build/iteration-004-packages.log`, `logs/build/iteration-004-packages-utf8.json` (error text), `logs/build/iteration-004-compiler.log` (empty startup-failure capture).
- Fix: use ordinary package list with process-local PYTHONUTF8=1 and reviewed execution outside sandbox; collect actual compiler versions outside sandbox.
- Verification: package list exit 0 in `logs/build/iteration-004-packages-final.log`; compiler exit 0 in `logs/build/iteration-004-compiler-retry.log`. No firmware workaround or dependency version change.

## ERR-007 — Driver header-error filter needs valid-header qualification

- First seen: 2026-11-12 13:43 WIB; iteration 004 review; severity MEDIUM; status OPEN.
- Component: `src/common/radio/radio_driver.cpp`; firmware 0.2.0-alpha.1 / protocol 1; hardware NOT TESTED.
- Static reproduction: evaluate a receive IRQ containing RX_DONE + HEADER_ERR + HEADER_VALID and no CRC_ERR. The wrapper rejects every HEADER_ERR, while pinned RadioLib readData rejects HEADER_ERR only without HEADER_VALID to avoid stale header-error false alarms.
- Root cause: driver pre-filter was stricter than the library's documented implementation. This is a static defect; no observed RF failure count is claimed.
- Fix: qualify header failure with absence of HEADER_VALID, retain unconditional CRC_ERR rejection and require a meaningful completion/error before processing. Rebuild and record review; physical IRQ/RF checks remain pending.

### ERR-007 verification — iteration 005

Status CLOSED — VERIFIED for the source defect. The filter now matches pinned RadioLib's condition; final static review is in `logs/build/iteration-005-static-review.log`, firmware build exit 0 in `logs/build/iteration-005-esp32.log`, native 44/44 pass exit 0 in `logs/test/iteration-005-native.log`. Native suites do not exercise the radio. Physical header/CRC IRQ behavior and RF performance remain NOT TESTED under the M1/M2 hardware gates.

## ERR-008 — Synchronous operations limit cooperative-loop deadlines

- First seen: 2026-11-12, iteration 006 read-only audit; severity MEDIUM; status OPEN (timing limitation, no physical failure reproduced).
- Source evidence: NvsConfigStore::save calls Preferences::putBytes; installed Preferences commits flash synchronously. RadioLib Module::SPItransferStream yields/waits on BUSY with its own timeout. Application TX/ACK software deadlines are only evaluated after these calls return.
- Reproduction: inspect actual SDK/library sources and the direct calls recorded in SOFTWARE_AUDIT.md. No assertion that a particular flash/BUSY duration occurred on a device.
- Disposition: preserve M2 behavior; measure/fault-test these boundaries before claiming hard real-time/nonblocking guarantees. App fake transport tests deliberately exclude them. Physical verification NOT RUN.

## ERR-009 — RadioLib default SPI path allocates scratch buffers

- First seen: 2026-11-12, iteration 006; severity LOW; status OPEN (dependency allocation risk; no allocation failure observed).
- Source evidence: RadioLib 7.8.1 BuildOpt.h defaults RADIOLIB_STATIC_ONLY=0; Module::SPItransferStream uses new[]/delete[] scratch buffers. Fixed application buffers are not a whole-firmware allocation-free guarantee.
- Disposition: retain the pinned driver/memory mode for this behavior-preserving seam task. A future static-buffer change must review all command bounds and stack budget; no dependency upgrade or allocation-failure behavior claimed verified.

### Status note — iteration 049, 2026-12-09

FIXED — UNVERIFIED on the boards. The firmware environment builds
RadioLib with `RADIOLIB_STATIC_ONLY=1` (ADR-056). `Module::SPItransferStream`
then uses two 268-byte stack arrays (`RADIOLIB_STATIC_SPI_ARRAY_SIZE`)
instead of `new[]` and `delete[]`. The largest transfer, a 237 B secure
packet with its command bytes, fits. `Sx1262Hardware` asserts the flag
at compile time. The loop-task stack margin is reported by
`SECURITY_MEMORY` and is NOT MEASURED.

## ERR-010 — Logger capacity check does not prove nonblocking SDK I/O

- First seen: 2026-11-12, iteration 006; severity LOW; status OPEN (SDK timing limitation).
- Source evidence: installed HWCDC availableForWrite/write use a mutex timeout (default 100 ms), and write can retry timed ring-buffer sends. A capacity check can race with SDK state/backpressure.
- Disposition: correct documentation's hard nonblocking claim; test the production queue with deterministic capacity/short writes. USB/UART mutex timing and backpressure latency remain unmeasured. No serial setting changed in this task.

## ERR-011 — Production log-format macros hidden by legacy MinGW header

- First seen: 2026-11-12 14:37 WIB, iteration 006; severity MEDIUM; status OPEN.
- Reproduction: compile actual ClientApp and SerialLogger via native target. MinGW 6.3.0 `<inttypes.h>` hides PRIu32/PRIu64/PRId64 in C++ unless __STDC_FORMAT_MACROS is defined; compilation fails before any tests run.
- Log: `logs/test/iteration-006-native.log`; native command exit 1, six errored suites/zero executed cases.
- Fix proposed: use standard C++ `<cinttypes>` in the two production .cpp files, preserving log format and state behavior. Verification pending.

### ERR-011 verification — iteration 007

Status CLOSED — VERIFIED. ClientApp/SerialLogger now include C++ `<cinttypes>`; no format string or application statement changed. `pio test -e native` through installed Python, exit 0, 92/92 pass in `logs/test/iteration-007-native.log`; actual formatter prefix/N/A checks pass. ESP32 build exit 0 in `logs/build/iteration-007-esp32.log`. No physical serial test performed. ERR-008/009/010 remain explicit limitations, not claimed fixed by the fake transport.

## ERR-012 — Added historical notice used mixed line endings

- First seen: 2026-11-12, iteration 007 diff review; severity LOW; status FIXED — UNVERIFIED at this checkpoint.
- Reproduction: Git no-index --check with core.autocrlf=false reported two CR-at-EOL trailing-whitespace lines in the newly added IMPLEMENTATION_REPORT historical notice; exit 3 (differences plus whitespace diagnostics).
- Exact failed-check output: `logs/build/iteration-007-diff-check-initial.log`. Source/firmware/tests were unaffected.
- Fix: normalize the two added CRLF notice lines to the existing report's LF style; historical content retained. Final diff check/review evidence will be in `logs/build/iteration-007-review.log` and `iteration-007-diff-check.log`.

### ERR-012 verification — iteration 007

Status CLOSED — VERIFIED. The original historical report body is retained byte-for-byte with only the two LF notice lines inserted. Final Git no-index --check returned 1 (differences expected) with no whitespace output; explicit added-line whitespace/conflict checks passed. See `logs/build/iteration-007-review.log`. No firmware source changed.

## ERR-013 — Migration equivalence checker renamed a preserved storage literal

- First seen: 2026-11-12, iteration 008; severity LOW; status CLOSED — VERIFIED.
- Reproduction: the initial static comparison mechanically renamed the legacy namespace inside its expected string literal, even though the migration intentionally retains those bytes. It reported an unexpected NVS source change; no firmware/runtime defect was reproduced.
- Initial output: `logs/build/iteration-008-behavior-equivalence-initial.log`, checker exit 1.
- Fix: protect the original literal in the expected model, compare numeric compatibility bytes directly, then compare normalized source bodies after only the audited namespace/macro substitutions. No source repair was needed.
- Verification: checker exit 0 in `logs/build/iteration-008-behavior-equivalence.log`, 35 production/header/test files covered; wire/profile/versions/state logic/storage calls remain equivalent. Physical NVS behavior remains unverified.

## ERR-014 — Staged scanner confused HTTPS URLs with drive paths

- First seen: 2026-11-12, iteration 008; severity LOW; status CLOSED — VERIFIED after corrected scan.
- Reproduction: the initial staged-blob checker returned 1 and classified 14 files containing public HTTPS links as workstation paths because an unbounded drive-letter expression matched a URL suffix. The evidence contained no actual private path.
- Fix: require a drive-path token boundary; retain the identity, credential, private-address, filename and source-fingerprint checks. No firmware or public URL changed.
- Initial/corrected output: `logs/build/iteration-008-staged-scan.log`; corrected results: `logs/build/iteration-008-staged-review.json`.
- Two attempted reads of nonexistent Chinese build/error record counterparts also failed; the directory inventory confirms English holds those canonical chronological records. Chinese progress/decision documentation carries the migration summary.

### ERR-006 recurrence — iteration 008 final log inspection

A final Python `Path.read_text()` inspection without an encoding returned exit 1 while reading the UTF-8 ESP32 log under the Windows cp1252 default: UnicodeDecodeError, byte 0x90 at offset 15464. This was a log-reader failure, not a firmware build/test failure. Re-reading with `Get-Content -Encoding utf8 logs/build/iteration-008-esp32.log -Tail 11` exited 0 and showed SUCCESS / one environment succeeded. Keep explicit UTF-8 for evidence readers; the original successful log remains unchanged.

### Iteration 009 inspection note

An artifact-presence probe during the still-running ESP32 compile found no firmware.bin yet. It was a premature inspection, not a compiler error; the subsequent build exited 0 and generated the application/factory binaries (`logs/build/iteration-009-esp32.log`). No repair was needed. Known ERR-005 CDC warning remains present; physical serial verification is still open.

## ERR-015 — Captured PlatformIO display whitespace failed staging check

- First seen 2026-11-12, iteration 009; severity LOW; status FIXED — UNVERIFIED at this checkpoint.
- Reproduction: `git diff --cached --check` returned 2 for trailing display spaces in ESP32 package/metrics output and a final blank line in the toolchain log. Native/ESP32 commands had already passed; source was unaffected.
- Initial diagnostics: `logs/build/iteration-009-diff-check-initial.log` (only incidental display whitespace normalized); exact original command outputs remain privately retained outside publication.
- Fix: normalize line endings/trailing display spaces/blank EOF in the three new command logs; retain all output lines, codes, values, warnings and PASS/FAIL evidence. No historical log or production/test source modified.
- Verification: final staged check and publication audit pending below; no repeat compile needed for log formatting.

### ERR-015 verification — iteration 009

Status CLOSED — VERIFIED. Corrected `git diff --cached --check` exited 0 without diagnostics. Staged-blob security/history/source-hash/link/fact checks pass (`logs/build/iteration-009-review.json`); all 43 compiled source/test/config/version entries match. Only publication display formatting changed; no source rebuild/retest was necessary.

### Iteration 010 verification checkpoint

No firmware/native test failure or new compiler warning occurred in the first verification run: ESP32 exit 0, native 219/219 exit 0 (`logs/build/iteration-010-esp32.log`, `logs/test/iteration-010-native.log`). Warning-message comparison against iteration 009 retains only known ERR-005 USB CDC warning. ERR-008 synchronous NVS/RadioLib operations, ERR-009 dependency allocation and ERR-010 SDK serial timing remain open; store fake does not validate those dependencies. The preliminary optional lookup of a not-yet-existing fake file returned 1; the inspected inventory confirmed absence before creating it, with no source/build fix required. No physical NVS/RF test or flash-failure observation occurred.

## ERR-016 - Restricted shell read requests stalled before output

- First seen 2026-11-12, iteration011; severity LOW; environment issue, root cause UNKNOWN; status WORKAROUND VERIFIED, underlying cause unresolved.
- Reproduction: restricted request-attachment/repository reads with default and login=false invocation returned running sessions but no output; interrupted both with Ctrl-C, each exit1. Whether individual shell commands began is NOT AVAILABLE; no source was modified by these read requests.
- Normal host-shell retry of the same read-only inspection exited0 and exposed the expected baseline. Subsequent work uses reviewed host execution for existing SDK/tool access. No approval review rejection or bypass was involved.
- Evidence: `logs/build/iteration-011-runner-preflight.log`; no build/test/physical result inferred.

## ERR-017 - Native Unity did not enable requested 64-bit assertions

- First seen iteration011, 2026-11-12; severity LOW, test environment; status FIXED - UNVERIFIED at this checkpoint.
- Reproduction: native runtime suite compiles with TEST_ASSERT_EQUAL_UINT64 while Unity on this 32-bit MinGW defaults to no UNITY_SUPPORT_64. Macro expands to UnityStrErr64 failure without reading expected/actual, producing -Werror unused-variable for rx. Runtime tests did not execute; all219 old cases passed.
- Evidence: `logs/test/iteration-011-native.log` exit1; actual installed Unity unity_internals.h support guard and unsupported-64 macro inspected.
- Fix: define UNITY_SUPPORT_64 for the native environment (framework and tests consistently), retain full-width comparisons and every case; add fixture lifecycle invariants. Production and ESP32 flags unchanged. Verification pending corrected native rerun; no application defect claimed.

### ERR-017 verification - iteration011

Status CLOSED - VERIFIED. With native UNITY_SUPPORT_64 applied consistently, the unchanged full-width assertions compile and all47 runtime cases plus219 regressions pass, exit0 (`logs/test/iteration-011-native-retry.log`). No case or assertion removed; initial failed log retained. No firmware policy fix or physical claim.

## ERR-018 — Probe launcher setup failures

Iteration012, environment/tooling, CLOSED — VERIFIED for version probes. Initial Python subprocess pio --version could not launch (WinError2); exit1 before probes/audit saved. Get-Command pio confirmed absent from PATH; installed <PLATFORMIO_HOME>/penv/Scripts/pio.exe exists. A subsequent evidence script failed parsing a non-ASCII bytes literal (SyntaxError, exit1; no commands executed). Corrected UTF-8 encoding/resolved executable yields four exit0 version probes in logs/build/iteration-012-toolchain.log. No dependency installation/change or production defect. Baseline ELF probe output/exit separately retained in iteration-012-memory-baseline.log.

### ERR-018 ELF probe correction

Initial GDB printf expressions lost inner quotes in Windows argument handling (exit1, iteration-012-memory-baseline.log). Replaced quoted printf with plain p sizeof expressions; actual corrected result in iteration-012-memory-baseline-retry.log. No source change from this probe.

## ERR-019 — Unbounded session-ID generation

REPRODUCED, correction pending. Baseline actual freshBootId on zero, previous100, alternating0/100 did not return before a native-only guard interrupted64 raw calls. python tools/reproduce_boot_id_liveness.py exit0 proves rejection continuation, without an infinite run; logs/test/iteration-012-boot-probe.log. Two actual runtime boot regression tests also fail guard64. Root cause: rejection loop lacks attempt bound and return-failure contract. Affected boot and sequence rotation; no physical entropy failure claimed.

## ERR-020 — Stale runtime timestamps across synchronous dependencies

REPRODUCED, correction pending. pio test -e native -f test_runtime_reliability exit1, logs/test/iteration-012-reproduction.log: delayed RX read accepts ACK beyond deadline; delayed finishTX anchors ACK window too early; save/stop can consume100ms reboot interval; reset check ignores elapsed serial waits. Test stimuli READ/FINISH_TX20us, WRITE/STANDBY200000us, output wait150000us are simulated inputs, not hardware measurements. Root cause: one pre-poll micros snapshot reused throughout loop. Initial wrap test additionally used a Client fixture whose dueHELLO started before reboot (existing app-before-command policy); change fixture to Gateway to isolate reset wrap, rerun before production correction. No production change to that ordering proposed.

### ERR-019/020 verification — Iteration012

CLOSED — VERIFIED for reproduced firmware paths. Corrected focused10/10 exit0, then all290/290 native cases and ESP32 build exit0. No old266 test cpp/name/result changed. Raw RNG bound8, zero sentinel/counter preservation/app1s retry/TX suppression verified at boot/rollover/recovery. Post-poll/app, post-stop arming and post-drain reset timestamps fix reproduced staleness, including wrap. logs/test/iteration-012-focused.log, iteration-012-native.log and logs/build/iteration-012-esp32.log; delays are simulated. No hard real-time/entropy/hardware claim. ERR-018 corrected GDB retry exit0; an incidental rg filename wildcard lookup was rejected on Windows, corrected by explicit filenames with no source impact.

## ERR-021 — Unbounded upstream TX BUSY-ramp dependency path

OPEN — SOURCE-IDENTIFIED RISK, NOT PHYSICALLY REPRODUCED. RadioLib7.8.1 PhysicalLayer.startTransmit -> SX126x.launchMode TX has a separate while(BUSY) yield loop at SX126x.cpp1121–1123 without timeout, after setTx returns. Module's pre/post transfer1000ms checks do not bound this later loop; driver2s deadline cannot preempt it. SPI transaction locks may also wait portMAX_DELAY. Reproduce on hardware only after safe assembly/fault-injection setup; native fakes do not execute these dependency internals. No third-party patch/flag/version change in012; source fingerprints and inventory in DEPENDENCY_BUDGET_AUDIT.md. Hard runtime latency acceptance remains blocked on disposition/measurement; audit/software regression completion does not close this risk.

### ERR-008/009/010 dependency clarification — Iteration012

Still OPEN. Installed IDF5.5.5 nvs_commit is no-op after validation; set_blob does flash work under NVS locks. HWCDC available/write mutex default100ms, connected write consecutive-failure cap20; no measured end-to-end guarantee. RadioLib repeated two-buffer new[] scratch per command, no local recoverable allocation failure handling; STATIC_ONLY moves536 bytes to automatic buffers and leaves other SDK/HAL allocations, so unchanged. Static size is not peak heap/stack. See audit for exact sources, call sites and measurement plan. ERR-005 USB physical warning remains.

### Status note — iteration 049, 2026-12-09

MITIGATED — UNVERIFIED on the boards. The RadioLib BUSY loop is still
unbounded inside the dependency. Since `0.3.0-alpha.1` the firmware adds
the Arduino loop task to the ESP-IDF task watchdog at setup
(`ADAPTIVE_LORA_LOOP_WATCHDOG`, default 1). The installed core configures
a 5 s timeout with a panic, so a loop held in that wait resets the board
instead of hanging. `status` reports `loop_watchdog=1`. Only the single
wire-v7 TX path remains, and it checks the slot deadline before SET_TX.
A stuck BUSY line on a fixture (B6) is still needed to observe the reset.

### Status note — iteration 052, 2026-12-10

The loop watchdog now starts at the end of setup instead of its start
(ERR-098, ADR-061). It still covers every loop pass, so the TX launch
wait of this entry still resets the board after 5 s. A stuck BUSY line on
a fixture (B6) is still needed to observe the reset.

## ERR-022 - Capture interruption reported as successful completion

REPRODUCED, correction pending, Iteration013. Exact012 tools/capture_bench.py executed with fake serial objects and an injected KeyboardInterrupt: exit0, errors=[], no interruption marker, no chunk timestamp files. No physical port opened. Evidence logs/test/iteration-013-capture-reproduction.log. Root cause: interrupt except branch passes without recording incomplete state. Missing timestamp/offset and final-fragment evidence also prevents reliable CSV extraction; bounded4096-byte raw streaming itself is preserved.

### Iteration013 source-access/tool observations

Legacy vendor PDF URLs returned HTML/failed fetch; current official product-page download succeeds (hash/pages in readiness record). No hardware verification inferred. Installed esptool5.3 wrapper help emits a deprecation notice for esptool.py; supported syntax used for offline help only, no flash command executed. Read-only port enumeration exit0/no ports found. Physical dependencies remain unverified.

### ERR-022 verification - Iteration013

CLOSED - VERIFIED for host capture behavior.13/13 focused fake-port tests exit0 (logs/test/iteration-013-capture.log). Ctrl-C now records INTERRUPTED/exit130; IO/short-write/unjoined/finalization errors cannot report COMPLETE, hard termination retains initialRUNNING. Byte/hash/offset/time/tail evidence and single-board mode added for actual acceptance requirements. No real port opened, no firmware/native change; all290 native and ESP32 reruns exit0. Raw capture can still lose bytes before host read; final status/backpressure/reset/fragment review remains mandatory, not an automatic RF PASS.

## ERR-023 - SDK startup can format NVS before Runtime

OPEN - SOURCE-IDENTIFIED PRESERVATION RISK, NOT PHYSICALLY EXERCISED. Installed Arduino3.3.11 initArduino (esp32-hal-misc.c331-337) calls nvs_flash_init before FirmwareRuntime and erases the NVS partition/retries on NO_FREE_PAGES or NEW_VERSION_FOUND. Store-level native tests do not execute this SDK startup. A non-overlapping upload alone cannot promise retention across first application boot. Disposition in013 is mandatory private full-flash/NVS backup and verified recovery before that boot; secure/encrypted/incompatible layouts halt the plaintext procedure. No SDK/firmware patch and no erasure performed. Physical corruption/SDK-formatting/power-loss/restore evidence remains NOT RUN; see BENCH_RUNBOOK single-board branch.

### ERR-021 / hardware acceptance hold - Iteration013

Still OPEN; exact path/conditions/watchdog/defaults/options documented in DEPENDENCY_BUDGET_AUDIT.md. No source risk is reclassified as a physical failure. Unattended/stuck-BUSY recovery acceptance held; normal attended observations cannot close it. All board/revision/continuity/USB/supply/oscillator/antenna/regulatory and controlled RF/NVS fixture gates remain unverified. Incremental013 build emits no warning, but ERR-005 and other dependency/physical limits are not closed.

### Status note — iteration 049, 2026-12-09

FIXED — UNVERIFIED on the boards. The role and credential records moved
to a dedicated 20 KiB NVS partition, `alora_nvs` at 0x670000, defined in
`partitions.csv` (ADR-057). `PreferencesConfigStorage` opens it with
`Preferences::begin(name, readOnly, "alora_nvs")`, which initializes that
partition without erasing it. `initArduino` still initializes and may
format only the default `nvs` partition, which the firmware no longer
reads. `tools/install_secure_nvs.py` installs into `alora_nvs` and, with
`--from-default-nvs`, copies the record of a board provisioned before
`0.3.0`. The backup procedure is no longer part of the operator flow.
Erasing the default `nvs` on a provisioned board (B6) remains to be
observed.

### Status note — iteration 052, 2026-12-10

The fix is now tested at the adapter on the host. The native build
compiles `PreferencesConfigStorage` against a host `Preferences`
stand-in that records each partition label (ADR-062).
`test_firmware_adapter_uses_only_the_dedicated_partition` checks that
every open names `alora_nvs` and that a role record that an older image
wrote to the default `nvs` is not read. It fails when the adapter omits
the label. The erase test on a board is still pending (B6).
[Mutation runs](../../logs/test/iteration-052-mutations.log)

## ERR-024 - Publication auto-review did not recognize attached authorization

Iteration013, environment/approval, status RETRY PENDING after evidence check. Combined preflight/commit/push request was rejected before CreateProcess; no command/commit/push executed. Review reason: no current user publication authorization recognized, citing the conditional no-commit rule. Read-only recheck of the current user attachment Stage8 explicitly confirms "After successful validation, commit and automatically push" to the authorized Adaptive-LoRa remote and the recommended docs commit. HEAD remains9341e7c0016c66fd9316d489ccfca00a646ae2cb on013, reviewed work preserved. A narrower explicit publication request will include that evidence; no force/merge/PR or indirect bypass is authorized.

### ERR-024 verification - Iteration013

CLOSED - VERIFIED. After read-only recheck of the current user attachment Stage8, explicit commit and push requests including that authorization were approved. Requested implementation commit/push each exited0; independent ls-remote exit0 matches local HEAD. No rejected command executed, no indirect bypass/force/merge/PR. Actual verified refs/commands in iteration-013-publication-receipt.json; source/tests unchanged.

## Iteration013 main-integration environment and verification checkpoint

2026-11-13. No ESP32 build, native test or capture test failure: required commands all exit0,290/290 native and13/13 fake-port capture PASS. Logs/results use the `iteration-013-main-integration-` prefix under logs/build and logs/test. No merge conflicts: main-only merge commits introduce no file changes relative to the common ancestor.

ERR-001/016 environment recurrence: the initial restricted batched inspection exited1. PowerShell reported InitializeDefaultDrives/FileSystem provider failure; git fetch reported cannot open .git/FETCH_HEAD: Permission denied, and ls-remote reported getaddrinfo thread failed to start. Approved host-shell retry of fetch/ls-remote exited0 and verified both expected heads; no repository content was modified by the failed read/fetch attempt. Workaround VERIFIED; restricted-runner cause remains unresolved.

ERR-006 encoding recurrence: initial Python document dump exited1 with UnicodeEncodeError under Windows cp1252 on U+2192 after successful read-only Git/tree checks. Retried with `python -X utf8 -`, exit0; subsequent evidence reads/writes use explicit UTF-8. No document bytes or firmware behavior changed by the failed inspection.

Existing ERR-005/008/009/010/021/023 and physical NVS/reset/USB/SPI/IRQ/RF/entropy/heap/stack holds remain open. Software integration is not a physical reproduction, dependency timing guarantee or hardware acceptance. Automatic branch deletion is false; historical branches must remain after merge.

## ERR-025 - Iteration014 audit tooling and native fixture setup

2026-11-17 client date. Initial Windows rg paths with literal *.h/*.cpp components returned os error123/exit1; directory search with -g patterns succeeded. Unauthenticated vendor GitHub tree retrieval returned HTTP403/rate limit; authenticated gh api succeeded. Bundled/system Python had no fitz; first unpinned renderer install was cancelled (exit1) after selecting unnecessary optional dependencies, and isolated PyMuPDF1.26.6 --no-deps installed successfully. An attempted private run_validation.py invocation before that helper existed exited2; no validation ran from it. The helper was then created under ignored .pio and used for actual recorded commands. No firmware or dependency library was changed by these probes.

First migrated S3 build exit0, but native compilation exit1 because test/support/platform/RadioLib.h defined RADIOLIB_IRQ_RX_DEFAULT_FLAGS twice. Evidence logs/test/iteration-014-migrated-native.log and -result.json (recorded at command completion). The duplicate literal was removed, retaining the expression verified against pinned PhysicalLayer.h. Firmware was unaffected; all tests/assertions remain. Status: corrected fixture, full verification pending.

### ERR-025 verification - Iteration014

Corrected native fixture is CLOSED - VERIFIED. `pio test -e native` exit0,302/302 PASS (all290 original names/order retained plus12 adapter cases); capture13/13 exit0; S3 rebuild exit0. Full logs/results: iteration-014-retry-native/capture under logs/test and retry-esp32 under logs/build. Initial migrated-native failure is retained. No test assertion removed; one expected selected-driver label changed for the new target. Final S3 logs contain no compiler warning/error matches.

### ERR-021 / ERR-023 migration assessment - Iteration014

Both remain OPEN. SX1262 uses the same pinned SX126x.launchMode BUSY-ramp loop after setTx; driver deadlines cannot preempt it. V3.2 changes neither this dependency nor its watchdog policy. SDK pre-Runtime NVS initialization/formatting is still present. Require same-board backups before app boot and controlled recovery evidence. Previous HWCDC-specific ERR-005 context is historical after the UART0 selection, without claiming the old physical issue was fixed. ERR-008/009 synchronous operations/allocations remain; ERR-010 now requires UART mutex/uart_write_bytes assessment and physical serial timing rather than transferring old CDC observations. No physical failure/measurement was produced in this iteration.

### ERR-025 exit-code clarification

The earlier helper-note exit2 was not the observed tool wrapper status. The missing-file batch returned exit1 and Python printed Errno2 (file not found); that OS error number must not be presented as the measured process exit. No test ran from that invocation. The actual recorded build/native/capture exit codes in their result JSON remain unchanged.


## ERR-026 — Iteration 015 new Chinese research link

REPRODUCED; correction awaiting rerun. The first documentation checker suite
exited 1: five cases passed and two repository-fixture cases failed because
new docs/zh-CN/TDMA_FEASIBILITY.md linked to a nonexistent local
MILESTONE_TASKS.md. Running the checker directly also exited 1 with that
single broken link. Reproduce with `<PIO_PYTHON> -m unittest discover -s tools
-p test_check_consistency.py -v` or `<PIO_PYTHON> tools/check_consistency.py`.
Correction points to the existing canonical ../en/MILESTONE_TASKS.md, without
creating a redundant translated roadmap. Initial complete output is preserved
in logs/test/iteration-015-verification-consistency-tests.log and its result
JSON. No firmware/test assertion was weakened; production code is unchanged.

### Iteration 015 tool-access and inspection notes

One authorized validation launcher was rejected before execution because
automatic approval review hit an account usage limit, explicitly not an unsafe
action finding. The resumed authorization check succeeded; the launcher was
then created and executed. That rejected attempt produced no build/test result.
An inspection glob passed as a Windows rg filename returned OS error 123;
explicit paths corrected the lookup. A probe for a Chinese BUILD_MEMORY file
reported it absent; canonical chronological memory remains English. Neither
inspection issue changed firmware or invalidated executed test results.


### ERR-026 second-run checker correction

The link correction removed the broken-target error. The second suite still
exited 1 (five passed/two failed): the newly generalized firmware-reference
regex also matched the suffix in Esp32Firmware and consumed following prose
as a version. Added a word boundary to the English field name; validation
of explicit firmware/protocol fields remains required. Both failed run logs
are retained, the second under iteration-015-corrected-consistency-tests.
This is a checker defect, not a firmware defect; final rerun follows.


### ERR-026 verification — CLOSED, 2026-11-18

Final consistency suite exit 0, 7/7 PASS; direct checker exit 0. Logs/results:
logs/test/iteration-015-final-consistency-tests* and final-consistency*.
All negative fixtures remain asserted; both failed attempts are preserved.

### ERR-006 recurrence — package inventory encoding, Iteration 015

Initial `pio pkg list -e heltec_wifi_lora_32_V3` exited 1 with
UnicodeEncodeError while printing its tree in a legacy console. Complete
output remains in logs/build/iteration-015-toolchain.log. Repeating S3 and
native inventories with PYTHONUTF8=1/PYTHONIOENCODING=utf-8 each exited 0;
logs/build/iteration-015-packages-utf8.log. This was metadata display, not a
firmware build failure or dependency upgrade. Package listing includes shared
installed packages; it is not a claim that all listed packages are linked.

### Iteration 015 unresolved dependency and hardware findings

ERR-008/009/010/021/023 remain OPEN. Current S3 watchdog, UART, allocation and
NVS source review/resources are appended to DEPENDENCY_BUDGET_AUDIT.md;
BENCH_RUNBOOK.md specifies the unexecuted ERR-021 fixture and recovery gate.
Native eviction/reboot characterization is expected M2 behavior; it limits
future DATA delivery guarantees, without changing production policy. No new
production defect was reproduced and no physical failure was observed.


### ERR-015 recurrence — Iteration 015 staged log formatting

Second commit staged check `git diff --cached --check` exited 2 because the
new packages-utf8 log had an extra blank line at EOF. Original bytes retained
privately in .pio/iteration-015/packages-utf8-original.log; normalized only
trailing display whitespace/EOF, preserving package output and exit codes.
Restaged check follows; this is publication formatting, not a build/test failure.


### ERR-015 Iteration 015 verification — CLOSED

Restaged `git diff --cached --check` exited 0. Second scoped commit ba56667
succeeded. Only the new log EOF changed; all actual package records remain.


## ERR-027 — Iteration 016 native helper name collision

Initial `pio test -e native` exited 1. The OLED fixture helper `resetTest`
collided with a Unity symbol. Renamed the test-only helper to
`resetOledFixture`. Corrected native run exited 0 with 316/316 passing.
See logs/test/iteration-016-first-native.log and corrected-native.log with
their iteration prefixes. No production failure was observed.

## ERR-028 — Iteration 016 shared PlatformIO build output

The first OLED build exited 1 when generated FrameworkArduino dependency
paths disappeared during overlapping PlatformIO operations. The missing
files occurred during framework compilation. A sequential rebuild of both
variants is underway. Initial output remains in
logs/build/iteration-016-first-oled.log. The first display-disabled build
also pulled in Wire through dependency discovery despite the preprocessor
guard. The default environment now excludes Wire explicitly. The separate
OLED environment includes it.

### Iteration 016 physical evidence and dependency holds

The host listed Bluetooth ports only. No device ROM, OLED, NVS, power,
link or RF measurements were taken. ERR-008/009/010/021/023 stay open.
Arduino Wire accepts an I²C timeout, while its SDK/locks still need measured
latency. The new display work therefore runs last and is suppressed in
known TX, ACK-wait and reboot windows. RX IRQ arrival during a transfer
remains possible. Do not claim isolated bench timings from native tests.


### ERR-028 verification — CLOSED for the build

Running the display-disabled and OLED-enabled builds sequentially completed
with exit 0. The disabled image has no Wire or display service symbols.
The opt-in image links both. Keep the retained first build and corrected
logs for comparison. Physical Wire and OLED timing remain unmeasured.

A restricted Windows CIM retry reported access denied. An approved read-only
CIM enumeration succeeded and again found Bluetooth serial ports only. The
runtime has not been connected to a board.


### Iteration 016.1 bench status and ERR-008 clarification

`pio device list` exited 0 and listed six Bluetooth virtual ports. It did
not show a CP2102 port. The transcript does not diagnose a cable or driver
fault. Hardware instance IDs are sanitized in logs/test/iteration-016.1-verification-ports.log.
No port was opened. Windows troubleshooting is in BENCH_RUNBOOK.md.

Source review found no reproduced OLED/radio defect. Wire's 3 ms timeout
covers individual backend operations and leaves lock waits outside the
budget. Gateway DIO1 service can be delayed during an RX-overlapping display
write. Measure it as described in DEPENDENCY_BUDGET_AUDIT.md. ERR-008,
ERR-021 and ERR-023 are still open. One repository inspection used the
unsupported Windows rg filename glob README* (OS error 123). The explicit
README paths corrected that lookup. All required builds and tests exited 0.

## ERR-029 — Iteration 019 native timing and serial fixtures

First `pio test -e native` exited 1. The old schema-1 config fixture treated
5,000 ms as the default. OLED and runtime fixtures still advanced to 1 s
ACK deadlines. The new scheduled fixture expected `result` immediately
after the event field, although the logger inserts identity and PHY fields.
PlatformIO also printed `Program received signal SIGINT (Interrupt)` for
the failing config-store suite. Full output is preserved in
`logs/test/iteration-019-verification-native.log`.

The next run kept the old NVS fixture explicitly, advanced timing to the
restored boundaries and matched diagnostics by record. It exited 1 with two
scheduled log assertions still failing because two simulated boards wrote
partial records to the same UART shim. PlatformIO reported SIGINT for that
suite. See `logs/test/iteration-019-final-native.log`. Serialize the two
fake UART drains and keep each complete record. The release run exited 0
with 333/333 cases, no failures or skips.

## ERR-030 — RadioLib retains low-power OCP after 22 dBm PA setup

Inspect pinned RadioLib 7.8.1 `SX126x.cpp` LoRa initialization and
`SX126x_config.cpp::setOutputPower`. Common initialization sets 60 mA, and
the PA change restores the previous OCP register. Semtech's SX1262
high-power `SetPaConfig` default is 140 mA. The firmware now explicitly
sets 140 mA after successful `begin()`. An injected OCP error suppresses
header, CRC and IRQ initialization. The three release builds and adapter
tests passed. Actual power, current and supply headroom still need a loaded
board measurement. ERR-021 and ERR-023 remain open.

### Iteration 019 audit tooling notes

PowerShell rejected a brace-expanded filename list; use separate explicit
paths. Windows `rg` rejected `README*` and a test directory argument ending
in `*`; use explicit paths or a `-g` filter. The first `Get-ChildItem`
probe for `.github/workflows` found no directory. A probe for an Iteration
018 scenario filename also found no file at that name. These lookups had no
effect on source or validation. The first staged whitespace check found a
trailing blank line in the Chinese architecture doc. Removing it cleared
the check. No physical errors were injected on a board.

## ERR-031 — Compiler compatibility in the v3 envelope and mask code

The first `pio run -e heltec_wifi_lora_32_V3_multiclient` exited 1. The
Arduino header defines `bit(...)` as a macro, which expanded the same-named
helper when `main.cpp` included the runtime. Renamed the helper to `slotBit`.
The first targeted native run also exited 1 because the installed GCC 6
treated `[[fallthrough]]` as an ignored attribute under `-Werror`. Combined
the REQUEST/DATA cases with an explicit REQUEST length test. Initial logs
are `logs/build/iteration-020-initial-multiclient.log` and
`logs/test/iteration-020-probe-link.log`.

## ERR-032 — Native runtime fixture stopped draining serial too early

The first `pio test -e native_multiclient` recorded one failing gateway
assertion before the pending `APP_PAYLOAD` line had drained through the
64-byte test UART. PlatformIO also printed `CTRL_BREAK_EVENT` for the
failed executable. Extend only the fixture's drain budget. The client
wire test and invalid-configuration test passed in that run. See
`logs/test/iteration-020-probe2-runtime.log`.

### Iteration 020 timing limits and tooling

The 1 s target cannot contain even one eight-byte client under the complete
50 ms-guard retry calendar. The firmware rejects a forced 1 s period for
the shipped roster and computes the documented 6,516 ms period. This is
an admission result. Radio turnaround, BUSY delays and the guard still need
physical measurement. ERR-021 and ERR-023 remain open. A Windows `rg` path
with a wildcard returned error 123; the directory plus `-g` form succeeded.

### Iteration 020.1 OLED timing review

The original display gate only excluded current radio TX and the M2 client
ACK wait. That condition would allow OLED work during v3 peer phases after
an early local ACK. The combined build uses the complete v3 calendar and
checks the available time twice. Native tests inject a 10,001 µs display
step in provisioning and in a gateway quiet tail. Both latch
`service_budget_overrun`. The gateway still starts its next beacon with the
same roster. See `logs/test/iteration-020.1-final-runtime-oled.log`.

All build and test runs for this iteration completed successfully. Physical
Wire call duration, recovery from SDK locks, and RF IRQ latency remain
unmeasured. ERR-021 and ERR-023 remain open.

### Iteration 020.1 follow-up — Rebuilt OLED image fingerprint

After removing the redundant target, `pio run -e heltec_wifi_lora_32_V3_multiclient_oled`
exited 0. The previous image SHA-256 was
`2645f3ab2b408c47c28e1faf02f84cbd8321c512ae7d87349dd35975b93603af`.
The rebuilt SHA-256 is
`bb4e8dcdca24641bb1e915ce5f99b1fdbce5bd30d9733ba5fe84fd6a80df4076`.
The resolved OLED options, source and reported image sizes match. The
original binary was not retained for byte comparison, so the cause of the
digest difference was not established. Native and host regressions passed.

## ERR-033 — v3 Client OLED can stay dark before synchronization

An operator reported that the Gateway display worked while the Client
display stayed dark. The v3 runtime previously started Client RX before the
panel could draw, then blocked display service without a beacon anchor.
The new cold-boot assertion reproduced this in
`logs/test/iteration-020.1-client-boot-repro-runtime-oled.log`, with
`pio test -e native_multiclient_oled` exiting 1. The v3 OLED Client now
has a bounded standby window for its first WAIT screen and starts RX on
display readiness, display failure or timeout. Physical diagnosis of the
reported Client board remains pending.

## ERR-034 — v3 OLED page numbers skip when the radio defers a repaint

The operator reported out-of-order pages and uneven dwell on both roles.
The renderer derived its page from monotonic uptime. A simulated refresh
pause past two page boundaries showed ACK where DATA should have followed
LINK. Reproduced with `pio test -e native_multiclient_oled` (exit 1), in
`logs/test/iteration-020.1-page-retry-baseline-runtime-oled.log`. The
default full calendar also left too little tail to ensure progress: at
nominal completion times the Client's quiet-tail gate could close before
it opened. Page order now follows completed draws. The OLED gateway adds a
150 ms tail to the derived period. Native tests cover a split repaint and
the full roster's tail on both roles. Physical duration remains unmeasured.

## ERR-035 — Gateway opened a retry receive slot after a failed bitmap TX

A fake radio discarded the initial DATA, then returned a TX error for the
bitmap which granted a retry. An injected DATA in the would-be retry slot
still reached the gateway application. Reproduced with
`pio test -e native -f test_multiclient_link` (exit 1), in
`logs/test/iteration-020.1-page-retry-baseline-link.log`. The gateway now
requires timely TX_DONE for that frame and feedback round. Regressions
also cover completion after the retry slot has started. This is host evidence.

### Iteration 020.1 v3 OLED reaudit tooling

- The first baseline runs could not create the installed PlatformIO
  `platforms.lock` under the workspace sandbox (both exit 1). The same
  commands reached the expected assertions with approved toolchain access.
  See `logs/test/iteration-020.1-page-retry-repro-runtime-oled.log` and
  `logs/test/iteration-020.1-page-retry-repro-link.log`.
- The first focused build applied `[[maybe_unused]]` to the formatter
  parameter. The native compiler rejected the attribute under `-Werror`
  (both exit 1). It now uses an explicit unused-parameter cast in the v1
  build. See `logs/test/iteration-020.1-page-retry-focused-runtime-oled.log`
  and `logs/test/iteration-020.1-page-retry-focused-link.log`.

## ERR-036 — Client OLED froze after loss of gateway beacons

The operator observed the display stuck at its current page after removing
Gateway power. The old guard depended on a new calendar even when the
local receiver was simply searching. The new outage regression withheld
beacons for 30 simulated seconds and observed zero page changes.
`pio test -e native_multiclient_oled` exited 1 in
`logs/test/iteration-020.1-outage-repro-runtime-oled.log`. The Client now
expires the TX calendar, keeps RX armed and advances pages while searching.
The regression also covers page 3, rejection of a stale beacon and
successful DATA/ACK delivery after Gateway restart.

## ERR-037 — Gateway OLED starvation and persistent display fault

The same baseline suite reproduced no Gateway repaint after a failed
beacon launch and no recovery from a transient I²C failure. The Gateway
now retains a conservative window for possible peer activity and services
the remaining tail. The display can retry after two seconds while radio
work keeps priority. The final host suite verifies both paths.

## ERR-038 — Old title characters could trigger OLED redraws

After the search path was enabled, the outage test detected an extra LINK
title write without a page change. The first two focused runs also used
the former first-page expectation for a client that can now rotate before
its first beacon. The v3 formatter overwrote a longer v1 title and left
its unused suffix after the NUL byte. The renderer compared and drew
those bytes. See `logs/test/iteration-020.1-outage-focused-runtime-oled.log`,
`logs/test/iteration-020.1-outage-focused2-runtime-oled.log` and
`logs/test/iteration-020.1-outage-focused3-runtime-oled.log` (exit 1).
Each role now formats its title once, and row comparison and rendering stop
at the terminator. The final runtime suite checks that title writes show
the right next page with at least five seconds of dwell.

## ERR-041 — v3 used service time for on-air completion

The gateway and client previously used the clock after radio polling
to anchor their calendar and validate received packets. Scheduler
delay, serial work and synchronous radio calls could move that value
outside a valid slot. DIO1 timestamps now drive v3 receive validation,
and real processing time still gates transmission. The native runtime
checks an artificial 30 ms service delay on valid completions.
Level-only fallback and physical capture error remain measurable risks.

## ERR-042 — Iteration 021 validation setup

- System Python had no PlatformIO module. The first three build
  and two native commands exited 1 before running PlatformIO.
  The `iteration-021-timing-*` transcripts remain under
  `logs/build` and `logs/test`. Rerunning with the installed
  PlatformIO interpreter reached the toolchain.
- The current-document fixture attempted to mutate protocol 1 after
  the default switched to v3. The first checker suite exited 1.
  The fixture now checks the v3 source definition and tests that the
  default build includes the display. See
  `logs/test/iteration-021-check-test_check_consistency.log`
  and `logs/test/iteration-021-final-test_check_consistency.log`.
- The installed MiKTeX PDF extractor could not read its registry
  configuration. The bundled Python reader extracted all four local
  research papers. It reported incomplete font-encoding support; the
  cited sections were readable. Extraction output stays under `.pio`.

## ERR-043 — Documentation audit verification setup

- The first `python -m platformio run -e <environment>` attempts for v3,
  v1 and v2 exited 1 because the sandbox blocked the PlatformIO package
  lock. See `logs/build/iteration-021-docs-audit-*.log`. The same commands
  succeeded with access to the installed toolchain. No source change was
  needed for the builds.
- The expanded link check passed on the real tree. Two of the first 12
  `test_check_consistency.py` cases failed because the temporary tree
  lacked the two test sources linked from the research map. The fixture
  now includes those paths. The rerun passed 12/12.

## ERR-044 — Native adaptive build compatibility

The first `pio test -e native_adaptive` exited 1 because MinGW 6.3
rejected `if constexpr`. A normal conditional with a compile-time
constant works with the installed toolchain. The second compile exited 1
because the native SX1262 recorder lacked `setSpreadingFactor`. The
recorder now forwards the test result and records the call. The third run
passed its initial five cases. See
`logs/test/iteration-022-first-native_adaptive.log`,
`logs/test/iteration-022-second-native_adaptive.log`, and
`logs/test/iteration-022-third-native_adaptive.log`.

The RadioLib retune call includes synchronous SPI. ERR-021 remains open.
The host traces exercise guarded retuning and recovery from a returned
error. No physical bound on BUSY waits or RX readiness was established.

## ERR-045 — Documentation preview

The first README preview and consistency check found unmatched math
fences. Closing each block with backticks fixed all three renderings in
each language. The first headless Chromium capture returned 4294930433
in the sandbox. The local preview succeeded with the approved browser
invocation. Visual review found missing arrowheads on grouped SVG paths.
Each connection now has its own path.

Two missing relative links are limited to frozen iteration 006 and 007
README snapshots. The current run-record template resolves, and the
original snapshots remain available. See
`logs/test/iteration-022-docs-inventory.log` and
`logs/test/iteration-022-docs-render-and-model.log`.

## ERR-046 — README pseudocode presentation

The original README put the algorithm inside a MathJax alignment block.
The GitHub screenshot showed the steps as centered text rather than a
code listing. The new README uses a fenced listing for the two roles and
reserves math blocks for equations. Local browser previews and a
Markdown structure check verified the corrected listing.

Follow-up: The fenced listing remained unsuitable for the research README.
The Gateway and Client algorithms were typeset from one LaTeX source with
symbolic SF, timing and bitmap operations. Both READMEs embed the PNG exports.

## ERR-047 — Figure verification tools on Windows

- Running the default `kpsewhich` and `pdftotext` resolved to MiKTeX and
  failed while it attempted to open its per-user registry or setup directory.
  The inventory query exited 1 and `pdftotext` terminated. The first PDF
  render also reported an underfull line. Using TinyTeX explicitly, removing
  paragraph justification in the figure, and rasterizing through bundled
  Poppler produced two clean pages, inspected as PNGs.
- In the escalated `cmd.exe` session, direct and `call` invocations of
  the quoted `%USERPROFILE%` PlatformIO Python path exited 1 before the
  runner started. Launching that interpreter with Python `subprocess.run`
  passed its arguments intact. All four ESP32 builds and all three native
  suites subsequently exited 0.
- `git diff --cached --check` flagged a trailing space from the TeX log.
  The new log was normalized to LF and its trailing whitespace trimmed.

## ERR-048 — Final ACK fault masked a successful DATA reception

The Gateway emitted link samples only after a timely final bitmap. Its
receipt state was also written from that sampling path, so a late fault
could hide an earlier accepted delivery and invalidate a receipt from the
next Request. The adaptive fake transport reproduces this by accepting
DATA in the first round and returning an error when the final ACK completes.
The test and the new 16 B roster test failed in
`logs/test/iteration-024-adr-repro-native_adaptive.log`.

The Gateway now records delivery when the application accepts DATA and
emits a final sample even on local timing failure. `timing=invalid` stays
in the delivery record but does not advance ADR. ACK completions outside
the receive window do not open retry slots. The native tests pass in
`logs/test/iteration-024-final-native_adaptive.log`. Physical timing has
not been measured.

## ERR-049 — Host verification environment

The first sandboxed `pio test -e native_adaptive` could not write the
PlatformIO package lock and exited 1. See
`logs/test/iteration-024-repro-native_adaptive.log`. Running the installed
PlatformIO Python with the approved cache access started the tests. The
initial compiler-version probe required the same environment. PDF text
extraction for the local research papers warned about missing fontTools
for some embedded font encodings. Related-work descriptions were checked
against the readable primary text and the existing paper references.

## ERR-050 — Gateway missed its receive slot and trained ADR on the retry

Suspend the Gateway loop after Grant TX completion, across the first SF7
Client's retune and primary DATA. Resume before the second Client's slot.
Both Clients can deliver, but the first delivery by retry used to count
as RF degradation. The regression and the missing walk-test display
fields both failed in `logs/test/iteration-025-repro-native_adaptive.log`
(exit 1). The Gateway now marks the affected sample
`adr=rx_window_unobserved,timing=invalid`; a timely peer can still lock.
The corresponding display test checks TX, RX and ACK history independently.
Both pass in `logs/test/iteration-025-final-native_adaptive.log`. Actual
IRQ service and display timing on the boards remain unmeasured.

### Status note — iteration 052, 2026-12-10

Wire-v7 regression test: `gateway_stall_across_a_primary_slot_does_not_train_adr`
stalls the Gateway after its Grant across three primary slots. Every
frame delivers in a retry, each link sample reads
`adr=rx_window_unobserved,timing=invalid`, and the Client stays at SF7.
It fails when the Gateway stops recording the unobserved slot.
[Mutation runs](../../logs/test/iteration-052-mutations.log)

## ERR-051 — SF10 DATA range and separation from control in the host test

The new cases initially failed because the decoder and the ADR policy
capped DATA at SF9. See `logs/test/iteration-026-repro-native_adaptive.log`,
exit 1. After extending the range, the host fixture still applied the
Client's synthetic DATA loss threshold to SF9 Requests. Applying DATA
loss only to DATA and injecting a separate control outage made the two
conditions independently testable. The retry assertion was also corrected
to compare the counter delta. The original failures are in
`logs/test/iteration-026-focused-native_adaptive.log` and
`logs/test/iteration-026-recheck-native_adaptive.log`, both exit 1.

## ERR-052 — Nested Windows command failed to launch the comparison build

The initial comparison command wrapped `cmd /d /c` inside the command
runner's own command shell. It exited 1 before PlatformIO because the
embedded quote was passed literally. The retry supplied
`PLATFORMIO_BUILD_SRC_FLAGS` and `PLATFORMIO_BUILD_DIR` directly to
the build subprocess. The runbook uses PowerShell as its parent shell.
A non-flashing check from PowerShell confirmed both variables reached
the child shell.

The first staged whitespace check also rejected an extra blank line at
the end of the newly generated model and image audit log. The release
copies use one final newline and retain the command output and exit codes.

A command-runner quote handling error also split the initial Git commit
message into path arguments (exit 1). Pass the message through a local
file with `git commit -F` to preserve the exact text.

## ERR-053 — ADR can restart too low after intermittent loss

Field report: SF7 switched to SF8 near 125 m, stalled near 150 m, and
showed SF7 again after returning and walking out a second time. The
report supplies observations but no paired serial capture.

Host reproduction: suppress the first Client's SF9 control for five
frames while a peer remains active. In the previous code, the returning
Client fell back to SF7 after its higher-SF reservation expired. Two
first-attempt misses separated by one delivery also failed to trigger
an increase. A lower-SF trial could continue while every ACK was lost,
and the display did not distinguish a Grant timeout. See
`logs/test/iteration-027-repro-native_adaptive.log` and
`logs/test/iteration-027-intermittent-repro-native_adaptive.log`.

A further test stopped control immediately after the first SF8 ACK.
The reservation release initially discarded the delivery identity
needed to verify that receipt on the returning Request. See
`logs/test/iteration-027-idle-receipt-repro-native_adaptive.log`.
All three reproductions exited 1. The recovery hint and receipt evidence
now survive reservation expiry in the same session. See ADR-036 and the
final adaptive test log. Physical reproduction and retest are pending.

### Status note — iteration 052, 2026-12-10

Wire-v7 regression test: `outage_during_a_downshift_trial_returns_to_the_previous_sf`.
A Client confirmed at SF8 starts an SF7 trial, then fades below SF7 and
loses contact. After an outage past the idle limit it resumes at SF8 in
the first frame. After a shorter outage at most one frame is lost before
the rollback. It fails when the idle resume uses the last delivered SF or
when a lost trial frame does not roll back.
[Mutation runs](../../logs/test/iteration-052-mutations.log)

## ERR-054 — Optional Markdown preview dependency missing

The previous local Markdown preview imports `markdown_it`, which the
available document Python does not provide. Re-running that preview
exited 1 after validating the three PNG files. The replacement check
rendered the Markdown math with the existing MathJax runner and checked
the local links and rendered PNGs separately. See
`logs/test/iteration-028-figures-and-links.log`.

## ERR-055 — Native compiler and package lock during the 32 B revision

The first `pio test -e native_adaptive` exited 1 because the sandbox
could not write PlatformIO's package lock. See
`logs/test/iteration-029-native-package-lock.log`. The first elevated
launch also exited 1 when the command runner passed literal quotes in
the executable name. The elevated PlatformIO Python runner resolved both
execution issues.

The next run exited 1 because the native compiler rejected
`if constexpr` inside `FirmwareRuntime::loop()`. Use an ordinary
conditional with the existing compile-time adaptive flag.
See `logs/test/iteration-029-focus.log` and the passing compatibility
run in `logs/test/iteration-029-focus-compat.log`.

## ERR-056 — Field status wording in the bilingual consistency check

`python tools/check_consistency.py` exited 1 when the progress snapshots
replaced the required pending field status with a report from the earlier
walk. See `logs/test/iteration-029-consistency-before-status-fix.log`.
Restore the pending status for the new profile and put the earlier operator
report in a separate paragraph. The checker then exited 0. See
`logs/test/iteration-029-consistency.log`.

Two documentation unit tests also retained literal values from the 16 B
profile. The first full suite exited 1 before either test could check its
intended regression. Use the active model to choose the ceiling and SF12
row to mutate. All 19 cases passed on rerun. See
`logs/test/iteration-029-test_check_consistency.log` and
`logs/test/iteration-029-test_check_consistency-final.log`.

## ERR-057 — ADR test fixture carried earlier loss into the blockage case

The first expanded `pio test -e native_adaptive` expected a hold on the
first blockage report. Prior alternating losses had already accumulated
enough evidence for an immediate increase. Use a separately initialized
link with a clean delivery history for the two-report blockage test.
The corrected suite passed all 33 cases.

The first isolated wire-trace run exited 1 because its temporary
candidate harness removed the new test registrations but left unused
functions under `-Werror`. Remove both in the temporary copy. Both
baseline and candidate then passed the 26 shared scenarios and their
transmit traces matched byte for byte.
The failed and corrected runs are in `logs/test/iteration-030-verification.log`.

## ERR-058 — A missing Grant can train SF upward

Drop each Grant after a valid strong Request while the Gateway observes
the assigned RX window. The Client sends no DATA. Legacy counted every
miss, and the experimental rules could eventually bypass their SNR
check. All three now hold the SF in the strong-Request fault injection
and deliver at the original SF once Grants resume. Weak Request margin
can still qualify a miss because wire v5 has no Grant receipt.

## ERR-059 — A lower-SF trial can outlive its receipt limit

Set the frame receipt limit above the capped first-attempt counter, omit
Client ACK receipts, and continue reporting. The earlier success-counter
test never reached the limit. Without a review, it could not evaluate
the old deadline at all. Native cases now verify frame-based rollback
with capped counters and after missing reviews. Field behavior is pending.

### Status note — iteration 052, 2026-12-10

Wire-v7 regression test: `lower_sf_trial_expires_without_a_receipt`. The
Gateway accepts every SF7 trial frame, but no ACK bitmap reaches the
Client, so no Request carries an SF7 receipt. Within the receipt limit the
Grants return to SF8, no frame is lost, and the Client keeps SF8 as its
confirmed SF. It fails when a lower SF can lock without a receipt.
[Mutation runs](../../logs/test/iteration-052-mutations.log)

## ERR-060 — Documentation verification launcher and log path

Launching an inline Python rendering helper through a nested command
misquoted its source and raised a syntax error. Running the same helper
from a file generated all three figures. The final render reported no
overfull or underfull boxes.
The follow-up verification invocation also failed with a quoted
interpreter path in the Windows launcher. Removing the outer quotes
from the expanded path restored the command. MathJax and link checks
then completed.
The first verification log was written outside the scratch directory
because the launcher replaced its source prefix first. The collector
exited 1 with a missing file. Correcting the substitution order restored
collection.

## ERR-061 — DATA SF stalls when the Request margin is optimistic

The operator reported SF8 attempts followed by stale delivery and a
return to SF7 with two Clients. The actual RF cause was not measured.
On the host, use two Clients on the 32 B eight-position roster. Set
Request SNR to −9 dB on one Client and drop DATA below SF10. Iteration
031 reaches SF8, then the normal margin test blocks further increases.
The updated native test reaches SF10 and the fixed peer keeps delivering.
A second host test suppresses the ACK after accepted SF8 DATA and drops
control for five frames. The earlier recovery rule fell back to SF7
and missed delivery. The new first Grant tries the observed SF8 while
awaiting the Client receipt. Logs are in `logs/test/iteration-032-verification.log`.

## ERR-062 — Simulator test expected the former stalled behavior

`python -m unittest discover -s tools -p test_adr_sim.py -v` first failed
with Windows error 623 launching the host compiler within the restricted
shell. Running with the installed compiler outside the restriction then
reached the test. The existing case expected zero reactions after a
−20 dB policy shift. Recovery now reaches the fixed channel's reference
SF after a delay. The test checks for that delay and continues to catch
a reference that shifts with the policy.

## ERR-063 — Frame timing status suppresses otherwise usable primary loss

Against `fc2fbcd`, run the adaptive native fixture with one weak and one
stationary Client. Suppress the Gateway's final bitmap completion every
frame, while delivering earlier valid bitmaps. The weak Client never
received an acknowledged SF increase. In another fixture, a local error
inside one Client's primary RX window also prevented a peer's increase.
After isolating primary RX evidence, both fixtures pass. The Client
whose primary window had a local error provides no missing DATA evidence.

## ERR-064 — Intermittent complete loss never opens the recovery trial

At SF7, provide a strong Request SNR and alternate complete loss,
accepted DATA, then complete loss. The former consecutive counter
stopped at one. The configured rolling window now allows the trial at
SF8. A follow-up display test initially sampled after recovery had
already reached SF9. It now checks the earlier SF8 TX without an ACK.
Before-and-after native results are in
`logs/test/iteration-033-verification.log`. The operator's field cause
has not been confirmed with matched captures.

## ERR-065 — An extra display-math block violates the bilingual layout check

Adding a ninth block to both protocol guides caused
`tools/check_consistency.py` to report differing airtime equations.
Combine the two loss-window expressions into the existing bilingual
block. The check then verifies both expressions together.

## ERR-066 — Failed normal upshifts keep holding airtime

Against `d97b6d7`, run the eight-Client native fixture at 32 B. Give
two Clients a weak but decodable Request and drop their DATA at all SFs.
After they reach SF10, require SF10 for a third Client. The third stayed
at SF7 because the failed reservations never lapsed as long as Requests
arrived. All increases now use the bounded trial. The third Client
reaches SF10 and five fixed peers continue delivery.

## ERR-067 — Frame timing faults can prevent committing a valid SF

Extend the two- and eight-Client final-ACK timing fixture beyond the
trial deadline. The Gateway accepted Requests containing valid receipts
and then reverted to SF7 because frame-level review was excluded.
Commit the candidate while validating the receipt in the Request.
The expanded fixture keeps delivering at the higher SF past the deadline.
Mismatched and pre-trial receipts are rejected.

## ERR-068 — Native timing and capture assertions needed alignment

The first corrected native run found test assumptions tied to the
former unbounded upshift timing and denial labels. The stable lock also
lost successful DATA evidence while waiting for confirmation. Keep that
delivery evidence, but require the receipt for the lock. Update the
capacity assertions for bounded denial and earlier delivery. Fully drain
one fake serial endpoint before the next to avoid splitting an extended
Gateway sample with another node's log. The final suite passed.
See `logs/test/iteration-034-verification.log`.

## ERR-069 — Rotating build and Windows test launcher

- `pio run -e heltec_wifi_lora_32_V3_rotating` inside the managed
  sandbox could not create the installed PlatformIO `platforms.lock`.
  Run with access to the installed SDK. The same command then built.
- The first `pio test -e native_rotating` failed because
  `multiclient_link.cpp` used `std::max` without including
  `<algorithm>`. Added the direct include. The native suite then passed.
- The sandboxed `python -m unittest discover -s tools -p test_adr_sim.py -v`
  could not start MinGW with Windows error 623. The retry using the installed
  compiler outside the sandbox passed both cases. The failed and successful
  outputs are in `logs/test/iteration-035-python.log` and
  `logs/test/iteration-035-python-verified.log`.
- The local PDF extractor also failed to read its registry configuration in
  the sandbox. The bundled Python `pypdf` read all 14 pages without using
  that installation. Review material remains local.

## ERR-070 — Unsupported operator macro on GitHub

The two scheduled link documents used `\operatorname{Tail}` in the
ADR loss-window equation. GitHub reported the macro as disallowed.
Both now use `\mathrm{Tail}`. The documentation regression rejects
the original macro in a display-math block and checks that both
language editions use the same equations.

## ERR-071 — Compatibility table checker expected only four firmware profiles

After adding the wire-v6 row, `python tools/check_consistency.py` reported
a comparison version mismatch for both languages. The checker now reads
the rotating version from the protocol header and requires the matching
PlatformIO environment and table row.

## ERR-072 — Unconfirmed epoch could clear delivery telemetry

The wire-v7 prototype changed the Client's confirmed link state as soon
as it accepted a valid signed Beacon from a different epoch. A recorded
Beacon could clear the last delivery and retire the live Gateway before
the Client saw a fresh Grant. Reproduced with
`pio test -e native_secure -v` in
`logs/test/iteration-036-tentative-repro.log`, exit 1. Keep the candidate
separate, preserve the live epoch and update confirmed state only after
the signed Grant echoes the current Request challenge. An old Beacon can
still elicit a tentative Request after loss of synchronization.

## ERR-073 — Secure build and provisioning tool integration

- Secure ESP32 linking first failed on `mbedtls_ct_memcmp` because the
  header did not declare C linkage for C++ callers. Corrected the include
  linkage. A subsequent timed SetTx build needed the direct project
  configuration include for the timeout constant.
- Native Mbed TLS initially used `cc` and a relative configuration include
  path. Explicitly selected GCC, added an absolute test include path and
  enabled the required Windows platform module. The older MinGW headers
  lack the Windows secure-zero inline. Used the library's native-only
  platform hook and added the config header as an object dependency to
  prevent stale definitions.
- The launch-deadline fixture initially called update while the radio
  was still retuning. It now arms control RX first. The earlier failing
  run is saved as `logs/test/iteration-036-secure.log`.
- The installed SDK's NVS generator script is a wrapper and its Python
  package was missing. The failed check is in
  `logs/test/iteration-036-python-final.log`. The offline procedure uses
  the pinned Espressif module 0.2.0 directly.
- The installed MinGW compiler did not resolve an ASan or UBSan runtime.
  Native malformed-length, byte-mutation and auth tests remain enabled.

## ERR-021 and ERR-023 — Iteration 036 scope

The secure profile stages TX through RadioLib and issues a timed SetTx
without entering the extra unbounded PA-ramp loop. The Native adapter
test verifies the command arguments and error propagation. Command
BUSY timing, SPI locks and actual stuck-BUSY recovery still require a
board. Plaintext comparison profiles retain their original path.

Arduino startup can still format default NVS before the application.
Secure roles use a separate namespace and the radio remains disabled
without valid bound credentials and startup entropy. Host tests exercise
absence, short reads, mismatch and failed seeding. Physical NVS erasure
and rollback prevention were not measured. Restoring a valid older image
can restore revoked keys. Reprovision with a new generation after restore.

## ERR-074 — Algorithm references and figure review

The protocol pages referred to unnamed listings, and the research map
linked to a retired 70-Client heading. The listings also omitted the
wire-v7 checks. The current pages link to the numbered listings and to
the active capacity section. English and Chinese links reach the
corresponding headings. The local link audit also caught and verified a
missing Chinese capacity anchor while adding those links.

After pdfLaTeX and the two PNG exports passed, the optional command
`pdftotext -layout .pio/adaptive-algorithm.pdf .pio/adaptive-algorithm.txt`
resolved to MiKTeX and could not access its Windows registry keys
(shell exit `-1073740791`). The generated images were inspected directly.
The final pdfLaTeX and Poppler commands returned 0.

## ERR-075 — Signed control missed the launch window

On the provisioned Heltec Gateway, the revision-1 v7 image reported
`tx_us_max=121595` and `late_tx=5`. Frame 6 reported
`V3_BEACON_TX,result=security_launch_late`. The 60 ms window applied
the Request and DATA timing budget to P-256 work. The native test that
injects the measured signing delay reproduced the failure before the fix
(`logs/test/iteration-038-secure-repro.log`, exit 1).

Schedule revision 2 separates the signed control and symmetric windows.
The regression uses real cryptography and injects signing and verification
delays, loses primary DATA, and verifies the scheduled retry and ACK.
On the same Gateway with its existing v7 credentials, a 46-second capture
reported `tx_us_max=121653`, `late_tx=0` and three consecutive
SF9 Beacon TX starts. The log shows driver launch. A paired
authenticated exchange requires a separate capture.
[Gateway output](../../logs/test/iteration-038-gateway.log)

## ERR-076 — Host model compiler blocked by Windows sandbox

The seeded model command failed with `WinError 623` while launching
MinGW from the sandbox. The same command outside the sandbox returned
0. Both outputs are retained under `logs/test/iteration-038-rotation-model*.log`.

## ERR-077 — Client discarded a retry grant after a local TX failure

In v7, the Client prefilter required `sentData_` before it authenticated
any bitmap. A failed primary TX start left that flag clear. The Client
therefore discarded the signed bitmap that offered recovery, leaving
the sample queued across frames. Reproduced with
`pio test -e native_secure -v` and the fake radio's primary start error
after an authenticated Grant. The pre-fix test reported zero retries.
[Failing run](../../logs/test/iteration-039-secure-repro.log)

Allow the current frame and round's authenticated bitmap after the
Grant, including before the first successful TX start. Delivery
acceptance still requires a started DATA TX. The regression delivers
once on retry and records acceptance. This failure path and the
two-board issue reported by the operator have not been matched on RF.
[Passing run](../../logs/test/iteration-039-secure-fixed.log)

## ERR-078 — PlatformIO initially failed to resolve the Arduino framework

The first `pio run -e heltec_wifi_lora_32_V3` returned 1 before
compilation. The Espressif32 builder obtained no framework directory and
failed to construct a path. The five other builds passed. Repeating the
same command for the base profile returned 0.
[Initial matrix](../../logs/build/iteration-039-build.log) ·
[Base retry](../../logs/build/iteration-039-base-retry.log)

## ERR-079 — Stalled Client skipped the first valid cumulative bitmap

After losing the first bitmap and resuming its loop on the second
bitmap's RX event, the v7 prefilter still compared the header round to
the old local round. It dropped the valid ACK before the Client could
advance. The pre-fix host case first applied round 2 (zero-indexed)
where round 1 was valid. [Reproduction](../../logs/test/iteration-040-secure-repro.log)

Use the packet's round to check the expected RX window and use the same
check when applying the authenticated bitmap after expiring older
rounds. Native tests accept round 1 on the first poll and deliver nine
reports across a three-Beacon outage using the timing budget.
[Regression](../../logs/test/iteration-040-secure-fixed.log)

## ERR-080 — Secure radio staging could dispatch outside the slot

Inject one Gateway launch allowance of delay into radio staging in
`pio test -e native_secure -v`. The production adapter issued SET_TX after
the slot closed (exit 1). The v7 scheduler now passes the absolute limit
to the adapter, which checks before and after staging. The final test
covers standby and staging delays, zero SET_TX calls for the skipped
Beacon, and a normal launch in the next frame. A BUSY-high check also
propagates a radio error without issuing SET_TX.
[Reproduction](../../logs/test/iteration-041-red-secure.log) ·
[Regression](../../logs/test/iteration-041-native-final.log)

## ERR-081 — Delayed radio poll discarded an on-time TX_DONE

With a TX_DONE IRQ captured one microsecond before expiry, poll one
microsecond after expiry in `pio test -e native -f test_radio_driver -v`.
The old driver returned an error (exit 1). The driver now checks the
captured timestamp and terminal flags before stopping. Untimestamped,
late and contradictory flags still time out. The regression includes
a TX window crossing the low 32-bit clock wrap.
[Reproduction](../../logs/test/iteration-041-red-driver.log) ·
[Regression](../../logs/test/iteration-041-native-final.log)

## ERR-082 — v1 RX stopped retrying after three failures

Inject four transient RX-start failures on each role in
`pio test -e native -f test_app_integration -v`. The fourth attempt was
never made (exit 1). Both applications now retain the one-second
backoff and a pending retry. The host cases complete a new HELLO/ACK
exchange once RX becomes available.
[Reproduction](../../logs/test/iteration-041-red-pair.log) ·
[Regression](../../logs/test/iteration-041-native-final.log)

## ERR-083 — v1 ACK timing depended on poll latency

In the same pair suite, complete an ACK before the deadline and service it
after expiry. In a second case, service TX_DONE late and deliver the ACK
at the true deadline. The old Client rejected the first case and accepted
the second (exit 1). It now measures the one-second ACK window from HELLO
completion and checks the timestamp of the matching ACK when captured.
With only a DIO1 level, v1 retains its fresh loop-time fallback.
[Reproduction](../../logs/test/iteration-041-red-pair-timing.log) ·
[Regression](../../logs/test/iteration-041-native-final.log)

## Iteration 041 host fixture corrections

- The first post-fix staging test set the scheduler time 1 µs ahead of
  the fake adapter clock, so injection stopped 1 µs before the deadline.
  `pio test -e native_secure -v` returned 1. Aligning both observations
  produced the intended exact-boundary test and returned 0.
  [Initial fixture](../../logs/test/iteration-041-secure.log) ·
  [Aligned clock](../../logs/test/iteration-041-secure-clock-aligned.log)
- The expanded secure link fixture initially used `<optional>`, absent from
  the installed native libstdc++. Compilation exited 1. The fixture now
  uses host-only `std::unique_ptr` for the additional Client instances.
  [Compile failure](../../logs/test/iteration-041-secure-eight-clients.log) ·
  [Eight-Client regression](../../logs/test/iteration-041-secure-eight-clients-run.log)
- The first full native run returned 1 for `native` and 0 for the four
  other environments. The v1 loop used estimated initial poll times in
  three tests that require the fresh loop-time fallback. The driver now
  marks estimates explicitly. A fourth assertion expected the previous
  three-attempt RX limit, and now checks continued backoff and TX silence.
  [Initial full run](../../logs/test/iteration-041-native.log)
- The restricted `g++ --version` probe returned 1 with “The system cannot
  execute the specified program.” The same probe on the host returned 0
  and identified MinGW GCC 6.3.0.

## ERR-084 — Manual provisioning could target the wrong NVS range

The previous first-time setup required a separate CSV conversion and a
manually entered address. The guide did not show a firmware-only upload
command for a working v7 pair. No wrong write
was observed on hardware. The normal upload ranges in the standard build
exclude NVS. The optional host installer checks the chip protection flags,
matched app0 and table, and empty NVS before a write, then checks readback.
Host tests cover mismatch and refusal paths. Initial provisioning, USB
loader behavior and the SDK startup risk in ERR-023 remain to be tested on
the actual boards. [Final host tests](../../logs/test/iteration-042-python-publish.log) ·
[Offline layout review](../../logs/test/iteration-042-layout.log)

## ERR-085 — The secure test Client starts with an empty transmit queue

With a provisioned v7 pair on alpha.3, the owner observed no DATA for over
60 seconds before sending `probe`. The posted Client log then showed a
successful authenticated DATA/ACK exchange at frame 6 and Beacon sync at
frame 16. A stale last exchange can coexist with a current control link.
The default build had disabled its sample generator. The host regression
delivers an authenticated Beacon to production `FirmwareRuntime` and expects
a Request without serial input. Before the change it saw zero TX starts.
The display regression also expected sync to be shown alongside the exchange
age. The standard build now queues samples automatically and displays both
conditions. Native timing and scheduling are simulated. This build still
needs its first physical run.
[Red behavior cases](../../logs/test/iteration-043-red-behavior.log) ·
[Native regression](../../logs/test/iteration-043-native.log)

The first regression compile exited 1 because the test used
`kBenchPayloadBytes` without including `research_roster.h`. Adding the
owning header enabled the two reproductions above.
[Initial test compile](../../logs/test/iteration-043-red-startup.log)

## ERR-086 — Agent contract and integration notes drifted from the code

Severity LOW. Status CLOSED — VERIFIED for the documents named below.
Iteration 044, documentation, firmware `0.2.0-alpha.4`, wire v1–v7.

An audit compared AGENTS.md, both READMEs, PROGRESS and the protocol
pages with the source and logs. No firmware behavior was affected.

- AGENTS.md gave the 1 s target and 10 s cap of the wire-v3 image as
  "the v3 superframe" and never stated the fixed 15 s superframe of
  wire v5–v7 (`kAdaptivePeriodUs`). The 250 ms display allowance also
  applies only to that derived v3 period.
- Its module table omitted `AdrPolicy` and the protocol scheduler
  modules. Its toolchain line said "Both use" where all six images share
  the toolchain.
- It referred to milestones M0–M4 whose definitions exist only in the
  pinned snapshot, and its verification list omitted the secure
  application-only build that PROGRESS counts.
- The integration prompt listed four of the five `SubmitResult` values
  (`INVALID_BYTES` was missing), did not mention `NOT_ADMITTED`, and did
  not state that rotation limits a submission to the 32 B ceiling.
- PROGRESS called the 5–10 minute objective a service interval "for
  suitable SF distributions" without stating that a 128-Client v7 sweep
  takes at least 645 s.
- `logs/README.md` suggested log names the project no longer uses and
  listed the archived prompt at its old path.
- The rule against marketing language existed only in the archived start
  prompt, which agents are told not to follow.

Fixed in AGENTS.md, `docs/agents/`, both protocol pages, both PROGRESS
pages, both READMEs and `logs/README.md`. The consistency checker passed.
[Python log](../../logs/test/iteration-044-python.log)

## ERR-087 — PlatformIO Python lacked the NVS image generator

Severity LOW. Status CLOSED — VERIFIED. Iteration 044, host tooling.

Before running the matrix, an import check in the PlatformIO Python
found `cryptography` 51.0.0 but not `esp_idf_nvs_partition_gen`, which
`test_secure_provision.py` requires. The suite was not run in that
state. Installing the documented `esp-idf-nvs-partition-gen==0.2.0` into
that Python resolved it. The provisioning suite then ran with the rest of
the matrix. The [verification guide](../agents/VERIFY.md#prerequisites)
lists the requirement next to the commands.
[Python log](../../logs/test/iteration-044-python.log)

## ERR-088 — Consistency test sandbox lacked the linked log files

Severity LOW. Status CLOSED — VERIFIED. Iteration 044, host tooling.

The first iteration-044 matrix run returned 1 for
`test_check_consistency.py`: two of 25 cases reported a broken link from
`docs/agents/BACKLOG.md` to `logs/test/iteration-044-v7-budget.log`. The
file exists and `tools/check_consistency.py` passed on the checkout. The
test copies the repository into a temporary tree and creates empty
placeholders only for files under `docs`, `tools`, `src`, `include` and
`test`. Earlier current documents never linked a log inside the checked
region, so the gap had not shown. The fixture now also creates
placeholders for `logs/**/*.log`. The suite then passed 25/25.
[First run](../../logs/test/iteration-044-python-first.log) ·
[Final run](../../logs/test/iteration-044-python.log)

## ERR-089 — Audit gaps in procedures and references

Severity LOW. Status CLOSED — VERIFIED for the documents named below.
Iteration 045, documentation, firmware `0.2.0-alpha.4`.

A review of the firmware, host tools, models and current documents found
no firmware defect. It found these gaps:

- The stock Gateway receiver refuses DATA when its `APP_PAYLOAD` line
  does not fit the 16-line serial queue. A refused packet is not
  eligible for a retry, so the Client reports it as missing. The setup
  guides did not say so, and a congested log could be counted as radio
  loss.
- The rotation test told operators to change
  `ADAPTIVE_LORA_REGISTERED_CLIENTS` without giving a command.
  `PLATFORMIO_BUILD_SRC_FLAGS` overrides the `platformio.ini` value with
  a redefinition warning. A build with 200 stopped at the registry
  `static_assert`, which shows that the override reaches the sources.
  [Override check](../../logs/build/iteration-045-registry-override.log)
- The Chinese walk-test step omitted the `ADR_APPLY` and
  `V3_LINK_SAMPLE` events.
- The figure register gave rebuild commands for two of the three
  algorithm pages.
- `THIRD_PARTY.md` listed an older `cryptography` version than the tests
  used and described the README artwork by a count that no longer
  matched.

Fixed in both setup guides, the figure register and `THIRD_PARTY.md`.
The consistency checker passed.
[Python log](../../logs/test/iteration-045-python.log)

## ERR-090 — Firmware images embed their build time

Severity LOW. Status OPEN — workaround verified on the host. Iteration
045, build reproducibility.

Iteration 044 and ERR-032 saw different image digests from unchanged
sources. Two clean secure builds in iteration 045 differed in 75 bytes:
the compile date and time strings from the Arduino core and RadioLib, the
ELF digest in the application descriptor and the image digest that
follows from them. The build directory did not appear in the image.
With `SOURCE_DATE_EPOCH` set to the commit time, two clean builds in
different directories produced the same SHA-256,
`a72711ccb70b66e851be8cf3437aefad83c3785c75ab430d4aef79a114ac470b`.
Only the secure environment was compared. The ordinary build is
unchanged. Whether releases should always pin the time is open in the
[backlog](../agents/BACKLOG.md).
[Evidence](../../logs/build/iteration-045-reproducible-build.log)

## Open items after the iteration 045 review

This list summarizes status without changing earlier entries. Many
entries after ERR-028 state their outcome in prose rather than in a
status line.

- Open dependency risks found in source and not reproduced on a board:
  ERR-008, ERR-009, ERR-010, ERR-021 and ERR-023.
- Open host item with a verified workaround: ERR-090.
- Firmware fixes in this log are verified by host tests. ERR-075 is the
  only entry that cites a board capture after its fix, for Gateway
  signing and Beacon launch. ERR-085 still needs its first run on the
  boards. Bench items B1 to B6 in the [backlog](../agents/BACKLOG.md)
  cover the rest.
- ERR-039 and ERR-040 were never assigned.

The remaining entries record build, test, tooling or documentation
faults that their own text reports as fixed or worked around.

## ERR-091 — A restarted Gateway beaconed over the previous calendar

Severity MEDIUM. Status FIXED — UNVERIFIED on the boards, verified on the
host. Iteration 046, `MulticlientLink`, firmware `0.2.0-alpha.4`, wire v3,
v5, v6 and v7.

A new Gateway session sent its first Beacon at once. After a reset in the
middle of a frame, Clients still followed the previous session's calendar,
so that Beacon could overlap a Request, DATA or retry. Clients also treated
a Beacon from a new session as stale until one period and one guard after
the last Beacon they accepted, so the first Beacon was wasted. The
randomized soak found the overlap with seed 101.
[Failing run](../../logs/test/iteration-046-red-restart.log)

`multiclient_link.cpp` now schedules the first Beacon of a new session,
at startup or after frame-counter renewal, one period plus one slot guard
later. It also opens the display window for that wait. Without it the
Gateway display would stay dark for one period. Test fixtures that
expected a Beacon at time zero now start after the wait. Three loops in
the native tests used absolute time bounds. One of them indexed an empty
packet list and crashed the test process until the bound became relative.
A retune fault test now lands on a DATA retune instead of the startup
retune and recovers within the slot. A deterministic restart test and the
soak pass. Physical restart timing is NOT MEASURED.
[Native](../../logs/test/iteration-046-native.log)

## ERR-092 — Higher-SF reservations outlast the need and starve peers

Severity MEDIUM. Status OPEN — policy limitation reproduced on the host.
Iteration 046, `AdrPolicy` and Gateway admission, wire v5.

In the fixed eight-Client roster a Client keeps a higher-SF reservation
until it locks a lower SF. That takes six consecutive clean first-attempt
deliveries and enough SNR margin, and any retry, timing fault or absence
restarts the count. A returning Client resumes at the highest SF it
confirmed. Under loss, peers that need a higher SF are refused for budget
(`adr=recovery_budget`) and wait. In soak seed 6 the Gateway granted one
Client SF9 in 28 of the 38 frames after its need fell to SF7, and a peer
needing SF9 went 14 frames without a delivery although every Client's
need fitted one frame. Rotation forms smaller groups instead, so wire v6
and v7 lengthen the sweep rather than refuse. The default policy is
unchanged. Item 5 of the research plan in PROGRESS covers a reclaim rule.
[Trace](../../logs/test/iteration-046-soak-trace.log)

### Status note — iteration 049, 2026-12-09

MITIGATION AVAILABLE, default unchanged. The build option
`ADAPTIVE_LORA_EARLY_DOWNSHIFT` lowers the first-attempt count before a
lower-SF trial from six to the lock count of three (ADR-058). In the
seeded 128-Client rotation model it shortened the EWMA and Kalman
95th-percentile gaps (2,565 s to 2,430 s and 2,475 s) and left the
delivery-window rule unchanged. The fixed-roster trace that found this
fault came from wire v5, which left the tree in this iteration.
[Model output](../../logs/test/iteration-049-models.log)

## ERR-090 status, iteration 047

Status CLOSED — VERIFIED on the host. Firmware environments now run
`tools/reproducible_build.py`, which sets `SOURCE_DATE_EPOCH` to the HEAD
commit time unless it is already set (ADR-054). Two clean secure builds in
different directories, with no manual setting, gave SHA-256
`05c57d24f5d60c6ac18acf1819458736450a4d9fe6b0d61495bffcc18df4a0a4`. A
build from a source archive without Git still embeds its compile time.
[Builds](../../logs/build/iteration-047-reproducible-build.log)

## ERR-093 — A failed Grant aged an active Client toward the idle reset

Severity MEDIUM. Status FIXED — UNVERIFIED on the boards, verified on the
host. Iteration 048, `MulticlientLink` Gateway admission, firmware
`0.2.0-alpha.6`, wire v5, v6 and v7.

Algorithm 3 measures idleness from the last Request
($\phi^{\mathrm{req}}_\iota$). The firmware updated that value only when
the Gateway went on to admit the frame's Grant. When the Gateway received
a valid Request but then missed its own Grant launch window, for example
after a loop stall, the Client looked idle. After four such opportunities
the next admission discarded the Client's SF state, including an
unconfirmed higher-SF trial and its estimate, and restarted the search at
the remembered SF. Under rotation an opportunity is one sweep, so a
Client that needed SF10 could lose several sweeps of progress. The
128-Client soak showed it with seed 42: one Client whose DATA needed SF10
never delivered in 200 frames.

`multiclient_link.cpp` now applies the session and idle bookkeeping when a
validated Request arrives, after the receipt check, and repeats it at
admission for the Clients that did not request. A Grant that the Gateway
fails to send no longer ages the session. The new native test
`gateway_grant_failures_keep_an_active_clients_sf_trial` stalls the
Gateway through three Grant slots during an SF9 search. Before the fix the
next DATA used SF7. After the fix it uses SF9 and the Client keeps
delivering. The host models already updated the Request time this way.
[Failing run](../../logs/test/iteration-048-red-adr-session.log) ·
[Native](../../logs/test/iteration-048-native.log)

## ERR-094 — A link-sample line could lose its last fields

Severity LOW. Status FIXED — verified on the host. Iteration 048,
`MulticlientLink::logLinkSamples` and `SerialLogger`, firmware
`0.2.0-alpha.6`, wire v5, v6 and v7.

The adaptive `V3_LINK_SAMPLE` line was built in a 511-byte buffer for a
512-byte logger slot. With every field at its widest value the line is
528 characters, so `snprintf` cut it and the logger queued a partial
record without counting a drop. The cut removes the last ADR fields, such
as `rule` and `params_version`, that `tools/adr_shadow.py` and the capture
join read. Realistic lines measured about 474 characters, so the limit
could be reached with long uptimes, large IDs and wide numbers.

`serial_logger.h` now names the slot size `kLogLineBytes` (640 B), the
queue length and the write chunk. The link sample uses a buffer of the
slot size, so a line that would still be cut fills the buffer and the
logger counts it as dropped instead of queueing it. Static RAM grows by
2,048 B. `test_widest_link_sample_is_queued_whole` failed before the
change and passes after it.
[Failing run](../../logs/test/iteration-048-red-logger.log) ·
[Native](../../logs/test/iteration-048-native.log)

## ERR-095 — Under rotation a Client that needs SF10 can wait many sweeps

Severity MEDIUM. Status OPEN — policy limitation reproduced on the host.
Iteration 048, `AdrPolicy` under the wire-v6 and v7 rotation, firmware
`0.2.0-alpha.7`.

The SF policy advances one DATA SF step per review, and a rotating
Gateway reviews a Client once per opportunity, which is once per sweep.
A new or restarted Client starts at SF7, so one that needs SF10 needs at
least five opportunities. Algorithm 3 rolls an SF10 trial back to its
start SF after one frame with a usable primary window and no DATA, and
then waits six opportunities. The Gateway cannot tell a lost Grant from
lost DATA, so one missed Grant during the trial restarts the climb. In a
128-Client registry with fixed link needs (55% SF7, 20% SF8, 17% SF9 and
8% SF10), 4% control loss and 6% DATA loss, an opt-in sweep of eight
seeds and two rules over 200 frames (50 min) left one or two SF10 Clients
without a delivery in 4 of 16 runs without loop stalls (5 of 138 SF10
Clients) and in 10 of 16 runs with the default stall model (12 of 138). Every Client that SF9 or lower could
reach delivered. A traced case: the Client reached SF10 at its fifth
opportunity, missed that Grant, rolled back to SF7 and was still climbing
at frame 200.

The default policy is unchanged, as the documented algorithm intends.
Backlog item H10 lists options to model before an ADR. The committed
stationary test asserts delivery for every Client below SF10 and reports
the SF10 Clients still waiting.
[Sweep](../../logs/test/iteration-048-soak-128.log)

### Status note — iteration 049, 2026-12-09

OPEN — default unchanged, two options available. The stationary
128-Client case now runs on wire v7, the only profile. A v7 sweep of the
mixed registry takes about 45–60 frames, so a new session needs several
hundred frames to climb to SF9 or SF10. In seed 42 after 200 frames, 2 of
26 SF8, 7 of 22 SF9 and 6 of 8 SF10 Clients had not delivered, while
every SF7 Client had. A traced SF8 Client lost two Requests to the
modeled 4% control loss (22 of 540 Requests overall), not to a firmware
fault. The default test now asserts the SF7 floor within 200 frames and
prints the first-delivery frame per floor.

The opt-in sweep now runs 600 frames and fails if a Client below SF10
never delivers. Its first two runs, seed 41 with both rules, completed in
four builds before a host restart stopped them. Every Client delivered.
With the defaults the last first delivery came at frame 336 for SF9 and
263 for SF10. `ADAPTIVE_LORA_SF10_RETRY` gave identical runs.
`ADAPTIVE_LORA_REQUEST_SF_START` delivered more samples with fewer DATA
transmissions, but its slowest SF9 and SF10 Clients first delivered at
frames 459–502 and 575–590 (ADR-058). Neither option is a clear
improvement on this evidence. The complete sweep and matched field runs
remain (backlog H10).
[Sweep](../../logs/test/iteration-049-soak-128.log) ·
[Native](../../logs/test/iteration-049-native.log)

### Status note — iteration 050, 2026-12-09

FIXED — verified on the host, UNVERIFIED on the boards. Two causes
slowed the first delivery. A request-margin trial began after the
group's budget was fixed, so its Grant was often budget-limited, rolled
back and waited six opportunities. And a session that had never
delivered needed two misses per step, each one a sweep apart. ADR-059
holds a budget-limited trial until its deadline, makes the
request-margin start the default, and lets one miss start the climb
while the session has not delivered and the Request margin is thin. In
seeds 41–44 of the stationary 128-Client soak every Client delivered
within 232 frames, against 62 of 512 still waiting at frame 200 before.
The native suite asserts all 128 Clients of seed 42 within 300 frames.
`fresh_client_with_a_thin_margin_climbs_after_one_miss` fails without
the one-miss rule.
[Host driver](../../logs/test/iteration-050-soak-128.log) ·
[Native](../../logs/test/iteration-050-native.log)

### Status note — iteration 051, 2026-12-09

FIXED — verified on the host, UNVERIFIED on the boards. The iteration
050 fix relied on the request-margin start, which cost deliveries in the
24-hour model with moving Clients. A trace of seed 42 without it found a
third cause: a fresh SF10 Client that lost one SF10 Grant rolled back to
SF7, which had already failed for it, and waited six sweeps. ADR-060
keeps such a trial until its deadline and makes the request-margin start
opt-in again. In the opt-in sweep over seeds 41–44 and two ADR rules
every Client delivered within 321 frames, and the 24-hour model changed
by −0.6% to +0.0%. `fresh_session_keeps_its_sf10_trial_until_the_deadline`
covers the new rule.
[Sweep](../../logs/test/iteration-051-soak-128.log) ·
[Models](../../logs/test/iteration-051-models.log)

## ERR-096 — Long host runs started from an agent shell were stopped

Severity LOW. Status FIXED — workaround documented. Iteration 049, host
test tooling on Windows, no firmware impact.

The opt-in 600-frame stationary sweep takes about two hours. Four copies
started with `Start-Process` from the agent's shell stopped together
after 16 minutes with exit code `0x40010004`, when the shell session that
owned them ended. Copies started through WMI, and through the Task
Scheduler running `pio test`, stopped within a minute with a console
Ctrl+C (`0xC000013A`). The same happened to the built test binary under
the Task Scheduler. No result was lost, because every stopped run was
repeated. The runs completed when the built test binary was started
without a console, in a new process group and outside the session's job
(`DETACHED_PROCESS`, `CREATE_NEW_PROCESS_GROUP`,
`CREATE_BREAKAWAY_FROM_JOB`). During the same iteration a routine cleanup
of the agent's temporary folder removed the logs of a build and two
native runs while they were being written. Those runs were repeated with
their output in the ignored `.pio/` folder. The verification guide notes
that a run that must outlive the agent's shell needs a process the
session does not own, and a log folder that the session does not clean.

## ERR-097 — Three tests assumed the default SF policy

Severity LOW. Status FIXED — verified on the host. Iteration 049,
`test_adr_policy` and `test_secure_link`, firmware `0.3.0-alpha.1`.

With every SF build option enabled, `pio test -e native` failed one
case: `adr_probe_expires_independently_of_success_and_observation_counts`
expected the first-attempt count to saturate at six, but early downshift
lowers that limit to three. In the earlier long sweep the request-start
build failed `gateway_grant_failures_keep_an_active_clients_sf_trial`,
whose scenario needs a climb from SF7, and the SF10 integration test
expected the retry behavior in every build. The tests now read the limit
from the parameters, leave out the Request SNR where a request-start
session would skip the climb, and assert the documented behavior for the
active option. A new integration test checks the first DATA SF in both
builds. The verification matrix now runs the native suites once with the
defaults and once with every SF option.
[Native, defaults](../../logs/test/iteration-049-native.log) ·
[Native, SF options](../../logs/test/iteration-049-native-options.log)

## ERR-098 — The loop watchdog could reset a board whose radio does not answer

Severity MEDIUM. Status FIXED — verified on the host, UNVERIFIED on the
boards. Iteration 052, `FirmwareRuntime`, firmware `0.3.0-alpha.1`,
wire v7.

Found by source inspection during the iteration 052 failure-mode review,
not on a board. Since iteration 049 `FirmwareRuntime::setup` added the
loop task to the task watchdog before it loaded the configuration and
started the radio. The installed Arduino ESP32 3.3.11 core sets a 5 s
timeout with a panic (`CONFIG_ESP_TASK_WDT_TIMEOUT_S=5`,
`CONFIG_ESP_TASK_WDT_PANIC=y`). When the SX1262 does not answer,
RadioLib 7.8.1 `SX126x::findChip` makes up to ten detection attempts.
Each runs `reset(true)`, which retries standby for 1000 ms, and reads the
version register, whose BUSY wait has its own 1000 ms timeout. The
detection alone outlasts the watchdog, so such a board would reset inside
setup on every boot. It would never log `RADIO_INIT` with
`result=failed`, never reach `STATUS` and never accept a console command.
The total detection time is NOT MEASURED.

The watchdog now starts at the end of setup, on the provisioning path and
on the radio path (ADR-061). Every setup step is bounded: NVS reads, the
credential load and RadioLib's own timeouts.
`loop_watchdog_starts_after_setup_even_when_the_radio_fails` checks that
the watchdog is not running while the radio starts, that the failed start
is logged and that the console answers `status`. It fails against the
unfixed source. Its first version also checked the log before a loop
pass had drained it; that assertion now follows a loop pass, and the
saved red run uses the final test. A board with a disconnected radio is
needed to observe the boot (B6).
[Red](../../logs/test/iteration-052-red-watchdog.log) ·
[Native](../../logs/test/iteration-052-native.log)

## ERR-099 — A shell escape and a stopped run broke two local builds

Severity LOW. Status FIXED — workaround documented. Iteration 052, host
test tooling on Windows, no firmware impact.

Neither fault reached a commit. A Python edit script passed inline
through the agent's shell turned the two characters of a C++ `\n` escape
into a line break, and the native build failed with "missing terminating
' character". Edit scripts now go to a file first.

Later a background verification script was stopped after a source
change. The agent's stop request ended only the wrapping shell. The
script went on to its next step, a native run with every SF option, in
the same `.pio/build/native` folder as the agent's later runs. PlatformIO
failed to remove `.pio/build` (`WinError 145`) and to link against
missing objects, and a second verification run overlapped the first.
Both script process trees were ended, `.pio/build` was removed, and every
run from that window was discarded and repeated: the failing watchdog
test against the unfixed source, then the full matrix. Before stopping a
background run, end its whole process tree and check that no `pio` or
`program.exe` process remains.

### Status note — iteration 053, 2026-12-10

The same class of fault recurred once. A checker edit passed through a
shell here-document turned the regular-expression escape for a word
boundary into a backspace character, and the checker then failed on its
own run. The file was repaired with a script written to disk, and a scan
of every changed file found no other control character. Edit scripts go
to a file first, without exception.

## ERR-100 — Module layers depended upward and in a cycle

Severity LOW. Status FIXED — verified on the host. Iteration 053, firmware
module structure, firmware `0.3.0-alpha.1`, no behavior change.

The new include-graph test `tools/test_architecture.py` failed on `main`
at `d0e5c6f` with three edges against the documented direction and one
module cycle. `common/diagnostics/display_snapshot.h` included
`app/payload_port.h` for the payload result type, so diagnostics
depended on the application layer. `include/project_config.h` included
`common/protocol/secure_wire.h` for the radio packet limit while the
protocol headers include `project_config.h`, a config, protocol, config
cycle. `include/payload_config.h` included the protocol header for one
`static_assert`. Constants and result types sat where they were first
needed. The payload types moved to `common/protocol/payload_types.h`,
the packet limit became a resource constant that `secure_wire.h` checks,
and `payload_config.h` was removed: `project_config.h` holds the payload
ceiling default and the synthetic sample size, and the protocol header
checks both against a DATA frame (ADR-064). Two files that compiled only
through the removed transitive includes now include what they use. With
the same `SOURCE_DATE_EPOCH` the firmware image differs from `main` only
in the 32 B ELF SHA-256 of the application descriptor and the 33 B image
digest, so every loaded byte is unchanged.
[Red](../../logs/test/iteration-053-red-architecture.log) ·
[Image comparison](../../logs/build/iteration-053-image-compare.log)

## ERR-101 — Transmission needed no regional RF profile and no airtime accounting

Severity HIGH. Status FIXED — verified on the host, UNVERIFIED on the
boards. Iteration 054, role record, radio driver and runtime, firmware
`0.3.0-alpha.1`, wire v7.

Until iteration 053 a valid role record transmitted at its provisioned
frequency and power, 915.0 MHz and 22 dBm by default, without any check
against a jurisdiction's band, channel width, EIRP, duty cycle or dwell
rules, and without a record of the airtime it used. Role record schema 3
now names a regional RF profile, its revision, the antenna gain, the
feeder loss and a declared band filter; `checkRfCompliance` refuses a
record that breaks any limit, and a record without a profile keeps the
radio off (ADR-065). `RadioDriver::transmit` admits every transmission
through one `AirtimeAccountant`, which charges the full limit at boot, and
`scheduleFeasibility` refuses a network whose frames the profile cannot
hold (ADR-066). Each new rule has a red run that fails without it.
The supervisor checked the `ID_920_923` limits against the official
documents on 2026-12-10, from the page images of the regulator's PDFs:
Peraturan Menteri Komunikasi dan Informatika Nomor 2 Tahun 2023,
Lampiran II bagian II nomor 2 (920–923 MHz, Gateway/Base Station 400 mW
EIRP, End Node/Subscriber Station 100 mW EIRP, 250 kHz, downlink and
uplink duty cycle 1 %), and Keputusan Menteri Komunikasi dan Informatika
Nomor 05 Tahun 2024, Lampiran Bab II angka 6 Tabel 1 nomor 2 (the same
limits), angka 7 (a Gateway filter with more than 50 dB rejection at
915 MHz and 925 MHz) and Bab III angka 3 huruf c (duty cycle measured
according to ETSI EN 300 220-1). The 1 h observation period comes from
ETSI EN 300 220-1 as cited by the worker; the supervisor did not reread
that standard. Conducted power, EIRP and duty cycle on a board are NOT
MEASURED.
[Red runs](../../logs/test/iteration-054-rf-airtime-red.log) ·
[Profiles](RF_PROFILES.md)

## ERR-102 — SF9 control has less link margin than SF10 DATA

Severity MEDIUM. Status OPEN — limitation quantified on the host.
Iteration 054, wire-v7 control plane.

With the provisional demodulation thresholds of the SF policy, an SF9
Request has 2.5 dB less margin than SF10 DATA at equal EIRP, so a Client
that needs SF10 for DATA loses its Request first. Under `ID_920_923` the
Gateway's SF9 control gains 3.5 dB from its higher EIRP limit; the
Client's Request does not. The options each change the calendar or the
wire: Requests at the Client's DATA SF, SF10 control, or DATA capped at
SF9. In the model SF10 control raises the Gateway's control airtime per
frame from 3.426 s to 6.197 s for one Client and lengthens the service
interval by 84 % under a 1 % duty cycle. These are model values from
provisional thresholds. No change in this iteration.
[Coverage](RF_PROFILES.md#control-and-data-coverage)

### Status note — iteration 056, 2026-12-10

FIXED — UNVERIFIED on the boards. Schedule revision 3 sends the Request of
an SF10 Client at SF10 and opens an SF10 Request slot for a position that
sent no valid Request in two of its turns, held for eight turns once a
Request arrives there (ADR-070). The uplink control now has the margin of
the DATA it schedules, and a Client that only SF10 reaches joins while the
SF policy climbs. The Beacon, Grant and bitmaps stay at SF9: with equal
EIRP the downlink still has 2.5 dB less margin than SF10 DATA and sets the
coverage, as documented on the RF profiles page. The soak channel now
loses a Request below a Client's SF floor, like its DATA. Native tests
`sf10_client_keeps_its_requests_when_sf9_stops_reaching_the_gateway` and
`client_beyond_sf9_uplink_joins_through_an_sf10_request_slot`, plus the
codec and calendar tests in `test_rotation`. Range and link margin are NOT
MEASURED.
[Native](../../logs/test/iteration-056-native.log)

## ERR-103 — A replayed Beacon that a Client missed shifts its calendar

Severity MEDIUM. Status OPEN — reproduced on the host. Iteration 055,
Client Beacon acceptance in `MulticlientLink`, wire v7.

A Client that missed a Beacon accepts a copy replayed later in the same
Gateway session: the signature and session are valid and the frame ID is
newer than the last one the Client accepted. The Client anchors its
Request window to the replay time, so its Request leaves the Gateway's
calendar, where it can collide with other transmissions, and the Gateway
drops it. In `missed_beacon_replay_shifts_the_client_calendar`, built with
`ADAPTIVE_LORA_KNOWN_GAPS=1`, a replay 6 s after the real Beacon moves the
Request out of its slot. No forged or replayed DATA reaches an
application. A fix needs a freshness bound on Beacon acceptance, for
example the frame ID against the time since the last accepted Beacon,
which changes the Client's acceptance rule and needs an ADR. The
randomized stress run leaves Beacon replays out until then.
[Known-gap run](../../logs/test/iteration-055-reliability-known-gap-beacon-replay.log)

### Status note — iteration 056, 2026-12-10

FIXED — UNVERIFIED on the boards. Beacons start on a session lattice and a
Client checks each Beacon of its session against it before the signature
(ADR-069). A missed Beacon replayed 6 s, 1 s or just beyond the tolerance
later is refused and the Client requests in its slot after the next real
Beacon; a copy inside the tolerance moves the Request by at most the
tolerance, 81.5 ms after one period. The guarded known-gap test became
`missed_beacon_replay_moves_the_request_at_most_by_the_tolerance`, and the
stress run replays Beacons of the current Gateway session. Replays of
older sessions are tracked as ERR-105. The 100 ppm drift assumption is NOT
MEASURED.
[Native](../../logs/test/iteration-056-beacon-lattice-native.log)

## ERR-104 — Repeated abnormal resets had no backoff and a failed radio no restart

Severity MEDIUM. Status FIXED — verified on the host, UNVERIFIED on the
boards. Iteration 055, `FirmwareRuntime`, firmware `0.3.0-alpha.1`.

Before iteration 055 a fault that stalled the loop reset the board
through the watchdog every few seconds without limit, and a radio that
failed to start stayed off until the next boot, with no bounded restart
policy for a radio fault while running. `RestartGuard` keeps a two-copy
reset history in the namespace `alora_rst` of the default `nvs`
partition and, from the third abnormal reset in a row, holds the radio
for 30 s, doubling to 15 min, while the console answers; a power-on reset
never holds. `RadioSupervisor` restarts a faulty radio after 3 s of
fault, then after 1 s and 4 s, reports `RADIO_DEGRADED` after three
failures and then probes once per 300 s (ADR-068). The suites
`test_recovery` and `test_fault_injection` cover both, and each removed
rule fails its suite.
[Mutation runs](../../logs/test/iteration-055-reliability-red-mutations-final.log)

## ERR-105 — A replayed Beacon of an older Gateway session elicits a Request

Severity MEDIUM. Status OPEN — mitigated on the host. Iteration 056, Client
Beacon acceptance in `MulticlientLink`, wire v7, schedule revision 3.

Found when the stress run started to replay Beacons. A Client whose
session went silent accepts a validly signed Beacon of an older Gateway
session as a new session, because a Gateway epoch carries no order, and
sends one Request on the recording's timing. In the run that Request
overlapped the current Gateway's bitmap: `Two transmissions overlap:
t=1221160 ms, node 1 type 0x12 frame 20 starts while node 2 type 0x13
frame 25 is on air`. No forged or replayed DATA reaches an application,
and a later real Beacon of the confirmed session restores the Client.
Mitigation in this iteration: Requests to a session that no Grant has
confirmed back off from 1 to 16 periods (ADR-069), so 40 replayed Beacons
elicit at most six Requests
(`replayed_old_session_beacons_back_off_the_client`). The stress run
replays Beacons of the current session only. A fix needs an ordered
session identity that survives resets: a persisted Gateway session
counter that Clients compare, planned for iteration 057.
[Native](../../logs/test/iteration-056-native.log)

### Status note — iteration 057, 2026-12-10

FIXED — UNVERIFIED on the boards. Gateway sessions are numbered and saved
in `alora_ses`, and a Client saves its highest confirmed session and
refuses older sessions before the signature check, across resets of
either side (ADR-071). `replayed_old_session_beacons_are_refused_by_the_session_floor`
replays 40 Beacons of session 1 to a reset Client with floor 3 and sees
no Request; the stress run replays every earlier packet, Beacons of every
session included, without an overlap. A Client that has never confirmed a
session keeps the backoff (`requests_to_an_unconfirmed_session_back_off`).
[Native](../../logs/test/iteration-057-native.log)

## ERR-106 — The ESP32 toolchain rejected `return {}` for a roster

Severity LOW. Status FIXED — VERIFIED on the host build. Iteration 056,
`src/common/protocol/multiclient_protocol.cpp`, Xtensa GCC
14.2.0+20260121, wire v7.

The first firmware build of iteration 056 failed. Xtensa GCC rejected the
four `return {};` statements of `Rotation::select` with "could not convert
'<brace-enclosed initializer list>()' from '<brace-enclosed initializer
list>' to 'adaptive_lora::multiclient::Roster'" after this iteration gave
`Roster` two member functions and `Candidate` a third member with a
default. The native suites, built by MinGW GCC 6.3.0, accepted the same
code, so they cannot catch this class of fault. The cause is unproven.
`return Roster{};` builds with both compilers. The firmware build is part
of the verification matrix, which found it.
[Failed build](../../logs/build/iteration-056-xtensa-brace-return-failed.log)

## ERR-107 — The build platform was not pinned

Severity MEDIUM. Status FIXED — VERIFIED on the host build. Iteration 057,
`platformio.ini`.

The firmware environment named `platform = espressif32` without a
version. PlatformIO resolves that name to the highest installed
`espressif32`; on this host that is the pioarduino release 55.03.311,
installed from its release URL beside the registry platform 6.9.0. A new
machine would install the registry platform, with another Arduino core,
ESP-IDF and Mbed TLS, so a build of the same commit would differ and the
dependency inventory would not hold. The environment now names the release
URL. The build reports `PLATFORM: Espressif 32 (55.3.311)` and reuses the
installed package without a download.
[Build](../../logs/build/iteration-057-build.log)

## ERR-108 — Core dumps can store stack contents in plaintext flash

Severity MEDIUM. Status OPEN — mitigated by procedure. Iteration 057, SDK
configuration of Arduino-ESP32 3.3.11 for the ESP32-S3, `partitions.csv`.

The SDK configuration enables core dumps to flash
(`CONFIG_ESP_COREDUMP_ENABLE_TO_FLASH=y`, ELF format, task stacks), and
`partitions.csv` keeps the 64 KiB `coredump` partition at 0x7F0000. After
a crash, a dump can hold derived HKDF keys, plaintext payload bytes or the
stack of a signing call, and flash is not encrypted. The firmware
zeroizes derived keys after use, which narrows the window but does not
close it. Mitigation: decommissioning erases the whole flash and checks
the `coredump` partition (secure deployment checklist). Disabling the
dump needs a custom SDK build; encrypting it needs flash encryption
(ADR-073, H12). Whether a dump on this board contains key bytes is NOT
VERIFIED.

## ERR-109 — A latest-value queue delivered a sample one period old

Severity MEDIUM. Status FIXED — VERIFIED on the host. Iteration 058,
`src/app/payload_queue.cpp`, `src/app/payload_port.h`,
`src/app/multiclient_link.cpp`.

`PayloadQueue` hands its oldest sample to the link as soon as the link's
port is free. With `LATEST_VALUE`, a newer value then waits in the queue
and replaces older waiting values, but the port kept the first one until
the link finished it. A Client polled less often than it samples
therefore sent a value up to one poll gap older than the newest value it
held. In the end-to-end run of `test_scheduler`, two Clients sampling
every 30 s spent 100 % of the time above twice their period under the
rotation. The port now marks its sample committed when the Request that
announces its size goes out, until the turn ends by `finish`, a missing
Grant, the last feedback round without DATA sent, the next Beacon or a
lost schedule. Before
that, `PayloadPort::replace` lets the queue put its newest value in the
port, if the port still holds the queue's own unfinished sample; the
replaced value counts as superseded and the queue's accounting identity
holds. The Client checks the sample against the roster's byte limit
again before the Request. A committed sample is never changed, so the
Request size, the Grant and the DATA still match. The same run now gives
0.351 and 0.356 of the time above 2T, and in the model the fix lowers the
mean normalized age by 46–65 % under both rules.
`latest_value_refreshes_the_uncommitted_sample`,
`latest_value_refreshes_after_a_turn_without_a_request`,
`latest_value_never_replaces_another_submitters_sample` and the reference
model in `queue_matches_its_reference_model` cover it. An independent
review of the first version found that it committed the sample at the
Beacon, so a turn that ended without a Request (a missed Request
deadline, an airtime or session hold) kept the old sample across every
later Beacon, and that the queue could replace a sample another
submitter had put in the port; both are fixed and each new test fails
without its fix.
[Log](../../logs/test/iteration-058-review-native.log) ·
[Ablation](../../logs/test/iteration-058-review-one-behind-ablation.log)

## ERR-110 — The freshness estimate starved rarely polled positions

Severity MEDIUM. Status FIXED — VERIFIED in the model before release.
Iteration 058, `src/common/protocol/freshness_scheduler.cpp`.

The first version of the freshness rule inverted the share of productive
polls at each position's own mean poll gap. When a position is polled
less often than it samples, nearly every poll is productive and lost
Beacons or Requests are the only idle polls, so the estimated rate falls
in proportion to the gap. A rarely polled position then got a lower
weight and was polled less, until the revisit bound forced it. Under
`ID_920_923` the worst Client of 9 of 24 scenarios was older than under
the rotation, and a Max-Age baseline had a lower mean age in all 16
scenarios with 64 or 128 Clients. The fix clamps the inversion gap at the
rotation sweep (`FreshnessParams::saturationGuard`). The second grid,
same seeds, showed no scenario under `ID_920_923` with an older worst
Client than the rotation, and the worst-case regret of the mean fell from
26.5 % to 5.7 %. The final rule, which also drops the cost divisor
(ADR-075), keeps that over 20 seeds: no older worst Client under
`ID_920_923` (7 of 24 without the guard) and 4.7 % against 17.1 % worst-case
regret of the mean. The rule had not been released; the factory image
uses the rotation. `saturation_guard_breaks_the_poll_rate_feedback`
covers it.
[Grid v2](../../logs/test/iteration-058-freshness-report.txt) ·
[Final](../../logs/test/iteration-058-freshness-final-report.txt)

## ERR-111 — The experiment engine simulated networks the firmware refuses

Severity MEDIUM. Status FIXED — VERIFIED on the host. Iteration 059,
`tools/experiments/engine/lora_experiment.cpp`, `tools/experiments/runner.py`.

The first sweeps of the iteration 059 experiment framework ran a 0.1 %
model duty budget for 16 and 128 Clients. The firmware refuses such a
network at start, because one worst-case frame of eight Clients needs
4.59 s of Gateway transmit time and the budget holds 3.6 s per hour
(`scheduleFeasibility`, ADR-066). The engine simulated it anyway; every
scheduled policy sent no frame and reached the age of the whole horizon,
and the contention baseline appeared to win by two orders of magnitude.
The engine now writes `feasible` from the production check, the runner
and the contrast tool exclude a comparison with a refused network, and
all four plans were rerun. An engine test checks the flag at 0.1 %, at
1 % and for `ALOHA`.
[Results](../research/EXPERIMENT_RESULTS.md)

## ERR-112 — The secure deployment guides stated schedule version 3

Severity MEDIUM. Status FIXED — VERIFIED on the host. Iteration 060,
`docs/en/SECURE_DEPLOYMENT.md`, `docs/zh-CN/SECURE_DEPLOYMENT.md`,
`tools/check_consistency.py`.

The board check table of both secure deployment guides told the operator
to expect `SECURE_PROFILE` `schedule_version` `3` on every board. Schedule
revision 4 arrived in iteration 058 (ADR-075), and the firmware prints 4.
An operator following the guide would have failed every correct board and
passed a board still running revision 3, whose frames the others refuse.
The checker compared the bench runbooks with the firmware token but not
the other operator pages. Both guides now state `4`, and the checker reads
every `schedule_version` value in the runbooks, the secure deployment
guides, the operations pages, the threat model and the experiment
procedures. `test_operator_pages_state_the_firmware_schedule_version`
covers the rule. Found while the CI documentation gate was written.
[Red run](../../logs/test/iteration-060-red-schedule-version.log)

## ERR-113 — Plan::retrySpan had an unguarded index and cppcheck findings

Severity LOW. Status FIXED — VERIFIED on the host. Iteration 060,
`src/common/protocol/multiclient_protocol.cpp` and the aggregates below.

The first cppcheck run of the CI gate (cppcheck 2.22.0, warning,
performance and portability checks) reported 72 findings. Two were one
path: `Plan::retrySpan` indexes `slots[largest]` after a search that
leaves `largest` at −1 if no position below `count` carries a set bit of
`activeMask()`. `activeMask()` sets only bits below `count`, so the path
is unreachable today, but nothing in the function kept it so. The loop now
stops when the search finds nothing. The other 70 were members without an
initializer in aggregates that every use site value-initializes:
`PayloadDelivery`, `Rotation::count`, `AdrObservation::outcome`,
`AdrReview::action`, the host `Preferences` shim, and the experiment
engine's `Scenario`, `SfPolicy` and `Event`. They now have initializers
that equal the value-initialized state. The experiment engine's source
hash changes with them, so a rerun of a plan reports a new engine version;
the recorded iteration 059 results keep theirs.

## ERR-114 — PlatformIO Core 6.1.19 pulls Starlette with published advisories

Severity LOW. Status FIXED — VERIFIED in CI; the workstations still run
6.1.19. Iteration 060, `tools/ci/platformio.in`.

The first OSV query of the CI lock reported ten advisories for Starlette
0.52.1, the newest release that PlatformIO Core 6.1.19 allows
(GHSA-82w8-qh3p-5jfq, GHSA-86qp-5c8j-p5mr, GHSA-jp82-jpqv-5vv3,
GHSA-wqp7-x3pw-xc5r, GHSA-x746-7m8f-x49c, PYSEC-2026-161,
PYSEC-2026-248, PYSEC-2026-249, PYSEC-2026-2280, PYSEC-2026-2281).
Starlette serves only `pio home`, which neither the builds nor CI start.
PlatformIO Core 6.2.0 (2026-09-05) allows Starlette 1.x and also fixes a
package-archive path traversal. CI pins 6.2.0 with Starlette 1.10.0, and
the query reports no advisory. A workstation upgrade is an owner step:
`python -m pip install platformio==6.2.0` in the PlatformIO Python.

## ERR-115 — The first remote CI run failed two jobs

Severity LOW. Status FIXED — VERIFIED in CI. Iteration 060,
`.github/workflows/ci.yml`, `tools/ci/requirements.in`.

Run 48682069556 on commit `b97376a` passed 14 of 16 jobs. The Python job
failed because `tools/capture_bench.py` imports pyserial, which the
PlatformIO Python carries but the CI lock did not. Dependency review
returned `Forbidden` because the repository's dependency graph is off, a
repository setting. The lock now holds pyserial 3.5; dependency review
waits for the repository variable `DEPENDENCY_GRAPH`; an OSV query of the
locked packages runs on every pull request instead. The same run showed
that one Python test, the RadioLib airtime cross-check, skips without the
library source; it now runs after the default firmware build, and any
other skip fails the Python job. The second run, 48683388500 on
`5ab819d`, failed the Python job once more: the workflow started
`tools/experiments/claims.py` as a script, but the experiment tools are
a package and run as `python -m tools.experiments.claims`, as the
experiment guide says. Both workflows now use the module form.

## ERR-116 — Firmware images embedded the build machine's paths

Severity LOW. Status FIXED — VERIFIED on the host. Iteration 060,
`tools/reproducible_build.py`.

The Arduino core and its SPI, Wire and Preferences libraries embed
`__FILE__`, so every image carried the absolute path of the PlatformIO
packages on the machine that built it: a workstation build carried the
user's home directory, a CI build `/home/runner/.platformio`. The CI
release dry run built the same sources as a workstation and used 475,708 B
of flash against 475,740 B, and only the bootloader and partition table
matched. Two builds on one machine were identical, so the reproducible
build check had not seen it. The firmware build hook now adds
`-ffile-prefix-map` for the PlatformIO core and project directories, so
the strings read `PLATFORMIO_CORE/...`. A workstation build has no user
path left (`strings` finds none) and uses 475,564 B of flash.
`test_prefix_maps_cover_both_separator_forms` covers the flags.

## ERR-117 — SF10 Clients can miss the 400-frame first-delivery bound

Severity MEDIUM. Status OPEN. Found in iteration 060 by the first nightly
run; introduced in iteration 056. `src/app/multiclient_link.cpp` (Request
SF boost, ADR-070), `src/app/adr_policy.cpp` (fresh-session climb),
`test/test_secure_link` (`long_stationary_sweep_reaches_every_client`).

The opt-in long soak (`ADAPTIVE_LORA_LONG_SOAK=1`: 128 Clients with fixed
SF floors, seeds 41–48, the delivery-window and Kalman rules, 400 frames)
asserts that every Client delivers at least once. Nightly run 48684368135
failed it: 17 of the 2,048 Client runs never delivered, all with an SF10
floor, in 11 of the 16 seed and rule runs. The default suite runs only
seed 42 with the delivery-window rule, which still passes, so no
pull request run showed it. Iteration 051 last ran the sweep, for seeds
41–44 only, and every Client delivered within 321 frames; seeds 45–48
were never run before. A bisect with seed 41 passes at `fae8c6c`
(iteration 055) and at `56dfcab` (051) and fails at `b331b90` (056 and
057) and `173ec88` (058) with two Clients waiting under the Kalman rule.
The recorded native logs agree: the SF10 latest first delivery of seed 42
moved from frame 241 (iterations 051–055) to 343 (056 onward).

Cause, from a trace of Client 76 (seed 41, Kalman): iteration 056 made the
soak lose a Request sent below the Client's floor (ERR-102) and added the
SF10 Request slot after two silent turns (ADR-070). With 128 Clients the
rotation serves about 2.6 Clients per frame, so a Client's turn comes
about every 50 frames and 400 frames hold about eight turns. An SF10-floor
Client needs at least six: two silent turns before its slot moves to
SF10, three misses that climb SF7 to SF10 one step each, and the
delivery. Client 76 lost one Request to random control loss and had two
turns excluded from SF evidence because the Gateway's DATA receive window
was not observed (`rx_window_unobserved`), so its SF10 turn fell after
frame 400. Over all Clients of that run, 29 of 1,025 link samples (2.8 %)
had an unobserved window, 20 of them at SF7, and 54 (5.3 %) had invalid
frame timing; these exclusions are not specific to SF10.

Not fixed in this iteration. Shortening the climb, for example starting a
fresh session's DATA trial at SF10 when its Request is heard only in a
boosted SF10 slot, changes the SF policy that ADR-070 left unchanged on
purpose, and the cause of the unobserved windows needs its own
investigation. Both need an ADR and the owner's choice. The nightly long
soak stays failing until then; the bound of 400 frames is not raised.
[Nightly log](../../logs/test/iteration-060-nightly-long-soak.log) ·
[Bisect](../../logs/test/iteration-060-long-soak-bisect.log) ·
[Trace](../../logs/test/iteration-060-long-soak-trace76.log) ·
[Review counts](../../logs/test/iteration-060-long-soak-review-counts.txt)

### Status note — ERR-116, iteration 060, 2026-12-11

Cross-machine check after the fix: the CI release dry run 48702930120
built the pull request merge commit `8630d56`, whose tree equals branch
commit `199a60e`, with `SOURCE_DATE_EPOCH=1796958214`. A workstation
build of `199a60e` with the same epoch used the same 475,564 B of flash,
and `bootloader.bin` and `partitions.bin` matched. `firmware.bin`
differed in 65 bytes: the 32-byte ELF SHA-256 that ESP-IDF stores in the
application descriptor (image bytes 176–207) and the image digest and
checksum at the end, which cover it. Every loadable ELF section was
identical; only `.debug_info`, `.debug_line` and `.debug_line_str`
differed between the Windows and Linux toolchain hosts. Code and data are
reproducible across machines; the image digest is reproducible only on
one host type until the debug sections are.

### Status note — ERR-117, iteration 061, 2026-12-11

Fixed under ADR-078. A diagnostic build counted the Gateway's readiness
checks in the 20 ms before each DATA slot: 31 of 32 unobserved windows in
150 frames had no check at all, because the soak stalls a node's loop on
0.3 % of 2 ms ticks for up to 100 ms (`stallPerMille`, `maxStallUs`). The
firmware is right to exclude those samples, so the exclusions stay. The
fix shortens the climb instead: a Request that only a boosted SF10 slot
carried starts an SF10 trial for a session that has not delivered
(`startAdrFromBoostedRequest`), and a climb under way goes to SF10 with a
new deadline. The MODEL engine follows the same rule. The opt-in sweep,
each seed in its own build (`ADAPTIVE_LORA_LONG_SOAK=41` to `48`), passed
all 16 seed and rule runs: no Client waited, the latest SF10 first
delivery was frame 297 (seed 46, delivery-window rule) and the latest SF9
first delivery frame 310 (seed 48). Seed 42 with the delivery-window rule
moved from frame 343 to 279. A test Client heard only in the boosted slot
now delivers in its fourth frame with one DATA attempt at SF10
(`fresh_client_heard_in_a_boosted_slot_skips_the_climb`).
[Long soak](../../logs/test/iteration-061-long-soak.log) ·
[Diagnosis](../../logs/test/iteration-061-unobserved-diagnosis.txt)

## ERR-118 — Algorithm 1 described an SF10 trial the firmware did not start

Severity LOW. Status FIXED — VERIFIED on the host. Iteration 061,
`docs/research/figures/adaptive-algorithm.tex` and its Gateway figure.

Since iteration 056 the Gateway listing said that a Request carried only
by an SF10 slot starts an SF10 trial, while ADR-070 kept the SF policy
unchanged and the firmware only held the SF10 Request slot. The same
listing said a silent position gets SF10 "in every second turn"; the
firmware boosts every turn once a position has two turns without a
Request. ADR-078 now implements the trial for a session without a
delivery, and the listing states both rules as the firmware runs them.
The stored figures reproduced byte for byte from the source before the
edit (MiKTeX pdfTeX 4.18, `pdftoppm -r 288`); only the Gateway page
changed after it.

## ERR-119 — A stale Beacon copy could lock a reset Client out of its session

Severity MEDIUM. Status FIXED — VERIFIED on the host. Iteration 062,
`src/app/multiclient_link.cpp` (`acceptBeacon`, `expectedSecurePacket`).

After iteration 061 the native run with every SF option failed
`long_randomized_stress_keeps_every_invariant`: Client 2 kept eight
records after the drain and had missed Beacons for 110 periods. The case
passed before only because its random sequence did not reach the path.
Trace of the Client (iteration 062 lane S): the stress test reset it,
which keeps the session floor in flash but not the lattice anchor; a
re-injected copy of session 5, frame 31, recorded about 820 s earlier,
became its first Beacon and its anchor; every live Beacon of session 5
then missed that lattice and was refused, until the one-hour anchor
expiry. With the stress schedule on its own random stream, the same run
then found a second path of the same cause: a reset Client took a stale
copy of its floor's session as its first Beacon and sent a Request on
that calendar while the restarted Gateway's Beacon was on air.

Fix (ADR-079): a Beacon never starts before its lattice point, so a
newer frame that starts before the point an unconfirmed anchor predicts,
by more than the tolerance, replaces that anchor; a delayed copy still
fails the lattice (ERR-103). A Beacon that replaced an anchor, and the
first Beacon of the floor's session after a reset, only anchor the
Client; it sends its Request after the next Beacon lands on that
lattice. `stale_beacon_after_a_reset_cannot_lock_out_the_live_session`
fails before the fix (the Client stayed at frame 6 while the Gateway was
at frame 50) and passes after it. The stress test now draws samples,
resets, brownouts and jams from their own stream, so a protocol change
cannot remove the faults its last assertions require.
[Red run](../../logs/test/iteration-062-red-stale-anchor.log)

## ERR-120 — A Beacon that missed its launch spent its group's rotation turn

Severity MEDIUM. Status FIXED — VERIFIED on the host. Iteration 063,
`src/app/multiclient_link.cpp` (`selectGroup`, Beacon completion in
`gateway`).

The nightly HOST_SM run failed `timing_uncertainty` with "A position
missed its bounded revisit" on `7bc262d` and `02bfb0c`; it passed on
`9b24dfd`. Trace of `timing_120ms`, rotation rule, seed 1000: the
Gateway stalls for 120 ms every eighth period. When a stall covered a
lattice point, the Beacon missed its seal or launch window, but
`selectGroup` had already moved the rotation cursor. The group of that
frame lost its turn: after Client 11 the next Beacon on air named
Clients 5–7, not 2–4, and later Client 7 followed Client 5, so position
4 (Client 6) waited 10 completed Beacons with 10 registered positions. ADR-075 counts a turn only when its Beacon
completed on air, and the sealing comment states that a deferred frame
moves no cursor; the model engine already committed the cursor after a
complete Beacon. ADR-078 did not cause the defect. It moved more
Clients to SF10 in that run, which shrank the groups to one Client each,
so the sweep had no slack left to hide the lost turn.

Fix: `selectGroup` selects on a copy and keeps the cursor after the
group; the Gateway commits it where it counts the turn, once the Beacon
completed on air. A Beacon that misses its seal, launch or completion
window leaves the same group first for the next frame. The ADR
opportunity count and the SF10 Request hold still count a sealed group,
as before. `missed_beacon_launch_keeps_the_rotation_cursor` stalls the
Gateway across the seal or only the launch of every third Beacon and
checks that each Beacon on air starts where the previous one ended in
the registry. It fails before the fix (expected position 9, was 0) and
passes after it.
[Red run](../../logs/test/iteration-063-red-rotation-cursor.log)

## ERR-121 — Idle Clients start an SF10 trial and shrink the rotation's groups

Severity MEDIUM. Status OPEN, found on the host. Iteration 064,
`src/app/adr_policy.cpp` (`startAdrFromBoostedRequest`) with
`src/app/multiclient_link.cpp` (Request SF boost).

The iteration 064 HOST_SM rerun showed the rotation baseline much worse
than in iteration 059 while the freshness rule barely moved. In mixed
reporting the rotation's normalized age rose from 0.783 to 1.069 and its
application delivery ratio fell from 0.634 to 0.454; the freshness rule
moved from 0.645 to 0.685 and from 0.990 to 0.983. The rotation sent 78.9
DATA packets per run instead of 108.0 while its mean Client transmit
time rose from 7.18 to 7.52 s. ERR-120 and ADR-079 do not act in that
fault-free scenario. Working explanation: ADR-070 gives a position an
SF10 Request slot after two turns without a valid Request, also when its
Client simply had no sample; that Client's first Request then arrives
only in the boosted slot, and ADR-078 starts an SF10 trial for a session
without a delivery, although a lower SF would serve it. SF10 DATA slots
shrink the groups, and the rotation serves fewer Clients per frame. The
MODEL plans show the same shift where adaptive SF behavior matters.
Next: confirm with the SF of each first delivery, then gate the SF10
trial on evidence that a lower SF failed (for example the Request's
measured margin), keeping the ERR-117 long soak passing.
[HOST_SM summary](../../logs/test/iteration-064-host-summary.csv)

Status note, iteration 065: FIXED — VERIFIED on the host (ADR-081). The
working explanation held, with one addition: the HOST_SM fake radio
reported no radio metrics, so the Gateway saw no Request SNR, which an
SX1262 always reports. With the SNR rule and a lossless-link SNR of 5 dB,
mixed reporting returned to the iteration 059 numbers: rotation age
0.783 and delivery ratio 0.634 with 108.0 DATA packets per run (before
the fix, with the same SNR: 1.068, 0.454 and 78.9); freshness 0.645 and
0.990. Without radio metrics the fix has no effect, as designed.
`idle_client_with_a_strong_request_keeps_its_sf` fails before the fix
(SF10 instead of SF7) and passes after it.
[Red run](../../logs/test/iteration-065-red-idle-boost.log) ·
[Before](../../logs/test/iteration-065-hostsm-mixed-before-summary.csv) ·
[After](../../logs/test/iteration-065-hostsm-mixed-after-summary.csv)

Status note on ERR-108, iteration 066: FIXED for new dumps — VERIFIED on
the host build, NOT VERIFIED on a board (ADR-082). Linker wrappers
replace the prebuilt SDK's core dump initialization and panic writer, and
a linker script fails the build if the SDK dump storage code is linked.
A dump written by an older image stays in flash until the documented
region erase, and a rollback to such an image restores the exposure.

## ERR-122 — A failed radio reinitialization kept the driver initialized

Severity MEDIUM. Status FIXED — VERIFIED on the host. Iteration 066,
`src/common/radio/radio_driver.cpp`.

After a radio restart whose `begin()` failed, the driver kept its earlier
initialized flag, so a later receive start returned success on a radio
that had not been configured. The driver now requires a new successful
initialization before any radio operation. The new radio driver test
fails on the previous driver and passes after the fix; the native suite
passed 407/407 with the defaults and with every SF option.
[Native](../../logs/test/iteration-066-audit-native-green.log) ·
[Before](../../logs/test/iteration-066-audit-radio-original.log)

## ERR-123 — Two tool checks depended on timing and file encoding

Severity LOW. Status FIXED — VERIFIED on the host. Iteration 066,
`tools/test_capture_bench.py`, `tools/ci/firmware_report.py`.

`test_long_partial_line_is_streamed_with_4096_byte_reads` failed once in
a full Windows run: its fake serial port relied on a 30 ms read and a
100 ms join, and an injected 200 ms first read reproduced the failure.
The fake ports now synchronize explicitly. The firmware report read a
build log that started with a UTF-8 byte order mark and lost the source
epoch; it now decodes with `utf-8-sig`. Both have red and green logs.
[Capture red](../../logs/test/iteration-066-audit-capture-red.log) ·
[Capture green](../../logs/test/iteration-066-audit-capture-green.log) ·
[BOM red](../../logs/test/iteration-066-audit-bom-red.log)

## ERR-124 — A failed Beacon spent per-position turns

Severity MEDIUM. Iteration 067. The rotation cursor moved at Beacon
completion, but the opportunity, Request hold and probe age could
still advance at sealing. Count all four at completion (ADR-083).
[Worker red run](../../logs/test/iteration-066-turns-red-focused.log)

## ERR-125 — Airtime history and completion charges could be understated

Severity HIGH. Iteration 067. Precharging a future bucket could overwrite
a still-live charge. An expired launch could then leave the old charge
missing. Keep the pending charge outside the ring (ADR-084). Integration
also found two completion gaps. An early timeout IRQ relied on elapsed
software time and an unusable timestamp left the charge unsettled. Charge
the hardware deadline on timeout and settle an unusable timestamp at
poll time. Physical TX timing is NOT MEASURED.
[Worker red run](../../logs/test/iteration-066-rf-refund-red.log)

## ERR-126 — Default-NVS migration could overwrite a newer generation

Severity HIGH. Iteration 067. Migration used the replacement path
without its lineage check. A migration may fill an unused destination
or recognize a byte-identical existing copy. Replacement takes a
generated image. AL08 checks also reject a mismatched role identity,
checksum or RF profile before connecting. Physical migration is NOT
MEASURED.

## ERR-127 — Record validation and import could miscount deliveries

Severity MEDIUM. Iteration 067. The bounded queue now checks the size
before adding its record header and refuses restored records with
inconsistent encoded identities. Its backing store keeps those records.
The offline importer compares sequence numbers in serial order, so a
wrap adds no artificial gap and a late pre-wrap repeat keeps its
original identity within the supported ordering interval.

## ERR-128 — Release eligibility could use stale heavy verification

Severity MEDIUM. Iteration 067. Release previously ran its own host
verification without checking the exact candidate's full Nightly.
ADR-087 makes exact main CI and Nightly jobs prerequisites. The evidence
command accepted the completed pair on `b352003` and refused
`e0449f0`, which had main CI and no matching Nightly at inspection.

## ERR-129 — A research evidence link resolved to a directory

Severity LOW. Iteration 067. Release verification run 48917933014 on
PR #39 failed `test_markdown_links_resolve_to_files` because the H19
evidence link targeted its archive directory. Link the manifest,
run summaries, paired statistics and hashes as files. The failed
run skipped packaging and publish.

Status note, iteration 067: The follow-up Release run 48918285202
found that the document test fixture copies only recognized suffixes.
The unchanged checksum file now has a `.txt` suffix. Both document
test suites cover the resolved file links.

## ERR-130 — A duplicate record generated a second application event

Severity MEDIUM. Iteration 067. The runtime treated an acknowledged
duplicate as a new `APP_PAYLOAD` delivery in the diagnostic stream.
Keep the duplicate ACK and duplicate counter, and emit an application
event only for a new accepted or persisted record. The runtime
regression drives its registered PayloadPort sink and drains its
diagnostic logger. It reproduced the extra event with the recovered
runtime, then passed with the correction.
[Red and green](../../logs/test/iteration-067-runtime-duplicate.log)

## ERR-131 — HEADER_VALID could timestamp the start of a packet as RX completion

Severity HIGH. Iteration 069, SX1262 adapter, firmware 0.3.0-alpha.1,
wire v7. RadioLib 7.8.1 enables HEADER_VALID in its default RX flags.
Passing the full flag set as the DIO1 mask made a good header raise
DIO1 before RX_DONE. If firmware polled in between, subsequent
completion used a polling estimate. If it polled after both events,
the ISR could have latched the earlier edge. The adapter regression
expected mask 0x262 and got 0x272 before the fix. Keep the raw
HEADER_VALID bit and route completion and terminal errors to DIO1.
Measure the RX_DONE edge and processing delay on the board (B3).
[Red](../../logs/test/iteration-069-red-adapter-runtime.log) · [Green](../../logs/test/iteration-069-green-focused.log)

## ERR-132 — Boot faults and the Client SF policy lacked clear status

Severity MEDIUM. Iteration 069, runtime and OLED, firmware 0.3.0-alpha.1,
wire v7. The OLED showed CONFIG INVALID for missing or incompatible
credentials and LAST WAIT during a radio start fault. The Client's
boot status listed the PHY range without saying who selected its DATA
SF. Show credential and profile refusal classes, radio fault and
restart hold on the OLED. Add `sf_policy` to `RF_CONFIG` and report
radio faults as TX disabled in `RF_PROFILE`. The native display and
runtime regressions failed before the fix and passed after it. Confirm
the labels and console response on the fault fixture (B6).
[Red](../../logs/test/iteration-069-red-display-airtime.log) · [Green](../../logs/test/iteration-069-green-focused.log)

## ERR-133 — A Gateway airtime hold looked like a link stall on the OLED

Severity MEDIUM. Iteration 069, runtime and link telemetry, firmware
0.3.0-alpha.1, wire v7. The first airtime denial was logged, but
subsequent status only showed aggregate counters and the Gateway screen
offered no reason. A normal regulatory hold can last about 61 min.
Expose the live wait flag to serial and OLED on both roles, including
after a packet-level refusal. The reset-boot duty-profile regression
failed on the missing `airtime_wait=1` and passes through the wait and
resumption. Board verification is part of B10.
[Red](../../logs/test/iteration-069-red-display-airtime.log) · [Green](../../logs/test/iteration-069-green-focused.log)

## ERR-134 — An uncertain TX start kept only the predicted packet charge

Severity HIGH. Iteration 069, RadioDriver and airtime accounting,
firmware 0.3.0-alpha.1, wire v7. Inject an error from the start call
that can return after SET_TX. The regression observed a pending
66,816 µs charge against a 2,000,000 µs hardware timeout. Keep the
timeout charge and its latest plausible end through radio
reinitialization (ADR-088). The native driver test checks admission
on both sides of that end time. Physical BUSY and TX timeout testing
needs the board fixture (B6/B10).
[Red](../../logs/test/iteration-069-red-uncertain-tx.log) · [Green](../../logs/test/iteration-069-green-radio-driver.log)

## ERR-135 — Failed pre-TX standby left an airtime charge

HIGH. Iteration 070, firmware 0.3.0-alpha.1, wire v7. The native radio
seam kept 133,632 us after one successful packet and one failed standby.
Expected 66,816 us. Refund the second charge and preserve the first
across reinitialization. The focused regression passes (ADR-089).
Fault behavior on hardware is NOT MEASURED.

## ERR-136 — Ambiguous capture identity could produce acceptance evidence

HIGH. Iteration 070, offline capture and bench scorer. A callback for
Gateway session 11 marked a refused sample in session 12 accepted when
frame and Client boot repeated. An untagged ADR_APPLY crossed a Client
boot. Reset the scorer's Beacon context on BOOT, use session-tagged
acceptance and mark ambiguous Grants unknown. Before the fix, the
PHYSICAL configuration criterion also passed mismatched generation,
channel, TX state and EIRP. The instrument criterion passed despite
different feeder loss in the capture. Synthetic and HOST regressions
pass after ADR-091. Board captures are NOT MEASURED.

## ERR-137 — Implicit site RF inputs and duplicate JSON keys

HIGH. Iteration 070, offline provisioning. A valid synthetic fixture
generated records while omitting frequency or power, and accepted a
profile with two frequency keys. Reject these cases before file
creation (ADR-090). The provisioning suite passes.

## ERR-138 — Windows sanitizer compiler and concurrent package setup

MEDIUM. Iteration 070, verification environment. Starting multiple
PlatformIO 6.2.0 commands while SCons was being installed produced
missing tool modules. Reusing a still-active Windows build directory
caused access-denied linker outputs. Retry in an isolated directory
after package initialization. MinGW GCC 6.3.0 failed when instrumenting
Mbed TLS. The Ubuntu WSL checks have separate evidence in the build
record. The intermediate Python ledger snapshot also failed during
record edits. A reconciled snapshot passed.

## ERR-139 — Packet overrun headroom

HIGH. Iteration 070, RF admission, OPEN. RadioDriver checks modeled
packet airtime at admission. A larger elapsed charge at completion, or
the full hardware timeout charge after uncertainty, can exceed the
remaining budget. The extra elapsed time includes staging and IRQ
latency. On-air extension at the boundary needs B10 instrumentation.
Subsequent TX is refused while the charge has exhausted the budget.
Keep site TX blocked until the on-air bound and reservation policy
are verified. Preserve the current duty limits.

## ERR-140 — MODEL lease aggregate triggered static-analysis warnings

LOW. Iteration 070, host MODEL engine. Cppcheck 2.22.0 reported four
members of LeaseSignal without default initializers. The only existing
construction sets all four explicitly. Add defaults. Cppcheck passes.
The six duty lease regressions run on the updated engine.

## ERR-141 — Digital timing edges could pass the measured-airtime gate

HIGH. Iteration 071. A synthetic rolling-window fixture passed measured
airtime with SET_TX and TX_DONE alone. TX_DONE is separate from PA
ramp-down. The same fixture now leaves that result NOT MEASURED. An RF
envelope exceeding the synthetic limit fails, and the exact limit passes.
The physical criterion still requires B10 (ADR-092).

## ERR-142 — Deployment model accepted invalid registry and service inputs

Iteration 072. Zero registered Clients caused a division by zero.
The CLI accepted 129 Clients and a NaN deadline. Validate count before
constructing the SF list and check deployment types, payload, SF and
deadline at the API boundary. Established report JSON is byte-identical.

## ERR-143 — Python provisioning and manifest validation could disagree

Iteration 072. Direct APIs could infer site RF settings and encode
invalid role data. Preflight and generation now check explicit site
settings against both roles. The installer and generator share the
lineage parser. Valid legacy manifests and schema 3 golden data remain
covered by regression tests.

## ERR-144 — RF envelope and fleet configuration could disagree with physical evidence

Iteration 072. The scorer accepted an RF envelope starting after TX_DONE
and boards with different AL08-bound TX powers. Require digital and RF
edge ordering, shared acquisition markers and agreement on TX power.
Physical headroom remains NOT MEASURED under ERR-139.

## ERR-145 — Stop and reinit can leave a TX charge with only nominal airtime

HIGH. Iteration 073 review of ERR-139. The driver could leave the TX
state without settling a terminal IRQ. On the old path this could let the
pending nominal charge age from a time earlier than the unknown end of
the transmission. ADR-094 keeps the admitted maximum across stop and
reinit, with its expiry derived from the return of the radio start call.
The software invariant is testable on the host. Actual RF timing remains
NOT MEASURED.

## ERR-146 — A slotted SET_TX could dispatch after the deadline check

HIGH. The adapter checked the clock before RF-switch preparation and
called RadioLib's default SPI write. Its GPIO pre-wait could delay the
command beyond the slot. The native adapter reproducer observed SET_TX
at expiry and observed the wait flag still set. Recheck after RF-switch
preparation and bypass that wait on a scheduled write (ADR-095).
The firmware retains terminal IRQ and watchdog handling. Hardware timing
is NOT MEASURED.

## ERR-147 — Durable queue advanced after a failed head removal

HIGH. If `RecordStore::popFront()` returned false after a terminal
outcome, the RAM queue still removed its head and offered the next
payload. The next successful pop could remove a different record from
the one being settled. Reproduce with two records and a failed first
pop through the production queue. Keep the head and its outcome pending
until the durable FIFO advances (ADR-096).

## ERR-148 — Both README equations shared malformed row breaks

LOW. The matching LaTeX blocks used a single backslash at each row break.
The consistency checker only compared the two blocks. Correct the
separators, check both blocks for single trailing backslashes, and
compile the corrected equation with pdfLaTeX.

## ERR-149 — Preflash checks allowed destructive identity and session changes

HIGH. On `6448caa`, a same-generation image could lower Gateway session
9 or a Client floor. Ordinary replacement could change the role or node,
and unrecognized nonempty target bytes were treated as an earlier
partition layout. A legacy image could also have mismatched role and
credential identities. The offline installer now refuses these cases
before write (ADR-097).

## ERR-150 — Nominal airtime was reported as deployment cadence

HIGH. Under a 1 % rolling rule, the analytical model accepted a 360 s
interval for one SF10 Client with 16 B. With nominal frame charges at
that cadence, the tenth Gateway and Client reservations were refused.
Count the reusable watchdog headroom and the retained completion bucket.
Use a uniform 420 s planning cadence in this example. ERR-139 physical
evidence remains open (ADR-098).

## ERR-151 — Gateway feasibility budgeted unreachable rosters

MEDIUM. CLOSED — VERIFIED on HOST. At a 32 B ceiling, the 15 s
calendar fits at most three Clients. The start-time check and Python
model charged for eight at a full registry. With a synthetic allowance
equal to the three-Client frame plus watchdog headroom, the original
firmware incorrectly refused start. At 1 % duty it reported 525 s
uniform Gateway spacing rather than 420 s. Both checks now use the
calendar limit with the fastest production slot costs.
[Red tests](../../logs/test/iteration-077-red.log) ·
[Capacity bound](../research/DUTY_LIMITED_MODE.md#iteration-077-eight-hour-capacity-bound)

## ERR-152 — Inventory lost the inherited platform pin

MEDIUM. CLOSED — VERIFIED on HOST. The FRESHNESS build succeeded,
but the inventory saw an empty platform in the child section.
Resolve the single direct parent, check local overrides, reject missing
or nested parents and flag conflicting RadioLib versions. The two
focused regression cases failed before the fix and pass after it.
[Iteration 078 failures](../../logs/test/iteration-078-red.log) ·
[Rerun](../../logs/test/iteration-078-focused.log)

## ERR-153 — The default build could silently select FRESHNESS

MEDIUM. CLOSED — VERIFIED on HOST. Adding a scheduler define to the
parent left the preset check green while both environments selected
FRESHNESS. The first check missed a define with no space after `-D`.
Reject the macro in either parent flag list. Both spellings now fail
the fixture check as expected. The child must inherit the original
project flags and add exactly the FRESHNESS selection.
[Iteration 078 failures](../../logs/test/iteration-078-red.log) ·
[Rerun](../../logs/test/iteration-078-focused.log)

During the documentation update, the existing consistency check
also rejected both results tables until the default environment
name and native transcript were present. The final check passed.

## ERR-154 — Duplicate identities admitted on FIFO restore

HIGH. CLOSED — VERIFIED on HOST, iteration 079. Two different samples
could carry the same valid stream and sequence. RecordSink can ACK the
second as a duplicate without passing it to the application. The
synthetic restore reproduced admission of a nonadjacent collision.
PayloadQueue now rejects the batch without popping storage. Distinct
streams with the same sequence still restore. Physical B11 remains open.
[Red](../../logs/test/iteration-079-red.log) · [Verification](../../logs/test/iteration-079-delivery.log)

## ERR-155 — Unknown queue settings admitted

HIGH. CLOSED — VERIFIED on HOST, iteration 079. An unknown policy
could select volatile operation and an unknown overflow value could
select eviction. Both were accepted by PayloadQueue::begin. Validate
both enums before loading storage. The inactive queue refuses submission.
[Red](../../logs/test/iteration-079-red.log) · [Verification](../../logs/test/iteration-079-delivery.log)

## ERR-156 — Capacity reduction hid pending records

Severity HIGH. Status CLOSED — VERIFIED on host. Iteration 080,
optional STORE_AND_FORWARD, firmware 0.3.0-alpha.1, wire 7.

Store two samples and restart with capacity one. The old queue requested
one entry and accepted the prefix. After that entry left, a new sample's
ACK could remove the hidden second entry. The regression reproduces
partial startup. The removal consequence follows from FIFO order.
`src/app/payload_queue.cpp` now requests the full buffer. The header
and memory fixture require the total count. No change to stored bytes.
`pio test -e native -f test_delivery -v` exited 1
[before](../../logs/test/iteration-080-red.log). The
[full run](../../logs/test/iteration-080-native.log) exited 0 and
verified refusal followed by ordered recovery. Physical B11 remains open.

## ERR-157 — Capacity model failed as a Python module

Severity MEDIUM. Status CLOSED — VERIFIED. Iteration 080, host planner,
firmware 0.3.0-alpha.1, wire 7 unchanged.

From the repository root the module looked for a top-level
`regional_profiles` while direct script execution could find its sibling.
Use a relative import in package mode. Compare both exit codes and both
output streams for accepted SF7 and rejected SF10 plans.
[Focused failure](../../logs/test/iteration-080-model-red.log) exited 1.
[Python discovery](../../logs/test/iteration-080-python.log) exited 0.

## ERR-158 — Concurrent builds lost SCons state

Severity LOW. Status CLOSED — VERIFIED locally. Iteration 080, build
environment, firmware 0.3.0-alpha.1, wire 7 unchanged.

Both board builds sharing the default build directory with a concurrent
native suite exited 1 with a missing .sconsign311.dblite. The exact
cleanup sequence is unknown. Isolated build directories passed without
a source change. [Commands and results](BUILD_MEMORY.md#iteration-080-backlog-and-capacity-model)

### ERR-156 compatibility follow-up

Iteration 081. The first fix covered total-count adapters. A legacy
adapter still hid the suffix when its copied count equaled the maximum
queue capacity. The red case failed on the imported patch. Reading one
additional slot at startup makes both adapter conventions reject overflow.
The ordered cases exercise sequence wrap, unknown feedback, and one
removal for each accepted payload. The separate lost-ACK reset case checks
zero removals before feedback and one removal after acceptance.
[Red and rerun](../../logs/test/iteration-081-delivery.log)

## ERR-159 — Runtime submission bypassed the attached queue

Severity HIGH. Status CLOSED — VERIFIED on HOST. Iteration 082.
A provisioned Client accepted a sample through `submitPayload` while
its attached durable FIFO stayed empty. The runtime now forwards
submissions to the attached queue and preserves backpressure. The
native runtime regression failed before the fix. The rerun covers two
accepted samples, a full queue and no pop without ACK.
[Red and rerun](../../logs/test/iteration-082-runtime.log)

## ERR-160 — Radio startup failure blocked durable submission

Severity HIGH. Status CLOSED — VERIFIED on HOST. Iteration 083.
A provisioned Client with a healthy flash FIFO returned INACTIVE
for a sample when radio initialization failed. Submission now permits
managed flash buffering without a link, provided the role is valid and
reboot is not pending. No transmission is attempted before radio startup.
The legacy single-sample path still requires a link.
[Failed and passing test](../../logs/test/iteration-083-runtime.log)

## ERR-161 — Unknown Gateway sink result acknowledged DATA

Severity HIGH. Iteration 084. A Gateway application callback returned an
out-of-range SinkResult on the secure link. The previous ACK predicate
accepted every value except REFUSED, so the Client completed the sample
as ACCEPTED. Durable callers could then discard the head without a valid
application decision. The host production-link test returned ACCEPTED
(value 1) instead of MISSING (value 2). Limit ACKs to ACCEPTED, PERSISTED
and DUPLICATE. Exercise the first out-of-range value and UINT8_MAX.
The existing ACCEPTED, PERSISTED and REFUSED cases and a new DUPLICATE
control preserve the valid meanings.
[Reproduction and verification](../../logs/test/iteration-084-delivery.log)

## ERR-162 — OSV failed on a new advisory with no fixed release

Severity MEDIUM. Status CLOSED — VERIFIED for the host gate. Iteration
085. Nightly run 50945382668 failed at “Known vulnerabilities in locked
packages.” OSV reported GHSA-rr9w-vmjp-9cg9 for `pillow==13.0.0` on
2026-12-22. The advisory covers integer division and modulo in Pillow
ImageMath. There was no fixed release at the time of the failure.
Matplotlib brings Pillow into the tool lock for optional experiment
plots. The repository does not call ImageMath or pass untrusted images
to it. [Advisory](https://github.com/advisories/GHSA-rr9w-vmjp-9cg9)

Add one version-exact exception through 2027-01-21 UTC (ADR-107).
The live OSV query returned 1 before the change and 0 afterward with the
exception printed. The offline suite fails on expired, stale, malformed
or out-of-scope entries. The weekly lock refresh exposes future fixes
for review. Remove the exception when it no longer matches.
[Baseline scan](../../logs/test/iteration-085-osv-baseline.log) ·
[Updated scan](../../logs/test/iteration-085-osv-live.log) ·
[Regression tests](../../logs/test/iteration-085-osv-green.log)

## ERR-163 — Documents explained the index wrongly and GitHub refused formulas

Severity LOW, documentation only. Status CLOSED —
VERIFIED on the host. Iteration 086. The code was correct in every case.

1. The scheduler page called $`h_i^2-z_i^2`$ the continuous form of the
   Max-Weight term of F6, and twice the age area that a delivery removes.
   Both are wrong. F6 uses a linear Lyapunov function and gets
   $`\beta_i p_i(h_i-z_i)`$. F5 uses a quadratic one and gets
   $`\alpha_i p_i h_i(h_i+2)`$. The term of this project is the decrease of
   $`h_i^2`$ at a delivery. No paper proves a bound for this combination.
2. The text said that all four history weights decay per poll. The weights
   of Requests and deliveries decay per Request.
3. The frame figure and the architecture figure showed a group with SF7,
   SF8 and SF9 DATA. That group needs 15.332 s and does not fit the frame of
   15 s. The figures now show SF7, SF7 and SF8, 14.100 s.
4. Algorithm 3 left out the rollback after a loss at SF10 and the Grants
   that the airtime budget limits.
5. Several symbols had two or three meanings, and the listings used other
   letters than the text.
6. GitHub refused `\operatorname`, and Markdown changed `\,` and `\{`
   inside plain `$...$`, so products appeared with commas.
7. The illustration of ATS-LoRa divided the EABS mode by angle and
   distance. The paper divides it by angle only. The Blind ADR
   illustration still named a fixed SF7 firmware.

The consistency check now rejects the formula forms of item 6, and tests
compare the estimator formulas and the figures with the code.

## ERR-164 — The freshness model gave all packets of a frame one start time

Severity MEDIUM, host model only. Status CLOSED — VERIFIED on the host.
Iteration 087. The firmware charges each packet at its own launch time
and was correct.

`tools/freshness_model.cpp` passed the frame start to
`AirtimeAccountant::admit` for the Beacon, the Grant and every bitmap,
and did not read the result. Commit `80700c1` of 12 December 2026 made
the accountant refuse a packet that starts while another is pending.
From then on the model charged only the Beacon. With 16 Clients under
the 1 % limit it reported 128 s of Gateway transmit time per hour
against a budget of 36 s.

The model now charges each packet at its slot in the calendar and stops
when a reserved packet is refused. `test_freshness_model.py` runs one
duty-limited scenario and compares it with the archive. It fails on the
old model and passes on the new one.

The archived rows of iteration 058 predate the commit. They charge every
packet at the frame start. With packets charged back to back from the
frame start, 1,906 of 1,920 ROTATION and FRESHNESS rows are equal in every
column except the host selection times, on another compiler and system.
Of the other 14, 12 have 128 Clients, one 64 and one 16. Their mean age
differs by at most 4.95 %, and the cause was not examined. An independent
review then asked for the slot times. The rerun of the 48 scenarios with
slot times gives the same counts, 46 lower and 2 higher, and moves the
ranges at 1 % duty by at most 1.2 points. The build memory names no other
result of this model after the commit. The experiment engine uses packet
times and does not have this fault.
[Before](../../logs/test/iteration-087-model-red.log) ·
[After](../../logs/test/iteration-087-model-green.log) ·
[Archive comparison](../../logs/test/iteration-087-model-archive.log) ·
[Rerun with slot times](../../logs/test/iteration-087-slot-times.log)
