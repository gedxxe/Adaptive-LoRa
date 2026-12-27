# Adaptive TDMA Scheduling for Point-to-Multipoint LoRa Networks with a Single-Radio Gateway

[Home](../../README.md) · [Reproduction](EXPERIMENTS.md) · [Claims](CLAIMS.md) ·
[References and figure sources](../references/README.md)

## Abstract

A small LoRa network can save the cost of a multichannel gateway if one board with
a single half-duplex radio takes its place. Such a Gateway cannot receive two
packets at once or while it sends. Time slots avoid both losses, but their control
packets can take most of the airtime. This report describes a TDMA scheme for up
to 128 Clients with two packet types. In each 15 s frame one signed Beacon assigns
up to 32 slots with their spreading factor (SF) and acknowledges the previous
frame. Each Client answers with one encrypted packet that also announces its next
sample. The Gateway ranks the Clients by age and by announced or learned demand,
serves every Client within a proven number of sent frames, spaces its Beacons under a
transmit-time limit, and corrects the SNR thresholds of its SF rule from unanswered polls.

With 32 B of payload a frame holds 32, 32, 21 or 13 Clients at SF7 to SF10, where
the earlier format of this project held 3, 2, 2 or 1 (calculated). A planned comparison
covers 26 modeled scenarios with 40 seeds. The fixed calendar and ALOHA have their best
setting for each scenario, and Adaptive Mode has one for all. The data of the earlier
format, in the better of its two modes, were 1.43 to 53.1 times as old as with Adaptive
Mode. Rotation on wire v8 was at most 1.78 times as old with the newest-record queue, so
most of this gain comes from the frame, the pacing and the SF rule. Without a transmit-time
limit Adaptive Mode was younger than both baselines in 19 of 20 scenarios. The calendar was
1.01 to 1.26 times as old, and 3.18 and 4.31 times with 128 Clients and a queue. ALOHA was
1.13 to 2.24 times as old. With drifting links both comparisons are inconclusive, and in
a check with 40 other seeds both baselines were younger. At a limit of 1 % simpler methods gave the younger
data: the calendar in all six scenarios, at 0.67 to 0.89 times the age, and ALOHA in four,
at 0.86 to 0.99 times. Neither confirms a delivery. Of the six planned hypotheses three were
supported and three were refuted. Performance on air is NOT MEASURED.

## 1. Introduction

