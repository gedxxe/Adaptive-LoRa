# Protocol and equations

[Configuration](CONFIGURATION.md) · [RF profiles](RF_PROFILES.md) · [Threat model](THREAT_MODEL.md) · [简体中文](../zh-CN/SCHEDULED_LINK.md)

Wire v8, schedule revision 5, changed from v7. One half-duplex Gateway serves
up to 128 registered Clients on one LoRa channel. On-air behavior is NOT MEASURED.

## Wire format

There are two packet types. The signed Beacon at SF9 carries the slot table
and the ACK for the last sent frame. Each entry gives a unique registry
position, DATA SF7 to SF10 and a payload ceiling from 1 to 64 B. A Client with
a queued record sends one authenticated, encrypted DATA in its assigned
slot. An empty queue sends nothing. A repeat needs another slot in a later frame.

<a name="secure-wire-v7"></a>

## Secure wire v8

The Beacon contains the Gateway session and frame number, calendar period,
slot entries, and ACK information. With $`n`$ current slots, $`m`$ previous slots
described by the ACK and $`e`$ tag echoes, its length is

```math
B(n,m,e)=115+2n+\lceil m/8\rceil+9e\le237\ \mathrm{B},
\qquad n,m\le32,\quad e\le\min(m,6).
```

The ACK uses one bit per previous slot. Each echo adds the slot number and
8 B from the DATA authentication tag. `ackBack` is the frame-number difference
from the previous sent frame, from 1 to 255. Zero indicates no ACK section.
The Client checks the ACK against its last transmission before using the new
slot table. It checks epoch, session, frame, previous slot count, slot and its
pending record and boot number. An ACK for an unconfirmed transmission also
needs the matching tag echo. If the echo does not fit, the Client keeps the
record and can send it again when polled. The Gateway echoes only while the
authenticated confirmation bit at DATA header byte 27 is zero.

A DATA packet with $`L`$ payload bytes is $`49+L`$ B. The Client selects the head
of its queue when sealing the DATA, including a record ready after the Beacon.
The next-sample hint counts 15 s grid intervals from the start of this
Beacon, even when the Gateway skips later grid points.
`1` means ready by the next Beacon, `0` means unknown and `255` means far.
See [boot numbers and key separation](THREAT_MODEL.md#cryptographic-design).

## Airtime and slot budget

### Schedule timing

The planned start of the first slot is 340 ms after Beacon end. The slot
length is $`\tau_i=T_{\mathrm{D}}(s_i,L_i)+140\ \mathrm{ms}`$, using the
announced ceiling $`L_i`$. The 140 ms include the 60 ms launch window,
40 ms for CCM, 20 ms for the sink and 20 ms for retuning. The next slot starts
at the end of the reserved slot, even if DATA is shorter or absent.

```math
T_{\mathrm{cal}}(\mathcal{S})=T_{\mathrm{B}}(n,m,e)
+\sum_{i\in\mathcal{S}}\tau_i+1020\ \mathrm{ms}\le T_{\mathrm{f}},
\qquad T_{\mathrm{f}}=15\ \mathrm{s}.
```

The 1020 ms sum is 60 ms for Beacon launch spread, 340 ms before the first
slot, a 400 ms tail and 220 ms to prepare the next Beacon. These are design
budgets. [Timing procedure](EXPERIMENT_PROCEDURES.md#p3-check-slot-timing)

### Frame grid

The Gateway paces Beacons on the 15 s grid. A deferred grid point advances
the frame number but does not consume a sent frame or a roster turn.
The next sent Beacon carries the ACK, subject to the `ackBack` range. A
Client needs a valid Beacon and its own slot before transmitting. After a
Gateway restart, the hold with span 1 is 15.160 s before a new Beacon can be sent.
The airtime account can hold it longer. [Pacing and duty](RF_PROFILES.md#airtime-accounting)

### Frame capacity

**ANALYTICAL.** Calculated with the airtime functions in
[`model_beacon_frame.py`](../../tools/model_beacon_frame.py), using the
340 ms gap and 400 ms tail above. PHY: 125 kHz, CR 4/5, 8-symbol preamble,
explicit header and CRC. Capacity assumes 32 B payload, $`m=n`$, $`e=0`$ and
no airtime deferrals.

| SF | DATA (ms) | Slot (ms) | Slots per frame |
|---|---:|---:|---:|
| 7 | 143.616 | 283.616 | 32 |
| 8 | 256.512 | 396.512 | 32 |
| 9 | 472.064 | 612.064 | 21 |
| 10 | 862.208 | 1002.208 | 13 |

With 11, 9, 5 and 3 slots at SF7 to SF10, the 175 B Beacon takes 902.144 ms
and the calendar takes 14.677472 s. With 128 Clients, a homogeneous SF10
sweep at 32 B takes $`W=\lceil128/13\rceil=10`$ sent frames. The Adaptive Mode
target bound is $`2W=20`$ sent frames. This calculation assumes the stated
capacity throughout. Tag echoes and admission limits can reduce it.

## Rotating schedule

Adaptive Mode is the default. It fills the frame in this order:

1. Clients waiting more than $`W`$ sent frames, longest wait first.
2. Due probes of silent Clients. Silence requires at least two unanswered
   polls and two expected samples. A probe is due when time since the last
   poll reaches 15% of the silence.
3. Positive index, largest first.
4. Other Clients, longest wait first.

The index is $`I_i=\sqrt{\hat\lambda_i}\,q_i\,d_i\,(A_i^2-z_i^2)`$.
The learned rate $`\hat\lambda_i`$ comes from record numbers.
The probability $`q_i`$ is 0 or 1 with a known hint, and
$`1-e^{-\hat\lambda_i(k-p_i)}`$ otherwise. Here $`k`$ is the current frame,
$`p_i`$ the last poll, $`d_i`$ the delivery estimate, $`A_i`$ the age of the
last delivered sample and $`z_i`$ the estimated age of the waiting sample.
The selector skips an entry that does not fit and tries the next one.

Rotation Mode takes consecutive entries in registry order and resumes at
the next entry on the next sent Beacon. Both modes use the same wire, pacing
and SF rule.

## Adaptation and recovery

### Loss-cause-aware ADR

DATA starts at SF9. The Gateway uses DATA SNR with EWMA gain 0.25 and
thresholds −7.5, −10, −12.5 and −15 dB for SF7 through SF10. It subtracts a
bias bounded to ±8 dB from the SNR and requires another 1.5 dB of margin
before lowering SF. An answer lowers the bias by 0.05 dB. Each proven loss
adds 0.10 dB in a full frame or 0.45 dB with spare time. A loss counts when
a sample was due, the next answer has the same boot number, and the loss
run is at most two. A frame has spare time when every Client with priority
tier above zero got a slot.

Two consecutive due misses raise the next slot by one SF, up to SF10.
A silent or never-heard Client uses its last SF, with SF10 at every third
probe. An empty slot alone does not prove a loss.

## Integration

### Delivery semantics

The ACK means that the Gateway sink accepted the record or recognized
a duplicate. See [delivery modes](CONFIGURATION.md#delivery-mode) and
[operating procedures](OPERATIONS.md#delivery-semantics).

### Separate application output

Use the [application interface](OPERATIONS.md#connect-an-application).
Use its application output for the data and serial diagnostics for link events.

## Board reference

See [setup](BENCH_RUNBOOK.md#before-powering-a-board) and
[RF profiles](RF_PROFILES.md#profiles).
