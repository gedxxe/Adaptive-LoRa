# Protocol and equations

[Home](../../README.md) · [Setup and field test](BENCH_RUNBOOK.md) · [Build options](BUILD_OPTIONS.md) · [Results](PROGRESS.md) · [简体中文](../zh-CN/SCHEDULED_LINK.md)

## Wire format

![Order of control, DATA and retry slots on the single radio](../research/figures/adaptive-frame.svg)

The firmware has one wire profile, wire v7 with schedule revision 4.
Every board in a network runs the same image. The inner frame uses
little-endian fields in a 28-byte header and a 96-byte maximum. The
header carries the network, source, destination, sender boot ID, frame
ID, sequence and schedule version. The Gateway sends control frames to
the group. Requests and DATA go to the Gateway. The
[security envelope](#secure-wire-v7) wraps each inner frame.

| Frame | Sender | Inner body after the header |
|---|---|---|
| Beacon | Gateway | Period in µs (u32), roster count (u8), then node ID (u16) and byte limit (u8) per Client. Bit 7 of the byte limit marks a position that sends its Request at SF10. |
| Request | Client | Gateway boot ID (u32), requested bytes (u8), last ACKed frame in this session (u32, zero if absent) |
| Grant | Gateway | Count (u8), then granted bytes (u8), Client boot ID (u32) and DATA SF (u8) per entry |
| DATA | Client | Gateway boot ID (u32), then the granted application bytes |
| ACK bitmap | Gateway | Count, accepted mask and retry mask (u8 each), then one u32 Client boot ID per position. Unaccepted entries carry zero. |

Empty Grant entries carry length `0xFF` and zero boot ID and SF. The
codec checks length, wire version, network, destination, and payload
shape. The runtime also checks the current frame, the expected session
IDs, the Grant and the receive window. Beacons, Grants and bitmaps use
the control SF. A Request uses the control SF, or SF10 when the Client's
DATA SF is SF10 or the Gateway opened an SF10 Request slot for a silent
position (ADR-070). DATA uses the granted SF for both its first
transmission and retries. The
wire version and schedule version in the authenticated header keep
images with a different schedule out of the network. Releases before
`0.3.0` also built wire v1, v2, v3, v5 and v6 comparison images. They
remain in the Git tag `v0.2.0-alpha.7` (ADR-056).

## Airtime and slot budget

One symbol has one meaning on every current page. Decision, error and build
records keep the symbols of their time. $`L`$ counts
all bytes that go to the LoRa modem before its PHY header and CRC, $`s`$ is
the spreading factor and $`B`$ the channel bandwidth in Hz. The numbers in
the symbol count are those of the SX1261/2 datasheet, section 6.1.4, for
SF7 to SF12. [Semtech LoRa Calculator](https://www.semtech.com/design-support/lora-calculator)

```math
\begin{aligned}
T_{\mathrm{sym}}(s)&=\frac{2^{s}}{B},\\
n_{\mathrm{code}}(L,s)
  &=\max\!\left(0,\left\lceil
     \frac{8L-4s+28+16\,u_{\mathrm{CRC}}-20\,u_{\mathrm{IH}}}
          {4\,(s-2\,u_{\mathrm{DE}})}
     \right\rceil\right).
\end{aligned}
```

```math
\begin{aligned}
n_{\mathrm{sym}}(L,s)
  &= n_{\mathrm{pre}}+n_{\mathrm{sync}}+n_0+c\,n_{\mathrm{code}}(L,s),\\
T_{\mathrm{air}}(L,s)
  &= n_{\mathrm{sym}}(L,s)\,T_{\mathrm{sym}}(s).
\end{aligned}
```

| Symbol | Meaning | Current profile or formula coefficient |
|---|---|---|
| $`u_{\mathrm{CRC}}`$, $`u_{\mathrm{IH}}`$, $`u_{\mathrm{DE}}`$ | Flags, 0 or 1: PHY CRC, implicit header, low-data-rate optimization | 1, 0, 0 for this SF range |
| $`n_{\mathrm{pre}}`$, $`n_{\mathrm{sync}}`$, $`n_0`$ | Programmed preamble symbols, fixed synchronization suffix, baseline payload symbols | 8, 4.25, 8 |
| $`c`$ | Symbols per coding group, the denominator of the LoRa coding rate | 5 for CR 4/5 |
| $`B`$, $`s_{\mathrm{c}}`$, $`s_i`$ | Bandwidth, common control SF, per-Client DATA SF | 125 kHz, SF9, SF7–SF10 |
| $`s_i^{\mathrm{R}}`$ | Request SF of roster position $`i`$ | $`\max(s_{\mathrm{c}},s_i)`$, or SF10 for a silent position |

![Time on air of one packet at SF7 to SF10 against its length](../research/figures/airtime.svg)

$`\mathcal{S}_k`$ is the roster that the Beacon advertises. Its size $`\lvert\mathcal{S}_k\rvert`$
includes idle Clients with Request windows. Use $`\mathcal{G}_k=\mathcal{S}_k`$ and each
payload ceiling $`\ell_i`$ when reserving airtime. For the active
schedule, $`\mathcal{G}_k`$ contains only granted Clients and $`\ell_i`$ is
the granted length. $`\mathcal{G}_k^{*}`$ contains up to $`G_{\mathrm{r}}`$ of the
longest slots in $`\mathcal{G}_k`$.

```math
\begin{aligned}
L_{\mathrm{o}} &= L_{\mathrm{hdr}}+L_{\mathrm{sess}}+L_{\mathrm{tag}},\\
T_{\mathrm{slot},i} &= T_{\mathrm{air}}(\ell_i+L_{\mathrm{o}},\,s_i)+\delta,\\
T_{\mathrm{data}} &= \sum_{i\in\mathcal{G}_k}T_{\mathrm{slot},i},\\
T_{\mathrm{retry}} &= \sum_{i\in\mathcal{G}_k^{*}}T_{\mathrm{slot},i}.
\end{aligned}
```

```math
\begin{aligned}
T_{\mathrm{req}} &= \delta_{\mathrm{req}}
    +\sum_{i\in\mathcal{S}_k}(T_{\mathrm{R},i}+\delta)+\delta,\\
T_{\mathrm{fb}} &= (N_{\mathrm{r}}+1)\,T_{\mathrm{A}}+\delta_{\mathrm{first}}
    +N_{\mathrm{r}}(\delta_{\mathrm{before}}+\delta_{\mathrm{after}})
    +\delta_{\mathrm{last}}+\delta_{\mathrm{close}},\\
T_{\mathrm{ctrl}} &= T_{\mathrm{B}}+T_{\mathrm{req}}+T_{\mathrm{G}}
    +T_{\mathrm{fb}}+2\,\delta_{\mathrm{sign}}.
\end{aligned}
```

```math
T_{\mathrm{res}}=T_{\mathrm{ctrl}}+T_{\mathrm{data}}
+N_{\mathrm{r}}\,T_{\mathrm{retry}}+T_{\mathrm{tail}}
\le T_{\mathrm{frame}}.
```

$`T_{\mathrm{B}}`$, $`T_{\mathrm{G}}`$ and $`T_{\mathrm{A}}`$ are the
airtimes of one Beacon, Grant and bitmap at $`s_{\mathrm{c}}`$, and
$`T_{\mathrm{R},i}`$ is the airtime of position $`i`$'s Request at
$`s_i^{\mathrm{R}}`$, using the complete on-air sizes in the
[security envelope](#secure-wire-v7). $`T_{\mathrm{req}}`$ includes
the Request windows and the gaps before those windows and the Grant.
$`T_{\mathrm{fb}}`$ covers all feedback frames, the gap before the
first DATA round, the gaps around the retry rounds, the gap before
the final bitmap and the closing guard. The [timing budget](#schedule-timing)
gives each gap. The Gateway uses the inequality before accepting a
higher-SF reservation. Lower-SF trials retain the previous reservation.

| Symbol | Meaning | Value |
|---|---|---|
| $`L_{\mathrm{hdr}}`$, $`L_{\mathrm{sess}}`$, $`L_{\mathrm{tag}}`$ | Frame header, Gateway boot ID in DATA, DATA authentication tag | 28 B, 4 B, 16 B |
| $`\lvert\mathcal{S}_k\rvert`$, $`\ell_i`$ | Clients per frame and per-Client payload ceiling | At most 8. The ceiling is provisioned from 1 to 64 B, the inner codec limit, and is 32 B by default. |
| $`N_{\mathrm{r}}`$, $`G_{\mathrm{r}}`$ | Retry rounds and shared retry slots per round | 3 rounds, up to 4 slots |
| $`\delta`$, $`T_{\mathrm{tail}}`$, $`T_{\mathrm{frame}}`$ | Request and DATA slot guard, end reserve, superframe period | 160 ms, 300 ms, 15 s |

**Gateway start and restart.** A new Gateway session listens for
$`T_{\mathrm{frame}}+\delta`$ before its first Beacon. After a reset the
Gateway cannot see the calendar it announced earlier, and Clients keep
following that calendar until it ends. A Client also treats a Beacon from
a new session as stale until $`T_{\mathrm{frame}}+\delta`$ after the last
Beacon it accepted. The wait, 15.16 s, keeps a restart free of collisions
with the previous calendar and makes the first new Beacon usable. The
display may work during the wait.

**Beacon lattice (ADR-069).** Frame $`k`$ of a session belongs to the
lattice point $`t^{\mathrm{L}}_k=t^{\mathrm{L}}_1+(k-1)\,T_{\mathrm{frame}}`$. The frame ID
advances at every lattice point, also when the airtime budget defers the
frame or no group fits, so it counts session time. The Gateway signs the
Beacon 220 ms before $`t^{\mathrm{L}}_k`$ and starts it within 60 ms after. A Client
predicts the start of Beacon $`k`$ from the last Beacon $`k_0`$ it
accepted in that session and accepts it only if

```math
\left|t_k-\bigl(t_{k_0}+(k-k_0)\,T_{\mathrm{frame}}\bigr)\right|
\le \varepsilon_0+\rho\,(k-k_0)\,T_{\mathrm{frame}},
```

with $`\varepsilon_0=80`$ ms (launch spread and receive timestamp) and
$`\rho=100`$ ppm, an assumed clock error that is NOT MEASURED. The check runs
before the signature check. A missed Beacon replayed later therefore
moves a Client's calendar by at most that bound (ERR-103). After an hour
without an accepted Beacon the anchor expires, so a larger clock error
cannot lock a Client out for longer. A Beacon never starts before its
lattice point, so an anchor that no Grant has confirmed gives way to a
newer frame that starts earlier than the anchor predicts by more than the
bound: such an anchor came from a stale copy, for example the first
Beacon after a reset. A Beacon that replaced an anchor, and the first
Beacon of the floor's session after a reset, only anchor the Client; it
sends its Request after the next Beacon lands on the lattice (ADR-079,
ERR-119).

### Schedule timing

The Gateway measured 121.595 ms to seal a Beacon on the Heltec. The
200 ms signing allowance rounds that measurement plus 50% headroom up to
the next 40 ms. The 300 ms Client verification allowance covers twice the
measured signing time with headroom and still needs physical verification.

| Timing term | Schedule revisions 3 and 4 |
|---|---:|
| Retune lead | 20 ms |
| Beacon signing lead before its lattice point | 220 ms |
| Beacon launch window after its lattice point | 60 ms |
| Beacon freshness bound $`\varepsilon_0+\rho\,(k-k_0)\,T_{\mathrm{frame}}`$ | 80 ms + 100 ppm |
| Request and DATA launch window $`\delta_{\mathrm{tx}}`$ | 60 ms |
| Request and DATA slot guard $`\delta`$ | 160 ms |
| Receive half-window $`\delta_{\mathrm{rx}}`$ | 80 ms |
| Signed Beacon, Grant and ACK launch window | 220 ms |
| Maximum signed completion slip $`\delta_{\mathrm{sign}}`$ used for reservation | 240 ms |
| After actual Beacon or Grant completion, $`\delta_{\mathrm{req}}`$ and $`\delta_{\mathrm{first}}`$ | 340 ms |
| After nominal ACK completion, $`\delta_{\mathrm{after}}`$ and $`\delta_{\mathrm{close}}`$ | 580 ms |
| Gap before a bitmap, $`\delta_{\mathrm{before}}`$ and $`\delta_{\mathrm{last}}`$ | 160 ms |
| Frame end reserve $`T_{\mathrm{tail}}`$ | 300 ms |

Request and first DATA windows start from measured Beacon and Grant
completion. Retries use the fixed ACK calendar, so their guard includes
both the possible late ACK and time to verify it before retuning.
Admission reserves the full timeline, including all four feedback windows.
The receiver checks feedback against the window of the round carried in
the packet. Once authenticated, its radio completion timestamp lets the
Client skip expired rounds before applying the bitmap. It never infers a
retry slot from a missed bitmap.

For slot start $`t_{i,a}`$ and its launch allowance $`\delta_{\mathrm{tx}}`$, the
radio adapter checks $`t<t_{i,a}+\delta_{\mathrm{tx}}`$ after staging and
again after RF-switch preparation. A scheduled SET_TX disables RadioLib's
implicit GPIO wait around the SPI transfer. The driver handles completion
through terminal IRQs or the existing software timeout. If preparation
has used the remaining time, the slot is skipped. A BUSY indication at
dispatch returns an error without waiting for it to clear.
This check bounds the software dispatch decision. SPI service and radio
turnaround still need measurement. The SX1262 uses a separate TX hardware
timeout. If the loop polls after the software TX timeout, the driver still
recognizes TX_DONE when it has a captured IRQ from within the original
window and the chip reports TX_DONE without a timeout flag. Physical
retune time and drift still need measurement.
[Radio settings](../../include/radio_config.h) ·
[Airtime and sizes](../../src/common/protocol/multiclient_protocol.h) ·
[Slot scheduling](../../src/common/protocol/multiclient_protocol.cpp)

### Frame capacity

The reservation of the largest homogeneous group at 32 B splits into the
terms of $`T_{\mathrm{res}}`$ as follows. Times are seconds. Signed
Gateway control is the Beacon, Grant and four bitmaps. The last column
holds every guard, processing allowance and the end reserve.

| DATA SF | Clients per frame | Reservation | Signed Gateway control | Requests | Primary DATA | Retry DATA | Guards, processing and end reserve |
|---|---:|---:|---:|---:|---:|---:|---:|
| SF7 | 3 | 13.648 | 3.713 | 1.232 | 0.431 | 1.293 | 6.980 |
| SF8 | 2 | 12.664 | 3.611 | 0.821 | 0.513 | 1.539 | 6.180 |
| SF9 | 2 | 14.225 | 3.611 | 0.821 | 0.903 | 2.710 | 6.180 |
| SF10 | 1 | 12.994 | 3.426 | 0.739 | 0.862 | 2.587 | 5.380 |

Primary DATA is 3–7% of each reservation. A fourth SF7 Client would need
15.597 s. Guards and processing allowances set the group size more than
the payload does, so the signing, verification and turnaround times to be
measured under the [research plan](PROGRESS.md#extended-client-capacity)
decide how far the groups can grow. The values are arithmetic from the
published terms. The [model](../../tools/model_multiclient.py) and the
native tests compute the same reservation as the firmware.

SF10 gives 8.192 ms per symbol at BW125 and uses no LDRO. The longest
DATA packet, 112 B at SF10, takes 1.108 s, within the 2 s driver deadline.
SF11 and SF12 need LDRO and stay outside the firmware's DATA SFs; the
airtime engine in `include/lora_airtime.h` covers them and the whole
SX1262 parameter space, and `airAtSf` equals the closed form above for
the scheduled PHY. [RF profiles](RF_PROFILES.md#airtime-engine) The radio sends
Beacon, Request, Grant and ACK bitmaps at SF9. Both ends retune to the
granted SF for a DATA slot and return to SF9 for feedback. If control
reception is lost, the Client waits for a new valid Beacon and Grant. A
higher DATA SF extends only the DATA link.
[RadioLib SF limits](https://github.com/jgromes/RadioLib/blob/7.8.1/src/modules/SX126x/SX126x_config.cpp) ·
[RadioLib LDRO selection](https://github.com/jgromes/RadioLib/blob/7.8.1/src/modules/SX126x/SX126x_commands.cpp)

**Access rules.** Under a regional profile with a duty cycle the
Gateway starts a frame only when its budget holds the Beacon, Grant and
four bitmaps of the group, and a Client sends a Request only when its
budget holds the Request and four DATA attempts. Under `ID_920_923`, 1 %
per hour, one frame of three SF7 Clients needs 3.713 s of Gateway
transmission, so the frame rate is set by the budget rather than the 15 s
superframe. [Schedule feasibility](RF_PROFILES.md#schedule-feasibility)

## Rotating schedule

![One Gateway rotates through airtime-feasible groups, each using one frame](../research/figures/rotation.svg)

The Gateway credential record lists the registry: up to 128 Client keys
for consecutive usable IDs, skipping the Gateway ID. With Gateway 1 and a
full registry these are IDs 2–129. Only the current roster is on air, with
a separate Request and DATA opportunity per selected Client. The tuple
(network ID, Gateway boot ID, frame ID) identifies each group and
invalidates old Grants when a new Beacon is accepted.

The [selector](../../src/common/protocol/multiclient_protocol.cpp) takes
the longest prefix that fits, using the payload ceiling and the larger of
the Client's desired and reserved DATA SF. It reserves Beacon, Requests,
Grant, primary DATA, the longest eligible retry slots, feedback and
guards. When an entry cannot fit, it starts the next group. The build
checks that one Client with the largest payload at SF10 fits a frame
alone, so a single registry position cannot stop the sweep. A sweep ends
at the end of the registry and restarts at its first ID. The cursor
moves only on timely Beacon TX completion, so a Beacon that missed
its launch leaves the same group first for the next frame (ERR-120).
A Client outside the roster or missing the Beacon keeps its pending
sample. It can request service when it next hears its ID. A newer
`LATEST_VALUE` sample may replace the pending one before commitment.
Use an ordered queue for history and a durable store across resets.

This rotation is the factory rule. Since schedule revision 4 a Beacon may
name any registered Clients in increasing ID order, not only a contiguous
run, and a Client accepts such a group (ADR-075). The build option
`ADAPTIVE_LORA_SCHEDULER=1` selects the
[freshness rule](../research/FRESHNESS_SCHEDULING.md): the Gateway ranks
registry positions by the expected reduction of information age,
learned from which polls brought a Request and which Requests ended in
DATA, and adds them in that order while the group
still passes the same frame reservation. After twice the current rotation
sweep, overdue positions take priority in longest-wait order. Within one
Gateway session the revisit bound is 2 × W + N − 1 turns for N registered
positions and the largest rotation sweep W in the interval. Only timely
Gateway Beacon TX completions count. This bounds roster opportunities.
Duty holds, missed reception and lost ACKs can delay delivery. The selection costs
O(N log N + N·G²) for groups of G ≤ 8 and 32 bytes of history per
position. ADR history is indexed by Client ID. Idle timers, trial
deadlines and the SF10 Request hold count a position's turn only when
its roster appears in a Beacon that completes within the Gateway's
completion window. The Gateway applies trial expiry before opening the
Request slots of that turn. Gateway restart clears this volatile state.

| Registered Clients | All SF7 | All SF8 | All SF9 | All SF10 | Repeating SF7–SF10 |
|---:|---:|---:|---:|---:|---:|
| 1 | 15 s | 15 s | 15 s | 15 s | 15 s |
| 4 | 30 s | 30 s | 30 s | 60 s | 45 s |
| 8 | 45 s | 60 s | 60 s | 120 s | 75 s |
| 16 | 90 s | 120 s | 120 s | 240 s | 135 s |
| 32 | 165 s | 240 s | 240 s | 480 s | 255 s |
| 63 | 315 s | 480 s | 480 s | 945 s | 480 s |
| 64 | 330 s | 480 s | 480 s | 960 s | 495 s |
| 70 | 360 s | 525 s | 525 s | 1,050 s | 540 s |
| 84 | 420 s | 630 s | 630 s | 1,260 s | 645 s |
| 96 | 480 s | 720 s | 720 s | 1,440 s | 735 s |
| 128 | 645 s | 960 s | 960 s | 1,920 s | 975 s |

These are sweep times for a fixed 32-byte ceiling and uninterrupted
scheduling. Every registered position takes its turn, so an absent Client
still adds to the sweep. A successful report additionally needs SF9
control in both directions and a successful DATA slot. SF10 DATA does not
extend SF9 control coverage. The [model results](PROGRESS.md#secure-rotation-experiment)
show delivery gaps under shared interference.

## Adaptation and recovery

Algorithm 3 is the default rule for the DATA SF of one Client. The two
margin rules are build options and follow [below](#loss-cause-aware-adr).

<img src="../research/figures/adaptive-algorithm-adr.png" alt="Algorithm 3. Default DATA SF rule at the Gateway: recent losses raise the SF, a lock and enough SNR allow the trial of a lower SF, and a failed trial is rolled back." width="480">

[Symbols and operators](#algorithm-notation)

[Algorithm 1 (Gateway scheduling)](../../README.md#algorithm-1-gateway-scheduling)
shows how the Gateway selects and serves a group. In
[Algorithm 2 (Client delivery)](../../README.md#algorithm-2-client-delivery),
the Client follows the matching Grant and feedback. Attempt $`a=0`$ is the
first DATA transmission and $`a=1,\dots,N_{\mathrm{r}}`$ are the retry
rounds. A bitmap names the accepted Clients and up to $`G_{\mathrm{r}}`$
granted Clients whose DATA has yet to arrive. An invalid or absent bitmap
names nobody. A retry requires missing DATA for an active Grant. The Gateway
excludes packets refused by the application. The Gateway checks frame and
session identity, declared payload length, timing and the CCM tag before
accepting DATA.

For current time $`t`$, scheduled start $`t_{i,a}`$ of attempt $`a`$, expected
packet completion $`\hat{t}_{\mathrm{rx}}`$ and observed completion $`t_{\mathrm{rx}}`$,
the windows and the filter of the DATA SNR are

```math
\begin{aligned}
0 &\le t-t_{i,a}<\delta_{\mathrm{tx}},\\
-\delta_{\mathrm{rx}} &\le t_{\mathrm{rx}}-\hat{t}_{\mathrm{rx}}<\delta_{\mathrm{rx}},\\
\bar{y}_i^{\mathrm{D}}
   &\gets(1-\alpha)\,\bar{y}_i^{\mathrm{D}}+\alpha\,y_i^{\mathrm{D}}.
\end{aligned}
```

The [timing budget](#schedule-timing) gives $`\delta_{\mathrm{tx}}`$ and
$`\delta_{\mathrm{rx}}`$, and $`\alpha=1/4`$. The first finite first-attempt
SNR sample $`y_i^{\mathrm{D}}`$ at the current SF initializes the filter. The
reserved SF can stay above the requested SF during a lower-SF trial,
preserving room to roll back.

The SF policy uses the following quantities. Counts are in the Client's
own scheduled opportunities. Under rotation one opportunity is one sweep
of the registry. ACK receipts refer to the active Gateway session.

| Symbol | Meaning | Current value |
|---|---|---:|
| $`N_{\mathrm{obs}}`$, $`N_{\mathrm{up}}`$ | Size of the eligible-report window and misses needed to request an increase | 3, 2 |
| $`N_{\mathrm{idle}}`$ | Opportunities since the last validated Request that free a higher-SF reservation. A Grant that the Gateway fails to send does not age it. | 4 |
| $`N_{\mathrm{lock}}`$, $`N_{\mathrm{probe}}`$ | First-attempt deliveries required to lock or consider a lower SF | 3, 6 |
| $`N_{\mathrm{ack}}`$, $`N_{\mathrm{cool}}`$ | Trial deadline and failed recovery cooldown | 6, 6 |
| $`N_{\mathrm{hold}}`$ | First-attempt deliveries in the downshift hold | 8 |
| $`N_{\mathrm{fresh}}`$ | Misses that start the climb before a session's first delivery, with a Request margin below $`M_{\mathrm{down}}`$ or none (`freshMisses`) | 1 |

A first attempt counts as missed also when a retry eventually delivered. A
receipt is valid when the latest Request echoes the stored delivery's frame
and so confirms its SF.
$`N_i^{\mathrm{first}}`$ counts the current run of first-attempt
deliveries, including the current eligible report. $`k_i^{\mathrm{req}}`$
and $`k_i^{\mathrm{del}}`$ are the last Request and delivery.
$`s_i^{\mathrm{del}}`$ is the SF used for that delivery. The SF
state carries desired, reserved, remembered and rollback values
$`s_i^{\mathrm{want}}`$, $`s_i^{\mathrm{res}}`$,
$`s_i^{\mathrm{mem}}`$ and $`s_i^{\mathrm{back}}`$.
$`N_i^{\mathrm{hold}}`$ counts the remaining hold after rollback. $`\Gamma^{\mathrm{probe}}_{s_i-1}`$
is the delivery-window rule's SNR threshold for trying the next lower SF.

Let $`M^{\mathrm{R}}_s=y^{\mathrm{R}}+b_s-\Gamma_s`$ be the
current Request margin at the assigned DATA SF $`s`$. The loss indicator
$`e`$ is one if a same-SF retry delivers, or if no DATA arrives and a finite
Request sample gives $`M^{\mathrm{R}}_s<M_{\mathrm{up}}`$. It is zero with only
primary-slot evidence. All rules also track a separate window
$`\mathbf{e}_i^{\mathrm{miss}}`$ at the assigned SF. $`e^{\mathrm{miss}}=1`$ means that the
primary receive window was usable and brought no accepted DATA. An eligible accepted DATA report
contributes zero. Absence, application refusal, and an unobserved or
faulty primary slot do not enter this window.

```math
\begin{aligned}
\mathbf{e}_i^{\mathrm{loss}}
  &\gets \mathrm{Tail}_{N_{\mathrm{obs}}}
  \bigl(\mathbf{e}_i^{\mathrm{loss}}\mathbin{\|}e\bigr),
  & e=1 &\;\land\; \sum_j e^{\mathrm{loss}}_{i,j}\ge N_{\mathrm{up}},\\
\mathbf{e}_i^{\mathrm{miss}}
  &\gets \mathrm{Tail}_{N_{\mathrm{obs}}}
  \bigl(\mathbf{e}_i^{\mathrm{miss}}\mathbin{\|}e^{\mathrm{miss}}\bigr),
  & e^{\mathrm{miss}}=1 &\;\land\; \sum_j e^{\mathrm{miss}}_{i,j}\ge N_{\mathrm{up}}.
\end{aligned}
```

The first row gives the normal delivery-window rule. The second row can
request an increase when the normal rule holds. Either trigger starts
the same deadline-bound trial. The next Grant checks the full roster
reservation. A primary miss with no accepted DATA at an admitted
candidate advances the search one step. After a delivery, a validated
Request confirms the trial when its receipt matches DATA accepted at
the candidate SF since the trial began. Confirmation happens during
Request processing and survives a later frame timing fault.
The search rolls back on budget denial, loss at the maximum SF, or
receipt expiry, releasing any additional reservation. Another search can
begin $`N_{\mathrm{cool}}`$ opportunities after the failed one. Two
successive eligible misses give two opportunities from the first missed
report to the first higher-SF opportunity. One intervening delivery
within the window adds one opportunity. The clock for receipt expiry runs
even if later reports are unavailable.

A lock requires three first-slot deliveries and an ACK receipt at the same
SF, including when the budget limits a Grant to a lower SF. It stores the
confirmed SF and releases any higher reservation held for rollback. After
lock and hold expiry, six first-slot deliveries and enough filtered SNR
can open a lower-SF trial
(at least −3.5 dB for SF7, −6 dB for SF8 or −8.5 dB for SF9). A degraded
trial rolls back. A trial requested at opportunity $`N_{\mathrm{probe}}`$
also rolls back $`N_{\mathrm{ack}}`$ opportunities later on a reviewed
report with no matching receipt. At the start of the next opportunity,
an unconfirmed trial expires even if its reports were absent or excluded.
Either rollback delays the next lower-SF trial for eight first-slot
deliveries.

A Client retries only when a valid bitmap grants a retry. The Gateway
opens those slots after an in-window TX completion serviced before the
next DATA round. Later cumulative feedback can acknowledge an earlier
delivery after an ACK loss. All four bitmaps are retained. For each
Client, the Gateway checks whether RX was armed at the assigned SF
before the primary slot and whether a local radio failure invalidated
that window. An ACK or retry timing fault, or a local fault in a peer's
slot, leaves a usable primary miss available for the bounded search.
Timing-invalid reports stay out of the ordinary margin and stability
decisions. If the Beacon expires, the Client stops scheduled TX and
searches on the control SF. The Gateway releases the inactive Client's
higher-SF reservation at a Grant prepared at least four opportunities
after its previous Request. When the same Client boot returns, the
Gateway proposes the SF it remembered from a matching ACK receipt or
later lock. It can also try the SF of the latest accepted DATA if it was
higher and its ACK never came back. That candidate follows the same
deadline and budget. The Gateway checks the new Grant against the current
budget, so a returning Client may receive a lower SF. A lower-SF trial
only lowers the remembered SF once it locks. A new Client boot ID or
Gateway session clears the hint. Synchronous radio dependencies can still
overrun software windows. [LaTeX source](../research/figures/adaptive-algorithm.tex) · [Runtime](../../src/app/multiclient_link.cpp) · [Known timing risks](ERROR_LOG.md)

**Session start (ADR-060).** Under rotation each review is one sweep,
so the policy shortens the first climb of a session. A trial whose Grant
this group's budget limits keeps its SF without a cooldown until its
deadline, because the next group is sized for the desired SF. Until the
session delivers once, $`N_{\mathrm{fresh}}`$ usable misses start the
climb when the Request margin is below $`M_{\mathrm{down}}`$ or absent, and
an SF10 loss that the Request margin does not confirm keeps the trial
until its deadline, because no lower SF has delivered. A strong margin
still needs $`N_{\mathrm{up}}`$ misses, so one random loss does not raise
the SF. A Request that reaches the Gateway only in the SF10 Request slot
of a silent position starts an SF10 trial for a session that has not
delivered: its SF9 Requests did not arrive in two turns, and DATA is
longer than a Request. A climb already under way goes straight to SF10
with a new deadline. Without this, such a Client needed about six of its
own turns before its first delivery, more than 400 frames in a full
128-Client network (ADR-078, ERR-117). A Client that only had no sample
also gets that slot. SNR does not depend on the SF, so a boosted Request
whose SNR clears the SF9 floor by the down margin (−12.5 + 4 = −8.5 dB)
would also have arrived at SF9; such a session keeps its SF (ADR-081,
ERR-121). These rules never use the uncalibrated Request-to-DATA SNR
offset to pick an SF.

**Build options.** Three opt-in flags change the policy for matched
experiments: `ADAPTIVE_LORA_REQUEST_SF_START`, `ADAPTIVE_LORA_EARLY_DOWNSHIFT`
and `ADAPTIVE_LORA_SF10_RETRY`. The default image uses none of them.
[Build options](BUILD_OPTIONS.md)

### Loss-cause-aware ADR

#### Kalman estimator

The [implementation](../../src/app/adr_policy.cpp) tracks SNR level $`\mu`$ in dB and its trend $`\dot{\mu}`$ in dB per eligible report $`\nu`$. It prefers the SF9 Request SNR for $`y_\nu`$. If only accepted DATA SNR is available, it subtracts the provisional per-SF offset $`b_s`$ to keep the observation on the Request scale.

```math
\begin{aligned}
\boldsymbol{\theta}_\nu &= [\mu_\nu,\dot{\mu}_\nu]^{\mathsf T},
& \mathbf{F}&=\begin{bmatrix}1&1\\0&1\end{bmatrix},
& \mathbf{H}&=\begin{bmatrix}1&0\end{bmatrix},\\
\mathbf{Q}&=\begin{bmatrix}\sigma_\mu^2&0\\0&\sigma_{\dot\mu}^2\end{bmatrix},
& \boldsymbol{\theta}_\nu^- &= \mathbf{F}\boldsymbol{\theta}_{\nu-1},
& \mathbf{P}_\nu^-&=\mathbf{F}\mathbf{P}_{\nu-1}\mathbf{F}^{\mathsf T}+\mathbf{Q},\\
\tilde{y}_\nu&=y_\nu-\mathbf{H}\boldsymbol{\theta}_\nu^-,
& S_\nu&=\mathbf{H}\mathbf{P}_\nu^-\mathbf{H}^{\mathsf T}+\sigma_y^2,
& \mathbf{K}_\nu&=\mathbf{P}_\nu^-\mathbf{H}^{\mathsf T}/S_\nu,\\
\boldsymbol{\theta}_\nu&=\boldsymbol{\theta}_\nu^-+\mathbf{K}_\nu\tilde{y}_\nu,
& \mathbf{P}_\nu&=(\mathbf{I}-\mathbf{K}_\nu\mathbf{H})\mathbf{P}_\nu^-,
& \hat{y}&=\mathbf{H}\mathbf{F}\boldsymbol{\theta}_\nu,\\
\sigma_{\hat{y}}^2&=\mathbf{H}(\mathbf{F}\mathbf{P}_\nu\mathbf{F}^{\mathsf T}+\mathbf{Q})\mathbf{H}^{\mathsf T},
& M_s&=\hat{y}+b_s-\Gamma_s-c_\sigma\sigma_{\hat{y}} .
\end{aligned}
```

Here $`\mathbf{P}`$ is the state covariance, $`\mathbf{Q}`$ is the process noise, $`\sigma_y^2`$ is the measurement variance, and $`\mathbf{K}_\nu`$ weights the innovation $`\tilde{y}_\nu`$. The first finite observation initializes the level, zero trend and diagonal covariance $`(\sigma_y^2,P_{\dot\mu,0})`$. If an eligible report has no finite SNR, use the prior $`\boldsymbol{\theta}_\nu^-,\mathbf{P}_\nu^-`$ without a measurement correction. Absent and excluded reports do not advance the estimator. The implementation bounds slope variance and the forecast variance passed to the square root at zero. There is no explicit outlier rejection.

The one-step forecast is per eligible report. A node outside the active group consumes no filter step. Reboot or idle reset discards the old estimate. The parameters are provisional and have not been calibrated for elapsed seconds. A wall-clock version would need $`F_{12}=\Delta t`$ in seconds, a matching time-dependent $`\mathbf{Q}(\Delta t)`$, and recalibration against captures. The margin only informs the optional ADR rules. Any change still needs a fitting DATA reservation and must pass the trial and receipt rules. The delivery-window rule remains the default. Select a rule with `ADAPTIVE_LORA_ADR_RULE`. [Build options](BUILD_OPTIONS.md)

`MARGIN_EWMA` tracks an exponential mean and variance. It holds its
estimate when an eligible report has no finite SNR.

An RSSI reading describes packet strength. A weak reading with good
delivery can stay at its current SF. A strong reading can still coincide
with poor SNR and lost packets. The firmware records RSSI alongside SNR
and delivery for diagnosis. A raw RSSI reading cannot start a trial.

The margin estimators prefer the SNR from a validated SF9 Request and fall back to
accepted DATA SNR. A per-SF offset in [AdrParams](../../src/app/adr_policy.h)
models DATA SNR minus Request SNR. It starts at zero. The estimator uses a
common Request-SNR scale across SF changes and starts fresh for a new session
or after idle state expires. Log both measurements to estimate the offset.

| Quantity | Initial experimental setting |
|---|---|
| Provisional SNR threshold $`\Gamma_s`$ at SF7/8/9/10 | −7.5 / −10 / −12.5 / −15 dB. Replace with measured SNR at 50% delivery for each SF. |
| Margin $`M_s=\hat{y}+b_s-\Gamma_s-c_\sigma\sigma_{\hat{y}}`$ | Forecast SNR $`\hat{y}`$, offset $`b_s`$, and forecast standard deviation $`\sigma_{\hat{y}}`$ with $`c_\sigma=1`$ |
| Evidence $`E\gets\gamma E+\beta`$ | $`\gamma=0.75`$. Add 1.0 for qualifying complete loss, 0.4 for a retry rescue, and 0 when $`e=0`$. |
| Raise DATA SF through the margin rule | Require $`e=1`$, $`E\ge E_{\mathrm{up}}=1.5`$ and $`M_s<M_{\mathrm{up}}=0`$ dB. The bounded recovery search uses the separate miss window. |
| Try lower DATA SF | Existing lock and receipt rules, six first-attempt deliveries, and $`M_{s-1}\ge M_{\mathrm{down}}=4`$ dB. Preserve rollback, hold, and receipt expiry. |
| Estimators | EWMA weight 0.25. Kalman level and slope process variances 0.16 and 0.01, measurement variance 1.0, initial slope variance 0.25. Units use one step per eligible report. |

Gateway `V3_LINK_SAMPLE` rows carry `node_id`, `class`, `snr_req`,
`snr_data`, `level`, `slope`, `sigma`, `margin`, `score`, `decision`,
`rule` and `params_version`. The margin describes the granted SF. The
score for an increase is logged before clearing its evidence. Missing
values appear as `N/A`. `LOST_ALL` means that no granted opportunity
delivered DATA. With `params_version=6`, `PRIMARY_MISS` means the primary
RX window was observed without DATA, and overall timing prevents a
complete-loss classification. `adr=loss_unconfirmed` means DATA was
absent without a qualifying Request margin. `step_up` and
`recovery_probe` start a trial, `recovery_next` advances it, and
`recovery_wait_ack` reports DATA without a matching receipt.
`recovery_confirmed` records a validated receipt. `recovery_budget` and
`recovery_failed` mark rollback. `recovery_retry` appears only with
`ADAPTIVE_LORA_SF10_RETRY`. `recovery_cooldown` identifies a candidate
held back after a failed trial. `ADR_PROBE` with `result=expired`
identifies a trial that reached its limit between reviews. `ABSENT`
means the Gateway saw no valid Request during an observed request phase.
`EXCLUDED` covers local timing faults or application refusal. Neither
class changes the estimator or score. The other classes are `OK_FIRST`
and `RESCUED_SAME_SF`. The offline parser skips invalid timing,
application refusal and absence, and still accepts older captures.

Every increase still passes the full-roster airtime check. The Gateway
can observe a Request and miss every DATA packet when the Grant itself
was lost. A weak Request supports an increase without proving the cause.
Correlate Client transmission logs before attributing misses.

Starting from zero, $`n`$ consecutive equal weights give
$`E_n=\beta\,(1-\gamma^n)/(1-\gamma)`$. With the current settings the score first
crosses $`E_{\mathrm{up}}`$ after two qualifying complete losses or ten
consecutive retry rescues, assuming the margin condition also holds.
Build-time checks require $`E_{\mathrm{up}}(1-\gamma)<\beta_{\mathrm{loss}}`$ so the
threshold remains reachable. Field data are needed to calibrate the
margins and weights. The [seeded simulator](../../tools/adr_sim.py) can
shift policy thresholds with `--policy-snr-shift-db` while keeping the
assumed channel fixed.

## Secure wire v7

Wire v7 protects packets on air. The test-board images store credentials
in plaintext in the dedicated `alora_nvs` partition. Provision all boards
of a network from one private credential generation, and keep that
generation for routine firmware updates.
[Flash and provision](BENCH_RUNBOOK.md#provision-a-new-network)

The standard image queues a synthetic sample on each provisioned Client.
The application-only build waits for a submission or a manual `probe`.
Both use the same wire rules. A verified Beacon supplies timing. A Client
requests a slot when it has a pending payload and its group is scheduled.
The age of the last verified Grant or bitmap is tracked separately.

The secure radio buffer allows 237 B. The 28 B inner header and 96 B
inner codec limit are unchanged. The inner length byte counts the body
before the security trailer.

| Packet | Complete on-air bytes | Protection |
|---|---:|---|
| Beacon | $`113+3\,\lvert\mathcal{S}_k\rvert`$ | P-256 signature and 128-bit Gateway boot epoch |
| Request | 69 | 128-bit Client challenge and HMAC-SHA-256 truncated to 128 bits |
| Grant | $`93+18\,\lvert\mathcal{S}_k\rvert`$ | P-256 signature and 96-bit challenge echo per roster position |
| DATA | $`48+\ell_i`$ | AES-128-CCM with a 128-bit tag |
| ACK bitmap | $`95+4\,\lvert\mathcal{S}_k\rvert`$ | P-256 signature |

Here $`\lvert\mathcal{S}_k\rvert`$ is the roster count and $`\ell_i`$ is the application payload size. The compile-time maximum is a 237 B Grant at $`\lvert\mathcal{S}_k\rvert=8`$. The 32 B profile selects smaller groups when the reserved airtime requires it. ACKs still confirm the registered receive callback. They do not confirm database persistence.

The Gateway verifies a per-Client MAC before saving a Request. Clients verify Gateway signatures using the network's provisioned public key. The signed bytes include the visible routing header, message type, schedule, frame, role-specific boot ID and payload, plus the credential generation and full Gateway epoch. A Client key allows that Client to submit records under its own ID. It cannot sign Gateway messages or submit as another Client.

A verified Beacon from a new epoch gives the Client a tentative schedule. The Client generates a new 128-bit challenge for each Request. A valid, timely Grant must echo 96 bits of that challenge and match the frame, Client boot ID and requested size before the Client can confirm the epoch or send DATA. Until then, the Client retains the previous confirmed delivery state. A Beacon of the current or confirmed session must start on that session's [lattice](#airtime-and-slot-budget), so a recorded Beacon replayed later moves a Client's calendar by at most the freshness bound (ERR-103). A recorded Beacon of another session can still elicit a Request once the current session falls silent; Requests to an unconfirmed session back off from 1 to 16 periods (ERR-105). A recorded Grant lacks the fresh challenge echo. After the matching Grant, the Client verifies feedback for the current session, frame and round. A signed retry grant can recover a local TX start failure. Delivery acceptance still requires the Client to have started a DATA transmission. Duplicate authenticated DATA calls the application at most once in that transaction.

The devices seed Mbed TLS CTR-DRBG using the ESP32-S3 startup entropy source before enabling the radio; a seed that repeats a byte nine times or fills half its length with one value keeps the radio off (ADR-073). Gateway signatures use deterministic ECDSA (RFC 6979). Each Gateway boot and frame-counter rollover generates a new 128-bit epoch and the next session number, which the Gateway saves in `alora_ses` before its first Beacon and sends as its boot ID. A Client refuses Beacons below its confirmed session floor. A successful save carries the floor across reset. If saving fails, the Client keeps it in RAM and reports `floor_write_failed` (ADR-071). HKDF-SHA-256 derives a Request MAC key by credential generation and a DATA key by generation, Gateway epoch and full Client challenge. It uses separate labels for Request and DATA. DATA authenticates the inner header as associated data. Its 13-byte nonce uses bytes 12–23 (sender boot, frame, sequence and reserved configuration fields), followed by the v7 domain byte. A new frame changes the nonce under the same key. A new handshake changes the key, assuming the startup entropy source and HKDF are sound. Once sealed, every retry copies exactly the cached ciphertext and tag. No packet advances a flash counter. [CCM](https://csrc.nist.gov/pubs/sp/800/38/c/upd1/final) · [HKDF](https://datatracker.ietf.org/doc/html/rfc5869)

The operator provisions the private trust material offline. Runtime never installs, repairs, or generates persistent credentials. The role record and key record live in the `alora_v7cfg` and `alora_sec` namespaces of the dedicated `alora_nvs` partition, and the session order in `alora_ses`. The Arduino core initializes and may format only the default `nvs` partition at startup, so a fault there cannot erase the credentials (ERR-023, ADR-057). Missing, unreadable, inconsistent or unseedable state keeps the radio off. Restoring the same valid credentials renews session keys through fresh handshakes. Flash rollback can still restore revoked trust material. Recovery after a restore therefore requires new credentials and a new generation for all active boards. Secure Boot, flash/NVS encryption and rollback controls are off and need a separate board acceptance step ([threat model](THREAT_MODEL.md#esp32-s3-platform-security)). RF interference, traffic metadata and a compromised Gateway remain outside these protections.

<a name="algorithm-notation"></a>

## Protocol pseudocode notation

Algorithm 1 uses the symbols of the
[freshness rule](../research/FRESHNESS_SCHEDULING.md#algorithm). Algorithms 2
and 3 call these steps:

| Algorithm | Step or name | Meaning |
|---|---|---|
| 2 | `ReceiveBeacon`, `OldestRecord` | Validate the Beacon signature, timing and session floor. Read the pending payload $`D`$ from the port. |
| 2 | `MyTurn` | The Beacon names this Client, a payload is pending and no backoff is active. |
| 2 | `ReserveAirtime` | Reserve worst-case airtime for one Request and $`N_{\mathrm{r}}+1`$ DATA attempts. |
| 2 | `RequestGrant` | Send the authenticated Request in its slot. Accept a timely signed Grant only when session, frame, Client boot, length and challenge match. Confirm the session and attempt to save any raised floor. |
| 2 | `SendData` | Attempt 0 uses the primary slot. Later attempts need a signed retry grant and an open slot. A retry repeats the sealed bytes. The result says whether DATA launched. |
| 2 | `ReceiveBitmap` | Check signature, session, frame, round, timing and bitmap fields. Return the accepted set $`\mathcal{A}`$, the retry set $`\mathcal{R}`$ and validity $`v`$. Invalid or missing feedback gives two empty sets and $`v=0`$. |
| 2 | `PENDING`, `NOT_ADMITTED`, `ACCEPTED`, `MISSING`, `UNKNOWN` | `PENDING` has no terminal result. In managed record mode, `ACCEPTED` triggers durable removal. An unsuccessful removal keeps the FIFO head. |
| 3 | `ExpireTrial`, `ApplyReceipt` | Expire trials at roster commit. At Request processing apply a matching receipt for DATA accepted in the session and recover from idle if needed. |
| 3 | `StartTrial`, `Rollback` | Move $`s_i^{\mathrm{want}}`$ and keep the old SF for the way back. A rollback sets the hold and, for a failed climb, the cooldown. |
| 3 | $`o_i`$ | Outcome of the turn: first attempt delivered, delivered by a retry, lost, or absent and excluded. |

<a name="integration-prompt"></a>

## Integration

Use `Esp32Firmware` on the supported Heltec board. Keep its `setup()` and
`loop()` on the cooperative firmware loop and keep acquisition, payload
encoding and storage in the application. Pin the Adaptive-LoRa commit and
carry its build flags, dependency pins, linker settings and partition table.
A port to another board needs its own radio and flash validation.
[ESP32 adapter](../../src/app/esp32_firmware.h) · [Build options](BUILD_OPTIONS.md)

1. Provision Clients with workload `application`. This setting controls
   production of synthetic samples on schema 3. Match both roles' wire,
   schedule, delivery mode and provisioned network settings. Stock record
   delivery is ON with a valid, blank `alora_fifo` partition. Allow six
   encoded bytes for its record header, so a 32 B ceiling leaves 26 B
   for the application. Size for reporting interval, SF mix, duty budget
   and worst-Client gap before choosing a payload ceiling.
   [Configuration](CONFIGURATION.md#delivery-mode) · [Capacity model](../../tools/model_multiclient.py)
2. Define a versioned binary payload with byte order, units, sampling
   timestamp and a stable measurement ID. Hand immutable bytes from a
   sampling task through an application-owned synchronized buffer. Submit
   through `Esp32Firmware::submitPayload` on the firmware loop. The managed
   Client FIFO holds eight records. The link transfers one head per roster
   turn. A missed roster or airtime deferral leaves the sample pending.
   [Payload boundary](../../src/app/payload_port.h)
3. Attach a Gateway `RecordSink` before setup in record mode. The stock
   fallback accepts diagnostic metadata. Store actual measurements in
   the application and copy bytes within the callback's lifetime.
   [Delivery semantics](#delivery-semantics)
4. Verify the receiver on the host before any on-board test. Exercise an
   ACK lost after commit, a refused or slow store, a full queue, and
   restart of each role and both together. Check FIFO order and count one
   durable record per measurement ID. Measure callback and flash latency
   on the target board under B11. Record the tested commit, flags, mode,
   payload schema and slot budget in the target project's handover.
   [Bench acceptance](../agents/BACKLOG.md#bench-work) · [Agent handover](../agents/INTEGRATION_PROMPT.md)

| Submit result | Application action |
|---|---|
| `QUEUED` | The bytes were copied. The managed FIFO confirmed a local flash commit. Track remote acceptance separately. |
| `BUSY` | Keep the sample and retry from the loop later. The raw port may be occupied, or the managed FIFO may be waiting for a safe write window or a pending mode change. |
| `QUEUE_FULL` | Keep the new sample upstream or apply an explicit loss policy. The durable FIFO keeps its older records. |
| `STORE_FAILED` | Flag a storage fault and resolve any uncertain commit using the same measurement ID. |
| `TOO_LARGE` / `INVALID_BYTES` | Correct the encoded size or buffer. |
| `INACTIVE` | Check role, configuration and pending reboot. A valid managed FIFO can still buffer while the radio is down. |

`payloadResult()` reports the link's most recent outcome. It is not a
per-submission receipt for a FIFO. `NOT_ADMITTED` means the Client was
listed but its sample exceeded the advertised budget.

### Delivery semantics

The firmware reports four stages separately: radio reception
(`rx_packets`), authenticated acceptance (`authenticated`), application
acceptance (`app_accepted`) and durable persistence (`app_persisted`).
A Gateway application can answer through `PayloadPort::Sink`, which
returns `REFUSED`, `ACCEPTED`, `PERSISTED` or `DUPLICATE`. The boolean
`Receiver` stays available: `true` is `ACCEPTED`, `false` is `REFUSED`.
The ACK bit is set for `ACCEPTED`, `PERSISTED` and `DUPLICATE`, so a
Client's `ACCEPTED` means the Gateway application accepted the sample.
Only the application can report `PERSISTED`, and only the Gateway sees
it: wire v7 carries no durability back to the Client. An application
that needs the ACK to mean durable storage refuses what it could not
persist. The callback runs inside the DATA slot. Use `worst_sink_us` to track
latency. If a durable commit must run outside the callback, copy the bytes
to a bounded application buffer, return `REFUSED` while the commit is
pending, and return `DUPLICATE` on a later offer once the commit is
confirmed. A buffer-only acceptance uses `ACCEPTED` and can be lost on a
Gateway reset. [Operations](OPERATIONS.md)

The link holds one sample at a time. Within a frame it retries only on
authenticated feedback that grants a retry slot. A Request commits the
sample's length for that turn. In raw mode the application decides how to
handle an unconfirmed result. In stock record mode the FIFO offers the
same head in a later turn until acknowledged, and keeps it across resets.
The Gateway suppresses repeats of authenticated DATA within the transaction.

### Bounded queue and duplicate filter

`PayloadQueue` (`src/app/payload_queue.h`) is an optional bounded queue
in front of the link. Startup rejects unknown policies and overflow
rules. Duplicate (stream, sequence) pairs in a restored FIFO leave the
queue inactive and the store intact. Check `begin()` before submitting.
The application chooses a policy below.

On the stock image, `delivery on` selects the built-in durable Client
queue and enables `RecordSink` on the Gateway. It uses the authenticated
configuration version `0x0100` in the existing wire-v7 header. Raw mode
uses zero. A role accepts only its configured value. Header length,
schedule revision, RF settings and retry slots do not change.
[Delivery mode](CONFIGURATION.md#delivery-mode)

| Policy | Use | When full |
|---|---|---|
| `LATEST_VALUE` | Telemetry where only the newest value matters | The newest value replaces the waiting one (`superseded`). It also replaces the value in the link until a Request commits that value (ERR-109) |
| `ORDERED` | Historical samples in order | `REJECT_NEW` returns `QUEUE_FULL`; `DROP_OLDEST` removes the oldest sample the link does not hold (`evicted`) |
| `STORE_AND_FORWARD` | Samples that must survive a Client reset | Returns `QUEUE_FULL` and retains the head in the application's `RecordStore` while retries are pending |

`RecordStore::load` copies the FIFO prefix that fits and may return the
copied count or the total backlog. Startup reads up to one extra record
to detect overflow with either adapter. If the backlog exceeds the
configured capacity, initialization fails and retains the FIFO. Restore
the previous capacity and drain the backlog before reducing it.

`submit` copies the bytes at once, so the caller may reuse its buffer.
Each sample leaves the queue through exactly one counter: `delivered`,
`superseded`, `evicted`, `expired` after its attempt limit, or
`not_admitted`. A store failure returns `STORE_FAILED` or counts
`store_errors`. The queue never writes NVS. The stock runtime owns an internal-flash
`RecordStore`. For a custom runtime without the stock managed backend,
attach an initialized `PayloadQueue` before setup through
`FirmwareRuntime::attachQueue`. A custom store must commit atomically and
keep FIFO order. The stock `Esp32Firmware` owns its Client queue; attaching a
second queue conflicts with its managed configuration. Choose the integration
path explicitly. The stock durable queue retains a head refused for a
smaller advertised ceiling and has no fixed attempt limit.

If removing the durable head fails, the queue keeps that record at the
head and holds later records. It retries the removal at most once per
frame period. The final outcome counter advances only after removal
succeeds. A failed store operation must leave its FIFO unchanged. Use
bounded store calls on the cooperative loop. Power loss before removal
can replay the same record identity after boot (ERR-147).

With `recordHeader`, the queue prepends 6 bytes to each sample: a 32-bit
stream ID chosen at each Client start and a 16-bit sequence that wraps.
They travel inside the encrypted DATA payload; the wire-v7 layout is
unchanged. On the Gateway, `RecordSink` removes the header, hands each new
record to the application once with its stream and sequence, and answers
a repeat with `DUPLICATE` without a second delivery. Its `RecordFilter`
keeps two streams per Client and a window of 32 sequence numbers, in RAM.
For durable application deduplication, key by the provisioned network,
Client ID and an application-level measurement ID. The transport sequence
wraps after 65,536 values in a stream. Gateway boot, Client boot and radio
frame identify a transport attempt. Keep the measurement ID and sampling
timestamp stable even if the application resubmits after a reset.

`ORDERED` and `STORE_AND_FORWARD` offer the head of each Client's queue
first. There is no ordering across Clients. Expiry, eviction,
supersession, loss of a volatile queue and failed admission can leave
holes. Store-and-forward can offer a record again after lost feedback,
a reset or a failed store removal. With unlimited retries, valid
admission and recovery of the link and sink, it can deliver at least
once. A custom queue may expire a record or drop it after `NOT_ADMITTED`,
depending on its settings. Stock record delivery retains the durable head
while it waits for a compatible turn.

### Separate application output

With stock delivery ON, Clients already send the record header. Create
the Gateway `RecordSink` with its provisioned ID, attach it before setup,
and keep it alive for the runtime. The callback receives the body and
record metadata. For independent application output, use
`ApplicationRecordOutput::deliver` as the callback and pass the output
object as its context. The stock firmware leaves this output disabled.

The reference output encodes one ASCII frame per record. It calls the
site's enqueue callback with a complete frame. The callback copies the
frame to a bounded buffer and returns true, or returns false without
consuming any bytes when it is full. Drain through a separate application
interface outside the DATA callback. Keep this stream off the diagnostic
serial console. The output returns `ACCEPTED` on enqueue and `REFUSED`
on backpressure. A Gateway reset can lose an accepted frame before the
host receives it. The host sends no durability confirmation back.

```text
ALORA1,client_id,stream_id,sequence,gateway_boot,client_boot,body_length,body_hex<LF>
```

Fields up to `body_hex` after the marker are unsigned decimal.
`body_length` counts 0–58 bytes, represented by two lowercase hex
digits per byte. Use a unique nonzero stream ID at Client startup.
For applications using this format and CSV identity, select a fresh
stream before assigning a sequence twice. Drain the queue, ensure the
link has finished, then begin the next stream before submitting record
65,537. The wire and RAM filter still support modular sequence wrap.

The reference consumer imports one Gateway's captured stream through
EOF and keeps one CSV row per record identity in first-arrival order.
See [Collect application records](OPERATIONS.md#collect-application-records).

To plan an integration with an AI coding agent, start from the
[integration prompt](../agents/INTEGRATION_PROMPT.md).

## Board reference

Heltec V3.4 uses ESP32-S3, SX1262 and CP2102 UART0. Use the V3.2 electrical
reference when checking the board. Radio GPIOs 8–14 are NSS, SCK, MOSI,
MISO, reset, BUSY and DIO1. DIO2 controls the RF switch and DIO3 powers
the 1.8 V TCXO. The display uses SDA 17, SCL 18, reset 21 and active-low
Vext 36. A deployment profile sets the frequency and TX power inside the
board's 902–928 MHz band and −9 to 22 dBm and names the regional RF
profile that bounds them further; the firmware does not transmit without
one. The PA overcurrent limit is 140 mA. Verify actual power and RF
variant before a field run. [RF profiles](RF_PROFILES.md)
[Board profile](../../include/board_profile.h) ·
[Heltec schematic](https://s.heltec.cn/download/WiFi_LoRa_32_V3/WiFi_LoRa_32_V3.2_Schematic_Diagram.pdf)
