# Fairness of the model and of the baselines, after the run

Exploration of iteration 092, made after the confirming run by one reviewer. `MODEL`, seeds 1 to 20, no seed of the confirming runs. No correction for the number of comparisons.
Every value is the ratio of ages, adaptive schedule divided by the other design, with the paired 95 % interval. Below 1 the adaptive schedule is younger.
Commit `9e9f41b798eb0b884168ecc125eb262ed541000f` holds the switches in the engine, and the programs with their output in `tools/experiments/exploration-092/`.
The switches are not in the engine of later commits. "The study" is the confirming run of iteration 090. A repair that is named here is a proposal.

**Packet length** (`x_len_per`: reception probability to the power of length / 81 B; calendar retuned on seeds 1 to 6; test seeds 7 to 20):

| Cell | Equal for all lengths | Length-dependent | Other review |
|---|---|---|---|
| 128, 1 % | 0.923 [0.919, 0.927] | 0.938 [0.930, 0.947] | 0.923 to 0.930 |
| 64, 1 % | 0.979 [0.971, 0.986] | 0.983 [0.975, 0.991] | not given |

Same direction as the other review and the sign holds. My shift at 128 is larger (0.015 against 0.007). The normalization and the tuning may differ; I did not compare them. 

**Calendar charged for clock error** (guard = 2 x hold x 100 ppm). (a) hold 1 h, guard 720 ms. (b) hold tuned over 90 to 1,800 s with its own guard. Weight and SF step retuned, 2 repeats. Tuned on seeds 1 to 10 after a screen on 1 to 3, tested on 11 to 20.

| Cell | Study calendar | (a) | (b) | Hold (b), s | b / study |
|---|---|---|---|---:|---|
| 64, 0.5 % | 1.020 [1.005, 1.035] | 0.927 | 1.001 [0.992, 1.010] | 480 | 1.018 |
| 64, 0.7 % | 1.003 [0.991, 1.014] | 0.889 | 0.984 [0.979, 0.989] | 480 | 1.019 |
| 64, 1 % | 0.984 [0.976, 0.991] | 0.862 | 0.974 [0.969, 0.979] | 240 | 1.010 |
| 64, 2 % | 0.977 [0.971, 0.983] | 0.845 | 0.973 [0.969, 0.977] | 150 | 1.004 |
| 64, 5 % | 0.970 [0.964, 0.976] | 0.843 | 0.970 [0.965, 0.975] | 90 | 1.000 |
| 64, 10 % | 0.968 [0.962, 0.974] | 0.841 | 0.968 [0.963, 0.973] | 90 | 1.000 |
| 64, none | 0.968 [0.962, 0.974] | 0.842 | 0.968 [0.963, 0.973] | 90 | 1.000 |
| 128, 0.5 % | 1.166 [1.120, 1.214] | 0.971 | 1.140 [1.094, 1.187] | 480 | 1.023 |
| 128, 0.7 % | 0.952 [0.946, 0.958] | 0.777 | 0.936 [0.933, 0.940] | 240 | 1.017 |
| 128, 1 % | 0.924 [0.920, 0.929] | 0.735 | 0.914 [0.911, 0.917] | 150 | 1.012 |
| 128, 2 % | 0.906 [0.899, 0.914] | 0.715 | 0.899 [0.889, 0.908] | 150 | 1.008 |
| 128, 5 % | 0.900 [0.892, 0.909] | 0.710 | 0.897 [0.888, 0.906] | 90 | 1.004 |
| 128, 10 % | 0.903 [0.894, 0.912] | 0.712 | 0.900 [0.890, 0.909] | 90 | 1.004 |
| 128, none | 0.903 [0.894, 0.912] | 0.712 | 0.900 [0.891, 0.909] | 90 | 1.004 |

| Cell | Loss: study | Loss: (b) | b / study | Drift: study | Drift: (b) | b / study |
|---|---|---|---:|---|---|---:|
| 16, 0.7 % | 1.074 | 1.081 [1.047, 1.116] | 0.993 | 1.724 | 1.527 [1.123, 2.076] | 1.129 |
| 16, 2 % | 0.984 | 1.005 [0.990, 1.021] | 0.978 | 1.676 | 1.405 [1.068, 1.848] | 1.193 |
| 64, 0.5 % | 1.168 | 1.153 [1.123, 1.184] | 1.013 | 1.656 | 1.426 [1.136, 1.790] | 1.162 |
| 64, 1 % | 1.015 | 1.017 [1.004, 1.029] | 0.998 | 1.542 | 1.324 [1.140, 1.538] | 1.164 |
| 64, 2 % | 0.973 | 0.988 [0.982, 0.994] | 0.985 | 1.456 | 1.236 [0.997, 1.533] | 1.178 |
| 128, 0.7 % | 1.104 | 1.082 [1.059, 1.105] | 1.021 | 1.925 | 1.654 [1.349, 2.028] | 1.163 |
| 128, 2 % | 0.952 | 0.953 [0.945, 0.961] | 0.999 | 1.518 | 1.323 [1.118, 1.565] | 1.148 |
| 128, none | 0.946 | 0.957 [0.954, 0.959] | 0.988 | 1.595 | 1.364 [1.157, 1.609] | 1.169 |

