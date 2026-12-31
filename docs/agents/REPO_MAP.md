# Repository map

| Path | Contents |
|---|---|
| `VERSION`, `platformio.ini`, `partitions.csv` | Release, build environments, flash layout |
| `LICENSE`, `NOTICE`, `THIRD_PARTY.md` | License, copyright line with attribution terms, terms of dependencies |
| `REPRODUCE.md` | How to repeat the results of the paper |
| `CITATION.cff`, `CITATION.bib`, `CITATION.ris` | Citation data |
| `docs/` | `agents/`, `en/` with the records, `zh-CN/` for operators, `research/`, `references/` |
| `logs/` | Output that a page, claim or test uses. [Index](../../logs/README.md) |
| `.github/` | [Workflows](../en/CI.md), pull request form |

## Firmware

| Path | Responsibility |
|---|---|
| `src/main.cpp` | Arduino `setup` and `loop` |
| `src/app/esp32_firmware.h` | Owns the storage, radio and display adapters and the entropy source |
| `src/app/firmware_runtime.*` | Configuration load, radio start, watchdog, role, console, status lines |
| `src/app/multiclient_link.*` | Gateway and Client state machines, slot selection, pacing and `V11_*` events |
| `src/app/secure_link.*` | Credential load, Beacon signatures, session and boot numbers, DATA encryption, ACK matching |
| `src/app/payload_port.h`, `payload_queue.*`, `record_filter.*` | Port between queue and link, the bounded queue, duplicate suppression on the Gateway |
| `src/app/flash_record_store.*`, `esp32_delivery_flash.h` | The Client queue in `alora_fifo` |
| `src/app/restart_guard.*`, `radio_supervisor.*`, `health_report.*` | Restart hold, bounded radio restarts, `HEALTH` line |
| `src/app/application_record_output.*` | Optional `ALORA1` record output of the Gateway |
| `src/app/nvs_config_store.*`, `preferences_config_storage.*`, `provisioning_console.*` | Role record in `alora_nvs`, serial commands |
| `src/common/protocol/beacon_frame.*` | Beacon codec, airtime and calendar of wire v11 in the namespace `v10`, and of wire v8 as a reference |
| `src/common/protocol/span_schedule.h` | Choice of the span and of its table slots. The engine uses the same file. |
| `src/common/protocol/demand_schedule.h` | Shared demand state, index, SF rule and Beacon pacer |
| `src/common/protocol/multiclient_protocol.*` | Time budgets and registry functions of the firmware, and the packet format of wire v7 for the engine |
| `src/common/protocol/secure_crypto.*`, `secure_wire.h` | Signature, key derivation, AES-CCM, and the sizes and time budgets of the secure envelope |
| `src/common/protocol/message_types.h`, `payload_types.h` | Message and payload types |
| `src/common/protocol/frame_codec.*` | Byte-order helpers of the firmware, and the codec of the wire-v7 packets for the engine |
| `src/common/protocol/freshness_scheduler.*`, `src/app/adr_policy.*` | Selection and SF rules of wire v7. Only the engine uses them (ADR-111). |
| `src/common/radio/` | `RadioDriver`, `AirtimeAccountant`, the SX1262 adapter |
| `src/common/config/` | Role record validation and the regional RF checks |
| `src/common/diagnostics/` | Serial logger and OLED display |
| `include/` | Modulation, board facts, regional limits, time on air, version, schema |

## Tests

`native` compiles the production modules of `src/common/` and `src/app/` with
the shims of `test/support/platform/`. Code behind an ESP32 guard does not run
there.

