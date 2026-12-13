# Threat model

[Home](../../README.md) · [Security policy](../../SECURITY.md) · [Secure deployment](SECURE_DEPLOYMENT.md) · [Protocol](SCHEDULED_LINK.md) · [Assurance](ASSURANCE.md) · [Error log](ERROR_LOG.md)

This page models the threats to release `0.3.0-alpha.1`, wire v7,
schedule revision 4, and ties each security requirement to the code and
the tests that check it. IEC 62443-4-2 (component requirements), IEC
62443-3-3 (system requirements) and ETSI EN 303 645 served as checklists
for the topics; the project claims no conformity, certification or
security level under any of them. NIST SP 800-38C (CCM), SP 800-90B
(entropy sources), RFC 5869 (HKDF) and RFC 6979 (deterministic ECDSA)
define the constructions it uses.

Last reviewed: iteration 066, 2026-12-11.

## System and trust boundaries

One Gateway and up to 128 registered Clients share one LoRa channel. Each
board is a Heltec WiFi LoRa 32 V3.4 (ESP32-S3, SX1262) running the same
image. An operator generates credentials on an offline host and installs
them over USB.

| Boundary | Crosses it | Trusted side |
|---|---|---|
| B1 Radio channel | Every packet, in both directions | Neither: anyone in range can listen, send, replay, delay and jam |
| B2 USB serial console | Commands, status, logs; firmware upload; flash read and write through the ROM loader | The person holding the board |
| B3 Flash | Role record, credentials (`alora_nvs`, plaintext), session order (`alora_ses`), reset history (default `nvs`), plaintext delivery records (`alora_fifo`) and any legacy core dump | The board, while flash encryption is off only against remote attackers |
| B4 Provisioning host | Key generation, NVS images, generation manifests | The operator's offline host |
| B5 Gateway application callback | Authenticated payloads, record IDs | The integrator's application |
| B6 Build and dependencies | Toolchain, Arduino core, ESP-IDF libraries, Mbed TLS, RadioLib | Pinned releases ([inventory](../../SECURITY.md#dependency-security-inventory)) |

## Assets

| Asset | Property | Where |
|---|---|---|
| A1 Gateway signing key, P-256 | Confidentiality; integrity of all control | Gateway `alora_sec`; Mbed TLS context in RAM after load |
| A2 Client keys, 128 bit, one per Client | Confidentiality | Client `alora_sec`; the Gateway's registry |
| A3 Credential generation, 128 bit | Integrity (binds every key and signature to one generation) | Every record; HKDF salt and signature transcript |
| A4 Gateway session epoch and number | Freshness | RAM; the number in `alora_ses` |
| A5 Application payload | Confidentiality, integrity, single delivery | On air as AES-CCM ciphertext; application callback |
| A6 Schedule and airtime budget | Availability; regulatory airtime | Calendar in RAM; accountant |
| A7 Role record | Integrity (frequency, power, regional profile) | `alora_v7cfg` |
| A8 Firmware image | Integrity | `app0` |
| A9 Revocation state | Integrity | The Gateway registry (zero key per revoked Client) |

## Attacker capabilities

| Attacker | Can | Cannot, under the assumptions |
|---|---|---|
| T1 Passive RF listener | Record every packet, traffic metadata, IDs, sizes and timing | Read DATA payloads; learn keys |
| T2 Active RF attacker | Send, replay, delay and jam packets; record and replay later | Forge Gateway control, Requests or DATA without keys |
| T3 Compromised Client | Use one Client's key: send Requests and DATA under its own ID, jam | Sign Gateway control; act as another Client; read another Client's DATA |
| T4 Physical attacker | Read and write flash over USB, read the console, reflash | Nothing is protected while flash encryption and Secure Boot are off |
| T5 Operator mistake | Install an older generation, reinstall a revoked Client, mix networks | Pass the installer checks without an explicit override |
| T6 Dependency compromise | Change code in a dependency release | — (out of scope; releases are pinned) |

Out of scope: a compromised Gateway, power and electromagnetic side
channels, jamming as such, and attacks on the provisioning host.

## Security objectives

- O1 Clients accept only control that the network's Gateway signed for
  the current generation and session.
- O2 The Gateway accepts a Request or DATA only from the registered Client
  it names; DATA stays confidential and unaltered.
- O3 No replayed or delayed packet is accepted as new, within a session,
  across Gateway sessions and across resets of either side.
- O4 A compromised Client exposes no other Client's key.
- O5 Missing, damaged or inconsistent security state keeps the radio off.
- O6 No log, status line or error carries key or payload bytes.
- O7 Hostile input cannot exhaust memory, the airtime budget or the
  calendar beyond bounds stated here.
- O8 Rotation, revocation and installation cannot silently restore an
  older generation or a revoked Client.

## Assumptions

- S1 The provisioning host is offline and trusted; `secrets` and
  pyca/cryptography generate the keys.
- S2 The ESP32-S3 startup entropy source (`bootloader_random_enable` and
  `esp_fill_random`) yields enough entropy for one CTR-DRBG seed per boot.
  The firmware only checks for a stuck or biased source.
- S3 Mbed TLS 3.6.6 implements its primitives correctly.
- S4 The relative clock error of two boards stays below 100 ppm. NOT
  MEASURED.
- S5 The Gateway is not compromised.
- S6 Attackers have no physical access to deployed boards, because flash
  encryption and Secure Boot are not enabled.

## Cryptographic design

| Message | Protection | Domain separation and freshness |
|---|---|---|
| Beacon, Grant, ACK bitmap | Deterministic ECDSA P-256 with SHA-256 (RFC 6979; blinding from CTR-DRBG) | The signed transcript starts with the credential generation and the Gateway session epoch. Header carries session number and frame ID. Grant echoes 96 bits of each Client's challenge. |
| Request | HMAC-SHA-256, 128-bit tag, key = HKDF(Client key, salt = generation, info `Adaptive-LoRa/v7/request`) | MAC covers the Gateway epoch, the header and a fresh 128-bit Client challenge |
| DATA | AES-128-CCM, 128-bit tag, key = HKDF(Client key, salt = generation ‖ epoch ‖ challenge, info `Adaptive-LoRa/v7/data`) | A new key per exchange; nonce = sender boot, frame, sequence and reserved header bytes plus the v7 domain byte; header as associated data |

Nonce uniqueness. A DATA key exists for one Request's challenge. Within
it the Client seals once and every retry resends the cached ciphertext,
so a (key, nonce) pair never covers two plaintexts. A reset draws a new
boot ID and a new challenge. ECDSA nonces are derived (RFC 6979), so a
weak DRBG after a reset cannot repeat a signing nonce. The DRBG is seeded
once per boot and never reseeds at run time.

Counters. The frame ID is 32 bits per Gateway session; at `UINT32_MAX` the
Gateway starts a new session. Gateway session numbers are 32 bits and
persist; at `UINT32_MAX` the Gateway refuses to start a session and needs
new credentials. The 16-bit record sequence of the application queue
wraps inside the duplicate filter's window (`test_recovery`).

Overhead. The security fields add 80 B to a one-Client Beacon (16 B epoch,
64 B signature), 32 B to a Request, 12 B per position plus 64 B to a
Grant, 64 B to a bitmap and 16 B to DATA. With the airtime engine, the
64 B signatures alone take 1.802 s of the Gateway's 3.426 s control TX in
a one-Client frame, and 1.720 s of 4.594 s at eight Clients. Under
`ID_920_923` they set the service interval of 128 SF7 Clients: 15,956 s
with 64 B signatures; no standard 128-bit-security signature is shorter
([control-plane options](RF_PROFILES.md#control-plane-options)). The
calendar reserves 200 ms per signature (121.595 ms measured on one
Gateway, ERR-075), 300 ms per verification (NOT MEASURED) and 40 ms per
symmetric operation; `secure_reservation_matches_the_published_model`
and `measured_signing_delay_allows_signed_control_and_retries` check that
every frame holds them. The firmware reports the worst measured crypto
time per side (`tx_us_max`, `rx_us_max` in `SECURITY_TIMING`). Model values; the
Client's verification time is a bench item.

## Lifecycle

| Phase | Controls in this release | Open |
|---|---|---|
| Manufacturing | None specific to the project; boards are bought as modules | Per-board identity and SKU check (B7) |
| Provisioning | Offline generation; one directory per generation; manifest with image digests and lineage (ADR-072); installer checks chip, partition table, `app0`, protection state, generation lineage and revocations | Physical installation NOT VERIFIED on the boards (B9) |
| Deployment | Regional profile and airtime checks; schedule feasibility; fail-closed boot | Site profile is the owner's decision (B8) |
| Normal operation | O1–O7 controls above | Radio timing and drift NOT MEASURED |
| Restart | New epoch and session number per Gateway boot; Client floor in flash; restart hold; airtime charge at boot | Watchdog and brownout behavior NOT MEASURED (B6, B11) |
| Credential renewal | New generation with `--previous`; installer accepts only descendants | No over-the-air renewal |
| Revocation | A new generation without the Client, revocations carried forward; the installer refuses to register a revoked position again | Revocation needs every board reinstalled |
| Maintenance | Console bounded; `config save` only with the radio off and matching credentials; firmware upload keeps `alora_nvs` | The console has no authentication (physical access) |
| Firmware update | USB upload only; reproducible builds | No signed images, no anti-rollback, no OTA |
| Decommissioning | [Erase procedure](SECURE_DEPLOYMENT.md#decommission-a-board): erase `alora_nvs`, the default `nvs` and `coredump` | Erase on a board NOT VERIFIED |
| Recovery | Reinstall the same generation with `--replace` and `--gateway-session-floor`; or rotate | Flash rollback by a physical attacker is undetected |

## Threats and controls

| ID | Threat | Control | Status |
|---|---|---|---|
| TH1 | T2 forges Gateway control | ECDSA over generation, epoch, header and body | Controlled |
| TH2 | T2 replays a Beacon of the current session later | Beacon lattice, checked before the signature (ADR-069) | Bounded to 80 ms + 100 ppm of the gap |
| TH3 | T2 replays a Beacon of an older Gateway session | Session numbers and the Client's floor in flash (ADR-071) | Controlled after the Client's first confirmed session |
| TH4 | T2 replays a Request, Grant, DATA or bitmap | Challenge echo, frame, boot and session checks; record filter | Controlled |
| TH5 | T3 sends as another Client | Per-Client keys; the Gateway uses the key of the named ID | Controlled |
| TH6 | T3 floods Requests in its own turns | One Request slot per turn; rotation; revocation | Bounded to its own slots |
| TH7 | T2 floods packets to spend Client CPU on signatures | Cheap window, lattice and floor checks before verification | Bounded by the expected-packet windows |
| TH8 | T2 replays Beacons to spend a Client's airtime | Floor and lattice; backoff for unconfirmed sessions | Controlled; a never-confirmed Client sends at most 6 Requests in 40 frames |
| TH9 | Malformed frames, records or console input | Fixed buffers, explicit lengths, validation; fuzz suite | CI runs coverage-guided fuzzing of the codec, role record, console, secure envelope and credential loader under ASan and UBSan |
| TH10 | Weak entropy at boot | Stuck and bias check before seeding; deterministic ECDSA | The source's entropy is assumed (S2) |
| TH11 | T4 reads keys from flash or a core dump | The firmware suppresses SDK core dump writes at link time | Plaintext credentials, saved records and legacy dumps remain readable through physical access (RR1, RR2) |
| TH12 | T4 installs modified firmware | None in this build | Open: Secure Boot |
| TH13 | T5 or T4 restores an older generation or a revoked Client | Installer lineage and revocation checks | Controlled for the installer path; open for raw flash writes |
| TH14 | Secrets in logs or status | Log tests against fixture keys and samples | Controlled |
| TH15 | Jamming | None; health lines report it | Out of scope |

## Security requirements traceability

| ID | Requirement | Implementation | Tests | Evidence |
|---|---|---|---|---|
| SR1 | Clients accept only Gateway-signed control of their generation and session | `secure_link.cpp` (`signature`, `open`), `secure_crypto.cpp` | `altered_beacon_request_grant_ack_and_data_are_rejected`, `rfc6979_p256_sha256_known_answer`, `secure_envelope_opens_only_unaltered_packets` | HOST VERIFIED |
| SR2 | The Gateway accepts Requests and DATA only under the named Client's key; DATA is encrypted and authenticated | `authenticateRequest`, `protectData` | `wrong_and_revoked_client_credentials_are_rejected`, `data_rejects_each_altered_byte_and_all_short_lengths`, `rfc4231_hmac_sha256_known_answer`, `rfc3610_ccm_known_answer`, `rfc5869_hkdf_known_answer` | HOST VERIFIED |
| SR3 | Keys are separated by purpose, generation, session and exchange | HKDF labels and salts in `secure_link.cpp` | `restored_credentials_negotiate_fresh_keys_after_both_reboot`, `rfc5869_hkdf_known_answer` | HOST VERIFIED |
| SR4 | No CCM key and nonce pair covers two plaintexts; retries resend the sealed bytes | `seal` cache, per-exchange key | `secure_exchange_and_retry_reuse_ciphertext` | HOST VERIFIED |
| SR5 | A replay inside a session is refused or moves the calendar by at most the freshness bound | `beaconOnLattice`, challenge echo, frame checks | `missed_beacon_replay_moves_the_request_at_most_by_the_tolerance`, `replayed_packets_are_never_delivered`, `old_grant_cannot_activate_a_restarted_client`, the stress run | HOST VERIFIED; drift NOT MEASURED |
| SR6 | Beacons of older Gateway sessions are refused across resets when the Client's confirmed floor was saved | `SecureLink::newBoot`, `confirmGrant`, `sessionFloor` | `gateway_session_numbers_persist_and_fail_closed`, `client_session_floor_survives_a_reset`, `replayed_old_session_beacons_are_refused_by_the_session_floor` | HOST VERIFIED |
| SR7 | Counters cannot wrap into reuse | Session renewal at the frame limit; session limit refuses | `gateway_session_numbers_persist_and_fail_closed`; wrap points in `test_recovery` | HOST VERIFIED |
| SR8 | A stuck or biased entropy source keeps the radio off | `entropyHealthy`, `Crypto::initialEntropy` | `stuck_or_biased_entropy_keeps_the_radio_off`, `failed_read_and_invalid_provisioning_keep_radio_off` | HOST VERIFIED; the board source NOT VERIFIED |
| SR9 | Missing or damaged credentials, profile or session state keep the radio off | `SecureLink::load`, `validateConfig`, `newBoot` | `failed_read_and_invalid_provisioning_keep_radio_off`, `invalid_or_newer_records_fail_closed`, `gateway_session_numbers_persist_and_fail_closed` | HOST VERIFIED |
| SR10 | Every parser refuses or round-trips hostile input | `frame_codec`, `multiclient_protocol.cpp`, `device_config.cpp`, `provisioning_console.cpp`, `SecureLink::load` | `test_fuzz` (five targets, seeded), `test_frame_codec`, libFuzzer targets in `tools/ci/fuzz/` | HOST VERIFIED under ASan and UBSan ([CI](CI.md)) |
| SR11 | No key or payload bytes in any log | `SerialLogger` fields | `secure_logs_carry_no_payload_or_credential_bytes` | HOST VERIFIED |
| SR12 | Installation cannot restore an older generation or a revoked Client without an explicit override; images match their manifest | `secure_provision.py`, `install_secure_nvs.py` (`check_lineage`, `verified_manifest`) | `LineageTests`, `test_manifest_records_lineage_revocations_and_digests`, `test_install_refuses_a_generation_that_does_not_descend_from_the_board` | HOST VERIFIED |
| SR13 | Hostile traffic cannot exhaust queues, airtime or signature checks beyond stated bounds | Bounded queue, airtime accountant, pre-checks, session backoff | `test_delivery`, `requests_to_an_unconfirmed_session_back_off`, `test_fault_injection` | HOST VERIFIED |
| SR14 | One Client's key reveals no other key | Independent random keys per Client | `test_matching_credentials_bound_to_role_and_revocation` | HOST VERIFIED |
| SR15 | The console cannot write credentials or exceed its line bound | `ProvisioningConsole`, `FirmwareRuntime` | `test_provisioning_console`, `console_stays_bounded_under_random_bytes`, runtime NVS fake | HOST VERIFIED |

## ESP32-S3 platform security

The second column comes from `soc_caps.h` and the third from the
`sdkconfig` of the ESP-IDF 5.5.5 libraries that Arduino-ESP32 3.3.11
ships for the ESP32-S3 in this toolchain. None of these features is
enabled. Enabling Secure Boot, flash encryption, NVS encryption with an
eFuse key, JTAG disable or secure download mode burns eFuses and cannot
be undone. The owner decided that none of them is enabled during
research, on any board (ADR-074).

| Feature | The chip supports | This build | Needed to enable |
|---|---|---|---|
| Secure Boot v2 | RSA-3072 PSS signatures, 3 key digests, key revocation (`SOC_SECURE_BOOT_V2_RSA`, `SOC_EFUSE_SECURE_BOOT_KEY_DIGESTS 3`) | Off (`CONFIG_SECURE_BOOT` not set); the platform's prebuilt bootloader | A bootloader built with Secure Boot, a signing key outside the repository, signed images, the key digest burned in eFuse |
| Flash encryption | XTS-AES-128 and XTS-AES-256 | Off (`CONFIG_SECURE_FLASH_ENC_ENABLED` not set) | Bootloader support, release mode, a plan for USB reprovisioning; the installer refuses encrypted chips today |
| NVS encryption | HMAC peripheral key or an `nvs_keys` partition with flash encryption | Off (`CONFIG_NVS_ENCRYPTION` not set) | An eFuse HMAC key or flash encryption, and encrypted images from the provisioning tool |
| App anti-rollback | `secure_version` in eFuse | Off (`CONFIG_BOOTLOADER_APP_ANTI_ROLLBACK` not set) | Secure Boot and an OTA layout; this project updates over USB only |
| JTAG and download mode | USB-JTAG disable, soft JTAG disable, secure download mode | Not disabled | eFuse writes; the installer then needs an approved process |
| Core dump | Partition `coredump`, 64 KiB at 0x7F0000 | The prebuilt SDK configures ELF dumps to flash. The firmware replaces SDK dump initialization and panic writes with no-ops. The link fails if the SDK writer is included. | Erase any dump left by older firmware. Panic behavior on a board is NOT VERIFIED. |
| Crypto acceleration | AES, SHA, big-number | Used by Mbed TLS (`CONFIG_MBEDTLS_HARDWARE_*`) | — |

The installer reads the chip's Secure Boot, secure download and flash
encryption state and stops when any is set.

## Residual risks

| ID | Risk | Why it remains | Next step |
|---|---|---|---|
| RR1 | Physical access exposes every key: flash is plaintext and the console is open | Flash encryption and Secure Boot are off; enabling them is irreversible | Deferred during research (ADR-074); enclosures without USB access |
| RR2 | A legacy core dump can contain task stack contents, including derived keys | Installing new firmware leaves existing bytes in the dump partition. Older images can write dumps again after rollback. | Erase the full dump partition on upgrade from an affected image and verify the whole-flash erase at decommissioning |
| RR3 | A Client that has never confirmed a session answers a replayed Beacon of any session, with backoff | It has no floor yet. Since ADR-079 a reset Client sends no Request on the first Beacon of its floor's session until a second one lands on that lattice, and a stale anchor gives way to an earlier live frame (ERR-119) | Install Clients before the Gateway's first session, or accept |
| RR4 | After a Client reset, a replayed earlier Beacon of the current session can elicit one Request | No lattice anchor exists yet | Accept; bounded to one Request per reset plus backoff |
| RR5 | The freshness bound rests on an assumed 100 ppm drift | NOT MEASURED | Bench drift measurement (B10) |
| RR6 | A raw flash write can restore an older generation or Gateway registry | No hardware anti-rollback | As RR1 |
| RR8 | Traffic metadata (IDs, sizes, timing, SF) is visible | Inherent to the schedule | Accept |
| RR9 | No signed firmware or over-the-air update | Out of scope for the prototype | Secure Boot decision (RR1) |
| RR10 | The console has no authentication | Physical access already exposes flash (RR1) | Revisit with flash encryption |

## Acceptance on the boards

These checks need hardware and stay NOT VERIFIED until a saved log
exists. The [secure deployment checklist](SECURE_DEPLOYMENT.md#acceptance-on-the-boards)
gives the steps.

1. `SECURE_PROFILE` shows `schedule_version=4`, the generation tag of
   the installed manifest, `session=` on the Gateway and `session_floor=`
   on each Client.
2. A Gateway reset increases `session=` by one; a Client reset keeps its
   `session_floor=`.
3. A Beacon recorded with a second radio and replayed later produces
   `V3_DROP` with `stale_beacon` or `beacon_off_lattice` and no Request.
4. The Client's worst verification time, `rx_us_max` in
   `SECURITY_TIMING`, stays below 300 ms over a 24-hour run.
5. The installer refuses an image of an older generation and an image that
   registers a revoked Client again.
6. After decommissioning, a flash read of `alora_nvs` and `coredump`
   returns only erased bytes.
