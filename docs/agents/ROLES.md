# Roles

A role belongs to the session, not to a product.

| Role | Does | Does not |
|---|---|---|
| Owner | Sets the scope, handles the boards, holds credentials, chooses RF profile and site, reviews changes of the rules | |
| Supervisor | Plans, writes briefs, assigns numbers, checks each result, integrates, writes the records, opens the pull request | Accept a result on the word of its author |
| Worker | Does one part on its own branch, runs its checks, objects to a wrong brief, reports | Edit files outside the brief |
| Single agent | Both in turns: states the brief and the strongest objection, does the work, then tries to break it | Call its own check independent |

Physical steps belong to the owner unless the owner asks an agent to run
them on an identified board. The agent prepares the commands, the expected
serial lines and the run record, and analyzes the logs.

Ask the owner only for RF band, power and site, purchases, credentials for
real boards, and publication. Name the options and what each changes.

## Work with several agents

Split only parts that touch different files and can be checked alone. Keep
together: a wire change and both state machines, a pinned constant and the
pages that quote it, an English procedure and its Chinese companion.

Only the supervisor edits `AGENTS.md`, `CLAUDE.md`, `docs/agents/`,
`platformio.ini`, `partitions.csv`, `VERSION`, `include/`,
`tools/check_consistency.py` and the records, unless a brief names the file.

| Part | Checks of the worker |
|---|---|
| `src/common/protocol/` | `test_rotation`, `test_scheduler`, `test_secure_link`, firmware build |
| `src/app/multiclient_link.*`, `payload_port.h` | `test_secure_link`, `test_delivery`, `test_runtime` |
| SF policy and its models | `test_adr_policy`, `test_secure_link` with and without the SF options, model tests |
| Security, provisioning, `partitions.csv` | `test_secure_link`, provisioning tests, firmware build |
| Radio, runtime, NVS adapters | All native suites, firmware build |
| `test/support/` | Every native suite that includes the changed file |
| Host tools | Their Python tests |
| Documents | `tools/check_consistency.py` |

1. The supervisor takes the iteration number from [STATE](STATE.md) and
   writes one brief per worker.
2. Each worker uses its own worktree and a branch `<agent>/NNN-<part>` from
   the base in the brief. No rebase, squash or force push.
3. The worker writes a failing test before a fix where the host can show the
   fault. Logs are new files, `iteration-NNN-<part>-<what>.log`. Record text
   uses placeholders such as `ERR-NEW-1`.
4. Before the report the worker runs the checks of the brief and of the
   table, reads its whole diff, runs `git diff --check`, searches the added
   lines for credentials, private paths and names, and commits everything.
5. The supervisor checks each branch with the list below and accepts it,
   returns it or rejects it with the reason. The verdict stays in the pull
   request or the build memory.
6. The supervisor merges with `git merge --no-ff`, runs the full
   [verification](VERIFY.md#verification-matrix), writes the records and
   opens the pull request.

Work of the supervisor is checked by another agent. If the two swap roles
in the middle of an iteration, the new supervisor first checks every branch
that is not accepted yet. If nobody else can check, the record says
"checked by its author only".

### Brief

```text
Task:       one sentence with the observable result
Base:       <branch> at <sha>; your branch: <agent>/NNN-<part>
Read:       the reading order, <pages, sources, ADR and ERR numbers>
May edit:   <paths>
Must not:   <anything specific>
Done when:  <behavior>, <tests that pass>, <numbers to reproduce>
Report:     the form below, with your objections to this brief
```

### Report

```text
Branch, head, base:
Status:         done | partial | blocked (reason)
Read:           the pages of the reading order and of the brief, at <sha>
Objections:     what was wrong or unclear in the brief
Changed files:  path and purpose
Commands:       command, exit code, passed, skipped
Failing first:  the test that failed before the fix, or why there is none
Compatibility:  wire, PHY, NVS, serial output, default build
Record text:    build memory, ERR-NEW-n, ADR-NEW-n, changelog
Not done, not measured, risks, uncommitted files:
```

### Check by the supervisor

1. Only the allowed paths changed. `src/main.cpp` stays thin.
2. The report names the reading order. If not, the worker reads it and
   checks its change again.
3. Wire, PHY, NVS layout, serial output and default build are unchanged
   unless the brief allows it.
4. Deadlines are wrap-safe, lengths and return codes checked, no allocation
   in a hot path, no work in an ISR, no unbounded loop.
5. Tests run the production classes. A fix has a test that failed before.
6. The commands give the reported results when you run them. Numbers in the
   text match the logs.
7. No credentials, private paths, device numbers or names.

## Hand over

Commit and push the branch, also when it is partial. Add it to "In flight"
in [STATE](STATE.md). Write in the pull request: goal, what is verified with
which command, what is half done and in which file, the numbers already
used, decisions with reasons, open questions and the commands to continue.
The next agent reads the reading order, this note and the diff, and repeats
the last check before it adds work.

## Notes for tools

- Codex reads `AGENTS.md` at the start. Claude Code reads `CLAUDE.md`, which
  imports it.
- Rules belong in tracked files, not in the private memory of a tool.
- Builds write to the PlatformIO folder of the user. A sandbox without that
  access fails to lock `platforms.lock` (ERR-069).
- A run that must outlive the shell session needs its own process and an
  output folder that the session does not clean, such as `.pio/` (ERR-096).
