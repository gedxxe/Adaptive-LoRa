# Protocol and equations

[Configuration](CONFIGURATION.md) · [RF profiles](RF_PROFILES.md) · [Threat model](THREAT_MODEL.md) · [简体中文](../zh-CN/SCHEDULED_LINK.md)

Wire v11, schedule revision 8, defines how one half-duplex Gateway serves
up to 128 registered Clients on a single LoRa channel. A Beacon opens each
span, assigns DATA slots and acknowledges the previous span. The rules
below define packet layout, timing, slot selection and delivery. On-air
behavior is NOT MEASURED.

## Wire format

Time is divided into frames of 7.5 s. A *span* is the 2 to 32 frames scheduled by one Beacon.
A pacing gap can follow the span before the next Beacon. There are two packet types.

- The signed **Beacon** at SF9 opens a span. Its table has up to 64 entries, each with a registry position and
  an SF from SF7 to SF10. An entry gives one slot, or it *repeats*: one slot in every $`k`$-th frame until the span ends.
  Beside the entries the table can carry a *list*: one bit for each registry place, and the SF of each member.
  A span has up to 128 table slots, or 216 with a list. The Beacon also acknowledges the DATA of the span before.
- A Client sends **DATA**, authenticated and encrypted, in its table slots. The free end of each
  frame is divided into *open slots* at SF9 without an owner. A Client that has a record and no
  slot in the rest of the span can use one. In Adaptive Mode one *rescue slot* at SF10 takes the place of the last two open slots, for Clients
  that heard no Beacon for 480 s or more. The Beacon tells whether each frame has one or every 3rd.

A Client with an empty queue sends nothing.

<a name="secure-wire-v9"></a>

## Secure wire v11

### Beacon length and acknowledgments

With $`n`$ entries in $`F`$ frames, $`R`$ of them repeating, $`m`$ table slots and $`o`$ open receptions of the span
that is acknowledged, $`e`$ tag echoes and $`U`$ bits of a list, the length of a Beacon is

```math
B=108+\left\lceil\frac{46+F+10n+[R>0]\,(n+5R)+m+8o+32\,[o>0]+U}{8}\right\rceil+9e\le237\ \mathrm{B},
\qquad n\le64,\quad m\le216,\quad o\le31,\quad e\le6 .
```

