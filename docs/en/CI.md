# Continuous integration and release

[Home](../../README.md) · [Local verification](../agents/VERIFY.md) · [Assurance](ASSURANCE.md)

GitHub Actions compiles, tests and analyzes the project on hosted Linux
runners (ADR-077). One job runs the Python tests and the document checks on macOS and Windows too, and one workflow repeats the setup page on Windows. No workflow touches a board. Radio, bench and field
quantities stay NOT MEASURED whatever a run says.

## Workflows

| Workflow | Runs on | Does |
|---|---|---|
| [`ci.yml`](../../.github/workflows/ci.yml) | Pull request, push to `main`, manual | Host and build checks. |
| [`nightly.yml`](../../.github/workflows/nightly.yml) | 02:17 WIB daily, manual, pull requests that change its scripts, its fixed versions, `test/support`, `test/test_experiments` or `test/test_secure_link` | The slow tests |
| [`release.yml`](../../.github/workflows/release.yml) | Tag `v*`. A pull request that changes a file of its path list (release scripts, locks, build hooks, `platformio.ini`) runs it without publishing. | Host verification, build, release files, prerelease |
| [`windows.yml`](../../.github/workflows/windows.yml) | Pull request that changes the source, the board tools or the [setup page](BENCH_RUNBOOK.md), manual | The commands of the setup page in PowerShell 5.1, up to the serial port, and the scorer on a virtual capture |
| [`lock-refresh.yml`](../../.github/workflows/lock-refresh.yml) | Monday 12:23 WIB, manual on `main` | Python locks |

Fix the cause of a failing job. Do not skip, weaken or delete a test. A
suppression needs its reason on the line above. Record a real failure in the
[error log](ERROR_LOG.md).

## What each check does

