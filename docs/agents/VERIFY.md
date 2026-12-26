# Verification, records and writing

## Prerequisites

Git, 64-bit Python 3.11 with `venv`, and `gcc` and `g++` with C++17 on
`PATH`. On Windows use the MSYS2 UCRT64 package
`mingw-w64-ucrt-x86_64-gcc` and add its `ucrt64/bin` to `PATH`.

```powershell
py -3.11 -m venv .pio/host-venv
$env:Path = (Resolve-Path .pio/host-venv/Scripts).Path + ';' + $env:Path
python -m pip install -r tools/ci/platformio.in -r tools/ci/requirements.in
python -m pip check
pio --version
```

On macOS and Linux:

```sh
python3.11 -m venv .pio/host-venv && . .pio/host-venv/bin/activate
python -m pip install -r tools/ci/platformio.in -r tools/ci/requirements.in
```

The `.in` files pin direct dependencies. The `.txt` locks hold wheel hashes
for CPython 3.11 on Linux x86-64. Use them there with `--require-hashes`,
as CI does.

### Native Mbed TLS sources

`native` needs the Mbed TLS 3.6.6 sources. The hook finds them in an ESP-IDF
installation of the active PlatformIO folder. Otherwise fetch them:

```sh
export ADAPTIVE_LORA_MBEDTLS_DIR="$PWD/$(sh tools/ci/fetch_mbedtls.sh .pio/mbedtls | tail -1)"
```

```powershell
$mbedRoot = (New-Item -ItemType Directory -Force .pio/mbedtls).FullName
$mbedArchive = Join-Path $mbedRoot 'mbedtls-3.6.6.tar.bz2'
$mbedUrl = 'https://github.com/Mbed-TLS/mbedtls/releases/download/mbedtls-3.6.6/mbedtls-3.6.6.tar.bz2'
curl.exe -fL --retry 3 -o $mbedArchive $mbedUrl
if ($LASTEXITCODE -ne 0) { throw 'Mbed TLS download failed' }
$mbedHash = '8fb65fae8dcae5840f793c0a334860a411f884cc537ea290ce1c52bb64ca007a'
if ((Get-FileHash -LiteralPath $mbedArchive -Algorithm SHA256).Hash -ne $mbedHash) {
    throw 'Mbed TLS archive SHA-256 mismatch'
}
tar.exe -xjf $mbedArchive -C $mbedRoot
if ($LASTEXITCODE -ne 0) { throw 'Mbed TLS extraction failed' }
$env:ADAPTIVE_LORA_MBEDTLS_DIR = Join-Path $mbedRoot 'mbedtls-3.6.6'
```

## Verification matrix

Run all of these before you report a coding iteration complete, and check
each exit code. Build the firmware first: the RadioLib airtime check needs
its library source.

```sh
pio run -e heltec_wifi_lora_32_V3_secure
pio test -e native -v
python -m unittest discover -s tools -p "test_*.py" -v
python tools/check_consistency.py
```

Run the native suites again with the SF options, in their own build folder:

```sh
PLATFORMIO_BUILD_DIR=.pio/native-sf-options PLATFORMIO_BUILD_FLAGS="-DADAPTIVE_LORA_REQUEST_SF_START=1 -DADAPTIVE_LORA_EARLY_DOWNSHIFT=1 -DADAPTIVE_LORA_SF10_RETRY=1" pio test -e native -v
```

In PowerShell set the same two variables through `$env:` first and remove
them afterwards, because they apply to every later build in that shell.

| Change | Also run |
|---|---|
| Runtime or build options | The application-only image in its own build folder. [Configuration](../en/CONFIGURATION.md) |
| Group selection | `pio run -e heltec_freshness` |
| Figures or claims | `python -m tools.figures.draw --check`, `python -m tools.experiments.claims --check` |
| Documents only | At least `python tools/check_consistency.py`. Say in the build memory what you did not run. |

CI runs this matrix and more on each pull request. It does not replace the
local run. [CI](../en/CI.md)

- Report the case count of each suite and every skipped case.
- `test_secure_link` runs the 128-Client long-run test and takes about nine minutes.
  A failure names the invariant, seed, time and node. Set `settings.trace`
  and `settings.traceNode` for that seed to print its frames.
- `-DADAPTIVE_LORA_LONG_SOAK=41` runs the long first-delivery case for seed
  41, about 12 minutes. `1` runs seeds 41 to 48.
- Keep seeds fixed. Keep protocol logic out of `soak_network.h`.
- Two runs in one build folder corrupt each other (ERR-099). End the whole
  process tree of a stopped run before the next build.

## Saving output

Save complete output under `logs/build/` or `logs/test/` as
`iteration-NNN-build.log`, `-native.log`, `-python.log`, or with a suffix
such as `iteration-NNN-red-startup.log` for a test that failed before a fix.
Write `$ command`, its output, then `Exit code: N`. Replace workstation
paths and user names with placeholders and say so in the build memory.

Never edit a completed log. A log stays in the tree while a page, claim or
test uses it (ADR-110).

## Reproducible images

