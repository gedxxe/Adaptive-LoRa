# Adaptive TDMA Group Selection from Poll Outcomes in Airtime-Constrained Single-Radio LoRa

[Home](../../README.md) · [Reproduction](EXPERIMENTS.md) · [Claims](CLAIMS.md) · [References and figure sources](../references/README.md)

## Abstract

One LoRa Gateway with one half-duplex radio polls up to 128 registered
Clients. A 15 s frame has room for one to three of them at 32 B payload. The
Gateway does not know which Clients hold a new reading. This report studies a
rule that chooses the Clients of each frame from the results of earlier
polls. The rule estimates the reporting rate and the link of each Client,
ranks the Clients by the expected decrease of the squared age of their data,
and fills the frame under the same airtime limits as a fixed rotation. A
Client is polled again after at most $`R+N-1`$ sent frames, also when the
estimates are wrong.

In a frame-level model with 48 scenarios the mean age was lower than with the
rotation in 46, by 4.1 to 28.4 %. Without a duty limit the age fell from 0.8
to 4.4 reporting periods to 0.7 to 3.6. At 1 % duty with 64 or 128 Clients it
fell from 22.9 to 82.6 periods to 18.7 to 63.0, so neither rule kept the data
current there. The values at 1 % duty are nominal, without the 2 s reserve of
the firmware. The longest wait for a poll about doubled. The learned rate
helped when reporting periods differed and no duty limit applied, and did not
help at 1 % duty with 64 or 128 Clients. All results come from calculation,
models and host tests. Nothing was measured on air.

<!-- GAP w2-headroom: values at 1 % duty, and the counts and ranges over all 48 scenarios -->

## 1. Introduction

Meters and sensors in a building or a plant often send a few bytes at fixed
intervals. LoRa suits such traffic because it trades data rate for range. A
common LoRa gateway receives several channels and spreading factors at once,
while a board with a single SX1262 transceiver needs less hardware but does
one thing at a time: it sends or receives, on one channel, at one spreading
factor (SF). This report asks how well one such board can serve as the Gateway
for many others.

