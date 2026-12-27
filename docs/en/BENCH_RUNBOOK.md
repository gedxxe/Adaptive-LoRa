# Setup and field test

[Configuration](CONFIGURATION.md) · [RF profiles](RF_PROFILES.md) · [Operations](OPERATIONS.md) · [简体中文](../zh-CN/BENCH_RUNBOOK.md)

## Before powering a board

Use two 902–928 MHz boards of the supported V3.4 variant, two USB data
cables and a regulated 5 V supply rated for at least 500 mA per board.
Attach a suitable antenna or 50 Ω load before powering either board,
even if its role is unknown. Keep it attached until power is off.
Confirm the approved frequency, EIRP, antenna setup and airtime. Use
a shielded or conducted setup if radiated operation is not authorized.
For a conducted link use rated attenuation and verify receiver input
power. Keep range, delivery and timing marked NOT MEASURED until tested.

## Prepare the computer

Use the repository checkout and the [pinned tools](CI.md#set-up-the-tools).
From its root, run `pio device list` with one board connected at a time
and record its port. In these commands `COMx` means the selected port.
Keep credentials and captures in a private directory outside Git.

## Flash the firmware

For Adaptive Mode use `heltec_wifi_lora_32_V3_secure`. For Rotation Mode
use `heltec_rotation`. Start with the same build on both boards. Record
the commit, image SHA-256 and environment. Build the chosen environment first to install the toolchain.
Use `pio system info` to find the Core Directory. In the commands,
`esppython` means `penv/bin/python` in that directory, or
`penv/Scripts/python.exe` on Windows. Close the monitor before using the port.

```sh
esppython -m esptool --port COMx flash-id
esppython -m esptool --port COMx get-security-info
pio run -e heltec_wifi_lora_32_V3_secure -t upload --upload-port COMx
```

Before upload confirm ESP32-S3, 8 MB flash, Secure Boot disabled, Flash
Encryption disabled and secure download mode disabled. Stop if the
target does not match. Flash and install credentials as separate
operations. With the matching partition table, the upload preserves
`alora_nvs`. An unprovisioned board reports `CONFIG_INVALID` and
`PROVISIONING` with `result=radio_disabled`.

## Provision a new network

Use an approved deployment profile with `clients=1`. See the
[profile fields and examples](CONFIGURATION.md#deployment-profiles).
Set the RF fields for the actual setup. For a synthetic pair start at
32 B and set the report interval to suit the Beacon cadence. Create the
images in a new private directory.

```sh
python tools/secure_provision.py --check --profile PROFILE.json
python tools/secure_provision.py --bin --out PRIVATE_NEW_DIRECTORY --profile PROFILE.json
esppython tools/install_secure_nvs.py --port COMx --image PRIVATE_NEW_DIRECTORY/gateway-1.bin
esppython tools/install_secure_nvs.py --port COMx --image PRIVATE_NEW_DIRECTORY/gateway-1.bin --apply
```

The example uses Gateway ID 1. Repeat the installer check and install
with `client-2.bin` on the Client. For a Rotation image add
`--build-dir .pio/build/heltec_rotation` to the installer to select the
flashed files. Connect only the target board.
Reset the board after installation. For a board with existing
credentials follow [replacement](OPERATIONS.md#replace-or-revoke-credentials).
Stop on an installer error and preserve its output.

## Migrate a board provisioned before 0.3.0

Back up the partition table, role, credentials and queue before any write.
On an older board also back up the default `nvs` before an upload:

```sh
esppython -m esptool --chip esp32s3 --port COMx read-flash 0x9000 0x5000 old-nvs.bin
```

Confirm that `alora_nvs` is unused. After upload, run the check and apply
only if it succeeds:

```sh
esppython tools/install_secure_nvs.py --port COMx --from-default-nvs
esppython tools/install_secure_nvs.py --port COMx --from-default-nvs --apply
```

If the installer rejects the old record, retain the backup and follow
[migration](OPERATIONS.md#migrate-or-roll-back-firmware). If the record has
no profile, follow the [older record procedure](OPERATIONS.md#add-a-regional-rf-profile-to-an-older-record).

## Check both boards

```sh
pio device monitor --port COMx --baud 115200
```

Run `status` and `health`. Check against
[the preflight table of fields](OPERATIONS.md#check-every-board).
Capture both ports with their own timestamps.

## What a duty-cycle-limited test looks like

The conservative reset charge counts for 3656.25 s with a 1 h window.
This is **ANALYTICAL**, from the [airtime account](RF_PROFILES.md#airtime-accounting).
Pacing and available airtime can add delay. Start recording before the first
Beacon. Use `AIRTIME` and `V8_BEACON_TX` to distinguish a wait
from a fault. Use the [pacing calculation](RF_PROFILES.md#control-plane-options)
for the actual roster and echo count.

## Confirm delivery

Follow a transmitted `V8_BEACON_TX` to `V8_BEACON_RX`. Acquisition may
show `anchor_only` before a Beacon permits DATA. Match `V8_DATA_TX`
and `V8_DATA_RX` by session, frame and slot. Check the sink result and
the ACK in the next sent Beacon. On the Client, require `APP ACCEPTED`
or an increasing `DELIVERY.app_accepted`. The Gateway result alone
does not show the Client received the ACK.

### Read the display

| Page | Read |
|---|---|
| `LINK` | `SEARCH` or `SYNC`, frame, peer RSSI and SNR |
| `DATA` | DATA count, `RETRY`, `APP OK`, Client result and `ACKED DATA SF` |
| `ACK` | `ACK FRAME`, `SLOTS`, `ACK`, `ECHOES` |

`GROUP WAIT` means no assigned slot. `NO TX`, `AIR WAIT` and
`SESS HOLD` distinguish a missed launch, time limit and candidate
session backoff. Use serial to diagnose any provisioning or radio error.

### If the pair does not deliver

Follow [fault diagnosis](OPERATIONS.md#diagnose-a-fault). Compare logs
from both boards before changing configuration. Wait through a scheduled
airtime hold with the approved RF setup attached.

## Run the field test

Run the [two-board procedure](EXPERIMENT_PROCEDURES.md#two-board-conformance-test)
before the [industrial trial](EXPERIMENT_PROCEDURES.md#industrial-trial).
Record the agreed antenna geometry, power, profile, traffic and interference.
Measure Beacon reception and DATA acceptance separately.

### Change the power

Keep the profile, channel and workload fixed. For the new power validate
EIRP and make a new generation when the field is credential-bound.
Follow [configuration](CONFIGURATION.md#changing-a-setting).

### Stop conditions

Stop if RF authorization or the load is uncertain, supply falls outside
the board requirements, or the configuration changes during a run.
Keep fault captures private, with the time and cause of the stop.

### More Clients

Check one Client first. For a larger registry, make a generation with the
intended count and install one image per board. For the two-mode experiment
use eight registered positions with only one Client board.

## Save the results

Keep raw serial captures, instrument traces, firmware digest, environment,
power settings and the test manifest together outside Git. Publish only
anonymized summaries. Classify board results as BENCH or FIELD.

## Score a hardware acceptance run

Use the [capture fields and pass checks](EXPERIMENT_PROCEDURES.md#files-for-the-scorer).
Confirm the scorer understands the `V8_*` events before using its output.
Otherwise review the matched events and traces with the same criteria.

<a name="validate-the-radio-on-the-bench"></a>

## Validate the radio with instruments

Use [RF validation](EXPERIMENT_PROCEDURES.md#rf-validation) for frequency,
power, occupied bandwidth, airtime and duty. Use common-clock RF edges
for airtime and instrument timestamps for slot guards.
