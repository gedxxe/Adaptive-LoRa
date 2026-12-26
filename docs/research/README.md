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
current there. The longest wait for a poll about doubled. The learned rate
helped when reporting periods differed and no duty limit applied, and did not
help at 1 % duty with 64 or 128 Clients. All results come from calculation,
models and host tests. Nothing was measured on air.

## 1. Introduction

Meters and sensors in a building or a plant often send a few bytes at fixed
intervals. LoRa fits such traffic because it trades data rate for range. A
common LoRa gateway receives several channels and spreading factors at once.
A small node with one SX1262 transceiver costs less hardware but does one
thing at a time: it sends or receives, on one channel, at one spreading
factor (SF).

With one such radio as the Gateway, random access loses packets whenever two
Clients overlap or the Gateway transmits. Adaptive-LoRa uses scheduled access
instead. The Gateway opens a frame every 15 s, names the Clients that may
speak and reserves a slot for each. Control packets are signed, DATA is
encrypted, and lost DATA is repeated in the same frame. This makes each poll
expensive. One frame with three Clients takes up to 3.713 s of Gateway
airtime (`ANALYTICAL`,
[frame budget](../en/SCHEDULED_LINK.md#airtime-and-slot-budget)), and a 1 %
duty limit allows 36 s in an hour.

Polls are therefore scarce, and the choice of Clients matters. A rotation
through the list is simple and predictable. It also spends as many polls on
a meter that reports every hour as on one that reports every minute, and a
Client whose poll was lost waits for a full round. The Gateway could do
better if it knew the reporting periods and the state of each queue. It knows
neither. It sees only what earlier polls brought back.

The report asks how much age such poll results can save, what the saving
costs, and where it disappears.

## 2. Research questions and contribution

The study builds and evaluates one artefact, the selection rule in the
Gateway, and follows design science research
([Hevner et al., 2004](https://doi.org/10.2307/25148625),
[Peffers et al., 2007](https://doi.org/10.2753/MIS0742-1222240302)). The terms
of the comparison are fixed as population, intervention, comparison, outcome
and context
([Petticrew and Roberts, 2006](https://doi.org/10.1002/9780470754887)).

| Element | In this study |
|---|---|
| Population | 1 to 128 registered Clients on one channel that report periodically or at random |
| Intervention | Freshness Mode: groups chosen from poll results |
| Comparison | Rotation Mode: groups in registry order. Further rules serve as references. |
| Outcome | Mean normalized age. Also the longest wait, time above twice the period, delivery ratio and transmit time. |
| Context | One Gateway, 15 s frame, signed control, a regional airtime rule |

| | Question | Hypothesis | Rejected when | Evidence needed |
|---|---|---|---|---|
| RQ1 | Does selection from poll results keep the data younger under equal frame and airtime limits? | 1: with all Clients reachable and more Clients than fit in one frame, Freshness Mode has the lower mean age. | The 95 % interval of the paired difference includes or exceeds zero | `MODEL` and `HOST_SM` for the rule, `FIELD` for a plant |
| RQ2 | What does it cost? | 2a: no Client waits more than $`R+N-1`$ sent frames for a poll. 2b: absent Clients do not make the data of the others older than in Rotation Mode. | 2a: one violation. 2b: the interval lies above zero | `ANALYTICAL` and `MODEL` for 2a, `MODEL` and `BENCH` for 2b |
| RQ3 | When does the learned demand help? | 3: the learned rate lowers the age when periods differ and polls can still tell the Clients apart. | The interval of the difference to equal weights includes or exceeds zero | `MODEL` |
| RQ4 | Do the results hold on air? | 4a: the board chooses the groups that the host code predicts from the same losses. 4b: hypothesis 1 holds with at least four live SF7 Clients. | 4a: one unexplained different group. 4b: as for hypothesis 1 | `BENCH`, then `FIELD` |

The hypotheses were put into this form after the runs up to iteration 087. For
those runs they order the results and are not a registered test.
[Section 6](#6-experimental-design) lists what was fixed before each run.

Evidence has five classes, which are not mixed. `ANALYTICAL` is a
calculation. `MODEL` is a simulation of frames over a modeled channel.
`HOST_SM` runs the Gateway and Client code of the firmware over a simulated
radio. `BENCH` and `FIELD` are measurements on boards. No result here has the
last two classes.

<!-- GAP w1-related-work: replace the contribution list with the wording of w1. -->

The contribution is the combination of four parts, each of which can be
checked in the repository:

1. The Gateway estimates demand and link of each Client from three poll
   results only: no Request, Request without accepted DATA, and accepted DATA.
   Clients send no empty reply and no packet has a field for it.
2. One decision fills a frame with several Clients of unequal cost. The
   reservation includes signed control, retries, guard times and a
   different SF for each Client, and the frame must fit the duty budget of
   the Gateway.
3. The wait for a poll has a bound, $`R+N-1`$ sent frames, that does not
   depend on the estimates.
4. The rule is evaluated with the selection, reservation and airtime code of
   the firmware. The runs, plans and scripts are published, including the
   cases in which the rule loses.

Index rules based on age, scheduling with arrivals that the receiver cannot
see, polling with unknown queues and time slots over LoRa are not new. We did
not find earlier work with this combination. The search of 26 December 2026
was not a systematic review. The report does not claim an optimal rule.

## 3. Related work

<!-- GAP w1-related-work: section text and table. The facts below are those of the present page. -->

Two lines of work meet here. The first schedules transmissions for a low Age
of Information, the time since the newest received sample was generated
([Kosta et al., 2017](https://doi.org/10.1561/1300000060)). The second
organizes LoRa packets in time slots.

Papers with a star were opened in full text and searched for the points in
the table. The others rest on their bibliographic record.

| Work | What it does | Difference here |
|---|---|---|
| [Kadota et al., 2018](https://doi.org/10.1109/TNET.2018.2873606) | Max-Weight index for age over unreliable links, one transmission in each slot | Source of the squared age. Here one decision fills a frame with several Clients of unequal cost. |
| [Kadota and Modiano, 2021](https://doi.org/10.1109/TMC.2019.2959774) | Age with random arrivals. The index uses the age of the waiting packet. | Here that age is estimated from past polls. |
| [Hsu et al., 2020](https://doi.org/10.1109/TMC.2019.2936199)\* | Whittle index for random arrivals, with an online version that averages observed arrivals | Here the Gateway does not see arrivals. |
| [Gong et al., 2020](https://doi.org/10.1109/GLOBECOM42002.2020.9348022)\* | Uplink with partly observed arrivals, one node in each slot | We found no estimate of the arrival rate there. Simulation without a LoRa frame. |
| [Shao et al., 2022](https://doi.org/10.1109/TCOMM.2021.3123362)\* | Greedy policy when the age at the sensors is hidden. All sensors watch one object. | Here each Client has its own data. |
| [Liu et al., 2024](https://arxiv.org/abs/2401.02218)\* | Several devices in each slot through multi-antenna reception, hidden arrivals | One antenna and serial slots. Airtime limits the group. |
| [Kadota et al., 2020, WiFresh](https://arxiv.org/abs/2012.14337)\* | Polling with a Max-Weight rule on Wi-Fi hardware. An empty source answers with an empty packet. | Closest system. There silence means a loss. Here silence can also mean that no reading waits, because an empty reply costs LoRa airtime. |
| [LoRaHART, 2025](https://doi.org/10.4230/LIPIcs.ECRTS.2025.10) | Real-time TDMA for LoRa that respects radio hardware limits | It uses a concentrator that receives in parallel. |
| [TS-LoRa, 2020](https://doi.org/10.1016/j.comcom.2020.01.056), [RTPL, 2024](https://doi.org/10.1145/3702209), [FREE, 2020](https://doi.org/10.1109/JIOT.2019.2949918) | Time slots, deadlines or bulk collection over LoRa | The set of nodes, the traffic or the deadlines are inputs. The network does not learn whom to poll. |
| [TS-VP-LoRa, 2022](https://doi.org/10.1016/j.comcom.2022.06.043), [ATS-LoRa, 2024](https://doi.org/10.1109/TII.2024.3417308), [Soy, 2023](https://doi.org/10.1016/j.simpat.2023.102755) | Slot size, frame size or SF choice | They answer a different question and informed the frame design. |
| [Jiang, 2020](https://doi.org/10.1109/ITC3249928.2020.00014) | Round robin is close to optimal for age with HARQ over unequal channels | A reason to keep a rotation as the baseline |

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
SF9, and one at SF10. The exact problem is a restless bandit with partly
observed states, a class that is intractable in general
([Whittle, 1988](https://doi.org/10.2307/3214163),
[Papadimitriou and Tsitsiklis, 1999](https://doi.org/10.1287/moor.24.2.293)).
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

limited to $`[10^{-4},2]`$ per frame. With $`x_i`$ frames since the last poll,
$`q_i=1-e^{-\hat{\lambda}_i x_i}`$ estimates the probability that a poll now
brings a Request. $`p_i=(d_i+1)/(r_i+2)`$ estimates the probability that a
Request ends in accepted DATA.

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
the true age. The expected age of the newest waiting sample, given at least
one arrival, is
$`z_i=1/\hat{\lambda}_i-x_i e^{-\hat{\lambda}_i x_i}/(1-e^{-\hat{\lambda}_i x_i})`$,
at most $`h_i`$. Before the first poll of a session $`x_i=k`$, and before the
first accepted DATA $`h_i=k+1`$. The index is
$`I_i=\hat{\lambda}_i\,q_i\,p_i\,(h_i^2-z_i^2)`$.

A delivery changes the age from $`h_i`$ to $`z_i`$. The index is the estimated
decrease of the squared age, times its probability $`q_ip_i`$, times
$`\hat{\lambda}_i`$ in place of the unknown $`1/T_i`$. The squared age follows
[Kadota et al., 2018](https://doi.org/10.1109/TNET.2018.2873606) and the
sample age follows
[Kadota and Modiano, 2021](https://doi.org/10.1109/TMC.2019.2959774). Neither
paper proves a bound for this combination.

$`w_i`$ is the number of sent frames since the last poll, counting the frame
under decision. A Client is overdue when $`f_i=\mathbf{1}[w_i\ge R]`$ is 1. The
Gateway sorts by $`\kappa_i=(f_i,\,(1-f_i)I_i,\,w_i,\,-i)`$, compared from left
to right, larger first. Overdue Clients go first, the longest wait before the
others. The settings are decay 1/16, prior gap 1 frame, revisit factor 2.

The Gateway walks through this order and adds a Client if the group stays
within $`G`$ and $`T_{\mathrm{res}}(\mathcal{S}_k\cup\{i\})\le T_{\mathrm{frame}}`$.
Otherwise it tries the next one. This is a greedy fill and not the best
possible group.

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

The Gateway computes the group once for each frame, before it signs the
Beacon. The estimates take one logarithm and at most two exponentials for
each Client, the sort $`O(N\log N)`$, and the sweep length and packing
$`O(NG)`$. The history takes 32 B for each position, 4,096 B in total. It is
allocated in both modes. One selection with 128 Clients took 82.6 µs in the
mean on a host computer ([log](../../logs/test/iteration-058-selection-bench.log)).
The time on the ESP32-S3 is NOT MEASURED.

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

![The closed form for Rotation Mode follows the simulation. The learned rate flattens above a few samples per poll.](figures/scheduler-comparison-theory.png)

**Figure 4.** (a) Equation 5 against the simulation, one point for each
scenario. (b) Equation 4 for the SF7 links of the model. Source: iteration 087
and `tools/scheduler_comparison.py`.

## 6. Experimental design

Within a seed both modes get the same reporting times, links and channel
draws. The seed is the unit of analysis, and every comparison is paired. The
packets, reservation, retries, group limit and airtime budget are equal.

| | Fixed-SF grid (`MODEL`) | Evaluation plans (`MODEL`) | State machines (`HOST_SM`) |
|---|---|---|---|
| Iteration | 087 | 066, with 073 and 076 for 1 % duty | 066, repeated in 067 |
| Clients | 16, 64, 128 | 8 to 128, base 16 | 10 |
| Reporting | Equal periods of 300 s; 60 s for one fifth and 900 s for the others; log-uniform from 60 to 3,600 s, periodic or Poisson | 60 s for 20 % and 900 s for 80 % as base. Variants: equal, log-uniform, Poisson, bursty, one quarter and one tenth of the periods | 30 s for 2 and 300 s for 8 Clients |
| SF | All SF7, or 40, 30, 20 and 10 % at SF7 to SF10 | Firmware SF rule `LEGACY`. Others as repeats | `LEGACY`, 5 dB SNR |
| Duty limit | None, or 1 % | None, 1 %, 10 % | None |
| Scenarios | 48, all combinations | 18 scheduling, 11 SF, 12 robustness, 6 validation | 12 |
| Length | 24 h without a duty limit, 168 h with it | 24 h | 160 frames |
| Warm-up, not counted | First fifth | First fifth, or 3 h | First quarter |
| Seeds | 20 | 10 to 60 | 10 |

The model decides each packet by a logistic curve of the SNR and by bursts of
interference that last several frames. A Client keeps only its newest sample.
Packets start exactly at their slots unless a scenario adds an error. The
channel is not fitted to measured links. [Engine reference](../../tools/experiments/engine/README.md)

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
brackets. An interval that includes zero is called inconclusive. Wilcoxon
signed-rank tests with the Holm adjustment accompany the intervals. In the
fixed-SF grid the adjustment covers the 48 scenarios, in the evaluation plans
all metrics, scenarios and contrasts of one group. A scenario of the
evaluation plans stops when every interval half-width is at most 5 % of the
reference mean, or at 60 seeds. In iteration 066, 19 of 47 scenarios met that
target. The intervals are not corrected for this rule.

| Runs | Fixed in Git before the run | Note |
|---|---|---|
| Fixed-SF grid | No | Seeds 1 to 10 also set the limit on $`\bar{g}_i`$ and rejected the cost divisor. Seeds 11 to 20 set nothing. |
| Evaluation and validation plans | Yes, before iteration 059 | Iteration 066 repeats them with the same seeds after firmware changes. |
| Iteration 073 | Yes | Joint test of age and service, ten seeds |
| Iteration 076 | Yes | The planned interval was the bootstrap interval, ten seeds |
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
and all 48 adjusted tests have p < 0.05. Seeds 11 to 20 alone give the same 46
and 2 by their intervals.
[Log](../../logs/test/iteration-087-slot-times.log),
[rows](../../logs/test/iteration-087-slot-times-raw.csv.gz)

| Regime | Scenarios | Lower, higher | Age, Rotation Mode | Age, Freshness Mode | Reduction | Median |
|---|---:|---:|---:|---:|---:|---:|
| No duty limit, unequal periods | 18 | 16, 2 | 0.818 to 4.436 | 0.702 to 3.556 | −1.9 to 28.4 % | 17.6 % |
| No duty limit, equal periods | 6 | 6, 0 | 0.760 to 3.322 | 0.667 to 2.762 | 7.7 to 16.9 % | 12.9 % |
| 1 % duty, 16 Clients | 8 | 8, 0 | 7.238 to 11.680 | 6.417 to 9.462 | 11.3 to 21.0 % | 16.4 % |
| 1 % duty, 64 and 128 Clients | 16 | 16, 0 | 22.906 to 82.616 | 18.654 to 62.976 | 17.7 to 26.1 % | 21.9 % |

| Clients, reporting, SF, duty limit | Rotation Mode | Freshness Mode | Difference [95 % interval] |
|---|---:|---:|---:|
| 16, Poisson, SF7, none | 1.329 | 1.345 | +0.016 [0.008, 0.024] |
| 16, Poisson, mixed, none | 1.505 | 1.534 | +0.029 [0.003, 0.054] |
| 64, two periods, mixed, none | 2.212 | 1.584 | −0.627 [−0.667, −0.588] |
| 128, two periods, SF7, none | 2.536 | 2.035 | −0.501 [−0.531, −0.471] |
| 128, two periods, SF7, 1 % | 54.889 | 44.676 | −10.213 [−11.906, −8.520] |
| 128, two periods, mixed, 1 % | 82.616 | 62.976 | −19.639 [−22.836, −16.443] |

The first two rows are the two losses. The third has the largest relative
gain. In the last two rows the data are 45 to 83 periods old, so neither mode
follows the reports. At 1 % duty with 64 or 128 Clients the average Client was
above twice its period for at least 87 % of the time in every run group.

Time above twice the period was lower in 40 scenarios, higher in 2 and
inconclusive in 6. The age of the oldest Client was lower in 44, higher in 1
and inconclusive in 3.

![Age relative to Rotation Mode, change caused by the demand weight, and longest gap between two polls](figures/scheduler-comparison-results.png)

**Figure 5.** (a) Age relative to Rotation Mode against the number of samples
that arrive for each poll. (b) Age of `FR_UNIFORM` minus age of Freshness Mode,
in percent of the Rotation Mode age. (c) Longest gap of any run. Points are
means over 20 seeds with 95 % intervals. Source: iteration 087.

**Adaptive SFs (`MODEL`).** Two deadline variants do not change the age, and the
1 % budget of the model equals the 1 % profile. The 17 scheduling scenarios
that the firmware accepts therefore hold 14 distinct ones. Freshness Mode was
lower in 13 of these 14 and higher in 1.
[Runs of iteration 066](../../logs/test/iteration-066-experiments/)

| Plan | Scenarios, distinct | Lower, higher, inconclusive | Change of the age | Adjusted p < 0.05, lower, higher |
|---|---:|---:|---:|---:|
| Scheduling | 17, 14 | 16, 1, 0 | −35.5 to +8.4 % | 16, 0 |
| SF rules | 11, 11 | 10, 0, 1 | −31.0 to −0.2 % | 9, 0 |
| Robustness | 12, 9 | 12, 0, 0 | −53.2 to −7.9 % | 6, 0 |
| Validation, other seeds | 6, 6 | 6, 0, 0 | −32.0 to −5.4 % | 3, 0 |

| Scheduling scenario | Rotation Mode | Freshness Mode | Difference [95 % interval] | Seeds |
|---|---:|---:|---:|---:|
| Base, 16 Clients, no duty limit | 0.933 | 0.741 | −0.191 [−0.211, −0.172] | 60 |
| 128 Clients, no duty limit | 3.205 | 2.283 | −0.922 [−0.989, −0.855] | 40 |
| 128 Clients, 1 % duty | 59.14 | 55.51 | −3.63 [−4.93, −2.34] | 50 |
| 16 Clients, 10 % duty | 1.478 | 1.602 | +0.124 [0.067, 0.182] | 60 |

The loss at 10 % duty is not significant after the adjustment. There
Freshness Mode sent 143.7 frames in an hour against 168.4, because more of its
frames carry Requests and then cost a Grant and four bitmaps.

**Firmware state machines (`HOST_SM`).** The intervals favor Freshness Mode in
all 12 scenarios for the age and for the delivery ratio, without adjustment
for multiple comparisons. Launch delays of 8, 24 and 40 ms give the result of
the first row, so nine scenarios are distinct.
[Intervals](../../logs/test/iteration-066-host-summary.csv)

| Scenario | Age, Rotation Mode | Age, Freshness Mode | Difference [95 % interval] | Delivery ratio, Rotation, Freshness |
|---|---:|---:|---:|---:|
| No added loss | 0.783 | 0.645 | −0.137 [−0.166, −0.108] | 0.634, 0.990 |
| 10 % control loss | 0.934 | 0.740 | −0.194 [−0.239, −0.149] | 0.563, 0.845 |
| 30 % control loss | 1.669 | 1.177 | −0.492 [−0.678, −0.306] | 0.380, 0.464 |
| 10 % DATA loss | 0.781 | 0.646 | −0.135 [−0.164, −0.105] | 0.634, 0.990 |
| 30 % DATA loss | 0.840 | 0.760 | −0.080 [−0.103, −0.057] | 0.592, 0.809 |
| Gateway restart | 0.783 | 0.675 | −0.108 [−0.142, −0.074] | 0.634, 0.982 |
| Client restarts | 0.788 | 0.647 | −0.140 [−0.166, −0.115] | 0.630, 0.984 |
| Launch 120 ms late | 0.939 | 0.762 | −0.177 [−0.191, −0.163] | 0.545, 0.813 |
| Two Clients blocked for 10 frames | 0.828 | 0.691 | −0.137 [−0.165, −0.109] | 0.616, 0.937 |

**Other rules (`MODEL`, iteration 066).** The counts are distinct scenarios.

| Freshness Mode against | Lower | Higher | Inconclusive |
|---|---:|---:|---:|
| `MAX_AGE` | 12 | 0 | 2 |
| `EDF_DEADLINE`, known deadlines | 12 | 3 | 1 |
| `MAX_NORM_AGE`, known periods | 7 | 6 | 1 |
| `ALOHA`, fixed SF for each link | 10 | 3 | 1 |

Freshness Mode is not the best rule in every case. `MAX_NORM_AGE` had the lower
age at 1 % duty with 128 Clients, 50.73 against 55.51, and at one tenth of the
periods, 3.410 against 4.174. `ALOHA` had the lower age in all three scenarios
with a duty limit. With 128 Clients at 1 % the ages were 2.34 and 53.07.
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

**Answer.** Hypothesis 1 holds against Rotation Mode in 46 of 48 fixed-SF
scenarios, in 13 of 14 adaptive-SF scenarios and in the host tests. It fails
with 16 Clients under light Poisson load and at 10 % duty.

### RQ2. Cost

**Wait for a poll (`MODEL`, fixed SFs).** No run exceeded the bound. The longest
gap was about twice as long in sent frames as in Rotation Mode, and it was
longer in seconds in all 48 scenarios.

| Clients, SF | Rotation Mode, sent frames | Freshness Mode, sent frames | Bound | Rotation Mode, 1 % duty | Freshness Mode, 1 % duty |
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

**Service at 1 % duty with 128 Clients.** Iteration 073 registered a joint test:
a lower age, no Client with a gap of ten of its
periods or more, and no pair of runs with an older oldest
Client, a longer delivery gap or a longer recovery. The age part passed and
the test failed, because all 128 Clients had a gap of at least ten of their periods in both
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

**Answer.** Hypothesis 2a holds: the bound has a proof and no run violated it.
The price is a longest wait of about twice the sweep and more transmit time of
the Clients. Hypothesis 2b is open.

### RQ3. Value of the learned demand

`FR_UNIFORM` replaces only the weight $`\hat{\lambda}_i`$ by 1, so this tests the
weight and not all learning. The table counts fixed-SF scenarios (`MODEL`,
iteration 087) by the 95 % interval.

| Regime | Weight lowers the age | Weight raises the age | Inconclusive | Effect in points of the Rotation Mode age |
|---|---:|---:|---:|---:|
| No duty limit, unequal periods | 17 | 0 | 1 | +0.7 to +33.3 |
| No duty limit, equal periods | 0 | 6 | 0 | −2.5 to −0.6 |
| 1 % duty, 16 Clients | 6 | 0 | 2 | +0.1 to +4.0 |
| 1 % duty, 64 and 128 Clients | 0 | 10 | 6 | −2.7 to +0.1 |

A positive effect means that the weight lowered the age. Without a duty limit
and with unequal periods the weight decides the result: `FR_UNIFORM` was
older than Rotation Mode in 11 of the 18 scenarios. At 1 % duty with 64 or 128
Clients it was younger than Rotation Mode in all 16, without the weight.
Equation 4 is a likely cause. At 25 to 86 samples for each poll the estimate
is nearly the same for every Client.

With adaptive SFs the weight lowered the age in 9 of 14 distinct scenarios, by
5.5 to 28.3 points, was inconclusive in 3 and raised it in 2: at 10 % duty by
23.1 points [17.9, 28.3] and at one tenth of the periods by 4.5 [1.1, 7.9].
The weight thus causes the loss at 10 % duty.

**Rejected variant.** Dividing the index by the slot time (`FR_COST`) raised the
age in 12 of 17 scenarios and lowered it in none. After the adjustment two
were higher. The firmware does not use it.

**Answer.** Hypothesis 3 holds without a duty limit when periods differ and
the load is not far above the capacity. It fails at 1 % duty with 64 or 128
Clients.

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
| 1 % duty with 64 or more Clients and periods of minutes | Neither | Data are tens of periods old. Use fewer Clients or longer periods. |

Rotation Mode stays the default of the firmware.

### Results against the method

- The gain is relative. In the regime with the steadiest gain, 1 % duty with
  64 or 128 Clients, the data are of little use in either mode.
- In that regime the learned demand, the idea behind the rule, adds nothing.
  Even spacing and packing explain the gain, and a simpler rule may reach it.
- Rotation Mode closes a frame at the first Client that does not fit. Part of
  the gain comes from skipping that Client and not from ranking.
- A rule that knows the reporting periods was better in 6 of 14 scenarios. A
  plant often knows them. Learning is of use when the periods are not
  configured, change, or follow events. Known periods are not implemented
  in the firmware.
- `ALOHA` kept much younger data under every duty limit. Each Client spends its
  own budget there, while every scheduled frame spends that of the one
  Gateway. The model gives `ALOHA` no acknowledgment, no authenticated schedule
  and no bound on the wait. The comparison shows the price of central
  control under a duty limit and does not compare equal services.

### Cost of signed control

The six Gateway packets of a frame with three Clients take 3.713 s. Without
their 64 B signatures they would take 1.993 s (`ANALYTICAL`, same airtime
formula, no replacement tag). Signatures are thus 46 % of the airtime that
limits the network under a duty rule. The four bitmaps are 62 %. A shorter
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
| External | Links, interference and up to 128 Clients are modeled. Clients report independently and no other LoRa network is present. | The numbers do not transfer to a site. |
| External | Three of the four reporting patterns of the grid are periodic, while the estimator assumes Poisson arrivals. | Both losses without a duty limit occur with Poisson reports. |
| Conclusion | Scenarios share seeds, and some are identical. | "46 of 48" describes the grid. It is not a test over independent cases. |
| Conclusion | Validation changes the seeds and not the generator. After the adjustment three of its six differences are significant. | It confirms the sign in the model only. |
| Conclusion | At 1 % duty the plans with adaptive SFs simulate 24 h, and one sweep of 128 Clients with mixed SFs takes 23,432 s. | Few sweeps are averaged. The fixed-SF grid uses 168 h. |

The robustness plan adds a random launch error to every packet. With a standard
deviation of 5 ms the age rose from 0.911 to 11.260 in Rotation Mode and from
0.729 to 5.611 in Freshness Mode. With 100 ms it reached 74.959 and 53.901
(`MODEL`). The engine treats a packet that starts before its nominal time as
lost, so about half of all packets fail for any random error around zero. In
the host tests a constant delay of 8 to 40 ms changed nothing. The model case
is harsh, but it shows that the results depend on a launch that is never
early. The boards have not been measured in this respect.

## 10. Feasibility for an industrial installation

The functions work in host tests of the firmware code. This corresponds to
technology readiness level 3. Level 4 needs laboratory captures with several
live Clients.

| Limit | Value | Class |
|---|---|---|
| Radio | One half-duplex Gateway, one SF at a time. Its failure stops the network. | Design |
| Clients in one frame at 32 B | 3 at SF7, 2 at SF8 or SF9, 1 at SF10 | `ANALYTICAL` |
| Shortest sweep, 8 Clients at SF7 | 45 s without a duty limit, 1,104 s at 1 % duty | `ANALYTICAL` |
| Shortest sweep, 128 Clients at SF7 | 645 s without a duty limit, 15,956 s at 1 % duty | `ANALYTICAL` |
| 128 Clients at SF10 for Request and DATA, full exchanges, 1 % duty, 8 h | 438.6 s of Gateway airtime needed, 288 s allowed, enough for 84 Clients | `ANALYTICAL` |
| Transmit power of the profile without a duty limit | −1.3 dBm EIRP | Rule, computed |
| Range, energy, launch timing | NOT MEASURED | none |

[Service intervals](../en/RF_PROFILES.md),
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

Two boards can test hypothesis 4a. The registry holds eight Clients of which one
exists. A frame holds at most three, so the two modes must choose different
groups, and the Gateway prints every polled Client.

| Item | Design |
|---|---|
| Factor | Selection mode. Only the Gateway image changes. |
| Placement | Near: at least 3 m with line of sight. Far: median Request SNR at least 10 dB lower, with at least 60 % of the polls answered |
| Control | One registered Client, 120 sent frames in each mode. Both modes must poll it in every frame. |
| Repeats | Four pairs of runs, two in each placement. A run has 600 sent frames, 150 min without a duty limit. |
| Order | Rotation Mode first in pairs 1 and 4, Freshness Mode first in pairs 2 and 3 |
| Fixed | Commit, frequency, power, 32 B payload, DATA at SF7, antenna height and direction, supply |
| Prediction | A replay of the selection code gives the share of frames that poll the live Client, early and late in the run. It is committed with its log before the first run. |
| Primary result | That share in both windows, as four paired differences |
| Check of hypothesis 4a | The logged poll results are fed to the selection code on a host, and every group is compared. |
| Stop | After four valid pairs. An invalid run is repeated once, and both are reported. |

The prediction and the replay script do not exist yet. At 1 % duty about nine
such frames fit in an hour, so 600 frames take about 67 h and need their own
prediction.

This study cannot show an age gain between live Clients, capacity, fairness,
range in a plant, power or slot timing. Hypothesis 4b needs at least four live Clients
at SF7 and the generation time of each sample.
[Bench procedures](../en/EXPERIMENT_PROCEDURES.md#p1-compare-the-group-selection-rules)

## 11. Conclusion

A Gateway with one radio can lower the mean age of its data by choosing the
Clients of each frame from earlier poll results. In the model this held in 46
of 48 scenarios, at the price of a longest wait of about twice the rotation.
The learned demand helps only while polls are frequent compared with the
reports. At 1 % duty with 64 or 128 Clients the airtime of signed control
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

<!-- GAP w1-related-work: full bibliographic entries. -->

The links in the text lead to the DOI or arXiv record of each work. The papers
behind the frame design are listed with the
[figure sources](../references/README.md).
