# Experiment results, iterations 059 and 064

[Experiments guide](EXPERIMENTS.md) · [Contract](experiments/CONTRACT.md) · [Claims](CLAIMS.md) · [Freshness scheduling](FRESHNESS_SCHEDULING.md) · [Bench procedures](../en/EXPERIMENT_PROCEDURES.md)

Evidence classes on this page: `MODEL` (the frame-level engine, with a
modeled channel) and `HOST_SM` (the production Gateway and Client state
machines over the fake radio). There is no `HIL`, `BENCH` or `FIELD`
result; every physical quantity is NOT MEASURED. Nothing here is RF
evidence.

**Engine provenance.** The iteration 059 tables describe the policy
before the SF10 trial in ADR-078. The [iteration 064 rerun](#iteration-064-rerun)
includes that change. Both engines emit the label `059.1`. The source
hashes in the manifests distinguish the two revisions.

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
and 0.634, freshness 0.645 and 0.990. A full HOST_SM rerun is pending.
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
- Precision reached the 5 % target in 20 of 47 evaluation and
  validation scenarios; the others stopped at 60 seeds with the interval
  reported.
- Energy, range, timing and multi-board behavior are NOT MEASURED;
  [procedures](../en/EXPERIMENT_PROCEDURES.md) describe how to measure
  them.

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
