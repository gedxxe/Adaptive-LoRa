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

The end of each frame is open to Clients without a slot. In Adaptive Mode every 7th frame has a slot at SF10 for Clients that no longer hear the Beacon. There are no other packets.

![One Gateway with one radio, up to 128 Clients, and two packet types](docs/research/figures/adaptive-architecture.svg)

**Result of the present version, wire v10.** TODO-CONFIRM: the confirming run has not finished. In the exploration its data are 1 % younger than with wire v9 in the main load, 9 % with one change of traffic or links and 12 % with
other load, packet length or disturbances. A calendar tuned for each case is younger in 40 of 123 cells, the schedule in 70, and 13 are undecided. The ratio lies between 0.83 and 1.63 ([log](logs/test/iteration-093-development.md#exploration-of-plan-7)). The rule was chosen on the same seeds, so these numbers confirm nothing.

**Result of the version before, wire v9, in simulation (`MODEL`).** The newest readings at the Gateway are 2 to 10 % younger than with a fixed calendar, where each Client
keeps the same slots and nothing is acknowledged. They are 19 to 37 % younger than with ALOHA, where Clients send without a schedule. Both were tuned for each case.
This holds with 64 or 128 Clients, each with a 20 % chance of reporting every 60 s and else every 900 s, links with 3 dB of margin, no interference, permanent power, a queue of one reading and a transmit-time limit of 1 % or more.
The calendar is better at a limit of 0.5 %, with readings at random times, in the mean with links that drift out of range, and when it knows all sampling
times in advance. [Main result](#main-result)

> **Status: research prototype.** All results come from calculation, models and host tests. Range, radio timing, energy and delivery on air are
> NOT MEASURED. One Gateway serves one channel, and the study uses readings of 32 B.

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
   The bound leaves out the Gateway limit. At 1 % or more, with periodic readings and continuous power, the age is 5 to 8 % above a numerical estimate of it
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

## New in wire v10

Five parts were added against the cases in which wire v9 lost ([decision](docs/en/DECISIONS.md#adr-120--wire-v10-a-compact-list-a-rescue-slot-and-weighed-losses)). None is a new idea, and the report names [where each is known from](docs/research/README.md#recovery-lists-and-losses).

| Case | What the schedule does now |
|---|---|
| Many Clients report every minute, and the Beacon is full | One bit for each Client names it in a list. Listed Clients share a period or take turns, and Gateway and Clients compute the same slots. |
| Packets are lost although the signal is strong | Such a loss counts less toward a higher SF |
| Three announced readings stay away and no slot is answered | The Gateway takes back the misses of the span, at most twice in a row |
| Readings come at random times | Frequent Clients get a repeating slot, rare ones use the open part |
| A Client no longer hears the Beacon at SF9 | From 8 to 40 min after the last Beacon it may use the rescue slot at SF10 |

## Frame

![Spans and frames of wire v10 to scale](docs/research/figures/adaptive-frame.svg)

A Client attempts each reading at most once between two verified Beacons. Its queue retains unacknowledged readings subject to its
[delivery settings](docs/en/CONFIGURATION.md#delivery-mode).
With 32 B readings a frame holds up to 16, 12, 7 or 4 slots at SF7 to SF10 (calculated).
[Protocol](docs/en/SCHEDULED_LINK.md)

## Main result

TODO-CONFIRM: the results of plan 7 for wire v10 replace this section. Everything below is the study of **wire v9**, without the five new parts.

Age is the time since the newest received reading was taken, divided by the
reporting period of the Client. In steady operation 0.5 is the lowest possible mean for
periodic readings. The [plan](tools/v9_study.py) of the study was committed before the run:
77 cells, 40 seeds, 85 comparisons in 7 hypotheses (`MODEL`). This is the third confirming run. After the first the
baselines were tuned again, and after the second a fault in the span rule of the adaptive schedule was corrected. Each new run used unused seeds.

![Age ratio of the adaptive schedule to four designs against the limit](docs/research/figures/adaptive-results.svg)

The calendar gives each Client fixed slots. In ALOHA the Clients send without slots, or in its slotted form at common slot
times. Both have no acknowledgments and send blind repeats. The table gives the age with the adaptive schedule divided by the age with the other design, for each transmit-time limit. Below 1 the adaptive
schedule has the younger data. Bold values show where the other design is better.

| Against, Clients | 0.5 % | 0.7 % | 1 % | 2 % | 5 % | 10 % | No limit |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Calendar, 16 | **1.02** | **1.01** | 1.00 | 0.99 | 0.98 | 0.98 | 0.98 |
| Calendar, 64 | **1.02** | 1.00 | 0.98 | 0.97 | 0.97 | 0.96 | 0.96 |
| Calendar, 128 | **1.15** | 0.95 | 0.92 | 0.91 | 0.90 | 0.90 | 0.90 |
| Better form of ALOHA, 16 | 0.93 | 0.96 | 0.98 | 0.96 | 0.97 | 0.98 | 0.98 |
| Better form of ALOHA, 64 | 0.79 | 0.82 | 0.81 | 0.80 | 0.78 | 0.78 | 0.78 |
| Better form of ALOHA, 128 | 0.78 | 0.67 | 0.66 | 0.64 | 0.63 | 0.63 | 0.63 |

The other designs have their best setting for each cell, the adaptive schedule has one for all. The calendar also knows all links and
reporting periods, which the adaptive schedule has to learn. It does not know the sampling times, which the Clients of the adaptive schedule
announce. A calendar that knows these too, before the start, is better: with 64 or 128 Clients at 1 % or more the adaptive data are 3 to 8 % older
([check after the run](docs/research/README.md#rq2-comparison-with-the-calendar-and-aloha)).

- **It wins** with 64 or 128 Clients and a limit of 1 % or more if readings are periodic, each Client reports every 60 s with a chance of 20 % and else every 900 s, links are stable with 3 dB of margin and no interference, the Clients have permanent power and
  each keeps only its newest reading: 2 to 10 % younger than the calendar, and 19 to 37 % younger than the better form of ALOHA.
  Its Clients transmit 0.57 to 0.72 times as long as those of a calendar with one repeat, and the Gateway confirms the records that it accepts. At 1 % both deliver 95 to 97 %.
  With 64 Clients at 1 %, lost Beacons and blockage (ratio 1.01), weak links (1.00) or a queue of eight readings as in the default firmware (1.01) take away the gain over the calendar.
- **The gain has limits.** Tests after the study show that at 1 % the calendar has the younger data
  if all Clients report every 60 s (ratio 1.47 with 64 Clients, 2.69 with 128), if another transmitter uses the channel 5 % of the time (1.25 and 1.29), or with 64 Clients if the links have 1.5 dB less margin
  (1.04, and 1.02 with 128, where the interval includes 1) ([table](docs/research/README.md#where-the-result-ends)). ALOHA has no carrier sense here.
- **It is even** with 16 Clients under the same conditions, within 2 % of the calendar. A better calendar, made after the study, is 2 to 3 % younger at 1 %, at 2 % and without a limit, the three limits that were tested.
- **It does not win** at 0.5 %, where the calendar is 2 % younger with 64 Clients and 13 % with 128, with readings at random times (1 to 19 %), and in the
  mean with links that drift out of range (ratio 1.27 to 1.85). It also loses at 0.7 % and below with lost Beacons and blockage (1.10 to 1.17), weak links (1.04 to 1.13) or
  a queue of eight (1.01 to 1.09), with weak links and 16 Clients at 2 % (1.05), and with periods from 60 to 2,860 s in one network (1.06 with 64 Clients at 0.5 %, 1.04 with 128 at 0.7 %).
- **The parts.** Without the announced times the data are 21 % older, and with 64 or 128 Clients at 1 % or more 9 to 34 % older than those of the calendar. The computed span is in the mean as good as the best constant span chosen for each cell, and
  one constant for all cells is at least 3 % older on the tuning seeds 1 to 10. Repeats give 14 and 12 % with 128 Clients at 0.7 and 0.5 %, 1 % at 1 %, and nothing above.
  Without the open part, random readings are 1.5 times as old. The order of the slots hardly matters.
- **Against the earlier format**, wire v8, the ratio is 0.20 to 0.99. Only with random readings, 128 Clients and no limit is wire v8 younger, by 4 %.

[All results](docs/research/README.md#9-results)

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

<img src="docs/research/figures/adaptive-algorithm-gateway.png" alt="Algorithm 1. Choose the span and its table under the transmit-time limit, send the Beacon and learn from each slot." width="560">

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

No board is needed to repeat the results. The last command prints the tables of the
report from the recorded runs. It needs Python 3.9 or newer and no packages:

```sh
git clone https://github.com/gedxxe/Adaptive-LoRa.git
cd Adaptive-LoRa
python -m tools.v9_tables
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

## Citation and licence

Cite the repository with the commit you used:

> Adaptive-LoRa: Adaptive TDMA Scheduling for Point-to-Multipoint LoRa Networks
> with a Single-Radio Gateway, version 0.4.0-alpha.1, 2026.
> https://github.com/gedxxe/Adaptive-LoRa

[GPL-3.0-only](LICENSE) · [Third-party terms](THIRD_PARTY.md) · [Security policy](SECURITY.md)
