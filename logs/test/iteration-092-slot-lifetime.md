# Slots with a lifetime, a prototype that was not adopted

Exploration of iteration 092, made after the confirming run. Ages are `MODEL`, seeds 1 to 20, no seed of the confirming runs. Sizes and times are `ANALYTICAL`.
Commit `42464d056d9bb5738bb7b6b3361b254a00b92e0c` holds the prototype behind the switch `v9_lease_s`. It is not in the engine or the firmware of later commits. The target was that no cell of the plane gets worse by
more than 0.5 %. It was missed (ADR-119). Below 1 the new rule has the younger data.

## 1. Estimate before coding (seeds 1 to 6)

The oracle: a slot for an announced sample costs no table bits and holds 960 s without a Beacon. ACK bits and slot times stay. It is an optimistic reference, no design, and no proven bound.

| Cell | Oracle / present | Cell | Oracle / present |
|---|---:|---|---:|
| 128, 0.5 % | 0.821 [0.782, 0.862] | 64, 0.5 %, loss | 0.859 [0.843, 0.875] |
| 64, 0.5 % | 0.973 [0.961, 0.985] | 128, 0.7 %, loss | 0.877 [0.857, 0.897] |
| 128, 0.7 % | 0.976 [0.967, 0.984] | 16, 0.7 %, loss | 0.918 [0.888, 0.949] |
| 64, 1 % | 0.996 [0.994, 0.998] | 64, 0.5 %, weak | 0.916 [0.903, 0.929] |
| 128, no limit | 0.995 [0.992, 0.999] | 64, 0.5 %, drift | 0.917 [0.854, 0.985] |
| 64, 0.5 %, random samples | 1.004 [0.998, 1.010] | 128, 0.7 %, spread periods | 0.860 [0.810, 0.913] |

So even free entries give at most about 1 % at 1 % and above, and nothing with random samples. Against the calendar with known sampling times the oracle is still 1.03 to 1.12 in the periodic cells from 64 Clients on: free entries alone did not close that gap.

The guard of 48 ms holds for a reference of 240 s at 100 ppm (2 x 240 s x 1e-4). One hour needs 720 ms. A leased slot has
`airtime + 140 ms + 60 ms + 2 x A x 1e-4`, with 60 ms for the unknown launch time of the old Beacon. SF7, 32 B: 331.6 ms in the table, 392 ms at A = 240 s, 536 ms at 960 s, 1,064 ms at 3,600 s.

**The baseline.** The study calendar sends for up to 3,600 s after its last sync in slots of airtime + 140 ms (`bf::slotUs`, `fixedAnchor` and `data` in `v8_schedule.inc`), with clock drift 0. At the 100 ppm that the adaptive slots are charged for it would need 720 ms more in each slot. This favors the calendar, most with drifting links and lost Beacons. CONFIRMED by reading the code; the size of the effect on the age is not measured. Smallest repair: state it in Section 8.

## 2. Wire cost

| Part | Bits |
|---|---|
| Grant: position 7, SF 2, first frame 8, step 12 (1/16 frame), place 7 (32 ms), uses 4 (power of two) | 40 |
| Header if any grant stands: number of grants 4, longest leased part 5, ACK flag 1 | 10 |
| ACK: list of Clients whose leased places gave no DATA | min(N, 7 + 7 x missing) |
| DATA: "I hold a grant" | 1, room for it not checked |
| For comparison: table entry with one slot | 11 to 12 |
| Table entry with j slots | 16 + j |

If no grant stands the Beacon has its present size. This needs a free code point to say so (n = 65 to 127 is unused); the model counts it as zero bits.
A fast Client (60 s) saves about 21 bits in each span of 240 s, a slow one (900 s) about 3. A grant pays after 2 spans or after 12.

## 3. The rule that was tested last

T_f is the frame, F the span, kappa_i the period of Client i in frames.

