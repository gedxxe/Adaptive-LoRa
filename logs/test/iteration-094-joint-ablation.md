# Plan 8 disturbance removal, exploratory

Evidence class MODEL. After Plan 8, reuse the 20 base profiles at length correction off
and run both arms on development seeds 734109100 to 734109103. Retain the calendar
settings selected for the disturbed profiles. A calendar tuned again for an easier case
could improve its age, so this choice favors v10 in the reduced cases. The two arms use
the study engine at `9c277da`.

| Disturbances applied | v10 / dense age |
|---|---:|
| All four | 1.459 |
| All except link walk | 1.197 |
| All except threshold shift | 1.263 |
| All except bursts | 1.336 |
| All except extra Beacon loss | 1.355 |
| Only link walk | 1.080 |
| Only threshold shift | 0.935 |
| None | 0.712 |

Removing a disturbance sets its magnitude or loss probability to zero. The all-off
case keeps the traffic, population, limit, initial link mix and ordinary 1 dB fading.
Each ratio is the exponential of the mean paired log ratio across 20 profiles and four seeds.
The [1,280 arm rows](iteration-094-joint-ablation-rows.json.gz) use the key
`[case, profile, arm, seed]` and the same metrics as Plan 8. No interval or planned
hypothesis is attached to this check. No single disturbance removal restores the gain.
