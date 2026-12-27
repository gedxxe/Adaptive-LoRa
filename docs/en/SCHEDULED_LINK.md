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
needs the matching tag echo. The Gateway keeps room for one echo when it chooses
the slots. If an echo does not fit, the Client keeps the
record and can send it again when polled. The Gateway echoes only while the
authenticated confirmation bit at DATA header byte 27 is zero.

A DATA packet with $`L`$ payload bytes is $`49+L`$ B. The Client selects the head
of its queue when sealing the DATA, including a record ready after the Beacon.
The next-sample hint counts 15 s grid intervals from the start of this
Beacon, even when the Gateway skips later grid points.
`1` means ready by the next Beacon, `0` means unknown and `255` means at least 255 grid intervals. The Gateway uses the learned rate for hints `0` and `255`.
See [boot numbers and key separation](THREAT_MODEL.md#cryptographic-design).

### Packet layout

All numbers are little endian. Every packet starts with a header of 28 B.

| Offset | Size | Header field | Beacon | DATA |
|---:|---:|---|---|---|
| 0 | 2 | Magic `0x4D4C` | | |
| 2 | 1 | Wire version | 8 | 8 |
| 3 | 1 | Packet type | Beacon | DATA |
| 4 | 1 | Reserved, 0 | | |
| 5 | 1 | Header size, 28 | | |
| 6 | 2 | Network ID | | |
| 8 | 2 | Source ID | Gateway | Client |
| 10 | 2 | Destination ID | Group | Gateway |
| 12 | 4 | Gateway session | | |
| 16 | 4 | Frame number, from 1 | | |
| 20 | 1 | Slot | 0 | Slot of this DATA |
| 21 | 1 | SF | 0 | SF of this DATA |
| 22 | 2 | Reserved, 0 | | |
| 24 | 2 | Schedule revision, 5 | | |
| 26 | 1 | Length | Body, $`7+2n+\lceil m/8\rceil+9e`$ B | Payload, B |
| 27 | 1 | Boot confirmed | 0 | 1 after the echo, else 0 |

The body of the Beacon follows its header:

| Size | Field |
|---:|---|
| 4 | Frame period, µs, 15,000,000 |
| 1 | Number of slots $`n`$ |
| 1 | `ackBack`: distance to the acknowledged frame, 0 for none |
| 1 | Slots $`m`$ of the acknowledged frame |
| $`2n`$ | For each slot the registry position, then SF − 7 in the two high bits and the payload ceiling − 1 in the six low bits |
| $`\lceil m/8\rceil`$ | Acknowledgment bits, bit 0 of the first byte for slot 0 |
| $`9e`$ | For each echo the slot number and the first 8 B of its DATA tag |

After the body come the 16 B epoch and the 64 B signature. After the header of DATA
come the boot number (4 B), the announced sample time (1 B), the encrypted payload and
the 16 B tag. [Source](../../src/common/protocol/beacon_frame.h)

## Airtime and slot budget

$`L`$ is the number of bytes given to the LoRa modem, $`s`$ the spreading factor and
$`B_{\mathrm{w}}`$ the bandwidth in Hz. The constants hold for SF7 to SF12
(SX1261/2 datasheet, section 6.1.4).
[Semtech LoRa Calculator](https://www.semtech.com/design-support/lora-calculator)

```math
\begin{aligned}
T_{\mathrm{sym}}(s)&=\frac{2^{s}}{B_{\mathrm{w}}},\\
n_{\mathrm{code}}(L,s)
  &=\max\!\left(0,\left\lceil
     \frac{8L-4s+28+16\,u_{\mathrm{CRC}}-20\,u_{\mathrm{IH}}}
          {4\,(s-2\,u_{\mathrm{DE}})}
     \right\rceil\right),\\
T_{\mathrm{air}}(L,s)
  &=\bigl(n_{\mathrm{pre}}+n_{\mathrm{sync}}+n_0+c\,n_{\mathrm{code}}(L,s)\bigr)\,T_{\mathrm{sym}}(s).
\end{aligned}
```

| Symbol | Meaning | Value |
|---|---|---|
| $`u_{\mathrm{CRC}}`$, $`u_{\mathrm{IH}}`$, $`u_{\mathrm{DE}}`$ | Flags, 0 or 1: PHY CRC, implicit header, low-data-rate optimization | 1, 0, 0 for SF7 to SF10 |
| $`n_{\mathrm{pre}}`$, $`n_{\mathrm{sync}}`$, $`n_0`$ | Preamble symbols, fixed synchronization symbols, first payload symbols | 8, 4.25, 8 |
| $`c`$ | Symbols per coding group | 5 for CR 4/5 |
| $`B_{\mathrm{w}}`$ | Bandwidth | 125 kHz |
| $`T_{\mathrm{B}}(n,m,e)`$ | Airtime of a Beacon, $`T_{\mathrm{air}}(B(n,m,e),9)`$ | 0.636 s for one slot, 1.168 s at 237 B |
| $`T_{\mathrm{D}}(s,L)`$ | Airtime of DATA with $`L`$ payload bytes, $`T_{\mathrm{air}}(49+L,s)`$ | 0.144 s to 0.862 s with 32 B |

SF11 and SF12 stay outside the firmware. [Airtime engine](RF_PROFILES.md#airtime-engine)

### Schedule timing

<img src="../research/figures/airtime.svg" alt="Time on air of the scheduled PHY against packet length for SF7 to SF10" width="60%">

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
Gateway restart, the hold is 15.160 s before a new Beacon can be sent.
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
sweep at 32 B takes $`W=\lceil128/13\rceil=10`$ sent frames. In Adaptive Mode
every Client gets a slot at least once in $`2W=20`$ sent frames. $`W`$ is computed
with the largest acknowledgment and one tag echo. The transmit-time limit can
lengthen the time between two sent frames, not their number.
[Proof](../research/README.md#bound-on-the-wait)

## Slot selection

Adaptive Mode is the default. It fills the frame in this order:

1. Clients waiting more than $`W`$ sent frames, longest wait first.
2. Due probes of silent Clients. Silence requires at least two unanswered
   polls and two expected samples. A probe is due when time since the last
   poll reaches 15 % of the silence.
3. Positive index, largest first.
4. Other Clients, including silent Clients whose probe is not due, longest wait first.

The index is $`I_i=\sqrt{\hat\lambda_i}\,q_i\,d_i\,(A_i^2-z_i^2)`$.
The learned rate $`\hat\lambda_i`$ is a moving average of new record numbers per frame
between two accepted records. After a backlog, and with random reports, it can be far
above the report rate until later records lower it.
The probability $`q_i`$ is 0 or 1 with a known hint, and
$`1-e^{-\hat\lambda_i(k-p_i)}`$ otherwise. Here $`k`$ is the current frame,
$`p_i`$ the last poll, $`d_i`$ the delivery estimate, $`A_i`$ the number of frames since
the Gateway received the last accepted sample and $`z_i`$ the estimated age of the waiting sample.
The selector skips an entry that does not fit and tries the next one.

Rotation Mode takes consecutive entries in registry order and resumes at
the next entry on the next sent Beacon. Both modes use the same wire, pacing
and SF rule.

## Adaptation and recovery

### SF rule

DATA starts at SF9. The Gateway uses DATA SNR with EWMA gain 0.25 and
thresholds −7.5, −10, −12.5 and −15 dB for SF7 through SF10. It subtracts a
bias bounded to −4 through +8 dB from the SNR and requires another 1.5 dB of margin
before lowering SF. An answer lowers the bias by 0.05 dB. Each qualifying unanswered poll
adds 0.10 dB in a full frame or 0.45 dB with spare time. An unanswered poll counts when
a sample was due and the next DATA has the same boot number. A longer run counts
as two polls. A missed Beacon can cause an unanswered poll. A frame has spare time when every Client with priority
tier above zero got a slot.

Two consecutive due misses raise the next slot by one SF, up to SF10.
A silent or never-heard Client uses its last SF, with SF10 at every third
probe. Authenticated DATA counts as an answer even if the application refuses
the record. A refusal leaves the ACK bit clear and makes a confirmed Client due in the next frame.
An unconfirmed Client waits longer after each try without an ACK, up to 16 frames. After
its refusal the Gateway therefore uses the learned report rate and not a due time.

## Integration

Run `Esp32Firmware` on the supported Heltec board and call its `setup()` and
`loop()` from one task. Pin the commit, the build flags, the dependencies
and the partition table. Another board needs its own radio and flash
validation. [ESP32 adapter](../../src/app/esp32_firmware.h) ·
[Build options](CONFIGURATION.md#build-options)

1. Provision the Clients with workload `application`, and the same network
   settings on every board. The record header takes 6 B of the payload
   ceiling, so 32 B leave 26 B for the application. Record delivery is on by
   default, and a Gateway accepts Clients of either delivery mode. [Configuration](CONFIGURATION.md#delivery-mode)
2. Define a versioned binary payload with byte order, units, sampling time
   and a stable measurement ID. Submit it with
   `Esp32Firmware::submitPayload` from the firmware loop. A sampling task
   passes its bytes to that loop through its own synchronized buffer. The
   Client FIFO holds eight records, and one record goes out per slot. Call
   `Esp32Firmware::setNextSampleAt` with the time of the next sample in
   microseconds of the board clock. 0 means that it is not known.
   When you give up a refused sample, call `Esp32Firmware::skipSample` once.
   [Payload boundary](../../src/app/payload_port.h)
3. Attach a `RecordSink` on the Gateway before `setup()`. Without
   it the Gateway
   acknowledges a record when its metadata line enters the serial log. The
   measurement is not stored. The bytes are valid only during the callback,
   so copy them.
4. Test the receiver on the host first, with the cases in
   [Connect an application](OPERATIONS.md#connect-an-application). Callback
   and flash times on the board are NOT MEASURED.
   [Open bench work](../agents/STATE.md)

| Submit result | Meaning and action |
|---|---|
| `QUEUED` | The bytes were copied. With record delivery the flash commit is confirmed. |
| `BUSY` | The port is occupied, no safe flash write is possible now, or a mode change is pending. Keep the sample and try again. |
| `QUEUE_FULL` | Keep the new sample or apply a loss policy. The FIFO keeps its older records. |
| `STORE_FAILED` | Report a storage fault. Resolve the uncertain commit with the same measurement ID. |
| `TOO_LARGE`, `INVALID_BYTES` | Correct the size or the buffer. An empty sample is refused. |
| `INACTIVE` | Check the role, the configuration and a pending reboot. With a valid FIFO, submission still works while the radio is down. |

Only `QUEUED` uses a record number, so a new try with the same sample is
free. The Gateway learns the report rate from these numbers. `skipSample`
leaves a gap of one for a sample that is never sent. The built-in periodic
sampler calls it for each refused sample. A gap grows to at most 32,000
numbers, and a number that is still in the FIFO is not used again.

`payloadResult()` returns the latest link outcome. It is not a receipt for
one submitted record.

### Delivery semantics

The Gateway counts four stages: a received packet (`rx_packets`), a verified
packet (`authenticated`), acceptance by the application (`app_accepted`) and
durable storage (`app_persisted`).

| Sink result | ACK bit | Meaning |
|---|---|---|
| `REFUSED` | No | The application did not take the record. It comes again in a later slot. |
| `ACCEPTED` | Yes | The application took the record. A Gateway reset can still lose it. |
| `PERSISTED` | Yes | The record is in durable storage. |
| `DUPLICATE` | Yes | An earlier copy was accepted. If the application refused this record in its last offer, the Gateway counts it now, as accepted and stored. |

A boolean `Receiver` maps `true` to `ACCEPTED` and `false` to `REFUSED`.
Wire v8 does not tell the Client whether a record is durable. An application
that needs this meaning returns `PERSISTED` only after the commit. If the
commit takes too long for the callback:

1. Copy the record to a bounded buffer and return `REFUSED`.
2. Commit it outside the callback, with its measurement ID.
3. When the same measurement ID is offered again, return `DUPLICATE` only if
   its commit is confirmed, else `REFUSED`.

In both delivery modes the link offers the record again in a later slot. The
application on the Client does not submit it again. Do not return
`ACCEPTED` for a record that is only in RAM: the duplicate filter then
acknowledges every repeat, and a Gateway reset loses the record. The
callback runs inside the DATA slot, and `worst_sink_us` reports its longest
time.

Within a frame the application sees one authenticated DATA packet at most
once. The payload cannot change from the sealing of the DATA until its result is
known (ERR-109). With single-sample delivery the link repeats the
sample in later slots until it is acknowledged. `MISSING` and `UNKNOWN` are
not final: the sample is still pending and a new one gets `BUSY`. A copy
submitted later is a new record and is delivered twice. A Client reset loses
the sample, and `NOT_ADMITTED` drops one above the announced ceiling. With
record delivery the FIFO repeats the record also after a reset. The link gives
no order across Clients.

### Bounded queue and duplicate filter

| Policy of [`PayloadQueue`](../../src/app/payload_queue.h) | Use | When full |
|---|---|---|
| `LATEST_VALUE` | Only the newest value matters | The new value replaces the waiting one, and the one in the link until its DATA is sealed (`superseded`) |
| `ORDERED` | Samples in order | `REJECT_NEW` returns `QUEUE_FULL`; `DROP_OLDEST` removes the oldest sample that the link does not hold (`evicted`) |
| `STORE_AND_FORWARD` | Samples that survive a Client reset | Returns `QUEUE_FULL` and keeps every record in a `RecordStore` |

The default firmware runs `STORE_AND_FORWARD` on the `alora_fifo` partition
with eight records and no attempt limit. It keeps a record that a smaller
announced ceiling refused. A sample leaves a queue as `delivered`,
`superseded`, `evicted`, `expired` or `not_admitted`. `ORDERED` and
`LATEST_VALUE` need an attempt limit of 1–32.

A `RecordStore` must commit atomically, keep the FIFO order and stay
unchanged after a failed call. After an ACK, the queue can send the next
record from RAM before removing the acknowledged record from flash. It does
so while the acknowledged records still fit the Gateway's duplicate window
in the same stream. A failed removal retries once per frame period. A power
loss before the removal can repeat a record with the same identity (ERR-147).
More stored records than the configured capacity, or two with the same
identity, keep the queue inactive and the store intact, so check the result
of `begin()`. Restore the former capacity and send the records before you
reduce it. A store call must return in bounded time, because it runs in the
firmware loop.

A custom queue needs an application that builds its own `FirmwareRuntime`
without the managed delivery store, and calls `attachQueue` before
`setup()`. `Esp32Firmware` always contains that store. There a custom queue
stops the start with `delivery_queue_conflict` when record delivery is on.
A queue without the record header stops it with `record_queue_required`.

The record header is a 32-bit stream ID, chosen at each Client start, and a
16-bit sequence that wraps after 65,536 records. It travels inside the
encrypted payload. On the Gateway `RecordSink` removes it, passes each new
record on once and answers a repeat with `DUPLICATE`. Its filter keeps two
streams per Client and 32 sequence numbers per stream, in RAM. The Client
sends one queue head at a time. A gap outside the window starts a new one.
After a gap of 65,505 to 65,536 unseen sequence numbers, a new record can wrap
into a seen position and be mistaken for a duplicate. After a Gateway reset
only the application can detect a repeat. Use the network, Client ID and
measurement ID as its key.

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
