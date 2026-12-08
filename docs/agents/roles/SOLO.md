# Solo role

Most sessions have one agent. It is both supervisor and worker: it plans,
changes the code, audits its own diff, verifies and writes the records.
Read the [reading order](../README.md#reading-order) first, then this
card.

## How to work alone

- Use one branch from fetched `origin/main`, named for the task:
  `claude/<topic>`, `codex/<topic>` or the name the owner gives.
- Take the next numbers from [STATE](../STATE.md) and write the shared
  records yourself.
- Before reporting, run the [supervisor audit checklist](SUPERVISOR.md#audit-checklist)
  on your own diff. Note in the build memory that the iteration had one
  agent.
- Run the full [verification matrix](../VERIFY.md#verification-matrix)
  for a code change. A documentation-only change needs at least the
  consistency checker and its tests. Say which parts ran.
- End with STATE, the backlog and the [final report](../VERIFY.md#final-report).

## Handing over to another agent

If the session stops before the work merges, or the owner moves the work
to another agent:

1. Commit and push the branch, even when the work is partial. Mark it
   partial in the commit message.
2. Add a row to the "In flight" table in [STATE](../STATE.md) on that
   branch.
3. Write a [session handover](../templates/SESSION_HANDOVER.md) in the
   pull request description or as a comment.

The next agent reads the reading order, then the handover, then the
branch diff, and continues in whichever role the owner assigns.

## Launch prompt

```text
You are the only agent on Adaptive-LoRa for this task.
Before anything else, read in order: AGENTS.md, docs/agents/README.md,
docs/agents/CONTEXT.md, docs/agents/STATE.md, docs/agents/REPO_MAP.md and
docs/agents/roles/SOLO.md. Then read the pages that docs/agents/README.md
lists for this task.
Task: <one paragraph from the owner>.
```