1. **Price.** Before a Beacon the Gateway searches the spans F = 2..32 with one slot for each entry. If one serves every known sample, all grants have the lifetime of the span (the present table). Else it gives up to 4 grants with a long lifetime, the shortest period first. It has no numeric threshold.
2. **Who.** Clients with a period learned from at least three announcements, a confirmed boot and an answered last poll.
3. **Lifetime.** The Client owns the place in the frames `k_j = k_0 + ceil(j x step / 16)`, j = 0..u-1, step = ceil(16 x period), or the pacing of the Client if that is longer. u is the largest power of two with `u x step/16 x T_f <= 4 h` and `u <= 4 x (records seen)` that has a free place. It must save at least twice its 40 bits, else the Client stays in the table.
4. **Place.** k_0 is the frame of the next sample plus at most 1/16 period. Places start 1.75 s after the grid time of the frame, after the longest Beacon. Slots of the table are placed from the end of the frame, open slots lie between.
5. **Client.** It uses the place while the last Beacon that it heard is less than A = 960 s old, in the same boot and session, at most one packet in a frame. A newer grant replaces the old one.
6. **Table.** It serves only what the places do not: losses, new and silent Clients, and samples that would wait.
7. **Release.** The Gateway reuses a place only when its last use has passed, or authenticated DATA proves a newer grant, no grant, or a new boot.

## 4. Invariant: no two Clients own one place

*Claim.* At any time the grant that Client p may use is one that the Gateway has not released, and unreleased grants of two Clients never overlap.
*Proof sketch.* (a) A grant goes on air only if all its uses are disjoint from the unreleased ones of all others. (b) Client p accepts Beacons only in increasing frame order within a boot and session, so the grant that it holds never goes back to an older one. (c) Release by time: the grant has no use left. Release by proof: the packet was sent after p took the newer grant, or holds none although all Beacons before it were sent, or has a new boot, whose RAM is empty. By (b) the released grant cannot return. A Client that missed the change keeps the old place, which is still blocked. (d) In time: the Client starts at most 60 ms + A x 100 ppm away from the grid, and the slot has that room on both sides. The Client stops at age A. ∎
*Assumptions:* clock error at most 100 ppm (NOT MEASURED), one Gateway session. After a Gateway restart the new session must keep the leased part empty for A = 960 s, because a Client that hears nothing goes on that long. The present hold is up to 240 s. The study has no restarts and this case was not modelled.
The engine checks in each frame that no two places overlap and that each Client uses a place that the Gateway holds, and stops the run otherwise. No run stopped.

## 5. Effect on Proposition 3

A standing grant counts as an assignment in each Beacon, so a holder never enters the group of long waits. Its wait is bounded by time instead: `max(kappa, pacing) x T_f` between two places while it hears one Beacon in each A. For the others the bounds 18 to 35 **no longer hold as stated**: the grants, their header and the ACK take up to 4 x 40 + 10 + min(N, 7 + 7m) bits, and leased places take up to 3.4 s of a frame. `wait_bound.py` must be run again with this load. Not done.

## 6. Result of the last build, all 21 cells of the plane

Last build with 4 grants for each Beacon. The number of grants was picked from four settings on seeds 1 to 10 in 16 cells (Section 8). Below 1 the new rule is younger.

