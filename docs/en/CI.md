# Continuous integration and release gates

[Home](../../README.md) · [Verification](../agents/VERIFY.md) · [Results](PROGRESS.md) · [Assurance](ASSURANCE.md)

GitHub Actions runs the project's checks on every pull request, on every
push to `main`, every night and for every version tag (ADR-077). A run is
host and build evidence: compiles, native tests, Python tests, analysis
and fuzzing on a hosted Linux runner. It never stands for a radio, bench or
field measurement. Hardware acceptance stays in [PROGRESS](PROGRESS.md)
and stays NOT MEASURED until a person measures it.

## Workflows

| Workflow | Trigger | Jobs | Typical time |
|---|---|---|---|
| [`ci.yml`](../../.github/workflows/ci.yml) | Pull request, push to `main`, manual | Python tools and documents; native tests in four shards (all suites without and with the SF options, the 128-Client soak separate); native tests under ASan and UBSan; coverage-guided fuzzing, 60 s per target; six firmware option builds with the size budget; cppcheck, shellcheck and actionlint; gitleaks over the history and the tree; an OSV query for the locked Python packages; GitHub dependency review once the owner enables the dependency graph | about 15 min, jobs in parallel |
| [`nightly.yml`](../../.github/workflows/nightly.yml) | 02:17 WIB daily, manual, and pull requests that change the workflow, its build and analysis scripts or its dependency pins | The 128-Client soak under ASan and UBSan; the long soak (`ADAPTIVE_LORA_LONG_SOAK=1`); the HOST_SM experiments; fuzzing 15 min per target with compatible corpora kept between nights; the calibration smoke plan; two clean firmware builds compared byte for byte; an OSV query for every locked Python package | HOST_SM job cap 210 min; other jobs at most 110 min |
| [`release.yml`](../../.github/workflows/release.yml) | Push of a tag `v*`; a pull request that changes it, the release scripts or the build configuration runs every job except publishing | The full host verification and the OSV query, then a reproducible build, the budget and inventory checks and the release directory; for a tag, a build provenance attestation and a GitHub prerelease in a separate job that alone may write | about 1 h |
| [`lock-refresh.yml`](../../.github/workflows/lock-refresh.yml) | Monday 12:23 WIB and manual on `main` | Regenerate both Python locks, query OSV and open or update the lock refresh pull request when either lock changes | 15 min job cap |

A failing job fails the run. Fix the cause; never skip, weaken or delete a
test to get a green run. A suppression needs the reason on the line above
it. Record a real failure in the [error log](ERROR_LOG.md).

## What each gate checks