Without a list $`U=0`$. With a list $`n\le62`$, and $`U`$ follows from the [layout](#list). `ackBack` is the number of frames back to the Beacon whose span is acknowledged, from 2 to
255. Zero indicates that nothing is acknowledged. A Client keeps a list of its attempts since the last
Beacon that it heard, with the frame, the slot, the record and the tag of each. At the next Beacon it compares
the list with the bits of its table slots and with the frames of the open receptions, and then clears it.
An attempt of an unconfirmed boot also needs the matching echo, the first 8 B of its DATA tag. The
Gateway echoes only while the confirmation bit in DATA is zero. A Beacon carries up to six
echoes, the longest wait first. While a Client has waited more than 16 Beacons for a slot, it carries at most one.

### DATA length, record selection and sampling hints

A DATA packet with $`L`$ payload bytes is $`49+L`$ B. The Client takes the record when it seals
the DATA, so a record that became ready after the Beacon can go out. The newest sample and the line of the
queued records take turns. After a [held sample](#integration) the next four DATA go to the head of the line
while records are eligible. After the newest queued record goes, ahead of the line or as its head, the next DATA goes to another ready record in the line (ERR-300).
If the newest record is in flight or too large for the limit, its turn goes to the head of the line, not to the second newest.
A record without an ACK goes to the tail. A record still in flight is skipped. Each of eight records gets an
attempt within 16 eligible non-rescue DATA, and again within 16 after it returns to the line after a lost ACK.

Rescue slots usually prefer the newest sample. A queued record that is
refused for its size keeps its place and uses no turn. After such a refusal the Client passes over all stored
records too large for this limit (ERR-301). A Client that sends only in rescue slots, with a new sample for
each, gives its stored records no bound. A record leaves the flash queue only with its ACK. A restart begins
again with the newest one and can add one DATA.

The next-sample hint counts frames of 7.5 s from the start of the frame of this DATA. `1` means ready before the next frame, `0` means unknown and `255` means at
least 255 frames. A second bit in the header, the backlog bit, says that another record is ready. That record can be older or newer.
See [boot numbers and key separation](THREAT_MODEL.md#cryptographic-design).

### Packet layout

Numbers of more than one byte are little endian in the header and in the fields before the payload of DATA. The body of the Beacon is a string of bits, and the two numbers of its signature are big endian. Every packet starts with a header of 28 B.

| Offset | Size | Header field | Beacon | DATA |
|---:|---:|---|---|---|
| 0 | 2 | Magic `0x4D4C` | | |
| 2 | 1 | Wire version | 11 | 11 |
| 3 | 1 | Packet type | Beacon | DATA |
| 4 | 1 | Reserved, 0 | | |
| 5 | 1 | Header size, 28 | | |
| 6 | 2 | Network ID | | |
| 8 | 2 | Source ID | Gateway | Client |
| 10 | 2 | Destination ID | Group | Gateway |
| 12 | 4 | Gateway session | | |
| 16 | 4 | Frame number, from 1 | First frame of the span | Frame in which this DATA is sent |
| 20 | 1 | Slot | 0 | 0 to 215: number of the table slot. 216 to 245: open slot. 246, 247: reserved open slot. 246 at SF10: rescue slot, only in Adaptive Mode and in a [rescue frame](#rescue-slot), where the Gateway receives neither 247 nor 246 at SF9. Others are refused |
| 21 | 1 | SF | 0 | SF of this DATA |
| 22 | 2 | Reserved, 0 | | |
| 24 | 2 | Schedule revision, 8 | | |
| 26 | 1 | Length | Body, B | Payload, B |
| 27 | 1 | Flags | 0 | Bit 0: boot confirmed. Bit 1: another record is ready |

The body of the Beacon is one string of bits, the most significant bit first, padded with zeros to
a whole byte. The echoes follow.

| Bits | Field |
|---:|---|
| 7 | Table entries $`n`$, 0 to 64. The values 65 to 127 mean $`n-65`$ entries and a list |
| 5 | Frames of the span $`F-1`$ |
| 6 | Payload ceiling of every slot − 1, in bytes |
| 8 | `ackBack`, 0 or 2 to 255 |
| 8 | Table slots $`m`$ of the acknowledged span, 0 to 216 |
| 5 | Acknowledged open receptions $`o`$ |
| 3 | Echoes $`e`$ |
| 1 | The table has repeating entries |
| 1 | `often`: each frame has a rescue slot, else each 3rd |
| 2 | `shift`: a Client uses a rescue slot with the chance $`1/2^{1+\mathrm{shift}}`$, from 1/2 to 1/16 |
| $`9n`$, or $`10n+5R`$ with repeating entries | For each entry the registry position (7) and SF − 7 (2), in the order of their first frames. If the table has repeating entries, a flag follows (1), and after a set flag $`k-1`$ (5) |
| $`n+F`$ | For each frame a one for each entry that starts there, then a zero |
| $`m`$ | One acknowledgment bit for each table slot |
| $`7o`$ | Registry position of each acknowledged open DATA, in order of reception |
| $`o+32`$, none if $`o=0`$ | For each of the 32 frames from the acknowledged Beacon on a one for each reception, then a zero, also if the span is shorter. A reception in a pause after the span counts here too |
| $`72e`$ | For each echo its index (1 B: table slot, or 216 + number of the open reception) and the first 8 B of the DATA tag |

<a name="list"></a>

With a list, these fields follow the frame list, before the acknowledgment bits. The most significant bit comes first.

| Bits | Field |
|---:|---|
| 2 | Form: 1 first frames, 2 turns. 0 and 3 are refused |
| 5 | First frames: common period $`C-1`$ in frames, $`C`$ from 2 to 32. Turns: least distance between two slots of a Client − 1 |
| 5 | Length $`b`$ of the bitmap in bytes, 1 to 16 |
| $`8b`$ | One bit for each registry place, place 0 first. At least one member, each inside the registry |
| 12, only for turns | Rounds $`\chi`$ as $`\log_2\chi`$ (2), position of the next member, below $`8b`$ (7), number of the round (3) |
| $`2+\lceil\log_2C\rceil`$, or 2, or 3 | For each member SF − 7 (2), then its first frame, below $`C`$ and $`F`$ (first form), or with $`\chi>1`$ a one if it takes part only in every $`\chi`$-th round (turns) |

With 128 registered Clients that are all members, a list takes 98 B with first frames and $`C=8`$, and 51 B with turns. With 64 it takes 50 B and 27 B. The slots of
the turns are not in the packet. Gateway and Client compute them with the same integer steps from the entries, the list, the airtime of the Beacon and the common limit of the Clients
([Algorithm 4](../research/README.md#compact-list)).

The table slots are numbered frame by frame, in each frame in the order of the entries, then the members. A receiver refuses a Beacon with other
padding, with a Client twice in one frame, with a repeating entry that has only one slot, with more than 32 slots in a frame, 128 in
the span or 216 with a list, or with a frame that does not fit in 7.5 s. After the body come the 16 B epoch and the 64 B
signature. After the header of DATA come the boot number (4 B), the announced sample time (1 B), the
encrypted payload and the 16 B tag. [Source](../../src/common/protocol/beacon_frame.h)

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
| $`T_{\mathrm{B}}`$ | Airtime of a Beacon, $`T_{\mathrm{air}}(B,9)`$ | 0.615 s for one entry, 1.168 s at 237 B |
| $`T_{\mathrm{D}}(s,L)`$ | Airtime of DATA with $`L`$ payload bytes, $`T_{\mathrm{air}}(49+L,s)`$ | 0.144 s to 0.862 s with 32 B |

SF11 and SF12 stay outside the firmware. [Airtime engine](RF_PROFILES.md#airtime-engine)

### Schedule timing

<img src="../research/figures/airtime.svg" alt="Time on air of the scheduled PHY against packet length for SF7 to SF10" width="60%">

The first slot of the span starts 340 ms after the end of the Beacon, the first slot of a later frame
340 ms after the start of the frame. The slot length is
$`\tau_i=T_{\mathrm{D}}(s_i,L)+140\ \mathrm{ms}+1.5\,(f+1)\ \mathrm{ms}`$ in frame $`f=0,1,\dots`$ of the span, with the announced ceiling $`L`$. The 140 ms are the
60 ms launch window, 40 ms for CCM, 20 ms for the sink and 20 ms for retuning. The rest is for the clocks, 100 ppm in both directions since the Beacon. It grows to 48 ms in the last of 32 frames,
where the two together are 188 ms. An open slot is always $`T_{\mathrm{D}}(9,L)+188\ \mathrm{ms}`$ long, a reserved one $`T_{\mathrm{D}}(9,L)+356\ \mathrm{ms}`$. The next slot starts
at the end of the reserved slot, even if DATA is shorter or absent.

```math
T_{\mathrm{B}}\,[f=0]+\sum_{i\in\mathcal{S}_f}\tau_i+2\tau_{\mathrm{R}}+1020\ \mathrm{ms}\le T_{\mathrm{f}},
\qquad T_{\mathrm{f}}=7.5\ \mathrm{s}.
```

The 1020 ms are 60 ms for the Beacon launch spread, 340 ms before the first
slot, a 400 ms tail and 220 ms to prepare the next Beacon. $`\tau_{\mathrm{R}}`$ is the length of a
reserved open slot. These are design
budgets. [Timing procedure](EXPERIMENT_PROCEDURES.md#p3-check-slot-timing)

### Open slots

The time from the end of the table part to the tail holds as many open slots at SF9 as fit, at
most 32, aligned to the end. Except in a rescue frame, the last two of each frame are *reserved*: the table never takes their place,
and each is 168 ms longer than the others. A Client that did not hear the present Beacon does not know the table. It
may use only these two, after the last known span and outside rescue frames. This requires a confirmed session and a last span longer
than 2 frames. The launch window must end within 480 s of the start of the last verified Beacon.
The 168 ms cover the older time reference (48 ms) and the launch windows of two Beacons (60 ms each).

<a name="rescue-slot"></a>

**Rescue slot (ADR-122).** In Adaptive Mode the Gateway schedules SF10 reception in the space of the two reserved slots when the frame number is a multiple of 3, or in every frame if `often` is set. This also applies during a pause between spans. A Client uses the rule from the last Beacon it accepted. After the announced span, it may try the rescue slot if its planned launch is more than 480 s and at most 2,400 s after the end of that Beacon, or later with a [measured clock](#measured-clock). It draws the chance from `shift` for an eligible slot. An older rule can make the Client miss a rescue frame, send at SF10 while the Gateway listens at SF9, or send at SF9 while the Gateway listens at SF10. Within one session these transmissions stay in the reserved part of the frame. After a restart, see the [frame grid](#frame-grid).

The Gateway sets the rule in each Beacon and uses the last rule sent during a pause (ERR-275). Known Clients have answered or sent rescue DATA in the current session within the past 4 h (1,920 frames). Among them, a *silent* Client has missed at least two polls in a row and at least two expected samples if it has a known due time, or four if it reports irregularly. The Gateway uses the demand history even when it has no SNR measurements (ADR-123, ERR-277 to ERR-279).

| Field | Rule |
|---|---|
| `often` | Set at 10 % or more silent among known Clients, cleared below 5 % or when no Clients are known |
| `shift` | The smallest value for which at most two silent Clients send in one slot in the mean, capped at 3 (chance 1/16). With more than 32 silent Clients the mean can exceed two |

So in a network where every Client answers, two frames of three keep their SF9 slots.

With a 32 B ceiling the slot has 1,656.128 ms: 862.208 ms of DATA, 140 ms of slot work and 653.920 ms of guard. The Client plans its launch 326.960 ms from the start of the slot. The guard on each side allows 60 ms for Beacon launch and 240 ms for a relative difference of 100 ppm over 2,400 s. This leaves 26.960 ms on each side. Launch, retune, reception and clock drift on air are NOT MEASURED. In the model and host radio tests two colliding packets in one rescue slot are both lost.

The Gateway passes valid DATA to the application. Rescue DATA updates the Client’s last send time and any available SNR. If the application acknowledges it, the Gateway updates the record history and the next sample hint. The reception keeps the Client known for the rescue rule for 1,920 frames. It leaves the table poll and silence counters as they were (ADR-125, ERR-280). Open acknowledgments have room for up to 31 receptions with a frame offset of at most 31 from the Gateway's Beacon. One signed Beacon can set the Client's time reference for rescue. An unconfirmed Client waits for its backoff to end. With the flash queue, each record can go out once between two heard Beacons, as long as its attempt is [still tracked](#open-slots). Rotation Mode has no rescue slot.

<a name="measured-clock"></a>

**Measured clock (ADR-121).** The Client compares the start times of two accepted Beacons on the same time reference with their frame numbers. It needs at least 900 s of nominal frame time between the two. It applies the estimate only to frame timing after the last announced span. The error budget is 60 ms of Beacon launch spread divided by the baseline, plus 7 ppm for later change. Let $`b`$ be the baseline in nominal frame time, rounded down to whole seconds. The rescue limit measured from the end of the last accepted Beacon is

```math
T(b)=\min\!\left(14{,}400\ \mathrm{s},\ \left\lfloor\frac{240\ \mathrm{ms}\cdot b}{60\ \mathrm{ms}+7\cdot10^{-6}\,b}\right\rfloor_{\mathrm{s}}\right).
```

The floor rounds down to whole seconds. A 120-frame baseline (900 s) gives 3,257 s. The first baseline that gives 4 h is 828 frames (6,210 s). The limit is 2,400 s until there is an estimate. A Client device restart or acceptance of a Beacon from a new Gateway session clears the estimate. The Client can reuse it over hours without a Beacon from that session. The 7 ppm budget for later change is NOT MEASURED.

Each later Beacon of the session checks the estimate, also after the time reference expired. Let $`g`$ be the nominal frame time since the last accepted Beacon. The start of the new one may differ from the start that the last one and the estimate predict by at most

```math
80\ \mathrm{ms}+60\ \mathrm{ms}\cdot\frac{g}{b}+7\cdot10^{-6}\,g .
```

Otherwise one of the Beacons was late. The Client then drops the estimate, returns to the limit of 2,400 s and begins a new baseline at this Beacon. Until the next estimate a gap of more than 480 s begins the baseline again. A signed Beacon that the Client refused always does.

A Client uses an open slot for a record if it has no table slot in the rest of the span. It sends each record at most
once between two Beacons that it hears, in any kind of slot, as long as it tracks the attempt. It tracks the last 64 attempts. If it sends more DATA without
hearing a Beacon, it gives up the oldest attempt with the result `UNKNOWN`, and that record can go out again if the queue still holds it. After $`j`$ spans with unacknowledged open attempts a new record first
waits a random number of frames below $`2^{\min(j,3)}`$. In a reserved slot after a missed Beacon it does not wait. The Client picks the
slot at random. Two Clients in one slot are lost.

### Frame grid

In the same session, the Gateway sends Beacons on the 7.5 s grid after each announced span ends.
Under a strict limit a pause can follow the span, with no slots assigned by the Gateway. A Client may
still try a reserved slot by its last time reference, but during a pause the Adaptive Gateway schedules reception only in rescue slots. The frame number
counts all grid points. After a restart, the Gateway waits for the airtime spacing of a full Beacon, but at least 24.022 s in Adaptive Mode
(three frames, the longest rescue packet and time to prepare and retune, at a 32 B ceiling). The minimum is 15.160 s in Rotation Mode and before the very first session. An old table can cover up to 240 s and can still be in use after that
hold. A confirmed Client continues to use the old table and ignores Beacons of the new session until its
old span ends. DATA sent under the old table during the overlap is lost.

Before its first Beacon, an Adaptive Gateway listens at SF10 for old rescue DATA. The first usable packet can move the Beacon later by less than one frame, aligning the reserved rescue slots to the old grid. The first damaged packet also moves it by less than one frame: its end shows the old grid well enough for a packet of any length, and a later usable packet corrects this. The wait covers a whole rescue period of three frames. If airtime defers the first Beacon, listening resumes between attempts until the grid has been found or the Gateway starts a Beacon. No Client sends in the span of its first Beacon of a session, so a restarted Gateway also listens in the span of its first Beacon. A packet heard there moves the second Beacon later by less than one frame, unless it already lies clear of the next Beacon. The Gateway then raises the planned frame number of that Beacon by one, so to a Client it is early, and an unconfirmed Client takes it as its new time reference. If the Gateway hears no old packet by then, the original grid can overlap old rescue DATA, including at Beacons or table slots. Rotation Mode skips the SF10 listening step. See ADR-124.
[Pacing and duty](RF_PROFILES.md#airtime-accounting)

### Frame capacity

**ANALYTICAL.** Calculated with the formulas above and the clock guard of each frame. [`model_span_frame.py`](../../tools/model_span_frame.py) takes the guard of the 32nd frame for every frame, so it prints 11, 8, 5 and 3 slots for the first frame and 14, 10, 7 and 4 for each later one. PHY: 125 kHz, CR 4/5, 8-symbol preamble,
explicit header and CRC. 32 B payload, a first frame with a Beacon of 237 B, and two reserved
slots in each frame.

| SF | DATA (ms) | Slot, first frame (ms) | Slot, 32nd frame (ms) | Table slots, first frame | Second frame | 32nd frame |
|---|---:|---:|---:|---:|---:|---:|
| 7 | 143.616 | 285.116 | 331.616 | 12 | 16 | 14 |
| 8 | 256.512 | 398.012 | 444.512 | 9 | 12 | 10 |
| 9 | 472.064 | 613.564 | 660.064 | 5 | 7 | 7 |
| 10 | 862.208 | 1003.708 | 1050.208 | 3 | 4 | 4 |

At a limit of 1 %, a Beacon with 64 entries is allowed every 112.5 s.
If each entry repeats for four slots, 32 entries allow 128 slots at the
same spacing.

With a 32 B ceiling and the full span search in Adaptive Mode, each of
128 Clients gets a slot or an authenticated DATA reception in any slot
within the following number of sent Beacons.

| Airtime and rescue conditions | General bound | With no slots taken back |
|---|---:|---:|
| 1 % limit | 67 | 33 |
| No limit | 73 | 35 |
| 1 % limit, with no waiting Client held back by its own airtime limit after rescue DATA | 31 | 21 |

A slot counts as [taken back](#dead-span) even if only part of a span
was taken back. The bounds require all premises of Proposition 3,
including one Gateway session, completed Beacon schedules and no wrap
of the 16-bit Beacon count. They count every sent Beacon, including
those whose spans were taken back in full or in part.
[Proof and assumptions](../research/README.md#bound-on-the-wait)

## Slot selection

### Adaptive Mode span search

Adaptive Mode is the default. Before each Beacon the Gateway builds a table for spans of 2, 3, ... 16, 18, ... 32 frames. For each it
computes the largest table that its transmit-time limit pays for and places the slots. The search ends at the first span in which every known
sample has a slot, and a span of at most 8 frames, one minute, is then taken. If there is none, it builds the tables again and lets a Client with an announced sample repeat. The period starts as one sample in 20 frames, and times of reception or two announcements correct it. A repeating entry without room is tried as one slot. A table of at most 8 frames that serves all is
taken here too. The repeat interval $`k`$ is the estimated period in frames minus 0.1 frame, rounded up,
and at least the spacing that the limit of the Client needs. Otherwise the Gateway maximizes $`S/G^2`$.
$`S`$ counts the slots for overdue polls, due probes, known samples and steady entries before any other slots are added. Each slot of a turn adds the expected share of a new sample, at most 1.
$`G`$ is the number of frames to the next Beacon, including a pacing gap. For the longest span it also tries a larger Beacon with a pause after
it.

**List.** The same search also builds tables with a list of first frames, which compete by $`S/G^2`$. If the best table leaves a known sample out and has fewer slots than 80 % of the estimated demand of the announced Clients, it tries turns, which then have to be worth 1.2 times as much. It also tries them, without this comparison, if fewer than half of the Clients that delivered before announce a sample. Irregular Clients and those silent for long are not counted there.
Members are the announced Clients with a spacing of at most 32 frames and those without an announcement, a silent one of these until it missed six expected samples. Irregular Clients are no members. A Client that waited more than 16 Beacons gets an entry and is no member, and a table with turns that leaves one of them out is refused.
If no table with turns has won so far, one of 32 frames with a pause after it is tried.
If a selection takes longer than 400 ms, the time that is free before the signature, the next 32 tables have no list. If one of these also takes longer, the next 32 tables are those of Rotation Mode, which need no search. The time on the board is NOT MEASURED: read `selection_us_max`.

**Backlog (ADR-128).** A Client whose backlog bit is set, with a period below two of its rests, gets its slots one rest apart until the backlog is gone. The period counts in frames, rounded up with a tolerance of 0.1 frame. The spacing holds within one table. The first slot follows the next sample, so it can come later than one rest after the last DATA (4 frames instead of 3 in one host example). Otherwise its slots stand right behind its samples, no frame between them has a full rest on both sides, and a full queue would stay full. The rule stops if the best table leaves known samples out and has fewer slots than 80 % of what they need. The Gateway then searches again without it, within the same 400 ms. This test does not look at the other Clients one by one: in some mixed networks near full load those with the longer report period get older data (ERR-293).

**Random samples.** A Client whose last DATA announced no next sample, with a mean period of at most 32 frames, gets one repeating entry: a slot for each 0.15 expected samples, or for more if these slots would fill 60 % of the free time or 90 % of
128 slots. Such an entry is placed only where 2.5 open slots for each sample expected from the slower ones stay free, at most 8 in a frame and never so many that the longest steady slot has no room in a frame without a Beacon. Other entries do not keep this room.

The order in a table is:

1. Clients that waited more than 16 sent Beacons, longest wait first, one slot each, in all frames of the span. If many wait, a poll can come later than after 16 Beacons.
2. In each frame the probes of silent Clients that are due at the first frame of the span, then the Clients whose announced sample is ready
   before the frame and the due repeating entries of Clients with random samples, by the index. Silence requires at least two unanswered
   polls and two expected samples, or four for a Client with random samples. A probe is due when the time since the last
   poll reaches 15 % of the silence.
3. Clients without an announced sample, by the index, each once.
4. Clients whose backlog bit is set and that are not silent, in registry order. The start is the first frame number of the span modulo the registry size.
5. Silent Clients whose probe is not due, the longest time since the last poll first. Not in a table with a pause after it.

The wait counts from the last sent Beacon that gave the Client a table slot or brought its DATA in an open slot. An empty slot of group 4 does not count. With an equal index the longer wait goes first, then the lower registry position.

A table with turns holds only entries of groups 1 and 2 beside its members. Groups 3 and 5 take the first frame with room, group 4 each frame. A Client that does not fit is skipped, also when its own
transmit-time limit does not allow the slot.

The index is $`I_i=\sqrt{\hat\lambda_i}\,q_i\,d_i\,(A_i^2-z_i^2)`$.
The learned rate $`\hat\lambda_i`$ uses the difference between two accepted record numbers from one stream
and the elapsed frames between their next-sample announcements. Without both announcements it uses the
frames between the receptions. The first estimate from two announcements sets the rate. Later estimates
update it with weight 0.25. In Adaptive Mode three cases average the interval and not the rate: an estimate without two
announcements and one that would raise the rate, both with the weight 0.25, and one of a Client with random samples, with 0.125 for each new record, at most 0.5. So an old record of a backlog next to a new one raises the rate by at most a third, and a true rise is learned more slowly. Only the first estimate can be far too high (ERR-299).
The probability $`q_i`$ is 0 or 1 with a known hint, and
$`1-e^{-\hat\lambda_i(k-p_i)}`$ otherwise. Here $`k`$ is the current frame,
$`p_i`$ the last poll, $`d_i`$ the delivery estimate (an average of answers and due misses with weight 1/8), $`A_i`$ the number of frames since
the Gateway received the last accepted sample and $`z_i`$ the estimated age of the waiting sample.
For a Client that already has a slot in the table, the index of its next sample is $`\sqrt{\hat\lambda_i}\,d_i`$.
The period of a Client is learned from the distance of two announcements and the number of records between them.

Rotation Mode takes consecutive entries in registry order and resumes at
the next entry on the next sent Beacon. Its span is the one that a full Beacon needs under the limit, at most 16 frames. Both modes use the same wire. In Rotation
Mode a Client with a table slot anywhere in the span uses no open slot. A Rotation Client sends no
next-sample hint. It uses no list, no rescue slot and no undo of dead spans, and its spans never count as having spare time in the [SF rule](#sf-rule).

## Adaptation and recovery

### SF rule

DATA starts at SF9. The Gateway uses DATA SNR with EWMA gain 0.25 and
thresholds −7.5, −10, −12.5 and −15 dB for SF7 through SF10. It subtracts a
bias bounded to −1 through +8 dB from the SNR and requires another 1.5 dB of margin
before lowering SF. In a span with spare time it asks for another 2 dB. The steps of the bias depend on the probability $`p`$ that the SF in use decodes at the mean SNR,
$`p=1/(1+e^{-x})`$, where $`x`$ is the corrected margin in dB. An answer lowers the bias by $`0.5\,(1-p)`$ dB. A qualifying unanswered poll raises it by $`0.5\,a(1-p)/(1-a)`$ dB with $`a=0.8\,p`$. So a loss at a high margin
changes little, because something other than the SNR caused it. An unanswered poll counts when
a sample was due and the next DATA has the same boot number, at most once for each Client and Beacon if its next sample is known ([limit](ERROR_LOG.md#err-295---misses-after-data-in-a-reserved-slot-each-count-as-a-loss)), and for a Client with random samples only after 3 expected samples. A longer run counts
as two polls. A span has spare time when every known sample got a
slot and every Client without a known sample too, or when it is longer than two frames. In a long span a loss waits
for the next Beacon, which costs more than the airtime of the next SF. An empty slot for older records and an open slot do not count.

<a name="dead-span"></a>

**Dead span.** If three announced samples got no answer and no table slot was answered so far in a span, the Gateway acts as if no Client heard the Beacon. This is a heuristic, because silence does not prove it. It forgets the polls of the span so far, except for Clients that it heard in an open slot.
A later answer in a table slot ends this, but the slots of the frames before it stay taken back. At most two spans in a row are taken back, in full or in part. The next Beacon comes at the end of the span as usual.

Two consecutive due misses raise the next slot by one SF, up to SF10.
A silent or never-heard Client uses its last SF, with SF10 for every third
poll of a run without an answer. Authenticated DATA counts as an answer even if the application refuses
the record. A refusal leaves the ACK bit clear and makes a confirmed Client due in the next frame. That slot comes with the next Beacon.
An unconfirmed Client waits longer after each try without an ACK, up to 16 frames, separately for table
slots and open slots. After
its refusal the Gateway therefore uses the learned report rate and not a due time.

### Link-loss threshold

Measure silence from the last verified Beacon's arrival. Let $`T`$ be the
greatest of three observed Beacon intervals, 60 s and three lengths of the
last announced span. Cap the observed interval at full-Beacon spacing for
the profile, and use that spacing until timing is continuous. The Client
reports `LINK_LOST` once silence exceeds $`T`$ plus the final Beacon's
receive allowance: 80 ms + 100 ppm of $`T`$ + 3 × 60 ms + 1.168384 s.
The additional 1.43 to 1.50 s lets the due Beacon finish (ERR-270).

| At 1 % | Threshold $`T`$ | Including final Beacon allowance |
|---|---:|---:|
| 67.5 s observed spacing, if neither floor is larger | 202.5 s | Use the formula above |
| Up to 18 frames, maximum with 135 s spacing for a full 237 B Beacon | 405 s | 406.469 s |
| Longest span, 32 frames | 720 s | 721.500 s |

[Beacon pacing](RF_PROFILES.md#beacon-pacing)

| Role | When a stalled radio restarts | State retained |
|---|---|---|
| Gateway | When all Clients are unreachable and an announced sample after the last DATA is 480 s overdue, or after 4,200 s without DATA if there is no such sample. Repeat every 600 s until DATA. A low reporting rate can leave the Gateway in `LINK_LOST` between reports. | Session, schedule and Client state |
| Client | At link loss and again every 600 s of silence | Session and timing unless a newer, correctly signed Beacon from that session was refused because it did not fit the time reference. An already accepted Beacon cannot cause this. A late replay of a missed Beacon can (ADR-117). |

`stall_restarts` counts these retries on both roles. After Gateway reset,
a full Beacon and reserve take about 347 s to earn at 1 %, visible as
`airtime_wait`.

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
   Client queue holds eight records, and one record goes out per slot. The newest one and the older ones take turns. Call
   `Esp32Firmware::setNextSampleAt` with the time of the next sample in
   microseconds of the board clock. 0 means that it is not known.
   When you give up a refused sample, call `Esp32Firmware::skipSample` once, or
   `Esp32Firmware::holdSample` with its bytes if it may still use the next slot.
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
| `QUEUED` | The bytes were copied. With record delivery the local write to flash is confirmed before the call returns. |
| `BUSY` | The port is occupied, no safe flash write is possible now, or a mode change is pending. Keep the sample and try again. |
| `QUEUE_FULL` | Not accepted. Keep the new sample and try again, or give it up with `holdSample` or `skipSample`. The FIFO keeps its older records. |
| `STORE_FAILED` | Report a storage fault. Resolve the uncertain commit with the same measurement ID. |
| `TOO_LARGE`, `INVALID_BYTES` | Correct the size or the buffer. An empty sample is accepted, its record holds the header only. |
| `TOKEN_EXHAUSTED` | Not accepted, because the internal numbers since the last start are used up. Stored records still go out. Restart the Client. |
| `INACTIVE` | Check the role, the configuration and a pending reboot. With a valid FIFO, submission still works while the radio is down. |

Refusal leaves the record number free for a retry. `QUEUED`,
`skipSample` and `holdSample` each consume one number, from which the
Gateway learns the report rate. `skipSample` leaves a gap. `holdSample`
keeps bytes in one RAM slot, can repeat after a lost ACK, and gets one of
five non-rescue DATA turns while stored records are eligible. A newer hold
or queue entry replaces the held record, and reset loses it. Do not submit
it again because it could appear under two numbers. A `false` return means
it was only counted, as with `skipSample`.

| Built-in sampler result | Action |
|---|---|
| `BUSY` | Keep the sample and original sampling time. |
| First eight consecutive `STORE_FAILED` | Wait at least one frame and retry so another sector can take the sample. |
| Further `STORE_FAILED` | Use `holdSample` and try each later sample once when writes are possible. |
| Full FIFO | Use `holdSample`. |
| Sample expires during a retry | Use `skipSample` (`SAMPLE_LOST`). |

Turns trade freshness for service of old records. Under sustained overload,
holding samples also raised mean age in the eight-Client host run
(`HOST_SM`). In the model, four Clients reporting every 20 to 60 s with
20 % Beacon loss had 1.2 to 1.5 times the age of the older rule without
holds. Without disturbances at a 0.5 % Gateway limit, age was 1.2 to 1.3
times as high. The older rule left some records in flash for hundreds of
periods. [Host run and model cases](DECISIONS.md#adr-126---give-stored-records-turns)

After a failed write in this mode the held sample stays in RAM. It has not
been accepted into the flash queue. `STORE_FAILED` still increments
`QUEUE.store_failed`. A successful write clears the failure streak. The
record-number gap is capped at 32,000 samples without an accepted one.
With flash still failing, this stops newly held samples until a restart.
The cap is reached in about 22 days at 60 s per sample or 3.7 days at 10 s.
A number still in the FIFO is not used again. See ERR-290.

`payloadResult()` returns the latest link outcome. It is not a receipt for
one submitted record.

### Delivery semantics

The Gateway counts four stages: a received packet (`rx_packets`), a verified
packet (`authenticated`), acceptance by the application (`app_accepted`) and
durable storage (`app_persisted`).

| Sink result | ACK bit | Meaning |
|---|---|---|
| `REFUSED` | No | The application did not take the record. It comes again in a later slot. |
| `DISCARDED` | Yes | The application permanently refuses the record. The Client retires it. The Gateway counts it in `app_discarded` and logs `V11_DATA_RX` with `result=application_discarded`. |
| `ACCEPTED` | Yes | The application took the record. A Gateway reset can still lose it. |
| `PERSISTED` | Yes | The record is in durable storage. |
| `DUPLICATE` | Yes | An earlier copy was handled. If the application refused this record in its last offer, the Gateway counts it now, as accepted and stored. |

A boolean `Receiver` maps `true` to `ACCEPTED` and `false` to `REFUSED`.
The Beacon carries the same ACK for acceptance and permanent refusal. Both
give the Client the link result `ACCEPTED` and count as `delivered` in its
queue. The Gateway reports permanent refusals separately from acceptance and
persistence. The record filter acknowledges a repeat after a lost ACK while it
remembers the record. Its memory is cleared on Gateway reset.
For a durable record, return `PERSISTED` only after the commit. If the commit
takes too long for the callback:

1. Copy the record to a bounded buffer and return `REFUSED`.
2. Commit it outside the callback, with its measurement ID.
3. When the same measurement ID is offered again, return `DUPLICATE` only if
   its commit is confirmed, else `REFUSED`.

The link retries eligible records in later slots. The application on the Client
submits each sample once. Do not return
`ACCEPTED` for a record that is only in RAM: the duplicate filter then
acknowledges every repeat, and a Gateway reset loses the record. The
callback runs inside the DATA slot, and `worst_sink_us` reports its longest
time.

Within a frame the Gateway passes at most one authenticated DATA packet per Client to the application.
Once sealed, that packet carries the same bytes through transmission. Without the flash queue the Client
normally keeps one record. A new sample can replace it while it waits for an ACK, and a Client reset
loses it. The record can retry after `MISSING` or `UNKNOWN` until it reaches eight attempts.
A `NOT_ADMITTED` result drops an oversized record from the RAM queue. The flash queue retains that record
and tries it again in later slots, also after a reset. A later submission of the same sample creates a new record. The link gives
no order across Clients.

### Bounded queue and duplicate filter

| Policy of [`PayloadQueue`](../../src/app/payload_queue.h) | Use | When full |
|---|---|---|
| `LATEST_VALUE` | Only the newest value matters | The new value replaces the one that was not sent yet, and in a full queue the oldest one, also while that waits for its ACK (`superseded`). The default without the flash queue, with one place |
| `ORDERED` | Newest record and the line of the others by turns | `REJECT_NEW` returns `QUEUE_FULL`; `DROP_OLDEST` removes the oldest sample that is not on its way, or the oldest of all when each one is (`evicted`) |
| `STORE_AND_FORWARD` | Samples that survive a Client reset | Returns `QUEUE_FULL` and keeps every record in a `RecordStore` |

The default firmware runs `STORE_AND_FORWARD` on the `alora_fifo` partition
with eight records and no attempt limit. It keeps a record that a smaller
announced ceiling refused. A sample leaves a queue as `delivered`,
`superseded`, `evicted`, `expired` or `not_admitted`. `ORDERED` and
`LATEST_VALUE` need an attempt limit of 1–32.

A `RecordStore` must commit atomically, keep the order of the records and stay
unchanged after a failed call. One call of `update` removes any set of records and can append
one, so all records that a Beacon acknowledged leave flash in one write, also behind an older
record that still waits. The next submitted record can take their places in the same write. A failed
removal retries once per frame period. A power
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
record on once and answers a repeat with `DUPLICATE`. Its filter keeps four windows of 64 sequence numbers per Client in RAM, each for one stream. The Client
can deliver newer records first. A new stream, a jump of 64 numbers or more as after an outage, or a number that would push an accepted one
out of its window, takes the window that was used longest ago. A repeat that the filter refuses counts as a use. Old records never move the newest number of a window back.
The memory is limited: with no gap in the numbers, a record is known until 256 newer ones of its stream were accepted, or 193 of the stream
after a Client restart. Refused samples leave gaps, and the memory is then shorter: 32 newer records if the accepted numbers are 8 apart, 8 if they are 32 apart and
4 if they are 64 or more apart. A record whose ACK was lost and that waited in the queue for so long is passed on again.
With the earlier queue rule, the virtual bench gave 14 repeat offers among 10,671 distinct records in 24 h (four Clients, one sample every 3 s, 1 % and 10 % packet loss, `HOST_SM`). With a 15 s period it gave none among 7,256 records in 16 h. [Earlier host record](../../logs/test/iteration-092-record-filter-and-store.md)

The turn rule sends a stored record to the tail after a lost ACK. Under heavy overload the filter can forget the record before its next attempt. With four Clients at 3 s, a 1 % limit and 10 % loss each for Beacons and DATA, repeats rose from 4 of 3,445 to 34 of 3,546 distinct records (`HOST_SM`, four 2 h runs in each arm, seeds 890001 to 890004). Use the application key below even without a Gateway reset. [Repeat results](DECISIONS.md#adr-126---give-stored-records-turns)
The sequence has 16 bits, so a jump of more than half of its range looks like an older record.
After roughly 65,536 submissions to the RAM queue without delivery, a sequence can wrap to a number
that the Gateway still remembers. The Gateway acknowledges a sample with that number without
delivering it. After a Gateway reset only the application can detect a repeat. Use the network,
Client ID and measurement ID as its key.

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
