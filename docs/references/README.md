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
- "LoRa TDMA single-channel gateway adaptive superframe length duty cycle beacon schedule age of information", "LoRa gateway duty cycle limited beacon multiple frames schedule validity", "node announces next sample time, persistent against dynamic grants, cost of control".
- Patents through the general search: beacon with a slot table for several frames, scheduled and random slots with a group acknowledgment, slot assignment for later frames with the next transmission time, transmit budget after a power loss. No patent database with a search of claims was used.

On 28 December 2026 a second reader searched again with Consensus, a general web search and OpenAlex (titles, abstracts,
and the works that cite 10 and 77), and took the metadata of the new entries from Crossref:

- "LoRa TDMA single gateway adaptive superframe duty cycle", "adaptive beacon interval LoRa"
- "age of information LoRaWAN gateway duty cycle", and in OpenAlex `"age of information" AND (LoRa OR LoRaWAN)` from 2018, which gave 17 records
- "semi-persistent slot LoRa", "resynchronization period and schedule lifetime"
- "single-channel LoRa gateway real-time slots"
- "known future sampling times and age", "configured grant and age"
- "static against dynamic schedule with limited control", "6TiSCH cell lifetime"

These found works that the earlier searches had missed: LoRa schedules by task period (68 to 70), an adaptive beacon period in LoRaWAN
(71, 72), acknowledgments against repeats at a limited gateway (73), age over LoRa (74 to 76, 78) and the implementation
of 10 (77). Reading 10 again showed that it computes the best time between two schedules. The report now says so.
No published LoRa design with all parts of the first contribution was found. This does not prove that none exists.

Found, but not used in the report, because they do not change an argument. Read as abstracts, except the second, which was searched in the text:

