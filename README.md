# Adaptive-LoRa

*Adaptive TDMA Scheduling for Point-to-Multipoint LoRa Networks with a Single-Radio Gateway*

[简体中文](README.zh-CN.md) · [Research report](docs/research/README.md) · [Setup and field test](docs/en/BENCH_RUNBOOK.md) · [Continue on another computer](docs/agents/README.md#continue-on-another-computer)

Adaptive-LoRa is research firmware for a LoRa network in which one Gateway collects readings from up to 128 sensor boards, called Clients. The Gateway is the same ESP32-S3 board as a Client and has a single half-duplex radio, so it either sends or receives, on one channel and at one spreading factor (SF) at a time. The alternative is a multichannel concentrator, which receives several channels and SFs at once. This project examines how far an ordinary radio can go when a schedule keeps the packets apart, and whether the readings stay recent when packets are lost, links are weak and equipment restarts.

> **Status: research prototype.** The results below come from calculations, models and host tests, in which the firmware runs on a PC with a simulated radio.
> One Gateway and one Client have run the firmware on air at close range. They delivered readings for 6 h and recovered from resets of either board ([board runs](docs/en/BUILD_MEMORY.md#iteration-104-board-runs)).
> Range, energy, radio timing at the antenna, networks of several Clients and the comparison with static TDMA on air are NOT MEASURED.

The design builds on Max-Weight scheduling for Age of Information
([Kadota et al., 2018](https://doi.org/10.1109/TNET.2018.2873606)), on its extension to random arrivals
([Kadota and Modiano, 2021](https://doi.org/10.1109/TMC.2019.2959774)) and on
hardware-aware LoRa scheduling
([LoRaHART](https://doi.org/10.4230/LIPIcs.ECRTS.2025.10)).

## How it works

If two Clients send at once, both packets can be lost. The Gateway therefore gives each Client its own short time to send, a *slot*. This is time division multiple access (TDMA). Time is divided into frames of 7.5 s, and there are two kinds of packet.

![One Gateway with one radio, up to 128 Clients, and two packet types](docs/research/figures/adaptive-architecture.svg)

The Gateway sends a signed *Beacon* at SF9, which lists the Clients that may send next, their slots and their SF. A higher SF can be received at a lower signal level but occupies the channel for longer. The same Beacon can acknowledge the DATA received since the previous one. A listed Client answers in its slot with one encrypted DATA packet, which carries a reading and announces when the next one will be ready.

One Beacon covers a *span* of 2 to 32 frames, that is 15 to 240 s. Many regions allow a radio to send only a small share of the time, for example 1 %, and the Beacon is the most expensive packet that the Gateway sends. A long span saves this airtime, but it delays the acknowledgments and the reaction to a change. Before each Beacon the Gateway therefore looks for a span of at most eight frames that it can afford and that serves every reading known to be due. If there is none, it weighs the number of slots against the time until the next Beacon.

![Spans and frames of wire v11 without a limit and at 1 %, each on its own time scale](docs/research/figures/adaptive-frame.svg)

The end of each frame is open to Clients without a slot, such as one that has just started or reports at random times. In Adaptive Mode, the default, a Client may also use a *rescue slot* at SF10 once the span is over and it has heard no Beacon for 8 min. It may do so until 40 min after the last Beacon, or up to 4 h if the Client could measure its clock. The slot comes in every third frame, or in each frame if many Clients are silent, and the last Beacon that the Client heard tells it which. The current packet format, wire v11, introduced this announcement. When many Clients report every minute and a table of individual slots would not serve them, the Beacon can name them in a compact list, and all boards compute the same slots from it. A compact list competes with the table when known demand is unmet. When few Clients announce, the Gateway can take a valid list with turns without comparing it with the ordinary table.

By default a Client stores up to eight readings in flash and keeps each one until it is acknowledged. New readings go first, but outside the rescue slot stored ones get regular turns so that they are not left behind. An application that needs only the latest value can use a one-place queue ([`LATEST_VALUE`](docs/en/SCHEDULED_LINK.md#bounded-queue-and-duplicate-filter)), which spends no slots on older readings.

The [protocol page](docs/en/SCHEDULED_LINK.md) defines the packets, the slot times and the exact conditions for [rescue](docs/en/SCHEDULED_LINK.md#rescue-slot) and repeated attempts. The [report](docs/research/README.md#5-adaptive-schedule) derives the rules and gives them as four algorithms.

## What is new

Each part of this design is known by itself. Earlier work computes a schedule period for each round from reported demand
([Low-Power Wireless Bus, 2012](https://doi.org/10.1145/2426656.2426658)), runs TDMA with one LoRa radio
([Ngo et al., 2026](https://doi.org/10.3390/s26144381)), gives a node all its slots in one reply
([Haxhibeqiri et al., 2019](https://doi.org/10.1109/JIOT.2018.2878942)), repeats a grant
([Jiang et al., 2007](https://doi.org/10.1109/WICOM.2007.710)) or acknowledges a group of packets at once
([LoRaHART, 2025](https://doi.org/10.4230/LIPIcs.ECRTS.2025.10)).
In the works that we checked, none combines all of the following: a LoRa Gateway with one half-duplex transceiver sends one Beacon that grants slots for several frames, sets the number of these frames before each Beacon from its own airtime limit and the needs that it knows, among them the next samples that the Clients announced, and acknowledges in the same packet DATA received since the last Beacon. This was a targeted search, not a systematic review, and some close works could be read only as an abstract.
In disturbed networks that the rule had not seen, this combination loses to static TDMA tuned for each network ([results](#main-result)).
[Comparison with the closest works](docs/research/README.md#what-is-new)

The report also derives what a transmit-time limit costs in slots, in waiting time and in age. With 128 Clients, a payload ceiling of 32 B and a limit of 1 %, a Client is assigned a slot or heard in any slot within 67 sent Beacons, and within 31 while no waiting Client is held back by its own limit after a rescue packet. This holds for a fixed list of Clients, one Gateway session, completed spans, at least two frames between Beacons, Clients that need at most 33 frames between their own packets, and a full search. It does not guarantee delivery (`ANALYTICAL`, [all conditions](docs/research/README.md#bound-on-the-wait)).

Firmware and model compile the same code for packet sizes, slot tables, SF and airtime, so the log of a real Gateway can be replayed on a PC to check the slots that the board chose.

<a name="main-result"></a>

## Results

The main comparison is with *static TDMA*. There every Client owns fixed slots, which are chosen before operation, tuned for each network and never changed. Other pages, the logs and the code call this baseline the *calendar*.

In short, from the simulations below (`MODEL`):

- **Many disturbances at once:** static TDMA wins. The data of wire v11 are 1.81 times as old. This also holds where the Gateway may send for 1 % of the time or more.
- **Stable networks:** the two are close. Wire v11 has the younger data in larger networks with enough airtime, and static TDMA in small ones.
- **Against wire v10**, the previous format: with many disturbances, the data of wire v11 are about half as old.

The *age* of the data is the time since the newest received reading was taken, divided by the reporting period of its Client. An *age ratio* is the mean age with wire v11 divided by the mean age with the other design, so a value above 1 means that wire v11 has the older data. The tables give the geometric mean of these ratios over networks and seeds, in which each network has the same weight.

### Networks with many disturbances

This is the unseen study, plan 9. Its networks, seeds and verdict rule were fixed before the run, and the rule of wire v11 had not seen these networks.

| Reference | Limit of the Gateway | Age ratio, 95 % interval | Data of wire v11 |
|---|---|---:|---|
| **Eight stored readings (default)** | | | |
| Static TDMA | All 20 networks | **1.813 [1.742, 1.886]** | older |
| Static TDMA | Below 1 % | 1.930 [1.732, 2.150] | older |
| Static TDMA | 1 % or more | 1.703 [1.545, 1.876] | older |
| Wire v10 | All 20 networks | 0.519 [0.486, 0.554] | younger |
| **Only the newest reading** | | | |
| Static TDMA | All 20 networks | 1.451 [1.360, 1.549] | older |
| Static TDMA | Below 1 % | 1.585 [1.449, 1.733] | older |
| Static TDMA | 1 % or more | 1.329 [1.247, 1.416] | older |
| Wire v10 | All 20 networks | 0.574 [0.541, 0.608] | younger |

The "limit" is the share of time in which the Gateway may send. Each Client has the same limit. The 20 modeled networks have 40 to 128 Clients. Links drift, receivers need a stronger signal, interference comes in bursts and extra Beacons are lost, all at the same time. Each network ran with 24 random seeds for each design. The first row is the headline. Its interval says how well the ratio of these 20 networks is known, and over the choice of networks it is [1.412, 2.327]. The other rows have simultaneous intervals. Averaged over the 20 networks, the ages themselves are 24.9 reporting periods with wire v11 and 16.5 with static TDMA. Their ratio is only 1.51, because it gives more weight to the networks in which static TDMA has old data. Wire v10 has the queue rule and the planner repairs of v11 here, so its rows compare the packet formats.

With the default queue wire v11 has younger data than static TDMA in none of the 20 networks, older data in 18, and two are undecided. With equal weight for each network and seed, it delivers 45.3 % of the readings against 58.7 %, and the mean age of the delivered readings on arrival is 481 s against 64 s. Static TDMA is not only ahead with the worst Clients: in the half with the youngest data, the data of wire v11 are 1.924 [1.816, 2.038] times as old. With only the newest reading, wire v11 is younger in two networks, older in 14 and undecided in four.

Static TDMA has advantages that the schedule does not have. It knows the initial links and the reporting periods beforehand, while the schedule has one setting for all networks and learns both. It acknowledges nothing, repeats packets blindly, and may drop a reading once it has been sent. With its default queue in flash the schedule keeps an accepted reading until it is acknowledged. On these networks the tuning is not the main reason for the lead: in later development runs one common setting, selected on the same 20 networks, did nearly as well, with data 1.028 [1.009, 1.048] times as old as with the tuned settings ([runs](logs/test/iteration-095-weak-client-cause.md#one-calendar-setting-for-all-networks)).

The loss grows with the share of Clients on weak links: from 1.11 to 2.06 in one network and from 0.96 to 1.15 in another, as this share goes from none to all and static TDMA is tuned again at each step. A Client that misses the Beacon cannot use a slot of the table, while a Client with static TDMA keeps its slots for up to 2 h after one synchronization. The study did not isolate the cause. Later development runs identify contributions from the SF9 Beacon and rescue-slot collisions. The runs counted open-slot collisions, whose contribution is unknown ([runs](logs/test/iteration-095-weak-client-cause.md)). [All 28 cells, seven metrics and the limits](logs/test/iteration-095-plan-9.md)

### What the unseen study does not answer

The rows below come from development runs, on networks for which the rule was also tuned (`MODEL`).

| Reference | Networks | Queue | Age ratio, 95 % interval | Data of wire v11 |
|---|---|---|---:|---|
| Wire v10 as it was, with its own queue rule | 40 disturbed cases | Eight readings | 0.397 [0.359, 0.444] | younger |
| Wire v10 | 21 stable cases | Only the newest | 1.000 [1.000, 1.001] | within 1 % in each case |

The first row contains the gain of the new queue rule as well as that of the packet format. The share of generated readings that arrive is 1.053 [1.031, 1.078] times as high there. The gain is uneven: at limits of 1 % or more, the half of the Clients with the youngest data has data 1.126 [1.010, 1.301] times as old as that half with the original v10. This interval is a bootstrap over nine network profiles. A Student t interval over the same profiles is [0.959, 1.323], so the increase is not established. Each design is ranked separately, so the halves can be different Clients. [Conditions](docs/research/README.md#iteration-096-model-results)

In 21 stable networks, with none of these disturbances, the data of wire v11 are 0.976 [0.974, 0.978] times as old as those of static TDMA. The value of v10 rounds to the same. Which design is better depends on the network:

- **Wire v11 is better** in larger networks with enough airtime. With each Client reporting every 60 s with probability 0.2 and else every 900 s, its data are 3 to 9 % younger in the mean at the tested limits of 1 % or more with 64 Clients, and of 0.7 % or more with 128. Static TDMA tuned once more leaves 2 to 8 %, and a second simulator shows no difference at 0.7 % ([test](logs/test/iteration-102-calendar-retuned.md)). With links that drift and no other disturbance the ratio is 0.844 [0.821, 0.867].
- **Static TDMA is better** with 16 Clients, and with 128 Clients at 0.5 % or when all of them report every minute. It is also better with random sampling times, 1.015 [1.013, 1.017], and slightly with weak links, 1.012 [1.003, 1.020], each over eight networks.
- **No difference** can be shown with lost Beacons and blockage, 0.998 [0.996, 1.001].

Even where the mean favors the schedule, very old readings can be rarer with static TDMA: in 91 of the 123 cases it had less time with data older than two reporting periods. [All cases](docs/research/README.md#wire-v11-in-the-networks-of-plan-7)

In follow-up simulations on 12 development seeds, pure ALOHA, tuned separately for each of the 20 disturbed networks, kept younger data on average and delivered fewer readings. The data of v11 are 1.972 [1.901, 2.046] times as old, and v11 delivers 45.7 % of the readings against 34.4 %. The model assumes that an ALOHA packet survives a collision if it is 6 dB stronger, and a packet of the schedule in a shared slot does not. How much this contributes was not isolated.

The turns for stored readings have a price. Compared with wire v11 before this rule, and with the same queue of eight, the data are 1.237 times as old in the mean with four Clients at a limit of 1 % and 20 % of the Beacons lost, and 1.448 times in the worst case. In the 21 stable cases the mean is 1.064 and the worst 1.252 (`MODEL`, development seeds). Before this version was run, limits of 1.03 and 1.01 had been set for these means, and it missed both. Without the turns a full queue left its old readings waiting, which kept the newest ones young.

After an outage a full queue used to stay full if the reporting period was so short that the airtime of the Client left no room for an extra packet between two regular ones. Unless the table is crowded, the planner now places the slots of such a Client as close together as its airtime allows. The repair was tested with one Client at a limit of 1 %, reporting every 30 s at SF7 or every 60 s at SF9. In the hour that began 30 or 60 min after an outage of 10 min, its queue fell to one reading or none in every 10 min in 80 of 80 runs, against 25 of 80 before (`HOST_SM`). The unseen study includes this repair. In the 40 disturbed development cases it shows no change of the mean age, 0.994 [0.985, 1.001] (`MODEL`).

[All results and methods](docs/research/README.md#9-results) · [Claims with their evidence](docs/research/CLAIMS.md)

### Earlier formats

In wire v9 one Beacon first covered many frames. Wire v10 added the list, the rescue slot and a milder reaction to losses. With [one disturbance at a time](docs/research/README.md#plan-7-results-on-the-development-grid) it had younger data than static TDMA in 73 of 123 cases and older data in 40, with 10 open. Under [joint disturbances](docs/research/README.md#joint-disturbances-plan-8) it lost, with an age ratio of 1.664 [1.469, 1.884], and that loss led to wire v11 (all `MODEL`).

<a name="limits"></a>

## Known limits

On air there is evidence from one pair of boards on one desk only. There the processor met its time budgets for signature, encryption and the slot table. This says nothing about range, collisions between Clients or the age of the data in a full network. Next come the [outdoor test and the schedule test with two boards](docs/en/BENCH_RUNBOOK.md#the-first-tests-in-order), a trial with more Clients and an [industrial trial](docs/research/README.md#11-from-the-model-to-an-industrial-trial).

Some Clients pay for others. In a modeled network of 96 Clients with mixed SF, a limit of 1 % and 10 % of Beacons and DATA lost, half report every 60 s and half every 300 s. With the repair above, the data of the slower half are 1.156 [1.088, 1.227] times as old as without it, and 1.101 [1.059, 1.144] times on fresh seeds (`MODEL`). In a network built to show a large effect, with 70 % at 60 s and the others at 600 s, it was 1.252 [1.086, 1.443]. This is an [accepted limit](docs/en/ERROR_LOG.md#err-293---neighbours-pay-for-the-drain-in-mixed-networks). In a crowded network a queue can also stay full.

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

The results can be repeated without a board. The last command below computes the tables of the
unseen study again from its archived rows, with the headline 1.8126 [1.7420, 1.8859] at the top. It takes a few seconds and needs Python 3.10 or newer and no packages. The clone downloads about 130 MB. If `python` is not found, write `python3` on macOS and Linux and `py` on Windows.

```sh
git clone https://github.com/gedxxe/Adaptive-LoRa.git
cd Adaptive-LoRa
python -m tools.plan9_record --check
```

[REPRODUCE.md](REPRODUCE.md) gives the commands for the other results of the paper. Those for all studies of this project are on the [reproduction page](docs/research/EXPERIMENTS.md).

<a name="mode-comparison"></a>

### Two modes

The firmware has two modes with the same packet format and security. Adaptive Mode is the one described above and the default build. Rotation Mode (`heltec_rotation`) gives each Client one slot in the order of the registry and ignores the announced reading times, the list and the rescue slot. It serves as the baseline for tests on boards. [Rules of both modes](docs/en/SCHEDULED_LINK.md#slot-selection)

![Example of slot tables in Rotation and Adaptive Mode with eight Clients, and of a list with twelve](docs/research/figures/adaptive-slots.svg)

## Where to read on

| Page | Content |
|---|---|
| [Research report](docs/research/README.md) | Design, proofs, experiments, results and threats to validity |
| [Protocol](docs/en/SCHEDULED_LINK.md) | Packets, slot times, slot selection, delivery |
| [Configuration](docs/en/CONFIGURATION.md) and [radio profiles](docs/en/RF_PROFILES.md) | Settings, build options, regional limits |
| [Operation](docs/en/OPERATIONS.md) | Status lines, faults, [replacing a board](docs/en/OPERATIONS.md#replace-a-defective-client-board), connecting an application |
| [Current state](docs/agents/STATE.md) | What works, what is open and what comes next |
| [Continue on another computer](docs/agents/README.md#continue-on-another-computer) | How to take over the work with an existing or a new clone |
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
