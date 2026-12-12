# Iteration 066 idle Request boost preregistration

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
