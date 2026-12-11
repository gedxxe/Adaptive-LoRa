# Adaptive-LoRa

[简体中文](README.zh-CN.md)

**Research topic** — Reliability-aware TDMA scheduling and link adaptation for single-radio LoRa industrial energy monitoring networks. The project studies how delivery gaps and airtime change as one half-duplex Gateway serves more Clients with different link qualities.

<img width="570" src="docs/research/figures/project-profile.svg" alt="Heltec V3.4, SX1262, C++17, Python and RadioLib 7.8.1">

<a name="flash-and-configure"></a>

[Flash and provision](docs/en/BENCH_RUNBOOK.md) · [Protocol and equations](docs/en/SCHEDULED_LINK.md) · [Configuration](docs/en/CONFIGURATION.md) · [RF profiles](docs/en/RF_PROFILES.md) · [Operations](docs/en/OPERATIONS.md) · [Security](SECURITY.md) · [Threat model](docs/en/THREAT_MODEL.md) · [Secure deployment](docs/en/SECURE_DEPLOYMENT.md) · [Build options](docs/en/BUILD_OPTIONS.md) · [Results and research plan](docs/en/PROGRESS.md)

![Gateway and Clients share a fixed control PHY and use per-Client DATA spreading factors](docs/research/figures/adaptive-architecture.svg)

## How it works

The Gateway sends a Beacon at SF9. Clients request space for their payload and transmit only after a matching Grant. The Gateway sets DATA SF7–SF10 per Client, reserves slots for retries, and reports which packets it accepted through an ACK bitmap. The same radio switches between control and DATA phases. Bandwidth, coding rate, and requested TX power stay fixed. After a reset the Gateway stays silent for one superframe, so Clients finish the previous calendar first.

![One Gateway rotates through airtime-feasible groups, each using one frame](docs/research/figures/rotation.svg)

The firmware has one profile, wire v7. One Gateway registers up to 128 Clients and selects an airtime-feasible group of at most eight every 15 s. The Gateway signs its control frames, authenticates each Request, and receives DATA encrypted with keys derived from each Client's credentials. The registry size sets how many Clients take turns. Delivery gaps depend on the sweep length and on how often each Client completes the exchange. A host soak runs all 128 registry positions through the production state machines. [Wire v7 and capacity](docs/en/SCHEDULED_LINK.md#secure-wire-v7) · [Modeled delivery gaps](docs/en/PROGRESS.md#secure-rotation-experiment) · [128-Client soak](docs/en/PROGRESS.md#randomized-multi-client-verification)

## Testing method

From a clean checkout, set up the project Python and PlatformIO, build the
default image and run the host checks before connecting a board.
[Toolchain and verification](docs/agents/VERIFY.md#prerequisites) · [CI gates](docs/en/CI.md)

Flash release `0.3.0-alpha.1` on the Gateway and every Client with `pio run -e heltec_wifi_lora_32_V3_secure -t upload`. Generate one credential generation for the network and install each board's image into its `alora_nvs` partition. A firmware-only upload that keeps the partition layout preserves these credentials. Clients with the `synthetic` workload queue 32-byte test samples automatically. Match `APP_PAYLOAD` on the Gateway with `result=accepted` on the Client. The `probe` command queues one manual test report if the payload ceiling permits 32 B. [Flash, provision and test](docs/en/BENCH_RUNBOOK.md)

The radio checks the slot deadline again after preparing the packet. A missed slot logs `radio_launch_late` so it can be distinguished from a missing Grant or ACK in the field logs. A loop that stops for 5 s resets the board through the task watchdog. [Timing and recovery](docs/en/SCHEDULED_LINK.md#schedule-timing)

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

Here $\lambda_\iota$ is the application payload size, $\sigma_\iota$ the DATA SF, and $\delta$ the slot guard. DATA overhead $\eta$ includes the header, session field and authentication tag. $\tau_{\mathrm{ctrl}}$ includes each feedback window and uses the encoded, signed control packet sizes. The retry pool reserves the longest eligible slots. [Airtime derivation](docs/en/SCHEDULED_LINK.md#airtime-and-slot-budget) · [Kalman estimator](docs/en/SCHEDULED_LINK.md#loss-cause-aware-adr)

## Gateway and Client algorithms

The listings show the schedule and its security checks. [LaTeX source](docs/research/figures/adaptive-algorithm.tex)

### Algorithm 1 (Gateway scheduling)

<img src="docs/research/figures/adaptive-algorithm-gateway.png" alt="Algorithm 1. Select a group, verify Requests and DATA, and schedule retries and feedback." width="520">

### Algorithm 2 (Client delivery)

<img src="docs/research/figures/adaptive-algorithm-client.png" alt="Algorithm 2. Verify the Beacon, match the Grant to the current Request, send DATA, and check feedback." width="520">

## Build options

The factory image needs no options. Compile-time options select the Gateway scheduler, the ADR rule (delivery window, EWMA or Kalman), a fixed-SF7 baseline, three experimental SF policy changes, the default Client workload and the loop watchdog. A provisioned Client takes its workload from the role record. [Build options and status](docs/en/BUILD_OPTIONS.md)

Site settings are not compiled in. The channel frequency, TX power, payload ceiling and Client workload live in each board's role record, written offline from a deployment profile and checked against the board profile before the radio starts. The record also names a regional RF profile, the antenna gain and the feeder loss: without a valid profile the radio stays off, and every transmission is counted against the profile's duty cycle. [Configuration](docs/en/CONFIGURATION.md) · [RF profiles](docs/en/RF_PROFILES.md)

## Q&A

**What is this for?** Low-rate telemetry with scheduled access on one LoRa radio. Energy monitoring is the research application. The protocol carries generic byte payloads.

**How do I connect it to another system?** The [integration notes](docs/en/SCHEDULED_LINK.md#integration) describe the payload API, delivery results and sample persistence. Define your payload, acknowledgment semantics, timing and tests before writing adapters.

**Where are the earlier comparison profiles?** Wire v1, v2, v3, v5 and v6 builds remain in the Git tag `v0.2.0-alpha.7`. [ADR-056](docs/en/DECISIONS.md)

Project-authored code is offered under [GPL-3.0-only](LICENSE). See [third-party terms and release obligations](THIRD_PARTY.md). Changes follow the [engineering contract](AGENTS.md).
