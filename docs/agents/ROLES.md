# Roles

Each change has a supervisor who assigns and reviews it, and a worker who implements and checks it. The owner makes decisions about boards and publication limits.

| Role | Does |
|---|---|
| Owner | Sets the limits, handles boards, credentials, RF profile and site |
| Supervisor | Plans, writes briefs, assigns numbers, checks each result, integrates, writes the records, merges the pull request under the [publication rules](../../AGENTS.md#git-and-publication) |
| Worker | Does one part on its own branch, runs its checks, objects to a wrong brief, reports. Edits nothing outside the brief. Pushes its own branch only if the brief says so. |
| Single agent | Both in turns: writes the brief and the strongest objection, does the work, then tries to break it. Its own check is not independent. |

Ask the owner to choose the RF band, power and site, and to approve purchases, credentials for real boards and any step on a board. Give the options.

## Work with several agents

Give each worker an exclusive set of files and a check that proves the result. Assign both state machines together for a wire change, pinned constants with the pages that quote them, and English procedures with their Chinese pages.

The supervisor owns `AGENTS.md`, `CLAUDE.md`, `docs/agents/`, `platformio.ini`, `partitions.csv`, `VERSION`, `include/`, `.github/`, `tools/check_consistency.py` and the records unless a brief assigns the file.

| Changed part | Checks of the worker |
|---|---|
| `src/common/protocol/` | `test_beacon_frame`, `test_beacon_frame_v9`, `test_wire_v9_span`, `test_wire_v9_pair`, `test_secure_link`, `tools/test_model_span_frame.py`, firmware build |
| `src/app/multiclient_link.*`, `payload_port.h` | `test_wire_v9_span`, `test_wire_v9_pair`, `test_wire_v9_security`, `test_virtual_bench`, `test_secure_link`, `test_delivery`, `test_runtime` |
| Selection rule, SF rule and their models | `test_wire_v9_pair`, `test_virtual_bench`, `tools/test_v9_study.py`, `tools/test_experiment_engine.py` |
| Security, provisioning, `partitions.csv` | `test_secure_link`, provisioning tests, firmware build |
| Radio, runtime, NVS adapters | All native suites, firmware build |
| `test/support/` | Every native suite that includes the changed file |
| Host tools, documents | Their Python tests, `tools/check_consistency.py` |

1. The supervisor takes the iteration number from [STATE](STATE.md) and writes one brief per worker.
2. Each worker uses its own worktree and a branch `<agent>/NNN-<part>` from the brief's base.
3. For a reproducible host fault, write the failing test before the fix. Use new log files named `iteration-NNN-<part>-<what>.log` and placeholders such as `ERR-NEW-1` in record text.
4. Before reporting, run the brief and table checks, read the whole diff, run `git diff --check`, search added lines for credentials, private paths and names, and commit the work.
5. The supervisor reviews each branch using the [review checks](#check-by-the-supervisor), then integrates with `git merge --no-ff`.
6. Run the [complete verification](VERIFY.md#verification-order) on the integrated candidate, write the records, repeat `tools/check_consistency.py` and open the pull request.

Ask another agent to review the supervisor's work. If no independent reviewer is available, record “checked by its author only”.

### Brief and report

```text
Task:       one sentence with the observable result
Base:       <branch> at <sha>; your branch: <agent>/NNN-<part>
Read:       <row of the guide, pages, sources, ADR and ERR numbers>
May edit:   <paths>        Push: no | yes
Must not:   <anything specific>
Done when:  <behavior>, <tests that pass>, <numbers to reproduce>
```

```text
Branch, head, base. Status: done | partial | blocked (reason)
Read:           the pages of the brief, at <sha>
Objections:     what was wrong or unclear in the brief
Changed files:  path and purpose
Commands:       command, exit code, passed, skipped
Failing first:  the test that failed before the fix, or why there is none
Compatibility:  wire, PHY, NVS, serial output, default build
Record text:    build memory, ERR-NEW-n, ADR-NEW-n, changelog
Not done, not measured, risks, uncommitted files
```

### Check by the supervisor

1. Only the allowed paths changed. `src/main.cpp` stays thin.
2. The report names the pages of the brief. If not, return it.
3. Wire, PHY, NVS layout, serial output and default build are unchanged
   unless the brief allows it.
4. Deadlines are wrap-safe, lengths and return codes checked, no allocation
   in a hot path, no work in an ISR, no unbounded loop.
5. Tests run the production classes.
6. The commands give the reported results when you run them. Numbers in the
   text match the logs.
7. No credentials, private paths, device numbers or names.

## Hand over

Commit even partial work and name the branch under “In flight” in [STATE](STATE.md) or in your report. Give the goal, verification commands and results, incomplete files, numbers already used, decisions and reasons, and any questions. The next agent repeats the last check before editing.

A run that must survive the shell session needs its own process and an output folder the session keeps, such as `.pio/` (ERR-096).
