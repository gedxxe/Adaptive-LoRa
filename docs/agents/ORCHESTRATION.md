# Working with several agents

Use this page when a task is split between agents, for example Orca
workers running Codex or Claude in separate worktrees. One agent working
alone can skip it.

## Roles

| Role | Does | Does not |
|---|---|---|
| Owner | Sets scope, runs the bench (power, flash, provision, transmit), holds credentials, chooses the RF profile and site, reviews contract changes | — |
| Lead agent | Plans the iteration, assigns numbers and lanes, writes the shared records, integrates and verifies, opens the PR | Hand a lane's acceptance to the worker that did the work |
| Worker agent | Completes one lane on its own branch, runs that lane's checks, returns a handoff | Edit shared records or files outside its lane |

Physical steps belong to the owner unless the owner asks an agent to run
them on a connected, identified board. Agents prepare commands,
expected serial tokens and the run record, then analyze the logs the
owner supplies.

## When to split

Split only when the parts touch different files and each part can be
verified alone. Keep in one lane:

- A wire change and both role state machines that use it.
- An English procedure change and its Chinese companion, unless the
  Chinese lane starts from the final English text.
- A constant pinned by `tools/check_consistency.py` and the documents
  that quote it.

Small fixes and most documentation changes go faster with one agent.

## Lanes

| Lane | Files | Checks |
|---|---|---|
| Protocol and scheduler | `src/common/protocol/`, `include/research_roster.h` | `native_multiclient`, `native_adaptive`, `native_rotating`, `native_secure`, all ESP32 builds |
| Link state machines | `src/app/multiclient_link.*`, `scheduled_link.*`, `payload_port.h` | Native suites for the affected profiles |
| SF policy and models | `src/app/adr_policy.*`, `tools/adr_*`, `tools/secure_rotation_model.*` | `native_adaptive`, ADR simulator and shadow tests |
| Secure profile | `src/app/secure_link.*`, `src/common/protocol/secure_*`, `tools/secure_provision.py`, `tools/install_secure_nvs.py` | `native_secure`, provisioning tests, secure and application-only builds |
| Radio and runtime | `src/common/radio/`, `src/app/firmware_runtime.*`, `esp32_firmware.h`, NVS adapters | `native`, all ESP32 builds |
| Display and console | `src/common/diagnostics/`, `src/app/provisioning_console.*` | `native` |
| Host tools | Other `tools/*.py` | The matching Python suites |
| English guides | `README.md`, `docs/en/BENCH_RUNBOOK.md`, `docs/en/SCHEDULED_LINK.md` | Consistency checker |
| Chinese guides | `README.zh-CN.md`, `docs/zh-CN/` | Consistency checker |
| Research pages | `docs/research/`, `docs/references/` | Link check, figure register |

The lead agent alone edits these, because every lane depends on them:
`AGENTS.md`, `CLAUDE.md`, `docs/agents/`, `platformio.ini`, `VERSION`,
`PROTOCOL_VERSION`, `include/project_config.h`, `include/radio_config.h`,
`include/board_pins.h`, `tools/check_consistency.py` and the shared
records below.

## Shared records

`BUILD_MEMORY`, both `PROGRESS` pages, `ERROR_LOG`, both `DECISIONS`
pages and `CHANGELOG` are append-mostly files with sequential numbers.
Parallel edits collide and can reuse a number.

- The lead agent picks the iteration number before dispatch and gives
  it to every worker.
- Workers save logs as new files named
  `iteration-NNN-<lane>-<what>.log`. New files do not conflict.
- Workers return record text in the handoff with placeholder IDs such as
  `ERR-NEW-1` and `ADR-NEW-1`. The lead agent assigns the real numbers in
  merge order, writes one build memory entry for the iteration and
  refreshes `PROGRESS` once.
- After the iteration, the lead agent updates the [backlog](BACKLOG.md)
  so the next session starts from the current state.

## Branches

- Start from fetched `origin/main`, or from the iteration's integration
  branch when the lead agent names one.
- Name worker branches `<agent>/NNN-<lane>`, for example
  `codex/045-secure` or `claude/045-docs-zh`.
- Merge worker branches into the integration branch with normal merge
  commits. Never rebase, squash or force-push.
- The lead agent runs the full [verification matrix](VERIFY.md#verification-matrix)
  on the integrated branch before opening the PR.
- Leave a PR that changes `AGENTS.md` or this folder open for the
  owner's review.

## Task brief

The lead agent sends each worker a brief with these fields:

```text
Task:        one sentence
Iteration:   NNN, lane <name>
Base:        <branch> at <sha>
Branch:      <agent>/NNN-<lane>
Read:        AGENTS.md, docs/agents/<page>, the sources and tests involved
May edit:    <paths>
Must not:    shared records, other lanes, <anything specific>
Done when:   observable result, tests that must pass, numbers to reproduce
Evidence:    commands to run, log names to save
Report:      handoff format in docs/agents/ORCHESTRATION.md
```

## Handoff

Workers reply in this format. Write "none" rather than leaving a field
out.

```text
Lane / branch / head:   <lane> / <branch> / <sha>
Status:                 done | partial | blocked (reason)
Changed files:          path — responsibility, one per line
Commands:               command -> exit code, passed/total, skipped
Logs:                   paths
Compatibility:          wire, PHY, NVS, serial tokens, default build: unchanged or what changed
Draft records:          build memory bullets; ERR-NEW-n; ADR-NEW-n in English and Chinese
Not done / not measured:
Risks and questions:
```

## Asking the owner

Ask only for decisions that belong to the owner: the RF band and power
for a site, a field route, hardware purchases, credential generation for
real boards, and what may be published. Give the concrete options and
what each changes. Do not guess and do not wait silently.
