# Research question and contribution

[Home](../../README.md) · [Mode comparison](SCHEDULER_COMPARISON.md) · [Results](RESULTS.md) · [Experiments](EXPERIMENTS.md) · [Claims](CLAIMS.md) · [References](../references/README.md)

**Adaptive TDMA Group Selection from Poll Outcomes in Airtime-Constrained
Single-Radio LoRa**

One Gateway with one half-duplex SX1262 serves up to 128 meters. It can
poll only a few of them in one 15 s frame, and it does not know which of
them hold a new reading. The study asks which Clients to poll next, using
only what earlier polls returned.

## Research questions

| | Question | Answer so far | Evidence |
|---|---|---|---|
| RQ1 | Does Freshness Mode keep the data younger than Rotation Mode with the same frame, security and airtime limits? | Yes in 46 of 48 scenarios with fixed SFs, by 4.1 to 28.4 %. Yes in 16 of 17 with adaptive SF. Yes in 12 of 12 tests of the production state machines. | `MODEL`, `HOST_SM` |
| RQ2 | What does it cost? | A longer worst wait. With 128 SF7 Clients the longest gap was 86 sent frames against 43. The bound is $`R+N-1`$ sent frames. The service test at 1 % duty failed for both modes. | `ANALYTICAL`, `MODEL` |
| RQ3 | When does learning the demand help? | It helps when reporting periods differ and no duty rule applies. Under 1 % duty with 64 or 128 Clients the demand weight did not help. | `MODEL` |
| RQ4 | Do the answers hold on air? | NOT MEASURED. The test is [B13](../agents/BACKLOG.md#bench-work). | none |

RQ4 needs more Clients than fit in one frame. At 32 B that is four SF7
Clients or two SF10 Clients next to the Gateway. A pair of boards can
measure timing, delivery and range, and it cannot compare the modes.

## What is new

The parts below are known. Age-based index rules, scheduling with arrivals
that the receiver cannot see, polling with unknown queue state and TDMA
over LoRa all have earlier work, listed in the next section.

We did not find earlier work with this combination (search of
26 December 2026, no systematic review):

1. **Demand and link quality learned from poll outcomes alone.** The
   Gateway estimates the reporting rate and the delivery probability of
   each Client from three events: no Request, Request without DATA, and
   accepted DATA. A silent poll can mean "no new reading" or "packet
   lost". No field is added to the packets and Clients send no empty reply.
2. **A group per frame under the exact airtime reservation.** The rule
   selects several Clients together. The group must fit a 15 s calendar
   with signed control, retries, guards and a different SF for each Client,
   on one radio, and the Gateway's duty budget must admit the frame.
3. **A bounded wait.** Every Client is polled again within $`R+N-1`$ sent
   frames. A saturation guard stops the estimator from starving a Client
   that is polled rarely.
4. **Evidence from the firmware itself.** The model and the host tests
   link the production selector, calendar and airtime accountant. The
   plans were registered before the runs, and results against the rule
   are reported.

The claim is limited to this combination and to the stated evidence. It
is not a claim of an optimal rule.

## Closest work

Papers marked with a star were opened in full text and searched for the
points in the table, not read from start to end. The others rest on their
bibliographic record (checked 10 December 2026). Read them in full before
a submission.

| Work | What it does | What differs here |
|---|---|---|
| Kadota et al., 2018. [DOI](https://doi.org/10.1109/TNET.2018.2873606) | Max-Weight index for age over unreliable links, one transmission per slot. | Source of the squared-age gain. Here one decision fills a frame with several Clients of unequal cost. |
| Kadota and Modiano, 2021. [DOI](https://doi.org/10.1109/TMC.2019.2959774) | Age with random arrivals. The index uses the age of the waiting packet. | Here that age is estimated from past polls. |
| \* Hsu, Modiano, Duan, 2020. [DOI](https://doi.org/10.1109/TMC.2019.2936199) | Whittle index for random arrivals, with an online version that averages observed arrivals. | Here the Gateway does not see arrivals. |
| \* Gong et al., GLOBECOM 2020. [DOI](https://doi.org/10.1109/GLOBECOM42002.2020.9348022) | Uplink with partly observed arrivals as a POMDP. One node per slot. | We found no estimation of the arrival rate there. No LoRa calendar, simulation only. |
| \* Shao et al., 2022. [DOI](https://doi.org/10.1109/TCOMM.2021.3123362) | Greedy policy when the age at the sensors is hidden. One sensor per slot, all sensors watch one object. | Here each Client has its own data. |
| \* Liu, Wang, Chen, 2024. [arXiv](https://arxiv.org/abs/2401.02218) | Several devices per slot through multi-antenna reception, hidden arrivals. | One antenna and serial slots. The group is limited by airtime. |
| \* Kadota, Rahman, Modiano, WiFresh, 2020. [arXiv](https://arxiv.org/abs/2012.14337) | Polling with a Max-Weight rule on real Wi-Fi hardware. An empty source answers with an empty packet. | Closest system. There a silent poll means a loss. Here silence is ambiguous, because an empty reply costs LoRa airtime. |
| LoRaHART, 2025. [DOI](https://doi.org/10.4230/LIPIcs.ECRTS.2025.10) | Hardware-aware real-time TDMA for LoRa. | Uses a concentrator that receives in parallel. |
| TS-LoRa, 2020. [DOI](https://doi.org/10.1016/j.comcom.2020.01.056) · RTPL, 2024. [DOI](https://doi.org/10.1145/3702209) · FREE, 2020. [DOI](https://doi.org/10.1109/JIOT.2019.2949918) | Time slots, deadlines or bulk collection over LoRa. | The node set, traffic or deadlines are inputs. They do not learn whom to poll. |
| TS-VP-LoRa, 2022. [DOI](https://doi.org/10.1016/j.comcom.2022.06.043) · ATS-LoRa, 2024. [DOI](https://doi.org/10.1109/TII.2024.3417308) · Soy, 2023. [DOI](https://doi.org/10.1016/j.simpat.2023.102755) | Slot size, frame size or SF choice. | They answer a different question and are used for the frame design. |
| Jiang, 2020. [DOI](https://doi.org/10.1109/ITC3249928.2020.00014) | Round-robin is close to optimal for age with HARQ over unequal channels. | Reason to keep Rotation Mode as the baseline. |

Theory used in the text: Age of Information
[(Kosta et al., 2017)](https://doi.org/10.1561/1300000060), restless
bandits [(Whittle, 1988)](https://doi.org/10.2307/3214163) and the
complexity of the exact problem
[(Papadimitriou and Tsitsiklis, 1999)](https://doi.org/10.1287/moor.24.2.293).

## What speaks against the rule

A paper has to report these results next to the gains.

- Under a duty limit an unacknowledged ALOHA baseline has a much lower
  age than every scheduled rule: 2.34 against 53.07 with 128 Clients at
  1 %. Each Client spends its own budget, while every scheduled frame
  spends the Gateway's. ALOHA gives no acknowledgment or authenticated
  schedule.
- A rule that knows the reporting periods (`MAX_NORM_AGE`) has a lower age
  in 9 of 17 scenarios.
- Under a 10 % duty budget Freshness Mode is older, 1.602 against 1.478.
- With 32 Clients and a Gateway restart the longest gap rose from 31,006
  to 32,294 s.
- At 1 % duty and SF10 no rule can serve 128 Clients in eight hours. One
  sweep needs 438.6 s of Gateway airtime and 288 s are allowed.

[Numbers and sources](RESULTS.md)

## Next evidence

1. Bench: radio timing, conducted path and delivery on one pair (B3, B10).
2. Air: Rotation Mode and Freshness Mode on the same Clients, places and
   payload, alternated in time (B13).
3. Model: control airtime as a separate factor, because the signed
   control packets set the capacity under a duty rule (H19).
