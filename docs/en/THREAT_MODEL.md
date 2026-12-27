# Threat model

[Home](../../README.md) · [Security policy](../../SECURITY.md) · [Operations](OPERATIONS.md) · [Protocol](SCHEDULED_LINK.md) · [Assurance](ASSURANCE.md)

Threats to firmware `0.3.0-alpha.1`, wire v7 (`schedule_version=4`), the
controls against them and what stays open. IEC 62443-4-2, IEC 62443-3-3
and ETSI EN 303 645 were used as lists of topics. The project claims no
conformity or security level under any of them, and nobody independent has
assessed it.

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
| T2 Active radio attacker | Send, replay, delay and jam | Forge Gateway control, Requests or DATA |
| T3 Attacker with the key of one Client | Send as that Client, jam | Sign Gateway control, act as another Client or read its DATA |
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
| Beacon, Grant, ACK bitmap | ECDSA P-256 with SHA-256, deterministic nonce (RFC 6979) | Signature covers the credential generation, the Gateway session and the header with session number and frame ID. The Grant repeats 96 bits of each Client's challenge. |
| Request | HMAC-SHA-256, 128-bit tag, key from HKDF (RFC 5869) with label `Adaptive-LoRa/v7/request` | Tag covers the session, the header and a new 128-bit challenge |
| DATA | AES-128-CCM, 128-bit tag (NIST SP 800-38C), key from HKDF with label `Adaptive-LoRa/v7/data` | New key per exchange from generation, session and challenge. Header authenticated. |

- **Nonces.** A DATA key belongs to one challenge. The Client encrypts once
  and every retry sends the same bytes, so no key and nonce pair covers two
  plaintexts. A reset draws a new boot ID and a new challenge. This also
  holds if `alora_nvs` is erased and the same image is installed again: the
  session number repeats, but the 128-bit session identifier and the
  challenge are random and new, under S2.
- **Counters.** After frame ID `UINT32_MAX` the Gateway starts a new
  session. After session number `UINT32_MAX` it refuses to start and needs
  new credentials.
- **Failure.** If the role, credentials, RF profile, Gateway session number
  or entropy check fails, the board sends nothing. A Client that cannot read
  its stored `session_floor`, or whose `alora_nvs` was erased, uses 0. It
  still works, but loses the protection of TH3 until it confirms a session.
- **Cost.** Security adds 80 B to a Beacon, 32 B to a Request, 64 B plus
  12 B per position to a Grant, 64 B to an ACK bitmap and 16 B to DATA. The
  signatures take 1.802 s of the 3.426 s of Gateway airtime in a frame with
  one Client, and 1.720 s of 4.594 s with eight (calculated).
- **Time.** The frame reserves 200 ms per signature, 300 ms per
  verification and 40 ms per symmetric operation. Signing took 121.595 ms on
  one Gateway with an earlier image (ERR-075). Verification on a Client is
  NOT MEASURED. `SECURITY_TIMING` reports the longest times.

