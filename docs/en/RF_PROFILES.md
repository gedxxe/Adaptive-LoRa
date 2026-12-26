# Regional RF profiles and airtime

[Home](../../README.md) · [Configuration](CONFIGURATION.md) · [Protocol](SCHEDULED_LINK.md) · [Setup and field test](BENCH_RUNBOOK.md) · [简体中文](../zh-CN/RF_PROFILES.md)

Every role record names a regional RF profile. The firmware checks the
record against the profile and the board before the radio starts, counts
every transmission against the profile's access rules, and refuses a
network whose frames the rules cannot hold. A record without a valid
profile keeps the radio off and the board reports why.

These checks apply the limits listed below. They do not establish
regulatory compliance. Type approval, spurious emissions, the site's
licence conditions and the actual antenna remain the operator's
responsibility. Confirm the permitted frequency, EIRP and airtime for the
site before transmitting.

## Profiles

The firmware table is [`include/regional_profiles.h`](../../include/regional_profiles.h),
table version 1. [`tools/regional_profiles.py`](../../tools/regional_profiles.py)
mirrors it with the source of every limit, and the
[consistency checker](../../tools/check_consistency.py) compares the two.
A change to applicable limits increments the profile's revision, and a record that names
an older revision keeps the radio off.

| Profile | Band | Channel width | EIRP, Gateway / Client | Conducted | Duty cycle | Other rules | Evidence | Firmware result on this board |
|---|---|---|---|---|---|---|---|---|
| `ID_920_923` | 920–923 MHz | ≤ 250 kHz | 26 dBm / 20 dBm | — | 1 % per transmitter over 1 h | Decree requires a Gateway filter with > 50 dB rejection at 915 and 925 MHz | Verified | Transmits when every firmware check passes. Logs the filter declaration. |
| `US_FCC_15_249` | 902–928 MHz | Channel inside the band | −1.3 dBm / −1.3 dBm | — | — | Field strength 50 mV/m at 3 m | Verified | Transmits when every check passes |
| `US_FCC_15_247_FHSS` | 902–928 MHz | ≤ 500 kHz (20 dB) | 36 dBm / 36 dBm (derived) | 30 dBm with antenna derating | — | 50-channel route, ≤ 0.4 s per channel in 20 s for 20 dB width below 250 kHz | Verified | `rf_hopping_required`: the firmware uses one channel |
| `EU_868_SRD` | 868.0–868.6 MHz | Channel inside the band | 16.1 dBm / 16.1 dBm (derived) | — | 1 % over 1 h | Duty-cycle alternative to spectrum-access mitigation | Verified | `rf_band_outside_board`: outside the 902–928 MHz RF variant |

Indonesian LPWAN rules motivated the profile system. No profile is a
global default: a record must name one.

The firmware records the Gateway filter declaration and does not enforce
the filter requirement. A site without the required filter does not meet
Kepmen Kominfo 05/2024, Lampiran, Bab II angka 7. A paper reporting such a
setup must not claim compliance with that clause.

### Provisional bench settings and deployment

915.0 MHz and +22 dBm are board defaults for an authorized bench setup.
At 0 dBi antenna gain and 0 dB feeder loss, the provisional 1 dB power
allowance gives +23 dBm estimated EIRP. Neither role passes any listed
profile with these settings. `ID_920_923` rejects the channel, and
`US_FCC_15_249` exceeds the −1.3 dBm estimate by 24.3 dB. FHSS
requires hopping, and the EU profile requires an 868 MHz RF variant.

- `ID_920_923` uses the Indonesian class licence for certified non-cellular LPWAN equipment. Deploy within the certified band, power and duty limits. Verify both equipment roles and the Gateway filter. The technical standard's Gateway definition includes backhaul (annex, chapter I A.3). The firmware role alone does not establish eligibility.
- `US_FCC_15_249` uses a field-strength rule. A fixed 125 kHz channel can qualify with sufficiently low radiated power, measured fundamental, harmonics and out-of-band emissions, and applicable equipment authorization.
- `US_FCC_15_247_FHSS` models the ≥ 50-channel path. A deployment needs compliant hop selection, spacing, synchronized reception and per-channel occupancy, plus verified power and emissions. The 237 B SF9 Grant (1.168384 s) and 112 B SF10 DATA (1.107968 s) individually exceed 0.4 s. Hopping alone cannot carry these packets. The separate digital-modulation route needs ≥ 500 kHz **measured 6 dB bandwidth**, power spectral density and emissions compliance. Fixed BW125 cannot use that route. This firmware offers no digital-modulation profile.
- `EU_868_SRD` uses the EU harmonised non-specific SRD duty-cycle option. It needs an 868 MHz RF variant and equipment and installation that meet the applicable national implementation and conformity requirements.

