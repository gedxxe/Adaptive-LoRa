# Agent guide

Working instructions for AI agents and the people who direct them. They
expand on [AGENTS.md](../../AGENTS.md) and point to the canonical
documents. They are not publication content and do not replace the
setup guide, protocol reference or results.

## Start here

1. Read [AGENTS.md](../../AGENTS.md). It applies to every task.
2. Find your task below and read those pages before editing.
3. Check the [backlog](BACKLOG.md) for related open items.
4. If more than one agent works on the task, read
   [orchestration](ORCHESTRATION.md) first.

## Read by task

| Task | Read first | Also check |
|---|---|---|
| Firmware or protocol change | [Firmware rules](FIRMWARE.md), [protocol](../en/SCHEDULED_LINK.md), the affected `src/` and `test/` files | Related ADRs in [decisions](../en/DECISIONS.md) and ERR entries in the [error log](../en/ERROR_LOG.md) |
| SF policy | [Adaptation and recovery](../en/SCHEDULED_LINK.md#adaptation-and-recovery), `src/app/adr_policy.*`, `test/test_adaptive_link/` | README algorithms, [LaTeX source](../research/figures/adaptive-algorithm.tex), `tools/adr_sim.py` |
| Secure profile | [Wire v7](../en/SCHEDULED_LINK.md#secure-wire-v7), `src/app/secure_link.*`, `test/test_secure_link/` | [Secure setup](../en/BENCH_RUNBOOK.md#test-the-secure-candidate), `tools/secure_provision.py` |
| Documentation | [Writing](WRITING.md), the page and its Chinese companion | `tools/check_consistency.py` |
| Bench or field support | [Setup guide](../en/BENCH_RUNBOOK.md), [run record](../../logs/test/RUN_RECORD_TEMPLATE.md) | `tools/capture_bench.py`, [results](../en/PROGRESS.md) |
| Research analysis or paper text | [Results](../en/PROGRESS.md), [research map](../research/ALGORITHM_TRACEABILITY.md), [references](../references/README.md) | [Claims and evidence](WRITING.md#claims-and-evidence), the model tools and their logs |
| Release | [Verification](VERIFY.md), [changelog](../../CHANGELOG.md) | `VERSION`, `include/project_config.h`, both READMEs |

Every coding or build task ends with [verification and records](VERIFY.md).

## Where each fact lives

Change a fact at its source, then update the copies.

| Fact | Source | Copies |
|---|---|---|
| Firmware version | `VERSION`, `include/project_config.h` | READMEs, PROGRESS, AGENTS.md, setup guides |
| v1 wire version | `PROTOCOL_VERSION` | `include/project_config.h` |
| Wire versions 2–7 | Protocol headers, `platformio.ini` | PROGRESS comparison table, [firmware rules](FIRMWARE.md#build-profiles) |
| PHY settings | `include/radio_config.h` | AGENTS.md, firmware rules, protocol page |
| Radio pins | `include/board_pins.h` | Protocol page, board reference |
| Timing constants | `multiclient_protocol.h`, `secure_wire.h`, `project_config.h` | Protocol page, firmware rules |
| Capacity tables | Native test output (`-v`), `tools/model_multiclient.py` | Protocol pages |
| Build and test results | `logs/`, BUILD_MEMORY | PROGRESS current-state table |
| Decisions | DECISIONS, English and Chinese | — |
| Faults and status | ERROR_LOG | — |
| Operator procedure | Setup guides, English and Chinese | README summaries |
| Open work | [Backlog](BACKLOG.md) | PROGRESS research plan |

`python tools/check_consistency.py` checks part of this: the version and
default build in the current documents, approved constants, the
provisioning and upload commands in both setup guides, capacity rows
against the model, shared equations, figures, relative links and the
build environments named in these pages. It does not check prose.

## Pages in this folder

| Page | Contents |
|---|---|
| [FIRMWARE.md](FIRMWARE.md) | Build profiles, board and PHY, roles, module ownership, wire and timing rules |
| [VERIFY.md](VERIFY.md) | Prerequisites, command matrix, logs, record templates, final report |
| [WRITING.md](WRITING.md) | Voice, words to avoid, evidence labels, neutrality, bilingual rules |
| [ORCHESTRATION.md](ORCHESTRATION.md) | Roles, lanes, shared records, branches, task brief and handoff |
| [BACKLOG.md](BACKLOG.md) | Milestone state, bench and host work, the 128-Client question |
| [INTEGRATION_PROMPT.md](INTEGRATION_PROMPT.md) | Prompt for using an AI agent to connect another system to the payload API |
| [archive/](archive/CODEX_START_PROMPT.md) | The original M0–M2 task prompt, kept as history |