| Clients, limit | / present, seeds 1-10 | / present, seeds 11-20 | / calendar, 1-20 | / known-times calendar, 1-20 |
|---|---:|---:|---:|---:|
| 16-05 | 1.015 [1.004, 1.027] | 1.008 [0.998, 1.019] | 1.026 [1.013, 1.039] | 1.080 [1.055, 1.106] |
| 16-07 | 1.029 [1.005, 1.054] | 1.020 [1.012, 1.028] | 1.030 [1.015, 1.044] | 1.062 [1.039, 1.085] |
| 16-1 | 1.015 [1.003, 1.027] | 1.024 [1.013, 1.034] | 1.014 [1.002, 1.027] | 1.031 [1.017, 1.046] |
| 16-2 | 1.001 [0.999, 1.003] | 1.002 [0.999, 1.004] | 0.999 [0.989, 1.010] | 1.009 [0.999, 1.020] |
| 16-5 | 1.000 [1.000, 1.000] | 1.000 [1.000, 1.000] | 0.992 [0.982, 1.001] | 1.003 [0.994, 1.012] |
| 16-10 | 1.000 [1.000, 1.000] | 1.000 [1.000, 1.000] | 0.989 [0.980, 0.998] | 1.000 [0.993, 1.008] |
| 16-none | 1.000 [1.000, 1.000] | 1.000 [1.000, 1.000] | 0.988 [0.978, 0.997] | 0.999 [0.991, 1.006] |
| 64-05 | 1.007 [0.988, 1.027] | 1.002 [0.989, 1.015] | 1.021 [1.010, 1.032] | 1.122 [1.104, 1.140] |
| 64-07 | 1.020 [1.011, 1.029] | 1.013 [1.006, 1.020] | 1.014 [1.006, 1.021] | 1.087 [1.077, 1.097] |
| 64-1 | 1.026 [1.015, 1.036] | 1.038 [1.023, 1.055] | 1.008 [0.996, 1.021] | 1.075 [1.062, 1.089] |
| 64-2 | 1.003 [0.999, 1.007] | 1.007 [1.001, 1.014] | 0.976 [0.967, 0.984] | 1.046 [1.039, 1.054] |
| 64-5 | 1.000 [1.000, 1.000] | 1.000 [1.000, 1.000] | 0.963 [0.957, 0.969] | 1.036 [1.031, 1.040] |
| 64-10 | 1.000 [1.000, 1.000] | 1.000 [1.000, 1.000] | 0.962 [0.956, 0.967] | 1.028 [1.023, 1.033] |
| 64-none | 1.000 [1.000, 1.000] | 1.000 [1.000, 1.000] | 0.962 [0.956, 0.968] | 1.034 [1.029, 1.039] |
| 128-05 | 0.912 [0.880, 0.946] | 0.885 [0.858, 0.912] | 1.043 [1.023, 1.064] | 1.232 [1.203, 1.262] |
| 128-07 | 1.016 [1.010, 1.023] | 1.011 [0.998, 1.025] | 0.964 [0.956, 0.973] | 1.132 [1.115, 1.149] |
| 128-1 | 1.023 [1.011, 1.035] | 1.026 [1.018, 1.033] | 0.946 [0.938, 0.953] | 1.107 [1.095, 1.118] |
| 128-2 | 1.018 [1.008, 1.029] | 1.028 [1.017, 1.040] | 0.928 [0.922, 0.935] | 1.089 [1.077, 1.101] |
| 128-5 | 1.012 [0.998, 1.026] | 1.013 [0.993, 1.034] | 0.912 [0.905, 0.919] | 1.070 [1.055, 1.085] |
| 128-10 | 1.007 [0.997, 1.017] | 1.006 [0.992, 1.020] | 0.910 [0.904, 0.915] | 1.065 [1.054, 1.077] |
| 128-none | 1.008 [0.996, 1.020] | 1.012 [0.992, 1.032] | 0.912 [0.904, 0.921] | 1.070 [1.057, 1.084] |

Pooled over the 21 cells, seeds 1-10: 1.0051 [1.0013, 1.0088].

Pooled over the 21 cells, seeds 11-20: 1.0041 [1.0008, 1.0073].

Pooled over the 21 cells, seeds 1-20: 1.0046 [1.0023, 1.0068].

On seeds 11 to 20 the point estimate is worse by more than 0.5 % in 12 of 21 cells: 16-05, 16-07, 16-1, 64-07, 64-1, 64-2, 128-07, 128-1, 128-2, 128-5, 128-10, 128-none. The interval is below 1 in: 128-05.

## 7. The other 56 cells

