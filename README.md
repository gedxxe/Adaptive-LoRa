# Adaptive-LoRa

*Adaptive TDMA Scheduling for Point-to-Multipoint LoRa Networks with a Single-Radio Gateway*

[简体中文](README.zh-CN.md) · [Research report](docs/research/README.md) · [Setup and field test](docs/en/BENCH_RUNBOOK.md)

What if one low-cost Gateway with a single half-duplex LoRa radio could collect
industrial telemetry from up to 128 Clients, without a multichannel
concentrator? That question motivates this project. The design draws on
Max-Weight scheduling for Age of Information
([Kadota et al., 2018](https://doi.org/10.1109/TNET.2018.2873606)), on age with
random arrivals
([Kadota and Modiano, 2021](https://doi.org/10.1109/TMC.2019.2959774)) and on
hardware-aware LoRa scheduling
([LoRaHART](https://doi.org/10.4230/LIPIcs.ECRTS.2025.10)). A scheduling idea can
look convincing on paper and still leave the practical question open: when
packets go missing and equipment restarts, does one such Gateway still get
timely readings over the weakest links? We want to answer it with real hardware
at an industrial site.

**Idea.** Many sensor boards, here called Clients, share one radio channel. If two of them send at once, both packets can be lost. So the Gateway
gives each Client its own short time to send, a *slot*. This is time division, TDMA. The Gateway is the same low-cost ESP32-S3 board as a
Client. Its one radio either sends or receives.

1. The Gateway sends one signed packet, the *Beacon*. It lists who may send in the next 15 to 240 s, when, and at which spreading factor (SF).
   A higher SF reaches farther and takes longer. The Beacon also acknowledges the readings that arrived since the one before.
2. Each listed Client answers in its slot with one encrypted packet. It holds a reading and says when the next one will be ready.
3. From these times and from the share of time in which it may transmit, the Gateway chooses the *span*, the time that the next Beacon covers: 2 to 32 frames of 7.5 s.

The end of each frame is open to Clients without a slot. In Adaptive Mode every 3rd frame, or each frame if many Clients are silent, has a slot at SF10 for Clients that no longer hear the Beacon. There are no other packets.

![One Gateway with one radio, up to 128 Clients, and two packet types](docs/research/figures/adaptive-architecture.svg)

**Results in short (`MODEL`).** We compared this schedule with a *fixed calendar*: each Client has its own slots, nobody acknowledges, and the Clients repeat blindly. The calendar is tuned for each case and knows the links and the reporting periods beforehand. The schedule has one setting and learns them.

- **Under joint disturbances (Plan 8) the calendar has younger data than wire v10.** The readings of the schedule are 1.66 times as old in the mean. It wins in 2 of 40 cases.
- **In a stable network (Plan 7) wire v10 has younger data than the calendar** by 3 to 9 % in the mean. This holds with 64 or 128 Clients when radios may send at least 1 % of the time, or 0.7 % with 128.

[Both results and where each design wins](#main-result)

> **Status: research prototype.** All results come from calculation, models and host tests. Range, radio timing, energy and delivery on air are
> NOT MEASURED. One Gateway serves one channel, and the study uses DATA payloads of 32 B, which hold a reading of 26 B.

**Start.** [Test with two boards](docs/en/BENCH_RUNBOOK.md) · [Repeat the tables without a board](#how-to-start) ·
[Research report](docs/research/README.md) · [Protocol](docs/en/SCHEDULED_LINK.md)

## What is new

1. **Point-to-multipoint LoRa with one ordinary half-duplex radio** at the Gateway, up to 128 Clients and no concentrator.
   One signed Beacon schedules many frames and acknowledges them, and a Client needs one packet for each reading. Firmware
   and model share the code for sizes, slot tables, SF and airtime, and the log of a Gateway can be replayed on a host.
2. **A TDMA schedule whose length follows the transmit-time limit.** Many regions let a radio send only a small share of the time.
   Before each Beacon the Gateway looks for a span of at most one minute that its airtime pays for and that serves every reading known to be due.
   If there is none, it weighs the number of slots against the time to the next Beacon. A table entry can repeat if no span serves all readings without that.
   For 128 Clients and a payload ceiling of 32 B, the wait for a slot or an authenticated reception in an open slot is at most 31 sent Beacons at 1 % and
   73 without a limit, or 21 and 35 if the Gateway takes no span back ([conditions of Proposition 3](docs/research/README.md#bound-on-the-wait)).
3. **What the limit costs.** The report calculates how many slots a Beacon can pay for, proves the bound on the
   wait, and gives a lower bound on the age of the data for schedules that send at most one packet of a Client in a frame under the channel model.
   The bound leaves out the Gateway limit. At 1 % or more, with periodic readings and continuous power, the age with wire v10 is 5 to 8 % above a numerical estimate of it
   (`MODEL`, [other seeds](docs/research/README.md#cost-and-service)). With wire v9 it was 7 to 15 % in three scenarios with lost Beacons, weak links or power cuts.
4. **Where the schedule wins.** A map over limit and number of Clients shows where this schedule, with acknowledgments and announced
   samples, has younger data than a calendar or ALOHA without them, and where it does not.

The next step is the test with two boards, then an industrial trial. [Steps](docs/research/README.md#11-from-the-model-to-an-industrial-trial)

The parts are known one by one, for example a schedule period computed for each round from reported demand
([Low-Power Wireless Bus, 2012](https://doi.org/10.1145/2426656.2426658)), TDMA with one LoRa radio
([Ngo et al., 2026](https://doi.org/10.3390/s26144381)), all slots of a node in one reply
([Haxhibeqiri et al., 2019](https://doi.org/10.1109/JIOT.2018.2878942)), grants that repeat
([Jiang et al., 2007](https://doi.org/10.1109/WICOM.2007.710)) and group
acknowledgments ([LoRaHART, 2025](https://doi.org/10.4230/LIPIcs.ECRTS.2025.10)).
In a targeted search, which was not a systematic review, we found no LoRa network that computes the span of each Beacon from the airtime
that is left and from announced readings.
[Comparison with the closest works](docs/research/README.md#what-is-new)

## New in wire v10 and v11

Wire v10 added five parts against the cases in which wire v9 lost ([decision](docs/en/DECISIONS.md#adr-120--wire-v10-a-compact-list-a-rescue-slot-and-weighed-losses)). None is a new idea, and the report names [where each is known from](docs/research/README.md#recovery-lists-and-losses).

| Case | What the schedule does now |
|---|---|
| Many Clients report every minute, and the Beacon is full | One bit for each Client names it in a list. Listed Clients share a period or take turns, and Gateway and Clients compute the same slots. |
| Packets are lost although the signal is strong | Such a loss counts less toward a higher SF |
| Three announced readings stay away and no slot is answered | The Gateway takes back the misses of the span, at most twice in a row |
| Readings come at random times | Frequent Clients get a repeating slot, rare ones use the open part |
| A Client no longer hears the Beacon at SF9 | After 8 min without a Beacon it may use the rescue slot at SF10. The limit is 40 min without a clock estimate and up to 4 h with one. |

In wire v11 the Beacon tells how often the rescue slot comes and the chance of using it. [Decision](docs/en/DECISIONS.md#adr-122--the-beacon-tells-the-rule-of-the-rescue-slot)

Mean age of the data in wire v11, relative to the baseline. Below 1 means younger data. Iteration 095 development results (`MODEL`), with 95 % intervals.

| Cells and queue | Baseline | Ratio | Younger / within 1 % / older |
|---|---|---:|---:|
| 40 with joint disturbances, newest sample only | Wire v10 | 0.665 [0.609, 0.730] | 38 / 0 / 2 |
| The same 40, original queue of eight records | Wire v10 | 0.936 [0.907, 0.966] | 30 / 2 / 8 |
| 123 of Plan 7, newest sample only | Wire v10 | 0.985 [0.972, 0.996] | 13 / 100 / 10 |
| 40 with joint disturbances, newest sample only | Tuned calendar | 1.132 [1.028, 1.249] | 16 / 1 / 23 |

- With eight records the age ratio for the best half of Clients is 1.003 [0.983, 1.019]. The share delivered is 0.985 [0.972, 1.000] times that of v10. Age increases most in P17-L1 (1.148) and P02-L1 (1.117). With only the newest sample queued, records are 1.052 [1.007, 1.099] times as old at delivery.
- With only the newest sample, against the calendar the ratio is 1.322 [1.199, 1.461] below a Gateway airtime limit of 1 %, and 0.937 [0.868, 1.009] at 1 % or above. The last interval includes 1.

In iteration 096 the default flash queue gives each accepted record an attempt within 16 eligible non-rescue DATA. A Client that sends only in rescue slots has no such bound. In 40 joint cells with 24 paired judgement seeds (`MODEL`), mean age is 0.415 [0.373, 0.465] times original v11 and 0.640 [0.590, 0.701] times v10 with the same rule. Against original v10, mean age is 0.397 [0.359, 0.444] and delivered share is 1.053 [1.031, 1.078]. Where the Gateway may send 1 % of the time or more, the age ratio of the half of the Clients with the youngest data is 1.126 [1.010, 1.301] against original v10, both with eight queue places, and 1.757 in P11-L0. Each arm ranks its own Clients, so the two halves can be different Clients.

The rule misses limits 9 and 10 in development models against original v11. In ordinary-load runs, the geometric mean age ratio is 1.237 and the worst is 1.448. In the 21 stable cells with eight records, the mean is 1.064 and the worst is 1.252 in 128-05. At Gateway limits of 2 % and above and with no limit, the stable-cell ratios are 1.00 to 1.02. In 128-05 original v11 kept data younger by leaving old records in the full queue for longer.

Against the tuned calendar with the same eight-record depth and held-sample option, mean age is 1.397 [1.210, 1.632] times the calendar's. It is 1.768 below a 1 % Gateway limit and 1.048 [0.984, 1.121] at 1 % and above. The refused first candidate was closer to the calendar at 1.120, but in one host run it delivered zero records from the store. The calendar can release a record after sending it. The schedule keeps accepted records until ACK. [Iteration 096 results](docs/research/README.md#iteration-096-model-results)

When an application needs only the latest value, one-place [`LATEST_VALUE`](docs/en/SCHEDULED_LINK.md#bounded-queue-and-duplicate-filter) replaces the old value and spends no turns on a backlog.

After an outage of 10 min at a limit of 1 %, all 80 host runs with one Client fell to at most one stored record in each of six consecutive windows of 10 min (`HOST_SM`, [decision](docs/en/DECISIONS.md#adr-128---let-a-filled-queue-empty)). The windows start 30 min after the outage at SF7 with a report every 30 s, and 60 min after it at SF9 with a report every 60 s. The planner before met this in 25 of 80 runs. In networks of 16 Clients after the same outage, none of 128 Clients stayed above one record through a full window at SF7, and 2 of 128 did at SF9. In a crowded table a queue can still stay full. The default Client keeps accepted records in flash until their ACK. A newer sample can replace a refused sample held in RAM, and a reset loses it.

Other Clients can pay for this. With 96 Clients, half at 60 s and half at 300 s, the data of the Clients with the longer report period gets 1.156 [1.088, 1.227] times as old (`MODEL`, [open](docs/en/ERROR_LOG.md#err-293---neighbours-pay-for-the-drain-in-mixed-networks)).

The Adaptive Gateway now listens for old rescue packets in the span of its first Beacon too. In host tests with one blind Client, it still hears nothing in 44.8 to 76.0 % of restarts, depending on rescue cadence. Silent radios retry every 600 s. Plan 9 has not run. On-air performance is NOT MEASURED. [Restart decision](docs/en/DECISIONS.md#adr-124---place-the-new-session-on-the-old-rescue-grid)

## Frame

![Spans and frames of wire v11 to scale](docs/research/figures/adaptive-frame.svg)

A Client attempts each reading at most once between two verified Beacons, as long as at most 64 attempts are open. Its queue retains unacknowledged readings subject to its
[delivery settings](docs/en/CONFIGURATION.md#delivery-mode).
With 32 B payloads a frame holds up to 16, 12, 7 or 4 slots at SF7 to SF10 (calculated).
[Protocol](docs/en/SCHEDULED_LINK.md)

## Main result

Plans 7 and 8 both use wire v10.

Age is the time since the newest received reading was taken, divided by the reporting period of the Client. In steady operation 0.5 is the lowest possible mean for periodic readings.
The tables give the age with the schedule divided by the age with the other design. Below 1 the schedule has the younger data. Bold values show where the other design is better.

- **The calendar has the younger data** with joint disturbances. With one change at a time it also has them with 16 Clients, with 128 at 0.5 %, with all 128 reporting every minute, with half or all of the Clients every minute at 0.5 %, with readings at random times, with weak links or blockage at tight limits, with interference that nothing survives, and in most cases with thresholds 3 dB higher.
- **The schedule has the younger data** on stable links with 64 Clients at every tested limit and with 128 from 0.7 %, when a fifth of them report every minute. This also holds when all report every 15 minutes, when half of them or all 64 report every minute at 1 % or more, and with lost packets alone.
- **Very old readings** are rarer with the calendar: it has less time with readings older than two periods in 93 of the 123 cases of Plan 7.

### Joint disturbances, Plan 8

Links drift, receivers need a stronger signal, bursts disturb the channel and extra Beacons are lost, all in the same run. 20 random networks with 32 to 128 Clients run twice each, without and with a loss that grows with the length of a packet: 40 cases, 24 seeds each (`MODEL`).

| Schedule against the tuned calendar | Cases | Age ratio | 95 % interval |
|---|---:|---:|---:|
| Planned comparison: 64 or 128 Clients, loss grows with the length | 10 | **1.637** | 1.380 to 1.941 |
| All cases | 40 | **1.664** | 1.469 to 1.884 |

Case by case, with simultaneous intervals, the schedule wins 2, loses 34, and 4 are open. Its readings are older than two periods in 23.2 % of the time, those of the calendar in 21.0 %, and this difference is open.
[Method and all cases](docs/research/README.md#joint-disturbances-plan-8)

### One change at a time, Plan 7

The [plan](tools/v10_study.py) was committed before the run: 123 cases, 40 seeds, 45,040 runs. Its 33 tests are all supported (`MODEL`), and 8 of them say that this calendar is better. The rule was developed on seeds 1 to 20 and confirmed on 9900 to 9939, in the same cases.
Over the 123 cases the schedule is younger in 73, the calendar in 40, and 10 are open.

![Age ratio of wire v10 to a tuned calendar, ALOHA and ideal carrier sense against the limit](docs/research/figures/adaptive-results-v10.svg)

In ALOHA the Clients send without slots. Like the calendar it has no acknowledgments, sends blind repeats and has its best setting for each case.

| Against, Clients | 0.5 % | 0.7 % | 1 % | 2 % | 5 % | 10 % | No limit |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Tuned calendar, 16 | **1.020** | **1.024** | **1.023** | **1.023** | **1.021** | **1.019** | **1.018** |
| Tuned calendar, 64 | 0.990 | 0.980 | 0.972 | 0.971 | 0.969 | 0.967 | 0.966 |
| Tuned calendar, 128 | **1.063** | 0.929 | 0.914 | 0.908 | 0.909 | 0.911 | 0.911 |
| ALOHA, 16 | 0.937 | 0.963 | 0.985 | 0.965 | 0.990 | 0.981 | 0.980 |
| ALOHA, 64 | 0.789 | 0.816 | 0.818 | 0.801 | 0.798 | 0.796 | 0.795 |
| ALOHA, 128 | 0.721 | 0.639 | 0.620 | 0.608 | 0.606 | 0.607 | 0.607 |

In this table each Client reports every 60 s with a chance of 20 % and else every 900 s, links are stable with 3 dB of margin, and nothing interferes. Other conditions, with 64 and 128 Clients in the first five rows:

| Condition | Age ratio to the calendar |
|---|---:|
| All report every 900 s | 0.95 to 0.98 |
| Half report every 60 s, 1 % or more | 0.83 to 0.94 |
| Half report every 60 s, 0.5 % | **1.05 and 1.17** |
| All 64 report every 60 s, 1 % or more | 0.82 to 0.90 |
| All 128 report every 60 s | **1.40 to 1.63** |
| Lost DATA, lost Beacons, or interference with 6 dB capture | 0.95 in the mean |
| Interference without capture | **1.03** |
| Readings at random times | **1.01** |
| Weak links or lost Beacons with blockage, tight limits | **1.04** |
| Reception thresholds 3 dB higher | **1.09** |
| Links that drift | 1.02, open (0.98 to 1.07) |

- **Very old readings.** With 128 Clients in the first table 0.42 % of the time is older than two periods, against 0.56 % with the schedule.
- **Transmit time.** In the first table a Client of the schedule transmits 0.23 to 0.60 times as long as one of the calendar. Listening time was not counted.
- **Better references.** A calendar that also knows all sampling times has younger data, ratio 1.05. So does ALOHA in which every Client can sense every other one, 1.04.
- **Against wire v9**, the version before, the data are 1 % younger in the first table and 25 % when half or all of the Clients report every 60 s. Wire v9 is younger in 2 of the 123 cases, by at most 1 %.
- **Without a test.** 29 cases have no test against the calendar. The [report](docs/research/README.md#hypotheses) names them.

[All results](docs/research/README.md#9-results)

## State of the firmware

No board has run this state of the firmware. Host tests check it, with the firmware compiled for a PC and a simulated radio. An audit in iteration 094 changed what an operator sees:

- **Samples.** The built-in sampler offers a sample again when the flash was busy. If the next sample is due first, it gives the old one up and `SAMPLE_LOST` reports it. A full queue still refuses new samples.
  An application on the Gateway can refuse a record for good, so that it no longer blocks the queue.
- **Worn flash.** The queue goes past a sector that it cannot write and reports `DELIVERY_SECTOR`. A damaged old sector no longer keeps a board off.
- **Radio restarts.** A silent Client or Gateway repeats the restart of its radio every 600 s, because a receiver can stop without an error. Two transmissions in a row that fail also restart the radio. The Gateway keeps its session and what it knows of its Clients.
- **Replaced boards.** There is a [procedure to replace a defective Client](docs/en/OPERATIONS.md#replace-a-defective-client-board). It includes a RESET of the Gateway.
- **Two boards with one image.** The installer lists the board of each image in a file beside the images and refuses a second board. If two boards still share an image, the Gateway reports packets with a lower boot number in `lower_boots`. It cannot see every such case.

[Operation](docs/en/OPERATIONS.md) · [Test status](docs/en/ASSURANCE.md#status)

<a name="mode-comparison"></a>

## Two modes

Both modes use the same packet format and security. They differ in how they choose table slots and use
open slots, next-sample hints and the correction for missed polls.

![Example of slot tables in Rotation and Adaptive Mode with eight Clients](docs/research/figures/adaptive-slots.svg)

| | Adaptive Mode (default) | Rotation Mode |
|---|---|---|
| Next Clients | Those that waited for more than 16 Beacons, then due probes and due samples, then Clients without a known sample, older records and other probes | The next ones in the registry |
| Span | 2 to 32 frames, entries can repeat | 2 to 16 frames, one slot for each Client |
| Uses the announced sample time | Yes | No |
| A slot does not fit in the frame | Try other candidates. A due sample can move to a later frame | Use the next frame |
| Compact list | Yes, when entries cannot serve the demand | No, and no rescue slot |
| A Client stays silent | Rarer probes | One slot in each pass |
| Use it for | Normal operation | Baseline of a comparison |
| Build | `heltec_wifi_lora_32_V3_secure` | `heltec_rotation` |

## Algorithms

[Symbols and derivation](docs/research/README.md#5-adaptive-schedule) ·
[LaTeX source](docs/research/figures/adaptive-algorithm.tex)

<img src="docs/research/figures/adaptive-algorithm-gateway.png" alt="Algorithm 1, wire v10 Gateway. Choose the span and its table under the transmit-time limit, send the Beacon and learn from each slot." width="560">

<img src="docs/research/figures/adaptive-algorithm-client.png" alt="Algorithm 2. Check the Beacon, read the acknowledgments, use the own slots or an open one, and send the newest record first." width="560">

<img src="docs/research/figures/adaptive-algorithm-adr.png" alt="Algorithm 3. Smooth the SNR, correct the thresholds from unanswered polls and choose the lowest SF that the corrected SNR allows." width="560">

<img src="docs/research/figures/adaptive-algorithm-turns.png" alt="Algorithm 4. Give the entries their slots, then let the members of the list take turns in registry order through the room of each frame." width="560">

## How to start

Use two Heltec WiFi LoRa 32 V3.4 boards of the 902–928 MHz variant, two antennas
and two USB-C data cables. Follow the [setup guide](docs/en/BENCH_RUNBOOK.md) in order:

1. Attach the antennas before powering the boards and confirm the permitted RF setup for your site.
2. Install PlatformIO and the host tools, identify both serial ports, and build and upload
   `heltec_wifi_lora_32_V3_secure` to both boards.
3. Provision one Gateway and one Client using the same credential generation. Reset both boards, check their
   configuration and capture the first DATA deliveries and their ACKs.

No board is needed to repeat the results. The last command prints the tables of
Plan 7 from the recorded runs. It needs Python 3.9 or newer and no packages:

```sh
git clone https://github.com/gedxxe/Adaptive-LoRa.git
cd Adaptive-LoRa
python -m tools.v10_tables
```

[All commands](docs/research/EXPERIMENTS.md)

## Limits

- One Gateway serves one channel. If it fails, the network stops, and the
  Clients keep their records until it returns.
- Periodic readings cannot have a mean age below half a reporting period.
- The time budgets for signature, encryption and radio changes are design values
  that a board has to confirm.
- A Client sends its first packet after a reset without proof that a live Gateway
  is present. [Threat model](docs/en/THREAT_MODEL.md)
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

The report on the earlier format, wire v7, is at commit
[`07bd457`](https://github.com/gedxxe/Adaptive-LoRa/blob/07bd457/docs/research/README.md).

## Citation and license

Author: I Gede Bagus Jayendra ([ORCID](https://orcid.org/0009-0003-5797-5538)), short form I. G. B. Jayendra.

| You used | Cite |
|---|---|
| The firmware, the tools or a result that you made with them | `adaptive_lora`, below |
| A number, a figure, a proof or the design from the [report](docs/research/README.md) | `adaptive_lora_report` in [BibTeX](CITATION.bib) or [RIS](CITATION.ris) |
| The paper | Not published. Its entry will be added here. |

```bibtex
@misc{adaptive_lora,
  author       = {Jayendra, I Gede Bagus},
  title        = {{Adaptive-LoRa: Adaptive TDMA Scheduling for Point-to-Multipoint LoRa Networks with a Single-Radio Gateway}},
  year         = {2026},
  month        = dec,
  howpublished = {Software, version 0.4.0-alpha.1},
  url          = {https://github.com/gedxxe/Adaptive-LoRa}
}
```

```text
TY  - COMP
AU  - Jayendra, I Gede Bagus
TI  - Adaptive-LoRa: Adaptive TDMA Scheduling for Point-to-Multipoint LoRa Networks with a Single-Radio Gateway
PY  - 2026
DA  - 2026/12/27
ET  - 0.4.0-alpha.1
UR  - https://github.com/gedxxe/Adaptive-LoRa
ER  -
```

Name the commit too, because the version number alone covers many states. `git rev-parse HEAD`
prints it. Add `note = {Commit <hash>}` in BibTeX or `N1  - Commit <hash>` in RIS, and link
`https://github.com/gedxxe/Adaptive-LoRa/tree/<hash>`. Other tools read [CITATION.cff](CITATION.cff).

A copy or a modified version must keep the copyright and the [notices](NOTICE), under
[GPL-3.0-only](LICENSE). The license [cannot demand a citation](https://www.gnu.org/licenses/gpl-faq.html#RequireCitation)
in a publication. We ask for it.

[Third-party terms](THIRD_PARTY.md) · [Security policy](SECURITY.md)
