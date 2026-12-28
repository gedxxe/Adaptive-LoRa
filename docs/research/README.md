# Adaptive TDMA Scheduling for Point-to-Multipoint LoRa Networks with a Single-Radio Gateway

[Home](../../README.md) · [Reproduction](EXPERIMENTS.md) · [Claims](CLAIMS.md) ·
[References and figure sources](../references/README.md)

## Abstract

A small LoRa network can save the cost of a multichannel gateway if one board with a single half-duplex radio takes its
place. Time slots then avoid collisions, but in many regions the Gateway may transmit only about 1 % of the time, and every grant and
every acknowledgment is paid from this share. This report describes a TDMA scheme for up to 128 Clients with one packet type in each
direction. One signed Beacon gives the slots of a span of 2 to 32 frames of 7.5 s, their spreading factors, and the acknowledgments
of the span before. The Gateway computes the length of the span for each Beacon from its remaining airtime and from the sample times that the Clients announce
in one byte of their data. When airtime is short, one table entry gives a slot in every *k*-th frame.
We bound the wait of each Client for a slot or a reception in an open one, calculate how many slots a Beacon can pay for, and give a lower bound on the age of
the data for schedules that send at most one packet of a Client in a frame. A planned simulation compares the scheme with ALOHA and with a fixed calendar that
knows all links and reporting periods but not the sampling times. Both send blind repeats and are tuned for each of 77 cells. With 64 or 128 Clients, periodic samples and a limit of
1 % or more, the scheme gives 2 to 10 % younger data than this calendar, with 0.57 to 0.72 times the transmit time of a Client if the
calendar sends one repeat, which makes it at most 0.2 % older. A calendar that also knows each sampling time beforehand, checked after the
planned run, has the younger data there: those of the scheme are 1 to 6 % older. With periodic samples and stable links ALOHA is older with 64 or 128 Clients at every
limit. At 0.5 % the calendar is 2 to 13 % younger. It is also younger with samples at random times and, in the mean over the Clients, with links that drift out of range.
Without tuning, the computed span is in the mean as good as the best constant span of each cell.
Of all parts the announced sample time helps most, and the order of the slots hardly matters. All results come from
calculation, simulation and tests on a host. Performance on air is NOT MEASURED.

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
hour. Every grant and every acknowledgment is paid from this budget.

This leads to a question that a designer has to answer first: is it better to
schedule with feedback, or to give each Client a fixed slot and never
acknowledge anything? The fixed calendar needs little airtime of the Gateway but has to know the
network beforehand and cannot react. A schedule reacts, but only as often as the Gateway may send.

Earlier work shows that one radio at the gateway is enough for a few nodes in
fixed slots [13], for slots with an adaptive SF [14] and for slots after a
wake-up call [15], [30]. In these designs the place of a slot follows from the node number, and the gateway does not know in advance which node has a new sample. Large time-slotted LoRa networks plan slots from known periods [8] or
collection rounds [11] and receive several SFs at once. TS-LoRa [9] takes the slot from the node address and was tested with 25 nodes
and two one-channel gateways, one for joins and one for data.

Adaptive-LoRa joins the two. One Gateway with one half-duplex radio serves up to
128 registered Clients. One signed Beacon gives the slots of all frames until the
next Beacon, and the Gateway chooses the number of these frames each time from its
transmit-time limit and from the samples that the Clients have announced. The free end of each
frame is open to Clients without a slot. The next Beacon acknowledges the span, with at most 31 receptions from open slots. A Client
needs one packet for each sample, and no request, grant or separate acknowledgment.

The two earlier formats of this project are in the history of the repository. The first
needed several control packets for three Clients (commit `07bd457`). The second, wire v8,
gave up to 32 Clients a slot with one Beacon but only in the frame of that Beacon (commit
`cc3be32`). At a limit of 1 % a Beacon is allowed only every five to nine frames, so most
of its channel time stayed empty and a fixed calendar had the younger data. This report covers
the format that follows from this result, wire v9.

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

1. **A TDMA schedule whose length follows the transmit-time limit.** One signed Beacon
   holds the slots of a *span* of 2 to 32 frames of 7.5 s. The Gateway chooses the length again for
   each Beacon: up to one minute the shortest span that its limit allows and that has a slot for every
   sample known to be due. Above one minute it takes the table with the most slots per squared length,
   and entries may repeat only if no span serves every known sample. The sample times come from one byte in each DATA packet. Every Client gets a
   slot, or is received in an open slot, within a proven number of Beacons, and the SF of each slot follows the losses of the link.
2. **What the limit costs.** For a given transmit share we calculate how many slots a Beacon can pay
   for and which span is the shortest, prove a bound on the wait, and give a lower bound on the age for
   every schedule that sends at most one packet of a Client in a frame, under the channel model. At 1 % or more the design is 5 to 10 % above it with periodic
   samples and permanent power, and 7 to 15 % in the three cells with lost Beacons, power cuts or weak links. The bound leaves out the limit of the Gateway.
3. **When feedback pays.** We compare the schedule with a fixed calendar and with ALOHA, both without
   feedback, with blind repeats and tuned for each scenario. The study varies the limit, the number of Clients, the loss
   and the regularity of the samples. The result is a map of the region in which each design has
   the younger data. Earlier work treats one source [47] or nodes that contend and pay for
   the feedback themselves [53]. Here the Gateway pays, one packet serves all Clients, and the
   opponent is a coordinated calendar. A second calendar, with known sampling times, shows how much of the result the announced times decide.