| Cell | / present, seeds 1-10 | / present, seeds 11-20 |
|---|---:|---:|
| 16-07-log | 1.047 [1.030, 1.064] | 1.039 [1.025, 1.053] |
| 16-07-poisson | 1.000 [1.000, 1.000] | 1.000 [1.000, 1.000] |
| 16-07-weak | 1.008 [0.982, 1.034] | 1.015 [0.997, 1.033] |
| 16-07-outage | 1.025 [1.008, 1.043] | 1.013 [1.001, 1.026] |
| 16-07-drift | 1.040 [1.003, 1.078] | 0.869 [0.725, 1.041] |
| 16-07-loss | 0.961 [0.938, 0.986] | 0.970 [0.943, 0.998] |
| 16-07-queue8 | 1.040 [1.014, 1.067] | 1.040 [1.017, 1.064] |
| 16-2-log | 1.021 [1.013, 1.030] | 1.023 [1.019, 1.027] |
| 16-2-poisson | 1.000 [1.000, 1.000] | 1.000 [1.000, 1.000] |
| 16-2-weak | 0.983 [0.966, 0.999] | 0.988 [0.973, 1.004] |
| 16-2-outage | 1.002 [0.998, 1.006] | 1.004 [1.000, 1.009] |
| 16-2-drift | 1.007 [0.989, 1.025] | 1.027 [0.989, 1.067] |
| 16-2-loss | 1.004 [1.001, 1.008] | 1.003 [1.000, 1.006] |
| 16-2-queue8 | 1.002 [0.998, 1.006] | 1.003 [0.999, 1.007] |
| 64-05-log | 1.025 [1.005, 1.045] | 1.020 [1.007, 1.033] |
| 64-05-poisson | 1.001 [0.997, 1.006] | 1.001 [0.998, 1.003] |
| 64-05-weak | 0.980 [0.965, 0.995] | 0.974 [0.965, 0.984] |
| 64-05-outage | 0.999 [0.987, 1.012] | 0.998 [0.987, 1.009] |
| 64-05-drift | 1.004 [0.839, 1.202] | 0.879 [0.756, 1.021] |
| 64-05-loss | 0.923 [0.901, 0.945] | 0.930 [0.916, 0.945] |
| 64-05-queue8 | 1.157 [1.124, 1.191] | 1.174 [1.117, 1.233] |
| 64-1-log | 1.069 [1.064, 1.074] | 1.065 [1.060, 1.071] |
| 64-1-poisson | 1.001 [1.000, 1.002] | 1.002 [0.999, 1.006] |
| 64-1-weak | 1.061 [1.037, 1.087] | 1.062 [1.031, 1.094] |
| 64-1-outage | 1.020 [1.015, 1.025] | 1.031 [1.020, 1.041] |
| 64-1-drift | 0.978 [0.927, 1.032] | 1.023 [0.931, 1.126] |
| 64-1-loss | 1.023 [1.012, 1.034] | 1.011 [0.996, 1.026] |
| 64-1-queue8 | 1.048 [1.028, 1.068] | 1.053 [1.033, 1.075] |
| 64-2-log | 1.066 [1.061, 1.072] | 1.065 [1.058, 1.072] |
| 64-2-poisson | 1.000 [0.999, 1.002] | 1.002 [1.000, 1.005] |
| 64-2-weak | 0.965 [0.956, 0.973] | 0.972 [0.958, 0.985] |
| 64-2-outage | 1.007 [1.003, 1.011] | 1.011 [1.007, 1.014] |
| 64-2-drift | 1.104 [0.948, 1.284] | 1.030 [0.923, 1.150] |
| 64-2-loss | 1.004 [0.998, 1.010] | 1.006 [1.001, 1.010] |
| 64-2-queue8 | 1.007 [1.000, 1.015] | 1.012 [1.004, 1.021] |
| 128-07-log | 1.001 [0.986, 1.017] | 0.997 [0.982, 1.012] |
| 128-07-poisson | 1.004 [0.999, 1.009] | 1.003 [0.999, 1.007] |
| 128-07-weak | 1.036 [0.981, 1.093] | 1.079 [0.989, 1.178] |
| 128-07-outage | 1.011 [0.993, 1.030] | 1.006 [0.997, 1.015] |
| 128-07-drift | 0.979 [0.920, 1.042] | 0.965 [0.902, 1.032] |
| 128-07-loss | 0.924 [0.916, 0.933] | 0.928 [0.914, 0.942] |
| 128-07-queue8 | 1.198 [1.127, 1.273] | 1.142 [1.107, 1.177] |
| 128-2-log | 1.159 [1.135, 1.183] | 1.156 [1.130, 1.183] |
| 128-2-poisson | 1.002 [0.999, 1.006] | 1.003 [1.002, 1.004] |
| 128-2-weak | 1.071 [1.041, 1.102] | 1.064 [1.029, 1.100] |
| 128-2-outage | 1.028 [1.021, 1.035] | 1.025 [1.016, 1.034] |
| 128-2-drift | 1.134 [1.036, 1.241] | 1.206 [1.064, 1.368] |
| 128-2-loss | 1.016 [1.009, 1.023] | 1.016 [1.006, 1.025] |
| 128-2-queue8 | 1.045 [1.027, 1.063] | 1.081 [1.013, 1.154] |
| 128-none-log | 1.204 [1.160, 1.249] | 1.196 [1.154, 1.240] |
| 128-none-poisson | 1.004 [1.001, 1.006] | 1.002 [1.001, 1.003] |
| 128-none-weak | 1.127 [1.091, 1.164] | 1.106 [1.084, 1.128] |
| 128-none-outage | 1.000 [1.000, 1.001] | 1.010 [0.988, 1.032] |
| 128-none-drift | 0.927 [0.784, 1.096] | 1.083 [0.973, 1.205] |
| 128-none-loss | 1.010 [0.998, 1.023] | 1.010 [0.996, 1.024] |
| 128-none-queue8 | 1.015 [0.997, 1.032] | 1.023 [0.992, 1.054] |

