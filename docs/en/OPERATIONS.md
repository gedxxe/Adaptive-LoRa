# Operations

How a deployed Adaptive-LoRa network delivers data, which limits it keeps,
which health values it reports, how it fails and how an operator recovers
it. It covers firmware `0.3.0-alpha.1`, including stock record delivery and
its integration boundaries. [中文](../zh-CN/OPERATIONS.md)

Evidence: every statement about behavior on this page is HOST VERIFIED by
the native tests named below, or SIMULATED by the seeded soak and stress
runs. No value on this page was measured on a board. Timing, current,
flash time and stack depth on the ESP32-S3 are NOT MEASURED until the
bench items in the [acceptance criteria](#acceptance-criteria) run.

## Delivery semantics

A sample passes four stages. The firmware reports each one separately and
never reports a later stage from an earlier one.
[Integration](SCHEDULED_LINK.md#delivery-semantics)

| Stage | Who confirms it | Where it shows |
|---|---|---|
| Radio reception | The Gateway radio received a packet of the expected shape | `DELIVERY` `rx_packets` |
| Authenticated acceptance | The packet opened under the Client's key, in its slot, from the current session | `DELIVERY` `authenticated` |
| Application acceptance | The Gateway application returned `ACCEPTED`, `PERSISTED` or `DUPLICATE`. Only then is the ACK bit set. | `app_accepted`; the Client's `PayloadResult::ACCEPTED` |
| Durable persistence | The Gateway application returned `PERSISTED` | `app_persisted` on the Gateway only |

The Client learns only the third stage. To make the ACK conditional
on durable storage, the Gateway sink returns `PERSISTED` after a commit,
`DUPLICATE` for a confirmed earlier commit, and `REFUSED` if that evidence
is absent. A refusal leaves the position out of the ACK and retry masks.
In stock record mode, an unacknowledged head can return on a later turn.
[Integration](SCHEDULED_LINK.md#integration)

## Operational limits

| Limit | Value | Source |
|---|---|---|
| Registered Clients per Gateway | 128 | `kPopulationLimit` |
| Clients per frame | 8 | `kMaxClients`, one-byte masks |
| Frame period | 15 s | `kAdaptivePeriodUs` |
| DATA attempts per sample per frame | 4 (one primary, three retry rounds) | `kAttempts` |
| Retry slots per round | 4, shared | `kRetrySlots` |
| Payload per sample | the provisioned ceiling, at most 64 B; 6 B less with the record header | role record, `kRecordHeaderBytes` |
| Samples in the link | 1 per Client | `PayloadPort` |
| Samples in a `PayloadQueue` | 1–8, set by the application | `kPayloadQueueDepth` |
| Frames one queued sample may use | 1–32, or no limit for store-and-forward | `kPayloadAttemptLimit` |
| Duplicate window per Client stream | 32 sequence numbers, two streams per Client | `kRecordWindow`, `RecordFilter` |
| Serial log queue | 16 lines of up to 640 B; a full queue drops whole lines and counts them | `kLogQueueLines`, `kLogLineBytes` |
| Loop watchdog | 5 s, a reset with a panic | Arduino core, `ADAPTIVE_LORA_LOOP_WATCHDOG` |
| Radio restarts before `degraded` | 3, 1 s and then 4 s apart, then one probe per 300 s | `RadioSupervisor` |
| Restart hold | none for two abnormal resets in a row, then 30 s doubling to 15 min | `RestartGuard` |
| Reset history writes | none on a normal boot; at most one per abnormal reset and one per stable run | `RestartGuard` |
| Client `LINK_LOST` | 8 periods (120 s) without a verified Beacon | `kLinkLostPeriods` |
| Gateway unreachable Client | 8 of its roster turns without a valid Request | `kUnreachableTurns` |

## Health metrics

`status` prints one `HEALTH` line after the configuration and airtime
lines that apply to the board. The console command `health` prints
`HEALTH`, `DELIVERY` when a link exists and `QUEUE` when the application
attached a queue.

```text
event=HEALTH,state=OK,reset=watchdog,abnormal_streak=1,abnormal_total=1,watchdogs=1,panics=0,brownouts=0,history_writes=1,history=ok,hold_ms=0,radio=ok,radio_restarts=0,radio_restart_failures=0,stall_restarts=0,unreachable_clients=0,first_unreachable=0,beacon_missed_periods=0
event=DELIVERY,role=gateway,ack_meaning=gateway_application,rx_packets=40,authenticated=38,auth_drops=1,app_accepted=12,app_persisted=0,app_refused=0,frame_duplicates=1,record_duplicates=0,worst_sink_us=210
event=QUEUE,active=1,depth=2,high_water=5,in_flight=1,head_attempts=1,submitted=60,rejected_full=0,store_failed=0,superseded=0,evicted=0,delivered=58,retried=3,expired=0,not_admitted=0,restored=0,store_errors=0,oldest_age_ms=14200
```

The values above are an example of the format, not a measurement.

| Field | Meaning |
|---|---|
| `state` | The node state, below |
| `reset` | Class of the last reset: `power_on`, `software`, `watchdog`, `panic`, `brownout` or `other` |
| `abnormal_streak` | Abnormal resets since the last stable run of 10 min |
| `abnormal_total`, `watchdogs`, `panics`, `brownouts` | Totals kept in the reset history |
| `history_writes`, `history` | Successful history writes (flash wear caused by the record), and `ok` or the last history error |
| `hold_ms` | Time left before the radio starts, during `RESTART_HOLD` |
| `radio`, `radio_restarts`, `radio_restart_failures`, `stall_restarts` | Radio health (`ok`, `recovering`, `degraded`) and restart counts |
| `unreachable_clients`, `first_unreachable` | Gateway: registered Clients without a Request in 8 turns, and the lowest such ID |
| `beacon_missed_periods` | Client: whole periods since the last verified Beacon |
| `frame_duplicates` | A retry of DATA that the Gateway already had in the same frame |
| `record_duplicates` | A record that the application had already accepted, ACKed again without a second delivery |
| `worst_sink_us` | The longest Gateway receive callback |
| `oldest_age_ms` | Age of the oldest queued sample |

Each counter is 32 bits and wraps; none feeds a protocol decision.

## Failure states

`state` names the most severe condition. The display and the earlier
status fields are unchanged.

| State | Meaning | What still works | It ends when |
|---|---|---|---|
| `PROVISIONING` | Role or credentials missing, invalid or newer | Console; the radio is off | A valid record is installed and the board restarts |
| `RESTART_HOLD` | The third or later abnormal reset in a row; the radio start is deferred | Console, `status`, `health`; `config save` is refused | The hold ends; the radio then starts |
| `RADIO_DEGRADED` | Three radio restarts failed | Console; one radio probe per 300 s | A probe succeeds and the radio stays healthy for 60 s |
| `RADIO_RECOVERING` | The radio was restarted or has not started yet | Console | 60 s of a healthy radio |
| `LINK_LOST` | A Client heard no verified Beacon for 8 periods; or a Gateway heard no registered Client in 8 turns | The node listens; a Client sends nothing | A verified Beacon or Request arrives |
| `PEERS_UNREACHABLE` | A Gateway serves, but at least one registered Client is silent | Delivery for every other Client; the silent position gets an SF10 Request slot (`REQUEST_SF` when one arrives) | The Client sends a valid Request |
| `OK` | None of the above | Everything | — |

A silent link earns one radio restart per episode, in case the receiver
stalled. It never makes the radio `degraded`, because a restart cannot
bring back a missing peer.

## Invariants

The tests check these on the host. The channel is a model.

| Invariant | Checked by |
|---|---|
| No false ACK: a Client's `ACCEPTED`, and a store-and-forward record leaving its store, only after the Gateway application accepted it | soak `checkResult`, `CheckedStore` in `test_fault_injection`, `refusing_sink_never_produces_an_ack` |
| No duplicate delivery to the application inside one Gateway session | soak `receive`, `lost_ack_resend_reaches_the_application_once`, the stress run |
| No sample stored twice by an idempotent application across Gateway resets | `gateway_reset_before_the_ack_is_absorbed_by_the_record_id`, the stress run |
| Bounded queues: no queue grows past its capacity; a full queue refuses with `QUEUE_FULL` | `queue_matches_its_reference_model`, `gateway_outage_backpressures_and_recovers_in_order` |
| No hidden loss: every sample leaves the queue through exactly one counter | `assertAccounting`, the model-based queue test |
| Bounded retries: at most four DATA attempts per sample per frame, no TX without a Beacon, radio restarts bounded per day | stress run, `prolonged_interference_sends_nothing_unscheduled`, `radio_attempts_per_day_stay_bounded` |
| Slot calendar respected and no overlapping packets | soak `checkSchedule`, `LinkPair` overlap check |
| Authentication intact: replays and late packets are never delivered | `replayed_packets_are_never_delivered`, `late_events_never_produce_a_false_ack` |
| Peer fairness under recovery: every Client is served, none at less than half the rate of another | stress run |
| A cut or corrupt history write loses at most its own update | `interrupted_or_corrupt_writes_keep_the_previous_history`, `restart_history_matches_its_model_under_random_faults` |

Beacons start on a session lattice (ADR-069). A Client refuses a Beacon
of its session that starts more than 80 ms plus 100 ppm of the gap away
from the predicted lattice point, so a missed Beacon replayed later moves
its calendar by at most that bound (ERR-103, fixed on the host,
`missed_beacon_replay_moves_the_request_at_most_by_the_tolerance`). The
stress run replays every earlier packet, Beacons of every session
included. Beacons of an older Gateway session carry a session number
below the Client's saved floor and are refused, also after a reset
(ERR-105, ADR-071, `replayed_old_session_beacons_are_refused_by_the_session_floor`).
A Client that has never confirmed a session has no floor; its Requests to
an unconfirmed session back off from 1 to 16 periods
(`requests_to_an_unconfirmed_session_back_off`).

## Diagnostic procedures

1. Run `status`. In `mode=PROVISIONING`, check the `CONFIG` `validity`
   and the `RF_PROFILE` `reason`. `rf_profile_missing` with
   `stored_schema=1` or `2` needs the schema upgrade. `security_missing`
   or `security_invalid_record` needs the correct per-board image. If
   `mode=RESTART_HOLD` or `state=RESTART_HOLD`, check `reset`,
   `abnormal_streak` and the per-class totals.
   [Migrate or roll back firmware](SECURE_DEPLOYMENT.md#migrate-or-roll-back-firmware)
2. Run `health`. Use `DELIVERY` to compare `rx_packets`, `authenticated`,
   `auth_drops`, `app_accepted` and `app_refused`. A receive completion
   can be outside the expected slot before any authentication runs.
   For rising `auth_drops`, compare IDs and generation on both boards.
   For delivery gaps, follow `V3_LINK_SAMPLE` by session, frame and
   Client. `app=refused` identifies a sink refusal, and `timing=invalid`
   identifies a schedule fault. Check `log_dropped` before counting
   missing serial rows.
3. A Client in `LINK_LOST`: check the Gateway first. A Gateway whose
   `state` is `LINK_LOST` hears no Client at all: check its antenna and
   radio (`radio`, `radio_restarts`). A Gateway with `PEERS_UNREACHABLE`
   names the lowest silent Client in `first_unreachable`.
4. `QUEUE` with `rejected_full` rising: the Client produces faster than
   its roster turns carry samples, or the link is down. `oldest_age_ms`
   shows how far behind the queue is.
5. `worst_sink_us` near the slot guard means the Gateway application
   blocks the radio loop. Move storage work out of the callback.
6. If a new Gateway boots but Clients stay silent, compare its `session`
   with their `session_floor` in `SECURE_PROFILE`. A lower Gateway
   session calls for session recovery. `V3_SESSION` with
   `result=unavailable` on the Gateway means it could not start a
   session. On a Client, `result=floor_write_failed` means the updated
   floor is in RAM and needs a successful save to survive a reset.
   [Recover a Gateway session](SECURE_DEPLOYMENT.md#recover-a-gateway-session)

## Collect application records

Configure the site application callback described in
[Separate application output](SCHEDULED_LINK.md#separate-application-output)
and collect the `ALORA1` stream from its separate application interface.
Keep the capture and CSV files private. The diagnostic console and
`capture_bench.py` carry only metadata. `capture_join.py` and
`bench_acceptance.py` operate on those diagnostic captures.

```sh
python tools/app_ingest.py capture.stream --out received-records
```

Use a new output directory and one Gateway from one provisioned network
per import. Use `-` for standard input through EOF. Each
`client-<id>.csv` holds the first arrival of each record identity,
including that arrival's boot IDs and the exact body in hex. The command
fails on malformed frames or a repeated identity with different bytes.

The summary reports changes in Gateway and Client boot IDs between
observed records, including repeats. An idle reset may leave no observed
boundary. Gap ranges count missing sequences between observed records in
the same Client stream after late arrivals fill any holes. The importer
uses 16-bit serial order across a wrap. The gap or reorder span must be
less than 32,768 sequence positions. Gap endpoints are 16-bit values.
Gaps before
the first or after the last observed sequence are unknown. A gap does
not identify its cause. Check Client `QUEUE` and Gateway `DELIVERY`
for expiry, eviction, supersession or refusal.

An acknowledged duplicate increments the record duplicate counter and
does not produce another `APP_PAYLOAD` event. The HOST_SM fixture
exercises both resets, lost DATA and feedback, a
repeated record and the CSV import. Board integration with a real meter
or application store remains NOT MEASURED.

## Recovery procedures

| Condition | Automatic action | Operator action |
|---|---|---|
| Watchdog, panic or brownout reset | Counted; from the third in a row the radio waits 30 s, doubling to 15 min | Find the cause from `reset`. For `brownout`, measure the supply under TX load (AGENTS.md bench rules). A power-on reset never holds the radio; under a duty-cycle profile the airtime wait below still applies. |
| Radio fault while running | Restart after 3 s of fault, then after 1 s and 4 s; `degraded` after three | Check the radio module, its supply and the SPI wiring. `reboot` starts a new attempt cycle. |
| Radio does not answer at boot | The same restarts, each with the loop watchdog paused (ERR-098) | As above; the console stays usable between attempts |
| Gateway outage | Clients keep their samples, report `LINK_LOST` and send nothing. A store-and-forward queue keeps records across Client resets. | Restore the Gateway. Samples follow in order, one per Client per roster turn. |
| Unreachable Client | It keeps its roster turn; the Gateway reports it | Visit the Client. Remove it from the generation only by reprovisioning ([revoke](BENCH_RUNBOOK.md#replace-or-revoke-credentials)). |
| Damaged reset history | The other copy is used; a damaged pair means no backoff, never a blocked start | None; the next abnormal reset rewrites it |
| Lost reset history (default `nvs` erased) | The count starts at zero | The role, credentials and session order are in `alora_nvs`. Use the deployment recovery procedure if that partition was also erased. |

**Restart and airtime.** A reset also clears the airtime history. Under a
profile with a duty-cycle limit the accountant charges the whole limit at
boot ([RF profiles](RF_PROFILES.md#airtime-accounting)), so after any reset,
a power-on reset included, the board transmits again only when the window
frees: 3656.25 s under `ID_920_923`. The restart hold above adds to this
wait only where it is longer. A profile without a duty-cycle limit, such
as `US_FCC_15_249`, has no such wait.

Keep the network on one wire and schedule revision during recovery.
Compare `schedule_version`, `stored_schema`, `generation` and the
regional RF settings before reconnecting peers. Use the migration and
rollback procedure when the image and saved records come from different
releases. [Migrate or roll back firmware](SECURE_DEPLOYMENT.md#migrate-or-roll-back-firmware)

## Single-Gateway failure boundary

The network has one Gateway. There is no second Gateway, no failover, no
replicated state and no high availability.

- While the Gateway is down, no sample moves. Clients buffer at most
  their queue depth, in RAM or in the application's `RecordStore`.
- What the Gateway application accepted but had not persisted is lost
  when the Gateway loses power. Only `PERSISTED` survives.
- `RecordFilter`, the SF state of every Client and the reachability
  counts live in Gateway RAM and are lost at every Gateway reset. After a
  reset a Client's retry of an already accepted record is new to the
  filter. A durable sink uses network, Client ID and a stable application
  measurement ID to recognize previously committed samples. The 16-bit
  record sequence wraps within a stream.
- After a reset the Gateway listens one period before its first Beacon,
  and Clients climb their SFs again (TD6).
- A Client's `ACCEPTED` never covers the path beyond the Gateway
  application.

## Resource analysis

Host analysis and compiler output only. On-board values are NOT MEASURED.

**Execution time, by construction.** Every new loop path is bounded by a
fixed count: `PayloadQueue::submit` and the outcome handling move at most
8 slots of 72 B; `pump` copies one sample of at most 64 B; `RecordFilter`
does a constant number of operations; `RadioSupervisor::review` is
constant; the Gateway's reachability review walks the 128 registry
positions once per frame, before the Beacon. `RestartGuard::boot` reads
two 40 B records and writes and reads back one, before the radio starts.
Host timings are in the iteration 055 resource log and are no evidence
for the ESP32-S3.

**Blocking calls.** Three new calls can block. A radio restart runs
`RadioDriver::begin`: when the SX1262 does not answer, RadioLib retries
detection for up to about 20 s (ERR-098, source analysis), so the loop
watchdog is paused around it and the console waits. A history write is an
NVS blob write; its flash time is NOT MEASURED (ERR-008), so the stable-run
write waits for a 200 ms quiet window of the calendar and the boot write
happens before the radio starts. The Gateway receive callback runs inside
the DATA slot; its duration is measured as `worst_sink_us`.

**Logging.** `HEALTH` is up to about 430 B, `DELIVERY` about 260 B and
`QUEUE` about 300 B. At 115200 baud a line of 430 B takes about 37 ms of
UART time, drained 128 B per loop pass, so it does not hold the loop.
The widest case of each line is tested against the 640 B log slot.

**Heap.** The new modules allocate nothing. All buffers are members with
fixed sizes. RadioLib builds with static SPI buffers (ERR-009).

**Static memory.** Firmware RAM and flash usage come from the build
output: the default image uses 49,848 B of RAM and 459,532 B of flash,
against 49,512 B and 453,116 B on `main` before this change (+336 B,
+6,416 B; compile evidence, iteration 055 build and base-size logs).
`RecordFilter` (3 KiB) and `PayloadQueue` (728 B on the host) exist only when
an application creates them. The link adds 128 B of reachability counts.

**Stack.** `tools/stack_report.py` lists the compiler's frame sizes from a
build with `-fstack-usage`. In the iteration 055 build every frame is
static; the largest is the existing `SerialLogger::event` at 1,056 B, and
the largest new one is `FirmwareRuntime::reportHealth` at 864 B (one
640 B line), run only on `status` and `health`. It reports single frames; the deepest chain
needs a call graph, and the free loop stack on the board is reported by
`SECURITY_MEMORY` and is NOT MEASURED on this release.

**Contention.** The application queue is pumped once per loop pass, just
before the link, and never waits. Display work, history writes and logging
use only the quiet windows that the link reports. A Gateway receive
callback is the one application path inside a radio deadline.

## Flash wear

The reset history writes to default `nvs`. An abnormal reset writes one
40 B copy and reads it back. A stable run of 10 min after an abnormal
reset writes one more. With the restart
hold, a fault that resets the board as fast as it can still produces at
most about 100 abnormal resets a day after the first hour, so at most
about 200 history writes a day. Estimate (analytical model, not
measured): a 40 B blob takes about four 32 B NVS entries, so 200 writes
fill about six 4 KiB pages a day across the four usable pages of the
20 KiB default `nvs` partition, under two erases per page a day. At the
SPI flash data sheet's typical endurance of 100,000 cycles that is more
than 100 years for the reset record. Session order uses `alora_nvs` and
adds a 4 B write at each Gateway session start or a Client's confirmation
of a newer session. The reset-history estimate covers default `nvs` only.
[Session order](CONFIGURATION.md#lifecycle)

## Acceptance criteria

Each item is a bench check for the owner. Until it runs, the behavior is
host evidence only.

| ID | Procedure | Pass |
|---|---|---|
| A1 | Fault fixture (B6): make the loop stop so the watchdog resets the board three times | The third boot shows `mode=RESTART_HOLD`. `hold_ms` counts down from the configured 30,000 ms. The console answers within 1 s and `RADIO_INIT` appears 30 s ± 1 s after the hold begins. |
| A2 | Boot with the SX1262 held in reset (B6) | The acceptance target is three `RADIO_RESTART` events with `result=failed` within 15 s, then `state=RADIO_DEGRADED`, one probe per 300 s and zero watchdog resets. Record the initial `RADIO_INIT` failure, each attempt's duration and the backoff. RadioLib detection time can affect this gate (ERR-098). |
| A3 | Gateway power cut ten times during traffic, store-and-forward Clients, an application that keys by record ID | Every record stored once; `store_errors=0`; no record missing after the Gateway returns |
| A4 | Switch the Gateway off for 3 min | Every Client reports `LINK_LOST` within 135 s. From `LINK_LOST` to Gateway return there are zero `V3_REQUEST_TX` and `V3_DATA_TX` events with `result=started`. |
| A5 | Unplug one Client of a running network with two Clients | The Gateway reports `PEERS_UNREACHABLE` with that ID within 8 of its roster turns. The other Client keeps delivering. |
| A6 | Normal traffic with the intended Gateway application | `worst_sink_us` below 10,000 |
| A7 | 24 h run without faults | `history_writes` unchanged; `log_dropped` unchanged after boot |
| A8 | Lower the supply until brownouts occur, then restore it | `brownouts` counts each one; the hold engages from the third in a row and the board recovers once the supply is restored |
