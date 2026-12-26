# First field trial

[Setup and instruments](BENCH_RUNBOOK.md) · [Run record](../../logs/test/RUN_RECORD_TEMPLATE.md) · [简体中文](../zh-CN/FIELD_TRIAL.md)

1. **Prepare the pair (requires hardware).** Identify the 902–928 MHz Heltec WiFi LoRa 32 V3.4 boards and their U.FL connectors. Connect a suitable 50 Ω antenna or load before applying power. Use one regulated 5 V supply path per board rated for at least 500 mA, with USB data for the CP210x UART. Record minimum voltage and idle and TX current. Run the pair over an attenuated conducted link or an authorized radiated setup after the conducted checks. The owner decides site authorization, band, power, antenna and filter under B8.

   | Firmware profile | Result on this image and board |
   |---|---|
   | `ID_920_923` rev 1 | Checks 920–923 MHz, power and 1 % duty over 1 h. Logs the Gateway filter declaration. Plan for about 61 min of TX hold after boot and recurring airtime waits. |
   | `US_FCC_15_249` rev 1 | Checks channel and power against the −1.3 dBm EIRP estimate. The owner needs field-strength and emissions evidence. |
   | `US_FCC_15_247_FHSS` rev 2 | Refused with `rf_hopping_required`. |
   | `EU_868_SRD` rev 2 | Refused with `rf_band_outside_board`. |

   The table describes the in-tree checks. Unverified limits disable TX. **915.0 MHz at 22 dBm is a provisional bench setting.** It fails the listed profiles at the default installation values. Enter the owner's approved values in the deployment file before provisioning. [RF profiles and sources](RF_PROFILES.md)

   For `ID_920_923`, declare in `band_filter` whether the Gateway has the filter that the decree requires. The firmware transmits either way. A run without the filter does not meet that clause, and the run record says so. With a filter, use bench validation step 13 to verify > 50 dB rejection at 915 MHz and 925 MHz. [Bench validation](BENCH_RUNBOOK.md#validate-the-radio-on-the-bench)

2. **Build and generate.** From the checkout root, run PowerShell. Use protected storage outside the checkout. Copy the JSON template, then edit and save its `rf_profile`, `frequency_khz`, `tx_power_dbm`, `antenna_gain_dbi`, `feeder_loss_db` and Gateway `band_filter` declaration for the actual setup. Keep Gateway 1, Client 2, `clients=1`, `payload_bytes=32`, `workload=synthetic` and `interval_ms=3000` for the first run.

   ```powershell
   $pio = Join-Path $env:USERPROFILE '.platformio/penv/Scripts/pio.exe'
   $python = Join-Path $env:USERPROFILE '.platformio/penv/Scripts/python.exe'
   $private = Read-Host 'Path to existing protected storage'
   $profile = Join-Path $private 'trial-profile.json'
   $images = Join-Path $private 'pair-images'
   & $pio run -e heltec_wifi_lora_32_V3_secure
   Get-FileHash .pio/build/heltec_wifi_lora_32_V3_secure/firmware.bin
   Copy-Item tools/profiles/bench-pair.json $profile
   # Edit and save $profile before continuing. $images must be new.
   & $python tools/secure_provision.py --bin --out $images --profile $profile
   ```

   Check every exit code. Use one default image and one generation across all boards in a run. Keep the images and manifest private. For a board with an installed generation, generate with `--previous` pointing to that generation's saved directory and use `--replace` on both installer passes. For a board still using default NVS, follow B9 if preserving the old setup is required. [Migration](BENCH_RUNBOOK.md#migrate-a-board-provisioned-before-030)

3. **Flash, provision and inspect (requires hardware).** Run `& $pio device list`. For each board, set `$port` to its observed COM port and `$image` to its own `gateway-1.bin` or `client-2.bin` under `$images`. Close monitors before upload and install.

   ```powershell
   & $pio run -e heltec_wifi_lora_32_V3_secure -t upload --upload-port $port
   & $python tools/install_secure_nvs.py --port $port --image $image
   & $python tools/install_secure_nvs.py --port $port --image $image --apply
   & $pio device monitor --port $port --baud 115200
   ```

   Run `--apply` after the preflight passes. After RESET, send `status`. An empty board shows `CONFIG_INVALID` and `PROVISIONING` with `result=radio_disabled`. A provisioned board shows `BOOT` with `result=0.3.0-alpha.1`, `CONFIG_VALID`, `RADIO_INIT`, and `STATUS` with the correct role, `radio=ready` and `loop_watchdog=1`. Match `SECURE_PROFILE` generation and schedule version 4, `RF_PROFILE` and `RF_CONFIG` across the pair. Check the requested frequency, power, `control_sf=9`, `sf_policy=LEGACY` on the Gateway and `sf_policy=gateway_grant` on the Client. Check `SCHEDULE_CONFIG` for `scheduler=ROTATION` and the intended registry size. Check matching `DELIVERY_MODE` status on both boards.

4. **Capture and score (capture requires hardware).** Close monitors. Set `$gatewayPort` and `$clientPorts` from the observed ports, with Client ports in node-ID order. Set `$seconds` to 120, 180 or 300 for 1, 4 or 8 Clients without a duty hold. Under a duty limit, wait for `airtime_resumed`, capture for at least two hours and extend through two complete roster sweeps. Set `$run` to a new private directory. For the pair, write the metadata as follows. Update the IDs for each larger roster.

   ```powershell
   $metadata = "$run.json"
   $rf = (Get-Content -LiteralPath $profile -Raw | ConvertFrom-Json).rf_profile
   @{evidence='PHYSICAL'; case='steady'; client_ids=@(2); scheduler='ROTATION'; rf_profile=$rf} |
       ConvertTo-Json -Compress | Set-Content -LiteralPath $metadata -Encoding utf8
   $ports = @('--gateway', $gatewayPort)
   foreach ($port in $clientPorts) { $ports += @('--client', $port) }
   & $python tools/capture_bench.py @ports --seconds $seconds --metadata $metadata --out $run
   & $python tools/capture_join.py $run --out (Join-Path $run 'frames.csv')
   & $python tools/bench_acceptance.py $run (Join-Path $run 'frames.csv')
   ```

   Pass the pair bring-up when three consecutive Gateway `APP_PAYLOAD` events match Client `V3_PAYLOAD_RESULT` with `result=accepted`. Use the frame ID and boot segment. Page 1 shows Client `SYNC` and Gateway DATA reception, page 2 shows `APP ACCEPTED` and `ACKED DATA SF`, and page 3 shows the ACK bitmap. Record a Gateway reset in a new capture with `case=reset-gateway`. Press RESET 60 s into a 300 s capture without a duty limit, or after two complete roster turns in a duty-limited run. Confirm delivery resumes after the quiet superframe and any airtime hold. For 4 and then 8 Clients, set `clients` in the profile, generate new images with the command in step 2 plus `--previous` pointing to the preceding generation, and repeat step 3 with `--replace` on both installer passes for already provisioned boards. All IDs must deliver in two complete sweeps. Stop expansion for any missing Client, duplicate application delivery, unexpected reset, lost stream or unexplained timing fault. Serial scoring without probe and instrument files leaves the affected criteria NOT MEASURED. [Acceptance inputs](BENCH_RUNBOOK.md#score-a-hardware-acceptance-run)

5. **Recover (requires hardware).** Save both streams and send `status` and `health`. For `CREDENTIAL MISSING`, `CREDENTIAL INVALID` or `PROFILE MISMATCH`, verify the board's own image, role, generation and RF fields before reinstalling. For `RF PROFILE UNVERIFIED` or `RF PROFILE REFUSED`, use the `CONFIG_INVALID` reason and confirm B8 before changing the profile. For `RADIO FAULT` and `RADIO_INIT,result=failed` (same line includes the numeric `code`), confirm power and the board variant and use the radio fault fixture. For `AIR WAIT`, inspect `AIRTIME`, `airtime_wait` and `airtime_refused`; keep power on so the window can expire. For `SEARCH`, `NO GRANT` or `APP UNKNOWN`, compare the two captures, the regional and network fields, and `SECURITY_TIMING` and `ADR_TIMING`. For repeated resets, record `RESTART HOLD` before changing anything. Roll back only after saving captures and confirming that the previous image accepts the installed credential format, partition layout, schedule and authorized RF settings. Use the step 3 upload command from that verified checkout for every board, keeping `alora_nvs` and `alora_ses` intact. For incompatible versions, follow the isolated-bench migration and rollback procedure. [Recovery detail](OPERATIONS.md#recovery-procedures) · [Rollback](SECURE_DEPLOYMENT.md#migrate-or-roll-back-firmware)

## Pair restart and stop gates

Complete B8 authorization before any TX. Keep B10 bench measurements
and common-clock traces for one Gateway and one Client. Confirm three
consecutive distinct deliveries and matching Client ACKs. Repeat after
Gateway-only, Client-only and simultaneous reset in separate captures.
Respect boot and airtime holds before evaluating recovery. Expand to
four Clients and then eight only after the pair passes all these gates.
Stop for a refusal, unexplained hold, missing or duplicate delivery,
unexpected reset, lost evidence, inconsistent configuration, or RF or
timing measurements outside the authorized limits. Save the captures
before a firmware-only rollback. Confirm that the previous image
supports the installed generation, role schema, schedule and RF profile.
