# Current state

Step 3 of the [reading order](README.md#reading-order). The handover
ledger: where the work stands and which numbers come next. Any agent in
any role reads it before planning and updates it at the end of an
iteration, so the next session starts from the same facts.

`python tools/check_consistency.py` compares the table with `VERSION`,
`platformio.ini` and the last entries of the build memory, error log and
both decision logs. Change the row values only. Keep the row names.

<!-- state:start -->
| Field | Value |
|---|---|
| Firmware | `0.2.0-alpha.7` |
| Default build | `heltec_wifi_lora_32_V3_adaptive` |
| Wire versions | 5 default, 6 rotating, 7 secure. 1, 2 and 3 for comparison. |
| Last iteration | 048 |
| Last error entry | ERR-095 |
| Last decision | ADR-055 |
| Next numbers | Iteration 049, ERR-096, ADR-056 |
| Milestones | M0–M2 physical IN PROGRESS. M3–M8 host evidence only. |
<!-- state:end -->

ADR-029, ERR-039 and ERR-040 were never assigned. Do not fill those gaps.

## Last iteration

Iteration 048, 2026-12-09. Claude worked as the only agent, as lead and
worker. [Build record](../en/BUILD_MEMORY.md#iteration-048-agent-handbook-128-client-soak-and-adr-session-fix)

- The agent guide gained this ledger, the project context, the
  repository map, role cards, templates and tool adapters (ADR-055).
- The soak harness drives 128 Clients through the production state
  machines in wire v6 and v7.
- ERR-093: a Gateway that failed to send its Grant after a valid
  Request aged that Client toward the idle reset and lost its SF trial.
  Fixed in `0.2.0-alpha.7`.
- ERR-094: a link-sample log line could exceed the logger slot and
  lose its last fields. Lines now fit, and an oversized line counts as
  dropped instead of being cut.
- ERR-095, open: under rotation a Client that needs SF10 can wait many
  sweeps, because one missed Grant ends its SF10 trial. Backlog H10.

## In flight

Work that has started but is not merged. Remove a row when its pull
request merges or closes.

| Branch | Owner | Scope | State |
|---|---|---|---|
| — | — | — | — |

## Next

1. Bench item B1: the secure pair on `0.2.0-alpha.7`, including one
   Gateway restart. [Backlog](BACKLOG.md#bench-work)
2. Bench item B3: radio timing on the probes, so M3 and M4 can close.
3. Host items H9 and H10: a reservation reclaim rule and faster SF
   convergence under rotation, compared in the seeded soak before any
   field run. Both need an owner decision and an ADR.

## Open risks

- Under rotation the ADR advances at most one SF step per opportunity,
  and each opportunity is one sweep. A Client that needs SF10 can take
  several sweeps to reach it after a Gateway restart, and longer if a
  Grant is lost during its SF10 trial (ERR-095, backlog H10).
- Physical radio timing, range, Client security timing and multi-Client
  delivery are NOT MEASURED.
- 915.0 MHz is provisional. The site RF profile is the owner's decision
  (B8).
