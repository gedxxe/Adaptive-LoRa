# Experiment results, iterations 059, 064 and 066

[Experiments guide](EXPERIMENTS.md) · [Contract](experiments/CONTRACT.md) · [Claims](CLAIMS.md) · [Freshness scheduling](FRESHNESS_SCHEDULING.md) · [Bench procedures](../en/EXPERIMENT_PROCEDURES.md)

Evidence classes on this page: `MODEL` (the frame-level engine, with a
modeled channel) and `HOST_SM` (the production Gateway and Client state
machines over the fake radio). There is no `HIL`, `BENCH` or `FIELD`
result; every physical quantity is NOT MEASURED. Nothing here is RF
evidence.

**Engine provenance.** The iteration 059 tables describe the policy
before the SF10 trial in ADR-078. The [iteration 064 rerun](#iteration-064-rerun)
includes that change. The [iteration 066 rerun](#iteration-066-rerun-adr-081)
includes the SNR gate in ADR-081. The engines emit the label `059.1`.
The source hashes in the manifests distinguish the revisions.

## What ran

| Plan | Purpose | Seeds | Scenarios | Policy pairs | Runs | Stopping |
|---|---|---|---|---:|---:|---|
| `calibration_smoke` | calibration | 1–10 | 1 | 2 | 20 | fixed |
| `eval_scheduling` | evaluation | from 1000 | 18 | 31 | 30,690 | 4 at the 5 % target, 14 at 60 seeds |
| `eval_sf_policy` | evaluation | from 1000 | 11 | 16 | 10,560 | 2 at the target, 9 at 60 seeds |
| `eval_robustness` | evaluation | from 1000 | 12 | 4 | 1,400 | 9 at the target, 3 at 60 seeds |
| `validation` | validation | from 2000 | 6 | 6 | 960 | 5 at the target, 1 at 60 seeds |

Each plan fixed its reference policy (`LEGACY`/`ROTATION`), primary
metric (`aoi_norm_mean`, normalized age of information), metric families
and stopping rule before it ran; the configs are in
`tools/experiments/configs/`. The engine and framework are described in
the [guide](EXPERIMENTS.md). Manifests, statistics, aggregates and every
run row are in `logs/test/iteration-059-experiments/` (compressed CSV);
[every number quoted here](../../logs/test/iteration-059-results-summary.txt)
comes from `python -m tools.experiments.summarize` over those outputs.

`profile=model_1000`, a 0.1 % duty budget, is a network the firmware
refuses at start: one worst-case frame of eight Clients needs 4.59 s of
Gateway transmit time and the budget holds 3.6 s per hour
(`scheduleFeasibility`). Its scheduled runs are flagged `feasible=0` and
excluded from every comparison; the first sweep had simulated it as a
working network, which this iteration fixed (see below).

## Scheduling (MODEL)

Freshness rule against the rotation, same SF policy, paired by seed,
mean normalized age, 95 % t intervals, 17 feasible scenarios:

| SF policy | Freshness lower | Freshness higher |
|---|---:|---:|
| `LEGACY` (factory) | 16 | 1 |
| `FIXED_LINK` | 16 | 1 |
| `MARGIN_KALMAN` | 16 | 1 |

The higher one is the 10 % model duty budget: 1.625 against 1.475
(+0.150, [0.095, 0.204], 60 seeds). Investigation: under that budget a
frame with Requests costs a Grant and four signed bitmaps (about 3.4 s),
a frame without Requests only its Beacon (about 0.6 s). The freshness
rule polls Clients that have samples, so more of its frames are
productive and expensive: 143.6 frames per hour against 167.6, with the
same Gateway airtime (350.6 and 349.4 s per hour). It delivers more
samples (0.532 against 0.457) and misses fewer deadlines (0.468 against
0.543), but the mean normalized age is worse. The index does not price
the duty-cycle cost of a productive frame. This is a design limitation,
not a code defect; it is open (backlog H21).

Freshness rule against the other baselines (`LEGACY`, 17 feasible
scenarios, mean normalized age):

| Baseline | Freshness lower | Freshness higher | Where the baseline wins |
|---|---:|---:|---|
| `MAX_AGE` (age only) | 15 | 0 | — |
| `EDF_DEADLINE` (provisioned deadlines) | 12 | 4 | 1 % duty with 16 Clients (the `ID_920_923` profile and the 1 % model budget), tenth periods, 128 Clients without a duty rule |
| `MAX_NORM_AGE` (provisioned periods) | 6 | 9 | periodic two-class and log-uniform traffic, payload and deadline variants, tenth periods, 1 % duty |
| `ALOHA` with `FIXED_LINK` (contention) | 12 | 4 | the four duty-limited scenarios: `ID_920_923` with 16 and 128 Clients, the 1 % and the 10 % model budgets |

Two findings follow. First, when the Gateway knows each Client's
reporting period, a simple normalized-age rule (`MAX_NORM_AGE`) matches
or beats the learned freshness rule for periodic traffic (for example
0.710 against 0.730 in the base scenario); the freshness rule wins with
Poisson and bursty traffic (1.337 against 1.752; 1.018 against 1.267)
and with 64 and 128 Clients, where its learned demand differs from the
nominal period. The contribution of learning is therefore conditional:
it matters when periods are unknown or traffic is not periodic.

Second, under a duty cycle the contention baseline gives a much lower
age than any scheduled rule (1 % with 128 Clients: 2.34 against 53.07),
because each Client spends its own duty budget while every scheduled
frame spends the Gateway's. ALOHA also delivers a larger share of the
samples (app delivery ratio higher than the freshness rule's in 14 of 17
scenarios), because it sends every sample once instead of only the
newest; without a duty rule its age is higher, because each sample waits
a random delay inside its period. It offers no acknowledgment, schedule
authentication or delivery bound. The signed control plane, not the
group selection rule, limits the scheduled design under a duty cycle
(backlog H19).

Other metrics, freshness rule against the rotation (`LEGACY`, 17
scenarios): app delivery ratio higher in 16; deadline miss ratio lower
in 16; Jain fairness of normalized age higher in 15; starved Clients
lower in 14 and higher in 1; frames per hour lower in 3 and higher in
1; the busiest Client's transmit time per hour higher in 17: the rule
polls fast Clients more often, so they transmit more. Energy is NOT
MEASURED; the airtime increase is the measured model quantity.

Figures (MODEL):
[population](figures/experiments/scheduling-sweep-clients.svg) ·
[profile](figures/experiments/scheduling-sweep-profile.svg) ·
[population by profile](figures/experiments/scheduling-sweep-population_by_profile.svg) ·
[period mix](figures/experiments/scheduling-sweep-period_mix.svg) ·
[overload](figures/experiments/scheduling-sweep-overload.svg) ·
[regret](figures/experiments/scheduling-regret.svg)

## SF policies (MODEL)

The freshness rule against the rotation within each SF policy, 11
scenarios of RF condition, link dynamics, loss, blockage and control
loss: lower in 11 (`FIXED_SF7`, `FIXED_SF8`, `FIXED_LINK`), 10
(`FIXED_SF9`, `FIXED_SF10`, `MARGIN_EWMA`, `MARGIN_KALMAN`) and 9
(`LEGACY`), higher in none. Across SF policies, fixed SF7 equals the
adaptive rules on strong homogeneous links (0.597 against 0.600 with
3 dB margin) and is worst on mixed links; fixed SF10 is worse than the
factory rule `LEGACY` in 8 of 11 scenarios with the rotation and 9 of 11
with the freshness rule, because its slots fill the calendar. The adaptive rules and
`FIXED_LINK` are close; the preregistered tables give each comparison.
[RF](figures/experiments/sf-sweep-rf.svg) ·
[loss](figures/experiments/sf-sweep-loss.svg) ·
[control loss](figures/experiments/sf-sweep-control_loss.svg) ·
[regret](figures/experiments/sf-regret.svg)

## Robustness and validation (MODEL)

Robustness, 12 scenarios of clock drift, timing jitter, Gateway restarts
and Client restarts: the freshness rule is lower than the rotation in
all 12 with `LEGACY` and with `MARGIN_KALMAN`, higher in none.
Validation, 6 held-out scenarios on seeds from 2000: lower in all 6 with
`LEGACY` and with `MARGIN_EWMA`.
[Gateway restarts](figures/experiments/robustness-sweep-gateway_restarts.svg) ·
[clock drift](figures/experiments/robustness-sweep-clock_drift_ppm.svg) ·
[regret](figures/experiments/robustness-regret.svg)

## Production state machines (HOST_SM)

`test/test_experiments` with `ADAPTIVE_LORA_HOST_EXPERIMENTS=1`, ten
Clients (two every 30 s, eight every 300 s), ten seeds per scenario,
`LEGACY`; freshness minus rotation with 95 % t intervals.
[Log](../../logs/test/iteration-059-host-full.log) ·
[Summary](../../logs/test/iteration-059-host-summary.csv)

| Scenario | Normalized age, rotation → freshness | App delivery ratio, rotation → freshness |
|---|---|---|
| Mixed reporting | 0.783 → 0.645 | 0.634 → 0.990 |
| Control loss 10 % | 0.939 → 0.756 | 0.554 → 0.810 |
| Control loss 30 % | 2.18 → 1.25 (interval includes 0) | 0.355 → 0.444 |
| DATA loss 10 % | 0.785 → 0.664 | 0.633 → 0.973 |
| DATA loss 30 % | 0.844 → 0.769 | 0.589 → 0.794 |
| Gateway restart | 0.783 → 0.675; recovery 132 → 140 s (interval includes 0) | 0.634 → 0.982 |
| Client restarts | 0.788 → 0.647; recovery 108 → 96 s (interval includes 0) | 0.630 → 0.984 |
| Launch delay 8, 24, 40 ms | unchanged against mixed reporting | unchanged |
| Launch delay 120 ms (beyond the windows) | 0.942 → 0.758 | 0.536 → 0.820 |
| Blockage of two Clients, 10 frames | 0.828 → 0.691 | 0.616 → 0.937 |

**Correction (iteration 063, ERR-120).** In these runs the firmware's
rotation moved its cursor when it sealed a Beacon, so a Beacon that
missed its launch cost its group a turn. The freshness rule and the
model engine counted only completed Beacons. The 120 ms launch-delay row
is therefore biased against the rotation. The other rows had no missed
launches. The [iteration 064 rerun](#iteration-064-rerun) uses the fixed
firmware for every timing row.

The oracles (airtime replay of every packet, the revisit bound over
completed Beacons, sample generation times) held in every run. One
sample reached the application twice in ten seeds of 30 % control loss
under the freshness rule: a lost acknowledgment leaves the Client with
`UNKNOWN`, and its queue resends the value. The documented delivery
semantics allow this; `RecordSink` removes such repeats (R36).

## Iteration 064 rerun

Iteration 064 reran the five original plans on `fc69a87`. The plan
hashes, policy pairs, seed streams and precision rules match iteration
059. The new engine source hash begins `87acd79e769d` (059:
`3df34964974f`). The two iterations each ran 43,630 model runs.
Different paired variances in robustness and validation changed where
some scenarios stopped.

| MODEL plan | Runs 059 → 064 | Scenarios reaching the precision target 059 → 064 |
|---|---:|---:|
| Calibration smoke | 20 → 20 | Fixed at 10 seeds |
| Scheduling | 30,690 → 30,690 | 4/18 → 4/18 |
| SF policy | 10,560 → 10,560 | 2/11 → 2/11 |
| Robustness | 1,400 → 1,280 | 9/12 → 9/12 |
| Validation | 960 → 1,080 | 5/6 → 5/6 |

### MODEL comparisons

Counts are scenarios with a paired 95 % t interval entirely below or
above zero, in that order. The remaining intervals include zero.
The [059 summary](../../logs/test/iteration-059-results-summary.txt)
and [064 summary](../../logs/test/iteration-064-results-summary.txt)
give the individual intervals. The [064 manifests and full tables](../../logs/test/iteration-064-experiments/)
include all run rows, declared metrics and preregistered tests.

| Comparison and metric | 059 lower / higher | 064 lower / higher |
|---|---:|---:|
| Scheduling, freshness minus rotation, normalized age, each of `LEGACY`, `FIXED_LINK` and `MARGIN_KALMAN` | 16 / 1 | 16 / 1 |
| Scheduling, freshness minus `MAX_AGE`, normalized age | 15 / 0 | 15 / 0 |
| Scheduling, freshness minus `EDF_DEADLINE`, normalized age | 12 / 4 | 11 / 5 |
| Scheduling, freshness minus `MAX_NORM_AGE`, normalized age | 6 / 9 | 11 / 5 |
| Scheduling, `FIXED_LINK` freshness minus ALOHA, normalized age | 12 / 4 | 12 / 4 |
| Scheduling, `FIXED_LINK` freshness minus ALOHA, delivery ratio | 14 / 1 | 14 / 1 |
| Scheduling, `LEGACY` freshness minus rotation, delivery ratio | 0 / 16 | 0 / 16 |
| Scheduling, `LEGACY` freshness minus rotation, deadline miss ratio | 16 / 0 | 16 / 0 |
| Scheduling, `LEGACY` freshness minus rotation, Jain fairness of normalized age | 0 / 15 | 0 / 12 |
| Scheduling, `LEGACY` freshness minus rotation, starved Clients | 14 / 1 | 10 / 0 |
| Scheduling, `LEGACY` freshness minus rotation, frames per hour | 3 / 1 | 4 / 0 |
| Scheduling, `LEGACY` freshness minus rotation, busiest Client transmit seconds per hour | 0 / 17 | 0 / 17 |
| Scheduling, `LEGACY` cost divisor minus freshness, normalized age | 0 / 11 | 0 / 7 |
| SF policy, freshness minus rotation, normalized age, each of `FIXED_LINK`, `FIXED_SF7` and `FIXED_SF8` | 11 / 0 | 11 / 0 |
| SF policy, freshness minus rotation, normalized age, each of `FIXED_SF9`, `FIXED_SF10`, `MARGIN_EWMA` and `MARGIN_KALMAN` | 10 / 0 | 10 / 0 |
| SF policy, `LEGACY` freshness minus rotation, normalized age | 9 / 0 | 9 / 0 |
| Robustness, freshness minus rotation, normalized age, each of `LEGACY` and `MARGIN_KALMAN` | 12 / 0 | 12 / 0 |
| Validation, freshness minus rotation, normalized age, each of `LEGACY` and `MARGIN_EWMA` | 6 / 0 | 6 / 0 |

Each cell below gives the paired mean difference followed by its
95 % t interval. Unless named otherwise, the metric is normalized age.

| MODEL comparison | 059 difference [95 % interval] | 064 difference [95 % interval] |
|---|---:|---:|
| 10 % duty, freshness minus rotation | +0.150 [0.095, 0.204] | +0.124 [0.067, 0.182] |
| 10 % duty, delivery ratio | +0.075 [0.067, 0.083] | +0.078 [0.070, 0.085] |
| 10 % duty, deadline miss ratio | −0.075 [−0.083, −0.067] | −0.078 [−0.085, −0.070] |
| 10 % duty, frames per hour | −23.99 [−26.42, −21.57] | −24.67 [−27.37, −21.98] |
| 10 % duty, Gateway transmit seconds per hour | +1.16 [0.79, 1.52] | +1.16 [0.71, 1.61] |
| 10 % duty, busiest Client transmit seconds per hour | +11.34 [9.81, 12.88] | +11.09 [9.46, 12.73] |
| 1 % minus 10 % duty, rotation | +8.576 [7.622, 9.530] | +8.693 [7.366, 10.019] |
| 1 % minus 10 % duty, freshness | +6.439 [5.922, 6.955] | +6.481 [5.969, 6.993] |
| 1 % minus 10 % duty, rotation frames per hour | −157.24 [−163.14, −151.35] | −158.00 [−163.77, −152.23] |
| 1 % minus 10 % duty, freshness frames per hour | −133.83 [−138.86, −128.80] | −133.96 [−138.97, −128.96] |
| 1 % duty, 128 Clients, freshness minus ALOHA | +50.73 [48.48, 52.97] | +50.73 [48.48, 52.97] |
| 1 % duty, 128 Clients, freshness minus rotation, frames per hour | +0.030 [0.006, 0.054] | −0.041 [−0.058, −0.024] |
| Base periodic, freshness minus `MAX_NORM_AGE` | +0.020 [0.009, 0.030] | −0.043 [−0.067, −0.019] |
| Poisson, freshness minus `MAX_NORM_AGE` | −0.415 [−0.445, −0.385] | −0.681 [−0.721, −0.641] |
| Bursty, freshness minus `MAX_NORM_AGE` | −0.249 [−0.273, −0.224] | −0.369 [−0.401, −0.336] |
| Quarter periods, freshness minus `MAX_NORM_AGE` | −0.091 [−0.135, −0.047] | +0.192 [0.113, 0.271] |
| Quarter periods, freshness minus `EDF_DEADLINE` | −0.137 [−0.194, −0.080] | +0.180 [0.087, 0.273] |
| Base periodic, freshness minus rotation, starved Clients | −0.117 [−0.200, −0.033] | −0.033 [−0.080, 0.013] |
| 1 % duty, 16 Clients, freshness minus rotation, Jain fairness | +0.018 [0.001, 0.036] | +0.016 [−0.001, 0.032] |
| 128 Clients, US profile, cost divisor minus freshness | +0.087 [0.047, 0.127] | +0.0005 [−0.026, 0.027] |
| 3 dB homogeneous, fixed SF7 minus `LEGACY`, freshness | −0.0035 [−0.0053, −0.0018] | −0.0258 [−0.0313, −0.0204] |
| 6 dB homogeneous, fixed SF7 minus `LEGACY`, freshness | −0.000001 [−0.000003, 0.000001] | −0.010 [−0.013, −0.007] |
| Static mixed links, fixed SF7 minus `LEGACY`, freshness | +0.615 [0.462, 0.769] | +0.572 [0.423, 0.722] |
| 20 % control loss, fixed SF10 minus `LEGACY`, rotation | +0.036 [0.014, 0.057] | +0.022 [−0.005, 0.048] |
| 1 dB random walk, fixed SF10 minus `LEGACY`, freshness | +0.555 [0.040, 1.071] | +0.010 [−0.265, 0.285] |
| Robustness, four Client restarts per day, `LEGACY` freshness minus rotation | −0.159 [−0.197, −0.121] | −0.126 [−0.162, −0.090] |
| Validation, Poisson, `LEGACY` freshness minus rotation | −0.045 [−0.072, −0.018] | −0.098 [−0.136, −0.059] |
| Calibration, `LEGACY` freshness minus rotation | −0.090 [−0.142, −0.039] | +0.076 [−0.034, 0.185] |

Freshness still delivered a larger share and missed fewer deadlines
than rotation in 16 of 17 feasible `LEGACY` scheduling scenarios.
Its age penalty at 10 % duty persisted. Freshness sent 143.7 frames
per hour against 168.4 at almost the same Gateway airtime (350.6 and
349.5 s per hour). The 0.1 % network still fails admission. ALOHA still
had lower age in all four feasible duty-limited scenarios. In the
128-Client 1 % comparison its mean age was 2.34 against 53.07 for
scheduled freshness with the same fixed-link SF assignment.

The 059 conclusion that provisioned periods usually favored
`MAX_NORM_AGE` for periodic traffic flipped in the base case and four
periodic variants. In the base case the normalized age of
`MAX_NORM_AGE` rose from 0.710 to 0.816, while freshness rose from
0.730 to 0.773. At quarter periods the ordering flipped the other way.
Freshness rose from 1.584 to 1.905 and delivered 5,506 instead of 6,109
distinct samples per run despite sending 240 frames per hour in both
iterations. `EDF_DEADLINE` also overtook freshness at quarter periods.
The normalized-age baseline still won at tenth periods and in all
three feasible 1 % scenarios. Freshness still won for Poisson and
bursty traffic, and in the unrestricted 64- and 128-Client cases.

ADR-078 changes both link recovery and the slot cost seen by each access
rule. An SF10 Request from a session without a delivery can start an
SF10 DATA trial. The following calendars size DATA slots for the larger
of the desired and reserved SF. An access rule that polls Clients in a different order
can start trials at different times and pack a different number of
DATA slots even at the same frame rate. At base load, mean Client
transmit time per hour rose from 14.47 to 15.99 s for `MAX_NORM_AGE`
and moved from 12.30 to 12.24 s for freshness. At quarter periods,
freshness lost about 603 deliveries per run while `MAX_NORM_AGE` lost
158 and `EDF_DEADLINE` lost 47. The same fixed-link comparisons had
identical deterministic run metrics across iterations. This isolates
the model change to adaptive SF behavior. The anchor rule in ADR-079
and the ERR-120 cursor correction affect the firmware state machines.
The model already counted rotation turns at completed Beacons.

Fixed SF7 remained worse on mixed links and became lower than
`LEGACY` at both homogeneous margins with freshness. With rotation,
the two homogeneous intervals included zero. Using Holm-adjusted tests,
fixed SF10 was worse than matched `LEGACY` in 8 → 7 scenarios with
rotation and 9 → 8 with freshness. `FIXED_LINK` with freshness went
from lower age than `LEGACY` in 8 cases to 9, including the 6 dB
homogeneous case. The `LEGACY` cost divisor remained refuted. Its
preregistered Holm-adjusted result moved from 9 worse and 0 better to
5 worse and 0 better. The older claim's 20-seed count differs from
the 059 archive, which gives 11 higher and 0 lower by the paired
t intervals using the full plan.

The calibration difference changed sign, with the 064 interval
including zero. Calibration seeds remain separate from the evaluation
and validation claims.

### Production state machines (HOST_SM)

The same test, Clients, seeds and rules as in iteration 059, on the
firmware of `fc69a87`: 240 runs, and every oracle held (6 of 6 cases
passed in 2 h 33 min).
[Log](../../logs/test/iteration-064-host-full.log) ·
[Summary](../../logs/test/iteration-064-host-summary.csv) ·
[Runs](../../logs/test/iteration-064-host-runs.csv)

| Scenario | Normalized age, rotation → freshness, 059 | 064 | App delivery ratio, rotation → freshness, 059 | 064 |
|---|---|---|---|---|
| Mixed reporting; launch delay 8, 24, 40 ms | 0.783 → 0.645 | 1.069 → 0.685 | 0.634 → 0.990 | 0.454 → 0.983 |
| Control loss 10 % | 0.939 → 0.756 | 1.368 → 0.905 | 0.554 → 0.810 | 0.414 → 0.637 |
| Control loss 30 % | 2.18 → 1.25 (interval includes 0) | 2.40 → 1.61 | 0.355 → 0.443 | 0.292 → 0.363 |
| DATA loss 10 % | 0.785 → 0.664 | 1.070 → 0.760 | 0.633 → 0.973 | 0.454 → 0.858 |
| DATA loss 30 % | 0.844 → 0.769 | 1.098 → 0.871 | 0.589 → 0.793 | 0.447 → 0.661 |
| Gateway restart | 0.783 → 0.675 | 0.979 → 0.712 | 0.634 → 0.982 | 0.509 → 0.971 |
| Client restarts | 0.788 → 0.647 | 1.094 → 0.710 | 0.630 → 0.984 | 0.447 → 0.951 |
| Launch delay 120 ms | 0.942 → 0.758 | 1.431 → 0.804 | 0.536 → 0.820 | 0.396 → 0.815 |
| Blockage of two Clients, 10 frames | 0.828 → 0.691 | 1.114 → 0.759 | 0.616 → 0.937 | 0.446 → 0.869 |

In 064 every paired 95 % interval of both metrics lies on the side of
the freshness rule, including 30 % control loss. The rotation baseline
moved, not the freshness rule: in mixed reporting the rotation's age
rose from 0.783 to 1.069 and its delivery ratio fell from 0.634 to
0.454, while the freshness rule moved from 0.645 to 0.685 and from
0.990 to 0.983. The rotation sent 78.9 DATA packets per run instead of
108.0, and its mean Client transmit time rose from 7.18 to 7.52 s, so
each DATA packet took longer on air. The working explanation is ADR-078
together with ADR-070: a Client without a sample for two turns gets an
SF10 Request slot, its next Request arrives only in that slot, and the
Gateway starts an SF10 trial although a lower SF would serve it. SF10
DATA slots shrink the rotation's groups. This regression is ERR-121,
open. Until it is fixed, the size of the freshness advantage in these
runs is partly a rotation regression.

**Iteration 065 (ADR-081).** With the SNR rule and radio metrics in the
harness, mixed reporting returned to the 059 numbers: rotation 0.783
and 0.634, freshness 0.645 and 0.990. Iteration 065 ran mixed reporting
only. The full HOST_SM rerun is in [iteration 066](#iteration-066-rerun-adr-081).
[Before](../../logs/test/iteration-065-hostsm-mixed-before-summary.csv) ·
[After](../../logs/test/iteration-065-hostsm-mixed-after-summary.csv)

The robustness result describes the age gap between policies. To check
their response to a fault, a secondary contrast subtracts the
freshness-minus-rotation gap in the fault-free scenario from the gap
with the fault, over seeds common to both scenarios within an
iteration. At 5 ms jitter with `LEGACY`, that contrast is −10.85
[−17.30, −4.39] in 059 and −5.20 [−7.50, −2.90] in 064, so the
freshness advantage widens under jitter. At one Client restart per
day it is −0.001 [−0.015, 0.013] and +0.033 [0.004, 0.063], so the
advantage narrows in 064. Both Gateway restart intervals include zero
in 064. These are post hoc paired 95 % t intervals from the
[archived robustness run rows](../../logs/test/iteration-064-experiments/eval_robustness-runs.csv.gz).

## Iteration 066 rerun (ADR-081)

Iteration 066 reran the five preregistered plans on `b352003`. All
plan hashes, policy combinations, seed streams and stopping rules
match 064. The new model engine source hash begins `795a5ce8ca5d`.
ADR-081 gates the SF trial for boosted Requests on Request SNR. MODEL
supplies modeled SNR and the HOST_SM harness supplies 5 dB on its links.

### MODEL

| Plan | Runs, 064 → 066 | Scenarios reaching the precision target, 064 → 066 |
|---|---:|---:|
| Calibration smoke | 20 → 20 | Fixed at 10 seeds |
| Scheduling | 30,690 → 31,000 | 4/18 → 4/18 |
| SF policy | 10,560 → 10,560 | 2/11 → 2/11 |
| Robustness | 1,280 → 1,400 | 9/12 → 8/12 |
| Validation | 1,080 → 960 | 5/6 → 5/6 |
| Total | 43,630 → 43,940 | 20/47 → 19/47 |

The 128-Client US-profile scheduling scenario needed 40 seeds instead
of 30. Changes in paired variability also moved stopping points in
robustness and validation.

Below, lower and higher count scenarios whose paired 95 % t intervals
lie wholly below or above zero. The remaining intervals include zero.

| Comparison and metric | 064 lower / higher | 066 lower / higher |
|---|---:|---:|
| Scheduling, freshness minus rotation, normalized age, each of `LEGACY`, `FIXED_LINK` and `MARGIN_KALMAN` | 16 / 1 | 16 / 1 |
| Scheduling, `LEGACY` freshness minus `MAX_AGE`, normalized age | 15 / 0 | 15 / 0 |
| Scheduling, `LEGACY` freshness minus `MAX_NORM_AGE`, normalized age | 11 / 5 | 7 / 9 |
| Scheduling, `LEGACY` freshness minus `EDF_DEADLINE`, normalized age | 11 / 5 | 12 / 4 |
| Scheduling, fixed-link freshness minus ALOHA, normalized age | 12 / 4 | 12 / 4 |
| Scheduling, fixed-link freshness minus ALOHA, delivery ratio | 14 / 1 | 14 / 1 |
| Scheduling, `LEGACY` freshness minus rotation, delivery ratio | 0 / 16 | 0 / 16 |
| Scheduling, `LEGACY` freshness minus rotation, deadline miss ratio | 16 / 0 | 16 / 0 |
| Scheduling, `LEGACY` freshness minus rotation, Jain fairness of normalized age | 0 / 12 | 0 / 13 |
| Scheduling, `LEGACY` freshness minus rotation, starved Clients | 10 / 0 | 13 / 0 |
| Scheduling, `LEGACY` freshness minus rotation, frames per hour | 4 / 0 | 4 / 0 |
| Scheduling, `LEGACY` freshness minus rotation, busiest Client transmit seconds per hour | 0 / 17 | 0 / 17 |
| Scheduling, `LEGACY` cost divisor minus freshness, normalized age | 0 / 7 | 0 / 12 |
| SF policy, freshness minus rotation, normalized age, each of `FIXED_LINK`, `FIXED_SF7` and `FIXED_SF8` | 11 / 0 | 11 / 0 |
| SF policy, freshness minus rotation, normalized age, each of `FIXED_SF9`, `FIXED_SF10`, `MARGIN_EWMA` and `MARGIN_KALMAN` | 10 / 0 | 10 / 0 |
| SF policy, `LEGACY` freshness minus rotation, normalized age | 9 / 0 | 10 / 0 |
| SF policy, `FIXED_LINK` minus `LEGACY`, normalized age, with freshness | 9 / 1 | 8 / 2 |
| Robustness, freshness minus rotation, normalized age, each of `LEGACY` and `MARGIN_KALMAN` | 12 / 0 | 12 / 0 |
| Validation, freshness minus rotation, normalized age, each of `LEGACY` and `MARGIN_EWMA` | 6 / 0 | 6 / 0 |

Each cell gives the paired mean difference and its 95 % t interval.
The default difference is `LEGACY` freshness minus rotation. The
default metric is normalized age. The fault-free contrasts subtract
the policy gap in the fault-free scenario from its gap in the fault
scenario, pairing across seeds common to both within each iteration.

| Comparison | 064 difference [95 % interval] | 066 difference [95 % interval] |
|---|---:|---:|
| 10 % duty, normalized age | 0.12444 [0.067068, 0.18181] | 0.12419 [0.06677, 0.18161] |
| 10 % duty, delivery ratio | 0.077603 [0.070276, 0.08493] | 0.077588 [0.070262, 0.084915] |
| 10 % duty, deadline miss ratio | −0.077603 [−0.08493, −0.070276] | −0.077588 [−0.084915, −0.070262] |
| 10 % duty, frames per hour | −24.673 [−27.371, −21.975] | −24.707 [−27.415, −22] |
| 10 % duty, Gateway transmit seconds per hour | 1.1562 [0.70657, 1.6058] | 1.1552 [0.70556, 1.6048] |
| 10 % duty, busiest Client transmit seconds per hour | 11.094 [9.4583, 12.73] | 11.117 [9.4773, 12.756] |
| 1 % duty, 128 Clients, fixed-link freshness minus ALOHA | 50.725 [48.485, 52.966] | 50.725 [48.485, 52.966] |
| 1 % duty, 128 Clients, frames per hour | −0.040625 [−0.057618, −0.023632] | −0.040625 [−0.057618, −0.023632] |
| Base periodic, freshness minus `MAX_NORM_AGE` | −0.043271 [−0.067062, −0.019479] | 0.013831 [0.0020076, 0.025654] |
| Deadline variants, freshness minus `MAX_NORM_AGE` | −0.043271 [−0.067062, −0.019479] | 0.013831 [0.0020076, 0.025654] |
| Uniform 8–32 B payload, freshness minus `MAX_NORM_AGE` | −0.042096 [−0.065497, −0.018694] | 0.013115 [0.00072815, 0.025502] |
| Log-uniform periods, freshness minus `MAX_NORM_AGE` | −0.025639 [−0.041177, −0.010101] | 0.023069 [0.015954, 0.030184] |
| Base periodic, freshness minus `EDF_DEADLINE` | −0.5109 [−0.5512, −0.4706] | −0.44442 [−0.4994, −0.38944] |
| Poisson, freshness minus `MAX_NORM_AGE` | −0.68082 [−0.7209, −0.64074] | −0.46041 [−0.49756, −0.42326] |
| Bursty, freshness minus `MAX_NORM_AGE` | −0.36862 [−0.40139, −0.33585] | −0.24844 [−0.27596, −0.22091] |
| Quarter periods, freshness minus `MAX_NORM_AGE` | 0.19181 [0.11253, 0.27109] | −0.062671 [−0.11515, −0.010192] |
| Quarter periods, freshness minus `EDF_DEADLINE` | 0.18007 [0.087334, 0.27281] | −0.089046 [−0.15522, −0.022871] |
| Tenth periods, freshness minus `MAX_NORM_AGE` | 0.76914 [0.62202, 0.91625] | 0.76357 [0.6116, 0.91554] |
| Base periodic, both deadline variants and uniform 8–32 B payload, starved Clients | −0.033333 [−0.080096, 0.013429] | −0.11667 [−0.2003, −0.033038] |
| Fixed periods, starved Clients | −0.3 [−0.56735, −0.032651] | 0 [0, 0] |
| 1 % duty, 16 Clients, Jain fairness | 0.015662 [−0.00051539, 0.03184] | 0.015033 [−0.0010552, 0.031121] |
| 1 % duty, 128 Clients, Jain fairness | 0.010172 [−0.00012222, 0.020466] | 0.010639 [0.00013771, 0.02114] |
| 128 Clients, US profile, cost divisor minus freshness | 0.00048079 [−0.025846, 0.026808] | 0.043952 [0.008149, 0.079755] |
| Quarter periods, cost divisor minus freshness | 0.031726 [−0.0040428, 0.067494] | 0.040105 [0.010293, 0.069917] |
| 64 Clients, cost divisor minus freshness | 0.026095 [−0.0016229, 0.053813] | 0.048328 [0.024865, 0.071791] |
| Poisson, cost divisor minus freshness | 0.0011081 [−0.006466, 0.0086823] | 0.01728 [0.0096628, 0.024897] |
| Bursty, cost divisor minus freshness | 0.004059 [−0.0035473, 0.011665] | 0.011753 [0.0055978, 0.017908] |
| 3 dB homogeneous, fixed SF7 minus LEGACY, freshness | −0.025846 [−0.031337, −0.020356] | −0.0035499 [−0.0052653, −0.0018345] |
| 6 dB homogeneous, fixed SF7 minus LEGACY, freshness | −0.010029 [−0.013212, −0.0068467] | −0.00000103 [−0.00000309, 0.00000103] |
| Static mixed links, fixed SF7 minus LEGACY, freshness | 0.57241 [0.42268, 0.72214] | 0.60433 [0.4508, 0.75786] |
| 20 % control loss, fixed SF10 minus LEGACY, rotation | 0.021655 [−0.0049692, 0.048278] | 0.047847 [0.020268, 0.075426] |
| 1 dB random walk, fixed SF10 minus LEGACY, freshness | 0.010159 [−0.26463, 0.28495] | 0.35245 [0.011504, 0.69339] |
| 1 dB random walk, LEGACY freshness minus rotation | −0.19164 [−0.42033, 0.03705] | −0.59033 [−0.92535, −0.25530] |
| 1 dB random walk, FIXED_LINK minus LEGACY, freshness | 0.05500 [−0.32562, 0.43561] | 0.39729 [0.03062, 0.76395] |
| 6 dB homogeneous, FIXED_LINK minus LEGACY, freshness | −0.010029 [−0.013212, −0.0068467] | −0.00000103 [−0.00000309, 0.00000103] |
| Robustness, four Client restarts per day | −0.12602 [−0.16177, −0.090278] | −0.15738 [−0.18767, −0.12709] |
| Validation, Poisson | −0.097844 [−0.13649, −0.059199] | −0.075719 [−0.12112, −0.030316] |
| Calibration smoke | 0.075547 [−0.033933, 0.18503] | −0.090436 [−0.14157, −0.039306] |
| 1 % minus 10 % duty, rotation, normalized age | 8.6928 [7.3664, 10.019] | 8.6747 [7.3509, 9.9985] |
| 1 % minus 10 % duty, rotation, frames per hour | −158 [−163.77, −152.23] | −158.03 [−163.82, −152.25] |
| 1 % minus 10 % duty, freshness, normalized age | 6.4808 [5.9686, 6.9929] | 6.4808 [5.9686, 6.9929] |
| 1 % minus 10 % duty, freshness, frames per hour | −133.96 [−138.97, −128.96] | −133.96 [−138.97, −128.96] |
| Robustness, 5 ms jitter minus fault-free, policy gap | −5.2 [−7.4961, −2.9039] | −5.5379 [−8.9976, −2.0781] |
| Robustness, 40 ms jitter minus fault-free, policy gap | −13.469 [−25.661, −1.2768] | −4.6716 [−6.4663, −2.8768] |
| Robustness, one Client restart per day minus fault-free, policy gap | 0.03338 [0.0042541, 0.062506] | 0.017007 [−0.0020236, 0.036038] |
| Robustness, four Client restarts per day minus fault-free, policy gap | 0.029511 [−0.0098275, 0.06885] | 0.013131 [−0.025119, 0.051382] |
| Robustness, one Gateway restart minus fault-free, policy gap | −0.012333 [−0.034312, 0.0096459] | −0.0039534 [−0.055608, 0.047702] |
| Robustness, three Gateway restarts minus fault-free, policy gap | −0.0013474 [−0.018049, 0.015354] | −0.00000607 [−0.033618, 0.033606] |

Freshness still lowered normalized age against rotation in 16 of 17
feasible scheduling scenarios for each tested SF policy. With
`LEGACY`, it improved delivery and reduced deadline misses in 16
scenarios. At 10 % modeled duty, its normalized-age penalty persisted.
Freshness sent 143.7 frames per hour against rotation's 168.4 at 350.6
and 349.5 Gateway transmit seconds per hour. At 1 %, the frame rates
fell to 9.8 and 10.4 and the mean ages rose from 1.602 to 8.083 and from
1.478 to 10.153, respectively. The 0.1 % network remained infeasible.
ALOHA had the lowest mean normalized age across the four feasible
duty-limited scenarios. Its paired intervals favored it over 9 of 10
fixed-link scheduled policies at 10 % and all 10 in each 1 % case.
The 10 % interval against fixed-link `FR_NO_LEARN` includes zero.

With `LEGACY`, provisioned periods restored the `MAX_NORM_AGE` lead
in the base case, both deadline variants, the log-uniform period mix,
and the variable-payload case. At quarter periods, freshness overtook
both `MAX_NORM_AGE` and `EDF_DEADLINE`. The base-case mean age of
`MAX_NORM_AGE` fell from 0.816 to 0.727, while freshness fell from
0.773 to 0.741. At quarter periods, freshness delivered 6,032 distinct
samples per run, up from 5,506. `MAX_NORM_AGE` rose from 6,373 to 6,514
and `EDF_DEADLINE` from 6,605 to 6,685. Each still sent 240 frames per
hour. Freshness retained its lead over `MAX_NORM_AGE` for Poisson and
bursty reporting. `MAX_NORM_AGE` retained its lead at tenth periods and
in all three feasible 1 % scenarios.

ADR-081 keeps a session's SF when a boosted Request has sufficient SNR.
This changes which DATA slots require the extra SF10 airtime. Policies
poll different Clients and therefore see different opportunities to
pack shorter slots. The base and quarter-period results moved by
different amounts at the same frame rate. Fixed-link and fixed-SF run
metrics agree on common seeds, excluding measured engine execution
times.

The cost divisor had higher normalized age in 12 of 17 scenarios by
paired t intervals, up from seven. It had lower age in zero. The
preregistered Holm-adjusted comparisons found two worse and zero better,
compared with five worse and zero better in 064. The calibration contrast
returned to the 059 estimate and interval. Its calibration seeds remain
separate from evaluation and validation.

`LEGACY` freshness gained a clear advantage over rotation at the 1 dB
random walk. Fixed SF7 still had higher age than `LEGACY` on static
mixed links. With freshness, its advantage in homogeneous links
remained at 3 dB and the 6 dB interval included zero. Fixed SF10 had
higher age than `LEGACY` in 7 → 9 scenarios with rotation and 8 → 8
with freshness after Holm adjustment. `FIXED_LINK` with freshness had
lower age than `LEGACY` in 8 of 11 scenarios, down from nine. Its
6 dB homogeneous interval now includes zero and its age is higher
in the 1 dB random walk.

The robustness and validation scenario counts in favor of freshness
held. The 5 ms and 40 ms jitter contrasts still show a wider age gap
under jitter. The one-Client-restart-per-day contrast now includes zero.
Both Gateway restart contrasts still include zero. These secondary
comparisons use the archived robustness run rows.

[066 MODEL summary](../../logs/test/iteration-066-results-summary.txt) ·
[Manifests and full tables](../../logs/test/iteration-066-experiments/) ·
[064 MODEL summary](../../logs/test/iteration-064-results-summary.txt) ·
[064 → 066 changed MODEL comparisons](../../logs/test/iteration-066-model-comparisons.csv.gz)

The comparison CSV includes all 25,962 preregistered rows where the
paired sample count, mean difference, 95 % t interval or Holm-adjusted
p-value changed. It joins the archived statistics by plan, scenario,
candidate policy, reference policy, comparison type and metric.

### Production state machines (HOST_SM)

The full HOST_SM suite ran 240 runs across 12 scenarios with ten
paired seeds and ten Clients per scenario. All six Unity tests passed
in 1 h 53 min 33 s. Each cell gives the rotation and freshness means,
followed by the paired freshness-minus-rotation difference and its
95 % t interval.

| Scenario | Normalized age, 064 | Normalized age, 066 | App delivery ratio, 064 | App delivery ratio, 066 |
|---|---:|---:|---:|---:|
| Mixed reporting | 1.069 → 0.685<br>−0.384 [−0.427, −0.340] | 0.783 → 0.645<br>−0.137 [−0.166, −0.108] | 0.454 → 0.983<br>0.529 [0.511, 0.547] | 0.634 → 0.990<br>0.356 [0.354, 0.358] |
| Control loss 10 % | 1.368 → 0.905<br>−0.462 [−0.553, −0.372] | 0.934 → 0.740<br>−0.194 [−0.239, −0.149] | 0.414 → 0.637<br>0.224 [0.178, 0.269] | 0.563 → 0.845<br>0.282 [0.252, 0.311] |
| Control loss 30 % | 2.403 → 1.609<br>−0.794 [−1.037, −0.552] | 1.669 → 1.177<br>−0.492 [−0.678, −0.306] | 0.292 → 0.363<br>0.071 [0.042, 0.101] | 0.380 → 0.464<br>0.083 [0.053, 0.113] |
| DATA loss 10 % | 1.070 → 0.760<br>−0.310 [−0.356, −0.265] | 0.781 → 0.646<br>−0.135 [−0.164, −0.105] | 0.454 → 0.858<br>0.405 [0.346, 0.463] | 0.634 → 0.990<br>0.356 [0.354, 0.358] |
| DATA loss 30 % | 1.098 → 0.871<br>−0.226 [−0.267, −0.186] | 0.840 → 0.760<br>−0.080 [−0.103, −0.057] | 0.447 → 0.661<br>0.214 [0.174, 0.253] | 0.592 → 0.809<br>0.217 [0.167, 0.266] |
| Gateway restart | 0.979 → 0.712<br>−0.267 [−0.303, −0.232] | 0.783 → 0.675<br>−0.108 [−0.142, −0.074] | 0.509 → 0.971<br>0.463 [0.433, 0.492] | 0.634 → 0.982<br>0.348 [0.342, 0.353] |
| Client restarts | 1.094 → 0.710<br>−0.384 [−0.436, −0.332] | 0.788 → 0.647<br>−0.140 [−0.166, −0.115] | 0.447 → 0.951<br>0.504 [0.462, 0.545] | 0.630 → 0.984<br>0.354 [0.350, 0.357] |
| Launch delay 8 ms | 1.069 → 0.685<br>−0.384 [−0.427, −0.340] | 0.783 → 0.645<br>−0.137 [−0.166, −0.108] | 0.454 → 0.983<br>0.529 [0.511, 0.547] | 0.634 → 0.990<br>0.356 [0.354, 0.358] |
| Launch delay 24 ms | 1.069 → 0.685<br>−0.384 [−0.427, −0.340] | 0.783 → 0.645<br>−0.137 [−0.166, −0.108] | 0.454 → 0.983<br>0.529 [0.511, 0.547] | 0.634 → 0.990<br>0.356 [0.354, 0.358] |
| Launch delay 40 ms | 1.069 → 0.685<br>−0.384 [−0.427, −0.340] | 0.783 → 0.645<br>−0.137 [−0.166, −0.108] | 0.454 → 0.983<br>0.529 [0.511, 0.547] | 0.634 → 0.990<br>0.356 [0.354, 0.358] |
| Launch delay 120 ms | 1.431 → 0.804<br>−0.627 [−0.781, −0.472] | 0.939 → 0.762<br>−0.177 [−0.191, −0.163] | 0.396 → 0.815<br>0.420 [0.347, 0.493] | 0.545 → 0.813<br>0.268 [0.260, 0.275] |
| Blockage of two Clients, 10 frames | 1.114 → 0.759<br>−0.355 [−0.405, −0.305] | 0.828 → 0.691<br>−0.137 [−0.165, −0.109] | 0.446 → 0.869<br>0.423 [0.406, 0.440] | 0.616 → 0.937<br>0.321 [0.315, 0.327] |

| Scenario | Metric | 064 | 066 |
|---|---|---:|---:|
| Blockage of two Clients, 10 frames | Share of time above twice the period | 0.127 → 0.022<br>−0.105 [−0.110, −0.100] | 0.057 → 0.010<br>−0.048 [−0.063, −0.033] |
| Client restarts | Share of time above twice the period | 0.127 → 0.004<br>−0.123 [−0.131, −0.115] | 0.051 → 0.001<br>−0.050 [−0.066, −0.033] |
| Client restarts | Mean recovery, s | 144.194 → 98.646<br>−45.549 [−69.253, −21.845] | 107.627 → 95.836<br>−11.791 [−25.695, 2.113] |
| Client restarts | Maximum recovery, s | 225.965 → 169.990<br>−55.975 [−82.582, −29.369] | 172.914 → 164.281<br>−8.634 [−30.747, 13.480] |
| Control loss 10 % | Share of time above twice the period | 0.143 → 0.062<br>−0.081 [−0.093, −0.068] | 0.080 → 0.019<br>−0.061 [−0.076, −0.046] |
| Control loss 30 % | Share of time above twice the period | 0.257 → 0.186<br>−0.071 [−0.099, −0.044] | 0.162 → 0.126<br>−0.036 [−0.054, −0.019] |
| DATA loss 10 % | Share of time above twice the period | 0.124 → 0.013<br>−0.110 [−0.119, −0.102] | 0.050 → 0.000<br>−0.050 [−0.067, −0.033] |
| DATA loss 30 % | Share of time above twice the period | 0.127 → 0.051<br>−0.077 [−0.088, −0.065] | 0.069 → 0.023<br>−0.046 [−0.056, −0.037] |
| Gateway restart | Share of time above twice the period | 0.103 → 0.002<br>−0.101 [−0.109, −0.094] | 0.049 → 0.001<br>−0.048 [−0.065, −0.032] |
| Gateway restart | Mean recovery, s | 100.908 → 136.204<br>35.296 [17.633, 52.959] | 132.397 → 139.931<br>7.534 [−10.136, 25.203] |
| Gateway restart | Maximum recovery, s | 228.269 → 273.792<br>45.523 [19.961, 71.085] | 275.246 → 294.738<br>19.491 [−6.359, 45.341] |
| Mixed reporting | Share of time above twice the period | 0.124 → 0.000<br>−0.123 [−0.130, −0.117] | 0.049 → 0.000<br>−0.049 [−0.066, −0.032] |
| Launch delay 120 ms | Share of time above twice the period | 0.159 → 0.028<br>−0.131 [−0.149, −0.112] | 0.093 → 0.027<br>−0.066 [−0.070, −0.062] |
| Launch delay 24 ms | Share of time above twice the period | 0.124 → 0.000<br>−0.123 [−0.130, −0.117] | 0.049 → 0.000<br>−0.049 [−0.066, −0.033] |
| Launch delay 40 ms | Share of time above twice the period | 0.124 → 0.000<br>−0.123 [−0.130, −0.117] | 0.049 → 0.000<br>−0.049 [−0.066, −0.033] |
| Launch delay 8 ms | Share of time above twice the period | 0.124 → 0.000<br>−0.123 [−0.130, −0.117] | 0.049 → 0.000<br>−0.049 [−0.066, −0.032] |

| Mixed reporting metric | 064 | 066 |
|---|---:|---:|
| DATA transmissions per run | 78.9 → 168.0<br>89.1 [86.566, 91.634] | 108.0 → 168.5<br>60.5 [60.123, 60.877] |
| Mean Client transmit time per run, s | 7.524 → 12.017<br>4.493 [4.253, 4.733] | 7.176 → 10.310<br>3.133 [3.110, 3.156] |
| Gateway transmit time per run, s | 245.819 → 429.167<br>183.348 [168.999, 197.697] | 272.299 → 396.962<br>124.663 [96.748, 152.579] |

All 12 normalized-age and delivery-ratio intervals still favor
freshness, including the 30 % control-loss scenario. The normalized-age
gap narrowed in every scenario. The delivery-ratio gap widened under
10 % and 30 % control loss and under 30 % DATA loss. The mixed-reporting
means and all measured metrics match the iteration 065 spot check.
Rotation recovered 29.1 DATA transmissions per run while mean Client
transmit time fell from 7.524 s to 7.176 s. This is consistent
with ADR-081 retaining shorter DATA slots on strong links. The 064
warning that ERR-121 inflated the age advantage applies to that run.

The mean and maximum restart-recovery contrasts for both restart
scenarios now have intervals that include zero. The receive oracle
counts distinct samples separately from duplicates. The full suite
recorded three duplicate application deliveries under 30 % control
loss, during rotation at seeds 1003 and 1009 and during freshness at
seed 1009. Iteration 064 recorded zero and 059 recorded one. The full
suite reports the duplicate counter. Its delivery-ratio means use
only distinct samples. A lost receipt can leave the sender with
an uncertain outcome and trigger a resend. The documented delivery
semantics allow repeats at this port. `RecordSink` suppresses them
(R36). The rerun did not trace the three individual repeats.

[Log](../../logs/test/iteration-066-host-full.log) ·
[Run rows](../../logs/test/iteration-066-host-runs.csv) ·
[Paired summary](../../logs/test/iteration-066-host-summary.csv)

## Defects and regressions found in this iteration

| Finding | Class | Disposition |
|---|---|---|
| `eval_scheduling` paired `ALOHA` with adaptive SF policies, which the engine rejects | framework config | fixed before any sweep; the validator now refuses the pair |
| The scheduling matrix crossed all 8 SF policies with 11 access policies (95,040 runs at the cap) | framework design | reduced to 31 pairs; SF comparisons belong to `eval_sf_policy` |
| `git_dirty` counted untracked files | framework | fixed; untracked files are a separate count |
| A changed plan could reuse an output directory and its runs | framework | fixed; the runner refuses a changed plan in an existing directory |
| Resume failed when the compiler path was spelled differently | framework | fixed; the compiler is identified by its version line |
| `bursty` traffic without burst inputs passed the validator and failed in the engine | framework | fixed |
| The engine simulated a network the firmware refuses at start | engine | fixed; `feasible` column, refused networks are not compared; all sweeps rerun |
| Contrast tool counted a refused scenario | supervisor tool | fixed |
| Freshness rule worse than the rotation under a 10 % duty budget | algorithm limitation | investigated above; open (H21) |
| `MAX_NORM_AGE` with provisioned periods beats the freshness rule for periodic traffic | finding | reported; scopes the contribution |
| `ALOHA` beats every scheduled rule under a duty cycle | finding | reported; ties to H19 |

## Limitations

- MODEL results depend on the modeled channel, interference and traffic
  processes; HOST_SM results run the production state machines on the
  host clock, not on the ESP32-S3. Neither is a radio measurement.
- The 10 % and 0.1 % budgets are model budgets, not regulations.
- The contention baseline is an adaptation, not a reproduction of
  LoRaWAN; its comparison is about access structure, not a protocol.
- In iteration 066, precision reached the 5 % target in 19 of 47
  evaluation and validation scenarios. The other scenarios stopped at
  60 seeds with the interval reported.
- Energy, range, timing and multi-board behavior are NOT MEASURED;
  [procedures](../en/EXPERIMENT_PROCEDURES.md) describe how to measure
  them.

## Iteration 067 integrated MODEL

The five preregistered plans completed 43,940 MODEL runs. All five
commands and archive generation returned 0. The scheduling plan used
the same scenarios, policies, 24 h
evaluations, warm-up, paired seeds and precision stops as iteration
066. The engine came from `b5c13d2f82699bdc604d00c1817b90c9d5225a12`.
The two runs match on all 31,000 scenario, SF policy, access policy and
seed keys. Feasibility matches on every key. Mean normalized age changes
in 204 rows and distinct application delivery changes in 162 rows.
Across each of FIXED_LINK, LEGACY and MARGIN_KALMAN, the paired 95 %
t interval for freshness minus rotation is below zero in 16 of the 17
feasible scenarios. The remaining scenario is the 10 % duty budget,
where its interval is above zero. The rerun evaluates the integrated
engine. The two engine revisions differ in multiple code paths.
The matched SF-policy, robustness and validation rows retain their
prior feasibility, normalized age, application delivery and deadline
miss values.
[Scheduling manifest](../../logs/test/iteration-067-experiments/eval_scheduling-manifest.json) ·
[All plan checksums](../../logs/test/iteration-067-experiments/SHA256SUMS.txt) ·
[Results summary](../../logs/test/iteration-067-results-summary.txt) ·
[Matched comparisons](../../logs/test/iteration-067-model-comparison.log)

## Iteration 067 integrated HOST_SM

Nightly 48918837796 ran the production state machines from PR #39
merge-test commit `d7a437e2fd202c47f4ec44079fe27c1954127ace` on
Ubuntu 24.04 with `-O2 -DADAPTIVE_LORA_HOST_EXPERIMENTS=1`. The
suite completed 240 runs. Each of the 12 scenarios used 10 Clients,
seeds 1000–1009, 160 frames, both selectors and the LEGACY SF policy.
Every host oracle passed. The 12 paired 95 % t intervals favor
freshness for normalized age and distinct application delivery ratio.
In mixed reporting, the mean paired changes were −0.137334
[−0.166417, −0.108251] in normalized age and +0.355953
[0.354157, 0.357748] in delivery ratio. In the 30 % control-loss
scenario the harness observed two duplicates under rotation and one
under freshness. These outcomes use the fake channel and its loss and
timing assumptions. RF performance remains NOT MEASURED.
[Nightly](https://github.com/gedxxe/Adaptive-LoRa/actions/runs/48918837796) ·
[Transcript](../../logs/test/iteration-067-host-full.log) ·
[Runs](../../logs/test/iteration-067-host-runs.csv) ·
[Paired intervals](../../logs/test/iteration-067-host-summary.csv)

## Reproduce

```sh
python -m tools.experiments.runner tools/experiments/configs/calibration_smoke.json --out OUT/calibration_smoke
python -m tools.experiments.runner tools/experiments/configs/eval_scheduling.json --out OUT/eval_scheduling
python -m tools.experiments.runner tools/experiments/configs/eval_sf_policy.json --out OUT/eval_sf_policy
python -m tools.experiments.runner tools/experiments/configs/eval_robustness.json --out OUT/eval_robustness
python -m tools.experiments.runner tools/experiments/configs/validation.json --out OUT/validation
python -m tools.experiments.summarize OUT
python -m tools.experiments.plots OUT/eval_scheduling --out FIGURES
```

The four evaluation and validation plans took 25 min 18 s in iteration
059 with the default worker count. An interrupted run resumes in the
same `--out`.
