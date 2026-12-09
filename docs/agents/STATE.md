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
| Firmware | `0.3.0-alpha.1` |
| Default build | `heltec_wifi_lora_32_V3_secure` |
| Wire versions | 7 only. Wire v1, v2, v3, v5 and v6 remain in the tag `v0.2.0-alpha.7`. |
| Last iteration | 050 |
| Last error entry | ERR-097 |
| Last decision | ADR-059 |
| Next numbers | Iteration 051, ERR-098, ADR-060 |
| Milestones | M0–M2 physical IN PROGRESS. M3–M8 host evidence only. |
<!-- state:end -->

ADR-029, ERR-039 and ERR-040 were never assigned. Do not fill those gaps.

## Last iteration

Iteration 050, 2026-12-09. Claude worked as the only agent, as lead and
worker. [Build record](../en/BUILD_MEMORY.md#iteration-050-session-start-fix-for-err-095-and-v7-adr-integration-tests)

- ERR-095 fixed on the host (ADR-059): the request-margin start is the
  default, a budget-limited trial waits for its next group, and a fresh
  session with a thin margin climbs after one miss. Every Client of the
  stationary 128-Client soak delivers within 232 frames.
- H11 in part: integration tests for a returning Client, a strong Client
  that loses its first Grant and the one-miss climb.

Iteration 049, the same day, built the single image:

- One firmware image, wire v7, for every board (ADR-056). The wire v1,
  v2, v3, v5 and v6 images, their tests and models left the tree. The tag
  `v0.2.0-alpha.7` keeps them.
- ERR-023: the role and credentials moved to the dedicated `alora_nvs`
  partition, which the Arduino core never formats (ADR-057). The
  installer gained `--from-default-nvs` and `--replace`.
- ERR-009: RadioLib builds with static SPI buffers. ERR-021: a 5 s loop
  watchdog resets a stuck board.
- ERR-092 and ERR-095: three SF policy experiments became opt-in build
  options with a status token (ADR-058). The default policy is unchanged.
- H3 and H4: `tools/capture_join.py` and the multi-Client run record.
- ERR-096: host runs started from an agent shell were stopped with the
  session. ERR-097: three tests assumed the default SF policy.

## In flight

Work that has started but is not merged. Remove a row when its pull
request merges or closes.

| Branch | Owner | Scope | State |
|---|---|---|---|
| `claude/049-v7-production-profile` | Claude | Iteration 049 | Pull request open for the owner's review |

## Next

1. Bench items B9 and B1: migrate the provisioned pair to `alora_nvs`,
   then check delivery and one Gateway restart on `0.3.0-alpha.1`.
   [Backlog](BACKLOG.md#bench-work)
2. Bench item B6: erase the default `nvs` on a provisioned board and stop
   the loop on a fixture, to observe ERR-023 and ERR-021 fixed.
3. Bench item B3: radio timing on the probes, so M3 and M4 can close.
4. Host item H11: port the remaining fixed-roster ADR scenarios to the
   wire-v7 harness.

## Open risks

- The session-start rules of ADR-059 are host results. The request-margin
  start relies on the Request-to-DATA SNR offset, which is uncalibrated,
  and it cost 1.3–4.2% of the deliveries in the model with moving Clients.
- The `alora_nvs` installation, migration, the watchdog reset, radio
  timing, range, Client security timing and multi-Client delivery are NOT
  MEASURED.
- Three fixed-roster ADR scenarios still lack a v7 integration test
  (backlog H11).
- 915.0 MHz is provisional. The site RF profile is the owner's decision
  (B8).
