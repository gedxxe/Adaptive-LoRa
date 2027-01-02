# Decisions

[Build memory](BUILD_MEMORY.md) · [Error log](ERROR_LOG.md) · [State](../agents/STATE.md)

The index names the replaced decisions and those that fit in one line. The
decisions that shape the current design follow, condensed. The original text of ADR-001
to ADR-109 is in the
[snapshot](https://github.com/gedxxe/Adaptive-LoRa/blob/0f961f84a2a22dcfda1bbc4363ec5a00416ea22a/docs/en/DECISIONS.md),
or in `git show 0f961f8:docs/en/DECISIONS.md`.

A new decision goes at the end. When it is replaced, move it to the index and
name its successor. ADR-029 was never assigned.

## Index of earlier and superseded decisions

| Number | Decision | State |
|---|---|---|
| ADR-001 | One firmware image with NVS role selection | In force. One image since ADR-056. |
| ADR-002 | LLCC68 driver, not SX1262 | Superseded by ADR-018: SX1262. |
| ADR-003 | Fixed-PHY HELLO/ACK before MAC scheduling | Done. The v1 image is only in the tag `v0.2.0-alpha.7`. |
| ADR-004 | Gateway-scheduled TDMA | In force. One Beacon starts each frame since ADR-111. |
| ADR-005 | ACK bitmap and deterministic selective retry | Bitmap in force, now in the next Beacon. Retry rounds are superseded by ADR-111. |
| ADR-006 | Conservative gateway-controlled ADR | Principle in force. DATA uses SF7 to SF10 (ADR-035), the rule is ADR-113. |
| ADR-007 | Keep cloud and meter integration out of M0–M2 | In force. |
| ADR-008 | Non-monolithic application structure | In force. Layers are checked since ADR-064. |
| ADR-009 | Bounded M2 persistence, console, replay window and diagnostics | v1 image and C3 board only. Records follow ADR-063 and ADR-065. |
| ADR-010 | Test production M2 apps through a minimal transport reference | In force for tests. |
| ADR-011 | Standalone Adaptive-LoRa identity and publication boundaries | Identity in force. Title from ADR-106 until ADR-112, namespace from ADR-053 and ADR-057. |
| ADR-012 | Verify production RadioDriver through one hardware reference | In force for tests. |
| ADR-013 | Verify production configuration policy through five storage operations | In force for tests. |
| ADR-014 | Execute the single production coordinator with native SDK adapters | In force. |
| ADR-015 | Bounded session renewal and fresh runtime boundary timestamps | Time handling in force. Sessions follow ADR-071. |
| ADR-016 | Backed-up physical gates and capture evidence contract | Earlier hardware plan. Acceptance follows ADR-091 and ADR-092. |
| ADR-017 | Canonical main baseline after Iteration 013 integration | Done. |
| ADR-018 | Single Heltec V3.2 HF production target | In force: Heltec with SX1262. The boards are V3.4. |
| ADR-019 | Current contract and host-only scheduling research | Superseded: scheduling runs in the firmware since ADR-022. |
| ADR-020 | Optional onboard OLED diagnostics | Display in force. Timing from ADR-023. |
| ADR-021 | Separate v2 research image and restore the fixed PHY | v2 image, only in the tag. |
| ADR-022 | Exact-length multi-client grants and shared retries | Superseded by ADR-111: no Grant and no retry slots. |
| ADR-023 | Schedule OLED work after the v3 radio phases | In force: the display draws only in quiet windows. The v3 presets and frame reserves are only in the tag. |
| ADR-024 | Keep one v3 firmware build target | Superseded by ADR-056. |
| ADR-025 | Client OLED boot screen before beacon acquisition | In force. |
| ADR-026 | Advance v3 OLED pages after a complete repaint | In force: the 5 s of a page start after its repaint. The added 150 ms per frame is only in the tag. |
| ADR-027 | Confirm bitmap transmission before opening gateway retry slots | Superseded by ADR-111: no retry slots. |
| ADR-028 | Keep v3 diagnostics available during beacon search | In force: single display steps during Beacon search. The added 250 ms per frame is only in the tag. |
| ADR-030 | Separate radio completion time from slot launch time | In force. |
| ADR-031 | Make multiclient the default and evaluate ADR offline | Superseded by ADR-032 and ADR-056. |
| ADR-032 | Per-frame adaptive DATA grants with a common control PHY | Control at SF9 in force. The Grant is superseded by ADR-111. |
| ADR-033 | Eight-Client bench load and timing evidence | Load superseded by ADR-037 and ADR-063. |
| ADR-034 | Observe DATA and separate scheduler faults from RF loss | In force: a slot that the Gateway did not listen to is no evidence. |
| ADR-035 | SF10 for budgeted DATA slots | In force. |
| ADR-036 | Recover the last verified SF after a walk outage | Superseded by ADR-113. |
| ADR-037 | Use 32-byte synthetic DATA in the adaptive field profile | In force as the default of ADR-063. |
| ADR-038 | Separate loss evidence from SNR margin | Superseded by ADR-113. |
| ADR-039 | Qualify complete DATA loss and bound trial lifetime | Superseded by ADR-113. |
| ADR-040 | Search for a usable DATA SF within the roster budget | Superseded by ADR-113. |
| ADR-041 | Track primary receive evidence per Client | In force for each slot. |
| ADR-042 | Give every DATA upshift a temporary reservation | Superseded by ADR-113. |
| ADR-043 | Rotate the registry through feasible groups | Superseded by ADR-111. Rotation Mode keeps the sweep, turns follow ADR-083. |
| ADR-045 | Budget signed control separately | Superseded by ADR-111. The Beacon keeps 220 ms to sign and 340 ms to verify. |
| ADR-046 | Test one secure report through the standard serial console | In force. The default workload sends samples without it (ADR-050). |
| ADR-047 | Use the radio timestamp for feedback recovery | Superseded by ADR-111: a missed slot is not recovered in its frame. |
| ADR-048 | Enforce deadlines at the radio boundary and keep RX recovery live | In force at the radio boundary. Launch refined by ADR-095. |
| ADR-049 | Separate firmware updates from initial secure provisioning | Superseded by ADR-057, ADR-072 and ADR-097. |
| ADR-050 | Start secure test traffic without serial input | In force. The role record selects the workload (ADR-063). |
| ADR-051 | Keep agent working rules in docs/agents | In force. File layout superseded by ADR-110. |
| ADR-053 | Store the plaintext role under the project namespace | Superseded by ADR-056 and ADR-057. |
| ADR-055 | Role-neutral agent handbook with a checked state ledger | In force. File layout superseded by ADR-110. |
| ADR-058 | SF policy experiments are opt-in build options | Superseded by ADR-113. |
| ADR-059 | Start each session close to the SF it needs | Superseded by ADR-060. |
| ADR-060 | Session start without the uncalibrated SNR offset | Superseded by ADR-113. |
| ADR-062 | Assurance page and the `Preferences` adapter in native tests | Page and adapter test in force. Its five evidence classes are replaced by ADR-110. |
| ADR-070 | Requests at the DATA SF and SF10 Request slots for silent positions | Superseded by ADR-111: no Request. |
| ADR-075 | Group selection rules and schedule revision 4 | Superseded by ADR-111 and ADR-112. |
| ADR-078 | SF10 trial after a Request heard only in a boosted slot | Superseded by ADR-113. |
| ADR-080 | Gateway duty pricing stays an opt-in experiment | Superseded by ADR-112. The options are removed. |
| ADR-081 | A boosted Request with an SF9 margin keeps the session's SF | Superseded by ADR-113. |
| ADR-085 | Attach a separate Gateway application record sink | In force. Diagnostic output has metadata only; an optional `RecordSink` takes the records. |
| ADR-088 | Hold the airtime charge after an uncertain TX start | In force, restated in ADR-094. |
| ADR-089 | Refund a packet after a failed pre-TX standby | In force, restated in ADR-094. |
| ADR-090 | Require all site RF inputs in direct provisioning | In force. Missing RF inputs or duplicate JSON keys stop before a file is written (ERR-137). |
| ADR-091 | Require session and RF evidence for offline acceptance | In force. The scorer uses session-tagged samples and matching RF records (ERR-136). |
| ADR-093 | Use explicit deployment settings and cross-check physical evidence | In force. Deployment models check registry, SF and site values first (ERR-142). |
| ADR-098 | Report a uniform rolling cadence with reusable headroom | Superseded by ADR-112: the Gateway spaces its Beacons. |
| ADR-099 | Use the calendar's attainable roster for feasibility | Superseded by ADR-111: the start check takes one Beacon and one DATA packet for each role. |
| ADR-100 | Offer FRESHNESS as an inherited build preset | Superseded by ADR-112. The build is removed. |
| ADR-101 | Reject ambiguous queue state before service | In force. Duplicate identities or unknown policies refuse service (ERR-154, ERR-155). |
| ADR-102 | Restore the complete durable FIFO or refuse service | In force: a backlog above the capacity refuses service. Its count rule is superseded by ADR-103. |
| ADR-104 | Route Client submissions through the attached queue | In force. `submitPayload` uses the attached queue (ERR-159). |

## ADR-044 — Sign secure control and confirm freshness in the Grant

A board must recognize its Gateway, and one Client's key must not reveal
another. The Gateway signs control packets with P-256. Each Client has its
own secret for HMAC Requests and AES-CCM DATA. The signed 96-bit echo in the
Grant confirms the Client's fresh challenge before DATA. Retries send the
cached bytes. After a restored backup every board needs new credentials.

Since ADR-111 the Request, the Grant and the retries are gone. The Gateway still
signs, each Client still has its own secret, and the echo of the DATA tag in a
Beacon proves the answer.

## ADR-052 — Stay silent for one superframe when a Gateway session starts

Clients follow the old calendar until it ends. A new Gateway session
therefore listens for one frame period plus one slot guard before its first
Beacon. This is the shortest wait without collisions after a restart.

## ADR-054 — Reproducible images and a build-time rotation check

Builds of one commit gave different images because of embedded times.
`tools/reproducible_build.py` sets `SOURCE_DATE_EPOCH` to the commit time,
unless it is set already. A source archive without Git embeds its build time. A
build-time assertion shows that one Client with the largest payload and SF
fits a frame, so no registry position can block the sweep. Every source file
has an SPDX line.

## ADR-056 — One firmware image: wire v7 with build options

Several images with different wire versions confused operators. The tree
has one wire version, now v8 (ADR-111), and each build gives one image for both roles. Variants are compile-time
options that serial status reports. The plaintext images (wire v1, v2, v3,
v5, v6) exist only in the tag `v0.2.0-alpha.7`.

## ADR-057 — Dedicated `alora_nvs` partition for role and credentials

The Arduino core can format the default `nvs` partition at start (ERR-023).
Role and credentials are in their own 20 KiB partition `alora_nvs` at
0x670000, which the core never formats. The installer writes only this
partition and needs `--replace` to overwrite data. Older boards are migrated
once with `--from-default-nvs`.

## ADR-061 — The loop watchdog starts at the end of setup

RadioLib needs more than 5 s to give up on a silent radio, so a watchdog
during setup would reset such a board forever (ERR-098). The watchdog starts
at the end of setup, on every path. Setup steps must stay bounded.

## ADR-063 — Provisioned RF, payload and workload settings in role record schema 2

Site settings do not belong in the image. Frequency, TX power, payload
ceiling and workload are in the role record. Modulation, calendar, crypto
allowances, buffer sizes and SF parameters stay in the image, because
airtime, memory and the wire agreement depend on them. A record out of range
keeps the radio off. The firmware never rewrites a record at boot. Schema 2
of this decision was replaced by schema 3 (ADR-065).

## ADR-064 — Module layers checked by the include graph

Modules had upward and circular includes (ERR-100). The layers are config,
protocol, settings, radio, diagnostics, app and entry. Includes point down.
SDK headers stay in the adapters and in `Esp32Firmware`, which connects them.
`tools/test_architecture.py` checks this.

## ADR-065 — A regional RF profile gates every transmission

A board could transmit without any regional limit (ERR-101). Record schema 3
names a regional profile with its revision, antenna gain and feeder loss. The
radio stays off without a valid profile, and an unverified limit never
permits transmission. Schema 1 and 2 load without permission to transmit. The
checks are not proof of regulatory compliance.

## ADR-066 — One airtime accountant before SET_TX, a full charge at boot and a feasibility check

`RadioDriver::transmit` asks one `AirtimeAccountant` before each SET_TX. No
clock survives a power cycle, so the account is full after each reset: at a
1 h duty-cycle limit a board waits 3,656.25 s. The Gateway reserves a whole
frame before the Beacon, a Client a whole exchange before the Request. The
Gateway refuses to start a network that the profile cannot carry. Since
ADR-111 the Gateway reserves one Beacon and a Client one DATA packet.

## ADR-067 — Delivery stages, a bounded application queue and record-level idempotency

The packets have no field for storage. An ACK therefore means that the
application accepted the sample, not that it is stored. The Gateway sink
returns `REFUSED`, `ACCEPTED`, `PERSISTED` or `DUPLICATE`. `PayloadQueue`
holds 1 to 8 samples with an explicit policy. `RecordFilter` drops duplicate
records within 32 sequence numbers. Application formats stay out of the core.

## ADR-068 — Operational recovery: restart guard and radio supervisor

Resets in a loop had no pause (ERR-104). From the third abnormal reset in a
row the radio waits 30 s, doubling to 15 min, while the console answers. A
power-on reset never waits. A
faulty radio restarts a bounded number of times, then once per 300 s. Its
restart keeps the airtime account. There is one Gateway and no redundancy.

## ADR-069 — Beacon lattice and Beacon freshness (schedule revision 3)

A replayed Beacon could move a Client's calendar (ERR-103). Frame N is planned at
first + (N − 1) × 15 s, and the number advances also when a frame is
deferred. A Client accepts a Beacon of its session only within 80 ms plus
100 ppm of the gap from the expected time, checked before the signature. The
reference time expires after 1 h. Requests to an unconfirmed session back
off from 1 to 16 periods. Since ADR-111 this holds for DATA. The drift is NOT
MEASURED.

## ADR-071 — Ordered Gateway sessions and a saved Client session floor

Beacons of an older session could draw Requests (ERR-105). The Gateway takes
the next session number from `alora_ses` and saves it before its first
Beacon. A Client saves the highest confirmed number and refuses lower ones,
also after a reset. If the Gateway cannot save, it stays silent. If a Client
cannot save, the number is lost at its next reset. A Client that never
confirmed a session still answers a replayed Beacon.
`--replace` clears the number, so a Gateway of a live generation needs
`--gateway-session-floor`.

## ADR-072 — Credential generation manifests and installer lineage checks

An old image could bring back a revoked Client. Each credential generation
has a `generation.json` with ancestors, revocations, session floor and image
digests, without key material. The installer refuses an unrelated or older
generation and a revoked position unless the operator overrides it. A raw
flash write can still restore old data.

## ADR-073 — Security baseline without irreversible hardware features

A repeating or biased entropy block at start keeps the radio off. Fixed test
vectors cover ECDSA, HMAC, CCM and HKDF, and a fuzz suite covers every
parser. The build platform is fixed to one release URL (ERR-107). At the end
of use the whole flash is erased. No conformity with IEC 62443 is claimed.

## ADR-074 — No irreversible hardware security during research

Secure Boot, flash or NVS encryption, anti-rollback, JTAG disable and secure
download burn eFuses and can lock a board out. The owner decided on
2026-12-10 that no board gets an eFuse write during research, also not a
spare one. Agents do not script, run or propose these steps. Physical access
to a board still exposes its keys.

## ADR-076 — Experiment framework and evaluation protocol

Comparisons after the fact invite selection. One framework fixes reference,
primary metric and stopping rule before a run. Seeds 1 to 999 calibrate, 1000
to 1999 evaluate, 2000 to 2999 validate. Runs grow in tens until the paired
95 % half-width is at most 5 % of the reference mean, or 60 seeds. Networks
that the firmware refuses are not compared. Baselines are named `production`
or `adapted`.
[Reproduction](../research/EXPERIMENTS.md)

## ADR-077 — Continuous integration and release gates

GitHub Actions runs the checks on each pull request, the slow ones at night,
and packages a version tag as a prerelease. Actions are fixed by commit, locked
Python packages and downloaded archives by digest. A failing check is repaired, never skipped. CI
proves nothing about hardware. Branch rules are the owner's.
[CI](CI.md)

## ADR-079 — Unconfirmed Beacon anchors give way to earlier live frames

A stale copy of a Beacon could lock a reset Client out (ERR-119). A reference
time that no Grant confirmed gives way to a newer Beacon of the same session
that starts earlier than predicted, by more than the tolerance.
The Client sends no Request in that frame and joins one period later. A
confirmed reference stays strict. With wire v8 the ACK of the first DATA
confirms the reference, and the Client sends no DATA in that frame.

## ADR-082 — Suppress SDK core dumps with linker wrappers

The prebuilt SDK writes stacks to plaintext flash after a crash (ERR-108).
The linker replaces its two core dump functions with empty ones and fails if
the dump code is linked. Diagnosis uses the reset reason and the serial log.
A crash on a board is not tested.

## ADR-083 — Count position turns on completed Beacons

A Beacon that missed its launch used up the turn of its group (ERR-124). The
sweep position, poll count, Request hold and trial age advance only when the
Beacon was sent.

## ADR-084 — Apply reviewed profile limits and settle transmit charges

The rolling airtime check is made at packet start. The pending packet is
reserved outside the window's history and charged at completion. A packet that expires before SET_TX
is not charged. The FHSS and EU 868 profiles are at revision 2. The radio stays
off with both: the frame uses one channel, not 50, and the board starts at
902 MHz.

## ADR-086 — Bind new credential generations to their network profile

A board could run RF settings of another generation. `AL08` credentials and
manifest format 2 bind frequency, power, payload ceiling and profile. A
mismatch keeps the radio off. `AL07` still loads with a warning.

## ADR-087 — Require main-commit evidence before release packaging

A tag could be packaged on old results. The release workflow requires a
successful main CI and nightly run for the exact commit. It publishes only a
prerelease.

## ADR-092 — Score measured duty from the RF envelope

Digital edges do not show when the PA transmits (ERR-141). Measured duty
needs edges of the detected RF signal on the same clock. SET_TX and TX_DONE
edges alone qualify only for schedule timing. ERR-139 stays open until B10.

## ADR-094 — Admit the maximum software TX charge before touching the radio

A late charge could break the airtime limit after admission (ERR-139,
ERR-145). Each transmission reserves its nominal airtime plus the 2 s TX
timeout before the radio is touched. Success reduces the charge to the
interval from the start call to standby, a software time and not the RF
duration. An uncertain start, a timeout or a failed end keeps the
maximum, also after a radio restart. A failure before SET_TX refunds it.

## ADR-095 — Keep scheduled SET_TX dispatch outside RadioLib's BUSY wait

RadioLib could wait on BUSY and send after the slot (ERR-146). For a slotted
SET_TX the driver prepares the RF switch, checks BUSY and the deadline, then
writes the command without RadioLib's combined wait. SPI and PA timing are
NOT MEASURED.

## ADR-096 — Advance the durable and RAM queue heads together

A failed removal let the queue run ahead of its store (ERR-147). The durable
head is removed before the RAM copy. After a failure the queue holds the next
sample and tries again once per period. A restart can send the same record
again with the same identity.

## ADR-097 — Refuse ambiguous preflash replacement

The installer could overwrite data that it did not understand (ERR-149). It
refuses unknown data and invalid entries, a lower session number for the same
identity and signing key, and a change of identity without explicit
permission. A dry run makes the same checks. Every byte is compared after the write.

## ADR-103 — Accept both durable backlog count conventions

A smaller capacity could hide stored records (ERR-156). Startup reads one
record more than the capacity and refuses a larger backlog. A store may
return the copied count or the total.

## ADR-105 — Keep delivery records in a dedicated flash partition

The Client FIFO has its own 256 KiB partition `alora_fifo` at 0x680000. One
sector holds one complete snapshot with a checksum, and its commit marker is
written last. The store is bound to network, IDs and generation. Managed
delivery is on by default, and peers with another delivery mode refuse each
other. A mode change sends all stored records first. The Gateway filter is in
RAM; durable suppression belongs to the application.

## ADR-106 — Describe the selector by its poll evidence and hand over the managed delivery path

The research title is Adaptive TDMA Group Selection from Poll Outcomes in
Airtime-Constrained Single-Radio LoRa. An application that must store a sample
before the ACK needs its own durable sink, and a record ID that stays unique
across the 16-bit sequence wrap. The Gateway
accepts only the three defined positive sink results.

Since ADR-112 the title and the selector text above no longer apply. The current
title is that of the [report](../research/README.md). The rules on the sink stay.

## ADR-107 — Time-bounded OSV exceptions and weekly Python lock refresh

An advisory without a fixed release failed the check (ERR-162). An exception names
one advisory, package and version, has a reason and ends within 30 days. A
stale or expired exception fails the check. The locks are refreshed weekly
through a reviewed pull request. [CI](CI.md)

## ADR-108 — One notation and one drawing style for the documents

Symbols had several meanings (ERR-163). Each symbol has one meaning in all
pages and listings. Formulas use the forms that GitHub draws. Figures are
drawn by code in one style, with values from the model or a named source.
Records keep the notation they were written with. The checker tests the syntax,
a reader the meaning.

## ADR-109 — Record the Gateway band filter declaration

The owner decided on 2026-12-26 that the `band_filter` declaration of a
Gateway no longer stops transmission. The record keeps the bit and
`RF_PROFILE` shows it. The requirement stands: Kepmen Kominfo 05/2024 asks a
920 to 923 MHz Gateway for a filter with more than 50 dB rejection at 915 and
925 MHz. A site without it does not meet that clause.

## ADR-110 — Name the two modes and keep only current text in the tree

Old rules and results stood beside the current ones in 700 KB of records, and
an agent could take an old rule for the present one. The documents name
Adaptive-LoRa (Freshness Mode) and Adaptive-LoRa (Rotation Mode); the tokens
`FRESHNESS` and `ROTATION` stay in code, serial output and data. A replaced
decision, a closed error and an old iteration keep one row, and their full
text stays in Git at the commit that the page names. A log stays while a
page, claim or test uses it. Recorded results are never rewritten.

The second pass of iteration 088 extends this. Decisions that hold are
condensed to context, decision and consequence. The records and
[ASSURANCE](ASSURANCE.md) exist in English only. ASSURANCE holds the status
that was in PROGRESS, the agent guide holds the open work in
[STATE](../agents/STATE.md), and the research report holds the results and
the comparison of the modes. Five evidence classes, `ANALYTICAL`, `MODEL`,
`HOST_SM`, `BENCH` and `FIELD`, replace those of ADR-062. The consistency
check finds pages by itself instead of from a list. No firmware change.

Since ADR-112 the two modes are Adaptive Mode and Rotation Mode. `FRESHNESS` names
only the wire-v7 baseline of the model.

## ADR-111 — Wire v8: a frame of one Beacon and one DATA packet for each slot

Wire v7 needed a Beacon, Requests, a Grant and four acknowledgment packets
for at most three Clients. The planned studies of iteration 088 showed that this
control airtime, and not the selection, set the age of the data (H19, H29).

Wire v8 has two packet types. The signed Beacon carries the slot table with SF
and payload ceiling, one acknowledgment bit for each slot of an earlier frame,
and echoes of the DATA tag for Clients whose boot is not confirmed. DATA is
encrypted with a key of its Client, session and boot number and carries one byte
that announces the next sample. A lost record gets a slot in a later frame. The
schedule revision is 5. Boards of wire v7 and v8 do not understand each other.

An independent review rejected the first draft. It had random boot numbers,
which can repeat, and an acknowledgment that could be read against another slot
table. The boot number is now a stored counter, and a Client checks the
acknowledgment against its last transmission. Accepted price: a Client sends its first DATA of a boot
without proof that a live Gateway is present. Growing pauses limit it.

No firmware code calls wire v7. Its packet format, group selection and SF rule
stay in the source as the baseline that the experiment engine compiles, because the
recorded study plans name these files. The consistency check refuses a firmware
file that includes them. [Protocol](SCHEDULED_LINK.md) ·
[Threat model](THREAT_MODEL.md)

## ADR-112 — Adaptive Mode replaces Freshness Mode and becomes the default

Freshness Mode learned demand from silence, which can also mean a lost packet. In
iteration 088 Clients that stayed off made the data of the others older. Adaptive
Mode uses the announced sample time, a learned rate where none is announced,
rarer probes of silent Clients, and fills free slots with the Clients that waited
longest. Every Client gets a slot within $`2W`$ sent frames, where $`W`$ is one
pass with all slots at SF10. Under a transmit-time limit the Beacons are spaced
evenly (ERR-170). Adaptive Mode is the default build. Rotation Mode stays as the
build `heltec_rotation` on the same wire, as a baseline and a fallback.

Candidates that were tried in iteration 089 and dropped: longer frames of 30 or
45 s, an empty answer of Clients without a sample, and a filter for silent Clients
on wire v7. The title and the selector text of ADR-106 describe wire v7
and no longer apply. Its rule on a durable sink stays. [Rule and bound](../research/README.md#5-adaptive-schedule)

## ADR-113 — The SF follows the DATA SNR with thresholds corrected by losses

The rule of wire v7 used the SNR of the Request and raised the SF after failures.
Without a Request the Gateway has the SNR of DATA only, and its assumed
thresholds can be wrong on real boards. The new rule corrects them by losses
that a later packet of the same boot proves. It accepts more losses in a full
frame than in a frame with free slots, because there a higher SF takes a slot
from another Client. Runs of more than two losses count as an outage. The
parameters were set on development seeds. The build options for the EWMA and
Kalman rules of wire v7 are removed.

### 2026-12-27 amendment to ADR-111 through ADR-113

The third study compares both wire-v7 modes. Fixed TDMA uses its configured
calendar between sync Beacons while its time reference is valid. Airtime-limited
Clients pause after a missed expected sync. A Beacon-gated control measures
the effect of requiring a Beacon for every DATA frame.

The SF bias now ranges from −4 to +8 dB. A development drop test and four
study cells on test seeds determined the floor. A saturated next-report hint
(255) uses the learned rate because it gives a lower bound on the wait.

[Third plan](../../tools/v8_study.py) · [MODEL report](../../logs/test/iteration-089-wire-v8-v3-report.txt).

### 2026-12-27 amendment to ADR-113 after the second review

The correction counts at most two unanswered due polls when DATA follows
from the same boot, including when the run is longer. The bias stays between
−4 and +8 dB. The fourth study uses this rule. The third study used the
earlier rule. [ERR-197](ERROR_LOG.md).

### 2026-12-27 amendment to ADR-112 and ADR-113 after the fourth study

The fourth study uses corrected ALOHA and fixed TDMA baselines and the SF rule
of the second review. Adaptive Mode stays the default. It is younger than both
wire-v7 modes in all 26 scenarios. It is not the youngest design everywhere:
fixed TDMA is younger at 1 %, and ALOHA is younger with drifting links. The
correction of the thresholds stays because the thresholds of real boards are
NOT MEASURED. With exact thresholds it costs up to 10.2 % in age.

[Plan](../../tools/v8_study.py) · [MODEL report](../../logs/test/iteration-089-wire-v8-v4-report.txt).

### 2026-12-27 amendment to ADR-112 after the fifth study

The fifth study gives fixed TDMA and ALOHA their best setting for each scenario (ERR-215).
Adaptive Mode stays the default, because it confirms each record that arrives, needs no known links and
is never older than Rotation Mode, the only other mode of the firmware on wire v8, with
the age of the plan. Without a transmit-time limit it is younger than
both in 19 of 20 scenarios. With drifting links there is no proven advantage. At 1 % fixed
TDMA is younger in all six scenarios and ALOHA in four. So ALOHA with drifting links, named
in the amendment above, is no longer the only case where ALOHA is younger. With exact thresholds the
correction costs up to 10.3 % in age.

[Plan](../../tools/v8_study.py) · [MODEL report](../../logs/test/iteration-089-wire-v8-v5-report.txt).

## ADR-114 — Wire v9: one Beacon gives the slots of a span of frames

At a limit of 1 % wire v8 sent a Beacon every five to seven frames, and the frames between them
stayed empty. The fifth study showed the price: a fixed calendar had the younger data in all six scenarios.

A frame now has 7.5 s, and one Beacon holds the slots of a span of frames. The Gateway
chooses the length for each Beacon, the shortest that its limit pays for and that has a slot for each known
sample. The table has up to 64 entries. The first design had spans of up to 16 frames and one slot for each entry. [ADR-118](#adr-118--an-entry-of-the-table-can-repeat)
changed both before a release and has the present rule for the length. The Beacon acknowledges the whole span before. The end of each frame is
open to Clients without a slot. Its last two slots are reserved, so a Client that missed
the Beacon can use them without knowing the table. The schedule revision is 6. Boards of wire v8 and v9 do not
understand each other.

The slots of a frame are placed with a guard of 48 ms for the clocks, because a Client can count from a
Beacon that is 240 s old. The drift of real boards is NOT MEASURED. If it is larger than 100 ppm, the guard has to grow.

Tried on development seeds and dropped: a second, blind copy of DATA in free places (0.1 to 0.4 % younger), a
part of the airtime of a Client kept for new records (no gain), open slots at SF7 or SF8, or before a later slot of the
same Client, or for the newest record only, reserved slots at SF10 (8 % younger with drifting links, up to 8 % older with
random reports), a frame of 5 s (older with 128 Clients and a queue), a Beacon in every frame without a limit (no gain),
and a wait of 5 or 8 Beacons instead of 16 before a Client comes first (older by up to 0.8 %).

The model keeps wire v8 as a reference. [Protocol](SCHEDULED_LINK.md) · [Rule](../research/README.md#5-adaptive-schedule) ·
[Analysis](../research/README.md#6-analysis)

## ADR-115 — The airtime account is a token bucket that starts empty

The rolling account charged the full limit at each start, so a board stayed silent for one hour after each reset. It
also needed 65 counters. For windows longer than one minute the account now earns airtime at a constant rate and holds
at most the longest packet plus the watchdog reserve. The limit holds in every window for any number of resets
([proof](../research/README.md#airtime-account)). After a reset a Client can send after 233 to 311 s at 1 %. The price is a
long-run share of 0.91 to 0.92 % instead of up to 1 %.

The method is known, and the report claims nothing for it. Short dwell windows keep the rolling account, because
the packet reserve can be larger than their limit. Older firmware left no record of its transmissions, so an
updated board needs one silent window once ([steps](RF_PROFILES.md#airtime-accounting)).

## ADR-116 — A Client sends its newest record first

Wire v8 sent the oldest record first. After an outage or in an overloaded network
the Gateway then got old data while new data waited. The Client now sends the newest record, then the oldest
that is not on its way. Each attempt has its own acknowledgment. The duplicate filter of the Gateway covers 64 record numbers
and accepts an older record without moving its window. An application that needs the order has to sort by the
record number or by its own measurement ID.

## ADR-117 — Repairs after the firmware ran against the model

The [virtual bench](../../test/test_virtual_bench/test_main.cpp) runs the complete firmware of a Gateway and
several Clients, each with its own clock. [`compare_bench_model.py`](../../tools/compare_bench_model.py) runs the same
scenario in the engine of the study. At first the firmware was up to 2.6 times older with lost Beacons and the
flash queue. After these changes the ages agree within 0.6 % in eight
of eleven scenarios with 8 to 128 Clients. The other three have lost Beacons and differ by 2 to 3 %. [Ages](../../logs/test/iteration-090-bench-model.csv)

- **Queue.** A record leaves flash as soon as it is acknowledged, together with all others and in one write. Before, only the
  oldest could leave, and delivered records behind it kept their places until new samples were refused. The filter of the Gateway
  has four windows of 64 numbers for each Client, because after an outage the newest number is far ahead of the records that
  waited. A new boot, a jump of 64 or more, or a number that would push an accepted one out (ERR-234) takes the window that was used
  longest ago. Without the flash queue a Client keeps one record, and a new sample replaces it.
- **Radio restart.** After three missing Beacons a Client restarts its radio once. The clock runs on, so the time
  reference and the confirmed session now stay. They go only if the Client refused a Beacon of the session, newer than the last one that
  it accepted, which is the sign of a wrong reference. A Beacon that it accepted before is not newer, so its replay cannot end the session. Since iteration 092 the
  signature is checked first (ERR-241). The late replay of a signed Beacon that the Client missed still can.
- **First contact.** A Beacon carries up to six echoes in both programs. Table slots and open slots have separate waiting
  times, because one shared time kept 1 of 128 Clients without a session on a channel without loss.
- **Beacon.** One that never went on air comes again in the next frame, not after a whole span.
- **SF rule.** Answers lower the thresholds by at most 1 dB, before 4 dB. In a span longer than two frames a loss counts 0.45 dB.
  In MODEL on development seeds this gives 5 % younger data on average and 13 to 17 % with 128 Clients at 0.5 to 0.7 %. It
  also holds with thresholds that are wrong by 3 dB in either direction.

Tried on development seeds and dropped: no count of a loss without an announced sample (20 % older in one
scenario with a threshold error of −3 dB), a lower bound of 0 dB (older with an error of +3 dB), smaller and equal steps for loss and answer, and a
faster step only when the table is not full.

## ADR-118 — An entry of the table can repeat

At a limit of 0.5 to 0.7 % one Beacon paid for too few slots. With 128 Clients the data were 1.2 to 1.55 times as old as
with a fixed calendar that knows all links and periods. The entry of a Client costs 9 bits of the Beacon each time, although the Gateway
knows when its next samples come.

- **Repeat.** An entry can now give a slot in every k-th frame until the span ends. The Gateway takes k from the learned period.
  One bit in the Beacon says whether the table has such entries, so a table without them is as short as before.
- **Span.** It has up to 32 frames and 128 table slots. More than 16 frames help only below 1 %.
- **Choice.** The Gateway first builds tables without repeats. The search ends at the first span that serves every known sample. Up to 8 frames, one minute, this table is
  taken (ERR-232). If no span serves all, the Gateway also builds tables with repeats, and one of at most 8 frames that serves all is
  taken. In all other cases it takes the table with the most slots for known samples per squared time G to the next Beacon. The wait for a slot
  grows with G/S, and what goes wrong costs time in proportion to G.
- **Attempts.** A Client sends each record at most once between two Beacons that it hears. Two older caps are gone: one attempt
  after a missed Beacon, and one open slot for each span with announced samples. They made the data up to 6 % older.
- **Fairness.** A Client that waited more than 16 Beacons gets one slot without a repeat. So the bound on the wait still has a proof.

*Limit of the choice.* When all links are near the edge of the Beacon at SF9, the rule for up to 8 frames gives older data than the plain
comparison: 7 to 11 % with a mean SNR of −10.5 dB and 17 to 28 % with −11.5 dB, for 30 or 32 Clients, one sample each minute and no limit
(`MODEL`, 3 h, seeds 1 to 10, with and without a queue). At −7.5 dB the two are equal within 0.1 %. The likely cause is that a lost Beacon costs more in a longer span. The rule stays, because it helps with mixed links
(ERR-232), and no cell of the study has only weak links.

In MODEL on development seeds, repeats give 6 to 13 % younger data at 0.5 % with 64 and 128 Clients and at 0.7 % with 128, and no change elsewhere.

Tried on development seeds and dropped: repeats without a known period, repeats for older records, a common step for all repeats, repeats in every
long span (a loss then costs up to 240 s), a bonus for complete tables, other powers than the square, room in the choice for Clients that
announce nothing, a second copy of a record after a missed Beacon (up to 9 % older), no wait for a second Beacon after a start (at most 0.5 %
younger), and the reserved slots after a span of two frames (3 % older with weak links).

The baseline of the study is stronger now as well, after a review. The calendar gives slots by the report period and keeps sending after a missed sync.

## ADR-119 — Five variants of the schedule are not adopted

After the confirming run of wire v9 we looked for a rule that repairs its weak cells. The condition was set before the last builds: no cell of the periodic plane gets
older by more than 0.5 %. All values are exploratory `MODEL` ratios to the present rule: seeds 11 to 20 for slots with a lifetime, whose settings were chosen on seeds 1 to 10, and seeds 1 to 20 for the others.

| Variant | Helps | Costs | Decision |
|---|---|---|---|
| Slots with a lifetime. A grant stays valid over many Beacons, for up to 960 s after the last one | 0.89 with 128 Clients at 0.5 %, 0.93 to 0.97 with lost Beacons at 0.7 % and below | Worse by more than 0.5 % in 12 of 21 cells of the plane, up to 1.21 with spread periods or drift | No |
| Beacon at SF10 for weak Clients, one in four at most | 0.82 with drifting links | Up to 1.29 with 128 Clients at 0.5 % | No |
| Part of the open slots at SF7, fixed or sized by the learned rates | 0.99 and 0.98 with random samples | None above 0.2 % in the plane, but a new Beacon field | No, the gain is too small for a new wire version |
| No poll of a Client with random samples until 0.7 samples are expected | 0.99 with random samples | None in the plane | Open. Small, and it needs no change of the wire |

With random samples and with drifting links the calendar stays younger with each of them. If announced samples cost no table bits, while acknowledgments and slot times stay, the gain in the periodic cells tested at 1 % or more was at most about 1 %
(seeds 1 to 6), and the calendar with known sampling times stayed younger.

The two leads that are left for a new study: a Beacon that weak Clients can hear without a cost for the others, and a loss correction of the SF rule that stops when
the measured SNR has margin ([Section 9](../research/README.md#where-the-result-ends)). Tables: [drift and random samples](../../logs/test/iteration-092-drift-and-random-samples.md),
[slots with a lifetime](../../logs/test/iteration-092-slot-lifetime.md).

Correction, 2026-12-29: the estimate of at most about 1 % changed two things, not one. The slots for announced samples cost no table bits, and they also stayed
valid for 960 s without a Beacon.

## ADR-120 — Wire v10: a compact list, a rescue slot and weighed losses

2026-12-29. Accepted. The firmware runs in host tests, and the confirming run of plan 7 is done (`MODEL`). No board has run it.

**Problem.** The schedule of wire v9 lost to a calendar when all Clients report every minute, with lost DATA or interference, with random samples and in the mean with drifting links ([ADR-119](#adr-119--five-variants-of-the-schedule-are-not-adopted), iteration 092).

**Decision.** Wire version 10, schedule revision 7, with five parts. One setting holds for all cells.

| Part | Change | On the wire | Alone, seeds 11 to 20 (`MODEL`) |
|---|---|---|---|
| Compact list | One bit for each registry place names the members. They get a common period and a first frame, or take turns. The clock guard of a table slot grows with its distance from the Beacon. | List fields, up to 216 table slots | 0.495 with 128 Clients at 60 s and 1 % |
| SF rule | A loss at a high SNR margin raises the SF correction less. Two due misses in a row still raise the SF of the next slot | None | 0.93 with 10 % of the DATA lost at 1 % |
| Dead span | When three announced samples stayed away and no table slot was answered, take back the misses, at most two spans in a row. One miss for each Client and Beacon. | None | 0.88 to 0.96 with interference, no capture (1, 2 % and no limit) |
| Random samples | A repeating entry for the faster Clients, room in the open part for the slower ones, loss and rate from expected samples | None | 0.845 to 0.991 |
| Rescue slot | SF10 in each 7th frame, in place of the two reserved SF9 slots, 480 to 2,400 s after the last Beacon | New meaning of a slot | 0.698 with drifting links |

**Result.** The rule was developed on seeds 1 to 20 and confirmed on 9900 to 9939, commit `2f65e7a`, 45,040 runs. All 33 tests are supported. Over the 123 cells it is younger than the dense calendar in 73, older in 40 and open in 10, against wire v9 117, 2 and 4, against ALOHA 115, 2 and 6.
The ratio to wire v9 is 0.988 [0.987, 0.989] in the plane and 0.752 [0.749, 0.756] with half or all Clients at 60 s, at most 1.010 in one cell. [Results](../research/README.md#9-results) · [development](../../logs/test/iteration-093-development.md)

**Repairs after the audit, before the confirming run.** The constants stay. The column of the single parts above is from before these repairs.

| Point | Decision |
|---|---|
| Turns could pass a Client that waited more than 16 Beacons, without end | It gets an entry and is no member. A table with turns that leaves one out is refused. Seeds 1 to 6: mean 1.000 in the plane, 1.004 [0.995, 1.013] in `128-1-half60` |
| At 0.5 % the list was never sent, because it was not tried with a pause | One attempt with 32 frames and a pause. Seeds 1 to 4: 0.536 in `128-05-all60`, 0.663 in `128-05-half60`, others 0.996 to 1.001 |
| Entries beside a list | At most 62, the codes 65 to 127 of the entry count |
| Clock of the rescue slot | One difference of at most 100 ppm between Client and Gateway, in either direction. The Client starts by its own clock, and the Gateway receives in the whole room |
| Rescue packet more than 31 frames after the Beacon | Delivered, not acknowledged. No new format |
| Least distance of turns | In the period field of the list, no extra bits |
| Limit of two spans taken back | It counts the spans that were taken back. Before, one late DATA cleared the count |
| Rescue slot of a Client whose boot is not confirmed | One signed Beacon is enough, after the pause of its session. Who can record one Beacon can record two. A review found no repeated nonce and no blocked session, and a stricter rule would lose most of the gain. [TH8](THREAT_MODEL.md#threats-and-controls) |
| Time of the search | If a selection takes longer than 400 ms, the next 32 tables have no list. Not in the model |
| Slot numbers | Table 0 to 215, open 216 to 245, reserved 246 and 247, rescue 246 at SF10 |

**Not adopted.** Ratios are to the rule of wire v9 unless the line says otherwise.

| Variant | Result | Reason |
|---|---|---|
| List of first frames only | 0.717 with 128 Clients at 60 s, 0.495 with turns too | Too many bits for each member |
| Turns whenever they have the higher value | Older in the plane, 0.561 to 0.585 at 128 Clients, 1 % (age, one seed) | Turns are blind |
| One reserved open slot in spans with turns | 0.518 against 0.495 | No gain |
| No SF correction at all | 0.83 with interference, 1.58 with thresholds 3 dB higher | Cannot repair wrong thresholds |
| Losses ignored above a fixed margin | Not built | A link at SF8 to SF10 has mostly less than 2.5 dB of margin |
| Share of random loss learned over all Clients | 3 to 5 % better with thresholds 1.5 dB higher, 0.3 % worse in the plane | Not worth a state |
| Spans of at most 8 frames against lost Beacons | 1.13 and 1.22 with 64 and 128 Clients | The limit pays for airtime, not for spans |
| Beacon loss inside the value of a span | 0.997 to 1.007 | No gain, also with the true loss rate |
| Early Beacon after a dead span | 1.2 % younger with interference without capture, 0 % with 6 dB capture | The limit set before the run was 2 %. The first gain of about 12 % came mostly from the undo and from a model that dropped the old table of Clients that missed the early Beacon. It also had no proven bound on the wait. |
| Listening before the Beacon | 2 to 3 % more with interference at 1 % | Helps only if the Gateway hears the bursts that hit the Clients. Needs a board test. |
| Steady slots with the old loss evidence | Worse in 6 of 7 cells with random samples | The SF stayed at SF9 or SF10 |
| Later polls of Clients with random samples | 0.9125 against 0.913 | No effect beside steady slots |
| Rescue slot for each Client that missed a Beacon | 0.80 to 0.98 with drift, 1.114 with 10 % of Beacons lost | Costs the others too much |
| Rescue slot also for weak Clients that hear the Beacon | 1.27 to 1.29 | Collisions |
| Rescue slot at SF9 | 0.945 against 0.715 in six cells | SF10 is needed |
| Rescue slot only for confirmed boots | 0.903 against 0.715 in six cells | Most of the gain comes from the others |
| Repeats of a record in the rescue slot, or a random wait | 0.715 against 0.699, and 0.711 to 0.715 | No gain |
| Bit in the Beacon that opens the rescue slot | Drift the same, 1.010 to 1.015 against 1.017 with interference | Not worth a field |
| Time packet at SF10 on request | 0.828 against 0.810 | No gain |

**Consequences.**

- All boards of a network change together. The PHY, the packet limit, the NVS layout and the credentials stay. The label of the DATA key is `Adaptive-LoRa/v10/data`, and the log events are `V10_*`. All boards use the same scheduling mode.
- The bound on the wait is proved again for the new tables: 31 sent Beacons at 1 % and 73 without a limit, 21 and 35 if no span is taken back ([Proposition 3](../research/README.md#bound-on-the-wait)). (Corrected on 31 December 2026: at 1 % these values hold only while no waiting Client is blocked after rescue DATA. With blocked Clients they are 67 and 33, for completed Beacon calendars and without a wrap of the 16-bit count of Beacons, [ERR-309](ERROR_LOG.md#err-309---the-bound-on-the-wait-left-out-data-in-rescue-slots). "No span is taken back" must read "no slot is taken back", [ERR-310](ERROR_LOG.md#err-310---the-bound-on-the-wait-left-out-spans-taken-back-in-part).)
- Static RAM grows from 61,288 to 70,616 B, so the limit of CI goes from 61,440 to 71,680 B (`f840f63`). Flash is 491,500 B. The board has 327,680 B.
- The rescue slot has no random choice. Two Clients without a Beacon that both have a new record in every rescue frame lose all these packets. The model counts this.
- The receive window of the rescue slot, the retune to SF10 and the search time on the board are NOT MEASURED.
- With 64 or 128 Clients and at least 1 % (0.7 % for 128) the data are 3 to 9 % younger than with the dense calendar. The calendar stays younger with 16 Clients (1.021), with 128 at 0.5 % (1.063), with all 128 at 60 s (1.40 to 1.63), with random samples (1.011), with weak links or lost Beacons at tight limits (1.043) and with thresholds 3 dB higher (1.085). Drifting links are open, 1.020 [0.976, 1.067]. The calendar also has fewer very old data nearly everywhere.

**Open.** The time of the search on the board.

**2026-12-29 follow-up.** With joint disturbances, Plan 8 finds older data with the schedule. The prespecified age ratio is 1.637 [1.380, 1.941]. The earlier comparison above used the stable periodic mix. [Joint results](../research/README.md#joint-disturbances-plan-8)

## ADR-121 — A Client without a Beacon may send for 4 h

2026-12-29. Accepted for the model, development seeds only. In the firmware since wire v11, with the values of ADR-122. Written by one agent, without a second reader.

**Root.** With joint disturbances the schedule loses because each slot depends on a Beacon that a weak link does not hear for hours ([root cause](../../logs/test/iteration-095-root-cause.md), cause A). The calendar goes on for 1 to 2 h without a sync.
The rescue slot of ADR-120 was meant for this, but it ends after 2,400 s, comes once in 52.5 s, and all Clients without a Beacon use it at the same time.

**Decision in the development round.** Three constants of the rescue slot change. ADR-122 sets the deployed cadence and send chance.

| Constant | ADR-120 | ADR-121 development rule |
|---|---|---|
| Rescue frame | Every 7th | Every 3rd |
| Rescue limit after the last Beacon | 2,400 s | Up to 4 h with a clock estimate |
| Who sends | Each Client without a Beacon for 480 s that has a new record | The same, with a chance of 1 in 8 in each rescue frame |

**Why it does not cost the others.** ADR-119 refused slots that stay valid, because all Clients had them and the table paid for them. Here nothing is taken from the table: the rescue slot uses the room of the two reserved slots, which each frame has already.
Only a Client that heard no Beacon for 480 s may use it. A Client that hears its Beacons does not see the change, except that it finds the two reserved SF9 slots in two of three frames, not in six of seven, after a missed Beacon.

**Earlier engine result (`MODEL`).** The data are 27 % younger than with ADR-120 in the 40 joint scenarios, 0.726 [0.695, 0.767], and 1.001 at most 1.004 in the stable mix of plan 7. Against the calendar 1.574 becomes 1.143 [1.064, 1.227], and 1.182 if the calendar has the same better clock. So it is still older. [Runs](../../logs/test/iteration-095-late-rescue.md)

**Clock.** The room covers 100 ppm for 2,400 s. For 4 h it covers 16 ppm. To send after 2,400 s a Client needs an estimate of its clock error from earlier Beacons and applies that correction. A packet outside the room could hit a slot of another Client.
In the firmware the Client compares two Beacons of one session at least 900 s apart. Each can start 60 ms late, and the crystal may change by 7 ppm since then. The time that it may send follows from the distance of the two Beacons: 3,257 s with 900 s, 4 h from 828 frames (6,210 s) on ([protocol](SCHEDULED_LINK.md#measured-clock)). The correction applies only after the end of the last span, so no table slot moves.
Whether 16 ppm holds after the correction is NOT MEASURED (B3). A study must give the calendar the same clock and tune it with that.

**Earlier entries on the same lines, to check in the firmware.** ERR-241 and ERR-262: the time reference also ends the session at a radio restart. ERR-242: repeats after a Gateway reset. ERR-244: pause of a Client that is not confirmed. ERR-255: airtime reserve at SF10. ERR-270: a radio restart must not cut a Beacon.
TH8: a longer time reference must not make an old Beacon valid again.

**Not adopted.** An owner for each place by ID, a chance that knows the reporting period, a test for weak links by SNR or SF: no gain or a cost for the others ([search](../../logs/test/iteration-095-late-rescue.md#the-search)). A place for each Client announced in the Beacon would remove the collisions (1.165 to 1.042 at best), but it needs a new wire version.

## ADR-122 — The Beacon tells the rule of the rescue slot

2026-12-29. Accepted, in the firmware as wire v11 with schedule revision 8. The owner opened the wire on this day. Model results on development seeds only. Written by one agent, without a second reader.

**Root.** ADR-121 gives every network the same rescue slot. With many silent Clients every 3rd frame is too seldom, and one chance for all is wrong for both few and many senders. A rescue slot in each frame for all networks makes the data 10 % older in `64-1-weak`.

**Decision.** Each Beacon has three bits more. The end of 4 h, the start after 480 s and the clock condition of ADR-121 stay.

| Bits | Meaning | Set by the Gateway |
|---|---|---|
| 1 | The rescue slot comes in each frame, else in every 3rd | On at 10 % or more silent among known Clients, off below 5 % or when no Clients are known |
| 2 | Chance to send in a rescue slot: 1/2, 1/4, 1/8 or 1/16 | The largest of them that lets at most two silent Clients send on average, else 1/16 |

A Client uses the values of the last Beacon that it heard. An old value can cost its own packet and the two reserved slots of one frame. Within one session it stays in the room that each frame reserves. After a Gateway restart a Client using the old grid can overlap new Beacons or slots. See ADR-124.

**Result (`MODEL`).** In 40 joint development cells, v11/v10 mean age is 0.665 [0.609, 0.730] with only the newest sample queued, about 33 % lower. With the default eight-record queue it is 0.936 [0.907, 0.966]. The best half has a ratio of 1.003 [0.983, 1.019], and the share delivered is 0.985 [0.972, 1.000] times v10. The largest age increases with eight records are in P17-L1 (1.148) and P02-L1 (1.117). Across Plan 7 the age ratio is 0.985 [0.972, 0.996]. The 21 stable cells are within 1 % (mean ratio 1.000). With only the newest sample, the ratio to the tuned calendar is 1.132 [1.028, 1.249] overall, 1.322 [1.199, 1.461] below a 1 % Gateway airtime limit, and 0.937 [0.868, 1.009] at 1 % or above. The last interval includes 1. The restart result is in ADR-124. On-air performance is NOT MEASURED. [Wire v11 results](../research/README.md#wire-v11-development-results)

Added on 30 December 2026: the 0.937 at 1 % or above does not hold in unseen networks. Plan 9 gives 1.329 [1.247, 1.416] there with only the newest sample. No decision of this ADR rests on it. [Plan 9](../research/README.md#wire-v11-in-unseen-networks-plan-9)

**Consequences in the firmware.** Boards with wire v10 and v11 refuse each other. A Beacon is 3 bits longer, which is one byte or none.
If the Clients do not hear the Gateway but it hears them, it hears them for up to 4 h. So it restarts its radio later than with v10, because it does that only when it hears nobody. The Clients restart theirs as before.

**Refused.** Places by registry ID, leases, a shorter Beacon and fewer polls of silent Clients gave less or made other Clients older. A calendar as a second mode is 1.08 to 1.77 times as old as v10 in stable cells, and choosing the younger arm in each cell after the runs only reaches 0.996.


2026-12-30, iteration 096. The eight increases from the four-seed default-queue run were not confirmed on 30 development seeds. The largest of the eight is P17-L1, at 1.018 [0.976, 1.061]. In the 24-seed follow-up across all 40 cells, v11 delivers 0.986 [0.976, 0.995] times as many records as v10, about 1.4 % fewer. When `often` is on, the rescue slot takes airtime from the two reserved SF9 slots. At P06-L0 the reserved slots carried 1,815 records per run with v10 and none with v11, while rescue rose from 128 to 773 (six seeds).

No tested choice of `often` met both the age and delivery limits. The best tested load gate gave 0.996 [0.991, 1.001] for delivered share and 0.959 [0.928, 0.989] for age against v10, missing the required means of 1.00 and 0.936. P09-L1 rose to 1.192 [1.111, 1.279] in mean age. A choice per cell with hindsight between always using the v11 rule and disabling `often` would still need age 0.965 to reach delivered share 1.000. These are development runs (`MODEL`). The loss of about 1.4 % of records remains the price of the rescue slot with this queue rule.

## ADR-123 - Count Clients that can use the rescue slot

2026-12-29. Accepted in wire v11. No change to the thresholds or the wire.

Counting boards that have stopped permanently can hold `often` on for hours. Counting periodic Clients with no known due time can do the same while they wait for their next sample. Using SNR history also leaves out Clients for which the Gateway receives no SNR measurements.

Count a Client as known if it answered or sent rescue DATA in the current session within 1,920 frames (4 h). Among known Clients, count one as silent after at least two unanswered polls. It must also have missed at least two expected samples if its due time is known, or four if it reports irregularly. The firmware and model use the same `span_schedule::rescueRule` function. This estimate uses the last answer as the reference for reachability.

The [original acceptance record](../../logs/test/iteration-095-who-counts.md#results) covers the three rule acceptance limits. It uses the earlier engine. See ADR-122 for the final comparison and the default-queue result.

## ADR-124 - Place the new session on the old rescue grid

2026-12-29. In Adaptive Mode, listen at SF10 during the hold before the first Beacon. The first received old rescue packet can move the first Beacon later by less than one frame. Use its measured end and airtime to place its estimated launch one full rescue guard after the reserved rescue slot opens on the new grid. The first damaged packet moves it too: from the end of that packet the new grid leaves room for an old packet of any length, also if only its header was received. A usable packet that comes later corrects this. The hold covers three frames, the longest rescue packet and time to prepare and retune (24.022 s at a 32 B ceiling). The very first session of a Gateway follows no other one and keeps 15.160 s. If airtime delays the first Beacon, resume listening between launch attempts until the grid is found or a Beacon goes out (ERR-276).

The first form waited 15.160 s and added one frame for each damaged packet, up to six. In the host model (`HOST_SM`, 24 seeds, 192 restarts for each case, 20 cases of 1 to 16 blind Clients and four rules) it left the old packets outside the reserved room in 223 of 291 restarts where only damaged ones were heard, now in 0 of 559. Neither half is enough alone. With 16 blind Clients that send with chance 1/2 in every 3rd frame, the old packets lay on Beacons in 13.9 % [8.0, 20.5] of the restarts, now in 0.3 % [0.0, 1.0]. The first Beacon comes 8.9 s later if nobody is blind, and at most 39 s after the restart (before: 67 s) without an airtime limit.

If the hold yields no old packet, the Gateway keeps its original grid. With one or two blind Clients this is the usual case (41 to 87 % of the restarts), and the hold does not change how often they meet Beacons, 12 to 24 % of the restarts. One such Client then hit 3 to 9 % of the Beacons and four hit 19 to 37 %, for up to 4 h. While airtime defers the first Beacon, the Gateway prepares one in each frame and hears nothing for the last 640 ms, so in this extra time it misses 17.7 % of the phases (`HOST_SM`). The initial hold covered all 750 phases in the host check. An old table can also overlap the beginning of the new session. Rotation Mode skips the SF10 listening hold. On-air timing and collision behavior are NOT MEASURED.

2026-12-30, iteration 096. A restarted Gateway also listens at SF10 in the span of its first Beacon, because no Client sends before its second Beacon of a session. An old packet heard there moves the second Beacon later by less than one frame, with the next frame number, so an unconfirmed Client takes it as its new time reference. A packet that already lies clear of the next Beacon moves nothing. Without an old packet every Beacon and table is the same as before. In the host model (`HOST_SM`, 24 seeds, 192 paired restarts for each case, four other Clients, one sample a minute) the restarts with nothing heard fell from 63.5 to 44.8 % with one blind Client and from 46.4 to 17.2 % with two, if the rescue slot comes in each frame, and from 83.9 to 76.0 % and 69.8 to 59.9 % if it comes in every 3rd. The old packets then lay on Beacons 5.2 [2.1, 8.9], 6.8 [3.6, 9.9], 1.0 [0.0, 2.6] and 2.1 [0.5, 4.2] points less often. A move costs each Client one more Beacon: the first record came 1.1 to 4.5 s later in the mean over all these restarts. One blind Client stays the usual case with nothing heard.

2026-12-30, a cost found in the fault runs. A Client that hears the first Beacon and none after the move stays on the grid before the move (ERR-292). The comparison above counted only blind Clients of the old session.

2026-12-30, iteration 097, the same question with all Clients counted (`HOST_SM`, 747 restarts with poor downlinks, 2 to 128 Clients, 16 seeds, no transmit limit). Difference to the present rule in the time to the next record, 95 % interval over the seeds:

| Rule | All Clients | Blind Clients | Not blind |
|---|---|---|---|
| No move | +25.5 s [0.7, 57.2] | +40.4 s | +22.6 s [-0.1, 51.8] |
| A move only before the first Beacon | +1.2 s [-1.0, 3.5] | +3.3 s | +0.8 s [-1.3, 3.1] |
| E: after the first Beacon only if the old packet would lie on a Beacon | +0.5 s [-1.6, 2.7] | +2.9 s [-1.9, 10.5] | +0.1 s [-1.9, 2.4] |

The present rule stays. The move is worth it, and its part after the first Beacon hardly changes the total. A narrower rule had to keep the upper end for blind Clients at 10 s or less, and had to be better for the others with its whole interval. E missed the first limit by 0.5 s and also the second, so it was not taken. ERR-292 is an accepted limit. [Record](../../logs/test/iteration-097-grid-move.md)

2026-12-30, hold decision. Keep the minimum of 24.022 s at a 32 B ceiling. A 15.160 s hold followed by listening during the first span brings the first record 7 to 9 s earlier when no Client is blind. With 16 blind Clients using every third frame, it increases restarts with overlap from 0.5 % to 3.3 %. With one or two blind Clients the four comparisons against the prior v11 rule still have intervals that reach zero. Adding a further 22.5 s to the hold reduced some overlaps at the cost of delaying every restart by 22.5 s (18 seeds). These are `HOST_SM` results. On air: NOT MEASURED.

## ADR-125 - Rescue DATA answers no table poll

2026-12-29. A Client uses rescue DATA because it has gone without a Beacon. A reception shows it can still send. Clearing its table misses gave it slots it could not hear and took room from Clients that could.

Pass the DATA to the application. Keep the last send time, SNR when available, and the sample record and next-sample hint when the application acknowledges it. The rescue frame keeps the Client known for 1,920 frames. Leave the table poll and silence counters as they were. Require an announced sample to be at least 480 s overdue for the missed-announcement radio restart path. The first version of the change gave 36 radio restarts instead of 3 on the host. See ERR-280.

The development comparison used 40 joint cells and 24 paired seeds per cell. The change met four of the five limits used to judge it. At queue depth eight, mean age relative to v10 was 0.947 [0.918, 0.974], above the required maximum of 0.941. Compared with v11 before this change, mean age rose to 1.017 [1.000, 1.033], age for the best half fell to 0.964 [0.936, 0.986], and the share delivered rose to 1.028 [1.009, 1.053]. The change was accepted because Clients that still hear the Beacon come first. This trade is model evidence. On-air performance is NOT MEASURED.

The Client that hears a Beacon again returns later if the table is full. With 40 Clients at 15 s and no transmit limit its first record came 16.5 frames after that Beacon in the mean of 10 seeds, 30.1 at most, instead of 1.0. Its priority rises after 16 Beacons without a poll, and the longest wait goes first, so its poll can come later than that. (Corrected on 30 December 2026. The text said "after 16 Beacons at the latest". In a host probe with 128 Clients a silent one waited 19.) With room in the table, or at a limit of 1 %, the difference was below one frame. [Comparison and ERR-280 decision runs](../../logs/test/iteration-095-wire-v11-comparison.md)

2026-12-30, correction. The Gateway did not keep this in a [dead span](SCHEDULED_LINK.md#dead-span): taking the span back also erased what rescue DATA of the same span had told. Now only the misses of the table go back, and the record, its times, the next sample and the last send time stay ([ERR-294](ERROR_LOG.md#err-294---a-dead-span-erases-what-rescue-data-told)). The comparisons above ran with the fault. In the 40 joint cells its repair shows no change of the mean age (`MODEL`). On air: NOT MEASURED.

## ADR-126 - Give stored records turns

2026-12-30. A full flash queue refuses new samples while eight accepted records wait for ACKs. The built-in sampler keeps the newest refused sample in RAM through `holdSample`. A newer held or queued sample replaces it, and a reset loses it. It uses a record number but is still a refused sample. The first candidate sent it ahead of the store in every slot. It met the five original limits but was refused after a `HOST_SM` check with eight Clients at 10 s, a 1 % limit and every Beacon heard. Deliveries from the store fell from 1,095 to zero in one hour even though combined delivery rose from 1,095 to 1,101 (ERR-289).

In table and open slots, start with the newest eligible sample, whether held or queued. After a held sample, give four DATA to the head of the line while stored records are eligible. When a newest queued record goes ahead of the line, give the line the next DATA. If the newest record cannot go, because it is in flight or larger than the limit, its turn goes to the head of the line and not to the second newest (stated on 2026-12-31, the code was always so). Skip records in flight. When a record's attempt ends without an ACK, put it at the tail. Keep rescue turns apart. In a rescue slot prefer the newest sample. Until 2026-12-31, if a queued record was refused for its size, the next rescue selection from the store started with the line. Since then the record keeps its place, and the Client passes over all stored records too large for the limit (ERR-301). Rescue attempts do not take a turn from the table and open slots.

The line gets at least every second eligible non-rescue DATA while a stored record can be sent. With eight records, each gets an attempt within 16 such DATA when it joins the line, and again within 16 after a lost ACK is resolved. The host regression reached 15 for both. A restart starts with the newest and can add one DATA. The count is not an elapsed-time or delivery guarantee. It does not cover repeated resets that interrupt the turns, Clients using only rescue slots with a new sample each time, or the calendar and ALOHA arms. The calendar may make room for a new record by releasing one already sent. The scheduled queue keeps accepted records until ACK.

Development comparisons (`MODEL`) refused the following forms:

| Form | Limit missed |
|---|---|
| 1, 2 or 3 turns of the line after a held sample | Limit 7. Stored wait ratios 1.726, 1.602 and 1.511 with the separate rescue rule, above 1.50 |
| 4 turns with an earlier turn when a new held sample replaces the previous one | Limit 7. Stored wait ratio 1.662 |
| 5 turns after a held sample | Limit 2. Mean age in P12-L0 was 1.097 [1.054, 1.142] against v10 with the same rule |
| Give the newest queued record a turn after N=3 or N=7 at most | Limits 3, 9 and 10 for both. The best-half upper ends were 1.039 and 1.049. N=3 also missed limit 5 at 1.018 in 16-05 |
| Cap the wait of a newly accepted record at C=1 or C=2 turns with K=4, or at C=1 with K=5 | Limit 7. Stored wait ratios 1.545, 1.514 and 1.519 |

With four turns and one after a queued record, limit 3 is met against v10 with the same queue rule, as instructed before the second candidate existed. Its best-half age ratio in the judged run is 0.966 [0.917, 1.011]. The text of STATE kept its original reference to v10 as in ERR-282. Against that original v10 the ratio is 1.053 [0.959, 1.162], so under that reading limit 3 is missed. It is 1.126 [1.010, 1.301] at Gateway limits of 1 % and above and 1.757 [1.717, 1.798] in P11-L0. The first candidate met limit 3 against both references. Adopt the four-turn rule under the second-candidate instruction. [Decision on the baseline](../agents/STATE.md#scope-of-iteration-096)

Limits 9 and 10 are missed. Against original v11, the ordinary-load age ratio has a geometric mean of 1.237 and reaches 1.448. The 21 stable cells with eight records average 1.064 and reach 1.252 in 128-05. The stable-cell ratios range from 1.00 to 1.02 at Gateway airtime limits of 2 % and above and with no limit. Original v11 stayed young when full by leaving old records in the store. In development runs of 128-05 (seeds 890501 to 890508, `MODEL`), the records still stored at the end had a mean age of 38 report periods and a maximum of 647 in original v11. With the turns these fell to 7 and 179 periods. In one sustained-overload test (`HOST_SM`, seed 1, eight Clients at 10 s, 10 % of Beacons lost), mean age was 6.17 report periods in original v11, 6.97 with turns and no held samples, and 7.28 with both.

Under heavy overload the turn rule can increase repeat offers at the application. An ACK is lost, the record goes to the tail, and newer records can displace its filter window before the retry. These host tests (`HOST_SM`, seeds 890001 to 890004 in each arm) compared pre-turn firmware `4cd018d` with `c4a76ef`. The Gateway limit was 1 % and each of Beacon and DATA loss was 10 %. Use the network, Client ID and measurement ID as the application key.

| Clients, report period, duration per seed | Repeat offers / distinct records before turns | Repeat offers / distinct records with turns |
|---|---:|---:|
| 4, 3 s, 2 h | 4 / 3,445 (0.12 %) | 34 / 3,546 (0.96 %) |
| 4, 1 s, 1.5 h | 44 / 2,605 (1.7 %) | 155 / 2,619 (5.9 %) |
| 16, 5 s, 1.5 h | 0 / 9,871 | 20 / 9,964 (0.2 %) |

In the judged `MODEL` run the final v11 mean age is 0.415 [0.373, 0.465] times original v11 and 0.640 [0.590, 0.701] times v10 with the same rule and 0.397 [0.359, 0.444] times original v10. Delivered share against original v10 is 1.053 [1.031, 1.078]. With the same hold option in the calendar, the mean age ratio is 1.397 [1.210, 1.632], against 1.120 [1.023, 1.227] for the refused candidate. [Rows, intervals and all limits](../../logs/test/iteration-096-default-queue.md). On air: NOT MEASURED. Plan 9 has not run.

Added on 30 December 2026: Plan 9 has run with this rule. In unseen networks the ratio to the calendar is 1.813 [1.742, 1.886], and 0.519 [0.486, 0.554] to v10 with the same rule. [Plan 9](../research/README.md#wire-v11-in-unseen-networks-plan-9)

## ADR-127 - Restart silent radios every 600 s

2026-12-30. Since iteration 094 a silence-driven radio restart keeps the Gateway session and calendar. The previous 3,600 s repeat interval stayed after that change. The Client restarts when it first meets its silence threshold and then every 600 s while silent. When all Clients are marked unreachable, the Gateway restarts after 4,200 s without DATA or when a sample announced since the last DATA is 480 s overdue. It then repeats every 600 s until it hears a Client. The 4,200 s threshold covers the longest 3,600 s report interval plus 600 s. The restart requires no flash write. See ERR-287.

In the virtual bench (`HOST_SM`), with two Clients, 12 seeds and 48 fault phases, the mean and maximum slowest recovery went from 978 and 6,322 s to 532 and 3,322 s. Six phases above 2,400 s fell to one. The paired mean difference was −446 ± 336 s (95 % interval over seeds). With nine Clients, four seeds and 16 phases, the mean fell from 2,583 to 1,043 s, and the count of Clients not back within 2 h fell from nine to zero. In four healthy 24 h runs with one hourly Client, both the old and new settings gave zero radio restarts. With 70 % packet loss, the delivered-record ratio was 0.992 [0.983, 1.002] (four Clients, 16 runs of 12 h).

A 600 s repeat alone left the worst phase at 6,322 s. A retry interval rising from 600 to 3,600 s was refused. After a 7.1 to 7.9 h Gateway outage with four stopped Client receivers, eight runs with a 4,200 s Gateway threshold gave mean and maximum slowest recovery of 872 and 2,050 s with rising intervals, against 393 and 549 s with 600 s fixed. The fixed interval cost 46 restarts of one Client that night, against 10 with the rising interval. A 1,800 s Gateway threshold was also refused. It caused 34 restarts in four healthy 24 h runs with hourly reports. On-air recovery and cost are NOT MEASURED.

## ADR-128 - Let a filled queue empty

2026-12-30. A Client with a limit keeps a rest between two DATA. The planner put its next slot right after its next sample, and gave a slot to older records only where a full rest is free on both sides. If the report period is shorter than two rests, no such frame exists. If it is also a whole number of frames, that never changes, and a queue that filled once stays full (ERR-291).

**Rule.** If the backlog bit of a Client says that another record is ready, and its period in frames, rounded up with a tolerance of 0.1 frame, is below two rests, the planner places its slots one rest apart until the backlog is gone. This holds within one table. The first slot follows the next sample, so it can come later than one rest after the last DATA: 4 frames instead of 3 in one host example at SF7 with a period of 4 frames. The change is in `span_schedule.h` and in the Gateway only. Beacon, wire v11 and schedule revision 8 stay, and a Client needs no new image for it. Both wire arms of the study engine have it as the option `drain`, with 0 as the default, so that the saved studies can be repeated.

**Guard.** The rule stops in a crowded table: one that leaves known samples out and has fewer slots than 80 % of what the samples need. This is the test that already decides about turns. Without the guard, 128 Clients at 30 s had data 1.142 to 1.228 times as old, because a few Clients took slots from the others. With it the ratio was 0.987 to 1.012 (`MODEL`, development seeds). In a crowded table a full queue can therefore stay full.

**Cost.** If the best table is crowded and a Client would drain, the Gateway searches a second time without the rule. With 128 Clients the median time on the host is 1.7 to 2.0 times as long and the longest 2.1 to 2.2 times. The budget is 400 ms, and a slower search costs the lists of the next 32 tables. The time on a board is NOT MEASURED. In some mixed networks near full load the Clients with the longer report period pay: with 96 Clients at 60 and 300 s their data is 1.156 [1.088, 1.227] times as old, and 1.101 [1.059, 1.144] on fresh seeds (`MODEL`, [ERR-293](ERROR_LOG.md#err-293---neighbours-pay-for-the-drain-in-mixed-networks)). The guard compares slots over all Clients and does not see this. Tables without a list have no test for a crowded table, so the rule works there without its guard. With 64 and 128 Clients at 30 to 60 s the age ratio was 0.969 to 1.018 there.

**Evidence.** In 80 of 80 runs of the complete firmware the queue fell to one record or none in each 10 min of an hour after an outage, against 25 of 80 before (`HOST_SM`, 30 s at SF7 and 60 s at SF9, read every 15 s). In 17 of the 40 runs at SF7 no reading was zero. These runs have one Client. In a network of 16 Clients 0 of 128 stayed above one record through a full window at 30 s and SF7, and 2 of 128 at 60 s and SF9 ([iteration 098](../../logs/test/iteration-098-step.md)). The joint cells changed by 0.994 [0.985, 1.001] in age, which holds 1 (`MODEL`). The claim is that the queue falls to one record or none again, nothing about the age. [Record](../../logs/test/iteration-097-drain.md)

**Refused.** The same rule as an improvement of the age: it missed two limits on development seeds. One more turn for a held sample in each four turns of the line, together with this rule: the wait of stored records was 1.609 times that of iteration 095, above the limit of 1.50. A guard that drains only if no other Client gets its slot later: it removed the loss of the neighbours, but missed one limit by 0.0002 (1.0302, 16 Clients at 60 s), and 96 and 128 Clients in mixed networks would almost never drain. The rule without the shorter step in tables with repeats or a list (iteration 098): no loss of the neighbours, but in a network of 16 Clients the queues did not empty ([record](../../logs/test/iteration-098-step.md)). [Limits and results](../agents/STATE.md#scope-of-iteration-097)

## ADR-129 - One Beacon SF for the network, set at installation

2026-12-31. **Refused.** Installing SF9 or SF10 by network improved the mean data age to 0.843 [0.826, 0.862] of stock v11 on 11 development seeds in set 1 (`MODEL`). With the one-turn queue and the 24 h frame-weighted installation rule, the same ratio was 0.752 [0.736, 0.769].

The combined candidate missed limit 7. In the 24-Client `HOST_SM` test with both parts active, every Client returned in all 48 pairs. After Gateway restart, time to the first delivered record was 1.313 [1.266, 1.362] of stock, above the upper limit of 1.15. After a 10 min Beacon outage it was 0.894 [0.816, 0.980]. The fixture holds the share of heard Beacons at about 30% at both SFs, so it does not credit SF10 with better reception. Installation SF alone did not run in this fixture. No judgement seeds were used. Wire v11 uses SF9. [Record](../../logs/test/iteration-099-candidate.md)

## ADR-130 - Newest sample and stored records take turns one by one

2026-12-31. **Refused.** The one-turn queue alone gave an age ratio of 0.917 [0.902, 0.931] against stock v11 across 20 joint development cells (`MODEL`). The upper end had to be below 0.90. With the installation Beacon SF of ADR-129, the ratio was 0.752 [0.736, 0.769], but the combination missed the restart limit recorded there.

The firmware keeps the four stored-record turns after a held sample. The one-turn option remains for reproducing the study ([record](../../logs/test/iteration-099-candidate.md)). ERR-298, ERR-301 and ERR-302 are separate repairs.

## ADR-131 - Four faults of the frozen schedule are repaired

2026-12-31, by order of the owner. The rule of wire v11 stays frozen. ERR-295, ERR-299, ERR-300 and ERR-307 are places where the code broke that rule, so they are repaired without a switch in the shared headers and in the payload queue. The packet formats, the schedule revision, the NVS schema and the parameters stay.

- **ERR-299 changes one sentence of the documented rule.** The link page said that a backlog can make the learned rate too high for a time. The Gateway now averages the interval, not the rate, when an interval would raise the rate. The price is a slower true rise: 8 records against 5 if the period halves, 11 against 7 at a quarter and 15 against 7 at a tenth.
- **One network pays for it.** In the joint network N07 the delivered share falls by 1.14 [0.53, 1.75] points of 32.7 %, by 0.95 with ERR-299 alone. The limit for the share was written before the runs without saying whether it is for the mean or for each network. The reading as a mean, which the repairs meet with -0.10 points, was chosen after this result.
- **Holding a sample costs more against skipping it, because of ERR-295.** With eight Clients far over capacity the ratio of the ages rises from 1.064 [1.025, 1.105] to 1.127 [1.091, 1.164] (24 seeds, `HOST_SM`), so holding costs 13 % age where it cost 6 %. Both ages fall, held 0.941 [0.922, 0.961] and skipped 0.889 [0.864, 0.913]. Two tests had a limit for this ratio on one seed, and 12 of the 24 seeds were over the limit of the bench before the repair. Their new limits use four seeds and were set after the result. They fail when the fault that they are for is put back.
- **ERR-293 is accepted as a price.** The form that spares the neighbours gives up most of the drain.
- **Old and new images work together.** The Gateway alone computes the rate, the losses and the table, and sends the table. The Client alone chooses its record. A Gateway with the old image keeps ERR-295, 299 and 307, and a Client with the old image keeps ERR-300. This follows from the source, and no run mixed two images.
- **Plan 9 stays the study of the rule before these repairs.** The runs after them use its cells and seeds again. They are a regression and no new verdict. [Record](../../logs/test/iteration-102-repairs.md)

## ADR-132 - Static TDMA comparison image

2027-01-02. Build `heltec_static_tdma` for on-air comparison tests with the
Plan 9 baseline only. Deployment uses the established modes. Both roles
compile the same cyclic plan. The Gateway sends a signed wire v11 Beacon as
a Sync and receives DATA at the planned SF. A verified Sync permits a Client
to send during the plan hold. The Gateway sends no acknowledgment, so the
Client cannot know which records arrived. The session is never confirmed,
which gives the Client weaker protection against an old Beacon than
Adaptive Mode.

Wire v11, schedule revision 8 and role record schema 3 stay in use. A plan
allows at most one DATA slot per Client per frame. The Client uses a
volatile queue with a bounded repeat count. The model reserves airtime for
the next periodic sample, while firmware admits each attempt using the
plan spacing and radio airtime account. After a restart, the Gateway
starts the new session after its initial airtime gap, as in Rotation Mode.
Clients still sending on the old grid can interfere with the new grid until
they receive a Sync for the new session or their previous hold expires.
[Build and provision the comparison image](CONFIGURATION.md#build-static-tdma-for-a-comparison).
