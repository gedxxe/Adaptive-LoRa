# Study plans

Each plan below was committed to this repository before its first run. No
outside registry holds it, also where a title says preregistration. The text
of a plan is unchanged since the commit named under its title, apart from the
heading levels. The result line under a title was added later. The plans of
wire v7 up to iteration 088 have a JSON file with the scenarios, policies, metrics,
seeds and stopping rule. These files and their runner are in Git at commit `c558ae8`.
All plans are `MODEL`. Times are UTC+7.

## Plans with a JSON file only

The purpose, primary metric, reference policy and seeds are fields of the
JSON file. The first commit of these files came before the first run at
05:58 on 11 December 2026. The runs in the results are later repeats of the
same plans with the same seeds on newer firmware.

| Plan | First commit | Seeds |
|---|---|---|
| [calibration_smoke](https://github.com/gedxxe/Adaptive-LoRa/blob/c558ae8/tools/experiments/configs/calibration_smoke.json) | [33f9f37](https://github.com/gedxxe/Adaptive-LoRa/commit/33f9f37), 2026-12-11 04:46 | 1 to 10, calibration |
| [eval_scheduling](https://github.com/gedxxe/Adaptive-LoRa/blob/c558ae8/tools/experiments/configs/eval_scheduling.json) | [a63ae50](https://github.com/gedxxe/Adaptive-LoRa/commit/a63ae50), 2026-12-11 04:55 | from 1000, evaluation |
| [eval_sf_policy](https://github.com/gedxxe/Adaptive-LoRa/blob/c558ae8/tools/experiments/configs/eval_sf_policy.json) | [33f9f37](https://github.com/gedxxe/Adaptive-LoRa/commit/33f9f37), 2026-12-11 04:46 | from 1000, evaluation |
| [eval_robustness](https://github.com/gedxxe/Adaptive-LoRa/blob/c558ae8/tools/experiments/configs/eval_robustness.json) | [33f9f37](https://github.com/gedxxe/Adaptive-LoRa/commit/33f9f37), 2026-12-11 04:46 | from 1000, evaluation |
| [validation](https://github.com/gedxxe/Adaptive-LoRa/blob/c558ae8/tools/experiments/configs/validation.json) | [33f9f37](https://github.com/gedxxe/Adaptive-LoRa/commit/33f9f37), 2026-12-11 04:46 | from 2000, validation |

`eval_scheduling` was first committed at 04:46 and corrected at 04:55, when
the pairs of ALOHA with an adaptive SF were removed. `iteration_064_duty_baseline.json`
is the baseline of the duty pricing plan below. The 48-scenario grid of
iteration 058 and its reruns of iterations 087 and 088 had no plan in Git
before the run.

## Iteration 064 duty pricing preregistration

Committed before the run in [79e2094](https://github.com/gedxxe/Adaptive-LoRa/commit/79e2094), 2026-12-11 17:19. [Configuration](https://github.com/gedxxe/Adaptive-LoRa/blob/c558ae8/tools/experiments/configs/iteration_064_duty_ratio.json)

Result: the criterion was missed. At 10 % duty the age was +0.031 [−0.027, 0.089] against ROTATION and −0.116 [−0.169, −0.064] against FRESHNESS. At 1 % it was lower than both. [Log](https://github.com/gedxxe/Adaptive-LoRa/blob/0f961f84a2a22dcfda1bbc4363ec5a00416ea22a/logs/test/iteration-064-duty-ratio.log)

Evidence class is MODEL. The baseline replay uses the iteration 059
scheduling plan's 16-Client two-class workload, LEGACY SF policy, 24 h
duration and default 20 % warm-up. It selects the unconstrained,
1 % and 10 % model profiles from that plan and enables lattice traces.

Hypothesis. When the remaining Gateway duty budget binds, maximizing
expected freshness-index gain per expected Gateway transmit time across
calendar-feasible roster prefixes lowers mean normalized age against
both ROTATION and FRESHNESS in both duty scenarios. Without a binding
duty budget, the candidate must match FRESHNESS on every seed and show
no regression against ROTATION on the primary metric.

The candidate retains the existing ranked order and compares the
successive prefixes of its calendar packing. Its price is the Beacon
airtime plus the Grant and four bitmap airtimes multiplied by the
estimated probability of at least one valid Request. The latter uses
the complement of the product of the individual no-Request
probabilities. It assumes independence. Prefer an admissible prefix,
then more forced positions, then the highest gain per expected airtime.
Use the ordinary selector when no duty rule can bind at a full-roster
transmission every lattice point or when the remaining budget covers
that worst case through one accountant bucket plus the current frame.
Keep the conservative accounting and the calendar admission in place.

The JSON plan specifies the scenarios, metric families, paired
evaluation seeds starting at 1000, fixed bootstrap seed, and the
contract's 10-seed batches and 5 % precision threshold against
ROTATION with a 60-seed cap. Report both candidate contrasts for every
scenario, using the paired 95 % t interval and the contract's other
statistics. A duty scenario supports promotion only if the upper ends
of both primary intervals are below zero. Investigate any primary
failure using the preregistered frame traces and Client outcomes.

## Iteration 064 linear age gain preregistration

Committed before the run in [a3247aa](https://github.com/gedxxe/Adaptive-LoRa/commit/a3247aa), 2026-12-11 17:25. [Configuration](https://github.com/gedxxe/Adaptive-LoRa/blob/c558ae8/tools/experiments/configs/iteration_064_duty_linear.json)

Result: the criterion was missed. At 10 % duty the age was higher than with ROTATION by 0.438 [0.356, 0.521] and than with FRESHNESS by 0.289 [0.236, 0.343]. At 1 % it was lower than with ROTATION and inconclusive against FRESHNESS. [Log](https://github.com/gedxxe/Adaptive-LoRa/blob/0f961f84a2a22dcfda1bbc4363ec5a00416ea22a/logs/test/iteration-064-duty-linear.log)

Evidence class is MODEL. At 10 % duty, the first ratio rule reduced
mean normalized age by 0.116 against FRESHNESS and was 0.031 higher
than ROTATION (paired 95 % t interval [−0.027, 0.089], 50 seeds).
The traces show 147.6 sent frames/h against 143.3 for FRESHNESS and
168.6 for ROTATION. The fast-class normalized ages were 4.192, 4.583
and 4.175, respectively. Slow-class ages were 0.770, 0.799 and 0.737.
The price recovers some polling opportunities. The ratio's numerator
still favors large absolute ages quadratically when the objective is
average age normalized by each Client's period.

Hypothesis. Estimate the change in normalized age in one delivery,
using the learned reporting rate as the inverse-period proxy. In the
binding branch, replace the squared-age difference in the ratio rule
with the linear age difference. Use that gain both to order unforced
positions and to value the same calendar-feasible roster prefixes.
Keep the Request and delivery probabilities, the expected-airtime
denominator, the binding test, forced priority and the fallback.
The candidate will lower mean normalized age against both ROTATION
and FRESHNESS at 1 % and 10 %. The unconstrained candidate must match
FRESHNESS on every seed and show no primary regression against ROTATION.

Use the same scenarios, metric families, stopping rule and promotion
criterion as the first plan. Start at 1060, the first evaluation seed
past the first plan's maximum, and pair all policies on these new seeds.
Include the first ratio rule as a secondary comparison on those seeds.
Keep the candidate opt-in if either duty scenario fails the primary
criterion of paired 95 % t upper bounds below zero against both baselines.

## Iteration 066 idle Request boost preregistration

Committed before the run in [9467d09](https://github.com/gedxxe/Adaptive-LoRa/commit/9467d09), 2026-12-11 22:46. [Configuration](https://github.com/gedxxe/Adaptive-LoRa/blob/c558ae8/tools/experiments/configs/iteration_066_idle_boost.json)

Result: rejected. All 48 `MODEL` conditions passed, but in the host soak 2 of 2,048 Client runs had no first delivery. [Model gate](https://github.com/gedxxe/Adaptive-LoRa/blob/0f961f84a2a22dcfda1bbc4363ec5a00416ea22a/logs/test/iteration-066-turns-model-gate.log), [host soak](https://github.com/gedxxe/Adaptive-LoRa/blob/0f961f84a2a22dcfda1bbc4363ec5a00416ea22a/logs/test/iteration-066-turns-candidate-soak-summary.log)

Evidence class is MODEL. Use the iteration 059 scheduling plan's
periodic, Poisson and bursty traffic generators with the two-class
60 s and 900 s period mix. Cross the three generators with 16 and
128 positions. Keep the 24 h duration, 20 % warm-up, 32 B ceiling,
default SF mix, unconstrained profile and LEGACY ADR.

Compare each production selector with the same selector using an
eight-turn exemption. A validated Request carried in a boosted slot
and at or above the ADR-081 SF9 margin replaces the remaining hold
with the exemption. It decays once per aired turn for that Client,
and ordinary boosting resumes when it ends. An SF10 DATA reservation
still requires an SF10 Request. A boosted Request below the margin
or without metrics keeps the ordinary eight-turn hold. Eight is the
existing hold length and is fixed before evaluation.

The primary metric is reserved calendar seconds per measured hour
attributable to boosting positions with a modeled SNR at or above the
ADR-081 margin. Sum the SF10 minus SF9 Request duration for those
positions in each aired roster, excluding positions already requiring
SF10 Requests. This is a modeled classification, irrespective of
whether a Request happened to be decoded. For group-size cost, replay
each aired selection from the identical inputs with just these boosts
removed and report the signed difference in roster count per Beacon.
The replay changes no subsequent state. Also report actual positions
per Beacon, normalized age, delivery ratio and first-delivery time.

Use the paired evaluation stream starting at 1000, batches of 10, a
5 % half-width target against ROTATION and a 60-seed cap. Report every
declared contrast and metric with the contract statistics, including
the candidate against the matching FRESHNESS baseline. Promotion
requires a paired 95 % t interval entirely below zero for the primary
metric in each matched selector and scenario. In the matched contrasts,
actual group size cannot decrease on average, and the paired 95 % t
interval must rule out a relative loss above 5 % in normalized age
and delivery ratio. Promotion also requires the ERR-102 and ERR-117
host checks, including all 16 seed and ADR rule runs in the long soak,
and a host test of a previously exempted Client whose uplink subsequently
needs SF10. A host failure rejects promotion even if the MODEL criteria pass.

## Iteration 068 duty-limited access preregistration

Committed before the run in [4dcd59d](https://github.com/gedxxe/Adaptive-LoRa/commit/4dcd59d), 2026-12-12 10:35. [Configuration](https://github.com/gedxxe/Adaptive-LoRa/blob/c558ae8/tools/experiments/configs/iteration_068_duty.json)

Result: the fixed calendar met the numerical criteria in all eight scenarios with a duty limit. With 128 Clients at 1 % its age was 0.96 against 53.07 with FRESHNESS. It cannot adapt the SF, so the structural criterion was missed. The contention window missed the age ceiling with 128 Clients at 10 %. [Summary](https://github.com/gedxxe/Adaptive-LoRa/blob/c558ae8/logs/test/iteration-068-duty-initial-summary.log)

MODEL evaluation against the current engine at base 9d0af32. Match
iteration 066's traffic, fixed-link SF policy, 24 h horizon, 20 % warm-up,
16 and 128 Clients, independent loss, and extra 0.10 control loss.
Compare 1 %, 10 %, and an unbounded Gateway profile. The budgets are
model settings. Use the configured continuous evaluation seeds beginning
at 1000, 10 per batch, to 60. Stop only when every paired primary t
interval against freshness has half-width at most 5 % of its mean, or
at the cap. Use 1,000 bootstrap resamples with seed 59001. Report each
metric, paired t and bootstrap intervals, paired effects, signed rank,
Holm adjustment and win counts. Also compare each candidate to ALOHA.

### Candidate rules

Both policies use a single channel and authenticate the Gateway Beacon
and cumulative ACK. The Gateway signs mode, epoch, generation, lattice
index, and a calendar descriptor tied to provisioned registry order.
Unconfirmed Clients remain DATA-silent until a signed response echoes
their fresh challenge. Four registry positions per epoch have exclusive
authenticated Request slots at SF10. The response echoes four indexed
96-bit values or explicit absence. DATA retains client-specific AEAD
and the transport identity changes every epoch. A stable encrypted
record identity survives transport retries. Exactly one DATA attempt
per position per epoch makes a position bit unambiguous when matched
to locally retained epoch and transmission state.

- Window A opens with a signed Beacon, runs the challenge Request
  section, then admits one random DATA launch per confirmed Client at
  the ALOHA network SF. The signed closing ACK covers the DATA and
  challenge section. A Client hearing a confirmation can send starting
  with the next opening. An opportunity covers every confirmed Client
  in every sent opening, independent of roster pressure. Use epochs of
  at least 180 s at 1 % and 60 s at 10 %.
- Calendar B combines opening and the previous epoch's cumulative ACK
  and challenge response in one signed checkpoint. A Client can use a
  matching challenge confirmation immediately to send in that epoch.
  After the Request section, each position has one exclusive DATA slot
  in registry order, at its provisioned fixed-link SF. Use epochs of at
  least 120 s at 1 % and 45 s at 10 %. Round up to the 15 s lattice to
  fit the worst-case calendar. Receive one SF at a time.

Missing a signed opening suppresses that epoch's transmission. After a
missing ACK, keep the latest pending identity or let a newer sample
supersede it. Retransmission is accepted idempotently and re-ACKed.
Challenge slots revisit every ceil(N/4) sent epochs. Confirmed
positions revisit every sent epoch. Delivery is conditional on
acquisition, accounting admission, channel and application acceptance.
The model uses an accepting sink. A flash rollback and RF jamming
remain in the threat model. The protocol proposal retains session floor,
lattice filtering, nonce and challenge freshness, and unconfirmed
Request backoff. Model loss covers legitimate packets. The model
abstracts signatures and AEAD as authenticated transport and does
not exercise attack traffic or cryptographic implementation.

Use the production accountant for both roles with whole epoch Gateway
reservation and packet-by-packet admission. Charge challenge Requests
and six encrypted record bytes per DATA. For both candidates, the
unbounded profile delegates to the scheduled freshness path with the
same SF policy. Keep ADR unchanged on that path. The hybrid evaluation
uses provisioned fixed-link assignments. Any adaptive version needs
signed SF decisions, receipt-driven trials and a recovery calendar
before it can claim the scheduled ADR guarantees.

### Hypotheses and decision

A reduces signed control airtime enough to approach ALOHA but may suffer
collisions and missed openings. B reduces control airtime further and
removes collisions at the cost of fixed per-Client slot capacity.
Promotion requires all of the following.

- For each binding-budget cell, the upper paired 95 % t bound of
  candidate age minus 2 times ALOHA age is at most zero. The upper
  bound of candidate age minus freshness age is also at most zero.
- In every cell, the paired bounds exclude losses versus freshness in
  distinct application delivery and deadline misses. Worst-Client
  mean normalized age must be no higher than freshness by the same
  upper-bound rule.
- In unbounded cells, age, distinct delivery, deadline misses and
  worst-Client age equal freshness exactly for every seed.
- Enforce role airtime, deterministic opportunity bounds and identity
  deduplication throughout, including lost ACK recovery. Preserve
  authenticated control, epoch confirmation and production-equivalent
  ADR before recommending a firmware change. Report model structural
  gaps as unmet criteria.

Report policy means and 95 % intervals for normalized age, delivered
records and delivery ratio, deadline misses, accepted duplicate
receptions, worst-Client mean normalized age, Gateway and Client
airtime, and frame admission. Break role airtime into Beacon, Grant,
feedback, Request, first DATA and retry DATA. Count airtime over
the measurement interval. Confirm that role components sum to the role
totals. Treat any negative primary result as a trigger for a separately
preregistered stronger revision and new paired seeds.

## Iteration 068 adaptive calendar revision preregistration

Committed before the run in [d1eabe6](https://github.com/gedxxe/Adaptive-LoRa/commit/d1eabe6), 2026-12-12 10:41. [Configuration](https://github.com/gedxxe/Adaptive-LoRa/blob/c558ae8/tools/experiments/configs/iteration_068_duty_adr.json)

Result: rejected. The adaptive calendar was younger than FRESHNESS in all eight scenarios with a duty limit. It missed the age ceiling with 128 Clients and added control loss at both limits, and its worst Client was older than with FRESHNESS with 128 Clients at 10 %. [Summary](https://github.com/gedxxe/Adaptive-LoRa/blob/c558ae8/logs/test/iteration-068-duty-adaptive-summary.log)

The first MODEL sweep stopped after 2,700 runs. Contention missed the
normalized age ceiling at 128 Clients and 10 %. The fixed DATA
calendar cleared the numerical gates but lacks receipt-driven ADR.
The revision retains the exclusive calendar and adds authenticated
intent and an authoritative signed DATA SF for each position. Charge
both costs in full. Test whether the resulting single-radio calendar
still clears the first plan's joint gates.

A checkpoint adds 32 B for 128 two-bit SF assignments. Each position
has a separate SF10 Request slot followed by a DATA slot at the
checkpoint SF. Reserve the DATA slot at SF10 size for every position
so an SF change leaves subsequent slot times unchanged. The four
rotating acquisition Requests and their signed echoes remain. A
confirmed Client with a pending record authenticates the intent and
carries its last matching ACK receipt in the Request. It then sends
the same record once in the signed DATA slot even if the Gateway
missed intent. The Gateway can accept authenticated DATA without
intent. A missing DATA updates the ADR loss window only when intent
arrived. An accepted record supplies a measured DATA SNR. A Client
without the checkpoint stays silent. Confirmation is still bound to
a fresh challenge. Record deduplication and idempotent ACKs use the
first plan's rules.

The Gateway calls the production ADR implementation for receipt
confirmation, trial expiry, startup, post-idle recovery and review.
A lost checkpoint may still make an accepted record retry. It cannot
authorize stale SF, since each Client requires the current signed
calendar and request receipt. Confirmed positions get every sent
checkpoint opportunity and unconfirmed positions get a challenge
slot every ceil(N/4) sent checkpoints. The reservation includes the
longest Client slot and production guard for both packet types.
The modeled minimum epoch is 120 s at 1 % and 45 s at 10 %, rounded
up as needed to fit the complete calendar. As in the initial plan,
cryptography and verified receive timing are abstractions. Firmware
would need a versioned calendar, challenge renewal, a measured
retune and processing budget, and authenticated per-position ADR
state bound to a current session to qualify for promotion.

Use the same 12 scenarios, metric families, intervals, stopping
rule and gate directions as the first plan. Use consecutive paired
evaluation seeds 1060–1119 and LEGACY/FRESHNESS as reference. Compare
the revision with FIXED_LINK/ALOHA at the original 2 times age
ceiling. Include FIXED_LINK/DUTY_CALENDAR as a cost and age comparator
and LEGACY/ROTATION as context. The revision must improve on or equal
LEGACY/FRESHNESS in all of the original gates, including exact
fallback equivalence in every unbounded cell. Also report paired age
and airtime differences against the fixed calendar. Any numerical or
structural gate failure rejects a firmware recommendation.

## Iteration 073 paired 1 % duty MODEL comparison

Committed before the run in [35baf53](https://github.com/gedxxe/Adaptive-LoRa/commit/35baf53), 2026-12-12 21:08. [Configuration](https://github.com/gedxxe/Adaptive-LoRa/blob/c558ae8/tools/experiments/configs/iteration_073_rotation_freshness.json)

Primary scenario uses 128 Clients, 24 h, 20 % warm-up, 32-byte samples,
the default channel, a 60/900 s two-class workload and a Gateway restart
at hour 12. The stress scenario adds 10 % control loss. Both arms use
LEGACY SF adaptation and the same framing, nominal transmit durations,
feedback, retry logic, channel and workload. Only the selector changes.
The engine models signed frame sizes and does not execute cryptography.

Start at seed 1900 in each scenario. Use the engine precision rule: start with 10 paired seeds and add batches of 10 until the relative half-width is at most 5 % or 60 pairs have run.
Use the existing paired 95 % bootstrap interval and report FRESHNESS
minus ROTATION. Primary metric is mean normalized age. Require the
upper bound below zero in the primary scenario to claim improvement.
Also require zero starved Clients and no observed regression in paired
worst-client normalized age, maximum delivery gap or observed restart
recovery maximum. Missing guardrail evidence cannot pass. The stress
scenario checks generalization and cannot rescue a failed primary result.

Report both scenarios, all seeds, unique deliveries, duplicates, delivery
fairness, gap tails, control and data airtime, and recovery. A recovery
summary includes only observed recovery events. Energy is unavailable
without a calibrated current/voltage model. The MODEL uses nominal
airtime and provides no physical evidence about ERR-139.

## Iteration 076 paired population validation

Committed before the run in [db50f04](https://github.com/gedxxe/Adaptive-LoRa/commit/db50f04), 2026-12-13 08:10. [Configuration](https://github.com/gedxxe/Adaptive-LoRa/blob/c558ae8/tools/experiments/configs/iteration_076_duty_population.json)

Note: the [manifest](https://github.com/gedxxe/Adaptive-LoRa/blob/c558ae8/logs/test/iteration-076-model-manifest.json) records uncommitted changes to tracked files when the run started, and not which files.

Fix ten paired validation seeds (2600 to 2609) per cell. Use 1, 2, 4, 8,
32 and 128 Clients at 1 % modeled duty, 24 h, 3 h warm-up, 32-byte
payload, the same offered traffic and 10 % control loss. Use LEGACY SF
adaptation for both ROTATION and FRESHNESS. Compare the steady arm and
a separately modeled Gateway restart at hour 12. The restart arm's
whole-window metrics include downtime. Separately report time from
restart to first successful Gateway delivery, and count missing
observations.

Report normalized AoI, Jain delivery, starvation, p95/p99 gap,
worst-client inter-delivery gap, unique deliveries and duplicates.
Use the paired bootstrap interval for AoI. Report the existing
per-client maximum observed inter-delivery gap separately from the
starvation definition, which also counts gaps to observation edges.
Do not treat a null gap as zero or an unobserved recovery as a pass.
Both arms must have zero starvation and no increased worst-client
gap to support a reliability improvement claim.

This is a nominal-airtime selector comparison. Firmware admission
headroom and real SPI, crypto and RF timing require distinct evidence.

## Iteration 088 baselines and absent Clients

Committed before the run in [0790626](https://github.com/gedxxe/Adaptive-LoRa/commit/0790626), 2026-12-26, and amended in
[45bae85](https://github.com/gedxxe/Adaptive-LoRa/commit/45bae85) before any metric was read.
[Plan and hypotheses B1 to B5](https://github.com/gedxxe/Adaptive-LoRa/blob/c558ae8/tools/experiments/configs/iteration_088_baselines.json) ·
[Results](https://github.com/gedxxe/Adaptive-LoRa/blob/c558ae8/logs/test/iteration-088-baselines-summary.txt)
**2026-12-27.** Compared with Rotation Mode, `LRP_SKIP` changes both the Client
order and how they are packed into a frame, so this comparison measures their
combined effect.

24 cells, 8 rules, seeds 2700 to 2739. The 1 % cells are nominal, without the
2 s transmit reserve of the firmware.

## Iteration 088 weight, return and transmit reserve

Committed before the run in [2222ff4](https://github.com/gedxxe/Adaptive-LoRa/commit/2222ff4), 2026-12-26 16:34, before any run of
these plans. [Results](https://github.com/gedxxe/Adaptive-LoRa/blob/c558ae8/logs/test/iteration-088-second-summary.txt)

| Plan | Question | Cells, rules, seeds |
|---|---|---|
| [Weight, C1 and C2](https://github.com/gedxxe/Adaptive-LoRa/blob/c558ae8/tools/experiments/configs/iteration_088_weight.json) | Rate weight or second estimate | 6, 4, 2800 to 2839 |
| [Return, D1 to D5](https://github.com/gedxxe/Adaptive-LoRa/blob/c558ae8/tools/experiments/configs/iteration_088_return.json) | Clients that are absent for a time, and weak links | 8, 3, 2800 to 2839 |
| [Reserve](https://github.com/gedxxe/Adaptive-LoRa/blob/c558ae8/tools/experiments/configs/iteration_088_reserve.json) | First plan at 1 % with the 2 s reserve | 12, 3, 2700 to 2739 |

All 1 % cells of these three plans include the 2 s reserve. The weight and
return plans share one Holm family of 144 tests. The reserve plan repeats
seeds of the first plan, so it is a sensitivity check and no new evidence.

No test, cell or seed departs from the plan. The plan left one point open:
the reserve plan has 36 tests for each metric and the first plan 336, so a
corrected p of one plan is not comparable with that of the other.

## Iteration 089 wire v8 against the earlier format, fixed TDMA and ALOHA

The plan is the docstring of [v8_study.py](../../v8_study.py), committed at `8554b9e` before the run with seeds 9100 to 9139. The code of that commit holds every scenario and arm. Seeds 21 to 53 were used for development. Two changes were made to the plan before that commit and after runs with development seeds: the correction of the thresholds is judged only in the two scenarios with wrong thresholds, because with exact thresholds it can only cost, and the arm without it replaced a comparison with the SF rule of wire v7, which cannot work without Requests. [Report](../../../logs/test/iteration-089-wire-v8-first-report.txt)

Second run. When the firmware was finished, the model differed from it in three points: 80 ms of fixed time in the frame, the age of a record counted from the time it was taken instead of its reception, and no room kept for a tag echo. The model was corrected at `658f3eb`, and the same plan ran again from a clean checkout with the unused seeds 9200 to 9239. Hypotheses, scenarios, arms, tests and margins did not change. The results of the first run were known by then. The v2 report quoted the second run. All six verdicts were the same between v1 and v2. [Report](../../../logs/test/iteration-089-wire-v8-report.txt)


Third run. Commit `b3594a3` ran 11,680 MODEL cases at seeds 9300–9339 with
four jobs. The plan was revised with the earlier results known. It compares
both v7 modes and uses free-running fixed TDMA with a Beacon-gated control
at 1 %. Development used test seeds 61–65. The plan records the corrected
FIFO numbering, SF floor and far-hint treatment.
[Report](../../../logs/test/iteration-089-wire-v8-v3-report.txt) ·
[Rows](../../../logs/test/iteration-089-wire-v8-v3-runs.csv.gz).

Fourth plan. A review after the third run found that the ALOHA model
could send while off and imposed a random delay of up to a full reporting
period. Fixed TDMA skipped its slot in the first successfully synced
frame. The fourth engine corrects these points and applies the same
power boundaries to scheduled transmission. ALOHA uses a single SF and
the delay bound with the lowest geometric mean of normalized age over
seeds 61–65 in 16-on, 64-on, 128-on, 64-half and 128-duty-on. Candidate
bounds are 0, 0.5, 2, 5 and 15 s and the full reporting period.
The geometric means were 108.3307, 59.4362, 2.4249, 1.5607, 1.3584
and 1.7826, respectively. The same cells and seeds were used to extend
the sweep to 20, 30, 45 and 60 s. These bounds are within both Client
periods (60 and 900 s). Their geometric means were 1.3507, 1.3530,
1.3792 and 1.4161, respectively. The plan uses 20 s, which lowered
the geometric mean by 0.57 % relative to 15 s.
The third result was known when this plan was written. The scenarios,
hypotheses, margins and tests carry forward to seeds 9400–9439.

Fourth run. Clean commit `2c4a563` ran 11,680 MODEL cases at seeds 9400–9439
with four jobs. H1, H5 and H6 passed all comparisons. H2 passed 17 of 21,
H3 25 of 26 and H4 3 of 5. All three have an interval on the opposite side
of the margin, so the plan calls them refuted. H3 fails with drifting links.
[Report](../../../logs/test/iteration-089-wire-v8-v4-report.txt) ·
[Rows](../../../logs/test/iteration-089-wire-v8-v4-runs.csv.gz).

Correction, 2026-12-27. The first paragraph of this section names two changes
of the plan before `8554b9e`. There was a third one: the drift of 64-walk was
lowered from 2 to 0.5 dB per square root of an hour (`bafccd2` to `8554b9e`).
The reason was not recorded.

Correction, 2026-12-27. The text "Fourth plan" does not name one change that was
in that run. The SF rule counts a run of unanswered due polls as at most two
losses (`b11cdcd`). Before, a run longer than two counted as none. The docstring
of `v8_study.py` at `2c4a563` has it.

Fifth plan. A review of the fourth run found two baselines that were not tuned.
ALOHA had the best of ten delays but always the largest SF that any Client needs.
In the selection of the fourth plan SF9 with 20 s gives 1.0419 and the chosen SF10
with 20 s 1.3507. On seeds 201–240 ALOHA at SF9 was younger than Adaptive in four
of the six 1 % cells. The fixed calendar used the lowest SF with 3 dB of margin,
and with one step more its ratio in 64-walk went from 1.975 to 0.986. The results
of the fourth run and of the exploratory seeds 101–108 and 201–240 were known when
this plan was written.

Both baselines now have their best setting in each of the 26 cells, selected on
seeds 61–65 by the smallest geometric mean of age/T. ALOHA has SF7 to SF10 with
delay bounds of 0, 2, 5, 10, 20, 30 and 60 s. The free-running calendar has 0, 1 or
2 SF steps above the lowest SF with 3 dB, up to SF10, and the gated calendar takes
the same steps. The table is `TUNED` in [v8_study.py](../../v8_study.py), and
[all swept values](../../../logs/test/iteration-089-wire-v8-v5-selection.csv) are
archived. Adaptive Mode keeps one setting for all cells. The baselines of the fourth
plan stay as `aloha-sf10` and `fixed-tdma-base`, in no hypothesis. Hypotheses,
margins, tests, scenarios and the other arms carry forward to the unused seeds
9500–9539, so H2, H3 and H4 are stricter. Five seeds are few for a cell with a large
spread, above all 64-walk. The calendar still sends each sample once.
A check of 3 steps on seeds 61–65 was not better in any cell, so the range of the
steps does not limit the calendar.

Fifth run. Clean commit `3bcaf78` ran 13,760 MODEL cases at seeds 9500–9539 with four
jobs. H1, H5 and H6 passed all comparisons. H2 passed 16 of 21, H3 21 of 26 and H4 3 of 5.
All three have an interval on the opposite side of the margin, so the plan calls them
refuted. At 1 % the calendar is younger in all six cells and ALOHA in four. In 64-walk
both are inconclusive.
[Report](../../../logs/test/iteration-089-wire-v8-v5-report.txt) ·
[Rows](../../../logs/test/iteration-089-wire-v8-v5-runs.csv.gz).

Drift check after the fifth run, in no plan. It asks whether the lower drift of 64-walk
favors the design. The engine of `3bcaf78` ran 64-walk with `link_dynamics=random_walk:0.5`
and `random_walk:2` at seeds 101–140, 400 cases. At 0.5 dB the baselines have the settings of
`TUNED`. At 2 dB they were selected on seeds 61–65 from SF9 and SF10 with all seven delays,
SF7 and SF8 with 10 s, and 0 to 3 SF steps: SF10 with 10 s, and 3 steps. The untuned arms ran
too. The seeds 101–108 had been used in exploratory runs before.
[Rows](../../../logs/test/iteration-089-wire-v8-v5-drift.csv). In this check both tuned
baselines are younger than Adaptive at 0.5 dB, while the fifth run is inconclusive.

## Iteration 090 wire v9 when feedback pays

The plan is the docstring of [v9_study.py](../../v9_study.py). The file also holds the cells, the arms, the settings of the baselines and the
hypotheses. Development used seeds 1 to 100.

First run. Clean commit `c68729b`, seeds 9600 to 9639, 40,040 runs, 919 s. The hypotheses were committed in `ebb47f8`, before the
run, from an exploring map with seeds 1 to 20. All 77 comparisons passed.
[Hypotheses](../../../logs/test/iteration-090-wire-v9-first-hypotheses.csv) ·
[Map](../../../logs/test/iteration-090-wire-v9-first-map.csv) ·
[Rows](../../../logs/test/iteration-090-wire-v9-first-runs.csv.gz) ·
[Metadata](../../../logs/test/iteration-090-wire-v9-first-metadata.json)

Fault. The figure of the first run showed ALOHA older at 0.7 % than at 0.5 %, which cannot be right, because every setting of the
stricter limit is also allowed at the other one. The search had ranked the ALOHA settings with runs of 6 h, 4 seeds and one gap of 20 s
between repeats. This dropped the best settings (SF9, 60 s) in several cells, and ALOHA was up to 32 % too old there (ERR-229; the plan says 23 %, a value found
before all cells were compared). The fault
favored the adaptive schedule.

Correction, 2026-12-28. On the seeds of the first run the age of ALOHA was up to 1.43 [0.98, 2.07] times that with the corrected setting, with a median of 1.00, because four of 40 seeds decide it. The 32 % above has no source in the archive (ERR-229). [Rows](../../../logs/test/iteration-092-wire-v9-first-run-aloha.csv)

Change before the second run. Every setting of every baseline runs for 24 h, and all gaps are in the first stage. The adaptive rule and the
engine did not change. The results of the first run were known when the hypotheses of the second were written. A family for links that
drift was added, in which the calendar is expected to be younger.

Second run. Clean commit `e486901`, unused seeds 9700 to 9739, 40,040 runs, 890 s. All 85 comparisons passed.
[Hypotheses](../../../logs/test/iteration-090-wire-v9-second-hypotheses.csv) ·
[Map](../../../logs/test/iteration-090-wire-v9-second-map.csv) ·
[Rows](../../../logs/test/iteration-090-wire-v9-second-runs.csv.gz) ·
[Metadata](../../../logs/test/iteration-090-wire-v9-second-metadata.json)

Fault. With 128 Clients the adaptive schedule was older at 5 % than at 2 %. The code could take a short table that left known samples out, although
the plan and the report said that a table with all of them is taken (ERR-232). The rule was corrected for spans of up to 8 frames, on development seeds.
Settings of the baselines, cells, arms, tests and hypotheses did not change. The results of both runs were known.

Third run. Clean commit `e33ceca`, unused seeds 9800 to 9839, 40,040 runs. The run took 846 s. All 85 comparisons passed. This is the run of the report.
[Hypotheses](../../../logs/test/iteration-090-wire-v9-hypotheses.csv) ·
[Map](../../../logs/test/iteration-090-wire-v9-map.csv) ·
[Rows](../../../logs/test/iteration-090-wire-v9-runs.csv.gz) ·
[Metadata](../../../logs/test/iteration-090-wire-v9-metadata.json) ·
[Tuning](../../../logs/test/iteration-090-wire-v9-tuning.csv.gz)

Checks after the third run, in no plan. Reviews asked for them.

- The best constant span. 14 lengths from 2 to 32 frames, chosen for each cell on seeds 1 to 10, compared on seeds 9800 to 9839.
  The computed span has the same age: ratio 1.000 over the plane. [Rows](../../../logs/test/iteration-090-wire-v9-constant-span.csv.gz)
- The calendar with one blind repeat instead of two, seeds 9800 to 9839. It is at most 0.2 % older in the plane and transmits less.
  [Rows](../../../logs/test/iteration-090-wire-v9-one-repeat.csv)
- Calendar settings outside the search, seeds 1 to 12. More repeats and other weights make it at most 0.8 % younger in the plane, 1.9 % with
  weak links and 4.8 % with drifting links. No verdict depends on this. [Log](../../../logs/test/iteration-090-wire-v9-calendar-edge.log)
- The calendar with 15 repeats and otherwise its frozen setting, 77 cells, seeds 9800 to 9839, `simulate(engine, cell, "calendar", seed, setting)`
  of `v9_study.py` with the first number of the setting at 15. Its age is the same in the plane, 1.4 to 2.3 % lower with lost Beacons, 0.4 to
  3.0 % lower with drifting links and up to 0.8 % higher with random samples. All comparisons of H1, H2, H4 and H7 also pass against it.
  [Rows](../../../logs/test/iteration-090-wire-v9-calendar-15-repeats.csv)
- A calendar that also knows each sampling time before the run, engine option `fixed_phase=1` with `fixed_weight=0` in the 21 cells of the plane. Commit `f5d35a2` corrects repeat placement for this arm. The retuning used 2, 3, 7 or 15 repeats and 0 or 1 SF steps.
  The best of the eight settings was chosen for each cell on seeds 1 to 10
  (`pick`), judged on seeds 9800 to 9839 (`test`). With 64 and 128 Clients at 1 % or more the adaptive schedule is 3 to 8 % older than this
  calendar. It fills the slots by a greedy rule, so a better calendar with the same knowledge can exist.
  [Rows](../../../logs/test/iteration-090-wire-v9-calendar-known-sampling-times.csv)

`python -m tools.v9_tables` recomputes the ratios of the last two checks.

## Iteration 093 wire v10 against a denser calendar

The plan is the docstring of [v10_study.py](../../v10_study.py). The file also holds the cells, the arms, the hypotheses and the notes on the
settings at the end of a range. The frozen [settings](v10_settings.json) of the baselines are bound to the cells and to the output of the engine.

Order. The design was drafted in `76a4b4a`, 2026-12-28 21:11, and tuned with all baselines on seeds 1 to 60. The rule of wire v10 was chosen in
the same days on seeds 1 to 20. While the tuning ran, a review found errors in the rule and in the calendar. They were repaired before the confirming run,
and the last stage of the tuning was repeated for the one arm that the repair changes, the dense calendar (`0e7db24`). No winner changed.
The hypotheses were written in `1c2f19f`, 2026-12-29 02:23, from a map with seeds 1 to 20, which overlap the tuning seeds. The count over all
cells was declared in `2f65e7a` before the run. [Development](../../../logs/test/iteration-093-development.md)

Result: 33 of 33 comparisons in seven families passed. Clean commit `2f65e7a`, unused seeds 9900 to 9939, 45,040 runs, one run of 2,602 s.
Seven of them say that the adaptive schedule is younger than the dense calendar, and eight that the calendar is younger. The groups were
cut after the exploration, so these two families are read together, next to the count: against the dense calendar 73 of 123 cells are
younger, 40 older and 10 undecided. The eight cells with drifting links are undecided as a group, 1.020 [0.976, 1.067].
[Hypotheses](../../../logs/test/iteration-093-wire-v10-hypotheses.csv) ·
[Count](../../../logs/test/iteration-093-wire-v10-counts.csv) ·
[Map](../../../logs/test/iteration-093-wire-v10-map.csv) ·
[Rows](../../../logs/test/iteration-093-wire-v10-runs.csv.gz) ·
[Metadata](../../../logs/test/iteration-093-wire-v10-metadata.json) ·
[Tuning](../../../logs/test/iteration-093-wire-v10-tuning.csv.gz) ·
[Repeated stage](../../../logs/test/iteration-093-wire-v10-tuning-again.csv) ·
[Steps to a looser limit](../../../logs/test/iteration-093-wire-v10-limits.csv)

`python -m tools.v10_tables` recomputes the tables of the report from the rows.

## Iteration 094, plan 8

Joint disturbances: wire v10 against the dense calendar in 40 scenarios drawn at random. Evidence class MODEL. Written by a reviewer who did not
write the schedule rule, and committed before any tuning or evaluation. At this commit no tune, evaluation or board test of this plan was run.
The code is [v10_joint_study.py](../../v10_joint_study.py). Its test compares the generator with the table below.

Strongest objection. A reception model that depends on the packet length can test sensitivity only. Whether its curve represents an installation
needs measured packet errors.

### Scenarios

20 base profiles, five in each of four strata, each with the length correction off and on. This gives 40 scenarios. The strata and both length settings
have equal weights. This is a designed stress distribution. How often it occurs at real sites is unknown. The headline strata have 64 Clients with at least
1 % or 128 Clients with at least 0.7 %. The other strata cover the numbers between them and stricter limits.

The generator is CPython 3.11 `random.Random(83124051)`. It loops over headline in (0, 1), then capture in (0, 1), then draws five profiles. It uses `choice`
for each tuple and `randint` with both ends for each range, in this order, once, without rejection or replacement:

1. N from (64, 128) in the headline strata, else from (32, 48, 80, 96, 112, 128).
2. Fast period from (45, 55, 70, 85, 105) s, slow period from (360, 540, 720, 840, 1080, 1260) s, share of fast Clients 15 to 85 %.
3. Limit in ppm from (13000, 25000, 35000) for headline N = 64, (8500, 13000, 25000, 35000) for headline N = 128, (3500, 6000) for other N = 128,
   else (3500, 6000, 8500, 13000, 25000, 35000).
4. Threshold shift Q 1 to 16 quarter dB, link walk W 2 to 18 tenths of a dB per square root of an hour, time with bursts J 1 to 10 %, extra loss of
   Beacons B 2 to 22 %, capture C 4 to 9 dB. Without capture C is 0 and is not drawn.

Scenario `P01-L0` is profile 01 with `length_loss=0`. Both rows of a profile stay together in the analysis. 11 to 20 are the headline profiles. 01 to 05 and 11 to 15
have no capture. The loads and limits lie around those of plan 7. Periods of 45 and 1,260 s and the limit of 0.35 % extend them. They are plausible
loads for the model, not a trace of a site and not a rule of a regulator. All extremes at once and zero capture are stress controls.
Experiments show varying industrial links and conditional capture, and give no basis to read these ends as percentiles of sites.
[Factory links](https://biblio.ugent.be/publication/8531917) · [LoRa collisions](https://doi.org/10.3390/s17061193) ·
[Other SF](https://doi.org/10.1109/LCOMM.2018.2797057)

| P | N | Fast s | Slow s | Fast % | ppm | Q | W | J | B | C |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| P01 | 128 | 105 | 360 | 54 | 3500 | 14 | 9 | 4 | 2 | 0 |
| P02 | 48 | 45 | 1260 | 25 | 6000 | 12 | 5 | 2 | 3 | 0 |
| P03 | 96 | 55 | 1260 | 49 | 6000 | 5 | 10 | 9 | 15 | 0 |
| P04 | 80 | 85 | 720 | 17 | 3500 | 4 | 7 | 7 | 9 | 0 |
| P05 | 80 | 45 | 360 | 58 | 3500 | 4 | 9 | 4 | 11 | 0 |
| P06 | 96 | 85 | 840 | 45 | 6000 | 11 | 12 | 7 | 22 | 6 |
| P07 | 32 | 70 | 540 | 16 | 3500 | 10 | 7 | 1 | 2 | 4 |
| P08 | 112 | 70 | 540 | 77 | 25000 | 10 | 15 | 3 | 16 | 4 |
| P09 | 112 | 105 | 1260 | 45 | 13000 | 8 | 2 | 2 | 8 | 9 |
| P10 | 96 | 105 | 1260 | 79 | 35000 | 1 | 10 | 4 | 7 | 5 |
| P11 | 128 | 70 | 360 | 43 | 25000 | 2 | 15 | 2 | 18 | 0 |
| P12 | 128 | 85 | 840 | 79 | 8500 | 6 | 2 | 3 | 4 | 0 |
| P13 | 64 | 70 | 1260 | 73 | 35000 | 14 | 15 | 1 | 16 | 0 |
| P14 | 128 | 70 | 1260 | 82 | 8500 | 4 | 13 | 9 | 15 | 0 |
| P15 | 128 | 105 | 360 | 44 | 8500 | 3 | 5 | 9 | 3 | 0 |
| P16 | 64 | 105 | 1080 | 61 | 13000 | 10 | 15 | 5 | 14 | 5 |
| P17 | 64 | 45 | 360 | 18 | 35000 | 2 | 9 | 8 | 6 | 7 |
| P18 | 64 | 55 | 540 | 32 | 25000 | 2 | 2 | 9 | 10 | 4 |
| P19 | 64 | 70 | 1260 | 32 | 35000 | 12 | 10 | 5 | 21 | 4 |
| P20 | 128 | 70 | 1080 | 30 | 8500 | 7 | 13 | 10 | 12 | 8 |

### Engine and arms

- The engine is that of `393e2d7`, after the repairs of ERR-246 and ERR-250. The plan first named `5a90093`. The base moved on 29 December 2026, before the preflight and before any tuning, so that the engine confirms an attempt as the firmware does. `v9_study.COMMON` holds the fixed inputs: periodic samples with random phases, 32 B, only the newest
  sample, 24 h of which the first 4 h do not count, paced transmit time and the watchdog reserve. Links are symmetric, fading is 1 dB, clock error and
  jitter are zero, and there is no extra DATA loss or blockage.
- Options of a profile: `clients=N`, `period_mix=two_class:fast:slow:share`, `profile=MODEL_DUTY`, `model_duty_ppm`, `threshold_shift_db=Q/4`, `link_dynamics=random_walk:W/10`,
  `interference_share=J/100`, `interference_burst_s=0.5`, `interference_where=0`, `interference_capture_db=C`, `control_loss=B/100`, `length_loss`. The mix of SF stays nominal. The
  shift lowers the margin of the decoder. The calendar knows the true first SNR and the periods. Its first SF comes from the thresholds without the shift, plus a tuned step.
- The arms are `v10` and `dense` of `v10_study.ARMS`, without a change. The schedule knows the registry, the limit and the PHY. It learns sampling times and links from packets. The dense
  calendar has the first link and the period of each Client and a setting for each scenario. It does not know sampling times, later drift or the fate of a packet, and it repeats without
  acknowledgement.
- ALOHA and a calendar that learns sampling times are left to other studies. The first does not answer the question here. The second needs new state, signals and airtime in the engine.

### Tuning of the calendar

Each scenario has its own tuning. A setting is (repeats, SF step, weight of the period, weight of the slot length, hold in s, distance of the syncs in s). The guard is 200 µs for each second of
the hold. The grid is (2, 4) x (0, 1, 2, 3) x (0.5, 1) x (0.5) x (60, 120, 240, 480, 960) x (0, 60), 160 settings. 24 more come from the full ladders of plan 7 without the grid: sorted by the
SHA-256 hex digest of the setting as a compact ASCII JSON array, then by the setting, the first 24, the same for all scenarios.

The score is the mean log normalized age over the same seeds. Ties go to the smaller tuple. All 184 settings run on the first 3 tuning seeds, the best 12 on the first 8, the best 4 on all 20.
Each run is made once, always with 24 h. The winners and their hash are saved before the evaluation. A run that is missing, invalid, infeasible or not finite blocks the report. Winners
and finalists at an end of a ladder of plan 7 are listed, and finalists outside the grid. The claim is the best setting found by this search.

### Seeds, runs and time

| Block | Seeds | Runs |
|---|---|---:|
| Preflight | 734108100 to 734108103 | 16 |
| Tuning | 734108200 to 734108219 | 26,400 |
| Evaluation | 734108300 to 734108323 | 1,920 |

These blocks are reserved for this plan. The bootstrap uses its own seed 83124052. The maximum is 28,336 runs.

The preflight times P01, P08, P11 and P20 with one seed each in this order, both length settings and both arms, with the calendar (4, 2, 0.75, 0.5, 240, 60). It shows times and feasibility
only. Four runs at once, two under each of two locks. One supervisor counts 90 minutes, with waits for a lock and the output. The tuning starts only if 1.25 times the predicted time of the runs,
from the longest preflight run of each arm and the number of remaining runs on four jobs, plus 5 minutes fits into the rest. The same check comes before the evaluation. At the end of the 90
minutes all runs are cancelled, the study is marked incomplete, the rows stay and there is no verdict.

A stopped run can go on with the same commit, engine and folder. The clock adds the time of all sessions. The time between them does not count and the number of sessions is
in the result. A preflight that finds too little time may be repeated in a new folder. After the first tuning run, a new folder needs a dated note here.

### Analysis

- For scenario i and seed j, d is the log of the mean normalized age of v10 over that of the calendar. The primary estimate is the exponential of the mean of d over 40 x 24 rows. The mean age
  of each arm in report periods stands next to it.
- 95 % crossed bootstrap percentile interval with 20,000 draws of `random.Random(83124052)`. Each draw takes `choices` of five profiles in each stratum, in the order of the strata and with both
  length settings, then `choices` of 24 seeds, one list for all profiles and arms. The replicates of the estimate are sorted, with linear interpolation at the index (B-1)p. The
  interval holds for modeled scenarios and seeds, given the frozen settings.
- Added by the supervisor of the iteration before the freeze: five profiles in a stratum make this bootstrap too narrow. The primary and the headline estimate also get a t interval with the
  profile as the unit: the mean of d of each profile, the variance within the strata pooled, 16 and 8 degrees of freedom. If the two intervals disagree about a threshold, the
  wider one on the log scale decides. If both are equally wide, the bootstrap decides.
- Secondary, from the same draws: the ratio of the 10 headline profiles with the length correction, the ratio of ratios with and without the correction over all 20 profiles, the share of
  time beyond two periods in each arm, and its paired difference in percentage points. These intervals have no correction for their number. The ratio of each stratum is a description.
- Wins, losses and open results: 40 paired t intervals of d, 23 degrees of freedom, quantile 1 - 0.05/80, so that together they cover 95 %. Upper end below 1 is a win, lower end above 1 a
  loss, else open. All 40 are published. The count describes these 40 scenarios.
- Headline ratio with the length correction: a lower end above 0.97 contradicts the extension of the claim to joint disturbances, and above 1 it is a reversal. An upper end of at most 0.97
  supports a gain of at least 3 %. Else the result is inconclusive at that margin. The same limits describe the primary ratio.

Before the evaluation the program checks 40 different scenarios, 20 different profiles, both length settings of each, valid settings, separate seed blocks and that no scenario equals one of
plan 7. It saves the generator, manifest, hashes, source commit, scores, rows, times, estimates and whether the run was complete.

**Result, 2026-12-29.** Completed on `9c277da` in 1,002.3 s, 28,336 runs.
The prespecified headline ratio at length correction on was 1.637
(bootstrap 95 % interval [1.431, 1.871], wider profile t interval [1.380, 1.941]).
The verdict was reversal. Over all 40 scenarios the ratio was 1.664
(bootstrap [1.494, 1.851], profile t [1.469, 1.884]).
Simultaneous intervals give 2 schedule wins, 34 losses and 4 open.
[Results](../../../logs/test/iteration-094-joint-results.json) ·
[Scenarios](../../../logs/test/iteration-094-joint-scenarios.csv) ·
[Run log](../../../logs/test/iteration-094-joint-run.log)

## Iteration 095, plan 9

**Question and evidence.** In new modeled networks with joint disturbances, how old are the data from the frozen wire v11 rule compared with
a tuned dense calendar and wire v10? Evidence class MODEL. The G3 headline is the v11/dense calendar ratio of mean normalized age over all
20 joint cells, both Gateway strata equally weighted, with the frozen default queue. The calendar is the comparison named in the G3 scope.
The default queue represents ordinary operation. The newest-only case tests the consequences of retaining just one sample.
Apply the STATE rules to the unrounded headline interval in order: better if the upper end is below 1, level if it is at most 1.05,
worse otherwise. Publish the cells where the calendar is younger, including after a better or level verdict. The rules and scenarios
stay frozen after the result.

The plan is committed before any evaluation or tuning. Evaluation starts after iteration 097 is merged and frozen. At the freeze,
set only `FROZEN_ENGINE_COMMIT` in [v11_unseen_study.py](../../v11_unseen_study.py) to the merged commit with the frozen engine.
The program refuses evaluation while this constant is unset. It checks the current engine inputs against that commit and requires
a clean commit. The iteration 095 engine serves for the timing preflight before the freeze only.

**Amended on 2026-12-30, before any tuning or evaluation run**, after a reader who wrote neither the rule nor the plan checked it. No scenario,
seed or limit of the verdict changed. Added: a third search for the calendar, the held sample of the firmware in every arm, the interval over scenarios with the rule for
the claim, the count of cells, the direction of each effect, the time of each arm in the projection, and a new folder after a refused projection.

**Amended again on 2026-12-30, before the freeze and before any tuning or evaluation run.** Iteration 097 repairs ERR-291 in the slot planner, so the freeze moves
behind it. The engine has the repaired rule as the option `drain`, which is 0 unless a scenario asks for it. Without this amendment the study would have measured a planner that the
firmware no longer has. No scenario, seed, calendar setting or limit of the verdict changed. The seed check now also covers the block 897001–897024 of iteration 097.

**Amended a third time on 2026-12-30, before the freeze. No seed of this plan has run a tuning or an evaluation.** An outside reader found two places where the engine made the calendar
weaker than this plan says, and a test of the engine confirmed both. The rule of the study is that the calendar is never made weaker.

- Each slot of the calendar pays for a guard over its whole hold, up to 7,200 s. The engine still refused a launch that was 60 ms late, which a clock error of 16 ppm reaches 3,750 s
  after the last sync, and closed the receive window 80 ms after the slot.
- The calendar took its sample 40 ms before the launch, v11 and v10 at the launch.

The calendar arm now sets `fixed_launch=1`. A packet may start and end later by half of the guard, beside these 60 and 80 ms. The other half is for a next Client that is early. It takes
its sample at the launch, as both schedules do. The hold now ends at the time of the slot. Before, a frame without a sync lost its first slots 0.6 s too early. The option is 0 unless a scenario asks for it, so the studies before this plan keep their results. No scenario, seed, calendar setting
or limit of the verdict changed. The timing preflight of iteration 095 ran without the option and is repeated at the freeze in any case.

**Amended a fourth time on 2026-12-30, before the freeze. No seed of this plan has run a tuning or an evaluation.** The table of the calendar gave slots to Clients whose airtime limit let
them send nothing. On development seeds up to 48% of the slots in one network met a sample without airtime. The Gateway of v11 and v10 plans with this limit, and a designer of a calendar knows
it too. The tuning now also chooses `fixed_airtime`: with 1 two slots of a Client are at least as far apart as its limit asks at its SF, and the freed time goes to the other
Clients by the same rule. It can also make a calendar older at a given setting, so it is a choice and not a repair. Every search runs once with each value. The three searches without it
stay whole, so on the tuning seeds the choice cannot give an older winner. The tuning grows from 111,888 to 223,776 runs, and the preflight from 32 to 48 pairs, as the calendar has both values there. The
build now starts each new binary once before the preflight. The first start takes 0.2 to 0.4 s longer on macOS, and the projection would count that for each tuning run. No scenario, seed,
existing calendar setting or limit of the verdict changed.

### Scenarios and arms

There are 20 joint cells, 10 with Gateway limit below 1% and 10 at or above it, including exactly 1%. The model uses the same nominal
airtime limit for each role. Run and report both Gateway strata at both depths and against both baselines. For each stratum use
the five limits in order twice: (8,500, 4,000, 5,500, 7,000, 9,500) ppm below 1%, and (10,000, 11,000, 14,000, 20,000, 30,000) ppm
at or above it. In each pass use weak shares (0, 25, 50, 75, 100)%. A weak Client starts in the SF10 link band and the rest start
in SF7. The share is a probability of assignment per Client, and the realized share can vary by seed. The first pass has length
correction off, the second on. The split and weights describe a stress design with unknown prevalence on air.

In the above order, `random.Random(934095001)` draws Client count from (40, 64, 88, 104, 128), fast period from
(50, 65, 75, 95, 110) s, slow period from (420, 570, 780, 990, 1,170, 1,350) s, and fast share as an integer from 18 to 82%.
It then draws threshold shift from 1 to 16 quarter-dB steps, link walk from 3 to 17 tenths of a dB per square root of an hour,
burst occupancy from 1 to 10%, extra Beacon or sync loss from 3 to 21%, and capture from (0, 4, 6, 8) dB. Tuple choices and
inclusive integer draws are in the runner. Bursts last 0.5 s and affect both roles. Eight extra cells vary only weak share across
the same five levels in N01 and N11, using the same seed and hence the same initial link-band draw per Client. N01 and N11 are
already the 0% points. The eight extra cells stay outside the headline. All 28 cells are published.

Run 24 h, warm up 4 h, with 32 B samples, periodic sampling with random phases, continuous power, the production airtime
account, 1 dB fading, and modeled clock error of 16 ppm in every arm. The v11 arm uses `frame_format=v10, rescue=3` and the
v10 arm uses `frame_format=v10, rescue=1`. Both select at the v10 launch, as required by ERR-282. The engine's v10 case
includes the firmware rescue slot. Run both with depth 0 (replace with the newest sample) and the frozen firmware's default
depth (8 at writing), read from `kPayloadQueueDepth`. The dense calendar uses the same queue depth and newest-first option
as the schedule.

The sampler of the firmware can hold the newest sample that its full queue refused. This plan fixes a rule for it and no value: at the default
depth every arm, the calendar too, gets `hold_newest=1` if `FirmwareRuntime::offerSample()` of the frozen source calls `holdSample()`, and no
arm gets it otherwise. The runner reads this from the source and writes it into the manifest. Depth 0 has no refused sample. The order of
held and stored records in the schedule is that of the frozen engine. The calendar has no ACK. It sends a held sample first, and a record that it
sent once makes room for a new one in a full queue, so it does not promise that each accepted record arrives. Both make its data younger.
The report states this difference beside each result at the default depth.

The slot planner follows the firmware by a rule too: the v11 and the v10 arm both get `drain=1` at both depths if `Rules::drain` is true in `span_schedule.h` of the frozen source and
the Gateway does not set it, and neither gets it otherwise. The runner reads this, stops if it cannot, and writes the value into the manifest. Both arms run the same planner, so
v11/v10 compares the rescue slots of the two wires and not two planners. The v10 arm is therefore not the firmware of iteration 094, whose planner had the fault. The calendar has no
planner and no such option. At depth 0 there is no older record, and the option changes nothing.

The engine receives `count_refused=1` for every arm and depth as required by ERR-281. The share delivered
has all generated records in its denominator.

### Calendar tuning

The calendar knows nominal periods and true initial link SNR, and with `fixed_airtime=1` also the airtime limit. It has no knowledge of sample phases, later link changes or
outcomes and repeats without acknowledgments. Tune separately for every cell and queue depth using the complete 184-setting
Plan 8 search at each guard, 32 and 200 µs per second of hold. The 32 µs option covers 16 ppm in both directions and the
200 µs option keeps the full Plan 8 candidate set. Keep the two guard searches independent until the final choice, so each guard
gets all 184 settings on the first 3 seeds, the best 12 on the first 8 and the best 4 on all 20. Reuse completed rows for
shared seeds. Minimize the mean log normalized age, break ties by the smaller setting tuple, then choose the better finalist
across all searches on all 20 seeds.

A third search has the same stages and 190 settings with long holds and few syncs, at 32 µs per second only: repeats (4, 8, 15) x SF step (0, 1, 2, 3) x weight of
the period (0.25, 0.5) x weight of the slot length (0.5, 1) x hold (3600, 7200) s x distance of the syncs (30, 120) s, without the two that Plan 8 has. Reason: the grid of
Plan 8 ends at 960 s, and 28 of its 40 winners came from its 24 extra settings, with holds of 3,600 or 7,200 s. On development
seeds the wider search gave a calendar 0.976 times as old in the mean of eight Plan 8 cells (0.830 in P10-L0, the others 0.981 to 1.017). It can only add settings, and the two searches of Plan 8 stay whole. Save all stage scores and the selected settings before evaluation. This selects the best
calendar found in the prescribed search.

Each of these three searches runs twice, with `fixed_airtime` 0 and 1, so there are six. All six have the same stages and rule and are independent until the final choice. A tie goes to the smaller setting tuple, in which `fixed_airtime` stands last. If all other values are the same, 0 wins.

### Seeds, analysis and reporting

| Use | Seeds |
|---|---|
| Generator | 934095001 |
| Preflight | 934095100–934095103 |
| Tuning | 934095200–934095219 |
| Evaluation | 934095300–934095323 |

The seed audit searches tracked source, study plans, run commands and logs for seed declarations and scans seed fields in
tracked CSV and compressed CSV. The largest archived seed is 734109403 (32 seed-bearing CSVs). The earlier plans include
1–60 for tuning, the 1060, 1900, 2600 and 2700 blocks, and 9100–9939 for confirmation across Plans 5–7. The independent
model uses seeds starting at 50000. Plan 8 uses 83124051–83124052 and the three 734108100, 734108200 and 734108300 blocks.
Iteration 095 development uses the 734109100–734109403 and 881001–886024 blocks, as well as earlier small seeds.
Iterations 096 and 097 reserve 890001–897024. No tracked run, generator or reserved seed falls in 934095000–934095999 before this
plan. Plan 8 cells and all its evaluation seeds are development data now. The runner checks that even the Client count,
periods, fast share and limit tuple of each new cell differs from all Plan 8 profiles. The tests pin the generated scenario table.

Use 24 paired seeds in every cell and arm. In the 40 development cells, the 90th percentile of within-cell paired log-age
standard deviations was 0.297 for newest-only v11/calendar, 0.331 for newest-only v11/v10 and 0.206 for depth-8 v11/v10.
At 0.331, 24 paired seeds give an approximate single-cell 95% log half-width of 0.14 before adjustment. The primary averages
20 cells per seed to improve precision. A depth-8 v11/calendar spread is unavailable in the development rows, and cross-cell
dependence can limit the gain. This seed count targets an informative estimate with the available runtime. It gives no promise
of distinguishing ratios near 1 or 1.05.

For age ratios, pair by seed within cell and average log ratios over the selected cells for each seed, then take the
exponential of the mean over seeds. Use a paired two-sided Student t interval with 23 degrees of freedom, on the log scale
for ratios. Resampling of scenarios is unnecessary for this conditional estimand. The primary is the only unadjusted 95%
interval in the family of comparisons. Each ratio is v11 over the baseline, so below 1 v11 has the younger data. Each difference is v11 minus
the baseline: above 0 is better for the share delivered, below 0 for age at delivery and time above two periods.

The interval over seeds says how well the ratio of these 20 scenarios is known. It does not say what other scenarios would give. The report
therefore puts a second interval next to the ratio of all 20 cells, as Plan 8 did: the mean log ratio of each cell is the unit, the variance within the
two Gateway strata is pooled, Student t with 18 degrees of freedom, 95% and not adjusted. Its upper end gets the same three words. The verdict of the STATE rule uses the interval over
seeds and holds for these 20 scenarios. A sentence about joint disturbances in general takes the worse word of the two intervals. "Worse" means that better and level were not shown. The text says "older" only if the lower end is above 1.

For each depth and baseline the report lists the joint cells where v11 is younger, older or open, by the adjusted interval of their age ratio.
The cells with a ratio above 1 are named too, also when open. The secondary family contains the 867 remaining contrasts across the joint set, both Gateway strata and every cell,
at both depths, against both baselines, and for all seven metrics. Use two-sided Bonferroni intervals with joint nominal
coverage of 95% within that family. Publish absolute arm means and each comparison, including both controlled weak-share
curves identified by the manifest. Direction and precision can vary by metric.

The primary metric is the mean time-age of the freshest accepted sample over all Clients, normalized by each Client's
report period. Also report the mean within the oldest 10% (round up), oldest half and youngest half of Clients, ranked
within each arm by that age. For share delivered and time above two periods use paired differences in percentage points.
For age at delivery use paired mean differences in seconds. Count only distinct first acceptances with both generation and
acceptance inside the measurement window, and include older delivered records in age at delivery. Report absolute counts
and delivery-age sums in the evaluation rows. The stock engine and a scratch observer must match run and per-Client
reports except host times. The observer inserts only the delivery-age print used in the iteration 095 comparison. Zero
deliveries leave that run's delivery age undefined. Publish the undefined count and leave the corresponding comparison
unavailable if any constituent run is undefined.

A failed, missing, infeasible or invalid run blocks the complete report. Keep the successful rows and the failed job keys
in the run database. Resume the exact same job, setting and seed with the same clean commit, binaries and output folder.
There are no replacement seeds and no partial-set verdicts. Preserve the manifest, frozen settings and tuning scores,
all evaluation rows, failed attempts and complete results. Publish every planned result and the failure record regardless of direction.

### Runtime and model limits

`dry-run` prints the plan identity and counts without starting the engine. The preflight uses N06, N08, N16 and N19, one
preflight seed for each, both depths and all arms, with both guards and both values of `fixed_airtime` for the calendar. The preflight checks stock and observer
agreement and retains counts and elapsed times only. It prints no age. The engine is timed inside each shared lock. There are 48 preflight pairs, 223,776 single-engine
tuning runs and 4,032 paired evaluation runs, or 231,936 engine calls in all. In a study folder, budget the longest stock
preflight time of the calendar per tuning run, since only the calendar is tuned, and the longest paired time of each arm per evaluation run. Add 0.05 s per
engine call for files, lock and process start, divide by the worker count, add 25% and
allow 5 min for outputs. Start tuning only if this projection fits four hours. The preflight rows stay in the folder, so a refused projection
stays refused there. While no tuning run exists, the preflight may be repeated in a new folder. After the first tuning run a new folder needs
a dated note here. The projection is an estimate, and actual
time depends on load, queue and calendar settings. Use at most four engine processes, one under each shared heavy-work
lock, and rebuild from the frozen inputs for final preflight. On interruption, use the same command and folder. Completed
jobs are committed individually to SQLite. Only interrupted or failed jobs without a completed row are run again.

The runner records the commit, the Python version, both binaries and a digest of each file that the run uses, and compares them at the
start, at each resume and before it writes the results. After a failed run it starts no other, lets the running ones end and saves each outcome.
It writes a failure also to `failures.txt` next to the database. It needs 1 GiB of free space to start and stops in order below 256 MiB. A slot that stays
busy for 600 s is asked for again and is no failed run. A complete folder is checked by making the results again from its rows, which must
have the winning settings of their cells. Use an output folder outside the repository, since a build or the removal of a worktree can delete one inside.

```sh
export PYTHONDONTWRITEBYTECODE=1
python -m tools.v11_unseen_study dry-run
python -m tools.v11_unseen_study preflight --out "$HOME/plan9-preflight" --workers 4
# After iteration 097 is merged and the engine constant is set:
python -m tools.v11_unseen_study evaluation --out "$HOME/plan9" --workers 4
```

This MODEL uses one Gateway, idealized radios, a synthetic burst and link model, and one clock-error input. The packet-length
curve is a sensitivity assumption. Neither the prevalence of the stress scenarios nor a 16 ppm residual error on boards has
been established. The intervals describe seeds conditional on the fixed modeled cells and chosen settings. They provide
no estimate of network performance across installations. Range, timing, energy and all delivery performance on air
are NOT MEASURED.

### Dry run and timing preflight before the freeze

```text
MODEL: 20 joint cells, 28 total, 2 depths, 24 evaluation seeds
Plan: 32 preflight, 73920 tuning, 4032 evaluation runs; 82048 engine calls
Manifest SHA-256: 4afecc9c9bdce46e1c4a0aa07d1430416d637beba60a74e75c64225b4f6933f5
Preflight: 32 paired runs, 64 engine calls, 0.37 s wall
Longest: 0.400 s stock, 0.820 s paired; projected budget: 176.2 min at 4 workers
```

The wall time on the preflight line is for the last session. The earlier sessions saved 30 and then 31 pairs before
interruption. The final session completed the last pair using the same commit, binaries and folder. The timing check
uses the iteration 095 engine. There is no tuning or evaluation result.
The counts, the hash and the projection above are those of the plan before its amendments. The manifest now also holds `hold_newest` and `drain`, and its hash changes again
with the frozen commit.

### Result, 30 December 2026

**Verdict: worse.** The v11/calendar age ratio over the 20 joint cells with the default queue is 1.8126 [1.7420, 1.8859] over the seeds and [1.4119, 2.3269] over the scenarios, which gives the same word. Both lower ends are above 1, so the text says "older". With eight records the calendar is younger in 18 cells: N01 to N10 and N13 to N20. N11 (0.958) and N12 (1.106) are open. Against wire v10 the ratio is 0.519 [0.486, 0.554]. [Record with all planned tables](../../../logs/test/iteration-095-plan-9.md)

The plan above is unchanged. The run used the freeze commit `2d8c079b` with the engine of `90630206`. All 227,856 runs of the database are complete, none failed, and no value is undefined.

The cells and the evaluation seeds 934095300 to 934095323 are used data now and never fresh evidence again.
