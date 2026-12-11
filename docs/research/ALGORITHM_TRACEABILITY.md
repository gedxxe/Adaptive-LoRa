# Research-to-code map

Adaptive-LoRa models one half-duplex SX1262 as a serial resource.
Its [firmware](../en/SCHEDULED_LINK.md#airtime-and-slot-budget) checks
each SF increase against airtime reserved for the full roster, including
retry slots. The [references](../references/README.md) give the context
for testing that policy.

| Reference | Relevant mechanism | Boundary in this project |
|---|---|---|
| **TS-VP-LoRa**, §§3.1–3.3 | Beacon synchronization and scheduling by payload length. | The project uses per-frame Request/Grant and serial DATA slots. The paper assigns slots using payload ranges and also studies parallel SF planes and channel hopping. |
| **LoRaHART**, §§3, 5–6 | Multicast ACK and in-frame recovery. | The project uses deterministic retry grants and serial RX/TX. LoRaHART studies concentrator scheduling and contention-based recovery. |
| **ATS-LoRa**, §III | Comparative study of autonomous frame sizing and geographic groups. | Context for future comparison. Geographic grouping and autonomous frame sizing are absent from the firmware. |
| **Soy**, §§3–4 | Choose an SF sufficient for link quality. | The paper uses local downlink RSSI. The Gateway uses uplink observations and limits each SF probe by the airtime reservation. |

[Architecture](figures/adaptive-architecture.svg) · [Frame sequence](figures/adaptive-frame.svg) · [Group rotation](figures/rotation.svg)

[Algorithm 1 (Gateway scheduling)](../../README.md#algorithm-1-gateway-scheduling)
and [Algorithm 2 (Client delivery)](../../README.md#algorithm-2-client-delivery)
show where wire v7 checks authentication in the exchange. The
[secure link](../../src/app/secure_link.cpp) implements the checks and
caches ciphertext for retries.

## Contributions and evidence

| Contribution | Evidence class and status | Publication gap |
|---|---|---|
| Gateway session lattice with ordered sessions, confirmed anchors and a rule for replacing a stale unconfirmed anchor | Native tests of the production state machines cover replay, re-anchoring and launch timing. [Wire v7 tests](../../test/test_secure_link/test_main.cpp) · [Anchor decision](../en/DECISIONS.md#adr-079--unconfirmed-beacon-anchors-give-way-to-earlier-live-frames) | Measure drift, IRQ timing and restart recovery with two boards. The relative drift allowance is a design assumption. |
| Airtime-accounted single-radio TDMA with per-position DATA SF and announced SF10 Request boost | Analytical slot budget and native tests verify serialized slots, airtime admission and announced Request SF. [Slot budget](../en/SCHEDULED_LINK.md#airtime-and-slot-budget) · [Radio driver tests](../../test/test_radio_driver/test_main.cpp) · [Production soak](../../test/support/soak_network.h) | Measure occupied airtime, SF retune and RX re-arm. Measure Request and DATA coverage independently. |
| Learned freshness scheduling with a forced-revisit bound in completed Beacon turns | Native scheduler tests exercise overdue ordering and feasible packing. The paired MODEL study compares normalized age against rotation. The firmware option is off by default. [Scheduler tests](../../test/test_scheduler/test_main.cpp) · [Scheduling results](EXPERIMENT_RESULTS.md#scheduling-model) | Compare delivered age and revisit times on hardware at matched load. Duty deferral can extend wall-clock gaps. |
| ADR-081 qualifies an SF10 Request before it starts an SF10 DATA trial | Native regressions exercise a strong idle Client and a weak Client under the same boost mechanism. [ADR-081](../en/DECISIONS.md#adr-081--a-boosted-request-with-an-sf9-margin-keeps-the-sessions-sf) · [Wire v7 tests](../../test/test_secure_link/test_main.cpp) | Measure the Request margin near the SF9 decision threshold and measure first delivery after idle periods. |
| Preregistered paired MODEL and HOST_SM evaluation | Archived MODEL and HOST_SM results keep policy comparisons and evidence classes separate. The claim matrix records which contrasts have partial evidence. [Evaluation protocol](../en/DECISIONS.md#adr-076--experiment-framework-and-evaluation-protocol) · [Run artifacts and results](EXPERIMENT_RESULTS.md) · [Claim matrix](CLAIMS.md) | Calibrate the modeled channel and timing with measured traces. Repeat matched policy comparisons on hardware before attributing an effect to RF behavior. |

## Check the results

- [Runtime tests](../../test/test_runtime/test_main.cpp) cover provisioning,
  status, the loop watchdog, serial input, reboot and display gating.
- [SF policy tests](../../test/test_adr_policy/test_main.cpp) cover the three
  rules, trials, receipts, rollback, cooldown and the SF build options.
- [Progress](../en/PROGRESS.md) lists build, host and physical test status.
  The [assurance page](../en/ASSURANCE.md) maps each requirement to its
  code, tests and evidence class.
- [Rotation tests](../../test/test_rotation/test_main.cpp) run the production
  selector across 1–128 logical IDs and the registry ID mapping.
- The [randomized soak](../../test/support/soak_network.h) runs the
  production state machines for 8 to 128 Clients with loss, loop stalls,
  resets and SF changes. It checks that no packets overlap, that every
  packet starts in its calendar slot, that Beacons start on the session
  lattice and Requests at their roster SF, and that ACK and MISSING results
  agree with what the Gateway accepted.
- [Wire v7 tests](../../test/test_secure_link/test_main.cpp) exercise signed
  control, the Request challenge, encrypted DATA, replay, launch deadlines,
  off-roster waiting and ADR integration with the production state machines
  and Mbed TLS.
- [Protocol reference](../en/SCHEDULED_LINK.md) contains the wire layout,
  slot calculation, retries and the live [SF review](../en/SCHEDULED_LINK.md#adaptation-and-recovery).
  The [offline evaluator](../../tools/adr_shadow.py) uses its own window
  parameters for capture analysis.
- The [Gateway ADR policy](../../src/app/adr_policy.cpp) uses Request
  margin for normal SF increases and keeps an independent receive miss
  window per Client. An observed primary miss can still inform the
  budgeted search during a frame timing fault. All increases have a
  deadline and use extra airtime temporarily until a valid Request
  echoes a matching ACK. The default uses a short delivery window. EWMA and Kalman also
  model forecast margin and decayed loss evidence. The
  [seeded model](../../tools/adr_sim.py) shares their decision code and
  keeps its provisional decode curve independent of the policy threshold.
  It assumes ideal control and independent per-attempt interference.

## Close the research gaps

1. Test whether SF admission preserves peer slot availability and improves
   delivery. Compare adaptive and fixed SF under matched period, control SF,
   load and retry policy using the [matched SF7 Gateway](../en/BUILD_OPTIONS.md#build-an-option-image).
   Count an unobserved Gateway receive window separately from RF loss.
2. Test whether the serial airtime model predicts the occupied frame. Measure
   packet duration, SX1262 retune and RX re-arm, then explain residuals by
   host timing, transition time and clock error.
3. Compare the shared retry pool with a contention baseline on the same
   radio. Quantify control overhead against persistent slots for periodic
   traffic. Report delivery gaps and uncertainty by Client and test run.

For the [extended capacity study](../en/PROGRESS.md#extended-client-capacity),
measure a physical subset and model grouped traffic. The research question
is where one serial radio meets a specified delivery interval, including
control, authentication overhead and retries.
The model charges all four feedback windows. A shorter exchange would
have to preserve recovery after a missed bitmap before it could claim
those saved slots. Measure Gateway TX airtime separately from the full
frame reservation when comparing regulatory limits or energy.

The [secure rotation experiment](../en/PROGRESS.md#secure-rotation-experiment)
applies common channel draws across policies. It includes control losses,
shared interference and heterogeneous SNR. Use it to compare simulated
delivery gaps alongside the airtime-only sweep times.

The [Iteration 019 audit](ITERATION_019_AUDIT.md) records the earlier
single-Client work. The [figure register](../references/FIGURE_SOURCE_REGISTER.md)
documents provenance and reuse terms.
