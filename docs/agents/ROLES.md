# Roles

| Role | Does |
|---|---|
| Owner | Sets the limits, handles boards, credentials, RF profile and site |
| Supervisor | Plans, writes briefs, assigns numbers, checks each result, integrates, writes the records, merges the pull request under the [publication rules](../../AGENTS.md#git-and-publication) |
| Worker | Does one part on its own branch, runs its checks, objects to a wrong brief, reports. Edits nothing outside the brief. Pushes its own branch only if the brief says so. |
| Single agent | Both in turns: writes the brief and the strongest objection, does the work, then tries to break it. Its own check is not independent. |

Ask the owner for RF band, power and site, purchases, credentials for real
boards and any step on a board. Name the options.

## Work with several agents

Give each worker files that no other worker edits, and a check that proves the
result. Keep a wire change with both state machines, a pinned constant with
the pages that quote it, an English procedure with its Chinese page.

Only the supervisor edits `AGENTS.md`, `CLAUDE.md`, `docs/agents/`,
`platformio.ini`, `partitions.csv`, `VERSION`, `include/`, `.github/`,
`tools/check_consistency.py` and the records, unless a brief names the file.

| Changed part | Checks of the worker |
|---|---|
| `src/common/protocol/` | `test_beacon_frame`, `test_beacon_frame_v9`, `test_wire_v9_span`, `test_wire_v9_pair`, `test_secure_link`, `tools/test_model_span_frame.py`, firmware build |
| `src/app/multiclient_link.*`, `payload_port.h` | `test_wire_v9_span`, `test_wire_v9_pair`, `test_wire_v9_security`, `test_virtual_bench`, `test_secure_link`, `test_delivery`, `test_runtime` |
| Selection rule, SF rule and their models | `test_wire_v9_pair`, `test_virtual_bench`, `tools/test_v9_study.py`, `tools/test_experiment_engine.py` |
| Security, provisioning, `partitions.csv` | `test_secure_link`, provisioning tests, firmware build |
| Radio, runtime, NVS adapters | All native suites, firmware build |
| `test/support/` | Every native suite that includes the changed file |
| Host tools, documents | Their Python tests, `tools/check_consistency.py` |

1. The supervisor takes the iteration number from [STATE](STATE.md) and
   writes one brief per worker.
2. Each worker uses its own worktree and a branch `<agent>/NNN-<part>` from
   the base in the brief.
3. For a fault that the host can reproduce, the worker writes the failing test
   before the fix. Logs are new files, `iteration-NNN-<part>-<what>.log`.
   Record text uses placeholders such as `ERR-NEW-1`.
4. Before the report the worker runs the checks of the brief and of the
   table, reads its whole diff, runs `git diff --check`, searches the added
   lines for credentials, private paths and names, and commits everything.
5. The supervisor checks each branch with the list below.
6. The supervisor merges the branches with `git merge --no-ff` into the
   candidate branch, runs the
   [complete verification](VERIFY.md#verification-order) on it, writes the
   records, repeats `tools/check_consistency.py` and opens the pull request.

Another agent checks the work of the supervisor. If nobody else can, the record
says "checked by its author only".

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

Commit the branch, also when it is partial, and name it under "In flight" in
[STATE](STATE.md) or in your report. Write down: goal, what is verified with
which command, what is half done and in which file, the numbers already used,
decisions with reasons, open questions. The next agent repeats the last check
before it adds work.

A run that must outlive the shell session needs its own process and an
output folder that the session does not clean, such as `.pio/` (ERR-096).
