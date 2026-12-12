# Release readiness

[Home](../../README.md) · [Results](PROGRESS.md) · [CI](CI.md) · [Assurance](ASSURANCE.md) · [Threat model](THREAT_MODEL.md)

Release candidate review of iteration 062 for firmware `0.3.0-alpha.1`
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
| Commit | `02bfb0c` code; records in the merge to `main` |
| Remote CI | CI 48731990506 (16 of 16 jobs passed, dependency review skipped by design), nightly 48731990635 |
| Release package (dry run) | Release 48731990515 passed verification and packaging; publish skipped on a pull request |
| Images | In the `release-package` artifact of run 48731990515, with `release-manifest.json`, `sbom.cdx.json` and `SHA256SUMS` |
| Toolchain | PlatformIO Core 6.2.0 in CI and 6.1.19 on the workstation; Espressif32 55.3.311, Arduino ESP32 3.3.11, Xtensa 14.2.0+20260121, RadioLib 7.8.1 |

No tag is pushed. A tag `v0.3.0-alpha.1` publishes a prerelease through
the [release workflow](CI.md#release) and needs the owner's decision.

## Gates

| Gate | State | Evidence | Open items |
|---|---|---|---|
| 1. Software build and test | PASSED on the host | Native suites 399/399 (CI 48731990506 and local), SF options in CI, ASan and UBSan, libFuzzer, six option builds with warnings as errors and the size budget, cppcheck, gitleaks, OSV, Python 186/188 with 2 optional skips locally and none in CI; long soak 16/16 ([log](../../logs/test/iteration-062-long-soak.log)) | None for the host. |
| 2. Protocol correctness and security | PASSED on the host, residual risks accepted in the threat model | Golden wire bytes and every codec refusal class (`test_frame_codec`); bounded exhaustive queue exploration (`test_model_check`); libFuzzer targets and the seeded fuzz suite under ASan and UBSan; replay, session and stale-anchor regressions (ERR-103, ERR-105, ERR-119); crypto known-answer tests. ERR-117 to ERR-119 fixed in iterations 061 and 062. | RR1 physical access with plaintext flash, by the owner's decision (ADR-074); RR3 unconfirmed Clients answer replayed Beacons with backoff, narrowed by ADR-079. Radio timing of signed control NOT MEASURED (B3). |
| 3. Configuration and RF compliance | NOT PASSED | Schema 3 gates the radio by profile revision. The profile report cites the governing clauses and models per-role airtime margins. Native tests exercise configuration and airtime admission at the limits. The provisional 915.0 MHz / +22 dBm settings fail every listed profile at zero gain and loss ([RF profiles](RF_PROFILES.md)). | Owner decision B8 must select the site's legal basis, profile, antenna and feeder loss. EIRP and antenna gain NOT MEASURED. |
| 4. Industrial integration | PARTIAL | Delivery semantics, queue policies, durable store contract and record filter verified on the host. The HOST_SM Gateway application stream reaches per-Client CSV through the reference consumer with packet loss, both node resets and a repeat ([integration](SCHEDULED_LINK.md#integration)). Migration and rollback procedures were checked from a clean clone in iteration 062 ([secure deployment](SECURE_DEPLOYMENT.md#migrate-or-roll-back-firmware)). | A real meter or application store must run on a board. Physical application integration is NOT MEASURED. |
| 5. Reproducible research | PARTIAL | The iteration 059 results summary regenerates byte for byte from the recorded evidence ([replay](../../logs/test/iteration-062-replay-059.log)); `claims.py --check` passes in CI; the freshness page's numbers are cross-checked from the recorded grid ([log](../../logs/test/iteration-062-research-freshness.log)). | The iteration 064 rerun replaced the 059 numbers ([results](../research/EXPERIMENT_RESULTS.md#iteration-064-rerun)). The HOST_SM rotation baseline regressed (ERR-121, open), so claim 059-host is PARTIAL. |
| 6. Physical hardware acceptance | NOT PASSED | None for this image. M0–M2 physical IN PROGRESS. | Bench items B1, B3, B6, B9–B13 ([backlog](../agents/BACKLOG.md#bench-work)); score B4, B11 and B13 evidence with [`tools/bench_acceptance.py`](BENCH_RUNBOOK.md#score-a-hardware-acceptance-run). No board was available. |
| 7. Field deployment acceptance | NOT STARTED | None. | Needs gates 3 and 6 first. |

## Migration and rollback

The [secure deployment](SECURE_DEPLOYMENT.md#migrate-or-roll-back-firmware)
procedure covers the upgrade to this release, the schema 1 and 2 role
records, the `alora_nvs` partition and the session order, and a
firmware-only rollback. Boards of one network run one release; schedule
revision 4 boards and older boards do not interoperate.

## Research claims

Supported by host or model evidence (none is RF evidence): the
freshness rule's lower normalized age against the rotation in the
iteration 058 grid and the 064 rerun except under a 10 % duty budget;
the rejection of the cost divisor; the duty-cycle capacity limits; the
SF policy comparisons; the selection cost on the host.
[Claims](../research/CLAIMS.md)

Not supported yet: any on-air timing, range, reliability, energy or
regulatory result; the size of the HOST_SM freshness advantage while the
rotation baseline carries ERR-121; Gateway duty pricing as a default
(ADR-080); MAX_NORM_AGE and ALOHA results describe model baselines, not
firmware features.

## Next action

The highest-value R&D step is bench item B10 and B13 with two boards:
measure the radio timing, clock drift and delivery of this image, then
compare the rotation and the freshness rule on air. Without it no claim
moves past HARDWARE VALIDATION PENDING.
