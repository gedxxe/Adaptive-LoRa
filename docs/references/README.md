# References and figure sources

The [research report](../research/README.md) gives the related work on age
of information and LoRa scheduling. This page lists the four papers behind
the frame design, the board references, prices and the source of every figure. The
papers are not in the repository. Local copies belong in
`paper-references/`, which Git ignores.

## Papers behind the frame design

**R1, TS-VP-LoRa.** A. Triantafyllou, D. Zorbas, and P. Sarigiannidis,
“Time-slotted LoRa MAC with variable payload support,” *Computer
Communications*, vol. 193, pp. 146–154, 2022.
[DOI 10.1016/j.comcom.2022.06.043](https://doi.org/10.1016/j.comcom.2022.06.043)

**R2, Blind ADR.** H. Soy, “An adaptive spreading factor allocation scheme
for mobile LoRa networks: Blind ADR with distributed TDMA scheduling,”
*Simulation Modelling Practice and Theory*, vol. 125, Art. no. 102755,
2023. [DOI 10.1016/j.simpat.2023.102755](https://doi.org/10.1016/j.simpat.2023.102755)

**R3, LoRaHART.** S. R. Sahoo, A. Gamage, N. Kumar, and A. Easwaran,
“LoRaHART: Hardware-Aware Real-Time Scheduling for LoRa,” in *37th
Euromicro Conference on Real-Time Systems (ECRTS)*, LIPIcs, vol. 335, Art.
no. 10, pp. 10:1–10:28, 2025.
[DOI 10.4230/LIPIcs.ECRTS.2025.10](https://doi.org/10.4230/LIPIcs.ECRTS.2025.10)

**R4, ATS-LoRa.** H. Alahmadi, F. Bouabdallah, A. Al-Dubai, and B. Ghaleb,
“A Novel Autonomous Adaptive Frame Size for Time-Slotted LoRa MAC
Protocol,” *IEEE Transactions on Industrial Informatics*, vol. 20, no. 10,
pp. 12284–12293, Oct. 2024.
[DOI 10.1109/TII.2024.3417308](https://doi.org/10.1109/TII.2024.3417308) ·
[Accepted manuscript](https://napier-repository.worktribe.com/preview/3684741/The%20paper.pdf)

| Paper | Part of the paper | Used here | Different here |
|---|---|---|---|
| R1 | §§3.1–3.3, Figs. 1–3: superframe per SF and payload range, slot with two guard intervals, beacon fields | Slots counted from the Beacon, with time for payload and guard | Slots have the length of their SF and payload ceiling. One SX1262 serves them in series, without parallel SF planes or channel hopping. |
| R2 | §§3–4, Figs. 3–6: the device picks its SF from the beacon RSSI and a random slot | DATA SF chosen for each Client | The Gateway picks SF7 to SF10 from the SNR of DATA and from unanswered due polls that DATA of the same boot follows, and names it in the Beacon. No RSSI table. |
| R3 | §§3 and 5, Figs. 1–3: half-duplex limits, uplink phase, multicast ACK bit vector, retries in the same superframe | Acknowledgment bitmap | The bitmap is in the next Beacon, and a lost record gets a slot in a later frame. R3 uses a concentrator and contention for retries. |
| R4 | §III, Figs. 1–4 and 6: SF and slot from the position of the node, frame size from node density and the end nodes’ transmit-time constraint | Comparison for the frame budget only | No positions, SF zones or autonomous slot choice |

[Frame and slot equations](../en/SCHEDULED_LINK.md#airtime-and-slot-budget) ·
[SF rule](../en/SCHEDULED_LINK.md#adaptation-and-recovery)

## Literature search

The [related work](../research/README.md#related-work) rests on a targeted
search of 26 to 28 December 2026 for work from 2018 to 2026, with older sources where
a method started there. It used a general web search tool, Consensus, OpenAlex, Crossref
and the arXiv API with these strings:

- "Age of Information scheduling polling unknown arrival rates learning partially observed queues Whittle index uplink"
- "age of information scheduling base station does not know whether sensor has new packet, belief of buffer, learn arrival probability from poll feedback"
- "age of information polling 'no response' ambiguous idle source or packet loss"
- "bandit age of information unknown arrival statistics"
- "age of information LoRa", "age of information LoRaWAN", "age of information LoRa network scheduling"
- "LoRa single-channel gateway scheduling TDMA", "polling LoRa gateway scheduling", "LoRa demand-aware slot allocation estimate traffic"
- "information freshness LPWAN duty cycle", "DCCTA duty cycle compliant threshold ALOHA age of information"
- "age of information implementation polling hardware sensors"
- "web crawler freshness scheduling learn page change rate from partial observations"
- "scheduling multiple nodes per frame knapsack age of information", "scheduling guarantee maximum age of information"
- "LoRaWAN ADR distinguish collision loss from weak signal acknowledgement outcomes"
- "scheduling age of information unknown age estimation"
- "LoRa TDMA event traffic group scheduling", "single-channel LoRa gateway TDMA"
- "Burst-MAC LoRa", "LoRa age of information duty cycle"
- "fast uplink grant age of information", "fast uplink grant bandit", "polling learning buffer status bandit scheduling"
- "LoRa gateway polling sequential half-duplex single channel", "adaptive polling LoRa sensor network demand learning", "age-aware polling LoRa sensor network gateway"
- "LoRa TDMA beacon acknowledgment previous frame bitmap", "LoRa authenticated beacon digital signature duty cycle schedule"
- "MAC protocol node announces next packet arrival time", "outer loop SIR target"
- "outer loop link adaptation offset SINR threshold per user ACK NACK step size ratio BLER target", "LoRa adaptive data rate SNR threshold correction from packet loss, outer loop link adaptation"
- "IEEE 802.15.4e LLDN beacon group acknowledgment bitmap previous superframe", "LoRaWAN Class B uplink scheduling beacon slots"
- "single-channel LoRa gateway beacon-scheduled TDMA slot allocation half-duplex one radio", "LoRa demand-based dynamic slot scheduling, node announces next transmission or buffer status in uplink packet" (Consensus)
- "real-time LoRa protocol slot scheduling group acknowledgment", "LoRa demand-based slot allocation, reservation in uplink"

For wire v9, on 27 and 28 December, with the same tools and with DataCite, HAL and Europe PMC for records:

- "LoRa TDMA one beacon schedules several frames ahead gateway duty cycle limit downlink slot allocation multi-frame schedule"
- "LoRa hybrid TDMA slotted ALOHA contention period unallocated slots scheduled slots beacon gateway protocol", "RT-LoRa superframe CAP CFP beacon"
- "LoRa node announces next transmission time in uplink packet", "sensor node includes time until next packet, gateway allocates slot TDMA"
- "packet reservation multiple access", "combined free demand assignment multiple access", "DOCSIS MAP contention region piggyback request"
- "semi-persistent scheduling NB-IoT uplink periodic traffic", "configured grant", persistent allocation and MAP overhead in IEEE 802.16e, persistent scheduling in 5G sidelink
- IEEE 802.11ah restricted access window with traffic estimation, "target wake time" with age of information
- "age of information known future arrivals, announced generation times", "sampling times reported to scheduler", age of information with limited signaling
- "frame-based uplink scheduling age of information", "schedule for a block of slots", "hybrid MAC TDMA and ALOHA", "control overhead frame length"
- "age of information last generated first served", "newest first then older packets backfill", "age of information packet management"
- "LoRaWAN Class B uplink scheduling, aggregated acknowledgement", "gateway downlink airtime budget determines scheduling horizon LPWAN"
- "LoRaWAN duty cycle after reset", "token bucket duty cycle sub-GHz sliding window EN 300 220", "token bucket starts empty after restart", "duty cycle counter lost on power cycle"
- "age of information feedback cost duty cycle multiple nodes", "scheduling against random access crossover LoRa", "LoRaWAN age of information confirmed NbTrans"
- "LoRa TDMA single-channel gateway adaptive superframe length duty cycle beacon schedule age of information", "LoRa gateway duty cycle limited beacon multiple frames schedule validity", "node announces next sample time, persistent against dynamic grants, cost of control". These found nothing that was not known.
- Patents through the general search: beacon with a slot table for several frames, scheduled and random slots with a group acknowledgment, slot assignment for later frames with the next transmission time, transmit budget after a power loss. No patent database with a search of claims was used.

The follow-up search included “LoRa single-radio gateway TDMA duty cycle adaptive
superframe”, “LoRa TDMA traffic period duty cycle demand-based gateway slot
allocation” and “LoRa next packet duty cycle TDMA”. The closest sources checked
were Low-Power Wireless Bus, Low Overhead Scheduling of LoRa Transmissions,
ATS-LoRa, RT-LoRa and the LoRaMesher protocol specification. Their relevant
assumptions are compared in the report. The search did not establish absence of
a design that combines the three features.

The search strings for single-radio LoRa gateways and industrial trials were not
all recorded. The works that they found are in the report.

The titles of the papers that OpenAlex lists as citing Gong et al., Shao et
al., both papers of Liu et al. and WiFresh were read as well. Papers citing
Kadota and Modiano or Hsu et al. were filtered by keyword. Some OpenAlex
queries returned an error, and the arXiv queries that joined "age of
information" with LoRa returned nothing.

This is not a systematic review. IEEE Xplore, Scopus, Web of Science and the
ACM Digital Library were not searched. A systematic review would fix its
protocol before the search, search these four databases, and let two people
select the papers.

### Reading still needed

The numbers are those of the [report](../research/README.md#references). Before a
submission every work must be read in the published version.

| Read so far | Works |
|---|---|
| In full | 5, 18 |
| Searched for the points used | 2, 3, 6, 8, 9, 11, 13 to 17, 21, 22, 27, 29 to 31, 34 to 38 |
| In part | 1, 4, 10, 19, 26 |
| Abstract only | 7, 12, 20, 23, 24, 25, 28, 32, 33 |
| From 39 on | The entry in the report says it |

Works 21, 27, 37 and 38 were read as preprints, and work 29 as an IEEE draft of March 2010. For several works an open copy was read
and not compared with the published version.

<a name="prices"></a>

## Prices

List prices on the pages of the makers, read on 27 December 2026, without
shipping and tax. They only show the order of size.

| Part | Radio | Price, USD |
|---|---|---:|
| Heltec WiFi LoRa 32 V3 | One SX1262 | 18.90 to 20.90 |
| Seeed Studio Wio-WM1302 module, needs a host computer | SX1302 concentrator | 35.90 |
| Seeed Studio SenseCAP M2 gateway | SX1302 concentrator | 99.00 |

## Hardware

- [Semtech SX1262 product page and datasheet](https://www.semtech.com/products/wireless-rf/lora-connect/sx1262)
- [Heltec WiFi LoRa 32 V3](https://heltec.org/project/wifi-lora-32-v3/) and the
  [board reference](../en/SCHEDULED_LINK.md#board-reference)

<a name="figure-sources"></a>

## Figure sources

All figures are drawn for this project. None copies or redraws a figure of
a paper, and none shows an RF measurement.

| Figure in `docs/research/figures/` | Source | Content |
|---|---|---|
| `adaptive-architecture.svg`, `adaptive-packets.svg`, `adaptive-frame.svg`, `adaptive-slots.svg`, `airtime.svg` | [draw.py](../../tools/figures/draw.py) | Structure, packets and calendar. Times come from [model_span_frame.py](../../tools/model_span_frame.py), [model_multiclient.py](../../tools/model_multiclient.py) for the earlier format, and [lora_airtime.py](../../tools/lora_airtime.py). `adaptive-slots.svg` is an example and not a run. |
| `adaptive-results.svg` | [draw.py](../../tools/figures/draw.py) | Ratios of the mean ages (`MODEL`) from the [confirming run](../../logs/test/iteration-090-wire-v9-runs.csv.gz) |
| `firmware-memory.svg` | [draw.py](../../tools/figures/draw.py) | Sizes from the linker output named in the script |
| `adaptive-algorithm-gateway.png`, `-client.png`, `-adr.png` | [adaptive-algorithm.tex](../research/figures/adaptive-algorithm.tex) | Algorithms 1, 2 and 3 |

Draw the SVG files, or compare them with the code and the runs:

```sh
python -m tools.figures.draw
python -m tools.figures.draw --check
```

Build the LaTeX figures and render them at 288 dpi. This needs `pdflatex`
with the packages `standalone`, `newtx` and `amsmath`:

```sh
uv run --no-project --with pymupdf==1.24.14 python tools/figures/render.py
```

No test compares the PNG files with their LaTeX source. Look at each image
after a change. [plots.py](../../tools/experiments/plots.py) draws the plots
of a finished experiment sweep. They are not kept in the repository.
