# References and figure sources

Use the [research report](../research/README.md#references) for numbered citations and the table below for the sources behind the frame design. The search notes record which works were read and which sources still need checking before submission. The hardware links and figure source register point to the inputs used in the repository. Keep local papers in `paper-references/`, which Git ignores.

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

The [related work](../research/README.md#related-work) uses a targeted search carried out from 26 to 31 December 2026. The search covered 2018 to 2026, with older sources for the first description of a method. General web search, Consensus, OpenAlex, Crossref and the arXiv API supplied leads. DataCite, HAL and Europe PMC supplied some records. The scope was research on age, polling, one-radio LoRa, recurrent grants, sharing control airtime and adapting rates from link outcomes.

The sources closest to the design address different parts of the problem. Low-Power Wireless Bus and Low Overhead Scheduling of LoRa Transmissions adapt the duration of a schedule to reported demand or synchronization cost. ATS-LoRa, RT-LoRa and LoRaMesher give other comparisons for the frame and airtime budget. The search found no design with all parts of the [first contribution](../research/README.md#what-is-new) in the material it covered. IEEE Xplore, Scopus, Web of Science, the ACM Digital Library and patent databases were outside the search.

<details>
<summary>Search terms and retrieval record</summary>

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

Follow-up queries included “LoRa single-radio gateway TDMA duty cycle adaptive superframe”, “LoRa TDMA traffic period duty cycle demand-based gateway slot allocation” and “LoRa next packet duty cycle TDMA”. The 28 December search added works 68 to 78. The search for recovery, compact lists and link adaptation returned results for 3 Consensus and 10 web queries and added works 80 to 83. The exact strings of that search and some strings for single-radio Gateways and trials were not recorded. The 29 December review added LMAC (84) and the inter-SF study (85).

OpenAlex was also used to check titles of works citing Gong et al., Shao et al., both Liu et al. papers and WiFresh, and keyword-filtered records citing Kadota and Modiano or Hsu et al. Some OpenAlex queries returned errors. The arXiv queries combining age of information with LoRa returned no records.

On 31 December 2026 the 89 existing reference records were checked against Crossref or DataCite. Entries 86 to 89 were completed and the description of work 86 corrected. The last search added works 90 to 93. OpenAlex returned 51 records for LoRa or LoRaWAN with TDMA, time-slotted access, age of information or polling from January 2026, and 14 for TDMA, slot allocation, slot scheduling or superframes with a gateway from 2023 to 2025.

- "TDMA scheduling LoRa network single-channel gateway one radio beacon slot allocation", "adaptive multi-frame TDMA schedule LoRa gateway duty-cycle budget group acknowledgment next transmission announcement"
- "age of information LoRa LoRaWAN scheduling duty cycle gateway downlink", "scheduled access versus fixed schedule without feedback age of information control overhead duty cycle limited network"
- "polling protocol LoRa star network gateway polls sensor nodes sequentially half-duplex experiment", "LoRa TDMA protocol implementation gateway node testbed adaptive slot SX1262 SX1276"

</details>

### Related sources outside the cited comparison

Found, but not used in the report, because they do not change an argument. Read as abstracts, except the second, which was searched in the text:

- H. Alahmadi et al., a survey of LoRaWAN MAC schemes, *IEEE Commun. Surveys Tuts.*, 2025. [DOI](https://doi.org/10.1109/COMST.2025.3585091)
- H. P. Tran et al., a schedule that is updated when the network changes, *Sensors*, 2022. [DOI](https://doi.org/10.3390/s22093518)
- T. D. Nguyen et al., periodic and aperiodic traffic in industrial control, *IEEE Trans. Ind. Informat.*, 2026. [DOI](https://doi.org/10.1109/TII.2026.3653757)
- A. K. Nugroho et al., integer programming for one-channel gateways, *IEEE Access*, 2026. [DOI](https://doi.org/10.1109/ACCESS.2026.3681393)
- E. I. Shayo et al., multi-frame scheduling over several SFs, 2023. [DOI](https://doi.org/10.1186/s43067-023-00077-2)
- A. Dossa and E. M. Amhoud, synchronization under a duty cycle, 2024. [arXiv:2405.14740](https://arxiv.org/abs/2405.14740)
- L. Chasserat et al., LoRaSync, slot synchronization with a clock drift model from measurements, *Trans. Emerg. Telecommun. Technol.*, 2024. [DOI](https://doi.org/10.1002/ett.4940). The manuscript was opened on 29 December ([HAL](https://hal.science/hal-03694383v3/document)).
- Age over LoRa: Kumari et al., [2022](https://doi.org/10.1109/WoWMoM54355.2022.00025) and [2023](https://doi.org/10.1109/ICC45041.2023.10278736), Kim et al., [2024](https://doi.org/10.1109/ACCESS.2024.3510776), Chache et al., [2024](https://doi.org/10.1109/JSEN.2024.3442917)

The LoRaSync manuscript models clock drift from two LoPy devices, with fitted slopes of −1.5 and 3.6 ppm and an 11 ms noise margin. Its 20 ppm worst-case assumption applies to that study. The 100 ppm allowance in the present design is a design input. Other leads include IEEE Std 802.11ah-2016 for cells computed from station number, Wong et al. for Wi-Fi rate adaptation and Song et al. for WirelessHART. Marini et al. assign data rates from a collision model. [Wong et al. (2006)](https://doi.org/10.1145/1161089.1161107) · [Song et al. (2008)](https://doi.org/10.1109/RTAS.2008.15) · [Marini et al. (2021)](https://doi.org/10.1109/JIOT.2020.3020189)

The 2026 journal version of Farmahini Farahani and Kargahi's software-defined time-slotted scheduling could not be opened. In the September 2025 preprint the Gateway acknowledges each uplink and assigns that node its next slot by deadline. The simulation loses packets to collisions and gives the Gateway no airtime limit. Compare the journal text before citing the work in a submission. [Journal paper](https://doi.org/10.1016/j.pmcj.2026.102250) · [Preprint](https://doi.org/10.2139/ssrn.5548179)

### Details from the full texts

- Work 91 updates a normally constant-length frame when a node joins or leaves. The Gateway gives each node its slot and offset in the downlink with its acknowledgment. The hardware test used five nodes.
- Work 70 sends the period list that each node uses to compute its recurring slots. Event data contend for spare slots. The evidence is a simulation without acknowledgment.
- Work 25 reports about 250 s with feedback and below 10 s without it for 10 to 25 nodes (Fig. 6). In the feedback configuration the slots were longer so the Gateway could answer within 1 %.
- Work 75 sends changed offsets or channels only to the nodes that need them under the Gateway's duty limit. It gives no DATA acknowledgment.
- Work 93 grants for one frame, with a contention period for requesting a slot. Its simulation does not limit Gateway airtime and the protocol does not describe a DATA acknowledgment.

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

These project figures show the design, analytical capacity, modeled results or built-image sizes. RF timing and range are NOT MEASURED.

| Figure in `docs/research/figures/` | Source | Content |
|---|---|---|
| `adaptive-architecture.svg`, `adaptive-packets.svg`, `adaptive-frame.svg`, `adaptive-slots.svg`, `airtime.svg` | [draw.py](../../tools/figures/draw.py) | Network, packets and frame timing. Times come from [model_span_frame.py](../../tools/model_span_frame.py), [model_multiclient.py](../../tools/model_multiclient.py) for the earlier format, and [lora_airtime.py](../../tools/lora_airtime.py). `adaptive-slots.svg` illustrates an example schedule. |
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
