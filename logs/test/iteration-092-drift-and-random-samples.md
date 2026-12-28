# Drifting links and random samples, diagnosis after the run

Exploration of iteration 092, made after the confirming run. `MODEL`, 24 h, seeds 1 to 20, no seed of the confirming runs. 4,500 runs.
Commit `841d8fd50f85c47c1d8a6146efa4e6ccdafabdd4` holds the switches in the engine and the runner `tools/experiments/engine/x2_explore.py`.
None of the four variants is in the firmware or in the engine of later commits. The author of the variants made this table, and a second agent read it.

| Variant | What it changes |
| --- | --- |
| rescue-beacon | One Beacon in four at most may use SF10 when a weak Client that was heard before does not answer. |
| fast-open | A part of the ordinary open slots uses SF7 for Clients that hear the Beacon well. |
| weighted-open | As fast-open, with the parts sized by the learned rates. |
| defer-irregular | A Client with random samples gets a table slot only when at least 0.7 samples are expected. |

## Diagnosis

The engine used 24 h with a 4 h warmup. It paired seeds 1 to 20 in each published cell and used the frozen calendar settings. Results are MODEL. Each age below is normalized by the Client's mean sample period. The per-Client diagnostic tables use arithmetic averages. Ratios and their intervals use paired log age ratios over runs, as in the study.

For Poisson arrivals, the ideal average normalized age is 1.0 in stationarity. The finite-run floor here integrates the time since the last generated sample. A causal ideal receiver obtains it by delivering each sample on arrival. For a generation at time t, the gap since the previous generation is the increase in the source timestamp. That increment counts in the age gap until the Gateway accepts a sample from t or later. I integrated it before the first TX of such a sample and from that TX until acceptance. I classified the latter time by whether that first TX collided in an open slot. The time after an open collision includes subsequent waits and failures. Empty polls and duty restrictions can contribute to the time before TX, so the poll count alone does not give them a separate additive age cost.

### Poisson wait decomposition

| Cell | Base age | Calendar age | Instant-delivery floor | Before any TX | After an open collision | After another TX | Empty table polls | Open share of TX | Open TX collided | Open TX without a table |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 16-07-poisson | 1.121 | 1.074 | 1.010 | 0.079 | 0.012 | 0.019 | 90.4% | 94.9% | 3.6% | 0.0% |
| 16-2-poisson | 1.056 | 1.045 | 1.010 | 0.033 | 0.004 | 0.008 | 89.2% | 58.5% | 4.6% | 0.0% |
| 64-05-poisson | 1.290 | 1.111 | 1.006 | 0.157 | 0.101 | 0.026 | 89.2% | 98.8% | 15.7% | 0.0% |
| 64-1-poisson | 1.177 | 1.071 | 1.006 | 0.057 | 0.099 | 0.014 | 86.9% | 96.0% | 27.6% | 0.0% |
| 64-2-poisson | 1.141 | 1.058 | 1.006 | 0.046 | 0.081 | 0.008 | 82.2% | 89.8% | 37.5% | 0.0% |
| 128-07-poisson | 1.391 | 1.120 | 1.002 | 0.116 | 0.252 | 0.021 | 83.8% | 98.6% | 38.1% | 0.0% |
| 128-2-poisson | 1.300 | 1.098 | 1.002 | 0.084 | 0.207 | 0.007 | 67.0% | 81.7% | 68.7% | 0.0% |
| 128-none-poisson | 1.245 | 1.096 | 1.002 | 0.108 | 0.125 | 0.009 | 66.6% | 66.5% | 81.9% | 0.0% |

Maximum absolute residual across individual Poisson Clients between measured age and the four terms was 1.63e-11.

The adaptive age was 4.6% to 38.8% above the instant-delivery floor. The two 16-Client cells wait mostly for the first TX. For 64 Clients at 1% or 2% and for all 128-Client cells, the age area after a first TX that collided was larger than the age area before the first TX. Polls counted as empty had no eligible record at selection. Some held a record already sent and awaiting feedback. The empty-poll fraction excludes other failed poll outcomes from its numerator, but includes them in its denominator.

