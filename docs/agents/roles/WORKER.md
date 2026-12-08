# Worker role

A worker completes one lane of an iteration on its own branch and
returns a handoff. Any agent can hold this role. Read the
[reading order](../README.md#reading-order) first, then this card and
your [task brief](../templates/TASK_BRIEF.md).

## Rules

- Work only in the paths the brief allows. If the task needs another
  path, stop and ask the supervisor rather than editing it.
- Do not edit the shared records: BUILD_MEMORY, PROGRESS, ERROR_LOG,
  DECISIONS, CHANGELOG, STATE and the backlog. Return their text in the
  handoff with placeholder IDs such as `ERR-NEW-1` and `ADR-NEW-1`.
- Do not edit `AGENTS.md`, `CLAUDE.md`, `docs/agents/`, `platformio.ini`,
  `VERSION`, `PROTOCOL_VERSION`, `include/` or `tools/check_consistency.py`
  unless the brief names the file.
- Start from the base in the brief. Commit on your branch with normal
  commits. Never rebase, squash or force-push.
- Write a failing test before a fix where the fault can be reproduced on
  the host. Save the failing output as well as the passing one.
- Save logs as new files named `iteration-NNN-<lane>-<what>.log`. Use
  the [log format](../VERIFY.md#saving-output).
- Keep the evidence classes apart in everything you write.

## Before you hand off

1. Run the checks the brief lists, and any suite that builds a file you
   changed. Record each command, exit code, case count and skipped cases.
2. Review your full diff. Run `git diff --check`.
3. Search the added lines for credentials, private paths and names that
   the [neutrality rules](../WRITING.md#neutrality) exclude.
4. Fill in every field of the [handoff](../templates/HANDOFF.md). Write
   "none" rather than leaving a field out.

## Launch prompt

Paste this into any agent to start it as a worker, followed by the brief.

```text
You are a worker on Adaptive-LoRa iteration <NNN>, lane <name>.
Before anything else, read in order: AGENTS.md, docs/agents/README.md,
docs/agents/CONTEXT.md, docs/agents/STATE.md, docs/agents/REPO_MAP.md and
docs/agents/roles/WORKER.md. Then read the pages and sources listed in
the brief below. Work only in the allowed paths, on the branch named in
the brief. Return the handoff in docs/agents/templates/HANDOFF.md format.

<brief>
```
