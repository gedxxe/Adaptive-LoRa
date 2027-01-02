# Adaptive TDMA Scheduling for Point-to-Multipoint LoRa Networks with a Single-Radio Gateway

[Home](../../README.md) · [Reproduction](EXPERIMENTS.md) · [Claims](CLAIMS.md) ·
[References and figure sources](../references/README.md)

## Abstract

We describe an adaptive TDMA schedule for periodic monitoring over one LoRa channel, with one half-duplex Gateway and up to 128 Clients. One signed Beacon assigns slots and spreading factors for 2 to 32 frames of 7.5 s and acknowledges the previous span. The Gateway sizes the span from its transmit-time limit and the announced sampling times.

A fixed calendar that is tuned for each network has younger data than the schedule in networks with joint disturbances that the rule had not seen. In 20 such networks ([Plan 9](#wire-v11-in-unseen-networks-plan-9), `MODEL`, 24 paired seeds each), the geometric mean of the paired ratios of data age, [wire v11](#open-slots-and-the-rescue-slot) with its queue of eight records to the calendar, is 1.813 [1.742, 1.886], and [1.412, 2.327] over the choice of networks. The calendar wins below a Gateway limit of 1 % (1.930 [1.732, 2.150]) and from 1 % on (1.703 [1.545, 1.876]). The schedule delivers 45.3 % of the samples against 58.7 %. With only the newest sample queued the ratio is 1.451 [1.360, 1.549]. Against wire v10 with the same planner and queue rule the data of wire v11 are about half as old, 0.519 [0.486, 0.554]. The calendar knows the initial links and the report periods, sends no acknowledgment and may drop a record after sending it. The schedule has one setting for all networks and keeps an accepted record until its ACK.

Wire v10 had lost the same comparison in 40 other scenarios (Plan 8). The prespecified age ratio is 1.637 [1.380, 1.941] in ten cells with packet-length-dependent reception and 64 or 128 Clients, and 1.664 [1.469, 1.884] across all 40.

In the earlier simulation of 123 cells (Plan 7) we compare wire v10 with a fixed calendar, tuned for each cell, that knows links and periods. In the stable periodic mix (each Client at 60 s with probability 0.2, otherwise at 900 s) the data are 3 to 9 % younger in the mean with 64 Clients at 1 % or more and with 128 at the tested limits from 0.7 %. The calendar is younger there with 16 Clients and with 128 at 0.5 %, and with all 128 at 60 s, random samples, weak links or lost Beacons with blockage (16 Clients or limits up to 0.7 %), and thresholds 3 dB higher (three of four cells, one open). Over all cells the schedule is younger in 73, the calendar in 40, and 10 are open (69, 35 and 19 with simultaneous intervals). In 93 cells the calendar has less time with data over two periods old. Wire v11 has 0.976 [0.974, 0.978] over the 21 cells of this mix, and v10 rounds to the same value. Over the mix, ideal carrier sense and a calendar that knows the sampling times have 4 to 5 % younger data.

Plan 7 repeats its development cells on 40 new seeds. Plans 8 and 9 test new combinations on 24 paired seeds per scenario. Performance on air is NOT MEASURED.

## 1. Introduction

Meters and sensors that report periodically need fresh readings and a way to confirm delivery when links lose packets. LoRa can carry these short reports. A network using one channel can use a Gateway with one SX1262 transceiver. It serves Clients serially, while a concentrator can receive several channels and spreading factors (SF) at once.

One radio changes the problem. It either sends or receives, on one channel and
at one SF. Two Clients that send at the same time can destroy each other's
packets, and the Gateway is deaf while it transmits. Time division (TDMA) can keep assigned transmissions apart, provided that the clocks and radio meet the timing budgets. Control packets still use the same channel as the data. A transmit-time limit of 1 % allows 36 s per hour, including grants and acknowledgments.

This leads to a question that a designer has to answer first: is it better to
schedule with feedback, or to give each Client a fixed slot and never
acknowledge anything? The fixed calendar needs little airtime of the Gateway but has to know the
network beforehand and cannot react. A schedule reacts, but only as often as the Gateway may send.

One signed Beacon gives the slots and spreading factors of the next 2 to 32 frames to as many as 128 registered Clients. The Gateway chooses the span using its transmit-time limit and the announced sampling times. Clients without a slot can use the open part of a frame. The next Beacon acknowledges table slots and up to 31 receptions from open slots.

The design targets industrial monitoring on one channel, where readings are small and a single Gateway can be acceptable. [Section 11](#11-from-the-model-to-an-industrial-trial) describes the validation still needed. Of the single-radio designs in [Table 1](#comparison-with-earlier-designs), some use fixed slots [13], [14], [90] and some schedule data after a wake-up call [15], [30]. Other LoRa protocols place slots by the period of each node [68]–[70], one of them for a single-channel gateway [69]. Haxhibeqiri et al. [10] allocate the periodic slots of one node with one reply, and compute how long such a schedule should last from the airtime of the gateway. Here one Beacon does this for the whole network.

The earlier wire v8 format put slots only in the frame of the Beacon. At 1 % the intervening frames left empty calendar time, and a fixed calendar gave younger data in the model. Wire v9 assigns slots in those frames as well. Its study named the cases in which a calendar stayed ahead: many Clients at short periods, random samples, interference, lost DATA and drifting links. Wire v10 adds one part against each of them.

## 2. Research questions and contributions

The work follows design science research [1]: build an artefact, state what it
should improve, and test that against alternatives. The outcome is the age of the
data at the Gateway in reporting periods ([Section 4](#objective)).

| | Question | Not supported when | Evidence needed |
|---|---|---|---|
| RQ1 | How many slots can one Beacon and one half-duplex radio serve, and what does a transmit-time limit of the Gateway cost in slots, in waiting time and in age? | The firmware needs more time than the calendar reserves | `ANALYTICAL`, then `BENCH` |
| RQ2 | Under which limit, number of Clients, loss and traffic does a schedule with grants and acknowledgments give younger data than a fixed calendar and ALOHA without feedback? | The hypotheses of the plan fail | `MODEL`, then `FIELD` |
| RQ3 | What do the length of the span, repeated slots, the announced sample time, the open slots, the order of the slots and the SF rule each contribute? | The hypotheses of the plan fail | `MODEL` |
| RQ4 | Do the results hold on air? | The test in [Section 11](#11-from-the-model-to-an-industrial-trial) fails | `BENCH`, then `FIELD` |

Evidence has five classes. `ANALYTICAL` is a calculation, `MODEL` a simulation of
frames over a modeled channel, `HOST_SM` the Gateway and Client code of the
firmware over a simulated radio. `BENCH` and `FIELD` are measurements on boards.
No result here has the last two classes.

### What is new

In the works that we checked, none combines all of the following: a LoRa Gateway with one half-duplex transceiver sends one Beacon that grants slots for several frames, sets the number of these frames before each Beacon from its own airtime limit and the needs that it knows, among them the next samples that the Clients announced, and acknowledges in the same packet DATA received since the last Beacon. The Gateway uses the same settings across the evaluated cells, starts with a Client registry, then learns their link and reporting state online. The tuned calendar gets initial links and periods offline.

1. **Online grants and feedback.** One scheduled Beacon gives the grants for 2 to 32 frames of 7.5 s and acknowledges the previous span. The Beacon can encode Clients in a compact list. The Gateway selects the table form and span before each transmission. Global and Light [86] also broadcast multi-frame schedules with group feedback. They minimize bulk collection time under a different traffic model. TS-LoRa [9] derives recurring slots at registration, and one packet at the end of each frame gives the size of the network, from which the nodes compute the length of the next frame, and acknowledges the frame. LWB [65] recomputes round timing and slot maps from stream requests and packet capacity on a flooding network.
2. **Cost of this packet format.** We calculate the shortest affordable span for single-slot entries and bound the number of sent Beacons until a slot or authenticated reception under the completed-calendar premises of Proposition 3. Proposition 4 gives a lower bound for a relaxation that excludes Gateway feedback airtime. The numerical estimate has no certified error bound.
3. **Comparison under stated assumptions.** We report age and delivery under stable load and under joint disturbances. The reversal from Plan 7 to Plan 8 shows where the offline-tuned calendar wins in the modeled grid, and Plan 9 shows that the improved wire v11 does not reverse it back in unseen networks. The queue policies, prior information and traffic assumptions are part of each comparison.

The firmware and the model compile the same code for
packet sizes, slot tables, SF and airtime account. [Section 11](#11-from-the-model-to-an-industrial-trial)
gives the steps to a trial in a plant. One pair of boards has run at close range, and performance of a network on air is NOT MEASURED.

Haxhibeqiri et al. [10] allocate recurring slots per node from its traffic needs and account for the Gateway's duty cycle. LoRaMesher [66] and the adaptive LoRaWAN beacon [71] size a period from airtime limits. [Literature search](../references/README.md#literature-search)

### Design precedents

None of the parts is new, and neither are the five that wire v10 adds ([related work](#recovery-lists-and-losses)). The contribution is the combination and the evidence for it. A schedule period computed from reported demand [65] or from a duty cycle [10], [66], [71],
slots for several periods in one control packet [10], [39], [48],
a grant that repeats [21], [60], [61], a slot only when the next packet is expected [59], contention in slots that nobody owns [40], [41], [51], [70], one packet that acknowledges many [8], [9], [11],
[29], the newest sample first [45], a node that announces its next packet [7] or its period [10], [65], an
index of age and probability [2], [6], [37], and an SF threshold that moves with the losses [14], as the SINR offset in cellular networks [38], all have earlier sources. The airtime account that stays within its limit across resets is a token
bucket that starts empty. The index of [Section 5](#who-gets-a-slot) is a heuristic, and the study shows
that it hardly changes the age against the order of the due times when the samples are periodic. The design is not the best one everywhere, and
[Section 9](#9-results) says where a calendar is better.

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
| This work | Yes | Announced and learned demand, free slots for the others | SNR and unanswered polls | One packet for a span | Signature and AES-CCM | **Not yet** |

The acknowledgment and protection columns reflect the material checked for each work. For [51] the source was the abstract.

| Work | One control packet covers | What sets the length | Access without a slot |
|---|---|---|---|
| LoRaWAN Class B [34] | 128 s, downlinks only | Constant | ALOHA uplinks |
| Adaptive beacon period [71], Class B | One beacon period, downlinks only | Computed at run time from the number of devices and a capacity under the duty cycle | ALOHA uplinks |
| Two-hop real-time LoRa [69] | No table. Each node computes it from the shared periods | Not applicable | Not checked |
| Nico [40] | A cycle of 240 s. A reservation ends after at most 3,600 s, and a node that misses a beacon is silent in that cycle | Constant | First 216 s of the cycle |
| Haxhibeqiri et al. [10] | All slots of one node until its next synchronization | Clock accuracy, a period that the node asks for, or an optimum computed offline from the airtime and wait of the gateway's replies and the traffic period | Synchronization requests |
| Liu et al. [21] | All slots of one node until a new allocation or a release after a timeout | Silence of the node, or need for its slots | Access requests in one reserved slot |
| Low-Power Wireless Bus [65], IEEE 802.15.4 with several hops | One round. The next one follows after 1 to 30 s in the prototype. | Computed for each round from the reported periods and the slots of one schedule packet | Contention slot, and requests in data packets |
| LoRaMesher [66], a LoRa mesh | One superframe | Computed from the transmit time of the manager and a duty-cycle target | Not checked |
| DynaMO [67], IEEE 802.15.4 DSME | A multisuperframe | Changed at run time with the size of the network | Contention period |
| DSME-LoRa [39] | One slot in every multisuperframe, agreed by request, response and notify | No limit found in the text | Contention period |
| J. Li [51] | Not stated in the abstract | Not checked | Slots that nobody owns |
| Power-line beacon [48] | The current and later beacon periods, number given in the beacon | Chosen by the coordinator, rule not looked up | CSMA in a region that the beacon allocates |
| This work | 2 to 32 frames, 15 to 240 s | Airtime limit of the Gateway and the known needs, such as announced samples | Free end of each frame, SF9. One SF10 slot in each 3rd frame or in each frame after a long silence |

**Table 1.** Earlier designs, and how long one control packet is valid.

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
packet before it arrives. A transmit-time limit, the duty cycle, applies to each
transmitter: at 1 % a radio may send 36 s in an hour. A Gateway that sends control
packets for many Clients reaches this limit first.

### Related work

**One radio at the gateway.** Ngo et al. [13] run a TDMA network with one SX1278 and
three nodes. An authenticated beacon starts the frame, every node has a fixed slot,
and the measured delivery was 96.93 to 98.77 %. Coutinho et al. [14] reserve
superframe slots by address. Their packet forwarder sets SF and power from the stored
SNR and the number of lost packets, and sends the new values in an acknowledgment
after a configured number of packets. This is the closest work to our SF rule. Espera et al. [90] use the same board type as this project for a fixed TDMA cycle of 10 s with a beacon of 1 byte. They tested it with up to five active transmitters in short controlled trials, and a collision model projects 97 nodes for that cycle. Piyare
et al. [15] give each node a second, short-range wake-up receiver, which a cluster head triggers. The
gateway asks for the data of one node or of a cluster, and the nodes of a cluster send
in the order of their numbers. Prapas et al. [30] extend this in a simulation: a node
without data says so, and the nodes after it send one slot earlier. This is the
closest single-radio work to our use of demand. Zhong and Nie [16] confirm each uplink of eight
nodes with one SX1278, and Bine and Aylon [17] compare a gateway with one SX1262 to
one with two channels and lose 15 to 20 % of the packets of 20 devices without a
schedule, although the nodes sense the channel first. None of these designs ranks the nodes by the age of their data or knows the
demand before the frame starts. The simplest alternative is polling: Ridho et al. [92] trigger one to four nodes in turn, and each packet then costs a packet of the gateway.

**Beacons, slots and group acknowledgments.** The low-latency mode of IEEE 802.15.4e
[29] has the frame that is closest to ours. In a star network each node has a time
slot, and the beacon holds one bit for each slot of the previous superframe, except the slots for repeats. A node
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

**Schedules for more than one frame.** In the Low-Power Wireless Bus [65] each node reports the period and the start time of its packets, in a contention slot or with its data. The host adds the rates
and sets the period of the rounds so that every round uses all slots that one schedule packet can hold, within 1 to 30 s in the prototype. The goal is
a low radio duty cycle of battery nodes. In our case the transmit-time limit of the Gateway sets
the shortest span, and the length of the Beacon grows with the table. LoRaMesher [66] sizes a mesh superframe from the transmit time of its manager, a duty-cycle target and a minimum sleep fraction. DynaMO [67] adapts the multisuperframe of DSME to the size of the network.
Tessaro et al. [89] calibrate clock drift online for LoRa TDMA. In LoRaWAN Class B the beacon period has been adapted to the number of devices and the duty cycle, for downlinks only [71], and to the predicted clock error [72].

In DSME, a mode of IEEE 802.15.4, a beacon interval holds several
superframes with a contention period and guaranteed slots. Álamos et al. [39] ran it over
LoRa, after a first study [12]. In a power-line network the beacon holds a persistent schedule and the number
of later beacon periods for which it is valid, so that a station can miss a beacon and
still know its slots [48]. Zorbas [42] names the distribution of the schedule as the critical problem of
time-slotted LoRa under a duty cycle. Haxhibeqiri et al. [10] come closest for LoRa. A
node states its traffic period, and one reply assigns all its slots until the next
synchronization, packed in a Bloom filter because the list would be too long. In their
simulation a reply of 28 B serves a node with a period of 10 min for one day. A longer time between replies serves more nodes
under the duty cycle of the gateway, but clock drift then widens the slots. They compute the optimum of the two. Garrido-Hidalgo et al. [77] built the system
with a concentrator and took the slot length from measured drift.

**Slots that the nodes compute.** Hoang et al. [68] give each slot a logical index, so that the slots of a node meet its period. Tran et al. [69] analyze this for up to 200
nodes and a single-channel gateway. The nodes share their periods, and each computes the same schedule. In TS-LoRa [9] the slot follows from the address. Why then send a table?
With a table the Gateway can react in the next span to a lost record, a restart, a new or absent Client and a changed SF, and no Client needs the current data of the others.
The price is the airtime of the Beacon. This argument is not tested: no arm of the study computes the table in the Clients. The nearest arm is the calendar with known
sampling times, which gives younger data with 64 or 128 Clients.

**One grant for several slots.** An entry of our Beacon can give a slot in every *k*-th frame.
Cellular networks have done this for a long time, for the same reason. In LTE one grant
keeps its resources for the periodic packets of a voice call [60], and a proposal for IEEE
802.16 groups users with the same allocation period to shrink the map in each frame [61].
Without a central scheduler the price is known as well: in 5G vehicle links two users that
collide keep colliding, and new grants can give younger data than persistent ones even for
periodic messages [62]. In Wi-Fi an access point agrees on wake times with each
station, and Busacca et al. [63] place them under an age constraint. On LoRaWAN, Liu et al. [21]
give each device a slot in every $`2^k`$-th frame, with a concentrator, a separate radio
for synchronization and no acknowledgment. In these works an allocation holds until it is
changed or released, in [21] after a timeout and in LTE also after a set number of empty transmissions [79]. Ours ends with the span, so a lost Beacon cannot leave a Client with an old slot. The repeat ablation favors repeated entries in the tested cells where the Gateway limit is tight ([Section 9](#rq3-parts)).

**Reserved slots and open access.** The combination of both on a LoRa gateway built from single-channel modules is known as well. Nico [40] divides a cycle of 240 s into 216 s in which every node
may send and 12 slots for nodes that asked for one. A reservation is valid for at most 15
cycles. RT-LoRa [41] has a contention period with slotted ALOHA, a contention-free period
and a window for the group acknowledgment. Hoang and Oh [70] first place the slots for periodic data and leave the
unscheduled slots of the frame to event data, by contention. This is the closest LoRa precedent of our open slots. J. Li [51] combines slotted
ALOHA and TDMA on LoRaWAN: nodes with burst data compete for slots that are not allocated.
A patent application describes a LoRaWAN beacon that tells the nodes when the channel
changes between scheduled and random access [49]. Outside LoRa, packet reservation multiple
access lets a periodic terminal keep a slot that it won by contention [44]. Satellite
networks serve requests first and give the free slots to the other terminals in turn [43],
and cable networks announce grants, a contention region and the acknowledgment of requests
in one packet [50].

<a name="recovery-lists-and-losses"></a>

**Recovery, lists and losses.** The rescue slot, the list, the steady slots and the weighed losses follow known ideas. A Client that missed the Beacon keeps its clock for a limited time and sends in a reserved contention slot, similar to the shared cell of the minimal
TSCH configuration [80], which each node knows without a schedule update. Reserved slots and repeating entries are close to autonomously computed cells [81] and to semi-persistent grants [60], [62]. Ours end with the span. A rule-based table lets one short field stand for many entries, as computed schedules do [9], [68], [69].
The Gateway chooses the form before each Beacon. A rate rule that does not lower the rate for collisions is known from Wi-Fi, where CARA [82] finds them with RTS/CTS. For LoRaWAN, a recent frame-aware ADR [83] uses the metadata of received frames against needless SF increases under collision loss.
As these works do, our Gateway does not raise the SF for losses that the measured SNR margin does not explain.

**Slots from reported demand.** Hashim et al. [36] simulate 30 nodes and one gateway.
Each node sends its event state with its data. At the start of a frame the gateway ranks
the nodes by event state and distance and sends the slot map of the next frame in a
beacon. The other nodes share the remaining slots in turn. It uses neither the age of the data nor
the time of the next sample. We found no wait bound, no acknowledgment and no transmit-time limit for
the gateway in the text. A node that sends the time of its next packet is known from MRMAC [7], and a node
that states its period from [10]. An access point can also estimate it. In IEEE 802.11ah, Tian et
al. [59] derive the interval and the next packet of each station from its earlier packets and give a slot only in the
beacon intervals in which a packet is due. Zhao and Kadota [64] estimate the time stamps of the samples at a 5G base
station. In [43] a request can travel in a data packet. Such a
request reports a packet that already waits. Our byte gives the time of a sample that does
not exist yet, so the Gateway can place the slot after it. This helps only if the Client
knows that time.

**Multi-frame grants and group feedback.** Global and Light [86] broadcast a multi-frame plan for bulk data collection and use TS-LoRa group ACKs. Light sends one entry (node, SF, slot) for each node and repeats it in the following frames. Global plans every transmission and encodes runs of frames in which a node keeps its slot. So a short table that grants slots in many frames is known for LoRa. The length of that plan follows from the amount of data. Its slots keep the duty cycle of each node, and a separate SACK packet carries the feedback. It is not chosen online from the airtime limit of the Gateway. GEOT [87] sends changes to a periodic TDMA program across multiple Gateways and SF groups. A2S2-LoRaWAN [88] gives groups periodic slotted ALOHA windows with aggregated acknowledgments and retries. LoRaHART [8] combines hardware-aware TDMA with multicast feedback and contention retries for periodic traffic. Suman et al. [93] start each frame with a control packet that gives slots to the critical nodes. The other nodes request a slot in a contention period, with two priority bits, and get an acknowledgment of the request. A grant holds for one frame. The text describes no acknowledgment of DATA. Its duty cycle is the share of cycles in which a node of a class is active, and the airtime of the gateway is not a limit. The gateway has the power ratings of an SX1301. The authors model energy and maximum latency, which we do not, and serve priority classes, in a simulation with up to 400 nodes and without data age.

**Closest one-packet design.** The TS-LoRa packet [9] serves one frame of one SF and is sent in every frame. The length of the frame grows with the number of nodes, and its minimum follows from the duty cycle of the nodes. The authors check that the packet of the gateway also keeps 1 %. So frame length and group acknowledgment in one packet under a duty-cycle rule are known for LoRa. The packet grants no slots over several frames, and the length is chosen neither from the wait that a packet of this size costs under the limit of the gateway nor from the time of the next samples. Its authors name fewer such packets, each with the acknowledgments of several frames, as future work. In the test one gateway handled the joins and a second one the data.

**Other scheduled LoRa.** Akporherhe and Almeida [91] divide a TDMA frame that is normally of constant length on a LoRaWAN server anew as nodes join or leave, and send each node its slot together with the acknowledgment. They tested five nodes. TS-LoRa [9] computes slots from addresses and acknowledges a
frame with one packet. Its test used one-channel gateways. FREE [11] plans SFs and slots for bulk uploads and acknowledges them
with a bitmap. LoRaHART [8] schedules known periodic traffic with a multicast
bitmap and repeats at the next SF. RTPL [26] uses earliest deadline first. ATS-LoRa
[19] sizes parallel channel and SF frames from node density and the end nodes’ duty-cycle rule. LA-EXP [18] serves the group with
the largest probability of a waiting event report. Liu et al. [21] synchronize 20
nodes with beacons on a separate LoRa channel and compute the allocation.

**Scheduling for age.** The age of information is the time since the newest
received sample was generated [4]. Kadota et al. [2] derived Max-Weight rules that
rank sources by the expected decrease of the squared age. For random arrivals, Kadota and Modiano [3] rank them by the expected decrease
of the age itself. When the scheduler does not see the arrivals, it can learn
from polls, as in WiFresh [6] and in the Wi-Fi network of Balci et al. [5]. Liu et al.
[37] solve this case for an uplink in which the access point does not see the arrivals.
Their Max-Weight policy ranks a node by its weight, its probability of success and the
expected drop of its age. [Section 5](#who-gets-a-slot) compares it with ours. Report
rates from visits are known from web crawling [24]. Our index is a heuristic of this family. We do not claim that it
is optimal.

**Age over LoRa.** Kaburaki et al. [74] allocate periodic uplinks centrally and report a better age than ALOHA in simulation. Their later scheme [75] sets the
offset and channel of each node from its period and clock drift. Shinko et al. [76] schedule each slot by a Whittle index under a duty cycle, and
Wang et al. [78] choose SF and rate for a low age. In [75] the duty cycle limits the downlinks of the gateway. We read only the abstracts of [74], [76] and [78], which do not mention the airtime that grants or acknowledgments cost the gateway.

**Order of the queue.** To send the newest sample first is a known optimum. Bedewy, Sun and
Shroff [45] prove that this order minimizes the age for independent exponential service
times and any size of the buffer, if a newer packet may interrupt an older one. With an
infinite buffer it also delivers as many packets as any other order. Costa et al. [52]
analyze a source that discards older samples, and WiFresh [6] uses the order in a real
network. Our Client starts with the newest record and then gives the stored ones turns. The
proofs do not cover a transmit-time limit or an acknowledgment that comes frames later.

**Feedback under a transmit-time limit.** Badia and Munari [46] study one source that gets
samples at random times and may send only in a small share of the time. In a second paper
[47] they ask when feedback is worth its cost, which the sensor pays with fewer
transmissions. Feedback then helps on poor links and at a small cost. At a duty cycle of
1 % and a feedback that costs as much as a transmission, the age almost doubled on good
links. Hegde et al. [53] treat up to 50 nodes that contend for one channel. A fixed
schedule without feedback was better at light load, and feedback became useful with
congestion. Their benchmark is a fully coordinated schedule with feedback at no cost. Munari [58] shows for slotted ALOHA without feedback that a repeat of an old
sample lowers the age when new samples are rare and packets are also lost on the channel. With collisions as the only loss, repeats never help. Zhu et al. [54] optimize access without
feedback and note that their comparison with feedback protocols leaves out the channel time of the feedback. Over
LoRa, Yavascan et al. [22] adapt threshold ALOHA to a duty limit, and Metin et al. [25] built it and measured fresher data
without feedback ([Section 10](#10-discussion)). Zorbas and Sabyrbek [73] compare acknowledgments with blind repeats when the duty cycle and the half-duplex radio of a LoRaWAN gateway limit the
acknowledgments. Repeats improved reception by 11 % on average over the calculated cases, and acknowledgments were slightly better at low traffic with more than one gateway. Our comparison differs: the outcome is the age, one packet
carries grants and acknowledgments for all Clients, and the opponent is a calendar with blind repeats.

**Carrier sense and other SFs.** LMAC [84] uses the channel activity detection of an SX1276 for carrier sense. The median share of successful detections over the places was 98 % indoors and 94 % outdoors, for one SF at a time, and with 50 nodes the goodput was up to 2.2 times that of ALOHA. Our arms with carrier sense detect the Clients that they can hear at once and ignore bursts from outside. They are idealized references.
Croce et al. [85] found rejection thresholds between SFs of 8 to 25 dB with an SX1272, depending on the pair, and saw capture between packets at SF7. We schedule one SF at a time. The model has bursts from outside in some cells and does not treat interference by SF. It asks for 6 dB for capture in ALOHA and counts all packets in one shared open slot as lost.

**Industrial use.** Haxhibeqiri et al. [23] measured LoRa coverage in an
industrial hall. Tamang et al. [27] ran LoRaWAN in a university building with
machinery. In one test one of eight nodes lost 3.66 % of its uplinks because the gateway was transmitting. This is the
half-duplex cost that a schedule avoids. Todoli-Ferrandis et al. [28] study
industrial polling over LoRaWAN.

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

![The span of one Beacon without a limit and at 1 %, each on its own time scale](figures/adaptive-frame.svg)

**Figure 3.** Wire v11 spans without a transmit-time limit and at 1 %, each on its own time scale. Orange is packet airtime, dashed and grey boxes are whole slots.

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

Without a transmit-time limit a span of two frames has room for 28, 21, 12 or 7 table slots in
15 s and for at least four open ones. Wire v8 had 32, 32, 21 or 13 and no open part, so the new format has less room
when all links are weak and the limit is absent. Under a limit the Beacon is the bottleneck and
not the time. At 1 % wire v8 could announce 4.6 slots for each 15 s. A span announces 8.5, and 17.1 if each
entry has four slots ([Section 6](#6-analysis)).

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

Algorithm 1 shows the Gateway of wire v11. Wire v10 in Plans 7 and 8 had neither the `often` and `shift` fields nor the drain rule.

<img src="figures/adaptive-algorithm-gateway.png" alt="Algorithm 1. Choose the span and its table under the transmit-time limit, use a compact list if entries cannot serve the demand, send the Beacon and learn from each slot." width="620">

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

Under a transmit-time limit the Gateway earns airtime at a constant rate. A Beacon of airtime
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

In the model (`MODEL`, development runs on used networks) the length rule itself needs the sampling times little. The shortest span with an affordable nominal full table, a rule from the airtime limit, comes near parity: the age of wire v11 is 0.983 [0.962, 1.004] times as high in the joint networks with eight records, 0.960 [0.947, 0.973] with the newest sample only and 1.001 [1.000, 1.001] in the basic networks with 64 and 128 Clients ([test of the length](../../logs/test/iteration-102-span.md)). The announced times pay together with the rules that go with them, such as repeats, open slots and the handling of losses: against the rules of the firmware for Clients that announce nothing the ratios are 0.964 [0.948, 0.980], 0.922 [0.907, 0.937] and 0.922 [0.910, 0.934] ([test of the announced times](../../logs/test/iteration-102-announced.md)).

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

The table is the rule of wire v11. Wire v10 in Plans 7 and 8 had the rescue slot in each 7th frame, no chance and an end at 2,400 s.

**Why.** The Clients at the edge of the SF9 Beacon carried the whole excess age with drifting links ([Section 10](#10-discussion)). They can still be heard at SF10. One SF10 slot takes the place of the two
reserved SF9 slots. The Client starts by its own clock, counted from its last Beacon, and aims at the middle of this room. The room covers a clock difference of 100 ppm for 2,400 s ([Section 6](#rescue-slot)). The Gateway listens in the whole room, also in a pause. The Gateway passes valid DATA to the application. The list of open acknowledgments ends at frame offset 31 from the Gateway Beacon.

**Why the Beacon tells the rule.** The model and the host tests count two colliding packets in one rescue slot as both lost. Collisions on air are NOT MEASURED. With wire v10 the slot had no random choice, so two Clients without a Beacon that both had a new record in every rescue frame lost all of them: 0 of 72 packets in a host test ([log](../../logs/test/iteration-093-development.md)). A slot in each frame with a chance helps many silent Clients, but takes SF9 slots from the others where nobody is silent. So three bits of the Beacon carry the rule. The slot comes every third frame by default. It switches to every frame at 10 % silent among known Clients. It switches back below 5 % or when no Clients are known. Known are the Clients that answered or were received in a rescue slot in the last 4 h. The chance is the largest of 1/2, 1/4, 1/8 and 1/16 with which at most two silent Clients send in one slot in the mean. For more than 32 silent Clients it stays at 1/16. The Gateway counts recent answers and uses the last transmitted rule during pauses. A Client that has measured its clock over at least 900 s may go on for up to 4 h. [Rescue rule](../en/SCHEDULED_LINK.md#rescue-slot) · [Clock estimate](../en/SCHEDULED_LINK.md#measured-clock)

### Data rate

The Gateway chooses the SF of each table slot with Algorithm 3. The figure abstracts which polls count as due and how their byte counters saturate. [Link and poll updates](../../src/common/protocol/demand_schedule.h)

<img src="figures/adaptive-algorithm-adr.png" alt="Algorithm 3. Smooth the SNR, correct the thresholds by the likelihood of each answer and miss, and choose the lowest SF that the corrected SNR allows." width="620">

$`\bar y_i`$ is the mean SNR of received DATA with weight $`\alpha=0.25`$,
$`\Gamma_\sigma`$ the assumed threshold of SF $`\sigma`$ (−7.5, −10, −12.5 and
−15 dB for SF7 to SF10), $`h=1.5`$ dB a margin before a lower SF, and $`b_i`$ the correction of the thresholds, from $`b_{\min}=-1`$ dB to $`b_{\max}=8`$ dB.

**Why.** A rule that counts each loss takes interference for a weak link, and answers with longer packets. With 10 % of the DATA lost at random the earlier rule moved $`b_i`$ to its limit.
Now a poll moves $`b_i`$ only as far as the margin leaves its result open. The SF decodes with probability $`u`$, by a curve of width $`\omega=1`$ dB, and a share $`\varphi=0.2`$ of the polls is assumed to
fail for other reasons. Each result gives a gradient step of $`\delta=0.5`$ dB on its likelihood ([Section 6](#correction-of-the-thresholds)).
At most two misses of a run count, and only if the next DATA has the same boot number. For announced samples all polls of one Client under one Beacon count as one miss, because they share that Beacon. One case escapes this rule: after DATA in a reserved slot each later miss of the span counts ([ERR-295](../en/ERROR_LOG.md), open).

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

If each Beacon is lost independently with probability $`\varepsilon`$, the next one that a Client hears comes $`\varepsilon/(1-\varepsilon)`$ spans later in the mean. So of two spans that serve every due sample the shorter one has the shorter wait after a lost Beacon. *Limits:* the table must also fit the frames in time, and the mean wait ignores the reserved slots.

<a name="bound-on-the-wait"></a>

### Bound on the wait in sent Beacons with completed calendars

The wait of a Client counts sent Beacons. It starts with the session, and again with each table slot that was not [taken back](#dead-spans) and with each authenticated DATA from it. The rank of a Client counts from its last turn. Neither DATA in a rescue slot nor an empty slot for older records renews this turn. The Builder first tries the Clients whose last turn is more than $`W=16`$ Beacons ago, the oldest turn first, with one entry of one slot for each, before it tries anything else.

**Proposition 3 (conditional bound).** In Adaptive Mode, fix the registry at up to 128 Clients and the payload ceiling at 32 B. Assume a single Gateway session, at least two frames between sent Beacons, an SF10 spacing $`\psi`$ of a Client of at most 33 frames and the full 32-frame search range. Assume completed Beacon calendars: the Gateway processes the calendar of each counted Beacon to the end of its last frame. It counts the Beacons since the last turn of a Client in 16 bits, and we assume that this count wraps for no Client. This holds in any session of fewer than 65,536 sent Beacons, so in any session shorter than 11 days. Let the Clients have the same one-hour limit as the Gateway, with no separate dwell limit.

A Client is *overdue* if its last turn is more than 16 Beacons ago. The overdue Clients form the group. A Client of the group is *blocked* at a Beacon if fewer than $`\psi`$ frames passed since the last send time that the Gateway holds for it (`sent_`). The Builder may then refuse it a slot at SF10, though it can still place it, for example as an entry with a steady rate. In the group only DATA in a rescue slot can cause this. The *wait* starts and ends with the events above, so a rescue reception ends it but does not change the rank. A slot is *taken back* if the Gateway undoes the polls of its frame. It can do so at the end of a later frame of the span, and a later answer does not restore them.

Then the wait of each Client ends within the calculated number $`H_{\mathrm r}`$ of sent Beacons if no slot is taken back during the wait. If in addition no Client is blocked at any Beacon after the first 16 of this wait, it ends within $`H`$. With slots taken back, in whole spans or in a part of a span, the bounds are $`16+3(H_{\mathrm r}-16)`$ and $`16+3(H-16)`$.

| Transmit-time limit | SF10 spacing $`\psi`$ of a Client, frames | $`H`$, no Client blocked | $`H_{\mathrm r}`$, also with blocked Clients | $`H`$ with slots taken back | $`H_{\mathrm r}`$ with slots taken back | Longest wait in the hostile search | The same, two of three spans taken back |
|---|---:|---:|---:|---:|---:|---:|---:|
| 0.5 % | 28 | 21 | 48 | 31 | 112 | 18 | 21 |
| 0.7 % | 19 | 21 | 39 | 31 | 85 | 18 | 21 |
| 1 % | 13 | 21 | 33 | 31 | 67 | 18 | 21 |
| 2 % | 6 | 27 | 32 | 49 | 64 | 20 | 30 |
| No limit | 1 | 35 | 35 | 73 | 73 | 30 | 57 |

*Proof.* We follow one Client through its wait. *Entry.* Take the 17th Beacon after the start of the wait, and let no event have ended the wait before. The last turn of the Client is at least 17 Beacons old, so it is overdue. Its last send time is not later than the event that began the wait, and that lies at least one frame before the first of these Beacons. The 17th comes at least $`2\cdot16=32`$ frames after the first. So the last send time is at least 33 frames old, and the Client is not blocked. The same holds at each later Beacon. A Client whose wait began with rescue DATA or with an empty slot for older records kept its rank and can be in the group earlier. The Clients ahead can be blocked. Later entrants follow all of them. A slot for an entry of the group, or DATA in a table or open slot, removes a Client ahead. A rescue reception does not.

*Entries.* For each size of the feedback, up to 216 acknowledged slots, 31 open receptions and one echo, let the Builder reserve the airtime of the largest table that it permits. Let $`c_f`$ be the number of SF10 slots that fit in frame $`f`$ beside it. While fewer than $`\sum_fc_f`$ entries are placed, some frame holds fewer than $`c_f`$ of them, and each takes at most the time of an SF10 slot in this frame. So one more slot of any SF fits there. The guard of a slot depends on its frame but not on its Client, which keeps this count valid. Let $`g`$ be the smaller of the entry cap and $`\sum_fc_f`$. The Builder goes through the group by rank. It can skip a blocked Client at any time, even with an empty table, but it skips no Client that is free to send before $`g`$ entries of the group are placed. The time kept free for open slots and the repeats of Clients with random samples do not matter here, because both apply only after the group is placed. Within one session the rescue packet uses the room of the reserved slots, which no table takes. After a restart the old grid can overlap the new one. [Frame grid](../en/SCHEDULED_LINK.md#frame-grid)

*Choice.* Let $`E`$ Clients of the group be free to send. The first pass ends early only at a table that serves the whole group, blocked Clients included, which needs room for at least $`E`$ slots. So the pass reaches every length in its order up to the first one that could hold $`E`$ slots at SF7. If no length ends it, it also reaches the table of 32 frames with a pause. These are the required candidates. The Builder may skip one without building it, but only if the most slots it could hold give no higher score than the best table so far, so the score of that table bounds it. Each of the others serves all $`E`$ free Clients or holds at least $`g`$ entries of the group, so its score is at least $`\min(E,g)`$ divided by the square of its largest gap. In both cases the best score after this candidate is at least this value. Repeats and list slots can only raise it. One rule can lower it again: a complete table of at most eight frames becomes the best one also with a lower score. It serves the group, so it holds at least $`E`$ slots, and only a length that could hold $`E`$ slots at SF7 can do this. Its score is at least $`E`$ divided by the square of the largest gap of its length. A table with a list that comes later in the search has to beat only this score. So the *floor* is the smaller of two values: the best guaranteed score among the required candidates, and the least $`E/G_{\max}^2`$ over the lengths up to eight frames that could hold $`E`$ slots at SF7, where $`G_{\max}`$ is the largest gap that the length allows. A table of turns replaces the best table only if it serves the whole group. Now take a table that leaves out the followed Client, which is free. If the guaranteed number $`g`$ of its length is the entry cap, it holds single slots of the group and nothing else: with fewer than 64 entries less than ten bits are left, and with 64 entries no list is allowed. Its score is therefore known, and it is ruled out if this is below the floor. For a length with a smaller guaranteed number nothing is ruled out, because a Client that waits for an SF10 slot can find no room where later ones at SF7 still fit. Every other table of entries, also with a list of first frames, places the group first and gives at least its guaranteed number. This says nothing about a table that leaves out blocked Clients only. Such a table can hold other slots after the group, but it serves the followed Client. A table of turns, with or without a pause after it, is refused if it leaves out any Client of the group, and a Client of the group is never a member of the list. So a chosen table of turns serves the whole group. A complete table of up to eight frames does so too.

*Older records.* The rule that lets a filled queue empty changes slots only after the group is placed. If the Builder drops the rule, it repeats the whole search without it, and the argument holds for that search. *Count.* Let $`m(E)`$ be the least guaranteed number $`g`$ over all feedback sizes and all lengths that are not ruled out for $`E`$. A blocked Client is skipped, or it is placed once, in a later frame or at a lower SF, and then its entry counts too. All entries that are placed before the followed Client is skipped belong to Clients ahead of it. So at position $`p`$ it is served, or at least $`m(E)`$ Clients ahead of it are. If at most $`c`$ Clients are blocked, $`E\ge p-c`$, and the wait is at most $`w(p)=1+\max w(p-m(E))`$ over all $`E`$ from $`\max(1,p-c)`$ to 128 with $`m(E)<p`$, or 1 if there is none. $`w`$ is made nondecreasing in $`p`$. The value $`16+w(128)`$ is $`H`$ for $`c=0`$. A frame has at most one rescue slot, and a reception blocks its Client in the next $`\psi-1`$ frames only, so $`c=\psi-1`$ gives $`H_{\mathrm r}`$. *Slots taken back.* Call a span *touched* if `DeadSpan` undoes polls at the end of at least one of its frames. It then puts back the last turn, the last send time and the other fields that empty slots change to their values from before the span, also for earlier frames of the span. Clients that answered in the span are left out, and the send time of rescue DATA stays. A table answer ends this for the later frames, but the span stays touched (`undone_`). So no Client behind the followed one gets ahead of it. While the followed Client still waits, a touched span keeps or improves its rank and costs one Beacon. `DeadSpan` counts the touched spans in a row and undoes nothing in the span after two of them. A clean step of the recursion therefore takes at most three sent Beacons, with up to two touched spans before it. This gives $`16+3(H-16)`$, and the same with $`H_{\mathrm r}`$. ∎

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

| Clients, limit | Every packet received | **Relaxation estimate** | Greedy, no Gateway | Adaptive | Calendar | Better ALOHA |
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

The estimate leaves out the transmit-time limit of the Gateway, the Beacons, the shared channel and the delay until a result is known. A price on the shared channel would hardly raise it: 128 Clients make 4.05 samples in a frame in the mean, and their SF7 packets take 0.58 s of 7.5 s. The cost that is left out is the feedback, and a bound with it needs a model of what a Beacon must carry. We do not have one.

The quadrature has no certified error. In three cells with seed 1, 20 and 40 nodes in place of 10 changed the estimate by at most 0.0003. The values need the fading and the seeds of the model. Among the 325 archived arm and seed results none fell below the estimate. The smallest ratio rounded to 1.02.

### Reserved open slots

This proposition covers confirmed Clients using stale SF9 access after their last known span, outside rescue frames. The last span must be longer than two frames, and the launch window must end at or before 480 s after Beacon start.

**Proposition 5 (reserved slots).** For a tagged sender that missed the Beacon, let the number of other such contenders be Poisson with mean $`\varepsilon\nu`$, where $`\nu`$ is the mean number of samples that the Clients take in one frame, $`\varepsilon`$ is an independent miss probability, and samples left from earlier frames are not counted. Assume independent uniform slot choices, including those of $`h`$ Clients that heard the Beacon and choose among all $`s`$ open slots. The Gateway must be listening in the reserved slots. Without capture a Client that missed the Beacon succeeds with probability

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

The room of the two reserved slots is 1,656.128 ms at a 32 B ceiling. The SF10 packet takes 862.208 ms, the usual slot budget 140 ms (launch of the Client 60, receive work 60, retune 20) and the launch of the two Beacons that the devices count from 120 ms. The slack is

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

## 7. Delivery and security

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

[Plan 7](../../tools/v10_study.py) asks for which load, transmit-time limit and link conditions the schedule of wire v10 gives younger data than a calendar without empty time that is tuned for each cell. The cells in which the calendar
or random access is younger are part of the result. All results are `MODEL`. The [earlier study](#the-earlier-study-of-wire-v9) of wire v9 follows below, because plan 7 keeps its inputs, statistics and [model rules](../../tools/experiments/engine/README.md#model-rules-that-the-report-leaves-out).

| Group | Cells | Content |
|---|---:|---|
| Plane | 21 | 16, 64 and 128 Clients at 0.5, 0.7, 1, 2, 5 and 10 % and without a limit |
| Load | 24 | Chance of a 60 s period 0, 0.5 and 1, else 900 s, at 0.5, 1, 2 % and without a limit, 64 and 128 Clients. The plane has 0.2. |
| Packet length | 8 | Reception that falls with the length, 64 and 128 Clients at the same four limits |
| Weak spots of the earlier study | 32 | Random samples, weak links, drifting links, and lost Beacons with blockage, at its eight anchors |
| Other changes | 6 | Spread periods, power on and off, queue of eight, at 64 Clients and 1 % and at 128 and 2 % |
| Disturbances | 28 | 10 % of the DATA lost, 10 % of the Beacons, both, interference 5 % of the time with 6 dB capture, thresholds 1.5 and 3 dB higher, fading of 5 dB |
| Worst interference | 2 | The same interference without capture, 64 and 128 Clients at 1 % |
| All at 300 s | 2 | 64 and 128 Clients at 1 % |

**Designs.** The primary baseline is the *dense calendar*: frames of 7.5 s, room for a sync only in frames that have one, several slots of a Client in a frame, and a guard of 200 µs for each second of its hold time. It knows all links and reporting periods.
The others are the calendar of the earlier study, a calendar that knows all sampling times, pure and slotted ALOHA, and pure ALOHA with ideal carrier sense in which all Clients, or half of the pairs, hear each other. The schedule of wire v9 and wire v10 without one
of its parts run as references. The adaptive schedule has one setting for all cells. Not every arm runs in every cell: the calendar that knows all times needs periodic samples, and the cells with other payload lengths, 300 s periods or disturbances leave out both of these other calendars, slotted ALOHA and the half-deaf ALOHA.

**Dense calendar (Plans 7 and 8).** The table is computed once for the whole run. In Plan 9 the guard is 32 or 200 µs for each second, and with the option of the tuning two slots of a Client are at least as far apart as its airtime limit asks. The Client there reads its queue at the launch and checks the hold time at its slot. $`T_i`$ is the period of Client $`i`$ and $`l_i`$ its slot: DATA airtime at the payload ceiling, 140 ms and the guard of 200 µs for each second of the hold time $`H`$. Its SF is the smallest with a margin of 3 dB at the first SNR over the thresholds without a shift, plus a tuned number of steps, at most SF10, and stays fixed.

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

*Spacing.* A packet with airtime $`a`$ needs $`r=\lceil aW/((L-A)\cdot7.5\,\mathrm{s})\rceil`$ frames, with window $`W`$, limit $`L`$ and reserve $`A`$ of the pacing in [Section 6](#airtime-account), and 1 without a limit. A sync takes 615.424 ms at SF9. Frame 0 begins at 15.160 s of modeled time, also if its sync lacks credit.
*Hold.* Without the sync of this frame the Client uses its last one, if it is of the same boot and Gateway session, predicts this frame within the Beacon tolerance, and ended less than $`H`$ before the nominal end of a sync in this frame and before the slot. That old sync times the slot.
*Repeat.* 40 ms before the launch the Client takes an unsent record, else one to repeat, by the queue order. If the Client has sent before, a repeat, or an older record under newest first, needs $`r`$ frames since the last packet. For these packets, with periodic samples and $`r>1`$, the launch plus $`(r-1)\cdot7.5`$ s must not be later than the next sample.
*Credit.* The Client needs power and airtime in the account, with 2 s of watchdog reserve. A lost sync still costs airtime. A packet that is left out leaves its slot empty. Without a sync the Clients with a valid older one still send. The Gateway accepts a packet that is complete, falls into the receive window of a free receiver, is decoded and meets no modeled interference.

The tuned values are $`R`$, the SF steps, $`w`$, $`v`$, $`H`$ and the distance $`D`$ of the syncs, with a queue also the order. With 128 Clients at 1 % they are 4, 0, 0.5, 0.5, 120 s and 0. [All settings](../../tools/experiments/configs/v10_settings.json)

**Tuning.** Each baseline has its own best setting in each cell, from a grid and a step-by-step search on seeds 1 to 60, always over the full 24 h. A setting of a stricter limit is also tried at the next looser one. Settings at an end of a range are listed and explained before the run (ERR-229). The calendar of the earlier study keeps its frozen setting where one exists and is not part of this step.

**Fixed parameters.** They hold in all cells of both studies unless the table of groups names a change.

| Parameter | Value |
|---|---|
| Run | 24 h, the first 4 h are not counted |
| Traffic | 32 B in each record. Period 60 s with probability 0.2, else 900 s, random phase. In the periodic cells each Client knows its next sampling time. Only the newest record waits, except in the two cells with a queue of eight. |
| Links | Mean SNR 3 dB above the threshold of SF7, SF8, SF9 or SF10 with probability 0.55, 0.25, 0.15 and 0.05, the same in both directions |
| Reception | Logistic curve around the thresholds of −7.5, −10, −12.5 and −15 dB, width 0.75 dB. Not fitted to measured links. The packet length does not change it, except in the length cells: there the probability is raised to a power, for DATA its bytes on air over 81, for a Beacon its airtime over that of 32 B DATA at SF9. |
| Fading | Normal, 1 dB, new every 15 s: two frames for the arms with 7.5 s, one for those with 15 s |
| Limit | The same share for the Gateway and each Client in every hour, with the account of [Section 6](#airtime-account) for all designs |
| ALOHA | One SF for all Clients, 7 to 10. A uniform delay with a bound of 0 to 60 s, 1 to 16 sends and a nominal gap of 1 to 240 s, all tuned (plan 7). A packet can survive an overlap only if it is at least 6 dB stronger than each other packet. Then it still has to be decoded by a free Gateway without modeled interference. |
| Pairing | Samples, power, links and fading of a seed are the same for all designs. The draw for one reception is fixed by Client, purpose and frame number, so at the same time an arm with 7.5 s and one with 15 s can have different draws. |

**Test.** Seeds 9900 to 9939 are used once. The run is a replication: the cells are those on which the rule was developed and the hypotheses were chosen, and only the seeds are new. So it shows that the effects repeat on this grid, not that they hold under other conditions. We call it the confirming run. The primary outcome is the normalized age. The secondary ones are those of the earlier study (typical Client, 95th percentile, delivered share, transmit times) and the share of time in which the data of a Client are older than two and three periods. The rule was frozen before the run. The archived run is from commit `2f65e7a`. Its engine moved the cursor of the turns in a list also when the limit deferred the Beacon, which the firmware does not do ([ERR-246](../en/ERROR_LOG.md#err-246--the-engine-moved-the-turns-after-a-beacon-that-was-not-sent)). After the repair (`f93d98f`) the age changed in 19 of the 123 cells on seeds 1 and 2. On seeds 1 to 20 the ratios of new to old age in these 19 cells are 0.996 to 1.002, and each interval includes 1. The run was not repeated. The SHA-256 of the settings begins with `f11e0e79c2489d39`, that of the hypotheses with `7a5e91b3947a5cb6`.

**Hypotheses.** They were written after the exploration on seeds 1 to 20 and before the confirming run. A test is a group of cells: the mean of their log ratios, paired by seed, in a one-sided t test. Each family has its own Holm correction at 0.05.

| Family | Expected | Groups of cells, number of cells |
|---|---|---|
| `dense`, primary | Younger than the dense calendar | 64 Clients in the plane (7), 128 from 0.7 % (6), all at 900 s (8), half at 60 s from 1 % (6), 64 Clients all at 60 s from 1 % (3), packet length from 1 % (6), lost DATA, lost Beacons and interference with capture (12) |
| `dense-wins` | Older than the dense calendar | 16 Clients in the plane (7), 128 at 0.5 % (2), 128 all at 60 s (4), other cells with 60 s Clients at 0.5 % (3), random samples (8), weak links or lost Beacons with blockage at `16-07`, `16-2`, `64-05` and `128-07` (8), drift or thresholds 3 dB higher (12), interference without capture (2) |
| `v9` | Younger than with the rule of wire v9 | Plane (21), half or all at 60 s (16), random samples (8), lost DATA, lost Beacons and interference with capture (12), drift or thresholds 3 dB higher (12), interference without capture (2) |
| `parts` | Younger than without the part | SF rule (20), dead spans (2), list (16), random samples (8), rescue slot (12), each in the cells that it was made for |
| `aloha` | Younger than pure ALOHA | 64 and 128 Clients in the plane (14), half or all at 60 s (16), random samples (8) |
| `aloha-wins` | Older than pure ALOHA | `16-07-weak` (1), `16-2-drift` (1) |
| `references-win` | Older than ideal carrier sense and than the calendar that knows all sampling times | Plane (21), once for each |

The groups were cut after the exploration, so `dense` and `dense-wins` are reported together. Next to them stands a count over all 123 cells: in how many the 95 % interval of the ratio to the dense calendar, to wire v9 and to ALOHA lies below 1, above 1 or holds 1. The cells without a test are named. This count is a description, not a test. For the dense calendar a second count uses simultaneous intervals, with Bonferroni's correction for 123 cells, added after the run. Among the cells without a test are thresholds 1.5 dB higher, fading, and lost DATA together with lost Beacons, where the exploration has the calendar younger with 64 Clients at 1 %.

**What the rule has seen.** Its constants were chosen on seeds 1 to 10 and judged on seeds 11 to 20, some of them two or three times ([log](../../logs/test/iteration-093-development.md)). The baselines were tuned on seeds 1 to 60. Most disturbance and load cells of plan 7 were used in that work. The held-out seeds are new, the cells are not.

**Statistics of Plans 8 and 9.** Both plans pair the arms by seed. For cell $`c`$ and seed $`s`$ the unit value is $`d_{cs}=\ln(a^{\mathrm{adaptive}}_{cs}/a^{\mathrm{other}}_{cs})`$, where $`a`$ is the mean age over all Clients in report periods. The reported ratio is the exponential of the mean of $`d_{cs}`$. It is a geometric mean in which each cell has the same weight, and not the ratio of two mean ages.

| | Plan 8 | Plan 9 |
|---|---|---|
| Interval over seeds | None for the pooled ratio | The mean of $`d_{cs}`$ over the cells is one value for each seed. Student t, 24 seeds. Cells of one seed share random numbers, so they are not independent, and this block keeps their dependence. |
| Interval over networks | The mean over seeds is one value for each profile. Student t with the variance pooled within the strata, and a crossed bootstrap over profiles and seeds. The wider one decides. | The same Student t over 20 cells in two strata |
| Single cells | Student t over 24 seeds, Bonferroni for 40 cells | Student t over 24 seeds, Bonferroni for all 867 secondary comparisons |

The interval over seeds says how exactly the ratio of these networks is known. The interval over networks treats the designed cells as a sample from their generator. Neither says how often such networks occur. In Plan 9 the transmit-time limit is the same for the Gateway and each Client, and each limit occurs with one share of weak Clients only, so the study cannot separate the effects of these two inputs between cells. The two groups below 1 % and from 1 % on have the same five shares.

### The earlier study of wire v9

The [plan](../../tools/v9_study.py) of that study varies the transmit-time limit and the number of Clients, because these two decide
how much feedback a Gateway can pay for. The stable periodic plane has 16, 64 and 128 Clients at limits of 0.5, 0.7, 1, 2, 5 and 10 % and
without a limit, 21 cells. At eight of these cells seven single changes follow, 56 cells more. All results are `MODEL`.

The [model rules](../../tools/experiments/engine/README.md#model-rules-that-the-report-leaves-out) specify the channel draws, calendar, span search and airtime admission used in these runs.

**Changes.** Seven at each of the eight cells: periods spread from 60 to 2,860 s, random (Poisson) samples, weak links (SF shares 0.15, 0.15, 0.25, 0.45),
  power for 4 h and no power for 4 h in groups for half of the Clients, links that drift by 1 dB per square root of an hour, an extra 0.10 Beacon-loss probability with 25 dB blockages lasting 15 min on average, and a queue of eight records.

| Design | Slots | SF | Acknowledgment |
|---|---|---|---|
| Adaptive | The rule of wire v9: entries and repeats of [Section 5](#5-adaptive-schedule) without list, steady slots, rescue slot and dead spans, one setting for all cells | Counts each miss, 0.1 or 0.45 dB ([ADR-113](../en/DECISIONS.md), ADR-117) | One Beacon for the span |
| Calendar | A frame of 15 s with at most one slot for each Client, fixed in proportion to a power of its report rate, from the first sync on, also without a Beacon | Known from the true link at the start, plus 0 to 3 steps | None, up to two blind repeats |
| Calendar, equal slots | The same, without knowledge of the periods | The same | The same |
| ALOHA | None, random delay up to a bound | One for all Clients, SF7 to SF10 | None, up to three blind repeats |
| Slotted ALOHA | As ALOHA, on slots that a Beacon of the Gateway starts | As ALOHA | None, up to three blind repeats |
| Wire v8 | One Beacon for one frame, the earlier format | Rule of that version | Next Beacon |

**Table 3.** Designs of the study. Seven more arms are the adaptive schedule with one part removed or replaced.

The baselines stand for published kinds of access and are not copies of one system: the calendar for fixed slots as in [9], [13] and [21],
the two forms of ALOHA for the access of LoRaWAN and for [35], and the arm that orders by due time for requests as in [43]. No published
implementation was run.

**What each design knows.** The calendar does not know the sampling times. The adaptive schedule does, once a Client has announced them.
The calendar knows the link and the report period of each Client before the start, which the adaptive schedule has to learn, and never
pays for joining, a changed SF or a lost Client. No design has a clock error in the model. Only the adaptive slots carry a guard for clock error. The ALOHA arms use 80 B DATA packets for the same 32 B payload, while scheduled DATA is 81 B.
The calendars and both forms of ALOHA have
their own best setting for each cell. The search runs every setting for 24 h: 27 or 36 for the calendar, 9 or 12 with equal slots,
120 for each form of ALOHA, and twice as many with a queue. It ranks all with 4 seeds, the best eight with 16 and the best three with 60. A real network would have
to know its cell beforehand. In ALOHA the stronger of two packets can survive. In an open slot of the adaptive schedule both are lost.

**Three runs.** The rule and the baselines were set with seeds up to 100. The hypotheses were written from a map with seeds 1 to 20 and
committed before a run with 40 unused seeds. Two faults that showed in the results figure led to a new run each, again with unused seeds.

| Run | Commit, seeds | What was found afterwards |
|---|---|---|
| [1](../../logs/test/iteration-090-wire-v9-first-hypotheses.csv) | `c68729b`, 9600 to 9639 | ALOHA was older at 0.7 % than at 0.5 %. The search for its settings had dropped the best ones. On the same seeds its age was up to 1.43 [0.98, 2.07] times that with the corrected ones (slotted, 16 Clients, 0.7 %), with a median of 1.00: four of 40 seeds decide it. Next is 1.22 [1.17, 1.28], slotted with 64 Clients at 0.7 % ([rows](../../logs/test/iteration-092-wire-v9-first-run-aloha.csv), [ERR-229](../en/ERROR_LOG.md)). All baselines were tuned again. |
| [2](../../logs/test/iteration-090-wire-v9-second-hypotheses.csv) | `e486901`, 9700 to 9739 | The adaptive schedule was older at 5 % than at 2 % with 128 Clients. The code could take a short table that left samples out, against the rule of [Section 5](#length-of-the-span) ([ERR-232](../en/ERROR_LOG.md)). |
| [3](../../logs/test/iteration-090-wire-v9-hypotheses.csv) | `e33ceca`, 9800 to 9839 | This report. |

All 77 comparisons of the first run and all 85 of the second had passed. The results of the earlier runs were known when a later one was planned. Settings,
cells and hypotheses did not change after the second run.

**Test.** Every design gets the same samples, power and links in a seed. The seed is the unit: a paired one-sided t test on the logarithm of the
age ratio, with a Holm adjustment at 0.05 in each family. For the order of the slots, two one-sided tests against 0.99 and 1.01. Intervals are two-sided 95 % intervals. A hypothesis counts only if every
comparison in it passes.

| | Hypothesis | Passed |
|---|---|---:|
| `H1` | With 64 and 128 Clients and a limit of 1 % or more, or none, and with 128 at 0.7 %, the adaptive schedule has younger data than the calendar. At 0.5 % the calendar has the younger data. | 13 of 13 |
| `H2` | The first part holds with spread periods, with power on and off, and with lost Beacons and blockage, at 64 Clients and 2 % and at 128 Clients and 2 % or no limit. | 9 of 9 |
| `H3` | Against a calendar with equal slots it also holds with 64 Clients at 0.7 %. | 12 of 12 |
| `H4` | With random samples the calendar has the younger data in all eight cells. | 8 of 8 |
| `H5` | In the cells of the plane with 64 and 128 Clients the adaptive schedule is younger than both forms of ALOHA at every limit. | 28 of 28 |
| `H6` | Announced samples, the variable span and the open slots each make the data younger over the plane, the open slots also with random samples, repeats and spans above 16 frames where the limit is tight. The order by the index differs from the order by due time by less than 1 % in the mean over the plane. | 7 of 7 |
| `H7` | With drifting links the calendar has the younger mean age in all eight cells. | 8 of 8 |

**Table 4.** Hypotheses and comparisons that passed. [All comparisons](../../logs/test/iteration-090-wire-v9-hypotheses.csv) ·
[ages of each cell](../../logs/test/iteration-090-wire-v9-map.csv) · [rows](../../logs/test/iteration-090-wire-v9-runs.csv.gz)

The tested cells were chosen after the exploring map. 39 of the 77 comparisons with the calendar have no test, among them all with weak links, a queue, or
16 Clients in the plane. The number passed is not a success rate over the map.

**Firmware and model.** In the saved wire v10 comparison both compile the same code for packet sizes, slot tables, the SF rule and airtime accounting. The complete firmware also ran on virtual boards with their own clocks (`HOST_SM`), over a modeled channel. With 128 Clients at 60 s, a limit of 1 % and no loss, both programs got the same sampling times and the same random draws. After each named difference was matched, they sent the same packets: seeds 1 to 4 for 1 h, and seeds 1 and 2 for 3 h with about 19,430 events each. The differences were two faults of the firmware (ERR-248, ERR-249), one of the engine (ERR-250), two times at which a sample is fixed, and two properties of the test channel. The three faults are repaired. Other cases, with loss, clock error or restarts, were not compared in this way.
With independent draws and before these repairs, the firmware age was 1.42 % [-0.34, 3.22] above the model in the first hour and 0.52 % [-0.15, 1.19] in the next two.
[Event agreement](../../logs/test/iteration-094-event-agreement.md) · [Ages in six rows](../en/BUILD_MEMORY.md#iteration-094-agreement-of-firmware-and-model) · [Program](../../tools/compare_bench_model.py) · [Archived ages, wire v9](../../logs/test/iteration-090-bench-model.csv)

## 9. Results

### Wire v11 in unseen networks (Plan 9)

**The verdict is "worse".** In 20 networks with joint disturbances that the rule had not seen, the geometric mean of the paired age ratios, wire v11 with the default queue to the tuned calendar, is 1.8126 [1.7420, 1.8859] over the seeds, and [1.4119, 2.3269] over the scenarios. Both intervals give the same word, and both lower ends are above 1, so the data are older.

Plan 9 is the confirming study of wire v11 (`MODEL`). It compares the frozen rule with a dense calendar tuned for each cell and with wire v10, in 20 new cells with joint disturbances: ten below a Gateway limit of 1 % and ten from 1 % on. Each cell has 24 paired evaluation seeds, and the tuning used 20 others. Scenarios, seeds and the verdict rule were fixed before the run. All arms have a clock error of 16 ppm, and both wires have the same planner and queue rule. [Plan](../../tools/experiments/configs/STUDY_PLANS.md#iteration-095-plan-9)

| Queue | Against | Cells | Geometric mean of the age ratios, 95 % interval | v11 younger / older / open |
|---|---|---|---:|---:|
| Eight records | Tuned calendar | All 20, headline | 1.813 [1.742, 1.886] | 0 / 18 / 2 |
| Eight records | Tuned calendar | Ten below 1 % | 1.930 [1.732, 2.150] | 0 / 10 / 0 |
| Eight records | Tuned calendar | Ten from 1 % on | 1.703 [1.545, 1.876] | 0 / 8 / 2 |
| Eight records | Wire v10 | All 20 | 0.519 [0.486, 0.554] | 18 / 0 / 2 |
| Newest only | Tuned calendar | All 20 | 1.451 [1.360, 1.549] | 2 / 14 / 4 |
| Newest only | Tuned calendar | Ten below 1 % | 1.585 [1.449, 1.733] | 0 / 8 / 2 |
| Newest only | Tuned calendar | Ten from 1 % on | 1.329 [1.247, 1.416] | 2 / 6 / 2 |
| Newest only | Wire v10 | All 20 | 0.574 [0.541, 0.608] | 18 / 1 / 1 |

The headline has an unadjusted interval, all others are simultaneous over 867 comparisons. The arithmetic mean ages over the 20 cells are 24.9 periods with v11, 16.5 with the calendar and 49.7 with v10. The ratio of the first two is 1.51, because this ratio weights each cell by the age of the calendar: the five cells with the oldest calendar data hold 65 % of the sum, and their ratio is 1.47. Figure 5 shows the cells with eight records, of which N11 and N12 are open against the calendar. With only the newest sample v11 is younger in N11 and N16, and N01, N06, N12 and N13 are open.

![Age ratio of wire v11 to the tuned calendar and to wire v10 in each of the 20 networks of Plan 9](figures/adaptive-results-v11.svg)

**Figure 5.** Age with wire v11 divided by the age with the tuned calendar and with wire v10, for each network of Plan 9, on a logarithmic scale.

**From 1 % on the calendar is ahead as well.** The development runs had shown no difference there, 1.048 [0.984, 1.121] with eight records and 0.937 [0.868, 1.009] with the newest only. That did not hold in unseen networks, and this study replaces it. The networks are new, the calendar is stronger (long holds with a launch window that fits them, and a choice to plan with the airtime limit), and the planner has the drain rule. The study does not separate these.

**Service.** The values here are means of the run values, with equal weight for each cell and seed. With eight records v11 delivers 45.3 % of the samples against 58.7 %, a difference of −13.5 [−14.6, −12.4] points. The mean age of the delivered records on arrival is 481 s against 64 s. Pooled over all samples and all delivered records, the values are 40.9 % against 52.5 % and 411 s against 57 s. The data are over two periods old for 47.8 % of the time against 23.9 %. The calendar is not only ahead with the worst Clients: the ratio for the half with the youngest data is 1.924 [1.816, 2.038], and for the oldest 10 % it is 1.670 [1.459, 1.911]. The groups are ranked in each arm, so they can hold different Clients. With only the newest sample the delivered record is younger on arrival with v11, 38 s against 47 s.

**Controlled share of weak Clients.** This share is the only input of the network that varies here, and the calendar is tuned again at each point. The ratio with eight records rises with it:

| Weak Clients | 0 % | 25 % | 50 % | 75 % | 100 % |
|---|---:|---:|---:|---:|---:|
| N01, limit 0.85 % | 1.111 | 1.264 | 1.683 | 1.869 | 2.063 |
| N11, limit 1 % | 0.958 | 1.006 | 1.070 | 1.117 | 1.152 |

These are point estimates of the complete policies. Paired by seed, the ratio with only weak Clients is 1.857 [1.621, 2.128] times that without them in N01 and 1.203 [1.079, 1.341] times in N11 (Student t over 24 seeds, not adjusted, computed after the study). Two base networks do not give a rule for others.

The largest ratios are in N15 (7.64, limit 3 %) and N05 (5.03, limit 0.95 %), where all Clients are weak. v11 delivers 19 % there against 76 %, and 12 % against 69 %.

**Exploratory, a possible cause.** Weak Clients start in the SF10 link band, but the Beacon goes at SF9 and a table slot holds for one span only. The calendar goes on for up to 2 h after one sync and may repeat a sample in up to 2 to 15 of its next slots, as tuned. This is consistent with the curves and with the idealized runs of [iteration 095](../../logs/test/iteration-095-root-cause.md) on wire v10 in the cells of Plan 8. Plan 9 has not isolated it. Later development runs on four of these used cells (`MODEL`, seeds 902001 to 902012) show that the Beacon at SF9 is one cause and not the only one: with a Beacon at SF10 the age in N15 is 0.540 [0.500, 0.584] times that of stock v11, still 4.026 [3.665, 4.422] times that of the calendar. Rescue-slot collisions also contribute. If one contender of a rescue slot always gets through, the ratio is 0.686 [0.660, 0.712] in N05 and 0.914 [0.889, 0.939] in N15. Open-slot collisions were counted as a possible contributor. Their share is unknown. [Runs](../../logs/test/iteration-095-weak-client-cause.md)

There is no stable network in Plan 9. Wire v11 ran later in the networks of [Plan 7](#wire-v11-in-the-networks-of-plan-7). On air: NOT MEASURED. [All cells, metrics and absolute means](../../logs/test/iteration-095-plan-9.md)

### Wire v11 development results

**Intervals of these runs.** The intervals over the 40 joint development cells here and in the next section are percentile bootstraps over the 20 profiles, 11 below 1 % and nine from 1 % on. With so few profiles the result depends on the interval method. With a Student t interval over the mean log ratios of the profiles three intervals on this page no longer exclude 1: the best half against original v10 from 1 % on, 1.126 [0.959, 1.323], the best of eight planners, 1.154 [0.992, 1.342], and the sweep at 2 %, 0.941 [0.881, 1.006]. No verdict of Plan 8 or 9 rests on a bootstrap alone.

The iteration 095 comparison uses four paired development seeds per cell (`MODEL`), before the queue rule of ADR-126 and the drain rule of ADR-128. The delivered share is the number of distinct records received divided by all generated samples, including refused ones. The eight-record model had `keep_sample=0` and `count_refused=1`. All 40 cells had zero power cycling, so they provide no persistence evidence across resets. [Claim V11-joint-age](CLAIMS.md) For networks that it had not seen, [Plan 9](#wire-v11-in-unseen-networks-plan-9) replaces them. On air: NOT MEASURED. [Final comparison record](../../logs/test/iteration-095-wire-v11-comparison.md)

| Cells | Queue | Baseline | v11 younger / within 1 % / older | Mean age ratio, 95 % interval |
|---|---|---|---:|---:|
| 40 joint cells | Newest only | v10 | 38 / 0 / 2 | 0.665 [0.609, 0.730] |
| 40 joint cells | Eight records | v10 | 30 / 2 / 8 | 0.936 [0.907, 0.966] |
| 40 joint cells | Newest only | Tuned calendar | 16 / 1 / 23 | 1.132 [1.028, 1.249] |
| 123 Plan 7 cells | Newest only | v10 | 13 / 100 / 10 | 0.985 [0.972, 0.996] |
| 21 stable Plan 7 cells | Newest only | v10 | 0 / 21 / 0 | 1.000 [1.000, 1.001] |

The mean age falls by about 33 % against v10 with only the newest sample. The ratios for the worst 10 %, 25 % and 50 % by age in each arm are 0.586, 0.608 and 0.638. With eight records, the best half has a ratio of 1.003 [0.983, 1.019], and the ratio of delivered shares is 0.985 [0.972, 1.000]. Eight cells exceed 1.01 in mean age with the queue, the largest P17-L1 (1.148). With eight records, age at delivery is 1.004 [0.965, 1.041] times v10. With only the newest sample the age at delivery is 1.052 [1.007, 1.099] and the delivery share is 0.998 [0.980, 1.018].

Against the tuned calendar with only the newest sample, the age ratio is 1.322 [1.199, 1.461] below a 1 % Gateway airtime limit and 0.937 [0.868, 1.009] at 1 % or above. The second interval includes 1. This split is exploratory, and in the unseen networks of Plan 9 the ratio at 1 % or above is 1.329 [1.247, 1.416].

In host state-machine tests after the restart repair, old rescue packets overlap Beacons in 0.3 % [0.0, 1.0] of restarts with 16 blind Clients that try every third frame at chance 1/2 (13.9 % [8.0, 20.5] before). With one or two blind Clients the intervals overlap and the Gateway hears no old packet in 41 to 87 % of restarts. On-air performance is NOT MEASURED. The host study uses 24 seeds and 192 restarts per case. [Restart decision](../en/DECISIONS.md#adr-124---place-the-new-session-on-the-old-rescue-grid)

### Iteration 096 model results

**Eight-record queue.** In 40 joint cells on 24 paired judgement seeds (896001 to 896024), the mean powered age of baseline wire v11 is 3.090 [2.699, 3.537] times the tuned calendar's (`v11:0` / `calendar:0`). It is 3.533 [3.098, 4.047] below a 1 % Gateway limit and 2.624 [2.113, 3.245] at 1 % or above. The overall delivered-share ratio is 0.949 [0.837, 1.066]. Intervals resample the 20 profiles, or the profiles in each subset. These are `MODEL` results. The calendar may release a record after sending it when a new sample needs space. The schedule keeps the record until its ACK, so a full queue can refuse new samples while waiting. Both arms count refused samples. This comparison gives age and distinct delivery under two different retention policies.

**Final rule and refusal.** With the turns in both scheduled arms, v11/v10 mean powered age is 0.640 [0.590, 0.701] and delivered share is 1.010 [0.996, 1.026]. Against original v10, age is 0.397 [0.359, 0.444] and delivered share is 1.053 [1.031, 1.078]. Age against original v11 is 0.415 [0.373, 0.465]. Giving the held sample priority in every slot produced lower age against original v11 (0.333 [0.298, 0.376]), but in a one-hour `HOST_SM` run it delivered no stored record, against 917 with the final rule and 1,095 without held samples.

**Cost.** In the judged run, the final v11/v10 best-half age ratio is 0.966 [0.917, 1.011] with the rule in both arms. Against original v10 it is 1.053 [0.959, 1.162] overall, 1.126 [1.010, 1.301] at Gateway limits of 1 % and above, and 1.757 [1.717, 1.798] in P11-L0. Against the tuned calendar with the same queue depth and hold option, mean age is 1.397 [1.210, 1.632]. Below 1 % it is 1.768 [1.498, 2.111]. At 1 % and above it is 1.048 [0.984, 1.121], but 1.703 [1.545, 1.876] in the unseen networks of Plan 9. The refused candidate was closer to the calendar with a ratio of 1.120 [1.023, 1.227].

The final rule misses two of its ten limits, on development seeds. Against original v11, the four-Client runs at 1 % with 20 % Beacon loss give a geometric mean of 1.237 and a maximum of 1.448. The 21 stable eight-record cells give a mean of 1.064 and a maximum of 1.252 in 128-05. Most of the increase in the stable cells is below a 1 % Gateway limit. Original v11 kept age down by leaving older records in the full store. The one-place `LATEST_VALUE` queue has no stored records, so the rule does not change it.

On air: NOT MEASURED. [Both candidates and all ten limits](../../logs/test/iteration-096-default-queue.md)

**Iteration 097, a filled queue.** The planner of these runs could leave a queue full for hours at a period below two rests of the Client (ERR-291). With the repair of ADR-128 the queue fell to one record or none in each 10 min of an hour after an outage in 80 of 80 runs of the complete firmware, against 25 of 80 before (`HOST_SM`, one Client, 30 s at SF7 and 60 s at SF9). In the 40 joint cells the age ratio to the rule before is 0.994 [0.985, 1.001] (`MODEL`, 24 new paired seeds), so no change of the mean age is shown. The mean hides a loss: in some mixed networks near full load the Clients with the longer report period get older data, 1.156 [1.088, 1.227] times with 96 Clients at 60 and 300 s (ERR-293, open). The numbers above are those of the planner without the repair. [Record](../../logs/test/iteration-097-drain.md)

**Below 1 % with only the newest sample.** In 22 joint development cells of iteration 096 (four seeds, 11 profiles), v11/calendar mean age is 1.290 [1.167, 1.422]. The signed SF9 Beacon is sparse, one in 397, 195 and 139 s at Gateway limits of 0.35 %, 0.6 % and 0.85 %. A missed Beacon removes the table slots it grants. The following idealizations were applied one at a time. Their effects overlap. [Rows](../../logs/test/iteration-096-below-one-percent.md)

| Idealization | Mean age against the tuned calendar |
|---|---:|
| No Gateway airtime limit, Client limits retained | 0.799 [0.690, 0.920] |
| All Beacons heard | 0.882 [0.732, 1.051] |
| No 64 B signature in the Beacon | 0.932 [0.779, 1.075] |
| Table bits use no airtime | 0.947 [0.841, 1.062] |
| Slots known for 2 h without a Beacon | 1.038 [0.892, 1.209] |
| ACK bits use no airtime | 1.160 [1.078, 1.253] |

The point estimate of every tested wire v11 planner variant stays above 1. Choosing the youngest of eight variants in each cell on its own development seeds, which favours the choice, still gives 1.154 [1.007, 1.298], and [0.992, 1.342] with the t interval. This result covers the tested planners. A grant that survives a missed Beacon would require another wire design. In a separate sweep with all 40 cells at each transmit-time limit for both roles, three development seeds and lighter calendar tuning than Plan 8 (best of nine settings on two other seeds), the age ratio is 1.040 [0.963, 1.124] at 1 %, 0.997 [0.934, 1.063] at about 1.3 %, and 0.941 [0.885, 0.998] at 2 %, where a Student t interval holds 1. The point estimates cross near 1.3 % in this sweep. The intervals do not establish a single crossover for all cells or a win at every higher limit. Plan 9 did not confirm a crossover: of its six cells at limits of 1.4 to 3 %, with only the newest sample, the calendar is younger in five and N13 is open.

In the iteration 096 host restart tests (`HOST_SM`, 24 seeds), listening through the first span reduces overlap from 15.6 to 10.4 % with one blind Client and from 12.5 to 5.7 % with two when the rescue slot comes every frame. With one blind Client and a slot every third frame it goes from 19.8 to 18.8 %, a difference of −1.0 [−2.6, 0.0] points. See ADR-124 for the restart delay and the shorter hold that was refused. On air: NOT MEASURED.

<a name="wire-v11-in-the-networks-of-plan-7"></a>

### Wire v11 in the networks of Plan 7, and tuned ALOHA under joint disturbances

These runs of iteration 101 came after Plan 9 and use networks and seeds that were known before (`MODEL`), so they are no unseen test. The intervals are Student t over the seeds and not adjusted. [Record with all cells](../../logs/test/iteration-101-basic-networks.md)

**Networks of Plan 7.** The 123 cells, seeds 9900 to 9939 and queue rules are those of Plan 7. Over the plane both point estimates round to 0.976.

| Cells | Number | v11 / dense calendar | v10 / dense calendar |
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

With simultaneous intervals v11 is younger than the calendar in 76 cells, older in 35, and 12 are open. In 91 of the 123 cells the calendar has less time with data older than two periods. The gain with drifting links holds for a queue of the newest record and a drift without another disturbance.

**Joint networks of Plan 9**, eight records, development seeds 902001 to 902012, not the seeds of Plan 9. The calendar of Plan 9 is tuned with a guard of 32 or 200 µs for each second of hold. Pure ALOHA has no control packet and is tuned for each network.

| Reference | v11 / reference | Share delivered |
|---|---|---:|
| Tuned calendar | 1.851 [1.744, 1.965] | 59.2 % |
| Calendar with a guard of 200 µs, the best such setting of the search | 1.634 [1.544, 1.730] | 54.5 % |
| Tuned calendar in which each Client has, independently with probability 0.5, the wrong one of the two periods | 1.753 [1.653, 1.859] | 52.7 % |
| Tuned pure ALOHA | 1.972 [1.901, 2.046] | 34.4 % |

Wire v11 delivers 45.7 %. So tuned ALOHA has the younger data here with fewer records delivered. Its age is 0.939 [0.874, 1.009] times that of the tuned calendar, not distinguishable over the seeds. In the model an ALOHA packet survives a collision with a lead of 6 dB and DATA of the schedule in a shared slot does not. How much of the result this explains was not tested.

**Open faults of the schedule.** With ERR-293, 295, 299, 300 and 307 repaired in the model, the age is 1.013 [0.998, 1.028] times that of stock v11 and 1.826 [1.731, 1.926] times that of the calendar (seeds 904001 to 904012). In these cells the modeled repairs do not take the loss away. [Record](../../logs/test/iteration-101-faults.md) Iteration 102 then repaired ERR-295, 299, 300 and 307 in the firmware and the engine. On the used cells and seeds of plan 9 the age is 0.995 [0.984, 1.007] times that before, and the delivered share falls by 0.10 points in the mean and by 1.14 [0.53, 1.75] in one network. All results of this report are from the engine before these repairs unless the text says so. [Record](../../logs/test/iteration-102-repairs.md)

### Joint disturbances (Plan 8)

The prespecified comparison reverses the stable-case advantage of the schedule.
The dense calendar uses fixed slots, blind repeats, the initial links and reporting
periods, and its own setting in each scenario. Wire v10 uses the frozen rule in
all scenarios. Both use the repaired engine of the [study commit](EXPERIMENTS.md#joint-disturbances-plan-8).

Twenty randomly drawn profiles combine 32 to 128 Clients, fast reporting periods
of 45 to 105 s and slow periods of 360 to 1,260 s, with 16 to 82 % fast in the
realized profiles. The transmit-time limits range from 0.35 to 3.5 %. All profiles
combine receiver threshold shifts of 0.25 to 3.5 dB, link walk of 0.2 to 1.5 dB
per square root hour, interference bursts occupying 1 to 10 % of time, and
extra Beacon loss of 2 to 22 %. Ten profiles use capture at 4 to 9 dB and ten
disable capture. Each runs with packet-length correction off and on.

| Comparison | v10 / dense age | Crossed bootstrap 95 % interval | Profile t 95 % interval |
|---|---:|---:|---:|
| Headline, length correction on | 1.637 | [1.431, 1.871] | [1.380, 1.941] |
| All 40 scenarios | 1.664 | [1.494, 1.851] | [1.469, 1.884] |
| Length on / off, ratio of ratios | 1.216 | [1.161, 1.277] | |

The headline covers five profiles with 64 Clients at limits of 1.3 to 3.5 %
and five with 128 at 0.85 to 2.5 %. The wider profile interval decides the
prespecified verdict. Its lower endpoint is above 1. With simultaneous 95 %
intervals over 40 scenarios, v10 wins in both length variants of P18, loses in
34 scenarios, and has 4 open results. The above-two-period share is 23.22 %
with v10 and 20.99 % with dense. The paired difference is 2.23 percentage
points (bootstrap interval [−1.21, 5.56]).

[Plan and reproduction](EXPERIMENTS.md#joint-disturbances-plan-8) ·
[Complete scenario table](../../logs/test/iteration-094-joint-scenarios.csv) ·
[Results](../../logs/test/iteration-094-joint-results.json)

### Plan 7 results on the development grid

The confirming run of plan 7 has 45,040 runs: 123 cells, 40 seeds, 24 h each, all `MODEL`. A ratio is the age with wire v10 divided by the age with the other design, so below 1 the schedule has the younger data.
It is a geometric mean over the seeds, with a 95 % interval over them.

**Main result.** In the stable periodic mix with 64 Clients at a limit of at least 1 % or none, and with 128 Clients at the tested limits from 0.7 % on, the data are 3 to 9 % younger in the mean than with the dense calendar, which is tuned for each cell and knows links and periods. 0.7 % is a tested point, and where the sign changes between 0.5 and 0.7 % was not estimated. A calendar tuned again with a smaller guard and the airtime limit in its table leaves wire v11 with data 2 to 8 % younger in these networks. A second simulator with a more detailed calendar confirms the direction, except at 0.7 % with 128 Clients, where it shows no difference ([iteration 102](../../logs/test/iteration-102-calendar-retuned.md)).
The calendar stays younger in this mix with 16 Clients and with 128 at 0.5 %, with all 128 Clients at 60 s, with random samples, with weak links or blockage and lost Beacons for 16 Clients or at limits up to 0.7 %, and with thresholds 3 dB higher in three of four cells, with one open. With drifting links the comparison is open, 1.020 [0.976, 1.067].
The mean is not the whole result. The calendar has less time with data older than two periods in 93 of 123 cells ([service](#cost-and-service)).

| Against | Cells in which v10 is younger | v10 is older | The interval holds 1 |
| --- | ---: | ---: | ---: |
| Dense calendar | 73 | 40 | 10 |
| Dense calendar, simultaneous intervals | 69 | 35 | 19 |
| Adaptive, v9 | 117 | 2 | 4 |
| ALOHA | 115 | 2 | 6 |

**Table 5.** Count over the 123 cells. It is a description, not a test, and the cells are no sample of real networks. [Ages of each cell](../../logs/test/iteration-093-wire-v10-map.csv) · [counts](../../logs/test/iteration-093-wire-v10-counts.csv) · [rows](../../logs/test/iteration-093-wire-v10-runs.csv.gz) ·
[metadata](../../logs/test/iteration-093-wire-v10-metadata.json)

### Hypotheses

All 33 tests of [Section 8](#8-experimental-design) are supported. They also pass with one Holm correction for all 33 (largest p 0.014). The groups were cut after the exploration, so the number says that the exploration was repeated on new seeds. It is not a success rate over the map. A pooled ratio gives a direction for its group and not for each cell. `drift-or-thr3` joins two changes: drift alone is open, 1.020 [0.976, 1.067], and thresholds 3 dB higher give 1.085 [1.045, 1.126] (Table 10). The first 15 rows belong together: 7 groups in which the schedule is younger and 8 in which the calendar is.

| Family | Cells | Number | Against | Expected v10 | Ratio | p, Holm | Supported |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| dense | plane-64 | 7 | Dense calendar | younger | 0.973 [0.972, 0.975] | 2.8e-29 | yes |
| dense | plane-128-from-0.7 | 6 | Dense calendar | younger | 0.914 [0.911, 0.917] | 1.2e-40 | yes |
| dense | all900 | 8 | Dense calendar | younger | 0.966 [0.965, 0.966] | 5.4e-53 | yes |
| dense | half60-from-1 | 6 | Dense calendar | younger | 0.886 [0.883, 0.889] | 1.2e-42 | yes |
| dense | all60-64-from-1 | 3 | Dense calendar | younger | 0.856 [0.853, 0.860] | 3.3e-42 | yes |
| dense | length-from-1 | 6 | Dense calendar | younger | 0.941 [0.939, 0.943] | 9.6e-38 | yes |
| dense | lost-packets | 12 | Dense calendar | younger | 0.953 [0.951, 0.954] | 1.6e-41 | yes |
| dense-wins | plane-16 | 7 | Dense calendar | older | 1.021 [1.017, 1.025] | 1.7e-13 | yes |
| dense-wins | 128-at-0.5 | 2 | Dense calendar | older | 1.071 [1.061, 1.081] | 5.8e-17 | yes |
| dense-wins | all60-128 | 4 | Dense calendar | older | 1.532 [1.521, 1.542] | 6.3e-52 | yes |
| dense-wins | fast-at-0.5 | 3 | Dense calendar | older | 1.155 [1.148, 1.162] | 1.8e-35 | yes |
| dense-wins | poisson | 8 | Dense calendar | older | 1.011 [1.009, 1.013] | 5.4e-15 | yes |
| dense-wins | weak-or-loss-strict | 8 | Dense calendar | older | 1.043 [1.037, 1.049] | 1.1e-17 | yes |
| dense-wins | drift-or-thr3 | 12 | Dense calendar | older | 1.041 [1.005, 1.079] | 1.4e-02 | yes |
| dense-wins | jam5 | 2 | Dense calendar | older | 1.031 [1.026, 1.036] | 5.6e-15 | yes |
| v9 | plane | 21 | Adaptive, v9 | younger | 0.988 [0.987, 0.989] | 7.7e-24 | yes |
| v9 | fast | 16 | Adaptive, v9 | younger | 0.752 [0.749, 0.756] | 1.7e-50 | yes |
| v9 | poisson | 8 | Adaptive, v9 | younger | 0.905 [0.900, 0.910] | 7.4e-33 | yes |
| v9 | lost-packets | 12 | Adaptive, v9 | younger | 0.969 [0.966, 0.972] | 1.1e-21 | yes |
| v9 | drift-or-thr3 | 12 | Adaptive, v9 | younger | 0.718 [0.686, 0.752] | 9.3e-18 | yes |
| v9 | jam5 | 2 | Adaptive, v9 | younger | 0.823 [0.812, 0.834] | 1.5e-28 | yes |
| parts | margin-cells | 20 | no-margin | younger | 0.970 [0.967, 0.973] | 1.6e-22 | yes |
| parts | jam5 | 2 | no-dead_span | younger | 0.968 [0.963, 0.973] | 1.0e-15 | yes |
| parts | fast | 16 | no-list | younger | 0.770 [0.765, 0.774] | 3.8e-47 | yes |
| parts | poisson | 8 | no-irregular | younger | 0.975 [0.973, 0.976] | 7.7e-36 | yes |
| parts | drift-or-thr3 | 12 | no-rescue | younger | 0.740 [0.710, 0.770] | 6.0e-18 | yes |
| aloha | plane-64-and-128 | 14 | ALOHA | younger | 0.710 [0.696, 0.724] | 1.4e-31 | yes |
| aloha | fast | 16 | ALOHA | younger | 0.421 [0.410, 0.432] | 4.5e-41 | yes |
| aloha | poisson | 8 | ALOHA | younger | 0.896 [0.890, 0.901] | 1.4e-31 | yes |
| aloha-wins | 16-07-weak | 1 | ALOHA | older | 1.050 [1.035, 1.066] | 5.1e-08 | yes |
| aloha-wins | 16-2-drift | 1 | ALOHA | older | 1.174 [1.067, 1.291] | 7.7e-04 | yes |
| references-win | plane | 21 | Ideal carrier sense | older | 1.043 [1.038, 1.047] | 1.2e-22 | yes |
| references-win | plane | 21 | Calendar with known sampling times | older | 1.047 [1.043, 1.051] | 1.7e-25 | yes |

**Table 6.** Tests of the plan. The names of the groups are explained in Section 8. [File](../../logs/test/iteration-093-wire-v10-hypotheses.csv)

**Cells without a test against the dense calendar.** There are 29, the cells that no `dense` or `dense-wins` group of Table 6 holds.
The calendar is younger in two of them, `64-1-thr15` (1.012) and `64-1-fade5` (1.021). The interval holds 1 in `64-1-weak`, `64-1-queue8`, `64-1-bdloss` and `64-2-thr15`. In the other 23 the schedule is younger.

### RQ2. Comparison with the calendar and ALOHA

| Clients | 0.5 % | 0.7 % | 1 % | 2 % | 5 % | 10 % | No limit |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 16 | **1.020 [1.016, 1.025]** | **1.024 [1.019, 1.028]** | **1.023 [1.019, 1.027]** | **1.023 [1.018, 1.029]** | **1.021 [1.016, 1.026]** | **1.019 [1.016, 1.023]** | **1.018 [1.015, 1.021]** |
| 64 | 0.990 [0.987, 0.993] | 0.980 [0.978, 0.982] | 0.972 [0.970, 0.974] | 0.971 [0.968, 0.974] | 0.969 [0.967, 0.971] | 0.967 [0.964, 0.969] | 0.966 [0.964, 0.968] |
| 128 | **1.063 [1.053, 1.072]** | 0.929 [0.928, 0.931] | 0.914 [0.912, 0.917] | 0.908 [0.905, 0.912] | 0.909 [0.906, 0.912] | 0.911 [0.909, 0.914] | 0.911 [0.908, 0.914] |

**Table 7.** The plane against the dense calendar. Bold: the calendar is younger and the interval excludes 1.

![Age ratio of wire v10 to the dense calendar, ALOHA and ideal carrier sense against the limit, for 16, 64 and 128 Clients](figures/adaptive-results-v10.svg)

**Figure 6.** Age with wire v10 divided by the age with another design, over the tested limits. Plan 7, archived run ([ERR-246](../en/ERROR_LOG.md#err-246--the-engine-moved-the-turns-after-a-beacon-that-was-not-sent)).

| Against, Clients | 0.5 % | 0.7 % | 1 % | 2 % | 5 % | 10 % | No limit |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Calendar of study 6, 16 | 1.004 | 0.996 | 0.987 | 0.990 | 0.987 | 0.984 | 0.983 |
| Calendar of study 6, 64 | 0.989 | 0.980 | 0.968 | 0.965 | 0.962 | 0.960 | 0.959 |
| Calendar of study 6, 128 | 1.067 | 0.927 | 0.907 | 0.901 | 0.899 | 0.901 | 0.901 |
| Adaptive, v9, 16 | 0.986 | 0.986 | 0.990 | 0.995 | 0.998 | 0.998 | 0.998 |
| Adaptive, v9, 64 | 0.976 | 0.981 | 0.988 | 0.994 | 0.997 | 0.997 | 0.997 |
| Adaptive, v9, 128 | 0.933 | 0.974 | 0.982 | 0.992 | 0.995 | 0.995 | 0.995 |
| ALOHA, 16 | 0.937 | 0.963 | 0.985 | 0.965 | 0.990 | 0.981 | 0.980 |
| ALOHA, 64 | 0.789 | 0.816 | 0.818 | 0.801 | 0.798 | 0.796 | 0.795 |
| ALOHA, 128 | 0.721 | 0.639 | 0.620 | 0.608 | 0.606 | 0.607 | 0.607 |
| Slotted ALOHA, 16 | 0.928 | 0.952 | 0.973 | 0.960 | 0.986 | 0.980 | 0.979 |
| Slotted ALOHA, 64 | 0.777 | 0.814 | 0.815 | 0.835 | 0.836 | 0.834 | 0.834 |
| Slotted ALOHA, 128 | 0.709 | 0.664 | 0.653 | 0.639 | 0.637 | 0.639 | 0.639 |
| Dense calendar, 16 | 1.020 | 1.024 | 1.023 | 1.023 | 1.021 | 1.019 | 1.018 |
| Dense calendar, 64 | 0.990 | 0.980 | 0.972 | 0.971 | 0.969 | 0.967 | 0.966 |
| Dense calendar, 128 | 1.063 | 0.929 | 0.914 | 0.908 | 0.909 | 0.911 | 0.911 |
| Ideal carrier sense, 16 | 1.002 | 1.025 | 1.051 | 1.044 | 1.040 | 1.037 | 1.035 |
| Ideal carrier sense, 64 | 1.014 | 1.037 | 1.051 | 1.044 | 1.039 | 1.036 | 1.036 |
| Ideal carrier sense, 128 | 1.142 | 1.042 | 1.055 | 1.046 | 1.042 | 1.044 | 1.041 |
| Carrier sense, half of the pairs, 16 | 0.880 | 0.984 | 1.008 | 0.984 | 1.003 | 0.995 | 0.994 |
| Carrier sense, half of the pairs, 64 | 0.882 | 0.911 | 0.919 | 0.901 | 0.896 | 0.894 | 0.894 |
| Carrier sense, half of the pairs, 128 | 0.862 | 0.789 | 0.780 | 0.764 | 0.762 | 0.764 | 0.763 |
| Calendar with known sampling times, 16 | 1.059 | 1.016 | 1.001 | 1.003 | 1.005 | 1.009 | 1.008 |
| Calendar with known sampling times, 64 | 1.088 | 1.050 | 1.027 | 1.041 | 1.040 | 1.037 | 1.036 |
| Calendar with known sampling times, 128 | 1.257 | 1.082 | 1.055 | 1.052 | 1.049 | 1.051 | 1.051 |

**Table 8.** The plane against the reference designs. "ALOHA" is pure ALOHA, "Adaptive, v9" the rule of wire v9.

- **ALOHA without carrier sense** has older data in every cell of the plane. The gain grows with the number of Clients, because collisions do.
- **Ideal carrier sense**, where every Client hears every other one, is younger than the schedule in the mean over the plane, 1.043 [1.038, 1.047]. If half of the pairs do not hear each other, the schedule is younger, 0.883 [0.872, 0.894]. That share was not measured on a site.
- **Known sampling times.** A calendar that knows every sampling time before the start is younger, 1.047 [1.043, 1.051], and with 64 or 128 Clients in every cell. The schedule learns these times from the Clients.
- **The calendar of the earlier study** has 15 s frames and one slot for each Client in a frame. Against it the ratio is 0.962 [0.959, 0.965], against the dense one 0.976 [0.974, 0.977].

### Where the result ends

![Age ratio of wire v10 to the dense calendar by the load, for 64 and 128 Clients](figures/adaptive-results-load.svg)

**Figure 7.** Age with wire v10 divided by the age with the dense calendar. Plan 7, archived run ([ERR-246](../en/ERROR_LOG.md#err-246--the-engine-moved-the-turns-after-a-beacon-that-was-not-sent)).

| Change, Clients | 0.5 % | 1 % | 2 % | No limit |
| --- | ---: | ---: | ---: | ---: |
| All Clients at 900 s, 64 | 0.982 [0.981, 0.983] | 0.981 [0.981, 0.982] | 0.981 [0.980, 0.981] | 0.980 [0.979, 0.980] |
| All Clients at 900 s, 128 | 0.951 [0.951, 0.952] | 0.952 [0.951, 0.953] | 0.951 [0.950, 0.952] | 0.951 [0.950, 0.951] |
| Half of the Clients at 60 s, 64 | 1.054 [1.038, 1.070] | 0.943 [0.939, 0.947] | 0.932 [0.927, 0.936] | 0.917 [0.912, 0.921] |
| Half of the Clients at 60 s, 128 | 1.172 [1.163, 1.181] | 0.864 [0.860, 0.868] | 0.832 [0.828, 0.835] | 0.836 [0.832, 0.839] |
| All Clients at 60 s, 64 | 1.247 [1.235, 1.259] | 0.897 [0.892, 0.902] | 0.851 [0.846, 0.856] | 0.823 [0.820, 0.826] |
| All Clients at 60 s, 128 | 1.633 [1.618, 1.648] | 1.396 [1.370, 1.423] | 1.528 [1.507, 1.550] | 1.580 [1.569, 1.592] |
| Payload lengths, 64 | 0.990 [0.987, 0.993] | 0.974 [0.972, 0.975] | 0.972 [0.969, 0.975] | 0.965 [0.962, 0.967] |
| Payload lengths, 128 | 1.079 [1.068, 1.091] | 0.916 [0.913, 0.918] | 0.911 [0.907, 0.914] | 0.912 [0.910, 0.915] |

**Table 9.** Load and packet length against the dense calendar. In the plane each Client has 60 s with probability 0.2 and else 900 s.

| Cells | Number | Dense calendar | Lowest | Highest | Wire v9 | ALOHA | Ideal carrier sense |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Plane, 16 Clients | 7 | 1.021 [1.017, 1.025] | 1.018 (16, no limit) | 1.024 (16, 0.7 %) | 0.993 [0.991, 0.994] | 0.971 [0.960, 0.983] | 1.033 |
| Plane, 64 Clients | 7 | 0.973 [0.972, 0.975] | 0.966 (64, no limit) | 0.990 (64, 0.5 %) | 0.990 [0.989, 0.991] | 0.802 [0.785, 0.819] | 1.037 |
| Plane, 128 Clients | 7 | 0.934 [0.932, 0.935] | 0.908 (128, 2 %) | 1.063 (128, 0.5 %) | 0.981 [0.979, 0.982] | 0.629 [0.616, 0.642] | 1.059 |
| All Clients at 900 s | 8 | 0.966 [0.965, 0.966] | 0.951 (128, no limit) | 0.982 (64, 0.5 %) | 0.996 [0.996, 0.996] | 0.935 [0.933, 0.937] | 1.015 |
| All Clients at 300 s | 2 | 0.913 [0.911, 0.914] | 0.876 (128, 1 %) | 0.951 (64, 1 %) | 0.990 [0.989, 0.990] | 0.658 [0.653, 0.663] | 1.046 |
| Half of the Clients at 60 s | 8 | 0.938 [0.935, 0.940] | 0.832 (128, 2 %) | 1.172 (128, 0.5 %) | 0.821 [0.812, 0.830] | 0.473 [0.461, 0.486] | 1.117 |
| All Clients at 60 s | 8 | 1.200 [1.196, 1.205] | 0.823 (64, no limit) | 1.633 (128, 0.5 %) | 0.689 [0.686, 0.692] | 0.374 [0.362, 0.386] | 1.498 |
| Payload lengths | 8 | 0.963 [0.962, 0.965] | 0.911 (128, 2 %) | 1.079 (128, 0.5 %) | 0.973 [0.971, 0.976] | 0.719 [0.706, 0.732] | 1.059 |
| Spread periods | 2 | 0.921 [0.919, 0.923] | 0.884 (128, 2 %) | 0.960 (64, 1 %) | 0.991 [0.990, 0.992] | 0.599 [0.586, 0.611] | 1.043 |
| Power on and off | 2 | 0.941 [0.939, 0.943] | 0.910 (128, 2 %) | 0.973 (64, 1 %) | 0.990 [0.989, 0.991] | 0.781 [0.769, 0.793] | 1.048 |
| Queue of 8 | 2 | 0.959 [0.954, 0.965] | 0.921 (128, 2 %) | 0.999 (64, 1 %) | 0.991 [0.990, 0.992] | 0.725 [0.711, 0.739] | 1.078 |
| Random samples | 8 | 1.011 [1.009, 1.013] | 1.002 (64, 2 %) | 1.032 (128, 0.7 %) | 0.905 [0.900, 0.910] | 0.896 [0.890, 0.901] | 1.037 |
| Weak links | 8 | 1.005 [0.998, 1.013] | 0.912 (128, no limit) | 1.066 (64, 0.5 %) | 0.983 [0.981, 0.985] | 0.768 [0.759, 0.777] | 1.153 |
| Drifting links | 8 | 1.020 [0.976, 1.067] | 0.914 (128, 2 %) | 1.118 (16, 2 %) | 0.773 [0.740, 0.808] | 0.895 [0.822, 0.974] | 1.452 |
| Lost Beacons, blockage | 8 | 1.001 [0.999, 1.004] | 0.953 (128, no limit) | 1.053 (64, 0.5 %) | 0.966 [0.963, 0.968] | 0.830 [0.823, 0.837] | 1.054 |
| Lost DATA | 4 | 0.948 [0.947, 0.950] | 0.901 (128, no limit) | 0.988 (64, 1 %) | 0.955 [0.950, 0.959] | 0.671 [0.658, 0.685] | 1.039 |
| Lost Beacons | 4 | 0.954 [0.953, 0.956] | 0.922 (128, no limit) | 0.983 (64, 1 %) | 0.980 [0.978, 0.983] | 0.716 [0.703, 0.730] | 1.065 |
| Lost Beacons and DATA | 4 | 0.964 [0.962, 0.965] | 0.912 (128, no limit) | 1.003 (64, 1 %) | 0.906 [0.898, 0.913] | 0.684 [0.671, 0.697] | 1.059 |
| Interference, capture | 4 | 0.955 [0.954, 0.957] | 0.915 (128, no limit) | 0.988 (64, 1 %) | 0.973 [0.970, 0.976] | 0.701 [0.688, 0.715] | 1.053 |
| Interference, no capture | 2 | 1.031 [1.026, 1.036] | 1.025 (128, 1 %) | 1.036 (64, 1 %) | 0.823 [0.812, 0.834] | 0.741 [0.729, 0.753] | 1.133 |
| Thresholds 1.5 dB higher | 4 | 0.961 [0.955, 0.967] | 0.899 (128, no limit) | 1.012 (64, 1 %) | 0.987 [0.984, 0.991] | 0.679 [0.665, 0.694] | 1.101 |
| Thresholds 3 dB higher | 4 | 1.085 [1.045, 1.126] | 1.008 (128, no limit) | 1.165 (128, 1 %) | 0.619 [0.568, 0.676] | 0.610 [0.591, 0.631] | 1.296 |
| Fading of 5 dB | 4 | 0.964 [0.962, 0.965] | 0.879 (128, no limit) | 1.021 (64, 1 %) | 0.963 [0.958, 0.969] | 0.906 [0.901, 0.912] | 1.123 |

**Table 10.** All 123 cells in groups. "Lowest" and "Highest" are single cells against the dense calendar.

- **Load.** With all 128 Clients at 60 s the calendar is 28 to 39 % younger. With 64 such Clients the schedule is younger from 1 % on. At 0.5 % the calendar is younger with 128 Clients, and with 64 if half or all of them report every 60 s.
- **Random samples.** The calendar is younger by about 1 % in the mean, and by 3 % in the highest cell. The schedule cannot announce anything here.
- **Weak links** and **lost Beacons with blockage.** The calendar is younger at tight limits. As groups of eight cells, weak links are open and lost Beacons are even.
- **Drifting links.** The intervals are wide. The calendar is younger in `16-2`, the schedule in `128-2` and in `128-none`, and five cells are open. The test together with thresholds 3 dB higher favors the calendar, 1.041 [1.005, 1.079].
- **Interference.** With 6 dB capture the schedule is younger, without capture the calendar by 3 %.
- **Less margin than the rule assumes.** With thresholds 3 dB higher the calendar is younger in three of four cells and one is open. With 1.5 dB it is younger only with 64 Clients at 1 %.

### Cost and service

| Clients, limit | Design | Mean age | Typical Client | 95th percentile | Delivered | Gateway TX, s/h | Client TX, s/h |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 16, 1 % | Adaptive, v10 | 0.540 | 0.533 | 0.62 | 97.0 % | 31.0 | 3.8 |
| 16, 1 % | Adaptive, v9 | 0.545 | 0.538 | 0.64 | 96.1 % | 31.0 | 3.7 |
| 16, 1 % | Dense calendar | 0.527 | 0.522 | 0.56 | 97.3 % | 32.8 | 9.1 |
| 16, 1 % | ALOHA | 0.548 | 0.541 | 0.65 | 93.1 % | 0.0 | 9.4 |
| 64, 1 % | Adaptive, v10 | 0.539 | 0.533 | 0.65 | 97.2 % | 31.8 | 3.9 |
| 64, 1 % | Adaptive, v9 | 0.546 | 0.539 | 0.69 | 96.0 % | 31.8 | 3.8 |
| 64, 1 % | Dense calendar | 0.555 | 0.549 | 0.64 | 97.1 % | 32.8 | 8.2 |
| 64, 1 % | ALOHA | 0.661 | 0.632 | 1.15 | 76.7 % | 0.0 | 9.4 |
| 64, no limit | Adaptive, v10 | 0.524 | 0.523 | 0.62 | 99.9 % | 159.5 | 4.5 |
| 64, no limit | Adaptive, v9 | 0.526 | 0.524 | 0.63 | 99.9 % | 159.6 | 4.5 |
| 64, no limit | Dense calendar | 0.543 | 0.541 | 0.62 | 100.0 % | 73.9 | 17.4 |
| 64, no limit | ALOHA | 0.661 | 0.632 | 1.15 | 76.7 % | 0.0 | 9.4 |
| 128, 0.5 % | Adaptive, v10 | 0.691 | 0.630 | 1.39 | 80.0 % | 14.8 | 3.6 |
| 128, 0.5 % | Adaptive, v9 | 0.741 | 0.657 | 1.62 | 76.2 % | 14.8 | 3.4 |
| 128, 0.5 % | Dense calendar | 0.649 | 0.621 | 1.13 | 88.3 % | 14.8 | 6.0 |
| 128, 0.5 % | ALOHA | 0.965 | 0.743 | 2.52 | 65.3 % | 0.0 | 6.2 |
| 128, 1 % | Adaptive, v10 | 0.543 | 0.537 | 0.67 | 96.9 % | 32.3 | 4.0 |
| 128, 1 % | Adaptive, v9 | 0.553 | 0.545 | 0.74 | 95.4 % | 32.5 | 3.8 |
| 128, 1 % | Dense calendar | 0.594 | 0.586 | 0.74 | 96.4 % | 32.8 | 7.6 |
| 128, 1 % | ALOHA | 0.878 | 0.812 | 1.73 | 59.7 % | 0.0 | 9.5 |
| 128, no limit | Adaptive, v10 | 0.531 | 0.529 | 0.64 | 99.9 % | 166.4 | 4.7 |
| 128, no limit | Adaptive, v9 | 0.534 | 0.531 | 0.66 | 99.8 % | 162.8 | 4.7 |
| 128, no limit | Dense calendar | 0.583 | 0.580 | 0.72 | 99.6 % | 73.9 | 11.6 |
| 128, no limit | ALOHA | 0.878 | 0.812 | 1.73 | 59.7 % | 0.0 | 9.5 |
| 128, 1 %, all at 60 s | Adaptive, v10 | 1.453 | 1.418 | 2.44 | 67.5 % | 32.0 | 13.8 |
| 128, 1 %, all at 60 s | Adaptive, v9 | 2.879 | 2.774 | 5.04 | 39.2 % | 30.7 | 22.3 |
| 128, 1 %, all at 60 s | Dense calendar | 1.037 | 1.016 | 1.65 | 90.1 % | 32.8 | 13.3 |
| 128, 1 %, all at 60 s | ALOHA | 4.144 | 3.058 | 15.96 | 31.7 % | 0.0 | 15.4 |

**Table 11.** Ages in reporting periods, arithmetic mean over the Clients and 40 seeds, over the time with power. The typical Client is the geometric mean over the Clients. The percentile is over the mean ages of the Clients.

| Cells, % of the time older than 2 / 3 periods | Adaptive, v10 | Adaptive, v9 | Dense calendar | ALOHA |
| --- | ---: | ---: | ---: | ---: |
| Plane, 16 Clients | 0.38 / 0.12 | 0.45 / 0.16 | 0.33 / 0.08 | 0.62 / 0.21 |
| Plane, 64 Clients | 0.38 / 0.11 | 0.47 / 0.16 | 0.36 / 0.09 | 3.24 / 1.30 |
| Plane, 128 Clients | 0.56 / 0.17 | 0.78 / 0.30 | 0.42 / 0.10 | 7.46 / 3.41 |
| All Clients at 900 s | 0.00 / 0.00 | 0.00 / 0.00 | 0.00 / 0.00 | 0.27 / 0.04 |
| All Clients at 300 s | 0.02 / 0.00 | 0.03 / 0.00 | 0.02 / 0.00 | 5.93 / 1.89 |
| Half of the Clients at 60 s | 1.99 / 0.57 | 5.89 / 2.92 | 1.38 / 0.38 | 15.66 / 8.55 |
| All Clients at 60 s | 15.24 / 5.31 | 28.81 / 17.09 | 3.87 / 1.14 | 38.18 / 25.55 |
| Payload lengths | 0.67 / 0.21 | 0.97 / 0.39 | 0.47 / 0.13 | 5.35 / 2.42 |
| Spread periods | 0.10 / 0.02 | 0.13 / 0.02 | 0.08 / 0.01 | 6.24 / 2.87 |
| Power on and off | 0.22 / 0.08 | 0.31 / 0.10 | 0.20 / 0.05 | 3.36 / 1.26 |
| Queue of 8 | 0.49 / 0.29 | 0.58 / 0.30 | 0.34 / 0.06 | 5.05 / 2.05 |
| Random samples | 14.91 / 5.56 | 18.02 / 7.11 | 14.64 / 5.42 | 18.52 / 7.91 |
| Weak links | 2.82 / 1.28 | 3.03 / 1.40 | 2.20 / 0.64 | 7.41 / 3.75 |
| Drifting links | 3.34 / 2.47 | 4.13 / 3.16 | 4.40 / 2.30 | 13.50 / 7.30 |
| Lost Beacons, blockage | 3.09 / 1.77 | 3.82 / 2.00 | 2.84 / 1.62 | 7.02 / 3.57 |
| Lost DATA | 0.37 / 0.09 | 0.98 / 0.25 | 0.37 / 0.09 | 6.69 / 2.95 |
| Lost Beacons | 0.25 / 0.07 | 0.45 / 0.11 | 0.16 / 0.03 | 5.06 / 2.05 |
| Lost Beacons and DATA | 0.53 / 0.14 | 1.99 / 0.58 | 0.37 / 0.08 | 6.69 / 2.95 |
| Interference, capture | 0.35 / 0.10 | 0.71 / 0.21 | 0.26 / 0.06 | 5.65 / 2.35 |
| Interference, no capture | 1.60 / 0.56 | 5.06 / 2.21 | 0.59 / 0.16 | 6.62 / 2.91 |
| Thresholds 1.5 dB higher | 0.82 / 0.33 | 0.96 / 0.43 | 0.55 / 0.15 | 7.03 / 3.49 |
| Thresholds 3 dB higher | 3.42 / 2.11 | 4.74 / 3.41 | 1.38 / 0.50 | 11.37 / 6.66 |
| Fading of 5 dB | 1.22 / 0.37 | 1.90 / 0.63 | 0.94 / 0.26 | 2.64 / 0.95 |

**Table 12.** Share of time in which the newest record of a Client is older than two and three periods, mean over the cells of a row. "All Clients at 60 s" joins 64 and 128 Clients at four limits.

| Clients, limit | Mean age, ratio | Older than 2, % | Difference | Older than 3, % | Difference |
| --- | ---: | ---: | ---: | ---: | ---: |
| 64, 1 % | 0.972 | 0.25 / 0.24 | +0.007 [-0.005, +0.019] | 0.07 / 0.03 | +0.038 [+0.022, +0.054] |
| 128, 0.5 % | 1.063 | 2.77 / 1.55 | +1.220 [+1.078, +1.363] | 0.87 / 0.44 | +0.432 [+0.372, +0.493] |
| 128, 0.7 % | 0.929 | 0.75 / 0.79 | -0.042 [-0.060, -0.024] | 0.22 / 0.17 | +0.049 [+0.033, +0.065] |
| 128, 1 % | 0.914 | 0.27 / 0.38 | -0.106 [-0.127, -0.084] | 0.08 / 0.10 | -0.016 [-0.021, -0.011] |
| 128, no limit | 0.911 | 0.01 / 0.04 | -0.030 [-0.039, -0.021] | 0.00 / 0.01 | -0.006 [-0.008, -0.004] |
| 128, 1 %, all at 60 s | 1.396 | 16.37 / 4.31 | +12.068 [+10.836, +13.300] | 6.50 / 1.06 | +5.443 [+4.664, +6.223] |

The share of old data beside the mean age in single cells, schedule / calendar. The difference is in percentage points, paired by seed, with a 95 % interval. It was added after the run and is no planned test.

- **Very old data.** By the means the calendar has less time beyond two periods in 93 of 123 cells and beyond three in 95. The interval of the paired difference leaves out 0 in 84 and 91 of them, and in 22 and 17 cells the schedule has less. With 128 Clients in the stable mix the pooled 0.56 against 0.42 % comes from the limit of 0.5 %. At 1 % and without a limit the schedule has both the lower mean and less old data. At 2 % the calendar has less time beyond both thresholds, 0.059 against 0.073 % and 0.006 against 0.014 %, although the schedule has the lower mean age. At 0.7 % the two thresholds point in opposite directions. With all Clients at 60 s the calendar has far less, 3.87 against 15.24 %.
- **Delivery.** With 128 Clients at 0.5 % the calendar delivers 88.3 % and the schedule 80.0 %, at 1 % 96.4 and 96.9 %. Only the schedule tells a Client that its record has arrived.
- **Transmit time.** In the plane a Client transmits 0.23 to 0.60 times as long as with the dense calendar, which repeats blindly. Over all cells the range is 0.14 to 1.52. The time that a Client listens was not counted, so this is no statement on energy. Without a limit the Gateway transmits more than twice as long as that of the calendar.
- **Above the floor.** A periodic report has a mean age of at least 0.5 with any access. The part above 0.5 is 0.043 for the schedule and 0.094 for the calendar with 128 Clients at 1 %, 0.039 and 0.055 with 64 at 1 %, and 0.191 and 0.149 with 128 at 0.5 %. The ratios of the whole age understate such differences, in both directions.

### RQ3. Parts

| Without | Plane, 21 cells | The cells that it was made for |
| --- | ---: | ---: |
| SF margin | 0.991 [0.990, 0.992] | lost Beacons, blockage 0.972 [0.969, 0.974]; lost DATA 0.961 [0.957, 0.964]; interference, capture 0.978 [0.975, 0.981]; fading of 5 dB 0.967 [0.962, 0.973] |
| Dead spans | 1.000 [1.000, 1.000] | lost Beacons 0.999 [0.998, 0.999]; lost Beacons and DATA 0.997 [0.996, 0.997]; interference, capture 0.997 [0.997, 0.998]; interference, no capture 0.968 [0.963, 0.973] |
| Compact list | 0.999 [0.998, 0.999] | half of the Clients at 60 s 0.835 [0.826, 0.845]; all Clients at 60 s 0.709 [0.706, 0.712] |
| Rules for random samples | 1.000 [1.000, 1.000] | random samples 0.975 [0.973, 0.976] |
| Rescue slot | 0.998 [0.998, 0.999] | weak links 0.995 [0.994, 0.996]; drifting links 0.786 [0.755, 0.819]; thresholds 1.5 dB higher 0.987 [0.983, 0.990]; thresholds 3 dB higher 0.654 [0.606, 0.706] |

**Table 13.** Age of the complete schedule divided by its age without one of the parts of wire v10. Below 1 the part helps.

In the plane the five parts change little. Each helps in the cells that it was made for. The largest effects are those of the list with all Clients at 60 s and of the rescue slot with thresholds 3 dB higher. The two cells in which wire v9 is younger, `64-2-thr15` and `64-2-fade5`, differ by at most 1.0 %.

The older parts were tested in the study of wire v9 and were not separated again. Announced samples, the variable span, repeats and open slots are still in the rule.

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
- **Open slots** decide with random samples: without them the data were 1.5 times as old.
- **The order of the slots** hardly matters. The index and the plain order by due time differ by 0.0 % over the plane.

### What remains of the study of wire v9

Its [hypotheses](#the-earlier-study-of-wire-v9) and [ages](../../logs/test/iteration-090-wire-v9-map.csv) stay as recorded, and `python -m tools.v9_tables` prints all its tables. In short, for the older rule and the calendar with 15 s frames:

- With 64 or 128 Clients and at least 1 % or no limit the data were 2 to 10 % younger than with that calendar. At 0.5 %, with random samples and with drifting links (1.27 to 1.85) the calendar was younger.
- A [review after that run](../../logs/test/iteration-092-fairness-review.md) found where the gain ended at 1 %: 1.47 and 2.69 with all of 64 or 128 Clients at 60 s, 1.25 and 1.29 with interference without capture, 1.06 with 64 Clients and 10 % lost DATA. These cells led to the parts of wire v10.
- Against wire v8 the ratio was 0.20 to 0.99 over the plane.

## 10. Discussion

The gain in the stable periodic mix does not extend to the joint stress
distribution, neither with wire v10 in Plan 8 nor with wire v11 in Plan 9. Wire v11 has about half
the data age of wire v10 in unseen networks, which is not enough against a calendar tuned for each of them. In Plan 8, 28 of 40 calendar winners were outside the initial
search grid and at an end of a search ladder, often using a 3,600 or 7,200 s
hold and three extra SF steps. Initial link knowledge, per-scenario tuning
and long holds with zero modeled clock error favor the comparator. The reversal
compares these two policies with their stated information and configuration.

An exploratory check after the run used the 20 profiles with length correction
off and four development seeds. With all disturbances the ratio was 1.459.
Removing link walk, threshold shift, bursts or extra Beacon loss individually
reduced it to 1.197, 1.263, 1.336 or 1.355, respectively. With only walk it was
1.080, with only threshold shift 0.935, and with all four off 0.712. No single
removal restored the gain. The calendar kept its settings from the disturbed
profiles, which favors the schedule relative to retuning the calendar for the
easier cases. [Exploratory record](../../logs/test/iteration-094-joint-ablation.md)

**Choice of access.** In the modeled networks with joint disturbances a calendar tuned for the network is on average the better choice for young data, below a transmit-time limit of 1 % and from 1 % on. This needs a list of the links and periods beforehand, and no record has a delivery promise. On these networks the tuning for each of them is not the main reason for its lead. In later development runs (`MODEL`, seeds 902007 to 902012) a calendar with one setting for all 20 networks, selected on the same networks, had data 1.028 [1.009, 1.048] times as old as the tuned one, and 0.554 [0.491, 0.626] times as old as wire v11. [Runs](../../logs/test/iteration-095-weak-client-cause.md#one-calendar-setting-for-all-networks) In later runs on 12 development seeds pure ALOHA, tuned for each network, also had younger data than wire v11 there in the mean, with fewer records delivered ([runs](#wire-v11-in-the-networks-of-plan-7)). For the stable periodic mix, tested in Plan 7 with wire v10 and later with v11, 64 or 128 Clients and at least 1 % or no limit, the schedule gives younger data in the mean than a calendar tuned for the same cell. It has one setting for all cells and learns links and periods. A calendar is the better choice for few Clients, for a very tight limit with many Clients, for 128 Clients that all report every minute, and in most tested cells if the share of time beyond two reporting periods matters most. With random samples it is better by about 1 %. If all Clients hear each other, carrier sense may be better than both, but it was ideal here.

**Feedback and age.** Metin et al. [25] measured fresher data over LoRa without gateway feedback. Their slots with feedback were longer, so that the gateway could answer within its limit. Munari and Badia [47] quantify the age cost of feedback when it uses scarce transmission opportunities. DCCTA [22] compares airtime-limited acknowledgments with an ACK-free cooldown in slotted ALOHA with sampling on demand. In our model the answer depends on the network: with joint disturbances a missed Beacon loses all grants in its span, and no tested v11 planner removed the gap to the tuned calendar. [Iteration 096 model results](#iteration-096-model-results)

**Further comparisons.** A semi-persistent calendar with sparse ACKs and learned periods could isolate the cost of sending new grants with feedback. DCCTA adapted to exogenous arrivals could give a stronger contention baseline. Neither comparison has run.

**What announcing the next sample means.** The Gateway does not have to guess demand from silence. One byte in a DATA packet adds at most one LoRa coded block with the tested PHY, and Clients that cannot announce are found through the open slots and the learned rate. A device that samples on a timer knows this byte.

**Drifting links.** With wire v9 the calendar was younger in all eight cells. After that run we replayed the eight drift cells on seeds 1 to 20 and divided the Clients by the share of time in which they miss the SF9 Beacon. The 6.7 % of the Clients that
miss it at least half of the time carry 101 % of the net excess age over the calendar, so the others together are slightly younger. Without lost Beacons in the model the age falls by 54 %, and with SF10 reception of the DATA by 10 %. So the common Beacon at one SF is the larger limit. A Beacon at SF10 for weak Clients lowered the age with drift by 18 %
and raised it by up to 29 % in the stable cells, so it was not adopted ([tables](../../logs/test/iteration-092-drift-and-random-samples.md)).

Since wire v10 the Beacon stays at SF9 and these Clients have the rescue slot instead. On seeds 11 to 20 this alone lowered the mean age in the drift cells by 30 % (`MODEL`), most of it because a Client with a new boot may send there before the Gateway has confirmed it. In the confirming run the age with the slot is 0.786 [0.755, 0.819] times that without it, and the comparison with the calendar is open.

**Transfer.** The idea does not need this hardware. A half-duplex star network in which the central station may send only a small share of the time
might use the same span, which was not tested. The numbers hold for the modeled links with SF7 to SF10 at 125 kHz and 32 B only.

## 11. From the model to an industrial trial

The design targets plants that want many slow readings at low cost and accept one
channel and one Gateway. Three steps lead there. None is done.

1. **Two boards.** One Gateway and one Client on the final firmware. The test
   checks what the calendar assumes: the time to sign and to check a Beacon, the
   launch time of the DATA packet in its slot, the time from the end of DATA to
   the next slot, and the drift between the two clocks over a span. The log of every Beacon is
   replayed through the selection code on a host, and every slot table must be
   the same. [Procedure](../en/EXPERIMENT_PROCEDURES.md#two-board-conformance-test)
2. **Eight or more boards in a building.** The adaptive schedule, a fixed calendar and ALOHA in
   alternating runs, at least six rounds, with the time of each sample on one
   common clock. The outcome is the age as in (4). The limit should be set to 1 % and to 0.5 % or
   less, because in stable networks the model expects a different winner there. With strong disturbances it expects
   the calendar to win at both.
3. **An industrial trial** next to the existing data collection, for several
   weeks. Reported are the age, the share of delivered records, the link margin of
   each Client, the recovery after power returns and the work of installation.
   The limits for a useful network are agreed with the operator before the start.

With these data the comparison in [Section 2](#comparison-with-earlier-designs) can be completed. Several
of the designs in it have measured deliveries, and this one does not.
The transmit profile must be permitted at the site.

| Topic | State |
|---|---|
| Delivery on air | One pair at close range passed the [measured checks](../en/BUILD_MEMORY.md#iteration-104-board-runs). Networks of several Clients are NOT MEASURED. |
| Range, energy | NOT MEASURED |
| Time budgets for signature, encryption and radio changes | From the firmware design. The processor of one pair met them. Timing at the antenna is NOT MEASURED. |
| One Gateway | Its failure stops the network. Records wait in the Clients. |
| Neighboring LoRa networks | Not modeled |

## 12. Threats to validity

| Type | Threat | Consequence or treatment |
|---|---|---|
| Construct | The age is normalized, so the same age in seconds contributes 15 times as much for a 60 s source as for a 900 s source. The per-Client normalized ages then have equal weight. | Table 11 also has the typical Client, the 95th percentile and the delivered share. |
| Construct | In steady operation a periodic report cannot have an age below 0.5, so ratios of ages near this floor are small. | Section 6 gives the distance to a lower bound. |
| Construct | At power-on the age starts from zero. | Before first delivery the age is the time since power-on. In the power-cycle cells this can lower the measured age relative to an age that carries across an outage. |
| Internal | The baselines of the wire v9 study were tuned twice, and the first search was too coarse. | All settings now run for the full time. Outside the search, in nine cells of the plane, other settings made ALOHA at most 0.1 % younger. [Check](../../logs/test/iteration-090-wire-v9-tuning-edge.log) More repeats and finer weights made the calendar at most 0.8 % younger in the plane, 1.9 % with weak links and 4.8 % with drifting links. [Check](../../logs/test/iteration-090-wire-v9-calendar-edge.log) With 15 repeats it is up to 2.3 % younger with lost Beacons, and the planned comparisons still pass. |
| Internal | The constants of the adaptive rule were chosen on development seeds, in part on cells of this study. | ADR-117, ADR-118 and [ERR-232](../en/ERROR_LOG.md) name such cells, and no log lists them all. So the rule may be fitted to them. |
| Internal | Plans 7 and 8 set the clock error to zero. The adaptive slots carry guard time for it, and those of the dense calendar a guard in proportion to its tuned hold time, which varies by cell and reaches 7,200 s. The calendar of the earlier study has no guard and holds its time for one hour. | Both the schedule and the dense calendar pay for an error that does not occur. The zero error favors the earlier calendar in the plane and with drifting links. With lost Beacons and blockage a shorter hold time would make that one up to 2.2 % younger. |
| Internal | One project wrote the design, the model and the plan. | The plan was committed before each run. Another agent reviewed the code and the plan. After the run a third agent wrote a [second simulator](../../tools/independent_model/README.md) from the text alone and tuned its own calendar. It gives the same direction in seven stable periodic cells with 64 or 128 Clients, with adaptive-to-calendar ratios of 0.911 to 0.968 at 1 % or more and 1.113 with 128 Clients at 0.5 %. The size of the gain depends on the calendar and the channel: with a more detailed calendar and the same decoding curve on both sides the ratio is 0.990 [0.984, 0.997] for 64 Clients at 1 %, and 0.930 at 1 % and 0.992 [0.968, 1.017] at 0.7 % for 128 Clients. So the second simulator does not confirm the gain at 0.7 % ([iteration 102](../../logs/test/iteration-102-calendar-retuned.md)). |
| Internal | The model decodes with the thresholds that the SF rule assumes. | The loss correction costs 0.6 % over the plane. With weak links it helps by 1 to 2 % in five of eight cells. |
| Internal | In Plan 7, outside its length cells, a packet of any length is lost with the same probability at the same SNR and SF. A Beacon of the schedule takes up to 1.168 s and the sync of the calendar 0.615 s. | This favors the adaptive schedule where Beacons are long. If the chance to receive a Beacon falls with its length (to the power of its airtime over 0.615 s, seeds 1 to 20 after the run), the ratio for 128 Clients goes from 0.951 to 0.971 at 0.7 % and from 0.923 to 0.930 at 1 %. A [second test](../../logs/test/iteration-092-fairness-review.md) with a calendar tuned again gave 0.938 at 1 % on seeds 7 to 20. It scaled DATA by packet bytes, the adaptive Beacon by its airtime over that of DATA at SF9, and used a fixed exponent of 1.4 for the sync of the calendar. With weak links it goes from 0.998 to 1.020 for 64 Clients at 1 % and from 1.04 to 1.21 for 128 at 0.7 %. |
| Internal | Fading has 1 dB and is new every 15 s. This is mild. | Blockage and drift are separate cells. The rule has not seen recorded links. |
| Internal | Model and firmware share the code for sizes, tables, SF and airtime. | An error in that code would not show in a comparison of the two. |
| Internal | In a development simulation with all links near the SF9 Beacon threshold, preferring a complete span of up to eight frames gave 7 to 11 % older data at a mean SNR of −10.5 dB and 17 to 28 % older at −11.5 dB than choosing by the score in (7) alone. | 30 or 32 Clients, 60 s samples, no limit, 3 h, seeds 1 to 10, with and without the queue. [ADR-118](../en/DECISIONS.md#adr-118--an-entry-of-the-table-can-repeat) |
| Internal | The periods of 60 and 900 s are multiples of the frame. | One change draws the periods from 60 to 2,860 s. |
| External | Links, power and traffic are modeled, and there is no other network. | The numbers do not transfer to a site. The sign of the comparison with the calendar changes with load, interference and link margin ([Section 9](#where-the-result-ends)). |
| External | Most cells keep only the newest record. The stock firmware keeps eight in flash. | One change has a queue of eight. |
| Internal | The seeds that judged the parts of wire v10 were looked at more than once: twice for the SF rule, the dead spans, the random samples and the rescue slot, three times for the list. | The confirming run uses new seeds. The cells are the same, so the rule may be fitted to them. |
| Internal | The factor of 1.2 that lets turns replace other tables is a narrow choice. In one test state the turns were worth 1.07 times the other list and were refused. | With a factor of 1 the ages in the cell with the highest load differ by 0.4 %, on development seeds. |
| Internal | The SF rule assumes a decoding curve of the same shape as the model, 1 dB wide against 0.75 dB. | This favors the rule. Real curves are NOT MEASURED. |
| Internal | No Client has a clock error in Plans 7 and 8. A rescue packet starts by the clock of the Client, and it is refused only if the worst case of 100 ppm would leave its room. | The room is a cost in the model and is not shown to be sufficient on air. |
| Internal | The arms with frames of 15 s share traffic, shadowing and interference with the others, but draw the reception of each packet separately. | Their differences to the arms with 7.5 s have more noise. The means do not shift. |
| Internal | Under heavy load at a strict limit the Beacon cannot carry enough feedback. It acknowledges at most 216 table slots, about once in 30 frames at 0.5 %. A calendar has no such limit. | With all or half of 128 Clients at 60 s and 0.5 % the calendar stays younger (ratios 1.63 and 1.17). With all at 60 s it is also younger at 1 % or more (1.40 to 1.58), where the cause was not examined. More slots need a table without acknowledgment bits, which is a new format. |
| Internal | With weak links or lost Beacons at a strict limit, a loss is seen only at the next Beacon, up to 30 frames later. The calendar sends blind repeats at once and pays with more airtime. | The calendar stays younger in all eight such cells: ratios of 1.02 to 1.07 at 0.5 and 0.7 %, and 1.06 and 1.02 with 16 Clients at 2 %. In the two cells that were traced, one seed each, only the Clients with 60 s lose. |
| Internal | In Plan 7 with wire v10 a Client that is heard only at SF10 receives no Beacon and must stop 2,400 s after its last one. In wire v11 a measured clock extends this to at most 4 h. The calendar goes on for up to 7,200 s. | With drifting links one or two such Clients decide the mean. The intervals are wide. Five of eight include 1, one is above it and two are below. That the shorter hold is the cause was not tested. |
| Internal | Interference is bursts of 0.5 s, 5 % of the time, from random places, with 6 dB capture. These numbers are assumptions. | Without capture the calendar is younger by 3 %, with capture the schedule by 5 % (Table 10). |
| Internal | The model calendar can hold a sync for 7,200 s. A firmware Client without a clock estimate drops its time reference after 3,600 s. | In Plans 7 and 8 the zero clock error and the long hold favor the calendar. In Plan 8 no calendar of the ten headline profiles holds a sync longer than 3,600 s, so the reversal there does not need the longer hold. The effect of clock error was not measured. |
| External | Plan 8 samples a designed stress distribution and uses an uncalibrated length correction. | The intervals cover the sampled profiles and seeds. They do not estimate how common those conditions are on air. |
| Internal | In Plan 9 the calendar is tuned for each cell and knows its initial links and periods. The rule of the schedule is one for all cells. | The comparison is with a well-informed calendar. In development runs one setting for all cells, selected on the same cells, was 1.028 [1.009, 1.048] times as old as the tuned ones. With a random error of 2 dB in its first link levels that one was 1.003 [0.980, 1.026] times as old as without. |
| Internal | In Plan 9 each arm has a clock error of 16 ppm, and the clock of a Client only runs late. | A residual of 16 ppm is not established on boards, and a clock that runs early was not modeled. |
| External | Plan 9 has 20 designed stress cells with 24 seeds each. The headline interval describes these cells only. | The interval over the scenarios, [1.412, 2.327], is given beside it. Neither says how common such networks are. |
| Conclusion | Cells share seeds, and some share runs. | The 28 ALOHA comparisons use 14 different sets of ALOHA ages. A count of cells is not a test over independent cases. |

## 13. Conclusion

One half-duplex LoRa Gateway schedules up to 128 registered Clients with a Beacon that covers 2 to 32 frames. The Beacon assigns slots and spreading factors and acknowledges the preceding span. Its length follows the transmit-time limit and the samples announced by Clients.

With joint disturbances the tuned dense calendar has the younger data, also in networks that the rule had not seen. In Plan 9 the geometric mean of the paired age ratios, wire v11 with the default queue to the calendar, is 1.813 [1.742, 1.886], and 1.703 [1.545, 1.876] from a Gateway limit of 1 % on, and the share delivered is 13.5 points lower. Wire v11 has about half the data age of wire v10 there, 0.519 [0.486, 0.554].

Wire v10 had lost in Plan 8 as well, with a prespecified age ratio of 1.637 [1.380, 1.941].

In Plan 7, in the stable periodic mix with 64 Clients at a limit of at least 1 % and with 128 at the tested limits from 0.7 % on, the data of wire v10 are 3 to 9 % younger in the mean than those of a tuned calendar that knows the links and periods. The calendar has the younger data in this mix with 16 Clients and with 128 at 0.5 %, and with random samples, with all 128 Clients at 60 s, or with little link margin ([Section 9](#where-the-result-ends)). Over the 123 cells the schedule is younger in 73, the calendar in 40, and 10 are open, and in 93 the calendar has less time with data older than two periods. Later runs of wire v11 in these cells gave nearly the same ratio in the stable periodic mix and younger data with drifting links. In the joint networks of Plan 9 they showed that pure ALOHA, tuned for each network, also has younger data than wire v11 ([Section 9](#wire-v11-in-the-networks-of-plan-7)).

A calendar that also knows the sampling times is younger than the schedule, and so is ALOHA with ideal carrier sense. The five parts of wire v10 change little in the stable periodic cells and help in the cells that they were made for. The rule was developed on seeds 1 to 20, and seeds 9900 to 9939 repeat the result in the same cells. Plan 8 tested new combinations of conditions with the same scheduling rule. Its scenarios then served to develop wire v11, so Plan 9 used new ones.

The industrial validation steps are in [Section 11](#11-from-the-model-to-an-industrial-trial). Performance on air is NOT MEASURED.

## Reproduction

[EXPERIMENTS.md](EXPERIMENTS.md) gives all commands, [CLAIMS.md](CLAIMS.md) links
each claim to its files.

```sh
python tools/model_span_frame.py              # Capacity
python -m tools.plan9_record --check          # Tables of Plan 9, from its archived rows
python -m tools.v10_tables                    # Tables 5 to 13, from the archived run of wire v10
python -m tools.v9_tables                     # Table 14, the table of the bound and all tables of wire v9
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
