# Setup and field test

[Home](../../README.md) · [Protocol](SCHEDULED_LINK.md) · [Configuration](CONFIGURATION.md) · [RF profiles](RF_PROFILES.md) · [Operations](OPERATIONS.md) · [简体中文](../zh-CN/BENCH_RUNBOOK.md)

Use the test sequence below to bring up a Gateway and Client, confirm delivery,
then collect and score field data. Start with two Heltec WiFi LoRa 32 V3.4
boards (902–928 MHz variant), their antennas, two USB-C data cables and a
Mac, Linux or Windows computer. Steps that need extra equipment say "needs ...". One Gateway and one Client passed the measured
acceptance checks for steady delivery and for Gateway, Client and simultaneous
resets at close range in Adaptive Mode with `ID_920_923`. Range, several
Clients and RF instrument checks are NOT MEASURED.
[Board runs](BUILD_MEMORY.md#iteration-104-board-runs)

The first run needs samples that the application accepted and the Client saw acknowledged.
With `ID_920_923`, after a reset the airtime account must earn the packet airtime and
watchdog reserve before a board can transmit. [Analytical budgets](#what-a-duty-cycle-limited-test-looks-like)

<a name="the-first-tests-in-order"></a>

## The first tests in order

Follow the rows in order for two new boards and one computer, using
`ID_920_923` at 1 %. Start with the computer while the boards are unplugged.
Copy the [run record](../../logs/test/RUN_RECORD_TEMPLATE.md) into your private
folder and fill it as you go. The test IDs match [STATE](../agents/STATE.md#on-boards).
Times are planning values. Reset times come from host runs of the complete
firmware (`HOST_SM`).

| Test | Do | It is good when | Stop when | Save | Time |
|---|---|---|---|---|---|
| Computer, without a board | [Prepare the computer](#prepare-the-computer) to its last step | The build ends with `SUCCESS` and the checks with `PASS` and `OK` | A check of the tools fails | Commit | 1 to 2 h, most of it downloads and the first build |
| B7 Boards | Read the labels. Label the boards Gateway and Client. With a USB meter, if you have one, read the voltage and, during B1, the current at rest and while sending. | V3.4, 902–928 MHz, antenna fixed | Another variant, a loose antenna, below 4.75 V | Run record | 10 min |
| B8 Site, before any credential | [Confirm the site](#confirm-the-site) | The owner has confirmed permission and band filter for this place and written them down with profile, power and antenna gain | One of them is not confirmed. Then do not install credentials: without them a board does not transmit. | Run record | 10 min |
| B9 Firmware and roles | [Before powering a board](#before-powering-a-board), [Find the ports](#find-the-ports) and [Flash the firmware](#flash-the-firmware) can come before B8 for new boards. After B8: [Provision a new network](#provision-a-new-network), [Check both boards](#check-both-boards). Old boards only: [migrate](#migrate-a-board-provisioned-before-030) and add the profile | `Installed into alora_nvs and read back` for each board, then the lines of the table there | The installer refuses, `radio=fault`, `tx_allowed=0` on a finished board, `generation` differs | Commit, image hash, folder `gen1` (new network) or the two copies `old-nvs-…` (migration) | 30 min |
| B1 First delivery | [Confirm delivery](#confirm-delivery) | About 290 s after the RESET of the Gateway its first `V11_BEACON_TX` with `result=sent`, about 75 s later the first `V11_DATA_RX`, and 75 s after that the first `V11_ACK` with `result=accepted` | No Beacon 10 min after the RESET of the Gateway, or no `V11_ACK` at the end of the capture: [checks](#if-the-pair-does-not-deliver) | Folder `run1` | 25 min |
| B4 Outdoors | [Run the field test](#run-the-field-test) with 32 B. For 64 B change `payload_bytes` in the way of [Change the power](#change-the-power) and repeat the route. | At each position the counts of table slots with and without DATA, RSSI, SNR and SF | A [stop condition](#stop-conditions) | Folder `distance1`, one line for each position | 15 to 30 min for each position, 30 min for each change of power or payload |
| B2 and B3 Timing | Run `steady` of [Score a hardware acceptance run](#score-a-hardware-acceptance-run), then [Read the timing lines](#read-the-timing-lines) | `serial_schedule` and `application_delivery` are PASS, and the values are below the limits | `late_tx` above 0, `not_heard` more than once, a BOOT line | Folder `run2` | 2 h 30 min of capture, without a person |
| Restarts | The three `reset` runs of the same section. `reset-gateway` is also the restart of B1. | PASS as before, and the list for a reset run holds | A board does not deliver again until the end | One folder for each run | 2 h 47 min of capture each |
| B14 Schedule | [Two-board conformance test](EXPERIMENT_PROCEDURES.md#two-board-conformance-test) | `capture_join.py --slots 2` prints a result. The replay follows later and must find 0 differences | A run is invalid twice | One folder for each run | 5 h for each of eight runs |

B2 and B3 need no change on the boards, so they can also run in the night before B4. Without instruments the
start, the end and the turnaround of a packet, the current and the power stay NOT MEASURED.

## Prepare the computer

Set up the tools with the boards unplugged. You can finish this section
wherever you have Internet, before the owner confirms the RF setup. If you
already have a clone, start at
[Continue on another computer](../agents/README.md#continue-on-another-computer).
The Windows commands work in the built-in Windows PowerShell 5.1 and in
PowerShell 7. [Windows CI](../../.github/workflows/windows.yml) checks setup
through software preparation for serial access, with no board connected.

1. **Windows: choose a short folder first.** This page puts the source into `C:\Adaptive-LoRa` and the toolchain into
   `C:\pio`. Check that you may write to `C:\`:

   ```powershell
   mkdir C:\pio
   ```

   It shows the new folder. A message that the folder already exists is fine too. If it says `Access to the path` … `is denied`,
   make a short folder where you may write, without spaces and outside OneDrive, for example `D:\lora`, and put `D:\lora\` in
   place of `C:\` in every block of this page.

2. Install Git and 64-bit Python 3.11. The pinned packages need 3.11. Tools that use only the
   standard library run from 3.10 on ([versions](CI.md#set-up-the-tools)). No C++ compiler is needed for this guide.

   Windows PowerShell. Skip a program that you have, and answer `Y` to the terms that `winget` shows once:

   ```powershell
   winget install --id Git.Git -e
   winget install --id Python.Python.3.11 -e
   ```

   Without `winget`, or if it fails, download both installers in a browser and keep their default options: the x64 Setup of
   [Git for Windows](https://git-scm.com/downloads/win), and "Windows installer (64-bit)" of
   [Python 3.11.9](https://www.python.org/downloads/release/python-3119/), the last 3.11 that has an installer.
   Leave "py launcher" selected for Python. Without administrator rights clear "Use admin privileges when installing py.exe".

   Close PowerShell and open it again, so that it finds both programs. Then check them:

   ```powershell
   git --version
   py -3.11 -c "import sys; print(sys.version)"
   ```

   The first line begins with `git version 2.`, the second with `3.11.` and contains `64 bit`. Do not go on without both:
   if `git` or `py` is not found, open PowerShell again, and if that does not help, install the program again.
   On macOS and Linux check with `git --version` and `python3.11 --version`.

3. Get the source. The clone downloads about 130 MB and takes 175 MB on the disk.

   macOS and Linux:

   ```sh
   git clone https://github.com/gedxxe/Adaptive-LoRa.git
   cd Adaptive-LoRa
   ```

   Windows PowerShell:

   ```powershell
   cd C:\
   git clone https://github.com/gedxxe/Adaptive-LoRa.git
   ```

4. <a name="create-the-environment"></a>Create the environment for the tools. Run this step again after each update of
   the clone, because the versions can have changed.

   macOS and Linux:

   ```sh
   python3.11 -m venv .pio/host-venv && . .pio/host-venv/bin/activate
   python -m pip install -r tools/ci/platformio.in -r tools/ci/requirements.in
   ```

   If your Linux has no `python3.11` package, as Ubuntu 24.04, install
   [uv](https://docs.astral.sh/uv/getting-started/installation/) and replace the first line by
   `uv venv --seed --python 3.11 .pio/host-venv && . .pio/host-venv/bin/activate`.

   Windows PowerShell:

   ```powershell
   cd C:\Adaptive-LoRa
   py -3.11 -m venv .pio/host-venv
   .pio/host-venv/Scripts/python.exe -m pip install -r tools/ci/platformio.in -r tools/ci/requirements.in
   ```

   <a name="a-new-window"></a>**In Windows paste this block now and in each new window.** It makes `python`, `pio` and
   `esppython` the tools of the project:

   ```powershell
   cd C:\Adaptive-LoRa
   $env:PLATFORMIO_CORE_DIR = 'C:\pio'
   $env:Path = (Resolve-Path .pio/host-venv/Scripts).Path + ';' + $env:Path
   function esppython { & "$env:PLATFORMIO_CORE_DIR/penv/Scripts/python.exe" @args }
   ```

   `C:\pio` is a short folder for the toolchain, which the first build fills. In the default folder the installation stops
   with `WindowsLongPathError`, because Windows allows 260 characters in a path.

   Run every later command in the folder of the clone. In a new terminal on macOS and Linux repeat the `activate` part
   and, after the first build, the [`esppython`](#first-build) line.

5. Make a private folder outside the repository for keys and captures.
   They must not enter Git. The commands use `$HOME/alora-private`, which
   works in both shells.

   ```sh
   mkdir "$HOME/alora-private"
   ```

   In Windows this is `C:\Users\NAME\alora-private`. Keep it out of OneDrive.

6. <a name="first-build"></a>Build once, without option flags. The first build downloads the
   toolchain, which needs 6 GB on the disk, and took 9 min on the Windows computer of CI. A slower line or computer needs
   longer.

   ```sh
   pio run -e heltec_wifi_lora_32_V3_secure
   ```

   Wait for `SUCCESS`. If the build fails, resolve the reported error before the
   next step. After a successful build this clone can build offline. A new
   clone downloads RadioLib again.

   The build installs a second Python for tools that access the flash, with the short name `esppython`. On Windows the
   [block for a new window](#a-new-window) defines it. On macOS and Linux define it here and in each new terminal:

   ```sh
   esppython() { "${PLATFORMIO_CORE_DIR:-$HOME/.platformio}/penv/bin/python" "$@"; }
   ```

   Check it. It prints a version, 5.3.0 with this toolchain.

   ```sh
   esppython -m esptool version
   ```

   If the file does not exist, `pio system info` shows the PlatformIO Core Directory to put in `PLATFORMIO_CORE_DIR`.

7. Check the setup and the bench tools.

   ```sh
   python tools/check_consistency.py
   python -m unittest discover -s tools -p "test_capture*.py"
   python -m unittest discover -s tools -p "test_bench_acceptance.py"
   python -m unittest discover -s tools -p "test_secure_provision.py"
   ```

   Expect `PASS` from the first command and `OK` from the other three.
   Stop on a failed check and read its output before connecting a board.

   To run the full tools suite on Windows, use the same Python environment.
   The compiler tests accept `CXX` as the path or executable name of a native
   C++17 compiler or wrapper that accepts GCC-style flags. Set it in the
   current PowerShell session when `g++` on PATH is too old.

   ```sh
   python -m unittest discover -s tools -v
   ```

   Expect three skips for the POSIX shell and process-group tests of plan 8.
   The RadioLib cross-check also skips when the 7.8.1 source is absent. Tests
   that require a C++17 toolchain may skip if the compiler is missing or the
   Windows compile-and-run probe fails. The full suite uses simulated ports.

   The computer is ready. The next steps need the boards and their antennas.

## Before powering a board

1. Attach the antenna or a 50 Ω load before power, every time, also on a
   single board. A provisioned board can transmit at boot, and transmitting
   into an open connector can damage the power amplifier. Do not remove it
   while the board has power.
2. Check the label for the 902–928 MHz variant and check that the antenna
   sits firmly on its U.FL connector. The supplied dipoles have about 3 dBi
   nominal gain. The gain is not measured.
3. A board that already has credentials can transmit as soon as it has power. [Confirm the site](#confirm-the-site) before
   you power such a board. Whether the factory image of a new board transmits was not checked. Flash a new board first:
   without credentials this firmware keeps the radio off.
4. Keep the boards at least 2 m apart and start at −9 dBm, the lowest
   setting. Never connect the antenna ports of two boards with a cable.
5. Power each board from one USB port or USB supply rated for at least
   500 mA at 5 V. Do not connect a battery or a second supply.

## Find the ports

Do [Before powering a board](#before-powering-a-board) first. In a new window on Windows paste the [block for a new window](#a-new-window).

1. Connect one board and run `pio device list`. Unplug it and run the
   command again: the port that disappears is the port of this board. Label
   the boards Gateway and Client and note both ports. Replace `COMx` in the
   commands with the port of the board you mean, for example `COM5` for the Gateway and `COM6` for the
   Client. Windows keeps the number for the same board, but it can change with another USB socket.

   | System | Port | If no port appears |
   |---|---|---|
   | Windows | `COM5` or similar. `pio device list` shows `VID:PID=10C4:EA60`, the CP2102 of the board. | Look in Device Manager. "CP2102 USB to UART Bridge Controller" with a yellow sign: install the [CP210x driver](https://www.silabs.com/software-and-tools/usb-to-uart-bridge-vcp-drivers), "CP210x Universal Windows Driver", with a right click on `silabser.inf`, Install. Not listed: try another cable, many carry power only. |
   | macOS | `/dev/cu.usbserial-…` | Try another cable: many carry power only |
   | Linux | `/dev/ttyUSB0` or similar | Add your user to the group that owns the port, often `dialout` |

   The entry of a board has this form. The numbers differ from computer to computer:

   ```text
   COM5
   ----
   Hardware ID: USB VID:PID=10C4:EA60 …
   Description: … (COM5)
   ```

   With both boards connected the list must have two entries with `VID:PID=10C4:EA60` and different ports. Go on only then.

2. <a name="if-a-port-is-busy"></a>**If a port is busy.** Only one program can hold a port. Windows then says
   `could not open port 'COM5': PermissionError(13, 'Access is denied.')`, macOS and Linux say `Resource busy` or
   `Could not exclusively lock port`. Close the monitor, the capture, and the serial monitor of an editor or of the
   Arduino IDE. If none is open, unplug the board and plug it in again. `FileNotFoundError` in the message
   means that no board has this port: run `pio device list`.

## Flash the firmware

Gateway and Client run the same image, so also the same scheduling mode ([reason](CONFIGURATION.md#build-options)). The credentials select the role. Boards
with an image of wire v10 or older do not understand this one, so flash both. If such a
board has sent under a 1 % limit, keep it without power for 1 h and then upload at once.
[Why](OPERATIONS.md#migrate-or-roll-back-firmware)

First [prepare the computer](#prepare-the-computer), with the [first build](#first-build), and [find the ports](#find-the-ports).

1. Close any serial monitor, because these tools need the port. Connect only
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

2. Upload. Repeat steps 1 and 2 for the other board.

   ```sh
   pio run -e heltec_wifi_lora_32_V3_secure -t upload --upload-port COMx
   ```

After upload, a new board reports `CONFIG_INVALID` with
`result=nvs_missing_or_unreadable` and `PROVISIONING` with
`result=radio_disabled`. Its radio stays off. The upload writes the bootloader,
partition table and application, and this partition table keeps the plaintext
role and credentials in `alora_nvs`.

If the board ran older Adaptive-LoRa firmware, check the procedure to
[remove its old core dump](OPERATIONS.md#migrate-or-roll-back-firmware) once
after upload. The dump can hold keys.

Record the commit and the SHA-256 of the image. On Linux use `sha256sum` in place of `shasum -a 256`. In
PowerShell:

```powershell
git rev-parse HEAD
Get-FileHash .pio/build/heltec_wifi_lora_32_V3_secure/firmware.bin | Format-List
```

On macOS:

```sh
git rev-parse HEAD
shasum -a 256 .pio/build/heltec_wifi_lora_32_V3_secure/firmware.bin
```

## Confirm the site

1. Have the owner confirm the permitted frequency, EIRP and airtime for the
   site, including antenna and band filter requirements.
2. Record the confirmed profile, frequency, power, antenna gain, feeder loss
   and filter in the run record. Use these values to provision the boards.
3. If any point is open (B8), stop before installing credentials or powering a
   board that has them.

For the first pair, compare `"band_filter": false` with the Indonesian
technical standard's band filter requirement for a 920–923 MHz Gateway.
The tools record this field. Site permission still comes from the owner even
when `--check` prints `PASS`. [Text of the rule](RF_PROFILES.md#profiles).

## Provision a new network

1. Copy the settings of the first pair into the private folder.

   ```sh
   cp tools/profiles/first-pair.json "$HOME/alora-private/pair.json"
   ```

   The file is an example. Compare each value with those that the owner [confirmed](#confirm-the-site), and change the copy
   where they differ, also `band_filter`. It describes one Gateway (ID 1) and one Client (ID 2) at the lowest power. To change the copy in Windows,
   open it with `notepad "$HOME\alora-private\pair.json"`. Do not write it with `>` in PowerShell 5.1: that
   makes a UTF-16 file, and the tool refuses it.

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

   Keep `interval_ms` at 10,000 for this test at 1 %. The short interval keeps samples
   queued across Beacon gaps. Check actual queue depth and refused submissions in `QUEUE`.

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

   Expect `PASS` from the check. If the tool refuses the profile, read its
   reason, such as `rf_eirp_exceeds_limit`, and resolve it before installing.

3. Connect only the Gateway board. The first command checks chip, partition
   table and flashed firmware and writes nothing.

   ```sh
   esppython tools/install_secure_nvs.py --port COMx --image "$HOME/alora-private/gen1/gateway-1.bin"
   ```

   Only if it printed `Checks passed`, install:

   ```sh
   esppython tools/install_secure_nvs.py --port COMx --image "$HOME/alora-private/gen1/gateway-1.bin" --apply
   ```

4. Connect only the Client board and do the same.

   ```sh
   esppython tools/install_secure_nvs.py --port COMx --image "$HOME/alora-private/gen1/client-2.bin"
   ```

   Only if it printed `Checks passed`, install:

   ```sh
   esppython tools/install_secure_nvs.py --port COMx --image "$HOME/alora-private/gen1/client-2.bin" --apply
   ```

   After each install, expect `Installed into alora_nvs and read back`.
   The commands stop the running firmware. Press RESET afterwards, then
   [check both boards](#check-both-boards).

For more Clients, set `clients` in step 1 to generate `client-3.bin` and the
other images. Repeat step 4 for each board with its own image, and test the
Gateway with one Client first.

The installer writes only `alora_nvs` and reads it back. A board that already has
credentials needs the steps in
[Replace or revoke credentials](OPERATIONS.md#replace-or-revoke-credentials).
If the tool refuses the board after an interrupted installation, see
[If the installer reports ambiguous data](OPERATIONS.md#if-the-installer-reports-ambiguous-data).
Otherwise stop and keep the board as it is. Only a board that never held
Adaptive-LoRa credentials may be erased as in step 1 of
[Flash the firmware](#flash-the-firmware) and set up again. The images
contain keys.

**Give each board only its own image.** Two boards with one Client image send in the same slot. The Gateway accepts one of
them, and the other can take its ACK, delete its own sample and show `delivered`. The installer keeps the chip address of
each image in `installed-boards.json` beside the images and refuses a second board. Keep this file private and with the
images: a copy of the images without it is not protected. For a replacement board use `--allow-second-board`, only after
the first board is erased or out of service.

## Migrate a board provisioned before 0.3.0

Skip this for new boards. These boards have credentials: [confirm the site](#confirm-the-site) first. Old firmware kept role and credentials in the
default `nvs` partition, which the Arduino core can format (ERR-023). Save a
private copy of each board before you upload new firmware, one file for each. Connect only the Gateway:

```sh
esppython -m esptool --chip esp32s3 --port COMx read-flash 0x9000 0x5000 "$HOME/alora-private/old-nvs-gateway.bin"
```

Then only the Client:

```sh
esppython -m esptool --chip esp32s3 --port COMx read-flash 0x9000 0x5000 "$HOME/alora-private/old-nvs-client.bin"
```

Then upload the current firmware and copy the old partition. This command only checks:

```sh
esppython tools/install_secure_nvs.py --port COMx --from-default-nvs
```

Only if it printed `Checks passed`, copy:

```sh
esppython tools/install_secure_nvs.py --port COMx --from-default-nvs --apply
```

It works only while `alora_nvs` is unused. The copied record still needs a
regional profile. Until then `rf_profile_missing` and `tx_allowed=0` are the normal state of a migrated board:
[add the profile](OPERATIONS.md#add-a-regional-rf-profile-to-an-older-record) and then check the board.

If the tool finds nothing to migrate, write the copy of this board back, for the Client with
`old-nvs-client.bin`, and repeat the two commands. If it finds nothing again, the old record is not wire
v7. Then, or if the copy is lost, provision the whole network again.

```sh
esppython -m esptool --chip esp32s3 --port COMx --after no-reset write-flash 0x9000 "$HOME/alora-private/old-nvs-gateway.bin"
```

## Check both boards

Open a serial monitor on one board and press RESET. Type `status` and Enter.
The monitor does not show what you type. Leave it with Ctrl+C before any
other tool uses the port. Repeat for the other board.

```sh
pio device monitor --port COMx --baud 115200
```

To see both boards at once, open a second terminal with the [block for a new window](#a-new-window) and run
the command there with the other port. If the port is refused, see [If a port is busy](#if-a-port-is-busy).

| Serial line | Expect on both boards |
|---|---|
| `STATUS` | `fw=0.4.0-alpha.1`, `protocol=11`, `profile=secure`, `radio=ready`, `loop_watchdog=1` |
| `SECURE_PROFILE,schedule_version=8` | Same `generation` on both, `profile_binding=bound`, Client `auto_sample=1` |
| `CONFIG` | Correct `role` and `node_id`, `stored_schema=3`, same frequency, power and `payload_ceiling_bytes=32` |
| `RF_PROFILE` | `profile=ID_920_923`, `tx_allowed=1`. `eirp_limit_ddbm` differs: 260 on the Gateway, 200 on the Client. |
| `AIRTIME` | `airtime_wait` and `available_us`. `available_us` is 0 after the reset and grows by about 9.1 ms each second. |
| `SCHEDULE_CONFIG`, Gateway only | `period_us=7500000`, `registered_count=1`, `max_group=64`, `sf_policy=DATA_SNR`, `scheduler=adaptive` |
| `DELIVERY_MODE` | `on` on both. [Delivery mode](CONFIGURATION.md#delivery-mode) |

## Confirm delivery

[Keep the computer awake](#keep-the-computer-awake) before starting the
capture. After RESET, allow for the [airtime wait](#what-a-duty-cycle-limited-test-looks-like).

1. Place the boards 2–5 m apart in view of each other and connect both to
   the computer. Copy the descriptions of the runs into the private folder. `steady.json` holds:

   ```json
   {"evidence": "PHYSICAL", "case": "steady", "client_ids": [2], "scheduler": "adaptive", "rf_profile": "ID_920_923"}
   ```

   ```sh
   cp tools/profiles/runs/*.json "$HOME/alora-private"
   ```

2. Close all monitors and start a capture of 20 min. Within the first minute press RESET on the Client
   and then on the Gateway. Replace the two port names.

   ```sh
   python tools/capture_bench.py --gateway GATEWAY_PORT --client CLIENT_PORT --seconds 1200 --metadata "$HOME/alora-private/steady.json" --out "$HOME/alora-private/run1"
   python tools/capture_join.py "$HOME/alora-private/run1" --out "$HOME/alora-private/run1/frames.csv"
   ```

   With `GATEWAY_PORT` = `COM5` and `CLIENT_PORT` = `COM6`, the first command
   begins with `python tools/capture_bench.py --gateway COM5 --client COM6`.
   Expect silence until `Capture COMPLETE`. Then run the join command.
   If you see `Capture ERROR`, read its cause first. The capture creates a
   folder even if a port fails to open. Use a new folder name in both
   commands when retrying.

   To watch the Beacons and the DATA while the capture runs, open a second window. Ctrl+C ends only this view.
   Windows PowerShell:

   ```powershell
   Get-Content "$HOME/alora-private/run1/gateway.log" -Wait | Select-String 'V11_BEACON_TX|V11_DATA_RX'
   ```

   macOS and Linux:

   ```sh
   tail -f "$HOME/alora-private/run1/gateway.log" | grep --line-buffered -E 'V11_BEACON_TX|V11_DATA_RX'
   ```

3. After the Client receives its first acknowledgment, its display shows `ACKED DATA` with the acknowledged DATA SF.
4. Read the two logs. The pair works when three `V11_DATA_RX` lines in a row in `gateway.log` have the same
   `session`, `source_id=2` and `result=accepted`, and `client.log` has for each of them a
   `V11_ACK` line with `result=accepted`, the same `frame_id` and the slot as `sequence`. The `client_boot` of the
   Gateway line is the `boot_id` of the `V11_ACK` line.
   `frame_id` counts the 7.5 s grid and not the sent Beacons. If there are no such lines, go to
   [If the pair does not deliver](#if-the-pair-does-not-deliver).
5. Compare with the last `event=DELIVERY` line in `gateway.log`, which the capture
   requests at its end. `app_accepted` must equal the number of `V11_DATA_RX` lines before it
   with this `session` and `fresh=1`.

   If the count differs, keep both logs and check for a missing line or
   another session before counting the run as a pass.
6. Keep `run1` as the first-delivery capture. The two `.chunks.jsonl` files
   let you calculate the time from BOOT to the first `STATUS` later.
   This run contains the startup resets. Use a separate capture to
   [score hardware acceptance](#score-a-hardware-acceptance-run).

`probe` queues one extra test sample on the Client and answers
`SECURE_PROBE` with `result=queued`. `busy` means that the radio or a mode
change blocks the flash write, and `store_failed` that the flash did not take the sample: try again. `queue_full` is the normal answer of a
Client with test samples, also on a working link: it makes a sample every 10 s and the table may serve it less often. A Client with an application instead of test
samples uses `"workload": "application"` and shows `auto_sample=0`.

### Read the display

The 128 px panel fits 21 characters per row. The first row shows the page
number and the last DATA SF. `RX` on the Gateway means the last validated
DATA reception. `TX` on the Client means the last DATA launch accepted by
the radio driver. `--` means no such event since local boot. `CR4/5` is
the configured coding rate.

The second row shows `GW` or `CL`, the local node ID and the page name or a
status. The Client shows its latest scheduling issue first. `NO TX` means
it could not launch DATA in a slot. `SESS HOLD` is the delay before an
unconfirmed Client can try again. `GROUP WAIT` has no producer in wire v11.
`AIR WAIT` means a local airtime check deferred a transmission. It can
remain until the next attempt. If none of those issues applies, the Client
can show `SEARCH`. The page number stays visible when a status replaces
the page name.

| Page and field | Gateway | Client |
|---|---|---|
| LINK · Reception | `WAIT FOR DATA` before the first validated DATA. `LAST DATA P` gives the last sender's node ID. A quiet interval can come from an empty Client queue, a Client airtime wait or missed DATA. The Gateway can observe the interval and its own airtime checks. | `BCN WAIT` before the first verified Beacon. `BCN SYNC` while the Client follows Beacons. `BCN SEARCH` after it loses its anchor or waits longer than two expected Beacon gaps plus the final Beacon receive allowance. The gap uses the current span and learned or initial pace. |
| LINK · `RSSI`, `SNR`, `AGE` | Measurements of the last validated DATA and seconds since its reception. | Measurements of the last verified Beacon and seconds since its reception. A verified Beacon from a new session starts the age again. |
| LINK · `FRAME`, `FRAME MS` | Local link frame number when known, and the 7,500 ms frame grid. Beacon gaps can span many frames. | Current link frame number when known, and the same frame grid. |
| DATA · `DATA RX` / `DATA TX`, `AUTH DROP` | Validated DATA receptions and DATA rejected by the authentication path. | DATA launches accepted by the radio driver and Beacons rejected by the authentication path. |
| DATA · `APP OK`, `REFUSED`, `EXTRA DATA` | Accepted application records, retryable sink refusals, and extra DATA candidates in an answered slot or from a Client already heard in the frame. | The Client has no Gateway sink counters. |
| DATA · `DATA ACK`, result, `ACKED DATA SF` | The Gateway sends feedback for a whole network. See ACK. | Confirmed DATA attempts since local boot, last outcome and last confirmed DATA SF in the current session. `ACK CONFIRMED` means the Client matched a positive acknowledgment. The Gateway can acknowledge an accepted, duplicate or permanently discarded record. `ACK MISSING` means the table ACK bit was clear. `ACK UNKNOWN` means the attempt had no conclusive feedback. `APP NOT ADMITTED` means the sample exceeded the permitted size. |
| DATA · `RADIO ERR` | Link radio errors. | Link radio errors. |
| ACK · `ACK FRAME`, `TABLE SLOTS`, `TABLE ACKS`, `ECHOES` | First frame of the acknowledged span, number of table slots, positive table ACK bits and tag echoes in the last feedback sent in the current session. | Same summary from the last verified Beacon with feedback in the current session. The table counts cover the whole network. |
| ACK · `RADIO`, `LOG DROP` | Driver readiness and state, and number of dropped local log lines. | Same local diagnostics. |

`N/A` means the link has no value for that field. Reception metrics may be
unavailable even when `AGE` is known. `AGE` uses elapsed local time since
reception and continues through the 32-bit microsecond boundary. The
surviving board keeps its counters when its peer resets. A new Gateway
session clears the ACK summary until it carries feedback. For the 1 %
Client startup wait with a 32 B payload, see [the duty-cycle test](#what-a-duty-cycle-limited-test-looks-like).
`AIR WAIT` with `BCN SYNC` means the Client still receives Beacons while its
local airtime limit defers DATA.

With an invalid configuration, the fixed `PROVISIONING` screen gives the
error category, radio state, serial `status` hint and log drops. `RADIO FAULT`
or `RESTART HOLD` gives the local role, ID and the same serial hint.
Normal operation starts at LINK and advances to DATA and ACK in order.
Each normal page stays for at least 5 s after its repaint. Refresh is due
after 1 s. Radio activity can delay a refresh or page change until there
is time for the next display step.

### If the pair does not deliver

| Symptom | Check |
|---|---|
| `CREDENTIAL MISSING`, `CREDENTIAL INVALID`, `PROFILE MISMATCH` | Role and `generation` of that board. An empty board takes its own image. If it [replaces another Client board](OPERATIONS.md#replace-a-defective-client-board), press RESET on the Gateway afterwards. If the installer refuses, [replace the credentials](OPERATIONS.md#replace-or-revoke-credentials) of both boards. |
| `RF PROFILE REFUSED`, `RF PROFILE MISSING` | Reason in `CONFIG_INVALID`. [Checks](RF_PROFILES.md#checks-before-the-radio-starts) |
| `CONFIG INVALID` | Reason in `CONFIG_INVALID`. For `delivery_store_unavailable` see [If the sample store does not open](OPERATIONS.md#if-the-sample-store-does-not-open). For any other reason follow the [error table](CONFIGURATION.md#start-errors). |
| `RADIO FAULT`, `RADIO_INIT` with `result=failed` | USB power, board variant. Keep the `code` value. |
| Client stays on `SEARCH` although the Gateway logs `V11_BEACON_TX` with `result=sent` | Same frequency and `generation`, antenna, distance |
| `ACK MISSING`, `ACK UNKNOWN` or `SESS HOLD` | Compare both logs by Gateway session, `frame_id` and slot. `V11_SLOT` with `result=unanswered` means the Gateway received no valid DATA in a table slot. Check the Client log for a send. With a `V11_DATA_RX` line the Gateway has the DATA. Compare its `result` with the Client's `V11_ACK`. |
| `security_launch_late` / `radio_launch_late` | The send slot was missed: the encryption of DATA took too long / the radio was not ready. Not a radio loss. Keep the log. If it repeats, stop. |

## Run the field test

Do this after a close-range run passed. Fix the Gateway in one place with
the computer. Carry the Client on a USB power bank and read its display.
Some power banks switch off at low load, which resets the board. Moving the
Client from the computer to the power bank also resets it: connect the power
bank first, start the [distance recording](#save-the-results) of the Gateway,
then reset the Gateway, and expect the first Beacon about 5 min later.

1. Choose the power, for example 14 dBm. A new power needs new credentials
   on both boards.
   Follow [Change the power](#change-the-power), then start the series.
   Keep the power, the antennas and their orientation unchanged during one
   distance series.
2. Stay about 15 min at each position, which gives about ten Beacons, and do not
   switch the Client off on the way. One Client gets about 40 slots in this time at SF7 and
   only nine at SF10 (`HOST_SM`), so stay 30 min or more where the display shows `TX SF10`.
   Start close, then for example double the distance. At the first position wait for ten Beacons after the reset of the
   Gateway before you begin to count.

   **Airtime of the Client.** The Gateway plans the slots within the hourly limit of each Client,
   and in a host test of 9000 s at SF10 no slot stayed empty for lack of airtime. The Gateway does not see a
   reset of the Client. A position where the Client shows `AIR WAIT` or logs `V11_DATA_TX`
   with `result=airtime_wait` is not valid for the range: repeat it later. The Gateway
   log alone shows `unanswered` as for a lost packet, so read the Client display every 5 min or
   capture the Client with a second computer.
3. At each position note the start and end time, distance, antenna height and
   orientation, obstacles, `RSSI`, `SNR`, `TX SF` and `ACKED DATA SF`. Stay
   longer if the DATA SF changed since the last six Beacons.
4. When delivery stops, go back to the last good position and check that
   the link returns. `SEARCH` points to missing Beacons. For `ACK MISSING`,
   check the Gateway log for DATA reception and its result.
   The Beacon always uses SF9, so it can fail before DATA at SF10 does.
5. Repeat the series on another day or in the other direction before you
   compare two settings. Compare modes, SF rules or power on the same
   route, with the same firmware commit and the same Client settings. The comparison with a fixed SF7 is a later
   series: only the Gateway gets the [option image](CONFIGURATION.md#build-an-option-image) `secure-fixed-sf`.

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
- `V11_SLOT` shows `result=not_heard`, or a line ends with `security_launch_late`
  or `radio_launch_late`, more than once;
- somebody responsible for the site or the band asks for it.

### More Clients

Needs more boards. After the pair passes, use four and then eight Clients.
If `clients` was smaller, change it and
[replace the credentials](OPERATIONS.md#replace-or-revoke-credentials) of every
board. Repeat the close-range check. Each of eight Clients can have a
slot after every Beacon, also at SF10. Stop if a Client never delivers.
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

Expect `Capture COMPLETE` before joining. Keep the raw files under
their original names with the filled
[run record](../../logs/test/RUN_RECORD_TEMPLATE.md) and the image hash.
If the capture stops early, [score the recovered prefix](#score-an-incomplete-capture).
If it finishes with a port gap, keep it for diagnosis and repeat the run
for acceptance.

### Capture files and interruptions

The capture stores each board's raw serial bytes and receipt times. Every 60 s it
atomically replaces `capture.json` with the current stream counts and reset pulses.
The capture sends `status` at the start, then requests `health` and `status` after
the measurement window. Ctrl+C, POSIX SIGTERM, and Windows Ctrl+Break or console close
request an early stop. A clean early stop closes the ports, writes `INTERRUPTED`
with the final counts and checksums, and exits with code 130. Forced termination
leaves the last committed `RUNNING` manifest.

If a board loses its USB power, its port closes. The capture goes on with the other
boards and opens the port again when the board is back. Use the same USB socket and
check that the port name is the same. `gaps` in `capture.json` holds the times. If the port
closed in the middle of a line, the capture ends that line with `,capture=cut`. Such a run
can be joined. A completed capture with a port gap is invalid for acceptance.

`capture_join.py` produces one row per Client `V11_DATA_TX` start. It joins Gateway evidence by
session, frame, slot, Client and boot. A complete open summary can support `lost_open` when no
matching RX exists. `unknown` means Gateway evidence is incomplete. The scorer checks the
original logs and the CSV. The replay compares the Adaptive Mode table with the Gateway log.

| Line | Board | Meaning |
|---|---|---|
| `V11_SESSION`, `result=old_grid` | Gateway | The Adaptive Gateway located an old rescue grid before the first Beacon or in its span. `session` is the new session, `old_session` is the old one or 0 after a damaged packet, and `shift_ms` is the added delay rounded down to whole milliseconds. |
| `V11_BEACON_TX`, `result=sent` | Gateway | One for each Beacon: first frame of the span (`frame_id`), table entries (`entries`), table slots including repeats (`slots`), span length (`frames`), rescue interval (`rescue_every`) and inverse send probability (`rescue_choices`). Rotation Mode reports field defaults and has no rescue slots. |
| `V11_DATA_RX` | Gateway | One for each authenticated DATA: `beacon_frame`, `frame_id`, `slot`, `source_id`, `sf`, `rssi_dbm`, `snr_db`. Slots 0 to 215 are table slots, 216 to 245 open slots, 246 and 247 reserved ones, and 246 at SF10 the rescue slot. `result` is the answer of the application, and `fresh` is 1 for a record that was new to the Gateway. |
| `V11_SLOT` | Gateway | One for each table slot without valid DATA: `result=unanswered`, or `not_heard` if the Gateway did not listen in time |
| `V11_OPEN` | Gateway | One for each frame of the span. Fields are `slots`, `authenticated`, `accepted` and `acknowledgeable`. In a rescue frame `slots` counts the SF10 slot once. A rescue slot during a pause has no `V11_OPEN` line. |
| `V11_DATA_TX`, `result=started` | Client | One for each successful start of DATA, with the slot as `sequence` |
| `V11_ACK` | Client | One per pending attempt when the Client processes feedback from a continuous Beacon. `accepted` means a matching ACK. `missing` means a matching table feedback bit is clear. `unknown` covers the other cases, including missing open feedback or a required echo. A lost time reference can end attempts without this line. |

The table slots of a Client are its `V11_DATA_RX` lines with a slot below 216 plus its `V11_SLOT` lines.
DATA that is lost in an open slot leaves no matching receive line on the Gateway. Check the Client start and the Gateway open summary.

Example format for a two-frame Adaptive Mode span with one entry and no feedback (ANALYTICAL airtime):

```text
event=V11_BEACON_TX,result=sent,session=1,frame_id=1,entries=1,slots=1,frames=2,ceiling=32,ack_back=0,ack_slots=0,open_acks=0,echoes=0,rescue_every=3,rescue_choices=2,airtime_us=615424
```

For a distance run, record the Gateway and, when possible, the Client. Copy the logs to a join directory. Run
one line at a time. Ctrl+C ends the capture before its 8 h are over and keeps
the data.

```sh
python tools/capture_bench.py --board COMx --seconds 28800 --out "$HOME/alora-private/distance1"
mkdir "$HOME/alora-private/distance1-join"
cp "$HOME/alora-private/distance1/board.log" "$HOME/alora-private/distance1-join/gateway.log"
python tools/capture_join.py "$HOME/alora-private/distance1-join" --out "$HOME/alora-private/distance1-join/frames.csv"
```

Before the join, copy the Client log as `client.log`. A Gateway-only log gives a roster and received DATA, but no per-attempt CSV rows. The scorer needs one unchanged capture of all boards. Report the share of the table slots with a `V11_DATA_RX` line for
each position, with the number of slots, RSSI, SNR and DATA SF.

Read the lines with care:

- `not_heard` is a schedule fault on the Gateway, not a radio loss.
- `unanswered` is a loss of DATA only if the Client sent. A Client that did not receive the Beacon
  does not know its slots, and a Client without a sample or without airtime sends nothing.
  Compare `V11_DATA_TX`.
- The first slots after a start can be unanswered, because the Client takes only its time from the first
  Beacon and may still wait for airtime. Leave the first ten Beacons out of a share.
- `result=application_refused` means that the Gateway application did
  not take the sample. In the default firmware the log queue was full.
  Check `log_dropped` before you count a loss.
- `frame_id` starts again with each Gateway session. Match lines by
  `session`, `frame_id`, slot, Client ID and Client boot. On a Client, `V11_ACK` has no `session`, and `V11_DATA_TX` has it only
  with `result=airtime_wait`. In the other lines it is `boot_id` of the last `V11_BEACON_RX`.
- A missing line alone does not tell what happened. Exclude incomplete
  spans at both ends of the capture.

## Queue the reset runs

Use the queue after the owner confirms the boards, ports, upload and RF setup. Close
serial monitors. Copy [the example plan](../../tools/plans/reset-runs.example.json)
to `reset-runs.json` in your private bench folder. Replace `PORT_GATEWAY` and
`PORT_CLIENT` throughout the copy and check the upload environments. Prepare the
three operator metadata files named in the plan. Use the metadata fields below and
the matching `case` in each file. Relative metadata paths start at the plan folder.

The example uploads each board, captures 120 s of startup and waits 480 s. It
then runs three 3600 s captures, with Gateway, Client and simultaneous resets
at 600 s. Each reset capture is joined and scored before the next one starts.

```sh
python tools/bench_queue.py "$HOME/alora-private/reset-runs.json" --out "$HOME/alora-private/reset-queue" --detach
```

Use the bench Python environment. Set `--pio` to the PlatformIO executable if
`PIO` and the `pio` on `PATH` do not identify it. The launcher prints a PID.
On Windows, if job breakaway fails, the launcher warns that the parent job can
still end the queue. Start it from a terminal outside that job to get breakaway.

- Read `queue.log` for the step output and exit codes. `queue-heartbeat.json`
  records the queue PID and a UTC timestamp every 30 s. `queue-state.json`
  records each attempt. A finished plan writes `queue-done.json`. With
  `"on_failure": "stop"`, the first failed step writes `queue-failed.json`.
- To pause, create a file named `STOP` inside `reset-queue`. The active step
  finishes before the queue stops. Remove `STOP` when ready to resume.
- To resume after a stop or process loss, run the same command with the same plan
  file and output directory. Keep the plan unchanged. The queue skips completed
  steps and waits for any surviving step. A capture that needs a fresh attempt
  gets a new directory ending in `-retry1`, `-retry2`, and so on. The original
  capture remains available and later steps use the completed attempt.

### Score an incomplete capture

After the capture process has stopped, join and score the same recovered prefix.
Use a fresh CSV name if an earlier join already exists.

```sh
python tools/capture_join.py "$HOME/alora-private/reset-queue/reset-client" --allow-incomplete --out "$HOME/alora-private/reset-queue/reset-client/frames-incomplete.csv"
python tools/bench_acceptance.py "$HOME/alora-private/reset-queue/reset-client" "$HOME/alora-private/reset-queue/reset-client/frames-incomplete.csv" --allow-incomplete
```

An `INTERRUPTED` capture uses its final manifest. A killed `RUNNING` capture uses
the last checkpoint, or the complete lines on disk if no checkpoint exists. In
that case elapsed time comes from the last journaled complete line, or is shown as
0 s if no such receipt time exists. The scorer prints the checks and `INCOMPLETE
capture: scored <seconds> s of <requested> s`. A partial score exits with code 1
even when every scored check passes. Default acceptance requires `COMPLETE`.

## Score a hardware acceptance run

`bench_acceptance.py` reads one capture of all boards and the joined CSV. It checks span timing, delivery, airtime and scheduled reset recovery. Check the registry order and slot gaps manually against the limits below. Use one image and
one credential generation in a run. Start the capture while both boards
already run, so that their first BOOT is not in it. The four runs take
39,000 s (10 h 50 min) without preparation.

| Run | Action | `case` | `--seconds` with `ID_920_923` |
|---|---|---|---|
| Close range | None | `steady` | 9000 |
| Gateway restart | Press RESET after two confirmed samples (`DATA ACK` on the Client display has risen by two), or add `--reset gateway@600` to the capture command | `reset-gateway` | 10000 |
| Client restart | Same on the Client, or add `--reset client@600` | `reset-client` | 10000 |
| Both restart | Same on both at once, or add `--reset gateway@600 --reset client@600` | `reset-both` | 10000 |

The 600 s delay gives at least two confirmed samples only when both boards have already delivered before capture, and the operator still checks the list for a reset run.

The commands are those of [Save the results](#save-the-results), with a new folder, the duration of the table and the
file of the case after `--metadata`: `steady.json`, `reset-gateway.json`, `reset-client.json` or `reset-both.json`, which
you copied in [Confirm delivery](#confirm-delivery). `reset_client_id` names the Client to reset.
For the Rotation Mode image write `"scheduler": "rotation"` in the copy. 10,000 s is a planning value. If delivery has not returned at the end,
report the run as unfinished. For four or eight Clients extend the capture
until every Client had two slots in one Gateway session after the wait. A
profile without a duty-cycle limit can start with a 120 s capture. Extend it if the required deliveries or reset evidence are missing.

| Check | Pass |
|---|---|
| Settings | Same network, frequency, power, payload limit and generation, schema 3, `log_dropped=0` |
| Delivery | Every received DATA was accepted by the application and acknowledged to the Client. The first one after a start may need a second attempt. If the Client did not receive the Beacon with the ACK, or was reset before it, it sends the record again. The repeat must be acknowledged and must not reach the application a second time. The share of slots with DATA is reported and not judged. |
| Duplicates | 0 repeated `APP_PAYLOAD` for one session, frame, Client and Client boot |
| Slot gap | Adaptive Mode at a 32 B ceiling with the full span search: a Client gets a slot or an authenticated DATA reception in any slot within 67 sent Beacons at 1 % and 73 without a limit, or 33 and 35 if no slot is taken back. At 1 % and without rescue DATA it is 31, or 21. In Rotation Mode the order is that of the registry. [Bound](SCHEDULED_LINK.md#frame-capacity) |
| Serial schedule and probes | No reported timing faults, a valid span calendar and Beacon spacing. On common-clock probes the launch spread is below 60 ms. |
| Airtime | Calculated airtime at most 36.000 s in any 3600 s for `ID_920_923`. After a logged BOOT the first packet waits until its airtime plus 2 s is earned: 287 s for a Beacon with one slot, 233 s for DATA of 32 B at SF7 (ANALYTICAL). |
| Reset | All points of the list below |
| Log privacy | No payload or key fields in the logs |

A confirmed sample was accepted by the application and acknowledged. An
acknowledged repeat counts after the application has accepted the record.
For wire v11 with a recorded `--reset` pulse, the scorer checks:

- exactly one BOOT on each board that you reset, none on any other board;
- for each affected Client one confirmed sample before the pulse starts and
  another by its eighth eligible table slot. A confirmed open DATA can
  meet the limit before the eighth table slot ends. After a Gateway reset every Client is
  affected, after a Client reset only that Client;
- the later sample has a new Gateway session after a Gateway reset, and a new
  Client boot after a Client reset;
- two Gateway sessions in the capture for `reset-gateway` and `reset-both`,
  one for `reset-client`.

The scorer uses the host receipt of the Gateway Beacon for each slot. In
`reset-client` it starts counting at the Client BOOT receipt plus the startup
airtime allowance. The allowance comes from the RF profile and the DATA
ceiling. It rounds up to 311 s for `ID_920_923` and 32 B, and is zero
without an airtime limit. DATA sent in a slot announced before counting
starts can pass with a matching ACK. For the other reset cases it counts
from the applicable BOOT receipt.

The recovery lines report elapsed seconds from the end of each pulse to
BOOT, the first sent Gateway Beacon after a Gateway reset, the first
matching Client Beacon reception, the first Client DATA start after a Client
reset, and the first confirmed DATA reception and its matching ACK. The
Client line also reports the profile allowance and the last logged airtime
deferral before its first DATA start, when present. The pass limit is eight
eligible slots. Individual elapsed times have no pass limit.

The pulse and all serial chunks use the capture host's monotonic clock.
Each line takes the timestamp of the chunk containing its final byte.
The scorer bounds observed variation using the range of host receipt minus
firmware uptime within each board boot. Absolute delay through the firmware
log queue and USB is unknown. For button resets or missing journals,
check the list by hand with a common clock for the reset and Beacon
observations.

The tool prints PASS, FAIL, BLOCKED or NOT MEASURED for each check. Exit
code 0 means that nothing failed, 1 that a check is FAIL or BLOCKED, and 2
that the files could not be read. Without instrument files it leaves
`tx_slots`, `span_launch_windows`, `measured_airtime`, power, supply and the fault tests NOT
MEASURED. A recovery check with insufficient capture evidence also prints
NOT MEASURED. A BOOT line at the start of the
capture means that opening the port reset the board. The reset check then fails: repeat the run with a
connection that does not reset the board, or report the failure and its
cause. [Instrument files](EXPERIMENT_PROCEDURES.md#files-for-the-scorer)

On virtual captures of all four cases, made by the complete firmware on a PC with a simulated channel, the scorer
returned 0 (`HOST_SM`). After a reset the first span of the Gateway has no slot lines, because the
Gateway listens for the old frame grid.

<a name="read-the-timing-lines"></a>

### Read the timing lines

B2 and the part of B3 without instruments read the two status lines that the capture requested. On macOS and Linux:

```sh
grep -E 'SECURITY_TIMING|SECURITY_MEMORY' "$HOME/alora-private/run2/gateway.log" "$HOME/alora-private/run2/client.log"
```

Windows PowerShell:

```powershell
Select-String -Pattern 'SECURITY_TIMING|SECURITY_MEMORY' -Path "$HOME/alora-private/run2/gateway.log", "$HOME/alora-private/run2/client.log" | ForEach-Object { $_.Filename + ' ' + $_.Line }
```

Take the last `SECURITY_TIMING` and the last `SECURITY_MEMORY` line of each log. If one is missing, the result is NOT MEASURED.

| Field | Gateway | Client |
|---|---|---|
| `tx_us_max` | Signing a Beacon, below 200000 | Encrypting DATA, below 40000 |
| `rx_us_max` | Decrypting DATA, below 40000 | Checking a Beacon, below 300000 |
| `selection_us_max` | Choosing the slots, below 400000 | 0 |
| `late_tx` | 0 | 0 |
| `worst_phy_ready_us` | Not usable: it contains the wait for the Beacon | Change of the SF, below 20000. This is an indication. The limit itself needs the [instruments](EXPERIMENT_PROCEDURES.md#p3-check-slot-timing). |
| `heap_min_bytes`, `loop_stack_min_free_bytes` | Record | Record |

[All limits](EXPERIMENT_PROCEDURES.md#p3-check-slot-timing)

<a name="validate-the-radio-on-the-bench"></a>

## What a duty-cycle-limited test looks like

The airtime account starts empty at reset. At 1 % a 237 B Beacon and its 2 s watchdog reserve
take about 347 s to earn. The first Beacon can be shorter. At 1 % an illustrative Beacon with
64 entries, 64 ACK bits and no open acknowledgments or echoes needs 112.5 s between starts.
32 repeating entries giving 128 slots can fit the same spacing. The full Beacon needs 135 s.
Rotation Mode caps the span at 16 frames. A pacing gap can extend past the span.
[Analytical budgets](RF_PROFILES.md#beacon-pacing)

- The first verified Beacon can set the Client's time reference and log `V11_BEACON_RX`
  with `result=anchor_only`. Later verified Beacons can acknowledge DATA.
- A Client reports `LINK_LOST` after three expected Beacons and at least 60 s without one.
  At 1 %, the Client caps the observed spacing at 135 s and uses at least the length of the last announced span as its pace. [States](OPERATIONS.md#failure-states)
- A sent Beacon logs `V11_BEACON_TX` with `result=sent`, `entries`, `slots` and `frames`.
  A pacing gap may be longer than `frames`. The airtime account logs
  `result=airtime_wait` once when it begins waiting.

- A reset of either board starts its wait again. Opening a serial port
  can reset a board.
- Reset both boards within a minute. The Client has its own hourly limit and
  cannot send DATA before its own 233 s at SF7 to 311 s at SF10 have passed (32 B, ANALYTICAL).
  Until then it logs `V11_DATA_TX` with `result=airtime_wait` for its slots.
### Keep the computer awake

- Keep the computer awake and on mains power, with the lid open: `caffeinate -i COMMAND` on macOS,
  `systemd-inhibit COMMAND` on Linux. In Windows switch off sleep before a run. The number is minutes, and 0 means never.
  Afterwards write your old value, for example 30. Also pause Windows Update in the settings for a run over night.

  ```powershell
  powercfg /change standby-timeout-ac 0
  ```

## Validate the radio with instruments

Needs a spectrum analyzer, attenuators, a logic analyzer and an RF
detector. The first test does not need them. Until this procedure passes,
conducted power, EIRP, bandwidth, frequency error, time on air, duty cycle
and the radio guards stay NOT MEASURED. It uses the edges of the detected
RF signal on a common clock for the duty cycle, not the digital edges.
[RF validation](EXPERIMENT_PROCEDURES.md#rf-validation)
