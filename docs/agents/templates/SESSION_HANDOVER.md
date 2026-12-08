# Session handover

Write this when a session ends before its work merges, or when the owner
moves the work to another agent or swaps the supervisor and worker roles.
Put it in the pull request description or a comment on it, and add the
branch to "In flight" in [STATE](../STATE.md).

```text
From / to:              <agent, role> -> <agent, role or "next session">
Branch / head / base:   <branch> / <full sha> / origin/main at <full sha>
Pull request:           <number or "not opened">
Iteration and numbers:  NNN; ERR and ADR numbers already used: <list>
Goal:                   the owner's request in one or two sentences
Done:                   what is committed and verified, with commands and results
In progress:            what is half done, and in which files
Not started:            remaining steps in order
Decisions taken:        with the reason, and whether the owner approved them
Open questions:         for the owner, with options
Uncommitted local work: none, or where it is and why it is not committed
Commands to resume:     exact commands, including any long background jobs
```

The receiving agent reads the [reading order](../README.md#reading-order)
first, then this note, then `git log` and the diff against the base. It
reruns the last verification before adding work, and records in its own
handoff or build memory entry that it took over.
