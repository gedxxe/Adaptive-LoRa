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
| Mean age of the oldest Client | Lower in 3 | Lower in 45 |
| Longest gap, 128 Clients at SF7 | 43 sent frames | 86 observed, 213 bound |
| Input | SFs and registry order | SFs and the outcome of past polls |
| Best fit | The gap must be short and predictable, or a baseline is needed | The mean age matters and more Clients exist than fit in one frame |

From the start of a sweep both rules choose the same group as long as all
Clients fit in one frame at their DATA and Request SFs. At the 32 B
ceiling this holds for up to three SF7 Clients. Two SF10 Clients need two
frames, and there the rules can differ. A test with one Client cannot
separate them.

## The two rules

![Figure 1. ROTATION takes the next Clients of the registry. FRESHNESS ranks all Clients by expected age reduction and fills the frame.](figures/scheduler-comparison-rules.png)

**Figure 1.** Both rules use the same frame reservation
$`T_{\mathrm{res}}`$, group limit $`G=8`$, SFs and airtime admission. They
differ only in the order in which Clients enter the group, and in what
happens to a Client that does not fit: ROTATION closes the group and
FRESHNESS tries the next Client. $`W`$ is the ROTATION sweep in sent
frames. The other symbols, the saturation guard of $`\hat{\lambda}_i`$ and
the sort key $`\kappa_i`$ are those of Algorithm 1.
[Full listing and symbols](../../README.md#algorithm-1-gateway-scheduling)

## Age under each rule

The comparison uses the mean normalized age $`J`$, the average of
$`\Delta_i/T_i`$ over time and Clients.
[Definition](FRESHNESS_SCHEDULING.md#problem)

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

**ROTATION.** Every Client is polled once per sweep, so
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

**FRESHNESS.** When samples wait at every poll, $`q_i\approx1`$ and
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

1. **Even spacing.** A lost poll costs ROTATION a full sweep. A rule that
   polls again soon reduces that spread. Averaged over the modeled links,
   the first factor is a gain of 18.9 % at SF7 and 20.4 to 21.2 % with
   mixed SFs. It needs no difference between Clients.
2. **Demand split.** By the Cauchy–Schwarz inequality the second factor
   is at most 1, and it is 1 for equal periods. It is 0.652 when one fifth
   of the Clients reports every 60 s and the rest every 900 s.
3. **Packing.** FRESHNESS can fill a gap that ROTATION leaves open. It made
   1.00 to 1.13 times the polls of ROTATION at SF7 and 1.05 to 1.15 times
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
scenario, no fitted parameter. The poll rate $`b`$ is the one that ROTATION
reached in each run. The median error is 5.3 %. Under the 1 % limit the
form is 0.9 to 21.2 % low. There the sent frames come in clusters and fall
into interference more often than evenly spaced frames, which Equation 2
does not describe. (b) Equation 6 for the SF7 links of the model.

## Results of the model

![Figure 3. Age ratio, part due to the demand weight, and longest gap of both rules.](figures/scheduler-comparison-results.png)

**Figure 3.** Offered samples per poll is the load that ROTATION sees.
Points are means over 20 seeds. The bars are 95 % intervals of the paired
difference, divided by the mean ROTATION age. (b) is the age
of `FR_UNIFORM`, the same rule with weight 1 instead of
$`\hat{\lambda}_i`$, minus the age of FRESHNESS, as a share of the ROTATION
age. (c) is the largest gap of any run.

| Regime | Scenarios | Load | Lower age than ROTATION | Part due to the demand weight |
|---|---:|---:|---:|---:|
| No duty rule, unequal periods | 18 | 0.4–4.3 | −1.9 to 28.4 % | +0.7 to +33.3 points |
| No duty rule, equal periods | 6 | 0.3–3.4 | 7.7 to 16.9 % | −2.4 to −0.6 points |
| 1 % duty, 16 Clients | 8 | 6.6–11.7 | 11.2 to 20.7 % | 0.0 to +4.7 points |
| 1 % duty, 64 and 128 Clients | 16 | 25.3–86.6 | 18.8 to 25.6 % | −2.9 to −0.2 points |

- **Without a duty rule** the weight $`\hat{\lambda}_i`$ decides the result
  when periods differ. `FR_UNIFORM` is older than ROTATION in 11 of these 18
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
  with known periods is 29.8 to 42.8 % below FRESHNESS. Reporting periods
  given to the Gateway may recover part of it. This is not implemented.
  In iteration 059 the normalized-age rule `MAX_NORM_AGE` with known
  periods was better in 9 of 17 scenarios, 1 % duty included.
  [Results](EXPERIMENT_RESULTS.md#scheduling-model)
- **Exceptions.** With 16 Clients and light Poisson load the age is 1.2
  and 1.9 % higher. With adaptive SF in iteration 059 FRESHNESS was
  younger in 16 of 17 scenarios and older under the 10 % model duty
  budget, 1.625 against 1.475. [Results](EXPERIMENT_RESULTS.md)

## Gap and cost

| Quantity | ROTATION | FRESHNESS | Evidence |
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

| | ROTATION | FRESHNESS |
|---|---|---|
| Pros | Predictable gap of one sweep | Lower mean age in 46 of 48 scenarios |
| | Needs no demand estimate | Can poll a Client again soon after a loss |
| | Easy to check by hand from a log | Favors busy Clients while the polls still separate them |
| | Simple baseline for an experiment | More polls per hour with mixed SFs, 5 to 15 % in the model |
| Cons | Polls quiet and busy Clients equally often | Twice the longest gap at SF7 in the model, five times in the bound for 128 Clients |
| | A lost poll costs a full sweep | Needs a history, which a Gateway reset clears |
| | Closes a frame early when the next Client does not fit | Demand weight without benefit at 1 % duty and 64 or 128 Clients |
| | | Older with 16 Clients under light Poisson load, and under a 10 % model duty budget |

## Which rule to use

- Use FRESHNESS when more Clients are registered than fit in one frame
  and the mean age of the data matters.
- Use ROTATION when the longest wait has to be short and easy to state,
  or as the baseline of an experiment.
- Under a 1 % limit with 64 or 128 Clients the average Client is above
  twice its period for at least 87 % of the time with every modeled rule.
  The number of Clients per Gateway and the control airtime set that limit.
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
- The archived model charged all packets of a frame to the duty budget at
  the frame start. The corrected model (ERR-164) uses the slot times. A
  rerun of ROTATION, FRESHNESS and `FR_UNIFORM` over the same 48 scenarios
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
numbers of the tables and figures. Host times and the results of iteration
059 come from their own pages. [Report](../../logs/test/iteration-087-comparison.log) ·
[Figure build](../references/FIGURE_SOURCE_REGISTER.md)
