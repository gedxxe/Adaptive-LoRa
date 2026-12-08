# Handoff

A worker returns this when its lane stops, whether done, partial or
blocked. Write "none" rather than leaving a field out. The supervisor
audits it with the [checklist](../roles/SUPERVISOR.md#audit-checklist).

```text
Lane / branch / head:   <lane> / <branch> / <full sha>
Base:                   <branch> at <full sha>
Context read:           reading order steps 1-5 at <sha>; task pages: <list>
Status:                 done | partial | blocked (reason)
Changed files:          path — responsibility, one per line
Commands:               command -> exit code, passed/total, skipped
Failing first:          the test that failed before the fix, and its log, or "not reproducible on host"
Logs:                   paths
Compatibility:          wire, PHY, NVS, serial tokens, display text, default build:
                        unchanged, or what changed
Draft records:          build memory bullets;
                        ERR-NEW-n entries;
                        ADR-NEW-n in English and Chinese;
                        CHANGELOG lines
Documents to update:    pages whose quoted facts change, both languages
Not done / not measured:
Risks and questions:
```
