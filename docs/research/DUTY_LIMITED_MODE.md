# Duty-limited operating mode

Iteration 068, based on `9d0af32`. Evidence class MODEL. Rate limits of 1 % and 10 % are
synthetic budgets of 36 and 360 s per rolling hour, applied to each
role. Physical timing, retune cost, receiver sensitivity and RF
acceptance are NOT MEASURED.

## Design

The initial comparison uses a two-class 60 s / 900 s periodic workload
with a 20 % fast-class draw, 32 B samples, 24 h trials, 20 % warm-up,
deadlines of twice the reporting period, and matched 16- and
128-Client registries. Added loss is a 0.10
independent draw on each eligible downlink control reception. Rotation,
freshness and ALOHA use FIXED_LINK. The scheduled baselines keep the
full production calendar, admission and retry path. ALOHA uses the
largest modeled link SF and has no downlink. Its transmissions spend
each Client's budget. The constrained modes retain the existing
control SF and use the full scheduled freshness path when the Gateway
budget cannot bind. [First preregistration](../../tools/experiments/configs/iteration_068_duty.md)

| MODEL policy | Gateway rule | Client rule |
| --- | --- | --- |
| Contention window | Sign a 118 B opening, listen for four scheduled acquisition Requests, receive random DATA launches at one SF, then sign a 182 B closing receipt. Minimum epoch is 180 s at 1 % and 60 s at 10 %. | Confirm the current session with a live challenge, then attempt the newest pending record at a uniform time in each authenticated window. |
| Fixed calendar | Sign one 182 B checkpoint carrying the preceding receipt and the next calendar. Listen for four acquisition Requests and one exclusive DATA slot per registry position. Minimum epoch is 120 s at 1 % and 45 s at 10 %. Round up to fit the guarded calendar. | After confirmation, transmit once in the provisioned position's slot using its fixed link SF. Position order gives the Gateway one SF to receive at a time. |
| Adaptive calendar | Extend the checkpoint to 214 B with a two-bit SF per position. Reserve one SF10 intent Request and a worst-case SF10 DATA slot per position. Review successful DATA and authenticated Requests with production ADR and expire trials in position opportunities. | Freeze a pending record when sending intent. Include the latest verified ACK receipt in that authenticated Request. Transmit the frozen record at the checkpoint SF in the position's DATA slot. |

The Gateway reserves its complete control airtime at epoch start. Every
packet also passes the production airtime accountant for its role.
Calendar start times include the modeled signing, launch and receive
guards. At one completed opening per epoch, every confirmed position
receives an opportunity each epoch. A position's acquisition Request
slot returns within ceil(N/4) completed openings. The Gateway advances
that cursor only on a completed opening. An unconfirmed Client also
backs off requests up to 16 lattice periods. Packet loss, deferral and
reset can extend wall-clock recovery. The fixed and adaptive calendars
charge the entire checkpoint to Beacon, including its piggybacked ACK.

## Security and delivery

The proposed signed transcript binds network, credential generation,
mode and schedule revision, Gateway session and epoch, lattice position,
the calendar and the preceding receipt. The Client checks the persisted
session floor, the predicted lattice and the live echo of its fresh
challenge before transmitting DATA in a new session. The Gateway
authenticates acquisition and intent using each Client's Request key.
It verifies DATA with a per-Client session key and unique transport
nonces. A registry position can mark only its own DATA receipt through
authenticated, accepted DATA. A captured old checkpoint cannot confirm
a new challenge or acknowledge a current attempt. A valid opening
recorded within the lattice tolerance can still prompt acquisition
traffic. Client accounting and acquisition backoff bound that traffic.
A compromised Client can waste its own opportunities or interfere
with the channel. A compromised Gateway key, RF jamming, traffic
metadata and credential rollback remain threats. The model handles loss
and restart timing and represents the cryptographic exchange as an
authenticated event. [Threat model](../en/THREAT_MODEL.md)

