# Error log

[Decisions](DECISIONS.md) · [Build memory](BUILD_MEMORY.md) · [Open work](../agents/STATE.md#open-work)

Build errors, failed tests, runtime faults and warnings that block
acceptance: first what is open, then what still needs a board, then an index
of every number. The full text of ERR-001 to ERR-164 is in the
[snapshot](https://github.com/gedxxe/Adaptive-LoRa/blob/0f961f84a2a22dcfda1bbc4363ec5a00416ea22a/docs/en/ERROR_LOG.md),
or in `git show 0f961f8:docs/en/ERROR_LOG.md`.
The closed entries from ERR-164 to ERR-272 are in full at
[commit `cf534d5d`](https://github.com/gedxxe/Adaptive-LoRa/blob/cf534d5d2bf98aed992919ed200b0e6c7cd4dc68/docs/en/ERROR_LOG.md),
or in `git show cf534d5d:docs/en/ERROR_LOG.md`. The other entries from ERR-167 on are on this page.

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

## Fixed on the host, not yet checked on a board

The [open work](../agents/STATE.md#on-boards) describes each bench item.

| Item | Errors | What the board must show |
|---|---|---|
| B3, B6 | ERR-008 | No slot is late because a call into RadioLib or the SDK takes long: `late_tx=0` with the display and the flash queue active. The code guards BUSY for 1 s at a radio command and 3 s during the radio start, and the watchdog resets a loop of 5 s. No limit exists for each SDK call, also not for the locks of the UART driver. |
| B6 | ERR-108 | After a stopped loop the `coredump` region is still empty. On a board that ran older firmware [remove the old dump](OPERATIONS.md#migrate-or-roll-back-firmware) first: it can hold keys. |
| B10 | ERR-139 | The real time on air stays within the reserved charge just below, at and above the limit. Until then do not deploy on the word of the host tests. The authorized test of one pair is not blocked. |
| B1 | ERR-033 | The Client display shows a page before the first Beacon. |
| B1 | ERR-034, ERR-036, ERR-037 | The pages of both displays follow in order. With the Gateway off past the Beacon search deadline the Client pages keep changing and show `SEARCH`. After its return the Client delivers without a reset. |
| B1 | ERR-319, ERR-320, ERR-321, ERR-322, ERR-323, ERR-324, ERR-325 | During Client airtime wait, the Gateway shows time since its last DATA and the Client distinguishes Beacon reception from the local send hold. Check both DATA and ACK pages against the capture during steady delivery and after each board resets. Check the full wait labels at the largest node ID. |
| B1 | ERR-336 | After a confirmed DATA, let a later attempt lose its feedback and the Client lose its Beacon anchor. The DATA page shows `ACK UNKNOWN`. |
| B6, B11 | ERR-326, ERR-327 | Provisioning has one screen. A radio fault or restart hold stays in place until recovery, then LINK is the first status page. |
| B1, B9 | ERR-084 | A first installation and a migration write only `alora_nvs`, and the installer's readback agrees. |
| B1 | ERR-170 | Under a duty-cycle limit the Beacons of an hour are evenly spaced. |
| B1 | ERR-085, ERR-091 | `auto_sample=1`, `loop_watchdog=1` and delivery without typing `probe`, also after a Gateway restart. |
| B1, B3 | ERR-311 | A startup capture includes both `HEALTH` lines and ends with `log_dropped=0`. Serial drain timing is NOT MEASURED. |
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

- ERR-311. Checked on a board on 2027-01-01: `configuration` PASS in
  `reset-gateway`. The separate startup capture includes `HEALTH` and ends
  with `log_dropped=0` on both roles. Serial drain timing is NOT MEASURED.
- ERR-276 (B1). Checked on a board on 2027-01-01: `gateway_reset_recovery`
  PASS in `reset-gateway`. The first Beacon followed the airtime hold.
  Overlap on the old grid is NOT MEASURED.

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
| ERR-008 | Synchronous operations limit cooperative-loop deadlines. The BUSY guards of the radio and the loop watchdog are configured. The times of the SDK and of the loop need B3 and B6. | bench |
| ERR-009 | RadioLib default SPI path allocates scratch buffers | bench |
| ERR-010 | Logger capacity check does not prove nonblocking SDK I/O. Closed for a computer that does not read: [the image writes to UART0](BUILD_MEMORY.md#serial-output-err-010), not to the USB driver. The loop time stays in ERR-008. | closed |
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
| ERR-108 | Core dumps can store stack contents in plaintext flash. The image writes none (ADR-082). An old dump stays until it is erased. | bench |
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
| ERR-139 | Packet overrun headroom. The airtime and 2 s are reserved before a transmission (ADR-094). The real time on air needs instruments. | bench |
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
| ERR-164 | <a name="err-164--the-freshness-model-gave-all-packets-of-a-frame-one-start-time"></a>The freshness model gave all packets of a frame one start time | closed |
| ERR-165 | <a name="err-165--the-host-models-omitted-the-firmware-transmit-reserve"></a>The host models omitted the firmware transmit reserve | closed |
| ERR-166 | <a name="err-166--the-frame-admission-does-not-count-the-software-time-of-its-packets"></a>The frame admission does not count the software time of its packets | closed |
| ERR-168 | <a name="err-168--the-cleanup-removed-the-strongest-result-against-the-method"></a>The cleanup removed the strongest result against the method | closed |
| ERR-169 | <a name="err-169--the-fixed-sf-model-let-a-client-without-a-grant-send-data"></a>The fixed-SF model let a Client without a Grant send DATA | closed |
| ERR-171 | <a name="err-171--a-new-client-could-start-with-few-boot-numbers-left"></a>A new Client could start with few boot numbers left | closed |
| ERR-172 | <a name="err-172--gcc-rejects-the-native-wire-v8-build"></a>GCC rejects the native wire-v8 build | closed |
| ERR-176 | <a name="err-176--an-empty-unframed-record-blocks-the-queue"></a>An empty unframed record blocks the queue | closed |
| ERR-177 | <a name="err-177--the-unanswered-counter-changes-the-sf10-probe-cadence"></a>The unanswered counter changes the SF10 probe cadence | closed |
| ERR-178 | <a name="err-178--the-console-probe-exceeds-a-provisioned-ceiling"></a>The console probe exceeds a provisioned ceiling | closed |
| ERR-179 | <a name="err-179--peer-data-increments-the-client-authentication-counter"></a>Peer DATA increments the Client authentication counter | closed |
| ERR-180 | <a name="err-180--rotation-uses-the-spare-frame-correction-on-a-full-frame"></a>Rotation uses the spare-frame correction on a full frame | closed |
| ERR-187 | <a name="err-187--the-far-hint-becomes-an-exact-due-time"></a>The far hint becomes an exact due time | closed |
| ERR-188 | <a name="err-188--fixed-tdma-spends-its-data-slots-only-after-a-beacon"></a>Fixed TDMA spends its DATA slots only after a Beacon | closed |
| ERR-189 | <a name="err-189--the-model-omits-lost-sample-numbers-and-accepts-undersized-records"></a>The model omits lost sample numbers and accepts undersized records | closed |
| ERR-190 | <a name="err-190--a-smaller-registry-forgets-revocations"></a>A smaller registry forgets revocations | closed |
| ERR-191 | <a name="err-191--the-bench-capture-omits-delivery-counters-needed-for-scoring"></a>The bench capture omits delivery counters needed for scoring | closed |
| ERR-192 | <a name="err-192--the-timing-procedure-allows-data-to-end-after-slot-close"></a>The timing procedure allows DATA to end after slot close | closed |
| ERR-193 | <a name="err-193--the-slot-guard-guidance-points-at-the-earlier-calendar"></a>The slot guard guidance points at the earlier calendar | closed |
| ERR-194 | <a name="err-194--a-ci-gate-can-pass-without-running-a-test"></a>A CI gate can pass without running a test | closed |
| ERR-195 | <a name="err-195--the-claim-checker-accepts-counts-that-differ-from-the-report"></a>The claim checker accepts counts that differ from the report | closed |
| ERR-196 | <a name="err-196--the-regional-report-still-calculates-the-wire-v7-calendar"></a>The regional report still calculates the wire-v7 calendar | closed |
| ERR-198 | <a name="err-198--a-store-that-refuses-first-bypasses-the-schedule-and-the-counters"></a>A store that refuses first bypasses the schedule and the counters | closed |
| ERR-200 | <a name="err-200--each-retry-of-a-refused-sample-uses-a-record-number"></a>Each retry of a refused sample uses a record number | closed |
| ERR-201 | <a name="err-201--the-single-sample-page-asks-for-a-second-submission"></a>The single-sample page asks for a second submission | closed |
| ERR-202 | <a name="err-202--the-scorer-reads-an-airtime-wait-as-a-privacy-fault"></a>The scorer reads an airtime wait as a privacy fault | closed |
| ERR-203 | <a name="err-203--a-board-without-power-ends-the-capture-of-all-boards"></a>A board without power ends the capture of all boards | closed |
| ERR-204 | <a name="err-204--the-a4-limit-does-not-follow-the-beacon-spacing"></a>The A4 limit does not follow the Beacon spacing | closed |
| ERR-205 | <a name="err-205--the-gateway-shows-last-stale-between-paced-beacons"></a>The Gateway shows LAST STALE between paced Beacons | closed |
| ERR-206 | <a name="err-206--the-help-command-loses-log-lines"></a>The help command loses log lines | closed |
| ERR-207 | <a name="err-207--the-aloha-baseline-waits-too-long-and-sends-without-power"></a>The ALOHA baseline waits too long and sends without power | closed |
| ERR-208 | <a name="err-208--fixed-tdma-loses-its-first-slot-after-a-sync"></a>Fixed TDMA loses its first slot after a sync | closed |
| ERR-209 | <a name="err-209--a-store-that-keeps-refusing-makes-healthy-clients-look-unreachable"></a>A store that keeps refusing makes healthy Clients look unreachable | closed |
| ERR-211 | <a name="err-211--the-scorer-fails-a-good-run-in-which-a-record-is-sent-again"></a>The scorer fails a good run in which a record is sent again | closed |
| ERR-212 | <a name="err-212--the-bench-profile-leaves-slots-empty-on-a-perfect-link"></a>The bench profile leaves slots empty on a perfect link | closed |
| ERR-213 | <a name="err-213--the-replay-refuses-the-log-of-a-good-conformance-run"></a>The replay refuses the log of a good conformance run | closed |
| ERR-214 | <a name="err-214--two-bench-times-come-from-a-line-that-can-be-wrong-or-missing"></a>Two bench times come from a line that can be wrong or missing | closed |
| ERR-215 | <a name="err-215--two-baselines-of-the-study-do-not-have-their-best-setting"></a>Two baselines of the study do not have their best setting | closed |
| ERR-216 | <a name="err-216--most-frames-stay-empty-under-a-transmit-time-limit"></a>Most frames stay empty under a transmit-time limit | closed |
| ERR-217 | <a name="err-217--a-board-stays-silent-for-one-hour-after-each-reset"></a>A board stays silent for one hour after each reset | closed |
| ERR-218 | <a name="err-218--a-radio-restart-ends-the-session-of-a-client"></a>A radio restart ends the session of a Client | closed |
| ERR-219 | <a name="err-219--losses-raise-the-sf-too-far"></a>Losses raise the SF too far | closed |
| ERR-220 | <a name="err-220--one-shared-pause-can-keep-a-client-out-of-the-network"></a>One shared pause can keep a Client out of the network | closed |
| ERR-221 | <a name="err-221--a-beacon-that-never-went-on-air-leaves-a-whole-span-empty"></a>A Beacon that never went on air leaves a whole span empty | closed |
| ERR-222 | <a name="err-222--delivered-records-keep-their-places-in-the-flash-queue"></a>Delivered records keep their places in the flash queue | closed |
| ERR-223 | <a name="err-223--the-newest-record-waits-behind-older-ones"></a>The newest record waits behind older ones | closed |
| ERR-224 | <a name="err-224--new-clients-wait-up-to-20-minutes-for-their-confirmation"></a>New Clients wait up to 20 minutes for their confirmation | closed |
| ERR-225 | <a name="err-225--a-replayed-beacon-can-end-the-session-of-a-client"></a>A replayed Beacon can end the session of a Client | closed |
| ERR-226 | <a name="err-226--a-record-can-be-delivered-twice-after-an-outage"></a>A record can be delivered twice after an outage | closed |
| ERR-227 | <a name="err-227--the-study-engine-differs-from-the-firmware-in-the-open-slots"></a>The study engine differs from the firmware in the open slots | closed |
| ERR-228 | <a name="err-228--the-calendar-of-the-study-is-weaker-than-it-has-to-be"></a>The calendar of the study is weaker than it has to be | closed |
| ERR-229 | <a name="err-229--the-search-for-the-aloha-settings-drops-the-best-ones"></a>The search for the ALOHA settings drops the best ones | closed |
| ERR-230 | <a name="err-230--the-list-of-open-attempts-is-too-short-then-too-large"></a>The list of open attempts is too short, then too large | closed |
| ERR-231 | <a name="err-231--rotation-mode-with-long-spans-polls-a-client-too-rarely"></a>Rotation Mode with long spans polls a Client too rarely | closed |
| ERR-232 | <a name="err-232--a-full-table-loses-against-a-shorter-one-that-leaves-samples-out"></a>A full table loses against a shorter one that leaves samples out | closed |
| ERR-233 | <a name="err-233--a-client-restarts-its-radio-inside-a-long-span"></a>A Client restarts its radio inside a long span | closed |
| ERR-234 | <a name="err-234--the-record-filter-can-push-out-an-accepted-record"></a>The record filter can push out an accepted record | closed |
| ERR-235 | <a name="err-235--the-ram-queue-does-not-have-the-policy-that-its-documents-name"></a>The RAM queue does not have the policy that its documents name | closed |
| ERR-236 | <a name="err-236--the-bound-on-the-wait-forgets-the-open-slots"></a>The bound on the wait forgets the open slots | closed |
| ERR-237 | <a name="err-237--the-report-does-not-say-what-the-calendar-does-not-know"></a>The report does not say what the calendar does not know | closed |
| ERR-238 | <a name="err-238--sorting-the-slot-table-allocates-heap-memory"></a>Sorting the slot table allocates heap memory | closed |
| ERR-239 | <a name="err-239--the-model-advances-the-last-send-frame-after-an-empty-poll"></a>The model advances the last-send frame after an empty poll | closed |
| ERR-240 | <a name="err-240--the-calendar-with-known-sampling-times-plans-repeats-without-airtime"></a>The calendar with known sampling times plans repeats without airtime | closed |
| ERR-241 | <a name="err-241--a-forged-beacon-ends-the-session-at-a-radio-restart"></a>A forged Beacon ends the session at a radio restart | closed |
| ERR-242 | <a name="err-242--the-limit-of-the-repeat-filter-was-stated-only-for-numbers-without-gaps"></a>The limit of the repeat filter was stated only for numbers without gaps | closed |
| ERR-244 | <a name="err-244--unconfirmed-clients-left-their-backoff-together"></a>Unconfirmed Clients left their backoff together | closed |
| ERR-245 | <a name="err-245--the-calendar-could-send-a-sample-from-its-near-future"></a>The calendar could send a sample from its near future | closed |
| ERR-246 | <a name="err-246--the-engine-moved-the-turns-after-a-beacon-that-was-not-sent"></a>[The engine moved the turns after a Beacon that was not sent](https://github.com/gedxxe/Adaptive-LoRa/blob/cf534d5d2bf98aed992919ed200b0e6c7cd4dc68/docs/en/ERROR_LOG.md#err-246--the-engine-moved-the-turns-after-a-beacon-that-was-not-sent) | closed |
| ERR-247 | <a name="err-247--the-release-manifest-named-an-old-wire-version"></a>The release manifest named an old wire version | closed |
| ERR-248 | <a name="err-248--a-rescue-frame-without-an-open-slot-used-up-the-random-wait"></a>A rescue frame without an open slot used up the random wait | closed |
| ERR-249 | <a name="err-249--the-gateway-checked-the-airtime-of-a-beacon-too-early"></a>The Gateway checked the airtime of a Beacon too early | closed |
| ERR-250 | <a name="err-250--the-engine-confirmed-several-packets-with-one-echo"></a>The engine confirmed several packets with one echo | closed |
| ERR-257 | <a name="err-257--the-scorer-of-a-bench-run-failed-a-healthy-capture"></a>The scorer of a bench run failed a healthy capture | closed |
| ERR-258 | <a name="err-258--pages-and-labels-did-not-follow-wire-v10"></a>Pages and labels did not follow wire v10 | closed |
| ERR-265 | <a name="err-265--the-table-builder-made-a-table-that-the-beacon-cannot-carry"></a>The table builder made a table that the Beacon cannot carry | closed |
| ERR-266 | <a name="err-266--the-gateway-took-new-samples-for-old-ones-after-a-long-gap"></a>The Gateway took new samples for old ones after a long gap | closed |
| ERR-268 | <a name="err-268--failed-retunes-filled-the-log"></a>Failed retunes filled the log | closed |

## ERR-167 — RF_PROFILE reports a missing profile for a refused record

Severity LOW, diagnostics. Status CLOSED — VERIFIED on the host.
Iteration 088, `FirmwareRuntime::showRfProfile`, firmware 0.3.0-alpha.1.

When the firmware refuses a role record, the configuration in memory keeps
its defaults, without a profile. `status` then prints
`RF_PROFILE,profile=none` with `reason=rf_profile_missing`, whatever the
cause was. Reproduced on the host with the configuration and compliance
sources, not with the whole runtime: a Gateway record for `ID_920_923` at
22 dBm and 6.0 dBi gives `validity=rf_eirp_exceeds_limit` in the `CONFIG`
line and `rf_profile_missing` in the `RF_PROFILE` line. The radio stays off in
both cases. No fix in this iteration, because the firmware stays unchanged.

Iteration 100, `fda95d13`. `RF_PROFILE` now prints the load error as its reason, the same text as `validity` in
`CONFIG`. The radio state did not change. Test: `a_refused_record_gives_its_own_reason_in_the_rf_profile_line` in
`test_runtime`. Not checked on a board.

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

## Evidence of ERR-172 to ERR-208

The C++ tests that these entries name passed in the complete native runs of `2c4a563`, exit code 0, in [Adaptive Mode](../../logs/test/iteration-089-final-native.log) and [Rotation Mode](../../logs/test/iteration-089-final-native-rotation.log). From there to `f148d99` only a comment in `src/` and the archive of the fourth study changed. [GCC 14.2 syntax check](../../logs/test/iteration-089-final-gcc.log) of `f148d99`, exit code 0. [Address and undefined-behavior sanitizers](../../logs/test/iteration-089-final-sanitizers.log) of `f148d99` in Adaptive Mode, exit code 0. [Python tests](../../logs/test/iteration-089-final-python.log) of `ea6251b`, exit code 0.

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

## ERR-197 — A Client stays at a too low SF when the assumed thresholds are wrong

Severity HIGH. Status FIXED — UNVERIFIED. Iteration 089, wire v8, second review.

The SF rule ignored a run of more than two unanswered polls. After a good link had lowered the correction to minus 4 dB, a lasting drop could need two SFs more than the rule chose. SF7 and SF8 then failed twice each, SF9 answered, and nothing counted. With real thresholds 2 and 4 dB above the assumed ones, 17 and 25 of 32 Clients stayed above 60 % loss in a model at the 1 % limit. ERR-186 had been checked with exact thresholds only.

Fix: `b11cdcd` counts a longer run as two unanswered polls. The model then shows no such Client for errors of minus 4 to plus 4 dB. The bound of minus 4 dB stays, because minus 8 dB raised the age by 4 % with drifting links.

Check: `link_recovers_from_a_drop_with_wrong_thresholds`. Real thresholds are NOT MEASURED.

## ERR-199 — The link misjudges the time without reception

Severity MEDIUM. Status FIXED — UNVERIFIED. Iteration 089, wire v8, second review.

Three cases. A Client took the distance between two received Beacons as the pace of the Gateway, so lost Beacons extended the wait for `LINK_LOST` and the radio restart, up to 30 min in one example. Before its first loop a link counted the time since boot, so a restart hold of 240 s ended in `LINK_LOST`. A packet that ended just before a DATA slot left the receiver marked as ready, so a late rearm counted as an unanswered poll.

Fix: `9aa1fca` limits the learned pace to the longest spacing of the profile, starts the wait at the first loop, and needs a new receive start after such a packet.

Check: `lost_beacons_do_not_stretch_the_loss_deadline`, `radio_supervisor_tolerates_single_long_gaps_and_caps_the_pace`, `beacons_are_not_missing_before_the_radio_has_listened` and `late_rearm_after_an_early_packet_is_not_an_unanswered_poll`. Loop delays on a board are NOT MEASURED.

## ERR-210 — A receiver that opens just before the slot is logged as not heard

Severity LOW. Status FIXED — UNVERIFIED. Iteration 089, wire v8, third review.

Since ERR-199 a packet that ends before a DATA slot clears the mark of a ready receiver, and only a later loop before the slot start set it again. If the receiver opened in time but the next loop ran after the slot start, a silent Client gave `not_heard`. The SF rule and the demand estimate then missed an unanswered poll.

Fix: `multiclient_link.cpp` also sets the mark when the receive start succeeds, if the SF is that of the slot and the clock read afterwards is not past the slot start.

Check: `rearm_just_before_the_slot_counts_without_another_loop`, which failed before. A receive start after the slot start still does not count. The delay on a board is NOT MEASURED.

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

## ERR-267 — A transmitter that stopped was never restarted

Severity MEDIUM. Radio driver and radio supervisor. Status FIXED — UNVERIFIED. Iteration 094, found by audit.

If no TX_DONE comes, the driver ends the transmission after 2 s. It then sets the chip to standby and is healthy again, so the supervisor saw no fault, although its header promised a restart for this case. A Gateway sent no Beacon any more. It also counted no slots, so it never took its Clients for unreachable and never restarted. A Client sent nothing any more and still showed `OK`. A failed start of a transmission had the same end at a Client: the next retune or reception cleared the fault before the 3 s of the supervisor were over.
Seen in a scratch bench with RadioLib 7.8.1 on a model of the SX1262 at the level of its SPI commands (`HOST_SM`): the last Beacon left just before the fault, and none followed in the remaining 2400 s. How often an SX1262 fails in this way is NOT MEASURED.

Fix: the driver counts transmissions that fail in a row (`RadioDriver::txStalled`). After two the supervisor treats the radio as faulty and restarts it with its usual pace and limits. TX_DONE and a restart clear the count. One lost TX_DONE costs no restart. A refusal by the airtime account and a missed launch time do not count.

Check: `test_two_failed_transmissions_in_a_row_stall_the_transmitter` in `test_radio_driver` and `a_transmitter_that_stops_comes_back` in `test_virtual_bench`, for both roles. The second one fails without the fix. No board has run it (B11).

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

Severity MEDIUM. Status WONTFIX, an accepted limit since iteration 102, not repaired. Iteration 097, slot planner of the Gateway, wire v11, since ADR-128. Found by the second reader. No record is lost.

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

Note, 2026-12-31: the harm can be larger than above. 96 Clients, 70 % at 60 s and the others at 600 s, a limit of 1 %, 10 % of Beacons and DATA lost, a queue of eight, six seeds of 16 h (`MODEL`): with the drain rule the slower Clients have data 1.252 [1.086, 1.443] times as old as without it, the worst of them 1.518 [1.385, 1.663] times, and all Clients 1.042 [1.005, 1.081] times. The slower Clients still have a mean age of 0.94 report periods. 112 Clients at 75 and 600 s: 1.057 [1.008, 1.109]. 88 Clients at 0.85 %: 1.022 [0.958, 1.091]. These networks were built to find a large effect, and it is not shown that 1.252 is the largest. The rows are not in the repository.

**Decision, 31 December 2026 ([ADR-131](DECISIONS.md#adr-131---four-faults-of-the-frozen-schedule-are-repaired)).** The loss is the price of the drain and not a line that breaks its rule. A further form was measured in iteration 101: it chooses the table without the drain and then shortens a step only where frames have room. It spares the neighbours and gives up most of the drain. Age against the same network without the drain, eight seeds of 24 h, 10 % of Beacons and DATA lost, a limit of 1 % (`MODEL`):

| Clients, periods | Neighbours, present rule | Neighbours, this form | Draining Clients, present rule | Draining Clients, this form |
|---|---|---|---|---|
| 96, 60 / 300 s | 1.061 [1.039, 1.083] | 0.983 [0.970, 0.996] | 0.970 | 0.982 |
| 64, 30 / 300 s | 1.055 [1.039, 1.071] | 1.004 [0.998, 1.010] | 0.924 | 1.000 |
| 64, 45 / 300 s | 1.006 [1.001, 1.012] | 1.007 [0.997, 1.018] | 0.911 | 0.977 |

The draining Clients keep about 60 %, none and a quarter of their gain. A queue that stays full is the worse fault (ERR-291), so the rule stays. [Record](../../logs/test/iteration-101-faults.md)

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

Severity LOW. Status CLOSED — VERIFIED on the host. Link estimate of the Gateway, Adaptive Mode, wire v11, older than ERR-294. Found by the second reader of ERR-294. No record is lost.

Input: a Client misses the Beacon of a span and sends in one of the two reserved SF9 slots of that span, which it knows from an earlier Beacon. It cannot know its table slots of the span and misses all of them. Expected: at most one loss for each Client and Beacon ([link rule](SCHEDULED_LINK.md)). Observed in a host probe with four such misses: two loss steps. The next answer at −12 dB leaves a bias of 0.042 dB, against 0.021 dB for one loss. In another probe of the class three such misses moved the next slot from SF7 to SF8.

Root, in `span_schedule.h`: `slotEmpty()` counts the misses of one Beacon once only if the Client did not answer since that Beacon. DATA in a reserved slot is taken as such an answer, although it shows that the Client did not hear the Beacon. Each later miss then counts, and a run of two or more counts as two losses. If the span is dead, `DeadSpan` leaves out this Client for the same reason, so its misses stay.

Effect: a slightly too careful SF for that Client. How often it happens was not counted, and on air it is NOT MEASURED. Not repaired before the planner is frozen for plan 9, because the effect is small and a repair changes the planner. No bench test is planned.

Note, 2026-12-30: plan 9 has run with this limit. One place for a repair is `slotEmpty()`, another `DeadSpan::endFrame`. It changes the frozen planner, so it waits for the [decision of the owner](../agents/STATE.md).

Note, 2026-12-31: the effect can be more than a slightly too careful SF. In a host probe with a slot in every third frame one lost span counts eight misses (`HOST_SM`). The Gateway then takes the Client as silent, and its next slot is at SF10 and not SF7, with 6.0 times the airtime. A silent Client loses priority, so in a crowded table it can miss the next span too, at most 32 frames (240 s) and the pause. Its next answer ends the state. The bound on the wait holds, and no record is lost.

**Repair, 31 December 2026, iteration 102 (`43c0f89d`).** The Gateway remembers for each span whether the DATA of a Client came in an open slot. That DATA no longer makes the next empty table slot a new loss. The mark uses a spare byte, so the static RAM stays. `err_295_misses_after_data_in_an_open_slot_count_at_most_once` in `test_span_evidence` counted eight losses before the repair and passes with it. [Record](../../logs/test/iteration-102-repairs.md)

**Cost.** In a network far over capacity the data get younger, but less so with a held sample than without. Holding one costs 13 % age against skipping it, 6 % before (`HOST_SM`, [record](../../logs/test/iteration-102-repairs.md#two-older-tests)). This repair alone gives the change.

**Limit.** The guarantee of one loss holds for a Client whose next sample is known, so with a hint from 1 to 254. If the due time is unknown, each empty slot counts by the learned rate as before. With a hint of 255, a learned rate of one record in two frames and six empty slots three frames apart, the Client is taken as silent (`HOST_SM`).

## ERR-296 - Two bounds of the report counted the Beacon header of wire v10

Severity LOW. Status CLOSED — VERIFIED (`ANALYTICAL`, `MODEL`). Research report, Propositions 2 and 3. Older than plan 9: the header grew from 43 to 46 bits with wire v11 (ADR-122). Found by a reader of the algorithms in iteration 099. No firmware changes.

Proposition 2 gave 603.4 and 625.7 ms as the lowest and highest constant of the Beacon airtime. For wire v11 they are 605.184 and 627.371 ms, over all 2,015 pairs of entries and frames that fit in 237 B. A counterexample to the old upper value: 16 frames with 49 entries and 49 acknowledged slots have 184 B and 943.104 ms, and the old bound allowed 942.4 ms.

Proposition 3 gave 26 sent Beacons at a limit of 2 %, and 46 with spans taken back. With the header of wire v11 they are 24 and 40. The old values were larger, so nothing exceeded them. (Correction of 31 December 2026: the proof supports 27 and 49 for wire v11, and 28 and 52 for wire v10, [ERR-310](#err-310---the-bound-on-the-wait-left-out-spans-taken-back-in-part).) The values at 0.5, 0.7 and 1 % (21 and 31) and without a limit (35 and 73) stay.

Root: `tools/experiments/bounds/wait_bound.py` had its own number 43, and the constants of Proposition 2 stood only in the text. The hostile search also left out the three bits and used an approximate pacing.

Repair: the tool takes the header from `tools/model_span_frame.py`, and the search passes the feedback of the firmware and uses its pacer. 108,000 wire v11 tables without and 108,000 with spans taken back have longest waits of 18, 18, 18, 20 and 30 sent Beacons, and 21, 21, 21, 30 and 57 with spans taken back. None exceeds its bound.

Check: `python -m tools.experiments.bounds.wait_bound` and `tools/test_wait_bound.py`.

Note, 2026-12-31: a fourth value of the old header stood in section 6 of the report, 12.0 slots with five slots for each entry at 0.7 %. With the header of wire v11 the most is 11.6, with four slots for each entry. Corrected in `38773feb`.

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

Severity LOW. Status CLOSED — VERIFIED on the host, with the limits below. Gateway and experiment engine, Adaptive Mode. Found in iteration 099 by an audit. No record is lost.

Expected: for a Client with a fixed period the learned rate is one record in each period. Observed: rate x period had a mean of 1.25 in a small program that calls the shared code, and reached 5.2 and 7.1 for single Clients in runs with 24 Clients (`HOST_SM`).

Root: `demand_schedule::sample()` divides the distance of the record numbers by the distance of the announced sample times. The announced time belongs to the newest sample. If the newest record is lost and an older one of the queue arrives, the time moves on by more than the number. The next newest record then counts too many samples for too short a time.

No repair in iteration 099. An engine that knows the exact period gave no gain (`MODEL`, age against the present rule, six development seeds): N15 0.982 [0.931, 1.036], N05 1.035 [1.011, 1.059], N18 0.982 [0.743, 1.298], N16 1.004 [0.934, 1.079], N11 1.018 [0.912, 1.137], N20 0.965 [0.888, 1.049]. A repair changes the planner, so all results of the engine would have to be made again.

Evidence: no test in the repository. The numbers above come from the comparison of iteration 099.

Note, 2026-12-31: the learned rate can be further off than 7.1. If the held newest sample is lost and an older stored record arrives first, rate x period reaches 2.6 after 8 missed samples, 5.6 after 20, 25.6 after 100 and 161 after 1,000 (`HOST_SM`, the shared code). It is below 1.25 again after 7, 11, 16 and 23 more samples, which is 1.9 h for 23 samples at 300 s. In that time the Client can take a slot at each of its rests, up to 11 frames of 32 and not 1, and others have less room. No record is lost, and the bound on the wait does not use the rate.

**Repair, 31 December 2026, iteration 102 (`43c0f89d`).** An interval that would raise the rate now enters by the mean of the interval and not of the rate, with the same weight of 0.25. A very short interval then changes the estimate by at most a third. This is the only one of the four repairs that changes a sentence of the [documented rule](SCHEDULED_LINK.md). After 8 to 1,000 missed samples the learned rate stays within 15 % (`err_299_an_older_record_does_not_multiply_the_rate`, red before the repair). In 18 cases of period and loss the mean of rate x period is 0.96 to 1.01, against 0.97 to 1.82 before. [Record](../../logs/test/iteration-102-repairs.md)

**Costs and limits.**

- A true rise is learned later. Records until the estimate is within a factor of 1.1: 8 against 5 if the period halves, 11 against 7 at a quarter, 15 against 7 at a tenth (`HOST_SM`).
- In one of the 20 joint networks, N07, the delivered share falls by 0.95 [0.27, 1.62] points with this repair alone and by 1.14 [0.53, 1.75] with all four, of 32.7 % (`MODEL`). This is a cost of the repair. Why it falls there is not shown.
- The first estimate is not protected. If an old record comes first and the newest one second, the first rate is their distance in numbers for one period: 2, 4 or 13 times too high for 2, 4 or 13 records. It is within a factor of 1.1 after 9, 12 and 17 more records.

## ERR-300 - The newest queued record can take two consecutive DATA

Severity LOW. Status CLOSED — VERIFIED on the host, with the limit below.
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

**Repair, 31 December 2026, iteration 102 (`41a9fc3d`, `f849e8d1`).** A record that goes as the head of the line and is also the newest one
uses the turn of the newest one too, while another record is ready. The four attempts are now 2, 1, 2, 1. The test above is now
`err_300_the_newest_queued_record_at_the_head_uses_its_turn` and was red before. The first form still counted a held sample that waits for its
ACK, so after `7,2,3,4,5,6` with only 7 confirmed record 6 went again before record 1. A second reader found it, and
`err_300_a_held_sample_on_its_way_leaves_the_turn_rule_alone` was red on `41a9fc3d`. Payload queue, engine and the reference model of the
test have the same rule. [Record](../../logs/test/iteration-102-repairs.md)

**Limit.** If the only other record is in flight when the newest one goes, no turn is owed. With two records and no ACK the spans can send
`2`, then `1, 2`, then `2`. Record 1 waits one more turn. The bound of 16 DATA for each of eight records holds.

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

## ERR-304 - The results pages called a geometric mean of ratios a ratio of mean ages

Severity LOW, documents. Status CLOSED — VERIFIED by recomputation. Found on 2026-12-31 by two readers independently, with own programs on the archived rows. No number of a record changed.

Both README pages, the state page and the abstract of the report described 1.813 of Plan 9 as the mean age with wire v11 divided by the mean age with the calendar. It is the geometric mean of the paired ratios for each network and seed, in which each network has the same weight. The ratio of the arithmetic mean ages, 24.93 and 16.49 report periods, is 1.51. Against wire v10 the two values are 0.519 and 0.502. The verdict of Plan 9 uses the geometric mean by its plan and does not change.

The same check found development intervals that depend on the method. The records of iterations 095 to 097 use percentile bootstraps over 9 to 20 profiles or seeds. With a t interval over the profiles three quoted ones hold 1: 1.126 [1.010, 1.301] becomes [0.959, 1.323], 0.941 [0.885, 0.998] at a limit of 2 % becomes [0.881, 1.006] and 1.154 [1.007, 1.298] becomes [0.992, 1.342]. They are development results, and the report no longer states a difference on them. The t intervals were computed after the results were known.

Repaired in `91036c9a`, `8df5f922` and the documents of iteration 100. The logs [iteration-095-plan-9](../../logs/test/iteration-095-plan-9.md), [iteration-097-grid-move](../../logs/test/iteration-097-grid-move.md) and [iteration-099-candidate](../../logs/test/iteration-099-candidate.md) have a dated correction at their end.

## ERR-305 - The report said that no table of Light covers several frames

Severity LOW, documents. Status CLOSED — VERIFIED against the text of the paper. Found on 2026-12-31 in iteration 100.

`docs/research/README.md` said that no table of Light [86] covers several frames. Light repeats the entries of a short table in the next frames, and its form Global run-length codes them. Corrected in `a27e8571`. No result changes. The statement of what is new now names the conjunction of properties and is limited to the works that were checked.

## ERR-306 - The schedule replay refused correct tables with a list of first frames

Severity MEDIUM, test tool. Status CLOSED — VERIFIED (`HOST_SM`). `test/support/schedule_replay.h`, wire v10 and v11. Found on 2026-12-31 in random networks. The firmware was right.

Expected: the replay accepts a table that the shared planner builds again. Observed: 7 of 20 random networks failed at a limit of 1 %, from 3 Clients up. The Gateway log counts the entries that the Beacon carries beside its list. The replay compared this number with a count that also holds the members of a list of first frames, so it refused each such table. A correct log of the [two-board test](EXPERIMENT_PROCEDURES.md#two-board-conformance-test) would have been refused.

Repair and test: `065102dc`. `recorded_lists_of_first_frames_build_the_same_span_tables` fails without the repair ("Expected 7 Was 26" with the random start of `d0c03424`, "Expected 4 Was 7" before). `test_schedule_replay` passes 5 of 5 in both modes and under ASan and UBSan. After it 14,600 spans of 20 networks replay with 0 differences.

Old records: no archived log holds a failed case of `test_schedule_replay`, so no recorded result blames the planner for this. The archived passes from iteration 093 on had no table with such a list, because the old comparison refuses each one. They do not show that the replay handled these lists.

## ERR-307 - The rest of a draining Client is cut to 8 bits

Severity LOW. Status CLOSED — VERIFIED on the host. Slot planner, `prepare()` in `span_schedule.h`, since `0ea215ef` (ERR-291, iteration 097). Found on 2026-12-31 by a fuzz run of the planner. The rule is frozen, so it is not repaired in iteration 100.

`step_[p] = uint8_t(spacing_[...])` keeps the low 8 bits of the rest. A rest of 258 or 770 frames becomes 2, and 287 becomes 31. The Client then gets slots that its airtime account refuses. No limit is broken and no record is lost, the slots are wasted.

Reach (`ANALYTICAL`, largest rest at SF10): 17 frames with 64 B at 1 %, the strictest profile that the firmware accepts, 57 at 0.35 %, the lowest limit of a recorded study, and 130 at 0.2 %. At 0.12 % it is 439 with 64 B and 284 with 32 B. So neither the firmware nor a recorded study reaches the fault, only a model run near 0.1 %. In 4,500 fuzz cases with about 71,000 tables all ten failures were this fault, at limits near 0.1 %.

Repair for a later iteration: `uint8_t(std::min(kNeverStep, spacing_[...]))`. A changed copy passed 144,885 tables. No test in the repository covers it.

Repaired on 31 December 2026 in iteration 102 with this line (`43c0f89d`). `err_307_a_long_rest_is_not_cut` in `test_span_evidence` has a rest of 258 frames and was red before. No row of the 20 joint networks changes. [Record](../../logs/test/iteration-102-repairs.md)

## ERR-308 - The nonce check of the virtual bench could not see most repeats

Severity MEDIUM, test only. Status CLOSED — VERIFIED (`HOST_SM`). `test/test_virtual_bench/test_main.cpp`. Found on 2026-12-31 by reading the check against `secure_link.cpp`. The firmware was right.

Expected: the bench fails if a Client uses one nonce twice under one key. The key comes from Client, session and boot number, and the nonce from boot number and frame. Observed: the check compared the whole header with slot, spreading factor and length, and left out the boot number. Two DATA of one Client in one frame with different slots repeat a nonce and passed. Two tests of `test_span_evidence` had the same weakness.

Repair: `49366237` and `3cfa5c63`. The checks now compare Client, session, frame and boot number. With them no run of the bench and none of the [102 runs with random faults](../../logs/test/iteration-100-random-faults.md) repeats a nonce. The firmware refuses a second DATA in one frame itself, and `wire_round_trip_and_authenticated_data_fields` in `test_wire_v9_security` tests this without the bench.

## ERR-309 - The bound on the wait left out DATA in rescue slots

Severity LOW, proof and documents. Status CLOSED — VERIFIED (`ANALYTICAL`). Proposition 3 of the [report](../research/README.md#bound-on-the-wait) and `tools/experiments/bounds/wait_bound.py`. Found on 2026-12-31 by a second reader of the proof. The firmware does what its documents say, and no recorded result changes.

Expected: each Client that waited more than 16 Beacons may send at SF10, so the Gateway can serve these Clients in their order. Observed: DATA in a rescue slot renews the last send time of its Client (`MulticlientLink::receiveData`), but `rescueTaken` leaves its last turn as it was (ADR-125). The Client keeps its place in front, and its own limit blocks it for up to 27 frames at 0.5 % and 12 at 1 %. The proof did not count such Clients, so the old values were not proved when rescue DATA arrives.

Repair: the recursion now lets as many Clients be blocked as rescue slots fit in this time. Under the premises of Proposition 3, among them completed Beacon calendars and no wrap of the count of Beacons, the bound that also covers blocked Clients is 48, 39, 33, 29 and 35 sent Beacons at 0.5, 0.7, 1 and 2 % and without a limit, and 112, 85, 67, 55 and 73 with spans taken back. The old values (21, 21, 21, 24 and 35, and 31, 31, 31, 40 and 73) hold while no waiting Client is blocked. They were not refuted: 108,000 tables with rescue DATA in `wait_search.cpp` gave no longer wait than the old bound (`MODEL`).

Correction of 31 December 2026: at 2 % the values are 32 and 64 with blocked Clients, and 27 and 49 without, not 29, 55, 24 and 40. The other limits stay ([ERR-310](#err-310---the-bound-on-the-wait-left-out-spans-taken-back-in-part)).

**Wrap of the count of Beacons.** The check also found a missing premise, which the report now states. `turn_` and `lastTurn` have 16 bits, and only their difference is used.

- *Reachable session.* Nothing ends a session after 65,536 sent Beacons. With a Beacon every two frames this takes 11.4 days without a restart, at a limit of 1 % at least 51 days.
- *What happens.* Nothing for a Client that gets table slots or is heard in one or in an open slot, because both renew `lastTurn`, also when the slot stays empty. A Client without either for 65,536 Beacons has a count of 0 again. It is no longer overdue for 17 Beacons and then joins the end of the group. No record is lost and no limit is broken, but the bound does not cover this wait. A constructed state of the planner shows it.
- *Can a Client get there?* NOT VERIFIED. The state above was constructed in the planner. No run of the firmware or of the model reached it, and we have no proof that none can. What the code shows: a Client uses the rescue slot only from 480 s to at most 4 h after a Beacon that it heard, and it sends no rescue DATA for 64 frames after each such Beacon. Its own limit blocks it for at most 16 of these frames at 1 %, also with 64 B. This does not show that it gets a slot in the other frames: the pacing gives only a least distance of the Beacons, and a deferred Beacon, a span taken back or a table without the full search can lengthen the wait. This was read in the code (`planClientFrame`, `rescueUntilUs`, `DeadSpan`) and not run.

No repair in iteration 100.

Check: `python -m tools.experiments.bounds.wait_bound` and `tools/test_wait_bound.py`.

## ERR-310 - The bound on the wait left out spans taken back in part

Severity LOW, proof and documents. Status CLOSED — VERIFIED (`ANALYTICAL`, search `MODEL`). Proposition 3 of the [report](../research/README.md#bound-on-the-wait). Found on 2026-12-31 by a reader who compared the text with the code. The firmware does what its documents say, and no recorded result changes.

Expected: a span is taken back or it stands, and in a span that stands each slot renews the last turn of its Client. Observed: three due misses in the first frame and an answer in a table slot of a later frame leave a span that ends as standing (`DeadSpan::dead()` is false), while the slots of the first frame stay taken back. Their Clients keep their old rank. The proof charged only spans that were taken back in full.

Verdict:

- The bounds without anything taken back (21, 21, 21, 24 and 35, with blocked Clients 48, 39, 33, 29 and 35 at 0.5, 0.7, 1 and 2 % and without a limit) keep their values, but they need the stronger premise that no slot is taken back. "No span is taken back in full" is not enough: with parts only and no rescue DATA, the search found a wait of 22 Beacons at 0.5, 0.7 and 1 %, against 21.
- The bounds with slots taken back (31, 31, 31, 40 and 73, with blocked Clients 112, 85, 67, 55 and 73) hold for parts too, with the same values. `DeadSpan::begin` counts a span in the run if any frame of it was taken back (`undone_`), so at most two such spans follow each other. A part that is taken back restores the old rank and never a worse one.

Where ERR-309 and older entries say "spans taken back", read "slots taken back, in full spans or in parts".

Repair: the premise and the proof in the report, the link pages and the bench runbooks. `wait_search` got two modes in which `DeadSpan` of the firmware decides. The proof also has the rounding of Proposition 2 to the lengths of the search now: that bound was for every integer length, and the search skips the odd ones above 16.

Check: `python -m tools.experiments.bounds.wait_bound`, `tools/test_wait_bound.py`, and 144,000 tables of `wait_search PPM SF 1200 1 BACK RESCUE` for five limits, SF 0 to 2, BACK 2 and 3 and RESCUE 0 to 3. No wait exceeded its bound with slots taken back.

**Correction of 31 December 2026: the score floor.** A second reader did not accept the proof. It ruled out each table with a score below that of the best required candidate. But a complete table of at most eight frames becomes the best one also with a lower score (`kShortSpan` in `span_schedule.h`). With 16 overdue Clients at SF7, 2 % and an empty feedback, 16 slots in six frames (16/36) replace 15 slots in five (15/25). A later table with a list has to beat only the lower score, so more tables must be counted.

- The floor is now the smaller of the old one and the least score of such a short complete table. At 2 % the bounds are 27 and, with blocked Clients, 32 sent Beacons, or 49 and 64 with slots taken back. They replace 24, 29, 40 and 55 above and in ERR-309. The values at 0.5, 0.7 and 1 % and without a limit stay.
- The old values at 2 % are not proved, but also not refuted: the short table serves the whole group, and no search found a wait above 22 without whole spans taken back, or above 30 with them.
- The text now also says when the wait starts and ends, what "blocked", "taken back" and a completed calendar mean, that no count may wrap for any Client, and that the lengths of Proposition 2 go on beyond 32 for the upper bound.

Check: `test_a_short_complete_table_lowers_the_floor` fails with the old floor. `test_firmware_tables_and_spans_taken_back_in_part` compares the table of the firmware for 1 to 128 overdue Clients, at SF7 and SF10 and all five limits, with the floor. For 16 to 21 Clients at 2 % and SF7 it scores less than the old one.

## ERR-311 - The Gateway can drop part of a startup status reply

Severity LOW, diagnostics. Status FIXED — UNVERIFIED on boards. Iteration 103, `SerialLogger`, firmware 0.4.0-alpha.1, wire v11. Found in an operator report from a bench capture.

A startup capture should include the complete boot report and the reply to `status`. In the host test, Gateway setup queues 14 lines. The first loop adds `V11_SESSION`, and a `status` request before the first Beacon adds 11 more lines. If four lines have drained when the request is read, 22 lines compete for 16 slots. Six lines are dropped. This is the likely cause of the capture gap. The exact loss in the bench run is unconfirmed.

Every queued line reserved 640 B regardless of its length. The console queues the whole `status` reply before the serial drain, so the response can overlap startup lines waiting for the UART.

The logger now packs complete lines by byte count in 10,240 B of queue storage. Each drain makes at most one write of at most 128 B and uses the reported TX space. The logger rejects a whole line if its text exceeds 638 B or there is insufficient queue space.

The host checks are `status_during_gateway_startup_includes_health` in `test_runtime` and `test_gateway_burst_can_queue_more_than_sixteen_lines` in `test_serial_logger`. B1 and B3 still need a capture opened at startup and a slot-timing check on boards.

Bench, 1 January 2027, image of `ac66dfca` on one pair: a capture opened about 2 s after the upload reset of both boards ended with `log_dropped=0` on both, with three `HEALTH` lines on each (startup, the requested `status`, the end of the capture). The slot timing of this image is not yet checked.

## ERR-312 - Missing or refused Gateway evidence could pass bench scoring

Severity MEDIUM, bench scorer. Status CLOSED - VERIFIED (`HOST`). Iteration 103. Found in an audit of the scorer for wire v11.

Expected: a limited Gateway needs a logged airtime window, and every RF profile status in a physical capture permits TX. Observed: removing all Gateway `AIRTIME` lines left `accounted_airtime` at PASS. A second `RF_PROFILE` with `tx_allowed=0` also passed configuration after an earlier `tx_allowed=1`. The Gateway completion lines omit uptime, and the firmware sets `tx_allowed=0` when the record load failed or the radio is unhealthy. A finite number outside the Decimal arithmetic range in an instrument summary or delivery ledger also raised an uncaught overflow.

Repair: `tools/bench_acceptance.py` reports NOT MEASURED for missing Gateway window status when no violation is known. It requires TX permission on every RF profile line. Decimal arithmetic errors use the input error path, with exit code 2 and no input value in the diagnostic.

Check: `test_span_gateway_without_airtime_status_cannot_pass_accounting`, `test_physical_configuration_refuses_inconsistent_rf_and_generation`, and `test_cli_rejects_decimal_overflow_without_echoing_csv_values` failed before the repair. The scorer suite passes on synthetic data. The two measured captures of the first board pair score as before.

## ERR-313 - Capture join could use evidence from another boot or session

Severity MEDIUM, capture join. Status CLOSED - VERIFIED (`HOST`). Iteration 103. Found in an audit of wire v8 and span capture joins.

Expected: a reception and a transmission match the row's boot and Gateway session. Observed: a wire v8 reception could survive a Gateway BOOT or match a slot for another Client boot. A transmission from another boot could populate `client_tx` as `yes`. In a span capture, a Client TX logged before any accepted Beacon could match a reception in a later Gateway session with the same frame, slot, node and Client boot. A zero rescue interval also raised an uncaught division by zero.

Repair: `tools/capture_join.py` clears the pending wire v8 reception at Gateway BOOT, matches its Client boot, and attributes Client TX to a specific boot. Span TX with no session evidence takes the session only when the capture has one Gateway session and no Gateway BOOT; otherwise it keeps an unknown session and outcome. Invalid wire v11 rescue intervals are refused with exit code 2 and no input value in the diagnostic.

Check: the boot, session and rescue interval regressions in `tools/test_capture_join.py` failed before the repair. The join suite passes on synthetic data. On the two measured captures of the first board pair the joined CSV is byte-identical to the one of the old join.

## ERR-314 - One wrong read of a snapshot checksum kept a Client off the air

Severity MEDIUM, delivery store. Status CLOSED - VERIFIED (`HOST`). Iteration 103. Found in an audit of the firmware.

Expected: a single wrong read at the start neither keeps the radio off nor hides the newest snapshot (ERR-271). Observed: ERR-271 read the commit word again, but not the contents. A read that returned one wrong bit in the checksum of the newest committed snapshot marked its sector damaged. With no older snapshot `begin` failed; with an older one the scan refused to fall back past the newest. The Client then stayed in provisioning with `delivery_store_unavailable` until the next reset.

Repair: `FlashRecordStore::begin` reads a committed sector with wrong contents up to two more times and counts it as damaged only if no read gives a committed, valid snapshot. A clean start still reads 65 times.

Check: `a_bad_checksum_read_does_not_hide_the_newest_snapshot` in `test/test_delivery` failed before the repair, with one and with two snapshots.

## ERR-315 - The scorer failed a capture that opened between the session start and the first Beacon

Severity LOW, bench scorer. Status CLOSED - VERIFIED (`HOST`). Iteration 103. Found in a steady capture of the first board pair.

Expected: the first span of a Gateway session above 1 listens for the old frame grid and has no slot line (ADR-124), so the scorer leaves it out. Observed: the scorer found that span only by the `V11_SESSION` line. A capture that opened after that line and before the first Beacon failed `serial_schedule` with one missing open summary for each frame of the first span.

Repair: `listening_spans` in `tools/capture_join.py` also takes a `V11_LINK_STATUS` with `frame=0` before the first Beacon of a session as the start of that session.

Check: `test_a_capture_opened_after_the_session_line_still_finds_the_listening_span` failed before the repair. The measured steady capture passes `serial_schedule` now; the two earlier captures score as before.
## ERR-316 - The Gateway display showed SEARCH for ever

Severity LOW, display. Status CLOSED - VERIFIED (`HOST`). Iteration 103. Found by the owner on a Gateway during the reset runs.

Expected: SEARCH on the display means that a Client looks for a Beacon. Observed: the second row of the Gateway read `GATEWAY 1 SEARCH` at all times. `MulticlientLink::searchingForBeacon` returns true without an anchor, and only a Client anchors to a received Beacon. The serial status already wrote `beacon=n/a` for a Gateway; the display snapshot took the value without the role. The radio and the schedule were not affected.

Repair: `searchingForBeacon` is false on a Gateway.

Check: `a_gateway_never_searches_for_a_beacon` in `test_wire_v9_span` failed before the repair.

## ERR-317 - A killed capture leaves its recorded serial logs unscorable

Severity MEDIUM, bench capture and scorer. Status CLOSED - VERIFIED (`HOST`). Iteration 104. Found during a Client reset run.

Expected: an operator can recover diagnostic results for the part of a long capture that reached disk. Observed: the capture process disappeared about 88 minutes into the run. `capture.json` was still `RUNNING` with zero byte counts. The scorer refused it with exit code 2 even though raw logs were present. The Windows parent job is a suspected cause of process loss.

Repair: `tools/capture_bench.py` atomically checkpoints stream progress and resets every 60 s. For a handled interruption it closes ports, finalizes the manifest and exits 130. `tools/capture_join.py` and `tools/bench_acceptance.py` share `--allow-incomplete` recovery. Partial scoring always exits 1 and reports the elapsed and requested durations. The schema stays at 2.

Check: the checkpoint, signal and incomplete-score regressions in `tools/test_capture_bench.py` and `tools/test_bench_acceptance.py` failed before the repair. The suites pass with fake ports and synthetic logs. A live Windows console close on boards remains untested.

## ERR-318 - A stopped bench queue loses its place and leaves later runs pending

Severity MEDIUM, bench automation. Status CLOSED - VERIFIED (`HOST`). Iteration 104. Found during an overnight reset plan.

Expected: a new queue process can resume at the interrupted step and preserve the attempt. Observed: after the process disappeared, the shell script left no exit code for the active capture and never started the remaining capture. Its own lifetime may have depended on the parent Windows job.

Repair: `tools/bench_queue.py` records step attempts, exit codes and a 30 s heartbeat. It detaches when requested, waits for surviving steps, reuses their completed receipts, and gives a new directory to a retried capture. A `STOP` file pauses before the next step.

Check: `tools/test_bench_queue.py` covers resume, stop, the Windows breakaway fallback and a forced queue-process exit with a surviving fake capture command. Real uploads and radio measurements remain untested.

## ERR-319 - The Gateway treated old DATA as a stale link

Severity LOW, display. Status FIXED — UNVERIFIED on boards. Iteration 104, `OledStatusDisplay`, firmware 0.4.0-alpha.1, wire v11.

The Gateway stamps the latest validated DATA reception. The display used two Beacon gaps as a deadline for DATA, so a healthy Client with an empty queue or an airtime hold could make it show `LAST STALE`. A 311 s silence with a stored pace of 75 s reproduces the label. The cause of the owner's long bench observation has yet to be measured.

The Gateway now displays `WAIT FOR DATA` or `LAST DATA P` with the sender's ID, reception metrics and age. `gateway_reports_data_age_across_a_quiet_client_interval` in `test_display` failed before the repair and passed after it.

## ERR-320 - The Client could show SYNC and STALE together

Severity LOW, display. Status FIXED — UNVERIFIED on boards. Iteration 104, `OledStatusDisplay`, firmware 0.4.0-alpha.1, wire v11.

The Client's freshness label switched at two Beacon gaps. The search state allowed extra time for the last Beacon, so at exactly 30 s after a Beacon with a 15 s pace the display could show `SYNC LAST STALE`. DATA airtime deferral is independent of Beacon reception.

LINK now says `BCN WAIT`, `BCN SYNC` or `BCN SEARCH` using the Client's reception history and actual search state. The local send issue has its own row. `client_beacon_state_is_independent_of_data_airtime` in `test_display` failed before the repair and passed after it.

## ERR-321 - Old airtime and search flags could hide a newer Client issue

Severity LOW, display. Status FIXED — UNVERIFIED on boards. Iteration 104, `OledStatusDisplay`, firmware 0.4.0-alpha.1, wire v11.

After a refused airtime check, a Client can skip a later slot while it waits for confirmation. The old `AIR WAIT` flag hid the newer `SESS HOLD`. `SEARCH` also overwrote Client scheduling issues, and the formatter accepted a Client search flag on a Gateway snapshot even though the link already guards it (ERR-316).

The status row gives the latest Client scheduling issue priority, then the local airtime flag, then Client-only search. The LINK page still shows the Beacon state. `latest_client_blocker_takes_priority_over_search_and_old_airtime` and `gateway_ignores_client_only_status` in `test_display` failed before the repair and passed after it.

## ERR-322 - The status row could cut off the reason for a wait

Severity LOW, display. Status FIXED — UNVERIFIED on boards. Iteration 104, `OledStatusDisplay`, firmware 0.4.0-alpha.1, wire v11.

The panel fits 21 full characters at 6 pixels each. At node ID 65534, `GATEWAY 65534 AIR WAIT` took 22 characters and the row buffer dropped the final character. Long Client wait labels also exceeded 21 characters.

The status row uses `GW` and `CL` and keeps the full ID and reason. `role_id_and_longest_status_fit_on_one_row` in `test_display` failed before the repair and passed after it.

## ERR-323 - RETRY showed zero without counting retries

Severity LOW, display. Status FIXED — UNVERIFIED on boards. Iteration 104, `OledStatusDisplay`, firmware 0.4.0-alpha.1, wire v11.

Wire v11 never increments the field behind `RETRY`. It still showed zero when a Client attempted a record again after missing feedback. The DATA page now displays `AUTH DROP`, a populated counter on both roles, and labels the Gateway's extra DATA counter `EXTRA DATA`.

`data_page_reports_counted_events` in `test_display` failed before the repair and passed after it.

## ERR-324 - The Client presented acknowledgments as application acceptance

Severity LOW, display. Status FIXED — UNVERIFIED on boards. Iteration 104, `OledStatusDisplay`, firmware 0.4.0-alpha.1, wire v11.

The Client can match a positive ACK for an accepted, duplicate or permanently discarded record. The same match incremented `APP OK` and displayed `APP ACCEPTED` for all three outcomes.

The Client now shows `DATA ACK` and labels the last ACK outcome. The Gateway keeps `APP OK` for its local application count. `client_ack_is_not_a_claim_of_sink_acceptance` in `test_display` failed before the repair and passed after it.

## ERR-325 - The ACK page could show feedback from the previous session

Severity LOW, display. Status FIXED — UNVERIFIED on boards. Iteration 104, `MulticlientLink`, firmware 0.4.0-alpha.1, wire v11.

After a Gateway restart, its first verified Beacon could give the Client a new session without feedback. The ACK page retained the previous session's frame. The Gateway could also retain older feedback when it rolled over its frame numbering.

The link clears the ACK summary when the Gateway starts a session or the Client accepts a Beacon in a newer session. The Client clears the previous session's last ACK outcome and confirmed DATA SF. Local cumulative counters are kept. `client_ack_page_drops_feedback_from_an_old_gateway_session` and `gateway_ack_page_starts_empty_after_session_rollover` in `test_runtime` failed before the repair and passed after it.

## ERR-326 - Provisioning advertised a second page with the same body

Severity LOW, display. Status FIXED — UNVERIFIED on boards. Iteration 104, `OledStatusDisplay`, firmware 0.4.0-alpha.1, wire v11.

The provisioning title alternated `1/2` and `2/2` every five seconds while both pages showed the same reason and instructions. Provisioning now uses a single unnumbered screen. `provisioning_has_one_screen` in `test_display` failed before the repair and passed after it.

## ERR-327 - Fault and restart hold advanced hidden status pages

Severity LOW, display. Status FIXED — UNVERIFIED on boards. Iteration 104, `OledStatusDisplay`, firmware 0.4.0-alpha.1, wire v11.

If a radio fault began after DATA, the rotation could advance to ACK while the fault screen covered it. Recovery could resume at that hidden page. Fault and restart hold now suspend page rotation and recovery starts at LINK.

`exceptional_screens_restart_the_page_cycle_at_link` in `test_display` failed before the repair and passed after it.

## ERR-328 - Wire v11 reset recovery ignored the capture clock

Severity LOW, bench scorer. Status CLOSED - VERIFIED (`HOST`). Iteration 104, `tools/bench_acceptance.py`, wire v11.

The scorer left scheduled recovery NOT MEASURED even when the capture recorded a reset pulse and the serial journals timestamped the affected boards on the same host clock.

The scorer now uses receipt times and joined DATA and ACK identities to report the reset milestones and apply the runbook's eight-slot limit. It reports the observed variation in receipt times. Absolute serial delay and RF timing remain NOT MEASURED.

`test_v11_scheduled_both_reset_uses_shared_receipt_times` and `test_v11_checkpoint_keeps_reset_recovery_evidence` failed before the repair and passed after it. The scorer also checks a prefix that ends before recovery, missing ACKs and an extra BOOT.

## ERR-329 - Study runners required POSIX process and file locks on Windows

Severity MEDIUM, study tools. Status CLOSED - VERIFIED (`HOST`). Iteration 104, `tools/v10_joint_study.py` and `tools/v11_unseen_study.py`, wire v11.

A Windows operator could stop at the missing `fcntl` import before creating or reopening a study. The worker and engine launch and timeout paths also used POSIX commands. Windows now uses byte-range locks for the study and its worker slots, native process tree cleanup, and native timing and executable names for plan 9.

`test_fresh_study_builds_both_engines_before_recording_identity` and `test_lost_lock_is_no_failure` failed before the fix and passed after it. A Windows smoke test recorded an error from a simulated plan 8 engine, ended a timed-out plan 9 process with its child, and reused the slot. A short model run also built and started both native plan 9 executables.

## ERR-330 - A transient Windows rename error stopped study publication

Severity MEDIUM, study tools. Status CLOSED - VERIFIED (`HOST`). Iteration 104, `tools/experiments/study_io.py`, wire v11.

Windows could refuse the atomic move of a staged result folder with access denied. The study now retries access and sharing errors with 0.30 s of total backoff. Plan 8 checks its publication deadline before each attempt. Permanent errors still propagate.

`test_a_kill_after_the_output_keeps_the_study_complete` and `test_publish_retries_a_windows_sharing_violation` failed before the fix and passed after it.

## ERR-331 - Windows line endings disagreed with study hashes

Severity MEDIUM, study tools. Status CLOSED - VERIFIED (`HOST`). Iteration 104, `tools/v10_joint_study.py` and `tools/v11_unseen_study.py`, wire v11.

Plan 8 hashed frozen settings with LF, but text mode wrote CRLF on Windows. Plan 9 used the same text mode for scenarios, whose literal bytes are hashed by the engine. The runners now write LF for published study files and plan 9 scenarios.

`test_a_kill_during_the_freeze_does_not_block` failed before the fix and passed after it. `test_engine_receives_the_bytes_used_to_hash_the_scenario` checks the actual scenario bytes at process launch. Both native plan 9 executables also reported the hash of the generated scenario in a short model run.

## ERR-332 - Plan 9 report output failed with redirected Windows stdout

Severity LOW, study tools. Status CLOSED - VERIFIED (`HOST`). Iteration 104, `tools/plan9_record.py`, wire v11.

The report contains a square root sign. With Windows stdout redirected to a pipe or file using code page 1252, the report ended with `UnicodeEncodeError`. Both command forms now write UTF-8 on Windows.

`test_both_ways_to_call_it_work` failed before the fix and passed after it with code page 1252 selected for redirected stdout.

## ERR-333 - Resume skipped an interrupted queue step

Severity MEDIUM, bench queue. Status CLOSED - VERIFIED (`HOST`). Iteration 104, `tools/bench_queue.py`.

With `on_failure=continue`, a Ctrl+C in a sleep step recorded exit 130 as a failure. The queue ran the next step and skipped the unfinished wait on resume. The same classification applied to interrupted joins, scores and uploads.

The queue pauses on an interrupted step and retries it on resume. It recognizes exit 130, signal exits and the Windows Ctrl+C exit status. `test_interrupted_sleep_is_retried_even_with_continue_policy` failed before the repair and passed after it.

## ERR-334 - The reset scorer counted buffered DATA from before BOOT

Severity LOW, bench scorer. Status CLOSED - VERIFIED (`HOST`). Iteration 104, `tools/bench_acceptance.py`, wire v11.

One USB receipt chunk can contain the end of a Client DATA line from the old boot and the new BOOT line. The scorer gave both the same receipt time and reported the old DATA as the first post-reset transmission.

The scorer uses Client stream order to select the post-BOOT Beacon, DATA, airtime wait and matching ACK. It still reports elapsed time from the receipt clock. `test_v11_client_data_milestone_uses_rows_after_boot` failed before the repair and passed after it.

## ERR-335 - Missing feedback hid an exhausted recovery window

Severity MEDIUM, bench scorer. Status CLOSED - VERIFIED (`HOST`). Iteration 104, `tools/bench_acceptance.py`, wire v11.

The Gateway supplied eight eligible table slots and sent a later Beacon. The Client missed that Beacon and the following Beacons and had no matching ACK. The complete capture continued past the feedback transmission, but the recovery check returned NOT MEASURED.

The scorer can close the window from the Gateway's later Beacon transmission and a complete Client stream that continues past it. `test_v11_missing_feedback_beacons_after_eighth_slot_fail_complete_capture` failed before the repair and passed after it.

## ERR-336 - The DATA page kept an old result after the Client lost its anchor

Severity LOW, display. Status FIXED — UNVERIFIED on boards. Iteration 104, `MulticlientLink`, firmware 0.4.0-alpha.1, wire v11.

A Client confirmed one DATA, sent a later record and lost its Beacon anchor before receiving feedback. The payload port ended the pending attempt with an unknown result. The DATA page still showed `ACK CONFIRMED` for the earlier attempt.

Finishing pending attempts on anchor loss now also sets the display result to `ACK UNKNOWN`. A new Gateway session clears the outcome again. `client_data_page_reports_unknown_when_pending_ack_expires` in `test_runtime` failed before the repair and passed after it.

## ERR-337 - Resume reran a finalized capture when its runner died

Severity MEDIUM, bench queue. Status CLOSED - VERIFIED (`HOST`). Iteration 104, `tools/bench_queue.py`.

The capture process completed and published `capture.json`. If the runner died before it wrote its receipt, the queue treated the capture as unfinished. On resume it recorded a second capture, including a second scheduled reset.

When the runner receipt is missing, the queue accepts a finalized `COMPLETE` manifest for the current capture directory. A `RUNNING` or `INTERRUPTED` capture still needs a retry. `test_resume_keeps_a_finalized_capture_without_a_runner_receipt` failed before the repair and passed after it.

## ERR-338 - Schedule replay gave a generic failure for a capture opened mid-session

Severity LOW, schedule replay. Status CLOSED - VERIFIED (`HOST`). Iteration 104, `test_schedule_replay`, wire v10 and v11.

A capture opened during an active span can begin with open summaries or DATA results before its first logged Beacon. Replay needs the session start and first Beacon to reconstruct the schedule. With a DATA result first, it reported a null replay object instead of explaining which input was missing.

Replay now gives the same session-start diagnostic for a leading open summary, a slot result before the first Beacon, or a sent Beacon without its session-start event. `replay_requires_a_gateway_session_start` failed before the repair and passed after it. Replay still fails on a capture that starts mid-session and yields no conformance result.

2027-01-02 correction. A wire-v11 capture can start mid-session and still include a usable later session after a Gateway reset. Replay starts at the last session-start event and prints its line number. It keeps the RF profile and schedule configuration logged before that event and skips the earlier schedule events. A capture without a session start still gives the same diagnostic. `capture_replays_the_latest_gateway_session_after_a_reset` failed before this change and passed after it.

## ERR-339 - Schedule replay counted tables that it had not fully compared

Severity MEDIUM, schedule replay. Status CLOSED - VERIFIED (`HOST`). Iteration 104, `test_schedule_replay`, wire v11. Found by the independent review of pull request 89.

Replay counted a span as soon as the header of its Beacon agreed. A last span without its slot results, and a first span that only listens, counted as equal tables. The Adaptive capture of the Gateway reset run was reported with 35 equal spans, of which 33 had every slot result. Replay also accepted a session whose first Beacon was missing, an older session when a BOOT followed the last session start, and a change of the RF profile, the schedule configuration or the payload ceiling within a session.

Replay now counts only tables with every slot result and prints `partial_tail`. It requires `ack_back=0` on the first Beacon and an unbroken chain after it, a session start after the last BOOT, and constant settings. The reviewer showed each case accepted before the repair in a separate harness. `replay_counts_only_tables_with_every_slot`, `replay_refuses_a_lost_first_beacon_and_changed_settings` and `a_boot_after_the_last_session_start_is_seen` pass after it. The change is in the tests only, and the firmware is the same.

## ERR-340 - A bench queue test failed on macOS

Severity LOW, tests only. Status CLOSED - VERIFIED (`HOST`). Iteration 105, `test_bench_queue`. Found by the first run on macOS.

`test_resume_retries_capture_and_routes_join_and_acceptance_to_it` compared the path of its temporary folder with the path that `tools/bench_queue.py` passes on. The queue resolves symbolic links. On macOS the temporary folder is behind one, so the texts differed, while the queue did the right thing. Windows and Linux have no such link by default, and CI did not run the Python tests on macOS.

The test resolves its folder first. It failed before the repair and passes after it on macOS. CI runs the Python tests on macOS, Linux and Windows now.