Lost Beacons gain in three of eight cells (16 and 128 Clients at 0.7 %, 64 at 0.5 %: 3 to 8 % on seeds 11 to 20), weak links in 64-05 and 64-2 (3 %). The largest losses are spread periods without a limit (20 %), the queue of 8 at 0.5 and 0.7 % (14 to 17 %) and weak links without a limit (11 %). The known-times calendar was not tuned for these cells.

## 8. All variants tried, ratio to the present rule

Builds 2 to 4 on seeds 1 to 6, build 5 on seeds 1 to 10. Point estimates.

| Build and rule | 16-05 | 64-05 | 128-05 | 64-07 | 128-07 | 64-1 | 128-1 | 128-none | 16-07-loss | 64-05-loss | 128-07-loss | 64-05-weak | 64-05-log | 128-07-log | 64-05-drift | 128-2-drift |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 2: no price rule, places late, A 960 | 1.007 | 1.016 | 0.927 | 1.026 | 1.028 | 1.048 | 1.029 | 1.060 | 0.931 | 0.897 | 0.927 | 0.978 | 1.036 | 1.018 | 0.949 | 1.058 |
| 2: same, A 480 | 1.010 | 1.010 | 0.932 | 1.020 | 1.025 | 1.039 | 1.038 | 1.048 | 0.937 | 0.910 | 0.920 | 1.020 | 1.044 | 1.000 | 0.979 | 1.029 |
| 3: places early, no price rule | 0.993 | 0.999 | 0.896 | 0.998 | 1.004 | 1.007 | 1.013 | 1.024 | 0.920 | 0.905 | 0.924 | 0.982 | 1.043 | 1.147 | 0.968 | 1.136 |
| 3: only if Beacon gap >= 8 frames | 0.993 | 0.999 | 0.896 | 0.998 | 1.004 | 1.007 | 1.013 | 1.000 | 0.920 | 0.905 | 0.924 | 0.982 | 1.043 | 1.147 | 0.968 | 1.041 |
| 4: table from the end, no price rule | 0.995 | 0.988 | 0.925 | 1.005 | 1.014 | 1.008 | 1.028 | 1.028 | 0.919 | 0.891 | 0.936 | 0.960 | 1.060 | 1.086 | 0.890 | 1.216 |
| 4: price rule, A 960 | 1.020 | 0.999 | 0.920 | 1.016 | 1.017 | 1.025 | 1.031 | 1.029 | 0.946 | 0.912 | 0.937 | 0.957 | 1.065 | 1.086 | 0.959 | 1.182 |
| 4: A 480 | 1.024 | 1.003 | 0.916 | 1.019 | 1.010 | 1.028 | 1.016 | 1.018 | 0.955 | 0.916 | 0.925 | 1.015 | 1.063 | 1.056 | 0.935 | 1.243 |
| 4: A 240 | 1.014 | 1.003 | 0.972 | 1.026 | 1.008 | 1.019 | 1.009 | 1.004 | 0.956 | 0.999 | 0.947 | 1.052 | 1.063 | 1.050 | 0.969 | 1.206 |
| 5: price rule, 8 grants | 1.032 | 1.010 | 0.901 | 1.027 | 1.020 | 1.022 | 1.027 | 1.019 | 0.953 | 0.914 | 0.928 | 0.983 | 1.033 | 1.026 | 1.009 | 1.171 |
| 5: price test with repeats | 1.030 | 1.005 | 0.903 | 1.019 | 1.021 | 1.022 | 1.027 | 1.019 | 0.953 | 0.917 | 0.929 | 0.977 | 1.034 | 1.026 | 0.999 | 1.171 |
| 5: A 480 | 1.032 | 1.010 | 0.912 | 1.024 | 1.004 | 1.030 | 1.018 | 1.008 | 0.960 | 0.923 | 0.922 | 1.015 | 1.030 | 1.012 | 0.982 | 1.130 |
| 5: 4 grants | 1.015 | 1.007 | 0.912 | 1.020 | 1.016 | 1.026 | 1.023 | 1.008 | 0.961 | 0.923 | 0.924 | 0.980 | 1.025 | 1.001 | 1.004 | 1.134 |

