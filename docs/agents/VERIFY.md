# Verification and records

How to check a change, save the evidence and update the engineering
records. [AGENTS.md](../../AGENTS.md) states when each step is required.

## Prerequisites

- Use the PlatformIO Python for host tools. On Windows it is
  `%USERPROFILE%\.platformio\penv\Scripts\python.exe`. The `pio` launcher
  sits in the same folder.
- `native` compiles the installed ESP-IDF Mbed TLS 3.6.6 sources, or
  the copy named by `ADAPTIVE_LORA_MBEDTLS_DIR`.
- The provisioning tests need `cryptography` and
  `esp-idf-nvs-partition-gen==0.2.0` in that Python.
- A first build on a clean machine downloads the Arduino framework and
  can take several minutes. Record a download or resolution failure in
  the error log rather than retrying silently.

## Verification matrix

Run all of these before reporting a coding iteration complete, and
check each exit code.

```sh
pio run -e heltec_wifi_lora_32_V3_secure
pio test -e native -v
python -m unittest discover -s tools -p "test_*.py" -v
python tools/check_consistency.py
```

Then run the native suites once more with every SF option enabled, in a
separate shell so the variable does not leak into later builds:

```sh
PLATFORMIO_BUILD_FLAGS="-DADAPTIVE_LORA_REQUEST_SF_START=1 -DADAPTIVE_LORA_EARLY_DOWNSHIFT=1 -DADAPTIVE_LORA_SF10_RETRY=1" pio test -e native
```

When a change touches the firmware runtime or the build options, also
build the application-only variant in its own build directory:

```powershell
cmd /d /c 'set PLATFORMIO_BUILD_SRC_FLAGS=-DADAPTIVE_LORA_SECURE_APP_ONLY=1&&set PLATFORMIO_BUILD_DIR=.pio/secure-app-build&&pio run -e heltec_wifi_lora_32_V3_secure'
```

GitHub Actions runs this matrix and more on every pull request: the
sanitizers, fuzzing, six option builds with a size budget, static
analysis, secret scanning and the dependency pins. A green CI run does not
replace the local run and its record in the build memory; record the run
ID next to it. [CI](../en/CI.md)

A documentation-only change needs at least the consistency checker and
its test suite. State in the build memory which parts of the matrix you
ran and why.

Report the case count for each suite, and any skipped case. `-v` on
`native` prints the capacity rows that the protocol tables quote. Tests
whose expectation depends on an SF option read it from `kAdrParams` or
the option macro, so both runs check the behavior of their own build.

`test_secure_link` includes seeded soak runs from
`test/support/soak_network.h`. They print one `SOAK` line per run. A
failure names the invariant, seed, time and node. Set `settings.trace`
for that seed to print each frame and the Gateway's SF reviews, and
`settings.traceNode` to keep only one Client's lines in a large run.
`settings.stationaryFloors` draws each Client's DATA SF floor once, as
for fixed meters. The suite runs the full 128-Client registry and takes
about nine minutes. Keep new seeds deterministic and keep the harness
free of protocol logic: it models the channel and checks the calendar
through the production functions.

An opt-in build runs only the stationary 128-Client case over seeds 41–48
and two ADR rules for ERR-095, and prints the first-delivery frame per SF
floor. `ADAPTIVE_LORA_LONG_SOAK=1` runs every seed, a seed number runs that
seed alone, about 12 minutes:

```sh
PLATFORMIO_BUILD_FLAGS=-DADAPTIVE_LORA_LONG_SOAK=41 pio test -e native -f test_secure_link -v
```

On Windows PowerShell, set `$env:PLATFORMIO_BUILD_FLAGS` first and clear
it afterwards, because the variable applies to every build in the shell.
A run that must outlive the agent's shell session needs a process that
the session does not own, and its output belongs in a folder that the
session does not clean, such as the ignored `.pio/` folder (ERR-096).
To stop a background run, end its whole process tree and check that no
`pio` or `program.exe` process remains before the next build. Two runs
in one build folder corrupt each other (ERR-099).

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
of the same commit with the same toolchain give the same image. Since
iteration 060 it also maps the PlatformIO core and project directories to
fixed names, so the image carries no path of the build machine (ERR-116). The build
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
| [ASSURANCE](../en/ASSURANCE.md) | When a requirement, its code, its tests, a failure mode or the evidence class changes | The affected rows |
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