LoRa carries a few bytes over long distances with little power, so it suits
meters and sensors that report every few minutes. A usual LoRa network has a
gateway with a concentrator, a receiver for several channels and spreading
factors (SF) at once. A small installation often needs only one channel, and
then a board with a single SX1262 transceiver could take the place of the
gateway. Such a board costs about 20 US dollars, a complete eight-channel
gateway about 100 ([prices read on 27 December
2026](../references/README.md#prices)).

One radio changes the problem. It either sends or receives, on one channel and
at one SF. Two Clients that send at the same time can destroy each other's
packets, and the Gateway is deaf while it transmits. Time division (TDMA) avoids
both, but its control packets use the same channel as the data. In many regions
a transmit-time limit applies as well, and 1 % leaves the Gateway 36 s in an
hour.

Earlier work shows that one radio at the gateway is enough for a few nodes in
fixed slots [13], for slots with an adaptive SF [14] and for slots after a
wake-up call [15], [30]. In these designs the order of the slots follows the node
number, and the gateway does not know in advance which node has a new sample. Large
time-slotted LoRa networks plan slots from known periods and use a concentrator [8],
[9], [11].

Adaptive-LoRa joins the two. One Gateway with one half-duplex radio serves up to
128 registered Clients. It sends a signed Beacon on a 15 s grid, subject to its
airtime budget. The Beacon names the Clients of this frame, gives each a slot and an SF, and
acknowledges the frame before. Each Client answers with one encrypted packet that
also says when its next sample will be ready. The Gateway therefore knows for
which Clients a slot is useful, and it needs no request, grant or separate
acknowledgment.

An earlier version of this design had these extra packets and served three
Clients in a frame. Its report is in the history of the repository at commit
`07bd457`. It ended with the finding that the frame format, and not the
selection rule, limited the network. This report covers the new format, wire v8.

## 2. Research questions and contributions

The work follows design science research [1]: build an artefact, state what it
should improve, and test that against alternatives. The outcome is the age of the
data at the Gateway in reporting periods ([Section 4](#objective)).

| | Question | Not supported when | Evidence needed |
|---|---:|---:|---:|
| RQ1 | How many Clients can one half-duplex radio serve in a frame if control is reduced to one packet? | The firmware needs more time than the calendar reserves | `ANALYTICAL`, then `BENCH` |
| RQ2 | Does the adaptive schedule keep the data younger than the earlier format, a fixed TDMA calendar and ALOHA? | Hypotheses `H1` to `H4` of the plan fail | `MODEL`, then `FIELD` |
| RQ3 | What do the announced sample time, the spacing of the Beacons and the SF rule each contribute? | Hypotheses `H5` and `H6` fail | `MODEL` |
| RQ4 | Do the results hold on air? | The test in [Section 10](#10-from-the-model-to-an-industrial-trial) fails | `BENCH`, then `FIELD` |

Evidence has five classes. `ANALYTICAL` is a calculation, `MODEL` a simulation of
frames over a modeled channel, `HOST_SM` the Gateway and Client code of the
firmware over a simulated radio. `BENCH` and `FIELD` are measurements on boards.
No result here has the last two classes.

### What is new

1. **An adaptive schedule that follows announced demand, with a proven bound on the
   wait.** A Client adds one byte to its DATA, the number of frames until its next
   sample is ready. The Gateway then knows before it sends a Beacon for which Clients a
   slot is useful, and no request or extra packet is needed. A LoRa gateway that makes
   a new slot map for each frame from the reported state of the nodes is known [36].
   There a node reports that an event is present now. This schedule adds the announced
   time of the next sample, the rank by age and a proven bound. The Gateway ranks the
   Clients by an age index with the announced time and uses a learned report rate for
   Clients that cannot announce. Clients that stay silent are probed less and less
   often. Every Client gets a slot within a proven number of sent frames, however wrong
   the announcements and the estimates are.
2. **An SF rule that moves its own thresholds.** Coutinho et al. [14] already choose
   the SF from the SNR and the number of lost packets. Moving a threshold or an SNR
   offset of each user by its losses is outer-loop link adaptation, a standard method
   of cellular networks [38]. We bring it to the SF of LoRa slots, with two additions.
   A filter counts unanswered polls only when a sample was due and a later packet has
   the same boot number, and at most two of a run. The step depends on the load: with spare time
   an unanswered poll has more weight than in a full frame.
3. **Point-to-multipoint TDMA with one ordinary radio.** One half-duplex Gateway serves
   up to 128 registered Clients without a concentrator, with two packet types. One
   signed Beacon gives up to 32 Clients a slot, an SF and a payload limit, and
   acknowledges the frame before. A beacon with the acknowledgment bits of the previous
   superframe is known from the low-latency mode of IEEE 802.15.4e [29], a short-range
   star network whose slots are assigned in a setup phase. This is a LoRa version of
   that frame, and three things go beyond it. The Gateway can change the slot table and
   SFs in each sent frame. The schedule is signed with a key that no Client holds,
   where [13] uses one shared key. All control for 32 Clients fits one packet, and the
   spacing of the Beacons follows a transmit-time limit.
4. **A way from the model to a small industrial trial.** The firmware for a board of
   about 20 US dollars and the model use the same code for packet sizes, calendar,
   selection and SF. The log of a Gateway can be replayed on a host and has to give
   the same slot tables. The comparison with other designs follows a plan committed
   before the run, with single ablations of the parts and the cases in which the
   design does not win. [Section 10](#10-from-the-model-to-an-industrial-trial) gives
   the steps to the trial. None of them has been done yet.

The parts do not help everywhere. [Section 8](#8-results) shows that the schedule adds
little with 16 Clients, that the learned report rate alone is often no better than a
rotation, that the SF rule costs a little age when the links are known and stable, that a fixed
calendar with more SF margin keeps up with it on drifting links, and that under a limit of 1 % a fixed
calendar gives younger data, and in four of six scenarios ALOHA does too.

We found no other LoRa network with one half-duplex radio at the gateway in which a new
slot table in every frame follows the announced time of the next sample and the age of
the data. Hashim et al. [36] come closest. Their scheduler uses event state and
distance, and the paper does not say how many radios or channels the gateway has. The
parts have earlier sources. A node that announces its next packet is known from MRMAC
in short-range sensor networks [7], and a server that receives the reporting period of
a node from LoRaWAN scheduling [10]. Grouped acknowledgments are used in [8], [9],
[11], [12], [29], [31], and an outer loop on losses is standard in cellular power
control [20] and link adaptation [38]. The search was targeted and not a systematic
review. Its [strings, sources and gaps](../references/README.md#literature-search) are
listed.

| Work | One radio at the gateway | Who gets a slot | SF | Acknowledgment | Protected schedule | Measured on air |
|---|---|---:|---:|---:|---:|---:|
| Ngo et al. [13] | Yes | Every node, fixed | Fixed | None found | Yes | Yes, 3 nodes |
| Coutinho et al. [14] | Yes | Every node, fixed | SNR margin and lost packets | Every few packets, no repeat | None found | Prototype |
| Piyare et al. [15] | Yes | A woken cluster or one addressed node | Fixed | None | None found | Yes, 9 nodes |
| Prapas et al. [30] | Yes | A woken cluster, without the nodes that report no data | One of two | None found | None found | No |
| Hashim et al. [36] | Not stated | Nodes in event state first, then the others | From distance | None found | AES-CCM on DATA, none found for the beacon | No |
| Zhong and Nie [16] | Yes | No slots | LoRaWAN | Each packet | LoRaWAN | Yes, 8 nodes |
| LoRaHART [8] | No | Known periods | One step up for a repeat | Group bitmap | None found | Yes, 40 nodes |
| TS-LoRa [9] | No | Every node, from its address | Planned | Group | LoRaWAN | Yes |
| LA-EXP [18] | No | Group most likely to hold an event | Fixed | LoRaWAN | None found | No |
| This work | Yes | Announced and learned demand, age | SNR and unanswered polls | In the next Beacon | Signature and AES-CCM | **Not yet** |

"None found" refers to the text that we read and does not prove absence.

## 3. LoRa technology and related work

### The LoRa link

A LoRa symbol of spreading factor $`s`$ carries $`s`$ bits and lasts
$`T_{\mathrm{sym}}(s)=2^{s}/B_{\mathrm{w}}`$ at the bandwidth $`B_{\mathrm{w}}`$. One SF
more doubles the symbol time and adds one bit. A packet of $`L`$ bytes with 8 preamble
symbols, explicit header, CRC and coding rate 4/5 takes at SF7 to SF10

```math
T_{\mathrm{air}}(L,s)=\left(20.25+5\left\lceil\frac{8L-4s+44}{4s}\right\rceil\right)\frac{2^{s}}{B_{\mathrm{w}}} .
```

This is the formula of the SX1261/2 datasheet, section 6.1.4, with these settings.
[All terms](../en/SCHEDULED_LINK.md#airtime-and-slot-budget) A DATA packet with 32 B
of payload takes about 1.8 times as long with each SF more.

The longer symbol makes a weaker signal readable. The receiver needs an SNR above a
threshold $`\Gamma_s`$, so its sensitivity in dBm is

```math
P_{\min}(s)=-174+10\log_{10}B_{\mathrm{w}}+F+\Gamma_s ,
```

with $`B_{\mathrm{w}}`$ in Hz and the noise figure $`F`$ of the receiver in dB. The
rule of [Section 5](#data-rate) assumes that $`\Gamma_s`$ falls by 2.5 dB with each SF,
from −7.5 dB at SF7 to −15 dB at SF10. It works with the measured SNR and needs
neither $`F`$ nor the transmit power. A strong link should use a low SF to save
airtime, and a weak link needs a high one.

Two properties shape a network with one radio. The SX1262 receives one SF at a time,
while a concentrator receives several. The Gateway must therefore know the SF of each
packet before it arrives. A transmit-time limit, the duty cycle, applies to each
transmitter: at 1 % a radio may send 36 s in an hour. A Gateway that sends control
packets for many Clients reaches this limit first.

### Related work

**One radio at the gateway.** Ngo et al. [13] run a TDMA network with one SX1278 and
three nodes. An authenticated beacon starts the frame, every node has a fixed slot,
and the measured delivery was 96.93 to 98.77 %. Coutinho et al. [14] reserve
superframe slots by address. Their packet forwarder sets SF and power from the stored
SNR and the number of lost packets, and sends the new values in an acknowledgment
after a configured number of packets. This is the closest work to our SF rule. Piyare
et al. [15] wake the nodes with a second, short-range radio at a cluster head. The
gateway asks for the data of one node or of a cluster, and the nodes of a cluster send
in the order of their numbers. Prapas et al. [30] extend this in a simulation: a node
without data says so, and the nodes after it send one slot earlier. This is the
closest single-radio work to our use of demand. Zhong and Nie [16] confirm each uplink of eight
nodes with one SX1278, and Bine and Aylon [17] compare a gateway with one SX1262 to
one with two channels and lose 15 to 20 % of the packets of 20 devices without a
schedule. None of these designs ranks the nodes by the age of their data or knows the
demand before the frame starts.

**Beacons, slots and group acknowledgments.** The low-latency mode of IEEE 802.15.4e
[29] has the frame that is closest to ours. In a star network each node has a time
slot, and the beacon holds one bit for each slot of the previous superframe. A node
whose packet failed gets a slot for the repeat. The slots are assigned in a
configuration phase. In LoRaWAN Class B [34] the gateways send a beacon every 128 s,
and the devices open receive slots at known times after it. These slots carry
downlinks and do not schedule the uplinks. DG-LoRa [31] sends a beacon, lets the
devices transmit with ALOHA, and answers with group acknowledgments that list the
addresses, one group for each SF. In RS-LoRa [32] the gateway announces the
allowed SFs and transmit powers of each channel, and the node picks its own
parameters and time. TREMA [33] probes the traffic and switches a LoRaWAN between
ALOHA and synchronized access. Polonelli et al. [35] measured slotted ALOHA on
LoRaWAN, which needs a common clock but no slot table, and collisions remain.

**Slots from reported demand.** Hashim et al. [36] simulate 30 nodes and one gateway.
Each node sends its event state with its data. At the start of a frame the gateway ranks
the nodes by event state and distance and sends the slot map of the next frame in a
beacon. The other nodes share the remaining slots in turn. This is the closest work to
our schedule. It uses neither the age of the data nor the time of the next sample. We
found no wait bound, no acknowledgment and no transmit-time limit for the gateway in
the text.

**Scheduled LoRa with a concentrator.** TS-LoRa [9] computes slots from
addresses. FREE [11] plans SFs and slots for bulk uploads and acknowledges them
with a bitmap. LoRaHART [8] schedules known periodic traffic with a multicast
bitmap and repeats at the next SF. RTPL [26] uses earliest deadline first. ATS-LoRa
[19] adapts the frame size to an airtime rule. LA-EXP [18] serves the group with
the largest probability of a waiting event report. Liu et al. [21] synchronize 20
nodes with beacons on a separate LoRa channel and compute the allocation. DSME was
also tried over LoRa [12].

**Scheduling for age.** The age of information is the time since the newest
received sample was generated [4]. Kadota et al. [2] derived Max-Weight rules that
rank sources by the expected decrease of the squared age, and extended them to
random arrivals [3]. When the scheduler does not see the arrivals, it can learn
from polls, as in WiFresh [6] and in the Wi-Fi network of Balci et al. [5]. Liu et al.
[37] solve this case for an uplink in which the access point does not see the arrivals.
Their Max-Weight policy ranks a node by its weight, its probability of success and the
expected drop of its age. [Section 5](#who-gets-a-slot) compares it with ours. Report
rates from visits are known from web crawling [24]. Over LoRa, Yavascan et al.
[22] adapt threshold ALOHA to a duty limit. Metin et al. [25] built this scheme and
measured fresher data when the gateway sends no feedback ([Section
9](#9-discussion)). Our index is a heuristic of this family. We do not claim that it
is optimal.

**Industrial use.** Haxhibeqiri et al. [23] measured LoRa coverage in an
industrial hall. Tamang et al. [27] ran LoRaWAN in a building with machinery and
lost 3.66 % of the uplinks because the gateway was transmitting. This is the
half-duplex cost that a schedule avoids. Todoli-Ferrandis et al. [28] study
industrial polling over LoRaWAN.

## 4. System model

### Network and frame

One Gateway serves $`N\le128`$ registered Clients on one channel. Frames of
$`T_{\mathrm{f}}=15`$ s are numbered $`k`$ within a Gateway session.

![One Gateway with one radio, up to 128 Clients, and two packet types](figures/adaptive-architecture.svg)

**Figure 1.** Structure of the network.

Only two packets exist. Figure 2 shows their fields.

![Fields of the Beacon and of the DATA packet](figures/adaptive-packets.svg)

**Figure 2.** The packets of wire v8.

The Beacon goes out at SF9. It holds $`n`$ slot entries of 2 B, one
acknowledgment bit for each of the $`m`$ slots of the frame that it acknowledges,
and $`e`$ echoes of 9 B for Clients that have just started ([Section
6](#6-delivery-and-security)). Its size in bytes is

```math
B(n,m,e)=115+2n+\lceil m/8\rceil+9e\le237,\qquad n\le32 .\qquad(1)
```

A DATA packet with $`L`$ bytes of payload has $`49+L`$ bytes. It is sent in the
slot and at the SF that the Beacon gave, SF7 to SF10. A set of slots
$`\mathcal{S}`$ is allowed when the whole calendar fits:

```math
T_{\mathrm{cal}}(\mathcal{S})=T_{\mathrm{B}}(n,m,e)+\sum_{i\in\mathcal{S}}\tau_i+T_0\le T_{\mathrm{f}},
\qquad \tau_i=T_{\mathrm{D}}(s_i,L_i)+140\ \mathrm{ms}.\qquad(2)
```

$`T_{\mathrm{B}}=T_{\mathrm{air}}(B,9)`$ and
$`T_{\mathrm{D}}(s,L)=T_{\mathrm{air}}(49+L,s)`$ are the airtimes of the two packets at
$`B_{\mathrm{w}}=125`$ kHz ([Section 3](#the-lora-link)). The 140 ms
cover the launch window, decryption, the hand-over to the application and the change
of the radio settings.
$`T_0=1020`$ ms holds the 60 ms launch window of the Beacon, 340 ms for the
Clients to check the signature, 400 ms at the end and 220 ms to sign the next Beacon. The
time budgets are taken from the firmware and are NOT MEASURED on a board.

![One frame of the earlier format with 3 Clients and one of wire v8 with 28 Clients, to scale](figures/adaptive-frame.svg)

**Figure 3.** One frame of 15 s to scale, in the earlier format and in wire v8.

A lost DATA packet is not repeated in the same frame. The Client keeps the record
until a Beacon acknowledges it, and the Gateway gives it a slot in a later frame,
in most cases the next one.

### Capacity

Table 1 follows from (1) and (2) with 32 B of payload (`ANALYTICAL`,
[`model_beacon_frame.py`](../../tools/model_beacon_frame.py)).

| | SF7 | SF8 | SF9 | SF10 |
|---|---:|---:|---:|---:|
| DATA airtime, ms | 143.6 | 256.5 | 472.1 | 862.2 |
| Slot, ms | 283.6 | 396.5 | 612.1 | 1,002.2 |
| Clients in a frame, wire v8 | 32 | 32 | 21 | 13 |
| Clients in a frame, earlier format | 3 | 2 | 2 | 1 |

**Table 1.** Slots and capacity of one frame.

A frame with 28 Clients (11, 9, 5 and 3 at SF7 to SF10) needs 14.677 s. Its
Beacon has 175 B and takes 902 ms, or 32 ms for each Client. The earlier format
used 3.713 s of Gateway airtime for three Clients.

A network is overloaded when there are not enough slots for the samples. With the mean
reporting period $`T_i`$ and the share $`\rho_i`$ of slots that deliver, two
conditions are necessary to avoid that. They do not promise that the slots of each
frame fit or that the age is low:

```math
\sum_{i=1}^{N}\frac{\tau_i}{\rho_iT_i}\le\frac{f\,(T_{\mathrm{f}}-T_{\mathrm{B}}-T_0)}{T_{\mathrm{f}}},\qquad
\sum_{i=1}^{N}\frac{1}{\rho_iT_i}\le\frac{32f}{T_{\mathrm{f}}} .\qquad(3)
```

$`f`$ is the share of the 15 s grid on which a Beacon is sent. It is 1 without a
transmit-time limit. At 1 % the Gateway can send a Beacon with 32 slots every 105 s,
so $`f=1/7`$. In the long run that is 34.3 Beacons and 1,097 slots in an hour, while
the earlier format reached about 27. A single hour can hold 35 of these Beacons.

### Objective

$`\Delta_i(t)`$ is the time since the newest accepted sample of Client $`i`$ was
taken. The objective is the mean normalized age, called age below:

```math
J=\frac{1}{N}\sum_{i=1}^{N}\frac{1}{\lvert\mathcal{T}_i\rvert}\int_{\mathcal{T}_i}\frac{\Delta_i(t)}{T_i}\,\mathrm{d}t .\qquad(4)
```

$`\mathcal{T}_i`$ is the time in which Client $`i`$ has power, because a Client
without power has no data to deliver. At power-on its age starts again from zero.
A second measure without this reset is given in [Section 8](#8-results) and in the
[archived results](EXPERIMENTS.md).

For a periodic source whose samples all arrive after a mean delay $`d_i`$, the
age is

```math
J_i=\tfrac12+d_i/T_i .\qquad(5)
```

In this steady state no schedule can bring the age below 0.5. In the study the age also
starts from zero at power-on, so a mean over short periods with power can be lower.
An improvement
factor close to this floor says little, so the tables give the ages as well.

## 5. Adaptive schedule

Algorithm 1 runs in the Gateway before each Beacon. [Source of the
algorithms](figures/adaptive-algorithm.tex)

<img src="figures/adaptive-algorithm-gateway.png" alt="Algorithm 1. Space the Beacons, rank the Clients, fill the frame, send the Beacon and learn from each slot." width="620">

| Symbol | Meaning |
|---|---|
| $`k`$, $`k_{\mathrm{next}}`$ | Frame number, and the first frame that the transmit-time limit allows. |
| $`\eta_i`$ | Frame in which the next sample of Client $`i`$ is due, as announced. |
| $`p_i`$, $`w_i`$ | Frame of the last poll, and sent frames since then. |
| $`\hat\lambda_i`$, $`q_i`$ | Learned samples per frame, and probability that a sample waits. |
| $`d_i`$ | Share of answered polls (moving average, weight 1/8). A poll without an answer counts only if a sample was due. |
| $`A_i`$, $`z_i`$ | Frames since the Gateway received the last accepted sample, and estimated age in frames of the waiting sample. |
| $`W`$ | Sent frames of one pass through all Clients with every slot at SF10. |
| $`s_i`$, $`\mathcal{S}_k`$, $`\mathcal{E}`$ | SF of the next slot, slot table, tag echoes. |

### Who gets a slot

A periodic Client writes into each DATA packet how many frames remain until its
next sample is ready. One byte is enough: 1 means that the sample is ready before
the next Beacon, 255 means at least 255 grid intervals, and 0 means unknown.
For hints 1 through 254 the Gateway knows $`q_i\in\{0,1\}`$. For hints 0 and 255 it
assumes random reports at the learned rate, $`q_i=1-e^{-\hat\lambda_i(k-p_i)}`$.
The rate comes from the record numbers, so lost records count as well. It is a moving
average of record numbers per frame. After a backlog or with random reports it can be far
above the report rate.

The index

```math
I_i=\sqrt{\hat\lambda_i}\,q_i\,d_i\,(A_i^2-z_i^2)\qquad(6)
```

follows the Max-Weight idea [2], [3]: the squared age before minus the squared age
after the poll, times the probability of success. The square root of the rate is
a compromise. Weight $`\hat\lambda_i`$ would follow (4) more closely but makes
slow Clients wait longer in seconds. It was chosen on development seeds.

The policy of Liu et al. [37] is the closest index. It also multiplies the probability
of success by an expected drop of the age, and it keeps a belief about samples that the
access point cannot see. Four things differ. Their arrival rates and success
probabilities are known, while $`\hat\lambda_i`$ and $`d_i`$ are learned. Their nodes do
not report arrivals, while the hint $`\eta_i`$ replaces the belief for periodic Clients.
Their drop is linear in the age, and (6) uses squares and the root of the rate. They
serve one node in each time slot, while a frame here holds up to 32 Clients with slots
of different length. They derive bounds on the age of their policy. We have none for
(6), only a bound on the wait. Their policy was not run in our study.

The Gateway fills the frame in this order:

1. Clients that have waited more than $`W`$ sent frames, the longest wait first.
2. Probes of silent Clients. A Client is silent after two unanswered polls and two
   samples that should have come. It gets a slot when the time since its last poll
   reaches 15 % of its silence, so the probes become rare while it is off and are
   frequent after a short loss.
3. Clients with a positive index, the largest first.
4. All others, including silent Clients whose probe is not due, the longest wait first. They fill slots that would stay empty, at
   a cost of 2 B in the Beacon for each.

Authenticated DATA counts as an answer even if the application refuses its record.
Only an accepted record or a recognized repeat sets the ACK bit. After a refusal the
Client is due in the next frame. The first DUPLICATE of that refused record updates the
rate and the receipt frame.

A Client that does not fit is skipped and the next one is tried. The fourth step
matters for the age. A Client sends the record at the head of its queue when its slot
starts, also one that was not ready at the Beacon. Clients with a waiting sample
go first and the others last, so many samples leave in the frame in which they
were taken.

![Example of slot tables in Rotation and Adaptive Mode with eight Clients](figures/adaptive-slots.svg)

**Figure 4.** Example of the two modes. Rotation Mode uses the same packets and
the same SF rule but takes the Clients in registry order. It is the baseline for
the selection.

### Bound on the wait

**Proposition.** Let a slot at SF10 with the largest payload limit be the longest
slot, let $`c`$ such slots fit a frame together with the largest acknowledgment
field and one tag echo, and let $`W=\lceil N/c\rceil`$. In a Gateway session with $`N`$ registered
Clients, every Client gets a slot at least once in $`2W`$ sent frames.

*Proof.* A Client that has waited $`W+1`$ sent frames is in the first group, which
is ordered by falling wait. Clients that join the group later stand behind it, so
at most $`N-1`$ Clients are ahead of it. Any $`c`$ Clients fit a frame, so each
sent frame serves at least the first $`c`$ of the group. The Client is therefore
served not later than in the $`\lceil N/c\rceil`$-th frame of the group, which is
frame $`W+\lceil N/c\rceil=2W`$ of its wait. ∎

With 32 B, $`c=13`$, and 128 Clients give $`2W=20`$ sent frames. The time follows from
the spacing of the frames. Without a transmit-time limit it is 5 min when every frame
is sent. At 1 % the spacing in (7) is 105 s after a Beacon with 32 slots and no echo,
which gives 35 min, and 135 s after the largest Beacon of 237 B and 1.168 s, which gives
45 min. The airtime account can defer a Beacon further, so under a limit the bound is
proven in sent frames and not in seconds. It covers slots and not deliveries. It does
not use the estimates.

### Spacing of the Beacons

Under a transmit-time limit the earlier Gateway sent until its account was empty
and was then silent for up to 51 minutes of the hour (`MODEL`). Algorithm 1 sends
the next Beacon after

```math
\Delta k=\left\lceil\frac{T_{\mathrm{B}}\,T_{\mathrm{win}}}{(A_{\max}-T_{\mathrm{wd}})\,T_{\mathrm{f}}}\right\rceil\qquad(7)
```

frames. $`A_{\max}`$ is the allowed airtime in the window $`T_{\mathrm{win}}`$,
36 s in one hour at 1 %, and $`T_{\mathrm{wd}}=2`$ s is the reserve for the
transmit watchdog. The airtime account of the firmware still checks every packet.

### Data rate

The Gateway chooses the SF of every slot with Algorithm 3.

<img src="figures/adaptive-algorithm-adr.png" alt="Algorithm 3. Smooth the SNR, correct the thresholds from unanswered polls and choose the lowest SF that the corrected SNR allows." width="620">

$`\bar y_i`$ is the mean SNR of received DATA with weight $`\alpha=0.25`$,
$`\Gamma_\sigma`$ the assumed threshold of SF $`\sigma`$ (−7.5, −10, −12.5 and
−15 dB for SF7 to SF10), $`h=1.5`$ dB a margin before a lower SF, and $`b_i`$ the
correction, limited by $`b_{\min}=-4`$ dB and $`b_{\max}=8`$ dB. Each received packet lowers
$`b_i`$ by $`\delta^{-}=0.05`$ dB. Unanswered polls
raise it when a sample was due and the next DATA has the same boot number.
That number rules out a reboot. Either the Beacon or the DATA may have
been lost.

The steps set a target for the rate of unanswered due polls, as in outer-loop link
adaptation [38] and power control [20]. In the idealized balance without clipping or long runs, with miss probability $`\epsilon`$ the correction stands still when
$`\epsilon\delta^{+}=(1-\epsilon)\delta^{-}`$. In a full frame
$`\delta^{+}=0.1`$ dB gives $`\epsilon=1/3`$, because one SF more costs about 1.8
times the airtime and would take slots from others. In a frame that had room for
every Client with a due sample $`\delta^{+}=0.45`$ dB gives $`\epsilon=0.1`$. A run
of more than two counts as two, so an outage moves the thresholds little and a Client
whose link weakens for good still leaves a too low SF. During the
outage the SF rises by one step for every two misses, and every third probe of a
silent Client uses SF10.

## 6. Delivery and security

<img src="figures/adaptive-algorithm-client.png" alt="Algorithm 2. Check the Beacon, read the acknowledgment, wait for the slot, encrypt the record at the head of the queue and send it." width="620">

A record stays in the queue of the Client until a Beacon acknowledges it. The
Gateway sets the bit only after its application has accepted the record or has
recognized a repeat. If the acknowledgment is lost, the Client sends the record
again and the Gateway discards the copy. A record can therefore be delivered
late but is not lost by the link, as long as the queue has room. This describes the
first-in, first-out queue of record delivery, the default of the stock firmware. With
delivery off the Client holds one pending sample and refuses a new one until it is
acknowledged or found too large for the announced payload limit. The newest-record queue
of [Section 7](#7-experimental-design) needs an application with its own `FirmwareRuntime`
and a `LATEST_VALUE` queue.

- **Beacon.** An ECDSA P-256 signature covers the generation, the session
  number, the header and the body. A Client accepts a Beacon only if its session
  is not older than one that it has confirmed, and if it fits the 15 s grid. The
  first Beacon after a start only sets the time reference.
- **DATA.** AES-128-CCM with a key derived from the Client key, the generation,
  the session and a boot number. Header, slot, SF and length are authenticated.
- **Boot number.** The Client counts it up and stores it in flash before the first
  transmission after a reset, and counts it up again when it loses the time
  reference. The pair of boot number and frame number is the CCM nonce and never
  repeats. The Gateway refuses a lower boot number.
- **First contact.** A new boot is confirmed when the Beacon repeats the first
  8 B of the tag that the Client sent. Before that an acknowledgment bit alone
  does not remove a record, because old Beacons could be replayed. Until the
  confirmation the Client pauses longer after each attempt.

The format gives up one property of the earlier one: a Client sends its first
DATA of a boot without proof that a live Gateway is present. A replayed Beacon can
therefore trigger transmissions, which the pauses limit. [Threat
model](../en/THREAT_MODEL.md)

## 7. Experimental design

The study ran five times, each time with 40 unused seeds and from a clean commit. The
[plan](../../tools/v8_study.py) was committed before each run. This report uses the fifth
run, commit `3bcaf78`, with 13,760 `MODEL` rows. The results of the earlier runs were known
when a later plan was written.

| Run | Commit, seeds | What was found afterwards |
|---|---|---|
| [1](../../logs/test/iteration-089-wire-v8-first-report.txt) | `8554b9e`, 9100 to 9139 | The finished firmware had other time budgets, counted the age from reception and kept room for a tag echo. |
| [2](../../logs/test/iteration-089-wire-v8-report.txt) | `658f3eb`, 9200 to 9239 | Fixed TDMA waited for a Beacon before every DATA frame. Only one wire-v7 mode was compared. Refused samples got no number. The SF correction could fall too low. |
| [3](../../logs/test/iteration-089-wire-v8-v3-report.txt) | `b3594a3`, 9300 to 9339 | ALOHA sent without power and waited up to a full period. Fixed TDMA skipped its first slot after a sync. The SF rule ignored long runs of losses. |
| [4](../../logs/test/iteration-089-wire-v8-v4-report.txt) | `2c4a563`, 9400 to 9439 | Only the delay of ALOHA had been tuned and not its SF. The SF of the fixed calendar was not its best one. |
| [5](../../logs/test/iteration-089-wire-v8-v5-report.txt) | `3bcaf78`, 9500 to 9539 | This report. |

After the first run no scenario was added or removed and no margin changed. Four scenarios
now number refused samples. `H1` became stricter with a second mode, and the corrected
baselines became stronger. The SF rule was changed before runs 3 and 4 with test seeds that
are in no run. For run 5 only the settings of the baselines changed.

Three choices were made shortly before the first run. After runs with development seeds the
correction of the thresholds was counted for `H5` only in the two scenarios with wrong
thresholds. This choice favors the design: over all 26 scenarios the correction makes the
data slightly older, and this part of `H5` would fail ([Table 6](#rq3-parts)). The ablation
arm with the wire-v7 SF rule, which cannot work without Requests, was replaced. The drift of
the links was lowered from 2 to 0.5 dB per square root of an hour, and the reason is not
recorded. We checked its effect after the fifth run with 40 other seeds, 101 to 140,
and with baselines tuned for each drift. In seconds ALOHA was 1.23 [1.14, 1.32] times as old
at 0.5 dB and 0.90 [0.89, 0.93] times at 2 dB, so the lower drift favors the design there. In
the normalized age the effect is not clear: ALOHA had 0.82 [0.71, 0.95] and 0.71 [0.67, 0.77]
times the age. For the calendar it is not clear in either measure: 0.79 [0.71, 0.89] and 0.83
[0.80, 0.86] times the age, and in seconds 0.97 [0.92, 1.03] and 0.92 [0.90, 0.94] times. [Rows](../../logs/test/iteration-089-wire-v8-v5-drift.csv)

- **Clients.** 16, 64 or 128. A Client reports every 60 s with probability 0.2
  and every 900 s otherwise, periodically with a random phase, 32 B each. One
  scenario has random (Poisson) reports, one has periods from 60 to 3,600 s.
- **Links.** Each Client starts 3 dB above the threshold of SF7, SF8, SF9 or SF10
  with probability 0.4, 0.3, 0.2 and 0.1. In the weak scenarios half of them start
  at SF7 and half at SF10. A packet is decoded by a logistic curve around the
  threshold, with 1 dB of random fading in each frame. The curve is not fitted to
  measured links.
- **Disturbance.** In the scenarios "all on" every Client has power all the time.
  In all others half of the Clients belong to 3, 8 or 12 groups. A group has power
  for 10 h and none for 14 h in the mean, and each link is blocked by 25 dB for
  15 min about every four hours. Single
  scenarios add Gateway restarts, loss bursts or links that drift by 0.5 dB per
  square root of an hour.
- **Limits.** No transmit-time limit, or 1 % in each hour for the Gateway and for
  every Client.
- **Queue.** In 22 scenarios the Client keeps only its newest record. The stock firmware
  does not use this queue ([Section 6](#6-delivery-and-security)). In the four scenarios
  "queue of 8" it keeps the oldest eight records, as the stock firmware does by default.
  No scenario models the stock firmware with delivery off.
- **Length.** 72 h, at 1 % 168 h. The first fifth is not counted.

| Design | Slots | SF | Acknowledgment |
|---|---:|---:|---:|
| Adaptive Mode | Section 5 | Algorithm 3 | In the next Beacon |
| Rotation Mode | Registry order, same packets | Algorithm 3 | In the next Beacon |
| Fixed TDMA | Clients use a preconfigured slot calendar and a valid time reference, from the first sync on and also between sync Beacons. | For each Client the lowest SF with 3 dB of margin on the true link at the start, plus 0, 1 or 2 steps up to SF10. Not changed. | None, each sample is sent once |
| ALOHA | None. Each sample is sent once after a random delay up to a bound, and only while the Client has power. | One for all Clients, SF9 or SF10 | None |
| Wire v7 | Rotation or Freshness selection, with Request, Grant, four bitmaps and repeats in the frame | Rule of the earlier firmware | In the frame |

Fixed TDMA knows the links at the start. Its Beacon carries timing only.
A Client with an airtime limit pauses if it misses an expected sync. A gated
control in the six 1 % scenarios requires the Beacon for each DATA frame.
Neither fixed arm supports dynamic joining, acknowledgment or retransmission.

**Settings of the baselines.** ALOHA and the calendar have their best setting in each of the
26 scenarios. For ALOHA we swept SF7 to SF10 with delay bounds of 0, 2, 5, 10, 20, 30 and
60 s, for the calendar 0, 1 and 2 SF steps. The setting with the smallest geometric mean of
the age over the test seeds 61 to 65 was taken. The gated calendar has the steps of the
free-running one. Adaptive Mode has one setting for all scenarios, so this comparison
favors the baselines: a real network would have to know its scenario beforehand. Five seeds
are few where the age spreads widely, above all with drifting links, and another setting can
be better there. [All swept values](../../logs/test/iteration-089-wire-v8-v5-selection.csv)
The settings of the fourth run stay as references outside the hypotheses, `aloha-sf10` with
the largest SF that any Client needs and 20 s, and `fixed-tdma-base` without an extra step.

Every design gets the same samples, power and links in a seed. The random draw of the
channel depends on the seed, the Client, the frame and the type of packet, so two designs
that use the same frame and SF for a Client see the same channel. They often use
different frames, so the pairs remove only a part of the variance, and
the seed is the unit of the analysis: 40 pairs, seeds 9500 to 9539. The test is a
paired t test on the logarithm of the age ratio, one-sided in the stated
direction, with a Holm adjustment within each hypothesis at 0.05. Intervals are
two-sided 95 % intervals. A hypothesis is supported only if every comparison
passes. By the plan it is refuted if one interval lies wholly on the opposite side of the
margin. Otherwise we call it partial.

| | Hypothesis |
|---|---|
| `H1` | Adaptive Mode is younger than both wire-v7 modes in all 26 scenarios. Holm covers 52 comparisons. |
| `H2` | It is younger than the tuned fixed TDMA in all 21 scenarios with 64 or 128 Clients. |
| `H3` | It is younger than the tuned ALOHA in all 26 scenarios. |
| `H4` | With 16 Clients it is at most 2 % older than fixed TDMA. |
| `H5` | Removing the announced sample time, the spacing of the Beacons or the correction of the thresholds makes the data older, pooled over all 26, the six duty-limit cells, and the two threshold-error cells, respectively. All-cell pools are also reported. |
| `H6` | SNR thresholds that are wrong by 4 dB in either direction raise the age by less than 5 %. |

## 8. Results

| | Verdict | Comparisons that passed |
|---|---|---|
| `H1` | Supported | 52 of 52. Both lower bounds reach 3 in 20 scenarios. |
| `H2` | Refuted | 16 of 21. The free-running calendar is younger in all four 1 % comparisons. With drifting links the result is inconclusive. |
| `H3` | Refuted | 21 of 26. ALOHA is younger in four of the six 1 % scenarios, 0.86 to 0.99. With drifting links the result is inconclusive. |
| `H4` | Refuted | 3 of 5. The two fixed-calendar ratios at 1 % are 0.89 and 0.80. |
| `H5` | Supported | 3 of 3 in the specified subsets. |
| `H6` | Supported | 2 of 2. |

**Table 2.** Verdicts of the fifth run. [Full report](../../logs/test/iteration-089-wire-v8-v5-report.txt) ·
[Run rows](../../logs/test/iteration-089-wire-v8-v5-runs.csv.gz)

![Mean age of four designs in 15 scenarios](figures/adaptive-results.svg)

**Figure 5.** Mean age with the newest record only.

### RQ2. Age

| Clients, scenario | Adaptive | Fixed TDMA | ALOHA | Younger wire v7 | Younger wire v7 / Adaptive | Fixed TDMA / Adaptive | Rotation, wire v8 / Adaptive |
|---|---:|---:|---:|---:|---:|---:|---:|
| 16, all on | 0.536 | 0.543 | 0.656 | 0.776 | 1.43 [1.35, 1.50] | 1.01 [1.01, 1.02] | 1.02 [1.01, 1.02] |
| 64, all on | 0.543 | 0.631 | 0.882 | 1.46 | 2.64 [2.50, 2.79] | 1.16 [1.15, 1.17] | 1.11 [1.11, 1.12] |
| 128, all on | 0.553 | 0.698 | 1.24 | 2.49 | 4.47 [4.28, 4.66] | 1.26 [1.25, 1.27] | 1.29 [1.27, 1.30] |
| 16, on and off | 0.764 | 0.802 | 0.877 | 1.22 | 1.57 [1.50, 1.64] | 1.05 [1.05, 1.06] | 1.01 [1.01, 1.02] |
| 64, on and off | 0.783 | 0.897 | 1.06 | 2.59 | 3.25 [3.10, 3.41] | 1.14 [1.14, 1.15] | 1.09 [1.09, 1.10] |
| 128, on and off | 0.805 | 0.967 | 1.28 | 4.19 | 5.15 [4.94, 5.36] | 1.20 [1.20, 1.21] | 1.20 [1.20, 1.21] |
| 16, weak links | 0.775 | 0.819 | 0.883 | 1.73 | 2.16 [2.03, 2.30] | 1.06 [1.05, 1.07] | 1.01 [1.01, 1.02] |
| 64, weak links | 0.807 | 0.930 | 1.17 | 4.68 | 5.65 [5.32, 6.00] | 1.15 [1.14, 1.16] | 1.12 [1.12, 1.13] |
| 128, weak links | 0.876 | 1.04 | 1.56 | 8.60 | 9.66 [9.28, 10.06] | 1.18 [1.17, 1.20] | 1.23 [1.23, 1.24] |
| 16, 1 %, all on | 0.749 | 0.597 | 0.647 | 9.28 | 11.7 [10.8, 12.7] | 0.80 [0.78, 0.83] | 1.01 [1.00, 1.01] |
| 64, 1 %, all on | 0.796 | 0.655 | 0.881 | 27.1 | 33.4 [32.0, 34.7] | 0.83 [0.81, 0.84] | 1.53 [1.51, 1.55] |
| 128, 1 %, all on | 1.08 | 0.717 | 1.24 | 51.6 | 47.6 [46.9, 48.3] | 0.67 [0.64, 0.69] | 1.78 [1.75, 1.81] |
| 16, 1 %, on and off | 1.38 | 1.23 | 1.31 | 11.5 | 8.04 [7.65, 8.46] | 0.89 [0.88, 0.91] | 1.00 [1.00, 1.01] |
| 64, 1 %, on and off | 1.46 | 1.26 | 1.43 | 32.6 | 22.0 [21.1, 22.9] | 0.86 [0.85, 0.87] | 1.32 [1.31, 1.33] |
| 128, 1 %, on and off | 1.93 | 1.32 | 1.65 | 55.2 | 28.6 [28.0, 29.2] | 0.69 [0.67, 0.70] | 1.42 [1.40, 1.44] |
| 64, random reports | 1.37 | 1.41 | 1.55 | 3.05 | 2.20 [2.12, 2.29] | 1.03 [1.03, 1.04] | 1.02 [1.02, 1.02] |
| 64, periods 60 to 3,600 s | 0.768 | 0.877 | 1.01 | 2.45 | 3.17 [3.06, 3.28] | 1.14 [1.14, 1.15] | 1.09 [1.09, 1.09] |
| 64, all on, queue of 8 | 0.553 | 0.632 | 0.882 | 13.6 | 23.4 [21.3, 25.7] | 1.14 [1.13, 1.15] | 1.37 [1.30, 1.45] |
| 128, all on, queue of 8 | 0.566 | 2.46 | 1.24 | 29.9 | 51.6 [48.5, 54.9] | 4.31 [4.14, 4.49] | 4.73 [4.52, 4.95] |
| 64, on and off, queue of 8 | 0.820 | 0.904 | 1.06 | 22.3 | 26.5 [25.0, 28.1] | 1.10 [1.10, 1.11] | 1.41 [1.35, 1.48] |
| 128, on and off, queue of 8 | 0.851 | 2.73 | 1.28 | 45.6 | 53.1 [51.5, 54.8] | 3.18 [3.09, 3.27] | 3.91 [3.78, 4.05] |
| 64, Gateway restarts | 0.785 | 0.896 | 1.06 | 2.38 | 3.00 [2.87, 3.13] | 1.14 [1.13, 1.15] | 1.09 [1.09, 1.10] |
| 64, loss bursts | 0.809 | 0.964 | 1.19 | 3.49 | 4.23 [4.00, 4.47] | 1.19 [1.18, 1.20] | 1.12 [1.11, 1.12] |
| 64, drifting links | 1.83 | 1.33 | 1.48 | 7.20 | 4.51 [4.10, 4.97] | 0.93 [0.82, 1.04] | 1.03 [1.01, 1.06] |
| 64, weak links, thresholds 4 dB too low | 0.807 | 0.930 | 1.17 | 4.68 | 5.65 [5.32, 6.00] | 1.15 [1.14, 1.16] | 1.12 [1.11, 1.12] |
| 64, weak links, thresholds 4 dB too high | 0.809 | 0.930 | 1.17 | 4.68 | 5.64 [5.31, 5.98] | 1.15 [1.14, 1.16] | 1.14 [1.13, 1.15] |

**Table 3.** Mean normalized age, and geometric mean of the ratio of two designs
in a seed with its 95 % interval. A ratio above 1 means that Adaptive Mode is
younger. The last column was not a hypothesis.

**Against wire v7.** The younger of its two modes is 1.43 to 2.16 times as old as
Adaptive Mode with 16 Clients and no transmit-time limit, and 2.20 to 9.66 times
with 64 or 128 Clients and the newest-record queue without a limit. At 1 % the
factor is 8.04 to 47.6. With an eight-record queue it is 23.4 to 53.1. Wire v7
delivers queued records more slowly. In the 16-Client all-on cell without a limit,
Adaptive Mode reaches 0.536, close to the periodic steady-state floor of 0.5. In seconds the factor is smaller,
because the normalized age counts fast Clients more. With 64 Clients that go on and
off the mean age falls from 871 to 431 s.

**Against fixed TDMA without a transmit-time limit.** The fixed calendar is 1.01 to
1.26 times as old with the newest-record queue, although it knows the links and has a
shorter Beacon. Adaptive Mode can repeat lost records and typically gives priority to
Clients expected to have a sample. The difference is small with 16 Clients and with random
reports, which cannot be announced. A part of the gain does not come from the choice of the
Clients: Rotation Mode with fixed SFs is also younger than the calendar in most of these
scenarios ([RQ3](#rq3-parts)). With a queue of eight records and 128 Clients the calendar
needs more than one frame for all Clients, and one slot in each round is less than the fast
Clients need. It is then 3.18 and 4.31 times as old.

**Against fixed TDMA at 1 %.** Here the fixed calendar wins in all six scenarios, with
0.80 and 0.89 times the age for 16 Clients and 0.67 to 0.86 times for 64 and 128. Its
Clients know their slots beforehand and use them also in the frames without a Beacon.
In Adaptive Mode a frame without a Beacon has no slot table, so it carries no DATA.
The gated control is the same calendar with DATA only in frames with a Beacon:

| Clients, scenario | Adaptive | Fixed TDMA | Fixed TDMA, Beacon-gated | Fixed TDMA / Adaptive | Beacon-gated / Adaptive |
|---|---:|---:|---:|---:|---:|
| 16, 1 %, all on | 0.749 | 0.597 | 0.726 | 0.802 [0.778, 0.826] | 0.973 [0.961, 0.984] |
| 64, 1 %, all on | 0.796 | 0.655 | 1.08 | 0.826 [0.810, 0.842] | 1.359 [1.340, 1.378] |
| 128, 1 %, all on | 1.08 | 0.717 | 1.45 | 0.668 [0.644, 0.693] | 1.347 [1.320, 1.375] |
| 16, 1 %, on and off | 1.38 | 1.23 | 1.36 | 0.895 [0.884, 0.905] | 0.985 [0.980, 0.991] |
| 64, 1 %, on and off | 1.46 | 1.26 | 1.70 | 0.861 [0.853, 0.870] | 1.166 [1.155, 1.178] |
| 128, 1 %, on and off | 1.93 | 1.32 | 2.09 | 0.689 [0.673, 0.705] | 1.088 [1.071, 1.106] |

With 64 and 128 Clients the gated calendar is older than Adaptive Mode, so the advantage
of the calendar comes from the slots between the Beacons. With 16 Clients these slots
explain most of it, but the gated calendar is still 1.5 and 2.7 % younger. That
it knows the SFs is only a part of the reason. Against Adaptive Mode with the same fixed
SFs its ratio is 0.990 [0.985, 0.995] and 0.988 [0.976, 0.999]. The study does not
isolate the rest. The calendar also has a shorter Beacon.

**Against ALOHA without a transmit-time limit.** ALOHA is 1.14 to 1.22 times as old with 16
Clients and 1.13 to 2.24 times with 64 or 128, without the drifting links. It loses samples
to collisions, so the factor grows with the number of Clients.

**Against ALOHA at 1 %.** ALOHA is younger in four of the six scenarios: 0.87 times the age
with 16 Clients all on, and 0.96, 0.99 and 0.86 times with 16, 64 and 128 Clients that go on
and off. It is older with 64 and 128 Clients all on, 1.11 and 1.15 times. It also delivers
more samples than Adaptive Mode in all six, 47.2 to 92.0 % against 29.9 to 69.6 %. The price
is the transmit time of the Clients, 2.0 to 3.5 times that of Adaptive Mode, and no
confirmation. In seconds ALOHA is older in all six, 1.11 to 1.92 times, because slow Clients
count more there. A likely reason for the younger data is that a Client of ALOHA needs no
Beacon and has a transmit budget of its own, while Adaptive Mode gives no slot in most frames
at 1 %. The study does not isolate this.

**Drifting links.** Both comparisons are inconclusive in the archived run: ALOHA has 1.05
[0.90, 1.23] times the age of Adaptive Mode and the fixed calendar 0.93 [0.82, 1.04] times.
This cell depends strongly on the seeds. In the extra run of [Section
7](#7-experimental-design) with 40 other seeds both were younger, at 0.82 and 0.79 times the
age, so we claim no advantage here. In seconds ALOHA is older, 1.34 [1.24, 1.44] times, and
the calendar is not clearly different, 0.98 [0.93, 1.03]. Adaptive Mode delivers more samples, 66.6 against
51.5 % with ALOHA and 56.8 % with the calendar. Adaptive Mode is above two periods
in only 5.0 % of the powered time, against 13.7 % with ALOHA, so a few very old values seem
to raise its mean. The calendar has two SF steps of extra margin here, so every
Client sends at SF9 or SF10.

**What the tuning changed.** Table 4 gives the baselines with the settings of the fourth run
and with their best ones. The sweep chose SF9 for ALOHA in 20 of 26 scenarios. This lowers
its age at 1 % by 20 to 29 %, and there it turns four scenarios against Adaptive Mode. With
SF10 and 20 s ALOHA was older in all six. For the calendar 12 scenarios need no extra SF
step, among them all six at 1 %. One or two steps lower its age by 56 % with drifting links,
where it was 2.12 [1.85, 2.43] times as old before, and by 16 % with loss bursts. Elsewhere
the change is at most 6 %.

| Clients, scenario | ALOHA SF, delay bound | ALOHA untuned / Adaptive | ALOHA tuned / Adaptive | Fixed TDMA SF steps | Fixed TDMA untuned / Adaptive | Fixed TDMA tuned / Adaptive |
|---|---:|---:|---:|---:|---:|---:|
| 16, all on | SF9, 10 s | 1.23 [1.20, 1.26] | 1.22 [1.20, 1.25] | 1 | 1.07 [1.07, 1.07] | 1.01 [1.01, 1.02] |
| 64, all on | SF9, 10 s | 2.06 [1.99, 2.14] | 1.62 [1.59, 1.65] | 1 | 1.17 [1.16, 1.17] | 1.16 [1.15, 1.17] |
| 128, all on | SF9, 10 s | 3.64 [3.49, 3.81] | 2.24 [2.18, 2.29] | 0 | 1.26 [1.25, 1.27] | 1.26 [1.25, 1.27] |
| 16, on and off | SF10, 10 s | 1.17 [1.15, 1.18] | 1.15 [1.13, 1.16] | 1 | 1.09 [1.09, 1.10] | 1.05 [1.05, 1.06] |
| 64, on and off | SF9, 10 s | 1.54 [1.51, 1.57] | 1.36 [1.34, 1.37] | 1 | 1.15 [1.15, 1.16] | 1.14 [1.14, 1.15] |
| 128, on and off | SF9, 10 s | 2.12 [2.07, 2.17] | 1.59 [1.57, 1.61] | 0 | 1.20 [1.20, 1.21] | 1.20 [1.20, 1.21] |
| 16, weak links | SF10, 10 s | 1.16 [1.15, 1.18] | 1.14 [1.13, 1.15] | 1 | 1.08 [1.07, 1.09] | 1.06 [1.05, 1.07] |
| 64, weak links | SF10, 10 s | 1.44 [1.42, 1.47] | 1.44 [1.41, 1.47] | 2 | 1.15 [1.14, 1.16] | 1.15 [1.14, 1.16] |
| 128, weak links | SF9, 10 s | 1.80 [1.77, 1.83] | 1.79 [1.77, 1.80] | 0 | 1.18 [1.17, 1.20] | 1.18 [1.17, 1.20] |
| 16, 1 %, all on | SF9, 5 s | 1.14 [1.09, 1.19] | 0.87 [0.84, 0.90] | 0 | 0.80 [0.78, 0.83] | 0.80 [0.78, 0.83] |
| 64, 1 %, all on | SF9, 10 s | 1.53 [1.49, 1.56] | 1.11 [1.09, 1.13] | 0 | 0.83 [0.81, 0.84] | 0.83 [0.81, 0.84] |
| 128, 1 %, all on | SF9, 10 s | 1.63 [1.61, 1.66] | 1.15 [1.13, 1.18] | 0 | 0.67 [0.64, 0.69] | 0.67 [0.64, 0.69] |
| 16, 1 %, on and off | SF9, 5 s | 1.20 [1.16, 1.25] | 0.96 [0.94, 0.98] | 0 | 0.89 [0.88, 0.91] | 0.89 [0.88, 0.91] |
| 64, 1 %, on and off | SF9, 10 s | 1.30 [1.29, 1.31] | 0.99 [0.97, 1.00] | 0 | 0.86 [0.85, 0.87] | 0.86 [0.85, 0.87] |
| 128, 1 %, on and off | SF9, 10 s | 1.16 [1.14, 1.18] | 0.86 [0.84, 0.88] | 0 | 0.69 [0.67, 0.70] | 0.69 [0.67, 0.70] |
| 64, random reports | SF9, 0 s | 1.24 [1.23, 1.26] | 1.13 [1.13, 1.14] | 1 | 1.04 [1.03, 1.04] | 1.03 [1.03, 1.04] |
| 64, periods 60 to 3,600 s | SF9, 0 s | 1.49 [1.47, 1.51] | 1.32 [1.31, 1.33] | 1 | 1.15 [1.15, 1.15] | 1.14 [1.14, 1.15] |
| 64, all on, queue of 8 | SF9, 10 s | 2.03 [1.96, 2.10] | 1.59 [1.56, 1.62] | 1 | 1.15 [1.14, 1.15] | 1.14 [1.13, 1.15] |
| 128, all on, queue of 8 | SF9, 10 s | 3.56 [3.41, 3.72] | 2.18 [2.13, 2.24] | 0 | 4.31 [4.14, 4.49] | 4.31 [4.14, 4.49] |
| 64, on and off, queue of 8 | SF9, 10 s | 1.47 [1.44, 1.50] | 1.30 [1.28, 1.31] | 0 | 1.10 [1.10, 1.11] | 1.10 [1.10, 1.11] |
| 128, on and off, queue of 8 | SF9, 10 s | 2.01 [1.96, 2.06] | 1.51 [1.49, 1.53] | 0 | 3.18 [3.09, 3.27] | 3.18 [3.09, 3.27] |
| 64, Gateway restarts | SF9, 10 s | 1.53 [1.51, 1.56] | 1.35 [1.34, 1.37] | 1 | 1.15 [1.14, 1.15] | 1.14 [1.13, 1.15] |
| 64, loss bursts | SF9, 10 s | 1.53 [1.50, 1.55] | 1.48 [1.46, 1.49] | 1 | 1.42 [1.41, 1.43] | 1.19 [1.18, 1.20] |
| 64, drifting links | SF10, 10 s | 1.04 [0.89, 1.21] | 1.05 [0.90, 1.23] | 2 | 2.12 [1.85, 2.43] | 0.93 [0.82, 1.04] |
| 64, weak links, thresholds 4 dB too low | SF10, 10 s | 1.44 [1.42, 1.47] | 1.44 [1.41, 1.47] | 2 | 1.15 [1.14, 1.16] | 1.15 [1.14, 1.16] |
| 64, weak links, thresholds 4 dB too high | SF10, 10 s | 1.44 [1.42, 1.46] | 1.44 [1.41, 1.46] | 2 | 1.15 [1.14, 1.16] | 1.15 [1.14, 1.16] |

**Table 4.** Baselines with the settings of the fourth run (untuned) and with the best
setting of the sweep (tuned). The hypotheses use the tuned ones.

**Format and schedule.** Rotation Mode on wire v8 has the same packets and SF rule as
Adaptive Mode. Its gap to Adaptive Mode is much smaller than that of wire v7, so most of
the gain over v7 comes from the frame, the spacing of the Beacons and the SF rule. The
schedule adds 0 to 2 % with 16 Clients, because most of them fit in each sent frame.
With 64 or 128 Clients the rotation is 9 to 29 % older when all are on, go on and off or
have weak links, and 32 to 78 % older at 1 %. With a queue of eight records it is 1.37
to 4.73 times as old. With random reports it is 2 % older, and with drifting links 3 %,
1.03 [1.01, 1.06].

**Without the reset at power-on.** The age above starts from zero when a Client gets power.
In the second planned measure it keeps rising through the power loss. With 128 Clients at
1 % that go on and off, Rotation Mode on wire v8 is then younger than Adaptive Mode, 0.977
[0.969, 0.984], and ALOHA stays younger, 0.879 [0.870, 0.888]. With drifting links the fixed
calendar is clearly younger, 0.822 [0.703, 0.961]. It is no longer clearly older with 128
weak links, 0.985 [0.964, 1.005], with random reports, 0.995 [0.983, 1.007], or with 16
Clients without a limit that go on and off, 1.012 [0.988, 1.036], or have weak links, 1.017 [0.990, 1.044]. One
comparison turns in favor of Adaptive Mode: with 16 Clients at 1 % that go on and off ALOHA
is older, 1.034 [1.020, 1.047]. The other comparisons with these three designs keep the
direction of Table 3 or are inconclusive in one of the two measures.

**Return after a power loss.** This is the time from power-on to the first new sample at
the Gateway, or to the next power loss if none arrives before it. Adaptive Mode does not have
the shortest one. Rotation Mode on wire v8 is sooner in 11 of 18 scenarios with power loss
and later in none, mostly by less than 3 %. With 128 Clients it needs 0.904 [0.900, 0.908]
times the time at 1 % and 0.923 [0.913, 0.934] times with weak links. The fixed calendar
needs 0.835 [0.831, 0.839] times at 1 % in the same scenario. A likely cause is that Adaptive
Mode rarely probes a Client that has been silent for long. The study does not isolate it.

### Cost and service

| Clients, scenario | Design | Age, s | Above two periods | Delivered | Gateway TX, s/h | Client TX, s/h |
|---|---|---:|---:|---:|---:|---:|
| 16, all on | Adaptive | 369 | 0.0 % | 99.8 % | 187.0 | 5.46 |
| 16, all on | Rotation, wire v8 | 371 | 0.0 % | 99.8 % | 187.0 | 5.47 |
| 16, all on | Fixed TDMA | 373 | 0.0 % | 99.5 % | 147.7 | 7.91 |
| 16, all on | ALOHA | 465 | 2.4 % | 91.6 % | 0.0 | 7.18 |
| 16, all on | Younger wire v7 | 436 | 3.3 % | 78.8 % | 606.6 | 13.29 |
| 64, on and off | Adaptive | 431 | 2.3 % | 69.0 % | 204.4 | 3.65 |
| 64, on and off | Rotation, wire v8 | 449 | 3.1 % | 63.8 % | 213.9 | 2.99 |
| 64, on and off | Fixed TDMA | 479 | 3.2 % | 68.2 % | 147.7 | 5.54 |
| 64, on and off | ALOHA | 652 | 8.7 % | 56.7 % | 0.0 | 5.00 |
| 64, on and off | Younger wire v7 | 871 | 23.0 % | 18.7 % | 584.2 | 3.14 |
| 128, all on | Adaptive | 379 | 0.0 % | 99.8 % | 215.4 | 4.94 |
| 128, all on | Rotation, wire v8 | 420 | 3.0 % | 82.0 % | 221.4 | 3.52 |
| 128, all on | Fixed TDMA | 434 | 1.3 % | 81.2 % | 147.7 | 3.91 |
| 128, all on | ALOHA | 904 | 17.2 % | 61.8 % | 0.0 | 6.77 |
| 128, all on | Younger wire v7 | 872 | 22.0 % | 26.0 % | 865.6 | 3.24 |
| 128, 1 %, all on | Adaptive | 471 | 11.8 % | 43.6 % | 31.3 | 1.91 |
| 128, 1 %, all on | Rotation, wire v8 | 717 | 18.2 % | 28.9 % | 31.5 | 1.30 |
| 128, 1 %, all on | Fixed TDMA | 439 | 1.9 % | 78.9 % | 29.5 | 3.63 |
| 128, 1 %, all on | ALOHA | 905 | 17.2 % | 61.8 % | 0.0 | 6.77 |
| 128, 1 %, all on | Younger wire v7 | 12,825 | 95.1 % | 1.1 % | 32.4 | 0.12 |
| 128, 1 %, all on | Fixed TDMA, Beacon-gated | 610 | 16.3 % | 32.5 % | 29.5 | 1.51 |

**Table 5.** Age in seconds, mean of the Clients' shares of powered time with an age above two periods,
share of samples delivered, and transmit time of the Gateway and of a mean Client.

With 128 Clients and no limit, 99.8 % of the samples arrive, and the Gateway transmits
a quarter of the time of wire v7. In the scenarios with power loss the share cannot
reach 100 %, because samples whose time falls into a power loss count as not delivered.

At 1 % in the 128-Client all-on scenario, the configured mix offers about 1,946
samples per hour in expectation. At the example cadence of one 32-slot Beacon
every 105 s, Adaptive Mode would have about 1,097 slots per hour. It delivers 43.6 % of
the samples and the fixed calendar 78.9 %, with a mean age of 471 and 439 s. ALOHA delivers
61.8 % with 905 s. The gated
control shows how much of this depends on the Beacon: if the same calendar sends DATA
only in frames with a Beacon, it delivers 32.5 % and its age rises to 610 s. The control
does not isolate the effects of slot choice, acknowledgment or SF between the designs.

The longest wait of any Client for a slot was 180 s without a limit and 1,185 s at
1 %. For 128 Clients the bound of Section 5 is 20 sent frames, which is 300 s without
a limit. At 1 % it is 2,100 s when a Beacon goes out every 105 s, and 2,700 s at the
spacing of the largest Beacon.

### RQ3. Parts

| Part removed | Scenarios | Pooled ratio | Smallest and largest ratio of one scenario | All 26 scenarios, pooled ratio |
|---|---:|---:|---:|---:|
| Announced sample time | 26 | 1.36 [1.35, 1.37] | 1.00 to 5.56 | 1.36 [1.35, 1.37] |
| Spacing of the Beacons | 6 | 4.85 [4.72, 4.98] | 3.14 to 6.97 | 1.44 [1.43, 1.45] |
| Correction of the thresholds | 2 | 1.05 [1.04, 1.05] | 1.00 to 1.09 | 0.99 [0.99, 0.99] |

**Table 6.** Age without one part divided by the age of the complete design.

- **Announced sample time.** It has little effect when every Client gets a slot in each
  frame, and no clear effect with random reports. With 64 or 128 Clients and periodic
  reports, age without the hint is 7.9 to 31.4 % higher in the newest-record
  scenarios and 3.09 to 5.56 times as high with an eight-record queue.
- **Learned rate instead of the hint.** Without the announcement Adaptive Mode has only
  the learned rate. It is then older than Rotation Mode on wire v8 in 9 of 26 scenarios
  and younger in 14, by the 95 % intervals. The largest ratio is 2.53 [2.42, 2.64], with
  64 Clients all on and a queue of eight. With drifting links it is 1.16 [1.11, 1.22].
  At 1 % with 64 or 128 Clients the learned rate helps, at 0.72 to 0.89 times the age.
- **Rotation with fixed SFs.** The archived runs also have Rotation Mode with fixed SFs, the
  lowest with 3 dB of margin, and with acknowledgments. Against the calendar with the same
  SFs, `fixed-tdma-base`, it is younger in 15 of the 20 scenarios without a limit, at 0.75
  to 0.98 times the age. Against the tuned calendar it is younger in 14. With random
  reports it is also younger than Adaptive Mode, 0.963 [0.961, 0.964].
- **Spacing of the Beacons.** Without it the Gateway uses its hour in the first
  minutes. The part has no effect without a transmit-time limit.
- **Correction of the thresholds.** Disabling correction makes data 9.3 %
  older when assumed thresholds are 4 dB too low and 0.2 % older when they
  are 4 dB too high. With exact thresholds, enabling correction raises age
  by up to 3.9 % outside the two 128-Client duty scenarios. The increases
  there are 4.2 % on and off and 10.3 % with all Clients on. The pooled
  without/with ratio is 1.05 in the two threshold-error scenarios and 0.99
  across all 26. The thresholds of real boards are NOT MEASURED.
- **SF that follows the link.** The archived runs also have Adaptive Mode with the lowest SF
  that has 3 dB of margin at the start and never changes. Its mean ratio is below 1 in 23 of
  26 scenarios, so the SF rule costs age there, mostly less than 2 %, and 11 and 12 % with
  128 Clients at 1 %. The rule helps with drifting links, where this fixed SF is 1.57
  [1.39, 1.78] times as old, and a little with loss bursts, 1.01 [1.01, 1.01]. A fixed SF
  with extra margin was run only for the calendar, which then keeps up on drifting links.

The comparisons with the learned rate, Rotation at fixed SFs and the fixed SF
were not hypotheses. For contribution 1 they mean that without a limit most of the gain
needs the announced time and that the learned rate is a fallback which can also do harm,
and for contribution 2 that the SF rule replaces knowledge of the links and does not beat
it while the links are stable. With drifting links a fixed calendar with two more SF steps
does as well.

## 9. Discussion

**What limits a network with one radio.** In wire v7 it was control. In wire v8 without a
transmit-time limit it is the airtime of the DATA packets: with 28 Clients they take 59 %
of the frame. A further gain has to come from shorter records, lower SFs or a second
channel. Under a limit of 1 % it is the Beacon again, because no slot exists without one.
An Adaptive Mode whose slots also cover the frames without a Beacon is the next step for
the design. It has not been modeled.

**When to use which design.** Without a transmit-time limit the model favors Adaptive Mode:
its data are younger than those of the calendar and of ALOHA in 19 of 20 scenarios, and it
confirms each record that arrives. With drifting
links it has no clear advantage in age, but it delivers more samples.

At 1 % the model favors simpler methods for fresh values. A fixed calendar gives the youngest
data of the designs in Table 3 in all six scenarios. It needs known links, a time reference
and a fixed set of Clients, and it has no confirmation, no joining and no change of the SF.
ALOHA needs none of this and no reception. It was younger than Adaptive Mode in four of the
six and delivered more samples in all six. Its Clients transmit 2.0 to 3.5 times as long,
which costs energy (NOT MEASURED), its data are older in seconds, and lost samples stay lost
without notice. At 1 % Adaptive Mode remains for records that need a confirmation. Without a
limit the Clients of ALOHA transmit 0.8 to 2.6 times as long as in Adaptive Mode. Both
baselines need settings that fit the network. With the untuned SF10 ALOHA was older at 1 % too.

**What announcing the next sample means.** The Gateway does not have to infer
demand from silence. This removes the main weakness of our earlier selection rule,
for which an idle Client, a lost packet and a Client without power looked the
same. One byte in a DATA packet costs at most one LoRa symbol block, and Clients
that cannot announce are handled by the learned rate.

**Acknowledgments under a transmit-time limit.** Metin et al. [25] measured threshold
ALOHA over LoRa under a duty limit. The data were fresher when the gateway sent no
feedback. Two things differ here. The Beacon has to go out for the slot table, with
or without acknowledgments. The bitmap adds 4 B to a Beacon with 32 slots, 20 ms of
923 ms, and the spacing at 1 % stays 105 s (`ANALYTICAL`). A Client that keeps only its
newest record also sends that record in the slot of a repeat, so the repeat does not
delay a newer sample. With a queue it does. Their result still speaks for a design
without feedback: at 1 % the free-running calendar, and in four scenarios ALOHA, give younger data in Table 3. No arm of the study removes the
acknowledgment alone, so its effect on the age is not isolated. Its purpose is that a
record is not lost.

**Transfer.** The idea does not need this hardware. Any half-duplex star network
in which a poll costs much more than one byte could use the same frame. The
numbers hold for SF7 to SF10 at 125 kHz and 32 B only.

## 10. From the model to an industrial trial

The design targets plants that want many slow readings at low cost and accept one
channel and one Gateway. Three steps lead there. None has been done yet.

1. **Two boards.** One Gateway and one Client on the final firmware. The test
   checks what the calendar assumes: the time to sign and to check a Beacon, the
   launch time of the DATA packet in its slot, the time from the end of DATA to
   the next slot, and the drift between the two clocks. The log of every frame is
   replayed through the selection code on a host, and every slot table must be
   the same. The registry holds 64 Clients and one of them exists, so the
   schedule also shows how it treats silent ones. With the firmware code on a host
   (`HOST_SM`) the live Client had a slot in every sent frame in Adaptive Mode and in
   27 % of them in Rotation Mode, at a limit of 1 %.
   [Procedure](../en/EXPERIMENT_PROCEDURES.md#two-board-conformance-test) ·
   [log](../../logs/test/iteration-089-one-live-client.log)
2. **Eight or more boards in a building.** Adaptive and Rotation Mode in
   alternating runs, at least six pairs, with the time of each sample on one
   common clock. The outcome is the age as in (4). At a limit of 1 % a fixed calendar and
   ALOHA have to run as well, otherwise their advantage in Table 3 stays a result of the model.
3. **An industrial trial** next to the existing data collection, for several
   weeks. Reported are the age, the share of delivered records, the link margin of
   each Client, the recovery after power returns and the work of installation.
   The limits for a useful network are agreed with the operator before the start.

With these data the comparison in [Section 2](#what-is-new) can be completed. Three
of the single-radio designs in it, [13], [15] and [16], have measured deliveries, and
this one does not.
The transmit profile must be permitted at the site.

| Topic | State |
|---|---|
| Range, delivery on air, energy | NOT MEASURED |
| Time budgets for signature, encryption and radio changes | From the firmware design, NOT MEASURED on a board |
| One Gateway | Its failure stops the network. Records wait in the Clients. |
| Transmit limit in the US profile | −1.3 dBm EIRP, computed from 47 CFR § 15.249 |
| Neighboring LoRa networks | Not modeled |

## 11. Threats to validity

| Type | Threat | Consequence or treatment |
|---|---|---|
| Construct | The age is normalized, so a Client that reports each minute weighs more than one that reports each quarter hour. | The archived results also give the age in seconds, the share of time above two periods and the share of delivered samples. |
| Construct | In steady operation a periodic report cannot have an age below 0.5. | Factors are given with the ages. |
| Construct | At power-on the age starts from zero. | Section 8 gives the measure without this reset. It changes the order at 1 % with Clients that go on and off: against Rotation Mode with 128 Clients, and in favor of Adaptive Mode against ALOHA with 16. |
| Internal | The plan has five versions, and each later one was written with the earlier results known. | Each run used new seeds, and all reports are archived. [Section 7](#7-experimental-design) lists the changes. `H2`, `H3` and `H4` are reported as refuted. |
| Internal | `H5` counts the correction of the thresholds only in two scenarios, a choice made after development runs. | Table 6 also gives the result over all 26 scenarios, where the correction does not help. |
| Internal | The settings of ALOHA and the calendar come from a sweep with five test seeds, and ALOHA has one SF for all Clients. | Each scenario has its own best setting, which favors the baselines. More seeds, another traffic or an SF for each Client can give another result. |
| Internal | The results with drifting links change with the seeds. | Section 8 gives the archived run and one with 40 other seeds. No advantage is claimed there. |
| Internal | One project wrote the design, the model and the plan. | The plan and the code were committed before the run. No independent implementation has confirmed a result. |
| Internal | The parameters were set on development seeds of the same scenarios. | The archived run uses other seeds. This protects against chance and not against a wrong model. |
| Internal | The model decodes with the thresholds that the SF rule assumes. | Two scenarios shift the assumed thresholds by 4 dB in each direction. |
| Internal | Shadowing has 1 dB and is new in every frame, which is mild. | Blockage, bursts and drifting links are separate scenarios. The rule has not seen recorded links. |
| Internal | Model and firmware share the code for sizes, calendar, selection and SF. | An error in that code would not show in a comparison of the two. |
| Internal | The reporting periods of 60 and 900 s are multiples of the frame, so a Client keeps its place in the frame. | One scenario draws periods from 60 to 3,600 s, one has random reports. |
| External | Links, power and traffic are modeled, and there is no other network. | The numbers do not transfer to a site. |
| External | 22 of 26 scenarios keep only the newest record, a queue that the stock firmware does not use. | Their ages do not describe the stock firmware. The four scenarios with a queue of eight model its default. The other 22 need an application with its own `FirmwareRuntime` and a `LATEST_VALUE` queue. |
| External | Both wire-v7 selectors use their original SF rule. | The comparison is between two complete designs. The ablations in Table 6 isolate parts of the new one. |
| Conclusion | Scenarios share seeds. | A count of scenarios is not a test over independent cases. |

## 12. Conclusion

One control packet for each sent frame is enough to run a TDMA network over a single
half-duplex LoRa radio, with a slot table, an SF for each slot and acknowledgments.
This raised the calculated capacity of a frame from 3 to 32 Clients at SF7. In the model
the younger mode of the earlier format was 1.43 to 53.1 times as old as Adaptive Mode.
Rotation on wire v8 was at most 1.78 times as old with the newest-record queue, so most of
this gain comes from the frame, the pacing and the SF rule.

Without a transmit-time limit Adaptive Mode was younger than a fixed calendar and ALOHA in 19
of 20 scenarios, although both had their best setting for each scenario. With drifting links
the result is inconclusive, and in a check with 40 other seeds both were younger. Rotation Mode with fixed
SFs was also younger than the calendar with the same SFs, in 15 of 20 scenarios. Most of the
gain of the schedule needs the announced time. With the learned rate alone the data were older
than with a rotation in 9 of 26 scenarios.

At 1 % simpler methods gave the younger data: the calendar in all six scenarios and ALOHA in
four. With 128 always-powered Clients the calendar delivered 78.9 % of the records, ALOHA
61.8 % and Adaptive Mode 43.6 %. Neither baseline confirms anything. The answer to RQ2 is
therefore only in part yes: always against the earlier format, and against the fixed calendar
and ALOHA without a transmit-time limit and without drifting links. At 1 % it was younger than
ALOHA only with 64 and 128 Clients that are always on. `H2`, `H3` and `H4`
are refuted. We propose Adaptive Mode for networks without a
transmit-time limit. The next steps are slots that do not wait for a Beacon, and the
measurement on boards. Performance on air is NOT MEASURED.

## Reproduction

[EXPERIMENTS.md](EXPERIMENTS.md) gives all commands, [CLAIMS.md](CLAIMS.md) links
each claim to its files.

```sh
python tools/model_beacon_frame.py            # Table 1
python -m tools.v8_tables                     # Tables 3 to 6 from the archived runs
python -m tools.experiments.claims --check
```

## References

"Abstract only" marks works of which the full text was not read, "record only"
works of which only title, authors and abstract record were seen. The [reading
list](../references/README.md#reading-still-needed) says what was read of each
work.

1. A. R. Hevner, S. T. March, J. Park, and S. Ram, "Design Science in Information Systems Research," *MIS Quarterly*, vol. 28, no. 1, pp. 75–106, 2004. [DOI](https://doi.org/10.2307/25148625).
2. I. Kadota, A. Sinha, E. Uysal-Biyikoglu, R. Singh, and E. Modiano, "Scheduling Policies for Minimizing Age of Information in Broadcast Wireless Networks," *IEEE/ACM Trans. Netw.*, vol. 26, no. 6, pp. 2637–2650, Dec. 2018. [DOI](https://doi.org/10.1109/TNET.2018.2873606). Open copy [arXiv:1801.01803](https://arxiv.org/abs/1801.01803).
3. I. Kadota and E. Modiano, "Minimizing the Age of Information in Wireless Networks with Stochastic Arrivals," *IEEE Trans. Mobile Comput.*, vol. 20, no. 3, pp. 1173–1185, Mar. 2021. [DOI](https://doi.org/10.1109/TMC.2019.2959774). Open copy [arXiv:1905.07020](https://arxiv.org/abs/1905.07020).
4. R. D. Yates, Y. Sun, D. R. Brown, S. K. Kaul, E. Modiano, and S. Ulukus, "Age of Information: An Introduction and Survey," *IEEE J. Sel. Areas Commun.*, vol. 39, no. 5, pp. 1183–1210, 2021. [DOI](https://doi.org/10.1109/JSAC.2021.3065072). Open copy [arXiv:2007.08564](https://arxiv.org/abs/2007.08564).
5. A. Balci, B. Saatci, E. Atak, and E. Uysal, "Implementation of an Age Prioritized Wi-Fi Network with Multi-Armed Bandit Polling," in *Proc. Int. Conf. Comput., Netw. Commun. (ICNC)*, 2025, pp. 770–774. [DOI](https://doi.org/10.1109/ICNC64010.2025.10993516). [Open copy](https://www.conf-icnc.org/2025/papers/p770-balci.pdf).
6. I. Kadota, M. S. Rahman, and E. Modiano, "WiFresh: Age-of-Information from Theory to Implementation," in *Proc. Int. Conf. Comput. Commun. Netw. (ICCCN)*, 2021, pp. 1–11. [DOI](https://doi.org/10.1109/ICCCN52240.2021.9522228). Open copy [arXiv:2012.14337](https://arxiv.org/abs/2012.14337).
7. J. Hong, I. Jang, H. Lee, S. Yang, and H. Yoon, "MRMAC: Medium Reservation MAC Protocol for Reducing End-to-End Delay and Energy Consumption in Wireless Sensor Networks," *IEEE Commun. Lett.*, vol. 14, no. 7, pp. 614–616, Jul. 2010. [DOI](https://doi.org/10.1109/LCOMM.2010.07.091983). Record only.
8. S. R. Sahoo, A. Gamage, N. Kumar, and A. Easwaran, "LoRaHART: Hardware-Aware Real-Time Scheduling for LoRa," in *Proc. 37th Euromicro Conf. Real-Time Syst. (ECRTS)*, LIPIcs, vol. 335, 2025, pp. 10:1–10:28. [DOI](https://doi.org/10.4230/LIPIcs.ECRTS.2025.10).
9. D. Zorbas, K. Abdelfadeel, P. Kotzanikolaou, and D. Pesch, "TS-LoRa: Time-slotted LoRaWAN for the Industrial Internet of Things," *Comput. Commun.*, vol. 153, pp. 1–10, Mar. 2020. [DOI](https://doi.org/10.1016/j.comcom.2020.01.056).
10. J. Haxhibeqiri, I. Moerman, and J. Hoebeke, "Low Overhead Scheduling of LoRa Transmissions for Improved Scalability," *IEEE Internet Things J.*, vol. 6, no. 2, pp. 3097–3109, Apr. 2019. [DOI](https://doi.org/10.1109/JIOT.2018.2878942).
11. K. Q. Abdelfadeel, D. Zorbas, V. Cionca, and D. Pesch, "FREE - Fine-Grained Scheduling for Reliable and Energy-Efficient Data Collection in LoRaWAN," *IEEE Internet Things J.*, vol. 7, no. 1, pp. 669–683, Jan. 2020. [DOI](https://doi.org/10.1109/JIOT.2019.2949918). Open copy [arXiv:1812.05744](https://arxiv.org/abs/1812.05744).
12. J. Álamos, P. Kietzmann, T. C. Schmidt, and M. Wählisch, "WIP: Exploring DSME MAC for LoRa: A System Integration and First Evaluation," in *Proc. IEEE WoWMoM*, 2022. [DOI](https://doi.org/10.1109/WoWMoM54355.2022.00050). Open copy [arXiv:2112.09403](https://arxiv.org/abs/2112.09403). Abstract only.
13. T. Ngo, Q. Le, N. Vu, X. Luong, Q. Pham, T. Roberts, and A. Nguyen, "TDMA-Based LoRa IoT Architecture with FreeRTOS for Real-Time Multi-Node Bridge Structural Health Monitoring," *Sensors*, vol. 26, no. 14, Art. no. 4381, 2026. [DOI](https://doi.org/10.3390/s26144381).
14. M. Coutinho, J. A. Afonso, and S. F. Lopes, "An Efficient Adaptive Data-Link-Layer Architecture for LoRa Networks," *Future Internet*, vol. 15, no. 8, Art. no. 273, 2023. [DOI](https://doi.org/10.3390/fi15080273).
15. R. Piyare, A. L. Murphy, M. Magno, and L. Benini, "On-Demand LoRa: Asynchronous TDMA for Energy Efficient and Low Latency Communication in IoT," *Sensors*, vol. 18, no. 11, Art. no. 3718, 2018. [DOI](https://doi.org/10.3390/s18113718).
16. C. Zhong and X. Nie, "A Novel Single-Channel Edge Computing LoRa Gateway for Real-Time Confirmed Messaging," *Sci. Rep.*, vol. 14, Art. no. 8369, 2024. [DOI](https://doi.org/10.1038/s41598-024-59058-8).
17. W. I. S. Bine and L. B. R. Aylon, "Design of a Low-Cost Gateway with LoRa Technology Serving Multiple Devices," *Sensors*, vol. 25, no. 16, Art. no. 4948, 2025. [DOI](https://doi.org/10.3390/s25164948).
18. V. Asteriou, K. Kantelis, G. A. Beletsioti, A. Valkanis, P. Nicopolitidis, and G. Papadimitriou, "Adaptive Spatial Scheduling for Event Traffic in LoRaWAN Networks," *Sensors*, vol. 24, no. 7, Art. no. 2222, 2024. [DOI](https://doi.org/10.3390/s24072222).
19. H. Alahmadi, F. Bouabdallah, A. Al-Dubai, and B. Ghaleb, "A Novel Autonomous Adaptive Frame Size for Time-Slotted LoRa MAC Protocol," *IEEE Trans. Ind. Informat.*, vol. 20, no. 10, pp. 12284–12293, Oct. 2024. [DOI](https://doi.org/10.1109/TII.2024.3417308). [Accepted manuscript](https://napier-repository.worktribe.com/preview/3684741/The%20paper.pdf).
20. A. Sampath, P. S. Kumar, and J. M. Holtzman, "On Setting Reverse Link Target SIR in a CDMA System," in *Proc. IEEE 47th Veh. Technol. Conf. (VTC)*, vol. 2, 1997, pp. 929–933. [DOI](https://doi.org/10.1109/VETEC.1997.600465). Record only.
21. J. Liu, X. Fan, L. Xiang, and K. Yang, "Low-Cost Parallel Transmission for Dense Indoor Data Collection with LoRaWAN: Time Synchronization and Resource Allocation," *IEEE Internet Things J.*, vol. 13, no. 15, pp. 33686–33700, Aug. 2026. [DOI](https://doi.org/10.1109/JIOT.2026.3696293). Open copy [arXiv:2605.23588](https://arxiv.org/abs/2605.23588).
22. O. T. Yavascan, M. Ahmetoglu, E. Uysal, U. Gurbuz, O. Gencay, and A. Balci, "DCCTA: Age of Information in Slotted ALOHA Under Duty Cycle Constraints," in *Proc. Int. Conf. Comput., Netw. Commun. (ICNC)*, Workshop on Computing, Networking and Communications, 2024, pp. 371–375. [DOI](https://doi.org/10.1109/ICNC59896.2024.10556196). [Open copy](https://www.conf-icnc.org/2024/papers/p371-yavascan.pdf).
23. J. Haxhibeqiri, A. Karaagac, F. Van den Abeele, W. Joseph, I. Moerman, and J. Hoebeke, "LoRa Indoor Coverage and Performance in an Industrial Environment: Case Study," in *Proc. 22nd IEEE Int. Conf. Emerg. Technol. Factory Autom. (ETFA)*, 2017, pp. 1–8. [DOI](https://doi.org/10.1109/ETFA.2017.8247601). Abstract only.
24. J. Cho and H. Garcia-Molina, "Estimating Frequency of Change," *ACM Trans. Internet Technol.*, vol. 3, no. 3, pp. 256–290, Aug. 2003. [DOI](https://doi.org/10.1145/857166.857170). Abstract only.
25. M. Metin, S. Özcan, A. B. Yıldırım, S. Baghaee, E. Uysal, and A. H. Erkün Osunluk, "Duty Cycle Compatible Fresh Data Tranmission with LoRa," in *Proc. 33rd Signal Process. Commun. Appl. Conf. (SIU)*, 2025, pp. 1–4. [DOI](https://doi.org/10.1109/SIU66497.2025.11112205). Abstract only. The spelling "Tranmission" is that of the record.
26. S. Fahmida, A. Jain, V. P. Modekurthy, D. Ismail, and A. Saifullah, "RTPL: A Real-Time Communication Protocol for LoRa Network," *ACM Trans. Embed. Comput. Syst.*, vol. 24, no. 1, pp. 1–31, 2025. [DOI](https://doi.org/10.1145/3702209).
27. D. Tamang, A. Pozzebon, L. Parri, A. Fort, and A. Abrardo, "Designing a Reliable and Low-Latency LoRaWAN Solution for Environmental Monitoring in Factories at Major Accident Risk," 2022. Preprint [arXiv:2202.08742](https://arxiv.org/abs/2202.08742).
28. D. Todoli-Ferrandis, J. Silvestre-Blanes, V. Sempere-Payá, and S. Santonja-Climent, "Polling Mechanisms for Industrial IoT Applications in Long-Range Wide-Area Networks," *Future Internet*, vol. 16, no. 4, Art. no. 130, 2024. [DOI](https://doi.org/10.3390/fi16040130). Abstract only.
29. *IEEE Standard for Local and Metropolitan Area Networks, Part 15.4: Low-Rate Wireless Personal Area Networks (LR-WPANs), Amendment 1: MAC Sublayer*, IEEE Std 802.15.4e-2012, 2012. [DOI](https://doi.org/10.1109/IEEESTD.2012.6185525). Read in the [draft of March 2010](https://mentor.ieee.org/802.15/dcn/09/15-09-0604-06-004e-ieeestd802-15-4e-d0-x.pdf).
30. A. Prapas, K. F. Kantelis, P. Nicopolitidis, and G. I. Papadimitriou, "An On-Demand TDMA Approach Optimized for Low-Latency IoT Applications," *Sensors*, vol. 22, no. 17, Art. no. 6461, 2022. [DOI](https://doi.org/10.3390/s22176461).
31. J. Lee, Y. S. Yoon, H. W. Oh, and K. R. Park, "DG-LoRa: Deterministic Group Acknowledgment Transmissions in LoRa Networks for Industrial IoT Applications," *Sensors*, vol. 21, no. 4, Art. no. 1444, 2021. [DOI](https://doi.org/10.3390/s21041444).
32. B. Reynders, Q. Wang, P. Tuset-Peiro, X. Vilajosana, and S. Pollin, "Improving Reliability and Scalability of LoRaWANs Through Lightweight Scheduling," *IEEE Internet Things J.*, vol. 5, no. 3, pp. 1830–1842, Jun. 2018. [DOI](https://doi.org/10.1109/JIOT.2018.2815150). Abstract only.
33. L. Chasserat, N. Accettura, B. Prabhu, and P. Berthou, "TREMA: A Traffic-Aware Energy Efficient MAC Protocol to Adapt the LoRaWAN Capacity," in *Proc. Int. Conf. Comput. Commun. Netw. (ICCCN)*, 2021, pp. 1–6. [DOI](https://doi.org/10.1109/ICCCN52240.2021.9522147). Abstract only.
34. Y. Shiferaw, A. Arora, and F. Kuipers, "LoRaWAN Class B Multicast Scalability," in *Proc. IFIP Networking Conf.*, 2020. [Open copy](https://dl.ifip.org/db/conf/networking/networking2020/1570619875.pdf).
35. T. Polonelli, D. Brunelli, A. Marzocchi, and L. Benini, "Slotted ALOHA on LoRaWAN-Design, Analysis, and Deployment," *Sensors*, vol. 19, no. 4, Art. no. 838, 2019. [DOI](https://doi.org/10.3390/s19040838).
36. I. H. Hashim, A. A. Al-Shammaa, A. N. Fadhel, and H. K. Rumuh, "A Novel Adaptive TDMA Protocol for Enhanced Collision Avoidance and Latency Reduction in LoRaWAN Networks," *Int. J. Comput. Netw. Appl.*, vol. 13, no. 1, pp. 131–144, 2026. [DOI](https://doi.org/10.22247/ijcna/2026/07).
37. J. Liu, R. Zhang, A. Gong, and H. Chen, "Optimizing Age of Information in Wireless Uplink Networks With Partial Observations," *IEEE Trans. Commun.*, vol. 71, no. 7, pp. 4105–4118, Jul. 2023. [DOI](https://doi.org/10.1109/TCOMM.2023.3265091). Open copy [arXiv:2202.03152](https://arxiv.org/abs/2202.03152).
38. R. Wiesmayr, L. Maggi, S. Cammerer, J. Hoydis, F. Aït Aoudia, and A. Keller, "SALAD: Self-Adaptive Link Adaptation," 2025. Preprint [arXiv:2510.05784](https://arxiv.org/abs/2510.05784).
