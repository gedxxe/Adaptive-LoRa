# Repository map

Step 4 of the [reading order](README.md#reading-order). Where each part
of the work lives, which tests cover it and which file is the source of
each fact. Use it to find the boundary of a change before opening source
files.

## Top level

| Path | Contents |
|---|---|
| `AGENTS.md`, `CLAUDE.md` | The engineering contract. `CLAUDE.md` imports `AGENTS.md`. |
| `README.md`, `README.zh-CN.md` | Research topic, method summary, algorithms and links |
| `VERSION` | Firmware release |
| `platformio.ini` | The firmware environment, the native test environment and pinned RadioLib |
| `partitions.csv` | 8 MB flash layout with dedicated `alora_nvs` and `alora_fifo` partitions |
| `include/` | Board profile, modulation and RF defaults, project constants, resource limits and build options |
| `src/` | Firmware. Pure protocol code and role state machines are host-testable. |
| `test/` | Unity suites and the fakes, host platform shims and soak harness |
| `tools/` | Host models, capture, provisioning, the consistency checker and their tests |
| `docs/en/`, `docs/zh-CN/` | Canonical English pages and the Chinese companion. The records and the [assurance page](../en/ASSURANCE.md) are English only. |
| `docs/agents/` | This guide. English only. |
| `docs/research/`, `docs/references/` | Research map, figures, figure sources and paper notes |
| `logs/` | Saved build, test and capture output by iteration. [Index](../../logs/README.md) |
| `CHANGELOG.md`, `THIRD_PARTY.md`, `LICENSE` | Release notes, third-party terms, GPL-3.0-only |
| `SECURITY.md` | Supported versions, vulnerability reporting and the dependency security inventory |
| `.github/pull_request_template.md` | Pull request fields that match the final report |
| `.github/workflows/`, `.github/dependabot.yml` | CI, nightly and release workflows and the monthly action pin updates ([CI](../en/CI.md)) |

## Firmware source

| Path | Responsibility |
|---|---|
| `src/main.cpp` | Arduino `setup` and `loop` delegate only |
| `src/app/esp32_firmware.h` | Owns the NVS and SX1262 adapters, display and entropy source |
| `src/app/firmware_runtime.*` | Configuration load, radio start, loop watchdog, role selection, console, display gating, status lines |
| `src/app/multiclient_link.*` | Gateway and Client state machines, group selection rule and position history, ADR bookkeeping, link-sample logs |
| `src/app/adr_policy.*` | Pure DATA SF policy: delivery window, EWMA and Kalman rules, trials, receipts, SF build options |
| `src/app/payload_queue.*`, `record_filter.*` | Bounded application queue with latest-value, ordered and store-and-forward policies; record-level duplicate suppression on the Gateway |
| `src/app/flash_record_store.*`, `esp32_delivery_flash.h` | Snapshot journal for the managed Client FIFO and saved delivery mode. The SDK adapter checks the partition's address, size and encryption state |
| `src/app/restart_guard.*`, `radio_supervisor.*`, `health_report.*` | Reset history in `alora_rst` and the restart hold, bounded radio restarts, the `HEALTH` line and node states |
| `src/app/secure_link.*` | Credential load, signatures, Request tags, DATA encryption, retry cache |
| `src/app/payload_port.h` | Application payload API: one pending sample that its queue may replace until a Request commits it, synchronous receive callback |
| `src/app/nvs_config_store.*`, `preferences_config_storage.*`, `config_storage.h` | Role record load, save and readback through the NVS seam, in the `alora_nvs` partition |
| `src/app/provisioning_console.*` | Bounded serial command parser |
| `src/common/protocol/` | Codec, airtime, slot calendar, admission, rotation and freshness selectors, v7 wire constants and crypto calls |
| `src/common/radio/` | `RadioDriver` state and deadline policy, the `AirtimeAccountant` before every SET_TX, `Sx1262Hardware` adapter, transport and hardware seams |
| `src/common/config/` | `DeviceConfig` validation, the role record codec and `rf_compliance.*`, the regional profile checks |
| `src/common/diagnostics/` | Serial logger, OLED status display and its snapshot |
| `include/radio_config.h` | Modulation: bandwidth, SFs, coding rate, preamble, sync word; defaults of the provisioned frequency and TX power |
| `include/board_profile.h` | Board profile: SX1262 pins, SPI clock, TCXO, regulator, PA OCP, RF band and TX power limits |
| `include/regional_profiles.h` | Versioned regional RF profiles: band, channel width, EIRP and conducted power per role, duty cycle, dwell, evidence |
| `include/lora_airtime.h` | LoRa time on air for the SX1262 parameter space |
| `include/project_config.h` | Firmware version, schema, NVS partition, intervals, timeouts, packet limit, payload ceiling, synthetic sample size, loop watchdog option |

## Tests

The `native` environment builds every production source in `src/common/`
and `src/app/` with host shims from `test/support/platform/`. Since
iteration 052 that includes the Arduino `Preferences` adapter, built
against a host stand-in that records each partition label.

| Suite | Covers |
|---|---|
| `test_role_config`, `test_config_store`, `test_provisioning_console` | Role record schema 3 and legacy schema 1 and 2 reads, every field's range, golden vectors shared with the provisioning tool, a seeded round-trip property, NVS readback, the `alora_nvs` partition label of the `Preferences` adapter and the console parser |
| `test_serial_logger` | Bounded log queue and whole-line drops |
| `test_radio_driver`, `test_sx1262_adapter` | Radio state, deadlines, IRQ handling and the SX1262 adapter |
| `test_adr_policy` | SF policy rules, trials, receipts and the SF build options |
| `test_rotation` | Registry IDs, the group selector, every payload ceiling from 1 to 64 B at each DATA SF, the Request SF flag and per-position Request calendar |
| `test_scheduler` | Freshness selector invariants over random inputs, estimator behavior, the saturation guard, the revisit bound, round-robin under homogeneous demand, revision 4 roster acceptance, and both rules end to end over the production state machines |
| `test_experiments` | HOST_SM experiments over the production state machines with independent oracles: an invariant smoke by default, six scenarios (mixed reporting, control-plane loss, DATA loss, restarts, timing uncertainty, blockage) with `ADAPTIVE_LORA_HOST_EXPERIMENTS=1` |
| `test_runtime` | Provisioning, status lines, config save, serial budget, reboot and display gating |
| `test_display` | OLED pages and bus failure handling |
| `test_secure_link` | Crypto vectors, envelope, provisioning, timing budget, log secrecy, ADR integration and soaks up to 128 Clients |
| `test_airtime` | The airtime engine over the parameter grid, properties and boundaries |
| `test_delivery` | Delivery stages, queue policies, record filtering, flash snapshot faults and compatibility |
| `test_application_output` | Bounded ALORA1 output, backpressure, and a two-Client native fixture with retries and resets |
| `test_fuzz` | Seeded, structure-aware fuzzing of the frame codec, roster and plan readers, the v7 envelope, the role record, the console and the credential loader |
| `test_frame_codec` | Golden wire v7 bytes written by hand, every truncation and the refusal class of each header and payload fault (ported from `v0.2.0-alpha.7`) |
| `test_model_check` | Bounded exhaustive exploration of the production `PayloadQueue` and `PayloadPort` over every operation sequence up to depth 7, with contract invariants |
| `test_recovery` | Reset history under storage faults, radio restart bounds, the restart hold and wrap points |
| `test_fault_injection` | Gateway outage, unreachable Clients, radio stalls, jamming, late events, replays, Beacon replays against the lattice, resets, brownouts and a seeded stress run |

| Support file | Role |
|---|---|
| `test/support/fake_radio_transport.h` | One-packet half-duplex fake at the `RadioTransport` seam |
| `test/support/fake_radio_hardware.h` | Fake `RadioHardware` for driver tests |
| `test/support/fake_config_storage.h` | Fake NVS for configuration tests |
| `test/support/soak_network.h` | Seeded shared-channel soak over the production state machines; checks the Beacon lattice and each Request's SF |
| `test/support/link_pair.h`, `fault_storage.h` | Two-node link with injected drops, duplicates and delays; storage that cuts or corrupts writes |
| `test/support/rf_test_site.h` | The test installation that gives fixture records a regional profile |
| `test/support/platform/` | Host versions of Arduino, `Preferences`, RadioLib, ESP-IDF and Mbed TLS headers. Never built into firmware. |

## Host tools

| Tool | Purpose | Test |
|---|---|---|
| `check_consistency.py` | Pins current facts in documents to the source, the provisioning tool's limits to the headers, links, SPDX lines and this guide's ledger | `test_check_consistency.py` |
| `test_architecture.py` | Checks the module layers, the absence of cycles and where SDK headers may appear | Itself |
| `model_multiclient.py` | The v7 frame budget by term and the rotation sweeps | `test_model_multiclient.py` |
| `adr_sim.py` + `adr_sim_driver.cpp` | One-Client ADR experiment with the production policy | `test_adr_sim.py` |
| `secure_rotation_model.py` + `.cpp` | 128-Client rotation experiment with the production selector, policy and SF options | Run by hand, outputs in `logs/test/` |
| `freshness_model.py` + `.cpp` | Frame-level experiment of the group selection rules and their ablations with the production selectors, calendar and airtime accountant | `test_freshness_model.py` for the statistics and one archived row under the duty limit; the grid runs by hand, outputs in `logs/test/` |
| `freshness_analysis.py` | Every number the freshness scheduling page quotes, from a raw grid | Run by hand on `logs/test/iteration-058-freshness-final-raw.csv` |
| `scheduler_comparison.py` | Closed forms of ROTATION and FRESHNESS against the archived grid, and the plot data of the [comparison figures](../research/SCHEDULER_COMPARISON.md). `--check` compares the data file | `test_scheduler_comparison.py` |
| `experiments/engine/` | MODEL experiment engine `lora_experiment`: SF and access policies over the production selectors, SF rules, calendar and airtime accountant, with seeded channel, workload and fault processes ([contract](../research/experiments/CONTRACT.md)) | `test_experiment_engine.py` |
| `experiments/runner.py`, `config.py`, `stats.py`, `plots.py`, `claims.py`, `configs/` | Resumable preregistered sweeps with manifests, paired statistics, figures and the claim-to-evidence matrix ([guide](../research/EXPERIMENTS.md)) | `test_experiment_framework.py` |
| `experiments/replay.py` | Archives a finished sweep as compressed evidence, or unpacks recorded evidence for the summary and figures | `test_experiment_replay.py` |
| `figures/ieee.py`, `draw.py`, `references.py` | Drawing helper and the project figures: `python -m tools.figures.draw`, `--check` compares the files with the code | `test_figures.py` |
| `experiments/contrasts.py`, `experiments/summarize.py` | Paired contrasts between any two policies of a finished sweep, and every number of the results page | Run by hand; the summary is in `logs/test/` |
| `experiments/host/parse_hostexp.py` | `HOSTEXP` lines of `test_experiments` to CSV with paired intervals | `test_experiment_host.py` |
| `test_research_sync.py` | The freshness constants of the research page and Algorithm 1 against the source | Itself |
| `adr_shadow.py` | Offline SF evaluation from Gateway logs | `test_adr_shadow.py` |
| `lora_airtime.py` | Independent rational airtime reference tied to the firmware engine | `test_lora_airtime.py` |
| `radiolib_airtime_crosscheck.py` | Compiles RadioLib's SX126x airtime formula for comparison | Run by hand, output in `logs/test/` |
| `regional_profiles.py` | The regional profile table with the source of every limit | Checker comparison |
| `stack_report.py` | Summarizes `-fstack-usage` output | `test_stack_report.py` |
| `capture_bench.py` | Records a Gateway and up to eight Client ports with timestamps and hashes | `test_capture_bench.py` |
| `capture_join.py` | Joins one capture into one CSV row per Client per Gateway frame | `test_capture_join.py` |
| `secure_provision.py` | Offline credential and NVS image generation, from options or a deployment profile in `profiles/`, with `generation.json` | `test_secure_provision.py` |
| `install_secure_nvs.py` | Checked installation into `alora_nvs`, migration from the default `nvs`, replacement, generation lineage and revocation checks | `test_secure_provision.py` |
| `reproducible_build.py` | Pins `SOURCE_DATE_EPOCH` for firmware builds | `test_reproducible_build.py` |
| `native_secure_crypto.py` | Adds the Mbed TLS sources to `native`; `ADAPTIVE_LORA_SANITIZE=1` adds ASan and UBSan | Used by the build |
| `ci/inventory.py` | Pin policy (action SHAs, exact library versions, hash locks) and THIRD_PARTY against the pins and a build's resolved packages | `test_ci_tools.py` |
| `ci/firmware_report.py`, `ci/size_budget.json` | RAM, flash and image budget of a firmware build, output hashes and resolved packages | `test_ci_tools.py` |
| `ci/release_manifest.py` | Release directory: images, manifest, CycloneDX SBOM, checksums, deployment notes | `test_ci_tools.py` |
| `ci/pin_requirements.py`, `ci/*.in`, `ci/*.txt` | Hash-pinned Python locks for the CI runner | `test_ci_tools.py` |
| `ci/osv_check.py` | OSV advisory query for every locked Python package | `test_ci_tools.py` |
| `ci/fetch_mbedtls.sh`, `ci/cppcheck.sh`, `ci/reproducible_build.sh` | Pinned Mbed TLS download, cppcheck gate, two clean builds compared | Run by CI |
| `ci/fuzz/` | libFuzzer targets for the frame codec, role record and console, seed writer, replay driver, build and run scripts | Run by CI |

## Sources of truth

Change a fact at its source, then update the copies in the same change.

| Fact | Source | Copies |
|---|---|---|
| Firmware version | `VERSION`, `include/project_config.h` | READMEs, PROGRESS, AGENTS.md, setup guides, [STATE](STATE.md) |
| Wire version and schedule revision | `src/common/protocol/secure_wire.h`, `multiclient_protocol.h` | PROGRESS, setup guides, [firmware rules](FIRMWARE.md#build-profiles) |
| Flash layout | `partitions.csv`, `include/project_config.h` (`kNvsPartition`) | `tools/secure_provision.py`, setup guides, protocol page |
| Build options | `include/project_config.h`, `src/app/adr_policy.h`, `src/app/firmware_runtime.cpp` | [Build options](../en/BUILD_OPTIONS.md) |
| Modulation and RF defaults | `include/radio_config.h` | AGENTS.md, firmware rules, protocol page, [configuration](../en/CONFIGURATION.md) |
| Board profile: pins, band, TX power limits | `include/board_profile.h` | Protocol page, configuration page, `tools/secure_provision.py` |
| Role record fields, ranges and defaults | `src/common/config/device_config.*` | Configuration page, `tools/secure_provision.py`, console help |
| Timing constants | `multiclient_protocol.h`, `secure_wire.h`, `project_config.h` | Protocol page, firmware rules |
| ADR parameters | `src/app/adr_policy.h` (`kAdrParams`) | Protocol page SF policy table, Algorithm 3 |
| Registry size | The provisioned credentials | Setup guides, protocol page |
| Capacity tables | Native test output (`-v`), `tools/model_multiclient.py` | Protocol pages |
| Build and test results | `logs/`, BUILD_MEMORY | PROGRESS current-state table |
| Requirement traceability, failure modes, readiness and technical debt | [ASSURANCE](../en/ASSURANCE.md) | PROGRESS claims table, [backlog](BACKLOG.md) |
| Threats, security requirements SR1–SR15, residual risks, platform security state | [Threat model](../en/THREAT_MODEL.md) | ASSURANCE, secure deployment checklist |
| Dependency versions | `platformio.ini`, the installed packages | [SECURITY.md](../../SECURITY.md) inventory |
| Regional RF limits and their sources | `include/regional_profiles.h`, `tools/regional_profiles.py` | [RF profiles](../en/RF_PROFILES.md) |
| Delivery stages, operating limits, health and recovery | `src/app/` reliability modules | [Operations](../en/OPERATIONS.md) |
| Iteration, ERR and ADR numbers | BUILD_MEMORY, ERROR_LOG, DECISIONS | [STATE](STATE.md) |
| Decisions | DECISIONS, English and Chinese | — |
| Faults and status | ERROR_LOG | — |
| Operator procedure | Setup guides, English and Chinese | README summaries |
| Open work | [Backlog](BACKLOG.md) | PROGRESS research plan, STATE next steps |

`python tools/check_consistency.py` checks part of this: the version and
firmware environment in the current documents, the flash layout, approved
constants, the build options named in source and in the build options
page, the flash and provisioning commands in both setup guides, capacity
rows against the model, shared equations, figures, relative links and
anchors in the current pages, the build environments named in this guide,
the [STATE](STATE.md) ledger and the reading order. It does not check
prose.

Next: your role card in [roles/](README.md#roles).
