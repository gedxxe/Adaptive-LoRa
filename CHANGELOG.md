# Changelog

Changes that a user of the firmware, the tools or the documents sees. The
[build memory](docs/en/BUILD_MEMORY.md) holds the evidence.

## Unreleased

The firmware reports `0.4.0-alpha.1` with wire v11, schedule revision 8 and role record schema 3. **Flash all boards in a network together.** Wire v7 through v11 are mutually incompatible across versions. Credentials stay valid, but an older role record needs a regional profile before it can transmit. If a board transmitted under a duty-cycle limit with older firmware, keep it off for one hour before updating. [Update steps](docs/en/RF_PROFILES.md#airtime-accounting)

One board pair delivered readings and recovered from resets at close range. Range and timing at the antenna remain NOT MEASURED. [Board runs](docs/en/BUILD_MEMORY.md#iteration-104-board-runs)

[Earlier entries in their original order](https://github.com/gedxxe/Adaptive-LoRa/blob/0f961f84a2a22dcfda1bbc4363ec5a00416ea22a/CHANGELOG.md#unreleased)

### Static TDMA for comparison tests
- The environment `heltec_static_tdma` builds the baseline of Plan 9 for boards. Both roles compile the same plan from `tools/static_tdma_plan.py`, and the radio stays off if the plan does not match the installed settings. The image sends no acknowledgments and protects less against old Beacons, so use it for comparison tests only. Host tests only, on air NOT TESTED. [Build steps](docs/en/CONFIGURATION.md#build-static-tdma-for-a-comparison) · [ADR-132](docs/en/DECISIONS.md#adr-132---static-tdma-comparison-image)
- `tools/bench_acceptance.py` and `tools/capture_join.py` read captures of this mode, and `tools/compare_bench_modes.py` compares the data age of the three modes in paired runs. It needs a test application that records generation and arrival times, which the repository does not contain yet. [Procedure](docs/en/EXPERIMENT_PROCEDURES.md#age-of-the-data-with-eight-clients)

### Wire v11
- Tuned static TDMA keeps data younger in 20 unseen networks under joint disturbances (Plan 9, `MODEL`). The geometric mean of paired v11 age ratios with the default queue is 1.813 [1.742, 1.886] overall and 1.703 [1.545, 1.876] at Gateway limits of 1 % and above. Against wire v10 the ratio is 0.519 [0.486, 0.554]. The earlier finding of no clear difference against static TDMA from 1 % on did not hold in Plan 9. The logs call the baseline the calendar. [Record](logs/test/iteration-095-plan-9.md)
- The Gateway can drain a queue filled by an outage to one reading or none at reporting periods of 30 s at SF7 or 60 s at SF9. Update the Gateway to use the repair in place of the 31 s and 61 s workarounds (ADR-128, ERR-291). With 128 Clients a crowded table can take about twice as long to select on the host. In some mixed networks near full load, slower-reporting Clients get data up to about 1.16 times as old in the model. ERR-293 is an accepted limit. [Drain record](logs/test/iteration-097-drain.md) · [Accepted limit](docs/en/ERROR_LOG.md#err-293---neighbours-pay-for-the-drain-in-mixed-networks)
- The Gateway averages the interval when it would raise the estimated reporting rate (ERR-299). It counts at most one loss per Beacon when a Client with a known due time misses it and sends in an open slot (ERR-295), and preserves rests longer than 255 frames (ERR-307). A Client gives other ready records a turn before repeating the newest stored record (ERR-300). Detecting a real increase in report rate takes about 1.6 times as many records. Packet compatibility holds. Host tests and models only. [ADR-131](docs/en/DECISIONS.md#adr-131---four-faults-of-the-frozen-schedule-are-repaired)
- `RF_PROFILE` gives the real reason for a refused role record, the same as `validity` in `CONFIG` (ERR-167). Host tests only.
- `test_schedule_replay` no longer refuses correct schedule logs that contain a list of first frames (ERR-306).
- A radio restart of a Client no longer deletes the packet that it planned for the same frame (ERR-298). Host tests only.
- A stored record that is too large for the payload limit of the Gateway keeps its place in the queue, and the records behind it that fit go out (ERR-301).
- `submitPayload` has the new result `TOKEN_EXHAUSTED`, and the console reports `token_exhausted`: the queue has used up its internal numbers, about two billion since the start. Stored records still go out, and a restart of the Client ends it (ERR-302). **An application that handles each `SubmitResult` needs a case for it.**
- `tools/bench_acceptance.py` allows for the end of the last Beacon in fault test A4 and no longer fails a healthy Client at the edge (ERR-297).
- When nobody answers in a span, the Gateway keeps the next sample, the record number and the send time that DATA in a rescue slot of that span told. Before, it gave the Client table slots for a sample that had already come (ERR-294).
- With eight consecutive queue write failures behind it, the built-in sampler holds a further failed sample in RAM and tries each subsequent sample once. Samples can still go out without being stored. `STORE_FAILED` stays visible. If flash stays unwritable, the 32,000-sample record-number gap ends new holds until restart (ERR-290).
- The default flash queue gives stored records turns. The stock sampler keeps the newest refused sample in RAM. After a held sample, four DATA go to the line while records are eligible. After a newest queued record goes ahead of the line, the next DATA goes to the line. A record missing its ACK goes to the tail. Rescue slots use their own order (ADR-126, ERR-289). Turns can make data older under sustained load. [Queue results](logs/test/iteration-096-default-queue.md)
- A restarted Adaptive Gateway also listens for the old rescue grid in the span of its first Beacon. The restart hold stays at 24.022 s for a 32 B ceiling (ADR-124, ERR-276).
- Silent radios retry every 600 s. The Gateway waits up to 4,200 s without DATA before its silence-driven restart (ADR-127, ERR-287).
- A duplicate uplink refreshes its own record window (ERR-286). The recovery indicator of a stalled transmitter waits for a successful transmission (ERR-283). Client status follows the new session frame and reports whether the session floor is saved (ERR-284, ERR-285).
- The Beacon has three bits more. They tell whether the rescue slot at SF10 comes in each frame or in every 3rd, and with which chance a Client uses it (ADR-122).
- A Client can estimate its clock drift from two Beacons at least 900 s apart on the same time reference. Its rescue limit can then reach 4 h, depending on the baseline. The limit without an estimate is 2,400 s (ADR-121).
- `V11_BEACON_TX` reports `rescue_every` and `rescue_choices`. The log events `V10_*` are now `V11_*`.
- If the Clients do not hear the Gateway but it hears them, it restarts its radio later than before, because it now hears them longer.
- The Gateway uses the rescue rule from the last transmitted Beacon during its pauses (ERR-275). Only Clients with a recent answer in the session count toward the rule. A periodic Client with no known due time does not count as silent (ADR-123).
- At the start of an Adaptive session, the Gateway listens for SF10 rescue packets from the old grid. A received old rescue packet can shift the first Beacon. The first damaged packet can also set the grid. After the first session, the minimum hold at a 32 B ceiling is 24.022 s, enough for a whole rescue period (ADR-124, ERR-276).
- Rescue DATA no longer answers a table poll. A missed announced sample can trigger radio recovery only after it is at least 480 s overdue (ADR-125, ERR-280).
- Development comparisons with wire v10 and tuned static TDMA include the revised eight-record comparison, which counts readings refused by a full queue and selects v10 readings at launch. Plan 9 supersedes the joint-disturbance age comparison for unseen networks. [Development results](docs/research/README.md#wire-v11-development-results) · [Comparison record](logs/test/iteration-095-wire-v11-comparison.md) · [Plan 9](docs/research/README.md#wire-v11-in-unseen-networks-plan-9)
- In host state-machine tests after the restart repair, old rescue packets overlap Beacons in 0.3 % [0.0, 1.0] of restarts with 16 blind Clients that try every third frame at chance 1/2 (13.9 % [8.0, 20.5] before). With one or two blind Clients the intervals overlap and the Gateway hears no old packet in 41 to 87 % of restarts. On-air performance is NOT MEASURED. [Wire v11 results](docs/research/README.md#wire-v11-development-results)
- Static RAM is 66,768 B and flash 497,648 B at commit `c5998a88`. The limit of CI is 71,680 B of RAM.

### Wire v10
- A Beacon can name many Clients in a compact list, one bit for each registry place, with up to 216 slots in a span (ADR-120).
- Slot numbers of open DATA change: 216 to 245, reserved 246 and 247, rescue 246 at SF10.
- In Adaptive Mode a Client that heard no Beacon for 480 s to 2,400 s can use a rescue slot at SF10 in each 7th frame.
- A loss at a high measured SNR margin raises the SF correction less than before.
- If three announced samples stay away and no table slot is answered, the Gateway takes back the misses of the span, at most twice in a row.
- Clients with samples at random times get repeating slots.
- Gateway and Clients must run the same scheduling mode, because only an Adaptive Gateway hears the rescue slot.
- The log events `V9_*` are now `V10_*`.
- The random wait of an unconfirmed Client for an open slot begins after its pause (ERR-244).
- Under joint disturbances (Plan 8), the tuned dense static TDMA has younger data. The prespecified ratio is 1.637 [1.380, 1.941]. Over all 40 scenarios the ratio is 1.664 [1.469, 1.884], with 2 schedule wins, 34 losses and 4 open by simultaneous intervals. [Results](docs/research/README.md#joint-disturbances-plan-8)
- In the earlier Plan 7 model the data are 3 to 9 % younger than with tuned static TDMA in the stable periodic mix (a fifth of the Clients at 60 s, the others at 900 s), for 64 Clients at 1 % or more and for 128 at the tested limits from 0.7 %. Static TDMA is younger in 40 of 123 cells and has less time with readings older than two periods in 93 of 123 cells ([results](docs/research/README.md#9-results)).
- Static RAM is 70,816 B, up from 61,288 B, and the limit of CI is 71,680 B. Flash is 494,344 B. Both are of commit `4d06e56`, with the repairs below.
- The clock guard of a table slot grows from 1.5 to 48 ms with the time since the Beacon.
- Seven statements about the study of wire v9 are corrected ([list](docs/en/BUILD_MEMORY.md#iteration-093-wire-v10-five-parts-against-the-weak-cells)).

### Repairs of iteration 094, checked by host tests only
- The random wait of an unconfirmed Client for an open slot begins only in a frame that has one (ERR-248).
- A Beacon no longer waits one frame for transmit time that comes back before its launch (ERR-249).
- The radio restart of a Client waits until the Beacon that is due then has ended (ERR-270).
- A Gateway that hears no Client restarts its radio once an hour and keeps its session (ERR-261).
- A Client without a Beacon repeats its radio restart once an hour (ERR-262).
- A radio whose transmissions fail twice in a row is restarted, also if the driver looks healthy (ERR-267).
- A radio start no longer waits without end when BUSY stays high after the calibration (ERR-269).
- A row of failed SF changes gives one log line and no longer fills the log (ERR-268).
- The operations page has a procedure to replace a defective Client board, with a RESET of the Gateway (ERR-264).
- The built-in sampler no longer loses samples at some phases of the frame. It logs a sample that it could not store as `SAMPLE_LOST` (ERR-251).
- The queue goes on with the next flash sector when it cannot write one, and logs `DELIVERY_SECTOR` (ERR-252).
- The queue reads its flash again after a failed or doubtful read at the start (ERR-271).
- One failed read after a write no longer closes the queue until a reset. The next change of the queue opens it again when the flash answers (ERR-272).
- A damaged old entry of the queue is dropped at the start and no longer keeps the radio off (ERR-253).
- A Gateway with a damaged session number starts no session, and no longer one with the number 1 (ERR-254).
- The image with a fixed SF can send in open and rescue slots under a transmit-time limit (ERR-255).
- Two boards with one Client image are counted in `lower_boots` and logged as `V10_LOWER_BOOT` when the Gateway sees them. The installer keeps `installed-boards.json` and refuses a second board without `--allow-second-board` (ERR-256).
- `bench_acceptance.py` no longer fails a healthy capture (ERR-257).
- A Gateway that needs too long for its table builds simpler ones and goes on sending Beacons. `beacons_unprepared` counts the Beacons that were late (ERR-259).
- An application can refuse a record for good with `DISCARDED`. The Client then frees the place, and the Gateway counts it in `app_discarded` (ERR-263).
- The Gateway no longer builds a table that a Beacon cannot carry (ERR-265), and no longer takes new samples for old ones after a long gap (ERR-266).

### Wire v9
- One Beacon gives the slots of a span of 2 to 32 frames of 7.5 s. The Gateway chooses the
  length for each Beacon from its airtime limit and the announced samples (ADR-114). Wire v8
  left all frames without a Beacon empty.
- An entry of the table can give a slot in every k-th frame (ADR-118).
- The end of each frame is open to Clients without a slot. The last two slots work also after a
  missed Beacon.
- A Client sends its newest record first, then the oldest one. **Records can arrive out of
  order.** Sort them by record number or measurement ID (ADR-116).
- After a reset under a duty-cycle limit a board can send after a few minutes and no longer waits one hour. The
  limit still holds in every window (ADR-115).
- A power cut during the erase of a queue sector no longer keeps a Client off (ERR-243, host test only).
- A Beacon without a valid signature no longer makes a Client drop its session at a radio restart (ERR-241).
- **The application can get a record twice also without a Gateway reset**, when the sample interval is short and samples were refused. Use the
  measurement ID to recognize it (ERR-242, [limits](docs/en/SCHEDULED_LINK.md#delivery-semantics)).
- Several records can wait for one Beacon. The flash queue removes all acknowledged ones in one write.
- The Gateway keeps four windows of record numbers for each Client to recognize repeats after an outage.
- A Client reports `LINK_LOST` not before three lengths of the last span, up to 12 min after a span of 32 frames.
- The serial events are now `V9_BEACON_TX`, `V9_SLOT`, `V9_DATA_TX`, `V9_ACK` and others.
  `capture_join.py`, `bench_acceptance.py` and `test_schedule_replay` read them.
- New tests run the complete firmware of several boards on a host and compare it with the model.
- In the model the data are younger than with wire v8 in every cell of the main plane. With random samples, 128 Clients and no limit they are 4 % older.
  [Research report](docs/research/README.md)

### Wire v8, replaced by v9 before a release
- A frame has one signed Beacon and one DATA packet for each slot. Request, Grant,
  the four acknowledgment packets and the retry rounds are gone. The Beacon
  carries the slots, the SFs and the acknowledgment of an earlier frame
  (ADR-111). With 32 B a frame holds 32, 32, 21 or 13 Clients at SF7 to SF10,
  before 3, 2, 2 or 1 (calculated).
- Adaptive Mode is the default. It uses the time of the next sample that a Client
  announces. Rotation Mode is the build `heltec_rotation`. Freshness Mode and
  the build `heltec_freshness` are removed (ADR-112).
- The SF of a slot follows the SNR of DATA, with thresholds corrected by losses. The
  build options of the earlier SF rules are removed (ADR-113).
- Under a duty-cycle limit the Beacons are spread over the hour. Before, the
  Gateway was silent for up to 51 min (ERR-170).
- A Client counts its resets in flash and uses the number in the encryption of
  DATA. It does not transmit if the number cannot be stored.
- An application can tell the link when its next sample will be ready.
- The serial log has new events: `V8_SLOT` for each DATA slot of the Gateway and `V8_ACK`
  for each result of a Client. `capture_join.py` and `bench_acceptance.py` read them.
- The Gateway display shows `LAST STALE` only after two Beacon spacings without DATA
  (ERR-205), and `help` prints its whole list (ERR-206).
- `test_schedule_replay` repeats the slot choice of a recorded Gateway log.
- In the model the mean age of the data was lower than with wire v7 in all 26
  scenarios. [Research report](docs/research/README.md)

### Tools
- Wire-v7-only models, study files, logs and claims remain in Git at commit `c558ae8`.
- The Python tools no longer need matplotlib.
- `CITATION.cff`, `CITATION.bib` and `CITATION.ris` give the citation, and [NOTICE](NOTICE) the copyright and the terms for author
  attribution. The license stays GPL-3.0-only. A release directory contains `NOTICE`.
- The release manifest and `DEPLOY.md` name the wire and schedule version that the firmware runs. Before, they named wire v8 (ERR-247).

### Radio limits and records
- The role record carries frequency, TX power, payload ceiling, workload and a
  regional RF profile with antenna gain and feeder loss. Without a valid
  profile the radio stays off and the board reports why. `ID_920_923` and
  `US_FCC_15_249` can be used on this board (ADR-063, ADR-065).
- Every transmission passes one airtime account. After a reset under a duty-cycle limit a board waits until its airtime is earned (ADR-115). An uncertain or failed
  transmission keeps its maximum charge (ADR-066, ADR-094).
- The Gateway refuses to start a network that its profile cannot carry
  (ADR-099).
- `band_filter=0` no longer stops an `ID_920_923` Gateway. The filter stays a
  requirement of the decree (ADR-109).

### Sessions and time
- Beacons start on a fixed grid of 7.5 s. A Client refuses a Beacon of its session
  outside it, so a replay moves its schedule by at most 80 ms plus 100 ppm of
  the gap (ADR-069).
- Gateway sessions are numbered and saved in `alora_ses`. Clients refuse
  Beacons of older sessions, also after a reset (ADR-071).

### Delivery and recovery
- Delivery stages are reported separately. An ACK retires a reading after application acceptance, a known duplicate or permanent refusal. Unknown sink results are refused (ADR-067, ERR-161). [Delivery semantics](docs/en/SCHEDULED_LINK.md#delivery-semantics)
- The Client keeps records in a flash FIFO, partition `alora_fifo`, and the
  Gateway drops duplicates. `delivery on` and `delivery off` change the mode
  after all stored records are sent (ADR-105).
- `submitPayload` uses the attached queue. Queues refuse unknown policies,
  duplicate records and a backlog above their capacity (ADR-101, ADR-103,
  ADR-104). A `LATEST_VALUE` queue sends the newest value that it holds when
  its slot starts (ERR-109).
- Repeated abnormal resets hold the radio for 30 s to 15 min. Radio restarts
  are bounded. New status lines are `HEALTH`, `DELIVERY`, `QUEUE` and
  `AIRTIME` (ADR-068).
- The loop watchdog starts at the end of setup, so a board with a silent radio
  keeps its console (ADR-061).

### Security and provisioning
- `AL08` credentials bind the RF settings. `AL07` still loads with a warning
  (ADR-086).
- `secure_provision.py --profile` writes the records of a network and a
  `generation.json`. The installer refuses changed images, unrelated
  generations, revoked Clients, unknown data and a lower session number
  (ADR-072, ADR-097). After `--replace` a Gateway of a live generation needs
  `--gateway-session-floor`.
- A stuck or biased entropy source keeps the radio off (ADR-073). The firmware
  writes no core dumps to flash (ADR-082).
- [Security policy](SECURITY.md) and [threat model](docs/en/THREAT_MODEL.md).

### Tools, tests and documents

- Bench captures keep a checkpoint, and `tools/bench_queue.py` can resume the queue of runs after an interruption (ERR-317, ERR-318). The scorer uses host receipt times for reset recovery (ERR-328). Schedule replay supports both modes and compares complete tables (ERR-338, ERR-339). [Bench changes](docs/en/BUILD_MEMORY.md#iteration-104-bench-tools-and-board-runs)
- CI runs Python and document checks on macOS, Linux and Windows. The study runners choose the host's lock command (ERR-340 records the macOS queue test fix). [Portability changes](docs/en/BUILD_MEMORY.md#iteration-105-one-set-of-tools-for-macos-linux-and-windows)
- [CI and release checks](docs/en/CI.md), a weekly refresh of the Python locks
  and dated exceptions for advisories (ADR-077, ADR-087, ADR-107).
- A simulation engine and a claim table (ADR-076).
  [Research report](docs/research/README.md)
- `tools/bench_acceptance.py` scores a captured run as PASS, FAIL or NOT
  MEASURED. `tools/app_ingest.py` imports application records.
- `tools/capture_bench.py` goes on when a board loses its power, and opens its port
  again (ERR-203). The fault test A4 needs the new metric `beacon_spacing_ms` (ERR-204).
- `python -m tools.v8_study` runs the planned study of wire v8 and
  `python -m tools.v8_tables` prints the tables of the report.
- The operator guides in both languages check the flash layout and the backup
  before samples are recovered. The procedure for a power change stops when an
  installation fails.
- One notation, one drawing style, explicit research questions, and only current
  text in the tree (ADR-108, ADR-110).

## 0.3.0-alpha.1 (2026-12-09)

One factory image. Every board runs `heltec_wifi_lora_32_V3_secure`,
wire v7 with schedule revision 2. The wire, PHY and credential format are
unchanged from alpha.7, but the credentials move to a new partition, so
migrate each provisioned board once after the upload.

- The wire v1, v2, v3, v5 and v6 images, their role state machines,
  tests and host models are removed (ADR-056). The tag `v0.2.0-alpha.7`
  keeps them. `PROTOCOL_VERSION` and the plaintext namespace `alora_cfg`
  are retired.
- The role and credentials live in the dedicated `alora_nvs` partition
  of a project `partitions.csv`, which the Arduino core never formats
  (ERR-023, ADR-057). `tools/install_secure_nvs.py --from-default-nvs`
  copies the record of a board provisioned before 0.3.0. Installing over
  existing NVS data needs `--replace`.
- A loop that stops returning for 5 s resets the board through the task
  watchdog (ERR-021). `status` reports `loop_watchdog`.
- RadioLib builds with static SPI buffers (ERR-009).
- A new or restarted Client reaches its DATA SF sooner (ERR-095,
  ADR-060): a trial limited by one group's budget waits for the next
  group, a fresh session with a thin margin climbs after one miss, and its
  unconfirmed SF10 loss keeps the trial. In the stationary 128-Client
  soak every Client delivers within 321 frames of a Gateway start.
  `params_version` becomes 6 and `freshMisses` is a named parameter.
- Build options select the ADR rule, a fixed-SF7 Gateway,
  application-only Clients, the loop watchdog and three opt-in SF
  experiments: request-margin start, early downshift and an SF10 retry
  (ADR-058, ADR-060). The Gateway reports them as `adr_rule` and
  `adr_options` in `SCHEDULE_CONFIG`. [Configuration](docs/en/CONFIGURATION.md)
- `tools/capture_join.py` joins a capture into one CSV row per Client per
  Gateway frame. The run record has fields for multi-Client runs.
- Algorithms 1 and 2 show the wire-v7 checks without profile conditions.

## 0.2.0-alpha.7 and earlier

The notes of the releases before the single wire-v7 image are in the
[snapshot](https://github.com/gedxxe/Adaptive-LoRa/blob/0f961f84a2a22dcfda1bbc4363ec5a00416ea22a/CHANGELOG.md#020-alpha7--2026-12-09).

## Release rules

- Add a dated entry for every firmware release.
- Keep entries factual and tied to a firmware version or protocol
  change.
- Do not describe planned features as implemented.
