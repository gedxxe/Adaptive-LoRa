# Running Claude Code on this repository

Notes for Claude Code in any role. The rules themselves are in
[AGENTS.md](../../../AGENTS.md) and the [agent guide](../README.md).
Nothing here overrides them.

## How Claude Code loads the contract

Claude Code reads `CLAUDE.md` at the repository root. That file imports
`AGENTS.md` with `@AGENTS.md`, so Claude and Codex start from the same
contract. Keep project rules in `AGENTS.md` and `docs/agents/`, never in
`CLAUDE.md` alone. Read the full [reading order](../README.md#reading-order)
before the first edit.

Claude Code can also keep a private memory outside the repository. It is
background for that user's sessions, not a project rule. When a memory
and a tracked document disagree, the tracked document wins. Record a
lasting project decision as an ADR, not only in memory.

## Long jobs

The full matrix takes several minutes, and a first build downloads the
framework. Run builds, native suites and model runs as background jobs
and report short status lines while they run. Do not block the session
on a long foreground wait.

## As supervisor

Use [roles/SUPERVISOR.md](../roles/SUPERVISOR.md). Subagents that share
the session are useful for read-only searches. Workers that change files
need their own worktree and branch, for example through an orchestration
tool that starts Codex or Claude workers in separate worktrees. Give each
worker the worker launch prompt followed by its brief, and audit each
handoff yourself.

## As worker

Use [roles/WORKER.md](../roles/WORKER.md). Stay inside the paths in the
brief and end with the handoff.

## Windows notes

- Use the PlatformIO Python for host tools:
  `%USERPROFILE%\.platformio\penv\Scripts\python.exe`. The `pio` launcher
  sits in the same folder.
- The checkout path may contain spaces. Quote paths in every command.
- Files use LF line endings (`.gitattributes`). A Python script that
  writes a file on Windows should pass `newline="\n"`.
