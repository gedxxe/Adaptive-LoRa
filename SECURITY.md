# Security policy

Adaptive-LoRa is a research prototype for polling sensors over LoRa. It has
had no independent security assessment. On-air behavior is NOT MEASURED. The [threat model](docs/en/THREAT_MODEL.md) lists what the firmware
protects and what stays open. [简体中文](docs/zh-CN/THREAT_MODEL.md) Read
[Operations](docs/en/OPERATIONS.md#check-every-board) before a pilot.

## Supported versions

| Version | Supported |
|---|---|
| `main`, firmware `0.4.0-alpha.1`, wire v11, schedule revision 8 | Yes |
| Other wire and schedule revisions | No. Upgrade the Gateway and Clients together. |

An alpha release can change the packet, record or credential format. Every
board of a network must run the same release.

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
[decision record](docs/en/DECISIONS.md). Details are published after the fix
is on `main`, unless both sides agree otherwise.

## Scope

In scope: firmware in `src/` and `include/`, wire v11, the tools in `tools/`
and the documented procedures.

Out of scope: jamming, a compromised Gateway, physical attacks on a board
while flash encryption is off, side channels, and faults in dependencies.
Report a fault in a dependency to its project and tell the maintainer the
affected version. If you are not sure, use the private channel.

## Dependency security inventory

Check the versions in [THIRD_PARTY.md](THIRD_PARTY.md) for known
vulnerabilities before a pilot and after each update. RadioLib drives the
SX1262. Mbed TLS does all the cryptography of the firmware. The two Python
packages make the keys and the NVS images.

Builds pin `SOURCE_DATE_EPOCH` to the commit time (ADR-054), so two
builds of one commit with the same toolchain give the same image.
