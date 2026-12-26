# Setup and field test

[Home](../../README.md) · [Protocol](SCHEDULED_LINK.md) · [Configuration](CONFIGURATION.md) · [RF profiles](RF_PROFILES.md) · [Operations](OPERATIONS.md) · [简体中文](../zh-CN/BENCH_RUNBOOK.md)

From two boards in a box to a scored field test. The first test needs two
Heltec WiFi LoRa 32 V3.4 boards (902–928 MHz variant), their antennas, two
USB data cables and one computer. Steps that need more equipment say
"needs ...". Nothing has been measured on air yet. Range, radio timing
and delivery on the boards are NOT MEASURED.

Allow about 4 h for the first test. With the profile `ID_920_923` a board
sends nothing for up to 3656.25 s (61 min) after every reset, and then the
1 % duty-cycle limit allows about nine frames per hour.
[Why](#what-a-duty-cycle-limited-test-looks-like)

## Before powering a board

1. Attach the antenna before power, every time, also on a single board. A
   provisioned board can transmit at boot, and transmitting without an
   antenna can damage the power amplifier. Do not remove an antenna while
   the board has power.
2. Check the label for the 902–928 MHz variant and check that the antenna
   sits firmly on its U.FL connector. The supplied dipoles have about 3 dBi
   nominal gain. The gain is not measured.
3. Power each board from one USB port or USB supply rated for at least
   500 mA at 5 V. Do not connect a battery or a second supply.
4. Keep the boards at least 2 m apart and start at −9 dBm, the lowest
   setting. Never connect the antenna ports of two boards with a cable.
5. Confirm that you may transmit at the site: frequency, power, airtime
   and equipment. The firmware checks do not replace that permission.
   `ID_920_923` also requires a band filter on the Gateway. The firmware
   transmits without one, but such a test does not meet that clause of the
   decree. Write it in the run record. [RF profiles](RF_PROFILES.md#profiles)

## Prepare the computer

1. Install the project Python and PlatformIO as in the
   [toolchain setup](../agents/VERIFY.md#prerequisites). `python` below is
   that Python. Run every command from the repository root.
2. Connect one board and run `pio device list`. Note the port that
   appears, then do the same with the other board. In the commands replace
   `COMx` with that port.

   | System | Port | If no port appears |
   |---|---|---|
   | Windows | `COM5` or similar | Install the [CP210x driver](https://www.silabs.com/software-and-tools/usb-to-uart-bridge-vcp-drivers) |
   | macOS | `/dev/cu.usbserial-…` | Try another cable: many carry power only |
   | Linux | `/dev/ttyUSB0` or similar | Add your user to the group that owns the port, often `dialout` |

3. The credential installer uses the Python that PlatformIO keeps for
   ESP32 builds. It exists after the first firmware build.

   macOS and Linux:

   ```sh
   ESP_PYTHON="${PLATFORMIO_CORE_DIR:-$HOME/.platformio}/penv/bin/python"
   "$ESP_PYTHON" tools/install_secure_nvs.py --help
   ```

   Windows PowerShell:

   ```powershell
   $pioCore = if ($env:PLATFORMIO_CORE_DIR) { $env:PLATFORMIO_CORE_DIR } else { Join-Path $env:USERPROFILE '.platformio' }
   $espPython = Join-Path $pioCore 'penv/Scripts/python.exe'
   & $espPython tools/install_secure_nvs.py --help
   ```

4. Choose a private directory outside the repository for profiles, keys
   and captures. They must not enter Git. Replace the file and directory
   names in the commands with full paths, in quotes if they contain spaces.

## Flash the firmware

Gateway and Client run the same image. The credentials select the role.
Build it once, without option flags, and close any serial monitor before an
upload. Repeat the upload for each board.

```sh
pio device list
pio run -e heltec_wifi_lora_32_V3_secure
pio run -e heltec_wifi_lora_32_V3_secure -t upload --upload-port COMx
```

Record the commit and the SHA-256 of
`.pio/build/heltec_wifi_lora_32_V3_secure/firmware.bin`: `shasum -a 256` on
macOS, `sha256sum` on Linux, `Get-FileHash` in PowerShell.

The upload writes the bootloader, the partition table and the application.
It keeps `alora_nvs`, which holds role and credentials. A new board reports
`CONFIG_INVALID` and `PROVISIONING` with `result=radio_disabled`, and its
radio stays off. The tools support the 8 MB board without Secure Boot and
flash encryption. Credentials are stored as plaintext in flash.

## Provision a new network

1. Save this file as `SITE_PROFILE.json` in the private directory. It
   describes one Gateway (ID 1) and one Client (ID 2) at the lowest power.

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
     "interval_ms": 3000
   }
   ```

   Set `band_filter` to `true` only if the Gateway has the filter. With
   3.0 dBi and no feeder loss the tool accepts at most 16 dBm: 16 dBm plus
   the 1.0 dB allowance plus 3 dBi is the 20 dBm EIRP limit of a Client.
   Use less, because the antenna gain is not measured.
   [All fields](CONFIGURATION.md#deployment-profiles) · [Blank template](../../tools/profiles/site-template.json.example)

2. Check the file, then create the images. The output directory must not
   exist yet.

   ```sh
   python tools/secure_provision.py --check --profile SITE_PROFILE.json
   python tools/secure_provision.py --bin --out PRIVATE_NEW_DIRECTORY --profile SITE_PROFILE.json
   ```

   The tool refuses a network that the profile does not permit and names
   the reason, for example `rf_eirp_exceeds_limit`.

3. Install one image on each board: `gateway-1.bin` on one, `client-2.bin`
   on the other. Here `python` is the installer Python: `"$ESP_PYTHON"` or
   `& $espPython`. Run the command without `--apply` first. It checks the
   chip, the partition table and the flashed firmware and writes nothing.

   ```sh
   python tools/install_secure_nvs.py --port COMx --image PRIVATE_NEW_DIRECTORY/gateway-1.bin
   python tools/install_secure_nvs.py --port COMx --image PRIVATE_NEW_DIRECTORY/gateway-1.bin --apply
   ```

   The installer writes only `alora_nvs` and reads it back. A board that
   already has credentials needs `--replace`. If the tool reports ambiguous
   data, keep the board as it is and
   [recover it offline](OPERATIONS.md#replace-or-revoke-credentials).

The images contain keys. Give each board only its own image.

## Migrate a board provisioned before 0.3.0

Skip this for the first test: a new network from the previous step is
simpler. To keep old credentials, upload the current firmware and copy the
old `nvs` partition. Run the command without `--apply` first.

```sh
python tools/install_secure_nvs.py --port COMx --from-default-nvs --apply
```

It works only while `alora_nvs` is unused. The copied record still needs a
regional profile before the radio starts.
[Older record](OPERATIONS.md#add-a-regional-rf-profile-to-an-older-record)

## Check both boards

Open a serial monitor, press RESET and send `status`. Close the monitor
before any other tool uses the port.

```sh
pio device monitor --port COMx --baud 115200
```

| Serial line | Expect on both boards |
|---|---|
| `STATUS` | `fw=0.3.0-alpha.1`, `protocol=7`, `profile=secure`, `radio=ready`, `loop_watchdog=1` |
| `SECURE_PROFILE,schedule_version=4` | Same `generation` on both, `profile_binding=bound`, Client `auto_sample=1` |
| `CONFIG` | Correct `role` and `node_id`, `stored_schema=3`, same frequency, power and `payload_ceiling_bytes=32` |
| `RF_PROFILE` | `profile=ID_920_923`, `tx_allowed=1` |
| `AIRTIME` | `airtime_wait`, `available_us` and the time used in the window. `available_us=0` is normal in the first hour. |
| `SCHEDULE_CONFIG`, Gateway only | `period_us=15000000`, `registered_count=1`, `max_group=8`, `adr_rule=LEGACY`, `adr_options=none`, `scheduler=ROTATION` |
| `DELIVERY_MODE` | `on` on both. [Delivery mode](CONFIGURATION.md#delivery-mode) |

## What a duty-cycle-limited test looks like

The board has no clock that survives a reset, so after each reset it counts
the whole hourly limit as used. With one Client the full test then runs in
bursts. These values are calculated from the firmware's airtime rules for
`ID_920_923`:

| Time after power-on | What happens |
|---|---|
| 0–61 min | No transmission. The Gateway shows `AIR WAIT`, the Client `SEARCH`. |
| 61–63 min | About nine frames, one every 15 s. Each frame uses 3.426 s of Gateway airtime of the 36 s per hour. |
| 63–122 min | Silent again. The Client reports `state=LINK_LOST` after 120 s without a Beacon. That is expected here. |
| 122–125 min | The next nine frames |

- A reset of either board starts its 61 min again. Opening a serial port
  can reset a board. Start the capture first, then wait.
- Power the Client first. If the Gateway starts earlier, it uses its
  airtime for Beacons that nobody can answer.
- Keep the computer awake: `caffeinate -i COMMAND` on macOS,
  `systemd-inhibit COMMAND` on Linux, or switch off sleep in Windows.

## Confirm delivery

1. Place the boards 2–5 m apart in view of each other. Save the run
   description as `steady.json` in the private directory:

   ```json
   {"evidence":"PHYSICAL","case":"steady","client_ids":[2],"scheduler":"ROTATION","rf_profile":"ID_920_923"}
   ```

2. Start a capture of 9000 s, which covers two bursts, as shown in
   [Save the results](#save-the-results).
3. During the first burst compare the two logs. The pair works when three
   frames in a row show, for the same `frame_id`, `APP_PAYLOAD` with
   `bytes=32` on the Gateway and `V3_PAYLOAD_RESULT` with
   `result=accepted` on the Client. The 32 B are a 6 B record header and a
   26 B test sample.
4. Then restart the Gateway in a separate run and check that delivery
   returns after the airtime wait. Do the same for the Client, and for both
   boards together.

`probe` queues one extra test sample on the Client and answers
`SECURE_PROBE` with `result=queued`. A Client with an application instead
of test samples uses `"workload": "application"` and shows `auto_sample=0`.
The build option `ADAPTIVE_LORA_SECURE_APP_ONLY=1` only changes the default
workload.

### Read the display

| Display | Meaning |
|---|---|
| `SYNC` / `SEARCH` | The Client has a recent verified Beacon / listens for one |
| `LAST WAIT` / `LAST STALE` | No verified Grant or ACK bitmap yet / the last one is at least two frames old |
| `GROUP WAIT` with `SYNC` | The current frame polls other Clients |
| `TX SF8` | SF of the last DATA sent. It stays after a loss of contact. |
| `ACKED DATA SF8` | SF of the last DATA that the Gateway confirmed |
| `NO GRANT` | The Request was sent, no matching Grant arrived |
| `REQ FAIL`, `NO TX` | The Request, or the granted DATA, was not sent |
| `APP MISSING` / `APP UNKNOWN` | The Gateway did not list the DATA / no valid ACK bitmap arrived |
| `AIR WAIT` | The airtime limit holds the next transmission |

### If the pair does not deliver

| Symptom | Check |
|---|---|
| `CREDENTIAL MISSING`, `CREDENTIAL INVALID`, `PROFILE MISMATCH` | Image, role and `generation` of that board, then reinstall its own image |
| `RF PROFILE REFUSED`, `RF PROFILE MISSING` | Reason in `CONFIG_INVALID`. [Checks](RF_PROFILES.md#checks-before-the-radio-starts) |
| `RADIO FAULT`, `RADIO_INIT` with `result=failed` | USB power, board variant. Keep the `code` value. |
| Client stays on `SEARCH` in a burst | Same frequency and `generation`, antenna, distance |
| `NO GRANT` or `APP UNKNOWN` | Compare both logs by `frame_id`. The Client does not hear the Gateway well enough. |
| `security_launch_late`, `radio_launch_late` | A send slot was missed on this board. Keep the log and check the next frame. |

## Run the field test

Do this after a close-range run passed. Fix the Gateway in one place with
the computer. Carry the Client on a USB power bank and read its display.
Some power banks switch off at low load, which resets the board.

1. Choose the power, for example 14 dBm. A new power needs a new
   generation for both boards:

   ```sh
   python tools/secure_provision.py --bin --out PRIVATE_NEW_DIRECTORY --profile SITE_PROFILE.json --previous PRIVATE_OLD_DIRECTORY
   ```

   Install both images with `--replace` in the check and in the `--apply`
   command. Keep the power, the antennas and their orientation unchanged
   during one distance series.
2. Plan one position per burst, so about one per hour, and move in the
   silent time without switching the Client off. Start close, then for
   example double the distance.
3. At each position note the time, distance, antenna height and
   orientation, obstacles, `RSSI`, `SNR`, `TX SF` and `ACKED DATA SF`. Stay
   for a second burst if the DATA SF changed in the last six polls.
4. When delivery stops, go back to the last good position and check that
   the link returns. `SEARCH` or `NO GRANT` points to lost SF9 control
   packets, `APP MISSING` to lost DATA.
5. Repeat the series on another day or in the other direction before you
   compare two settings. Compare modes, SF rules or power on the same
   route, with the same firmware commit and the same Client settings.

### Stop conditions

Stop and save the logs before you change anything if one of these occurs:

- transmission is refused, or a wait is not explained by `AIRTIME`;
- a board gets hot, resets without a command or loses its antenna;
- the logs of the two boards show different settings or generations;
- a sample reaches the application twice in one Gateway session;
- a serial log has gaps, or `log_dropped` is not 0;
- the timing shows faults (`timing=invalid`) that repeat;
- somebody responsible for the site or the band asks for it.

### More Clients

Needs more boards. After the pair passes, use four and then eight Clients.
Set `clients`, create a new generation with `--previous` and install it on
every board. Capture at least two sweeps. One sweep is one pass over all
Clients. A frame holds three Clients at SF7 with 32 B, so eight Clients
need three frames per sweep. Stop if a Client never delivers.
Register only Clients that exist: an absent one still takes its poll.
[Capacity tables](SCHEDULED_LINK.md#rotating-schedule)

## Save the results

Use a new directory for each run. With several Clients repeat `--client` in
the order of their IDs.

macOS and Linux:

```sh
run="$HOME/alora-runs/pair-steady-1"
python tools/capture_bench.py --gateway GATEWAY_PORT --client CLIENT_PORT --seconds 9000 --metadata steady.json --out "$run"
python tools/capture_join.py "$run" --out "$run/frames.csv"
python tools/bench_acceptance.py "$run" "$run/frames.csv"
```

Windows PowerShell:

```powershell
$python = (Get-Command python -CommandType Application | Select-Object -First 1).Source
$run = Join-Path $env:LOCALAPPDATA 'alora-runs/pair-steady-1'
& $python tools/capture_bench.py --gateway COM_GATEWAY --client COM_CLIENT --seconds 9000 --metadata steady.json --out $run
& $python tools/capture_join.py $run --out (Join-Path $run 'frames.csv')
& $python tools/bench_acceptance.py $run (Join-Path $run 'frames.csv')
```

The capture stores the raw serial bytes of each board, a time journal and
`capture.json` with checksums. It sends only `status`, at the start and at
the end. Do not edit or rename these files. Add the filled
[run record](../../logs/test/RUN_RECORD_TEMPLATE.md) with the image hash.

`frames.csv` has one row per Client and Gateway frame:

```text
run_id,gateway_boot,frame_id,node_id,client_boot,grant_seen,payload_bytes,data_sf,first_tx,first_received,app_accepted,client_ack,attempts,rssi_dbm,snr_db,rx_us,timing,segment
```

For a distance run, record the Gateway alone with `--board COMx`. Copy its
`board.log` as `gateway.log` into a new directory and join that directory.
If a second computer recorded the Client, copy that `board.log` there as
`client.log`. Without it the Client columns are `unknown`. Report the
share of rows with `app_accepted=yes` for each position, with the number of
rows, RSSI, SNR and DATA SF.

Read the rows with care:

- `timing=invalid` is a schedule fault on the board, not a radio loss.
- `app=refused` in `V3_LINK_SAMPLE` means the Gateway log queue was full.
  Check `log_dropped` before you count a loss.
- A missing row alone does not tell what happened. Exclude incomplete
  frames at both ends of the capture.

## Score a hardware acceptance run

`bench_acceptance.py` checks one capture of all boards. Use one image and
one credential generation in a run.

| Run | Action | `case` | `--seconds` with `ID_920_923` |
|---|---|---|---|
| Close range | None | `steady` | 9000 |
| Gateway restart | Press RESET in the first burst after two confirmed samples | `reset-gateway` | 13000 |
| Client restart | Same on the Client. Add `"reset_client_id": 2`. | `reset-client` | 13000 |
| Both restart | Same on both at once. Add `"reset_client_id": 2`. | `reset-both` | 13000 |

For four or eight Clients extend the capture until every Client was polled
twice after the wait. A profile without a duty-cycle limit needs 120 s for
one Client, 180 s for four and 300 s for eight.

| Check | Pass |
|---|---|
| Settings | Same network, frequency, power, payload limit and generation, schema 3, `log_dropped=0` |
| Delivery | Every complete poll accepted and acknowledged in the steady run. In reset runs every poll with a valid Request. This target is for close range, not for a distance run. |
| Duplicates | 0 repeated `APP_PAYLOAD` for one session, frame, Client and Client boot |
| Poll gap | At most `N` sent frames in Rotation Mode and `3N − 1` in Freshness Mode, for `N` Clients |
| Serial schedule | 0 timing faults, Beacon start spread below 60 ms |
| Airtime | Calculated airtime at most 36.000 s in any 3600 s for `ID_920_923`, no transmission in the first 3656.25 s after a reset |
| Reset | Exactly one BOOT on the reset board, none on the other Clients, delivery within eight polls |
| Log privacy | No payload or key fields in the logs |

The tool prints PASS, FAIL, BLOCKED or NOT MEASURED for each check. Exit
code 0 means that nothing failed. Without instrument files it leaves
`tx_slots`, `measured_airtime`, power, supply and the fault tests NOT
MEASURED. A BOOT line at the start of the capture means that opening the
port reset the board. The reset check then fails: repeat the run with a
connection that does not reset the board, or report the failure and its
cause. [Instrument files](EXPERIMENT_PROCEDURES.md#files-for-the-scorer)

<a name="validate-the-radio-on-the-bench"></a>

## Validate the radio with instruments

Needs a spectrum analyzer, attenuators, a logic analyzer and a power
detector. The first test does not need them. Until this procedure passes,
conducted power, EIRP, bandwidth, frequency error, time on air, duty cycle
and the radio guards stay NOT MEASURED. It uses the edges of the detected
RF signal on a common clock for the duty cycle, not the digital edges.
[RF validation](EXPERIMENT_PROCEDURES.md#rf-validation)