The firmware for a board of about 20 US dollars and the model compile the same code for
packet sizes, slot tables, SF and airtime account. [Section 11](#11-from-the-model-to-an-industrial-trial)
gives the steps from here to a trial in a plant. None of them has been done yet.

We found no other LoRa network in which the number of frames covered by one Beacon is computed
for each Beacon from the airtime that the gateway has left and from sample times announced by the nodes.
The parts are known. In the Low-Power Wireless Bus [65] a host computes the time to the next schedule for each round, from the periods
and start times that the nodes report and from the number of slots that one schedule packet can hold. LoRaMesher [66] computes the length of a LoRa
superframe from the transmit time of its manager and a duty-cycle target. Ours differs in the airtime account that decides, together with the
due samples, how long a span is, in slots placed after each announced sample, and in one acknowledgment for the span. Close as well are
Haxhibeqiri et al. [10], who assign all slots of a node until its next
synchronization in one reply, and Nico [40], who runs a gateway with one single-channel module for each channel, a fixed cycle
of 240 s, reserved slots and open access. The search was targeted and not a systematic
review. Its [strings, sources and gaps](../references/README.md#literature-search) are
listed.

### What we do not claim

None of the parts is new. A schedule period computed for each round from reported demand [65], a superframe length computed from a duty cycle [66],
slots for several periods in one control packet [10], [39], [48],
a grant that repeats [21], [60], [61], a slot only when the next packet is expected [59], contention in slots that nobody owns [40], [41], [51], one packet that acknowledges many [8], [9], [11],
[29], the newest sample first [45], a node that announces its next packet [7] or its period [10], [65], an
index of age and probability [2], [6], [37], and an SF threshold that moves with the losses [14], as the SINR offset in cellular networks [38], all have earlier sources. The airtime account that stays within its limit across resets is a token
bucket that starts empty. The index of [Section 5](#who-gets-a-slot) is a heuristic, and the study shows
that it hardly changes the age against the order of the due times when the samples are periodic. The design is not the best one everywhere, and
[Section 9](#9-results) says where a calendar is better. Nothing is claimed about its performance on air.

### Comparison with earlier designs

| Work | One radio at the gateway | Who gets a slot | SF | Acknowledgment | Protected schedule | Measured on air |
|---|---|---|---|---|---|---|
| Ngo et al. [13] | Yes | Every node, fixed | Fixed | None found | Yes | Yes, 3 nodes |
| Coutinho et al. [14] | Yes | Every node, fixed | SNR margin and lost packets | Every few packets, no repeat | None found | Prototype |
| Piyare et al. [15] | Yes | A woken cluster or one addressed node | Fixed | None | None found | Yes, 9 nodes |
| Prapas et al. [30] | Yes | A woken cluster, without the nodes that report no data | One of two | None found | None found | No |
| Hashim et al. [36] | Not stated | Nodes in event state first, then the others | From distance | None found | AES-CCM on DATA, none found for the beacon | No |
| Zhong and Nie [16] | Yes | No slots | Fixed, SF7 | Each packet | LoRaWAN | Yes, 8 nodes |
| Nico [40] | One module for each channel, two built | A node that asked, for up to 15 cycles. The others share the first 216 s. | Fixed for each module, or the best one for the node | LoRaWAN, each packet, optional | Beacon encrypted with a network key | Yes |
| DSME-LoRa [39] | Yes, nodes with a common transceiver | A node that asked | One setting | Each packet, optional | Security of the standard, use not checked | Yes |
| Haxhibeqiri et al. [10] | No | Known period, first come, first served | LoRaWAN | None found | LoRaWAN, none found for the schedule | No, simulation |
| Liu et al. [21] | No, 8 channels | Every node, each $`2^k`$-th frame (tested with one period) | Fixed | None | LoRaWAN | Yes, 20 nodes |
| J. Li [51] | Not checked | Periodic nodes. The others compete for slots that nobody owns. | Not checked | None in the abstract | Not checked | No, simulation |
| RT-LoRa [41] | No | Every periodic node in every superframe | From the beacons | Group, no repeat | Not checked | No, simulation |
| LoRaHART [8] | No | Known periods | One step up for a repeat | Group bitmap | None found | Yes, 40 nodes |
| TS-LoRa [9] | One-channel radios, one for joins and one for data | Every node, from its address | Planned | Group | LoRaWAN keys for DATA, none for the synchronization packet | Yes, 25 nodes |
| LA-EXP [18] | No | Group most likely to hold an event | Fixed | LoRaWAN | None found | No |
| This work | Yes | Announced and learned demand, free slots for the others | SNR and unanswered polls | One packet for a span | Signature and AES-CCM | **Not yet** |

"None found" refers to the text that we read and does not prove absence. RT-LoRa is described
after [8]. Of [51] only the abstract was read.

| Work | One control packet covers | What sets the length | Access without a slot |
|---|---|---|---|
| LoRaWAN Class B [34] | 128 s, downlinks only | Constant | ALOHA uplinks |
| Nico [40] | A cycle of 240 s | Constant, about twice the 115.5 s that a node must wait at 1 % | First 216 s of the cycle |
| Haxhibeqiri et al. [10] | All slots of one node until its next synchronization | Clock accuracy or a period that the node asks for | Synchronization requests |
| Liu et al. [21] | All slots of one node until a new allocation | Not limited | Access requests in one reserved slot |
| Low-Power Wireless Bus [65], IEEE 802.15.4 with several hops | One round. The next one follows after 1 to 30 s in the prototype. | Computed for each round from the reported periods and the slots of one schedule packet | Contention slot, and requests in data packets |
| LoRaMesher [66], a LoRa mesh | One superframe | Computed from the transmit time of the manager and a duty-cycle target | Not checked |
| DynaMO [67], IEEE 802.15.4 DSME | A multisuperframe | Changed at run time with the size of the network | Contention period |
| DSME-LoRa [39] | One slot in every multisuperframe, agreed by request, response and notify | No limit found in the text | Contention period |
| J. Li [51] | Not stated in the abstract | Not checked | Slots that nobody owns |
| Power-line beacon [48] | The current and later beacon periods, number given in the beacon | Chosen by the coordinator, rule not looked up | CSMA in a region that the beacon allocates |
| This work | 2 to 32 frames, 15 to 240 s | Airtime left at the Gateway and announced samples | Free end of each frame, SF9 |

**Table 1.** Earlier designs, and how long one control packet is valid.

## 3. LoRa technology and related work

### The LoRa link

A LoRa symbol of spreading factor $`s`$ carries $`s`$ bits and lasts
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
after a configured number of packets. This is the closest work to our SF rule. Piyare
et al. [15] give each node a second, short-range wake-up receiver, which a cluster head triggers. The
gateway asks for the data of one node or of a cluster, and the nodes of a cluster send
in the order of their numbers. Prapas et al. [30] extend this in a simulation: a node
without data says so, and the nodes after it send one slot earlier. This is the
closest single-radio work to our use of demand. Zhong and Nie [16] confirm each uplink of eight
nodes with one SX1278, and Bine and Aylon [17] compare a gateway with one SX1262 to
one with two channels and lose 15 to 20 % of the packets of 20 devices without a
schedule, although the nodes sense the channel first. None of these designs ranks the nodes by the age of their data or knows the
demand before the frame starts.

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

**Schedules for more than one frame.** To compute the time between two schedules from the demand is known from the
Low-Power Wireless Bus [65]. Each node reports the period and the start time of its packets, in a contention slot or with its data. The host adds the rates
and sets the period of the rounds so that every round uses all slots that one schedule packet can hold, within 1 to 30 s in the prototype. The goal is
a low radio duty cycle of battery nodes, and the sync of the nodes sets the longest period. In our case the transmit-time limit of the Gateway sets
the shortest span, and the length of the Beacon grows with the table. LoRaMesher [66] stretches a superframe until the transmit time of its manager meets a duty-cycle target,
without the remaining airtime or the times of samples. DynaMO [67] adapts the multisuperframe of DSME to the size of the network.

A control packet that is valid for several periods is an old idea. In DSME, a mode of IEEE 802.15.4, a beacon interval holds several
superframes with a contention period and guaranteed slots. Álamos et al. [39] ran it over
LoRa, after a first study [12]. In a power-line network the beacon holds a persistent schedule and the number
of later beacon periods for which it is valid, so that a station can miss a beacon and
still know its slots [48]. Zorbas [42] names the distribution of the schedule as the critical problem of
time-slotted LoRa under a duty cycle. Haxhibeqiri et al. [10] come closest for LoRa. A
node states its traffic period, and one reply assigns all its slots until the next
synchronization, packed in a Bloom filter because the list would be too long. In their
simulation a reply of 28 B serves a node with a period of 10 min for one day. The reason is
the same as ours, the duty cycle of the gateway. Their schedule is computed once for each
node and request. Ours is computed for the whole network before each Beacon and uses the
newest announcement of each Client.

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
changed. Ours ends with the span, so a lost Beacon cannot leave a Client with an old slot. The new
question is when a repeat is worth its bits: only when the limit of the Gateway leaves too
few Beacons ([Section 9](#rq3-parts)).

**Reserved slots and open access.** The combination of both on a LoRa gateway built from single-channel modules is known as well. Nico [40] divides a cycle of 240 s into 216 s in which every node
may send and 12 slots for nodes that asked for one. A reservation is valid for at most 15
cycles. RT-LoRa [41] has a contention period with slotted ALOHA, a contention-free period
and a window for the group acknowledgment, as described in [8]. J. Li [51] combines slotted
ALOHA and TDMA on LoRaWAN: nodes with burst data compete for slots that are not allocated.
A patent application describes a LoRaWAN beacon that tells the nodes when the channel
changes between scheduled and random access [49]. Outside LoRa, packet reservation multiple
access lets a periodic terminal keep a slot that it won by contention [44]. Satellite
networks serve requests first and give the free slots to the other terminals in turn [43],
and cable networks announce grants, a contention region and the acknowledgment of requests
in one packet [50]. The open part of our frame adds nothing to these ideas.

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

**Other scheduled LoRa.** TS-LoRa [9] computes slots from addresses and acknowledges a
frame with one packet. Its test used one-channel gateways. FREE [11] plans SFs and slots for bulk uploads and acknowledges them
with a bitmap. LoRaHART [8] schedules known periodic traffic with a multicast
bitmap and repeats at the next SF. RTPL [26] uses earliest deadline first. ATS-LoRa
[19] adapts the frame size to an airtime rule. LA-EXP [18] serves the group with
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
rates from visits are known from web crawling [24]. Over LoRa, Yavascan et al.
[22] adapt threshold ALOHA to a duty limit. Metin et al. [25] built this scheme and
measured fresher data when the gateway sends no feedback ([Section
10](#10-discussion)). Our index is a heuristic of this family. We do not claim that it
is optimal.

**Order of the queue.** To send the newest sample first is a known optimum. Bedewy, Sun and
Shroff [45] prove that this order minimizes the age for independent exponential service
times and any size of the buffer, if a newer packet may interrupt an older one. With an
infinite buffer it also delivers as many packets as any other order. Costa et al. [52]
analyze a source that discards older samples, and WiFresh [6] uses the order in a real
network. Our Client sends the newest record first and older ones in free places. The
proofs do not cover a transmit-time limit or an acknowledgment that comes frames later.

**Feedback under a transmit-time limit.** Badia and Munari [46] study one source that gets
samples at random times and may send only in a small share of the time. In a second paper
[47] they ask when feedback is worth its cost, which the sensor pays with fewer
transmissions. Feedback then helps on poor links and at a small cost. At a duty cycle of
1 % and a feedback that costs as much as a transmission, the age almost doubled on good
links. Hegde et al. [53] extend this to up to 50 nodes that contend for one channel. A fixed
schedule without feedback was better at light load, and feedback became useful with
congestion. Munari [58] shows for slotted ALOHA without feedback that a repeat of an old
sample lowers the age when new samples are rare and packets are also lost on the channel. With collisions as the only loss, repeats never help. Zhu et al. [54] optimize access without
feedback and note that their comparison with feedback protocols leaves out the channel time of the feedback. Over
LoRa, Metin et al. [25] built threshold ALOHA under a duty limit and measured fresher data
without feedback. In the texts that we read, of [25] only the abstract, we found no transmit limit of the gateway itself and
no packet that carries the grants and acknowledgments of all nodes. Hegde et al. show a fully coordinated schedule as a benchmark, but only
for feedback without cost. These points decide the comparison in this report.

**Industrial use.** Haxhibeqiri et al. [23] measured LoRa coverage in an
industrial hall. Tamang et al. [27] ran LoRaWAN in a university building with
machinery. In one test one of eight nodes lost 3.66 % of its uplinks because the gateway was transmitting. This is the
half-duplex cost that a schedule avoids. Todoli-Ferrandis et al. [28] study
industrial polling over LoRaWAN.

## 4. System model

### Network and frame

One Gateway serves $`N\le128`$ registered Clients on one channel. Time is divided into frames of
$`T_{\mathrm{f}}=7.5`$ s, numbered $`k`$ within a Gateway session. A *span* is the
$`F`$ frames from one Beacon to the next, $`2\le F\le32`$, so 15 to 240 s.

![One Gateway with one radio, up to 128 Clients, and two packet types](figures/adaptive-architecture.svg)

**Figure 1.** Structure of the network.

Only two packets exist. Figure 2 shows their fields.

![Fields of the Beacon and of the DATA packet](figures/adaptive-packets.svg)

**Figure 2.** The packets of wire v9.

The Beacon goes out at SF9. Its table has $`n\le64`$ entries. An entry costs 9 bits, 7 for the Client and 2 for the SF, and
one bit in a list that gives its first frame. It stands for one slot, or it *repeats*: then it gives a slot in every
$`\kappa`$-th frame until the span ends, and 5 more bits hold $`\kappa`$. So a Client that reports every minute can have
four slots of a span of 240 s for the price of one entry. A span has up to 128 table slots. The Beacon also acknowledges the span before: one bit for each of its
$`m`$ table slots and 8 bits for each of the $`o\le31`$ packets received in open slots. $`e`$ echoes
of 9 B confirm Clients that have just started ([Section
7](#7-delivery-and-security)). With $`R`$ repeating entries its size in bytes is

```math
B=108+\left\lceil\frac{43+F+10n+[R>0]\,(n+5R)+m+8o+32\,[o>0]}{8}\right\rceil+9e\le237 .\qquad(1)
```

A DATA packet with $`\ell_{\mathrm{p}}`$ bytes of payload has $`49+\ell_{\mathrm{p}}`$ bytes. It is sent in the
slot and at the SF that the Beacon gave, SF7 to SF10. Slots $`\mathcal{S}_f`$ are allowed in frame
$`f`$ of the span when they fit together with the two reserved open slots:

```math
T_{\mathrm{B}}\,[f=0]+\sum_{i\in\mathcal{S}_f}\tau_i+2\tau_{\mathrm{R}}+T_0\le T_{\mathrm{f}},
\qquad \tau_i=T_{\mathrm{D}}(s_i,\ell_{\mathrm{p}})+188\ \mathrm{ms}.\qquad(2)
```

$`T_{\mathrm{B}}=T_{\mathrm{air}}(B,9)`$ and
$`T_{\mathrm{D}}(s,\ell_{\mathrm{p}})=T_{\mathrm{air}}(49+\ell_{\mathrm{p}},s)`$ are the airtimes of the two packets at
$`B_{\mathrm{w}}=125`$ kHz ([Section 3](#the-lora-link)). Of the 188 ms, 140 ms
cover the launch window, decryption, the hand-over to the application and the change
of the radio settings, and 48 ms the clocks: a slot can be 240 s after the Beacon. The assumed clock error is 100 ppm.
$`\tau_{\mathrm{R}}`$ is a slot at SF9 with 168 ms more, because a Client that missed the present
Beacon counts from an older one, up to 480 s ago, and does not know the launch time of the new one. $`T_0=1020`$ ms holds the 60 ms launch window of the Beacon, 340 ms for the
Clients to check the signature, 400 ms at the end and 220 ms to sign the next Beacon. The
time budgets are taken from the firmware and are NOT MEASURED on a board.

![The span of one Beacon without a limit and at 1 %, to scale](figures/adaptive-frame.svg)

**Figure 3.** The span of one Beacon to scale, without a transmit-time limit and at 1 %, with the open part of each frame.

**Open part.** The time of a frame that the table leaves free is divided into slots at SF9 that
belong to nobody. A Client with a sample and without a slot of its own later in the span picks one at random. Two
Clients in one slot are lost. The table never takes the last two slots of a frame. A Client that missed the Beacon
does not know the table and uses only these two, and only after a span of more than two frames.

A lost packet is known only at the next Beacon. The Client keeps the record
until a Beacon acknowledges it, and sends it at most once between two Beacons that it hears.

### Capacity

Table 2 follows from (1) and (2) with 32 B of payload (`ANALYTICAL`,
[`model_span_frame.py`](../../tools/model_span_frame.py)).

| | SF7 | SF8 | SF9 | SF10 |
|---|---:|---:|---:|---:|
| DATA airtime, ms | 143.6 | 256.5 | 472.1 | 862.2 |
| Slot, ms | 331.6 | 444.5 | 660.1 | 1,050.2 |
| Table slots in the first frame of a span | 11 | 8 | 5 | 3 |
| Table slots in each later frame | 14 | 10 | 7 | 4 |

**Table 2.** Slots in a frame, after a Beacon of 237 B.

Without a transmit-time limit a span of two frames has room for 25, 18, 12 or 7 table slots in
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

For a periodic source whose samples all arrive after a mean delay $`\theta_i`$, the
age is

```math
J_i=\tfrac12+\theta_i/T_i .\qquad(5)
```

In this steady state no schedule can bring the age below 0.5. In the study the age also
starts from zero at power-on, so a mean over short periods with power can be lower.
An improvement
factor close to this floor says little, so the tables give the ages as well.

## 5. Adaptive schedule

Algorithm 1 runs in the Gateway before each Beacon. [Source of the
algorithms](figures/adaptive-algorithm.tex)

<img src="figures/adaptive-algorithm-gateway.png" alt="Algorithm 1. Choose the span and its table under the transmit-time limit, send the Beacon and learn from each slot." width="620">

| Symbol | Meaning |
|---|---|
| $`k`$, $`f`$ | Frame number, and offset of a frame in the span. |
| $`F`$, $`G`$ | Frames of the span, and frames to the next Beacon. $`G>F`$ if a pause follows. |
| $`S`$, $`\kappa_i`$ | Slots for known samples in a table, and distance in frames of the slots of a repeating entry. |
| $`\mathit{rep}`$, $`c`$ | Entries may repeat, and size of the largest affordable table. |
| $`\eta_i`$, $`c_i`$ | Frame in which the next sample of Client $`i`$ is due, as announced, and its period in whole frames. |
| $`p_i`$, $`w_i`$ | Frame of the last poll, and sent Beacons since then. |
| $`\hat\lambda_i`$, $`q_i`$ | Learned samples per frame, and probability that a sample waits. |
| $`d_i`$ | Share of answered polls (moving average, weight 1/8). A poll without an answer counts only if a sample was due. |
| $`A_i`$, $`z_i`$ | Frames since the Gateway received the last accepted sample, and estimated age in frames of the waiting sample. |
| $`W=16`$ | Beacons that a Client may wait before it comes first. |
| $`s_i`$, $`\mathcal{E}`$ | SF of the next slot, tag echoes. |

### Length of the span

Under a transmit-time limit the Gateway earns airtime at a constant rate. A Beacon of airtime
$`T_{\mathrm{B}}`$ is affordable once in

```math
\Delta k(T_{\mathrm{B}})=\left\lceil\frac{T_{\mathrm{B}}\,T_{\mathrm{win}}}{(L-b)\,T_{\mathrm{f}}}\right\rceil\qquad(6)
```

frames. $`L`$ is the allowed airtime in the window $`T_{\mathrm{win}}`$, 36 s in one hour at 1 %, and
$`b`$ is the burst of the airtime account ([Section 6](#airtime-account)). The Gateway decides in two steps.

1. It tries $`F=2,3,\dots,16,18,\dots,32`$. For each $`F`$ it places the Clients with a known need in the frames, as
   many as the largest affordable Beacon can hold. The first $`F`$ that serves them all ends the search. If it has at most 8 frames, one
   minute, it is taken. Without a limit this is $`F=2`$ in most cases, one Beacon in 15 s.
2. If no span serves them all, it also builds tables in which each Client with a known period repeats, with
   $`\kappa_i`$ equal to the period rounded up to whole frames, or to the spacing that the limit of the Client needs if that is longer.
   A table of at most 8 frames that serves them all is taken as in step 1.
   Otherwise the Gateway takes from all tables that it built the one with the largest

```math
V=\frac{S}{G^{2}} .\qquad(7)
```

For $`F=32`$ it also tries a longer Beacon with a pause after the span, $`G>F`$. It can win below about 0.6 %.

The reason for (7): in overload a Client waits for its turn in proportion to $`G/S`$, and everything that goes wrong costs time in
proportion to $`G`$. That is a lost Beacon, a lost DATA packet or a sample that nobody announced. The product of the two is $`G^2/S`$. The reason against short spans is that
a Beacon has a fixed part of about 0.6 s at SF9, which is paid again for each span. Up to one minute this reason is the stronger one:
a table that leaves samples out has more Beacons and less time for DATA, and the queue grows. With a longer span a loss costs more than a few samples that wait for the next Beacon. Repeats are the second choice because their slots
are blind: the Gateway cannot react to a loss before the span ends. The square was compared with other powers on development seeds and has no parameter to tune.

### Who gets a slot

A periodic Client writes into each DATA packet how many frames remain until its
next sample is ready. One byte is enough: 1 means that the sample is ready before
the next frame, 255 means at least 255 frames, and 0 means unknown. The distance
of two announcements and the number of records between them give the period. This is more exact than the
times of reception, which carry the delay of the slot. The rate of a Client that cannot announce is learned from its record
numbers and the times of reception, so lost records count as well. One more bit says that older records wait.

The Gateway fills the span in this order. A Client that does not fit is skipped and the next one is tried.

1. Clients that have waited more than $`W`$ Beacons, the longest wait first, one slot each, in all frames of the span.
2. Frame by frame, probes of silent Clients that are due, and announced samples that are ready before the frame. A Client with a short
   period gets several slots in a span, one for each sample, by several entries or by one that repeats. A Client is silent after two unanswered polls and two
   samples that should have come. It gets a slot when the time since its last poll
   reaches 15 % of its silence, so the probes become rare while it is off and are
   frequent after a short loss.
3. Clients without an announcement, by the index (8), each once. They do not make the span longer.
4. Clients with older records, in turn, in each frame with room.
5. Silent Clients whose probe is not due, in places that would stay empty.

Within group 2, and for all of group 3, the order is given by the index

```math
I_i=\sqrt{\hat\lambda_i}\,q_i\,d_i\,(A_i^2-z_i^2).\qquad(8)
```

For a further slot in the same span the factor $`A_i^2-z_i^2`$ is left out.
For announced samples $`q_i\in\{0,1\}`$. Otherwise the Gateway assumes random reports at the
learned rate, $`q_i=1-e^{-\hat\lambda_i(k-p_i)}`$. The index follows the Max-Weight idea [2], with the age after the poll as in [3]: the squared
age before minus the squared age after the poll, times the probability of success. WiFresh [6] polls the source with the largest
$`\hat p_i(\hat\Delta_i-\hat H_i)^2`$ from estimated values, and the policy of Liu et al. [37] multiplies
the probability of success by an expected drop of the age. The square root of the rate is a compromise that was chosen on
development seeds. The index matters only where a choice has to be made: with announced samples and room for
all of them, any order that serves requests by their time gives the same age, as in the satellite protocol CFDAMA [43] ([Section 9](#rq3-parts)).

![Example of the slots of one span with eight Clients](figures/adaptive-slots.svg)

**Figure 4.** Example of a span with announced samples, a silent Client and open slots, and the same span in
Rotation Mode, which lists each Client once in registry order. Rotation Mode is the reference for the selection.

### Open slots

The Client uses the open part when it has a sample and the table gives it no slot in the rest of the span. It
waits a random number of frames below $`2^{\min(j,3)}`$ after $`j`$ spans with unacknowledged attempts and then picks one of the open slots of the frame at
random. After a missed Beacon it does not wait and picks one of the two reserved slots, for up to 480 s after the last Beacon that it heard. This needs a
confirmed boot and a last span of more than two frames. Otherwise it waits for the next Beacon. A Client cannot tell a pause from a missed Beacon, and such a packet is lost in a pause.
One rule limits all of this: a record goes out at most once between two Beacons that the Client hears. The first 31 packets received in open slots of a span are acknowledged. Later ones are
delivered, and the Client repeats them because it does not know.

### Data rate

The Gateway chooses the SF of every table slot with Algorithm 3.

<img src="figures/adaptive-algorithm-adr.png" alt="Algorithm 3. Smooth the SNR, correct the thresholds from unanswered polls and choose the lowest SF that the corrected SNR allows." width="620">

$`\bar y_i`$ is the mean SNR of received DATA with weight $`\alpha=0.25`$,
$`\Gamma_\sigma`$ the assumed threshold of SF $`\sigma`$ (−7.5, −10, −12.5 and
−15 dB for SF7 to SF10), $`h=1.5`$ dB a margin before a lower SF, and $`b_i`$ the
correction, limited by $`b_{\min}=-1`$ dB and $`b_{\max}=8`$ dB. Each received packet lowers
$`b_i`$ by $`\delta^{-}=0.05`$ dB. Unanswered polls
raise it when a sample was due and the next DATA has the same boot number.
That number rules out a reboot. Either the Beacon or the DATA may have
been lost. An empty slot that was given for older records does not count.

The steps set a target for the rate of unanswered due polls, as in outer-loop link
adaptation [38] and power control [20]. In the idealized balance without clipping or long runs, with miss probability $`\epsilon`$ the correction stands still when
$`\epsilon\delta^{+}=(1-\epsilon)\delta^{-}`$. In a full table
$`\delta^{+}=0.1`$ dB gives $`\epsilon=1/3`$, because one SF more costs about 1.8
times the airtime and would take slots from others. In a table that served every known sample and every Client without one, and in every span longer than two frames, $`\delta^{+}=0.45`$ dB gives $`\epsilon=0.1`$: there
a lost packet waits for the next Beacon, which costs more than the airtime of the next SF. For the same reason
answers lower the thresholds by at most 1 dB. A run
of more than two counts as two, so an outage moves the thresholds little and a Client
whose link weakens for good still leaves a too low SF. During the
outage the SF rises by one step for every two misses, and every third probe of a
silent Client uses SF10.

## 6. Analysis

Sizes and times are `ANALYTICAL`, ages are `MODEL`. Nothing was measured.

### Definitions

| Symbol | Meaning |
|---|---|
| $`T_{\mathrm f}=7.5`$ s, $`F`$ | Frame, and frames in a span, 2 to 32. Spans run from Beacon to Beacon. |
| $`n,\ m`$ | Entries of the table, at most 64, and table slots acknowledged, at most 128 |
| $`o,\ e`$ | Open receptions acknowledged (at most 31), echoes for new boots (at most 6) |
| $`L,\ T_{\mathrm{win}}`$ | Airtime allowed in a window, 36 s in 3,600 s at 1 % |
| $`\sigma,\ b`$ | Watchdog reserve of 2 s; longest packet of the role $`+\,\sigma`$ |
| $`r=(L-b)/T_{\mathrm{win}}`$ | Rate of the account: Gateway 0.912 %, Client 0.920 % |
| $`\tau_s`$ | Airtime of DATA with 32 B of payload at SF $`s`$ |

### Airtime account

The duty cycle of the European rules is a share of an observation time, one hour if nothing else is
stated [55]. A device that forgets its transmissions in a reset can exceed it. LoRaWAN counts its limit for
join requests from the last power-up or reset [56], and wire v8 stayed silent for one hour after each reset.

The account is a token bucket with rate $`r\le1`$ and depth $`b`$. It is empty after a reset, and each packet is charged in full at its start.

**Proposition 1 (exact).** The airtime in any window $`T_{\mathrm{win}}`$ is at most $`L`$, for any number of resets.

*Proof.* Let the window start at $`t`$, and let a packet of length $`a`$, started at $`u<t`$, still run. After its charge the bucket held at most $`b-a`$, so at $`t`$ it holds at most $`b-a+r(t-u)`$. A reset only lowers the level. The packets that start in the window therefore use at most $`b-a+r(t-u)+rT_{\mathrm{win}}`$. The running packet adds $`a-(t-u)`$. The sum is $`b+rT_{\mathrm{win}}-(1-r)(t-u)\le L`$. Without a running packet it is at most $`b+rT_{\mathrm{win}}=L`$. ∎

A Client can send 233 s (SF7) to 311 s (SF10) after power-on, where wire v8 stays silent for an hour. *Limits:* one bucket for each transmitter and band, and a clock that is not fast, or a margin in $`r`$. A charge that comes $`x`$ seconds before the start adds up to $`rx`$ to the bound.

### Length of a span

The Gateway earns $`rT_{\mathrm f}=68.4`$ ms of airtime in a frame, so a Beacon of airtime $`T_{\mathrm B}`$ needs a span with $`T_{\mathrm B}\le rT_{\mathrm f}F`$. Let $`\lambda`$ be the slots wanted in a frame.

**Proposition 2 (bound).** Without repeats, with $`m=n`$, $`o=e=0`$ and times in ms,

```math
603.4+\beta n+\gamma F\le T_{\mathrm B}\le 625.7+\beta n+\gamma F,\qquad \beta=6.258,\ \gamma=0.569,
```

and the shortest span that carries $`\lambda`$ slots in each frame, if one exists with $`n\le64`$ and $`F\le32`$, satisfies

```math
\left\lceil\frac{603.4}{68.4-\gamma-\beta\lambda}\right\rceil\le F^*(\lambda)\le\left\lceil\frac{625.7+\beta}{68.4-\gamma-\beta\lambda}\right\rceil .
```

*Proof.* At SF9, 36 bits take 20.48 ms. An entry with one slot costs 11 bits (9 for the entry, 1 in the frame list, 1 for its later acknowledgment) and a frame 1 bit. Rounding to bytes and symbol blocks gives the two constants, the extremes over all sizes up to 237 B. Insert $`\lambda F\le n<\lambda F+1`$ into $`T_{\mathrm B}\le rT_{\mathrm f}F`$ and solve for $`F`$. ∎

At 1 % the exact $`F^*`$ is 10 frames for 1 to 2 slots in 15 s, 12 for 4, 13 for 6 and 15 for 8.

An entry with $`j`$ slots costs $`16+j`$ bits instead of $`11j`$, but in a table with a repeat every other entry costs one bit more. With $`j=2`$ repeats pay if they are more than a fifth of the entries. The table shows the most slots in 15 s that a Beacon can announce if every entry has $`j`$ slots, $`o=e=0`$, with the entries and the frames that reach it.

| Limit | $`j=1`$ | $`j=2`$ | $`j=4`$ |
|---|---:|---:|---:|
| 0.5 % | 3.6 (57, 32 frames) | 4.4 (35, 32) | 7.8 (31, 32) |
| 0.7 % | 5.5 (61, 22) | 8.2 (53, 26) | 11.6 (32, 22) |
| 1 % | 8.5 (64, 15) | 11.8 (53, 18) | 17.1 (32, 15) |

More slots for each entry help little: the Client's own limit allows a slot at SF7 only every 5, 4 or 3 frames at the three limits. The most is 8.4 with $`j=6`$ at 0.5 %, and 12.0 and 17.9 with $`j=5`$ at 0.7 and 1 %.

Wire v8 announced 4.57 slots in 15 s at 1 % with the same account. Feedback takes a part of the Beacon: an open acknowledgment costs 4.55 ms and an echo 40.96 ms, as much as 6.5 entries. At 1 % a Beacon in 16 frames has 54 entries with $`o=16`$, $`e=1`$, 43 with $`o=31`$, $`e=1`$, and 10 with $`o=31`$, $`e=6`$.

If each Beacon is lost independently with probability $`\varepsilon`$, a sample at a uniform time waits longer by $`\varepsilon T_{\mathrm f}F(1+\varepsilon)/(2(1-\varepsilon))`$ in the mean: half a span, then a geometric number of spans (5.7 s for $`\varepsilon=0.11`$, $`F=11`$). This rises with $`F`$, so of two spans that serve every due sample the shorter one has the shorter wait after a lost Beacon. *Limits:* the table must also fit the frames in time, and the mean wait ignores the reserved slots.

### Bound on the wait

The *wait* of a Client counts the Beacons since the last one that gave it a slot or in whose span the Gateway received it in an open slot. *Group 1* holds the Clients that waited more than $`W=16`$ Beacons. Four facts of the rule are used. (a) Group 1 is placed before any other Client, the longest wait first, one slot each, in all frames of the span. (b) A member is left out only if no frame has room for it, the table is full, or its own spacing has not ended. (c) While group 1 is not empty a Beacon has at most one echo. (d) Two slots of a Client at SF10 with 32 B need a spacing of at most 28 frames at 0.5 % and 13 at 1 %, and $`2W+1=33`$.

Let $`c(F)`$ be the entries that a Beacon for $`F`$ frames can hold, $`t(F)`$ the slots at SF10 that fit into the frames, and $`g(F)`$ the frames to the next Beacon. Let $`C`$ be the smallest $`\min(c,t)`$ over all feedback sizes and all $`F`$ that the Gateway can choose while it leaves a member of group 1 out.

**Proposition 3 (exact, given (a) to (d)).** Each of $`N`$ registered Clients gets a slot, or is received in an open slot, within $`X=W+\lceil N/C\rceil`$ sent Beacons, for any losses, announcements and SF choices.

*Proof.* A Client enters group 1 at its $`(W+1)`$-th Beacon. Its last slot or open reception is then at least $`2W+1`$ frames old, so by (d) its spacing has ended. The same holds for every member. Who enters later has a shorter wait and stays behind, and who gets a slot or is received leaves. So at most $`N-1`$ Clients are ahead, and by (a) and (b) each Beacon serves the first $`C`$ or all. The Client is served at Beacon $`W+\lceil N/C\rceil`$ at the latest, unless it was received in an open slot before. ∎

$`C`$ is found by calculation. If the table is full before the frames are ($`c\le t`$), it holds only members of group 1, so $`S=c(F)`$. The Gateway takes it only if (7) is not larger for another span, and there group 1 alone gives at least $`\min(c(F)+1,c(F'),t(F'))/g(F')^2`$. This excludes the short spans with very few entries. The table is for a Beacon with one echo. Without an echo only $`C`$ at 1 % changes: it is 5 when exactly six Clients wait and at least 6 when more wait. The sixth is then served by the next Beacon, and $`X`$ stays 38.

| 128 Clients, 32 B | $`C`$ | $`X`$ | Longest wait of the search, Beacons and minutes |
|---|---:|---:|---:|
| 0.5 % | 6 | 38 | 18, 81 min |
| 0.7 % | 4 | 48 | 18, 55 min |
| 1 % | 6 | 38 | 18, 38 min |
| 2 % | 3 | 59 | 19, 17 min |
| No limit | 7 | 35 | 26, 8 min |

The last column is a search. The table code of the firmware built 72,000 tables from hostile states at six limits, with up to 127 idle or silent Clients while others always looked more valuable. No wait was longer than the bound. At 0.5 to 1 % the search left a member of group 1 out in at most 2 of 4,000 Beacons, so it says little about how tight $`X`$ is. *Limits:* the bound covers slots, not deliveries, and a Client that is received in open slots again and again can stay without a slot for longer. It counts Beacons. Two Beacons are at most 32 frames apart at 1 % and 38 at 0.5 %.

### Lower bound on the age

A *schedule* is any causal rule for who sends when and at which SF. It may know all sample times, power times, blockages and link margins, the fading of the present 15 s and the result of each past packet. It does not know whether a packet will arrive.

- **A1.** A Client sends at most one packet in a frame.
- **A2.** A packet arrives with probability at most $`p_s(M+Z)`$, the reception curve of the model at the link margin $`M`$. $`Z`$ is standard normal, drawn for each Client and 15 s. Given $`Z`$, packets are independent.
- **A3.** Under a limit each Client keeps the airtime account above.

**Proposition 4 (bound).** For given sample, power and blockage times, every schedule with A1 to A3 and all prices $`\mu_i\ge0`$,

```math
E[J]\ge\frac1N\sum_{i=1}^{N}\frac{V_i(\mu_i)-\mu_iB_i}{\lvert\mathcal T_i\rvert}.
```

$`J`$ is the age (4) and $`\mathcal T_i`$ the measured time with power. $`B_i`$ is the most airtime that the account allows in it. $`V_i(\mu)`$ is the smallest mean of (age integral)$`/T_i+\mu\,\cdot`$ (airtime) for Client $`i`$ alone.

*Proof.* (1) Drop the Gateway: no Beacon, no collision, each result known at once. This only adds schedules. (2) No condition now joins two Clients, and nothing known about the others helps to predict the fading of Client $`i`$. The smallest sum is therefore the sum of the smallest values. (3) The airtime of Client $`i`$ is at most $`B_i`$ on each path: after power-on it is at most $`r`$ times the elapsed time, less $`\sigma`$. If the power came on before the measured time, the level at its start, at most $`b`$, is added. For $`\mu_i\ge0`$ the age integral is thus at least its value plus $`\mu_i`$ (airtime $`-B_i`$). Take the mean. (4) The state of one Client is its newest delivered sample. Within a frame it is best to send as soon as the chosen sample exists, since $`p`$ and the price do not depend on the time inside a frame. Backward induction over the frames, with $`Z`$ shared by two frames, gives $`V_i`$. The program takes the mean over $`Z`$ with 10 Gauss-Hermite nodes. ∎

| Clients, limit | Every packet received | **Bound** | Greedy, no Gateway | Adaptive | Calendar | Better ALOHA |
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

Geometric means over seeds 1 to 5, in brackets the ratio to the bound. "Better ALOHA" is the younger of the two forms. [Rows](../../logs/test/iteration-090-wire-v9-bound.csv) · [program](../../tools/experiments/bounds/README.md)

The bound is hardly above the floor 0.5 of (5) with permanent power. Blockage adds 0.23, which no schedule can recover. "Greedy" knows each result at once, has no collisions and no Gateway limit. It stays within 2 % of the bound at 1 % and more, so the bound is nearly tight for a network without a Gateway. At 0.5 % the limit of the Clients opens a gap of up to 10 % between the two. With periodic samples and permanent power the adaptive schedule is 5 to 10 % above the bound at 1 % or more, 7 to 15 % with the three changes, and up to 44 % at 0.5 %, where the Gateway cannot pay for enough slots.

*Limits:* the limit on the Gateway does not enter, since ALOHA needs no Beacon. How much of the gap a real Gateway could close is unknown. The values need the fading and seeds of the model. No arm was below the bound in 325 runs; the smallest ratio was 1.02.

### Reserved open slots

A Client that missed the Beacon may use only the last two open slots of a frame, and only if its last span was longer than two frames.

**Proposition 5 (exact for Poisson contenders).** Let the Clients that missed the Beacon and send a sample in a frame be Poisson with mean $`\varepsilon\lambda`$ in a frame, where $`\lambda`$ is now the number of samples in a frame. Let $`h`$ Clients that heard it choose uniformly among all $`s`$ open slots. Without capture a Client that missed the Beacon succeeds with probability

```math
q\,e^{-\varepsilon\lambda/2}(1-1/s)^h ,
```

where $`q`$ is the probability that a packet without collision arrives.

*Proof.* Each of the $`K`$ other Clients that missed the Beacon avoids the slot with probability 1/2, and $`E[2^{-K}]=e^{-\varepsilon\lambda/2}`$. Each of the $`h`$ avoids it with probability $`1-1/s`$. ∎

| Clients ($`\lambda`$), $`q=0.97`$, $`h=0`$ | $`\varepsilon=0.03`$ | 0.11 | 0.35 | 1 |
|---|---:|---:|---:|---:|
| 16 (0.51) | 0.963 | 0.943 | 0.888 | 0.753 |
| 64 (2.03) | 0.941 | 0.868 | 0.680 | 0.352 |
| 128 (4.05) | 0.913 | 0.776 | 0.477 | 0.128 |

Two slots carry independent losses, but not a Beacon that all 128 Clients lost. With $`s=8`$ and $`h=2`$ each value falls by 23 %. *Limits:* repeats are not counted. A Beacon acknowledges 31 open receptions; with a Poisson mean of 24 in a span 0.8 % get no acknowledgment, with 31 it is 7 %.

### Announced samples

In frame $`k`$ a Client announces $`g`$, the time $`\rho`$ from the start of the frame to its next sample in frames, rounded up. $`\rho<T+T_{\mathrm f}`$, since the sample before can be taken in the same frame. The Gateway expects the $`j`$-th sample after that one in frame $`k+g+jc`$, where $`c`$ is the learned period in whole frames. The clock error is at most $`\delta=10^{-4}`$.

**Proposition 6.** (i) *(bound)* After $`j`$ lost packets the predicted frame is wrong by less than $`1+j\lvert c-T/T_{\mathrm f}\rvert+(jT+\rho)\delta/T_{\mathrm f}`$. (ii) *(exact)* If $`c=T/T_{\mathrm f}`$, the phase is uniform and the clock is off by $`\delta`$, the prediction is wrong with probability $`(jT+\rho)\delta/T_{\mathrm f}`$ while this is below 1, and then by one frame. (iii) *(exact without clock error)* The learned $`c`$ is $`\lfloor T/T_{\mathrm f}\rfloor`$ or $`\lceil T/T_{\mathrm f}\rceil`$, so it is right for each period that is a multiple of 7.5 s.

*Proof.* (i) Before rounding the two times differ by at most the last two terms, and $`\lvert\lceil x\rceil-\lceil y\rceil\rvert<\lvert x-y\rvert+1`$. (ii) The rounded value changes only if a frame edge lies in an interval of length $`(jT+\rho)\delta`$. (iii) Two announcements that are $`m`$ samples apart name frames $`D`$ apart, and $`D`$ is $`mx`$ rounded down or up, with $`x=T/T_{\mathrm f}`$. So $`D/m`$ lies between $`\lfloor x\rfloor`$ and $`\lceil x\rceil`$. The Gateway averages $`m/D`$ with positive weights and rounds the inverse, which stays between the same whole numbers. ∎

After 12 lost packets the share in (ii) is at most 1.05 % for $`T=60`$ s and 15.6 % for 900 s. *Limits:* an announcement reaches 254 frames, 31.75 min. For other periods the error can grow by up to one frame for each lost packet. A changing period is not covered.

### What is known from others

The account is a token bucket, and Proposition 1 is the bound of a $`(\sigma,\rho)`$ flow [57] with an empty start. Proposition 5 is slotted ALOHA in a frame. A price for each source is a standard relaxation. That the newest sample first minimizes the age is known from Bedewy et al. [45]. We claim only the bounds for this design and their values.

## 7. Delivery and security

<img src="figures/adaptive-algorithm-client.png" alt="Algorithm 2. Check the Beacon, read the acknowledgments, use the own slots or an open one, and send the newest record first." width="620">

A record stays in the queue of the Client until a Beacon acknowledges it. The
Gateway sets the bit only after its application has accepted the record or has
recognized a repeat. If the acknowledgment is lost, the Client sends the record
again and the Gateway discards the copy. A record can therefore be delivered
late but is not lost by the link, as long as the queue has room.

The Client sends its newest record first and then the oldest one that is not on its way. Several records can wait for one
Beacon, and each acknowledgment belongs to one attempt: a table slot, or the frame of an open one. The newest record
keeps the data young and the others complete the history.

The stock firmware keeps eight records in flash. It removes a record only after its acknowledgment, all acknowledged ones
in one write, and refuses a new sample while eight records wait. Without flash a Client keeps one record in RAM, and a
new sample replaces it. After an outage the number of the newest record is far ahead of the older ones, so the
Gateway keeps four windows of record numbers for each Client to recognize their repeats.

- **Beacon.** An ECDSA P-256 signature covers the generation, the session
  number, the header and the body. A Client accepts a Beacon only if its session
  is not older than one that it has confirmed, and if it fits the grid. The
  first Beacon after a start only sets the time reference.
- **DATA.** AES-128-CCM with a key derived from the Client key, the generation,
  the session and a boot number. Header, slot, SF and length are authenticated.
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
therefore trigger transmissions, which the pauses limit. [Threat
model](../en/THREAT_MODEL.md)

## 8. Experimental design

The [plan](../../tools/v9_study.py) varies the transmit-time limit and the number of Clients, because these two decide
how much feedback a Gateway can pay for. The plane has 16, 64 and 128 Clients at limits of 0.5, 0.7, 1, 2, 5 and 10 % and
without a limit, 21 cells. At eight of these cells seven single changes follow, 56 cells more. All results are `MODEL`.

- **Traffic.** 32 B in each record. A Client reports every 60 s with probability 0.2 and else every 900 s, with a random
  phase. It knows its next sampling time. It keeps only its newest record.
- **Links.** Each Client starts 3 dB above the threshold of SF7, SF8, SF9 or SF10 with probability 0.55, 0.25, 0.15 and
  0.05. A packet is decoded by a logistic curve around the threshold, with 1 dB of random fading that is new every 15 s, which is two frames. The curve is
  not fitted to measured links.
- **Limit.** The same share for the Gateway and for each Client, in every hour, with the account of
  [Section 6](#airtime-account) for all designs.
- **Changes.** Periods spread from 60 to 2,860 s, random (Poisson) samples, weak links (SF shares 0.15, 0.15, 0.25, 0.45),
  power for 4 h and no power for 4 h in groups for half of the Clients, links that drift by 1 dB per square root of an hour, 10 %
  more lost Beacons with 25 dB blockages of 15 min, and a queue of eight records.
- **Length.** 24 h, the first four are not counted.

| Design | Slots | SF | Acknowledgment |
|---|---|---|---|
| Adaptive | [Section 5](#5-adaptive-schedule), one setting for all cells | Algorithm 3 | One Beacon for the span |
| Calendar | Fixed for each Client, in proportion to a power of its report rate, from the first sync on, also without a Beacon | Known from the true link at the start, plus 0 to 3 steps | None, up to two blind repeats |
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
pays for joining, a changed SF or a lost Client. No design has a clock error in the model. Only the adaptive slots carry guard time for it.
The calendars and both forms of ALOHA have
their own best setting for each cell. The search runs every setting for 24 h: 27 or 36 for the calendar, 9 or 12 with equal slots,
120 for each form of ALOHA, and twice as many with a queue. It ranks all with 4 seeds, the best eight with 16 and the best three with 60. A real network would have
to know its cell beforehand. In ALOHA the stronger of two packets can survive. In an open slot of the adaptive schedule both are lost.

**Three runs.** The rule and the baselines were set with seeds up to 100. The hypotheses were written from a map with seeds 1 to 20 and
committed before a run with 40 unused seeds. Two faults that showed in the results figure led to a new run each, again with unused seeds.

| Run | Commit, seeds | What was found afterwards |
|---|---|---|
| [1](../../logs/test/iteration-090-wire-v9-first-hypotheses.csv) | `c68729b`, 9600 to 9639 | ALOHA was older at 0.7 % than at 0.5 %. The search for its settings had dropped the best ones, and it was up to 32 % too old in the plane ([ERR-229](../en/ERROR_LOG.md)). All baselines were tuned again. |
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

**Firmware and model.** Both compile the same code for packet sizes, slot tables, SF rule and airtime account. The rest
exists twice. So the complete firmware of a Gateway and all Clients also ran on virtual boards with their own clocks
(`HOST_SM`), in eleven scenarios with 8 to 128 Clients that the model ran as well. With four seeds of 3 h each, the mean ages agree within 0.5 % in eight scenarios, among them all four with 64 to 128 Clients. With 10 % Beacon loss, one record and 24 Clients the firmware is 2 % younger, and with 20 % Beacon loss it is 2 % younger with one record and 3 % older with the flash queue.
[Program](../../tools/compare_bench_model.py) · [ages](../../logs/test/iteration-090-bench-model.csv). This check found four faults of the firmware and one of the model, which
are repaired ([ADR-117](../en/DECISIONS.md)). Both use the same model of the channel, so the agreement says nothing about radio.

## 9. Results

![Age ratio of the adaptive schedule to four designs against the limit, for 16, 64 and 128 Clients](figures/adaptive-results.svg)

**Figure 5.** Age with the adaptive schedule divided by the age with another design. Below 1 the adaptive schedule has the younger data.

| Against, Clients | 0.5 % | 0.7 % | 1 % | 2 % | 5 % | 10 % | No limit |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Calendar, 16 | **1.02** | **1.01** | 1.00 | 0.99 | 0.98 | 0.98 | 0.98 |
| Calendar, 64 | **1.02** | 1.00 | 0.98 | 0.97 | 0.97 | 0.96 | 0.96 |
| Calendar, 128 | **1.15** | 0.95 | 0.92 | 0.91 | 0.90 | 0.90 | 0.90 |
| Calendar, equal slots, 16 | 1.01 | 1.01 | 1.00 | 0.99 | 0.98 | 0.98 | 0.98 |
| Calendar, equal slots, 64 | 0.98 | 0.95 | 0.91 | 0.90 | 0.90 | 0.90 | 0.89 |
| Calendar, equal slots, 128 | 1.08 | 0.88 | 0.83 | 0.81 | 0.81 | 0.81 | 0.81 |
| ALOHA, 16 | 0.93 | 0.96 | 0.98 | 0.96 | 0.97 | 0.98 | 0.98 |
| ALOHA, 64 | 0.79 | 0.82 | 0.81 | 0.79 | 0.78 | 0.78 | 0.78 |
| ALOHA, 128 | 0.78 | 0.65 | 0.62 | 0.60 | 0.60 | 0.60 | 0.60 |
| Slotted ALOHA, 16 | 0.92 | 0.95 | 0.97 | 0.96 | 0.97 | 0.97 | 0.96 |
| Slotted ALOHA, 64 | 0.77 | 0.81 | 0.81 | 0.80 | 0.78 | 0.78 | 0.78 |
| Slotted ALOHA, 128 | 0.75 | 0.67 | 0.66 | 0.64 | 0.63 | 0.63 | 0.63 |
| Wire v8, 16 | 0.60 | 0.67 | 0.73 | 0.87 | 0.93 | 0.99 | 0.98 |
| Wire v8, 64 | 0.56 | 0.63 | 0.71 | 0.81 | 0.90 | 0.97 | 0.97 |
| Wire v8, 128 | 0.20 | 0.33 | 0.56 | 0.70 | 0.90 | 0.97 | 0.97 |

**Table 5.** The same ratios, geometric means over 40 seeds. Bold, only in the first three rows: the calendar is younger, and the 95 % interval excludes 1.

### RQ2. When feedback pays

**Against the calendar.** The limit and the number of Clients decide:

| Clients | 0.5 % | 0.7 % | 1 % | 2 % | 5 % | 10 % | No limit |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 16 | 1.016 [1.009, 1.022] | 1.007 [1.003, 1.012] | 0.996 [0.992, 1.000] | 0.991 [0.986, 0.996] | 0.985 [0.980, 0.990] | 0.982 [0.977, 0.987] | 0.982 [0.977, 0.987] |
| 64 | 1.016 [1.011, 1.022] | 1.000 [0.997, 1.004] | 0.980 [0.976, 0.983] | 0.972 [0.968, 0.975] | 0.965 [0.962, 0.968] | 0.963 [0.960, 0.966] | 0.962 [0.959, 0.965] |
| 128 | 1.153 [1.130, 1.176] | 0.950 [0.947, 0.953] | 0.922 [0.920, 0.924] | 0.907 [0.904, 0.910] | 0.901 [0.898, 0.904] | 0.904 [0.901, 0.907] | 0.904 [0.901, 0.907] |

With 16 Clients the two are within 2 %, because one Beacon or a few fixed slots are enough. With 64 and 128 Clients and a limit of 1 %
or more, the adaptive data are 2 to 10 % younger than those of a calendar that knows all links and periods but not the sampling times.
At 0.5 % the calendar is younger, by 2 % with 64 Clients and by 13 % with 128. There a Beacon with all slots
that the samples need costs more than the Gateway may send. The crossing lies near 0.7 % for 64 Clients and between 0.5 and 0.7 % for
128. If the calendar does not know the periods, it is 10 to 24 % older than the adaptive schedule with 64 or 128 Clients at 1 % or more.

**What the sampling times are worth.** Two more comparisons, which no hypothesis covers. The first divides the age of the adaptive schedule
by that of a calendar that knows each sampling time before the start. It was made [after the run](../../logs/test/iteration-090-wire-v9-calendar-known-sampling-times.csv),
with the setting chosen on seeds 1 to 10. The second divides the age of the adaptive schedule without announced samples by that of the calendar of the study.

| Ratio, Clients | 0.5 % | 0.7 % | 1 % | 2 % | 5 % | 10 % | No limit |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Against known sampling times, 16 | 1.019 [0.999, 1.039] | 0.998 [0.989, 1.008] | 0.995 [0.989, 1.001] | 0.992 [0.985, 0.999] | 0.992 [0.987, 0.997] | 0.991 [0.986, 0.995] | 0.990 [0.985, 0.995] |
| Against known sampling times, 64 | 1.045 [1.034, 1.056] | 1.034 [1.026, 1.042] | 1.011 [1.004, 1.017] | 1.025 [1.020, 1.031] | 1.029 [1.024, 1.034] | 1.027 [1.022, 1.031] | 1.026 [1.021, 1.030] |
| Against known sampling times, 128 | 1.262 [1.229, 1.296] | 1.066 [1.057, 1.075] | 1.052 [1.045, 1.058] | 1.052 [1.047, 1.057] | 1.052 [1.049, 1.055] | 1.055 [1.052, 1.059] | 1.057 [1.053, 1.061] |
| Without announced samples, 16 | 1.231 [1.194, 1.269] | 1.191 [1.159, 1.224] | 1.033 [1.020, 1.046] | 1.019 [1.012, 1.025] | 1.002 [0.997, 1.008] | 1.006 [1.000, 1.012] | 1.006 [0.999, 1.012] |
| Without announced samples, 64 | 1.288 [1.261, 1.316] | 1.273 [1.248, 1.299] | 1.173 [1.151, 1.195] | 1.244 [1.221, 1.268] | 1.106 [1.092, 1.121] | 1.086 [1.074, 1.099] | 1.086 [1.073, 1.099] |
| Without announced samples, 128 | 1.584 [1.546, 1.623] | 1.370 [1.340, 1.400] | 1.301 [1.275, 1.327] | 1.337 [1.312, 1.363] | 1.202 [1.185, 1.218] | 1.194 [1.179, 1.210] | 1.192 [1.177, 1.207] |

With 64 or 128 Clients and a limit of 1 % or more, the adaptive data are 1 to 6 % older than with the first calendar, and without the announced samples 9 to 34 %
older than with the calendar of the study. So against a calendar the feedback pays only together with the announced sampling times. The first calendar
is a reference. It needs samples at times that are fixed before the start and never move, and where that holds it is the better choice. It fills its slots by a greedy rule and is not the best possible one:
with 16 Clients at 0.7 % the calendar of the study is 1 % younger.

**Against ALOHA.** With 64 and 128 Clients both forms are older at every limit. With 16 Clients the ratio to the better form is
0.93 to 0.98, with 64
0.78 to 0.82 and with 128
0.63 to 0.78. Collisions grow with the number of Clients, and a repeat costs
airtime and adds more of them.

**Against wire v8**, the earlier format, the ratio is 0.20 to 0.99 over the plane. In one other cell, random samples with 128 Clients and no limit, wire v8 is
younger, 1.04. We did not look for the cause. The gain is largest where a Beacon is expensive: 0.56 with 128 Clients at 1 %
and 0.20 at 0.5 %.

**Other conditions.** Each value is the ratio to the calendar and to the better form of ALOHA:

| Clients, limit | Spread periods | Power on and off | Lost Beacons, blockage | Weak links | Queue of 8 | Random samples | Drifting links |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 16, 0.7 % | 1.01 / 0.98 | 1.01 / 0.98 | 1.10 / 1.06 | 1.06 / 1.05 | 1.03 / 1.02 | 1.06 / 1.03 | 1.27 / 1.36 |
| 16, 2 % | 0.99 / 0.97 | 0.99 / 0.98 | 0.97 / 0.96 | 1.05 / 0.99 | 1.00 / 0.97 | 1.01 / 1.01 | 1.31 / 1.46 |
| 64, 0.5 % | 1.06 / 0.83 | 1.02 / 0.86 | 1.17 / 0.97 | 1.13 / 0.91 | 1.09 / 0.92 | 1.17 / 1.04 | 1.57 / 1.64 |
| 64, 1 % | 0.97 / 0.77 | 0.98 / 0.87 | 1.01 / 0.89 | 1.00 / 0.82 | 1.01 / 0.85 | 1.10 / 1.01 | 1.46 / 1.46 |
| 64, 2 % | 0.96 / 0.76 | 0.97 / 0.86 | 0.97 / 0.85 | 0.96 / 0.77 | 0.99 / 0.81 | 1.08 / 1.01 | 1.41 / 1.47 |
| 128, 0.7 % | 1.04 / 0.67 | 0.96 / 0.76 | 1.10 / 0.85 | 1.04 / 0.75 | 1.01 / 0.74 | 1.24 / 1.03 | 1.85 / 1.59 |
| 128, 2 % | 0.88 / 0.53 | 0.91 / 0.71 | 0.95 / 0.73 | 0.91 / 0.61 | 0.92 / 0.65 | 1.18 / 0.97 | 1.47 / 1.21 |
| 128, no limit | 0.88 / 0.53 | 0.90 / 0.71 | 0.94 / 0.73 | 0.94 / 0.60 | 0.90 / 0.63 | 1.13 / 0.92 | 1.40 / 1.05 |

**Table 6.** One change at a time. The first number compares with the calendar, the second with the better form of ALOHA.

With lost Beacons and with drifting links Table 6 favors the adaptive schedule, because two repeats are too few for the calendar there. With
[15 repeats](../../logs/test/iteration-090-wire-v9-calendar-15-repeats.csv), checked after the run, the calendar is 1.4 to 2.3 % younger with lost Beacons and 0.4 to 3.0 % with drift. The ratios with lost
Beacons are then, in the order of the rows, 1.119, 0.994, 1.189, 1.034, 0.995 [0.992, 0.999], 1.112, 0.961 and 0.957. In the plane nothing changes.

- **Random samples.** A Client cannot announce what it does not know. The calendar is younger in all eight cells, by 1 to 19 %.
  ALOHA is about as young as the adaptive schedule.
- **Drifting links** are the weakest point. In the mean the calendar is younger, by a ratio of 1.27 to 1.85, and so is ALOHA. For the typical Client, the geometric mean over the Clients of a run, the ratio is 0.85 to 1.06.
  The difference comes from Clients that drift to the edge of the range. They lose the Beacon at SF9, while a Client of the calendar goes on sending at SF9 or SF10 for an hour after its last Beacon, and ALOHA needs none. A design for such links would need a Beacon at SF10, with nearly twice the airtime.
- **Spread periods** and **power on and off** change little. With spread periods the calendar is younger also with 128 Clients at 0.7 %, by 4 %.
- **Lost Beacons, weak links and a queue** make the adaptive schedule lose at 0.7 % and below, although a queue with 128 Clients
  is not resolved. With 64 Clients at 1 % they take away its gain. At 2 % or more it mostly keeps the younger data. The clear
  exception is weak links with 16 Clients at 2 %, 1.05.

### Cost and service

| Clients, limit | Design | Mean age | Typical Client | 95th percentile | Delivered | Gateway TX, s/h | Client TX, s/h |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 64, 1 % | Adaptive | 0.550 | 0.542 | 0.70 | 95.9 % | 31.9 | 4.0 |
| 64, 1 % | Calendar | 0.562 | 0.555 | 0.71 | 97.4 % | 29.5 | 7.2 |
| 64, 1 % | ALOHA | 0.679 | 0.647 | 1.18 | 75.4 % | 0.0 | 9.9 |
| 64, 1 % | Slotted ALOHA | 0.681 | 0.651 | 1.12 | 75.8 % | 29.5 | 9.9 |
| 64, no limit | Adaptive | 0.528 | 0.526 | 0.63 | 99.9 % | 160.2 | 4.8 |
| 64, no limit | Calendar | 0.549 | 0.547 | 0.69 | 100.0 % | 147.7 | 12.3 |
| 64, no limit | ALOHA | 0.679 | 0.647 | 1.18 | 75.4 % | 0.0 | 9.9 |
| 64, no limit | Slotted ALOHA | 0.681 | 0.664 | 1.00 | 87.7 % | 147.7 | 22.6 |
| 128, 0.5 % | Adaptive | 0.749 | 0.663 | 1.57 | 76.5 % | 14.8 | 3.4 |
| 128, 0.5 % | Calendar | 0.647 | 0.620 | 1.09 | 89.2 % | 14.8 | 4.8 |
| 128, 0.5 % | ALOHA | 0.968 | 0.743 | 2.44 | 65.5 % | 0.0 | 6.3 |
| 128, 0.5 % | Slotted ALOHA | 0.995 | 0.833 | 2.47 | 45.3 % | 14.8 | 5.9 |
| 128, 1 % | Adaptive | 0.554 | 0.546 | 0.74 | 95.4 % | 32.5 | 3.8 |
| 128, 1 % | Calendar | 0.601 | 0.594 | 0.75 | 96.8 % | 29.5 | 6.2 |
| 128, 1 % | ALOHA | 0.892 | 0.824 | 1.75 | 59.0 % | 0.0 | 9.7 |
| 128, 1 % | Slotted ALOHA | 0.845 | 0.786 | 1.60 | 61.6 % | 29.5 | 9.7 |
| 128, no limit | Adaptive | 0.535 | 0.532 | 0.66 | 99.9 % | 163.4 | 4.7 |
| 128, no limit | Calendar | 0.592 | 0.589 | 0.74 | 99.9 % | 147.7 | 9.8 |
| 128, no limit | ALOHA | 0.892 | 0.824 | 1.75 | 59.0 % | 0.0 | 9.7 |
| 128, no limit | Slotted ALOHA | 0.845 | 0.786 | 1.60 | 61.6 % | 147.7 | 9.7 |

**Table 7.** Ages in reporting periods, mean over 40 seeds. The typical Client is the geometric mean over the Clients. The percentile is over the
mean ages of the Clients. The Gateway of the calendar sends a sync as often as the limit allows, which favors the calendar.

The calendar and the adaptive schedule deliver about the same share of the samples at 1 % and more. The calendar does it with blind repeats, so its Clients transmit longer: in the plane an adaptive Client needs 0.22 to 0.72 times the transmit time.
The calendar was tuned for age only, and the second repeat hardly helps it. With one repeat it is at most 0.2 % older in every cell of the plane, and
the ratio is 0.33 to 0.87, and 0.57 to 0.72 with 64 or 128 Clients at 1 % or more ([check after the run](../../logs/test/iteration-090-wire-v9-one-repeat.csv)). This is the largest difference between the two. With random samples it reverses:
an adaptive Client transmits 1.02 to 1.32 times as long, and its samples are delivered 5 to 30 percentage points less often. It is not a statement about energy, because a Client also has to listen for the Beacon and
its receive time was not counted. At 128 Clients and 0.5 % the calendar delivers 89 % and the adaptive schedule 76 %. Only the adaptive schedule tells a Client that its record has arrived.

### RQ3. Parts

| Without | 21 cells, pooled | One cell | 64 and 128 Clients at 0.5 %, 128 at 0.7 % | Random samples, 8 cells |
| --- | ---: | ---: | ---: | ---: |
| Announced samples | 0.825 [0.815, 0.836] | 0.68 to 0.98 | 0.74 | 1.00 |
| Variable span (16 frames instead) | 0.941 [0.938, 0.945] | 0.72 to 1.00 | 0.75 | 0.94 |
| Spans above 16 frames and repeats | 0.946 [0.943, 0.950] | 0.67 to 1.00 | 0.73 | 0.95 |
| Repeats | 0.984 [0.981, 0.986] | 0.86 to 1.00 | 0.89 | 1.00 |
| Open slots | 0.974 [0.970, 0.977] | 0.87 to 1.00 | 0.92 | 0.65 |
| Loss correction of the SF rule | 1.006 [1.005, 1.007] | 1.00 to 1.03 | 1.02 | 1.02 |
| Order by the index (due time instead) | 1.000 [1.000, 1.001] | 1.00 to 1.02 | 1.01 | 0.98 |

**Table 8.** Age of the complete schedule divided by its age without one part. Below 1 the part helps.

- **Announced samples** give the most. Without them every Client is served as one with irregular samples, and the data are
  21 % older in the mean. With random samples there is nothing to announce, and the part has no effect.
- **A variable span** and **spans above 16 frames with repeats** matter where the limit is tight. Of this, the **repeats** alone
  give 14 and 12 % with 128 Clients at 0.7 and 0.5 %, 6 % with 64 at 0.5 %, 1 % with 128 at 1 %, and nothing in the other cells
  at 1 % or more. There a table without repeats already serves every known sample.
- **Against a tuned constant** the variable span gives no younger data. After the run we chose the best of 14 constant lengths for each of the 77 cells on seeds 1 to 10
  and compared on the seeds of the run. The ratio is 1.000 [1.000, 1.001] over the plane and 1.001 [0.998, 1.003] over the other 56 cells. The best constant is 2
  frames for 16 Clients without a limit and 32 for 128 at 0.5 %, and the best single length for the whole plane, 28 frames, is 3.4 % older than the best of each cell. So the
  value of the rule is that nobody has to choose the length for a limit and a number of Clients. [Rows](../../logs/test/iteration-090-wire-v9-constant-span.csv.gz)
- **Open slots** help by 3 % over the plane and by up to 27 % under a tight limit. They decide with random samples: without them the data are 1.5 times as old.
- **The loss correction of the SF rule** costs 0.6 % in the mean when the thresholds of the model are exact, and up to
  8 % with lost Beacons. It is kept as insurance against wrong thresholds, which this study did not vary.
- **The order of the slots** hardly matters. The index and the plain order by due time differ by 0.0 % over the plane. The index is younger with random samples, by
  2 % over the eight cells and by 7 % with 128 Clients at 2 %, and with weak links by 2 to 3 % with 128 Clients at 2 % or no limit. It is 2 % older with 128 Clients at 0.5 %. For periodic samples the simpler rule is enough.

## 10. Discussion

**What limits a network with one radio.** The cost of the feedback, not the slots. Without a limit the adaptive schedule is 5 to 7 %
above the lower bound of [Section 6](#lower-bound-on-the-age), and with 64 or 128 Clients the calendar 10 to 18 %. At 0.5 % the Beacon can announce fewer slots than there are
samples, and the adaptive schedule falls behind a calendar that needs no announcement. A long span with repeats moves this crossing but does not remove
it: 9 bits for each Client in each Beacon stay.

**When to use which design.** The model supports this choice for periodic data:

- *Limit of 1 % or more, or none, 64 or more Clients:* the adaptive schedule.
- *Up to 16 Clients:* the ages do not decide. The adaptive schedule confirms records, lets Clients join and needs less transmit time of them.
- *All sampling times known beforehand and constant, 64 or more Clients:* a calendar built on them.
- *Limit of 0.5 %, or samples at random times:* a calendar, if links, periods and the set of Clients are known and an unconfirmed loss is acceptable.
- *Links that drift out of the range of SF9:* none of the designs is good. A calendar or ALOHA at SF10 keeps more of these Clients.
- *No knowledge of links and no synchronization:* ALOHA with repeats, if few Clients share the channel.

The calendar of this study is the strongest one in our search without the sampling times. With them a calendar is better than the adaptive schedule: with 64 or 128 Clients
the adaptive data are 1 to 6 % older at 1 % or more, and 4 and 26 % at 0.5 %. No installation would have this knowledge for free. The adaptive schedule learns the links,
the periods, the sampling times and the presence of each Client while it runs.

**Feedback and age in earlier work.** Metin et al. [25] measured fresher data over LoRa when the gateway sent no feedback. Munari and
Badia [47] found that feedback at the cost of a transmission can almost double the age of one source at a duty cycle of 1 %. Hegde et al. [53] found a fixed
schedule better at light load. Our map agrees at its strict end and shows the other side: once one packet carries the feedback of a whole network and
covers many frames, and the Clients announce their samples, the price for each record is small enough from about 0.7 to 1 % on.

**What announcing the next sample means.** The Gateway does not have to guess demand from silence. One byte in a DATA packet costs at most one LoRa
symbol block, and Clients that cannot announce are found through the open slots and the learned rate. A device that samples on a timer knows this byte.

**Transfer.** The idea does not need this hardware. Any half-duplex star network in which the central station may send only a small share of the time
could use the same span. The numbers hold for SF7 to SF10 at 125 kHz and 32 B only.

## 11. From the model to an industrial trial

The design targets plants that want many slow readings at low cost and accept one
channel and one Gateway. Three steps lead there. None has been done yet.

1. **Two boards.** One Gateway and one Client on the final firmware. The test
   checks what the calendar assumes: the time to sign and to check a Beacon, the
   launch time of the DATA packet in its slot, the time from the end of DATA to
   the next slot, and the drift between the two clocks over a span. The log of every Beacon is
   replayed through the selection code on a host, and every slot table must be
   the same. [Procedure](../en/EXPERIMENT_PROCEDURES.md#two-board-conformance-test)
2. **Eight or more boards in a building.** The adaptive schedule, a fixed calendar and ALOHA in
   alternating runs, at least six rounds, with the time of each sample on one
   common clock. The outcome is the age as in (4). The limit should be set to 1 % and to 0.5 % or
   less, because the model expects a different winner there.
3. **An industrial trial** next to the existing data collection, for several
   weeks. Reported are the age, the share of delivered records, the link margin of
   each Client, the recovery after power returns and the work of installation.
   The limits for a useful network are agreed with the operator before the start.

With these data the comparison in [Section 2](#comparison-with-earlier-designs) can be completed. Several
of the designs in it have measured deliveries, and this one does not.
The transmit profile must be permitted at the site.

| Topic | State |
|---|---|
| Range, delivery on air, energy | NOT MEASURED |
| Time budgets for signature, encryption and radio changes | From the firmware design, NOT MEASURED on a board |
| One Gateway | Its failure stops the network. Records wait in the Clients. |
| Transmit limit in the US profile | −1.3 dBm EIRP, computed from 47 CFR § 15.249 |
| Neighboring LoRa networks | Not modeled |

## 12. Threats to validity

| Type | Threat | Consequence or treatment |
|---|---|---|
| Construct | The age is normalized, so a Client that reports each minute weighs more than one that reports each quarter hour. | Table 7 also has the typical Client, the 95th percentile and the delivered share. |
| Construct | In steady operation a periodic report cannot have an age below 0.5, so ratios of ages near this floor are small. | Section 6 gives the distance to a lower bound. |
| Construct | At power-on the age starts from zero. | It favors designs that serve a returned Client late. Only the cells with power on and off are affected. |
| Internal | The baselines were tuned twice, and the first search was too coarse. | All settings now run for the full time. Outside the search, longer gaps, more sends and longer delays made ALOHA at most 0.1 % younger. [Check](../../logs/test/iteration-090-wire-v9-tuning-edge.log) More repeats and finer weights made the calendar at most 0.8 % younger in the plane, 1.9 % with weak links and 4.8 % with drifting links. [Check](../../logs/test/iteration-090-wire-v9-calendar-edge.log) With 15 repeats it is up to 2.3 % younger with lost Beacons, so Table 6 favors the adaptive schedule by that much there. No verdict depends on this. |
| Internal | No design has a clock error in the model. Only the adaptive slots carry guard time for it. The calendar keeps its time for one hour after a lost sync. | This favors the calendar. |
| Internal | One project wrote the design, the model and the plan. | The plan was committed before each run. Another agent reviewed the code and the plan. No independent implementation has confirmed a result. |
| Internal | The model decodes with the thresholds that the SF rule assumes. | The loss correction costs 0.6 % over the plane. With weak links it helps by 1 to 2 % in five of eight cells. |
| Internal | Fading has 1 dB and is new every 15 s, which is two frames. This is mild. | Blockage and drift are separate cells. The rule has not seen recorded links. |
| Internal | Model and firmware share the code for sizes, tables, SF and airtime. | An error in that code would not show in a comparison of the two. |
| Internal | The periods of 60 and 900 s are multiples of the frame. | One change draws the periods from 60 to 2,860 s. |
| External | Links, power and traffic are modeled, and there is no other network. | The numbers do not transfer to a site. |
| External | Most cells keep only the newest record. The stock firmware keeps eight in flash. | One change has a queue of eight. |
| Conclusion | Cells share seeds. | A count of cells is not a test over independent cases. |

## 13. Conclusion

A Gateway with one half-duplex radio can schedule up to 128 LoRa Clients with one packet type in each direction, if one Beacon covers as many
frames as its transmit-time limit demands. The Gateway computes this span for each Beacon from the airtime that is left and from the sample times that the Clients
announce, lets entries repeat when the airtime is short, and serves every Client, in a slot or by a
reception in an open slot, within a proven number of Beacons.

In the model this schedule has younger data than a tuned calendar that knows all links and periods but not the sampling times, once 64 or more Clients share a limit of 1 % or more:
by 2 to 10 %, with 0.57 to 0.72 times the transmit time of a Client of the calendar with one repeat, and with acknowledgments. A calendar that also knows
each sampling time is better there: against it the adaptive data are 1 to 6 % older. With periodic samples and stable links ALOHA is older with 64 and 128 Clients at every limit. The calendar
stays better at 0.5 %, with random samples, and in the mean age with links that drift out of range. So the answer to RQ2 is a map and not a winner.
Of all parts the announced sample time helps most, the computed length of the span is in the mean as good as the best constant one of each cell without a choice by hand, and the order of the slots hardly matters.

The next step is the measurement on boards. Performance on air is NOT MEASURED.

## Reproduction

[EXPERIMENTS.md](EXPERIMENTS.md) gives all commands, [CLAIMS.md](CLAIMS.md) links
each claim to its files.

```sh
python tools/model_span_frame.py              # Capacity
python -m tools.v9_tables                     # Tables 5 to 8 and the table of the bound, from the archived run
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
20. A. Sampath, P. S. Kumar, and J. M. Holtzman, "On Setting Reverse Link Target SIR in a CDMA System," in *Proc. IEEE 47th Veh. Technol. Conf. (VTC)*, vol. 2, 1997, pp. 929–933. [DOI](https://doi.org/10.1109/VETEC.1997.600465). Abstract only.
21. J. Liu, X. Fan, L. Xiang, and K. Yang, "Low-Cost Parallel Transmission for Dense Indoor Data Collection with LoRaWAN: Time Synchronization and Resource Allocation," *IEEE Internet Things J.*, vol. 13, no. 15, pp. 33686–33700, Aug. 2026. [DOI](https://doi.org/10.1109/JIOT.2026.3696293). Open copy [arXiv:2605.23588](https://arxiv.org/abs/2605.23588).
22. O. T. Yavascan, M. Ahmetoglu, E. Uysal, U. Gurbuz, O. Gencay, and A. Balci, "DCCTA: Age of Information in Slotted ALOHA Under Duty Cycle Constraints," in *Proc. Int. Conf. Comput., Netw. Commun. (ICNC)*, Workshop on Computing, Networking and Communications, 2024, pp. 371–375. [DOI](https://doi.org/10.1109/ICNC59896.2024.10556196). [Open copy](https://www.conf-icnc.org/2024/papers/p371-yavascan.pdf).
23. J. Haxhibeqiri, A. Karaagac, F. Van den Abeele, W. Joseph, I. Moerman, and J. Hoebeke, "LoRa Indoor Coverage and Performance in an Industrial Environment: Case Study," in *Proc. 22nd IEEE Int. Conf. Emerg. Technol. Factory Autom. (ETFA)*, 2017, pp. 1–8. [DOI](https://doi.org/10.1109/ETFA.2017.8247601). Abstract only.
24. J. Cho and H. Garcia-Molina, "Estimating Frequency of Change," *ACM Trans. Internet Technol.*, vol. 3, no. 3, pp. 256–290, Aug. 2003. [DOI](https://doi.org/10.1145/857166.857170). Abstract only.
25. M. Metin, S. Özcan, A. B. Yıldırım, S. Baghaee, E. Uysal, and A. H. Erkün Osunluk, "Duty Cycle Compatible Fresh Data Tranmission with LoRa," in *Proc. 33rd Signal Process. Commun. Appl. Conf. (SIU)*, 2025, pp. 1–4. [DOI](https://doi.org/10.1109/SIU66497.2025.11112205). Abstract only. The spelling "Tranmission" is that of the record.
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
41. L. Leonardi, F. Battaglia, and L. Lo Bello, "RT-LoRa: A Medium Access Strategy to Support Real-Time Flows Over LoRa-Based Networks for Industrial IoT Applications," *IEEE Internet Things J.*, vol. 6, no. 6, pp. 10812–10823, Dec. 2019. [DOI](https://doi.org/10.1109/JIOT.2019.2942776). Record only, described after [8].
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
65. F. Ferrari, M. Zimmerling, L. Mottola, and L. Thiele, "Low-Power Wireless Bus," in *Proc. 10th ACM Conf. Embedded Netw. Sensor Syst. (SenSys)*, 2012, pp. 1–14. [DOI](https://doi.org/10.1145/2426656.2426658). Sections 2 to 6 searched for the points used.
66. LoRaMesher, "Protocol specification," section 5.8.2, release v1.0.0, 2026. [Text](https://github.com/LoRaMesher/LoRaMesher/blob/v1.0.0/PROTOCOL_SPEC.md). Software documentation, not reviewed. The section was read.
67. H. Kurunathan, R. Severino, A. Koubaa, and E. Tovar, "DynaMO—Dynamic Multisuperframe Tuning for Adaptive IEEE 802.15.4e DSME Networks," *IEEE Access*, vol. 7, pp. 122522–122535, 2019. [DOI](https://doi.org/10.1109/ACCESS.2019.2937952). Abstract only.
