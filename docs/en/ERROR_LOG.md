# Error log

[Decisions](DECISIONS.md) · [Build memory](BUILD_MEMORY.md) · [Open work](../agents/STATE.md#open-work)

Build errors, failed tests, runtime faults and warnings that block
acceptance: first what is open, then what still needs a board, then an index
of every number. The full text of ERR-001 to ERR-164 is in the
[snapshot](https://github.com/gedxxe/Adaptive-LoRa/blob/0f961f84a2a22dcfda1bbc4363ec5a00416ea22a/docs/en/ERROR_LOG.md),
or in `git show 0f961f8:docs/en/ERROR_LOG.md`.

## Rules

- Add a new entry at the end in the [form](#entry-form) below. It gets an
  index row only when it moves to the index.
- Severity: `CRITICAL` unsafe or uncontrolled transmission, data
  corruption, no boot. `HIGH` radio link or protocol fails. `MEDIUM`
  degraded or failed recovery. `LOW` diagnostics and documents.
- Status: `OPEN`, `FIXED — UNVERIFIED`, `CLOSED — VERIFIED`, `WONTFIX`
  with a reason.
- When the status changes, edit the full entry and add a note with the evidence.
  Without a full entry, edit the index row. In the same change add, move or
  remove its row in the tables of [open](#open) and
  [board](#fixed-on-the-host-not-yet-checked-on-a-board) errors. A closed error
  has no row there. A row of an open error says what it means for a user.
- Move closed entries older than about five iterations to the index. The top of
  this page then names the commit that has their full text (ADR-110). ERR-039
  and ERR-040 were never assigned.

### Entry form

```markdown
## ERR-NNN — Short title

Severity LOW|MEDIUM|HIGH|CRITICAL. Status OPEN|FIXED — UNVERIFIED|CLOSED — VERIFIED|WONTFIX.
Iteration NNN, component, firmware and wire version.

Expected, observed, how to reproduce. The confirmed cause, or suspected
causes marked as unproven. The fix and its files. The check, its exit code
and log. What still needs a board.
```

## Open

No entry below reports a lost accepted record, a nonce used twice or a radio that stays silent. How often these faults occur on air is NOT MEASURED.

| Number | What is open | What it means for a user | Next step |
|---|---|---|---|
| ERR-008 | Blocking calls inside RadioLib and the SDK limit how fast the loop reacts. No failure observed. | None seen. A slow call can make a board miss a slot. The record stays in the queue, and a loop that stops for 5 s resets the board. | B3, B6 |
| ERR-010 | The logger checks free space but cannot prove that the serial driver never waits. | None seen. A serial line that blocks can make a board miss a slot. The record stays in the queue. | B1, B6 |
| ERR-108 | New core dumps are suppressed (ADR-082). A board flashed earlier can still hold an old dump with stack contents. | Only boards that ran older firmware: somebody who gets such a board could read keys from the old dump. | B6, and erase the region when a board leaves service |
| ERR-139 | The software reserves the maximum transmit charge. The real time on air below, at and above the limit is not measured. It blocks a deployment, not the authorized test of one pair. | The host tests do not prove that a site keeps its airtime limit. Do not deploy on their word alone. | B10 |
| ERR-167 | `RF_PROFILE` gives `rf_profile_missing` for a record that was refused for another reason. The radio stays off. | The line names a wrong reason. The radio stays off, so nothing unsafe is sent. | Repair in `FirmwareRuntime::showRfProfile`: print the load error as the reason, with a test in `test_runtime`. Until then read `validity` in the `CONFIG` line |
| ERR-293 | In some mixed networks near full load the Clients with the longer report period get older data, because others empty their queues. | These Clients have data up to 1.16 times as old in the model. No record is lost, and a `LATEST_VALUE` queue does not have the fault. | A planner rule that drains without this loss, with limits that count the neighbours apart |
| ERR-295 | After a Client that missed the Beacon sends in a reserved SF9 slot, each later miss of that span counts as a loss, not one for each Beacon. | A Client on a weak link can get a higher SF than it needs, which costs airtime. No record is lost. | The owner decides whether the frozen planner changes. One place for a repair is `slotEmpty()`. `DeadSpan` leaves out this Client too. The effect is small |
| ERR-299 | The Gateway learns a wrong report rate for a Client when an older record of the queue arrives before the newest one. | The Gateway expects more samples of this Client than it makes. No record is lost. | A change of the planner. The exact period gave no gain in the model |
| ERR-300 | The newest queued record can take two consecutive regular DATA while another record is ready | A stored record waits one turn longer. No record is lost. | Count the newest turn when that record is sent at the head of the line |

## Fixed on the host, not yet checked on a board

The [open work](../agents/STATE.md#on-boards) describes each bench item.

| Item | Errors | What the board must show |
|---|---|---|
| B1 | ERR-033 | The Client display shows a page before the first Beacon. |
| B1 | ERR-034, ERR-036, ERR-037 | The pages of both displays follow in order. With the Gateway off past the Beacon search deadline the Client pages keep changing and show `SEARCH`. After its return the Client delivers without a reset. |
| B1, B9 | ERR-084 | A first installation and a migration write only `alora_nvs`, and the installer's readback agrees. |
| B1 | ERR-170 | Under a duty-cycle limit the Beacons of an hour are evenly spaced. |
| B1 | ERR-085, ERR-091 | `auto_sample=1`, `loop_watchdog=1` and delivery without typing `probe`, also after a Gateway restart. |
| B1 | ERR-259 | `selection_us_max` with 128 Clients, and `beacons_unprepared=0` in `HEALTH` of the Gateway after a run in Adaptive Mode. |
| B6 | ERR-254 | A Gateway whose `alora_ses/gateway` entry has a wrong data CRC, so that the read erases it, logs `V11_SESSION` with `result=unavailable`, also after a reset. A damaged entry header is not covered. |
| B2 | ERR-075, ERR-009 | Client verification below 300 ms. A stack margin with the static SPI buffers that replaced RadioLib's allocations. Other SDK allocations are not excluded. |
| B3 | ERR-131, ERR-146 | DIO1 rises only at the end of a packet. SET_TX goes out inside its slot. |
| B3 | ERR-041, ERR-048, ERR-050 | The time of DIO1 stays inside the receive window with the display active. Count the `V11_SLOT` lines with `result=not_heard`. |
| B3, B10 | ERR-136 | Match a real instrument capture to the run metadata and RF instrument stream before scoring acceptance. |
| B4 | ERR-095, ERR-117 | After a Gateway start every Client delivers, also one that needs SF10 and is reached by its third probe. Record the time. |
| B4 | ERR-007 | A packet with a damaged header or a CRC error is dropped, and the next good packet is accepted. |
| B4 | ERR-061, ERR-064 | The stalls reported from two earlier field runs have no measured cause. In a walk with captures of both boards, the SF rises after two missed samples and delivery returns. |
| B6 | ERR-101 | A record without a profile, or with a value above its limit, keeps the radio off. `CONFIG_INVALID` gives the reason. |
| B6 | ERR-262 | A Client without a Gateway logs `RADIO_RESTART` at the link-loss threshold and then every 600 s. It delivers again when the Gateway returns. |
| B6 | ERR-261 | A Gateway whose Clients are all off logs `RADIO_RESTART` every 600 s, and `session` stays the same. |
| B6 | ERR-270 | After three lost Beacons in a row a Client accepts the fourth one and logs no `RADIO_RESTART`. |
| B6 | ERR-021, ERR-023 | A stopped loop resets the board. Role and credentials load after the default `nvs` was erased. |
| B6 | ERR-098, ERR-132 | With a silent SX1262: `RADIO_INIT` with `result=failed`, `mode=RADIO_FAULT`, `RADIO FAULT` on the display, a console that answers, no watchdog reset. |
| B7, B10 | ERR-030 | Supply voltage, current and output power at the highest power used, with the 140 mA current limit of the radio. |
| B9 | ERR-264 | A new board with the image of an existing Client delivers after a RESET of the Gateway. |
| B9, B12 | ERR-126, ERR-149 | Migration fills only an unused or identical destination. The installer refuses older or foreign data. |
| B10 | ERR-125, ERR-134, ERR-135, ERR-145 | The airtime charge stays correct through a failed standby, an uncertain start, a timeout, a bucket change, a stop and a reset. |
| B10 | ERR-133 | `airtime_wait=1` and `AIR WAIT` during a wait, then normal operation. |
| B10 | ERR-141 | Duty measured from the edges of the RF envelope. |
| B11 | ERR-104 | Hold from the third abnormal reset, bounded radio restarts. A power-on reset does not hold. |
| B11 | ERR-267 | After two transmissions without TX_DONE the board logs `RADIO_RESTART` and sends again. A board needs a fault made on purpose for this. |
| B11 | ERR-283 | With a transmitter that stays dead at a limit of 1 %, `HEALTH` shows `RADIO_DEGRADED` after three `RADIO_RESTART` and never `OK` in between. A board needs a fault made on purpose for this. |
| B11 | ERR-269 | With BUSY held high from the end of the calibration, `RADIO_INIT` or `RADIO_RESTART` gives `result=failed` with code -705 after about 6 s, and the console answers. A board needs a fault made on purpose for this. |
| B11 | ERR-147, ERR-154, ERR-156 | No record is lost or skipped after a power cut or a failed removal. A capacity below the backlog or a duplicate identity refuses to start. |
| B12 | ERR-103 | A missed Beacon that is replayed 1 s and 6 s later in the same session is refused. The bound assumes 100 ppm drift: measure it in B10. |
| B12 | ERR-105 | A Beacon of an older session draws no DATA from a Client that knows the session. |
| B1 | ERR-173 | At 1 % a healthy Client follows the Gateway pace and does not restart between Beacons. |
| B4 | ERR-182, ERR-186 | Failed DATA reception counts as an unanswered poll. The SF responds after a sustained link change. |
| B3, B1 | ERR-199, ERR-210 | A late receive start does not count as an unanswered poll, one just before the slot does. A Client tracks Beacon loss from the start of reception and within the profile pacing bound. |
| B4 | ERR-197 | After a lasting link change, the SF recovers when measured thresholds differ from the model assumptions. |
| B10 | ERR-181 | A Client reports an airtime deferral with its scheduled DATA identity. |
| B11 | ERR-263 | The Gateway counts a permanent refusal and the Client removes the record from flash after the ACK. The next sample is delivered. |
| B11, B6 | ERR-243 | After power cuts during the erase of a queue sector the Client starts with all accepted records. |
| B11 | ERR-260 | After an abnormal reset and 10 min of operation the write of the restart history delays no slot and no Beacon, also with an erase. |
| B11 | ERR-174, ERR-175 | An ACK can release the next RAM record before flash removal. Restoring the queue preserves identities and order. |
| B1, B11 | ERR-251 | With the built-in sampler and `delivery on` each sample gets a record number, at any start time of the Client. `SAMPLE_LOST` stays away. |
| B11 | ERR-252 | The queue goes past a sector whose erase or write fails, also after a restart. A board needs a fault made on purpose for this. |
| B11 | ERR-271 | A Client with queued samples keeps all of them over 20 resets. A board needs a fault made on purpose for a wrong read. |
| B11 | ERR-272 | After one failed read of a new snapshot the queue takes the next sample again without a reset. A board needs a fault made on purpose for this. |
| B1 | ERR-253 | A Gateway with foreign data in `alora_fifo` starts and shows `DELIVERY_MODE blocked`. |
| B10 | ERR-255 | Only with the option for a fixed SF: a Client under a 1 % limit sends its first DATA. |
| B12 | ERR-284 | After a Gateway RESET, `frame` in `V11_LINK_STATUS` of a Client starts again at the number of the first Beacon it hears. |
| B12 | ERR-285 | `SECURE_PROFILE` of a Client shows `floor_saved=1` after its first ACK in a session, and the same `session_floor` after a RESET. |
| B12 | ERR-256 | Two boards with one Client image: the Gateway logs `V11_LOWER_BOOT` with the right `source_id`. |
| B12 | ERR-183, ERR-184, ERR-185 | The Client keeps frame order across radio recovery. On-air reference stability and session transition timing remain to be checked. |
| B11 | ERR-287 | With an unreachable network, check radio retries every 600 s and the Gateway silence threshold of 4,200 s with no overdue due hint. Check that healthy hourly reports cause no restart. |
| B11 | ERR-290 | With the queue flash made unwritable and the radio working, check that new samples can arrive after repeated write failures and that the store failure counter rises. |
| B11 | ERR-291 | At a limit of 1 % and 30 s at SF7, switch the Gateway off for 10 min. From 30 min after its return the depth in `QUEUE` of the Client falls to one record or none in each 10 min. |
| B12 | ERR-294 | A Client that lost its Beacons sends in the rescue slot while the Gateway reaches nobody. The next tables hold no slot for it before its next sample is due. |
| B11 | ERR-289 | With the default flash queue full and Beacons heard, confirm that accepted records go out between held samples. |
| B1 | ERR-276 | The restart hold and first Beacon follow the protocol. |
| B10 | ERR-274 | The Client keeps its clock measurement over hours with real clocks: after 2 h of Beacons it still sends in the rescue slot 4 h after the last one. |
| B4 | ERR-275, ERR-276, ERR-277, ERR-278, ERR-279, ERR-280 | Compare rescue reception and the advertised rule after deferrals, a restart, a departed Client, and with hourly reports or fixed SF. |

## Index

`open` and `bench` errors are in the tables above. `closed` means fixed or worked
around and checked on the host. `superseded` means that the affected board or
wire version left the tree (ADR-018, ADR-056).

The regression tests of ERR-033 to ERR-038 and of ERR-063 left the tree with the
older images in `3907ad0` and are still in the tag `v0.2.0-alpha.7`. Iteration 093
wrote them again for wire v9, in `test_runtime`, `test_display` and `test_wire_v9_pair`.

Wire v8 (ADR-111) ended ERR-053, ERR-059, ERR-077, ERR-092, ERR-093, ERR-102 and
ERR-121: it has no Request, Grant, retry round or SF trial. The slower release
of a high SF is part of the results for wire v7 in the
[research report](../research/README.md).

| Number | Subject | Status |
|---|---|---|
| ERR-001 | Build tools require cache/process access outside sandbox | closed |
| ERR-002 | Native test source missing standard library includes | closed |
| ERR-003 | Unity rejects zero-length array assertion | closed |
| ERR-004 | Firmware build saw incomplete header cleanup | closed |
| ERR-005 | RadioLib native USB CDC warning | superseded |
| ERR-006 | Metadata probe encoding/options and sandbox startup failures | closed |
| ERR-007 | Driver header-error filter needs valid-header qualification | bench |
| ERR-008 | Synchronous operations limit cooperative-loop deadlines | open |
| ERR-009 | RadioLib default SPI path allocates scratch buffers | bench |
| ERR-010 | Logger capacity check does not prove nonblocking SDK I/O | open |
| ERR-011 | Production log-format macros hidden by legacy MinGW header | closed |
| ERR-012 | Added historical notice used mixed line endings | closed |
| ERR-013 | Migration equivalence checker renamed a preserved storage literal | closed |
| ERR-014 | Staged scanner confused HTTPS URLs with drive paths | closed |
| ERR-015 | Captured PlatformIO display whitespace failed staging check | closed |
| ERR-016 | Restricted shell read requests stalled before output | closed |
| ERR-017 | Native Unity did not enable requested 64-bit assertions | closed |
| ERR-018 | Probe launcher setup failures | closed |
| ERR-019 | Unbounded session-ID generation | closed |
| ERR-020 | Stale runtime timestamps across synchronous dependencies | closed |
| ERR-021 | Unbounded upstream TX BUSY-ramp dependency path | bench |
| ERR-022 | Capture interruption reported as successful completion | closed |
| ERR-023 | SDK startup can format NVS before Runtime | bench |
| ERR-024 | Publication auto-review did not recognize attached authorization | closed |
| ERR-025 | Iteration014 audit tooling and native fixture setup | closed |
| ERR-026 | Iteration 015 new Chinese research link | closed |
| ERR-027 | Iteration 016 native helper name collision | closed |
| ERR-028 | Iteration 016 shared PlatformIO build output | closed |
| ERR-029 | Iteration 019 native timing and serial fixtures | closed |
| ERR-030 | RadioLib retains low-power OCP after 22 dBm PA setup | bench |
| ERR-031 | Compiler compatibility in the v3 envelope and mask code | closed |
| ERR-032 | Native runtime fixture stopped draining serial too early | closed |
| ERR-033 | v3 Client OLED can stay dark before synchronization | bench |
| ERR-034 | v3 OLED page numbers skip when the radio defers a repaint | bench |
| ERR-035 | Gateway opened a retry receive slot after a failed bitmap TX | closed |
| ERR-036 | Client OLED froze after loss of gateway beacons | bench |
| ERR-037 | Gateway OLED starvation and persistent display fault | bench |
| ERR-038 | Old title characters could trigger OLED redraws | closed |
| ERR-041 | v3 used service time for on-air completion | bench |
| ERR-042 | Iteration 021 validation setup | closed |
| ERR-043 | Documentation audit verification setup | closed |
| ERR-044 | Native adaptive build compatibility | closed |
| ERR-045 | Documentation preview | closed |
| ERR-046 | README pseudocode presentation | closed |
| ERR-047 | Figure verification tools on Windows | closed |
| ERR-048 | Final ACK fault masked a successful DATA reception | bench |
| ERR-049 | Host verification environment | closed |
| ERR-050 | Gateway missed its receive slot and trained ADR on the retry | bench |
| ERR-051 | SF10 DATA range and separation from control in the host test | closed |
| ERR-052 | Nested Windows command failed to launch the comparison build | closed |
| ERR-053 | ADR can restart too low after intermittent loss | superseded |
| ERR-054 | Optional Markdown preview dependency missing | closed |
| ERR-055 | Native compiler and package lock during the 32 B revision | closed |
| ERR-056 | Field status wording in the bilingual consistency check | closed |
| ERR-057 | ADR test fixture carried earlier loss into the blockage case | closed |
| ERR-058 | A missing Grant can train SF upward | closed |
| ERR-059 | A lower-SF trial can outlive its receipt limit | superseded |
| ERR-060 | Documentation verification launcher and log path | closed |
| ERR-061 | DATA SF stalls when the Request margin is optimistic | bench |
| ERR-062 | Simulator test expected the former stalled behavior | closed |
| ERR-063 | Frame timing status suppresses otherwise usable primary loss | closed |
| ERR-064 | Intermittent complete loss never opens the recovery trial | bench |
| ERR-065 | An extra display-math block violates the bilingual layout check | closed |
| ERR-066 | Failed normal upshifts keep holding airtime | closed |
| ERR-067 | Frame timing faults can prevent committing a valid SF | closed |
| ERR-068 | Native timing and capture assertions needed alignment | closed |
| ERR-069 | Rotating build and Windows test launcher | closed |
| ERR-070 | Unsupported operator macro on GitHub | closed |
| ERR-071 | Compatibility table checker expected only four firmware profiles | closed |
| ERR-072 | Unconfirmed epoch could clear delivery telemetry | closed |
| ERR-073 | Secure build and provisioning tool integration | closed |
| ERR-074 | Algorithm references and figure review | closed |
| ERR-075 | Signed control missed the launch window | bench |
| ERR-076 | Host model compiler blocked by Windows sandbox | closed |
| ERR-077 | Client discarded a retry grant after a local TX failure | superseded |
| ERR-078 | PlatformIO initially failed to resolve the Arduino framework | closed |
| ERR-079 | Stalled Client skipped the first valid cumulative bitmap | closed |
| ERR-080 | Secure radio staging could dispatch outside the slot | closed |
| ERR-081 | Delayed radio poll discarded an on-time TX_DONE | closed |
| ERR-082 | v1 RX stopped retrying after three failures | superseded |
| ERR-083 | v1 ACK timing depended on poll latency | superseded |
| ERR-084 | Manual provisioning could target the wrong NVS range | bench |
| ERR-085 | The secure test Client starts with an empty transmit queue | bench |
| ERR-086 | Agent contract and integration notes drifted from the code | closed |
| ERR-087 | PlatformIO Python lacked the NVS image generator | closed |
| ERR-088 | Consistency test sandbox lacked the linked log files | closed |
| ERR-089 | Audit gaps in procedures and references | closed |
| ERR-090 | Firmware images embed their build time | closed |
| ERR-091 | A restarted Gateway beaconed over the previous calendar | bench |
| ERR-092 | Higher-SF reservations outlast the need and starve peers | superseded |
| ERR-093 | A failed Grant aged an active Client toward the idle reset | superseded |
| ERR-094 | A link-sample line could lose its last fields | closed |
| ERR-095 | Under rotation a Client that needs SF10 can wait many sweeps | bench |
| ERR-096 | Long host runs started from an agent shell were stopped | closed |
| ERR-097 | Three tests assumed the default SF policy | closed |
| ERR-098 | The loop watchdog could reset a board whose radio does not answer | bench |
| ERR-099 | A shell escape and a stopped run broke two local builds | closed |
| ERR-100 | Module layers depended upward and in a cycle | closed |
| ERR-101 | Transmission needed no regional RF profile and no airtime accounting | bench |
| ERR-102 | SF9 control has less link margin than SF10 DATA | superseded |
| ERR-103 | A replayed Beacon that a Client missed shifts its calendar | bench |
| ERR-104 | Repeated abnormal resets had no backoff and a failed radio no restart | bench |
| ERR-105 | A replayed Beacon of an older Gateway session elicits a Request | bench |
| ERR-106 | The ESP32 toolchain rejected `return {}` for a roster | closed |
| ERR-107 | The build platform was not pinned | closed |
| ERR-108 | Core dumps can store stack contents in plaintext flash | open |
| ERR-109 | A latest-value queue delivered a sample one period old | closed |
| ERR-110 | The freshness estimate starved rarely polled positions | closed |
| ERR-111 | The experiment engine simulated networks the firmware refuses | closed |
| ERR-112 | The secure deployment guides stated schedule version 3 | closed |
| ERR-113 | Plan::retrySpan had an unguarded index and cppcheck findings | closed |
| ERR-114 | PlatformIO Core 6.1.19 pulls Starlette with published advisories | closed |
| ERR-115 | The first remote CI run failed two jobs | closed |
| ERR-116 | Firmware images embedded the build machine's paths | closed |
| ERR-117 | SF10 Clients can miss the 400-frame first-delivery bound | bench |
| ERR-118 | Algorithm 1 described an SF10 trial the firmware did not start | closed |
| ERR-119 | A stale Beacon copy could lock a reset Client out of its session | closed |
| ERR-120 | A Beacon that missed its launch spent its group's rotation turn | closed |
| ERR-121 | Idle Clients start an SF10 trial and shrink the rotation's groups | superseded |
| ERR-122 | A failed radio reinitialization kept the driver initialized | closed |
| ERR-123 | Two tool checks depended on timing and file encoding | closed |
| ERR-124 | A failed Beacon spent per-position turns | closed |
| ERR-125 | Airtime history and completion charges could be understated | bench |
| ERR-126 | Default-NVS migration could overwrite a newer generation | bench |
| ERR-127 | Record validation and import could miscount deliveries | closed |
| ERR-128 | Release eligibility could use stale heavy verification | closed |
| ERR-129 | A research evidence link resolved to a directory | closed |
| ERR-130 | A duplicate record generated a second application event | closed |
| ERR-131 | HEADER_VALID could timestamp the start of a packet as RX completion | bench |
| ERR-132 | Boot faults and the Client SF policy lacked clear status | bench |
| ERR-133 | A Gateway airtime hold looked like a link stall on the OLED | bench |
| ERR-134 | An uncertain TX start kept only the predicted packet charge | bench |
| ERR-135 | Failed pre-TX standby left an airtime charge | bench |
| ERR-136 | Ambiguous capture identity could produce acceptance evidence | bench |
| ERR-137 | Implicit site RF inputs and duplicate JSON keys | closed |
| ERR-138 | Windows sanitizer compiler and concurrent package setup | closed |
| ERR-139 | Packet overrun headroom | open |
| ERR-140 | MODEL lease aggregate triggered static-analysis warnings | closed |
| ERR-141 | Digital timing edges could pass the measured-airtime gate | bench |
| ERR-142 | Deployment model accepted invalid registry and service inputs | closed |
| ERR-143 | Python provisioning and manifest validation could disagree | closed |
| ERR-144 | RF envelope and fleet configuration could disagree with physical evidence | closed |
| ERR-145 | Stop and reinit can leave a TX charge with only nominal airtime | bench |
| ERR-146 | A slotted SET_TX could dispatch after the deadline check | bench |
| ERR-147 | Durable queue advanced after a failed head removal | bench |
| ERR-148 | Both README equations shared malformed row breaks | closed |
| ERR-149 | Preflash checks allowed destructive identity and session changes | bench |
| ERR-150 | Nominal airtime was reported as deployment cadence | closed |
| ERR-151 | Gateway feasibility budgeted unreachable rosters | closed |
| ERR-152 | Inventory lost the inherited platform pin | closed |
| ERR-153 | The default build could silently select FRESHNESS | closed |
| ERR-154 | Duplicate identities admitted on FIFO restore | bench |
| ERR-155 | Unknown queue settings admitted | closed |
| ERR-156 | Capacity reduction hid pending records | bench |
| ERR-157 | Capacity model failed as a Python module | closed |
| ERR-158 | Concurrent builds lost SCons state | closed |
| ERR-159 | Runtime submission bypassed the attached queue | closed |
| ERR-160 | Radio startup failure blocked durable submission | closed |
| ERR-161 | Unknown Gateway sink result acknowledged DATA | closed |
| ERR-162 | OSV failed on a new advisory with no fixed release. Closed in iteration 091: Pillow left the lock with matplotlib, and the exception is removed | closed |
| ERR-163 | Documents explained the index wrongly and GitHub refused formulas | closed |

## ERR-164 — The freshness model gave all packets of a frame one start time

Severity MEDIUM, host model only. Status CLOSED — VERIFIED on the host.
Iteration 087. The firmware charges each packet at its own launch time and
was correct.

`tools/freshness_model.cpp` passed the frame start to
`AirtimeAccountant::admit` for the Beacon, the Grant and every bitmap, and did
not read the result. Since commit `80700c1` the account refuses a packet that
starts while another is pending, so the model charged only the Beacon. With
16 Clients under the 1 % limit it reported 128 s of Gateway transmit time per
hour instead of at most 36 s.

The model now charges each packet at its slot and stops when a reserved packet
is refused. `test_freshness_model.py` compares one scenario under a duty-cycle
limit with the archive. It fails on the old model.

The archived rows of iteration 058 are older than that commit and charge every
packet at the frame start. With the same charge times, 1,906 of 1,920 rows of
both modes are equal in every column except the host selection times. The mean
age of the other 14 differs by at most 4.95 %; the cause was not examined. The
rerun with slot times keeps the counts, 46 scenarios lower and 2 higher, and
moves the ranges at 1 % duty by at most 1.2 points.
[Before](https://github.com/gedxxe/Adaptive-LoRa/blob/c558ae8/logs/test/iteration-087-model-red.log) ·
[After](https://github.com/gedxxe/Adaptive-LoRa/blob/c558ae8/logs/test/iteration-087-model-green.log) ·
[Archive comparison](https://github.com/gedxxe/Adaptive-LoRa/blob/c558ae8/logs/test/iteration-087-model-archive.log) ·
[Rerun with slot times](https://github.com/gedxxe/Adaptive-LoRa/blob/c558ae8/logs/test/iteration-087-slot-times.log)

## ERR-165 — The host models omitted the firmware transmit reserve

Severity MEDIUM. Status CLOSED — VERIFIED on the host.
Iteration 088, fixed-SF model and experiment engine. Firmware 0.3.0-alpha.1,
wire v7. The firmware was correct.

The firmware admits a frame or packet when the duty window has space for
its airtime plus the 2 s transmit watchdog reserve. The models omitted the
reserve at admission, so they could send more frames under a duty limit.

The fixed-SF model now includes the reserve for the Gateway and Clients.
It charges the actual airtime at transmission end. The option
`--nominal-airtime` runs the previous admission rule. In the experiment
engine, the scenario key `tx_watchdog_reserve` turns on the reserve. Archived
plans default to the setting they used before this change.

The Python suite in `tools/test_freshness_model.py` checks that the reserve
limits the charge to 34 s per hour in a 1 % duty scenario. Iteration 088
repeated the 48 fixed-SF scenarios with seeds 1 to 20, and again after ERR-169.
Freshness Mode has the lower mean age in all 24 scenarios at 1 % duty, by 14.1
to 31.7 %.

Iterations 066, 068, 073 and 076 and the first plan of iteration 088 (baselines)
ran without the reserve. Their values under a duty limit are nominal and are
not comparable with the grid. The second plan repeats the 1 % scenarios of
the first with the reserve.
[Grid rows](https://github.com/gedxxe/Adaptive-LoRa/blob/c558ae8/logs/test/iteration-088-grid-grant-runs.csv.gz) ·
[Grid report](https://github.com/gedxxe/Adaptive-LoRa/blob/c558ae8/logs/test/iteration-088-grid-grant-report.log)

## ERR-166 — The frame admission does not count the software time of its packets

Severity LOW. Status CLOSED — VERIFIED by wire v8 (ADR-111).
Iteration 088, `MulticlientLink` and `RadioDriver`, firmware 0.3.0-alpha.1,
wire v7. Found by reading the source.

In wire v8 each role sends one packet in a frame, and its reservation covers
that packet. No later packet of the frame can be refused. The text below
describes wire v7.

Before a Beacon, `MulticlientLink::sealBeacon` reserves the nominal airtime of
all Gateway packets of the frame plus 2 s. After each packet
`RadioDriver::poll` charges the time from the start call to standby, which is
longer than the nominal airtime. When the credit is only just enough at the
Beacon, the longer charges can leave less than the 2 s reserve for the last
ACK bitmap, and `RadioDriver::transmit` refuses it. A Client that needed that
bitmap ends with an unknown result. By the same source lines, a Client that
sends its Request and all four DATA attempts at SF10 can lose the fourth
attempt.

A host program with the production accountant showed it: with 5.713024 s
available, a group of three and an assumed 2 ms of software time for each
packet, five of six packets were sent. The program is not in the tree. The
charge never exceeds the duty limit. The software time on a board is NOT
MEASURED (B3). No fix in this iteration, because the firmware stays
unchanged.

Test, noted 2026-12-30: No regression test. The packets it concerned left the firmware with wire v7.

## ERR-167 — RF_PROFILE reports a missing profile for a refused record

Severity LOW, diagnostics. Status OPEN.
Iteration 088, `FirmwareRuntime::showRfProfile`, firmware 0.3.0-alpha.1.

When the firmware refuses a role record, the configuration in memory keeps
its defaults, without a profile. `status` then prints
`RF_PROFILE,profile=none` with `reason=rf_profile_missing`, whatever the
cause was. Reproduced on the host with the configuration and compliance
sources, not with the whole runtime: a Gateway record for `ID_920_923` at
22 dBm and 6.0 dBi gives `validity=rf_eirp_exceeds_limit` in the `CONFIG`
line and `rf_profile_missing` in the `RF_PROFILE` line. The radio stays off in
both cases. No fix in this iteration, because the firmware stays unchanged.

## ERR-168 — The cleanup removed the strongest result against the method

Severity MEDIUM, documents. Status CLOSED — VERIFIED.
Iteration 088, commit `b243a8d`.

The cleanup removed the page with the results of iteration 068 and its logs.
The report kept only the sentence that other calendars missed a criterion. In
that model a signed fixed calendar had a lower mean normalized age than both
modes in all eight scenarios with a duty limit. No reviewer of the first two
passes, Claude or Codex, reported the loss. The third pass found it by comparing
the report with `0f961f8`.

The logs came back in `1622b4f`, and the
[report](../research/README.md#9-results) and the README
give the result. Checked in the fourth pass: the restored files are byte-identical
to `0f961f8`, and the means calculated from `runs.csv.gz` of both plans equal the
values in the report. The old page stays in
`git show 0f961f8:docs/research/DUTY_LIMITED_MODE.md`.
[Summary](https://github.com/gedxxe/Adaptive-LoRa/blob/c558ae8/logs/test/iteration-068-duty-initial-summary.log) ·
[Second summary](https://github.com/gedxxe/Adaptive-LoRa/blob/c558ae8/logs/test/iteration-068-duty-adaptive-summary.log)

## ERR-169 — The fixed-SF model let a Client without a Grant send DATA

Severity HIGH for the results, host model only. Status CLOSED — VERIFIED on the
host. Iteration 088, `tools/freshness_model.cpp`. The firmware is correct.

A Client that missed the Grant has no DATA slot. The firmware Client returns to
waiting for the next Beacon, and the Gateway may offer it a retry that it cannot
use. In the model a Client that sent a Request, missed the Grant and then heard
an ACK bitmap with its retry bit sent DATA in the retry round. The model
therefore delivered samples that the firmware does not deliver.

The fault is in the file since `173ec88`. It affects the grids of iterations
058, 087 and 088 and every number taken from them. The experiment engine keeps
the Clients that heard the Grant in `heardGrant`, and `HOST_SM` runs the
firmware code, so their results do not change. The fourth pass of iteration 088
found it by reading the model beside the Client code.

Fix: `3f87084`. The model allows retries only for Clients that heard the Grant
and stops with an error if a Client without a Grant would send. All 48 scenarios
were run again with seeds 1 to 20 and all rules.

| Freshness Mode against Rotation Mode | Before | After |
|---|---:|---:|
| Lower, higher, inconclusive mean age | 46, 2, 0 | 46, 1, 1 |
| Reduction where it is lower | 4.1 to 28.4 % | 5.8 to 31.7 % |
| Longest wait for a poll at 1 % duty | 15.2 h | 16.2 h |

The report, the claims and the figures use the new grid, and
`tools/test_freshness_model.py` compares the model with its rows. The old grid
of iteration 088 is in Git at `4b41827`.
[Grid rows](https://github.com/gedxxe/Adaptive-LoRa/blob/c558ae8/logs/test/iteration-088-grid-grant-runs.csv.gz) ·
[Grid report](https://github.com/gedxxe/Adaptive-LoRa/blob/c558ae8/logs/test/iteration-088-grid-grant-report.log)

## ERR-170 — The Gateway spent its hourly airtime in the first minutes

Severity HIGH. Status FIXED — UNVERIFIED. Iteration 089, wire v7 on every image
with a duty-cycle limit, fixed with wire v8.

Expected: frames spread over the hour. Observed in the model at 1 % duty: the
Gateway sent a frame every 15 s until its account was empty and was then silent
for about 205 frames, 51 min. The account was correct, but nothing spread the
frames. Data taken during the silence were up to an hour old at the next poll.

Fix: `Pacer` in `src/common/protocol/demand_schedule.h` gives the next Beacon a
frame that keeps the mean airtime within the limit (ADR-112). The account still
checks every packet. In the [planned study](../research/README.md#9-results) the
same schedule without the spacing had much older data.

Check: `python -m tools.v8_study`, arm `no-pacing`, and `test_beacon_frame`. A board
has to show the spacing on air (B1).

## ERR-171 — A new Client could start with few boot numbers left

Severity HIGH. Status CLOSED — VERIFIED. Iteration 089, `SecureLink` in the first
version of wire v8, before any release. Found while the threat model was written.

Expected: a Client can restart for its whole life. Observed in the source: the
20-bit reset counter started at a random value in its whole range. After the last
value the Client never sends again until it gets new credentials. One Client in a
thousand would have had about 1,000 resets left, less than three years with one
power cycle a day.

Fix: the random start lies in the lower half, so at least 524,000 resets remain.

Check: `new_counter_leaves_room_for_half_a_million_resets` in
`test_wire_v8_security`.

## Evidence of ERR-172 to ERR-208

The C++ tests that these entries name passed in the complete native runs of `2c4a563`, exit code 0, in [Adaptive Mode](../../logs/test/iteration-089-final-native.log) and [Rotation Mode](../../logs/test/iteration-089-final-native-rotation.log). From there to `f148d99` only a comment in `src/` and the archive of the fourth study changed. [GCC 14.2 syntax check](../../logs/test/iteration-089-final-gcc.log) of `f148d99`, exit code 0. [Address and undefined-behavior sanitizers](../../logs/test/iteration-089-final-sanitizers.log) of `f148d99` in Adaptive Mode, exit code 0. [Python tests](../../logs/test/iteration-089-final-python.log) of `ea6251b`, exit code 0.

## ERR-172 — GCC rejects the native wire-v8 build

Severity HIGH. Status CLOSED — VERIFIED. Iteration 089, wire v8 review.

GCC 14.2 rejects a Beacon length comparison between `size_t` and `int` under `-Werror`. It also rejects the empty initializer assignment in the Beacon test.

Fix: `0e94b98` compares lengths as `size_t` and assigns an explicit `Beacon{}`.

Check: Compile `secure_link.cpp` and `test_beacon_frame` with GCC and `-Werror`. The reviewer compiled 214 files with GCC 14.2 after the fix, with zero failures. CI GCC 13.3 was not tested in that review.

Correction, 2026-12-27: the fault came back. The fixes `1eaee47` and `9c41d61` passed `{}` as the body of `sealBeacon` in `test_wire_v8_pair` and `test_runtime`, which GCC 14.2 rejects and Apple Clang accepts. Fix: `4b62d6f` names `beacon_frame::Beacon{}` in both. Check: 61 files of `f148d99` in both scheduling modes, 122 compilations with GCC 14.2 and `-Werror`, 0 failures. This was a syntax check. GCC 13.3 is not tested.

## ERR-173 — The Client searches and restarts before paced Beacons are due

Severity HIGH. Status FIXED — UNVERIFIED. Iteration 089, wire v8 review.

SEARCH assumed a Beacon every 15 s. Recovery used a fixed 120 s deadline, although a healthy 1 % run can space Beacons 135 s apart. The host channel reproduced the resulting delivery drop.

Fix: `1eaee47`, `9c41d61` and `3780df4` share the observed Beacon pace. SEARCH waits through two expected Beacons. LINK_LOST waits through three and at least 120 s. The regional upper bound applies until a gap is known.

Check: `search_and_display_follow_an_observed_beacon_pace` and `radio_supervisor_waits_for_the_observed_beacon_pace`. In the loss-free 1 % host channel, 24, 28 and 32 Clients delivered 860, 996 and 1,130 new records in 40 Beacons.

## ERR-174 — An early slot stays empty after an ACK

Severity HIGH. Status FIXED — UNVERIFIED. Iteration 089, wire v8 review.

Flash removal and RAM handoff shared one write gate. The first slot opens 340 ms after the Beacon, inside the flash guard, so a backlogged Client skipped a slot.

Fix: `8b517ed` hands off a RAM record inside the duplicate window and defers the durable pop to a write window.

Check: `durable_ack_hands_off_inside_read_only_window` and `durable_handoff_preserves_the_gateway_duplicate_window`. The loss-free host runtime filled all 108 usable backlog slots. Board flash timing is NOT MEASURED.

## ERR-175 — A large record sequence gap blocks delivery

Severity HIGH. Status FIXED — UNVERIFIED. Iteration 089, wire v8 review.

Refused samples consume sequence numbers. At a gap of 32,768, serial ordering treated a new FIFO head as stale and the Client retried it indefinitely.

Fix: `54fa55d` starts a new window for a record outside the 32-number window and preserves sequence gaps. The full-wrap ambiguity remains documented in [operational limits](OPERATIONS.md#operational-limits).

Check: `queue_head_recovers_after_half_a_sequence_range_is_skipped` and `record_filter_restarts_only_the_stream_that_jumps`.

## ERR-176 — An empty unframed record blocks the queue

Severity MEDIUM. Status CLOSED — VERIFIED. Iteration 089, wire v8 review.

The queue accepted a zero-byte unframed entry that the port could not load. The replacement API also accepted an empty value.

Fix: `b18ad51` refuses empty unframed records at submission and restore, and refuses empty port replacements.

Check: `unframed_queue_and_port_refuse_empty_records` and `empty_unframed_record_cannot_be_restored`.

## ERR-177 — The unanswered counter changes the SF10 probe cadence

Severity MEDIUM. Status CLOSED — VERIFIED. Iteration 089, wire v8 review.

At saturation the counter alternated between 254 and 255. SF10 then appeared every second probe instead of every third.

Fix: `fa62b3e` wraps the counter from 255 to 250, preserving its phase modulo two and three.

Check: `probe_cadence_survives_the_unanswered_counter_wrap`.

## ERR-178 — The console probe exceeds a provisioned ceiling

Severity LOW. Status CLOSED — VERIFIED. Iteration 089, wire v8 review.

The console always submitted 26 B before the record header. A valid 16 B ceiling refused the probe.

Fix: `fae11b2` sizes the probe from the configured ceiling.

Check: `console_probe_fits_the_configured_application_ceiling`.

## ERR-179 — Peer DATA increments the Client authentication counter

Severity LOW. Status CLOSED — VERIFIED. Iteration 089, wire v8 review.

A listening Client passed ordinary peer DATA to Beacon inspection and counted its rejection as a failed authentication.

Fix: `3e1cb9c` checks packet type before inspecting a Beacon. A packet that claims to be a Beacon still counts if inspection fails.

Check: `client_counts_failed_beacons_but_ignores_peer_data`.

## ERR-180 — Rotation uses the spare-frame correction on a full frame

Severity HIGH. Status CLOSED — VERIFIED. Iteration 089, wire v8 review.

Rotation stopped filling at the first slot that did not fit and left the spare flag set even when omitted Clients had priority.

Fix: `db5849f` checks the whole omitted suffix in the firmware and model. The Rotation roster remains a prefix.

Check: `rotation_checks_priority_past_the_first_omitted_client`.

## ERR-181 — Client airtime refusal looks like a missed DATA packet

Severity MEDIUM. Status FIXED — UNVERIFIED. Iteration 089, wire v8 review.

When DATA frame admission refused transmission, the Client skipped its slot without identifying the reason in its capture.

Fix: `b3b7c61` logs `V8_DATA_TX` with `result=airtime_wait` and identifies the scheduled transmission.

Check: `client_airtime_refusal_preserves_sample_and_applies_sampler_hint`.

## ERR-182 — Receive errors hide missed polls

Severity HIGH. Status FIXED — UNVERIFIED. Iteration 089, wire v8 review.

CRC and packet rejection paths cleared receive readiness even when the radio had been ready. The slot was logged as `not_heard`, so adaptation and reachability missed the unanswered poll.

Fix: `d82d674` and `47a0b0c` retain receive coverage for CRC errors and unusable packets. Actual receive failures still invalidate it.

Check: `crc_failure_counts_as_an_unanswered_poll` and `unusable_packets_count_as_unanswered_polls`.

## ERR-183 — Beacon launch jitter moves the Client time reference

Severity HIGH. Status FIXED — UNVERIFIED. Iteration 089, wire v8 review.

Using every accepted arrival to set the next reference let repeated timing differences accumulate until valid Beacons fell outside the receive window.

Fix: `c834411` limits forward motion of a continuous reference to 100 ppm of the elapsed frame gap. Slot timing still uses the actual Beacon completion.

Check: `beacon_reference_tracks_drift_but_not_launch_jitter`. Relative drift on boards is NOT MEASURED.

Correction, 2026-12-27: the fix stops the accumulation of launch jitter, not of a deliberate delay. A relay can still move the reference by 100 ppm of the elapsed time ([RR7](THREAT_MODEL.md#residual-risks)). Check: `relayed_beacons_shift_the_reference_slowly_and_the_client_recovers`.

## ERR-184 — Losing an anchor disables Beacon order checks

Severity MEDIUM. Status FIXED — UNVERIFIED. Iteration 089, wire v8 review.

Radio recovery or anchor expiry removed the timing reference and bypassed the frame-order check for the current session.

Fix: `b705a50` checks the remembered frame order even without an anchor.

Check: `beacon_order_survives_losing_the_radio_anchor`.

## ERR-185 — An unconfirmed anchor delays a live Gateway session

Severity MEDIUM. Status FIXED — UNVERIFIED. Iteration 089, wire v8 review.

After a Client reset, the stored floor alone cannot date a Beacon from the last confirmed session. The provisional anchor then enforced the minimum interval for a confirmed anchor and refused a newer live session.

Fix: `9c41d61` applies that minimum interval only to a confirmed anchor. The stored floor and signature checks still apply.

Check: `nearby_session_change_requires_a_confirmed_anchor_to_wait`.

## ERR-186 — The SF correction remains too optimistic after a link weakens

Severity HIGH. Status FIXED — UNVERIFIED. Iteration 089, wire v8 review.

A good link accumulated a correction of minus 8 dB. When the link weakened, that correction kept choosing a low SF despite sustained loss.

Fix: `5964680` sets the lower correction bound to minus 4 dB.

Check: `link_recovers_after_a_sustained_snr_drop`. Recovery on air is NOT MEASURED.

## ERR-187 — The far hint becomes an exact due time

Severity MEDIUM. Status CLOSED — VERIFIED. Iteration 089, wire v8 review.

The scheduler treated a saturated hint of 255 as a deadline. A long-period Client was treated as due before its sample existed.

Fix: `0323bbe` uses learned demand for hints of 255. The slow-reporting reachability limit remains documented in [operational limits](OPERATIONS.md#operational-limits).

Check: `far_hint_uses_the_learned_rate`.

## ERR-188 — Fixed TDMA spends its DATA slots only after a Beacon

Severity HIGH. Model comparison. Status CLOSED — VERIFIED. Iteration 089, wire v8 review.

The model gated fixed TDMA DATA on Gateway Beacon airtime. This coupled the fixed calendar to control airtime and lowered its offered service at 1 %.

Fix: `485dd04` runs fixed slots between synchronization Beacons and retains a gated control. `c407800` includes holdover in the study scenarios.

Check: `test_fixed_tdma_keeps_its_calendar_between_duty_paced_beacons`. The third study archive uses the new baseline.

## ERR-189 — The model omits lost sample numbers and accepts undersized records

Severity HIGH. Model comparison. Status CLOSED — VERIFIED. Iteration 089, wire v8 review.

Stock FIFO rejection did not consume a sample number in the model. This changed the input to rate learning. The v8 model also admitted records shorter than the firmware header.

Fix: `ebe0a0c` counts refused samples in the stock FIFO cells. `9a4eeb3` enforces the record header minimum.

Check: `test_stock_fifo_counts_refused_samples` and `test_v8_payload_must_hold_a_record_header`.

## ERR-190 — A smaller registry forgets revocations

Severity MEDIUM. Status CLOSED — VERIFIED. Iteration 089, wire v8 review.

Provisioning discarded the revocations of Clients outside the smaller registry. Expanding it could reinstate an ID without the operator requesting reinstatement.

Fix: `76ba50a` retains earlier revocations across registry changes.

Check: `test_a_revocation_survives_a_smaller_registry`.

## ERR-191 — The bench capture omits delivery counters needed for scoring

Severity MEDIUM. Status CLOSED — VERIFIED. Iteration 089, wire v8 review.

The success check needs the final DELIVERY counters, but capture requested only status.

Fix: `cf2fa1c` requests final health from each board.

Check: `test_final_health_lines_do_not_disturb_the_scorer` and `test_final_metadata_failure_leaves_running_marker`.

## ERR-192 — The timing procedure allows DATA to end after slot close

Severity LOW. Status CLOSED — VERIFIED. Iteration 089, wire v8 review.

The procedure allowed 80 ms after nominal completion. The Gateway can close the DATA slot at the announced ceiling airtime plus the 60 ms launch window.

Fix: `31b27dd` records the 60 ms closing deadline and preserves the separate packet receive tolerance.

Check: Compare the P3 completion row with `MulticlientLink::gatewaySlot()` and `calendar_equals_reserved_parts_for_all_data_sfs`. Board timing is NOT MEASURED.

## ERR-193 — The slot guard guidance points at the earlier calendar

Severity LOW. Status CLOSED — VERIFIED. Iteration 089, wire v8 review.

The old `kSlotGuardUs` name could be read as the v8 slot length allowance. The consistency check missed some pages that described the v8 allowance.

Fix: `4141a5b` names the v8 allowance and connects it to the guide and checker.

Check: `test_documented_limits_are_those_of_the_firmware`.

## ERR-194 — A CI gate can pass without running a test

Severity MEDIUM. Status CLOSED — VERIFIED. Iteration 089, wire v8 review.

PlatformIO can exit successfully when a filter matches no test suite. The checker also missed workflow suite and build names supplied as variables.

Fix: `38c8bb4` requires a nonzero case count. `4141a5b` checks workflow names.

Check: `test_a_workflow_names_existing_builds_and_suites`. The zero-case command now fails the workflow summary check.

## ERR-195 — The claim checker accepts counts that differ from the report

Severity MEDIUM. Status CLOSED — VERIFIED. Iteration 089, wire v8 review.

The report and claims could disagree on the status or count of v8 hypotheses while the claims check still passed.

Fix: `9f1a918` compares status and counts against the archived report.

Check: `test_claims` in `tools/test_v8_tables.py`.

## ERR-196 — The regional report still calculates the wire-v7 calendar

Severity LOW. Status CLOSED — VERIFIED. Iteration 089, wire v8 review.

The regional profile tool printed old slot capacities and airtimes after the firmware moved to wire v8.

Fix: `8a4a3f8` reports wire-v8 capacities and load.

Check: `test_report_has_limits_sources_and_offered_load_for_every_profile`.

## ERR-197 — A Client stays at a too low SF when the assumed thresholds are wrong

Severity HIGH. Status FIXED — UNVERIFIED. Iteration 089, wire v8, second review.

The SF rule ignored a run of more than two unanswered polls. After a good link had lowered the correction to minus 4 dB, a lasting drop could need two SFs more than the rule chose. SF7 and SF8 then failed twice each, SF9 answered, and nothing counted. With real thresholds 2 and 4 dB above the assumed ones, 17 and 25 of 32 Clients stayed above 60 % loss in a model at the 1 % limit. ERR-186 had been checked with exact thresholds only.

Fix: `b11cdcd` counts a longer run as two unanswered polls. The model then shows no such Client for errors of minus 4 to plus 4 dB. The bound of minus 4 dB stays, because minus 8 dB raised the age by 4 % with drifting links.

Check: `link_recovers_from_a_drop_with_wrong_thresholds`. Real thresholds are NOT MEASURED.

## ERR-198 — A store that refuses first bypasses the schedule and the counters

Severity MEDIUM. Status CLOSED — VERIFIED. Iteration 089, wire v8, second review.

The guide lets a slow application return `REFUSED`, commit the record, and return `DUPLICATE` for its repeat. After the refusal the Gateway waited for the next sample time, although the record still waited. It did not count the `DUPLICATE` as a sample, so the Client kept the initial report rate and an age since the start, and `app_accepted` and `app_persisted` stayed 0.

Fix: `d7e2445` makes a refused Client due in the next frame. The first `DUPLICATE` of a record that the Gateway had not counted updates age and rate and counts as accepted and stored. Later repeats count as `record_duplicates`.

Correction 2026-12-27: `d7e2445` found an uncounted record by its stream and number. A repeat from the previous stream, which the RAM filter answers, then counted as stored without a write, and a refused record 32,768 or more ahead stayed uncounted. The Gateway now keeps the identity of the last refused record of each Client. Only a `DUPLICATE` for that identity counts as accepted and stored.

Check: `deferred_store_counts_a_record_once_and_polls_for_it_again`, `repeat_of_an_accepted_record_is_not_a_stored_record` and `duplicate_sink_result_acknowledges_data`.

## ERR-199 — The link misjudges the time without reception

Severity MEDIUM. Status FIXED — UNVERIFIED. Iteration 089, wire v8, second review.

Three cases. A Client took the distance between two received Beacons as the pace of the Gateway, so lost Beacons extended the wait for `LINK_LOST` and the radio restart, up to 30 min in one example. Before its first loop a link counted the time since boot, so a restart hold of 240 s ended in `LINK_LOST`. A packet that ended just before a DATA slot left the receiver marked as ready, so a late rearm counted as an unanswered poll.

Fix: `9aa1fca` limits the learned pace to the longest spacing of the profile, starts the wait at the first loop, and needs a new receive start after such a packet.

Check: `lost_beacons_do_not_stretch_the_loss_deadline`, `radio_supervisor_tolerates_single_long_gaps_and_caps_the_pace`, `beacons_are_not_missing_before_the_radio_has_listened` and `late_rearm_after_an_early_packet_is_not_an_unanswered_poll`. Loop delays on a board are NOT MEASURED.

## ERR-200 — Each retry of a refused sample uses a record number

Severity MEDIUM. Status CLOSED — VERIFIED. Iteration 089, wire v8 review.

`submitPayload` took a new number before it refused a sample. An application that tried again as the page says distorted the learned report rate. After 65,529 refusals a number that was still in the FIFO was used again. The Gateway took the new sample for a duplicate, and a restart stopped with `delivery_restore_failed`.

Fix: `e42de42` uses a number only for an admitted sample. `skipSample` counts a sample that is given up, by at most 32,000 numbers in one gap. A number that is still in the FIFO is passed over.

Check: `refused_retries_use_no_record_number`, `queued_record_number_is_never_used_twice` and `record_numbers_count_samples_not_submit_calls`.

## ERR-201 — The single-sample page asks for a second submission

Severity MEDIUM. Status CLOSED — VERIFIED. Iteration 089, wire v8 review.

The integration page told the application to submit an unconfirmed sample again. The link already repeats it, so the copy became a new record and the Gateway application received the measurement twice.

Fix: the English and Chinese pages say that `MISSING` and `UNKNOWN` are not final and that only a Client reset loses the sample.

Check: `single_sample_is_repeated_by_the_link_until_acknowledged`.

## ERR-202 — The scorer reads an airtime wait as a privacy fault

Severity MEDIUM. Status CLOSED — VERIFIED. Iteration 089, wire v8 review.

The line that ERR-181 added carries the field `session`, which the privacy check did not know. A Client writes it for each slot of its first hour, so every `reset-client` run at 1 % failed `log_privacy`.

Fix: `tools/bench_acceptance.py` accepts a numeric `session` in `V8_DATA_TX` with `result=airtime_wait` and in no other event.

Check: `test_a_client_that_waits_for_airtime_passes_privacy`.

## ERR-203 — A board without power ends the capture of all boards

Severity MEDIUM. Status CLOSED — VERIFIED. Iteration 089, wire v8 review.

A board that loses its USB power closes its serial port. `capture_bench.py` then stopped every stream, so the tests that switch a board off could not be recorded. A log that ended in the middle of a `V8_SLOT` line could not be joined.

Fix: The capture records the gap, goes on with the other boards and opens the port again. It marks the run, and the scorer refuses it. `capture_join.py` leaves out a line that was cut.

Check: `test_a_board_without_power_does_not_end_the_capture_of_the_others` and `test_command_line_writes_a_new_csv_only`. A real port that closes and returns is NOT MEASURED.

## ERR-204 — The A4 limit does not follow the Beacon spacing

Severity MEDIUM. Status CLOSED — VERIFIED. Iteration 089, wire v8 review.

Since ERR-173 a Client waits for three Beacons at the observed spacing, 225 to 405 s at 1 %. The scorer still required `LINK_LOST` within 135 s and accepted an outage of 180 s.

Fix: The file of the fault tests names `beacon_spacing_ms`. The scorer allows three spacings, at least 120 s, plus one frame, and requires an outage of that length.

Check: `test_a4_limit_follows_the_beacon_spacing`.

## ERR-205 — The Gateway shows LAST STALE between paced Beacons

Severity LOW. Status CLOSED — VERIFIED. Iteration 089, wire v8 review.

The Gateway measured the age of the last DATA in frames of 15 s. At 1 % a pair has DATA every 75 s, so a working Gateway showed `LAST STALE` for 60 % of the time in a host run.

Fix: The Gateway uses the spacing of its own Beacons, as the Client does since ERR-173. The value reaches only the display and `status`.

Check: `gateway_freshness_follows_the_beacon_spacing`, which failed before.

## ERR-206 — The help command loses log lines

Severity LOW. Status CLOSED — VERIFIED. Iteration 089, wire v8 review.

`help` wrote 19 lines into the queue of 16 lines at once. The last three were lost and `log_dropped` rose, which is a stop condition of a bench run.

Fix: The runtime writes one line of the list in each loop, and only into an empty log queue.

Check: `help_prints_every_command_and_drops_no_line`, which failed before.

## ERR-207 — The ALOHA baseline waits too long and sends without power

Severity HIGH. Model comparison. Status CLOSED — VERIFIED. Iteration 089, wire v8, second review.

Two faults made the ALOHA arm of the first three studies differ from a fair baseline. Each Client waited a random time of up to one reporting period before it sent, which kept the mean normalized age at 1.0 or above. A Client also sent while it had no power or was still starting, and these packets disturbed those of other Clients. `H3` of these studies compares with this baseline.

Fix: `1fbb2c4` makes the longest wait a setting, and `749b2a7` and `6e635ad` select 20 s on test seeds 61 to 65. `465b0c0` stops transmissions without power and ends a packet when the power fails. `2d7a6df` applies the same power limits to the scheduled arms and to the wire-v7 baselines. The fourth study uses these corrections.

Check: `test_aloha_delay_can_be_zero_and_defaults_to_a_period`, `test_aloha_power_loss_stops_airtime_and_interference`, `test_aloha_cannot_launch_during_boot` and `test_wire_v7_does_not_request_after_losing_power`.

## ERR-208 — Fixed TDMA loses its first slot after a sync

Severity MEDIUM. Model comparison. Status CLOSED — VERIFIED. Iteration 089, wire v8, second review.

The model held the fixed calendar to the rule of the firmware, which waits for a second consistent Beacon before it uses an announced slot. The fixed calendar needs only the time, so it lost one slot after each new sync.

Fix: `bc522be` lets both fixed calendars use the slot of the first accepted Beacon. The wire-v8 firmware arms still wait for the second one. The fourth study uses this correction.

Check: `test_only_fixed_tdma_uses_the_first_v8_sync_slot`.

## ERR-209 — A store that keeps refusing makes healthy Clients look unreachable

Severity MEDIUM. Status CLOSED — VERIFIED. Iteration 089, wire v8, third review.

Since ERR-198 the Gateway expected a refused Client in the next frame. An unconfirmed Client gets no ACK and waits longer after each try, up to 16 frames. The Gateway counted these waits as unanswered due polls. After a Gateway start with a store that refused for 30 min, a host model of eight Clients without packet loss showed `LINK_LOST` in 48 of 120 frames, first after 6.5 min. With one Client the SF correction rose to +8 dB.

Fix: `multiclient_link.cpp` sets the due time to the next frame only for a confirmed Client. For an unconfirmed one it uses the learned report rate.

Check: `refusing_store_does_not_make_unconfirmed_clients_unreachable`, which failed before. One Beacon confirms at most six unconfirmed Clients, so others can wait another 16 frames after the store accepts.

Remaining limit: a Client with a high learned rate that restarts while the store refuses can still look unreachable, because its learned rate makes the skipped polls due. In the same model a Client with a sample in each frame was unreachable in 20 of 60 frames, and its SF correction reached +8 dB.

## ERR-210 — A receiver that opens just before the slot is logged as not heard

Severity LOW. Status FIXED — UNVERIFIED. Iteration 089, wire v8, third review.

Since ERR-199 a packet that ends before a DATA slot clears the mark of a ready receiver, and only a later loop before the slot start set it again. If the receiver opened in time but the next loop ran after the slot start, a silent Client gave `not_heard`. The SF rule and the demand estimate then missed an unanswered poll.

Fix: `multiclient_link.cpp` also sets the mark when the receive start succeeds, if the SF is that of the slot and the clock read afterwards is not past the slot start.

Check: `rearm_just_before_the_slot_counts_without_another_loop`, which failed before. A receive start after the slot start still does not count. The delay on a board is NOT MEASURED.

## ERR-211 — The scorer fails a good run in which a record is sent again

Severity MEDIUM. Status CLOSED — VERIFIED. Iteration 089, wire v8, third review.

The scorer required an `APP_PAYLOAD` line for every received DATA. A Client that is reset before its ACK, or that misses the Beacon with the ACK, sends the record again. The Gateway acknowledges the repeat and does not hand it over again. In host runs of a pair without loss, 9 of 10 reset times failed `application_delivery`. P5 also waited for an `APP_PAYLOAD` that a repeat never writes.

Fix: A repeat counts if an earlier delivery explains it and it reaches the application no second time. The DATA before it passes if the Client did not receive the Beacon. A Beacon without the ACK, a repeat without a delivery and a new record without `APP_PAYLOAD` fail.

Check: `test_a_repeat_counts_only_after_an_earlier_delivery`, `test_a_repeat_at_the_start_of_a_capture_is_left_out` and the host capture `host-repeat`, on which the old scorer fails. A board run is NOT MEASURED.

## ERR-212 — The bench profile leaves slots empty on a perfect link

Severity MEDIUM. Status CLOSED — VERIFIED. Iteration 089, wire v8, third review.

The queue sends a record before the flash removal of the older one only if its number is less than 32 higher (ERR-174). With a sample every 3 s and a Beacon every 75 s one empty slot raises the step to 50, which empties a later slot again. A host pair without loss left 9 of 73 slots empty, and 25 of 128 with 64 registered Clients. The range test counted them as loss.

Fix: The profiles of the runbook and of the conformance test use `interval_ms` 10,000. `bench-pair.json` keeps 3000, because its profile sends every 15 s. The pages name the queue as a reason for an unsent slot and leave out the first ten frames. The firmware and its default of 3000 did not change.

Check: The same host pairs with 10,000 left 2 slots empty, both in the first ten frames, with 1 and with 64 registered Clients. These runs are not in the repository. A board run is NOT MEASURED.

Test, noted 2026-12-30: No regression test. The host runs behind the check are not in the repository.

## ERR-213 — The replay refuses the log of a good conformance run

Severity LOW. Status CLOSED — VERIFIED. Iteration 089, wire v8, third review.

The page said to start the capture and then to press RESET. If the Gateway was already sending, the log began in the middle of the old session. `test_schedule_replay` then reported a difference that looks like a fault of the board.

Fix: RESET comes first and the capture starts within the silent hour. For a profile without one the page says to hold RESET while the capture starts.

Check: A host log in the old order failed the replay, and three in the new order gave 0 differences in 134 frames each. Holding RESET is not tried on a board.

## ERR-214 — Two bench times come from a line that can be wrong or missing

Severity LOW. Status CLOSED — VERIFIED. Iteration 089, wire v8, third review.

A4 took the Beacon spacing from the Gateway log. A Client that lost a Beacon has learned a longer spacing, up to 135 s, and reports `LINK_LOST` later than the limit allowed. The conformance test took the start of the Client from its BOOT line, which can be lost because the serial chip has no power either.

Fix: A4 takes the spacing from the `V8_BEACON_RX` lines of the Client, and the scorer accepts at most 135 s. The start time comes from `uptime_us` of the Client.

Check: `test_a4_limit_follows_the_beacon_spacing`. The missing BOOT line is NOT MEASURED.

## ERR-215 — Two baselines of the study do not have their best setting

Severity HIGH. Model comparison. Status CLOSED — VERIFIED. Iteration 089, wire v8, third review.

The first four studies tuned only the delay of ALOHA. Its SF was always the largest that any Client needs, mostly SF10. With SF9 its age in the selection cells of the fourth plan is 23 % lower. On 40 other seeds it was then younger than Adaptive Mode in four of the six cells at 1 %. The fixed calendar used the lowest SF with 3 dB of margin and not the best one. With one SF more, its ratio with drifting links went from 1.98 to 0.99. The report of the fourth study called these SFs the best ones.

Fix: `d5372fe` adds `fixed_link_step` to the engine. `663f383` selects the SF and the delay of ALOHA and the SF step of the calendar for each scenario on test seeds 61 to 65. The settings before stay as reference arms outside the hypotheses.

Check: `python -m tools.v8_study ENGINE --out DIRECTORY --select` repeats the table `TUNED`. The fifth study uses it.

## ERR-216 — Most frames stay empty under a transmit-time limit

Severity HIGH. Protocol. Status CLOSED — VERIFIED. Iteration 090, wire v8.

At a limit of 1 % a Beacon went out every five to nine frames, and a frame without a Beacon carried no DATA. A fixed calendar then had the younger data in all six scenarios of the fifth study.

Fix: Wire v9: one Beacon holds the slots of all frames until the next one (ADR-114, ADR-118).

Check: In `MODEL` the age at 1 % is 0.57 to 0.73 times that of wire v8. [Map](../../logs/test/iteration-090-wire-v9-map.csv)

Test, noted 2026-12-30: `a_span_of_one_minute_serves_every_known_sample` in `test_wire_v9_pair` covers slots in the frames of a span that have no Beacon.

## ERR-217 — A board stays silent for one hour after each reset

Severity MEDIUM. Airtime account. Status CLOSED — VERIFIED. Iteration 090, wire v8.

The account did not know what the board had sent before the reset, so it charged the full limit.

Fix: The account starts empty and earns airtime at a constant rate (ADR-115). An update from older firmware still needs one silent window.

Check: `boot_refill_and_refunds_are_exact` and `exact_window_check_with_resets_and_aborts`. The limit holds in every window. [Proof](../research/README.md#airtime-account)

## ERR-218 — A radio restart ends the session of a Client

Severity MEDIUM. Client link. Status CLOSED — VERIFIED. Iteration 090, wire v8 and v9 in development.

A Client that missed three Beacons restarted its radio and also dropped its time reference and its confirmed session, although its clock had not stopped.

Fix: The reference stays. It goes only if the Client refused a newer Beacon of the same session (ADR-117).

Check: `restart_after_beacons_at_a_wrong_time_drops_the_reference` and the virtual bench (`test_virtual_bench`).

## ERR-219 — Losses raise the SF too far

Severity MEDIUM. SF rule. Status CLOSED — VERIFIED. Iteration 090, wire v8 and v9 in development.

The thresholds could fall by 4 dB after answers, so the next loss came on a link without margin. A long span counted as busy time and used the small step.

Fix: At most 1 dB down, and a span longer than two frames uses the large step (ADR-117).

Check: 5 % younger data on development seeds (`MODEL`). The step sizes are not checked on recorded links.

Test, noted 2026-12-30: `test_sf_rule` in `tools/test_research_sync.py` pins the lower bound of −1 dB. No test covers the step after a long span alone.

## ERR-220 — One shared pause can keep a Client out of the network

Severity HIGH. First contact. Status CLOSED — VERIFIED. Iteration 090, wire v9 in development.

Collisions in open slots also delayed the first DATA in a table slot. One of 128 Clients had no session for a whole test on a channel without loss.

Fix: Table slots and open slots have separate pauses.

Check: `full_secure_registry_serves_and_confirms_all_128_clients`.

## ERR-221 — A Beacon that never went on air leaves a whole span empty

Severity MEDIUM. Gateway link. Status CLOSED — VERIFIED. Iteration 090, wire v9 in development.

The Gateway waited for the next span after a failed start of the transmitter.

Fix: It sends the Beacon again in the next frame.

Check: `missed_beacon_launch_keeps_the_rotation_cursor`.

## ERR-222 — Delivered records keep their places in the flash queue

Severity HIGH. Client queue. Status CLOSED — VERIFIED. Iteration 090, wire v8 and v9 in development.

The queue removed records only from its front. Delivered records behind an open one stayed until eight places were full, and new samples were refused. With lost Beacons the data of the complete firmware were up to 2.6 times as old as in the model.

Fix: One write removes all delivered records and can add the new one.

Check: `span_queue_removes_every_acked_record_with_one_write` and [`compare_bench_model.py`](../../tools/compare_bench_model.py).

## ERR-223 — The newest record waits behind older ones

Severity MEDIUM. Client queue. Status CLOSED — VERIFIED. Iteration 090, wire v8 and v9 in development.

The newest record went first only if no DATA waited for its acknowledgment. Without the flash queue a newer sample was refused while the old one waited.

Fix: The newest record goes first in every slot, and a newer sample replaces the old one (ADR-116).

Check: `ordered_queue_sends_newest_then_oldest_and_refuses_when_full` and `queue_matches_its_reference_model`.

## ERR-224 — New Clients wait up to 20 minutes for their confirmation

Severity MEDIUM. First contact. Status CLOSED — VERIFIED. Iteration 090, wire v9 in development.

The Beacon kept room for one tag echo, although the size calculation allowed six.

Fix: Up to six echoes, one while a Client has waited for more than 16 Beacons.

Check: `simultaneous_new_boots_wait_for_omitted_echoes` and the virtual bench.

## ERR-225 — A replayed Beacon can end the session of a Client

Severity MEDIUM. Security. Status CLOSED — VERIFIED. Iteration 090, wire v9 in development.

A refused old Beacon counted as a sign of a wrong time reference. With three lost Beacons the Client then dropped its session.

Fix: Only a newer Beacon that does not fit the reference counts.

Check: `stale_beacon_after_a_reset_cannot_lock_out_the_live_session` and `restart_after_beacons_at_a_wrong_time_drops_the_reference`.

## ERR-226 — A record can be delivered twice after an outage

Severity MEDIUM. Gateway record filter. Status CLOSED — VERIFIED. Iteration 090, wire v9 in development.

The filter had one window of 64 numbers for each Client. After an outage the newest number was far ahead of the waiting records, and after two power cycles an old record looked new.

Fix: Four windows for each Client. The one used longest ago goes first.

Check: `record_filter_accepts_backfill_without_moving_the_window` and `record_filter_keeps_the_previous_stream_after_a_client_restart`.

## ERR-227 — The study engine differs from the firmware in the open slots

Severity MEDIUM. Model. Status CLOSED — VERIFIED. Iteration 090, wire v9 in development.

A review found that the engine paused at another time after an open attempt, sent several echoes for one Client and set the backlog bit in other cases.

Fix: The engine follows the firmware.

Check: `compare_bench_model.py`, see the [build memory](BUILD_MEMORY.md).

## ERR-228 — The calendar of the study is weaker than it has to be

Severity HIGH. Model comparison. Status CLOSED — VERIFIED. Iteration 090, wire v9 study.

The review of the plan found that the calendar gave each Client the same number of slots, although it knows the periods, and paused after a missed sync. This favored the design under test.

Fix: The calendar gives slots by the report period, and both it and the variant with equal slots are arms of the study.

Check: Against the old calendar the data were 0.82 to 0.92 times as old with 64 or 128 Clients and no limit or 1 %, against the new one 0.90 to 0.98 times.

Test, noted 2026-12-30: `test_baseline_settings_and_queue` in `tools/test_v9_study.py` checks that the weight by report period reaches the calendar.

## ERR-229 — The search for the ALOHA settings drops the best ones

Severity HIGH. Model comparison. Status CLOSED — VERIFIED. Iteration 090, wire v9 study.

The search ranked runs of 6 h with four seeds and a gap of 20 s between sends, and kept two pairs of SF and delay. With a gap of 60 s SF9 is better than SF8, but it was out by then. In the first confirming run ALOHA was up to 32 % older than with its best setting in the cells of the plane, the most in the slotted form with 16 Clients at 0.7 %. The error showed in the results figure as a step at 0.7 %.

Fix: All settings now run 24 h in each step of the search. The study ran again with new settings and unused seeds. The first run stays in the archive. The settings of the calendar are near their best in the plane: more repeats and finer weights make it at most 0.8 % younger there, and up to 4.8 % with drifting links. [Log](../../logs/test/iteration-090-wire-v9-calendar-edge.log) With lost Beacons 15 repeats make it 1.4 to 2.3 % younger, so Table 6 of the report favors the adaptive schedule by that much there. No verdict changes. [Rows](../../logs/test/iteration-090-wire-v9-calendar-15-repeats.csv)

Check: The age of ALOHA no longer rises when the limit is relaxed, apart from 2 % for the slotted form with 64 Clients. At nine cells no setting outside the search was more than 0.1 % younger. [Log](../../logs/test/iteration-090-wire-v9-tuning-edge.log)

Correction, 2026-12-28. The 32 % above has no source in the archive. The corrected settings ran on the seeds of the first run, 9600 to 9639, for all 14 pairs of a plane cell and a form of ALOHA whose setting changed. The value is the geometric mean of the age in the first run divided by the age with the corrected setting, with a paired 95 % interval (`MODEL`). The largest is 1.43 [0.98, 2.07], slotted with 16 Clients at 0.7 %. Its median is 1.00: four of the 40 seeds, with ages of 4.0, 7.5, 63 and 105, decide it. With 64 Clients at 0.7 % it is 1.22 [1.17, 1.28] slotted and 1.18 [1.12, 1.24] pure, with 128 Clients 1.14 [1.10, 1.18] slotted at 0.7 % and 1.08 [1.04, 1.13] pure at 1 % and above. The fault and its repair stay as described. [Rows](../../logs/test/iteration-092-wire-v9-first-run-aloha.csv)

Test, noted 2026-12-30: `test_a_looser_limit_gets_the_better_setting_of_a_stricter_one` in `tools/test_v10_study.py` guards the later search against the fault that the figure showed. The search of the wire v9 study has no test of its own.

## ERR-230 — The list of open attempts is too short, then too large

Severity LOW. Client link. Status CLOSED — VERIFIED. Iteration 090, wire v9 in development.

A Client can send one DATA in each frame up to 480 s after its last Beacon, 64 in total. The list had 33 places. With 64 places of 40 B the image was 1,120 B over the RAM budget of 61,440 B.

Fix: 64 places of 20 B, with session and boot once for the list.

Check: `test_secure_link`, `test_wire_v9_security`, `test_wire_v9_span`. The secure image has 61,288 B of static RAM.

## ERR-231 — Rotation Mode with long spans polls a Client too rarely

Severity LOW. Rotation Mode. Status CLOSED — VERIFIED. Iteration 090, wire v9 in development.

With spans of 32 frames a Client in Rotation Mode had delivered 0.37 of its records after a reset in one host scenario.

Fix: Rotation Mode keeps spans of at most 16 frames.

Check: `gateway_freshness_follows_the_beacon_spacing` and the native suites in both modes.

## ERR-232 — A full table loses against a shorter one that leaves samples out

Severity MEDIUM. Slot selection. Status CLOSED — VERIFIED. Iteration 090, wire v9 in development.

The report said that the first span with a slot for every known sample is taken. The code ended its search there, but then took the table with the largest number of slots for its squared length. With 128 Clients and no limit this could be a table of two frames that left samples out. Its Beacons took more time, and the queue grew. The error showed in the results figure of the second confirming run: at 5 % the data were 1.6 % older than at 2 %.

Fix: A table that serves every known sample is always taken if its span has at most 8 frames. For longer spans the comparison stays, because it gives younger data there. In MODEL on development seeds the data are 10 % younger with weak links, 3 % with lost Beacons or power on and off, each with 128 Clients and no limit, and 3 % younger with 128 Clients at 5 %. No other cell at 1 % or more is older by more than 0.2 %.

Check: `a_span_of_one_minute_serves_every_known_sample`. The study ran again with unused seeds.

## ERR-233 — A Client restarts its radio inside a long span

Severity HIGH. Client link. Status CLOSED — VERIFIED. Iteration 090, wire v9 in development.

A Client counted its link as lost after 60 s or three observed Beacon spacings. The spacing is capped at that of a full Beacon, which is 15 s without a transmit-time limit. A span of 8 frames is 60 s long, so healthy Clients restarted their radio before the next Beacon. With 30 Clients at an SNR of −14 dB (SF10), one sample each minute, the flash queue and no limit they restarted 210 times in 40 min on the virtual bench and delivered 78 and 77 % of the samples (`HOST_SM`, seeds 1 and 2).

Fix: The threshold is never below three lengths of the last span that the Client heard. The price is that a Client notices a dead Gateway later, after 720 s if the last span had 32 frames. One case stays: a Client that hears a short span and misses the Beacon of a long one can still restart its radio once. With 10 % of the Beacons lost there were 9 to 30 restarts in 40 min with 30 Clients. It keeps the session and the time reference (ERR-218). Against a threshold that is never reached, the data were 14 % older, 2 % younger and 4 % older with seeds 1 to 3.

Check: `a_long_span_is_not_a_lost_link` fails without the repair. In the scenario above delivery is now 99 % with both seeds, without a restart. The first version of the test used −11 dB, which is SF9, and passed without the repair.

## ERR-234 — The record filter can push out an accepted record

Severity MEDIUM. Gateway record filter. Status CLOSED — VERIFIED. Iteration 090, wire v9 in development.

A new number moved a window of 64 numbers forward also when an accepted number fell out of it. If the ACK of that record was lost, the record was still in the flash queue and reached the application twice. This happened after an outage in which the full queue refused 57 to 62 samples.

Fix: A number that would push an accepted one out takes its own window, the one used longest ago.

Check: `a_new_record_shifts_no_accepted_record_out` fails without the repair. The filter still has a limit. With no gap in the numbers it knows a record until 256 newer ones of its stream were accepted, before the repair 64. After a Client restart it knows a record of the old stream until 193 of the new one were accepted. Before the repair an unbroken new stream never pushed the old one out. A record would have to wait in the queue for so long with a lost ACK.

The engine has the same fault, with one window for each stream. It counts each sample once by its own identity, and an older record does not change the learned period. An engine that forgets no record gave the same results for the adaptive schedule in all eight cells with a queue, seeds 9800 to 9809, although the fault came up 4,272 times (`MODEL`). The other cells have no queue. So the archived runs stay valid.

## ERR-235 — The RAM queue does not have the policy that its documents name

Severity LOW. Client queue. Status CLOSED — VERIFIED. Iteration 090, wire v9 in development.

Without the flash queue the firmware set up `ORDERED` with `DROP_OLDEST` and one place, although the comment and the documents name `LATEST_VALUE`. With one place both keep the newest sample. Only the counter differed: a replaced sample counted as `evicted` and not as `superseded`, the one that the operator page tells to read.

Fix: The queue starts with `LATEST_VALUE`.

Check: By reading `firmware_runtime.cpp` and the queue tests with one place. No test reads the policy of the default queue.

Test, noted 2026-12-30: `the_default_ram_queue_keeps_the_latest_value` in `test_runtime`, written after the check above. It fails with the old policy.

## ERR-236 — The bound on the wait forgets the open slots

Severity LOW. Research report. Status CLOSED — VERIFIED. Iteration 090, documents.

Proposition 3 said that each registered Client gets a slot within a number of Beacons. A reception in an open slot also ends the wait in the code, so a Client that is heard there can go longer without a slot of its own.

Fix: The wait ends with a slot or with a reception in an open slot, in the proposition and in all places that quote it.

Check: `MulticlientLink` calls `demand_schedule::poll` for each valid DATA, also in the open part, and this sets the last turn.

Test, noted 2026-12-30: No regression test. It was a fault of the text.

## ERR-237 — The report does not say what the calendar does not know

Severity MEDIUM. Research report. Status CLOSED — VERIFIED. Iteration 090, documents.

The calendar of the study knows all links and report periods, but not the sampling times. The adaptive schedule gets them from the Clients. The report called the conditions of the baselines the better ones and did not name this difference.

Fix: The report says what each design knows and gives a second comparison, made after the run. Against a calendar that also knows each sampling time, the adaptive data are 1 to 6 % older with 64 or 128 Clients at 1 % or more. Against the calendar of the plan they are 2 to 10 % younger.

Check: The ratios were computed again from the rows of both runs, seeds 9800 to 9839 (`MODEL`): 1.011 to 1.057 in the ten cells.

Correction, 2026-12-28. Commit `f5d35a2` plans phase-aware repeats only when the Client can transmit them. The corrected calendar was tuned again on seeds 1 to 10 with 2, 3, 7 or 15 repeats and 0 or 1 SF steps. On seeds 9800 to 9839 the adaptive-to-calendar ratio is 1.029 to 1.076 across the ten cells with 64 or 128 Clients at 1 % or more or without a limit (`MODEL`). The comparison with the calendar of the plan still uses the archived confirming run. [Rows](../../logs/test/iteration-090-wire-v9-calendar-known-sampling-times.csv)

Test, noted 2026-12-30: No regression test. It was a fault of the text.

## ERR-238 — Sorting the slot table allocates heap memory

Severity MEDIUM. Gateway scheduler. Status CLOSED — VERIFIED. Iteration 090, wire v9 in development.

The scheduler should use fixed storage for its slot table. The target compiler's assembly showed that `std::stable_sort`
in `span_schedule.h` allocated a temporary buffer from the heap.

Fix: Commit `d3a36ad` uses a stable insertion sort on the existing table.

Check: All 107 model runs in the comparison gave the same age before and after the change. Timing on a board is NOT MEASURED.

Test, noted 2026-12-30: `test_the_slot_selection_uses_nothing_that_takes_heap_memory` in `tools/test_architecture.py` reads the source and fails with `std::stable_sort`. `the_selection_takes_no_heap_memory` in `test_span_evidence` counts allocations in a native run and fails with a heap buffer in the selection. With Apple's C++ library it does not see `std::stable_sort`, which takes no buffer for a table of this size.

## ERR-239 — The model advances the last-send frame after an empty poll

Severity MEDIUM. Experiment engine. Status CLOSED — VERIFIED. Iteration 090, wire v9 in development.

The model advanced a Client's last-send frame after some slots with no answer and no sample due. The firmware advances it
after an answer or an unanswered due poll. The extra update could defer a later slot under a Client airtime limit.

Fix: Commit `f5d35a2` checks for an answer or an unanswered due poll before advancing the last-send frame in `v8_schedule.inc`.

Check: All 3,080 adaptive runs of the third study were repeated. Of 77 cells, 70 were unchanged. The seven changed cells
all had a queue and changed by at most 0.22 % in age. The mean ratio after the fix was 1.00002. The archived study results are retained.

Test, noted 2026-12-30: No regression test. The repeated runs are the only check.

## ERR-240 — The calendar with known sampling times plans repeats without airtime

Severity MEDIUM. Experiment engine. Status CLOSED — VERIFIED. Iteration 090, wire v9 in development.

The follow-up calendar in ERR-237 reserved slots for repeats even when a Client could not afford their airtime. Those slots
were unavailable to other Clients, which made the reference weaker.

Fix: Commit `f5d35a2` checks that the repeat fits the Client's pacing and leaves time for its next sample in `phaseCalendar`.

Check: With the corrected calendar and seeds 9800 to 9839, the adaptive-to-calendar age ratios were 1.029 to 1.076 for 64 or
128 Clients at 1 % or more or without a limit (`MODEL`). This supersedes the 1 to 6 % difference in ERR-237. The adaptive data were 3 to 8 % older.

Test, noted 2026-12-30: `test_calendar_with_known_sampling_times_plans_slots_with_airtime` in `tools/test_experiment_engine.py`.

## ERR-241 — A forged Beacon ends the session at a radio restart

Severity MEDIUM. Client link. Status CLOSED — VERIFIED. Iteration 092.

A Client that refused a newer Beacon of its session marked its time reference as doubtful before it checked the signature. The session and the frame
number are readable on air, so a packet with a broken signature was enough. At the next radio restart the Client dropped the time reference and
the confirmed session. The threat model (TH8), the operating guide and ADR-117 said that a replay cannot do this. The effect on records was not tested.

Fix: `receiveBeacon` sets the mark only after the signature and the epoch pass. A signed Beacon that the Client missed and that comes late
still sets it, because it looks the same as a wrong reference. The pages now say so.

Check: `beacon_without_a_valid_signature_does_not_cost_the_session_at_a_restart` failed before the fix and passes after it. NOT MEASURED on a board.

## ERR-242 — The limit of the repeat filter was stated only for numbers without gaps

Severity MEDIUM. Documents and test bench. Status CLOSED — VERIFIED. Iteration 092.

The Gateway remembers a record in four windows of 64 numbers. Refused samples leave gaps, and with accepted numbers 64 or more apart a record is
forgotten after four newer ones. With 4 Clients, a sample every 3 s, a limit of 1 % and 10 % of Beacons and DATA lost, the application was offered
14 of 10,671 records twice without a reset (`HOST_SM`, 6 runs of 4 h, [log](../../logs/test/iteration-092-record-filter-and-store.md)). R36 and the report named no such case. A comment in the virtual bench said that
repeats come only after a Gateway reset.

Fix: The pages give the limits, and that the application has to use the measurement ID also without a Gateway reset. The filter is unchanged, because a larger one
does not fit into the RAM margin.

Check: `record_filter_forgets_a_record_sooner_when_numbers_have_gaps`.

Correction, 2026-12-29: the count is of repeat offers, not of records that were offered exactly twice. There were 14 repeat offers among 10,671 distinct records.

2026-12-30. After a lost ACK, the turn rule puts an accepted record at the tail. Under heavy overload, newer records can displace its filter window before it comes around again. In the 3 s case on four seeds, repeat offers rose from 4 of 3,445 distinct records to 34 of 3,546 (`HOST_SM`). The application needs the network, Client ID and measurement ID as its key, even without a Gateway reset. [Full comparison](DECISIONS.md#adr-126---give-stored-records-turns)

Host regression, 2026-12-30. `a_full_queue_repeats_few_records_to_the_application` in `test_virtual_bench` ran four one-hour seeds (890001 to 890004) with four Clients, a 1 s report period and 10 % loss each for Beacons and DATA (`HOST_SM`). It counted 104 repeat offers per 1,625 distinct records in Adaptive Mode (6.4 %, limit 7.5 %) and 17 per 388 in Rotation Mode (4.4 %, limit 7 %). Both passed. On air: NOT MEASURED.

## ERR-243 — A cut sector erase could keep a Client off

Severity LOW. Flash queue of the Client. Status FIXED — UNVERIFIED. Iteration 092, found by reading and a host model. Fixed in iteration 093.

If the power fails early in the erase of the oldest sector, its commit word can still be intact while bits of its serial number already read 1. If the damaged serial is at least the newest valid one, other than `UINT32_MAX`,
the store refuses to open, and the Client starts with `delivery_store_unavailable` and the radio off. In a host model with random single bits
the store was refused in 0 to 34 % of such cuts, depending on the share of changed bits ([log](../../logs/test/iteration-092-record-filter-and-store.md)). How the flash of the board looks after a cut erase is NOT MEASURED.

Fix, iteration 093: the check at the start stays as strict as it was. `FlashRecordStore::commit` now writes 0 over the commit word of the oldest
sector before it erases the sector. A cut erase then leaves a sector without a commit, and the start skips it. The flash can clear bits without an
erase, and the partition is not encrypted. This costs one more write of 4 B for each record after the first 64. Its time is NOT MEASURED.

Check: `a_cut_erase_never_blocks_or_changes_the_store` cuts the erase after every byte from both ends, after every byte of a first pass that programs
zeros, with every single bit changed, and after each eighth bit in a random order. The two accepted records stay, no other appears, and the next one is stored.
It failed before the fix, at the fifth byte, and passes after it ([log](../../logs/test/iteration-093-store-and-display.md)).
Bits that read differently each time after a cut are not in this model.

## ERR-244 — Unconfirmed Clients left their backoff together

Severity MEDIUM. Client link. Status CLOSED — VERIFIED. Iteration 093, in the firmware since wire v9.

A Client whose boot is not confirmed pauses after each attempt. It drew the random wait of 0 to 7 frames for an open slot while this pause still ran, so the
wait was over when the pause ended. Clients with the same history then sent in the same frame and lost their packets again. It showed as a gap between
firmware and model: with 128 Clients at 1 % the ages of the firmware were 6 to 8 % higher over 2 h (`HOST_SM`). Without the first hours both agreed within 1 % ([log](../../logs/test/iteration-093-development.md)).

Fix: `MulticlientLink::planOpen` draws the wait only after the pause (commit `c307916`). In a cold start of 128 Clients the data of the first hour are 7 % younger, and about 3 % above the model remain without a found cause (`HOST_SM`, 16 seeds, reported by the author of the fix).

Check: `the_random_wait_begins_after_the_backoff` in `test_span_evidence`. With the repair taken out all 16 trials sent in one frame and the test failed. It passes with the repair (macOS arm64). It shows that the wait starts after the pause and that the first packets spread over more than two frames in 16 trials, not that two Clients never send together. NOT MEASURED on a board.

Correction, 2026-12-29: the sentence "about 3 % above the model remain without a found cause" is out of date. With 60 seeds on each side the first hour is 1.42 % older than in the model, 95 % interval -0.34 to 3.22 %, corrected for six comparisons. The causes that were found are ERR-248, ERR-249, ERR-250 and the time at which the test channel sees the end of a packet. With them and two sample cut-off times matched, both programs send the same packets ([log](../../logs/test/iteration-094-event-agreement.md)).

## ERR-245 — The calendar could send a sample from its near future

Severity LOW. Model engine. Status CLOSED — VERIFIED. Iteration 093, in the calendars of studies 6 and 7.

In a frame without a sync, `fixedAnchor()` advanced the queue of the Client to the end of a sync that was not sent. The Client could then choose a sample that was taken up to
the length of one Beacon after the start of its packet. In a 4 h run of `64-1-jam5`, seed 1, this happened five times, by up to 0.39 s. Without it the normalized age of the dense calendar went from
0.67540 to 0.67577, 0.06 % (`MODEL`). The fault favored the calendar. The archived results of study 6 stay as they are.

Fix: `fixedAnchor()` no longer moves the queue (commit `d08e27b`). `data()` takes the samples up to the start of the packet, and the engine stops if a packet carries a later sample.
The last tuning stage of the dense calendar ran again.

Check: `test_a_calendar_sends_no_sample_from_the_future`. Its run had such samples before the repair, as its author notes. It was not run again for this entry.

## ERR-246 — The engine moved the turns after a Beacon that was not sent

Severity LOW. Model engine. Status CLOSED — VERIFIED. Iteration 093, found by the final audit after the confirming run of study 7.

The cursor of the turns in a list moved when the Gateway built a table, also if the limit then deferred its Beacon. The firmware moves it only after a complete Beacon. The engine also kept the cursor when a session ended.

Fix: the engine keeps the new cursor only when the Beacon goes out, and resets it with the session (commit `f93d98f`). The rule and the firmware do not change.

Check: on seeds 1 and 2 the age changes in 19 of the 123 cells. On seeds 1 to 20 each of these 19 ratios of new to old age has an interval that includes 1, with means from 0.996 to 1.002 (`MODEL`).
The confirming run of commit `2f65e7a` was not repeated, and its numbers stay as they are. No test fails without this repair.

## ERR-247 — The release manifest named an old wire version

Severity LOW. Release tool. Status CLOSED — VERIFIED. Iteration 094, found while the citation files were added. Firmware `0.4.0-alpha.1`, wire v10.

`tools/ci/release_manifest.py` wrote wire 8 and schedule version 5 into `release-manifest.json` and `DEPLOY.md`. The firmware runs wire v10 and schedule version 7. The tool took the first `kWireVersion` in `beacon_frame.h`, which belongs to wire v8 and stays there as a reference. `test_ci_tools.py` expected 8 and 5, so it kept the fault. No release has been made with these values.

Fix: the tool reads the namespace from the lines of `src/app/secure_link.cpp` that write the packet header, and then the constants of that namespace. If one of them is missing, it stops. No other tool reads the first `kWireVersion`.

Check: `test_ci_tools.py` compares both values with the settings that `check_consistency.py` approves, and a copy of the source with a wire v99 gives 99 and 96. Both tests fail without the fix.

## ERR-248 — A rescue frame without an open slot used up the random wait

Severity LOW. Client link. Status CLOSED — VERIFIED. Iteration 094, in the firmware since wire v10.

Every seventh frame gives its two reserved slots to the rescue slot. If its table is full, no open slot is left. A Client without a table slot drew its random wait there all the same. Waits of 0 and of 1 frame then both ended in the next frame, and Clients met there. The engine draws the wait in the first frame that has an open slot.
With 128 Clients at 60 s and 1 % the fault makes the data of the first hour 0.43 +-0.34 % older (`MODEL`, 400 seeds, pointwise 95 % interval).

Fix: `MulticlientLink::planOpen` returns before the draw if the frame has no open slot (commit `2593b72`).

Check: `the_random_wait_begins_in_a_frame_with_an_open_slot` in `test_span_evidence`. It fails without the fix. Event agreement with the engine after the fix ([log](../../logs/test/iteration-094-event-agreement.md)). NOT MEASURED on a board.

## ERR-249 — The Gateway checked the airtime of a Beacon too early

Severity LOW. Gateway link. Status CLOSED — VERIFIED. Iteration 094.

The Gateway asked the airtime account when it prepared a Beacon, about 0.6 s before the launch. Transmit time that came back in between did not count, so a Beacon could wait one frame of 7.5 s without need. The engine checks at the launch.
In the first hour with 128 Clients at 60 s and 1 % the early check makes the data 0.46 +-0.31 % older in one set of 400 seeds and 0.69 +-0.30 % in another (`MODEL`, pointwise 95 % intervals). No effect was seen in the two hours after it. The limit was never exceeded.

Fix: `MulticlientLink::prepareBeacon` asks the account for the launch time (commit `4b72670`). The radio still checks at the launch.

Check: `beacon_airtime_is_checked_for_the_launch_time` in `test_wire_v9_pair`. It fails without the fix. The charge of a real radio, from the call to standby, is NOT MEASURED.

## ERR-250 — The engine confirmed several packets with one echo

Severity LOW. Model engine. Status CLOSED — VERIFIED. Iteration 094, in studies 6 and 7.

A Client whose boot is not confirmed can send several packets in one span, and the Gateway echoes the tag of one. The firmware takes the acknowledgment of such a packet only with the echo of its own tag, so it sends the other records again. The engine took all of them after the first echo.

Fix: the engine asks for the echo of each packet that went out before the confirmation (commit `2843b63`). The rule and the firmware do not change.

Check: `test_each_packet_before_the_confirmation_needs_its_own_echo` in `test_experiment_engine.py`. It fails without the fix. Ratio of new to old age in 10 cells of plan 7, wire v10, 24 h, seeds 1 to 20 (`MODEL`, exploration, +-2.36 standard errors):

| Cell | Ratio | Cell | Ratio |
|---|---:|---|---:|
| `16-1` | 1.0000 +-0.0000 | `128-2` | 1.0001 +-0.0002 |
| `64-05` | 1.0010 +-0.0018 | `64-1-all60` | 0.9997 +-0.0026 |
| `64-1` | 1.0002 +-0.0008 | `128-1-all60` | 1.0013 +-0.0049 |
| `128-05` | 0.9979 +-0.0030 | `128-1-bdloss` | 0.9993 +-0.0012 |
| `128-1` | 1.0004 +-0.0007 | `64-1-outage` | 0.9998 +-0.0011 |

No cell moves by more than 0.21 %. The confirming run of plan 7 was not repeated, and its numbers stay as they are.

## ERR-251 — The built-in sampler lost samples at some phases of the frame

Severity HIGH. Firmware runtime, Client. Status FIXED — UNVERIFIED. Iteration 094, firmware `0.4.0-alpha.1`, wire v10.

The queue in flash refuses a write with `BUSY` in the parts of a frame where a sector erase could delay a radio task. The sampler offered each sample once and gave a refused one up. No line reported it.
A sample interval of a whole number of frames meets the same part of the frame each time, so a Client could lose most of its samples.
In a scan of 30 phases with one Client, at both 60 s and 15 s three phases lost at least two samples, up to 10 of 15 and 43 of 60 respectively. At 10 s, 13 phases lost samples, 375 of 2,700 in total (`HOST_SM`).

Fix: the sampler keeps one sample with its sampling time and offers it again in each loop, after a failed write once per frame. If the next sample is due first, the old one is given up, its record number is skipped and `SAMPLE_LOST` reports the time and the count. A sample that finds the queue full is refused as before and counts in `rejected_full`.
An application that calls `submitPayload` still repeats a `BUSY` itself. After a failed write the sample waits one frame, so with an interval below 7.5 s one passing write fault still loses it, with a line.
A waiting sample can enter the queue behind a younger one of the application or of `probe`. `oldest_age_ms` therefore takes the smallest time among the records.

Check: `the_sampler_loses_no_sample_at_any_phase_of_the_frame` in `test_virtual_bench` with 8 phases at 60 s and 10 s, in Rotation Mode at 60 s and 20 s, and `a_refused_sample_waits_and_a_lost_one_is_reported` in `test_runtime`. The first fails without the fix at 60 s. `the_age_is_that_of_the_oldest_sample` in `test_delivery` covers the age.
Rotation Mode cannot carry one sample in 10 s: without a limit it gives a Client one slot in a span of 2 frames, one record in 15 s. In 900 s the Client used 58 of 59 slots at each of 8 phases, the full queue refused 25 of 90 samples, and `SAMPLE_LOST` stayed at 0 (`HOST_SM`). The time of a real sector erase is NOT MEASURED.

## ERR-252 — One worn flash sector stopped the queue for ever

Severity MEDIUM. Queue in flash, Client. Status FIXED — UNVERIFIED. Iteration 094, firmware `0.4.0-alpha.1`.

The store writes its snapshots around a ring of 64 sectors. After a failed erase or a failed check it tried the same sector again, also after a restart. One bad sector then refused each new sample and each removal.
With a sector that cannot be erased, a test program made 10 writes and then failed 990 times, and again after the restart.

Fix: `FlashRecordStore::commit` tries one sector in a call. After a failure it marks the sector in RAM and clears its commit word if it can, and the next call goes on with the next sector. The serial number moves with the sector, so `begin` finds the newest snapshot over the gap and the format on flash stays the same.
After eight bad sectors in a row the marks are dropped, because the cause can be a passing one. After a restart the store tries each bad sector once more. `DELIVERY_SECTOR` gives the sector and the count.
A change of the delivery mode passes the bad sectors in one call, because a reboot follows it.

Check: `a_bad_sector_is_stepped_over` in `test_delivery` with three kinds of fault, one or eight sectors, four places, with and without restarts and with a cut erase beside them. `a_passing_fault_of_the_flash_loses_nothing` covers a fault of all sectors. The test flash now changes nothing after a power cut until the next start. A worn sector of a real board and the time of a failed erase are NOT MEASURED.

## ERR-253 — One damaged old sector stopped the store, and a Gateway with it

Severity MEDIUM. Queue in flash, both roles. Status FIXED — UNVERIFIED. Iteration 094, firmware `0.4.0-alpha.1`.

`begin` refused the store when any sector had a commit word and wrong contents, except the sector after the newest snapshot. One flipped bit in 63 of the 64 sectors kept the link off with `delivery_store_unavailable`. Of these, 62 hold only old snapshots. A Gateway stopped too, although it keeps no records there.

Fix: a damaged sector stops the store only if it can be the newest snapshot. That is one of the nine sectors which the next commit after the newest valid snapshot can reach (ERR-252), with a serial number that is not older, or with a checksum that fits the next serial number. The commit word of any other damaged sector is cleared at the start. If no valid snapshot is left, the store stays closed.
A Gateway starts with a closed store and shows `DELIVERY_MODE blocked`.

Limit: a flipped bit in the commit word of the newest snapshot still makes it look like a cut write. The store then starts with the snapshot before it, as before this change.

Check: `a_damaged_old_sector_never_stops_the_store` in `test_delivery` flips bits in each used sector, with none, one or eight dead sectors before the newest, and damages all old sectors at once. `a_damaged_queue_store_stops_only_a_client` in `test_runtime`. NOT MEASURED on a board.

## ERR-254 — A damaged session number made the Gateway start again at 1

Severity MEDIUM. Gateway credentials. Status FIXED — UNVERIFIED: fixed, not checked on a board. Iteration 094.

The pages say that a Gateway with an unreadable session number starts no session. ESP-IDF 5.5 erases a blob with a wrong data CRC while it reads it. The Gateway tried again each second, found no entry at the third try and began with session 1. Every Client with a higher floor then refused its Beacons. No key was used twice, because each session has a new epoch.

Fix: `SecureLink::allocateGatewaySession` reads a second time. If the entry is gone after that, it writes a record of 1 B in its place and starts no session, also after a reset. The installer refuses this length as unreadable. The way back is [Recover a Gateway session](OPERATIONS.md#recover-a-gateway-session). A read fault makes NVS mark the whole page as invalid until the next reset. The Gateway is then silent until that reset. If the number lies on an older page, the record of 1 B can take the place of a good number, and the Gateway needs the recovery. In a host test with the NVS sources and one read fault at each of 18 places this happened at 3.

Check: `damaged_gateway_session_number_never_starts_again` in `test_secure_link`, with a storage that erases as ESP-IDF does. It fails without the fix with session 1.

Not covered: if the header of the entry is damaged, or a read fault hits it, NVS drops the entry before the firmware can see it, and the Gateway starts at 1. The same follows from a power cut between the erase and the new record. A second copy of the number would show both, but it changes the stored layout and needs an ADR.

## ERR-255 — The image with a fixed SF could not send in open and rescue slots under a limit

Severity MEDIUM. Both roles, only with `ADAPTIVE_LORA_FIXED_SF_COMPARISON`. Status FIXED — UNVERIFIED. Iteration 094, firmware `0.4.0-alpha.1`, wire v10. Found twice in the same audit.

The airtime account of a Client had room for one DATA at SF7 and the reserve of 2 s. Open slots use SF9 and rescue slots SF10 in every image. Such a packet was larger than the full account, so under a 1 % limit it was refused for ever.
With this image only on the Client, one Client under a default Gateway sent 0 DATA in 3,600 s, against 55 with the default image. The Gateway and the Client also computed different pauses at 30 of the 64 payload ceilings. The comparison with a fixed SF was thus too bad for the fixed SF.

Fix: the account, the admission check, the reported worst airtime and the pauses always use the longest DATA, that of SF10. The default image computed them so before, and the output of `test_virtual_bench` with it is the same to the byte.

Check: `test_virtual_bench` built with the option, before and after (`HOST_SM`, 1 %, seed 1):

| Case | Open packets | Rescue packets heard | Delivery | Mean age in periods |
|---|---:|---:|---:|---:|
| `mixed`, 48 Clients | 0, then 518 | 0, then 0 | 0.717, then 0.910 | 3.25, then 0.99 |
| `rescue`, 12 Clients | 0, then 48 | 0, then 14 | 0.892, then 0.942 | 1.67, then 0.68 |
| `full_registry`, 128 Clients | 0, then 3,792 | 0, then 0 | 0.428, then 0.509 | 2.01, then 2.09 |

`clients_without_a_beacon_use_the_rescue_slot` fails before and passes after. Two other tests of this suite set bounds for the default image and do not hold with the option: `a_long_span_is_not_a_lost_link` before and after, and `a_full_registry_shares_the_channel_by_lists` only after, with 13 lists where it asks for more than 14. CI compiles this image and does not run the suite with it. The case with the option only on the Client was not run again. NOT MEASURED on a board.

## ERR-256 — Two boards with one Client image lost samples without a sign

Severity MEDIUM. Gateway link and operation. Status FIXED — UNVERIFIED. Iteration 094, firmware `0.4.0-alpha.1`, wire v10.

The operator can install the image of one Client on two boards. Both then send in the same slots. The Gateway refuses the lower boot number, but counted it only in `auth_drops`, like noise or a wrong key.
In a run of 6,000 s with samples every 10 s and the second board from 2,500 s, the first Client showed `delivered=246`, and the Gateway had accepted 103 of them (`HOST_SM`, two copies of the firmware on a modeled channel, the second board stronger). Both Clients showed `OK`.

Fix: the Gateway checks the tag of such a packet first. If it is authentic, it counts it in `lower_boots` and logs `V10_LOWER_BOOT`, `hint=possible_twin`, with the Client and both boot numbers. It still drops the packet and gives no acknowledgment for it. The wire format does not change. The line has its own event name, because the tools and the schedule replay take each `V10_DATA_RX` for a reception.

What stays: the Client cannot see the second board. The acknowledgment bit names a slot, and only a Client whose boot is not confirmed asks for the echo of its tag. A confirmed Client removes its record after the packet of the other board was accepted. A correct sign for it needs a change of the wire format. The Gateway sees nothing if it decodes only packets of the higher boot number. A Client with erased flash gives the same line. The check of the installer is a separate change.

Check: `a_lower_boot_number_is_reported_as_a_possible_twin` in `test_wire_v9_span`, with an authentic and a damaged packet. It fails without the fix. Two real boards are NOT MEASURED.

## ERR-257 — The scorer of a bench run failed a healthy capture

Severity MEDIUM. Bench tools. Status CLOSED — VERIFIED. Iteration 094, found by the audit after the comparison of firmware and engine. No board run has been scored with these tools for wire v10.

- `bench_acceptance.py` took the session of an `APP_PAYLOAD` line from the last Beacon. A capture that starts inside a span has callbacks before its first Beacon. They got no session, and `application_delivery` failed with as many missing as unexpected callbacks.
- A reset can cut a line, and the boot text of the ROM then stands behind it. `capture_join.py` stopped with a KeyError, and one byte that is not UTF-8 stopped `bench_acceptance.py`.
- `log_privacy` looked for node IDs of four decimal digits. The firmware prints four hexadecimal digits, so it did not find the sample of node 10 (`000A`), and no sample printed as hexadecimal text.

Fix: a callback takes the session of the `V10_DATA_RX` that follows it. One callback that the start, a reset or the end of the capture separates from its line is not counted. Both tools leave out cut and damaged lines and print their number, and the check `log_lines` is NOT MEASURED if a line is damaged. The privacy check knows all IDs and the hexadecimal form.

Check: fixtures in `test_bench_acceptance.py` and `test_capture_join.py`. The old scorer reports "1 missing and 1 unexpected callbacks" for the capture that starts inside a span. A damaged `V10_DATA_RX` line can still make `application_delivery` fail, and `log_lines` then shows the reason.

## ERR-258 — Pages and labels did not follow wire v10

Severity LOW. Documents and tools. Status CLOSED — VERIFIED. Iteration 094, found by the same audit. The firmware does not change.

- `EXPERIMENT_PROCEDURES.md` counted table slots below 128, and gave one start and one end of DATA for all slots. Table slots go to 215. The guard, and with it the start and the end, depends on the frame and on the kind of slot.
- `CONFIGURATION.md` gave 216 as the slot limit of each span. It is 128 without a compact list. `check_consistency.py` enforced the wrong row. The bench scenario has nine fields, and the page named eight.
- `platformio.ini` and `model_span_frame.py` named wire v9. The report of `regional_profiles.py` has the sizes of wire v8 and did not say that they are historical.
- `OPERATIONS.md` did not state the wear of the flash queue or the limits of the display.

Fix: the pages in both languages, the labels and the checker row. `check_copies` in `check_consistency.py` now compares the rescue times, the span rule, the queue, the flash limit and the event names with their copies in the engine, the tools and the pages.

Check: `test_copies_of_firmware_values_follow_the_firmware` breaks 15 values one at a time and expects a message for each. `test_data_in_the_first_frame_starts_at_half_of_its_own_guard` scores a capture with DATA in frame 0. The wear in years is calculated with an ASSUMED 100,000 erase cycles and is not a measurement.

## ERR-259 — A slow processor could stop every Beacon

Severity MEDIUM. Gateway link. Status FIXED — UNVERIFIED: fixed, not checked on a board. Iteration 094, wire v10.

The Gateway has 400 ms for the selection of a table. After a slower one the next 32 tables have no list, but they still need the search of the entries. If that search also took too long, there was no simpler table to fall back to. In a run of 1 h with 8 Clients and 3,000 ms for a table with a list, 1,300 ms for one without, the Gateway sent no Beacon and got no DATA (host test bench, one seed). Nothing in the log said why.
It is not known if a board can be that slow.

Fix: after a table without a list that takes longer than 400 ms, the next 32 tables are those of Rotation Mode, which need no search (`MulticlientLink::selectRoster`, `prepareBeacon`). Then the Gateway tries the entries again, which can cost one Beacon. `beacons_unprepared` in `HEALTH` counts each Beacon that was not ready, and the first of a row gives `V10_BEACON_TX` with `result=prepare_late`.

Check: `a_selection_that_is_always_slow_falls_back_to_rotation` in `test_span_evidence`, with 128 Clients and 450 ms and 1,300 ms in each selection that is not of Rotation Mode. A Beacon follows within three frames. It fails without the fallback. The test always runs in Adaptive Mode. The image of Rotation Mode never searches: at most 64 entries in one pass, 0.06 million host instructions for the worst of 2,000 random states against 2.7 million without a list and 7.5 million with one. 400 ms are 96 million cycles at 240 MHz, so its selection cannot take that long. The time on a board is NOT MEASURED. `test_schedule_replay` passes unchanged, so without a delay the tables stay the same. The time of a selection on a board is NOT MEASURED.

## ERR-260 — The write of the restart history had too little time for an erase

Severity LOW. Restart history. Status FIXED — UNVERIFIED: fixed, not checked on a board. Iteration 094.

After an abnormal reset and 10 min of operation the firmware clears the count of resets in NVS. It asked for 200 ms without a radio deadline, which covers an erase of typical length. If NVS has to free a page, the erase can take up to 400 ms, and one slot or Beacon could be late. This happens at most once per boot.

Fix: `kHistoryWriteBudgetUs` is 500 ms, as for the delivery store.

Check: `history_write_waits_for_500_ms_without_a_radio_deadline` in `test_recovery`. It fails with 200 ms.
A full Gateway still finds the time: `a_full_gateway_has_room_for_a_flash_write_in_each_span` in `test_span_evidence`, 128 due Clients at SF7, a pending clear and 11 min for each case (`HOST_SM`). The clear was written in all four, and it needs no other way out.

| Mode | Limit | Most table slots in a span | Least time in a span in which the write may begin |
|---|---|---:|---:|
| Adaptive | none | 28 | 736 ms |
| Adaptive | 1 % | 212 | 6,380 ms |
| Rotation | none | 25 | 580 ms |
| Rotation | 1 % | 64 | 8,700 ms |

The write time on a board is NOT MEASURED.

Still open: `SecureLink::confirmSession` writes the new session number between the Beacon and the first slot, once per Gateway session. With an erase the Client can lose its first slot. A later write would leave a time in which a power cut loses the new number, and the Client would then take Beacons of the older session again after its reset. The late slot costs less, so the write stays where it is.

## ERR-261 — A Gateway with quiet Clients restarted its session again and again

Severity MEDIUM. Radio supervisor and Gateway link. Status FIXED — UNVERIFIED. Iteration 094, found by audit.

A Gateway that marks every Client unreachable restarts its radio, once for each silent episode. The restart also began a new session and cleared what the Gateway knew of its Clients. So no Client counted as unreachable any more, and the next episode began.
With all Clients off this gave a new session every 734 s at 1 %. A healthy network with one report an hour had 59 restarts in 12 h with one Client and 48 with four (`HOST_SM`, one seed): the first estimate is one report in 150 s, and each restart cleared the learned rate. Each new session also waits for transmit time and starts every Client at SF9.

Fix: the restart keeps session, calendar, demand and SF. The Gateway restarts the radio only if a sample stayed away that a Client announced after the last DATA of any Client, or after 2 h without DATA (`MulticlientLink::unheard`). `LINK_LOST` keeps its meaning, so it can still appear between rare reports. In Rotation Mode the Gateway uses no announcements and always waits 2 h. While the silence goes on, it repeats the restart once an hour (`kSilentRepeatUs`). The Gateway is the only receiver of the network, and its receiver can also stop after the first restart.
The restart after a radio fault keeps the session too. When the start of a Beacon failed, the next one now comes at the end of the span, in place of 15.16 s after the restart. The failed start keeps its full charge of transmit time, because `RadioDriver::begin` does not touch the account. Its frame number and its spacing count as used, so no number repeats.

Check: `gateway_keeps_its_beacons_and_its_display_apart` in `test_runtime` for the failed start, `hourly_reports_are_no_reason_for_a_radio_restart` (59 restarts without the fix) and `a_gateway_that_hears_nobody_restarts_its_radio_each_hour` (11 restarts without the fix, 3 with it in 3 h) in `test_virtual_bench`. In `a_gateway_receiver_that_stops_in_a_silence_comes_back` the receiver stops after the first restart. With only one restart the Gateway stayed deaf. No board has run it (B6).

## ERR-262 — A receiver that stopped during an outage stayed deaf

Severity MEDIUM. Radio supervisor. Status FIXED — UNVERIFIED. Iteration 094, found by audit.

A Client restarted its radio once for each silence, and only a Beacon ended the silence. If the receiver stopped after that restart without an error, for example while the Gateway was off, the driver still reported reception. No Beacon could arrive, so the Client stayed deaf until a reset.
In a scratch host test (`HOST_SM`) the Gateway was off from 3000 to 10000 s and one of two receivers stopped at 6000 s. That Client delivered nothing until the end at 50000 s. The other one delivered again. How often an SX1262 stops in this way is NOT MEASURED.

Fix: a silent Client repeats the restart once an hour (`kSilentRepeatUs`). The restart itself keeps the session and the time reference, except after a refused Beacon with a valid signature (ERR-241). The time reference still ends 3600 s after the last Beacon. The Gateway repeats its restart in the same way (ERR-261).
A change from short to long Beacon spacing does not reach the threshold. By the limit the spacing is 9 to 18 frames at 1 % and 32 to 60 at 0.35 %, a factor of at most 2, and the threshold is three times the observed one and three spans (`ANALYTICAL`). On a scratch bench (`HOST_SM`, no loss, three seeds for each limit) 2 or 20 Clients became 128 and then 2 or 20 again: no radio restart, largest step 1.50 at 1 % and 1.31 at 0.35 %.

Check: `the_restart_repeats_each_hour_of_silence` in `test_recovery` (1 restart in place of 6 without the fix) and `a_receiver_that_stops_during_an_outage_comes_back` in `test_virtual_bench` (1 in place of 2). No board has run it (B6).

## ERR-263 — Permanently refused records could fill the Client queue

Severity MEDIUM. Gateway record delivery. Status FIXED — UNVERIFIED. Iteration 094, found by audit.

A Gateway application could only refuse a record for retry. With the default flash queue and no attempt limit, eight records that the application would never take could block later samples, even after a Client reset.

Fix: the application can return `DISCARDED` for a permanent refusal. The Gateway acknowledges the record, remembers its identity in the record filter and counts it in `app_discarded`. The Client removes the record through the existing ACK path. `REFUSED` still keeps it eligible for retry.

Check: `discarded_flash_record_leaves_the_queue_after_a_repeated_ack` in `test_delivery`. It fails without the fix. After a lost ACK the first record leaves flash and a later sample is accepted. No board has run it.

## ERR-264 — A replaced Client board can stay refused

Severity MEDIUM. Operating procedure. Status FIXED — UNVERIFIED. Iteration 094, found by audit.

A new board with the image of an existing Client starts its boot number at a random value. Within a session the Gateway refuses DATA with a boot number below the last one of that Client, and nothing but a new session ends this. For two uniform random starts the chance is about one half (`ANALYTICAL`). The operations page named the RESET of the Gateway only for a repeated installation on the same board, not for a new one.

Fix: a procedure to [replace a defective Client board](OPERATIONS.md#replace-a-defective-client-board), with the RESET of the Gateway, in both languages. The rule for boot numbers does not change: it refuses replayed DATA of an earlier boot.

Check: scratch host test (`HOST_SM`), 2 Clients, board replaced at 3000 s, seeds 1 to 3. Without a Gateway reset the new board had no DATA accepted until the end at 9000 s. With a reset at 4000 s it delivered in all three. Its random source is fixed, so three of three is no estimate of the chance. The test is not in the tree. No board has run the procedure (B9).

## ERR-265 — The table builder made a table that the Beacon cannot carry

Severity MEDIUM. Span builder, wire v10. Status CLOSED — VERIFIED. Iteration 094.

A Beacon carries at most 128 table slots, and up to 216 only with a compact list. The builder allowed 216 as soon as it tried a list, also if no Client entered the list. `sealSpan` refused such a table, so the Gateway sent no Beacon and waited one frame of 7.5 s.
Random states with mixed report periods and a limit of 1 % gave 210 refused tables in 25,000 with 128 Clients and 33 in 25,000 with 60 Clients (`HOST`). Without a limit there was none. In the studies there was none: 0 of 254,327 tables in the 123 cells of plan 7 and 0 of 51,676 in the 40 cells of plan 8, seed 1.

Fix: a table that ends without a member of a list and with more than 128 slots is filled again with the limit of 128. As a second line, a Gateway whose table is refused builds once more without a list and logs `V10_BEACON_TX` with `table_refused` (commit `aab5912`).

Check: `every_built_table_fits_the_beacon` in `test_beacon_frame_v9` and `a_refused_table_is_built_again_without_a_list` in `test_wire_v9_pair`. Both fail without the fix.
In the 243 repaired states the slots for each squared Beacon distance are 1.00 to 2.15 times those of a build without lists, so the plain table loses nothing by this measure. Of the 49,757 other tables 6 changed. In them a refused table had won the first search and so opened the search for turns.
An engine with the fix gives the same files as before in all 123 cells of plan 7 and all 40 cells of plan 8, seed 1, except the three columns of computing time.

## ERR-266 — The Gateway took new samples for old ones after a long gap

Severity LOW. Demand estimator of the Gateway. Status CLOSED — VERIFIED. Iteration 094.

Record numbers have 16 bits. The estimator took a record as an old one of the queue if its number was up to 32,768 behind the last one, without a look at the time. After a gap of 32,768 samples or more in one stream, new samples looked old. The estimator then ignored them until the numbers wrapped: 32,535 samples after a gap of 33,000 (`HOST`). The application received every sample. Only the schedule kept the old sample time and rate.

Fix: a number behind the last one is old only within 4,369 frames (9.1 h) of the last sample. At the shortest interval of the built-in sampler, 1 s, that time holds at most 32,768 samples (commit `856a6b8`). A true old record that comes later than that counts as new until the next sample, and does not change the rate. An application that submits more often than once a second is not covered.

Check: `a_long_gap_in_the_numbers_is_no_old_record` in `test_wire_v9_pair`. It fails without the fix. The engine does not use this rule.

## ERR-267 — A transmitter that stopped was never restarted

Severity MEDIUM. Radio driver and radio supervisor. Status FIXED — UNVERIFIED. Iteration 094, found by audit.

If no TX_DONE comes, the driver ends the transmission after 2 s. It then sets the chip to standby and is healthy again, so the supervisor saw no fault, although its header promised a restart for this case. A Gateway sent no Beacon any more. It also counted no slots, so it never took its Clients for unreachable and never restarted. A Client sent nothing any more and still showed `OK`. A failed start of a transmission had the same end at a Client: the next retune or reception cleared the fault before the 3 s of the supervisor were over.
Seen in a scratch bench with RadioLib 7.8.1 on a model of the SX1262 at the level of its SPI commands (`HOST_SM`): the last Beacon left just before the fault, and none followed in the remaining 2400 s. How often an SX1262 fails in this way is NOT MEASURED.

Fix: the driver counts transmissions that fail in a row (`RadioDriver::txStalled`). After two the supervisor treats the radio as faulty and restarts it with its usual pace and limits. TX_DONE and a restart clear the count. One lost TX_DONE costs no restart. A refusal by the airtime account and a missed launch time do not count.

Check: `test_two_failed_transmissions_in_a_row_stall_the_transmitter` in `test_radio_driver` and `a_transmitter_that_stops_comes_back` in `test_virtual_bench`, for both roles. The second one fails without the fix. No board has run it (B11).

## ERR-268 — Failed retunes filled the log

Severity LOW. Gateway and Client link. Status CLOSED — VERIFIED. Iteration 094.

The link tries a failed retune again after 5 ms and logged each failure. A chip that lost its settings while the supervisor waited 300 s for its next attempt gave about 60 lines a second on the host. The log queue has 16 lines, so other events could be dropped.

Fix: one `retune_error` line for each row of failures. `radio_errors` still counts all of them.

Check: `a_row_of_failed_retunes_gives_one_log_line` in `test_runtime`. It counts 124 lines in 2 s without the fix.

## ERR-269 — A radio start could wait for BUSY without end

Severity MEDIUM. Radio adapter. Status FIXED — UNVERIFIED. Iteration 094, found by reading RadioLib 7.8.1.

`SX126x::config()` calibrates the chip, waits 5 ms and then reads BUSY in a loop without a limit. The loop watchdog is off during a radio start (ERR-098), so a board in this loop would stop until a RESET or a power cycle. This can happen at boot and in each restart by the supervisor.
The window is small. The calibration command has its own limit of 1 s, so a chip that holds BUSY high from this command on, or from the start, already gave an error. BUSY must fall after the calibration and rise again within about 5 ms, for example after a dip of the supply. On a model of the SX1262 at the level of its SPI commands with the real RadioLib (`HOST_SM`), `begin()` had not returned after 600 s in this case. How often a board meets it is NOT MEASURED.

Fix: `RadioHal`, a HAL of the firmware over the one of RadioLib. During `begin()` a wait of more than 3 s for BUSY reads low once. The next command then meets its own limit, and `begin()` ends with code -705 after about 6 s. The supervisor goes on with its usual pace and limits, so the board needs no restart. 3 s is more than two limits of 1 s in a row, so no other wait changes: a silent chip still gives code -2 after 20.1 s on the model. Outside `begin()` BUSY is read as it is.

Check: `test_begin_returns_when_busy_stays_high_after_the_calibration` and `test_busy_is_read_as_it_is_outside_begin` in `test_sx1262_adapter`. The first one fails without the fix. Its fake copies the two waits of RadioLib. The model with the real library is not in the repository. No board has run it (B11).

## ERR-270 — The radio restart of a Client cut the Beacon that ended its outage

Severity MEDIUM. Radio supervisor. Status FIXED — UNVERIFIED: fixed, not checked on a board. Iteration 094, wire v10, found by audit.

A Client without a Beacon restarts its radio after three observed Beacon spacings, but not before 60 s. It counted this time from the end of its last Beacon. Beacons start on a grid of 7.5 s, so the time ended just when another Beacon could be on air. A Beacon that started a little later than the last one, or was longer, was still in reception, and the restart cut it.
Without a transmit-time limit this hit the fourth Beacon after three lost ones. Under a limit with even spacing it hit the third one after two lost ones, which costs another spacing, up to minutes. In a scratch copy of the virtual bench with bursts of lost Beacons (`HOST_SM`, 8 seeds of 5,400 s, 1 to 24 Clients) the Clients missed 48 Beacons in this way, with 706 restarts. At 1 % with 6 Clients that lose two Beacons in each nine, it was 18 Beacons in 8 h. No packet was sent at a wrong time.

Fix: the time without a Beacon now also covers the launch windows, the clock error and the longest Beacon, 1.4 to 1.5 s together (`MulticlientLink::lastBeaconUs`). The states `LINK_LOST` and "searching" of a Client come later by the same time.

Check: `a_radio_restart_does_not_cut_the_beacon_that_ends_an_outage` in `test_virtual_bench`, 8 Clients with a clock error of 100 ppm and three outages of three Beacons each. There is no restart, and 21 without the fix. The same runs of the scratch bench miss no Beacon with the fix. No board has run it (B6).

## ERR-271 — One wrong read at the start hid the newest snapshot of the queue

Severity MEDIUM. Queue in flash, Client. Status FIXED — UNVERIFIED: fixed, not checked on a board. Iteration 094, firmware `0.4.0-alpha.1`. Found with a fault model of the flash. Older than ERR-272.

At the start the store reads the snapshots of all sectors once. One wrong bit in the commit word of the newest one made it look like a cut write, and the store took the snapshot before it without a message. An accepted sample was then lost, or an acknowledged one came back. The next change of the queue overwrote the good snapshot. The limit named in ERR-253 covers the same bit when it is wrong in the flash itself.
One read that failed at the start closed the store, and the Client kept its radio off until a reset (`delivery_store_unavailable`).

Fix: `begin` tries a failed read again, at most twice. It reads a sector again when the contents are valid and the commit word is neither the right one, zero nor blank. Only a second equal answer counts, after at most three reads.

Limits: a commit word that is wrong in the flash itself is still taken as a cut write, because a power cut in the write of the word leaves the same picture. The same wrong bit in two reads in a row still hides the snapshot.

Check: `a_bad_read_at_the_start_is_tried_again` in `test_delivery` spoils each bit of the word and each read of the start, at six places of the ring. It fails without the fix. `a_cut_commit_word_is_not_taken_for_a_wrong_read` keeps the behaviour after a cut. In 40,200 starts with one read fault each the fault model counted 127 lost and 94 returned samples before, and none after (`HOST_SM`). How often a read fails or is wrong on a board is NOT MEASURED.

## ERR-272 — One failed read closed the flash queue until a reset

Severity MEDIUM. Queue in flash, Client. Status FIXED — UNVERIFIED: fixed, not checked on a board. Iteration 094, firmware `0.4.0-alpha.1`. Found with random faults in the complete firmware.

The store reads each snapshot back after its commit word. If this read failed or gave a wrong byte, the store closed itself, because the snapshot could count or not. Nothing opened it again before a reset. The Client then stored no new sample and removed no delivered one, while the radio went on and `HEALTH` showed `state=OK`.
ERR-252 covers a failed erase and a failed check before the commit word, not this case. In runs of 12 h with 8 Clients and random faults, 2 of 6 seeds ended with a Client that had delivered nothing in the last 4 h, all of them without a fault (`HOST_SM`, seeds 3 and 5).

Fix: the next change of the queue first reads the commit word again. If the flash answers, the store clears the word, checks that, marks the sector as skipped and goes on in the next one (`FlashRecordStore::settle`). The caller had heard of a failure, so the state before that change is the right one. `DELIVERY_SECTOR` reports the sector. While the flash does not answer, the store stays closed as before.
A store that `begin` refuses stays closed.

Limit: a reset between the failed read and the next change can still find the snapshot valid. The sample is then in the queue although the caller got `STORE_FAILED`, as before this change.

Check: `an_unreadable_commit_is_settled_when_the_flash_reads_again` in `test_delivery`, for a new sample and a removal at six places of the ring, each with a restart. It fails without the fix. The same two seeds then end with every Client delivering. How often a read fails on a board is NOT MEASURED.

## ERR-273 — A test of the unreachable alarm passed or failed by the random waits

Severity LOW. Host test, no fault of the firmware. Status CLOSED — VERIFIED on the host. Iteration 095, firmware `0.4.0-alpha.1`.

`refusing_store_does_not_make_unconfirmed_clients_unreachable` in `test_wire_v9_pair` expects that no Client counts as unreachable while the application refuses each record. It ran one sequence of random waits. With wire v11 the sequence is another one and the test failed.
With 150 sequences one Client misses eight turns in 24 of them with the rescue rule of wire v10 and in 36 with wire v11. In none are all Clients unreachable, and only this restarts the radio of the Gateway.

Fix: the test accepts one unreachable Client and checks that `HEALTH` then shows it. What still needs a board: nothing.


## ERR-274 - A late Beacon left a wrong clock measurement

Severity MEDIUM. Status FIXED — UNVERIFIED. Iteration 095, Client, wire v11. It needs a Beacon that comes late, as over a relay or by a replay.

The Client measures its clock on two Beacons and then uses the rescue slot for up to 4 h. If one of the two was late but inside the tolerance, the measurement is wrong. Nothing removed it, also not when later Beacons proved the time reference wrong.
The first fix cleared it only when the time reference went after a refused Beacon. Two cases stayed (`HOST_SM`, one packet at most each 20 s):

- The wrong reference expired in silence, so no Beacon was refused. Three live Beacons and silence followed: 52 of 110 rescue packets lay outside their slot.
- The first two Beacons of a new reference were 300 ms late. The Client refused the live ones until the tolerance had grown, and then measured from the late one: 278 of 439 packets lay outside.

Fix: each later Beacon of the session must start where the last one and the measured clock put it, within 80 ms + 60 ms × gap / baseline + 7 ppm × gap. Otherwise the measurement ends (`measureDrift`). The next baseline is less likely to begin at a late Beacon: until there is a new measurement a gap above 480 s begins it again, and a refused Beacon always does. This replaces the first fix.

Checks in `test_span_evidence`: both cases, the case of the first fix, the start of the next baseline, and two controls. A plain expiry keeps the 4 h. 1,280 honest runs with up to ±100 ppm, launches 0 to 60 ms late and a later change of ±7 ppm keep the measurement.

An independent sweep of 2,352 runs with late Beacons, clock changes, losses and resets (`HOST_SM`) had 12,759 of 692,988 rescue packets outside before the fix and 980 of 648,312 after it. None of 336 honest measurements was lost.

Limits: 625 of these 980 come from a first Beacon that is late at a Client without a measurement. Nothing tells the Client that. A short baseline gives a wide bound after a long silence: with a baseline of 464 frames and a gap of 928 frames it is 249 ms, so a Beacon 200 ms late passes. Delays of 100 to 200 ms can still start a wrong baseline, and in a few classes more packets lie outside than before, at most 165 of 539. See RR7 in the [threat model](THREAT_MODEL.md). A real late time stamp and the 7 ppm are NOT MEASURED. B10 must show on two boards that the measurement stays over hours.

## ERR-275 - The Gateway used the rescue rule of an unsent Beacon

Severity LOW. Status FIXED — UNVERIFIED. Iteration 095, Gateway, wire v11.

If Beacon preparation or launch failed, the Gateway listened for rescue DATA during the pause using the newly selected rule. Clients still followed the last rule sent. The Gateway now retains the sent rule and restores it in `waitForBeacon`. Check `an_unsent_beacon_does_not_change_the_rescue_frames`. B4 must check listening across a deferred Beacon.

## ERR-276 - Old rescue DATA can overlap the restarted Gateway

Severity MEDIUM. Status FIXED — UNVERIFIED. Iteration 095, Gateway, wire v11.

Blind Clients keep transmitting on the old grid. Adaptive Mode listens for them before the first Beacon and can shift its grid on a received old rescue packet. The first damaged packet moves it too. Resume listening between first-Beacon attempts if airtime delays the launch. When the Gateway hears no old packet, collisions remain possible. See ADR-124.

The first repair waited 15.160 s and answered a damaged packet with one more frame of listening. With the rule of every 3rd frame the next old packet came 22.5 s later, after that frame, and about 39 % of all restart times had no old slot in the wait at all. Packets of many blind Clients can also collide each time, so waiting longer does not help. The end of a damaged packet shows the grid as well. A loop that stopped for more than about 7 s at the end of the wait gave a wrong shift, because the unsigned time difference went below zero. The 5 s watchdog restarts a board before that.

Iteration 096: the Gateway stopped listening at its first Beacon and then waited for answers in a span in which no Client sends. It now listens for the old grid there too, and a move takes the next frame number (ADR-124). Checks: `the_span_of_the_first_beacon_still_finds_the_old_grid` and `the_silent_first_span_keeps_the_order_of_the_turns`.

2026-12-30. Keep 24.022 s after a restart at a 32 B ceiling. The tested 15.160 s hold brings the first record 7 to 9 s earlier with no blind Clients, but increases overlap from 0.5 % to 3.3 % with 16 blind Clients using every third frame (`HOST_SM`). See ADR-124.

Checks in `test_span_evidence`: an old packet in the hold, `a_damaged_old_packet_shows_the_old_grid`, `a_restarted_gateway_listens_for_a_whole_rescue_period`, `a_stalled_gateway_still_finds_the_old_grid`, and airtime deferral in both modes. B1 must check the wait and B4 the overlap on air.

## ERR-277 - A departed Client held the rescue slot open

Severity LOW. Status FIXED — UNVERIFIED. Iteration 095, Adaptive Gateway, wire v11.

The rescue rule counted boards that had stopped answering permanently. The Client no longer counts once more than 1,920 frames (4 h) have elapsed since its last answer or rescue DATA in the session (ADR-123). Check `a_dead_client_counts_for_4_hours_in_the_rescue_rule`. B4 must check that a departed Client stops contributing to the count.

## ERR-278 - A periodic Client with no due hint counted as silent

Severity LOW. Status FIXED — UNVERIFIED. Iteration 095, Adaptive Gateway, wire v11.

A Client whose next sample lay beyond the hint range could count as silent during the wait. Count a missing sample only with a known due time or irregular traffic (ADR-123). A Client whose last DATA was both unconfirmed and refused by the application has no due hint or irregular flag, so it cannot count as silent. Check `clients_that_report_each_hour_are_not_silent_in_the_rescue_rule`. B4 must check the advertised rule with hourly reporters.

## ERR-279 - Missing SNR kept an answering Client out of the rescue count

Severity LOW. Status FIXED — UNVERIFIED. Iteration 095, Adaptive Gateway, wire v11.

The old count used the SF adaptation history, which is empty when SNR is unavailable. Count answer history from the demand state (ADR-123). Check `the_rescue_rule_needs_no_snr`. B4 must check the rule on a fixed-SF image.

## ERR-280 - Rescue DATA reset the silence of a Client that missed the Beacon

Severity MEDIUM. Status FIXED — UNVERIFIED. Iteration 095, Adaptive Gateway, wire v11.

The scheduler treated rescue DATA as an answer to a table poll. This cleared misses and gave table time to Clients that could not hear the Beacon. The Gateway keeps the record and its timing and link information. Rescue DATA keeps the Client known for 1,920 frames and leaves its table poll and silence counters as they were (ADR-125). After this change the host bench counted 36 Gateway radio restarts instead of 3. The Gateway now requires a sample at least 480 s overdue for the missed-announcement restart path.

Checks: `rescue_data_is_no_answer_to_a_table_slot`, `rescue_data_changes_only_the_next_sample`, `rescue_data_makes_a_client_count_that_never_answered`, `rescue_data_and_the_receiver_watch`, `the_rescue_rule_counts_a_client_for_1920_frames`, and `a_gateway_that_hears_nobody_restarts_its_radio_each_hour`. B4 checks allocations and delivery on boards.

## ERR-281 - The wire v11 study omitted samples refused by a full queue

Severity HIGH for the results, host model only. Status CLOSED — VERIFIED on the host. Iteration 095, default queue comparison.

The model skipped record numbers for samples refused by a full queue. Firmware counts them, so a gap can inform the Gateway's rate estimate. Omitting the gap made the model learn too low a rate for some Clients. The final comparison enables refused-sample counting in both arms and reports delivery as a share of all generated samples. See the [comparison](../research/README.md#wire-v11-development-results).

Test, noted 2026-12-30: `test_queue_of_the_engine_follows_the_numbers_and_the_line_of_the_firmware` in `tools/test_experiment_engine.py`.

## ERR-282 - The wire v11 study used different sample selection times in its two arms

Severity HIGH for the results, host model only. Status CLOSED — VERIFIED on the host. Iteration 095, wire v10 baseline.

The earlier engine moved selection to launch in the v11 arm while the v10 arm could still select earlier. The final comparison applies launch-time selection to both arms. See the [comparison](../research/README.md#wire-v11-development-results).

Test, noted 2026-12-30: `test_wire_v10_and_v11_table_launch_reads_the_latest_sample` in `tools/test_experiment_engine.py`.

## ERR-283 - A dead transmitter showed OK under a duty limit

Severity MEDIUM. Status FIXED — UNVERIFIED. Iteration 096, radio driver and radio supervisor, wire v11, found by audit. Older than wire v11.

After two failed transmissions the supervisor restarts the radio (ERR-267). The restart clears the count of failures, and 60 s without a new fault ended the recovery and cleared the attempts. At a limit of 1 % two transmissions are more than 60 s apart, so a transmitter that never works again looked healthy between them. In the virtual bench with 2 Clients, a limit of 1 % and a transmitter dead from 3,600 s on (`HOST_SM`, seed 1), the Gateway showed `OK` for 12,840 of 14,340 s and a Client for 12,592 s, and neither reached `RADIO_DEGRADED`. Without a limit both did.

Fix: `RadioDriver::txUnproven` is true from a restart after such a stall until a TX_DONE. As long as it is true, a healthy minute does not end the recovery. The same runs then show `RADIO_DEGRADED` for 12,977 s and 13,178 s and `OK` only for 201 s and 149 s, before the first restart. The number of restarts of all boards is the same, 33 and 29. A board with nothing to send stays in `RADIO_RECOVERING` until its next transmission.

Checks: `a_transmitter_that_stays_dead_shows_degraded` in `test_virtual_bench` for both roles, which fails without the fix, `an_unproven_transmitter_keeps_its_attempts` in `test_recovery`, and `test_two_failed_transmissions_in_a_row_stall_the_transmitter` in `test_radio_driver`. No board has run it (B11).

## ERR-284 - The Client showed a frame number of the old session

Severity LOW. Status FIXED — UNVERIFIED. Iteration 096, Client status, wire v11, found by audit. Older than wire v11.

The status takes the larger of the frame of the last Beacon and the frame planned last. The second one stayed from the old session after a Gateway restart, until the Client planned a frame again. In a host run the Client heard one Beacon of session 2 and missed the next three: for 60 s it reported session 2 with frame 122, while the Gateway was at frame 1. This went into `frame` of `V11_LINK_STATUS` and the display.

Fix: a Beacon without a continuous time reference sets the planned frame to its own number. Nothing is planned at that moment, so no slot and no packet changes: the 38 report lines of `test_virtual_bench`, 20 in Adaptive Mode and 18 in Rotation Mode, are the same with and without the fix. Some of these runs reset the Gateway.

Check: `the_status_shows_no_frame_of_an_older_session` in `test_fault_injection`. It fails without the fix. No board has run it (B12).

## ERR-285 - A session floor that was not saved was shown as saved

Severity LOW. Status FIXED — UNVERIFIED. Iteration 096, Client session floor, wire v11, found by audit. Older than wire v11.

A Client writes its session floor to flash once for each newer session (ADR-071). If that write failed, it never tried again in that session, and `SECURE_PROFILE` showed the number from RAM without a sign. After a reset the floor was the older one, so the Client could accept Beacons of an older session again (TH3 of the [threat model](THREAT_MODEL.md)). In a host run with one failed write of session 6, 1,000 more confirmations wrote nothing, the status showed 6, and after the reset the floor was 5.

Fix: `FirmwareRuntime::retryFloor` writes the floor again 600 s after it saw the failure and then at most every 600 s, in a window of 500 ms without a radio deadline, as for the restart history (ERR-260). A flash fault that stays costs at most 144 tries a day, and one that passes leaves the floor unsaved for about 600 s. A newer session still writes at once. Each new try logs `FLOOR_SAVE`. `SECURE_PROFILE` has the new field `floor_saved`. The number itself is still the one from RAM, because the recovery of a Gateway session needs the highest one.

Check: `a_session_floor_that_was_not_saved_is_saved_later` in `test_virtual_bench`, with a fault that stays and one that ends after 1,500 s. It fails without the fix. A Client that resets before the next try still loses the number. No board has run it (B12).

## ERR-286 - A repeat did not refresh the window of its record

Severity LOW. Status CLOSED — VERIFIED on the host. Iteration 096, Gateway delivery filter.

A repeated record can still wait in the Client queue after the Gateway has recorded it. The receiver suppresses the repeat, but used to leave its window marked as unused. Refresh that window. When two windows cover a sequence number, choose the one that already contains it before choosing an overlapping window. The earlier patch chose the first covering window and could move it, increasing duplicate deliveries in eight of 18 queue-model cells. With at most 2 % restart probability per span, 400 seeds and 2,000 spans per cell, duplicate deliveries across 12 cells were 2,365 before the patch, 2,214 with the first patch and 1,636 with the corrected patch. Across six cells at 10 % restart probability the counts were 58,332, 49,713 and 49,811. The application still needs its durable duplicate key.

Checks: `a_repeat_keeps_its_record_in_the_filter` and `a_repeat_is_not_written_into_a_second_window` in `test_delivery`. Both fail without the repair. The second also fails with the first patch.

## ERR-287 - A silent radio recovered only on hourly retries

Severity MEDIUM. Status FIXED — UNVERIFIED. Iteration 096, both roles. Follow-up to ERR-261 and ERR-262.

The 3,600 s retry interval survived the move to radio-only restart. The Gateway also waited up to 7,200 s without DATA. Use 600 s retries and a 4,200 s Gateway silence limit. The earlier overdue-sample path stays at 480 s with all Clients marked unreachable. In the two-Client host fault runs, the worst slowest recovery fell from 6,322 to 3,322 s. ADR-127 records the tests, costs and refused intervals.

Checks: `a_gateway_receiver_that_stops_before_the_first_data_comes_back`, `a_gateway_that_hears_nobody_restarts_its_radio_again_and_again`, `a_receiver_that_stops_during_an_outage_comes_back` and `hourly_reports_are_no_reason_for_a_radio_restart`. B11 checks the retry cadence and hourly traffic on a board. On air: NOT MEASURED.

## ERR-288 - The full-registry test depended on the tests before it

Severity LOW. Status CLOSED — VERIFIED on the host. Iteration 096, `test_virtual_bench`.

The entropy counter ran across tests. Six starts gave 13, 14, 17, 16, 13 and 15 Beacons with lists in a test that required a list in more than half of the Beacons. The Gateway can take about an hour to learn the full registry. Reset the entropy counter before every test and give `a_full_registry_shares_the_channel_by_lists` 4,800 s. Keep the old bounds and require each Beacon after 3,900 s to list all 128 Clients in turn order. This is a host test repair.

## ERR-289 - Held samples took every turn from the store

Severity HIGH. Status FIXED — UNVERIFIED. Iteration 096, default Client flash queue, wire v11.

The first held-sample rule gave each new refusal priority over accepted records. With eight Clients at 10 s and a 1 % limit, the one-hour `HOST_SM` run on seed 890001 heard all 344 Client Beacon receptions in both arms. Stored deliveries fell from 1,095 to zero. Total distinct deliveries rose from 1,095 to 1,101 and mean age fell from 6.2644 to 3.6119 report periods. All 64 stored records still occupied the queues at the end of each run.

ADR-126 gives stored records turns in `payload_queue.cpp`. The host regression `accepted_records_keep_a_share_of_the_slots` reports 917 stored deliveries with holding and 1,095 with skipping. `each_stored_record_goes_out_within_sixteen_data` checks first attempts and attempts after lost ACKs. `a_rescue_slot_prefers_the_newest_sample_and_uses_no_turn` checks the separate rescue order. See the [queue record](../../logs/test/iteration-096-default-queue.md#limits). On air: NOT MEASURED.

## ERR-290 - A failed queue flash silenced new samples

Severity MEDIUM. Status FIXED — UNVERIFIED. Iteration 096, built-in Client sampler. Found by the second reader. The fault predates the turn rule.

With a failed queue flash and a working radio, the sampler retried each new sample until it expired, then skipped it. It sent no new samples. In `b18ff80` the sampler still retries the first eight consecutive failed writes so it can step over bad sectors. Holding on the first failure could lose a sample that the next sector could store (ERR-251). If the next write fails too, the sampler holds that sample in RAM and tries each subsequent sample once when a write is possible. The sample can go out without being stored, and `STORE_FAILED` keeps incrementing `QUEUE.store_failed`. A successful write clears the failure streak.

With the flash still failing, 32,000 samples without an acceptance exhaust the record-number gap and stop new holds until restart. That is about 22 days at 60 s or 3.7 days at 10 s. The runtime check `a_dead_flash_does_not_silence_the_sampler` covers the threshold, the record-number limit, a successful write and restart. `a_client_with_a_dead_flash_goes_on_sending` checks delivery on the virtual bench. Both passed on the host and fail without the fix. On air: NOT MEASURED.

## ERR-291 - A filled queue stays full at some report periods

Severity MEDIUM. Status FIXED — UNVERIFIED. Repaired in iteration 097, not in 096. Slot planner of the Gateway, wire v11. Found by audit. No record is lost and none arrives twice.

With a limit of 1 % a Client keeps a rest between two DATA, in frames of 7.5 s: 3 at SF7, 4 at SF8, 7 at SF9 and 13 at SF10. If the report period is shorter than two rests, a queue that filled once can stay full, also on a clean link. The wait before the first Beacon after a start is enough to fill it. Each record then arrives late, about 4 min at 30 s.

Input: one Client, 32 B, a limit of 1 %, no loss, 12 seeds of 4 h (`HOST_SM`). Records in the queue at the end of the run:

| SF | Period | Records at the end |
|---|---|---|
| 7 | 30 s | 8 in four seeds, 6 in two, 3 in six |
| 7 | 25 s, 27 s | 5 to 8 in six and seven seeds, 3 or 4 in the others |
| 7 | 26, 29, 31, 33, 37, 38 and 45 s | 1 to 4 in all seeds |
| 9 | 60 s | 8 in three seeds, 6 in nine |
| 9 | 75 s | 5 to 7 in nine seeds, 1 in three |
| 9 | 58, 61, 62, 65, 67, 80, 90, 91, 110 and 120 s | 0 to 2 in all seeds |

Root, in `span_schedule.h`: `served()` puts the next table slot right after the next sample, so the Client gets one slot for each sample. `older()` gives a slot for waiting records only where a full rest is free on both sides. With a period below two rests there is no such frame. A period that slips against the frames opens one now and then. The study engine shares the code and shows the same.

A trial change of two lines in `served()` empties the queue in the first case: 2 records and a mean age of 0.760 periods against 8 and 1.242 in one 2 h run. In the engine it made the data of 16 Clients about 4 % older, and it is not tested in larger networks or in the joint cells. It changes the planner and the numbers of the studies, so it needs its own limits and new seeds. Until then use 31 s for 30 s, 61 s for 60 s, or `LATEST_VALUE`, which has no such queue.

**Repaired on 30 December 2026 in iteration 097.** The slots of a Client with older records now come one rest apart if its period is below two rests, except in a crowded table (ADR-128). The virtual bench test `a_queue_that_an_outage_filled_empties` fails without the repair and passes with it. After an outage of 10 min the queue fell to one record or none in each 10 min of an hour in 80 of 80 runs of the complete firmware, against 25 of 80 before (`HOST_SM`, 30 s at SF7 and 60 s at SF9). The periods 31 s and 61 s are no longer needed. In a network of 16 Clients after the same outage 0 of 128 Clients stayed above one record through a full window of 10 min at 30 s and SF7, and 2 of 128 at 60 s and SF9 (`HOST_SM`, seeds 899211 to 899218, [rows](../../logs/test/iteration-098-step.md)). The runs of the cure did not cover SF8 and SF10. What stays: in a crowded table the old rule holds, and a Client whose period is shorter than one rest gets more samples than slots. In some mixed networks the other Clients pay for it (ERR-293). No board has run it. [Record](../../logs/test/iteration-097-drain.md)

## ERR-292 - A grid move leaves a Client that heard only the first Beacon

Severity LOW. Status WONTFIX, an accepted limit since iteration 097, not repaired. Gateway, Adaptive Mode, wire v11, since `f163c5c`. Found in the fault runs.

Input: the complete firmware with nine Clients, a limit of 1 %, random faults and seed 22 (`HOST_SM`). In three of the 30 runs with wire v11, all with this seed and different clock changes, five rescue packets of one Client ended up to 254 ms after their frame. In iteration 095 no run had one. No packet overlapped another, no record was lost and the Client came back. The packets can also meet a Beacon or a table slot.

Root: a restarted Gateway listens for the old rescue grid in the span of its first Beacon too, and an old packet there moves the grid (ADR-124). In seed 22 the move was 6.105 s. The Client heard the first Beacon and none after it for 1,073 s, until its own reset. It kept the grid before the move, where its slot starts 5.477 s into the frame. On the new grid that is 6.872 s, and the packet of 0.862 s ends after 7.5 s. The next Beacon that the Client hears ends this. Without the move this Client would have had the right grid.

What stayed open in iteration 096: the comparison for the move counted only blind Clients of the old session. How often a Client hears the first Beacon and no later one was not measured. [Fault runs](../../logs/test/iteration-096-fault-runs.log)

**Accepted as a limit on 30 December 2026.** A Client that hears the first Beacon after a restart, and none after a grid move, sends about six rescue packets outside its slot in 20 minutes and gets no record through until it hears a Beacon. In 747 simulated restarts with poor downlinks this happened 0 times (upper bound about 0.4 %). In 38 forced cases its next record came about 590 s later (`HOST_SM`). Two narrower moves and no move at all were compared over all Clients. None met the limits fixed before, and without a move all Clients wait longer (ADR-124). In the fault runs of iteration 097 no packet left its slot, also with seed 22. That is another course of events and no repair. On air: NOT MEASURED. [Record](../../logs/test/iteration-097-grid-move.md)

## ERR-293 - Neighbours pay for the drain in mixed networks

Severity MEDIUM. Status OPEN. Iteration 097, slot planner of the Gateway, wire v11, since ADR-128. Found by the second reader. No record is lost.

Input: 96 Clients, half at 60 s and half at 300 s, SF7 to SF10 mixed, a limit of 1 %, 10 % of Beacons and DATA lost, a queue of eight, 48 h (`MODEL`). Expected: a Client that empties its queue costs the others nothing that counts. Observed: the Clients at 300 s get data 1.156 [1.088, 1.227] times as old as without the drain on seeds 895301 to 895308, and 1.101 [1.059, 1.144] on the fresh seeds 898101 to 898116. The mean over all Clients is 1.000 and 1.011, so the limits of the repair did not show it. The neighbours are the Clients with the longer report period. Whether a slow Client had older records itself was not counted in the ratio.

| Clients, fast / slow period | Neighbours, first seeds | Fresh seeds |
|---|---|---|
| 96, 60 / 300 s | 1.156 [1.088, 1.227] | 1.101 [1.059, 1.144] |
| 64, 30 / 300 s | 1.081 [1.033, 1.132] | 1.085 [1.053, 1.118] |
| 64, 45 / 300 s | 1.050 [1.008, 1.094] | 1.029 [1.015, 1.043] |
| 80, 30 / 300 s | 0.846 [0.740, 0.967] | 0.829 [0.739, 0.930] |

Four other networks changed by at most 1.6 %: 48 and 128 Clients, 64 with a quarter at 30 s, and 96 with one SF.

Root, in `span_schedule.h`: the compact list takes only Clients whose spacing is its common one. With a report period of 60 s that is 8 frames. A draining Client at SF9 gets 7 frames in `step_`, leaves the list, needs an entry of its own and takes frames ahead of others. In the 96-Client run the list falls from 31 to 21 members, and in 419 of 917 tables a table of turns wins instead, which leaves 20 samples without a slot and not 9. Without that line in `step_` the ratio is 1.019 [0.989, 1.049].

A changed guard, which drains only if no other Client gets its slot later, removed the loss (worst 1.007 [0.992, 1.021]). It missed one of its limits, 1.0302 against 1.03 with 16 Clients at 60 s, and was refused. Its price: networks of 96 and 128 Clients with mixed SF almost never drain, so their queues would stay full as in ERR-291.

Taking the shorter step out is no repair either (iteration 098). It removes the loss, worst 1.006 [0.995, 1.016], but networks need that step: with 16 Clients 30 of 128 stayed above one record through a full window at 30 s and SF7, against 0 with it, and 38 against 2 at 60 s and SF9 (`HOST_SM`). [Record](../../logs/test/iteration-098-step.md)

Not tried: only one Client in each span leaves the common list and gets the shorter step, in turn, and only if every other slot stays in place.

Until a repair: use `LATEST_VALUE` if only the newest value matters. Without a queue the ratio is 1.000. [Record](../../logs/test/iteration-097-drain.md#the-neighbours-pay-in-some-networks) · [Refused guard](../agents/STATE.md#scope-of-iteration-097)

## ERR-294 - A dead span erases what rescue DATA told

Severity LOW. Status FIXED — UNVERIFIED. Repaired in iteration 098. Gateway, Adaptive Mode, wire v11, since ADR-125. Found by an outside review. No record is lost.

Expected: DATA in a rescue slot leaves the misses of the table alone, and the Gateway keeps the record, its time, the next sample and the last send time (ADR-125). Observed: if the span of that DATA was dead, the Gateway put all of this back at the end of the same frame, and again after each later frame of the span.

Root: `DeadSpan` copied the whole state of each Client at the Beacon and restored it, except for a Client that answered in the span. ADR-125 made rescue DATA no answer, so this exception no longer covered it.

What followed (`HOST_SM`, nine Clients at a limit of 1 %, one of them without a Beacon and with a sample each 10 min):

| | Before | After |
|---|---|---|
| Table slots for that Client before its next sample is due | 7 | 0 |
| The Client had restarted before the rescue DATA: its next record counts as | an old one | a new one |

In the second case the stream was the new one and the record number still that of the old stream. The Gateway passed the records on, but took nothing from them for the rate of the Client, as long as the numbers looked older.

Repair in `span_schedule.h`: only the six fields that an empty slot writes go back, and the last send time goes back to the rescue DATA if there was one. The copy is 2,560 B smaller, and so is the static RAM of the default image (66,768 B at `b8f1ab84`). The tests `a_dead_span_keeps_what_rescue_data_told` and `rescue_data_in_a_dead_span_keeps_its_news` fail before the repair and pass after it. The study engine uses the same class. Two inputs differ there, both older than this repair: the firmware keeps the send time of a refused rescue DATA too, the engine only that of an acknowledged one, and the engine skips a record that jumps from 1 to 32769 in one stream, which the firmware takes. In the 40 joint cells 295 of 480 rows changed on development seeds 890201 to 890212, and the mean age is 1.0003 [0.9929, 1.0077] times that before (`MODEL`), so no change of the age is shown. Rotation Mode has neither dead spans nor rescue slots. No board has run it.

A second reader compared 100,000 random spans with a copy that got only the DATA. All 500,000 ends of dead frames were equal byte for byte (host probe, rows not archived).

The link test first depended on the random numbers of the tests before it: 8 of 31 other seeds failed, because the test was too strict and not because the repair failed. It now loses both Beacons around the sample and does not count probes of a silent Client as early slots.
Over 200 seeds it passes 200 times with the repair and 0 times without it (`HOST_SM`).

## ERR-295 - Misses after DATA in a reserved slot each count as a loss

Severity LOW. Status OPEN. Link estimate of the Gateway, Adaptive Mode, wire v11, older than ERR-294. Found by the second reader of ERR-294. No record is lost.

Input: a Client misses the Beacon of a span and sends in one of the two reserved SF9 slots of that span, which it knows from an earlier Beacon. It cannot know its table slots of the span and misses all of them. Expected: at most one loss for each Client and Beacon ([link rule](SCHEDULED_LINK.md)). Observed in a host probe with four such misses: two loss steps. The next answer at −12 dB leaves a bias of 0.042 dB, against 0.021 dB for one loss. In another probe of the class three such misses moved the next slot from SF7 to SF8.

Root, in `span_schedule.h`: `slotEmpty()` counts the misses of one Beacon once only if the Client did not answer since that Beacon. DATA in a reserved slot is taken as such an answer, although it shows that the Client did not hear the Beacon. Each later miss then counts, and a run of two or more counts as two losses. If the span is dead, `DeadSpan` leaves out this Client for the same reason, so its misses stay.

Effect: a slightly too careful SF for that Client. How often it happens was not counted, and on air it is NOT MEASURED. Not repaired before the planner is frozen for plan 9, because the effect is small and a repair changes the planner. No bench test is planned.

Note, 2026-12-30: plan 9 has run with this limit. One place for a repair is `slotEmpty()`, another `DeadSpan::endFrame`. It changes the frozen planner, so it waits for the [decision of the owner](../agents/STATE.md).

## ERR-296 - Two bounds of the report counted the Beacon header of wire v10

Severity LOW. Status CLOSED — VERIFIED (`ANALYTICAL`, `MODEL`). Research report, Propositions 2 and 3. Older than plan 9: the header grew from 43 to 46 bits with wire v11 (ADR-122). Found by a reader of the algorithms in iteration 099. No firmware changes.

Proposition 2 gave 603.4 and 625.7 ms as the lowest and highest constant of the Beacon airtime. For wire v11 they are 605.184 and 627.371 ms, over all 2,015 pairs of entries and frames that fit in 237 B. A counterexample to the old upper value: 16 frames with 49 entries and 49 acknowledged slots have 184 B and 943.104 ms, and the old bound allowed 942.4 ms.

Proposition 3 gave 26 sent Beacons at a limit of 2 %, and 46 with spans taken back. With the header of wire v11 they are 24 and 40. The old values were larger, so nothing exceeded them. The values at 0.5, 0.7 and 1 % (21 and 31) and without a limit (35 and 73) stay.

Root: `tools/experiments/bounds/wait_bound.py` had its own number 43, and the constants of Proposition 2 stood only in the text. The hostile search also left out the three bits and used an approximate pacing.

Repair: the tool takes the header from `tools/model_span_frame.py`, and the search passes the feedback of the firmware and uses its pacer. 108,000 wire v11 tables without and 108,000 with spans taken back have longest waits of 18, 18, 18, 20 and 30 sent Beacons, and 21, 21, 21, 30 and 57 with spans taken back. None exceeds its bound.

Check: `python -m tools.experiments.bounds.wait_bound` and `tools/test_wait_bound.py`.

## ERR-297 - The scorer of A4 rejects a healthy Client at the edge

Severity LOW. Status CLOSED — VERIFIED. Bench scorer `tools/bench_acceptance.py`, found by the reading of the operations page in iteration 099. Older than wire v11: since ERR-270. No firmware changes and no recorded bench result is affected, because A4 has not run on a board.

Expected: a Client that reports `LINK_LOST` as the firmware computes it passes A4. Observed: at a limit of 1 % and after a span of 32 frames the state can change 721.500 s after the last Beacon, and the next `health` line can come 7.5 s later, at 729.000 s. The scorer accepted at most 727.5 s. After the shortest threshold of 60 s it accepted 67.5 s, and the line can come at 68.934 s.

Root: ERR-270 gave the last Beacon 1.43 to 1.50 s more to end, in the firmware only. The scorer kept the threshold and one frame for the `health` line.

Fix: `last_beacon_us()` computes this time from the terms of `MulticlientLink::lastBeaconUs`: launch window, retune time, 100 ppm of the threshold, one launch window for each of the three Beacons and the airtime of 237 B at SF9. The outage has to last as long as the new bound, so it is up to 1.5 s longer too. The lower bound stays at the threshold.

Check: `test_a4_span_limit_uses_profile_pace_and_last_span` in `tools/test_bench_acceptance.py` passes a line at 729.000 s and refuses one at 729.001 s, and the same at 68.934 and 68.935 s. The two healthy cases fail with the old bound. `test_a4_waits_as_long_as_the_firmware` and static assertions in `test_runtime` hold the scorer and the firmware to the same three values. The bound leaves no time for a delay of the firmware loop or of the serial line, which is NOT MEASURED.

## ERR-298 - A radio restart deletes the planned packet of a Client

Severity LOW. Status CLOSED — VERIFIED on the host. Not checked on a board. Repaired in iteration 099. Client, wire v11. Found by the comparison of the firmware with the experiment engine for Clients that hear few Beacons. No record is lost.

Expected: a radio restart leaves the clock running, so the time reference and the plan of the frame stay valid. Observed: the Client kept the reference and deleted the plan. It sent nothing in that frame.

Root: `MulticlientLink::radioRestarted()` cleared `clientOpenAt_` and `phase_` in each case, not only when the reference was lost. Three missed Beacons and 8 frames start a radio restart. A Client that hears about 30 % of the Beacons therefore had 26 to 79 restarts in 8 h.

What followed (`HOST_SM`, 24 Clients, 10 h, seed 903001, four cases): 46 to 498 deleted plans, 0.7 to 3.4 % of the sends. This is an upper bound, because the chance or the rest drops some of these plans anyway.

Repair: only `loseAnchor()` deletes the plan, after Beacons that did not fit the reference. If the restart took longer than the time to the slot, the launch window refuses the packet.

Evidence: `a_radio_restart_keeps_the_plan_of_the_frame` in `test_span_evidence` fails before the repair and passes after it. Over 12 seeds the repair has no measured effect on age (0.989 to 0.996, each 95 % interval holds 1) or on delivery (0.998 to 1.008). The duration of a radio restart on a board is NOT MEASURED.

## ERR-299 - An older record of the queue distorts the learned report rate

Severity LOW. Status OPEN. Gateway and experiment engine, Adaptive Mode. Found in iteration 099 by an audit. No record is lost.

Expected: for a Client with a fixed period the learned rate is one record in each period. Observed: rate x period had a mean of 1.25 in a small program that calls the shared code, and reached 5.2 and 7.1 for single Clients in runs with 24 Clients (`HOST_SM`).

Root: `demand_schedule::sample()` divides the distance of the record numbers by the distance of the announced sample times. The announced time belongs to the newest sample. If the newest record is lost and an older one of the queue arrives, the time moves on by more than the number. The next newest record then counts too many samples for too short a time.

No repair in iteration 099. An engine that knows the exact period gave no gain (`MODEL`, age against the present rule, six development seeds): N15 0.982 [0.931, 1.036], N05 1.035 [1.011, 1.059], N18 0.982 [0.743, 1.298], N16 1.004 [0.934, 1.079], N11 1.018 [0.912, 1.137], N20 0.965 [0.888, 1.049]. A repair changes the planner, so all results of the engine would have to be made again.

Evidence: no test in the repository. The numbers above come from the comparison of iteration 099.

## ERR-300 - The newest queued record can take two consecutive DATA

Severity LOW. Status OPEN.
Iteration 099, Client payload queue, firmware 0.4.0-alpha.1, wire v11.

Queue two fitting records, 1 then 2. Resolve each regular attempt as MISSING.
The four attempts select 2, 1, 2, 2 while record 1 is ready for the fourth.
On the third attempt record 2 is both the head and the newest record. The
head path leaves no turn owed, so the fourth attempt again selects record 2
as newest. The behavior predates the candidate and is reproduced by
`err_300_the_latest_queued_record_can_repeat_with_an_older_record_ready` in
`test_delivery`. A possible repair counts a record sent at the head as the
newest turn whenever it is also the newest record. Leave that rule for a
later iteration because it would affect otherwise valid DATA in the study.

## ERR-301 - Peer size refusal spends a queue turn before transmission

Severity LOW. Status CLOSED — VERIFIED on the host.
Iteration 099, Client payload queue and experiment engine, firmware 0.4.0-alpha.1, wire v11.

A 32 B ceiling can refuse an oversized head before TX and return the next
regular turn to an already attempted held sample while another stored record
fits. The engine returned early on refusal and could keep selecting the same
oversized record. Firmware and engine now remember the ceiling at a durable
size refusal, skip records too large for that ceiling, and leave the line
order and turn counter alone. The stored record remains available at a
ceiling where it fits. A refused held sample still leaves its RAM slot.
Covered by `test_delivery` and the table and rescue selections in
`queue_agreement_test.cpp`.
No RF measurement is involved in these queue checks.

## ERR-302 - Queue token exhaustion can hide or misclassify a stored record

Severity LOW. Status CLOSED — VERIFIED on the host.
Iteration 099, Client payload queue, firmware 0.4.0-alpha.1, wire v11.

An allocated queue token of `0x80000000` was interpreted as a held token on
ACK. At `UINT32_MAX` the next token wrapped to zero and sorted ahead of
older records. New submissions now report `TOKEN_EXHAUSTED` before a number
can cross into another namespace or repeat, and the console reports
`token_exhausted`. A separate rank in the queue's existing position byte
keeps existing retry order and lets stored records drain after exhaustion.
The direct payload revision stops at its final number as well. Restarting the
Client restores allocation. The three ERR-302 cases in `test_delivery` exercise
both former boundaries and the remaining retry and drain path.

## ERR-303 - The nightly restart experiment reused the queue of a Client

This was a fault of a host experiment, not of the firmware, and it is repaired. No board, record or published number is affected.

Severity LOW. Status CLOSED — VERIFIED on the host. Test code only, `test/test_experiments`. Found on 2026-12-31 by the nightly job on pull requests 72 and 73.

Expected: a Client that restarts gets a new queue and a new stream number, as in `FirmwareRuntime`. Observed: the experiment called `begin()` on the queue that was still attached. Since `62fb98e0` (iteration 096) an attached queue refuses this, so `restart_recovery` failed.

Behind it stood an older fault. Each start used the same stream number, so the Gateway took the new samples of a restarted Client for repeats. The runs of 30 December still passed, with a delivered share of 0.73 to 0.74, up to 43 repeats and a recovery of up to 1,193 s or none. With a new number for each start the share is 0.98 to 1.00 in the four seeds repeated here (1000, 1001, 1004, 1007), with no repeats and a recovery of at most 233 s.

No study used these rows, and no document quotes them. The experiment engine already took the boot number as the stream. The firmware needed no change.

Why nobody saw it earlier: these experiments run in the nightly job, and a pull request runs that job only if it changes a file that the job names. `client_restart_invariants` now runs in the ordinary native suite. It restarts two Clients in both modes and fails with the old code. It also asks that each of them delivers a new sample after the restart.
