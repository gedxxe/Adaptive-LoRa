# Agent guide

Working instructions for every AI agent and the people who direct them.
They expand on [AGENTS.md](../../AGENTS.md) and point to the canonical
documents.

## Reading order

Read these pages in this order before you plan or edit. Do not start from
a source file.

| Step | Read | You should then know |
|---:|---|---|
| 1 | [AGENTS.md](../../AGENTS.md), then this page | The rules for every task |
| 2 | [CONTEXT.md](CONTEXT.md) | What the system does in one frame, the two modes, the terms and the evidence classes |
| 3 | [STATE.md](STATE.md) | Release, last and next record numbers, work in flight, next steps |
| 4 | [REPO_MAP.md](REPO_MAP.md) | Which files and tests own the part you will touch |
| 5 | [ROLES.md](ROLES.md) | What you own as supervisor, worker or single agent, and how you report |
| 6 | The pages for your task below | The rules of that part |
| 7 | The source and tests you will change | The exact behavior before the change |

For a question about the reason behind a rule, search the index of the
[decisions](../en/DECISIONS.md), [error log](../en/ERROR_LOG.md) and
[build memory](../en/BUILD_MEMORY.md) for the ADR or ERR number. Do not
read these records from start to end.

## Where a fact comes from

When two pages disagree, the higher row is right. Correct the other page.

| Fact | Source |
|---|---|
| Behavior, constants, limits | `src/`, `include/`, `platformio.ini`, `partitions.csv` |
| Protocol and formulas | [Protocol page](../en/SCHEDULED_LINK.md) |
| Results of the two modes | [Results](../research/RESULTS.md), [mode comparison](../research/SCHEDULER_COMPARISON.md) |
| Research questions and contribution | [Research page](../research/README.md) |
| Status of verification and hardware | [Progress](../en/PROGRESS.md) |
| Open work | [Backlog](BACKLOG.md) |

Text at an old commit, in a tag or behind a permanent link describes that
commit. It is not the current state.

## Read by task

| Task | Read first | Also check |
|---|---|---|
| Firmware or protocol | [Firmware rules](FIRMWARE.md), [protocol](../en/SCHEDULED_LINK.md) | The ADR and ERR numbers named in the code |
| Group selection | [Mode comparison](../research/SCHEDULER_COMPARISON.md), `src/common/protocol/freshness_scheduler.*`, `test/test_scheduler/`, `test/test_rotation/` | `tools/freshness_model.*`, Algorithm 1 in both READMEs, [LaTeX source](../research/figures/adaptive-algorithm.tex) |
| SF policy | [Adaptation and recovery](../en/SCHEDULED_LINK.md#adaptation-and-recovery), `src/app/adr_policy.*`, `test/test_adr_policy/` | [Build options](../en/BUILD_OPTIONS.md), `tools/adr_sim.py` |
| Security and provisioning | [Wire v7](../en/SCHEDULED_LINK.md#secure-wire-v7), [threat model](../en/THREAT_MODEL.md), `src/app/secure_link.*` | [Provisioning](../en/BENCH_RUNBOOK.md#provision-a-new-network), `tools/secure_provision.py`, `tools/install_secure_nvs.py` |
| Integration into an application | [Payload interface](../en/SCHEDULED_LINK.md#integration), [handover prompt](INTEGRATION_PROMPT.md) | `src/app/esp32_firmware.h`, `test/test_runtime/`, `test/test_delivery/` |
| Bench or field work | [Field trial](../en/FIELD_TRIAL.md), [setup guide](../en/BENCH_RUNBOOK.md) | [Run record](../../logs/test/RUN_RECORD_TEMPLATE.md), `tools/capture_bench.py`, `tools/capture_join.py` |
| Paper text or experiments | [Research page](../research/README.md), [experiments](../research/EXPERIMENTS.md), [claims](../research/CLAIMS.md) | [Claims and evidence](WRITING.md#claims-and-evidence), [references](../references/README.md) |
| Documentation | [Writing](WRITING.md), the page and its Chinese companion | `tools/check_consistency.py` |
| Release | [Verification](VERIFY.md), [CI](../en/CI.md), [readiness](../en/ASSURANCE.md#readiness) | `VERSION`, `include/project_config.h`, both READMEs, [STATE](STATE.md) |

## Pages in this folder

| Page | Contents |
|---|---|
| [CONTEXT.md](CONTEXT.md) | One frame, the two modes, terms, evidence, scope |
| [STATE.md](STATE.md) | Release, record numbers, work in flight, next steps, open risks |
| [REPO_MAP.md](REPO_MAP.md) | Directories, test environments, host tools |
| [ROLES.md](ROLES.md) | Supervisor, worker, single agent, brief and report forms |
| [FIRMWARE.md](FIRMWARE.md) | Board, module ownership, wire and timing rules |
| [VERIFY.md](VERIFY.md) | Commands, logs, records, final report |
| [WRITING.md](WRITING.md) | Style, evidence labels, neutrality, two languages |
| [BACKLOG.md](BACKLOG.md) | Milestones and open work |
| [INTEGRATION_PROMPT.md](INTEGRATION_PROMPT.md) | Prompt for an agent that connects another system |

`python tools/check_consistency.py` fails if a page is missing from this
table, if the reading order breaks, or if [STATE](STATE.md) disagrees with
`VERSION`, `platformio.ini` or the last record numbers.
