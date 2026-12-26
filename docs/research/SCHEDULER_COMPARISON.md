# Adaptive-LoRa (Freshness Mode) compared with Adaptive-LoRa (Rotation Mode)

[Home](../../README.md) · [Research question](README.md) · [Results](RESULTS.md) · [Build options](../en/CONFIGURATION.md#build-options) · [Claims](CLAIMS.md) · [Symbols](../en/SCHEDULED_LINK.md#airtime-and-slot-budget)

Both modes are the same radio system. They differ in one decision of the
Gateway: which Clients are polled in the next 15 s frame.

- **Rotation Mode** goes through the list of registered Clients in a fixed
  order and starts again at the end, like a roll call.
- **Freshness Mode** remembers what earlier polls returned. It polls first
  the Clients whose data would become younger by the largest expected
  amount.

The firmware prints `scheduler=ROTATION` or `scheduler=FRESHNESS`. Rotation
Mode is the default. `ADAPTIVE_LORA_SCHEDULER=1`, or the build
`heltec_freshness`, selects Freshness Mode on the Gateway. Clients follow
the Beacon in both modes and need no matching option.

Formulas on this page are `ANALYTICAL` and ages are `MODEL` results of the
48 scenarios of iteration 058. On-air results are NOT MEASURED.

## What differs in the technology

| Part | Rotation Mode | Freshness Mode |
|---|---|---|
| Question for each frame | Whose turn is it? | Which poll makes the data youngest? |
| Input | Position in the list and SFs | SFs and the history of each Client: polls, Requests, accepted DATA, time since the last one |
| Order | Registry order | Largest expected age reduction first |
| Learns the reporting rate | No | Yes, from the share of polls that brought a Request |
| Learns the link quality | No | Yes, from the share of Requests that ended in accepted DATA |
| Client does not fit in the frame | The frame closes | The next Client in the order is tried |
| Poll without an answer | The Client waits a full sweep | The Client can be polled again soon |
| Longest wait for a poll | One sweep, $`W`$ sent frames | $`R+N-1`$ sent frames, $`R=\max(2,2W)`$ |
| Memory | One position | 32 B for each Client, 4,096 B in total |
| After a Gateway reset | Starts at the first Client | Starts without history and learns again |

The same in both modes: SX1262 radio, wire v7, 15 s frame, signed control,
encrypted DATA, retries, SF adaptation, airtime accounting and the Client
firmware. The history is kept in both builds, and Rotation Mode does not
use it to select.

## Result

| Question | Rotation Mode | Freshness Mode |
|---|---|---|
| Mean normalized age, 48 scenarios | Lower in 2 | Lower in 46, by 4.1 to 28.4 % |
| Mean age of the oldest Client | Lower in 3 | Lower in 45 |
| Longest gap, 128 Clients at SF7 | 43 sent frames | 86 observed, 213 bound |
| Best fit | The gap must be short and predictable, or a baseline is needed | The mean age matters and more Clients exist than fit in one frame |

From the start of a sweep both rules choose the same group as long as all
Clients fit in one frame at their DATA and Request SFs. At the 32 B
ceiling this holds for up to three SF7 Clients. Two SF10 Clients need two
frames, and there the rules can differ. A test with one Client cannot
separate them.

## Which mode to use

- Use Freshness Mode when more Clients are registered than fit in one frame
  and the mean age of the data matters.
- Use Rotation Mode when the longest wait has to be short and easy to state,
  or as the baseline of an experiment.
- Under a 1 % limit with 64 or 128 Clients the average Client is above
  twice its period for at least 87 % of the time with every modeled rule.
  The number of Clients per Gateway and the control airtime set that limit.
  [Capacity options](RESULTS.md#capacity-options)
- For a field comparison use the same Clients, places, payload and SF
  options, alternate the rules, and register more Clients than one frame
  holds. [B13](../agents/STATE.md#open-work)

## The two rules side by side

![Figure 1. ROTATION takes the next Clients of the registry. FRESHNESS ranks all Clients by expected age reduction and fills the frame.](figures/scheduler-comparison-rules.png)

**Figure 1.** Freshness Mode is Algorithm 1 in short form. Both modes use the same frame reservation
$`T_{\mathrm{res}}`$, group limit $`G=8`$, SFs and airtime admission. They
differ only in the order in which Clients enter the group, and in what
happens to a Client that does not fit: Rotation Mode closes the group and
Freshness Mode tries the next Client. $`W`$ is the Rotation Mode sweep in sent
frames. The other symbols, the saturation guard of $`\hat{\lambda}_i`$ and
the sort key $`\kappa_i`$ are those of Algorithm 1.
[Full listing and symbols](../../README.md#algorithm-1-gateway-scheduling)

## System model

| Symbol | Meaning |
|---|---|
| $`N\le 128`$ | Registered positions; position $`i`$ is Client ID `registeredId(i)` |
| $`k`$ | Lattice frame, period $`T_{\mathrm{frame}}=15`$ s (ADR-069) |
| $`\mathcal{K}`$ | Sent frames (turns); frame $`k`$ is sent only if the accountant admits `gatewayFrameTxUs(n)` for a group of n |
| $`\mathcal{S}_k`$ | Group of sent frame $`k`$, $`1\le\lvert\mathcal{S}_k\rvert\le G=8`$ |
| $`s_i,\;s_i^{\mathrm{R}}`$ | DATA SF (from the SF policy) and Request SF (SF9, or SF10 for SF10 DATA or a boosted silent position, ADR-070) |
| $`\ell_{\max}`$ | Payload ceiling, 32 B by default |
| $`T_i`$ | Mean reporting period of Client $`i`$, unknown to the Gateway |
| $`\Delta_i(t)`$ | Age at the Gateway: $`\Delta_i(t)=t-t_i^{\mathrm{gen}}(t)`$, $`t_i^{\mathrm{gen}}(t)`$ the generation time of the freshest accepted sample |

Each Client keeps its newest sample (`LATEST_VALUE`). In a sent frame the
Gateway signs a Beacon naming $`\mathcal{S}_k`$. A member that decodes the Beacon and
holds a sample sends an authenticated Request at $`s_i^{\mathrm{R}}`$; the Gateway
grants the Requests it verified, receives up to four DATA attempts per
Client with shared retry slots, and signs four feedback bitmaps. All of
this happens on one radio: control and DATA are serialized, and the
calendar holds the signing, verification and launch budgets of the
secure wire. The Gateway observes, per member: a valid Request or none,
and accepted DATA or none.

Constraints shared by every policy:

1. Calendar: `reservationUs(plan, roster) + kAdaptiveTailUs ≤ 15 s` for
   the payload ceiling at each member's DATA SF and Request SF.
2. Group: at most eight members, registered IDs, increasing ID order.
3. Airtime: the Gateway's accountant admits the worst-case transmit time
   of the frame before the Beacon; each Client's accountant admits its
   worst-case Request and four DATA attempts before the Request.
4. Single radio, half duplex: one SF at a time; DATA SF7–SF10.
5. Memory and time: fixed buffers, no allocation, bounded work per frame.
6. Wire: unchanged wire v7 fields; schedule revision 4 only widens which
   groups a Client accepts.

Gateway airtime per frame (`ANALYTICAL`, 32 B ceiling).
[Recomputed airtime](../../logs/test/iteration-062-research-freshness.log)

| Group | Beacon | Grant | One bitmap | Worst-case Gateway TX per frame |
|---:|---:|---:|---:|---:|
| 1 | 0.615 s | 0.595 s | 0.554 s | 3.426 s |
| 2 | 0.636 s | 0.677 s | 0.574 s | 3.611 s |
| 3 | 0.656 s | 0.759 s | 0.574 s | 3.713 s |

Under `ID_920_923` (1 % of 3,600 s for each role) the Gateway admits
about ten frames per hour when every frame carries Requests. At a 32 B
ceiling the calendar holds at most three SF7 Clients. The four signed
bitmaps are 62–65 % of the Gateway transmit time in the table.
Under `US_FCC_15_249` no duty rule applies and the 15 s calendar is the
limit: 240 frames per hour.

## Problem

Decision: the group $`\mathcal{S}_k`$ of each sent frame. Frame admission, SFs,
retries and feedback stay with the existing mechanisms.

Objective: minimize the mean normalized age

```math
J=\lim_{T\to\infty}\frac{1}{N\,T}\int_{0}^{T}\sum_{i=1}^{N}\frac{\Delta_i(t)}{T_i}\,\mathrm{d}t,
```

and report the violation share $`V_i`$, the fraction of time with
$`\Delta_i(t)>2T_i`$, as the deadline proxy, plus the worst Client and the
Jain index of $`\Delta_i/T_i`$.

Constraint: every position is polled again within a bound $`R+N-1`$ of sent
frames.

Complexity. One frame is a cardinality-constrained knapsack with
SF-dependent item sizes; the dynamic problem is a restless multi-armed
bandit with partially observed states, intractable in general ([Whittle, 1988](https://doi.org/10.2307/3214163),
[Papadimitriou and Tsitsiklis, 1999](https://doi.org/10.1287/moor.24.2.293)).
An exhaustive search over $`\binom{128}{8}\approx 1.43\times 10^{12}`$
groups per frame is not possible on the ESP32-S3. Index policies are the
usual tractable answer.
[Closest work](README.md#closest-work)

## Algorithm

Per position $`i`$ the Gateway keeps a `PositionHistory` of 32 bytes:
weighted polls $`n_i`$, productive polls $`m_i`$, poll gaps $`g_i`$, Requests
$`r_i`$, deliveries $`d_i`$, the last turn, poll frame and delivery frame. The
weights of polls and gaps decay by $`1/16`$ per poll of that position, those
of Requests and deliveries by $`1/16`$ per Request, so the estimates follow
a change of reporting rate. At lattice frame $`k`$:

1. Productive share $`\phi_i=(m_i+0.5)/(n_i+1)`$ and mean gap
   $`\bar{g}_i=(g_i+g_0)/(n_i+1)`$ with prior gap $`g_0=1`$ frame.
2. Saturation guard: $`\tilde{g}_i=\min(\bar{g}_i,W)`$, $`W`$ the current
   rotation sweep in frames.
3. Rate $`\hat{\lambda}_i=-\ln(1-\phi_i)/\tilde{g}_i`$, clamped to
   $`[10^{-4},2]`$ per frame: the Poisson inversion of
   $`\Pr(\text{productive}\mid g)=1-e^{-\lambda g}`$.
4. Pending probability $`q_i=1-e^{-\hat{\lambda}_i x_i}`$, $`x_i`$ the frames
   since the last poll; delivery probability
   $`p_i=(d_i+1)/(r_i+2)`$.
5. Age $`h_i`$: frames since the last accepted DATA, or since the session
   start when there is none. Expected age of the
   freshest waiting sample, given one arrived:
   $`z_i=1/\hat{\lambda}_i-x_i e^{-\hat{\lambda}_i x_i}/(1-e^{-\hat{\lambda}_i x_i})`$, at most $`h_i`$.
6. Index $`I_i=\hat{\lambda}_i\,q_i\,p_i\,(h_i^2-z_i^2)`$. A delivery
   resets the age from $`h_i`$ to $`z_i`$, so $`h_i^2-z_i^2`$ is the decrease
   of the quadratic Lyapunov function $`h_i^2`$. The rule of
   [Kadota et al., 2018](https://doi.org/10.1109/TNET.2018.2873606)
   uses that function and gets $`\alpha_i p_i h_i(h_i+2)`$ for a fresh sample. [Kadota and Modiano, 2021](https://doi.org/10.1109/TMC.2019.2959774)
   use a linear one and get $`\beta_i p_i(h_i-z_i)`$, with the weights $`\alpha_i,\beta_i`$ of those papers. Freshness Mode combines
   the quadratic function of the first with the sample age of the second. Neither paper proves a bound
   for this combination. The weight $`\hat{\lambda}_i`$ approximates $`1/T_i`$ of
   the normalized objective.
7. Cost $`C_i`$ (Request slot at $`s_i^{\mathrm{R}}`$, primary DATA slot at $`s_i`$
   and the ceiling, slot guard, in µs) is computed but divides the index
   only in the `FR_COST` ablation (`airtimeNormalized`), which did not help.
8. Forced: positions not polled for $`R=\max(2,2W)`$ sent frames.
9. Order: forced first, most overdue first; then by $`I_i`$; ties by wait,
   then position.
10. `packInOrder`: walk the order and add each position whose Request and
    DATA slots still pass `reservationUs()`; stop at eight; sort by ID.

The rotation takes the next contiguous run of the registry and closes the
group at the first position that does not fit. Both rules see the same
DATA SFs, Request SFs, payload ceiling and frame limit, and both pass the
Gateway's airtime admission unchanged. The Gateway computes the group for
the frame in a copy before the airtime admission, so a deferred frame
changes no state.

**Revisit bound.** A frame counts as sent, and as a turn for its
members, once the Gateway saw its Beacon complete on air; a frame whose
Beacon missed its launch or completion window changes no history. A
single position at the largest payload and SF10 fits a frame alone
(static check in `multiclient_protocol.h`), so every sent frame holds the
first forced position in the order. `packInOrder` accepts only a
permutation of the positions, so no position appears twice. A position $`i`$
becomes forced after $`R`$ sent frames. A position forced after $`i`$ was
polled after $`i`$, so its wait stays below that of $`i`$ and it is ordered
behind $`i`$. Only positions whose last poll is not later than that of $`i`$
can be ahead of it: at most $`N-1`$. Each sent frame serves the first of
them, so $`i`$ is polled within $`R+N-1`$ sent frames. $`R`$ uses the sweep
at the time; when SFs change, the bound holds with the largest sweep of
the interval. The bound counts sent frames: under a duty-cycle profile
the time between them grows with the deferrals.

**Cost and memory.** Per frame: $`N`$ estimates with two exponentials and
one logarithm each, a sort of $`N`$ positions, the rotation sweep
($`W\le N`$ rotation steps of $`O(G^2)`$) and at most $`N`$ packing trials of
$`O(G)`$ each, so $`O(N\log N+NG^2)`$ with $`G\le 8`$. The Gateway
runs it twice per frame (admission probe and frame start). History:
$`128\times 32=4{,}096`$ bytes of static RAM in `MulticlientLink`, kept
for both rules. No allocation. Host time per selection is in the model
output (`select_us`); ESP32-S3 time is NOT MEASURED.

## Implementation

| Part | File |
|---|---|
| Rule enum, build option, history, estimator, index, packing, selector | `src/common/protocol/freshness_scheduler.{h,cpp}` |
| Rule dispatch, history updates, revision 4 roster acceptance | `src/app/multiclient_link.{h,cpp}` |
| `scheduler=` in `SCHEDULE_CONFIG` | `src/app/firmware_runtime.cpp` |
| Freshness-preserving handoff (ERR-109) | `src/app/payload_port.h`, `src/app/payload_queue.cpp` |
| Tests | `test/test_scheduler/`, `test/test_delivery/` |
| Frame-level model and grid driver | `tools/freshness_model.{cpp,py}` |

## Age under each rule

The comparison uses the mean normalized age $`J`$, the average of
$`\Delta_i/T_i`$ over time and Clients.
[Definition](#problem)

| Symbol | Meaning |
|---|---|
| $`\tau_i`$ | Mean time between two polls of Client $`i`$ |
| $`\pi_i`$ | Probability that a poll of a Client with a sample delivers it |
| $`Y_i`$ | Time between two deliveries of Client $`i`$ |
| $`\psi`$ | Mean age of the newest sample at the Client, in periods: 1/2 for periodic and 1 for Poisson reports |
| $`T_{\mathrm{D}}`$ | Time from the start of a frame to the end of DATA, assumed 5 s |
| $`b`$ | Polls of all Clients per second |

A Client keeps only its newest sample. After a delivery the age starts at
$`\psi T_i+T_{\mathrm{D}}`$ in the mean and grows until the next delivery.
If that starting age does not depend on the time to the next delivery,
renewal theory gives

```math
\frac{\mathrm{E}[\Delta_i]}{T_i}=\psi+\frac{1}{T_i}\left(T_{\mathrm{D}}+\frac{\mathrm{E}[Y_i^2]}{2\,\mathrm{E}[Y_i]}\right).\qquad(1)
```

**Rotation Mode.** Every Client is polled once per sweep, so
$`\tau_i=\tau=N/b`$. Assume equal sweeps and independent losses with a
constant $`\pi_i`$. Then $`Y_i/\tau`$ is geometric with mean $`1/\pi_i`$, and $`\mathrm{E}[Y_i^2]/(2\,\mathrm{E}[Y_i])=\tau(1/\pi_i-1/2)`$:

```math
J_{\mathrm{ROT}}=\frac{1}{N}\sum_{i=1}^{N}\left[\psi+\frac{1}{T_i}\left(T_{\mathrm{D}}+\frac{N}{b}\left(\frac{1}{\pi_i}-\frac{1}{2}\right)\right)\right].\qquad(2)
```

**Reference.** Assume that the Gateway knows $`T_i`$ and $`\pi_i`$ and can
space the deliveries of each Client evenly. Then
$`\mathrm{E}[Y_i^2]=\mathrm{E}[Y_i]^2`$. Minimizing the sum of
$`\mathrm{E}[Y_i]/(2T_i)`$ under the poll budget
$`\sum_i 1/(\pi_i\mathrm{E}[Y_i])=b`$ gives

```math
\mathrm{E}[Y_i]\propto\sqrt{\frac{T_i}{\pi_i}},\qquad
J_{\mathrm{REF}}=\psi+\frac{T_{\mathrm{D}}}{N}\sum_{i=1}^{N}\frac{1}{T_i}+\frac{1}{2Nb}\left(\sum_{i=1}^{N}\frac{1}{\sqrt{\pi_i T_i}}\right)^{2}.\qquad(3)
```

This is the optimum of that relaxed problem and not a lower bound for a
real rule. A rule that follows the phase of the reports can be younger
when polls outnumber samples.

**Freshness Mode.** When samples wait at every poll, $`q_i\approx1`$ and
$`z_i\ll h_i`$, so the index becomes $`\hat{\lambda}_i p_i h_i^2`$. If all
unforced Clients are selected near one common index, their age at that
moment is

```math
h_i\propto\frac{1}{\sqrt{\hat{\lambda}_i\,p_i}}.\qquad(4)
```

This is a heuristic with frozen estimates and without forced positions.
It has the square-root form of Equation 3 when $`\hat{\lambda}_i=1/T_i`$.
It does not prove that the deliveries reach that spacing. $`p_i`$ counts
only the step from Request to DATA, while $`\pi_i`$ includes the Beacon and
the Request.

## Where the gain comes from

For equal links $`\pi_i=\pi`$, equal $`b`$ and a poll interval that dominates
the other terms, Equations 2 and 3 separate into two factors:

```math
\frac{J_{\mathrm{REF}}}{J_{\mathrm{ROT}}}\approx
\underbrace{\frac{1}{2-\pi}}_{\text{even spacing}}\cdot
\underbrace{\frac{\left(\sum_i T_i^{-1/2}\right)^{2}}{N\sum_i T_i^{-1}}}_{\text{demand split}}.\qquad(5)
```

1. **Even spacing.** A lost poll costs Rotation Mode a full sweep. A rule that
   polls again soon reduces that spread. Averaged over the modeled links,
   the first factor is a gain of 18.9 % at SF7 and 20.4 to 21.2 % with
   mixed SFs. It needs no difference between Clients.
2. **Demand split.** By the Cauchy–Schwarz inequality the second factor
   is at most 1, and it is 1 for equal periods. It is 0.652 when one fifth
   of the Clients reports every 60 s and the rest every 900 s.
3. **Packing.** Freshness Mode can fill a gap that Rotation Mode leaves open. It made
   1.00 to 1.13 times the polls of Rotation Mode at SF7 and 1.05 to 1.15 times
   with mixed SFs (`MODEL`).

**Limit of the estimator.** The Gateway sees only whether a poll brought
a Request. Let $`p^{\mathrm{R}}`$ be the probability that a Client with a
sample is heard, and $`u=\tau_i/T_i`$ the arrivals per poll interval. The
estimator inverts the share of productive polls and learns, in the mean,

```math
\hat{u}=-\ln\left(1-p^{\mathrm{R}}\left(1-e^{-u}\right)\right)\;\longrightarrow\;-\ln\left(1-p^{\mathrm{R}}\right)\quad(u\to\infty).\qquad(6)
```

The limit is 1.65 at $`p^{\mathrm{R}}=0.808`$. Five arrivals per interval
give 1.62 and fifty give 1.65, so Clients with very different periods get
nearly the same value. The form assumes Poisson arrivals, a fixed poll
interval and independent losses. The firmware then divides by the guarded
gap and limits the rate.

![Figure 2. The closed form for ROTATION follows the simulation. The learned arrival value flattens above a few arrivals per poll.](figures/scheduler-comparison-theory.png)

**Figure 2.** (a) Equation 2 against the simulation, one point per
scenario, no fitted parameter. The poll rate $`b`$ is the one that Rotation Mode
reached in each run. The median error is 5.3 %. Under the 1 % limit the
form is 0.9 to 21.2 % low. There the sent frames come in clusters and fall
into interference more often than evenly spaced frames, which Equation 2
does not describe. (b) Equation 6 for the SF7 links of the model.

## Results of the model

![Figure 3. Age ratio, part due to the demand weight, and longest gap of both rules.](figures/scheduler-comparison-results.png)

**Figure 3.** Offered samples per poll is the load that Rotation Mode sees.
Points are means over 20 seeds. The bars are 95 % intervals of the paired
difference, divided by the mean Rotation Mode age. (b) is the age
of `FR_UNIFORM`, the same rule with weight 1 instead of
$`\hat{\lambda}_i`$, minus the age of Freshness Mode, as a share of the Rotation Mode
age. (c) is the largest gap of any run.

| Regime | Scenarios | Load | Lower age than Rotation Mode | Part due to the demand weight |
|---|---:|---:|---:|---:|
| No duty rule, unequal periods | 18 | 0.4–4.3 | −1.9 to 28.4 % | +0.7 to +33.3 points |
| No duty rule, equal periods | 6 | 0.3–3.4 | 7.7 to 16.9 % | −2.4 to −0.6 points |
| 1 % duty, 16 Clients | 8 | 6.6–11.7 | 11.2 to 20.7 % | 0.0 to +4.7 points |
| 1 % duty, 64 and 128 Clients | 16 | 25.3–86.6 | 18.8 to 25.6 % | −2.9 to −0.2 points |

- **Without a duty rule** the weight $`\hat{\lambda}_i`$ decides the result
  when periods differ. `FR_UNIFORM` is older than Rotation Mode in 11 of these 18
  scenarios.
- **Under a 1 % limit with 64 or 128 Clients** the weight did not help.
  With it the mean age is 0.2 to 2.9 points higher, and the interval
  excludes zero in 11 of 16 scenarios. `FR_UNIFORM` still uses the learned
  demand in $`q_i`$ and $`z_i`$, so this tests the weight and not all
  learning. Equation 6 is a likely cause.
- **What remains in that regime** is consistent with even spacing and
  packing. With equal periods at SF7 the gain is 19.0 % for 64 and 19.7 %
  for 128 Clients, against 18.9 % for even spacing alone. The two parts
  were not separated by an experiment.
- **Open margin.** In the same regime with unequal periods the reference
  with known periods is 29.8 to 42.8 % below Freshness Mode. Reporting periods
  given to the Gateway may recover part of it. This is not implemented.
  With adaptive SF the normalized-age rule `MAX_NORM_AGE` with known
  periods was better in 9 of 17 scenarios, 1 % duty included.
  [Results](RESULTS.md#freshness-mode-against-rotation-mode)
- **Exceptions.** With 16 Clients and light Poisson load the age is 1.2
  and 1.9 % higher. With adaptive SF Freshness Mode was younger in 16 of
  17 scenarios and older under the 10 % model duty budget, 1.602 against
  1.478. [Results](RESULTS.md#freshness-mode-against-rotation-mode)

## Gap and cost

| Quantity | Rotation Mode | Freshness Mode | Evidence |
|---|---|---|---|
| Largest wait for a poll, SFs unchanged | $`W`$ sent frames | $`R+N-1`$, $`R=\max(2,2W)`$ | `ANALYTICAL` |
| Longest observed at 16, 64, 128 Clients, SF7 | 6, 22, 43 | 12, 44, 86 | `MODEL` |
| Longest time, 128 Clients at SF7, 1 % duty | 5.1 h | 10.1 h | `MODEL` |
| Work for each frame | $`O(G^2)`$ | $`O(N\log N+NG^2)`$ | `ANALYTICAL` |
| Mean host time per selection, 128 Clients | About 1 µs | 82.6 µs | Host benchmark |
| ESP32-S3 time per selection | NOT MEASURED | NOT MEASURED | |
| Static RAM | 4,096 B history, not used to select | 4,096 B history | Compile |

The bound counts sent frames. A duty limit stretches the time between
them, so it is not a bound in hours. It limits the wait for a poll and not
the wait for a delivery.

## Pros and cons

| | Rotation Mode | Freshness Mode |
|---|---|---|
| Pros | Predictable gap of one sweep | Lower mean age in 46 of 48 scenarios |
| | Needs no demand estimate | Can poll a Client again soon after a loss |
| | Easy to check by hand from a log | Favors busy Clients while the polls still separate them |
| | Simple baseline for an experiment | More polls per hour with mixed SFs, 5 to 15 % in the model |
| Cons | Polls quiet and busy Clients equally often | Twice the longest gap at SF7 in the model, five times in the bound for 128 Clients |
| | A lost poll costs a full sweep | Needs a history, which a Gateway reset clears |
| | Closes a frame early when the next Client does not fit | Demand weight without benefit at 1 % duty and 64 or 128 Clients |
| | | Older with 16 Clients under light Poisson load, and under a 10 % model duty budget |

## Limits

- The estimator settings (decay 1/16, prior gap 1 frame, revisit
  factor 2) were chosen before any grid and kept. The saturation guard and
  the removal of the cost divisor were decided on seeds 1–10, and seeds
  11–20 confirmed the second one.
- The runs are those of iteration 058 with static DATA SFs, a modeled
  channel and ideal software timing.
  [Threats to validity](RESULTS.md#threats-to-validity)
- Equations 2 to 5 assume independent losses and steady polling.
  Equation 4 is an approximation without a proof of its error.
- The archived model charged all packets of a frame to the duty budget at
  the frame start. The corrected model (ERR-164) uses the slot times. A
  rerun of Rotation Mode, Freshness Mode and `FR_UNIFORM` over the same 48 scenarios
  and 20 seeds keeps the result: lower mean age in 46, 17.7 to 26.1 % at
  1 % duty with 64 and 128 Clients, and −2.7 to +0.1 points for the weight.
  [Rerun](../../logs/test/iteration-087-slot-times.log)
- The model leaves out the transmit headroom that the firmware adds to a
  reservation, so the duty results are not a measure of firmware
  throughput.

## Reproduce

```sh
python tools/scheduler_comparison.py
python tools/scheduler_comparison.py --check
python tools/scheduler_comparison.py --raw logs/test/iteration-087-slot-times-raw.csv.gz
```

The first command reads the
[raw rows](../../logs/test/iteration-058-freshness-final-raw.csv), writes
the [plot data](figures/scheduler-comparison-data.tex) and prints the
numbers of the tables and figures. Host times and the results with
adaptive SF come from the [results page](RESULTS.md). [Report](../../logs/test/iteration-087-comparison.log) ·
[Figure build](../references/README.md#figure-sources)