For drift, a decode miss is a failed SF9 reception draw at a completed Beacon. Miss time extends that draw's outcome until the next completed Beacon. The metric measures physical reception. Session confirmation and a later decoded Beacon can add more wait. The SF10 column reuses the same reception draws at the SF10 threshold on this unmodified Beacon schedule. It counts missed Beacon opportunities. The cohorts weight Clients equally within a run, runs equally within a cell, and cells equally. Signed contributions can exceed 100% when other cohorts reduce the total gap.

### Drift exposure and burden

| Cell | Base age | Calendar age | SF9 missed time | SF9 → SF10 potential miss counts | Table polls without a usable Beacon |
| --- | ---: | ---: | ---: | ---: | ---: |
| 16-07-drift | 2.787 | 1.813 | 10.1% | 10.1% → 4.2% | 12.7% |
| 16-2-drift | 2.074 | 1.231 | 10.1% | 10.0% → 4.1% | 22.5% |
| 64-05-drift | 3.938 | 2.207 | 9.2% | 9.3% → 3.6% | 6.5% |
| 64-1-drift | 2.732 | 1.724 | 9.3% | 9.3% → 3.6% | 12.6% |
| 64-2-drift | 2.261 | 1.394 | 9.2% | 9.2% → 3.6% | 18.1% |
| 128-07-drift | 3.882 | 2.135 | 9.6% | 9.6% → 3.7% | 6.5% |
| 128-2-drift | 2.493 | 1.667 | 9.6% | 9.6% → 3.7% | 16.5% |
| 128-none-drift | 2.290 | 1.459 | 9.6% | 9.4% → 3.6% | 17.6% |

| Cohort | Weighted population | Mean SF9 missed time | Mean excess age in cohort | Share of signed excess |
| --- | ---: | ---: | ---: | ---: |
| 0%–5% missed time | 73.1% | 0.6% | -0.126 | -8.3% |
| 5%–20% missed time | 11.0% | 10.9% | -0.062 | -0.6% |
| 20%–50% missed time | 9.2% | 33.0% | 0.928 | 7.8% |
| 50%–100% missed time | 6.7% | 73.4% | 16.635 | 101.2% |
| 60 s period | 19.6% | 10.9% | 4.780 | 84.7% |
| 900 s period | 80.4% | 9.3% | 0.209 | 15.3% |
| -4.5 dB initial mean SNR | 55.9% | 2.4% | 0.141 | 7.1% |
| -7 dB initial mean SNR | 23.2% | 10.4% | 0.247 | 5.2% |
| -9.5 dB initial mean SNR | 15.6% | 22.4% | 2.708 | 38.2% |
| -12 dB initial mean SNR | 5.3% | 44.2% | 10.377 | 49.4% |

The 6.7% of Clients that missed the SF9 Beacon for at least half the measured time accounted for 101.2% of the net age excess. The 60 s sources accounted for 84.7%. The two weakest initial-SNR bands accounted for 87.6%. The strong links in the low-miss cohorts had younger data on average with adaptive scheduling. Thus a mean Beacon miss fraction near 10% conceals the Client population that carries the loss.



### Drift oracle ratios

All ratios use the current adaptive arm as denominator. The Beacon oracle sets physical decode and external control loss to success. Other acceptance checks remain. The DATA oracle evaluates the existing SF10 reception curve, the best DATA SF in the model, with the scheduled packet's original time and airtime and shared random draw. It cannot deliver a packet that was never attempted, or a packet that fails even at SF10. The joint intervention applies both. These are service counterfactuals and do not price an implementation.

