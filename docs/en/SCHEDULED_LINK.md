# Protocol and equations

[Home](../../README.md) · [Configuration](CONFIGURATION.md) · [RF profiles](RF_PROFILES.md) · [Setup and field test](BENCH_RUNBOOK.md) · [Research report](../research/README.md) · [简体中文](../zh-CN/SCHEDULED_LINK.md)

This page defines wire v7 with schedule revision 4, the only wire profile of
the firmware. The values are read from the source or computed from the
equations below. Radio timing and range are NOT MEASURED.

## Wire format

![Order of control, DATA and retry slots on the single radio](../research/figures/adaptive-frame.svg)

One frame is a 15 s TDMA frame. It contains a Beacon, one Request slot per
roster position, a Grant, a first DATA slot per granted Client, and four ACK
bitmaps with three retry rounds between them. This is the reserved maximum:
without a valid Request the Gateway sends only the Beacon, and a retry slot
is used only after missing DATA. A packet is an inner frame of at most 96 B
plus the [security fields](#secure-wire-v7). All integer fields are
little-endian.

| Offset | Size | Header field |
|---:|---:|---|
| 0 | 2 | Magic `0x4D4C` |
| 2 | 1 | Wire version, 7 |
| 3 | 1 | Message type |
| 4 | 1 | Reserved, 0 |
| 5 | 1 | Header length, 28 |
| 6 | 2 | Network ID |
| 8 | 2 | Source ID |
| 10 | 2 | Destination ID: `0xFFFF` for Gateway control, the Gateway ID for Request and DATA |
| 12 | 4 | Sender boot ID: the session number of the Gateway, or a random nonzero value of the Client |
| 16 | 4 | Frame ID |
| 20 | 2 | Sequence: 0 in a Beacon or Grant, the low 16 bits of the frame ID in a Request or DATA, the round 0–3 in a bitmap |
| 22 | 2 | Delivery mode: `0x0100` for record delivery, 0 for single-sample delivery |
| 24 | 2 | Schedule version, 4 |
| 26 | 1 | Body length, without the security fields |
| 27 | 1 | Reserved, 0 |

| Frame | Type | Sender | Body after the 28 B header |
|---|---:|---|---|
| Beacon | `0x10` | Gateway | Period in µs (u32), roster count (u8), then node ID (u16) and byte limit (u8) per Client. Bit 7 of the byte limit marks a position that sends its Request at SF10. |
| Request | `0x13` | Client | Gateway boot ID (u32), requested bytes (u8), last ACKed frame in this session (u32, zero if absent) |
| Grant | `0x14` | Gateway | Count (u8), then granted bytes (u8), Client boot ID (u32) and DATA SF (u8) per position. An empty position has length `0xFF`, boot ID 0 and SF 0. |
| DATA | `0x11` | Client | Gateway boot ID (u32), then the granted application bytes |
| ACK bitmap | `0x12` | Gateway | Count, accepted mask and retry mask (u8 each), then one Client boot ID (u32) per position, zero if DATA was not accepted |

The codec refuses a frame with a wrong length, version, network,
destination, reserved byte or body, and a source ID outside 1–65534. The
link then checks that the sender is the Gateway or a Client in the roster,
and checks the session, the frame ID, the Grant and the receive window.
[Codec](../../src/common/protocol/multiclient_protocol.cpp)

## Secure wire v7

| Packet | Bytes on air | Protection |
|---|---:|---|
| Beacon | $`113+3\,\lvert\mathcal{S}_k\rvert`$ | 128-bit random session identifier, P-256 signature |
| Request | 69 | 128-bit Client challenge, HMAC-SHA-256 truncated to 128 bits |
| Grant | $`93+18\,\lvert\mathcal{S}_k\rvert`$ | The first 96 bits of the challenge per position, P-256 signature |
| DATA | $`48+\ell_i`$ | AES-128-CCM with a 128-bit tag |
| ACK bitmap | $`95+4\,\lvert\mathcal{S}_k\rvert`$ | P-256 signature |

$`\lvert\mathcal{S}_k\rvert`$ is the roster count and $`\ell_i`$ the number
of application bytes. The largest packet is a 237 B Grant for eight
positions. A Gateway session is one Gateway boot, or one pass of the 32-bit
frame ID. Each session has a new identifier.

**Keys.** The operator provisions a 128-bit credential generation, the
Gateway signing key, its public key and one 128-bit key per Client. The
firmware never creates or repairs these credentials. A Client key lets its
holder submit records under that Client's ID. It cannot sign Gateway control
or submit for another Client.

**Gateway control.** The signature covers the generation, the session
identifier and all packet bytes before the signature. Signatures are
deterministic ECDSA (RFC 6979) over SHA-256.

**Request.** HKDF-SHA-256 derives the MAC key from the Client key with the
generation as salt. The MAC covers the session identifier, the inner frame
and a new random challenge.

**DATA.** HKDF-SHA-256 derives the DATA key from the Client key with the
generation, session identifier and challenge as salt, under a separate
label. The 28 B header is associated data. The 13-byte nonce is header bytes
12–23 (boot ID, frame ID, sequence, delivery mode) and the byte 7. A retry
repeats the cached ciphertext and tag. Each new Request has a new challenge
and therefore a new DATA key, given a sound random source.
[CCM](https://csrc.nist.gov/pubs/sp/800/38/c/upd1/final) · [HKDF](https://datatracker.ietf.org/doc/html/rfc5869)

**Session confirmation.** A verified Beacon of an unknown session gives the
Client a tentative schedule. The Client confirms the session when a timely
Grant repeats 96 bits of its latest challenge and matches the frame, its
boot ID and the requested size. It sends no DATA before that. Until then it
keeps the state of the previous session.

**Replay.** The Gateway saves an increasing session number before its first
Beacon. A Client refuses a session below the highest one it confirmed and
stores that floor in flash. If the write fails, the floor stays in RAM and
the Client reports `floor_write_failed` (ADR-071). Within a session a Beacon
must start on the [frame grid](#frame-grid). A recorded Beacon of another
session that is not below the floor can still cause a Request once the
current session is silent. Requests to an unconfirmed session back off from
1 to 16 periods (ERR-105).

**Random source.** CTR-DRBG is seeded from the ESP32-S3 entropy source
before the radio starts. A seed with one byte value nine times in a row, or
in more than half of its bytes, keeps the radio off (ADR-073).

**Limits.** Credentials are stored in plaintext flash. Secure Boot, flash
encryption and rollback protection are off. A restored flash image can bring
back revoked credentials, so a restore requires a new generation on every
active board. Interference, traffic metadata and a compromised Gateway are
outside this protection.
[Threat model](THREAT_MODEL.md) · [Implementation](../../src/app/secure_link.cpp)

## Airtime and slot budget

Each symbol has one meaning on every current page. $`L`$ is the number of
bytes given to the LoRa modem, $`s`$ the spreading factor and $`B`$ the
bandwidth in Hz. The constants hold for SF7 to SF12 (SX1261/2 datasheet,
section 6.1.4).
[Semtech LoRa Calculator](https://www.semtech.com/design-support/lora-calculator)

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

| Symbol | Meaning | Value |
|---|---|---|
| $`u_{\mathrm{CRC}}`$, $`u_{\mathrm{IH}}`$, $`u_{\mathrm{DE}}`$ | Flags, 0 or 1: PHY CRC, implicit header, low-data-rate optimization | 1, 0, 0 for SF7–SF10 |
| $`n_{\mathrm{pre}}`$, $`n_{\mathrm{sync}}`$, $`n_0`$ | Programmed preamble symbols, fixed synchronization symbols, first payload symbols | 8, 4.25, 8 |
| $`c`$ | Symbols per coding group | 5 for CR 4/5 |
| $`B`$, $`s_{\mathrm{c}}`$, $`s_i`$ | Bandwidth, control SF, DATA SF of Client $`i`$ | 125 kHz, SF9, SF7–SF10 |
| $`s_i^{\mathrm{R}}`$ | Request SF of roster position $`i`$ | $`\max(s_{\mathrm{c}},s_i)`$, or SF10 for a [silent position](#rotating-schedule) |
| $`\mathcal{S}_k`$, $`\mathcal{G}_k`$, $`\mathcal{G}_k^{*}`$ | Roster of frame $`k`$, its granted Clients, the $`G_{\mathrm{r}}`$ longest slots of $`\mathcal{G}_k`$ | At most 8, 8 and 4 positions |
| $`\ell_i`$ | Payload ceiling for the reservation, granted bytes in the running frame | 1–64 B, default ceiling 32 B |
| $`L_{\mathrm{hdr}}`$, $`L_{\mathrm{sess}}`$, $`L_{\mathrm{tag}}`$ | Header, Gateway boot ID in DATA, authentication tag | 28 B, 4 B, 16 B |
| $`N_{\mathrm{r}}`$, $`G_{\mathrm{r}}`$ | Retry rounds, retry slots per round | 3, 4 |
| $`T_{\mathrm{B}}`$, $`T_{\mathrm{G}}`$, $`T_{\mathrm{A}}`$, $`T_{\mathrm{R},i}`$ | Airtime of one Beacon, Grant, bitmap, and Request at $`s_i^{\mathrm{R}}`$ | From the sizes in [secure wire v7](#secure-wire-v7) |
| $`\delta`$, $`T_{\mathrm{tail}}`$, $`T_{\mathrm{frame}}`$ | Slot guard, end reserve, frame period | 160 ms, 300 ms, 15 s |

![Time on air of one packet at SF7 to SF10 against its length](../research/figures/airtime.svg)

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

$`T_{\mathrm{req}}`$ covers the Request slots with their gaps and
$`T_{\mathrm{fb}}`$ the four bitmaps with their gaps. The reservation uses
$`\mathcal{G}_k=\mathcal{S}_k`$ and the payload ceilings. It therefore
covers a retry of the longest slots in every round. The Gateway checks the
inequality before it announces a roster and before it reserves a higher DATA
SF.

SF11 and SF12 stay outside the firmware. The longest DATA packet, 112 B at
SF10, takes 1.108 s, within the 2 s TX deadline of the driver.
[Airtime engine](RF_PROFILES.md#airtime-engine)

### Schedule timing

| Timing term | Value |
|---|---:|
| Retune lead | 20 ms |
| Beacon signing lead before its grid point | 220 ms |
| Beacon launch window after its grid point | 60 ms |
| Request and DATA launch window $`\delta_{\mathrm{tx}}`$ | 60 ms |
| Request and DATA slot guard $`\delta`$ | 160 ms |
| Receive half-window $`\delta_{\mathrm{rx}}`$ | 80 ms |
| Grant and bitmap launch window, including signing | 220 ms |
| Latest completion of signed control after its nominal time $`\delta_{\mathrm{sign}}`$ | 240 ms |
| Gap after the actual end of a Beacon or Grant, $`\delta_{\mathrm{req}}`$ and $`\delta_{\mathrm{first}}`$ | 340 ms |
| Gap after the nominal end of a bitmap, $`\delta_{\mathrm{after}}`$ and $`\delta_{\mathrm{close}}`$ | 580 ms |
| Gap before a bitmap, $`\delta_{\mathrm{before}}`$ and $`\delta_{\mathrm{last}}`$ | 160 ms |
| End reserve $`T_{\mathrm{tail}}`$ | 300 ms |

Request slots start from the measured end of the Beacon, and first DATA
slots from the measured end of the Grant. Retry slots follow the nominal
schedule of the bitmaps, so their gap also covers a late bitmap. A Client
checks a bitmap against the window of the round in the packet. It never
infers a retry slot from a bitmap it missed.

For current time $`t`$, start $`t_{i,a}`$ of attempt $`a`$, expected
completion $`\hat{t}_{\mathrm{rx}}`$ and observed completion
$`t_{\mathrm{rx}}`$, the first two lines give the transmit and receive
windows. The third filters the DATA SNR $`y_i^{\mathrm{D}}`$ with
$`\alpha=1/4`$. The first finite sample of a first attempt at the current SF
starts the filter.

```math
\begin{aligned}
0 &\le t-t_{i,a}<\delta_{\mathrm{tx}},\\
-\delta_{\mathrm{rx}} &\le t_{\mathrm{rx}}-\hat{t}_{\mathrm{rx}}<\delta_{\mathrm{rx}},\\
\bar{y}_i^{\mathrm{D}}
   &\gets(1-\alpha)\,\bar{y}_i^{\mathrm{D}}+\alpha\,y_i^{\mathrm{D}}.
\end{aligned}
```

The driver checks the launch window before staging a packet, before
switching the RF path and before SET_TX. A late packet is not sent. If BUSY
is high at SET_TX, the driver returns an error without waiting. SPI time, RF
switching, retune time and clock drift are NOT MEASURED.
[Derivation of each guard](RF_PROFILES.md#timing-budget)

### Frame grid

The frame grid is the set of start times of one Gateway session, 15 s apart.
Frame $`k`$ belongs to the point
$`t^{\mathrm{L}}_k=t^{\mathrm{L}}_1+(k-1)\,T_{\mathrm{frame}}`$. The frame
ID advances at every point, also when the Gateway sends no Beacon there, for
example when the airtime limit forbids it. From the last accepted Beacon
$`k_0`$ of the session a Client accepts Beacon $`k`$ only if

```math
\left|t_k-\bigl(t_{k_0}+(k-k_0)\,T_{\mathrm{frame}}\bigr)\right|
\le \varepsilon_0+\rho\,(k-k_0)\,T_{\mathrm{frame}},
```

with $`\varepsilon_0=80`$ ms and $`\rho=100`$ ppm, an assumed relative clock
error that is NOT MEASURED. The check runs before the signature check. A
recorded Beacon that is replayed later moves a schedule by at most this
bound (ERR-103). The reference $`k_0`$ expires after one hour without an
accepted Beacon. The serial log names a refused Beacon `beacon_off_lattice`.

A Beacon never starts before its grid point. A reference that no Grant
confirmed therefore gives way to a newer frame that starts earlier than the
bound allows. After such a replacement, and after the first Beacon of the
stored session following a reset, the Client uses the Beacon only as its
time reference (a reference Beacon). It sends its Request after a later
Beacon that lies on the same grid (ADR-079).

A new Gateway session listens for $`T_{\mathrm{frame}}+\delta`$ = 15.16 s
before its first Beacon. A Client treats a Beacon of a new session as stale
for the same time after the last Beacon it accepted. The schedule announced
before a Gateway reset therefore ends before the new one starts.

### Frame capacity

The table splits $`T_{\mathrm{res}}`$ of the largest group with one DATA SF
and a 32 B ceiling. Times are in seconds. Gateway control is the Beacon, the
Grant and four bitmaps.

| DATA SF | Clients per frame | Reservation | Signed Gateway control | Requests | First DATA | Retry DATA | Guards, processing and end reserve |
|---|---:|---:|---:|---:|---:|---:|---:|
| SF7 | 3 | 13.648 | 3.713 | 1.232 | 0.431 | 1.293 | 6.980 |
| SF8 | 2 | 12.664 | 3.611 | 0.821 | 0.513 | 1.539 | 6.180 |
| SF9 | 2 | 14.225 | 3.611 | 0.821 | 0.903 | 2.710 | 6.180 |
| SF10 | 1 | 12.994 | 3.426 | 0.739 | 0.862 | 2.587 | 5.380 |

First DATA is 3–7% of each reservation. A fourth SF7 Client would need
15.597 s. With three SF7 Clients all packets with every retry take 6.668 s,
and guards, processing and the end reserve take 6.980 s. The measured
signing, verification and turnaround times will decide how far the groups
can grow. The [model](../../tools/model_multiclient.py) and the host tests
compute the same reservation as the firmware.

Under a duty-cycle limit the Gateway sends a Beacon only when the limit
leaves time for the Beacon, Grant and four bitmaps of the group. A Client
sends a Request only when its limit leaves time for the Request and four
DATA attempts, all counted at SF10. Both checks add 2 s of TX watchdog time.
[Schedule feasibility](RF_PROFILES.md#schedule-feasibility)

## Rotating schedule

![One Gateway rotates through airtime-feasible groups, each using one frame](../research/figures/rotation.svg)

The registry holds 1–128 Clients with consecutive IDs that skip the Gateway
ID. With Gateway 1 and a full registry these are IDs 2–129. A sent frame is
a frame whose Beacon the Gateway completed on time. A Client is polled when
a sent frame names it.

**Rotation Mode** takes the longest run of registry positions, in ID order,
that fits the frame at the payload ceiling. For each position it uses the
larger of the desired and the reserved DATA SF. The next group starts at the
first position left out, and a sweep ends at the end of the registry. The
cursor moves only with a timely Beacon completion, so after a missed launch
the next frame starts at the same position (ERR-120). The group is selected
again and can differ if an SF changed. A build-time check shows that one
Client with 64 B at SF10 fits a frame alone.

**Freshness Mode** (`ADAPTIVE_LORA_SCHEDULER=1`) first takes the positions
that waited at least twice the rotation sweep, longest wait first. It then
adds positions by an index of the expected decrease in squared age while the
group still fits the same reservation. Within one Gateway session the poll
gap is at most $`2W+N-1`$ sent frames, for $`N`$ registered positions and
the largest rotation sweep $`W`$ in the interval. This limits the time
between polls, not between accepted records. One selection costs
$`O(N\log N+N\,G)`$ for groups of at most $`G=8`$ Clients.
[Algorithm 1 and results](../research/README.md)

A Beacon can name any registered Clients in increasing ID order. A Client
accepts the groups of both modes, so only the Gateway build differs
(ADR-075).

A position is silent when two polls in a row bring no valid Request. The
Gateway then opens its Request slot at SF10. A Request that arrives there
keeps the slot at SF10 for eight polls while the SF rule finds the DATA SF
(ADR-070).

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

The table gives the duration of one rotation sweep for a 32 B ceiling
without skipped frames. Requests use SF10 only for SF10 Clients. If silent
positions add SF10 Requests, groups of a single DATA SF stay the same at 32
B, but mixed groups can shrink: with all Requests at SF10 the mixed sweep of
128 Clients takes 1,440 s instead of 975 s. An absent Client is still
polled. Delivery also needs SF9 control in the downlink, so SF10 DATA does
not extend the coverage of the Beacon.
[Control and DATA coverage](RF_PROFILES.md#control-and-data-coverage)

## Adaptation and recovery

<img src="../research/figures/adaptive-algorithm-adr.png" alt="Algorithm 3. Default DATA SF rule at the Gateway: recent losses raise the SF, a lock and enough SNR allow the trial of a lower SF, and a failed trial is rolled back." width="480">

Algorithm 3 is the default rule for the DATA SF of one Client. Attempt
$`a=0`$ is the first attempt, and $`a=1,\dots,N_{\mathrm{r}}`$ are the retry
rounds. A first-attempt success is DATA that the application accepted from
attempt 0. All counts are in polls of that Client.
[Symbols and steps](#algorithm-notation) · [Source](../../src/app/adr_policy.cpp)

| Symbol | Meaning | Value |
|---|---|---:|
| $`N_{\mathrm{obs}}`$, $`N_{\mathrm{up}}`$ | Window of reports, misses in it that start a higher-SF trial | 3, 2 |
| $`N_{\mathrm{lock}}`$, $`N_{\mathrm{probe}}`$ | Consecutive first-attempt successes for a lock, for a lower-SF trial | 3, 6 |
| $`N_{\mathrm{ack}}`$, $`N_{\mathrm{cool}}`$ | Trial deadline, wait after a failed higher-SF trial | 6, 6 |
| $`N_{\mathrm{hold}}`$ | First-attempt successes after a rollback before the next lower-SF trial | 8 |
| $`N_{\mathrm{idle}}`$ | Polls since the last valid Request that reset the state | 4 |
| $`N_{\mathrm{fresh}}`$ | Misses that start a trial before the first accepted DATA of a session | 1 |
| $`s_i^{\mathrm{want}}`$, $`s_i^{\mathrm{res}}`$, $`s_i^{\mathrm{mem}}`$, $`s_i^{\mathrm{back}}`$ | Desired, reserved, remembered and rollback SF | SF7–SF10 |
| $`s_i^{\mathrm{del}}`$, $`k_i^{\mathrm{req}}`$, $`k_i^{\mathrm{del}}`$ | SF of the last accepted DATA, polls of the last Request and accepted DATA | |
| $`N_i^{\mathrm{first}}`$, $`N_i^{\mathrm{hold}}`$ | Current run of first-attempt successes, remaining hold | |
| $`\Gamma^{\mathrm{probe}}_{s_i-1}`$ | Filtered DATA SNR needed to try SF7, SF8 or SF9 | −3.5, −6, −8.5 dB |

**Loss evidence.** $`M^{\mathrm{R}}_s=y^{\mathrm{R}}+b_s-\Gamma_s`$ is the
margin of the current Request SNR at DATA SF $`s`$. The indicator $`e`$ is
one if a retry succeeds, or if no DATA arrives and
$`M^{\mathrm{R}}_s<M_{\mathrm{up}}`$. It is zero if a local fault left only
the first slot observed. The indicator $`e^{\mathrm{miss}}`$ is one if no
DATA was accepted although the Gateway listened in the slot of the first
attempt. Absence, a refusal by the application and a local radio fault in
that slot give no report.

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

**Raise.** Either condition starts a trial at the next higher SF. The next
Grant uses the SF if the reservation of the whole roster still fits. A poll
without accepted DATA at the trial SF moves the trial one SF higher. A
Request that acknowledges DATA accepted at the trial SF confirms the trial.
This acknowledgment is called the receipt. If the group has no room, the
Client keeps a lower granted SF and the trial waits, because the next group
is sized for the desired SF. The trial is rolled back after such a poll at
SF10 or at its deadline.

**Lock.** Three consecutive first-attempt successes and a receipt at the
same SF lock it. The lock stores $`s_i^{\mathrm{mem}}`$ and releases a
higher reservation. A receipt at a higher SF also raises
$`s_i^{\mathrm{mem}}`$.

**Lower.** After a lock, the end of the hold and six first-attempt
successes, a receipt at the current SF and a filtered SNR of at least
$`\Gamma^{\mathrm{probe}}_{s_i-1}`$ start a trial one SF lower. The higher reservation stays until the lower SF
locks. The trial is rolled back when a first attempt fails or the deadline
passes without a receipt.

**Idle.** When $`N_{\mathrm{idle}}`$ polls pass without a valid Request, the
Gateway drops the samples and the higher reservation. A returning Client of
the same boot starts from the remembered SF, or from a trial of the SF of
the last accepted DATA if that was higher. A new Client boot or Gateway
session clears all state.

**Session start.** Before the first accepted DATA of a session, one miss
starts the trial if the Request margin is below $`M_{\mathrm{down}}`$ or
absent. An SF10 loss that the Request margin does not confirm then keeps the
trial until its deadline. A Request that arrives in the SF10 slot of a
silent position starts a trial at SF10 or moves the running trial there,
unless its SNR is at least −8.5 dB. Such a Request would also have arrived
at SF9 (ADR-060, ADR-078, ADR-081).

**Retries.** The Gateway grants a retry only to a Client with a Grant whose
DATA has not arrived, and at most four per round. It opens the slots only if
its bitmap completed in time. Every bitmap repeats all accepted positions,
so a later bitmap can acknowledge an earlier DATA packet.

### Loss-cause-aware ADR

`ADAPTIVE_LORA_ADR_RULE` selects one of two optional margin rules. They
replace the first condition above and the SNR condition for a lower SF. The
second condition, the reservation, the receipt and the rollback stay.

#### Kalman estimator

`MARGIN_KALMAN` tracks the SNR level $`\mu`$ in dB and its slope
$`\dot{\mu}`$ in dB per report $`\nu`$. The observation $`y_\nu`$ is the
Request SNR. Without it, the estimator uses the DATA SNR minus the offset
$`b_s`$.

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

$`\mathbf{P}`$ is the state covariance, $`\mathbf{Q}`$ the process noise,
$`\sigma_y^2`$ the measurement variance and $`\mathbf{K}_\nu`$ the gain. The
first finite sample sets the level, a zero slope and the diagonal covariance
$`(\sigma_y^2,P_{\dot\mu,0})`$. A report without a finite SNR keeps the
prediction. Absent and excluded reports do not advance the filter. One step
is one report, not a fixed time. The filter does not reject outliers.

`MARGIN_EWMA` uses $`r=y_\nu-\mu`$, then $`\mu\gets\mu+\alpha r`$ and
$`\sigma^2\gets(1-\alpha)(\sigma^2+\alpha r^2)`$, without a slope. A report
without a finite SNR changes nothing.

| Quantity | Provisional value |
|---|---|
| SNR threshold $`\Gamma_s`$ at SF7, SF8, SF9, SF10 | −7.5, −10, −12.5, −15 dB |
| Offset $`b_s`$, DATA SNR minus Request SNR | 0 dB |
| Margin $`M_s=\hat{y}+b_s-\Gamma_s-c_\sigma\sigma_{\hat{y}}`$ | $`c_\sigma=1`$ |
| Evidence $`E\gets\gamma E+\beta`$ | $`\gamma=0.75`$; $`\beta=1.0`$ for a complete loss with $`e=1`$, 0.4 for a success by retry, else 0 |
| Raise the SF | $`e=1`$, $`E\ge E_{\mathrm{up}}=1.5`$ and $`M_s<M_{\mathrm{up}}=0`$ dB |
| Try a lower SF | Lock, receipt, six first-attempt successes and $`M_{s-1}\ge M_{\mathrm{down}}=4`$ dB |
| EWMA | $`\alpha=0.25`$ |
| Kalman | $`\sigma_\mu^2=0.16`$, $`\sigma_{\dot\mu}^2=0.01`$, $`\sigma_y^2=1.0`$, $`P_{\dot\mu,0}=0.25`$ |

From zero, $`n`$ equal weights give $`E_n=\beta\,(1-\gamma^n)/(1-\gamma)`$.
The evidence passes $`E_{\mathrm{up}}`$ after two complete losses or ten
successes by retry in a row. No value is calibrated with field data. RSSI is
logged and does not start a trial.

Each `V3_LINK_SAMPLE` line reports one roster position. `class` is
`OK_FIRST`, `RESCUED_SAME_SF`, `LOST_ALL`, `PRIMARY_MISS` (only the first
slot was observed), `ABSENT` (no valid Request) or `EXCLUDED` (local timing
fault or refusal by the application). Missing numbers are `N/A`. The field
`adr` names the action:

| `adr` value | Meaning |
|---|---|
| `step_up`, `recovery_probe` | A higher-SF trial starts from the first or the second condition |
| `recovery_next` | The trial moves one SF higher |
| `recovery_wait_ack`, `recovery_confirmed` | DATA arrived and the receipt is missing; the receipt arrived |
| `recovery_budget` | The granted SF is below the trial SF. The trial waits, or ends with `decision=rollback` at the deadline. |
| `recovery_retry` | A loss at SF10 keeps the trial, at session start or with `ADAPTIVE_LORA_SF10_RETRY` |
| `recovery_failed`, `recovery_cooldown` | The trial was rolled back; a new trial must wait |
| `loss_unconfirmed` | No DATA arrived and the Request margin does not explain the loss |
| `probe_lower`, `rollback`, `probe_no_receipt` | A lower-SF trial starts; it ended after a failed first attempt; it ended without a receipt |
| `budget_limited` | The granted SF differs from the desired SF because the frame had no room |
| `timing_invalid`, `rx_window_unobserved` | The Gateway missed its own schedule or did not listen in a slot. This is no radio loss and gives no report. |
| `absent`, `app_refused` | No valid Request arrived; the application refused the DATA |
| `locked`, `locked_within_budget` | The SF is locked; it is locked at a granted SF below the desired one, which becomes the desired SF |
| `ceiling` | The losses ask for a higher SF, but the DATA SF is already SF10. The lock is released. |
| `observe`, `primary_loss` | No action; the first slot brought no DATA and the later slots were not all observed |
| `fixed_sf` | The build grants only SF7 |

`margin` describes the granted SF. `score` is the value before a new trial
clears it. Both are `N/A` with the default rule.

`ADR_PROBE` with `result=expired` reports a trial that ended between two
reports. The Gateway cannot distinguish a lost Grant from lost DATA. Compare
the Client log before naming a cause.

<a name="algorithm-notation"></a>

## Protocol pseudocode notation

[Algorithm 1](../../README.md#algorithm-1-gateway-scheduling) uses the
symbols of the [research report](../research/README.md).
[Algorithm 2](../../README.md#algorithm-2-client-delivery) and Algorithm 3
call these steps:

| Algorithm | Step or name | Meaning |
|---|---|---|
| 2 | `ReceiveBeacon` | Accept a Beacon after the frame grid, session and signature checks. |
| 2 | `MyTurn` | The Beacon names this Client, a payload is pending, and the Beacon is not a [reference Beacon](#frame-grid) (ADR-079). |
| 2 | `PendingPayload` | Read the pending payload $`D`$ from the port. Its size includes the 6 B record header with record delivery. A `LATEST_VALUE` queue can replace it until the Request, so the size is checked at the Beacon and again at the Request slot. |
| 2 | `SlotOpen` | The Request slot is reached within its launch window, and no backoff for an unconfirmed session is active. |
| 2 | `ReserveAirtime` | The airtime limit leaves time for one Request and $`N_{\mathrm{r}}+1`$ DATA attempts at SF10, plus 2 s of TX watchdog time. |
| 2 | `RequestGrant` | Send the Request in its slot. Accept a timely signed Grant only if session, frame, Client boot ID, length and challenge match. Confirm the session and try to save a raised floor. |
| 2 | `SendData` | Round 0 uses the first DATA slot. A later round needs a retry grant and an open slot, and repeats the sealed bytes. The result says whether the transmission started. |
| 2 | `ReceiveBitmap` | Return the accepted set $`\mathcal{A}`$, the retry set $`\mathcal{R}`$ and validity $`v`$. Without a valid bitmap of this round both sets are empty and $`v=0`$, so the next round has no retry. |
| 2 | `PENDING` | No DATA was sent. This is not a final result, and the payload waits for a later frame. |
| 2 | `NOT_ADMITTED` | $`D`$ is larger than the byte limit in the Beacon. The FIFO of the default firmware keeps the record. |
| 2 | `ACCEPTED` | DATA was sent and a valid bitmap lists the Client. With record delivery the queue then removes the first record, and keeps it if the removal fails. |
| 2 | `MISSING` | DATA was sent and the valid bitmap of round $`N_{\mathrm{r}}`$ does not list the Client. DATA that the application refused also ends here. |
| 2 | `UNKNOWN` | DATA was sent and no valid bitmap of round $`N_{\mathrm{r}}`$ arrived, also if an earlier bitmap was valid. |
| 3 | `ExpireTrial`, `ApplyReceipt` | End an overdue trial when the poll starts. When the Request arrives, apply its receipt and the idle rule. |
| 3 | `StartTrial`, `Rollback` | Change $`s_i^{\mathrm{want}}`$ and keep the old SF. A rollback restores it, starts the hold and, after a higher-SF trial, the wait $`N_{\mathrm{cool}}`$. |
| 3 | $`o_i`$ | Outcome of the poll: success at the first attempt, success by a retry, loss, or absent and excluded. |
| 3 | $`N_i^{\mathrm{need}}`$ | Misses that start a trial: $`N_{\mathrm{fresh}}`$ before the first accepted DATA of the session if the Request margin is below $`M_{\mathrm{down}}`$ or absent, else $`N_{\mathrm{up}}`$. |

<a name="integration-prompt"></a>

## Integration

Run `Esp32Firmware` on the supported Heltec board and call its `setup()` and
`loop()` from one task. Pin the commit, the build flags, the dependencies
and the partition table. Another board needs its own radio and flash
validation. [ESP32 adapter](../../src/app/esp32_firmware.h) ·
[Build options](CONFIGURATION.md#build-options)

1. Provision the Clients with workload `application`, and the same delivery
   mode and network settings on every board. Record delivery is on by
   default and needs 6 B of the payload ceiling, so 32 B leave 26 B for the
   application. [Configuration](CONFIGURATION.md#delivery-mode)
2. Define a versioned binary payload with byte order, units, sampling time
   and a stable measurement ID. Submit it with
   `Esp32Firmware::submitPayload` from the firmware loop. A sampling task
   passes its bytes to that loop through its own synchronized buffer. The
   Client FIFO holds eight records, and one record can go out per poll.
   [Payload boundary](../../src/app/payload_port.h)
3. Attach a `RecordSink` on the Gateway before `setup()`. The default
   firmware accepts it only with record delivery on. Without it the Gateway
   acknowledges a record when its metadata line enters the serial log. The
   measurement is not stored. The bytes are valid only during the callback,
   so copy them.
4. Test the receiver on the host first: an ACK lost after a commit, a
   refused or slow store, a full queue, and a reset of each role and of
   both. Callback and flash times on the board are NOT MEASURED.
   [Open bench work](../agents/STATE.md) · [Agent handover](OPERATIONS.md)

| Submit result | Meaning and action |
|---|---|
| `QUEUED` | The bytes were copied. With record delivery the flash commit is confirmed. |
| `BUSY` | The port is occupied, no safe flash write is possible now, or a mode change is pending. Keep the sample and try again. |
| `QUEUE_FULL` | Keep the new sample or apply a loss policy. The FIFO keeps its older records. |
| `STORE_FAILED` | Report a storage fault. Resolve the uncertain commit with the same measurement ID. |
| `TOO_LARGE`, `INVALID_BYTES` | Correct the size or the buffer. |
| `INACTIVE` | Check the role, the configuration and a pending reboot. With a valid FIFO, submission still works while the radio is down. |

`payloadResult()` returns the latest link outcome. It is not a receipt for
one submitted record.

### Delivery semantics

The Gateway counts four stages: a received packet (`rx_packets`), a verified
packet (`authenticated`), acceptance by the application (`app_accepted`) and
durable storage (`app_persisted`).

| Sink result | ACK bit | Meaning |
|---|---|---|
| `REFUSED` | No | The application did not take the record. The link does not offer it again in this frame. |
| `ACCEPTED` | Yes | The application took the record. A Gateway reset can still lose it. |
| `PERSISTED` | Yes | The record is in durable storage. |
| `DUPLICATE` | Yes | An earlier copy was accepted. |

A boolean `Receiver` maps `true` to `ACCEPTED` and `false` to `REFUSED`.
Wire v7 does not tell the Client whether a record is durable. An application
that needs this meaning returns `PERSISTED` only after the commit. If the
commit takes too long for the callback:

1. Copy the record to a bounded buffer and return `REFUSED`.
2. Commit it outside the callback, with its measurement ID.
3. When the same measurement ID is offered again, return `DUPLICATE` only if
   its commit is confirmed, else `REFUSED`.

Record delivery offers the record again at a later poll. With single-sample
delivery the application on the Client has to submit it again. Do not return
`ACCEPTED` for a record that is only in RAM: the duplicate filter then
acknowledges every repeat, and a Gateway reset loses the record. The
callback runs inside the DATA slot, and `worst_sink_us` reports its longest
time.

Within a frame the application sees one authenticated DATA packet at most
once. From the Request until the end of that exchange the payload cannot
change (ERR-109). With single-sample delivery the application handles an
unconfirmed result. With record delivery the FIFO offers the same record
again at later polls, also after a reset, until it is acknowledged. The link
gives no order across Clients.

### Bounded queue and duplicate filter

| Policy of [`PayloadQueue`](../../src/app/payload_queue.h) | Use | When full |
|---|---|---|
| `LATEST_VALUE` | Only the newest value matters | The new value replaces the waiting one, and the one in the link until its Request (`superseded`) |
| `ORDERED` | Samples in order | `REJECT_NEW` returns `QUEUE_FULL`; `DROP_OLDEST` removes the oldest sample that the link does not hold (`evicted`) |
| `STORE_AND_FORWARD` | Samples that survive a Client reset | Returns `QUEUE_FULL` and keeps every record in a `RecordStore` |

The default firmware runs `STORE_AND_FORWARD` on the `alora_fifo` partition
with eight records and no attempt limit. It keeps a record that a smaller
announced ceiling refused. A sample leaves a queue as `delivered`,
`superseded`, `evicted`, `expired` or `not_admitted`. `ORDERED` and
`LATEST_VALUE` need an attempt limit of 1–32.

A `RecordStore` must commit atomically, keep the FIFO order and stay
unchanged after a failed call. If removing the first record fails, the queue
holds the later records and tries again once per frame period. A power loss
before the removal can repeat a record with the same identity (ERR-147).
More stored records than the configured capacity, or two with the same
identity, keep the queue inactive and the store intact, so check the result
of `begin()`. Restore the former capacity and send the records before you
reduce it. A store call must return in bounded time, because it runs in the
firmware loop.

A custom queue needs an application that builds its own `FirmwareRuntime`
without the managed delivery store, and calls `attachQueue` before
`setup()`. `Esp32Firmware` always contains that store. There a custom queue
stops the start with `delivery_queue_conflict` when record delivery is on
and with `delivery_adapter_requires_on` when it is off.

The record header is a 32-bit stream ID, chosen at each Client start, and a
16-bit sequence that wraps after 65,536 records. It travels inside the
encrypted payload. On the Gateway `RecordSink` removes it, passes each new
record on once and answers a repeat with `DUPLICATE`. Its filter keeps two
streams per Client and 32 sequence numbers per stream, in RAM. It refuses a
record that is older than this window. After a Gateway reset only the
application can detect a repeat. Use the network, Client ID and measurement
ID as its key.

### Separate application output

`ApplicationRecordOutput` is a reference sink for `RecordSink`. The default
firmware does not use it. It writes one ASCII line per record through an
enqueue callback of the application:

```text
ALORA1,client_id,stream_id,sequence,gateway_boot,client_boot,body_length,body_hex<LF>
```

Numbers are unsigned decimal. `body_length` is 0–58 bytes, with two
lowercase hexadecimal digits per byte. The callback copies the whole line
and returns true, or returns false and takes nothing. The output then
returns `ACCEPTED` or `REFUSED`. A Gateway reset can lose an accepted line
before the host reads it. Keep this stream off the diagnostic console. Start
a new stream ID before record 65,537 if the CSV identity must stay unique.
[Collect application records](OPERATIONS.md#collect-application-records)

## Board reference

The Heltec V3.4 carries an ESP32-S3, an SX1262 and a CP2102 on UART0. The
V3.2 schematic is the electrical reference.

| Function | GPIO |
|---|---|
| SX1262 NSS, SCK, MOSI, MISO, reset, BUSY, DIO1 | 8, 9, 10, 11, 12, 13, 14 |
| Display SDA, SCL, reset, Vext (active low) | 17, 18, 21, 36 |

DIO2 controls the RF switch and DIO3 supplies the 1.8 V TCXO. The PA
overcurrent limit is 140 mA. The board profile allows 902–928 MHz and −9 to
22 dBm. [Board profile](../../include/board_profile.h) ·
[Heltec schematic](https://s.heltec.cn/download/WiFi_LoRa_32_V3/WiFi_LoRa_32_V3.2_Schematic_Diagram.pdf)
