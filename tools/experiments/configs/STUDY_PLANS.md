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
