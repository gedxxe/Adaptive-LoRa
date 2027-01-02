# Configuration

[Home](../../README.md) · [Setup and field test](BENCH_RUNBOOK.md) · [Protocol](SCHEDULED_LINK.md) · [RF profiles](RF_PROFILES.md) · [Assurance](ASSURANCE.md) · [简体中文](../zh-CN/CONFIGURATION.md)

Use this reference to look up values, change a setting or interpret a boot
error. The firmware validates provisioned settings before enabling the radio.
Out-of-range values, damaged records, newer schemas and invalid
[regional RF profiles](RF_PROFILES.md) leave the board in provisioning.

| Question | Where to look |
|---|---|
| What is the range or default? | [Provisioned settings](#provisioned-settings), [compile-time parameters](#compile-time-parameters) |
| Which values did this board load? | [Effective configuration](#effective-configuration) |
| Why is the radio off? | [Start errors](#start-errors) |
| How do I change a board or network? | [Changing a setting](#changing-a-setting), [deployment profiles](#deployment-profiles) |
| How do I change delivery or build a different image? | [Delivery mode](#delivery-mode), [build options](#build-options) |
| Where are settings stored and when do they change? | [Lifecycle](#lifecycle), [role record format](#role-record-format), [credential network profile binding](#credential-network-profile-binding) |
| What does the firmware fit, and where is each setting used? | [Schedulability and memory](#schedulability-and-memory), [module boundaries](#module-boundaries) |

## Effective configuration

At boot and on `status` the firmware reports the values it runs with:

```text
event=CONFIG,scope=loaded,role=CLIENT,network_id=7,node_id=2,gateway_id=1,schema=3,validity=valid,hello_interval_ms=3000,frequency_khz=921500,tx_power_dbm=14,payload_ceiling_bytes=48,workload=application,stored_schema=3
event=RF_PROFILE,profile=ID_920_923,revision=1,table_version=1,evidence=verified,antenna_gain_ddbi=20,feeder_loss_ddb=5,band_filter=1,eirp_ddbm=165,eirp_limit_ddbm=200,duty_ppm=10000,duty_window_s=3600,tx_allowed=1,reason=ok
event=RF_CONFIG,board=heltec_wifi_lora_32_v3,frequency_khz=921500,tx_power_dbm=14,bandwidth_khz=125,coding_rate=4/5,preamble_symbols=8,sync_word=0x12,control_sf=9,data_sf=7-10,ocp_ma=140,band_khz=902000-928000,sf_policy=gateway_slot
event=AIRTIME,limited=1,tx_us=0,transmissions=0,refused=0,reserved_tx_us=0,calendar_us=0,frames_deferred=0,window_used_us=0,window_limit_us=36000000,window_s=3600,available_us=0,airtime_wait=0
```

| Serial line | What to check |
|---|---|
| `CONFIG` | Loaded role and settings. In provisioning, `scope=needs_rf_profile` means the record lacks a regional profile. Other errors show `scope=inactive_defaults` with the reason in `validity`. A missing or refused role record shows the built-in defaults. |
| `RF_PROFILE` | Regional profile and transmit permission. For a missing or refused record, it repeats the reason in `validity`. |
| `RF_CONFIG` | `sf_policy` is `gateway_slot` on a Client, `DATA_SNR` or `FIXED_SF` on a Gateway, and `inactive` when an error keeps the radio off. |
| `AIRTIME` | `available_us` starts at 0 and grows with time. [Airtime accounting](RF_PROFILES.md#airtime-accounting) |
| `STATUS` | Firmware release, `protocol=11` and loop watchdog |
| `SECURE_PROFILE` | `schedule_version=8`, generation, session, session floor and whether flash has that floor (`floor_saved`) |
| `SCHEDULE_CONFIG` (Gateway) | `period_us=7500000` (one frame), `max_group=64` (maximum Beacon entries), `registered_count`, `scheduler` and longest packet airtimes |

## Provisioned settings

| Field | Console key | Unit | Range | Default | Notes |
|---|---|---|---|---|---|
| Role | `role` | | `gateway`, `client` | Unset | Must be set |
| Network ID | `network-id` | | 1–65535 | 1 | |
| Node ID | `node-id` | | 1–65534 | 2 | A Gateway's node ID equals its Gateway ID |
| Gateway ID | `gateway-id` | | 1–65534 | 1 | |
| Report interval | `hello-interval-ms` | ms | 1000–3,600,000 | 3000 | Synthetic workload only. Use 10,000 at 1 % ([why](BENCH_RUNBOOK.md#provision-a-new-network)). |
| Channel frequency | `frequency-khz` | kHz | 902,063–927,937 | 915,000, provisional | The 125 kHz channel stays inside the 902–928 MHz board band. One value per network. |
| TX power | `tx-power-dbm` | dBm | −9 to 22 | 22 | Requested SX1262 output. The profile checks it with a 1.0 dB allowance and as EIRP. |
| Regional RF profile | `rf-profile` | | A name from [RF profiles](RF_PROFILES.md#profiles) | None | Required. The record stores the profile ID and revision. |
| Antenna gain | `antenna-gain-dbi` | dBi, one decimal | −10.0 to 30.0 | 0.0 | From the antenna data sheet or a measurement |
| Feeder loss | `feeder-loss-db` | dB, one decimal | 0.0 to 30.0 | 0.0 | Cable, connectors and attenuators between radio and antenna |
| Band filter | `band-filter` | | `none`, `fitted` | `none` | Declaration of the operator. The firmware logs it and does not check it. |
| Payload ceiling | `payload-bytes` | B | 7–64 | 32 | Gateway: DATA bytes reserved per position and announced in the Beacon. Client: its largest payload and the largest ceiling it accepts. One value per network. 6 B are the record header. The console also takes 1 to 6. Below 6 a board does not start, and a Client with record delivery needs at least 7. |
| Workload | `workload` | | `application`, `synthetic` | `synthetic`, or `application` with `ADAPTIVE_LORA_SECURE_APP_ONLY` | Client only. `synthetic` queues a bench sample each report interval: 32 B, or the ceiling minus 6 B if that is smaller (26 B at the default ceiling). `application` sends only what the application submits. |

The credential record holds the registry size (1–128), the credential
generation, the keys and, in format `AL08`, a digest of the network
settings. `tools/secure_provision.py` creates it.

Rules across fields:

- A Client's node ID differs from the Gateway ID and lies inside the
  registry of its credential record.
- A synthetic Client needs a payload ceiling of at least 32 B.
- The role and IDs of the role record match the credential record.
- With `AL08`, the frequency, TX power, payload ceiling and regional profile
  ID match the digest.
- A Client drops a Beacon that announces a larger ceiling than its own. A payload above the announced ceiling
  ends as `NOT_ADMITTED`.

### Start errors

`CONFIG_INVALID` and `validity` of `CONFIG` name the reason. "New images" means
[a new generation for every board](OPERATIONS.md#replace-or-revoke-credentials).

| Error | Meaning | What to do |
|---|---|---|
| `nvs_missing_or_unreadable`, `nvs_missing_or_length`, `nvs_read_failed` | No role record, as on a new board; a record that is not 24 B (schema 1), 32 B (schema 2) or 36 B (schema 3); a failed read | New board: install its image. Else press RESET. If it returns: set every field on the console to the value of the generation, `config save`, `reboot`. |
| `config_corrupt` | Wrong magic number, checksum, reserved byte or RF flag | Set every field on the console to the value of the generation, `config save`, `reboot` |
| `unsupported_schema` | The schema does not match the record size, or is newer than 3 | Flash the firmware release of the network |
| `rf_profile_missing` | A valid record without a regional profile, such as every schema 1 or 2 record | [Add a profile](OPERATIONS.md#add-a-regional-rf-profile-to-an-older-record) |
| Other `rf_*` reasons, `invalid_antenna_gain`, `invalid_feeder_loss` | The record fails its regional profile on this board. [Checks](RF_PROFILES.md#checks-before-the-radio-starts) | Correct the deployment profile, then new images |
| `schedule_gateway_frame_exceeds_access_rule`, `schedule_client_frame_exceeds_access_rule` | The minimum admission case plus the 2 s watchdog exceeds the transmit time that the profile allows. [Schedule feasibility](RF_PROFILES.md#schedule-feasibility) | Lower the payload ceiling or choose another permitted profile, then new images |
| `invalid_role`, `invalid_network_id`, `invalid_node_id`, `invalid_gateway_id`, `invalid_hello_interval`, `invalid_frequency`, `invalid_tx_power`, `invalid_payload_ceiling`, `invalid_workload` | A field outside its range | Correct the field on the console. Frequency, power and payload ceiling must match the generation. |
| `gateway_id_mismatch`, `client_id_conflict`, `client_outside_registry` | The role, the IDs and the registry disagree | Correct the role and the IDs on the console |
| `synthetic_sample_exceeds_ceiling` | A synthetic Client with a ceiling below 32 B | Set `workload application` on the console, or raise `payload_bytes` with new images |
| `record_payload_ceiling`, `delivery_payload_ceiling` | No room for the 6 B record header and one byte of data | Raise `payload_bytes` to at least 7, then new images |
| `security_missing` | No credential record | Install the image of this board |
| `security_unavailable` | Cryptography or the random source did not start | Press RESET. If it returns, replace the board. |
| `security_invalid_length`, `security_invalid_registry`, `security_duplicate_key`, `security_invalid_record` | A damaged credential record, or one that does not match the role record | Install the image of this board again with `--replace`. If the installer refuses, see [ambiguous data](OPERATIONS.md#if-the-installer-reports-ambiguous-data). |
| `security_profile_mismatch` | The role record does not match the `AL08` digest | [One board alone](OPERATIONS.md#replace-or-revoke-credentials) |
| `client_boot_counter_unavailable` | The Client could not read or store its boot number: a flash fault, or a damaged or used-up counter | Press RESET. If it returns, new images, which start a new counter. If it still returns, replace the board. |
| `delivery_store_unavailable` | Client only. Samples of old credentials, or damaged storage | [If the sample store does not open](OPERATIONS.md#if-the-sample-store-does-not-open). Do not erase first. |
| `delivery_restore_failed` | The storage is readable, but a stored sample does not fit: it is larger than the payload limit, or two samples have the same record number | Do not erase first. If the payload limit was lowered, set the former `payload-bytes` and let the queue empty. Else copy the storage as in [step 2](OPERATIONS.md#if-the-sample-store-does-not-open) and keep the board for investigation. |
| `volatile_queue_unavailable` | With `delivery off`: the queue in RAM did not start | Press RESET. If it returns, keep the board for investigation. |
| `delivery_queue_conflict`, `record_queue_required` | Own firmware only: a queue attached beside the record delivery, or a queue without the record header | Correct the [integration](SCHEDULED_LINK.md#integration) |

The console refuses a command without a change to the stored record:

| Error | Meaning | What to do |
|---|---|---|
| `invalid_rf_profile`, `invalid_band_filter`, `invalid_number`, `invalid_field_or_range` | An unknown value or key, not a number, or outside the range | Send the command again with a value from [this table](#provisioned-settings) |
| `invalid_command`, `too_many_tokens`, `line_too_long` | Not a command of `help`, more than 6 words, or a line of more than 127 characters or with a character outside printable ASCII | Send the command again |
| `nvs_open_failed`, `nvs_write_failed`, `nvs_verify_failed` | `config save` could not write the role record or read it back unchanged | Repeat once. If it returns, replace the board. |

## Changing a setting

| What changes | Procedure |
|---|---|
| Frequency, power, payload ceiling or regional profile | Create a new generation for every active board with `tools/secure_provision.py` and `tools/install_secure_nvs.py`. For a new network, [provision it](BENCH_RUNBOOK.md#provision-a-new-network). For an existing network, [replace credentials](OPERATIONS.md#replace-or-revoke-credentials) to carry over the session number. |
| Role record on one board | In provisioning, use `config set <key> <value>` to stage and `config show` to check. `config save` validates and writes the role record. Keep `AL08` fields at their generation values. Reboot and check `status`. A running board refuses the save with `secure_config_install_offline`. |

## Deployment profiles

Give `tools/secure_provision.py` one JSON profile per network. It contains
no secrets. The tool validates both roles and writes the settings into
their records, using workload `application` for the Gateway.

```json
{
  "profile_version": 2,
  "network": 7,
  "gateway": 1,
  "clients": 8,
  "revoke": [],
  "frequency_khz": 921500,
  "tx_power_dbm": 14,
  "rf_profile": "ID_920_923",
  "antenna_gain_dbi": 2.0,
  "feeder_loss_db": 0.5,
  "band_filter": true,
  "payload_bytes": 48,
  "workload": "application"
}
```

| Field | Required | Meaning |
|---|---|---|
| `profile_version` | Yes | Format of the file, 2 |
| `network`, `gateway` | Yes | Network ID and Gateway ID |
| `clients` | Yes | Registry size, 1–128 |
| `frequency_khz`, `tx_power_dbm` | Yes | RF settings of the site |
| `rf_profile`, `antenna_gain_dbi`, `feeder_loss_db` | Yes | Regional profile name, antenna gain and feeder loss with at most one decimal |
| `band_filter` | No | `true` declares a band filter on the Gateway, default `false` |
| `revoke` | No | Client IDs left out of this generation, default none |
| `payload_bytes` | No | Payload ceiling, default 32 |
| `workload` | No | Client workload, default `synthetic` |
| `interval_ms` | No | Report interval, default 3000 |

Use `--check` instead of `--bin --out` for validation with no writes.
Missing, unknown, duplicate, out-of-range or prohibited settings stop
generation before directory creation. For rotation, use `--previous`
and edit `revoke`.

```sh
python tools/secure_provision.py --bin --out PRIVATE_NEW_DIRECTORY --profile tools/profiles/bench-pair.json
```

The [profiles directory](../../tools/profiles/) has a `US_FCC_15_249`
bench pair at −5 dBm and eight `ID_920_923` application Clients at
921.5 MHz, both assuming 2.0 dBi. Fill in `site-template.json.example`
and confirm the permitted frequency, EIRP and airtime for the site.

| Options without `--profile` | Fields |
|---|---|
| Required | `--clients`, `--frequency-khz`, `--tx-power-dbm`, `--rf-profile`, `--antenna-gain-dbi`, `--feeder-loss-db` |
| Optional | `--payload-bytes`, `--workload`, `--interval-ms`, `--band-filter`, `--revoke` |
| Default to 1 | `--network`, `--gateway` |

Use either the network options or `--profile`.

## Delivery mode

| Mode | Client | Gateway |
|---|---|---|
| Record delivery (`on`, default on a blank partition) | Eight records in the `alora_fifo` flash partition. A record stays until it is acknowledged. | Removes the 6 B record header and filters repeats |
| Delivery without flash (`off`) | One record in RAM. A new sample replaces it, even while it waits for an ACK. A record ends after eight failed attempts, and a restart loses it. | The same |

`alora_fifo` holds plaintext payloads in 256 KiB at `0x680000`. A
Client keeps the link off when storage is missing or unreadable, or
its newest entry is damaged. It drops older damaged entries. A Gateway
starts and shows `DELIVERY_MODE` `blocked` for these storage errors.
Check the partition table and identity before retrying. At a 6 B ceiling
the direct port returns `BUSY` while its header-only record is pending.

| Task | What to do |
|---|---|
| Change or cancel the mode | Send `delivery on` or `delivery off`. The board stops new submissions, sends pending records, saves and restarts. Sending the current mode cancels a pending change. Check Client queue depth with `health`. The Gateway accepts either Client mode. |
| Change generation or network, node or Gateway ID | Drain the queues first. An old identity with stored records causes `delivery_store_unavailable`. An empty queue starts in default mode `on`; set `off` again if used. |
| Roll back to firmware without record delivery | Set Clients to `off` first and the Gateway last. Keep the partition table and NVS. Use the old application only with matching application offsets. |

Flash timing, wear and power-loss recovery on the board are NOT MEASURED.

## Build options

Use the same mode on the Gateway and all Clients. An Adaptive Client under a Rotation Gateway sends rescue packets at SF10 that this Gateway never receives.
Both roles use one image, and the Gateway chooses the table slots. A Client with the Rotation image announces no
sample time and uses an open slot only if it has no table slot in the whole span. The host tests use the same image on both sides.

| Environment | Mode |
|---|---|
| `heltec_wifi_lora_32_V3_secure` | Adaptive Mode, default |
| `heltec_rotation` | Rotation Mode, adds `ADAPTIVE_LORA_ROTATION=1` |
| `heltec_static_tdma` | Static TDMA comparison image, adds `ADAPTIVE_LORA_STATIC_TDMA=1` |
| `native` | Host tests |

### Firmware options

| Macro | Values | Default | Effect | Serial status |
|---|---|---|---|---|
| `ADAPTIVE_LORA_ROTATION` | `0`, `1` | `0` | [Slot selection](SCHEDULED_LINK.md#slot-selection) on the Gateway: `0` Adaptive Mode, `1` Rotation Mode. The build `heltec_rotation` sets it. | `scheduler=adaptive` or `rotation` |
| `ADAPTIVE_LORA_STATIC_TDMA` | `0`, `1` | `0` | Uses the static TDMA plan on both roles. Set only when `ADAPTIVE_LORA_ROTATION=0`. | `scheduler=static_tdma`, `plan_hash` |
| `ADAPTIVE_LORA_HELD_TURNS` | 1 or more | `4` | DATA of the stored records after a held sample. `1` reproduces the refused study variant of [ADR-130](DECISIONS.md#adr-130---newest-sample-and-stored-records-take-turns-one-by-one). For studies only. | none |
| `ADAPTIVE_LORA_FIXED_SF_COMPARISON` | defined | off | Every table slot uses SF7, as a baseline. Open slots stay at SF9 and rescue slots at SF10. | `sf_policy=FIXED_SF` |
| `ADAPTIVE_LORA_SECURE_APP_ONLY` | defined | off | Makes `application` the default workload for schema 1 records and console staging. The workload of a schema 2 or 3 record wins. | `workload=application`, `auto_sample=0` |
| `ADAPTIVE_LORA_LOOP_WATCHDOG` | `0`, `1` | `1` | Resets the board when the loop does not return for 5 s after setup. Set `0` only to debug with a breakpoint. | `loop_watchdog=1` or `0` |

Omit a macro marked `defined` to turn it off, because the value `0` still defines it.
Adaptive and Rotation Clients accept table slots from either of those modes. An Adaptive Gateway also offers rescue slots. Both modes have run on one pair of boards at close range. Which mode gives younger data
on air, and how either behaves with several Clients, is NOT MEASURED. [Board runs](BUILD_MEMORY.md#iteration-104-board-runs) In networks with joint disturbances that the rule had not seen, tuned static TDMA has younger data than Adaptive Mode (`MODEL`). Code and logs call this model baseline the calendar. Rotation Mode is the board-test baseline. [Results of Plan 9](../research/README.md#wire-v11-in-unseen-networks-plan-9)

With a transmit-time limit, Adaptive and Rotation Mode [space their Beacons](RF_PROFILES.md#beacon-pacing).

### Build static TDMA for a comparison

Choose the [one-Client example](../../tools/profiles/static-tdma-1.json) or the
[eight-Client example](../../tools/profiles/static-tdma-8.json) as a starting
point. Both use example values without tuning and a 32 B payload ceiling. Set
the Client IDs, reporting periods and SF or initial SNR, then regenerate the
flash plan and use the same build on all boards.

```sh
python tools/static_tdma_plan.py tools/profiles/static-tdma-8.json include/static_tdma_plan.h
pio run -e heltec_static_tdma
```

The generator prints the cycle length, the ratio of slots per frame and the
change in each Client's slot share against an unwrapped model run. It rounds
the Sync distance up to the frame grid and applies the Gateway airtime limit.
Set `hold_ms` to cover at least one Sync interval and size `guard_us` for the
timing error over that hold. The plan can tighten either role's `*_duty_ppm`
within the profile. Match the provisioned region, registry, IDs, payload
ceiling and Client report period to the plan. Both roles report
`scheduler=static_tdma` and `plan_hash` in `STATUS` and valid
`SCHEDULE_CONFIG` lines. A mismatch leaves the radio disabled and appears in
`CONFIG_INVALID`.

Set `queue_records` to `1` to keep the newest sample or to `8` to queue eight
records. Both roles report this setting in `SCHEDULE_CONFIG`. The eight-record
queue sends fresh records before repeats and takes the newest in each group.
When full, it drops the oldest record waiting for a repeat to make room. If
none can leave, submission returns `QUEUE_FULL`. The built-in sampler then
holds the refused sample, as an external application can do with
`holdSample()`. The Client uses a volatile queue so that a reset cannot
restore a record with its repeat count lost. Turn flash delivery off before
switching an existing Client to this image.

### Build an option image

For Rotation Mode run `pio run -e heltec_rotation`, or select it in the VS Code
environment picker. Use a separate build directory for each other option set. These
sets, Rotation Mode and the default firmware are the firmware matrix in [CI](CI.md).

| Build directory | `PLATFORMIO_BUILD_SRC_FLAGS` |
|---|---|
| `.pio/secure-app-build` | `-DADAPTIVE_LORA_SECURE_APP_ONLY=1` |
| `.pio/secure-no-watchdog` | `-DADAPTIVE_LORA_LOOP_WATCHDOG=0` |
| `.pio/secure-fixed-sf` | `-DADAPTIVE_LORA_FIXED_SF_COMPARISON=1` |

In a POSIX shell:

```sh
PLATFORMIO_BUILD_DIR=.pio/secure-app-build PLATFORMIO_BUILD_SRC_FLAGS='-DADAPTIVE_LORA_SECURE_APP_ONLY=1' pio run -e heltec_wifi_lora_32_V3_secure
```

In PowerShell, in a shell used only for this option set:

```powershell
$env:PLATFORMIO_BUILD_DIR = '.pio/secure-app-build'
$env:PLATFORMIO_BUILD_SRC_FLAGS = '-DADAPTIVE_LORA_SECURE_APP_ONLY=1'
pio run -e heltec_wifi_lora_32_V3_secure
```

To upload, keep the directory and the flags and add
`-t upload --upload-port COMx` with the observed port. Give the installer
the same artifacts, for example `--build-dir .pio/build/heltec_rotation`.
Then send `status` and check the reported options.
[Upload and provision](BENCH_RUNBOOK.md)

### Host options

| Name | Kind | Effect |
|---|---|---|
| `ADAPTIVE_LORA_NATIVE_TEST` | Macro set by `env:native` | Builds the production modules against the host fakes. Never set it for firmware. |
| `ADAPTIVE_LORA_LONG_SOAK` | Macro | Builds `test_secure_link` with only the stationary 128-Client sweep: `1` for seeds 41 to 48, or one seed from 41 to 48 |
| `ADAPTIVE_LORA_REPLAY_LOG` | Environment variable | Gateway log that `test_schedule_replay` repeats |
| `ADAPTIVE_LORA_BENCH_SCENARIO` | Environment variable | One scenario for `test_virtual_bench` instead of its tests: registered Clients, live Clients, seconds, warm-up in s, report interval in s, share of lost Beacons, limit of 1 % (`1` or `0`), seed, flash queue (`1` or `0`). All nine are needed, separated by commas |
| `ADAPTIVE_LORA_WEAK_RETURN` | Environment variable | `FIRST,LAST`: `test_virtual_bench` prints the return times of weak Clients for this range of seeds instead of its tests |
| `ADAPTIVE_LORA_RANDOM_FAULTS` | Environment variable | `FIRST,LAST`: `test_virtual_bench` runs its test with random resets, outages and packet loss once for each seed of this range instead of its tests |
| `ADAPTIVE_LORA_HOST_EXPERIMENTS`, `ADAPTIVE_LORA_SANITIZE` | Macro, environment variable | The long experiments and the sanitizer runs of the [nightly job](CI.md#what-each-check-does) |
| `ADAPTIVE_LORA_MBEDTLS_DIR` | Environment variable | Mbed TLS 3.6.6 source directory for the host tests, when it is not in the PlatformIO package folder. [CI setup](CI.md#set-up-the-tools) |

Host tests take macros through `PLATFORMIO_BUILD_FLAGS`, for example
`PLATFORMIO_BUILD_FLAGS=-DADAPTIVE_LORA_ROTATION=1 pio test -e native -f test_wire_v9_pair`.
[Verification matrix](../agents/VERIFY.md#verification-matrix)

## Lifecycle

| Lifecycle | Changes | Source | Settings |
|---|---|---|---|
| Compile-time invariant | With a firmware release | `include/radio_config.h`, `include/project_config.h`, `src/common/protocol/`, `src/common/protocol/demand_schedule.h` | Modulation, SFs, frame period, guards, crypto allowances, frame and buffer sizes, registry limit, ADR parameters. Every board of a network must agree. |
| Board profile | With the build environment | `include/board_profile.h` | SX1262 pins, SPI clock, TCXO, regulator, PA overcurrent limit, RF band, TX power range |
| Build option | With an option build | [Build options](#build-options) | Scheduler, fixed-SF baseline, default workload, loop watchdog |
| Provisioned | Offline, then a reboot | `alora_nvs`: role record `alora_v7cfg/device`, credential record `alora_sec/v7` | [Site and network settings](#provisioned-settings), keys |
| Session order | At each Gateway session start, and when a Client confirms a newer session | `alora_nvs`: `alora_ses/gateway`, `alora_ses/floor`, 4 B each | Last session number of the Gateway, highest session a Client confirmed. An absent record reads as 0, and so does an unreadable Client record. A Gateway with an unreadable record starts no session: it stores 1 B in its place, also for later starts. If NVS drops the whole entry because its header is damaged, the record counts as absent. An NVS image replaces both records (ADR-071). [Session recovery](OPERATIONS.md#recover-a-gateway-session) |
| Negotiated | Each span, in the signed Beacon | Wire v11 | Length of the span, Client, byte limit and SF of each table slot, members of the list, and the rescue rule |
| Client boot number | Before first TX and on anchor loss | `alora_ses/boot_v8` | High 20 bits in flash, low 12 bits in RAM. The 8 B record stores the high counter and its complement. [Boot numbers](THREAT_MODEL.md#cryptographic-design) |
| Delivery mode | With `delivery on` or `delivery off`, then a reboot | `alora_fifo` flash partition | [Delivery mode](#delivery-mode) |
| Runtime | While running | Serial console | `help`, `status`, `health`, `probe`, `reboot`, staged changes. No setting changes while the radio runs. |

## Role record format

Schema 3 is 36 B, little endian:

| Offset | Size | Field |
|---:|---:|---|
| 0 | 4 | Magic `0x4344464D` |
| 4 | 2 | Schema, 3 |
| 6 | 1 | Role: 1 Gateway, 2 Client |
| 7 | 1 | Workload: 0 application, 1 synthetic |
| 8 | 2 | Network ID |
| 10 | 2 | Node ID |
| 12 | 2 | Gateway ID |
| 14 | 1 | Payload ceiling, B |
| 15 | 1 | RF flags: bit 0 band filter declared, other bits 0 |
| 16 | 4 | Report interval, ms |
| 20 | 4 | Channel frequency, kHz |
| 24 | 1 | TX power, dBm, two's complement |
| 25 | 1 | Regional profile ID: 1 `ID_920_923`, 2 `US_FCC_15_249`, 3 `US_FCC_15_247_FHSS`, 4 `EU_868_SRD` |
| 26 | 1 | Regional profile revision |
| 27 | 1 | Reserved, 0 |
| 28 | 2 | Antenna gain, 0.1 dBi, two's complement |
| 30 | 2 | Feeder loss, 0.1 dB |
| 32 | 4 | FNV-1a checksum of bytes 0–31 |

The firmware still reads two older schemas. Schema 2 is 32 B: the same
fields up to offset 24, reserved bytes at 15 and 25–27, and the checksum at
offset 28. Schema 1 is 24 B: the fields up to offset 19, reserved bytes at
7, 14 and 15, and the checksum at 20. Neither names a regional profile, so
the board reports `rf_profile_missing` and stays in provisioning, where the
console stages the old fields. The firmware never rewrites a record at boot.
`config save` and the provisioning tool write schema 3.
[Add a regional RF profile to an older record](OPERATIONS.md#add-a-regional-rf-profile-to-an-older-record)

The checksum detects accidental damage. Every save reads the record back and
compares it byte for byte.

## Credential network profile binding

The `AL08` credential ends with a SHA-256 digest over 7 B: frequency in kHz
(u32, little endian), TX power in dBm (signed byte), payload ceiling (u8)
and regional profile ID (u8). Format 2 of `generation.json` lists the four
values under `network_profile`, and the installer checks them against both
records before it connects to the board. `SECURE_PROFILE` reports
`profile_binding=bound`. An older `AL07` credential has no digest and loads
with `profile_binding=legacy,warning=legacy_unbound_profile`.

## Schedulability and memory

Every buffer holds the 64 B DATA limit, so the payload ceiling changes no memory
bound. A larger ceiling puts fewer slots in a frame. The
[capacity table](SCHEDULED_LINK.md#frame-capacity) uses 32 B.
[Admission at start](RF_PROFILES.md#schedule-feasibility)

<img src="../research/figures/firmware-memory.svg" alt="Static RAM and flash use of the default wire v11 image, with CI limits and flash partitions" width="100%">

The default wire v11 image uses 66,768 B of static RAM and 497,648 B of flash at `c5998a88`. That leaves 4,912 B of static RAM under the CI limit. The figure shows those build totals and the flash partitions. [Build log](../../logs/build/iteration-100-build.log) · [Assurance](ASSURANCE.md#status)
The application allocates nothing on the heap in its hot paths. A static runtime object holds its buffers. The heap
serves task stacks, drivers, NVS and Mbed TLS. `event=SECURITY_MEMORY` reports the free
heap, its lowest value and the unused stack of the loop task. The [board runs](BUILD_MEMORY.md#iteration-104-board-runs)
recorded them for one pair with a registry of one Client. With a full registry they are NOT MEASURED. The CI build fails when static RAM passes 71,680 B or the program passes
524,288 B. [Size limits](CI.md#what-each-check-does)

## Module boundaries

```mermaid
flowchart TD
    entry["entry: src/main.cpp"] --> app["app: runtime, link, security, queue, storage adapter"]
    app --> diagnostics["diagnostics: serial log, OLED"]
    app --> radio["radio: driver, SX1262 adapter"]
    app --> settings["settings: role record codec and validation"]
    diagnostics --> radio
    diagnostics --> settings
    settings --> protocol["protocol: Beacon codec, calendar, slot selection, SF rule, payload types"]
    diagnostics --> protocol
    app --> protocol
    protocol --> config["config: modulation, board profile, resource limits"]
    radio --> config
    settings --> config
```

Dependencies point down only. SDK and board headers stay in the adapters and
the composition root.
[`tools/test_architecture.py`](../../tools/test_architecture.py) checks these
rules. [Repository map](../agents/REPO_MAP.md#firmware)

## Compile-time parameters

| Parameter | Value | Source |
|---|---|---|
| Modulation | BW125, CR 4/5, preamble 8, explicit header, CRC, sync word 0x12 | `include/radio_config.h` |
| Spreading factors | Beacon SF9, DATA SF7 to SF10 | `include/radio_config.h` |
| Frame | 7.5 s, at most 32 table slots and 32 open slots, a 400 ms tail | `beacon_frame.h` |
| Maximum frames per span (Adaptive Mode) | 32 | `kMaxFrames` |
| Maximum entries per Beacon | 64 | `kMaxEntries` |
| Maximum table slots per span without a compact list | 128 | `kPlainSlots` |
| Maximum table slots per span with a compact list, beside at most 62 entries | 216 | `kMaxSlots` |
| Rescue slot | SF10, on frame numbers divisible by 3 or in each frame, more than 480 s from the end of the last Beacon. The limit is 2,400 s, or up to 4 h with a clock estimate. | [Protocol](SCHEDULED_LINK.md#rescue-slot) |
| DATA attempts retained per Client | 64 | `SpanAttempts` in `secure_link.h` |
| Launch time, retune lead and clock guard of a slot | 60 ms, 20 ms and 1.5 ms for each frame since the Beacon, 48 ms at most and in open slots | `multiclient_protocol.h`, `span_schedule.h` |
| Crypto allowances | 40 ms for DATA, 200 ms signing, 300 ms verification | `secure_wire.h` |
| Hand-over to the application | 20 ms | `beacon_frame.h` |
| Sizes | 28 B header, 237 B packet, 64 B payload | `project_config.h`, `secure_wire.h` |
| Registry | Up to 128 Clients | `multiclient_protocol.h` |
| Selection and SF rule | [Protocol](SCHEDULED_LINK.md#slot-selection) | `span_schedule.h`, `demand_schedule.h` |
| Regional profiles | Table version 1, four profiles | `include/regional_profiles.h` |

[Timing budget](RF_PROFILES.md#timing-budget)
