# Security policy

Adaptive-LoRa is a research prototype for polling sensors over LoRa. It has
had no independent security assessment and was not tested at an industrial
site. The [threat model](docs/en/THREAT_MODEL.md) lists what the firmware
protects and what stays open. Read
[Operations](docs/en/OPERATIONS.md#check-every-board) before a pilot.

## Supported versions

| Version | Supported |
|---|---|
| `main` with firmware `0.3.0-alpha.1`, wire v7, schedule revision 4 | Yes |
| Images of `main` with an older schedule revision | No. Replace them on every board of a network. |
| Tags up to `v0.2.0-alpha.7`, wire v1 to v6 | No. Wire v1, v2, v3, v5 and v6 have no authentication. |

An alpha release can change the packet, record or credential format. Every
board of a network must run the same release and build options.

## Report a vulnerability

Do not publish details in an issue.

1. Use "Report a vulnerability" under the Security tab, if it is shown.
2. If it is not shown, open an issue titled "Security contact request"
   without technical details. The maintainer then opens a private channel.

Include firmware version and build options from `status`, the affected
role, the steps to reproduce, and whether the attack needs radio access, a
Client key, a board or the provisioning computer. Do not send credentials,
NVS images, application records or serial captures. The maintainer asks
privately if one is needed.

There is one maintainer and no promised response time. A confirmed
vulnerability gets an entry in the [error log](docs/en/ERROR_LOG.md).
A fix that changes the packet, record or credential format also gets a
[decision record](docs/en/DECISIONS.md). Details are published after the fix is on `main`, unless both sides agree
otherwise.

## Scope

In scope: firmware in `src/` and `include/`, wire v7, the tools in `tools/`
and the documented procedures.

Out of scope: jamming, a compromised Gateway, physical attacks on a board
while flash encryption is off, side channels, and faults in dependencies.
Report a fault in a dependency to its project and tell the maintainer the
affected version. If you are not sure, use the private channel.

## Dependency security inventory

Check these versions for known vulnerabilities before a pilot and after each
update.

| Dependency | Version | Role | Pinned by |
|---|---|---|---|
| PlatformIO Core | 6.2.0 | Build and test runner | `tools/ci/platformio.in` |
| pioarduino `platform-espressif32` | 55.03.311 | ESP32-S3 platform, toolchains and Arduino core | Release URL in `platformio.ini` |
| Arduino-ESP32 | 3.3.11 | Core library | The platform release |
| ESP-IDF libraries | 5.5.5+sha.b774170ff46 | Prebuilt SDK, bootloader, Mbed TLS, NVS | The platform release |
| Mbed TLS | 3.6.6 | P-256 ECDSA, SHA-256, HMAC, HKDF, AES-CCM, CTR-DRBG | ESP-IDF 5.5.5; the native build checks the version |
| Xtensa GCC | 14.2.0+20260121 | Firmware compiler | The platform release |
| esptool | 5.3.0 | Upload and NVS installation | The platform release |
| RadioLib | 7.8.1 | SX1262 driver | `lib_deps` in `platformio.ini` |
| Python `cryptography` | 51.0.0 | Offline P-256 key generation | `tools/ci/requirements.in` |
| `esp-idf-nvs-partition-gen` | 0.2.0 | NVS image generation | `tools/ci/requirements.in` |

License terms and release obligations are in [THIRD_PARTY.md](THIRD_PARTY.md).
Builds pin `SOURCE_DATE_EPOCH` to the commit time (ADR-054), so two
builds of one commit with the same toolchain give the same image.