[Wire format](SCHEDULED_LINK.md#secure-wire-v7)

## Threats and controls

| ID | Threat | Control | Status |
|---|---|---|---|
| TH1 | T2 forges Gateway control | Signature over generation, session, header and body | Controlled |
| TH2 | T2 replays a Beacon of the current session later | Beacon must start on the 15 s frame grid (ADR-069) | Limited to a shift of 80 ms plus 100 ppm of the time since the last Beacon |
| TH3 | T2 replays a Beacon of an older session | Session number compared with the stored `session_floor` (ADR-071) | Controlled after the first confirmed session |
| TH4 | T2 replays a Request, Grant, DATA or ACK bitmap | Challenge, frame, boot and session checks | Controlled |
| TH5 | T3 sends as another Client | One key per Client | Controlled |
| TH6 | T3 sends too many Requests | One Request slot per poll. Revocation. | Limited to its own slots |
| TH7 | T2 floods packets to use Client CPU time | Time, grid and session checks before the signature check | Limited to the expected receive windows |
| TH8 | T2 replays Beacons to use Client airtime | As TH2 and TH3, and growing pauses for an unconfirmed session | Limited. In the test at most 6 Requests in 40 frames. |
| TH9 | Malformed packets, records or console input | Fixed buffers, length checks, fuzz tests with ASan and UBSan in CI | Controlled in the tested inputs |
| TH10 | Weak entropy at boot | Check before use, deterministic signatures | Depends on S2 |
| TH11 | T4 reads keys from flash or an old core dump | New core dumps are suppressed | Open (RR1, RR2) |
| TH12 | T4 installs changed firmware | None | Open (RR1) |
| TH13 | T4 or T5 restores an old generation or a revoked Client | Installer checks ancestors and revocations | Controlled in the installer, open for direct flash writes (RR6) |
| TH14 | Keys or samples in logs | Fixed log fields, tested with known keys and samples | Controlled |
| TH15 | Jamming | None. Health lines show the loss. | Open |

## Security requirements traceability

The result of every row is a host test. The type of evidence is `HOST_SM`
or a unit test of the module. Nothing in this table was checked on a board.
A test shows the behavior for its cases, under the assumptions above.

| ID | Requirement | Implementation | Tests |
|---|---|---|---|
| SR1 | Clients accept only Gateway-signed control of their generation and session | `secure_link.cpp` (`signature`, `open`), `secure_crypto.cpp` | `altered_beacon_request_grant_ack_and_data_are_rejected`, `rfc6979_p256_sha256_known_answer`, `secure_envelope_opens_only_unaltered_packets` |
| SR2 | The Gateway accepts Requests and DATA only under the named Client's key; DATA is encrypted and authenticated | `authenticateRequest`, `protectData` | `wrong_and_revoked_client_credentials_are_rejected`, `data_rejects_each_altered_byte_and_all_short_lengths`, `rfc4231_hmac_sha256_known_answer`, `rfc3610_ccm_known_answer`, `rfc5869_hkdf_known_answer` |
| SR3 | Keys are separated by purpose, generation, session and exchange | HKDF labels and salts in `secure_link.cpp` | `restored_credentials_negotiate_fresh_keys_after_both_reboot`, `rfc5869_hkdf_known_answer` |
| SR4 | No CCM key and nonce pair covers two plaintexts; retries resend the sealed bytes | `seal` cache, per-exchange key | `secure_exchange_and_retry_reuse_ciphertext` |
| SR5 | A replay inside a session is refused or shifts the schedule by at most the limit in TH2 | `beaconOnLattice`, challenge echo, frame checks | `missed_beacon_replay_moves_the_request_at_most_by_the_tolerance`, `replayed_packets_are_never_delivered`, `old_grant_cannot_activate_a_restarted_client` |
| SR6 | Beacons of older Gateway sessions are refused across resets when the Client's confirmed floor was saved | `SecureLink::newBoot`, `confirmGrant`, `sessionFloor` | `gateway_session_numbers_persist_and_fail_closed`, `client_session_floor_survives_a_reset`, `replayed_old_session_beacons_are_refused_by_the_session_floor` |
| SR7 | Counters cannot wrap into reuse | Session renewal at the frame limit; session limit refuses | `gateway_session_numbers_persist_and_fail_closed`; wrap points in `test_recovery` |
| SR8 | A stuck or biased entropy source keeps the radio off | `entropyHealthy`, `Crypto::initialEntropy` | `stuck_or_biased_entropy_keeps_the_radio_off`, `failed_read_and_invalid_provisioning_keep_radio_off` |
| SR9 | Missing or damaged credentials or profile keep the radio off. An unreadable or used-up Gateway session number stops the Gateway from sending. | `SecureLink::load`, `validateConfig`, `newBoot` | `failed_read_and_invalid_provisioning_keep_radio_off`, `invalid_or_newer_records_fail_closed`, `gateway_session_numbers_persist_and_fail_closed` |
| SR10 | Every parser refuses malformed input or decodes it without a change | `frame_codec`, `multiclient_protocol.cpp`, `device_config.cpp`, `provisioning_console.cpp`, `SecureLink::load` | `test_fuzz` (five targets, seeded), `test_frame_codec`, libFuzzer targets in `tools/ci/fuzz/` |
| SR11 | No key or payload bytes in the diagnostic log. The separate application output contains the samples. | `SerialLogger` fields | `secure_logs_carry_no_payload_or_credential_bytes` |
| SR12 | Installation cannot restore an older generation or a revoked Client without an explicit override; images match their manifest | `secure_provision.py`, `install_secure_nvs.py` (`check_lineage`, `verified_manifest`) | `LineageTests`, `test_manifest_records_lineage_revocations_and_digests`, `test_install_refuses_a_generation_that_does_not_descend_from_the_board` |
| SR13 | Forged or repeated traffic cannot use more queue space, airtime or signature checks than the stated limits | Limited queue, airtime account, pre-checks, session backoff | `test_delivery`, `requests_to_an_unconfirmed_session_back_off`, `test_fault_injection` |
| SR14 | Each Client gets its own random key, bound to its role and ID | Independent random keys per Client | `test_matching_credentials_bound_to_role_and_revocation` |
| SR15 | The console cannot write credentials or exceed its line bound | `ProvisioningConsole`, `FirmwareRuntime` | `test_provisioning_console`, `console_stays_bounded_under_random_bytes`, runtime NVS fake |


## ESP32-S3 platform security

The chip supports the following features. This build uses none of them,
because each burns eFuses or needs Secure Boot and cannot be undone. The
owner decided to leave them off during research (ADR-074). The installer
stops on a board where Secure Boot, secure download or flash encryption is
on.

| Feature | Chip | Needed to use it |
|---|---|---|
| Secure Boot v2 | RSA-3072, 3 key digests | Own bootloader, signing key outside the repository, signed images |
| Flash encryption | XTS-AES-128 or 256 | Bootloader support and a new provisioning method |
| NVS encryption | eFuse HMAC key or flash encryption | Encrypted images from the provisioning tool |
| Rollback protection | `secure_version` in eFuse | Secure Boot and an update layout |
| JTAG and download mode off | eFuse bits | An approved service method |

Mbed TLS uses the AES, SHA and big-number hardware. The prebuilt SDK would
write core dumps to flash. The firmware replaces those functions, and the
link fails if the SDK writer is included.

## Residual risks

| ID | Risk | Reason | Action |
|---|---|---|---|
| RR1 | Physical access exposes all keys and allows any firmware | Flash is plaintext, no Secure Boot | Enclosure without USB access. Revoke a lost board. |
| RR2 | An old core dump can hold stack contents with keys | An update does not erase it, and an older image can write a new one | [Erase the region](OPERATIONS.md#migrate-or-roll-back-firmware), again after a rollback |
| RR3 | A Client that never confirmed a session answers a replayed Beacon, with growing pauses | It has no stored session number yet | Install Clients before the first Gateway session |
| RR4 | After a Client reset, two or more replayed Beacons of the current session in their original spacing can cause a Request | The Client uses the first Beacon only as time reference (ADR-079) and cannot tell its age | Accepted |
| RR5 | The Beacon time check assumes 100 ppm drift | NOT MEASURED | [P4](EXPERIMENT_PROCEDURES.md#p4-measure-relative-clock-drift) |
| RR6 | A direct flash write can restore old credentials | No rollback protection in hardware | As RR1 |
| RR8 | IDs, sizes, times and SF are visible on air | The schedule needs them | Accepted |
| RR9 | No signed firmware, and no update of firmware or credentials over the air | Not part of the prototype | Depends on Secure Boot |
| RR10 | The console has no password | Physical access already exposes the flash | As RR1 |

Security checks on boards have not run.
[Procedure](OPERATIONS.md#security-checks)
