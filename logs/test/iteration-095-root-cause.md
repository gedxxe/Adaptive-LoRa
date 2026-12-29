# Why the schedule loses under joint disturbances

Gate G1 of iteration 095, 29 December 2026. Evidence class MODEL, exploratory. Written and checked by one agent. A second reader has not repeated it yet.

The scenarios are the 40 of plan 8, with the calendar settings of plan 8 and the development seeds 734109200 to 734109203. The seeds of plan 8 are not used.
A run idealizes one mechanism in a copy of the study engine. These switches give a Client knowledge that no real Client has. They show where the age comes from, and they are not repairs.
[Rows](iteration-095-root-cause-rows.csv.gz) (1,760 runs), [patch with the switches and scripts](iteration-095-root-cause.patch) for commit `1776386`. Without switches the patched engine gave
the files of the original engine in 8 of 8 runs. 44 rows were repeated from a clean checkout, and all were equal.

## Result

Ratio of the mean normalized age to the calendar. The value is the geometric mean, with a 95 % bootstrap interval over the 20 profiles. Headline: P11 to P20.

| Case | Length off | Length on | Both | Both, headline | Loss explained |
|---|---:|---:|---:|---:|---:|
| Schedule | 1.418 | 1.740 | 1.571 [1.384, 1.781] | 1.416 [1.256, 1.588] | |
| A. A Client keeps its slots for 2 h after its last Beacon | 1.080 | 1.337 | 1.202 [1.075, 1.347] | 1.086 [0.989, 1.182] | 59 % |
| A and B. It is confirmed with the first Beacon it hears | 0.984 | 1.172 | 1.074 [0.964, 1.197] | 0.993 [0.919, 1.066] | 84 % |
| A, B and C. A Beacon is as easy to receive as the sync of the calendar | 0.984 | 0.950 | 0.967 [0.868, 1.077] | 0.917 [0.850, 0.985] | 107 % |
| All but A | 1.398 | 1.385 | 1.392 [1.247, 1.556] | 1.289 [1.162, 1.423] | 27 % |
| All but B | 1.080 | 1.099 | 1.089 [0.977, 1.214] | 0.991 [0.912, 1.065] | 81 % |
| The Gateway knows the true SNR when it chooses the SF | 1.426 | 1.745 | 1.577 [1.397, 1.784] | 1.420 [1.269, 1.573] | -1 % |
| Every Beacon is heard | 0.754 | 0.658 | 0.704 [0.589, 0.830] | 0.649 [0.522, 0.783] | 178 % |
| The calendar, with a hold of 240 s | 1.334 | 1.323 | 1.328 [1.239, 1.423] | 1.221 [1.144, 1.295] | cause put into the calendar |
| The calendar, with a hold of 120 s | 1.519 | 1.505 | 1.512 [1.387, 1.649] | 1.353 [1.249, 1.445] | cause put into the calendar |

Loss explained is the part of the mean log ratio that is gone. A includes that the Client does not use the open slots at SF9 while it keeps its slots, and that its time reference lives for 2 h instead of 1 h.

## Five whys

| Why | Answer | Run that could have shown it wrong | Status |
|---|---|---|---|
| 1. Why are the data older? | 99 % of the excess comes from links less than 1 dB above the SF9 threshold of the Beacon. That is 21 % of the time. Above 3 dB both arms are equal (1.25 and 1.26 periods). | Age counted by the state of the link | Shown |
| 2. Why there? | These Clients miss most Beacons: 59 to 72 % are lost around the threshold, 88 to 96 % at 1 to 2.5 dB below it. DATA at SF10 still arrives there. The SF choice is not the cause. | Every Beacon heard: the loss is gone. True SNR for the SF: no change. | Shown |
| 3. Why does a missed Beacon cost so much more than in the calendar? | **Root A.** A slot is valid only for the span of the Beacon that announced it. The calendar goes on for 1 to 2 h without a sync. The Client falls back to shared slots at SF9, the SF that does not work on its link. | Slots kept: 1.571 to 1.202. Hold of the calendar cut to 240 s: it loses 1.328 against itself. | Shown in both directions |
| 4. Why does it not recover when the link comes back? | **Root B.** After an hour without a Beacon the Client starts again: two Beacons in a row and an echo of its own packet, all over the weak direction. | With A in place, confirmed at once: 1.202 to 1.074. | Shown. The parts are not separated. |
| 5. Why does it hear fewer Beacons than the calendar hears syncs? | **Root C.** The Beacon lasts 0.96 s in the mean, the sync 0.62 s. If reception falls with the length, 4 % instead of 8 % arrive below the threshold. | Same length for reception: 1.172 to 0.950 with length loss, no change without it. | Shown, for the model of length loss only |

**The assumption under A to C.** The design treats a missed Beacon as a rare, single event, and offers a way over one gap ([ADR-114](../../docs/en/DECISIONS.md#adr-114--wire-v9-one-beacon-gives-the-slots-of-a-span-of-frames),
rescue slot in ADR-120). With drifting links it is a state that lasts for hours: the Beacon at SF9 needs 2.5 dB more than DATA at SF10, so the downlink ends before the uplink. The loss needs both, a Beacon that is not heard and a slot that depends on it. Removing one of them is enough.

**Read backwards.** Without the four disturbances 94 % of the time is above 3 dB, 99 % of the Beacons arrive there, and the schedule wins with 0.719 (seeds 734109100 to 734109102). The switches A and B hardly change that (0.711), and the calendar with a hold of 240 s stays at 1.010.
The same chain explains the win and the loss.

## Limits

- With all three causes idealized the schedule is level with the calendar over all scenarios, not better: 0.967 [0.868, 1.077], and older in 18 of 40. A real repair reaches less. The profile P01 (128 Clients, 0.35 %) stays at 1.8 to 1.9 for a reason that is not traced.
- A was refused before for all Clients (ADR-119), because kept slots cost the others. In a separate run on seeds 734109100 to 734109103 without length loss, A and B only for links less than 1 dB above the threshold gave 1.097, for all links 1.015, against 1.459 before.
- "Every Beacon is heard" also helps Clients out of range, which no repair can do.
- The clock error is zero in these runs. Two hours without a Beacon at 20 ppm are 144 ms, more than the present guard of 48 ms.
- The link walk is an assumption of the model. How long real links stay below the threshold is NOT MEASURED.
