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

**Joint disturbances (Plan 8, `MODEL`).** With link drift, higher receive thresholds, interference and extra Beacon loss together, the tuned dense calendar has younger data. Across 40 scenarios the schedule-to-calendar age ratio is 1.664 [1.469, 1.884]. The prespecified comparison with length-dependent reception gives 1.637 [1.380, 1.941], a reversal. With simultaneous intervals the schedule wins in 2 cases, loses in 34, and 4 are open. [Joint results](docs/research/README.md#joint-disturbances-plan-8)

**Earlier simulation (Plan 7, `MODEL`).** With 64 or 128 Clients, of which a fifth report every minute and the others every 15 minutes on stable links, and a transmit-time limit of at least 1 % (0.7 % for 128), the newest readings at the Gateway are 3 to 9 % younger in the mean than with a fixed calendar that is tuned for each case and knows links and reporting periods.
The calendar stays younger in this mix with 16 Clients and with 128 at 0.5 %, with all 128 reporting every minute, with readings at random times, with weak links or blockage and lost Beacons for 16 Clients or at limits up to 0.7 %, and in three of four cases with thresholds 3 dB higher, with one open. With drifting links the comparison is open.
Over 123 cases the schedule is younger in 73, the calendar in 40, and 10 are open. In 93 cases the calendar has less time with readings older than two periods. [Main result](#main-result)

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

[Plan 8](docs/research/README.md#joint-disturbances-plan-8) finds older data with the adaptive schedule under joint disturbances. The tables below describe the earlier Plan 7 grid.

Age is the time since the newest received reading was taken, divided by the reporting period of the Client. In steady operation 0.5 is the lowest possible mean for periodic readings.
The [plan](tools/v10_study.py) was committed before the run: 123 cases, 40 seeds, 45,040 runs, 33 tests, all supported (`MODEL`). The rule was developed on seeds 1 to 20 and confirmed on 9900 to 9939, in the same cases.

![Age ratio of wire v10 to a tuned calendar, ALOHA and ideal carrier sense against the limit](docs/research/figures/adaptive-results-v10.svg)

The calendar gives each Client fixed slots. In ALOHA the Clients send without slots. Both have no acknowledgments and send blind repeats, and both have their best setting for each case. The schedule has one setting for all.
The tables give the age with the schedule divided by the age with the other design. Below 1 the schedule has the younger data, and bold values show where the other design is better.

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

- **Very old readings.** The calendar has less time with readings older than two periods in 93 of 123 cases. With 128 Clients in the first table 0.42 % of the time is older than two periods, against 0.56 % with the schedule.
- **Transmit time.** In the first table a Client of the schedule transmits 0.23 to 0.60 times as long as one of the calendar. Listening time was not counted.
- **Better references.** A calendar that also knows all sampling times has younger data, ratio 1.05. So does ALOHA in which every Client hears every other one perfectly, 1.04.
- **Against wire v9**, the version before, the data are 1 % younger in the first table and 25 % when half or all of the Clients report every 60 s. Wire v9 is younger in 2 of the 123 cases, by at most 1 %.
- **Without a test.** 29 cases have no test against the calendar. The [report](docs/research/README.md#hypotheses) names them.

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
