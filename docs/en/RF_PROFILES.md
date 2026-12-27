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
Implementing Decision (EU) 2025/105.

| Profile | Limit | Document and clause |
|---|---|---|
| `ID_920_923` | Band, channel width, EIRP, duty cycle | Keputusan Menteri Komunikasi dan Informatika Nomor 05 Tahun 2024, Lampiran, Bab II angka 6, Tabel 1 nomor 2: End Node/SS ≤ 100 mW EIRP, Gateway/BS ≤ 400 mW EIRP, ≤ 250 kHz, Uplink ≤ 1 %, Downlink ≤ 1 %. [postel.go.id](https://www.postel.go.id/downloads/39/20250208100940-kepmen_2024-05_standar_teknis_perangkat_LPWAN.pdf) |
| `ID_920_923` | Duty-cycle window | The same decree, Bab III angka 3 huruf c, refers to ETSI EN 300 220-1. V3.1.1 (2017-02), clauses 5.4.1 and 5.4.2: 1 hour unless otherwise specified. [etsi.org](https://www.etsi.org/deliver/etsi_en/300200_300299/30022001/03.01.01_60/en_30022001v030101p.pdf) |
| `ID_920_923` | Class licence | PM 2/2023 Pasal 11 requires certified equipment that meets the technical standard. PM 2/2025 Pasal I angka 2 replaces the annexes, and Lampiran II bagian II nomor 2 keeps the 920–923 MHz row. [PM 2/2023](https://jdih.komdigi.go.id/storage/files/1683195383-Salinan_PM_Kominfo_Nomor_2_Tahun_2023_Tanpa_Paraf_TTE.pdf) · [PM 2/2025](https://www.postel.go.id/downloads/40/20250208094700-permen_2025-02_perubahan_PM_Izin_Kelas_BN.pdf#page=12) |
| `US_FCC_15_249` | Band, field strength | 47 CFR (10-1-25 Edition) 15.249(a) and (c): 902–928 MHz, 50 mV/m at 3 m. EIRP = (E·d)²/30 = 0.75 mW = −1.25 dBm in the far field, rounded down to −1.3 dBm. This conversion is not regulatory text. Compliance is a field-strength measurement. [§ 15.249](https://www.govinfo.gov/content/pkg/CFR-2025-title47-vol1/pdf/CFR-2025-title47-vol1-sec15-249.pdf) |
| `US_FCC_15_249` | Other limits | § 15.249 sets no separate limit for channel width, conducted power, dwell, duty cycle, hopping or listen before talk (LBT). § 15.249(d) covers out-of-band emissions. Equipment authorization for both US routes: [§ 15.201](https://www.govinfo.gov/content/pkg/CFR-2025-title47-vol1/pdf/CFR-2025-title47-vol1-sec15-201.pdf)(b) |
| `US_FCC_15_247_FHSS` | Channels, dwell, width, power, antenna | § 15.247(a)(1)(i): at least 50 channels and 0.4 s per channel in 20 s below 250 kHz (20 dB width); at least 25 channels and 0.4 s in 10 s from 250 kHz to 500 kHz. § 15.247(b)(2) and (b)(4): 1 W conducted with at least 50 channels, reduced dB for dB above 6 dBi. [§ 15.247](https://www.govinfo.gov/content/pkg/CFR-2025-title47-vol1/pdf/CFR-2025-title47-vol1-sec15-247.pdf) |
| `EU_868_SRD` | Band, power, access | Decision 2006/771/EC, Annex, Table 2, band 48: 868–868.6 MHz, 25 mW ERP, and the 1 % duty-cycle option over one hour. 25 mW ERP is 16.1 dBm EIRP with 2.15 dB dipole gain, rounded down. [EUR-Lex](https://eur-lex.europa.eu/legal-content/EN/TXT/?uri=CELEX:02006D0771(01)-20250123) |

Hopping alone would not make the packets fit § 15.247(a)(1)(i): the 237 B
Grant at SF9 takes 1.168 s and the 112 B DATA packet at SF10 takes 1.108 s,
both above 0.4 s. The digital-modulation route of § 15.247(a)(2) requires a
measured 6 dB bandwidth of at least 500 kHz, which BW125 does not have.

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
| 12 | The longest packet, a 237 B Grant at SF9 (1.168 s), fits each dwell and duty-cycle limit | `rf_dwell_exceeds_limit`, `rf_duty_cycle_below_one_packet` |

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
packet is counted, including retries and the console `probe`. A refused
transmission returns `txAirtimeRefused`, the link logs `airtime_refused`,
and the radio is not touched.

- **Limits.** A profile gives each role up to two limits: transmit time per
  duty-cycle window and channel dwell per dwell window.
- **Sliding window.** The account divides a window into 64 buckets and
  charges a packet to the bucket in which it ends. It sums 65 buckets, so it
  covers every window that ends now and counts at most one bucket too much,
  56.25 s for a 1 h window. It can refuse early.
- **Reserved time.** Before a packet the driver reserves its nominal airtime
  plus the 2 s TX watchdog. If the packet certainly did not start, the
  reservation is returned.
- **Charged time.** After TX_DONE and standby the driver charges the time
  from the start call to standby, at least the nominal airtime and at most
  the reservation. A timeout or an uncertain transmission keeps the whole
  reservation, so `tx_us` can include up to 2 s per packet that was not on
  air. The real RF duration is NOT MEASURED (ADR-094).
- **Frames.** Before a Beacon the Gateway checks the time for the Beacon,
  Grant and four bitmaps of the selected group. Before a Request a Client
  checks one Request and four DATA attempts, all at SF10. Both add one 2 s
  watchdog. If the time is not available, the Gateway skips this start time
  and the Client keeps its sample. Each packet is still checked on its own.
- **Reset.** A reset loses the history, so the account starts with the full
  limit charged. This charge counts until 65 buckets have passed. With a 1 h
  window the board transmits nothing before an `uptime_us` of 3,656.25 s.

The `AIRTIME` line reports charged time (`tx_us`), the worst case of the
started frames (`reserved_tx_us`), their schedule time (`calendar_us`),
`refused`, `frames_deferred`, `available_us` and `airtime_wait`. The display
shows `AIR WAIT`. `RF_PROFILE` can show `tx_allowed=1` while no airtime is
available.

## Schedule feasibility

At start `scheduleFeasibility` compares the worst frame of each role with
its limits. It uses the largest group that fits the registry, the payload
ceiling and the 15 s frame, with SF7 DATA and SF9 Requests. If a frame plus
2 s exceeds a limit, the board stays in provisioning with
`schedule_gateway_frame_exceeds_access_rule` or
`schedule_client_frame_exceeds_access_rule`. Otherwise `SCHEDULE_CONFIG`
reports the frame times and the planning interval between frames.

For limit $`A_{\mathrm{lim}}`$, watchdog $`T_{\mathrm{wd}}=2`$ s, window
$`T_{\mathrm{win}}`$ and nominal frame transmit time $`T_{\mathrm{tx}}`$, a
window holds
$`N_{\mathrm{tx}}=\lfloor(A_{\mathrm{lim}}-T_{\mathrm{wd}})/T_{\mathrm{tx}}\rfloor`$
frames. The planning interval is
$`(65\,\lceil T_{\mathrm{win}}/64\rceil+T_{\mathrm{frame}})/N_{\mathrm{tx}}`$,
in microseconds, rounded up to a multiple of 15 s.

The table is an `ANALYTICAL` result of
`python tools/model_multiclient.py --regulatory` for Rotation Mode with 32 B
payloads. The nominal interval is the largest of three times: the sweep
without a limit, the Gateway transmit time per sweep divided by the 1 % duty
cycle, and 3,600 s divided by the number of largest Client frames that fit
in 36 s. The planning interval is the larger of the Gateway result of the
equation above times the frames per sweep, and the Client result.

| Registered Clients | DATA SF | Frames per sweep | Gateway TX per sweep | Interval without a duty-cycle limit | `ID_920_923`, nominal | `ID_920_923`, planning |
|---:|---|---:|---:|---:|---:|---:|
| 1 | SF7 | 1 | 3.426 s | 15 s | 450 s | 465 s |
| 8 | SF7 | 3 | 11.037 s | 45 s | 1,104 s | 1,260 s |
| 8 | SF7–SF10 | 5 | 17.684 s | 75 s | 1,768 s | 2,100 s |
| 8 | SF10 | 8 | 27.410 s | 120 s | 2,741 s | 3,360 s |
| 32 | SF7 | 11 | 40.741 s | 165 s | 4,074 s | 4,620 s |
| 128 | SF7 | 43 | 159.558 s | 645 s | 15,956 s | 18,060 s |
| 128 | SF7–SF10 | 65 | 234.322 s | 975 s | 23,432 s | 27,300 s |
| 128 | SF10 | 128 | 438.567 s | 1,920 s | 43,857 s | 53,760 s |

These intervals are planned times between polls of one Client, without
losses, faults or the wait after a reset. They do not promise a delivery
within that time. One registered Client is limited by its own airtime: its
worst frame takes 4.188 s, so eight fit in an hour. At 128 SF7 Clients the
interval is the same for 16, 32 and 64 B, because the signed control takes
most of the Gateway's transmit time.

`--profile` checks one deployment against the planning interval. One SF10
Client with 16 B has a nominal interval of 360 s and a planning interval of
420 s, so a target of 360 s is refused.

`python tools/regional_profiles.py` reports the transmit time that the 15 s
schedule would use without a limit. At a 64 B ceiling the Gateway needs
891.126 s/h with SF7 Clients and one SF10 Client needs 1,241.088 s/h,
against a limit of 36 s/h.

## Control-plane options

The calculation below varies the signed control for 128 SF7 Clients, 32 B and
`ID_920_923`. None of the changes is implemented.

| Option | Largest Gateway frame TX | Planning interval | Consequence |
|---|---:|---:|---|
| Current: Beacon, Grant and four signed bitmaps | 3.713 s | 18,060 s | none |
| Two retry rounds, three bitmaps | 3.139 s | 16,125 s | One retry round less, new schedule revision |
| One retry round, two bitmaps | 2.564 s | 12,255 s | Two retry rounds less, new schedule revision |
| 32 B instead of 64 B signatures | 2.853 s | 14,835 s | No standard signature with 128-bit security has 32 B. With a shared MAC any Client could forge Gateway control. |
| Four 16 B samples in one 64 B payload | 3.713 s | 18,060 s per payload, 4,515 s per sample | Done in the application, without a firmware change |

A longer frame period does not help here, because the duty-cycle limit
already sets the interval.

## Control and DATA coverage

Beacon, Grant and bitmaps use SF9. A Request uses SF10 for an SF10 Client
and for a [silent position](SCHEDULED_LINK.md#rotating-schedule). The table
uses the provisional demodulation thresholds of the SF rule (SF7 −7.5 dB,
SF8 −10 dB, SF9 −12.5 dB, SF10 −15 dB) and equal receivers.

| Packet | Direction | Margin relative to SF10 DATA, equal EIRP | `ID_920_923` at the EIRP limits |
|---|---|---:|---:|
| Request at SF10 | Client to Gateway | 0 dB | 0 dB |
| Request at SF9 from a Client at SF7–SF9 | Client to Gateway | At least the margin of its own DATA | At least the margin of its own DATA |
| Beacon, Grant, bitmaps at SF9 | Gateway to Client | −2.5 dB | +3.5 dB (26 against 20 dBm) |

SF10 DATA extends coverage only if the Gateway control has at least 2.5 dB
more EIRP than the Clients. With equal EIRP the SF9 downlink limits the
coverage. Control at SF10 would raise the Gateway transmit time per frame
from 3.426 s to 6.197 s for one Client, a factor of 1.81. A Request takes
0.739 s at SF10 and 0.411 s at SF9. The thresholds are not measured on this
board.

## Timing budget

Provisional means a documented assumption that the
[bench validation](BENCH_RUNBOOK.md#validate-the-radio-on-the-bench) has to
replace with a measurement.

| Term | Value | Derivation | Status |
|---|---:|---|---|
| Signing allowance | 200 ms | 121.595 ms measured P-256 signing (ERR-075) plus 50 %, rounded up to 40 ms | One measurement on one board |
| Verification allowance | 300 ms | More than twice the signing time | Provisional, NOT MEASURED |
| Symmetric crypto per side | 40 ms | HMAC and AES-CCM on at most 237 B | Provisional |
| Radio guard | 80 ms | Turnaround, IRQ latency and drift | Provisional |
| Retune lead | 20 ms | Radio guard / 4 | Provisional |
| Request and DATA slot guard δ | 160 ms | 80 ms + 2 × 40 ms | From provisional terms |
| Request, DATA and Beacon launch window | 60 ms | 20 ms + 40 ms | From provisional terms |
| Grant and bitmap launch window, Beacon signing lead | 220 ms | 20 ms + 200 ms | From provisional terms |
| Receive half-window | 80 ms | δ / 2 | From provisional terms |
| Beacon bound on the frame grid | 80 ms + 100 ppm of the gap | 60 ms launch window + 20 ms timestamp error; assumed clock error | Provisional |
| End reserve | 300 ms | Assumed | Provisional |
| Hardware TX timeout | 2 s | Longest DATA 1.108 s + 160 ms < 2 s, checked at build time | Computed |

A Client uses the slots of a frame only after it accepted the Beacon of that
frame, so slot timing drifts over at most one 15 s frame. An assumed
relative error of 20 ppm gives 0.3 ms against the 80 ms receive half-window.
The prediction of the next Beacon drifts longer, over every frame since the
last accepted Beacon. The Beacon check allows 100 ppm for this gap, for
example 80 ms + 40 ms after 400 s. A larger clock error would refuse valid
Beacons until the reference expires after one hour.

The radio is half duplex. After TX_DONE or an error the link starts
receiving at the next loop, or after 1 s if the start fails. A transmission
that passes the 2 s timeout ends with `txTimeout`, makes the timing of that
frame invalid for the SF rule, and is charged in full. The DIO1 interrupt
only stores a timestamp. Turnaround, retune, IRQ latency, BUSY time and
drift are NOT MEASURED.
