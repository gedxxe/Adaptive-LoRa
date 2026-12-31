# Iteration 100: turns without the rule for Clients that wait

2026-12-31. Slot planner of wire v11 at `2bd3b09d`, `MODEL`. On air: NOT MEASURED. The run repeats the number "300 of 300 Beacons" of the [report](../../docs/research/README.md#bound-on-the-wait), for which no log existed.

Network: 128 Clients that never change, SF10 for all, a limit of 0.5 %, a payload ceiling of 32 B, no lost packet. 124 Clients have a sample every 8 frames and 4 Clients one every 60 frames. 300 Beacons, no random input.

The program is `wait_search cases` of the [bounds](../../tools/experiments/bounds/README.md). It ran twice: with the planner as it is, and with a copy of `src/common/protocol/span_schedule.h` in which one line of `known()` was switched off:

```cpp
if (turns_ && left) return false;  // Turns only beside all Clients that waited too long.
```

| Network | Longest wait with the line, Beacons | Without it |
|---|---:|---:|
| 0.5 %, SF10, 4 Clients with a long period | 17 | 300 |
| 1 %, SF7, 20 silent Clients | 3 | 3 |
| No limit, SF10, 20 silent Clients | 24 | 32 |

Without the line, 298 of the 300 tables in the first network were the same: 30 frames, a list of 124 members and no entry. Two of the 4 Clients had a slot in Beacon 1 and a third in Beacon 2. None of the four had one in Beacons 3 to 300, and the fourth had none at all. With the line, 248 of the 300 tables had an entry for at least one of the four.

The report said that all four had no slot in 300 of 300 Beacons. That holds for one of them. For all four it is 298.

Limits: only this one line was changed. The planner of the iteration that found the fault had other differences too.
