# Setup and field test

[Home](../../README.md) · [Protocol](SCHEDULED_LINK.md) · [Build options](BUILD_OPTIONS.md) · [Results](PROGRESS.md) · [简体中文](../zh-CN/BENCH_RUNBOOK.md)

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

Every board, Gateway or Client, runs the same image. Close any open
monitor and replace `COMx` with the board's observed port.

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

1. In a trusted environment using PlatformIO's Python, install the
   generator dependencies once. Create all images of one network together
   in a new private directory outside the checkout. `--clients` sets the
   registry size, from 1 to 128. The defaults are network 1 and Gateway 1,
   so `--clients 8` creates Clients 2–9.

   ```sh
   python -m pip install cryptography esp-idf-nvs-partition-gen==0.2.0
   python tools/secure_provision.py --bin --out PRIVATE_NEW_DIRECTORY --clients 1
   ```

   On Windows, use `& (Join-Path $env:USERPROFILE '.platformio/penv/Scripts/python.exe')`
   if `python` points to another interpreter. Quote any paths with
   spaces. Use the images only after the generator reports success.

   For a site, describe the network in a
   [deployment profile](CONFIGURATION.md#deployment-profiles) with its
   frequency, TX power, payload ceiling and workload, and pass it with
   `--profile` instead of the network options. The generator prints the
   values it wrote.

2. Flash the firmware, then install the board's own image. Repeat for each
   Client with its `client-N.bin` and its observed port.

   ```sh
   python tools/install_secure_nvs.py --port COMx --image PRIVATE_NEW_DIRECTORY/gateway-1.bin --apply
   ```

3. Press RESET and send `status`. Check the role and node ID.

The installer checks the ESP32-S3 protection state, the flash size, the
partition table and the installed application against the local build.
It writes only `alora_nvs` and compares the readback. Omit `--apply` for
the checks without a flash write. It installs into an empty partition or
over data left by an earlier partition layout. It refuses to overwrite
existing NVS data unless you add `--replace`, and it refuses unreadable
data. The images contain plaintext credentials. Restrict access and keep
them out of Git and shared logs. Give each board only its own image.

## Update a provisioned network

Upload the new firmware to each board with the [flash command](#flash-the-firmware).
Skip credential generation and installation. Wire v7 needs the same
release on the Gateway and every Client, so update all boards of a network
before the next run.

## Migrate a board provisioned before 0.3.0

Releases before `0.3.0` kept the role and credentials in the default
`nvs` partition, which the Arduino core can format at startup (ERR-023).
After uploading `0.3.0` such a board reports `PROVISIONING` with the radio
off. Copy its existing record into `alora_nvs` without generating new
credentials:

```sh
python tools/install_secure_nvs.py --port COMx --from-default-nvs --apply
```

The installer first checks that the default `nvs` partition holds both
the `alora_v7cfg` and `alora_sec` namespaces. Press RESET and check
`status`. The copy in `nvs` is no longer read. If the default partition
was already formatted, provision a new generation for the whole network.

## Replace or revoke credentials

Create a new generation with `--revoke ID` as needed. Install it on every
active board with `--replace`, which allows the installer to overwrite
existing NVS data:

```sh
python tools/install_secure_nvs.py --port COMx --image PRIVATE_NEW_DIRECTORY/client-2.bin --apply --replace
```

Revoked positions have no usable key and still take their turn in the
registry. A valid old flash snapshot can restore old credentials without
a hardware rollback control. After restoring a board from a flash backup,
provision a new generation for all active boards.

## Confirm delivery

On each board, `status` reports `fw=0.3.0-alpha.1`, `protocol=7`,
`profile=secure`, `build_id=adaptive-lora` and `loop_watchdog=1`. The
next line is `SECURE_PROFILE,schedule_version=2`. The Gateway also reports
`SCHEDULE_CONFIG` with `period_us=15000000`, the `registered_count` of
the generation, `max_group=8`, `payload_ceiling_bytes=32`, `adr_rule=LEGACY`
and `adr_options=none`. Option images report their own values.
[Build options](BUILD_OPTIONS.md)

Each board also reports `RF_CONFIG` with the `frequency_khz` and
`tx_power_dbm` of its role record, and `CONFIG` with the payload
ceiling, the workload and `stored_schema`. Check that every board of
the network shows the same frequency and payload ceiling.
[Configuration](CONFIGURATION.md#effective-configuration)

After boot the Gateway listens for one superframe, so its first
`V3_BEACON_TX` with `result=started` appears about 15 s later. A Client
with the synthetic workload reports `auto_sample=1` and queues a
32-byte test sample every
`hello_interval_ms`, 3,000 ms by default. With Client 2 the first sample
is `ID=0002|SEQ=0001|MSG=HELLO WORLD`. It sends a Request when its group
is scheduled. At 115200 baud, match `APP_PAYLOAD,` with `bytes=32` on the
Gateway and `V3_PAYLOAD_RESULT` with `result=accepted` on the Client for
the same frame ID.

`beacon=synced` and the display's `SYNC` indicate a recent verified Beacon.
`LAST WAIT` means no verified Grant or feedback yet. `LAST STALE` means
the last such exchange is at least two superframes old. A Client waiting
for its next group can still be in sync. `SEARCH` means it is listening
for a new Beacon.

An application that supplies its own payloads uses the build option
`ADAPTIVE_LORA_SECURE_APP_ONLY=1`. Such a Client reports `auto_sample=0`.
The console command `probe` queues one test report in either build when
the queue is free. It reports `busy` for a pending report and `inactive`
on a Gateway or a Client without valid provisioning. `config show`
prints the installed role. `config save` works only while the radio is
off, and the saved role must match the installed credential record.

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

Use synthetic samples and an authorized RF setup. The default records
use 915.0 MHz and a 22 dBm TX request, with BW125, SF9 control and
CR4/5; a deployment profile sets the frequency and power. Confirm the
permitted frequency, antenna gain, EIRP and airtime for the actual setup
before radiating.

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
old TX value can persist through an outage. `GROUP WAIT` with
`BEACON SYNC` is expected outside a Client's group. `NO GRANT` means its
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
change only the Gateway image and keep the same Clients, route and
offered load. [Build options](BUILD_OPTIONS.md#build-an-option-image)

## Save the results

Close monitors before recording. Use the observed ports and a new
directory for each run. Use repeated `--client` arguments in node-ID order.
Use `--board COMx` to record just the Gateway. Opening a serial session
may reset a board. Check boot boundaries before joining runs.

```powershell
$python = Join-Path $env:USERPROFILE '.platformio/penv/Scripts/python.exe'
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

Probe DIO1, NSS, BUSY and SCL with high-impedance probes. Measure at least
30 transitions per SF pair used, including both directions and return to
control SF. Check the observed tail and worst transition against the 20 ms
retune lead and 80 ms receive half-window. Record drift over complete
15 s frames. A missed deadline or unexpected reset merits investigation
before using the walk test to compare RF performance.
