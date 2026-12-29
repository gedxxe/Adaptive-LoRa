# Which Clients count for the rescue rule (ADR-123)

29 December 2026. Evidence class MODEL, development seeds, no confirmation.

**Cause.** The rule of [ADR-122](../../docs/en/DECISIONS.md#adr-122--the-beacon-tells-the-rule-of-the-rescue-slot) counted boards that are gone for good, and Clients that report less often than every 1,905 s in the first hours of a session. Both held `often` on for nobody. Clients that hear their Beacons then lose the two reserved SF9 slots of each frame.

**Change.** Known are the Clients that answered in this session at most 4 h (1,920 frames) ago. Silent are those of them whose two polls or more stayed without an answer and whose next sample is announced, or which report at random. Thresholds, chances, wire and schedule revision stay.

**Set before the first run**, together with the reader of the rule. The change is accepted if all three hold. Else the old rule stays and the limit is documented. There is no further variant.

1. The 40 joint scenarios on seeds 734109400 to 734109403: v11 / v10 at most 1.02 times the old value of 0.661.
2. The 21 cells of the plane of plan 7 on seeds 31 to 34: v11 / v10 at most 1.005 in each cell.
3. With 10 % dead boards (16, 64, 128 Clients, 1 %, stable links, 10 % of the Beacons lost, weak links) and with 70 % hourly reporters (16, 64 Clients, 1 %, first 4 h, without and with 10 % of the Beacons lost), seeds 881001 to 881008: the living Clients, for the second group those with a period of 60 s, at most 1.03 times as old as with v10.
