# Adaptive-LoRa

*Adaptive TDMA Group Selection from Poll Outcomes in Airtime-Constrained Single-Radio LoRa*

[简体中文](README.zh-CN.md)

What if we could monitor industrial energy use with a low-cost Gateway using one half-duplex LoRa radio, without a multichannel concentrator? That question motivates us to study which Clients the Gateway should poll together when airtime is limited. The design draws on Kadota et al.’s Max-Weight scheduling for Age of Information and Kadota and Modiano’s work on stochastic update arrivals, with LoRaHART as a reference for hardware-aware LoRa scheduling. The method uses Request and DATA outcomes from earlier polls to select the next TDMA group within the frame and Gateway airtime budgets. A scheduling idea can make a convincing case on paper and still leave an important question open. We want to answer ours in a working factory. When packets go missing and equipment restarts, can one low-cost Gateway still get timely readings from the meters with the weakest links? [Max-Weight scheduling](https://doi.org/10.1109/TNET.2018.2873606) · [Stochastic update arrivals](https://doi.org/10.1109/TMC.2019.2959774) · [LoRaHART](https://doi.org/10.4230/LIPIcs.ECRTS.2025.10)

ROTATION is the default cyclic baseline. FRESHNESS is the experimental selector in the `heltec_freshness` preset. The evidence below is from models and host tests. Industrial field validation is pending. [Build options](docs/en/BUILD_OPTIONS.md)

In the [32-Client simulation with a Gateway restart](docs/research/DUTY_LIMITED_MODE.md#iteration-076-population-and-restart-validation), FRESHNESS reduced mean age of information. The longest gap between deliveries, averaged across runs, increased from 31,006 to 32,294 seconds.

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

For the reference PHY, $B=125$ kHz, $s=7$–$10$, preamble 8, CR 4/5, explicit header and CRC. $L$ is the encoded packet length in bytes. DATA carries $\lambda_i$ application bytes, a 28-byte header, a 4-byte session field and a 16-byte authentication tag. The frame budget includes signed control, guards and $r$ retry rounds. $A(t)$ is the remaining airtime under every active access rule.

## Gateway and Client algorithms

The listings show the schedule and its security checks. [LaTeX source](docs/research/figures/adaptive-algorithm.tex)

### Algorithm 1 (Gateway scheduling)

<img src="docs/research/figures/adaptive-algorithm-gateway.png" alt="Algorithm 1. Select a group, verify Requests and DATA, and schedule retries and feedback." width="520">

### Algorithm 2 (Client delivery)

<img src="docs/research/figures/adaptive-algorithm-client.png" alt="Algorithm 2. Verify the Beacon, match the Grant to the current Request, send DATA, and check feedback." width="520">

## How it works

The gateway uses one half-duplex radio and can register up to 128 clients. Each frame has at most eight positions. The airtime budget can reduce that number as the [spreading factor varies by link](docs/research/EXPERIMENT_RESULTS.md).

A Client transmits DATA only on a Grant tied to its current Request and within an admitted slot. The cumulative bitmap distinguishes application acceptance from a scheduled retry. Accepted delivery and persistent storage are separate outcomes.

![Gateway control and per-Client DATA share one radio](docs/research/figures/adaptive-architecture.svg)

![A Gateway selects one airtime-feasible group per frame](docs/research/figures/rotation.svg)

## Store-and-forward (default ON)

**Client.** Up to eight pending records survive a reboot in `alora_fifo`,
a dedicated internal flash partition. The oldest record goes first.
Later records wait until the Client gets an ACK for the head. With a
32 B payload ceiling, the application has 26 B per record.

**Gateway.** `RecordSink` detects duplicate record IDs while running.
The stock Gateway acknowledges acceptance of diagnostic metadata.
For durable application delivery across Gateway restarts, attach an
application sink that commits each sample idempotently before acknowledging
it. Give each measurement a stable application ID that survives retries
and record-sequence wrap.
[Integration](docs/en/SCHEDULED_LINK.md#integration) · [Agent handover](docs/agents/INTEGRATION_PROMPT.md)

Run `status` to see `DELIVERY_MODE`. Run `delivery off` to use legacy
single-sample delivery, or `delivery on` to enable the persistent FIFO
and record mode. A change pauses new samples, waits for the pending
queue to drain, saves the setting and reboots. Keep the Gateway in
its current mode while Clients drain before switching it. All boards
must use the same mode to exchange data. If a change is still draining,
enter the current mode again to cancel it.

Upgrade both roles with the build's partition table and keep the
existing NVS and app offsets. Do not erase flash. Drain and back up
pending records before changing credentials or downgrading.
[Upgrade and rollback](docs/en/CONFIGURATION.md#delivery-mode) · [Application integration](docs/en/SCHEDULED_LINK.md#integration)

## Testing method

<a name="flash-and-configure"></a>

Build firmware `0.3.0-alpha.1` with `pio run -e heltec_wifi_lora_32_V3_secure`. Use the bench runbook for provisioning and the first paired test. The `probe` command queues a test report. Compare Gateway `APP_PAYLOAD` with Client `result=accepted`. Physical timing and range remain NOT MEASURED.

[Bench runbook](docs/en/BENCH_RUNBOOK.md) · [Protocol](docs/en/SCHEDULED_LINK.md) · [Build options](docs/en/BUILD_OPTIONS.md) · [RF profiles](docs/en/RF_PROFILES.md) · [Results](docs/en/PROGRESS.md) · [Integration](docs/en/SCHEDULED_LINK.md#integration)

[GPL-3.0-only](LICENSE) · [Third-party terms](THIRD_PARTY.md) · [Engineering contract](AGENTS.md)
