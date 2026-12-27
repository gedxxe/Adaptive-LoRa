# Threat model

[Security policy](../../SECURITY.md) · [Wire format](SCHEDULED_LINK.md#secure-wire-v8) · [Operations](OPERATIONS.md#security-checks)

## System and trust boundaries

One Gateway signs the calendar and ACK. Each Client has a separate
symmetric root shared with the Gateway and the Gateway verification key.
The Gateway sees plaintext at the sink boundary. Provisioning images,
flash, backups and the application output belong inside the operator's
trust boundary. The serial diagnostic stream is for metadata.

## Attackers

An attacker in radio range can observe or replay packets and interfere with
the channel. An attacker with a Client's credentials can impersonate that
Client. A party with the Gateway signing key or access to its credential
store compromises the network.

## Assumptions

Keys come from offline provisioning. The operator controls the Gateway,
firmware, storage and update path. The design depends on monotonic
persistent state and the radio staying off when required security state
cannot be saved. See [configuration](CONFIGURATION.md#lifecycle).

## Cryptographic design

The Gateway reserves its next session number in flash before sending a
Beacon. ECDSA P-256 with SHA-256 signs the generation, header, body and
16 B random epoch. A Client
filters sessions below its stored floor and confirms a newer session only
after a matched ACK for its transmission. A missing or unreadable Client
session floor loads as zero. A failed floor save can leave an older floor
after reset. The first DATA of a boot can
precede proof that a live Gateway heard it.

The Client boot number has 20 high bits saved before first TX after reset
and 12 low bits advanced in RAM on anchor loss. Overflow of the low part
advances the persisted part. An absent counter starts from a random high
part. A failed write prevents TX. Within its session the Gateway rejects a
boot number lower than the last authenticated one from that Client.

DATA uses AES-CCM with a key derived by HKDF-SHA-256 from the per-Client
root. The salt is the generation, epoch and boot number. The info label is
`Adaptive-LoRa/v8/data`. The nonce contains the boot number, frame number
and zero padding. Associated data covers the header, including slot, SF,
length and boot confirmation, and the boot number and hint. A Client
seals at most one DATA per frame. The Gateway checks the slot, session,
frame and boot number before delivering.

The signed ACK refers to the previous calendar. A Client checks it against
the last attempt, including its epoch, boot and pending record identity. For an
unconfirmed attempt it also requires the 8 B tag echo. See
[ACK matching](SCHEDULED_LINK.md#secure-wire-v8).

## Threats and controls

| Threat | Control |
|---|---|
| Forged schedule or ACK | Verify the Gateway signature and validate the calendar before use. |
| Modified or misaddressed DATA | Authenticate the DATA and verify its slot and packet context. |
| Old DATA | Require the current session and frame and check the Client boot number. |
| ACK applied to a different roster or boot | Check the saved attempt and require the echo until boot confirmation. |
| DATA repeated after loss of an ACK | Use the record identity at the sink. For restart safety the sink persists its own deduplication state. |
| Stolen credentials | Revoke the Client or replace the affected generation. Follow [credential rotation](OPERATIONS.md#replace-or-revoke-credentials). |

## Security requirements traceability

Read [configuration](CONFIGURATION.md#credential-network-profile-binding)
for the provisioned profile binding, [operations](OPERATIONS.md#security-checks)
for acceptance checks, and [assurance](ASSURANCE.md#status) for the evidence
status. Packet behavior and timing on air are NOT MEASURED.

## ESP32-S3 platform security

The image uses software cryptography and suppresses crash dumps. Credentials
and stored payloads are readable from unencrypted flash. Keep physical
access controlled. The project does not configure security eFuses.

## Residual risks

Traffic timing, public headers and the roster are visible. A jammer can
block Beacon or DATA reception. A replayed Beacon can cost an unconfirmed
Client DATA airtime before it proves a live exchange. Pacing, airtime
accounting and candidate backoff limit transmissions. A reset, failed
storage or a compromised Gateway can interrupt delivery. Application
acceptance over a restart depends on the sink's persistence policy.
