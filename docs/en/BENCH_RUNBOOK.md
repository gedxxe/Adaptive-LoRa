# Setup and field test

[Home](../../README.md) · [Protocol](SCHEDULED_LINK.md) · [Build options](BUILD_OPTIONS.md) · [Results](PROGRESS.md) · [简体中文](../zh-CN/BENCH_RUNBOOK.md)

For the first pair and the expansion to eight Clients, use the [field trial checklist](FIELD_TRIAL.md).

## Before powering a board

Use a Heltec WiFi LoRa 32 V3.4, a suitable 50-ohm antenna or load and a
stable regulated 5 V supply with at least 500 mA input capability. Attach
the antenna or load before power, even on a single board. A provisioned
board can start transmission at boot. Check the physical RF variant,
connector and antenna markings. Use an authorized RF setup for radiated
tests.

Connect one board directly using a USB-C **data** cable. Verify its CP210x
port appears and disappears in Windows Device Manager and
`pio device list`. Check **Ports**, **Universal Serial Bus devices** and
**Other devices**. Record the alias, VID/PID and COM port. If the bridge
appears without a port, use the [Silicon Labs driver](https://www.silabs.com/software-and-tools/usb-to-uart-bridge-vcp-drivers).
Wait for a confirmed port before upload or capture.

## Flash the firmware

For the first bench run, select **`heltec_wifi_lora_32_V3_secure`** in
PIOArduino and use the default options. Both boards use this wire-v7,
schedule-4 image. Credentials select the role. `native` runs on the host.
Upload both roles with the matching partition table and verify matching
`DELIVERY_MODE` results from `status`. Record mode defaults to on. For
a comparison against earlier raw-payload captures, use `delivery off`
on both roles and record the choice. [Delivery mode](CONFIGURATION.md#delivery-mode)
Use a clean build environment with no option flags and build once for
both boards. After upload, check `protocol=7` in `STATUS` and
`schedule_version=4` in `SECURE_PROFILE`. On the Gateway, check
`scheduler=ROTATION` and `adr_options=none` in `SCHEDULE_CONFIG`.
[Option variants](BUILD_OPTIONS.md)

Set up the project Python and PlatformIO from the checkout root. Every
board, Gateway or Client, runs the same image. Close any open monitor
and replace `COMx` with the board's observed port.
[Toolchain setup](../agents/VERIFY.md#prerequisites)

```powershell
pio device list
pio run -e heltec_wifi_lora_32_V3_secure -t upload --upload-port COMx
pio device monitor --port COMx --baud 115200
```

The upload writes the bootloader, the partition table and the
application. It leaves the `alora_nvs` partition, which holds the role
and credentials, in place. A routine firmware update therefore keeps a
working network provisioned. A board without valid credentials reports
`CONFIG_INVALID` and `PROVISIONING` with `result=radio_disabled`, and
its radio stays off. [Partition table](../../partitions.csv)

The supported layout is the unprotected 8 MB test board. Devices with
Secure Boot, flash encryption or a different layout need their own
approved upload process. LoRa DATA encryption is separate from ESP32
flash encryption. The test boards store credentials in plaintext.

## Provision a new network

1. Use the project Python on the trusted provisioning host. The
   toolchain setup installs the generator dependencies. Describe the network in a
   [deployment profile](CONFIGURATION.md#deployment-profiles): registry
   size, frequency, TX power, the [regional RF profile](RF_PROFILES.md),
   the antenna gain and feeder loss of the installation, the payload
   ceiling and the workload. Create all images of one network together in
   a new private directory outside the checkout. Fill in the
   [site template](../../tools/profiles/site-template.json.example)
   for the actual installation first.

   ```sh
   python tools/secure_provision.py --check --profile SITE_PROFILE.json
   python tools/secure_provision.py --bin --out PRIVATE_NEW_DIRECTORY --profile SITE_PROFILE.json
   ```

   Quote any paths with spaces. Use the images only after the generator
   reports success. For a host-only check, generate test images in a
   temporary directory outside the checkout, run the offline tests and
   remove the test images and manifest afterward.
   [Offline checks](SECURE_DEPLOYMENT.md#install)

   The generator refuses a network that its regional profile does not
   permit on this board, and names the firmware's reason, for example
   `rf_eirp_exceeds_limit`. It prints the configuration values. Start
   the second command only after preflight succeeds. Site authorization
   is required before radiating.

2. Flash the firmware, then check the board's own image with the
   installation command below without `--apply`. Rerun with `--apply`
   when the checks pass. Repeat for each Client with its `client-N.bin`
   and its observed port. Use the installer Python selected in the
   secure deployment guide. [Installer Python](SECURE_DEPLOYMENT.md#select-the-installer-python)

   ```sh
   python tools/install_secure_nvs.py --port COMx --image PRIVATE_NEW_DIRECTORY/gateway-1.bin --apply
   ```

3. Press RESET and send `status`. Check the role, the node ID, the
   credential generation, `stored_schema=3` and the selected profile.

The installer checks the ESP32-S3 protection state, the flash size, the
partition table and the installed application against the local build.
It writes only `alora_nvs` and compares the readback. Omit `--apply` for
the checks without a flash write. An empty partition can be installed directly. A recognized identity
requires `--replace` for a different image. Reassignment also requires
`--allow-identity-change`. Ambiguous data is preserved, even with these flags. The images contain plaintext credentials. Restrict access and keep
them out of Git and shared logs. Give each board only its own image.

## Update a provisioned network

For a layout- and credential-compatible update, upload the new firmware
to each board with the flash command. Keep `alora_nvs` intact. Match
the wire version, schedule revision and build options across the entire
network before resuming service. [Flash command](#flash-the-firmware) ·
[Migrate or roll back firmware](SECURE_DEPLOYMENT.md#migrate-or-roll-back-firmware)

## Migrate a board provisioned before 0.3.0

Releases before `0.3.0` kept the role and credentials in the default
`nvs` partition, which the Arduino core can format at startup (ERR-023).
Keep the board on the bench and upload the current image first. A board
that has no record in `alora_nvs` reports `PROVISIONING` with the radio
off. Use the installer Python to run the following command without
`--apply` as a preflight. Rerun with `--apply` to copy the old partition
into `alora_nvs`.

```sh
python tools/install_secure_nvs.py --port COMx --from-default-nvs --apply
```

The installer checks for both `alora_v7cfg` and `alora_sec` in default
`nvs`. Use this route when the target is empty. A byte-identical copy needs
no write. Preserve a nonempty ambiguous target for offline recovery.
Missing NVS headers do not identify a previous partition layout.
Reset and check `status`.
The current firmware reads the new copy. Schema 1 or 2 still needs a
regional RF profile before the radio starts. If the default partition
was already formatted, provision a new generation for the whole network.
[Recover a Gateway session](SECURE_DEPLOYMENT.md#recover-a-gateway-session)

<a name="add-a-regional-rf-profile-to-an-older-record"></a>

## Add a regional RF profile to an older record

Firmware with role record schema 3 reads records of schema 1 and 2 but
does not transmit with them, because those records name no regional RF
profile. After the firmware upload such a board reports
`CONFIG_INVALID` with `rf_profile_missing`, `CONFIG` with
`scope=needs_rf_profile` and its `stored_schema`, and `RF_PROFILE` with
`tx_allowed=0`. Its radio stays off. Choose one route:

1. Generate a new network from a deployment profile with
   `profile_version` 2 and install it with `--replace`, as in
   [Provision a new network](#provision-a-new-network). This is the route
   for a whole network.
2. On one board, add the profile on the console and save. The staged
   record keeps the role, IDs and RF values of the old record.

   ```text
   config set rf-profile ID_920_923
   config set antenna-gain-dbi 2.0
   config set feeder-loss-db 0.5
   config set band-filter fitted
   config show
   config save
   reboot
   ```

   The commands show an `ID_920_923` setting. Use the approved profile
   and actual RF values. If the staged frequency or power needs to
   change, set `frequency-khz` or `tx-power-dbm` before saving and keep
   the network on a common channel. Wait for `CONFIG_SAVED` with
   `result=verified_reboot_required` before sending `reboot`. The save
   writes schema 3 when the whole record passes validation.
   Use `band-filter fitted` to declare a fitted Gateway filter and
   `band-filter none` when no filter is fitted. The firmware logs this
   declaration and does not enforce the requirement.
   [Gateway filter requirement](RF_PROFILES.md#profiles)

A Gateway under a profile with a duty-cycle limit stays silent after every
reset until the profile's window has passed, about 61 min for a 1 h
window. The firmware cannot tell how long the board was off, so it
assumes the whole budget was used just before the reset.
[Airtime accounting](RF_PROFILES.md#airtime-accounting)

## Replace or revoke credentials

Create a new generation from the previous one, so it keeps its
revocations. Add any further IDs to the deployment profile's `revoke`
list, for example `[3]` for Client 3. Each output directory holds
`generation.json` with the lineage and a digest of every image (ADR-072).
Install the new generation on every active board with `--replace`, which
allows the installer to overwrite existing NVS data:

```sh
python tools/secure_provision.py --bin --out PRIVATE_NEW_DIRECTORY --profile PROFILE.json --previous PRIVATE_OLD_DIRECTORY
python tools/install_secure_nvs.py --port COMx --image PRIVATE_NEW_DIRECTORY/client-2.bin --apply --replace
```

The installer refuses an image whose digest differs from its manifest, a
generation that does not descend from the one on the board, and a Gateway
image that registers a revoked position again. Revoked positions have no
usable key and still take their turn in the registry. A valid old flash
snapshot written directly to a board can still restore old credentials
without a hardware rollback control. Use a firmware-only reinstall to
keep `alora_ses`. If the Gateway's storage needs to be replaced, rotate
the entire network. [Recover a Gateway session](SECURE_DEPLOYMENT.md#recover-a-gateway-session)

## Confirm delivery

On each board, `status` reports `fw=0.3.0-alpha.1`, `protocol=7`,
`profile=secure`, `build_id=adaptive-lora` and `loop_watchdog=1`. The
next line is `SECURE_PROFILE,schedule_version=4`. The Gateway also reports
`SCHEDULE_CONFIG` with `period_us=15000000`, the `registered_count` of
the generation, `max_group=8`, `payload_ceiling_bytes=32` for the bench template, `adr_rule=LEGACY`,
`adr_options=none` and `scheduler=ROTATION`. Option images report their
own values.
[Build options](BUILD_OPTIONS.md)

Each board also reports `RF_CONFIG` with the `frequency_khz` and
`tx_power_dbm` of its role record, and `CONFIG` with the payload
ceiling, the workload and `stored_schema`. Check that every board of
the network shows the same frequency and payload ceiling.
[Configuration](CONFIGURATION.md#effective-configuration)

`RF_PROFILE` names the regional profile, its revision, the computed
`eirp_ddbm` and the role's `eirp_limit_ddbm` in 0.1 dBm, the duty cycle and
`tx_allowed`. `AIRTIME` reports the transmit time charged since boot
(`tx_us`), refused transmissions, the worst-case transmit time of admitted
frames (`reserved_tx_us`), the frames held back (`frames_deferred`) and
the time used and allowed in the current window. Under a duty-cycle
profile the Gateway logs `V3_BEACON_TX` with `result=airtime_wait` while
its budget cannot hold a frame and `result=airtime_resumed` when it
starts again. A Client logs `V3_REQUEST_TX` with `result=airtime_wait`
and its display shows `AIR WAIT`.
[RF profiles](RF_PROFILES.md)

When airtime is available, the first Gateway `V3_BEACON_TX` with
`result=started` follows one superframe and one slot guard after session
start. A Client
with the synthetic workload reports `auto_sample=1` and attempts to queue
a test record every `hello_interval_ms`, 3,000 ms by default, when the
delivery path permits it. At the default 32 B ceiling, the stock record
contains a 6 B record header and 26 B synthetic body. The Client sends a
Request when its group is scheduled. At 115200 baud, match `APP_PAYLOAD,` with `bytes=32` on the
Gateway and `V3_PAYLOAD_RESULT` with `result=accepted` on the Client for
the same frame ID.

`beacon=synced` and the display's `SYNC` indicate a recent verified Beacon.
`LAST WAIT` means no verified Grant or feedback yet. `LAST STALE` means
the last such exchange is at least two superframes old. A Client waiting
for its next group can still be in sync. `SEARCH` means it is listening
for a new Beacon.

For an application Client, select `workload=application` in its role
record. `SECURE_PROFILE` then shows `auto_sample=0`. The option
`ADAPTIVE_LORA_SECURE_APP_ONLY=1` changes the build's default workload.
The provisioned role record selects the workload at boot. The console command
`probe` reports `SECURE_PROBE` with `result=queued` after successful
submission. In record mode the body is limited to the ceiling minus 6 B.
Expect `busy` during an unsafe flash window or a mode change,
`queue_full` at FIFO capacity and `store_failed` on a local store failure.
In raw mode an occupied slot returns `busy` and a ceiling below the 32 B
probe body returns `too_large`. A Gateway or inactive Client reports
`inactive`. `config show` prints the staged record. Use `status`
to see the active role. Save settings only in provisioning mode, and
keep the role and IDs consistent with the installed credential record.

`status` also prints one `HEALTH` line, `state=OK` in normal operation.
The command `health` adds `DELIVERY`, which on a Gateway counts radio
reception, authentication, application acceptance and durable storage
separately, and `QUEUE` when the application attached a queue. After the
third abnormal reset in a row, `mode=RESTART_HOLD` means the radio start
is deferred while the console stays usable. States, diagnostics and
recovery: [Operations](OPERATIONS.md).

Before a long field run, match three consecutive one-pair reports in both
captures at close range. Then interrupt and restore the Gateway and
check that the pair delivers another report. Use the recorded frame IDs
to identify the failing stage if the pair stalls. A Beacon TX start
shows only the Gateway's launch. `beacon=search`, `no_matching_grant`,
and a DATA result of `retry_exhausted_unknown` locate different failures.
`security_launch_late` means sealing consumed the launch window.
`radio_launch_late` means the window ran out during radio preparation.
For either result, use the event and frame ID to identify which slot
was skipped and check the next scheduled attempt.

## Run the field test

Use synthetic samples and an authorized RF setup. Every role record
names a regional RF profile; the firmware refuses to transmit without one
and checks the frequency, EIRP and duty cycle against it. The checks do
not replace type approval or the site's own conditions. Confirm the
permitted frequency, antenna gain, EIRP and airtime for the actual setup
before radiating, and run the [bench validation](#validate-the-radio-on-the-bench)
first.

1. Run one Gateway and Client 2 close together for at least five complete
   frames. Then power-cycle the Gateway and check that the Client
   reconnects after the restarted Gateway's quiet superframe.
2. Add Clients up to 4, then up to 8, with all boards stationary. Capture
   at least two complete sweeps. The bring-up gate is that every ID
   delivers and acknowledges DATA, and there are no duplicate
   application deliveries, unexpected resets, missing serial streams or
   unexplained timing faults.
3. Test Client restart, Gateway restart, simultaneous restart and restored
   signal after loss. Test loss of SF9 control separately from DATA loss
   at SF10.
4. In a separate run, move one Client while keeping the Gateway and peers
   fixed. Record departure and stop times, antenna orientation and
   obstacles. Hold each stop for at least six of that Client's
   opportunities after a change in SF. To check SF10, look for `TX SF10`,
   then `ACKED DATA SF10`, and continuing SF9 control exchanges. If SF10 is
   never granted, distinguish an over-budget group (`adr=recovery_budget`
   or `adr=budget_limited`) from loss of SF9 control (`SEARCH` or missing
   Request and Grant).
5. Record first-attempt and final delivery, SF, missed slots, resets, log
   drops, `SECURITY_TIMING`, `SECURITY_MEMORY` and `ADR_TIMING` per board.
   Check missing credentials and stuck `BUSY` on a controlled fixture with
   an RF load, and record the outcome.

**Reading the display.** On every Client page, `TX SF8 CR4/5` means the
last DATA transmission started at SF8. It survives the switch back to
SF9 for control. On page 2, `ACKED DATA SF` changes only after a matching
ACK. Client AGE on page 1 measures time since a valid Grant or bitmap. An
old TX value can persist through an outage. `GROUP WAIT` with `SYNC`
is expected outside a Client's group. `NO GRANT` means its
Request started but no matching Grant arrived. `REQ FAIL` or `NO TX`
reports a local send failure before DATA or a granted frame with no DATA
launch. On page 2, `APP MISSING` means that feedback omitted the
attempted DATA. `APP UNKNOWN` means its delivery could not be confirmed.
The Gateway shows `RX` for the last valid DATA and identifies the sender
on page 1. A dash means no DATA event in this session. The display
updates between radio phases.

**Sizing a site registry.** Register the Clients you deploy, up to 128.
Every registered position takes its turn, so an absent Client still adds
to the sweep. With 32 B samples and every Client at SF7, one sweep of 128
takes 645 s, and Clients that need a higher DATA SF make the groups
smaller. The Gateway keeps SF state in RAM. After a Gateway restart every
Client starts again. In the stationary host soak every Client delivered
within 321 frames (80 min) of a Gateway start. Track slow
Clients through `ADR_PROBE` and the `adr=` value in `V3_LINK_SAMPLE`.
[Rotating schedule](SCHEDULED_LINK.md#rotating-schedule) ·
[ERR-095](ERROR_LOG.md)

**Matched comparisons.** For a fixed-SF7 baseline or another ADR rule,
build all boards with the selected options for each run. Keep the same
firmware commit, Client settings, route and offered load across runs.
[Build options](BUILD_OPTIONS.md#build-an-option-image)

## Save the results

Use the project Python and close monitors before recording. Use the observed ports and a new
directory for each run. Use repeated `--client` arguments in node-ID order.
Use `--board COMx` to record just the Gateway. Opening a serial session
may reset a board. Check boot boundaries before joining runs.

```powershell
$python = (Get-Command python -CommandType Application).Source
$run = Join-Path $env:LOCALAPPDATA 'Adaptive-LoRa/captures/RUN-YYYYMMDD-HHMMSS'
Get-FileHash .pio/build/heltec_wifi_lora_32_V3_secure/firmware.bin
& $python tools/capture_bench.py --gateway COM_GATEWAY --client COM_CLIENT --seconds 120 --out $run
```

For eight Clients, use a new `$run` and the ports for node IDs 2–9:

```powershell
$ports = @('--gateway', 'COM_GATEWAY')
$clients = @('COM_ID2', 'COM_ID3', 'COM_ID4', 'COM_ID5', 'COM_ID6', 'COM_ID7', 'COM_ID8', 'COM_ID9')
foreach ($client in $clients) { $ports += @('--client', $client) }
& $python tools/capture_bench.py @ports --seconds 360 --out $run
```

Fill in the [run record](../../logs/test/RUN_RECORD_TEMPLATE.md). Save the
image hash, board aliases, ports and raw files. Keep raw logs, device
identifiers and private payloads outside Git.

Join the capture into one CSV row per Client per Gateway frame:

```powershell
& $python tools/capture_join.py $run --out (Join-Path $run 'frames.csv')
```

```text
run_id,gateway_boot,frame_id,node_id,client_boot,grant_seen,payload_bytes,data_sf,first_tx,first_received,app_accepted,client_ack,attempts,rssi_dbm,snr_db,rx_us,timing,segment
```

The tool joins `V3_LINK_SAMPLE`, `APP_PAYLOAD` and the Client
`ADR_APPLY`, `V3_DATA_TX` and `V3_PAYLOAD_RESULT` events. Each Gateway boot
starts a new segment. Client columns are `unknown` when that Client's log
is missing or when a frame ID repeats across Gateway boots. Exclude
partial boundary frames. `class=ABSENT` means the Gateway saw no valid
Request. A missing log row alone cannot establish what happened.

The stock Gateway receiver accepts DATA only when its `APP_PAYLOAD` line
fits in the 16-line serial queue. With a full queue the Gateway refuses
the packet, logs `app=refused` and grants no retry, so the Client shows
`APP MISSING`. Check `log_dropped` in `status` before counting such a
report as radio loss. `timing=invalid` identifies a local schedule fault
and is excluded from RF-only comparisons, while any recorded application
delivery still counts in the end-to-end result. `rx_us` is Gateway uptime
at reception, so use it for per-Client gaps within a boot.

For `adr=rx_window_unobserved`, the Gateway could neither establish that
it was listening at the assigned SF before launch nor verify DATA in that
slot. A sample with `class=PRIMARY_MISS` records a usable primary
receive window with no DATA even if timing elsewhere in the frame is
invalid. The Gateway can use that evidence for a bounded SF trial.
`adr=loss_unconfirmed` means the Gateway missed all DATA and the current
Request did not indicate low margin. Match the Client's `V3_DATA_TX` with
the Gateway sample by session, frame and node before attributing the
loss. `step_up` and `recovery_probe` open temporary trials.
`recovery_next` requests the next candidate. `recovery_confirmed` records
a receipt matched during Request processing. `recovery_budget` means the
trial could not fit, `recovery_cooldown` marks the wait after rollback,
and `ADR_PROBE` with `result=expired` marks an unconfirmed trial that
reached its deadline. Record both RSSI and SNR alongside the delivery
result when interference is suspected.

A missed deadline or unexpected reset merits investigation before
using the walk test to compare RF performance.

## Score a hardware acceptance run

Use this procedure for the serial and timing portion of release gate 6.
Set up the [RF bench](#validate-the-radio-on-the-bench) first. Start with
one Gateway and one Client. Use the 902–928 MHz V3.4 boards and connect
each U.FL port to a 50 Ω conducted network with sufficient attenuation,
a terminated fixture, or an antenna in an authorized test setup before
applying power. Use one regulated 5 V supply path per board rated for at
least 500 mA. Record minimum supply voltage and idle and TX current.
Use a data USB connection per board for the 115200 baud serial capture.
Avoid paralleling USB and external power paths. For the timing checks,
probe NSS, SCK, MOSI, BUSY and DIO1 with a common ground and shared
clock as in [P3](EXPERIMENT_PROCEDURES.md#p3-check-timing-against-the-production-windows).

For every population, copy the bench deployment profile to private
storage. Set `clients` to the number on the bench, `payload_bytes` to
32, `workload` to `synthetic` and `interval_ms` to 3000 for the steady
and reset runs. Set the RF fields to the authorized arrangement. Use
[Flash](#flash-the-firmware) and [Provision](#provision-a-new-network) on
all boards. Use one image and credential generation per run. Save the
image hash and setup in the [run record](../../logs/test/RUN_RECORD_TEMPLATE.md).
Check loaded role, ID, and `stored_schema=3` before starting capture.
Wait for traffic to settle. A limited profile can hold TX for 3656.25 s
after boot. Leave the UART bridge powered and use the board RESET switch
or the isolated fixture for the specified reset. Keep serial monitors
closed during the capture. A capture that resets a board on port open
must be repeated with a receive setup that leaves reset deasserted.

| Run | Settings and actions | Capture duration |
|---|---|---|
| B4 steady | Three separate Rotation Mode runs with 1, 4 and 8 registered and connected Clients, at close range. Synthetic traffic on every Client. | 120, 180 and 300 s, respectively, with an unlimited airtime profile. With a duty limit, use at least two hours and extend until every Client has at least two complete roster turns. |
| B4/B11 reset | Three separate one-Client runs. With established traffic capture one Gateway RESET, one Client RESET, and one simultaneous RESET in separate runs. Trigger 60 s into each unlimited-profile capture. With a limited profile, trigger after two complete roster turns. | 300 s per run without the boot hold. Use at least 2 h per run with the hold. Extend to leave at least eight opportunities per Client after the hold. |
| B13 matched | Use the same Clients, payload, reporting mix and RF setup for both images. Run three matched pairs per board count, alternating the starting rule. Use [P1](EXPERIMENT_PROCEDURES.md#p1-compare-the-group-selection-rules) for board counts, application fixture and age measurements, and [Build options](BUILD_OPTIONS.md#build-an-option-image) for FRESHNESS. | 900 s warm-up plus 2700 s observation per image. Extend both images equally until the P1 sent-frame and sample counts are met. |

For B4, also perform the separate control-loss, DATA-loss, walk and
fixed-SF7 comparisons in [Run the field test](#run-the-field-test).
Use a controlled attenuator or fault fixture and record the affected
phase. The steady acceptance ratio is for the close-range bring-up run.
For B11, run the eight [Operations fault checks](OPERATIONS.md#acceptance-criteria)
on their dedicated fixture. Record the loop stop and third hold, radio
reset, ten Gateway power cuts with the idempotent store, 180 s Gateway
outage, removal of one of two Clients, sink timing, 24 h healthy run and
brownout recovery. Save time-stamped `status`/`health` responses and
the application's record-ID ledger as applicable. The reset check below
scores the link's return to service. Use the A1–A8 CSV below to score the
other fixture checks. Use a separately controlled serial terminal for
tests requiring active `health` polling, with timed commands and
responses saved by that terminal. `capture_bench.py` sends only
opening and closing `status` requests. For B13, have the fixture emit
the stock metadata-only `APP_PAYLOAD` event on the Gateway on each
acceptance and keep synthetic payloads. Record only
generation and delivery timestamps, Client IDs and record
IDs for the age comparison. Stock synthetic traffic does not provide
the generation timestamps or the intended `LATEST_VALUE` reporting mix.

Copy this example into a private `acceptance.json` file. Replace the
IDs with the exact roster in the order of `--client` ports. Use
`case` values `steady`, `mixed`, `reset-gateway`, `reset-client`
or `reset-both`. Add `"reset_client_id": 2` for a Client reset (including
`reset-both`), with the actual target ID. `capture_bench.py` embeds
these fields in its machine-readable run record `capture.json`.

```json
{"evidence":"PHYSICAL","case":"steady","client_ids":[2],"scheduler":"ROTATION","rf_profile":"US_FCC_15_249"}
```

```powershell
$python = Join-Path $env:USERPROFILE '.platformio/penv/Scripts/python.exe'
$run = Join-Path $env:LOCALAPPDATA 'Adaptive-LoRa/captures/B4-one'
$ports = @('--gateway', 'COM_GATEWAY', '--client', 'COM_ID2')
& $python tools/capture_bench.py @ports --seconds 120 --metadata acceptance.json --out $run
& $python tools/capture_join.py $run --out (Join-Path $run 'frames.csv')
& $python tools/bench_acceptance.py $run (Join-Path $run 'frames.csv')
```

Use a fresh directory each time and repeat `--client COM_IDn` for each
additional Client. Use the capture duration from the table. Keep
`capture.json`, the raw logs and the chunk journals together. For reset
runs the checker orders boot and Gateway Beacon receipts with the
host monotonic timestamps. Probe traces supply the physical TX timing.

For exact TX checks, follow P3 and export `timing.csv` with one row per
TX start, including retries and boundary frames. Use a shared timebase.
`stream` is the serial alias (`gateway`, `client`, `client-2`, and so
on), and `tx_index` is the 1-based start ordinal on that stream.
Copy `event`, `frame_id` and `sequence` from the matching serial row.
`slot_us` is the reconstructed scheduled start, `edge_us` the
SET_TX edge, and `end_us` the TX_DONE edge. Use integer microseconds
with one common origin, including across resets. Preserve the decoded
roster, Grant, retry masks and physical anchors with the raw trace.
For the Beacon use the session lattice origin. A probe export without
the necessary anchor does not establish an exact TX check.

```text
stream,tx_index,event,frame_id,sequence,slot_us,edge_us,end_us
```

For measured duty, append `rf_start_us,rf_end_us` to that header and fill
both columns for every row. Use a calibrated power detector or
zero-span spectrum analyzer on the same timebase. Capture continuously
for at least one full profile window. Record the RF threshold and use
intervals that include ramp-up and ramp-down. Check for RF bursts with
no matching serial TX before scoring. The digital columns alone can
score slot timing and leave measured airtime NOT MEASURED.

For B8, copy the [blank site template](../../tools/profiles/site-template.json.example),
replace each `null` from the site record, and run
`python tools/secure_provision.py --check --profile site.json`.
This offline check creates no keys or images.

For physical B10 duty scoring, pass `--timebase timebase.csv` with the
[shared acquisition markers](../../tools/fixtures/bench/timebase.csv.example).
Export one row per stream from the same start and end markers recorded
on the common acquisition clock. Keep the original traces. The scorer
checks that the markers agree and bound the envelope intervals. This
checks the exported evidence. Clock synchrony and calibration require
the instrument traces. The [blank instrument CSV](../../tools/fixtures/bench/instruments.csv.example)
contains the existing summary fields.

- PASS means the supplied evidence meets the named criterion.
- FAIL means a criterion or an evidence consistency check failed.
- BLOCKED means the RF data fit the duty limit and shared-clock markers are missing.
- NOT MEASURED means the required measurement is absent or incomplete.
  A zero CLI exit can still contain NOT MEASURED results.

Export one summary row per board from the instrument traces using the
B10 method and keep the original traces. Report the supply voltage
minimum for the nominal 5 V path, source rating, idle and TX current,
maximum measured conducted power corrected for path loss, and worst
timings per board. Use 0 ppm for the Gateway reference and each
Client's measured drift relative to it.

For `PHYSICAL` scoring, save `CONFIG`, `RF_CONFIG`, `RF_PROFILE`,
`SECURE_PROFILE` and `STATUS` for each board. Use one bound AL08
generation. Recreate the joined CSV with the current tool. It marks a
Grant unknown when its boot segment or Gateway session is ambiguous.
The instrument CSV power, antenna gain and feeder loss must match the
logged settings. A criterion marked NOT MEASURED remains open.

```text
stream,supply_v_min,supply_capacity_ma,idle_ma,tx_ma,requested_dbm,conducted_dbm_max,antenna_gain_dbi,feeder_loss_db,retune_us_max,turnaround_us_max,rearm_us_max,relative_drift_ppm
```

```powershell
& $python tools/bench_acceptance.py $run (Join-Path $run 'frames.csv') `
    --timing (Join-Path $run 'timing.csv') --instruments (Join-Path $run 'instruments.csv')
```

For B11 add `--reliability reliability.csv` using the schema
`case,metric,value`. Export one integer value per named metric from
the dedicated A1–A8 fixture runs. Use the time of the physical action
as zero for elapsed times. Use the worst board or time where a field
combines several boards or times. Keep the underlying fixture traces.

| Case | Metric names and how to collect them |
|---|---|
| A1 | `watchdog_resets`, `first_hold_boot`, `initial_hold_ms`, `final_hold_ms` from boot and HEALTH. Poll during the third hold. Record `max_console_ms` from request to response and `hold_to_init_ms` between `radio_deferred` and `RADIO_INIT` on the board clock. |
| A2 | `initial_init_failures`, `initial_restart_failures`, `last_initial_restart_ms` from failed init to last fast restart, `degraded_states` from HEALTH, `degraded_probes`, `min_probe_gap_ms` from the late RADIO_RESTART events while holding the fault, and `watchdog_resets`. Continue for at least two degraded probes. |
| A3 | Take `gateway_cuts` from the fixture. Compare the offered and persisted record-key ledgers for `offered_records`, `missing_records`, `unexpected_records` and `duplicate_stores`. Sum `store_errors` from the Client queue counters across all fault segments. |
| A4 | `outage_ms` from the fixture, `latest_client_link_lost_ms` from the final Client to first report LINK_LOST, `clients_without_link_lost`, `starts_after_link_lost` before power returns, and `clients_without_recovery` after return. Poll each Client near the 135 s bound and retain the request/response timestamps. |
| A5 | `registered_clients`, `turns_to_unreachable` (count that ID's complete roster turns after removal), `wrong_unreachable_ids` from `first_unreachable` in Gateway HEALTH, `other_client_deliveries` while the target is absent. |
| A6 | `worst_sink_us` from Gateway DELIVERY with the intended application under load. |
| A7 | `healthy_seconds`, `history_write_delta` and `log_drop_delta` between the initial and final status snapshots, and `in_run_boots` after the initial snapshot. |
| A8 | `induced_brownouts` from the fixture, `uncounted_brownouts` from matching the fixture events to the HEALTH counters, `first_hold_boot` in the consecutive sequence, `recovered_boards` and `unrecovered_boards` from delivery and ACK after restoring supply. |

For B13 add `--deliveries (Join-Path $run 'deliveries.csv')` using the
P1 schema `node_id,period_s,sample_id,rx_s,generated_s`. Include warm-up
deliveries and use the workload start as zero. Use zero duplicate
sample IDs per Client as the record-level gate. The tool reports
normalized mean age and time above twice the period for each Client.
For an extended matched observation set `mixed_observation_seconds`
to the planned duration after warm-up in both run records. Compare
the age results between the two runs.

| Report criterion | Invariant and source |
|---|---|
| Application delivery and duplicates | Zero repeated `APP_PAYLOAD` callbacks for a session, frame, Client and Client boot. Require one acceptance and one matching Client ACK for 100% of complete roster opportunities in the steady run, and 100% of Gateway-observed Requests in mixed and reset runs. Every Client must deliver. These are close-range acceptance targets for the B4 bring-up gate, using the [delivery semantics](SCHEDULED_LINK.md#delivery-semantics). The stock log distinguishes application acceptance from a durable write. |
| Schedule | Zero timing faults and Beacon dispatch spread below 60 ms at lattice points in each session. With complete probes, require every SET_TX edge in `[slot, slot + window)`, with a 60 ms window for Beacon, Request and DATA, and 220 ms for Grant and bitmap. Require TX_DONE no earlier than 80 ms before nominal completion and less than 80 ms after it for Request and DATA or 240 ms for signed control. Measured duration must be within one symbol plus 1 ms of the nominal value. [Schedule timing](SCHEDULED_LINK.md#schedule-timing) |
| Airtime | Every board stays within the declared profile's window limit. For `ID_920_923` the limit is 36.000 s in every 3600 s window. Serial `toa_us` is nominal. Measured duty uses RF-envelope edges with continuous coverage of at least one full window. [RF profiles](RF_PROFILES.md#airtime-accounting) |
| Revisit | Observe each ID at least twice in one session. Count only Beacons with timely Gateway TX completion. Maximum gap is `N` sent Beacons in Rotation Mode, with consecutive groups in registry order. In Freshness Mode use `3N − 1`, the conservative form of `2 × sweep + N − 1` since at least one Client fits per frame. For 1, 4 and 8 Clients the bounds are 1, 4 and 8, or 2, 11 and 23 sent Beacons, respectively. [Rotating schedule](SCHEDULED_LINK.md#rotating-schedule) |
| Reset recovery | Exactly one observed BOOT on the specified board in each reset run. Require post-boot delivery with ACK within eight eligible turns per affected Client, with a new Gateway session or Client boot as applicable. A regulatory hold is excluded before counting a reset Client's eligible turns. [P5 recovery](EXPERIMENT_PROCEDURES.md#p5-measure-restart-recovery) |
| Log privacy | Zero extra fields in framed events and `APP_PAYLOAD`, zero byte-dump/secret fields and zero stock synthetic markers. This checks observable output against the metadata-only logging rule. Use synthetic data and keep raw logs private. |

Exit code 0 means no evaluated criterion failed. The configuration check
accepts both `band_filter=0` and `band_filter=1`. The operator verifies
the filter in step 13. [Bench validation](#validate-the-radio-on-the-bench)

A missing instrument CSV or an unscheduled reset is `NOT MEASURED`. For B4 require capture,
configuration, delivery, duplicates, revisit, timing, profile airtime
and privacy checks to pass in all three steady runs. For B11 require the
planned reset checks and all A1–A8 rows to pass in their corresponding
fixtures. For B13 require the same link and scheduler checks for both
rules and the P1 sample-age export for the comparison. File the
instrumented results with the gate 6 evidence. The fixtures in
`tools/fixtures/bench` are HOST evidence.

<a name="validate-the-radio-on-the-bench"></a>

## Validate the radio on the bench

This procedure turns the provisional RF and timing values of the
[timing budget](RF_PROFILES.md#timing-budget) into measurements. Until a
run passes, every value below stays NOT MEASURED. Use a shielded
enclosure or conducted connections, never a radiating antenna, for steps
1–4.

**Instruments and minimum specifications.**

| Instrument | Requirement |
|---|---|
| Spectrum analyser | 9 kHz–3 GHz, RBW 1 kHz–1 MHz, RMS detector, channel power, 99 % occupied bandwidth, zero span with ≤ 10 µs resolution, amplitude accuracy ±0.5 dB or better, external 10 MHz reference input |
| Frequency reference | 10 MHz, ≤ 0.1 ppm, for example a GPS-disciplined oscillator, connected to the analyser |
| Average power sensor | 800 MHz–1 GHz, −30 to +20 dBm, ±0.2 dB, as a cross-check of the analyser's channel power |
| Attenuators and cables | 50 Ω, DC–3 GHz, rated ≥ 2 W, 30 dB plus 10 dB, with the U.FL-to-SMA pigtail; measure the whole path loss at the test frequency with the analyser's tracking generator or a VNA and record it |
| Logic analyser | ≥ 4 channels, ≥ 25 MS/s for edge timing, ≥ 1 MS/s with ≥ 2 h of memory or streaming for duty-cycle runs, 3.3 V thresholds |
| Supply | Regulated 5 V, ≥ 500 mA, with a current reading |
| Filter check (Gateway under `ID_920_923`) | VNA or analyser with tracking generator to measure the fitted band filter's rejection at 915 MHz and 925 MHz |

**Measurement points.** SX1262 NSS (GPIO 8), BUSY (GPIO 13) and DIO1
(GPIO 14) at the ESP32-S3 pins or the nearest pads, with ground at the
radio shield; RF at the board's antenna connector through the pigtail and
attenuators; the 5 V supply current. Probe a Gateway and a Client on the
same logic analyser with a common ground for the drift and turnaround
steps.

**Capture format and names.** Keep raw captures outside Git, in the run
folder of [Save the results](#save-the-results). Name each file
`<test>-<board>-<sf>-<power>.<ext>`, for example
`toa-gateway-sf9-14dbm.csv`. Export logic captures as CSV with the
columns `time_s,nss,busy,dio1`; analyser traces as CSV with
`frequency_hz,level_dbm` or `time_s,level_dbm`, plus a screenshot; power
readings as CSV with `time_s,power_dbm`. Record in the
[run record](../../logs/test/RUN_RECORD_TEMPLATE.md) the firmware hash,
the profile, every attenuator and cable loss, the analyser settings and
the serial capture of both boards.

**Steps, sample counts and acceptance.**

| Step | Quantity | Method | Samples | Accept |
|---:|---|---|---|---|
| 1 | Conducted power | Channel power over 125 kHz, RMS, at each requested power the site uses and −9, 0, 14 and 22 dBm, at SF7, SF9 and SF10; add the path loss | 10 packets per setting | Every reading ≤ requested power + 1.0 dB (`txPowerAllowanceDdb`). Otherwise record an error entry and raise the allowance before any radiated use. |
| 2 | EIRP | Step 1 result + antenna gain − feeder loss, with the antenna gain from its data sheet or a calibrated range | Per installation | ≤ the role's EIRP limit of the profile. A radiated EIRP measurement needs a calibrated antenna range and is outside this procedure. |
| 3 | Occupied bandwidth | 99 % OBW, RBW 1 kHz, at SF7 and SF10 | 10 sweeps per SF | ≤ the profile's maximum channel width, and centre ± OBW/2 inside the profile band |
| 4 | Frequency error | Peak or demodulated carrier against the 10 MHz reference, at the provisioned frequency | 10 packets per board, after 1 min and after 30 min powered | \|error\| keeps the occupied channel inside the profile band; record the ppm value |
| 5 | Time on air | Logic analyser: NSS rising edge after SET_TX to DIO1 rising edge (TX_DONE); cross-check 5 packets in analyser zero span | 30 per packet type: Beacon, Request, Grant, bitmap, DATA at SF7–SF10 | Within one symbol plus 1 ms of `lora::timeOnAirUs` for the packet length |
| 6 | Duty cycle | Logic analyser on DIO1 and NSS of the Gateway and one Client for ≥ 2 h under `ID_920_923`, 8 registered Clients, synthetic workload; sum TX time in every 3600 s window, sliding by 1 s | 1 continuous run per role, ≥ 2 h | Every window ≤ 36.000 s per role; no transmission in the first 3656.25 s after a reset |
| 7 | Retune | NSS of the first SetModulationParams command to BUSY low after RX is armed, SF9 to each DATA SF and back | 30 per direction and SF | Worst case below the 20 ms retune lead; report p50, p99 and maximum |
| 8 | Turnaround | DIO1 TX_DONE to BUSY low after SetRx, and DIO1 RX_DONE to NSS of the next SET_TX | 30 each | Worst turnaround plus worst retune ≤ the 80 ms radio guard |
| 9 | RX re-arm | DIO1 RX_DONE or the end of a refused TX to BUSY low after the next SetRx | 30 | ≤ the 80 ms receive half-window |
| 10 | Late TX | SET_TX NSS edge against the slot start reconstructed from the calendar and a common timebase ([P3](EXPERIMENT_PROCEDURES.md#p3-check-timing-against-the-production-windows)) | Every DATA and control TX of step 6 | No SET_TX at or after slot start + launch window (60 ms Beacon, Request and DATA, 220 ms Grant and ACK bitmap) |
| 11 | Drift | Gateway Beacon TX_DONE against Client Beacon RX_DONE on one analyser | ≥ 240 frames or 2 h | Relative drift × 15 s ≤ 1 ms; report ppm |
| 12 | BUSY | Longest BUSY high per command | All commands of steps 5–9 | Record the maximum; any value > 1 ms needs an error entry |
| 13 | Band filter | S21 of the fitted filter at 915 MHz and 925 MHz relative to 921.5 MHz | 1 per filter | > 50 dB rejection (Kepmen 05/2024, Lampiran Bab II angka 7) |

A failed step stops radiated use under that profile. Record the result,
the instrument settings and the log names in the build memory and update
the [timing budget](RF_PROFILES.md#timing-budget) labels only from a
passing run.
