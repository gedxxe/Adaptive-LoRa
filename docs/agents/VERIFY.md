# Verification and records

How to check a change, save the evidence and update the engineering
records. [AGENTS.md](../../AGENTS.md) states when each step is required.

## Prerequisites

- Use the PlatformIO Python for host tools. On Windows it is
  `%USERPROFILE%\.platformio\penv\Scripts\python.exe`. The `pio` launcher
  sits in the same folder.
- `native_secure` compiles the installed ESP-IDF Mbed TLS 3.6.6 sources,
  or the copy named by `ADAPTIVE_LORA_MBEDTLS_DIR`.
- The provisioning tests need `cryptography` and
  `esp-idf-nvs-partition-gen==0.2.0` in that Python.
- A first build on a clean machine downloads the Arduino framework and
  can take several minutes. Record a download or resolution failure in
  the error log rather than retrying silently.

## Verification matrix

Run all of these before reporting a coding iteration complete, and
check each exit code.

```sh
pio run -e heltec_wifi_lora_32_V3
pio run -e heltec_wifi_lora_32_V3_research
pio run -e heltec_wifi_lora_32_V3_multiclient
pio run -e heltec_wifi_lora_32_V3_adaptive
pio run -e heltec_wifi_lora_32_V3_rotating
pio run -e heltec_wifi_lora_32_V3_secure
pio test -e native
pio test -e native_multiclient
pio test -e native_adaptive
pio test -e native_rotating -v
pio test -e native_secure -v
python -m unittest discover -s tools -p test_capture_bench.py -v
python -m unittest discover -s tools -p test_tdma_feasibility.py -v
python -m unittest discover -s tools -p test_adr_shadow.py -v
python -m unittest discover -s tools -p test_model_multiclient.py -v
python -m unittest discover -s tools -p test_check_consistency.py -v
python -m unittest discover -s tools -p test_adr_sim.py -v
python -m unittest discover -s tools -p test_secure_provision.py -v
python -m unittest discover -s tools -p test_reproducible_build.py -v
python tools/check_consistency.py
```

When a change touches the secure profile, also build the
application-only variant in its own build directory:

```powershell
cmd /d /c 'set PLATFORMIO_BUILD_SRC_FLAGS=-DADAPTIVE_LORA_SECURE_APP_ONLY=1&&set PLATFORMIO_BUILD_DIR=.pio/secure-app-build&&pio run -e heltec_wifi_lora_32_V3_secure'
```

A documentation-only change needs at least the consistency checker and
its test suite. State in the build memory which parts of the matrix you
ran and why.

Report the case count for each environment and suite, and any skipped
case. `-v` on `native_rotating` and `native_secure` prints the capacity
rows that the protocol tables quote.

`native_adaptive`, `native_rotating` and `native_secure` include seeded
soak runs from `test/support/soak_network.h`. They print one `SOAK` line
per run. A failure names the invariant, seed, time and node. Set
`settings.trace` for that seed to print each frame and the Gateway's SF
reviews, and `settings.traceNode` to keep only one Client's lines in a
large run. `settings.stationaryFloors` draws each Client's DATA SF floor
once, as for fixed meters. The rotating and secure suites run the full
128-Client registry, so `native_rotating` takes about three minutes and
`native_secure` longer. Keep new seeds deterministic and keep the harness
free of protocol logic: it models the channel and checks the calendar
through the production functions.

An opt-in sweep repeats the stationary 128-Client case over 32 runs for
ERR-095. It is not part of the matrix and takes 25 to 30 minutes:

```sh
PLATFORMIO_BUILD_FLAGS=-DADAPTIVE_LORA_LONG_SOAK=1 pio test -e native_rotating -v
```

On Windows PowerShell, set `$env:PLATFORMIO_BUILD_FLAGS` first and clear
it afterwards, because the variable applies to every build in the shell.

## Review before commit

- Inspect the complete diff and confirm `src/main.cpp` is still a thin
  delegate.
- Review every staged diff and run `git diff --cached --check`.
- Check that no credentials, private paths, device identifiers, raw field
  captures or payload bytes from the secure profile are staged.

## Saving output

Save useful complete output under `logs/build/` or `logs/test/`, named
by iteration: `iteration-NNN-build.log`, `iteration-NNN-native.log`,
`iteration-NNN-python.log`, plus a short suffix for a focused run such
as `iteration-NNN-red-startup.log` for a failing test captured before a
fix. Write each command as `$ command`, then its output, then
`Exit code: N`. Replace workstation paths and user names with
placeholders, trim trailing whitespace, and say in the build memory that
you did. Never edit a completed log; add a new one.