| Gate | Command | Fails when |
|---|---|---|
| Python suites | `python -m unittest discover -s tools -p "test_*.py" -v` | Any test fails, errors or is skipped. The one exception is the RadioLib airtime cross-check, which needs the library source and runs after the default firmware build, where a skip fails. |
| Documents and records | `python tools/check_consistency.py`, `python -m tools.experiments.claims --check` | A link, anchor, record number, firmware token or stated value disagrees with the source |
| Experiment plans | `python -m tools.experiments.runner CONFIG --out DIR --dry-run` for every plan | A plan does not validate |
| Pins and inventory | `python tools/ci/inventory.py` | An action is not pinned to a full commit SHA, a library or platform is not exact, a lock is stale or unhashed, or [THIRD_PARTY](../../THIRD_PARTY.md) disagrees with a pin or with the packages a firmware build resolved |
| Native tests | `pio test -e native -v`, also with the SF options | Any case fails. Mbed TLS 3.6.6 comes from the upstream release archive, checked by SHA-256 ([`fetch_mbedtls.sh`](../../tools/ci/fetch_mbedtls.sh)). |
| Sanitizers | `ADAPTIVE_LORA_SANITIZE=1 pio test -e native` | AddressSanitizer, LeakSanitizer or UndefinedBehaviorSanitizer reports anything; recovery is off. The job also fails if the test program does not link both runtimes. |
| Fuzzing | [`tools/ci/fuzz/build.sh`](../../tools/ci/fuzz/build.sh), [`run.sh`](../../tools/ci/fuzz/run.sh) | A crash, a sanitizer report, a timeout or a failed oracle in the frame codec, roster and plan readers, role record decoder, provisioning console, secure envelope decoder or credential loader |
| Firmware | `pio run -e heltec_freshness` for FRESHNESS and `pio run -e heltec_wifi_lora_32_V3_secure` for the other sets | A project source warning (`-Wall -Wextra -Werror` in `build_src_flags`), a build error, or RAM, flash or image size over [`size_budget.json`](../../tools/ci/size_budget.json) or the app slot |
| Static analysis | [`tools/ci/cppcheck.sh`](../../tools/ci/cppcheck.sh) | Any cppcheck warning, performance or portability finding in `src/`, the experiment engine or the fuzz targets |
| Secrets | gitleaks 8.30.1, `git` and `dir` modes | A credential pattern in any commit of the branch or in the tree |
| Dependencies | [`tools/ci/osv_check.py`](../../tools/ci/osv_check.py), dependency review | OSV reports an advisory without a valid exact exception, or an exception is stale or invalid. Dependency review fails if a pull request adds a dependency with a moderate or worse advisory (see [Required checks](#required-checks)). |
| Reproducibility | [`tools/ci/reproducible_build.sh`](../../tools/ci/reproducible_build.sh) | Two clean builds of the same commit give a different firmware, bootloader or partition image. The build maps its directories to fixed names, so the image carries no path of the build machine (ERR-116). |

The firmware option builds are: the default image; `ADAPTIVE_LORA_SECURE_APP_ONLY=1`;
`ADAPTIVE_LORA_SCHEDULER=1`; the EWMA rule with all three SF options;
the Kalman rule with `ADAPTIVE_LORA_LOOP_WATCHDOG=0`; and
`ADAPTIVE_LORA_FIXED_SF_COMPARISON=1`. Each uploads its images, their
SHA-256, the build log and the [firmware report](../../tools/ci/firmware_report.py)
with the resolved packages.

## Stronger oracles

- **Golden wire bytes.** `test/test_frame_codec` was ported from the
  suite that `v0.2.0-alpha.7` kept and extended to wire v7. Its golden
  DATA frame is written by hand, and every refusal class of the codec
  (length, magic, version, header, reserved and schedule version,
  network, source, destination, session, type, payload) has a case. A
  wire or schedule version change must update the golden bytes on purpose.
- **Bounded exhaustive exploration.** `test/test_model_check` runs every
  sequence of up to seven operations (submit, pump, Request commit and its
  release, the four outcomes, another submitter) over the production
  `PayloadQueue` and `PayloadPort`, for five queue configurations, about
  390,000 sequences. It checks conservation of samples, the depth bound,
  the durable store, that a committed sample never changes, that another
  submitter's sample is never replaced, that LATEST_VALUE puts the newest
  value in an uncommitted port, and that no sample is delivered twice or
  out of order. Removing the committed check in `PayloadPort::replace` or
  the serial check in `PayloadQueue::pump` makes it fail with the shortest
  sequence. `-DADAPTIVE_LORA_MODEL_DEPTH=N` raises the bound.
- **Fuzz oracles.** The libFuzzer targets in `tools/ci/fuzz/` check that a
  refused frame leaves the output untouched, that an accepted frame
  re-encodes to the same bytes and its roster or plan writes back the same
  payload, that an accepted role record validates and re-encodes, and that
  only an `UPDATED` console line changes the staged record. The secure
  envelope target checks canonical decoded headers and rejection after
  authenticator corruption. The credential loader target checks it leaves
  security disabled on failure, keeps an accepted registry within bounds
  and never writes storage during load. The seed generator seals all five
  v7 message types and builds synthetic Client and Gateway records with
  fixed test keys, including a full 128-Client registry.
- **Independent references.** The airtime engine is compared with an
  independent Python reference over the whole grid, the experiment
  statistics with scipy, and the consistency checker compares documents
  with the source.

Bounded model checkers that work on the source (CBMC, ESBMC) were
considered. The queue and port are C++17 classes with fixed arrays that a
host test drives directly, and an exhaustive bounded search over the
production code runs in seconds with the existing toolchain. A source-level
model checker would add a tool and a harness without covering more of the
contract at this size. It stays an option for the airtime accountant and
the calendar arithmetic.

## Adversarial scenarios

| Scenario | Where it is checked |
|---|---|
| Malformed and truncated frames, every refusal class | `test_frame_codec`, `test_fuzz`, libFuzzer `fuzz_frame_codec` |
| Altered, replayed or foreign envelopes | `test_fuzz` (`secure_envelope_opens_only_unaltered_packets`), `test_secure_link` (`altered_beacon_request_grant_ack_and_data_are_rejected`), `test_fault_injection` (`replayed_packets_are_never_delivered`), libFuzzer `fuzz_envelope` |
| Invalid and corrupt configuration | `test_config_store` (corruption at every blob byte, short reads and writes), `test_role_config`, `test_fuzz`, libFuzzer `fuzz_role_record`, `fuzz_console` and `fuzz_credentials` |
| Time wraparound | `test_recovery` (`deadline_comparison_is_wrap_safe`, `reboot_settles_across_the_micros_wrap`, `link_delivers_across_clock_wrap_points`), `test_delivery` (sequence wrap) |
| Entropy failure | `test_secure_link` (`stuck_or_biased_entropy_keeps_the_radio_off`) |
| Interrupted writes and power loss | `test_recovery` (`interrupted_or_corrupt_writes_keep_the_previous_history`), `test_delivery` (`store_and_forward_survives_power_loss`), `test_fault_injection` (`repeated_brownouts_lose_nothing_durable`) |
| Radio faults and stalls | `test_radio_driver`, `test_sx1262_adapter`, `test_fault_injection` (`radio_stall_is_bounded_and_recovers`, `late_events_never_produce_a_false_ack`) |
| Resets and stale sessions | `test_secure_link` (`gateway_session_numbers_persist_and_fail_closed`, `client_session_floor_survives_a_reset`, `old_grant_cannot_activate_a_restarted_client`), `test_fault_injection` (`replayed_old_session_beacons_are_refused_by_the_session_floor`) |
| Lost control frames | `test_secure_link` (`eight_secure_clients_continue_through_grant_and_bitmap_loss`, `secure_continuous_reports_resume_after_beacon_blackout`), `test_fault_injection` (`missed_beacon_replay_moves_the_request_at_most_by_the_tolerance`) |
| Exhausted airtime | `test_radio_driver` (`test_airtime_budget_exhausts_and_rolls_over`), `test_secure_link` (`gateway_without_airtime_defers_the_beacon`), `test_airtime` |
| Queue overflow and replacement | `test_delivery`, `test_model_check` |
| Overload, 128 registered Clients | `test_secure_link` soak, `test_rotation`, `test_runtime` (`running_node_refuses_config_save_and_registry_overflow`) |

Each row is host evidence with fakes for the radio and storage seams.

## Pins and how to update them

| Item | Pin | Update |
|---|---|---|
| GitHub Actions | Full commit SHA with the tag in a comment | Dependabot opens a monthly pull request; review the upstream release notes |
| Runner | `ubuntu-24.04` | Change it in all workflows in one pull request |
| Python | 3.11 from `actions/setup-python` (the patch level is printed in the logs) | Change all workflows together and re-lock |
| Python packages | [`requirements.txt`](../../tools/ci/requirements.txt) and [`platformio.txt`](../../tools/ci/platformio.txt), every package with one SHA-256 | Edit the `.in` file, run `python tools/ci/pin_requirements.py tools/ci/NAME.in`, review the diff, update THIRD_PARTY for a recorded package |
| PlatformIO Core | 6.2.0 in CI | As for the Python packages. Release 6.2.0 fixed a package-archive path traversal and moved Starlette past published advisories that 6.1.19 pulled in (ERR-114). |
| ESP32 platform and libraries | The pioarduino release archive and `jgromes/RadioLib@7.8.1` in `platformio.ini` | A firmware change with an ADR; the inventory check compares the resolved versions with THIRD_PARTY |
| Native platform and Unity | `platformio/native@1.2.1` and `throwtheswitch/Unity@2.6.1` in `platformio.ini`, which also keys the CI native package cache | Confirm both versions in PlatformIO's native test output |
| Mbed TLS for native tests and fuzzing | 3.6.6 archive and SHA-256 in `fetch_mbedtls.sh` | Take the SHA-256 from the upstream release's checksum file |
| gitleaks, actionlint | Version and archive SHA-256 in `ci.yml` | Take the SHA-256 from the upstream checksum file and compare it with a local download |
| cppcheck, clang, shellcheck | The Ubuntu 24.04 packages of the runner image | Record the printed version when it changes |

## Weekly Python lock refresh

The refresh job runs `tools/ci/pin_requirements.py` for `requirements.in`
and `platformio.in`. It queries OSV against the regenerated locks. The
job reports the OSV result even when both locks are current. If a lock
changes, the job opens or updates one PR from
`automation/python-lock-refresh`. The PR lists the previous and new pins
and the OSV output, including any applied exception. A failed scan still
fails the job and leaves the changed locks available for review.

The owner must enable **Allow GitHub Actions to create and approve pull
requests** under **Settings → Actions → General → Workflow permissions**.
The refresh job uses `GITHUB_TOKEN` to create the PR and start CI on its
branch with `workflow_dispatch`. GitHub may hold the automatic PR
workflow runs for approval. If required checks are pending on the PR,
approve those runs from the PR page and check their results.

1. Review each added, removed or changed version and wheel hash, and
   check the OSV result. Update the direct pins by hand when needed.
2. If a fixed release removes an excepted advisory, delete its entry in
   [`osv_exceptions.json`](../../tools/ci/osv_exceptions.json) in the same
   PR. The candidate's CI fails while the entry is stale. Push the
   correction to the PR branch with a normal commit.
3. Check CI for the current PR head and merge after review. The job never
   merges PRs. Only the job can replace the automation branch, with a
   lease on the observed tip. Keep the branch after merge.

### OSV exceptions

Each entry requires a reviewed reason tied to this repository, one
advisory ID, an exact package and pinned version, an added date and a
review-by date. Use UTC dates in `YYYY-MM-DD` format with at most 30 days
between them. The gate prints every applied exception through its review
date. It fails on any other finding, on expired or malformed entries
and when an entry matches no current finding. Review or remove entries
by the deadline. [ADR-107](DECISIONS.md#adr-107--time-bounded-osv-exceptions-and-weekly-python-lock-refresh)

## Resource budget

[`size_budget.json`](../../tools/ci/size_budget.json) holds the default
build's RAM and flash use at iteration 060 as the baseline and a ceiling
for every option build. The report prints the difference from the
baseline. Raising a ceiling needs the reason in the pull request and the
build memory.

## Release

Push a tag `v` followed by `VERSION`, for example `v0.3.0-alpha.1`, on a
commit of `main`. The workflow refuses a tag that differs from the
firmware version. Before tagging, check the latest main push CI and
main Nightly jobs for the exact candidate:

```sh
sh tools/ci/release_evidence.sh OWNER/REPOSITORY FULL_COMMIT_SHA
```

The tag workflow repeats that check. If Nightly has yet to run for
the commit, dispatch it on `main` while `main` still points to the
candidate. Check `gh run list --workflow nightly.yml --event schedule`
separately for scheduled execution. Nightly uses `-O2` for the long
soak and HOST_SM evaluation. Both retain the full existing seeds,
scenarios, duration and oracles. For local resumption, set
`ADAPTIVE_LORA_HOST_EXPERIMENTS` to one seed from 1000 through 1009.
Use `1` for the full evaluation.

Nightly runs the stationary long soak in eight jobs using seeds 41–48.
Each job retains both ADR rules, 128 registry positions and the full
first-delivery deadline. Rerun a failed seed with
`ADAPTIVE_LORA_LONG_SOAK=<seed>`. Set `1` to run every seed in one job.

Nightly runs the five fuzz targets in parallel for 900 s each. Every
target replays its corpus before fuzzing, saves its own successful corpus
cache, and uploads its transcript and any crash files. A failure in one
target leaves the other targets running. The earlier combined corpus
cache has its original retention and key.

The tag workflow publishes a prerelease with:

- `firmware.bin`, `bootloader.bin`, `partitions.bin` and `firmware.elf` of
  the default build;
- `release-manifest.json`: firmware, wire and schedule versions, role
  record schema and the schemas still read, NVS partition, commit, source
  epoch, toolchain packages and the SHA-256 of every file;
- `sbom.cdx.json`, a CycloneDX 1.5 SBOM of the linked components with the
  licenses THIRD_PARTY records;
- `partitions.csv`, `THIRD_PARTY.md`, `LICENSE`, `DEPLOY.md` and `SHA256SUMS`;
- a build provenance attestation. Check it with
  `gh attestation verify firmware.bin --repo OWNER/REPOSITORY`.

`DEPLOY.md` points to the [secure deployment](SECURE_DEPLOYMENT.md) and
[bench](BENCH_RUNBOOK.md) procedures at the tagged commit. A release never
marks hardware acceptance as passed.

## Required checks

Branch protection or a ruleset can require these checks before a merge
to `main`: `Python tools and documents`, the four `Native tests` shards,
`Native tests with ASan and UBSan`, `Coverage-guided fuzzing (60 s per target)`,
the six `Firmware` builds, `Static analysis and workflow lint`,
`Secret scan of the history` and `Known vulnerabilities in locked packages`.
Enabling them changes the repository settings, so the owner decides it.
GitHub's dependency review needs the repository's dependency graph, which
is off; after the owner turns it on, set the repository variable
`DEPENDENCY_GRAPH` to `enabled` and add `Dependency review` to the
required checks. Current state: see [STATE](../agents/STATE.md).

## Running the gates locally

- On Windows, run the firmware builds, native tests, Python tests and
  consistency checks in the project environment. Install from the
  pinned `.in` files and fetch the native Mbed TLS sources before the
  matrix. Use the Linux x86-64 hashes for reproductions on the CI runner.
  [Toolchain setup](../agents/VERIFY.md#prerequisites) · [Firmware option sets](BUILD_OPTIONS.md#build-an-option-image)
- Use the Ubuntu runner environment for the full gate set, including
  ASan and UBSan, libFuzzer and the pinned static tools.
  `sh tools/ci/fuzz/build.sh --replay OUT` builds the fuzz targets with
  C++17 and C99 compilers and a replay driver, so a crash file from CI can be
  replayed with `OUT/fuzz_TARGET FILE`. The build fetches pinned Mbed TLS
  sources or uses `ADAPTIVE_LORA_MBEDTLS_DIR` when set.
  `sh tools/ci/fuzz/run.sh OUT 600 envelope credentials` runs only the
  two security targets for ten minutes each.
- `sh tools/ci/cppcheck.sh` needs cppcheck on the path. Newer cppcheck
  releases can report more than the runner's version.

## Limitations

- No hardware is in the loop. Radio timing, range, current and the M0–M2
  acceptance are NOT MEASURED by any workflow.
- The OSV query covers the locked Python packages only. RadioLib, the
  Arduino core, ESP-IDF and the toolchain are inventoried, not scanned for
  advisories.
- Dependency review sees only the manifests GitHub understands.
