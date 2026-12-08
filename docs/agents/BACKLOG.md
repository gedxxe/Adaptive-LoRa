# Open work

The queue of work that remains, grouped by who can do it. Results go to
[PROGRESS](../en/PROGRESS.md), not here. Update this page at the end of
each iteration: mark items done with the iteration number, and add new
ones at the end of their group.

Last reviewed: iteration 048, 2026-12-09.

## Milestones

The milestone names come from the
[pinned roadmap](https://github.com/gedxxe/Adaptive-LoRa/blob/4ab3655dc8ca3b7f9ddc382d8ebeeeadceb6d2c7/docs/en/MILESTONE_TASKS.md).
"Host" means builds, native tests or models. "Physical" means a
measurement on the boards with a saved log.

| Milestone | Host | Physical | Needed to close |
|---|---|---|---|
| M0 Hardware and toolchain | Toolchain recorded | IN PROGRESS. The owner confirms the V3.2 wiring and V3.4 boards. Per-board SKU, antenna and supply current are not recorded. | B7 |
| M1 SX1262 bring-up and provisioning | Passed | IN PROGRESS. Both v7 roles loaded their provisioned credentials. Power-loss and NVS fault behavior are NOT MEASURED. | B1, B6 |
| M2 Fixed-PHY HELLO/ACK | Passed | IN PROGRESS. No saved two-board v1 capture in the current records. | B1 or a short v1 pair run |
| M3 Beacon and bounded TDMA | Implemented for v2, v3, v5–v7 | IRQ latency, TX launch, RX re-arm and drift NOT MEASURED | B3 |
| M4 ACK bitmap and retries | Implemented, fault injection passes | NOT MEASURED | B4, B5 |
| M5 SF adaptation | Three rules implemented and modeled | The operator reported SF adaptation through SF10 in an earlier two-board trial. Raw capture unavailable. | B4 matched runs |
| M6 Sync recovery and rejoin | Beacon expiry, search and session IDs implemented. No separate rejoin messages. | NOT MEASURED | B5 restart cases |
| M7 Moxon evaluation | — | NOT STARTED. Fabrication, matching and gain unmeasured. | A measured antenna comparison |
| M8 Multi-node model | Models up to 128 Clients. The native soak runs the full 128-Client registry through the production state machines in v6 and v7. | Physical 4- and 8-Client runs pending | H2 after B4 and B5 |

## Bench work

The owner runs these. An agent prepares the commands, the expected
serial tokens and the run record, and analyzes the logs afterwards.

- **B1. Secure pair on the current image.** Upload the standard secure image to
  the provisioned pair. Check `auto_sample=1`, then match three
  consecutive Gateway `APP_PAYLOAD` lines with Client
  `result=accepted` without typing `probe`. Restart the Gateway and
  check the next delivery, which follows the Gateway's quiet
  superframe. Closes the physical parts of ERR-085 and ERR-091.
  [Procedure](../en/BENCH_RUNBOOK.md#test-the-secure-candidate)
- **B2. Security timing and memory.** Two iteration-038 captures on the
  Gateway measured P-256 signing at 121.595 ms and 121.653 ms, under the
  200 ms allowance (ERR-075). Client verification, stack and heap are
  NOT MEASURED. Record `SECURITY_TIMING` and `SECURITY_MEMORY` on both
  roles and compare Client verification with the 300 ms allowance.
- **B3. Radio timing.** Probe DIO1, NSS, BUSY and SCL. At least 30
  transitions per SF pair in both directions, the 20 ms retune lead,
  the 40 ms receive half-window and drift over complete 15 s frames.
  [Procedure](../en/BENCH_RUNBOOK.md#save-the-results)
- **B4. Wire-v5 runs.** One Client, then four, then eight, stationary,
  with `tools/capture_bench.py`. Then the walk test and the matched
  SF7 Gateway on the same route.
  [Procedure](../en/BENCH_RUNBOOK.md#check-the-pair-and-walk-the-route)
- **B5. Wire-v7 runs.** One, four and eight Clients over at least two
  sweeps. Client, Gateway and simultaneous restarts. SF9 control loss
  tested separately from SF10 DATA loss. Record Gateway TX airtime.
- **B6. Fault fixture.** Missing credentials, stuck BUSY (ERR-021) and
  NVS formatting at startup (ERR-023) on a board with an RF load.
- **B7. Board records.** For each board: SKU label, RF variant, antenna,
  supply voltage and current at idle and during TX.
- **B8. Site RF profile.** The owner decides the permitted band, EIRP
  and airtime limits for the test site. 915.0 MHz is provisional.

## Host work

Agents can do these without hardware.

- **H1. Itemize the v7 frame budget.** Done in iteration 046:
  `secure_budget()` in `tools/model_multiclient.py`, the table in both
  protocol pages, native equality with `reservationUs()` and the checker.
  The original note follows. Add a per-term breakdown to a
  host tool: launch and processing guards, signed Gateway control,
  Requests, primary DATA and retry reservation. Then quote it in both
  protocol pages. A script in iteration 044 that mirrors the production
  airtime function found that three SF7 Clients at 32 B reserve
  13.648 s of the 15 s frame. Primary DATA airtime is 0.431 s of that.
  Guards, processing allowances and the end reserve take 6.980 s, and
  signed Gateway control 3.713 s. The script reproduces the v7 sweep
  table. Rebuild the split in a project tool before publishing it.
  [Script and output](../../logs/test/iteration-044-v7-budget.log)
- **H2. Options for more Clients per v7 frame.** Model before changing
  the wire: guards derived from B2 and B3, fewer feedback rounds (only
  if recovery after a missed bitmap is preserved), per-Client tags
  instead of signatures for small groups, and a longer superframe. Use
  `tools/secure_rotation_model.py` with a fixed seed and report sweep
  time and per-Client gaps at 128 Clients for each option.
- **H3. Capture join.** Check whether `tools/adr_shadow.py` already
  produces the per-Client CSV described in the
  [setup guide](../en/BENCH_RUNBOOK.md#save-the-results). Add the
  missing join of `V3_LINK_SAMPLE`, `APP_PAYLOAD`, `V3_DATA_TX` and
  `V3_PAYLOAD_RESULT` before the first eight-Client capture.
- **H4. Run record for multi-Client and secure runs.**
  `logs/test/RUN_RECORD_TEMPLATE.md` covers the M0–M2 pair test. Add
  fields for the roster, registry size, schedule revision, credential
  generation (by reference only) and per-Client ports.
- **H5. Contention baseline.** Model a contention-based access scheme on
  the same single radio and payload, as listed in the
  [research map](../research/ALGORITHM_TRACEABILITY.md#close-the-research-gaps).
- **H6. License headers.** Done in iteration 047: every source, test and
  tool file carries the SPDX line, and the checker enforces it. The
  original note follows. The root `LICENSE` covers the repository, but
  only 13 of the 99 project source, test and tool files carry
  `SPDX-License-Identifier: GPL-3.0-only`. Add the header to the rest in
  one comment-only change before a formal release or artifact submission.
- **H7. Reproducible release images.** Done in iteration 047: firmware
  builds pin the commit time by default (ADR-054). The original note
  follows. Ordinary builds differ only in
  compile timestamps. Fixing `SOURCE_DATE_EPOCH` to the commit time gave
  identical secure images in iteration 045 (ERR-090). Decide whether
  releases always use it, compare the other environments, and publish
  the digest with each release.
  [Recipe](VERIFY.md#reproducible-images)
- **H8. Rotation with an oversized position.** Done in iteration 047: a
  build-time assertion rules it out for every valid payload ceiling and
  DATA SF (ADR-054). The original note follows. If one registry position
  cannot fit a frame on its own, `Rotation::select` returns an empty
  group without moving the cursor, and every later frame logs
  `infeasible_group`. The current 32 B ceiling fits one SF10 Client in
  both v6 and v7, and the capacity tests fail first if that changes.
  Decide on a skip or cap rule before raising the guards after B2 and
  B3, or the payload ceiling.
- **H9. Reservation reclaim (ERR-092).** In the fixed roster, a Client
  keeps a higher-SF reservation after its need falls, and peers that need
  a higher SF are refused for budget. Prototype a reclaim rule behind a
  build flag, for example an early lower-SF trial for the holder with the
  largest margin when a peer is refused. Compare `worst_healthy_gap_frames`,
  delivered samples and SF changes with the current rule over the same
  soak seeds, then propose it with an ADR. Keep the receipt and rollback
  rules. [Trace](../../logs/test/iteration-046-soak-trace.log)
- **H10. SF convergence under rotation (ERR-095).** The ADR advances at
  most one SF step per opportunity, and under rotation one opportunity is
  one sweep. A trial at SF10 rolls back to its start SF after one frame
  without DATA, which includes a missed Grant, and then waits six
  opportunities. In the 128-Client soak with fixed link needs, a few
  Clients that need SF10 did not deliver within 200 frames. Options to
  model before an ADR: start a new session at the SF its Request margin
  supports, keep a missed max-SF trial when the Request margin stays low,
  count cooldown in frames instead of opportunities under rotation, or
  keep the confirmed SF per Client across a Gateway restart. Compare the
  worst per-Client gap and the airtime used, with the same soak seeds and
  the rotation model. [Soak](../../logs/test/iteration-048-soak-128.log)

## Scaling to 128 Clients

The short answer for anyone asking whether one Gateway can serve 128
Clients at the same time:

- The rotating profiles (wire v6 and v7) register up to 128 Clients and
  serve them in turns. One radio on one channel receives one packet at a
  time. Up to eight Clients share a 15 s frame. Grant, bitmap and retry
  masks are one byte wide.
- With 32 B payloads, v7 fits three Clients per frame at SF7, two at SF8
  or SF9 and one at SF10. One sweep of 128 takes 645 s at SF7, 960 s at
  SF8 or SF9 and 1,920 s at SF10. Plaintext v6 fits more per frame and
  sweeps 128 in 240 s at SF7 and 645 s at SF10.
  [Capacity tables](../en/SCHEDULED_LINK.md#secure-schedule-capacity)
- With the three adaptive rules, the seeded v7 model puts the
  128-Client median delivery gap at 855–1,050 s and the 95th percentile
  at 2,565–2,895 s. [Model results](../en/PROGRESS.md#secure-rotation-experiment)
- Evidence: the native tests run the production selector over 1–128 IDs.
  Since iteration 048 the soak drives one Gateway and all 128 registered
  Clients through the production state machines over a modeled channel,
  in wire v6 and v7. With an ideal channel every Client delivers once per
  sweep: 16 frames (240 s) in v6 and 43 frames (645 s) in v7 at SF7. With
  loss, stalls, resets and changing links no packet leaves its slot and no
  ACK contradicts the Gateway. Clients that need SF10 can take several
  sweeps to converge (H10). The records hold operator reports of
  multi-Client runs but no saved multi-Client capture.
- A paper can claim a 128-Client registry with measured results for 1, 4
  and 8 Clients and modeled results for 128, once B4 and B5 calibrate
  the model (H2). Without calibration, the 128-Client numbers are model
  output only.
