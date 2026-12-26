# Changelog

Changes that a user of the firmware, the tools or the documents sees. The
[build memory](docs/en/BUILD_MEMORY.md) holds the evidence.

## Unreleased

State of `main` after the notes of 0.3.0-alpha.1. The firmware still reports
`0.3.0-alpha.1`, and no board has run this state. Wire v7 and the modulation
are unchanged. The schedule revision is 4 and the role record schema is 3, so
every board of a network needs this state, and every older role record needs a
regional profile before it transmits.
[Entries in their original order](https://github.com/gedxxe/Adaptive-LoRa/blob/0f961f84a2a22dcfda1bbc4363ec5a00416ea22a/CHANGELOG.md#unreleased)

### Radio limits and records

- The role record carries frequency, TX power, payload ceiling, workload and a
  regional RF profile with antenna gain and feeder loss. Without a valid
  profile the radio stays off and the board reports why. `ID_920_923` and
  `US_FCC_15_249` can be used on this board (ADR-063, ADR-065).
- Every transmission passes one airtime account. After a reset under a
  duty-cycle limit a board waits one window. An uncertain or failed
  transmission keeps its maximum charge (ADR-066, ADR-094).
- The Gateway refuses to start a network that its profile cannot carry
  (ADR-099).
- `band_filter=0` no longer stops an `ID_920_923` Gateway. The filter stays a
  requirement of the decree (ADR-109).

### Protocol and group selection

- Beacons start on a fixed 15 s grid. A Client refuses a Beacon of its session
  outside it, so a replay moves its calendar by at most 80 ms plus 100 ppm of
  the gap (ADR-069).
- Gateway sessions are numbered and saved in `alora_ses`. Clients refuse
  Beacons of older sessions, also after a reset (ADR-071).
- A Client with SF10 DATA sends its Request at SF10, and a silent Client gets
  an SF10 Request slot. Under `ID_920_923` one Client at 32 B is polled every
  450 s instead of 400 s (ADR-070, ADR-078, ADR-081).
- Freshness Mode is available as the build `heltec_freshness`, off by default.
  Its results are host results (ADR-075, ADR-100).
- A Beacon that missed its launch does not use up the turn of its group
  (ADR-083).
- `ADAPTIVE_LORA_GATEWAY_DUTY_PRICING` is an experimental option that did not
  meet its criterion. Default `0` (ADR-080).

### Delivery and recovery

- Delivery stages are reported apart. An ACK means that the application
  accepted the sample. Unknown sink results are refused (ADR-067, ERR-161).
- The Client keeps records in a flash FIFO, partition `alora_fifo`, and the
  Gateway drops duplicates. `delivery on` and `delivery off` change the mode
  after all stored records are sent (ADR-105).
- `submitPayload` uses the attached queue. Queues refuse unknown policies,
  duplicate records and a backlog above their capacity (ADR-101, ADR-103,
  ADR-104). A `LATEST_VALUE` queue sends the newest value that it holds when
  the Request goes out (ERR-109).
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

- [CI and release checks](docs/en/CI.md), a weekly refresh of the Python locks
  and dated exceptions for advisories (ADR-077, ADR-087, ADR-107).
- An experiment framework that runs a committed plan, a simulation engine and a
  claim table (ADR-076).
  [Research report](docs/research/README.md)
- `tools/bench_acceptance.py` scores a captured run as PASS, FAIL or NOT
  MEASURED. `tools/app_ingest.py` imports application records.
- The freshness model charges each packet at its slot (ERR-164). The corrected
  grid also uses the firmware's 2 s transmit reserve at admission (ERR-165).
- The operator guides in both languages check the flash layout and the backup
  before samples are recovered. The procedure for a power change stops when an
  installation fails.
- One notation, one drawing style, two plain names for the modes, explicit
  research questions, and only current text in the tree (ADR-108, ADR-110).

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