- Main result against the study's calendar design: **stays, and is slightly stronger at 1 and 2 %** (by 0.4 to 1.0 points); equal within 0.4 points above that. Use (b), not (a): nobody would keep a 720 ms guard.
- "The current choice favors the calendar" is **right in the plane** (0 to 2.3 %; no measurable effect with 64 Clients at 5 % or more) and with drift (13 to 19 %). It is **wrong in the loss cells**, see F6.

## Limits of the main result

**F1. The sign depends on the load at 1 %, and the plan never varies the load per Client. CONFIRMED.** `tools/v9_study.py` COMMON fixes 20 % of Clients at 60 s; the only other mix keeps the same expected rate.

| 1 %, test seeds 7 to 20 | 64 Clients | 128 Clients |
|---|---|---|
| Half at 60 s, half at 900 s | 0.970 [0.963, 0.977] | **1.382** [1.351, 1.415] |
| All 60 s | **1.471** [1.447, 1.496] | **2.690** [2.642, 2.738] |
| All 300 s | 0.957 | 0.877 |
| All 900 s | 0.983 | 0.952 |
| 30/600 s | 0.983 | 0.943 |
| 120/1,800 s | 0.990 | 0.954 |
| 61/907 s | 0.976 | 0.926 |

At 128 and all 60 s the demand is 32 slots in 15 s; the Beacon can announce at most 17.1 (Section 4), so this is overload by condition (3). Without a limit (seeds 1 to 20, calendar 2 repeats, weight 0.5): half at 60 s 0.912 (64) and 0.967 [0.908, 1.029] (128); all 60 s 0.828 (64) and **1.723** (128). Repair: put the load next to N in the headline, and add a load axis.

**F2. 10 % loss of DATA removes the gain, and the SF loss correction is the cause. CONFIRMED.** The study's loss cell removes Beacons and adds blockage; no cell has DATA loss that is independent of the SNR.

| 1 % | 64 | 128 |
|---|---|---|
| 10 % DATA loss | **1.056** [1.035, 1.077] | 0.997 [0.984, 1.009] |
| 10 % Beacon loss | 1.008 [0.995, 1.022] | 0.979 [0.963, 0.996] |
| Both | **1.167** [1.130, 1.205] | **1.118** [1.091, 1.145] |

With `v8_outer_loop=0` and 10 % DATA loss the adaptive age falls by 6.7 % in both cells (0.615 to 0.574, 0.631 to 0.589; seeds 1 to 20), below the study-type calendar at 0.585 and 0.635. The rule reads loss that no SF can repair as a weak link and takes longer packets. Repair: report it, and bound the correction when the measured SNR has margin.

**F3. External interference reverses the result at every level tried. CONFIRMED in a simple model.** Poisson bursts on the common channel, any overlap destroys the packet, no capture.

| Busy share, burst, 1 % | 64 | 128 |
|---|---|---|
| 5 %, 0.5 s | 1.253 [1.198, 1.312] | 1.286 [1.237, 1.336] |
| 10 %, 0.5 s | 1.416 | 1.649 |
| 20 %, 0.5 s | 1.976 | 3.661 |
| 10 %, 5 s | 1.240 | 1.229 |
| 10 %, 0.1 s | 3.296 | 9.535 |

Without the SF loss correction 10 % still flips at 64 Clients (0.700 against 0.604). A likely reason is that one lost Beacon of up to 237 B silences the table for a whole span, while the calendar holds. No capture is pessimistic, most of all for the 0.1 s bursts. Section 12 says there is no other network, but not that the sign is this sensitive. Repair: say so there and in Section 10.

**F4. The result needs the 3 dB start margin. CONFIRMED.** Real thresholds shifted against both designs (`x_thr`), 1 %:

| Change | 64 | 128 |
|---|---|---|
| +1.5 dB | **1.041** [1.010, 1.073] | 1.018 [0.981, 1.057] |
| +3 dB | **2.012** [1.518, 2.668] | **4.122** [2.914, 5.832] |
| -1.5 dB | 0.965 | 0.907 |
| Fading 0 dB | 0.977 | 0.921 |
| Fading 2 dB | 1.001 [0.989, 1.012] | 0.949 |
| Fading 3 dB | 0.976 | 0.951 |
| Fading 5 dB | **1.043** [1.029, 1.057] | **1.028** [1.001, 1.055] |
| Decoder width 1.5 dB | 0.997 [0.985, 1.009] | 0.944 |

