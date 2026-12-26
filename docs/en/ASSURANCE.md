# Assurance

[Home](../../README.md) · [Protocol](SCHEDULED_LINK.md) · [Open work](../agents/STATE.md#open-work) · [Error log](ERROR_LOG.md)

Evidence for firmware `0.3.0-alpha.1`.

## Status

**HARDWARE VALIDATION PENDING.** The current release has no saved
measurement on boards or in the field.

<!-- current-state:start -->
| Check | Result |
|---|---|
| Firmware / protocol | `0.3.0-alpha.1` / `7` |
| Board | Heltec WiFi LoRa 32 V3.4, ESP32-S3 with SX1262 |
| Default image | `heltec_wifi_lora_32_V3_secure`: 58,624 B static RAM, 472,532 B flash. [Build, iteration 088](../../logs/build/iteration-088-verified-build.log) |
| Native tests | 460/460 with [default options](../../logs/test/iteration-088-verified-native.log) and 460/460 with the [three SF options](../../logs/test/iteration-088-verified-native-sf-options.log), iteration 088 |
| Python tests | 311/311, [iteration 088](../../logs/test/iteration-088-verified-python.log) |
| Toolchain | PlatformIO 6.2.0, Espressif32 55.3.311, Arduino ESP32 3.3.11, Xtensa 14.2.0+20260121, RadioLib 7.8.1 |
| Field test | Radio range and timing measurements pending |
<!-- current-state:end -->

| Type of evidence | What exists for this release |
|---|---|
| `ANALYTICAL` | Frame time budget, sweep times, time on air and duty-cycle capacity. [Protocol](SCHEDULED_LINK.md#frame-capacity) |
| `MODEL` | Both modes, their variants and the SF rules over a modeled channel. [Research report](../research/README.md) |
| `HOST_SM` | The firmware state machines with up to 128 Clients over a simulated channel, with loss, stalls, replays and resets. [Research report](../research/README.md) |
| `BENCH` | None. On earlier wire-v7 images both roles loaded their credentials, and the Gateway signed in 121.595 ms and 121.653 ms (ERR-075). |
| `FIELD` | None. |

## Readiness

The release is ready for the test of one pair (B1) after the site is
authorized (B8). It is not ready for a pilot. That needs at least B1 to B4,
B6 to B8, B10 and a decision on flash rollback (F12). A release tag also
needs a passed CI and nightly run of the exact commit and the decision of
the owner. [CI](CI.md#release)

| Area | Evidence now | Missing | Item |
|---|---|---|---|
| Provisioning, `alora_nvs` | Host test | Installation, migration, an erased default `nvs` | B9, B6 |
| One pair | Host test | Three deliveries and one Gateway restart | B1 |
| Security timing and memory | Earlier image only | Client verification, stack, heap | B2 |
| Radio timing | `HOST_SM` | Retune, receive start, drift | B3 |
| Several Clients | `HOST_SM` | One, four and eight Clients with restarts | B4 |
| SF adaptation | `MODEL`, `HOST_SM` | Measured SNR thresholds and Request-to-DATA offset | B4, H27 |
| Range and antenna | None | Walk test, antenna gain and matching | B4, M7 |
| Watchdog and radio faults | Host test | A stopped loop and a silent radio on a board | B6 |
| Supply and board labels | None | Current at idle and during TX, SKU, RF variant | B7 |
| RF power, EIRP, duty cycle | Host test of the checks | Site authorization; measurement with instruments | B8, B10 |
| Freshness Mode on air | `MODEL`, `HOST_SM` | Comparison with Rotation Mode under the same conditions | B13 |

<a name="requirements-traceability"></a>

## Requirements

The table links each requirement to the checks that cover it. The
[status](#status) dates the last passing runs. Suites are in
`test/<suite>/test_main.cpp`, Python tests in `tools/`. `C` means
`tools/check_consistency.py`. File names without a path are in `src/`. The
last column names what only a board can show, and after "Not tested" what no
test covers.

| ID | Requirement | Code | Tests | Open |
|---|---|---|---|---|
| R1 | One modulation. Frequency 902,063 to 927,937 kHz and power −9 to 22 dBm stay inside the board profile. | `radio_config.h`, `board_profile.h`, `sx1262_hardware.cpp` | `test_sx1262_adapter`, `test_role_config`, C | RF output (B10) |
| R2 | One radio: control at SF9, DATA at SF7 to SF10, never two SFs at once | `multiclient_link.cpp`, `radio_driver.*` | `test_radio_driver`, `test_secure_link` | Retune time (B3) |
| R3 | 15 s frame, 20 ms retune lead, 80 ms receive half-window, at most 8 Clients | `multiclient_protocol.*` | `test_rotation`, `test_secure_link` | Timing (B3) |
| R4 | Fixed buffers, little-endian fields, 28-byte header, 96-byte inner frame, packet up to 237 B | `frame_codec.*`, `secure_wire.h` | `test_frame_codec`, `test_secure_link` | |
| R5 | Signed control, authenticated Requests, encrypted DATA | `secure_link.*`, `secure_crypto.*` | `rfc3610_ccm_known_answer`, `altered_beacon_request_grant_ack_and_data_are_rejected` | Client verification time (B2) |
| R6, R41 | No replay across restarts. Beacons of an older session are refused. | `secure_link.cpp`, `multiclient_link.cpp` | `old_grant_cannot_activate_a_restarted_client`, `replayed_old_session_beacons_are_refused_by_the_session_floor`, `client_session_floor_survives_a_reset` | B12 |
| R7 | Up to four attempts. A retry sends the same bytes. | `multiclient_link.cpp` | `secure_exchange_and_retry_reuse_ciphertext`, `randomized_secure_soak_keeps_slots_and_ack_meaning`, `eight_secure_clients_continue_through_grant_and_bitmap_loss` | B4 |
| R8 | Up to 128 registered Clients, each polled once per sweep in Rotation Mode | `multiclient_protocol.*` | `full_secure_registry_serves_each_of_128_clients_once_per_sweep` | Only a pair has run (B4) |
| R9 | A slot that is prepared too late is skipped without SET_TX | `radio_driver.*` | `missed_crypto_deadline_does_not_start_radio_tx` | B3 |
| R10, R11 | One image. The records in `alora_nvs` select the role. Missing or invalid records and schema 1 or 2 keep the radio off. | `firmware_runtime.cpp`, `preferences_config_storage.cpp` | `test_runtime`, `test_config_store`, `test_secure_provision.py`, C | B1, B6, B9 |
| R12 | No credential or payload bytes in a log | `serial_logger.*`, `multiclient_link.cpp` | `secure_logs_carry_no_payload_or_credential_bytes` | |
| R13 | A running board refuses configuration writes | `firmware_runtime.cpp` | `running_node_refuses_config_save_and_registry_overflow` | |
| R14 | No heap or `String` in hot paths, bounded parsing and logging | `provisioning_console.*`, `serial_logger.*` | `test_provisioning_console`, `test_serial_logger`, inspection | Heap and stack (B2) |
| R15 | A loop that stops for 5 s resets the board. Setup cannot cause that reset. | `firmware_runtime.cpp` | `loop_watchdog_starts_after_setup_even_when_the_radio_fails` | The reset (B6) |
| R16 | Display work runs only in windows without a radio slot, with a budget for each step | `oled_status_display.*`, `multiclient_link.cpp` | `gateway_display_stays_off_the_bus_during_beacon_and_requests` | Not tested: the Client windows, the Gateway after the Grant, the stop after a step over 10 ms. Duration of a step (B3) |
| R17, R19 | A changed DATA SF is a trial with a receipt, rollback and a limit | `adr_policy.*` | `test_adr_policy`, `test_secure_link` | B4 |
| R18 | A slot that the Gateway did not listen to is no evidence of loss | `multiclient_link.cpp` | `gateway_stall_across_a_primary_slot_does_not_train_adr` | Not tested: a fault later in the frame (TD18) |
| R20 | After an outage a Client resumes at its confirmed SF | `adr_policy.cpp` | `returning_client_resumes_its_confirmed_sf_after_an_outage` | B4 |
| R21 | Every stationary Client delivers within 400 frames of a Gateway start, SF10 included | `adr_policy.cpp` | `stationary_128_client_registry_reaches_every_client` | First-delivery time (B4) |
| R22, R29, R42 | Offline credentials. The tools refuse ambiguous JSON, missing site inputs, changed images, foreign generations and revoked Clients. | `tools/secure_provision.py`, `tools/install_secure_nvs.py` | `test_secure_provision.py` | B9 |
| R23 | A capture keeps every port and joins into one row per Client and frame | `tools/capture_bench.py`, `tools/capture_join.py` | `test_capture_bench.py`, `test_capture_join.py` | B1 |
| R24 | Two clean Git builds of one commit give the same image with identical configuration and effective epoch, using one toolchain and host type | `tools/reproducible_build.py` | `test_reproducible_build.py`, nightly | |
| R25 | Current pages match the source | `tools/check_consistency.py` | `test_check_consistency.py` | |
| R26 | Every provisioned setting has a unit, a range and a default. Invalid or newer records keep the radio off. | `device_config.*` | `test_role_config`, `invalid_or_newer_records_fail_closed` | `RF_CONFIG` (B1) |
| R27 | Every payload ceiling from 1 to 64 B fits a frame for the full registry | `multiclient_protocol.*` | `every_payload_ceiling_serves_the_full_registry_at_each_sf` | |
| R28 | Module layers point down without cycles | All firmware files | `test_architecture.py` | |
| R30 | No transmission without a valid regional profile for band, width, power, EIRP, dwell and duty cycle | `regional_profiles.h`, `rf_compliance.*` | `test_role_config`, `test_regional_profiles.py`, C | Power and EIRP (B10) |
| R31 | Time on air for the whole SX1262 parameter space | `lora_airtime.h` | `test_airtime`, `test_lora_airtime.py` | B10 |
| R32 | Every transmission passes the airtime account before SET_TX. A reset cannot reopen the limit. | `airtime_accountant.*`, `radio_driver.cpp` | `test_radio_driver`, `duty_cycle_profile_defers_the_first_beacon_after_a_reset` | Duty cycle (B10) |
| R33 | A network whose frames break the profile is refused at start | `multiclient_protocol.cpp` | `schedule_feasibility_rejects_frames_the_rules_cannot_hold` | Not tested: the refusal in `setup()` |
| R34 | An ACK means application acceptance. Storage is reported apart. | `payload_port.h`, `multiclient_link.cpp` | `ack_means_application_acceptance_not_durability` | B11 |
| R35, R46 | Bounded queue with explicit refusal, complete FIFO recovery, newest value until a Request commits it | `payload_queue.*`, `flash_record_store.*` | `test_delivery`, `test_model_check` | Power cuts (B11) |
| R36 | A record reaches the application once across retries and Client resets | `record_filter.*` | `lost_ack_resend_reaches_the_application_once`, `store_and_forward_record_is_delivered_once_across_a_client_reset` | Forgotten at a Gateway reset |
| R37 | Repeated abnormal resets hold the radio. Radio restarts are bounded. | `restart_guard.*`, `radio_supervisor.*` | `test_recovery`, `radio_stall_is_bounded_and_recovers` | B11 |
| R38 | The link rules hold under injected faults | `test/support/link_pair.h` | `test_fault_injection` | |
| R39 | A Client accepts a Beacon of its session only on the frame grid. A replay moves its calendar by at most 80 ms plus 100 ppm of the gap. | `multiclient_link.cpp` | `missed_beacon_replay_moves_the_request_at_most_by_the_tolerance` | Drift (B10) |
| R40 | The initial Request SF follows the reserved DATA profile, with a minimum of SF9. A boost can give a Client an SF10 Request while its DATA profile is lower. The Client follows the Beacon. | `multiclient_protocol.*` | `client_beyond_sf9_uplink_joins_through_an_sf10_request_slot` | Link margin (B4) |
| R43 | A stuck or biased entropy source keeps the radio off | `secure_crypto.cpp` | `stuck_or_biased_entropy_keeps_the_radio_off` | The board's source |
| R44 | Every parser refuses or round-trips hostile input | Codec, record, console and credential loaders | `test_fuzz`, `test_frame_codec`, `tools/ci/fuzz/` | |
| R45 | Every group fits its frame. Freshness Mode polls every Client again within `2 × sweep + N − 1` sent frames of one session, with the largest sweep in the interval. | `freshness_scheduler.*` | `test_scheduler` | B13 |
| R47 | Policy comparisons are planned before the run, paired by seed and reproducible | `tools/experiments/` | `test_experiment_*.py` | |
| R48 | Pull requests run builds, tests, sanitizers, fuzzing and scans | `.github/workflows/`, `tools/ci/` | `test_ci_tools.py` | Merge rules need the owner. [CI](CI.md#owner-settings) |

## Failure modes

CRITICAL is a security breach or silent data corruption. HIGH leaves a board
silent until someone acts. MEDIUM delays delivery or costs airtime until the
control in its row acts. LOW affects diagnostics only. How often each occurs is
NOT MEASURED.

| ID | Failure | Effect | Control | What the operator sees | Severity | Remaining |
|---|---|---|---|---|---|---|
| F1 | The Arduino core formats the default `nvs` | None on role and keys | Records only in `alora_nvs` (ADR-057) | `CONFIG_INVALID` if they are lost | HIGH | Test on a board (B6) |
| F2 | RadioLib waits on BUSY without a timeout (ERR-021) | The board falls silent | Watchdog reset after 5 s | Reset reason in `status` | HIGH | B6. A lasting fault repeats the reset. |
| F3 | The SX1262 does not answer at boot | Radio off | Bounded detection, watchdog starts after setup, restarts after 3 s, then 1 s and 4 s after the previous attempt, then at least 300 s apart | `RADIO_INIT` with `result=failed`, `RADIO_RESTART`, `RADIO FAULT` | HIGH | Repair. Setup time NOT MEASURED (B1). |
| F4 | A restarted Gateway sends over the old calendar | Collisions for one frame | One silent period (ADR-052) | First Beacon after about 15 s | MEDIUM | B1 |
| F5 | A Grant or bitmap is lost | A slot or a confirmation is missed | Retry rounds, cumulative bitmap | Client result `UNKNOWN` | MEDIUM | Loss rate (B4) |
| F6 | A stalled Gateway loop misses a slot | Would look like RF loss | The sample is left out of the SF policy | `rx_window_unobserved` | MEDIUM | |
| F7, F8 | A trial of a lower SF gets no receipt, or the Client is lost during it | SF that the Client cannot reach | Trial limit, return to the confirmed SF | Link sample | MEDIUM | |
| F9 | A Client keeps a higher SF than it needs (ERR-092) | Longer poll gaps for others | Option `ADAPTIVE_LORA_EARLY_DOWNSHIFT` | Link sample | MEDIUM | B4, H9 |
| F10 | SNR thresholds and offset are not calibrated | SF too high or too low | Trials, receipts, rollback | Link sample | MEDIUM | B4, H27 |
| F11 | Serial output or an NVS write blocks the loop (ERR-008, ERR-010) | Late slots | Bounded log queue. The role record is saved only before the radio starts, the session number of the Gateway before its first Beacon, and the reset history at boot or in a quiet window. A Client saves the session floor after the first Grant of a new session, before its DATA slot. | `log_dropped`, `floor_saved` | MEDIUM | B3 |
| F12 | A flash rollback restores revoked credentials | A revoked Client is accepted | New generation for all boards after a restore | None | HIGH | [Procedure](OPERATIONS.md#replace-or-revoke-credentials). No rollback counter (ADR-074). |
| F13 | Altered or replayed packets | Forged control or DATA | Signatures, tags, session numbers | `V3_DROP` | CRITICAL if it failed | A compromised Gateway is out of scope. |
| F14 | Wrong RF variant, no antenna, weak supply | PA damage, brownouts | [Bench safety](../../AGENTS.md#boards-and-rf) | Reset reason | HIGH | B7 |
| F15 | Record and credential generation disagree | Provisioning, radio off | `AL08` credentials bind the RF settings (ADR-086) | `security_profile_mismatch` | HIGH | Older `AL07` credentials only warn (TD11). |
| F16, F17 | A record schema that the image does not accept, or schema 1 or 2 without a profile | Radio off | Refusal at boot | `CONFIG_INVALID`, `rf_profile_missing` | HIGH | [Add a profile](OPERATIONS.md#add-a-regional-rf-profile-to-an-older-record) |
| F18 | A reset under a duty-cycle limit | Silence for one window, up to 3,656.25 s at 1 h | Full charge at boot | `airtime_wait=1`, `AIR WAIT` | MEDIUM | Repeated resets keep the board silent (TD13). |
| F19 | Wrong antenna gain, feeder loss or missing band filter in the record | EIRP or filter differs from the site rules | Values shown at boot | `RF_PROFILE` | HIGH | The operator checks the installation (B8, B10). |
| F20, F23 | A Beacon is replayed, in its session or from an older one | A Request at the wrong time | Frame grid, session floor | `beacon_off_lattice` | LOW | Bound of R39. A Client without a floor only backs off. |
| F21 | Resets in a loop | Repeated transmissions | Hold from the third reset, 30 s to 15 min | `mode=RESTART_HOLD` | MEDIUM | B11 |
| F22 | The Gateway resets after acceptance and before storage | The sample is lost | Durable sink at the Gateway (ADR-067) | None | HIGH | One Gateway, no redundancy |
| F24 | A crashed board is lost or stolen | An old core dump can hold keys (ERR-108) | New dumps suppressed (ADR-082), flash erase at end of use | None | MEDIUM | [Procedure](OPERATIONS.md) |

## Known gaps

| ID | Severity | Gap | Next | Item |
|---|---|---|---|---|
| TD1 | HIGH | No measurement on the current image | Bench work | B9, B1, B6, B2 to B4 |
| TD2 | HIGH | `requiredSnrDb` is provisional and `dataOffsetDb` is zero | Estimate both from captures with `tools/adr_shadow.py` | B4, H27 |
| TD3 | MEDIUM | Packet preparation and radio recovery can wait on BUSY (ERR-146) | Measure preparation and launch | B3, B6 |
| TD4 | MEDIUM | No protection against flash rollback | Deferred by the owner (ADR-074) | H12 |
| TD5 | MEDIUM | A high SF is released late by default (ERR-092) | Field comparison under the same conditions | H9 |
| TD6 | MEDIUM | A Gateway restart loses the confirmed SF of each Client | Measure the first delivery, then model a saved hint | H28 |
| TD7 | LOW | Waits in serial output and NVS writes are not measured | Measure both in the slot timing run | B3 |
| TD8 | LOW | The same image is shown only for the commits that nightly built | Repeat for the release commit | [Reproducible images](../agents/VERIFY.md#reproducible-images) |
| TD10 | LOW | The contention baseline has no matching security and feedback | Match both before any claim across protocols | H5 |
| TD11 | LOW | `AL07` credentials carry no profile digest. Boot warns with `legacy_unbound_profile`. | Provision again with an `AL08` generation | [Steps](OPERATIONS.md) |
| TD12 | MEDIUM | Power allowance 1.0 dB, radio guard 80 ms, retune lead 20 ms and verification time are provisional | Measure | B2, B3, B10 |
| TD13 | MEDIUM | No stored airtime record, so each reset costs one full window | Deferred. Reopen when a clock that survives a power cycle is available. Needs an ADR. | none |
| TD14 | LOW | With equal EIRP the SF9 downlink has 2.5 dB less margin than SF10 DATA | Accepted: SF10 control costs 81 % more control airtime. Reopen if B4 shows loss at the limit. [Coverage](RF_PROFILES.md#control-and-data-coverage) | B4 |
| TD15 | LOW | The Beacon check assumes 100 ppm drift | Measure and set the bound | B10 |
| TD16 | LOW | Wire v7 does not tell the Client that a sample is stored | Accepted: acknowledge in the application. Reopen with the next wire version. | none |
| TD17 | LOW | The session order is in plaintext flash | Flash encryption, deferred (ADR-074) | H18 |
| TD18 | LOW | No test in the tree runs the page order, the redraw during `SEARCH` and the restart of the display after a bus error, a failed ACK bitmap at the Gateway (ERR-035), or the SF policy after a late fault in a frame (ERR-063) | Port the tests of `v0.2.0-alpha.7` to wire v7 | none |
