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

$\lambda$ counts all bytes presented to the LoRa modem before its PHY
header and CRC. $\sigma$ is the spreading factor and $\beta$ is the channel
bandwidth in Hz. The following symbol count includes the modulation
overhead and coding groups. [Semtech LoRa Calculator](https://www.semtech.com/design-support/lora-calculator)

```math
\begin{aligned}
\tau_{\mathrm{sym}}(\sigma)&=\frac{2^\sigma}{\beta},\\
\nu_{\mathrm{coded}}(\lambda,\sigma)
  &=\max\!\left(0,\left\lceil
     \frac{\kappa\lambda-\alpha\sigma+\zeta_0+
        \zeta_{\mathrm{CRC}}\iota_{\mathrm{CRC}}-
        \zeta_{\mathrm{IH}}\iota_{\mathrm{IH}}}
      {\alpha(\sigma-\mu\iota_{\mathrm{DE}})}
     \right\rceil\right).
\end{aligned}
```

```math
\begin{aligned}
\nu_{\mathrm{sym}}(\lambda,\sigma)
  &= \pi+\psi+\xi+\gamma\nu_{\mathrm{coded}}(\lambda,\sigma),\\
\tau_{\mathrm{air}}(\lambda,\sigma)
  &= \nu_{\mathrm{sym}}(\lambda,\sigma)\,\tau_{\mathrm{sym}}(\sigma).
\end{aligned}
```

| Symbol | Meaning | Current profile or formula coefficient |
|---|---|---|
| $\kappa$, $\alpha$, $\mu$ | Bits per byte, SF coefficient, LDRO denominator penalty | 8, 4, 2 |
| $\zeta_0$, $\zeta_{\mathrm{CRC}}$, $\zeta_{\mathrm{IH}}$ | Baseline, CRC and implicit-header terms in the symbol numerator | 28, 16, 20 |
| $\iota_{\mathrm{CRC}}$, $\iota_{\mathrm{IH}}$, $\iota_{\mathrm{DE}}$ | Flags for PHY CRC, implicit header and low-data-rate optimization | 1, 0, 0 for this SF range |
| $\pi$, $\psi$, $\xi$ | Programmed preamble symbols, fixed synchronization suffix, baseline payload symbols | 8, 4.25, 8 |
| $\gamma$ | Symbols per coding group, the denominator of the LoRa coding rate | 5 for CR 4/5 |
| $\beta$, $\sigma_{\mathrm{ctrl}}$, $\sigma_\iota$ | Bandwidth, common control SF, per-Client DATA SF | 125 kHz, SF9, SF7–SF10 |
| $\sigma_{\mathrm{R},\iota}$ | Request SF of roster position $\iota$ | $\max(\sigma_{\mathrm{ctrl}},\sigma_\iota)$, or SF10 for a silent position |

$\Omega$ is the roster that the Beacon advertises and $\nu_\Omega=|\Omega|$
includes idle Clients with Request windows. Use $\Theta=\Omega$ and each
payload ceiling $\lambda_\iota$ when reserving airtime. For the active
schedule, $\Theta$ contains only granted Clients and $\lambda_\iota$ is
the granted length. $\Theta^\star$ contains up to $\varkappa$ of the
longest slots in $\Theta$.

```math
\begin{aligned}
\eta &= \eta_{\mathrm{header}}+\eta_{\mathrm{session}}+\eta_{\mathrm{tag}},\\
\tau_{\mathrm{slot},\iota}
   &=\tau_{\mathrm{air}}(\lambda_\iota+\eta,\sigma_\iota)+\delta,\\
\tau_{\mathrm{data}}&=\sum_{\iota\in\Theta}\tau_{\mathrm{slot},\iota},\\
\tau_{\mathrm{retry}}&=\sum_{\iota\in\Theta^\star}\tau_{\mathrm{slot},\iota}.
\end{aligned}
```

```math
\begin{aligned}
\tau_{\mathrm{requests}} &= \delta_{\mathrm{request}}+\sum_{\iota\in\Omega}(\tau_{\mathrm{R},\iota}+\delta)+\delta,\\
\tau_{\mathrm{bitmaps}} &= (\varrho+1)\tau_{\mathrm{A}} + \delta_{\mathrm{first}}
    +\varrho(\delta_{\mathrm{before}}+\delta_{\mathrm{after}})\\
    &\quad+\delta_{\mathrm{last}}+\delta_{\mathrm{close}},\\
\tau_{\mathrm{ctrl}} &= \tau_{\mathrm{B}}+\tau_{\mathrm{requests}}
    +\tau_{\mathrm{G}}+\tau_{\mathrm{bitmaps}}+2\delta_{\mathrm{signed}}.
\end{aligned}
```

```math
\tau_{\mathrm{ctrl}}+\tau_{\mathrm{data}}+
\varrho\,\tau_{\mathrm{retry}}+\tau_{\mathrm{tail}}
\le \tau_{\mathrm{frame}}.
```

$\tau_{\mathrm{B}}$, $\tau_{\mathrm{G}}$ and $\tau_{\mathrm{A}}$ are the
airtimes of one Beacon, Grant and bitmap at $\sigma_{\mathrm{ctrl}}$, and
$\tau_{\mathrm{R},\iota}$ is the airtime of position $\iota$'s Request at
$\sigma_{\mathrm{R},\iota}$, using the complete on-air sizes in the
[security envelope](#secure-wire-v7). $\tau_{\mathrm{requests}}$ includes
the Request windows and the gaps before those windows and the Grant.
$\tau_{\mathrm{bitmaps}}$ covers all feedback frames, the gap before the
first DATA round, the gaps around the retry rounds, the gap before
the final bitmap and the closing guard. The [timing budget](#schedule-timing)
gives each gap. The Gateway uses the inequality before accepting a
higher-SF reservation. Lower-SF trials retain the previous reservation.

| Symbol | Meaning | Value |
|---|---|---|
| $\eta_{\mathrm{header}}$, $\eta_{\mathrm{session}}$, $\eta_{\mathrm{tag}}$ | Frame header, Gateway boot ID in DATA, DATA authentication tag | 28 B, 4 B, 16 B |
| $\nu_\Omega$, $\lambda_\iota$ | Clients per frame and per-Client payload ceiling | At most 8. The ceiling is provisioned from 1 to 64 B, the inner codec limit, and is 32 B by default. |
| $\varrho$, $\varkappa$ | Retry rounds and shared retry slots per round | 3 rounds, up to 4 slots |
| $\delta$, $\tau_{\mathrm{tail}}$, $\tau_{\mathrm{frame}}$ | Request and DATA slot guard, end reserve, superframe period | 160 ms, 300 ms, 15 s |

**Gateway start and restart.** A new Gateway session listens for
$\tau_{\mathrm{frame}}+\delta$ before its first Beacon. After a reset the
Gateway cannot see the calendar it announced earlier, and Clients keep
following that calendar until it ends. A Client also treats a Beacon from
a new session as stale until $\tau_{\mathrm{frame}}+\delta$ after the last
Beacon it accepted. The wait, 15.16 s, keeps a restart free of collisions
with the previous calendar and makes the first new Beacon usable. The
display may work during the wait.

**Beacon lattice (ADR-069).** Frame $\phi$ of a session belongs to the
lattice point $L_\phi=L_1+(\phi-1)\tau_{\mathrm{frame}}$. The frame ID
advances at every lattice point, also when the airtime budget defers the
frame or no group fits, so it counts session time. The Gateway signs the
Beacon 220 ms before $L_\phi$ and starts it within 60 ms after. A Client
predicts the start of Beacon $\phi$ from the last Beacon $\phi_0$ it
accepted in that session and accepts it only if

```math
\left|t_\phi-\bigl(t_{\phi_0}+(\phi-\phi_0)\tau_{\mathrm{frame}}\bigr)\right|
\le \varepsilon_0+\rho\,(\phi-\phi_0)\tau_{\mathrm{frame}},
```

with $\varepsilon_0=80$ ms (launch spread and receive timestamp) and
$\rho=100$ ppm, an assumed clock error that is NOT MEASURED. The check runs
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
| Beacon freshness bound $\varepsilon_0+\rho\,\Delta t$ | 80 ms + 100 ppm |
| Request and DATA launch window $\delta_{\mathrm{tx}}$ | 60 ms |
| Request and DATA slot guard $\delta$ | 160 ms |
| Receive half-window $\delta_{\mathrm{rx}}$ | 80 ms |
| Signed Beacon, Grant and ACK launch window | 220 ms |
| Maximum signed completion slip $\delta_{\mathrm{signed}}$ used for reservation | 240 ms |
| After actual Beacon or Grant completion, $\delta_{\mathrm{request}}$ and $\delta_{\mathrm{first}}$ | 340 ms |
| After nominal ACK completion, $\delta_{\mathrm{after}}$ and $\delta_{\mathrm{close}}$ | 580 ms |
| Gap before a bitmap, $\delta_{\mathrm{before}}$ and $\delta_{\mathrm{last}}$ | 160 ms |
| Frame end reserve $\tau_{\mathrm{tail}}$ | 300 ms |

Request and first DATA windows start from measured Beacon and Grant
completion. Retries use the fixed ACK calendar, so their guard includes
both the possible late ACK and time to verify it before retuning.
Admission reserves the full timeline, including all four feedback windows.
The receiver checks feedback against the window of the round carried in
the packet. Once authenticated, its radio completion timestamp lets the
Client skip expired rounds before applying the bitmap. It never infers a
retry slot from a missed bitmap.

For slot start $t_s$ and its launch allowance $\Delta_{\mathrm{tx}}$, the
radio adapter checks $t<t_s+\Delta_{\mathrm{tx}}$ after staging and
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
terms of $\tau_{\mathrm{used}}$ as follows. Times are seconds. Signed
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

The figure shows the default SF policy and the three ADR rules.

<img src="../research/figures/adaptive-algorithm-adr.png" alt="Gateway SF policy showing session recovery, the recent loss window, lower-SF trial rollback and confirmation." width="480">

[Symbols and operators](#algorithm-notation)

[Algorithm 1 (Gateway scheduling)](../../README.md#algorithm-1-gateway-scheduling)
shows how the Gateway selects and serves a group. In
[Algorithm 2 (Client delivery)](../../README.md#algorithm-2-client-delivery),
the Client follows the matching Grant and feedback. In both listings,
$\phi$ is the frame ID, $\phi_{\mathrm{ack}}$ is the last ACKed frame
in the same Gateway session, and $\Gamma$ is a valid Grant. $\Omega$ is
the active roster, $\nu_\iota$ counts Client $\iota$'s scheduled
opportunities, and $\iota_0$ is the first roster position. $\kappa_\iota$
is the Request challenge. Round $\vartheta=0$ is the first DATA attempt.
$\Theta_\vartheta$ is the set of authorized Clients, $\Xi$ accumulates
accepted Clients, and $\Pi_\vartheta$ selects up to $\varkappa$ granted
Clients whose DATA has yet to arrive. $\epsilon_\vartheta$ records the local
Client's permission to send. An invalid or absent bitmap provides empty
sets. A retry requires missing DATA for an active Grant. The Gateway
excludes packets refused by the application. The Gateway checks frame and
session identity, declared payload length, timing and the CCM tag before
accepting DATA.

For current time $\tau$, scheduled TX start $\tau_{\iota,\vartheta}$, expected
packet completion $\widehat{\tau}$ and observed completion $\tau_{\mathrm{rx}}$,
the windows and the SNR update are

```math
\begin{aligned}
0 &\le \tau-\tau_{\iota,\vartheta}<\delta_{\mathrm{tx}},\\
-\delta_{\mathrm{rx}} &\le \tau_{\mathrm{rx}}-\widehat{\tau}<\delta_{\mathrm{rx}},\\
\overline{\upsilon}_\iota^{\mathrm{next}}
   &=(1-\omega)\overline{\upsilon}_\iota+\omega\upsilon_\iota.
\end{aligned}
```

The [timing budget](#schedule-timing) gives $\delta_{\mathrm{tx}}$ and
$\delta_{\mathrm{rx}}$, and $\omega=1/4$. The first finite first-attempt
SNR sample $\upsilon_\iota$ at the current SF initializes the filter. The
reserved SF can stay above the requested SF during a lower-SF trial,
preserving room to roll back.

The SF policy uses the following quantities. Counts are in the Client's
own scheduled opportunities. Under rotation one opportunity is one sweep
of the registry. ACK receipts refer to the active Gateway session.

| Symbol | Meaning | Current value |
|---|---|---:|
| $\nu_{\mathrm{obs}}$, $\nu_{\mathrm{up}}$ | Size of the eligible-report window and misses needed to request an increase | 3, 2 |
| $\nu_{\mathrm{idle}}$ | Opportunities since the last validated Request that free a higher-SF reservation. A Grant that the Gateway fails to send does not age it. | 4 |
| $\nu_{\mathrm{lock}}$, $\nu_{\mathrm{probe}}$ | First-attempt deliveries required to lock or consider a lower SF | 3, 6 |
| $\nu_{\mathrm{ack}}$, $\nu_{\mathrm{cool}}$ | Trial deadline and failed recovery cooldown | 6, 6 |
| $\nu_{\mathrm{hold}}$ | First-attempt deliveries in the downshift hold | 8 |
| $\nu_{\mathrm{fresh}}$ | Misses that start the climb before a session's first delivery, with a Request margin below $M_{\mathrm{down}}$ or none (`freshMisses`) | 1 |

$\epsilon_\iota^{\mathrm{fail}}$ marks a missed first attempt, including a
retry that eventually delivered. $\alpha_\iota$ means the latest Request
echoes the stored delivery's frame and confirms its SF.
$\nu_\iota^{\mathrm{first}}$ counts the current run of first-attempt
deliveries, including the current eligible report. $\phi_\iota^{\mathrm{req}}$
and $\phi_\iota^{\mathrm{del}}$ are the last Request and delivery.
$\sigma_\iota^{\mathrm{del}}$ is the SF used for that delivery. The SF
state carries desired, reserved, remembered and rollback values
$\sigma_\iota^{\mathrm{want}}$, $\sigma_\iota^{\mathrm{res}}$,
$\sigma_\iota^{\mathrm{mem}}$ and $\sigma_\iota^{\mathrm{back}}$.
$h_\iota$ counts the remaining hold after rollback. $\theta_{\sigma_\iota-1}$
is the delivery-window rule's SNR threshold for trying the next lower SF.

Let $r_\sigma=x_{\mathrm{req}}+b_\sigma-\vartheta_\sigma$ be the
current Request margin at the assigned DATA SF $\sigma$. The loss indicator
$e$ is one if a same-SF retry delivers, or if no DATA arrives and a finite
Request sample gives $r_\sigma<M_{\mathrm{up}}$. It is zero with only
primary-slot evidence. All rules also track a separate window
$\boldsymbol{\chi}_\iota$ at the assigned SF. In the pseudocode,
$q_\iota$ means the primary receive window is usable, and $m_\iota=1$
means there is also no accepted DATA. An eligible accepted DATA report
contributes zero. Absence, application refusal, and an unobserved or
faulty primary slot do not enter this window.

```math
\begin{aligned}
\boldsymbol{\xi}^{\mathrm{loss}}_\iota
  &\gets \mathrm{Tail}_{\nu_{\mathrm{obs}}}
  \bigl(\boldsymbol{\xi}^{\mathrm{loss}}_\iota\mathbin{\|}e\bigr),
  & e=1 &\;\land\; \sum_j\xi^{\mathrm{loss}}_{\iota,j}\ge\nu_{\mathrm{up}},\\
\boldsymbol{\chi}_\iota
  &\gets \mathrm{Tail}_{\nu_{\mathrm{obs}}}
  \bigl(\boldsymbol{\chi}_\iota\mathbin{\|}m_\iota\bigr),
  & m_\iota=1 &\;\land\; \sum_j\chi_{\iota,j}\ge\nu_{\mathrm{up}}.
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
begin $\nu_{\mathrm{cool}}$ opportunities after the failed one. Two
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
trial rolls back. A trial requested at opportunity $\nu_{\mathrm{probe}}$
also rolls back $\nu_{\mathrm{ack}}$ opportunities later on a reviewed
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
session delivers once, $\nu_{\mathrm{fresh}}$ usable misses start the
climb when the Request margin is below $M_{\mathrm{down}}$ or absent, and
an SF10 loss that the Request margin does not confirm keeps the trial
until its deadline, because no lower SF has delivered. A strong margin
still needs $\nu_{\mathrm{up}}$ misses, so one random loss does not raise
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

The [implementation](../../src/app/adr_policy.cpp) tracks SNR level $s$ in dB and its trend $\dot{s}$ in dB per eligible report. It prefers the SF9 Request SNR for $y_k$. If only accepted DATA SNR is available, it subtracts the provisional per-SF offset $b_\sigma$ to keep the observation on the Request scale.

```math
\begin{aligned}
\boldsymbol{x}_k &= [s_k,\dot{s}_k]^{\mathsf T},
& F&=\begin{bmatrix}1&1\\0&1\end{bmatrix},
& H&=\begin{bmatrix}1&0\end{bmatrix},\\
Q&=\begin{bmatrix}q_s&0\\0&q_{\dot{s}}\end{bmatrix},
& R&=r,\\
\boldsymbol{x}_k^- &= F\boldsymbol{x}_{k-1},
& P_k^-&=FP_{k-1}F^{\mathsf T}+Q,\\
e_k&=y_k-H\boldsymbol{x}_k^-,
& \omega_k&=HP_k^-H^{\mathsf T}+R,\\
K_k&=P_k^-H^{\mathsf T}/\omega_k,
& \boldsymbol{x}_k&=\boldsymbol{x}_k^-+K_k e_k,\\
P_k&=(I-K_kH)P_k^-,
& \widehat{x}&=HF\boldsymbol{x}_k,\\
\sigma_x^2&=H(FP_kF^{\mathsf T}+Q)H^{\mathsf T},
& m_\sigma&=\widehat{x}+b_\sigma-\vartheta_\sigma-z\sigma_x .
\end{aligned}
```

Here $P$ is the state covariance, $Q$ is the process noise, $R$ is the measurement variance, and $K_k$ weights the innovation $e_k$. The first finite observation initializes the level, zero trend and diagonal covariance $(r,p_{\dot s,0})$. If an eligible report has no finite SNR, use the prior $\boldsymbol{x}_k^-,P_k^-$ without a measurement correction. Absent and excluded reports do not advance the estimator. The implementation bounds slope variance and the forecast variance passed to the square root at zero. There is no explicit outlier rejection.

The one-step forecast is per eligible report. A node outside the active group consumes no filter step. Reboot or idle reset discards the old estimate. The parameters are provisional and have not been calibrated for elapsed seconds. A wall-clock version would need $F_{12}=\Delta t$ in seconds, a matching time-dependent $Q(\Delta t)$, and recalibration against captures. The margin only informs the optional ADR rules. Any change still needs a fitting DATA reservation and must pass the trial and receipt rules. The delivery-window rule remains the default. Select a rule with `ADAPTIVE_LORA_ADR_RULE`. [Build options](BUILD_OPTIONS.md)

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
| Provisional SNR threshold $\vartheta_\sigma$ at SF7/8/9/10 | −7.5 / −10 / −12.5 / −15 dB. Replace with measured SNR at 50% delivery for each SF. |
| Margin $m_\sigma=\widehat{x}+b_\sigma-\vartheta_\sigma-z\sigma_x$ | Forecast SNR $\widehat{x}$, offset $b_\sigma$, and forecast standard deviation $\sigma_x$ with $z=1$ |
| Evidence $S\gets\rho S+w$ | $\rho=0.75$. Add 1.0 for qualifying complete loss, 0.4 for a retry rescue, and 0 when $e=0$. |
| Raise DATA SF through the margin rule | Require $e=1$, $S\geq S_{\mathrm{up}}=1.5$ and $m_\sigma<M_{\mathrm{up}}=0$ dB. The bounded recovery search uses the separate miss window. |
| Try lower DATA SF | Existing lock and receipt rules, six first-attempt deliveries, and $m_{\sigma-1}\geq4$ dB. Preserve rollback, hold, and receipt expiry. |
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

Starting from zero, $n$ consecutive equal weights give
$S_n=w(1-\rho^n)/(1-\rho)$. With the current settings the score first
crosses $S_{\mathrm{up}}$ after two qualifying complete losses or ten
consecutive retry rescues, assuming the margin condition also holds.
Build-time checks require $S_{\mathrm{up}}(1-\rho)<w_{\mathrm{loss}}$ so the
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
| Beacon | $113+3n$ | P-256 signature and 128-bit Gateway boot epoch |
| Request | 69 | 128-bit Client challenge and HMAC-SHA-256 truncated to 128 bits |
| Grant | $93+18n$ | P-256 signature and 96-bit challenge echo per roster position |
| DATA | $48+\lambda$ | AES-128-CCM with a 128-bit tag |
| ACK bitmap | $95+4n$ | P-256 signature |

Here $n$ is the roster count and $\lambda$ is the application payload size. The compile-time maximum is a 237 B Grant at $n=8$. The 32 B profile selects smaller groups when the reserved airtime requires it. ACKs still confirm the registered receive callback. They do not confirm database persistence.

The Gateway verifies a per-Client MAC before saving a Request. Clients verify Gateway signatures using the network's provisioned public key. The signed bytes include the visible routing header, message type, schedule, frame, role-specific boot ID and payload, plus the credential generation and full Gateway epoch. A Client key allows that Client to submit records under its own ID. It cannot sign Gateway messages or submit as another Client.

A verified Beacon from a new epoch gives the Client a tentative schedule. The Client generates a new 128-bit challenge for each Request. A valid, timely Grant must echo 96 bits of that challenge and match the frame, Client boot ID and requested size before the Client can confirm the epoch or send DATA. Until then, the Client retains the previous confirmed delivery state. A Beacon of the current or confirmed session must start on that session's [lattice](#airtime-and-slot-budget), so a recorded Beacon replayed later moves a Client's calendar by at most the freshness bound (ERR-103). A recorded Beacon of another session can still elicit a Request once the current session falls silent; Requests to an unconfirmed session back off from 1 to 16 periods (ERR-105). A recorded Grant lacks the fresh challenge echo. After the matching Grant, the Client verifies feedback for the current session, frame and round. A signed retry grant can recover a local TX start failure. Delivery acceptance still requires the Client to have started a DATA transmission. Duplicate authenticated DATA calls the application at most once in that transaction.

The devices seed Mbed TLS CTR-DRBG using the ESP32-S3 startup entropy source before enabling the radio; a seed that repeats a byte nine times or fills half its length with one value keeps the radio off (ADR-073). Gateway signatures use deterministic ECDSA (RFC 6979). Each Gateway boot and frame-counter rollover generates a new 128-bit epoch and the next session number, which the Gateway saves in `alora_ses` before its first Beacon and sends as its boot ID. A Client refuses Beacons below its confirmed session floor. A successful save carries the floor across reset. If saving fails, the Client keeps it in RAM and reports `floor_write_failed` (ADR-071). HKDF-SHA-256 derives a Request MAC key by credential generation and a DATA key by generation, Gateway epoch and full Client challenge. It uses separate labels for Request and DATA. DATA authenticates the inner header as associated data. Its 13-byte nonce uses bytes 12–23 (sender boot, frame, sequence and reserved configuration fields), followed by the v7 domain byte. A new frame changes the nonce under the same key. A new handshake changes the key, assuming the startup entropy source and HKDF are sound. Once sealed, every retry copies exactly the cached ciphertext and tag. No packet advances a flash counter. [CCM](https://csrc.nist.gov/pubs/sp/800/38/c/upd1/final) · [HKDF](https://datatracker.ietf.org/doc/html/rfc5869)

The operator provisions the private trust material offline. Runtime never installs, repairs, or generates persistent credentials. The role record and key record live in the `alora_v7cfg` and `alora_sec` namespaces of the dedicated `alora_nvs` partition, and the session order in `alora_ses`. The Arduino core initializes and may format only the default `nvs` partition at startup, so a fault there cannot erase the credentials (ERR-023, ADR-057). Missing, unreadable, inconsistent or unseedable state keeps the radio off. Restoring the same valid credentials renews session keys through fresh handshakes. Flash rollback can still restore revoked trust material. Recovery after a restore therefore requires new credentials and a new generation for all active boards. Secure Boot, flash/NVS encryption and rollback controls are off and need a separate board acceptance step ([threat model](THREAT_MODEL.md#esp32-s3-platform-security)). RF interference, traffic metadata and a compromised Gateway remain outside these protections.

<a name="algorithm-notation"></a>

## Protocol pseudocode notation

| Algorithm | Symbol | Meaning |
|---|---|---|
| 2 | $\iota,\beta,\Delta,\upsilon_\iota$ | Client position, verified Beacon, pending payload and roster byte ceiling. |
| 2 | $\Phi_{\rm beacon},\Delta_{\rm head}$ | Validate the Beacon signature, timing and session floor. Read the pending payload from the port. |
| 2 | $\Phi_{\rm turn},\Phi_{\rm air}$ | Check that the Beacon grants an actionable turn to this Client with a pending payload and no active backoff. Reserve worst-case airtime for Request and DATA. |
| 2 | $\Gamma,\Gamma_{\rm rx}$ | Send the authenticated Request in its slot. Accept a timely signed Grant only when session, frame, Client boot, length and challenge match. Confirm the session and attempt to save any raised floor. $\Gamma=\bot$ means the exchange has no matching Grant. |
| 2 | $\vartheta,\varrho,\Pi_{-1},\Phi_{\rm tx}$ | Round index, final round (3), initial permission for the primary slot, and conditional DATA launch. Later launches need a signed retry grant and an open slot. Retransmissions reuse sealed DATA. |
| 2 | $\varphi_\vartheta,\epsilon$ | Whether DATA launched this round, and whether it launched in any round of this exchange. |
| 2 | $\Pi_{\rm rx},\Xi_\vartheta,\Pi_\vartheta,\chi_\vartheta$ | Check signature, session, frame, round, timing and bitmap fields. Return ACK positions, retry positions and validity. Invalid or missing feedback contributes two empty sets and a false flag. |
| 2 | $\bot,\Phi_{\rm N},\Phi_{\rm A},\Phi_{\rm M},\Phi_{\rm U}$ | Pending without a terminal result, `NOT_ADMITTED`, `ACCEPTED`, `MISSING` and `UNKNOWN`. In managed record mode, `ACCEPTED` triggers durable removal. An unsuccessful removal keeps the FIFO head. |
| 3 | $\Sigma,\Sigma',\varsigma_\iota$ | Current and updated ADR state and the Client's number of committed roster opportunities. |
| 3 | $\Sigma_{\rm exp},\Sigma_{\rm receipt},\varrho_\iota$ | Expire trials at roster commit. At Request processing apply a matching receipt for DATA accepted in the session and recover from idle if needed. $\varrho_\iota$ denotes that Request context. |
| 3 | $\zeta_\iota,\Phi_{\rm R},\sigma_\iota$ | Slot observation, application refusal and granted DATA SF. $\bot$ denotes an absent or excluded observation. |
| 3 | $\Sigma_{\rm review},\xi_\iota$ | Review eligible observations through the selected ADR rule and return the updated state and action. This includes SF hold, probing and rollback. See [the ADR rules](#adaptation-and-recovery). |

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
