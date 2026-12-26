# Repository map

Which files hold each part and which tests cover it.

## Top level

| Path | Contents |
|---|---|
| `AGENTS.md`, `CLAUDE.md` | The rules. `CLAUDE.md` imports `AGENTS.md`. |
| `README.md`, `README.zh-CN.md` | Method summary, algorithms and links |
| `VERSION`, `platformio.ini`, `partitions.csv` | Release, build environments with pinned libraries, flash layout |
| `include/`, `src/` | Firmware constants and source |
| `test/` | Unity suites, `test/support/` with fakes and the simulated network |
| `tools/` | Models, provisioning, capture, checks and their Python tests |
| `docs/en/`, `docs/zh-CN/` | English pages and the Chinese operator pages. The records and [ASSURANCE](../en/ASSURANCE.md) are English only. |
| `docs/research/`, `docs/references/` | Research report, reproduction, claims, figures, paper sources |
| `docs/agents/` | This guide, English only |
| `logs/` | Output that a page, claim or test uses. [Index](../../logs/README.md) |
| `.github/` | Workflows, action updates, pull request form. [CI](../en/CI.md) |

## Firmware

| Path | Responsibility |
|---|---|
| `src/main.cpp` | Arduino `setup` and `loop`, nothing else |
| `src/app/esp32_firmware.h` | Owns the storage, radio and display adapters and the entropy source |
| `src/app/firmware_runtime.*` | Configuration load, radio start, watchdog, role, console, status lines |
| `src/app/multiclient_link.*` | Gateway and Client state machines, group choice, link-sample logs |
| `src/app/adr_policy.*` | DATA SF policy: delivery window, EWMA and Kalman rules, trials, receipts |
| `src/app/secure_link.*` | Credential load, signatures, Request tags, DATA encryption, retry cache |
| `src/app/payload_port.h`, `payload_queue.*`, `record_filter.*` | One pending sample, the bounded queue and its policies, duplicate suppression on the Gateway |
| `src/app/flash_record_store.*`, `esp32_delivery_flash.h` | The Client FIFO in the `alora_fifo` partition |
| `src/app/restart_guard.*`, `radio_supervisor.*`, `health_report.*` | Restart hold, bounded radio restarts, `HEALTH` line |
| `src/app/nvs_config_store.*`, `preferences_config_storage.*`, `provisioning_console.*` | Role record in `alora_nvs`, serial commands |
| `src/common/protocol/` | Codec, airtime, calendar, both group selectors, v7 constants and crypto calls |
| `src/common/radio/` | `RadioDriver`, `AirtimeAccountant`, the SX1262 adapter and its interfaces |
| `src/common/config/` | Role record validation and the regional RF checks |
| `src/common/diagnostics/` | Serial logger and OLED display |
| `include/radio_config.h`, `board_profile.h`, `regional_profiles.h` | Modulation, board facts, regional limits |
| `include/lora_airtime.h`, `project_config.h` | Time on air; version, schema, limits and build options |

## Tests

The `native` environment builds every production source in `src/common/`
and `src/app/` with the host shims of `test/support/platform/`.

| Suite | Covers |
|---|---|
| `test_role_config`, `test_config_store`, `test_provisioning_console` | Role record schemas 1 to 3, ranges, fixed test vectors, NVS readback, partition label, console parser |
| `test_radio_driver`, `test_sx1262_adapter`, `test_airtime` | Radio state and deadlines, the adapter, time on air |
| `test_rotation`, `test_scheduler` | Registry, calendar, both selectors, bound on the poll gap |
| `test_adr_policy` | SF policy and its build options |
| `test_secure_link` | Crypto vectors, envelope, sessions, timing budget, log secrecy, long-run tests up to 128 Clients |
| `test_delivery`, `test_application_output`, `test_model_check` | Delivery stages, queue, flash FIFO, record output, every queue sequence up to depth 7 |
| `test_runtime`, `test_display`, `test_serial_logger` | Provisioning, status lines, OLED, whole-line log drops |
| `test_recovery`, `test_fault_injection` | Restart hold, radio restarts, outages, replays, resets, stress |
| `test_frame_codec`, `test_fuzz` | Fixed wire bytes, every refusal class, seeded fuzzing of all parsers |
| `test_bench_acceptance` | Host fixture for the serial capture that `tools/bench_acceptance.py` scores |
| `test_experiments` | `HOST_SM` experiments. Six scenarios with `ADAPTIVE_LORA_HOST_EXPERIMENTS=1`, a short check run without. |