| Cell | beacon-oracle | data-oracle | both-oracles | calendar |
| --- | ---: | ---: | ---: | ---: |
| 16-07-drift | 0.5366 [0.4289, 0.6713] | 0.8884 [0.8144, 0.9691] | 0.4580 [0.3538, 0.5928] | 0.7247 [0.5871, 0.8946] |
| 16-2-drift | 0.5717 [0.4486, 0.7286] | 0.8754 [0.8054, 0.9514] | 0.5615 [0.4386, 0.7189] | 0.7145 [0.5884, 0.8676] |
| 64-05-drift | 0.4721 [0.3865, 0.5768] | 0.9212 [0.8396, 1.0108] | 0.3242 [0.2506, 0.4194] | 0.6488 [0.5514, 0.7635] |
| 64-1-drift | 0.4461 [0.3601, 0.5526] | 0.9776 [0.8919, 1.0716] | 0.3902 [0.3042, 0.5006] | 0.6827 [0.6048, 0.7705] |
| 64-2-drift | 0.4783 [0.3831, 0.5971] | 0.9610 [0.9022, 1.0236] | 0.4514 [0.3576, 0.5699] | 0.6933 [0.5985, 0.8031] |
| 128-07-drift | 0.4228 [0.3619, 0.4939] | 0.8076 [0.7451, 0.8754] | 0.2828 [0.2321, 0.3444] | 0.5583 [0.4758, 0.6550] |
| 128-2-drift | 0.3894 [0.3271, 0.4637] | 0.9113 [0.8753, 0.9487] | 0.3781 [0.3144, 0.4546] | 0.6747 [0.5796, 0.7854] |
| 128-none-drift | 0.3842 [0.3192, 0.4624] | 0.8550 [0.7764, 0.9416] | 0.3662 [0.3023, 0.4437] | 0.6603 [0.5715, 0.7628] |
| Equal-cell pool | 0.4585 [0.3976, 0.5288] | 0.8982 [0.8632, 0.9345] | 0.3935 [0.3323, 0.4660] | 0.6678 [0.5942, 0.7505] |

Removing Beacon decode loss lowered the equal-cell age by 54.2%. Giving DATA the best SF lowered it by 10.2%. Both changes lowered it by 60.7%. The joint and Beacon-only point estimates beat the calendar in all eight cells. The difference identifies Beacon availability as the larger limiter within the model.

## Candidate comparison and protocol implications

The SF10 rescue reduced drift age in all eight point estimates. Seven paired intervals were below 1. The equal-cell ratio against the adaptive baseline was 0.8170 [0.7759, 0.8604]. Against the calendar it was 1.2235 [1.1381, 1.3153]. Its point estimates against the calendar ranged from 1.0949 to 1.5491. The intervals overlapped 1 only in the two 16-Client cells.

The rescue keeps the Beacon payload layout. It changes the PHY and schedule timing, so both endpoints would need to agree on a new schedule revision. The Gateway would need the measured-SNR trigger, a count of unanswered due polls, four-Beacon spacing between rescues, a different duty burst, a retune path, and capacity accounting for the late start. A Client would need reliable preamble detection at SF9, a fallback SF10 window, the correct canonical time origin for accepting an SF10 Beacon and safe cold acquisition. The wait proof would need separate admission states for SF9 and SF10, the 200 ms reservation in the first frame, and the SF10 burst in both cases. Taking minimum progress at each rank over both SFs gave conditional bounds of 22, 24, 21, 26 and 38 sent Beacons at 0.5%, 0.7%, 1%, 2% and no limit. The calculation allows either SF on every turn, so it does not rely on the rescue cadence.

Fast and weighted open slots would add a one-bit mode or a three-bit pool share, respectively, to the encoded Beacon. The scheduling revision and Client and Gateway slot enumeration would change. The Gateway would retune only at an existing slot boundary and keep the two reserved slots unchanged. The rule assumes Clients can classify the uplink using the Beacon SNR. The existing forced tier remains and only Beacon bit capacity changes for the bound. Deferring an optional irregular poll uses the existing no-hint code and adds no wire field. It changes the Gateway's selector only. It leaves forced tier ordering, admission and the Beacon format unchanged, so the capacity proof uses the original assumptions.

