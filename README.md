# Adaptive-LoRa

*Adaptive TDMA Scheduling for Point-to-Multipoint LoRa Networks with a Single-Radio Gateway*

[简体中文](README.zh-CN.md) · [Research report](docs/research/README.md) · [Setup and field test](docs/en/BENCH_RUNBOOK.md) · [Continue on another computer](docs/agents/README.md#continue-on-another-computer)

Adaptive-LoRa is research firmware for a LoRa network in which one Gateway collects readings from a registry of up to 128 Clients. Both roles run on the same ESP32-S3 board. The Gateway's single half-duplex radio sends or receives on one channel at one spreading factor (SF) at a time, so the Gateway schedules when each Client can transmit.

One Gateway and one Client delivered readings at close range in a 6 h run and recovered from resets in separate runs (`BENCH`). That establishes delivery and recovery for one pair under the tested conditions. Range, energy, radio timing at the antenna, networks with several Clients and comparison with static TDMA on air are NOT MEASURED. [Board runs](docs/en/BUILD_MEMORY.md#iteration-104-board-runs)

**Tuned static TDMA keeps readings fresher under joint disturbances.** In the confirming model study, data with the current packet format (wire v11) were 1.813 times as old as with tuned static TDMA. The older wire v10 format also ran in the same study, and wire v11 kept readings younger than v10. [Results](#main-result)

## How it works

When two Clients transmit at once, both packets can be lost. The Gateway assigns short windows called slots so that Clients can take turns on the channel. This is time division multiple access (TDMA). Slots sit inside frames of 7.5 s, and the Gateway can schedule several frames at once.

![One Gateway with one radio, up to 128 Clients, and two packet types](docs/research/figures/adaptive-architecture.svg)

The Gateway broadcasts a signed *Beacon* at SF9. It grants slots, tells each listed Client which SF to use, and acknowledges DATA received since the previous Beacon. A higher SF lets a receiver pick up a weaker signal and takes more airtime. A Client uses its slot to send one encrypted DATA packet with a reading and the time its next reading is due.

A *span* is the 2 to 32 frames, or 15 to 240 s, covered by one Beacon. Sending Beacons less often saves Gateway airtime, at the cost of waiting longer for acknowledgments and schedule changes. Before transmitting, the Gateway looks for the shortest affordable span of at most eight frames that serves every reading known to be due. When none fits, it weighs the number of available slots against the time until the next Beacon. If a table of individual slots cannot meet demand, the Beacon can instead carry a compact list from which the boards compute the slots.

![Spans and frames of wire v11 without an airtime limit and at 1 %, each on its own time scale](docs/research/figures/adaptive-frame.svg)

Open slots at the end of a frame serve Clients without an assigned slot. Adaptive Mode also provides an SF10 *rescue slot* for a Client that has been missing Beacons, subject to the timing and airtime rules. The last Beacon the Client heard tells it when the rescue slot is available. [Open and rescue slots](docs/en/SCHEDULED_LINK.md#rescue-slot)

The default flash queue holds up to eight records. A Client keeps each queued record until it is acknowledged. New samples take priority, while regular turns outside the rescue slot give older records a chance to go through. An application that needs only the newest reading can use the one-place queue. [`LATEST_VALUE` and queue rules](docs/en/SCHEDULED_LINK.md#bounded-queue-and-duplicate-filter)

The firmware and the model share the code for packet sizes, slot tables, SF and airtime. A replay can therefore check whether the Gateway chose the same slots as the host code. The research report gives the scheduling algorithms, the analytical bound on waiting for a slot and the comparison with prior work. [Scheduling rules](docs/research/README.md#5-adaptive-schedule) · [Waiting bound](docs/research/README.md#bound-on-the-wait) · [Prior work](docs/research/README.md#what-is-new)

<a name="main-result"></a>

## Results

Plan 9 compared wire v11 with *static TDMA*, which assigns fixed slots before operation. The baseline was tuned for each network using the initial links and reporting periods. Wire v11 uses one rule across all networks and learns those inputs during operation. The baseline can repeat packets without acknowledgment and release readings after sending them. The code and recorded logs call it the calendar.

The confirming study (`MODEL`) ran 20 unseen networks with 40 to 128 Clients and 24 paired seeds per network. The networks combined drifting links, higher receiver thresholds, burst interference and extra Beacon losses. The scenarios, seeds and verdict rule were set before the run. Each Client had the same airtime limit as the Gateway in its network.

Data age measures how long ago the newest received reading was taken, in units of that Client's reporting period. The table gives the geometric mean of paired age ratios, with equal weight for each network. A ratio above 1 means older data with wire v11.

| Queue | Reference | Networks | Age ratio, 95 % interval |
|---|---|---|---:|
| Eight readings (default) | Tuned static TDMA | All 20 | **1.813 [1.742, 1.886]** |
| Eight readings | Tuned static TDMA | Gateway limit of 1 % or more | **1.703 [1.545, 1.876]** |
| Newest reading only | Tuned static TDMA | All 20 | 1.451 [1.360, 1.549] |
| Eight readings | Wire v10 with the same planner and queue rule | All 20 | 0.519 [0.486, 0.554] |

With the default queue, wire v11 had older data than static TDMA in 18 networks. The other two were undecided. It delivered 45.3 % of readings against 58.7 % for static TDMA, and the delivered readings arrived at a mean age of 481 s against 64 s. With the newest reading only, wire v11 had younger data in two networks, older data in 14 and an undecided result in four. [Full Plan 9 results and intervals](docs/research/README.md#wire-v11-in-unseen-networks-plan-9)

Weak links matter because a Client that misses the Beacon loses the slots granted for that span. In the model, a static TDMA Client can keep its slots for up to 2 h after receiving a sync. The confirming study measured the combined effect. Later development runs identified contributions from SF9 Beacon losses and rescue-slot collisions. [Follow-up runs](logs/test/iteration-095-weak-client-cause.md)

The report also covers stable networks, where the gap was smaller and the direction depended on the network, and development runs in which tuned pure ALOHA kept data younger while delivering fewer readings. It documents the comparisons with earlier formats and the costs of the queue and planner rules. [Development results](docs/research/README.md#wire-v11-development-results) · [Stable networks and ALOHA](docs/research/README.md#wire-v11-in-the-networks-of-plan-7) · [Earlier comparisons](docs/research/README.md#joint-disturbances-plan-8) · [Claims and evidence](docs/research/CLAIMS.md)

<a name="limits"></a>

## Known limits

The close-range pair also met the processor timing budgets checked in its logs. Tests with more Clients, the outdoor test and the schedule test with two boards remain open. The models use 32 B payloads holding 26 B readings and leave out listening energy. [Test status](docs/en/ASSURANCE.md) · [Model assumptions](docs/research/README.md#12-threats-to-validity)

A failed Gateway stops delivery on its channel while Clients hold what fits in their queues. A full queue refuses new readings. The built-in sampler holds the latest refused reading in RAM, which a reset clears. In crowded networks a queue can stay full, and in mixed networks the slots used to drain one Client's queue can leave another Client with older data (`MODEL`). At a very tight limit of 0.35 %, some Clients stayed silent for hours after a fault or Gateway restart (`HOST_SM`). [Queue trade-off](docs/en/ERROR_LOG.md#err-293---neighbours-pay-for-the-drain-in-mixed-networks) · [Operating limits](docs/en/OPERATIONS.md#limits-that-remain)

An acknowledgment lets the Client delete its copy because the Gateway application accepted the reading, recognized it as a duplicate or refused it permanently. A temporary refusal leaves it queued for another attempt. Durable storage is the application's responsibility. After a reset, a Client can send its first packet before it has proof that the Gateway it hears is live. [Delivery semantics](docs/en/SCHEDULED_LINK.md#delivery-semantics) · [Threat model](docs/en/THREAT_MODEL.md)

## How to start

For a pair test, use two Heltec WiFi LoRa 32 V3.4 boards of the 902–928 MHz variant, two antennas and two USB-C data cables. The [setup guide](docs/en/BENCH_RUNBOOK.md) walks through these steps.

1. Attach suitable antennas before powering the boards. Confirm the permitted frequency, EIRP and airtime. The radio stays off without a valid regional profile. [RF profiles](docs/en/RF_PROFILES.md)
2. Install PlatformIO and the host tools, then build and upload `heltec_wifi_lora_32_V3_secure` to both boards.
3. Provision one board as the Gateway and the other as a Client using the same credential generation. Reset both and check that the first DATA packets arrive and are acknowledged.

To reproduce the Plan 9 table from its archived rows, use Python 3.10 or newer. The check takes a few seconds and needs no packages or boards. The clone downloads about 130 MB. If `python` is unavailable, use `python3` on macOS or Linux and `py` on Windows.

```sh
git clone https://github.com/gedxxe/Adaptive-LoRa.git
cd Adaptive-LoRa
python -m tools.plan9_record --check
```

The first result should be 1.8126 [1.7420, 1.8859]. For the other paper results and the full set of studies, see [REPRODUCE.md](REPRODUCE.md) and the [experiment commands](docs/research/EXPERIMENTS.md).

<a name="mode-comparison"></a>

### Build modes

Adaptive Mode is the default. Rotation Mode (`heltec_rotation`) uses the same packet format and security, and gives each Client one slot in registry order. It uses no announced reading times, compact list or rescue slots and serves as the baseline for board tests. Static TDMA (`heltec_static_tdma`) uses a plan in flash for comparison tests. [Rules of both modes](docs/en/SCHEDULED_LINK.md#slot-selection)

![Example of slot tables in Rotation and Adaptive Mode with eight Clients, and of a list with twelve](docs/research/figures/adaptive-slots.svg)

## Where to read on

| Page | What to look for |
|---|---|
| [Research report](docs/research/README.md) | Design, analysis, experiments and threats to validity |
| [Protocol](docs/en/SCHEDULED_LINK.md) | Packets, timing, slot selection and delivery |
| [Configuration](docs/en/CONFIGURATION.md) and [RF profiles](docs/en/RF_PROFILES.md) | Settings, builds and regional limits |
| [Operations](docs/en/OPERATIONS.md) | Diagnostics, connecting an application and [replacing a board](docs/en/OPERATIONS.md#replace-a-defective-client-board) |
| [Current state](docs/agents/STATE.md) and [test status](docs/en/ASSURANCE.md) | Open work and evidence |
| [Contributor rules](AGENTS.md) and [computer setup](docs/agents/README.md#continue-on-another-computer) | How to take over work in a clone |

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
