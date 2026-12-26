# Error log

[Decisions](DECISIONS.md) · [Build memory](BUILD_MEMORY.md) · [Open work](../agents/STATE.md#open-work)

Build errors, failed tests, runtime faults and warnings that block
acceptance: first what is open, then what still needs a board, then an index
of every number. The full text of ERR-001 to ERR-164 is in the
[snapshot](https://github.com/gedxxe/Adaptive-LoRa/blob/0f961f84a2a22dcfda1bbc4363ec5a00416ea22a/docs/en/ERROR_LOG.md),
or in `git show 0f961f8:docs/en/ERROR_LOG.md`.

## Rules

- Add a new entry at the end with severity, status, iteration, component,
  what was expected, what happened, the confirmed cause, the fix, the
  verification command and what still needs a board.
  [Entry form](../agents/VERIFY.md#error-entry)
- Severity: `CRITICAL` unsafe or uncontrolled transmission, data
  corruption, no boot. `HIGH` radio link or protocol fails. `MEDIUM`
  degraded or failed recovery. `LOW` diagnostics and documents.
- Status: `OPEN`, `FIXED — UNVERIFIED`, `CLOSED — VERIFIED`, `WONTFIX`
  with a reason.
- Add a status note when the state changes, and update the two tables
  below. Move closed entries older than about five iterations to the index
  with their Git commit (ADR-110). ERR-039 and ERR-040 were never assigned.

## Open

| Number | What is open | Next step |
|---|---|---|
| ERR-008 | Blocking calls inside RadioLib and the SDK limit how fast the loop reacts. No failure observed. | B3, B6 |
| ERR-010 | The logger checks free space but cannot prove that the serial driver never waits. | B1, B6 |
| ERR-092 | A Client keeps a higher SF longer than needed and takes airtime from others. `ADAPTIVE_LORA_EARLY_DOWNSHIFT` exists as an option. | B4, H9 |
| ERR-108 | New core dumps are suppressed (ADR-082). A board flashed earlier can still hold an old dump with stack contents. | Erase the region when a board leaves service |
| ERR-139 | The software reserves the maximum transmit charge. The real time on air below, at and above the limit is not measured. It blocks a deployment, not the authorized test of one pair. | B10 |
| ERR-162 | The dependency check has an exception for one Pillow advisory until 2027-01-21 UTC. | H23, review before that date |

## Fixed on the host, not yet checked on a board

The [open work](../agents/STATE.md#on-boards) describes each bench item.

| Bench item | Errors | What the board must show |
|---|---|---|
| B1 | ERR-085, ERR-091 | Delivery without typing `probe`, and after a Gateway restart |
| B2 | ERR-075, ERR-009 | Client verification time; stack margin with the static SPI buffers that replaced RadioLib's allocations. Allocations elsewhere in the SDK are not excluded. |
| B3 | ERR-131, ERR-146 | DIO1 only at packet end; launch inside the slot |
| B4 | ERR-095, ERR-117, ERR-121 | First delivery after a Gateway start |
| B6 | ERR-021, ERR-023, ERR-098, ERR-132 | Watchdog reset, records after an erased default `nvs`, radio fault with a console that answers |
| B9 | ERR-126, ERR-149 | Migration and installer refusals |
| B10 | ERR-101, ERR-102, ERR-103, ERR-133, ERR-134, ERR-135, ERR-141, ERR-145 | Airtime charge through faults and resets, waits, link margin, drift |
| B11 | ERR-104, ERR-147, ERR-156 | Restart hold; queue and store through power cuts and a smaller capacity |
| B12 | ERR-105 | Refusal of a Beacon from an older session |

## Index

| Number | Subject |
|---|---|
| ERR-001 | Build tools require cache/process access outside sandbox |
| ERR-002 | Native test source missing standard library includes |
| ERR-003 | Unity rejects zero-length array assertion |
| ERR-004 | Firmware build saw incomplete header cleanup |
| ERR-005 | RadioLib native USB CDC warning |
| ERR-006 | Metadata probe encoding/options and sandbox startup failures |
| ERR-007 | Driver header-error filter needs valid-header qualification |
| ERR-008 | Synchronous operations limit cooperative-loop deadlines |
| ERR-009 | RadioLib default SPI path allocates scratch buffers |
| ERR-010 | Logger capacity check does not prove nonblocking SDK I/O |
| ERR-011 | Production log-format macros hidden by legacy MinGW header |
| ERR-012 | Added historical notice used mixed line endings |
| ERR-013 | Migration equivalence checker renamed a preserved storage literal |
| ERR-014 | Staged scanner confused HTTPS URLs with drive paths |
| ERR-015 | Captured PlatformIO display whitespace failed staging check |
| ERR-016 | Restricted shell read requests stalled before output |
| ERR-017 | Native Unity did not enable requested 64-bit assertions |
| ERR-018 | Probe launcher setup failures |
| ERR-019 | Unbounded session-ID generation |
| ERR-020 | Stale runtime timestamps across synchronous dependencies |
| ERR-021 | Unbounded upstream TX BUSY-ramp dependency path |
| ERR-022 | Capture interruption reported as successful completion |
| ERR-023 | SDK startup can format NVS before Runtime |
| ERR-024 | Publication auto-review did not recognize attached authorization |
| ERR-025 | Iteration014 audit tooling and native fixture setup |
| ERR-026 | Iteration 015 new Chinese research link |
| ERR-027 | Iteration 016 native helper name collision |
| ERR-028 | Iteration 016 shared PlatformIO build output |
| ERR-029 | Iteration 019 native timing and serial fixtures |
| ERR-030 | RadioLib retains low-power OCP after 22 dBm PA setup |
| ERR-031 | Compiler compatibility in the v3 envelope and mask code |
| ERR-032 | Native runtime fixture stopped draining serial too early |
| ERR-033 | v3 Client OLED can stay dark before synchronization |
| ERR-034 | v3 OLED page numbers skip when the radio defers a repaint |
| ERR-035 | Gateway opened a retry receive slot after a failed bitmap TX |
| ERR-036 | Client OLED froze after loss of gateway beacons |
| ERR-037 | Gateway OLED starvation and persistent display fault |
| ERR-038 | Old title characters could trigger OLED redraws |
| ERR-041 | v3 used service time for on-air completion |
| ERR-042 | Iteration 021 validation setup |
| ERR-043 | Documentation audit verification setup |
| ERR-044 | Native adaptive build compatibility |
| ERR-045 | Documentation preview |
| ERR-046 | README pseudocode presentation |
| ERR-047 | Figure verification tools on Windows |
| ERR-048 | Final ACK fault masked a successful DATA reception |
| ERR-049 | Host verification environment |
| ERR-050 | Gateway missed its receive slot and trained ADR on the retry |
| ERR-051 | SF10 DATA range and separation from control in the host test |
| ERR-052 | Nested Windows command failed to launch the comparison build |
| ERR-053 | ADR can restart too low after intermittent loss |
| ERR-054 | Optional Markdown preview dependency missing |
| ERR-055 | Native compiler and package lock during the 32 B revision |
| ERR-056 | Field status wording in the bilingual consistency check |
| ERR-057 | ADR test fixture carried earlier loss into the blockage case |
| ERR-058 | A missing Grant can train SF upward |
| ERR-059 | A lower-SF trial can outlive its receipt limit |
| ERR-060 | Documentation verification launcher and log path |
| ERR-061 | DATA SF stalls when the Request margin is optimistic |
| ERR-062 | Simulator test expected the former stalled behavior |
| ERR-063 | Frame timing status suppresses otherwise usable primary loss |
| ERR-064 | Intermittent complete loss never opens the recovery trial |
| ERR-065 | An extra display-math block violates the bilingual layout check |
| ERR-066 | Failed normal upshifts keep holding airtime |
| ERR-067 | Frame timing faults can prevent committing a valid SF |
| ERR-068 | Native timing and capture assertions needed alignment |
| ERR-069 | Rotating build and Windows test launcher |
| ERR-070 | Unsupported operator macro on GitHub |
| ERR-071 | Compatibility table checker expected only four firmware profiles |
| ERR-072 | Unconfirmed epoch could clear delivery telemetry |
| ERR-073 | Secure build and provisioning tool integration |
| ERR-074 | Algorithm references and figure review |
| ERR-075 | Signed control missed the launch window |
| ERR-076 | Host model compiler blocked by Windows sandbox |
| ERR-077 | Client discarded a retry grant after a local TX failure |
| ERR-078 | PlatformIO initially failed to resolve the Arduino framework |
| ERR-079 | Stalled Client skipped the first valid cumulative bitmap |
| ERR-080 | Secure radio staging could dispatch outside the slot |
| ERR-081 | Delayed radio poll discarded an on-time TX_DONE |
| ERR-082 | v1 RX stopped retrying after three failures |
| ERR-083 | v1 ACK timing depended on poll latency |
| ERR-084 | Manual provisioning could target the wrong NVS range |
| ERR-085 | The secure test Client starts with an empty transmit queue |
| ERR-086 | Agent contract and integration notes drifted from the code |
| ERR-087 | PlatformIO Python lacked the NVS image generator |
| ERR-088 | Consistency test sandbox lacked the linked log files |
| ERR-089 | Audit gaps in procedures and references |
| ERR-090 | Firmware images embed their build time |
| ERR-091 | A restarted Gateway beaconed over the previous calendar |
| ERR-092 | Higher-SF reservations outlast the need and starve peers |
| ERR-093 | A failed Grant aged an active Client toward the idle reset |
| ERR-094 | A link-sample line could lose its last fields |
| ERR-095 | Under rotation a Client that needs SF10 can wait many sweeps |
| ERR-096 | Long host runs started from an agent shell were stopped |
| ERR-097 | Three tests assumed the default SF policy |
| ERR-098 | The loop watchdog could reset a board whose radio does not answer |
| ERR-099 | A shell escape and a stopped run broke two local builds |
| ERR-100 | Module layers depended upward and in a cycle |
| ERR-101 | Transmission needed no regional RF profile and no airtime accounting |
| ERR-102 | SF9 control has less link margin than SF10 DATA |
| ERR-103 | A replayed Beacon that a Client missed shifts its calendar |
| ERR-104 | Repeated abnormal resets had no backoff and a failed radio no restart |
| ERR-105 | A replayed Beacon of an older Gateway session elicits a Request |
| ERR-106 | The ESP32 toolchain rejected `return {}` for a roster |
| ERR-107 | The build platform was not pinned |
| ERR-108 | Core dumps can store stack contents in plaintext flash |
| ERR-109 | A latest-value queue delivered a sample one period old |
| ERR-110 | The freshness estimate starved rarely polled positions |
| ERR-111 | The experiment engine simulated networks the firmware refuses |
| ERR-112 | The secure deployment guides stated schedule version 3 |
| ERR-113 | Plan::retrySpan had an unguarded index and cppcheck findings |
| ERR-114 | PlatformIO Core 6.1.19 pulls Starlette with published advisories |
| ERR-115 | The first remote CI run failed two jobs |
| ERR-116 | Firmware images embedded the build machine's paths |
| ERR-117 | SF10 Clients can miss the 400-frame first-delivery bound |
| ERR-118 | Algorithm 1 described an SF10 trial the firmware did not start |
| ERR-119 | A stale Beacon copy could lock a reset Client out of its session |
| ERR-120 | A Beacon that missed its launch spent its group's rotation turn |
| ERR-121 | Idle Clients start an SF10 trial and shrink the rotation's groups |
| ERR-122 | A failed radio reinitialization kept the driver initialized |
| ERR-123 | Two tool checks depended on timing and file encoding |
| ERR-124 | A failed Beacon spent per-position turns |
| ERR-125 | Airtime history and completion charges could be understated |
| ERR-126 | Default-NVS migration could overwrite a newer generation |
| ERR-127 | Record validation and import could miscount deliveries |
| ERR-128 | Release eligibility could use stale heavy verification |
| ERR-129 | A research evidence link resolved to a directory |
| ERR-130 | A duplicate record generated a second application event |
| ERR-131 | HEADER_VALID could timestamp the start of a packet as RX completion |
| ERR-132 | Boot faults and the Client SF policy lacked clear status |
| ERR-133 | A Gateway airtime hold looked like a link stall on the OLED |
| ERR-134 | An uncertain TX start kept only the predicted packet charge |
| ERR-135 | Failed pre-TX standby left an airtime charge |
| ERR-136 | Ambiguous capture identity could produce acceptance evidence |
| ERR-137 | Implicit site RF inputs and duplicate JSON keys |
| ERR-138 | Windows sanitizer compiler and concurrent package setup |
| ERR-139 | Packet overrun headroom |
| ERR-140 | MODEL lease aggregate triggered static-analysis warnings |
| ERR-141 | Digital timing edges could pass the measured-airtime gate |
| ERR-142 | Deployment model accepted invalid registry and service inputs |
| ERR-143 | Python provisioning and manifest validation could disagree |
| ERR-144 | RF envelope and fleet configuration could disagree with physical evidence |
| ERR-145 | Stop and reinit can leave a TX charge with only nominal airtime |
| ERR-146 | A slotted SET_TX could dispatch after the deadline check |
| ERR-147 | Durable queue advanced after a failed head removal |
| ERR-148 | Both README equations shared malformed row breaks |
| ERR-149 | Preflash checks allowed destructive identity and session changes |
| ERR-150 | Nominal airtime was reported as deployment cadence |
| ERR-151 | Gateway feasibility budgeted unreachable rosters |
| ERR-152 | Inventory lost the inherited platform pin |
| ERR-153 | The default build could silently select FRESHNESS |
| ERR-154 | Duplicate identities admitted on FIFO restore |
| ERR-155 | Unknown queue settings admitted |
| ERR-156 | Capacity reduction hid pending records |
| ERR-157 | Capacity model failed as a Python module |
| ERR-158 | Concurrent builds lost SCons state |
| ERR-159 | Runtime submission bypassed the attached queue |
| ERR-160 | Radio startup failure blocked durable submission |
| ERR-161 | Unknown Gateway sink result acknowledged DATA |
| ERR-162 | OSV failed on a new advisory with no fixed release |
| ERR-163 | Documents explained the index wrongly and GitHub refused formulas |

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
[Before](../../logs/test/iteration-087-model-red.log) ·
[After](../../logs/test/iteration-087-model-green.log) ·
[Archive comparison](../../logs/test/iteration-087-model-archive.log) ·
[Rerun with slot times](../../logs/test/iteration-087-slot-times.log)
