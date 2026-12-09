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
| Last iteration | 051 |
| Last error entry | ERR-097 |
| Last decision | ADR-060 |
| Next numbers | Iteration 052, ERR-098, ADR-061 |
| Milestones | M0–M2 physical IN PROGRESS. M3–M8 host evidence only. |
<!-- state:end -->

ADR-029, ERR-039 and ERR-040 were never assigned. Do not fill those gaps.

## Last iteration

Iteration 051, 2026-12-09. Claude worked as the only agent, as lead and
worker. [Build record](../en/BUILD_MEMORY.md#iteration-051-err-095-without-the-snr-offset-and-merge)

- ERR-095 fixed on the host without the uncalibrated SNR offset
  (ADR-060): budget hold, one-miss climb and the SF10 hold for a fresh
  session. Every Client of the stationary sweep delivers within 321
  frames; the 24-hour model changes by −0.6% to +0.0%. The
  request-margin start is opt-in again.
- Iteration 050 added three v7 ADR integration tests (H11 in part).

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
| — | — | — | — |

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

- The session-start rules of ADR-060 are host results. Calibrate the
  Request-to-DATA SNR offset before evaluating the request-margin start.
- The `alora_nvs` installation, migration, the watchdog reset, radio
  timing, range, Client security timing and multi-Client delivery are NOT
  MEASURED.
- Three fixed-roster ADR scenarios still lack a v7 integration test
  (backlog H11).
- 915.0 MHz is provisional. The site RF profile is the owner's decision
  (B8).
