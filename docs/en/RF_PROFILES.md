# Regional RF profiles and airtime

[Home](../../README.md) · [Configuration](CONFIGURATION.md) · [Protocol](SCHEDULED_LINK.md) · [Setup and field test](BENCH_RUNBOOK.md) · [简体中文](../zh-CN/RF_PROFILES.md)

Every role record names a regional RF profile. The firmware checks the
record against the profile and the board before the radio starts, and counts
every transmission against the airtime limits of the profile. Without a
valid profile the radio stays off.

These checks do not establish regulatory compliance. Type approval, spurious
emissions, licence conditions and the installed antenna are the
responsibility of the operator. Confirm the permitted frequency, EIRP and
airtime for the site.

## Profiles

The firmware reads
[`include/regional_profiles.h`](../../include/regional_profiles.h), table
version 1. [`tools/regional_profiles.py`](../../tools/regional_profiles.py)
holds the same values with a source for each limit, and the
[consistency checker](../../tools/check_consistency.py) compares the two.

| Profile, revision | Band | Channel width | EIRP, Gateway / Client | Conducted | Airtime limit | Result on this board |
|---|---|---|---|---|---|---|
| `ID_920_923`, 1 | 920–923 MHz | ≤ 250 kHz | 26 / 20 dBm | none | Duty cycle 1 % per transmitter over 1 h | Transmits when every check passes |
| `US_FCC_15_249`, 1 | 902–928 MHz | Channel inside the band | −1.3 / −1.3 dBm, derived from 50 mV/m at 3 m | none | none | Transmits when every check passes |
| `US_FCC_15_247_FHSS`, 2 | 902–928 MHz | ≤ 500 kHz (20 dB) | 36 / 36 dBm, derived | 30 dBm, reduced dB for dB above 6 dBi antenna gain | 0.4 s per channel in 20 s, at least 50 channels | `rf_hopping_required`: the firmware uses one channel |
| `EU_868_SRD`, 2 | 868.0–868.6 MHz | Channel inside the band | 16.1 / 16.1 dBm, derived | none | Duty cycle 1 % over 1 h | `rf_band_outside_board`: outside the 902–928 MHz RF variant |

All four rows are marked verified, which means that each limit has a source
below. The table shows the limits that the firmware stores. The clauses
below can offer other combinations: for § 15.247 the firmware stores the 500
kHz ceiling together with the 50-channel rule, which the regulation applies
below 250 kHz. A record must name one profile, and no profile is the
default. A record with an older revision keeps the radio off.

The board defaults, 915.0 MHz and +22 dBm, are provisional bench values.
With 0 dBi antenna gain, 0 dB feeder loss and the 1 dB power allowance they
give an estimated EIRP of +23 dBm. No listed profile accepts this
combination.

