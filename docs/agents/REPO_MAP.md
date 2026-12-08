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
| `VERSION`, `PROTOCOL_VERSION` | Firmware release and the v1 HELLO/ACK wire version |
| `platformio.ini` | Firmware and native test environments, pinned RadioLib |
| `include/` | Board pins, PHY settings, project constants, the bench roster |
| `src/` | Firmware. Pure protocol code and role state machines are host-testable. |
| `test/` | Unity suites and the fakes, host platform shims and soak harness |
| `tools/` | Host models, capture, provisioning, the consistency checker and their tests |
| `docs/en/`, `docs/zh-CN/` | Canonical English pages and the Chinese companion |
| `docs/agents/` | This guide. English only. |
| `docs/research/`, `docs/references/` | Research map, figures, figure sources and paper notes |
| `logs/` | Saved build, test and capture output by iteration. [Index](../../logs/README.md) |
| `CHANGELOG.md`, `THIRD_PARTY.md`, `LICENSE` | Release notes, third-party terms, GPL-3.0-only |
| `.github/pull_request_template.md` | Pull request fields that match the final report |

## Firmware source

| Path | Responsibility |
|---|---|
| `src/main.cpp` | Arduino `setup` and `loop` delegate only |
| `src/app/esp32_firmware.h` | Owns the NVS and SX1262 adapters, display and entropy source |
| `src/app/firmware_runtime.*` | Configuration load, radio start, role selection, console, display gating, status lines |
| `src/app/multiclient_link.*` | v3 and v5–v7 Gateway and Client state machines, ADR bookkeeping, link-sample logs |
| `src/app/adr_policy.*` | Pure DATA SF policy: delivery window, EWMA and Kalman rules, trials, receipts |
| `src/app/secure_link.*` | v7 credential load, signatures, Request tags, DATA encryption, retry cache |
| `src/app/scheduled_link.*` | v2 one-Client TDMA comparison |
| `src/app/payload_port.h` | Application payload API: one pending sample, synchronous receive callback |
| `src/app/nvs_config_store.*`, `preferences_config_storage.*`, `config_storage.h` | Role record load, save and readback through the NVS seam |
| `src/app/provisioning_console.*` | Bounded serial command parser |
| `src/gateway/`, `src/client/` | v1 HELLO/ACK roles |
| `src/common/protocol/` | Codecs, airtime, slot calendar, admission, rotation selector, v7 wire constants and crypto calls |
| `src/common/radio/` | `RadioDriver` state and deadline policy, `Sx1262Hardware` adapter, transport and hardware seams |
| `src/common/config/` | `DeviceConfig` validation and the 24-byte NVS blob |
| `src/common/diagnostics/` | Serial logger, OLED status display and its snapshot |
| `include/radio_config.h` | PHY: frequency, bandwidth, SFs, coding rate, power, OCP, TCXO, regulator |
| `include/board_pins.h` | SX1262 SPI and control pins |
| `include/project_config.h` | Firmware version, schema, intervals, timeouts, frame and packet limits |
| `include/research_roster.h` | v5 bench roster, payload ceiling and the rotating registry size |

## Tests

Each environment builds the production sources named in
`platformio.ini` with host shims from `test/support/platform/`.

| Environment | Suites | Covers |
|---|---|---|
| `native` | `test_frame_codec`, `test_sequence_tracker`, `test_role_config`, `test_config_store`, `test_provisioning_console`, `test_serial_logger`, `test_radio_driver`, `test_sx1262_adapter`, `test_app_integration`, `test_firmware_runtime`, `test_runtime_reliability`, `test_oled_telemetry`, `test_scheduled_link`, `test_multiclient_link` | v1 and v2 roles, codecs, NVS, console, logger, driver, adapter, runtime and display |
| `native_multiclient` | `test_multiclient_runtime` | v3 runtime with the real driver |
| `native_adaptive` | `test_adaptive_link` | v5 ADR policy, mixed SF, faults and the eight-Client soak |
| `native_rotating` | `test_rotating_link` | v6 selector, group wait, and soaks up to the full 128-Client registry |
| `native_secure` | `test_secure_link` | v7 crypto vectors, envelope, provisioning, timing budget and soaks up to 128 Clients |

