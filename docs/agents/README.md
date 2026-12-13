# Agent guide

Working instructions for every AI agent and the people who direct them.
They expand on [AGENTS.md](../../AGENTS.md), apply equally to Codex,
Claude and any other tool, and point to the canonical documents. They are
not publication content and do not replace the setup guide, protocol
reference or results.

## Reading order

Read these pages one at a time, in this order, before you plan or edit
anything. Do not start from a source file or a single document. Each
step assumes the ones before it, and the checkpoint says what you should
be able to state afterwards.

| Step | Read | Checkpoint |
|---:|---|---|
| 1 | [AGENTS.md](../../AGENTS.md), then this page | The rules that apply to every task, and where the detail lives |
| 2 | [CONTEXT.md](CONTEXT.md) | What the system does in one superframe, the firmware profile, the glossary and the evidence classes |
| 3 | [STATE.md](STATE.md) | The current release, the last iteration, the next ERR and ADR numbers and the work in flight |
| 4 | [REPO_MAP.md](REPO_MAP.md) | Which files and tests own the part you will touch, and where each fact is sourced |
| 5 | Your role card: [solo](roles/SOLO.md), [supervisor](roles/SUPERVISOR.md) or [worker](roles/WORKER.md) | What you own, what you must not edit and how you report |
| 6 | The pages for your task in the table below | The rules and references for that boundary |
| 7 | The latest entries of the [build memory](../en/BUILD_MEMORY.md), [error log](../en/ERROR_LOG.md) and [decisions](../en/DECISIONS.md), then a search for the modules, ERR and ADR numbers you touch | Why the code is the way it is |
| 8 | The source and tests of the boundary you will change | The exact behavior before you change it |

[VERIFY.md](VERIFY.md) closes every coding or build task. Record in your
handoff or build memory entry which steps you read and at which commit.

## Roles

A role belongs to a session, not to a product. Codex can supervise Claude
workers, Claude can supervise Codex workers, or one agent can work alone.
The role cards and templates are identical for every tool.

| Role | Card | When |
|---|---|---|
| Solo | [roles/SOLO.md](roles/SOLO.md) | One agent plans, changes, audits and records. The usual case. |
| Supervisor | [roles/SUPERVISOR.md](roles/SUPERVISOR.md) | Several agents share an iteration. Plans lanes, briefs, audits, integrates. |
| Worker | [roles/WORKER.md](roles/WORKER.md) | One lane on its own branch, ending in a handoff |

[Orchestration](ORCHESTRATION.md) explains lanes, shared records and how
to swap roles or agents in the middle of the work. Tool notes:
[Codex](adapters/CODEX.md) · [Claude Code](adapters/CLAUDE_CODE.md)

## Read by task

| Task | Read first | Also check |
|---|---|---|
| Firmware or protocol change | [Firmware rules](FIRMWARE.md), [protocol](../en/SCHEDULED_LINK.md), the affected `src/` and `test/` files | Related ADRs in [decisions](../en/DECISIONS.md) and ERR entries in the [error log](../en/ERROR_LOG.md) |
| SF policy | [Adaptation and recovery](../en/SCHEDULED_LINK.md#adaptation-and-recovery), `src/app/adr_policy.*`, `test/test_adr_policy/`, [build options](../en/BUILD_OPTIONS.md) | README algorithms, [LaTeX source](../research/figures/adaptive-algorithm.tex), `tools/adr_sim.py` |
| Rotation or many Clients | [Rotating schedule](../en/SCHEDULED_LINK.md#rotating-schedule), [scaling to 128 Clients](BACKLOG.md#scaling-to-128-clients), `test/test_rotation/` | `test/support/soak_network.h`, `tools/secure_rotation_model.py` |
| Security and provisioning | [Wire v7](../en/SCHEDULED_LINK.md#secure-wire-v7), `src/app/secure_link.*`, `test/test_secure_link/` | [Provisioning](../en/BENCH_RUNBOOK.md#provision-a-new-network), `tools/secure_provision.py`, `tools/install_secure_nvs.py` |
| Application integration | [Payload contract](../en/SCHEDULED_LINK.md#integration), [handover prompt](INTEGRATION_PROMPT.md) | `src/app/esp32_firmware.h`, `src/app/firmware_runtime.*`, `test/test_runtime/`, `test/test_delivery/` |
| Documentation | [Writing](WRITING.md), the page and its Chinese companion | `tools/check_consistency.py` |
| Bench or field support | [Setup guide](../en/BENCH_RUNBOOK.md), [run record](../../logs/test/RUN_RECORD_TEMPLATE.md) | `tools/capture_bench.py`, `tools/capture_join.py`, [results](../en/PROGRESS.md) |
| Research analysis or paper text | [Results](../en/PROGRESS.md), [assurance](../en/ASSURANCE.md), [research map](../research/ALGORITHM_TRACEABILITY.md), [references](../references/README.md) | [Claims and evidence](WRITING.md#claims-and-evidence), the model tools and their logs |
| Release | [Verification](VERIFY.md), [changelog](../../CHANGELOG.md), [readiness](../en/ASSURANCE.md#readiness) | `VERSION`, `include/project_config.h`, both READMEs, [STATE](STATE.md) |
| Agent guide itself | This page, [orchestration](ORCHESTRATION.md), [decisions](../en/DECISIONS.md) ADR-051 and ADR-055 | The checker's agent-guide checks |

Check the [backlog](BACKLOG.md) for related open items before you plan.

## Pages in this folder

| Page | Contents |
|---|---|
| [CONTEXT.md](CONTEXT.md) | Project briefing: one superframe, profiles, glossary, evidence state, scope |
| [STATE.md](STATE.md) | Handover ledger: release, last and next numbers, work in flight, next steps |
| [REPO_MAP.md](REPO_MAP.md) | Directory map, test environments, host tools, sources of truth |
| [FIRMWARE.md](FIRMWARE.md) | Build profiles, board and PHY, roles, module ownership, wire and timing rules |
| [VERIFY.md](VERIFY.md) | Prerequisites, command matrix, logs, record templates, final report |
| [WRITING.md](WRITING.md) | Voice, words to avoid, evidence labels, neutrality, bilingual rules |
| [ORCHESTRATION.md](ORCHESTRATION.md) | Lanes, shared records, branches, swapping roles and agents |
| [BACKLOG.md](BACKLOG.md) | Milestone state, bench and host work, the 128-Client answer |
| [INTEGRATION_PROMPT.md](INTEGRATION_PROMPT.md) | Prompt for using an AI agent to connect another system to the payload API |
| [roles/](roles/SOLO.md) | [Solo](roles/SOLO.md), [supervisor](roles/SUPERVISOR.md) and [worker](roles/WORKER.md) cards with launch prompts |
| [templates/](templates/TASK_BRIEF.md) | [Task brief](templates/TASK_BRIEF.md), [handoff](templates/HANDOFF.md), [audit report](templates/AUDIT_REPORT.md), [session handover](templates/SESSION_HANDOVER.md) |
| [adapters/](adapters/CODEX.md) | Tool notes for [Codex](adapters/CODEX.md) and [Claude Code](adapters/CLAUDE_CODE.md) |
| [archive/](archive/CODEX_START_PROMPT.md) | The original M0–M2 task prompt, kept as history |

`python tools/check_consistency.py` fails if a page in this folder is
missing from the table above, if a reading-order link breaks, or if
[STATE](STATE.md) disagrees with `VERSION`, `platformio.ini` or the last
record numbers.

Next: [CONTEXT.md](CONTEXT.md).
