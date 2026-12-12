# Iteration 068 duty-limited access preregistration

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

## Candidate rules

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

## Hypotheses and decision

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
