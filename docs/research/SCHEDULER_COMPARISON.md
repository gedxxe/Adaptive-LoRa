# ROTATION versus FRESHNESS

[Home](../../README.md) · [Freshness scheduling](FRESHNESS_SCHEDULING.md) · [Build options](../en/BUILD_OPTIONS.md) · [Claims](CLAIMS.md) · [Symbols](../en/SCHEDULED_LINK.md#airtime-and-slot-budget)

The Gateway can choose the Clients of a frame by one of two rules.
ROTATION is the default. `ADAPTIVE_LORA_SCHEDULER=1` selects FRESHNESS.
Clients follow the Beacon and need no matching option. This page derives
what separates the two rules and compares them on the 48 scenarios of
iteration 058. Formulas are `ANALYTICAL` and ages are `MODEL` results.
On-air results are NOT MEASURED.

## Result

| Question | ROTATION | FRESHNESS |
|---|---|---|
| Mean normalized age, 48 scenarios | Lower in 2 | Lower in 46, by 4.1 to 28.4 % |
| Oldest Client | Younger in 3 | Younger in 45 |
| Longest gap, 128 Clients at SF7 | 43 sent frames | 86 observed, 213 bound |
| Input | SFs and registry order | SFs and the outcome of past polls |
| Best fit | A short, fixed gap matters more than the mean age, or a baseline is needed | Clients report at different rates, or many polls fail |

If all Clients fit in one frame, both rules choose the same group. At
the 32 B ceiling this holds for up to three SF7 Clients. A test with one
or two Clients cannot separate the rules.

## The two rules

![Figure 1. ROTATION takes the next Clients of the registry. FRESHNESS ranks all Clients by expected age reduction and fills the frame.](figures/scheduler-comparison-rules.png)

**Figure 1.** Both rules use the same frame reservation
$`T_{\mathrm{res}}`$, group limit $`G=8`$, SFs and airtime admission. They
differ only in the order in which Clients enter the group, and in what
happens to a Client that does not fit: ROTATION closes the group and
FRESHNESS tries the next Client. $`W`$ is the ROTATION sweep in sent
frames. [Full listing](../../README.md#algorithm-1-gateway-scheduling)

## Age under each rule

The comparison uses the mean normalized age $`J`$, the average of
$`\Delta_i/T_i`$ over time and Clients.
[Definition](FRESHNESS_SCHEDULING.md#problem)

| Symbol | Meaning |
|---|---|
| $`\tau_i`$ | Mean time between two polls of Client $`i`$ |
| $`\pi_i`$ | Probability that a poll delivers the waiting sample |
| $`Y_i`$ | Time between two deliveries of Client $`i`$ |
| $`\psi`$ | Mean age of the newest sample at the Client, in periods: 1/2 for periodic and 1 for Poisson reports |
| $`T_{\mathrm{D}}`$ | Time from the Beacon to the end of DATA, 8 s here |
| $`b`$ | Polls of all Clients per second |

A Client keeps only its newest sample. After a delivery the age starts at
$`\psi T_i+T_{\mathrm{D}}`$ in the mean and grows until the next delivery.
Renewal theory gives

```math
\frac{\mathrm{E}[\Delta_i]}{T_i}=\psi+\frac{1}{T_i}\left(T_{\mathrm{D}}+\frac{\mathrm{E}[Y_i^2]}{2\,\mathrm{E}[Y_i]}\right).\qquad(1)
```

**ROTATION.** Every Client is polled once per sweep, so
$`\tau_i=\tau=N/b`$. With independent losses $`Y_i/\tau`$ is geometric with
mean $`1/\pi_i`$, and $`\mathrm{E}[Y_i^2]/(2\,\mathrm{E}[Y_i])=\tau(1/\pi_i-1/2)`$:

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

This is a reference, not a lower bound. A rule that follows the phase of
the reports can be younger when polls outnumber samples.

**FRESHNESS.** When samples wait at every poll, $`q_i\approx1`$ and
$`z_i\ll h_i`$. The index becomes $`\hat{\lambda}_i p_i h_i^2`$. Always
serving the largest index drives all Clients to about the same index at
their poll, so

```math
h_i\propto\frac{1}{\sqrt{\hat{\lambda}_i\,p_i}}.\qquad(4)
```

With $`\hat{\lambda}_i=1/T_i`$ this has the square-root form of Equation 3.
The difference is that $`p_i`$ counts only the step from Request to DATA,
while $`\pi_i`$ includes the Beacon and the Request. The rule therefore
approaches the reference as far as $`\hat{\lambda}_i`$ is right.

## Where the gain comes from

For equal $`\pi_i=\pi`$ and a poll interval that dominates the other terms,
Equations 2 and 3 separate into two factors:

```math
\frac{J_{\mathrm{REF}}}{J_{\mathrm{ROT}}}\approx
\underbrace{\frac{1}{2-\pi}}_{\text{even spacing}}\cdot
\underbrace{\frac{\left(\sum_i T_i^{-1/2}\right)^{2}}{N\sum_i T_i^{-1}}}_{\text{demand split}}.\qquad(5)
```

1. **Even spacing.** A lost poll costs ROTATION a full sweep. A rule that
   polls again soon removes that spread. For the modeled links the first
   factor is a gain of 18.9 % at SF7 and 20.4 to 21.2 % with mixed SFs.
   It needs no difference between Clients.
2. **Demand split.** By the Cauchy–Schwarz inequality the second factor
   is at most 1, and it is 1 for equal periods. It is 0.652 when one fifth
   of the Clients reports every 60 s and the rest every 900 s.
3. **Packing.** FRESHNESS fills a gap that ROTATION leaves open. It made
   1.00 to 1.13 times the polls of ROTATION at SF7 and 1.05 to 1.15 times
   with mixed SFs (`MODEL`).

**Limit of the estimator.** The Gateway sees only whether a poll brought
a Request. Let $`p^{\mathrm{R}}`$ be the probability that a Client with a
sample is heard, and $`u=\tau_i/T_i`$ the arrivals per poll interval. The
estimator inverts the share of productive polls and learns, in the mean,

```math
\hat{u}=-\ln\left(1-p^{\mathrm{R}}\left(1-e^{-u}\right)\right)\;\longrightarrow\;-\ln\left(1-p^{\mathrm{R}}\right)\quad(u\to\infty).\qquad(6)
```

The limit is 1.65 at $`p^{\mathrm{R}}=0.808`$. A Client with 5
arrivals per interval looks like one with 50. The
demand split then has nothing to work with, and only even spacing and
packing remain.

![Figure 2. The closed form for ROTATION follows the simulation. The learned arrival value flattens above a few arrivals per poll.](figures/scheduler-comparison-theory.png)

**Figure 2.** (a) Equation 2 against the simulation, one point per
scenario, no fitted parameter. The poll rate $`b`$ is the one that each
run reached. The median error is 5.7 %. Under the 1 % limit the form is
0.9 to 21.1 % low, because the sent frames come in clusters and fall into
interference more often than evenly spaced frames. (b) Equation 6 for the
SF7 links of the model.

## Results of the model

![Figure 3. Age ratio, part due to the demand weight, and longest gap of both rules.](figures/scheduler-comparison-results.png)

**Figure 3.** Offered samples per poll is the load that ROTATION sees.
Points are means over 20 seeds with paired 95 % intervals. (b) is the age
of `FR_UNIFORM`, the same rule with weight 1 instead of
$`\hat{\lambda}_i`$, minus the age of FRESHNESS, as a share of the ROTATION
age. (c) is the largest gap of any run.

| Regime | Scenarios | Load | Lower age than ROTATION | Part due to the demand weight |
|---|---:|---:|---:|---:|
| No duty rule, unequal periods | 18 | 0.4–4.3 | −1.9 to 28.4 % | +0.7 to +33.3 points |
| No duty rule, equal periods | 6 | 0.3–3.4 | 7.7 to 16.9 % | −2.4 to −0.6 points |
| 1 % duty, 16 Clients | 8 | 6.6–11.7 | 11.2 to 20.7 % | 0.0 to +4.7 points |
| 1 % duty, 64 and 128 Clients | 16 | 25.3–86.6 | 18.8 to 25.6 % | −2.9 to −0.2 points |

- **Without a duty rule** the demand weight decides the result when
  periods differ. Without it the rule can be older than ROTATION.
- **Under a 1 % limit with many Clients** the weight adds nothing, as
  Equation 6 predicts. The gain is that of even spacing and packing: with
  equal periods at SF7 it is 19.0 % for 64 and 19.7 % for 128 Clients,
  against 18.9 % for even spacing alone. FRESHNESS does not recognize
  the busy Clients in this regime.
- **Unused part.** In the same regime with unequal periods the reference
  with known periods is 29.7 to 42.8 % below FRESHNESS. Reporting periods
  given to the Gateway could recover part of it. This is not implemented.
  In iteration 066 a normalized-age rule with known periods was better in
  9 of 17 scenarios. [Results](EXPERIMENT_RESULTS.md)
- **Exceptions.** With 16 Clients and light Poisson load the age is 1.2
  and 1.9 % higher, because few polls find a sample and the estimate is
  noisy. With adaptive SF in iteration 066 FRESHNESS was younger in 16 of
  17 scenarios and older under the 10 % model duty budget, 1.625 against
  1.475. [Results](EXPERIMENT_RESULTS.md)

## Gap and cost

| Quantity | ROTATION | FRESHNESS | Evidence |
|---|---|---|---|
| Largest wait for a poll, SFs unchanged | $`W`$ sent frames | $`R+N-1`$, $`R=\max(2,2W)`$ | `ANALYTICAL` |
| Observed at 16, 64, 128 Clients, SF7 | 6, 22, 43 | 12, 44, 86 | `MODEL` |
| The last case at ten frames per hour, 1 % duty | 4.3 h | 8.6 h, bound 21 h | `ANALYTICAL` |
| Work for each frame | $`O(G^2)`$ | $`O(N\log N+NG^2)`$ | `ANALYTICAL` |
| Host time per selection, 128 Clients | About 1 µs | 82.6 µs | `MODEL` |
| ESP32-S3 time per selection | NOT MEASURED | NOT MEASURED | |
| Static RAM | 4,096 B history, not used to select | 4,096 B history | Compile |

The bound counts sent frames. A duty limit stretches the time between
them. A bounded wait is a bounded wait for a poll, not for a delivery.

## Pros and cons

| | ROTATION | FRESHNESS |
|---|---|---|
| Pros | Shortest and predictable gap | Lower mean age in 46 of 48 scenarios |
| | No estimate that can be wrong | Polls a Client again soon after a loss |
| | Easy to check by hand from a log | Serves busy Clients more often while polls still separate them |
| | Reproducible baseline for a paper | Leaves less of the frame empty with mixed SFs |
| Cons | Polls quiet and busy Clients equally often | Twice the longest gap in the model, about five times in the bound |
| | A lost poll costs a full sweep | Needs a history, which a Gateway reset clears |
| | Closes a frame early when the next Client does not fit | Cannot separate busy Clients under a tight duty limit |
| | | Older under light Poisson load and under the 10 % model duty budget |

## Which rule to use

- Use FRESHNESS when more Clients are registered than fit in one frame
  and the mean age of the data matters.
- Use ROTATION when the longest wait has to be short and easy to state,
  or as the baseline of an experiment.
- Under a 1 % limit neither rule keeps 64 or 128 Clients fresh. The number
  of Clients per Gateway and the control airtime set that limit.
  [Capacity options](CAPACITY_OPTIONS.md)
- For a field comparison use the same Clients, places, payload and SF
  options, alternate the rules, and register more Clients than one frame
  holds. [B13](../agents/BACKLOG.md)

## Limits

- The runs are those of iteration 058 with static DATA SFs, a modeled
  channel and ideal software timing.
  [Threats to validity](FRESHNESS_SCHEDULING.md#threats-to-validity)
- Equations 2 to 5 assume independent losses and steady polling.
  Equation 4 is an approximation without a proof of its error.
- The model received a correction of its packet times in this iteration
  (ERR-164). The archived rows were made before the fault and match the
  corrected model.

## Reproduce

```sh
python tools/scheduler_comparison.py
python tools/scheduler_comparison.py --check
```

The first command reads the
[raw rows](../../logs/test/iteration-058-freshness-final-raw.csv), writes
the [plot data](figures/scheduler-comparison-data.tex) and prints every
number of this page. [Report](../../logs/test/iteration-087-comparison.log) ·
[Figure build](../references/FIGURE_SOURCE_REGISTER.md)