Diagnostic replays showed that rescue selected SF10 for 24.3% of sent Beacons at 64 Clients and 0.5% with drift, and for 24.5% at 128 Clients and 2% with drift. The same trigger selected SF10 for 9.4%, 18.1% and 6.9% on the stable periodic cells 64-05, 128-05 and 128-2. It detects both sustained deterioration and stationary weak links.

In Poisson traffic, the weighted split improved the equal-cell estimate by 1.85% and improved 128-07 by 4.24%. The fixed split improved the pooled result by 0.87%. The rate-based poll deferral improved the pooled result by 0.66% and lowered age by 2.45% at 128 Clients without a limit. Fast SF7 slots accounted for no open transmissions at 128 Clients without a limit under the fixed split. The calendar remained younger in all Poisson cells by point estimate for every candidate.

The wait enumeration for the one-bit and three-bit open fields gave 21, 21, 20, 24 and 35 sent Beacons under the same assumptions and ordered limits. It applies to slot assignment or open reception. It gives no wall-time delivery bound when links are unavailable.

Missing evidence for the PHY prototypes includes preamble detection and retune time, acquisition without an anchor, clock error at the delayed window, measured SNR agreement between endpoints, and open-slot decoding and collision behavior with real radios. These quantities are NOT MEASURED. Model performance also needs independent validation across phases, mixed periodic and random traffic, and link dynamics with measured fade duration. These comparisons use the study's correlations, latest-only queue and full power. The four prototypes ran with separate switches.

The stable periodic replays disqualify the tested rescue as a default. At 64 Clients and 0.5% the ratio was 1.0816 [1.0639, 1.0997]. At 128 Clients and 0.5% it was 1.2911 [1.2691, 1.3136]. A runtime rule for rescue would need evidence of deterioration relative to the peer's prior link, in addition to current threshold crossing and silence. The current trigger also spends airtime on stationary weak links. A gateway rule using differences between short- and long-window SNR estimates is an untested option. Peers with no reception history would still lack that indicator.

## Ratios in every tested cell

Each entry gives candidate age divided by the present adaptive rule and its pointwise 95% paired interval. Values below 1 favor the candidate. The equal-cell pool averages the log ratios over cells within each seed. Its interval uses those 20 seed-level means. The intervals are exploratory and have no multiplicity correction.

### Drift

| Cell | rescue-beacon | fast-open | defer-irregular | weighted-open |
| --- | ---: | ---: | ---: | ---: |
| 16-07-drift | 0.7941 [0.6994, 0.9017] | 1.0008 [0.9347, 1.0716] | 1.0000 [1.0000, 1.0000] | 0.9840 [0.8840, 1.0953] |
| 16-2-drift | 0.7823 [0.6994, 0.8749] | 1.0018 [0.9984, 1.0052] | 1.0000 [1.0000, 1.0000] | 1.0018 [0.9984, 1.0052] |
| 64-05-drift | 0.9539 [0.8666, 1.0499] | 1.0578 [0.9758, 1.1467] | 1.0000 [1.0000, 1.0000] | 1.0208 [0.9525, 1.0940] |
| 64-1-drift | 0.8255 [0.7688, 0.8865] | 1.0788 [1.0156, 1.1461] | 1.0000 [1.0000, 1.0000] | 1.0042 [0.9098, 1.1083] |
| 64-2-drift | 0.7961 [0.7406, 0.8556] | 1.0220 [0.9538, 1.0951] | 1.0000 [1.0000, 1.0000] | 1.0025 [0.9449, 1.0636] |
| 128-07-drift | 0.8648 [0.7943, 0.9415] | 1.0304 [0.9727, 1.0915] | 1.0000 [1.0000, 1.0000] | 1.0192 [0.9731, 1.0675] |
| 128-2-drift | 0.7616 [0.6939, 0.8359] | 0.9613 [0.9175, 1.0072] | 1.0000 [1.0000, 1.0000] | 1.0056 [0.9425, 1.0729] |
| 128-none-drift | 0.7743 [0.7033, 0.8525] | 0.9998 [0.9984, 1.0011] | 1.0000 [1.0000, 1.0000] | 0.9991 [0.9726, 1.0264] |
| Equal-cell pool | 0.8170 [0.7759, 0.8604] | 1.0185 [0.9982, 1.0392] | 1.0000 [1.0000, 1.0000] | 1.0046 [0.9811, 1.0286] |

