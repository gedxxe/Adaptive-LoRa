# The calendar tuned again in the basic networks, and a second model with a detailed calendar

31 December 2026. Evidence class `MODEL`. On air: NOT MEASURED. Development runs on used networks and seeds. Checked by their author only.

## Plan of the second model, written before its first run

This part was committed before any run of the second model at 128 Clients with a detailed calendar. RESULTS: NOT RUN YET.

- Question: does the gain of the adaptive schedule at 128 Clients and limits of 0.7 %, 1 %, 2 % and none stay with the detailed calendar of the second model?
- Seeds 50100 to 50109, the ten of iteration 092, paired. 24 h with 4 h of warm-up.
- Arms: `adaptive_0.75`, `adaptive_1.0`, `protect_0.75` (the detailed calendar), `bucket_0.75` (the same without the rule that protects the next sample) and `simple_1.0` (the first calendar, tuned as in iteration 092). The number is the width of the decoding curve in dB.
- Main ratio: `adaptive_0.75` / `protect_0.75`. Both sides have the same decoding curve. The archived rows of iteration 092 compare an adaptive arm with 1.0 dB and a calendar with 0.75 dB, so this ratio is reported too, as `adaptive_1.0` / `protect_0.75`.
- The three limits at 64 Clients and 0.5 % at 128 Clients run as well, because the archived result there has the unequal curves.
- Settings of the detailed calendar: the published ones of wire v9, weight 0.5 at 128 Clients and 1 at 64, two repeats, no extra SF step.
- Every arm and limit is reported, whatever the result.
