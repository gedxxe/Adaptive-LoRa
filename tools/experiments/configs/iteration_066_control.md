# Iteration 066 control airtime preregistration

Evidence class MODEL. The primary question is whether reducing signed
feedback airtime improves scheduled delivery under a binding Gateway
budget. Both candidates use the production freshness selector, unchanged
15 s Beacon lattice, PHY, retry-slot starts, full feedback windows and
worst-case per-frame reservations. Both retain full P-256 signatures,
accepted and retry masks, authenticated boot IDs for each accepted
position, and session, frame and round checks. This is a comparison of
two independent changes against the same scheduled reference.

- `FR_ACK_EARLY`: send the cumulative bitmap through the first round in
  which the Gateway has accepted every active Grant entry. Stop only
  after that bitmap finishes transmitting. An incomplete launch does
  not terminate feedback. A Client that misses a bitmap listens in
  later scheduled windows until confirmed or until the advertised frame
  ends. Silence grants no retry and proves no delivery. A Client with no
  success receipt uses the normal unresolved-delivery path. The link
  cannot resend autonomously. An application with record-level deduplication
  can retry in a future turn. The engine's existing latest-value model
  retains unresolved pending samples and counts distinct Gateway
  acceptance once by serial, so this recovery is represented by later
  DATA and feedback. No extra airtime is credited for any new receipt.
- `FR_ACK_COMPACT`: send all four cumulative bitmaps. Carry the two
  masks and count unchanged, then carry 32-bit boot IDs only for set
  accepted bits, in ascending roster order with implied zeroes elsewhere.
  The signed body still binds every represented value. A receiver must
  require the exact length implied by the mask, reject invalid masks,
  and match its boot ID. The radio may finish early, but retry starts
  and feedback deadlines use the original maximum-length slots. Clients
  skip a retry when feedback is lost and can consume later cumulative
  feedback as before. The packet size is 95 + 4 × popcount(accepted)
  bytes. No implementation or simulation may reduce the signature or
  release the original worst-case reservation during a frame.

Replay `FIXED_LINK` rotation, freshness and adapted ALOHA, matching the
scheduling evaluation's periodic two-class mix, 32 B payload and mixed
links. Include the exact 128-Client `ID_920_923` case. The comparison
grid uses 16 and 128 Clients at 1 % and 10 % model duty, with both
default channel loss and 10 % extra independent control loss. Also
include the same two populations and losses under `ID_920_923`.
Each run is 24 h with 20 % warm-up. Run paired seeds starting at 1000,
with 10 per batch until the 95 % paired t half-width of every configured
primary comparison against freshness is at most 5 % of its mean or 60
seeds are complete. Bootstrap uses 1,000 draws with seed 59001.
The same runs reproduce the baseline and evaluate both candidates.
The ALOHA comparison is contextual, since it has no delivery receipt.

Primary metric is mean normalized Gateway age. Secondary metrics are
distinct delivery fraction, deadline miss fraction, frames per hour
(sent and deferred), Gateway TX seconds per hour, maximum Client TX
seconds per hour, and retry airtime share. Also report the fraction of
Gateway-accepted granted transactions without a Client success receipt
at frame end, measured using post-warm-up grants for scheduled policies.
This diagnostic counts a Client that never gets a success receipt even
when the Gateway already delivered its sample. Track emitted bitmap
count and airtime. Report the framework paired t and bootstrap
intervals, effect sizes, signed-rank results and Holm-adjusted results
for all declared metrics; summarize key contrasts in the research page.

For promotion, a candidate must have a paired 95 % t upper bound below
zero for normalized age versus freshness at both model budgets and
both populations with default loss. Every added-loss case must exclude
an age penalty larger than 5 % of freshness's mean. Every case must
exclude a loss larger than one percentage point for delivery fraction
and an increase larger than one percentage point for deadline misses.
A candidate must preserve authenticated success, retry authorization,
same-frame cumulative recovery opportunities and record-level duplicate
suppression. Report any increase in missing success receipts. An
early terminal bitmap can lose same-frame recovery even if the next
turn recovers the record; that violates the delivery-semantics gate.
Promotion also requires a versioned agreement, a recovery path, a
measured retune budget and an ADR. RF retune is NOT MEASURED here.
A model benefit alone leaves the candidate as a research result.
