# Adaptive TDMA Scheduling for Point-to-Multipoint LoRa Networks with a Single-Radio Gateway

[Home](../../README.md) · [Reproduction](EXPERIMENTS.md) · [Claims](CLAIMS.md) ·
[References and figure sources](../references/README.md)

## Abstract

A Gateway with one half-duplex LoRa radio has to send control packets on the same channel as the data it receives. We examine when online grants and acknowledgments are worth that airtime. In wire v11, one signed Beacon assigns slots and spreading factors over a span of 2 to 32 frames of 7.5 s and acknowledges the previous span. The Gateway sizes each span from its airtime limit and known demand, including the Clients' announced sampling times.

In [Plan 9](#wire-v11-in-unseen-networks-plan-9), the model compared the frozen rule with static TDMA tuned for each of 20 unseen networks under joint disturbances. With eight records the geometric mean of paired age ratios was 1.813 [1.742, 1.886] over 24 paired seeds and 1.813 [1.412, 2.327] over the networks. Static TDMA led both below a 1 % Gateway limit and from 1 % on, and it delivered a larger share of the generated samples, 58.7 % against 45.3 %. The age ratio was 1.451 [1.360, 1.549] with only the newest sample queued. Wire v11 improved on wire v10 with the same planner and eight-record queue, with a ratio of 0.519 [0.486, 0.554]. In a later run on the same networks with development seeds, tuned pure ALOHA also had younger data than wire v11, by an age ratio of 1.972 [1.901, 2.046], while it delivered fewer records.

Development runs found younger data with the adaptive rule in some stable periodic networks. The gain narrowed after static TDMA was tuned again, and a second simulator left the age comparison open with 128 Clients at 0.7 %. These comparisons use modeled channels. One pair of boards has exchanged data at close range. Network performance on air is NOT MEASURED.

## 1. Introduction

A single-radio Gateway can receive at one spreading factor (SF) on the channel at a time and cannot receive while it transmits. Time division keeps assigned transmissions apart when the radios and clocks meet their timing budgets. The same channel carries the grants and acknowledgments, and a 1 % airtime limit allows the Gateway 36 s per hour for all of them. When a Client misses a grant it loses the use of its assigned slots, which can make updates older even if the data link still works.

Static TDMA makes a different use of the channel. A Client can keep using its static slots after missing a sync, and without acknowledgments the Gateway pays no airtime per delivered record. In the model the table can use information available before a run, such as the initial links and reporting periods. Adaptive TDMA uses the registry and learns the demand and links online. Its grants and acknowledgments share a Beacon so that each transmission can serve several frames. The comparison asks when that design improves freshness under the information, airtime and queue policy of each arm. Code and archived records call static TDMA the calendar.

## 2. Research questions and contributions

The work follows design science research [1]: build an artefact, state what it
should improve, and test that against alternatives. The outcome is the age of the
data at the Gateway in reporting periods ([Section 4](#objective)).

| | Question | Not supported when | Evidence needed |
|---|---|---|---|
| RQ1 | How many slots can one Beacon and one half-duplex radio serve, and what does an airtime limit of the Gateway cost in slots, in waiting time and in age? | The firmware needs more time than the schedule reserves | `ANALYTICAL`, then `BENCH` |
| RQ2 | Under which limit, number of Clients, loss and traffic does a schedule with grants and acknowledgments give younger data than static TDMA and ALOHA without feedback? | The hypotheses of the plan fail | `MODEL`, then `FIELD` |
| RQ3 | What do the length of the span, repeated slots, the announced sample time, the open slots, the order of the slots and the SF rule each contribute? | The hypotheses of the plan fail | `MODEL` |
| RQ4 | Do the results hold on air? | The test in [Section 12](#11-from-the-model-to-an-industrial-trial) fails | `BENCH`, then `FIELD` |

Evidence has five classes. `ANALYTICAL` is a calculation, `MODEL` a simulation of
frames over a modeled channel, `HOST_SM` the Gateway and Client code of the
firmware over a simulated radio. `BENCH` and `FIELD` are measurements on boards.
The schedule comparisons use modeled links. The scope of the close-range board evidence is given in [Section 12](#11-from-the-model-to-an-industrial-trial).

### What is new

The contribution is one control exchange that adapts both the length of the grant and its contents. At each Beacon a single LoRa radio grants access for several frames and acknowledges reception in the preceding span. The airtime limit of the Gateway and the samples it expects, including those announced by Clients, determine the span. The Gateway can use entries or a compact list to encode the grants. The closest precedents separate these choices, as [Section 3](#3-lora-technology-and-related-work) explains.

1. **Schedule and protocol.** One Beacon coordinates up to 128 registered Clients. A grant assigns a time slot and SF, and Clients without a grant have shared access. Feedback is tied to a transmission attempt so that the Client can retain a record until acknowledgment.
2. **Analysis.** The airtime account bounds the charged transmission time. Propositions 2 and 3 give an affordable span and a conditional wait in sent Beacons. Proposition 4 gives a lower bound for a relaxation that excludes Gateway feedback airtime. The numerical estimate of that relaxation has no certified error bound.
3. **Evaluation.** Stable traffic, joint disturbances and a second simulator test where the conclusion changes. The principal comparison uses previously unseen modeled networks and a tuned baseline. It reports age and delivery separately because their order can differ.

### Design precedents

Prior work supplies the individual mechanisms, from scheduling for reported demand [65] and airtime [10], [66], [71] to multi-frame grants [10], [39], [48], group acknowledgments [8], [9], [11], [29] and shared slots [40], [41], [51], [70]. The [related work](#related-work) explains which information these systems need and how long their grants hold.

## 3. LoRa technology and related work

### The LoRa link

A LoRa symbol of spreading factor $`s`$ represents $`s`$ coded bits and lasts
$`T_{\mathrm{sym}}(s)=2^{s}/B_{\mathrm{w}}`$ at the bandwidth $`B_{\mathrm{w}}`$. One SF
more doubles the symbol time and adds one bit. A packet of $`\ell`$ bytes with 8 preamble
symbols, explicit header, CRC and coding rate 4/5 takes at SF7 to SF10

```math
T_{\mathrm{air}}(\ell,s)=\left(20.25+5\left\lceil\frac{8\ell-4s+44}{4s}\right\rceil\right)\frac{2^{s}}{B_{\mathrm{w}}} .
```

This is the formula of the SX1261/2 datasheet, section 6.1.4, with these settings.
[All terms](../en/SCHEDULED_LINK.md#airtime-and-slot-budget) A DATA packet with 32 B
of payload takes about 1.8 times as long with each SF more.

The longer symbol makes a weaker signal readable. The receiver needs an SNR above a
threshold $`\Gamma_s`$, so its sensitivity in dBm is

```math
P_{\min}(s)=-174+10\log_{10}B_{\mathrm{w}}+N_{\mathrm{F}}+\Gamma_s ,
```

with $`B_{\mathrm{w}}`$ in Hz and the noise figure $`N_{\mathrm{F}}`$ of the receiver in dB. The
rule of [Section 5](#data-rate) assumes that $`\Gamma_s`$ falls by 2.5 dB with each SF,
from −7.5 dB at SF7 to −15 dB at SF10. It works with the measured SNR and needs
neither $`N_{\mathrm{F}}`$ nor the transmit power. A strong link should use a low SF to save
airtime, and a weak link needs a high one.

Two properties shape a network with one radio. The SX1262 receives one SF at a time,
while a concentrator receives several. The Gateway must therefore know the SF of each
packet before it arrives. An airtime limit, set by the duty cycle, applies to each
transmitter: at 1 % a radio may send 36 s in an hour. A Gateway that sends control
packets for many Clients reaches this limit first.

### Related work

**One radio at the Gateway.** The fixed schedules of Ngo et al. [13] and Espera et al. [90] give every node a slot. Coutinho et al. [14] retain those fixed slots and adapt SF and power from SNR and losses, passing new settings in occasional acknowledgments. Piyare et al. [15] use a second, short-range wake-up receiver for a node or cluster. Prapas et al. [30] use the same setting in a simulation where a node with no data can shorten the poll. A design that schedules after a wake-up or receives on several radios pays a different control and timing cost from the system modeled here.

**What one packet grants.** TS-LoRa [9] derives recurring slots at registration. Each frame ends with group feedback and the network size, which the nodes use to compute the next frame length. Its duty-cycle calculation includes the Gateway, and its test had separate gateways for joining and data. Global and Light [86] also broadcast multi-frame schedules, for bulk collection. Light repeats a grant in subsequent frames and Global encodes runs of frames with the same slot. They size the schedule from the data to collect and send feedback separately. LoRaHART [8] combines scheduled traffic, group feedback and contention for retries. The IEEE 802.15.4e low-latency mode [29] likewise combines a slot allocation with feedback for several nodes. These mechanisms motivate spending one control packet on many transmissions.

**How long access holds.** Haxhibeqiri et al. [10] use one reply to give recurring slots to one node and calculate the synchronization interval from load and the transmit-time limit of the Gateway. The Low-Power Wireless Bus [65] chooses the next round length from stream requests and packet capacity on a flooding network. LoRaMesher [66] sizes a superframe from the airtime of a manager, and an adaptive LoRaWAN Class B Beacon [71] sets the downlink period from device count and duty cycle. DSME-LoRa [39] negotiates a recurring slot through a request, response and notify exchange. Other schemes compute slots from shared periods [68]–[70] or let unregistered traffic compete in an open part of a cycle [40], [41], [51]. Wire v11 grants slots for one span at a time. The model's static comparator retains slots for its configured synchronization hold, so it can keep collecting updates across missed control packets.

<a name="recovery-lists-and-losses"></a>

**Recovery and link adaptation.** Shared cells and compact group encodings have precedents in minimal 6TiSCH [80] and scheduled LoRa [86]. Offset control that changes a link threshold after observed successes and failures is also used in cellular networks [38]. The SF rule here combines reception and unanswered polls with a loss floor. Its parameters and the role of rescue access are given in [Section 5](#5-adaptive-schedule).

**Freshness and feedback.** Age of information measures time since generation of the newest update at the receiver [4]. Age-aware scheduling can use the probability of a successful transmission and the change in age a transmission would produce [2], [3], [6], [37]. Those results depend on their arrival and feedback assumptions. Replacing or serving the newest update first can improve age [45], while keeping old records gives the application a different delivery service. Under an airtime limit, Badia and Munari [46] study feedback for a single source and Metin et al. [25] measure fresher LoRa updates without Gateway feedback in their configuration. DCCTA [22] uses slotted random access for age under a duty constraint. An ideal carrier-sense arm is a reference for the model. Actual LoRa channel activity detection has its own performance limits [84].

The [reference index](../references/README.md#literature-search) gives the search scope and which sources were read. The numbered references at the end preserve the distinction between full text, abstracts and records.

### Comparison with earlier designs

| Work | One radio at the gateway | Who gets a slot | SF | Acknowledgment | Protected schedule | Measured on air |
|---|---|---|---|---|---|---|
| Ngo et al. [13] | Yes | Every node, fixed | Fixed | None found | Yes | Yes, 3 nodes |
| Espera et al. [90] | Yes, an SX1262 | Every node, fixed | Fixed, SF9 at 250 kHz | None found | None found | Yes, 5 nodes |
| Coutinho et al. [14] | Yes | Every node, fixed | SNR margin and lost packets | Every few packets, no repeat | None found | Prototype |
| Piyare et al. [15] | Yes | A woken cluster or one addressed node | Fixed | None | None found | Yes, 9 nodes |
| Prapas et al. [30] | Yes | A woken cluster, without the nodes that report no data | One of two | None found | None found | No |
| Hashim et al. [36] | Not stated | Nodes in event state first, then the others | From distance | None found | AES-CCM on DATA, none found for the beacon | No |
| Zhong and Nie [16] | Yes | No slots | Fixed, SF7 | Each packet | LoRaWAN | Yes, 8 nodes |
| Nico [40] | One module for each channel, two built | A node that asked, for up to 15 cycles. The others share the first 216 s. | Fixed for each module, or the best one for the node | LoRaWAN, each packet, optional | Beacon encrypted with a network key | Yes |
| DSME-LoRa [39] | Yes, nodes with a common transceiver | A node that asked | One setting | Each packet, optional | Security of the standard, use not checked | Yes |
| Haxhibeqiri et al. [10] | No | Known period, first come, first served | LoRaWAN | None found | LoRaWAN, none found for the schedule | No, simulation. Built later with a concentrator [77] |
| Liu et al. [21] | No, 8 channels | Every node, each $`2^k`$-th frame (tested with one period) | Fixed | None | LoRaWAN | Yes, 20 nodes |
| J. Li [51] | Not checked | Periodic nodes. The others compete for slots that nobody owns. | Not checked | None in the abstract | Not checked | No, simulation |
| RT-LoRa [41] | Radio count unspecified | Slots for periodic flows | From beacon reception | Group for contention-free traffic | Not checked | No, simulation |
| LoRaHART [8] | No | Known periods | One step up for a repeat | Group bitmap | None found | Yes, 40 nodes |
| TS-LoRa [9] | One-channel radios, one for joins and one for data | Every node, from its address | One frame for each SF, a higher SF after lost contact | Group | LoRaWAN keys for DATA, none for the synchronization packet | Yes, 25 nodes |
| LA-EXP [18] | No | Group most likely to hold an event | Fixed | LoRaWAN | None found | No |
| This work | Yes | Announced and learned demand, free slots for the others | SNR and unanswered polls | One packet for a span | Signature and AES-CCM | One pair at close range |

**Table 1.** Related access schemes and their evidence. For [51] the source was the abstract.

## 4. System model

### Network and frame

One Gateway serves $`N\le128`$ registered Clients on one channel. Time is divided into frames of
$`T_{\mathrm{f}}=7.5`$ s, numbered $`k`$ within a Gateway session. A *span* is the
$`F`$ frames assigned by one Beacon, $`2\le F\le32`$, or 15 to 240 s. A pause may follow before the next Beacon.

![One Gateway with one radio, up to 128 Clients, and two packet types](figures/adaptive-architecture.svg)

**Figure 1.** Structure of the network.

Only two packets exist. Figure 2 shows their fields.

![Fields of the Beacon and of the DATA packet](figures/adaptive-packets.svg)

**Figure 2.** The packets of wire v11.

The Beacon goes out at SF9. Its table has $`n\le64`$ entries. An entry costs 9 bits, 7 for the Client and 2 for the SF, and
one bit in a list that gives its first frame. It stands for one slot, or it *repeats*: then it gives a slot in every
$`\kappa`$-th frame until the span ends, and 5 more bits hold $`\kappa`$. So a Client that reports every minute can have
four slots of a span of 240 s for the price of one entry. For many Clients with short periods a [compact list](#compact-list) takes the place of entries. With it a table has at most 62 other entries.
For the specified packet and timing budgets, the structural table capacity of a span is up to 128 slots without a list or 216 with one. The Beacon also acknowledges the span before: one bit for each of its
$`m`$ table slots and 8 bits for each of the $`o\le31`$ packets received in open slots. $`e`$ echoes
of 9 B confirm Clients that have just started ([Section
7](#7-delivery-and-security)). With $`R`$ repeating entries and a list of $`U`$ bits its size in bytes is

```math
B=108+\left\lceil\frac{46+F+10n+[R>0]\,(n+5R)+U+m+8o+32\,[o>0]}{8}\right\rceil+9e\le237 .\qquad(1)
```

Without a list $`U=0`$. With $`n_{\mathrm L}`$ members, $`U=12+8\lceil N/8\rceil+(2+\lceil\log_2C\rceil)\,n_{\mathrm L}`$ for the form with first frames in a cycle of $`C`$ frames, and
$`U=24+8\lceil N/8\rceil+(2+[\chi>1])\,n_{\mathrm L}`$ for turns in $`\chi`$ rounds. For 128 members this is 98 B with $`C=8`$ and 51 B with one round of turns.

A DATA packet with $`\ell_{\mathrm{p}}`$ bytes of payload has $`49+\ell_{\mathrm{p}}`$ bytes. It is sent in the
slot and at the SF that the Beacon gave, SF7 to SF10. The Beacon also gives the payload ceiling $`\ell_{\max}`$, and each slot has the length of a packet of that size. Slots $`\mathcal{S}_f`$ are allowed in frame
$`f`$ of the span when they fit together with the two reserved open slots:

```math
T_{\mathrm{B}}\,[f=0]+\sum_{i\in\mathcal{S}_f}\tau_i+2\tau_{\mathrm{R}}+T_0\le T_{\mathrm{f}},
\qquad \tau_i=T_{\mathrm{D}}(s_i,\ell_{\max})+140\ \mathrm{ms}+1.5\,(f+1)\ \mathrm{ms}.\qquad(2)
```

$`T_{\mathrm{B}}=T_{\mathrm{air}}(B,9)`$ and
$`T_{\mathrm{D}}(s,\ell_{\mathrm{p}})=T_{\mathrm{air}}(49+\ell_{\mathrm{p}},s)`$ are the airtimes of the two packets at
$`B_{\mathrm{w}}=125`$ kHz ([Section 3](#the-lora-link)). The 140 ms
cover the launch window, decryption, the hand-over to the application and the change
of the radio settings. The last term covers the clocks since the Beacon, 1.5 ms for each frame, under the assumption that the two clocks differ by at most 100 ppm. An open slot has the full 48 ms of a span of 240 s.
$`\tau_{\mathrm{R}}`$ is an open slot with 168 ms more, because a Client that missed the present
Beacon counts from an older one, up to 480 s ago, and does not know the launch time of the new one. $`T_0=1020`$ ms holds the 60 ms launch window of the Beacon, 340 ms for the
Clients to check the signature, 400 ms at the end, and 220 ms to sign the next Beacon and set the radio. The
time budgets are taken from the firmware. The processor of one pair of boards met them, and timing at the antenna is NOT MEASURED.

![The span of one Beacon without an airtime limit and at 1 %, each on its own time scale](figures/adaptive-frame.svg)

**Figure 3.** Wire v11 spans without an airtime limit and at 1 %, each on its own time scale. Orange is packet airtime, dashed and grey boxes are whole slots.

**Open part.** The time of a frame that the table leaves free is divided into slots at SF9 that
belong to nobody. A Client with a sample and without a slot of its own later in the span picks one at random. The model treats simultaneous transmissions in one open slot as a collision with no reception. The table never takes the last two slots of a frame. A Client that missed the Beacon
does not know the table. It uses only these two, after the end of the last span that it knows, if its boot is confirmed, that span was longer than two frames, and the launch window ends at most 480 s after the start of that Beacon. In frames whose number is a multiple of 3, or in each frame if the Beacon sets `often`, one [rescue slot](#open-slots-and-the-rescue-slot) at SF10 takes their place, for Clients that have heard no Beacon for more than 480 s.

A lost packet is known only at the next Beacon. The Client keeps the record
until a Beacon acknowledges it, and sends it at most once between two Beacons that it hears, as long as it tracks the attempt. It tracks the last [64 attempts](../en/SCHEDULED_LINK.md#open-slots), in table and shared slots together.

### Capacity

Table 2 follows from (1) and (2) with 32 B of payload (`ANALYTICAL`,
[`model_span_frame.py`](../../tools/model_span_frame.py)).

| | SF7 | SF8 | SF9 | SF10 |
|---|---:|---:|---:|---:|
| DATA airtime, ms | 143.6 | 256.5 | 472.1 | 862.2 |
| Slot in the first frame, ms | 285.1 | 398.0 | 613.6 | 1,003.7 |
| Slot in the last of 32 frames, ms | 331.6 | 444.5 | 660.1 | 1,050.2 |
| Table slots in the first frame of a span | 12 | 9 | 5 | 3 |
| Table slots in the second frame | 16 | 12 | 7 | 4 |
| Table slots in the last of 32 frames | 14 | 10 | 7 | 4 |

**Table 2.** Slots in a frame. Only the first frame holds the Beacon, here of 237 B.

Without an airtime limit, two frames hold 28, 21, 12 or 7 table slots in 15 s, with at least four open slots. At 1 % the Beacon is the bottleneck: it announces 8.5 table slots per 15 s, or 17.1 if each entry has four slots ([Section 6](#6-analysis)).

A network is overloaded when there are not enough slots for the samples. With the mean
reporting period $`T_i`$, the share $`\rho_i`$ of slots that deliver, and $`Q`$ slots that the Beacons can announce in a second,
there are two conditions to avoid that. The first is necessary, and the second if all samples use table slots. They do not promise that the slots of each
frame fit or that the age is low:

```math
\sum_{i=1}^{N}\frac{\tau_i}{\rho_iT_i}\le1,\qquad
\sum_{i=1}^{N}\frac{1}{\rho_iT_i}\le Q .\qquad(3)
```

### Objective

$`\Delta_i(t)`$ is the time since the newest accepted sample of Client $`i`$ was
taken. The objective is the mean normalized age, called age below:

```math
J=\frac{1}{N}\sum_{i=1}^{N}\frac{1}{\lvert\mathcal{T}_i\rvert}\int_{\mathcal{T}_i}\frac{\Delta_i(t)}{T_i}\,\mathrm{d}t .\qquad(4)
```

$`\mathcal{T}_i`$ is the time in which Client $`i`$ has power, because a Client
without power has no data to deliver. At power-on its age starts again from zero.

For a steady periodic source whose samples all arrive in generation order with a mean delay $`\theta_i`$, the
age is

```math
J_i=\tfrac12+\theta_i/T_i .\qquad(5)
```

In this steady state no schedule can bring the age below 0.5. In the study the age also
starts from zero at power-on, so a mean over short periods with power can be lower.
An improvement
factor close to this floor says little, so the tables give the ages as well.

## 5. Adaptive schedule

Algorithm 1 shows the Gateway of wire v11.

<img src="figures/adaptive-algorithm-gateway.png" alt="Algorithm 1. Choose the span and its table under the airtime limit, use a compact list if entries cannot serve the demand, send the Beacon and learn from each slot." width="620">

| Symbol | Meaning |
|---|---|
| $`k`$, $`f`$ | Frame number, and offset of a frame in the span. |
| $`F`$, $`G`$ | Frames of the span, and frames to the next Beacon. $`G>F`$ if a pause follows. |
| $`S`$, $`\kappa_i`$ | Slots that `Known` placed, with those of overdue Clients, due probes and steady slots, and distance in frames of the slots of a repeating entry. |
| $`\mathit{rep}`$, $`c`$ | Entries may repeat, and size of the largest affordable table. |
| $`\eta_i`$, $`c_i`$ | Frame in which the next sample of Client $`i`$ is due, as announced, and its period in whole frames. |
| $`p_i`$, $`w_i`$ | Frame of the last poll, and sent Beacons since `lastTurn`. Ordinary polls and unheard non-spare table slots update `lastTurn`. Rescue receptions and empty spare slots leave it alone, and dead-span undo can restore it. |
| $`\hat\lambda_i`$, $`q_i`$ | Learned samples per frame, and probability that a sample waits. |
| $`d_i`$ | Share of answered polls, the delivery byte divided by 255. The byte is updated by integer division as `(7*d + (answered ? 259 : 0))/8` on an answered poll or a counted due miss. |
| $`A_i`$, $`z_i`$ | Frames since the Gateway received the last accepted sample, and age in frames of the waiting sample: known if it was announced, else expected from the rate and the last poll. |
| $`W=16`$ | Beacons that a Client may wait before it comes first. |
| $`s_i`$, $`\psi(s)`$ | SF of the next slot, and least frames between two DATA of one Client at SF $`s`$ by its own limit. |
| $`C`$, $`\chi`$, $`\pi`$, $`\xi`$ | Common period of a list, rounds of a list with turns, and the position and round at which its turns go on. |
| $`\mathcal{E}`$ | Tag echoes. |

### Length of the span

Under an airtime limit the Gateway earns airtime at a constant rate. A Beacon of airtime
$`T_{\mathrm{B}}`$ is affordable once in

```math
\Delta k(T_{\mathrm{B}})=\left\lceil\frac{T_{\mathrm{B}}\,T'_{\mathrm{win}}}{(L-b)\,T_{\mathrm{f}}}\right\rceil\qquad(6)
```

frames. $`L`$ is the allowed airtime in the window $`T_{\mathrm{win}}`$, 36 s in one hour at 1 %,
$`b`$ is the burst of the airtime account ([Section 6](#airtime-account)), and $`T'_{\mathrm{win}}`$ is the window made 0.01 % longer for a fast clock. With two limits the longer time counts, and a span has at least two frames. The Gateway decides in three steps.

1. It tries $`F=2,3,\dots,16,18,\dots,32`$ and places the Clients with a known need in the frames, as many as the largest affordable Beacon can hold.
   The first $`F`$ that serves them all ends the search. That is judged at the last frame: no Client whose newest sample is due is left without a slot after it. $`S`$ counts all slots placed so far, also probes and steady slots. Up to 8 frames, one minute, it is taken. Without a limit this is $`F=2`$ in most cases.
2. If none serves them all, it also builds tables in which a Client with an announced sample repeats, with $`\kappa_i`$ equal to its period minus 0.1 frame, rounded up,
   or to the spacing that its own limit needs if that is longer. A complete one of at most 8 frames is taken as in step 1. Otherwise the Gateway takes from all tables the one with the largest

```math
V=\frac{S}{G^{2}} .\qquad(7)
```

3. The [compact list](#compact-list) is tried if the winning table still leaves known samples out or if few Clients announce.

In overload a Client waits for its turn in proportion to $`G/S`$, and what goes wrong, such as a lost packet or an unannounced sample, costs time in
proportion to $`G`$. The product is $`G^2/S`$. Against short spans speaks the fixed part of a Beacon, about 0.6 s at SF9. Up to one minute this reason is the stronger one: a
table that leaves samples out lets the queue grow. The square was chosen among several powers on development seeds.
If all 128 Clients wait with a sample at SF7, every power from 1.25 to 2.5 gives the same span at each of six limits from 0.5 % to 3 %. In other states [the span can differ](../../logs/test/iteration-100-score-exponent.md).
If the search remains incomplete, the Gateway also tries $`F=32`$ using the packet size cap. Its score includes any pause imposed by pacing. This can win below about 0.6 %.

The search does not read the present credit of the airtime account. It uses (6), the wait at the mean rate of the limit. The credit only decides when the Beacon may be sent.


### Who gets a slot

A Client with a predicted sampling time writes into each DATA packet how many frames remain until that sample: 1 means before
the next frame, 255 at least 255 frames, 0 unknown. Two announcements and the number of records between them give the period. One more bit says that another record is ready.

The Gateway fills the span in this order. A Client that does not fit is skipped and the next one is tried.

1. Clients that have waited more than $`W`$ Beacons, the longest wait first, one slot each, in all frames of the span.
2. Frame by frame, probes of silent Clients that are due, announced samples that are ready before the frame, and [Clients with random samples](#clients-with-random-samples). A Client is silent after two unanswered polls and 2
   expected samples without DATA, or 4 if its samples are random. It gets a probe when the time since its last poll reaches 15 % of its silence.
3. Other Clients without an announcement, by the index (8), each once. They do not make the span longer.
4. Clients that announced another ready record and are not silent, in turn, in each frame with room. This pass fills remaining room. The drain rule already makes a shorter spacing available in step 2 when the Client has backlog and its period minus 0.1 frame, rounded up, is less than two rests. The planner retries without drain when the winner is crowded and any Client meets that predicate ([ADR-128](../en/DECISIONS.md#adr-128---let-a-filled-queue-empty)).
5. Silent Clients whose probe is not due, in places that would stay empty, but not before a pause.

A list with turns has no groups 3 to 5. Groups 1, 4 and 5 have their own order. In groups 2 and 3 due probes come first, and the index gives the order of the samples. Equal ones follow by the longer wait and then by the registry.

```math
I_i=\sqrt{\hat\lambda_i}\,q_i\,d_i\,(A_i^2-z_i^2).\qquad(8)
```

For a further slot in the same span the factor $`A_i^2-z_i^2`$ is left out.
For announced samples $`q_i\in\{0,1\}`$. Otherwise the Gateway assumes random reports at the
learned rate, $`q_i=1-e^{-\hat\lambda_i(k-p_i)}`$. The index follows the Max-Weight idea [2], with the age after the poll as in [3]. WiFresh [6] and Liu et al. [37] use related products of
success probability and age. The square root of the rate was chosen on development seeds. The order hardly changes the mean age over the periodic plane ([Section 9](#rq3-parts)).

![Example of the slots of one span with eight Clients, and of a list with turns for twelve](figures/adaptive-slots.svg)

**Figure 4.** Example of a span in Rotation Mode, in Adaptive Mode with entries, and with a list whose members take turns. Rotation Mode is the reference for the selection.

### Compact list

**Why.** An entry costs at least 11 bits with its place in the frame list and its later acknowledgment. When many Clients report every minute, the Beacon is full while the frames are half empty: with 64 Clients at 60 s and
1 % it announced 5.2 slots in a frame that has room for about 11 (`MODEL`, one seed, [log](../../logs/test/iteration-093-development.md#compact-list)).
A list names a Client with one bit for each place of the registry, plus 2 bits for the SF of each member. It has two forms.

- **First frames.** All members share one period of $`C`$ frames, and each has its first frame in $`\lceil\log_2C\rceil`$ bits. $`C`$ is first the most common spacing of repeats, if at least three Clients share it, and then $`F`$. The planner admits a member while placing its first slot. It can include a Client with only one slot if its next would lie outside the span. Other Clients keep entries. These tables compete by (7).
- **Turns.** The members get no first frame. They take turns in registry order through the room that the entries leave, from where the last sent list with turns ended. Gateway and Clients compute the same slots from the Beacon with Algorithm 4.
  A turn is blind, so $`S`$ is then the slots of the entries plus the new samples that the turns are expected to find. This form is tried in two cases. In the first the best other table is incomplete and has fewer slots than 80 % of estimated eligible announced demand, with each Client limited by its own airtime rest. This estimate excludes Clients served by the irregular rule and silent Clients with a known due frame or at least six missed expected samples. Turns need a $`V`$ 1.2 times larger. In the second fewer than half of the Clients that delivered before announce a sample, not counting irregular ones and those silent for long. Then turns win without this comparison.

<img src="figures/adaptive-algorithm-turns.png" alt="Algorithm 4. Give the entries their slots, then let the members of the list take turns in registry order through the room of each frame." width="620">

Algorithm 4 abstracts the clock guard and the search for the list. [Traversal and slot budgets](../../src/common/protocol/span_schedule.h) Members are the announced Clients with a spacing of at most 32 frames and those without an announcement, a silent one of these until it missed six expected samples. Irregular Clients with the rule below and those that waited more than $`W`$ Beacons are no members. Those that waited longer get an entry first, and a table with turns that leaves one of them out is refused.
Without this condition turns could pass a Client without end ([Section 6](#bound-on-the-wait)). Members with less than a third of the highest rate take part in every second, 4th or 8th round. If no table with turns has won so far, the Gateway tries one
of 32 frames with a pause after it. If a selection takes longer than the 400 ms that are free before the signature, the next 32 tables have no list. If one of these also takes longer, the 32 after it come from Rotation Mode. The model has no such limit. The limits of 80 % and 1.2 were set on development seeds, and the second is a narrow choice ([Section 12](#12-threats-to-validity)).

### Clients with random samples

A Client whose last DATA announced no next sample is *irregular*. An empty slot says little about it, so three things differ.

- **Evidence.** An empty slot counts as a loss only for each 3 expected samples, and the Client is silent after 4 expected samples instead of 2, in both cases only with at least two unanswered polls. The rate comes from the mean interval, not from the mean of single rates, which is far too high for random samples.
- **Steady slots.** With a mean period of at most 32 frames it gets a repeating entry with one slot for each $`g_{\mathrm{s}}`$ expected samples, $`\kappa_i=g_{\mathrm{s}}/\hat\lambda_i`$ rounded and limited to 1 to 31. $`g_{\mathrm{s}}`$ is 0.15, or more
  if these slots would take over 60 % of the free time of a frame or 90 % of 128 slots. Most of them stay empty, and the Client checks its own limit before it sends.
- **Open slots.** The slower ones use open slots. The Gateway places an entry of an irregular Client only where 2.5 open slots for each sample expected there in a frame stay free, at most 8 and never so many that the longest steady slot has no room in a frame without a Beacon. Other entries and overdue Clients do not keep this room.

### Open slots and the rescue slot

A Client uses the open part when it has a sample and no slot in the rest of the span. It
waits a random number of frames below $`2^{\min(j,3)}`$ after $`j`$ spans in a row with unacknowledged attempts in open slots and then picks one of the open slots at
random. A record goes out at most once between accepted Beacons while the Client tracks the attempt. The first 31 packets eligible for open feedback with frame offsets 0 to 31 from the Gateway Beacon are encoded in the next Beacon. An attempt of an unconfirmed boot also needs its matching echo to count as acknowledged.

A Client that missed the Beacon does not know the table. It may use the last two open slots up to 480 s after the last Beacon that it heard, and then the rescue slot. Each use needs a waiting record and airtime of its own.

| Time since the last Beacon | Frames | Slot | Condition |
|---|---|---|---|
| Until 480 s, after the span | Without a rescue slot | One of the last two open slots, SF9 | Confirmed boot, last span longer than two frames. Launch window ends at or before 480 s after Beacon start. An attempt blocks retries while the Client tracks it. |
| 480 to 2,400 s | $`k\bmod3=0`$ or every frame if `often` is set | The rescue slot, SF10 | Count from Beacon end. Launch must be planned after 480 s. An estimate can extend the [limit to 4 h](../en/SCHEDULED_LINK.md#measured-clock). Draw the chance from `shift` in the last accepted Beacon. If unconfirmed, wait for the Client backoff to end. |

**Why.** The Clients at the edge of the SF9 Beacon carried the whole excess age with drifting links ([Section 10](#10-discussion)). They can still be heard at SF10. One SF10 slot takes the place of the two
reserved SF9 slots. The Client starts by its own clock, counted from its last Beacon, and aims at the middle of this room. The room covers a clock difference of 100 ppm for 2,400 s ([Section 6](#rescue-slot)). The Gateway listens in the whole room, also in a pause. The Gateway passes valid DATA to the application. The list of open acknowledgments ends at frame offset 31 from the Gateway Beacon.

**Why the Beacon tells the rule.** The model and the host tests count two colliding packets in one rescue slot as both lost. Collisions on air are NOT MEASURED. With wire v10 the slot had no random choice, so two Clients without a Beacon that both had a new record in every rescue frame lost all of them: 0 of 72 packets in a host test ([log](../../logs/test/iteration-093-development.md)). A slot in each frame with a chance helps many silent Clients, but takes SF9 slots from the others where nobody is silent. So three bits of the Beacon carry the rule. The slot comes in each 3rd frame by default. It switches to every frame at 10 % silent among known Clients. It switches back below 5 % or when no Clients are known. Known are the Clients that answered or were received in a rescue slot in the last 4 h. The chance is the largest of 1/2, 1/4, 1/8 and 1/16 with which at most two silent Clients send in one slot in the mean. For more than 32 silent Clients it stays at 1/16. The Gateway counts recent answers and uses the last transmitted rule during pauses. A Client that has measured its clock over at least 900 s may go on for up to 4 h. [Rescue rule](../en/SCHEDULED_LINK.md#rescue-slot) · [Clock estimate](../en/SCHEDULED_LINK.md#measured-clock)

### Data rate

The Gateway chooses the SF of each table slot with Algorithm 3. The figure abstracts which polls count as due and how their byte counters saturate. [Link and poll updates](../../src/common/protocol/demand_schedule.h)

<img src="figures/adaptive-algorithm-adr.png" alt="Algorithm 3. Smooth the SNR, correct the thresholds by the likelihood of each answer and miss, and choose the lowest SF that the corrected SNR allows." width="620">

$`\bar y_i`$ is the mean SNR of received DATA with weight $`\alpha=0.25`$,
$`\Gamma_\sigma`$ the assumed threshold of SF $`\sigma`$ (−7.5, −10, −12.5 and
−15 dB for SF7 to SF10), $`h=1.5`$ dB a margin before a lower SF, and $`b_i`$ the correction of the thresholds, from $`b_{\min}=-1`$ dB to $`b_{\max}=8`$ dB.

**Why.** A rule that counts each loss takes interference for a weak link, and answers with longer packets. With 10 % of the DATA lost at random the earlier rule moved $`b_i`$ to its limit.
Now a poll moves $`b_i`$ only as far as the margin leaves its result open. The SF decodes with probability $`u`$, by a curve of width $`\omega=1`$ dB, and a share $`\varphi=0.2`$ of the polls is assumed to
fail for other reasons. Each result gives a gradient step of $`\delta=0.5`$ dB on its likelihood ([Section 6](#correction-of-the-thresholds)).
At most two misses of a run count, and only if the next DATA has the same boot number. For announced samples all polls of one Client under one Beacon count as one miss, because they share that Beacon. One case escapes this rule: after DATA in a reserved open slot each later miss of the span counts ([ERR-295](../en/ERROR_LOG.md), open).

When the planner marks the table complete or the span exceeds two frames, the SF also needs $`\zeta=2`$ dB over the corrected threshold, because a lost packet waits for the next Beacon. For a short incomplete table it needs none, since a longer slot takes the place of others. Completeness comes from the planner and its fill rules.
Every two unanswered due polls in a row raise the SF of the next slot by one step. A silent Client gets SF10 when the number of its unanswered polls leaves 2 after division by 3. An SNR margin cannot show interference that hit only the lost packet.

### Dead spans

If the Beacon is lost for all Clients, every link looks bad at once. When three announced samples got no answer and no table slot was answered so far in a span, the Gateway acts as if no Client heard the Beacon and takes the span back. This is a heuristic, because silence does not prove it. At each dead frame end it restores the saved last poll, missed demand, last turn, delivery byte, unanswered count, due-poll count and last send time. It skips Clients that answered in the span. Rescue DATA updates the saved send time and keeps its link and eligible sample updates. At most two spans in a row are taken back. The next Beacon follows the span and any planned pause. Algorithm 1 omits counter saturation, the unheard table-slot path, frame-number wrap, selection budget fallbacks and Beacon deferral. [Gateway runtime](../../src/app/multiclient_link.cpp) · [Planner and undo](../../src/common/protocol/span_schedule.h)

## 6. Analysis

Sizes and times are `ANALYTICAL`, ages are `MODEL`. Nothing was measured.

### Definitions

| Symbol | Meaning |
|---|---|
| $`T_{\mathrm f}=7.5`$ s, $`F`$ | Frame, and frames assigned by a Beacon, 2 to 32. |
| $`n,\ m`$ | Entries of this table, at most 64, or 62 with a list. Table slots acknowledged, at most 128, or 216 if the table before had a list |
| $`o,\ e`$ | Open receptions acknowledged (at most 31), echoes for new boots (at most 6) |
| $`L,\ T_{\mathrm{win}}`$ | Airtime allowed in a window, 36 s in 3,600 s at 1 % |
| $`\sigma,\ b`$ | Watchdog reserve of 2 s; longest packet of the role $`+\,\sigma`$ |
| $`r=(L-b)/T_{\mathrm{win}}`$ | Rate of the account: Gateway 0.912 %, Client 0.920 % |

### Airtime account

The duty cycle of the European rules is a share of an observation time, one hour if nothing else is
stated [55]. A device that forgets its transmissions in a reset can exceed it. LoRaWAN counts its limit for
join requests from the last power-up or reset [56], and wire v8 stayed silent for one hour after each reset.

The account is a token bucket with rate $`r\le1`$ and depth $`b`$. It is empty after a reset, and each packet is charged in full at its start. A limit with a window of at most 60 s, or one too small for the bucket, uses a rolling account instead, which starts as if the whole limit were spent.

**Proposition 1 (token bucket).** On a single transmitter, assume each non-overlapping transmission is charged in full at its start, the refill rate in elapsed time is at most $`r`$, and each reset empties the bucket and keeps $`r`$ and $`b`$. The airtime in any window $`T_{\mathrm{win}}`$ is at most $`L=b+rT_{\mathrm{win}}`$.

*Proof.* Let the window start at $`t`$, and let a packet of length $`a`$, started at $`u<t`$, still run. After its charge the bucket held at most $`b-a`$, so at $`t`$ it holds at most $`b-a+r(t-u)`$. A reset only lowers the level. The packets that start in the window therefore use at most $`b-a+r(t-u)+rT_{\mathrm{win}}`$. The running packet adds $`a-(t-u)`$. The sum is $`b+rT_{\mathrm{win}}-(1-r)(t-u)\le L`$. Without a running packet it is at most $`b+rT_{\mathrm{win}}=L`$. ∎

The firmware admits the nominal airtime plus a watchdog reserve before requesting transmission and settles the charge after completion. It also reduces the refill rate to allow for a fast clock. Proposition 1 concerns the ideal bucket. With charges up to $`x`$ seconds ahead of RF start, a conservative bound uses a window of length $`T_{\mathrm{win}}+x`$, adding $`rx`$. The launch delay and RF airtime are NOT MEASURED.

### Length of a span

At a 1 % limit the nominal budget is $`rT_{\mathrm f}\approx68.4`$ ms per frame, so a Beacon of airtime $`T_{\mathrm B}`$ needs a span with $`T_{\mathrm B}\le rT_{\mathrm f}F`$. Let $`\lambda`$ be the slots wanted in a frame.

**Proposition 2 (bound).** For a wire v11 Beacon of at most 237 B without a list and without repeats, with $`n\le64`$ entries, $`m=n`$ acknowledged slots, $`o=e=0`$, $`2\le F\le32`$ and times in ms,

```math
605.1+\beta n+\gamma F\le T_{\mathrm B}\le 627.4+\beta n+\gamma F,\qquad \beta=6.258,\ \gamma=0.569,
```

where $`\beta`$ and $`\gamma`$ are rounded and the two constants are rounded outward from 605.184 and 627.371. Let the demand be a mean of $`\lambda`$ slots per frame. For the airtime calculation alone let $`F^*(\lambda)`$ be the shortest integer span with $`2\le F\le32`$ and $`n=\lceil\lambda F\rceil\le64`$. If the span exists, using the unrounded $`\beta`$, $`\gamma`$ and budget gives

```math
\left\lceil\frac{605.1}{rT_{\mathrm f}-\gamma-\beta\lambda}\right\rceil\le F^*(\lambda)\le\max\left(2,\left\lceil\frac{627.4+\beta}{rT_{\mathrm f}-\gamma-\beta\lambda}\right\rceil\right) .
```

*Proof.* At SF9, a 20.48 ms coded block accounts for 36 input bits. Thus $`\beta=11(20.48/36)`$ and $`\gamma=20.48/36`$. An entry with one slot costs 11 bits (9 for the entry, 1 in the frame list, 1 for its later acknowledgment) and a frame 1 bit. Rounding to bytes and symbol blocks gives the two constants, the extremes over all 2,015 pairs of $`n`$ and $`F`$ that fit in 237 B. Insert $`\lambda F\le n<\lambda F+1`$ into $`T_{\mathrm B}\le rT_{\mathrm f}F`$ and solve for $`F`$. The denominator is positive, because $`F^*`$ exists and the constant is positive. This gives the lower bound, and it shows that every $`F`$ from the upper quotient on is affordable while $`n\le64`$. If the quotient is below 2, the shortest span of two frames is affordable. If it exceeds 32 or needs more than 64 entries, it exceeds every admissible span and the bound holds. ∎

The search of the Builder skips the odd lengths above 16. Let $`s(x)`$ be the least number of 2, 3, ..., 16, 18, 20, ... that is not below $`x`$. These numbers go on beyond 32, because the upper bound can exceed 32. The search uses those up to 32. Let $`F_{\mathrm s}`$ be the shortest affordable length of the search with $`n\le64`$. If it exists, then with the two outer terms $`F_-`$ and $`F_+`$ of the bound

```math
s(\max(2,F_-))\le F_{\mathrm s}\le s(F_+) .
```

*Proof.* $`F_{\mathrm s}`$ is an admissible affordable span, so $`F_{\mathrm s}\ge F^*\ge F_-`$, and it is a length of the search. Every span from $`F_+`$ on is affordable while $`n\le64`$. So $`s(F_+)`$ is affordable, or it needs more than 64 entries or 32 frames and exceeds every admissible length. ∎ At 0.7 % and $`\lambda=1.01`$ the shortest length that airtime and entry count allow is 17 over the integers and 18 over the lengths of the search. $`F_{\mathrm s}`$ can be missing although $`F^*`$ exists: at 0.7 % and $`\lambda=64/23`$ only 23 frames are possible.

At 1 % the airtime calculation gives 10 frames for 1 to 2 slots per 15 s, 12 for 4, 13 for 6 and 15 for 8. The scheduler also checks which lengths it searches, the slot positions and the per-frame capacity.

An entry with $`j`$ slots costs $`16+j`$ bits instead of $`11j`$, but in a table with a repeat every other entry costs one bit more. With $`j=2`$ repeats pay if they are more than a fifth of the entries. The table shows the most slots in 15 s that a Beacon can announce if every entry has $`j`$ slots, $`o=e=0`$, over the span lengths that the Gateway searches (2 to 16 frames, then even lengths up to 32), with the entries and the frames that reach it.

| Limit | $`j=1`$ | $`j=2`$ | $`j=4`$ |
|---|---:|---:|---:|
| 0.5 % | 3.6 (57, 32 frames) | 4.4 (35, 32) | 7.8 (31, 32) |
| 0.7 % | 5.5 (61, 22) | 8.2 (53, 26) | 11.6 (32, 22) |
| 1 % | 8.5 (64, 15) | 11.8 (53, 18) | 17.1 (32, 15) |

More slots for each entry help little: the Client's own limit allows a slot at SF7 only every 5, 4 or 3 frames at the three limits. With equal $`j`$ the most is 8.4 with $`j=6`$ at 0.5 %, 11.6 with $`j=4`$ at 0.7 % and 17.9 with $`j=5`$ at 1 %.

**With a list.** A slot in the list costs one bit, its later acknowledgment, beside the fixed part $`U`$ of (1). The table shows the most slots in 15 s at SF7 and 32 B with $`n=o=e=0`$, in brackets the slots and frames that reach it. These are upper values from the airtime, the time of the frames and the number of members. A given set of Clients can get less.

| Limit | First frames, $`C=8`$, 64 members | 128 | Turns, 64 members | 128 |
|---|---:|---:|---:|---:|
| 0.5 % | 10.9 (174, 32) | does not fit | 14.4 (216, 30) | 13.5 (216, 32) |
| 0.7 % | 17.5 (192, 22) | 13.8 (180, 26) | 21.6 (216, 20) | 19.6 (216, 22) |
| 1 % | 21.3 (192, 18) | 20.9 (188, 18) | 30.9 (216, 14) | 28.8 (216, 15) |

The list raises what a Beacon can announce, not what a Client may send. Turns are blind, so a part of their slots stays empty.

Wire v8 announced 4.57 slots in 15 s at 1 % with the same account. Feedback takes a part of the Beacon: before airtime rounding, an additional open acknowledgment costs the equivalent of 4.55 ms once the open list is present, and an echo costs 40.96 ms, the equivalent of about 6.5 single-slot entries. At 1 % a wire v11 Beacon in 16 frames has 54 entries with $`o=16`$, $`e=1`$, 43 with $`o=31`$, $`e=1`$, and 10 with $`o=31`$, $`e=6`$.

If each Beacon is lost independently with probability $`\varepsilon`$, the next one that a Client hears comes $`\varepsilon/(1-\varepsilon)`$ spans later in the mean. So of two spans that serve every due sample the shorter one has the shorter wait after a lost Beacon. *Limits:* the table must also fit the frames in time, and the mean wait ignores the reserved open slots.

<a name="bound-on-the-wait"></a>

<a name="bound-on-the-wait-in-sent-beacons-with-completed-calendars"></a>

### Bound on the wait in sent Beacons with completed tables

The wait of a Client counts sent Beacons. It starts with the session, and again with each table slot that was not [taken back](#dead-spans) and with each authenticated DATA from it. The rank of a Client counts from its last turn. Neither DATA in a rescue slot nor an empty slot for older records renews this turn. The Builder first tries the Clients whose last turn is more than $`W=16`$ Beacons ago, the oldest turn first, with one entry of one slot for each, before it tries anything else.

**Proposition 3 (conditional bound).** In Adaptive Mode, fix the registry at up to 128 Clients and the payload ceiling at 32 B. Assume a single Gateway session, at least two frames between sent Beacons, an SF10 spacing $`\psi`$ of a Client of at most 33 frames and the full 32-frame search range. Assume completed spans. The Gateway follows the schedule of each counted Beacon to the end of its last frame. It counts the Beacons since the last turn of a Client in 16 bits, and we assume that this count wraps for no Client. This holds in any session of fewer than 65,536 sent Beacons, so in any session shorter than 11 days. Let the Clients have the same one-hour limit as the Gateway, with no separate dwell limit.

A Client is *overdue* if its last turn is more than 16 Beacons ago. The overdue Clients form the group. A Client of the group is *blocked* at a Beacon if fewer than $`\psi`$ frames passed since the last send time that the Gateway holds for it (`sent_`). The Builder may then refuse it a slot at SF10, though it can still place it, for example as an entry with a steady rate. In the group only DATA in a rescue slot can cause this. The *wait* starts and ends with the events above, so a rescue reception ends it but does not change the rank. A slot is *taken back* if the Gateway undoes the polls of its frame. It can do so at the end of a later frame of the span, and a later answer does not restore them.

Then the wait of each Client ends within the calculated number $`H_{\mathrm r}`$ of sent Beacons if no slot is taken back during the wait. If in addition no Client is blocked at any Beacon after the first 16 of this wait, it ends within $`H`$. With slots taken back, in whole spans or in a part of a span, the bounds are $`16+3(H_{\mathrm r}-16)`$ and $`16+3(H-16)`$.

| Airtime limit | SF10 spacing $`\psi`$ of a Client, frames | $`H`$, no Client blocked | $`H_{\mathrm r}`$, also with blocked Clients | $`H`$ with slots taken back | $`H_{\mathrm r}`$ with slots taken back | Longest wait in the hostile search | The same, two of three spans taken back |
|---|---:|---:|---:|---:|---:|---:|---:|
| 0.5 % | 28 | 21 | 48 | 31 | 112 | 18 | 21 |
| 0.7 % | 19 | 21 | 39 | 31 | 85 | 18 | 21 |
| 1 % | 13 | 21 | 33 | 31 | 67 | 18 | 21 |
| 2 % | 6 | 27 | 32 | 49 | 64 | 20 | 30 |
| No limit | 1 | 35 | 35 | 73 | 73 | 30 | 57 |

*Proof.* We follow one Client through its wait. *Entry.* Take the 17th Beacon after the start of the wait, and let no event have ended the wait before. The last turn of the Client is at least 17 Beacons old, so it is overdue. Its last send time is not later than the event that began the wait, and that lies at least one frame before the first of these Beacons. The 17th comes at least $`2\cdot16=32`$ frames after the first. So the last send time is at least 33 frames old, and the Client is not blocked. The same holds at each later Beacon. A Client whose wait began with rescue DATA or with an empty slot for older records kept its rank and can be in the group earlier. The Clients ahead can be blocked. Later entrants follow all of them. A slot for an entry of the group, or DATA in a table or open slot, removes a Client ahead. A rescue reception does not.

*Entries.* For each size of the feedback, up to 216 acknowledged slots, 31 open receptions and one echo, let the Builder reserve the airtime of the largest table that it permits. Let $`c_f`$ be the number of SF10 slots that fit in frame $`f`$ beside it. While fewer than $`\sum_fc_f`$ entries are placed, some frame holds fewer than $`c_f`$ of them, and each takes at most the time of an SF10 slot in this frame. So one more slot of any SF fits there. The guard of a slot depends on its frame but not on its Client, which keeps this count valid. Let $`g`$ be the smaller of the entry cap and $`\sum_fc_f`$. The Builder goes through the group by rank. It can skip a blocked Client at any time, even with an empty table, but it skips no Client that is free to send before $`g`$ entries of the group are placed. The time kept free for open slots and the repeats of Clients with random samples do not matter here, because both apply only after the group is placed. Within one session the rescue packet uses the room of the reserved open slots, which no table takes. After a restart the old grid can overlap the new one. [Frame grid](../en/SCHEDULED_LINK.md#frame-grid)

*Choice.* Let $`E`$ Clients of the group be free to send. The first pass ends early only at a table that serves the whole group, blocked Clients included, which needs room for at least $`E`$ slots. So the pass reaches every length in its order up to the first one that could hold $`E`$ slots at SF7. If no length ends it, it also reaches the table of 32 frames with a pause. These are the required candidates. The Builder may skip one without building it, but only if the most slots it could hold give no higher score than the best table so far, so the score of that table bounds it. Each of the others serves all $`E`$ free Clients or holds at least $`g`$ entries of the group, so its score is at least $`\min(E,g)`$ divided by the square of its largest gap. In both cases the best score after this candidate is at least this value. Repeats and list slots can only raise it. One rule can lower it again: a complete table of at most eight frames becomes the best one also with a lower score. It serves the group, so it holds at least $`E`$ slots, and only a length that could hold $`E`$ slots at SF7 can do this. Its score is at least $`E`$ divided by the square of the largest gap of its length. A table with a list that comes later in the search has to beat only this score. So the *floor* is the smaller of two values: the best guaranteed score among the required candidates, and the least $`E/G_{\max}^2`$ over the lengths up to eight frames that could hold $`E`$ slots at SF7, where $`G_{\max}`$ is the largest gap that the length allows. A table of turns replaces the best table only if it serves the whole group. Now take a table that leaves out the followed Client, which is free. If the guaranteed number $`g`$ of its length is the entry cap, it holds single slots of the group and nothing else: with fewer than 64 entries less than ten bits are left, and with 64 entries no list is allowed. Its score is therefore known, and it is ruled out if this is below the floor. For a length with a smaller guaranteed number nothing is ruled out, because a Client that waits for an SF10 slot can find no room where later ones at SF7 still fit. Every other table of entries, also with a list of first frames, places the group first and gives at least its guaranteed number. This says nothing about a table that leaves out blocked Clients only. Such a table can hold other slots after the group, but it serves the followed Client. A table of turns, with or without a pause after it, is refused if it leaves out any Client of the group, and a Client of the group is never a member of the list. So a chosen table of turns serves the whole group. A complete table of up to eight frames does so too.

*Older records.* The rule that lets a filled queue empty changes slots only after the group is placed. If the Builder drops the rule, it repeats the whole search without it, and the argument holds for that search.

*Count.* Let $`m(E)`$ be the least guaranteed number $`g`$ over all feedback sizes and all lengths that are not ruled out for $`E`$. A blocked Client is skipped, or it is placed once, in a later frame or at a lower SF, and then its entry counts too. All entries that are placed before the followed Client is skipped belong to Clients ahead of it. So at position $`p`$ it is served, or at least $`m(E)`$ Clients ahead of it are. If at most $`c`$ Clients are blocked, $`E\ge p-c`$, and the wait is at most $`w(p)=1+\max w(p-m(E))`$ over all $`E`$ from $`\max(1,p-c)`$ to 128 with $`m(E)<p`$, or 1 if there is none. $`w`$ is made nondecreasing in $`p`$. The value $`16+w(128)`$ is $`H`$ for $`c=0`$. A frame has at most one rescue slot, and a reception blocks its Client in the next $`\psi-1`$ frames only, so $`c=\psi-1`$ gives $`H_{\mathrm r}`$.

*Slots taken back.* Call a span *touched* if `DeadSpan` undoes polls at the end of at least one of its frames. It then puts back the last turn, the last send time and the other fields that empty slots change to their values from before the span, also for earlier frames of the span. Clients that answered in the span are left out, and the send time of rescue DATA stays. A table answer ends this for the later frames, but the span stays touched (`undone_`). So no Client behind the followed one gets ahead of it. While the followed Client still waits, a touched span keeps or improves its rank and costs one Beacon. `DeadSpan` counts the touched spans in a row and undoes nothing in the span after two of them. A clean step of the recursion therefore takes at most three sent Beacons, with up to two touched spans before it. This gives $`16+3(H-16)`$, and the same with $`H_{\mathrm r}`$. ∎

At 2 % the rule for short complete tables matters. With 16 overdue Clients at SF7 and an empty feedback, the table of five frames has 15 slots and scores 15/25. The complete table of six frames then replaces it with 16/36. This table serves all 16, so it does not show a wait beyond the old values of 24 and 29, which left this rule out. But the proof does not support them ([ERR-310](../en/ERROR_LOG.md#err-310---the-bound-on-the-wait-left-out-spans-taken-back-in-part)). At the other limits the rule changes no bound.

The proposition gives no bound near the rollover of the frame number, where the search can be shorter than 32 frames, or for tables of the simple rotation that replaces a slow search.

The [enumeration](../../tools/experiments/bounds/wait_bound.py) gives the calculated bounds. They include the 46 header bits of wire v11. With the 43 bits of wire v10 the bound at 2 % is 28, and 52 with slots taken back. The [hostile search](../../tools/experiments/bounds/wait_search.cpp) built 108,000 wire v11 tables without and 108,000 with spans taken back, from announced, silent, random and unannounced Clients, some with older records. No wait exceeded its bound. A further 108,000 tables, half of them with spans taken back, had DATA in rescue slots from Clients of the group, in up to every frame (1,200 Beacons for each of three SF patterns, three rescue patterns and five limits, seed 1). No wait exceeded even $`H`$, so $`H_{\mathrm r}`$ may be far from tight. In a last search `DeadSpan` of the firmware decided what is taken back, with an answer in the last table slot of a span, in a random one or in none (144,000 tables, half of them with the answer in the last slot, seed 1). At most two spans in a row were touched, and no wait exceeded the bounds with slots taken back. With whole spans never taken back, only parts of them, the longest wait was 22 at 0.5, 0.7, 1 and 2 % and 30 without a limit. So a part is enough to exceed $`H=21`$, and the premise on slots is needed ([ERR-310](../en/ERROR_LOG.md#err-310---the-bound-on-the-wait-left-out-spans-taken-back-in-part)). The wait ends with an assignment or an authenticated reception. It guarantees neither delivery nor a time on the clock through outages.

The condition on turns is needed. Before it was added, the Builder repeated the same table without end in a network of 128 Clients at 0.5 % and SF10: 30 frames, a list of 124 Clients with a sample every eight frames, and no entry, because the list left no airtime for one. Four Clients with a sample every 60 frames got no slot in 298 of 300 Beacons, all but the first two, and one of them got none at all. With the condition their longest wait is 17 ([log](../../logs/test/iteration-100-wait-trap.md)).

### Lower bound on the age

A *schedule* is any causal rule for who sends when and at which SF. It may know all sample times, power times, blockages and link margins, the fading of the present 15 s and the result of each past packet. It does not know whether a packet will arrive. Samples and power intervals are fixed in the comparison.

- **A1.** A Client starts at most one packet in each frame of the specified 7.5 s grid.
- **A2.** A packet arrives with probability at most $`p_s(M+Z)`$, the reception curve of the model at the link margin $`M`$. $`Z`$ is standard normal, drawn for each Client and 15 s. The fades are independent across Clients and fading intervals. The same curve bounds each conditional reception probability given the fade, the transmission choices and the outcomes already revealed.
- **A3.** Under a limit, charged airtime in the measured intervals is bounded on each path by $`B_i`$.

**Proposition 4 (bound).** For given sample, power and blockage times, every schedule with A1 to A3 and all prices $`\mu_i\ge0`$,

```math
E[J]\ge\frac1N\sum_{i=1}^{N}\frac{V_i(\mu_i)-\mu_iB_i}{\lvert\mathcal T_i\rvert}.
```

$`J`$ is the age (4) and $`\mathcal T_i`$ the simulation time with power. $`B_i`$ is an upper bound on the charged airtime in that time. $`V_i(\mu)`$ is the smallest mean of (age integral)$`/T_i+\mu\,\cdot`$ (airtime) for Client $`i`$ alone.

*Proof.* Give each Client an independent collision-free link, immediate feedback, and the upper reception probabilities of A2. On these links the packets arrive independently of each other, given the fades. Each original schedule can be imitated on them: take the packets in the order in which their results become known, and discard each received one with the probability that leaves the conditional reception probability of the original schedule. The kept results have the law of the original schedule, and the links received at least these packets, so the relaxed optimum is no larger. A cap on the marginal probability alone would not be enough for this step. For each Client the age integral divided by its period is at least that same quantity plus $`\mu_i(\mathrm{airtime}-B_i)`$. Minimize the priced objective without the per-path airtime budget. The feasible policies and the cost then separate by Client, since the other Clients give no information about its fade. Divide each term by its powered time and take the mean. ∎

The program estimates the priced optima by backward induction over frames. It distinguishes sending an older available sample at the start of a frame from waiting for a new sample. It uses a finite history and 10 Gauss–Hermite nodes for the fading integral. These values are numerical estimates of the relaxation. The quadrature has no certified error bound here. The ALOHA columns are descriptive references, since unrestricted random access can attempt more than one packet per frame.

| Clients, limit | Every packet received | **Relaxation estimate** | Greedy, no Gateway | Adaptive | Static TDMA | Better ALOHA |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 16, 0.5 % | 0.501 | **0.508** | 0.539 | 0.577 (1.14) | 0.573 (1.13) | 0.613 (1.21) |
| 16, 1 % | 0.501 | **0.501** | 0.502 | 0.531 (1.06) | 0.534 (1.07) | 0.536 (1.07) |
| 64, 0.5 % | 0.501 | **0.517** | 0.568 | 0.628 (1.22) | 0.620 (1.20) | 0.826 (1.60) |
| 64, 1 % | 0.501 | **0.504** | 0.511 | 0.549 (1.09) | 0.565 (1.12) | 0.686 (1.36) |
| 64, no limit | 0.501 | **0.501** | 0.502 | 0.529 (1.05) | 0.552 (1.10) | 0.677 (1.35) |
| 128, 0.5 % | 0.501 | **0.516** | 0.566 | 0.742 (1.44) | 0.645 (1.25) | 0.991 (1.92) |
| 128, 0.7 % | 0.501 | **0.507** | 0.528 | 0.586 (1.16) | 0.618 (1.22) | 0.874 (1.73) |
| 128, 1 % | 0.501 | **0.503** | 0.509 | 0.554 (1.10) | 0.601 (1.19) | 0.845 (1.68) |
| 128, 2 % | 0.501 | **0.501** | 0.503 | 0.538 (1.07) | 0.592 (1.18) | 0.845 (1.69) |
| 128, no limit | 0.501 | **0.501** | 0.502 | 0.535 (1.07) | 0.591 (1.18) | 0.845 (1.69) |
| 64, 1 %, lost Beacons, blockage | 0.729 | **0.731** | 0.746 | 0.817 (1.12) | 0.821 (1.12) | 0.944 (1.29) |
| 64, 2 %, power on and off | 0.497 | **0.498** | 0.499 | 0.530 (1.07) | 0.548 (1.10) | 0.619 (1.24) |
| 64, 2 %, weak links | 0.501 | **0.503** | 0.510 | 0.579 (1.15) | 0.598 (1.19) | 0.762 (1.52) |

Geometric means over seeds 1 to 5, also used for tuning, in parentheses the ratio to the numerical estimate in the Relaxation estimate column. "Better ALOHA" is the younger form. [Rows](../../logs/test/iteration-090-wire-v9-bound.csv) · [program](../../tools/experiments/bounds/README.md)

In the periodic cells with permanent power and no blockage the estimates are close to the floor of 0.5. In the loss-and-blockage cell the estimate was 0.731. "Greedy" knows each result at once, has no collisions and no Gateway limit. Its age is within about 2 % of the estimate in the tested cells at 1 % or more and without a limit. At 0.5 % the limit of the Clients opens a gap of up to 10 % between the two. The adaptive age is 5 to 10 % above the numerical estimate in the periodic plane cells evaluated at 1 % or more or without a limit, 7 to 15 % in the three changed cells, and 44 % with 128 Clients at 0.5 %.

*What the bound shows.* Proposition 4 gives a lower bound under A1 to A3. The numerical estimate of it has no certified error. It does not show that the adaptive schedule is near the best one. A periodic report has a mean age of at least 0.5 with any access, and in most cells the estimate is close to this floor, so the ratio of whole ages looks small in any case. With 128 Clients at 1 % the adaptive age of wire v9 is 0.554 and the estimate 0.503. The absolute excess over 0.5 is 0.054 periods for the schedule and 0.003 for the relaxation estimate. Their difference is 0.051 periods, or 94 % of the schedule's excess. How much of it a real Gateway could remove is unknown. The adaptive column of the table is wire v9. In the [confirming run of wire v10](#cost-and-service), on seeds 9900 to 9939, the geometric mean age is 0.539 with 16 or 64 Clients at 1 %, 0.543 and 0.532 with 128 at 1 and 2 %, and 0.524 and 0.531 with 64 and 128 without a limit. That is 5 to 8 % above the estimates. With 128 Clients it is 0.572 at 0.7 % and 0.689 at 0.5 %, 13 and 34 % above. The seeds differ from those of the table, so this is no paired comparison.

The estimate leaves out the airtime limit of the Gateway, the Beacons, the shared channel and the delay until a result is known. A price on the shared channel would hardly raise it: 128 Clients make 4.05 samples in a frame in the mean, and their SF7 packets take 0.58 s of 7.5 s. The cost that is left out is the feedback, and a bound with it needs a model of what a Beacon must carry. We do not have one.

The quadrature has no certified error. In three cells with seed 1, 20 and 40 nodes in place of 10 changed the estimate by at most 0.0003. The values need the fading and the seeds of the model. Among the 325 archived arm and seed results none fell below the estimate. The smallest ratio rounded to 1.02.

### Reserved open slots

This proposition covers confirmed Clients using stale SF9 access after their last known span, outside rescue frames. The last span must be longer than two frames, and the launch window must end at or before 480 s after Beacon start.

**Proposition 5 (reserved open slots).** For a tagged sender that missed the Beacon, let the number of other such contenders be Poisson with mean $`\varepsilon\nu`$, where $`\nu`$ is the mean number of samples that the Clients take in one frame, $`\varepsilon`$ is an independent miss probability, and samples left from earlier frames are not counted. Assume independent uniform slot choices, including those of $`h`$ Clients that heard the Beacon and choose among all $`s`$ open slots. The Gateway must be listening in the reserved open slots. Without capture a Client that missed the Beacon succeeds with probability

```math
q\,e^{-\varepsilon\nu/2}(1-1/s)^h ,
```

where $`q`$ is the probability that a packet without collision arrives.

*Proof.* Each of the $`K`$ other Clients that missed the Beacon avoids the slot with probability 1/2, and $`E[2^{-K}]=e^{-\varepsilon\nu/2}`$. Each of the $`h`$ avoids it with probability $`1-1/s`$. ∎

| Clients ($`\nu`$), $`q=0.97`$, $`h=0`$ | $`\varepsilon=0.03`$ | 0.11 | 0.35 | 1 |
|---|---:|---:|---:|---:|
| 16 (0.51) | 0.963 | 0.943 | 0.888 | 0.753 |
| 64 (2.03) | 0.941 | 0.868 | 0.680 | 0.352 |
| 128 (4.05) | 0.913 | 0.776 | 0.477 | 0.128 |

The Poisson illustration assumes independent misses. A common Beacon outage can make losses correlated across Clients. With $`s=8`$ and $`h=2`$ each value falls by 23 %. *Limits:* repeats are not counted. A Beacon acknowledges 31 open receptions; with a Poisson mean of 24 in a span 0.8 % get no acknowledgment, with 31 it is 7 %.

### Rescue slot

The room of the two reserved open slots is 1,656.128 ms at a 32 B ceiling. The SF10 packet takes 862.208 ms, the usual slot budget 140 ms (launch of the Client 60, receive work 60, retune 20) and the launch of the two Beacons that the devices count from 120 ms. The slack is

```math
1656.128-862.208-140-120=533.920\ \mathrm{ms},
```

or 266.960 ms on each side before adding the Beacon launch allowance. We allow one difference of at most 100 ppm between the clocks of a Client and the Gateway, in either direction. After 2,400 s this is 240 ms, so 26.960 ms stay free on each side. At a 1 B ceiling the slack is 493.0 ms and 6.5 ms stay free, at 64 B 574.9 ms and 47.4 ms. So 2,400 s hold for every ceiling. A [clock estimate](../en/SCHEDULED_LINK.md#measured-clock) extends the limit up to 4 h with the same room. *Limits:* these are budgets. Launch, retune and receive times and the clock difference are NOT MEASURED.

### Correction of the thresholds

Let $`x`$ be the corrected margin in dB at the SF of a poll and $`u=1/(1+e^{-x/\omega})`$ the assumed chance that this SF decodes ([Algorithm 3](#data-rate)). The rule expects an answer with probability $`(1-\varphi)u`$. Given a loss, the SF was too low with probability $`(1-u)/(1-(1-\varphi)u)`$.

| Corrected margin $`x`$, dB | −3 | 0 | 1 | 2 | 3 | 5 |
|---|---:|---:|---:|---:|---:|---:|
| $`u`$ | 0.05 | 0.50 | 0.73 | 0.88 | 0.95 | 0.99 |
| Probability that the SF caused a loss | 0.99 | 0.83 | 0.65 | 0.40 | 0.20 | 0.03 |
| Step after a loss, dB | +0.02 | +0.17 | +0.19 | +0.14 | +0.08 | +0.01 |
| Step after an answer, dB | −0.48 | −0.25 | −0.13 | −0.06 | −0.02 | −0.00 |

If polls are answered with probability $`\rho`$, the mean step is $`\delta\,(1-u)\,((1-\varphi)u-\rho)/(1-(1-\varphi)u)`$. For $`\rho<1-\varphi`$ the correction rests only where $`(1-\varphi)u=\rho`$, at a margin of 1.9 dB for $`\rho=0.7`$ and 1.1 dB for 0.6. For $`\rho\ge1-\varphi`$ it falls slowly to −1 dB. If more than a fifth of the polls fail for reasons that no SF can repair, it still rises, but slowly at a large margin.
*Limits:* $`\omega`$, $`\varphi`$ and $`\delta`$ are settings, not measured values. The balance assumes independent polls, a fixed SNR and no clipping. The simulated radio also has a logistic curve, so the model favors this form.

### Announced samples

Let $`\rho>0`$ be the true time from the reference frame start to the announced sample, and let $`e`$ be the timing error in that interval. Consider a valid, unsaturated hint $`g=\lceil(\rho+e)/T_{\mathrm f}\rceil`$. For a source with a fixed period $`T`$, the Gateway extrapolates by an integer period $`c`$ in frames. Index the announced sample by $`j=0`$ and later samples by $`j=1,2,\dots`$.

**Proposition 6 (prediction error).** The difference between the predicted and true frame indices of sample $`j`$ is strictly less than
$`1+\lvert e\rvert/T_{\mathrm f}+j\lvert c-T/T_{\mathrm f}\rvert`$.
If $`c=T/T_{\mathrm f}`$ and the phase is uniform independently of a fixed displacement $`e`$ with $`\lvert e\rvert<T_{\mathrm f}`$, the probability of a one-frame error is $`\lvert e\rvert/T_{\mathrm f}`$.
In a stable, zero-clock-error stream with a period of 1 to 254 frames, the integer estimate lies between $`\lfloor T/T_{\mathrm f}\rfloor`$ and $`\lceil T/T_{\mathrm f}\rceil`$ once initialized from a valid pair of announcements, provided subsequent updates also use valid pairs from that stream.

*Proof.* Subtract $`\lceil(\rho+jT)/T_{\mathrm f}\rceil`$ from $`\lceil(\rho+e)/T_{\mathrm f}\rceil+jc`$ and apply $`\lvert\lceil x\rceil-\lceil y\rceil\rvert<1+\lvert x-y\rvert`$. For the fixed-displacement case, a phase within $`\lvert e\rvert`$ of the relevant frame boundary changes the rounded value. For learning, $`m`$ samples of the same stream span $`D=\lfloor mT/T_{\mathrm f}\rfloor`$ or $`D=\lceil mT/T_{\mathrm f}\rceil`$ announced frames when the record numbers track those samples. Thus $`D/m`$ lies between the adjacent integers around $`T/T_{\mathrm f}`$. Smoothing the reciprocal rates and then rounding the period preserves this interval. ∎

The firmware clamps overdue hints to 1 and ignores the far hint at 255. The last usable hint is 254 frames (31.75 min). For an unchanged fitted period the extrapolation can add up to one frame of error per period when the period is off the grid. The fixed-displacement example does not give a loss probability for clocks whose error depends on the elapsed time. Before initialization, after a changed stream or when the rate update falls back to reception times, the period guarantee does not apply.

### What is known from others

The account is a token bucket, and Proposition 1 is the bound of a $`(\sigma,\rho)`$ flow [57] with an empty start. Proposition 5 is slotted ALOHA in a frame. A price for each source is a standard relaxation. That the newest sample first minimizes the age is known from Bedewy et al. [45]. Propositions 1, 2, 5 and 6 are elementary and are here for completeness. The results of this work are the computer-assisted bound on the wait of this scheduler (Proposition 3) and the numerical reference of Proposition 4.

<a name="7-delivery-and-security"></a>

## 7. Protocol and delivery

<img src="figures/adaptive-algorithm-client.png" alt="Algorithm 2. Check the Beacon, read the acknowledgments, and use an assigned, open or rescue slot in wire v11." width="620">

Algorithm 2 abstracts rest checks, the retry limit and queue policy, boot rotation after loss of reference, and the end of the clock estimate. [Client runtime](../../src/app/multiclient_link.cpp) · [Queue](../../src/app/payload_queue.cpp) · [TX admission](../../src/common/radio/radio_driver.cpp)

The Gateway can acknowledge a record that its application accepted, persisted, recognized as a repeat or chose to discard. If the Client misses the acknowledgment, it can retry a record still in its queue. The Gateway can recognize a repeat within its retained sequence windows. Refused samples leave gaps in those windows. The application can also check the measurement ID across retries. Delivery under loss on air is NOT MEASURED.

While stored records are eligible, the default queue gives them four DATA turns after a held sample and at least one after a newer stored record. When an attempt ends without an ACK, a retained record goes to the tail. Rescue uses no turn. It takes an eligible held sample first, otherwise the current latest if eligible, with the queue head as fallback. A stored record refused for its size keeps its place and its turn. After such a refusal the Client passes over all stored records too large for this limit. Several records can wait for one Beacon, and each acknowledgment belongs to one attempt in a table or open slot. [Queue rule](../en/DECISIONS.md#adr-126---give-stored-records-turns)

The stock firmware keeps eight records in flash. It removes acknowledged records in one write. On overflow it refuses the new sample. Only the stock sampler then holds that sample in RAM by itself, until its ACK, replacement or reset. An application has to do this for its own samples. The one-place `LATEST_VALUE` queue replaces the old value and spends no DATA turns on a store backlog. After an outage the number of the newest record is far ahead of the older ones, so the
Gateway keeps four windows of record numbers for each Client to recognize their repeats.

- **Beacon.** An ECDSA P-256 signature covers the generation, the session
  number, the header and the body. A Client accepts a Beacon only if its session
  is not older than one that it has confirmed, and if it fits the grid. The
  first Beacon after a start sets the time reference. Its table is not used, but the rescue slot can follow it. [Full check](../en/THREAT_MODEL.md)
- **DATA.** AES-128-CCM with a key derived from the Client key, the generation,
  the epoch of the session and a boot number. The whole header and the clear part in front of the record are authenticated.
- **Boot number.** The Client counts it up and stores it in flash before the first
  transmission after a reset, and counts it up again when it loses the time
  reference. The pair of boot number and frame number is the CCM nonce and never
  repeats, since a Client seals at most one packet for each frame. The Gateway refuses a lower boot number.
- **Open slots.** They need the same keys. A stranger can disturb them, as any slot, but gets nothing accepted. One Client gets at most one
  packet accepted in each frame.
- **First contact.** A new boot is confirmed when the Beacon repeats the first
  8 B of the tag that the Client sent. Before that an acknowledgment bit alone
  does not remove a record, because old Beacons could be replayed. Until the
  confirmation the Client pauses longer after each attempt, separately for table slots and open slots. A Beacon
  carries up to six echoes.

A Client sends its first DATA of a boot without proof that a live Gateway is present. A replayed Beacon can
therefore trigger transmissions, which the pauses limit. In the rescue slot one signed Beacon is enough also for a boot that is not confirmed, because these Clients carry most of its gain. [Threat
model](../en/THREAT_MODEL.md)

## 8. Experimental design

The central experiment compares wire v11 with tuned static TDMA in networks where several disturbances occur together. Plan 9 supplies the confirming comparison. The stable periodic grid and later component runs show how the same design behaves with different traffic and with parts of the rule changed. All of those results are `MODEL`. The [claims register](CLAIMS.md) names the evidence and its scope, and the [reproduction guide](EXPERIMENTS.md) links commands, versions and the archived rows.

### Static TDMA

Static TDMA packs fixed slots into the frame and reserves time for its sync only in frames that carry that timing Beacon. The baseline learns the nominal reporting periods and initial link SNR before the run. It has no sampling phases, later link states or uplink outcomes. Clients use their previous valid sync until its hold expires and repeat records blindly. In Plan 9 a Client reads its queue at launch. The table can enforce the Client's minimum airtime spacing when assigning successive slots. The engine and archived results use calendar identifiers for this baseline.

The slot of Client $`i`$ has duration $`l_i`$, the airtime for DATA at the ceiling plus 140 ms and the clock guard. The guard is 32 or 200 µs for each second of hold $`H`$ in Plan 9. The fixed SF starts from the smallest one with 3 dB margin at the initial SNR over the unshifted thresholds, plus the tuned number of steps, up to SF10. The following is the base table construction from Plans 7 and 8. Plan 9 adds the optional spacing constraint and fits the launch to the hold.

```text
q = max(r_sync, ceil(D / 7.5 s))                         # r_sync: the paced spacing of a sync, see below
step[i] = T[i]^w * l[i]^v,  turn[i] = step[i] * i / N,  i = 1..N
for each frame f = 0, 1, ...
    at   = 955.424 ms if f mod q = 0, else 0 ms          # sync, signature check
    stop = 6820 ms if (f + 1) mod q = 0, else 7500 ms    # time to prepare the next sync
    while some Client has at + l[i] <= stop
        i = the one of them with the smallest (turn[i], i)
        slot of i = [at, at + l[i]);  at += l[i];  turn[i] += step[i]
In its slot Client i
    stays silent without a valid sync (hold)
    sends a waiting record, each at most 1 + R times (repeat), if its airtime allows it (credit)
```

A sync at SF9 takes 615.424 ms. Its airtime spacing in frames follows
$`r=\lceil aW/((L-A)\cdot7.5\,\mathrm{s})\rceil`$, with packet airtime $`a`$, window $`W`$, limit $`L`$ and reserve $`A`$ of the [airtime account](#airtime-account). Without a limit, the spacing is one frame. Frame 0 begins at 15.160 s even if its sync lacks credit. With a queue, the policy can use a held sample and can make room in a full queue by dropping a record that it already sent. The adaptive Client retains an accepted record until acknowledgment. The depth and availability of the held sample are matched, and these retention rules affect age and delivery. Every generated sample, including a refused one, is in the denominator for delivery.

### Networks and tuning

Plan 9 used 20 joint cells and 24 evaluation seeds per cell. Ten cells had airtime limits below 1 % and ten had limits of 1 % or more. The same nominal limit applied to both roles. A stress cell varied Client count, the mix of fast and slow sampling periods, SNR threshold shift, link walk, interference bursts, extra control loss, capture and the share of weak Clients. Weak Clients started in the SF10 link band and the rest in SF7. Each stratum used the same five weak shares. The first pass used length-independent decoding and the second used length correction. Eight extra cells varied only weak share at the two selected base networks, outside the headline. These are designed stress conditions with unknown prevalence on air. [Plan and scenario generator](../../tools/experiments/configs/STUDY_PLANS.md#scenarios-and-arms)

Each simulation ran for 24 h with a 4 h warm-up, 32 B records, periodic sampling with random phases, continuous power, 1 dB fading and a modeled Client clock error of 16 ppm. The arms shared traffic and channel inputs by seed. Both wire formats were run with the same planner, launch-time queue selection and queue policy, in newest-only mode (model depth 0) and at the default depth of eight records. The wire v10 arm used the older rescue rule. [Run settings and freeze](../../logs/test/iteration-095-plan-9.md)

The adaptive arm used one rule across the cells. For static TDMA, the search selected repeats, SF steps, weights for period and slot length, hold, sync interval, clock guard and use of the airtime constraint in the table. Six searches evaluated their candidates on the first three tuning seeds, the best 12 on the first eight and the best four on all 20. The lowest mean log age among finalists determined the setting for each cell and queue depth, before evaluation. The freeze and the engine revisions are recorded separately. [Tuning plan](../../tools/experiments/configs/STUDY_PLANS.md#calendar-tuning)

### Outcomes and statistics

The primary outcome is the mean age over Clients in reporting periods (4). Delivery, age on arrival, airtime and the share of time above two reporting periods describe service that the mean can hide. For cell $`c`$ and seed $`s`$ the paired log ratio is $`d_{cs}=\ln(a^{\mathrm{adaptive}}_{cs}/a^{\mathrm{other}}_{cs})`$. Exponentiating its mean gives the geometric mean age ratio, with equal weight for each cell. Values above 1 mean older data for adaptive TDMA.

The headline uses the eight-record queue against tuned static TDMA in all 20 joint cells. The prespecified rule uses the unrounded upper endpoint: below 1 gives “better”, from 1 through 1.05 gives “level”, and above 1.05 gives “worse”. The lower endpoint has to exceed 1 to say the data are older. The interval over seeds uses the mean log ratio across the cells for each seed, then a Student t interval over the 24 paired seeds. This keeps the dependence among cells that share a seed. The interval over networks instead averages over seeds within each cell and pools within the two strata. The single-cell comparisons use Student t intervals over seeds with a Bonferroni adjustment across the 867 secondary comparisons. The headline interval estimates the ratio for these networks, while the interval across cells reflects their variation under the generator. Neither measures how often these conditions arise on air. [Analysis plan](../../tools/experiments/configs/STUDY_PLANS.md#seeds-analysis-and-reporting)

### Development comparisons

The stable grid uses 16, 64 or 128 Clients and limits from 0.5 to 10 % or no limit. A Client reports every 60 s with probability 0.2 and every 900 s otherwise. Variations include load, packet length, spread periods, random samples, lost DATA and Beacons, weak or drifting links, blockage, interference, different receiver thresholds and fading. The grid and its evaluation seeds were known when wire v11 was run on it. The normal comparison there keeps only the newest sample. [Basic networks](../../logs/test/iteration-101-basic-networks.md) · [Channel and policy settings](../../tools/experiments/engine/README.md#model-assumptions)

The joint ALOHA follow-up uses the Plan 9 networks with development seeds and tunes delay, SF and repeats. ALOHA has no grant or feedback, can use capture and was tuned both per network and across the whole set. Some tuned settings discard old samples. The comparisons using equal capture thresholds also keep the other differences in the model, including different handling of overlaps, queue retention and receive turnaround. [ALOHA conditions](../../logs/test/iteration-102-aloha.md)

The second simulator was written from the wire v9 schedule description without sharing the engine code. It covers stable periodic networks. A follow-up uses a more detailed static table and checks the effect of mismatched decoding curves. [Independent model](../../tools/independent_model/README.md) · [Retuning and matched curves](../../logs/test/iteration-102-calendar-retuned.md)

## 9. Results

### Wire v11 in unseen networks (Plan 9)

**Tuned static TDMA gives younger data under joint disturbances.** In 20 networks with joint disturbances that the rule had not seen, the geometric mean of the paired age ratios, wire v11 with the default queue to tuned static TDMA, is 1.8126 [1.7420, 1.8859] over the seeds, and [1.4119, 2.3269] over the scenarios. The prespecified verdict is "worse" over both intervals. Both lower endpoints exceed 1.

Plan 9 is the confirming study of wire v11 (`MODEL`). It compares the frozen rule with static TDMA tuned for each cell and with wire v10, in 20 new cells with joint disturbances: ten below a Gateway limit of 1 % and ten from 1 % on. Each cell has 24 paired evaluation seeds, and the tuning used 20 others. Scenarios, seeds and the verdict rule were fixed before the run. All arms model a Client clock error of 16 ppm, and both wires have the same planner and queue rule. [Plan](../../tools/experiments/configs/STUDY_PLANS.md#iteration-095-plan-9)

| Queue | Against | Cells | Geometric mean of the age ratios, 95 % interval | v11 younger / older / open |
|---|---|---|---:|---:|
| Eight records | Tuned static TDMA | All 20, headline | 1.813 [1.742, 1.886] | 0 / 18 / 2 |
| Eight records | Tuned static TDMA | Ten below 1 % | 1.930 [1.732, 2.150] | 0 / 10 / 0 |
| Eight records | Tuned static TDMA | Ten from 1 % on | 1.703 [1.545, 1.876] | 0 / 8 / 2 |
| Eight records | Wire v10 | All 20 | 0.519 [0.486, 0.554] | 18 / 0 / 2 |
| Newest only | Tuned static TDMA | All 20 | 1.451 [1.360, 1.549] | 2 / 14 / 4 |
| Newest only | Tuned static TDMA | Ten below 1 % | 1.585 [1.449, 1.733] | 0 / 8 / 2 |
| Newest only | Tuned static TDMA | Ten from 1 % on | 1.329 [1.247, 1.416] | 2 / 6 / 2 |
| Newest only | Wire v10 | All 20 | 0.574 [0.541, 0.608] | 18 / 1 / 1 |

The headline uses an unadjusted interval and the other comparisons use intervals adjusted for the 867 tests. The arithmetic mean ages over the 20 cells are 24.9 periods with v11, 16.5 with static TDMA and 49.7 with v10. The ratio of the first two is 1.51, because this ratio weights each cell by the age of the static TDMA: the five cells with the oldest static TDMA data hold 65 % of the sum, and their ratio is 1.47. Figure 5 shows the cells with eight records, of which N11 and N12 are open against static TDMA. With only the newest sample v11 is younger in N11 and N16, and N01, N06, N12 and N13 are open.

![Age ratio of wire v11 to tuned static TDMA and to wire v10 in each of the 20 networks of Plan 9](figures/adaptive-results-v11.svg)

**Figure 5.** Age ratios for each Plan 9 network on a logarithmic scale.

**Static TDMA also leads from 1 % on.** The development runs had shown no difference there, 1.048 [0.984, 1.121] with eight records and 0.937 [0.868, 1.009] with the newest only. That did not hold in unseen networks, and this study replaces it. The networks are new, the static TDMA is stronger (long holds with a launch window that fits them, and a choice to plan with the airtime limit), and the planner has the drain rule. The study does not separate these.

**Service.** The values here are means of the run values, with equal weight for each cell and seed. With eight records v11 delivers 45.3 % of the samples against 58.7 %, a difference of −13.5 [−14.6, −12.4] points. The mean age of the delivered records on arrival is 481 s against 64 s. Pooled over all samples and all delivered records, the values are 40.9 % against 52.5 % and 411 s against 57 s. The data are over two periods old for 47.8 % of the time against 23.9 %. The static TDMA is not only ahead with the worst Clients: the ratio for the half with the youngest data is 1.924 [1.816, 2.038], and for the oldest 10 % it is 1.670 [1.459, 1.911]. The groups are ranked in each arm, so they can hold different Clients. With only the newest sample the delivered record is younger on arrival with v11, 38 s against 47 s.

**Controlled share of weak Clients.** This share is the only input of the network that varies here, and static TDMA is tuned again at each point. The ratio with eight records rises with it:

| Weak Clients | 0 % | 25 % | 50 % | 75 % | 100 % |
|---|---:|---:|---:|---:|---:|
| N01, limit 0.85 % | 1.111 | 1.264 | 1.683 | 1.869 | 2.063 |
| N11, limit 1 % | 0.958 | 1.006 | 1.070 | 1.117 | 1.152 |

These are point estimates of the complete policies. Paired by seed, the ratio with only weak Clients is 1.857 [1.621, 2.128] times that without them in N01 and 1.203 [1.079, 1.341] times in N11 (Student t over 24 seeds, not adjusted, computed after the study). Two base networks do not give a rule for others.

The largest ratios are in N15 (7.64, limit 3 %) and N05 (5.03, limit 0.95 %), where all Clients are weak. v11 delivers 19 % there against 76 %, and 12 % against 69 %.

**Exploratory, a possible cause.** Weak Clients start in the SF10 link band, but the Beacon goes at SF9 and a table slot holds for one span only. The static table remains usable for up to 2 h after one sync and may repeat a sample in up to 2 to 15 of its next slots, as tuned. This is consistent with the curves and with the idealized runs of [iteration 095](../../logs/test/iteration-095-root-cause.md) on wire v10 in the cells of Plan 8. Plan 9 has not isolated it. Later development runs on four of these used cells (`MODEL`, seeds 902001 to 902012) show that the Beacon at SF9 is one cause and not the only one: with a Beacon at SF10 the age in N15 is 0.540 [0.500, 0.584] times that of stock v11, still 4.026 [3.665, 4.422] times that of static TDMA. Rescue-slot collisions also contribute. If one contender of a rescue slot always gets through, the ratio is 0.686 [0.660, 0.712] in N05 and 0.914 [0.889, 0.939] in N15. Open-slot collisions were counted as a possible contributor. Their share is unknown. [Runs](../../logs/test/iteration-095-weak-client-cause.md)

There is no stable network in Plan 9. Wire v11 ran later in the networks of [Plan 7](#wire-v11-in-the-networks-of-plan-7). On air: NOT MEASURED. [All cells, metrics and absolute means](../../logs/test/iteration-095-plan-9.md)

<a name="wire-v11-in-the-networks-of-plan-7"></a>

### Wire v11 in the networks of Plan 7, and tuned ALOHA under joint disturbances

These runs of iteration 101 came after Plan 9 and use networks and seeds that were known before (`MODEL`), so they are no unseen test. The intervals are Student t over the seeds and not adjusted. [Record with all cells](../../logs/test/iteration-101-basic-networks.md)

**Networks of Plan 7.** The 123 cells, seeds 9900 to 9939 and queue rules are those of Plan 7. Over the plane both point estimates round to 0.976.

| Cells | Number | v11 / static TDMA | v10 / static TDMA |
|---|---:|---|---|
| Plane, all | 21 | 0.976 [0.974, 0.978] | 0.976 [0.974, 0.977] |
| Plane, 16 Clients | 7 | 1.022 [1.018, 1.026] | 1.021 [1.017, 1.025] |
| Plane, 64 Clients | 7 | 0.974 [0.972, 0.975] | 0.973 [0.972, 0.975] |
| Plane, 128 Clients from 0.7 % | 6 | 0.914 [0.912, 0.917] | 0.914 [0.911, 0.917] |
| Plane, 128 Clients at 0.5 % | 1 | 1.065 [1.055, 1.075] | 1.063 [1.053, 1.072] |
| Random samples | 8 | 1.015 [1.013, 1.017] | 1.011 [1.009, 1.013] |
| Drifting links | 8 | 0.844 [0.821, 0.867] | 1.020 [0.976, 1.067] |
| Weak links | 8 | 1.012 [1.003, 1.020] | 1.005 [0.998, 1.013] |
| Lost Beacons with blockage | 8 | 0.998 [0.996, 1.001] | 1.001 [0.999, 1.004] |
| All | 123 | 0.979 [0.977, 0.981] | 0.991 [0.987, 0.996] |

With simultaneous intervals v11 is younger than static TDMA in 76 cells, older in 35, and 12 are open. In 91 of the 123 cells static TDMA has less time with data older than two periods. The gain with drifting links holds for a newest-only queue and drift without another disturbance. When all 128 Clients sample every 60 s, the age ratio is 1.547 [1.535, 1.558] against static TDMA. Over the 21 stable cells the ratio against pure ALOHA is 0.789 [0.777, 0.800].

**Joint networks of Plan 9**, eight records, development seeds 902001 to 902012, not the seeds of Plan 9. Plan 9 tunes static TDMA with a guard of 32 or 200 µs for each second of hold. Pure ALOHA has no control packet and is tuned for each network.

| Reference | v11 / reference | Share delivered |
|---|---|---:|
| Tuned static TDMA | 1.851 [1.744, 1.965] | 59.2 % |
| Static TDMA with a guard of 200 µs, the best such setting of the search | 1.634 [1.544, 1.730] | 54.5 % |
| Tuned static TDMA in which each Client has, independently with probability 0.5, the wrong one of the two periods | 1.753 [1.653, 1.859] | 52.7 % |
| Tuned pure ALOHA | 1.972 [1.901, 2.046] | 34.4 % |

Wire v11 delivers 45.7 %. So tuned ALOHA has the younger data here with fewer records delivered. Its age is 0.939 [0.874, 1.009] times that of tuned static TDMA, not distinguishable over the seeds. In the model an ALOHA packet survives a collision with a lead of 6 dB and DATA of the schedule in a shared slot does not. How much of the result this explains was not tested.

**Repairs to the schedule.** With ERR-293, 295, 299, 300 and 307 repaired in the model, the age is 1.013 [0.998, 1.028] times that of stock v11 and 1.826 [1.731, 1.926] times that of static TDMA (seeds 904001 to 904012). In these cells the modeled repairs do not take the loss away. [Record](../../logs/test/iteration-101-faults.md) Iteration 102 then repaired ERR-295, 299, 300 and 307 in the firmware and the engine. On the used cells and seeds of plan 9 the age is 0.995 [0.984, 1.007] times that before, and the delivered share falls by 0.10 points in the mean and by 1.14 [0.53, 1.75] in one network. All results of this report are from the engine before these repairs unless the text says so. [Record](../../logs/test/iteration-102-repairs.md)

### Wire v11 development results

**Intervals of these runs.** The intervals over the 40 joint development cells here and in the next section are percentile bootstraps over the 20 profiles, 11 below 1 % and nine from 1 % on. With so few profiles the result depends on the interval method. With a Student t interval over the mean log ratios of the profiles three intervals on this page no longer exclude 1: the best half against original v10 from 1 % on, 1.126 [0.959, 1.323], the best of eight planners, 1.154 [0.992, 1.342], and the sweep at 2 %, 0.941 [0.881, 1.006]. No verdict of Plan 8 or 9 rests on a bootstrap alone.

The iteration 095 comparison uses four paired development seeds per cell (`MODEL`), before the queue rule of ADR-126 and the drain rule of ADR-128. The delivered share is the number of distinct records received divided by all generated samples, including refused ones. The eight-record model had `keep_sample=0` and `count_refused=1`. All 40 cells had zero power cycling, so they provide no persistence evidence across resets. [Claim V11-joint-age](CLAIMS.md) For networks that it had not seen, [Plan 9](#wire-v11-in-unseen-networks-plan-9) replaces them. On air: NOT MEASURED. [Final comparison record](../../logs/test/iteration-095-wire-v11-comparison.md)

| Cells | Queue | Baseline | v11 younger / within 1 % / older | Mean age ratio, 95 % interval |
|---|---|---|---:|---:|
| 40 joint cells | Newest only | v10 | 38 / 0 / 2 | 0.665 [0.609, 0.730] |
| 40 joint cells | Eight records | v10 | 30 / 2 / 8 | 0.936 [0.907, 0.966] |
| 40 joint cells | Newest only | Tuned static TDMA | 16 / 1 / 23 | 1.132 [1.028, 1.249] |
| 123 Plan 7 cells | Newest only | v10 | 13 / 100 / 10 | 0.985 [0.972, 0.996] |
| 21 stable Plan 7 cells | Newest only | v10 | 0 / 21 / 0 | 1.000 [1.000, 1.001] |

The mean age falls by about 33 % against v10 with only the newest sample. The ratios for the worst 10 %, 25 % and 50 % by age in each arm are 0.586, 0.608 and 0.638. With eight records, the best half has a ratio of 1.003 [0.983, 1.019], and the ratio of delivered shares is 0.985 [0.972, 1.000]. Eight cells exceed 1.01 in mean age with the queue, the largest P17-L1 (1.148). With eight records, age at delivery is 1.004 [0.965, 1.041] times v10. With only the newest sample the age at delivery is 1.052 [1.007, 1.099] and the delivery share is 0.998 [0.980, 1.018].

Against tuned static TDMA with only the newest sample, the age ratio is 1.322 [1.199, 1.461] below a 1 % Gateway airtime limit and 0.937 [0.868, 1.009] at 1 % or above. The second interval includes 1. This split is exploratory, and in the unseen networks of Plan 9 the ratio at 1 % or above is 1.329 [1.247, 1.416].

In host state-machine tests after the restart repair, old rescue packets overlap Beacons in 0.3 % [0.0, 1.0] of restarts with 16 blind Clients that try every third frame at chance 1/2 (13.9 % [8.0, 20.5] before). With one or two blind Clients the intervals overlap and the Gateway hears no old packet in 41 to 87 % of restarts. On-air performance is NOT MEASURED. The host study uses 24 seeds and 192 restarts per case. [Restart decision](../en/DECISIONS.md#adr-124---place-the-new-session-on-the-old-rescue-grid)

<a name="iteration-096-model-results"></a>

### Queue retention and recovery

**Eight-record queue.** In 40 joint cells on 24 paired judgement seeds (896001 to 896024), the mean powered age of baseline wire v11 is 3.090 [2.699, 3.537] times the age with tuned static TDMA (`v11:0` / `calendar:0`). It is 3.533 [3.098, 4.047] below a 1 % Gateway limit and 2.624 [2.113, 3.245] at 1 % or above. The overall delivered-share ratio is 0.949 [0.837, 1.066]. Intervals resample the 20 profiles, or the profiles in each subset. These are `MODEL` results. Static TDMA may release a record after sending it when a new sample needs space. The schedule keeps the record until its ACK, so a full queue can refuse new samples while waiting. Both arms count refused samples. This comparison gives age and distinct delivery under two different retention policies.

**Final rule and refusal.** With the turns in both scheduled arms, v11/v10 mean powered age is 0.640 [0.590, 0.701] and delivered share is 1.010 [0.996, 1.026]. Against original v10, age is 0.397 [0.359, 0.444] and delivered share is 1.053 [1.031, 1.078]. Age against original v11 is 0.415 [0.373, 0.465]. Giving the held sample priority in every slot produced lower age against original v11 (0.333 [0.298, 0.376]), but in a one-hour `HOST_SM` run it delivered no stored record, against 917 with the final rule and 1,095 without held samples.

**Cost.** In the judged run, the final v11/v10 best-half age ratio is 0.966 [0.917, 1.011] with the rule in both arms. Against original v10 it is 1.053 [0.959, 1.162] overall, 1.126 [1.010, 1.301] at Gateway limits of 1 % and above, and 1.757 [1.717, 1.798] in P11-L0. Against tuned static TDMA with the same queue depth and hold option, mean age is 1.397 [1.210, 1.632]. Below 1 % it is 1.768 [1.498, 2.111]. At 1 % and above it is 1.048 [0.984, 1.121], but 1.703 [1.545, 1.876] in the unseen networks of Plan 9. The refused candidate was closer to static TDMA with a ratio of 1.120 [1.023, 1.227].

The final rule misses two of its ten limits, on development seeds. Against original v11, the four-Client runs at 1 % with 20 % Beacon loss give a geometric mean of 1.237 and a maximum of 1.448. The 21 stable eight-record cells give a mean of 1.064 and a maximum of 1.252 in 128-05. Most of the increase in the stable cells is below a 1 % Gateway limit. Original v11 kept age down by leaving older records in the full store. The one-place `LATEST_VALUE` queue has no stored records, so the rule does not change it.

On air: NOT MEASURED. [Both candidates and all ten limits](../../logs/test/iteration-096-default-queue.md)

**Iteration 097, a filled queue.** The planner of these runs could leave a queue full for hours at a period below two rests of the Client (ERR-291). With the repair of ADR-128 the queue fell to one record or none in each 10 min of an hour after an outage in 80 of 80 runs of the complete firmware, against 25 of 80 before (`HOST_SM`, one Client, 30 s at SF7 and 60 s at SF9). In the 40 joint cells the age ratio to the rule before is 0.994 [0.985, 1.001] (`MODEL`, 24 new paired seeds), so no change of the mean age is shown. The mean hides a loss: in some mixed networks near full load the Clients with the longer report period get older data, 1.156 [1.088, 1.227] times with 96 Clients at 60 and 300 s (ERR-293, accepted limit). The numbers above are those of the planner without the repair. [Record](../../logs/test/iteration-097-drain.md)

**Below 1 % with only the newest sample.** In 22 joint development cells of iteration 096 (four seeds, 11 profiles), v11/static TDMA mean age is 1.290 [1.167, 1.422]. The signed SF9 Beacon is sparse, one in 397, 195 and 139 s at Gateway limits of 0.35 %, 0.6 % and 0.85 %. A missed Beacon removes the table slots it grants. The following idealizations were applied one at a time. Their effects overlap. [Rows](../../logs/test/iteration-096-below-one-percent.md)

| Idealization | Mean age against tuned static TDMA |
|---|---:|
| No Gateway airtime limit, Client limits retained | 0.799 [0.690, 0.920] |
| All Beacons heard | 0.882 [0.732, 1.051] |
| No 64 B signature in the Beacon | 0.932 [0.779, 1.075] |
| Table bits use no airtime | 0.947 [0.841, 1.062] |
| Slots known for 2 h without a Beacon | 1.038 [0.892, 1.209] |
| ACK bits use no airtime | 1.160 [1.078, 1.253] |

The point estimate of every tested wire v11 planner variant stays above 1. Choosing the youngest of eight variants in each cell on its own development seeds, which favours the choice, still gives 1.154 [1.007, 1.298], and [0.992, 1.342] with the t interval. This result covers the tested planners. A grant that survives a missed Beacon requires another wire design. In a separate sweep with all 40 cells at each airtime limit for both roles, three development seeds and lighter static TDMA tuning than Plan 8 (best of nine settings on two other seeds), the age ratio is 1.040 [0.963, 1.124] at 1 %, 0.997 [0.934, 1.063] at about 1.3 %, and 0.941 [0.885, 0.998] at 2 %, where a Student t interval holds 1. The point estimates cross near 1.3 % in this sweep. The intervals do not establish a single crossover for all cells or a win at every higher limit. Plan 9 did not confirm a crossover: of its six cells at limits of 1.4 to 3 %, with only the newest sample, the static TDMA is younger in five and N13 is open.

In the iteration 096 host restart tests (`HOST_SM`, 24 seeds), listening through the first span reduces overlap from 15.6 to 10.4 % with one blind Client and from 12.5 to 5.7 % with two when the rescue slot comes every frame. With one blind Client and a slot every third frame it goes from 19.8 to 18.8 %, a difference of −1.0 [−2.6, 0.0] points. See ADR-124 for the restart delay and the shorter hold that was refused. On air: NOT MEASURED.

### Retuning and independent replication

In the stable periodic mix, the study engine gave v11 data 3 to 9 % younger with 64 Clients at the tested limits from 1 % and with 128 from 0.7 %. Giving static TDMA the smaller guard, fitting the launch at its slot and allowing the table to enforce airtime spacing reduced that range to 2 to 8 %. The comparison uses the same grid and evaluation seeds. For 16 Clients and for 128 at 0.5 %, the stable-grid result favors static TDMA. At 128 Clients with a period of 60 s for all of them, the historical load comparison also favors static TDMA. [Stable results](../../logs/test/iteration-101-basic-networks.md) · [Retuning](../../logs/test/iteration-102-calendar-retuned.md)

With the same decoding curve on both sides, the independent model gave an age ratio of 0.990 [0.984, 0.997] for 64 Clients at 1 %. With 128 Clients it gave 0.930 [0.925, 0.935] at 1 %, 0.992 [0.968, 1.017] at 0.7 % and 1.117 [1.071, 1.166] at 0.5 %. The interval at 0.7 % leaves the result open. In the same cell a decoding curve of 1.0 dB for the adaptive arm and 0.75 dB for static TDMA gives 1.040 [1.011, 1.070]. Thus the channel assumptions can change which design appears younger close to a crossover. These runs check the stable case only. [Matched-curve results](../../logs/test/iteration-102-calendar-retuned.md#the-second-model)

### Span length and announcements

The span length from the firmware was near parity with the shortest span that could pay for a nominal full table. Against the best constant length tuned for each network, the firmware span gave older data with the newest-only queue in the joint networks, 1.038 [1.021, 1.056]. An announcement affects more than the span length. Removing it also changes repetitions, capacity kept free for irregular demand and the response to losses. The comparison used the existing firmware rules for Clients without announcements.

| Ratio | Joint, eight records | Joint, newest only | Basic, 64 and 128 Clients |
|---|---|---|---|
| Firmware length / airtime-based full table | 0.983 [0.962, 1.004] | 0.960 [0.947, 0.973] | 1.001 [1.000, 1.001] |
| Announcements / rules for no announcement | 0.964 [0.948, 0.980] | 0.922 [0.907, 0.937] | 0.922 [0.910, 0.934] |
| Same airtime-based length on both sides, with / without announcements | 0.943 [0.923, 0.964] | 0.931 [0.916, 0.947] | 0.917 [0.906, 0.928] |

Intervals are paired over development seeds, with used networks. In the joint cells the eight-record arm without announcements was younger in N10 and N20. Announcements improved the pooled result, and which of the accompanying rules explains the gain was not isolated. [Length](../../logs/test/iteration-102-span.md) · [Announcements](../../logs/test/iteration-102-announced.md)

### ALOHA with matched capture

The younger data of tuned pure ALOHA in the joint cells persist when both designs use a capture threshold of 6 dB for competing packets, ratio 1.962 [1.893, 2.033], or when neither uses capture, 1.886 [1.816, 1.959]. One common ALOHA setting across all 20 networks still gives 1.765 [1.702, 1.830] with ALOHA capture, and allowing wire v11 to keep only its newest sample gives 1.569 [1.489, 1.652] against the tuned capture arm. ALOHA delivered 34.4 % at 16.8 s/h of Client airtime with tuning and capture. Wire v11 with eight records delivered 45.7 % at 8.9 s/h. These are outcomes of the policies as modeled. Several tuned ALOHA settings use a newest-only queue, and the arms differ in packet lengths, overlap rules and Gateway turnaround. [Capture and policy comparisons](../../logs/test/iteration-102-aloha.md)

<a name="the-earlier-study-of-wire-v9"></a>
<a name="what-remains-of-the-study-of-wire-v9"></a>

### Earlier formats and studies

The earlier studies explain why the protocol grants across multiple frames and why Plan 9 uses joint disturbances. Their configurations, evidence and results remain with the runs. [Study plans](../../tools/experiments/configs/STUDY_PLANS.md) · [Reproduction](EXPERIMENTS.md)

| Format or plan | What it established in the model | Record |
|---|---|---|
| Wire v7, Plans 1–4 and earlier | The earlier scheduling, SF and airtime studies used a different frame and protocol. | [early results](https://github.com/gedxxe/Adaptive-LoRa/blob/c558ae8/logs/test/iteration-064-results-summary.txt) · [scheduling](https://github.com/gedxxe/Adaptive-LoRa/blob/c558ae8/logs/test/iteration-066-experiments/eval_scheduling-stats.csv.gz) · [SF policy](https://github.com/gedxxe/Adaptive-LoRa/blob/c558ae8/logs/test/iteration-066-experiments/eval_sf_policy-stats.csv.gz) · [robustness](https://github.com/gedxxe/Adaptive-LoRa/blob/c558ae8/logs/test/iteration-066-experiments/eval_robustness-stats.csv.gz) · [validation](https://github.com/gedxxe/Adaptive-LoRa/blob/c558ae8/logs/test/iteration-066-experiments/validation-stats.csv.gz) · [paired duty comparison](https://github.com/gedxxe/Adaptive-LoRa/blob/c558ae8/logs/test/iteration-073-model-stats.csv) · [population comparison](https://github.com/gedxxe/Adaptive-LoRa/blob/c558ae8/logs/test/iteration-076-model-stats.csv) · [baselines and absences](https://github.com/gedxxe/Adaptive-LoRa/blob/c558ae8/logs/test/iteration-088-baselines-summary.txt) · [weight, return and reserve](https://github.com/gedxxe/Adaptive-LoRa/blob/c558ae8/logs/test/iteration-088-second-summary.txt) |
| Wire v8, Plan 5 | One Beacon grants only its own frame. The intervening frames leave time unused under a tight Gateway limit. | [report](../../logs/test/iteration-089-wire-v8-v5-report.txt) · [rows](../../logs/test/iteration-089-wire-v8-v5-runs.csv.gz) · [drift](../../logs/test/iteration-089-wire-v8-v5-drift.csv) |
| Wire v9, Plan 6 | Grants cover several frames. Announcements and open access help, while random sampling, drift and high periodic load leave cases where static TDMA is younger. Giving static TDMA the sampling times strengthens it. | [hypotheses](../../logs/test/iteration-090-wire-v9-hypotheses.csv) · [map](../../logs/test/iteration-090-wire-v9-map.csv) · [rows](../../logs/test/iteration-090-wire-v9-runs.csv.gz) · [fairness review](../../logs/test/iteration-092-fairness-review.md) · [drift and random samples](../../logs/test/iteration-092-drift-and-random-samples.md) · [constant spans](../../logs/test/iteration-090-wire-v9-constant-span.csv.gz) · [known sampling times](../../logs/test/iteration-090-wire-v9-calendar-known-sampling-times.csv) · [ALOHA correction](../../logs/test/iteration-092-wire-v9-first-run-aloha.csv) |
| <a name="plan-7-results-on-the-development-grid"></a><a name="rq2-comparison-with-the-calendar-and-aloha"></a><a name="where-the-result-ends"></a><a name="cost-and-service"></a>Wire v10, Plan 7 | The compact list and rescue slot address load and weak links. Against tuned static TDMA, v10 is younger in 73 of 123 cells, older in 40 and open in 10 (69, 35 and 19 with simultaneous intervals). Static TDMA has less time above two periods in 93 cells. With all 128 Clients at 60 s, without interference capture or when thresholds are 3 dB higher, static TDMA can lead. Ideal carrier sense and the static table with known sampling phases are younger over the stable grid. | [hypotheses](../../logs/test/iteration-093-wire-v10-hypotheses.csv) · [counts](../../logs/test/iteration-093-wire-v10-counts.csv) · [map](../../logs/test/iteration-093-wire-v10-map.csv) · [rows](../../logs/test/iteration-093-wire-v10-runs.csv.gz) · [metadata](../../logs/test/iteration-093-wire-v10-metadata.json) · [tuning](../../logs/test/iteration-093-wire-v10-tuning.csv.gz) · [development record](../../logs/test/iteration-093-development.md) · [Figure 6](figures/adaptive-results-v10.svg) · [Figure 7](figures/adaptive-results-load.svg) |
| <a name="joint-disturbances-plan-8"></a>Wire v10, Plan 8 | The prespecified age ratio against tuned static TDMA is 1.637 [1.380, 1.941] for the ten headline cells with length correction and 1.664 [1.469, 1.884] across all 40 cells. With simultaneous intervals v10 is younger in both variants of P18, older in 34 and open in four. The share above two periods is 23.22 % against 20.99 %, a difference of 2.23 points [−1.21, 5.56]. | [scenarios](../../logs/test/iteration-094-joint-scenarios.csv) · [results](../../logs/test/iteration-094-joint-results.json) · [paired rows](../../logs/test/iteration-094-joint-runs.csv.gz) · [ablation](../../logs/test/iteration-094-joint-ablation.md) |

With the weaker conditions of the stable grid, ideal carrier sense was younger than wire v10, which had a ratio of 1.043 [1.038, 1.047]. Static TDMA with known sampling times was also younger, with a ratio of 1.047 [1.043, 1.051]. With only half the pairs hearing one another, the modeled carrier-sense arm was older, 0.883 [0.872, 0.894]. The [Plan 7 rows](../../logs/test/iteration-093-wire-v10-runs.csv.gz) and the table command in [Reproduction](#reproduction) retain the per-cell evidence. A saved comparison also checks event agreement between the firmware and engine. [Event record](../../logs/test/iteration-094-event-agreement.md)

<details>
<summary>Archived wire v9 comparisons</summary>

<a name="hypotheses"></a>

The final v9 run judged the following hypotheses.

| | Hypothesis | Passed |
|---|---|---:|
| `H1` | With 64 and 128 Clients and a limit of 1 % or more, or none, and with 128 at 0.7 %, the adaptive schedule has younger data than static TDMA. At 0.5 % static TDMA has the younger data. | 13 of 13 |
| `H2` | The first part holds with spread periods, with power on and off, and with lost Beacons and blockage, at 64 Clients and 2 % and at 128 Clients and 2 % or no limit. | 9 of 9 |
| `H3` | Against static TDMA with equal slots it also holds with 64 Clients at 0.7 %. | 12 of 12 |
| `H4` | With random samples static TDMA has the younger data in all eight cells. | 8 of 8 |
| `H5` | In the cells of the plane with 64 and 128 Clients the adaptive schedule is younger than both forms of ALOHA at every limit. | 28 of 28 |
| `H6` | Announced samples, the variable span and the open slots each make the data younger over the plane, the open slots also with random samples, repeats and spans above 16 frames where the limit is tight. The order by the index differs from the order by due time by less than 1 % in the mean over the plane. | 7 of 7 |
| `H7` | With drifting links static TDMA has the younger mean age in all eight cells. | 8 of 8 |

The two largest original-to-corrected age ratios were 1.43 [0.98, 2.07] and 1.22 [1.17, 1.28] in the first slotted ALOHA run. [Paired rows](../../logs/test/iteration-092-wire-v9-first-run-aloha.csv)

<a name="rq3-parts"></a>

| Without | 21 cells, pooled | One cell | 64 and 128 Clients at 0.5 %, 128 at 0.7 % | Random samples, 8 cells |
| --- | ---: | ---: | ---: | ---: |
| Announced samples | 0.825 [0.815, 0.836] | 0.68 to 0.98 | 0.74 | 1.00 |
| Variable span (16 frames instead) | 0.941 [0.938, 0.945] | 0.72 to 1.00 | 0.75 | 0.94 |
| Spans above 16 frames and repeats | 0.946 [0.943, 0.950] | 0.67 to 1.00 | 0.73 | 0.95 |
| Repeats | 0.984 [0.981, 0.986] | 0.86 to 1.00 | 0.89 | 1.00 |
| Open slots | 0.974 [0.970, 0.977] | 0.87 to 1.00 | 0.92 | 0.65 |
| Loss correction of the SF rule | 1.006 [1.005, 1.007] | 1.00 to 1.03 | 1.02 | 1.02 |
| Order by the index (due time instead) | 1.000 [1.000, 1.001] | 1.00 to 1.02 | 1.01 | 0.98 |

**Table 14.** The same division for the older parts, with the schedule and the baselines of wire v9. [Comparisons](../../logs/test/iteration-090-wire-v9-hypotheses.csv)

- **Announced samples** gave the most: without them the data were 21 % older. No entry can repeat then, so this row includes the repeats, and the rows do not add up.
- **A variable span** and long spans with **repeats** matter where the limit is tight. Against the best of 14 constant lengths for each cell, chosen on seeds 1 to 10 after the run and compared on seeds 9800 to 9839, the ratio is 1.000 [1.000, 1.001] over the plane. The best single length, 28 frames, is 3.4 % older than that on seeds 1 to 10, the same seeds that chose it. Both numbers are for wire v9. [Rows](../../logs/test/iteration-090-wire-v9-constant-span.csv.gz)

</details>

## 10. Discussion

The expected gain from feedback depends on whether a Client can use each new grant. The frozen rule improves on the older rescue format yet falls behind static TDMA in the joint networks. Clients have to hear the SF9 Beacon to use table slots, and a missed Beacon costs those grants for the span. A static TDMA Client can continue for its sync hold, and blind repeats can deliver a newer record while a scheduled Client waits for the next Beacon or clears its backlog. Tuning, initial link knowledge and record retention all contribute to the policy comparison. The study varies some of them individually and does not identify a single explanation.

**Where the loss comes from.** The weak-share experiments isolate one input at two networks. The SF10 Beacon and collision idealizations show that the Beacon link and rescue-slot contention contribute. The share due to open-slot collisions is unknown. At tight limits, removing the Gateway limit or ensuring that every Client hears a Beacon changes age more than varying the tested planners. The changes are overlapping idealizations, so their results do not add. The larger airtime cost of control also depends on the length-sensitive reception model.

In a separate sequence of idealizations on the 20 used joint networks, making every Beacon audible lowered the eight-record age ratio from 1.802 [1.703, 1.907] to 1.267 [1.217, 1.319]. Adopting the static TDMA queue order with a nine-send cap lowered it further to 0.839 [0.811, 0.869]. The second intervention still uses ACKs to remove records, and some individual networks stayed older. When slots remained valid for 2 h after the last Beacon, the stock eight-record ratio fell to 1.560 [1.488, 1.636]. With only the newest sample, the same change reduced the ratio from 1.466 [1.382, 1.554] to 1.155 [1.115, 1.196]. These modeled interventions show that grant lifetime and queue service can both matter. They do not isolate the cost of retaining accepted records until acknowledgment. [Intervention record](../../logs/test/iteration-101-ladder.md)

**How the result changes with traffic.** Stable scheduled arrivals make it possible to grant slots shortly after sampling and save time otherwise spent on retries. The mean age under periodic sampling has a floor of about half a period, so differences near that floor can look small even when the extra age changes. The field of comparison includes tails and delivery: static TDMA more often reduces time with old data in the basic grid, while in the joint cells ALOHA trades a smaller delivered share and more Client airtime for younger data. A policy that has to preserve records for later delivery has a different objective from replacing a waiting record when a new one arrives.

**Policy and implementation.** The current design spends some turns on retained records to help the queue empty after an outage. A Client reporting slowly can pay an age cost when many other Clients have filled queues. Newest-only delivery avoids those turns and can discard a sample, including one that may matter to an application. These policies should be compared using delivery and age together. A fixed table with partial feedback or longer-lived learned grants could help isolate the price of sending new grants, but neither was evaluated as a deployed protocol here.

**Transfer.** The mechanism applies to a half-duplex star in which the central radio has limited transmit time and the Clients can share a clock reference. The magnitude and direction of the results depend on the tested SFs, bandwidth, payload, clock model and link changes. The model does not estimate performance at a particular site.

<a name="12-threats-to-validity"></a>

## 11. Threats to validity

**Age definition.** Normalizing by the report period weights the same delay in seconds more heavily for a Client with a shorter period. In power-cycle cells the age starts from zero at power-on and grows before the first delivery, which can lower the measured age relative to carrying it through a reset. A ratio of means weights networks differently from the geometric mean of paired ratios. The separate tail and delivery results guard against conclusions drawn from the mean alone.

**Scenario choice and statistical scope.** Plan 7 held out seeds from the cells used during development. Its many intervals describe this grid, including shared runs, and do not represent independent networks. Some settings and hypotheses for that study had already been examined on development seeds. Plan 9 held out both the joint cells and evaluation seeds. Its 20 cells were designed, and its interval over networks depends on that generator. The limit and weak share are paired within each stratum. Their cross-cell effects cannot be identified separately. The controlled weak-share follow-up varies one input at two networks. [Plan 9 record](../../logs/test/iteration-095-plan-9.md)

**Link and clock model.** The engine uses logistic reception curves near the thresholds that the SF selection rule assumes, Gaussian fading and synthetic link walk and interference. The length correction and capture are uncalibrated. Plans 7 and 8 used zero clock error, which lets a static table keep a reference for a long hold. Plan 9 assigned a late-running 16 ppm Client clock. Its residual drift, other clock directions and actual long-hold alignment on air are NOT MEASURED. The second simulator shows that the stable-case result near 0.7 % depends on the radio and static table assumptions. It does not independently replicate the joint result. [Model assumptions](../../tools/experiments/engine/README.md#model-assumptions) · [Second model](../../logs/test/iteration-102-calendar-retuned.md)

**Implementation scope.** The principal engine shares the schedule code with the firmware, so model-to-firmware agreement can miss a shared fault. The Plan 9 engine predates the repairs of ADR-131. Replaying the used cells after those repairs changed the mean age little, with some delivery loss, and did not make a new confirming study. The account and timing calculations assume the radios and clocks meet the budgets. One close-range pair verifies only the recorded operations. The timing of the RF envelope, range, multi-Client performance and coexistence with other networks remain outside that evidence. [Repairs](../../logs/test/iteration-102-repairs.md) · [Board record](../en/BUILD_MEMORY.md#iteration-104-board-runs)

<a name="11-from-the-model-to-an-industrial-trial"></a>

## 12. From the model to a trial

Proceed from timing and conformance with one pair to a matched network comparison, then to a monitored trial. One Gateway and one Client have passed close-range delivery and reset-recovery checks, and both roles recorded processor timings. With a registry of one, 33 complete Adaptive Mode tables and 53 Rotation Mode tables matched on replay. The radio timing at the antenna, range, energy, behavior of several Clients and coexistence on air are NOT MEASURED. If the Gateway stops, there is no second receiver and queued records wait at the Clients. [Board record](../en/BUILD_MEMORY.md#iteration-104-board-runs) · [Replay record](../en/BUILD_MEMORY.md#iteration-104-night-runs)

1. **Two-board timing and conformance.** Confirm the permitted frequency, EIRP and airtime. Check signing and verification, DATA launch, retuning and clock drift over a span. Replay Gateway logs through the host selector and compare the assigned slots and spreading factors. Repeat the checks with the current image and the full registry where the procedure requires it. [Two-board conformance](../en/EXPERIMENT_PROCEDURES.md#two-board-conformance-test) · [Open board gates](../agents/STATE.md#on-boards)
2. **Matched network comparison.** Alternate access methods under the same Clients, reporting mix, payload, antenna configuration, link conditions and delivery policy. Use at least eight live Clients and six paired runs for the schedule comparison. Record sample and delivery times on a common clock. Run the prescribed Rotation Mode comparison on boards. A comparison to modeled static TDMA or ALOHA requires matched implementations, including the delivery policy, before the modeled direction can be tested on air. [Field procedure](../en/EXPERIMENT_PROCEDURES.md#p1-compare-the-group-selection-rules)
3. **Trial.** Agree on age, delivered share, link margin and recovery criteria before collecting data. Run for several weeks alongside the existing collection and record the work of installation and recovery after power returns. Confirm the RF validation gates before any deployment. [RF validation](../en/EXPERIMENT_PROCEDURES.md#rf-validation)

## 13. Conclusion

Under the joint disturbances of Plan 9, tuned static TDMA gave younger data and delivered more records than the adaptive rule. Tuned pure ALOHA also gave younger data in those networks, with fewer records delivered. The longer-lived table and its prior information are part of that comparison. A Beacon that grants several frames and shares feedback can give younger data in some stable periodic networks, especially where the airtime limit leaves enough control airtime. Retuned static TDMA and the independent simulator narrow the conditions supported by that result. The wait bound concerns grants or authenticated reception under its premises. A trial must measure the radio timing and compare both age and record delivery under matched conditions.

## Reproduction

[EXPERIMENTS.md](EXPERIMENTS.md) gives all commands, [CLAIMS.md](CLAIMS.md) links
each claim to its files.

```sh
python tools/model_span_frame.py              # Capacity
python -m tools.plan9_record --check          # Tables of Plan 9, from its archived rows
python -m tools.v10_tables                    # Result tables of wire v10, from its archived run
python -m tools.v9_tables                     # Table 14, the table of the bound and the other tables of wire v9
python -m tools.experiments.bounds.wait_bound # Bound on the wait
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
7. J. Hong, I. Jang, H. Lee, S. Yang, and H. Yoon, "MRMAC: Medium Reservation MAC Protocol for Reducing End-to-End Delay and Energy Consumption in Wireless Sensor Networks," *IEEE Commun. Lett.*, vol. 14, no. 7, pp. 614–616, Jul. 2010. [DOI](https://doi.org/10.1109/LCOMM.2010.07.091983). Abstract only.
8. S. R. Sahoo, A. Gamage, N. Kumar, and A. Easwaran, "LoRaHART: Hardware-Aware Real-Time Scheduling for LoRa," in *Proc. 37th Euromicro Conf. Real-Time Syst. (ECRTS)*, LIPIcs, vol. 335, 2025, pp. 10:1–10:28. [DOI](https://doi.org/10.4230/LIPIcs.ECRTS.2025.10).
9. D. Zorbas, K. Abdelfadeel, P. Kotzanikolaou, and D. Pesch, "TS-LoRa: Time-slotted LoRaWAN for the Industrial Internet of Things," *Comput. Commun.*, vol. 153, pp. 1–10, Mar. 2020. [DOI](https://doi.org/10.1016/j.comcom.2020.01.056). [Open copy](https://hdl.handle.net/10468/9722). Read in full.
10. J. Haxhibeqiri, I. Moerman, and J. Hoebeke, "Low Overhead Scheduling of LoRa Transmissions for Improved Scalability," *IEEE Internet Things J.*, vol. 6, no. 2, pp. 3097–3109, Apr. 2019. [DOI](https://doi.org/10.1109/JIOT.2018.2878942). [Open copy](https://biblio.ugent.be/publication/8617635/file/8617638.pdf).
11. K. Q. Abdelfadeel, D. Zorbas, V. Cionca, and D. Pesch, "FREE - Fine-Grained Scheduling for Reliable and Energy-Efficient Data Collection in LoRaWAN," *IEEE Internet Things J.*, vol. 7, no. 1, pp. 669–683, Jan. 2020. [DOI](https://doi.org/10.1109/JIOT.2019.2949918). Open copy [arXiv:1812.05744](https://arxiv.org/abs/1812.05744).
12. J. Álamos, P. Kietzmann, T. C. Schmidt, and M. Wählisch, "WIP: Exploring DSME MAC for LoRa: A System Integration and First Evaluation," in *Proc. IEEE WoWMoM*, 2022. [DOI](https://doi.org/10.1109/WoWMoM54355.2022.00050). Open copy [arXiv:2112.09403](https://arxiv.org/abs/2112.09403). Abstract only.
13. T. Ngo, Q. Le, N. Vu, X. Luong, Q. Pham, T. Roberts, and A. Nguyen, "TDMA-Based LoRa IoT Architecture with FreeRTOS for Real-Time Multi-Node Bridge Structural Health Monitoring," *Sensors*, vol. 26, no. 14, Art. no. 4381, 2026. [DOI](https://doi.org/10.3390/s26144381).
14. M. Coutinho, J. A. Afonso, and S. F. Lopes, "An Efficient Adaptive Data-Link-Layer Architecture for LoRa Networks," *Future Internet*, vol. 15, no. 8, Art. no. 273, 2023. [DOI](https://doi.org/10.3390/fi15080273).
15. R. Piyare, A. L. Murphy, M. Magno, and L. Benini, "On-Demand LoRa: Asynchronous TDMA for Energy Efficient and Low Latency Communication in IoT," *Sensors*, vol. 18, no. 11, Art. no. 3718, 2018. [DOI](https://doi.org/10.3390/s18113718).
16. C. Zhong and X. Nie, "A Novel Single-Channel Edge Computing LoRa Gateway for Real-Time Confirmed Messaging," *Sci. Rep.*, vol. 14, Art. no. 8369, 2024. [DOI](https://doi.org/10.1038/s41598-024-59058-8).
17. W. I. S. Bine and L. B. R. Aylon, "Design of a Low-Cost Gateway with LoRa Technology Serving Multiple Devices," *Sensors*, vol. 25, no. 16, Art. no. 4948, 2025. [DOI](https://doi.org/10.3390/s25164948).
18. V. Asteriou, K. Kantelis, G. A. Beletsioti, A. Valkanis, P. Nicopolitidis, and G. Papadimitriou, "Adaptive Spatial Scheduling for Event Traffic in LoRaWAN Networks," *Sensors*, vol. 24, no. 7, Art. no. 2222, 2024. [DOI](https://doi.org/10.3390/s24072222).
19. H. Alahmadi, F. Bouabdallah, A. Al-Dubai, and B. Ghaleb, "A Novel Autonomous Adaptive Frame Size for Time-Slotted LoRa MAC Protocol," *IEEE Trans. Ind. Informat.*, vol. 20, no. 10, pp. 12284–12293, Oct. 2024. [DOI](https://doi.org/10.1109/TII.2024.3417308). [Accepted manuscript](https://napier-repository.worktribe.com/preview/3684741/The%20paper.pdf).
20. A. Sampath, P. S. Kumar, and J. M. Holtzman, "On Setting Reverse Link Target SIR in a CDMA System," in *Proc. IEEE 47th Veh. Technol. Conf. (VTC)*, vol. 2, 1997, pp. 929–933. [DOI](https://doi.org/10.1109/VETEC.1997.600465). Abstract only.
21. J. Liu, X. Fan, L. Xiang, and K. Yang, "Low-Cost Parallel Transmission for Dense Indoor Data Collection with LoRaWAN: Time Synchronization and Resource Allocation," *IEEE Internet Things J.*, vol. 13, no. 15, pp. 33686–33700, Aug. 2026. [DOI](https://doi.org/10.1109/JIOT.2026.3696293). Open copy [arXiv:2605.23588](https://arxiv.org/abs/2605.23588).
22. O. T. Yavascan, M. Ahmetoglu, E. Uysal, U. Gurbuz, O. Gencay, and A. Balci, "DCCTA: Age of Information in Slotted ALOHA Under Duty Cycle Constraints," in *Proc. Int. Conf. Comput., Netw. Commun. (ICNC)*, Workshop on Computing, Networking and Communications, 2024, pp. 371–375. [DOI](https://doi.org/10.1109/ICNC59896.2024.10556196). [Open copy](https://www.conf-icnc.org/2024/papers/p371-yavascan.pdf).
23. J. Haxhibeqiri, A. Karaagac, F. Van den Abeele, W. Joseph, I. Moerman, and J. Hoebeke, "LoRa Indoor Coverage and Performance in an Industrial Environment: Case Study," in *Proc. 22nd IEEE Int. Conf. Emerg. Technol. Factory Autom. (ETFA)*, 2017, pp. 1–8. [DOI](https://doi.org/10.1109/ETFA.2017.8247601). Abstract only.
24. J. Cho and H. Garcia-Molina, "Estimating Frequency of Change," *ACM Trans. Internet Technol.*, vol. 3, no. 3, pp. 256–290, Aug. 2003. [DOI](https://doi.org/10.1145/857166.857170). Abstract only.
25. M. Metin, S. Özcan, A. B. Yıldırım, S. Baghaee, E. Uysal, and A. H. Erkün Osunluk, "Duty Cycle Compatible Fresh Data Tranmission with LoRa," in *Proc. 33rd Signal Process. Commun. Appl. Conf. (SIU)*, 2025, pp. 1–4. [DOI](https://doi.org/10.1109/SIU66497.2025.11112205). The spelling "Tranmission" is that of the record.
26. S. Fahmida, A. Jain, V. P. Modekurthy, D. Ismail, and A. Saifullah, "RTPL: A Real-Time Communication Protocol for LoRa Network," *ACM Trans. Embed. Comput. Syst.*, vol. 24, no. 1, pp. 1–31, 2025. [DOI](https://doi.org/10.1145/3702209).
27. D. Tamang, A. Pozzebon, L. Parri, A. Fort, and A. Abrardo, "Designing a Reliable and Low-Latency LoRaWAN Solution for Environmental Monitoring in Factories at Major Accident Risk," *Sensors*, vol. 22, no. 6, Art. no. 2372, 2022. [DOI](https://doi.org/10.3390/s22062372). Open copy [arXiv:2202.08742](https://arxiv.org/abs/2202.08742).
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
39. J. Álamos, P. Kietzmann, T. C. Schmidt, and M. Wählisch, "DSME-LoRa: Seamless Long-range Communication between Arbitrary Nodes in the Constrained IoT," *ACM Trans. Sensor Netw.*, vol. 18, no. 4, pp. 1–43, Nov. 2022. [DOI](https://doi.org/10.1145/3552432). Open copy [arXiv:2206.14077](https://arxiv.org/abs/2206.14077). Read in part.
40. N. G. P. M. Nico, "Development of Low-cost LoRaWAN Gateway for Private Deployments," extended abstract of a thesis, Instituto Superior Técnico, Lisbon, Nov. 2017. [Open copy](https://fenix.tecnico.ulisboa.pt/downloadFile/1126295043835531/Extended_Abstract.pdf). Read in part.
41. L. Leonardi, F. Battaglia, and L. Lo Bello, "RT-LoRa: A Medium Access Strategy to Support Real-Time Flows Over LoRa-Based Networks for Industrial IoT Applications," *IEEE Internet Things J.*, vol. 6, no. 6, pp. 10812–10823, Dec. 2019. [DOI](https://doi.org/10.1109/JIOT.2019.2942776). [Open manuscript](https://www.iris.unict.it/retrieve/dfe4d22a-1af2-bb0a-e053-d805fe0a78d9/RT_LoRa___IoT_Journal___FINAL.pdf). Sections III and IV consulted.
42. D. Zorbas, "Design Considerations for Time-Slotted LoRa(WAN)," in *Proc. Int. Conf. Embedded Wireless Syst. Netw. (EWSN)*, 2020, pp. 271–276. [Open copy](https://hdl.handle.net/10468/9723). Read in part.
43. Q. He, Z. Xiang, and P. Ren, "A CLSTM and Transfer Learning Based CFDAMA Strategy in Satellite Communication Networks," *PLOS ONE*, vol. 16, no. 3, Art. no. e0248271, 2021. [DOI](https://doi.org/10.1371/journal.pone.0248271). Read in part, for the description of CFDAMA. The original: T. Le-Ngoc and S. V. Krishnamurthy, *Int. J. Satell. Commun.*, vol. 14, no. 1, pp. 11–21, 1996. Record only.
44. D. J. Goodman, R. A. Valenzuela, K. T. Gayliard, and B. Ramamurthi, "Packet Reservation Multiple Access for Local Wireless Communications," *IEEE Trans. Commun.*, vol. 37, no. 8, pp. 885–890, 1989. [DOI](https://doi.org/10.1109/26.31190). Record and search extract only.
45. A. M. Bedewy, Y. Sun, and N. B. Shroff, "Minimizing the Age of Information Through Queues," *IEEE Trans. Inf. Theory*, vol. 65, no. 8, pp. 5215–5232, Aug. 2019. [DOI](https://doi.org/10.1109/TIT.2019.2912159). Open copy [arXiv:1709.04956](https://arxiv.org/abs/1709.04956). Read in part.
46. L. Badia and A. Munari, "Exogenous Update Scheduling in the Industrial Internet of Things for Minimal Age of Information," *IEEE Trans. Ind. Informat.*, vol. 21, no. 2, pp. 1210–1219, Feb. 2025. [DOI](https://doi.org/10.1109/TII.2024.3475422). [Open copy](https://elib.dlr.de/206817/1/FINAL%20VERSION.pdf). Read in part.
47. A. Munari and L. Badia, "What's My Age of Information Again? The Role of Feedback in AoI Optimization Under Limited Transmission Opportunities," *IEEE Trans. Commun.*, vol. 73, no. 11, pp. 10495–10508, 2025. [DOI](https://doi.org/10.1109/TCOMM.2025.3583639). [Open copy](https://elib.dlr.de/216423/1/main.pdf). Read in part.
48. N. Riedel et al., "Flexible Scheduling of Resources in a Noisy Environment," U.S. Patent 8 553 706 B2, Oct. 8, 2013. [Text](https://patents.google.com/patent/US8553706B2/en). Read in part.
49. R. Di Girolamo, M. F. Starsinic, H. Li, and C. M. Mladin, "Interworking LPWAN End Nodes in Mobile Operator Network," U.S. Patent Application 2020/0107402 A1, Apr. 2, 2020. [Text](https://patents.google.com/patent/US20200107402A1/en). Read in part.
50. C.-C. Lee, "Contention Management Techniques for Reservation-Based TDMA Systems," U.S. Patent 7 187 669 B1, Mar. 6, 2007. [Text](https://patents.google.com/patent/US7187669B1/en). Read in part, for the description of the MAP message.
51. J. Li, "Research on MAC Improvement Scheme Based on LoRaWAN," in *Proc. Int. Seminar Comput. Sci. Eng. Technol. (SCSET)*, 2023, pp. 177–181. [DOI](https://doi.org/10.1109/SCSET58950.2023.00048). Abstract only.
52. M. Costa, M. Codreanu, and A. Ephremides, "On the Age of Information in Status Update Systems With Packet Management," *IEEE Trans. Inf. Theory*, vol. 62, no. 4, pp. 1897–1910, Apr. 2016. [DOI](https://doi.org/10.1109/TIT.2016.2533395). Open copy [arXiv:1506.08637](https://arxiv.org/abs/1506.08637). Abstract only.
53. P. Hegde, L. Badia, and A. Munari, "Age of Information for Remote Sensing with Uncoordinated Finite-Horizon Access," *ICT Express*, vol. 10, no. 4, pp. 786–791, 2024. [DOI](https://doi.org/10.1016/j.icte.2024.03.001). [Open copy](https://www.dei.unipd.it/~badia/papers/2024_ICTexp.pdf). Read in part.
54. Y. Zhu, Y. Lin, Y.-H. Lo, K. W. Shum, and Y. Zhang, "Age of Information in Random Access Channels Without Feedback," 2026. Preprint [arXiv:2612.03090](https://arxiv.org/abs/2612.03090). Read in part.
55. *Short Range Devices (SRD) Operating in the Frequency Range 25 MHz to 1 000 MHz; Part 1: Technical Characteristics and Methods of Measurement*, ETSI EN 300 220-1 V3.1.1, Feb. 2017. [Text](https://www.etsi.org/deliver/etsi_en/300200_300299/30022001/03.01.01_60/en_30022001v030101p.pdf). Clause 5.4 read.
56. LoRa Alliance, *LoRaWAN L2 1.0.4 Specification*, 2020. [Text](https://lora-alliance.org/wp-content/uploads/2021/11/LoRaWAN-Link-Layer-Specification-v1.0.4.pdf). Table 56 and its text read.
57. R. L. Cruz, "A Calculus for Network Delay, Part I: Network Elements in Isolation," *IEEE Trans. Inf. Theory*, vol. 37, no. 1, pp. 114–131, Jan. 1991. [DOI](https://doi.org/10.1109/18.61109). Record only.
58. A. Munari, "On the Value of Retransmissions for Age of Information in Random Access Networks without Feedback," in *Proc. IEEE Global Commun. Conf. (GLOBECOM)*, 2022, pp. 4964–4970. [DOI](https://doi.org/10.1109/GLOBECOM48099.2022.10001019). Open copy [arXiv:2205.15077](https://arxiv.org/abs/2205.15077). Read in part.
59. L. Tian, E. Khorov, S. Latré, and J. Famaey, "Real-Time Station Grouping under Dynamic Traffic for IEEE 802.11ah," *Sensors*, vol. 17, no. 7, Art. no. 1559, 2017. [DOI](https://doi.org/10.3390/s17071559). Read in part.
60. D. Jiang, H. Wang, E. Malkamäki, and E. Tuomaala, "Principle and Performance of Semi-Persistent Scheduling for VoIP in LTE System," in *Proc. Int. Conf. Wireless Commun., Netw. Mobile Comput. (WiCOM)*, 2007, pp. 2861–2864. [DOI](https://doi.org/10.1109/WICOM.2007.710). Record only.
61. J. Moon et al., "Persistent Allocation Method for Reducing MAP Overhead," IEEE 802.16 Broadband Wireless Access Working Group, contribution C802.16maint-08/009, Jan. 2008. [Text](https://grouper.ieee.org/groups/802/16/maint/contrib/C80216maint-08_009.pdf). Read in part. A proposal, not the standard.
62. A. Rolich, M. Yildiz, I. Turcanu, A. Vinel, and A. Baiocchi, "Rethinking Persistent Scheduling in 5G New Radio Vehicle-to-Everything Sidelink Communications," *IEEE Access*, vol. 13, pp. 164065–164083, 2025. [DOI](https://doi.org/10.1109/ACCESS.2025.3611486). [Open copy](https://publikationen.bibliothek.kit.edu/1000186143/168546968). Read in part.
63. F. Busacca, C. Puligheddu, F. Raviglione, R. Rusca, C. Casetti, C. F. Chiasserini, and S. Palazzo, "Target Wake Time Scheduling for Time-Sensitive and Energy-Efficient Wi-Fi Networks," *IEEE Trans. Mobile Comput.*, vol. 25, no. 3, pp. 3469–3487, Mar. 2026. [DOI](https://doi.org/10.1109/TMC.2025.3617324). Open copy [arXiv:2509.26245](https://arxiv.org/abs/2509.26245). Abstract only.
64. Z. Zhao and I. Kadota, "Toward Practical Age-of-Information Scheduling in 5G Cellular," 2026. Preprint [arXiv:2605.13012](https://arxiv.org/abs/2605.13012). Abstract and introduction read.
65. F. Ferrari, M. Zimmerling, L. Mottola, and L. Thiele, "Low-Power Wireless Bus," in *Proc. 10th ACM Conf. Embedded Netw. Sensor Syst. (SenSys)*, 2012, pp. 1–14. [DOI](https://doi.org/10.1145/2426656.2426658). [Open manuscript](https://nes-lab.org/wordpress/wp-content/uploads/2022/02/ferrari12lwb.pdf). Sections 2 to 6 and 11.3 consulted.
66. LoRaMesher, "Protocol specification," section 5.8.2, release v1.0.0, 2026. [Text](https://github.com/LoRaMesher/LoRaMesher/blob/v1.0.0/PROTOCOL_SPEC.md). Software documentation, not reviewed. The section was read.
67. H. Kurunathan, R. Severino, A. Koubaa, and E. Tovar, "DynaMO—Dynamic Multisuperframe Tuning for Adaptive IEEE 802.15.4e DSME Networks," *IEEE Access*, vol. 7, pp. 122522–122535, 2019. [DOI](https://doi.org/10.1109/ACCESS.2019.2937952). Abstract only.
68. Q. L. Hoang, W.-S. Jung, T. Yoon, D. Yoo, and H. Oh, "A Real-Time LoRa Protocol for Industrial Monitoring and Control Systems," *IEEE Access*, vol. 8, pp. 44727–44738, 2020. [DOI](https://doi.org/10.1109/ACCESS.2020.2977659). Abstract only.
69. H. P. Tran, W.-S. Jung, T. Yoon, D.-S. Yoo, and H. Oh, "A Two-Hop Real-Time LoRa Protocol for Industrial Monitoring and Control Systems," *IEEE Access*, vol. 8, pp. 126239–126252, 2020. [DOI](https://doi.org/10.1109/ACCESS.2020.3007985). [Open copy](https://ksp.etri.re.kr/ksp/article/file/63051.pdf). Searched for the points used.
70. Q. L. Hoang and H. Oh, "A Real-Time LoRa Protocol Using Logical Frame Partitioning for Periodic and Aperiodic Data Transmission," *IEEE Internet Things J.*, vol. 9, no. 16, pp. 15401–15412, Aug. 2022. [DOI](https://doi.org/10.1109/JIOT.2022.3162019). Read in part.
71. D. Todoli-Ferrandis, J. Silvestre-Blanes, V. Sempere-Payá, and S. Santonja-Climent, "Adaptive Beacon Period Configurator for Scalable LoRaWAN Downlink Applications," *IEEE Access*, vol. 11, pp. 83627–83638, 2023. [DOI](https://doi.org/10.1109/ACCESS.2023.3301991). [Open copy](https://zenodo.org/records/11242352). Searched for the points used.
72. L. Scalambrin, A. Zanella, and X. Vilajosana, "A Lightweight Algorithm for Efficient Synchronization in LoRaWAN Class-B Networks," *IEEE Internet Things J.*, vol. 12, no. 16, pp. 32749–32764, Aug. 2025. [DOI](https://doi.org/10.1109/JIOT.2025.3582443). Read in part.
73. D. Zorbas and A. Sabyrbek, "On the Uplink Repetitions in LoRaWAN," *IEEE Netw. Lett.*, vol. 7, no. 4, pp. 342–346, Dec. 2025. [DOI](https://doi.org/10.1109/LNET.2025.3622036).
74. A. Kaburaki, K. Adachi, O. Takyu, M. Ohta, and T. Fujii, "Resource Allocation for Periodic Traffic in Wireless Sensor Network," in *Proc. IEEE Wireless Commun. Netw. Conf. (WCNC)*, 2023, pp. 1–6. [DOI](https://doi.org/10.1109/WCNC55385.2023.10118846). Abstract only.
75. A. Kaburaki, K. Adachi, O. Takyu, M. Ohta, and T. Fujii, "Adaptive Resource Allocation Utilizing Periodic Traffic and Clock Drift in LPWAN," *IEEE Trans. Wireless Commun.*, vol. 23, no. 4, pp. 3795–3807, Apr. 2024. [DOI](https://doi.org/10.1109/TWC.2023.3311679). Read in part.
76. I. Shinko, E. Ballasheni, A. Zyle, D. Nace, E. Mece, V. Kolici, and A. Shehu, "Age-of-Information-Aware Sensor Placement and Scheduling for LoRaWAN Precision Agriculture," in *Proc. SmartAgri&SuSY*, 2026, pp. 1–6. [DOI](https://doi.org/10.1109/SMARTAGRISUSY71530.2026.11690728). Abstract only.
77. C. Garrido-Hidalgo, J. Haxhibeqiri, B. Moons, J. Hoebeke, T. Olivares, F. J. Ramirez, and A. Fernández-Caballero, "LoRaWAN Scheduling: From Concept to Implementation," *IEEE Internet Things J.*, vol. 8, no. 16, pp. 12919–12933, Aug. 2021. [DOI](https://doi.org/10.1109/JIOT.2021.3064430). [Accepted manuscript](https://biblio.ugent.be/publication/8719550/file/8719551.pdf). Searched for the points used.
78. Z. Wang, X. Xu, and J. Zhao, "Spreading Factor Allocation and Rate Adaption for Minimizing Age of Information in LoRaWAN," in *Proc. IEEE HPCC/DSS/SmartCity/DependSys*, 2022, pp. 482–489. [DOI](https://doi.org/10.1109/HPCC-DSS-SmartCity-DependSys57074.2022.00092). Abstract only.
79. *LTE; Evolved Universal Terrestrial Radio Access (E-UTRA); Medium Access Control (MAC) Protocol Specification*, 3GPP TS 36.321 V15.3.0, ETSI TS 136 321, Oct. 2018. [Text](https://www.etsi.org/deliver/etsi_ts/136300_136399/136321/15.03.00_60/ts_136321v150300p.pdf). Clause 5.10.2 read.
80. X. Vilajosana (Ed.), K. Pister, and T. Watteyne, "Minimal IPv6 over the TSCH Mode of IEEE 802.15.4e (6TiSCH) Configuration," RFC 8180, IETF, May 2017. [DOI](https://doi.org/10.17487/RFC8180). Read in part, sections 4.1 to 4.3.
81. S. Duquennoy, B. Al Nahas, O. Landsiedel, and T. Watteyne, "Orchestra: Robust Mesh Networks Through Autonomously Scheduled TSCH," in *Proc. ACM SenSys*, 2015, pp. 337–350. [DOI](https://doi.org/10.1145/2809695.2809714). Abstract only.
82. J. Kim, S. Kim, S. Choi, and D. Qiao, "CARA: Collision-Aware Rate Adaptation for IEEE 802.11 WLANs," in *Proc. IEEE INFOCOM*, 2006, pp. 1–11. [DOI](https://doi.org/10.1109/INFOCOM.2006.316). Abstract only.
83. A. Gorrela, S. V. Gudipudi, N. Choudhury, A. Hazarika, T. Ojha, and A. Jindal, "Frame-Aware Resilient ADR for Relay-Connected LoRaWAN IoT Networks," in *Proc. IEEE ICC Workshops*, 2026, pp. 1–6. [DOI](https://doi.org/10.1109/ICCWorkshops63917.2026.11586449). Abstract only.
84. A. Gamage, J. C. Liando, C. Gu, R. Tan, and M. Li, "LMAC: Efficient Carrier-Sense Multiple Access for LoRa," in *Proc. ACM MobiCom*, 2020, pp. 1–13. [DOI](https://doi.org/10.1145/3372224.3419200). [Copy of an author](https://nws.sg/amalinda/publications/LoRa_LMAC_MobiCom.pdf). Searched for the points used.
85. D. Croce, M. Gucciardo, S. Mangione, G. Santaromita, and I. Tinnirello, "Impact of LoRa Imperfect Orthogonality: Analysis of Link-Level Performance," *IEEE Commun. Lett.*, vol. 22, no. 4, pp. 796–799, Apr. 2018. [DOI](https://doi.org/10.1109/LCOMM.2018.2797057). [Accepted manuscript](https://zenodo.org/records/2571611). Read in full.
86. D. Zorbas, C. Caillouet, K. Abdelfadeel Hassan, and D. Pesch, "Optimal Data Collection Time in LoRa Networks—A Time-Slotted Approach," *Sensors*, vol. 21, no. 4, Art. no. 1193, 2021. [DOI](https://doi.org/10.3390/s21041193).
87. G. A. Beletsioti, K. F. Kantelis, A. Valkanis, P. Nicopolitidis, G. I. Papadimitriou, and M. Louta, "Gateway Energy-Oriented TDMA for LoRa Networks," *Electronics*, vol. 14, no. 22, Art. no. 4496, 2025. [DOI](https://doi.org/10.3390/electronics14224496).
88. G. Yapar, T. Tugcu, and O. Ermis, "Time-Slotted ALOHA-based LoRaWAN Scheduling with Aggregated Acknowledgement Approach," in *Proc. 25th Conf. Open Innov. Assoc. (FRUCT)*, 2019, pp. 383–390. [DOI](https://doi.org/10.23919/FRUCT48121.2019.8981533). [Open copy](https://www.eurecom.fr/fr/publication/6039/download/sec-publi-6039.pdf).
89. L. Tessaro, C. Raffaldi, M. Rossi, and D. Brunelli, "Lightweight Synchronization Algorithm with Self-Calibration for Industrial LoRa Sensor Networks," in *Proc. Workshop Metrol. Ind. 4.0 IoT (MetroInd4.0&IoT)*, 2018, pp. 259–263. [DOI](https://doi.org/10.1109/METROI4.2018.8428309). [Open copy](https://arxiv.org/abs/1809.05604).
90. A. H. Espera Jr., J. L. Banluta, P. C. L. Abar, G. J. N. Undangan, and A. M. Salazar, "Design and Hardware Performance of a LoRa-Based Vehicle Tracking System with Local Data Storage Infrastructure," *Sci. Rep.*, vol. 16, Art. no. 35964, 2026. [DOI](https://doi.org/10.1038/s41598-026-72477-z). Searched for the points used.
91. O. Akporherhe and L. Almeida, "Toward Server-Side Scheduling on LoRaWAN," in *Proc. IEEE 22nd Int. Conf. Factory Commun. Syst. (WFCS)*, 2026, pp. 1–4. [DOI](https://doi.org/10.1109/WFCS67029.2026.11511621).
92. S. Ridho, A. A. Dahlan, Y. Yustini, R. Rusfandi, and F. Ferdiansyah, "Evaluasi Kinerja Eksperimental Mekanisme Gateway-Polled Sequential Access (GPSA) pada Jaringan LoRa Multi-Node Single-hop untuk Aplikasi Internet of Things (IoT)," *Jurnal Teknologi*, vol. 25, no. 3, pp. 258–271, 2025. [DOI](https://doi.org/10.30811/teknologi.v25i3.8301). Abstract only.
93. G. Suman, R. Kumar, M. Tolani, F. Alanazi, M. N. Alanazi, and N. Malviya, "Duty-Cycle Aware Bit-Mapping Based Energy-Efficient MAC Protocol for LoRaWAN," *Ad Hoc Networks*, vol. 193, Art. no. 104366, Dec. 2026. [DOI](https://doi.org/10.1016/j.adhoc.2026.104366). Read in full.
