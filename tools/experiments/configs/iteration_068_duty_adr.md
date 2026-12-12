# Iteration 068 adaptive calendar revision preregistration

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
