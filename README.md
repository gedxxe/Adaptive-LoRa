# Adaptive-LoRa

[简体中文](README.zh-CN.md)

**Research topic** — Reliability-aware TDMA scheduling and link adaptation for single-radio LoRa industrial energy monitoring networks. The project studies how delivery gaps and airtime change as one half-duplex Gateway serves more Clients with different link qualities.

<img width="570" src="docs/research/figures/project-profile.svg" alt="Heltec V3.4, SX1262, C++17, Python and RadioLib 7.8.1">

<a name="flash-and-configure"></a>

[Flash and configure](docs/en/BENCH_RUNBOOK.md) · [Protocol and equations](docs/en/SCHEDULED_LINK.md) · [Results and research plan](docs/en/PROGRESS.md)

![Gateway and Clients share a fixed control PHY and use per-Client DATA spreading factors](docs/research/figures/adaptive-architecture.svg)

## How it works

The Gateway sends a Beacon at SF9. Clients request space for their payload and transmit only after a matching Grant. The Gateway sets DATA SF7–SF10 per Client, reserves slots for retries, and reports which packets it accepted through an ACK bitmap. The same radio switches between control and DATA phases. Bandwidth, coding rate, and requested TX power stay fixed. After a reset the Gateway stays silent for one superframe, so Clients finish the previous calendar first.

![One Gateway rotates through airtime-feasible groups, each using one frame](docs/research/figures/rotation.svg)

The default wire-v5 profile serves a fixed roster of up to eight Clients. The opt-in wire-v6 and wire-v7 profiles register up to 128 Clients per Gateway and select an airtime-feasible group of at most eight every 15 s. Wire v7 signs Gateway control, authenticates Requests, and encrypts DATA with keys derived from each Client's credentials. The configured registry size tells you how many Clients take turns. Delivery gaps depend on the sweep length and on how often each Client completes the exchange. A host soak runs all 128 registry positions through the production state machines. [Wire v7 and capacity](docs/en/SCHEDULED_LINK.md#secure-wire-v7) · [Modeled delivery gaps](docs/en/PROGRESS.md#secure-rotation-experiment) · [128-Client soak](docs/en/PROGRESS.md#randomized-multi-client-verification)

## Testing method

Use the same profile and release, currently `0.2.0-alpha.7`, on the Gateway and every Client. Give each Client a unique ID and confirm the wire version in serial status.

- **Wire v5** generates a 32-byte sample for the fixed-roster test. [Flash and set roles](docs/en/BENCH_RUNBOOK.md#flash-and-set-roles)
- **Wire v7** uses per-board credentials and schedule revision 2. Since `0.2.0-alpha.4`, provisioned Clients queue 32-byte test samples automatically. Match `APP_PAYLOAD` on the Gateway with `result=accepted` on the Client. The `probe` command remains available for manual tests. An existing pair can reuse its NVS credentials when you upload the new firmware. [Flash, provision, and test v7](docs/en/BENCH_RUNBOOK.md#test-the-secure-candidate)

The radio checks the v7 slot deadline again after preparing the packet. A missed slot logs `radio_launch_late` so it can be distinguished from a missing Grant or ACK in the field logs. [Timing and recovery](docs/en/SCHEDULED_LINK.md#secure-schedule-capacity)

## Airtime budget

```math
\begin{aligned}
\eta &= \eta_{\mathrm{header}} + \eta_{\mathrm{session}} + \eta_{\mathrm{tag}},\\
\tau_{\mathrm{slot},\iota}
  &= \tau_{\mathrm{air}}(\lambda_\iota+\eta,\sigma_\iota)+\delta,\\
\tau_{\mathrm{used}}
  &= \tau_{\mathrm{ctrl}}+\tau_{\mathrm{data}}
   +\varrho\,\tau_{\mathrm{retry}}+\tau_{\mathrm{tail}},\\
\tau_{\mathrm{used}} &\leq \tau_{\mathrm{frame}}.
\end{aligned}
```

Here $\lambda_\iota$ is the application payload size, $\sigma_\iota$ the DATA SF, and $\delta$ the slot guard. DATA overhead $\eta$ includes the header, session field, and, for v7, the authentication tag. $\tau_{\mathrm{ctrl}}$ includes each feedback window and uses the encoded control packet sizes for the selected profile. The retry pool reserves the longest eligible slots. [Airtime derivation](docs/en/SCHEDULED_LINK.md#airtime-and-slot-budget) · [Kalman estimator](docs/en/SCHEDULED_LINK.md#loss-cause-aware-adr)

## Gateway and Client algorithms

The listings show the shared schedule and the additional checks in wire v7. [LaTeX source](docs/research/figures/adaptive-algorithm.tex)

### Algorithm 1 (Gateway scheduling)

<img src="docs/research/figures/adaptive-algorithm-gateway.png" alt="Algorithm 1. Select a group, verify Requests and DATA, and schedule retries and feedback." width="520">

### Algorithm 2 (Client delivery)

<img src="docs/research/figures/adaptive-algorithm-client.png" alt="Algorithm 2. Verify the Beacon, match the Grant to the current Request, send DATA, and check feedback." width="520">

## Q&A

**What is this for?** Low-rate telemetry with scheduled access on one LoRa radio. Energy monitoring is the research application. The protocol carries generic byte payloads.

**How do I connect it to another system?** The [integration notes](docs/en/SCHEDULED_LINK.md#integration) describe the payload API, delivery results and sample persistence. Define your payload, acknowledgment semantics, timing and tests before writing adapters.

Project-authored code is offered under [GPL-3.0-only](LICENSE). See [third-party terms and release obligations](THIRD_PARTY.md). Changes follow the [engineering contract](AGENTS.md).
