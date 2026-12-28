# Cut sector erase, display and start tests

Iteration 093, native tests on the host, Adaptive Mode. Made by one worker, checked by its author only.

## Commands

```
$ PLATFORMIO_BUILD_DIR=.pio/n-adaptive pio test -e native -f <suite>
```

| Suite | Cases passed |
|---|---:|
| `test_delivery`, `test_model_check`, `test_fault_injection`, `test_runtime`, `test_display`, `test_beacon_frame_v9`, `test_recovery` | 147 of 147 |
| `test_wire_v9_pair` | 29 of 29 |
| `test_delivery`, `test_runtime`, `test_display`, `test_beacon_frame_v9` with `ADAPTIVE_LORA_ROTATION=1` | 107 of 107 |

## The new store test on the old code

```
a_cut_erase_never_blocks_or_changes_the_store: newest 70, model 0, step 5	[FAILED]
```

## The code broken once for each new test

| Change | Test that failed |
|---|---|
| Page number from the clock | `pages_follow_in_order_after_skipped_refresh_windows` |
| No wait for the first page, or no end of this wait | `client_shows_its_first_page_before_it_listens` |
| No window for the Beacon, for the own slot or before the next frame; no `SEARCH`; the title drawn each time | `client_display_keeps_out_of_its_radio_windows_and_goes_on_in_search` |
| No second start of the display | `display_starts_again_after_a_bus_error_during_the_search` |
| No stop after 10 ms | `display_step_over_its_budget_stops_the_display`, `gateway_keeps_its_beacons_and_its_display_apart` |
| A receive slot after a late end of the Beacon, or no display window after a failed start | `gateway_keeps_its_beacons_and_its_display_apart` |
| No refusal of a payload ceiling below 6 B | `network_that_cannot_carry_a_sample_keeps_the_radio_off` |
| No airtime check of the Client | `network_whose_frames_break_a_limit_is_refused` |
| `V9_SLOT` always `unanswered` | `late_rearm_after_an_early_packet_is_not_an_unanswered_poll` |
| `setup()` without `admissionError` | none, see R33 |
