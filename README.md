# Adaptive-LoRa

*Adaptive TDMA Group Selection from Poll Outcomes in Airtime-Constrained Single-Radio LoRa*

[简体中文](README.zh-CN.md)

What if one low-cost Gateway with a single half-duplex LoRa radio could
monitor the energy use of a factory, without a multichannel concentrator?
It can poll only a few meters in each 15 s frame, and it does not know
which of them hold a new reading. Adaptive-LoRa studies which Clients to
poll together, using only what earlier polls returned.

The rule builds on Max-Weight scheduling for Age of Information
([Kadota et al., 2018](https://doi.org/10.1109/TNET.2018.2873606)) and on
age with random arrivals
([Kadota and Modiano, 2021](https://doi.org/10.1109/TMC.2019.2959774)),
with [LoRaHART](https://doi.org/10.4230/LIPIcs.ECRTS.2025.10) as the
reference for hardware-aware LoRa scheduling.

> **Status.** All results below come from models and host tests. Range,
> radio timing and delivery on air are NOT MEASURED.

**First bench pair:** select `heltec_wifi_lora_32_V3_secure` for both
boards. [First-build checklist](docs/en/BENCH_RUNBOOK.md#flash-the-firmware)

## Research questions

| | Question | Answer so far |
|---|---|---|
| RQ1 | Does Freshness Mode keep the data younger than Rotation Mode with the same frame, security and airtime limits? | Yes in 46 of 48 modeled scenarios, by 4.1 to 28.4 % |
| RQ2 | What does it cost? | A longer worst wait. With 128 SF7 Clients the longest gap was 86 sent frames against 43 |
| RQ3 | When does learning the demand help? | When reporting periods differ and no duty rule applies. At 1 % duty with 64 or 128 Clients it did not help |
| RQ4 | Do the answers hold on air? | NOT MEASURED |

## What is new

Age-based rules, polling with unknown queues and TDMA over LoRa are known.
We did not find earlier work that combines these parts:

1. **Learning from poll outcomes alone.** The Gateway estimates the
   reporting rate and the link quality of each Client from no Request,
   Request without DATA, and accepted DATA. Packets get no extra field.
2. **A group that fits the real frame.** The rule fills a 15 s calendar
   with signed control, retries and a different SF for each Client, on one
   radio and within the airtime limit.
3. **A bounded wait.** Every Client is polled again within $`R+N-1`$ sent
   frames, also when its estimate is wrong.
4. **Evidence from the firmware code.** The model and the host tests link
   the production selector. Results against the rule are reported too.

[Closest work, evidence and limits of the claim](docs/research/README.md)

## Adaptive-LoRa (Freshness Mode) compared with Adaptive-LoRa (Rotation Mode)

Both modes are the same radio system. They differ in one decision of the
Gateway: which Clients are polled in the next frame. Rotation Mode goes
through the list like a roll call. Freshness Mode polls first the Clients
whose data would become younger by the largest expected amount.

| Part | Rotation Mode (default) | Freshness Mode |
|---|---|---|
| Question for each frame | Whose turn is it? | Which poll makes the data youngest? |
| Uses | Position in the list and SFs | SFs and the results of earlier polls |
| Learns reporting rate and link quality | No | Yes |
| Client does not fit in the frame | The frame closes | The next Client in the order is tried |
| Poll without an answer | The Client waits a full sweep | The Client can be polled again soon |
| Longest wait for a poll | One sweep of $`W`$ sent frames | $`R+N-1`$ sent frames, $`R=\max(2,2W)`$ |
| Mean age, 48 modeled scenarios | Lower in 2 | Lower in 46 |
| Longest gap, 128 Clients at SF7 | 43 sent frames | 86 sent frames, bound 213 |
| Good for | A short, predictable gap, or a baseline | Young data with more Clients than fit in one frame |
| Build | `heltec_wifi_lora_32_V3_secure` | `heltec_freshness` on the Gateway |

Radio, packets, frame, security, SF adaptation, airtime limits and Client
firmware are the same. The Clients follow the Beacon and need no matching
option. While all Clients fit in one frame, both modes choose the same
group, so a test with one Client cannot compare them.

![The two rules side by side. Rotation Mode takes the next Clients of the registry. Freshness Mode ranks all Clients and fills the frame.](docs/research/figures/scheduler-comparison-rules.png)

[Derivation, figures, pros and cons](docs/research/SCHEDULER_COMPARISON.md) ·
[All results](docs/research/RESULTS.md) · [Build options](docs/en/CONFIGURATION.md#build-options)

## Airtime budget

```math
\begin{aligned}
T_{\mathrm{sym}}(s)&=2^{s}/B,\\
T_{\mathrm{air}}(L,s)&=\left[20.25+5\max\!\left(0,\left\lceil
                 \frac{8L+44-4s}{4s}\right\rceil\right)\right]T_{\mathrm{sym}}(s),\\
T_{\mathrm{slot},i}&=T_{\mathrm{air}}(\ell_i+28+4+16,\,s_i)+\delta,\\
T_{\mathrm{ctrl}}+T_{\mathrm{data}}+N_{\mathrm{r}}T_{\mathrm{retry}}+T_{\mathrm{tail}}
  &\le T_{\mathrm{frame}}=15\,\mathrm{s},\\
T_{\mathrm{air}}(L,s)+T_{\mathrm{wd}}&\le A_{\mathrm{rem}}(t).
\end{aligned}
```

The spreading factor $`s`$ is 7 to 10 and the bandwidth $`B`$ is 125 kHz, with preamble 8, CR 4/5, explicit header and CRC. $`L`$ is the encoded packet length in bytes. DATA carries $`\ell_i`$ application bytes, a 28-byte header, a 4-byte session field and a 16-byte authentication tag. The frame budget includes signed control, the guard times $`\delta`$ and $`N_{\mathrm{r}}=3`$ retry rounds. The radio transmits only when the packet and the 2 s driver watchdog $`T_{\mathrm{wd}}`$ fit into $`A_{\mathrm{rem}}(t)`$, the remaining airtime under every active access rule. [All terms](docs/en/SCHEDULED_LINK.md#airtime-and-slot-budget)

## Gateway and Client algorithms

Algorithm 1 runs on the Gateway in Freshness Mode. Algorithm 2 runs on
every Client in both modes. [LaTeX source](docs/research/figures/adaptive-algorithm.tex)

### Algorithm 1 (Gateway scheduling)

<img src="docs/research/figures/adaptive-algorithm-gateway.png" alt="Algorithm 1. Estimate poll outcomes, rank Clients and select a group that fits the frame." width="520">


<details>
<summary>Algorithm 1 symbols</summary>

| Symbol | Meaning |
|---|---|
| $`i`$, $`N`$, $`k`$ | Position of a Client in the registry, number of positions, lattice frame. |
| $`s_i`$, $`s_i^{\mathrm{R}}`$, $`\ell_{\max}`$ | Reserved DATA SF, Request SF and the DATA byte ceiling. |
| $`W`$, $`R`$ | Length of the reference cyclic sweep in sent turns, with the same SFs and ceiling. After $`R`$ turns of waiting, a Client has priority. |
| $`n_i`$, $`m_i`$, $`g_i`$, $`r_i`$, $`d_i`$ | Decayed counts of polls, polls that brought a valid Request, frames between polls, Requests and accepted DATA. |
| $`\phi_i`$, $`\tilde{g}_i`$ | Smoothed share of polls that brought a Request, and the mean poll gap. $`W`$ caps the gap, because a rarely polled Client would otherwise look idle. $`g_0`$ is 1 frame. |
| $`\hat{\lambda}_i`$, $`q_i`$, $`p_i`$ | Estimated arrival rate per frame, limited to the stated interval. Probability that a poll now brings a Request. Probability that a Request ends in accepted DATA. |
| $`x_i`$, $`h_i`$, $`w_i`$ | Frames since the last poll, frames since the last accepted DATA, sent turns since the last poll. |
| $`z_i`$ | Expected age of the newest waiting sample of a Poisson source, given at least one arrival. |
| $`I_i`$, $`f_i`$, $`\kappa_i`$ | Index, priority flag and sort key. Among Clients with priority the longest wait goes first. Registry order breaks ties. |
| $`\mathcal{S}_k`$, $`G`$, $`T_{\mathrm{res}}`$ | Roster, its limit of eight positions, and the full frame reservation with control, DATA, retries, guards and tail. |

The score uses the time since the last accepted DATA in place of the true
age. A wait is counted in sent Beacons. The Gateway reserves its airtime
before the Beacon and counts the turn only when the Beacon went out in time.
[Derivation and limits](docs/research/SCHEDULER_COMPARISON.md#algorithm)

</details>

### Algorithm 2 (Client delivery)

<img src="docs/research/figures/adaptive-algorithm-client.png" alt="Algorithm 2. Verify the Beacon, match the Grant to the current Request, send DATA, and check feedback." width="520">

<details>
<summary>Algorithm 2 symbols</summary>

| Symbol | Meaning |
|---|---|
| $`i`$ | This Client. |
| $`\mathit{beacon}`$ | Signed packet that opens the frame and names the Clients of the group. |
| $`D`$, $`\lvert D\rvert`$ | Oldest record that waits on the Client, and its size in bytes. |
| $`\ell_i`$ | Largest payload in bytes that this frame allows for the Client. |
| $`\mathit{grant}`$ | Signed permission to send. $`\varnothing`$ means that no valid Grant arrived in time. |
| $`\mathit{sent}`$ | 1 after at least one DATA transmission has started, else 0. |
| $`a`$, $`N_{\mathrm{r}}`$ | Attempt number from 0, and the number of retry rounds, 3. |
| $`\mathcal{A}`$, $`\mathcal{R}`$ | From the signed bitmap: Clients whose DATA was accepted, and Clients that may send again. $`\mathcal{R}`$ starts with this Client for the first attempt. |
| $`v`$ | 1 when the last bitmap was valid. Without a valid bitmap $`v=0`$ and both sets are empty. |

| Step | Meaning |
|---|---|
| `ReceiveBeacon`, `OldestRecord` | Check signature, timing and session of the Beacon. Read the oldest record. |
| `MyTurn` | The Beacon names this Client, a record waits and no backoff is active. |
| `ReserveAirtime` | Reserve the airtime of one Request and $`N_{\mathrm{r}}+1`$ DATA attempts. |
| `RequestGrant` | Send the authenticated Request. Accept only a timely signed Grant that matches it. |
| `SendData` | Attempt 0 uses the Client's own slot. Later attempts need a signed retry grant and repeat the same encrypted bytes. |
| `ReceiveBitmap` | Check the signed feedback of this round and return $`\mathcal{A}`$, $`\mathcal{R}`$ and $`v`$. |

| Result | Meaning |
|---|---|
| `PENDING` | No DATA was sent. The record waits for a later turn. |
| `NOT_ADMITTED` | The record is larger than $`\ell_i`$. |
| `ACCEPTED` | The Gateway accepted the record. The Client removes it from its flash queue. |
| `MISSING` | DATA was sent, and the last valid bitmap does not list it. |
| `UNKNOWN` | DATA was sent, and the last bitmap did not arrive or was not valid. |

[Full step definitions](docs/en/SCHEDULED_LINK.md#algorithm-notation)

</details>

## How it works

The gateway uses one half-duplex radio and can register up to 128 clients. Each frame has at most eight positions. The airtime budget can reduce that number as the [spreading factor varies by link](docs/en/SCHEDULED_LINK.md#airtime-and-slot-budget).

A Client transmits DATA only on a Grant tied to its current Request and within an admitted slot. The cumulative bitmap distinguishes application acceptance from a scheduled retry. Accepted delivery and persistent storage are separate outcomes.

![Gateway control and per-Client DATA share one radio](docs/research/figures/adaptive-architecture.svg)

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
[Integration](docs/en/SCHEDULED_LINK.md#integration) · [Agent handover](docs/en/OPERATIONS.md#connect-an-application)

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

[Bench runbook](docs/en/BENCH_RUNBOOK.md) · [Protocol](docs/en/SCHEDULED_LINK.md) · [Build options](docs/en/CONFIGURATION.md#build-options) · [RF profiles](docs/en/RF_PROFILES.md) · [Status](docs/en/ASSURANCE.md#status) · [Integration](docs/en/SCHEDULED_LINK.md#integration)

[GPL-3.0-only](LICENSE) · [Third-party terms](THIRD_PARTY.md) · [Engineering contract](AGENTS.md)