Run the commands from the repository root after the
[setup](#set-up-the-tools). Sanitizers and fuzzing need Linux, fuzzing also
needs clang. The rest also runs on macOS. CI runs the Python tests on Linux, macOS
and Windows, and the native tests on Linux. On Windows tests of process groups and of `flock` skip,
because the system has neither. A tool that starts a program of one system asks for the system in one place:
`tools/_host_compiler.py` for the compiler, `tools/experiments/study_io.py` for locks and processes.

| Check | Local command | Fails on |
|---|---|---|
| Python tests | `python -m unittest discover -s tools -p "test_*.py" -v` | A failure or a skipped test. Only the RadioLib airtime comparison may skip here. It runs after the default firmware build. |
| Documents | `python tools/check_consistency.py` | A page, link, record number, command or value that differs from the source |
| Claims | `python -m tools.experiments.claims --check` | A claim table that differs from `claims.json` |
| Fixed versions | `python tools/ci/inventory.py` | An action without a commit SHA, an inexact library, an unhashed lock, a difference from [THIRD_PARTY](../../THIRD_PARTY.md) |
| Native tests | `pio test -e native -v` | Any case in the integrated native suites. |
| Sanitizers | `ADAPTIVE_LORA_SANITIZE=1 pio test -e native -i test_secure_link -v` | Any ASan, LeakSanitizer or UBSan report |
| Fuzzing, 60 s per target | `sh tools/ci/fuzz/build.sh .ci/fuzz`, then `sh tools/ci/fuzz/run.sh .ci/fuzz 60` | A crash, a timeout or a broken rule in one of seven targets |
| Firmware | `pio run -e heltec_wifi_lora_32_V3_secure`, `pio run -e heltec_rotation` | A warning in project sources, or RAM and flash above [`size_budget.json`](../../tools/ci/size_budget.json) |
| Static analysis | `sh tools/ci/cppcheck.sh`, `shellcheck tools/ci/*.sh tools/ci/fuzz/*.sh`, `actionlint` | Any finding |
| Secrets | `gitleaks git --redact .` and `gitleaks dir --redact .` | A credential pattern in the history or the tree |
| Advisories | `python tools/ci/osv_check.py tools/ci/requirements.txt tools/ci/platformio.txt` | An advisory without a valid exception |
| Dependency review | GitHub only, pull requests | A new dependency with a moderate or worse advisory. Off until the owner enables it. |

The CI matrix builds Adaptive Mode, Rotation Mode, application-only,
watchdog-disabled and fixed-SF images. Its native jobs cover both scheduling
modes. Verify nightly and release jobs against the integrated port before
using them as evidence. Retain the image, SHA-256, build log and
[size report](../../tools/ci/firmware_report.py). The size report enforces the CI budgets after PlatformIO builds the binary.

Nightly repeats the advisory query and adds:

| Job | Local command |
|---|---|
| 128-Client long-run test under the sanitizers | `ADAPTIVE_LORA_SANITIZE=1 pio test -e native -f test_secure_link -v` |
| First delivery of 128 stationary Clients, one job per seed 41 to 48 | `PLATFORMIO_BUILD_FLAGS="-O2 -DADAPTIVE_LORA_LONG_SOAK=41" pio test -e native -f test_secure_link -v` |
| `HOST_SM` experiments, at most 195 min | `PLATFORMIO_BUILD_FLAGS="-O2 -DADAPTIVE_LORA_HOST_EXPERIMENTS=1" pio test -e native -f test_experiments -v`. A seed from 1000 to 1009 instead of `1` runs that seed alone. |
| Fuzzing, 900 s per target with the inputs of earlier nights | `sh tools/ci/fuzz/run.sh .ci/fuzz 900 console` |
| Two clean builds compared byte for byte | `sh tools/ci/reproducible_build.sh heltec_wifi_lora_32_V3_secure ci-logs` |

The `HOST_SM` job runs the link code of the Gateway and ten Clients in both modes for 160 frames and ten seeds. The native
suite checks mixed reporting, 30 % DATA loss, a restart of two Clients and a small airtime budget with one seed. The nightly job adds 10 and 30 % Beacon loss,
10 % DATA loss, restarts of the Gateway and of two Clients, stalls of 8, 24, 40 and 120 ms and a blockage of 10 frames. In each run it checks
the radio contract, the frame reservation and airtime of every packet, the bound on the wait and that a delivered sample is one
that the Client generated. No tool reads the `HOSTEXP` rows that it prints.

A crash file from a fuzz job replays without libFuzzer:
`sh tools/ci/fuzz/build.sh --replay OUT`, then `OUT/fuzz_console FILE`.

## Set up the tools

The pinned tools and the complete Python tests need Python 3.11, which CI uses. Tools that use only the
standard library, such as the table printers of the studies, run from Python 3.10 on.

Install Git, 64-bit Python 3.11 with `venv`, and `gcc` and `g++` with C++17 on
`PATH`. On Windows use the MSYS2 UCRT64 package
`mingw-w64-ucrt-x86_64-gcc` and add its `ucrt64/bin` to `PATH`.

```powershell
py -3.11 -m venv .pio/host-venv
$env:Path = (Resolve-Path .pio/host-venv/Scripts).Path + ';' + $env:Path
python -m pip install -r tools/ci/platformio.in -r tools/ci/requirements.in
python -m pip check
pio --version
```

On macOS and Linux:

```sh
python3.11 -m venv .pio/host-venv && . .pio/host-venv/bin/activate
python -m pip install -r tools/ci/platformio.in -r tools/ci/requirements.in
```

The `.in` files pin direct dependencies. The `.txt` locks hold wheel hashes
for CPython 3.11 on Linux x86-64. Use them there with `--require-hashes`,
as CI does.

### Mbed TLS sources

`native` needs the Mbed TLS 3.6.6 sources. The hook finds them in an ESP-IDF
installation of the active PlatformIO folder. Otherwise fetch them:

```sh
export ADAPTIVE_LORA_MBEDTLS_DIR="$PWD/$(sh tools/ci/fetch_mbedtls.sh .pio/mbedtls | tail -1)"
```

```powershell
$mbedRoot = (New-Item -ItemType Directory -Force .pio/mbedtls).FullName
$mbedArchive = Join-Path $mbedRoot 'mbedtls-3.6.6.tar.bz2'
$mbedUrl = 'https://github.com/Mbed-TLS/mbedtls/releases/download/mbedtls-3.6.6/mbedtls-3.6.6.tar.bz2'
curl.exe -fL --retry 3 -o $mbedArchive $mbedUrl
if ($LASTEXITCODE -ne 0) { throw 'Mbed TLS download failed' }
$mbedHash = '8fb65fae8dcae5840f793c0a334860a411f884cc537ea290ce1c52bb64ca007a'
if ((Get-FileHash -LiteralPath $mbedArchive -Algorithm SHA256).Hash -ne $mbedHash) {
    throw 'Mbed TLS archive SHA-256 mismatch'
}
tar.exe -xjf $mbedArchive -C $mbedRoot
if ($LASTEXITCODE -ne 0) { throw 'Mbed TLS extraction failed' }
$env:ADAPTIVE_LORA_MBEDTLS_DIR = Join-Path $mbedRoot 'mbedtls-3.6.6'
```

## Fault and misuse tests

| Case | Test |
|---|---|
| Malformed or truncated frames | `test_beacon_frame_v9` with fixed wire bytes and refusals, `test_fuzz`, `fuzz_envelope`, `fuzz_span_beacon` and `fuzz_span_data`. `test_frame_codec` and `fuzz_frame_codec` cover the wire-v7 baseline. |
| Altered, replayed or foreign packets | `test_wire_v9_security`, `test_fuzz`, `fuzz_envelope` |
| Corrupt records and credentials | `test_config_store`, `test_role_config`, `fuzz_role_record`, `fuzz_console`, `fuzz_credentials` |
| Clock and sequence wrap | `test_recovery`, `test_delivery` |
| Session, boot and ACK checks | `test_wire_v9_security`, `test_wire_v9_pair`, `test_wire_v9_span` |
| Interrupted writes, power loss, radio stalls | `test_recovery`, `test_delivery`, `test_fault_injection` |
| Airtime limit reached | `test_airtime_accountant`, `test_radio_driver`, `test_secure_link` |
| Lost Beacons, clocks that differ and resets with the complete runtime | `test_virtual_bench` |
| Queue rules | `test_model_check` runs every sequence of up to seven operations over the production span queue and port. It checks the configured bounds, token outcomes and atomic storage in six configurations |
| Slot table and calendar bounds | `test_beacon_frame_v9`, `test_wire_v9_span`, `test_schedule_replay` for Adaptive Mode tables from a v11 Gateway log |

## Fixed versions

| Item | Where | Update |
|---|---|---|
| Actions | Commit SHA in each workflow | Monthly Dependabot pull request. Read the release notes. |
| Runner and Python | `ubuntu-24.04`, 3.11 | All workflows in one pull request |
| Python packages, PlatformIO 6.2.0 | `.in` files and hashed `.txt` locks in `tools/ci/` | Edit `NAME.in`, run `python tools/ci/pin_requirements.py tools/ci/NAME.in`, update THIRD_PARTY |
| ESP32 platform, RadioLib, Unity, native platform | `platformio.ini` | Firmware change with an ADR |
| Mbed TLS 3.6.6 | [`fetch_mbedtls.sh`](../../tools/ci/fetch_mbedtls.sh) | SHA-256 of the upstream release |
| gitleaks, actionlint | `ci.yml` | SHA-256 of the upstream release |

### Weekly lock refresh

The job regenerates both locks and queries OSV. If a lock changed, it opens or
updates one pull request from `automation/python-lock-refresh` and starts CI
on that branch. It never merges.

1. Review each changed version and the OSV output in the pull request.
2. If a new release removes an excepted advisory, delete its entry in
   [`osv_exceptions.json`](../../tools/ci/osv_exceptions.json) on the same
   branch with a normal commit. A stale entry fails CI.
3. Merge after CI passed for the last commit. Keep the branch.

An exception names one advisory, one package and one exact version, with a
reason, the date it was added and a review date at most 30 days later, both in
UTC. An expired, malformed or unused entry fails the check (ADR-107).

## Release

1. Set the version, date the changelog and merge
   ([route](../agents/README.md#make-a-release)). The owner decides on a
   release.
2. Check that main CI and nightly passed for the exact commit:
   `sh tools/ci/release_evidence.sh OWNER/REPOSITORY FULL_COMMIT_SHA`. If
   nightly has not run for it, start it by hand while `main` points to it.
3. Push the tag `v` plus `VERSION`, for example `v0.3.0-alpha.1`, on that
   commit of `main`. The workflow refuses another tag name and repeats step 2.

The prerelease holds the default image (`firmware.bin`, `bootloader.bin`,
`partitions.bin`, `firmware.elf`), `release-manifest.json`, the CycloneDX file
`sbom.cdx.json`, `partitions.csv`, `THIRD_PARTY.md`, `LICENSE`, `NOTICE`, `DEPLOY.md` and
`SHA256SUMS`. Check its origin with
`gh attestation verify firmware.bin --repo OWNER/REPOSITORY`. A release never
marks a hardware check as passed.

## Owner settings

These repository settings are not enabled by an agent. Their state is item H23
in [STATE](../agents/STATE.md#open-work).

- Required checks for `main`: `Python tools and documents`, the four
  `Native tests` jobs, the three `Native tests with ASan and UBSan` jobs,
  `Coverage-guided fuzzing (60 s per target)`, the five `Firmware` jobs,
  `Static analysis and workflow lint`, `Secret scan of the history` and
  `Known vulnerabilities in locked packages`.
- Dependency graph on, then the repository variable `DEPENDENCY_GRAPH` set to
  `enabled`, then `Dependency review` as a required check.
- **Settings → Actions → General → Allow GitHub Actions to create and approve
  pull requests**, for the lock refresh. GitHub may hold the runs of that pull
  request until somebody approves them.

## Limits

The OSV query covers the locked Python packages. RadioLib, the Arduino core,
ESP-IDF and the toolchain are listed in THIRD_PARTY and not scanned for
advisories.
