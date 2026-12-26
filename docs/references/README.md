# References and figure sources

The [research report](../research/README.md) gives the related work on age
of information and LoRa scheduling. This page lists the four papers behind
the frame design, the board references and the source of every figure. The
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
[DOI 10.1109/TII.2024.3417308](https://doi.org/10.1109/TII.2024.3417308)

| Paper | Part of the paper | Used here | Different here |
|---|---|---|---|
| R1 | §§3.1–3.3, Figs. 1–3: superframe per SF and payload range, slot with two guard intervals, beacon fields | Slots counted from the Beacon, with time for payload and guard | Slots have the exact granted length. One SX1262 serves them in series, without parallel SF planes or channel hopping. |
| R2 | §§3–4, Figs. 3–6: the device picks its SF from the beacon RSSI and a random slot | DATA SF chosen for each Client | The Gateway picks SF7 to SF10 from uplink SNR and losses, and grants the slot. No RSSI table. |
| R3 | §§3 and 5, Figs. 1–3: half-duplex limits, uplink phase, multicast ACK bit vector, retries in the same superframe | Acknowledgment bitmap and retries in the same frame | Uplinks are serial, feedback is cumulative and retry slots are assigned. R3 uses a concentrator and contention for retries. |
| R4 | §III, Figs. 1–4 and 6: SF and slot from the position of the node, frame size from demand and airtime | Comparison for the frame budget only | No positions, SF zones or autonomous slot choice |

[Frame and slot equations](../en/SCHEDULED_LINK.md#airtime-and-slot-budget) ·
[SF rule](../en/SCHEDULED_LINK.md#adaptation-and-recovery)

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
| `adaptive-architecture.svg`, `adaptive-frame.svg`, `airtime.svg`, `rotation.svg` | [draw.py](../../tools/figures/draw.py) | Structure and calendar. Times come from [model_multiclient.py](../../tools/model_multiclient.py) and [lora_airtime.py](../../tools/lora_airtime.py). |
| `firmware-memory.svg` | [draw.py](../../tools/figures/draw.py) | Sizes from the linker output named in the script |
| `adaptive-algorithm-gateway.png`, `-client.png`, `-adr.png` | [adaptive-algorithm.tex](../research/figures/adaptive-algorithm.tex) | Algorithms 1, 2 and 3 |
| `scheduler-comparison-rules.png`, `-theory.png`, `-results.png` | [scheduler-comparison.tex](../research/figures/scheduler-comparison.tex) and [its data](../research/figures/scheduler-comparison-data.tex) | The two rules, closed forms (`ANALYTICAL`) and results (`MODEL`). All model values come from [one grid](../../logs/test/iteration-087-slot-times-raw.csv.gz), iteration 087 (ERR-164), in which each packet is charged to the duty budget at its slot time. The model counts the airtime alone, without the 2 s headroom of the firmware. |

Draw the SVG files, or compare them with the code:

```sh
python -m tools.figures.draw
python -m tools.figures.draw --check
```

Write the plot data, or compare it with the recorded runs:

```sh
python tools/scheduler_comparison.py
python tools/scheduler_comparison.py --check
```

Build the LaTeX figures and render them at 288 dpi. This needs `pdflatex`
with the packages `standalone`, `newtx`, `amsmath` and `pgfplots`:

```sh
uv run --no-project --with pymupdf==1.24.14 python tools/figures/render.py
```

No test compares the PNG files with their LaTeX source. Look at each image
after a change. [plots.py](../../tools/experiments/plots.py) draws the plots
of a finished experiment sweep. They are not kept in the repository.
