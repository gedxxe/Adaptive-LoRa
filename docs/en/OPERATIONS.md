# Operations

[Home](../../README.md) · [Setup and field test](BENCH_RUNBOOK.md) · [Protocol](SCHEDULED_LINK.md) · [Threat model](THREAT_MODEL.md) · [简体中文](../zh-CN/OPERATIONS.md)

Running a network with firmware `0.3.0-alpha.1`, wire v7, schedule
revision 4. The behavior described here is checked by host tests: firmware
code compiled for the PC with a simulated radio. Behavior on the boards,
flash time and stack use are NOT MEASURED until the
[acceptance checks](#acceptance-criteria) run.

## Delivery semantics

| Stage | Meaning | Counter in `DELIVERY` |
|---|---|---|
| Received | The Gateway radio received a packet | `rx_packets` |
| Authenticated | The packet has the key, slot and session of its Client | `authenticated` |
| Accepted | The Gateway application took the sample. Only then the ACK bit is set. | `app_accepted` |
| Stored | The Gateway application wrote it to durable storage | `app_persisted`, Gateway only |

A Client learns that a sample was accepted, not that it was stored. If the
ACK must mean "stored", the application returns `PERSISTED` only after the
write, `DUPLICATE` for a sample it stored before, and `REFUSED` otherwise.
A refused sample stays in the Client queue and returns in a later poll.
[Protocol details](SCHEDULED_LINK.md#delivery-semantics)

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
4. Attach a `RecordSink` on the Gateway before setup. The default firmware
   only logs metadata and does not keep samples. Recognize repeated
   samples by network, Client ID and measurement ID, because the 16-bit
   record sequence repeats after 65,536 values.
5. Test on the PC first: full queue, ACK lost after the write, storage not
   available, restart of each side and of both. Measure the callback time
   on the board: it runs inside a radio slot.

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
received records. A gap does not tell its cause: check `QUEUE` on the
Client and `DELIVERY` on the Gateway. Use with a real meter or database is
NOT MEASURED.

## Operational limits

| Limit | Value | Source |
|---|---|---|
| Registered Clients per Gateway | 128 | `kPopulationLimit` |
| Clients per frame | At most 8 | `kMaxClients` |
| Frame period | 15 s | `kAdaptivePeriodUs` |
| DATA attempts per sample and frame | 4 | `kAttempts` |
| Retry slots per retry round | 4, shared | `kRetrySlots` |
| Payload per sample | Provisioned, at most 64 B including the 6 B record header | Role record |
| Samples in a Client queue | 1–8 | `kPayloadQueueDepth` |
| Duplicate window | 32 records, two streams per Client, in Gateway RAM | `kRecordWindow` |
| Serial log queue | 16 lines of 640 B. When full it drops whole lines and counts them. | `kLogQueueLines` |
| Loop watchdog | 5 s, then a reset | `ADAPTIVE_LORA_LOOP_WATCHDOG` |
| Client `LINK_LOST` | 8 periods (120 s) without a verified Beacon | `kLinkLostPeriods` |
| Gateway reports a Client as unreachable | 8 polls without a valid Request | `kUnreachableTurns` |

There is one Gateway and no second one that takes over. While it is off, no
sample moves and each Client keeps at most its queue. A Gateway reset loses
the duplicate window, the SF of every Client and every sample that the
application accepted but did not store.

## Health

`status` prints one `HEALTH` line. The command `health` adds `DELIVERY` and,
on a board with a queue, `QUEUE`. Format example, not a measurement:

```text
event=HEALTH,state=OK,reset=watchdog,abnormal_streak=1,abnormal_total=1,watchdogs=1,panics=0,brownouts=0,history_writes=1,history=ok,hold_ms=0,radio=ok,radio_restarts=0,radio_restart_failures=0,stall_restarts=0,unreachable_clients=0,first_unreachable=0,beacon_missed_periods=0
```

| Field | Meaning |
|---|---|
| `reset` | Last reset: `power_on`, `software`, `watchdog`, `panic`, `brownout` or `other` |
| `abnormal_streak`, `abnormal_total` | Abnormal resets since the last stable run of 10 min, and in total |
| `history_writes`, `history` | Writes of the reset history, and its last error |
| `radio`, `radio_restarts`, `stall_restarts` | `ok`, `recovering` or `degraded`, and the number of radio restarts |
| `unreachable_clients`, `first_unreachable` | Gateway: silent Clients and the lowest ID among them |
| `beacon_missed_periods` | Client: whole periods since the last verified Beacon |
| `auth_drops` | Packets that failed authentication |
| `frame_duplicates`, `record_duplicates` | Repeats in the same frame, and repeated records that were not handed over again |
| `worst_sink_us` | Longest Gateway receive callback |
| `rejected_full`, `oldest_age_ms` | `QUEUE`: samples refused because the queue was full, and age of the oldest one |

### Failure states

`state` shows the most severe condition.

| State | Meaning | Ends when |
|---|---|---|
| `PROVISIONING` | Role, credentials or RF profile missing or refused. Radio off. | A valid record is installed and the board restarts |
| `RESTART_HOLD` | Third or later abnormal reset in a row. The radio start waits, the console works. | After 30 s, doubling with each further reset to 15 min |
| `RADIO_DEGRADED` | Three radio restarts failed. One attempt every 300 s. | The radio works for 60 s |
| `RADIO_RECOVERING` | The radio restarted or has not started yet | The radio works for 60 s |
| `LINK_LOST` | A Client heard no Beacon for 120 s, or a Gateway heard no Client in 8 polls each | A verified Beacon or Request arrives |
| `PEERS_UNREACHABLE` | At least one Client is silent. The others are served. | That Client sends a valid Request |
| `OK` | None of these | |

Under a duty-cycle limit a Client also reports `LINK_LOST` while the
Gateway waits for airtime, because it cannot see the reason. Look at
`airtime_wait` in the Gateway's `AIRTIME` line before you search for a
fault. The Client restarts its radio once per silent time and counts it in
`stall_restarts`.

## Diagnose a fault

1. Send `status`. In `mode=PROVISIONING` read `validity` in `CONFIG` and
   `reason` in `RF_PROFILE`. `rf_profile_missing` with `stored_schema=1` or
   `2` needs [a regional profile](#add-a-regional-rf-profile-to-an-older-record).
   `security_missing` or `security_invalid_record` needs the board's own
   image.
2. Send `health`. Rising `auth_drops`: compare IDs and `generation` on both
   boards. Rising `app_refused`: the Gateway application refuses samples.
   Check `log_dropped` before you count missing log lines.
3. Client in `LINK_LOST`: check the Gateway first, then antenna and
   distance. If the Gateway shows `LINK_LOST` too, check its antenna and
   `radio`.
4. `rejected_full` rises: the Client produces more than its polls can
   carry, or the link is down.
5. `worst_sink_us` near 10,000: the application blocks the radio loop. Move
   the storage work out of the callback.
6. Clients stay silent after a Gateway replacement: compare `session` on the
   Gateway with `session_floor` on the Clients in `SECURE_PROFILE`. A lower
   `session` needs [session recovery](#recover-a-gateway-session).
   `V3_SESSION` with `result=unavailable` means that the Gateway could not
   start a session. `result=floor_write_failed` on a Client means that the
   new value is only in RAM.
7. `V3_DROP` with `stale_beacon` or `beacon_off_lattice`, or `SESS HOLD` on
   the display: a Beacon with an old session or a wrong time. Look for a
   recent Gateway change first. A repeated case can be a replay attack.

## Recovery procedures

| Condition | Firmware | Operator |
|---|---|---|
| Watchdog, panic or brownout reset | Counts it. From the third in a row the radio waits. | Find the cause from `reset`. For `brownout` check cable and supply. |
| Radio fault while running | Restarts after 3 s, then after 1 s and 4 s, then `degraded` | Check supply and module. `reboot` starts again. |
| Radio does not answer at boot | Same restarts. The watchdog is paused during each one. | Same |
| Gateway off | Clients keep their queue and send nothing | Restore the Gateway. Samples follow in order, one per poll. |
| Client silent | It keeps its poll and gets an SF10 Request slot | Visit the Client, or remove it with a [new generation](#replace-or-revoke-credentials) |
| Reset history lost or damaged | The count starts again. The start is never blocked. | None |

Every reset also clears the airtime account. Under a duty-cycle limit the
board then waits as if the whole limit had been used: up to 3656.25 s for
`ID_920_923`. Do not reset a waiting board to make it faster.
[Airtime accounting](RF_PROFILES.md#airtime-accounting)

## Replace or revoke credentials

Do this for a lost or stolen board, a removed Client, or a change of
frequency, TX power, payload limit or regional profile. These four values
are part of the credentials, so every board needs a new image.

1. Stop the network. Edit the deployment profile. To remove a Client, add
   its ID to `revoke`, for example `[3]`. It cannot send any more, but its
   position still takes its poll.
2. Create the generation from the current one, so that it keeps earlier
   revocations. Keep its directory private and encrypted.

   ```sh
   python tools/secure_provision.py --bin --out PRIVATE_NEW_DIRECTORY --profile PROFILE.json --previous PRIVATE_OLD_DIRECTORY
   ```

3. Install the own image of every board with the
   [installer Python](BENCH_RUNBOOK.md#prepare-the-computer), first without
   `--apply`.

   ```sh
   python tools/install_secure_nvs.py --port COMx --image PRIVATE_NEW_DIRECTORY/client-2.bin --replace
   python tools/install_secure_nvs.py --port COMx --image PRIVATE_NEW_DIRECTORY/client-2.bin --apply --replace
   ```

4. Run the [status check](#check-every-board) and confirm one accepted
   sample per Client.

If one board alone reports `security_profile_mismatch`, reinstall its image
from the current generation with `--replace`.

The installer refuses an image that differs from `generation.json`, a
generation that does not descend from the one on the board, a lower session
number and a Gateway image that registers a revoked Client again. The
options below override a check. Write the reason in the run record.

| Option | Use |
|---|---|
| `--allow-identity-change` | Give the board another role, network or ID |
| `--allow-unrelated` | Install a generation without a common ancestor |
| `--allow-reinstate` | Register a revoked Client again. The generator needs `--reinstate ID` with `--previous`. |
| `--legacy-image` | Install an image made before manifests existed |

If the installer reports ambiguous data, for example after an interrupted
write, none of these options applies. Save the partition before you erase
anything.

## Recover a Gateway session

The Gateway keeps its session number in `alora_nvs`. Each Client keeps the
highest number it confirmed and refuses a lower one. A firmware upload
keeps both. If the Gateway storage was lost or the Gateway was replaced:

1. Read `session_floor` on every active Client and take the highest, `N`.
2. Create a new generation as above and add `--gateway-session-floor N`.
3. Install it on every board and check that `session` on the Gateway is
   above `N`.

## Migrate or roll back firmware

All boards of a network need the same release, schedule revision and build
options. Stop the network for a change.

**Update.** Record commit and image hash, then
[upload](BENCH_RUNBOOK.md#flash-the-firmware) to every board. The upload
keeps `alora_nvs`. Confirm one accepted sample per Client. A board from
before `0.3.0` needs the
[migration](BENCH_RUNBOOK.md#migrate-a-board-provisioned-before-030).

**Remove an old core dump.** Older firmware could write stack contents to
flash. After the update erase that region once and read it back.
`"$ESP_PYTHON"` is the installer Python. In PowerShell use `& $espPython`
and the full path of `esptool.py`.

```sh
ESPTOOL="${PLATFORMIO_CORE_DIR:-$HOME/.platformio}/packages/tool-esptoolpy/esptool.py"
"$ESP_PYTHON" "$ESPTOOL" --chip esp32s3 --port COMx erase-region 0x7F0000 0x10000
"$ESP_PYTHON" "$ESPTOOL" --chip esp32s3 --port COMx read-flash 0x7F0000 0x10000 coredump.bin
python -c "from pathlib import Path; raise SystemExit(Path('coredump.bin').read_bytes() != bytes([255]) * 0x10000)"
```

Exit code 0 means that the region is empty. Delete the file afterwards.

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
| `SECURE_PROFILE` `schedule_version` | `4` on every board |
| `SECURE_PROFILE` `generation` | First eight hex digits of `generation` in `generation.json` |
| `SECURE_PROFILE` `profile_binding` | `bound`. Credentials of the older `AL07` format show `legacy`. |
| `SECURE_PROFILE` `session`, `session_floor` | The Gateway value grows by one per start. The Client value follows and survives a reset. |
| `RF_PROFILE` | The profile of the site, `tx_allowed=1` |

Keep boards in enclosures without access to the USB port. Anyone with the
port can read the keys, because Secure Boot and flash encryption are off
(ADR-074). [Residual risks](THREAT_MODEL.md#residual-risks)

Before a pilot, build all boards from one commit, record the image hash and
check the [dependency versions](../../SECURITY.md#dependency-security-inventory)
for known vulnerabilities. Install the Clients before the first Gateway
session where possible.

## Decommission a board

1. Create a generation that revokes the board, unless the whole network
   ends. Delete its image when no generation in service needs it.
2. Erase the whole flash:
   `pio run -e heltec_wifi_lora_32_V3_secure -t erase --upload-port COMx`.
3. Read back the four data regions and check them. In PowerShell write
   `& $espPython` and the path of `esptool.py` instead of the variables.

   ```sh
   "$ESP_PYTHON" "$ESPTOOL" --chip esp32s3 --port COMx read-flash 0x670000 0x5000 alora_nvs.bin
   "$ESP_PYTHON" "$ESPTOOL" --chip esp32s3 --port COMx read-flash 0x9000 0x5000 nvs.bin
   "$ESP_PYTHON" "$ESPTOOL" --chip esp32s3 --port COMx read-flash 0x680000 0x40000 alora_fifo.bin
   "$ESP_PYTHON" "$ESPTOOL" --chip esp32s3 --port COMx read-flash 0x7F0000 0x10000 coredump.bin
   python -c "from pathlib import Path; files = {'alora_nvs.bin': 0x5000, 'nvs.bin': 0x5000, 'alora_fifo.bin': 0x40000, 'coredump.bin': 0x10000}; raise SystemExit(any(Path(name).read_bytes() != bytes([255]) * size for name, size in files.items()))"
   ```

   Exit code 0 means that all four regions are empty. Keep the result and
   delete the files.

## Resource analysis

Host analysis and compiler output, no board value.

- A radio restart can block the loop for up to about 20 s if the SX1262 does
  not answer (ERR-098, from the source). The watchdog is paused meanwhile.
- The Gateway receive callback runs inside a DATA slot. The other work of
  the application queue is limited to eight records per loop pass.
- `RecordFilter` needs 3 KiB and `PayloadQueue` 728 B (host sizes). The
  reliability modules allocate no heap memory.
- The reset history writes 40 B per abnormal reset and per stable run after
  one. With the restart hold this is at most about 200 writes a day, less
  than two erases per flash page and day. At 100,000 cycles this
  calculation gives more than 100 years.

[Memory limits](CONFIGURATION.md#schedulability-and-memory)

## Acceptance criteria

Until a check has run on boards, the behavior is known from host tests only.
"Fixture" means an image or a circuit that creates the fault. Keep the
antenna or a 50 Ω load connected in every test. The metric names for the
scorer are in [Files for the scorer](EXPERIMENT_PROCEDURES.md#files-for-the-scorer).

| ID | Needs | Procedure | Pass |
|---|---|---|---|
| A1 | Fixture that stops the loop | Three watchdog resets in a row | Third start shows `mode=RESTART_HOLD`, `hold_ms` counts from 30,000, the console answers within 1 s, `RADIO_INIT` after 30 s ± 1 s |
| A2 | Fixture that holds the SX1262 in reset or BUSY high | Boot a provisioned board | `RADIO_INIT` with `result=failed`, `mode=RADIO_FAULT` and a working console. Three `RADIO_RESTART` with `result=failed` within 15 s, then `RADIO_DEGRADED`, one attempt per 300 s, no watchdog reset. RadioLib detection time can exceed the 15 s (ERR-098). |
| A3 | Application with durable storage | Cut the Gateway power ten times during traffic | Every record stored once, none missing, `store_errors=0` |
| A4 | Two boards | Switch the Gateway off for 3 min | Every Client shows `LINK_LOST` within 135 s and starts no transmission until the Gateway returns |
| A5 | Two Clients | Unplug one | `PEERS_UNREACHABLE` with its ID within 8 polls, the other Client keeps delivering |
| A6 | The intended application | Normal traffic | `worst_sink_us` below 10,000 |
| A7 | Two boards | 24 h without faults | `history_writes` and `log_dropped` do not change |
| A8 | Adjustable supply | Three brownouts, then normal voltage | Each one counted, hold from the third, the board recovers |
| A9 | Application with a real `RecordStore` | Set the queue capacity below the stored records, start, then restore it | The queue refuses to start and keeps the records. Then they arrive in order. Not scored by the tool. |
| A10 | One board | Erase the default `nvs` region (`0x9000`, `0x5000`) with `erase-region` | Role and credentials still load (ERR-023) |

### Security checks

1. Every board shows the values of [Check every board](#check-every-board).
2. Three Gateway resets raise `session` by one each. A Client reset keeps
   `session_floor`.
3. Needs a second radio that can record and send: replay a Beacon 1 s and
   6 s later. The Client logs `V3_DROP` and sends no Request at that time.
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
