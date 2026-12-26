# Results and research

[Home](../../README.md) · [Field test](BENCH_RUNBOOK.md) · [Protocol](SCHEDULED_LINK.md) · [Build options](BUILD_OPTIONS.md) · [Assurance](ASSURANCE.md) · [简体中文](../zh-CN/PROGRESS.md)

<!-- current-state:start -->
| Check | Result |
|---|---|
| Firmware / protocol | `0.3.0-alpha.1` / `7` |
| Board | Heltec WiFi LoRa 32 V3.4, ESP32-S3/SX1262 |
| Firmware image | Iteration 083 default `heltec_wifi_lora_32_V3_secure`, application-only and `heltec_freshness` builds passed. Each uses 58,624 B static RAM and 472,564 B program flash. [Build record](BUILD_MEMORY.md#iteration-083-internal-flash-delivery) |
| Native tests | Iteration 083 WSL default and all-SF-option suites each passed 458/458. [Transcript](../../logs/test/iteration-083-native.log) |
| Python tests | Iteration 086 passed 274/274 on Windows, including the RadioLib airtime cross-check. [Transcript](../../logs/test/iteration-086-python.log) |
| Provisioning | Role schema 3 plus AL08 credentials and manifest format 2. AL07 still loads with a warning. Schema 1 and 2 stay RF-disabled. Migration and rollback need a board run. [Secure deployment](SECURE_DEPLOYMENT.md) |
| Toolchain | PlatformIO 6.2.0, Espressif32 55.3.311, Arduino ESP32 3.3.11, Xtensa 14.2.0+20260121, RadioLib 7.8.1 |
| CI | Candidate workflows are recorded with the pull request. [CI](CI.md) |
| Field test | Radio range and timing measurements pending |
<!-- current-state:end -->

Iteration 084 updates the research opening, algorithm figures and cross-project
handover. Unknown application sink values now refuse DATA without setting an
ACK bit. The wire and storage formats remain unchanged.
[Build record](BUILD_MEMORY.md#iteration-084-integration-and-documentation-review)

Iteration 072 adds offline deployment preflight and physical evidence
checks. B8, B10 and ERR-139 remain pending.

Iteration 073 fixes ERR-139 software accounting. The driver reserves its
maximum charge before SET_TX and retains it on uncertain completion.
The preregistered 1 % duty run showed lower mean normalized age with
FRESHNESS, with all 128 Clients exceeding the model starvation threshold
under both policies. B8 and B10 remain open.
[Build record](BUILD_MEMORY.md#iteration-073-airtime-admission-and-paired-model) ·
[MODEL results](../research/DUTY_LIMITED_MODE.md#iteration-073-paired-1--duty-comparison)

Iteration 074 closes a late dispatch path after RF-switch preparation.
The adapter tests use the existing fake GPIO and RadioLib calls. They
establish the software decision at the deadline. Physical launch timing
is NOT MEASURED. [Build record](BUILD_MEMORY.md#iteration-074-scheduled-tx-hotfix)

Iteration 075 keeps the durable FIFO and queue head aligned after a
storage error. The bench runbook identifies the default wire-v7 image
and the status fields to verify on both roles. Replaying the duty-1 %
plan reproduced every paired statistic. [Build record](BUILD_MEMORY.md#iteration-075-firmware-and-research-reaudit)

Iteration 076 hardens the installer and separates nominal frame load
from rolling cadence. The paired MODEL grid records the failed
starvation criterion. Bench and field verification are NOT MEASURED.
[Build record](BUILD_MEMORY.md#iteration-076-preflash-and-scheduler-audit)

Iteration 077 aligns the startup check with the reachable roster size.
The airtime bound rules out an eight-hour worst-case sweep at 128 SF10
Clients and 1 % duty. The offline cold-start replay covers 63 / 128
at SF10 under each selector. [Capacity bound](../research/DUTY_LIMITED_MODE.md#iteration-077-eight-hour-capacity-bound)

The first field trial commands passed the host fixture checks. On-board
delivery, range and timing are NOT MEASURED. [Field trial](FIELD_TRIAL.md)

RF-envelope headroom is also NOT MEASURED (ERR-139, ADR-092).

**HARDWARE VALIDATION PENDING.** Release `0.3.0-alpha.1`
builds one wire-v7 image for every board (ADR-056), keeps the role and
credentials in a partition that the Arduino core never formats (ADR-057),
and resets a board whose loop stops for 5 s. None of these has run on the
boards yet. [Build record](BUILD_MEMORY.md)

Earlier wire-v7 images ran on the bench pair. Both roles loaded their
provisioned credentials, and the Gateway measured P-256 signing at
121.595 ms and 121.653 ms (ERR-075). The owner later reported one
accepted alpha.3 probe on the provisioned pair. A complete exchange with
the current image, Client verification time, stack and heap, radio
turnaround, coverage, power-loss recovery and NVS fault behavior remain
to be measured before a controlled pilot. Confirm the on-site RF profile
and the protection against restoring revoked credentials. The operator
reported SF adaptation through SF10 in an earlier two-board range trial
on a plaintext image.

| Claim | Verification |
|---|---|
| The test Client sends 32-byte encoded payloads at the default ceiling without serial input, and a retry sends the same ciphertext | Native tests over the production runtime and a fake radio check the requested size, the sealed DATA and the cached retry bytes. |
| Altered Beacon, Request, Grant, ACK and DATA packets are rejected | Native tests alter each packet type and every DATA byte, and try all short lengths. |
| A recorded Grant cannot activate a restarted Client, and a restarted Gateway rejects old Requests | Native tests with the production Gateway and Client state machines. |
| Missing, unreadable, wrong or revoked credentials keep the radio off or the Client out | Native tests with fake storage and wrong and revoked keys. |
| A Client resumes after a Beacon blackout, and eight Clients continue through Grant and bitmap loss | Native tests over a fake radio. |
| A slot whose sealing or radio preparation runs late is skipped without SET_TX | Native tests with a delayed clock and a fake radio adapter. |
| The firmware reservation equals the published v7 equations | Native tests check the microsecond values that the model computes from the published terms. The checker compares the protocol tables in both languages with the model. |
| One registry position cannot stop the rotation | A build-time assertion for one Client at 64 B and SF10, and native tests that compare its closed form with the firmware reservation for every SF and size. |
| With random loss, loop stalls, resets and SF changes, no two packets overlap, every packet starts in its calendar slot, no ACK or MISSING result contradicts the Gateway, and no sample reaches the application twice | Randomized soak of the production state machines: 9 seeded runs, 664 simulated frames, 8 to 128 Clients. Model, not RF. |
| One Gateway serves all 128 registered Clients in turn | Production state machines over an ideal modeled channel. Every Client delivered once in the 43-frame sweep (645 s), with no MISSING or UNKNOWN result. Model, not RF. |
| After a Gateway start, every stationary Client delivers within 400 frames (100 min), including those that need SF10 | Stationary 128-Client soak: seed 42 in the native suite, and the opt-in sweep over seeds 41–48 with two ADR rules (iteration 061). The last first delivery came at frame 310 (ERR-095, ERR-117, ADR-060, ADR-078). Model, not RF. |
| A Grant that the Gateway fails to send cannot reset an active Client's SF search | Native test with missed Grant slots during an SF9 search (ERR-093). |
| A Gateway loop stall across a receive slot does not move the SF, a lower-SF trial without a receipt returns to the confirmed SF, and a Client that loses contact during a downshift trial resumes at its confirmed SF | Native tests over the production state machines (ERR-050, ERR-059, ERR-053). Each test fails when its rule is removed from the source. |
| The role record settings reach the radio, schedule and sample path. Schemas 1 and 2 load with RF disabled. Invalid or newer records keep RF disabled | Native tests of the codec (golden vectors shared with the provisioning tool, a seeded round-trip property), the console, the SX1262 adapter and the runtime boot paths (ADR-063). |
| Every payload ceiling from 1 to 64 B serves all 128 registry positions once per sweep at each DATA SF | Native test over the production selector and the firmware reservation. Model, not RF. |
| Firmware modules depend only downward, without cycles, and SDK headers stay in adapters | `tools/test_architecture.py` over the include graph (ADR-064). |
| A role record without a valid regional RF profile never transmits; every transmission is admitted by one airtime accountant; a reset cannot reopen a budget; a network the profile cannot carry is refused | Native tests of the profile checks, the accountant, frame admission and schedule feasibility, with red runs (ERR-101, ADR-065, ADR-066). The `ID_920_923` limits were checked against the official documents. Bench values NOT MEASURED. |
| Delivery stages are separate, an ACK never means storage, the application queue is bounded, records reach the application once, and resets and radio faults recover with bounded backoff | Native suites `test_delivery`, `test_recovery` and `test_fault_injection` with mutation runs (ADR-067, ADR-068, ERR-104). |
| A replayed Beacon of a Client's session moves its calendar by at most 80 ms plus 100 ppm of the gap; Requests to an unconfirmed session back off | Native tests replay a missed Beacon 6 s, 1 s, just past the bound and 30 ms later, replay 40 old-session Beacons and expire an anchor; the soak checks the lattice of every Beacon (ADR-069, ERR-103). An old-session replay still elicits backed-off Requests (ERR-105). The drift bound is NOT MEASURED. |
| Beacons of an older Gateway session are refused across resets of either side | Native tests number Gateway sessions through resets, failed saves and an exhausted counter, keep a Client's floor across a reset, and replay 40 old-session Beacons to a reset Client; the stress run replays Beacons of every session (ADR-071, ERR-105). |
| Installation refuses a changed image, an older or foreign generation and a revoked Client registered again | Python tests of the generation manifest, its lineage and the installer checks (ADR-072). |
| A stuck or biased entropy source keeps the radio off, signatures match RFC 6979, and every parser refuses or round-trips hostile input | Native known-answer tests (RFC 6979, RFC 4231, RFC 3610, RFC 5869), an entropy test and the seeded `test_fuzz` suite, under ASan and UBSan in CI since iteration 060, with libFuzzer targets for the codec, role record and console (ADR-073, ADR-077). [Threat model](THREAT_MODEL.md) |
| A Request has the margin of the DATA it schedules, and a Client that only SF10 reaches can join | Native tests with an SF10 Client whose SF9 Requests stop reaching the Gateway and a Client beyond the SF9 uplink from the start; codec and calendar tests (ADR-070, ERR-102). Model, not RF. |
| Every group of either selection rule fits its frame, names registered IDs in increasing order and keeps each position's Request SF; the freshness rule polls every position again within `2 × sweep + N − 1` sent frames | `test_scheduler`: 4,000 random registries, SFs, boosts and histories; a hostile half-idle mix of 40 positions over 3,000 turns (worst gap 42 against a bound of 81); round-robin order with equal demand after 90 turns (ADR-075). Model, not RF. |
| A `LATEST_VALUE` queue sends the newest value it holds when a roster turn starts | `test_delivery` and its reference model; end to end, the fast Clients' time above twice their period fell from 1.000 to 0.351 under the rotation (ERR-109). |
| No log line carries credential or payload bytes | Native test of status, configuration, probe, delivery, retry and link-sample output on both roles against the fixture keys and sample bytes. |
| The SF build options behave as documented and leave the default unchanged | `test_adr_policy` and `test_secure_link` run once with the defaults and once with every SF option. |
| Credentials survive a format of the default `nvs` partition | The firmware opens only `alora_nvs` (ADR-057). A native test runs the production `Preferences` adapter over a host stand-in and checks that every open names `alora_nvs` and that a record in the default `nvs` is ignored. The installer's host tests cover an empty, foreign and occupied target, readback, migration and replacement. Physical test pending (B6). |
| A stopped loop resets the board | The runtime enables the task watchdog at the end of setup and reports it. Native tests check that it starts after the radio start, also when the radio fails (ERR-098). The reset itself is NOT MEASURED (B6). |
| The capture tools record nine streams and join them into one row per Client per frame | Simulated serial ports and synthetic logs. |
| Two clean builds of one commit give the same firmware image | Main Nightly 48797063502 verified this on `b352003`. The release gate requires a successful Nightly for its exact tag commit. |

[Capacity tables](SCHEDULED_LINK.md#frame-capacity) · [Build and test records](BUILD_MEMORY.md) · [Requirements, failure modes and readiness](ASSURANCE.md)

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
a new Gateway session stays silent for one superframe first.
[Failing run](../../logs/test/iteration-046-red-restart.log)

The soak also showed a fairness limit when a Client keeps a higher-SF
reservation until it locks a lower SF, which takes six consecutive clean
first-attempt deliveries and enough SNR margin. In the fixed eight-Client
roster of wire v5, seed 6 kept one Client at SF9 in 28 of the 38 frames
after its need fell to SF7, and peers that needed SF9 were refused for
budget (ERR-092). The build option `ADAPTIVE_LORA_EARLY_DOWNSHIFT`
shortens that wait. [Trace](../../logs/test/iteration-046-soak-trace.log)

The soak runs the full registry of 128 Clients with one Gateway. On an
ideal channel every registry position delivered once per 43-frame sweep
(645 s) at SF7 with 32 B samples. A second case draws stationary Clients
whose DATA needs SF7 to SF10 (55%, 20%, 17% and 8%), with 4% control and
6% DATA loss and loop stalls. Each review of a Client is one sweep of
45–60 frames.

With the iteration 049 policy, 62 of 512 Clients in seeds 41–44 had not
delivered 200 frames after the Gateway start. A Client that needed SF10
and lost one SF10 Grant rolled back to SF7, which had already failed for
it, and waited six sweeps. ADR-060 fixes the start of a session without
using the uncalibrated Request-to-DATA SNR offset: a budget-limited trial
waits for its next group, a session with a thin margin climbs after one
miss, and an unconfirmed SF10 loss keeps the trial while the session has
not delivered. In the opt-in sweep over seeds 41–44 and two ADR rules
every Client delivered within 321 frames (80 min). The native suite
asserts all 128 Clients of seed 42 within 400 frames.
[Native](../../logs/test/iteration-051-native.log) ·
[Sweep](../../logs/test/iteration-051-soak-128.log)

## Experimental ADR model

`python tools/adr_sim.py --seed 42` ran 128 paired trials of 480 frames
per scenario, rate and rule. The model assumes one Client, perfect SF9
control, independent per-attempt interference and a provisional decode
curve. Loss is measured after up to four DATA attempts.

| Selected model scenario | Fixed SF7 | Delivery window | EWMA | Kalman |
|---|---:|---:|---:|---:|
| 20% independent interference, time above reference SF | 0% | 78.54% | 0.06% | 0.06% |
| Same case, final loss | 0.179% | 0.174% | 0.179% | 0.179% |
| 9 dB blockage with 10% interference, mean time to reference SF | Never reached | 44.2 s | 64.2 s | 64.2 s |
| Same blockage case, final loss | 32.196% | 0.430% | 0.597% | 0.597% |
| Same blockage case, mean attempts per report | 2.057 | 1.130 | 1.177 | 1.177 |

The reference is the lowest SF that meets the model's provisional 50%
decode threshold. Each policy starts the synthetic blockage with fresh
state at SF7, and the decode curve stays fixed when a policy threshold
changes. In these cases, the experimental rules spent less time above
the reference SF and reached it later after blockage. Calibrating the
Request-to-DATA SNR offsets requires matched field runs.

In the same blockage case, lowering only the policy thresholds by 2.5 dB
raised the mean response to 51.2 s for the delivery window and 75.8 s for
EWMA and Kalman. All 128 trials per rule reached the reference SF. The
shift equals one step between the provisional SF thresholds. The model
assumes ideal control. The one-miss climb of ADR-059 shortened the
blockage reaction from 59.2 s, 81.1 s and 81.1 s and lowered the loss
from 0.618% and 0.802%. The interference rows are unchanged.
[Model output](../../logs/test/iteration-051-models.log)

## Papers and comparison runs

[Research-to-code map](../research/ALGORITHM_TRACEABILITY.md) ·
[Paper references and figure sources](../references/README.md)

| Use | Build | Reported in status |
|---|---|---|
| Field test and factory image | `heltec_wifi_lora_32_V3_secure` | `adr_rule=LEGACY`, `adr_options=none` |
| Matched fixed-SF7 Gateway | `ADAPTIVE_LORA_FIXED_SF_COMPARISON` | `adr_rule=FIXED_SF` |
| EWMA or Kalman Gateway | `ADAPTIVE_LORA_ADR_RULE=1` or `2` | `adr_rule=MARGIN_EWMA` or `MARGIN_KALMAN` |
| SF policy experiments | `ADAPTIVE_LORA_REQUEST_SF_START`, `ADAPTIVE_LORA_EARLY_DOWNSHIFT`, `ADAPTIVE_LORA_SF10_RETRY` | `adr_options` |

Each comparison changes only the Gateway image. Keep the Clients, antenna
placement, offered load and route fixed between runs.
[Build options](BUILD_OPTIONS.md) The earlier plaintext images (HELLO/ACK
wire v1, one-Client TDMA v2, fixed-SF7 v3, fixed-roster v5 and plaintext
rotation v6) and their results remain in the tag `v0.2.0-alpha.7` and in
the build memory.

<a name="research-target-for-70-clients"></a>

## Extended Client capacity

The scheduler supports 128 registered Clients. With a 32 B ceiling and schedule revision 4, a frame fits three Clients at DATA SF7, two at SF8 or SF9, or one at SF10 in homogeneous groups. The [frame capacity table](SCHEDULED_LINK.md#frame-capacity) includes signing, verification and the security fields.

The 5–10 minute objective is a service interval. At 128 registered Clients, one sweep takes 645 s with every Client at SF7 and 960 s at SF8 or SF9, so it exceeds 10 minutes at that size in every homogeneous SF case. [Rotation table](SCHEDULED_LINK.md#rotating-schedule)

A delivered report additionally requires SF9 control coverage, successful DATA and the relevant feedback. Measure the longest gap for each node and report the conditions behind any missed deadline.

1. Capture repeated runs with 1, 4 and 8 physical Clients and one Gateway. Record first-attempt and final delivery, retransmissions, shared-retry use, SF changes, timing faults, reset recovery and per-Client arrival gaps. Keep sampling timestamps if reporting age of information.
2. Calibrate the shared-channel experiment with matched captures. Report per-Client gaps and confidence intervals across repeated runs before drawing conclusions at 70–128 nodes.
3. Measure frame margins, Gateway TX airtime and cryptographic processing on both roles. Verify physical credential installation, migration, reset and NVS fault recovery. A single Gateway failure interrupts service.
4. Compare against matched scheduling and contention baselines before making a capacity claim. Record the antenna pattern and traffic assumptions. Directional coverage from a Moxon and concurrent reception on a concentrator describe different deployment conditions.
5. Compare `ADAPTIVE_LORA_EARLY_DOWNSHIFT` with the default for reservations that outlast the need (ERR-092). Compare the worst per-Client gap and the number of SF changes in the seeded soak, then in matched field runs.
6. Measure the first-delivery time after a Gateway start (ERR-095, ADR-060) in matched field runs with stationary and moving Clients. Calibrate the Request-to-DATA SNR offset before evaluating `ADAPTIVE_LORA_REQUEST_SF_START` again.

## Secure rotation experiment

`python tools/secure_rotation_model.py --seed 42 --frames 5760` uses the production selector, airtime equations and ADR rules with a modeled channel. The same per-node draws are generated for every policy, regardless of which Clients are scheduled. SNR differs by node and changes under periodic blockage. A two-state shared interference process correlates losses across a frame. Beacon, Request, Grant, DATA and each feedback window have separate decode draws. The model uses one fresh report per scheduled opportunity and ideal software timing. Its assumptions need field calibration.

| 128-Client case | Maximum service gap | Median delivery gap | 95th percentile | Maximum observed delivery gap |
|---|---:|---:|---:|---:|
| Fixed SF7 | 645 s | 645 s | 2,580 s | 51,600 s |
| Delivery window | 1,110 s | 1,050 s | 2,925 s | 8,610 s |
| EWMA | 930 s | 870 s | 2,520 s | 8,145 s |
| Kalman | 930 s | 870 s | 2,520 s | 10,935 s |

The gaps above are between Gateway deliveries on the same Client, with
the ADR-060 default. The model's Clients move and see periodic blockage.
Over seeds 41–48 the new default changed the deliveries by −0.6%, +0.0%
and −0.5% for the delivery window, EWMA and Kalman, and lowered the mean
maximum observed gap of the delivery window from 9,947 s to 9,789 s and
of EWMA from 9,578 s to 9,034 s. The Kalman mean rose from 9,009 s to
9,154 s. This is not a regulatory or physical result, and the
[iteration 038 output](../../logs/test/iteration-038-rotation-model-final.log)
keeps the earlier table.

With seed 42 each option changed the 128-Client gaps as follows
(median, 95th percentile and maximum observed delivery gap):

| Option | Delivery window | EWMA | Kalman |
|---|---|---|---|
| Default | 1,050 / 2,925 / 8,610 s | 870 / 2,520 / 8,145 s | 870 / 2,520 / 10,935 s |
| Request SF start | 1,035 / 3,000 / 10,725 s | 885 / 2,655 / 10,800 s | 900 / 2,610 / 10,185 s |
| Early downshift | 1,050 / 2,925 / 8,610 s | 900 / 2,655 / 11,100 s | 930 / 2,640 / 11,445 s |
| SF10 retry | 1,050 / 2,925 / 8,610 s | 870 / 2,520 / 8,145 s | 870 / 2,520 / 10,935 s |

Over seeds 41–48 the request-margin start cost 2.4–3.8% of the
deliveries in this model, because a session that starts above its need
stays there until the slower downshift (ADR-060). It stays off by default.
[Model output](../../logs/test/iteration-051-models.log)

## Freshness-aware group selection

`ADAPTIVE_LORA_SCHEDULER=1` selects the freshness rule (ADR-075); the
rotation stays the default. Over the production state machines, with two
Clients reporting every 30 s and eight every 300 s, the mean normalized
age was 0.654 and 0.671 for seeds 11 and 12 against 0.843 and 0.842 for
the rotation, and the fast Clients spent no time above twice their period
against 0.351 and 0.356 of the time.
[Log](../../logs/test/iteration-058-review-native.log)

`python tools/freshness_model.py --seeds 1-20` runs eight policies over
54 scenarios: 16, 64 and 128 Clients, no duty rule or the 1 % rule of
`ID_920_923`, four reporting mixes and two SF mixes. The selectors,
calendar, airtime equations, retry masks and airtime accountant are
production code; the channel, the sources and the timing are modeled.
Against the rotation, the freshness rule lowered the mean normalized age
in 46 of the 48 scenarios with the fixed queue handoff, each with a
paired 95 % interval below zero, in both halves of the seeds, and stayed
within 4.7 % of the best policy in every scenario; the rotation was up to
39.9 % worse than the best. With 16 Clients and light Poisson load its
mean age was 1–2 % higher, and under deep duty-cycle saturation a
Max-Age policy did up to 3 % better. Under `ID_920_923` the Gateway
sends 10–14 frames per hour and no rule keeps 64 or 128 Clients fresh.
These are model results, NOT MEASURED on air.
[Freshness scheduling](../research/FRESHNESS_SCHEDULING.md) ·
[Report](../../logs/test/iteration-058-freshness-final-report.txt)

Iteration 087 derives a closed form for the rotation and compares both
rules on the same rows. The closed form has a median error of 5.3 %.
Under the 1 % limit with 64 or 128 Clients the freshness rule lowers the
age by 18.8 to 25.6 %, and its learned demand weight did not help there.
[Comparison](../research/SCHEDULER_COMPARISON.md)

## Experiment framework

Iteration 059 added a preregistered experiment framework (ADR-076):
a MODEL engine over the production SF rules, selectors, calendar and
airtime accountant, HOST_SM scenarios over the production state
machines, paired statistics with precision-based replication, and a
[claim-to-evidence matrix](../research/CLAIMS.md). 43,610 MODEL runs and
240 HOST_SM runs compared eight SF policies and eleven access policies,
including fixed SF7–SF10, the three production SF rules, a deadline
baseline, a fairness baseline with provisioned periods and an adapted
contention baseline. The freshness rule had a lower normalized age than
the rotation in 16 of 17 feasible scheduling scenarios and in every SF,
robustness and validation scenario; it was higher under a 10 % model
duty budget. With provisioned periods a normalized-age rule matched or
beat it for periodic traffic, and the contention baseline beat every
scheduled rule under a duty cycle. Model and host results only; bench
procedures are NOT MEASURED.
[Results](../research/EXPERIMENT_RESULTS.md) ·
[Procedures](EXPERIMENT_PROCEDURES.md)

## Past work

[Earlier manuals, hardware checks and test plans](https://github.com/gedxxe/Adaptive-LoRa/tree/4ab3655dc8ca3b7f9ddc382d8ebeeeadceb6d2c7/docs).
This pinned Git snapshot keeps the documents from before consolidation.
The project also keeps its [build log](BUILD_MEMORY.md),
[decisions](DECISIONS.md) and [error log](ERROR_LOG.md). The
[log index](../../logs/README.md) explains which files are historical.