## Reproducible images

The Arduino core and RadioLib embed the compile date and time. Since
iteration 047, `tools/reproducible_build.py` sets `SOURCE_DATE_EPOCH` to
the HEAD commit time for every firmware environment, so two clean builds
of the same commit with the same toolchain give the same image. The build
output prints the value. An explicit `SOURCE_DATE_EPOCH` wins, and a
source archive without Git falls back to an ordinary build. A working tree
with uncommitted changes still uses the HEAD time, so publish hashes only
for clean commits. Record the commit, toolchain versions and digest with a
release. [Iteration 045 evidence](../../logs/build/iteration-045-reproducible-build.log) ·
[Iteration 047 evidence](../../logs/build/iteration-047-reproducible-build.log)

## Records

Every coding or build iteration, including a failed one, updates these
files. Number new entries after the last one in each file. When several
agents work at once, the integrating agent assigns numbers; see
[orchestration](ORCHESTRATION.md#shared-records). ADR-029, ERR-039 and
ERR-040 were never assigned. Do not fill those gaps.

| File | When | What to write |
|---|---|---|
| [BUILD_MEMORY](../en/BUILD_MEMORY.md) | Every iteration | One new section at the end |
| [PROGRESS](../en/PROGRESS.md) and its [Chinese companion](../zh-CN/PROGRESS.md) | Every iteration | Refresh the current-state table and any result that changed |
| [ERROR_LOG](../en/ERROR_LOG.md) | Each error, failed test or blocking warning | A new `ERR-NNN` entry, or an appended status note on an existing one |
| [DECISIONS](../en/DECISIONS.md) and its [Chinese companion](../zh-CN/DECISIONS.md) | When a decision changes | A new `ADR-NNN` in both languages |
| [CHANGELOG](../../CHANGELOG.md) | Release, behavior or user-visible documentation changes | An entry under the release or under Unreleased |
| Chinese guides | When an operator procedure or decision changes | The matching section in `docs/zh-CN/` |
| [STATE](STATE.md) | Every iteration | The ledger table, last iteration, in-flight rows, next steps and open risks. The checker compares the table with the records. |
| [Backlog](BACKLOG.md) | Every iteration | Mark finished items with the iteration number and add new ones |

### Build memory entry

Match the recent entries: a dated heading, then short bullets.

```markdown
## Iteration NNN short title

YYYY-MM-DD WIB. Branch `branch-name` from `main` at `full-sha`.
Firmware, wire versions, PHY and NVS schema: unchanged, or what changed.

- Objective, and the owner's report or request that started it.
- What changed, by file and responsibility.
- Exact commands, exit codes and case counts, with log links.
- Toolchain versions when a build ran.
- Roles, boards and setup used, or NOT MEASURED / NOT AVAILABLE.
- Findings, with ERR and ADR numbers.
- Next action.
```

### Error entry

The template at the top of the error log lists every field. A short
entry is fine if it covers these:

```markdown
## ERR-NNN — Short title

Severity LOW|MEDIUM|HIGH|CRITICAL. Status OPEN|INVESTIGATING|FIXED — UNVERIFIED|CLOSED — VERIFIED|WONTFIX.
Iteration NNN, component, firmware and wire version.

What was expected, what happened and how to reproduce it. The confirmed
cause, or the suspected causes marked as unproven. The fix and the
files it touched. The verification command, exit code and log link.
What still needs a physical test.
```

Do not change an old entry's text. Append a dated status note under it.

### Decision entry

Recent ADRs are one or two short paragraphs: the decision, the reason
and what stays the same. Write the Chinese ADR with the same number and
content.

## Final report

List:

- Changed files and their roles.
- Build and test commands with exit codes, case counts, skipped cases and
  toolchain versions.
- Behavior and compatibility changes, including wire, PHY and NVS.
- Physical checks performed, or that none were.
- Unresolved risks and the milestone state.
- The next task.
- Publication state: branch, commit, PR and merge status.

The [pull request template](../../.github/pull_request_template.md)
carries the same fields.

Keep the evidence classes separate. A compile, a native test, an
analytical model, a simulation and a physical measurement each prove
different things.
