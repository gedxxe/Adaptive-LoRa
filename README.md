# Adaptive-LoRa

*Adaptive TDMA Group Selection from Poll Outcomes in Airtime-Constrained Single-Radio LoRa*

[简体中文](README.zh-CN.md) · [Research report](docs/research/README.md) · [Setup and field test](docs/en/BENCH_RUNBOOK.md)

Adaptive-LoRa is a radio network for meters and sensors. One Gateway collects
short readings from up to 128 boards, called Clients, over LoRa, a slow
long-range radio. Every board has one radio that either sends or receives.
The Gateway therefore asks a few Clients at a time, in frames of 15 s.

Asking costs time on air, and the Gateway does not know who has a new
reading. The project studies one question: which Clients should it ask next,
if it can learn only from the answers to earlier questions?

![Gateway and Clients share one LoRa channel, and one packet is on air at a time](docs/research/figures/adaptive-architecture.svg)

The repository holds the ESP32-S3 firmware, the simulation models, the
recorded runs and the research report.

> **Status: research prototype.** All results come from calculation, models
> and host tests. Range, radio timing, energy and delivery on air are NOT
> MEASURED.

## Research questions

Age is the time since the newest received reading was taken, divided by the
reporting period of the Client. An age of 1 means one period old.

| | Question | Answer so far |
|---|---|---|
| RQ1 | Does choosing Clients from earlier poll results keep the data younger than a fixed rotation? | In the model yes, in 46 of 48 scenarios, by 4.1 to 28.4 %. Without a duty limit the age was 0.7 to 3.6 instead of 0.8 to 4.4. |
| RQ2 | What does it cost? | The longest wait for a poll about doubles: 86 frames instead of 43 with 128 Clients at SF7. Clients transmit more. |
| RQ3 | When does the learned demand help? | When reporting periods differ and no duty limit applies. At 1 % duty with 64 or 128 Clients it does not help. |
| RQ4 | Do the results hold on air? | NOT MEASURED |

## What is new

