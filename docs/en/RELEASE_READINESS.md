# Release readiness

[Home](../../README.md) · [Results](PROGRESS.md) · [CI](CI.md) · [Assurance](ASSURANCE.md) · [Threat model](THREAT_MODEL.md)

Release candidate review through iteration 067 for firmware `0.3.0-alpha.1`
(wire v7, schedule revision 4, role record schema 3). Each gate names its
evidence; a gate without evidence is not passed. The labels mean:
SOFTWARE VERIFIED (host builds and tests, models and CI), HARDWARE
VALIDATION PENDING (no board run of this image), PILOT READY (hardware
acceptance passed and a site profile chosen), FIELD VERIFIED (a pilot
measured in the field).

**Verdict: SOFTWARE VERIFIED, HARDWARE VALIDATION PENDING.** The candidate
is not PILOT READY: gates 3 and 6 are open, and gate 7 has not started.
Do not deploy it to a production site.

## Candidate

| Item | Value |
|---|---|
| Source and local checks | [Iteration 067](BUILD_MEMORY.md#iteration-067-integrate-turns-evidence-rf-and-application) |
| Base CI and release dry run | Iteration 066 at `e0449f0`; PR checks 48887205939 and release dry run 48887205949 passed |
| Images | The release workflow creates the `release-package` artifact with `release-manifest.json`, `sbom.cdx.json` and `SHA256SUMS` |
| Toolchain | PlatformIO Core 6.2.0 in CI and 6.1.19 on the workstation; Espressif32 55.3.311, Arduino ESP32 3.3.11, Xtensa 14.2.0+20260121, RadioLib 7.8.1 |

No tag is pushed. A tag `v0.3.0-alpha.1` publishes a prerelease through
the [release workflow](CI.md#release) and needs the owner's decision.

## Gates

| Gate | State | Evidence | Open items |
|---|---|---|---|
| 1. Software build and test | PASSED on the host | [Iteration 067 matrix](BUILD_MEMORY.md#iteration-067-integrate-turns-evidence-rf-and-application) and the [lane B long soak](../../logs/test/iteration-066-turns-confirmed-long.log) (16/16 on its branch). The CI matrix includes ASan, UBSan, libFuzzer, firmware options with warnings as errors and a size budget, cppcheck, gitleaks and OSV. | See the integration PR for remote checks. |
| 2. Protocol correctness and security | PASSED on the host, residual risks accepted in the threat model | Golden wire bytes and every codec refusal class (`test_frame_codec`); bounded exhaustive queue exploration (`test_model_check`); libFuzzer targets and the seeded fuzz suite under ASan and UBSan; replay, session and stale-anchor regressions (ERR-103, ERR-105, ERR-119); crypto known-answer tests. ERR-117 to ERR-119 fixed in iterations 061 and 062. | RR1 physical access with plaintext flash, by the owner's decision (ADR-074); RR3 unconfirmed Clients answer replayed Beacons with backoff, narrowed by ADR-079. Radio timing of signed control NOT MEASURED (B3). |
| 3. Configuration and RF compliance | NOT PASSED | Schema 3 gates the radio by profile revision. The profile report cites the governing clauses and models per-role airtime margins. Native tests exercise configuration and airtime admission at the limits. The provisional 915.0 MHz / +22 dBm settings fail every listed profile at zero gain and loss ([RF profiles](RF_PROFILES.md)). | Owner decision B8 must select the site's legal basis, profile, antenna and feeder loss. EIRP and antenna gain NOT MEASURED. |
| 4. Industrial integration | PARTIAL | Delivery semantics, queue policies, durable store contract and record filter verified on the host. The HOST_SM Gateway application stream reaches per-Client CSV through the reference consumer with packet loss, both node resets and a repeat ([integration](SCHEDULED_LINK.md#integration)). Migration and rollback procedures were checked from a clean clone in iteration 062 ([secure deployment](SECURE_DEPLOYMENT.md#migrate-or-roll-back-firmware)). | A real meter or application store must run on a board. Physical application integration is NOT MEASURED. |
| 5. Reproducible research | PARTIAL | Iteration 067 archives the ADR-081 rerun of 43,940 MODEL and 240 HOST_SM runs. The replay tests reconstruct the archived summaries byte for byte. Claim 059-host is SUPPORTED over its host scenarios ([claims](../research/CLAIMS.md)). | Calibration and validation on boards are NOT MEASURED. |
| 6. Physical hardware acceptance | NOT PASSED | None for this image. M0–M2 physical IN PROGRESS. | Bench items B1, B3, B6, B9–B13 ([backlog](../agents/BACKLOG.md#bench-work)); score B4, B11 and B13 evidence with [`tools/bench_acceptance.py`](BENCH_RUNBOOK.md#score-a-hardware-acceptance-run). No board was available. |
| 7. Field deployment acceptance | NOT STARTED | None. | Needs gates 3 and 6 first. |

## Migration and rollback

The [secure deployment](SECURE_DEPLOYMENT.md#migrate-or-roll-back-firmware)
procedure covers the upgrade to this release, the schema 1 and 2 role
records, the `alora_nvs` partition and session order, and rollback.
Firmware-only rollback requires a target capable of reading the
installed credential format. Use the isolated-bench rollback
procedure for an AL07-only target when AL08 is installed.
Boards of one network run one release and schedule revision.

## Research claims

Supported by host or model evidence (none is RF evidence): the
freshness rule's lower normalized age against the rotation in the
iteration 058 grid and the 064 rerun except under a 10 % duty budget;
the rejection of the cost divisor; the duty-cycle capacity limits; the
SF policy comparisons; the selection cost on the host.
[Claims](../research/CLAIMS.md)

Not supported yet: any on-air timing, range, reliability, energy or
regulatory result; extrapolation of the HOST_SM freshness advantage to
the field; Gateway duty pricing as a default
(ADR-080); MAX_NORM_AGE and ALOHA results describe model baselines, not
firmware features.

## Next action

The highest-value R&D step is bench item B10 and B13 with two boards:
measure the radio timing, clock drift and delivery of this image, then
compare the rotation and the freshness rule on air. Without it no claim
moves past HARDWARE VALIDATION PENDING.
