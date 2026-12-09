# Working with several agents

How an iteration is split between agents, and how roles and agents can be
swapped without losing context. The rules are the same whichever tool
holds which role: Codex can supervise Claude workers, Claude can
supervise Codex workers, and either can work alone. One agent working
alone uses the [solo card](roles/SOLO.md) and can skip the lane sections.

## Roles

| Role | Does | Does not |
|---|---|---|
| Owner | Sets scope, runs the bench (power, flash, provision, transmit), holds credentials, chooses the RF profile and site, reviews contract changes | — |
| [Supervisor](roles/SUPERVISOR.md) | Plans the iteration, assigns numbers and lanes, writes the briefs, audits and integrates, writes the shared records, opens the PR | Accept a lane on the word of the worker that did it |
| [Worker](roles/WORKER.md) | Completes one lane on its own branch, runs that lane's checks, returns a handoff | Edit shared records, contract files or other lanes |
| [Solo](roles/SOLO.md) | Both of the above, with a self-audit | — |

Physical steps belong to the owner unless the owner asks an agent to run
them on a connected, identified board. Agents prepare commands, expected
serial tokens and the run record, then analyze the logs the owner
supplies.

## Sequence of an iteration

1. **Onboard.** Every agent reads the [reading order](README.md#reading-order)
   at the base commit. The supervisor also reads the backlog.
2. **Plan.** The supervisor takes the iteration number from
   [STATE](STATE.md), splits the work into lanes and writes one
   [brief](templates/TASK_BRIEF.md) per worker.
3. **Dispatch.** Each worker starts in its own worktree or clone with the
   worker launch prompt from its [role card](roles/WORKER.md#launch-prompt)
   followed by its brief.
4. **Work.** Workers commit on their branches and return a
   [handoff](templates/HANDOFF.md).
5. **Audit.** The supervisor reruns the checks and writes an
   [audit report](templates/AUDIT_REPORT.md) per branch. Rejected or
   partial work goes back with a new brief.
6. **Integrate.** The supervisor merges accepted branches, runs the full
   [verification matrix](VERIFY.md#verification-matrix), writes the
   records, updates STATE and the backlog, and opens the pull request.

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
| Protocol and scheduler | `src/common/protocol/`, `include/project_config.h` | `test_rotation`, `test_secure_link`, the firmware build |
| Link state machines | `src/app/multiclient_link.*`, `payload_port.h` | `test_secure_link`, `test_runtime` |
| SF policy and models | `src/app/adr_policy.*`, `tools/adr_*`, `tools/secure_rotation_model.*` | `test_adr_policy`, `test_secure_link` with and without the SF options, ADR simulator and shadow tests |
| Secure link and provisioning | `src/app/secure_link.*`, `src/common/protocol/secure_*`, `tools/secure_provision.py`, `tools/install_secure_nvs.py`, `partitions.csv` | `test_secure_link`, provisioning tests, the firmware and application-only builds |
| Radio and runtime | `src/common/radio/`, `src/app/firmware_runtime.*`, `esp32_firmware.h`, NVS adapters | `pio test -e native`, the firmware build |
| Display and console | `src/common/diagnostics/`, `src/app/provisioning_console.*` | `test_display`, `test_provisioning_console`, `test_runtime` |
| Test harness | `test/support/` | Every native suite that includes the changed file |
| Host tools | Other `tools/*.py` | The matching Python suites |
| English guides | `README.md`, `docs/en/BENCH_RUNBOOK.md`, `docs/en/SCHEDULED_LINK.md` | Consistency checker |
| Chinese guides | `README.zh-CN.md`, `docs/zh-CN/` | Consistency checker |
| Research pages | `docs/research/`, `docs/references/` | Link check, figure register |

Only the supervisor edits these, because every lane depends on them:
`AGENTS.md`, `CLAUDE.md`, `docs/agents/`, `platformio.ini`, `partitions.csv`,
`VERSION`, `include/project_config.h`, `include/radio_config.h`,
`include/board_profile.h`, `tools/check_consistency.py` and the shared
records below.

## Shared records

`BUILD_MEMORY`, both `PROGRESS` pages, `ERROR_LOG`, both `DECISIONS`
pages, `CHANGELOG`, [STATE](STATE.md) and the [backlog](BACKLOG.md) are
append-mostly files with sequential numbers. Parallel edits collide and
can reuse a number.

- The supervisor picks the iteration number before dispatch and gives it
  to every worker.
- Workers save logs as new files named
  `iteration-NNN-<lane>-<what>.log`. New files do not conflict.
- Workers return record text in the handoff with placeholder IDs such as
  `ERR-NEW-1` and `ADR-NEW-1`. The supervisor assigns the real numbers in
  merge order, writes one build memory entry for the iteration and
  refreshes `PROGRESS` once.
- After the iteration, the supervisor updates STATE and the backlog so
  the next session starts from the current state.

## Branches

- Start from fetched `origin/main`, or from the iteration's integration
  branch when the supervisor names one.
- Name worker branches `<agent>/NNN-<lane>`, for example
  `codex/049-secure` or `claude/049-docs-zh`. Name the integration branch
  `<agent>/NNN-<topic>` after the supervising agent.
- Merge worker branches into the integration branch with normal merge
  commits. Never rebase, squash or force-push.
- The supervisor runs the full verification matrix on the integrated
  branch before opening the PR.
- Leave a PR that changes `AGENTS.md` or this folder open for the owner's
  review unless the owner asks for it to be merged.

## Swapping roles and agents

The handbook, the role cards and the templates carry the context, so any
agent can take any role at an iteration boundary or in the middle of one.

- **At an iteration boundary.** The outgoing supervisor has already
  updated STATE and the backlog. The new supervisor, of any tool, starts
  with the reading order and the supervisor launch prompt. Nothing else
  is needed.
- **In the middle of an iteration.** The outgoing agent pushes its branch,
  adds it to "In flight" in STATE and writes a
  [session handover](templates/SESSION_HANDOVER.md). The incoming agent
  reads the reading order, the handover and the branch diff, reruns the
  last verification, and records the takeover.
- **Swapping supervisor and worker.** For example, Codex supervised and
  Claude worked in iteration N, and the owner wants the reverse. Finish or
  hand over the open lanes first. The new supervisor audits any branch
  that the old supervisor had not yet accepted. Never merge a lane that
  no one other than its author has audited when two agents are available.
- **Two agents auditing each other.** When a supervisor also did lane
  work, the worker of the other tool may audit that lane with the same
  [audit report](templates/AUDIT_REPORT.md) before integration.

## Asking the owner

Ask only for decisions that belong to the owner: the RF band and power
for a site, a field route, hardware purchases, credential generation for
real boards, and what may be published. Give the concrete options and
what each changes. Do not guess and do not wait silently.
