# Release readiness

[Home](../../README.md) · [Results](PROGRESS.md) · [CI](CI.md) · [Assurance](ASSURANCE.md#shot-reconciliation) · [Threat model](THREAT_MODEL.md)

Firmware `0.3.0-alpha.1`, wire v7, schedule revision 4, role record
schema 3. Hardware validation is pending. The closest field milestone is
a controlled bench-pair run. Release eligibility requires exact-commit
software evidence and a separate owner decision to tag.

| Evidence | Commit / configuration | State |
|---|---|---|
| Current main at intake | `e0449f07266d289fd6cd2cc2d995a03e9aff22f2` | Main CI [48898517391](https://github.com/gedxxe/Adaptive-LoRa/actions/runs/48898517391). 16 jobs passed. Dependency review skipped. |
| Last observed complete manual Nightly at intake | `b352003159cd69dafd77d1c1a642ed0627bf3a23` | [48797063502](https://github.com/gedxxe/Adaptive-LoRa/actions/runs/48797063502). Stale for the reconciled source. |
| Reconciled source | `f033f6163550e883bf9cf886d22837422c40b8c0` | Local checkout evidence is in the iteration 067 record. Verify the head and each gate on the reconciliation PR and the main merge SHA. |
| Historical prerelease packaging dry run | Iteration 062 PR candidate | [48731990515](https://github.com/gedxxe/Adaptive-LoRa/actions/runs/48731990515). Verification and packaging passed. Publish skipped on PR. |

## Gates

| Gate | State | Evidence and remaining action |
|---|---|---|
| 1. Software build and test | Candidate matrix | Fresh-checkout default and application-only builds, native and SF-option suites, CI, Nightly and Release for the reconciled candidate. Match their exact commit and configuration to the [build record](BUILD_MEMORY.md#iteration-067-shots-19-reconciliation). |
| 2. Protocol correctness and security | Host validation | Codec, sessions, replay, authenticated DATA, malformed records, AL08 and release-link checks. Physical flash, timing and panic behavior need B2/B9/B12. ADR-074 retains the owner's limits on irreversible changes. |
| 3. Configuration and RF | NOT PASSED | Profile sources and driver bounds are reviewed. Confirm an authorized site profile, installation, conducted power, antenna and actual airtime (B8/B10). [RF profiles](RF_PROFILES.md) |
| 4. Application integration | PARTIAL | The native application fixture exercises data loss, repeats and resets. The opt-in sink and offline importer need a real application and durable store under B11. |
| 5. Research | PARTIAL | Archive replay verifies reconstruction of 059, 064 and 066 results. The H19 and H20 negative results have their own evaluated revisions. Guard, SNR and clock assumptions need bench measurements. [Claims](../research/CLAIMS.md) |
| 6. Physical hardware acceptance | NOT PASSED | M0–M2 remain IN PROGRESS. Run the bench pair, then extend to eight Clients (B1/B3/B6/B9–B13). [Backlog](../agents/BACKLOG.md#bench-work) |
| 7. Field deployment | NOT STARTED | Needs gates 3 and 6 and a pilot deployment decision. |

## Migration and rollback

The role record still reads schemas 1 and 2 and enables RF only after a
valid schema 3 profile has been installed. AL08 binds the network
frequency, TX power, payload ceiling and profile ID. Earlier firmware
that accepts only AL07 will refuse AL08. Check compatibility before
returning a rolled-back network to service. Default-NVS migration
requires an unused destination or a byte-identical copy.
[Secure deployment](SECURE_DEPLOYMENT.md#migrate-or-roll-back-firmware)

## Next action

Check the reconciled commit's software gate results. When the owner
confirms the authorized setup, run B9 and B1 on the two V3.4 boards.
Record B10 timestamp, retune and SNR measurements before B13 compares
the two scheduler policies.
