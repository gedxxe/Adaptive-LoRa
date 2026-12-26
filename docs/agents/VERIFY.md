# Verification, records and writing

## Prerequisites

[Set up the tools](../en/CI.md#set-up-the-tools) once on each computer.

## Verification order

1. A worker runs the checks of its brief and of its row in
   [ROLES](ROLES.md#work-with-several-agents).
2. The supervisor runs the complete matrix on the integrated candidate. No
   coding iteration is complete before that.
3. CI repeats the matrix on the pull request. It does not replace step 2.

An iteration that changes only documents needs the consistency check and the
row of the changed artifact. List the checks that were not run.

## Verification matrix

Check each exit code. Build the firmware first: the RadioLib airtime check
needs its library source.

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

In PowerShell remove the two `$env:` variables afterwards. For one suite add
`-f`, for example `pio test -e native -f test_rotation -v`.

| Change | Also run |
|---|---|
| Runtime or build options | The application-only image and each enabled option in its own build folder. [Configuration](../en/CONFIGURATION.md) |
| Group selection | `pio run -e heltec_freshness` |
| Figures or claims | `python -m tools.figures.draw --check`, `python -m tools.experiments.claims --check` |

- Report the case count of each suite and every skipped case.
- `test_secure_link` runs the 128-Client long-run test and takes about nine
  minutes. A failure names the invariant, seed, time and node. Set
  `settings.trace` and `settings.traceNode` to print its frames.
- Keep seeds fixed. Keep protocol logic out of `soak_network.h`.
- Two runs in one build folder corrupt each other (ERR-099). End the whole
  process tree of a stopped run before the next build.

## Saving output

Save complete output under `logs/build/` or `logs/test/` as
`iteration-NNN-build.log`, `-native.log`, `-python.log`, or with a suffix
such as `iteration-NNN-red-startup.log` for a test that failed before a fix.
Write `$ command`, its output, then `Exit code: N`. Replace workstation
paths and user names with placeholders.

Never edit a completed log. A log stays in the tree while a page, claim or
test uses it (ADR-110).

## Reproducible images

Two clean builds of one commit give the same image with identical build
configuration and effective epoch, using one toolchain on one host type.
The build uses `SOURCE_DATE_EPOCH` if it is set, else the time of
the HEAD commit. A source archive without Git needs an explicit epoch. Windows
and Linux images differ (ERR-116). Publish digests only for clean commits,
with commit and toolchain versions.

## Records

Take numbers from [STATE](STATE.md). ADR-029, ERR-039 and ERR-040 were never
assigned.

| File | When | Write |
|---|---|---|
| [BUILD_MEMORY](../en/BUILD_MEMORY.md) | Every iteration | One section at the end. Keep about five in full, move older ones to the index. |
| [STATE](STATE.md) | Every iteration | Table, last iteration, in flight, open work. Replace old text. |
| [ASSURANCE](../en/ASSURANCE.md) | A requirement, its test, a failure mode or the evidence changes | The status table and the affected rows |
| [ERROR_LOG](../en/ERROR_LOG.md) | An error, failed test or blocking warning | A new entry, or a status note |
| [DECISIONS](../en/DECISIONS.md) | A decision changes | A new entry. Move the replaced one to the index with its successor. |
| [CHANGELOG](../../CHANGELOG.md) | A release or a change that a user sees | A line under Unreleased |

Never rewrite a recorded result or an old outcome. Add a dated correction that
names the entry and the evidence.

### Build memory entry

```markdown
## Iteration NNN short title

YYYY-MM-DD WIB. Branch `name` from `main` at `full-sha`. Firmware, wire,
PHY and NVS schema: unchanged, or what changed.

- Request and what changed, by file.
- Commands, exit codes, case counts and toolchain, with log links.
- Boards and setup, or NOT MEASURED.
- ERR and ADR numbers. Who checked the work. Next action.
```

For an error use the [entry form](../en/ERROR_LOG.md#entry-form). A full
entry has no index row. When the status of an error changes, update its entry
or its index row and the table of open or board errors in the same change.

### Decision entry

Context, decision and consequence, a few lines each. Name what it replaces.

## Review before commit

Read the whole diff. Run `git diff --cached --check`. Look for credentials,
names, sites, private paths, device identifiers, field captures and payload
bytes. Write "the owner" or "the operator" for a person.

`tools/check_consistency.py` compares fixed values, links, commands and record
numbers. It does not read the meaning of a sentence. Compare each changed
requirement in [ASSURANCE](../en/ASSURANCE.md) and each number in prose with
the source.

## Writing and claims

Short sentences in the present tense, exact values with units, the actor
named. Define a term once and use the same word after that.

- No promotion words, no intensifier without a number, no em dash, no closing
  summary.
- Do not write history or text about the document into a current page. State a
  limit where it applies.
- Every number names its [evidence class](README.md#evidence) and is found in
  the code, a script or a log. Unknown physical quantities are NOT MEASURED,
  NOT AVAILABLE or TBD.
- A model result names its assumptions, an operator report without a raw
  capture is named as such.
- Write "rotates 128 registered Clients through groups of at most eight",
  never "supports 128 nodes simultaneously".
- A comparison needs the same route, antennas, load, control PHY, period and
  retry policy. Report the spread over runs and Clients, and the results
  that speak against the method.
- Write "confirm the permitted frequency, EIRP and airtime". The repository
  proves no regulatory compliance.
- The Chinese page has the same numbers, commands, serial tokens and
  equations. A Chinese heading that other pages link to has an
  `<a name="...">` anchor with the English slug.
- Formulas: inline ``$`...`$``, blocks ` ```math `, `\mathrm{}` for names,
  `\lvert` and `\rvert` in tables. GitHub refuses `\operatorname`. One symbol
  has one meaning on every page (ADR-108). A person checks that.
- Figures come from `tools/figures` or a LaTeX source, with values from the
  model or a named source. Never draw an invented measurement.

## Final report

The fields of the [pull request form](../../.github/pull_request_template.md),
milestone state, next task, branch, commit and merge state.
