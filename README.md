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

Adaptive-LoRa is a radio network for meters and sensors. One Gateway collects
short readings from up to 128 boards, called Clients, over LoRa, a slow
long-range radio. The Gateway is the same low-cost ESP32-S3 board as a Client. It
has one radio, which either sends or receives, on one channel.

The Gateway sends one signed Beacon on a 15 s grid, subject to its airtime budget. It says which Clients
may send in this frame, when, and at which spreading factor (SF), and it
acknowledges the readings of the frame before. Each Client answers with one
encrypted packet that holds a reading and says when the next one will be ready.
There are no other packets.

![One Gateway with one radio, up to 128 Clients, and two packet types](docs/research/figures/adaptive-architecture.svg)

The repository holds the ESP32-S3 firmware, the simulation models, the
recorded runs and the research report.

> **Status: research prototype.** All results come from calculation, models
> and host tests. Range, radio timing, energy and delivery on air are NOT
> MEASURED.

## What is new

1. **An adaptive schedule that follows announced demand.** One byte in each packet
   tells the Gateway when the next reading is ready and a slot will be useful. For Clients that cannot announce, it
   learns the report rate. Silent Clients are probed ever more rarely, free slots go
   to those that waited longest, and every Client gets a slot within a proven number
   of sent frames.
2. **An SF rule that corrects its own thresholds.** It brings outer-loop link adaptation,
   a standard method of cellular networks, to the SF of LoRa slots. It counts only
   unanswered polls followed by DATA from the same boot, and takes a larger step when
   the frame has spare time.
3. **Point-to-multipoint TDMA with one ordinary half-duplex radio**, up to 128 Clients
   and no concentrator. Slots, SFs and acknowledgments share one signed Beacon. With
   32 B readings a frame serves up to 32 Clients at SF7 or SF8, 21 at SF9 and 13 at
   SF10 (calculated). The earlier format of this project served 3, 2, 2 and 1.
4. **A way from the model to a trial.** Firmware and model share the code for sizes,
   calendar, selection and SF, and the log of a Gateway can be replayed on a host. The
   planned comparison includes the cases in which the design does not win. The test
   with two boards and the industrial trial are still to be done.

