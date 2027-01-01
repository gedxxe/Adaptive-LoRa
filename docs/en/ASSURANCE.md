# Assurance

[Home](../../README.md) · [Protocol](SCHEDULED_LINK.md) · [Open work](../agents/STATE.md#open-work) · [Error log](ERROR_LOG.md)

Evidence for firmware `0.4.0-alpha.1`.

## Status

The firmware has wire v11 (ADR-122). The firmware image, the native tests and the Python tests in the table are of the source of `f849e8d1`, with the repairs of ADR-131. Each log names the commit of its part. The commits after it change only tests and documents. The saved full-suite sanitizer result is for wire v9. At `c899a078`, with the repair of ERR-294, ASan and UBSan reported nothing in 18 fault-injection tests, 60 span-evidence tests, 24 virtual-bench tests and one nine-Client fault run ([fault runs](../../logs/test/iteration-098-fault-runs.log)). At `2255544`, before the change of the planner, they reported nothing in both modes in 79 delivery, 41 runtime, 22 recovery and 93 radio-driver tests (no saved log for these four). The Beacon codec suite did not link in the light build. CI runs the sanitizers for each change. In iteration 095 a second reader ran a fuzz test of the Beacon decoder with ASan and UBSan for 190 s without a report. The four guards that it found without a test have one since `672f2f1`.

One Gateway and one Client passed the measured acceptance checks at close
range in Adaptive Mode with `ID_920_923`. The checks cover steady delivery
and Gateway, Client and simultaneous resets. Range, several Clients and RF
instrument checks are NOT MEASURED.
[Board runs](BUILD_MEMORY.md#iteration-104-board-runs)

<!-- current-state:start -->
| Check | Result |
|---|---|
| Firmware / protocol | `0.4.0-alpha.1` / `11` |
| Board | Heltec WiFi LoRa 32 V3.4, ESP32-S3 with SX1262 |
| Default image | `heltec_wifi_lora_32_V3_secure`, commit `71398303`: 66,768 B static RAM, 497,728 B flash, 4,912 B of RAM below the limit of 71,680 B. `heltec_rotation`: the same RAM and 497,724 B flash. [Log](../../logs/build/iteration-102-build.log) |
| Native tests | Iteration 102, macOS arm64, all 31 suites. Adaptive Mode 704/704, in four parts of 26/26, 73/73, 57/57 and 548/548. [Log](../../logs/test/iteration-102-native.log) Rotation Mode 704/704, in the same parts. [Log](../../logs/test/iteration-102-native-rotation.log) |
| Sanitizers | Wire v9, commit `d5ff890`, Adaptive Mode, address and undefined behavior: 517/517. [Log](../../logs/test/iteration-090-sanitizers.log) |
| Python tests | Iteration 102, macOS arm64: 493/493, in three parts of 171/171, 162/162 and 160/160. [Log](../../logs/test/iteration-102-python.log) |
| Toolchain | PlatformIO 6.2.0, Espressif32 55.3.311, Arduino ESP32 3.3.11, Xtensa 14.2.0+20260121, RadioLib 7.8.1 |
| Field test | Radio range and timing measurements pending |
<!-- current-state:end -->

| Type of evidence | What exists for this release |
|---|---|
| `ANALYTICAL` | Frame capacity, bound on the wait for a slot or an open reception, Beacon spacing and the wait after a reset under a duty limit. [Protocol](SCHEDULED_LINK.md#frame-capacity) |
| `MODEL` | Both modes against other access methods over a modeled channel. [Research report](../research/README.md) |
| `HOST_SM` | The firmware state machines with up to 128 Clients over a simulated channel, with loss, stalls, replays and resets. `test_virtual_bench` runs the complete firmware runtime of a Gateway and several Clients, each with its own clock. `tools/compare_bench_model.py` compares it with the engine of the study (ADR-117). In the saved wire v10 comparison, with 128 Clients at 60 s and 1 % and without loss, both send the same packets once the draws are common and the named differences are matched: seeds 1 to 4 for 1 h, seeds 1 and 2 for 3 h ([log](../../logs/test/iteration-094-event-agreement.md)). The [log of one live Client](../../logs/test/iteration-089-one-live-client.log) is for wire v8 and names no commit and no exit code. It was added in `909204b`. |
| `BENCH` | [Close-range delivery, reset recovery and security diagnostics on one pair](BUILD_MEMORY.md#iteration-104-board-runs). On earlier wire-v7 images both roles loaded their credentials, and the Gateway signed in 121.595 ms and 121.653 ms (ERR-075). |
| `FIELD` | None. |

## Readiness

The close-range test of one pair ran after site authorization (B8). A pilot
requires at least B1 to B4, B6 to B8, B10 and a decision on flash rollback
(F12). A release tag also needs a passed CI and nightly run of the exact
commit and the decision of the owner. [CI](CI.md#release)

| Area | Evidence now | Missing | Item |
|---|---|---|---|
| Provisioning, `alora_nvs` | Host test | Installation, migration, an erased default `nvs` | B9, B6 |
| One pair | `BENCH`, close-range confirmed delivery and Gateway restart on `695badbf`, steady delivery on `b07dd535` | Gateway restart in Adaptive Mode on the current image, OLED pages and time to the first `STATUS` line | B1 |
| Security timing and memory | `BENCH`, both roles recorded timing and memory, and Client verification passed the 300 ms limit | | B2 |
| Radio timing | `HOST_SM` | Retune, receive start, drift, time for the application | B3 |
| Several Clients | `HOST_SM` | Four and eight Clients with restarts, and matched fixed-SF7 Gateway | B4 |
| SF rule | `MODEL`, `HOST_SM` | SNR at 50 % loss for each SF | B4, H27 |
| Range and antenna | None | Walk test, antenna gain and matching | B4, M7 |
| Watchdog and radio faults | Host test | A stopped loop and a silent radio on a board | B6 |
| Supply and board labels | None | Current at idle and during TX, SKU, RF variant | B7 |
| RF power, EIRP, duty cycle | Host test of the checks | Site authorization, measurement with instruments | B8, B10 |
| Adaptive Mode on air | `MODEL`, `HOST_SM` | The slots of a live Client on a board, and a comparison with Rotation Mode under the same conditions | B14, B13 |

<a name="requirements-traceability"></a>

## Requirements

The table links each requirement to the checks that cover it. The
[status](#status) dates the last passing runs. Suites are in
`test/<suite>/test_main.cpp`, Python tests in `tools/`. `C` means
`tools/check_consistency.py`. File names without a path are in `src/`. The
last column names what only a board can show, and after "Not tested" what no
test covers. Numbers that are missing belonged to earlier wire versions.

| ID | Requirement | Code | Tests | Open |
|---|---|---|---|---|
| R1 | One modulation. Frequency 902,063 to 927,937 kHz and power −9 to 22 dBm stay inside the board profile. | `radio_config.h`, `board_profile.h`, `sx1262_hardware.cpp` | `test_sx1262_adapter`, `test_role_config`, C | RF output (B10) |
| R2 | One radio: Beacon at SF9, DATA at SF7 to SF10, never two SFs at once | `multiclient_link.cpp`, `radio_driver.*` | `test_radio_driver`, `test_secure_link` | Retune time (B3) |
| R3 | One Beacon for a span of 2 to 32 frames of 7.5 s (Rotation Mode at most 16), with up to 64 entries and 128 table slots, or 62 entries, a list and 216 table slots, at most 32 table slots in a frame, and open slots in the free time. The Gateway checks the whole calendar before it signs, and a Client checks it before it uses a slot. | `beacon_frame.*`, `secure_link.cpp` | `random_valid_tables_round_trip`, `rejects_bad_fields_and_preserves_output`, `test_wire_v9_span`, `lists_end_with_the_frame_numbers_and_go_on_in_a_new_session`, `the_gateway_hears_the_rescue_slot_in_a_pause` | Timing (B3) |
| R4 | Fixed buffers, little-endian fields, 28-byte header, packet up to 237 B | `beacon_frame.*`, `secure_link.cpp` | `test_beacon_frame_v9`, `wire_round_trip_and_authenticated_data_fields` | |
| R5 | Signed Beacon, encrypted and authenticated DATA | `secure_link.*`, `secure_crypto.*` | `rfc3610_ccm_known_answer`, `rfc6979_p256_sha256_known_answer`, `revoked_or_wrong_key_cannot_open_data` | Client verification time (B2) |
| R6, R41 | Refuse Beacons below the Client's stored session floor and same-session frames at or below the frame last accepted in RAM. Refuse a lower Client boot number within a live Gateway session. After a Client reboot the floor can still name an unconfirmed reference. | `secure_link.cpp`, `multiclient_link.cpp` | `replayed_old_session_beacons_are_refused_by_the_session_floor`, `client_session_floor_survives_a_reset`, `beacon_order_survives_losing_the_radio_anchor`, `nearby_session_change_requires_a_confirmed_anchor_to_wait` | B12 and [RR4](THREAT_MODEL.md#residual-risks) |
| R7 | An ACK counts only for one attempt since the last Beacon that the Client heard: same session, span, slot, slot count and boot. An open slot is matched by position and frame. | `secure_link.cpp` | `ack_binds_span_count_slot_session_and_confirmation_at_tx`, `v10_ack_matches_the_second_attempt_and_the_stale_frame`, `late_events_never_produce_a_false_ack` | |
| R8 | Up to 128 registered Clients, each with a slot in every sweep of Rotation Mode | `multiclient_link.cpp` | `full_secure_registry_serves_and_confirms_all_128_clients`, `missed_beacon_launch_keeps_the_rotation_cursor` | Board tests pending (B4) |
| R9 | A packet that is prepared too late is not sent | `radio_driver.*` | `secure_beacon_preparation_overrun_does_not_issue_set_tx`, `scheduled_set_tx_rechecks_deadline_after_rf_switch` | B3 |
| R10, R11 | One image. The records in `alora_nvs` select the role. Missing or invalid records and schema 1 or 2 keep the radio off. | `firmware_runtime.cpp`, `preferences_config_storage.cpp` | `test_runtime`, `test_config_store`, `test_secure_provision.py`, C | B1, B6, B9 |
| R12 | No credential or payload bytes in a log. `V11_DATA_RX` prints the record stream and number of the queue header. | `serial_logger.*`, `multiclient_link.cpp` | `secure_logs_carry_no_payload_or_credential_bytes`, `test_bench_acceptance.py` | |
| R13 | A running board refuses configuration writes | `firmware_runtime.cpp` | `running_node_refuses_config_save_and_registry_overflow` | |
| R14 | No heap or `String` in hot paths, bounded parsing and logging | `provisioning_console.*`, `serial_logger.*` | `test_provisioning_console`, `test_serial_logger`, inspection | Heap and stack (B2) |
| R15 | A loop that stops for 5 s resets the board. Setup cannot cause that reset. | `firmware_runtime.cpp` | `loop_watchdog_starts_after_setup_even_when_the_radio_fails` | The reset (B6) |
| R16 | Display work runs only in windows without a radio slot, with a budget for each step | `oled_status_display.*`, `multiclient_link.cpp` | `gateway_display_stays_off_the_bus_during_beacon_and_data`, `client_display_keeps_out_of_its_radio_windows_and_goes_on_in_search`, `display_step_over_its_budget_stops_the_display` | Duration of a step (B3) |
| R17 | The SF follows the SNR of DATA, corrected by unanswered due polls that DATA of the same boot follows. A loss counts only as far as the SNR margin leaves its result open, and a span that nobody answers is taken back at most twice in a row. | `demand_schedule.h`, `span_schedule.h`, `multiclient_link.cpp` | `firmware_follows_the_model_rule_and_the_bound_over_many_frames`, `announced_misses_count_once_for_each_beacon`, `a_span_that_nobody_answers_is_taken_back`, `the_third_dead_span_in_a_row_counts`, `empty_slots_of_random_samples_do_not_raise_the_sf` | Thresholds (H27) |
| R18 | A slot that the Gateway did not listen to is no evidence of loss | `multiclient_link.cpp` | `late_rearm_after_an_early_packet_is_not_an_unanswered_poll` | `V11_SLOT` prints `not_heard`. |
| R19 | The Client takes its newest record at its slot, also one that is younger than the Beacon, and by turns the first one of the line that is not on its way. Without a record it stays silent. | `multiclient_link.cpp`, `payload_queue.*` | `record_made_after_the_beacon_uses_its_slot`, `empty_payload_is_refused_and_a_backlog_is_announced`, `lost_ack_and_two_restarts_deliver_newest_first_and_drain_the_store` | |
| R20 | The hint counts frames from the start of the frame of the DATA to the next sample. A separate bit announces that another record is ready. | `demand_schedule.h`, `payload_port.h` | `hint_counts_from_the_beacon_start` | Drift (B10) |
| R21 | Every stationary Client delivers after a Gateway start, SF10 included | `demand_schedule.h` | `stationary_128_client_registry_reaches_every_client`, `long_stationary_sweep_reaches_every_client` | First-delivery time (B4) |
| R22, R29, R42 | Offline credentials. The tools refuse ambiguous JSON, missing site inputs, changed images, foreign generations and revoked Clients. | `tools/secure_provision.py`, `tools/install_secure_nvs.py` | `test_secure_provision.py` | B9 |
| R23 | A capture keeps every port and joins into one table | `tools/capture_bench.py`, `tools/capture_join.py` | `test_capture_bench.py`, `test_capture_join.py` | The join and scorer read the events `V11_*`. Scheduled reset recovery and slot-revisit limits still need manual checks (B1 and B14). |
| R24 | Two clean Git builds of one commit give the same image with identical configuration and effective epoch, using one toolchain and host type | `tools/reproducible_build.py` | `test_reproducible_build.py`, nightly | |
| R25 | Current pages match the source | `tools/check_consistency.py` | `test_check_consistency.py` | |
| R26 | Every provisioned setting has a unit, a range and a default. Invalid or newer records keep the radio off. | `device_config.*` | `test_role_config`, `invalid_or_newer_records_fail_closed` | `RF_CONFIG` (B1) |
| R28 | Module layers point down without cycles | All firmware files | `test_architecture.py` | |
| R30 | No transmission without a valid regional profile for band, width, power, EIRP, dwell and duty cycle | `regional_profiles.h`, `rf_compliance.*` | `test_role_config`, `test_regional_profiles.py`, C | Power and EIRP (B10) |
| R31 | Time on air for the whole SX1262 parameter space | `lora_airtime.h` | `test_airtime`, `test_lora_airtime.py` | B10 |
| R32 | Every transmission passes the airtime account before SET_TX. The limit holds in every window for any number of resets. | `airtime_accountant.*`, `radio_driver.cpp` | `exact_window_check_with_resets_and_aborts`, `test_radio_driver`, `duty_cycle_profile_defers_the_first_beacon_after_a_reset` | Duty cycle (B10) |
| R33 | A network whose frames break the profile is refused at start | `beacon_frame.h`, `firmware_runtime.cpp` | `network_whose_frames_break_a_limit_is_refused`, `network_that_cannot_carry_a_sample_keeps_the_radio_off` | With the present profiles the check of the record refuses first, so no valid record reaches the `schedule_*` refusal in `setup()`. Only its rule is tested. |
| R34 | An ACK means application acceptance. A refused record gets none. Storage is reported apart. | `payload_port.h`, `multiclient_link.cpp` | `ack_means_application_acceptance_not_durability`, `sink_refusal_never_acks_and_lost_ack_is_recovered`, `deferred_store_counts_a_record_once_and_polls_for_it_again` | B11 |
| R35, R46 | Bounded queue with explicit refusal, complete recovery from flash, newest value until its DATA leaves. A queue that an outage filled falls to one record or none again, unless the table is crowded (ADR-128). One write removes all acknowledged records. Flash is written until 520 ms before the own slot. | `payload_queue.*`, `flash_record_store.*` | `span_queue_removes_every_acked_record_with_one_write`, `test_delivery`, `test_model_check`, `queue_storage_may_be_written_until_shortly_before_the_slot`, `a_cut_erase_never_blocks_or_changes_the_store`, `a_queue_that_an_outage_filled_empties` | Power cuts (B11), erase time (B3) |
| R36 | A record reaches the application once across retries and Client resets | `record_filter.*` | `lost_ack_resend_reaches_the_application_once`, `store_and_forward_record_is_delivered_once_across_a_client_reset` | Forgotten at a Gateway reset, and after 4 to 256 newer records, depending on the gaps in the numbers ([limits](SCHEDULED_LINK.md#delivery-semantics)) |
| R37 | Repeated abnormal resets hold the radio. Radio restarts are bounded. | `restart_guard.*`, `radio_supervisor.*` | `test_recovery`, `radio_stall_is_bounded_and_recovers` | B11 |
| R38 | The link rules hold under injected faults | `test/support/link_pair.h` | `test_fault_injection` | |
| R39 | A Client accepts a Beacon of its session only on the frame grid. One Beacon may start at most 80 ms plus 100 ppm of the gap late. Consecutive delayed Beacons move the reference by up to 100 ppm of the elapsed time in total ([RR7](THREAT_MODEL.md#residual-risks)). | `multiclient_link.cpp` | `missed_beacon_replay_moves_data_at_most_by_the_tolerance`, `relayed_beacons_shift_the_reference_slowly_and_the_client_recovers` | Drift (B10) |
| R40 | A boot number is stored before the first DATA that uses it and is never used twice | `secure_link.cpp` | `power_loss_after_counter_write_before_tx`, `a_counter_that_reads_back_wrong_is_never_used`, `incarnation_rollover_and_exhaustion`, `new_counter_leaves_room_for_half_a_million_resets` | Power cuts on flash (B11) |
| R43 | A stuck or biased entropy source keeps the radio off | `secure_crypto.cpp` | `stuck_or_biased_entropy_keeps_the_radio_off` | The board's source |
| R44 | Every parser refuses or round-trips hostile input | Codec, record, console and credential loaders | `test_fuzz`, `test_beacon_frame_v9`, `tools/ci/fuzz/` | |
| R45 | With Adaptive Mode and a 32 B ceiling, the bound for 128 Clients is 67 sent Beacons at 1 % and 73 without a limit (33 and 35 if no slot is taken back). At 1 % it is 31 (21) while no waiting Client is blocked by its own limit after rescue DATA. This holds under the assumptions of [Proposition 3](../research/README.md#bound-on-the-wait) | `span_schedule.h`, `wait_bound.py` | `firmware_follows_the_model_rule_and_the_bound_over_many_frames`, `one_live_client_among_many_gets_more_slots_in_adaptive_mode`, `no_client_of_a_full_turn_list_waits_longer_than_the_bound`, `overdue_clients_keep_64_entries_and_refuse_the_list` | B14. `test_schedule_replay` checks Adaptive Mode tables from Gateway logs. |
| R47 | Policy comparisons are planned before the run, paired by seed and reproducible | `tools/v10_study.py`, `tools/v10_joint_study.py`, `tools/v9_study.py`, `tools/experiments/` | `test_v10_study.py`, `test_v10_joint_study.py`, `test_v9_study.py`, `test_experiment_*.py` | |
| R48 | Pull requests run builds, tests, sanitizers, fuzzing and scans | `.github/workflows/`, `tools/ci/` | `test_ci_tools.py` | Merge rules need the owner. [CI](CI.md#owner-settings) |
| R49 | A new boot is confirmed by the echo of the tag of its own DATA. Until then the Client spaces its DATA out. | `secure_link.cpp`, `multiclient_link.cpp` | `simultaneous_new_boots_wait_for_omitted_echoes`, `data_to_an_unconfirmed_session_backs_off` | B12 |
| R50 | The Gateway compares spans whose Beacon the airtime limit allows at its mean rate. A complete table of up to 8 frames takes priority. Otherwise the Gateway scores slots against the squared time to the next Beacon. | `span_schedule.h`, `multiclient_link.cpp` | `no_limit_uses_the_shortest_span`, `test_model_span_frame.py` | B1 |

## Failure modes

CRITICAL is a security breach or silent data corruption. HIGH leaves a board
silent until someone acts. MEDIUM delays delivery or costs airtime until the
control in its row acts. LOW affects diagnostics only. How often each occurs is
NOT MEASURED.

| ID | Failure | Effect | Control | What the operator sees | Severity | Remaining |
|---|---|---|---|---|---|---|
| F1 | The Arduino core formats the default `nvs` | None on role and keys | Records only in `alora_nvs` (ADR-057) | `CONFIG_INVALID` if they are lost | HIGH | Test on a board (B6) |
| F2 | The SX1262 holds BUSY high (ERR-008, ERR-021, ERR-269) | The board falls silent | A command ends after 1 s and one wait of the radio start after 3 s, then a bounded radio restart. Watchdog reset after 5 s without a loop | Reset reason in `status` | HIGH | B6. A lasting fault repeats the reset. |
| F3 | The SX1262 does not answer at boot | Radio off | Bounded detection, watchdog starts after setup, restarts after 3 s, then 1 s and 4 s after the previous attempt, then at least 300 s apart | `RADIO_INIT` with `result=failed`, `RADIO_RESTART`, `RADIO FAULT` | HIGH | Repair. Setup time NOT MEASURED (B1). |
| F4 | A restarted Gateway sends over the old calendar | Lost Beacons or DATA | During the hold some old spans end. Others may outlast it. An Adaptive Gateway can locate the old rescue grid if it hears intact or damaged rescue DATA. Blind Clients on an undetected grid may also keep sending until their rescue limit. | First Beacon and any `V11_SESSION` with `result=old_grid`. [Frame grid](SCHEDULED_LINK.md#frame-grid) | MEDIUM | B1, B4. Overlap on air is NOT MEASURED. |
| F5 | A Beacon is lost | The Client loses its table slots of that span and the ACK of its DATA | A confirmed Client may attempt each record once (at most 64 open attempts) in a reserved open slot if that span was longer than 2 frames and the launch window ends within 480 s of Beacon start. A Client can also use a rescue slot from more than 480 s after Beacon end to 2,400 s after Beacon end, or up to 4 h with a clock estimate. The Gateway filters repeats within its four windows. | `V11_ACK` with `result=unknown` | MEDIUM | Loss rate (B4) |
| F6 | A stalled Gateway loop misses a slot | Would look like RF loss | The slot does not enter the schedule | `V11_SLOT` with `result=not_heard` | MEDIUM | |
| F7 | A Client is off or out of range | Its probes cost slots of others | A probe is due after 15 % of the silence, and within the bound of R45. Other probes take only places that no Client needs. | `unreachable_clients` in `health` | MEDIUM | |
| F10 | The SNR thresholds are wrong for the board | SF too high or too low | Correction from qualifying unanswered polls, at most two for each run, bounded to −1 through +8 dB. `link_recovers_from_a_drop_with_wrong_thresholds` | `sf` in `V11_DATA_RX` and `V11_SLOT`, `snr_db` in `V11_DATA_RX` | MEDIUM | B4, H27 |
| F11 | Serial output or an NVS write blocks the loop (ERR-008) | Late slots | Bounded log queue, at most 128 B to the UART in each loop pass. The role record is saved only before the radio starts, the session number of the Gateway before its first Beacon, the boot number of a Client before its first DATA, the session floor after the first ACK (a failed save again after 600 s, in a quiet window), and the reset history at boot or in a quiet window. | `log_dropped` | MEDIUM | B3 |
| F12 | A flash rollback restores revoked credentials or an old boot number | A revoked Client is accepted, or a boot number repeats. Then new records can be acknowledged as repeats without delivery, and a replayed Beacon can lead to a [used nonce](THREAT_MODEL.md#cryptographic-design). | New generation for all boards after a restore | None | HIGH | [Procedure](OPERATIONS.md#replace-or-revoke-credentials). No rollback counter (ADR-074). |
| F13 | Altered or replayed packets | Forged control or DATA | Signature, tags, session and boot numbers | `auth_drops` | CRITICAL if it failed | A compromised Gateway is out of scope. |
| F14 | Wrong RF variant, no antenna, weak supply | PA damage, brownouts | [Bench safety](../../AGENTS.md#boards-and-rf) | Reset reason | HIGH | B7 |
| F15 | Record and credential generation disagree | Provisioning, radio off | `AL08` credentials bind the RF settings (ADR-086) | `security_profile_mismatch` | HIGH | Older `AL07` credentials only warn (TD11). |
| F16, F17 | A record schema that the image does not accept, or schema 1 or 2 without a profile | Radio off | Refusal at boot | `CONFIG_INVALID`, `rf_profile_missing` | HIGH | [Add a profile](OPERATIONS.md#add-a-regional-rf-profile-to-an-older-record) |
| F18 | A reset under a duty-cycle limit | Silence of 233 to 311 s for DATA of 32 B and up to 347 s for a Beacon, at 1 % in 1 h | The account starts empty (ADR-115) | `airtime_wait=1`, `AIR WAIT` | MEDIUM | Repeated resets keep the board silent (TD13). |
| F19 | Wrong antenna gain, feeder loss or missing band filter in the record | EIRP or filter differs from the site rules | Values shown at boot | `RF_PROFILE` | HIGH | The operator checks the installation (B8, B10). |
| F20, F23 | A Beacon is replayed, in its session or from an older one | DATA at the wrong time | Frame grid, session floor and a newer-frame check before radio recovery can drop the session | None in the log | LOW | Bound of R39. A Client without a floor sends at a growing distance until its tag is echoed. |
| F21 | Resets in a loop | Repeated transmissions | Hold from the third reset, 30 s to 15 min | `mode=RESTART_HOLD` | MEDIUM | B11 |
| F22 | The Gateway resets after acceptance and before storage | The sample is lost | Durable sink at the Gateway (ADR-067) | None | HIGH | One Gateway, no redundancy |
| F24 | A crashed board is lost or stolen | An old core dump can hold keys (ERR-108) | New dumps suppressed (ADR-082), flash erase at end of use | None | MEDIUM | [Procedure](OPERATIONS.md#migrate-or-roll-back-firmware) |
| F25 | A Client loses its flash or its board is replaced, and it starts with a lower random boot number | The Gateway refuses its DATA until the Gateway restarts | New generation, or a Gateway restart | `lower_boots`, `auth_drops` | HIGH | [Procedure](OPERATIONS.md#replace-a-defective-client-board) |

## Known gaps

| ID | Severity | Gap | Next | Item |
|---|---|---|---|---|
| TD1 | HIGH | No measurement on the current image | Bench work | B9, B1, B6, B2 to B4 |
| TD2 | MEDIUM | The SNR thresholds of the SF rule are assumed | Measure the SNR at 50 % loss for each SF | B4, H27 |
| TD3 | MEDIUM | Packet preparation and radio recovery can wait on BUSY (ERR-146) | Measure preparation and launch | B3, B6 |
| TD4 | MEDIUM | No protection against flash rollback | Deferred by the owner (ADR-074) | H12 |
| TD6 | MEDIUM | After a Gateway restart every Client starts again at SF9 and the Gateway knows no report rate | Measure the first delivery, then model a saved state | H28 |
| TD7 | LOW | Waits in serial output and NVS writes are not measured | Measure both in the slot timing run | B3 |
| TD8 | LOW | The same image is shown only for the commits that nightly built | Repeat for the release commit | [Reproducible images](../agents/VERIFY.md#reproducible-images) |
| TD10 | LOW | The contention baseline has no matching security and feedback | Match both before any claim across protocols | H5 |
| TD11 | LOW | `AL07` credentials carry no profile digest. Boot warns with `legacy_unbound_profile`. | Provision again with an `AL08` generation | [Steps](OPERATIONS.md#replace-or-revoke-credentials) |
| TD12 | MEDIUM | Power allowance 1.0 dB, radio guard 80 ms, retune lead 20 ms, clock guard 1.5 to 48 ms for each slot, 20 ms for the application, 400 ms at the end of the frame and the verification time are provisional | Measure | B2, B3, B10 |
| TD13 | LOW | No stored airtime record, so each reset costs a wait of 4 to 6 min at 1 % and the long-run share is 0.91 to 0.92 % | Deferred. Reopen when a clock that survives a power cycle is available. Needs an ADR. | none |
| TD14 | LOW | With equal EIRP the SF9 downlink has 2.5 dB less margin than SF10 DATA | Accepted: a Beacon at SF10 takes about 1.8 times the airtime. Clients that miss the Beacon have a rescue slot (ADR-120, ADR-122). Reopen if B4 shows loss at the limit. [Coverage](RF_PROFILES.md#control-and-data-coverage) | B4 |
| TD15 | LOW | The Beacon check, the clock guard of the slots and the room of the rescue slot assume up to 100 ppm relative drift. At 32 B the rescue slot allows 326.960 ms on each side, including 60 ms for Beacon launch. A measured clock assumes 7 ppm of change in up to 4 h | Measure and set the bound | B10 |
| TD16 | LOW | The wire format does not tell the Client that a sample is stored | Accepted: acknowledge in the application. Not part of wire v11. Reopen with the next one. | none |
| TD17 | LOW | The session and boot numbers are in plaintext flash | Flash encryption, deferred (ADR-074) | H18 |
| TD19 | LOW | The Gateway estimates the age of a record from its reception. In the model the time of generation gave up to 4 % younger data with 128 Clients under a 1 % limit. | Not part of wire v11. Reopen with the next one | none |
| TD20 | MEDIUM | The Gateway has to receive at SF10 in the whole room of the rescue slot. Preamble search and retune across that room are NOT MEASURED | Measure | B3 |