SF10 Clients start 0.5 dB above the SF9 threshold of the Beacon, so they lose it first (inferred, not isolated). The 3 dB value at 64 is lower than at 2 dB because the calendar's SF step came from only 6 seeds; against the better calendar of F5 it is 1.017. Payload 16 B: 0.977 and 0.920. Payload 64 B: 0.968 and 0.914. Payload does not change the sign.

**F5. The calendar is built on the old 15 s frame, and the report does not say so. CONFIRMED.** Three handicaps: `v8_schedule.inc` uses `kAdaptivePeriodUs` for it against 7.5 s for the adaptive frame; `weightedCalendar()` gives a Client at most one slot per frame; `calendarUs()` keeps about 1.64 s of each 15 s (11 %) for a sync, its check and the next signature, also in frames without a sync. My calendar has 7.5 s frames, sync time only where a sync is sent, several slots per frame, and slots by period^-0.5 x slot^-0.5. Tuned on 1 to 10, tested on 11 to 20:

| Cell | Study calendar | Better, no guard as in the study | Better, own guard and tuned hold |
|---|---|---|---|
| 16, 1 % | 1.000 | **1.034** [1.024, 1.044] | **1.029** [1.018, 1.039] |
| 16, 2 % | 1.004 | not checked | **1.032** [1.023, 1.042] |
| 16, none | 0.991 | **1.025** [1.019, 1.031] | **1.021** [1.015, 1.027] |
| 64, 0.7 % | 1.003 | 1.013 [1.006, 1.020] | 0.992 [0.984, 0.999] |
| 64, 1 % | 0.984 | 0.995 [0.992, 0.998] | 0.985 [0.981, 0.988] |
| 64, 2 % | 0.977 | 0.987 | 0.976 [0.969, 0.983] |
| 64, none | 0.968 | 0.979 | 0.969 [0.963, 0.974] |
| 128, 0.7 % | 0.952 | 0.974 | 0.954 [0.949, 0.959] |
| 128, 1 % | 0.924 | 0.949 [0.945, 0.953] | 0.933 [0.930, 0.935] |
| 128, 2 % | 0.906 | 0.924 | 0.911 [0.902, 0.919] |
| 128, none | 0.903 | 0.927 | 0.911 [0.903, 0.919] |

The missing guard and the poor frame nearly cancel at 64 and 128 Clients, so the headline survives. With 16 Clients the calendar is 2 to 3 % younger, against "within 2 %" and the ratios of 0.98 to 1.00 in Section 9. Repair: state the 15 s frame in Table 3, correct the 16-Client text, and use this calendar as the baseline in the next run.

**F6. Hold time is an untuned setting, and the 1 h hold hurts the calendar in the loss cells. CONFIRMED.** Sections 8 and 12 say it favors the calendar. Same frozen setting, no guard, only the hold changed, calendar / study calendar, seeds 1 to 20: 16 at 2 % 0.978 (150 s), 64 at 1 % 0.991 (300 s), 64 at 2 % 0.983 (150 s), 128 at 2 % 0.993 (300 s), 128 without limit 0.986 (150 s). A likely reason: a blocked Client that stops keeps its repeats for later. In the H2 cells the adaptive schedule stays younger, but 64 at 2 % shrinks to 0.988 (b), and 0.991 [0.985, 0.996] against the better calendar. Repair: limit the sentence to the plane and drift.

**F7. No ALOHA baseline has carrier sense. CONFIRMED for an ideal case only.** ALOHA with perfect sensing where all Clients hear each other is younger than the adaptive schedule (seeds 1 to 20): 16 at 1 % 1.055, 64 at 1 % 1.068 [1.062, 1.075], 128 at 1 % 1.081 [1.072, 1.090], 64 and 128 without limit 1.038. With half of the pairs hidden, the adaptive schedule wins at 128 (0.775 at 1 %, 0.743 without limit). The half-hidden runs with 16 and 64 at 1 % are unstable (tuned on 2 seeds) and prove nothing. The ideal case is an upper bound: no detection time and no missed detection. Repair: write "ALOHA without carrier sense" in the abstract and conclusion.

## S3

**F8.** The known-sampling-time calendar is called a reference "that no installation has" (`v8_schedule.inc`, comment of `phaseCalendar`). A Client that takes its own samples by timer, which the announcement needs, could also sample just before a fixed slot. The headline therefore holds for sampling times that the network cannot choose. State this. Even phases instead of random ones change the adaptive age by about 0.1 % (seeds 1 to 20).

## Not checked

- The better calendar at 5 % and 10 %, and the sensitivity runs at limits other than 1 % (except F1 and F7 without limit). F1 to F4 used the study's calendar without a clock guard.
- Sensitivity of ALOHA to F1 to F4. ALOHA with SF zones in time. More than 4 sends with carrier sense.
- A real clock error in the engine; guards were charged, not exercised. 
- Interference that differs between the Gateway and the Clients.
