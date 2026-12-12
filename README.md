# Adaptive-LoRa

[简体中文](README.zh-CN.md)

Authenticated TDMA and per-link spreading factors for industrial telemetry. One half-duplex Gateway registers up to 128 Clients and selects at most eight airtime-feasible positions per frame.

**First bench pair** · Select `heltec_wifi_lora_32_V3_secure` in PIOArduino for both boards. The default image uses wire v7 and schedule 4. [First-build checklist](docs/en/BENCH_RUNBOOK.md#flash-the-firmware)

## Airtime budget

```math
\begin{aligned}
T_{\rm sym}(s)&=2^s/B,\\
T_{\rm air}(L,s)&=\left[20.25+5\max\!\left(0,\left\lceil
                 \frac{8L+44-4s}{4s}\right\rceil\right)\right]T_{\rm sym}(s),\\
T_{\rm slot}(i)&=T_{\rm air}(\lambda_i+28+4+16,s_i)+\delta,\\
T_{\rm ctrl}+T_{\rm data}+rT_{\rm retry}+T_{\rm tail}
  &\le T_{\rm frame}=15\,\mathrm{s},\\
T_{\rm air}(L,s)+T_{\rm watchdog}&\le A(t)\quad\text{before SET\_TX}.
\end{aligned}
```

For the deployed PHY, $B=125$ kHz, $s=7$–$10$, preamble 8, CR 4/5, explicit header and CRC. $L$ is the encoded packet length in bytes. DATA carries $\lambda_i$ application bytes, a 28-byte header, a 4-byte session field and a 16-byte authentication tag. The frame budget includes signed control, guards and $r$ retry rounds. $A(t)$ is the remaining airtime under every active access rule.

## Gateway and Client algorithms

The listings show the schedule and its security checks. [LaTeX source](docs/research/figures/adaptive-algorithm.tex)

### Algorithm 1 (Gateway scheduling)

<img src="docs/research/figures/adaptive-algorithm-gateway.png" alt="Algorithm 1. Select a group, verify Requests and DATA, and schedule retries and feedback." width="520">

### Algorithm 2 (Client delivery)

<img src="docs/research/figures/adaptive-algorithm-client.png" alt="Algorithm 2. Verify the Beacon, match the Grant to the current Request, send DATA, and check feedback." width="520">

## How it works

A Client transmits DATA only on a Grant tied to its current Request and within an admitted slot. The cumulative bitmap distinguishes application acceptance from a scheduled retry. Accepted delivery and persistent storage are separate outcomes.

![Gateway control and per-Client DATA share one radio](docs/research/figures/adaptive-architecture.svg)

![A Gateway selects one airtime-feasible group per frame](docs/research/figures/rotation.svg)

## Testing method

<a name="flash-and-configure"></a>

Build firmware `0.3.0-alpha.1` with `pio run -e heltec_wifi_lora_32_V3_secure`. Use the bench runbook for provisioning and the first paired test. The `probe` command queues a test report. Compare Gateway `APP_PAYLOAD` with Client `result=accepted`. Physical timing and range remain NOT MEASURED.

[Bench runbook](docs/en/BENCH_RUNBOOK.md) · [Protocol](docs/en/SCHEDULED_LINK.md) · [Build options](docs/en/BUILD_OPTIONS.md) · [RF profiles](docs/en/RF_PROFILES.md) · [Results](docs/en/PROGRESS.md) · [Integration](docs/en/SCHEDULED_LINK.md#integration)

[GPL-3.0-only](LICENSE) · [Third-party terms](THIRD_PARTY.md) · [Engineering contract](AGENTS.md)