ACKs match session, epoch, position and an actual local transmission.
A missed ACK leaves the record pending, and a newer sample can
supersede it. Each retry carries the same encrypted application record
identity and uses the new epoch's transport identity. The Gateway
acknowledges an accepted repeat and does not deliver it again. The
model implements this with a per-position record serial high-water
mark, valid for its newest-only ordered source. Durable application
delivery would require an idempotent store keyed by Client and record
identity. A checkpoint ACK represents application acceptance. As in
wire v7, durable persistence is a separate stage. The DATA model charges
6 B for the record identity. [Delivery semantics](../en/SCHEDULED_LINK.md#delivery-semantics)

A fixed lease cannot carry out adaptive SF trials. The adaptive lease
runs the production policy with observed or absent Request SNR and
decoded DATA SNR. A missing DATA counts against a Client only when a
valid intent arrived. An intent lost at the Gateway can still be
followed by accepted DATA at the signed SF. The next signed checkpoint
announces the trial decision, and an echoed ACK receipt confirms a
delivery on a trial. Holding the maximum slot size makes a trial or
rollback independent of the following Client's start time. The
adaptive lease changes the observation timing and has one DATA
attempt per epoch. The scheduled policy has same-frame retry rounds.
[Adaptive revision preregistration](../../tools/experiments/configs/iteration_068_duty_adr.md)

## Initial results

The initial experiment stopped after 2,700 runs. Cells use the
consecutive seeds beginning at 1000 and stop at the paired precision
target or at 60 seeds. The plan was committed at `4dcd59d` before
execution. Means below have 95 % Student t intervals. The
paired gate compares each candidate to freshness and to two times
ALOHA on the same seeds. The full archives preserve delivered counts,
deadline misses, worst-Client mean normalized age, accepted duplicate
receptions, airtime, t and bootstrap intervals, effect sizes, signed
rank, Holm-adjusted p-values and seed-level wins. Duplicate receptions
in these tables correspond to ACKable repeats suppressed before
application delivery. The summary logs label the unbounded cells
`0%`, the sentinel for an absent modeled duty limit.
[Manifest](../../logs/test/iteration-068-duty-initial/manifest.json) ·
[Raw runs](../../logs/test/iteration-068-duty-initial/runs.csv.gz) ·
[Metric intervals](../../logs/test/iteration-068-duty-initial/aggregate.csv.gz) ·
[Paired contrasts](../../logs/test/iteration-068-duty-initial/stats.csv.gz) ·
[Hashes](../../logs/test/iteration-068-duty-initial/SHA256SUMS.txt) ·
[Two-times age gate](../../logs/test/iteration-068-duty-initial-summary.log)

| MODEL budget | Clients | Added loss | Seeds | Rotation | Freshness | ALOHA | Window | Fixed calendar |
| --- | ---: | ---: | ---: | --- | --- | --- | --- | --- |
| Unbounded | 16 | 0 | 20 | 0.84 [0.77, 0.90] | 0.69 [0.64, 0.73] | 1.10 [1.08, 1.13] | 0.69 [0.64, 0.73] | 0.69 [0.64, 0.73] |
| Unbounded | 16 | 0.1 | 30 | 1.05 [0.97, 1.13] | 0.79 [0.74, 0.84] | 1.11 [1.09, 1.13] | 0.79 [0.74, 0.84] | 0.79 [0.74, 0.84] |
| Unbounded | 128 | 0 | 30 | 3.05 [2.87, 3.23] | 2.18 [2.05, 2.31] | 2.49 [2.38, 2.60] | 2.18 [2.05, 2.31] | 2.18 [2.05, 2.31] |
| Unbounded | 128 | 0.1 | 30 | 4.33 [4.09, 4.57] | 3.15 [2.98, 3.31] | 2.49 [2.38, 2.60] | 3.15 [2.98, 3.31] | 3.15 [2.98, 3.31] |
| 1% | 16 | 0 | 60 | 9.41 [8.47, 10.35] | 8.06 [7.37, 8.75] | 1.33 [1.28, 1.38] | 1.01 [0.96, 1.06] | 0.80 [0.77, 0.83] |
| 1% | 16 | 0.1 | 60 | 12.13 [11.03, 13.24] | 9.37 [8.54, 10.21] | 1.33 [1.28, 1.38] | 1.10 [1.04, 1.16] | 0.86 [0.82, 0.89] |
| 1% | 128 | 0 | 50 | 58.73 [56.08, 61.38] | 53.07 [50.77, 55.36] | 2.34 [2.28, 2.40] | 2.34 [2.10, 2.59] | 0.96 [0.88, 1.05] |
| 1% | 128 | 0.1 | 50 | 76.69 [73.34, 80.03] | 70.37 [67.11, 73.62] | 2.34 [2.28, 2.40] | 3.18 [2.73, 3.63] | 1.18 [1.06, 1.31] |
| 10% | 16 | 0 | 60 | 1.45 [1.26, 1.64] | 1.56 [1.34, 1.78] | 1.11 [1.10, 1.12] | 0.68 [0.66, 0.70] | 0.61 [0.60, 0.62] |
| 10% | 16 | 0.1 | 60 | 1.62 [1.43, 1.81] | 1.51 [1.31, 1.70] | 1.11 [1.10, 1.12] | 0.71 [0.69, 0.74] | 0.63 [0.62, 0.65] |
| 10% | 128 | 0 | 60 | 7.26 [6.98, 7.54] | 6.19 [5.98, 6.40] | 2.50 [2.42, 2.58] | 7.22 [6.73, 7.71] | 0.75 [0.72, 0.78] |
| 10% | 128 | 0.1 | 30 | 9.52 [8.96, 10.08] | 7.47 [7.08, 7.86] | 2.49 [2.38, 2.60] | 5.17 [4.75, 5.59] | 0.89 [0.79, 0.99] |

For 1,440 common baseline rows matched to iteration 066 by scenario,
policy and seed, Gateway airtime matches exactly. Normalized age
differs in 200 rows, with maximum absolute difference 0.048. The
aggregate seed counts can also differ due to the two plans' precision
stops. Current values at 128 Clients, default loss and 1 % agree at
two decimals with the prior 58.73, 53.07 and 2.34. The 16-Client,
default-loss 10 % regression also reproduces, with freshness at 1.56
and rotation at 1.45. [Iteration 066 archive](../../logs/test/iteration-066-control-experiments/runs.csv.gz)

At 128 Clients and 1 % with default loss, freshness sends 8.91
frames/h. The fixed calendar sends 30 checkpoints/h and serves every
confirmed position on each. Fixed calendar age is 0.96 and the paired
difference from two times ALOHA is −3.71 [−3.84, −3.59]. Added control
loss increases it to 1.18. All eight binding cells pass the fixed
calendar's numerical gates. The unbounded cases give the same results
as freshness. Its fixed SF assignments leave the ADR gate unmet.

At 128 Clients and 10 % with default loss, the contention window misses
the two-times-ALOHA age gate by +2.22 [1.84, 2.59]. It also misses the
age and worst-Client gates against freshness. DATA reception falls to
4.5 % at 60 windows/h, against 54.2 % at 20 windows/h with 1 % duty.
At 10 % the mean Client sends 29.44 s/h of retries, more than twice
its first-attempt airtime. Added control loss cuts the number that
can transmit in a window and reception rises to 7.2 %. The age gate
still fails, with upper bound +0.44. High attempt density and retry
load are consistent with the overlap and capture rules. The model
does not include cross-SF interference or external interferers in
this comparison.

### Role airtime

Components are in s/h. Gateway tuples are Beacon, Grant and feedback.
Client tuples are the per-Client means for Request, first DATA and
retry DATA. Values below 0.005 s/h round to zero. ALOHA spends its
Client airtime on first DATA. The raw runs and metric intervals
include startup Requests and maximum per-Client airtime. Startup
Requests occur mainly in warm-up for the initial policies.

| MODEL budget % | Clients | Added loss | Policy | Gateway B / G / F | Client R / DATA / retry |
| ---: | ---: | ---: | --- | --- | --- |
| 1 | 16 | 0 | ROTATION | 6.62 / 6.15 / 20.49 | 0.48 / 0.29 / 0.01 |
| 1 | 16 | 0 | FRESHNESS | 6.31 / 6.28 / 20.45 | 0.62 / 0.32 / 0.01 |
| 1 | 16 | 0 | ALOHA | 0.00 / 0.00 / 0.00 | 0.00 / 8.66 / 0.00 |
| 1 | 16 | 0 | DUTY_WINDOW | 12.72 / 0.00 / 18.45 | 0.00 / 5.60 / 0.35 |
| 1 | 16 | 0 | DUTY_CALENDAR | 27.68 / 0.00 / 0.00 | 0.00 / 2.71 / 0.22 |
| 1 | 16 | 0.1 | ROTATION | 6.73 / 6.10 / 20.45 | 0.52 / 0.23 / 0.01 |
| 1 | 16 | 0.1 | FRESHNESS | 6.31 / 6.27 / 20.45 | 0.62 / 0.27 / 0.01 |
| 1 | 16 | 0.1 | ALOHA | 0.00 / 0.00 / 0.00 | 0.00 / 8.66 / 0.00 |
| 1 | 16 | 0.1 | DUTY_WINDOW | 12.72 / 0.00 / 18.45 | 0.00 / 5.32 / 0.65 |
| 1 | 16 | 0.1 | DUTY_CALENDAR | 27.68 / 0.00 / 0.00 | 0.00 / 2.56 / 0.34 |
| 1 | 128 | 0 | ROTATION | 6.08 / 6.28 / 20.71 | 0.07 / 0.04 / 0.00 |
| 1 | 128 | 0 | FRESHNESS | 5.75 / 6.38 / 20.47 | 0.07 / 0.04 / 0.00 |
| 1 | 128 | 0 | ALOHA | 0.00 / 0.00 / 0.00 | 0.00 / 9.79 / 0.00 |
| 1 | 128 | 0 | DUTY_WINDOW | 12.72 / 0.00 / 18.45 | 0.00 / 6.36 / 2.43 |
| 1 | 128 | 0 | DUTY_CALENDAR | 27.68 / 0.00 / 0.00 | 0.00 / 2.79 / 0.20 |
| 1 | 128 | 0.1 | ROTATION | 6.17 / 6.25 / 20.59 | 0.06 / 0.03 / 0.00 |
| 1 | 128 | 0.1 | FRESHNESS | 5.85 / 6.38 / 20.47 | 0.07 / 0.04 / 0.00 |
| 1 | 128 | 0.1 | ALOHA | 0.00 / 0.00 / 0.00 | 0.00 / 9.79 / 0.00 |
| 1 | 128 | 0.1 | DUTY_WINDOW | 12.72 / 0.00 / 18.45 | 0.00 / 5.98 / 2.68 |
| 1 | 128 | 0.1 | DUTY_CALENDAR | 27.68 / 0.00 / 0.00 | 0.00 / 2.61 / 0.30 |
| 10 | 16 | 0 | ROTATION | 105.06 / 55.95 / 188.93 | 3.90 / 1.81 / 0.06 |
| 10 | 16 | 0 | FRESHNESS | 90.64 / 60.21 / 199.90 | 5.00 / 2.08 / 0.07 |
| 10 | 16 | 0 | ALOHA | 0.00 / 0.00 / 0.00 | 0.00 / 11.38 / 0.00 |
| 10 | 16 | 0 | DUTY_WINDOW | 38.15 / 0.00 / 55.36 | 0.00 / 10.17 / 0.75 |
| 10 | 16 | 0 | DUTY_CALENDAR | 73.81 / 0.00 / 0.00 | 0.00 / 4.42 / 0.30 |
| 10 | 16 | 0.1 | ROTATION | 103.68 / 55.56 / 190.32 | 4.55 / 1.60 / 0.05 |
| 10 | 16 | 0.1 | FRESHNESS | 94.14 / 58.67 / 197.34 | 5.19 / 1.80 / 0.06 |
| 10 | 16 | 0.1 | ALOHA | 0.00 / 0.00 / 0.00 | 0.00 / 11.38 / 0.00 |
| 10 | 16 | 0.1 | DUTY_WINDOW | 38.15 / 0.00 / 55.36 | 0.00 / 9.54 / 1.15 |
| 10 | 16 | 0.1 | DUTY_CALENDAR | 73.81 / 0.00 / 0.00 | 0.00 / 4.18 / 0.44 |
| 10 | 128 | 0 | ROTATION | 65.06 / 67.28 / 222.06 | 0.71 / 0.43 / 0.02 |
| 10 | 128 | 0 | FRESHNESS | 62.80 / 69.66 / 222.44 | 0.79 / 0.47 / 0.02 |
| 10 | 128 | 0 | ALOHA | 0.00 / 0.00 / 0.00 | 0.00 / 13.42 / 0.00 |
| 10 | 128 | 0 | DUTY_WINDOW | 38.15 / 0.00 / 55.36 | 0.00 / 12.01 / 29.44 |
| 10 | 128 | 0 | DUTY_CALENDAR | 44.26 / 0.00 / 0.00 | 0.00 / 3.86 / 0.23 |
| 10 | 128 | 0.1 | ROTATION | 66.72 / 66.68 / 221.00 | 0.73 / 0.35 / 0.01 |
| 10 | 128 | 0.1 | FRESHNESS | 63.55 / 68.88 / 222.34 | 0.80 / 0.38 / 0.01 |
| 10 | 128 | 0.1 | ALOHA | 0.00 / 0.00 / 0.00 | 0.00 / 13.44 / 0.00 |
| 10 | 128 | 0.1 | DUTY_WINDOW | 38.15 / 0.00 / 55.36 | 0.00 / 11.30 / 23.88 |
| 10 | 128 | 0.1 | DUTY_CALENDAR | 44.26 / 0.00 / 0.00 | 0.00 / 3.60 / 0.36 |

## Adaptive revision results

The revision stopped after 3,300 runs. Each cell uses paired seeds
beginning at 1060. Its plan was committed at `d1eabe6` before
execution. Rotation, freshness and the adaptive lease use
LEGACY. ALOHA and the fixed calendar use FIXED_LINK. The fixed calendar
comparison includes the cost of using a fixed assignment in place of
adaptive trials. [Manifest](../../logs/test/iteration-068-duty-adaptive/manifest.json) ·
[Raw runs](../../logs/test/iteration-068-duty-adaptive/runs.csv.gz) ·
[Metric intervals](../../logs/test/iteration-068-duty-adaptive/aggregate.csv.gz) ·
[Paired contrasts](../../logs/test/iteration-068-duty-adaptive/stats.csv.gz) ·
[Hashes](../../logs/test/iteration-068-duty-adaptive/SHA256SUMS.txt) ·
[Two-times age gate](../../logs/test/iteration-068-duty-adaptive-summary.log)

| MODEL budget | Clients | Added loss | Seeds | Rotation | Freshness | ALOHA | Fixed calendar | Adaptive calendar |
| --- | ---: | ---: | ---: | --- | --- | --- | --- | --- |
| Unbounded | 16 | 0 | 50 | 0.92 [0.86, 0.98] | 0.74 [0.70, 0.78] | 1.10 [1.09, 1.11] | 0.70 [0.67, 0.74] | 0.74 [0.70, 0.78] |
| Unbounded | 16 | 0.1 | 60 | 1.23 [1.14, 1.33] | 0.91 [0.85, 0.97] | 1.10 [1.09, 1.11] | 0.77 [0.73, 0.81] | 0.91 [0.85, 0.97] |
| Unbounded | 128 | 0 | 40 | 3.29 [3.14, 3.43] | 2.37 [2.27, 2.48] | 2.52 [2.43, 2.61] | 2.23 [2.13, 2.33] | 2.37 [2.27, 2.48] |
| Unbounded | 128 | 0.1 | 30 | 5.67 [5.37, 5.96] | 4.40 [4.18, 4.62] | 2.50 [2.39, 2.61] | 3.18 [3.03, 3.34] | 4.40 [4.18, 4.62] |
| 1% | 16 | 0 | 60 | 9.77 [8.10, 11.45] | 7.91 [7.10, 8.73] | 1.30 [1.25, 1.36] | 0.78 [0.75, 0.82] | 0.84 [0.80, 0.88] |
| 1% | 16 | 0.1 | 60 | 13.71 [11.59, 15.84] | 9.68 [8.49, 10.86] | 1.30 [1.25, 1.36] | 0.84 [0.80, 0.88] | 0.86 [0.82, 0.90] |
| 1% | 128 | 0 | 60 | 61.47 [58.54, 64.41] | 57.14 [54.30, 59.98] | 2.33 [2.27, 2.39] | 1.16 [0.96, 1.36] | 3.42 [2.77, 4.08] |
| 1% | 128 | 0.1 | 60 | 79.36 [75.95, 82.77] | 71.00 [67.60, 74.40] | 2.33 [2.27, 2.39] | 1.44 [1.21, 1.67] | 5.32 [4.50, 6.14] |
| 10% | 16 | 0 | 60 | 1.44 [1.27, 1.61] | 1.59 [1.40, 1.78] | 1.10 [1.09, 1.11] | 0.61 [0.60, 0.62] | 0.61 [0.60, 0.62] |
| 10% | 16 | 0.1 | 60 | 1.70 [1.52, 1.88] | 1.59 [1.42, 1.77] | 1.10 [1.09, 1.11] | 0.63 [0.62, 0.64] | 0.63 [0.62, 0.65] |
| 10% | 128 | 0 | 60 | 7.70 [7.35, 8.05] | 6.27 [6.03, 6.51] | 2.48 [2.40, 2.56] | 0.73 [0.71, 0.76] | 3.42 [2.77, 4.08] |
| 10% | 128 | 0.1 | 60 | 11.36 [10.82, 11.90] | 8.16 [7.84, 8.48] | 2.48 [2.40, 2.56] | 0.82 [0.78, 0.86] | 5.32 [4.50, 6.14] |

The adaptive calendar equals LEGACY freshness in all four unbounded
cases. At 128 Clients and 10 %, its worst-Client normalized age exceeds
freshness by +159.97 [96.17, 223.78] with default loss and by +214.48
[141.48, 287.48] with added control loss. With added loss, it also
misses the two-times-ALOHA age gate at 1 % by +0.65 [−0.16, 1.47]
and at 10 % by +0.35 [−0.47, 1.17]. Distinct delivery is higher and
deadline misses are lower than freshness in the eight binding cells.
At 128 Clients with added loss, the revision delivers 13,060 distinct
records on average and the deadline miss ratio is 0.654 at either
budget. At 1 % the fixed calendar delivers 20,241 and misses 0.467
of its deadlines. At 10 % it delivers 27,822 and misses 0.269.

The adaptive 128-Client epoch grows to 270 s at both budgets. It sends
13.33 checkpoints/h and uses 14.21 Gateway s/h. The fixed calendar sends
30.00 at 1 % and 47.97 at 10 %, with 27.68 and 44.26 Gateway s/h. A
confirmed position's opportunity moves from 120 s or 75 s to 270 s.
An acquisition turn can take 32 epochs, or 2.4 h, between opportunities
with uninterrupted checkpoint launches. A lost opening or challenge
echo can delay the next successful attempt by another acquisition sweep.
Observed DATA PDR is 0.971 with added loss, but 22 of 7,680 adaptive
Client runs never deliver in each 128-Client added-loss cell. All
fixed-calendar Client runs deliver in those cells. The added SF10
intent and worst-case DATA reservation account for the longer epoch.
Modeled Gateway airtime is below either budget, so more
Gateway budget alone leaves the full calendar and its acquisition
span unchanged. [Startup and airtime diagnostics](../../logs/test/iteration-068-duty-adaptive-diagnosis.log)

| MODEL budget % | Clients | Added loss | Adaptive checkpoint s/h | Mean Client Request / DATA / retry s/h |
| ---: | ---: | ---: | ---: | --- |
| 1 | 16 | 0 | 31.98 | 6.25 / 3.26 / 0.20 |
| 1 | 16 | 0.1 | 31.98 | 6.19 / 3.17 / 0.34 |
| 1 | 128 | 0 | 14.21 | 4.35 / 2.34 / 0.09 |
| 1 | 128 | 0.1 | 14.21 | 4.28 / 2.17 / 0.16 |
| 10 | 16 | 0 | 85.28 | 10.33 / 5.66 / 0.26 |
| 10 | 16 | 0.1 | 85.28 | 10.06 / 5.43 / 0.42 |
| 10 | 128 | 0 | 14.21 | 4.35 / 2.34 / 0.09 |
| 10 | 128 | 0.1 | 14.21 | 4.28 / 2.17 / 0.16 |

## Decision

Retain the scheduled firmware mode. The fixed calendar is the
MODEL benchmark for a lower-cost scheduled control plane. It clears the
numerical gates and lacks receipt-driven ADR. The adaptive revision
preserves the production ADR policy calls with a different observation
calendar and misses the age and worst-Client gates. Neither advances
to a wire-change ADR. The next model work should reduce the SF10 intent
calendar and acquisition sweep while keeping fresh challenge proof and
signed per-position SF decisions.

Any future implementation needs mutually provisioned versioned
agreement with explicit scheduled-mode recovery. It needs a persisted
session floor, fresh challenge confirmation after Client or Gateway
reset, distinct security domains for the lease and the scheduled mode,
bounded authentication and record queues, and accountant admission on
every SET_TX. The board would need a measured signing, verification,
retune and receive-to-transmit budget under the new maximum checkpoint
and Request/DATA schedule, including clock drift and recovery. Those
measurements are NOT MEASURED. M0–M2 physical acceptance stays in progress.

## Reproduce

Run the two plans on their manifest source commits. Keep their output
directories separate. Run the report tool on each completed directory
to archive per-run metrics. The MODEL smoke tests exercise ACK loss
and idempotence, role airtime totals, infeasible budgets, fixed and
adaptive fallback, weak-link SF changes, and reacquisition after a
Gateway restart.

```text
python -m tools.experiments.runner tools/experiments/configs/iteration_068_duty.json --out .pio/iteration-068-duty --jobs 8
python -m tools.experiments.runner tools/experiments/configs/iteration_068_duty_adr.json --out .pio/iteration-068-duty-adr --jobs 8
python -m tools.experiments.test_duty_lease .pio/iteration-068-duty-adr/build/lora_experiment.exe
```

The lease simulation is in `tools/experiments/engine/duty_lease.inc`.
The engine entry point, scenario and report headers add policy dispatch
and optional per-role telemetry. The Python config and runner validate
the added policies and archive their optional metrics. The
`duty_report.py` script derives the two-times age comparisons and
startup diagnostics from seed rows. Model tests reside under
`tools/experiments/`, and the existing engine test adds the expected
policy names. The scope is the host model, evidence and research
documentation. [Sweep exits](../../logs/test/iteration-068-duty-sweeps.log) ·
[Model tests](../../logs/test/iteration-068-duty-model-final.log)

## Verification

| Command | Exit | Result |
| --- | ---: | --- |
| `python -m unittest discover -s tools -p "test_*.py"` | 0 | 225 cases, with SciPy and matplotlib skipped. [Log](../../logs/test/iteration-068-duty-python-final.log) |
| `python tools/check_consistency.py` | 0 | 0 errors. [Log](../../logs/test/iteration-068-duty-consistency-final.log) |
| `python -m tools.experiments.claims --check` | 0 | Claim references verified. [Log](../../logs/test/iteration-068-duty-claims-final.log) |
| `pio test -e native -f test_experiments` | 0 | 3 passed. [Log](../../logs/test/iteration-068-duty-native.log) |
| `pio run -e heltec_wifi_lora_32_V3_secure` | 0 | Default firmware compiled. [Log](../../logs/test/iteration-068-duty-firmware.log) |
| `pio test -e native -v` | 0 | All 423 cases passed in the isolated default build directory. [Command and log](../../logs/test/iteration-068-duty-native-full.log) |
| `pio test -e native -v` with all three SF options | 0 | All 423 cases passed in the isolated SF build directory. [Flags and log](../../logs/test/iteration-068-duty-native-sf.log) |
| `python -m tools.experiments.test_duty_lease .pio/iteration-068-duty-adr/build/lora_experiment.exe` | 0 | 6 MODEL invariant tests passed. [Log](../../logs/test/iteration-068-duty-model-final.log) |

The MODEL engine used MinGW GCC 6.3.0. PlatformIO Core was 6.1.19.
The focused document tests passed 35 consistency and 5 research cases
with discovery from `tools`. The first focused invocation returned 1
because the import root was wrong. [Commands and exits](../../logs/test/iteration-068-duty-document-tests.log)

## Coordinator record text

- BUILD_MEMORY 068. The MODEL rerun reproduced the 128-Client 1 %
  scheduling weakness. The 2,700-run first plan found that a fixed
  calendar clears the numerical gates but lacks ADR. A 3,300-run
  adaptive revision added signed per-position SF and authenticated
  intent. At 128 Clients under added control loss it missed the
  two-times-ALOHA age ceiling at both budgets. At 10 % it also missed
  the worst-Client gate. No production changes. Physical acceptance
  NOT MEASURED.
- BACKLOG H19. Iteration 068 tested a signed contention window, a fixed
  checkpoint calendar and an adaptive calendar with authenticated
  intent. Keep H19 open. Reduce the SF10 intent reservation and
  challenge sweep while preserving confirmation and delivery semantics.
- ERR and ADR. No protocol error or wire decision is assigned. Retain
  ADR-075, ADR-076 and ADR-080. Failure to meet the candidate gates is
  recorded in the MODEL report.


## Follow-up experiment proposal

Iteration 070 compared three paired seeds at 1 % duty. The FRESHNESS
age contrast against ROTATION crossed zero. This does not establish a
scheduler advantage under the Gateway airtime cap. The lease runs
show that signed Beacon, Grant and feedback consume Gateway budget.
They combine authentication airtime with the schedule and cannot
identify the cost of signing and verification on the board.

Pre-register a factorial MODEL experiment with scheduler and control
airtime as separate factors. Compare ROTATION and FRESHNESS with the
same signed traffic, ACK policy, power, payload, registry, channel loss,
single-radio time-sharing and duty window. Keep legacy unacknowledged
ALOHA as a reference. Add an analytical contention baseline with
matched authenticated DATA, acknowledgements, retries and application
deduplication. Charge both roles for those transmissions. Model
authentication payload airtime separately from MCU time and report
the energy estimate only when TX, RX, idle and crypto inputs are
available. Run controlled hardware comparisons after B8 and B10.

Proposed primary hypothesis: with full control costs, FRESHNESS
reduces mean normalized age at 1 % duty for 128 Clients. Freeze
workloads, horizons, warm-up, scenario strata and paired seeds before
evaluation. Use a held-out seed set. Require the upper endpoint of a
two-sided paired 95 % interval for FRESHNESS minus ROTATION to be
below zero. Require zero starved Clients per seed and no increase in
the worst-Client service gap or recovery tail. Report p95 recovery
after restart, Jain fairness on per-Client service, unique deliveries,
and joules per unique delivered sample. Keep power usage, worst-Client
tails and uncertainty visible when the primary hypothesis fails.
### Iteration 073 paired 1 % duty comparison

The [preregistered plan](../../tools/experiments/configs/iteration_073_rotation_freshness.md)
was committed at `35baf53` before execution. Both precision checks
stopped at ten paired seeds, 1900–1909. This produced 40 runs at 128
Clients with the same workload, frame costs and Gateway restart.
The table reports averages across seeds, with FRESHNESS first.

| Additional control loss | Normalized mean age | Paired 95 % bootstrap interval, FRESHNESS minus ROTATION | Unique deliveries | Jain delivery fairness | Longest gap, mean of maxima |
|---:|---:|---:|---:|---:|---:|
| 0 % | 65.16 / 70.18 | −7.16 to −2.72 | 391.5 / 384.0 | 0.707 / 0.685 | 53,459 / 55,978 s |
| 10 % | 80.18 / 86.63 | −8.81 to −4.30 | 321.4 / 311.7 | 0.664 / 0.644 | 56,771 / 57,456 s |

The mean-age gate passed. The joint acceptance rule failed. In every
run, every Client had a gap of at least ten of its own sample periods,
including the edges of the measurement interval. Four primary pairs
and three stress pairs had a larger maximum gap with FRESHNESS. Mean
gap p95 increased by 2,906 s in the primary cell. Mean gap p99 increased
by 2,965 s under added control loss. Neither policy duplicated a
delivered sample. The observed maximum recovery per run averaged
3,664–3,666 s, depending on the cell, with identical values between
arms in each pair. The recovery statistic excludes unobserved recoveries.

Gateway airtime was about 31.3 s/h in all four cells. Signed feedback
accounted for about 19.39 s/h, or 62 % of Gateway airtime. The model
includes signed frame sizes. It provides no CPU or energy measurement,
and uses nominal packet airtime without the iteration 073 driver
reservation. The comparison supports a conditional age improvement
and identifies the control-plane cost. It does not support a
starvation-free service claim, deployment capacity, or an SOTA claim.
Test control-plane cost as a separate factor in the next study, with
matched security, acknowledgment semantics and duty. Preregister
both the fraction of Clients meeting their deadline and a worst-Client
gap bound before evaluating a candidate.

LoRaHART schedules concurrent channels on an SX1301 concentrator. Its
capacity is relevant for comparison only with that receive concurrency
made explicit. The LoRa implementation of DCCTA compares runs with and
without packet feedback. A single-SX1262 comparison should hold the
authentication, application ACK semantics, retry budget and duty limit
fixed before attributing a result to the selector. A claim for the
worst-served Client needs the measured gap and recovery distribution.
[LoRaHART](https://doi.org/10.4230/LIPIcs.ECRTS.2025.10) ·
[DCCTA LoRa evaluation](https://doi.org/10.1109/SIU66497.2025.11112205)

Evidence: [manifest](../../logs/test/iteration-073-model-manifest.json),
[paired statistics](../../logs/test/iteration-073-model-stats.csv),
[per-seed metrics](../../logs/test/iteration-073-model-runs.csv.gz).

### Iteration 076 population and restart validation

The [plan](../../tools/experiments/configs/iteration_076_duty_population.md)
was registered at `db50f04`. The MODEL completed 240 runs on ten paired
seeds for each of six populations and two phases. The steady scenario
excludes the first three hours and has no restarts. The restart
scenario includes a Gateway restart at hour 12. Its whole-window
metrics include downtime. Recovery is separately measured from that
restart to the first unique delivery at the Gateway. All restart runs
observed recovery. The mean recovery per cell was 3,665–3,680 s.

At 128 Clients, FRESHNESS versus ROTATION mean normalized AoI was
70.96 versus 77.31 in steady state and 82.11 versus 85.25 with restart.
All 128 Clients crossed the starvation threshold in both policies and
phases. At 32 Clients with restart, FRESHNESS reduced mean AoI but
worsened mean worst-client gap (32,294 versus 31,006 s) and Jain
delivery fairness (0.722 versus 0.739). The joint service criterion
failed. The experiment does not rank the firmware on physical uptime.

The summary averages each run's statistics. A client-gap row can be
empty when fewer than two deliveries were observed. The starvation
metric independently includes observation edges. See the summary for
Jain fairness, p95/p99 gaps, worst-client gaps, unique delivery,
duplicates and the count of observed recoveries in every cell.
[Summary](../../logs/test/iteration-076-model-summary.csv) ·
[Paired intervals](../../logs/test/iteration-076-model-stats.csv) ·
[Client gaps](../../logs/test/iteration-076-model-client-gaps.csv.gz) ·
[Manifest](../../logs/test/iteration-076-model-manifest.json)

### Iteration 077 eight-hour capacity bound

Under the `ID_920_923` model, eight disjoint one-hour windows allow a
Gateway at most 288 s of TX in eight hours. Assume every Client is
backlogged and the scheduler must reserve SF10 DATA and Request in
every roster. The 15 s calendar fits exactly one such Client at every
supported payload ceiling, including 1 B. The production Gateway sends
one Beacon, one Grant and four signed ACK bitmaps for each active
frame. In a successful trace where confirmation requires the final
bitmap, each completed exchange uses 3.426304 s of Gateway TX. From
a fresh start, at most 84 such exchanges fit even if every window's
allowance is usable. Completing all 128 takes 438.566912 s of TX.
This exceeds the deadline even before the boot hold, rolling buckets,
watchdog reservation and missed frames. For repeated sweeps the
airtime-only lower bound is 12.18 h per sweep on average. A hard
delivery deadline also needs explicit bounds on loss and outages.

The native replay calls the production Rotation and FRESHNESS selectors,
calendar and accountant. It uses one cold boot, nominal Gateway packet
completions, and assumes success for each rostered Client. It counts
distinct roster positions that reached the final feedback slot, including
no packets from a previous session. It exercises Gateway accounting
and selector coverage. It does not emulate transport loss, Client
airtime, crypto timing or durable application delivery.

| Fixed SF, 32 B ceiling | ROTATION | FRESHNESS |
|---|---:|---:|
| All SF7, time to cover 128 | 18,415.401 s | 18,417.288 s |
| All SF10, positions covered by eight hours | 63 / 128 | 63 / 128 |

The corrected general start-time check uses a reachable maximum roster
of three at 32 B. The conservative uniform planning cadence drops from
525 s to 420 s. The all-SF10 128-frame planning sweep is still
53,760 s before the cold-start wait. This correction changes admission
diagnostics and planning, with no change to runtime airtime limits or
packet exchange. The older ten-sample-period starvation metric is
independent of the eight-hour target. H19 stays open.

Run the recurring planning check from the repository root:

```sh
python tools/model_multiclient.py --profile ID_920_923 --registered 128 --sf 10 --payload-bytes 32 --max-service-s 28800
```

The check rejects the target. Use `--sf 7` for a positive control.
Check `boot_wait_s` separately for a cold start.
[Native replay](../../logs/test/iteration-077-focused.log)