With a single radio, random access loses packets whenever two Clients overlap
or the Gateway transmits. Adaptive-LoRa therefore schedules the channel. Every
15 s the Gateway opens a frame, names the Clients that may speak and reserves
a slot for each of them. It signs its control packets, the Clients encrypt
their DATA, and DATA that is lost is repeated within the same frame. This
protection has a price in airtime. A frame with three Clients takes up to
3.713 s of Gateway transmission (`ANALYTICAL`,
[frame budget](../en/SCHEDULED_LINK.md#airtime-and-slot-budget)), and a 1 %
duty limit allows only 36 s in an hour.

Polls are thus scarce, and the choice of Clients decides how old the data
become. A rotation through the list is simple and predictable, but it spends
as many polls on a meter that reports every hour as on one that reports every
minute, and a Client whose poll was lost waits for a full round. The Gateway
could choose better if it knew the reporting periods and the state of each
queue. It knows neither. All it has is the result of its earlier polls, and
even that is ambiguous, because a Client that stays silent may have nothing
to send or may not have been heard.

This report studies a rule that chooses the Clients of each frame from these
results. It measures in a model how much age the rule saves compared with the
rotation, what the saving costs, and under which conditions it disappears.

## 2. Research questions and contribution

The study builds and evaluates one artefact, the selection rule in the
Gateway, and follows design science research [1], [2]. The terms of the
comparison are fixed as population, intervention, comparison, outcome and
context [3].

| Element | In this study |
|---|---|
| Population | 1 to 128 registered Clients on one channel that report periodically or at random |
| Intervention | Freshness Mode: groups chosen from poll results |
| Comparison | Rotation Mode: groups in registry order. Further rules serve as references. |
| Outcome | Mean normalized age. Also the longest wait, time above twice the period, delivery ratio and transmit time. |
| Context | One Gateway, 15 s frame, signed control, a regional airtime rule |

| | Question | Hypothesis | Not supported when | Evidence needed |
|---|---|---|---|---|
| RQ1 | Does selection from poll results keep the data younger under equal frame and airtime limits? | 1: with all Clients reachable and more Clients than fit in one frame, Freshness Mode has the lower mean age. | The 95 % interval of the paired difference lies above zero | `MODEL` and `HOST_SM` for the rule, `FIELD` for a plant |
| RQ2 | What does it cost? | 2a: no Client waits more than $`R+N-1`$ sent frames for a poll. 2b: absent Clients do not make the data of the others older than in Rotation Mode. | 2a: one violation. 2b: the interval lies above zero | `ANALYTICAL` and `MODEL` for 2a, `MODEL` and `BENCH` for 2b |
| RQ3 | When does the learned demand help? | 3: the learned rate lowers the age when periods differ and polls can still tell the Clients apart. | The interval of the difference to equal weights lies above zero | `MODEL` |
| RQ4 | Do the results hold on air? | 4a: the board chooses the groups that the host code predicts from the same losses. 4b: hypothesis 1 holds with at least four live SF7 Clients. | 4a: one unexplained different group. 4b: as for hypothesis 1 | `BENCH`, then `FIELD` |

Hypotheses 1, 2b, 3 and 4b are judged in each scenario by the 95 % interval of
the paired difference: supported when it lies below zero, not supported when it
lies above, and inconclusive when it includes zero. The hypotheses were put
into this form after the runs up to iteration 087. For those runs they order
the results and are not a registered test.
[Section 6](#6-experimental-design) lists what was fixed before each run.

Evidence has five classes, which are not mixed. `ANALYTICAL` is a
calculation. `MODEL` is a simulation of frames over a modeled channel.
`HOST_SM` runs the Gateway and Client code of the firmware over a simulated
radio. `BENCH` and `FIELD` are measurements on boards. No result here has the
last two classes.

### What is new

Adaptive-LoRa chooses whole groups of LoRa Clients for each frame of one
half-duplex Gateway, and it learns whom to choose from polls in which silence
has two possible meanings. WiFresh learns from polls, but it selects one source
at a time and has no airtime limit [4]. LoRaHART fills whole LoRa frames,
but it needs the reporting periods as an input [5]. This work joins the two,
and we found no earlier study that does. It makes four contributions:

1. **Two estimates from one poll.** The Gateway learns demand from whether a
   Request arrives, and delivery from whether DATA is accepted after a
   Request. Clients send no empty reply and packets carry no extra field.
   WiFresh lets an empty source send an empty packet to separate the two causes
   [4]. Balci et al. schedule Wi-Fi sources with a multi-armed bandit [6].
   According to the M.S. thesis on that system, the bandit keeps one mean
   reward for each source [7].
2. **Group selection inside the real frame.** A Client joins the group only if
   Beacon, Requests, Grant, DATA at its own SF, retries, four signed bitmaps
   and guard times still fit in 15 s. The duty budget of the Gateway then
   admits or defers the frame. Li et al. [8] select several sources of unequal
   size without losses, learning or control cost. LoRaHART [5] packs frames
   for known periods and a gateway that receives in parallel.
3. **A wait bound that does not depend on the estimates.** Every Client is
   polled again within $`R+N-1`$ sent frames of a session, however wrong its
   estimates are. This is a property of the design with a short proof. The
   guarantee of Huang et al. is stronger, because it covers the age itself
   while link reliability is learned [9].
4. **A paired evaluation with the firmware code that shows where learning
   stops helping.** The model and the host tests compile the selection code of
   the firmware. The results separate the value of the demand weight from the
   rest of the gain and include every case in which the rule loses.

| Contribution | Where to check it | Limit |
|---|---|---|
| 1 | `freshnessEstimate()` in `src/common/protocol/freshness_scheduler.cpp` | A lost Beacon or Request still lowers the demand estimate (Equation 4). No test compares two estimates with one mean reward. |
| 2 | `packInOrder()`, which uses the reservation of the frame calendar | The fill is greedy and not optimal. |
| 3 | [Proof](#bound-on-the-wait) and `test/test_scheduler/` | It covers polls and not deliveries, and frames and not hours. |
| 4 | [Commands](EXPERIMENTS.md) and retained runs | Models and host tests only. WiFresh and the system of Balci et al. were measured on hardware. |

The novelty lies in the combination, because each part has an earlier source.
The index follows Max-Weight rules for age [10]. Rates have been learned
from visits with a yes or no answer [11]. Several sources have been selected
in one decision [8]. Age-based scheduling exists over LoRaWAN [12], and
TDMA with one LoRa radio at the gateway has been built [13]. The report does
not claim an optimal rule.

## 3. Related work

The papers come from a targeted search on 26 December 2026 with a web search
tool, OpenAlex, Crossref and arXiv, followed by the papers that cite the
closest works. It is not a systematic review.
[Query strings](../references/README.md#literature-search). The reference list
marks works of which only the abstract was read.

**Scheduling for age.** Age of Information is the time since the newest
received sample was generated [14]. Kadota et al. derived a Max-Weight rule
that ranks sources by the expected decrease of the squared age over unreliable
links [10]. Kadota and Modiano extended the approach to random arrivals,
where the age of the waiting packet enters the index [15]. Hsu et al. used
a Whittle index and gave versions for unknown arrival statistics, in which the
base station observes every arrival [16]. In an uplink the scheduler does not
see the arrivals. Gong et al. treated this case as a partly observed decision
problem [17], and Shao et al. analyzed a greedy policy for it [18]. Liu et
al. proposed a Max-Weight rule on the belief about each source, with known
arrival rates, and named unknown rates as future work [19]. A later paper
schedules several devices in one slot through multi-antenna reception [20].
We build on this index and address the case left open by Liu et al., in which
the rates must be learned while polling.

**Learning from polls.** The estimate itself comes from another field. A web
crawler has to find out how often a page changes from visits that show only
whether it did. Cho and Garcia-Molina developed estimators for the frequency
of such changes [21]. Upadhyay et al. learned the rates while planning the
visits under a limit on their number [11]. In their model a visit always
reveals whether the page changed, whereas a lost radio packet looks like a
source without news.

Two systems bring learning to a radio. WiFresh polls Wi-Fi sources by an age
index, and an empty source answers with an empty packet, so that silence means
a transmission error [4]. Balci et al. scheduled Wi-Fi sources from the
access point with a multi-armed bandit and reported a lower age than Wi-Fi in
simulation and on hardware [6]. This is the closest work that we found.
One detail matters here and was read only in the M.S. thesis on that system: a
source without a packet does not answer, and the access point handles the
timeout like a loss [7]. Our Gateway faces the same ambiguity. It keeps
demand and delivery apart, and it has to fill a LoRa frame in which signed
control uses much of the airtime.

**Groups and guarantees.** Li et al. minimized age when a slot holds several
sources with samples of unequal size [8]. Huang et al. met an age requirement
for each source while learning link reliability [9], and Aion builds a
schedule that meets given age limits with little bandwidth [22]. Jiang proved
that round robin comes close to the optimal age with hybrid ARQ when there are
many terminals [23]. The proof does not cover our retry scheme, but it makes
a rotation a serious baseline.

**Age over LoRa.** Yavascan et al. adapted threshold ALOHA to duty limits
[24]. Metin et al. implemented it with LoRa nodes and a custom gateway, and
their data were fresher without feedback from the gateway [25]. Shinko et
al. scheduled LoRaWAN sensors with a weighted Whittle index under duty and
energy limits, in a numerical study [12]. An age-based rule for LoRa is
therefore not new in itself.

**Scheduled LoRa.** In TS-LoRa the devices determine their own slots [26].
FREE computes slots and SFs from the buffered data that devices report [27].
RTPL provides conflict-free real-time communication [28], and LoRaHART
schedules periodic traffic within the reception limits of an eight-channel
gateway [5]. Ngo et al. built a TDMA system with one SX1278 at the gateway
and three nodes in fixed slots [13]. Our slots have variable length as in
TS-VP-LoRa [29], and ATS-LoRa served as a comparison for the frame size
[30]. The SF rules of the firmware are not a contribution either. LoRa devices
have adapted their rate to transmission failures [31], and a Kalman filter
on the signal-to-noise ratio has been used to choose the SF [32]. In the
full texts that we searched we found no demand learned from the results of
polls over LoRa.

| Work | Radio | What the scheduler sees | What it learns | Selection | Limit on airtime | Evidence |
|---|---|---|---|---|---|---|
| Liu et al. [19] | Generic uplink | Timestamps of received packets | Nothing, rates known | One source, Max-Weight on the belief | One source in each slot | Analysis, simulation |
| Upadhyay et al. [11] | None, web pages | Changed or not, never lost | Change rate | Visit rates | Number of visits | Analysis, recorded data |
| WiFresh [4] | Wi-Fi | Timestamps, empty packets | Link reliability, age of the waiting packet | One source, age index | None found | Hardware |
| Balci et al. [6]\* | Wi-Fi | Not stated | Values of a multi-armed bandit | Bandit at the access point | None stated | Simulation, hardware with ESP32 |
| Li et al. [8] | Generic uplink | Known sampling | Nothing | Several sources, heuristic | Units in each slot | Analysis, simulation |
| Metin et al. [25]\* | LoRa | Nodes decide themselves | Nothing stated | Threshold ALOHA | Duty limit of the nodes | Simulation, hardware |
| Shinko et al. [12]\* | LoRaWAN | Not checked | Nothing stated | Weighted Whittle index | Duty limit, energy | Simulation |
| LoRaHART [5] | LoRa, eight-channel gateway | Known periods | None found | Packing for deadlines | Superframe, receiver limits | Hardware, 40 nodes |
| Ngo et al. [13] | LoRa, one SX1278 | Not used | None found | Fixed slot for each node | Fixed frame | Hardware, 3 nodes |
| This work | LoRa, one SX1262 | No Request, Request without DATA, accepted DATA | Demand and delivery, apart | Group, age index, overdue first | 15 s frame with signed control and retries, Gateway duty budget | Models and host tests, NOT MEASURED on air |

A star marks works read as abstract only. "None found" refers to the text that
we opened and does not prove absence.

## 4. System model

### Network and frame

One Gateway serves $`N\le128`$ registered Clients. Position $`i=1,\dots,N`$ in
the registry is a fixed Client ID. Frames of $`T_{\mathrm{frame}}=15`$ s are
numbered $`k=1,2,\dots`$ within one Gateway session. The number also advances
when no frame is sent.

![Gateway and Clients share one LoRa channel, and one packet is on air at a time](figures/adaptive-architecture.svg)

**Figure 1.** Structure of the network. The selector is the only part that
differs between the two modes.

In a sent frame the packets follow each other on one channel:

1. The Gateway sends a signed Beacon that names the group
   $`\mathcal{S}_k`$, with $`1\le\lvert\mathcal{S}_k\rvert\le G=8`$.
2. Each member that receives the Beacon and holds a payload sends an
   authenticated Request in its own slot at the Request SF
   $`s_i^{\mathrm{R}}`$, which is SF9 or SF10.
3. The Gateway sends a signed Grant for the Requests that it verified.
4. The granted Clients send DATA in turn, each at its DATA SF $`s_i`$, SF7 to
   SF10.
5. The Gateway sends a signed bitmap of accepted Clients and retry slots.
   $`N_{\mathrm{r}}=3`$ retry rounds follow, each with up to
   $`G_{\mathrm{r}}=4`$ slots and one bitmap.

![Calendar of one frame with three Clients, drawn to scale](figures/adaptive-frame.svg)

**Figure 2.** One frame to scale. Hatched slots are used only for DATA that
did not arrive.

The Gateway learns two facts about each member: whether a valid Request
arrived, and whether DATA was accepted. A missing Request can mean that no
payload waited, or that the Beacon or the Request was lost. Nothing in the
packets separates these cases. The SF of each Client comes from a separate
rule, and the selection takes it as given.

### Objective and limits

$`\Delta_i(t)`$ is the age of Client $`i`$ at the Gateway: time $`t`$ minus the
generation time of its newest accepted sample. $`T_i`$ is its mean reporting
period, which the Gateway does not know. The objective is the mean normalized
age, called age below. An age of 1 means that the data are one reporting
period old.

```math
J=\lim_{T\to\infty}\frac{1}{N\,T}\int_{0}^{T}\sum_{i=1}^{N}\frac{\Delta_i(t)}{T_i}\,\mathrm{d}t .\qquad(1)
```

The runs give the mean over a finite window after the warm-up, for example
134.4 h at 1 % duty in the fixed-SF grid. They do not show that a steady state
was reached. $`J`$ weighs each second of age by $`1/T_i`$. This suits a goal
stated in reporting periods. It does not measure lateness in seconds or the
deadline of an alarm.

Every sent frame has to satisfy

```math
\begin{aligned}
1\le\lvert\mathcal{S}_k\rvert&\le G,\\
T_{\mathrm{res}}(\mathcal{S}_k)&\le T_{\mathrm{frame}},\\
T_{\mathrm{GW}}(\lvert\mathcal{S}_k\rvert)+T_{\mathrm{wd}}&\le A_{\mathrm{rem}}(t),
\end{aligned}\qquad(2)
```

and the number of sent frames between two polls of a Client has to stay
bounded. $`T_{\mathrm{res}}`$ is the time reserved for control, DATA, retries
and guards. $`T_{\mathrm{GW}}`$ is the airtime of one Beacon, one Grant and
four bitmaps. $`T_{\mathrm{wd}}=2`$ s is the transmit watchdog.
$`A_{\mathrm{rem}}(t)`$ is the Gateway airtime left under every active access
rule. If the third condition fails, the Gateway skips the frame and the state
of the selection does not change.

At 32 B payload the reservation admits three Clients at SF7, two at SF8 or
SF9, and one at SF10. The exact problem is a partly
observed scheduling problem. Its sources are restless, and they are coupled by
the frame and by one airtime account. Restless bandits are already intractable
in general
[33], [34].
Both modes are heuristics for $`J`$.

## 5. Group selection

### Adaptive-LoRa (Freshness Mode) compared with Adaptive-LoRa (Rotation Mode)

Radio, packets, security, SF rule, airtime limits and Client firmware are the
same. Only the choice of the group in the Gateway differs.

| Part | Freshness Mode | Rotation Mode |
|---|---|---|
| Question for each frame | Which polls lower the age most? | Whose turn is it? |
| Input | SFs, payload limit, results of earlier polls | SFs, payload limit, next position |
| Decision | Overdue Clients first, then the largest index. A Client that does not fit is skipped. | The next Clients of the registry. The first one that does not fit closes the group. |
| State | Five counts and three frame numbers for each Client. Lost at a Gateway restart. | Next position. Starts at the first Client after a Gateway restart. |
| Silent Client | Its estimated demand falls. Its age keeps growing and brings it forward again. | Keeps its place and its slots in every sweep |
| Lost poll | The Client can be polled again in one of the next frames. | The Client waits one sweep. |
| Longest wait for a poll | $`R+N-1`$ sent frames, $`R=\max(2,2W)`$ | $`W`$ sent frames with fixed SFs |
| Work for each frame | $`O(N\log N+NG)`$ | $`O(G^2)`$ |
| Build | `heltec_freshness` on the Gateway | `heltec_wifi_lora_32_V3_secure`, the default |

A sweep is one pass of Rotation Mode through all Clients. $`W`$ is its length
in sent frames.

![Rotation Mode takes the next Clients of the registry. Freshness Mode ranks all Clients and fills the frame.](figures/scheduler-comparison-rules.png)

**Figure 3.** The two rules. The full listing of Freshness Mode is
[Algorithm 1](../../README.md#algorithm-1-gateway-scheduling), and the Client
side is [Algorithm 2](../../README.md#algorithm-2-client-delivery), equal in
both modes.

While all Clients fit in one frame, both modes choose the same group. A test
with one registered Client therefore cannot compare them. In both modes a
Client that did not answer two polls gets an SF10 Request slot.

### Estimates from poll results

The Gateway keeps five decayed counts for each position: polls $`n_i`$, polls
that brought a valid Request $`m_i`$, frames between polls $`g_i`$, Requests
$`r_i`$ and accepted DATA $`d_i`$. The first three decay by 1/16 at each poll
of the position, the last two at each Request.

The smoothed share of polls with a Request is $`\phi_i=(m_i+0.5)/(n_i+1)`$. The
mean poll gap is $`\bar{g}_i=(g_i+g_0)/(n_i+1)`$ with $`g_0=1`$ frame, limited
to $`\tilde{g}_i=\min(\bar{g}_i,W)`$. Without this limit the estimated rate of
a rarely polled Client falls because it is rarely polled. For Poisson
arrivals a payload waits after a gap $`g`$ with probability
$`1-e^{-\lambda g}`$. Solving for the rate gives

```math
\hat{\lambda}_i=\min\!\left(2,\;\max\!\left(10^{-4},\;\frac{-\ln(1-\phi_i)}{\tilde{g}_i}\right)\right),\qquad(3)
```

limited to $`[10^{-4},2]`$ per frame. Estimating a Poisson rate from visits
that show only whether something changed is known from web crawling
[11]. Here it has a prior and forgets old polls. With $`x_i`$ frames since the last poll,
$`q_i=1-e^{-\hat{\lambda}_i x_i}`$ estimates the probability that a poll now
brings a Request. $`p_i=(d_i+1)/(r_i+2)`$ estimates the probability that a
Request ends in accepted DATA. It covers the link and also DATA that the
Gateway application refused.

These estimates have a limit. Let $`p^{\mathrm{R}}`$ be the probability that a
Client with a payload is heard, and $`u=\tau_i/T_i`$ the number of samples in
one poll interval $`\tau_i`$. In the mean the Gateway learns

```math
\hat{u}=-\ln\!\left(1-p^{\mathrm{R}}\left(1-e^{-u}\right)\right)\;\longrightarrow\;-\ln\!\left(1-p^{\mathrm{R}}\right)\quad(u\to\infty).\qquad(4)
```

Once several samples arrive between two polls, nearly every heard poll brings
a Request, and Clients with different periods get nearly the same rate
(Figure 4b).

### Priority and packing

$`h_i`$ is the number of frames since the last accepted DATA. It stands in for
the true age. The expected age of the newest waiting sample, given at least one
arrival, is
$`z_i=1/\hat{\lambda}_i-x_i e^{-\hat{\lambda}_i x_i}/(1-e^{-\hat{\lambda}_i x_i})`$,
at most $`h_i`$. Before the first poll of a session $`x_i=k`$, and before the
first accepted DATA $`h_i=k+1`$. The index is
$`I_i=\hat{\lambda}_i\,q_i\,p_i\,(h_i^2-z_i^2)`$.

A delivery changes the age from $`h_i`$ to $`z_i`$. The index is the estimated
decrease of the squared age, times its probability $`q_ip_i`$, times
$`\hat{\lambda}_i`$ in place of the unknown $`1/T_i`$. The squared age follows
Kadota et al. [10], and the sample age follows Kadota and Modiano
[15]. WiFresh squares the difference of the two ages instead [4]. None of these papers proves a bound for
the combination used here.

$`w_i`$ is the number of sent frames since the last poll, counting the frame
under decision. A Client is overdue when $`f_i=\mathbf{1}[w_i\ge R]`$ is 1. The
Gateway sorts by $`\kappa_i=(f_i,\,(1-f_i)I_i,\,w_i,\,-i)`$, compared from left
to right, larger first. Overdue Clients go first, the longest wait before the
others. The settings are decay 1/16, prior gap 1 frame, revisit factor 2.

The Gateway walks through this order and adds a Client if the group stays within
$`G`$ and $`T_{\mathrm{res}}(\mathcal{S}_k\cup\{i\})\le T_{\mathrm{frame}}`$.
Otherwise it tries the next one. This is a greedy fill and not the best possible
group.

### Bound on the wait

**Statement.** Within one Gateway session, Freshness Mode polls every Client
again within $`R+N-1`$ sent frames, with the largest $`W`$ of the interval.

**Argument.** A single Client at the largest payload of 64 B and SF10 fits a
frame, which the build checks. The first Client in the order is therefore
always in the group. Client $`i`$ is overdue from $`R`$ sent frames after its
last poll. From then on only Clients whose last poll was not later than that
of $`i`$ can stand before it. There are at most $`N-1`$. Each sent frame polls
the first of them, and a polled Client cannot return before $`i`$. After at
most $`N-1`$ such frames $`i`$ is first and is polled.

**Scope.** A frame counts when the Gateway saw its Beacon leave the radio in
time. The bound is not a bound in seconds, because a duty limit delays frames,
and not a bound on delivery, because a poll can fail. In Rotation Mode the gap
is $`W`$ sent frames while the SFs stay the same.

### Cost

The Gateway computes the group once for each frame, before it signs the Beacon.
The estimates take one logarithm and at most two exponentials for each Client,
the sort $`O(N\log N)`$, and the sweep length and packing $`O(NG)`$. The history
takes 32 B for each position, 4,096 B in total. It is allocated in both modes.
One selection with 128 Clients took 82.6 µs in the mean on a host computer
([log](../../logs/test/iteration-058-selection-bench.log)). The time on the
ESP32-S3 is NOT MEASURED.

### Closed form and reference

For Rotation Mode let $`\tau`$ be the time of one sweep, $`\pi_i`$ the
probability that a poll of a Client with a sample delivers it, $`\psi`$ the mean
age of its newest sample in periods (1/2 for periodic and 1 for Poisson
reports), and $`T_{\mathrm{D}}`$ the time from frame start to the end of DATA.
Equal sweeps, independent losses and a Client that keeps only its newest
sample give

```math
J_{\mathrm{ROT}}=\psi+\frac{1}{N}\sum_{i=1}^{N}\frac{1}{T_i}\left(T_{\mathrm{D}}+\tau\left(\frac{1}{\pi_i}-\frac{1}{2}\right)\right).\qquad(5)
```

As a reference, assume that the Gateway knows $`T_i`$ and $`\pi_i`$ and can
space the deliveries of each Client evenly. $`Y_i`$ is the time between two
deliveries and $`b`$ the number of polls in one second. Minimizing the age
under the poll budget $`\sum_i 1/(\pi_i\mathrm{E}[Y_i])=b`$ gives

```math
\mathrm{E}[Y_i]\propto\sqrt{\frac{T_i}{\pi_i}},\qquad
J_{\mathrm{REF}}=\psi+\frac{T_{\mathrm{D}}}{N}\sum_{i=1}^{N}\frac{1}{T_i}+\frac{1}{2Nb}\left(\sum_{i=1}^{N}\frac{1}{\sqrt{\pi_i T_i}}\right)^{2}.\qquad(6)
```

This is the optimum of the relaxed problem and not a lower bound for a real
rule, which can also poll just after a new sample appears. For equal links,
equal $`b`$ and a poll interval that dominates the other terms,

```math
\frac{J_{\mathrm{REF}}}{J_{\mathrm{ROT}}}\approx
\underbrace{\frac{1}{2-\pi}}_{\text{even spacing}}\cdot
\underbrace{\frac{\left(\sum_i T_i^{-1/2}\right)^{2}}{N\sum_i T_i^{-1}}}_{\text{demand split}}.\qquad(7)
```

Even spacing removes the full sweep that Rotation Mode waits after a lost
poll. It needs no difference between Clients. The demand split gives more
polls to Clients that report often, and is worth nothing for equal periods.

![The closed form for Rotation Mode follows the simulation. The estimate û flattens above a few samples in one poll interval.](figures/scheduler-comparison-theory.png)

**Figure 4.** (a) Equation 5 against the simulation, one point for each
scenario. (b) Equation 4 for the SF7 links of the
model: the estimate û of the number of samples in one poll interval flattens.
Source: iteration 087 and `tools/scheduler_comparison.py`.

<!-- GAP w2-headroom: points at 1 % duty in Figure 4a, and the median error of Equation 5 in Section 7 -->

## 6. Experimental design

Within a seed both modes get the same reporting times, links and channel
draws. The seed is the unit of analysis, and every comparison is paired. The
packets, reservation, retries, group limit and airtime budget are equal.

| | Fixed-SF grid (`MODEL`) | Evaluation plans (`MODEL`) | State machines (`HOST_SM`) |
|---|---|---|---|
| Iteration | 087 | 066, with 073 and 076 for 1 % duty | 066, repeated in 067 |
| Clients | 16, 64, 128 | 8 to 128, base 16 | 10 |
| Reporting | Equal periods of 300 s; 60 s for 3 of 16, 12 of 64 or 25 of 128 Clients and 900 s for the others; log-uniform from 60 to 3,600 s, periodic or Poisson | 60 s for 20 % and 900 s for 80 % as base. Variants: equal, log-uniform, Poisson, bursty, one quarter and one tenth of the periods | 30 s for 2 and 300 s for 8 Clients |
| SF | All SF7, or drawn with probabilities 0.4, 0.3, 0.2 and 0.1 for SF7 to SF10 | Firmware SF rule `LEGACY`. Others as repeats | `LEGACY`, 5 dB SNR |
| Duty limit | None, or 1 % nominal | None, 1 % or 10 % nominal | None |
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
| Launch | Exactly at the slot | Exactly at the slot, or with a random error |

A Client keeps only its newest sample. The fixed-SF grid takes over new samples
at the Beacon, while the firmware can still replace a sample until the Request.
[Grid model](../../tools/freshness_model.cpp),
[engine reference](../../tools/experiments/engine/README.md)

Both models charge nominal airtime. The firmware also requires that 2 s stay
free at each admission, so it can send fewer frames in some windows. Every
value under a duty limit in this report is therefore nominal, without the 2 s
reserve of the firmware.

<!-- GAP w2-headroom: replace this paragraph and the 1 % values of the fixed-SF grid by the rerun with the reserve -->

Further rules serve as references or remove one part of Freshness Mode:

| Rule | Selection |
|---|---|
| `FR_UNIFORM` | Freshness Mode with weight 1 in place of $`\hat{\lambda}_i`$. It still uses $`\hat{\lambda}_i`$ in $`q_i`$ and $`z_i`$. |
| `FR_COST` | Freshness Mode with the index divided by the slot time of the Client |
| `MAX_AGE` | Longest time since accepted DATA first |
| `MAX_NORM_AGE` | The same time divided by the reporting period, which this rule knows |
| `EDF_DEADLINE` | Earliest deadline first, with known deadlines |
| `ALOHA` | Clients send at random without control, feedback or retry |

<!-- GAP w4-results: add the arms of iteration 088 (LRP_SKIP, MW_PERIOD, QUEUE_GREEDY, FRESHNESS_SILENT_LIMIT) and a design column. -->

The primary outcome is $`J`$. Differences are Freshness Mode minus Rotation
Mode, with two-sided 95 % Student t intervals of the paired differences in
brackets. The interval estimates the mean difference in one scenario and is
not adjusted for the number of scenarios. The Wilcoxon signed-rank test answers
another question: whether the paired differences are symmetric around zero.
The Holm adjustment applies to these tests only and limits the chance of one
or more false rejections in a family. In the fixed-SF grid the family is the
48 scenarios, in the evaluation plans all metrics, scenarios and contrasts of
one group.

A scenario of the evaluation plans stops when the interval of $`J`$ for every
compared policy has a half-width of at most 5 % of the reference mean, or at 60
seeds. In iteration 066, 19 of 47 scenarios met that target. Neither intervals
nor tests are corrected for this rule, so these runs are exploratory. The rule
looks at the width of an interval and not at its sign.

A scenario is one configured cell of a plan. Two scenarios count as equal when
the mean ages of both modes agree to four decimals.

| Runs | Plan committed to Git before the run | Note |
|---|---|---|
| Fixed-SF grid | No | Seeds 1 to 10 also set the limit on $`\bar{g}_i`$ and rejected the cost divisor. Seeds 11 to 20 set nothing. |
| Evaluation and validation plans | Yes, before iteration 059 | Iteration 066 repeats them with the same seeds after firmware changes, so it is no independent validation. |
| Iteration 073 | Yes | Joint test of age and service. The stopping rule above applied and ended it at ten seeds. |
| Iteration 076 | Yes | Ten seeds fixed in the plan, with the bootstrap interval |
| State machines | No | |
| Groups by regime, and RQ3 with adaptive SF | No | Chosen after the runs |

The first fixed-SF grid (iteration 058) charged a whole frame to the duty
window at the start of the frame (ERR-164). The grid of iteration 087 charges
each packet at its slot and replaces it.
[Study plans](../../tools/experiments/configs/STUDY_PLANS.md),
[commands](EXPERIMENTS.md)

## 7. Results

### RQ1. Age

**Fixed SFs (`MODEL`).** The age was lower with Freshness Mode in 46 of 48
scenarios, by 4.1 to 28.4 %, and higher in 2. All 48 intervals exclude zero,
and all 48 adjusted tests have p < 0.05. Seeds 11 to 20, which set nothing in
the design, agree in the direction of all 48 intervals. Ten seeds are too few
for an adjusted test, whose p cannot fall below 0.094.
[Log](../../logs/test/iteration-087-slot-times.log),
[rows](../../logs/test/iteration-087-slot-times-raw.csv.gz)

<!-- GAP w2-headroom: every 1 % value and count in this subsection, and Figure 5 -->

| Regime | Scenarios | Lower, higher | Age, Rotation Mode | Age, Freshness Mode | Reduction | Median |
|---|---:|---:|---:|---:|---:|---:|
| No duty limit, unequal periods | 18 | 16, 2 | 0.818 to 4.436 | 0.702 to 3.556 | −1.9 to 28.4 % | 17.6 % |
| No duty limit, equal periods | 6 | 6, 0 | 0.760 to 3.322 | 0.667 to 2.762 | 7.7 to 16.9 % | 12.9 % |
| 1 % duty (nominal), 16 Clients | 8 | 8, 0 | 7.238 to 11.680 | 6.417 to 9.462 | 11.3 to 21.0 % | 16.4 % |
| 1 % duty (nominal), 64 and 128 Clients | 16 | 16, 0 | 22.906 to 82.616 | 18.654 to 62.976 | 17.7 to 26.1 % | 21.9 % |

| Clients, reporting, SF, duty limit | Rotation Mode | Freshness Mode | Difference [95 % interval] |
|---|---:|---:|---:|
| 16, Poisson, SF7, none | 1.329 | 1.345 | +0.016 [0.008, 0.024] |
| 16, Poisson, mixed, none | 1.505 | 1.534 | +0.029 [0.003, 0.054] |
| 64, two periods, mixed, none | 2.212 | 1.584 | −0.627 [−0.667, −0.588] |
| 128, two periods, SF7, none | 2.536 | 2.035 | −0.501 [−0.531, −0.471] |
| 128, two periods, SF7, 1 % nominal | 54.889 | 44.676 | −10.213 [−11.906, −8.520] |
| 128, two periods, mixed, 1 % nominal | 82.616 | 62.976 | −19.639 [−22.836, −16.443] |

The first two rows are the two losses. The second is weak: Freshness Mode was
older in 14 of 20 seeds. The third row has the largest relative gain. In the
last two rows the data are 45 to 83 periods old, so neither mode follows the
reports. At 1 % duty with 64 or 128 Clients the average Client was above twice
its period for at least 87 % of the time in the mean of every scenario, and for
at least 82 % in every single run.

Time above twice the period was lower in 40 scenarios, higher in 2 and
inconclusive in 6. The age of the oldest Client, which is
the largest of the mean ages of the individual Clients, was lower in 44, higher
in 1 and inconclusive in 3.

![Age relative to Rotation Mode, change caused by the demand weight, and longest gap between two polls](figures/scheduler-comparison-results.png)

**Figure 5.** (a) Age relative to Rotation Mode against the number of samples
that arrive for each poll in Rotation Mode. (b) Age of `FR_UNIFORM` minus age of
Freshness Mode, in percent of the Rotation Mode age. (c) Longest gap of any run.
Points are means over 20 seeds with 95 % intervals. Source: iteration 087.

**Adaptive SFs (`MODEL`).** Two deadline variants do not change the age,
and the 1 % budget of the model equals the 1 % profile. The 17 scheduling
scenarios that the firmware accepts therefore hold 14 distinct ones. In the
robustness plan three clock drifts equal the base case to four decimals.
[Runs of iteration 066](../../logs/test/iteration-066-experiments/)

| Plan | All scenarios: lower, higher, inconclusive | Distinct ones: lower, higher, inconclusive | Change of the age | Adjusted p < 0.05 in all: lower, higher |
|---|---:|---:|---:|---:|
| Scheduling | 17: 16, 1, 0 | 14: 13, 1, 0 | −35.5 to +8.4 % | 16, 0 |
| SF rules | 11: 10, 0, 1 | 11: 10, 0, 1 | −31.0 to −0.2 % | 9, 0 |
| Robustness | 12: 12, 0, 0 | 9: 9, 0, 0 | −53.2 to −7.9 % | 6, 0 |
| Validation, other seeds | 6: 6, 0, 0 | 6: 6, 0, 0 | −32.0 to −5.4 % | 3, 0 |

| Scheduling scenario | Rotation Mode | Freshness Mode | Difference [95 % interval] | Seeds |
|---|---:|---:|---:|---:|
| Base, 16 Clients, no duty limit | 0.933 | 0.741 | −0.191 [−0.211, −0.172] | 60 |
| 128 Clients, no duty limit | 3.205 | 2.283 | −0.922 [−0.989, −0.855] | 40 |
| 128 Clients, 1 % duty (nominal) | 59.14 | 55.51 | −3.63 [−4.93, −2.34] | 50 |
| 16 Clients, 10 % duty (nominal) | 1.478 | 1.602 | +0.124 [0.067, 0.182] | 60 |

The loss at 10 % duty is not significant after the adjustment. There
Freshness Mode sent 143.7 frames in an hour against 168.4, because more of its
frames carry Requests and then cost a Grant and four bitmaps.

**Firmware state machines (`HOST_SM`).** The intervals favor Freshness Mode in
all 12 scenarios for the age and for the delivery ratio, without adjustment
for multiple comparisons. Launch delays of 8, 24 and 40 ms change the mean ages by at
most 0.0001 against the first row. The table joins these four scenarios.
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

**Other rules (`MODEL`, iteration 066).** The counts are distinct scenarios. For
`EDF_DEADLINE` there are 16, because the deadlines matter to it.

| Freshness Mode against | Lower | Higher | Inconclusive |
|---|---:|---:|---:|
| `MAX_AGE` | 12 | 0 | 2 |
| `EDF_DEADLINE`, known deadlines | 12 | 3 | 1 |
| `MAX_NORM_AGE`, known periods | 7 | 6 | 1 |
| `ALOHA`, fixed SF for each link | 10 | 3 | 1 |

Freshness Mode is not the best rule in every case. `MAX_NORM_AGE` had the lower
age at 1 % nominal duty with 128 Clients, 50.73 against 55.51, and at one tenth of the
periods, 3.410 against 4.174. `ALOHA` had the lower age in the three distinct scenarios
with a duty limit. With 128 Clients at 1 % nominal duty and a fixed SF for each
link the ages were 2.34 and 53.07.
[Summary](../../logs/test/iteration-066-results-summary.txt)

<!-- GAP w2-rerun: MAX_AGE, FR_NO_LEARN and FR_COST at 1 % duty in the corrected fixed-SF grid. The archived finding (MAX_AGE lower than Freshness Mode in 15 of 16 scenarios with 64 or 128 Clients) comes from the grid before the correction and is not cited until the rerun. -->
<!-- GAP w4-results: share of the gain that comes from skipping Clients (LRP_SKIP), and distance to MW_PERIOD and QUEUE_GREEDY. -->

**Where the gain comes from.** By Equation 7, even spacing alone is worth
18.9 % on the modeled SF7 links and 20.4 to 21.2 % with mixed SFs. The demand
split is worth 22.5 to 34.7 % for the unequal periods. At 1 % duty with 64 or
128 Clients the gains were:

| Periods, SF | Freshness Mode below Rotation Mode | Even spacing alone | Reference below Freshness Mode |
|---|---:|---:|---:|
| Equal, SF7 | 18.6 to 19.0 % | 18.9 % | 9.5 to 11.2 % |
| Equal, mixed | 24.4 to 24.6 % | 20.8 to 20.9 % | 9.8 to 12.5 % |
| Unequal, SF7 | 17.7 to 19.9 % | 18.9 % | 31.2 to 40.4 % |
| Unequal, mixed | 23.8 to 26.1 % | 20.7 to 21.2 % | 28.6 to 43.0 % |

The gain is almost the same for equal and unequal periods. It is consistent
with even spacing, plus 7.9 to 13.1 % more polls in an hour from packing with
mixed SFs. The demand split is not visible in this regime. No experiment
separated these parts. Equation 5 matched the simulated age of Rotation Mode
with a median error of 5.3 %, from −21.0 to −1.2 % at 1 % duty and from −0.8
to +11.7 % without a limit. It takes the poll rate from the same run, so this
checks the algebra and does not validate the channel.

**Answer.** Hypothesis 1 is supported against Rotation Mode in 46 of 48
fixed-SF scenarios, in 13 of 14 distinct scheduling scenarios with adaptive SFs
and in the host tests. It is not supported with 16 Clients under light Poisson
load and at 10 % duty.

### RQ2. Cost

**Wait for a poll (`MODEL`, fixed SFs).** No run exceeded the bound. The longest
gap was about twice as long in sent frames as in Rotation Mode, and it was
longer in seconds in all 48 scenarios.

<!-- GAP w2-headroom: the two columns at 1 % duty -->

| Clients, SF | Rotation Mode, sent frames | Freshness Mode, sent frames | Bound | Rotation Mode, 1 % nominal | Freshness Mode, 1 % nominal |
|---|---:|---:|---:|---:|---:|
| 16, SF7 | 6 | 12 | 27 | 1.0 h | 1.2 h |
| 16, mixed | 12 | 24 | 35 | 2.0 h | 2.1 h |
| 64, SF7 | 22 | 44 | 107 | 3.0 h | 5.0 h |
| 64, mixed | 43 | 84 | 139 | 5.0 h | 8.1 h |
| 128, SF7 | 43 | 86 | 213 | 5.1 h | 9.2 h |
| 128, mixed | 78 | 154 | 259 | 8.1 h | 15.2 h |

The longest gap between deliveries is a different quantity. With adaptive SFs
it was shorter with Freshness Mode in 16 of 17 scenarios and inconclusive with
128 Clients at 1 % duty.

**Transmit time.** Clients transmitted more in 41 of 48 fixed-SF scenarios and
less in 4. With adaptive SFs they transmitted more in all 17, by 1.5 to 68.6 %,
median 22.0 %. The Gateway transmitted more in 13 of 17, median +5.4 %. In the
host test without added loss a Client transmitted 10.310 s in a run against
7.176 s. Part of this carries more delivered samples. Energy is NOT MEASURED.

**Service at 1 % nominal duty with 128 Clients.** The plan of iteration 073 set
a joint test before the run: a lower age, no Client with a gap of ten of its
periods or more, and no pair of runs with an older oldest Client, a longer
delivery gap or a longer recovery. The age part passed and the test failed,
because all 128 Clients had a gap of at least ten of their periods in both
modes. Each run includes one Gateway restart. The intervals are 95 % bootstrap
intervals, as planned.

| Iteration, condition | Rotation Mode | Freshness Mode | Difference [bootstrap interval] | Adjusted p |
|---|---:|---:|---:|---:|
| 073, no added loss | 70.18 | 65.16 | −5.03 [−7.16, −2.72] | 0.064 |
| 073, 10 % control loss | 86.63 | 80.18 | −6.45 [−8.81, −4.30] | 0.047 |
| 076, 10 % control loss, no restart | 77.31 | 70.96 | −6.36 [−11.04, −2.29] | 0.938 |
| 076, 10 % control loss, restart | 85.25 | 82.11 | −3.14 [−6.50, 0.02] | 1.000 |

**Absent Clients.** A Client that never answers keeps an age that grows
without limit. Its estimates settle: after many silent polls $`\phi_i`$
approaches $`0.5/17`$ and $`p_i`$ stays at 1/2. The index then grows with the
square of the time, passes that of live Clients and takes polls from them
(`ANALYTICAL`, from the equations of [Section 5](#5-group-selection)). The
bound still holds, but the age of the live Clients can rise.

<!-- GAP w4-results: ages of the live Clients with absent Clients, Hypothesis 2b, and the candidate with a limit for silent Clients. Until then hypothesis 2b is open. -->

**Answer.** Hypothesis 2a is supported: the bound has a proof and no run
violated it. The price is a longest wait of about twice the sweep and more
transmit time of the Clients. Hypothesis 2b is open.

### RQ3. Value of the learned demand

`FR_UNIFORM` replaces only the weight $`\hat{\lambda}_i`$ by 1, so this tests the
weight and not all learning. The table counts fixed-SF scenarios (`MODEL`,
iteration 087) by the 95 % interval, one scenario at a time. The last column
but one gives the scenarios that keep p < 0.05 when the signed-rank tests are
adjusted over all 48.

<!-- GAP w2-headroom: the two rows at 1 % duty and the adjusted counts -->

| Regime | Weight lowers the age | Weight raises the age | Inconclusive | Adjusted: lowers, raises | Effect in points of the Rotation Mode age |
|---|---:|---:|---:|---:|---:|
| No duty limit, unequal periods | 17 | 0 | 1 | 17, 0 | +0.7 to +33.3 |
| No duty limit, equal periods | 0 | 6 | 0 | 0, 6 | −2.5 to −0.6 |
| 1 % duty (nominal), 16 Clients | 6 | 0 | 2 | 4, 0 | +0.1 to +4.0 |
| 1 % duty (nominal), 64 and 128 Clients | 0 | 10 | 6 | 0, 3 | −2.7 to +0.1 |

A positive effect means that the weight lowered the age. Without a duty limit
and with unequal periods the weight decides the result: `FR_UNIFORM` was
older than Rotation Mode in 11 of the 18 scenarios. At 1 % duty with 64 or 128
Clients it was younger than Rotation Mode in all 16, without the weight.
Equation 4 is a likely cause. At 25 to 86 samples for each poll the estimate
is nearly the same for every Client.

With adaptive SFs the weight lowered the age in 9 of 14 distinct scheduling
scenarios, by 5.5 to 28.3 points, was inconclusive in 3 and raised it in 2: at
10 % duty by 23.1 points [17.9, 28.3] and at one tenth of the periods by 4.5
[1.1, 7.9]. The weight thus causes the loss at 10 % duty.

**Rejected variant.** Dividing the index by the slot time (`FR_COST`) raised the
age in 12 of all 17 scheduling scenarios and lowered it in none. After the
adjustment two were higher. The firmware does not use it.

**Answer.** Hypothesis 3 is supported in 17 of 18 fixed-SF scenarios without a
duty limit and with unequal periods. At 1 % nominal duty it is supported in 6 of
8 scenarios with 16 Clients and in none of 16 with 64 or 128 Clients, where 10
speak against it and 6 are inconclusive.

### RQ4. Results on air

NOT MEASURED. No radio run compares the modes. Launch timing, range, energy and
the selection time on the ESP32-S3 have no result.
[Section 10](#10-feasibility-for-an-industrial-installation) describes the
first study.

## 8. Discussion

### Which mode to use

| Situation | Mode | Reason |
|---|---|---|
| All Clients fit in one frame | Either | Both choose the same group. |
| More Clients than fit, all reachable, mean age matters | Freshness Mode | Lower age in 46 of 48 modeled scenarios |
| The longest wait must be short and easy to state | Rotation Mode | $`W`$ sent frames against $`R+N-1`$ |
| Some Clients may be off or out of range for long | Rotation Mode until hypothesis 2b is settled | An absent Client attracts polls in Freshness Mode. |
| About 16 Clients with random reports and light load | Rotation Mode | Freshness Mode was 1.2 and 1.9 % older. |
| 1 % duty with 64 or more Clients and periods from 1 to 60 min | Neither | Data are tens of periods old. Use fewer Clients or longer periods. |

Rotation Mode stays the default of the firmware.

<!-- GAP w2-headroom: the statements on 1 % duty in this section and in the conclusion -->

### Results against the method

The gain is relative, and it is steadiest where it matters least. At 1 % duty
with 64 or 128 Clients Freshness Mode was younger in all 16 scenarios, yet the
data were tens of periods old in either mode. In the same regime the learned
demand, which is the idea behind the rule, adds nothing. Even spacing and
packing explain the gain there, and a simpler rule may reach it. Part of the
gain has an even simpler source: Rotation Mode closes a frame at the first
Client that does not fit, while Freshness Mode skips it.

Learning also competes with knowledge. The rule that knows the reporting
periods was better in 6 of 14 scenarios, and the operator of a plant often
knows them. Learning is of use when the periods are not configured, change
over time, or follow events. The firmware cannot yet use configured periods.

In the three tested scenarios with a duty limit `ALOHA` kept younger data than
any scheduled rule. The measurements of Metin et al. point the same way: under a
duty limit their LoRa nodes had fresher data without feedback from the gateway
[25]. The reason is the budget. In `ALOHA` each Client spends its own, while
every scheduled frame spends that of the one Gateway. `ALOHA` in the model gives
no acknowledgment, no authenticated schedule and no bound on the wait, so the
two do not offer the same service. In the tested scenarios, central scheduling
under a duty limit is therefore justified by confirmed delivery, an
authenticated schedule or a bounded wait, and not by the age. Other networks on
the channel and bursts of interference were not tested for `ALOHA`, so this does
not decide the choice for a site.

### Cost of signed control

The six Gateway packets of a frame with three Clients take 3.713 s. Without
their 64 B signatures they would take 1.993 s (`ANALYTICAL`, same airtime
formula, no replacement tag). In one full
exchange with three Clients signatures are thus 46 % of the Gateway airtime,
and the four bitmaps are 62 %. A shorter
feedback phase, other bitmaps and pricing the duty budget in the index were
modeled earlier, and each missed a criterion set before the test
([open work](../agents/STATE.md#on-the-host)).

## 9. Threats to validity

| Type | Threat | Consequence or treatment |
|---|---|---|
| Construct | Division by the period gives fast Clients more weight, and the index favors the same Clients. The mean hides long gaps. | The longest gap, the oldest Client and the time above twice the period are reported beside the mean. |
| Construct | The model and the host tests keep only the newest sample. The stock firmware queues samples in order. | With a queue the delivered sample can be older than modeled. |
| Internal | The modes differ in ranking and in packing. | The effects are not separated. <!-- GAP w4-results --> |
| Internal | The channel uses the decode thresholds that the SF rule assumes. `FIXED_LINK` starts with the true link margin. | Results on SF rules are favorable to these rules. The fixed-SF grid does not depend on them. |
| Internal | Model and firmware share the reservation and airtime code. | An error in that code would not show. |
| Internal | Launch errors have a large effect, see below. | Launch timing is the first quantity to measure. |
| Construct | The mean covers a finite window. In the largest grid scenarios at 1 % duty the warm-up holds about six polls of each Client. | A slow rise of the age would not show. No run compares successive windows. |
| External | Links, interference and up to 128 Clients are modeled. Clients report independently and no other LoRa network is present. | The numbers do not transfer to a site. |
| External | Meters often report periodically. With a random phase a sample then waits after a gap $`g`$ with probability $`\min(g/T_i,1)`$, while the estimator assumes $`1-e^{-g/T_i}`$. At $`g=T_i`$ these are 1 and 0.63. | Three of the four reporting patterns of the grid are periodic with random phases. Meters that report at the same moment and periods that change were not tested. |
| Conclusion | Scenarios share seeds, and some are identical. | "46 of 48" describes the grid. It is not a test over independent cases. |
| Conclusion | The validation plan changes the seeds and not the generator. After the adjustment three of its six differences have p < 0.05. | It shows directional agreement in the model only. |
| Conclusion | At 1 % duty the plans with adaptive SFs simulate 24 h, and one sweep of 128 Clients with mixed SFs takes 23,432 s. | Few sweeps are averaged. The fixed-SF grid uses 168 h. |

The robustness plan adds a random launch error to every packet. With a standard
deviation of 5 ms the age rose from 0.911 to 11.260 in Rotation Mode and from
0.729 to 5.611 in Freshness Mode. With 100 ms it reached 74.959 and 53.901
(`MODEL`). The engine treats a packet that starts before its nominal time as
lost, so about half of all packets fail for any random error around zero. The
host tests inject another fault: in one of eight frames the Gateway stalls, and
in another the DATA of one Client leaves 8 to 40 ms late. That stays inside the
launch window and changed almost nothing. The two results do not contradict each
other. The model shows how much depends on a launch that is never early. The
boards have not been measured in this respect.

## 10. Feasibility for an industrial installation

The functions work in host tests of the firmware code. This is consistent with
an experimental proof of concept of the critical functions, level 3 in the
[NASA definition](https://esto.nasa.gov/trl/). Level 4 is open. It would need an
integrated network of several live Clients in the laboratory, with limits set
before the test.

| Limit | Value | Class |
|---|---|---|
| Radio | One half-duplex Gateway, one SF at a time. Its failure stops the network. | Design |
| Clients in one frame at 32 B | 3 at SF7, 2 at SF8 or SF9, 1 at SF10 | `ANALYTICAL` |
| Sweep, 8 Clients at SF7 | 45 s without a duty limit. At 1 % duty 1,104 s nominal, 1,260 s for planning | `ANALYTICAL` |
| Sweep, 128 Clients at SF7 | 645 s without a duty limit. At 1 % duty 15,956 s nominal, 18,060 s for planning | `ANALYTICAL` |
| Sweep, 128 Clients at SF10 | 1,920 s without a duty limit. At 1 % duty 43,857 s nominal, 53,760 s for planning | `ANALYTICAL` |
| SF10 Clients polled once in 8 h at 1 % duty, one full exchange each | 84 by airtime alone, 68 with the planning interval of 420 s | `ANALYTICAL` |
| Power without a duty limit | −1.3 dBm EIRP, the far-field equivalent of the limit of 50 mV/m at 3 m, rounded down | Computed from the rule |
| Range, energy, launch timing | NOT MEASURED | none |

The nominal interval divides the transmit time by the limit. The planning
interval also keeps the 2 s reserve and counts whole frames in each window.
[Service intervals](../en/RF_PROFILES.md#schedule-feasibility),
[planner log](../../logs/test/iteration-077-model.log)

These limits conflict. The profile without a duty limit allows frequent polls
at very low power, and the profile with more power allows few polls. The
results do not show that 128 Clients are practical. A small group with
reporting periods of several minutes is the realistic first target.

An installation should show four things in this order: stable exchange and
restart of one pair, delivery with four and then eight live Clients, the link
margin at each meter, and the 95th percentile of the delivery gap with one
Client switched off. The operator of the plant sets the limit for that gap
first. The transmit profile must be permitted at the site.

### Smallest physical study

Two boards can test hypothesis 4a. This is a conformance test: it asks whether
the board selects as the host code does, and not whether the data are younger.
The registry holds eight Clients of which one exists. A frame holds at most
three, so the modes can choose different groups. Whether they do is a separate
check on the predicted trace, because two rules can agree on a given history.

| Item | Design |
|---|---|
| Factor | Selection mode. Only the Gateway image changes. |
| Placement | Near: at least 3 m with line of sight. Far: median Request SNR at least 10 dB lower, with at least 60 % of the polls answered. The SNR covers heard Requests only, so the share of answered polls is reported with it. |
| Control | One registered Client, 120 sent frames in each mode. Both modes must poll it in every frame. |
| Repeats | Four pairs of runs, two in each placement. A run has 600 sent frames, 150 min without a duty limit. |
| Order | Rotation Mode first in pairs 1 and 4, Freshness Mode first in pairs 2 and 3 |
| Fixed | Commit, frequency, power, 32 B payload, antenna height and direction, supply. DATA at SF7 by the build option `ADAPTIVE_LORA_FIXED_SF_COMPARISON`, because the SF rule would change it. |
| Prediction | A replay of the selection code gives the share of frames that poll the live Client, early and late in the run. It is committed with its log before the first run. |
| Primary result | That share in both windows, as four paired differences |
| Log of each frame | Session and frame number, sent-frame count, whether the Beacon counted, group, desired and reserved DATA SF, Request SF, payload limit, and for each member Request, accepted DATA and duplicate |
| Check of the manipulation | The predicted groups of the two modes differ in a share of frames that is stated before the run. |
| Check of hypothesis 4a | The logged inputs are fed to the selection code on a host, and every group is compared. |
| Stop | After four valid pairs. An invalid run is repeated once, and both are reported. |

The prediction and the replay script do not exist yet. At 1 % duty about nine
full exchanges fit in an hour, so 600 of them would take about 67 h. Frames that
poll only absent Clients end after the Beacon and use less airtime, so the run
can be shorter. Its duration needs its own prediction.

This study cannot show an age gain between live Clients, capacity, fairness,
range in a plant, power or slot timing. Hypothesis 4b needs a separate study with
at least four live Clients at SF7, the generation time of each sample on one
common clock, and an analysis by pairs of runs.
[Bench procedures](../en/EXPERIMENT_PROCEDURES.md#p1-compare-the-group-selection-rules)

## 11. Conclusion

A Gateway with one radio can lower the mean age of its data by choosing the
Clients of each frame from earlier poll results. In the model the age was lower
in 46 of 48 scenarios, at the price of a longest wait of about twice the
rotation. The learned demand helps only while polls are frequent compared with
the reports. At 1 % duty with 64 or 128 Clients the airtime of signed control
limits the network, and neither rule keeps the data current. Whether the gain
exists on air is unknown.

## Reproduction

[EXPERIMENTS.md](EXPERIMENTS.md) gives the command for each table and figure.
[CLAIMS.md](CLAIMS.md) links each claim to its files. The tables of
[Section 7](#7-results) come from three commands that read the retained runs:

```sh
python tools/scheduler_comparison.py
python -m tools.experiments.report_tables
python -m tools.experiments.claims --check
```

## References

"Full text searched" means that the text was searched for the points used here
and not read from start to end. Works marked as abstract only must be read in
full before a submission.

1. A. R. Hevner, S. T. March, J. Park, and S. Ram, "Design Science in Information Systems Research," *MIS Quarterly*, vol. 28, no. 1, pp. 75–106, 2004. [DOI](https://doi.org/10.2307/25148625). Bibliographic record only.
2. K. Peffers, T. Tuunanen, M. A. Rothenberger, and S. Chatterjee, "A Design Science Research Methodology for Information Systems Research," *J. Manage. Inf. Syst.*, vol. 24, no. 3, pp. 45–77, 2007. [DOI](https://doi.org/10.2753/MIS0742-1222240302). Bibliographic record only.
3. M. Petticrew and H. Roberts, *Systematic Reviews in the Social Sciences*. Wiley, 2006. [DOI](https://doi.org/10.1002/9780470754887). Bibliographic record only.
4. I. Kadota, M. S. Rahman, and E. Modiano, "WiFresh: Age-of-Information from Theory to Implementation," in *Proc. Int. Conf. Comput. Commun. Netw. (ICCCN)*, 2021, pp. 1–11. [DOI](https://doi.org/10.1109/ICCCN52240.2021.9522228). Full text searched, open copy [arXiv:2012.14337](https://arxiv.org/abs/2012.14337).
5. S. R. Sahoo, A. Gamage, N. Kumar, and A. Easwaran, "LoRaHART: Hardware-Aware Real-Time Scheduling for LoRa," in *Proc. 37th Euromicro Conf. Real-Time Syst. (ECRTS)*, LIPIcs, vol. 335, 2025, pp. 10:1–10:28. [DOI](https://doi.org/10.4230/LIPIcs.ECRTS.2025.10). Full text searched.
6. A. Balci, B. Saatci, E. Atak, and E. Uysal, "Implementation of an Age Prioritized Wi-Fi Network with Multi-Armed Bandit Polling," in *Proc. Int. Conf. Comput., Netw. Commun. (ICNC)*, 2025, pp. 770–774. [DOI](https://doi.org/10.1109/ICNC64010.2025.10993516). Abstract only.
7. A. Balcı, "Implementation and Evaluation of an Age-Aware Wi-Fi Uplink," M.S. thesis (not peer-reviewed), Middle East Technical University, 2025. [Repository](https://open.metu.edu.tr/handle/11511/112972). Full text searched.
8. C. Li, S. Li, and Y. T. Hou, "A General Model for Minimizing Age of Information at Network Edge," in *Proc. IEEE INFOCOM*, 2019, pp. 118–126. [DOI](https://doi.org/10.1109/INFOCOM.2019.8737437). Full text searched, author copy.
9. Z. Huang, W. Wu, C. Fu, V. Chau, X. Liu, J. Wang, and J. Luo, "AoI-Guaranteed Bandit: Information Gathering Over Unreliable Channels," *IEEE Trans. Mobile Comput.*, vol. 23, no. 10, pp. 9469–9486, Oct. 2024. [DOI](https://doi.org/10.1109/TMC.2024.3367869). Abstract only.
10. I. Kadota, A. Sinha, E. Uysal-Biyikoglu, R. Singh, and E. Modiano, "Scheduling Policies for Minimizing Age of Information in Broadcast Wireless Networks," *IEEE/ACM Trans. Netw.*, vol. 26, no. 6, pp. 2637–2650, Dec. 2018. [DOI](https://doi.org/10.1109/TNET.2018.2873606). Full text searched, open copy [arXiv:1801.01803](https://arxiv.org/abs/1801.01803).
11. U. Upadhyay, R. Busa-Fekete, W. Kotlowski, D. Pal, and B. Szorenyi, "Learning to Crawl," in *Proc. AAAI Conf. Artif. Intell.*, vol. 34, no. 4, pp. 6046–6053, 2020. [DOI](https://doi.org/10.1609/aaai.v34i04.6067). Full text searched, open copy [arXiv:1905.12781](https://arxiv.org/abs/1905.12781).
12. I. Shinko, E. Ballasheni, A. Zyle, D. Nace, E. Mece, V. Kolici, and A. Shehu, "Age-of-Information-Aware Sensor Placement and Scheduling for LoRaWAN Precision Agriculture," in *Proc. Int. Congr. Smart Agric. Sustain. Syst. Eng. (SmartAgri&SuSY)*, 2026, pp. 1–6. [DOI](https://doi.org/10.1109/SMARTAGRISUSY71530.2026.11690728). Abstract only.
13. T. Ngo et al., "TDMA-Based LoRa IoT Architecture with FreeRTOS for Real-Time Multi-Node Bridge Structural Health Monitoring," *Sensors*, vol. 26, no. 14, Art. no. 4381, 2026. [DOI](https://doi.org/10.3390/s26144381). Part of the text read.
14. A. Kosta, N. Pappas, and V. Angelakis, "Age of Information: A New Concept, Metric, and Tool," *Found. Trends Netw.*, vol. 12, no. 3, pp. 162–259, 2017. [DOI](https://doi.org/10.1561/1300000060). Bibliographic record only.
15. I. Kadota and E. Modiano, "Minimizing the Age of Information in Wireless Networks with Stochastic Arrivals," *IEEE Trans. Mobile Comput.*, vol. 20, no. 3, pp. 1173–1185, Mar. 2021. [DOI](https://doi.org/10.1109/TMC.2019.2959774). Full text searched, open copy [arXiv:1905.07020](https://arxiv.org/abs/1905.07020).
16. Y.-P. Hsu, E. Modiano, and L. Duan, "Scheduling Algorithms for Minimizing Age of Information in Wireless Broadcast Networks with Random Arrivals," *IEEE Trans. Mobile Comput.*, vol. 19, no. 12, pp. 2903–2915, Dec. 2020. [DOI](https://doi.org/10.1109/TMC.2019.2936199). Full text searched, open copy [arXiv:1712.07419](https://arxiv.org/abs/1712.07419).
17. A. Gong, T. Zhang, H. Chen, and Y. Zhang, "Age-of-Information-based Scheduling in Multiuser Uplinks with Stochastic Arrivals: A POMDP Approach," in *Proc. IEEE GLOBECOM*, 2020, pp. 1–6. [DOI](https://doi.org/10.1109/GLOBECOM42002.2020.9348022). Full text searched, open copy [arXiv:2005.05443](https://arxiv.org/abs/2005.05443).
18. Y. Shao, Q. Cao, S. C. Liew, and H. Chen, "Partially Observable Minimum-Age Scheduling: The Greedy Policy," *IEEE Trans. Commun.*, vol. 70, no. 1, pp. 404–418, Jan. 2022. [DOI](https://doi.org/10.1109/TCOMM.2021.3123362). Full text searched, open copy [arXiv:2009.13441](https://arxiv.org/abs/2009.13441).
19. J. Liu, R. Zhang, A. Gong, and H. Chen, "Optimizing Age of Information in Wireless Uplink Networks With Partial Observations," *IEEE Trans. Commun.*, vol. 71, no. 7, pp. 4105–4118, Jul. 2023. [DOI](https://doi.org/10.1109/TCOMM.2023.3265091). Full text searched, open copy [arXiv:2202.03152](https://arxiv.org/abs/2202.03152).
20. J. Liu, Q. Wang, and H. Chen, "Optimizing Information Freshness in Uplink Multiuser MIMO Networks With Partial Observations," *IEEE Trans. Commun.*, vol. 73, no. 5, pp. 3380–3393, May 2025. [DOI](https://doi.org/10.1109/TCOMM.2024.3487799). Full text searched, open copy [arXiv:2401.02218](https://arxiv.org/abs/2401.02218).
21. J. Cho and H. Garcia-Molina, "Estimating Frequency of Change," *ACM Trans. Internet Technol.*, vol. 3, no. 3, pp. 256–290, Aug. 2003. [DOI](https://doi.org/10.1145/857166.857170). Abstract only.
22. Q. Liu, C. Li, Y. T. Hou, W. Lou, J. H. Reed, and S. Kompella, "Aion: A Bandwidth Conserving Scheduler With Data Freshness Guarantee," *IEEE Trans. Mobile Comput.*, vol. 23, no. 1, pp. 102–116, Jan. 2024. [DOI](https://doi.org/10.1109/TMC.2022.3215934). Abstract only.
23. Z. Jiang, "Round-Robin is Provably Near-Optimal for Minimizing Age with HARQ over Heterogeneous Unreliable Multiaccess Channels," in *Proc. 32nd Int. Teletraffic Congr. (ITC 32)*, 2020, pp. 46–54. [DOI](https://doi.org/10.1109/ITC3249928.2020.00014). Abstract only.
24. O. T. Yavascan, M. Ahmetoglu, E. Uysal, U. Gurbuz, O. Gencay, and A. Balci, "DCCTA: Age of Information in Slotted ALOHA Under Duty Cycle Constraints," in *Proc. Int. Conf. Comput., Netw. Commun. (ICNC)*, 2024, pp. 371–375. [DOI](https://doi.org/10.1109/ICNC59896.2024.10556196). Abstract only.
25. M. Metin, S. Özcan, A. B. Yıldırım, S. Baghaee, E. Uysal, and A. H. Erkün Osunluk, "Duty Cycle Compatible Fresh Data Tranmission with LoRa," in *Proc. 33rd Signal Process. Commun. Appl. Conf. (SIU)*, 2025, pp. 1–4. [DOI](https://doi.org/10.1109/SIU66497.2025.11112205). Abstract only. The spelling "Tranmission" is that of the record.
26. D. Zorbas, K. Abdelfadeel, P. Kotzanikolaou, and D. Pesch, "TS-LoRa: Time-slotted LoRaWAN for the Industrial Internet of Things," *Comput. Commun.*, vol. 153, pp. 1–10, Mar. 2020. [DOI](https://doi.org/10.1016/j.comcom.2020.01.056). Abstract only.
27. K. Q. Abdelfadeel, D. Zorbas, V. Cionca, and D. Pesch, "FREE - Fine-Grained Scheduling for Reliable and Energy-Efficient Data Collection in LoRaWAN," *IEEE Internet Things J.*, vol. 7, no. 1, pp. 669–683, Jan. 2020. [DOI](https://doi.org/10.1109/JIOT.2019.2949918). Full text searched, open copy [arXiv:1812.05744](https://arxiv.org/abs/1812.05744).
28. S. Fahmida, A. Jain, V. P. Modekurthy, D. Ismail, and A. Saifullah, "RTPL: A Real-Time Communication Protocol for LoRa Network," *ACM Trans. Embed. Comput. Syst.*, vol. 24, no. 1, pp. 1–31, 2024. [DOI](https://doi.org/10.1145/3702209). Abstract only.
29. A. Triantafyllou, D. Zorbas, and P. Sarigiannidis, "Time-Slotted LoRa MAC with Variable Payload Support," *Comput. Commun.*, vol. 193, pp. 146–154, 2022. [DOI](https://doi.org/10.1016/j.comcom.2022.06.043). Used for the [frame design](../references/README.md#papers-behind-the-frame-design).
30. H. Alahmadi, F. Bouabdallah, A. Al-Dubai, and B. Ghaleb, "A Novel Autonomous Adaptive Frame Size for Time-Slotted LoRa MAC Protocol," *IEEE Trans. Ind. Informat.*, vol. 20, no. 10, pp. 12284–12293, Oct. 2024. [DOI](https://doi.org/10.1109/TII.2024.3417308). Used for the [frame design](../references/README.md#papers-behind-the-frame-design).
31. W. S. Jeon and D. G. Jeong, "Adaptive Uplink Rate Control for Confirmed Class A Transmission in LoRa Networks," *IEEE Internet Things J.*, vol. 7, no. 10, pp. 10361–10374, Oct. 2020. [DOI](https://doi.org/10.1109/JIOT.2020.2986494). Abstract only.
32. A. Farhad, G.-R. Kwon, and J.-Y. Pyun, "Mobility Adaptive Data Rate Based on Kalman Filter for LoRa-Empowered IoT Applications," in *Proc. IEEE CCNC*, 2023, pp. 321–324. [DOI](https://doi.org/10.1109/CCNC51644.2023.10060330). Abstract only.
33. P. Whittle, "Restless Bandits: Activity Allocation in a Changing World," *J. Appl. Probab.*, vol. 25, no. A, pp. 287–298, 1988. [DOI](https://doi.org/10.2307/3214163). Bibliographic record only.
34. C. H. Papadimitriou and J. N. Tsitsiklis, "The Complexity of Optimal Queuing Network Control," *Math. Oper. Res.*, vol. 24, no. 2, pp. 293–305, 1999. [DOI](https://doi.org/10.1287/moor.24.2.293). Bibliographic record only.
