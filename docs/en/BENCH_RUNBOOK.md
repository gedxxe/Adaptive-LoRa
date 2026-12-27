# Setup and field test

[Home](../../README.md) · [Protocol](SCHEDULED_LINK.md) · [Configuration](CONFIGURATION.md) · [RF profiles](RF_PROFILES.md) · [Operations](OPERATIONS.md) · [简体中文](../zh-CN/BENCH_RUNBOOK.md)

From two boards in a box to a scored field test. You need two Heltec WiFi
LoRa 32 V3.4 boards (902–928 MHz variant), their two antennas, two USB-C
data cables and one Mac, Linux or Windows computer. Steps that need more
equipment say "needs ...". Nothing has been measured on air yet. Range,
radio timing and delivery on the boards are NOT MEASURED.

The first run ends with accepted samples, about 65 min after the boards
are ready. With the profile `ID_920_923` a board sends nothing for about
61 min after every reset, and then the 1 % duty-cycle limit allows one
frame every 75 s with a few Clients. [Why](#what-a-duty-cycle-limited-test-looks-like)

## Before powering a board

1. Attach the antenna or a 50 Ω load before power, every time, also on a
   single board. A provisioned board can transmit at boot, and transmitting
   into an open connector can damage the power amplifier. Do not remove it
   while the board has power.
2. Check the label for the 902–928 MHz variant and check that the antenna
   sits firmly on its U.FL connector. The supplied dipoles have about 3 dBi
   nominal gain. The gain is not measured.
3. Power each board from one USB port or USB supply rated for at least
   500 mA at 5 V. Do not connect a battery or a second supply.
4. Keep the boards at least 2 m apart and start at −9 dBm, the lowest
   setting. Never connect the antenna ports of two boards with a cable.
5. Confirm that you may transmit at the site: frequency, power and airtime.
   The Indonesian technical standard names a band filter on a 920–923 MHz
   Gateway, and the firmware and tools do not check for one.
   [RF profiles](RF_PROFILES.md#profiles)

## Prepare the computer

1. Install Git and 64-bit Python 3.11. Then get the source and the tools.
   No C++ compiler is needed for this guide.

   macOS and Linux:

   ```sh
   git clone https://github.com/gedxxe/Adaptive-LoRa.git
   cd Adaptive-LoRa
   python3.11 -m venv .pio/host-venv && . .pio/host-venv/bin/activate
   python -m pip install -r tools/ci/platformio.in -r tools/ci/requirements.in
   ```

   If your Linux has no `python3.11` package, as Ubuntu 24.04, install
   [uv](https://docs.astral.sh/uv/getting-started/installation/) and replace the third line by
   `uv venv --seed --python 3.11 .pio/host-venv && . .pio/host-venv/bin/activate`.

   Windows PowerShell:

   ```powershell
   git clone https://github.com/gedxxe/Adaptive-LoRa.git
   cd Adaptive-LoRa
   py -3.11 -m venv .pio/host-venv
   $env:Path = (Resolve-Path .pio/host-venv/Scripts).Path + ';' + $env:Path
   python -m pip install -r tools/ci/platformio.in -r tools/ci/requirements.in
   ```

   Run every later command in this folder. In a new terminal, repeat the
   `activate` or the `$env:Path` line first. `python` and `pio` are then
   the project tools.

2. Make a private folder outside the repository for keys and captures.
   They must not enter Git. The commands use `$HOME/alora-private`, which
   works in both shells.

   ```sh
   mkdir "$HOME/alora-private"
   ```

3. Connect one board and run `pio device list`. Unplug it and run the
   command again: the port that disappears is the port of this board. Label
   the boards Gateway and Client and note both ports. Replace `COMx` in the
   commands with the port of the board you mean.

   | System | Port | If no port appears |
   |---|---|---|
   | Windows | `COM5` or similar | Look for the CP2102 in Device Manager. Listed without a port: install the [CP210x driver](https://www.silabs.com/software-and-tools/usb-to-uart-bridge-vcp-drivers). Not listed: try another cable. |
   | macOS | `/dev/cu.usbserial-…` | Try another cable: many carry power only |
   | Linux | `/dev/ttyUSB0` or similar | Add your user to the group that owns the port, often `dialout` |

## Flash the firmware

Gateway and Client run the same image. The credentials select the role. Boards
with an image of 0.3.0 or older do not understand this one, so flash both.

1. Build once, without option flags. The first build downloads the
   toolchain.

   ```sh
   pio run -e heltec_wifi_lora_32_V3_secure
   ```

2. The build installs a second Python for tools that access the flash.
   Define the short name `esppython` for it, again in each new terminal.

   macOS and Linux:

   ```sh
   esppython() { "${PLATFORMIO_CORE_DIR:-$HOME/.platformio}/penv/bin/python" "$@"; }
   esppython -m esptool version
   ```

   Windows PowerShell:

   ```powershell
   function esppython {
     $core = if ($env:PLATFORMIO_CORE_DIR) { $env:PLATFORMIO_CORE_DIR } else { "$HOME/.platformio" }
     & "$core/penv/Scripts/python.exe" @args
   }
   esppython -m esptool version
   ```

   It prints a version, 5.3.0 with this toolchain. If the file does not
   exist, `pio system info` shows the PlatformIO Core Directory to put in
   `PLATFORMIO_CORE_DIR`.

3. Close any serial monitor, because these tools need the port. Connect only
   the board you want to flash and check it.

   ```sh
   esppython -m esptool --port COMx flash-id
   esppython -m esptool --port COMx get-security-info
   ```

   Continue only if both commands succeed and show an ESP32-S3 with 8 MB
   flash, `Secure Boot: Disabled` and `Flash Encryption: Disabled`. Secure
   download mode must be off too: bit 2 (`0x4`) of `Flags` is 0. The
   credential installer refuses a board with any of the three. Do not upload
   to a board that runs in another project. A board from before `0.3.0`
   needs a [copy of its old data](#migrate-a-board-provisioned-before-030)
   first.

   A board that ran other firmware can hold old data where `alora_nvs` and
   `alora_fifo` will be. The installer or the first start then refuses the
   board. If nobody needs anything on it, erase the whole flash once. This
   cannot be undone. Never do it on a board with Adaptive-LoRa credentials.

   ```sh
   pio run -e heltec_wifi_lora_32_V3_secure -t erase --upload-port COMx
   ```

4. Upload. Repeat steps 3 and 4 for the other board.

   ```sh
   pio run -e heltec_wifi_lora_32_V3_secure -t upload --upload-port COMx
   ```

Record the commit and the SHA-256 of
`.pio/build/heltec_wifi_lora_32_V3_secure/firmware.bin`: `shasum -a 256` on
macOS, `sha256sum` on Linux, `Get-FileHash` in PowerShell.

The upload writes the bootloader, the partition table and the application.
With this partition table it keeps `alora_nvs`, which holds role and
credentials as plaintext. A new board reports `CONFIG_INVALID` with
`result=nvs_missing_or_unreadable` and `PROVISIONING` with
`result=radio_disabled`. This is normal, and its radio stays off.

## Provision a new network

1. Save this text as UTF-8 without a byte order mark in `alora-private/pair.json` in your home
   folder. It describes one Gateway (ID 1) and one Client (ID 2) at the
   lowest power.

   ```json
   {
     "profile_version": 2,
     "network": 1,
     "gateway": 1,
     "clients": 1,
     "frequency_khz": 921500,
     "tx_power_dbm": -9,
     "rf_profile": "ID_920_923",
     "antenna_gain_dbi": 3.0,
     "feeder_loss_db": 0.0,
     "band_filter": false,
     "payload_bytes": 32,
     "workload": "synthetic",
     "interval_ms": 10000
   }
   ```

   Keep `interval_ms` at 10,000 for a test at 1 %. With 3000 a perfect link leaves one slot
   in nine empty. [Why](#save-the-results)

   Set `band_filter` to `true` only if the Gateway has the filter. With
   3.0 dBi and no feeder loss the tool accepts at most 16 dBm: 16 dBm plus
   the 1.0 dB allowance plus 3 dBi is the 20 dBm EIRP limit of a Client.
   Use less, because the antenna gain is not measured.
   [All fields](CONFIGURATION.md#deployment-profiles) · [Blank template](../../tools/profiles/site-template.json.example)

2. Check the file, then create the images. The folder `gen1` must not exist
   yet.

   ```sh
   python tools/secure_provision.py --check --profile "$HOME/alora-private/pair.json"
   python tools/secure_provision.py --bin --out "$HOME/alora-private/gen1" --profile "$HOME/alora-private/pair.json"
   ```

   The tool refuses a network that the profile does not permit and names
   the reason, for example `rf_eirp_exceeds_limit`.

3. Connect only the Gateway board. The first command checks chip, partition
   table and flashed firmware and writes nothing. The second one installs.

   ```sh
   esppython tools/install_secure_nvs.py --port COMx --image "$HOME/alora-private/gen1/gateway-1.bin"
   esppython tools/install_secure_nvs.py --port COMx --image "$HOME/alora-private/gen1/gateway-1.bin" --apply
   ```

4. Connect only the Client board and do the same.

   ```sh
   esppython tools/install_secure_nvs.py --port COMx --image "$HOME/alora-private/gen1/client-2.bin"
   esppython tools/install_secure_nvs.py --port COMx --image "$HOME/alora-private/gen1/client-2.bin" --apply
   ```

For a new network with more Clients set `clients` in step 1. The tool then also
writes `client-3.bin` and so on. Repeat step 4 for each board with its own
image, and test the Gateway with one Client first.

The installer writes only `alora_nvs` and reads it back. Both commands stop
the running firmware: press RESET afterwards. A board that already has
credentials needs the steps in
[Replace or revoke credentials](OPERATIONS.md#replace-or-revoke-credentials).
If the tool refuses the board after an interrupted installation, see
[If the installer reports ambiguous data](OPERATIONS.md#if-the-installer-reports-ambiguous-data).
Otherwise stop and keep the board as it is. Only a board that never held
Adaptive-LoRa credentials may be erased as in step 3 of
[Flash the firmware](#flash-the-firmware) and set up again. The images
contain keys. Give each board only its own image.

## Migrate a board provisioned before 0.3.0

Skip this for new boards. Old firmware kept role and credentials in the
default `nvs` partition, which the Arduino core can format (ERR-023). Save a
private copy before you upload new firmware.

```sh
esppython -m esptool --chip esp32s3 --port COMx read-flash 0x9000 0x5000 "$HOME/alora-private/old-nvs.bin"
```

Then upload the current firmware and copy the old partition. The first
command only checks. Run the second one if the first printed `Checks passed`.

```sh
esppython tools/install_secure_nvs.py --port COMx --from-default-nvs
esppython tools/install_secure_nvs.py --port COMx --from-default-nvs --apply
```

It works only while `alora_nvs` is unused. The copied record still needs a
regional profile before the radio starts.
[Older record](OPERATIONS.md#add-a-regional-rf-profile-to-an-older-record)
If the tool finds nothing to migrate, write your copy back to this board and
repeat the two commands. If it finds nothing again, the old record is not wire
v7. Then, or if the copy is lost, provision the whole network again.

```sh
esppython -m esptool --chip esp32s3 --port COMx --after no-reset write-flash 0x9000 "$HOME/alora-private/old-nvs.bin"
```

## Check both boards

Open a serial monitor on one board and press RESET. Type `status` and Enter.
The monitor does not show what you type. Leave it with Ctrl+C before any
other tool uses the port. Repeat for the other board.

```sh
pio device monitor --port COMx --baud 115200
```

| Serial line | Expect on both boards |
|---|---|
| `STATUS` | `fw=0.4.0-alpha.1`, `protocol=8`, `profile=secure`, `radio=ready`, `loop_watchdog=1` |
| `SECURE_PROFILE,schedule_version=5` | Same `generation` on both, `profile_binding=bound`, Client `auto_sample=1` |
| `CONFIG` | Correct `role` and `node_id`, `stored_schema=3`, same frequency, power and `payload_ceiling_bytes=32` |
| `RF_PROFILE` | `profile=ID_920_923`, `tx_allowed=1`. `eirp_limit_ddbm` differs: 260 on the Gateway, 200 on the Client. |
| `AIRTIME` | `airtime_wait`, `available_us` and the time used in the window. `available_us=0` is normal in the first hour. |
| `SCHEDULE_CONFIG`, Gateway only | `period_us=15000000`, `registered_count=1`, `max_group=32`, `sf_policy=DATA_SNR`, `scheduler=adaptive` |
| `DELIVERY_MODE` | `on` on both. [Delivery mode](CONFIGURATION.md#delivery-mode) |

## What a duty-cycle-limited test looks like

The board has no clock that survives a reset, so after each reset it counts
the whole hourly limit as used. These values are calculated from the firmware's
airtime rules for `ID_920_923`. The time starts at the last reset of the
Gateway. The limit is free when `uptime_us` reaches 3656.25 s, and the first
Beacon waits for the next 15 s grid point.

| Time after the reset | What happens |
|---|---|
| 0–61 min | No transmission. The Gateway shows `AIR WAIT`, the Client `SEARCH`. |
| About 61 min | First Beacon. The Client takes its time from it and logs `V8_BEACON_RX` with `result=anchor_only`. |
| 75 s later | Second Beacon, first DATA |
| 150 s later | Third Beacon with the acknowledgment. The Client shows `ACKED DATA`. |
| From then on | Usually one frame every 75 s with up to 8 Clients and every 105 s with 32 slots |

- The Client reports `state=LINK_LOST` after three missing Beacons at the spacing that it
  last saw, and at least 120 s. Before it has seen a spacing it uses the longest one that
  the profile allows, so the state can also appear while the first hour runs.
  [States](OPERATIONS.md#failure-states)
- The planned spacing of the Beacons writes no line of its own. The first Beacon
  after a skipped grid point is followed by `V8_BEACON_TX` with `result=airtime_resumed`, so
  at 1 % this line comes with almost every Beacon. `result=airtime_wait` appears only
  when the airtime account refuses a Beacon, as after a reset.
- A reset of either board starts its 61 min again. Opening a serial port
  can reset a board.
- Reset both boards within a minute. The Client has its own hourly limit and
  cannot answer before its own 61 min have passed.
- Keep the computer awake: `caffeinate -i COMMAND` on macOS,
  `systemd-inhibit COMMAND` on Linux, or switch off sleep in Windows.

## Confirm delivery

1. Place the boards 2–5 m apart in view of each other and connect both to
   the computer. Save this text as `alora-private/steady.json`:

   ```json
   {"evidence":"PHYSICAL","case":"steady","client_ids":[2],"scheduler":"adaptive","rf_profile":"ID_920_923"}
   ```

2. Close all monitors and start a capture of 75 min. Within the first minute press RESET on the Client
   and then on the Gateway. Replace the two port names.

   ```sh
   python tools/capture_bench.py --gateway GATEWAY_PORT --client CLIENT_PORT --seconds 4500 --metadata "$HOME/alora-private/steady.json" --out "$HOME/alora-private/run1"
   python tools/capture_join.py "$HOME/alora-private/run1" --out "$HOME/alora-private/run1/frames.csv"
   ```

3. After about 64 min the Client display shows `ACKED DATA` with an SF. That is
   the first accepted sample.
4. Open `frames.csv`. The pair works when three rows in a row with the same
   `session` show `outcome=received`, `app_result=accepted` and
   `client_ack=accepted`. `frame_id` rises by 5 from row to row, because it counts the
   15 s grid and not the sent frames. If there are no such rows, go to
   [If the pair does not deliver](#if-the-pair-does-not-deliver).
5. Compare with the last `event=DELIVERY` line in `gateway.log`, which the capture
   requests at its end. `app_accepted` must equal the number of rows of this `session`
   with `app_result=accepted`, or be one less if a sample arrived after the line.

Do not score this run: it contains the resets. For the scored runs see
[Score a hardware acceptance run](#score-a-hardware-acceptance-run).

`probe` queues one extra test sample on the Client and answers
`SECURE_PROBE` with `result=queued`. `busy` means that the radio or a mode
change blocks the flash write: try again. `queue_full` is the normal answer of a
Client with test samples, also on a working link: it makes a sample every 10 s and
sends one for each Beacon. A Client with an application instead of test
samples uses `"workload": "application"` and shows `auto_sample=0`.

### Read the display

| Display | Meaning |
|---|---|
| `SYNC` / `SEARCH` | Beacons arrive at the spacing that the Client has seen / none yet, or Beacons are missing. This holds at 1 % too. |
| `LAST WAIT` / `LAST STALE` | Nothing verified from the other side yet / the last verified packet is at least two Beacon spacings old. Each board takes the last spacing that it sent or saw, so on a working link at 1 % neither shows it. On the Gateway it is also normal when every Client reports more rarely than that. |
| `GROUP WAIT` with `SYNC` | The current frame has no slot for this Client |
| `TX SF8` | SF of the last DATA sent. It stays after a loss of contact. |
| `ACKED DATA SF8` | SF of the last DATA that the Gateway confirmed |
| `APP OK 5` | Samples accepted by the Gateway application since the reset: on the Gateway all of them, on a Client its confirmed ones |
| `NO TX` | The Client had a slot and a sample but did not send |
| `SESS HOLD` | The Client restarted and no Beacon has confirmed it yet. It pauses longer after each attempt. |
| `APP MISSING` / `APP UNKNOWN` | The next Beacon has no acknowledgment for the DATA / no Beacon told the result |
| `APP NOT ADMITTED` | The sample is larger than the slot allows |
| `ACK`, `SLOTS`, `ECHOES` on page 3 | Acknowledgment bits of the last Beacon in hexadecimal, bit 0 for the first slot, number of slots of that frame, and Clients confirmed after a start |
| `AIR WAIT` | The airtime limit holds the next transmission. On a Client it means that slots stay empty although the link can be good. |

### If the pair does not deliver

| Symptom | Check |
|---|---|
| `CREDENTIAL MISSING`, `CREDENTIAL INVALID`, `PROFILE MISMATCH` | Role and `generation` of that board. An empty board takes its own image. If the installer refuses, [replace the credentials](OPERATIONS.md#replace-or-revoke-credentials) of both boards. |
| `RF PROFILE REFUSED`, `RF PROFILE MISSING` | Reason in `CONFIG_INVALID`. [Checks](RF_PROFILES.md#checks-before-the-radio-starts) |
| `CONFIG INVALID` | Reason in `CONFIG_INVALID`. For `delivery_store_unavailable` see [If the sample store does not open](OPERATIONS.md#if-the-sample-store-does-not-open). For any other reason follow the [error table](CONFIGURATION.md#start-errors). |
| `RADIO FAULT`, `RADIO_INIT` with `result=failed` | USB power, board variant. Keep the `code` value. |
| Client stays on `SEARCH` although the Gateway logs `V8_BEACON_TX` with `result=started` | Same frequency and `generation`, antenna, distance |
| `APP MISSING`, `APP UNKNOWN` or `SESS HOLD` | Compare both logs by Gateway session and `frame_id`. `V8_SLOT` with `outcome=silent` means that the Gateway received no valid DATA: check in the Client log whether it sent. With `received` the Gateway has the DATA: `app_result` and `client_ack` tell a refusal by the application from a lost acknowledgment. |
| `security_launch_late` / `radio_launch_late` | The send slot was missed: the encryption of DATA took too long / the radio was not ready. Not a radio loss. Keep the log. If it repeats, stop. |

## Run the field test

Do this after a close-range run passed. Fix the Gateway in one place with
the computer. Carry the Client on a USB power bank and read its display.
Some power banks switch off at low load, which resets the board. Moving the
Client from the computer to the power bank also resets it: connect the power
bank first, start the [distance recording](#save-the-results) of the Gateway,
then reset the Gateway, and expect the first frame about 61 min later.

1. Choose the power, for example 14 dBm. A new power needs new credentials
   on both boards.
   Follow [Change the power](#change-the-power), then start the series.
   Keep the power, the antennas and their orientation unchanged during one
   distance series.
2. Stay about 15 min at each position, which gives twelve frames, and do not
   switch the Client off on the way. Start close, then for example double the
   distance.

   **Time at SF10.** One hour at 1 % holds 39 DATA packets of 32 B at SF10, but one Client
   gets 48 slots. After about 49 min at SF10 it stays quiet for about 12 min, and the
   Gateway logs `silent` as for a lost packet. Spend at most 30 min of any hour at positions
   with `TX SF10`. A position where the Client shows `AIR WAIT` or logs `V8_DATA_TX`
   with `result=airtime_wait` is not valid for the range: repeat it later. The Gateway
   log alone does not show this, so read the Client display every 5 min or
   capture the Client with a second computer.
3. At each position note the time, distance, antenna height and
   orientation, obstacles, `RSSI`, `SNR`, `TX SF` and `ACKED DATA SF`. Stay
   longer if the DATA SF changed in the last six frames.
4. When delivery stops, go back to the last good position and check that
   the link returns. `SEARCH` points to lost Beacons, `APP MISSING` to lost DATA.
   The Beacon always uses SF9, so it can fail before DATA at SF10 does.
5. Repeat the series on another day or in the other direction before you
   compare two settings. Compare modes, SF rules or power on the same
   route, with the same firmware commit and the same Client settings.

### Change the power

This procedure deletes the samples that wait on the Client, and the erase
cannot be undone. Use it only for test samples (`auto_sample=1`) that nobody
needs. For real samples use the
[drain procedure](OPERATIONS.md#replace-or-revoke-credentials).
Connect one board at a time, and find its port again each time with
`pio device list`. If a step fails, do not go on to the next one. With the
Rotation Mode image add `--build-dir .pio/build/heltec_rotation` to every
installer command. The commands show the first change, from `gen1` to `gen2`.
For a later one write the newest installed folder after `--previous` and a
new folder in place of `gen2`.

1. Send `status` to both boards. Take the higher of `session` on the Gateway
   and `session_floor` on the Client and add 10, because each reset of the
   Gateway raises it by one. This is `SESSION_FLOOR`. Then close all
   monitors and disconnect both boards from power.
2. Copy `pair.json` to `pair-14dbm.json`, change `tx_power_dbm` and create
   the images. The folder `gen2` must not exist yet.

   ```sh
   python tools/secure_provision.py --bin --out "$HOME/alora-private/gen2" --profile "$HOME/alora-private/pair-14dbm.json" --previous "$HOME/alora-private/gen1" --gateway-session-floor SESSION_FLOOR
   ```

3. Connect only the Gateway and check its image. This writes nothing.

   ```sh
   esppython tools/install_secure_nvs.py --port COMx --image "$HOME/alora-private/gen2/gateway-1.bin" --replace
   ```

   It must print `Checks passed`. If it says that the image would lower the
   session order, rename the folder, which no board uses yet, and repeat
   step 2 with a higher number:
   `mv "$HOME/alora-private/gen2" "$HOME/alora-private/gen2-unused"`.
   Then disconnect the Gateway. It stays off until step 5.
4. Connect only the Client and put its port in place of `COMx` in the block
   for your system. The block checks the board, installs the image, erases
   the waiting samples and reads the erased region back. It stops at the
   first failure. The erase is needed because samples from old credentials
   block the start with `delivery_store_unavailable`.

   macOS and Linux:

   ```sh
   CLIENT_PORT=COMx &&
   esppython tools/install_secure_nvs.py --port "$CLIENT_PORT" --image "$HOME/alora-private/gen2/client-2.bin" --replace &&
   esppython tools/install_secure_nvs.py --port "$CLIENT_PORT" --image "$HOME/alora-private/gen2/client-2.bin" --replace --apply &&
   esppython -m esptool --chip esp32s3 --port "$CLIENT_PORT" --after no-reset erase-region 0x680000 0x40000 &&
   esppython -m esptool --chip esp32s3 --port "$CLIENT_PORT" --after no-reset read-flash 0x680000 0x40000 "$HOME/alora-private/gen2/erased.bin" &&
   python -c "from pathlib import Path; import sys; print('Region is empty') if Path(sys.argv[1]).read_bytes() == bytes([255]) * 0x40000 else sys.exit('STOP: region is not empty')" "$HOME/alora-private/gen2/erased.bin" &&
   echo "Client ready"
   ```

   Windows PowerShell:

   ```powershell
   & {
     $ErrorActionPreference = 'Stop'
     $CLIENT_PORT = 'COMx'
     esppython tools/install_secure_nvs.py --port $CLIENT_PORT --image "$HOME/alora-private/gen2/client-2.bin" --replace
     if ($LASTEXITCODE -ne 0) { throw 'Check failed. Nothing was written.' }
     esppython tools/install_secure_nvs.py --port $CLIENT_PORT --image "$HOME/alora-private/gen2/client-2.bin" --replace --apply
     if ($LASTEXITCODE -ne 0) { throw 'Installation failed. Nothing was erased.' }
     esppython -m esptool --chip esp32s3 --port $CLIENT_PORT --after no-reset erase-region 0x680000 0x40000
     if ($LASTEXITCODE -ne 0) { throw 'Erase failed.' }
     esppython -m esptool --chip esp32s3 --port $CLIENT_PORT --after no-reset read-flash 0x680000 0x40000 "$HOME/alora-private/gen2/erased.bin"
     if ($LASTEXITCODE -ne 0) { throw 'Readback failed.' }
     python -c "from pathlib import Path; import sys; print('Region is empty') if Path(sys.argv[1]).read_bytes() == bytes([255]) * 0x40000 else sys.exit('STOP: region is not empty')" "$HOME/alora-private/gen2/erased.bin"
     if ($LASTEXITCODE -ne 0) { throw 'The region is not empty.' }
     echo "Client ready"
   }
   ```

   Go on only after `Client ready`. Without it keep the Gateway off, read the
   last message and remove the cause. Then run the same block with the same
   `gen2` again. If an installation was interrupted and the installer now
   refuses the board, here or in step 5, follow
   [If the installer reports ambiguous data](OPERATIONS.md#if-the-installer-reports-ambiguous-data)
   and then run the block again. If a readback differs twice, replace the
   board. After `Client ready` disconnect the Client.
5. Connect only the Gateway and put its port in place of `COMx`.

   macOS and Linux:

   ```sh
   GATEWAY_PORT=COMx &&
   esppython tools/install_secure_nvs.py --port "$GATEWAY_PORT" --image "$HOME/alora-private/gen2/gateway-1.bin" --replace &&
   esppython tools/install_secure_nvs.py --port "$GATEWAY_PORT" --image "$HOME/alora-private/gen2/gateway-1.bin" --replace --apply &&
   echo "Gateway ready"
   ```

   Windows PowerShell:

   ```powershell
   & {
     $ErrorActionPreference = 'Stop'
     $GATEWAY_PORT = 'COMx'
     esppython tools/install_secure_nvs.py --port $GATEWAY_PORT --image "$HOME/alora-private/gen2/gateway-1.bin" --replace
     if ($LASTEXITCODE -ne 0) { throw 'Check failed. Nothing was written.' }
     esppython tools/install_secure_nvs.py --port $GATEWAY_PORT --image "$HOME/alora-private/gen2/gateway-1.bin" --replace --apply
     if ($LASTEXITCODE -ne 0) { throw 'Installation failed.' }
     echo "Gateway ready"
   }
   ```

   After `Gateway ready`, disconnect the Gateway. If the installer refuses
   the session order now, the Client already has `gen2`, so the next images
   must descend from it. Create them with `--previous` naming `gen2`, a new
   folder `gen3` and a higher `SESSION_FLOOR`. Then repeat steps 3 to 5 with
   `gen3` in place of `gen2`, also the erase in step 4: the Client stores new
   test samples whenever it has power.
   For any other failure keep the Gateway off, remove the reported cause and
   run the same block again.
6. Power the Client first, then the Gateway, both with the antenna
   attached. Repeat [Check both boards](#check-both-boards): both show the
   new power and the same new `generation`.
7. Repeat [Confirm delivery](#confirm-delivery) at close range. Write
   `run-gen2` instead of `run1` in both commands, because `run1` exists.

### Stop conditions

Stop and save the logs before you change anything if one of these occurs:

- transmission is refused, or a wait is not explained by `AIRTIME`;
- a board gets hot, resets without a command or loses its antenna;
- the boards show a different network, frequency, power, payload limit or
  generation;
- a sample reaches the application twice in one Gateway session;
- a serial log has gaps, or `log_dropped` is not 0;
- `V8_SLOT` shows `outcome=not_heard`, or a line ends with `security_launch_late`
  or `radio_launch_late`, more than once;
- somebody responsible for the site or the band asks for it.

### More Clients

Needs more boards. After the pair passes, use four and then eight Clients.
If `clients` was smaller, change it and
[replace the credentials](OPERATIONS.md#replace-or-revoke-credentials) of every
board. Repeat the close-range check. With up to 13 Clients every Client can have a
slot in each frame, also at SF10. Stop if a Client never delivers.
Register only Clients that exist: an absent one still takes a slot now and then.
[Capacity](SCHEDULED_LINK.md#frame-capacity)

## Save the results

Use a new folder for each run. With several Clients repeat `--client` in the
order of their IDs.

```sh
python tools/capture_bench.py --gateway GATEWAY_PORT --client CLIENT_PORT --seconds 9000 --metadata "$HOME/alora-private/steady.json" --out "$HOME/alora-private/run2"
python tools/capture_join.py "$HOME/alora-private/run2" --out "$HOME/alora-private/run2/frames.csv"
python tools/bench_acceptance.py "$HOME/alora-private/run2" "$HOME/alora-private/run2/frames.csv"
```

The capture stores the raw serial bytes of each board, a time journal and
`capture.json` with checksums. It sends `status` at the start, and `health` and then
`status` at the end. A capture that you stop with Ctrl+C has no final lines, and
the joining tool leaves out a last line that is cut.

If a board loses its USB power, its port closes. The capture goes on with the other
boards and opens the port again when the board is back. Use the same USB socket and
check that the port name is the same. `gaps` in `capture.json` holds the times. If the port
closed in the middle of a line, the capture ends that line with `,capture=cut`. Such a run
can be joined and read, but not scored. Do not edit or rename these files. Add the filled
[run record](../../logs/test/RUN_RECORD_TEMPLATE.md) with the image hash.

`frames.csv` has one row for each slot that the Gateway gave:

```text
run_id,session,frame_id,slot,slots,node_id,client_boot,data_sf,outcome,app_result,client_tx,client_ack,fresh,next_sample,spare,rssi_dbm,snr_db,segment
```

| Column | Meaning |
|---|---|
| `outcome` | `received`, `silent` if nothing valid arrived, `not_heard` if the Gateway did not listen in time |
| `app_result` | Answer of the Gateway application to received DATA |
| `client_tx`, `client_ack` | What the log of the Client says: whether it sent, and `accepted`, `missing` or `unknown` |
| `fresh` | 1 if the record was new to the Gateway, 0 for a repeat |
| `next_sample` | Announced frames until the next sample, 0 for unknown |
| `spare` | 1 if every Client with an expected sample got a slot in this frame |

For a distance run, record the Gateway alone and join a copy of its log. Run
one line at a time. Ctrl+C ends the capture before its 8 h are over and keeps
the data.

```sh
python tools/capture_bench.py --board COMx --seconds 28800 --out "$HOME/alora-private/distance1"
mkdir "$HOME/alora-private/distance1-join"
cp "$HOME/alora-private/distance1/board.log" "$HOME/alora-private/distance1-join/gateway.log"
python tools/capture_join.py "$HOME/alora-private/distance1-join" --out "$HOME/alora-private/distance1-join/frames.csv"
```

If a second computer recorded the Client, copy its `board.log` to the join
folder as `client.log` first. Without it the Client columns are `unknown`, which is not a
loss. Such a folder is for reading only: the scorer needs one unchanged
capture of all boards. Report the share of rows with `outcome=received` for
each position, with the number of rows, RSSI, SNR and DATA SF.

Read the rows with care:

- `outcome=not_heard` is a schedule fault on the Gateway, not a radio loss.
- `outcome=silent` is a loss only if the Client sent. A Client without a sample
  sends nothing, and neither does one that waits for airtime. Compare `client_tx`.
- The queue of the Client is the third reason for an unsent slot. After an ACK the Client must
  remove the old sample from its flash before it sends one whose number is 32 or more higher.
  It then leaves one slot empty and writes no line for it. With `interval_ms` 10,000 this
  happens once in the first ten frames after a start, and the first slot can be empty too. Leave
  these ten frames out of a share. A Client from an older profile with 3000 does it again
  and again: provision it with 10,000 first.
- `app_result=application_refused` means that the Gateway application did
  not take the sample. In the default firmware the log queue was full.
  Check `log_dropped` before you count a loss.
- `frame_id` starts again with each Gateway session. Match rows by
  `session`, `frame_id`, `node_id` and `client_boot`.
- A missing row alone does not tell what happened. Exclude incomplete
  frames at both ends of the capture.

## Score a hardware acceptance run

`bench_acceptance.py` checks one capture of all boards. Use one image and
one credential generation in a run. Start the capture while both boards
already run, so that their first BOOT is not in it. The four runs take
39,000 s (10 h 50 min) without preparation.

| Run | Action | `case` | `--seconds` with `ID_920_923` |
|---|---|---|---|
| Close range | None | `steady` | 9000 |
| Gateway restart | Press RESET after two confirmed samples: `APP OK` on the Client display has risen by two | `reset-gateway` | 10000 |
| Client restart | Same on the Client | `reset-client` | 10000 |
| Both restart | Same on both at once | `reset-both` | 10000 |

Give each run its own metadata file. For a restart that includes the Client:

```json
{"evidence":"PHYSICAL","case":"reset-client","reset_client_id":2,"client_ids":[2],"scheduler":"adaptive","rf_profile":"ID_920_923"}
```

For the Rotation Mode image write `"scheduler":"rotation"`. 10,000 s is a planning value. If delivery has not returned at the end,
report the run as unfinished. For four or eight Clients extend the capture
until every Client had two slots in one Gateway session after the wait. A
profile without a duty-cycle limit needs 120 s.

| Check | Pass |
|---|---|
| Settings | Same network, frequency, power, payload limit and generation, schema 3, `log_dropped=0` |
| Delivery | Every received DATA was accepted by the application and acknowledged to the Client. The first one after a start may need a second frame. If the Client did not receive the Beacon with the ACK, or was reset before it, it sends the record again. The repeat must be acknowledged and must not reach the application a second time. The share of slots with DATA is reported and not judged. |
| Duplicates | 0 repeated `APP_PAYLOAD` for one session, frame, Client and Client boot |
| Slot gap | Within the bound that the log states as `sweep`: `W` sent frames in Rotation Mode, `2W` in Adaptive Mode. In Rotation Mode the order is that of the registry. |
| Serial schedule | 0 timing faults, Beacon start spread below 60 ms |
| Airtime | Calculated airtime at most 36.000 s in any 3600 s for `ID_920_923`. After a logged BOOT the first transmission has an `uptime_us` of at least 3656.25 s. The scorer checks this limit. It equals the wait of the firmware after a start. |
| Reset | All points of the list below |
| Log privacy | No payload or key fields in the logs |

A confirmed sample was accepted by the application and acknowledged, once
each. A reset run passes the reset check only with all of these:

- exactly one BOOT on each board that you reset, none on any other board;
- for each affected Client one confirmed sample before the reset and one in
  its first eight slots afterwards. After a Gateway reset every Client is
  affected, after a Client reset only that Client;
- the later sample has a new Gateway session after a Gateway reset, and a new
  Client boot after a Client reset;
- two Gateway sessions in the capture for `reset-gateway` and `reset-both`,
  one for `reset-client`.

The scorer counts eligible slots by the Gateway Beacon timestamp on the
capture clock. In `reset-client` it starts at the Client BOOT timestamp
plus the selected profile's restart hold. This is 3656.25 s for
`ID_920_923` and zero for a profile without a duty window. For the other
reset cases it counts from the applicable BOOT timestamp.

The tool prints PASS, FAIL, BLOCKED or NOT MEASURED for each check. Exit
code 0 means that nothing failed, 1 that a check is FAIL or BLOCKED, and 2
that the files could not be read. Without instrument files it leaves
`tx_slots`, `measured_airtime`, power, supply and the fault tests NOT
MEASURED, and each of these stays open. A BOOT line at the start of the
capture means that opening the port reset the board. The reset check then fails: repeat the run with a
connection that does not reset the board, or report the failure and its
cause. [Instrument files](EXPERIMENT_PROCEDURES.md#files-for-the-scorer)

<a name="validate-the-radio-on-the-bench"></a>

## Validate the radio with instruments

Needs a spectrum analyzer, attenuators, a logic analyzer and an RF
detector. The first test does not need them. Until this procedure passes,
conducted power, EIRP, bandwidth, frequency error, time on air, duty cycle
and the radio guards stay NOT MEASURED. It uses the edges of the detected
RF signal on a common clock for the duty cycle, not the digital edges.
[RF validation](EXPERIMENT_PROCEDURES.md#rf-validation)