Notes on `ID_920_923`: Kepmen Kominfo 05/2024, Lampiran, Bab II angka 7,
requires a Gateway band filter with more than 50 dB rejection at 915 and
925 MHz. A Gateway without it does not meet that clause. The firmware logs
the `band_filter` declaration of the record and does not check it. Bab I
huruf A angka 3 defines a Gateway as a device with a backhaul of another
technology, so the Gateway role of the firmware alone does not show that the
26 dBm limit applies to a board.
[Decree](https://www.postel.go.id/downloads/39/20250208100940-kepmen_2024-05_standar_teknis_perangkat_LPWAN.pdf)

### Sources

The documents were retrieved on 2026-12-12 from the regulator or the
standards body and compared with this page again on 2026-12-26. The
Indonesian decree is a scan, and its table was read from the page images. On
2026-12-26 the EUR-Lex page did not open. Its band 48 row and its one-hour
duty-cycle definition were compared with the text of the amending
Implementing Decision (EU) 2025/105. On 2026-12-31 every document of the table opened, also the EUR-Lex page, and
the limits agree with it.

| Profile | Limit | Document and clause |
|---|---|---|
| `ID_920_923` | Band, channel width, EIRP, duty cycle | Keputusan Menteri Komunikasi dan Informatika Nomor 05 Tahun 2024, Lampiran, Bab II angka 6, Tabel 1 nomor 2: End Node/SS ≤ 100 mW EIRP, Gateway/BS ≤ 400 mW EIRP, ≤ 250 kHz, Uplink ≤ 1 %, Downlink ≤ 1 %. [postel.go.id](https://www.postel.go.id/downloads/39/20250208100940-kepmen_2024-05_standar_teknis_perangkat_LPWAN.pdf) |
| `ID_920_923` | Duty-cycle window | The same decree, Bab III angka 3 huruf c, refers to ETSI EN 300 220-1. V3.1.1 (2017-02), clauses 5.4.1 and 5.4.2: 1 hour unless otherwise specified. [etsi.org](https://www.etsi.org/deliver/etsi_en/300200_300299/30022001/03.01.01_60/en_30022001v030101p.pdf) |
| `ID_920_923` | Class licence | PM 2/2023 Pasal 11 requires certified equipment that meets the technical standard. PM 2/2025 Pasal I angka 2 replaces the annexes, and Lampiran II bagian II nomor 2 keeps the 920–923 MHz row. [PM 2/2023](https://jdih.komdigi.go.id/storage/files/1683195383-Salinan_PM_Kominfo_Nomor_2_Tahun_2023_Tanpa_Paraf_TTE.pdf) · [PM 2/2025](https://www.postel.go.id/downloads/40/20250208094700-permen_2025-02_perubahan_PM_Izin_Kelas_BN.pdf#page=12) |
| `US_FCC_15_249` | Band, field strength | 47 CFR (10-1-25 Edition) 15.249(a) and (c): 902–928 MHz, 50 mV/m at 3 m. EIRP = (E·d)²/30 = 0.75 mW = −1.25 dBm in the far field, rounded down to −1.3 dBm. This conversion is not regulatory text. Compliance is a field-strength measurement. [§ 15.249](https://www.govinfo.gov/content/pkg/CFR-2025-title47-vol1/pdf/CFR-2025-title47-vol1-sec15-249.pdf) |
| `US_FCC_15_249` | Other limits | § 15.249 sets no separate limit for channel width, conducted power, dwell, duty cycle, hopping or listen before talk (LBT). § 15.249(d) covers out-of-band emissions. Equipment authorization for both US routes: [§ 15.201](https://www.govinfo.gov/content/pkg/CFR-2025-title47-vol1/pdf/CFR-2025-title47-vol1-sec15-201.pdf)(b) |
| `US_FCC_15_247_FHSS` | Channels, dwell, width, power, antenna | § 15.247(a)(1)(i): at least 50 channels and 0.4 s per channel in 20 s below 250 kHz (20 dB width); at least 25 channels and 0.4 s in 10 s from 250 kHz to 500 kHz. § 15.247(b)(2) and (b)(4): 1 W conducted with at least 50 channels, reduced dB for dB above 6 dBi. [§ 15.247](https://www.govinfo.gov/content/pkg/CFR-2025-title47-vol1/pdf/CFR-2025-title47-vol1-sec15-247.pdf) |
| `EU_868_SRD` | Band, power, access | Decision 2006/771/EC, Annex, Table 2, band 48: 868–868.6 MHz, 25 mW ERP, and the 1 % duty-cycle option over one hour. 25 mW ERP is 16.1 dBm EIRP with 2.15 dB dipole gain, rounded down. [EUR-Lex](https://eur-lex.europa.eu/legal-content/EN/TXT/?uri=CELEX:02006D0771(01)-20250123) |

**ANALYTICAL.** The 237 B Beacon at SF9 takes 1.168 s and the 113 B DATA
packet at SF10 takes 1.108 s. Both exceed 0.4 s under § 15.247(a)(1)(i), so hopping alone would not permit them. The
digital-modulation route of § 15.247(a)(2) requires a measured 6 dB bandwidth of at least 500 kHz, which BW125 does not have.

## Checks before the radio starts

`validateConfig` ends with `checkRfCompliance`
([source](../../src/common/config/rf_compliance.cpp)). The first failed
check names the reason in `CONFIG_INVALID` and in `validity` of `CONFIG`.
`RF_PROFILE` then describes the built-in defaults and always shows
`reason=rf_profile_missing`.
`validateConfig` checks the record's frequency and power against the board
first, so a value outside the board range reports `invalid_frequency` or
`invalid_tx_power` before any profile check.

| Order | Check | Reason |
|---:|---|---|
| 1 | The record names a profile | `rf_profile_missing` |
| 2 | This firmware has the profile | `rf_profile_unknown` |
| 3 | The revision matches the table | `rf_profile_revision` |
| 4 | Antenna gain −10.0 to 30.0 dBi, feeder loss 0 to 30.0 dB | `invalid_antenna_gain`, `invalid_feeder_loss` |
| 5 | The profile band overlaps the 902–928 MHz board band | `rf_band_outside_board` |
| 6 | The profile needs no hopping or LBT | `rf_hopping_required`, `rf_lbt_required` |
| 7 | Every limit of the profile is verified | `rf_profile_not_verified` |
| 8 | The 125 kHz channel lies inside the profile band and the board band | `rf_channel_not_permitted` |
| 9 | The channel width is permitted | `rf_bandwidth_not_permitted` |
| 10 | Requested power + 1.0 dB, plus any antenna reduction, is within the conducted limit | `rf_conducted_power_exceeds_limit` |
| 11 | Requested power + 1.0 dB + antenna gain − feeder loss is within the EIRP limit of the role | `rf_eirp_exceeds_limit` |
| 12 | The longest packet, a 237 B Beacon at SF9 (1.168 s), fits each dwell and duty-cycle limit | `rf_dwell_exceeds_limit`, `rf_duty_cycle_below_one_packet` |

The 1.0 dB allowance is a provisional assumption. The conducted power is NOT
MEASURED. Replace the allowance with the largest excess found in the
[bench validation](BENCH_RUNBOOK.md#validate-the-radio-on-the-bench).

## Airtime engine

[`include/lora_airtime.h`](../../include/lora_airtime.h) computes time on air
for payloads of 0–255 B, SF5–SF12, the ten SX1262 LoRa bandwidths, CR
4/5–4/8, any preamble length, CRC on or off, explicit or implicit header,
and low-data-rate optimization automatic (symbols of at least 16.384 ms) or
forced. It follows section 6.1.4 of the SX1261/2 datasheet and AN1200.13,
with 6.25 synchronization symbols and no "+8" term at SF5 and SF6. Each
bandwidth is 500 kHz divided by an integer, so every result is a whole
number of microseconds.

Two independent computations checked it on the host:

- `tools/lora_airtime.py`, with rational arithmetic, agrees on 3,932,160
  points: SF5–SF12, 10 bandwidths, CR 4/5–4/8, preamble 1, 8, 12 and 65535,
  CRC, header, three optimization modes and 0–255 B (digest
  `0xCE7D839B6343B31C`).
- RadioLib 7.8.1 agrees at 31.25, 62.5, 125, 250 and 500 kHz in a grid of
  327,680 cases. At the other five bandwidths RadioLib rounds the symbol
  time, with a largest difference of 359,730 µs at 7.8 kHz. The firmware
  uses 125 kHz only.
  [Log](../../logs/test/iteration-054-rf-airtime-airtime-crosscheck.log)

## Airtime accounting

`RadioDriver::transmit` is the only path to SET_TX. It first asks the
[airtime account](../../src/common/radio/airtime_accountant.h), so every
packet is counted, including DATA sent again in a later frame. A refused
transmission returns `txAirtimeRefused`, the link logs `airtime_refused`,
and the radio is not touched.

- **Limits.** A profile gives each role up to two limits: transmit time per
  duty-cycle window and channel dwell per dwell window.
- **Token bucket.** For a window longer than one minute the account earns airtime at the constant
  rate $`(D-b)/H`$, with the limit $`D`$ in the window $`H`$. It holds at most
  $`b`$, the airtime of the longest packet of this role plus the 2 s TX watchdog. Each packet is charged in full
  before it starts. The rate has a margin of 100 ppm for a fast clock. The airtime in any window is then at
  most $`D`$, for any number of resets. [Proof](../research/README.md#airtime-account)
- **Rolling account.** A dwell rule with a shorter window, or a limit that is too small for $`b`$, uses
  64 buckets. A packet counts in the bucket in which it ends, and the sum covers 65 buckets,
  so the account can refuse early.
- **Reserved time.** Before a packet the driver reserves its nominal airtime
  plus the 2 s TX watchdog. If the packet certainly did not start, the
  reservation is returned.
- **Charged time.** After TX_DONE and standby the driver charges the time
  from the start call to standby, at least the nominal airtime and at most
  the reservation. A timeout or an uncertain transmission keeps the whole
  reservation, so `tx_us` can include up to 2 s per packet that was not on
  air. The real RF duration is NOT MEASURED (ADR-094).
- **Frames.** The Gateway admits one Beacon, and the Client admits one DATA.
  Each adds the 2 s TX watchdog reserve. With insufficient airtime the
  Gateway skips the grid point and the Client keeps the record. The account
  also checks each packet when it transmits.
- **Reset.** A reset loses the history. The token bucket starts empty, so the first packet waits until its airtime and the
  2 s reserve are earned. At 1 % this takes 347 s for a full Beacon, and 233 to 311 s for DATA of 32 B at SF7 to
  SF10. The rolling account starts with the full limit charged.
- **First start after an update.** Images of wire v8 and older did not count this way. Wire v8 shows the same release, `0.4.0-alpha.1`, so check `protocol` in `STATUS`. After such a board has
  sent, keep its radio silent for one window before the new firmware may transmit.

The `AIRTIME` line reports charged time (`tx_us`), the worst case of the
started frames (`reserved_tx_us`), their schedule time (`calendar_us`),
`refused`, `frames_deferred`, `available_us` and `airtime_wait`. The display
shows `AIR WAIT`. `RF_PROFILE` can show `tx_allowed=1` while no airtime is
available.

## Schedule feasibility

At boot the admission case uses a Beacon with one slot, one ACK bit and one
tag echo, and DATA at the configured ceiling and maximum SF. Each radio checks
its packet airtime plus the 2 s watchdog reserve. Errors are
`schedule_invalid_network`, `schedule_gateway_frame_exceeds_access_rule`
or `schedule_client_frame_exceeds_access_rule`.

## Beacon pacing

A Beacon with airtime $`T_B`$ is allowed once in
$`\lceil T_B H/((D-b)T_{\mathrm{f}})\rceil`$ frames of 7.5 s, and not more often than once in 2 frames. Here $`H`$ includes the margin of 100 ppm. With the rolling account $`H`$ is the window itself and $`b`$ the 2 s reserve, and the stricter of the two limits holds. The Gateway chooses among the
spans for which this holds. [Choice of the span](SCHEDULED_LINK.md#slot-selection)

**ANALYTICAL.** At 1 % over 1 h, as many acknowledged slots as table slots, no open receptions
and no echoes ([`model_span_frame.py`](../../tools/model_span_frame.py)):

| Entries | Table slots | Beacon | Airtime | Shortest span, frames | Time | Slots in 1 h |
|---:|---:|---:|---:|---:|---:|---:|
| 1 | 1 | 116 B | 615.4 ms | 9 | 67.5 s | 53 |
| 8 | 8 | 126 B | 676.9 ms | 10 | 75.0 s | 384 |
| 16 | 16 | 137 B | 717.8 ms | 11 | 82.5 s | 688 |
| 32 | 32 | 159 B | 820.2 ms | 12 | 90.0 s | 1,280 |
| 48 | 48 | 182 B | 922.6 ms | 14 | 105.0 s | 1,632 |
| 64 | 64 | 204 B | 1025.0 ms | 15 | 112.5 s | 2,048 |
| 16 | 64 | 155 B | 799.7 ms | 12 | 90.0 s | 2,560 |
| 32 | 128 | 196 B | 984.1 ms | 15 | 112.5 s | 4,096 |

The last two rows have entries that repeat, with four slots each. A Beacon of 237 B needs 18 frames at 1 % and
38 frames at 0.5 %, so below about 0.6 % a pause can follow the longest span of 32 frames. A Client is limited by its own
airtime too: at 1 % it can send 38 DATA packets of 32 B or 29 of 64 B at SF10 in an hour. On-air durations are NOT MEASURED.

## Control and DATA coverage

The Beacon uses SF9 and DATA uses SF7 to SF10. The table uses the assumed
demodulation thresholds of the SF rule (−7.5, −10, −12.5 and −15 dB for SF7 to SF10)
and equal receivers.

| Packet | Direction | Margin relative to SF10 DATA, equal EIRP | `ID_920_923` at the EIRP limits |
|---|---|---:|---:|
| DATA at SF10 | Client to Gateway | 0 dB | 0 dB |
| Beacon at SF9 | Gateway to Client | −2.5 dB | +3.5 dB (26 against 20 dBm) |

SF10 DATA extends the coverage only if the Gateway has at least 2.5 dB more EIRP than
the Clients. With equal EIRP the Beacon limits the coverage. A Beacon at SF10 would take
about 1.8 times as long. The thresholds are NOT
MEASURED on this board.
[Attenuation procedure](EXPERIMENT_PROCEDURES.md#p6-isolate-control-and-data-loss-with-attenuation)

## Timing budget

Provisional means a documented assumption that the
[bench validation](BENCH_RUNBOOK.md#validate-the-radio-on-the-bench) has to
replace with a measurement.

| Term | Value | Derivation | Status |
|---|---:|---|---|
| Signing allowance | 200 ms | 121.595 ms measured P-256 signing (ERR-075) plus 50 %, rounded up to 40 ms | One measurement on one board |
| Verification allowance | 300 ms | More than twice the signing time | Provisional, NOT MEASURED |
| Encryption or decryption of DATA | 40 ms per side | AES-CCM on at most 113 B | Provisional |
| Hand-over to the application | 20 ms | Assumed | Provisional |
| Radio guard | 80 ms | Turnaround, IRQ latency and drift | Provisional |
| Retune lead | 20 ms | Radio guard / 4 | Provisional |
| Launch window of Beacon and DATA | 60 ms | 20 ms retune + 40 ms encryption | From provisional terms |
| Work in each slot | 140 ms | 60 ms launch + 40 ms decryption + 20 ms hand-over + 20 ms retune | From provisional terms |
| Clock guard of a table slot | 1.5 to 48 ms | 2 × 100 ppm of the time since the Beacon, 1.5 ms for each frame of the span | Provisional |
| Clock guard of an open slot | 48 ms, with the work 188 ms | 2 × 100 ppm of 240 s | Provisional |
| Added to a reserved open slot | 168 ms | 2 × 60 ms launch window of the Beacons + 48 ms clocks | From provisional terms |
| Room left in the rescue slot | 653.9 ms at 32 B | The two reserved slots less one SF10 slot with its 140 ms | From provisional terms |
| Gap after the Beacon | 340 ms | 300 ms verification + 40 ms | From provisional terms |
| Preparation of the next Beacon | 220 ms | 200 ms signature + 20 ms retune | From provisional terms |
| Tail after the last slot | 400 ms | Assumed | Provisional |
| Receive half-window | 80 ms | Half of 80 ms + 2 × 40 ms | From provisional terms |
| Beacon bound on the frame grid | 80 ms + 100 ppm of the gap | 60 ms launch window + 20 ms timestamp error; assumed clock error | Provisional |
| Hardware TX timeout | 2 s | Longest packet, a Beacon of 1.168 s | Checked at build time for DATA |

A table slot is at most 240 s after its Beacon, and a reserved open slot at most 480 s after the last Beacon that
the Client heard. The full clock guard covers 100 ppm over 240 s in both directions, and a reserved slot has it twice.
The rescue slot covers the same error over 2,400 s. With a clock estimate the same room can cover up to 4 h, depending on the Beacon baseline. [Rescue budget](../research/README.md#rescue-slot) · [Clock estimate](SCHEDULED_LINK.md#measured-clock)

The prediction of the next Beacon drifts over
every frame since the last accepted Beacon. The check allows 100 ppm for this gap, for
example 80 ms + 40 ms after 400 s. A larger clock error would refuse valid Beacons
until the reference expires. With a [clock estimate](SCHEDULED_LINK.md#measured-clock) the reference expires after the longer of 1 h or the rescue limit plus one frame (7.5 s).

The radio is half duplex. After TX_DONE or an error the link starts receiving at the
next loop, or after 1 s if the start fails. A transmission that passes the 2 s timeout
is charged in full. The DIO1 interrupt only stores a timestamp. Turnaround, retune,
IRQ latency, BUSY time and drift are NOT MEASURED.
[Calendar](SCHEDULED_LINK.md#schedule-timing) ·
[Timing procedure](EXPERIMENT_PROCEDURES.md#p3-check-slot-timing)
