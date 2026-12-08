# Results and research

[Home](../../README.md) · [Field test](BENCH_RUNBOOK.md) · [Protocol](SCHEDULED_LINK.md) · [简体中文](../zh-CN/PROGRESS.md)

<!-- current-state:start -->
| Check | Result |
|---|---|
| Firmware / protocol | `0.2.0-alpha.7` / `5` (default) · `6` (rotation) · `7` (secure) |
| Board | Heltec WiFi LoRa 32 V3.4, ESP32-S3/SX1262 |
| Adaptive image | `heltec_wifi_lora_32_V3_adaptive`, ESP32 build passed. Native cases 50/50, including all three ADR rules and the randomized soak. |
| Rotating image | `heltec_wifi_lora_32_V3_rotating`, 13/13 native cases, including all 128 registry positions in the soak |
| Secure candidate | `heltec_wifi_lora_32_V3_secure`, schedule revision 2, automatic test samples and 29/29 secure native cases passed, including 128 provisioned Clients in the soak |
| Fixed-SF image | `heltec_wifi_lora_32_V3_multiclient`, ESP32 build passed, 15/15 runtime cases |
| Regression totals | 6 ESP32 builds plus the secure application-only build, 470/470 native cases and 96/96 Python cases passed |
| Secure setup | Firmware-only updates reuse v7 credentials. The new-board installer passed host checks for empty NVS, layout, protections and readback. Physical upload is pending. |
| Toolchain | PlatformIO 6.1.19, Espressif32 55.3.311, Arduino ESP32 3.3.11, Xtensa 14.2.0+20260121, RadioLib 7.8.1 |
| Field test | Radio range and timing measurements pending |
<!-- current-state:end -->

