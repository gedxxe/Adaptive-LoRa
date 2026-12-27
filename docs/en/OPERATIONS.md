# Operations

[Setup](BENCH_RUNBOOK.md) · [Configuration](CONFIGURATION.md) · [Protocol](SCHEDULED_LINK.md) · [简体中文](../zh-CN/OPERATIONS.md)

## Delivery semantics

The Gateway acknowledges sink acceptance in the next sent Beacon. A known
duplicate can be acknowledged again. A refused record stays pending. In
`DELIVERY`, compare `rx_packets`, `authenticated`, `app_accepted`,
`app_persisted` and `app_refused`. Acceptance is durable only if the application
commits before returning `PERSISTED` or recognizes a stored copy before
returning `DUPLICATE`. The default sink logs metadata.

## Connect an application

Provision `workload=application`. Define the byte order, units, sample time
and a stable application measurement ID. Record delivery reserves 6 B for
the transport record header. Call `submitPayload` from the loop and handle
every `SubmitResult`. Decide what to do when the flash FIFO of eight records
is full. Call `setNextSampleAt` when the next sample time is known.

Attach a `RecordSink` before setup. For durable delivery, deduplicate by
network, Client and measurement ID. A 16-bit transport sequence wraps.
Keep the sink within the [slot budget](SCHEDULED_LINK.md#schedule-timing).
If storage needs more time, copy into a bounded staging buffer, return
`REFUSED`, and commit outside the slot. Return `DUPLICATE` on the next
offer only after checking that the commit succeeded.

### Collect application records

The reference application output emits `ALORA1` on a separate stream.
Collect one Gateway per stream. Keep the output private because it includes
payload bytes.

```sh
python tools/app_ingest.py capture.stream --out received-records
```

Use a new output directory. A sequence gap does not identify its cause.
Compare the Client's `QUEUE` and the Gateway's `DELIVERY`.

## Operational limits

See [frame capacity](SCHEDULED_LINK.md#frame-capacity) and
[queue modes](CONFIGURATION.md#delivery-mode). Loss of a Beacon can delay
an ACK until after another DATA attempt. A new session cannot acknowledge
an attempt in the old session.

## Health

| Line | Look at |
|---|---|
| `HEALTH` | Reset class, reset hold, radio restarts, unreachable Clients, missed Beacon periods |
| `V8_LINK_STATUS` | Current frame and whether the Client is searching or synchronized |
| `AIRTIME` | Available time, charged time and deferral |
| `DELIVERY` | Sink acceptance, duplicate counts, `ack_frame`, `ack_slots`, `ack_echoes`, `worst_sink_us` |
| `QUEUE` | Depth, `rejected_full`, `store_errors`, `oldest_age_ms` |
| `SECURITY_TIMING` | `auth_drops`, `late_tx`, cryptographic work and slot selection maxima |

### Failure states

`PROVISIONING` keeps the radio off. Read `CONFIG.validity`. `RESTART_HOLD`
keeps the console available during the abnormal-reset hold. For
`RADIO_RECOVERING` or `RADIO_DEGRADED`, check the radio and power supply.
`LINK_LOST` means the Client missed the configured Beacon threshold or
the Gateway reports all registered Clients unreachable. Under pacing,
elapsed grid periods can increase while the Gateway waits for airtime.
`PEERS_UNREACHABLE` reports some unreachable Clients.

## Diagnose a fault

1. Read `status` and `health` on both boards. Compare the [configuration](#check-every-board).
2. For missing Beacons check the Gateway airtime account, supply, antennas
   and RF setup. A Client may show `SEARCH` before it can use a slot.
3. For missing DATA check the slot, queue state, SF, launch timing and
   Client airtime. For DATA without acceptance check the Gateway's sink.
4. For a received DATA with no confirmed delivery, check the next sent
   Beacon and the saved attempt. An unconfirmed Client needs a matching echo.
5. For store errors preserve the partitions before trying recovery.

## Recovery procedures

Restore power and watch reset history, radio restart and session events.
After an outage, check that the Client waits for a new usable slot and that
records continue in order. Check the application deduplication log across
a Gateway restart. Repeat a bench run after fixing a configuration fault.

## Replace or revoke credentials

Drain or export records first. Stop the network. Read `session` and
`session_floor` from the active boards and choose the largest as the new
Gateway floor. If the session counter is exhausted, stop and plan recovery
with the owner. Generate a new set from the old manifest and edit `revoke`
in the private deployment profile. Keep one image per board.

```sh
python tools/secure_provision.py --bin --out PRIVATE_NEW_DIRECTORY --profile PROFILE.json --previous PRIVATE_OLD_DIRECTORY --gateway-session-floor SESSION_FLOOR
esppython tools/install_secure_nvs.py --port COMx --image PRIVATE_NEW_DIRECTORY/gateway-1.bin --replace
esppython tools/install_secure_nvs.py --port COMx --image PRIVATE_NEW_DIRECTORY/gateway-1.bin --replace --apply
```

Use the corresponding image on each Client still in the registry. Keep
revoked boards off. The installer replaces `alora_nvs`. This includes saved
session state and the Client boot counter. The flash FIFO is separate.
Avoid restoring a Client counter older than the Gateway has already seen.
Keep the previous manifest and backups private.

### If the installer reports ambiguous data

Stop and identify the board. Verify the chip and exact partition table
against the release, then make and verify a private backup of `alora_nvs`
at `0x670000`, length `0x5000`. With the owner's approval, erase only that
region and repeat the installer check and install. Preserve the previous
session floors or use a new generation as described above.

### If the sample store does not open

Keep the board stopped. Read `DELIVERY_MODE` and `QUEUE`. Verify the partition
table and make a private backup of `alora_fifo` at `0x680000`, length
`0x40000`. A nonempty queue from another generation may need recovery
before reuse. With approval, erase only that partition if its contents can
be discarded. Reboot and verify the delivery mode. See
[delivery mode](CONFIGURATION.md#delivery-mode).

## Recover a Gateway session

After an ordinary restart the Gateway reserves its next session in flash.
If its session storage is lost, recover from a verified backup or use
[credential replacement](#replace-or-revoke-credentials) above the largest
confirmed session and any still-active Gateway session. Keep the previous
Gateway off. If keys may have leaked, use a new generation.

## Migrate or roll back firmware

Drain or export pending records and back up the partition table,
`alora_nvs` and `alora_fifo`. Stop the network and move the Gateway and
Clients together to a common wire and calendar. Check credential and queue
compatibility before reusing records. The application upload and the credential
installation are separate. After a rollback run the same preflight and
verify one accepted record before adding Clients.

## Add a regional RF profile to an older record

Schema 1 and 2 role records have no regional profile. Configure an approved
profile in a new deployment generation, or stage the profile and antenna
fields with `config set` in provisioning. Review with `config show`.
`config save` must return `verified_reboot_required` before `reboot`.
With bound credentials the profile and the other bound fields must match
the credential record.

## Check every board

Confirm `STATUS.protocol=8`, `SECURE_PROFILE.schedule_version=5` and a
matching generation. Confirm the intended role, profile and
`RF_PROFILE.tx_allowed=1` before the run. Check that the Gateway reports
the intended scheduler and the Client shows the slot SF policy. Confirm
matching delivery modes. Check airtime availability separately.

## Decommission a board

Stop the board and preserve any records needed by the application. Revoke
its credentials. With the owner's approval, verify the target before
erasing its flash, including credential, queue and reset-history regions.
Verify the erase before releasing the board.

## Resource analysis

Timing, worst-case board memory and flash lifetime for this configuration
are NOT MEASURED. Collect `SECURITY_MEMORY`, `SECURITY_TIMING` and
`worst_sink_us` during the [bench checks](EXPERIMENT_PROCEDURES.md).

## Acceptance criteria

Use the [two-board procedure](EXPERIMENT_PROCEDURES.md#two-board-conformance-test).
Record sink acceptance, matched ACK, queue state, restart and the return
to delivery. Report the timing margins, rejected data and any missed
observations. Evidence on boards is NOT MEASURED.

### Security checks

Use test credentials in a controlled bench setup. Verify radio-off behavior
with a missing profile or missing credentials. Check that a Client with a
mismatched generation cannot deliver. Check that an ACK is applied only
to its matching attempt, and verify duplicate handling at the sink after
loss of an ACK and after restart. Inspect logs for key and payload exposure.
See [Threat model](THREAT_MODEL.md).
