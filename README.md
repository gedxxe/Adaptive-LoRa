# Adaptive-LoRa

*Adaptive TDMA Scheduling for Point-to-Multipoint LoRa Networks with a Single-Radio Gateway*

[简体中文](README.zh-CN.md) · [Research report](docs/research/README.md) · [Setup and field test](docs/en/BENCH_RUNBOOK.md)

Adaptive-LoRa is research firmware for a LoRa network in which one Gateway collects readings from up to 128 sensor boards, called Clients. The Gateway is the same ESP32-S3 board as a Client and has a single half-duplex radio, so it either sends or receives, on one channel and at one spreading factor (SF) at a time. The alternative is a multichannel concentrator, which receives several channels and SFs at once. This project examines how far an ordinary radio can go when a schedule keeps the packets apart, and whether the readings stay recent when packets are lost, links are weak and equipment restarts.

> **Status: research prototype.** All results come from calculations, models and host tests, in which the firmware runs on a PC with a simulated radio.
> No board has run the present firmware. Range, radio timing, energy and delivery on air are NOT MEASURED.

The design builds on Max-Weight scheduling for Age of Information
([Kadota et al., 2018](https://doi.org/10.1109/TNET.2018.2873606)), on its extension to random arrivals
([Kadota and Modiano, 2021](https://doi.org/10.1109/TMC.2019.2959774)) and on
hardware-aware LoRa scheduling
([LoRaHART](https://doi.org/10.4230/LIPIcs.ECRTS.2025.10)).

## How it works

If two Clients send at once, both packets can be lost. The Gateway therefore gives each Client its own short time to send, a *slot*. This is time division multiple access (TDMA). Time is divided into frames of 7.5 s, and there are two kinds of packet.

![One Gateway with one radio, up to 128 Clients, and two packet types](docs/research/figures/adaptive-architecture.svg)

The Gateway sends a signed *Beacon* at SF9, which lists the Clients that may send next, their slots and their SF. A higher SF can be received at a lower signal level but occupies the channel for longer. The same Beacon carries acknowledgments for the DATA received since the previous one. A listed Client answers in its slot with one encrypted DATA packet, which carries a reading and announces when the next one will be ready.

One Beacon covers a *span* of 2 to 32 frames, that is 15 to 240 s. Many regions allow a radio to send only a small share of the time, for example 1 %, and the Beacon is the most expensive packet that the Gateway sends. A long span saves this airtime, but it delays the acknowledgments and the reaction to a change. Before each Beacon the Gateway therefore looks for a short span that it can afford and that serves every reading known to be due. If there is none, it weighs the number of slots against the time until the next Beacon.

![Spans and frames of wire v11 to scale](docs/research/figures/adaptive-frame.svg)

The end of each frame is open to Clients without a slot, such as one that has just started or reports at random times. In Adaptive Mode, the default, a Client may also use a *rescue slot* at SF10 once the span is over and it has heard no Beacon for 8 min. It may do so until 40 min after the last Beacon, or up to 4 h if the Client could measure its clock. The slot comes in every third frame, or in each frame if many Clients are silent, and the last Beacon that the Client heard tells it which. The current packet format, wire v11, introduced this announcement. When many Clients report every minute and a table of individual slots would not fit, the Beacon names Clients by one bit each, and all boards compute the same slots from that list.

By default a Client stores up to eight readings in flash and keeps each one until it is acknowledged. New readings go first, but stored ones get regular turns so that they are not left behind. An application that needs only the latest value can use a one-place queue ([`LATEST_VALUE`](docs/en/SCHEDULED_LINK.md#bounded-queue-and-duplicate-filter)), which spends no slots on older readings.

The [protocol page](docs/en/SCHEDULED_LINK.md) defines the packets, the slot times and the exact conditions for [rescue](docs/en/SCHEDULED_LINK.md#rescue-slot) and repeated attempts. The [report](docs/research/README.md#5-adaptive-schedule) derives the rules and gives them as four algorithms.

## What is new

Each part of this design is known by itself. Earlier work computes a schedule period for each round from reported demand
([Low-Power Wireless Bus, 2012](https://doi.org/10.1145/2426656.2426658)), runs TDMA with one LoRa radio
([Ngo et al., 2026](https://doi.org/10.3390/s26144381)), gives a node all its slots in one reply
([Haxhibeqiri et al., 2019](https://doi.org/10.1109/JIOT.2018.2878942)), repeats a grant
([Jiang et al., 2007](https://doi.org/10.1109/WICOM.2007.710)) or acknowledges a group of packets at once
([LoRaHART, 2025](https://doi.org/10.4230/LIPIcs.ECRTS.2025.10)).
The contribution is their combination on one ordinary radio: the Gateway computes the span of each Beacon from the airtime it has left and from the readings that the Clients have announced.
In a targeted search, not a systematic review, we found no LoRa network that does this.
[Comparison with the closest works](docs/research/README.md#what-is-new)

The report also derives what a transmit-time limit costs in slots, in waiting time and in age. With 128 Clients, a payload ceiling of 32 B and a limit of 1 %, a Client is assigned a slot or heard in an open one within 31 sent Beacons. This assumes one Gateway session, completed spans and a full search, and does not guarantee delivery (`ANALYTICAL`, [all conditions](docs/research/README.md#bound-on-the-wait)).

Firmware and model compile the same code for packet sizes, slot tables, SF and airtime, so the log of a real Gateway can be replayed on a PC to check the slots that the board chose.

<a name="main-result"></a>

## Results

The main measure is the *age* of the data: the time since the newest received reading was taken, divided by the reporting period of its Client. The table gives the mean age with wire v11 divided by the mean age with the other design, so a value below 1 means that wire v11 has the more recent data.

One reference is wire v10, the previous format. The other is a *fixed calendar*, in which every Client owns permanent slots, nothing is acknowledged and packets are repeated blindly. The calendar is tuned for each network and knows the links and reporting periods beforehand, while the schedule has one setting for all networks and has to learn both.

The disturbed networks are 40 modeled cases with 32 to 128 Clients in which links drift, receivers need a stronger signal, interference comes in bursts and extra Beacons are lost, all at the same time. In a stable network none of this happens. "Limit" is the share of time in which the Gateway may send.

| Reference | Networks | Age ratio, 95 % interval | Wire v11 is |
|---|---|---:|---|
| **Eight stored readings (default)** | | | |
| Wire v10 | Disturbed | 0.397 [0.359, 0.444] | better |
| Wire v10 with the queue rule of v11 | Disturbed | 0.640 [0.590, 0.701] | better |
| Calendar | Disturbed, limit of 1 % or more | 1.048 [0.984, 1.121] | no difference shown |
| Calendar | Disturbed, limit below 1 % | 1.768 [1.498, 2.111] | worse |
| Calendar | All disturbed | 1.397 [1.210, 1.632] | worse |
| **Only the newest reading** | | | |
| Wire v10 | Disturbed | 0.665 [0.609, 0.730] | better |
| Wire v10 | Stable | 1.000 [1.000, 1.001] | within 1 % in all 21 cases |
| Calendar | Disturbed, limit of 1 % or more | 0.937 [0.868, 1.009] | no difference shown |
| Calendar | Disturbed, limit below 1 % | 1.322 [1.199, 1.461] | worse |
| Calendar | All disturbed | 1.132 [1.028, 1.249] | worse |

All rows are simulations (`MODEL`). The 40 cases are 20 network profiles, each with two assumptions on how packet length affects loss, and a ratio is the geometric mean of paired runs without restarts of the boards. The rows with eight readings use 24 random seeds that were kept for this judgement. The others use four development seeds and are weaker evidence, and their split by limit is exploratory. [Conditions](docs/research/README.md#wire-v11-development-results) In all rows the rule was developed on the same 40 cases, so the table does not show how it performs in networks it has never seen.

<!-- plan-9-result: replace the next paragraph with the result when the run is complete -->
> **The unseen study (plan 9) is running.** It compares the frozen wire v11 with the calendar and with wire v10 in new networks, and the scenarios and the rule for the verdict were fixed before the run.

Against wire v10 the data in disturbed networks are 0.397 times as old with the default queue, and the share of generated readings that arrive is 1.053 [1.031, 1.078] times as high. Both gains shrink when v10 gets the same queue rule: the age ratio is then 0.640, and for the share no difference is shown, 1.010 [0.996, 1.026]. The gain is also uneven. At limits of 1 % or more, the half of the Clients with the youngest data has data 1.126 [1.010, 1.301] times as old as that half with wire v10. Each design is ranked separately, so the halves can be different Clients.

Against the calendar the transmit-time limit decides. In the modeled cases below 1 % the Gateway can send a Beacon only every few minutes, and a Client that misses it loses the table slots in it. The calendar needs no such message and keeps the more recent data there. No variant of the wire v11 planner that we tried removed the gap. At 1 % and above no difference is shown, because the intervals include 1. The queues also differ in what they promise: the calendar may drop a reading once it has been sent, whereas the schedule keeps it until it is acknowledged.

In stable networks only wire v10 was compared with the calendar, and wire v11 stays within 1 % of v10 there when only the newest reading is kept. With a fifth of the Clients reporting every 60 s and the others every 900 s, the data of v10 were 3 to 9 % younger in the mean than those of the calendar. This holds at the tested limits of 1 % or more with 64 Clients, and of 0.7 % or more with 128. The calendar was better with 16 Clients, and with 128 Clients at 0.5 % or when all of them reported every minute. It also won with random sampling times, and at tight limits with weak links or with lost Beacons and blockage ([all cases](docs/research/README.md#where-the-result-ends)). Even where the mean favors the schedule, very old readings can be rarer with the calendar: over all 123 cases of that study it had less time with data older than two reporting periods in 93.

The turns for stored readings have a price. Compared with wire v11 before this rule, and with the same queue of eight, the data are 1.237 times as old in the mean with four Clients at a limit of 1 % and 20 % of the Beacons lost, and 1.448 times in the worst case. In the 21 stable cases the mean is 1.064 and the worst 1.252 (`MODEL`, development seeds). Before this version was run, limits of 1.03 and 1.01 had been set for these means, and it missed both. Without the turns a full queue left its old readings waiting, which kept the newest ones young.

After an outage a full queue used to stay full if the reporting period was so short that the airtime of the Client left no room for an extra packet between two regular ones. Unless the table is crowded, the planner now places the slots of such a Client as close together as its airtime allows. The repair was tested with one Client at a limit of 1 %, reporting every 30 s at SF7 or every 60 s at SF9. In the hour that began 30 or 60 min after an outage of 10 min, its queue fell to one reading or none in every 10 min in 80 of 80 runs, against 25 of 80 before (`HOST_SM`). The table predates this repair, which shows no change of the mean age in the disturbed networks, 0.994 [0.985, 1.001] (`MODEL`).

[All results and methods](docs/research/README.md#9-results) · [Claims with their evidence](docs/research/CLAIMS.md)

### Earlier formats

In wire v9 one Beacon first covered many frames. Wire v10 added the list, the rescue slot and a milder reaction to losses. With [one disturbance at a time](docs/research/README.md#plan-7-results-on-the-development-grid) it had younger data than the calendar in 73 of 123 cases and older data in 40, with 10 open. Under [joint disturbances](docs/research/README.md#joint-disturbances-plan-8) it lost, with an age ratio of 1.664 [1.469, 1.884], and that loss led to wire v11 (all `MODEL`).

<a name="limits"></a>

## Known limits

Nothing is proven on air. The time budgets for signature, encryption and radio changes are design values that a board has to confirm. Next come the [test with two boards](docs/en/BENCH_RUNBOOK.md), a trial with more Clients and an [industrial trial](docs/research/README.md#11-from-the-model-to-an-industrial-trial).

Some Clients pay for others. In a modeled network of 96 Clients with mixed SF, a limit of 1 % and 10 % of Beacons and DATA lost, half report every 60 s and half every 300 s. With the repair above, the data of the slower half are 1.156 [1.088, 1.227] times as old as without it, and 1.101 [1.059, 1.144] times on fresh seeds (`MODEL`). This fault is [open](docs/en/ERROR_LOG.md#err-293---neighbours-pay-for-the-drain-in-mixed-networks). In a crowded network a queue can also stay full.

Recovery can be slow. At a very tight limit of 0.35 %, single Clients can remain silent for hours after a fault or a Gateway restart (`HOST_SM`). A restarted Gateway listens for Clients that still use the old rescue slots, but with one such Client it heard nothing in 44.8 % of the restarts if the slot comes in every frame, and in 76.0 % if it comes in every third (`HOST_SM`). Its Beacons and their packets can then collide for a time. [Operating limits](docs/en/OPERATIONS.md#limits-that-remain)

One Gateway serves one channel. If it fails, the network stops and the Clients hold what fits in their queues until it returns. A full queue refuses new readings. The built-in sampler holds the newest of them in RAM, where a reset loses it.

An acknowledgment is not storage. It means that the Gateway has dealt with the reading: its application accepted it, already knew it, or refused it for good. The Client then deletes its copy. A temporary refusal is not acknowledged, and the reading is sent again. Durable storage is the task of the application. [Delivery semantics](docs/en/SCHEDULED_LINK.md#delivery-semantics)

After a reset a Client sends its first packet without proof that the Gateway it hears is live ([threat model](docs/en/THREAT_MODEL.md)). The firmware refuses invalid radio profiles, but this does not prove that a site complies with its regulations.

The study uses payloads of 32 B, which hold a reading of 26 B, and the energy that Clients spend on listening was not counted.

## How to start

You need two Heltec WiFi LoRa 32 V3.4 boards of the 902–928 MHz variant, two antennas
and two USB-C data cables. In outline, with every step in the [setup guide](docs/en/BENCH_RUNBOOK.md):

1. Attach the antennas before powering the boards, and confirm the permitted RF setup for your site.
2. Install PlatformIO and the host tools, then build and upload
   `heltec_wifi_lora_32_V3_secure` to both boards.
3. Provision one board as the Gateway and one as a Client from the same credential generation, reset both, and check that the first DATA packets arrive and are acknowledged.

The results can be repeated without a board. The last command below prints the tables of the
wire v10 study from the recorded runs. It needs Python 3.10 or newer and no packages.

```sh
git clone https://github.com/gedxxe/Adaptive-LoRa.git
cd Adaptive-LoRa
python -m tools.v10_tables
```

The commands for the other results, including those of wire v11, are on the [reproduction page](docs/research/EXPERIMENTS.md).

<a name="mode-comparison"></a>

### Two modes

The firmware has two modes with the same packet format and security. Adaptive Mode is the one described above and the default build. Rotation Mode (`heltec_rotation`) gives each Client one slot in the order of the registry and ignores the announced reading times, the list and the rescue slot. It serves as the baseline for tests on boards. [Rules of both modes](docs/en/SCHEDULED_LINK.md#slot-selection)

![Example of slot tables in Rotation and Adaptive Mode with eight Clients](docs/research/figures/adaptive-slots.svg)

## Where to read on

| Page | Content |
|---|---|
| [Research report](docs/research/README.md) | Design, proofs, experiments, results and threats to validity |
| [Protocol](docs/en/SCHEDULED_LINK.md) | Packets, slot times, slot selection, delivery |
| [Configuration](docs/en/CONFIGURATION.md) and [radio profiles](docs/en/RF_PROFILES.md) | Settings, build options, regional limits |
| [Operation](docs/en/OPERATIONS.md) | Status lines, faults, [replacing a board](docs/en/OPERATIONS.md#replace-a-defective-client-board), connecting an application |
| [Test status](docs/en/ASSURANCE.md) | What has been tested, and what has not |
| [AGENTS.md](AGENTS.md) | Rules for contributors and AI agents |

The firmware and its tests are in `src`, `include` and `test`. The models, experiments and bench tools are in `tools`, and the recorded runs in `logs`. The report on the older wire v7 is at commit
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
