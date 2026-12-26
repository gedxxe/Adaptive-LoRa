# Adaptive-LoRa

*Adaptive TDMA Group Selection from Poll Outcomes in Airtime-Constrained Single-Radio LoRa*

[简体中文](README.zh-CN.md) · [Research report](docs/research/README.md) · [Setup and field test](docs/en/BENCH_RUNBOOK.md)

Adaptive-LoRa is a radio network for meters and sensors. One Gateway collects
short readings from up to 128 boards, called Clients, over LoRa, a slow
long-range radio. The Gateway has one radio, which either sends or receives, so
it asks a few Clients at a time, in frames of 15 s.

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
| RQ1 | Does choosing Clients from earlier poll results keep the data younger than a fixed rotation? | In the model yes, with every Client present: in all six scenarios of each of two planned studies, by 12.5 to 35.3 %, and in 46 of 48 scenarios of an unplanned grid, by 4.1 to 28.4 %. Without a duty limit the age was 0.7 to 3.6 instead of 0.8 to 4.4, at 1 % duty with 64 or 128 Clients 19.1 to 63.0 instead of 23.1 to 87.3. |
| RQ2 | What does it cost? | The longest wait for a poll about doubles: 86 sent frames instead of 43 with 128 Clients at SF7. Clients transmit more. Clients that stay off made the data of the others older than with the rotation in 8 of 18 scenarios. |
| RQ3 | When does the learned rate help as a weight? | In the model mainly when reporting periods differ and no duty limit applies, and there it raises the age in seconds. At 1 % duty with 64 or 128 Clients it did not help. |
| RQ4 | Do the results hold on air? | NOT MEASURED |

## What is new

Adaptive-LoRa fills each radio frame with a group of Clients. It learns whom to
choose only from earlier polls, in which silence can mean that a Client had
nothing to send or that a packet was lost.

