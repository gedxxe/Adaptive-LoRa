# Assurance

[Home](../../README.md) · [Results](PROGRESS.md) · [Protocol](SCHEDULED_LINK.md) · [Open work](../agents/BACKLOG.md) · [Error log](ERROR_LOG.md)

This page ties each requirement of release `0.3.0-alpha.1` to the code
that implements it, the tests that check it and the strongest evidence so
far. It also ranks the known failure modes and the technical debt. Counts
and measurements stay in [PROGRESS](PROGRESS.md). Open work stays in the
[backlog](../agents/BACKLOG.md). This page points to both.

Last reviewed: iteration 057, 2026-12-10.

## Evidence classes

The tables use five classes. Each class groups the claim labels from
[claims and evidence](../agents/WRITING.md#claims-and-evidence) and does
not replace them.

| Class | Meaning | Claim labels |
|---|---|---|
| HOST VERIFIED | The production code builds, and native or Python tests of it pass on a PC | Compile, native test |
| SIMULATED | A seeded soak, model or simulation over a modeled channel. Not RF evidence. | Analytical model, simulation |
| HARDWARE VERIFIED | Measured on the bench boards, with a saved log | Physical measurement |
| FIELD VERIFIED | Measured over the intended range at the site, with a saved log | Physical measurement |
| NOT VERIFIED | No evidence, or an operator report without a raw capture | Operator report, NOT MEASURED |

A class holds only for the release it was earned on. A measurement on an
earlier image is named as such and does not carry forward.

## Requirements traceability

The requirements come from [AGENTS.md](../../AGENTS.md) and the
[protocol reference](SCHEDULED_LINK.md). Unity cases live in
`test/<suite>/test_main.cpp`, Python cases in `tools/test_*.py`.

| ID | Requirement | Implementation | Tests | Evidence |
|---|---|---|---|---|
| R1 | One modulation definition: BW125, CR4/5, preamble 8, sync word 0x12. The provisioned frequency and TX power stay inside the board profile: 902,063–927,937 kHz, −9 to 22 dBm, 140 mA OCP | `include/radio_config.h`, `include/board_profile.h`, `src/common/radio/sx1262_hardware.cpp` | `test_sx1262_adapter`, `test_begin_applies_provisioned_rf_and_refuses_values_outside_the_board`, `test_frequency_stays_inside_the_board_band`, `test_tx_power_stays_inside_the_pa_range`; the checker pins every value | HOST VERIFIED. RF output NOT VERIFIED (B7, B8). |
| R2 | One radio: control at SF9, DATA at SF7–SF10, never two SFs at once | `src/app/multiclient_link.cpp` (`prepareSf`), `src/common/radio/radio_driver.*` | `test_radio_driver`; the soaks in `test_secure_link` check that no two packets overlap | HOST VERIFIED, SIMULATED. Retune time NOT VERIFIED (B3). |
| R3 | Slot calendar: 15 s frame, 20 ms retune lead, 80 ms receive half-window, at most 8 Clients per frame | `src/common/protocol/multiclient_protocol.*`, `src/common/radio/sx1262_hardware.cpp` | Calendar and reservation tests, signed-control guard checks, soaks, `test_receive_forwards_infinite_timeout_and_full_error_mask` | HOST VERIFIED for the IRQ mask. Calendar SIMULATED. Physical completion timestamp and timing NOT VERIFIED (B3). |
| R4 | Fixed buffers, little-endian codec, 28-byte header, 96-byte inner frame, envelope up to 237 B | `src/common/protocol/frame_codec.*`, `secure_wire.h` | `data_rejects_each_altered_byte_and_all_short_lengths`, `wire_shape_and_gateway_restart_reject_old_requests`, `test_role_config` | HOST VERIFIED |
| R5 | Signed control and encrypted DATA with standard primitives | `src/app/secure_link.*`, `src/common/protocol/secure_crypto.*` | `rfc3610_ccm_known_answer`, `rfc5869_hkdf_known_answer`, `altered_beacon_request_grant_ack_and_data_are_rejected` | HOST VERIFIED. Gateway signing at 121.595 ms and 121.653 ms was measured on an earlier image (ERR-075). Client verification NOT VERIFIED (B2). |
| R6 | No replay across restarts | `src/app/secure_link.cpp`, `src/app/multiclient_link.cpp` | `old_grant_cannot_activate_a_restarted_client`, `wire_shape_and_gateway_restart_reject_old_requests`, `restored_credentials_negotiate_fresh_keys_after_both_reboot`, `tentative_epoch_does_not_clear_confirmed_delivery` | HOST VERIFIED |
| R7 | Up to four attempts per frame, a retry sends the same ciphertext, and ACK and MISSING agree with the Gateway | `src/app/multiclient_link.cpp`, `src/app/secure_link.cpp` | `secure_exchange_and_retry_reuse_ciphertext`, `signed_retry_grant_recovers_from_failed_primary_launch`, `signed_second_bitmap_is_applied_on_the_first_poll_after_a_stall`, `eight_secure_clients_continue_through_grant_and_bitmap_loss`, soaks | HOST VERIFIED, SIMULATED. Multi-Client NOT VERIFIED (B4). |
| R8 | Up to 128 registered Clients served in turn | `multiclient_protocol.*` (selector), `multiclient_link.cpp` | `test_rotation`, `full_secure_registry_serves_each_of_128_clients_once_per_sweep`, `randomized_128_client_secure_rotation_keeps_invariants`, `last_registered_client_waits_and_delivers_on_its_group` | SIMULATED. Only one pair has run on hardware. |
| R9 | A slot whose preparation runs late is skipped without SET_TX | `src/common/radio/radio_driver.*`, `multiclient_link.cpp` | `missed_crypto_deadline_does_not_start_radio_tx`, `secure_beacon_preparation_overrun_does_not_issue_set_tx`, `radio_stages_secure_packet_and_propagates_bounded_launch_failure` | HOST VERIFIED |
| R10 | One image. The credential record selects the role. Missing or invalid records keep the radio off. | `src/app/firmware_runtime.cpp`, `secure_link.cpp` | `failed_read_and_invalid_provisioning_keep_radio_off`, `provisioning_without_a_role_keeps_the_radio_off_and_starts_the_display`, `wrong_and_revoked_client_credentials_are_rejected` | HOST VERIFIED. Both roles loaded their credentials on `0.2.0`. `0.3.0-alpha.1` NOT VERIFIED (B1). |
| R11 | Role and credentials only in `alora_nvs`; the role record is schema 3; schema 1 and 2 still load but report `rf_profile_missing`; keys and blob layout of each schema unchanged | `src/app/preferences_config_storage.cpp`, `nvs_config_store.cpp`, `src/common/config/device_config.cpp`, `partitions.csv`, `tools/install_secure_nvs.py` | `test_firmware_adapter_uses_only_the_dedicated_partition`, `test_load_reports_the_stored_schema`, `test_schema_1_and_2_records_migrate_without_a_profile`, `test_load_of_a_record_without_profile_keeps_the_radio_off`, `test_config_store`, `test_secure_provision.py`; the checker compares the partition label | HOST VERIFIED. Upload, migration and an erased default `nvs` NOT VERIFIED (B6, B9). |
| R12 | No credential or payload bytes in any log | `src/common/diagnostics/serial_logger.*`, `multiclient_link.cpp`, `firmware_runtime.cpp` | `secure_logs_carry_no_payload_or_credential_bytes` | HOST VERIFIED for the fixture secrets on the tested paths |
| R13 | A running node refuses configuration writes. Credentials are installed offline. | `firmware_runtime.cpp` | `running_node_refuses_config_save_and_registry_overflow`, `config_save_in_provisioning_verifies_and_waits_for_reboot`; the `test_secure_link` storage fails any write | HOST VERIFIED |
| R14 | Bounded hot paths: no heap allocation, no `String`, bounded parsing and logging | `provisioning_console.*`, `serial_logger.*`, RadioLib with `RADIOLIB_STATIC_ONLY=1` | `serial_input_is_bounded_per_loop_and_spans_loops`, `test_provisioning_console`, `test_serial_logger` | HOST VERIFIED by test and inspection. Heap and stack NOT VERIFIED (B2). |
| R15 | A loop that stops for 5 s resets the board, and setup cannot trip that reset | `firmware_runtime.cpp` (`enableLoopWDT` at the end of setup). The installed core sets a 5 s task watchdog with a panic. | `status_reports_release_wire_profile_watchdog_and_policy`, `loop_watchdog_starts_after_setup_even_when_the_radio_fails` | HOST VERIFIED that the watchdog starts after setup. The reset NOT VERIFIED (B6). |
| R16 | Display work never delays a radio deadline | `firmware_runtime.cpp`, `oled_status_display.*` | `gateway_display_stays_off_the_bus_during_beacon_and_requests`, `test_display` | HOST VERIFIED |
| R17 | DATA SF adaptation inside the airtime budget, with trials confirmed by a receipt, rollback and cooldown | `src/app/adr_policy.*`, `multiclient_link.cpp` | `test_adr_policy`; in `test_secure_link`: `gateway_grant_failures_keep_an_active_clients_sf_trial`, `missed_sf10_grant_keeps_a_fresh_sessions_trial`, `strong_client_keeps_sf7_after_a_lost_first_grant`, `fresh_client_with_a_thin_margin_climbs_after_one_miss`, `first_data_sf_follows_the_request_start_option`; `tools/adr_sim.py`, `tools/secure_rotation_model.py` | HOST VERIFIED, SIMULATED. The operator reported adaptation through SF10 on an earlier plaintext image, raw capture unavailable (B4). |
| R18 | A slot the Gateway did not listen to is no evidence of RF loss (ERR-050) | `multiclient_link.cpp` (`rxWindowUnobserved`) | `gateway_stall_across_a_primary_slot_does_not_train_adr` | HOST VERIFIED |
| R19 | A lower-SF trial ends at its receipt limit (ERR-059) | `adr_policy.cpp` | `lower_sf_trial_expires_without_a_receipt`, `adr_probe_expires_independently_of_success_and_observation_counts` | HOST VERIFIED |
| R20 | After an outage a Client resumes at its confirmed SF (ERR-053) | `adr_policy.cpp`, `multiclient_link.cpp` (`trackAdrSession`) | `returning_client_resumes_its_confirmed_sf_after_an_outage`, `outage_during_a_downshift_trial_returns_to_the_previous_sf` | HOST VERIFIED |
| R21 | Every stationary Client delivers after a Gateway start, SF10 included (ERR-095) | `adr_policy.cpp` (ADR-060) | `stationary_128_client_registry_reaches_every_client`, the opt-in `long_stationary_sweep_reaches_every_client` | SIMULATED. First-delivery time NOT VERIFIED (B4). |
| R22 | Offline credential generation and checked installation | `tools/secure_provision.py`, `tools/install_secure_nvs.py` | `tools/test_secure_provision.py` | HOST VERIFIED against a simulated board |
| R23 | Captures keep every port and join into one row per Client per frame | `tools/capture_bench.py`, `tools/capture_join.py` | `tools/test_capture_bench.py`, `tools/test_capture_join.py` | HOST VERIFIED on synthetic logs |
| R24 | Two clean builds of one commit give the same image | `tools/reproducible_build.py` | `tools/test_reproducible_build.py`, Nightly 48797063502 | HOST VERIFIED for `b352003`. Candidate tags need their own exact evidence. |
| R25 | Current documents match the source | `tools/check_consistency.py` | `tools/test_check_consistency.py` | HOST VERIFIED |
| R26 | Every provisioned setting has a unit, a range and a default; invalid, inconsistent or newer records keep the radio off; the effective settings are reported | `src/common/config/device_config.*`, `src/app/provisioning_console.cpp`, `firmware_runtime.cpp` | `test_role_config` (21 cases, a seeded round-trip property and golden vectors), `test_rf_payload_and_workload_fields`, `provisioned_settings_reach_the_radio_schedule_and_report`, `schema_1_and_2_records_keep_the_radio_off_until_reprovisioned`, `invalid_or_newer_records_fail_closed`, `client_workload_and_payload_ceiling_follow_the_record` | HOST VERIFIED. `RF_CONFIG` on a board NOT VERIFIED (B1). |
| R27 | Every payload ceiling from 1 to 64 B stays schedulable for the full registry | `multiclient_protocol.*`, the build-time assertion for one Client at 64 B and SF10 | `every_payload_ceiling_serves_the_full_registry_at_each_sf`, `single_client_closed_form_matches_reservation` | HOST VERIFIED |
| R28 | Module layers point down, without cycles; SDK headers stay in adapters | Every firmware file | `tools/test_architecture.py` | HOST VERIFIED |
| R29 | The provisioning tool checks explicit site parameters and rejects ambiguous JSON before writing | `tools/secure_provision.py`, `tools/install_secure_nvs.py`, `tools/profiles/`, `tools/regional_profiles.py` | Provisioning regressions cover schema 3 golden vectors, valid profiles, missing site inputs, duplicate profile and manifest keys, and checks for both roles. The checker ties tool limits and the regional table to the headers. | HOST VERIFIED. Site authorization B8 pending. |
| R30 | No transmission without a valid regional RF profile: band, board band, hopping and LBT duties, evidence, channel edges, width, conducted power and EIRP per role, dwell and duty limits | `include/regional_profiles.h`, `src/common/config/rf_compliance.*`, `device_config.cpp` | `test_rf_profile_presence_and_revision`, `test_rf_profile_hardware_compatibility`, `test_rf_profile_channel_edges`, `test_rf_profile_eirp_limits_per_role`, `test_every_shipped_profile_is_consistent`, `test_regional_profile_fields`, `schema_1_and_2_records_keep_the_radio_off_until_reprovisioned` | HOST VERIFIED. The limits come from the documents in [RF profiles](RF_PROFILES.md#sources); conducted power and EIRP NOT VERIFIED (bench validation steps 1–2). Regulatory compliance is outside this evidence. |
| R31 | LoRa time on air for the whole SX1262 parameter space | `include/lora_airtime.h` | `test_airtime` (3,932,160-point grid against `tools/lora_airtime.py`, properties, boundaries, revision 2 equality), `tools/test_lora_airtime.py`, `tools/radiolib_airtime_crosscheck.py` | HOST VERIFIED. Time on air on the board NOT VERIFIED (bench validation step 5). |
| R32 | Every transmission passes one airtime accountant before SET_TX. A reset cannot reopen the budget. The runtime reports charged airtime, reservations and waits. | `src/common/radio/airtime_accountant.*`, `radio_driver.cpp`, `multiclient_link.cpp`, `firmware_runtime.cpp` | Driver admission, rollover, refund and timeout tests, `test_uncertain_tx_start_retains_a_full_timeout_charge`, `duty_cycle_profile_defers_the_first_beacon_after_a_reset`, Gateway and Client frame-refusal tests | HOST VERIFIED. Duty cycle on the air NOT VERIFIED (bench validation step 6). |
| R33 | A network whose frames exceed the profile's access rules is refused at start; the model rejects infeasible deployments | `multiclient_protocol.cpp` (`scheduleFeasibility`), `firmware_runtime.cpp`, `tools/model_multiclient.py` | `schedule_feasibility_rejects_frames_the_rules_cannot_hold`, `feasibility_reserves_only_a_reachable_roster`, `frame_transmit_bounds_cover_the_calendar`, `tools/test_model_multiclient.py` | HOST VERIFIED; capacity tables are model output |
| R34 | Delivery stages are reported separately; an ACK means application acceptance. A durable sink can make a confirmed commit a condition of acceptance | `src/app/payload_port.h`, `multiclient_link.cpp` | `test_delivery` (`ack_means_application_acceptance_not_durability`, `durable_stage_is_reported_only_by_the_sink`, `refusing_sink_never_produces_an_ack`) | HOST VERIFIED |
| R35 | Bounded application queue with explicit backpressure, complete FIFO recovery and unique restored record IDs | `src/app/payload_queue.*`, `flash_record_store.*`, `firmware_runtime.cpp` | `test_delivery` restores the Client flash FIFO after ACK loss and cuts flash operations. `test_fault_injection` restarts both roles while the application keeps its record IDs. `test_runtime` covers default mode, drain-before-switch and radio-down submission. | HOST VERIFIED with fake radio and NOR storage. ESP32-S3 flash failure recovery remains B11 work. |
| R36 | A record reaches the application once across retries and Client resets | `src/app/record_filter.*` | `lost_ack_resend_reaches_the_application_once`, `store_and_forward_record_is_delivered_once_across_a_client_reset`, `gateway_reset_before_the_ack_is_absorbed_by_the_record_id` | HOST VERIFIED; lost at a Gateway reset (see Operations) |
| R37 | Repeated abnormal resets hold the radio with backoff; radio faults get bounded restarts; the console stays usable | `src/app/restart_guard.*`, `radio_supervisor.*`, `firmware_runtime.cpp` | `test_recovery`, `radio_stall_is_bounded_and_recovers`, `repeated_brownouts_lose_nothing_durable` | HOST VERIFIED. On a board NOT VERIFIED (B11). |
| R39 | A Beacon of a Client's session is accepted only on that session's lattice; a replay moves the calendar by at most 80 ms plus 100 ppm of the gap | `multiclient_link.cpp` (`beaconOnLattice`, `sealBeacon`) | `missed_beacon_replay_moves_the_request_at_most_by_the_tolerance`, `beacon_anchor_expires_after_an_hour_without_beacons`, the soak lattice check | HOST VERIFIED. Drift bound NOT MEASURED (B10). |
| R40 | A Request has the margin of the DATA it schedules, and a Client that only SF10 reaches can join | `multiclient_protocol.*` (`requestSfFor`, `Roster::requestStart`, `Rotation::select`), `multiclient_link.cpp` (`controlPhaseSf`) | `request_sf_follows_the_data_sf_and_round_trips_in_the_beacon`, `boosted_request_slots_are_reserved`, `sf10_client_keeps_its_requests_when_sf9_stops_reaching_the_gateway`, `client_beyond_sf9_uplink_joins_through_an_sf10_request_slot` | HOST VERIFIED. Link margin NOT MEASURED. |
| R41 | Beacons of an older Gateway session are refused across resets of either side | `secure_link.cpp` (`newBoot`, `confirmGrant`), `multiclient_link.cpp` | `gateway_session_numbers_persist_and_fail_closed`, `client_session_floor_survives_a_reset`, `replayed_old_session_beacons_are_refused_by_the_session_floor` | HOST VERIFIED. On a board NOT VERIFIED (B12). |
| R42 | Installation refuses a changed image, an older or foreign generation and a revoked position registered again | `tools/secure_provision.py`, `tools/install_secure_nvs.py` | `LineageTests`, `test_manifest_records_lineage_revocations_and_digests`, `test_install_refuses_a_generation_that_does_not_descend_from_the_board` | HOST VERIFIED |
| R43 | A stuck or biased entropy source keeps the radio off; signatures are deterministic | `secure_crypto.cpp` (`entropyHealthy`, `Crypto::sign`) | `stuck_or_biased_entropy_keeps_the_radio_off`, `rfc6979_p256_sha256_known_answer` | HOST VERIFIED. The board source NOT VERIFIED. |
| R44 | Every parser of radio, console and flash input refuses or round-trips hostile input | `frame_codec`, `multiclient_protocol.cpp`, `device_config.cpp`, `provisioning_console.cpp`, `secure_link.cpp` | `test_fuzz`, `test_frame_codec`, libFuzzer targets in `tools/ci/fuzz/` | HOST VERIFIED under ASan and UBSan in CI (iteration 060) |
| R45 | Every selected group fits its frame, names registered IDs in increasing order and keeps each position's Request SF; the freshness rule polls every position again within `2 × sweep + N − 1` sent frames; both rules share the frame, security and airtime constraints | `src/common/protocol/freshness_scheduler.*`, `multiclient_link.cpp` (`nextGroup`, `acceptBeacon`) | `test_scheduler`: `freshness_groups_always_fit_and_are_canonical`, `revisit_bound_holds_against_a_hostile_demand_mix`, `homogeneous_demand_is_served_in_round_robin_order`, `saturation_guard_breaks_the_poll_rate_feedback`, `clients_accept_any_increasing_registered_group`, `freshness_rule_serves_mixed_reporting_better_end_to_end`; `tools/freshness_model.py` | HOST VERIFIED, SIMULATED. Freshness gains NOT MEASURED on air. |
| R46 | A `LATEST_VALUE` queue sends the newest value it holds when a Request goes out, never changes a sample after its Request announced the size, and never replaces a sample another submitter put in the port | `src/app/payload_port.h` (`replace`, `committed_`), `payload_queue.cpp`, `multiclient_link.cpp` | `latest_value_refreshes_the_uncommitted_sample`, `latest_value_refreshes_after_a_turn_without_a_request`, `latest_value_never_replaces_another_submitters_sample`, `queue_matches_its_reference_model` | HOST VERIFIED (ERR-109). |
| R47 | Policy comparisons are preregistered, paired by seed, replicated to a stated precision and reproducible; a refused network is not compared | `tools/experiments/` | `test_experiment_framework.py`, `test_experiment_engine.py` (`test_feasible_flag_follows_the_firmware_start_check`) | HOST VERIFIED. Results are MODEL and HOST_SM only. |
| R48 | Pull requests run builds of six option sets with warnings as errors and a resource budget, native and Python suites, sanitizers, fuzzing, static analysis, secret scanning and pinned dependencies. Tag packaging requires exact main evidence. | `.github/workflows/`, `tools/ci/` | The workflows; `test_ci_tools.py`; `test_model_check` | PARTIAL. GitHub Actions runs the checks. Effective merge enforcement is pending the owner settings. [CI](CI.md) |
| R38 | The link invariants hold under injected faults and a seeded stress run | `test/support/link_pair.h`, `fault_storage.h` | `test_fault_injection`, `long_randomized_stress_keeps_every_invariant` | SIMULATED. Replays of every earlier packet, Beacons of every session included. |

## Shot reconciliation

Iteration 067 uses `e0449f0` as the fetched baseline. `f033f61`
identifies the recovered and remediated source and workflows. Host
results for the published candidate and the resulting main commit are
recorded at the gate that ran them. `9eca768` adds the runtime
duplicate diagnostic fix. The MODEL and HOST_SM archives identify
their own engine and harness revisions.
[Build record](BUILD_MEMORY.md#iteration-067-shots-19-reconciliation) · [Readiness](RELEASE_READINESS.md)

| Requirement | Original shot | Acceptance condition | Implementation | Test / evidence | Evaluated commit / configuration | Status | Remaining action |
|---|---|---|---|---|---|---|---|
| Requirements, failure analysis, root causes, technical debt and resumption | 1 | Failures have a corrective action, evidence and an owner | This matrix, FMEA, error log and STATE | Issue and ref disposition in the 067 build record, including rejected candidates | Baseline `e0449f0`, iteration 067 | VERIFIED | Carry the post-merge CI observation into the next record |
| Module boundaries, neutral payload API, validated configuration, profile binding and compatibility | 2 | Refuse stale or inconsistent role records. Keep RF disabled for schema 1/2. | Role codec, provisioner, AL08 check, AL07 warning | Architecture, role/runtime golden vectors, installer, SDK NVS cross-page tests | `f033f61`, schema 3 and legacy read paths | VERIFIED on host | Capture real NVS migration and rollback on B9 |
| RF limits, all TX types, restart and admission | 3 | Check every launch, retain history, reject infeasible profiles and frames | Regional table, single driver/accountant, calendar feasibility | Regulator sources, native budget/refund/timeout regressions, analytical RadioLib cross-check | Iteration 070, fixed BW125, 902–928 MHz board | PARTIAL | Confirm site/profile and measure actual turnaround, power, bandwidth and airtime. Qualify packet-overrun headroom (B8/B10, ERR-139). |
| Buffering, backpressure, duplicate handling, recovery and persistence | 4 | ACK follows acceptance. Record persistence and duplicates separately. Bound failure behavior. | PayloadPort, queue, RecordSink, restart hold, ALORA1 importer | Native delivery, fault and runtime suites, synthetic two-Client capture and importer | `f033f61` queue and importer. `9eca768` sink diagnostics. Fake radio and simulated durable store. | PARTIAL | Run a separately attached production sink with power-loss cases (B11) |
| Threat model, provisioning, authentication, encryption, session and revocation | 5 | Refuse invalid credentials and frames, preserve session floors and validate generations before writes | SecureLink, authenticated envelope, AL08, checked installer, core dump wrappers | Native crypto and replay tests; CI sanitizers and fuzz; link check; installer fake board | `f033f61`; wire v7, schedule 4, ADR-074 owner limits | PARTIAL | Verify clocks, flash and old-dump erasure on the bench. Irreversible hardware changes DEFERRED under ADR-074 |
| Research question, constraints, baselines and novelty | 6 | Distinguish related work and modeled competitors; state evidence for each contribution | Traceability, literature map, scheduler, MODEL-only baselines | Comparative plans and contribution-to-evidence table | Iterations 059/064/066, plan manifests | VERIFIED for scope and traceability | Measure B3/B13 before making timing or field-benefit claims |
| Experimental validity, seeds, uncertainty and provenance | 7 | Keep preregistered conditions, matched seeds, precision stops and negative results | Plan runner, replay and claim matrix | Full 067 MODEL and HOST_SM reruns, H19 and H20 negative results | MODEL `b5c13d2`. HOST_SM `d7a437e`, 240 runs. | VERIFIED at MODEL and HOST_SM scope | Measure channel and timing for calibration before using these results for RF claims |
| CI, sanitizers, fuzz, release provenance and enforcement | 8 | Required jobs execute against exact candidate; release refuses stale evidence | CI, Nightly, Release, exact-commit evidence gate | Main CI 48898517391 at baseline, release evidence positive/negative API checks, candidate run listed in readiness | `e0449f0`, `b352003`, candidate workflows | PARTIAL | Owner enables effective required checks and dependency review. Actual tag and attestation await release decision |
| Clean checkout, bilingual procedures, migration and readiness | 9 | Reproduce the documented matrix and scope each verdict to its evidence | Clean-run instructions, B9 migration and B10/B11 scoring | Local checkout and GitHub jobs, simulated flash and bench fixtures | Iteration 067, release candidate | PARTIAL | Site and board acceptance before field deployment |
| Resumable maintenance and specific next R&D step | Bonus | Retain regressions, bound jobs, identify resumes and confirm schedule when observed | STATE, Nightly timeouts, exact release check, seed-selectable HOST_SM | Manual Nightly 48797063502 for `b352003`; schedule API had no run at intake | Baseline and iteration 067 | PARTIAL | Check the next scheduled event; then measure paired Request/DATA SNR on the bench |

## Readiness

Where `0.3.0-alpha.1` stands for each area, and what moves it to the
next class.

| Area | Highest class | Gap | Item |
|---|---|---|---|
| Build and toolchain | HOST VERIFIED | — | — |
| Provisioning and `alora_nvs` | HOST VERIFIED | Installation, migration and an erased default `nvs` on a board | B9, B6 |
| One Gateway and one Client | NOT VERIFIED on this release. `0.2.0` images loaded their credentials on both roles. | Three deliveries and one Gateway restart | B1 |
| Security timing and memory | NOT VERIFIED on this release. Gateway signing was measured on an earlier image (ERR-075). | Client verification, stack and heap on this release | B2 |
| Radio timing | SIMULATED | Probe measurements of retune, RX re-arm and drift | B3 |
| Multi-Client delivery and rotation | SIMULATED | One, four and eight Clients with restarts | B4 |
| SF adaptation | SIMULATED | Matched runs, measured SNR thresholds and the Request-to-DATA offset | B4 |
| Watchdog recovery | HOST VERIFIED | A stopped loop on a fault fixture | B6 |
| Range and coverage | NOT VERIFIED | Walk test | B4 |
| Antenna | NOT VERIFIED | Moxon fabrication, matching and gain | M7 |
| Supply and board records | NOT VERIFIED | Current at idle and during TX, SKU and RF variant | B7 |
| Site RF profile | HOST VERIFIED enforcement of the chosen profile | Owner decision on the profile, antenna and site; bench validation of conducted power, EIRP and duty cycle | B8 |

The release is ready for the bench pair test B1. It is not ready for a
controlled pilot. That needs at least B1, B2, B3, B4, B6, B7 and B8 and a
decision on flash rollback protection (F12).

## Failure modes

A qualitative FMEA, ranked by severity. Severity follows the error log:
CRITICAL is a security breach or silent data corruption, HIGH leaves a
node silent until someone acts, MEDIUM delays delivery or costs airtime
and recovers by itself, LOW affects diagnostics only. Occurrence is NOT
MEASURED. It needs field data, so the table does not rate it.

| ID | Failure mode | Effect | Control | Detection and test | Severity | Residual |
|---|---|---|---|---|---|---|
| F1 | The Arduino core formats the default `nvs` at boot (ERR-023) | Role and keys lost, node in provisioning | Records only in `alora_nvs`, which the core never formats (ADR-057) | `CONFIG_INVALID` at boot. `test_firmware_adapter_uses_only_the_dedicated_partition` | HIGH | Erase test on a board pending (B6) |
| F2 | RadioLib waits on BUSY without a timeout during TX launch (ERR-021) | Loop stops, node silent | The 5 s task watchdog resets the board | Reset reason in `status`. `status_reports_release_wire_profile_watchdog_and_policy` | HIGH | Reset not observed (B6). A fault that persists resets the board every few seconds instead of recovering. |
| F3 | The SX1262 does not answer at boot (ERR-098) | Radio off | RadioLib gives up after ten detection attempts. The watchdog starts after setup, so `RADIO_INIT` reports the failure and the console stays usable. | `RADIO_INIT` with `result=failed`, OLED `RADIO FAULT`. Runtime and display regressions (ERR-132). | HIGH | The node stays off the air until repaired. Setup duration NOT MEASURED (B1). |
| F4 | A Gateway restart beacons over the previous calendar (ERR-091) | Collisions for one frame | The Gateway listens one period before its first Beacon | `wire_shape_and_gateway_restart_reject_old_requests`, soak resets | MEDIUM | Physical restart pending (B1) |
| F5 | A Grant or ACK bitmap is lost | The Client misses its slot or its confirmation | Retry rounds and the cumulative bitmap | `eight_secure_clients_continue_through_grant_and_bitmap_loss`, `signed_second_bitmap_is_applied_on_the_first_poll_after_a_stall` | MEDIUM | Physical loss rates NOT MEASURED (B4) |
| F6 | A Gateway loop stall misses a receive slot (ERR-050) | A retry would look like RF loss and raise the SF | The sample is marked `rx_window_unobserved` and not reviewed | `gateway_stall_across_a_primary_slot_does_not_train_adr` | MEDIUM | Stall durations NOT MEASURED |
| F7 | A lower-SF trial gets no receipt (ERR-059) | The Gateway could keep an SF the Client never confirmed | The trial ends at its receipt limit and returns to the confirmed SF | `lower_sf_trial_expires_without_a_receipt` | MEDIUM | — |
| F8 | A Client loses contact during a downshift trial (ERR-053) | The Client could return at an SF it cannot reach | The idle reset resumes at the confirmed SF. A short outage costs at most one frame. | `outage_during_a_downshift_trial_returns_to_the_previous_sf` | MEDIUM | — |
| F9 | Higher-SF reservations outlast the need (ERR-092) | Peers wait longer for their group | Option `ADAPTIVE_LORA_EARLY_DOWNSHIFT`. The default is unchanged. | Seeded rotation model | MEDIUM | OPEN until matched runs (B4, H9) |
| F10 | SNR thresholds and the Request-to-DATA offset are provisional | SF choices too high or too low | Trials, receipts, rollback and the delivery window bound the cost | `test_adr_policy`, `tools/adr_sim.py` | MEDIUM | Calibration pending (B4, TD2) |
| F11 | Serial backpressure or an NVS write blocks the loop (ERR-010, ERR-008) | Late slots | Bounded log queue with whole-line drops. NVS writes only while the radio is off. | `test_serial_logger`, `running_node_refuses_config_save_and_registry_overflow` | MEDIUM | SDK wait times NOT MEASURED |
| F12 | A flash rollback restores revoked credentials | A revoked Client is accepted again | Operator procedure: a new generation for all active boards after a restore | [Replace or revoke credentials](BENCH_RUNBOOK.md#replace-or-revoke-credentials) | HIGH | No firmware rollback counter. Secure Boot and flash encryption need their own board acceptance. |
| F13 | Altered or replayed packets | Forged control or DATA | Signatures, CCM tags, session boot IDs | R5 and R6 tests | CRITICAL if it failed | HOST VERIFIED only. A compromised Gateway is out of scope. |
| F14 | Wrong RF variant, no antenna or a weak supply | PA damage or brownout resets | Bench safety rules in [AGENTS.md](../../AGENTS.md#bench-and-rf-safety) | Operator checks | HIGH | Board records pending (B7) |
| F15 | A board's frequency, TX power, payload ceiling or regional profile ID differs from its generation | The board enters provisioning before radio startup | The generator binds the profile to `AL08` credentials. The installer checks both records against the generation manifest. | `CONFIG_INVALID` with `security_profile_mismatch`, `STATUS` with `radio=disabled` | HIGH | A Client with legacy `AL07` credentials can still stay silent when off-channel or log `invalid_group` for an oversized Beacon budget. See TD11. |
| F16 | A schema 3 record on an image without schema 3 support | The board stays in provisioning | Fail-closed decode: unknown size or schema | `CONFIG_INVALID` | MEDIUM | Update every board to one release (AGENTS.md) |
| F17 | A board with a schema 1 or 2 record after the update | The board stays silent with `rf_profile_missing` | Operator procedure: add a regional profile | `CONFIG`, `RF_PROFILE` with `tx_allowed=0` | HIGH | Every provisioned board needs new records or a console edit ([procedure](BENCH_RUNBOOK.md#add-a-regional-rf-profile-to-an-older-record)) |
| F18 | Resets under a duty-cycle profile | Each reset can hold TX for one window plus one bucket, up to 3,656.25 s for a 1 h window | Conservative boot charge. No clock survives a power cycle. | `AIRTIME` with `airtime_wait=1`, `V3_BEACON_TX` with `result=airtime_wait`, OLED `AIR WAIT` (ERR-133) | MEDIUM | Repeated resets can keep the node off the air. |
| F19 | The declared antenna gain, feeder loss or band filter is wrong, or the required filter is absent | The computed EIRP can differ from the site EIRP. A site without the required filter fails the filter clause. | Installer declaration in the record and bench validation steps 2 and 13 | `RF_PROFILE` logs the installation values and the filter declaration | HIGH | The operator verifies antenna gain, feeder loss and the required filter at the site. |
| F20 | A Beacon that a Client missed is replayed later in the session | Before 056 the Client's Request left the calendar | Beacon lattice checked before the signature (ADR-069, ERR-103) | `V3_DROP` with `beacon_off_lattice`; `missed_beacon_replay_moves_the_request_at_most_by_the_tolerance` | LOW | A copy inside the bound moves the calendar by at most 80 ms plus 100 ppm of the gap |
| F23 | A Beacon of an older Gateway session is replayed after a Client's session falls silent | Before 057 the Client sent a Request on the recording's timing | Session numbers and a saved Client floor (ADR-071, ERR-105); backoff for a Client without a floor | `V3_DROP`; `replayed_old_session_beacons_are_refused_by_the_session_floor` | LOW | A Client that never confirmed a session keeps the backoff |
| F24 | A board crashes and is later lost or stolen | A core dump in plaintext flash can hold derived keys or payload bytes (ERR-108) | Whole-flash erase at decommissioning | [Secure deployment](SECURE_DEPLOYMENT.md#decommission-a-board) | MEDIUM | Disabling or encrypting dumps needs a custom SDK build or flash encryption (H18) |
| F21 | A fault resets the board again and again | Reboot loop | Restart hold from the third abnormal reset, 30 s doubling to 15 min (ERR-104) | `HEALTH` with `mode=RESTART_HOLD`, reset counts | MEDIUM | Hold on a board NOT VERIFIED (B11) |
| F22 | The Gateway resets after accepting but before persisting | Accepted, unpersisted samples are lost; the record filter forgets | Only `PERSISTED` survives; an application store keyed by record ID stays correct | Operations page | HIGH | Single-Gateway boundary; no redundancy |

## Technical debt

Ranked by severity, then by how much it blocks the next milestone.

| ID | Severity | Debt | Impact | Remediation | Item |
|---|---|---|---|---|---|
| TD1 | HIGH | No measurement on the current image | Every claim about `0.3.0-alpha.1` is host evidence | Run B9, B1, B6, then B2–B4 | [Bench work](../agents/BACKLOG.md#bench-work) |
| TD2 | HIGH | `requiredSnrDb` is provisional and `dataOffsetDb` is zero | The SF policy and the request-margin start rest on uncalibrated thresholds | Estimate SNR_50 per SF and the offset from B4 captures with `tools/adr_shadow.py` | B4, H10 |
| TD3 | MEDIUM | Scheduled SET_TX bypasses the implicit GPIO wait (ERR-146) | Packet staging and radio recovery can still wait on BUSY | Measure staging, NSS launch and terminal IRQ handling (B3, B6). | B6 |
| TD4 | MEDIUM | No flash rollback protection | Restored backups can bring back revoked keys | Owner decision on Secure Boot, flash encryption and anti-rollback | B8 or a new item |
| TD5 | MEDIUM | Reservation reclaim is an option only (ERR-092) | Longer waits for peers under loss | Matched field comparison before changing the default | H9 |
| TD6 | MEDIUM | The confirmed SF of each Client is lost when the Gateway restarts | Every Client climbs again after a restart, up to 321 frames in the stationary sweep | Model a persisted SF hint first; it needs an ADR | H10 |
| TD7 | LOW | SDK waits in serial output and NVS writes are unmeasured (ERR-008, ERR-010) | The loop timing budget lacks those terms | Measure on the bench | B3 |
| TD8 | LOW | Reproducibility depends on the exact build configuration | Nightly checked the iteration 074 merge tree | Repeat the check for the exact release candidate | [Reproducible images](../agents/VERIFY.md#reproducible-images) |
| TD9 | LOW | The wire-v7 suite runs about ten minutes | Slower verification | Keep; split the soaks only if the matrix becomes a bottleneck | — |
| TD10 | LOW | The MODEL contention baseline lacks matched security and feedback | Cross-protocol comparisons do not establish an industrial capacity advantage | Match offered traffic, radio concurrency, ACK semantics, security and duty | H2, H5 |
| TD11 | LOW | Legacy `AL07` credentials carry no network profile digest | A mismatched legacy board can still stay silent. Boot warns with `legacy_unbound_profile`. | Re-provision with an `AL08` generation, whose profile digest is checked at boot. | H13 |
| TD12 | MEDIUM | The 1.0 dB power allowance, the 80 ms radio guard, the 20 ms retune lead and the verification allowance are provisional | EIRP checks and the calendar rest on assumptions | Bench validation steps 1, 7–9 and B2 | B3 |
| TD13 | MEDIUM | No persisted airtime record | Every reset under a duty cycle costs one full window | A bounded write-ahead of the budget needs a clock that survives a power cycle and an ADR | — |
| TD14 | LOW | With equal EIRP the SF9 downlink has 2.5 dB less margin than SF10 DATA | The downlink sets the coverage; the Request uplink was fixed in 056 (ADR-070) | SF10 control costs 81 % more Gateway control airtime; see [coverage](RF_PROFILES.md#control-and-data-coverage) | — |
| TD15 | LOW | The Beacon freshness bound rests on an assumed 100 ppm drift | A larger drift refuses genuine Beacons until the anchor expires | Measure the drift (B10) and set the bound from it | B10 |
| TD17 | LOW | Session order lives in plaintext flash | A raw flash write can lower a Client's floor or a Gateway's counter | Flash encryption | H18 |
| TD16 | LOW | Wire v7 carries no durability result back to the Client | A Client's `ACCEPTED` cannot mean stored | Keep the application-level acknowledgment; a wire field needs a new version | — |

## Updating this page

Update a row in the same change that alters the requirement, its code,
its tests or its evidence. Keep numbers in [PROGRESS](PROGRESS.md) and
link to them. Add failure modes and debt with the ERR or backlog item
that tracks them.
