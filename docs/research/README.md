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
hour. Every grant and every acknowledgment is paid from this budget.

This leads to a question that a designer has to answer first: is it better to
schedule with feedback, or to give each Client a fixed slot and never
acknowledge anything? The fixed calendar needs no airtime of the Gateway but wastes slots
and cannot react. A schedule reacts, but only as often as the Gateway may send.

Earlier work shows that one radio at the gateway is enough for a few nodes in
fixed slots [13], for slots with an adaptive SF [14] and for slots after a
wake-up call [15], [30]. In these designs the order of the slots follows the node
number, and the gateway does not know in advance which node has a new sample. Large
time-slotted LoRa networks plan slots from known periods and use a concentrator [8],
[9], [11].

Adaptive-LoRa joins the two. One Gateway with one half-duplex radio serves up to
128 registered Clients. One signed Beacon gives the slots of all frames until the
next Beacon, and the Gateway chooses the number of these frames each time from its
transmit-time limit and from the samples that the Clients have announced. The free end of each
frame is open to Clients without a slot. The next Beacon acknowledges all of it. A Client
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
| RQ3 | What do the length of the span, the announced sample time, the open slots, the order of the slots and the SF rule each contribute? | The hypotheses of the plan fail | `MODEL` |
| RQ4 | Do the results hold on air? | The test in [Section 11](#11-from-the-model-to-an-industrial-trial) fails | `BENCH`, then `FIELD` |

Evidence has five classes. `ANALYTICAL` is a calculation, `MODEL` a simulation of
frames over a modeled channel, `HOST_SM` the Gateway and Client code of the
firmware over a simulated radio. `BENCH` and `FIELD` are measurements on boards.
No result here has the last two classes.

### What is new

1. **A TDMA schedule whose length follows the transmit-time limit.** One signed Beacon
   holds the slots of a *span* of 2 to 32 frames of 7.5 s. The Gateway chooses the length again for
   each Beacon: the shortest span that its limit allows and that has a slot for every sample known
   to be due. If no span has that many, entries may repeat, and it takes the table with the most
   slots per squared length. The sample times come from one byte in each DATA packet. Every Client gets a
   slot within a proven number of Beacons, and the SF of each slot follows the losses of the link.
2. **What the limit costs.** For a given transmit share we calculate how many slots a Beacon can pay
   for and which span is the shortest, prove a bound on the wait, and give a lower bound on the age that
   holds for every schedule. The bound shows how much any other design could still gain.
3. **When feedback pays.** We compare the schedule with a fixed calendar and with ALOHA, both without
   feedback, with blind repeats and tuned for each scenario. The study varies the limit, the number of Clients, the loss
   and the regularity of the samples. The result is a map of the region in which each design has
   the younger data. Earlier work treats one source [47] or nodes that contend and pay for
   the feedback themselves [53]. Here the Gateway pays, one packet serves all Clients, and the
   opponent is a coordinated calendar.

The firmware for a board of about 20 US dollars and the model compile the same code for
packet sizes, slot tables, SF and airtime account. [Section 11](#11-from-the-model-to-an-industrial-trial)
gives the steps from here to a trial in a plant. None of them has been done yet.

We found no other LoRa network in which the number of frames covered by one Beacon is computed
for each Beacon from the airtime that the gateway has left and from sample times announced by the nodes.
The closest are Haxhibeqiri et al. [10], who assign all slots of a node until its next
synchronization in one reply, and Nico [40], who runs a single-channel gateway with a fixed cycle
of 240 s, reserved slots and open access. The search was targeted and not a systematic
review. Its [strings, sources and gaps](../references/README.md#literature-search) are
listed.

### What we do not claim

None of the parts is new. Slots for several periods in one control packet [10], [39], [48],
a grant that repeats [21], [60], [61], a slot only when the next packet is expected [59], contention in slots that nobody owns [40], [41], [51], one packet that acknowledges many [8], [9], [11],
[29], the newest sample first [45], a node that announces its next packet [7] or its period [10], an
index of age and probability [2], [6], [37], and an SF threshold that moves with the losses [14], [38] all
have earlier sources. The airtime account that stays within its limit across resets is a token
bucket that starts empty. The index of [Section 5](#who-gets-a-slot) is a heuristic, and the study shows
that it changes the age by at most 2 % against the order of the due times. The design is not the best one everywhere, and
[Section 9](#9-results) says where a calendar is better. Nothing is claimed about its performance on air.

### Comparison with earlier designs

| Work | One radio at the gateway | Who gets a slot | SF | Acknowledgment | Protected schedule | Measured on air |
|---|---|---|---|---|---|---|
| Ngo et al. [13] | Yes | Every node, fixed | Fixed | None found | Yes | Yes, 3 nodes |
| Coutinho et al. [14] | Yes | Every node, fixed | SNR margin and lost packets | Every few packets, no repeat | None found | Prototype |
| Piyare et al. [15] | Yes | A woken cluster or one addressed node | Fixed | None | None found | Yes, 9 nodes |
| Prapas et al. [30] | Yes | A woken cluster, without the nodes that report no data | One of two | None found | None found | No |
| Hashim et al. [36] | Not stated | Nodes in event state first, then the others | From distance | None found | AES-CCM on DATA, none found for the beacon | No |
| Zhong and Nie [16] | Yes | No slots | LoRaWAN | Each packet | LoRaWAN | Yes, 8 nodes |
| Nico [40] | One module for each channel, two built | A node that asked, for up to 15 cycles. The others share the first 216 s. | Fixed for each module, or the best one for the node | LoRaWAN, each packet | Beacon encrypted with a network key | Yes |
| DSME-LoRa [39] | Yes, nodes with a common transceiver | A node that asked | One setting | Each packet, optional | Security of the standard, use not checked | Yes |
| Haxhibeqiri et al. [10] | No | Known period, first come, first served | LoRaWAN | None found | LoRaWAN, none found for the schedule | No, simulation |
| Liu et al. [21] | No, 8 channels | Every node, each $`2^k`$-th frame | Fixed | None | LoRaWAN | Yes, 20 nodes |
| J. Li [51] | Not checked | Periodic nodes. The others compete for slots that nobody owns. | Not checked | None in the abstract | Not checked | No, simulation |
| RT-LoRa [41] | No | Every periodic node in every superframe | From the beacons | Group, no repeat | Not checked | No, simulation |
| LoRaHART [8] | No | Known periods | One step up for a repeat | Group bitmap | None found | Yes, 40 nodes |
| TS-LoRa [9] | No | Every node, from its address | Planned | Group | LoRaWAN | Yes |
| LA-EXP [18] | No | Group most likely to hold an event | Fixed | LoRaWAN | None found | No |
| This work | Yes | Announced and learned demand, free slots for the others | SNR and unanswered polls | One packet for a span | Signature and AES-CCM | **Not yet** |

"None found" refers to the text that we read and does not prove absence. RT-LoRa is described
after [8]. Of [51] only the abstract was read.

| Work | One control packet covers | What sets the length | Access without a slot |
|---|---|---|---|
| LoRaWAN Class B [34] | 128 s, downlinks only | Constant | ALOHA uplinks |
| Nico [40] | A cycle of 240 s | Constant, about twice the 115.5 s that a node must wait at 1 % | First 216 s of the cycle |
| Haxhibeqiri et al. [10] | All slots of one node until its next synchronization | Clock accuracy or a period that the node asks for | Synchronization requests |
| Liu et al. [21] | All slots of one node until a new allocation | Not limited | None |
| DSME-LoRa [39] | A beacon interval of $`2^{BO-MO}`$ multisuperframes | Constant, set at the start | Contention period |
| J. Li [51] | A superframe of several multiframes | Not checked | Slots that nobody owns |
| Power-line beacon [48] | The current and later beacon periods, number given in the beacon | Chosen by the coordinator, rule not looked up | CSMA in time that is not allocated |
| This work | 2 to 32 frames, 15 to 240 s | Airtime left at the Gateway and announced samples | Free end of each frame, SF9 |

**Table 1.** Earlier designs, and how long one control packet is valid.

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

**Schedules for more than one frame.** A control packet that is valid for several periods
is an old idea. In DSME, a mode of IEEE 802.15.4, a beacon interval holds several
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

**Reserved slots and open access.** The combination of both on a single-channel LoRa
gateway is known as well. Nico [40] divides a cycle of 240 s into 216 s in which every node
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

**Scheduled LoRa with a concentrator.** TS-LoRa [9] computes slots from
addresses. FREE [11] plans SFs and slots for bulk uploads and acknowledges them
with a bitmap. LoRaHART [8] schedules known periodic traffic with a multicast
bitmap and repeats at the next SF. RTPL [26] uses earliest deadline first. ATS-LoRa
[19] adapts the frame size to an airtime rule. LA-EXP [18] serves the group with
the largest probability of a waiting event report. Liu et al. [21] synchronize 20
nodes with beacons on a separate LoRa channel and compute the allocation.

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
sample lowers the age when new samples are rare. Zhu et al. [54] optimize access without
feedback and note that comparisons usually leave out the channel time of the feedback. Over
LoRa, Metin et al. [25] built threshold ALOHA under a duty limit and measured fresher data
without feedback. In none of these works does the gateway have a transmit limit of its own,
does one packet carry the grants and acknowledgments of all nodes, or is the opponent a
coordinated calendar. These three points decide the comparison in this report.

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

A DATA packet with $`L`$ bytes of payload has $`49+L`$ bytes. It is sent in the
slot and at the SF that the Beacon gave, SF7 to SF10. Slots $`\mathcal{S}_f`$ are allowed in frame
$`f`$ of the span when they fit together with the two reserved open slots:

```math
T_{\mathrm{B}}\,[f=0]+\sum_{i\in\mathcal{S}_f}\tau_i+2\tau_{\mathrm{R}}+T_0\le T_{\mathrm{f}},
\qquad \tau_i=T_{\mathrm{D}}(s_i,L)+188\ \mathrm{ms}.\qquad(2)
```

$`T_{\mathrm{B}}=T_{\mathrm{air}}(B,9)`$ and
$`T_{\mathrm{D}}(s,L)=T_{\mathrm{air}}(49+L,s)`$ are the airtimes of the two packets at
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
does not know the table and uses only these two.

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
reporting period $`T_i`$, the share $`\rho_i`$ of slots that deliver, and $`R`$ slots that the Beacons can announce in a second,
two conditions are necessary to avoid that. They do not promise that the slots of each
frame fit or that the age is low:

```math
\sum_{i=1}^{N}\frac{\tau_i}{\rho_iT_i}\le1,\qquad
\sum_{i=1}^{N}\frac{1}{\rho_iT_i}\le R .\qquad(3)
```

### Objective

$`\Delta_i(t)`$ is the time since the newest accepted sample of Client $`i`$ was
taken. The objective is the mean normalized age, called age below:

```math
J=\frac{1}{N}\sum_{i=1}^{N}\frac{1}{\lvert\mathcal{T}_i\rvert}\int_{\mathcal{T}_i}\frac{\Delta_i(t)}{T_i}\,\mathrm{d}t .\qquad(4)
```

$`\mathcal{T}_i`$ is the time in which Client $`i`$ has power, because a Client
without power has no data to deliver. At power-on its age starts again from zero.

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
   many as the largest affordable Beacon can hold. The first $`F`$ that serves them all is taken. Without a limit this is $`F=2`$ in most
   cases, one Beacon in 15 s.
2. If no span serves them all, it also builds tables in which each Client with a known period repeats, with
   $`\kappa_i`$ equal to the period in whole frames, or to the spacing that the limit of the Client needs if that is longer.
   Of all tables of both steps it takes the one with the largest

```math
V=\frac{S}{G^{2}} .\qquad(7)
```

For $`F=32`$ it also tries a longer Beacon with a pause after the span, $`G>F`$. It can win below about 0.6 %.

The reason for (7): in overload a Client waits for its turn in proportion to $`G/S`$, and everything that goes wrong costs time in
proportion to $`G`$. That is a lost Beacon, a lost DATA packet or a sample that nobody announced. The product of the two is $`G^2/S`$. The reason against short spans is that
a Beacon has a fixed part of about 0.6 s at SF9, which is paid again for each span. Repeats are the second choice because their slots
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
4. Clients with older records, in turn.
5. Silent Clients whose probe is not due, in places that would stay empty.

Within group 2, and for all of group 3, the order is given by the index

```math
I_i=\sqrt{\hat\lambda_i}\,q_i\,d_i\,(A_i^2-z_i^2).\qquad(8)
```

For announced samples $`q_i\in\{0,1\}`$. Otherwise the Gateway assumes random reports at the
learned rate, $`q_i=1-e^{-\hat\lambda_i(k-p_i)}`$. The index follows the Max-Weight idea [2], [3]: the squared age before minus the squared age
after the poll, times the probability of success. WiFresh [6] polls the source with the largest
$`\hat p_i(\hat\Delta_i-\hat H_i)^2`$ from estimated values, and the policy of Liu et al. [37] multiplies
the probability of success by an expected drop of the age. The square root of the rate is a compromise that was chosen on
development seeds. The index matters only where a choice has to be made: with announced samples and room for
all of them, any order that serves requests by their time gives the same age, as in the satellite protocol CFDAMA [43] ([Section 9](#rq3-parts)).

![Example of the slots of one span with eight Clients](figures/adaptive-slots.svg)

**Figure 4.** Example of a span with announced samples, a silent Client and open slots, and the same span in
Rotation Mode, which takes the Clients in registry order. Rotation Mode is the reference for the selection.

### Open slots

The Client uses the open part when it has a sample and the table gives it no slot in the rest of the span. It
waits a random number of frames below $`2^{\min(j,3)}`$ after $`j`$ spans with unacknowledged attempts and then picks one of the open slots of the frame at
random. After a missed Beacon it does not wait and picks one of the two reserved slots, for up to 480 s after the last Beacon that it heard.
One rule limits all of this: a record goes out at most once between two Beacons that the Client hears. The first 31 packets received in a span are acknowledged. Later ones are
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
times the airtime and would take slots from others. In a table that had room for
every Client, and in every span longer than two frames, $`\delta^{+}=0.45`$ dB gives $`\epsilon=0.1`$: there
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

The account is a token bucket with rate $`r\le1`$ and depth $`b`$. It is empty after a reset, and each packet is charged in full before it starts.

**Proposition 1 (exact).** The airtime in any window $`T_{\mathrm{win}}`$ is at most $`L`$, for any number of resets.

*Proof.* Let the window start at $`t`$, and let a packet of length $`a`$, started at $`u<t`$, still run. After its charge the bucket held at most $`b-a`$, so at $`t`$ it holds at most $`b-a+r(t-u)`$. A reset only lowers the level. The packets that start in the window therefore use at most $`b-a+r(t-u)+rT_{\mathrm{win}}`$. The running packet adds $`a-(t-u)`$. The sum is $`b+rT_{\mathrm{win}}-(1-r)(t-u)\le L`$. Without a running packet it is at most $`b+rT_{\mathrm{win}}=L`$. ∎

A Client can send 233 s (SF7) to 311 s (SF10) after power-on, where wire v8 stays silent for an hour. *Limits:* one bucket for each transmitter and band, and a clock that is not fast, or a margin in $`r`$. In 300 random runs with resets the largest hour held 35.98 s.

### Length of a span

The Gateway earns $`rT_{\mathrm f}=68.4`$ ms of airtime in a frame, so a Beacon of airtime $`T_{\mathrm B}`$ needs a span with $`T_{\mathrm B}\le rT_{\mathrm f}F`$. Let $`\lambda`$ be the slots wanted in a frame.

**Proposition 2 (bound).** Without repeats, with $`m=n`$, $`o=e=0`$ and times in ms,

```math
603.4+\beta n+\gamma F\le T_{\mathrm B}\le 625.7+\beta n+\gamma F,\qquad \beta=6.258,\ \gamma=0.569,
```

and the shortest span that carries $`\lambda`$ slots in each frame satisfies

```math
\left\lceil\frac{603.4}{68.4-\gamma-\beta\lambda}\right\rceil\le F^*(\lambda)\le\left\lceil\frac{625.7+\beta}{68.4-\gamma-\beta\lambda}\right\rceil .
```

*Proof.* At SF9, 36 bits take 20.48 ms. An entry with one slot costs 11 bits (9 for the entry, 1 in the frame list, 1 for its later acknowledgment) and a frame 1 bit. Rounding to bytes and symbol blocks gives the two constants, the extremes over all sizes up to 237 B. Insert $`\lambda F\le n<\lambda F+1`$ into $`T_{\mathrm B}\le rT_{\mathrm f}F`$ and solve for $`F`$. ∎

At 1 % the exact $`F^*`$ is 10 frames for up to 2 slots in 15 s, 12 for 4, 13 for 6 and 15 for 8.

An entry with $`j`$ slots costs $`16+j`$ bits instead of $`11j`$, so a repeat pays from two slots on. The table shows the most slots in 15 s that a Beacon can announce if every entry has $`j`$ slots, $`o=e=0`$, with the entries and the frames that reach it.

| Limit | $`j=1`$ | $`j=2`$ | $`j=4`$ | $`j=8`$ |
|---|---:|---:|---:|---:|
| 0.5 % | 3.6 (57, 32 frames) | 4.4 (35, 32) | 7.8 (31, 32) | 9.1 (16, 28) |
| 0.7 % | 5.5 (61, 22) | 8.2 (53, 26) | 11.6 (32, 22) | 13.3 (15, 18) |
| 1 % | 8.5 (64, 15) | 11.8 (53, 18) | 17.1 (32, 15) | 20.0 (15, 12) |

Wire v8 announced 4.57 slots in 15 s at 1 % with the same account. Feedback takes a part of the Beacon: an open acknowledgment costs 4.55 ms and an echo 40.96 ms, as much as 6.5 entries. At 1 % a Beacon in 16 frames has 54 entries with $`o=16`$, $`e=1`$, 43 with $`o=31`$, $`e=1`$, and 10 with $`o=31`$, $`e=6`$.

If each Beacon is lost independently with probability $`\varepsilon`$, a sample at a uniform time waits longer by $`\varepsilon T_{\mathrm f}F(1+\varepsilon)/(2(1-\varepsilon))`$ in the mean: half a span, then a geometric number of spans (5.7 s for $`\varepsilon=0.11`$, $`F=11`$). This rises with $`F`$, so the shortest span with a slot for each due sample is best. *Limits:* the table must also fit the frames in time, and the mean wait ignores the reserved slots.

### Bound on the wait

The *wait* of a Client counts the Beacons since the last one that gave it a slot. *Group 1* holds the Clients that waited more than $`W=16`$ Beacons. Four facts of the rule are used. (a) Group 1 is placed before any other Client, the longest wait first, one slot each, in all frames of the span. (b) A member is left out only if no frame has room for it, the table is full, or its own spacing has not ended. (c) While group 1 is not empty a Beacon has at most one echo. (d) Two slots of a Client at SF10 with 32 B need a spacing of at most 28 frames at 0.5 % and 13 at 1 %, and $`2W+1=33`$.

Let $`c(F)`$ be the entries that a Beacon for $`F`$ frames can hold, $`t(F)`$ the slots at SF10 that fit into the frames, and $`g(F)`$ the frames to the next Beacon. Let $`C`$ be the smallest $`\min(c,t)`$ over all feedback sizes and all $`F`$ that the Gateway can choose while it leaves a member of group 1 out.

**Proposition 3 (exact, given (a) to (d)).** Each of $`N`$ registered Clients gets a slot within $`X=W+\lceil N/C\rceil`$ sent Beacons, for any losses, announcements and SF choices.

*Proof.* A Client enters group 1 at its $`(W+1)`$-th Beacon. Its last slot is then at least $`2W+1`$ frames old, so by (d) its spacing has ended. The same holds for every member. Who enters later has a shorter wait and stays behind, and who gets a slot leaves. So at most $`N-1`$ Clients are ahead, and by (a) and (b) each Beacon serves the first $`C`$ or all. The Client is served at Beacon $`W+\lceil N/C\rceil`$ at the latest. ∎

$`C`$ is found by calculation. If the table is full before the frames are ($`c\le t`$), it holds only members of group 1, so $`S=c(F)`$. The Gateway takes it only if (7) is not larger for another span, and there group 1 alone gives at least $`\min(c(F)+1,c(F'),t(F'))/g(F')^2`$. This excludes the short spans with very few entries.

| 128 Clients, 32 B | $`C`$ | $`X`$ | Longest wait of the search, Beacons and minutes |
|---|---:|---:|---:|
| 0.5 % | 6 | 38 | 18, 81 min |
| 0.7 % | 4 | 48 | 18, 55 min |
| 1 % | 6 | 38 | 18, 38 min |
| No limit | 7 | 35 | 26, 6 min |

The last column is a search. The table code of the firmware built 72,000 tables from hostile states at six limits, with up to 127 idle or silent Clients while others always looked more valuable. No wait was longer than the bound. *Limits:* the bound covers slots, not deliveries. It counts Beacons. Two Beacons are at most 32 frames apart at 1 % and 38 at 0.5 %.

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

*Proof.* (1) Drop the Gateway: no Beacon, no collision, each result known at once. This only adds schedules. (2) No condition now joins two Clients, and nothing known about the others helps to predict the fading of Client $`i`$. The smallest sum is therefore the sum of the smallest values. (3) The airtime of Client $`i`$ is at most $`B_i`$ on each path: after power-on it is at most $`r`$ times the elapsed time, less $`\sigma`$. For $`\mu_i\ge0`$ the age integral is thus at least its value plus $`\mu_i`$ (airtime $`-B_i`$). Take the mean. (4) The state of one Client is its newest delivered sample. Within a frame it is best to send as soon as the chosen sample exists, since $`p`$ and the price do not depend on the time inside a frame. Backward induction over the frames, with $`Z`$ shared by two frames, gives $`V_i`$. ∎

| Cell | Always received | With blockage | **Bound** | Greedy, no Gateway | Span | Calendar, one repeat | ALOHA, three sends |
|---|---:|---:|---:|---:|---:|---:|---:|
| 16-duty | 0.500 | 0.781 | **0.783** | 0.798 | 0.868 (1.11) | 0.859 (1.10) | 0.882 (1.13) |
| 16-duty-on | 0.501 | 0.501 | **0.503** | 0.512 | 0.571 (1.13) | 0.568 (1.13) | 0.585 (1.16) |
| 64-duty | 0.500 | 0.769 | **0.772** | 0.792 | 0.879 (1.14) | 0.935 (1.21) | 0.953 (1.23) |
| 64-duty-on | 0.501 | 0.501 | **0.504** | 0.515 | 0.585 (1.16) | 0.645 (1.28) | 0.705 (1.40) |
| 128-duty | 0.500 | 0.741 | **0.744** | 0.761 | 0.858 (1.15) | 0.963 (1.29) | 1.038 (1.40) |
| 128-duty-on | 0.501 | 0.501 | **0.504** | 0.512 | 0.621 (1.23) | 0.701 (1.39) | 0.921 (1.83) |
| 64-on, no limit | 0.501 | 0.501 | **0.502** | 0.502 | 0.535 (1.07) | 0.614 (1.22) | 0.703 (1.40) |
| 128-on, no limit | 0.501 | 0.501 | **0.502** | 0.502 | 0.540 (1.08) | 0.678 (1.35) | 0.923 (1.84) |

Geometric means over seeds 61 to 65, in brackets the ratio to the bound. All arms at 1 % use the new account.

With permanent power the bound is hardly above the floor 0.5 of (5). Blockage adds 0.24 to 0.28, which no schedule can recover. At 1 % the span is 11 to 23 % above the bound. With 16 Clients the calendar is as good or slightly better. "Greedy" knows each result at once and has no collisions. It stays within 3 % of the bound, so the bound is nearly tight for a network without a Gateway.

*Limits:* the limit on the Gateway does not enter, since ALOHA needs no Beacon. How much of the gap a real Gateway could close is unknown. The values need the fading and seeds of the model. No arm was below the bound in 325 runs; the smallest ratio was 1.02. For the Client with the hardest limit among 16 a second program gave 0.6350, the bound 0.6346.

### Reserved open slots

A Client that missed the Beacon may use only the last two open slots of a frame.

**Proposition 5 (exact for Poisson contenders).** Let the Clients that missed the Beacon and send a sample in a frame be Poisson with mean $`\varepsilon\lambda`$ in a frame, where $`\lambda`$ is now the number of samples in a frame. Let $`h`$ Clients that heard it choose uniformly among all $`s`$ open slots. Without capture a Client that missed the Beacon succeeds with probability

```math
q\,e^{-\varepsilon\lambda/2}(1-1/s)^h ,
```

where $`q`$ is the probability that a packet without collision arrives.

*Proof.* Each of the $`K`$ other Clients that missed the Beacon avoids the slot with probability 1/2, and $`E[2^{-K}]=e^{-\varepsilon\lambda/2}`$. Each of the $`h`$ avoids it with probability $`1-1/s`$. ∎

| Clients, $`q=0.97`$, $`h=0`$ | $`\varepsilon=0.03`$ | 0.11 | 0.35 | 1 |
|---|---:|---:|---:|---:|
| 16 | 0.963 | 0.943 | 0.888 | 0.753 |
| 64 | 0.941 | 0.868 | 0.680 | 0.352 |
| 128 | 0.913 | 0.776 | 0.477 | 0.128 |

Two slots carry independent losses, but not a Beacon that all 128 Clients lost. With $`s=8`$ and $`h=2`$ each value falls by 23 %. *Limits:* repeats are not counted. A Beacon acknowledges 31 open receptions; with a Poisson mean of 24 in a span 0.8 % get no acknowledgment, with 31 it is 7 %.

### Announced samples

In frame $`k`$ a Client announces $`g`$, the frames until its next sample, rounded up. The Gateway expects the $`j`$-th sample after that one in frame $`k+g+jc`$, where $`c`$ is the learned period in whole frames. The clock error is at most $`\delta=10^{-4}`$.

**Proposition 6.** (i) *(bound)* After $`j`$ lost packets the predicted frame is wrong by less than $`1+j\lvert c-T/T_{\mathrm f}\rvert+(j+1)T\delta/T_{\mathrm f}`$. (ii) *(exact)* If $`c=T/T_{\mathrm f}`$, the phase is uniform and the clock is off by $`\delta`$, the prediction is wrong with probability $`jT\delta/T_{\mathrm f}`$ while this is below 1, and then by one frame. (iii) *(exact without clock error)* The learned $`c`$ is $`\lfloor T/T_{\mathrm f}\rfloor`$ or $`\lceil T/T_{\mathrm f}\rceil`$, so it is right for each period that is a multiple of 7.5 s.

*Proof.* (i) Before rounding the two times differ by at most the last two terms, and $`\lvert\lceil x\rceil-\lceil y\rceil\rvert<\lvert x-y\rvert+1`$. (ii) The rounded value changes only if a frame edge lies in an interval of length $`jT\delta`$. (iii) Two announcements that are $`m`$ samples apart name frames $`D`$ apart, and $`D`$ is $`mx`$ rounded down or up, with $`x=T/T_{\mathrm f}`$. So $`D/m`$ lies between $`\lfloor x\rfloor`$ and $`\lceil x\rceil`$. The Gateway averages $`m/D`$ with positive weights and rounds the inverse, which stays between the same whole numbers. ∎

After 12 lost packets the share in (ii) is 1.0 % for $`T=60`$ s and 14.4 % for 900 s. *Limits:* an announcement reaches 254 frames, 31.75 min. For other periods the error can grow by up to one frame for each lost packet. A changing period is not covered.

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
and with baselines tuned for each drift. In seconds the lower
drift favors the design: ALOHA was 1.23 [1.14, 1.32] times as old at 0.5 dB and 0.90 [0.89,
0.93] times at 2 dB, the calendar 0.97 [0.92, 1.03] and 0.92 [0.90, 0.94] times. In the
normalized age the effect is not clear: ALOHA had 0.82 [0.71, 0.95] and 0.71 [0.67, 0.77]
times the age, the calendar 0.79 [0.71, 0.89] and 0.83 [0.80, 0.86] times. [Rows](../../logs/test/iteration-089-wire-v8-v5-drift.csv)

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
  does not use this queue ([Section 7](#7-delivery-and-security)). In the four scenarios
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

## 9. Results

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
8](#8-experimental-design) with 40 other seeds both were younger, at 0.82 and 0.79 times the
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

## 10. Discussion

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

## 11. From the model to an industrial trial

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

## 12. Threats to validity

| Type | Threat | Consequence or treatment |
|---|---|---|
| Construct | The age is normalized, so a Client that reports each minute weighs more than one that reports each quarter hour. | The archived results also give the age in seconds, the share of time above two periods and the share of delivered samples. |
| Construct | In steady operation a periodic report cannot have an age below 0.5. | Factors are given with the ages. |
| Construct | At power-on the age starts from zero. | Section 9 gives the measure without this reset. It changes the order at 1 % with Clients that go on and off: against Rotation Mode with 128 Clients, and in favor of Adaptive Mode against ALOHA with 16. |
| Internal | The plan has five versions, and each later one was written with the earlier results known. | Each run used new seeds, and all reports are archived. [Section 8](#8-experimental-design) lists the changes. `H2`, `H3` and `H4` are reported as refuted. |
| Internal | `H5` counts the correction of the thresholds only in two scenarios, a choice made after development runs. | Table 6 also gives the result over all 26 scenarios, where the correction does not help. |
| Internal | The settings of ALOHA and the calendar come from a sweep with five test seeds, and ALOHA has one SF for all Clients. | Each scenario has its own best setting, which favors the baselines. More seeds, another traffic or an SF for each Client can give another result. |
| Internal | The results with drifting links change with the seeds. | Section 9 gives the archived run and one with 40 other seeds. No advantage is claimed there. |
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

## 13. Conclusion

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
