# Iteration 100: the exponent of the score

2026-12-31. Slot planner of wire v11 at `769e8c5c`, `MODEL`. On air: NOT MEASURED. The planner takes the table with the largest $`S/G^2`$ ([equation 7](../../docs/research/README.md)). This run replaces the square by $`G^p`$ and records the span F that the planner then chooses. It is a computation of single tables. No network was simulated, so it says nothing about the age.

Network: 128 Clients, a payload ceiling of 32 B, no lost packet. Each table was built four times, each time with the slot count of the one before as feedback. Cases 0 and 1 are one state. Cases 2 to 5 give the mean F of 200 random states (`mt19937`, seed 1 for each cell). A random SF is one of SF7 to SF10 with equal chance.

The program is `score_exponent` of the [bounds](../../tools/experiments/bounds/README.md). It uses a copy of `src/common/protocol/span_schedule.h` with a free exponent in two lines of `select()`: the score and the test that skips spans which cannot win. With p = 2 the copy gave the same F and S as the header itself in all 48 cells.

- All 128 Clients wait with a sample at SF7, full planner (case 1): F is the same for every p from 1.25 to 2.5 at each of the six limits from 0.5 % to 3 %. At 5 % it is 3 up to p = 2.25 and 2 from p = 2.5.
- The same state with one slot in each entry and no compact list (case 0): F differs between p = 1.25 and p = 2.5 at 1.4 % (11 or 10) and at 3 % (5 or 4).
- Random states, limits from 0.5 % to 3 %, p from 1.25 to 2.5: the mean F lies between 5.4 % below and 19.1 % above that with p = 2. Both ends are in case 5, at 2 % and at 1 %.
- With p = 1 the planner takes much longer spans in some cells, for example 8 instead of 4 frames in case 1 at 3 %.

Limits: these states are not the traffic of the study, and p = 2 is not shown to be the best value. The run shows only how far the chosen span depends on p.

