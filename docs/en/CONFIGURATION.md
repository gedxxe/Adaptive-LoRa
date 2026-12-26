# Configuration

[Home](../../README.md) · [Field test](BENCH_RUNBOOK.md) · [Protocol](SCHEDULED_LINK.md) · [Build options](BUILD_OPTIONS.md) · [Results](PROGRESS.md) · [简体中文](../zh-CN/CONFIGURATION.md)

Every setting has one source and one lifecycle. The firmware validates
the provisioned settings at boot, before the radio starts. A value
outside its range, a damaged record, a newer schema or a record that
fails its [regional RF profile](RF_PROFILES.md) keeps the radio off and
the board in provisioning. The settings on this page do not change wire
v7.

## Lifecycle

| Lifecycle | Changes | Source | Settings | Reason |
|---|---|---|---|---|
| Compile-time invariant | With a firmware release | `include/radio_config.h`, `include/project_config.h`, `src/common/protocol/`, `src/app/adr_policy.h` | Modulation, SFs, superframe, guards, crypto budgets, frame and buffer sizes, the registry limit, ADR parameters | Airtime, the slot calendar, memory bounds and the wire agreement depend on them. Every node must agree. `static_assert` checks and the [consistency checker](../../tools/check_consistency.py) enforce them. |
| Board profile | With the build environment | `include/board_profile.h` | SX1262 pins, SPI clock, TCXO, regulator, PA overcurrent limit, RF band, TX power limits | Hardware facts of one board and RF variant |
| Build option | With an option build | [Build options](BUILD_OPTIONS.md) | Gateway scheduler, ADR rule, fixed-SF baseline, SF experiments, default workload, loop watchdog | Research comparisons. `status` reports the effective options and workload. |
| Provisioned | Offline, then a reboot | Role record `alora_v7cfg/device` and credential record `alora_sec/v7` in `alora_nvs` | Role, IDs, frequency, TX power, regional profile, antenna gain, feeder loss, band filter, payload ceiling, workload, report interval, registry size, keys | Site and network settings |
| Session order | At each Gateway session start and a Client's first confirmation of a newer session | `alora_ses/gateway` (Gateway) and `alora_ses/floor` (Client) in `alora_nvs`, 4 B each | The Gateway's last session number and the highest Gateway session a Client confirmed | Clients refuse Beacons of older sessions across resets (ADR-071). An absent record reads as 0. Overwriting the NVS partition replaces the stored order with the image's contents. [Session recovery](SECURE_DEPLOYMENT.md#recover-a-gateway-session) |
| Negotiated | Every frame, in signed wire-v7 messages | Beacon and Grant | Superframe period, the budget of each registry position, DATA SF | The Gateway decides and the Clients verify |
| Runtime | While running | Serial console | `status`, `probe`, `reboot`, staged changes | No setting changes while the radio runs |

## Provisioned settings

