# Roles

Step 5 of the [reading order](README.md#reading-order). A role belongs to
the session, not to a product. Any agent can take any role.

| Role | Does | Does not |
|---|---|---|
| Owner | Sets the scope, handles the boards, holds credentials, chooses RF profile and site, reviews changes of the rules | |
| Supervisor | Plans, writes briefs, assigns numbers, checks each result, integrates, writes the records, opens the pull request | Accept a result on the word of its author |
| Worker | Does one part on its own branch, runs its checks, objects to a wrong brief, returns a report | Edit shared records, rule files or other parts |
| Single agent | Both, in turns: states the brief, the strongest objection, the result, and then tries to break it | Call its own check an independent review |

Physical steps belong to the owner. An agent prepares the commands, the
expected serial lines and the run record, and analyzes the logs.

## When to split

Split only when the parts touch different files and each can be checked
alone. Small fixes and most documentation go faster with one agent. Keep
these together:

- A wire change and both state machines that use it.
- A constant pinned by `tools/check_consistency.py` and the pages that quote it.
- An English procedure and its Chinese companion.

| Part | Files | Checks |
|---|---|---|
| Protocol and group selection | `src/common/protocol/`, `include/project_config.h` | `test_rotation`, `test_scheduler`, `test_secure_link`, firmware build |
| Link state machines | `src/app/multiclient_link.*`, `payload_port.h` | `test_secure_link`, `test_delivery`, `test_runtime` |
| SF policy and models | `src/app/adr_policy.*`, `tools/adr_*`, `tools/secure_rotation_model.*` | `test_adr_policy`, `test_secure_link` with and without the SF options, model tests |
| Security and provisioning | `src/app/secure_link.*`, `src/common/protocol/secure_*`, `tools/secure_provision.py`, `tools/install_secure_nvs.py`, `partitions.csv` | `test_secure_link`, provisioning tests, firmware build |
| Radio and runtime | `src/common/radio/`, `src/app/firmware_runtime.*`, `esp32_firmware.h` | All native tests, firmware build |
| Display and console | `src/common/diagnostics/`, `src/app/provisioning_console.*` | `test_display`, `test_provisioning_console`, `test_runtime` |
| Host tools | Other `tools/*.py` | Their Python tests |
| Documents | `README*`, `docs/` | Consistency checker, link check |

Only the supervisor edits `AGENTS.md`, `CLAUDE.md`, `docs/agents/`,
`platformio.ini`, `partitions.csv`, `VERSION`, `include/`,
`tools/check_consistency.py` and the shared records (build memory, error
log, decisions, changelog, progress, STATE, backlog).

## Work with several agents

1. The supervisor takes the iteration number from [STATE](STATE.md) and
   writes one brief for each worker.
2. Each worker uses its own worktree and a branch `<agent>/NNN-<part>`
   from the base in the brief. No rebase, squash or force push.
3. The worker saves logs as `iteration-NNN-<part>-<what>.log` and returns
   record text with placeholder numbers such as `ERR-NEW-1`.
4. The supervisor reads the whole diff, reruns the checks and accepts or
   returns the work. Work of the supervisor is checked by another agent
   when one is available. Otherwise the record says "checked by its author
   only".
5. The supervisor merges with `git merge --no-ff`, runs the full
   [verification](VERIFY.md#verification-matrix), writes the records once
   and opens the pull request.

### Brief

```text
Task:       one sentence with the observable result
Base:       <branch> at <sha>; your branch: <agent>/NNN-<part>
Read:       AGENTS.md, the reading order, <pages, sources, ADR and ERR numbers>
May edit:   <paths>
Must not:   shared records, rule files, <anything specific>
Done when:  <behavior>, <tests that pass>, <numbers to reproduce>
Report:     the form below, with your objections to this brief
```

### Report of the worker

```text
Branch, head, base:
Status:         done | partial | blocked (reason)
Objections:     what was wrong or unclear in the brief
Changed files:  path and purpose, one for each line
Commands:       command, exit code, passed and skipped
Failing first:  the test that failed before the fix, or why there is none
Compatibility:  wire, PHY, NVS, serial output, default build: unchanged, or what changed
Record text:    build memory, ERR-NEW-n, ADR-NEW-n (English and Chinese), changelog
Not done, not measured, risks:
```

### Check by the supervisor

1. Only the allowed paths changed, and `src/main.cpp` stays thin.
2. Wire, PHY, NVS layout, serial output and default build are unchanged
   unless the brief allows it.
3. The code: wrap-safe deadlines, checked lengths and return codes, no
   allocation in hot paths, no work in an ISR, no unbounded loop.
4. Tests run the production classes. A fix has a test that failed before.
5. The commands give the reported results when you run them.
6. Numbers in the text match the logs. [Writing rules](WRITING.md)
7. No credentials, private paths, device numbers or names.

## Hand over

Push the branch, also when it is partial, add it to "In flight" in
[STATE](STATE.md) and write in the pull request: goal, what is verified
with which command, what is half done, the decisions with their reasons,
open questions and the commands to continue. The next agent reads the
reading order, this note and the diff, and repeats the last check.

## Ask the owner

Ask only for what the owner decides: RF band, power and site, purchases,
credentials for real boards, and publication. Name the options and what
each changes.

## Notes for tools

- Codex reads `AGENTS.md` at the start. Claude Code reads `CLAUDE.md`,
  which imports it. Both still need the reading order.
- Rules belong in tracked files, not in the private memory of a tool. If
  they disagree, the tracked file is right.
- Builds need write access to the PlatformIO folder of the user. A
  sandbox without it fails to lock `platforms.lock` (ERR-069).
- Run long builds and models in the background.
- Files use LF. On Windows a Python script that writes a file passes
  `newline="\n"`.