Adaptive-LoRa fills each radio frame with a whole group of Clients, and it
learns whom to choose from polls in which silence can mean two things: the
Client had nothing to send, or it was not heard. Learning from polls is known
from Wi-Fi, where [WiFresh (2021)](https://doi.org/10.1109/ICCCN52240.2021.9522228)
asks one source at a time. Filling whole LoRa frames is known from
[LoRaHART (2025)](https://doi.org/10.4230/LIPIcs.ECRTS.2025.10), which must be told the
reporting periods. This project joins the two for a Gateway with one radio.

1. **It learns two things from one poll.** Whether a Client asks for a slot
   shows how often it has data. Whether its data then arrive shows how good
   its delivery is. Clients send nothing extra. WiFresh needs an empty
   reply to tell silence from loss. The closest work,
   [Balci et al. (2025)](https://doi.org/10.1109/ICNC64010.2025.10993516), schedules
   Wi-Fi boards with a multi-armed bandit. It is not made for LoRa frames.
2. **It chooses the group inside the real frame.** Signed control packets,
   retries, each Client's own speed and the airtime limit are counted before
   anything is sent. [Li et al. (2019)](https://doi.org/10.1109/INFOCOM.2019.8737437) choose
   groups without losses or control cost, and
   LoRaHART uses a gateway that receives several signals at once.
3. **No Client is forgotten.** Within a Gateway session every Client is polled
   again within $`R+N-1`$ sent frames, however wrong the estimates are.
4. **The evaluation shows where learning stops helping.** It runs the selection
   code of the firmware and reports every case in which the rule loses.

We found no earlier work with this combination in a targeted search, which was
not a systematic review. The parts are known: age-based rules, also
[over LoRaWAN](https://doi.org/10.1109/SMARTAGRISUSY71530.2026.11690728), the
[rate estimate](https://doi.org/10.1609/aaai.v34i04.6067), and
[time slots with one LoRa radio](https://doi.org/10.3390/s26144381). The bound covers polls and
not deliveries.

[Contributions, limits and comparison with nine works](docs/research/README.md#what-is-new)

<a name="mode-comparison"></a>

## Adaptive-LoRa (Freshness Mode) compared with Adaptive-LoRa (Rotation Mode)

Radio, packets, security and Client firmware are the same. Only the Gateway
decides differently whom to poll. Rotation Mode goes through the list like a
roll call. Freshness Mode first takes Clients that have waited too long. It
then ranks the others by how much a poll is expected to lower the age of
their data.

| | Freshness Mode | Rotation Mode (default) |
|---|---|---|
| Next Clients | Overdue first, then the largest expected gain | The next ones in the list |
| Learns from earlier polls | Yes | No |
| A Client does not fit in the frame | Skip it and try the next | Close the frame |
| A poll gets no answer | The Client can be polled again soon | The Client waits a full round |
| Longest wait for a poll | $`R+N-1`$ sent frames, $`R=\max(2,2W)`$ | $`W`$ sent frames, one round |
| Use it when | More Clients exist than fit in one frame and the mean age matters | The longest wait must be short, or a baseline is needed |
| Gateway build | `heltec_freshness` | `heltec_wifi_lora_32_V3_secure` |

$`N`$ is the number of registered Clients and $`W`$ the length of one round.
While all Clients fit in one frame, both modes choose the same group.

![Rotation Mode takes the next Clients of the registry. Freshness Mode ranks all Clients and fills the frame.](docs/research/figures/scheduler-comparison-rules.png)

## Main result

The model has 48 scenarios with 16, 64 or 128 Clients, 20 seeds each. All
95 % intervals exclude zero. Values with a duty limit are nominal, without the
2 s reserve of the firmware.
[Log](logs/test/iteration-087-slot-times.log)

<!-- GAP w2-headroom: rows at 1 % duty here, and the 1 % statements and 48-scenario counts of this page -->

| Scenarios | Lower age with | Age, Freshness Mode | Age, Rotation Mode |
|---|---|---:|---:|
| 24 without a duty limit | Freshness Mode in 22, Rotation Mode in 2 | 0.667 to 3.556 | 0.760 to 4.436 |
| 8 at 1 % duty (nominal), 16 Clients | Freshness Mode in 8 | 6.417 to 9.462 | 7.238 to 11.680 |
| 16 at 1 % duty (nominal), 64 and 128 Clients | Freshness Mode in 16 | 18.654 to 62.976 | 22.906 to 82.616 |

Freshness Mode loses or does not help in these cases:

- With 16 Clients that report at random under light load it was 1.2 and
  1.9 % older.
- With 16 Clients and a 10 % duty limit (nominal) in the second model it was older,
  1.602 against 1.478.
- At 1 % duty with 64 or 128 Clients the data are tens of periods old in both
  modes.
- A rule that knows the reporting periods was better in 6 of 14 scenarios.
- A Client that is switched off keeps attracting polls. Its effect on the
  others is still open.

<!-- GAP w4-results: replace the last bullet with the measured effect of absent Clients. -->

[All results](docs/research/README.md#7-results)

## Gateway and Client algorithms

Algorithm 1 runs on the Gateway in Freshness Mode. Algorithm 2 runs on
every Client in both modes. [LaTeX source](docs/research/figures/adaptive-algorithm.tex)

### Algorithm 1 (Gateway scheduling)

Before each Beacon the Gateway estimates what a poll of each Client would
bring, sorts the Clients and fills the frame in that order.

<img src="docs/research/figures/adaptive-algorithm-gateway.png" alt="Algorithm 1. Estimate the poll outcome of each Client, sort the Clients and add those that fit the frame." width="520">

| Symbol | Meaning |
|---|---|
| $`i`$, $`N`$, $`k`$ | Position of a Client in the registry, number of positions, frame number. |
| $`s_i`$, $`s_i^{\mathrm{R}}`$, $`\ell_{\max}`$ | Larger of the desired and reserved DATA SF, Request SF, payload ceiling in bytes. |
| $`W`$, $`R`$ | Sent frames in one Rotation Mode sweep. Wait after which a Client is overdue. |
| $`n_i`$, $`m_i`$, $`g_i`$, $`r_i`$, $`d_i`$ | Decayed counts of polls, polls with a valid Request, frames between polls, Requests and accepted DATA. |
| $`\phi_i`$, $`\tilde{g}_i`$, $`g_0`$ | Share of polls with a Request, mean poll gap limited to $`W`$, prior gap of 1 frame. |
| $`\hat{\lambda}_i`$, $`q_i`$, $`p_i`$ | Estimated payloads per frame, probability that a poll brings a Request, probability that a Request ends in accepted DATA. |
| $`x_i`$, $`h_i`$, $`w_i`$ | Frames since the last poll, frames since the last accepted DATA, sent frames since the last poll. Without a poll or DATA in this session $`x_i=k`$ and $`h_i=k+1`$. |
| $`z_i`$ | Expected age of the newest waiting sample, at most $`h_i`$. |
| $`I_i`$, $`f_i`$, $`\kappa_i`$ | Index, overdue flag, sort key. |
| $`\mathcal{S}_k`$, $`G`$ | Group of the frame and its limit of 8 Clients. |
| $`T_{\mathrm{res}}`$, $`T_{\mathrm{frame}}`$ | Time reserved for control, DATA, retries and guards, and the frame length of 15 s. |

| Step | Meaning |
|---|---|
| `RotationSweep` (line 1) | Count the frames that Rotation Mode needs for all Clients at the present SFs. |
| Estimate (lines 3 to 6) | Learn demand and link from earlier polls. A silent Client and a lost Request look the same. |
| Rank (lines 7 and 8) | Weight the expected decrease of the squared age by the estimated rate. Overdue Clients go first, the longest wait before the others. |
| Pack (lines 9 to 11) | Add each Client that still fits. Skip the others. |
| Return (line 12) | Sort by Client ID for the Beacon. The poll counts only if the Beacon was sent in time. |

[Derivation, bound and limits](docs/research/README.md#5-group-selection)

### Algorithm 2 (Client delivery)

The Client asks for a slot when a Beacon names it. It sends DATA only with a
matching Grant and repeats it only when a signed bitmap allows it.

<img src="docs/research/figures/adaptive-algorithm-client.png" alt="Algorithm 2. Check the Beacon and the payload, request a Grant, send DATA and read the feedback of each round." width="520">

| Symbol | Meaning |
|---|---|
| $`i`$ | This Client. |
| $`\mathit{beacon}`$ | Signed packet that opens the frame and names the group. |
| $`D`$, $`\lvert D\rvert`$ | Payload that waits for the link, and its size in bytes with the record header, if used. |
| $`\ell_i`$ | Largest payload that the Beacon allows for this Client. |
| $`\mathit{grant}`$ | Signed permission to send. $`\varnothing`$ means that no matching Grant arrived in time. |
| $`\mathit{sent}`$ | 1 after a DATA transmission has started, else 0. |
| $`a`$, $`N_{\mathrm{r}}`$ | Round of the frame from 0, also without a transmission. Number of retry rounds, 3. |
| $`\mathcal{A}`$, $`\mathcal{R}`$ | Clients whose DATA was accepted, and Clients that may send in the next round. |
| $`v`$ | 1 if the bitmap of this round was valid. If not, $`v=0`$ and both sets are empty. |

| Step | Meaning |
|---|---|
| `ReceiveBeacon` (line 1) | Check signature, session and timing. |
| `MyTurn` (line 2) | The Beacon names this Client and a payload waits. A Beacon that only sets the clock does not count. |
| `PendingPayload` (lines 3 and 6) | Read the payload. A latest-value queue can replace it until the Request. |
| `SlotOpen` (line 5) | The Request slot is reached in time and no session backoff is active. |
| `ReserveAirtime` (line 8) | Check the airtime budget for a Request and four DATA attempts at SF10, plus 2 s. |
| `RequestGrant` (line 9) | Send the Request. Accept only a Grant that matches it. |
| `SendData` (line 13) | Round 0 uses the Client's own slot, later rounds a granted retry slot. Every attempt sends the same encrypted bytes. |
| `ReceiveBitmap` (line 14) | Check the signed feedback. Without it the next round has no retry. |

| Outcome | Meaning |
|---|---|
| `PENDING` | No DATA was sent. This is not a final result. A waiting payload stays for a later frame. |
| `NOT_ADMITTED` | The payload is larger than $`\ell_i`$. |
| `ACCEPTED` | A valid bitmap lists the Client. The queue then removes the record. If the removal fails, the record stays. |
| `MISSING` | DATA was sent, and the valid bitmap of the last round does not list the Client. |
| `UNKNOWN` | DATA was sent, and no valid bitmap of the last round arrived. The Gateway may have the payload. |

The stock flash queue keeps the record after every outcome except `ACCEPTED`.

## How to start

You need two Heltec WiFi LoRa 32 V3 boards with antennas, and a radio profile
that is permitted at your site. Never transmit without an antenna or a 50-ohm
load. Build firmware `0.3.0-alpha.1`:

```sh
pio run -e heltec_wifi_lora_32_V3_secure
```

The same image runs on both boards. A credential record makes one board the
Gateway and the other a Client. The [setup guide](docs/en/BENCH_RUNBOOK.md)
covers credentials, flashing and the first delivery. To use Freshness Mode,
build `heltec_freshness` for the Gateway.

No board is needed to repeat the results. This command prints the main table
from the recorded runs:

```sh
python tools/scheduler_comparison.py
```

[All commands](docs/research/EXPERIMENTS.md)

## Limits

- One Gateway serves one channel. If it fails, the network stops.
- At 32 B a frame holds three Clients at SF7, two at SF8 or SF9 and one at
  SF10. 128 is the size of the registry, not of a frame.
- A 1 % duty limit allows about nine full frames in an hour.
- Accepted DATA is not yet stored DATA. The application on the Gateway has to
  store it.
- The firmware refuses invalid radio profiles. This does not prove legal
  compliance at a site.

## Repository

| Folder | Content |
|---|---|
| [docs/research](docs/research/README.md) | Research report, commands, claims |
| `docs/en`, `docs/zh-CN` | [Protocol](docs/en/SCHEDULED_LINK.md), [configuration](docs/en/CONFIGURATION.md), [radio profiles](docs/en/RF_PROFILES.md), [operation](docs/en/OPERATIONS.md), [test status](docs/en/ASSURANCE.md) |
| `src`, `include`, `test` | Firmware and its tests |
| `tools` | Models, experiments, provisioning and bench tools |
| `logs` | Recorded runs |
| [AGENTS.md](AGENTS.md) | Rules for contributors and AI agents |

## Citation and licence

Cite the repository with the commit you used:

> Adaptive-LoRa: Adaptive TDMA Group Selection from Poll Outcomes in
> Airtime-Constrained Single-Radio LoRa, version 0.3.0-alpha.1, 2026.
> https://github.com/gedxxe/Adaptive-LoRa

[GPL-3.0-only](LICENSE) · [Third-party terms](THIRD_PARTY.md) · [Security policy](SECURITY.md)
