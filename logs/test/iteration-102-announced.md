# What the announced sampling times are worth

31 December 2026. Evidence class `MODEL`. Development runs on used networks, no verdict rule. On air: NOT MEASURED. Read by a second agent, which recomputed the tables from the rows and read the patch, without an engine run.

**Answer.** With the announced times v11 has younger data than with the firmware's rules for a Client that announces nothing: 0.964 [0.948, 0.980] in the joint networks with eight records, 0.922 [0.907, 0.937] with the newest sample only, 0.922 [0.910, 0.934] in the basic networks. If the length also comes from the airtime-based rule, the ratios are 0.927 [0.913, 0.941], 0.894 [0.879, 0.909] and 0.918 [0.906, 0.929]. With the airtime-based length in both arms the announcements and the rules that go with them keep a gain, 0.943, 0.931 and 0.917. So the choice of the length does not explain it alone. Which of these rules brings it was not separated: the times of the slots, the open slots kept free, the repeats or the handling of losses.

## Arms

The arms were written down in commit `b2f56a51` before the first run, and none was changed.

| Arm | Announced times | Length of the span |
|---|---|---|
| `v11` | as in the firmware | as in the firmware |
| `blind` | none: every DATA carries the value 0, "no next time" | as in the firmware |
| `blind_air` | none | `air_full` of the [test of the length](iteration-102-span.md): the shortest span for which the airtime limit allows a Beacon with a nominal full table |

- The value 0 is what the firmware sends when the application sets no next time (`PayloadPort::spanHint()`). The Gateway then takes the Client for an irregular one: it learns the mean rate from the record numbers and arrival frames, gives slots at even distances to Clients with a mean period up to 32 frames, and keeps more open slots free for the others. No new rule is added. The byte stays in the packet, so its length does not change.
- The Clients still sample with a fixed period. So the arms measure the announcement together with the rules that the firmware has for a Client without one, and that includes the open slots. Another rule for periodic Clients without an announcement could do better.
**What else changes without an announcement.** All of it is code that the firmware has for irregular Clients:

- Slots: none stands right after a known sample. Clients with a mean period up to 32 frames get slots at even distances, the others a slot by the index or none.
- No entry repeats at a known period, and after the first DATA of each Client the compact list is not used.
- Losses: an empty slot counts only after three expected samples and a Client is silent after four, against one due sample and two. So the SF rises later after losses, probes start later and the rescue rule can change. The rule that takes back a span without any answer never acts.
- The rate is a mean over the intervals of arrival, with a weight of 0.125 to 0.5 by the distance of the record numbers.
- Order: the chance of a due sample and the weight for past delivery enter the priority in another way. A Client with a steady rate can get a slot before its rest at SF10 has passed, and the transmit check of the Client still applies. Spare slots for old records follow the changed silence.
- Open slots: the planner keeps some free for these Clients.
- Length: in `blind` the rule is that of the firmware, but it counts other needs and slots, so the lengths differ from `v11` as well. In `blind_air` the length reads no sampling time and no estimated period, only the limit, the shortest SF of DATA at present and the size of the last feedback. The last two depend on what happened before. The mean rates still fill the table.

- The two reserved open slots of a frame stay in all arms. The additional open slots kept free, and the share of accepted DATA that comes through open slots, are counted in each run.
- The flag for waiting older records stays as it is in all arms.

Networks, queues, seeds and metric as in the [test of the length](iteration-102-span.md): 20 joint networks with eight records and with the newest sample only, 14 basic networks with 64 and 128 Clients, seeds 902001 to 902012, ratio of the mean age, geometric mean over the networks, 95 % Student t interval over the paired seeds, not adjusted. The arm `air_full` of that test, with the announcements, is the fourth corner and is taken from its rows. All arms are reported.

## Result

Ratio of the ages. Below 1 the first arm has the younger data.

| Ratio | Joint, eight records | Joint, newest only | Basic, 64 and 128 Clients |
|---|---|---|---|
| `v11` / `blind` | 0.964 [0.948, 0.980] | 0.922 [0.907, 0.937] | 0.922 [0.910, 0.934] |
| `v11` / `blind_air` | 0.927 [0.913, 0.941] | 0.894 [0.879, 0.909] | 0.918 [0.906, 0.929] |
| `blind` / `blind_air` | 0.962 [0.949, 0.974] | 0.970 [0.957, 0.982] | 0.996 [0.994, 0.997] |
| `air_full` / `blind_air` | 0.943 [0.923, 0.964] | 0.931 [0.916, 0.947] | 0.917 [0.906, 0.928] |
| `v11` / `air_full` | 0.983 [0.962, 1.004] | 0.960 [0.947, 0.973] | 1.001 [1.000, 1.001] |