### Poisson

| Cell | rescue-beacon | fast-open | defer-irregular | weighted-open |
| --- | ---: | ---: | ---: | ---: |
| 16-07-poisson | 0.9976 [0.9959, 0.9994] | 0.9831 [0.9776, 0.9886] | 0.9985 [0.9972, 0.9998] | 0.9809 [0.9758, 0.9862] |
| 16-2-poisson | 0.9998 [0.9993, 1.0002] | 1.0001 [0.9992, 1.0009] | 1.0003 [0.9996, 1.0009] | 0.9981 [0.9977, 0.9986] |
| 64-05-poisson | 1.1041 [1.0787, 1.1300] | 0.9690 [0.9605, 0.9776] | 1.0005 [0.9977, 1.0032] | 0.9585 [0.9524, 0.9645] |
| 64-1-poisson | 1.0020 [0.9999, 1.0041] | 0.9903 [0.9848, 0.9959] | 0.9977 [0.9963, 0.9990] | 0.9796 [0.9755, 0.9837] |
| 64-2-poisson | 0.9979 [0.9965, 0.9993] | 0.9950 [0.9916, 0.9985] | 0.9953 [0.9941, 0.9965] | 0.9889 [0.9873, 0.9905] |
| 128-07-poisson | 1.0718 [1.0654, 1.0783] | 0.9999 [0.9888, 1.0112] | 0.9981 [0.9961, 1.0001] | 0.9576 [0.9511, 0.9643] |
| 128-2-poisson | 1.0073 [1.0053, 1.0094] | 0.9937 [0.9902, 0.9972] | 0.9820 [0.9797, 0.9844] | 0.9885 [0.9848, 0.9923] |
| 128-none-poisson | 1.0006 [0.9994, 1.0017] | 0.9997 [0.9989, 1.0005] | 0.9755 [0.9702, 0.9809] | 1.0008 [0.9996, 1.0019] |
| Equal-cell pool | 1.0219 [1.0186, 1.0253] | 0.9913 [0.9872, 0.9954] | 0.9934 [0.9922, 0.9947] | 0.9815 [0.9787, 0.9843] |


### Stable periodic

