# Experiment results, iteration 059

[Experiments guide](EXPERIMENTS.md) · [Contract](experiments/CONTRACT.md) · [Claims](CLAIMS.md) · [Freshness scheduling](FRESHNESS_SCHEDULING.md) · [Bench procedures](../en/EXPERIMENT_PROCEDURES.md)

Evidence classes on this page: `MODEL` (the frame-level engine, with a
modeled channel) and `HOST_SM` (the production Gateway and Client state
machines over the fake radio). There is no `HIL`, `BENCH` or `FIELD`
result; every physical quantity is NOT MEASURED. Nothing here is RF
evidence.

**Engine version.** These results come from the iteration 059 engine and
firmware sources recorded in each manifest. Iteration 061 (ADR-078)
changed the SF policy for a session whose Request reaches the Gateway
only in a boosted SF10 slot, and the engine follows the firmware, so a
rerun reports a new engine version. Until the plans are rerun, the
numbers below describe the policy before ADR-078.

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
is therefore biased against the rotation; the other rows had no missed
launches. A rerun with the fixed firmware is open (H25).

The oracles (airtime replay of every packet, the revisit bound over
completed Beacons, sample generation times) held in every run. One
sample reached the application twice in ten seeds of 30 % control loss
under the freshness rule: a lost acknowledgment leaves the Client with
`UNKNOWN`, and its queue resends the value. The documented delivery
semantics allow this; `RecordSink` removes such repeats (R36).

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
python -m tools.experiments.runner tools/experiments/configs/eval_scheduling.json --out OUT/eval_scheduling
python -m tools.experiments.runner tools/experiments/configs/eval_sf_policy.json --out OUT/eval_sf_policy
python -m tools.experiments.runner tools/experiments/configs/eval_robustness.json --out OUT/eval_robustness
python -m tools.experiments.runner tools/experiments/configs/validation.json --out OUT/validation
python -m tools.experiments.summarize OUT
python -m tools.experiments.plots OUT/eval_scheduling --out FIGURES
```

The four plans took 25 min 18 s on this host with the default worker
count. A killed run resumes in the same `--out`.
