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