| Suite | Covers |
|---|---|
| `test_role_config`, `test_config_store`, `test_provisioning_console` | Record schemas, ranges, NVS readback, console parser |
| `test_radio_driver`, `test_sx1262_adapter`, `test_airtime` | Radio state and deadlines, the adapter, time on air |
| `test_beacon_frame_v9` | Beacon codec, limits and calendar of wire v11 |
| `test_beacon_frame` | The same for wire v8, and the shared SF rule and index |
| `test_airtime_accountant` | Token bucket and rolling account, with resets |
| `test_wire_v9_span` | Spans, open slots, their ACKs and long pauses |
| `test_span_evidence` | Dead spans, random samples, turns, open-slot waits, the rescue slot and its rule, the old grid after a restart, the measured clock |
| `test_wire_v9_pair` | A Gateway and a Client with `support/link_pair.h`: slots, ACK, SF, pacing, one live Client among many registered ones |
| `test_virtual_bench` | The complete runtime of one Gateway and several Clients, each with its own clock. `ADAPTIVE_LORA_BENCH_SCENARIO` runs one scenario instead of the tests, `ADAPTIVE_LORA_RANDOM_FAULTS` the test with random faults for a range of seeds. |
| `test_schedule_replay` | `support/schedule_replay.h` compares Adaptive Mode tables using a Gateway log of the present wire; also reads the historical wire-v8 fixture |
| `test_wire_v9_security` | Session and boot numbers, authentication and ACK matching |
| `test_scheduler`, `test_rotation`, `test_adr_policy` | Baseline rules of wire v7. `test_scheduler` also runs Adaptive Mode end to end. |
| `test_secure_link` | Crypto vectors, envelope, sessions, timing budget, log secrecy, long-run tests up to 128 Clients |
| `test_delivery`, `test_application_output`, `test_model_check` | Delivery stages, queue, flash FIFO, record output, every queue sequence up to depth 7 |
| `test_runtime`, `test_display`, `test_serial_logger` | Provisioning, status lines, OLED, whole-line log drops |
| `test_recovery`, `test_fault_injection` | Restart hold, radio restarts, outages, replays, resets |
| `test_frame_codec`, `test_fuzz` | Codec of the wire-v7 baseline, seeded fuzzing of all parsers with the envelope of wire v11 |
| `test_bench_acceptance` | Fixture for `tools/bench_acceptance.py` |
| `test_experiments` | `HOST_SM` experiments; a short check without `ADAPTIVE_LORA_HOST_EXPERIMENTS=1` |

A change in `test/support/` needs every suite that includes the file.

## Host tools

