# Security policy

Report suspected vulnerabilities through the private channel below. Adaptive-LoRa is a research prototype and has had no independent security assessment. The close-range pair runs provide limited board evidence. Wider on-air behavior is NOT MEASURED. [Board runs](docs/en/BUILD_MEMORY.md#iteration-104-board-runs) · [Threat model](docs/en/THREAT_MODEL.md) · [简体中文](docs/zh-CN/THREAT_MODEL.md)

## Supported versions

| Version | Supported |
|---|---|
| `main`, firmware `0.4.0-alpha.1`, wire v11, schedule revision 8 | Yes |
| Other wire and schedule revisions | No. Upgrade the Gateway and Clients together. |

Run the same release on every board in a network. An alpha release can change the packet, record or credential format.

## Report a vulnerability

1. Choose "Report a vulnerability" under the Security tab when available.
2. Otherwise open an issue titled "Security contact request" and keep it free of technical details. The maintainer opens a private channel.

In private, give the firmware version and build options from `status`, the affected role, reproduction steps and whether the issue requires radio access, a Client key, a board or the provisioning computer. Keep credentials, NVS images, application records and serial captures out of the report. The maintainer asks privately if any are needed.

One maintainer handles reports, with no promised response time. A confirmed vulnerability goes in the [error log](docs/en/ERROR_LOG.md). A fix that changes packet, record or credential format also gets a [decision record](docs/en/DECISIONS.md). Details are published after the fix reaches `main` unless both sides agree otherwise.

## Scope

This policy covers firmware in `src/` and `include/`, wire v11, `tools/` and documented procedures. It excludes jamming, a compromised Gateway, physical attacks on boards with flash encryption disabled, side channels and dependency faults.

Report dependency faults to the dependency project and tell the maintainer the affected version. Use the private channel when the scope is unclear.

## Dependency security inventory

Before a pilot, follow the [board checks](docs/en/OPERATIONS.md#check-every-board). Check [THIRD_PARTY.md](THIRD_PARTY.md) for dependency versions before a pilot and after updates, and review those versions for known vulnerabilities. RadioLib drives the SX1262, Mbed TLS provides the firmware cryptography, and the two Python packages generate keys and NVS images.

The build uses `SOURCE_DATE_EPOCH` when set and otherwise takes the commit time (ADR-054). Two clean builds of the same commit on the same host type produce the same image with a matching toolchain and epoch.
