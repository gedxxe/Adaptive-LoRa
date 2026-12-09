# Single-board / two-device M0–M2 physical test record — NOT RUN

Copy into a new run directory as `RUN_RECORD.md`. Never overwrite an earlier run.

- Mode: TERMINATED SINGLE BOARD / TWO-DEVICE / CONTROLLED FIXTURE (select; NOT RUN)
- Local date/time (WIB), operator alias: TBD
- Firmware version / BUILD_ID / protocol / schedule revision: TBD
- Build options (`adr_rule`, `adr_options`, `auto_sample`, `loop_watchdog`) per board: TBD
- Actual flashed Git branch / commit (distinct from capture script): TBD
- Firmware binary SHA-256: TBD
- Gateway role / network / node / gateway IDs: TBD
- Client role / network / node / gateway IDs: TBD
- Board aliases / physical revisions and SKU labels / flash / USB VID/PID, device descriptions and COM ports: TBD
- Module markings / pin orientation / continuity evidence: TBD
- Radio idle and TX rail voltage / regulator / decoupling: NOT MEASURED
- Antenna(s), connector, feed line, matching evidence: TBD
- Frequency/channel/power/site authorization review: TBD
- PHY / sync word / TX power / interval: TBD
- Distance / LOS-NLOS / heights / polarization / orientation / machinery: TBD
- Capture start/end / actual monotonic duration / final status tail / port-open/close resets: TBD
- Security state / partition table SHA-256 / `alora_nvs` offset and size / installer output (private references only): NOT RUN
- Credential generation reference (never the key material) / install, migration or replacement per board: TBD
- Intentional NVS erase/write scope and operator decision, or NOT AUTHORIZED: TBD
- Single board: integrated radio present, RF load connected before power: NOT RUN
- OLED build on/off / Vext polarity / SSD1306 address / display pages: TBD
- OLED status worst I²C and completed refresh I/O time / comparison run ID: NOT MEASURED
- Loop watchdog reset observed or not / stuck BUSY behavior (ERR-021): NOT MEASURED
- Instruments/calibration/sample rate/current-limit/physical power-removal method: TBD

| Check | Gateway | Client | Evidence |
|---|---|---|---|
| Missing role: provisioning and no application TX | NOT RUN | NOT RUN | TBD |
| Invalid complete config refused | NOT RUN | NOT RUN | TBD |
| Save/readback/power-cycle persistence | NOT RUN | NOT RUN | TBD |
| Role edits deferred until reboot | NOT RUN | NOT RUN | TBD |
| Corrupt/unsupported NVS fixture: no TX | NOT RUN | NOT RUN | TBD |
| SX1262 init/status, BUSY, DIO1, reset | NOT RUN | NOT RUN | TBD |
| Stable serial/no dropped logs | NOT RUN | NOT RUN | TBD |

- HELLO attempts / gateway valid unique / duplicate / stale: NOT MEASURED
- Gateway ACK TX starts / TX completions: NOT MEASURED
- Client matching ACKs / ACK timeouts / TX failures: NOT MEASURED
- Declared closed cohort/boundary exclusions/cumulative counter reconciliation: TBD
- A=all API attempts including failed starts; T=HELLO TX completions; R=unique Gateway receives; C=accepted ACKs: NOT MEASURED
- ACK transaction success=|C|/|A|; PDR=|R intersect T|/|T|; unpaired anomalies separately; zero denominator=N/A: NOT MEASURED
- RSSI/SNR distribution (per side) / transaction latency: NOT MEASURED
- MCU resets / driver/CRC/decode errors / log drop count: NOT MEASURED
- Raw files: `board.log` or `gateway.log`/`client.log`, per-stream `.chunks.jsonl`, `capture.json` state/hash/offset checks (TBD)
- Initial/final STATUS drop counts and boot/session continuity; partial-line/empty-stream/error review: TBD
- CSV method/version, HELLO identity associations, missing/ambiguous records, normal vs intervention cohort separation: TBD
- Negative ACK identity and duplicate RF injection fixtures/logs: NOT RUN (native results are separate)
- Result, issue IDs, unresolved assumptions, next action: TBD

Bench pair: Heltec WiFi LoRa 32 V3.4, owner-confirmed 902–928 MHz procurement variant and stock monopoles. Record the observed SKU, antenna and USB bridge for each board. The integrated radio remains present in a single-board run; connect a suitable antenna/load before power and follow the current runbook. No cross-chip full-flash restore.

## Multi-Client run

Use the [current field procedure](../../docs/en/BENCH_RUNBOOK.md#run-the-field-test).
Record for the run:

- Network ID, Gateway ID and the generation's `registered_count`.
- `SCHEDULE_CONFIG` from the Gateway: `period_us`, `max_group`,
  `payload_ceiling_bytes`, `adr_rule` and `adr_options`.
- Schedule revision from `SECURE_PROFILE` on every board.
- Firmware SHA-256 and build directory of every distinct image.
- One row per Client: node ID, board alias, capture port and stream name
  (`client`, `client-2` and onward), antenna and position.
- Start and end `status` on every board, `log_dropped`, segment
  boundaries and any reset.
- The `capture_join.py` command and its CSV file name.

Record completed frames per node, deliveries, ACK receipts, retries,
consecutive delivery gaps, `timing=invalid` rows and the worst
first-delivery time after each Gateway start. Exclude partial frames and
note any reset that prevents matching sessions. The single-board checks
above are optional when using this section.

For a walk recovery run, record the last confirmed DATA SF, the times
when `SEARCH`, `NO GRANT` or `APP UNKNOWN` appeared, and the first DATA SF
and ACK after returning. Record whether the Gateway or Client restarted.
For ADR comparisons, record `adr_rule`, `adr_options`, `params_version`,
Request and DATA SNR, `adr=loss_unconfirmed`, and `ADR_PROBE` expiry
events. Match `V3_DATA_TX` and Gateway samples by session, frame and node.