`tools/reproducible_build.py` sets `SOURCE_DATE_EPOCH` to the commit time
and maps build folders to fixed names. Two clean builds of one commit with
one toolchain on one host type give the same image. The ELF debug sections,
and so the image digest, differ between Windows and Linux (ERR-116). A
working tree with changes uses the time of HEAD, so publish digests only for
clean commits, with commit and toolchain versions.

## Records

Every coding or build iteration, also a failed one, updates these files.
Take numbers from [STATE](STATE.md). ADR-029, ERR-039 and ERR-040 were never
assigned.

| File | When | Write |
|---|---|---|
| [BUILD_MEMORY](../en/BUILD_MEMORY.md) | Every iteration | One section at the end. Keep about five in full, move older ones to the index. |
| [STATE](STATE.md) | Every iteration | Table, last iteration, in flight, open work. Replace old text. |
| [ASSURANCE](../en/ASSURANCE.md) | A requirement, its test, a failure mode or the evidence changes | The status table and the affected rows |
| [ERROR_LOG](../en/ERROR_LOG.md) | An error, failed test or blocking warning | A new entry, or a status note |
| [DECISIONS](../en/DECISIONS.md) | A decision changes | A new entry and its index row. Change the state of the replaced one. |
| [CHANGELOG](../../CHANGELOG.md) | A release or a change that a user sees | A line under Unreleased |
| `docs/zh-CN/` | An operator procedure changes | The matching section |

Never rewrite a recorded result or an old outcome. Correct it with a note
that names it.

### Build memory entry

```markdown
## Iteration NNN short title

YYYY-MM-DD WIB. Branch `name` from `main` at `full-sha`. Firmware, wire,
PHY and NVS schema: unchanged, or what changed.

- Objective, and the owner's request.
- What changed, by file.
- Commands, exit codes and case counts, with log links.
- Toolchain when a build ran. Boards and setup, or NOT MEASURED.
- Findings with ERR and ADR numbers. Who checked the work. Next action.
```

### Error entry

```markdown
## ERR-NNN — Short title

Severity LOW|MEDIUM|HIGH|CRITICAL. Status OPEN|FIXED — UNVERIFIED|CLOSED — VERIFIED|WONTFIX.
Iteration NNN, component, firmware and wire version.

Expected, observed, how to reproduce. The confirmed cause, or suspected
causes marked as unproven. The fix and its files. The check, its exit code
and log. What still needs a board.
```

Update the index row and the two tables of open errors in the same change.

### Decision entry

Context, decision and consequence, a few lines each. Name what it replaces.

## Review before commit

Read the whole diff. Run `git diff --cached --check`. Look for credentials,
private paths, device identifiers, field captures and payload bytes. Check
that `src/main.cpp` is still a thin delegate.

## Writing and claims

Write as one engineer to another: short sentences in the present tense,
exact values with units, the actor named ("The Gateway sends a Beacon at
SF9"). Define a term once and use the same word after that.

- No promotion words, no intensifier without a number, no em dash, no
  rhetorical question, no bold inside a sentence, no closing summary.
- State a fact once and link to it. Do not write history or text about the
  document into a current page.
- State a limit where it applies.

Every number names its [evidence class](README.md#evidence) and is found in
the code, a script or a log.

- Unknown physical quantities are NOT MEASURED, NOT AVAILABLE or TBD.
- A model is never RF proof. Name its assumptions: ideal timing, independent
  loss, provisional thresholds.
- An operator report without a raw capture is named as such.
- Registry size, Clients per frame and delivery gap are three quantities.
  "Rotates 128 registered Clients through groups of at most eight" is
  correct. "Supports 128 nodes simultaneously" is not.
- A comparison needs the same route, antennas, load, control PHY, period and
  retry policy. Report the spread over runs and Clients, and the results
  that speak against the method.
- An ACK is application acceptance, not storage.
- Write "confirm the permitted frequency, EIRP and airtime". The repository
  proves no regulatory compliance.

Keep names of people, customers, employers and sites, private systems,
workstation paths and device serial numbers out of tracked files and pull
requests. Say "the owner" or "the operator".

The English page is the reference. The Chinese page has the same numbers, commands,
serial tokens and equations. A Chinese heading that other pages link to has
an `<a name="...">` anchor with the English slug.

Formulas: inline ``$`...`$``, blocks ` ```math `, `\mathrm{}` for names,
`\lvert` and `\rvert` in tables. GitHub refuses `\operatorname`. One symbol
has one meaning on every page (ADR-108).
[Symbols](../en/SCHEDULED_LINK.md#airtime-and-slot-budget)

Figures come from `tools/figures` or a LaTeX source with their caption. Take
values from the model or name the source. Never draw an invented
measurement. [Figure sources](../references/README.md)

## Final report

- Changed files and their roles.
- Commands with exit codes, case counts, skipped cases and toolchain.
- Changes in behavior, wire, PHY, NVS and compatibility.
- Physical checks, or that none were done.
- Risks, milestone state and next task.
- Branch, commit, pull request and merge state.

The [pull request form](../../.github/pull_request_template.md) has the same
fields.
