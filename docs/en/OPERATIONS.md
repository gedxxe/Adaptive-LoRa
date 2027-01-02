# Operations

[Home](../../README.md) · [Setup and field test](BENCH_RUNBOOK.md) · [Protocol](SCHEDULED_LINK.md) · [Threat model](THREAT_MODEL.md) · [简体中文](../zh-CN/OPERATIONS.md)

Use this reference to interpret status, recover a board or connect an
application to firmware `0.4.0-alpha.1`, wire v11, schedule revision 8.
Host tests use firmware compiled for a PC with a simulated radio.
Board behavior, flash time and stack use have been checked for one pair
at close range. Other acceptance checks remain NOT MEASURED until run.
[Board runs](BUILD_MEMORY.md#iteration-104-board-runs)

| Question | Where to look |
|---|---|
| What do the reported state and counters mean? | [Health](#health), [failure states](#failure-states) |
| What should I check for a symptom? | [Diagnose a fault](#diagnose-a-fault) |
| What should I do after a fault or restart? | [Recovery procedures](#recovery-procedures) |
| How do I replace a board or change its credentials? | [Replace or revoke credentials](#replace-or-revoke-credentials), [replace a defective Client board](#replace-a-defective-client-board), [recover a Gateway session](#recover-a-gateway-session) |
| How do I migrate firmware or retire a board? | [Migrate or roll back firmware](#migrate-or-roll-back-firmware), [decommission a board](#decommission-a-board) |
| How do I submit, store or collect records? | [Connect an application](#connect-an-application), [delivery semantics](#delivery-semantics), [collect application records](#collect-application-records) |
| What can the network carry, and how do I verify it? | [Operational limits](#operational-limits), [acceptance criteria](#acceptance-criteria) |

## Health

`status` prints one `HEALTH` line. The command `health` adds `DELIVERY` and,
on a board with a queue, `QUEUE`. Format example, not a measurement:

```text
event=HEALTH,state=OK,reset=watchdog,abnormal_streak=1,abnormal_total=1,watchdogs=1,panics=0,brownouts=0,history_writes=1,history=ok,hold_ms=0,radio=ok,radio_restarts=0,radio_restart_failures=0,stall_restarts=0,unreachable_clients=0,first_unreachable=0,beacon_missed_periods=0,beacons_unprepared=0
```

| Field | Meaning |
|---|---|
| `reset` | Last reset: `power_on`, `software`, `watchdog`, `panic`, `brownout` or `other` |
| `abnormal_streak`, `abnormal_total` | Abnormal resets since the last stable run of 10 min, and in total |
| `history_writes`, `history` | Writes of the reset history, and its last error |
| `radio`, `radio_restarts`, `stall_restarts` | `ok`, `recovering` or `degraded`, and the number of radio restarts |
| `unreachable_clients`, `first_unreachable` | Gateway: silent Clients and the lowest ID among them |
| `beacon_missed_periods` | Client: whole frames of 7.5 s since the last verified Beacon. At 1 % values up to 18 are normal. |
| `beacons_unprepared` | Gateway: Beacons that were not ready at their launch time. The first of a row also gives `V11_BEACON_TX` with `result=prepare_late`. |
| `result=table_refused` | `V11_BEACON_TX`: the Gateway built a table that a Beacon cannot carry and built it once more without a list. Not expected (ERR-265): keep the log and report it. |
| `auth_drops` | Packets that failed authentication, or had a lower boot number than this Client had before |
| `lower_boots`, `V11_LOWER_BOOT` | Gateway: authentic packets with a lower boot number, also counted in `auth_drops`. The line names the Client in `source_id`. [Two boards with one image](#two-boards-with-one-client-image) |
| `frame_duplicates`, `record_duplicates` | Repeats in the same frame, and repeats of a record that the Gateway had already counted |
| `ack_frame`, `ack_slots`, `ack_echoes` | First frame of the span that the last Beacon acknowledged, its number of table slots, and the Clients that it confirmed after a start |
| `worst_sink_us` | Longest Gateway receive callback |
| `rejected_full`, `evicted`, `oldest_age_ms` | `QUEUE`: samples refused because the queue was full, samples dropped by the overflow rule, and age of the oldest one |
| `held`, `held_delivered` | `QUEUE`: refused samples that were kept in RAM for a later slot, and the ACKs for them, also after a newer sample took the place. They are not in `submitted` or `delivered`. |
| `sector`, `skipped` | `DELIVERY_SECTOR`: the queue could not write this sector of `alora_fifo` or read it back, and goes on with the next one, and the failed tries since the start. The call that met the sector gave `STORE_FAILED`, so submit again. The same sector after each restart is worn out or damaged: plan to replace the board. |
| `sampled_ms`, `lost` | `SAMPLE_LOST`: the built-in sampler could not store a sample before the next one was due. Time of the sample since the start, and number lost since the start |

### Two boards with one Client image

Each Client image belongs to one board. If a second board gets the same one, both
send in the same slots. The Gateway accepts the higher boot number, drops the
lower one, counts it in `lower_boots` and logs `V11_LOWER_BOOT`
with `hint=possible_twin`. A Client whose
flash was erased gives the same sign until the Gateway starts again.

The Clients cannot see it. An acknowledgment names a slot, not a board, so a
Client can count a sample as `delivered` that the Gateway never took from it.
No line appears if the Gateway only decodes the board with the higher number.
So `lower_boots=0` does not prove that there is no second board.

Switch off all boards with this `node_id` but one. Give the other its own
Client image. Do not count the samples of this Client since the second board
was started.

### Failure states

`state` shows the most severe condition.

| State | Meaning | Ends when |
|---|---|---|
| `PROVISIONING` | Role, credentials or RF profile missing or refused. Radio off. | A valid record is installed and the board restarts |
| `RESTART_HOLD` | Third or later abnormal reset in a row. The radio start waits, the console works. | After 30 s, doubling with each further reset to 15 min |
| `RADIO_DEGRADED` | Three radio restarts without a stable minute, also if they succeeded. The next attempts are at least 300 s apart. | The radio works for 60 s and, after a transmitter fault, completes a transmission |
| `RADIO_RECOVERING` | The radio restarted or has not started yet | As for `RADIO_DEGRADED`. After a transmitter fault a board with nothing to send stays in this state. |
| `LINK_LOST` | A Client passed its link-loss threshold, or the Gateway marks every Client unreachable | A verified Beacon arrives. At the Gateway: DATA in a table slot or an SF9 open slot |
| `PEERS_UNREACHABLE` | At least one Client does not answer in its table slots. The others are served. A Client that hears no Beacon stays in this state while its records arrive in the rescue slot (ADR-125). | That Client sends valid DATA in a table slot or an SF9 open slot |
| `OK` | None of these | |

Under the 1 % limit a full 237 B Beacon needs a spacing of 18 frames (135 s).
For example, a spacing of 67.5 s gives a `LINK_LOST` threshold of 202.5 s.
The threshold is three times the Client's observed Beacon spacing, but never below 60 s and never
below three lengths of the last span that the Client heard. The Beacon that is due at the end of this
time gets another 1.43 to 1.50 s to end, so the radio restart does not cut it (ERR-270). For a threshold $`T`$ these are
80 ms + 100 ppm of $`T`$ + 3 × 60 ms + 1.168384 s. The state changes when more than the sum has passed.
The firmware uses time since the last verified Beacon arrived. It caps the observed spacing at
the full-Beacon spacing of the RF profile and uses that spacing before the Client has a
continuous timing reference. At 1 % the threshold is at most 405 s after a span of up to 18 frames, and 720 s after the longest one of 32 frames. With the time for the last Beacon that is 406.469 s and 721.500 s.
[Beacon pacing](RF_PROFILES.md#beacon-pacing)

After a Gateway reset the account starts empty. At 1 % a full Beacon and its watchdog reserve
take about 347 s to earn. Check `airtime_wait` on the Gateway before diagnosing a fault.
A Gateway that marks every Client unreachable restarts its radio when
a sample that a Client announced after the last DATA is 480 s overdue, else after 4,200 s without DATA. It repeats this every 600 s until it hears a Client. Its session,
its schedule and what it knows of the Clients stay valid. Clients that report rarely can show `LINK_LOST` at the Gateway between two reports.
The Client restarts its radio once when it passes the threshold, then every 600 s of silence, because its receiver
can also stop while the Gateway is off. `stall_restarts` counts the restarts of both roles. The Client keeps the
session and time reference unless it refused a newer Beacon from that session that did not
fit its time reference and had a valid signature. A Beacon that it accepted before cannot cause this change. One that it
missed can, if somebody replays it late (ADR-117).

## Diagnose a fault

### The board stays in provisioning

Send `status`. In `mode=PROVISIONING` read `validity` in `CONFIG`.
`RF_PROFILE` shows the same reason. Images before iteration 100 show
`rf_profile_missing` there for every cause. `nvs_missing_or_unreadable` is
normal on a new board: install its image. A `validity` of
`rf_profile_missing` with `stored_schema=1` or `2` needs [a regional profile](#add-a-regional-rf-profile-to-an-older-record).
`security_missing` or `security_invalid_record` needs the board's own
image. `delivery_store_unavailable` means stored samples from old
credentials, a read error or damaged storage. Do not erase yet:
[If the sample store does not open](#if-the-sample-store-does-not-open).

### Authentication or application refusals rise

Send `health`. Rising `auth_drops`: compare IDs and `generation` on both
boards. After a [Client board was replaced](#replace-a-defective-client-board) press RESET on the Gateway. Rising `app_refused`: the Gateway application refuses samples.
Check `log_dropped` before you count missing log lines.

### A Client reports `LINK_LOST`

Check the Gateway first, then the antenna and distance. If the Gateway shows `LINK_LOST` too, check its antenna and
`radio`.

### The queue fills or samples are superseded

`rejected_full` rises, or `superseded` with `delivery off`: the Client produces
more than its slots can carry, or the link is down.

### The application callback runs too long

When `worst_sink_us` nears 10,000, the application blocks the radio loop. Move
the storage work [out of the callback](#connect-an-application).

### Clients stay silent after replacing the Gateway

Clients stay silent after a Gateway replacement: compare `session` on the
Gateway with `session_floor` on the Clients in `SECURE_PROFILE`. A lower
`session` needs [session recovery](#recover-a-gateway-session).
`V11_SESSION` with `result=unavailable` means that the Gateway could not
start a session and stays silent. Press RESET once, because a passing read
fault ends there. If the line returns, recover the session. `result=boot_unavailable` on a Client
means that it could not store its boot number: it sends nothing. `floor_saved=0` on a Client, or a
`session_floor` that falls, means that it could not store the session
number. It still works, but after a reset it can accept old Beacons
again. It tries again every 600 s and logs `FLOOR_SAVE` with `saved` or `failed`.
If `floor_saved=0` stays for more than 20 minutes or the value fell, stop the measurement, identify the Client by its label or by
connecting only that board, confirm the port, close the serial monitor and
use the first two commands in step 2 of [If the sample store does not open](#if-the-sample-store-does-not-open)
to check for an exact partition table match before backing up `alora_nvs`,
which contains keys. Stop at the first failed command.
`esppython -m esptool --chip esp32s3 --port COMx read-flash 0x670000 0x5000 PRIVATE_DIRECTORY/alora-nvs.bin`.
Installing the credentials again does not find a storage fault. Press RESET
on the Client, wait for one `V11_ACK` with `result=accepted`, press RESET again
and compare `session_floor` in its boot `SECURE_PROFILE` with the Gateway's
`session`. Continue only if both are equal. If the failure returns, replace
the board.

### The display stays in `SESS HOLD`

`SESS HOLD` on the display for many minutes: the Client sends, but no Beacon
confirms its start. Compare `generation`, and look for `V11_DATA_RX` lines with the
`source_id` of this Client on the Gateway. Table slots without valid DATA appear as
`V11_SLOT`. A Beacon with an old session or a wrong time is ignored
without a log line.


## Recovery procedures

| Condition | Firmware | Operator |
|---|---|---|
| Watchdog, panic or brownout reset | Counts it. From the third in a row the radio waits. | Find the cause from `reset`. For `brownout` check cable and supply under transmission. |
| Radio fault while running, or two transmissions in a row that fail | Restarts after 3 s, then 1 s and 4 s after the previous attempt ended. After three attempts without 60 s of healthy operation, or without a completed transmission after a transmitter fault, it reports `degraded` and probes at least 300 s apart while the fault persists. | Check supply and module. `reboot` starts again. |
| Radio does not answer at boot | Same recovery and probe schedule. The watchdog is paused during each attempt. | Same |
| `RADIO_INIT` or `RADIO_RESTART` with `result=failed` and code -705 | The chip held BUSY high for too long. The attempt ends by itself, after about 6 s at most in the model, and the same schedule goes on (ERR-269). | Same. If it stays, cut the power for a moment. |
| Gateway off | Clients keep their queue. A confirmed Client can use [reserved and rescue slots](SCHEDULED_LINK.md#open-slots) within the [operational limits](#limits-that-remain). | Restore the Gateway. The newest sample and the older ones arrive by turns, one per slot. |
| Client silent | It gets a slot more and more rarely, and also places that no other Client needs. Every third one uses SF10. | Visit the Client, or remove it with a [new generation](#replace-or-revoke-credentials) |
| Reset history | One damaged copy: the other one is used. Both lost, for example after an erase of the default `nvs`: the count starts again. | None. Role and credentials are in `alora_nvs`. |

Every reset also clears the airtime account. Under a duty-cycle limit the
board then starts with no saved transmit time and must wait until enough has grown.
For `ID_920_923` and 32 B a Client can send after 233 s at SF7 and 311 s at SF10, and the
Gateway sends its first Beacon after about 5 to 6 min (ANALYTICAL). Do not reset
a waiting board to make it faster: the wait starts again.
[Airtime accounting](RF_PROFILES.md#airtime-accounting)

## Replace or revoke credentials

Do this for a lost or stolen board, a removed Client, or a change of
frequency, TX power, payload limit or regional profile. These four values
are part of the credentials, so every board needs a new image.

An image replaces the whole `alora_nvs` partition, with the session number of
the Gateway and the `session_floor` of a Client. The queue in `alora_fifo`
stays, and samples from old credentials stop the Client, so they must be
sent before the change. [Delivery mode](CONFIGURATION.md#delivery-mode)

1. Empty the queues while the network still runs. Send `delivery off` to
   each Client and keep the monitor open until `DELIVERY_CHANGE` shows
   `result=saved`, or `unchanged` if the mode was `off` already. Before `saved`
   the Client takes no new sample, sends the stored ones and restarts. Under a duty-cycle limit this can take
   many minutes, and longer when Beacons or DATA are lost.
   With `workload=application` stop the source of samples before. After the
   restart the Client keeps one sample in RAM. Power-off loses it.
2. Send `status` to every board. Note `session` of the Gateway and
   `session_floor` of each Client. `SESSION_FLOOR` in the command is the
   highest of these values plus 10, because each Gateway reset raises
   `session` by one. The tool accepts 0 to 4294967294. If the sum does not
   fit, or a value is far above the number of resets so far, stop and find
   the cause first: this procedure does not repair a used-up counter. Then
   switch the Gateway off.
3. Edit the deployment profile. To remove a Client, add its ID to `revoke`,
   for example `[3]`. It cannot send any more, but its position still takes
   a slot now and then.
4. Create the generation from the current one, so that it keeps earlier
   revocations. Keep its directory private and encrypted.

   ```sh
   python tools/secure_provision.py --bin --out PRIVATE_NEW_DIRECTORY --profile PROFILE.json --previous PRIVATE_OLD_DIRECTORY --gateway-session-floor SESSION_FLOOR
   ```

5. Check the new number before you change any Client. Connect only the
   Gateway, run this command, which writes nothing, and disconnect the
   Gateway again. `esppython` is the
   [flash tool Python](BENCH_RUNBOOK.md#first-build). With the
   Rotation Mode image add `--build-dir .pio/build/heltec_rotation` here
   and in step 6.

   ```sh
   esppython tools/install_secure_nvs.py --port COMx --image PRIVATE_NEW_DIRECTORY/gateway-1.bin --replace
   ```

   It must print `Checks passed`. If it says that the image would lower the
   installed session order, repeat step 4 in a new directory with a higher
   `SESSION_FLOOR`.
6. Install the own image of every board, the Clients first and the Gateway
   last. Connect one board at a time and find its port again each time. Run
   the two commands one by one, the second only if the first printed
   `Checks passed`. Go on to the next board after `Installed into alora_nvs`
   or after the first command says that the selected image is already there.
   Leave each finished Client without power until step 7: with power it
   stores new samples, and a further generation could not send them.
   If any command fails, keep the Gateway off and see below.

   ```sh
   esppython tools/install_secure_nvs.py --port COMx --image PRIVATE_NEW_DIRECTORY/client-2.bin --replace
   esppython tools/install_secure_nvs.py --port COMx --image PRIVATE_NEW_DIRECTORY/client-2.bin --replace --apply
   ```

7. Restart the Clients first, then the Gateway. Run the
   [status check](#check-every-board) and confirm one
   accepted sample per Client. Every board starts with record delivery on.
   If the Clients used `delivery off`, set it again on each of them.

**Rollout stopped part-way.** Remove the cause and go on with the same
`PRIVATE_NEW_DIRECTORY`. A board that is finished answers that the image is
already in `alora_nvs`. Another generation is necessary only if a board
refuses this one for good, for example the Gateway because of its session
order. Then repeat steps 4 to 7 with a higher `SESSION_FLOOR`, and give
`--previous` the newest generation that is installed on any board, not the
old one: a board refuses a generation that does not descend from its own.
Boards that still have the old generation accept it too.

**One board alone reports `security_profile_mismatch`.** If somebody changed
its settings on the console, set `frequency-khz`, `tx-power-dbm`,
`payload-bytes` and `rf-profile` back to the values of the generation, then
send `config save` and `reboot`. The board keeps its session number and its
samples. Otherwise install its own image of the same generation with
`--replace`. For a Client press RESET on the Gateway afterwards: the boot
numbers of the Client then start at a new random value, and a running Gateway
refuses one that is lower than before. The installer refuses this if the
number stored on the board is higher than the one in the image. The image
of a Client holds 0, and the image of a Gateway holds its `SESSION_FLOOR`.
So a Client that confirmed a session and a Gateway that started one are
refused, and the whole network needs a new generation.

### Replace a defective Client board

This keeps the generation. Use it only if you still have the old board and it stays off for good. If it is lost or
stolen, create a [new generation](#replace-or-revoke-credentials).

1. Switch the old board off. Samples in its queue do not move to the new one.
2. [Flash the firmware](BENCH_RUNBOOK.md#flash-the-firmware) on the new board and install the image of the same Client ID from the current generation.
   The installer refuses it, because the image belongs to the old board. Add `--allow-second-board` to both commands.
3. Press RESET on the Gateway. The new board starts its boot numbers at a random value. If that is lower than the number
   of the old board, a running Gateway refuses all its DATA, and `auth_drops` rises. Only a new Gateway session ends this.
   Under a duty-cycle limit the first Beacon then takes [about 5 to 6 min](#recovery-procedures) at 1 %, for all Clients.
4. Confirm one accepted sample of the new board: `V11_ACK` with `result=accepted`.

### Installer refusals

The installer refuses an image that differs from `generation.json`, a
generation that does not descend from the one on the board, a lower session
number, a Gateway image that registers a revoked Client again and an image
that was installed on another board. The options below override a check. Write the reason in the run record.

| Option | Use |
|---|---|
| `--allow-identity-change` | Give the board another role, network or ID |
| `--allow-unrelated` | Install a generation without a common ancestor |
| `--allow-reinstate` | Register a revoked Client again. The generator needs `--reinstate ID` with `--previous`. |
| `--allow-second-board` | Install an image that `installed-boards.json` lists for another board. Only if that board is erased or out of service. |
| `--legacy-image` | Install an image made before manifests existed |

### If the installer reports ambiguous data

The message is `alora_nvs contains ambiguous data`,
`an NVS live entry has an invalid header` or
`the session record could not be read safely`. None of the options above
applies. The usual cause is an interrupted `--apply`: `alora_nvs` then holds
a part of the new image, and the complete image is still in your private
directory. If installation was interrupted, identify the intended board by its
label or by connecting only that board, confirm its port and close the monitor. Repeat the check
of the same image on that port. Continue only if the same ambiguity follows
successful chip, partition table and firmware checks. Then back up and erase
`alora_nvs` on that port before running the check and installation again.
From the backup onward, run one line at a time and stop at the first failure.

```sh
esppython -m esptool --chip esp32s3 --port COMx --after no-reset read-flash 0x670000 0x5000 PRIVATE_DIRECTORY/alora-nvs.bin
esppython -m esptool --chip esp32s3 --port COMx --after no-reset erase-region 0x670000 0x5000
```

Use only the image whose installation was interrupted. The installer cannot
compare an empty partition with an image, so it would also accept an older
generation or a lower session number. If no installation was interrupted, or
the message returns, keep the board as it is and investigate the copy. The
storage of a Gateway in service is then lost:
[recover its session](#recover-a-gateway-session).

### If the sample store does not open

`delivery_store_unavailable` is one text for several causes: samples from
old credentials, a flash read error, or damaged data or data of other
firmware in `alora_fifo`. The serial log does not say which one. An empty
queue from old credentials does not cause it and needs no erase. On a board
that never worked as a Client of this firmware there are no samples to save:
go to step 4.

1. Stop the measurement. Note `role` and `node_id` in `CONFIG` and
   `generation` in `SECURE_PROFILE`, and compare them with the generation
   that this board had before.
2. Close serial monitors, connect only the identified board and confirm its port. Use the local
   partition image of the verified secure build. Its
   [partition map](../../partitions.csv) places `alora_fifo` at
   `0x680000` with size `0x40000`. First read the installed table and
   require an exact match. Then read the queue twice into a private
   directory. The files contain unencrypted payloads. Run one line at a
   time and stop at the first failure. The commands leave the board in
   the loader between reads.
   [Espressif reset options](https://docs.espressif.com/projects/esptool/en/latest/esp32s3/esptool/advanced-options.html#reset-after-operation-after)

   ```sh
   esppython -m esptool --chip esp32s3 --port COMx --after no-reset read-flash 0x8000 0xc00 PRIVATE_DIRECTORY/partitions-read.bin
   python -c "from pathlib import Path; import sys; a,b=(Path(p).read_bytes() for p in sys.argv[1:]); print('Partition table matches') if len(a) == 0xc00 and a == b else sys.exit('STOP: partition table differs')" PRIVATE_DIRECTORY/partitions-read.bin .pio/build/heltec_wifi_lora_32_V3_secure/partitions.bin
   esppython -m esptool --chip esp32s3 --port COMx --after no-reset read-flash 0x680000 0x40000 PRIVATE_DIRECTORY/queue-1.bin
   esppython -m esptool --chip esp32s3 --port COMx --after no-reset read-flash 0x680000 0x40000 PRIVATE_DIRECTORY/queue-2.bin
   python -c "from pathlib import Path; import sys; a,b=(Path(p).read_bytes() for p in sys.argv[1:]); print('Both copies are equal') if len(a) == 0x40000 and a == b else sys.exit('STOP: the copies differ')" PRIVATE_DIRECTORY/queue-1.bin PRIVATE_DIRECTORY/queue-2.bin
   ```

   Go on only after `Partition table matches` and `Both copies are equal`.
   If a line prints `STOP` or an error, keep the board and the files as they
   are for investigation.
3. If somebody needs the samples, look at the generation of the Gateway.
   - The Gateway still has the generation that the samples belong to:
     install the image of this Client from that generation again, with
     `--replace --allow-unrelated`, because this is a step back. Write it in
     the run record and press RESET. The Client then sends its samples.
     Empty the queue as in step 1 of the
     [replacement](#replace-or-revoke-credentials), then install the new
     image again. If the same reason appears with the old image, the storage
     is damaged.
   - The Gateway already has new credentials: the samples cannot be sent.
     The installer refuses its old image because of the session order. Keep
     the raw copies. No tool in this repository reads samples from them.
4. Erasing deletes the samples on the board for good. Do it only after the
   person responsible for the data has decided to give them up, and write
   the decision in the run record. Confirm that the same board is still
   connected. If it was disconnected, or if you skipped step 2, run the
   partition comparison of step 2 first. Run one line at a time and stop at
   the first failure.

   ```sh
   esppython -m esptool --chip esp32s3 --port COMx --after no-reset erase-region 0x680000 0x40000
   esppython -m esptool --chip esp32s3 --port COMx --after no-reset read-flash 0x680000 0x40000 PRIVATE_DIRECTORY/erased.bin
   python -c "from pathlib import Path; import sys; print('Region is empty') if Path(sys.argv[1]).read_bytes() == bytes([255]) * 0x40000 else sys.exit('STOP: region is not empty')" PRIVATE_DIRECTORY/erased.bin
   ```

   After `Region is empty` press RESET. If the reason returns, replace the
   board.

## Recover a Gateway session

The Gateway keeps its session number in `alora_nvs`. Each Client keeps the
highest number it confirmed and refuses a lower one. A firmware upload
keeps both. If the Gateway storage was lost or the Gateway was replaced, read
`session_floor` on every active Client, and `session` if the old Gateway
still answers. The highest value is `N`. Stop if `N` is 4294967295 because the
counter is exhausted.

**Keep the generation** if nobody else can have the keys and a replaced
Gateway stays off for good. The Clients then need no change and keep their samples.

1. If the installer reports ambiguous data on this Gateway, follow the
   [board identification, check, backup and erase steps](#if-the-installer-reports-ambiguous-data).
2. Install the Gateway image of the generation that the Clients use. Its
   sessions start again at `gateway_session_floor` in `generation.json`
   plus 1, and the Clients refuse them at first.
3. Press RESET, wait for `V11_SESSION` with `result=started`, and repeat this
   until its `session` is above `N`. Each start adds one. The session number
   repeats, but no key does. [Threat model](THREAT_MODEL.md#cryptographic-design)

**Create a new generation** if the Gateway was lost or stolen, or if `N` is
too high for so many resets.

1. If the installer cannot read the session record of this Gateway, first follow the
   [backup and erase steps](#if-the-installer-reports-ambiguous-data). It refuses every image until then.
2. Use `N` as the floor, or `N` plus 10 if the old Gateway stays in use,
   and confirm it is at most 4294967294 before following
   [Replace or revoke credentials](#replace-or-revoke-credentials) from step 3
   with the chosen `--gateway-session-floor` value.
3. Samples that wait in the Client queues cannot be sent any more. A Client
   with such samples shows `delivery_store_unavailable`: see
   [If the sample store does not open](#if-the-sample-store-does-not-open).
   An empty queue needs no erase.
4. Check that `session` on the Gateway is above `N`.

## Migrate or roll back firmware

All boards of a network need the same release and schedule revision. Stop the
network for a change. Wire v7, v8, v9, v10 and v11 do not understand each other, so
flash all boards of a network, Gateway and Clients, before you start it again. Use the same scheduling mode on all of them
([reason](CONFIGURATION.md#build-options)). The credentials of wire v7 to v10 and the records in NVS
stay valid. Images of different wire versions can show the same release `0.4.0-alpha.1`, so compare
`protocol` in `STATUS`.

Older firmware kept its airtime account in another way. Under a duty-cycle limit switch
the radio off for one window, 1 h for `ID_920_923`, once between the last transmission of
the old firmware and the first start of this one.
[Airtime accounting](RF_PROFILES.md#airtime-accounting)

**Update.** For a board provisioned before `0.3.0`, save its old data before
uploading and [migrate a supported wire-v7 legacy record](BENCH_RUNBOOK.md#migrate-a-board-provisioned-before-030).
For every other board record commit and image hash, then
[upload](BENCH_RUNBOOK.md#flash-the-firmware). The upload keeps `alora_nvs`.
Confirm one accepted sample per Client.

**Remove an old core dump.** Older firmware could write stack contents to
flash. Identify the board by its label or by connecting only that board,
confirm its port and close the serial monitor. Erase the region once on that
board and port after a successful verified upload of the secure build or an
exact installed table match using the first two commands in step 2 of
[If the sample store does not open](#if-the-sample-store-does-not-open).
Run one line at a time and stop at the first failed command.

```sh
esppython -m esptool --chip esp32s3 --port COMx erase-region 0x7F0000 0x10000
esppython -m esptool --chip esp32s3 --port COMx read-flash 0x7F0000 0x10000 PRIVATE_DIRECTORY/coredump.bin
python -c "from pathlib import Path; import sys; print('Region is empty') if Path(sys.argv[1]).read_bytes() == bytes([255]) * 0x10000 else sys.exit('STOP: region is not empty')" PRIVATE_DIRECTORY/coredump.bin
```

It must print `Region is empty`. Delete the file afterwards.

**Roll back.** Save the captures. Send all stored records first and switch
both roles to the [delivery mode](CONFIGURATION.md#delivery-mode) that the
older image knows. The older image must accept role schema 3, `AL08`
credentials and the same partition table. If it does not, erase the board,
provision it with the tools of that commit and keep it on an isolated
bench: older images do not enforce the airtime limit. Never restore an old
flash copy: it brings back revoked keys and old session numbers.

## Add a regional RF profile to an older record

A role record of schema 1 or 2 names no regional profile. The board then
shows `rf_profile_missing`, `scope=needs_rf_profile` and `tx_allowed=0`. For
a network, create a new generation. For one board use the console:

```text
config set rf-profile ID_920_923
config set antenna-gain-dbi 3.0
config set feeder-loss-db 0.0
config set band-filter none
config show
config save
reboot
```

Set `frequency-khz` and `tx-power-dbm` before saving if they must change.
Use `band-filter fitted` only when the filter is there. Wait for
`CONFIG_SAVED` with `result=verified_reboot_required` before `reboot`.

## Check every board

| Field | Expect |
|---|---|
| `STATUS` `protocol` | `11` on every board |
| `SECURE_PROFILE` `schedule_version` | `8` on every board |
| `SECURE_PROFILE` `generation` | First eight hex digits of `generation` in `generation.json` |
| `SECURE_PROFILE` `profile_binding` | `bound`. Credentials of the older `AL07` format show `legacy`. |
| `SECURE_PROFILE` `session`, `session_floor` | The Gateway value grows by one per start. The Client value follows and survives a reset if `floor_saved=1`. |
| `RF_PROFILE` | The profile of the site, `tx_allowed=1` |

Keep boards in enclosures without access to the USB port. Anyone with the
port can read the keys, because Secure Boot and flash encryption are off
(ADR-074). [Residual risks](THREAT_MODEL.md#residual-risks)

Before a pilot, build all boards from one commit, record the image hash and
check the [dependency versions](../../SECURITY.md#dependency-security-inventory)
for known vulnerabilities. Install the Clients before the first Gateway
session where possible. Report a security fault privately, as the
[security policy](../../SECURITY.md#report-a-vulnerability) says, and not
with its details in an issue.

## Decommission a board

1. Create a generation that revokes the board, unless the whole network
   ends. Delete its image when no generation in service needs it.
2. Connect only this board and make sure that nobody needs the samples in
   its queue. Erase the whole flash. This cannot be undone:
   `pio run -e heltec_wifi_lora_32_V3_secure -t erase --upload-port COMx`.
3. Read back the four data regions in a private directory and check them.

   ```sh
   esppython -m esptool --chip esp32s3 --port COMx read-flash 0x670000 0x5000 alora_nvs.bin
   esppython -m esptool --chip esp32s3 --port COMx read-flash 0x9000 0x5000 nvs.bin
   esppython -m esptool --chip esp32s3 --port COMx read-flash 0x680000 0x40000 alora_fifo.bin
   esppython -m esptool --chip esp32s3 --port COMx read-flash 0x7F0000 0x10000 coredump.bin
   python -c "from pathlib import Path; files = {'alora_nvs.bin': 0x5000, 'nvs.bin': 0x5000, 'alora_fifo.bin': 0x40000, 'coredump.bin': 0x10000}; print('All four regions are empty') if all(Path(name).read_bytes() == bytes([255]) * size for name, size in files.items()) else exit('STOP: a region is not empty')"
   ```

   It must print `All four regions are empty`. Keep the result and delete
   the files.

## Delivery semantics

| Stage | Meaning | Counter in `DELIVERY` |
|---|---|---|
| Received | The Gateway radio received a packet | `rx_packets` |
| Authenticated | The packet has the key, slot, frame and session of its Client | `authenticated` |
| Accepted | The Gateway application took the sample. | `app_accepted` |
| Stored | The Gateway application wrote it to durable storage | `app_persisted`, Gateway only |

The ACK tells the Client to retire the record. It covers acceptance, an
acknowledged duplicate or permanent refusal. The Gateway counts only the
last one, `DISCARDED`, in `app_discarded`. If the ACK must mean "stored",
return `PERSISTED` only after the write, `DUPLICATE` only for a sample that
is already stored, and `REFUSED` otherwise.
An application uses `DISCARDED` only when it has decided to give up the
record. [All results and their ACK bit](SCHEDULED_LINK.md#delivery-semantics)

## Connect an application

1. Fix the Adaptive-LoRa commit and take over its build flags, dependency
   versions and partition table. Provision Clients with
   `workload=application`.
2. Keep data acquisition outside the protocol. Define a byte format with
   version, units, byte order, sampling time and a measurement ID that
   never repeats. The record header uses 6 B of the payload limit.
3. Call `submitPayload` from the firmware loop and handle every
   `SubmitResult`. The Client queue in flash holds eight records. Decide
   what happens to new samples when it is full.
4. Tell the link when the next sample will be ready: call
   `setNextSampleAt` with the time in microseconds. The Gateway then plans a slot for it. Without
   the call it learns the report rate of this Client.
5. Attach a `RecordSink` on the Gateway before setup. The default firmware
   only logs metadata and does not keep samples. Recognize repeated
   samples by network, Client ID and measurement ID, because the 16-bit
   record sequence repeats after 65,536 values. Records can arrive out of order, because a
   Client sends the newest one before older ones. Sort by your own sampling time or measurement ID.
6. Test on the PC first: full queue, ACK lost after the write, storage not
   available, restart of each side and of both. Measure the callback time
   on the board: it runs inside a radio slot.
7. If the write is too slow for the callback, copy the sample to a limited
   buffer and return `REFUSED`. Write it outside the callback. When the
   Client offers the same measurement ID again, return `DUPLICATE` only if
   the write is complete. The Gateway treats the repeat as due in the
   next frame and counts the record once, in `app_accepted` and `app_persisted`.
   Each record then needs at least two slots. After an uncertain write check the storage first.

[Interface and return values](SCHEDULED_LINK.md#integration)

### Collect application records

The reference output sends one `ALORA1` text line per record through a
separate application interface, not the serial console.
[Line format](SCHEDULED_LINK.md#separate-application-output)

```sh
python tools/app_ingest.py capture.stream --out received-records
```

Use a new output directory and the stream of one Gateway. `-` reads
standard input. Each `client-<id>.csv` holds the first copy of each record
with its boot IDs and the body in hex. The tool stops on a damaged line and
on a repeated record with different bytes. It lists sequence gaps between
received records, but cannot see a loss before the first or after the last
one, or order records that lie 32,768 or more numbers apart. A gap does not
tell its cause: check `QUEUE` on the Client and `DELIVERY` on the Gateway.
These files hold the sample contents: keep them private. Use with a real meter or database is
NOT MEASURED.

## Operational limits

| Limit | Value | Source |
|---|---|---|
| Registered Clients per Gateway | 128 | `kPopulationLimit` |
| Frame and span | 7.5 s per frame. Adaptive Mode 2 to 32 frames per span, Rotation Mode at most 16 | `kFrameUs`, `kMinFrames`, `kMaxFrames` |
| Slots | Up to 64 entries per Beacon and 128 table slots per span, or 62 entries and 216 slots with a list. At most 32 table slots in a frame and one per Client in that frame. Free time holds open slots at SF9, and each 3rd frame, or each frame if the Beacon says so, one rescue slot at SF10 in Adaptive Mode. [Capacity](SCHEDULED_LINK.md#frame-capacity) | `kMaxEntries`, `kPlainSlots`, `kMaxSlots`, `kMaxFrameSlots` |
| Transmissions per sample | 1 between two Beacons that the Client hears, as long as the attempt is among the [last 64](SCHEDULED_LINK.md#open-slots). A lost sample that the queue still holds can go out again after the next Beacon. | |
| Clients confirmed after a start | At most 6 in a Beacon | `kMaxEchoes` |
| Payload per sample | Provisioned, at most 64 B including the 6 B record header | Role record |
| Samples in a Client queue | 1–8 | `kPayloadQueueDepth` |
| Duplicate window | Four windows per Client in Gateway RAM. Each holds 64 sequence numbers of one stream. [Limit](SCHEDULED_LINK.md#bounded-queue-and-duplicate-filter) | `kRecordWindow` |
| Serial log queue | 10,240 B including newlines. A line with more than 638 B of text or too little space left is dropped whole and counted. | `kLogQueueBytes`, `kLogLineBytes` |
| Loop watchdog | 5 s, then a reset | `ADAPTIVE_LORA_LOOP_WATCHDOG` |
| Client `LINK_LOST` | Three missing Beacons at the observed pace, and at least 60 s and three lengths of the last span without a verified Beacon | `kLinkLostBeacons`, `kLinkLostPeriods` |
| Gateway reports a Client as unreachable | 8 slots in a row without valid DATA. At least 8 of them had an expected sample, or the Client counts as silent. The Gateway checks this at the end of each span. | `kUnreachableTurns` |

There is one Gateway and no second one that takes over. While it is off, no
sample moves and each Client keeps at most its queue. A Gateway reset loses
the duplicate window, the SF and the report rate of every Client and every
sample that the application accepted but did not store.

### Limits that remain

| Limit | Operator action |
|---|---|
| A healthy Client that reports very rarely can be marked unreachable, and its slots then use SF10 more often than the link needs. The model of wire v8 showed this from a report interval of about 64 min. The limit of the present format is NOT MEASURED. | Compare silence with the configured reporting interval and verify that power and sampling still work before treating it as an RF fault. Use a shorter report interval if the reachability indication is required. |
| After a jump of about 65,500 sequence numbers without a record at the Gateway, a new record can be mistaken for a duplicate. | Verify receipt by application measurement ID after a long outage. Preserve an independent copy when samples matter. If a record is missing, let the old queue drain and resubmit from a new Client stream. |
| The queue in flash holds eight records by default. When it refuses a sample, the built-in sampler holds the newest refusal in RAM. A held sample can repeat in eligible slots until its ACK or until a newer sample replaces it. It has no attempt limit. The newest sample and stored records [take turns](SCHEDULED_LINK.md#secure-wire-v9). The attempt bound counts up to 16 eligible non-rescue DATA and gives no elapsed time. | Handle `QUEUE_FULL` at the application. Check `QUEUE` for `rejected_full`, `store_errors` and depth. If the queue stays full, sample less often or combine readings. |
| Turns for stored records cost some freshness. They keep old records from being left behind, but the newest sample then waits more often. With a queue of eight, the data of four Clients at a limit of 1 % and 20 % Beacon loss, with periods of 5 to 60 s, were 1.237 times as old in the mean as without turns and 1.448 times in the worst case. In the 21 stable cases the mean was 1.064 and the worst 1.252. The turns missed the limits set for both, a mean of at most 1.03 and 1.01. In networks with many disturbances at once the turns made the data much younger, 0.415 [0.373, 0.465] times (`MODEL`, [ADR-126](DECISIONS.md)). On air: NOT MEASURED. | Use one-place [`LATEST_VALUE`](SCHEDULED_LINK.md#bounded-queue-and-duplicate-filter) when only the newest value matters. It replaces the old value and spends no DATA turns on a backlog. [Queue results](../../logs/test/iteration-096-default-queue.md) |
| Under a limit of 1 % a queue that an outage filled empties slowly. In host runs after 10 min of outage it fell to one record or none in each 10 min, from 30 min on at 30 s and SF7, and from 60 min on at 60 s and SF9 (`HOST_SM`, ADR-128). It can stay full while the table is crowded, that is with fewer slots than 80 % of what the samples need, or if the period is shorter than one rest of the Client. Accepted records stay in the default flash queue until their ACK, but each arrives late. While queues empty, the Clients with the longer report period can get older data in a mixed network near full load, 1.156 times with 96 Clients at 60 and 300 s and 1.252 times in the worst network so far (`MODEL`, ERR-293). | If `QUEUE` shows a full queue for hours, sample less often, or use `LATEST_VALUE` when only the newest value matters. A Gateway without the repair of ERR-291 needs 31 s for 30 s and 61 s for 60 s. |
| A Client with a working radio can still send new samples when the queue flash fails. After eight consecutive failed writes have been retried, a further failure makes the built-in sampler keep that sample in RAM. From then on each new sample gets one write attempt when writes are possible. A failed sample can go out from RAM and is not stored. `STORE_FAILED` still counts in `QUEUE.store_failed`. A successful write restores the usual retry behavior. If none succeeds, the number limit stops new holds after 32,000 samples without an acceptance, about 22 days at 60 s or 3.7 days at 10 s. With flash still failing, holding resumes only after restart (ERR-290). | Check the queue failure counters even if new data still arrives. |
| Without the present Beacon, a confirmed Client may use a reserved open slot after its last known span, outside rescue frames, if that span was longer than 2 frames and the launch window ends at or before 480 s after Beacon start. After that span, a Client may use the SF10 rescue slot when the planned launch is more than 480 s after Beacon end and within the 2,400 s limit, or up to 4 h with a [clock estimate](SCHEDULED_LINK.md#measured-clock). Rescue is also available before boot confirmation once backoff ends. In either slot type a Client attempts each record once between accepted Beacons while it [tracks the attempt](SCHEDULED_LINK.md#open-slots). | Expect a pause after a lost Beacon. The sample stays in the queue. |
| Several Clients without a Beacon share the rescue slot by chance, 1/2 to 1/16 in each rescue frame. The model and host radio tests lose both packets when they collide. Collision behavior on air is NOT MEASURED. The chance comes from the last Beacon, so it does not follow a change after it. | Do not rely on this slot when many Clients lose the Beacon together. Restore the Beacon. |
| After a Gateway restart, Clients that still miss Beacons can send on the old rescue grid. In Adaptive Mode the Gateway tries to find that grid during the first Beacon hold and in the span of its first Beacon. A damaged packet can set the grid. If the Gateway hears no packet, old DATA can still overlap a new Beacon or table slot for up to 4 h. The second listening period reduced restarts with overlap in most tested cases with one or two blind Clients. With one blind Client the Gateway still hears nothing in 44.8 to 76.0 % of restarts, depending on the rescue cadence (ADR-124, `HOST_SM`). | Check the first Beacon and any `V11_SESSION` with `result=old_grid` in the Gateway log. Then check which Clients still miss the new Beacons. Restart those Clients or switch them off: a restarted Client sends nothing before it hears a Beacon. See the [frame grid](SCHEDULED_LINK.md#frame-grid). |
| With the queue in flash, which is the default, a Client without a new Beacon tries each eligible record once while it tracks the attempt. In the rescue slot an eligible held sample comes first. Without one, the newest eligible choice or the queue head is used. A stored record refused for its size keeps its place. After such a refusal the Client passes over all stored records too large for this payload limit (ERR-301). The built-in sampler calls `holdSample`. An application that calls only `skipSample` sends nothing after the eight records until the next Beacon. With `delivery off` it goes on with each new sample. | After a silence of several minutes check the Gateway first. The records stay in the queue. |
| At a limit of 0.35 % a single Client can bring no new record for hours after a fault or a Gateway restart. A full 237 B Beacon has a nominal pacing interval of 60 frames (450 s) at this limit and confirms at most 6 Clients. In earlier host tests with injected faults 1 of 128 Client phases (64 Clients) and 6 of 256 (128 Clients) were still silent at the end of a calm phase of 3 h. Without faults one Client of 128 with a link at -13 dB was silent for 18,338 s. At 1 % and without a limit no Client was silent at the end of a calm phase. | Use a limit of 1 % where the rules allow it, or fewer Clients. In two host runs the first confirmation of all 128 Clients took 2.5 to 3.6 h, so do not restart the Gateway again in this time. |
| A record can be delivered twice after a Gateway reset or after its repeat window is reused (ERR-242). Under heavy overload, a lost ACK makes a record wait behind others, and the Gateway may forget it before its next attempt. | Remove duplicates by application measurement ID. |

## Resource analysis

Host analysis and compiler output, no board value.

- A radio restart can block the loop for up to about 20 s if the SX1262 does
  not answer (ERR-098, from the source). The watchdog is paused meanwhile.
- The Gateway receive callback runs inside a DATA slot. The other work of
  the application queue is limited to eight records per loop pass.
- The Gateway uses four duplicate windows per Client. The Client queue
  has fixed storage. [Memory limits](CONFIGURATION.md#schedulability-and-memory)
- The reset history writes 40 B per abnormal reset and per stable run after
  one. With the restart hold this is at most about 200 writes a day, less
  than two erases per flash page and day. With an assumed endurance of
  100,000 cycles that is more than 100 years. Wear was not measured.
- The flash queue of a Client erases one 4 KiB sector for each accepted sample and up to one more
  when samples are removed, in turn over 64 sectors. With an ASSUMED endurance of 100,000 cycles
  that is 6.1 to 12.2 years at one sample per 60 s, and 0.8 to 1.5 years at one per 7.5 s
  (calculated). Wear was not measured. The queue steps over a sector that fails, up to eight in
  a row, and logs `DELIVERY_SECTOR`.
- The display is always on and does not dim. The pages change every 5 s, but titles and
  fault screens stay in place and can burn in. This was not measured.

## Acceptance criteria

Until a check has run on boards, the behavior is known from host tests only.
"Fixture" means an image or a circuit that creates the fault. Keep the
antenna or a 50 Ω load connected in every test. What to record for the scorer:
[Fault tests](EXPERIMENT_PROCEDURES.md#record-the-fault-tests).

| ID | Needs | Procedure | Pass |
|---|---|---|---|
| A1 | Fixture that stops the loop | Three watchdog resets in a row | Third start shows `mode=RESTART_HOLD`, `hold_ms` counts from 30,000, the console answers within 1 s, `RADIO_INIT` after 30 s ± 1 s |
| A2 | Fixture that holds the SX1262 in reset or BUSY high | Boot a provisioned board | `RADIO_INIT` with `result=failed`, `mode=RADIO_FAULT` and a working console. Three `RADIO_RESTART` with `result=failed`, the third 8 to 75 s after `RADIO_INIT`, a provisional limit pending a detection measurement in [STATE B6](../agents/STATE.md#on-boards). The planned waits total 8 s, and detection time is NOT MEASURED (ERR-098). Then `RADIO_DEGRADED`, attempts at least 300 s apart, no watchdog reset. |
| A3 | Application with durable storage | Cut the Gateway power ten times during traffic | Every record stored once, none missing, `store_errors=0` |
| A4 | Two boards | Switch the Gateway off for longer than the link-loss threshold | Every Client shows `LINK_LOST` after three expected Beacons and at least 60 s. After the last known span, check that any reserved DATA uses SF9 in slot 246 or 247 outside rescue frames. Its launch window ends within 480 s of Beacon start. For rescue DATA, check slot 246 at SF10 in frames whose number is a multiple of 3, or in any frame if `rescue_every=1` in the last Beacon. Its planned launch is more than 480 s from Beacon end and within the [rescue limit](SCHEDULED_LINK.md#rescue-slot). Without a clock estimate the limit is 2,400 s. With an estimate it depends on the [Beacon baseline](SCHEDULED_LINK.md#measured-clock), up to 4 h. Each record goes out at most once within the first 65 DATA. A confirmed Client uses the reserved slots only if the last span was longer than 2 frames. The time to `LINK_LOST` is the [threshold](#failure-states) and the time for the last Beacon, at 1 % at most 721.500 s together. The A4 scorer allows one more frame for the next `health` line (ERR-297). The firmware loop delay is NOT MEASURED. |
| A5 | Two Clients that report at least every 75 s | Unplug one | `PEERS_UNREACHABLE` with its ID within 8 of its slots, the other Client keeps delivering |
| A6 | The intended application | Normal traffic | `worst_sink_us` below 10,000 |
| A7 | Two boards | 24 h without faults | `history_writes` and `log_dropped` do not change |
| A8 | Adjustable supply | Three brownouts, then normal voltage | Each one counted, hold from the third, the board recovers |
| A9 | Application with a real `RecordStore` | Set the queue capacity below the stored records, start, then restore it | The queue refuses to start and keeps the records. Then all of them arrive, the newest first. Not scored by the tool. |
| A10 | One board that is not in service | Erase the default `nvs` region (`0x9000`, `0x5000`) with `erase-region`. This also deletes the reset history. | Role and credentials still load (ERR-023) |

### Security checks

1. Every board shows the values of [Check every board](#check-every-board).
2. Three Gateway resets raise `session` by one each. A Client reset keeps
   `session_floor`.
3. Needs a second radio that can record and send: replay a Beacon 1 s and
   6 s later. The Client logs no second `V11_BEACON_RX` and sends no DATA at that time.
4. `rx_us_max` in `SECURITY_TIMING` of the Client stays below 300,000 over
   24 h, at best with eight Clients.
5. The installer refuses an image of an older generation and an image that
   registers a revoked Client.
6. A decommissioned board reads back empty.

### Properties checked in the host tests

| Property | Test |
|---|---|
| A Client gets `ACCEPTED` only after the Gateway application accepted | `refusing_sink_never_produces_an_ack` |
| No second handover in one Gateway session | `lost_ack_resend_reaches_the_application_once` |
| No second stored copy across a Gateway reset, if the application checks IDs | `gateway_reset_before_the_ack_is_absorbed_by_the_record_id` |
| Limited queues, each sample leaves through one counter | `queue_matches_its_reference_model` |
| No transmission outside the schedule under interference | `prolonged_interference_sends_nothing_unscheduled` |
| Replayed and late packets are not accepted | `replayed_packets_are_never_delivered`, `late_events_never_produce_a_false_ack` |
| An interrupted history write loses at most its own update | `interrupted_or_corrupt_writes_keep_the_previous_history` |