The role record holds these fields. The console keys work in
provisioning mode; [changing a setting](#changing-a-setting) describes
both routes.

| Field | Console key | Unit | Range | Default | Notes |
|---|---|---|---|---|---|
| Role | `role` | — | `gateway`, `client` | Unset | Must be set |
| Network ID | `network-id` | — | 1–65535 | 1 | |
| Node ID | `node-id` | — | 1–65534 | 2 | A Gateway's node ID equals its Gateway ID |
| Gateway ID | `gateway-id` | — | 1–65534 | 1 | |
| Report interval | `hello-interval-ms` | ms | 1000–3,600,000 | 3000 | Synthetic workload only |
| Channel frequency | `frequency-khz` | kHz | 902,063–927,937 | 915,000, provisional | The 125 kHz channel stays inside the board's 902–928 MHz band. Use one value on every board of a network. |
| TX power | `tx-power-dbm` | dBm | −9 to 22 | 22 | Requested SX1262 output. The profile checks it with a 1.0 dB allowance and as EIRP. |
| Regional RF profile | `rf-profile` | — | A profile name of [RF profiles](RF_PROFILES.md#profiles) | None | Required. The record stores the profile ID and its revision. |
| Antenna gain | `antenna-gain-dbi` | dBi, one decimal | −10.0 to 30.0 | 0.0 | From the antenna data sheet or a measurement |
| Feeder loss | `feeder-loss-db` | dB, one decimal | 0.0 to 30.0 | 0.0 | Cable, connectors and any attenuator between radio and antenna |
| Band filter | `band-filter` | — | `none`, `fitted` | `none` | Installer's filter declaration, recorded in `RF_PROFILE`. See the [Gateway filter requirement](RF_PROFILES.md#profiles). |
| Payload ceiling | `payload-bytes` | B | 1–64 | 32 | On the Gateway: the DATA bytes reserved for each registry position and announced in the Beacon. On a Client: its largest sample and the largest budget it accepts. Use one value on every board of a network. |
| Workload | `workload` | — | `application`, `synthetic` | `synthetic`; `application` with `ADAPTIVE_LORA_SECURE_APP_ONLY` | Client only. `synthetic` queues a 32 B bench sample each report interval. `application` sends only what the application submits. |

The credential record holds the registry size, 1–128, the credential
generation, the keys and, in format `AL08`, the network profile digest.
`tools/secure_provision.py` creates it. The NVS key remains `alora_sec/v7`.

Cross-field rules:

- A Gateway's node ID equals its Gateway ID. A Client's node ID differs
  from it and lies inside the registry of its credential record.
- A synthetic Client needs a payload ceiling of at least 32 B.
- The role and IDs of the role record match the credential record, or
  the board stays in provisioning with `security_invalid_record`.
- An `AL08` credential requires the provisioned frequency, TX power,
  payload ceiling and regional profile ID to match its digest. A mismatch
  reports `security_profile_mismatch` and keeps the radio disabled.
- A Client drops a Beacon that announces a budget above its own ceiling
  and logs `V3_DROP` with `invalid_group`. A sample above the announced
  budget ends as `NOT_ADMITTED`.

| Error | Meaning |
|---|---|
| `config_length` | The record is not 24 B (schema 1), 32 B (schema 2) or 36 B (schema 3) |
| `config_corrupt` | Wrong magic number, checksum, reserved byte or RF flag |
| `unsupported_schema` | The schema does not match the record size, or is newer than 3 |
| `rf_profile_missing` | A valid record without a regional profile, such as every schema 1 or 2 record |
| `rf_profile_unknown`, `rf_profile_revision`, `invalid_antenna_gain`, `invalid_feeder_loss`, `rf_band_outside_board`, `rf_hopping_required`, `rf_lbt_required`, `rf_profile_not_verified`, `rf_channel_not_permitted`, `rf_bandwidth_not_permitted`, `rf_conducted_power_exceeds_limit`, `rf_eirp_exceeds_limit`, `rf_dwell_exceeds_limit`, `rf_duty_cycle_below_one_packet` | The record fails its regional profile on this board. [Checks](RF_PROFILES.md#checks-before-the-radio-starts) |
| `schedule_gateway_frame_exceeds_access_rule`, `schedule_client_frame_exceeds_access_rule` | One frame needs more transmit time than the profile allows. [Schedule feasibility](RF_PROFILES.md#schedule-feasibility) |
| `invalid_role`, `invalid_network_id`, `invalid_node_id`, `invalid_gateway_id` | A field outside its range |
| `gateway_id_mismatch`, `client_id_conflict` | The role and IDs disagree |
| `invalid_hello_interval`, `invalid_frequency`, `invalid_tx_power`, `invalid_payload_ceiling`, `invalid_workload` | A field outside its range |
| `synthetic_sample_exceeds_ceiling` | A synthetic Client whose ceiling is below 32 B |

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

Schema 2, used before ADR-065, is 32 B: the same fields up to
offset 24, reserved bytes at 15 and 25–27, and the checksum at 28.
Schema 1, written before `0.3.0`, is 24 B: the fields up to offset 19 with
a reserved byte at 7 and two at 14, and the checksum at 20. Both name no
regional profile. The firmware reads them with the defaults above for the
missing fields and reports `rf_profile_missing`: the board stays in
provisioning with the radio off and the console stages the old fields.
It never rewrites a record at boot. `config save` and the provisioning
tool write schema 3. An image with schema 2 reads only schemas 1 and 2,
so a schema 3 board stays in provisioning there.
[Add a regional RF profile to an older record](BENCH_RUNBOOK.md#add-a-regional-rf-profile-to-an-older-record)

The checksum detects accidental damage. Every save reads the record
back and compares it byte for byte. [Migrate or roll back firmware](SECURE_DEPLOYMENT.md#migrate-or-roll-back-firmware)

## Credential network profile binding

`AL08` changes the credential magic from `AL07` and appends 32 B after
the existing keys. The digest is SHA-256 over 7 B in this order: frequency
in kHz as a little-endian 32-bit unsigned integer, TX power in dBm as a
signed byte, payload ceiling in bytes and regional profile ID as two
unsigned bytes. Format 2 of `generation.json` records these four values
under `network_profile`. The installer checks the manifest against both
records before connecting to the board. The role schema and wire version
stay at 3 and 7, respectively.

Older `AL07` credentials still load with a valid role record. The boot
`SECURE_PROFILE` line reports `profile_binding=legacy` and
`warning=legacy_unbound_profile`. New credentials that pass the check
report `profile_binding=bound`.

## Schedulability and memory

Every buffer holds the 64 B DATA limit, so the payload ceiling changes
no memory bound. A build-time assertion checks that one Client at 64 B
and SF10 fits a 15 s frame. A native test serves all 128 registry
positions once per sweep for every ceiling from 1 to 64 B at every DATA
SF, with each group inside the frame. A larger ceiling puts fewer
Clients in a frame, so a sweep takes longer. The
[capacity tables](SCHEDULED_LINK.md#frame-capacity) use 32 B.

![Internal SRAM, static runtime object and flash of the default firmware image](../research/figures/firmware-memory.svg)

The application allocates nothing on the heap in its hot paths. One static
object of 37,248 B holds every buffer, so a build that links also fits.
The heap region serves the task stacks, the drivers, NVS and Mbed TLS.
`event=SECURITY_MEMORY` reports the free heap, its lowest value and the
unused stack of the loop task. These three values are NOT MEASURED on this
release. The build stops when static RAM passes 61,440 B or the program
passes 524,288 B. [Budget](CI.md)

## Effective configuration

At boot and on `status` the firmware reports the values it runs with:

```text
event=CONFIG,scope=loaded,role=CLIENT,network_id=7,node_id=2,gateway_id=1,schema=3,validity=valid,hello_interval_ms=3000,frequency_khz=921500,tx_power_dbm=14,payload_ceiling_bytes=48,workload=application,stored_schema=3
event=RF_PROFILE,profile=ID_920_923,revision=1,table_version=1,evidence=verified,antenna_gain_ddbi=20,feeder_loss_ddb=5,band_filter=1,eirp_ddbm=165,eirp_limit_ddbm=200,duty_ppm=10000,duty_window_s=3600,tx_allowed=1,reason=ok
event=RF_CONFIG,board=heltec_wifi_lora_32_v3,frequency_khz=921500,tx_power_dbm=14,bandwidth_khz=125,coding_rate=4/5,preamble_symbols=8,sync_word=0x12,control_sf=9,data_sf=7-10,ocp_ma=140,band_khz=902000-928000
event=AIRTIME,limited=1,tx_us=0,transmissions=0,refused=0,reserved_tx_us=0,calendar_us=0,frames_deferred=0,window_used_us=36000000,window_limit_us=36000000,window_s=3600,available_us=0
```

A board whose record names no profile reports `scope=needs_rf_profile`,
`validity=rf_profile_missing` and the `stored_schema` of its record.
`RF_PROFILE` reports the EIRP the firmware computes, the role's limit and
`tx_allowed`. It also logs the installer's `band_filter` declaration. The
firmware does not enforce the Gateway filter requirement. `AIRTIME`
reports actual and reserved transmit time.
[Airtime accounting](RF_PROFILES.md#airtime-accounting) The
Gateway's `SCHEDULE_CONFIG` line repeats the payload ceiling with the
superframe, the registry size, the ADR rule and the SF options. `STATUS`
reports the release, the wire version and the loop watchdog. A board in
provisioning without a readable record reports
`scope=inactive_defaults` and the reason in `validity`.

## Changing a setting

Provisioning is offline and changes take effect after a reboot.

1. For a network, generate new records with `tools/secure_provision.py`,
   from a [deployment profile](#deployment-profiles) or its options, and
   install them with `tools/install_secure_nvs.py`, as in the
   [setup guide](BENCH_RUNBOOK.md#provision-a-new-network). A new
   frequency, TX power, payload ceiling or regional profile ID needs a new
   credential generation on every active board. Follow the
   [re-provisioning procedure](SECURE_DEPLOYMENT.md#re-provision-the-network-profile).
2. On a board in provisioning mode, the console stages changes with
   `config set <key> <value>`, shows them with `config show` and
   writes them with `config save`. A save validates the whole role record,
   including the regional profile checks, writes schema 3, reads it back
   and compares it, then asks for a
   reboot. The console writes only the role record. For a board with
   `AL08` credentials, keep its four bound fields at the generation's
   values when saving local settings. Recheck `status` after reboot for
   the credential match and schedule feasibility. A running board refuses `config save` with
   `secure_config_install_offline`.

## Deployment profiles

A deployment profile is a JSON file that describes one network for
`tools/secure_provision.py`. It holds no secrets. Generation rejects JSON
with duplicate keys. Direct CLI provisioning requires explicit
`--frequency-khz`, `--tx-power-dbm`, `--rf-profile`,
`--antenna-gain-dbi` and `--feeder-loss-db`. Pass either the JSON file or
the direct options. The tool checks the resulting settings
against the firmware's rules, including the regional profile for both
roles, and writes the same frequency, TX power, profile, antenna gain,
feeder loss, band filter and payload ceiling into every record of the
network, and the workload into each Client record. The Gateway record
names the application workload.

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
| `profile_version` | Yes | Format of the file, 2. A version 1 file names no regional profile and is refused. |
| `network`, `gateway` | Yes | Network ID and Gateway ID |
| `clients` | Yes | Registry size, 1–128 |
| `frequency_khz`, `tx_power_dbm` | Yes | The site's RF settings. They have no default here, so a site never inherits the provisional bench frequency. |
| `rf_profile`, `antenna_gain_dbi`, `feeder_loss_db` | Yes | The regional profile name and the installation's antenna gain and feeder loss in dB with at most one decimal |
| `band_filter` | No | `true` declares a fitted band filter on the Gateway, default `false` |
| `revoke` | No | Client IDs left out of this generation, default none |
| `payload_bytes` | No | Payload ceiling, default 32 |
| `workload` | No | Client workload, default `synthetic` |
| `interval_ms` | No | Report interval, default 3000 |

For rotation, use `--previous` and edit the `revoke` list in the profile.
The `--revoke` flag belongs to the route without `--profile`.
[Rotate a generation](SECURE_DEPLOYMENT.md#generate-a-credential-generation)

An unknown or missing field, a value outside its range, or a network
option given together with `--profile` stops the tool before it creates
the output directory, as does a network that its regional profile does
not permit on this board.
[`tools/profiles/`](../../tools/profiles/) holds two templates: the bench
pair under `US_FCC_15_249` at −5 dBm, and eight application Clients under
`ID_920_923` at 921.5 MHz. Both assume a 2.0 dBi antenna. Confirm the
permitted frequency, EIRP and airtime and the actual antenna before using
either at a site.

```sh
python tools/secure_provision.py --bin --out PRIVATE_NEW_DIRECTORY --profile tools/profiles/bench-pair.json
```

Without a profile, `--frequency-khz`, `--tx-power-dbm`, `--payload-bytes`,
`--workload`, `--rf-profile`, `--antenna-gain-dbi`, `--feeder-loss-db` and
`--band-filter` set the same fields. `--rf-profile`, `--antenna-gain-dbi`
and `--feeder-loss-db` have no default.

## Module boundaries

```mermaid
flowchart TD
    entry["entry: src/main.cpp"] --> app["app: runtime, link, SF policy, security, storage adapter"]
    app --> diagnostics["diagnostics: serial log, OLED"]
    app --> radio["radio: driver, SX1262 adapter"]
    app --> settings["settings: role record codec and validation"]
    diagnostics --> radio
    diagnostics --> settings
    settings --> protocol["protocol: codec, calendar, rotation, wire v7, payload types"]
    diagnostics --> protocol
    app --> protocol
    protocol --> config["config: modulation, board profile, resource limits"]
    radio --> config
    settings --> config
```

Dependencies point down only. SDK and board headers stay in the
adapters and the composition root, and the SF policy includes only its
parameters. [`tools/test_architecture.py`](../../tools/test_architecture.py)
checks these rules on every Python test run.

## Compile-time parameters

| Parameter | Value | Source |
|---|---|---|
| Modulation | BW125, CR4/5, preamble 8, explicit header, CRC, sync word 0x12 | `include/radio_config.h` |
| Spreading factors | Control SF9, DATA SF7–SF10 | `include/radio_config.h` |
| Superframe | 15 s, 300 ms tail | `multiclient_protocol.h` |
| Radio guard and retune lead | 80 ms and 20 ms | `multiclient_protocol.h` |
| Crypto allowances | 40 ms symmetric, 200 ms signing, 300 ms verification | `secure_wire.h` |
| Frames | 28 B header, 96 B inner frame, 237 B envelope, 64 B DATA | `project_config.h`, `secure_wire.h` |
| Group and retries | 8 Clients per frame, 4 attempts, 4 retry slots | `multiclient_protocol.h` |
| Registry | Up to 128 Clients | `multiclient_protocol.h` |
| SF policy | `kAdrParams`, `params_version` 6 | `src/app/adr_policy.h` |
| Regional profiles | Table version 1, four profiles | `include/regional_profiles.h` |
| Airtime | SX1262 LoRa time on air | `include/lora_airtime.h` |

[Protocol reference](SCHEDULED_LINK.md) · [Build options](BUILD_OPTIONS.md) · [Assurance](ASSURANCE.md)
## Delivery mode

The stock image defaults to record delivery on a blank `alora_fifo`
partition. It occupies 256 KiB at `0x680000` in the previously unused
space. The two application slots, both NVS partitions and the credential
schema keep their original offsets and sizes. Store-and-forward appends
and removes records only in `alora_fifo`. Flash payloads are unencrypted
at rest on the stock board. Store only data approved for this device.

Upgrade Gateway and Clients together using the new firmware and its
partition table through the ordinary firmware upload procedure. Preserve
existing credentials and session state. The installer verifies the
partition table against the build and writes only `alora_nvs` when
provisioning is separately requested. If a board reports delivery mode
blocked, check the partition table and stored identity before retrying.
Missing, unreadable or inconsistent storage keeps the managed link off.

`delivery on` and `delivery off` pause new samples and wait for local
pending samples to finish before they store the setting and restart.
Use the current mode command to cancel a pending change. Change the
Gateway after the Clients have drained. The Gateway and all Clients
must match. To return to an earlier firmware, drain the backlog while
both roles still use record mode. Verify depth zero and accepted samples,
then switch both roles off. Use `health` to check the queue depth. Retain
the new partition table and use the older app image only with the same
app offsets. Preserve NVS. A new
credential generation or node cannot claim the prior node's backlog.

The record header consumes 6 B of the provisioned DATA ceiling.
The stock synthetic sample and `probe` use the remaining bytes when
record mode is active. Allow more than 6 B for record mode. Applications
must handle `BUSY`, `QUEUE_FULL` and `STORE_FAILED`. Retrying an
uncertain flash commit after a reset may require an application sample ID.
Flash operation timing, wear and recovery on the ESP32-S3 remain B11
bench work.
