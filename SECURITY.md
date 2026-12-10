# Security policy

Adaptive-LoRa is a research prototype of a scheduled LoRa P2P link for
industrial energy monitoring. It has not had an independent security
assessment, and no board runs a released image in the field. The
[threat model](docs/en/THREAT_MODEL.md) lists what the firmware protects,
what it assumes and what it leaves open. Use the
[secure deployment checklist](docs/en/SECURE_DEPLOYMENT.md) before a
pilot.

## Supported versions

| Version | Supported | Notes |
|---|---|---|
| `main` with firmware `0.3.0-alpha.1`, wire v7, schedule revision 3 | Yes | The only maintained line. Fixes land on `main`. |
| Schedule revision 2 images on `main` before iteration 056 | No | Replace with the current image on every board of a network. |
| Tags up to `v0.2.0-alpha.7` (wire v1–v6) | No | Comparison images; wire v1, v2, v3, v5 and v6 carry no authentication. |

An alpha release can change the wire, the schedule revision, the role
record or the credential format. Every board of a network must run the
same release and build options.

## Report a vulnerability

Do not open a public issue with details of a vulnerability.

1. Use GitHub private vulnerability reporting on this repository
   ("Report a vulnerability" under the Security tab). As of 2026-12-10
   the owner has not enabled it.
2. Until it is enabled, open a public issue titled "Security contact
   request" without technical details, and the maintainer will arrange a
   private channel.

Include the firmware version and build options from `status`, the
affected role, the steps or test that reproduce the problem, and whether
it needs radio access, a Client key, physical access to a board or access
to the provisioning host. Do not send credential records, NVS images or
captures that contain key material.

The project has one maintainer and no response-time commitment. A
confirmed vulnerability gets an `ERR-NNN` entry in the
[error log](docs/en/ERROR_LOG.md) and, when the protocol or a format
changes, an ADR. Publication of details waits until a fix is on `main`
or the reporter and the maintainer agree otherwise.

## Scope

In scope: the firmware in `src/` and `include/`, the wire v7 envelope
and schedule, the provisioning and installation tools in `tools/`, and
the documented procedures.

Out of scope until the [threat model](docs/en/THREAT_MODEL.md) says
otherwise: radio jamming as such, a compromised Gateway, physical attacks
on a board while flash encryption is off, side channels such as power and
electromagnetic analysis, and vulnerabilities inside third-party
dependencies that need an upstream fix. Report those upstream and tell
the maintainer which version this project pins.

## Dependency security inventory

The versions below are the ones the builds and tests of iteration 057
used. Check each dependency's advisories before a pilot and after every
update.

| Dependency | Version | Role | Pinned by |
|---|---|---|---|
| PlatformIO Core | 6.1.19 | Build and test runner | Operator installation |
| pioarduino `platform-espressif32` | 55.03.311 | ESP32-S3 platform, toolchains and Arduino core | Release URL in `platformio.ini` |
| Arduino-ESP32 | 3.3.11 | Core library | The platform release |
| ESP-IDF libraries | 5.5.5+sha.b774170ff46 | Prebuilt SDK, bootloader, Mbed TLS, NVS | The platform release |
| Mbed TLS | 3.6.6 | P-256 ECDSA, SHA-256, HMAC, HKDF, AES-CCM, CTR-DRBG | ESP-IDF 5.5.5; the native build checks the version |
| Xtensa GCC | 14.2.0+20260121 | Firmware compiler | The platform release |
| esptool | 5.3.0 | Upload and NVS installation | The platform release |
| RadioLib | 7.8.1 | SX1262 driver | `lib_deps` in `platformio.ini` |
| MinGW GCC | 6.3.0 | Native test compiler | Operator installation |
| Python `cryptography` | 51.0.0 | Offline P-256 key generation | Operator installation |
| `esp-idf-nvs-partition-gen` | 0.2.0 | NVS image generation | Named by `secure_provision.py --bin` |

License terms and release obligations are in [THIRD_PARTY.md](THIRD_PARTY.md).
Builds pin `SOURCE_DATE_EPOCH` to the commit time (ADR-054), so two
builds of one commit with the same toolchain give the same image.