Build 1 ran in five single runs only (seed 1) and is not in the table. Reading across builds is weak evidence: builds 2 to 4 had six seeds. Build 3 with the rule "only if the smallest Beacon needs 8 frames or more" had smaller losses in the plane than the last build, but was 4 % and 15 % older with spread periods. It was not tested on seeds 11 to 20, and I do not propose it.

## 9. Why it fails

1. **The gain needs mass.** Feedback, header and grants are paid in each Beacon. Outside 0.5 % with 128 Clients and lost Beacons even free entries give 0 to 3 % in the plane, so any loss of flexibility shows.
2. **A frozen SF hurts fast Clients.** `CONFIRMED` in one run (64-1, seed 1): the 48 slow Clients go from 0.509 to 0.514, the 16 fast ones from 0.640 to 0.717. The four worst fast Clients (0.62 to 0.74 before, 0.87 to 1.00 after) transmit 30.8 to 30.9 s/h, the ceiling of their own limit, instead of 15 to 28. That fits one SF step too high for the whole lifetime. The code lowers the SF only at a renewal. That this SF rule is the main cause is PLAUSIBLE; no build tested the repair.
3. **Off-grid periods collide.** With spread periods the places of two Clients meet sooner or later. Many fast Clients found no place (48 of 128 without a grant in one run of build 3), and the leased part took time from their table slots.
4. **The price rule reacts to single Beacons.** One table that leaves a sample out starts grants of up to 4 h. At 1 % (64-1, seed 1) 98 % of the tables were complete and still 32 grants stood in the mean. So cells with a cheap Beacon are identical only if no table was ever incomplete.
5. **Drift.** The oracle had 4 to 11 % at A = 960 s with wide intervals. The prototype shows no gain there, and 13 % older data with 128 Clients at 2 %. Cause not studied.

## 10. Checks

- **Default off.** Build 4 against the engine of the frozen commit: 77 cells, seed 1, arm v9: all output files equal apart from the three host times (`select_us_mean`, `select_us_max`, `wall_s`). Last build: the same comparison with the arms v9, v8 and calendar, 231 pairs, 0 different.
- **Invariant.** The two checks of Section 4 were active in all runs from build 1 on, and no run stopped.
- **Load rule.** One comparison of 77 pairs and some single diagnostic runs went without the lock.
- **Checked by its author only.**

## 11. What firmware, wire and tests would need (if it is ever taken up)

- **Wire:** a new wire version, the fields of Section 2 with a code point for "no grants", a second frame layout, one more DATA bit, ACK of a leased packet by place and frame.
- **Gateway:** for each Client the present and the replaced grants, a search for free places, listening in leased places during a pause, an empty leased part for A after a restart.
- **Client:** the grant in RAM, deleted at a new boot or session; the age check before each packet; at most one packet in a frame, because the frame number is part of the nonce.
- **Tests:** missed change, missed grant, replayed Beacon, reboot of each side, frame rollover, two Clients with periods off the grid, clocks at +100 and -100 ppm, `wait_bound.py` with the new load. The Python and native test suites were not run on this branch.

## Not checked

Clock drift other than 0, Gateway restarts, Proposition 3 with grants, energy, any board. The final setting has no held-out confirmation.
Rows of all runs: `<SCRATCH>/rows.csv` (last build: label `P1g4`), not in the repository.
