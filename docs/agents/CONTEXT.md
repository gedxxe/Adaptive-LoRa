# Project context

Step 2 of the [reading order](README.md#reading-order). This page gives
the mental model that every other page assumes. It names facts and
points to their sources. It does not replace them.

## What the system is

Adaptive-LoRa is research firmware and host tooling for scheduled
telemetry on one LoRa channel. One Gateway and its Clients use the same
Heltec WiFi LoRa 32 V3.4 board (ESP32-S3 with an SX1262). It is a custom
point-to-point protocol, not LoRaWAN. Energy monitoring is the
application domain. The protocol carries opaque byte payloads.

The research question is which Clients one half-duplex Gateway should
poll together under an airtime budget, when it does not know which of them
hold new data. [Research questions and contribution](../research/README.md)

## The two modes

The Gateway chooses the group of each frame with one of two rules. Radio,
packets, frame, security, SF adaptation, airtime limits and Client firmware
are the same.

| | Rotation Mode | Freshness Mode |
|---|---|---|
| Name in code and serial output | `ROTATION` | `FRESHNESS` |
| Build | `heltec_wifi_lora_32_V3_secure`, the default | `heltec_freshness`, on the Gateway |
| Rule | The next Clients in registry order | The Clients with the largest expected age reduction, learned from earlier polls |
| Status | Baseline | Experimental, off by default until a radio comparison (B13) |

With Clients that all fit in one frame both modes choose the same group.
[Comparison](../research/SCHEDULER_COMPARISON.md)

## How one superframe works

The Gateway owns a fixed 15 s superframe. The single radio does one
thing at a time.

1. The Gateway sends a signed Beacon at the control SF (SF9). It lists
   the Clients of this frame and their payload ceilings.
2. Each listed Client with a pending sample sends a Request in its own
   window. The Request carries the Gateway session, the sample size and
   the last frame the Gateway acknowledged for this Client.
3. The Gateway sends one Grant. It assigns exact-length DATA slots and a
   DATA SF (SF7–SF10) per Client.
4. Each granted Client sends DATA in its slot at its granted SF. The
   Gateway answers with an ACK bitmap and a retry mask. Up to three retry
   rounds share at most four retry slots each.
5. The Gateway reviews each Client's result and adjusts the next DATA SF
   (ADR). A higher SF is a temporary trial until a later Request confirms
   a delivery made with it.

Every slot comes from the airtime equations in the
[protocol page](../en/SCHEDULED_LINK.md#airtime-and-slot-budget), and
the firmware asserts that the calendar fits the frame.
[Frame figure](../research/figures/adaptive-frame.svg)

## Profile

Since `0.3.0` the source tree builds one firmware image,
`heltec_wifi_lora_32_V3_secure`, with wire v7 (ADR-056). The Gateway and
every Client run it. A valid credential record in the `alora_nvs`
partition selects the role.

- **Registry.** Up to 128 Clients, sized by the provisioned credentials.
  Each frame serves one group of at most eight that fits the frame.
- **Security.** Signed Gateway control, authenticated Requests and
  encrypted DATA.
- **Build options.** Compile-time macros select the ADR rule, a fixed-SF7
  baseline, three experimental SF policy changes, application-only
  Clients and the loop watchdog. The factory image uses none.
  [Build options](../en/BUILD_OPTIONS.md)

The plaintext comparison images (wire v1, v2, v3, v5 and v6) remain in
the Git tag `v0.2.0-alpha.7`. One Gateway serves its registered Clients
in turns. Grant, bitmap and retry masks are one byte wide, so eight
Clients per frame is a wire limit. The
[scaling section](BACKLOG.md#scaling-to-128-clients) gives sweep times.

## Glossary

| Term | Meaning |
|---|---|
| Superframe, frame | One 15 s schedule period that starts with a Beacon |
| Roster, group | The Clients a Beacon lists for this frame |
| Registry, population | All Client IDs that a Gateway serves, at most 128 |
| Sweep | The frames that Rotation Mode needs to serve every registry position once |
| Opportunity | One frame in which a given Client is on the roster. ADR clocks count these. |
| Session, boot ID | The Gateway persists its ascending 32-bit session number before transmission. The Client chooses a random 32-bit boot ID. After a confirmed handshake the Client retains its Gateway session floor. |
| Control SF / DATA SF | SF9 for Beacon, Grant and bitmaps. The roster assigns Request SF9 or SF10. DATA uses SF7–SF10. |
| Trial, probe | A temporary higher or lower DATA SF waiting for a confirmed delivery |
| Receipt | The last acknowledged frame that a Client reports in its Request |
| Guard | The gap that absorbs software and radio timing around each slot: 160 ms, including the processing allowance |
| Wire version | Byte 2 of the 28-byte header, 7. Boards with different values ignore each other. |
| Schedule revision | Header field that separates v7 schedule layouts. Currently 4. |
| `alora_nvs` | The dedicated NVS partition for the role and credential records. The Arduino core never formats it. |

Gateway, Client, Beacon, Request, Grant, DATA and ACK bitmap are
capitalized protocol terms in every document.

## Code in one paragraph

`src/main.cpp` hands control to `Esp32Firmware`, which owns the storage,
radio and display adapters. `FirmwareRuntime` loads the role and
credentials from `alora_nvs`, starts the radio and the loop watchdog,
and runs `MulticlientLink` for the role. `MulticlientLink` uses the pure
schedule functions in `multiclient_protocol` and the SF policy in
`AdrPolicy`. `SecureLink` seals and opens every packet. `RadioDriver` owns radio state and deadlines
over `Sx1262Hardware`. Host tests run these production classes over fake
radios and fake storage. The [repository map](REPO_MAP.md) lists every
directory and the [firmware rules](FIRMWARE.md#module-ownership) give the
ownership table.

## Evidence state

The repository separates five kinds of evidence: a compile, a native
test, an analytical model, a simulation and a physical measurement.
[Claims and evidence](WRITING.md#claims-and-evidence)

- Software: the firmware image builds, and the native and Python suites
  pass with the defaults and with every SF option.
  The current counts are in the [results table](../en/PROGRESS.md).
- Physical: M0–M2 acceptance is in progress. Radio timing, range,
  multi-Client delivery and security timing on the Client are NOT
  MEASURED. The [milestone table](BACKLOG.md#milestones) lists what each
  milestone still needs.
- Models: the airtime, rotation and ADR models are calibrated against
  nothing physical yet. Their numbers are model output.

Write and report with these labels. Never promote a model or a fake-radio
test to RF proof. The [assurance page](../en/ASSURANCE.md#evidence-classes)
groups them into five classes for its traceability and readiness tables.

## Out of scope

Wi-Fi or other backhaul, Modbus/RS485, databases and dashboards, LoRaWAN
and SX1302 concentrators, OTA updates, concurrent multi-SF reception,
battery features and unrelated libraries. Do not add them. The
application connects through the payload API described in the
[integration notes](../en/SCHEDULED_LINK.md#integration).

## People and authority

The owner sets scope, runs the bench, holds credentials, decides the RF
profile and site, and merges pull requests unless a task says otherwise.
Agents prepare commands, analyze logs and change the repository within
the [contract](../../AGENTS.md). Ask the owner only for decisions that
belong to the owner. [Ask the owner](ROLES.md#ask-the-owner)

Next: [STATE.md](STATE.md).