Revision 2 applies to `US_FCC_15_247_FHSS` and `EU_868_SRD`. A stored
revision 1 record for these IDs fails with `rf_profile_revision`.
Schema 3 stays in use. `ID_920_923` and `US_FCC_15_249` keep revision 1.
The § 15.249 table now represents the absence of a separate regulatory
channel-width limit. Removing the redundant 500 kHz value leaves every
fixed BW125 role record's eligibility and historical capture scoring intact.

### Sources

Retrieved 2026-12-12 from the regulator's or the standard body's own
publication.

| Profile | Limit | Document and clause |
|---|---|---|
| `ID_920_923` | Band, channel width, EIRP per role, duty cycle per direction | Keputusan Menteri Komunikasi dan Informatika Nomor 05 Tahun 2024 tentang Standar Teknis Perangkat Telekomunikasi Low Power Wide Area Network Nonseluler, enacted 3 January 2024, Lampiran, Bab II angka 6, Tabel 1 nomor 2: End Node/SS ≤ 100 mW EIRP, Gateway/BS ≤ 400 mW EIRP, ≤ 250 kHz, Uplink ≤ 1 %, Downlink ≤ 1 %. [postel.go.id](https://www.postel.go.id/downloads/39/20250208100940-kepmen_2024-05_standar_teknis_perangkat_LPWAN.pdf) |
| `ID_920_923` | Gateway band filter | The same decree, Lampiran, Bab II angka 7 requires an integral or separate filter with out-of-band rejection > 50 dB at 915 MHz and 925 MHz. |
| `ID_920_923` | Duty-cycle window | The same decree, Lampiran, Bab III angka 3 huruf c measures duty cycle according to ETSI EN 300 220-1. ETSI EN 300 220-1 V3.1.1 (2017-02), clauses 5.4.1 and 5.4.2: unless otherwise specified the observation period is 1 hour. [etsi.org](https://www.etsi.org/deliver/etsi_en/300200_300299/30022001/03.01.01_60/en_30022001v030101p.pdf) |
| `ID_920_923` | Class licence | PM 2/2023 Pasal 11 ayat (1)–(4) requires compliance with the technical standard and applicable operating conditions. PM 2/2025 Pasal I angka 2 replaces the annexes. The replacement Lampiran II bagian II nomor 2 retains the 920–923 MHz row. The row sets EIRP, width and duty limits with no separate conducted-power, dwell, hopping or LBT limits. [PM 2/2023](https://jdih.komdigi.go.id/storage/files/1683195383-Salinan_PM_Kominfo_Nomor_2_Tahun_2023_Tanpa_Paraf_TTE.pdf) · [PM 2/2025](https://jdih.komdigi.go.id/produk_hukum/view/id/949) |
| `US_FCC_15_249` | Band, fundamental field strength, measurement distance | 47 CFR Ch. I (10-1-25 Edition) 15.249(a) and (c): 902–928 MHz, 50 mV/m at 3 m. [govinfo.gov](https://www.govinfo.gov/content/pkg/CFR-2025-title47-vol1/pdf/CFR-2025-title47-vol1-sec15-249.pdf) |
| `US_FCC_15_249` | EIRP | Derived, not regulatory text: EIRP = (E·d)²/30 = 0.75 mW = −1.25 dBm in the far field, rounded down to −1.3 dBm. Compliance is a field-strength measurement. |
| `US_FCC_15_249` | Emissions and channel access | § 15.249(a), (c)–(e) governs field strength and emissions, with no separate channel-width, conducted-power, dwell, duty, hopping or LBT limit. § 15.249(d) uses the lesser attenuation of 50 dB or the § 15.209 limits for non-harmonic out-of-band emissions. Check equipment authorization under § 15.201(b) for both US routes. [§ 15.249](https://www.govinfo.gov/content/pkg/CFR-2025-title47-vol1/pdf/CFR-2025-title47-vol1-sec15-249.pdf) · [§ 15.201](https://www.govinfo.gov/content/pkg/CFR-2025-title47-vol1/pdf/CFR-2025-title47-vol1-sec15-201.pdf) |
| `US_FCC_15_247_FHSS` | Channels, dwell, width, power, antenna | § 15.247(a)(1)(i) sets 902–928 MHz, ≥ 50 frequencies below 250 kHz measured 20 dB width and 0.4 s per channel in 20 s. The separate 250–500 kHz route requires ≥ 25 channels and 0.4 s per channel in 10 s. § 15.247(b)(2), (b)(4) set 1 W conducted with ≥ 50 channels (0.25 W below 50), reduced dB-for-dB above 6 dBi. No additional duty-cycle or LBT limit applies to this path. § 15.247(a)(1), (g)–(h) specify hopping operation. § 15.247(a)(2), (b)(3), (d) and (e) cover digital modulation width, power, emissions and PSD. [§ 15.247](https://www.govinfo.gov/content/pkg/CFR-2025-title47-vol1/pdf/CFR-2025-title47-vol1-sec15-247.pdf) |
| `EU_868_SRD` | Band, power and access | Decision 2006/771/EC, Annex Table 2 band 48 sets 868–868.6 MHz, 25 mW ERP and the 1 % duty alternative. The Annex definition of duty cycle gives a continuous one-hour window. Band 48 specifies no separate channel width, conducted limit, hopping or dwell requirement. 25 mW ERP converts to 16.1 dBm EIRP rounded down, using 2.15 dB dipole gain. [EUR-Lex](https://eur-lex.europa.eu/legal-content/EN/TXT/?uri=CELEX:02006D0771(01)-20250123) |

The Indonesian decree is a scanned document. Its table was read from the
page images. Device certification under Pasal 11 is outside the firmware.

## Checks before the radio starts

`validateConfig` ends with `checkRfCompliance`
([source](../../src/common/config/rf_compliance.cpp)). The first failed
check names the reason in `CONFIG_INVALID`, `CONFIG` and `RF_PROFILE`.

| Order | Check | Reason |
|---:|---|---|
| 1 | A profile is named | `rf_profile_missing` |
| 2 | The profile exists in this firmware | `rf_profile_unknown` |
| 3 | The record names the table's revision | `rf_profile_revision` |
| 4 | Antenna gain −10.0 to 30.0 dBi, feeder loss 0 to 30.0 dB | `invalid_antenna_gain`, `invalid_feeder_loss` |
| 5 | The profile band overlaps the board's 902–928 MHz RF variant | `rf_band_outside_board` |
| 6 | No hopping or carrier-sense duty the firmware cannot perform | `rf_hopping_required`, `rf_lbt_required` |
| 7 | Every limit of the profile is verified | `rf_profile_not_verified` |
| 8 | The whole 125 kHz channel lies inside the profile band and the board band | `rf_channel_not_permitted` |
| 9 | The channel width is permitted | `rf_bandwidth_not_permitted` |
| 10 | Requested power within −9 to 22 dBm, plus 1.0 dB allowance and any antenna derating for the conducted limit | `invalid_tx_power`, `rf_conducted_power_exceeds_limit` |
| 11 | Requested power + 1.0 dB + antenna gain − feeder loss ≤ the role's EIRP limit | `rf_eirp_exceeds_limit` |
| 12 | The longest packet, a 237 B Grant at SF9 (1.168 s), fits each dwell and duty limit | `rf_dwell_exceeds_limit`, `rf_duty_cycle_below_one_packet` |

The 1.0 dB allowance on the requested power is a provisional conservative
assumption, not a measurement. Replace it with the worst excess that the
[bench validation](BENCH_RUNBOOK.md#validate-the-radio-on-the-bench)
measures. The Gateway then checks the network against the access rules
([schedule feasibility](#schedule-feasibility)).

## Airtime engine

[`include/lora_airtime.h`](../../include/lora_airtime.h) computes time on
air for the whole SX1262 LoRa space: payload 0–255 B, SF5–SF12, the ten
LoRa bandwidths from 7.8 to 500 kHz, CR 4/5–4/8, any preamble length, CRC
on or off, explicit or implicit header, and low-data-rate optimization
automatic (symbol ≥ 16.384 ms) or forced. It follows the SX1261/2 data
sheet, section 6.1.4, and AN1200.13, including the 6.25 sync symbols and
missing "+8" term at SF5 and SF6. Each SX1262 bandwidth is 500 kHz divided
by an integer, so the symbol time 2^(SF+1)·d µs and the result are exact
whole microseconds. The protocol's `airAtSf` now calls the engine; a native
test proves it equal to the closed form of schedule revision 2 for every
size from 0 to 255 B at SF7–SF10, so no calendar value changes.

Evidence, all host computations:

- `tools/lora_airtime.py`, written separately with exact rational
  arithmetic, and the engine agree on all 3,932,160 points of the grid
  SF5–SF12 × 10 bandwidths × CR 4/5–4/8 × preamble 1, 8, 12, 65535 × CRC ×
  header × three LDRO modes × 0–255 B (grid digest `0xCE7D839B6343B31C`).
- `tools/radiolib_airtime_crosscheck.py` compiles the LoRa branch of
  RadioLib 7.8.1 `SX126x::calculateTimeOnAir` verbatim. Over 327,680
  cases it equals the engine at 31.25, 62.5, 125, 250 and 500 kHz. At
  7.8, 10.4, 15.6, 20.8 and 41.7 kHz RadioLib uses the caller's rounded
  bandwidth and truncates the symbol time to whole microseconds; the
  largest difference is 359,730 µs at 7.8 kHz. The firmware uses only
  125 kHz. [Log](../../logs/test/iteration-054-rf-airtime-airtime-crosscheck.log)
- Known values: SF12, BW125, 10 B: 991.232 ms; the longest DATA packet,
  112 B at SF10: 1.108 s.

## Airtime accounting

`RadioDriver::transmit` is the only path to SET_TX. It asks the
[`AirtimeAccountant`](../../src/common/radio/airtime_accountant.h) before
it touches the radio, so Beacon, Request, Grant, DATA, ACK bitmaps,
retries, recovery transmissions, the console `probe` (which queues an
ordinary DATA sample) and any future commissioning or management frame
are all charged. A refused transmission returns `txAirtimeRefused`; the
link logs `airtime_refused` and the radio is not touched.

- **Rules.** The profile gives each role up to two rules: a duty cycle
  (limit per averaging window) and a channel dwell (occupancy per window).
  Each allows at most a limit of transmit time in any window.
- **Sliding window.** The accountant keeps 64 buckets per window and
  charges each transmission to the bucket of its end time. It sums 65
  buckets, so the sum covers every window that ends at the current time
  and overcounts by at most one bucket, 56.25 s for a 1 h window. It can
  refuse early. The accountant checks the window at packet start against
  the entire new packet, including when an older bucket expires mid-packet.
  The pending charge stays outside the bucket ring until completion or
  until its estimated end has passed. Refunding an expired launch cannot
  evict an older charge that still counts.
- **Charged time.** Before standby or SET_TX the driver reserves the
  nominal packet airtime plus the existing 2 s TX watchdog. A failed
  pre-TX standby or proven pre-SET_TX expiry refunds the entire reservation.
  After TX_DONE and successful standby, the driver charges elapsed time
  through standby, bounded by the nominal airtime and the reserved
  maximum. This elapsed time includes software and IRQ latency. A timeout
  or uncertain TX retains the full reservation through recovery. The
  pending end is at least one hardware timeout after the start call returns.
  This bounds software charges. Physical envelope duration remains
  NOT MEASURED (ADR-094).
- **Actual and reserved time.** `tx_us` counts charged transmit time.
  `reserved_tx_us` counts the worst-case transmit time of the frames the
  link admitted and `calendar_us` the calendar time those frames occupy.
  `AIRTIME` reports all three with `refused`, `frames_deferred` and
  `airtime_wait`. The OLED shows `AIR WAIT` while the link is held.
  `RF_PROFILE` can show `tx_allowed=1` while this budget is exhausted.
  Check `AIRTIME` `available_us` and the launch result before counting a
  scheduled opportunity as sent.
- **Frame admission.** Before a Beacon the Gateway reserves the Beacon,
  Grant and four bitmaps for the group the selector will form; before a
  Request a Client reserves the Request and four DATA attempts at SF10.
  The driver checks for one extra TX watchdog interval at frame admission.
  Packet admission remains authoritative, including after earlier packets
  in the frame spend more than nominal airtime.
  Without budget the Gateway skips that lattice point and checks at the
  next frame. A Client withholds its Request and keeps the sample queued.
- **Reset.** A reset loses the history and the board has no clock that
  survives a power cycle. The accountant therefore charges the full
  limit at boot, as if the whole budget had been used just before the
  reset. Under a 1 h duty cycle the board waits at least 3600 s and up to
  3656.25 s after reset, depending on bucket alignment. A persisted record could
  shorten this only with a bounded write-ahead of the budget and a clock
  that survives a power cycle; this firmware has neither, so it does not
  claim the shorter wait.

## Schedule feasibility

At start the firmware checks the network against both roles' rules
(`scheduleFeasibility`). A Gateway frame for a group of n Clients needs
`gatewayFrameTxUs(n)` of transmit time, and a Client frame
`clientFrameTxUs(ceiling)`. If either plus one TX watchdog reservation exceeds a rule's limit, the board
stays in provisioning with `schedule_gateway_frame_exceeds_access_rule` or
`schedule_client_frame_exceeds_access_rule`. Otherwise `SCHEDULE_CONFIG`
reports the worst nominal frame times, the Gateway frame count with
reusable headroom, and uniform lattice spacing for both roles.
The Gateway ceiling uses the largest roster that fits the registry and
15 s calendar at the configured payload ceiling, with SF7 DATA and SF9
Requests. Larger SFs and boosted Requests cannot enlarge the roster.
For limit $`A_{\mathrm{lim}}`$ and nominal frame charge $`T_{\mathrm{tx}}`$, the frame count is
$`N_{\mathrm{tx}}=\lfloor(A_{\mathrm{lim}}-T_{\mathrm{wd}})/T_{\mathrm{tx}}\rfloor`$. The spacing rounds
$`(65\,\lceil T_{\mathrm{win}}/64\rceil+T_{\mathrm{frame}})/N_{\mathrm{tx}}`$ up to the next lattice
point, using microseconds. This leaves time for the last charge in
the previous frame to expire. Headroom is reserved once and is not
charged as recurring airtime. Faults and excess charges can defer frames.

Run `python tools/regional_profiles.py` for the offline JSON compliance
report. It gives nominal offered TX time per hour for each role and SF,
the frame reservation ceilings and their margins to the duty or dwell
limits. At the 64 B ceiling and 15 s period the all-SF7 Gateway calendar
offers 891.126 s/h and the SF10 Client offers 1241.088 s/h before any
throttling. Against 36 s/h those margins are −855.126 and −1205.088 s/h.
EIRP, antenna gain, occupied bandwidth and emissions are NOT MEASURED.

`python tools/model_multiclient.py --regulatory` reports both the nominal
load estimate and a conservative uniform cadence under nominal packet
charges. Neither is a delivery SLA. The [eight-hour capacity bound](../research/DUTY_LIMITED_MODE.md#iteration-077-eight-hour-capacity-bound)
shows why one Gateway cannot guarantee that deadline at 128 SF10 Clients.
The table below preserves the
original nominal comparison. [Historical log](../../logs/test/iteration-056-models.log)

| Registered Clients | DATA SF | Frames per sweep | Gateway TX per sweep | Service interval, `US_FCC_15_249` | Service interval, `ID_920_923` |
|---:|---|---:|---:|---:|---:|
| 1 | SF7 | 1 | 3.426 s | 15 s | 450 s |
| 8 | SF7 | 3 | 11.037 s | 45 s | 1,104 s |
| 8 | SF7–SF10 | 5 | 17.684 s | 75 s | 1,768 s |
| 8 | SF10 | 8 | 27.410 s | 120 s | 2,741 s |
| 32 | SF7 | 11 | 40.741 s | 165 s | 4,074 s |
| 128 | SF7 | 43 | 159.558 s | 645 s | 15,956 s |
| 128 | SF7–SF10 | 65 | 234.322 s | 975 s | 23,432 s |
| 128 | SF10 | 128 | 438.567 s | 1,920 s | 43,857 s |

With 32 B payloads. One registered Client is limited by its own budget:
its worst-case frame, a Request and four DATA attempts, all at SF10,
takes 4.188 s, so 8 frames fit an hour. After reset add up to 3,656.25 s under
`ID_920_923`. The payload ceiling changes these numbers little, because
Gateway control transmissions dominate: at 128 SF7 Clients the service
interval is 15,956 s at 16, 32 and 64 B.

The deployment check uses the uniform cadence. One SF10 Client at
16 B has a nominal estimate of 360 s and a planning cadence of 420 s
under `ID_920_923`. A 360 s target is rejected. `EU_868_SRD` or
`US_FCC_15_247_FHSS` still exits with the firmware's hardware reason.

## Control-plane options

The Gateway's signed control dominates its transmit time. Each option
below is quantified for 128 SF7 Clients at 32 B under `ID_920_923`; none
is implemented, because each either weakens a guarantee or changes the
wire.

| Option | Worst Gateway frame TX | Historical nominal service interval | Consequence |
|---|---:|---:|---|
| Current: Beacon, Grant and four signed bitmaps | 4.594 s | 15,956 s | — |
| Two retry rounds, three bitmaps | 3.917 s | 13,486 s | One fewer retry round; a wire and calendar change (schedule revision) |
| One retry round, two bitmaps | 3.240 s | 11,015 s | Two fewer retry rounds; lower delivery under loss |
| 32 B instead of 64 B signatures | 3.734 s | 12,249 s | No standard 128-bit-security signature has 32 B; a shared MAC would let any Client forge Gateway feedback |
| Four 16 B samples per 64 B payload | 4.594 s | 15,956 s per payload, 3,989 s per sample | Application batching; no firmware change |
| Longer superframe | unchanged | unchanged | Under a duty-cycle profile the frame rate is already set by the budget |

Grouping samples in the application payload is the only option that
shortens the per-sample interval without touching authentication,
reliability or the wire.

## Control and DATA coverage

Beacons, Grants and bitmaps use SF9. Since schedule revision 3 a Client
whose DATA SF is SF10 sends its Request at SF10. The Gateway also opens an
SF10 Request slot for a registered position that sent no valid Request in
two of its turns, and holds it for eight turns once a Request arrives
there, while the SF policy climbs (ADR-070, ERR-102). With the provisional
demodulation thresholds of the SF policy (SF7 −7.5 dB, SF8 −10 dB, SF9
−12.5 dB, SF10 −15 dB SNR) and the same receiver on both boards, the link
margin of a message differs from SF10 DATA by:

| Message | Direction | Margin relative to SF10 DATA, equal EIRP | Under `ID_920_923` at the EIRP limits |
|---|---|---:|---:|
| Request of an SF10 Client or a silent position (SF10) | Client to Gateway | 0 dB | 0 dB |
| Request of a Client at SF7–SF9 (SF9) | Client to Gateway | At least the margin of its own DATA | At least the margin of its own DATA |
| Beacon, Grant, bitmaps (SF9) | Gateway to Client | −2.5 dB | +3.5 dB (26 dBm against 20 dBm) |

The uplink control now has the margin of the DATA it schedules, and a
Client that only SF10 reaches can join. The downlink control stays at
SF9. Under `ID_920_923` at the EIRP limits it has 3.5 dB more margin than
SF10 DATA, so the SF10 uplink sets the coverage. With equal EIRP, as
under `US_FCC_15_249`, the SF9 downlink has 2.5 dB less margin and sets
the coverage; SF10 DATA then adds margin against fading inside it. The
Gateway's control EIRP must exceed the Clients' by 2.5 dB or more for SF10
to extend coverage. SF10 control would extend the downlink, but it raises
the Gateway's control TX per frame from 3.426 s to 6.197 s for one Client
and the service interval under a 1 % duty cycle by 84 %, so it stays
rejected. An SF10 Request takes 0.739 s instead of 0.411 s. These are model
values from provisional thresholds, not measurements.

## Timing budget

Every guard of the calendar, with its derivation and label. Measured
means a recorded measurement on the Heltec board; provisional means a
documented conservative assumption still to be measured with the
[bench validation](BENCH_RUNBOOK.md#validate-the-radio-on-the-bench).

| Term | Value | Derivation | Label |
|---|---:|---|---|
| Signing allowance | 200 ms | 121.595 ms P-256 signing on the Gateway (ERR-075) plus 50 %, rounded up to 40 ms | Derived from one measurement on one board |
| Verification allowance | 300 ms | Twice the signing time with headroom | Provisional; Client verification NOT MEASURED |
| Symmetric crypto per side | 40 ms | HMAC and AES-CCM on ≤ 237 B | Provisional |
| Radio guard | 80 ms | Turnaround, IRQ latency and drift | Provisional |
| Retune lead | 20 ms | Radio guard / 4 | Provisional |
| Request and DATA slot guard δ | 160 ms | 80 ms + 2 × 40 ms | Derived from provisional terms |
| Request and DATA launch window | 60 ms | 20 ms + 40 ms | Derived from provisional terms |
| Signed control launch window | 220 ms | 20 ms + 200 ms | Derived |
| Receive half-window | 80 ms | δ / 2 | Derived from provisional terms |
| Frame end reserve | 300 ms | — | Provisional |
| Hardware TX timeout | 2 s | Longest DATA 1.108 s + 160 ms guard < 2 s, a build-time assertion | Computed |
| Power allowance | 1.0 dB | Excess of conducted over requested power | Provisional |
| Accountant overcount | ≤ 1 bucket | 1/64 of the window | Design bound |
| Silence after reset | window to window + 1 bucket | 3,600 to 3,656.25 s for 1 h | Design bound |
| Beacon signing lead | 220 ms | Signed control launch window, ahead of the lattice point | Derived |
| Beacon launch window | 60 ms | Request and DATA launch window, after the lattice point | Derived from provisional terms |
| Beacon freshness bound | 80 ms + 100 ppm of the gap | Two launch windows' spread plus the retune lead; assumed clock error | Provisional |

**Drift.** The SX1262 uses a 1.8 V TCXO and the ESP32-S3 timer runs from
its crystal; neither tolerance is measured on these boards. Each Client
re-anchors on every Beacon, so drift accumulates over at most one 15 s
frame. An assumed 20 ppm relative error gives 0.3 ms per frame against
the 80 ms receive half-window; drift would need to exceed 5,000 ppm to
use it. Duty-cycle deferral lengthens the time between Beacons but not
the anchor interval: a Client without a Beacon searches at SF9. The
Beacon freshness check (ADR-069) assumes 100 ppm, five times that figure,
over the whole gap since the last accepted Beacon: 80 ms + 40 ms after a
400 s gap. A larger real error would refuse genuine Beacons until the
anchor expires after an hour. The relative drift is NOT MEASURED.

**BUSY and IRQ.** The adapter stages TX with RadioLib, then refuses SET_TX
when BUSY is still high instead of starting another wait inside a slot.
The DIO1 ISR only latches a timestamp; the driver reads flags in the loop.
The worst BUSY time is NOT MEASURED.

**Late TX.** The adapter checks the slot's launch limit after staging and
immediately before SET_TX. The accountant check comes before staging and
uses no SPI.

**RX re-arm and half-duplex.** One radio does one thing at a time. After
TX_DONE, a refused or failed TX or an RX error, the link re-arms RX at the
next loop or after the 1 s recovery delay. A refused transmission leaves
the radio in its previous state.

**Overrun.** A TX that outlives the 2 s hardware deadline ends with
`txTimeout`, invalidates the frame's timing for the SF policy and is
charged in full. Frames that a duty cycle cannot hold are deferred at
start, never cut part-way.

**Changes in this iteration.** Transmit timestamps now use the same
64-bit monotonic clock as the radio poll, so a TX deadline that crosses
2^32 µs (71.6 min) does not wrap. The host tests found no other timing
defect. Physical turnaround, retune, IRQ latency and drift remain NOT
MEASURED.

[Configuration](CONFIGURATION.md) · [Protocol](SCHEDULED_LINK.md) · [Assurance](ASSURANCE.md)