- H. Alahmadi et al., a survey of LoRaWAN MAC schemes, *IEEE Commun. Surveys Tuts.*, 2025. [DOI](https://doi.org/10.1109/COMST.2025.3585091)
- H. P. Tran et al., a schedule that is updated when the network changes, *Sensors*, 2022. [DOI](https://doi.org/10.3390/s22093518)
- T. D. Nguyen et al., periodic and aperiodic traffic in industrial control, *IEEE Trans. Ind. Informat.*, 2026. [DOI](https://doi.org/10.1109/TII.2026.3653757)
- A. K. Nugroho et al., integer programming for one-channel gateways, *IEEE Access*, 2026. [DOI](https://doi.org/10.1109/ACCESS.2026.3681393)
- E. I. Shayo et al., multi-frame scheduling over several SFs, 2023. [DOI](https://doi.org/10.1186/s43067-023-00077-2)
- A. Dossa and E. M. Amhoud, synchronization under a duty cycle, 2024. [arXiv:2405.14740](https://arxiv.org/abs/2405.14740)
- L. Chasserat et al., LoRaSync, slot synchronization with a clock drift model from measurements, *Trans. Emerg. Telecommun. Technol.*, 2024. [DOI](https://doi.org/10.1002/ett.4940). The manuscript was opened on 29 December ([HAL](https://hal.science/hal-03694383v3/document)).
- Age over LoRa: Kumari et al., [2022](https://doi.org/10.1109/WoWMoM54355.2022.00025) and [2023](https://doi.org/10.1109/ICC45041.2023.10278736), Kim et al., [2024](https://doi.org/10.1109/ACCESS.2024.3510776), Chache et al., [2024](https://doi.org/10.1109/JSEN.2024.3442917)

For wire v10, on 28 December, a third targeted search (3 queries with Consensus and 10 with a general web search returned results, metadata from Crossref) looked for precedents of the rescue slot, the list, the weighed losses and the default cells.
It added works 80 to 83. No part is new as an idea. Three more works were found and are not cited, because their text was not read: IEEE Std 802.11ah-2016 (slots computed from the station number), S. H. Y. Wong et al.,
[2006](https://doi.org/10.1145/1161089.1161107) (rate adaptation in Wi-Fi), and J. Song et al., [2008](https://doi.org/10.1109/RTAS.2008.15) (WirelessHART). R. Marini et al., [2021](https://doi.org/10.1109/JIOT.2020.3020189), assign data rates from a collision model and do not judge single losses. The exact strings were not kept.

On 29 December a review of the report named three missing works. LMAC (84) and Croce et al. (85) were read and added.
A second reader opened the manuscript of LoRaSync, which the report does not cite. It skips sync Beacons with a drift model from two LoPy devices, with fitted slopes of -1.5 and 3.6 ppm
and a noise margin of 11 ms. Its assumed worst case of 20 ppm does not establish the 100 ppm of this design.

The follow-up search of 26 to 28 December included “LoRa single-radio gateway TDMA duty cycle adaptive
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
information" with LoRa returned nothing. The OpenAlex query above fills this gap.

This is not a systematic review. IEEE Xplore, Scopus, Web of Science and the
ACM Digital Library were not searched, and no patent database. A systematic review would fix its
protocol before the search, search these four databases, and let two people
select the papers.

On 31 December 2026 all 89 references of the report were checked again. Every DOI resolved, and title, authors, venue, year, volume and pages agreed with Crossref or DataCite.
Four entries lacked a DOI, pages or authors (86 to 89) and were completed. One sentence about work 86 was wrong and is corrected. The search was repeated with Consensus, a general web search
and OpenAlex (title and abstract: LoRa or LoRaWAN with TDMA, time-slotted, age of information or polling, from January 2026, 51 records; with TDMA, slot allocation, slot scheduling or superframe and gateway, 2023 to 2025, 14 records):

- "TDMA scheduling LoRa network single-channel gateway one radio beacon slot allocation", "adaptive multi-frame TDMA schedule LoRa gateway duty-cycle budget group acknowledgment next transmission announcement"
- "age of information LoRa LoRaWAN scheduling duty cycle gateway downlink", "scheduled access versus fixed schedule without feedback age of information control overhead duty cycle limited network"
- "polling protocol LoRa star network gateway polls sensor nodes sequentially half-duplex experiment", "LoRa TDMA protocol implementation gateway node testbed adaptive slot SX1262 SX1276"

It added works 90 to 93. No design with all parts of the [first contribution](../research/README.md#what-is-new) was found. Work 93 was opened and read in full on the same day. It has no grant over several frames, no limit on the airtime of the gateway and no acknowledgment of DATA. One more journal paper of 2026 has a title close to the topic. That version could not be opened, so it is not cited: M. A. Farmahini Farahani and M. Kargahi, software-defined time-slotted scheduling, *Pervasive and Mobile Computing*, vol. 122 ([DOI](https://doi.org/10.1016/j.pmcj.2026.102250)).
Its preprint of September 2025, not peer reviewed ([DOI](https://doi.org/10.2139/ssrn.5548179)), was read in full. The gateway answers each packet with an acknowledgment and the next slot of that one node, scheduled by deadline. It has no grant for several nodes or frames and no limit on the airtime of the gateway. The evidence is a simulation in which only collisions lose packets. The published version must be compared before a submission.

On the same day open copies of six works were tried once more. Work 9 opened and was read in full. The sites of works 19, 41, 68 and of the preprint above refused the request, and the repository record of work 25 showed its abstract but no file. A person had to fetch these five.

Later that day the author obtained copies of works 9, 19, 25, 26, 70, 72, 73, 75 and 91 and of the preprint. None has all parts of the first contribution. Four points go beyond the abstracts:

- Work 91 divides a frame that is normally of constant length anew when nodes join or leave. Each node gets its slot and offset in its own downlink, together with the acknowledgment. The hardware test had five nodes.
- Work 70 sends one list of periods, from which the nodes of a group compute recurring slots in a frame of constant length. Event data contend for the slots that stay free. It is a simulation and describes no acknowledgment.
- In work 25 the age with feedback was about 250 s and without it below 10 s, for 10 to 25 nodes (read from its Fig. 6). The slots with feedback had to be long enough for the gateway to answer within 1 %, so the gap is not the price of feedback in general.
- Work 75 sends a new offset or channel only to nodes that need it, because the duty cycle limits the downlinks of the gateway. Its DATA are not acknowledged.

### Reading still needed

The numbers are those of the [report](../research/README.md#references). Before a
submission every work must be read in the published version.

| Read so far | Works |
|---|---|
| In full | 5, 9, 18, 19, 25, 73, 85, 91, 93 |
| Searched for the points used | 2, 3, 6, 8, 10, 11, 13 to 17, 21, 22, 27, 29 to 31, 34 to 38, 69, 71, 77, 84, 86 to 90 |
| In part | 1, 4, 26, 70 (without the last results), 72, 75, 79 (one clause) and 80 (sections 4.1 to 4.3) |
| Abstract only | 7, 12, 20, 23, 24, 28, 32, 33, 68, 74, 76, 78, 81 to 83, 92 |
| 39 to 67 | The entry in the report says it |

Works 21, 27, 37 and 38 were read as preprints, work 85 as the accepted manuscript, and work 29 as an IEEE draft of March 2010. For several works an open copy was read
and not compared with the published version. Works 19 and 77 were read as accepted manuscripts. On 28 December the points
used from 8, 10, 13, 14, 21, 30, 40, 42, 47, 53, 65 and 66 were compared with their texts again. Works 19, 41 and 48 could not be
opened that day. The full text to read next is 74, which is closest to the comparison.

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
| `adaptive-results-v10.svg`, `adaptive-results-load.svg` | [draw.py](../../tools/figures/draw.py) | The same for wire v10, over the limit and over the load, from its [confirming run](../../logs/test/iteration-093-wire-v10-runs.csv.gz) |
| `adaptive-results-v11.svg` | [draw.py](../../tools/figures/draw.py) | The ratios of wire v11 in each cell of Plan 9, from its [rows](../../logs/test/iteration-095-plan-9-rows.csv.gz) |
| `firmware-memory.svg` | [draw.py](../../tools/figures/draw.py) | Sizes from the linker output named in the script |
| `adaptive-algorithm-gateway.png`, `-client.png`, `-adr.png`, `-turns.png` | [adaptive-algorithm.tex](../research/figures/adaptive-algorithm.tex) | Algorithms 1 to 4 |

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
after a change.
