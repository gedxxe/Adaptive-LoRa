# Audit report

The supervisor writes one report per audited branch and keeps it with the
iteration: in the pull request, or in the build memory entry when it is
short. A second agent auditing the supervisor's own lane uses the same
form.

```text
Branch / head:          <branch> / <full sha>, audited against <base sha>
Auditor:                <agent and role>, context read at <sha>
Brief:                  <link or the Task line>
Verdict:                accept | accept after fixes | reject

Checklist (docs/agents/roles/SUPERVISOR.md#audit-checklist):
  1 Scope:              pass | finding n
  2 Context:            pass | finding n
  3 Contract:           pass | finding n
  4 Correctness:        pass | finding n
  5 Tests:              pass | finding n
  6 Evidence:           pass | finding n (commands rerun, results)
  7 Writing:            pass | finding n
  8 Neutrality:         pass | finding n

Findings, most severe first:
  n. [critical | major | minor | note] path:line — what is wrong,
     the input or state that triggers it, what the fix must achieve

Required before merge:  <findings that block> or none
Follow-up items:        <backlog entries to add> or none
```

Severity:

| Level | Meaning |
|---|---|
| critical | Wrong data on air or in a result, a false ACK, a lost or duplicated delivery, a safety or credential exposure |
| major | A broken contract, a missing test for a fix, unreproducible evidence, a timing or bounds defect |
| minor | A local defect with a workaround, unclear wording in a procedure |
| note | Style or a suggestion that does not block |
