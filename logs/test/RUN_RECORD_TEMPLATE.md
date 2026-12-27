# Physical run record: NOT RUN

Copy this file as `RUN_RECORD.md` into the folder of the new run, outside Git. Never overwrite an earlier record. Write NOT MEASURED or NOT RUN where no value exists. Connect a suitable antenna or 50 Ω load before power, also when one board runs alone.

This template is for wire v8.

## Run

| Field | Value |
|---|---|
| Purpose, procedure and step | |
| Prediction or pass criterion, written before the run | |
| Start and end time with UTC offset, operator alias | |
| Type: conducted, bench or field | |
| `STATUS`: `fw`, `protocol` | |
| `SCHEDULE_CONFIG`: `scheduler`, `sf_policy`, `registered_count`, `max_group`, `payload_ceiling_bytes` | |
| Regional profile, frequency, TX power, site authorization | |
| Network ID, Gateway ID, `generation` | |
| `DELIVERY_MODE` of each Client, report interval, `workload` | |
| Planned duration, frames left out at the start, stop rule | |
| Intentional erase or write of NVS, with the owner's decision | |

## Boards

One row for each board. Keep keys and device numbers out of the record.

| Alias and role | Node ID | Board revision and SKU | Antenna, cable and position | USB bridge and capture stream | Firmware commit and build | Image SHA-256 |
|---|---|---|---|---|---|---|
| | | | | | | |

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
| `radio=ready`, `tx_allowed=1`, `profile_binding=bound`, same `generation` | NOT RUN | NOT RUN |
| Capture holds `status` at the start, `health` and `status` at the end | NOT RUN | NOT RUN |

## Results

Count complete frames only. Give the numerator and denominator of every ratio.

| Quantity | Source | Each Client | Total |
|---|---|---|---|
| Sent Beacons and spacing | `V8_BEACON_TX`, `result=started` | not applicable | NOT MEASURED |
| Beacons received | `V8_BEACON_RX` | NOT MEASURED | NOT MEASURED |
| Slots by `outcome`: `received`, `silent`, `not_heard` | `V8_SLOT` | NOT MEASURED | NOT MEASURED |
| `silent` slots in which the Client sent | `client_tx` | NOT MEASURED | NOT MEASURED |
| `silent` slots in which the Client waited for airtime | `V8_DATA_TX`, `result=airtime_wait` | NOT MEASURED | NOT MEASURED |
| DATA `accepted`, `missing`, `unknown` | `V8_ACK` | NOT MEASURED | NOT MEASURED |
| Samples accepted, repeated and refused | `app_accepted`, `record_duplicates`, `app_refused` | NOT MEASURED | NOT MEASURED |
| Mean normalized age and longest time between deliveries | Application log, `APP_PAYLOAD` | NOT MEASURED | NOT MEASURED |
| RSSI and SNR of Beacon and DATA | `V8_BEACON_RX`, `V8_DATA_RX` | NOT MEASURED | NOT MEASURED |
| Share of slots at each DATA SF, and SF changes | `V8_SLOT`, `sf` | NOT MEASURED | NOT MEASURED |
| Airtime used in the window | `AIRTIME`, `window_used_us` | NOT MEASURED | NOT MEASURED |
| First accepted sample after each Gateway start | `V8_ACK` | NOT MEASURED | NOT MEASURED |
| BOOT lines, `security_launch_late`, `radio_launch_late`, `log_dropped` | Both logs | NOT MEASURED | NOT MEASURED |

For a walk test add one row for each position:

| Position, distance, time | RSSI, SNR | `TX SF`, `ACKED DATA SF` | `SEARCH`, `AIR WAIT` or `APP UNKNOWN` seen | Slots received / given | Valid for range (no airtime wait) |
|---|---|---|---|---|---|
| | | | | | |

## Files and verdict

| Field | Value |
|---|---|
| Raw logs, `capture.json` and instrument exports | |
| Command and output file of `capture_join.py` | |
| Output of `bench_acceptance.py` with its exit code | |
| Excluded segments and the reason for each | |
| Passed or failed, against which limit | |
| Open questions and issue IDs | |
