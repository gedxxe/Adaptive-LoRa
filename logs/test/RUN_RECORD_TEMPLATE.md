# Physical run record: NOT RUN

Copy this file as `RUN_RECORD.md` into the folder of the new run, outside Git. Never overwrite an earlier record. Write NOT MEASURED or NOT RUN where no value exists. Connect a suitable antenna or 50 Ω load before power, also when one board runs alone.

## Run

| Field | Value |
|---|---|
| Purpose, procedure and step | |
| Start and end time with UTC offset, operator alias | |
| Type: conducted, bench or field | |
| Mode: Rotation or Freshness | |
| Regional profile, frequency, TX power, site authorization | |
| Network ID, Gateway ID, `registered_count` | |
| `SCHEDULE_CONFIG`: `period_us`, `max_group`, `payload_ceiling_bytes`, `adr_rule`, `adr_options` | |
| Delivery mode, reporting periods, payload size, `auto_sample` | |
| Planned duration, warm-up and stop rule | |
| Intentional erase or write of NVS, with the owner's decision | |

## Boards

One row for each board. Keep keys and device numbers out of the record.

| Alias and role | Node ID | Board revision and SKU | Antenna, cable and position | USB bridge and capture stream | Firmware commit and build | Image SHA-256 | Schedule revision |
|---|---|---|---|---|---|---|---|
| | | | | | | | |

## Instruments and setup

| Field | Value |
|---|---|
| Attenuators, cable loss and measured path loss | |
| Analyser settings | |
| Instrument models, calibration date and sample rates | |
| Probe points, supply voltage and current limit | |
| Temperature | |
| Distance, heights, orientation, line of sight | |

## Checks before the run

| Check | Gateway | Client |
|---|---|---|
| Without a role the board does not transmit | NOT RUN | NOT RUN |
| Role and credentials survive a power cycle | NOT RUN | NOT RUN |
| Radio starts, no `timing=invalid` row in idle | NOT RUN | NOT RUN |
| `status` saved at the start and at the end | NOT RUN | NOT RUN |

## Results

Count complete frames only. Give the numerator and denominator of every ratio.

| Quantity | Each Client | Total |
|---|---|---|
| Samples generated, delivered, duplicated and lost | NOT MEASURED | NOT MEASURED |
| DATA transmissions, first-attempt deliveries and retries | NOT MEASURED | NOT MEASURED |
| Mean normalized age and longest time between deliveries | NOT MEASURED | NOT MEASURED |
| RSSI and SNR of Request and DATA | NOT MEASURED | NOT MEASURED |
| SF changes and `adr=loss_unconfirmed` events | NOT MEASURED | NOT MEASURED |
| First delivery after each Gateway start | NOT MEASURED | NOT MEASURED |
| Resets, `timing=invalid` rows and `log_dropped` | NOT MEASURED | NOT MEASURED |

For a walk test, add the last confirmed DATA SF, the times of `SEARCH`, `NO GRANT` and `APP UNKNOWN`, and the first DATA SF and ACK after the return.

## Files and verdict

| Field | Value |
|---|---|
| Raw logs, `capture.json` and instrument exports | |
| Command and output file of `capture_join.py` | |
| Excluded segments and the reason for each | |
| Passed or failed, against which limit | |
| Open questions and issue IDs | |
