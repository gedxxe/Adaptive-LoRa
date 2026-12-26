# Freshness-aware group selection

[Home](../../README.md) · [Protocol](../en/SCHEDULED_LINK.md#rotating-schedule) · [Build options](../en/BUILD_OPTIONS.md) · [Results](../en/PROGRESS.md) · [Decisions](../en/DECISIONS.md)

The original grid and queue ablation come from iteration 058. The
`HOST_SM` tests run the production Gateway and Client state machines
over a fake radio. The `MODEL` grid uses static DATA SFs and links the
production group selectors, calendar, airtime equations, retry masks
and airtime accountant. Every on-air quantity is NOT MEASURED.
[Evaluation with adaptive SF](EXPERIMENT_RESULTS.md)
[Capacity options (iteration 066)](CAPACITY_OPTIONS.md)
[Short comparison of both rules with closed forms](SCHEDULER_COMPARISON.md)

## Summary

The Gateway of Adaptive-LoRa polls up to 128 registered Clients, at most
eight per 15 s frame, on one half-duplex SX1262. Every poll costs signed
SF9 control airtime and calendar time, and a duty-cycle profile limits
the Gateway's transmit time per hour. The factory rule visits the
registry in order. This iteration asks which Clients a frame should poll
when Clients report at different rates, the Gateway cannot see when a
Client has a new sample, and every group must pass the exact frame
reservation.

The contribution is a freshness rule for that setting (ADR-075):

1. A demand estimate per registry position learned only from poll
   outcomes: the share of polls that brought a valid Request, inverted
   through a Poisson model at the position's mean poll gap, and the share
   of Requests that ended in accepted DATA. No wire field is added.
2. An index, the expected reduction of the position's information age
   when it is polled, adapted from the Max-Weight age policies of Kadota
   et al. to latent arrivals and unreliable polls.
3. Greedy packing under the production `reservationUs()`, shared by
   every policy, so no policy can announce a group the frame cannot hold.
   The calendar enters only here: dividing the index by each position's
   slot cost was tested and rejected on two independent seed sets.
4. A deterministic revisit bound within a Gateway session. Every
   position is polled again within `R + N − 1` sent frames, with
   `R = 2 ×` the largest rotation sweep in that interval.
5. A saturation guard that removes a starvation feedback loop found in
   the first version of the estimator (ERR-110).

The same analysis found that a `LATEST_VALUE` queue could deliver an
older sample while holding a newer value (ERR-109). The fix lets the
queue replace the link's sample until a Request commits it.

In the frame-level model, over 48 scenarios and 20 seeds each, the rule
lowered the mean normalized age against the rotation in 46 scenarios,
each with a paired 95 % interval below zero, and stayed within 4.7 % of
the best of eight policies in every scenario, where the rotation was up
to 39.9 % and a pure Max-Age policy up to 422 % worse. It does not win
everywhere: under light Poisson load with 16 Clients its mean age is
1–2 % higher, and under deep duty-cycle saturation a Max-Age policy
does slightly better. In the iteration 058 production-state-machine
test, the fast Clients' share of time above twice their period fell
from 0.351 and 0.356 to 0.000. Under a 1 % duty cycle the signed control plane, not the
selection rule, limits freshness. An independent review found defects
in the first version of this work; they are fixed and listed in
[Failure analysis](#failure-analysis-and-negative-results).

The rotation stays the factory rule and the reproducible baseline. The
freshness rule is the build option `ADAPTIVE_LORA_SCHEDULER=1`. Results
are in [Results](#results); the negative results are in
[Failure analysis](#failure-analysis-and-negative-results).

## Literature and gap

Every entry was checked against its Crossref record (title, authors,
venue, volume, pages and DOI) on 2026-12-10. The relation column states
only what this project uses or why it differs.

| Ref. | Work | What it schedules | Relation to this problem |
|---|---|---|---|
| F1 | D. Zorbas, K. Abdelfadeel, P. Kotzanikolaou, D. Pesch, “TS-LoRa: Time-slotted LoRaWAN for the Industrial Internet of Things,” *Computer Communications*, vol. 153, pp. 1–10, 2020. [DOI 10.1016/j.comcom.2020.01.056](https://doi.org/10.1016/j.comcom.2020.01.056) | Time-slotted access over LoRaWAN for industrial IoT | Slots for a known node set on LoRaWAN gateways. It does not choose which of more registered nodes than fit a frame to poll. |
| F2 | K. Q. Abdelfadeel, D. Zorbas, V. Cionca, D. Pesch, “FREE—Fine-grained scheduling for reliable and energy-efficient data collection in LoRaWAN,” *IEEE Internet of Things Journal*, vol. 7, no. 1, pp. 669–683, 2020. [DOI 10.1109/JIOT.2019.2949918](https://doi.org/10.1109/JIOT.2019.2949918) | Scheduled bulk data collection with transmission parameters per node | Schedules collection of known, buffered data; no latent arrivals and no freshness objective. |
| F3 | S. Fahmida, A. Jain, V. P. Modekurthy, D. Ismail, A. Saifullah, “RTPL: A Real-Time Communication Protocol for LoRa Network,” *ACM Transactions on Embedded Computing Systems*, vol. 24, no. 1, pp. 1–31, 2024. [DOI 10.1145/3702209](https://doi.org/10.1145/3702209) | Real-time communication over LoRa | Deadline-oriented; deadlines are application inputs. Here the inputs are unknown reporting rates. |
| R3 | S. R. Sahoo, A. Gamage, N. Kumar, A. Easwaran, “LoRaHART,” ECRTS 2025. [DOI 10.4230/LIPIcs.ECRTS.2025.10](https://doi.org/10.4230/LIPIcs.ECRTS.2025.10) | Hardware-aware real-time TDMA with a multicast ACK | Assumes an SX1301 concentrator with concurrent reception. Adaptive-LoRa serializes everything on one SX1262. |
| R1 | A. Triantafyllou, D. Zorbas, P. Sarigiannidis, TS-VP-LoRa, *Computer Communications*, vol. 193, 2022. [DOI 10.1016/j.comcom.2022.06.043](https://doi.org/10.1016/j.comcom.2022.06.043) | Slots sized to variable payloads | Slot sizing, not node selection. |
| R4 | H. Alahmadi et al., ATS-LoRa, *IEEE Trans. Industrial Informatics*, vol. 20, no. 10, 2024. [DOI 10.1109/TII.2024.3417308](https://doi.org/10.1109/TII.2024.3417308) | Adaptive frame size and geographic allocation | Covers adaptive frame sizing, which this design rejects for its fixed lattice (below). |
| R2 | H. Soy, Blind ADR with distributed TDMA, *SIMPAT*, vol. 125, 2023. [DOI 10.1016/j.simpat.2023.102755](https://doi.org/10.1016/j.simpat.2023.102755) | Node-side SF choice and random slot choice | Different control model: node-local decisions on a multichannel gateway. |
| F4 | F. Adelantado, X. Vilajosana, P. Tuset-Peiro, B. Martinez, J. Melia-Segui, T. Watteyne, “Understanding the Limits of LoRaWAN,” *IEEE Communications Magazine*, vol. 55, no. 9, pp. 34–40, 2017. [DOI 10.1109/MCOM.2017.1600613](https://doi.org/10.1109/MCOM.2017.1600613) | Capacity limits, including the duty cycle | Context for the duty-cycle-limited regime measured below. |
| F5 | I. Kadota, A. Sinha, E. Uysal-Biyikoglu, R. Singh, E. Modiano, “Scheduling Policies for Minimizing Age of Information in Broadcast Wireless Networks,” *IEEE/ACM Trans. Networking*, vol. 26, no. 6, pp. 2637–2650, 2018. [DOI 10.1109/TNET.2018.2873606](https://doi.org/10.1109/TNET.2018.2873606) | One transmission per slot over unreliable links, weighted-sum AoI | Source of the index structure (weight × success probability × age term). Assumes unit-cost slots and fresh data at every transmission. |
| F6 | I. Kadota, E. Modiano, “Minimizing the Age of Information in Wireless Networks with Stochastic Arrivals,” *IEEE Trans. Mobile Computing*, vol. 20, no. 3, pp. 1173–1185, 2021 (MobiHoc 2019: [DOI 10.1145/3323679.3326520](https://doi.org/10.1145/3323679.3326520)). [DOI 10.1109/TMC.2019.2959774](https://doi.org/10.1109/TMC.2019.2959774) | Stochastic arrivals; the index uses the age at the receiver and the age of the freshest packet at the source | The scheduler knows the source state or the arrival rates. Here neither is observed; both are estimated from poll outcomes. |
| F7 | Y.-P. Hsu, E. Modiano, L. Duan, “Scheduling Algorithms for Minimizing Age of Information in Wireless Broadcast Networks with Random Arrivals,” *IEEE Trans. Mobile Computing*, vol. 19, no. 12, pp. 2903–2915, 2020. [DOI 10.1109/TMC.2019.2936199](https://doi.org/10.1109/TMC.2019.2936199) | Random arrivals, Whittle index | Same modelling gap: known arrival statistics, unit costs. |
| F8 | V. Tripathi, E. Modiano, “A Whittle Index Approach to Minimizing Functions of Age of Information,” Allerton 2019, [DOI 10.1109/ALLERTON.2019.8919842](https://doi.org/10.1109/ALLERTON.2019.8919842); *IEEE/ACM Trans. Networking*, vol. 32, no. 6, pp. 5144–5158, 2024. [DOI 10.1109/TNET.2024.3452006](https://doi.org/10.1109/TNET.2024.3452006) | Whittle index for general age functions | Index policies are the standard tractable answer to the restless-bandit structure. |
| F9 | Z. Jiang, “Round-Robin is Provably Near-Optimal for Minimizing Age with HARQ over Heterogeneous Unreliable Multiaccess Channels,” ITC 32, 2020, pp. 46–54. [DOI 10.1109/ITC3249928.2020.00014](https://doi.org/10.1109/ITC3249928.2020.00014) | Round-robin with HARQ | Explains why the rotation is a strong baseline: a gain must come from unequal reporting demand or unequal costs, not from loss alone. |
| F10 | F. Chiariotti, J. Holm, A. E. Kalør, B. Soret, S. K. Jensen, T. B. Pedersen, “Query Age of Information: Freshness in Pull-Based Communication,” *IEEE Trans. Communications*, vol. 70, no. 3, pp. 1606–1622, 2022. [DOI 10.1109/TCOMM.2022.3141786](https://doi.org/10.1109/TCOMM.2022.3141786) | Freshness at query instants in pull-based systems | Pull-based setting like a polling Gateway, without a per-frame calendar knapsack. |
| F11 | S. Liyanaarachchi, S. Ulukus, N. Akar, “Utilizing the Perceived Age to Maximize Freshness in Query-Based Update Systems,” ISIT 2026, pp. 1–6. [DOI 10.1109/ISIT62367.2026.11654082](https://doi.org/10.1109/ISIT62367.2026.11654082) | Query-based updates | Recent query-based freshness work; cited for the query-based setting only. |
| F12 | A. Kosta, N. Pappas, V. Angelakis, “Age of Information: A New Concept, Metric, and Tool,” *Foundations and Trends in Networking*, vol. 12, no. 3, pp. 162–259, 2017. [DOI 10.1561/1300000060](https://doi.org/10.1561/1300000060) | AoI definitions | Metric definitions. |
| F13 | P. Whittle, “Restless bandits: activity allocation in a changing world,” *Journal of Applied Probability*, vol. 25, no. A, pp. 287–298, 1988. [DOI 10.2307/3214163](https://doi.org/10.2307/3214163); C. H. Papadimitriou, J. N. Tsitsiklis, “The Complexity of Optimal Queuing Network Control,” *Mathematics of Operations Research*, vol. 24, no. 2, pp. 293–305, 1999. [DOI 10.1287/moor.24.2.293](https://doi.org/10.1287/moor.24.2.293) | Restless bandits and their complexity | Basis for using an index policy instead of an exact optimum. |

**Gap.** The LoRa schedulers above assign slots to a known node set or
to known traffic, and most assume a LoRaWAN or concentrator Gateway. They
do not select, frame by frame, which of more registered nodes than fit a
frame a single half-duplex radio should poll. The age-of-information
schedulers give index policies for unreliable links and random arrivals,
but they assume that the scheduler knows the arrival statistics or the
source state, that every transmission costs one unit, and that no
protocol calendar couples the members of a slot. In this system:

- arrivals are latent: a poll reveals only whether a valid Request came
  back, and an idle Client looks like a lost Beacon or Request;
- a group is a knapsack: its members share one 15 s calendar whose cost
  depends on each member's DATA SF and Request SF, under the exact
  reservation that also holds signing and verification budgets;
- the Gateway's poll budget is set by signed control airtime and, under a
  duty-cycle profile, by the accountant;
- health monitoring needs every position polled within a known bound.

No verified work found addresses this combination.

**Refined hypothesis.** The starting hypothesis was a joint optimizer of
reliability, freshness, deadlines, fairness and regulatory airtime. It
was narrowed as follows. The application has reporting periods, not
deadlines, so the deadline term became the share of time a Client's age
exceeds twice its period. The regulatory airtime limit is a hard
constraint that the accountant enforces identically for every policy; it
is not traded against freshness. Reliability enters through the learned
delivery probability and the unchanged retry and SF machinery. Fairness
is a hard per-position revisit bound, with the Jain index and the worst
Client reported. Adaptive superframe sizing was rejected: it changes the
wire calendar, the lattice of ADR-069 fixes the frame, and ATS-LoRa (R4)
covers frame sizing. The tested hypothesis is:

> H1. With heterogeneous, latent reporting demand, ranking registry
> positions by an expected age reduction learned from poll outcomes, and
> packing them under the exact frame reservation, lowers the mean
> normalized information age and the share of time above twice the
> reporting period compared with the rotation, under the same frame,
> security and airtime constraints, while every position keeps a bounded
> revisit time.
>
> H2, tested and rejected. Dividing that index by each position's slot
> cost in the calendar lowers the age further, because the calendar is
> the binding resource without a duty rule.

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
bandit with partially observed states, intractable in general (F13).
An exhaustive search over $`\binom{128}{8}\approx 1.43\times 10^{12}`$
groups per frame is not possible on the ESP32-S3. Index policies are the
standard tractable answer (F5–F8).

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
   of the quadratic Lyapunov function $`h_i^2`$. F5 uses that function and
   gets $`\alpha_i p_i h_i(h_i+2)`$ for a fresh sample. F6 uses a linear one
   and gets $`\beta_i p_i(h_i-z_i)`$, with the weights $`\alpha_i,\beta_i`$ of those papers. The rule combines the quadratic
   function of F5 with the sample age of F6. Neither paper proves a bound
   for this combination. The weight $`\hat{\lambda}_i`$ approximates $`1/T_i`$ of
   the normalized objective.
7. Cost $`C_i`$ (Request slot at $`s_i^{\mathrm{R}}`$, primary DATA slot at $`s_i`$
   and the ceiling, slot guard, in µs) is computed but divides the index
   only in the `FR_COST` ablation (H2, `airtimeNormalized`).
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

## Evaluation method

**End to end, production code.** `freshness_rule_serves_mixed_reporting_better_end_to_end`
in `test/test_scheduler` runs one Gateway and ten Clients through the
production `MulticlientLink`, `SecureLink` and `PayloadQueue` over the
fake radio: two Clients report every 30 s and eight every 300 s with
random phases, each through a `LATEST_VALUE` queue, for 160 frames and
seeds 11 and 12. The Gateway's sink integrates each Client's age.

**Frame-level model.** `tools/freshness_model.py` builds
`tools/freshness_model.cpp` with the production `Rotation::select`,
`selectFreshness`, `packInOrder`, `PositionHistory`, `reservationUs()`,
airtime equations, `retryMask()`, the SF10 Request boost of ADR-070 and
the `AirtimeAccountant` with the profile rules. Modeled: sources, a
logistic decode curve per SF with per-frame shadowing and a shared
two-state interference process, a static DATA SF per Client, and ideal
software timing. Every policy of one seed sees the same network, the
same arrivals and, for each lattice frame and Client, the same draws.
The first fifth of each run is warm-up.

Scenario grid: 16, 64 and 128 Clients; `US_FCC_15_249` (no duty rule,
24 h) and `ID_920_923` (1 %/h for both roles, 168 h); four reporting
mixes: all 300 s; two classes, one fifth at 60 s and the rest at 900 s;
periods log-uniform in 60–3,600 s; the same periods with Poisson
arrivals; DATA SF all SF7, or 40/30/20/10 % at SF7/8/9/10. The handoff
ablation repeats the heterogeneous mixes at 64 Clients with the old
one-behind handoff. Intervals are two-sided 95 % Student t intervals over
seeds; differences are paired by seed.

Seeds and decisions. Grid v1 (seeds 1–10, seven policies) exposed the
starvation loop of ERR-110; the guard was then chosen from single-seed
trials and checked in grid v2 (seeds 1–10). Grid v2 also showed that the
cost divisor did not help (H2); a validation grid on seeds 11–20, which
no decision had used, confirmed it before the divisor was removed. The
final grid runs the final code on seeds 1–20 and reports both halves.
No parameter was fitted per scenario.

Policies: `ROTATION` (factory), `FRESHNESS` (the rule), and ablations
`FR_COST` (index divided by the slot cost, H2), `FR_NO_LEARN` (pending
probability 1), `FR_UNIFORM` (weight 1 instead of the rate),
`FR_NO_REVISIT` (`R = 255 ×` sweep), `FR_NO_GUARD` (without the
saturation guard) and `MAX_AGE` (greedy by frames since the last
delivery, a Max-Age baseline with the same packing). Each ablation
changes one switch of the final rule. The model also accepts
`FR_NO_DELIVERY` (no delivery factor), which was tried on single seeds
only.

The offered load is reported against the poll rate the rotation achieved:
`load_per_rotation_poll` = offered samples per hour / rotation polls per
hour. Below 1 the rotation polls more often than samples arrive; above 1
some samples are superseded under any rule.

## Results

### End to end over the production state machines (HOST_SM)

Iteration 058 used ten Clients, two reporting every 30 s and eight
every 300 s, for 160 frames on the host clock. The test averaged
normalized age over Clients after the first quarter of the run.
"Fast over 2T" is the share of time the two fast Clients spent above
twice their period. These rows come from the post-review code.
[Log](../../logs/test/iteration-058-review-native.log) ·
[one-behind ablation](../../logs/test/iteration-058-review-one-behind-ablation.log)

| Handoff | Rule | Normalized age, seed 11 / 12 | Fast Clients over 2T, seed 11 / 12 |
|---|---|---:|---:|
| One-behind (before ERR-109) | Rotation | 1.243 / 1.142 | 1.000 / 1.000 |
| One-behind (before ERR-109) | Freshness | 0.711 / 0.790 | 0.115 / 0.305 |
| Fresh (ERR-109 fixed) | Rotation | 0.843 / 0.842 | 0.351 / 0.356 |
| Fresh (ERR-109 fixed) | Freshness | 0.654 / 0.671 | 0.000 / 0.000 |

The one-behind rows are a deliberate ablation: the replacement in
`PayloadQueue::pump` was disabled for that run only and restored before
every other run.

Iteration 062 repeated the corrected-handoff test after ADR-078. The
lower normalized age and lower time above twice the fast Clients' period
both reproduced with the following values.
[Iteration 062 scheduler test](../../logs/test/iteration-062-research-freshness-native.log)

| Rule | Normalized age, seed 11 / 12 | Fast Clients over 2T, seed 11 / 12 |
|---|---:|---:|
| Rotation | 1.083 / 1.177 | 0.667 / 0.714 |
| Freshness | 0.702 / 0.677 | 0.000 / 0.000 |

### Frame-level model (MODEL)

Final code, 8,640 runs: 54 scenarios × 8 policies × 20 seeds, 24 h per
run without a duty rule and 168 h under `ID_920_923`.
[Raw rows](../../logs/test/iteration-058-freshness-final-raw.csv) ·
[Summary](../../logs/test/iteration-058-freshness-final-summary.csv) ·
[Report](../../logs/test/iteration-058-freshness-final-report.txt) ·
[Final grid analysis](../../logs/test/iteration-058-freshness-final-analysis.txt) ·
[Cross-checks from the raw grid and ablations](../../logs/test/iteration-062-research-freshness.log)

Freshness against rotation over the 48 scenarios with the fixed queue
handoff, paired by seed:

| Measure | Seeds 1–20 | Seeds 1–10 | Seeds 11–20 |
|---|---|---|---|
| Mean normalized age: lower; interval below zero; interval above zero | 46; 46; 2 | 46; 46; 1 | 46; 46; 2 |
| Share of time above 2T: lower; below zero; above zero | 44; 42; 2 | 44; 39; 1 | 45; 38; 1 |
| Worst Client's normalized age: lower; below zero; above zero | 45; 44; 1 | 46; 42; 1 | 45; 40; 1 |

The two scenarios where the mean rose are 16 Clients with Poisson
arrivals and no duty rule: +0.016 ± 0.008 at SF7 (1.2 %) and
+0.029 ± 0.025 with mixed SFs (1.9 %). There the rotation's sweep is 6
frames at SF7 and 6–9 frames with mixed SFs. The worst Client was older
in those two scenarios and with 128 Clients, all 300 s, mixed SFs and no
duty rule (9.38 against 9.49).

Revisit: the gap closest to its bound in one run was 22 sent frames
against a bound of 31 (0.710; 16 Clients, no duty rule, log-uniform,
mixed SFs, seed 10); the largest gap was 154 against a bound of 259
(0.595; 128 Clients, same profile and mixes, seed 6). No run of the
1,080 freshness runs exceeded its bound, the 120 one-behind runs
included. The model computes the bound
from the sweep without Request boosts; boosts only lengthen the sweep,
so the production bound is at least as large.

Regret against the best of the eight policies in each scenario, seeds
1–20 (median, maximum):

| Policy | Mean normalized age | Worst Client |
|---|---:|---:|
| `ROTATION` | 25.4 %, 39.9 % | 40.9 %, 450.1 % |
| `FRESHNESS` | 1.8 %, 4.7 % | 6.8 %, 232.1 % |
| `FR_COST` | 1.7 %, 5.0 % | 12.2 %, 290.8 % |
| `FR_NO_LEARN` | 2.2 %, 76.7 % | 20.1 %, 108.4 % |
| `FR_UNIFORM` | 1.9 %, 39.9 % | 9.9 %, 76.0 % |
| `FR_NO_REVISIT` | 1.3 %, 5.3 % | 6.7 %, 212.8 % |
| `FR_NO_GUARD` | 1.6 %, 17.1 % | 10.5 %, 454.7 % |
| `MAX_AGE` | 2.0 %, 422.1 % | 2.4 %, 808.6 % |

No single policy is best everywhere. The freshness rule has the smallest
worst-case regret of the mean (4.7 %); the rotation reaches 39.9 % and a
Max-Age policy 422.1 %.

The cost divisor (H2). Against the final rule over seeds 1–20, `FR_COST`
raised the mean age beyond the 95 % interval in 10 scenarios and lowered
it in 1, and raised the worst Client's age beyond the interval in 15 and
lowered it in none; it lowered the share of time above 2T beyond the
interval in 8 and raised it in 3. H2 is rejected for the objective of
this page; the divisor stays available as `FreshnessParams::airtimeNormalized`.

Selected scenarios, mean ± 95 % interval over 20 seeds. Load is offered
samples per rotation poll.

| Clients, profile, mix, SFs | Load | Rotation | Freshness | `FR_COST` | No guard | Max-Age | Worst Client, rotation → freshness |
|---|---:|---:|---:|---:|---:|---:|---:|
| 16, no duty, two-class, mixed | 0.53 | 0.959 ± 0.033 | 0.787 ± 0.015 | 0.786 ± 0.018 | 0.778 ± 0.014 | 1.954 ± 0.035 | 2.61 → 1.79 |
| 16, no duty, Poisson, SF7 | 0.37 | 1.329 ± 0.050 | 1.345 ± 0.052 | 1.344 ± 0.053 | 1.360 ± 0.055 | 4.354 ± 0.497 | 2.07 → 2.14 |
| 64, no duty, log-uniform, mixed | 2.10 | 2.274 ± 0.135 | 1.747 ± 0.119 | 1.744 ± 0.115 | 1.715 ± 0.109 | 5.767 ± 0.366 | 11.14 → 8.70 |
| 128, no duty, two-class, SF7 | 2.68 | 2.536 ± 0.039 | 2.038 ± 0.023 | 2.040 ± 0.025 | 2.024 ± 0.026 | 2.376 ± 0.015 | 10.13 → 8.01 |
| 128, no duty, log-uniform, mixed | 4.15 | 3.871 ± 0.164 | 3.032 ± 0.111 | 3.093 ± 0.133 | 3.056 ± 0.132 | 6.630 ± 0.253 | 18.81 → 16.95 |
| 64, `ID_920_923`, two-class, mixed | 42.94 | 40.79 ± 2.12 | 31.30 ± 0.80 | 30.91 ± 0.97 | 32.15 ± 0.95 | 30.62 ± 0.84 | 239.3 → 163.3 |
| 128, `ID_920_923`, all 300 s, mixed | 69.58 | 67.73 ± 2.00 | 50.49 ± 0.98 | 50.75 ± 1.04 | 57.05 ± 1.72 | 49.14 ± 0.85 | 278.9 → 130.6 |

Handoff ablation, 64 Clients with mixed SFs, mean normalized age:

| Profile, mix | Rotation, one-behind → fresh | Freshness, one-behind → fresh |
|---|---:|---:|
| No duty, two-class | 4.475 → 2.212 | 3.211 → 1.584 |
| No duty, log-uniform | 4.840 → 2.274 | 3.877 → 1.747 |
| No duty, Poisson | 5.184 → 2.786 | 4.853 → 2.434 |
| `ID_920_923`, two-class | 102.6 → 40.8 | 89.3 → 31.3 |
| `ID_920_923`, log-uniform | 101.8 → 41.1 | 88.7 → 30.9 |
| `ID_920_923`, Poisson | 102.4 → 42.1 | 88.9 → 31.3 |

The handoff fix lowers the mean normalized age by 46–65 % under either
rule and is the largest single effect of this iteration.

Where the gain comes from. The freshness rule packs greedily and skips a
position that does not fit, where the rotation closes the group, and it
serves a Client whose last poll failed sooner. With equal demand these
two effects alone lower the age by 8–26 % in the homogeneous scenarios,
with 0–13 % more polls per hour. With unequal demand, learning matters:
without demand learning (`FR_NO_LEARN`) the rule is worse than the
rotation in 14 of the 18 heterogeneous scenarios without a duty rule, by
up to 49.1 %, and with uniform weights (`FR_UNIFORM`) in 11, by up to
23.6 %.

Cost. Host time of one selection (`--bench 2000`, each of 2,000 random
inputs selected 100 times in one timed block): mean 12.5, 44.2 and
82.6 µs for 16, 64 and 128 positions; 99th percentile 22.0, 61.1 and
120.2 µs; maximum 25.5, 72.8 and 152.6 µs. The rotation took about 1 µs
in the grid. The Gateway previews a group and selects the admitted
group on the 15 s lattice. The grid's own
largest single selection times (`select_max_us`) reached 54, 211 and
253 ms for the freshness rule and up to 299 ms across all policies; they
are wall-clock times of runs that shared the host with the other grid
runs and the native suite, and this page does not use them. ESP32-S3 time is NOT
MEASURED. The position history adds 4,096 bytes of static RAM.
[Benchmark](../../logs/test/iteration-058-selection-bench.log) ·
[Gateway selection](../../src/app/multiclient_link.cpp) ·
[Position history](../../src/common/protocol/freshness_scheduler.h)

Duty-limited capacity. Under `ID_920_923` the Gateway sent 10.4–14.3 of
the 240 lattice frames per hour across scenarios and policies, and
11.0–11.6 frames and 22.1–25.0 polls per hour for 128 Clients with mixed
SFs. With 64 or 128 Clients every policy left the average Client above
twice its period for at least 87 % of the time; the rule only
redistributes a budget that the signed control plane consumes.

## Failure analysis and negative results

Each item states the observation, its evidence and what changed.

1. **The first estimator starved positions under saturation (ERR-110).**
   Grid v1 (seeds 1–10) ran the rule without the saturation guard; in
   grid v2 the `FR_NO_GUARD` column reproduces the 54 normalized-age
   means from v1. Under `ID_920_923` it lowered the mean age but left the worst
   Client older than under the rotation in 9 of 24 scenarios (18 of all
   48), for example 383 against 242 (128 Clients, all 300 s, mixed SFs)
   and at most 888 against 753 (128 Clients, two-class, mixed SFs), and
   `MAX_AGE` had a lower mean in all 16 scenarios with 64 or 128 Clients.
   Cause: with a poll gap longer than the time between samples, nearly
   every poll is productive, and lost Beacons and Requests are the only
   idle polls. The inversion $`-\ln(1-\phi)/\bar{g}`$ then returns a rate
   inversely proportional to the position's own mean gap, so a position
   polled less gets a lower weight and is polled even less, until the
   revisit bound forces it. A first trial treated only positions without
   any idle poll as saturated. Its output is NOT AVAILABLE. Clamping the
   inversion gap at the rotation sweep removed the
   loop: in the final grid no worst Client under `ID_920_923` is older
   than under the rotation, against 7 of 24 without the guard, and the
   worst-case regret of the mean is 4.7 % against 17.1 %. Without a duty
   rule and with 16 Clients the guard costs up to 1.1 % of mean age.
   [Grid v1](../../logs/test/iteration-058-freshness-v1-summary.csv) ·
   [Grid v2](../../logs/test/iteration-058-freshness-summary.csv)
2. **The cost divisor did not help (H2 rejected).** The first rule
   divided the index by each position's slot cost. In grid v2 the variant
   without it had a lower mean in 33 of 48 scenarios (8 beyond the
   interval, 1 the other way) and a lower worst Client in 38; a
   validation grid on seeds 11–20, which no earlier decision had used,
   gave 31 (6, 0) and 35 before the divisor was removed. The divisor
   lowers the index of the Clients whose slots cost most, the SF10
   Clients, which is a likely cause: with 128 Clients, log-uniform
   periods and mixed SFs the worst Client was 27.2 with the divisor
   against 19.5 for the rotation in grid v2, and is 16.95 against 18.81
   now.
   [Validation](../../logs/test/iteration-058-freshness-validation-report.txt)
3. **Age alone is the wrong signal when demand is latent.** `MAX_AGE`,
   a greedy Max-Age policy with the same packing, does best under deep
   saturation: its mean is lower
   than the freshness rule's in 15 of the 16 scenarios with 64 or 128
   Clients under `ID_920_923`, and it is the best of the eight policies in
   12 of them (`FR_UNIFORM` in 3, `FR_NO_LEARN` in 1). The freshness rule
   stays within 3.0 % of it there but does not reach its worst-Client
   values (128 Clients, all 300 s, mixed SFs: 130.6 against 50.7 for
   Max-Age and 278.9 for the rotation). Without a duty rule Max-Age polls
   Clients that have nothing to send: its mean is up to 5.2 times the
   rotation's (16 Clients, Poisson, mixed SFs) and 422.1 % above the best
   policy.
4. **Demand learning and rate weights are necessary.** `FR_NO_LEARN` and
   `FR_UNIFORM` are worse than the rotation in 14 and 11 of the 18
   heterogeneous scenarios without a duty rule (see above).
5. **A small loss under light Poisson load.** With 16 Clients, Poisson
   arrivals and no duty rule, the rotation polls every Client within 6–11
   frames and the productive-poll signal is noisy; the rule's mean age is
   1.2 % and 1.9 % higher, beyond the interval with 20 seeds.
6. **The control plane sets the capacity under a duty cycle.** The
   signed control packets consume the shared Gateway budget. The
   duty-limited comparison above covers all eight modeled policies.
7. **The queue defect dominated every rule (ERR-109).** The one-behind
   handoff roughly doubled the age under both rules (table above). It was
   found because the rotation's fast Clients spent 100 % of the time above
   2T in the first end-to-end run.
8. **The independent review found defects in the first fix and in the
   published numbers.** A read-only review by a second agent of the first
   pull request version found: the sample was committed at the Beacon,
   so a turn without a Request kept an old sample across later Beacons;
   the queue could replace a sample another submitter had put in the
   port; a Beacon that missed its launch still counted as a turn, so the
   revisit bound did not hold for frames actually sent; `packInOrder`
   accepted a non-permutation order. The review also corrected published
   comparisons. The two queue fixes have tests that fail without them.
   [Iteration 058 review](../en/BUILD_MEMORY.md#iteration-058-review-and-revision)
9. **The SF10 Request boost costs calendar for idle Clients.** A Client
   that is silent because it has no sample gets the boosted SF10 Request
   slot of ADR-070 after two silent turns, as an unreachable Client does.
   This shrinks groups under both rules (mean group 1.9 for the rotation
   and 2.1 for the freshness rule, 128 Clients, two-class, mixed SFs, no
   duty rule) and is left unchanged here (H20).
10. **Homogeneous demand needs a transient.** With equal, saturated
    demand the rule settles into round-robin order; before the decaying
    history converges, a position waited up to the sweep plus two
    frames, and the last irregular gap ended at turn 90 for 24 positions
    (`homogeneous_demand_is_served_in_round_robin_order`).

## Threats to validity

- The channel is a model: logistic decode curves, Gaussian shadowing and
  one shared interference process, not measured LoRa links. The SF per
  Client is static in the model; the end-to-end test runs the production
  SF policy.
- Software timing is ideal in the model. The end-to-end test runs the
  production timing windows on the host clock, not on the ESP32-S3.
- The final grid ran from a build of `tools/freshness_model.cpp` made
  before the `--bench` mode was added; the simulation code is the same.
- Arrivals are processed at lattice points; a sample that arrives during
  a frame waits for the next one under every rule.
- The model has one network and no foreign LoRa traffic beyond the shared
  interference process. Clients do not reset.
- The estimator's parameters (decay 1/16, prior gap 1 frame, revisit
  factor 2) were chosen before any grid and kept. The guard and the
  removal of the cost divisor were decided on seeds 1–10; the divisor
  decision was confirmed on seeds 11–20 before it was taken, and the
  final grid reports both seed halves. No parameter was fitted per
  scenario.
- ESP32-S3 execution time and RAM headroom with the rule enabled are NOT
  MEASURED beyond the build's static RAM figure.

## Reproduce

```sh
pio test -e native -f test_scheduler -f test_delivery -v
python tools/freshness_model.py --seeds 1-20 --raw raw.csv --summary summary.csv --report report.txt
python tools/freshness_model.py --from-raw logs/test/iteration-058-freshness-final-raw.csv --summary summary.csv --report report.txt
python tools/freshness_analysis.py logs/test/iteration-058-freshness-final-raw.csv
python tools/freshness_model.py --bench 2000
```

The second command builds the model with the host `g++` (C++17) and runs
the grid. The third recomputes the summary and report from the recorded
rows. The fourth prints the final-grid results. The supplemental audit
replays the older ablations and the analytical airtime table. The fifth
command times the selector on the host.
[Supplemental audit](../../logs/test/iteration-062-research-freshness.log)

## Gateway duty pricing (iteration 064)

The two opt-in policies compare calendar-feasible prefixes of a ranked
roster. They divide the sum of the positions' age gains by the expected
Gateway TX airtime. The Beacon always contributes to the estimate. The
Grant and four signed bitmaps contribute in proportion to the chance of
at least one valid Request, using independent predictions from poll
history. The ratio policy uses the original squared-age gain. The
linear policy uses the linear drop in age with the learned rate as an
inverse-period proxy. The linear gain also orders unforced positions.

Pricing is active when the duty limit can bind at a full roster every
lattice frame and the remaining duty headroom cannot cover that worst
case for one accountant bucket plus the current frame. Admitted
prefixes still hold the full frame TX reservation under all access
rules. The oldest forced position is first in every considered prefix,
so the revisit bound remains in sent frames. Both policies use fixed
buffers and keep the selector's `O(N log N + N × G²)` time bound. The
wire format, calendar, regional profiles and accounting are unchanged.

The baseline replay reproduced the 10 % regression on the current
engine. Mean normalized age was 1.599 for freshness and 1.452 for
rotation (paired difference +0.147, 95 % t interval [0.082, 0.213],
50 seeds). At 1 % it was 8.083 and 10.170 (−2.088, [−3.299, −0.877],
60 seeds). These were the 16-Client, 24-hour, two-class periodic cases
with the LEGACY SF policy. The 1 % and 10 % budgets are model settings.

| MODEL policy | Duty budget | Paired seeds | Mean normalized age | Difference from rotation (95 % t) | Difference from freshness (95 % t) |
|---|---|---:|---:|---:|---:|
| Squared-age ratio | Unconstrained | 10 | 0.753 | −0.159 [−0.193, −0.124] | 0 [0, 0] |
| Squared-age ratio | 10 % | 50 | 1.483 | +0.031 [−0.027, 0.089] | −0.116 [−0.169, −0.064] |
| Squared-age ratio | 1 % | 60 | 7.795 | −2.376 [−3.603, −1.148] | −0.288 [−0.485, −0.091] |
| Linear-age ratio | Unconstrained | 20 | 0.748 | −0.134 [−0.167, −0.100] | 0 [0, 0] |
| Linear-age ratio | 10 % | 60 | 1.879 | +0.438 [0.356, 0.521] | +0.289 [0.236, 0.343] |
| Linear-age ratio | 1 % | 60 | 7.941 | −1.833 [−2.881, −0.786] | +0.027 [−0.090, 0.145] |

The squared-age ratio improved on freshness in both duty scenarios.
It sent 147.6 frames/h at 10 %, against 143.3 for freshness and 168.6
for rotation. Its fast- and slow-class normalized ages were 4.192 and
0.770, compared with 4.175 and 0.737 for rotation. The linear-age rule
sent 130.9 frames/h at 10 %, with Requests in 72.7 % of its sent frames
against 59.7 % for the squared-age ratio on the same seeds. It delivered
a larger fraction of generated samples (0.603 against 0.554) and both
classes had higher age. Both hypotheses failed their full promotion
criterion. Both policies stay opt-in. Physical results are NOT MEASURED.

The [first plan](../../tools/experiments/configs/iteration_064_duty_ratio.md)
used seeds starting at 1000. The
[second plan](../../tools/experiments/configs/iteration_064_duty_linear.md)
started at 1060. The logs contain the seed lists, stopping reason,
contrasts and full metric families.
[Baseline](../../logs/test/iteration-064-duty-baseline.log) ·
[Squared-age ratio](../../logs/test/iteration-064-duty-ratio.log) ·
[Linear-age ratio](../../logs/test/iteration-064-duty-linear.log) ·
[Squared-age traces](../../logs/test/iteration-064-duty-ratio-trace.log) ·
[Linear-age traces](../../logs/test/iteration-064-duty-linear-trace.log)

## Idle Request boost (iteration 066)

H20 tested an eight-turn exemption after a validated boosted Request with
SNR at or above the ADR-081 margin. In 1,160 MODEL runs across six
scenarios, all 12 contrasts against the matching selector met the
preregistered MODEL criteria. Mean reserved Request time fell by 5.78 to
69.14 s per measured hour. The largest upper bound of the paired 95 % t
intervals was −5.19 s/h. Mean group size rose by 0.012 to 0.561 positions
per Beacon. Across the matched contrasts, the largest upper bound for
relative normalized-age loss was +0.0053 %, and the smallest lower bound
for relative delivery-ratio change was −0.0377 %. Both bounds use the
matching baseline mean as the denominator.

The candidate passed the ERR-102 join checks. An initial fade check sent
no new report after the uplink faded and failed its second-delivery
assertion. A separate check that retained the same queued report through
the fade delivered it at SF10 within 13 aired turns, against a bound of
16 turns. In the 400-frame native soak, the candidate passed 15 of 16
seed and ADR-rule runs.
Two of the 22 SF9-floor Clients in seed 42 with MARGIN_KALMAN had no
first delivery by frame 400. Both had delivered by frame 240 in the
matching run with ordinary Request boosting. All 2,048 Client runs
delivered on the branch with ordinary boosting. The MODEL plan used
LEGACY ADR. The preregistered host gate rejects the exemption. Physical
results are NOT MEASURED.

[Preregistration](../../tools/experiments/configs/iteration_066_idle_boost.md) ·
[All paired statistics](../../logs/test/iteration-066-turns-model-results.log) ·
[MODEL gate](../../logs/test/iteration-066-turns-model-gate.log) ·
[Initial fade check](../../logs/test/iteration-066-turns-candidate-focused.log) ·
[Queued fade check](../../logs/test/iteration-066-turns-candidate-queue.log) ·
[Full branch soak](../../logs/test/iteration-066-turns-confirmed-long.log) ·
[Candidate soak](../../logs/test/iteration-066-turns-candidate-soak-summary.log) ·
[Seed 42 failure](../../logs/test/iteration-066-turns-candidate-seed-42.log) ·
[Full candidate replay](../../logs/test/iteration-066-turns-candidate-soak-resume.log)

## Signed feedback candidates

The H19 MODEL plan compared early cumulative feedback termination and
compact signed bitmaps with rotation, freshness and contention
baselines. It ran 3,500 matched-seed runs across 15 expanded scenarios
with 16 or 128 Clients, 24 h runs, 20 % warm-up, and seed batches
starting at 1000. The evaluated engine is `f2d8728ce17112142e1fbbd06eda33b6991d73e5`.
Its manifest identifies the engine hash, configuration hash, policies,
seeds and precision stops. Early termination reduced age in binding
duty scenarios but missed the delivery and deadline gates under
control loss. Compact feedback retained cumulative receipts and
missed the joint age gate. Neither changes the firmware calendar.
[Preregistered plan and source](https://github.com/gedxxe/Adaptive-LoRa/tree/b909588f455291fcffa1a3e234d9191b112d1f42/tools/experiments) ·
[Manifest](../../logs/test/iteration-066-control-experiments/manifest.json) ·
[Raw run summaries](../../logs/test/iteration-066-control-experiments/runs.csv.gz) ·
[Paired statistics](../../logs/test/iteration-066-control-experiments/stats.csv.gz) ·
[Hashes](../../logs/test/iteration-066-control-experiments/SHA256SUMS.txt)
· [Iteration 068 MODEL duty-limited operating modes](DUTY_LIMITED_MODE.md)

## Next steps

- Bench comparison of both rules with the same Clients and reporting mix
  (BACKLOG). Until then the freshness rule stays off.
- Control-plane airtime: four signed bitmaps are 62–65 % of the
  Gateway's worst-case frame airtime. Ending the feedback once every granted Client is
  acknowledged would change the Client calendar and needs a versioned
  agreement and an ADR.
- A Client-side demand hint, such as the number of superseded samples in
  the Request, would make demand observable under saturation. It is a
  wire change.
- The SF10 Request boost of ADR-070 treats a Client that is silent
  because it has no sample like a Client that cannot be heard, and gives
  it a costlier Request slot.
