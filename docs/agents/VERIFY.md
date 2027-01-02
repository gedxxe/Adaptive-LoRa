# Verification, records and writing

Use the verification matrix to check a candidate, then link the evidence in the project records.

## Prerequisites

[Set up the tools](../en/CI.md#set-up-the-tools) once on each computer.

## Verification order

1. The worker runs the checks in the brief and the applicable [ROLES row](ROLES.md#work-with-several-agents).
2. The supervisor runs the complete matrix on the integrated candidate before closing a coding iteration.
3. CI repeats the matrix after the supervisor's check.

For documentation only, run the consistency check and any checks for the changed artifact. List the checks you skipped.

## Verification matrix

Check each exit code. Build the firmware first: the RadioLib airtime check
needs its library source.

```sh
pio run -e heltec_wifi_lora_32_V3_secure
pio run -e heltec_rotation
pio test -e native -v
python -m unittest discover -s tools -p "test_*.py" -v
python tools/check_consistency.py
```

For wire v11 exchanges, use `test_beacon_frame_v9`, `test_wire_v9_span`, `test_wire_v9_pair`, `test_wire_v9_security` and `test_virtual_bench`. Run native suites in both modes. For Rotation Mode set `PLATFORMIO_BUILD_FLAGS=-DADAPTIVE_LORA_ROTATION=1` and use a separate build directory. Recompute the protocol tables with `python tools/model_span_frame.py` and compare the timing terms with the schedule.

| Change | Also run |
|---|---|
| Runtime or build options | The application-only image and each changed option in its own build folder. [Configuration](../en/CONFIGURATION.md) |
| Schedule, queue or recovery | `python tools/compare_bench_model.py` with the native build of `test_virtual_bench` and the [engine](../../tools/experiments/engine/README.md#command-line). It compares the firmware with the engine of the study. |
| Figures or claims | `python -m tools.figures.draw --check`, `python -m tools.experiments.claims --check` |

- Report the case count of each suite and every skipped case.
- `test_secure_link` runs the 128-Client long-run test and takes minutes, with sanitizers the most. A failure names seed, time and node. `settings.trace` and
  `settings.traceNode` print its frames.
- Keep seeds fixed. Keep protocol logic out of `soak_network.h`.
- Two runs in one build folder corrupt each other (ERR-099). End every process
  of a stopped run first.

## Saving output

Save full output in `logs/build/` or `logs/test/`. Use `iteration-NNN-build.log`, `-native.log`, `-python.log`, or a suffix such as `iteration-NNN-red-startup.log` for a pre-fix failure. Record `$ command`, output and `Exit code: N`. Use placeholders for local paths and user names. Keep completed logs intact and retain them while any page, claim or test relies on them (ADR-110).

## Reproducible images

Two clean builds of the same commit produce the same image with the same toolchain, host type and epoch. The epoch is `SOURCE_DATE_EPOCH` if set, otherwise the HEAD commit time. Windows and Linux images differ (ERR-116). Publish digests only for clean commits and give the commit and toolchain versions.

## Records

Take numbers from [STATE](STATE.md). ADR-029, ERR-039 and ERR-040 were never
assigned.

| File | When | Write |
|---|---|---|
| [BUILD_MEMORY](../en/BUILD_MEMORY.md) | Every iteration | One section at the end. Keep about five in full, move older ones to the index. |
| [STATE](STATE.md) | Every iteration | Table, scope, present numbers, in flight, open work. Replace old text. |
| [HISTORY](HISTORY.md) | An iteration closes | Its scope with limits and result, moved from STATE without a change |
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

For an error use the [entry form](../en/ERROR_LOG.md#entry-form). The
[rules](../en/ERROR_LOG.md#rules) say what to change when its status changes.

### Decision entry

Context, decision and consequence, a few lines each. Name what it replaces.

## Review before commit

Read the whole diff and run `git diff --cached --check`. Look for credentials, names, sites, private paths, device identifiers, field captures and payload bytes. Use “the owner” or “the operator” for a person.

`tools/check_consistency.py` checks fixed values, links, commands and record numbers. It matches an erase command against the last partition named before the command in its section. Compare changed requirements in [ASSURANCE](../en/ASSURANCE.md) and numbers in prose with their sources by hand.

## Writing and claims

Write for a reader who meets the project for the first time. Say first what the page or the section is good for, then the
main point, then the detail. Use the present tense, exact values with units, and name the actor. Define a term once and use
the same word after that.

- One paragraph carries one thought, and its sentences lead on from each other. Join a cause with its effect instead of
  cutting them into a row of short statements. Vary the length of the sentences.
- Leave a sentence out if the reader would not miss it. Put a condition next to the statement that it limits, once.
- Numbers that are compared belong in a table. The text says what they mean and names the one or two that matter.
- Steps are a numbered list, parallel facts are a list, an argument is prose.
- The baseline with fixed slots is *static TDMA*. File names, code and recorded logs call it the calendar.

- No promotion words, no intensifier without a number, no em dash, no closing
  summary.
- No history and no text about the document in a current page.
- Every number names its [evidence class](README.md#evidence) and is found in
  the code, a script or a log. Unknown physical quantities are NOT MEASURED,
  NOT AVAILABLE or TBD.
- A model result names its assumptions, an operator report without a raw
  capture is named as such.
- State the registry limit separately from the slot capacity of one frame and of one span.
- A comparison needs the same route, antennas, load, PHY, period and delivery mode. Report the spread over runs and Clients, and the results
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