| Support file | Role |
|---|---|
| `test/support/fake_radio_transport.h` | One-packet half-duplex fake at the `RadioTransport` seam |
| `test/support/fake_radio_hardware.h` | Fake `RadioHardware` for driver tests |
| `test/support/fake_config_storage.h` | Fake NVS for configuration tests |
| `test/support/soak_network.h` | Seeded shared-channel soak over the production state machines |
| `test/support/platform/` | Host versions of Arduino, RadioLib, ESP-IDF and Mbed TLS headers. Never built into firmware. |

## Host tools

| Tool | Purpose | Test |
|---|---|---|
| `check_consistency.py` | Pins current facts in documents to the source, links, SPDX lines and this guide's ledger | `test_check_consistency.py` |
| `model_multiclient.py` | v3 and v5 calendars, v6 and v7 sweeps, the v7 frame budget | `test_model_multiclient.py` |
| `tdma_feasibility.py` | Older host-only airtime grid | `test_tdma_feasibility.py` |
| `adr_sim.py` + `adr_sim_driver.cpp` | One-Client ADR experiment with the production policy | `test_adr_sim.py` |
| `secure_rotation_model.py` + `.cpp` | 128-Client v7 rotation experiment with the production selector and policy | Run by hand, outputs in `logs/test/` |
| `adr_shadow.py` | Offline SF evaluation from Gateway logs | `test_adr_shadow.py` |
| `capture_bench.py` | Records a Gateway and up to eight Client ports with timestamps and hashes | `test_capture_bench.py` |
| `secure_provision.py` | Offline v7 credential and NVS image generation | `test_secure_provision.py` |
| `install_secure_nvs.py` | Checked installation of one v7 NVS image on an empty board | `test_secure_provision.py` |
| `reproducible_build.py` | Pins `SOURCE_DATE_EPOCH` for firmware builds | `test_reproducible_build.py` |
| `native_secure_crypto.py` | Adds the Mbed TLS sources to `native_secure` | Used by the build |
| `reproduce_boot_id_liveness.py` | Iteration 011 boot-ID instrumentation, historical | — |

## Sources of truth

Change a fact at its source, then update the copies in the same change.

| Fact | Source | Copies |
|---|---|---|
| Firmware version | `VERSION`, `include/project_config.h` | READMEs, PROGRESS, AGENTS.md, setup guides, [STATE](STATE.md) |
| v1 wire version | `PROTOCOL_VERSION` | `include/project_config.h` |
| Wire versions 2–7 | Protocol headers, `platformio.ini` | PROGRESS comparison table, [firmware rules](FIRMWARE.md#build-profiles) |
| PHY settings | `include/radio_config.h` | AGENTS.md, firmware rules, protocol page |
| Radio pins | `include/board_pins.h` | Protocol page, board reference |
| Timing constants | `multiclient_protocol.h`, `secure_wire.h`, `project_config.h` | Protocol page, firmware rules |
| ADR parameters | `src/app/adr_policy.h` (`kAdrParams`) | Protocol page SF policy table, Algorithm 3 |
| Registry size | `platformio.ini` (v6), the provisioned credentials (v7) | Setup guides, protocol page |
| Capacity tables | Native test output (`-v`), `tools/model_multiclient.py` | Protocol pages |
| Build and test results | `logs/`, BUILD_MEMORY | PROGRESS current-state table |
| Iteration, ERR and ADR numbers | BUILD_MEMORY, ERROR_LOG, DECISIONS | [STATE](STATE.md) |
| Decisions | DECISIONS, English and Chinese | — |
| Faults and status | ERROR_LOG | — |
| Operator procedure | Setup guides, English and Chinese | README summaries |
| Open work | [Backlog](BACKLOG.md) | PROGRESS research plan, STATE next steps |

`python tools/check_consistency.py` checks part of this: the version and
default build in the current documents, approved constants, the
provisioning and upload commands in both setup guides, capacity rows
against the model, shared equations, figures, relative links and anchors
in the current pages, the build environments named in this guide, the
[STATE](STATE.md) ledger and the reading order. It does not check prose.

Next: your role card in [roles/](README.md#roles).