```text
case 0: all samples wait, SF7, one slot in each entry, no list
   limit  p=1.00        p=1.25        p=1.50        p=1.75        p=2.00        p=2.25        p=2.50        p=3.00
    0.5%  F=32 S=64      F=32 S=64      F=32 S=64      F=32 S=64      F=32 S=57      F=32 S=57      F=32 S=57      F=32 S=57
    0.7%  F=22 S=61      F=22 S=61      F=22 S=61      F=22 S=61      F=22 S=61      F=22 S=61      F=22 S=61      F=22 S=61
    1.0%  F=15 S=64      F=15 S=64      F=15 S=64      F=15 S=64      F=15 S=64      F=15 S=64      F=15 S=64      F=15 S=64
    1.4%  F=11 S=64      F=11 S=64      F=11 S=64      F=10 S=56      F=10 S=56      F=10 S=56      F=10 S=56      F=9  S=43
    2.0%  F=7  S=59      F=7  S=59      F=7  S=59      F=7  S=59      F=7  S=59      F=7  S=59      F=7  S=59      F=7  S=59
    3.0%  F=5  S=64      F=5  S=64      F=5  S=64      F=5  S=64      F=5  S=64      F=4  S=40      F=4  S=40      F=4  S=40
    5.0%  F=3  S=45      F=3  S=45      F=3  S=45      F=3  S=45      F=3  S=45      F=3  S=45      F=2  S=17      F=2  S=17
   10.0%  F=4  S=60      F=2  S=28      F=2  S=28      F=2  S=28      F=2  S=28      F=2  S=28      F=2  S=28      F=2  S=28
case 1: all samples wait, SF7, full planner
   limit  p=1.00        p=1.25        p=1.50        p=1.75        p=2.00        p=2.25        p=2.50        p=3.00
    0.5%  F=32 S=61      F=32 S=61      F=32 S=61      F=32 S=61      F=32 S=61      F=32 S=61      F=32 S=61      F=32 S=61
    0.7%  F=26 S=102     F=26 S=102     F=26 S=102     F=26 S=102     F=26 S=102     F=26 S=102     F=26 S=102     F=24 S=84
    1.0%  F=16 S=98      F=16 S=98      F=16 S=98      F=16 S=98      F=16 S=98      F=16 S=98      F=16 S=98      F=15 S=83
    1.4%  F=12 S=119     F=12 S=119     F=12 S=119     F=12 S=119     F=12 S=119     F=12 S=119     F=12 S=119     F=12 S=119
    2.0%  F=8  S=124     F=8  S=124     F=8  S=124     F=8  S=124     F=8  S=124     F=8  S=124     F=8  S=124     F=8  S=124
    3.0%  F=8  S=124     F=4  S=61      F=4  S=61      F=4  S=61      F=4  S=61      F=4  S=61      F=4  S=61      F=4  S=61
    5.0%  F=8  S=124     F=3  S=45      F=3  S=45      F=3  S=45      F=3  S=45      F=3  S=45      F=2  S=17      F=2  S=17
   10.0%  F=8  S=124     F=2  S=28      F=2  S=28      F=2  S=28      F=2  S=28      F=2  S=28      F=2  S=28      F=2  S=28
case 2: one Client in five every 8 frames, others every 120, SF7
   limit  p=1.00        p=1.25        p=1.50        p=1.75        p=2.00        p=2.25        p=2.50        p=3.00
    0.5%  F~32.00      F~31.98      F~31.94      F~31.69      F~31.30      F~30.41      F~29.76      F~29.07
    0.7%  F~23.31      F~23.00      F~22.37      F~21.82      F~21.32      F~20.74      F~20.43      F~19.88
    1.0%  F~14.62      F~14.51      F~14.32      F~14.13      F~13.90      F~13.61      F~13.20      F~12.54
    1.4%  F~8.91       F~8.90       F~8.84       F~8.81       F~8.77       F~8.71       F~8.63       F~8.41
    2.0%  F~5.90       F~5.90       F~5.90       F~5.90       F~5.90       F~5.90       F~5.90       F~5.90
    3.0%  F~4.00       F~4.00       F~4.00       F~4.00       F~4.00       F~4.00       F~4.00       F~4.00
    5.0%  F~2.00       F~2.00       F~2.00       F~2.00       F~2.00       F~2.00       F~2.00       F~2.00
   10.0%  F~2.00       F~2.00       F~2.00       F~2.00       F~2.00       F~2.00       F~2.00       F~2.00
case 3: every Client every 8 frames, SF7
   limit  p=1.00        p=1.25        p=1.50        p=1.75        p=2.00        p=2.25        p=2.50        p=3.00
    0.5%  F~32.00      F~32.00      F~32.00      F~32.00      F~32.00      F~32.00      F~32.00      F~32.00
    0.7%  F~23.99      F~23.45      F~23.26      F~22.00      F~22.00      F~22.00      F~22.00      F~22.00
    1.0%  F~18.00      F~15.00      F~15.00      F~15.00      F~15.00      F~15.00      F~15.00      F~15.00
    1.4%  F~12.09      F~12.00      F~12.00      F~12.00      F~12.00      F~11.99      F~11.99      F~11.82
    2.0%  F~10.56      F~8.00       F~8.00       F~8.00       F~8.00       F~8.00       F~7.99       F~7.61
    3.0%  F~8.07       F~4.28       F~4.28       F~4.28       F~4.28       F~4.28       F~4.28       F~4.28
    5.0%  F~7.50       F~3.48       F~3.48       F~3.48       F~3.46       F~3.40       F~2.94       F~2.94
   10.0%  F~6.82       F~2.75       F~2.75       F~2.75       F~2.75       F~2.75       F~2.75       F~2.75
case 4: one Client in five every 8 frames, others every 120, random SF
   limit  p=1.00        p=1.25        p=1.50        p=1.75        p=2.00        p=2.25        p=2.50        p=3.00
    0.5%  F~32.00      F~32.00      F~32.00      F~31.95      F~31.93      F~31.91      F~31.81      F~30.71
    0.7%  F~27.51      F~24.10      F~22.82      F~22.25      F~21.88      F~21.54      F~21.30      F~20.79
    1.0%  F~19.32      F~13.88      F~13.20      F~12.93      F~12.80      F~12.72      F~12.64      F~12.49
    1.4%  F~9.96       F~9.26       F~8.88       F~8.79       F~8.71       F~8.62       F~8.54       F~8.33
    2.0%  F~6.00       F~6.00       F~6.00       F~6.00       F~6.00       F~6.00       F~6.00       F~6.00
    3.0%  F~4.05       F~4.05       F~4.05       F~4.05       F~4.05       F~4.05       F~4.05       F~4.05
    5.0%  F~2.07       F~2.07       F~2.07       F~2.07       F~2.07       F~2.07       F~2.07       F~2.07
   10.0%  F~2.08       F~2.08       F~2.08       F~2.08       F~2.08       F~2.08       F~2.08       F~2.08
case 5: every Client every 8 frames, random SF
   limit  p=1.00        p=1.25        p=1.50        p=1.75        p=2.00        p=2.25        p=2.50        p=3.00
    0.5%  F~32.00      F~32.00      F~32.00      F~32.00      F~32.00      F~32.00      F~32.00      F~32.00
    0.7%  F~24.25      F~22.84      F~22.03      F~22.00      F~22.00      F~22.00      F~22.00      F~22.00
    1.0%  F~18.65      F~17.92      F~17.09      F~15.57      F~15.04      F~14.87      F~14.80      F~14.54
    1.4%  F~12.47      F~10.71      F~10.37      F~10.14      F~10.05      F~10.01      F~10.00      F~9.94
    2.0%  F~11.53      F~7.02       F~6.86       F~6.70       F~6.51       F~6.29       F~6.16       F~6.02
    3.0%  F~9.38       F~4.14       F~4.00       F~4.00       F~4.00       F~4.00       F~4.00       F~4.00
    5.0%  F~8.68       F~2.28       F~2.02       F~2.00       F~2.00       F~2.00       F~2.00       F~2.00
   10.0%  F~9.11       F~2.39       F~2.01       F~2.00       F~2.00       F~2.00       F~2.00       F~2.00
```
