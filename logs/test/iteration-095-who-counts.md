# Which Clients count for the rescue rule (ADR-123)

29 December 2026. Evidence class MODEL, development seeds, no confirmation.

**Cause.** The rule of [ADR-122](../../docs/en/DECISIONS.md#adr-122--the-beacon-tells-the-rule-of-the-rescue-slot) counted boards that are gone for good, and Clients that report less often than every 1,905 s in the first hours of a session. Both held `often` on for nobody. Clients that hear their Beacons then lose the two reserved SF9 slots of each frame.

**Change.** Known are the Clients that answered in this session at most 4 h (1,920 frames) ago. Silent are those of them whose two polls or more stayed without an answer and whose next sample is announced, or which report at random. Thresholds, chances, wire and schedule revision stay.

**Set before the first run**, together with the reader of the rule. The change is accepted if all three hold. Else the old rule stays and the limit is documented. There is no further variant.

1. The 40 joint scenarios on seeds 734109400 to 734109403: v11 / v10 at most 1.02 times the old value of 0.661.
2. The 21 cells of the plane of plan 7 on seeds 31 to 34: v11 / v10 at most 1.005 in each cell.
3. With 10 % dead boards (16, 64, 128 Clients, 1 %, stable links, 10 % of the Beacons lost, weak links) and with 70 % hourly reporters (16, 64 Clients, 1 %, first 4 h, without and with 10 % of the Beacons lost), seeds 881001 to 881008: the living Clients, for the second group those with a period of 60 s, at most 1.03 times as old as with v10.


## Results

29 December 2026, engine of ADR-123, development seeds (`MODEL`). All three prespecified limits passed.

| Comparison | Queue | v11 / v10 age ratio |
|---|---|---|
| 40 joint scenarios | Newest sample only | 0.667 [0.615, 0.731] |
| 21 stable cells | Newest sample only | 1.000, maximum cell 1.0021 |
| 40 joint scenarios | Default eight records, newest first | 0.937 [0.906, 0.972] |
| 10 % dead boards | Newest sample only | 1.004 to 1.029 across cells |
| 70 % hourly reporters | Newest sample only | 0.998 to 1.003 across cells |

The joint comparisons pair seeds 734109400 to 734109403. With the default queue the highest cell ratios are P12-L0 at 1.163 and P17-L0 at 1.106. With the newest sample only, wire v11 / calendar is 1.136 [1.026, 1.266] and wire v11 / calendar with the 16 ppm guard is 1.209 [1.089, 1.349]. Stable cells use seeds 31 to 34. The dead-board and hourly cells use seeds 881001 to 881008. RF behavior is NOT MEASURED.

## Corrections to earlier records

29 December 2026. The wire-v11 CSV has 160 rows with an unquoted `calendar, 16 ppm` arm name. Quoting that field in memory recovers all keys and reproduces the recorded tables. The recorded rows are preserved. [Wire v11 record](iteration-095-wire-v11.md)

29 December 2026. In the interim ADR-122 stable ranking, the third-best ratio is 0.723749 in `16-07-drift`. The listed `128-1-thr3` cell at 0.808 ranks below both that cell and `64-2-drift` at 0.791009. [Interim record](iteration-095-told-rescue.md)

29 December 2026. The earlier STATE value of 1.33 for the pre-ADR-123 group under 1 % came from rounding twice. The recorded estimate 1.324748625 rounds directly to 1.32. The protocol now states the 3,257 s measured-clock limit at 900 s of nominal baseline. The first 7.5 s frame multiple that reaches 4 h is 6,210 s. [Measured-clock protocol](../../docs/en/SCHEDULED_LINK.md#measured-clock)

## Gateway restart age measurement

29 December 2026. Firmware state machines and a modeled channel (`HOST_SM`). RF behavior is NOT MEASURED.

In a host model of 32 Clients, 16 missed the Gateway's Beacons. Each Client generated a sample every 60 s with its own random initial phase. The two firmware builds were `6152b16` and `9d49060`. Ratios are geometric means of ratios paired by seed. The matched-grid arm gives v10 the exact time of v11's first Beacon, including the extra hold. Both age observers use the same deliveries. Intervals are 95 % paired percentile bootstrap intervals over seeds.

| Comparison | Observation step | Seeds | First 2,400 s | 2,400 to 6,000 s |
|---|---|---|---|---|
| v11 / v10 on each native grid | 7.5 s | 24 | 1.0929 [1.0550, 1.1571] | 1.1161 [1.0715, 1.1829] |
| v11 / v10 on each native grid | 244 ms | 24 | 1.0281 [0.9911, 1.0903] | 1.0336 [1.0031, 1.0884] |
| v11 / v10 on the v11 grid | 7.5 s | 24 | 1.0338 [1.0018, 1.0932] | 1.0313 [0.9975, 1.0925] |
| v11 / v10 on the v11 grid | 244 ms | 24 | 1.0312 [1.0008, 1.0866] | 1.0281 [0.9970, 1.0830] |
| v10 shifted / v10 native | 7.5 s | 24 | 1.0572 [1.0397, 1.0753] | 1.0822 [1.0547, 1.1109] |
| v10 shifted / v10 native | 244 ms | 24 | 0.9970 [0.9826, 1.0111] | 1.0053 [0.9952, 1.0159] |

The 7.5 s observer was fixed to the wall clock, so shifting the Beacon grid also shifted the scheduled deliveries relative to the observer. The 244 ms observer reduced that sampling error. Shifting v10 reproduced the increase with the 7.5 s observer. One seed hit 99 of 158 v11 Beacons in the first window and 150 of 240 in the second. It accounts for all modeled v11 Beacon overlaps in the 24 pairs and remains in the table. In the 23 pairs without a v11 Beacon overlap, the 244 ms v11/v10 ratios on the matched grid were 1.0067 [0.9986, 1.0148] and 1.0045 [0.9945, 1.0153]. The original ten pairs were all in this group. Use the finer observer for restart diagnostics.

In the seed with Beacon overlaps, using all six extra frames still yielded no usable old packet. The probe saw 98 of 156 then 150 of 240 Beacons overlap old rescue DATA.

30 December 2026. These runs are older than the second repair of ERR-276, in which a damaged packet also sets the grid and the hold is 24.022 s. With it the seed with the overlaps (seed 23) had 0 of 159 and 0 of 240 Beacons hit, and a data age of 37.2 s and 36.6 s instead of 71.2 s and 62.8 s. The other 23 pairs were not run again, so there is no ratio to wire v10 for the final source.
