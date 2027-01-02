# Threat model

[Home](../../README.md) · [Security policy](../../SECURITY.md) · [Operations](OPERATIONS.md) · [Protocol](SCHEDULED_LINK.md) · [Assurance](ASSURANCE.md)

Trust boundaries, controls and residual risks apply to firmware
`0.4.0-alpha.1`, wire v11 (`schedule_version=8`). IEC 62443-4-2,
IEC 62443-3-3 and ETSI EN 303 645 supplied the topics. The project claims no conformity or security level. An independent
assessment is still pending.

## System and trust boundaries

One Gateway and up to 128 registered Clients share one LoRa channel. An
operator creates the credentials on an offline computer and installs them
over USB.

| Boundary | What crosses it | Who is trusted |
|---|---|---|
| B1 Radio channel | Every packet | Nobody. Anyone in range can listen, send, replay, delay and jam. |
| B2 USB port | Console, firmware upload, flash access | The person who holds the board |
| B3 Flash | Role, keys, session numbers and stored samples as plaintext | The board |
| B4 Provisioning computer | Keys, images, `generation.json` | The operator |
| B5 Gateway application callback | Accepted samples and record IDs | The application |
| B6 Build and dependencies | Toolchain, ESP-IDF, Mbed TLS, RadioLib | Fixed versions. [List](../../SECURITY.md#dependency-security-inventory) |

## Attackers

| Attacker | Can | Cannot, under the assumptions |
|---|---|---|
| T1 Listener | Record packets, IDs, sizes and times | Read samples or learn keys |
| T2 Active radio attacker | Send, replay, delay and jam | Forge a Beacon or DATA |
| T3 Attacker with the key of one Client | Send as that Client, jam, read DATA of this Client recorded earlier under the same generation (no forward secrecy) | Sign a Beacon, act as another Client or read its DATA |
| T4 Person with access to a board | Read and write flash, read the console, install firmware | No limit: flash encryption and Secure Boot are off |
| T5 Operator mistake | Try an old generation or a revoked Client | Pass the installer checks without an explicit option |

Outside this model: a compromised Gateway, attacks on the provisioning
computer, a compromised dependency, power and electromagnetic side channels,
and prevention of jamming.

## Assumptions

- S1 The provisioning computer is offline and trusted.
- S2 The ESP32-S3 entropy source gives enough entropy for one random
  generator seed per boot. The firmware detects only a stuck or biased one.
- S3 Mbed TLS 3.6.6 implements its primitives correctly.
- S4 The clocks of two boards differ by less than 100 ppm. NOT MEASURED.
- S5 The Gateway is not compromised.
- S6 Attackers have no physical access to a deployed board.

## Cryptographic design

| Message | Protection | Separation and freshness |
|---|---|---|
| Beacon | ECDSA P-256 with SHA-256, deterministic nonce (RFC 6979) | The signature covers the credential generation, the header with session and frame number, the body and a 16 B random epoch of the session. |
| Acknowledgment in the Beacon | The same signature | It names the acknowledged span, its table slots and the frames of the open receptions. The Client checks the epoch and the session, and that its list of attempts belongs to its present boot. For a table slot it compares the span, the number of slots and the slot, for an open slot its registry position and the frame. DATA sent before the boot was confirmed also needs the echo of its tag. The record is known only to the Client. |
| DATA | AES-128-CCM, 128-bit tag (NIST SP 800-38C), key from HKDF (RFC 5869) with label `Adaptive-LoRa/v11/data` | The key depends on the Client key, generation, epoch and boot number. The nonce is boot number and frame number. The frame number is that of the frame in which the DATA is sent. Header, slot, SF, length, flags, boot number and announced sample time are authenticated. |

- **Boot number.** It has 32 bits. The high 20 bits are a counter in flash that rises
  before the first DATA after each reset. The low 12 bits rise in RAM each time
  the Client loses its time reference. When they are used up, the flash counter rises. A
  counter that is not there yet starts at a random value in the lower half. If the write fails or
  reads back wrong, the Client sends nothing.
- **Nonces.** A Client encrypts at most one DATA for a frame number, and a failed
  attempt uses the number up, in a table slot and in an open slot. A repeat in a later frame is encrypted again with
  the new frame number. Another epoch gives another key, and a change of the
  epoch also raises the boot number. No pair of key and nonce covers two plaintexts,
  also after a reset. If `alora_nvs` of the Gateway is
  replaced, the session number can repeat, but the epoch is random and new, under S2. If `alora_nvs` of a Client
  is erased, its boot counter starts at a random value, which is an old one with a chance of 1 in 524,287 for each earlier value. A repeated nonce
  then also needs the same Gateway epoch and the same frame number.
  The exception is an older copy of `alora_nvs` written back to a Client. Its boot number then repeats. If the Client
  also gets a recorded Beacon of the same session, it can encrypt a second plaintext with a used key and nonce.
  The boot number also names the record stream, so a Gateway that still remembers it takes new records for
  repeats and acknowledges them without delivery. The installer refuses a lower counter within a generation.
  It cannot see a direct flash write (RR6). A new generation has new keys.
- **First DATA.** The Client sends it without proof that a live Gateway is present
  (ADR-111). The Gateway answers with the first 8 B of the tag, and only this echo
  confirms the boot. Before that an acknowledgment bit alone does not remove a record.
  The pauses between attempts double up to 16 frames.
- **Lower boot number.** Within a session the Gateway refuses DATA with a boot number
  below the last one of this Client. If the packet is authentic, it counts and logs it
  as a possible second board with the same image. The Client cannot see this (ERR-256).
- **Counters.** After frame number `UINT32_MAX` the Gateway starts a new
  session. After session number `UINT32_MAX` it refuses to start and needs
  new credentials. The flash counter of a Client allows at least 524,000 resets
  from its first start (ERR-171).
- **Failure.** If the role, credentials, RF profile, Gateway session number
  or entropy check fails, the board sends nothing. A Client that cannot read
  its stored `session_floor`, or whose `alora_nvs` was erased, uses 0. It
  still works, but loses the protection of TH3 until it confirms a session.
- **Cost.** Security adds 80 B to a Beacon, and 20 B to DATA: the tag and the boot
  number.
- **Time.** The frame reserves 200 ms per signature, 300 ms per
  verification and 40 ms per symmetric operation. Signing took 121.595 ms on
  one Gateway with an earlier image (ERR-075). Verification on a Client is
  NOT MEASURED. `SECURITY_TIMING` reports the longest times.

The list, the 216 slots, the rescue slot and its rule are inside the signed body or follow from it, and add no key or packet type.

[Wire format](SCHEDULED_LINK.md#secure-wire-v9)

## Threats and controls

| ID | Threat | Control | Status |
|---|---|---|---|
| TH1 | T2 forges a schedule or an acknowledgment | Signature over generation, session, header and body | Controlled |
| TH2 | T2 replays a Beacon of the current session later | Beacon must start on the 7.5 s frame grid (ADR-069) | One Beacon is accepted at most 80 ms plus 100 ppm of the time since the last Beacon late. Over consecutive delayed Beacons the 100 ppm part adds up. After up to 4 h on a measured clock this is 1.52 s. A Client without a time reference accepts any delay for the first Beacon. A late Beacon can also enter the clock measurement. The next Beacon that starts more than 80 ms + 60 ms × gap / baseline + 7 ppm × gap off the measured clock ends the measurement ([protocol](SCHEDULED_LINK.md#measured-clock), ERR-274). See RR7. |
| TH3 | T2 replays a Beacon of an older session | The Client refuses session numbers below the stored `session_floor` or below the latest session seen in RAM (ADR-071). | A Beacon at the stored floor can still set an unconfirmed time reference after a Client reset. A verified newer session can replace that reference. See RR4. |
| TH4 | T2 replays DATA, or an acknowledgment for other DATA | DATA: session, frame, slot and boot number, one DATA per slot and at most one from each Client in a frame. Acknowledgment: compared with the transmissions of the Client since its last Beacon, and for a new boot with the echo of its own tag. | Controlled |
| TH5 | T3 sends as another Client | One key per Client | Controlled |
| TH6 | T3 sends more than its share or announces false sample times | One DATA per slot. Every other Client keeps the [bound on its wait](../research/README.md#bound-on-the-wait) whatever a Client announces. Revocation. | Table slots: a false announcement can take the slots that others do not need for the bound. Open slots: a registered Client can fill them in every frame and destroy the packets of others there. The table does not depend on them. The rescue slot has one place in a frame, so one registered Client can block it for all. A registered Client that stays silent on purpose can change the rule of the slot, up to one in each frame. |
| TH7 | T2 floods packets to use Client CPU time | Header, session and applicable frame-grid checks precede signature verification. | Packets that pass these checks can still reach verification. The Client has no general pre-verification rate limit. |
| TH8 | T2 replays Beacons to use Client airtime, or replays one before a radio restart to end a session | As TH2 and TH3, growing pauses for an unconfirmed session, and one attempt for each record between two accepted Beacons as long as that attempt is among the last 64. A Beacon that the Client accepted before, or one without a valid signature, does not make a radio restart drop the session. A signed one that the Client missed and that comes late does, because it looks like a wrong time reference. | Limited by pauses of up to 16 frames. In the test at most 6 DATA in 40 replayed Beacons. The rescue slot lets a Client send at SF10 after one signed Beacon, without a second one or an echo. This is accepted: who can record one Beacon can record two, so the stricter rule stops nobody. With the Gateway off, a new 32 B record each 20 s and no transmit-time limit, one replayed Beacon cost 15 SF10 packets with the rescue slot in every 3rd frame and 19 with one in each frame, all within 2,400 s. A replayed chain of 28 Beacons over 6,480 s also gives the Client a clock measurement. It then sent 91 and 115 packets in 4 h, with 21.6 s and 25.0 s of airtime in the busiest hour (`HOST_SM`). 64 B would cost 32.1 s (calculated), below the 36 s of a 1 % limit. Under a limit of 0.5 % (18 s) the airtime account has to hold the Client back (NOT TESTED). A late replay that does not fit the measured clock ends the measurement of an honest Client. The rescue slot then ends after 2,400 s, not 4 h, until 900 s of Beacons give a new one. This can be repeated, and it only makes the Client send less. In wire v10 no nonce repeated in 10 runs with replays and 12 random runs, and after the Gateway came back the Client had its first DATA after 31 s in each replay run and after at most 213 s in the random runs. A Client with a confirmed reference still refuses the replay (ERR-103). |
| TH9 | Malformed packets, records or console input | Fixed buffers, length checks, fuzz tests with ASan and UBSan in CI | Controlled in the tested inputs |
| TH10 | Weak entropy at boot | Check before use, deterministic signatures | Depends on S2 |
| TH11 | T4 reads keys from flash or an old core dump | New core dumps are suppressed | Open (RR1, RR2) |
| TH12 | T4 installs changed firmware | None | Open (RR1) |
| TH13 | T4 or T5 restores an old generation or a revoked Client | Installer checks ancestors and revocations | Controlled in the installer, open for direct flash writes (RR6) |
| TH14 | Keys or samples in logs | Fixed log fields, tested with known keys and samples | Controlled |
| TH15 | Jamming, also of the open or rescue slots only | None. Health lines show the loss. | Open. If nobody answers in a span, its misses do not raise the SF, for at most two spans in a row. |
| TH16 | T2 sends in open slots without a key | The checks of TH5. A packet without a valid tag is not acknowledged and does not use one of the 31 open acknowledgments. | Nothing is accepted. It can collide as in TH15, and each packet with a plausible header costs one tag check. |

## ESP32-S3 platform security

The owner leaves the features below off during research (ADR-074).
They depend on irreversible eFuse writes or Secure Boot. The installer
stops if Secure Boot, secure download or flash encryption is on.

| Feature | Chip | Needed to use it |
|---|---|---|
| Secure Boot v2 | RSA-3072, 3 key digests | Own bootloader, signing key outside the repository, signed images |
| Flash encryption | XTS-AES-128 or 256 | Bootloader support and a new provisioning method |
| NVS encryption | eFuse HMAC key or flash encryption | Encrypted images from the provisioning tool |
| Rollback protection | `secure_version` in eFuse | Secure Boot and an update layout |
| JTAG and download mode off | eFuse bits | An approved service method |

Mbed TLS uses hardware AES, SHA and big-number operations. The firmware
replaces the SDK core-dump writer to keep new dumps off flash. Linking fails
if the SDK writer is included.

## Security requirements traceability

Each row cites host evidence from `HOST_SM` or a module unit test.
The evidence applies to the tested cases under the stated assumptions.
Board checks are pending.

| ID | Requirement | Implementation | Tests |
|---|---|---|---|
| SR1 | Clients accept only a Beacon that the Gateway of their generation signed, with a valid Beacon table | `secure_link.cpp` (`signature`, `inspectSpan`), `beacon_frame.h` (`v10::validCalendar`) | `secure_envelope_opens_only_unaltered_packets`, `v10_span_envelope_and_open_data_authenticate`, `test_beacon_frame_v9`, `rfc6979_p256_sha256_known_answer` |
| SR2 | The Gateway accepts DATA only under the key of the named Client. DATA is encrypted and authenticated. | `inspectSpanData`, `openSpanData` | `revoked_or_wrong_key_cannot_open_data`, `wire_round_trip_and_authenticated_data_fields`, `rfc3610_ccm_known_answer`, `rfc5869_hkdf_known_answer` |
| SR3 | An acknowledgment counts only for the matching DATA that the Client sent since its last Beacon | `SpanAttempts::acknowledged` | `ack_binds_span_count_slot_session_and_confirmation_at_tx`, `signed_old_beacon_pair_cannot_confirm_a_restarted_client` |
| SR4 | No CCM key and nonce pair covers two plaintexts. The boot number is stored before its first use. | `allocateClientBoot`, `newBoot`, `sealSpanData` | `power_loss_after_counter_write_before_tx`, `a_counter_that_reads_back_wrong_is_never_used`, `new_counter_leaves_room_for_half_a_million_resets`, `incarnation_rollover_and_exhaustion` |
| SR5 | A replay inside a session is refused or shifts the slot by at most the limit in TH2 | `receiveBeacon`, `receiveData` | `missed_beacon_replay_moves_data_at_most_by_the_tolerance`, `relayed_beacons_shift_the_reference_slowly_and_the_client_recovers`, `replayed_packets_are_never_delivered` |
| SR6 | Beacons of older Gateway sessions are refused across resets when the confirmed floor of the Client was saved | `confirmSession`, `inspectSpan` | `gateway_session_numbers_persist_and_fail_closed`, `client_session_floor_survives_a_reset`, `replayed_old_session_beacons_are_refused_by_the_session_floor` |
| SR7 | Counters cannot wrap into reuse | Session renewal at the frame limit; session limit refuses | `gateway_renews_epoch_before_frame_wrap`, `gateway_session_numbers_persist_and_fail_closed`, wrap points in `test_recovery` |
| SR8 | A stuck or biased entropy source keeps the radio off | `entropyHealthy`, `Crypto::initialEntropy` | `stuck_or_biased_entropy_keeps_the_radio_off`, `failed_read_and_invalid_provisioning_keep_radio_off` |
| SR9 | Missing or damaged credentials or profile keep the radio off. An unreadable or used-up Gateway session number stops the Gateway from sending. | `SecureLink::load`, `validateConfig`, `newBoot` | `failed_read_and_invalid_provisioning_keep_radio_off`, `invalid_or_newer_records_fail_closed`, `gateway_session_numbers_persist_and_fail_closed`, `damaged_gateway_session_number_never_starts_again`. Not covered: damage that makes NVS drop the whole entry before it is read ([ERR-254](ERROR_LOG.md)) |
| SR10 | Every parser refuses malformed input or decodes it without a change | `beacon_frame.h`, `secure_link.cpp`, `device_config.cpp`, `provisioning_console.cpp`, `SecureLink::load` | `test_fuzz` (five targets, seeded), `test_beacon_frame_v9`, libFuzzer targets in `tools/ci/fuzz/` |
| SR11 | No key or payload bytes in the diagnostic log. The separate application output contains the samples. | `SerialLogger` fields | `secure_logs_carry_no_payload_or_credential_bytes` |
| SR12 | Installation cannot restore an older generation or a revoked Client without an explicit override; images match their manifest | `secure_provision.py`, `install_secure_nvs.py` (`check_lineage`, `verified_manifest`) | `LineageTests`, `test_manifest_records_lineage_revocations_and_digests`, `test_install_refuses_a_generation_that_does_not_descend_from_the_board` |
| SR13 | Forged or repeated traffic cannot use more queue space, airtime or signature checks than the stated limits | Limited queue, airtime account, pre-checks, session backoff | `test_delivery`, `data_to_an_unconfirmed_session_backs_off`, `test_fault_injection` |
| SR14 | Each Client gets its own random key, bound to its role and ID | Independent random keys per Client | `test_matching_credentials_bound_to_role_and_revocation` |
| SR15 | The console cannot write credentials or exceed its line bound | `ProvisioningConsole`, `FirmwareRuntime` | `test_provisioning_console`, `console_stays_bounded_under_random_bytes`, runtime NVS fake |

## Residual risks

| ID | Risk | Reason | Action |
|---|---|---|---|
| RR1 | Physical access exposes all keys, opens traffic recorded earlier under the same generation, and allows any firmware | Flash is plaintext, no Secure Boot | Enclosure without USB access. Revoke a lost board. |
| RR2 | An old core dump can hold stack contents with keys | An update does not erase it, and an older image can write a new one | [Erase the region](OPERATIONS.md#migrate-or-roll-back-firmware), again after a rollback |
| RR3 | A Client that never confirmed a session answers replayed Beacons, with growing pauses | It has no stored session number yet | Install Clients before the first Gateway session |
| RR4 | After a Client reboot, a Beacon from the last confirmed session can set a provisional time reference. Subsequent Beacons of that session can cause encrypted DATA, and in the rescue slot this first one is enough. A matching tag echo is still needed to confirm delivery. | The stored floor records the session. The frame high-water mark survives radio recovery and anchor expiry in RAM, but a Client reboot clears it. A verified newer session can replace an unconfirmed reference. | Accepted |
| RR5 | The Beacon time check assumes 100 ppm drift | NOT MEASURED | [P4](EXPERIMENT_PROCEDURES.md#p4-measure-relative-clock-drift) |
| RR6 | A direct flash write can restore old credentials, or an old boot number and with it a used nonce | No rollback protection in hardware | As RR1 |
| RR7 | A relay that hides the original Beacons and delays each one slightly more moves the time reference of a Client by 0.75 ms per frame of 7.5 s, without a refusal. In the host test `relayed_beacons_shift_the_reference_slowly_and_the_client_recovers` the last of 120 delayed Beacons is 256 ms late. The DATA of the Client then misses its slot. After the relay stops, the Client refuses the live Beacons until its radio restarts, after three expected Beacons and at least 60 s. The host test uses 120 s and a Beacon every 15 s, and the Client was deaf for 135 s. If the delayed Beacons span 900 s or more, the clock measurement is wrong too. The first live Beacon that the Client accepts after the relay ends it (ERR-274), and in the host runs all later rescue packets were inside their slot. Three cases stay. If no live Beacon follows, the wrong clock lasts up to 4 h: after one Beacon 414 ms late all 135 rescue packets lay outside the slot, by up to 1.6 s, and after 31 delayed Beacons by up to 2.3 s. In wire v10 this ended after 2,400 s and 0.8 s. If the relay reduces its delay step by step to zero, the live Beacons fit the wrong clock (38 ppm in the run), and 35 of 85 packets started up to 545 ms early. And a late Beacon can begin a measurement if the Client had none, or one with a short baseline, and hears the next Beacon 900 s to 1 h later. | The time of a one-way Beacon does not prove its delay. The first delayed Beacon still has to meet the continuous-session timing check in TH2. | Accepted. Such a relay can also block the link. |
| RR8 | IDs, sizes, times, SF and the announced sample time are visible on air | The schedule needs them | Accepted |
| RR9 | No signed firmware, and no update of firmware or credentials over the air | Not part of the prototype | Depends on Secure Boot |
| RR10 | The console has no password | Physical access already exposes the flash | As RR1 |
| RR11 | In static TDMA Mode a Client never confirms a session, so its stored floor does not rise. After a restart it follows any correctly signed Sync whose session is not below the stored floor, also a recorded one, and sends by its plan until the hold ends. The protection of TH3 is then weaker than in Adaptive and Rotation Mode. | The Gateway sends no acknowledgments in this mode, so the Client gets no echo of its tag | Accepted for comparison tests only ([ADR-132](DECISIONS.md#adr-132---static-tdma-comparison-image)). Do not deploy this image. |

Security checks on boards have not run.
[Procedure](OPERATIONS.md#security-checks)
