# Capacity options (iteration 066)

[Freshness scheduling](FRESHNESS_SCHEDULING.md) ·
[Schedule and wire v7](../en/SCHEDULED_LINK.md#schedule-timing) ·
[Threat model](../en/THREAT_MODEL.md) ·
[Backlog H2](../agents/BACKLOG.md#scaling-to-128-clients)

This is a MODEL comparison of the default rotation at a 32 B payload
ceiling. With 128 Clients in the balanced SF7–SF10 mix, the 30 s frame
cuts the poll sweep from 1,200 s to 510 s and the pooled 95th percentile
of Client confirmation gaps from 3,600 s to 1,530 s. Medium guards with
three bitmaps and two DATA attempts, still on a 15 s frame, cut those
values to 375 s and 1,125 s. The latter also produced a 61,125 s
observed confirmation gap. Current B2 timing bounds and B3 radio timing
are NOT MEASURED. The B2 backlog records two historical Gateway signature
samples near 122 ms and has no Client verification result. All timing
inputs for the options are placeholders.

## Method

Run `python tools/secure_rotation_model.py --capacity --seed 42 --frames 5760`.
The saved run uses GCC 6.3.0. Random distributions and shuffling depend
on the C++ standard library implementation. The model uses the existing
default seed and a common 24 h channel
timeline in 15 s ticks. A 30 s calendar samples every second tick.
LoRa airtime uses the production BW125, CR4/5, preamble, explicit header
and CRC. The baseline checks its reservation and greedy group sizes
against production `reservationUs()` and `Rotation::select()`. Requests
use SF9 or SF10 according to the assigned DATA SF. Gateway control stays
at SF9. The fixed-SF inputs are all-SF7, all-SF8, all-SF9 and all-SF10
from the backlog, plus a seed-shuffled equal split of SF7 through SF10.
The eight-position limit and four-slot shared retry pool remain in every
case. Each retry uses the production mask allocator.

A Client has DATA ready at each offer. The model draws Beacon, Request,
Grant, DATA and bitmap reception from the existing provisional SNR and
loss model. One received bitmap can confirm an already accepted DATA
packet. Multiple confirmations in a frame count once. The model assumes
that every scheduled Beacon launches and every reserved guard will
suffice. It omits ADR, dynamic Request boosts, cross-frame queue state,
RF accounting admission, seal/retune deadline misses and resets. The
shorter signed or tagged control packets use the same decode model.
The comparison therefore estimates the calendar and the modeled loss
effects of polling more often, with no fitted RF or deadline behavior.

The poll sweep is the time from a position's scheduled frame to its
next scheduled frame. Delivery means Gateway acceptance. Confirmation
means the Client also hears an accepting bitmap, and requires an
authenticated bitmap in a real deployment. Event times use frame
starts. Pooled nearest-rank percentiles include completed consecutive
gaps within each Client only. First-event waits, right-censored tails
and Clients with fewer than two events stay outside those percentiles.
The full output includes missing-event and missing-gap counts,
right-censored tails, and the median and p95 across Clients' own p95s.
[Complete model output](../../logs/test/iteration-066-capacity-model.log)

## Baseline

Times are seconds. Each gap cell gives pooled p50 / p95 / maximum
delivery gap. The baseline confirmation percentiles match these three
values in this run.

| DATA SF | 16 sweep, delivery gaps | 64 sweep, delivery gaps | 128 sweep, delivery gaps |
|---|---:|---:|---:|
| SF7 | 90, 90 / 360 / 13,680 | 330, 330 / 1,320 / 35,970 | 645, 645 / 2,580 / 51,600 |
| SF8 | 120, 120 / 360 / 1,440 | 480, 480 / 1,440 / 7,200 | 960, 960 / 2,880 / 15,360 |
| SF9 | 120, 120 / 360 / 1,440 | 480, 480 / 1,440 / 7,200 | 960, 960 / 2,880 / 15,360 |
| SF10 | 240, 240 / 720 / 1,920 | 960, 960 / 2,880 / 7,680 | 1,920, 1,920 / 5,760 / 13,440 |
| Balanced | 165, 165 / 495 / 4,125 | 570, 570 / 1,710 / 23,370 | 1,200, 1,200 / 3,600 / 27,600 |

One Client in the 128-Client SF7 case and one in the balanced case
never delivered or confirmed. In the balanced case the p95 of the
individual Clients' p95s was 7,200 s among Clients with complete gaps.

## Options at 128 Clients

### Guard sensitivity

The model derives a slot guard from the radio bound plus twice the
symmetric crypto bound. Signed completion slip is signing plus twice
the retune lead, which is one quarter of the radio bound. The delay
after actual Beacon or Grant completion is verification plus half the
radio bound. Post-bitmap delay also includes signed slip because retries
use a nominal calendar. The 300 ms end reserve stays fixed. Each
sensitivity point varies the four timing bounds together. Times are ms.

| Point | Radio | Signing | Verification | Symmetric | Slot guard | Signed slip | After actual control | After nominal feedback |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Stock | 80 | 200 | 300 | 40 | 160 | 240 | 340 | 580 |
| Medium | 40 | 160 | 200 | 20 | 80 | 180 | 220 | 400 |
| Tight | 20 | 140 | 120 | 10 | 40 | 150 | 130 | 280 |

The balanced sweep varies from 630 to 1,200 s and confirmation p95 from
1,890 to 3,600 s across these points. Medium guards leave the SF10
group size at one. Tight guards admit two. Both shorter guard sets
admit three SF9 Clients, up from two with stock guards. Timing changes
leave packet lengths and authentication unchanged. Larger groups can
raise airtime per frame and per hour.

### Feedback, authentication and frame period

- **Three bitmaps.** Use primary DATA, bitmap 0, one retry round, and
  two cumulative receipt bitmaps. Only bitmap 0 grants a retry. For any
  single erased bitmap, DATA already accepted at the Gateway can still
  be confirmed before frame close. Erasing bitmap 0 after a primary
  miss removes the same-frame retry, and the next rotation turn
  offers the Client another exchange. The model tests authorization and
  cumulative receipt for every single-bitmap erasure with a primary
  acceptance or miss. Two erasures can still hide a retry receipt.
  Compared with four bitmaps and four attempts, this saves one signed
  bitmap and two retry pools and reduces recovery opportunities for
  unsuccessful DATA. Gateway signatures and anti-replay checks would
  still be required.
- **Pairwise tags for groups of one to three.** Model replacing the
  64 B signature on each Beacon, Grant and bitmap with one 16 B tag
  per roster position. Four positions break even in bytes, so the
  signature stays for groups of four or more. Crypto guards stay at
  stock values. A real design would need independent per-Client
  control keys and authentication over at least the same context
  as the signatures. A Client holding its verifier key can generate
  a purported Gateway message for its own position. Independent
  keys limit cross-Client forgery, while Gateway-only control
  authentication for every verifier is lost. This weakens threat model
  objective O1 under Client compromise. Tag replacement was excluded
  from the combinations.
- **30 s frame.** Keep the same eight-position cap, four DATA attempts,
  signatures and guards. More placements fit per Beacon, at the cost
  of a longer lattice step after a lost Beacon or a deferred frame.
  The schedule would require version agreement and a review of clock
  drift, session freshness and recovery timers. At the retained
  100 ppm drift assumption, the drift contribution to Beacon tolerance
  is 3 ms per 30 s frame and 1.5 ms per stock frame. Actual drift is
  NOT MEASURED.

### Sweep and confirmation gap

Times are seconds. Each cell gives sweep / pooled p95 confirmation
gap. The balanced detail table and complete output report additional
gap percentiles. By the geometric mean of the five p95 ratios to
baseline, with equal weight per SF mix, medium guards plus three
bitmaps is the best tested combination (0.354). Three bitmaps plus
30 s and the three-way combination tie at 0.451. Medium guards plus
30 s gives 0.480. The comparison targets p95 and supplies no worst-gap
bound.

| Option | SF7 | SF8 | SF9 | SF10 | Balanced |
|---|---:|---:|---:|---:|---:|
| Baseline | 645 / 2,580 | 960 / 2,880 | 960 / 2,880 | 1,920 / 5,760 | 1,200 / 3,600 |
| Medium guards | 330 / 1,320 | 480 / 1,440 | 645 / 1,935 | 1,920 / 5,760 | 825 / 2,475 |
| Tight guards | 240 / 1,200 | 330 / 990 | 645 / 1,935 | 960 / 2,880 | 630 / 1,890 |
| Three bitmaps | 285 / 1,425 | 390 / 1,170 | 480 / 1,440 | 960 / 2,880 | 510 / 1,530 |
| Pairwise tags | 645 / 2,580 | 645 / 1,935 | 960 / 2,880 | 1,920 / 5,760 | 960 / 2,880 |
| 30 s frame | 480 / 1,920 | 480 / 1,440 | 480 / 1,440 | 960 / 2,880 | 510 / 1,530 |
| Medium guards + three bitmaps | 240 / 1,200 | 240 / 960 | 330 / 990 | 645 / 1,935 | 375 / 1,125 |
| Medium guards + 30 s | 480 / 1,920 | 480 / 1,440 | 480 / 1,440 | 660 / 1,980 | 480 / 1,440 |
| Three bitmaps + 30 s | 480 / 1,920 | 480 / 1,440 | 480 / 1,440 | 480 / 1,440 | 480 / 1,440 |
| Medium guards + three bitmaps + 30 s | 480 / 1,920 | 480 / 1,440 | 480 / 1,440 | 480 / 1,440 | 480 / 1,440 |

Balanced case detail. Times are seconds. The two Client-p95
columns give the median and p95 across individual p95s.

| Option | Max group | Sweep | Delivery p50 / p95 / max | Confirmation p50 / p95 / max | Client delivery p95 median / p95 | Client confirmation p95 median / p95 |
|---|---:|---:|---:|---:|---:|---:|
| Baseline | 3 | 1,200 | 1,200 / 3,600 / 27,600 | 1,200 / 3,600 / 27,600 | 3,600 / 7,200 | 3,600 / 7,200 |
| Medium guards | 4 | 825 | 825 / 2,475 / 45,375 | 825 / 2,475 / 34,650 | 2,475 / 4,125 | 2,475 / 4,125 |
| Tight guards | 5 | 630 | 630 / 1,890 / 32,130 | 630 / 1,890 / 32,130 | 1,890 / 3,780 | 1,890 / 3,780 |
| Three bitmaps | 5 | 510 | 510 / 1,530 / 58,650 | 510 / 1,530 / 58,650 | 1,530 / 4,080 | 1,530 / 4,080 |
| Pairwise tags | 3 | 960 | 960 / 2,880 / 49,920 | 960 / 2,880 / 49,920 | 2,880 / 5,760 | 2,880 / 5,760 |
| 30 s frame | 8 | 510 | 510 / 1,530 / 38,250 | 510 / 1,530 / 38,250 | 1,530 / 3,060 | 1,530 / 3,060 |
| Medium guards + three bitmaps | 7 | 375 | 375 / 1,125 / 61,125 | 375 / 1,125 / 61,125 | 1,125 / 2,625 | 1,125 / 2,625 |
| Medium guards + 30 s | 8 | 480 | 480 / 1,440 / 19,680 | 480 / 1,440 / 19,680 | 1,440 / 2,400 | 1,440 / 2,400 |
| Three bitmaps + 30 s | 8 | 480 | 480 / 1,440 / 36,480 | 480 / 1,440 / 36,480 | 1,440 / 3,840 | 1,440 / 3,840 |
| Medium guards + three bitmaps + 30 s | 8 | 480 | 480 / 1,440 / 36,480 | 480 / 1,440 / 36,480 | 1,440 / 3,840 | 1,440 / 3,840 |

The faster sweep with three bitmaps has a longer maximum observed
balanced gap than the baseline. The lowest pooled p95 combination
confirms for all 128 balanced Clients, and its maximum observed gap
also grows. The baseline has an 86,400 s censored tail from the Client
with no event. With medium guards alone, one balanced Client has only
one confirmation and contributes no completed confirmation gap.
Three bitmaps plus the 30 s period, with either guard set, left one
SF7 Client with no confirmation and another with only one.

### Airtime

Balanced case. Frame values are maximum reserved transmit seconds
within one frame, evaluated across the sweep. Client frame values
refer to one Client. Run values give model TX seconds per elapsed
hour. The Client run column sums all 128 transmitters and is not a
per-device duty factor. The model does not admit or defer frames under
a regional profile. The Gateway ratios alone preclude sustained
operation anywhere with a duty rule below those ratios, regardless of
apparent calendar headroom. Sliding windows, dwell and each Client's
airtime still need a profile-specific feasibility check.

| Option | Gateway s/frame | Client s/frame | Gateway s/h | All Clients s/h |
|---|---:|---:|---:|---:|
| Baseline | 3.713 | 4.188 | 719.4 | 289.3 |
| Medium guards | 3.877 | 4.188 | 773.7 | 418.5 |
| Tight guards | 4.061 | 4.188 | 817.5 | 550.9 |
| Three bitmaps | 3.446 | 2.464 | 717.9 | 661.9 |
| Pairwise tags | 3.324 | 4.188 | 572.3 | 361.5 |
| 30 s frame | 4.594 | 4.188 | 513.7 | 678.2 |
| Medium guards + three bitmaps | 3.753 | 2.464 | 778.0 | 904.1 |
| Medium guards + 30 s | 4.594 | 4.188 | 525.2 | 721.5 |
| Three bitmaps + 30 s | 3.917 | 2.464 | 448.6 | 704.5 |
| Medium guards + three bitmaps + 30 s | 3.917 | 2.464 | 448.6 | 704.5 |

## Benefit per risk and bench gate

1. **30 s frame.** First bench candidate. It retains the signed
   exchange and retry depth, and the modeled balanced Gateway TX rate
   falls while the sweep shortens. Measure lattice drift over missed
   Beacons, RX retunes and re-arm at the largest mixed-SF group,
   watchdog and session recovery, and each radio's airtime over the
   intended profile's window.
2. **Medium guards.** Second. It keeps four attempts and the 15 s
   lattice. It brings no SF10-only gain and increases modeled Gateway
   TX in the balanced case. Run B2 and B3 on both roles, across packet
   sizes and DATA SF transitions. Capture signing, verification,
   symmetric preparation, SET_TX, BUSY, IRQ latency, re-arm and
   relative drift under load to validate each bound. Treat the tight
   point as sensitivity until it has equivalent timing evidence.
3. **Three bitmaps.** Third. It packs more Clients and lowers maximum
   Client TX per frame, but reduces retry depth. Erase each bitmap
   in turn on the bench. For primary and retry receptions, check the
   later cumulative receipt, and verify retry silence when bitmap 0
   is lost. Force a primary miss with that erasure and measure
   next-rotation recovery and queue retention. Compare the longest
   confirmation gaps over repeated runs before evaluating the
   medium-guard combination.
4. **Pairwise tags.** Last. The modeled balanced gain is smaller and
   the change weakens Gateway authentication. A security review would
   have to resolve that trade-off before any bench candidate. A
   candidate would need per-roster-size tag generation and verification
   timing, memory, RX tolerance, and compromised-Client forgery and
   replay checks for its own and other positions.

Every option is a host model only. Physical timing, loss, range and
regulatory feasibility for these variants are NOT MEASURED. The lane
makes no firmware, wire or provisioning change.