| Cell | rescue-beacon | fast-open | defer-irregular | weighted-open |
| --- | ---: | ---: | ---: | ---: |
| 16-05 | 1.0067 [0.9989, 1.0147] | 0.9985 [0.9965, 1.0005] | 1.0000 [1.0000, 1.0000] | 1.0001 [0.9982, 1.0020] |
| 16-07 | 1.0002 [0.9986, 1.0018] | 0.9998 [0.9984, 1.0012] | 1.0000 [1.0000, 1.0000] | 0.9998 [0.9977, 1.0018] |
| 16-1 | 1.0007 [0.9991, 1.0023] | 1.0001 [0.9988, 1.0014] | 1.0000 [1.0000, 1.0000] | 0.9997 [0.9983, 1.0011] |
| 16-2 | 0.9994 [0.9989, 0.9999] | 1.0000 [1.0000, 1.0001] | 1.0000 [1.0000, 1.0000] | 1.0000 [1.0000, 1.0001] |
| 16-5 | 0.9988 [0.9978, 0.9998] | 1.0000 [1.0000, 1.0000] | 1.0000 [1.0000, 1.0000] | 1.0000 [1.0000, 1.0000] |
| 16-10 | 1.0001 [0.9980, 1.0022] | 1.0000 [1.0000, 1.0000] | 1.0000 [1.0000, 1.0000] | 1.0000 [1.0000, 1.0000] |
| 16-none | 0.9996 [0.9992, 0.9999] | 1.0000 [1.0000, 1.0000] | 1.0000 [1.0000, 1.0000] | 1.0000 [1.0000, 1.0000] |
| 64-05 | 1.0816 [1.0639, 1.0997] | 0.9981 [0.9939, 1.0024] | 1.0000 [1.0000, 1.0000] | 0.9973 [0.9941, 1.0005] |
| 64-07 | 1.0099 [1.0074, 1.0125] | 1.0009 [0.9994, 1.0024] | 1.0000 [1.0000, 1.0000] | 1.0015 [1.0000, 1.0029] |
| 64-1 | 1.0020 [1.0013, 1.0027] | 1.0004 [0.9998, 1.0010] | 1.0000 [1.0000, 1.0000] | 1.0003 [0.9997, 1.0009] |
| 64-2 | 1.0002 [0.9996, 1.0007] | 1.0002 [0.9998, 1.0006] | 1.0000 [1.0000, 1.0000] | 1.0003 [1.0000, 1.0007] |
| 64-5 | 0.9989 [0.9983, 0.9995] | 1.0000 [1.0000, 1.0001] | 1.0000 [1.0000, 1.0000] | 1.0000 [1.0000, 1.0001] |
| 64-10 | 0.9995 [0.9987, 1.0002] | 1.0000 [1.0000, 1.0000] | 1.0000 [1.0000, 1.0000] | 1.0000 [1.0000, 1.0000] |
| 64-none | 0.9992 [0.9982, 1.0002] | 1.0000 [1.0000, 1.0000] | 1.0000 [1.0000, 1.0000] | 1.0000 [1.0000, 1.0000] |
| 128-05 | 1.2911 [1.2691, 1.3136] | 1.0001 [0.9965, 1.0037] | 1.0000 [1.0000, 1.0000] | 1.0010 [0.9976, 1.0044] |
| 128-07 | 1.0752 [1.0583, 1.0924] | 1.0009 [0.9995, 1.0023] | 1.0000 [1.0000, 1.0000] | 0.9998 [0.9983, 1.0013] |
| 128-1 | 1.0030 [1.0020, 1.0040] | 0.9991 [0.9978, 1.0004] | 1.0000 [1.0000, 1.0000] | 0.9996 [0.9988, 1.0004] |
| 128-2 | 1.0003 [0.9997, 1.0009] | 0.9998 [0.9995, 1.0001] | 1.0000 [1.0000, 1.0000] | 1.0000 [0.9997, 1.0002] |
| 128-5 | 0.9993 [0.9990, 0.9997] | 1.0000 [0.9999, 1.0002] | 1.0000 [1.0000, 1.0000] | 0.9999 [0.9997, 1.0000] |
| 128-10 | 0.9991 [0.9987, 0.9995] | 1.0000 [1.0000, 1.0000] | 1.0000 [1.0000, 1.0000] | 1.0000 [1.0000, 1.0001] |
| 128-none | 0.9999 [0.9995, 1.0002] | 1.0000 [1.0000, 1.0000] | 1.0000 [1.0000, 1.0000] | 1.0000 [1.0000, 1.0001] |
| Equal-cell pool | 1.0204 [1.0183, 1.0224] | 0.9999 [0.9995, 1.0003] | 1.0000 [1.0000, 1.0000] | 1.0000 [0.9998, 1.0002] |

Rescue exceeded the 0.5% cost threshold in five periodic cells by point estimate. The equal-cell age was 2.04% higher. The greatest point costs of the fixed and weighted pools were 0.094% and 0.145%. The deferral matched the present age in all 420 periodic runs.

The calendar remained ahead by point estimate in every drift and Poisson cell. The rescue is a diagnostic of how much a more robust Beacon could recover and its tested trigger is too expensive for the stable plane. Of the random-traffic changes, weighted open access offers the largest mean improvement and requires a new Beacon field. Poll deferral is a smaller Gateway-only change, with the largest effect in the 128-Client no-limit Poisson cell. Both are candidates for independent evaluation.