**SOFTWARE VERIFIED / HARDWARE VALIDATION PENDING.** Both v7 roles
loaded their provisioned credentials. The Gateway reproduced the original
Beacon deadline failure. See ERR-075 for the physical retest after the
fix. Iteration 039 reproduces and fixes a Client retry failure on the
host and adds a serial probe to exercise the stock build. No Heltec
serial port was available to reproduce the reported two-board failure.
Iteration 040 verifies that the Client can process a later ACK after a
stalled poll and resume delivery after three missed Beacons in simulation.
Iteration 041 separates the time when the radio completes a packet from
the time when the loop handles it. It also tests cancellation after v7
radio preparation overruns a slot and v1 recovery after repeated RX-start
failures. An eight-Client simulation runs 48 superframes with targeted
Grant and ACK loss. [Build record](BUILD_MEMORY.md#iteration-041-radio-deadlines-and-receive-recovery)

A complete authenticated exchange with this image remains to be measured
on both boards. A radio initialization error still stops role activation.
The RX-start retry policy applies once the driver has initialized.

The owner later reported one accepted alpha.3 secure probe on a provisioned
pair. Subsequent Beacons kept the Client in sync while its last exchange
aged. Alpha.4 queues samples automatically in the test build and shows
these two states separately. The updated startup behavior still needs a
physical run. [Secure setup and status](BENCH_RUNBOOK.md#test-the-secure-candidate)
Measure Client verification, runtime stack and heap, radio turnaround,
coverage, power-loss recovery, NVS fault behavior and actual Gateway
transmit airtime before arranging a controlled pilot. Confirm the on-site
RF profile and verify protection against restoring revoked credentials.

The operator reported SF adaptation through SF10 in an earlier two-board
range trial. The current profiles still need field tests with 32 B samples.

| Claim | Verification |
|---|---|
| The adaptive image sends exact 32-byte ASCII samples | Native runtime test decodes two samples and checks identical retry frames. |
| Eight Clients can deliver 32 B at five SF9 and three SF7, or two SF10 and six SF7 | Production state machines over fake radio. The two-SF10 test covers a retry and rejection of a third increase. |
| The two-SF10 mix leaves 77.408 ms beyond the end reserve | Analytical model. Real delivery and link timing still need measurement. |
| A Client waits on SF9 when control is lost | Fake-radio outage after SF10 delivery. The next valid Beacon and Grant restored delivery. |
| A returning Client can reuse its confirmed SF without taking a peer's reservation | Hosts drive the real Gateway and Client state machines through idle expiry, a late ACK receipt and limited SF10 airtime. |
| An unsuccessful downshift cannot leave a Client at an unconfirmed lower SF | Fake-radio tests cover a failed trial, missing ACK receipts and a control outage during a trial. |
| Persistent DATA loss with an optimistic Request can recover from SF8 to SF10 | Production state machines over fake radio. The second Client delivers every frame. |
| Repeated Grant loss cannot retain an unconfirmed higher SF | All three rules roll back their trial. With two SF10 reservations, an eight-Client test also rejects a third Client's recovery probe without interrupting peer delivery. |
| A previous SF8 delivery with a lost ACK remains useful after a control outage | The first valid same-session Request gets a trial at the last accepted SF if it fits. Verified over fake radio. |
| A pending downshift expires when report review stops | Native policy tests cover the frame deadline and a lock count that saturates below it. |
| A local final ACK timing fault preserves the recorded delivery without training ADR | Native fault injection. |
| A Gateway stall across one Client's primary RX slot leaves the other Client's ADR active | Fake radio and delayed Gateway loop. Both Clients delivered, one by retry. |
| An observed primary miss still guides recovery after the last ACK has a timing fault | Tests run the production state machines on a fake radio with two and eight Clients. One Client reaches SF10 and every stationary peer delivers each frame. |
| A local primary RX error cannot train that Client's policy or erase a peer's primary miss | Fault injection. The affected Client stays at SF7 and the peer reaches SF8. |
| A successful delivery between two misses allows a higher-SF trial | A miss–success–miss fixture with strong Request SNR reaches SF8 at the next Grant. |
| Failed SF trials release airtime while the Clients still send Requests | Eight-Client fault injection. Two Clients fail at every DATA SF. A third reaches SF10, and the other five deliver in every frame. |
| A confirmed SF survives the last ACK timing fault beyond the trial deadline | Native runs with two and eight Clients continue delivery after the normal deadline. A separate check rejects mismatched and pre-trial frame receipts. |
| Low RSSI with good delivery can stay at SF7 | A paired fixture keeps a reliably delivering weak-RSSI Client at SF7 while its peer with stronger RSSI and DATA loss reaches SF10. |
| The capture tool records nine streams with separate timestamps and hashes | Simulated serial ports. |
| A Gateway that resets in the middle of a frame stays silent for one superframe and never transmits over the previous calendar | A deterministic restart test over eight Clients, and the randomized soak with resets at any time. Before the fix the soak caught the new Beacon overlapping a Client transmission. |
| With random loss, loop stalls, resets and SF changes, no two packets overlap, every packet starts in its calendar slot, no ACK or MISSING result contradicts the Gateway, and no sample reaches the application twice | Randomized soak of the production state machines: 28 seeded runs, 2,200 simulated frames, 8 to 128 Clients on wire v5, v6 and v7. Model, not RF. |
| One Gateway serves all 128 registered Clients in turn | Production state machines over an ideal modeled channel. Wire v6 served every Client once per 16-frame sweep (240 s) for two sweeps, and wire v7 once in its 43-frame sweep (645 s), with no MISSING or UNKNOWN result. Model, not RF. |
| A Grant that the Gateway fails to send cannot reset an active Client's SF search | Native test with three missed Grant slots during an SF9 search. Before the fix the next DATA used SF7. |
| One registry position cannot stop the rotation | A build-time assertion for one Client at 64 B and SF10, and native tests that compare its closed form with the firmware reservation for every SF and size |
| Two clean builds of one commit give the same firmware image | Two secure builds in different directories with no manual setting gave the same SHA-256. Host builds only. |
| The firmware reservation equals the published v5 and v7 equations | Native tests check the microsecond values that the model computes from the published terms. The checker compares the v5, v6 and v7 tables in both languages with the model. |

[Capacity matrix](SCHEDULED_LINK.md#capacity-at-15-seconds) · [Build and test records](BUILD_MEMORY.md)

## Randomized multi-Client verification

A seeded soak drives the production Gateway and Client state machines over a
modeled shared channel. It adds random control and DATA loss, loop stalls of
up to 300 ms, outages, application refusals, changes in each Client's lowest
usable DATA SF, and Client and Gateway resets at any point in a frame. Every
packet on air is checked against the calendar that the production
functions derive from the Beacon, Grant and bitmaps actually sent.
[Harness](../../test/support/soak_network.h)

The first version of the soak found that a Gateway reset in the middle of a
frame sent its first Beacon over a Client still following the previous
calendar. Clients also treated that Beacon as stale. Since `0.2.0-alpha.5`
a new Gateway session stays silent for one superframe first, and the soak
and a deterministic restart test pass.
[Failing run](../../logs/test/iteration-046-red-restart.log)

The soak also shows a fairness limit of the fixed eight-Client roster. A
Client keeps a higher-SF reservation until it locks a lower SF, which takes
six consecutive clean first-attempt deliveries and enough SNR margin. A
returning Client resumes at the highest SF it confirmed. In seed 6 the
Gateway granted one Client SF9 in 28 of the 38 frames after that Client's
need fell to SF7. Two peers that needed SF9 were refused for budget
(`adr=recovery_budget`), and one went 14 frames without a delivery
although the needs of all eight Clients fitted one frame. The default
policy is unchanged. Item 5 of the [research plan](#extended-client-capacity)
covers a reclaim rule. [Trace](../../logs/test/iteration-046-soak-trace.log)

Since iteration 048 the soak also runs the full registry of 128 Clients
with one Gateway, in wire v6 and v7. On an ideal channel every registry
position delivered once per sweep: 16 frames (240 s) in v6 and 43 frames
(645 s) in v7 at SF7 with 32 B samples. With stationary Clients whose
DATA needs SF7 to SF10, 4% control and 6% DATA loss, every Client that
SF9 or lower could reach delivered within 200 frames. Clients that need
SF10 converge slowly under rotation: the policy moves one SF step per
turn, and a missed Grant during the SF10 trial restarts the climb. In an
opt-in sweep of 32 runs, one or two SF10 Clients per run were still
waiting after 200 frames (50 min) in 4 of 16 runs without loop stalls and
10 of 16 with them (ERR-095). The same soak found that a Grant the
Gateway failed to send could reset an active Client's SF search
(ERR-093), fixed in `0.2.0-alpha.7`.
[Sweep](../../logs/test/iteration-048-soak-128.log) ·
[Native](../../logs/test/iteration-048-native.log)

## Experimental ADR model

`python tools/adr_sim.py --seed 42` ran 128 paired trials of 480 frames
per scenario, rate and rule. The model assumes one Client, perfect SF9
control, independent per-attempt interference and a provisional decode
curve. Loss is measured after up to four DATA attempts.

| Selected model scenario | Fixed SF7 | Delivery window | EWMA | Kalman |
|---|---:|---:|---:|---:|
| 20% independent interference, time above reference SF | 0% | 78.54% | 0.06% | 0.06% |
| Same case, final loss | 0.179% | 0.174% | 0.179% | 0.179% |
| 9 dB blockage with 10% interference, mean time to reference SF | Never reached | 59.2 s | 81.1 s | 81.1 s |
| Same blockage case, final loss | 32.196% | 0.618% | 0.802% | 0.802% |
| Same blockage case, mean attempts per report | 2.057 | 1.137 | 1.183 | 1.183 |

The reference is the lowest SF that meets the model's provisional 50%
decode threshold. Each policy starts the synthetic blockage with fresh
state at SF7, and the decode curve stays fixed when a policy threshold
changes. In these cases, the experimental rules spent less time above
the reference SF and reached it later after blockage. Calibrating the
Request-to-DATA SNR offsets requires matched field runs.

In the same blockage case, lowering only the policy thresholds by 2.5 dB
raised the mean response to 63.3 s for the delivery window, 92.2 s for
EWMA and 92.1 s for Kalman. All 128 trials per rule reached the reference
SF. The shift equals one step between the provisional SF thresholds.
The model assumes ideal control. The native fault tests above separately
exercise timing faults and peer traffic. Iteration 045 reran both
commands and reproduced every value in this section.
[Rerun output](../../logs/test/iteration-045-models.log)

## Papers and comparison runs

[Research-to-code map](../research/ALGORITHM_TRACEABILITY.md) ·
[Paper references and figure sources](../references/README.md)

| Use | PlatformIO environment | Wire version |
|---|---|---:|
| Adaptive field test and PlatformIO default | `heltec_wifi_lora_32_V3_adaptive` | 5 |
| Rotation study with up to 128 registered IDs | `heltec_wifi_lora_32_V3_rotating` | 6 |
| Authenticated rotation and encrypted DATA | `heltec_wifi_lora_32_V3_secure` | 7 |
| Earlier fixed-SF comparison | `heltec_wifi_lora_32_V3_multiclient` | 3 |
| Single-Client TDMA comparison | `heltec_wifi_lora_32_V3_research` | 2 |
| HELLO/ACK comparison | `heltec_wifi_lora_32_V3` | 1 |

Use the same wire version on every board in a run. The [matched SF7 Gateway](BENCH_RUNBOOK.md#check-the-pair-and-walk-the-route)
keeps the adaptive wire format, control PHY, period and retry policy. Keep
antenna placement, offered load and route fixed between runs. The older
fixed-SF image also changes the control PHY and frame timing.
`PROTOCOL_VERSION` tracks the HELLO/ACK image. The other wire versions
are selected by the build. All images share `VERSION` and NVS schema 1.

<a name="research-target-for-70-clients"></a>

## Extended Client capacity

The wire-v7 scheduler supports 128 registered Clients. With a 32 B ceiling and schedule revision 2, a frame fits three Clients at DATA SF7, two at SF8 or SF9, or one at SF10 in homogeneous groups. The [v7 capacity table](SCHEDULED_LINK.md#secure-schedule-capacity) includes signing, verification and the security fields.

The 5–10 minute objective is a service interval. At 128 registered Clients, one v7 sweep takes 645 s with every Client at SF7 and 960 s at SF8 or SF9, so v7 exceeds 10 minutes at that size in every homogeneous SF case. Plaintext wire v6 fits up to eight Clients per frame and sweeps 128 in 240 s at SF7 or SF8 and 285 s at SF9. [Rotation table](SCHEDULED_LINK.md#rotating-schedule) · [v7 table](SCHEDULED_LINK.md#secure-schedule-capacity)

A delivered report additionally requires SF9 control coverage, successful DATA and the relevant feedback. Measure the longest gap for each node and report the conditions behind any missed deadline.

1. Capture repeated runs with 1, 4 and 8 physical Clients and one Gateway. Record first-attempt and final delivery, retransmissions, shared-retry use, SF changes, timing faults, reset recovery and per-Client arrival gaps. Keep sampling timestamps if reporting age of information.
2. Calibrate the shared-channel experiment with matched captures. Report per-Client gaps and confidence intervals across repeated runs before drawing conclusions at 70–128 nodes.
3. Measure frame margins, Gateway TX airtime and cryptographic processing on both roles. Verify physical credential installation, reset, NVS fault recovery and backup restoration. A single Gateway failure interrupts service.
4. Compare against matched scheduling and contention baselines before making a capacity claim. Record the antenna pattern and traffic assumptions. Directional coverage from a Moxon and concurrent reception on a concentrator describe different deployment conditions.
5. Evaluate a rule that reclaims higher-SF reservations when a Client is refused for budget, for example an early lower-SF trial for the holder with the largest margin. Compare the worst per-Client gap and the number of SF changes with the current rule in the seeded soak, then in matched field runs.
6. Evaluate faster SF convergence under rotation (ERR-095), for example a first DATA SF from the Request margin or keeping a missed SF10 trial while that margin stays low. Compare the worst per-Client gap and the airtime used with the current rule in the 128-Client soak, then in matched field runs.

## Secure rotation experiment

`python tools/secure_rotation_model.py --seed 42 --frames 5760` uses the production selector, airtime equations and ADR rules with a modeled channel. The same per-node draws are generated for every policy, regardless of which Clients are scheduled. SNR differs by node and changes under periodic blockage. A two-state shared interference process correlates losses across a frame. Beacon, Request, Grant, DATA and each feedback window have separate decode draws. The model uses one fresh report per scheduled opportunity and ideal software timing. Its assumptions need field calibration.

| 128-Client case | Maximum service gap | Median delivery gap | 95th percentile | Maximum observed delivery gap |
|---|---:|---:|---:|---:|
| Fixed SF7 | 645 s | 645 s | 2,580 s | 51,600 s |
| Delivery window | 1,110 s | 1,050 s | 2,895 s | 9,930 s |
| EWMA | 930 s | 870 s | 2,565 s | 9,120 s |
| Kalman | 900 s | 855 s | 2,565 s | 9,120 s |

The gaps above are between Gateway deliveries on the same Client. The
[raw model output](../../logs/test/iteration-038-rotation-model-final.log)
also reports unfinished gaps and TX airtime. The 128-Client
delivery-window case uses about 20.9% modeled Gateway TX occupancy over
the 24-hour run. This is not a regulatory or physical result. Keep the
delivery-window default until field data support a change. Iteration 045
reran the same command and reproduced the saved output line for line.
[Rerun output](../../logs/test/iteration-045-models.log)

## Past work

[Earlier manuals, hardware checks and test plans](https://github.com/gedxxe/Adaptive-LoRa/tree/4ab3655dc8ca3b7f9ddc382d8ebeeeadceb6d2c7/docs).
This pinned Git snapshot keeps the documents from before consolidation.
The project also keeps its [build log](BUILD_MEMORY.md),
[decisions](DECISIONS.md) and [error log](ERROR_LOG.md). The
[log index](../../logs/README.md) explains which files are historical.