The parts are known one by one, for example TDMA with one LoRa radio
([Ngo et al., 2026](https://doi.org/10.3390/s26144381)), an adaptive SF in such a
network ([Coutinho et al., 2023](https://doi.org/10.3390/fi15080273)), a slot map from
the reported state of the nodes
([Hashim et al., 2026](https://doi.org/10.22247/ijcna/2026/07)) and group
acknowledgments ([LoRaHART, 2025](https://doi.org/10.4230/LIPIcs.ECRTS.2025.10)).
In a targeted search, which was not a systematic review, we found no work that
joins them.
[Comparison with the closest works](docs/research/README.md#what-is-new)

## Frame

![One frame of the earlier format with 3 Clients and one of wire v8 with 28 Clients, to scale](docs/research/figures/adaptive-frame.svg)

A reading that gets lost is not repeated in the same frame. The Client keeps it
until a Beacon acknowledges it, and gets a slot in a later frame, usually the next.
Under a transmit-time limit of 1 % the Gateway spaces its Beacons. One 32-slot
Beacon every 105 s gives a long-run rate of about 1,097 slots per hour.
[Protocol](docs/en/SCHEDULED_LINK.md)

## Main result

Age is the time since the newest received reading was taken, divided by the
reporting period of the Client. In steady operation 0.5 is the lowest possible mean for
periodic readings. The [plan](tools/v8_study.py) of the study was committed before the run:
26 scenarios, 40 seeds, six hypotheses (`MODEL`).

![Mean age of four designs in 15 scenarios](docs/research/figures/adaptive-results.svg)

| Clients, scenario | Adaptive | Fixed TDMA | ALOHA | Younger wire v7 |
|---|---:|---:|---:|---:|
| 16, all on | 0.536 | 0.543 | 0.656 | 0.776 |
| 128, all on | 0.553 | 0.698 | 1.24 | 2.49 |
| 64, on and off | 0.783 | 0.897 | 1.06 | 2.59 |
| 64, random reports | 1.37 | 1.41 | 1.55 | 3.05 |
| 16, 1 %, all on | 0.749 | 0.597 | 0.647 | 9.28 |
| 128, 1 %, all on | 1.08 | 0.717 | 1.24 | 51.6 |

Fixed TDMA and ALOHA have their best setting for each scenario, Adaptive Mode has one
setting for all.

- **Against the earlier format**, in the better of its two modes, the data are younger
  in all 26 scenarios, by a factor of 1.43 to 11.7 with 16 Clients and 2.20 to 53.1 with
  64 or 128. Both 95 % lower bounds reach 3 in 20 scenarios. The comparison with wire-v8
  Rotation points to the frame and Beacon pacing. The SF rule also changed. In seconds it is
  smaller, for example 871 to 431 s with 64 Clients that go on and off.
- **Without a transmit-time limit** the data are younger than with both simple methods in 19
  of 20 scenarios. A fixed calendar that knows the links is 1.01 to 1.26 times as old, and
  3.18 and 4.31 times with 128 Clients and a queue of eight records. ALOHA is 1.13 to 2.24
  times as old. With drifting links both comparisons are inconclusive, and in a check with
  40 other seeds both methods were younger.
- **It does not win** at a limit of 1 %. The fixed calendar is younger in all six scenarios,
  at 0.67 to 0.89 times the age, mostly because it can use slots between sync Beacons. ALOHA
  is younger in four of the six, at 0.86 to 0.99 times. With 128 Clients all on the calendar
  delivers 78.9 % of the records, ALOHA 61.8 % and Adaptive Mode 43.6 %. The calendar needs
  known links and a fixed set of Clients. The Clients of ALOHA transmit 2.0 to 3.5 times as
  long. Neither confirms anything. Of the six hypotheses three were supported and three were
  refuted (two on fixed TDMA, one on ALOHA).
- **The parts.** Without Beacon pacing, age at 1 % is 3.14 to 6.97 times as high.
  Without the hint, age is 7.9 to 31.4 % higher in the 64- and 128-Client
  periodic scenarios with the newest-record queue, and 3.09 to 5.56 times as
  high with an eight-record queue. With the learned rate alone, Adaptive Mode is older
  than Rotation Mode in 9 of 26 scenarios and younger in 14. The SF rule costs age against
  a fixed SF chosen from the known link in 23 of 26 scenarios, mostly less than 2 %, and helps with drifting links. With thresholds 4 dB too low, disabling
  correction makes data 9.3 % older. With exact thresholds, enabling it
  costs up to 10.3 % in age. The pooled without/with ratio is 1.05 in the
  two threshold-error scenarios and 0.99 across all 26.

[All results](docs/research/README.md#8-results)

<a name="mode-comparison"></a>

## Two modes

Packets, security and SF rule are the same. Only the choice of the Clients
differs.

![Example of slot tables in Rotation and Adaptive Mode with eight Clients](docs/research/figures/adaptive-slots.svg)

| | Adaptive Mode (default) | Rotation Mode |
|---|---|---|
| Next Clients | Overdue, then probes of silent Clients, then those with a sample by expected gain, then the longest wait | The next ones in the list |
| Uses the announced sample time | Yes | No |
| A Client does not fit in the frame | Try the next one | Close the frame |
| A Client stays silent | Rarer probes | One slot in each pass |
| Use it for | Normal operation | Baseline of a comparison |
| Build | `heltec_wifi_lora_32_V3_secure` | `heltec_rotation` |

## Algorithms

[Symbols and derivation](docs/research/README.md#5-adaptive-schedule) ·
[LaTeX source](docs/research/figures/adaptive-algorithm.tex)

<img src="docs/research/figures/adaptive-algorithm-gateway.png" alt="Algorithm 1. Space the Beacons, rank the Clients, fill the frame, send the Beacon and learn from each slot." width="560">

<img src="docs/research/figures/adaptive-algorithm-client.png" alt="Algorithm 2. Check the Beacon, read the acknowledgment, wait for the slot, encrypt the record at the head of the queue and send it." width="560">

<img src="docs/research/figures/adaptive-algorithm-adr.png" alt="Algorithm 3. Smooth the SNR, correct the thresholds from unanswered polls and choose the lowest SF that the corrected SNR allows." width="560">

## How to start

You need two Heltec WiFi LoRa 32 V3 boards with antennas, and a radio profile
that is permitted at your site. Never transmit without an antenna or a 50-ohm
load. Build the firmware:

```sh
pio run -e heltec_wifi_lora_32_V3_secure
```

The same image runs on both boards. A credential record makes one board the
Gateway and the other a Client. The [setup guide](docs/en/BENCH_RUNBOOK.md)
covers credentials, flashing and the first delivery. All boards of a network need
the same wire version.

No board is needed to repeat the results. This command prints the tables of the
report from the recorded runs:

```sh
python -m tools.v8_tables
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