- `v11` is younger than `blind` in 11 of 20, 17 of 20 and 14 of 14 networks. The ratio goes from 0.728 (N02) to 1.103 (N12) with eight records. In N10 and N20 the interval lies above 1.
- Basic networks: `v11` / `blind` is 0.957 [0.948, 0.967] with 64 Clients and 0.888 [0.872, 0.904] with 128.

| Networks | Arm | Delivered | Open slots kept free in a frame | Open slots offered in a frame | Accepted DATA from open slots | Airtime of a Client | Airtime of the Gateway |
|---|---|---:|---:|---:|---:|---:|---:|
| Joint, eight records | `v11` | 45.7 % | 0.00 | 3.35 | 12.0 % | 8.9 s/h | 36.8 s/h |
| | `blind` | 45.2 % | 1.21 | 2.97 | 18.5 % | 9.6 s/h | 37.2 s/h |
| | `blind_air` | 44.9 % | 1.19 | 2.64 | 15.2 % | 9.2 s/h | 35.2 s/h |
| Joint, newest only | `v11` | 50.3 % | 0.00 | 3.27 | 8.5 % | 7.2 s/h | 36.6 s/h |
| | `blind` | 45.9 % | 1.20 | 2.94 | 20.1 % | 7.4 s/h | 37.2 s/h |
| | `blind_air` | 45.5 % | 1.19 | 2.57 | 17.0 % | 7.1 s/h | 35.2 s/h |
| Basic | `v11` | 95.5 % | 0.00 | 4.08 | 7.5 % | 4.4 s/h | 86.3 s/h |
| | `blind` | 94.3 % | 2.43 | 3.00 | 25.7 % | 5.8 s/h | 79.9 s/h |
| | `blind_air` | 94.1 % | 2.42 | 2.88 | 24.8 % | 5.9 s/h | 85.4 s/h |

"Kept free" and "offered" are beside the two reserved slots. "Kept free" is the number that the planner leaves out of the table for irregular Clients, up to 8, more if more samples are expected from them. "Offered" is a computed capacity: what fits after the table, also in a pause, when only the rescue slot is received. Accepted DATA counts all decoded DATA that may get an ACK, repeats included, so it is no share of the delivered records. It includes the two reserved slots, but not the rescue slot.

## Checks

- `v11` gave the ages of the test of the length in 648 of 648 runs, with the count of the open slots switched on.
- An engine built anew from the patch gave 162 of 162 archived rows without a difference (seed 902007, all arms and networks).

## Files and how to repeat

From the root of the repository, with Python only. `all` adds each network:

```sh
python logs/test/iteration-102-announced/ratios.py
python logs/test/iteration-102-announced/ratios.py all
```

The [folder](iteration-102-announced/) has 1,944 runs in `rows.csv.gz`, the scripts and [one patch](iteration-102-announced/engine.patch) of the engine against `c5998a88`. The switches are `x_blind`, `x_span` and `x_audit`. New rows, with the engine built as in the [engine guide](../../tools/experiments/engine/README.md):

```sh
git worktree add ../announced c5998a88
git -C ../announced apply "$PWD/logs/test/iteration-102-announced/engine.patch"
python logs/test/iteration-102-announced/run.py ENGINE ROWS.csv 902001-902012 all
```

## Not shown

- How much of the difference comes from the times themselves, and how much from the other rules for a Client without an announcement, such as the open slots and the slower reaction to a loss.
- A planner that learns the phase of a periodic Client from its arrivals. It could be better than `blind`.
- Whether the announcement pays for its byte: the packet has the same length in all arms.
- The networks were used before, and the intervals cover the seeds, not the choice of networks. The variations of plan 7 and the 16 Client networks were not run. An [earlier ablation](../../docs/research/README.md#rq3-parts) of wire v9 gave 0.825 [0.815, 0.836] over 21 basic networks, with another version of the rules.
