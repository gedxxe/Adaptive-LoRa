# Iteration 096: parts of the loss below a Gateway limit of 1 %

30 December 2026. Evidence class `MODEL`, development runs with only the newest sample. On air: NOT MEASURED. The runs are from iteration 096. This page and the rows were added in iteration 099, because the report gave their numbers without a source.

**What it is.** Wire v11 against the calendar that Plan 8 tuned for each cell. An idealization changes one thing in the model of wire v11 and leaves the rest. None of them can be built. The cells and seeds were used for development, so this explains a loss and confirms nothing. [Plan 9](iteration-095-plan-9.md) judged the comparison with the calendar in unseen networks.

## Rows

[Rows](iteration-096-below-one-percent.csv.gz), 3,088 runs of 24 h with 4 h of warm-up. Each has the limit, the cell of Plan 8, the arm, the seed, the mean age in report periods and the Beacons sent in an hour.

| `study` | Runs |
|---|---|
| `idealization` | 22 cells with a Gateway limit of 0.35, 0.6 or 0.85 % (11 profiles, each with `L0` and `L1`, with the length correction), seeds 890001 to 890004, eight arms |
| `planner` | The same cells and seeds with eight changed planner rules |
| `limit` | All 40 cells at each of seven limits, the same for both roles, seeds 890001 to 890003. The calendar has the best of nine settings of Plan 8, chosen on seeds 890201 and 890202 |

A ratio is the exponential of the mean log age ratio over seeds, then over the two cells of a profile, then over profiles. The interval is `cluster_interval` of [`wire_v11_agreement_study.py`](../../tools/wire_v11_agreement_study.py), 4,000 bootstrap draws over the profiles. It does not cover the choice of the seeds.

## Results

Age of wire v11 divided by the age of the calendar: 1.290 [1.167, 1.422] without a change.

| Arm | Idealization | Against the calendar |
|---|---|---:|
| `no_gateway_limit` | No Gateway airtime limit, the Clients keep theirs | 0.799 [0.690, 0.920] |
| `all_beacons_heard` | Every Beacon is heard | 0.882 [0.732, 1.051] |
| `no_signature` | The Beacon has no 64 B signature | 0.932 [0.779, 1.075] |
| `table_bits_free` | The bits of the table take no airtime | 0.947 [0.841, 1.062] |
| `slots_known_2h` | Slots stay known for 2 h without a Beacon | 1.038 [0.892, 1.209] |
| `ack_bits_free` | The acknowledgment bits take no airtime | 1.160 [1.078, 1.253] |

The parts overlap and must not be added. The mean time from one Beacon to the next was 397, 195 and 139 s at 0.35, 0.6 and 0.85 % (3,600 s divided by the mean number in an hour).

Choosing the youngest of the eight planner variants in each cell on the same seeds gives 1.154 [1.007, 1.298]. Adding the stock planner to the choices gives the same result.

| Limit of both roles | 0.35 % | 0.6 % | 0.85 % | 1 % | 1.3 % | 2 % | 3.5 % |
|---|---:|---:|---:|---:|---:|---:|---:|
| v11 / calendar, 40 cells | 1.494 [1.356, 1.663] | 1.104 [1.031, 1.184] | 1.051 [0.982, 1.121] | 1.040 [0.963, 1.124] | 0.997 [0.934, 1.063] | 0.941 [0.885, 0.998] | 0.972 [0.913, 1.057] |

## How to repeat it

The idealizations are switches of the environment in a [patch](iteration-096-below-one-percent.patch) for the sources of commit `e319d63f`: `X_GW=0`, `X_HEAR=1`, `X_SIG=64`, `X_BITS=1`, `X_HOLD=7200` and `X_ACK=1`, in the order of the table. Without a switch the engine is that commit. In iteration 099 it was built again from the commit and the patch, and 16 runs of four arms gave the archived ages. The patch with the changed planner rules is not archived, so those eight arms have rows but no way to repeat them from this repository.