`test/support/` belongs to all suites: `fake_radio_transport.h`,
`fake_radio_hardware.h` and `fake_config_storage.h` (fakes),
`soak_network.h` (shared channel with 128 Clients), `link_pair.h` and
`fault_storage.h` (injected faults), `rf_test_site.h` (regional profile of
the fixtures). A change there needs every suite that includes the file.

## Host tools

A test named `test_<tool>.py` covers the tool unless the table says
otherwise.

| Tool | Purpose |
|---|---|
| `check_consistency.py` | Documents, records and tool limits against the source |
| `test_architecture.py`, `test_research_sync.py` | Module layers; the published selector equations against the code |
| `model_multiclient.py`, `lora_airtime.py` | Frame budget and sweeps; independent airtime reference |
| `radiolib_airtime_crosscheck.py` | RadioLib's airtime formula, called by `test_lora_airtime.py` |
| `adr_sim.*`, `adr_shadow.py`, `secure_rotation_model.*` | `MODEL` runs of the SF policy, offline evaluation of Gateway logs |
| `freshness_model.*`, `freshness_analysis.py`, `scheduler_comparison.py` | `MODEL` grid of both modes, its statistics (no test), closed forms |
| `experiments/` | Preregistered sweeps, statistics, replay of archived runs and the claim table. [Guide](../research/EXPERIMENTS.md), [engine](../../tools/experiments/engine/README.md). Tests: `test_experiment_*.py`. |
| `figures/` | Project figures. `python -m tools.figures.draw --check` compares them with the code. |
| `secure_provision.py`, `install_secure_nvs.py`, `profiles/` | Credentials, NVS images and checked installation. `test_secure_provision.py` covers both. |
| `regional_profiles.py` | Regional limits with their sources |
| `capture_bench.py`, `capture_join.py`, `bench_acceptance.py`, `app_ingest.py` | Serial capture, one row per Client and frame, scoring of a bench run, import of application records |
| `reproducible_build.py`, `native_secure_crypto.py`, `stack_report.py` | Build hooks and stack summary |
| `ci/` | Pins, budget, release files, OSV query, cppcheck, fuzz targets. `test_ci_tools.py`. |

## Sources of truth

Change a fact at its source, then its copies in the same change.

| Fact | Source | Copies |
|---|---|---|
| Firmware version | `VERSION`, `include/project_config.h` | READMEs, `AGENTS.md`, ASSURANCE, setup guides, STATE |
| Wire version, schedule revision, calendar | `secure_wire.h`, `multiclient_protocol.h` in `src/common/protocol/` | Protocol page, setup guides, [FIRMWARE](FIRMWARE.md) |
| Flash layout | `partitions.csv`, `include/project_config.h` | `tools/secure_provision.py`, setup guides |
| Build options | `ADAPTIVE_LORA_*` in `src/` and `include/` | [Configuration](../en/CONFIGURATION.md), both languages |
| Modulation and board limits | `include/radio_config.h`, `include/board_profile.h` | Protocol page, configuration, `tools/regional_profiles.py` |
| Role record | `src/common/config/device_config.*` | Configuration, `tools/secure_provision.py` |
| Regional limits | `include/regional_profiles.h`, `tools/regional_profiles.py` | [RF profiles](../en/RF_PROFILES.md) |
| SF policy parameters | `src/app/adr_policy.h` (`kAdrParams`) | Protocol page, SF recovery listing |
| Selector equations | `src/common/protocol/freshness_scheduler.*` | Research report, Algorithm 1, its LaTeX source |
| Capacity tables | `tools/model_multiclient.py` | Protocol page, both languages |
| Results | `logs/` | Research report, claims, [ASSURANCE](../en/ASSURANCE.md) |
| Threats and residual risks | [Threat model](../en/THREAT_MODEL.md) | ASSURANCE |
| Record numbers | BUILD_MEMORY, ERROR_LOG, DECISIONS | [STATE](STATE.md) |
| Open work | [STATE](STATE.md#open-work) | none |
