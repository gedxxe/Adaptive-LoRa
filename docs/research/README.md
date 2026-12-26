# Adaptive TDMA Group Selection from Poll Outcomes in Airtime-Constrained Single-Radio LoRa

[Home](../../README.md) · [Reproduction](EXPERIMENTS.md) · [Claims](CLAIMS.md) ·
[References and figure sources](../references/README.md)

## Abstract

One LoRa Gateway with one half-duplex radio polls up to 128 Clients in frames of
15 s and does not know which of them hold a new reading. This report studies
Freshness Mode, which chooses the Clients of each frame from the results of
earlier polls, under the same frame and airtime limits as a fixed rotation.

In two simulation studies that were planned before their runs, the mean data
age, in reporting periods, was 12.5 to 35.3 % lower than with the rotation in all
six scenarios of each study with all Clients present. Clients that stayed absent
made the data of the others older than with the rotation in 8 of 18 scenarios. A
rule that knows the reporting periods had a lower age in all six scenarios
without absent Clients. A 1 % duty limit left the data of 64 or 128 Clients tens
of periods old. In an earlier study with 128 Clients and fixed spreading factors
(SF) the age at 1 % was 53.07, against 2.34 for unscheduled `ALOHA` and 0.96 for a
signed fixed calendar, which the firmware does not have. In an unplanned
comparison that calendar, held to a 10 % limit, was also younger than Freshness
Mode without a limit. A third study with fixed SFs and more reporting patterns,
without a plan, is a sensitivity check. All ages come from simulation and assume
that a Client keeps only its newest reading, while the stock firmware queues
eight. Performance on air is NOT MEASURED.

## 1. Introduction

Meters and sensors in a building or a plant often send a few bytes at fixed
intervals. LoRa suits such traffic because it trades data rate for range. A
common LoRa gateway receives several channels and spreading factors (SF) at
once. A board with a single SX1262 transceiver needs less hardware, but it sends
or receives on one channel at one SF. This report asks how well one such board
can serve as the Gateway for many others.

