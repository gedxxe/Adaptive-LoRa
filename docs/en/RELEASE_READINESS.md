# Release readiness

[Home](../../README.md) · [Results](PROGRESS.md) · [CI](CI.md) · [Assurance](ASSURANCE.md#shot-reconciliation) · [Threat model](THREAT_MODEL.md)

**SOFTWARE VERIFIED, HARDWARE VALIDATION PENDING.**

Firmware `0.3.0-alpha.1`, wire v7, schedule revision 4, role record
schema 3. Hardware validation is pending. The closest field milestone is
a controlled bench-pair run. Release eligibility requires exact-commit
software evidence and a separate owner decision to tag.

| Evidence | Commit / configuration | State |
|---|---|---|
| Managed record delivery | `55d1cb9b1baa9d54b60cc153d85307c2eaf02e26` | [Main CI 49104437501](https://github.com/gedxxe/Adaptive-LoRa/actions/runs/49104437501) passed 16 jobs. Dependency review skipped. B11 remains open. |
| Historical main at intake | `e0449f07266d289fd6cd2cc2d995a03e9aff22f2` | Main CI [48898517391](https://github.com/gedxxe/Adaptive-LoRa/actions/runs/48898517391). 16 jobs passed. Dependency review skipped. |
| Last observed complete manual Nightly at intake | `b352003159cd69dafd77d1c1a642ed0627bf3a23` | [48797063502](https://github.com/gedxxe/Adaptive-LoRa/actions/runs/48797063502). Stale for the reconciled source. |
| Reconciled implementation | `9d0af32aae6a37a86eb8142ef27d942db2ef919c` | Main push [CI 48924166857](https://github.com/gedxxe/Adaptive-LoRa/actions/runs/48924166857) passed 16 jobs. Dependency review skipped. [Nightly 48924194148](https://github.com/gedxxe/Adaptive-LoRa/actions/runs/48924194148) is a manual run for this exact commit. |
| Final PR dry run | `d085582ba1c30282eeece4eb02828b4c17aa4192` | Verification and packaging passed. All package checksums matched. Attestation and publish skipped. [Release 48922143568](https://github.com/gedxxe/Adaptive-LoRa/actions/runs/48922143568) |
| Historical prerelease packaging dry run | Iteration 062 PR candidate | [48731990515](https://github.com/gedxxe/Adaptive-LoRa/actions/runs/48731990515). Verification and packaging passed. Publish skipped on PR. |

## Gates

| Gate | State | Evidence and remaining action |
|---|---|---|
| 1. Software build and test | PASSED for iteration 083 | Both native configurations passed 458 cases each and Python passed 265. Main CI built all six firmware configurations. Check exact-commit evidence before release packaging. [Build record](BUILD_MEMORY.md#iteration-083-internal-flash-delivery) |
| 2. Protocol correctness and security | Host validation | Codec, sessions, replay, authenticated DATA, malformed records, AL08 and release-link checks. The adapter excludes HEADER_VALID from the DIO1 mask. Physical flash, timing and panic behavior need B2/B3/B9/B12. ADR-074 retains the owner's limits on irreversible changes. |
| 3. Configuration and RF | NOT PASSED | The host checks profile refusal, boot deferral, radio fault and uncertain TX charge retention. B8 and B10 still require site authorization, installation, conducted power, antenna and measured airtime. [RF profiles](RF_PROFILES.md) |
| 4. Application integration | PARTIAL | The managed Client FIFO and Gateway record filter have host evidence for loss, repeats and resets. B11 needs physical power-cut tests and a durable application sink on the Gateway. [Integration](SCHEDULED_LINK.md#integration) |
| 5. Research | PARTIAL | Iteration 067 archives 43,940 MODEL and 240 HOST_SM runs. Archive replay verifies their summaries. The H19 and H20 negative results have their own evaluated revisions. Guard, SNR and clock assumptions need bench measurements. [Claims](../research/CLAIMS.md) |
| 6. Physical hardware acceptance | NOT PASSED | M0–M2 remain IN PROGRESS. The trial kit command paths are checked on the host. Board upload, readback, delivery, recovery, timing and range remain NOT MEASURED. Run the pair, then extend to four and eight Clients (B1/B3/B6/B9–B13). [Field trial](FIELD_TRIAL.md) |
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

Before tagging, verify release evidence for the selected main commit.
When the owner confirms the authorized setup, run B9 and B1 on the two V3.4 boards.
[Field trial](FIELD_TRIAL.md)
Record B10 timestamp, retune and SNR measurements before B13 compares
the two scheduler policies.