| Tool | Purpose | Python test |
|---|---|---|
| `model_span_frame.py` | Wire v11 packet airtime, capacity and Beacon spacing | `test_model_span_frame.py` |
| `queue_judgement.py` | Paired age and delivered-share tables from the iteration 096 judgement CSV, with a record check | `test_queue_judgement.py` |
| `drain_record.py` | Tables of the iteration 097 record from its saved rows, with a record check | `test_drain_record.py` |
| `step_record.py` | Tables of the iteration 098 record from its saved rows, with a record check | `test_step_record.py` |
| `plan9_record.py` | Tables of study plan 9 from its saved rows, with a record check. It uses the analysis of `v11_unseen_study.py` | `test_plan9_record.py` |
| `grid_move_record.py` | Tables of the restart comparison of ERR-292 from its saved rows, with a record check | `test_grid_move_record.py` |
| `independent_model/` | Independent stable-periodic age model and comparison with the archived wire-v9 study | `test_independent_model.py` |
| `v9_study.py`, `v9_tables.py` | Plan, runner and report tables of the wire-v9 study | `test_v9_study.py`, `test_v9_tables.py` |
| `v10_study.py`, `v10_tables.py` | Study plan 7 of wire v10: denser calendar, load boundary, disturbances, service outcomes. It uses the runner of `v9_study.py`. The second file prints its tables | `test_v10_study.py`, `test_v10_tables.py` |
| `v10_joint_study.py` | Study plan 8: 40 joint scenarios that the rule had not seen, calendar tuned for each, crossed bootstrap and profile interval | `test_v10_joint_study.py` |
| `v11_unseen_study.py` | Study plan 9: frozen wire v11, true wire v10 and a tuned dense calendar in new joint scenarios | `test_v11_unseen_study.py` |
| `wire_v11_comparison.py`, `wire_v11_agreement_study.py` | Development comparisons of wire v11 in iteration 095, with a record check | `test_wire_v11_comparison.py` |
| `v11_basic_runs.py`, `v11_joint_aloha.py`, `v11_basic_tables.py` | Runs and tables of iteration 101: wire v11 in the networks of plan 7, other calendars and ALOHA in those of plan 9 | None |
| `experiments/bounds/` | Bound on the wait and lower bound on the age of the report. [Commands](../../tools/experiments/bounds/README.md) | `test_wait_bound.py` |
| `compare_bench_model.py` | One scenario in `test_virtual_bench` and in the engine (ADR-117) | `test_compare_bench_model.py` |
| `model_beacon_frame.py` | Wire v8 packet airtime and calendar calculations | `test_model_beacon_frame.py` |
| `v8_study.py`, `v8_tables.py` | Plan, runner and report tables of the wire-v8 study | `test_v8_study.py`, `test_v8_tables.py` |
| `check_consistency.py` | Pages, records and tool limits against the source | `test_check_consistency.py` |
| `model_multiclient.py`, `lora_airtime.py`, `radiolib_airtime_crosscheck.py` | Earlier frame model and airtime reference | `test_model_multiclient.py`, `test_lora_airtime.py` |
| `experiments/` | Model engine of the studies with the rules of older formats, statistics, study plans, claim table. [Guide](../research/EXPERIMENTS.md) | `test_experiment_engine.py`, `test_experiment_framework.py`, `test_baseline_arms.py`, `test_duty_lease.py` |
| `figures/` | Figures drawn from the code | `test_figures.py` |
| `secure_provision.py`, `install_secure_nvs.py`, `profiles/` | Credentials, NVS images, installation. [`application-example.json`](../../tools/profiles/application-example.json) is a complete profile. | `test_secure_provision.py` |
| `regional_profiles.py` | Regional limits with their sources | `test_regional_profiles.py` |
| `capture_bench.py`, `capture_join.py`, `bench_acceptance.py`, `app_ingest.py` | Serial capture, per-attempt join, span and timing scoring, import of records. [Example captures](../../tools/fixtures/bench/README.md) | Same names with `test_` |
| `reproducible_build.py`, `native_secure_crypto.py`, `stack_report.py` | Build hooks and stack summary | `test_reproducible_build.py`, `test_stack_report.py` |
| `ci/` | Pins, budget, release files, OSV query, fuzz targets | `test_ci_tools.py` |

`test_architecture.py` checks the module layers. `test_research_sync.py` and
`test_selector_port.py` check the published equations, the limits of the span and the order of the groups.

## Sources of truth

Change a fact at its source, then its copies in the same change.

| Fact | Source | Copies |
|---|---|---|
| Firmware version | `VERSION`, `include/project_config.h` | Every current page. The checker finds them. |
| Wire version, schedule revision, calendar | `beacon_frame.h` and referenced timing constants | [Route](README.md#change-a-frame-timing-constant) |
| Author, title, version date, address of the citation | `CITATION.cff` | `CITATION.bib`, `CITATION.ris`, `NOTICE`, both README pages. The checker compares them. |
| Flash layout | `partitions.csv`, `include/project_config.h` | `tools/secure_provision.py`, setup guides |
| Build option defaults | The `#define` beside each option in `src/` and `include/` | [Configuration](../en/CONFIGURATION.md) |
| Defaults of the role record | `include/project_config.h`, `radio_config.h`, `src/common/config/device_config.h` | Configuration, `tools/secure_provision.py`, `tools/model_multiclient.py` |
| Versions of dependencies | `platformio.ini`, `tools/ci/*.in`, `tools/ci/fetch_mbedtls.sh` | [THIRD_PARTY](../../THIRD_PARTY.md) |
| Modulation, board limits, regional limits | `include/radio_config.h`, `board_profile.h`, `regional_profiles.h` | Protocol page, [RF profiles](../en/RF_PROFILES.md), `tools/regional_profiles.py` |
| Role record | `src/common/config/device_config.*` | Configuration, `tools/secure_provision.py` |
| SF policy parameters | `src/common/protocol/demand_schedule.h`, and the bias bound in `span_schedule.h` | Protocol page |
| Selector equations | `src/common/protocol/demand_schedule.h`, `span_schedule.h` | Research report |
| Capacity tables | `tools/model_span_frame.py` with the current calendar constants | Protocol page |
