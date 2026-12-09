# Task brief

The supervisor sends one brief per worker. Copy the block and fill in
every field. A worker that cannot meet "Done when" from the allowed paths
asks the supervisor before widening its scope.

```text
Task:        one sentence that names the observable result
Iteration:   NNN, lane <name> (see docs/agents/ORCHESTRATION.md#lanes)
Base:        <branch> at <full sha>
Branch:      <agent>/NNN-<lane>, for example codex/049-secure
Read:        AGENTS.md and docs/agents/README.md reading order,
             docs/agents/roles/WORKER.md,
             <task pages, for example docs/agents/FIRMWARE.md#timing>,
             <sources and tests involved>,
             <ERR and ADR numbers that touch this boundary>
May edit:    <paths>
Must not:    shared records, contract files, other lanes,
             <anything specific, for example the wire layout or NVS keys>
Done when:   <behavior>, <tests that must pass>, <numbers to reproduce>
Evidence:    <commands to run>, <log names to save>
Report:      docs/agents/templates/HANDOFF.md
Deadline:    <time or "none">
```

## Example

```text
Task:        The v7 Client logs Client verification time per Beacon.
Iteration:   049, lane secure
Base:        origin/main at <sha>
Branch:      codex/049-secure
Read:        reading order, roles/WORKER.md, docs/agents/FIRMWARE.md#timing,
             docs/en/SCHEDULED_LINK.md#secure-wire-v7,
             src/app/secure_link.*, src/app/multiclient_link.cpp,
             test/test_secure_link/test_main.cpp, ERR-075
May edit:    src/app/multiclient_link.*, test/test_secure_link/test_main.cpp
Must not:    shared records, secure_wire.h budgets, wire layout, NVS
Done when:   SECURITY_TIMING reports the worst Client verification time;
             test_secure_link passes with one new case; the firmware build returns 0
Evidence:    pio test -e native -f test_secure_link -v; pio run -e heltec_wifi_lora_32_V3_secure;
             logs/test/iteration-NNN-secure-native.log
Report:      docs/agents/templates/HANDOFF.md
Deadline:    none
```