With a single radio, packets of Clients that overlap can be lost, and the
Gateway cannot receive while it transmits. Adaptive-LoRa therefore schedules the
channel. Every 15 s the Gateway opens a frame, names the Clients that may speak
and reserves a slot for each of them. It signs its control packets, the Clients
encrypt their DATA, and lost DATA is repeated within the same frame. This
protection has a price in airtime. A frame with three Clients takes up to 3.713
s of Gateway transmission (`ANALYTICAL`,
[frame budget](../en/SCHEDULED_LINK.md#airtime-and-slot-budget)), and a 1 % duty
limit allows only 36 s in an hour.

Polls are thus scarce, and the choice of Clients decides how old the data
become. A rotation through the list is simple and predictable, but it spends
as many polls on a meter that reports every hour as on one that reports every
minute, and a Client whose poll was lost waits for the next pass. To choose
better, the Gateway has only the results of its earlier polls. These are
ambiguous, because a Client that stays silent may have nothing to send, may
have missed the Beacon, or may not have been heard. This report measures in a
model how much age a rule based on these results saves, what the saving costs,
and when it disappears.

## 2. Research questions and contribution

The study builds and evaluates one artefact, the selection rule in the
Gateway, and follows design science research [1], [2]. The table fixes the terms
of the comparison.

| Element | In this study |
|---|---|
| Population | 1 to 128 registered Clients on one channel that report periodically or at random |
| Intervention | Freshness Mode: groups chosen from poll results |
| Comparison | Rotation Mode: groups in registry order. Further rules serve as references. |
| Outcome | Mean normalized age. Also the longest wait, time above twice the period, delivery ratio (share of samples accepted) and transmit time. |
| Context | One Gateway, 15 s frame, signed control, a regional airtime rule |

| | Question | Hypothesis | Not supported when | Evidence needed |
|---|---|---|---|---|
| RQ1 | Does selection from poll results keep the data younger under equal frame and airtime limits? | 1: with all Clients reachable and more Clients than fit in one frame, Freshness Mode has the lower mean age. | The 95 % interval of the paired difference lies above zero | `MODEL` and `HOST_SM` for the rule, `FIELD` for a plant |
| RQ2 | What does it cost? | 2a: no Client waits more than $`R^{*}+N-1`$ sent frames for a poll. 2b: absent Clients do not make the data of the others older than in Rotation Mode. | 2a: one violation. 2b: the adjusted test shows an older mean age | `ANALYTICAL` and `MODEL` for 2a, `MODEL` and `BENCH` for 2b |
| RQ3 | When does the rate weight help? | 3: weighting by the learned productivity rate lowers the age when the reporting periods differ. | The interval of the difference to equal weights lies above zero | `MODEL` |
| RQ4 | Do the results hold on air? | 4a: the board chooses the groups that the host code predicts from the same losses. 4b: hypothesis 1 holds with eight live SF7 Clients. | 4a: one unexplained different group. 4b: as for hypothesis 1 | `BENCH`, then `FIELD` |

Hypotheses 1, 3 and 4b are judged in each scenario by the 95 % interval of the
paired difference: supported when it lies below zero, not supported when it lies
above, and inconclusive when it includes zero. Hypothesis 2b is judged by the
adjusted test that its plan fixed before the run. The project numbers its steps
as iterations, and every log carries that number. The hypotheses were put into
this form after the runs up to iteration 087. For those runs they order the
results and are not a planned test. Two were changed later. Hypothesis 3 first
had the condition that polls can still tell the Clients apart. The study has no
measure of that, so the condition was removed and the regimes are reported
apart. Hypothesis 4b first named four Clients. [Section
6](#6-experimental-design) lists what was fixed before each run.

Evidence has five classes: `ANALYTICAL` is a calculation, `MODEL` a simulation of
frames over a modeled channel, and `HOST_SM` the Gateway and Client code of the
firmware over a simulated radio. `BENCH` and `FIELD` are measurements on boards.
No result here has the last two classes.

### What is new

Learning from poll outcomes whom to poll is known, and so is serving a group of
devices by age. Balci et al. learn from polls that an empty source leaves
unanswered, but poll one Wi-Fi source at a time [3]. Agbeve et al. learn which
group of Wi-Fi stations to poll in a round, from the queue lengths that the
stations report and without the age of the data [4]. Eldeeb et al. grant slots to
the devices with the largest sum of predicted activity and weighted age, and can
estimate the activity model during operation [5]. SAOITHE starts up to eight
LoRaWAN devices at a time by an age index under a transmission budget, but its
devices sample on command, so there is no demand to learn [6]. LA-EXP estimates
which group of LoRaWAN devices holds an event report, from the reports of
neighboring devices and without an age objective [7].

Adaptive-LoRa combines three parts that none of these works has together:

- It learns from polls in which an empty Client and a lost packet look alike.
- It ranks all Clients by an age index that uses this estimate and serves a group
  of them in each frame.
- It admits a Client only if the complete serial exchange of one half-duplex
  LoRa radio, with signed control and retries, still fits the frame.

In a targeted search we found no earlier work with this combination. This is a
statement about the design. It does not say that the data are younger than with
those methods, which were not run here. The report makes four contributions:

1. **An age index from the two outcomes of one poll.** The Gateway learns the
   Request productivity of a poll and the probability of accepted DATA after a
   Request, without an empty reply or an extra field. Balci et al. keep one mean
   reward for each source [3], and WiFresh needs an empty packet to tell an empty
   queue from a transmission error [8]. Both values are proxies that do not
   separate demand from loss. The planned test of two estimates against one
   failed in 9 of 12 comparisons, so no gain is claimed for the second.
2. **Group selection inside the complete frame.** A Client joins the group
   only if Beacon, Requests, Grant, DATA at its reserved SF, retries, four
   signed bitmaps, guard times and a tail of 300 ms still fit in 15 s. The duty
   budget of the Gateway then admits or defers the frame. The fill is greedy and
   not optimal. Li et al. fill a slot
   without losses, learning or control packets [9], and LoRaHART reserves an
   acknowledgment and a shared window for retries of known periodic traffic [10].
3. **A poll bound that does not depend on the estimates.** Within one Gateway
   session and with a fixed registry, every Client is polled again within
   $`R^{*}+N-1`$ sent frames, however wrong its estimates are. This is a property
   of the design with a [short proof](#bound-on-the-wait). Huang et al. address
   the harder problem of an age requirement for each source [11].
4. **A paired evaluation with the selection code of the firmware, including
   the cases where it loses.** Model and host tests compile the production
   selector ([commands](EXPERIMENTS.md)). They compare it with the rotation, with
   simpler rules, with rules that know more, and with absent Clients. The systems
   of [3] and [8] were measured on hardware, and this one was not.

Other parts have earlier sources too: Max-Weight rules for age [12], rates
learned from visits with a yes or no answer [13], several hidden sources in one
decision [14], age-based scheduling over LoRaWAN [15], and TDMA with one LoRa
radio at the gateway [16]. The report does not claim an optimal rule.

The table compares the combination with the closest works. "None found" refers to
the text that we opened and does not prove absence.

| Work | Group in one decision | Learns demand while it runs | Empty and lost look alike | Ranks by age | Airtime check of the choice |
|---|---|---|---|---|---|
| Balci et al. [3] | No, one source | Yes, from its polls | Yes | Yes | None found |
| Agbeve et al. [4] | Yes | Yes, from its polls | No, an empty station reports an empty queue | No | Number of resource units |
| Eldeeb et al. [5] | Yes | Yes, from observed activity | No packet loss in the model | Yes, added to the activity | Number of equal slots |
| SAOITHE [6] | Yes | No, devices sample on command | No packet loss in the model | Yes | Eight channels, one budget for all devices |
| LA-EXP [7] | Yes, fixed groups | Yes, from reports of neighboring devices | Silence is not used | No | Slots of a group |
| LoRaHART [10] | Yes, message instances | No, periods known | Not applicable | No, by period | Superframe and receiver limits |
| This work | Yes | Yes, from its polls | Yes | Yes | Full serial exchange with control and retries, Gateway duty budget |

## 3. Related work

The papers come from a targeted search on 26 and 27 December 2026 with a web
search tool, OpenAlex, Crossref and arXiv, followed by papers that cite the
closest works. IEEE Xplore, Scopus, Web of Science and the ACM library were not
searched, and this is not a systematic review. [Query
strings](../references/README.md#literature-search). The reference list marks
works of which only the abstract was read.

**Scheduling for age.** Age of Information is the time since the newest received
sample was generated [17], [18]. Kadota et al. derived a Max-Weight rule that
ranks sources by the expected decrease of the squared age over unreliable links
[12]. For random arrivals Kadota and Modiano proposed a separate Max-Weight rule
that uses the age of the waiting packet [19]. Hsu et al. gave Whittle index
rules, also for unknown arrival statistics, in which the base station observes
every arrival [20]. In many uplinks the scheduler does not see the arrivals.
Gong et al. treated this case as a partly observed decision problem [21], and
Shao et al. analyzed a greedy policy for it [22]. Liu et al. proposed a
Max-Weight rule on the belief about each source, with known arrival rates, and
named unknown rates as future work [23]. This is the case that we address. Later
work selects several hidden sources at once, through multi-antenna reception
[24] or with known generation statistics [14].

**Learning from polls.** The estimate comes from web crawling, where a
visit shows only whether a page has changed. Cho and Garcia-Molina developed
estimators for the frequency of change [25]. Upadhyay et al.
learned the rates while planning visits under a limit on their number [13]. In
their model a visit always reveals whether the page changed.

Two systems bring learning from polls to a radio. WiFresh polls Wi-Fi sources
by an age index, and an empty source answers with an empty packet, so that
the base station can tell an empty queue from a transmission error [8]. Balci
et al. use a multi-armed bandit at the access point and up to 16 ESP32 sources
[3]. In their published algorithms an empty source stays silent, and a timeout
lowers its mean reward whatever the cause. This is the closest work that we
found for learning from ambiguous polls.

Others learn for several devices at once. Agbeve et al. treat the stations polled
in one Wi-Fi round as a combinatorial bandit [4]. The reward comes from the
queue length that a station reports, and channel loss is negligible in their
simulation. In cellular networks a fast uplink grant plays the part of the poll.
Ali et al. serve the devices with the largest product of the probability of
activity and a learned value [26]. A separate predictor supplies the probability,
and a grant to an idle device does not change the learned value. Eldeeb et al.
predict the activity from hidden Markov events, add a weighted age and grant the
slots to the largest sums [5]. Their model has no packet loss.

**Groups and guarantees.** Li et al. minimized age when a slot holds several
samples of unequal size, with an approximation bound for samples that fit in one
slot [9]. Huang et al. met an age requirement for each source while learning
link reliability [11], and Aion builds a schedule for given age limits with
little bandwidth [27]. Jiang proved that round robin comes close to the optimal
age for certain hybrid ARQ models and many terminals [28]. The proof does not
cover the retries used here, but it makes a rotation a serious baseline.

**Age over LoRa.** Yavascan et al. adapted threshold ALOHA to duty limits
[29]. Metin et al. implemented it with LoRa nodes and a custom gateway, and in
their setup the data were fresher without feedback [30]. Shinko et al. scheduled
LoRaWAN sensors with a weighted Whittle index under duty and energy limits, in
a numerical study [15]. SAOITHE ranks LoRaWAN devices by a closed-form age index
under a carbon budget and a transmission budget, in a simulation [6]. Age-based
rules for LoRa are thus not new.

**Scheduled LoRa.** Most LoRa schedulers get the traffic from outside.
Devices report their period [31] or their buffered data [32], or the periods are
known in advance [10], [33]. Others react to events. Burst-MAC detects a burst
from a bit in the received packets and starts TDMA groups [34], and Hashim et
al. rebuild the slot map in each frame from the reported event state and the
distance [35]. LA-EXP comes closest to our group selection [7]. It schedules the
group with the largest probability of a waiting event report, and this estimate
rises when neighboring devices report. It thus uses the spatial spread of one
event, while Adaptive-LoRa uses the poll history of each Client and needs no
positions.

TDMA with simple gateways has been built. In TS-LoRa devices compute their slot
from an address that the network assigns [36]. Ngo et al. used one SX1278 at the
gateway and three nodes in fixed slots [16]. Our slots have variable length as
in TS-VP-LoRa [37]. ATS-LoRa sizes its frames by an airtime rule, and its nodes
choose their transmission parameters from their positions [38].
The SF rules of the firmware are not a contribution: rate adaptation after
transmission failures [39] and a Kalman filter on the signal-to-noise ratio [40]
are known.

## 4. System model

### Network and frame

One Gateway serves $`N\le128`$ registered Clients. Position $`i=1,\dots,N`$ in
the registry is a fixed Client ID. Frames of $`T_{\mathrm{frame}}=15`$ s are
numbered $`k=1,2,\dots`$ within one Gateway session. The number also advances
when no frame is sent. Figure 1 shows the network.

![Gateway and Clients share one LoRa channel, and one packet is on air at a time](figures/adaptive-architecture.svg)

**Figure 1.** Structure of the network. The selector is the only part that
differs between the two modes.

In a sent frame the packets follow each other on one channel (Figure 2):

1. The Gateway sends a signed Beacon that names the group
   $`\mathcal{S}_k`$, with $`1\le\lvert\mathcal{S}_k\rvert\le G=8`$.
2. Each member that receives the Beacon and holds a payload sends an
   authenticated Request in its own slot at the Request SF
   $`s_i^{\mathrm{R}}`$, which is SF9 or SF10.
3. The Gateway sends a signed Grant for the Requests that it verified. A frame
   without a valid Request ends after the Request slots.
4. The granted Clients send DATA in turn, each at its DATA SF $`s_i`$, SF7 to
   SF10.
5. The Gateway sends a signed bitmap of accepted Clients and retry slots.
   $`N_{\mathrm{r}}=3`$ retry rounds follow, each with up to
   $`G_{\mathrm{r}}=4`$ slots and one bitmap.

![Calendar of one frame with three Clients, drawn to scale](figures/adaptive-frame.svg)

**Figure 2.** One frame to scale, at nominal times. Hatched slots are used only
for DATA that did not arrive.

The Gateway learns two facts about each member: whether a valid Request
arrived, and whether DATA was accepted. Nothing in the packets tells an empty
queue from a lost Beacon or Request. The SF of each Client comes from a separate
rule.

### Objective and limits

$`\Delta_i(t)`$ is the age of Client $`i`$ at the Gateway: time $`t`$ minus the
generation time of its newest accepted sample. $`T_i`$ is its mean reporting
period, which the Gateway does not know. The objective is the mean normalized
age, called age below. An age of 1 means that the data are one reporting
period old.

```math
J=\lim_{T\to\infty}\frac{1}{N\,T}\int_{0}^{T}\sum_{i=1}^{N}\frac{\Delta_i(t)}{T_i}\,\mathrm{d}t .\qquad(1)
```

The runs give the mean over a finite window after the warm-up, which is not a
steady state in the largest scenarios at 1 % duty ([Section
9](#9-threats-to-validity)). $`J`$ weighs each second of age by $`1/T_i`$. This
suits a goal in reporting periods, not a deadline in seconds.

Every sent frame has to satisfy

```math
\begin{aligned}
1\le\lvert\mathcal{S}_k\rvert&\le G,\\
T_{\mathrm{res}}(\mathcal{S}_k)&\le T_{\mathrm{frame}},\\
T_{\mathrm{GW}}(\lvert\mathcal{S}_k\rvert)+T_{\mathrm{wd}}&\le A_{\mathrm{rem}}(t),
\end{aligned}\qquad(2)
```

and the number of sent frames between two polls of a Client has to stay bounded.
$`T_{\mathrm{res}}`$ is the time reserved for control, DATA, retries, guards and
the 0.3 s at the end of the frame. $`T_{\mathrm{GW}}`$ is the airtime of one
Beacon, one Grant and four bitmaps. $`T_{\mathrm{wd}}=2`$ s is the time limit of
the transmit watchdog. It is kept free at each admission and is called the 2 s
reserve below. $`A_{\mathrm{rem}}(t)`$ is the Gateway airtime left under every
active access rule. If the third condition fails, the Gateway skips the frame
and the state of the selection does not change.

At 32 B payload the reservation admits three Clients at SF7, two at SF8 or SF9,
and one at SF10. The exact problem is a partly observed scheduling problem. Its
sources continue to evolve between polls, like restless bandits [41].
The frame and airtime budget couple the choices. Both modes use heuristics
for $`J`$.

## 5. Group selection

### Freshness Mode compared with Rotation Mode

Radio, packets, security, SF rule, airtime limits and Client firmware are the
same. Only the choice of the group in the Gateway differs (Figure 3).

| Part | Freshness Mode | Rotation Mode |
|---|---|---|
| Question for each frame | Which polls lower the age most? | Whose turn is it? |
| Input | SFs, payload limit, results of earlier polls | SFs, payload limit, next position |
| Decision | Overdue Clients first, then the largest index. A Client that does not fit is skipped. | The next Clients of the registry. The first one that does not fit closes the group. |
| State | Five counts and three frame numbers for each Client. Lost at a Gateway restart. | Next position. Starts at the first Client after a Gateway restart. |
| Silent Client | Its productivity rate falls, whatever the cause of the silence. Its age proxy keeps growing and brings it forward again. | Keeps its place and its slots in every sweep |
| Lost poll | The Client can be polled again in one of the next frames. | The Client waits one sweep. |
| Longest wait for a poll | $`R^{*}+N-1`$ sent frames, $`R^{*}=\max(2,2\max W)`$ | $`N`$ sent frames. $`W`$ if DATA and Request SFs stay fixed. |
| Work of the selection | $`O(N\log N+NG)`$ | $`O(G^2)`$ |
| Build | `heltec_freshness` on the Gateway | `heltec_wifi_lora_32_V3_secure`, the default |

A sweep is one pass of Rotation Mode through all Clients, and $`W`$ is its length
in sent frames. Both modes first collect the SFs of all $`N`$ positions.

![Rotation Mode takes the next Clients of the registry. Freshness Mode ranks all Clients and fills the frame.](figures/scheduler-comparison-rules.png)

**Figure 3.** The two rules. The full listing of Freshness Mode is
[Algorithm 1](../../README.md#algorithm-1-gateway-scheduling), and the Client
side is [Algorithm 2](../../README.md#algorithm-2-client-delivery), equal in
both modes.

While all Clients fit in one frame, both modes choose the same group. A test
with one registered Client therefore cannot compare them.

### Estimates from poll results

The Gateway keeps five decayed counts for each position: polls $`n_i`$, polls
that brought a valid Request $`m_i`$, frames between polls $`g_i`$, Requests
$`r_i`$ and accepted DATA $`d_i`$. The first three decay by 1/16 at each poll of
the position, the last two at each Request. All counts start at 0, and the first
poll of a session adds $`k`$ to $`g_i`$.

The Request productivity $`\phi_i=(m_i+0.5)/(n_i+1)`$ is the smoothed share of
polls that brought a valid Request. The mean poll gap is
$`\bar{g}_i=(g_i+g_0)/(n_i+1)`$ with $`g_0=1`$ frame, limited to
$`\tilde{g}_i=\min(\bar{g}_i,W)`$. The limit stops a rarely polled Client from
losing rate only because its own gaps are long. The Gateway computes

```math
\hat{\lambda}_i=\min\!\left(2,\;\max\!\left(10^{-4},\;\frac{-\ln(1-\phi_i)}{\tilde{g}_i}\right)\right).\qquad(3)
```

The productivity rate $`\hat{\lambda}_i`$, limited to $`[10^{-4},2]`$ per frame,
is a proxy for the reporting rate and not an estimate of it. The inversion is
known from web crawling [13]. It is exact for Poisson arrivals with rate
$`\lambda`$, equal gaps $`g`$, an empty queue after each poll and no loss. The
firmware does not meet these conditions:

- The gaps differ, and the inversion uses their mean. With $`\lambda=0.1`$ and
  equally many gaps of 5 and 15 frames it returns 0.088.
- A lost Beacon or Request and a Client without airtime also make a poll
  unproductive. With 80 % of the polls heard the example returns 0.063.
- A sample left in the queue by a failed delivery makes the next poll
  productive without a new arrival.

With $`x_i`$ frames since the last poll, $`q_i=1-e^{-\hat{\lambda}_i x_i}`$ is
the predicted probability that a poll now brings a Request.
$`p_i=(d_i+1)/(r_i+2)`$ is the DATA acceptance, the smoothed share of Requests
that end in accepted DATA. A missed Grant, lost DATA or a refusal by the Gateway
application lowers it. An earlier copy that the application recognizes counts as
accepted.

Both quantities are proxies and do not identify demand and link separately. If a
waiting payload is heard with probability $`p^{\mathrm{R}}`$, a poll is
productive with probability $`p^{\mathrm{R}}(1-e^{-\lambda g})`$. The pairs
$`p^{\mathrm{R}}=0.8`$, $`\lambda g=0.693`$ and $`p^{\mathrm{R}}=1`$,
$`\lambda g=0.511`$ both give 0.4.

Loss also limits the first quantity. Let $`u=\tau_i/T_i`$ be the expected number
of samples in one poll interval $`\tau_i`$. For equal intervals, an empty queue
after each poll, independent losses, no prior and no limits, inverting the
expected share gives

```math
\hat{u}=-\ln\!\left(1-p^{\mathrm{R}}\left(1-e^{-u}\right)\right)\;\longrightarrow\;-\ln\!\left(1-p^{\mathrm{R}}\right)\quad(u\to\infty,\;p^{\mathrm{R}}<1).\qquad(4)
```

Above a few samples in each interval $`\hat{u}`$ hardly depends on $`u`$
(Figure 4b), so Clients with different periods but equal $`p^{\mathrm{R}}`$ and
gaps get similar rates. In the firmware the prior also keeps
$`-\ln(1-\phi_i)`$ below 3.53.

### Priority and packing

$`h_i`$ is the number of frames since the last DATA that the Gateway accepted.
It stands in for the age, which counts from the generation of the sample. A
duplicate after a lost bitmap also resets $`h_i`$, although the data did not
become newer. Under the assumptions of the inversion, the mean age of the newest
waiting sample, given at least one arrival since the last poll, is
$`z_i=1/\hat{\lambda}_i-x_i e^{-\hat{\lambda}_i x_i}/(1-e^{-\hat{\lambda}_i x_i})`$,
limited to $`h_i`$. Before the first poll of a session $`x_i=k`$, and before the
first accepted DATA $`h_i=k+1`$. The index is
$`I_i=\hat{\lambda}_i\,q_i\,p_i\,(h_i^2-z_i^2)`$.

The index multiplies a decrease of the squared age proxy by the predicted
probability $`q_ip_i`$ of an accepted delivery and by $`\hat{\lambda}_i`$, which
takes the place of the unknown $`1/T_i`$. It squares the mean $`z_i`$, while the
expected square of the age $`Z_i`$ of the waiting sample is
$`z_i^2+\mathrm{Var}(Z_i)`$. Even with exact estimates $`h_i^2-z_i^2`$ is thus too
large by $`\mathrm{Var}(Z_i)`$. Equation 1 is also a mean of the age and not of
its square. The rule is therefore a heuristic for Equation 1. The
squared age follows Kadota et al. [12], and the age of the waiting sample
follows Kadota and Modiano [19]. WiFresh squares the difference of the two ages
instead [8]. None of these papers proves a bound for the combination used here.

$`w_i`$ is the number of sent frames since the last poll, or since the session
start before the first poll, counting the frame under decision. A Client is
overdue when $`f_i=\mathbf{1}[w_i\ge R]`$ is 1. The Gateway sorts by
$`\kappa_i=(f_i,\,(1-f_i)I_i,\,w_i,\,-i)`$, compared from left to right, larger
first. Overdue Clients go first, the longest wait before the others. The
settings are decay 1/16, prior gap 1 frame, revisit factor 2.

The Gateway adds the Clients in this order if the group stays within $`G`$ and
$`T_{\mathrm{res}}(\mathcal{S}_k\cup\{i\})\le T_{\mathrm{frame}}`$, and skips the
others. This is a greedy fill and not the best possible group.

### Bound on the wait

**Statement.** Let $`\max W`$ be the largest sweep length that occurs in the
interval, at the DATA and Request SFs of each frame, and
$`R^{*}=\max(2,2\max W)`$. Within one Gateway session with a fixed registry,
Freshness Mode polls every Client within $`R^{*}+N-1`$ sent frames of its last
poll, or of the session start if it was never polled.

**Argument.** A single Client at the largest payload of 64 B and SF10 fits a
frame, which the build checks. The first Client in the order is therefore
always in the group. The threshold $`R=\max(2,2W)`$ of each frame is at most
$`R^{*}`$, so Client $`i`$ is overdue in every frame from $`R^{*}`$ sent frames
after its last poll. From then on only Clients whose last poll was not later
than that of $`i`$ can stand before it. There are at most $`N-1`$. Each sent
frame without $`i`$ polls the first of them, and a polled Client cannot stand
before $`i`$ again while $`i`$ waits. After at most $`N-1`$ such frames $`i`$ is
first and is polled. Because $`W\le N`$, the bound is never above $`3N-1`$, 383
frames for 128 Clients. The proof also holds with the optional pricing of the duty
budget, which is off by default. Pricing keeps overdue Clients first and only
decides how many Clients follow the first one.

**Rotation Mode.** With fixed DATA and Request SFs the gap is $`W`$ sent frames.
If an SF changes, the gap can exceed every $`W`$ of the interval, but it is at
most $`N`$: the position only moves forward, so each sent frame between two polls
of a Client serves at least one of the other $`N-1`$ Clients, and each of them
once. A Client that did not answer two polls gets an SF10 Request slot, so this
also happens with fixed DATA SFs.

**Scope.** A frame counts when the Gateway saw its Beacon leave the radio in
time. The bound does not cover seconds, because a duty limit delays frames, and
not deliveries, because a poll can fail. A restart starts a new session.

### Cost

The estimates take one logarithm and at most two exponentials for each Client
and frame, the sort $`O(N\log N)`$, and the sweep length and packing $`O(NG)`$.
The history takes 32 B for each position, 4,096 B in total, in both modes. One
selection with 128 Clients took 82.6 µs in the mean on a host computer
([log](../../logs/test/iteration-058-selection-bench.log)). The time on the
ESP32-S3 is NOT MEASURED.

### Closed form and reference

Equation 5 approximates Rotation Mode under load. It assumes that every poll
finds a sample, that the polls of a Client are $`\tau`$ apart, that each poll
delivers with a constant probability $`\pi_i`$ independent of the others, and
that the age of the sample does not depend on the time between deliveries.
$`\psi`$ is the mean age of the newest sample in periods, 1/2 for periodic and 1
for Poisson reports, and $`T_{\mathrm{D}}`$ one common time from frame start to
the end of DATA, set to 5 s in Figure 4a. Then

```math
J_{\mathrm{ROT}}=\psi+\frac{1}{N}\sum_{i=1}^{N}\frac{1}{T_i}\left(T_{\mathrm{D}}+\tau\left(\frac{1}{\pi_i}-\frac{1}{2}\right)\right).\qquad(5)
```

The assumptions fail when a poll finds an empty queue, when losses come in
bursts and when the duty limit defers frames.

As a reference, assume that the Gateway knows $`T_i`$ and $`\pi_i`$ and can
space the deliveries of each Client evenly. $`Y_i`$ is the time between two
deliveries and $`b`$ the number of polls in one second. Minimizing the age
under the poll budget $`\sum_i 1/(\pi_i\mathrm{E}[Y_i])=b`$ gives

```math
\mathrm{E}[Y_i]\propto\sqrt{\frac{T_i}{\pi_i}},\qquad
J_{\mathrm{REF}}=\psi+\frac{T_{\mathrm{D}}}{N}\sum_{i=1}^{N}\frac{1}{T_i}+\frac{1}{2Nb}\left(\sum_{i=1}^{N}\frac{1}{\sqrt{\pi_i T_i}}\right)^{2}.\qquad(6)
```

This is the optimum of a relaxed problem without a frame calendar. It is not a
lower bound for a real rule, which can also poll just after a new sample appears.

![The closed form for Rotation Mode follows the simulation. The inverted value û flattens above a few samples in one poll interval.](figures/scheduler-comparison-theory.png)

**Figure 4.** (a) Equation 5 against the simulation, one point for each
scenario. The poll rate is that of the run. (b) Equation 4 for the SF7 links of
the model: the inverted value û flattens above a few samples in one poll
interval. Source: iteration 088 and `tools/scheduler_comparison.py`.

## 6. Experimental design

Within a seed both modes get the same reporting times, links, channel draws and
frame rules. The seed is the unit of analysis, and every comparison is paired.
The main evidence is a baseline study and a second plan, both of iteration 088
and both fixed before their runs. They follow the table of the rules below. The
next table describes the other runs.

| | Fixed-SF grid (`MODEL`) | Evaluation plans (`MODEL`) | State machines (`HOST_SM`) |
|---|---|---|---|
| Iteration | 088 | 066, with 073 and 076 for 1 % duty | 066, repeated in 067 |
| Clients | 16, 64, 128 | 8 to 128, base 16 | 10 |
| Reporting | Equal periods of 300 s; 60 s for 3 of 16, 12 of 64 or 25 of 128 Clients and 900 s for the others; log-uniform from 60 to 3,600 s, periodic or Poisson | 60 s for 20 % and 900 s for 80 % as base. Variants: equal, log-uniform, Poisson, bursty, one quarter and one tenth of the periods | 30 s for 2 and 300 s for 8 Clients |
| SF | All SF7, or drawn with probabilities 0.4, 0.3, 0.2 and 0.1 for SF7 to SF10 | Firmware SF rule `LEGACY`. Others as repeats | `LEGACY`, 5 dB SNR |
| Duty limit | None, or 1 % with the 2 s reserve | None, 1 % or 10 % nominal | None |
| Scenarios | 48, all combinations | 18 scheduling, 11 SF, 12 robustness, 6 validation | 12 |
| Length | 24 h without a duty limit, 168 h with it | 24 h | 160 frames |
| Warm-up, not counted | First fifth | First fifth, or 3 h | First quarter |
| Seeds | 20 | 10 to 60 | 10 |

The two models have different channels. Both decide each packet by a logistic
curve of the SNR with random fading of 1 dB, and neither is fitted to measured
links.

| Channel | Fixed-SF grid | Evaluation plans |
|---|---|---|
| SNR of a link | 2 to 6 dB above the threshold of its SF | Set by the scenario, 1 dB fading for each frame |
| Interference | 3 % loss in good frames and 65 % in bad ones. Bad spells hit all Clients at once, last 5.6 frames in the mean and cover 16.3 % of the time. | None in the base case. Some scenarios add bursts, blockage or loss of control packets. |
| Launch | No random error. Beacon and Grant start 240 ms after their nominal time, the latest that the reservation allows. | Exactly at the slot, or with a random error |

A Client keeps only its newest sample, unlike the stock firmware ([Section
9](#9-threats-to-validity)). The fixed-SF grid takes over new samples at the
Beacon, the firmware until the Request. [Grid
model](../../tools/freshness_model.cpp), [engine
reference](../../tools/experiments/engine/README.md)

The fixed-SF grid and the second plan of iteration 088 keep the 2 s reserve of
the firmware: a frame or a packet is admitted only if its airtime plus 2 s is
left. Iterations 066, 073 and 076 and the baseline study of iteration 088 do not
model the reserve. Their values under a duty limit are called nominal. Ages at
1 % duty are therefore compared only within one study. Both
models charge the airtime of a packet when its transmission ends. The firmware
charges the time from the start call to standby, which is at least the airtime.
The difference is NOT MEASURED, so a board can send fewer frames than the model.

Further rules serve as references or remove one part of Freshness Mode:

| Rule | Selection |
|---|---|
| `FR_UNIFORM` | Freshness Mode with rate weight 1 in place of $`\hat{\lambda}_i`$. It still uses $`\hat{\lambda}_i`$ in $`q_i`$ and $`z_i`$. |
| `FR_NO_LEARN` | Freshness Mode with $`q_i=1`$, keeping the learned weight, $`z_i`$ and $`p_i`$ |
| `FR_COST` | Freshness Mode with the index divided by the slot time of the Client |
| `FR_NO_REVISIT` | Freshness Mode without the rule that overdue Clients go first |
| `FR_NO_GUARD` | Freshness Mode without the limit $`W`$ on the mean poll gap |
| `MAX_AGE` | Longest time since accepted DATA first. No learning. |
| `MAX_NORM_AGE` | The same time divided by the reporting period, which this rule knows |
| `EDF_DEADLINE` | Earliest deadline first, with known deadlines |
| `LRP_SKIP` | Least recently polled Client first. A Client that does not fit is skipped. No learning. |
| `WF_SILENT_LOSS` | The WiFresh index [8], changed by this project so that silence counts as a loss. Balci et al. estimate the reliability in a similar way for their comparison [3]. One estimate for each Client, no rate weight, no bound on the wait. |
| `MW_PERIOD` | Max-Weight rule after Kadota and Modiano [19]. It knows the periods and which Clients are absent. |
| `QUEUE_GREEDY` | Largest expected decrease of the normalized age first. It sees the queue and the sample times of every Client. |
| `ALOHA` | Clients send at random without control, feedback or retry, all at the largest SF that any Client needs |

The baseline study of iteration 088 (`MODEL`) compares both modes with
`LRP_SKIP`, `MAX_AGE`, `WF_SILENT_LOSS`, `MW_PERIOD`, `QUEUE_GREEDY` and a
candidate rule that [RQ2](#rq2-cost) describes. It has 24 scenarios: 16, 64 or
128 Clients with periods of 60 and 900 s, adaptive SFs, no duty limit or 1 %
nominal. A run covers 24 h without a limit and 168 h at 1 %, as in the second
plan. Either all Clients answer, or about 10 % or 25 % never do, or about 10 %
stop after two hours. An absent Client stays registered, and all ages count live
Clients only.
[Plan](../../tools/experiments/configs/iteration_088_baselines.json)

A second plan of iteration 088 (`MODEL`, 40 new seeds) answers two open
questions. The first part compares Freshness Mode, `FR_UNIFORM` and
`WF_SILENT_LOSS` when all Clients answer. In the second part about 10 % of the
Clients are switched off for 6 h, or for 48 h with 64 Clients at 1 % duty, and
then boot again. Three of its eight scenarios have weak links: half of the
Clients start 3 dB above the SF7 threshold and half 3 dB above the SF10
threshold, so control packets at SF9 are often lost. The 1 % values include the
2 s reserve. A third part repeats three rules in the 1 % scenarios of the
baseline study with the reserve and with the same seeds. It is a sensitivity
check and no new evidence.
[Plans](../../tools/experiments/configs/STUDY_PLANS.md#iteration-088-weight-return-and-transmit-reserve)

The primary outcome is $`J`$. Differences are Freshness Mode minus Rotation
Mode, with two-sided 95 % Student t intervals of the paired differences in
brackets. The interval estimates the mean difference in one scenario and is not
adjusted for the number of scenarios. The Wilcoxon signed-rank test asks whether
the paired differences are symmetric around zero. The Holm adjustment applies to
these tests. In the fixed-SF grid the comparisons with Rotation Mode and the
rate-weight ablation each use a family of 48 scenarios. The joint comparison
across six rules (`MAX_AGE`, `FR_NO_LEARN`, `FR_COST`, `FR_UNIFORM`,
`FR_NO_REVISIT`, `FR_NO_GUARD`) uses 288 tests. In the evaluation plans a family
contains all metrics, scenarios and contrasts of one group.

A scenario of the evaluation plans stops when the interval of $`J`$ for every
compared policy has a half-width of at most 5 % of the reference mean, or at 60
seeds. In iteration 066, 19 of 47 scenarios met that target. Neither intervals
nor tests are corrected for this rule, so these runs are exploratory. The rule
looks at the width of an interval and not at its sign.

A scenario is one configured cell of a plan. To count distinct age scenarios,
the report matches the seed sets and compares the two modes' mean ages for
each seed to within $`10^{-9}`$ periods.

| Runs | Plan committed to Git before the run | Note |
|---|---|---|
| Fixed-SF grid | No | Iteration 088 repeats iterations 058 and 087 with the same seeds on a corrected model, which charges each packet at its slot (ERR-164) keeps the 2 s reserve (ERR-165) and sends no DATA without a Grant (ERR-169). Seeds 1 to 10 also set the limit on $`\bar{g}_i`$ and rejected the cost divisor. Seeds 11 to 20 set nothing. |
| Evaluation and validation plans | Yes, before iteration 059 | Iteration 066 repeats them with the same seeds after firmware changes, so it is no independent validation. |
| Iteration 068 | Yes | The plan names two frame formats for a duty limit, with criteria for age, delivery and the worst Client. Its seeds are those of iteration 066. |
| Iteration 073 | Yes | Joint test of age and service. The stopping rule above applied and ended it at ten seeds. |
| Iteration 076 | Yes | Ten seeds fixed in the plan, with the bootstrap interval. The engine of the run had uncommitted changes. |
| Iteration 088, weight and return | Yes | 40 new seeds fixed, one Holm family of 144 tests. The repeat with the reserve uses the seeds of the baseline study. |
| Iteration 088, baselines | Yes | 40 seeds fixed. The Holm family has 336 tests for each metric. A pilot with other seeds had suggested the answers. `WF_SILENT_LOSS` was added after a first run had started and before any metric was read. |
| State machines | No | |
| Groups by regime, and RQ3 with adaptive SF | No | Chosen after the runs |

A plan counts as fixed before the run when its commit is older than the start
time in the run manifest. Both times come from the project's own computer. No
outside registry was used.

[Study plans](../../tools/experiments/configs/STUDY_PLANS.md),
[commands](EXPERIMENTS.md)

## 7. Results

### RQ1. Age

**Planned studies (`MODEL`, iteration 088).** With all Clients present
Freshness Mode had the lower mean age in all six scenarios of both plans, with
adjusted p < 0.05. Both plans use 40 seeds, periods of 60 and 900 s and the SF
rule of the firmware. At 1 % duty the first plan is nominal and the second keeps
the 2 s reserve.

| Clients, duty limit | First plan: Rotation, Freshness | Difference [95 % interval] | Second plan: Rotation, Freshness | Difference [95 % interval] |
|---|---:|---:|---:|---:|
| 16, none | 0.881, 0.713 | −0.168 [−0.195, −0.141] | 0.976, 0.775 | −0.201 [−0.231, −0.171] |
| 64, none | 1.991, 1.292 | −0.699 [−0.743, −0.655] | 2.094, 1.354 | −0.740 [−0.794, −0.686] |
| 128, none | 2.987, 2.140 | −0.848 [−0.894, −0.802] | 3.156, 2.271 | −0.885 [−0.941, −0.829] |
| 16, 1 % | 8.82, 7.72 | −1.10 [−1.45, −0.75] | 11.12, 9.25 | −1.87 [−2.44, −1.30] |
| 64, 1 % | 31.50, 25.77 | −5.73 [−6.65, −4.81] | 33.46, 26.91 | −6.55 [−7.49, −5.61] |
| 128, 1 % | 62.76, 49.48 | −13.28 [−15.99, −10.56] | 67.60, 52.41 | −15.19 [−18.72, −11.66] |

The first plan compares more rules.
[Summary](../../logs/test/iteration-088-baselines-summary.txt)

| Clients, duty limit | Rotation Mode | `LRP_SKIP` | `MAX_AGE` | `WF_SILENT_LOSS` | Freshness Mode | `MW_PERIOD` | `QUEUE_GREEDY` |
|---|---:|---:|---:|---:|---:|---:|---:|
| 16, none | 0.881 | 0.829 | 1.719 | 1.019 | 0.713 | 0.690 | 0.594 |
| 64, none | 1.991 | 1.775 | 1.900 | 1.655 | 1.292 | 1.157 | 1.266 |
| 128, none | 2.987 | 2.604 | 2.472 | 2.393 | 2.140 | 1.798 | 2.129 |
| 16, 1 % nominal | 8.82 | 8.60 | 7.98 | 7.61 | 7.72 | 7.07 | 6.93 |
| 64, 1 % nominal | 31.50 | 29.23 | 26.82 | 25.30 | 25.77 | 17.81 | 21.17 |
| 128, 1 % nominal | 62.76 | 57.65 | 52.61 | 49.35 | 49.48 | 33.44 | 51.93 |

After the adjustment Freshness Mode was younger than `LRP_SKIP` in all six
scenarios and than `MAX_AGE` in five, with one inconclusive. `LRP_SKIP` reached
20 to 45 % of the gain over Rotation Mode without learning. `MW_PERIOD`, which
knows the periods, was younger in all six, and Freshness Mode was 3.3 to 48.0 %
older than it. `QUEUE_GREEDY`, which sees the queues, was younger than Freshness
Mode in three, older in one and inconclusive in two. Freshness Mode was younger
than `WF_SILENT_LOSS` without a duty limit, and no difference was shown at 1 %
duty. The 95th percentile of the age was lower than in Rotation Mode in all six,
for example 8.15 against 13.01 with 128 Clients and no duty limit, and 268.2
against 294.5 at 1 % nominal duty.

**Adaptive SFs (`MODEL`, iteration 066).** The scenario with a 0.1 % limit
admits no frame. The 17 feasible scheduling scenarios hold 14 distinct ones,
because two deadline variants do not change the age and the 1 % budget of the
model equals the 1 % profile. The robustness plan has four more scenarios with
random launch errors. They are not counted, because the engine loses every early
packet ([Section 9](#9-threats-to-validity)). Its three clock-drift cases differ
from the base mean by less than 0.001 periods.
[Runs](../../logs/test/iteration-066-experiments/)

| Plan | All scenarios: lower, higher, inconclusive | Distinct ones: lower, higher, inconclusive | Change of the age | Adjusted p < 0.05 in all: lower, higher |
|---|---:|---:|---:|---:|
| Scheduling | 17: 16, 1, 0 | 14: 13, 1, 0 | −35.5 to +8.4 % | 16, 0 |
| SF rules | 11: 10, 0, 1 | 11: 10, 0, 1 | −31.0 to −0.2 % | 9, 0 |
| Robustness, without random launch errors | 8: 8, 0, 0 | 8: 8, 0, 0 | −20.0 to −18.2 % | 3, 0 |
| Validation, other seeds | 6: 6, 0, 0 | 6: 6, 0, 0 | −32.0 to −5.4 % | 3, 0 |

| Scheduling scenario | Rotation Mode | Freshness Mode | Difference [95 % interval] | Seeds |
|---|---:|---:|---:|---:|
| Base, 16 Clients, no duty limit | 0.933 | 0.741 | −0.191 [−0.211, −0.172] | 60 |
| 128 Clients, no duty limit | 3.205 | 2.283 | −0.922 [−0.989, −0.855] | 40 |
| 128 Clients, 1 % duty (nominal) | 59.14 | 55.51 | −3.63 [−4.93, −2.34] | 50 |
| 16 Clients, 10 % duty (nominal) | 1.478 | 1.602 | +0.124 [0.067, 0.182] | 60 |

The loss at 10 % duty is not significant after the adjustment. There Freshness
Mode sent 143.7 frames in an hour against 168.4. A likely reason is that more of
its frames carry Requests and then cost a Grant and four bitmaps. The build
option `ADAPTIVE_LORA_GATEWAY_DUTY_PRICING=1` weighs this airtime. In iteration
064 (`MODEL`, 16 Clients, nominal duty) it lowered the age of Freshness Mode by
0.116 [0.064, 0.169] at 10 % duty and by 0.288 [0.091, 0.485] at 1 %, the second
not significant after the adjustment. It missed its criterion, because at 10 %
no gain over Rotation Mode was shown, +0.031 [−0.027, 0.089]. The run came from
a tree with uncommitted changes.
[Log](../../logs/test/iteration-064-duty-ratio.log)

Against other rules of iteration 066 the distinct scenarios count as follows.
For `EDF_DEADLINE` there are 16, because the deadlines matter to it.
[Summary](../../logs/test/iteration-066-results-summary.txt)

| Freshness Mode against | Lower | Higher | Inconclusive |
|---|---:|---:|---:|
| `MAX_AGE` | 12 | 0 | 2 |
| `EDF_DEADLINE`, known deadlines | 12 | 3 | 1 |
| `MAX_NORM_AGE`, known periods | 7 | 6 | 1 |
| `ALOHA`, both with fixed SFs | 10 | 3 | 1 |

The three scenarios lost to `ALOHA` are those with a duty limit. `ALOHA` had a
higher delivery ratio in 14 of all 17 scenarios, a lower one in one and an
inconclusive difference in two.

**Firmware state machines (`HOST_SM`).** The intervals favor Freshness Mode in
all 12 scenarios for the age and for the delivery ratio, without adjustment for
multiple comparisons. Launch delays of 8, 24 and 40 ms change the mean ages by
about 0.0001 or less, so the first row joins four scenarios.
[Intervals](../../logs/test/iteration-066-host-summary.csv)

| Scenario | Age, Rotation Mode | Age, Freshness Mode | Difference [95 % interval] | Delivery ratio, Rotation, Freshness |
|---|---:|---:|---:|---:|
| No added loss, or launch 8 to 40 ms late | 0.783 | 0.645 | −0.137 [−0.166, −0.108] | 0.634, 0.990 |
| 10 % control loss | 0.934 | 0.740 | −0.194 [−0.239, −0.149] | 0.563, 0.845 |
| 30 % control loss | 1.669 | 1.177 | −0.492 [−0.678, −0.306] | 0.380, 0.464 |
| 10 % DATA loss | 0.781 | 0.646 | −0.135 [−0.164, −0.105] | 0.634, 0.990 |
| 30 % DATA loss | 0.840 | 0.760 | −0.080 [−0.103, −0.057] | 0.592, 0.809 |
| Gateway restart | 0.783 | 0.675 | −0.108 [−0.142, −0.074] | 0.634, 0.982 |
| Client restarts | 0.788 | 0.647 | −0.140 [−0.166, −0.115] | 0.630, 0.984 |
| Launch 120 ms late | 0.939 | 0.762 | −0.177 [−0.191, −0.163] | 0.545, 0.813 |
| Two Clients blocked for 10 frames | 0.828 | 0.691 | −0.137 [−0.165, −0.109] | 0.616, 0.937 |

**Answer.** Hypothesis 1 is supported against Rotation Mode. The main evidence is
the 12 scenarios of the planned studies, with an age 12.5 to 35.3 % lower. Both
plans contained this comparison but named no hypothesis for it. The runs with
adaptive SFs agree in 13 of 14 distinct scheduling scenarios, and so do the host
tests. Hypothesis 1 is not supported at 10 % duty. Freshness Mode is not the best
rule: the rules that know the periods were younger in all six planned scenarios
(`MW_PERIOD`) and in 6 of 14 (`MAX_NORM_AGE`).

### A signed frame with less control

The strongest result against the method concerns the frame and not the choice of
Clients. The six Gateway packets of a frame with three Clients take 3.713 s, of
which signatures are 46 % and the four bitmaps 62 % (`ANALYTICAL`). A plan of
iteration 068 (`MODEL`, nominal duty), committed before its run, compared this
frame with a fixed calendar. There one signed packet carries the schedule and
the acknowledgments of the previous round, and every Client has its own DATA
slot in each round. TS-LoRa already sends the acknowledgments of a round and the
start of the next one in a single packet, without a signature [36]. The table
gives the four scenarios without added control loss, with provisioned and fixed
SFs in all columns.
[Summary](../../logs/test/iteration-068-duty-initial-summary.log),
[plan](../../tools/experiments/configs/STUDY_PLANS.md)

| Clients, duty limit | Rotation Mode | Freshness Mode | `ALOHA` | Fixed calendar |
|---|---:|---:|---:|---:|
| 16, 1 % | 9.41 | 8.06 | 1.33 | 0.80 |
| 128, 1 % | 58.73 | 53.07 | 2.34 | 0.96 |
| 16, 10 % | 1.45 | 1.56 | 1.11 | 0.61 |
| 128, 10 % | 7.26 | 6.19 | 2.50 | 0.75 |

Except for 128 Clients at 10 %, the first three columns repeat runs of iteration
066 with the same seeds. The calendar was younger than Freshness Mode in all
eight scenarios with a duty limit, four of them with 10 % added control loss.
With 128 Clients at 1 % its delivery ratio was 0.572 against 0.010.

A Gateway without a duty limit could use the same calendar. The plan did not
test that: there its calendar rule falls back to the poll frame. An unplanned
comparison over the common seeds sets the calendar of the 10 % limit against
Freshness Mode without a limit. The calendar was younger in all four scenarios,
for example 0.603 against 0.688 with 16 Clients and 0.740 against 2.179 with 128.
Even at 1 % it was younger with 128 Clients, 0.966 against 2.179, but older with
16, 0.783 against 0.688. `ALOHA` was younger than Freshness Mode without a limit
only with 128 Clients and 10 % added control loss, 2.489 against 3.146. With 128
Clients the frame format thus changed the age more than the choice of the Clients
did, with and without a duty limit.

The calendar is a model with provisioned SFs and no clock drift, and it is not in
the firmware. It met the numerical criteria of its plan but cannot change the SF
of a Client, which the plan also required. A version that can
(`DUTY_ADR_CALENDAR`, second plan, other seeds) had an age of 3.42 against 57.14
with 128 Clients at 1 %, and missed the criteria for the age and for the worst
Client in some scenarios. A signed window in which Clients send at random had
2.34 with 128 Clients at 1 % and missed the criteria at 10 %. A shorter feedback
phase and other bitmaps were modeled earlier, and each missed a criterion set
before the test ([open work](../agents/STATE.md#on-the-host)).
[Second summary](../../logs/test/iteration-068-duty-adaptive-summary.log)

### RQ2. Cost

**Wait for a poll.** The [bound](#bound-on-the-wait) holds for every channel. It
is $`R^{*}+N-1`$ sent frames against $`N`$ in Rotation Mode. The planned studies
did not record the wait for a poll. The [fixed-SF grid](#sensitivity-fixed-sfs)
did.

**Gap between deliveries (`MODEL`).** The longest gap was 29 to 63 % shorter than
in Rotation Mode in all 12 planned scenarios with all Clients present. In the
first plan it was longer than with `MAX_AGE` in all six and than with
`WF_SILENT_LOSS` in five.

**Transmit time.** In iteration 066 (`MODEL`) Clients transmitted more in all 17
scenarios, by 1.5 to 68.6 %, median 22.0 %, and the Gateway in 13 of 17, median
+5.4 %. In the state machines (`HOST_SM`) Clients transmitted 20 to 53 % more and
the Gateway 11 to 46 % more in all 12 scenarios. Energy is NOT MEASURED.

**Service at 1 % nominal duty with 128 Clients (`MODEL`).** The plan of iteration
073 set a joint test: a lower age, no Client with a gap of ten of its periods or
more, and no pair of runs with an older oldest Client, a longer delivery gap or a
longer recovery. The age was lower, 65.16 against 70.18, but the test failed,
because all 128 Clients had a gap of at least ten of their periods in both modes.
In iteration 076, with 10 % control loss, the difference was −6.36 [−11.04, −2.29]
without a Gateway restart and −3.14 [−6.50, 0.02] with one. Neither is significant
after the adjustment. [073](../../logs/test/iteration-073-model-stats.csv),
[076](../../logs/test/iteration-076-model-stats.csv)

**Absent Clients (`MODEL`, first plan).** The age proxy of a Client that never
answers grows without limit, passes that of live Clients and takes polls from
them. Two absent of 16 Clients got 58 % of the polled positions without a duty
limit, against 12.5 % in Rotation Mode. The table gives the mean age of the live
Clients, Freshness Mode minus Rotation Mode, for Clients that stay away to the
end of the run.

| Clients, duty limit | About 10 % absent | 25 % absent | About 10 % absent from hour 2 |
|---|---:|---:|---:|
| 16, none | +0.298 | +0.369 | +0.241 |
| 64, none | +0.712 | +0.707 | +1.029 |
| 128, none | −0.688 | −0.698 | +0.990 |
| 16, 1 % nominal | −0.082, inconclusive | −0.549 | +0.174 |
| 64, 1 % nominal | −6.129 | −6.271 | −5.634 |
| 128, 1 % nominal | −12.897 | −13.017 | −12.982 |

The live data were older in 8 of 18 scenarios after the adjustment. In the seven
without a duty limit they were 27 to 52 % older. The eighth, +0.174 with 16
Clients, has a t interval that includes zero, and with the 2 s reserve it became
−0.046 and inconclusive. No other of the 21 planned tests at 1 % duty that were
repeated with the reserve changed its result. The 95th percentile of the live age
was higher than in Rotation Mode in 7 scenarios, lower in 9 and inconclusive in
2.

`LRP_SKIP` is less sensitive to absent Clients. Over these 18 scenarios it was
younger than Rotation Mode in 14 and inconclusive in 4, and against Freshness
Mode it was younger in 9 and older in 9. `MAX_AGE` and `WF_SILENT_LOSS` have no
bound on the wait. They gave about two thirds or more of the polled positions to
the absent Clients and were older than Rotation Mode in all 18, with live data
71 to 1,453 and 18 to 206 periods old.

**Return of absent Clients (`MODEL`, second plan).** Each cell gives Rotation
Mode, Freshness Mode and a candidate rule, which takes the priority from a Client
after three unanswered polls and 2,700 s without a Request.
[Summary](../../logs/test/iteration-088-second-summary.txt)

| Clients, duty limit | Age of the others during the absence | After the return | First delivery of a returned Client, s |
|---|---:|---:|---:|
| 16, none | 0.97, 1.12, 0.75 | 0.98, 0.80, 0.77 | 544, 456, 580 |
| 64, none | 2.08, 1.65, 1.21 | 2.08, 1.41, 1.28 | 938, 689, 1,059 |
| 128, none | 3.08, 2.50, 2.20 | 3.18, 2.14, 2.17 | 1,236, 767, 1,493 |
| 16, none, weak links | 1.50, 1.84, 1.05 | 1.54, 1.15, 1.08 | 1,022, 538, 738 |
| 64, none, weak links | 4.24, 2.97, 2.39 | 4.00, 2.69, 2.54 | 2,307, 1,075, 1,855 |
| 16, 1 % with reserve | 11.71, 9.16, 9.06 | 11.19, 8.64, 8.98 | 5,361, 4,431, 6,428 |
| 64, 1 % with reserve | 34.45, 29.44, 29.37 | 33.65, 26.00, 27.24 | 14,550, 5,689, 16,480 |
| 64, 1 % with reserve, weak links | 79.56, 52.99, 64.26 | 70.90, 47.31, 58.14 | 32,490, 12,640, 33,230 |

During the absence Freshness Mode made the others older than Rotation Mode with
16 Clients only. The plan expected this also for 64 and 128 Clients without a
duty limit, and that expectation is rejected for an absence of 6 h. After the
return the others were younger in all eight scenarios. No run varied the length
of the absence alone.

The candidate was younger than Rotation Mode in all 26 scenarios with absent
Clients of both plans. It missed its planned limit, an age within 2 % of that of
Freshness Mode with all Clients present, in 4 of 6 scenarios, and a returned
Client waited longer than in Freshness Mode in all eight. It is not in the
firmware.

**Answer.** Hypothesis 2a is supported by the proof, and no recorded gap exceeded
the bound. The price is a longer bound and more transmit time of the Clients.
Hypothesis 2b is not supported in 8 of 18 nominal scenarios with lasting absence,
7 with the reserve, and in 2 of 8 with a return, both with 16 Clients.

### RQ3. Value of the rate weight

`FR_UNIFORM` replaces only the factor $`\hat{\lambda}_i`$ of the index by 1. The
rate still acts through $`q_i`$ and $`z_i`$, so this tests the weight and not
all learning. `WF_SILENT_LOSS` has one estimate for each Client and no weight.
Each cell gives the normalized age and the age in seconds with all Clients
present (`MODEL`, second plan).
[Summary](../../logs/test/iteration-088-second-summary.txt)

| Clients, duty limit | `WF_SILENT_LOSS` | `FR_UNIFORM` | Freshness Mode |
|---|---:|---:|---:|
| 16, none | 1.135, 430 s | 0.996, 428 s | 0.775, 436 s |
| 64, none | 1.717, 533 s | 1.666, 583 s | 1.354, 596 s |
| 128, none | 2.488, 899 s | 2.406, 763 s | 2.271, 810 s |
| 16, 1 % with reserve | 9.35, 2,409 s | 9.36, 2,386 s | 9.25, 2,394 s |
| 64, 1 % with reserve | 26.44, 6,752 s | 26.69, 6,830 s | 26.91, 6,855 s |
| 128, 1 % with reserve | 51.61, 12,811 s | 52.62, 13,034 s | 52.41, 12,986 s |

**Weight.** Without a duty limit the weight lowered the normalized age and raised
the age in seconds in all three scenarios. It made up 61 to 86 % of the
difference in normalized age between Freshness Mode and `WF_SILENT_LOSS`. At 1 %
duty it had no detected effect.

**Second estimate.** `FR_UNIFORM`, with two estimates, was younger than
`WF_SILENT_LOSS` in 3 of 12 comparisons after the adjustment, older in 4 and
inconclusive in 5. The plan expected it to be younger. The rules also differ in
the use of the age of the waiting sample. At 1 % duty with 64 and 128 Clients
Freshness Mode was older than `WF_SILENT_LOSS`, by 103 and 174 s. The 95 %
intervals of the normalized age, +0.478 ± 0.461 and +0.797 ± 0.654 periods, also
favored `WF_SILENT_LOSS`, with adjusted p-values of 0.78 and 0.60.

**Iteration 066 (`MODEL`, unplanned analysis).** The weight lowered the age in 9
of 14 distinct scheduling scenarios, by 5.5 to 28.3 % of the Rotation Mode age,
was inconclusive in 3 and raised it in 2: at 10 % duty by 23.1 % [17.9, 28.3] and
at one tenth of the periods by 4.5 % [1.1, 7.9]. Without the weight the rule was
younger than Rotation Mode at 10 % duty. Dividing the index by the slot time
(`FR_COST`) raised the age in 12 of all 17 scenarios, in two after the
adjustment, and lowered it in none. The firmware does not use it.

**Answer.** Hypothesis 3 is supported without a duty limit and not supported at
1 % duty. In the planned test the weight lowered the normalized age in all three
scenarios without a limit and in none of three at 1 %, where all three intervals
include zero. The planned hypothesis that two estimates without the weight are
better than one was rejected in 9 of 12 comparisons.

### Sensitivity: fixed SFs

A second model without a plan varies the reporting pattern and fixes the SFs. It
has 48 scenarios with 20 seeds each. The table counts the scenarios in which the
age of Freshness Mode was lower, higher or inconclusive against the named rule,
by the paired 95 % interval.
[Log](../../logs/test/iteration-088-grid-report.log)

| Regime | Scenarios | Against Rotation Mode | Reduction of the age | Against `MAX_AGE` | Against `FR_UNIFORM` |
|---|---:|---:|---:|---:|---:|
| No duty limit, unequal periods | 18 | GRID-PENDING-1 | GRID-PENDING-2 | GRID-PENDING-3 | GRID-PENDING-4 |
| No duty limit, equal periods | 6 | GRID-PENDING-5 | GRID-PENDING-6 | GRID-PENDING-7 | GRID-PENDING-8 |
| 1 % duty, 16 Clients | 8 | GRID-PENDING-9 | GRID-PENDING-10 | GRID-PENDING-11 | GRID-PENDING-12 |
| 1 % duty, 64 and 128 Clients | 16 | GRID-PENDING-13 | GRID-PENDING-14 | GRID-PENDING-15 | GRID-PENDING-16 |

Freshness Mode was older than Rotation Mode in GRID-PENDING-17.

`MAX_AGE` at 1 % duty with 64 or 128 Clients: GRID-PENDING-18 (mean, oldest
Client, longest time between two polls).

Longest wait for a poll, both modes, and the share of the bound: GRID-PENDING-19.

Transmit time of Clients and Gateway: GRID-PENDING-20.

Without the bound on the wait (`FR_NO_REVISIT`), without the limit on the mean gap
(`FR_NO_GUARD`) and without learning (`FR_NO_LEARN`): GRID-PENDING-21.

Equation 5 against Rotation Mode, and the reference of Equation 6 against
Freshness Mode: GRID-PENDING-22. Equation 5 takes the poll rate from the same run,
so this validates neither the channel nor a prediction made without the run.

![Age relative to Rotation Mode, change caused by the rate weight, age with MAX_AGE relative to Freshness Mode, and longest wait for a poll](figures/scheduler-comparison-results.png)

**Figure 5.** (a) Age relative to Rotation Mode against the number of samples
that arrive for each poll in Rotation Mode. (b) Age of `FR_UNIFORM` minus age of
Freshness Mode, in percent of the Rotation Mode age. (c) Age of `MAX_AGE` minus
age of Freshness Mode at 1 % duty, in percent of the Freshness Mode age. Below
zero, `MAX_AGE` is younger. (d) Longest wait of any run, including the wait
before the first poll and a wait still open at the end, with the largest bound.
Points in panels (a) to (c) are means over 20 seeds with 95 % intervals.
Source: GRID-PENDING-23.

### RQ4. Results on air

NOT MEASURED. No radio run compares the modes. [Section
10](#10-feasibility-for-an-industrial-installation) describes the first study.
Its two boards can decide hypothesis 4a only. Hypothesis 4b stays open until
eight live Clients exist.

## 8. Discussion

### Which mode to use

| Situation | Mode | Reason |
|---|---|---|
| All Clients fit in one frame | Either | Both choose the same group. |
| More Clients than fit, all reachable, mean age matters | Freshness Mode | Lower age than Rotation Mode in all 12 planned scenarios. A fixed calendar was younger still in the model of iteration 068, in an unplanned comparison also without a duty limit, but it is [not in the firmware](#a-signed-frame-with-less-control). |
| The longest wait must be short and easy to state | Rotation Mode | At most $`N`$ sent frames against $`R^{*}+N-1`$ |
| Some Clients may stay away for good, no duty limit | Rotation Mode, or remove them from the registry | The live data were older with Freshness Mode in 7 of 9 such scenarios. |
| Some Clients may be off for hours | Freshness Mode, but Rotation Mode with about 16 Clients and no duty limit | An absence of 6 h made the others older only with 16 Clients. |
| A simple rule is wanted, or Clients may stay away | `LRP_SKIP`, not in the firmware | It was younger than Rotation Mode in 19 of the 24 scenarios of the first plan and older in none. |
| The reporting periods are known | Neither uses them yet | `MW_PERIOD` had the lower age in all six scenarios. |
| A duty limit with many Clients | Neither | The data are tens of periods old. The present frame can deliver most samples only when each Client reports less often than one sweep takes ([Section 10](#10-feasibility-for-an-industrial-installation)). |

Rotation Mode stays the default of the firmware, because Clients that stay absent
do not take extra polls and its longest wait is shorter. The first plan speaks
for replacing it by `LRP_SKIP`. The longest wait of that rule was not evaluated,
and it has not been tested in the firmware.

### Results against the method

The gain is relative, and it is steadiest where it matters least: at 1 % duty
with 64 or 128 Clients the data were tens of periods old in either mode. The
normalized age also rewards the rate weight, which raised the age in seconds.

Learning competes with knowledge. The operator of a plant often knows the
reporting periods, and rules that use them did better, but the firmware cannot
yet use configured periods. Simple rules also did better in some regimes, for
example `LRP_SKIP` with absent Clients. Periods that change were not tested.

The frame matters more than the selection with many Clients. Two studies compared
threshold ALOHA with and without feedback under a duty limit. In a simulation,
feedback lowered the age by about 30 % when it is counted in slots, but slots
without feedback can be shorter, which can lead to a lower age in seconds [29].
That study gives no value in seconds. In a LoRa implementation the data were
fresher without feedback [30]. The comparison with a scheduled frame comes only
from the models of iterations 066 and 068. A likely reason is that in `ALOHA`
each Client spends its own budget, while every scheduled frame spends that of the
one Gateway. Other networks and bursts of interference were not tested for
`ALOHA`.

## 9. Threats to validity

| Type | Threat | Consequence or treatment |
|---|---|---|
| Construct | Division by the period gives fast Clients more weight, and the index favors the same Clients. The mean hides long gaps. | The longest gap and the 95th percentile are reported beside the mean. |
| Construct | The model and the host tests keep only the newest sample. The stock firmware queues up to eight samples in order and refuses new ones when the queue is full. | The ages hold only for an application with a latest-value queue. When more than one sample arrives between two deliveries, the stock queue stays full, and an accepted sample is seven to eight delivery intervals old (`ANALYTICAL`). A queue one sample behind: GRID-PENDING-24. |
| Construct | The mean covers a finite window. | In runs of 336 h with 128 Clients and mixed SFs at 1 % duty: GRID-PENDING-25. |
| Internal | The modes differ in ranking and in packing. | `LRP_SKIP` separates the packing and `FR_UNIFORM` the rate weight. The second estimate, the poll bound and the age of the waiting sample are not separated. |
| Internal | The channel uses the decode thresholds that the SF rule assumes. The fixed SFs of iteration 066 (`FIXED_LINK`) come from the true link margin. The thresholds were not varied. | Results on SF rules are favorable to these rules. How the gain changes when the thresholds shift is not known. |
| Internal | The default SF rule takes interference for a weak link and raises the SF, which costs slots of the other Clients. | With 20 % random interference on a strong link it spent 78.5 % of the time above the SF that the link needs, the EWMA and Kalman rules 0.06 % (`MODEL`, one Client, [log](../../logs/test/iteration-051-models.log)). |
| Internal | Model and firmware share the reservation and airtime code. | An error in that code would not show. |
| Internal | The same project wrote the rule, the models, the reference rules and the tests, and it adapted two published rules to this frame. | No independent implementation has confirmed a result. The adaptations are listed in the plans. |
| Internal | The engine counts every packet that starts before its nominal time as lost, half of them for any random error around zero. | With an error of 5 ms the age rose from 0.911 to 11.260 in Rotation Mode and from 0.729 to 5.611 in Freshness Mode. This describes the engine and not the protocol: the firmware waits for its slot, and the receiver accepts a packet that ends up to 80 ms early. |
| External | Links, interference and up to 128 Clients are modeled. Clients report independently and no other LoRa network is present. The planned scenarios with all Clients present have one mix of periods, 60 and 900 s, and no interference. | The numbers do not transfer to a site. |
| External | At 1 % duty many samples arrive in one poll interval. | These scenarios are overloaded. No run covers a network at 1 % duty in which all reporting periods are longer than a sweep, where the data could be current. |
| External | Meters often report periodically. With a random phase a sample then waits after a gap $`g`$ with probability $`\min(g/T_i,1)`$, while the estimator assumes $`1-e^{-g/T_i}`$. At $`g=T_i`$ these are 1 and 0.63. | The planned studies use periodic reports with random phases. Meters that report at the same moment and periods that change were not tested. |
| Conclusion | Scenarios share seeds, and some are identical. | A count of scenarios describes a plan. It is not a test over independent cases. |
| Conclusion | The results depend on the SF rule of the firmware, which changed between iterations 059, 064 and 066 (ADR-078, ADR-081). | With the same scheduling plan Freshness Mode was younger than `MAX_NORM_AGE` in 6, 11 and 7 of 17 scenarios and older in 9, 5 and 9. Its gain in the host test without added loss was 0.14, 0.38 and 0.14 periods. The report uses iteration 066. |
| Conclusion | The validation plan changes the seeds and not the generator. | It shows directional agreement in the model only. |
| Conclusion | At 1 % duty the plans of iterations 066, 073 and 076 simulate 24 h, and one sweep of 128 Clients with mixed SFs takes 23,432 s. | Few sweeps are averaged. The planned studies use 168 h. |

Launch timing on the boards is NOT MEASURED. In the host tests DATA that left 8 to
40 ms late changed almost nothing.

## 10. Feasibility for an industrial installation

Host tests exercise the firmware functions, but there is no laboratory
measurement of an integrated network. Validation in a laboratory, level 4 of the
[NASA readiness scale](https://esto.nasa.gov/trl/), is therefore open. It needs
several live Clients and limits that are fixed before the test.

| Limit | Value | Class |
|---|---|---|
| Radio | One half-duplex Gateway, one SF at a time. Its failure stops the network. | Design |
| Clients in one frame at 32 B | 3 at SF7, 2 at SF8 or SF9, 1 at SF10 | `ANALYTICAL` |
| Sweep, 8 Clients at SF7 | 45 s without a duty limit. At 1 % duty 1,104 s nominal, 1,260 s for planning | `ANALYTICAL` |
| Sweep, 128 Clients at SF7 | 645 s without a duty limit. At 1 % duty 15,956 s nominal, 18,060 s for planning | `ANALYTICAL` |
| Sweep, 128 Clients at SF10 | 1,920 s without a duty limit. At 1 % duty 43,857 s nominal, 53,760 s for planning | `ANALYTICAL` |
| SF10 Clients polled once in 8 h at 1 % duty, one full exchange each | 84 by airtime alone, 68 with the planning interval of 420 s | `ANALYTICAL` |
| The same in the first 8 h after a start | 63 in both modes, in a replay of the selection code without losses ([log](../../logs/test/iteration-077-focused.log)) | `MODEL` |
| Power in the modeled US profile | −1.3 dBm EIRP, the rounded-down far-field equivalent of 50 mV/m at 3 m | Computed from 47 CFR § 15.249 |
| Range, energy, launch timing | NOT MEASURED | none |

The nominal interval divides the transmit time by the limit. The planning
interval also keeps the 2 s reserve and counts whole frames in each window.
[Service intervals](../en/RF_PROFILES.md#schedule-feasibility),
[planner log](../../logs/test/iteration-077-model.log) ·
[47 CFR § 15.249](https://www.ecfr.gov/current/title-47/chapter-I/subchapter-A/part-15/subpart-C/section-15.249)

A sweep is not a delivery time. In one modeled day with 128 Clients, all at SF7,
in Rotation Mode without a duty limit, 5 % of the times between two deliveries
of a Client were longer than 2,580 s, the longest was 51,600 s, and one Client
never delivered (`MODEL`, one seed,
[log](../../logs/test/iteration-066-capacity-model.log)). After a Gateway start
without a duty limit the last of 128 stationary Clients with SF7 to SF10
delivered after up to 310 frames, 78 min (`HOST_SM`, Rotation Mode, 4 % control
and 6 % DATA loss, eight seeds, two SF rules, firmware of iteration 061,
[log](../../logs/test/iteration-061-long-soak.log)).

The next table gives the largest registry in which every Client gets one poll in
each reporting period (`ANALYTICAL`, 32 B, Rotation Mode, no losses, planning
interval of 420 s for a frame at 1 % duty).

| Reporting period | No duty limit, SF7 | No duty limit, SF10 | 1 % duty, SF7 | 1 % duty, SF10 |
|---|---:|---:|---:|---:|
| 1 min | 12 | 4 | 0 | 0 |
| 15 min | 128 | 60 | 6 | 2 |
| 1 h | 128 | 128 | 24 | 8 |
| 4 h | 128 | 128 | 102 | 34 |
| 8 h | 128 | 128 | 128 | 68 |

Beyond these sizes many samples are replaced before they are sent. With periods
of 60 and 900 s at 1 % nominal duty the delivery ratio of Freshness Mode was
0.094 with 16 Clients, 0.023 with 64 and 0.011 with 128, and that of Rotation
Mode with 128 was 0.010 (`MODEL`, baseline study).

The profile without a duty limit has very little power, and its range is NOT
MEASURED. The first target is eight SF7 Clients that report every few minutes
without a duty limit, or every hour at 1 % duty. The results do not show that 128
Clients are practical.

An installation should show, in this order, stable exchange and restart of one
pair, delivery with four and then eight live Clients, the link margin at each
meter, and the 95th percentile of the delivery gap with one Client switched off.
The operator sets the limit for that gap first, and the transmit profile must
be permitted at the site.

### Smallest physical study

Two boards can test hypothesis 4a. This is a conformance test: it asks whether
the board selects as the host code does, and not whether the data are younger.
The registry holds eight Clients of which one exists. A frame holds at most
three, so the modes can choose different groups. Whether they do is a separate
check on the predicted trace.

| Item | Design |
|---|---|
| Factor | Selection mode. Only the Gateway image changes. |
| Placement | Near: at least 3 m with line of sight. Far: median Request SNR at least 10 dB lower, with at least 60 % of the polls answered. The SNR covers heard Requests only, so the share of answered polls is reported with it. Pairs 1 and 2 are Near, pairs 3 and 4 Far. |
| Control | One registered Client, 120 sent frames in each mode. Both modes must poll it in every frame. |
| Repeats | Four pairs of runs, two in each placement. A run has 600 sent frames, 150 min without a duty limit. |
| Order | Rotation Mode first in pairs 1 and 4, Freshness Mode first in pairs 2 and 3 |
| Fixed | Commit, frequency, power, 32 B payload, antenna height and direction, supply. DATA at SF7 by the build option `ADAPTIVE_LORA_FIXED_SF_COMPARISON`, because the SF rule would change it. The Client makes a sample every 3 s, so it always holds one. |
| Prediction (`MODEL`) | Share of frames that poll the live Client when 20 % of its polls fail. Frames 1 to 60: 0.67 in Freshness Mode, 0.33 in Rotation Mode. Frames 481 to 600: 0.17 and 0.33. [Log](../../logs/test/iteration-088-bench-selector.log) |
| Primary result | That share in both windows, as four paired differences |
| Log of each frame | Session and frame number, sent-frame count, whether the Beacon counted, group, desired and reserved DATA SF, Request SF, payload limit, and for each member Request, accepted DATA and duplicate |
| Check of the manipulation | The predicted groups of the two modes differ in a share of frames that is stated before the run. |
| Check of hypothesis 4a | The logged inputs are fed to the selection code on a host, and every group is compared. |
| Stop | After four valid pairs. A run is invalid after an unplanned reset, lost log lines or a wrong setting, judged before the outcome is computed. It is repeated once, and both are reported. |

The script that replays the logged inputs does not exist yet. At 1 % duty about
nine full exchanges fit in an hour, so 600 of them would take about 67 h. Frames
that poll only absent Clients end after the Request slots and use less airtime, so the
run can be shorter. Its duration needs its own prediction.

This study cannot show an age gain, capacity, fairness, range in a plant, power
or slot timing. Hypothesis 4b needs a separate study with eight live Clients at
SF7, a latest-value queue, the generation time of each sample on one common
clock, and at least six pairs of runs in alternating order. With fewer than six
pairs a two-sided signed-rank test cannot reach p < 0.05. Four Clients are
enough to check the procedure and not the effect. [Bench
procedures](../en/EXPERIMENT_PROCEDURES.md#p1-compare-the-group-selection-rules)

## 11. Conclusion

In simulations with all Clients present, choosing the Clients of each frame from
earlier poll results gave a lower mean age than a rotation in all six scenarios
of two planned studies. The wait for a poll stays bounded, but the bound is longer
than that of the rotation. Clients that stayed absent made the data of the others
older in 8 of 18 nominal scenarios. A rule that knows the reporting periods did
better than the learned one. The rate weight lowered the normalized age only
without a duty limit, and a benefit of the second estimate is not shown.

At 1 % duty with 64 or 128 Clients the data were tens of periods old in both
modes, and in an earlier model `ALOHA` and a signed fixed calendar were far
younger. Held to 10 % duty, that calendar was also younger than Freshness Mode
without a limit, in an unplanned comparison without clock drift. The frame format
therefore needs work before the selection rule. The comparison on air is NOT
MEASURED.

## Reproduction

[EXPERIMENTS.md](EXPERIMENTS.md) gives the commands and the run times.
[CLAIMS.md](CLAIMS.md) links each claim to its files. The first four commands
print the comparisons of [Section 7](#7-results) and the closed forms from the
retained runs, except for the other rules of iteration 066, which are in the
linked summary. The last one checks the claims.

```sh
python -m tools.experiments.report_tables
python tools/scheduler_comparison.py
python -m tools.baseline_study summary
python -m tools.second_study summary
python -m tools.experiments.claims --check
```

## References

"Abstract only" marks works of which the full text of the cited version was not
read. The
[reading list](../references/README.md#reading-still-needed) says what was read
of each work.

1. A. R. Hevner, S. T. March, J. Park, and S. Ram, "Design Science in Information Systems Research," *MIS Quarterly*, vol. 28, no. 1, pp. 75–106, 2004. [DOI](https://doi.org/10.2307/25148625).
2. K. Peffers, T. Tuunanen, M. A. Rothenberger, and S. Chatterjee, "A Design Science Research Methodology for Information Systems Research," *J. Manage. Inf. Syst.*, vol. 24, no. 3, pp. 45–77, 2007. [DOI](https://doi.org/10.2753/MIS0742-1222240302).
3. A. Balci, B. Saatci, E. Atak, and E. Uysal, "Implementation of an Age Prioritized Wi-Fi Network with Multi-Armed Bandit Polling," in *Proc. Int. Conf. Comput., Netw. Commun. (ICNC)*, 2025, pp. 770–774. [DOI](https://doi.org/10.1109/ICNC64010.2025.10993516). [Open copy](https://www.conf-icnc.org/2025/papers/p770-balci.pdf).
4. D. D. Agbeve, F. Van Herck, A. Belogaev, and J. Famaey, "Evaluating Polling Schemes for OFDMA Uplink Scheduling in Time-Sensitive Wi-Fi Networks," 2026. Preprint [arXiv:2611.17898](https://arxiv.org/abs/2611.17898), version 1.
5. E. Eldeeb, M. Shehab, A. E. Kalør, P. Popovski, and H. Alves, "Traffic Prediction and Fast Uplink for Hidden Markov IoT Models," *IEEE Internet Things J.*, vol. 9, no. 18, pp. 17172–17184, Sep. 2022. [DOI](https://doi.org/10.1109/JIOT.2022.3195067). Open copy [arXiv:2209.05939](https://arxiv.org/abs/2209.05939).
6. S.-K. Chou, M. Costa, M. Mohorčič, and J. Hribar, "Carbon-Aware Age of Information Scheduling in IoT Networks," 2026. Preprint [arXiv:2605.21328](https://arxiv.org/abs/2605.21328), version 3.
7. V. Asteriou, K. Kantelis, G. A. Beletsioti, A. Valkanis, P. Nicopolitidis, and G. Papadimitriou, "Adaptive Spatial Scheduling for Event Traffic in LoRaWAN Networks," *Sensors*, vol. 24, no. 7, Art. no. 2222, 2024. [DOI](https://doi.org/10.3390/s24072222).
8. I. Kadota, M. S. Rahman, and E. Modiano, "WiFresh: Age-of-Information from Theory to Implementation," in *Proc. Int. Conf. Comput. Commun. Netw. (ICCCN)*, 2021, pp. 1–11. [DOI](https://doi.org/10.1109/ICCCN52240.2021.9522228). Open copy [arXiv:2012.14337](https://arxiv.org/abs/2012.14337).
9. C. Li, S. Li, and Y. T. Hou, "A General Model for Minimizing Age of Information at Network Edge," in *Proc. IEEE INFOCOM*, 2019, pp. 118–126. [DOI](https://doi.org/10.1109/INFOCOM.2019.8737437).
10. S. R. Sahoo, A. Gamage, N. Kumar, and A. Easwaran, "LoRaHART: Hardware-Aware Real-Time Scheduling for LoRa," in *Proc. 37th Euromicro Conf. Real-Time Syst. (ECRTS)*, LIPIcs, vol. 335, 2025, pp. 10:1–10:28. [DOI](https://doi.org/10.4230/LIPIcs.ECRTS.2025.10).
11. Z. Huang, W. Wu, C. Fu, V. Chau, X. Liu, J. Wang, and J. Luo, "AoI-Guaranteed Bandit: Information Gathering Over Unreliable Channels," *IEEE Trans. Mobile Comput.*, vol. 23, no. 10, pp. 9469–9486, Oct. 2024. [DOI](https://doi.org/10.1109/TMC.2024.3367869). Abstract only.
12. I. Kadota, A. Sinha, E. Uysal-Biyikoglu, R. Singh, and E. Modiano, "Scheduling Policies for Minimizing Age of Information in Broadcast Wireless Networks," *IEEE/ACM Trans. Netw.*, vol. 26, no. 6, pp. 2637–2650, Dec. 2018. [DOI](https://doi.org/10.1109/TNET.2018.2873606). Open copy [arXiv:1801.01803](https://arxiv.org/abs/1801.01803).
13. U. Upadhyay, R. Busa-Fekete, W. Kotlowski, D. Pal, and B. Szorenyi, "Learning to Crawl," in *Proc. AAAI Conf. Artif. Intell.*, vol. 34, no. 4, pp. 6046–6053, 2020. [DOI](https://doi.org/10.1609/aaai.v34i04.6067). Open copy [arXiv:1905.12781](https://arxiv.org/abs/1905.12781).
14. Z. Zhao and I. Kadota, "Optimizing Age of Information without Knowing the Age of Information," in *Proc. IEEE INFOCOM*, 2025, pp. 1–10. [DOI](https://doi.org/10.1109/INFOCOM55648.2025.11044597). Open copy [arXiv:2501.06688](https://arxiv.org/abs/2501.06688).
15. I. Shinko, E. Ballasheni, A. Zyle, D. Nace, E. Mece, V. Kolici, and A. Shehu, "Age-of-Information-Aware Sensor Placement and Scheduling for LoRaWAN Precision Agriculture," in *Proc. Int. Congr. Smart Agric. Sustain. Syst. Eng. (SmartAgri&SuSY)*, 2026, pp. 1–6. [DOI](https://doi.org/10.1109/SMARTAGRISUSY71530.2026.11690728). Abstract only.
16. T. Ngo, Q. Le, N. Vu, X. Luong, Q. Pham, T. Roberts, and A. Nguyen, "TDMA-Based LoRa IoT Architecture with FreeRTOS for Real-Time Multi-Node Bridge Structural Health Monitoring," *Sensors*, vol. 26, no. 14, Art. no. 4381, 2026. [DOI](https://doi.org/10.3390/s26144381).
17. R. D. Yates, Y. Sun, D. R. Brown, S. K. Kaul, E. Modiano, and S. Ulukus, "Age of Information: An Introduction and Survey," *IEEE J. Sel. Areas Commun.*, vol. 39, no. 5, pp. 1183–1210, 2021. [DOI](https://doi.org/10.1109/JSAC.2021.3065072). Open copy [arXiv:2007.08564](https://arxiv.org/abs/2007.08564).
18. A. Kosta, N. Pappas, and V. Angelakis, "Age of Information: A New Concept, Metric, and Tool," *Found. Trends Netw.*, vol. 12, no. 3, pp. 162–259, 2017. [DOI](https://doi.org/10.1561/1300000060).
19. I. Kadota and E. Modiano, "Minimizing the Age of Information in Wireless Networks with Stochastic Arrivals," *IEEE Trans. Mobile Comput.*, vol. 20, no. 3, pp. 1173–1185, Mar. 2021. [DOI](https://doi.org/10.1109/TMC.2019.2959774). Open copy [arXiv:1905.07020](https://arxiv.org/abs/1905.07020).
20. Y.-P. Hsu, E. Modiano, and L. Duan, "Scheduling Algorithms for Minimizing Age of Information in Wireless Broadcast Networks with Random Arrivals," *IEEE Trans. Mobile Comput.*, vol. 19, no. 12, pp. 2903–2915, Dec. 2020. [DOI](https://doi.org/10.1109/TMC.2019.2936199). Open copy [arXiv:1712.07419](https://arxiv.org/abs/1712.07419).
21. A. Gong, T. Zhang, H. Chen, and Y. Zhang, "Age-of-Information-based Scheduling in Multiuser Uplinks with Stochastic Arrivals: A POMDP Approach," in *Proc. IEEE GLOBECOM*, 2020, pp. 1–6. [DOI](https://doi.org/10.1109/GLOBECOM42002.2020.9348022). Open copy [arXiv:2005.05443](https://arxiv.org/abs/2005.05443).
22. Y. Shao, Q. Cao, S. C. Liew, and H. Chen, "Partially Observable Minimum-Age Scheduling: The Greedy Policy," *IEEE Trans. Commun.*, vol. 70, no. 1, pp. 404–418, Jan. 2022. [DOI](https://doi.org/10.1109/TCOMM.2021.3123362). Open copy [arXiv:2009.13441](https://arxiv.org/abs/2009.13441).
23. J. Liu, R. Zhang, A. Gong, and H. Chen, "Optimizing Age of Information in Wireless Uplink Networks With Partial Observations," *IEEE Trans. Commun.*, vol. 71, no. 7, pp. 4105–4118, Jul. 2023. [DOI](https://doi.org/10.1109/TCOMM.2023.3265091). Open copy [arXiv:2202.03152](https://arxiv.org/abs/2202.03152).
24. J. Liu, Q. Wang, and H. Chen, "Optimizing Information Freshness in Uplink Multiuser MIMO Networks With Partial Observations," *IEEE Trans. Commun.*, vol. 73, no. 5, pp. 3380–3393, May 2025. [DOI](https://doi.org/10.1109/TCOMM.2024.3487799). Open copy [arXiv:2401.02218](https://arxiv.org/abs/2401.02218).
25. J. Cho and H. Garcia-Molina, "Estimating Frequency of Change," *ACM Trans. Internet Technol.*, vol. 3, no. 3, pp. 256–290, Aug. 2003. [DOI](https://doi.org/10.1145/857166.857170). Abstract only.
26. S. Ali, A. Ferdowsi, W. Saad, N. Rajatheva, and J. Haapola, "Sleeping Multi-Armed Bandit Learning for Fast Uplink Grant Allocation in Machine Type Communications," *IEEE Trans. Commun.*, vol. 68, no. 8, pp. 5072–5086, Aug. 2020. [DOI](https://doi.org/10.1109/TCOMM.2020.2989338). Open copy [arXiv:1810.12983](https://arxiv.org/abs/1810.12983).
27. Q. Liu, C. Li, Y. T. Hou, W. Lou, J. H. Reed, and S. Kompella, "Aion: A Bandwidth Conserving Scheduler With Data Freshness Guarantee," *IEEE Trans. Mobile Comput.*, vol. 23, no. 1, pp. 102–116, Jan. 2024. [DOI](https://doi.org/10.1109/TMC.2022.3215934). Abstract only.
28. Z. Jiang, "Round-Robin is Provably Near-Optimal for Minimizing Age with HARQ over Heterogeneous Unreliable Multiaccess Channels," in *Proc. 32nd Int. Teletraffic Congr. (ITC 32)*, 2020, pp. 46–54. [DOI](https://doi.org/10.1109/ITC3249928.2020.00014). Open copy [arXiv:2010.10861](https://arxiv.org/abs/2010.10861).
29. O. T. Yavascan, M. Ahmetoglu, E. Uysal, U. Gurbuz, O. Gencay, and A. Balci, "DCCTA: Age of Information in Slotted ALOHA Under Duty Cycle Constraints," in *Proc. Int. Conf. Comput., Netw. Commun. (ICNC)*, Workshop on Computing, Networking and Communications, 2024, pp. 371–375. [DOI](https://doi.org/10.1109/ICNC59896.2024.10556196). [Open copy](https://www.conf-icnc.org/2024/papers/p371-yavascan.pdf).
30. M. Metin, S. Özcan, A. B. Yıldırım, S. Baghaee, E. Uysal, and A. H. Erkün Osunluk, "Duty Cycle Compatible Fresh Data Tranmission with LoRa," in *Proc. 33rd Signal Process. Commun. Appl. Conf. (SIU)*, 2025, pp. 1–4. [DOI](https://doi.org/10.1109/SIU66497.2025.11112205). Abstract only. The spelling "Tranmission" is that of the record.
31. J. Haxhibeqiri, I. Moerman, and J. Hoebeke, "Low Overhead Scheduling of LoRa Transmissions for Improved Scalability," *IEEE Internet Things J.*, vol. 6, no. 2, pp. 3097–3109, Apr. 2019. [DOI](https://doi.org/10.1109/JIOT.2018.2878942).
32. K. Q. Abdelfadeel, D. Zorbas, V. Cionca, and D. Pesch, "FREE - Fine-Grained Scheduling for Reliable and Energy-Efficient Data Collection in LoRaWAN," *IEEE Internet Things J.*, vol. 7, no. 1, pp. 669–683, Jan. 2020. [DOI](https://doi.org/10.1109/JIOT.2019.2949918). Open copy [arXiv:1812.05744](https://arxiv.org/abs/1812.05744).
33. S. Fahmida, A. Jain, V. P. Modekurthy, D. Ismail, and A. Saifullah, "RTPL: A Real-Time Communication Protocol for LoRa Network," *ACM Trans. Embed. Comput. Syst.*, vol. 24, no. 1, pp. 1–31, 2025. [DOI](https://doi.org/10.1145/3702209).
34. A. Jain, M. A. Haque, A. Saifullah, and H. Zhang, "Burst-MAC: A MAC Protocol for Handling Burst Traffic in LoRa Network," in *Proc. IEEE Real-Time Syst. Symp. (RTSS)*, 2024, pp. 148–160. [DOI](https://doi.org/10.1109/RTSS62706.2024.00022).
35. I. H. Hashim, A. A. Al-Shammaa, A. N. Fadhel, and H. K. Rumuh, "A Novel Adaptive TDMA Protocol for Enhanced Collision Avoidance and Latency Reduction in LoRaWAN Networks," *Int. J. Comput. Netw. Appl.*, vol. 13, no. 1, pp. 131–144, 2026. [DOI](https://doi.org/10.22247/ijcna/2026/07).
36. D. Zorbas, K. Abdelfadeel, P. Kotzanikolaou, and D. Pesch, "TS-LoRa: Time-slotted LoRaWAN for the Industrial Internet of Things," *Comput. Commun.*, vol. 153, pp. 1–10, Mar. 2020. [DOI](https://doi.org/10.1016/j.comcom.2020.01.056).
37. A. Triantafyllou, D. Zorbas, and P. Sarigiannidis, "Time-Slotted LoRa MAC with Variable Payload Support," *Comput. Commun.*, vol. 193, pp. 146–154, 2022. [DOI](https://doi.org/10.1016/j.comcom.2022.06.043).
38. H. Alahmadi, F. Bouabdallah, A. Al-Dubai, and B. Ghaleb, "A Novel Autonomous Adaptive Frame Size for Time-Slotted LoRa MAC Protocol," *IEEE Trans. Ind. Informat.*, vol. 20, no. 10, pp. 12284–12293, Oct. 2024. [DOI](https://doi.org/10.1109/TII.2024.3417308). [Accepted manuscript](https://napier-repository.worktribe.com/preview/3684741/The%20paper.pdf).
39. W. S. Jeon and D. G. Jeong, "Adaptive Uplink Rate Control for Confirmed Class A Transmission in LoRa Networks," *IEEE Internet Things J.*, vol. 7, no. 10, pp. 10361–10374, Oct. 2020. [DOI](https://doi.org/10.1109/JIOT.2020.2986494). Abstract only.
40. A. Farhad, G.-R. Kwon, and J.-Y. Pyun, "Mobility Adaptive Data Rate Based on Kalman Filter for LoRa-Empowered IoT Applications," in *Proc. IEEE CCNC*, 2023, pp. 321–324. [DOI](https://doi.org/10.1109/CCNC51644.2023.10060330). Abstract only.
41. P. Whittle, "Restless Bandits: Activity Allocation in a Changing World," *J. Appl. Probab.*, vol. 25, no. A, pp. 287–298, 1988. [DOI](https://doi.org/10.2307/3214163). Abstract only.