1. **It learns two things from one poll.** How often a poll brings a Request,
   and how often a Request ends in accepted data. Clients send nothing extra.
   [Balci et al. (2025)](https://doi.org/10.1109/ICNC64010.2025.10993516)
   keep one value for each Wi-Fi source, and
   [WiFresh (2021)](https://doi.org/10.1109/ICCCN52240.2021.9522228) needs an empty
   reply. Both values are proxies: a lost Beacon lowers the first like an empty
   queue does, and a refusal by the application lowers the second like a lost
   packet does.
2. **It chooses the group inside the complete frame.** Signed control packets,
   retries, reserved speeds and the airtime limit are counted before anything is
   sent. [LA-EXP (2024)](https://doi.org/10.3390/s24072222) chooses LoRaWAN
   groups from event reports and distances.
   [LoRaHART (2025)](https://doi.org/10.4230/LIPIcs.ECRTS.2025.10) needs the
   reporting periods.
3. **Every Client is polled again.** Within a Gateway session with a fixed
   registry this takes at most $`R^{*}+N-1`$ sent frames, however wrong the
   estimates are. The bound covers polls and not deliveries.
4. **The evaluation shows where the rule loses.** It runs the selection code of
   the firmware and reports the tested cases with a higher age.

We found no earlier work with this combination in a targeted search, which was
not a systematic review. The parts are known: age-based rules, also
[over LoRaWAN](https://doi.org/10.1109/SMARTAGRISUSY71530.2026.11690728),
[rates learned from visits](https://doi.org/10.1609/aaai.v34i04.6067), and
[time slots with one LoRa radio](https://doi.org/10.3390/s26144381).

[Contributions, limits and comparison with ten works](docs/research/README.md#what-is-new)

<a name="mode-comparison"></a>

## Freshness Mode compared with Rotation Mode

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
| A poll gets no answer | The Client can be polled again soon | The Client waits a full sweep |
| Longest wait for a poll | $`R^{*}+N-1`$ sent frames, $`R^{*}=\max(2,2\max W)`$ | $`N`$ sent frames, and $`W`$ while DATA and Request SFs stay the same |
| Use it when | More Clients exist than fit in one frame, all are reachable, and the mean age matters | The longest wait must be short, Clients can stay off, or a baseline is needed |
| Gateway build | `heltec_freshness` | `heltec_wifi_lora_32_V3_secure` |

$`N`$ is the number of registered Clients. A sweep is one pass of Rotation Mode
through the list, $`W`$ is its length in sent frames, and $`\max W`$ is the
largest $`W`$ during the wait.
While all Clients fit in one frame, both modes choose the same group.

![Rotation Mode takes the next Clients of the registry. Freshness Mode ranks all Clients and fills the frame.](docs/research/figures/scheduler-comparison-rules.png)

## Main result

In two studies that were planned before their runs, with 40 seeds, 16, 64 or 128
Clients and every Client present, Freshness Mode had the lower mean age in all
six scenarios of each, by 12.5 to 35.3 %. [First
study](logs/test/iteration-088-baselines-summary.txt), [second
study](logs/test/iteration-088-second-summary.txt)

The table shows a larger grid without a plan. It has 48 scenarios with 16, 64 or
128 Clients, 20 seeds each. The spreading factor (SF) of each Client is fixed.
All 95 % intervals exclude zero. Like the firmware, this model sends a frame
only if its airtime plus 2 s is left under the duty limit. Values marked nominal
come from runs without this reserve.
[Log](logs/test/iteration-088-grid-report.log)

| Scenarios | Lower age with | Age, Freshness Mode | Age, Rotation Mode |
|---|---|---:|---:|
| 24 without a duty limit | Freshness Mode in 22, Rotation Mode in 2 | 0.667 to 3.556 | 0.760 to 4.436 |
| 8 at 1 % duty, 16 Clients | Freshness Mode in 8 | 6.523 to 9.904 | 7.449 to 12.296 |
| 16 at 1 % duty, 64 and 128 Clients | Freshness Mode in 16 | 19.134 to 63.039 | 23.083 to 87.339 |

Freshness Mode loses or does not help in these cases:

- With 16 Clients that report at random under light load it was 1.2 and
  1.9 % older.
- With 16 Clients and a 10 % duty limit (nominal), in a second model, it was
  older: 1.602 against 1.478.
- Under a duty limit other ways to use the channel had a much lower age. With 128
  Clients at 1 % (nominal) and fixed SFs, in the second model, it was 53.07 with
  Freshness Mode, 2.34 with `ALOHA`, in which Clients send at random without
  schedule or acknowledgment, and 0.96 with a signed fixed calendar. The calendar
  was younger in all eight scenarios with a duty limit. It cannot change the SF
  of a Client and is not in the firmware. `ALOHA` also delivered a larger share
  of the readings in 14 of 17 scenarios of that model.
  [Log of the calendar](logs/test/iteration-068-duty-initial-summary.log)
- At 1 % duty with 64 or 128 Clients the data are tens of periods old in both
  modes. Polling the oldest data first (`MAX_AGE`), without learning, had a lower
  mean age than Freshness Mode in 11 of these 16 scenarios. With absent Clients
  `MAX_AGE` was far worse than both modes.
- A rule that knows the reporting periods had a lower age in all six scenarios
  of the baseline study in which every Client answered. Freshness Mode was
  3.3 to 48.0 % older.
- Clients that stay off to the end of the run made the data of the others older
  than with the rotation in 8 of 18 scenarios (nominal), and in 7 with the 2 s
  reserve.
  In these seven, all without a duty limit, they were 27 to 52 % older. An
  absence of 6 h did this only with 16 Clients, 1.12 against 0.97. After the
  return the others were younger than with the rotation in all eight scenarios.
  A rule that polls the least recently polled Client first (`LRP_SKIP`), without
  learning, was younger than Freshness Mode in 9 of the 18 scenarios and older in
  9. Against the rotation it was never older in the 24 scenarios of that study.
- Without a duty limit 61 to 86 % of the gain over a simpler rule with one
  estimate came from the weight for the reporting rate, which raised the age in
  seconds. At 1 % duty the same study showed no gain over the simpler rule. A
  benefit of the second estimate is not shown. In the 48 scenarios above, at 1 %
  duty, the weight lowered the age in 4 of 8 scenarios with 16 Clients and raised
  it in 10 of 16 with 64 or 128 Clients.
  [First study](logs/test/iteration-088-baselines-summary.txt),
  [second study](logs/test/iteration-088-second-summary.txt)

Rotation Mode is therefore the default: Clients that stay off take no extra
polls, and its longest wait is short. Under a duty limit the frame format needs
work before the selection rule.

[All results](docs/research/README.md#7-results)

## Gateway and Client algorithms

Algorithm 1 is the selection with default settings. The airtime check of the
Gateway runs after it and can defer the frame. Algorithm 2 shows the normal flow
of one frame on the Client, in both modes.
[LaTeX source](docs/research/figures/adaptive-algorithm.tex)

### Algorithm 1 (Gateway scheduling)

Before each Beacon the Gateway estimates what a poll of each Client would
bring, sorts the Clients and fills the frame in that order.

<img src="docs/research/figures/adaptive-algorithm-gateway.png" alt="Algorithm 1. Compute a proxy of the age decrease for each Client, sort the Clients and add those that fit the frame." width="520">

| Symbol | Meaning |
|---|---|
| $`i`$, $`N`$, $`k`$ | Position of a Client in the registry, number of positions, frame number. |
| $`s_i`$, $`s_i^{\mathrm{R}}`$, $`\ell_{\max}`$ | Larger of the desired and reserved DATA SF, Request SF, payload ceiling in bytes. |
| $`W`$, $`R`$ | Sent frames in one Rotation Mode sweep at the present DATA and Request SFs. Wait after which a Client is overdue. |
| $`n_i`$, $`m_i`$, $`g_i`$, $`r_i`$, $`d_i`$ | Decayed counts of polls, polls with a valid Request, frames between polls, Requests and accepted DATA. |
| $`\phi_i`$, $`\tilde{g}_i`$, $`g_0`$ | Request productivity: smoothed share of polls with a valid Request. Mean poll gap limited to $`W`$, prior gap of 1 frame. |
| $`\hat{\lambda}_i`$, $`q_i`$, $`p_i`$ | Productivity rate: $`\phi_i`$ as a rate per frame. Predicted probability that a poll brings a Request. DATA acceptance: share of Requests that end in accepted DATA. |
| $`x_i`$, $`h_i`$, $`w_i`$ | Frames since the last poll, frames since the last accepted DATA (a duplicate counts), sent frames since the last poll, counting frame $`k`$. Without a poll or DATA in this session $`x_i=k`$, $`h_i=k+1`$, and $`w_i`$ counts from the session start. |
| $`z_i`$ | Mean age of the newest waiting sample if arrivals are random at rate $`\hat{\lambda}_i`$, at most $`h_i`$. |
| $`I_i`$, $`f_i`$, $`\kappa_i`$ | Index, a proxy for the decrease of the squared age. Overdue flag, sort key. |
| $`\mathcal{S}_k`$, $`G`$ | Group of the frame and its limit of 8 Clients. |
| $`T_{\mathrm{res}}`$, $`T_{\mathrm{frame}}`$ | Time reserved for control, DATA, retries, guards and the 0.3 s at the end, and the frame length of 15 s. |

| Step | Meaning |
|---|---|
| `RotationSweep` (line 1) | Count the frames that Rotation Mode needs for all Clients at the present SFs. |
| Estimate (lines 3 to 6) | Compute the proxies from earlier polls. An empty queue and a lost Beacon or Request look the same. |
| Rank (lines 7 and 8) | Weight a proxy of the squared-age decrease by the productivity rate. Overdue Clients go first, the longest wait before the others. |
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
| `UNKNOWN` | DATA was sent, and no valid bitmap of the last round arrived, or the schedule was lost first. The Gateway may have the payload. |

The stock flash queue keeps the record after every outcome except `ACCEPTED`.

Not shown: if a new Beacon arrives or the Client loses the schedule while a
delivery is open, the delivery ends as `UNKNOWN` when DATA was sent, and else the
payload stays in the queue. The Gateway sends the Grant and the bitmaps only when
at least one valid Request arrived.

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
- A 1 % duty limit allows about nine full frames in an hour. With one poll in
  each reporting period of 1 h that is enough for 24 Clients at SF7 or 8 at SF10
  (calculated, without losses).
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
