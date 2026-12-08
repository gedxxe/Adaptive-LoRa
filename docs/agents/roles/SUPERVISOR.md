# Supervisor role

The supervisor plans an iteration, briefs workers, audits their work,
integrates it and owns the shared records. Any agent can hold this role:
Codex, Claude or another tool. The role belongs to the session, not to
the product. Read the [reading order](../README.md#reading-order) first,
then this card and [orchestration](../ORCHESTRATION.md).

## Responsibilities

- Hold the iteration number and assign ERR and ADR numbers from
  [STATE](../STATE.md). Workers use placeholders.
- Split the work into [lanes](../ORCHESTRATION.md#lanes) that touch
  different files and can be verified alone. Keep everything else in one
  lane.
- Write each worker a [task brief](../templates/TASK_BRIEF.md).
- Audit every returned branch before merging it. A worker never accepts
  its own lane.
- Integrate on one branch with normal merge commits, run the full
  [verification matrix](../VERIFY.md#verification-matrix) there, write
  the records once and open the pull request.
- Update STATE and the [backlog](../BACKLOG.md) at the end, so the next
  session, with any agent, starts from the same facts.

The supervisor may also do lane work. Audit that work with the same
checklist, and say in the build memory that the supervisor did it.

## Audit checklist

Record the result in an [audit report](../templates/AUDIT_REPORT.md).

1. **Scope.** The diff touches only the paths in the brief. No shared
   record, contract file or other lane changed. `src/main.cpp` stays a
   thin delegate.
2. **Context.** The handoff names the documents the worker read at the
   base commit. A worker that skipped the reading order is asked to read
   it and recheck its change.
3. **Contract.** Wire, PHY, NVS namespace, key, schema and blob layout,
   serial tokens and the default build are unchanged unless the brief
   allows it. A change has a versioned plan and a draft ADR.
4. **Correctness.** Read the whole diff with the touched functions. Look
   for deadline arithmetic that is not wrap-safe, unchecked return codes
   and lengths, allocation or `String` in a hot path, work in an ISR, an
   unbounded loop or parse, and a state change that skips a log line the
   capture tools parse.
5. **Tests.** Production classes run through the existing seams. No
   state machine is copied into a fake. A fix comes with a test that
   fails before it. Seeds are fixed.
6. **Evidence.** Rerun the commands in the handoff. Compare exit codes,
   case counts and skipped cases with the handoff. Numbers quoted in
   documents match the logs and the model.
7. **Writing.** The text follows [writing and claims](../WRITING.md):
   evidence labels, NOT MEASURED where true, no promotional words, the
   Chinese companion aligned where a procedure or decision changed.
8. **Neutrality.** No credentials, private paths, device identifiers,
   raw captures or names that the [neutrality rules](../WRITING.md#neutrality)
   exclude.

Verdicts: **accept**, **accept after fixes** (list them and who makes
them) or **reject** (say why and what a new attempt needs). Merge only
accepted work.

## Integration

1. Fetch `origin/main` and create the integration branch named in the
   briefs.
2. Merge each accepted worker branch with `git merge --no-ff`. Resolve
   conflicts yourself and rerun that lane's checks.
3. Run the full matrix. Save the logs under `logs/` with the iteration
   number.
4. Write one build memory entry, the ERR and ADR entries with real
   numbers, the PROGRESS refresh, CHANGELOG, STATE and the backlog.
5. Review the staged diff and `git diff --cached --check`, then push and
   open the pull request with the [final report](../VERIFY.md#final-report).

## Launch prompt

Paste this into any agent to start it as the supervisor. Fill in the
placeholders.

```text
You are the supervisor for Adaptive-LoRa iteration <NNN>.
Repository: <path or URL>, base origin/main at <sha>.
Before anything else, read in order: AGENTS.md, docs/agents/README.md,
docs/agents/CONTEXT.md, docs/agents/STATE.md, docs/agents/REPO_MAP.md,
docs/agents/roles/SUPERVISOR.md and docs/agents/ORCHESTRATION.md.
Then read the pages that docs/agents/README.md lists for this task.
Task: <one paragraph from the owner>.
Plan the lanes, write one brief per worker from
docs/agents/templates/TASK_BRIEF.md, audit each handoff with the checklist
in docs/agents/roles/SUPERVISOR.md, integrate, verify, update the records
and STATE, and report with docs/agents/VERIFY.md#final-report.
```
