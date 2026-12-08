# Running Codex on this repository

Notes for Codex in any role. The rules themselves are in
[AGENTS.md](../../../AGENTS.md) and the [agent guide](../README.md).
Nothing here overrides them.

## How Codex loads the contract

Codex reads `AGENTS.md` at the repository root at the start of a session.
There are no nested `AGENTS.md` files in this repository, so the root
contract applies everywhere. It points to `docs/agents/README.md`. Read
the full [reading order](../README.md#reading-order) before the first
edit. Loading `AGENTS.md` alone is not enough context.

## Sandbox and approvals

- PlatformIO uses the installed SDK under the user's PlatformIO home. A
  sandbox that cannot write there fails to lock `platforms.lock`, and a
  sandboxed MinGW start on Windows can fail with error 623 (ERR-069). Run
  builds and native tests with access to the installed SDK, or ask the
  owner to run them.
- Hardware commands (upload, monitor, capture, NVS install) need the
  owner's approval and a confirmed port. Prepare them. Do not run them
  unprompted.
- Network access is needed only for a first framework download.

## As supervisor

Use [roles/SUPERVISOR.md](../roles/SUPERVISOR.md). Start workers in
separate worktrees or clones, one branch each, from the base in the
brief. Give each worker the worker launch prompt followed by its brief.
Audit each handoff yourself before merging.

## As worker

Use [roles/WORKER.md](../roles/WORKER.md). Stay inside the paths in the
brief. Return the handoff as the final message of the task so the
supervisor can read it without opening the session.

## Windows notes

- Use the PlatformIO Python for host tools:
  `%USERPROFILE%\.platformio\penv\Scripts\python.exe`. The `pio` launcher
  sits in the same folder.
- The checkout path may contain spaces. Quote paths in every command.
- Files use LF line endings (`.gitattributes`). Write files with LF so a
  diff shows only real changes.
